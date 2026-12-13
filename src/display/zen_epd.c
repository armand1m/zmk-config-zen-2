/*
 * E-ink driver for the Corne-ish Zen's 80x128 panel (Good Display
 * GDEW0102T4, IL0323 / UC8175 controller), replacing ZMK's il0323 driver.
 *
 * ZMK's driver refreshes with the controller's built-in (OTP) waveform,
 * which flashes the updated area black/white several times. This driver
 * normally uses a register waveform that only drives pixels that changed
 * (no flashing), and does a flashing full refresh only:
 *   - for the first image after boot,
 *   - every CONFIG_ZEN_EPD_FULL_REFRESH_EVERY partial refreshes,
 *   - when the keyboard goes idle (CONFIG_ZEN_EPD_FULL_REFRESH_ON_IDLE),
 * to clear the ghosting that partial refreshes leave behind.
 *
 * The partial waveform, PLL and VCOM values come from Good Display's
 * GDEW0102T4 demo code, as used by the GxEPD2 library (GxEPD2_102).
 * Power settings are the board's, unchanged from ZMK's driver.
 *
 * A full copy of what is on the panel ("shown") is kept so the controller
 * gets the correct old image; the differential waveform depends on it.
 *
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT zmk_zen_epd

#include <string.h>
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/logging/log.h>

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/activity_state_changed.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#define WIDTH DT_INST_PROP(0, width)
#define HEIGHT DT_INST_PROP(0, height)
#define ROW_BYTES (WIDTH / 8)
#define FRAME_BYTES (ROW_BYTES * HEIGHT)

/* Commands (IL0323 / UC8175) */
#define CMD_PSR 0x00
#define CMD_PWR 0x01
#define CMD_PON 0x04
#define CMD_DTM1 0x10
#define CMD_DRF 0x12
#define CMD_DTM2 0x13
#define CMD_AUTO 0x17
#define CMD_LUT_W 0x23
#define CMD_LUT_B 0x24
#define CMD_PLL 0x30
#define CMD_CDI 0x50
#define CMD_TCON 0x60
#define CMD_TRES 0x61
#define CMD_VDCS 0x82

/* PSR: 80x128, scan up, shift right, booster on, no soft reset; LUT from OTP
 * (full refresh) or from registers (partial refresh). */
#define PSR_OTP 0x4F
#define PSR_REG 0x6F
#define AUTO_PON_DRF_POF 0xA5

#define RESET_DELAY_MS 10
#define PON_DELAY_MS 100

static const uint8_t lut_w_partial[42] = {
    0x60, 0x01, 0x01, 0x00, 0x00, 0x01, /* */
    0x80, 0x0f, 0x00, 0x00, 0x00, 0x01, /* */
};

static const uint8_t lut_b_partial[42] = {
    0x90, 0x01, 0x01, 0x00, 0x00, 0x01, /* */
    0x40, 0x0f, 0x00, 0x00, 0x00, 0x01, /* */
};

struct zen_epd_cfg {
    struct spi_dt_spec spi;
    struct gpio_dt_spec reset;
    struct gpio_dt_spec dc;
    struct gpio_dt_spec busy;
};

static const uint8_t pwr[] = DT_INST_PROP(0, pwr);

enum mode { MODE_NONE, MODE_FULL, MODE_PARTIAL };

static uint8_t frame[FRAME_BYTES]; /* latest image from LVGL */
static uint8_t shown[FRAME_BYTES]; /* image currently on the panel */
static bool blanking = true;       /* LVGL is mid-frame: don't refresh yet */
static bool dirty;                 /* frame changed since the last refresh */
static bool first_refresh_done;
static enum mode mode = MODE_NONE;
static uint32_t partials_since_full;

static int write_cmd(const struct zen_epd_cfg *cfg, uint8_t cmd, const uint8_t *data,
                     size_t len) {
    struct spi_buf buf = {.buf = &cmd, .len = 1};
    struct spi_buf_set set = {.buffers = &buf, .count = 1};

    gpio_pin_set_dt(&cfg->dc, 1);
    if (spi_write_dt(&cfg->spi, &set)) {
        return -EIO;
    }
    if (data != NULL && len > 0) {
        buf.buf = (void *)data;
        buf.len = len;
        gpio_pin_set_dt(&cfg->dc, 0);
        if (spi_write_dt(&cfg->spi, &set)) {
            return -EIO;
        }
    }
    return 0;
}

static int write_byte(const struct zen_epd_cfg *cfg, uint8_t cmd, uint8_t value) {
    return write_cmd(cfg, cmd, &value, 1);
}

/* Longest we wait for the panel to report "done". A full refresh takes
 * about 3.5 s, a partial one about 1.2 s. */
#define BUSY_TIMEOUT_MS 6000

static bool panel_stuck; /* last wait timed out: reset before the next use */

