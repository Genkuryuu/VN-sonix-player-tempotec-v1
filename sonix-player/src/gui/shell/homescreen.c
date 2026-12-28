#include "homescreen.h"

#include <dirent.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>

#include "src/gui/board_profile.h"
#include "src/gui/fonts/fonts.h"
#include "src/gui/nowplaying/player.h"
#include "src/gui/shell/glassbg.h"
#include "src/gui/shell/glasswallpaper.h"
#include "src/gui/shell/icons.h"
#include "src/gui/shell/main_menu.h"
#include "src/gui/shell/settingsrow.h"
#include "src/gui/shell/switcher.h"
#include "src/gui/shell/theme.h"
#include "src/gui/shell/toast.h"
#include "src/system/core/config.h"
#include "src/system/core/lang.h"
#include "src/system/core/utils.h"
#include "src/system/device/clock.h"
#include "src/system/image/jpeg_planes.h"
#include "src/system/image/jpeg_scaled.h"
#include "src/system/image/png_scaled.h"
#include "src/system/playback/device_state.h"

lv_obj_t *homescreen_screen;
lv_obj_t *homescreen_settings_screen;
lv_obj_t *homescreen_wp_screen;
lv_obj_t *homescreen_crop_screen;

#define HS_PATH_MAX 512
#define HS_MAX_SOURCE_BYTES (12u * 1024u * 1024u)
#define HS_PLANES_BUDGET_BYTES (12u * 1024u * 1024u)
#define HS_WP_PAGE_ROWS 24
#define HS_WP_MAX_ENTRIES 1024
#define HS_SWIPE_MIN_PX 38
#define HS_TOP_EDGE_GUARD_PX 26

enum {
	HS_CLOCK_A = 0, // Modern horizontal
	HS_CLOCK_B = 1, // 2-line colorful
	HS_CLOCK_C = 2, // Analog dial + digital
	HS_CLOCK_COUNT = 3,
};

enum {
	HS_FIT_COVER = 0,	// Fill 240x320 (crop excess)
	HS_FIT_CONTAIN = 1, // Fit entire image inside 240x320
};

// ---------------------------------------------------------------------------
// State & config
// ---------------------------------------------------------------------------

static int panel_w = 240;
static int panel_h = 320;
static char sd_root[512];

static bool hs_enabled = true;
static int hs_clock_style = HS_CLOCK_A;
static bool hs_mini_player_on = true;
static char hs_wp_rel[HS_PATH_MAX]; // relative to sd_root, or "" for built-in default
static int hs_fit_mode = HS_FIT_COVER;
static int hs_zoom = 100; // 100..300
static int hs_pan_x = 0;  // -100..100
static int hs_pan_y = 0;  // -100..100

// Rendered final wallpaper (panel_w x panel_h RGB565)
static uint8_t *wp_px;
static lv_image_dsc_t wp_dsc;
static bool wp_ready;

// Home screen widgets
static lv_obj_t *hs_bg_img;
static lv_obj_t *hs_clock_a_box;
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

static int last_clock_key = -1;

// Analog clock ARGB8888 surface (124x124)
#define ANALOG_SZ 124
static lv_color32_t analog_pixels[ANALOG_SZ * ANALOG_SZ];
static lv_image_dsc_t analog_dsc;

// Swipe & directional slide-in animation state on homescreen_screen
#define HS_DRAG_ENGAGE_PX 10
#define HS_SLIDE_ANIM_MS 180

enum {
	HS_DRAG_NONE = 0,
	HS_DRAG_UP = 1,
	HS_DRAG_LEFT = 2,
};

static bool hs_tracking;
static bool hs_swipe_consumed;
static int hs_drag_mode;
static bool hs_slide_anim_running;
static lv_point_t hs_swipe_start;
static lv_obj_t *hs_slide_panel;
static lv_draw_buf_t *hs_menu_snap;

// Settings page widgets
static lv_obj_t *set_enable_sw;
static lv_obj_t *set_clock_pills[HS_CLOCK_COUNT];
static lv_obj_t *set_wp_value;
static lv_obj_t *set_crop_value;
static lv_obj_t *set_np_sw;

// Wallpaper file browser state
typedef struct {
	char name[256];
	bool directory;
} wp_entry_t;

static wp_entry_t *wp_entries;
static int wp_entry_count;
static int wp_entry_cap;
static int wp_entry_built;
static char wp_cur_dir[HS_PATH_MAX];
static lv_obj_t *wp_list;
static lv_obj_t *wp_path_label;
static lv_obj_t *wp_empty_label;
static lv_obj_t *wp_more_row;
static lv_obj_t *wp_default_mark;

// Crop & Resize editor state
static uint8_t *crop_src_rgb; // temporary RGB888 source while crop screen is open
static int crop_src_w;
static int crop_src_h;
static char crop_pending_rel[HS_PATH_MAX];
static uint8_t *crop_preview_px;
static lv_image_dsc_t crop_preview_dsc;
static int edit_fit = HS_FIT_COVER;
static int edit_zoom = 100;
static int edit_pan_x = 0;
static int edit_pan_y = 0;
static bool crop_dragging;
static lv_point_t crop_drag_start;
static int crop_pan_start_x;
static int crop_pan_start_y;
static uint32_t crop_last_render_ms;
static lv_obj_t *crop_img;
static lv_obj_t *crop_hud_label;
static lv_obj_t *crop_zoom_slider;
static lv_obj_t *crop_cover_btn;
static lv_obj_t *crop_contain_btn;
static lv_obj_t *crop_cancel_btn;
static lv_obj_t *crop_save_btn;
static lv_obj_t *crop_reset_btn;

// Background decode lock
static pthread_mutex_t decode_lock = PTHREAD_MUTEX_INITIALIZER;
static bool decode_busy;

// Forward declarations
static void hs_refresh_settings_summary(void);
static void hs_update_clock(bool force);
static void hs_update_now_playing(void);
static void hs_apply_wallpaper_to_ui(void);
static void crop_open_with_current(void);

// ---------------------------------------------------------------------------
// Helpers & clamping
// ---------------------------------------------------------------------------

static int clamp_int(int v, int lo, int hi) {
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static void hs_load_config(void) {
	hs_enabled = config_get_bool("homescreen", "enabled", true);
	hs_clock_style = clamp_int((int)config_get_int("homescreen", "clock_style", HS_CLOCK_A), 0, HS_CLOCK_COUNT - 1);
	hs_mini_player_on = config_get_bool("homescreen", "mini_player", true);
	snprintf(hs_wp_rel, sizeof(hs_wp_rel), "%s", config_get("homescreen", "wallpaper", ""));
	hs_fit_mode = clamp_int((int)config_get_int("homescreen", "fit_mode", HS_FIT_COVER), 0, 1);
	hs_zoom = clamp_int((int)config_get_int("homescreen", "zoom", 100), 100, 300);
	hs_pan_x = clamp_int((int)config_get_int("homescreen", "pan_x", 0), -100, 100);
	hs_pan_y = clamp_int((int)config_get_int("homescreen", "pan_y", 0), -100, 100);
}

static void hs_save_config(void) {
	config_set_bool("homescreen", "enabled", hs_enabled);
	config_set_int("homescreen", "clock_style", hs_clock_style);
	config_set_bool("homescreen", "mini_player", hs_mini_player_on);
	config_set("homescreen", "wallpaper", hs_wp_rel);
	config_set_int("homescreen", "fit_mode", hs_fit_mode);
	config_set_int("homescreen", "zoom", hs_zoom);
	config_set_int("homescreen", "pan_x", hs_pan_x);
	config_set_int("homescreen", "pan_y", hs_pan_y);
	config_save();
}

bool homescreen_enabled(void) {
	return hs_enabled;
}

static bool is_image_filename(const char *name) {
	if (!name || name[0] == '.') {
		return false;
	}
	const char *dot = strrchr(name, '.');
	if (!dot) {
		return false;
	}
	return strcasecmp(dot, ".jpg") == 0 || strcasecmp(dot, ".jpeg") == 0 || strcasecmp(dot, ".png") == 0;
}

// ---------------------------------------------------------------------------
// Image decode + Crop & Resize resampler (RGB888 -> RGB565)
// ---------------------------------------------------------------------------

static uint8_t *read_file_bytes(const char *path, size_t *out_size) {
	FILE *f = fopen(path, "rb");
	if (!f) {
		return NULL;
	}
	if (fseek(f, 0, SEEK_END) != 0) {
		fclose(f);
		return NULL;
	}
	long sz = ftell(f);
	if (sz <= 0 || (unsigned long)sz > HS_MAX_SOURCE_BYTES || fseek(f, 0, SEEK_SET) != 0) {
		fclose(f);
		return NULL;
	}
	uint8_t *buf = malloc((size_t)sz);
	if (!buf) {
		fclose(f);
		return NULL;
	}
	if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
		free(buf);
		fclose(f);
		return NULL;
	}
	fclose(f);
	*out_size = (size_t)sz;
	return buf;
}

