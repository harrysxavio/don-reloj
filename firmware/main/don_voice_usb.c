#include "don_voice_usb.h"
#include "don_books_sd.h"
#include "bsp/esp-bsp.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <errno.h>
#include <stdio.h>
#include <stdint.h>
#include <stdatomic.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define VOICE_DIR BSP_SD_MOUNT_POINT "/Don/Voz"
#define BOOKS_DIR BSP_SD_MOUNT_POINT DON_BOOK_DIR
#define CHUNK 1024u
enum { CLIPS=7 };
static const struct {unsigned size;uint32_t crc;} expected[CLIPS]={
#include "don_voice_manifest.inc"
};
static const struct {const char *rel;unsigned size;uint32_t crc;} books[]={
#include "don_books_manifest.inc"
};
enum { BOOK_FILES=sizeof(books)/sizeof(books[0]) };
static atomic_int phase;
static atomic_bool books_selected;
static atomic_uint count;
static atomic_bool abort_copy;

bool don_usb_books_selected(void){return atomic_load(&books_selected);}
unsigned don_usb_books_total(void){return BOOK_FILES;}

don_usb_status_t don_usb_voice_status(void){return atomic_load(&phase);}
unsigned don_usb_voice_count(void){return atomic_load(&count);}
bool don_usb_voice_active(void)
{
    const don_usb_status_t p=don_usb_voice_status();
    return p==DON_USB_WAITING||p==DON_USB_COPYING;
}
void don_usb_voice_cancel(void){atomic_store(&abort_copy,true);}

static bool tx(const char *message)
{
    const size_t len=strlen(message);
    return usb_serial_jtag_write_bytes(message,len,pdMS_TO_TICKS(500))==(int)len;
}
static bool read_exact(uint8_t *data,size_t len,unsigned timeout_ms)
{
    const TickType_t started=xTaskGetTickCount();
    while(len&&!atomic_load(&abort_copy)&&xTaskGetTickCount()-started<pdMS_TO_TICKS(timeout_ms)){
        const int n=usb_serial_jtag_read_bytes(data,len,pdMS_TO_TICKS(100));
        if(n<0||(size_t)n>len)return false;
        data+=n;len-=(size_t)n;
    }
    return len==0&&!atomic_load(&abort_copy);
}
static bool ready(const char *hello)
{
    const TickType_t started=xTaskGetTickCount();
    unsigned pos=0;
    while(!atomic_load(&abort_copy)&&xTaskGetTickCount()-started<pdMS_TO_TICKS(90000)){
        char c=0;
        if(usb_serial_jtag_read_bytes(&c,1,pdMS_TO_TICKS(100))!=1)continue;
        if(c==hello[pos]){
            if(!hello[++pos])return true;
        }else pos=(c==hello[0])?1u:0u;
    }
    return false;
}
static uint32_t crc_update(uint32_t crc,const uint8_t *data,size_t n)
{
    for(size_t i=0;i<n;i++){
        crc^=data[i];
        for(unsigned bit=0;bit<8;bit++)crc=(crc>>1)^((crc&1u)?0xEDB88320u:0u);
    }
    return crc;
}
static bool mkdir_safe(const char *path)
{
    if(mkdir(path,0777)==0)return true;
    struct stat s;
    return errno==EEXIST&&stat(path,&s)==0&&S_ISDIR(s.st_mode);
}
static bool receive_clip(unsigned i)
{
    uint8_t raw[CHUNK];
    char dest[80],tmp[80],previous[80],message[48];
    snprintf(dest,sizeof(dest),VOICE_DIR "/%02u.wav",i+1);
    snprintf(tmp,sizeof(tmp),VOICE_DIR "/%02u.tmp",i+1);
    snprintf(previous,sizeof(previous),VOICE_DIR "/%02u.bak",i+1);
    /* Restore a file parked by an earlier interrupted rename. */
    struct stat st;
    if(stat(dest,&st)!=0&&stat(previous,&st)==0)(void)rename(previous,dest);
    FILE *file=fopen(tmp,"wb");
    if(!file)return false;
    uint32_t crc=UINT32_MAX;
    unsigned written=0;
    bool ok=true;
    snprintf(message,sizeof(message),"\nDVOICE FILE %u\n",i+1);
    if(!tx(message))ok=false;
    while(ok&&written<expected[i].size){
        size_t n=expected[i].size-written;
        if(n>sizeof(raw))n=sizeof(raw);
        if(!read_exact(raw,n,8000)||fwrite(raw,1,n,file)!=n){ok=false;break;}
        written+=(unsigned)n;
        crc=crc_update(crc,raw,n);
        if(written<expected[i].size){
            snprintf(message,sizeof(message),"\nDVOICE ACK %u\n",written);
            ok=tx(message);
        }
    }
    if(fclose(file)!=0)ok=false;
    if(ok&&((crc^UINT32_MAX)!=expected[i].crc||atomic_load(&abort_copy)))ok=false;
    if(ok){
        const bool exists=stat(dest,&st)==0;
        if(exists){
            (void)unlink(previous);
            if(rename(dest,previous)!=0)ok=false;
        }
        if(ok&&rename(tmp,dest)!=0){
            ok=false;
            if(exists)(void)rename(previous,dest);
        }else if(ok&&exists)(void)unlink(previous);
    }
    if(!ok){(void)unlink(tmp);return false;}
    atomic_store(&count,i+1);
    snprintf(message,sizeof(message),"\nDVOICE SAVED %u\n",i+1);
    return tx(message);
}
/* Each path comes from the compiled manifest, never from the serial device.
 * Temporary and backup names remain FAT 8.3 compatible. */
