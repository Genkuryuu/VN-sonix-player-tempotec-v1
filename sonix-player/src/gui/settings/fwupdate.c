#include "fwupdate.h"

#include <stdio.h>

#include "lvgl/lvgl.h"

#include "src/gui/board_profile.h"
#include "src/gui/fonts/fonts.h"
#include "src/gui/shell/gui.h"
#include "src/gui/shell/theme.h"
#include "src/system/audio/usbhostmode.h"
#include "src/system/core/lang.h"
#include "src/system/device/firmware.h"
#include "src/system/device/power.h"

#define CARD_W 420
#define BUTTON_H 64
#define COMPACT_BUTTON_H 40
#define BUTTONS 2

typedef void (*action_fn)(void);

static lv_obj_t *veil;
static lv_obj_t *card;
static lv_obj_t *title_label;
static lv_obj_t *buttons[BUTTONS];
static lv_obj_t *button_labels[BUTTONS];
static action_fn button_actions[BUTTONS];
static bool holding_screen;

static void button_cb(lv_event_t *e) {
	int i = (int)(intptr_t)lv_event_get_user_data(e);
	if (i >= 0 && i < BUTTONS && button_actions[i]) {
		button_actions[i]();
	}
}

static void veil_cb(lv_event_t *e) { (void)e; }

static void build(void) {
	int32_t screen_w = lv_display_get_horizontal_resolution(lv_display_get_default());

	veil = lv_obj_create(lv_layer_top());
	lv_obj_set_size(veil, lv_pct(100), lv_pct(100));
	lv_obj_set_pos(veil, 0, 0);
	lv_obj_set_style_bg_color(veil, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(veil, LV_OPA_60, 0);
	lv_obj_set_style_border_width(veil, 0, 0);
	lv_obj_set_style_radius(veil, 0, 0);
	lv_obj_set_style_pad_all(veil, 0, 0);
	lv_obj_set_scrollable(veil, false);
	lv_obj_set_hidden(veil, true);
	lv_obj_add_event_cb(veil, veil_cb, LV_EVENT_CLICKED, NULL);

	card = lv_obj_create(veil);
	lv_obj_set_width(card, CARD_W < screen_w - 40 ? CARD_W : screen_w - 40);
	lv_obj_set_height(card, LV_SIZE_CONTENT);
	lv_obj_center(card);
	lv_obj_add_style(card, &theme_style_card, 0);
	lv_obj_set_style_radius(card, bp_pick(14, 18), 0);
	lv_obj_set_style_border_width(card, 0, 0);
	lv_obj_set_style_shadow_width(card, 0, 0);
	lv_obj_set_style_pad_all(card, bp_pick(10, 22), 0);
	lv_obj_set_style_pad_gap(card, bp_pick(6, 14), 0);
	lv_obj_set_scrollable(card, false);
	lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

	title_label = lv_label_create(card);
	lv_label_set_long_mode(title_label, LV_LABEL_LONG_WRAP);
	lv_obj_set_width(title_label, lv_pct(100));
	lv_obj_add_style(title_label, &theme_style_text, 0);
	lv_obj_set_style_text_font(title_label, &font_ui_26, 0);
	lv_obj_set_style_text_align(title_label, LV_TEXT_ALIGN_CENTER, 0);

	lv_obj_t *column = lv_obj_create(card);
	lv_obj_set_width(column, lv_pct(100));
	lv_obj_set_height(column, LV_SIZE_CONTENT);
	lv_obj_set_style_bg_opa(column, 0, 0);
	lv_obj_set_style_border_width(column, 0, 0);
	lv_obj_set_style_pad_all(column, 0, 0);
	lv_obj_set_style_pad_gap(column, bp_pick(6, 12), 0);
	lv_obj_set_scrollable(column, false);
	lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);

	for (int i = 0; i < BUTTONS; i++) {
		lv_obj_t *btn = lv_btn_create(column);
		lv_obj_set_width(btn, lv_pct(100));
		lv_obj_set_height(btn, bp_pick(COMPACT_BUTTON_H, BUTTON_H));
		lv_obj_set_style_radius(btn, bp_pick(bp_tile_radius(), 12), 0);
		lv_obj_set_style_shadow_width(btn, 0, 0);
		lv_obj_add_event_cb(btn, button_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);

		lv_obj_t *label = lv_label_create(btn);
		lv_obj_set_style_text_font(label, &font_ui_24, 0);
		lv_obj_center(label);

		buttons[i] = btn;
		button_labels[i] = label;
	}
}

static void set_button(int i, const char *key, bool accent, action_fn action) {
	lv_obj_t *btn = buttons[i];
	lv_obj_remove_style(btn, &theme_style_switch, 0);
	lv_obj_remove_local_style_prop(btn, LV_STYLE_BG_COLOR, 0);
	lv_obj_remove_local_style_prop(btn, LV_STYLE_BG_OPA, 0);
	if (accent) {
		lv_obj_set_style_bg_color(btn, theme()->accent, 0);
		lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
	} else {
		lv_obj_add_style(btn, &theme_style_switch, 0);
	}

	lv_label_set_text(button_labels[i], tr(key));
	lv_obj_set_style_text_color(button_labels[i], accent ? theme_on_accent() : theme()->text_primary, 0);
	theme_glass_action_button(btn, accent);
	button_actions[i] = action;
	lv_obj_set_hidden(btn, false);
}

static void close_card(void) {
	if (veil) {
		lv_obj_set_hidden(veil, true);
	}
	if (holding_screen) {
		holding_screen = false;
		power_hold_screen_on(false);
	}
}

static void sd_run(void *unused) {
	(void)unused;
	char path[512];
	if (!firmware_update_file_find(path, sizeof(path))) {
		gui_notify_popup("system_update_file_missing");
		return;
	}
	printf("firmware: update file %s\n", path);
	if (!usbhostmode_release(true)) {
		gui_notify_popup_long("usbhost_restore_failed");
		return;
	}
	firmware_update_start();
}

static void sd_clicked(void) {
	close_card();
	lv_async_call(sd_run, NULL);
}

void fwupdate_show(void) {
	if (!veil) {
		build();
	}
	lv_label_set_text(title_label, tr("system_update_firmware"));
	set_button(0, "system_update_from_sd", true, sd_clicked);
	set_button(1, "cancel", false, close_card);
	theme_glass_dialog(card);
	lv_obj_set_hidden(veil, false);
	lv_obj_move_foreground(veil);
	if (!holding_screen) {
		holding_screen = true;
		power_hold_screen_on(true);
	}
}

void fwupdate_start_download(void) {}
