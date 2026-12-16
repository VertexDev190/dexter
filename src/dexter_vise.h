/* DEXTER <-> VISE (VISE 0.6.2, github.com/letilav0/VISE, MIT): the head of VISE's game UI table and the
 * draw-table shape DEXTER's phone app uses. tests/test_vise_abi.c checks every layout here against VISE's
 * own headers (core/include/vise/game_ui.hpp, sdk/include/vise.h).
 *
 * Game UI table: vise_core.dll exports vise_core_get_gameui_api(out, size). It copies its
 * vise_gameui_api_v1 table into `out`, up to `size` bytes, writes in `size` how many it copied and
 * answers 1 once VISE has published the table for the running build (0 before that).
 * Thread rules in 0.6.2 (game_ui.cpp): picture_rgba and phone_app_add want the game's script TLS
 * (has_valid_title_thread_tls: DEXTER's script hook runs with it); phone_app_poll takes VISE's phone
 * mutex; phone_is_open and phone_screen_rect read atomics; phone_selected_app reads the phone script's
 * home object. A custom tile "opens nothing" in the phone: VISE only counts the pick. picture_rgba inserts or
 * replaces a picture: a texture dictionary under the returned 64-bit key holding one texture named joaat(name),
 * which the game's script sprite command draws (VISE's scripts/lib/ui_kit_draw.luau).
 *
 * dx_vise_draw has the shape of VISE's HUD draw table (vise_draw_api_v1); DEXTER uses it as the drawing interface
 * of its phone app (dexter_phone.h), drawn with GDI into a picture (dexter_phone_gdi.h).
 */
#ifndef DEXTER_VISE_H
#define DEXTER_VISE_H

#include <stddef.h>
#include <stdint.h>

typedef void (*dx_vise_fn)(void);   /* a slot DEXTER never calls: only its place matters */

typedef struct {                    /* vise_gameui_phone_app_v1 */
    uint32_t id, tile_id, label_hash, slot, custom, locked;
    char display_name[256];
} dx_vise_phone_app;

typedef struct {                    /* vise_gameui_api_v1, up to picture_rgba */
    uint32_t size, version, available, reserved;
    void *ctx;
    int (*status)(void *ctx, const char **out_text);
    dx_vise_fn notice_show, notice_cancel, hud_show, hud_poll, prompt_show, prompt_pressed, prompt_hide,
        group_show, group_poll, group_close, page_show, page_close, page_update, page_poll;
    int (*phone_app_add)(void *ctx, const char *name, const char *label, uint64_t icon_key, uint32_t *out_id);
    int (*phone_app_remove)(void *ctx, uint32_t id);
    dx_vise_fn phone_reminder_add, phone_message_send, phone_feed_post, phone_wallpaper_set, phone_picture_set,
        pause_row_add, pause_row_remove, settings_section_add, settings_section_remove, settings_row_add,
        settings_row_remove, settings_row_add_ex, settings_row_poll, radio_station_add, radio_station_remove,
        radio_tile_set, picture_load, picture_release, picture_bind, game_atlas, texture_set_request,
        texture_set_release;
    int (*phone_is_open)(void *ctx, int32_t *out_open);
    int (*phone_screen_rect)(void *ctx, float *out_x, float *out_y, float *out_w, float *out_h);
    dx_vise_fn phone_set_screen_rect, phone_contact_add, phone_contact_remove, phone_contact_poll;
    int (*phone_app_poll)(void *ctx, uint32_t id, uint32_t *out_opened_id);
    dx_vise_fn mission_flag_get, phone_app_add_clone, phone_app_lock, save_data_get, save_data_set,
        phone_label_watch, phone_label_show, phone_label_rows, page_update_buttons, text_key, text_key_release,
        phone_call_show, phone_call_update, phone_call_end, phone_call_state, map_style_add, map_style_remove,
        map_sprite_add, map_sprite_remove, map_row_add, map_row_remove, phone_home_apps;
    int (*phone_selected_app)(void *ctx, dx_vise_phone_app *out);
    dx_vise_fn phone_open_app, phone_messages;
    int (*picture_rgba)(void *ctx, const char *name, uint32_t width, uint32_t height, const uint8_t *pixels,
                        size_t byte_len, uint64_t *out_key);
} dx_vise_ui;

typedef int (*dx_vise_get_ui_fn)(void *out_api, uint32_t api_size);   /* vise_core_get_gameui_api */

/* ---- drawing interface (shape of sdk/include/vise.h's vise_draw_api_v1) ---- */
typedef struct { const char *data; size_t len; } dx_vise_str;          /* vise_str_view_t */

typedef struct {                                                        /* vise_draw_api_v1 */
    uint32_t size;
    void *ctx;
    float viewport_width, viewport_height;
    void (*draw_rect)(void *ctx, float x, float y, float w, float h, float r, float g, float b, float a,
                      float rounding);
    void (*draw_rect_outline)(void *ctx, float x, float y, float w, float h, float r, float g, float b, float a,
                              float rounding, float thickness);
    void (*draw_line)(void *ctx, float x1, float y1, float x2, float y2, float r, float g, float b, float a,
                      float thickness);
    void (*draw_text)(void *ctx, float x, float y, dx_vise_str text, float font_scale, float r, float g, float b,
                      float a, int32_t align);
    void (*measure_text)(void *ctx, dx_vise_str text, float font_scale, float *out_width, float *out_height);
} dx_vise_draw;

/* vise_status_t */
enum {
    DX_VISE_OK = 0, DX_VISE_ERR_INVALID_ARG = 1, DX_VISE_ERR_ABI_MISMATCH = 2, DX_VISE_ERR_NOT_SUPPORTED = 3,
    DX_VISE_ERR_ALREADY_REGISTERED = 4, DX_VISE_ERR_OUT_OF_MEMORY = 5, DX_VISE_ERR_NOT_FOUND = 6,
    DX_VISE_ERR_UNAVAILABLE = 7, DX_VISE_ERR_INTERNAL = 8
};
enum { DX_VISE_ALIGN_LEFT = 0, DX_VISE_ALIGN_CENTER = 1, DX_VISE_ALIGN_RIGHT = 2 };   /* VISE_TEXT_ALIGN_* */

static inline const char *dx_vise_err(int s) {
    static const char *const k[] = {"ok", "invalid_arg", "abi_mismatch", "not_supported", "already_registered",
                                    "out_of_memory", "not_found", "unavailable", "internal"};
    return s >= 0 && s <= 8 ? k[s] : "unknown";
}

/* the copy reaches past field f (VISE: "check size >= offsetof(field) + sizeof(field)") and f is set */
#define DX_VISE_HAS(t, f) ((t)->size >= offsetof(dx_vise_ui, f) + sizeof((t)->f) && (t)->f)

#endif
