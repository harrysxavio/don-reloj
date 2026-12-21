#include "don_home_face.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { W=410,H=502 };
static uint16_t buffer[W*H], pixels[W*H];
static lv_indev_data_t contact;
static unsigned clicks;
static void on_click(lv_event_t *e){(void)e;++clicks;}
static void on_touch(lv_indev_t *indev,lv_indev_data_t *data){(void)indev;*data=contact;}
static void tap(lv_indev_t *in,int x,int y)
{
    contact=(lv_indev_data_t){.point={x,y},.state=LV_INDEV_STATE_PRESSED};
    lv_indev_read(in);lv_tick_inc(20);
    contact.state=LV_INDEV_STATE_RELEASED;
    lv_indev_read(in);
}
static void flush(lv_display_t *d,const lv_area_t *a,uint8_t *map)
{
    uint16_t *src=(uint16_t *)map;
    for(int y=a->y1;y<=a->y2;y++)for(int x=a->x1;x<=a->x2;x++)pixels[y*W+x]=*src++;
    lv_display_flush_ready(d);
}
int main(int argc,char **argv)
{
    lv_init();
    lv_display_t *d=lv_display_create(W,H);
    lv_display_set_color_format(d,LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(d,buffer,NULL,sizeof(buffer),LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(d,flush);
    lv_obj_t *screen=lv_screen_active();
    lv_obj_remove_flag(screen,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen,lv_color_hex(DON_BG),0);
    lv_obj_t *clock=don_home_face(screen,"09:41",on_click);
    lv_obj_update_layout(screen);
    assert(!strcmp(lv_label_get_text(clock),"09:41"));
    assert(lv_obj_get_style_text_font(clock,0)==&don_clock_font);
    lv_area_t c;
    lv_obj_get_coords(clock,&c); assert(c.y1>=125&&c.y2<=229&&c.x1==34&&c.x2<=382);
    lv_indev_t *in=lv_indev_create();
    lv_indev_set_type(in,LV_INDEV_TYPE_POINTER);lv_indev_set_read_cb(in,on_touch);
    tap(in,205,143);tap(in,298,282);assert(clicks==2);
    lv_obj_t *face=lv_obj_get_child(screen,1);
    assert(lv_image_get_src(face)==&don_ink_face);
    lv_label_set_text(clock,"23:59");
    assert(!strcmp(lv_label_get_text(clock),"23:59"));
    if(argc>1){
        lv_label_set_text(clock,"09:41");
        lv_refr_now(d);
        FILE *f=fopen(argv[1],"wb");assert(f);
        fprintf(f,"P6\n%d %d\n255\n",W,H);
        for(unsigned i=0;i<W*H;i++){
            unsigned v=pixels[i];
            fputc((v>>11)*255/31,f);fputc(((v>>5)&63)*255/63,f);fputc((v&31)*255/31,f);
        }
        fclose(f);
    }
    puts("105 px Meridiano clock visible; both the portrait and clock receive taps.");
}
