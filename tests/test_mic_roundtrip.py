"""Run the firmware's ADC capture and WAV playback with a fake audio codec."""
from pathlib import Path
import re
import subprocess
import tempfile

main = Path(__file__).resolve().parents[1] / "firmware/main"
driver = (main / "don_io.c").read_text()
app = (main / "main.c").read_text()
def extract(name):
    match = re.search(r"(?m)^(?:static )?bool " + name + r"\([^\n]*\)\n\{", driver)
    assert match, name
    return driver[match.start():driver.index("\n}", match.end())+2]

stubs = r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "don_io.h"
#include "don_wav.h"
#include "don_mic_level.h"
#define ESP_OK 0
#define ESP_CODEC_DEV_OK 0
#define ESP_LOGW(...) ((void)0)
#define MALLOC_CAP_SPIRAM 1
#define MALLOC_CAP_8BIT 2
typedef int esp_codec_dev_handle_t;
typedef struct{unsigned sample_rate,channel,bits_per_sample;} esp_codec_dev_sample_info_t;
enum{MIC=1,SPK,FRAMES=64000};
static bool opened,fail_write,fail_read,fail_unmute,quiet_one_channel;
static unsigned writes,played,closed,adc_reads,check_progress,stop_write;
static size_t cap_bytes;
static const uint8_t *recording;
static void *heap_caps_malloc(size_t n,unsigned c){assert(c==3);cap_bytes=n;return malloc(n);}
static int don_codec(bool speaker){return speaker?SPK:MIC;}
static int esp_codec_dev_open(int device,const esp_codec_dev_sample_info_t *cfg){
    assert(!opened&&(device==MIC||device==SPK));opened=true;
    assert(cfg->sample_rate==16000&&cfg->channel==2&&cfg->bits_per_sample==16);return 0;
}
static int esp_codec_dev_close(int device){assert(opened);opened=false;closed+=(device==SPK);return 0;}
static int esp_codec_dev_set_in_gain(int device,float value){assert(device==MIC&&value==25.0f);return 0;}
static int esp_codec_dev_set_out_vol(int device,int value){assert(device==SPK&&value==40);return 0;}
static int esp_codec_dev_set_out_mute(int device,bool mute){assert(device==SPK&&opened&&!mute);return fail_unmute?-1:0;}
static int esp_codec_dev_read(int device,int16_t *out,size_t n){
    assert(device==MIC&&opened&&n==2048);
    if(fail_read)return -1;
    adc_reads++;
    for(unsigned i=0;i<512;i++){
        out[i*2]=quiet_one_channel?((i%2)?-1500:1500):((i%2)?-20000:25000);
        out[i*2+1]=quiet_one_channel?0:((i%2)?-15000:5000);
    }
    return 0;
}
static int esp_codec_dev_write(int device,const int16_t *frames,size_t n){
    assert(device==SPK&&opened&&n==512);writes++;
    if(fail_write)return -1;
    for(unsigned i=0;i<n/4;i++,played++){
        int expected=0;
        if(played<FRAMES){
            unsigned raw=(unsigned)recording[44+played*2]|((unsigned)recording[45+played*2]<<8);
            expected=raw>=32768?(int)raw-65536:(int)raw;
        }
        assert(frames[i*2]==expected&&frames[i*2+1]==expected);
    }
    return 0;
}
static bool progress(don_voice_phase_t phase,unsigned blocks,unsigned peak){
    (void)blocks;(void)peak;assert(phase==DON_PHASE_PREPARE||phase==DON_PHASE_RECORD);
    check_progress++;return true;
}
static bool cancel(void){return stop_write&&writes>=stop_write;}
static esp_codec_dev_handle_t speaker;
"""
test = r"""
int main(void){
    uint8_t *wav=NULL;size_t len=0;unsigned peak=0;
    assert(don_record(&wav,&len,&peak,progress,NULL,NULL));
    assert(!opened&&adc_reads==126&&check_progress==127&&peak==17500);
    assert(wav&&len==44+FRAMES*2&&len==cap_bytes);
    recording=wav;uint8_t *snapshot=malloc(len);assert(snapshot);memcpy(snapshot,wav,len);
    assert(don_play_recording(wav,len,40,cancel));
    assert(!opened&&closed==1&&played==FRAMES+8*128&&!memcmp(wav,snapshot,len));
    played=writes=0;stop_write=5;
    assert(!don_play_recording(wav,len,40,cancel));
    assert(!opened&&closed==2&&writes==5);
    assert(!don_play_recording(wav,len,40,cancel)&&closed==2);
    stop_write=0;fail_write=true;
    assert(!don_play_recording(wav,len,40,cancel)&&closed==3&&!opened);
    assert(!don_play_recording(wav,len,0,NULL)&&closed==3);
    assert(!don_play_recording(wav,len-1,40,NULL)&&closed==3);
    wav[24]^=1;
    assert(!don_play_recording(wav,len,40,NULL)&&closed==3);
    wav[24]^=1;fail_unmute=true;
    assert(!don_play_recording(wav,len,40,NULL)&&closed==4&&!opened);
    free(wav);free(snapshot);
    quiet_one_channel=true;fail_unmute=fail_write=false;
    played=writes=0;
    assert(don_record(&wav,&len,&peak,progress,NULL,NULL)&&peak==3000);
    assert(don_mic_pcm_sample(wav+44)==3000&&don_mic_pcm_sample(wav+46)==-3000);
    recording=wav;
    assert(don_play_recording(wav,len,40,cancel)&&closed==5&&played==FRAMES+8*128);
    free(wav);
    fail_read=true;
    assert(!don_record(&wav,&len,&peak,progress,NULL,NULL)&&!opened&&!wav&&!len);
}
"""
# Guard against accidentally sending the diagnostic recording via the dictation path.
segment = app[app.index("static void worker(void *unused)"):app.index("static bool wire_progress(")]
assert "don_voice_transcribe" not in segment and "don_post(" not in segment
assert "if(r.ok){" in segment and "r.wav=wav;" in segment
assert "if(page==MIC_TEST)mic_discard();" in app
assert "else if(page==MIC_TEST){mic_discard();page=mic_return;}" in app
with tempfile.TemporaryDirectory() as temp:
    source=Path(temp) / "mic.c"
    source.write_text(stubs + "\n".join(extract(i) for i in ("don_record","speaker_start","speaker_samples","don_play_recording")) + test)
    exe=str(Path(temp)/"mic")
    subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror","-fsanitize=undefined","-I",str(main),str(source),str(main/"don_wav.c"),"-o",exe],check=True)
    subprocess.run([exe],check=True)
print("MIC round-trip: normal voice preserved; one quiet channel rescued and leveled; playback exact; stop/failure cleanup")
