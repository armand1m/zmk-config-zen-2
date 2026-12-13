/*
 * Layer line for the Corne-ish Zen status screen (left half), replacing the
 * board's own layer widget (CONFIG_CUSTOM_WIDGET_LAYER_STATUS=n).
 *
 * Differences from the board widget:
 * - The layer name is only redrawn once a layer has stayed active for
 *   CONFIG_ZMK_ZEN_LAYER_STATUS_DELAY_MS. Quick momentary layer taps (thumb
 *   SYMBOL/NUMBERS) don't trigger e-ink refreshes, which used to queue up
 *   and delay the battery and connection icons.
 * - The heading above it reads "LAYERS", or "JIGGLER ON" while the mouse
 *   jiggler runs.
 *
 * It also replaces the board's connection icon
 * (CONFIG_CUSTOM_WIDGET_OUTPUT_STATUS=n). The board's icon has no case for
 * "no output" (USB unplugged before Bluetooth has connected), so it kept
 * showing the USB logo. Ours shows the active Bluetooth profile's state
 * then (disconnected or advertising), using the board's own icons.
 *
 * All LVGL calls run on the display work queue.
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdio.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/logging/log.h>
#include <lvgl.h>

#include <zmk/ble.h>
#include <zmk/display.h>
#include <zmk/endpoints.h>
#include <zmk/event_manager.h>
#include <zmk/events/ble_active_profile_changed.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/keymap.h>

#include <zen_status.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

/* Same places as the board widget: heading at bottom -30 (12 px tall),
 * layer name at bottom -5. */
#define SCREEN_WIDTH 80
#define HEADING_HEIGHT 15
#define HEADING_Y_OFS -28
#define LAYER_Y_OFS -5
#define OUTPUT_Y_OFS 41 /* same as the board's connection icon */

LV_IMG_DECLARE(USB_connected);
LV_IMG_DECLARE(bluetooth_disconnected_right);
LV_IMG_DECLARE(bluetooth_connected_1);
LV_IMG_DECLARE(bluetooth_connected_2);
LV_IMG_DECLARE(bluetooth_connected_3);
LV_IMG_DECLARE(bluetooth_connected_4);
LV_IMG_DECLARE(bluetooth_connected_5);
LV_IMG_DECLARE(bluetooth_advertising_1);
LV_IMG_DECLARE(bluetooth_advertising_2);
LV_IMG_DECLARE(bluetooth_advertising_3);
LV_IMG_DECLARE(bluetooth_advertising_4);
LV_IMG_DECLARE(bluetooth_advertising_5);

static const lv_image_dsc_t *const connected_icons[] = {
    &bluetooth_connected_1, &bluetooth_connected_2, &bluetooth_connected_3,
    &bluetooth_connected_4, &bluetooth_connected_5,
};
static const lv_image_dsc_t *const advertising_icons[] = {
    &bluetooth_advertising_1, &bluetooth_advertising_2, &bluetooth_advertising_3,
    &bluetooth_advertising_4, &bluetooth_advertising_5,
};

static lv_obj_t *heading;
static lv_obj_t *layer_label;
static lv_obj_t *output_icon;
static lv_style_t heading_style;
static lv_style_t layer_style;
static atomic_t jiggler_on;

static bool ensure_created(void) {
    if (layer_label != NULL) {
        return true;
    }
    if (!zmk_display_is_initialized()) {
        return false;
    }

    lv_obj_t *screen = lv_screen_active();

    lv_style_init(&heading_style);
    lv_style_set_text_font(&heading_style, &lv_font_montserrat_12);
    lv_style_set_text_align(&heading_style, LV_TEXT_ALIGN_CENTER);
    lv_style_set_text_color(&heading_style, lv_color_black());

    lv_style_init(&layer_style);
    lv_style_set_text_font(&layer_style, &lv_font_montserrat_16);
    lv_style_set_text_align(&layer_style, LV_TEXT_ALIGN_CENTER);

    output_icon = lv_image_create(screen);
    heading = lv_label_create(screen);
    layer_label = lv_label_create(screen);
    if (output_icon == NULL || heading == NULL || layer_label == NULL) {
        LOG_ERR("Not enough LVGL memory for the layer line");
        return false;
    }

    lv_obj_align(output_icon, LV_ALIGN_TOP_MID, 0, OUTPUT_Y_OFS);

    lv_obj_add_style(heading, &heading_style, LV_PART_MAIN);
    lv_label_set_text_static(heading, "LAYERS");
    lv_label_set_long_mode(heading, LV_LABEL_LONG_CLIP);
    lv_obj_set_size(heading, SCREEN_WIDTH, HEADING_HEIGHT);
    lv_obj_align(heading, LV_ALIGN_BOTTOM_MID, 0, HEADING_Y_OFS);

    lv_obj_add_style(layer_label, &layer_style, LV_PART_MAIN);
    lv_label_set_text_static(layer_label, "");
    lv_label_set_long_mode(layer_label, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(layer_label, SCREEN_WIDTH);
    lv_obj_align(layer_label, LV_ALIGN_BOTTOM_MID, 0, LAYER_Y_OFS);

    return true;
}

static void layer_update(struct k_work *work) {
    if (!ensure_created()) {
        return;
    }

    zmk_keymap_layer_index_t index = zmk_keymap_highest_layer_active();
    const char *name = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(index));
    char fallback[8];

    if (name == NULL || name[0] == '\0') {
        snprintf(fallback, sizeof(fallback), "%d", index);
        name = fallback;
    }

    /* Unchanged (e.g. a momentary layer pressed and released): no redraw. */
    if (strcmp(lv_label_get_text(layer_label), name) != 0) {
        lv_label_set_text(layer_label, name);
    }
}

