/* Don shell. Keep the default routes available by touch without moving gestures. */
static void left_label(lv_obj_t *parent,const char *name,const lv_font_t *font,uint32_t color,int x,int y,int w)
{
    lv_obj_t *label=text(parent,name,font,color,x,y,w);
    lv_obj_set_style_text_align(label,LV_TEXT_ALIGN_LEFT,0);
}
static void section_label(const char *name,int y)
{
    left_label(screen,name,&lv_font_montserrat_16,DON_GOLD,42,y,326);
}
static void shell_card(const char *icon,const char *title,const char *detail,Action act,int y)
{
    lv_obj_t *b=ui_button(NULL,act,36,y,338,60,UI_SECONDARY);
    lv_obj_set_style_bg_opa(b,LV_OPA_TRANSP,0);
    lv_obj_set_style_bg_opa(b,LV_OPA_COVER,LV_STATE_PRESSED);
    lv_obj_set_style_border_width(b,0,0);
    text(b,icon,&lv_font_montserrat_20,DON_ACCENT,2,19,32);
    left_label(b,title,&lv_font_montserrat_20,DON_TEXT,45,7,245);
    left_label(b,detail,&lv_font_montserrat_14,DON_MUTED,45,34,253);
    text(b,LV_SYMBOL_RIGHT,&lv_font_montserrat_14,DON_MUTED,308,20,22);
    block(b,45,58,286,1,DON_EDGE,0);
}
static void shell_home(bool is_busy,bool configured,bool retry,unsigned pending,const char *status_line,
                       const char *alert,Action alert_action,bool countdown_active)
{
    (void)countdown_active;
    const bool notices=pending||alert||(status_line&&*status_line);
    lv_obj_t *menu=ui_button(LV_SYMBOL_BARS,HOME_MENU,35,notices?270:304,56,56,UI_SECONDARY);
    lv_obj_set_style_bg_opa(menu,LV_OPA_TRANSP,0);
    lv_obj_set_style_bg_opa(menu,LV_OPA_COVER,LV_STATE_PRESSED);
    lv_obj_set_style_border_width(menu,0,0);
    if(alert){
        const char *short_alert=alert_action==MENU_WORK?"Calendario":alert_action==OPEN_COUNTDOWN?"Tiempo cumplido":
            !strcmp(alert,"Prueba de aviso")?"Prueba de aviso":"Revisar foco";
        lv_obj_t *b=ui_button(short_alert,alert_action,35,328,172,44,alert_action==FOCUS_ACK?UI_SECONDARY:UI_ALERT);
        if(alert_action==FOCUS_ACK){
            lv_obj_set_style_bg_color(b,lv_color_hex(0x282044),0);
            lv_obj_set_style_border_color(b,lv_color_hex(0x9985CD),0);
            lv_obj_set_style_text_color(lv_obj_get_child(b,0),lv_color_hex(0xE2D6FF),0);
        }
    }
    if(pending){
        char queue[38];snprintf(queue,sizeof(queue),"%u por confirmar",pending);
        ui_button(queue,HOME_OUTBOX,35,alert?373:342,172,44,UI_SECONDARY);
    }else if(!alert&&status_line&&*status_line){
        lv_obj_t *l=text(screen,status_line,&lv_font_montserrat_16,DON_WARN,35,344,170);
        lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_LEFT,0);
        lv_label_set_long_mode(l,LV_LABEL_LONG_DOT);
        lv_obj_set_height(l,20);
    }
    if(!is_busy){
        const char *label=retry?"Revisar pendiente":configured?LV_SYMBOL_PLUS "  Nueva tarea":"Probar microfono";
        ui_button(label,retry?OPEN_DRAFT:configured?GO_NEW:RECORD,34,alert&&pending?421:407,342,alert&&pending?57:66,UI_MAIN);
    }
}

static void shell_settings(unsigned brightness,unsigned idle,bool mic_on)
{
    static const char *const levels[]={"Brillo: bajo","Brillo: medio","Brillo: alto"};
    char screen_time[26];snprintf(screen_time,sizeof(screen_time),"Pantalla: %u s",idle);
    section_label("CONEXIONES",112);
    ui_button(LV_SYMBOL_WIFI "  Wi-Fi",OPEN_WIFI,42,135,158,46,UI_SECONDARY);
    ui_button("Bluetooth",MANDO_OPEN,210,135,158,46,UI_SECONDARY);

    section_label("PANTALLA Y AUDIO",193);
    ui_button(levels[brightness<3?brightness:0],BRIGHT,42,216,158,46,UI_SECONDARY);
    ui_button(screen_time,SCREEN_TIMEOUT,210,216,158,46,UI_SECONDARY);
    ui_button(mic_on?"Mic: activo":"Mic: apagado",TOGGLE_MIC,42,269,158,46,UI_SECONDARY);
    ui_button("Sonido",OPEN_SOUND,210,269,158,46,UI_SECONDARY);

    section_label("PRUEBAS",329);
    ui_button("Probar reloj",OPEN_HARDWARE,42,352,158,46,UI_SECONDARY);
    ui_button("Google Sheets",OPEN_SHEETS_TEST,210,352,158,46,UI_SECONDARY);
    ui_button("Diagnostico",OPEN_DIAGNOSTIC,42,410,158,48,UI_SECONDARY);
    ui_button(LV_SYMBOL_LEFT "  Volver",BACK,210,410,158,48,UI_SECONDARY);
}
static void shell_don_menu(void)
{
    shell_card(LV_SYMBOL_OK,"Elegir foco de hoy","Marca hasta 5 tareas",FOCUS_OPEN,123);
    shell_card(LV_SYMBOL_DIRECTORY,"Herramientas","Cuentos, sonidos, mando y QR",OPEN_TOOLS,195);
    shell_card(LV_SYMBOL_BARS,"Mas opciones","Tareas, avisos y solo reloj",OPEN_EXTRA,267);
    ui_button("Cronometro",OPEN_STOPWATCH,42,343,158,48,UI_SECONDARY);
    ui_button("Temporizador",OPEN_COUNTDOWN,210,343,158,48,UI_SECONDARY);
    ui_button(LV_SYMBOL_SETTINGS "  Ajustes",HOME_SETTINGS,42,421,158,51,UI_SECONDARY);
    ui_button(LV_SYMBOL_LEFT "  Volver",BACK,210,421,158,51,UI_SECONDARY);
}
static void shell_tools(void)
{
    shell_card(LV_SYMBOL_IMAGE,"Cuentos","Historias para tocar",STORY_OPEN,113);
    shell_card(LV_SYMBOL_LIST,"Mi PC","CPU y memoria",PC_OPEN,176);
    shell_card(LV_SYMBOL_KEYBOARD,"Mando y mouse","Control Bluetooth",MANDO_OPEN,239);
    shell_card(LV_SYMBOL_AUDIO,"Sonidos","Efectos y gestos",WHIP_OPEN,302);
    shell_card(LV_SYMBOL_FILE,"Mi QR","Contacto o enlace",QR_OPEN,365);
}
