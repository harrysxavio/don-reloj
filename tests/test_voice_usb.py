"""End-to-end USB protocol over pipes: actual firmware C, host uploader, real WAVs."""
import importlib.util
import os
from pathlib import Path
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
FW=ROOT/"firmware/main"
spec=importlib.util.spec_from_file_location("don_uploader", ROOT/"Cargar-Voz-Don.py")
uploader=importlib.util.module_from_spec(spec)
spec.loader.exec_module(uploader)
assert all(uploader.port_valid(p) for p in ("COM3","com51","/dev/ttyACM0","/dev/ttyUSB2","/dev/serial/by-id/usb-Espressif_A12-if00"))
assert not uploader.port_valid("/dev/sda")
voices=uploader.clips()
spec=importlib.util.spec_from_file_location("don_books_uploader", ROOT/"Cargar-Cuentos-Don.py")
book_uploader=importlib.util.module_from_spec(spec)
spec.loader.exec_module(book_uploader)
book_dir=Path(os.environ.get("DON_TEST_BOOKS",book_uploader.SD_FILES))
book_assets=book_uploader.assets(book_dir) if book_dir.is_dir() else []
if book_assets:
    assert len(book_assets)==47
    assert book_uploader.MANIFEST.read_text(encoding="ascii")==book_uploader.manifest_source(book_assets)