static void heading_update(struct k_work *work) {
    static int shown = -1;
    int on = atomic_get(&jiggler_on) ? 1 : 0;

    if (!ensure_created() || on == shown) {
        return;
    }
    shown = on;

    lv_label_set_text_static(heading, on ? "JIGGLER ON" : "LAYERS");
}

static const lv_image_dsc_t *ble_icon(int profile) {
    if (profile < 0 || profile >= ARRAY_SIZE(connected_icons)) {
        return &bluetooth_disconnected_right;
    }
    if (zmk_ble_active_profile_is_open()) {
        return advertising_icons[profile]; /* not paired yet */
    }
    if (zmk_ble_active_profile_is_connected()) {
        return connected_icons[profile];
    }
    return &bluetooth_disconnected_right;
}

static void output_update(struct k_work *work) {
    if (!ensure_created()) {
        return;
    }

    struct zmk_endpoint_instance ep = zmk_endpoint_get_selected();
    const lv_image_dsc_t *icon;

    switch (ep.transport) {
    case ZMK_TRANSPORT_USB:
        icon = &USB_connected;
        break;
    case ZMK_TRANSPORT_BLE:
        icon = ble_icon(ep.ble.profile_index);
        break;
    default: /* no output ready: show the Bluetooth profile we fall back to */
        icon = ble_icon(zmk_ble_active_profile_index());
        break;
    }

    if (lv_image_get_src(output_icon) != icon) {
        lv_image_set_src(output_icon, icon);
    }
}

static K_WORK_DELAYABLE_DEFINE(layer_work, layer_update);
static K_WORK_DEFINE(output_work, output_update);
static K_WORK_DEFINE(heading_work, heading_update);

void zen_status_set_jiggler(bool on) {
    atomic_set(&jiggler_on, on);
    k_work_submit_to_queue(zmk_display_work_q(), &heading_work);
}

static int layer_listener(const zmk_event_t *eh) {
    /* Restart the timer on every change: only a layer that stays active
     * gets drawn. */
    k_work_reschedule_for_queue(zmk_display_work_q(), &layer_work,
                                K_MSEC(CONFIG_ZMK_ZEN_LAYER_STATUS_DELAY_MS));
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(zen_layer_status, layer_listener);
ZMK_SUBSCRIPTION(zen_layer_status, zmk_layer_state_changed);

static int output_listener(const zmk_event_t *eh) {
    k_work_submit_to_queue(zmk_display_work_q(), &output_work);
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(zen_output_status, output_listener);
ZMK_SUBSCRIPTION(zen_output_status, zmk_endpoint_changed);
/* No endpoint change is raised when the active profile connects or
 * disconnects while it stays selected, so listen to BLE events too. */
ZMK_SUBSCRIPTION(zen_output_status, zmk_ble_active_profile_changed);

/* First draw: wait (on the system queue) until the display is set up. */
static void first_draw(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(first_draw_work, first_draw);

static void first_draw(struct k_work *work) {
    if (!zmk_display_is_initialized()) {
        k_work_schedule(&first_draw_work, K_MSEC(200));
        return;
    }
    k_work_reschedule_for_queue(zmk_display_work_q(), &layer_work, K_NO_WAIT);
    k_work_submit_to_queue(zmk_display_work_q(), &heading_work);
    k_work_submit_to_queue(zmk_display_work_q(), &output_work);
}

static int zen_status_init(void) {
    k_work_schedule(&first_draw_work, K_MSEC(200));
    return 0;
}

SYS_INIT(zen_status_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
