#include "src/misc/cache/instance/lv_image_cache.h"
/* Story assets live on SD. Preload up to four poses of one scene in PSRAM.
   Touch changes pose immediately; the worker streams sound from the card. */
typedef struct {
    unsigned refs;
    unsigned poses;
    lv_image_dsc_t image[4];
    uint8_t pixels[] __attribute__((aligned(4)));
} don_book_page_data_t;
static unsigned book_id,book_chapter,book_pose,book_steps;
static don_book_status_t book_status;
static atomic_bool book_loading;
static atomic_int book_result;
static don_book_page_data_t *book_incoming,*book_shown;
static lv_obj_t *book_feedback_label;
static char book_feedback[90];

static void book_drop(don_book_page_data_t *p)
{
    if(p&&!--p->refs){
        for(unsigned i=0;i<p->poses;i++)lv_image_cache_drop(&p->image[i]);
        free(p);
    }
}
static void book_image_delete(lv_event_t *e){book_drop(lv_event_get_user_data(e));}
static void book_message(const char *value)
{
    copy_text(book_feedback,sizeof(book_feedback),value);
    if(book_feedback_label)tool_changed(book_feedback_label,book_feedback);
}

static void book_worker_read(unsigned id,unsigned chapter)
{
    const don_book_recipe_t *const recipe=don_book_recipe(id,chapter);
    const unsigned poses=recipe?recipe->variants+1u:0u;
    const size_t bytes=sizeof(don_book_page_data_t)+poses*DON_BOOK_IMAGE_BYTES;
#ifdef ESP_PLATFORM
    don_book_page_data_t *p=poses?heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT):NULL;
    const char *mount=BSP_SD_MOUNT_POINT;
#else
    don_book_page_data_t *p=poses?malloc(bytes):NULL;
    const char *mount=getenv("DON_TEST_SD");
    if(!mount)mount=".";
#endif
    don_book_status_t result=recipe?(p?DON_BOOK_OK:DON_BOOK_NO_RAM):DON_BOOK_CORRUPT;
    for(unsigned i=0;p&&i<poses&&result==DON_BOOK_OK;i++){
        uint8_t *const pixels=p->pixels+i*DON_BOOK_IMAGE_BYTES;
        result=don_book_read(mount,id,chapter,i,pixels);
        if(result==DON_BOOK_OK)p->image[i]=(lv_image_dsc_t){
            .header={.magic=LV_IMAGE_HEADER_MAGIC,.cf=LV_COLOR_FORMAT_RGB565,
                     .w=DON_BOOK_W,.h=DON_BOOK_H,.stride=DON_BOOK_W*2},
            .data_size=DON_BOOK_IMAGE_BYTES,.data=pixels};
    }
    if(result==DON_BOOK_OK){p->refs=1;p->poses=poses;}
    else{free(p);p=NULL;}
    book_incoming=p;
    atomic_store(&book_result,1+result);
}

