#pragma once
#include "lvgl.h"
#include "don_motion.h"
extern const lv_image_dsc_t don_face_serious,don_face_alert;
typedef struct {
    unsigned step_ms;
    const lv_image_dsc_t *frames[DON_MOTION_FRAMES];
} don_avatar_motion_t;
extern const don_avatar_motion_t don_avatar_motions[DON_MOTION_COUNT];
static inline lv_obj_t *don_avatar_at(lv_obj_t *parent,const lv_image_dsc_t *face,int center,int top)
{
    lv_obj_t *image=lv_image_create(parent);
    lv_image_set_src(image,face);
    lv_obj_set_pos(image,center-(int)face->header.w/2,top);
    lv_obj_remove_flag(image,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(image,LV_OBJ_FLAG_GESTURE_BUBBLE);
    return image;
}