with tempfile.TemporaryDirectory() as t:
    temp=Path(t)
    sd=temp/"card"
    sd.mkdir()
    for d in ("bsp","driver","freertos"):
        (temp/d).mkdir()
    (temp/"bsp/esp-bsp.h").write_text(f'#define BSP_SD_MOUNT_POINT "{sd}"\n')
    (temp/"driver/usb_serial_jtag.h").write_text('''
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define ESP_OK 0
typedef struct{unsigned tx_buffer_size,rx_buffer_size;} usb_serial_jtag_driver_config_t;
bool usb_serial_jtag_is_driver_installed(void);
int usb_serial_jtag_driver_install(usb_serial_jtag_driver_config_t *);
int usb_serial_jtag_read_bytes(void *,uint32_t,unsigned);
int usb_serial_jtag_write_bytes(const void *,size_t,unsigned);
''')
    (temp/"driver/usb_serial_jtag_vfs.h").write_text("void usb_serial_jtag_vfs_use_driver(void);\n")
    (temp/"freertos/FreeRTOS.h").write_text("#define pdMS_TO_TICKS(n) (n)\n#define pdPASS 1\ntypedef unsigned TickType_t;\n")
    (temp/"freertos/task.h").write_text("""
unsigned xTaskGetTickCount(void);
int xTaskCreate(void (*fn)(void *),const char *,unsigned,void *,unsigned,void *);
void vTaskDelete(void *);
""")
    runtime=temp/"runtime.c"
    runtime.write_text(r'''
#define _POSIX_C_SOURCE 200809L
#include <unistd.h>
#include <poll.h>
#include <time.h>
#include <string.h>
#include "don_voice_usb.h"
#include "driver/usb_serial_jtag.h"
bool usb_serial_jtag_is_driver_installed(void){return false;}
int usb_serial_jtag_driver_install(usb_serial_jtag_driver_config_t *cfg){
    return cfg->tx_buffer_size<128||cfg->rx_buffer_size<1024;
}
int usb_serial_jtag_read_bytes(void *buf,uint32_t n,unsigned ms){
    struct pollfd p={.fd=0,.events=POLLIN};
    return poll(&p,1,(int)ms)>0?(int)read(0,buf,n):0;
}
int usb_serial_jtag_write_bytes(const void *buf,size_t n,unsigned ms){(void)ms;return (int)write(1,buf,n);}
void usb_serial_jtag_vfs_use_driver(void){}
unsigned xTaskGetTickCount(void){
    struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);
    return (unsigned)t.tv_sec*1000+(unsigned)t.tv_nsec/1000000;
}
int xTaskCreate(void (*fn)(void *),const char *name,unsigned size,void *arg,unsigned pri,void *handle){
    (void)name;(void)size;(void)pri;(void)handle;fn(arg);return 1;
}
void vTaskDelete(void *h){(void)h;}
int main(int argc,char **argv){
    const bool books=argc>1&&!strcmp(argv[1],"books");
    if(!(books?don_usb_books_start():don_usb_voice_start()))return 2;
    if(don_usb_books_selected()!=books||don_usb_books_total()!=47)return 3;
    if(don_usb_voice_status()==DON_USB_DONE){
        if(don_usb_voice_count()!=(books?47u:7u))return 4;
        return 0;
    }
    return 1;
}
''')
    exe=temp/"usb-firmware"
    subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror","-fsanitize=undefined",
                    "-I",str(temp),"-I",str(FW),str(runtime),str(FW/"don_voice_usb.c"),"-o",str(exe)],check=True)

    class Port:
        def __init__(self,p,corrupt_at=0): self.p=p;self.corrupt_at=corrupt_at
        def write(self,data):
            if self.corrupt_at and len(data)==1024:
                self.corrupt_at-=1
                if not self.corrupt_at:
                    data=bytes((data[0]^1,))+data[1:]
            return self.p.stdin.write(data)
        def flush(self): self.p.stdin.flush()
        def readline(self,limit): return self.p.stdout.readline(limit)

    def session(corrupt=False):
        with subprocess.Popen([exe],stdin=subprocess.PIPE,stdout=subprocess.PIPE,bufsize=0) as process:
            try:
                uploader.transfer(Port(process,corrupt),voices,display=lambda *a,**k:None)
            except ValueError as err:
                assert corrupt and "no pudo guardar" in str(err)
            else:
                assert not corrupt
            assert process.wait(timeout=5)==(1 if corrupt else 0)

    (sd/"DONTK340").write_bytes(b"not a story file")
    session()
    folder=sd/"Don/Voz"
    for i,data in enumerate(voices,1): assert (folder/f"{i:02}.wav").read_bytes()==data
    # Reject corrupt transfer without replacing the existing scene or touching task cache.
    session(corrupt=True)
    assert (folder/"01.wav").read_bytes()==voices[0]
    assert [p.suffix for p in folder.iterdir()].count(".wav")==7 and len(list(folder.iterdir()))==7
    assert (sd/"DONTK340").read_bytes()==b"not a story file"
    if book_assets:
        story=sd/"Don/Cuentos"
        (story/"liebre").mkdir(parents=True)
        own=story/"liebre/01-voz.wav"
        own.write_bytes(b"private recording, do not remove")
        def books_session(corrupt_at=0,commit_failure=False):
            with subprocess.Popen([exe,"books"],stdin=subprocess.PIPE,stdout=subprocess.PIPE,bufsize=0) as process:
                try:
                    book_uploader.transfer(Port(process,corrupt_at),book_assets,display=lambda *a,**k:None)
                except ValueError as error:
                    assert (corrupt_at or commit_failure) and "no pudo verificar" in str(error), error
                else:
                    assert not corrupt_at and not commit_failure
                assert process.wait(timeout=5)==(1 if corrupt_at or commit_failure else 0)
        books_session()
        for name,want in book_assets: assert (story/"v376"/name).read_bytes()==want
        sentinel=story/"v376"/book_assets[0][0]
        sentinel.write_bytes(b"old asset before upgrade")
        # Corruption during a later scene cannot replace an earlier scene.
        books_session(corrupt_at=130)
        assert sentinel.read_bytes()==b"old asset before upgrade"
        # A destination directory (not a normal file) faults the last rename;
        # the originals of every previously promoted file are restored.
        target=story/"v376"/book_assets[-1][0]
        target.unlink()
        target.mkdir()
        books_session(commit_failure=True)
        assert sentinel.read_bytes()==b"old asset before upgrade"
        assert target.is_dir()
        target.rmdir()
        # Simulate interrupted rename between backup and promotion.
        sentinel.rename(sentinel.with_name(sentinel.stem+sentinel.suffix[1:]+".bak"))
        books_session(corrupt_at=1)
        assert sentinel.read_bytes()==b"old asset before upgrade"
        books_session()
        assert own.read_bytes()==b"private recording, do not remove"
        assert (folder/"01.wav").read_bytes()==voices[0]
        assert (sd/"DONTK340").read_bytes()==b"not a story file"
        for name,want in book_assets: assert (story/"v376"/name).read_bytes()==want
        assert not list(story.rglob("*.tmp")) and not list(story.rglob("*.bak"))
        print("New books USB: 47 exact assets, late CRC rejection, failed-commit rollback, parked-backup recovery, and personal audio preservation PASS.")

print("USB upload: actual C/Python protocol, seven complete files, checksum rejection, old audio and task cache intact.")
