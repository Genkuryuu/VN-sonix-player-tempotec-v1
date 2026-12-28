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

// Swipe tracking on homescreen_screen
static bool hs_tracking;
static bool hs_swipe_consumed;
static lv_point_t hs_swipe_start;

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
// Button-free swipe gestures on homescreen_screen (Swipe Up or Swipe Left -> Main Menu)
// ---------------------------------------------------------------------------

static void hs_swipe_cb(lv_event_t *e) {
	lv_event_code_t code = lv_event_get_code(e);
	lv_indev_t *indev = lv_indev_active();
	if (!indev) return;

	if (code == LV_EVENT_PRESSED) {
		if (player_sheet_is_open()) {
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
		hs_swipe_consumed = false;
		return;
	}

	if (!hs_tracking) return;

	if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
		hs_tracking = false;
		if (code != LV_EVENT_RELEASED) return;
		lv_point_t pt;
		lv_indev_get_point(indev, &pt);
		int dx = pt.x - hs_swipe_start.x;
		int dy = pt.y - hs_swipe_start.y;
		bool swipe_up = (dy <= -HS_SWIPE_MIN_PX && -dy >= LV_ABS(dx));
		bool swipe_left = (dx <= -HS_SWIPE_MIN_PX && -dx > LV_ABS(dy));
		if (swipe_up || swipe_left) {
			hs_swipe_consumed = true;
			switch_screen(main_menu_screen);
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
