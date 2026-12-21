#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
bool don_has_config(void);
bool don_sheets_configured(void);
bool don_online(void);
typedef enum { DON_WIFI_OFF, DON_WIFI_JOINING, DON_WIFI_OK } don_wifi_state_t;
don_wifi_state_t don_wifi_state(void);
void don_pmu_start(void);
bool don_take_power_toggle(void);
int don_battery_percent(void);
void don_wifi_start(void);
/* Call on the UI task; before init, records the desired boot policy. */
bool don_wifi_clock_mode(bool enabled);
bool don_wifi_clock_only(void);
void don_wifi_retry_tick(void);
bool don_wifi_configure(const char *ssid,const char *password);
bool don_wifi_candidate_online(void);
bool don_wifi_finish_join(bool commit);
typedef enum {
    DON_PHASE_PREPARE, DON_PHASE_LINK, DON_PHASE_RECORD, DON_PHASE_SEND, DON_PHASE_CHECK, DON_PHASE_RECEIVED, DON_PHASE_WAIT
} don_voice_phase_t;
typedef bool (*don_voice_progress_t)(don_voice_phase_t phase,unsigned blocks,unsigned peak);
typedef enum {
    DON_VOICE_OK, DON_VOICE_CANCELLED, DON_VOICE_NETWORK, DON_VOICE_NO_VOICE,
    DON_VOICE_TIMEOUT, DON_VOICE_BUSY, DON_VOICE_ENGINE, DON_VOICE_PHONE_VERSION,
    DON_VOICE_BAD_AUDIO, DON_VOICE_TEXT_TOO_LONG, DON_VOICE_WAITING,
    DON_VOICE_NO_GATEWAY, DON_VOICE_NO_LISTENER, DON_VOICE_WRITE_FAILED, DON_VOICE_ACK_LOST, DON_VOICE_REPLY_LOST, DON_VOICE_BAD_PAIRING
} don_voice_result_t;
typedef void (*don_wave_progress_t)(int16_t min_value,int16_t max_value);
bool don_record(uint8_t **wav,size_t *length,unsigned *peak,don_voice_progress_t progress,
                bool (*stop)(void),don_wave_progress_t wave);
don_voice_result_t don_voice_transcribe(const void *audio,size_t length,char *out,size_t cap,don_voice_progress_t progress);
bool don_post(const char *route,const char *type,const void *body,size_t length,char *out,size_t cap);

bool don_play_tone(bool error,unsigned volume);
bool don_play_review_tone(unsigned volume);
enum { DON_SFX_COUNT=12, DON_STORY_PREVIEW=7 };
typedef enum { DON_MEDIA_OK, DON_MEDIA_MISSING, DON_MEDIA_INVALID, DON_MEDIA_OUTPUT_FAILED, DON_MEDIA_STOPPED } don_media_result_t;
don_media_result_t don_play_effect(unsigned effect,unsigned volume,bool (*cancel)(void));
don_media_result_t don_play_story_effect(unsigned effect,unsigned volume,bool (*cancel)(void));
don_media_result_t don_play_scene(unsigned scene,unsigned volume,unsigned speed,bool (*cancel)(void));
don_media_result_t don_play_sd_book(unsigned book,unsigned scene,unsigned variant,unsigned volume,bool (*cancel)(void));
bool don_play_recording(const uint8_t *wav,size_t len,unsigned volume,bool (*cancel)(void));
bool don_play_text(const char *text,unsigned volume,bool (*cancel)(void));

const char *don_sheets_error(const char *reply);