// Decodes a JPEG/PNG file into an RGB888 buffer sized comfortably for up to 3x
// crop zoom on a 240x320 panel without exceeding RAM budgets.
static uint8_t *decode_image_rgb(const char *full_path, int *out_w, int *out_h) {
	size_t size = 0;
	uint8_t *data = read_file_bytes(full_path, &size);
	if (!data) {
		return NULL;
	}
	int target_short = (panel_w < panel_h ? panel_w : panel_h) * 2;
	int target_long = (panel_w > panel_h ? panel_w : panel_h) * 2;
	uint8_t *rgb = NULL;
	if (size >= 2 && data[0] == 0xFF && data[1] == 0xD8) {
		rgb = jpeg_scaled_decode(data, size, target_short, out_w, out_h, NULL, NULL);
		if (!rgb) {
			rgb = jpeg_planes_decode(data, size, target_long, HS_PLANES_BUDGET_BYTES, out_w, out_h, NULL);
		}
	} else if (size >= 8 && data[0] == 0x89 && data[1] == 'P') {
		rgb = png_scaled_decode(data, size, target_short, out_w, out_h);
	}
	free(data);
	return rgb;
}

// Converts the built-in RGB565 glass_wallpaper_dsc into RGB888 so the user can
// crop/zoom the default wallpaper identically to any SD card photo.
static uint8_t *default_wallpaper_to_rgb(int *out_w, int *out_h) {
	int sw = (int)glass_wallpaper_dsc.header.w;
	int sh = (int)glass_wallpaper_dsc.header.h;
	if (sw <= 0 || sh <= 0 || !glass_wallpaper_dsc.data) {
		return NULL;
	}
	uint8_t *rgb = malloc((size_t)sw * (size_t)sh * 3);
	if (!rgb) {
		return NULL;
	}
	const uint16_t *src = (const uint16_t *)glass_wallpaper_dsc.data;
	for (int i = 0; i < sw * sh; i++) {
		uint16_t p = src[i];
		uint8_t r = (uint8_t)(((p >> 11) & 0x1F) * 255 / 31);
		uint8_t g = (uint8_t)(((p >> 5) & 0x3F) * 255 / 63);
		uint8_t b = (uint8_t)((p & 0x1F) * 255 / 31);
		rgb[i * 3 + 0] = r;
		rgb[i * 3 + 1] = g;
		rgb[i * 3 + 2] = b;
	}
	*out_w = sw;
	*out_h = sh;
	return rgb;
}

// Renders `src` (RGB888, sw x sh) into `dst` (RGB565, dw x dh) using the exact
// fit_mode (0=cover, 1=contain), zoom (100..300), and pan (-100..100).
// `bilinear == false` is fast nearest-neighbor for live 60fps touch dragging;
// `bilinear == true` produces smooth anti-aliased output for the saved wallpaper.
static void render_rgb_to_rgb565(const uint8_t *src, int sw, int sh, uint8_t *dst, int dw, int dh,
								 int fit_mode, int zoom, int pan_x, int pan_y, bool bilinear) {
	if (!src || !dst || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) {
		return;
	}
	float scale_w = (float)dw / (float)sw;
	float scale_h = (float)dh / (float)sh;
	float base_scale = (fit_mode == HS_FIT_COVER) ? (scale_w > scale_h ? scale_w : scale_h)
												  : (scale_w < scale_h ? scale_w : scale_h);
	float scale = base_scale * ((float)clamp_int(zoom, 100, 300) / 100.0f);
	if (scale < 0.001f) {
		scale = 0.001f;
	}

	float draw_w = (float)sw * scale;
	float draw_h = (float)sh * scale;
	float max_shift_x = (draw_w > (float)dw) ? (draw_w - (float)dw) * 0.5f : 0.0f;
	float max_shift_y = (draw_h > (float)dh) ? (draw_h - (float)dh) * 0.5f : 0.0f;
	float off_x = ((float)dw - draw_w) * 0.5f + ((float)clamp_int(pan_x, -100, 100) / 100.0f) * max_shift_x;
	float off_y = ((float)dh - draw_h) * 0.5f + ((float)clamp_int(pan_y, -100, 100) / 100.0f) * max_shift_y;
	float inv_scale = 1.0f / scale;

	// Fixed-point step (16.16) for fast per-pixel stepping
	int32_t step = (int32_t)(inv_scale * 65536.0f + 0.5f);
	int32_t sx_start = (int32_t)((-off_x) * inv_scale * 65536.0f);
	int32_t sy_fp = (int32_t)((-off_y) * inv_scale * 65536.0f);
	const uint16_t letterbox = 0x0842; // deep dark #080a12 for Contain mode
	uint16_t *out = (uint16_t *)dst;

	for (int dy = 0; dy < dh; dy++, sy_fp += step) {
		int iy = sy_fp >> 16;
		uint16_t *row_out = out + (size_t)dy * (size_t)dw;
		if (iy < 0 || iy >= sh) {
			for (int dx = 0; dx < dw; dx++) {
				row_out[dx] = letterbox;
			}
			continue;
		}
		int32_t sx_fp = sx_start;
		if (!bilinear) {
			const uint8_t *row_src = src + (size_t)iy * (size_t)sw * 3;
			for (int dx = 0; dx < dw; dx++, sx_fp += step) {
				int ix = sx_fp >> 16;
				if (ix < 0 || ix >= sw) {
					row_out[dx] = letterbox;
				} else {
					const uint8_t *p = row_src + (size_t)ix * 3;
					row_out[dx] = (uint16_t)(((p[0] >> 3) << 11) | ((p[1] >> 2) << 5) | (p[2] >> 3));
				}
			}
		} else {
			int iy1 = (iy + 1 < sh) ? iy + 1 : iy;
			uint32_t fy = (uint32_t)((sy_fp >> 8) & 0xFF);
			uint32_t ify = 256u - fy;
			const uint8_t *r0 = src + (size_t)iy * (size_t)sw * 3;
			const uint8_t *r1 = src + (size_t)iy1 * (size_t)sw * 3;
			for (int dx = 0; dx < dw; dx++, sx_fp += step) {
				int ix = sx_fp >> 16;
				if (ix < 0 || ix >= sw) {
					row_out[dx] = letterbox;
					continue;
				}
				int ix1 = (ix + 1 < sw) ? ix + 1 : ix;
				uint32_t fx = (uint32_t)((sx_fp >> 8) & 0xFF);
				uint32_t ifx = 256u - fx;
				const uint8_t *p00 = r0 + (size_t)ix * 3;
				const uint8_t *p10 = r0 + (size_t)ix1 * 3;
				const uint8_t *p01 = r1 + (size_t)ix * 3;
				const uint8_t *p11 = r1 + (size_t)ix1 * 3;
				uint32_t w00 = ifx * ify;
				uint32_t w10 = fx * ify;
				uint32_t w01 = ifx * fy;
				uint32_t w11 = fx * fy;
				uint32_t r = (p00[0] * w00 + p10[0] * w10 + p01[0] * w01 + p11[0] * w11) >> 16;
				uint32_t g = (p00[1] * w00 + p10[1] * w10 + p01[1] * w01 + p11[1] * w11) >> 16;
				uint32_t b = (p00[2] * w00 + p10[2] * w10 + p01[2] * w01 + p11[2] * w11) >> 16;
				row_out[dx] = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
			}
		}
	}
}

static void install_wp_buffer(uint8_t *px, int w, int h) {
	free(wp_px);
	wp_px = px;
	memset(&wp_dsc, 0, sizeof(wp_dsc));
	if (px) {
		wp_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
		wp_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
		wp_dsc.header.w = (uint32_t)w;
		wp_dsc.header.h = (uint32_t)h;
		wp_dsc.header.stride = (uint32_t)(w * 2);
		wp_dsc.data_size = (size_t)w * (size_t)h * 2;
		wp_dsc.data = px;
		wp_ready = true;
	} else {
		wp_ready = false;
	}
	hs_apply_wallpaper_to_ui();
	theme_repaint();
}

static const lv_image_dsc_t *hs_glass_override_cb(void) {
	return (hs_enabled && wp_ready) ? &wp_dsc : NULL;
}

static void hs_apply_wallpaper_to_ui(void) {
	if (!hs_bg_img) {
		return;
	}
	lv_image_set_src(hs_bg_img, wp_ready ? &wp_dsc : &glass_wallpaper_dsc);
	lv_obj_invalidate(hs_bg_img);
}

