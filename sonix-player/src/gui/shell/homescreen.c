#include "homescreen.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "src/gui/board_profile.h"
#include "src/gui/fonts/fonts.h"
#include "src/gui/nowplaying/player.h"
#include "src/gui/settings/glassbgpage.h"
#include "src/gui/settings/screensaver.h"
#include "src/gui/shell/glassbg.h"
#include "src/gui/shell/icons.h"
#include "src/gui/shell/main_menu.h"
#include "src/gui/shell/scrolltext.h"
#include "src/gui/shell/settingsrow.h"
#include "src/gui/shell/switcher.h"
#include "src/gui/shell/theme.h"
#include "src/gui/shell/topbar.h"
#include "src/gui/video/videoplayer_ui.h"
#include "src/system/core/config.h"
#include "src/system/core/lang.h"
#include "src/system/core/utils.h"
#include "src/system/device/clock.h"
#include "src/system/device/power.h"
#include "src/system/playback/device_state.h"

lv_obj_t *homescreen_screen;
lv_obj_t *homescreen_settings_screen;

#define HS_SWIPE_MIN_PX 38
#define HS_TOP_EDGE_GUARD_PX 26

enum {
	HS_CLOCK_A = 0, // Modern horizontal
	HS_CLOCK_B = 1, // 2-line colorful
	HS_CLOCK_C = 2, // Analog dial + digital
	HS_CLOCK_COUNT = 3,
};

enum {
	HS_MODE_WALLPAPER = 0,
	HS_MODE_ALBUM = 1,
	HS_MODE_VISUALIZER = 2,
	HS_MODE_COUNT = 3,
};

// ---------------------------------------------------------------------------
// State & config
// ---------------------------------------------------------------------------

static int panel_w = 240, panel_h = 320;
static bool hs_enabled = true;
static bool hs_wake_lock = true;
static int hs_mode = HS_MODE_WALLPAPER;
static bool hs_clock_widget = true;
static int hs_clock_style = HS_CLOCK_A;
static bool hs_mini_player_on = true;

// Unified Home Screen visual container (shared between homescreen_screen and
// hs_lock_overlay on lv_layer_top())
static lv_obj_t *hs_content;
static lv_obj_t *hs_media_host;
static lv_obj_t *hs_cue;
static lv_obj_t *hs_lock_overlay;
static bool hs_media_active;
static bool hs_media_viz;
static bool hs_media_screen_on;

// Home screen widgets
static lv_obj_t *hs_bg_img;
static lv_obj_t *hs_clock_a_box;
static lv_obj_t *hs_clock_a_time_shadow;
static lv_obj_t *hs_clock_a_time;
static lv_obj_t *hs_clock_a_date;
static lv_obj_t *hs_clock_b_box;
static lv_obj_t *hs_clock_b_hour;
static lv_obj_t *hs_clock_b_min;
static lv_obj_t *hs_clock_b_date;
static lv_obj_t *hs_clock_c_box;
static lv_obj_t *hs_clock_c_img;
static lv_obj_t *hs_clock_c_label;
static lv_obj_t *hs_np_pill;
static lv_obj_t *hs_np_icon;
static lv_obj_t *hs_np_title;
static lv_obj_t *hs_np_artist;

// Analog clock ARGB8888 canvas buffer (no LV_USE_LINE required)
#define ANALOG_SZ 124
static lv_color32_t analog_pixels[ANALOG_SZ * ANALOG_SZ];
static lv_image_dsc_t analog_dsc;
static int last_clock_key = -1;

// Home screen settings widgets
static lv_obj_t *set_enable_sw;
static lv_obj_t *set_wake_row, *set_wake_sw;
static lv_obj_t *set_mode_card;
static lv_obj_t *set_mode_pills[HS_MODE_COUNT];
static lv_obj_t *set_album_card;
static lv_obj_t *set_album_fill_pill, *set_album_framed_pill;
static lv_obj_t *set_viz_card, *set_viz_layers_group;
static lv_obj_t *set_viz_full_row, *set_viz_full_sw;
static const char *const hs_viz_styles[] = {
	[SCREENSAVER_VIZ_STYLE_NEON] = "screensaver_viz_neon",
	[SCREENSAVER_VIZ_STYLE_LED] = "screensaver_viz_led",
	[SCREENSAVER_VIZ_STYLE_FILAMENTS] = "screensaver_viz_filaments",
	[SCREENSAVER_VIZ_STYLE_PULSE_LINES] = "screensaver_viz_pulse_lines",
	[SCREENSAVER_VIZ_STYLE_TAPE_DECK] = "screensaver_viz_tape_deck",
};
static lv_obj_t *set_viz_style_pills[sizeof(hs_viz_styles) / sizeof(hs_viz_styles[0])];
static const struct {
	const char *label;
	filaments_layer_t layer;
} hs_viz_layers[] = {
	{"screensaver_viz_sharp", FILAMENTS_SHARP},
	{"screensaver_viz_soft", FILAMENTS_SOFT},
	{"screensaver_viz_sparks", FILAMENTS_SPARKS},
	{"screensaver_viz_tunnel", FILAMENTS_TUNNEL},
};
static lv_obj_t *set_viz_layer_pills[sizeof(hs_viz_layers) / sizeof(hs_viz_layers[0])];
static lv_obj_t *set_clock_widget_row, *set_clock_widget_sw;
static lv_obj_t *set_clock_style_card;
static lv_obj_t *set_clock_pills[HS_CLOCK_COUNT];
static lv_obj_t *set_np_row, *set_np_sw;

// Swipe gesture & live directional slide animation state
enum {
	HS_DRAG_NONE = 0,
	HS_DRAG_UP = 1,
	HS_DRAG_LEFT = 2,
};

#define HS_DRAG_ENGAGE_PX 12
#define HS_SLIDE_ANIM_MS 220

static bool hs_tracking;
static lv_point_t hs_swipe_start;
static bool hs_swipe_consumed;
static int hs_drag_mode = HS_DRAG_NONE;
static lv_obj_t *hs_slide_panel;
static lv_draw_buf_t *hs_menu_snap;
static bool hs_slide_anim_running;

// Wake-lock overlay drag/dismiss state
static bool hs_lock_tracking;
static lv_point_t hs_lock_start;
static int hs_lock_drag_mode = HS_DRAG_NONE;
static bool hs_lock_anim_running;
static bool hs_lock_dismissing;
static bool hs_lock_topbar_was_hidden;

static bool hs_lock_is_visible(void) {
	return hs_lock_overlay && !lv_obj_is_hidden(hs_lock_overlay);
}

static void hs_sync_display_mode(bool active, bool screen_on);
static void hs_lock_finish_dismiss(void);

