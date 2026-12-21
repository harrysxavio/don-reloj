/* One request per tap, separate from the HID controller view. */
static uint8_t pc_view_seconds=20;
static bool pc_view_ram;
static don_pc_state_t pc_view_painted;
static unsigned pc_seq_painted;
static bool pc_excel_confirm,pc_excel_opened,pc_excel_run_request;
static void tool_open(Page to);
static bool pc_view_active(void)
{
    if(page!=PC_VIEW&&page!=PC_EXCEL)return false;
    const don_pc_state_t s=don_pc_snapshot(NULL);
    return s==DON_PC_WAIT||s==DON_PC_STREAM;
}
static void pc_view_restore(nvs_handle_t h)
{
    uint8_t s;
    if(nvs_get_u8(h,"pc_seconds",&s)==ESP_OK&&don_pc_seconds_ok(s))pc_view_seconds=s;
}
static void pc_view_format_ram(char *out,size_t cap,uint32_t mib)
{
    if(mib<1024)snprintf(out,cap,"%lu MB",(unsigned long)mib);
    else{
        const unsigned long tenths=(unsigned long)(((uint64_t)mib*10u+512u)/1024u);
        snprintf(out,cap,"%lu.%lu GB",tenths/10u,tenths%10u);
    }
}
static void pc_view_render(void)
{
    don_pc_sample_t s;
    pc_view_painted=don_pc_snapshot(&s);pc_seq_painted=s.sequence;
    const bool active=pc_view_painted==DON_PC_WAIT||pc_view_painted==DON_PC_STREAM;
    char CPU[20]="--",RAM[24]="--",ram_label[24]="RAM EN USO";
    if(s.sequence){
        snprintf(CPU,sizeof(CPU),"%u%%",s.cpu);
        pc_view_format_ram(RAM,sizeof(RAM),s.used_mib);
        if(s.total_mib>=1024)snprintf(ram_label,sizeof(ram_label),"RAM / %lu GB",(unsigned long)(((uint64_t)s.total_mib+512)/1024));
    }
    tool_title("Mi PC");
    text(screen,LV_SYMBOL_BLUETOOTH,&lv_font_montserrat_18,active?DON_ACCENT:DON_MUTED,342,28,32);
    left_label(screen,"CPU",&lv_font_montserrat_16,DON_MUTED,36,114,140);
    left_label(screen,ram_label,&lv_font_montserrat_16,DON_MUTED,211,114,155);
    left_label(screen,CPU,&lv_font_montserrat_32,ink,36,141,156);
    left_label(screen,RAM,&lv_font_montserrat_32,ink,211,141,162);
    lv_obj_t *cpu=ui_button("Mas CPU",PC_CPU,36,190,160,48,UI_SECONDARY);
    lv_obj_t *ram=ui_button("Mas RAM",PC_RAM,212,190,160,48,UI_SECONDARY);
    lv_obj_set_style_border_width(cpu,0,0);lv_obj_set_style_border_width(ram,0,0);
    lv_obj_set_style_bg_opa(pc_view_ram?cpu:ram,LV_OPA_TRANSP,0);
    lv_obj_set_style_text_color(lv_obj_get_child(pc_view_ram?ram:cpu,0),lv_color_hex(DON_ACCENT),0);
    for(unsigned i=0;i<3;i++){
        const don_pc_row_t *p=&s.rows[i+(pc_view_ram?3u:0u)];
        char value[20]="";
        if(s.sequence&&p->name[0]){
            if(pc_view_ram)pc_view_format_ram(value,sizeof(value),p->value);
            else snprintf(value,sizeof(value),"%lu.%lu%%",(unsigned long)(p->value/10),(unsigned long)(p->value%10));
        }
        const int y=252+28*i;
        lv_obj_t *name=text(screen,s.sequence&&p->name[0]?p->name:"-",&lv_font_montserrat_18,ink,40,y,221);
        lv_obj_set_style_text_align(name,LV_TEXT_ALIGN_LEFT,0);
        lv_label_set_long_mode(name,LV_LABEL_LONG_DOT);lv_obj_set_height(name,24);
        lv_obj_t *v=text(screen,value,&lv_font_montserrat_18,soft,269,y,97);
        lv_obj_set_style_text_align(v,LV_TEXT_ALIGN_RIGHT,0);
    }
    const char *label="Apagado hasta que pulses Medir.";
    char live[58];
    switch(pc_view_painted){
    case DON_PC_WAIT: label="Buscando el PC vinculado...";break;
    case DON_PC_STREAM:
        if(s.sequence){
            snprintf(live,sizeof(live),"En vivo  %u/%u  |  cada 5 s",s.sequence,pc_view_seconds/5);
            label=live;
        }else label="Primera lectura en 5 s.";
        break;
    case DON_PC_DONE: label="Medicion completa. Datos no en vivo.";break;
    case DON_PC_NO_PC: label="No responde. Abre Don PC en Windows.";break;
    case DON_PC_LOST: label="Conexion perdida. Lectura anterior.";break;
    case DON_PC_PAIR: label="Vincula el PC en Mando y mouse.";break;
    case DON_PC_STOP: label="Medicion detenida.";break;
    default:break;
    }
    left_label(screen,label,&lv_font_montserrat_16,active?DON_ACCENT:soft,40,340,334);
    char seconds[40];
    snprintf(seconds,sizeof(seconds),"%u s",pc_view_seconds);
    tool_anim_state(ui_button(seconds,PC_DURATION,42,379,91,47,UI_SECONDARY),!active);
    ui_button(active?"Detener":"Medir",PC_MEASURE,147,379,221,47,active?UI_ALERT:UI_MAIN);
    ui_button("Volver",BACK,42,433,155,50,UI_SECONDARY);
    tool_anim_state(ui_button("Depurar Excel",PC_EXCEL_OPEN,211,433,157,50,UI_SECONDARY),!active);
}
static void pc_excel_render(void)
{
    pc_view_painted=don_pc_snapshot(NULL);
    const bool active=pc_view_active();
    text(screen,LV_SYMBOL_BLUETOOTH,&lv_font_montserrat_18,active?DON_ACCENT:DON_MUTED,342,28,32);
    tool_title("Depurar Excel");
    left_label(screen,"SCRIPT LOCAL EN WINDOWS",&lv_font_montserrat_14,DON_ACCENT,34,119,342);
    const char *title="Listo para consultar";
    const char *hint="Ver estado no ejecuta ni modifica archivos.";
    char value[68];
    if(pc_excel_opened){
        if(active){title="Conectando al PC";hint="Espera la respuesta de Don PC.";}
        else switch(pc_view_painted){
        case DON_PC_NO_PC: title="PC sin respuesta";hint=pc_excel_run_request?"No repitas: revisa el estado o la consola de Windows.":"Abre Don PC en Windows y vuelve a consultar.";break;
        case DON_PC_PAIR: title="Falta vincular el PC";hint="Empareja desde Mando y mouse.";break;
        case DON_PC_LOST: title="No hubo confirmacion";hint="Consulta Ver estado antes de reintentar.";break;
        case DON_PC_STOP: title="Consulta detenida";hint="Esto no detiene un script que ya arranco.";break;
        case DON_PC_DONE: {
            int32_t exit=0;
            switch(don_pc_excel_result(&exit)){
            case DON_EXCEL_CONFIGURED:title="Enlace listo";hint="La ruta existe. No se ejecuto el script.";break;
            case DON_EXCEL_NEEDS_SETUP:title="Falta configurar";hint="Abre Configurar-Excel.cmd en Windows.";break;
            case DON_EXCEL_RUNNING:title="Script en marcha";hint="Puedes salir. Luego consulta Ver estado.";break;
            case DON_EXCEL_DONE:title="El script termino";hint="Codigo de salida: 0. Revisa los Excel en Windows.";break;
            case DON_EXCEL_FAILED:title="El script devolvio un error";
                snprintf(value,sizeof(value),"Codigo de salida: %ld. Revisa la consola.",(long)exit);hint=value;break;
            case DON_EXCEL_LAUNCH_ERROR:title="No se pudo iniciar";hint="Revisa Python y la consola de Don PC.";break;
            default:break;
            }
            break;
        }
        default:break;
        }
    }
    if(pc_excel_confirm){
        title="Ejecutar tu script?";
        hint="Puede modificar los Excel del Monitor. No necesitas abrir VS Code.";
    }
    lv_obj_t *panel_pc=block(screen,34,151,342,180,DON_SURFACE,14);
    lv_obj_t *head=text(panel_pc,title,&lv_font_montserrat_24,ink,14,20,314);
    lv_obj_set_style_text_align(head,LV_TEXT_ALIGN_LEFT,0);
    lv_obj_t *body=text(panel_pc,hint,&lv_font_montserrat_18,soft,14,90,314);
    lv_obj_set_style_text_align(body,LV_TEXT_ALIGN_LEFT,0);
    if(pc_excel_confirm){
        ui_button("Cancelar",PC_EXCEL_CANCEL,34,351,135,64,UI_SECONDARY);
        ui_button("Ejecutar ahora",PC_EXCEL_CONFIRM,182,351,194,64,UI_ALERT);
    }else if(!active){
        ui_button("Ver estado",PC_EXCEL_STATUS,34,351,156,64,UI_SECONDARY);
        tool_anim_state(ui_button("Ejecutar",PC_EXCEL_RUN,208,351,168,64,UI_MAIN),
            !pc_excel_run_request||pc_view_painted==DON_PC_DONE);
    }
    tool_back();
}
static bool pc_view_event(Action a)
{
    if(page==PC_EXCEL){
        if(a==PC_EXCEL_CANCEL){pc_excel_confirm=false;draw();return true;}
        if(a==PC_EXCEL_RUN&&!pc_view_active()&&(!pc_excel_run_request||don_pc_snapshot(NULL)==DON_PC_DONE)){
            pc_excel_confirm=true;draw();return true;
        }
        if((a==PC_EXCEL_STATUS||(a==PC_EXCEL_CONFIRM&&pc_excel_confirm))&&!pc_view_active()){
            pc_excel_confirm=false;pc_excel_opened=true;pc_excel_run_request=a==PC_EXCEL_CONFIRM;
            (void)don_pc_excel_begin(pc_excel_run_request);
            draw();return true;
        }
        return false;
    }
    if(page!=PC_VIEW)return false;
    if(a==PC_EXCEL_OPEN&&!pc_view_active()){
        pc_excel_confirm=false;pc_excel_opened=false;tool_open(PC_EXCEL);return true;
    }
    if(a==PC_CPU||a==PC_RAM){pc_view_ram=a==PC_RAM;draw();return true;}
    if(a==PC_DURATION){
        if(pc_view_active())return true;
        static const uint8_t times[]={5,10,15,20,30,45,60};
        for(unsigned i=0;i<sizeof(times);i++)if(times[i]==pc_view_seconds){
            pc_view_seconds=times[(i+1)%sizeof(times)];break;
        }
        nvs_handle_t h;
        if(nvs_ready&&nvs_open("don_tools",NVS_READWRITE,&h)==ESP_OK){
            if(nvs_set_u8(h,"pc_seconds",pc_view_seconds)==ESP_OK)(void)nvs_commit(h);
            nvs_close(h);
        }
        draw();return true;
    }
    if(a==PC_MEASURE){
        if(pc_view_active())don_pc_stop();
        else (void)don_pc_begin(pc_view_seconds);
        draw();return true;
    }
    return false;
}
static void pc_view_tick(void)
{
    if((page!=PC_VIEW&&page!=PC_EXCEL)||touch_down||slide_settling||screen_idle.panel_off)return;
    don_pc_sample_t s;
    const don_pc_state_t phase=don_pc_snapshot(&s);
    if(phase!=pc_view_painted||(page==PC_VIEW&&s.sequence!=pc_seq_painted))draw();
}