static int busy_wait(const struct zen_epd_cfg *cfg, const char *what) {
    int64_t start = k_uptime_get();

    while (gpio_pin_get_dt(&cfg->busy) > 0) {
        if (k_uptime_get() - start > BUSY_TIMEOUT_MS) {
            LOG_ERR("Panel still busy after %d ms (%s); will reset it", BUSY_TIMEOUT_MS, what);
            panel_stuck = true;
            mode = MODE_NONE;
            return -ETIMEDOUT;
        }
        k_msleep(1);
    }
    return 0;
}

/* Reset and configure the controller for full (OTP) or partial (register
 * LUT) refreshes. */
static int controller_init(const struct device *dev, enum mode new_mode) {
    const struct zen_epd_cfg *cfg = dev->config;
    const bool partial = new_mode == MODE_PARTIAL;
    const uint8_t tres[] = {WIDTH, HEIGHT};
    uint8_t cdi = DT_INST_PROP(0, cdi);
    int err = 0;

    gpio_pin_set_dt(&cfg->reset, 1);
    k_msleep(RESET_DELAY_MS);
    gpio_pin_set_dt(&cfg->reset, 0);
    k_msleep(RESET_DELAY_MS);
    panel_stuck = false;
    if (busy_wait(cfg, "reset")) {
        return -EIO;
    }

    err |= write_cmd(cfg, CMD_PWR, pwr, sizeof(pwr));
    err |= write_cmd(cfg, CMD_PON, NULL, 0);
    k_msleep(PON_DELAY_MS);
    if (busy_wait(cfg, "power on")) {
        return -EIO;
    }

    err |= write_byte(cfg, CMD_PSR, partial ? PSR_REG : PSR_OTP);
    err |= write_cmd(cfg, CMD_TRES, tres, sizeof(tres));
    if (partial) {
        /* Default 0xF2: the board's 0xD2 (same border and interval) with
         * the data bits set as in Good Display's partial-refresh demo. */
        cdi = CONFIG_ZEN_EPD_PARTIAL_CDI;
    }
    err |= write_byte(cfg, CMD_CDI, cdi);
    err |= write_byte(cfg, CMD_TCON, DT_INST_PROP(0, tcon));
    if (partial) {
        err |= write_byte(cfg, CMD_PLL, CONFIG_ZEN_EPD_PARTIAL_PLL);
        err |= write_byte(cfg, CMD_VDCS, 0x00);
        err |= write_cmd(cfg, CMD_LUT_W, lut_w_partial, sizeof(lut_w_partial));
        err |= write_cmd(cfg, CMD_LUT_B, lut_b_partial, sizeof(lut_b_partial));
    }
    /* Each refresh powers the panel on, refreshes, and powers it off. */
    err |= write_byte(cfg, CMD_AUTO, AUTO_PON_DRF_POF);

    if (err) {
        LOG_ERR("Controller init failed");
        mode = MODE_NONE;
        return -EIO;
    }
    mode = new_mode;
    return 0;
}

static int refresh(const struct device *dev, bool force_full) {
    const struct zen_epd_cfg *cfg = dev->config;
    bool full = force_full || !first_refresh_done || !IS_ENABLED(CONFIG_ZEN_EPD_PARTIAL) ||
                (CONFIG_ZEN_EPD_FULL_REFRESH_EVERY > 0 &&
                 partials_since_full >= CONFIG_ZEN_EPD_FULL_REFRESH_EVERY);

    if (panel_stuck) {
        full = true;
    }
    dirty = false;
    if (!full && memcmp(frame, shown, FRAME_BYTES) == 0) {
        return 0; /* nothing changed on screen */
    }

    enum mode want = full ? MODE_FULL : MODE_PARTIAL;
    if ((mode != want || panel_stuck) && controller_init(dev, want)) {
        dirty = true; /* try again on the next update */
        return -EIO;
    }

    int64_t start = k_uptime_get();

    if (busy_wait(cfg, "before refresh")) {
        dirty = true;
        return -EIO;
    }
    if (write_cmd(cfg, CMD_DTM1, first_refresh_done ? shown : frame, FRAME_BYTES) ||
        write_cmd(cfg, CMD_DTM2, frame, FRAME_BYTES) || write_cmd(cfg, CMD_DRF, NULL, 0)) {
        LOG_ERR("Refresh failed");
        mode = MODE_NONE; /* re-init next time */
        return -EIO;
    }
    k_msleep(1);
    if (busy_wait(cfg, full ? "full refresh" : "partial refresh")) {
        dirty = true;
        return -EIO;
    }

    memcpy(shown, frame, FRAME_BYTES);
    first_refresh_done = true;
    partials_since_full = full ? 0 : partials_since_full + 1;
    LOG_INF("%s refresh: %d ms", full ? "Full" : "Partial", (int)(k_uptime_get() - start));
    return 0;
}