static int clamp_int(int v, int lo, int hi) {
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static void hs_load_config(void) {
	hs_enabled = config_get_bool("homescreen", "enabled", true);
	hs_wake_lock = config_get_bool("homescreen", "wake_lock", true);
	hs_mode = clamp_int((int)config_get_int("homescreen", "mode", HS_MODE_WALLPAPER), 0, HS_MODE_COUNT - 1);
	hs_clock_widget = config_get_bool("homescreen", "clock_widget", true);
	hs_clock_style = clamp_int((int)config_get_int("homescreen", "clock_style", HS_CLOCK_A), 0, HS_CLOCK_COUNT - 1);
	hs_mini_player_on = config_get_bool("homescreen", "mini_player", true);
}

static void hs_save_config(void) {
	config_set_bool("homescreen", "enabled", hs_enabled);
	config_set_bool("homescreen", "wake_lock", hs_wake_lock);
	config_set_int("homescreen", "mode", hs_mode);
	config_set_bool("homescreen", "clock_widget", hs_clock_widget);
	config_set_int("homescreen", "clock_style", hs_clock_style);
	config_set_bool("homescreen", "mini_player", hs_mini_player_on);
	config_save();
}

bool homescreen_enabled(void) {
	return hs_enabled;
}

static void hs_apply_wallpaper_to_ui(void) {
	if (!hs_bg_img) {
		return;
	}
	const lv_image_dsc_t *src = glassbg_source();
	if (!src || src->header.w == 0 || src->header.h == 0) {
		return;
	}
	lv_image_set_src(hs_bg_img, src);
	uint32_t sx = (uint32_t)(LV_SCALE_NONE * panel_w / (int)src->header.w);
	uint32_t sy = (uint32_t)(LV_SCALE_NONE * panel_h / (int)src->header.h);
	lv_image_set_scale(hs_bg_img, sx > sy ? sx : sy);
	lv_image_set_inner_align(hs_bg_img, LV_IMAGE_ALIGN_CENTER);
	lv_obj_invalidate(hs_bg_img);
}

// ---------------------------------------------------------------------------
// Analog clock (Kiểu C) software renderer into ARGB8888 (no LV_USE_LINE needed)
// ---------------------------------------------------------------------------

static const int16_t SIN60[60] = {
	0,    107,  213,  316,  416,  512,  602,  685,  761,  828,
	887,  935,  974,  1002, 1018, 1024, 1018, 1002, 974,  935,
	887,  828,  761,  685,  602,  512,  416,  316,  213,  107,
	0,    -107, -213, -316, -416, -512, -602, -685, -761, -828,
	-887, -935, -974, -1002,-1018,-1024,-1018,-1002,-974, -935,
	-887, -828, -761, -685, -602, -512, -416, -316, -213, -107,
};

static inline void blend_px(lv_color32_t *dst, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
	if (a == 0) return;
	if (a == 255 || dst->alpha == 0) {
		dst->red = r;
		dst->green = g;
		dst->blue = b;
		dst->alpha = a;
		return;
	}
	uint32_t out_a = (uint32_t)a + ((uint32_t)dst->alpha * (255u - a)) / 255u;
	if (out_a == 0) return;
	dst->red = (uint8_t)(((uint32_t)r * a + (uint32_t)dst->red * dst->alpha * (255u - a) / 255u) / out_a);
	dst->green = (uint8_t)(((uint32_t)g * a + (uint32_t)dst->green * dst->alpha * (255u - a) / 255u) / out_a);
	dst->blue = (uint8_t)(((uint32_t)b * a + (uint32_t)dst->blue * dst->alpha * (255u - a) / 255u) / out_a);
	dst->alpha = (uint8_t)out_a;
}

static void draw_capsule(float x0, float y0, float x1, float y1, float half_w,
						 uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
	float dx = x1 - x0;
	float dy = y1 - y0;
	float len2 = dx * dx + dy * dy;
	int min_x = clamp_int((int)((x0 < x1 ? x0 : x1) - half_w - 2), 0, ANALOG_SZ - 1);
	int max_x = clamp_int((int)((x0 > x1 ? x0 : x1) + half_w + 2), 0, ANALOG_SZ - 1);
	int min_y = clamp_int((int)((y0 < y1 ? y0 : y1) - half_w - 2), 0, ANALOG_SZ - 1);
	int max_y = clamp_int((int)((y0 > y1 ? y0 : y1) + half_w + 2), 0, ANALOG_SZ - 1);
	float outer = half_w + 0.8f;
	float outer2 = outer * outer;

	for (int py = min_y; py <= max_y; py++) {
		for (int px = min_x; px <= max_x; px++) {
			float fx = (float)px + 0.5f - x0;
			float fy = (float)py + 0.5f - y0;
			float t = (len2 > 0.001f) ? (fx * dx + fy * dy) / len2 : 0.0f;
			if (t < 0.0f) t = 0.0f;
			if (t > 1.0f) t = 1.0f;
			float cx = fx - dx * t;
			float cy = fy - dy * t;
			float d2 = cx * cx + cy * cy;
			if (d2 >= outer2) continue;
			float cov = 1.0f;
			if (d2 > half_w * half_w) {
				uint32_t d_q8 = utils_isqrt32((uint32_t)(d2 * 65536.0f));
				float d = (float)d_q8 / 256.0f;
				cov = (outer - d) / 0.8f;
				if (cov < 0.0f) cov = 0.0f;
				if (cov > 1.0f) cov = 1.0f;
			}
			blend_px(&analog_pixels[py * ANALOG_SZ + px], r, g, b, (uint8_t)((float)a * cov));
		}
	}
}

static void render_analog_dial(int hour, int minute, int second) {
	const float c = (float)ANALOG_SZ * 0.5f;
	const float r_bg = 59.0f;
	const float r_rim = 60.5f;

	for (int y = 0; y < ANALOG_SZ; y++) {
		for (int x = 0; x < ANALOG_SZ; x++) {
			float fx = (float)x + 0.5f - c;
			float fy = (float)y + 0.5f - c;
			float d2 = fx * fx + fy * fy;
			lv_color32_t px = {0, 0, 0, 0};
			if (d2 <= r_rim * r_rim) {
				if (d2 <= (r_bg - 1.5f) * (r_bg - 1.5f)) {
					px.red = 12; px.green = 16; px.blue = 28; px.alpha = 132;
				} else {
					px.red = 255; px.green = 255; px.blue = 255; px.alpha = 86;
				}
			}
			analog_pixels[y * ANALOG_SZ + x] = px;
		}
	}

	for (int i = 0; i < 12; i++) {
		int idx = (i * 5) % 60;
		float sx = (float)SIN60[idx] / 1024.0f;
		float sy = -(float)SIN60[(idx + 15) % 60] / 1024.0f;
		bool major = (i % 3 == 0);
		float r0 = major ? 45.0f : 49.0f;
		float r1 = 54.0f;
		draw_capsule(c + sx * r0, c + sy * r0, c + sx * r1, c + sy * r1,
					 major ? 1.3f : 0.8f, 255, 255, 255, major ? 235 : 130);
	}

	int h_idx = ((hour % 12) * 5 + minute / 12) % 60;
	float hsx = (float)SIN60[h_idx] / 1024.0f;
	float hsy = -(float)SIN60[(h_idx + 15) % 60] / 1024.0f;
	draw_capsule(c, c, c + hsx * 30.0f, c + hsy * 30.0f, 2.2f, 255, 255, 255, 255);

	int m_idx = minute % 60;
	float msx = (float)SIN60[m_idx] / 1024.0f;
	float msy = -(float)SIN60[(m_idx + 15) % 60] / 1024.0f;
	draw_capsule(c, c, c + msx * 42.0f, c + msy * 42.0f, 1.4f, 255, 255, 255, 240);

	int s_idx = second % 60;
	float ssx = (float)SIN60[s_idx] / 1024.0f;
	float ssy = -(float)SIN60[(s_idx + 15) % 60] / 1024.0f;
	draw_capsule(c - ssx * 8.0f, c - ssy * 8.0f, c + ssx * 46.0f, c + ssy * 46.0f, 0.8f, 255, 255, 255, 185);

	draw_capsule(c, c, c, c, 3.2f, 255, 255, 255, 255);

	if (hs_clock_c_img) {
		lv_obj_invalidate(hs_clock_c_img);
	}
}

// ---------------------------------------------------------------------------
// Home screen clock & Now Playing refresh
// ---------------------------------------------------------------------------

static void format_date_str(const struct tm *tm_now, char *out, size_t out_sz) {
	static const char *const DAY_KEYS[7] = {
		"homescreen_day_sun", "homescreen_day_mon", "homescreen_day_tue",
		"homescreen_day_wed", "homescreen_day_thu", "homescreen_day_fri",
		"homescreen_day_sat",
	};
	int wday = (tm_now->tm_wday >= 0 && tm_now->tm_wday < 7) ? tm_now->tm_wday : 0;
	snprintf(out, out_sz, "%s, %02d/%02d/%04d", tr(DAY_KEYS[wday]), tm_now->tm_mday, tm_now->tm_mon + 1,
			 tm_now->tm_year + 1900);
}

static void hs_apply_clock_visibility(void) {
	if (!hs_clock_a_box) return;
	bool show = hs_clock_widget && !hs_media_active;
	lv_obj_set_hidden(hs_clock_a_box, !show || hs_clock_style != HS_CLOCK_A);
	lv_obj_set_hidden(hs_clock_b_box, !show || hs_clock_style != HS_CLOCK_B);
	lv_obj_set_hidden(hs_clock_c_box, !show || hs_clock_style != HS_CLOCK_C);
}

static void hs_update_clock(bool force) {
	time_t now = time(NULL);
	struct tm local;
	localtime_r(&now, &local);

	int key = (hs_clock_style == HS_CLOCK_C)
				  ? (local.tm_hour * 3600 + local.tm_min * 60 + local.tm_sec)
				  : (local.tm_hour * 60 + local.tm_min);
	if (!force && key == last_clock_key) {
		return;
	}
	last_clock_key = key;

	char hm[16];
	clock_format_hm(hm, sizeof(hm), local.tm_hour, local.tm_min);
	char date_buf[48];
	format_date_str(&local, date_buf, sizeof(date_buf));

	int disp_h = local.tm_hour;
	if (!clock_use_24h()) {
		disp_h = disp_h % 12;
		if (disp_h == 0) disp_h = 12;
	}
	char hh[8], mm[8];
	snprintf(hh, sizeof(hh), "%02d", disp_h);
	snprintf(mm, sizeof(mm), "%02d", local.tm_min);

	if (hs_clock_a_time_shadow) lv_label_set_text(hs_clock_a_time_shadow, hm);
	if (hs_clock_a_time) lv_label_set_text(hs_clock_a_time, hm);
	if (hs_clock_a_date) lv_label_set_text(hs_clock_a_date, date_buf);
	if (hs_clock_b_hour) lv_label_set_text(hs_clock_b_hour, hh);
	if (hs_clock_b_min) lv_label_set_text(hs_clock_b_min, mm);
	if (hs_clock_b_date) lv_label_set_text(hs_clock_b_date, date_buf);
	if (hs_clock_c_label) {
		char combo[72];
		snprintf(combo, sizeof(combo), "%s \xC2\xB7 %s", hm, date_buf);
		lv_label_set_text(hs_clock_c_label, combo);
	}
	if (hs_clock_widget && hs_clock_style == HS_CLOCK_C) {
		render_analog_dial(local.tm_hour, local.tm_min, local.tm_sec);
	}
}

static void hs_update_now_playing(void) {
	if (!hs_np_pill) return;
	if (hs_media_active || !hs_mini_player_on) {
		lv_obj_set_hidden(hs_np_pill, true);
		return;
	}
	device_state_t st;
	device_state_get(&st);
	bool loaded = (st.current_file[0] != '\0' || st.live) && st.status != AUDIO_STATUS_STOPPED;
	if (!loaded) {
		lv_obj_set_hidden(hs_np_pill, true);
		return;
	}
	const char *title = st.metadata.title[0] ? st.metadata.title : (st.live ? tr("player_live") : st.current_file);
	if (!st.metadata.title[0] && !st.live) {
		const char *slash = strrchr(st.current_file, '/');
		if (slash) title = slash + 1;
	}
	const char *artist = st.metadata.artist[0] ? st.metadata.artist : "";
	scrolltext_set(hs_np_title, title);
	scrolltext_set(hs_np_artist, artist);
	lv_obj_set_hidden(hs_np_artist, artist[0] == '\0');
	lv_image_set_src(hs_np_icon, st.status == AUDIO_STATUS_PLAYING ? &icon_pause : &icon_play);
	lv_obj_set_hidden(hs_np_pill, false);
}

static void hs_sync_display_mode(bool active, bool screen_on) {
	if (!hs_media_host) {
		return;
	}
	if (!active) {
		if (hs_media_active) {
			screensaver_host_deactivate();
			lv_obj_set_hidden(hs_media_host, true);
			hs_media_active = false;
		}
		return;
	}

	bool want_media = false;
	bool use_viz = false;
	if (hs_mode == HS_MODE_ALBUM) {
		device_state_t st;
		device_state_get(&st);
		want_media = (st.live || st.current_file[0] != '\0');
		use_viz = false;
	} else if (hs_mode == HS_MODE_VISUALIZER) {
		want_media = screensaver_music_playing();
		use_viz = true;
	}

	if (want_media) {
		if (hs_clock_a_box) lv_obj_set_hidden(hs_clock_a_box, true);
		if (hs_clock_b_box) lv_obj_set_hidden(hs_clock_b_box, true);
		if (hs_clock_c_box) lv_obj_set_hidden(hs_clock_c_box, true);
		if (hs_np_pill) lv_obj_set_hidden(hs_np_pill, true);
		lv_obj_set_hidden(hs_media_host, false);
		if (!hs_media_active || hs_media_viz != use_viz || hs_media_screen_on != screen_on) {
			screensaver_host_activate(use_viz, screen_on);
			hs_media_active = true;
			hs_media_viz = use_viz;
			hs_media_screen_on = screen_on;
		}
		if (hs_cue) {
			lv_obj_set_hidden(hs_cue, use_viz && screensaver_get_visualizer_fullscreen());
		}
		if (hs_lock_is_visible()) {
			if (use_viz && screensaver_get_visualizer_fullscreen()) {
				lv_obj_move_foreground(hs_lock_overlay);
			} else {
				topbar_set_hidden(false);
				topbar_bring_to_front();
			}
		}
	} else {
		if (hs_media_active) {
			screensaver_host_deactivate();
			lv_obj_set_hidden(hs_media_host, true);
			hs_media_active = false;
		}
		if (hs_cue) {
			lv_obj_set_hidden(hs_cue, false);
		}
		hs_apply_clock_visibility();
		hs_update_clock(false);
		hs_update_now_playing();
		if (hs_lock_is_visible()) {
			topbar_set_hidden(false);
			topbar_bring_to_front();
		}
	}
}

static void hs_timer_cb(lv_timer_t *t) {
	(void)t;
	bool visible = hs_lock_is_visible() || (lv_screen_active() == homescreen_screen && !player_sheet_is_open());
	if (!visible) {
		return;
	}
	hs_sync_display_mode(true, power_screen_is_on());
	if (!hs_media_active) {
		hs_update_clock(false);
		hs_update_now_playing();
	}
}

static void hs_slide_cleanup(void);
static void hs_slide_exec_x(void *var, int32_t v);
static void hs_slide_exec_y(void *var, int32_t v);

static void hs_screen_loaded_cb(lv_event_t *e) {
	(void)e;
	if (hs_content) {
		lv_anim_delete(hs_content, hs_slide_exec_x);
		lv_anim_delete(hs_content, hs_slide_exec_y);
		hs_slide_anim_running = false;
		hs_slide_cleanup();
		lv_obj_set_pos(hs_content, 0, 0);
	}
	if (!hs_lock_is_visible() && hs_content && lv_obj_get_parent(hs_content) != homescreen_screen) {
		lv_obj_set_parent(hs_content, homescreen_screen);
	}
	hs_apply_wallpaper_to_ui();
	hs_apply_clock_visibility();
	hs_update_clock(true);
	hs_update_now_playing();
	if (!hs_lock_is_visible()) {
		hs_sync_display_mode(true, power_screen_is_on());
	}
}

static void hs_screen_unloaded_cb(lv_event_t *e) {
	(void)e;
	if (!hs_lock_is_visible()) {
		hs_sync_display_mode(false, false);
	}
}

// ---------------------------------------------------------------------------
// Button-free directional drag & slide animation on homescreen_screen
//   - Swipe Up   -> Home Screen (hs_content) slides upward, revealing Main Menu
//   - Swipe Left -> Home Screen (hs_content) slides leftward, revealing Main Menu
// ---------------------------------------------------------------------------

static void hs_slide_cleanup(void) {
	if (hs_slide_panel) {
		lv_obj_delete(hs_slide_panel);
		hs_slide_panel = NULL;
	}
	if (hs_menu_snap) {
		lv_draw_buf_destroy(hs_menu_snap);
		hs_menu_snap = NULL;
	}
}

static bool hs_slide_build(void) {
	hs_slide_cleanup();
	if (!main_menu_screen || !hs_content) {
		return false;
	}

	bool glass = theme_is_liquid_glass();
	lv_obj_update_layout(main_menu_screen);
	hs_menu_snap = lv_snapshot_take(main_menu_screen, glass ? LV_COLOR_FORMAT_ARGB8888 : LV_COLOR_FORMAT_RGB565);
	if (!hs_menu_snap) {
		return false;
	}

	hs_slide_panel = lv_obj_create(homescreen_screen);
	lv_obj_remove_style_all(hs_slide_panel);
	lv_obj_set_pos(hs_slide_panel, 0, 0);
	lv_obj_set_size(hs_slide_panel, panel_w, panel_h);
	lv_obj_set_scrollable(hs_slide_panel, false);
	lv_obj_set_clickable(hs_slide_panel, false);
	lv_obj_set_style_bg_color(hs_slide_panel, theme()->screen_bg, 0);
	lv_obj_set_style_bg_opa(hs_slide_panel, LV_OPA_COVER, 0);
	lv_obj_move_to_index(hs_slide_panel, 0);

	if (glass) {
		const lv_image_dsc_t *src = glassbg_source();
		if (src && src->header.w > 0 && src->header.h > 0) {
			lv_obj_t *bg = lv_image_create(hs_slide_panel);
			lv_obj_set_pos(bg, 0, 0);
			lv_obj_set_size(bg, panel_w, panel_h);
			lv_image_set_src(bg, src);
			uint32_t sx = (uint32_t)(LV_SCALE_NONE * panel_w / (int)src->header.w);
			uint32_t sy = (uint32_t)(LV_SCALE_NONE * panel_h / (int)src->header.h);
			lv_image_set_scale(bg, sx > sy ? sx : sy);
			lv_image_set_inner_align(bg, LV_IMAGE_ALIGN_CENTER);
			lv_obj_set_style_image_recolor(bg, lv_color_black(), 0);
			lv_obj_set_style_image_recolor_opa(bg, glassbg_dim_opa(), 0);
			lv_obj_set_clickable(bg, false);
		}
	}

	lv_obj_t *img = lv_image_create(hs_slide_panel);
	lv_image_set_src(img, hs_menu_snap);
	lv_obj_set_pos(img, 0, 0);
	lv_obj_set_clickable(img, false);
	return true;
}

static void hs_slide_exec_x(void *var, int32_t v) {
	lv_obj_set_x((lv_obj_t *)var, v);
}

static void hs_slide_exec_y(void *var, int32_t v) {
	lv_obj_set_y((lv_obj_t *)var, v);
}

static void hs_slide_commit_done(lv_anim_t *a) {
	(void)a;
	hs_sync_display_mode(false, false);
	switch_screen(main_menu_screen);
	if (hs_content) {
		lv_obj_set_pos(hs_content, 0, 0);
	}
	hs_slide_cleanup();
	hs_slide_anim_running = false;
}

static void hs_slide_cancel_done(lv_anim_t *a) {
	(void)a;
	if (hs_content) {
		lv_obj_set_pos(hs_content, 0, 0);
	}
	hs_slide_cleanup();
	hs_slide_anim_running = false;
}

static void hs_slide_finish(int mode, int from, int to, bool commit) {
	if (!hs_slide_panel || !hs_content) {
		hs_slide_anim_running = false;
		if (hs_content) {
			lv_obj_set_pos(hs_content, 0, 0);
		}
		if (commit) {
			hs_sync_display_mode(false, false);
			switch_screen(main_menu_screen);
		}
		return;
	}
	lv_anim_delete(hs_content, hs_slide_exec_x);
	lv_anim_delete(hs_content, hs_slide_exec_y);
	hs_slide_anim_running = true;
	lv_anim_t a;
	lv_anim_init(&a);
	lv_anim_set_var(&a, hs_content);
	lv_anim_set_exec_cb(&a, mode == HS_DRAG_UP ? hs_slide_exec_y : hs_slide_exec_x);
	lv_anim_set_values(&a, from, to);
	lv_anim_set_duration(&a, HS_SLIDE_ANIM_MS);
	lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
	lv_anim_set_completed_cb(&a, commit ? hs_slide_commit_done : hs_slide_cancel_done);
	lv_anim_start(&a);
}

static void hs_swipe_cb(lv_event_t *e) {
	lv_event_code_t code = lv_event_get_code(e);
	lv_indev_t *indev = lv_indev_active();
	if (!indev) return;

	if (code == LV_EVENT_PRESSED) {
		if (hs_slide_anim_running || player_sheet_is_open()) {
			hs_tracking = false;
			return;
		}
		lv_indev_get_point(indev, &hs_swipe_start);
		if (hs_swipe_start.y < HS_TOP_EDGE_GUARD_PX) {
			hs_tracking = false;
			return;
		}
		hs_tracking = true;
		hs_drag_mode = HS_DRAG_NONE;
		hs_swipe_consumed = false;
		return;
	}

	if (!hs_tracking) return;

	lv_point_t pt;
	lv_indev_get_point(indev, &pt);
	int dx = pt.x - hs_swipe_start.x;
	int dy = pt.y - hs_swipe_start.y;

	if (code == LV_EVENT_PRESSING) {
		if (hs_drag_mode == HS_DRAG_NONE) {
			if (dy <= -HS_DRAG_ENGAGE_PX && -dy >= LV_ABS(dx)) {
				hs_drag_mode = HS_DRAG_UP;
			} else if (dx <= -HS_DRAG_ENGAGE_PX && -dx > LV_ABS(dy)) {
				hs_drag_mode = HS_DRAG_LEFT;
			} else if (dy >= HS_DRAG_ENGAGE_PX * 2 || dx >= HS_DRAG_ENGAGE_PX * 2) {
				hs_tracking = false;
				return;
			} else {
				return;
			}
			hs_swipe_consumed = true;
			if (!hs_slide_build()) {
				hs_drag_mode = HS_DRAG_NONE;
				hs_tracking = false;
				return;
			}
		}
		if (hs_content) {
			if (hs_drag_mode == HS_DRAG_UP) {
				lv_obj_set_pos(hs_content, 0, clamp_int(dy, -panel_h, 0));
			} else if (hs_drag_mode == HS_DRAG_LEFT) {
				lv_obj_set_pos(hs_content, clamp_int(dx, -panel_w, 0), 0);
			}
		}
		return;
	}

	if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
		hs_tracking = false;
		int mode = hs_drag_mode;
		hs_drag_mode = HS_DRAG_NONE;

		if (mode == HS_DRAG_NONE) {
			if (code == LV_EVENT_RELEASED) {
				bool fast_up = (dy <= -HS_SWIPE_MIN_PX && -dy >= LV_ABS(dx));
				bool fast_left = (dx <= -HS_SWIPE_MIN_PX && -dx > LV_ABS(dy));
				if (fast_up || fast_left) {
					hs_swipe_consumed = true;
					int fm = fast_up ? HS_DRAG_UP : HS_DRAG_LEFT;
					if (hs_slide_build()) {
						lv_obj_set_pos(hs_content, 0, 0);
						if (fm == HS_DRAG_UP) {
							hs_slide_finish(HS_DRAG_UP, 0, -panel_h, true);
						} else {
							hs_slide_finish(HS_DRAG_LEFT, 0, -panel_w, true);
						}
					} else {
						hs_sync_display_mode(false, false);
						switch_screen(main_menu_screen);
					}
				}
			}
			return;
		}

		if (mode == HS_DRAG_UP) {
			int cur = clamp_int(dy, -panel_h, 0);
			bool commit = (code == LV_EVENT_RELEASED) && (-dy > panel_h / 5);
			hs_slide_finish(HS_DRAG_UP, cur, commit ? -panel_h : 0, commit);
		} else {
			int cur = clamp_int(dx, -panel_w, 0);
			bool commit = (code == LV_EVENT_RELEASED) && (-dx > panel_w / 5);
			hs_slide_finish(HS_DRAG_LEFT, cur, commit ? -panel_w : 0, commit);
		}
	}
}

