"""Compile the actual local FX + SD player with a fake speaker and real WAVs."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import wave
import struct

root = Path(__file__).resolve().parents[1]
fw = root / "firmware/main"
audio = (fw / "don_io.c").read_text()
block = audio[audio.index("static uint32_t wav_u32"):audio.index("bool don_play_text")]
fx_ids = "whip zap boing duck tada pop knocks wind bricks pig rimshot trombone".split()
def check(path, limit):
    data = path.read_bytes()
    assert data[36:40] == b"data"
    with wave.open(str(path), "rb") as w:
        assert (w.getnchannels(), w.getframerate(), w.getsampwidth()) == (1,16000,2)
        n = w.getnframes()
        assert 2000 < n < 16000 * limit and len(data) == 44 + 2*n
        assert max(map(abs,struct.unpack(f"<{n}h",w.readframes(n))))>8000
    return n

def fnv(buf):
    h = 2166136261
    for b in buf:
        h = ((h ^ b) * 16777619) & 0xffffffff
    return h
fx_frames = [check(fw / "sfx" / f"{clip}.wav",4) for clip in fx_ids]
fx_fingerprints = [
    fnv(bytes(1280) + (fw / "sfx" / f"{clip}.wav").read_bytes()[44:] + bytes(2048))
    for clip in fx_ids
]
with tempfile.TemporaryDirectory() as tmp:
    tmp=Path(tmp)
    sources=tmp/"sounds.S"
    lines=[".section .rodata"]
    for clip, p in [(c,fw/"sfx"/f"{c}.wav") for c in fx_ids]:
        lines.extend([f".global _binary_{clip}_wav_start",
                      f".global _binary_{clip}_wav_end",
                      f"_binary_{clip}_wav_start:",
                      f'.incbin "{p}"',
                      f"_binary_{clip}_wav_end:"])
    lines+=['.section .note.GNU-stack,"",@progbits']
    sources.write_text("\n".join(lines)+"\n")
    clips=tmp/"Don"/"Voz"
    clips.mkdir(parents=True)
    story=root/"story-sd"/"Don"/"Voz"
    story_frames = []
    for i in range(1,8):
        n=f"{i:02}.wav"
        story_frames.append(check(story/n,30))
        shutil.copyfile(story/n,clips/n)
    (clips/"broken").write_bytes((clips/"06.wav").read_bytes()[:888])
    sd_pack = os.getenv("DON_TEST_SD")
    if sd_pack:
        shutil.copytree(Path(sd_pack)/"Don"/"Cuentos",tmp/"Don"/"Cuentos")
    source=tmp/"play.c"
    source.write_text(r'''
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "don_wav.h"
#include "don_io.h"
#include "don_books_sd.h"
#define BSP_SD_MOUNT_POINT "''' + str(tmp) + r'''"
#define ESP_CODEC_DEV_OK 0
static bool on, fail;
static unsigned played, nonzero, volume, should_cancel_at, closes;
static int speaker=1;
static uint32_t fingerprint;
static bool speaker_start(unsigned vol){
    assert(!on&&vol<=100);volume=vol;played=nonzero=0;fingerprint=2166136261u;return on=vol!=0;
}
static bool speaker_samples(const int16_t *mono,size_t n,void *ctx){
    (void)ctx;assert(on&&mono&&n>0&&n<=128);played+=(unsigned)n;
    for(unsigned i=0;i<n;i++){
        nonzero+=mono[i]!=0;
        fingerprint=(fingerprint^((uint16_t)mono[i]&255u))*16777619u;
        fingerprint=(fingerprint^((uint16_t)mono[i]>>8))*16777619u;
    }
    return !fail;
}
static int esp_codec_dev_close(int id){assert(on&&id==1);on=false;closes++;return 0;}
static bool cancel(void){return should_cancel_at&&played>=should_cancel_at;}
''' + block + '''
unsigned fx_frames[]={''' + ",".join(map(str,fx_frames)) + '''};
uint32_t fx_fingerprints[]={''' + ",".join(map(str,fx_fingerprints)) + '''};
unsigned story_frames[]={''' + ",".join(map(str,story_frames)) + '''};
''' + r'''
int main(void){
    for(unsigned i=0;i<DON_SFX_COUNT;i++){
        assert(don_play_effect(i,40,NULL)==DON_MEDIA_OK&&!on);
        assert(played==fx_frames[i]+1664&&nonzero>100&&volume==64&&fingerprint==fx_fingerprints[i]);
    }
    for(unsigned i=1;i<=DON_STORY_PREVIEW;i++){
        assert(don_play_scene(i,45,100,NULL)==DON_MEDIA_OK&&!on);
        assert(played==story_frames[i-1]+1664&&nonzero>100&&volume==45);
    }
    assert(don_play_scene(7,45,85,NULL)==DON_MEDIA_OK&&played==(story_frames[6]*100+84)/85+1664);
    assert(don_play_scene(7,45,115,NULL)==DON_MEDIA_OK&&played==(story_frames[6]*100+114)/115+1664);
    assert(closes==DON_SFX_COUNT+9);
    should_cancel_at=1024;played=0;
    assert(don_play_scene(1,45,100,cancel)==DON_MEDIA_STOPPED&&!on&&played==1024&&closes==DON_SFX_COUNT+10);
    assert(don_play_effect(0,24,cancel)==DON_MEDIA_STOPPED&&!on&&closes==DON_SFX_COUNT+10);
    should_cancel_at=0;fail=true;
    assert(don_play_effect(0,24,NULL)==DON_MEDIA_OUTPUT_FAILED&&!on&&closes==DON_SFX_COUNT+11);
    assert(don_play_effect(0,0,NULL)==DON_MEDIA_OUTPUT_FAILED&&!on&&closes==DON_SFX_COUNT+11);
    assert(don_play_effect(DON_SFX_COUNT,24,NULL)==DON_MEDIA_INVALID&&!on);
    fail=false;
    assert(remove(BSP_SD_MOUNT_POINT "/Don/Voz/06.wav")==0);
    assert(don_play_scene(6,45,100,NULL)==DON_MEDIA_MISSING&&!on&&closes==DON_SFX_COUNT+11);
    assert(rename(BSP_SD_MOUNT_POINT "/Don/Voz/broken",BSP_SD_MOUNT_POINT "/Don/Voz/06.wav")==0);
    assert(don_play_scene(6,45,100,NULL)==DON_MEDIA_MISSING&&!on&&closes==DON_SFX_COUNT+11);
    assert(don_play_story_effect(0,40,NULL)==DON_MEDIA_INVALID&&!on);
    if(getenv("DON_TEST_SD")){
        assert(don_play_story_effect(9,0,NULL)==DON_MEDIA_OUTPUT_FAILED&&!on);
        should_cancel_at=1024;played=0;
        assert(don_play_story_effect(7,45,cancel)==DON_MEDIA_STOPPED&&!on&&played==1024);
        should_cancel_at=0;
    }
    assert(don_play_sd_book(99u,1,DON_BOOK_FX_A,40,NULL)==DON_MEDIA_INVALID&&!on);
    assert(don_play_sd_book(DON_BOOK_RICITOS,2,99u,40,NULL)==DON_MEDIA_INVALID&&!on);
    assert(don_play_sd_book(DON_BOOK_LIEBRE,1,DON_BOOK_FX_C,40,NULL)==DON_MEDIA_INVALID&&!on);
    if(getenv("DON_TEST_SD")){
        static uint8_t pixels[DON_BOOK_IMAGE_BYTES], original[DON_BOOK_IMAGE_BYTES];
        unsigned decoded=0;
        for(unsigned b=1;b<=3;b++){
            for(unsigned c=1;c<=don_book_chapters(b);c++){
                const don_book_recipe_t *r=don_book_recipe(b,c);
                assert(r&&strlen(r->title)>0&&strlen(r->line)>0&&strlen(r->prompt[0])>0);
                assert(don_book_read(BSP_SD_MOUNT_POINT,b,c,0,original)==DON_BOOK_OK);
                for(unsigned v=0;v<r->variants;v++){
                    assert(don_book_read(BSP_SD_MOUNT_POINT,b,c,v+1,pixels)==DON_BOOK_OK);
                    assert(memcmp(original,pixels,sizeof(pixels))!=0);
                    assert(don_play_sd_book(b,c,v,40,NULL)==DON_MEDIA_OK&&!on);
                    assert(played>3000&&nonzero>700&&volume==53);
                    should_cancel_at=1024;played=0;
                    assert(don_play_sd_book(b,c,v,40,cancel)==DON_MEDIA_STOPPED&&!on&&played==1024);
                    should_cancel_at=0;
                    ++decoded;
                }
            }
        }
        assert(decoded==17);
        assert(remove(BSP_SD_MOUNT_POINT DON_BOOK_DIR "/ricitos/01a.wav")==0);
        assert(don_play_sd_book(DON_BOOK_RICITOS,1,DON_BOOK_FX_A,40,NULL)==DON_MEDIA_MISSING&&!on);
        assert(don_book_read(BSP_SD_MOUNT_POINT,DON_BOOK_RICITOS,1,1,pixels)==DON_BOOK_NO_FILES);
        FILE *f=fopen(BSP_SD_MOUNT_POINT DON_BOOK_DIR "/liebre/04.rgb","wb");
        assert(f&&fwrite("short",1,5,f)==5&&fclose(f)==0);
        assert(don_book_read(BSP_SD_MOUNT_POINT,DON_BOOK_LIEBRE,4,0,pixels)==DON_BOOK_CORRUPT);
        f=fopen(BSP_SD_MOUNT_POINT DON_BOOK_DIR "/liebre/04a.wav","wb");
        assert(f&&fwrite("short",1,5,f)==5&&fclose(f)==0);
        assert(don_play_sd_book(DON_BOOK_LIEBRE,4,DON_BOOK_FX_A,40,NULL)==DON_MEDIA_INVALID&&!on);
        puts("Three interactive SD books and 17 real cues: playback, cancel, missing and corrupt files PASS");
    }
}
''')
    exe = tmp/"play"
    subprocess.run([os.getenv("CC","cc"),"-std=gnu11","-Wall","-Wextra","-Werror","-fsanitize=undefined","-I",str(fw),str(source),str(sources),str(fw/"don_wav.c"),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print("12 embedded general effects and 7 legacy SD clips: full playback, missing file, truncated file, mute, cancel, failure/close PASS")