// Startup / card-mount background load for saved wallpaper + crop
typedef struct {
	char rel[HS_PATH_MAX];
	int fit, zoom, pan_x, pan_y;
	int w, h;
	uint8_t *px;
} wp_load_job_t;

static void wp_load_done_cb(void *arg) {
	wp_load_job_t *j = (wp_load_job_t *)arg;
	if (j->px && strcmp(j->rel, hs_wp_rel) == 0) {
		install_wp_buffer(j->px, j->w, j->h);
	} else {
		free(j->px);
	}
	free(j);
}

static void *wp_load_thread(void *arg) {
	wp_load_job_t *j = (wp_load_job_t *)arg;
	thread_be_background("homescreen wallpaper");
	int sw = 0, sh = 0;
	uint8_t *rgb = NULL;
	if (j->rel[0] && sd_root[0]) {
		char full[1024];
		snprintf(full, sizeof(full), "%s/%s", sd_root, j->rel);
		rgb = decode_image_rgb(full, &sw, &sh);
	}
	if (!rgb && (!j->rel[0] || j->fit != HS_FIT_COVER || j->zoom != 100 || j->pan_x != 0 || j->pan_y != 0)) {
		if (!j->rel[0]) {
			rgb = default_wallpaper_to_rgb(&sw, &sh);
		}
	}
	if (rgb && sw > 0 && sh > 0) {
		uint8_t *px = malloc((size_t)j->w * (size_t)j->h * 2);
		if (px) {
			render_rgb_to_rgb565(rgb, sw, sh, px, j->w, j->h, j->fit, j->zoom, j->pan_x, j->pan_y, true);
			j->px = px;
		}
		free(rgb);
	}
	if (!gui_post(wp_load_done_cb, j)) {
		free(j->px);
		free(j);
	}
	return NULL;
}

static void hs_reload_wallpaper_async(void) {
	// If default wallpaper with unmodified crop, use glass_wallpaper_dsc directly (0 extra RAM!)
	if (!hs_wp_rel[0] && hs_fit_mode == HS_FIT_COVER && hs_zoom == 100 && hs_pan_x == 0 && hs_pan_y == 0) {
		install_wp_buffer(NULL, 0, 0);
		return;
	}
	wp_load_job_t *j = calloc(1, sizeof(*j));
	if (!j) {
		return;
	}
	snprintf(j->rel, sizeof(j->rel), "%s", hs_wp_rel);
	j->fit = hs_fit_mode;
	j->zoom = hs_zoom;
	j->pan_x = hs_pan_x;
	j->pan_y = hs_pan_y;
	j->w = panel_w;
	j->h = panel_h;
	pthread_t t;
	if (pthread_create(&t, NULL, wp_load_thread, j) == 0) {
		pthread_detach(t);
	} else {
		free(j);
	}
}

static void root_reload_cb(void *unused) {
	(void)unused;
	hs_reload_wallpaper_async();
}

void homescreen_set_root(const char *root) {
	snprintf(sd_root, sizeof(sd_root), "%s", root ? root : "");
	if (hs_bg_img) {
		gui_post(root_reload_cb, NULL);
	}
}

// ---------------------------------------------------------------------------
// Analog clock (Kiểu C) software renderer into ARGB8888 (no LV_USE_LINE needed)
// ---------------------------------------------------------------------------

// sin(i * 6 deg) * 1024 for i = 0..59 (0 = 12 o'clock)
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
					px.red = 16; px.green = 20; px.blue = 34; px.alpha = 122;
				} else {
					px.red = 255; px.green = 255; px.blue = 255; px.alpha = 78;
				}
			}
			analog_pixels[y * ANALOG_SZ + x] = px;
		}
	}

	// 12 hour tick marks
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

	// Hour hand (60 steps around dial: 5 per hour + minute/12)
	int h_idx = ((hour % 12) * 5 + minute / 12) % 60;
	float hsx = (float)SIN60[h_idx] / 1024.0f;
	float hsy = -(float)SIN60[(h_idx + 15) % 60] / 1024.0f;
	draw_capsule(c, c, c + hsx * 30.0f, c + hsy * 30.0f, 2.0f, 255, 255, 255, 255);

	// Minute hand (sky blue)
	int m_idx = minute % 60;
	float msx = (float)SIN60[m_idx] / 1024.0f;
	float msy = -(float)SIN60[(m_idx + 15) % 60] / 1024.0f;
	draw_capsule(c, c, c + msx * 42.0f, c + msy * 42.0f, 1.4f, 125, 211, 252, 255);

	// Second hand (pink)
	int s_idx = second % 60;
	float ssx = (float)SIN60[s_idx] / 1024.0f;
	float ssy = -(float)SIN60[(s_idx + 15) % 60] / 1024.0f;
	draw_capsule(c - ssx * 8.0f, c - ssy * 8.0f, c + ssx * 46.0f, c + ssy * 46.0f, 0.8f, 244, 114, 182, 255);

	// Center pivot dot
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
	snprintf(out, out_sz, "%s, %d/%02d", tr(DAY_KEYS[wday]), tm_now->tm_mday, tm_now->tm_mon + 1);
}

static void hs_apply_clock_visibility(void) {
	if (!hs_clock_a_box) return;
	lv_obj_set_hidden(hs_clock_a_box, hs_clock_style != HS_CLOCK_A);
	lv_obj_set_hidden(hs_clock_b_box, hs_clock_style != HS_CLOCK_B);
	lv_obj_set_hidden(hs_clock_c_box, hs_clock_style != HS_CLOCK_C);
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

	if (hs_clock_a_time) lv_label_set_text(hs_clock_a_time, hm);
	if (hs_clock_a_date) lv_label_set_text(hs_clock_a_date, date_buf);
	if (hs_clock_b_hour) lv_label_set_text(hs_clock_b_hour, hh);
	if (hs_clock_b_min) lv_label_set_text(hs_clock_b_min, mm);
	if (hs_clock_b_date) lv_label_set_text(hs_clock_b_date, date_buf);
	if (hs_clock_c_label) {
		char combo[72];
		snprintf(combo, sizeof(combo), "%s  \xC2\xB7  %s", hm, date_buf);
		lv_label_set_text(hs_clock_c_label, combo);
	}
	if (hs_clock_style == HS_CLOCK_C) {
		render_analog_dial(local.tm_hour, local.tm_min, local.tm_sec);
	}
}

static void hs_update_now_playing(void) {
	if (!hs_np_pill) return;
	if (!hs_mini_player_on) {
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
	lv_label_set_text(hs_np_title, title);
	lv_label_set_text(hs_np_artist, artist);
	lv_obj_set_hidden(hs_np_artist, artist[0] == '\0');
	lv_image_set_src(hs_np_icon, st.status == AUDIO_STATUS_PLAYING ? &icon_pause : &icon_play);
	lv_obj_set_hidden(hs_np_pill, false);
}

static void hs_timer_cb(lv_timer_t *t) {
	(void)t;
	if (lv_screen_active() != homescreen_screen) {
		return;
	}
	hs_update_clock(false);
	hs_update_now_playing();
}

static void hs_screen_loaded_cb(lv_event_t *e) {
	(void)e;
	hs_apply_clock_visibility();
	hs_update_clock(true);
	hs_update_now_playing();
}

// ---------------------------------------------------------------------------
// Button-free directional drag & slide animation on homescreen_screen
//   - Swipe Up   -> Main Menu slides up from bottom (follows finger)
//   - Swipe Left -> Main Menu slides in leftward (follows finger)
// Preserves Liquid Glass transparency during the slide with zero black flash.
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
	if (!main_menu_screen) {
		return false;
	}

	bool glass = theme_is_liquid_glass();
	lv_obj_update_layout(main_menu_screen);
	hs_menu_snap = lv_snapshot_take(main_menu_screen, glass ? LV_COLOR_FORMAT_ARGB8888 : LV_COLOR_FORMAT_RGB565);
	if (!hs_menu_snap) {
		return false;
	}

	hs_slide_panel = lv_obj_create(lv_layer_top());
	lv_obj_remove_style_all(hs_slide_panel);
	lv_obj_set_size(hs_slide_panel, panel_w, panel_h);
	lv_obj_set_scrollable(hs_slide_panel, false);
	lv_obj_set_clickable(hs_slide_panel, false);
	lv_obj_set_style_bg_color(hs_slide_panel, theme()->screen_bg, 0);
	lv_obj_set_style_bg_opa(hs_slide_panel, LV_OPA_COVER, 0);
	// Keep below topbar so status bar stays crisp on top during the slide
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
	switch_screen(main_menu_screen);
	hs_slide_cleanup();
	hs_slide_anim_running = false;
}

static void hs_slide_cancel_done(lv_anim_t *a) {
	(void)a;
	hs_slide_cleanup();
	hs_slide_anim_running = false;
}

