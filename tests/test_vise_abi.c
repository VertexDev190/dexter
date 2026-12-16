/* DEXTER's copies of VISE's layouts (src/dexter_vise.h) against VISE's own headers.
 * Built only when VISE's source is next to the project (third_party_src/vise, see build.cmd): every offset
 * is checked when this file compiles, the run checks the helpers. */
#include <stdio.h>
#include <string.h>
#include <vise/game_ui.hpp>
#include "../src/dexter_vise.h"

/* game UI table, every field DEXTER keeps */
#define UI_SAME(f) _Static_assert(offsetof(vise_gameui_api_v1, f) == offsetof(dx_vise_ui, f), #f " is not where VISE has it");
#define UI_FIELDS(X) X(size) X(version) X(available) X(reserved) X(ctx) X(status) X(notice_show) X(notice_cancel) \
    X(hud_show) X(hud_poll) X(prompt_show) X(prompt_pressed) X(prompt_hide) X(group_show) X(group_poll) X(group_close) \
    X(page_show) X(page_close) X(page_update) X(page_poll) X(phone_app_add) X(phone_app_remove) X(phone_reminder_add) \
    X(phone_message_send) X(phone_feed_post) X(phone_wallpaper_set) X(phone_picture_set) X(pause_row_add) \
    X(pause_row_remove) X(settings_section_add) X(settings_section_remove) X(settings_row_add) X(settings_row_remove) \
    X(settings_row_add_ex) X(settings_row_poll) X(radio_station_add) X(radio_station_remove) X(radio_tile_set) \
    X(picture_load) X(picture_release) X(picture_bind) X(game_atlas) X(texture_set_request) X(texture_set_release) \
    X(phone_is_open) X(phone_screen_rect) X(phone_set_screen_rect) X(phone_contact_add) X(phone_contact_remove) \
    X(phone_contact_poll) X(phone_app_poll) X(mission_flag_get) X(phone_app_add_clone) X(phone_app_lock) \
    X(save_data_get) X(save_data_set) X(phone_label_watch) X(phone_label_show) X(phone_label_rows) \
    X(page_update_buttons) X(text_key) X(text_key_release) X(phone_call_show) X(phone_call_update) X(phone_call_end) \
    X(phone_call_state) X(map_style_add) X(map_style_remove) X(map_sprite_add) X(map_sprite_remove) X(map_row_add) \
    X(map_row_remove) X(phone_home_apps) X(phone_selected_app) X(phone_open_app) X(phone_messages) X(picture_rgba)
UI_FIELDS(UI_SAME)
_Static_assert(sizeof(dx_vise_ui) == offsetof(vise_gameui_api_v1, picture_rgba) + sizeof(void *),
               "DEXTER's table head does not end at picture_rgba");

/* the phone's app record */
#define APP_SAME(f) _Static_assert(offsetof(vise_gameui_phone_app_v1, f) == offsetof(dx_vise_phone_app, f), #f " (phone app)");
APP_SAME(id) APP_SAME(tile_id) APP_SAME(label_hash) APP_SAME(slot) APP_SAME(custom) APP_SAME(locked) APP_SAME(display_name)
_Static_assert(sizeof(dx_vise_phone_app) == sizeof(vise_gameui_phone_app_v1), "phone app record size");

/* the draw table shape (vise.h) */
#define DRAW_SAME(f) _Static_assert(offsetof(vise_draw_api_v1, f) == offsetof(dx_vise_draw, f), #f " (draw api)");
DRAW_SAME(size) DRAW_SAME(ctx) DRAW_SAME(viewport_width) DRAW_SAME(viewport_height) DRAW_SAME(draw_rect)
DRAW_SAME(draw_rect_outline) DRAW_SAME(draw_line) DRAW_SAME(draw_text) DRAW_SAME(measure_text)
_Static_assert(sizeof(dx_vise_draw) == sizeof(vise_draw_api_v1), "draw api size");
_Static_assert(sizeof(dx_vise_str) == sizeof(vise_str_view_t) && offsetof(dx_vise_str, len) == offsetof(vise_str_view_t, len), "str view");
_Static_assert(DX_VISE_ALIGN_LEFT == VISE_TEXT_ALIGN_LEFT && DX_VISE_ALIGN_CENTER == VISE_TEXT_ALIGN_CENTER &&
               DX_VISE_ALIGN_RIGHT == VISE_TEXT_ALIGN_RIGHT, "text align");
_Static_assert(DX_VISE_ERR_UNAVAILABLE == VISE_ERR_UNAVAILABLE && DX_VISE_ERR_NOT_FOUND == VISE_ERR_NOT_FOUND &&
               DX_VISE_ERR_NOT_SUPPORTED == VISE_ERR_NOT_SUPPORTED && DX_VISE_ERR_INTERNAL == VISE_ERR_INTERNAL &&
               DX_VISE_ERR_ABI_MISMATCH == VISE_ERR_ABI_MISMATCH, "status codes differ from vise.h");

static int fails;
#define CHECK(x) do { if (!(x)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static int fake_poll(void *ctx, uint32_t id, uint32_t *out) { (void)ctx; *out = id; return 0; }

int main(void) {
    dx_vise_ui t;
    memset(&t, 0, sizeof t);
    t.phone_app_poll = fake_poll;
    t.size = (uint32_t)sizeof t;
    CHECK(DX_VISE_HAS(&t, phone_app_poll));
    t.size = (uint32_t)offsetof(dx_vise_ui, phone_app_poll);   /* an older, shorter table */
    CHECK(!DX_VISE_HAS(&t, phone_app_poll));
    t.size = (uint32_t)sizeof t;
    CHECK(!DX_VISE_HAS(&t, picture_rgba));                      /* long enough but not set */
    CHECK(!strcmp(dx_vise_err(DX_VISE_ERR_NOT_SUPPORTED), "not_supported"));
    CHECK(!strcmp(dx_vise_err(99), "unknown"));
#define ONE(f) +1
    printf("vise abi: %d game UI fields and the draw table at VISE 0.6.2's offsets"
           " (table head %u bytes: phone_app_add +0x%x, phone_selected_app +0x%x, picture_rgba +0x%x)\n",
           0 UI_FIELDS(ONE), (unsigned)sizeof t, (unsigned)offsetof(dx_vise_ui, phone_app_add),
           (unsigned)offsetof(dx_vise_ui, phone_selected_app), (unsigned)offsetof(dx_vise_ui, picture_rgba));
    if (fails) { printf("vise abi test FAILED (%d)\n", fails); return 1; }
    printf("vise abi test passed\n");
    return 0;
}
