#pragma once

#include "lvgl.h"
#include "don_text_display.h"
#include "don_theme.h"
#include "don_task_cache.h"
#include "don_avatar.h"
#include "don_meridiano_face.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    TASK_UI_BACK=101, TASK_UI_STATE, TASK_UI_OWNER, TASK_UI_PRIORITY,
    TASK_UI_SAVE, TASK_UI_DONE, TASK_UI_SNOOZE, TASK_UI_ALARM_SETTINGS, TASK_UI_OPEN_ALERT, TASK_UI_TEXT, TASK_UI_PICK_TODAY,
    TASK_UI_ROW=120, TASK_UI_END=TASK_UI_ROW+DON_CACHE_ROWS
};
typedef struct {
    int mode; /* 0: list, 1: edit, 2: reminder */
    const don_task_item_t *items;
    unsigned count;
    bool busy,mine,available,more,alert_active;
    const char *status,*focus_today;
    lv_obj_t **sync_background,**sync_text;
    const don_task_item_t *selected;
} don_tasks_view_t;

static inline lv_obj_t *don_tasks_label(lv_obj_t *parent, const char *value,
                                        const lv_font_t *font, uint32_t color,
                                        int x, int y, int width,
                                        lv_text_align_t align)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_width(label, width);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_label_set_text(label, value ? value : "");
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, align, 0);
    lv_obj_remove_flag(label, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(label, LV_OBJ_FLAG_GESTURE_BUBBLE);
    return label;
}