static void hs_np_clicked_cb(lv_event_t *e) {
	(void)e;
	if (hs_swipe_consumed) {
		hs_swipe_consumed = false;
		return;
	}
	if (hs_lock_is_visible()) {
		hs_lock_finish_dismiss();
		if (!player_sheet_is_open()) {
			switch_screen(player_screen);
		}
		return;
	}
	hs_sync_display_mode(false, false);
	switch_screen(player_screen);
}

// ---------------------------------------------------------------------------
// Wake-lock overlay on lv_layer_top() (returns directly to previous task)
// ---------------------------------------------------------------------------

static void hs_lock_finish_dismiss(void) {
	if (!hs_lock_overlay) {
		return;
	}
	lv_anim_delete(hs_lock_overlay, hs_slide_exec_x);
	lv_anim_delete(hs_lock_overlay, hs_slide_exec_y);
	hs_lock_anim_running = false;
	hs_lock_dismissing = false;
	lv_obj_set_hidden(hs_lock_overlay, true);
	lv_obj_set_pos(hs_lock_overlay, 0, 0);
	if (hs_lock_topbar_was_hidden) {
		topbar_set_hidden(true);
		hs_lock_topbar_was_hidden = false;
	}
	if (hs_content && lv_obj_get_parent(hs_content) != homescreen_screen) {
		lv_obj_set_parent(hs_content, homescreen_screen);
	}
	bool on_home = (lv_screen_active() == homescreen_screen && !player_sheet_is_open());
	hs_sync_display_mode(on_home, true);
	power_notify_activity();
	if (videoplayer_ui_is_suspended()) {
		videoplayer_ui_resume();
	}
}