static bool book_request(void)
{
    if(atomic_load(&book_loading))return false;
    if(book_shown){book_drop(book_shown);book_shown=NULL;}
    book_steps=0;book_pose=0;
    book_status=DON_BOOK_OK;
    book_message("");
    const Job j={.kind=BOOK_READ,.book_id=book_id,.book_chapter=book_chapter};
    atomic_store(&book_loading,true);
    if(xQueueSend(jobs,&j,0)!=pdPASS){
        atomic_store(&book_loading,false);
        book_message("Lector ocupado. Pulsa Reintentar.");
        book_status=DON_BOOK_NO_RAM;
        return false;
    }
    return true;
}
static void book_leave(Page from,Page to)
{
    if(from==BOOK_LIBRARY&&to!=BOOK_LIBRARY){
        if(don_usb_books_selected()&&don_usb_voice_active())don_usb_voice_cancel();
        book_feedback_label=NULL;
    }
    if(from!=BOOK_PAGE||to==BOOK_PAGE)return;
    atomic_store(&media_cancel,true);
    if(book_shown){book_drop(book_shown);book_shown=NULL;}
    book_feedback_label=NULL;book_feedback[0]=0;
}
static bool book_audio(unsigned variant)
{
    if(!book_shown||atomic_load(&media_running)||atomic_load(&tts_running)||don_usb_voice_active())return false;
    if(!sound_volume){book_message("Volumen en 0%. Subelo en Ajustes.");return false;}
    const Job j={.kind=BOOK_AUDIO,.volume=sound_volume,.book_id=book_id,.book_chapter=book_chapter,.book_variant=variant};
    atomic_store(&media_cancel,false);atomic_store(&media_report,0);atomic_store(&media_running,true);
    if(xQueueSend(jobs,&j,0)!=pdPASS){
        atomic_store(&media_running,false);book_message("Audio ocupado. Reintenta.");return false;
    }
    book_message("");
    return true;
}
static lv_obj_t *sello_btn(const char *label,Action a,int x,int y,int w,int h,bool primary)
{
    lv_obj_t *b=ui_button(label,a,x,y,w,h,primary?UI_MAIN:UI_SECONDARY);
    lv_obj_set_style_bg_color(b,lv_color_hex(primary?DON_BOOK_GOLD:DON_BOOK_SURF),0);
    lv_obj_set_style_bg_color(b,lv_color_hex(primary?0xDAB087:DON_BOOK_DOWN),LV_STATE_PRESSED);
    lv_obj_set_style_border_color(b,lv_color_hex(primary?DON_BOOK_GOLD:DON_BOOK_EDGE),0);
    if(label)lv_obj_set_style_text_color(lv_obj_get_child(b,0),lv_color_hex(primary?DON_BOOK_INK:DON_BOOK_FG),0);
    return b;
}
static void sello_left(const char *str,const lv_font_t *f,uint32_t color,int x,int y,int w)
{
    lv_obj_t *l=text(screen,str,f,color,x,y,w);
    lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_LEFT,0);
}
static void sello_row(const char *name,const char *caption,const char *tag,Action a,int y)
{
    sello_btn(NULL,a,34,y,342,62,false);
    text(screen,tag,&lv_font_montserrat_16,DON_BOOK_GOLD,46,y+20,36);
    sello_left(name,&lv_font_montserrat_20,DON_BOOK_FG,95,y+7,250);
    sello_left(caption,&lv_font_montserrat_14,DON_BOOK_MUTED,95,y+36,250);
}
static bool book_render(void)
{
    book_feedback_label=NULL;
    if(page==BOOK_LIBRARY){
        const bool copying=don_usb_books_selected()&&don_usb_voice_active();
        sello_left("Cuentos",&lv_font_montserrat_32,DON_BOOK_FG,34,68,342);
        sello_row("Tres cerditos","El lobo y las tres casas","01",BOOK_PIGS,134);
        sello_row("Ricitos de Oro","Tres tazones y tres osos","02",BOOK_RICITOS,202);
        sello_row("Liebre y tortuga","Un secreto en el camino","03",BOOK_LIEBRE,270);
        sello_btn(copying?"Cancelar copia":LV_SYMBOL_USB "  Copiar por USB",BOOK_USB,34,347,342,51,false);
        book_feedback_label=text(screen,book_feedback,&lv_font_montserrat_16,DON_BOOK_MUTED,32,404,346);
        sello_btn("Volver",BACK,34,449,342,48,false);
        return true;
    }
    if(page!=BOOK_PAGE)return false;
    char progress[30];snprintf(progress,sizeof(progress),"ESCENA %u DE %u",book_chapter,don_book_chapters(book_id));
    sello_btn(LV_SYMBOL_LEFT,BACK,28,64,56,56,false);
    sello_left(book_id==DON_BOOK_RICITOS?"RICITOS DE ORO":book_id==DON_BOOK_LIEBRE?"LIEBRE Y TORTUGA":"TRES CERDITOS",
               &lv_font_montserrat_16,DON_BOOK_GOLD,96,70,283);
    sello_left(progress,&lv_font_montserrat_14,DON_BOOK_MUTED,96,94,277);
    if(!book_shown){
        const bool loading=atomic_load(&book_loading);
        block(screen,30,147,350,195,DON_BOOK_SURF,17);
        const char *msg=loading?"Cargando desde la microSD...":book_status==DON_BOOK_NO_FILES?
            "Faltan archivos. Vuelve a Cuentos y usa Copiar por USB.":book_status==DON_BOOK_CORRUPT?
            "Archivo incompleto. Copia de nuevo el paquete.":"No pude abrir esta escena.";
        text(screen,msg,&lv_font_montserrat_18,loading?DON_BOOK_MUTED:DON_WARN,57,196,296);
        if(!loading)sello_btn("Reintentar",BOOK_RELOAD,65,280,280,55,true);
        book_feedback_label=text(screen,book_feedback,&lv_font_montserrat_16,DON_WARN,32,382,346);
        return true;
    }
    const don_book_recipe_t *const recipe=don_book_recipe(book_id,book_chapter);
    if(!recipe)return true;
    const bool playing=atomic_load(&media_running);
    const unsigned next=(book_steps<recipe->variants)?book_steps:recipe->variants-1;
    lv_obj_t *title=text(screen,recipe->title,&lv_font_montserrat_22,DON_BOOK_FG,31,124,348);
    lv_obj_set_style_text_align(title,LV_TEXT_ALIGN_LEFT,0);
    lv_label_set_long_mode(title,LV_LABEL_LONG_DOT);lv_obj_set_height(title,27);
    lv_obj_t *card=block(screen,26,158,358,206,DON_BOOK_SURF,15);
    lv_obj_t *im=lv_image_create(card);
    ++book_shown->refs;
    lv_image_set_src(im,&book_shown->image[book_pose]);
    lv_image_set_pivot(im,DON_BOOK_W/2,DON_BOOK_H/2);
    lv_image_set_scale(im,304);lv_obj_center(im);
    lv_obj_remove_flag(im,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(im,book_image_delete,LV_EVENT_DELETE,book_shown);
    /* One child-friendly hit region. Bowls remain directly selectable as thirds. */
    for(unsigned i=0;i<recipe->variants;i++){
        if(!recipe->independent&&i!=next)continue;
        int x=recipe->independent?26+119*(int)i:26;
        int w=recipe->independent?119:358;
        lv_obj_t *tap=ui_button(NULL,(Action)(BOOK_PLAY_A+i),x,158,w,206,UI_SECONDARY);
        lv_obj_set_style_bg_opa(tap,LV_OPA_TRANSP,0);
        lv_obj_set_style_bg_opa(tap,LV_OPA_TRANSP,LV_STATE_PRESSED);
        lv_obj_set_style_border_width(tap,0,0);
        if(playing)lv_obj_remove_flag(tap,LV_OBJ_FLAG_CLICKABLE);
    }
    const bool repeat=recipe->variants>1&&!recipe->independent&&book_steps>=recipe->variants;
    const char *hint=book_feedback[0]?book_feedback:playing?"Sonando...":
        recipe->independent?"Toca un tazon":repeat?"Toca para repetir":recipe->prompt[next];
    text(screen,hint,&lv_font_montserrat_16,book_feedback[0]?DON_WARN:DON_BOOK_MUTED,30,377,350);
    if(recipe->independent){
        for(unsigned i=0;i<recipe->variants;i++)
            tool_anim_state(sello_btn(recipe->prompt[i],(Action)(BOOK_PLAY_A+i),30+112*(int)i,406,105,44,book_pose==i+1),!playing);
    }else if(recipe->variants>1){
        for(unsigned i=0;i<recipe->variants;i++)
            block(screen,45+(int)i*22,444,13,4,i<book_steps?DON_BOOK_GOLD:DON_BOOK_EDGE,2);
    }
    sello_btn(book_chapter==don_book_chapters(book_id)?"Fin":"Sigue",BOOK_NEXT,
        recipe->independent?236:223,recipe->independent?452:419,recipe->independent?141:154,
        recipe->independent?45:64,true);
    return true;
}
static bool book_event(Action a)
{
    if(page==TOOLS&&a==STORY_OPEN){book_feedback[0]=0;tool_open(BOOK_LIBRARY);return true;}
    if(page==BOOK_LIBRARY){
        if(a==BOOK_USB){
            if(don_usb_voice_active()&&don_usb_books_selected()){
                don_usb_voice_cancel();book_message("Cancelando la copia...");
            }else if(atomic_load(&book_loading)||atomic_load(&media_running)||atomic_load(&tts_running)||don_usb_voice_active())
                book_message("Espera a que termine la actividad.");
            else if(!outbox.sd)book_message("No se detecta la microSD.");
            else if(don_usb_books_start())book_message("Listo. Continua en el PC.");
            else book_message("No se pudo abrir el USB.");
            draw();return true;
        }
        if(don_usb_voice_active()&&(a==BOOK_PIGS||a==BOOK_RICITOS||a==BOOK_LIEBRE)){
            book_message("Espera a que termine la copia.");return true;
        }
        if(a!=BOOK_RICITOS&&a!=BOOK_LIEBRE&&a!=BOOK_PIGS)return false;
        if(atomic_load(&book_loading)){book_message("Espera un momento y vuelve a tocar.");draw();return true;}
        book_id=a==BOOK_RICITOS?DON_BOOK_RICITOS:a==BOOK_LIEBRE?DON_BOOK_LIEBRE:DON_BOOK_CERDITOS;book_chapter=1;
        tool_open(BOOK_PAGE);
        (void)book_request();draw();return true;
    }
    if(page!=BOOK_PAGE)return false;
    if(a==BOOK_RELOAD){(void)book_request();draw();return true;}
    if(a==BOOK_NEXT&&book_shown){
        if(book_chapter>=don_book_chapters(book_id)){tool_open(BOOK_LIBRARY);return true;}
        atomic_store(&media_cancel,true);
        book_chapter++;(void)book_request();draw();
        return true;
    }
    if(a>=BOOK_PLAY_A&&a<=BOOK_PLAY_C){
        const don_book_recipe_t *const recipe=don_book_recipe(book_id,book_chapter);
        const unsigned variant=(unsigned)(a-BOOK_PLAY_A);
        if(!recipe||!book_shown||variant>=recipe->variants||atomic_load(&media_running))return true;
        if(!recipe->independent&&recipe->variants>1&&book_steps>=recipe->variants){
            book_steps=book_pose=0;book_message("");draw();return true;
        }
        if(!recipe->independent&&variant!=book_steps)return true;
        const bool queued=book_audio(variant);
        /* A muted watch still lets the child play; show the volume reminder. */
        if(queued||!sound_volume){
            book_pose=variant+1;
            if(!recipe->independent&&recipe->variants>1)++book_steps;
        }
        draw();return true;
    }
    return false;
}
static void book_tick(void)
{
    if(touch_down||slide_settling)return;
    static don_usb_status_t previous_usb;
    static unsigned previous_count;
    if(page==BOOK_LIBRARY&&don_usb_books_selected()){
        const don_usb_status_t now=don_usb_voice_status();
        const unsigned count=don_usb_voice_count();
        if(previous_usb!=now||previous_count!=count){
            previous_usb=now;previous_count=count;
            if(now==DON_USB_WAITING)book_message("Listo. Continua en el PC.");
            else if(now==DON_USB_COPYING){
                char label[52];
                snprintf(label,sizeof(label),"Copia por USB: %u de %u",count,don_usb_books_total());
                book_message(label);
            }else if(now==DON_USB_DONE)book_message("Listo. Ya puedes abrir los cuentos.");
            else if(now==DON_USB_FAILED)book_message("Copia incompleta. Reintenta.");
            else if(now==DON_USB_STOPPED)book_message("Copia cancelada.");
            draw();
        }
    }
    const int ready=atomic_exchange(&book_result,0);
    if(ready){
        atomic_store(&book_loading,false);
        don_book_page_data_t *p=book_incoming;book_incoming=NULL;
        if(page==BOOK_PAGE){
            if(book_shown)book_drop(book_shown);
            book_shown=p;book_status=(don_book_status_t)(ready-1);
            draw();
        }else{
            book_drop(p);
            if(page==BOOK_LIBRARY){book_message("");draw();}
        }
    }
    if(page==BOOK_PAGE&&!atomic_load(&media_running)){
        const int result=atomic_exchange(&media_report,0);
        if(result){
            if(book_shown)book_message(result==1+DON_MEDIA_MISSING?"Falta este audio en la microSD.":
              result==1+DON_MEDIA_INVALID?"El WAV no es valido. Copia de nuevo el pack.":
              result==1+DON_MEDIA_OUTPUT_FAILED?"No sono. Revisa el volumen.":"");
            draw();
        }
    }
}