static inline lv_obj_t *don_tasks_button(lv_obj_t *screen, const char *label,
                                         int x, int y, int w, int h,
                                         uint32_t color, bool enabled,
                                         int action, lv_event_cb_t callback)
{
    lv_obj_t *button = lv_button_create(screen);
    lv_obj_set_pos(button, x, y);
    lv_obj_set_size(button, w, h);
    lv_obj_set_style_pad_all(button, 0, 0);
    lv_obj_set_style_radius(button, 14, 0);
    const bool primary=action==TASK_UI_SAVE||action==TASK_UI_DONE;
    lv_obj_set_style_bg_color(button,lv_color_hex(primary?DON_ACCENT:color),0);
    lv_obj_set_style_bg_color(button,lv_color_hex(primary?DON_ACCENT_DOWN:DON_SURFACE_2),LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(button,lv_color_hex(DON_SURFACE),LV_STATE_DISABLED);
    lv_obj_set_style_border_width(button,1,0);
    lv_obj_set_style_border_color(button,lv_color_hex(primary?DON_ACCENT:DON_EDGE),0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    lv_obj_add_flag(button, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_remove_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    if (enabled && callback) {
        lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)action);
    } else {
        lv_obj_add_state(button, LV_STATE_DISABLED);
    }
    if (label) {
        lv_obj_t *text = don_tasks_label(button, label, &lv_font_montserrat_18,
                                       enabled?(primary?DON_INK:DON_TEXT):DON_MUTED,
                                       6, 0, w - 12, LV_TEXT_ALIGN_CENTER);
        lv_obj_center(text);
    }
    return button;
}

static inline void don_tasks_status(lv_obj_t *screen, const char *status,
                                    bool busy, int y, int height)
{
    const char *line = (status && status[0]) ? status : busy ? "Un momento..." : "";
    lv_obj_t *label = don_tasks_label(screen, line, &lv_font_montserrat_16,
                                     DON_WARN, 37, y, 336, LV_TEXT_ALIGN_CENTER);
    lv_obj_set_height(label, height);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
}

static inline void don_tasks_full_name(lv_obj_t *screen, const char *name,
                                       int y, int height)
{
    lv_obj_t *box = lv_obj_create(screen);
    lv_obj_remove_style_all(box);
    lv_obj_set_pos(box, 32, y);
    lv_obj_set_size(box, 346, height);
    lv_obj_set_style_bg_color(box, lv_color_hex(DON_SURFACE), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(box, 12, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_add_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(box, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(box, LV_SCROLLBAR_MODE_AUTO);
    char displayed[801]; don_screen_text(displayed,sizeof(displayed),name);
    lv_obj_t *label = don_tasks_label(box, displayed, &lv_font_montserrat_22, DON_TEXT,
                                      12, 8, 320, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_style_text_line_space(label, 4, 0);
}

enum { DON_CARD_STEP=83, DON_VISIBLE_CARDS=5 };
typedef struct { lv_obj_t *card,*title,*details; } don_task_row_t;
typedef struct {
    const don_task_item_t *items;
    unsigned count,first;
    char focus_today[11];
    don_task_row_t pool[DON_VISIBLE_CARDS];
} don_task_scroll_t;

static inline void don_task_scroll_render(lv_event_t *event)
{
    don_task_scroll_t *ctx=lv_event_get_user_data(event);
    if(lv_event_get_code(event)==LV_EVENT_DELETE){lv_free(ctx);return;}
    lv_obj_t *list=lv_event_get_target(event);
    int offset=lv_obj_get_scroll_y(list);
    unsigned first=offset<=0?0:(unsigned)offset/DON_CARD_STEP;
    if(ctx->first==first)return;
    ctx->first=first;
    for(unsigned i=0;i<DON_VISIBLE_CARDS;i++){
        don_task_row_t *row=&ctx->pool[i];
        if(!row->card)break;
        unsigned index=first+i;
        if(index>=ctx->count){lv_obj_add_flag(row->card,LV_OBJ_FLAG_HIDDEN);continue;}
        lv_obj_remove_flag(row->card,LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_y(row->card,(int)index*DON_CARD_STEP);
        lv_obj_set_user_data(row->card,(void *)(uintptr_t)index);
        const don_task_item_t *item=&ctx->items[index];
        const bool focused=ctx->focus_today[0]&&!strcmp(item->focus_date,ctx->focus_today);
        lv_obj_set_style_border_width(row->card,focused?2:1,0);
        lv_obj_set_style_border_side(row->card,focused?LV_BORDER_SIDE_LEFT:LV_BORDER_SIDE_BOTTOM,0);
        lv_obj_set_style_border_color(row->card,lv_color_hex(focused?DON_ACCENT:DON_EDGE),0);
        char displayed[801],info[53];
        don_screen_text(displayed,sizeof(displayed),item->name);
        lv_label_set_text(row->title,displayed);
        snprintf(info,sizeof(info),"%s  /  %s  /  %s",item->priority,item->owner,item->state);
        if(focused)strncat(info," / Hoy",sizeof(info)-strlen(info)-1);
        lv_label_set_text(row->details,info);
        uint32_t color=!strcmp(item->priority,"Alta")?DON_WARN:
                       !strcmp(item->priority,"Media")?DON_ACCENT:DON_MUTED;
        lv_obj_set_style_text_color(row->details,lv_color_hex(color),0);
    }
}

static inline void don_tasks_rows(lv_obj_t *list,const don_task_item_t *items,unsigned count,
                                  const char *focus_today,lv_event_cb_t callback)
{
    if(!count)return;
    don_task_scroll_t *ctx=lv_malloc_zeroed(sizeof(*ctx));
    if(!ctx)return;
    ctx->count=count;ctx->items=items;ctx->first=UINT32_MAX;
    if(focus_today)snprintf(ctx->focus_today,sizeof(ctx->focus_today),"%.10s",focus_today);
    lv_obj_t *extent=lv_obj_create(list);
    lv_obj_remove_style_all(extent);
    lv_obj_remove_flag(extent,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(extent,0,(int)count*DON_CARD_STEP-3);
    lv_obj_set_size(extent,1,1);
    for(unsigned i=0;i<DON_VISIBLE_CARDS&&i<count;i++){
        don_task_row_t *row=&ctx->pool[i];
        row->card=don_tasks_button(list,NULL,1,(int)i*DON_CARD_STEP,352,75,DON_SURFACE,
                                   true,TASK_UI_ROW,callback);
        lv_obj_set_style_bg_opa(row->card,LV_OPA_TRANSP,0);
        lv_obj_set_style_bg_opa(row->card,LV_OPA_COVER,LV_STATE_PRESSED);
        lv_obj_set_style_radius(row->card,0,0);
        row->title=don_tasks_label(row->card,"",&lv_font_montserrat_20,DON_TEXT,
                                   14,8,321,LV_TEXT_ALIGN_LEFT);
        lv_obj_set_height(row->title,29);
        lv_label_set_long_mode(row->title,LV_LABEL_LONG_DOT);
        row->details=don_tasks_label(row->card,"",&lv_font_montserrat_16,DON_MUTED,
                                     14,43,321,LV_TEXT_ALIGN_LEFT);
    }
    lv_obj_add_event_cb(list,don_task_scroll_render,LV_EVENT_SCROLL,ctx);
    lv_obj_add_event_cb(list,don_task_scroll_render,LV_EVENT_DELETE,ctx);
    lv_obj_send_event(list,LV_EVENT_SCROLL,NULL);
}

static inline lv_obj_t *don_tasks_render(lv_obj_t *screen, const don_tasks_view_t *view,
                                    lv_event_cb_t callback)
{
    if (!screen || !view) return NULL;
    const bool enabled = !view->busy;
    if (view->mode >= 2 && view->selected) {
        don_tasks_label(screen, "Recordatorio", &lv_font_montserrat_32, DON_TEXT,
                        27, 62, 356, LV_TEXT_ALIGN_CENTER);
        don_avatar_at(screen,&don_ink_alert,205,106);
        don_tasks_label(screen,"REVISION  /  PRIORIDAD DE HOY",&lv_font_montserrat_18,0xBDABFF,
                        26,211,358,LV_TEXT_ALIGN_CENTER);
        don_tasks_full_name(screen,view->selected->name,241,95);
        if(view->mode==3)don_tasks_button(screen,"Cerrar prueba",38,357,334,57,DON_SURFACE,
                                             true,TASK_UI_DONE,callback);
        else {
            don_tasks_button(screen,"Marcar hecha",29,357,174,57,DON_SURFACE,
                             enabled,TASK_UI_DONE,callback);
            don_tasks_button(screen,"Posponer 30 min",215,357,166,57,DON_SURFACE,
                             enabled,TASK_UI_SNOOZE,callback);
        }
        don_tasks_status(screen,view->status,view->busy,419,31);
        if(view->mode!=3)don_tasks_button(screen,"Volver",49,452,312,36,DON_SURFACE,
                                          enabled,TASK_UI_BACK,callback);
        return NULL;
    }

    if (view->mode == 1 && view->selected) {
        const don_task_item_t *item=view->selected;
        char value[40],name[801];don_screen_text(name,sizeof(name),item->name);
        don_tasks_label(screen,"Detalle de tarea",&lv_font_montserrat_24,DON_TEXT,34,66,230,LV_TEXT_ALIGN_LEFT);
        don_tasks_button(screen,LV_SYMBOL_EDIT,274,58,48,47,DON_SURFACE,enabled,TASK_UI_TEXT,callback);
        don_tasks_button(screen,LV_SYMBOL_LEFT,330,58,48,47,DON_SURFACE,enabled,TASK_UI_BACK,callback);
        lv_obj_t *pane=lv_obj_create(screen);
        lv_obj_remove_style_all(pane);lv_obj_set_pos(pane,32,109);lv_obj_set_size(pane,346,175);
        lv_obj_set_style_bg_color(pane,lv_color_hex(DON_SURFACE),0);
        lv_obj_set_style_bg_opa(pane,LV_OPA_COVER,0);lv_obj_set_style_radius(pane,12,0);
        lv_obj_add_flag(pane,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_scroll_dir(pane,LV_DIR_VER);lv_obj_set_scrollbar_mode(pane,LV_SCROLLBAR_MODE_AUTO);
        lv_obj_t *title=don_tasks_label(pane,name,&lv_font_montserrat_22,DON_TEXT,12,10,315,LV_TEXT_ALIGN_LEFT);
        lv_obj_update_layout(title);
        const int desc_y=lv_obj_get_height(title)+22;
        don_tasks_label(pane,"Descripcion",&lv_font_montserrat_16,DON_ACCENT,12,desc_y,315,LV_TEXT_ALIGN_LEFT);
        char *desc=lv_malloc(strlen(item->description)+1);
        if(desc&&item->description[0])don_screen_text(desc,strlen(item->description)+1,item->description);
        don_tasks_label(pane,desc&&item->description[0]?desc:"Sin descripcion en esta copia.",
                        &lv_font_montserrat_18,DON_MUTED,12,desc_y+25,315,LV_TEXT_ALIGN_LEFT);
        if(desc)lv_free(desc);
        snprintf(value,sizeof(value),"Resp: %.8s",item->owner);
        don_tasks_button(screen,value,32,296,165,47,DON_SURFACE,enabled,TASK_UI_OWNER,callback);
        snprintf(value,sizeof(value),"Prioridad: %.8s",item->priority);
        don_tasks_button(screen,value,207,296,171,47,DON_SURFACE,enabled,TASK_UI_PRIORITY,callback);
        don_tasks_status(screen,view->status,view->busy,354,34);
        const int st=!strcmp(item->state,"Hecha")?2:!strcmp(item->state,"En curso")?1:0;
        const char *codes[]={"P","C","H"};
        const uint32_t colors[]={0xFF6F74,0xFFDE57,0x72F38E};
        lv_obj_t *b=don_tasks_button(screen,codes[st],32,419,55,51,colors[st],enabled,TASK_UI_STATE,callback);
        lv_obj_set_style_border_color(b,lv_color_hex(colors[st]),0);
        lv_obj_set_style_text_color(lv_obj_get_child(b,0),lv_color_hex(DON_INK),0);
        don_tasks_button(screen,"Guardar",218,417,160,55,DON_SURFACE,enabled,TASK_UI_SAVE,callback);
        return NULL;
    }

    don_tasks_label(screen,view->mine?"Mis prioridades":"Tareas activas",&lv_font_montserrat_32,DON_TEXT,
                    34,66,342,LV_TEXT_ALIGN_LEFT);
    lv_obj_t *badge=lv_obj_create(screen);
    lv_obj_remove_style_all(badge);
    lv_obj_set_pos(badge,31,107);lv_obj_set_size(badge,348,33);
    lv_obj_set_style_radius(badge,13,0);
    lv_obj_set_style_bg_opa(badge,LV_OPA_COVER,0);
    lv_obj_remove_flag(badge,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(badge,LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_t *sync=don_tasks_label(badge,"",&lv_font_montserrat_18,DON_MUTED,
                                  6,5,336,LV_TEXT_ALIGN_CENTER);
    lv_obj_set_height(sync,25);
    lv_label_set_long_mode(sync,LV_LABEL_LONG_DOT);
    if(view->sync_background)*view->sync_background=badge;
    if(view->sync_text)*view->sync_text=sync;

    lv_obj_t *list=lv_obj_create(screen);
    lv_obj_remove_style_all(list);
    lv_obj_set_pos(list,26,149);
    lv_obj_set_size(list,358,view->mine?285:327);
    lv_obj_set_scroll_dir(list,LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list,LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_add_flag(list,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_remove_flag(list,LV_OBJ_FLAG_SCROLL_ELASTIC);
    don_tasks_rows(list,view->items,view->count,view->focus_today,callback);
    if(!view->count) {
        don_tasks_label(list,view->available?
                        (view->mine?"Aun no elegiste tus prioridades de hoy.":"No hay tareas activas."):
                        "Aun no hay una copia local.",&lv_font_montserrat_20,DON_TEXT,
                        10,58,337,LV_TEXT_ALIGN_CENTER);
    } else if(view->more) {
        don_tasks_label(list,"Vista limitada a las primeras tareas",&lv_font_montserrat_16,DON_MUTED,
                        8,(int)view->count*83+3,339,LV_TEXT_ALIGN_CENTER);
    }
    if(view->mine) {
        if(view->alert_active) {
            don_tasks_button(screen,"Ver aviso",35,447,163,46,DON_WARN_BG,true,TASK_UI_OPEN_ALERT,callback);
            don_tasks_button(screen,"Alertas",209,447,166,46,DON_SURFACE,true,TASK_UI_ALARM_SETTINGS,callback);
        } else {
            don_tasks_button(screen,"Elegir prioridades",35,447,208,46,DON_SURFACE,true,
                             TASK_UI_PICK_TODAY,callback);
            don_tasks_button(screen,"Alertas",253,447,128,46,DON_SURFACE,true,
                             TASK_UI_ALARM_SETTINGS,callback);
        }
    }
    return list;
}