static void hs_lock_anim_done_cb(lv_anim_t *a) {
	(void)a;
	if (hs_lock_dismissing) {
		hs_lock_finish_dismiss();
	} else {
		lv_obj_set_pos(hs_lock_overlay, 0, 0);
		hs_lock_anim_running = false;
	}
}

static void hs_lock_slide_finish(int mode, int from, int to, bool dismiss) {
	if (!hs_lock_overlay) {
		return;
	}
	lv_anim_delete(hs_lock_overlay, hs_slide_exec_x);
	lv_anim_delete(hs_lock_overlay, hs_slide_exec_y);
	hs_lock_anim_running = true;
	hs_lock_dismissing = dismiss;
	lv_anim_t a;
	lv_anim_init(&a);
	lv_anim_set_var(&a, hs_lock_overlay);
	lv_anim_set_exec_cb(&a, mode == HS_DRAG_UP ? hs_slide_exec_y : hs_slide_exec_x);
	lv_anim_set_values(&a, from, to);
	lv_anim_set_duration(&a, HS_SLIDE_ANIM_MS);
	lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
	lv_anim_set_completed_cb(&a, hs_lock_anim_done_cb);
	lv_anim_start(&a);
}

static void hs_lock_drag_cb(lv_event_t *e) {
	lv_event_code_t code = lv_event_get_code(e);
	lv_indev_t *indev = lv_indev_active();
	if (!indev) return;

	if (code == LV_EVENT_PRESSED) {
		power_notify_activity();
		if (hs_lock_anim_running) {
			hs_lock_tracking = false;
			return;
		}
		lv_indev_get_point(indev, &hs_lock_start);
		lv_anim_delete(hs_lock_overlay, hs_slide_exec_x);
		lv_anim_delete(hs_lock_overlay, hs_slide_exec_y);
		hs_lock_tracking = true;
		hs_lock_drag_mode = HS_DRAG_NONE;
		hs_swipe_consumed = false;
		return;
	}

	if (!hs_lock_tracking) return;

	lv_point_t pt;
	lv_indev_get_point(indev, &pt);
	int dx = pt.x - hs_lock_start.x;
	int dy = pt.y - hs_lock_start.y;

	if (code == LV_EVENT_PRESSING) {
		if (hs_lock_drag_mode == HS_DRAG_NONE) {
			if (dy <= -HS_DRAG_ENGAGE_PX && -dy >= LV_ABS(dx)) {
				hs_lock_drag_mode = HS_DRAG_UP;
			} else if (dx <= -HS_DRAG_ENGAGE_PX && -dx > LV_ABS(dy)) {
				hs_lock_drag_mode = HS_DRAG_LEFT;
			} else if (dy >= HS_DRAG_ENGAGE_PX * 2 || dx >= HS_DRAG_ENGAGE_PX * 2) {
				hs_lock_tracking = false;
				return;
			} else {
				return;
			}
			hs_swipe_consumed = true;
		}
		if (hs_lock_drag_mode == HS_DRAG_UP) {
			lv_obj_set_pos(hs_lock_overlay, 0, clamp_int(dy, -panel_h, 0));
		} else if (hs_lock_drag_mode == HS_DRAG_LEFT) {
			lv_obj_set_pos(hs_lock_overlay, clamp_int(dx, -panel_w, 0), 0);
		}
		return;
	}

	if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
		hs_lock_tracking = false;
		int mode = hs_lock_drag_mode;
		hs_lock_drag_mode = HS_DRAG_NONE;

		if (mode == HS_DRAG_NONE) {
			if (code == LV_EVENT_RELEASED) {
				bool fast_up = (dy <= -HS_SWIPE_MIN_PX && -dy >= LV_ABS(dx));
				bool fast_left = (dx <= -HS_SWIPE_MIN_PX && -dx > LV_ABS(dy));
				if (fast_up || fast_left) {
					hs_swipe_consumed = true;
					if (fast_up) {
						hs_lock_slide_finish(HS_DRAG_UP, 0, -panel_h, true);
					} else {
						hs_lock_slide_finish(HS_DRAG_LEFT, 0, -panel_w, true);
					}
				}
			}
			return;
		}

		if (mode == HS_DRAG_UP) {
			int cur = clamp_int(dy, -panel_h, 0);
			bool dismiss = (code == LV_EVENT_RELEASED) && (-dy > panel_h / 5);
			hs_lock_slide_finish(HS_DRAG_UP, cur, dismiss ? -panel_h : 0, dismiss);
		} else {
			int cur = clamp_int(dx, -panel_w, 0);
			bool dismiss = (code == LV_EVENT_RELEASED) && (-dx > panel_w / 5);
			hs_lock_slide_finish(HS_DRAG_LEFT, cur, dismiss ? -panel_w : 0, dismiss);
		}
	}
}

