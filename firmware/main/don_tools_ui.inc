/* Don 3.5 touch-first tool views. Include after the main LVGL primitives. */
#include "don_share_qr.h"
#include "don_touchpad.h"

static don_wifi_scan_snapshot_t nearby;
static uint32_t wifi_revision_drawn;
static don_mando_state_t mando_drawn;
static bool mando_paused,mouse_drawn;
static don_touchpad_t controller_pad;
static bool mando_section(Page p){return p==MANDO||p==MANDO_TOOLS||p==MANDO_SLIDES||p==MANDO_PAD;}
static bool controller_ready(void){return don_mando_state()==DON_MANDO_READY||don_mando_mouse_ready();}
static void pad_reset(void){don_touchpad_cancel(&controller_pad);don_mando_mouse_clear();}
static char motion_status[108];
static unsigned screen_pattern, touch_points;
static uint64_t qr_expire;
static void tool_changed(lv_obj_t *label,const char *value)
{
    if(label&&strcmp(lv_label_get_text(label),value))lv_label_set_text(label,value);
}
static uint64_t tools_now(void){return (uint64_t)esp_timer_get_time();}
static void media_restore(void);
static void media_leave(Page from,Page to);
static void pc_view_restore(nvs_handle_t h);
static void tools_restore(void)
{
    media_restore();
    don_timer_init(&stopwatch,false);
    don_timer_init(&countdown,true);
    (void)don_timer_set(&countdown,0,5,0);
    if(!nvs_ready)return;
    nvs_handle_t h;
    if(nvs_open("don_tools",NVS_READONLY,&h)==ESP_OK){
        size_t n=sizeof(qr_label);(void)nvs_get_str(h,"qr_name",qr_label,&n);
        n=sizeof(qr_number);(void)nvs_get_str(h,"qr_tel",qr_number,&n);
        n=sizeof(qr_link);(void)nvs_get_str(h,"qr_url",qr_link,&n);
        pc_view_restore(h);
        nvs_close(h);
    }
}
static bool qr_save(Action field,const char *value)
{
    char *dst=field==QR_EDIT_NAME?qr_label:field==QR_EDIT_TEL?qr_number:qr_link;
    size_t cap=field==QR_EDIT_NAME?sizeof(qr_label):field==QR_EDIT_TEL?sizeof(qr_number):sizeof(qr_link);
    if(strlen(value)>=cap||strpbrk(value,"\r\n")||(field==QR_EDIT_LINK&&value[0]&&!don_qr_link_ok(value)))return false;
    if(nvs_ready){
        nvs_handle_t h;
        if(nvs_open("don_tools",NVS_READWRITE,&h)!=ESP_OK)return false;
        const char *key=field==QR_EDIT_NAME?"qr_name":field==QR_EDIT_TEL?"qr_tel":"qr_url";
        bool ok=nvs_set_str(h,key,value)==ESP_OK&&nvs_commit(h)==ESP_OK;
        nvs_close(h);
        if(!ok)return false;
    }
    copy_text(dst,cap,value);
    return true;
}
static void book_leave(Page from,Page to);
static void tool_leave(Page to)
{
    if((page==PC_VIEW||page==PC_EXCEL)&&to!=page)don_pc_stop();
    if(page==MANDO_PAD&&to!=MANDO_PAD)pad_reset();
    if(mando_section(page)&&!mando_section(to)){don_mando_close();mando_confirm=false;}
    media_leave(page,to);
    book_leave(page,to);
    if((page==TASK_AUDIO||page==SOUND_SETTINGS)&&to!=page)atomic_store(&tts_cancel,true);
    if(page==QR_SHOW&&to!=QR_SHOW){qr_expire=0;apply_brightness();}
}
static void tool_open(Page to)
{
    tool_leave(to);
    const bool entering_mando=mando_section(to)&&!mando_section(page);
    page=to;note("");
    if(to==WIFI_SCAN){
        wifi_page=0;
        if(!wifi_join_tracking&&!don_wifi_scan_active())(void)don_wifi_scan_start();
    }
    if(to==MANDO)mando_confirm=false;
    if(entering_mando){mando_paused=false;(void)don_mando_open();}
    if(to==QR_SHOW){qr_expire=tools_now()+30000000ULL;set_qr_brightness();}
    if(to==TASK_AUDIO||to==SOUND_SETTINGS)atomic_store(&tts_outcome,0);
    if(to==MOTION_TEST)copy_text(motion_status,sizeof(motion_status),"Leyendo sensor...");
    if(to==SCREEN_TEST){screen_pattern=0;touch_points=0;}
    draw();
}
static bool tts_should_stop(void){return atomic_load(&tts_cancel);}
static void tts_request(const char *message)
{
    if(atomic_load(&tts_running)||atomic_load(&media_running)){note("Deten la lectura actual primero.");return;}
    if(!sound_volume){note("Sube el volumen para oir la voz.");return;}
    if(!message[0]){note("No hay texto para leer.");return;}
    size_t n=strlen(message);
    if(n>=sizeof(tts_message))n=sizeof(tts_message)-1;
    while(n&&((unsigned char)message[n]&0xc0)==0x80)n--;
    memcpy(tts_message,message,n);tts_message[n]=0;
    atomic_store(&tts_cancel,false);atomic_store(&tts_outcome,0);atomic_store(&tts_running,true);
    Job j={.kind=TTS_PLAY,.volume=sound_volume};
    if(xQueueSend(jobs,&j,0)!=pdPASS){atomic_store(&tts_running,false);note("Audio ocupado. Reintenta.");}
    else if(message[n])note("Leyendo el comienzo de esta descripcion.");
}
static void tool_title(const char *s){left_label(screen,s,&lv_font_montserrat_32,ink,34,66,342);}
static void tool_back(void){ui_button("Volver",BACK,42,433,326,50,UI_SECONDARY);}
static void tool_anim_state(lv_obj_t *obj,bool enabled)
{
    if(!enabled){
        lv_obj_add_state(obj,LV_STATE_DISABLED);
        lv_obj_set_style_recolor_opa(obj,LV_OPA_TRANSP,LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(obj,lv_color_hex(0x26353D),LV_STATE_DISABLED);
        lv_obj_set_style_border_color(obj,lv_color_hex(DON_EDGE),LV_STATE_DISABLED);
        unsigned n=(unsigned)lv_obj_get_child_count(obj);
        for(unsigned i=0;i<n;i++)lv_obj_set_style_text_color(lv_obj_get_child(obj,(int32_t)i),lv_color_hex(DON_MUTED),0);
    }
}
static void timer_show(uint64_t now)
{
    don_timer_t *t=page==STOPWATCH?&stopwatch:&countdown;
    uint32_t secs=don_timer_display(t,now);
    char v[24];snprintf(v,sizeof(v),"%02lu:%02lu:%02lu",(unsigned long)(secs/3600),
          (unsigned long)((secs/60)%60),(unsigned long)(secs%60));
    tool_changed(timer_label,v);
}
static const char *mando_text(don_mando_state_t state)
{
    switch(state){
        case DON_MANDO_STARTING:return "Iniciando Bluetooth...";
        case DON_MANDO_WAIT_PAIR:return "Pulsa Emparejar para vincular el PC.";
        case DON_MANDO_ADVERTISING:return don_mando_has_peer()?"Buscando el PC vinculado":"En el PC, agrega Don Mando.";
        case DON_MANDO_CONNECTING:return "Conectando al PC...";
        case DON_MANDO_READY:return "PC conectado";
        case DON_MANDO_ERROR:return "Reinicia el reloj para recuperar Bluetooth.";
        case DON_MANDO_RETRY:return "No se pudo anunciar. Pulsa Reintentar.";
        case DON_MANDO_OFF:return "Mando desconectado.";
        default:return "Pulsa Emparejar para vincular el PC.";
    }
}
static void wifi_row(const don_wifi_scan_ap_t *ap,unsigned row,int y)
{
    char label[64];
    char ssid[36];don_screen_text(ssid,sizeof(ssid),ap->ssid);
    const bool usable=ap->security!=DON_WIFI_SCAN_OTHER;
    lv_obj_t *b=ui_button(NULL,(Action)(WIFI_CHOICE+row),35,y,340,53,UI_SECONDARY);
    lv_obj_t *name=text(b,ssid,&lv_font_montserrat_18,ink,12,5,312);
    lv_obj_set_style_text_align(name,LV_TEXT_ALIGN_LEFT,0);
    lv_label_set_long_mode(name,LV_LABEL_LONG_DOT);lv_obj_set_height(name,23);
    snprintf(label,sizeof(label),"%s   %d dBm",ap->security==DON_WIFI_SCAN_OPEN?"Abierta":
        usable?"Protegida":"No compatible",ap->rssi);
    lv_obj_t *sig=text(b,label,&lv_font_montserrat_16,usable?soft:DON_WARN,12,28,312);
    lv_obj_set_style_text_align(sig,LV_TEXT_ALIGN_LEFT,0);
    tool_anim_state(b,usable);
}
#include "don_media_ui.inc"
#include "don_books_ui.inc"
static void pad_touch(lv_event_t *e)
{
    if(page!=MANDO_PAD||!don_mando_mouse_ready()){don_touchpad_cancel(&controller_pad);return;}
    lv_event_code_t code=lv_event_get_code(e);
    if(code==LV_EVENT_PRESS_LOST){don_touchpad_cancel(&controller_pad);return;}
    lv_indev_t *dev=lv_indev_active();
    if(!dev){don_touchpad_cancel(&controller_pad);return;}
    lv_point_t p;
    lv_indev_get_point(dev,&p);
    if(code==LV_EVENT_PRESSED)don_touchpad_begin(&controller_pad,p.x,p.y,lv_tick_get());
    else if(code==LV_EVENT_PRESSING){
        int dx,dy;
        if(don_touchpad_move(&controller_pad,p.x,p.y,&dx,&dy))(void)don_mando_mouse_move(dx,dy);
    }else if(code==LV_EVENT_RELEASED){
        if(don_touchpad_release(&controller_pad,lv_tick_get()))(void)don_mando_mouse_click(false);
    }
}

#include "don_pc_ui.inc"

static bool tools_render(void)
{
    media_line=media_step=NULL;
    if(book_render()||media_render())return true;
    if(page==PC_VIEW||page==PC_EXCEL){
        if(page==PC_EXCEL)pc_excel_render();else pc_view_render();
    }else if(page==EXTRA_MENU){
        tool_title("Mas opciones");
        ui_button("Tareas",MENU_TASKS,42,123,326,53,UI_SECONDARY);
        ui_button("Mis prioridades",MENU_PRIORITIES,42,188,326,53,UI_SECONDARY);
        ui_button("Proximos eventos",MENU_WORK,42,253,326,53,UI_SECONDARY);
        ui_button(focus_demo_armed?"Cancelar aviso":"Probar aviso de revision",focus_demo_armed?FOCUS_DEMO_CANCEL:FOCUS_DEMO,42,318,326,53,UI_SECONDARY);
        ui_button("Solo reloj",CLOCK_ONLY_TOGGLE,42,379,326,47,UI_SECONDARY);
        tool_back();
    }else if(page==TOOLS){
        tool_title("Herramientas");
        shell_tools();
        tool_back();
    }else if(page==STOPWATCH||page==COUNTDOWN){
        const bool ct=page==COUNTDOWN;
        don_timer_t *t=ct?&countdown:&stopwatch;
        tool_title(ct?"Temporizador":"Cronometro");
        timer_label=text(screen,"",&lv_font_montserrat_48,ink,21,171,368);
        timer_show(tools_now());
        if(ct&&!t->running&&!t->finished&&t->elapsed_us==0){
            const char *units[]={"HORAS","MIN","SEG"};
            for(unsigned i=0;i<3;i++){
                int x=39+(int)i*114;
                ui_button("+",(Action)(TIMER_H_PLUS+i),x,113,104,48,UI_SECONDARY);
                text(screen,units[i],&lv_font_montserrat_16,soft,x,226,104);
                ui_button("-",(Action)(TIMER_H_MINUS+i),x,249,104,48,UI_SECONDARY);
            }
        }else text(screen,t->finished?"Tiempo cumplido":t->running?"En marcha":t->elapsed_us?"En pausa":"Listo",&lv_font_montserrat_20,t->finished?DON_WARN:soft,34,235,342);
        lv_obj_t *go=ui_button(t->running?"Pausar":t->finished?"Repetir":t->elapsed_us?"Reanudar":"Iniciar",TIMER_TOGGLE,42,321,183,58,UI_MAIN);
        tool_anim_state(go,!ct||t->preset_us>0);
        ui_button("Reiniciar",TIMER_RESET,235,321,133,58,UI_SECONDARY);
        if(ct&&!t->running&&!t->finished&&t->elapsed_us==0){
            ui_button("1 min",TIMER_1M,42,385,102,44,UI_SECONDARY);
            ui_button("5 min",TIMER_5M,154,385,102,44,UI_SECONDARY);
            ui_button("15 min",TIMER_15M,266,385,102,44,UI_SECONDARY);
        }
        if(ct&&timer_notice)ui_button("Entendido",TIMER_DISMISS,42,432,326,50,UI_MAIN);
        else tool_back();
    }else if(page==WIFI_SCAN){
        tool_title("Redes Wi-Fi");
        don_wifi_scan_snapshot(&nearby);wifi_revision_drawn=nearby.revision;
        unsigned pages=(nearby.count+3)/4;if(!pages)pages=1;
        if(wifi_page>=pages)wifi_page=pages-1;
        if(wifi_join_tracking||status[0])text(screen,status[0]?status:"Conectando...",&lv_font_montserrat_16,DON_WARN,34,109,342);
        else if(nearby.stage==DON_WIFI_SCAN_RUNNING)text(screen,"Buscando redes de 2.4 GHz...",&lv_font_montserrat_18,soft,34,111,342);
        else if(nearby.stage==DON_WIFI_SCAN_FAILED)text(screen,"No se pudo buscar. Pulsa Buscar.",&lv_font_montserrat_16,DON_WARN,34,111,342);
        else if(!nearby.count)text(screen,"No hay redes visibles.",&lv_font_montserrat_18,soft,34,112,342);
        else text(screen,"Elige una red",&lv_font_montserrat_18,soft,34,110,342);
        for(unsigned i=0;i<4&&4*wifi_page+i<nearby.count;i++)wifi_row(&nearby.ap[4*wifi_page+i],i,151+(int)i*55);
        if(pages>1){
            char sub[18];snprintf(sub,sizeof(sub),"%u / %u",wifi_page+1,pages);
            tool_anim_state(ui_button(LV_SYMBOL_LEFT,WIFI_PREV,39,376,59,45,UI_SECONDARY),wifi_page>0);
            text(screen,sub,&lv_font_montserrat_16,soft,102,392,60);
            tool_anim_state(ui_button(LV_SYMBOL_RIGHT,WIFI_NEXT,168,376,59,45,UI_SECONDARY),wifi_page+1<pages);
        }
        tool_anim_state(ui_button("Buscar",WIFI_SEARCH,236,376,132,45,UI_MAIN),nearby.stage!=DON_WIFI_SCAN_RUNNING&&!wifi_join_tracking);
        ui_button("Volver",BACK,42,432,155,50,UI_SECONDARY);
        tool_anim_state(ui_button("Red oculta",WIFI_MANUAL,208,432,160,50,UI_SECONDARY),!wifi_join_tracking);
    }else if(page==QR_TOOLS){
        tool_title("Mi QR");
        text(screen,"Muestra solo lo que quieras compartir.",&lv_font_montserrat_18,soft,35,121,340);
        ui_button("Contacto",QR_CONTACT,42,190,326,63,UI_MAIN);
        ui_button("Enlace",QR_LINK,42,269,326,63,UI_SECONDARY);
        tool_back();
    }else if(page==QR_SETUP){
        tool_title(qr_contact?"Contacto":"Enlace");
        if(qr_contact){
            ui_button(qr_label[0]?"Editar nombre":"Escribir nombre",QR_EDIT_NAME,42,135,326,56,UI_SECONDARY);
            ui_button(qr_number[0]?"Editar telefono":"Escribir telefono",QR_EDIT_TEL,42,207,326,56,UI_SECONDARY);
        }else ui_button(qr_link[0]?"Editar enlace":"Escribir enlace",QR_EDIT_LINK,42,158,326,56,UI_SECONDARY);
        banner(status,278,53);
        ui_button("Mostrar QR",QR_DISPLAY,42,350,326,59,UI_MAIN);
        tool_back();
    }else if(page==QR_SHOW){
        tool_title(qr_contact?"Mi contacto":"Mi enlace");
        char payload[280];
        if(qr_contact){if(!don_qr_vcard(payload,sizeof(payload),qr_label,qr_number))payload[0]=0;}
        else copy_text(payload,sizeof(payload),qr_link);
        lv_obj_t *q=lv_qrcode_create(screen);
        lv_qrcode_set_size(q,250);
        lv_qrcode_set_dark_color(q,lv_color_hex(0x102029));lv_qrcode_set_light_color(q,lv_color_white());
        lv_qrcode_set_quiet_zone(q,true);lv_obj_set_pos(q,80,127);
        if(!payload[0]||lv_qrcode_update(q,payload,(uint32_t)strlen(payload))!=LV_RESULT_OK){
            lv_obj_delete(q);text(screen,"No se pudo mostrar el QR.",&lv_font_montserrat_20,DON_BAD,40,216,330);
        }else text(screen,"Escanea con tu camara",&lv_font_montserrat_18,soft,38,389,334);
        tool_back();
    }else if(page==MANDO){
        tool_title("Bluetooth");
        mando_drawn=don_mando_state();mouse_drawn=don_mando_mouse_ready();
        const bool ready=controller_ready();
        text(screen,ready?LV_SYMBOL_OK "  PC conectado":mando_text(mando_drawn),
             &lv_font_montserrat_18,ready?DON_ACCENT:soft,34,117,342);
        if(mando_confirm){
            text(screen,"Olvidar el vinculo con el PC?", &lv_font_montserrat_20,ink,37,190,336);
            ui_button("Olvidar",MANDO_CONFIRM_FORGET,42,286,326,55,UI_ALERT);
        }else{
            const bool active=!mando_paused&&(ready||mando_drawn==DON_MANDO_CONNECTING||mando_drawn==DON_MANDO_ADVERTISING);
            if(ready)ui_button("Abrir controles  " LV_SYMBOL_RIGHT,MANDO_MODES,42,230,326,66,UI_MAIN);
            else{
                lv_obj_t *link=ui_button(active?"Cancelar conexion":mando_drawn==DON_MANDO_RETRY?"Reintentar":
                    don_mando_has_peer()?"Conectar":"Emparejar",
                    active?MANDO_DISCONNECT:MANDO_PAIR,42,230,326,66,UI_MAIN);
                tool_anim_state(link,mando_drawn!=DON_MANDO_ERROR);
            }
            if(ready)ui_button("Desconectar",MANDO_DISCONNECT,42,319,158,52,UI_SECONDARY);
            if(don_mando_has_peer())ui_button("Olvidar PC",MANDO_FORGET,212,319,156,52,UI_SECONDARY);
        }
        remote_label=text(screen,status,&lv_font_montserrat_20,DON_WARN,33,166,344);
        tool_back();
    }else if(page==MANDO_TOOLS){
        tool_title("Control del PC");
        mando_drawn=don_mando_state();mouse_drawn=don_mando_mouse_ready();
        text(screen,controller_ready()?LV_SYMBOL_OK "  PC conectado":"Enlace no disponible",
             &lv_font_montserrat_18,controller_ready()?DON_ACCENT:DON_WARN,34,119,342);
        tool_anim_state(ui_button("Presentacion",MANDO_SLIDE_VIEW,42,180,326,68,UI_MAIN),mando_drawn==DON_MANDO_READY);
        tool_anim_state(ui_button("Mousepad",MANDO_PAD_VIEW,42,267,326,68,UI_SECONDARY),mouse_drawn);
        if(!mouse_drawn&&mando_drawn==DON_MANDO_READY)
            text(screen,"Si el mouse no aparece, vuelve a emparejar.",&lv_font_montserrat_16,soft,35,355,340);
        ui_button("Volver",BACK,42,433,326,49,UI_SECONDARY);
    }else if(page==MANDO_SLIDES){
        tool_title("Presentacion");
        mando_drawn=don_mando_state();mouse_drawn=don_mando_mouse_ready();
        text(screen,mando_drawn==DON_MANDO_READY?"Abre tu presentacion en el PC.":"Sin enlace para presentacion.",
             &lv_font_montserrat_18,mando_drawn==DON_MANDO_READY?soft:DON_WARN,34,114,342);
        tool_anim_state(ui_button("Siguiente  " LV_SYMBOL_RIGHT,MANDO_NEXT,42,174,326,98,UI_MAIN),mando_drawn==DON_MANDO_READY);
        tool_anim_state(ui_button(LV_SYMBOL_LEFT "  Anterior",MANDO_PREV,42,292,326,94,UI_SECONDARY),mando_drawn==DON_MANDO_READY);
        tool_back();
    }else if(page==MANDO_PAD){
        tool_title("Mousepad");
        mando_drawn=don_mando_state();mouse_drawn=don_mando_mouse_ready();
        text(screen,mouse_drawn?"Desliza para mover. Toca para clic.":"Mouse sin conexion.",
             &lv_font_montserrat_16,mouse_drawn?soft:DON_WARN,34,112,342);
        lv_obj_t *pad=block(screen,32,141,346,227,DON_SURFACE,20);
        lv_obj_set_style_border_color(pad,lv_color_hex(DON_EDGE),0);
        lv_obj_set_style_border_width(pad,1,0);
        lv_obj_set_style_bg_color(pad,lv_color_hex(DON_SURFACE_2),LV_STATE_PRESSED);
        lv_obj_add_flag(pad,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(pad,LV_OBJ_FLAG_GESTURE_BUBBLE|LV_OBJ_FLAG_SCROLLABLE);
        text(pad,"+", &lv_font_montserrat_48,mouse_drawn?DON_ACCENT:DON_MUTED,0,82,346);
        lv_obj_add_event_cb(pad,pad_touch,LV_EVENT_PRESSED,NULL);
        lv_obj_add_event_cb(pad,pad_touch,LV_EVENT_PRESSING,NULL);
        lv_obj_add_event_cb(pad,pad_touch,LV_EVENT_PRESS_LOST,NULL);
        lv_obj_add_event_cb(pad,pad_touch,LV_EVENT_RELEASED,NULL);
        ui_button("Volver",BACK,32,413,154,62,UI_SECONDARY);
        tool_anim_state(ui_button("Clic derecho",MANDO_RIGHT_CLICK,196,413,182,62,UI_SECONDARY),mouse_drawn);
    }else if(page==HARDWARE_TEST){
        tool_title("Pruebas del reloj");
        ui_button("Movimiento",OPEN_MOTION,42,124,326,54,UI_MAIN);
        ui_button("Microfono",OPEN_MIC,42,190,158,51,UI_SECONDARY);
        ui_button("Sonido",OPEN_SOUND,210,190,158,51,UI_SECONDARY);
        ui_button("Pantalla",OPEN_SCREEN_TEST,42,255,158,51,UI_SECONDARY);
        ui_button("Wi-Fi",WIFI_SEARCH,210,255,158,51,UI_SECONDARY);
        ui_button("Bluetooth (Mando)",MANDO_OPEN,42,316,326,50,UI_SECONDARY);
        char summary[90];int p=don_battery_percent();
        if(p>=0)snprintf(summary,sizeof(summary),"Bateria %d%%  |  microSD: %s",p,outbox.sd?"detectada":"no detectada");
        else snprintf(summary,sizeof(summary),"Bateria sin lectura  |  SD: %s",outbox.sd?"detectada":"no detectada");
        text(screen,summary,&lv_font_montserrat_16,soft,31,376,348);
        text(screen,"Pulsa PWR para probar reposo.",&lv_font_montserrat_16,soft,31,401,348);
        tool_back();
    }else if(page==MOTION_TEST){
        tool_title("Movimiento");
        text(screen,"Gira el reloj para ver los ejes.",&lv_font_montserrat_18,soft,31,120,348);
        block(screen,34,176,342,156,DON_SURFACE,15);
        motion_label=text(screen,motion_status,&lv_font_montserrat_20,ink,44,203,322);
        tool_back();
    }else if(page==SCREEN_TEST){
        tool_title("Pantalla y toque");
        static const uint32_t color[]={0xF1F6FF,0xFF4949,0x4DE866,0x4F81FF,0x000000};
        static const char *name[]={"Blanco","Rojo","Verde","Azul","Negro"};
        block(screen,32,121,346,200,color[screen_pattern],10);
        for(unsigned k=0;k<4;k++)ui_button(touch_points&(1u<<k)?LV_SYMBOL_OK:"+",(Action)(TOUCH_1+k),
            43+240*(int)(k%2),135+116*(int)(k/2),84,55,touch_points&(1u<<k)?UI_MAIN:UI_SECONDARY);
        text(screen,name[screen_pattern],&lv_font_montserrat_16,soft,35,324,341);
        ui_button("Cambiar color",SCREEN_COLOR,42,365,326,50,UI_MAIN);
        tool_back();
    }else if(page==TASK_AUDIO){
        tool_title("Leer tarea");
        scroll_text(editing_task.name,34,121,342,107,&lv_font_montserrat_20);
        voice_status=text(screen,"",&lv_font_montserrat_16,soft,34,238,342);
        if(!atomic_load(&tts_running)&&status[0])text(screen,status,&lv_font_montserrat_16,DON_WARN,34,262,342);
        if(atomic_load(&tts_running))ui_button("Detener voz",STOP_TTS,42,305,326,56,UI_ALERT);
        else{
            ui_button("Leer titulo",READ_TASK,42,294,326,53,UI_MAIN);
            if(editing_task.description[0])ui_button("Leer descripcion",READ_TASK_BODY,42,359,326,53,UI_SECONDARY);
        }
        tool_back();
    }else return false;
    return true;
}

static bool tools_event(Action a)
{
    const uint64_t now=tools_now();
    if(a==BACK){
        Page target=page;
        switch(page){
            case EXTRA_MENU:target=DON_MENU;break;
            case TOOLS:target=tools_return;break;
            case STOPWATCH:case COUNTDOWN:target=extra_return;break;
            case QR_TOOLS:case WHIP:case BOOK_LIBRARY:case PC_VIEW:target=TOOLS;break;
            case PC_EXCEL:target=PC_VIEW;break;
            case STORY_MENU:case BOOK_PAGE:target=BOOK_LIBRARY;break;
            case EFFECT_DETAIL:target=WHIP;break;
            case STORY_PLAY:target=STORY_MENU;break;
            case MANDO:target=mando_return;break;
            case MANDO_TOOLS:target=MANDO;break;
            case MANDO_SLIDES:case MANDO_PAD:target=MANDO_TOOLS;break;
            case QR_SETUP:target=QR_TOOLS;break;
            case QR_SHOW:target=QR_SETUP;break;
            case WIFI_SCAN:target=wifi_return;break;
            case HARDWARE_TEST:target=SETTINGS;break;
            case MOTION_TEST:case SCREEN_TEST:target=HARDWARE_TEST;break;
            case TASK_AUDIO:target=TASK_EDIT;break;
            case SOUND_SETTINGS:target=sound_return;break;
            default:break;
        }
        if(target!=page){tool_open(target);return true;}
        return false;
    }
    if(a==PC_OPEN&&page==TOOLS){tool_open(PC_VIEW);return true;}
    if(pc_view_event(a)||book_event(a)||media_event(a))return true;
    if(a==OPEN_EXTRA&&page==DON_MENU){tool_open(EXTRA_MENU);return true;}
    if(a==OPEN_TOOLS&&page==DON_MENU){tools_return=page;tool_open(TOOLS);return true;}
    if((a==OPEN_STOPWATCH||a==OPEN_COUNTDOWN)&&(page==HOME||page==DON_MENU)){
        extra_return=page;tool_open(a==OPEN_STOPWATCH?STOPWATCH:COUNTDOWN);return true;
    }
    if(page==STOPWATCH||page==COUNTDOWN){
        don_timer_t *t=page==STOPWATCH?&stopwatch:&countdown;
        if(a==TIMER_TOGGLE){
            if(t->running)don_timer_pause(t,now);
            else{
                if(t->finished)don_timer_reset(t);
                if(t->countdown){timer_notice=false;timer_pending_tone=false;}
                (void)don_timer_start(t,now);
            }
        }else if(a==TIMER_RESET){
            don_timer_reset(t);
            if(t->countdown){timer_notice=false;timer_pending_tone=false;}
        }else if(a==TIMER_DISMISS){
            timer_notice=false;timer_pending_tone=false;
        }else if(t->countdown&&!t->running&&!t->finished&&t->elapsed_us==0&&a>=TIMER_1M&&a<=TIMER_15M){
            const unsigned presets[]={1,5,15};
            (void)don_timer_set(t,0,presets[a-TIMER_1M],0);
        }else if(t->countdown&&!t->running&&!t->finished&&t->elapsed_us==0&&
           a>=TIMER_H_PLUS&&a<=TIMER_S_MINUS){
            unsigned z=(unsigned)(t->preset_us/1000000ULL);
            unsigned val[]={z/3600,(z/60)%60,z%60};
            unsigned i=((unsigned)a-TIMER_H_PLUS)%3;
            unsigned max=i==0?99:59;
            val[i]=a<=TIMER_S_PLUS?(val[i]==max?0:val[i]+1):(val[i]==0?max:val[i]-1);
            (void)don_timer_set(t,val[0],val[1],val[2]);
        }else return false;
        draw();return true;
    }
    if(a==OPEN_HARDWARE&&page==SETTINGS){tool_open(HARDWARE_TEST);return true;}
    if(page==HARDWARE_TEST){
        if(a==OPEN_MOTION)tool_open(MOTION_TEST);
        else if(a==OPEN_SCREEN_TEST)tool_open(SCREEN_TEST);
        else if(a==WIFI_SEARCH){wifi_return=HARDWARE_TEST;tool_open(WIFI_SCAN);}
        else if(a==MANDO_OPEN){mando_return=HARDWARE_TEST;tool_open(MANDO);}
        else if(a==OPEN_MIC){mic_return=HARDWARE_TEST;tool_open(MIC_TEST);}
        else if(a==OPEN_SOUND){sound_return=HARDWARE_TEST;tool_open(SOUND_SETTINGS);}
        else return false;
        return true;
    }
    if(page==SCREEN_TEST&&(a==SCREEN_COLOR||(a>=TOUCH_1&&a<=TOUCH_4))){
        if(a==SCREEN_COLOR)screen_pattern=(screen_pattern+1)%5;
        else touch_points|=1u<<((unsigned)a-TOUCH_1);
        draw();return true;
    }
    if(page==WIFI_SCAN){
        if(a==WIFI_SEARCH&&!wifi_join_tracking){wifi_page=0;(void)don_wifi_scan_start();}
        else if(a==WIFI_MANUAL&&!wifi_join_tracking){
            wifi_open=false;wifi_ssid[0]=0;memset(wifi_pass,0,sizeof(wifi_pass));tool_open(WIFI_SETUP);
        }else if(a==WIFI_PREV&&wifi_page)wifi_page--;
        else if(a==WIFI_NEXT&&(wifi_page+1)*4<nearby.count)wifi_page++;
        else if((unsigned)a>=WIFI_CHOICE&&(unsigned)a<WIFI_CHOICE+4&&!wifi_join_tracking&&
                !don_wifi_scan_active()){
            unsigned i=4*wifi_page+(unsigned)a-WIFI_CHOICE;
            if(i<nearby.count&&nearby.ap[i].security!=DON_WIFI_SCAN_OTHER){
                copy_text(wifi_ssid,sizeof(wifi_ssid),nearby.ap[i].ssid);memset(wifi_pass,0,sizeof(wifi_pass));
                wifi_open=nearby.ap[i].security==DON_WIFI_SCAN_OPEN;
                if(wifi_open)tool_open(WIFI_SETUP);
                else{field_return=WIFI_SETUP;wifi_edit_secret=true;tool_open(FIELD_EDIT);}
            }
        }else return false;
        draw();return true;
    }
    if(a==QR_OPEN&&page==TOOLS){tool_open(QR_TOOLS);return true;}
    if(a==MANDO_OPEN&&(page==TOOLS||page==SETTINGS)){mando_return=page;tool_open(MANDO);return true;}
    if((a==QR_CONTACT||a==QR_LINK)&&page==QR_TOOLS){
        qr_contact=a==QR_CONTACT;tool_open(QR_SETUP);return true;
    }
    if(page==QR_SETUP&&(a==QR_EDIT_NAME||a==QR_EDIT_TEL||a==QR_EDIT_LINK)){
        qr_field=a;field_return=QR_SETUP;tool_open(FIELD_EDIT);return true;
    }
    if(page==FIELD_EDIT&&field_return==QR_SETUP&&a==APPLY_FIELD&&entry){
        if(qr_save(qr_field,lv_textarea_get_text(entry)))tool_open(QR_SETUP);
        else if(edit_keys)lv_label_set_text(edit_keys->page_text,qr_field==QR_EDIT_LINK?"Escribe un enlace http o https.":"Revisa el valor y su longitud.");
        return true;
    }
    if(page==QR_SETUP&&a==QR_DISPLAY){
        char tmp[280];
        bool ok=qr_contact?don_qr_vcard(tmp,sizeof(tmp),qr_label,qr_number):don_qr_link_ok(qr_link);
        if(ok)tool_open(QR_SHOW);
        else{note(qr_contact?"Completa nombre y telefono valido.":"Completa un enlace http o https.");draw();}
        return true;
    }
    if(page==MANDO_TOOLS){
        if(a==MANDO_SLIDE_VIEW&&don_mando_state()==DON_MANDO_READY)tool_open(MANDO_SLIDES);
        else if(a==MANDO_PAD_VIEW&&don_mando_mouse_ready())tool_open(MANDO_PAD);
        else return false;
        return true;
    }
    if(page==MANDO_PAD&&a==MANDO_RIGHT_CLICK){(void)don_mando_mouse_click(true);return true;}
    if(page==MANDO_SLIDES&&(a==MANDO_NEXT||a==MANDO_PREV)){
        (void)don_mando_arrow(a==MANDO_NEXT);return true;
    }
    if(page==MANDO){
        if(a==MANDO_MODES&&controller_ready()){tool_open(MANDO_TOOLS);return true;}
        if(a==MANDO_DISCONNECT){
            mando_paused=true;don_mando_close();note("");
        }else if(a==MANDO_PAIR){
            mando_paused=false;note("");
            if(!don_mando_open())note("Bluetooth no inicio. Reinicia el reloj.");
            else if(!don_mando_has_peer()&&!don_mando_pair())note("No se inicio el enlace. Reintenta.");
        }else if(a==MANDO_FORGET){if(don_mando_has_peer())mando_confirm=true;else note("Aun no hay un PC vinculado.");}
        else if(a==MANDO_CONFIRM_FORGET&&mando_confirm){
            mando_confirm=false;
            note(don_mando_forget()?"Solicitud enviada. Quita Don tambien en Windows.":"No se pudo pedir que olvide el PC.");
        }else return false;
        draw();return true;
    }
    if(page==TASK_EDIT&&a==OPEN_TASK_AUDIO){tool_open(TASK_AUDIO);return true;}
    if((page==TASK_AUDIO||page==SOUND_SETTINGS)&&a==STOP_TTS){
        atomic_store(&tts_cancel,true);note("Deteniendo...");draw();return true;
    }
    if(page==SOUND_SETTINGS&&a==TEST_VOICE){tts_request(tts_demo);draw();return true;}
    if(page==TASK_AUDIO&&(a==READ_TASK||a==READ_TASK_BODY)){
        tts_request(a==READ_TASK?editing_task.name:editing_task.description);draw();return true;
    }
    return false;
}

static void tools_tick(void)
{
    const uint64_t now=tools_now();
    pc_view_tick();
    book_tick();
    media_tick(now);
    if(don_timer_poll(&countdown,now)){
        timer_notice=true;timer_pending_tone=true;display_alert_pending=true;
        if(page==HOME||page==COUNTDOWN)draw();
    }
    if(timer_pending_tone&&!busy){
        if(!sound_enabled||!sound_volume)timer_pending_tone=false;
        else if(!atomic_load(&tts_running)&&!atomic_load(&media_running)){
            const Job ping={.kind=TONE_REVIEW,.volume=sound_volume};
            if(xQueueSend(jobs,&ping,0)==pdPASS)timer_pending_tone=false;
        }
    }
    if(timer_label&&(page==STOPWATCH||page==COUNTDOWN))timer_show(now);
    if(wifi_join_tracking){
        if(don_wifi_candidate_online()){
            bool ok=don_wifi_finish_join(true);
            wifi_join_tracking=false;
            if(page==WIFI_SCAN){note(ok?"Red conectada y guardada.":"No se guardo. Volviendo a la red anterior.");draw();}
        }else if(now-wifi_join_started>=18000000ULL){
            (void)don_wifi_finish_join(false);wifi_join_tracking=false;
            if(page==WIFI_SCAN){note("No conecto. Volviendo a la red anterior.");draw();}
        }
    }
    if(page==WIFI_SCAN&&!touch_down&&!slide_settling){
        don_wifi_scan_snapshot_t snap;don_wifi_scan_snapshot(&snap);
        if(wifi_revision_drawn!=snap.revision)draw();
    }
    if(mando_section(page)&&!touch_down&&!slide_settling){
        if(mando_drawn!=don_mando_state()||mouse_drawn!=don_mando_mouse_ready()){
            if(page==MANDO_PAD)pad_reset();
            draw();
        }
        const uint32_t pass=don_mando_passkey();
        if(page==MANDO&&remote_label){
            char line[48];
            if(pass)snprintf(line,sizeof(line),"PIN %06lu en Windows",(unsigned long)pass);
            else copy_text(line,sizeof(line),status);
            tool_changed(remote_label,line);
        }
    }
    if(page==QR_SHOW){
        if(qr_expire&&now>=qr_expire&&!touch_down&&!slide_settling)tool_open(QR_SETUP);
    }
    if((page==SOUND_SETTINGS||page==TASK_AUDIO)&&voice_status){
        bool speaking=atomic_load(&tts_running);
        const int v=atomic_load(&tts_outcome);
        tool_changed(voice_status,speaking?(atomic_load(&tts_cancel)?"Deteniendo...":"Don esta leyendo..."):
            v==1?"Lectura terminada.":v==2?"Lectura detenida.":v<0?"No se pudo reproducir la voz.":"");
        static bool before;
        if(before!=speaking&&!touch_down&&!slide_settling){before=speaking;draw();}
    }
}

static void tools_screen_power(bool off)
{
    if(off&&(page==PC_VIEW||page==PC_EXCEL))don_pc_stop();
    if(off&&page==BOOK_PAGE)atomic_store(&media_cancel,true);
    if(off&&page==BOOK_LIBRARY&&don_usb_books_selected()&&don_usb_voice_active())don_usb_voice_cancel();
    if(off&&media_page(page)){
        media_disarm();atomic_store(&media_cancel,true);
        if(page==STORY_MENU&&don_usb_voice_active())don_usb_voice_cancel();
        draw();
    }
    if(mando_section(page)){
        if(off){if(page==MANDO_PAD)pad_reset();don_mando_close();}
        else if(!mando_paused)(void)don_mando_open();
        draw();
    }
}
static void motion_tick(void)
{
    static bool active;
    if(screen_idle.panel_off||(page!=MOTION_TEST&&!media_needs_imu())){
        if(active){don_imu_sleep();active=false;}
        return;
    }
    uint64_t now=tools_now();
    active=true;
    don_imu_sample_t sample;
    don_imu_result_t state=don_imu_read(&sample);
    if(page==MOTION_TEST){
        if(state==DON_IMU_OK)snprintf(motion_status,sizeof(motion_status),
            "Aceleracion (mg)\nX %d  Y %d  Z %d\nGiro (grados/s)\nX %d  Y %d  Z %d",
            sample.ax,sample.ay,sample.az,sample.gx,sample.gy,sample.gz);
        else copy_text(motion_status,sizeof(motion_status),state==DON_IMU_NO_DATA?"Esperando muestra...":
            state==DON_IMU_UNAVAILABLE?"Sensor no disponible.":"Error al leer el sensor.");
        tool_changed(motion_label,motion_status);
    }else media_motion(&sample,state,now);
}