static int zen_epd_write(const struct device *dev, const uint16_t x, const uint16_t y,
                         const struct display_buffer_descriptor *desc, const void *buf) {
    const uint8_t *src = buf;
    const size_t row_len = desc->width / 8;
    const size_t src_pitch = desc->pitch / 8;

    if ((x % 8) || (desc->width % 8) || x + desc->width > WIDTH || y + desc->height > HEIGHT) {
        LOG_ERR("Bad area x %u y %u w %u h %u", x, y, desc->width, desc->height);
        return -EINVAL;
    }

    for (uint16_t row = 0; row < desc->height; row++) {
        uint8_t *dst = &frame[(y + row) * ROW_BYTES + x / 8];
        const uint8_t *s = &src[row * src_pitch];

        if (memcmp(dst, s, row_len) != 0) {
            memcpy(dst, s, row_len);
            dirty = true;
        }
    }

    /* Single-area frames arrive without blanking: refresh right away.
     * Multi-area frames are refreshed once, in blanking_off. */
    if (!blanking && !desc->frame_incomplete && dirty) {
        return refresh(dev, false);
    }
    return 0;
}

static int zen_epd_blanking_off(const struct device *dev) {
    blanking = false;
    if (dirty) {
        return refresh(dev, false);
    }
    return 0;
}

static int zen_epd_blanking_on(const struct device *dev) {
    blanking = true;
    return 0;
}

static int zen_epd_read(const struct device *dev, const uint16_t x, const uint16_t y,
                        const struct display_buffer_descriptor *desc, void *buf) {
    return -ENOTSUP;
}

static void *zen_epd_get_framebuffer(const struct device *dev) { return NULL; }

static int zen_epd_set_brightness(const struct device *dev, const uint8_t brightness) {
    return -ENOTSUP;
}

static int zen_epd_set_contrast(const struct device *dev, uint8_t contrast) { return -ENOTSUP; }

static void zen_epd_get_capabilities(const struct device *dev,
                                     struct display_capabilities *caps) {
    memset(caps, 0, sizeof(*caps));
    caps->x_resolution = WIDTH;
    caps->y_resolution = HEIGHT;
    caps->supported_pixel_formats = PIXEL_FORMAT_MONO10;
    caps->current_pixel_format = PIXEL_FORMAT_MONO10;
    caps->screen_info = SCREEN_INFO_MONO_MSB_FIRST | SCREEN_INFO_EPD;
}

static int zen_epd_set_pixel_format(const struct device *dev,
                                    const enum display_pixel_format pf) {
    return pf == PIXEL_FORMAT_MONO10 ? 0 : -ENOTSUP;
}

static int zen_epd_set_orientation(const struct device *dev,
                                   const enum display_orientation orientation) {
    return -ENOTSUP;
}

#if IS_ENABLED(CONFIG_ZEN_EPD_FULL_REFRESH_ON_IDLE)
/* Clean up ghosting while nobody is typing. Runs on the display queue, like
 * every other call into this driver. */
static void idle_refresh(struct k_work *work) {
    if (first_refresh_done && partials_since_full > 0 && !blanking) {
        refresh(DEVICE_DT_INST_GET(0), true);
    }
}

static K_WORK_DEFINE(idle_refresh_work, idle_refresh);

static int activity_listener(const zmk_event_t *eh) {
    const struct zmk_activity_state_changed *ev = as_zmk_activity_state_changed(eh);

    if (ev != NULL && ev->state != ZMK_ACTIVITY_ACTIVE) {
        k_work_submit_to_queue(zmk_display_work_q(), &idle_refresh_work);
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(zen_epd, activity_listener);
ZMK_SUBSCRIPTION(zen_epd, zmk_activity_state_changed);
#endif

static int zen_epd_init(const struct device *dev) {
    const struct zen_epd_cfg *cfg = dev->config;

    if (!spi_is_ready_dt(&cfg->spi) || !gpio_is_ready_dt(&cfg->reset) ||
        !gpio_is_ready_dt(&cfg->dc) || !gpio_is_ready_dt(&cfg->busy)) {
        LOG_ERR("SPI or GPIO not ready");
        return -ENODEV;
    }
    gpio_pin_configure_dt(&cfg->reset, GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&cfg->dc, GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&cfg->busy, GPIO_INPUT);

    return controller_init(dev, MODE_FULL);
}

static const struct zen_epd_cfg zen_epd_config = {
    .spi = SPI_DT_SPEC_INST_GET(0, SPI_OP_MODE_MASTER | SPI_WORD_SET(8), 0),
    .reset = GPIO_DT_SPEC_INST_GET(0, reset_gpios),
    .dc = GPIO_DT_SPEC_INST_GET(0, dc_gpios),
    .busy = GPIO_DT_SPEC_INST_GET(0, busy_gpios),
};

static const struct display_driver_api zen_epd_api = {
    .blanking_on = zen_epd_blanking_on,
    .blanking_off = zen_epd_blanking_off,
    .write = zen_epd_write,
    .read = zen_epd_read,
    .get_framebuffer = zen_epd_get_framebuffer,
    .set_brightness = zen_epd_set_brightness,
    .set_contrast = zen_epd_set_contrast,
    .get_capabilities = zen_epd_get_capabilities,
    .set_pixel_format = zen_epd_set_pixel_format,
    .set_orientation = zen_epd_set_orientation,
};

DEVICE_DT_INST_DEFINE(0, zen_epd_init, NULL, NULL, &zen_epd_config, POST_KERNEL,
                      CONFIG_APPLICATION_INIT_PRIORITY, &zen_epd_api);
