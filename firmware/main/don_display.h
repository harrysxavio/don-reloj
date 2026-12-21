#pragma once
#include <stdbool.h>
bool don_display_start(void);

/* Call from the LVGL task or with the display lock held. */
bool don_display_set_awake(bool on);
