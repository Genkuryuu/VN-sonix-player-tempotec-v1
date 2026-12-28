#ifndef HOMESCREEN_H
#define HOMESCREEN_H

#include <stdbool.h>

#include "lvgl/lvgl.h"
#include "src/gui/shell/gui.h"

extern lv_obj_t *homescreen_screen;
extern lv_obj_t *homescreen_settings_screen;
extern lv_obj_t *homescreen_wp_screen;
extern lv_obj_t *homescreen_crop_screen;

// Card root (e.g. "/mnt/sd_0"). Call at startup before homescreen_init(), and
// again if the card mount changes.
void homescreen_set_root(const char *sd_root);

// Whether the phone-style Home screen is enabled in Settings > Home screen.
bool homescreen_enabled(void);

// Build the Home screen, its Settings page, the full-card wallpaper picker,
// and the interactive Crop & Resize screen.
void homescreen_init(gui_config_t *cfg);

#endif /* HOMESCREEN_H */