static void hs_slide_finish(int mode, int from, int to, bool commit) {
	if (!hs_slide_panel) {
		hs_slide_anim_running = false;
		if (commit) {
			switch_screen(main_menu_screen);
		}
		return;
	}
	hs_slide_anim_running = true;
	lv_anim_t a;
	lv_anim_init(&a);
	lv_anim_set_var(&a, hs_slide_panel);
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
		// Reserve top edge for Control Centre pull-down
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
		if (hs_slide_panel) {
			if (hs_drag_mode == HS_DRAG_UP) {
				lv_obj_set_pos(hs_slide_panel, 0, clamp_int(panel_h + dy, 0, panel_h));
			} else if (hs_drag_mode == HS_DRAG_LEFT) {
				lv_obj_set_pos(hs_slide_panel, clamp_int(panel_w + dx, 0, panel_w), 0);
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
						if (fm == HS_DRAG_UP) {
							lv_obj_set_pos(hs_slide_panel, 0, panel_h);
							hs_slide_finish(HS_DRAG_UP, panel_h, 0, true);
						} else {
							lv_obj_set_pos(hs_slide_panel, panel_w, 0);
							hs_slide_finish(HS_DRAG_LEFT, panel_w, 0, true);
						}
					} else {
						switch_screen(main_menu_screen);
					}
				}
			}
			return;
		}

		if (mode == HS_DRAG_UP) {
			int cur = clamp_int(panel_h + dy, 0, panel_h);
			bool commit = (code == LV_EVENT_RELEASED) && (-dy > panel_h / 5);
			hs_slide_finish(HS_DRAG_UP, cur, commit ? 0 : panel_h, commit);
		} else {
			int cur = clamp_int(panel_w + dx, 0, panel_w);
			bool commit = (code == LV_EVENT_RELEASED) && (-dx > panel_w / 5);
			hs_slide_finish(HS_DRAG_LEFT, cur, commit ? 0 : panel_w, commit);
		}
	}
}

static void hs_np_clicked_cb(lv_event_t *e) {
	(void)e;
	if (hs_swipe_consumed) {
		hs_swipe_consumed = false;
		return;
	}
	switch_screen(player_screen);
}

// ---------------------------------------------------------------------------
// Interactive Crop & Resize screen (homescreen_crop_screen)
// ---------------------------------------------------------------------------

static void crop_free_buffers(void) {
	free(crop_src_rgb);
	crop_src_rgb = NULL;
	crop_src_w = 0;
	crop_src_h = 0;
	free(crop_preview_px);
	crop_preview_px = NULL;
}

static void crop_repaint_preview(bool high_quality) {
	if (!crop_src_rgb || !crop_preview_px || !crop_img) {
		return;
	}
	render_rgb_to_rgb565(crop_src_rgb, crop_src_w, crop_src_h, crop_preview_px, panel_w, panel_h,
						 edit_fit, edit_zoom, edit_pan_x, edit_pan_y, high_quality);
	lv_obj_invalidate(crop_img);

	if (crop_hud_label) {
		char hud[64];
		snprintf(hud, sizeof(hud), "%s \xC2\xB7 %d%%",
				 tr(edit_fit == HS_FIT_COVER ? "homescreen_fit_cover" : "homescreen_fit_contain"), edit_zoom);
		lv_label_set_text(crop_hud_label, hud);
	}
	if (crop_zoom_slider) {
		lv_slider_set_value(crop_zoom_slider, edit_zoom, LV_ANIM_OFF);
	}
	if (crop_cover_btn) {
		lv_obj_set_style_bg_color(crop_cover_btn, edit_fit == HS_FIT_COVER ? theme()->accent : lv_color_make(40, 44, 60), 0);
		lv_label_set_text(lv_obj_get_child(crop_cover_btn, 0), tr("homescreen_fit_cover"));
	}
	if (crop_contain_btn) {
		lv_obj_set_style_bg_color(crop_contain_btn, edit_fit == HS_FIT_CONTAIN ? theme()->accent : lv_color_make(40, 44, 60), 0);
		lv_label_set_text(lv_obj_get_child(crop_contain_btn, 0), tr("homescreen_fit_contain"));
	}
	if (crop_cancel_btn) {
		lv_label_set_text(lv_obj_get_child(crop_cancel_btn, 0), tr("cancel"));
	}
	if (crop_save_btn) {
		lv_obj_set_style_bg_color(crop_save_btn, theme()->accent, 0);
		lv_label_set_text(lv_obj_get_child(crop_save_btn, 0), tr("homescreen_save"));
	}
	if (crop_reset_btn) {
		lv_label_set_text(lv_obj_get_child(crop_reset_btn, 0), tr("reset"));
	}
}

static void crop_drag_cb(lv_event_t *e) {
	lv_event_code_t code = lv_event_get_code(e);
	lv_indev_t *indev = lv_indev_active();
	if (!indev) return;

	if (code == LV_EVENT_PRESSED) {
		lv_indev_get_point(indev, &crop_drag_start);
		crop_pan_start_x = edit_pan_x;
		crop_pan_start_y = edit_pan_y;
		crop_dragging = true;
		crop_last_render_ms = 0;
		return;
	}
	if (!crop_dragging) return;

	lv_point_t pt;
	lv_indev_get_point(indev, &pt);
	if (code == LV_EVENT_PRESSING) {
		uint32_t now = lv_tick_get();
		if (now - crop_last_render_ms < 45) return;
		crop_last_render_ms = now;
		int dx = pt.x - crop_drag_start.x;
		int dy = pt.y - crop_drag_start.y;
		edit_pan_x = clamp_int(crop_pan_start_x + (dx * 150) / panel_w, -100, 100);
		edit_pan_y = clamp_int(crop_pan_start_y + (dy * 150) / panel_h, -100, 100);
		crop_repaint_preview(false);
		return;
	}
	if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
		crop_dragging = false;
		crop_repaint_preview(true);
	}
}

static void crop_zoom_slider_cb(lv_event_t *e) {
	(void)e;
	edit_zoom = clamp_int((int)lv_slider_get_value(crop_zoom_slider), 100, 300);
	crop_repaint_preview(false);
}

static void crop_zoom_released_cb(lv_event_t *e) {
	(void)e;
	crop_repaint_preview(true);
}

static void crop_zoom_step_cb(lv_event_t *e) {
	int delta = (int)(intptr_t)lv_event_get_user_data(e);
	edit_zoom = clamp_int(edit_zoom + delta, 100, 300);
	crop_repaint_preview(true);
}

static void crop_fit_cb(lv_event_t *e) {
	edit_fit = (int)(intptr_t)lv_event_get_user_data(e);
	crop_repaint_preview(true);
}

static void crop_reset_cb(lv_event_t *e) {
	(void)e;
	edit_fit = HS_FIT_COVER;
	edit_zoom = 100;
	edit_pan_x = 0;
	edit_pan_y = 0;
	crop_repaint_preview(true);
}

static void crop_cancel_cb(lv_event_t *e) {
	(void)e;
	crop_free_buffers();
	switch_screen_return_to(homescreen_settings_screen);
}

static void crop_save_cb(lv_event_t *e) {
	(void)e;
	if (!crop_src_rgb) {
		switch_screen_return_to(homescreen_settings_screen);
		return;
	}
	snprintf(hs_wp_rel, sizeof(hs_wp_rel), "%s", crop_pending_rel);
	hs_fit_mode = edit_fit;
	hs_zoom = edit_zoom;
	hs_pan_x = edit_pan_x;
	hs_pan_y = edit_pan_y;

	if (!hs_wp_rel[0] && hs_fit_mode == HS_FIT_COVER && hs_zoom == 100 && hs_pan_x == 0 && hs_pan_y == 0) {
		install_wp_buffer(NULL, 0, 0);
	} else {
		uint8_t *final_px = malloc((size_t)panel_w * (size_t)panel_h * 2);
		if (final_px) {
			render_rgb_to_rgb565(crop_src_rgb, crop_src_w, crop_src_h, final_px, panel_w, panel_h,
								 hs_fit_mode, hs_zoom, hs_pan_x, hs_pan_y, true);
			install_wp_buffer(final_px, panel_w, panel_h);
		}
	}
	hs_save_config();
	crop_free_buffers();
	hs_refresh_settings_summary();
	toast_success("homescreen_saved");
	switch_screen_return_to(homescreen_settings_screen);
}

// Background decode job to enter the Crop & Resize editor
typedef struct {
	char rel[HS_PATH_MAX];
	bool reset_crop;
	uint8_t *rgb;
	int sw;
	int sh;
} crop_open_job_t;

