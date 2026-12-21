#include "don_display.h"
#include "esp_lcd_touch.h"
#include "esp_lcd_panel_ops.h"
#include "bsp/esp-bsp.h"
#include "bsp/display.h"
#include "bsp/touch.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"

static const char *tag = "don_panel";
enum { draw_lines = 16 };
static esp_lcd_panel_handle_t active_panel;
static lv_display_t *active_display;
static bool panel_awake=true;

bool don_display_set_awake(bool on)
{
    if(!active_panel||!active_display)return false;
    if(on==panel_awake)return true;
    esp_err_t ret=esp_lcd_panel_disp_on_off(active_panel,on);
    if(ret!=ESP_OK){
        ESP_LOGW(tag,"Display %s failed: %s",on?"wake":"idle",esp_err_to_name(ret));
        return false;
    }
    lv_timer_t *refresh=lv_display_get_refr_timer(active_display);
    // The panel and screen can be off while the FT3168 and its LVGL input timer keep running.
    lv_display_enable_invalidation(active_display,on);
    if(refresh){if(on)lv_timer_resume(refresh);else lv_timer_pause(refresh);}
    if(on)lv_obj_invalidate(lv_display_get_screen_active(active_display));
    panel_awake=on;
    ESP_LOGI(tag,"Display %s",on?"on":"off");
    return true;
}

static void even_pixels(lv_event_t *event)
{
    // Keep the vendor's even-pixel update window for this panel.
    lv_area_t *a = lv_event_get_param(event);
    if(!a) return;
    a->x1 &= ~1; a->y1 &= ~1;
    a->x2 |= 1; a->y2 |= 1;
}

bool don_display_start(void)
{
    esp_lcd_panel_handle_t panel = NULL;
    esp_lcd_panel_io_handle_t io = NULL;
    const bsp_display_config_t panel_config = {
        .max_transfer_sz = BSP_LCD_H_RES * BSP_LCD_V_RES * BSP_LCD_BITS_PER_PIXEL / 8,
    };
    if(bsp_display_new(&panel_config,&panel,&io)!=ESP_OK) {
        ESP_LOGE(tag,"Panel QSPI did not initialize");
        return false;
    }
    lvgl_port_cfg_t port = ESP_LVGL_PORT_INIT_CONFIG();
    port.task_stack=12288;
    if(lvgl_port_init(&port)!=ESP_OK) {
        ESP_LOGE(tag,"LVGL task did not initialize");
        return false;
    }
    const lvgl_port_display_cfg_t config = {
        .io_handle=io, .panel_handle=panel,
        .buffer_size=BSP_LCD_H_RES*draw_lines,
        .double_buffer=false,
        .hres=BSP_LCD_H_RES, .vres=BSP_LCD_V_RES,
        .color_format=LV_COLOR_FORMAT_RGB565,
        .flags={.swap_bytes=true,.buff_dma=true},
    };
    // This controller is QSPI. LVGL must wait for the SPI IO completion callback,
    // not the parallel RGB panel's VSYNC callback.
    lv_display_t *display=lvgl_port_add_disp(&config);
    if(!display || !lvgl_port_lock(1000)) {
        ESP_LOGE(tag,"Could not attach display to QSPI transfer completion");
        return false;
    }
    lv_display_add_event_cb(display,even_pixels,LV_EVENT_INVALIDATE_AREA,NULL);
    lvgl_port_unlock();
    ESP_LOGI(tag,"QSPI display registered: %dx%d, %d DMA rows",BSP_LCD_H_RES,BSP_LCD_V_RES,draw_lines);
    esp_lcd_touch_handle_t touch=NULL;
    if(bsp_touch_new(NULL,&touch)!=ESP_OK || !touch) {
        ESP_LOGE(tag,"Touch controller did not initialize");
        return false;
    }
    const lvgl_port_touch_cfg_t touch_config={.disp=display,.handle=touch};
    if(!lvgl_port_add_touch(&touch_config)) {
        ESP_LOGE(tag,"Could not attach touch controller to LVGL");
        return false;
    }
    ESP_LOGI(tag,"Touch registered");
    if(bsp_display_brightness_init()!=ESP_OK) return false;
    active_panel=panel;active_display=display;
    return true;
}