bool homescreen_wake_prepare(void) {
	if (!hs_content || !hs_lock_overlay) {
		return false;
	}
	lv_anim_delete(hs_content, hs_slide_exec_x);
	lv_anim_delete(hs_content, hs_slide_exec_y);
	hs_slide_anim_running = false;
	hs_slide_cleanup();
	lv_obj_set_pos(hs_content, 0, 0);

	bool waking = power_screen_is_on();
	if (!hs_enabled || !hs_wake_lock) {
		if (hs_lock_is_visible()) {
			hs_lock_finish_dismiss();
		}
		if (lv_screen_active() == homescreen_screen && !player_sheet_is_open()) {
			hs_sync_display_mode(true, waking);
		}
		return false;
	}

	// Already on the root Home Screen (no Now Playing sheet on top): refresh
	// in place rather than stacking a duplicate wake overlay on top of it.
	if (lv_screen_active() == homescreen_screen && !player_sheet_is_open() && !hs_lock_is_visible()) {
		if (lv_obj_get_parent(hs_content) != homescreen_screen) {
			lv_obj_set_parent(hs_content, homescreen_screen);
		}
		hs_apply_wallpaper_to_ui();
		hs_update_clock(true);
		hs_update_now_playing();
		hs_sync_display_mode(true, waking);
		return true;
	}

	// Raise unified Home Screen lock overlay over whatever task was active.
	if (!hs_lock_is_visible()) {
		hs_lock_topbar_was_hidden = topbar_is_hidden();
	}
	if (lv_obj_get_parent(hs_content) != hs_lock_overlay) {
		lv_obj_set_parent(hs_content, hs_lock_overlay);
	}
	lv_anim_delete(hs_lock_overlay, hs_slide_exec_x);
	lv_anim_delete(hs_lock_overlay, hs_slide_exec_y);
	hs_lock_anim_running = false;
	hs_lock_dismissing = false;
	lv_obj_set_pos(hs_lock_overlay, 0, 0);
	lv_obj_set_hidden(hs_lock_overlay, false);
	lv_obj_move_foreground(hs_lock_overlay);
	hs_apply_wallpaper_to_ui();
	hs_update_clock(true);
	hs_update_now_playing();
	hs_sync_display_mode(true, waking);
	return true;
}

// ---------------------------------------------------------------------------
// Settings > Home screen (homescreen_settings_screen)
// ---------------------------------------------------------------------------