static void crop_open_done_cb(void *arg) {
	crop_open_job_t *j = (crop_open_job_t *)arg;
	toast_busy_end();
	pthread_mutex_lock(&decode_lock);
	decode_busy = false;
	pthread_mutex_unlock(&decode_lock);

	if (!j->rgb || j->sw <= 0 || j->sh <= 0) {
		free(j->rgb);
		free(j);
		toast_error("glassbg_failed");
		return;
	}

	crop_free_buffers();
	crop_src_rgb = j->rgb;
	crop_src_w = j->sw;
	crop_src_h = j->sh;
	snprintf(crop_pending_rel, sizeof(crop_pending_rel), "%s", j->rel);

	if (j->reset_crop) {
		edit_fit = HS_FIT_COVER;
		edit_zoom = 100;
		edit_pan_x = 0;
		edit_pan_y = 0;
	} else {
		edit_fit = hs_fit_mode;
		edit_zoom = hs_zoom;
		edit_pan_x = hs_pan_x;
		edit_pan_y = hs_pan_y;
	}

	crop_preview_px = malloc((size_t)panel_w * (size_t)panel_h * 2);
	if (!crop_preview_px) {
		crop_free_buffers();
		free(j);
		toast_error("out_of_memory");
		return;
	}
	memset(&crop_preview_dsc, 0, sizeof(crop_preview_dsc));
	crop_preview_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
	crop_preview_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
	crop_preview_dsc.header.w = (uint32_t)panel_w;
	crop_preview_dsc.header.h = (uint32_t)panel_h;
	crop_preview_dsc.header.stride = (uint32_t)(panel_w * 2);
	crop_preview_dsc.data_size = (size_t)panel_w * (size_t)panel_h * 2;
	crop_preview_dsc.data = crop_preview_px;
	lv_image_set_src(crop_img, &crop_preview_dsc);

	crop_repaint_preview(true);
	free(j);
	switch_screen(homescreen_crop_screen);
}

static void *crop_open_thread(void *arg) {
	crop_open_job_t *j = (crop_open_job_t *)arg;
	thread_be_background("homescreen crop decode");
	if (j->rel[0] && sd_root[0]) {
		char full[1024];
		snprintf(full, sizeof(full), "%s/%s", sd_root, j->rel);
		j->rgb = decode_image_rgb(full, &j->sw, &j->sh);
	} else {
		j->rgb = default_wallpaper_to_rgb(&j->sw, &j->sh);
	}
	if (!gui_post(crop_open_done_cb, j)) {
		pthread_mutex_lock(&decode_lock);
		decode_busy = false;
		pthread_mutex_unlock(&decode_lock);
		free(j->rgb);
		free(j);
	}
	return NULL;
}

static void crop_open_async(const char *rel_path, bool reset_crop) {
	pthread_mutex_lock(&decode_lock);
	if (decode_busy) {
		pthread_mutex_unlock(&decode_lock);
		return;
	}
	decode_busy = true;
	pthread_mutex_unlock(&decode_lock);

	crop_open_job_t *j = calloc(1, sizeof(*j));
	if (!j) {
		pthread_mutex_lock(&decode_lock);
		decode_busy = false;
		pthread_mutex_unlock(&decode_lock);
		return;
	}
	snprintf(j->rel, sizeof(j->rel), "%s", rel_path ? rel_path : "");
	j->reset_crop = reset_crop;
	toast_busy("glassbg_working");

	pthread_t t;
	if (pthread_create(&t, NULL, crop_open_thread, j) == 0) {
		pthread_detach(t);
	} else {
		toast_busy_end();
		pthread_mutex_lock(&decode_lock);
		decode_busy = false;
		pthread_mutex_unlock(&decode_lock);
		free(j);
	}
}

static void crop_open_with_current(void) {
	crop_open_async(hs_wp_rel, false);
}

// ---------------------------------------------------------------------------
// Full-card Wallpaper File Browser (homescreen_wp_screen)
// ---------------------------------------------------------------------------

static int wp_entry_cmp(const void *a, const void *b) {
	const wp_entry_t *x = (const wp_entry_t *)a;
	const wp_entry_t *y = (const wp_entry_t *)b;
	if (x->directory != y->directory) {
		return x->directory ? -1 : 1;
	}
	int cmp = strcasecmp(x->name, y->name);
	return cmp ? cmp : strcmp(x->name, y->name);
}

static void wp_rebuild_list(void);

static void wp_row_cb(lv_event_t *e) {
	if (switcher_back_drag_active()) return;
	int idx = (int)(intptr_t)lv_event_get_user_data(e);
	if (idx < 0 || idx >= wp_entry_count) return;

	char next[HS_PATH_MAX];
	int n = wp_cur_dir[0] ? snprintf(next, sizeof(next), "%s/%s", wp_cur_dir, wp_entries[idx].name)
						  : snprintf(next, sizeof(next), "%s", wp_entries[idx].name);
	if (n < 0 || (size_t)n >= sizeof(next)) return;

	if (wp_entries[idx].directory) {
		snprintf(wp_cur_dir, sizeof(wp_cur_dir), "%s", next);
		wp_rebuild_list();
		return;
	}
	// Selected an image file anywhere on the card -> open interactive Crop & Resize!
	crop_open_async(next, true);
}

static void wp_more_cb(lv_event_t *e) {
	(void)e;
	if (wp_more_row) {
		lv_obj_delete(wp_more_row);
		wp_more_row = NULL;
	}
	int end = wp_entry_built + HS_WP_PAGE_ROWS;
	if (end > wp_entry_count) end = wp_entry_count;
	for (int i = wp_entry_built; i < end; i++) {
		lv_obj_t *row = settingsrow_action(wp_list, wp_entries[i].name, wp_row_cb, (void *)(intptr_t)i);
		settingsrow_name_lines(row, 2);
		lv_label_set_text(settingsrow_name_label(row), wp_entries[i].name);
		if (wp_entries[i].directory) {
			lv_obj_set_style_text_color(settingsrow_name_label(row), theme()->accent, 0);
		}
	}
	wp_entry_built = end;
	if (wp_entry_built < wp_entry_count) {
		wp_more_row = settingsrow_action(wp_list, "power_sound_more", wp_more_cb, NULL);
	}
}

static void wp_read_dir(void) {
	free(wp_entries);
	wp_entries = NULL;
	wp_entry_count = wp_entry_cap = wp_entry_built = 0;
	if (!sd_root[0]) return;

	char full[1024];
	if (wp_cur_dir[0]) {
		snprintf(full, sizeof(full), "%s/%s", sd_root, wp_cur_dir);
	} else {
		snprintf(full, sizeof(full), "%s", sd_root);
	}

	DIR *d = opendir(full);
	if (!d) return;
	struct dirent *de;
	while ((de = readdir(d)) != NULL) {
		if (de->d_name[0] == '.' || strlen(de->d_name) >= sizeof(wp_entries[0].name)) continue;
		char item[1280];
		snprintf(item, sizeof(item), "%s/%s", full, de->d_name);
		struct stat st;
		if (stat(item, &st) != 0) continue;
		bool is_dir = S_ISDIR(st.st_mode);
		if (!is_dir && (!S_ISREG(st.st_mode) || !is_image_filename(de->d_name))) continue;
		if (wp_entry_count >= HS_WP_MAX_ENTRIES) break;
		if (wp_entry_count == wp_entry_cap) {
			int cap = wp_entry_cap ? wp_entry_cap * 2 : 32;
			if (cap > HS_WP_MAX_ENTRIES) cap = HS_WP_MAX_ENTRIES;
			wp_entry_t *grown = realloc(wp_entries, (size_t)cap * sizeof(*wp_entries));
			if (!grown) break;
			wp_entries = grown;
			wp_entry_cap = cap;
		}
		snprintf(wp_entries[wp_entry_count].name, sizeof(wp_entries[0].name), "%s", de->d_name);
		wp_entries[wp_entry_count++].directory = is_dir;
	}
	closedir(d);
	if (wp_entry_count > 1) {
		qsort(wp_entries, (size_t)wp_entry_count, sizeof(*wp_entries), wp_entry_cmp);
	}
}

static void wp_rebuild_list(void) {
	if (!wp_list) return;
	lv_obj_clean(wp_list);
	wp_more_row = NULL;
	wp_read_dir();

	if (wp_default_mark) {
		lv_obj_set_hidden(wp_default_mark, hs_wp_rel[0] != '\0');
	}
	if (wp_path_label) {
		char disp[HS_PATH_MAX + 4];
		snprintf(disp, sizeof(disp), "/%s", wp_cur_dir);
		lv_label_set_text(wp_path_label, disp);
	}
	if (wp_empty_label) {
		if (wp_entry_count > 0) {
			lv_obj_set_hidden(wp_empty_label, true);
		} else {
			lv_label_set_text(wp_empty_label, tr(sd_root[0] ? "homescreen_wp_empty" : "glassbg_no_card"));
			lv_obj_set_hidden(wp_empty_label, false);
		}
	}
	wp_more_cb(NULL);
}

