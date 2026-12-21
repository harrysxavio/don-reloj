#pragma once

#include "lvgl.h"
#include "don_keymap.h"
#include "don_theme.h"
#include <stddef.h>
#include <stdint.h>

enum { DK_PREV=32, DK_CASE, DK_SPACE, DK_DELETE, DK_NEXT, DK_MODE };
typedef struct {
    lv_obj_t *entry,*page_text,*mode,*shift,*prev,*next;
    lv_obj_t *key[DON_KEYS_SLOTS];
    unsigned page;
    bool upper;
} don_bigkeys_t;

static inline void don_key_enabled(lv_obj_t *btn,bool enabled)
{
    if(enabled)lv_obj_remove_state(btn,LV_STATE_DISABLED);
    else lv_obj_add_state(btn,LV_STATE_DISABLED);
    lv_obj_set_style_text_color(lv_obj_get_child(btn,0),lv_color_hex(enabled?DON_TEXT:DON_MUTED),0);
}

static inline void don_bigkeys_refresh(don_bigkeys_t *k)
{
    static const char *pages[DON_KEYS_PAGES]={"Letras  1/2  /  A-P","Letras  2/2  /  Q-Z",
                                             "Numeros  1/3","Simbolos  2/3","Simbolos  3/3"};
    lv_label_set_text(k->page_text,pages[k->page]);
    lv_label_set_text(lv_obj_get_child(k->mode,0),k->page<DON_KEYS_NUMBERS?"123":"ABC");
    lv_label_set_text(lv_obj_get_child(k->shift,0),k->upper?"ABC":"abc");
    don_key_enabled(k->prev,don_key_slide(k->page,-1)!=k->page);
    don_key_enabled(k->next,don_key_slide(k->page,1)!=k->page);
    don_key_enabled(k->shift,k->page<DON_KEYS_NUMBERS);
    for(unsigned i=0;i<DON_KEYS_SLOTS;i++) {
        const char glyph[2]={don_key_at(k->page,i,k->upper),0};
        lv_obj_t *btn=k->key[i];
        if(glyph[0]){
            lv_obj_remove_flag(btn,LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(lv_obj_get_child(btn,0),glyph);
        } else lv_obj_add_flag(btn,LV_OBJ_FLAG_HIDDEN);
    }
}
static inline void don_bigkeys_press(lv_event_t *e)
{
    don_bigkeys_t *k=lv_event_get_user_data(e);
    lv_obj_t *btn=lv_event_get_target(e);
    unsigned key=(unsigned)(uintptr_t)lv_obj_get_user_data(btn);
    const lv_event_code_t ev=lv_event_get_code(e);
    if(key==DK_DELETE&&(ev==LV_EVENT_SHORT_CLICKED||ev==LV_EVENT_LONG_PRESSED||
                        ev==LV_EVENT_LONG_PRESSED_REPEAT)) {
        lv_textarea_delete_char(k->entry);
        return;
    }
    if(ev!=LV_EVENT_SHORT_CLICKED)return;
    if(key<DON_KEYS_SLOTS){
        char glyph[2]={don_key_at(k->page,key,k->upper),0};
        if(glyph[0])lv_textarea_add_text(k->entry,glyph);
    } else if(key==DK_SPACE)lv_textarea_add_char(k->entry,' ');
    else {
        if(key==DK_PREV)k->page=don_key_slide(k->page,-1);
        else if(key==DK_NEXT)k->page=don_key_slide(k->page,1);
        else if(key==DK_CASE&&k->page<DON_KEYS_NUMBERS)k->upper=!k->upper;
        else if(key==DK_MODE)k->page=don_key_mode(k->page);
        don_bigkeys_refresh(k);
    }
}
static inline lv_obj_t *don_bigkeys_button(lv_obj_t *root,don_bigkeys_t *ctx,unsigned key,
                                      const char *value,int x,int y,int w,int h,bool letter)
{
    lv_obj_t *b=lv_button_create(root);
    lv_obj_set_pos(b,x,y);lv_obj_set_size(b,w,h);
    lv_obj_set_style_pad_all(b,0,0);
    lv_obj_set_style_radius(b,11,0);
    lv_obj_set_style_bg_color(b,lv_color_hex(letter?DON_SURFACE_2:DON_SURFACE),0);
    lv_obj_set_style_bg_color(b,lv_color_hex(DON_ACCENT_DOWN),LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(b,lv_color_hex(DON_BG),LV_STATE_DISABLED);
    lv_obj_set_style_border_width(b,1,0);
    lv_obj_set_style_border_color(b,lv_color_hex(DON_EDGE),0);
    lv_obj_set_style_shadow_width(b,0,0);
    lv_obj_remove_flag(b,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_user_data(b,(void *)(uintptr_t)key);
    lv_obj_t *l=lv_label_create(b);
    lv_obj_set_style_text_font(l,letter?&lv_font_montserrat_24:&lv_font_montserrat_16,0);
    lv_obj_set_style_text_color(l,lv_color_hex(DON_TEXT),0);
    lv_obj_set_style_text_color(b,lv_color_hex(DON_MUTED),LV_STATE_DISABLED);
    lv_label_set_text(l,value);
    lv_obj_center(l);
    lv_obj_add_event_cb(b,don_bigkeys_press,LV_EVENT_SHORT_CLICKED,ctx);
    if(key==DK_DELETE) {
        lv_obj_add_event_cb(b,don_bigkeys_press,LV_EVENT_LONG_PRESSED,ctx);
        lv_obj_add_event_cb(b,don_bigkeys_press,LV_EVENT_LONG_PRESSED_REPEAT,ctx);
    }
    return b;
}
static inline void don_bigkeys_cleanup(lv_event_t *e){lv_free(lv_event_get_user_data(e));}
static inline don_bigkeys_t *don_bigkeys_mount(lv_obj_t *screen,lv_obj_t *entry)
{
    don_bigkeys_t *k=lv_malloc_zeroed(sizeof(*k));
    if(!k)return NULL;
    lv_obj_t *root=lv_obj_create(screen);
    lv_obj_remove_style_all(root);
    lv_obj_set_pos(root,0,0);lv_obj_set_size(root,410,502);
    lv_obj_remove_flag(root,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(root,don_bigkeys_cleanup,LV_EVENT_DELETE,k);
    k->entry=entry;
    k->page_text=lv_label_create(root);
    lv_obj_set_pos(k->page_text,35,172);lv_obj_set_width(k->page_text,340);
    lv_obj_set_style_text_font(k->page_text,&lv_font_montserrat_16,0);
    lv_obj_set_style_text_color(k->page_text,lv_color_hex(DON_MUTED),0);
    lv_obj_set_style_text_align(k->page_text,LV_TEXT_ALIGN_CENTER,0);
    for(unsigned i=0;i<DON_KEYS_SLOTS;i++)
        k->key[i]=don_bigkeys_button(root,k,i,"",33+(int)(i%4)*88,196+(int)(i/4)*50,80,47,true);
    k->prev=don_bigkeys_button(root,k,DK_PREV,LV_SYMBOL_LEFT,33,399,53,42,false);
    k->shift=don_bigkeys_button(root,k,DK_CASE,"",92,399,56,42,false);
    don_bigkeys_button(root,k,DK_SPACE,"Espacio",154,399,102,42,false);
    don_bigkeys_button(root,k,DK_DELETE,LV_SYMBOL_BACKSPACE,262,399,56,42,false);
    k->next=don_bigkeys_button(root,k,DK_NEXT,LV_SYMBOL_RIGHT,324,399,53,42,false);
    k->mode=don_bigkeys_button(root,k,DK_MODE,"",40,448,79,46,false);
    don_bigkeys_refresh(k);
    return k;
}