static void hs_refresh_settings_summary(void) {
	if (set_enable_sw) {
		if (hs_enabled) lv_obj_add_state(set_enable_sw, LV_STATE_CHECKED);
		else lv_obj_remove_state(set_enable_sw, LV_STATE_CHECKED);
	}
	if (set_wake_sw) {
		if (hs_wake_lock) lv_obj_add_state(set_wake_sw, LV_STATE_CHECKED);
		else lv_obj_remove_state(set_wake_sw, LV_STATE_CHECKED);
	}
	if (set_clock_widget_sw) {
		if (hs_clock_widget) lv_obj_add_state(set_clock_widget_sw, LV_STATE_CHECKED);
		else lv_obj_remove_state(set_clock_widget_sw, LV_STATE_CHECKED);
	}
	if (set_np_sw) {
		if (hs_mini_player_on) lv_obj_add_state(set_np_sw, LV_STATE_CHECKED);
		else lv_obj_remove_state(set_np_sw, LV_STATE_CHECKED);
	}
	for (int i = 0; i < HS_MODE_COUNT; i++) {
		if (set_mode_pills[i]) {
			settingsrow_pill_active(set_mode_pills[i], hs_mode == i);
		}
	}
	screensaver_style_t art_style = screensaver_style();
	if (set_album_fill_pill) settingsrow_pill_active(set_album_fill_pill, art_style == SCREENSAVER_STYLE_FILL);
	if (set_album_framed_pill) settingsrow_pill_active(set_album_framed_pill, art_style == SCREENSAVER_STYLE_FRAMED);

	screensaver_viz_style_t vstyle = screensaver_visualizer_style();
	for (size_t i = 0; i < sizeof(hs_viz_styles) / sizeof(hs_viz_styles[0]); i++) {
		if (set_viz_style_pills[i]) {
			settingsrow_pill_active(set_viz_style_pills[i], i == (size_t)vstyle);
		}
	}
	unsigned vlayers = screensaver_visualizer_layers();
	for (size_t i = 0; i < sizeof(hs_viz_layers) / sizeof(hs_viz_layers[0]); i++) {
		if (set_viz_layer_pills[i]) {
			settingsrow_pill_active(set_viz_layer_pills[i], (vlayers & hs_viz_layers[i].layer) != 0);
		}
	}
	if (set_viz_full_sw) {
		if (screensaver_get_visualizer_fullscreen()) lv_obj_add_state(set_viz_full_sw, LV_STATE_CHECKED);
		else lv_obj_remove_state(set_viz_full_sw, LV_STATE_CHECKED);
	}
	for (int i = 0; i < HS_CLOCK_COUNT; i++) {
		if (set_clock_pills[i]) {
			settingsrow_pill_active(set_clock_pills[i], hs_clock_style == i);
		}
	}

	if (set_wake_row) lv_obj_set_hidden(set_wake_row, !hs_enabled);
	if (set_mode_card) lv_obj_set_hidden(set_mode_card, !hs_enabled);
	if (set_album_card) lv_obj_set_hidden(set_album_card, !hs_enabled || hs_mode != HS_MODE_ALBUM);
	if (set_viz_card) lv_obj_set_hidden(set_viz_card, !hs_enabled || hs_mode != HS_MODE_VISUALIZER);
	if (set_viz_layers_group) {
		lv_obj_set_hidden(set_viz_layers_group,
						  !hs_enabled || hs_mode != HS_MODE_VISUALIZER || vstyle != SCREENSAVER_VIZ_STYLE_FILAMENTS);
	}
	if (set_viz_full_row) lv_obj_set_hidden(set_viz_full_row, !hs_enabled || hs_mode != HS_MODE_VISUALIZER);
	if (set_clock_widget_row) lv_obj_set_hidden(set_clock_widget_row, !hs_enabled);
	if (set_clock_style_card) lv_obj_set_hidden(set_clock_style_card, !hs_enabled || !hs_clock_widget);
	if (set_np_row) lv_obj_set_hidden(set_np_row, !hs_enabled);
}

static void set_enable_cb(lv_event_t *e) {
	hs_enabled = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
	hs_save_config();
	hs_refresh_settings_summary();
	theme_repaint();
}

static void set_wake_cb(lv_event_t *e) {
	hs_wake_lock = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
	hs_save_config();
	hs_refresh_settings_summary();
}

static void set_mode_pill_cb(lv_event_t *e) {
	if (player_sheet_drag_active() || switcher_back_drag_active()) return;
	int mode = (int)(intptr_t)lv_event_get_user_data(e);
	if (mode < 0 || mode >= HS_MODE_COUNT) return;
	hs_mode = mode;
	hs_save_config();
	hs_media_active = false;
	hs_refresh_settings_summary();
}

static void set_album_style_cb(lv_event_t *e) {
	if (player_sheet_drag_active() || switcher_back_drag_active()) return;
	screensaver_set_style((screensaver_style_t)(intptr_t)lv_event_get_user_data(e));
	hs_media_active = false;
	hs_refresh_settings_summary();
}

static void set_viz_style_cb(lv_event_t *e) {
	if (player_sheet_drag_active() || switcher_back_drag_active()) return;
	screensaver_set_visualizer_style((screensaver_viz_style_t)(intptr_t)lv_event_get_user_data(e));
	hs_media_active = false;
	hs_refresh_settings_summary();
}

static void set_viz_layer_cb(lv_event_t *e) {
	if (player_sheet_drag_active() || switcher_back_drag_active()) return;
	unsigned layer = (unsigned)(intptr_t)lv_event_get_user_data(e);
	screensaver_set_visualizer_layers(screensaver_visualizer_layers() ^ layer);
	hs_refresh_settings_summary();
}

static void set_viz_full_cb(lv_event_t *e) {
	screensaver_set_visualizer_fullscreen(lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED));
	hs_refresh_settings_summary();
}

static void set_clock_widget_cb(lv_event_t *e) {
	hs_clock_widget = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
	hs_save_config();
	hs_apply_clock_visibility();
	hs_update_clock(true);
	hs_refresh_settings_summary();
}

static void set_clock_pill_cb(lv_event_t *e) {
	if (player_sheet_drag_active() || switcher_back_drag_active()) return;
	int style = (int)(intptr_t)lv_event_get_user_data(e);
	if (style < 0 || style >= HS_CLOCK_COUNT) return;
	hs_clock_style = style;
	hs_save_config();
	hs_apply_clock_visibility();
	hs_update_clock(true);
	hs_refresh_settings_summary();
}

static void set_np_cb(lv_event_t *e) {
	hs_mini_player_on = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
	hs_save_config();
	hs_update_now_playing();
}

static void hs_refresh_theme(void) {
	hs_refresh_settings_summary();
	hs_apply_wallpaper_to_ui();
}

// ---------------------------------------------------------------------------
// Screen builders
// ---------------------------------------------------------------------------

static void style_clock_card(lv_obj_t *card, int radius, int pad_h, int pad_v) {
	lv_obj_set_style_bg_color(card, lv_color_make(12, 16, 28), 0);
	lv_obj_set_style_bg_opa(card, LV_OPA_50, 0);
	lv_obj_set_style_border_color(card, lv_color_white(), 0);
	lv_obj_set_style_border_opa(card, LV_OPA_30, 0);
	lv_obj_set_style_border_width(card, 1, 0);
	lv_obj_set_style_radius(card, radius, 0);
	lv_obj_set_style_pad_hor(card, pad_h, 0);
	lv_obj_set_style_pad_ver(card, pad_v, 0);
	lv_obj_set_scrollable(card, false);
	lv_obj_set_clickable(card, false);
}

static lv_obj_t *add_clock_divider(lv_obj_t *parent, int width) {
	lv_obj_t *line = lv_obj_create(parent);
	lv_obj_remove_style_all(line);
	lv_obj_set_size(line, width, 1);
	lv_obj_set_style_bg_color(line, lv_color_white(), 0);
	lv_obj_set_style_bg_opa(line, LV_OPA_20, 0);
	lv_obj_set_scrollable(line, false);
	lv_obj_set_clickable(line, false);
	return line;
}