static bool wp_go_up(void) {
	if (!wp_cur_dir[0]) return false;
	char *slash = strrchr(wp_cur_dir, '/');
	if (slash) *slash = '\0';
	else wp_cur_dir[0] = '\0';
	wp_rebuild_list();
	return true;
}

static bool wp_can_go_up(void) {
	return wp_cur_dir[0] != '\0';
}

static void wp_default_cb(lv_event_t *e) {
	(void)e;
	if (switcher_back_drag_active()) return;
	hs_wp_rel[0] = '\0';
	hs_fit_mode = HS_FIT_COVER;
	hs_zoom = 100;
	hs_pan_x = 0;
	hs_pan_y = 0;
	install_wp_buffer(NULL, 0, 0);
	hs_save_config();
	hs_refresh_settings_summary();
	toast_success("glassbg_done");
	switch_screen_return_to(homescreen_settings_screen);
}

static void wp_root_cb(lv_event_t *e) {
	(void)e;
	if (switcher_back_drag_active()) return;
	wp_cur_dir[0] = '\0';
	wp_rebuild_list();
}

static void wp_screen_loaded_cb(lv_event_t *e) {
	(void)e;
	// Open at the saved photo's folder, or Wallpaper/ if present, else SD root
	wp_cur_dir[0] = '\0';
	if (hs_wp_rel[0] && sd_root[0]) {
		char tmp[HS_PATH_MAX];
		snprintf(tmp, sizeof(tmp), "%s", hs_wp_rel);
		char *slash = strrchr(tmp, '/');
		if (slash) {
			*slash = '\0';
			char full[1024];
			snprintf(full, sizeof(full), "%s/%s", sd_root, tmp);
			struct stat st;
			if (stat(full, &st) == 0 && S_ISDIR(st.st_mode)) {
				snprintf(wp_cur_dir, sizeof(wp_cur_dir), "%s", tmp);
			}
		}
	}
	if (!wp_cur_dir[0] && sd_root[0]) {
		char full[1024];
		snprintf(full, sizeof(full), "%s/Wallpaper", sd_root);
		struct stat st;
		if (stat(full, &st) == 0 && S_ISDIR(st.st_mode)) {
			snprintf(wp_cur_dir, sizeof(wp_cur_dir), "Wallpaper");
		}
	}
	wp_rebuild_list();
}

// ---------------------------------------------------------------------------
// Settings > Home screen (homescreen_settings_screen)
// ---------------------------------------------------------------------------

static void hs_refresh_settings_summary(void) {
	if (set_enable_sw) {
		if (hs_enabled) lv_obj_add_state(set_enable_sw, LV_STATE_CHECKED);
		else lv_obj_remove_state(set_enable_sw, LV_STATE_CHECKED);
	}
	if (set_np_sw) {
		if (hs_mini_player_on) lv_obj_add_state(set_np_sw, LV_STATE_CHECKED);
		else lv_obj_remove_state(set_np_sw, LV_STATE_CHECKED);
	}
	for (int i = 0; i < HS_CLOCK_COUNT; i++) {
		if (set_clock_pills[i]) {
			settingsrow_pill_active(set_clock_pills[i], hs_clock_style == i);
		}
	}
	if (set_wp_value) {
		if (!hs_wp_rel[0]) {
			lv_label_set_text(set_wp_value, tr("glassbg_default"));
		} else {
			const char *slash = strrchr(hs_wp_rel, '/');
			lv_label_set_text(set_wp_value, slash ? slash + 1 : hs_wp_rel);
		}
	}
	if (set_crop_value) {
		char buf[64];
		snprintf(buf, sizeof(buf), "%s \xC2\xB7 %d%%",
				 tr(hs_fit_mode == HS_FIT_COVER ? "homescreen_fit_cover" : "homescreen_fit_contain"), hs_zoom);
		lv_label_set_text(set_crop_value, buf);
	}
}

static void set_enable_cb(lv_event_t *e) {
	hs_enabled = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
	hs_save_config();
	theme_repaint();
}

static void set_clock_pill_cb(lv_event_t *e) {
	int style = (int)(intptr_t)lv_event_get_user_data(e);
	if (style < 0 || style >= HS_CLOCK_COUNT) return;
	hs_clock_style = style;
	hs_save_config();
	hs_apply_clock_visibility();
	hs_update_clock(true);
	hs_refresh_settings_summary();
}

static void set_wp_clicked_cb(lv_event_t *e) {
	(void)e;
	if (switcher_back_drag_active()) return;
	switch_screen(homescreen_wp_screen);
}

