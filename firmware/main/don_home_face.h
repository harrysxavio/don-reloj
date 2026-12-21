#pragma once
#include "don_avatar.h"
#include "don_theme.h"
#include "don_meridiano_face.h"
#include "don_clock_font.h"

/* Home and the live swipe preview use the same editorial composition. */
static inline lv_obj_t *don_home_face(lv_obj_t *parent,const char *hhmm,lv_event_cb_t tap)
{
    lv_obj_t *rule=lv_obj_create(parent);
    lv_obj_remove_style_all(rule);
    lv_obj_set_size(rule,226,1);lv_obj_set_pos(rule,35,260);
    lv_obj_set_style_bg_color(rule,lv_color_hex(DON_EDGE),0);
    lv_obj_set_style_bg_opa(rule,LV_OPA_COVER,0);
    lv_obj_remove_flag(rule,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *face=don_avatar_at(parent,&don_ink_face,302,216);
    lv_obj_t *clock=lv_label_create(parent);
    lv_obj_set_pos(clock,34,125);lv_obj_set_width(clock,348);
    lv_label_set_long_mode(clock,LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_font(clock,&don_clock_font,0);
    lv_obj_set_style_text_color(clock,lv_color_hex(DON_TEXT),0);
    lv_obj_set_style_text_align(clock,LV_TEXT_ALIGN_LEFT,0);
    lv_label_set_text(clock,hhmm);
    if(tap){
        lv_obj_add_flag(face,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(clock,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(clock,LV_OBJ_FLAG_GESTURE_BUBBLE);
        lv_obj_add_event_cb(face,tap,LV_EVENT_CLICKED,NULL);
        lv_obj_add_event_cb(clock,tap,LV_EVENT_CLICKED,NULL);
    }
    return clock;
}
