/*
 * Mouse jiggler behavior: each press toggles it. While active it moves the
 * pointer `distance` pixels right and, 50 ms later, back left, repeating every
 * `interval-ms`. The cursor ends where it started.
 *
 * Movement is reported through Zephyr's input subsystem (the behavior is its
 * own input device, picked up by a zmk,input-listener in the keymap). ZMK
 * counts input events as activity, so the keyboard does not go to sleep while
 * the jiggler is on.
 *
 * With a display (Corne-ish Zen), a "JIGGLER ON" badge is drawn over the
 * "LAYERS" heading of the status screen while the jiggler runs.
 *
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT zmk_behavior_mouse_jiggler

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <drivers/behavior.h>
#include <zephyr/logging/log.h>

#include <zephyr/input/input.h>
#include <zephyr/dt-bindings/input/input-event-codes.h>

#include <zmk/behavior.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#if IS_ENABLED(CONFIG_ZMK_MOUSE_JIGGLER_DISPLAY_INDICATOR)
#include <lvgl.h>
#include <zmk/display.h>

/* Height and position chosen to cover the 78x12 "LAYERS" heading image that
 * the Zen status screen draws at LV_ALIGN_BOTTOM_MID, y -30. */
#define BADGE_HEIGHT 15
#define BADGE_Y_OFS -28

static lv_obj_t *badge;
static lv_style_t badge_style; /* static, so it costs no LVGL heap */
static atomic_t badge_wanted;

/* Runs on the display work queue: LVGL must only be used from there. */
static void badge_update(struct k_work *work) {
    if (!zmk_display_is_initialized()) {
        return;
    }
    if (badge == NULL) {
        lv_style_init(&badge_style);
        lv_style_set_bg_color(&badge_style, lv_color_black());
        lv_style_set_bg_opa(&badge_style, LV_OPA_COVER);
        lv_style_set_text_color(&badge_style, lv_color_white());
        lv_style_set_text_font(&badge_style, &lv_font_montserrat_12);
        lv_style_set_text_align(&badge_style, LV_TEXT_ALIGN_CENTER);

        badge = lv_label_create(lv_screen_active());
        if (badge == NULL) {
            LOG_WRN("Not enough LVGL memory for the jiggler badge");
            return;
        }
        lv_obj_add_style(badge, &badge_style, LV_PART_MAIN);
        lv_label_set_text_static(badge, "JIGGLER ON");
        lv_label_set_long_mode(badge, LV_LABEL_LONG_CLIP);
        lv_obj_set_size(badge, 80, BADGE_HEIGHT);
        lv_obj_align(badge, LV_ALIGN_BOTTOM_MID, 0, BADGE_Y_OFS);
    }
    if (atomic_get(&badge_wanted)) {
        lv_obj_remove_flag(badge, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(badge, LV_OBJ_FLAG_HIDDEN);
    }
}

static K_WORK_DEFINE(badge_work, badge_update);

static void show_badge(bool on) {
    atomic_set(&badge_wanted, on);
    k_work_submit_to_queue(zmk_display_work_q(), &badge_work);
}
#else
static void show_badge(bool on) {}
#endif

#define RETURN_DELAY_MS 50

struct behavior_mouse_jiggler_config {
    uint32_t interval_ms;
    int16_t distance;
};

struct behavior_mouse_jiggler_data {
    const struct device *dev;
    struct k_work_delayable work;
    bool active;
    bool moved_out; /* pointer is currently displaced and must move back */
};

static void send_move(const struct device *dev, int16_t x) {
    input_report_rel(dev, INPUT_REL_X, x, true, K_FOREVER);
}

static void jiggle_work_handler(struct k_work *work) {
    struct k_work_delayable *dwork = k_work_delayable_from_work(work);
    struct behavior_mouse_jiggler_data *data =
        CONTAINER_OF(dwork, struct behavior_mouse_jiggler_data, work);
    const struct behavior_mouse_jiggler_config *config = data->dev->config;

    if (!data->active) {
        return;
    }

    if (data->moved_out) {
        send_move(data->dev, -config->distance);
        data->moved_out = false;
        k_work_schedule(&data->work, K_MSEC(config->interval_ms));
    } else {
        send_move(data->dev, config->distance);
        data->moved_out = true;
        k_work_schedule(&data->work, K_MSEC(RETURN_DELAY_MS));
    }
}

static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
                                     struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    struct behavior_mouse_jiggler_data *data = dev->data;
    const struct behavior_mouse_jiggler_config *config = dev->config;

    data->active = !data->active;

    if (data->active) {
        LOG_INF("Mouse jiggler on (every %d ms)", config->interval_ms);
        data->moved_out = false;
        k_work_schedule(&data->work, K_NO_WAIT);
        show_badge(true);
    } else {
        LOG_INF("Mouse jiggler off");
        k_work_cancel_delayable(&data->work);
        if (data->moved_out) {
            send_move(dev, -config->distance);
            data->moved_out = false;
        }
        show_badge(false);
    }

    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
                                      struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static int behavior_mouse_jiggler_init(const struct device *dev) {
    struct behavior_mouse_jiggler_data *data = dev->data;

    data->dev = dev;
    k_work_init_delayable(&data->work, jiggle_work_handler);
    return 0;
}

static const struct behavior_driver_api behavior_mouse_jiggler_driver_api = {
    .binding_pressed = on_keymap_binding_pressed,
    .binding_released = on_keymap_binding_released,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif
};

#define MJIG_INST(n)                                                                               \
    static const struct behavior_mouse_jiggler_config mjig_config_##n = {                          \
        .interval_ms = DT_INST_PROP(n, interval_ms),                                               \
        .distance = DT_INST_PROP(n, distance),                                                     \
    };                                                                                             \
    static struct behavior_mouse_jiggler_data mjig_data_##n = {};                                  \
    BEHAVIOR_DT_INST_DEFINE(n, behavior_mouse_jiggler_init, NULL, &mjig_data_##n,                  \
                            &mjig_config_##n, POST_KERNEL,                                         \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,                                   \
                            &behavior_mouse_jiggler_driver_api);

DT_INST_FOREACH_STATUS_OKAY(MJIG_INST)