static void set_crop_clicked_cb(lv_event_t *e) {
	(void)e;
	if (switcher_back_drag_active()) return;
	crop_open_with_current();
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

static void build_home_screen(gui_config_t *cfg) {
	lv_obj_set_style_bg_color(homescreen_screen, lv_color_make(9, 11, 16), 0);
	lv_obj_set_style_bg_opa(homescreen_screen, LV_OPA_COVER, 0);
	lv_obj_set_scrollable(homescreen_screen, false);
	lv_obj_set_clickable(homescreen_screen, true);

	// Full-screen wallpaper
	hs_bg_img = lv_image_create(homescreen_screen);
	lv_obj_set_pos(hs_bg_img, 0, 0);
	lv_obj_set_size(hs_bg_img, cfg->screen_width, cfg->screen_height);
	lv_image_set_src(hs_bg_img, &glass_wallpaper_dsc);
	lv_obj_set_clickable(hs_bg_img, false);

	// Subtle scrim + top status strip so white clock and icons stay readable on bright wallpapers
	lv_obj_t *scrim = lv_obj_create(homescreen_screen);
	lv_obj_remove_style_all(scrim);
	lv_obj_set_pos(scrim, 0, 0);
	lv_obj_set_size(scrim, cfg->screen_width, cfg->screen_height);
	lv_obj_set_style_bg_color(scrim, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(scrim, LV_OPA_20, 0);
	lv_obj_set_clickable(scrim, false);

	lv_obj_t *top_strip = lv_obj_create(homescreen_screen);
	lv_obj_remove_style_all(top_strip);
	lv_obj_set_pos(top_strip, 0, 0);
	lv_obj_set_size(top_strip, cfg->screen_width, cfg->top_bar_height + 4);
	lv_obj_set_style_bg_color(top_strip, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(top_strip, LV_OPA_30, 0);
	lv_obj_set_clickable(top_strip, false);

	// --- Clock Style A (Modern horizontal) ---
	hs_clock_a_box = lv_obj_create(homescreen_screen);
	lv_obj_remove_style_all(hs_clock_a_box);
	lv_obj_set_size(hs_clock_a_box, cfg->screen_width, LV_SIZE_CONTENT);
	lv_obj_align(hs_clock_a_box, LV_ALIGN_CENTER, 0, -24);
	lv_obj_set_flex_flow(hs_clock_a_box, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(hs_clock_a_box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_row(hs_clock_a_box, 8, 0);
	lv_obj_set_clickable(hs_clock_a_box, false);

	hs_clock_a_time = lv_label_create(hs_clock_a_box);
	lv_obj_set_style_text_font(hs_clock_a_time, &font_ui_64_bold, 0);
	lv_obj_set_style_text_color(hs_clock_a_time, lv_color_white(), 0);
	lv_obj_set_clickable(hs_clock_a_time, false);

	lv_obj_t *date_pill = lv_obj_create(hs_clock_a_box);
	lv_obj_remove_style_all(date_pill);
	lv_obj_set_size(date_pill, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
	lv_obj_set_style_bg_color(date_pill, lv_color_make(12, 16, 30), 0);
	lv_obj_set_style_bg_opa(date_pill, LV_OPA_50, 0);
	lv_obj_set_style_border_color(date_pill, lv_color_white(), 0);
	lv_obj_set_style_border_opa(date_pill, LV_OPA_30, 0);
	lv_obj_set_style_border_width(date_pill, 1, 0);
	lv_obj_set_style_radius(date_pill, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_style_pad_hor(date_pill, 12, 0);
	lv_obj_set_style_pad_ver(date_pill, 3, 0);
	lv_obj_set_clickable(date_pill, false);

	hs_clock_a_date = lv_label_create(date_pill);
	lv_obj_set_style_text_font(hs_clock_a_date, &font_ui_14, 0);
	lv_obj_set_style_text_color(hs_clock_a_date, lv_color_white(), 0);
	lv_obj_set_clickable(hs_clock_a_date, false);

	// --- Clock Style B (2-line colorful) ---
	hs_clock_b_box = lv_obj_create(homescreen_screen);
	lv_obj_remove_style_all(hs_clock_b_box);
	lv_obj_set_size(hs_clock_b_box, cfg->screen_width, LV_SIZE_CONTENT);
	lv_obj_align(hs_clock_b_box, LV_ALIGN_CENTER, 0, -24);
	lv_obj_set_flex_flow(hs_clock_b_box, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(hs_clock_b_box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_row(hs_clock_b_box, 0, 0);
	lv_obj_set_clickable(hs_clock_b_box, false);

	hs_clock_b_hour = lv_label_create(hs_clock_b_box);
	lv_obj_set_style_text_font(hs_clock_b_hour, &font_ui_72, 0);
	lv_obj_set_style_text_color(hs_clock_b_hour, lv_color_make(186, 230, 253), 0);
	lv_obj_set_clickable(hs_clock_b_hour, false);

	hs_clock_b_min = lv_label_create(hs_clock_b_box);
	lv_obj_set_style_text_font(hs_clock_b_min, &font_ui_72, 0);
	lv_obj_set_style_text_color(hs_clock_b_min, lv_color_make(249, 168, 212), 0);
	lv_obj_set_clickable(hs_clock_b_min, false);

	hs_clock_b_date = lv_label_create(hs_clock_b_box);
	lv_obj_set_style_text_font(hs_clock_b_date, &font_ui_14, 0);
	lv_obj_set_style_text_color(hs_clock_b_date, lv_color_white(), 0);
	lv_obj_set_style_pad_top(hs_clock_b_date, 6, 0);
	lv_obj_set_clickable(hs_clock_b_date, false);

	// --- Clock Style C (Analog frosted dial + digital readout) ---
	memset(&analog_dsc, 0, sizeof(analog_dsc));
	analog_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
	analog_dsc.header.cf = LV_COLOR_FORMAT_ARGB8888;
	analog_dsc.header.w = ANALOG_SZ;
	analog_dsc.header.h = ANALOG_SZ;
	analog_dsc.header.stride = ANALOG_SZ * 4;
	analog_dsc.data_size = sizeof(analog_pixels);
	analog_dsc.data = (const uint8_t *)analog_pixels;

	hs_clock_c_box = lv_obj_create(homescreen_screen);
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

	hs_clock_c_label = lv_label_create(hs_clock_c_box);
	lv_obj_set_style_text_font(hs_clock_c_label, &font_ui_14, 0);
	lv_obj_set_style_text_color(hs_clock_c_label, lv_color_white(), 0);
	lv_obj_set_clickable(hs_clock_c_label, false);

	// --- Optional Mini Now Playing Pill ---
	hs_np_pill = lv_obj_create(homescreen_screen);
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
	lv_label_set_long_mode(hs_np_title, LV_LABEL_LONG_DOT);
	lv_obj_set_style_text_font(hs_np_title, &font_ui_14, 0);
	lv_obj_set_style_text_color(hs_np_title, lv_color_white(), 0);
	lv_obj_set_clickable(hs_np_title, false);

	hs_np_artist = lv_label_create(np_text);
	lv_obj_set_width(hs_np_artist, lv_pct(100));
	lv_label_set_long_mode(hs_np_artist, LV_LABEL_LONG_DOT);
	lv_obj_set_style_text_font(hs_np_artist, &font_ui_14, 0);
	lv_obj_set_style_text_color(hs_np_artist, lv_color_make(200, 210, 230), 0);
	lv_obj_set_clickable(hs_np_artist, false);

	// Subtle gesture bar at bottom (no button)
	lv_obj_t *cue = lv_obj_create(homescreen_screen);
	lv_obj_remove_style_all(cue);
	lv_obj_set_size(cue, 58, 4);
	lv_obj_align(cue, LV_ALIGN_BOTTOM_MID, 0, -7);
	lv_obj_set_style_bg_color(cue, lv_color_white(), 0);
	lv_obj_set_style_bg_opa(cue, LV_OPA_60, 0);
	lv_obj_set_style_radius(cue, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_clickable(cue, false);

	// Attach swipe-up and swipe-left -> main_menu_screen (with live finger tracking)
	lv_obj_add_event_cb(homescreen_screen, hs_swipe_cb, LV_EVENT_PRESSED, NULL);
	lv_obj_add_event_cb(homescreen_screen, hs_swipe_cb, LV_EVENT_PRESSING, NULL);
	lv_obj_add_event_cb(homescreen_screen, hs_swipe_cb, LV_EVENT_RELEASED, NULL);
	lv_obj_add_event_cb(homescreen_screen, hs_swipe_cb, LV_EVENT_PRESS_LOST, NULL);
	lv_obj_add_event_cb(homescreen_screen, hs_screen_loaded_cb, LV_EVENT_SCREEN_LOADED, NULL);
}

static void build_settings_screen(gui_config_t *cfg) {
	lv_obj_t *container = settingsrow_page(homescreen_settings_screen, cfg, "homescreen_title");

	settingsrow_toggle(container, "homescreen_enable", &set_enable_sw, set_enable_cb);

	lv_obj_t *pills_row = NULL;
	settingsrow_pills(container, "homescreen_clock_style", &pills_row);
	set_clock_pills[HS_CLOCK_A] = settingsrow_pill(pills_row, "homescreen_clock_a", HS_CLOCK_A, set_clock_pill_cb);
	set_clock_pills[HS_CLOCK_B] = settingsrow_pill(pills_row, "homescreen_clock_b", HS_CLOCK_B, set_clock_pill_cb);
	set_clock_pills[HS_CLOCK_C] = settingsrow_pill(pills_row, "homescreen_clock_c", HS_CLOCK_C, set_clock_pill_cb);

	settingsrow_add(container, "homescreen_wallpaper", &set_wp_value, set_wp_clicked_cb, NULL);
	settingsrow_add(container, "homescreen_crop_resize", &set_crop_value, set_crop_clicked_cb, NULL);
	settingsrow_toggle(container, "homescreen_mini_player", &set_np_sw, set_np_cb);
}

static void build_wp_screen(gui_config_t *cfg) {
	lv_obj_t *container = settingsrow_page(homescreen_wp_screen, cfg, "homescreen_wallpaper");

	lv_obj_t *def_row = settingsrow_action(container, "glassbg_default", wp_default_cb, NULL);
	wp_default_mark = lv_image_create(def_row);
	lv_image_set_src(wp_default_mark, &icon_check);
	lv_obj_set_style_image_recolor(wp_default_mark, lv_color_make(46, 194, 126), 0);
	lv_obj_set_style_image_recolor_opa(wp_default_mark, LV_OPA_COVER, 0);
	lv_obj_align(wp_default_mark, LV_ALIGN_RIGHT_MID, 0, 0);
	lv_obj_set_hidden(wp_default_mark, true);

	settingsrow_action(container, "homescreen_wp_browse_card", wp_root_cb, NULL);

	wp_path_label = lv_label_create(container);
	lv_obj_set_width(wp_path_label, lv_pct(100));
	lv_label_set_long_mode(wp_path_label, LV_LABEL_LONG_DOT);
	lv_obj_add_style(wp_path_label, &theme_style_text_dim, 0);
	lv_obj_set_style_text_font(wp_path_label, &font_ui_14, 0);
	lv_label_set_text(wp_path_label, "/");

	wp_empty_label = lv_label_create(container);
	lv_obj_set_width(wp_empty_label, lv_pct(100));
	lv_label_set_long_mode(wp_empty_label, LV_LABEL_LONG_WRAP);
	lv_obj_add_style(wp_empty_label, &theme_style_text_dim, 0);
	lv_obj_set_style_text_font(wp_empty_label, &font_ui_14, 0);
	lv_obj_set_hidden(wp_empty_label, true);

	wp_list = lv_obj_create(container);
	lv_obj_set_width(wp_list, lv_pct(100));
	lv_obj_set_height(wp_list, LV_SIZE_CONTENT);
	lv_obj_set_style_bg_opa(wp_list, 0, 0);
	lv_obj_set_style_border_width(wp_list, 0, 0);
	lv_obj_set_style_pad_all(wp_list, 0, 0);
	lv_obj_set_style_pad_row(wp_list, bp_is_tempotec_v1() ? 6 : 12, 0);
	lv_obj_set_scrollable(wp_list, false);
	lv_obj_set_flex_flow(wp_list, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(wp_list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

	lv_obj_add_event_cb(homescreen_wp_screen, wp_screen_loaded_cb, LV_EVENT_SCREEN_LOADED, NULL);
	switcher_set_back_guard(homescreen_wp_screen, wp_go_up);
	switcher_set_back_guard_peek(homescreen_wp_screen, wp_can_go_up);
}

static lv_obj_t *crop_make_btn(lv_obj_t *parent, const char *text, lv_color_t bg, lv_event_cb_t cb, void *user) {
	lv_obj_t *btn = lv_btn_create(parent);
	lv_obj_remove_style_all(btn);
	lv_obj_set_height(btn, 28);
	lv_obj_set_style_bg_color(btn, bg, 0);
	lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
	lv_obj_set_style_radius(btn, 7, 0);
	lv_obj_set_style_pad_hor(btn, 8, 0);
	lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user);

	lv_obj_t *lbl = lv_label_create(btn);
	lv_label_set_text(lbl, text);
	lv_obj_set_style_text_font(lbl, &font_ui_14, 0);
	lv_obj_set_style_text_color(lbl, lv_color_white(), 0);
	lv_obj_center(lbl);
	return btn;
}

static void build_crop_screen(gui_config_t *cfg) {
	lv_obj_set_style_bg_color(homescreen_crop_screen, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(homescreen_crop_screen, LV_OPA_COVER, 0);
	lv_obj_set_scrollable(homescreen_crop_screen, false);

	// Interactive draggable preview surface
	crop_img = lv_image_create(homescreen_crop_screen);
	lv_obj_set_pos(crop_img, 0, 0);
	lv_obj_set_size(crop_img, cfg->screen_width, cfg->screen_height);
	lv_obj_set_clickable(crop_img, true);
	lv_obj_add_event_cb(crop_img, crop_drag_cb, LV_EVENT_PRESSED, NULL);
	lv_obj_add_event_cb(crop_img, crop_drag_cb, LV_EVENT_PRESSING, NULL);
	lv_obj_add_event_cb(crop_img, crop_drag_cb, LV_EVENT_RELEASED, NULL);
	lv_obj_add_event_cb(crop_img, crop_drag_cb, LV_EVENT_PRESS_LOST, NULL);

	// 3x3 rule-of-thirds crop guide lines (4 thin 1px lv_obj bars)
	for (int i = 1; i <= 2; i++) {
		lv_obj_t *v = lv_obj_create(homescreen_crop_screen);
		lv_obj_remove_style_all(v);
		lv_obj_set_pos(v, (int32_t)(cfg->screen_width * (uint32_t)i / 3), 0);
		lv_obj_set_size(v, 1, cfg->screen_height);
		lv_obj_set_style_bg_color(v, lv_color_white(), 0);
		lv_obj_set_style_bg_opa(v, LV_OPA_30, 0);
		lv_obj_set_clickable(v, false);

		lv_obj_t *h = lv_obj_create(homescreen_crop_screen);
		lv_obj_remove_style_all(h);
		lv_obj_set_pos(h, 0, (int32_t)(cfg->screen_height * (uint32_t)i / 3));
		lv_obj_set_size(h, cfg->screen_width, 1);
		lv_obj_set_style_bg_color(h, lv_color_white(), 0);
		lv_obj_set_style_bg_opa(h, LV_OPA_30, 0);
		lv_obj_set_clickable(h, false);
	}

	// Top overlay bar (Cancel / HUD / Save), parked below status bar
	lv_obj_t *top_bar = lv_obj_create(homescreen_crop_screen);
	lv_obj_remove_style_all(top_bar);
	lv_obj_set_pos(top_bar, 0, cfg->top_bar_height);
	lv_obj_set_size(top_bar, cfg->screen_width, 38);
	lv_obj_set_style_bg_color(top_bar, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(top_bar, LV_OPA_60, 0);
	lv_obj_set_style_pad_hor(top_bar, 6, 0);
	lv_obj_set_flex_flow(top_bar, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(top_bar, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

	crop_cancel_btn = crop_make_btn(top_bar, tr("cancel"), lv_color_make(55, 60, 75), crop_cancel_cb, NULL);

	crop_hud_label = lv_label_create(top_bar);
	lv_obj_set_style_text_font(crop_hud_label, &font_ui_14, 0);
	lv_obj_set_style_text_color(crop_hud_label, lv_color_white(), 0);
	lv_label_set_text(crop_hud_label, "100%");

	crop_save_btn = crop_make_btn(top_bar, tr("homescreen_save"), theme()->accent, crop_save_cb, NULL);

	// Bottom overlay bar (Zoom slider + Fit mode + Reset)
	lv_obj_t *bot_bar = lv_obj_create(homescreen_crop_screen);
	lv_obj_remove_style_all(bot_bar);
	lv_obj_set_size(bot_bar, cfg->screen_width, 76);
	lv_obj_align(bot_bar, LV_ALIGN_BOTTOM_MID, 0, 0);
	lv_obj_set_style_bg_color(bot_bar, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(bot_bar, LV_OPA_70, 0);
	lv_obj_set_style_pad_all(bot_bar, 6, 0);
	lv_obj_set_style_pad_row(bot_bar, 6, 0);
	lv_obj_set_flex_flow(bot_bar, LV_FLEX_FLOW_COLUMN);

	lv_obj_t *zrow = lv_obj_create(bot_bar);
	lv_obj_remove_style_all(zrow);
	lv_obj_set_width(zrow, lv_pct(100));
	lv_obj_set_height(zrow, 28);
	lv_obj_set_style_pad_column(zrow, 6, 0);
	lv_obj_set_flex_flow(zrow, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(zrow, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

	lv_obj_t *zminus = crop_make_btn(zrow, "-", lv_color_make(50, 56, 72), crop_zoom_step_cb, (void *)(intptr_t)-20);
	lv_obj_set_width(zminus, 30);

	crop_zoom_slider = lv_slider_create(zrow);
	lv_slider_set_range(crop_zoom_slider, 100, 300);
	lv_slider_set_value(crop_zoom_slider, 100, LV_ANIM_OFF);
	lv_obj_set_flex_grow(crop_zoom_slider, 1);
	lv_obj_set_height(crop_zoom_slider, 8);
	lv_obj_set_style_bg_color(crop_zoom_slider, lv_color_make(80, 86, 104), LV_PART_MAIN);
	lv_obj_set_style_bg_color(crop_zoom_slider, theme()->accent, LV_PART_INDICATOR);
	lv_obj_set_style_bg_color(crop_zoom_slider, lv_color_white(), LV_PART_KNOB);
	lv_obj_set_style_pad_all(crop_zoom_slider, 4, LV_PART_KNOB);
	lv_obj_add_event_cb(crop_zoom_slider, crop_zoom_slider_cb, LV_EVENT_VALUE_CHANGED, NULL);
	lv_obj_add_event_cb(crop_zoom_slider, crop_zoom_released_cb, LV_EVENT_RELEASED, NULL);

	lv_obj_t *zplus = crop_make_btn(zrow, "+", lv_color_make(50, 56, 72), crop_zoom_step_cb, (void *)(intptr_t)20);
	lv_obj_set_width(zplus, 30);

	lv_obj_t *mrow = lv_obj_create(bot_bar);
	lv_obj_remove_style_all(mrow);
	lv_obj_set_width(mrow, lv_pct(100));
	lv_obj_set_height(mrow, 28);
	lv_obj_set_style_pad_column(mrow, 5, 0);
	lv_obj_set_flex_flow(mrow, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(mrow, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

	crop_cover_btn = crop_make_btn(mrow, tr("homescreen_fit_cover"), theme()->accent, crop_fit_cb, (void *)(intptr_t)HS_FIT_COVER);
	lv_obj_set_flex_grow(crop_cover_btn, 1);
	crop_contain_btn = crop_make_btn(mrow, tr("homescreen_fit_contain"), lv_color_make(40, 44, 60), crop_fit_cb, (void *)(intptr_t)HS_FIT_CONTAIN);
	lv_obj_set_flex_grow(crop_contain_btn, 1);
	crop_reset_btn = crop_make_btn(mrow, tr("reset"), lv_color_make(40, 44, 60), crop_reset_cb, NULL);
	lv_obj_set_flex_grow(crop_reset_btn, 1);
}

void homescreen_init(gui_config_t *cfg) {
	panel_w = (int)cfg->screen_width;
	panel_h = (int)cfg->screen_height;

	hs_load_config();
	build_home_screen(cfg);
	build_settings_screen(cfg);
	build_wp_screen(cfg);
	build_crop_screen(cfg);

	switcher_register_home_screen(homescreen_screen, homescreen_crop_screen, homescreen_enabled);
	glassbg_set_override_cb(hs_glass_override_cb);

	hs_apply_clock_visibility();
	hs_update_clock(true);
	hs_update_now_playing();
	hs_refresh_settings_summary();
	hs_reload_wallpaper_async();

	lv_timer_create(hs_timer_cb, 1000, NULL);
	theme_register_refresh(hs_refresh_theme);
}
