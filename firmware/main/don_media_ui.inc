/* Local audio and saved wrist gestures. LVGL never reads the SD or runs a codec. */
#include "don_gesture_learn.h"
#include "don_story360.h"
#include "don_story_art.h"

static const char *const media_names[DON_SFX_COUNT]={
    "Latigo","Pum juguete","Resorte","Pato","Zoom magico",
    "Burbuja","Toc toc","Silbato","Ladrillos","Cerdito","Ba dum tss","Wah wah"
};
static don_gesture_bank_t media_bank, media_backup;
static don_gesture_session_t media_gesture;
static bool media_listening,media_training,story_narrator;
static uint64_t media_arm_until;
static unsigned media_slot,story_scene;
static const unsigned story_speeds[]={85,100,115};
static unsigned story_speed=1;
static bool story_voice_pending,story_voice_active;
static uint64_t story_reaction_until;
static char media_feedback[104];
static lv_obj_t *media_line,*media_step;
static void media_feedback_set(const char *message)
{
    copy_text(media_feedback,sizeof(media_feedback),message);
    tool_changed(media_line,media_feedback);
}
static void media_restore(void)
{
    don_gesture_bank_init(&media_bank);
    nvs_handle_t h;
    if(!nvs_ready||nvs_open("don_tools",NVS_READONLY,&h)!=ESP_OK)return;
    uint8_t speed;
    if(nvs_get_u8(h,"cuento_vel",&speed)==ESP_OK&&speed<3)story_speed=speed;
    size_t n=sizeof(media_bank);
    if(nvs_get_blob(h,"gestos_v1",&media_bank,&n)!=ESP_OK||n!=sizeof(media_bank)||
       !don_gesture_bank_valid(&media_bank))don_gesture_bank_init(&media_bank);
    nvs_close(h);
}
static bool media_save(void)
{
    nvs_handle_t h;
    if(!nvs_ready||nvs_open("don_tools",NVS_READWRITE,&h)!=ESP_OK)return false;
    const bool ok=nvs_set_blob(h,"gestos_v1",&media_bank,sizeof(media_bank))==ESP_OK&&nvs_commit(h)==ESP_OK;
    nvs_close(h);return ok;
}
static void story_speed_next(void)
{
    story_speed=(story_speed+1)%3;
    nvs_handle_t h;
    if(!nvs_ready||nvs_open("don_tools",NVS_READWRITE,&h)!=ESP_OK)return;
    (void)(nvs_set_u8(h,"cuento_vel",(uint8_t)story_speed)==ESP_OK&&nvs_commit(h)==ESP_OK);
    nvs_close(h);
}