typedef struct {char dest[96],tmp[96],backup[96];} book_paths_t;
static bool book_paths(unsigned i,book_paths_t *p)
{
    const int k=snprintf(p->dest,sizeof(p->dest),BOOKS_DIR "/%s",books[i].rel);
    if(k<0||(size_t)k>=sizeof(p->dest))return false;
    const char *ext=strrchr(p->dest,'.');
    if(!ext)return false;
    const int n=(int)(ext-p->dest);
    snprintf(p->tmp,sizeof(p->tmp),"%.*s%s.tmp",n,p->dest,ext+1);
    snprintf(p->backup,sizeof(p->backup),"%.*s%s.bak",n,p->dest,ext+1);
    return true;
}
/* Read the staged bytes back from the filesystem before promising STAGED. */
static bool verify_sd_file(const char *path,unsigned bytes,uint32_t expected_crc,uint8_t raw[CHUNK])
{
    FILE *f=fopen(path,"rb");
    if(!f)return false;
    uint32_t crc=UINT32_MAX;
    while(bytes&&!atomic_load(&abort_copy)){
        size_t n=bytes>CHUNK?CHUNK:bytes;
        if(fread(raw,1,n,f)!=n)break;
        crc=crc_update(crc,raw,n);
        bytes-=(unsigned)n;
    }
    const bool ok=!bytes&&fgetc(f)==EOF&&!ferror(f)&&(crc^UINT32_MAX)==expected_crc;
    return fclose(f)==0&&ok&&!atomic_load(&abort_copy);
}
static bool receive_book(unsigned i)
{
    book_paths_t paths;
    if(!book_paths(i,&paths)||books[i].size==0||books[i].size>960044u)return false;
    uint8_t raw[CHUNK];
    FILE *f=fopen(paths.tmp,"wb");
    if(!f)return false;
    uint32_t crc=UINT32_MAX;
    unsigned sent=0;
    char msg[48];
    snprintf(msg,sizeof(msg),"\nDBOOK FILE %u\n",i+1);
    bool ok=tx(msg);
    while(ok&&sent<books[i].size){
        size_t n=books[i].size-sent;
        if(n>sizeof(raw))n=sizeof(raw);
        if(!read_exact(raw,n,8000)||fwrite(raw,1,n,f)!=n){ok=false;break;}
        crc=crc_update(crc,raw,n);sent+=n;
        if(sent<books[i].size){
            snprintf(msg,sizeof(msg),"\nDBOOK ACK %u\n",sent);
            ok=tx(msg);
        }
    }
    if(fclose(f)!=0)ok=false;
    if(!ok||(crc^UINT32_MAX)!=books[i].crc||
       !verify_sd_file(paths.tmp,books[i].size,books[i].crc,raw)){
        (void)unlink(paths.tmp);return false;
    }
    atomic_store(&count,i+1);
    snprintf(msg,sizeof(msg),"\nDBOOK STAGED %u\n",i+1);
    return tx(msg);
}
static bool commit_books(void)
{
    bool preserved[BOOK_FILES]={0};
    unsigned changed=0;
    bool ok=true;
    book_paths_t p;
    for(unsigned i=0;i<BOOK_FILES;i++){
        if(atomic_load(&abort_copy)||!book_paths(i,&p)){ok=false;break;}
        struct stat s;
        bool exists=stat(p.dest,&s)==0;
        if(!exists&&errno!=ENOENT){ok=false;break;}
        if(exists&&!S_ISREG(s.st_mode)){ok=false;break;}
        if(exists){
            if(stat(p.backup,&s)==0){
                /* A reset after a previous promotion can leave a safe backup. */
                if(!S_ISREG(s.st_mode)||unlink(p.backup)!=0){ok=false;break;}
            }else if(errno!=ENOENT){ok=false;break;}
            if(rename(p.dest,p.backup)!=0){ok=false;break;}
            preserved[i]=true;
        }else if(stat(p.backup,&s)==0){
            if(!S_ISREG(s.st_mode)){ok=false;break;}
            preserved[i]=true;
        }else if(errno!=ENOENT){ok=false;break;}
        if(rename(p.tmp,p.dest)!=0){
            if(preserved[i])(void)rename(p.backup,p.dest);
            ok=false;break;
        }
        changed=i+1;
    }
    if(!ok){
        for(unsigned j=changed;j>0;j--){
            if(book_paths(j-1,&p)){
                (void)unlink(p.dest);
                if(preserved[j-1])(void)rename(p.backup,p.dest);
            }
        }
    }else{
        for(unsigned i=0;i<changed;i++){
            if(preserved[i]&&book_paths(i,&p))(void)unlink(p.backup);
        }
    }
    return ok;
}
static bool copy_books(void)
{
    bool ok=mkdir_safe(BSP_SD_MOUNT_POINT "/Don")&&mkdir_safe(BSP_SD_MOUNT_POINT "/Don/Cuentos")&&mkdir_safe(BOOKS_DIR)&&
        mkdir_safe(BOOKS_DIR "/ricitos")&&mkdir_safe(BOOKS_DIR "/liebre")&&mkdir_safe(BOOKS_DIR "/cerditos");
    /* Repair a backup parked by a shutdown during an earlier attempt. */
    for(unsigned i=0;ok&&i<BOOK_FILES;i++){
        book_paths_t p;
        if(!book_paths(i,&p)){ok=false;break;}
        struct stat s;
        if(stat(p.dest,&s)!=0&&errno==ENOENT&&stat(p.backup,&s)==0&&S_ISREG(s.st_mode))
            ok=rename(p.backup,p.dest)==0;
    }
    if(ok)ok=tx("\nDBOOK READY\n");
    for(unsigned i=0;ok&&i<BOOK_FILES;i++)ok=receive_book(i);
    if(ok)ok=commit_books();
    if(!ok){
        for(unsigned i=0;i<BOOK_FILES;i++){
            book_paths_t p;
            if(book_paths(i,&p))(void)unlink(p.tmp);
        }
    }
    return ok;
}
static void task(void *unused)
{
    (void)unused;
    const bool book_mode=don_usb_books_selected();
    if(!usb_serial_jtag_is_driver_installed()){
        usb_serial_jtag_driver_config_t cfg={.tx_buffer_size=1024,.rx_buffer_size=2048};
        if(usb_serial_jtag_driver_install(&cfg)!=ESP_OK){atomic_store(&phase,DON_USB_FAILED);vTaskDelete(NULL);return;}
        usb_serial_jtag_vfs_use_driver();
    }
    if(!ready(book_mode?"DONBOOK2":"DONVOICE1")){
        atomic_store(&phase,atomic_load(&abort_copy)?DON_USB_STOPPED:DON_USB_FAILED);
        vTaskDelete(NULL);return;
    }
    atomic_store(&phase,DON_USB_COPYING);
    if(book_mode){
        const bool ok=copy_books();
        if(ok)(void)tx("\nDBOOK DONE\n");
        else (void)tx("\nDBOOK ERROR\n");
        atomic_store(&phase,ok?DON_USB_DONE:atomic_load(&abort_copy)?DON_USB_STOPPED:DON_USB_FAILED);
        vTaskDelete(NULL);return;
    }
    bool ok=mkdir_safe(BSP_SD_MOUNT_POINT "/Don")&&mkdir_safe(VOICE_DIR);
    if(ok)ok=tx("\nDVOICE READY\n");
    for(unsigned i=0;ok&&i<CLIPS;i++)ok=receive_clip(i);
    if(ok)ok=tx("\nDVOICE DONE\n");
    else(void)tx("\nDVOICE ERROR\n");
    atomic_store(&phase,ok?DON_USB_DONE:atomic_load(&abort_copy)?DON_USB_STOPPED:DON_USB_FAILED);
    vTaskDelete(NULL);
}
static bool start(bool book_mode)
{
    if(don_usb_voice_active())return false;
    atomic_store(&books_selected,book_mode);
    atomic_store(&abort_copy,false);atomic_store(&count,0);atomic_store(&phase,DON_USB_WAITING);
    if(xTaskCreate(task,"don_voice_usb",5120,NULL,3,NULL)==pdPASS)return true;
    atomic_store(&phase,DON_USB_FAILED);return false;
}

bool don_usb_voice_start(void){return start(false);}
bool don_usb_books_start(void){return start(true);}
