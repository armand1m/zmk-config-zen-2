/*
 * Mouse jiggler behavior: each press toggles it. While active it moves the
 * pointer `distance` pixels right and, 50 ms later, back left, repeating every
 * `interval-ms`. The cursor ends where it started.
 *
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT zmk_behavior_mouse_jiggler

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <drivers/behavior.h>
#include <zephyr/logging/log.h>

#include <zmk/behavior.h>
#include <zmk/hid.h>
#include <zmk/endpoints.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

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

static void send_move(int16_t x) {
    zmk_hid_mouse_movement_set(x, 0);
    zmk_endpoints_send_mouse_report();
    zmk_hid_mouse_movement_set(0, 0);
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
        send_move(-config->distance);
        data->moved_out = false;
        k_work_schedule(&data->work, K_MSEC(config->interval_ms));
    } else {
        send_move(config->distance);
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
    } else {
        LOG_INF("Mouse jiggler off");
        k_work_cancel_delayable(&data->work);
        if (data->moved_out) {
            send_move(-config->distance);
            data->moved_out = false;
        }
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