static bool media_page(Page p){return p==WHIP||p==EFFECT_DETAIL||p==STORY_MENU||p==STORY_PLAY;}
static void media_disarm(void)
{
    media_training=media_listening=false;
    media_gesture=(don_gesture_session_t){0};
    memset(&whip_gesture,0,sizeof(whip_gesture));
}
static void media_leave(Page from,Page to)
{
    if(media_page(from)&&from!=to){
        atomic_store(&media_cancel,true);
        media_disarm();
        story_voice_pending=story_voice_active=false;
        story_reaction_until=0;
        if(from==STORY_MENU&&don_usb_voice_active())don_usb_voice_cancel();
        media_feedback_set("");
    }
}
static bool media_begin(unsigned effect,unsigned scene)
{
    if(don_usb_voice_active()){media_feedback_set("Espera a que termine la copia USB.");return false;}
    if(atomic_load(&media_running)||atomic_load(&tts_running)){
        media_feedback_set("Espera a que termine el audio.");return false;
    }
    if(!sound_volume){media_feedback_set("Volumen en 0%. Subelo en Ajustes.");return false;}
    /* A tapped effect uses the user's volume. Any chained cue is softer. */
    const unsigned fx_volume=sound_volume>18?sound_volume-12:sound_volume;
    const Job j={.kind=MEDIA_PLAY,.volume=sound_volume,.media_effect=effect,
                 .media_scene=scene,.effect_volume=fx_volume,.media_speed=story_speeds[story_speed],.story_effect=(page==STORY_PLAY&&!scene)};
    atomic_store(&media_cancel,false);atomic_store(&media_report,0);atomic_store(&media_running,true);
    if(xQueueSend(jobs,&j,0)!=pdPASS){
        atomic_store(&media_running,false);
        media_feedback_set("Audio ocupado. Vuelve a intentarlo.");return false;
    }
    media_feedback_set(scene?"Reproduciendo voz...":"Reproduciendo efecto...");
    return true;
}
static void media_draw_feedback(const char *hint,unsigned y)
{
    media_line=text(screen,media_feedback[0]?media_feedback:hint,&lv_font_montserrat_16,soft,35,y,340);
}
static bool media_render(void)
{
    const bool playing=atomic_load(&media_running);
    if(page==WHIP){
        tool_title("Sonidos y gestos");
        text(screen,"Elige un sonido para probarlo o editarlo.",&lv_font_montserrat_16,soft,34,108,342);
        for(unsigned i=0;i<DON_SFX_COUNT;i++){
            char line[34];
            snprintf(line,sizeof(line),"%s%s",media_names[i],don_gesture_bound(&media_bank,i)?"  *":"");
            ui_button(line,(Action)(EFFECT_PICK+i),42+(i%2)*168,130+(i/2)*46,158,44,UI_SECONDARY);
        }
        ui_button(media_listening?"Desactivar gestos":"Activar gestos",EFFECT_ARM,42,411,201,46,media_listening?UI_ALERT:UI_MAIN);
        ui_button("Volver",BACK,251,411,117,46,UI_SECONDARY);
        media_draw_feedback(media_listening?"Haz un gesto.":"* Sonido con gesto guardado",466);
    }else if(page==EFFECT_DETAIL){
        tool_title(media_names[media_slot]);
        media_step=text(screen,media_training?(media_gesture.has_first?"GESTO 2 DE 2":"GESTO 1 DE 2"):
                        "EFECTO DE SONIDO",&lv_font_montserrat_16,DON_ACCENT,42,120,326);
        media_draw_feedback(don_gesture_bound(&media_bank,media_slot)?"Tiene un gesto guardado.":"Prueba el sonido antes del gesto.",167);
        lv_obj_t *play=ui_button(playing?"Detener sonido":LV_SYMBOL_PLAY "  Probar sonido",playing?MEDIA_STOP:EFFECT_TRY,42,229,326,56,UI_MAIN);
        tool_anim_state(play,!media_training);
        ui_button(media_training?"Cancelar aprendizaje":don_gesture_bound(&media_bank,media_slot)?"Cambiar gesto":"Aprender gesto",
                  EFFECT_LEARN,42,300,326,56,media_training?UI_ALERT:UI_SECONDARY);
        if(don_gesture_bound(&media_bank,media_slot)&&!media_training)
            ui_button("Olvidar",EFFECT_FORGET,42,421,151,54,UI_SECONDARY);
        ui_button("Volver",BACK,205,421,163,54,UI_SECONDARY);
    }else if(page==STORY_MENU){
        tool_title("Tres cerditos");
        text(screen,"UN CUENTO PARA ENZO",&lv_font_montserrat_16,DON_ACCENT,42,119,326);
        static const char *const speeds[]={"Velocidad: lenta","Velocidad: normal","Velocidad: rapida"};
        const bool copying=don_usb_voice_active();
        tool_anim_state(ui_button(speeds[story_speed],STORY_SPEED,42,155,326,48,UI_SECONDARY),!copying&&!playing);
        tool_anim_state(ui_button("Don cuenta",STORY_DON,42,215,326,60,UI_MAIN),!copying&&!playing);
        tool_anim_state(ui_button("Yo cuento",STORY_PARENT,42,287,326,50,UI_SECONDARY),!copying&&!playing);
        tool_anim_state(ui_button(playing?"Detener":"Probar voz",playing?MEDIA_STOP:STORY_PREVIEW,42,351,145,49,UI_SECONDARY),!copying);
        tool_anim_state(ui_button(copying?"Cancelar copia":"Copiar por USB",STORY_USB,199,351,169,49,UI_SECONDARY),!playing);
        media_draw_feedback("",411);
        ui_button("Volver",BACK,42,450,326,46,UI_SECONDARY);
    }else if(page==STORY_PLAY){
        const unsigned i=story_scene;
        char chapter[24];snprintf(chapter,sizeof(chapter),"%u / %u",i+1,DON_STORY_SCENES);
        text(screen,chapter,&lv_font_montserrat_16,DON_ACCENT,166,61,78);
        text(screen,don_story_scenes[i].title,&lv_font_montserrat_24,ink,30,87,350);
        lv_obj_t *picture=ui_button(NULL,STORY_PRIMARY,33,124,344,257,UI_SECONDARY);
        lv_obj_set_style_border_width(picture,0,0);
        story_art(picture,i,story_reaction_until!=0);
        const bool narrating=story_voice_pending||story_voice_active;
        if(narrating||playing)lv_obj_remove_flag(picture,LV_OBJ_FLAG_CLICKABLE);
        const char *caption=narrating?"Escucha a Don...":story_narrator?
            don_story_scenes[i].prompt:don_story_scenes[i].line;
        /* Do not replace the large friendly touch target with an audio warning. */
        const bool show_error=media_feedback[0]&&strncmp(media_feedback,"Reproduciendo",13)&&
            strcmp(media_feedback,"Audio terminado.")&&strcmp(media_feedback,"Audio detenido.");
        media_line=text(screen,show_error?media_feedback:caption,&lv_font_montserrat_16,show_error?DON_WARN:soft,29,387,352);
        ui_button("Salir",BACK,36,440,116,52,UI_SECONDARY);
        ui_button(i+1<DON_STORY_SCENES?LV_SYMBOL_RIGHT "  Sigue":"Fin",
                  STORY_NEXT,173,440,201,52,UI_MAIN);
    }else return false;
    return true;
}
static bool media_event(Action a)
{
    if(a==WHIP_OPEN&&page==TOOLS){tool_open(WHIP);return true;}
    if(!media_page(page))return false;
    const bool playing=atomic_load(&media_running);
    if(a==MEDIA_STOP&&playing){
        atomic_store(&media_cancel,true);
        media_feedback_set("Deteniendo...");
    }else if(page==WHIP&&a>=EFFECT_PICK&&a<EFFECT_PICK+DON_SFX_COUNT){
        media_slot=(unsigned)a-EFFECT_PICK;tool_open(EFFECT_DETAIL);return true;
    }else if(page==WHIP&&a==EFFECT_ARM){
        if(media_listening){media_disarm();media_feedback_set("Gestos desactivados.");}
        else if(!sound_volume)media_feedback_set("Volumen en 0%. Subelo en Ajustes.");
        else {
            media_listening=true;media_arm_until=tools_now()+120000000ULL;
            don_gesture_listen(&media_gesture);
            memset(&whip_gesture,0,sizeof(whip_gesture));
            bool bound=false;
            for(unsigned i=0;i<DON_SFX_COUNT;i++)bound|=don_gesture_bound(&media_bank,i);
            media_feedback_set(bound?"Haz uno de tus gestos guardados.":"Preajuste: giro rapido para latigo.");
        }
    }else if(page==EFFECT_DETAIL&&a==EFFECT_LEARN){
        if(media_training){media_disarm();media_feedback_set("Aprendizaje cancelado.");}
        else if(playing)media_feedback_set("Deten el sonido primero.");
        else{
            media_training=true;media_arm_until=tools_now()+25000000ULL;
            media_backup=media_bank;
            don_gesture_train(&media_gesture,media_slot);
            media_feedback_set("Deja la muneca quieta un instante.");
        }
    }else if(page==EFFECT_DETAIL&&a==EFFECT_TRY&&!media_training) {
        (void)media_begin(media_slot,0);
    }else if(page==EFFECT_DETAIL&&a==EFFECT_FORGET&&!media_training){
        media_backup=media_bank;
        don_gesture_forget(&media_bank,media_slot);
        const bool ok=media_save();
        if(!ok)media_bank=media_backup;
        media_feedback_set(ok?"Gesto olvidado.":"No se pudo guardar el cambio.");
    }else if(page==STORY_MENU&&a==STORY_USB&&!playing){
        if(don_usb_voice_active()){
            don_usb_voice_cancel();media_feedback_set("Cancelando copia...");
        }else if(!outbox.sd)media_feedback_set("El reloj no detecta una microSD.");
        else if(don_usb_voice_start())media_feedback_set("En el PC, abre Cargar-Voz-Don.py.");
        else media_feedback_set("No se pudo abrir la copia por USB.");
    }else if(page==STORY_MENU&&a==STORY_SPEED&&!playing&&!don_usb_voice_active()){
        story_speed_next();
    }else if(page==STORY_MENU&&(a==STORY_DON||a==STORY_PARENT)&&!playing&&!don_usb_voice_active()){
        story_narrator=a==STORY_DON;story_scene=0;
        tool_open(STORY_PLAY);
        story_voice_pending=story_narrator;
        return true;
    }else if(page==STORY_MENU&&a==STORY_PREVIEW){
        (void)media_begin(DON_SFX_COUNT,DON_STORY_PREVIEW);
    }else if(page==STORY_PLAY&&a==STORY_PRIMARY){
        if(story_voice_pending||story_voice_active||playing||atomic_load(&tts_running))return true;
        if(media_begin(don_story_scenes[story_scene].effect,0))
            story_reaction_until=tools_now()+8000000ULL;
    }else if(page==STORY_PLAY&&a==STORY_NEXT){
        if(story_scene+1>=DON_STORY_SCENES){tool_open(STORY_MENU);return true;}
        story_scene++;
        story_reaction_until=0;
        story_voice_active=false;
        story_voice_pending=story_narrator;
        if(playing)atomic_store(&media_cancel,true);
        media_feedback_set("");
    }else return false;
    draw();return true;
}
static void media_tick(uint64_t now)
{
    if(!touch_down&&!slide_settling){
        const int result=atomic_load(&media_running)?0:atomic_exchange(&media_report,0);
        if(result&&media_page(page)&&!story_voice_pending){
            const char *message=result==DON_MEDIA_OK+1?"Audio terminado.":
                result==DON_MEDIA_MISSING+1?"No se encontro el audio.":
                result==DON_MEDIA_INVALID+1?"Audio incompleto o formato invalido.":
                result==DON_MEDIA_OUTPUT_FAILED+1?"No sono. Revisa volumen y altavoz.":"Audio detenido.";
            media_feedback_set(message);draw();
        }
        if(page==STORY_PLAY&&story_reaction_until&&(!atomic_load(&media_running)||now>=story_reaction_until)){
            story_reaction_until=0;draw();
        }
        if(page==STORY_PLAY&&!atomic_load(&media_running)){
            if(story_voice_active){story_voice_active=false;draw();}
            if(story_voice_pending&&!screen_idle.panel_off&&!atomic_load(&tts_running)){
                story_voice_pending=false;
                story_voice_active=media_begin(DON_SFX_COUNT,story_scene+1);
                draw();
            }
        }
    }
    static don_usb_status_t shown=0;
    static unsigned shown_count;
    const don_usb_status_t usb=don_usb_voice_status();
    const unsigned n=don_usb_voice_count();
    if(page==STORY_MENU&&!touch_down&&!slide_settling&&(usb!=shown||n!=shown_count)){
        shown=usb;shown_count=n;
        if(usb==DON_USB_WAITING)media_feedback_set("En el PC, abre Cargar-Voz-Don.py.");
        else if(usb==DON_USB_COPYING){
            char progress[36];
            snprintf(progress,sizeof(progress),"Copiando voz: %u de 7",n);
            media_feedback_set(progress);
        }else if(usb==DON_USB_DONE)media_feedback_set("Voz copiada. Ya puedes probarla.");
        else if(usb==DON_USB_FAILED)media_feedback_set("Copia incompleta. Vuelve a intentar.");
        else if(usb==DON_USB_STOPPED)media_feedback_set("Copia cancelada.");
        draw();
    }
    if((media_training||media_listening)&&now>=media_arm_until){
        const bool trained=media_training;
        media_disarm();
        media_feedback_set(trained?"Se acabo el tiempo. Vuelve a probar.":"Gestos desactivados por tiempo.");
        draw();
    }
}
static bool media_needs_imu(void){return media_training||media_listening;}
static void media_motion(const don_imu_sample_t *sample,don_imu_result_t state,uint64_t now)
{
    if(state==DON_IMU_UNAVAILABLE||state==DON_IMU_IO_ERROR){
        media_disarm();media_feedback_set("No se pudo leer el sensor.");draw();return;
    }
    if(state!=DON_IMU_OK)return;
    unsigned slot=0;
    don_gesture_event_t ev=don_gesture_feed(&media_gesture,&media_bank,sample,now/1000ULL,&slot);
    if(media_training){
        if(ev!=DON_GESTURE_NONE)tool_changed(media_step,media_gesture.has_first?"GESTO 2 DE 2":"GESTO 1 DE 2");
        if(ev==DON_GESTURE_READY)media_feedback_set(media_gesture.has_first?"Repite el mismo gesto.":"Haz el gesto ahora.");
        else if(ev==DON_GESTURE_REPEAT){
            media_arm_until=now+25000000ULL;
            media_feedback_set("Primera toma. Deja la muneca quieta.");
        }
        else if(ev==DON_GESTURE_RETRY)media_feedback_set("No coincidio. Pausa y prueba otra vez.");
        else if(ev==DON_GESTURE_DUPLICATE)media_feedback_set("Se parece a otro gesto. Prueba uno distinto.");
        else if(ev==DON_GESTURE_SAVED){
            const bool ok=media_save();
            if(!ok)media_bank=media_backup;
            media_disarm();
            media_feedback_set(ok?"Gesto guardado. Activalo en Sonidos.":"No se guardo el gesto. Reintenta.");
            draw();
        }
    }else if(media_listening){
        bool bound=false;
        for(unsigned i=0;i<DON_SFX_COUNT;i++)bound|=don_gesture_bound(&media_bank,i);
        const bool preset=!bound&&don_imu_gesture_update(&whip_gesture,sample,now/1000ULL);
        if((ev==DON_GESTURE_FIRED||preset)&&!atomic_load(&media_running)&&!touch_down&&!slide_settling)
            (void)media_begin(preset?0:slot,0);
    }
}
