#include "don_tasks_view.h"
#include <assert.h>
static const int width=410,height=502;
static lv_indev_data_t contact;
static unsigned clicked;
static void ui_cb(lv_event_t *e){clicked=(uintptr_t)lv_event_get_user_data(e);}
static void read_cb(lv_indev_t *indev,lv_indev_data_t *d){(void)indev;*d=contact;}
static void tap(lv_indev_t *in,int x,int y){
    contact=(lv_indev_data_t){.point={x,y},.state=LV_INDEV_STATE_PRESSED};
    lv_indev_read(in);lv_tick_inc(20);
    contact.state=LV_INDEV_STATE_RELEASED;
    lv_indev_read(in);
}
int main(void){
    lv_init();
    lv_display_create(width,height);
    lv_obj_t *sc=lv_screen_active();
    lv_obj_remove_flag(sc,LV_OBJ_FLAG_SCROLLABLE);
    static const don_task_item_t task={.name="Revisar entregas",.description="Revisar con el equipo.",.priority="Alta",.owner="Yo",.state="En curso"};
    don_tasks_render(sc,&(don_tasks_view_t){.mode=1,.selected=&task},ui_cb);
    lv_obj_update_layout(sc);
    lv_indev_t *in=lv_indev_create();
    lv_indev_set_type(in,LV_INDEV_TYPE_POINTER);lv_indev_set_read_cb(in,read_cb);
    tap(in,298,82);assert(clicked==TASK_UI_TEXT);
    tap(in,60,441);assert(clicked==TASK_UI_STATE);
    tap(in,283,443);assert(clicked==TASK_UI_SAVE);
    tap(in,350,82);assert(clicked==TASK_UI_BACK);
    for(uint32_t i=0;i<lv_obj_get_child_count(sc);i++){
        lv_obj_t *o=lv_obj_get_child(sc,i);
        if(lv_obj_check_type(o,&lv_label_class)){
            assert(strcmp(lv_label_get_text(o),"En curso"));
            assert(strcmp(lv_label_get_text(o),"Toca para cambiar"));
        }
    }
    puts("Detail rendered; taps on pencil, C, Save and Back received.");
}