static void build_home_screen(gui_config_t *cfg) {
	lv_obj_set_style_bg_color(homescreen_screen, lv_color_make(9, 11, 16), 0);
	lv_obj_set_style_bg_opa(homescreen_screen, LV_OPA_COVER, 0);
	lv_obj_set_scrollable(homescreen_screen, false);
	lv_obj_set_clickable(homescreen_screen, true);

	hs_content = lv_obj_create(homescreen_screen);
	lv_obj_remove_style_all(hs_content);
	lv_obj_set_pos(hs_content, 0, 0);
	lv_obj_set_size(hs_content, cfg->screen_width, cfg->screen_height);
	lv_obj_set_style_bg_color(hs_content, lv_color_make(9, 11, 16), 0);
	lv_obj_set_style_bg_opa(hs_content, LV_OPA_COVER, 0);
	lv_obj_set_scrollable(hs_content, false);
	lv_obj_set_clickable(hs_content, false);
	lv_obj_set_event_bubble(hs_content, true);

	hs_bg_img = lv_image_create(hs_content);
	lv_obj_set_pos(hs_bg_img, 0, 0);
	lv_obj_set_size(hs_bg_img, cfg->screen_width, cfg->screen_height);
	lv_obj_set_clickable(hs_bg_img, false);

	lv_obj_t *scrim = lv_obj_create(hs_content);
	lv_obj_remove_style_all(scrim);
	lv_obj_set_pos(scrim, 0, 0);
	lv_obj_set_size(scrim, cfg->screen_width, cfg->screen_height);
	lv_obj_set_style_bg_color(scrim, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(scrim, LV_OPA_20, 0);
	lv_obj_set_clickable(scrim, false);

	lv_obj_t *top_strip = lv_obj_create(hs_content);
	lv_obj_remove_style_all(top_strip);
	lv_obj_set_pos(top_strip, 0, 0);
	lv_obj_set_size(top_strip, cfg->screen_width, cfg->top_bar_height + 4);
	lv_obj_set_style_bg_color(top_strip, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(top_strip, LV_OPA_30, 0);
	lv_obj_set_clickable(top_strip, false);

	// --- Clock Style A (Modern horizontal inside glass card) ---
	hs_clock_a_box = lv_obj_create(hs_content);
	lv_obj_remove_style_all(hs_clock_a_box);
	lv_obj_set_size(hs_clock_a_box, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
	lv_obj_set_style_min_width(hs_clock_a_box, 188, 0);
	lv_obj_align(hs_clock_a_box, LV_ALIGN_CENTER, 0, -24);
	style_clock_card(hs_clock_a_box, 16, 16, 10);
	lv_obj_set_flex_flow(hs_clock_a_box, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(hs_clock_a_box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_row(hs_clock_a_box, 5, 0);

	lv_obj_t *time_wrap = lv_obj_create(hs_clock_a_box);
	lv_obj_remove_style_all(time_wrap);
	lv_obj_set_size(time_wrap, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
	lv_obj_set_scrollable(time_wrap, false);
	lv_obj_set_clickable(time_wrap, false);

	hs_clock_a_time_shadow = lv_label_create(time_wrap);
	lv_obj_add_flag(hs_clock_a_time_shadow, LV_OBJ_FLAG_FLOATING);
	lv_obj_align(hs_clock_a_time_shadow, LV_ALIGN_CENTER, 1, 1);
	lv_obj_set_style_text_font(hs_clock_a_time_shadow, &font_ui_64_bold, 0);
	lv_obj_set_style_text_color(hs_clock_a_time_shadow, lv_color_black(), 0);
	lv_obj_set_style_text_opa(hs_clock_a_time_shadow, LV_OPA_60, 0);
	lv_obj_set_clickable(hs_clock_a_time_shadow, false);

	hs_clock_a_time = lv_label_create(time_wrap);
	lv_obj_set_style_text_font(hs_clock_a_time, &font_ui_64_bold, 0);
	lv_obj_set_style_text_color(hs_clock_a_time, lv_color_white(), 0);
	lv_obj_set_clickable(hs_clock_a_time, false);

	add_clock_divider(hs_clock_a_box, 148);

	hs_clock_a_date = lv_label_create(hs_clock_a_box);
	lv_obj_set_style_text_font(hs_clock_a_date, &font_ui_14, 0);
	lv_obj_set_style_text_color(hs_clock_a_date, lv_color_white(), 0);
	lv_obj_set_clickable(hs_clock_a_date, false);

	// --- Clock Style B (2-line colorful inside glass card) ---
	hs_clock_b_box = lv_obj_create(hs_content);
	lv_obj_remove_style_all(hs_clock_b_box);
	lv_obj_set_size(hs_clock_b_box, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
	lv_obj_set_style_min_width(hs_clock_b_box, 178, 0);
	lv_obj_align(hs_clock_b_box, LV_ALIGN_CENTER, 0, -22);
	style_clock_card(hs_clock_b_box, 16, 18, 10);
	lv_obj_set_flex_flow(hs_clock_b_box, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(hs_clock_b_box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_row(hs_clock_b_box, 2, 0);

	hs_clock_b_hour = lv_label_create(hs_clock_b_box);
	lv_obj_set_style_text_font(hs_clock_b_hour, &font_ui_64_bold, 0);
	lv_obj_set_style_text_color(hs_clock_b_hour, lv_color_make(186, 230, 253), 0);
	lv_obj_set_clickable(hs_clock_b_hour, false);

	hs_clock_b_min = lv_label_create(hs_clock_b_box);
	lv_obj_set_style_text_font(hs_clock_b_min, &font_ui_64_bold, 0);
	lv_obj_set_style_text_color(hs_clock_b_min, lv_color_make(249, 168, 212), 0);
	lv_obj_set_clickable(hs_clock_b_min, false);

	lv_obj_t *b_div = add_clock_divider(hs_clock_b_box, 140);
	lv_obj_set_style_margin_top(b_div, 3, 0);
	lv_obj_set_style_margin_bottom(b_div, 2, 0);

	hs_clock_b_date = lv_label_create(hs_clock_b_box);
	lv_obj_set_style_text_font(hs_clock_b_date, &font_ui_14, 0);
	lv_obj_set_style_text_color(hs_clock_b_date, lv_color_white(), 0);
	lv_obj_set_clickable(hs_clock_b_date, false);

	// --- Clock Style C (Analog frosted dial + digital readout pill) ---
	memset(&analog_dsc, 0, sizeof(analog_dsc));
	analog_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
	analog_dsc.header.cf = LV_COLOR_FORMAT_ARGB8888;
	analog_dsc.header.w = ANALOG_SZ;
	analog_dsc.header.h = ANALOG_SZ;
	analog_dsc.header.stride = ANALOG_SZ * 4;
	analog_dsc.data_size = sizeof(analog_pixels);
	analog_dsc.data = (const uint8_t *)analog_pixels;

	hs_clock_c_box = lv_obj_create(hs_content);
	lv_obj_remove_style_all(hs_clock_c_box);
	lv_obj_set_size(hs_clock_c_box, cfg->screen_width, LV_SIZE_CONTENT);
	lv_obj_align(hs_clock_c_box, LV_ALIGN_CENTER, 0, -22);
	lv_obj_set_flex_flow(hs_clock_c_box, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(hs_clock_c_box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_row(hs_clock_c_box, 8, 0);
	lv_obj_set_clickable(hs_clock_c_box, false);

	hs_clock_c_img = lv_image_create(hs_clock_c_box);
	lv_image_set_src(hs_clock_c_img, &analog_dsc);
	lv_obj_set_clickable(hs_clock_c_img, false);

	lv_obj_t *c_pill = lv_obj_create(hs_clock_c_box);
	lv_obj_remove_style_all(c_pill);
	lv_obj_set_size(c_pill, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
	style_clock_card(c_pill, 12, 10, 5);

	hs_clock_c_label = lv_label_create(c_pill);
	lv_obj_set_style_text_font(hs_clock_c_label, &font_ui_14, 0);
	lv_obj_set_style_text_color(hs_clock_c_label, lv_color_white(), 0);
	lv_obj_set_clickable(hs_clock_c_label, false);

	// --- Optional Mini Now Playing Pill ---
	hs_np_pill = lv_obj_create(hs_content);
	lv_obj_remove_style_all(hs_np_pill);
	lv_obj_set_size(hs_np_pill, cfg->screen_width - 24, 42);
	lv_obj_align(hs_np_pill, LV_ALIGN_BOTTOM_MID, 0, -20);
	lv_obj_set_style_bg_color(hs_np_pill, lv_color_make(16, 20, 34), 0);
	lv_obj_set_style_bg_opa(hs_np_pill, LV_OPA_60, 0);
	lv_obj_set_style_border_color(hs_np_pill, lv_color_white(), 0);
	lv_obj_set_style_border_opa(hs_np_pill, LV_OPA_30, 0);
	lv_obj_set_style_border_width(hs_np_pill, 1, 0);
	lv_obj_set_style_radius(hs_np_pill, 14, 0);
	lv_obj_set_style_pad_hor(hs_np_pill, 10, 0);
	lv_obj_set_style_pad_gap(hs_np_pill, 8, 0);
	lv_obj_set_flex_flow(hs_np_pill, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(hs_np_pill, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_clickable(hs_np_pill, true);
	lv_obj_set_event_bubble(hs_np_pill, true);
	lv_obj_add_event_cb(hs_np_pill, hs_np_clicked_cb, LV_EVENT_CLICKED, NULL);
	lv_obj_set_hidden(hs_np_pill, true);

	hs_np_icon = lv_image_create(hs_np_pill);
	lv_image_set_src(hs_np_icon, &icon_play);
	lv_obj_set_style_image_recolor(hs_np_icon, lv_color_make(125, 211, 252), 0);
	lv_obj_set_style_image_recolor_opa(hs_np_icon, LV_OPA_COVER, 0);
	lv_obj_set_clickable(hs_np_icon, false);

	lv_obj_t *np_text = lv_obj_create(hs_np_pill);
	lv_obj_remove_style_all(np_text);
	lv_obj_set_flex_grow(np_text, 1);
	lv_obj_set_height(np_text, LV_SIZE_CONTENT);
	lv_obj_set_flex_flow(np_text, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_clickable(np_text, false);

	hs_np_title = lv_label_create(np_text);
	lv_obj_set_width(hs_np_title, lv_pct(100));
	lv_obj_set_height(hs_np_title, lv_font_get_line_height(&font_ui_14));
	lv_obj_set_style_text_font(hs_np_title, &font_ui_14, 0);
	lv_obj_set_style_text_color(hs_np_title, lv_color_white(), 0);
	lv_obj_set_clickable(hs_np_title, false);
	scrolltext_apply(hs_np_title);

	hs_np_artist = lv_label_create(np_text);
	lv_obj_set_width(hs_np_artist, lv_pct(100));
	lv_obj_set_height(hs_np_artist, lv_font_get_line_height(&font_ui_14));
	lv_obj_set_style_text_font(hs_np_artist, &font_ui_14, 0);
	lv_obj_set_style_text_color(hs_np_artist, lv_color_make(200, 210, 230), 0);
	lv_obj_set_clickable(hs_np_artist, false);
	scrolltext_apply(hs_np_artist);

	// --- Embedded Album Art / Visualizer Host ---
	hs_media_host = lv_obj_create(hs_content);
	lv_obj_remove_style_all(hs_media_host);
	lv_obj_set_pos(hs_media_host, 0, 0);
	lv_obj_set_size(hs_media_host, cfg->screen_width, cfg->screen_height);
	lv_obj_set_style_bg_opa(hs_media_host, LV_OPA_TRANSP, 0);
	lv_obj_set_scrollable(hs_media_host, false);
	lv_obj_set_clickable(hs_media_host, false);
	lv_obj_set_hidden(hs_media_host, true);

	hs_cue = lv_obj_create(hs_content);
	lv_obj_remove_style_all(hs_cue);
	lv_obj_set_size(hs_cue, 58, 4);
	lv_obj_align(hs_cue, LV_ALIGN_BOTTOM_MID, 0, -7);
	lv_obj_set_style_bg_color(hs_cue, lv_color_white(), 0);
	lv_obj_set_style_bg_opa(hs_cue, LV_OPA_60, 0);
	lv_obj_set_style_radius(hs_cue, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_clickable(hs_cue, false);

	lv_obj_add_event_cb(homescreen_screen, hs_swipe_cb, LV_EVENT_PRESSED, NULL);
	lv_obj_add_event_cb(homescreen_screen, hs_swipe_cb, LV_EVENT_PRESSING, NULL);
	lv_obj_add_event_cb(homescreen_screen, hs_swipe_cb, LV_EVENT_RELEASED, NULL);
	lv_obj_add_event_cb(homescreen_screen, hs_swipe_cb, LV_EVENT_PRESS_LOST, NULL);
	lv_obj_add_event_cb(homescreen_screen, hs_screen_loaded_cb, LV_EVENT_SCREEN_LOADED, NULL);
	lv_obj_add_event_cb(homescreen_screen, hs_screen_unloaded_cb, LV_EVENT_SCREEN_UNLOADED, NULL);

	// --- Wake-Lock Overlay on lv_layer_top() ---
	hs_lock_overlay = lv_obj_create(lv_layer_top());
	lv_obj_remove_style_all(hs_lock_overlay);
	lv_obj_set_pos(hs_lock_overlay, 0, 0);
	lv_obj_set_size(hs_lock_overlay, cfg->screen_width, cfg->screen_height);
	lv_obj_set_style_bg_color(hs_lock_overlay, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(hs_lock_overlay, LV_OPA_COVER, 0);
	lv_obj_set_scrollable(hs_lock_overlay, false);
	lv_obj_set_clickable(hs_lock_overlay, true);
	lv_obj_set_hidden(hs_lock_overlay, true);
	lv_obj_add_event_cb(hs_lock_overlay, hs_lock_drag_cb, LV_EVENT_PRESSED, NULL);
	lv_obj_add_event_cb(hs_lock_overlay, hs_lock_drag_cb, LV_EVENT_PRESSING, NULL);
	lv_obj_add_event_cb(hs_lock_overlay, hs_lock_drag_cb, LV_EVENT_RELEASED, NULL);
	lv_obj_add_event_cb(hs_lock_overlay, hs_lock_drag_cb, LV_EVENT_PRESS_LOST, NULL);
}

static void build_settings_screen(gui_config_t *cfg) {
	lv_obj_t *container = settingsrow_page(homescreen_settings_screen, cfg, "homescreen_title");

	settingsrow_toggle(container, "homescreen_enable", &set_enable_sw, set_enable_cb);
	set_wake_row = settingsrow_toggle(container, "homescreen_wake_lock", &set_wake_sw, set_wake_cb);

	lv_obj_t *mode_pills = NULL;
	set_mode_card = settingsrow_pills(container, "homescreen_mode", &mode_pills);
	set_mode_pills[HS_MODE_WALLPAPER] = settingsrow_pill(mode_pills, "homescreen_mode_wallpaper", HS_MODE_WALLPAPER, set_mode_pill_cb);
	set_mode_pills[HS_MODE_ALBUM] = settingsrow_pill(mode_pills, "homescreen_mode_album", HS_MODE_ALBUM, set_mode_pill_cb);
	set_mode_pills[HS_MODE_VISUALIZER] = settingsrow_pill(mode_pills, "homescreen_mode_visualizer", HS_MODE_VISUALIZER, set_mode_pill_cb);

	lv_obj_t *album_pills = NULL;
	set_album_card = settingsrow_pills(container, "screensaver_album_art", &album_pills);
	set_album_fill_pill = settingsrow_pill(album_pills, "screensaver_style_fill", SCREENSAVER_STYLE_FILL, set_album_style_cb);
	set_album_framed_pill = settingsrow_pill(album_pills, "screensaver_style_framed", SCREENSAVER_STYLE_FRAMED, set_album_style_cb);

	lv_obj_t *viz_pills = NULL;
	set_viz_card = settingsrow_pills(container, "homescreen_viz_style", &viz_pills);
	for (size_t i = 0; i < sizeof(hs_viz_styles) / sizeof(hs_viz_styles[0]); i++) {
		set_viz_style_pills[i] = settingsrow_pill(viz_pills, hs_viz_styles[i], (int)i, set_viz_style_cb);
	}
	lv_obj_t *layer_pills = NULL;
	set_viz_layers_group = settingsrow_pills_group(set_viz_card, "screensaver_viz_layers", &layer_pills);
	for (size_t i = 0; i < sizeof(hs_viz_layers) / sizeof(hs_viz_layers[0]); i++) {
		set_viz_layer_pills[i] = settingsrow_pill(layer_pills, hs_viz_layers[i].label, (int)hs_viz_layers[i].layer, set_viz_layer_cb);
	}
	set_viz_full_row = settingsrow_toggle(container, "screensaver_viz_fullscreen", &set_viz_full_sw, set_viz_full_cb);

	set_clock_widget_row = settingsrow_toggle(container, "homescreen_clock_widget", &set_clock_widget_sw, set_clock_widget_cb);

	lv_obj_t *pills_row = NULL;
	set_clock_style_card = settingsrow_pills(container, "homescreen_clock_style", &pills_row);
	set_clock_pills[HS_CLOCK_A] = settingsrow_pill(pills_row, "homescreen_clock_a", HS_CLOCK_A, set_clock_pill_cb);
	set_clock_pills[HS_CLOCK_B] = settingsrow_pill(pills_row, "homescreen_clock_b", HS_CLOCK_B, set_clock_pill_cb);
	set_clock_pills[HS_CLOCK_C] = settingsrow_pill(pills_row, "homescreen_clock_c", HS_CLOCK_C, set_clock_pill_cb);

	set_np_row = settingsrow_toggle(container, "homescreen_mini_player", &set_np_sw, set_np_cb);
}

void homescreen_init(gui_config_t *cfg) {
	panel_w = (int)cfg->screen_width;
	panel_h = (int)cfg->screen_height;

	hs_load_config();
	build_home_screen(cfg);
	screensaver_attach_host(hs_media_host, hs_lock_is_visible);
	build_settings_screen(cfg);

	switcher_register_home_screen(homescreen_screen, glassbg_crop_screen, homescreen_enabled);

	hs_apply_wallpaper_to_ui();
	hs_apply_clock_visibility();
	hs_update_clock(true);
	hs_update_now_playing();
	hs_refresh_settings_summary();

	lv_timer_t *hs_timer = lv_timer_create(hs_timer_cb, 1000, NULL);
	power_pause_in_standby(hs_timer);
	theme_register_refresh(hs_refresh_theme);
}
