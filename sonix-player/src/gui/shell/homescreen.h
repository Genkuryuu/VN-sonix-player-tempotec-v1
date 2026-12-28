#ifndef HOMESCREEN_H
#define HOMESCREEN_H

#include <stdbool.h>

#include "lvgl/lvgl.h"
#include "src/gui/shell/gui.h"

extern lv_obj_t *homescreen_screen;
extern lv_obj_t *homescreen_settings_screen;

// Whether the phone-style Home screen is enabled in Settings > Home screen.
bool homescreen_enabled(void);

// Build the Home screen and its dedicated Settings page. Wallpaper picking,
// cropping and blurred-artwork fallback are shared via glassbg (Appearance).
void homescreen_init(gui_config_t *cfg);

#endif /* HOMESCREEN_H */
