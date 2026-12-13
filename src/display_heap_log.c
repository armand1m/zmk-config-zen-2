/*
 * Debug aid: every 10 s, log how much of the LVGL (display) memory pool is in
 * use, and whether the display work queue is still running (a stuck queue
 * freezes the screen). Enable with CONFIG_ZMK_DISPLAY_HEAP_LOG=y and USB
 * logging; see README.
 *
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/mem_stats.h>
#include <lvgl_mem.h>
#include <zmk/display.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

static void heap_log(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(heap_log_work, heap_log);

static atomic_t ping_pending;
static int64_t ping_sent_at;

static void ping(struct k_work *work) { atomic_set(&ping_pending, 0); }
static K_WORK_DEFINE(ping_work, ping);

static void heap_log(struct k_work *work) {
    struct sys_memory_stats stats;

    if (atomic_get(&ping_pending)) {
        LOG_WRN("Display queue blocked for %d s",
                (int)((k_uptime_get() - ping_sent_at) / 1000));
    } else {
        atomic_set(&ping_pending, 1);
        ping_sent_at = k_uptime_get();
        k_work_submit_to_queue(zmk_display_work_q(), &ping_work);
    }

    lvgl_heap_stats(&stats);
    LOG_WRN("LVGL heap: %zu used, %zu free, %zu peak (pool %d)", stats.allocated_bytes,
            stats.free_bytes, stats.max_allocated_bytes, CONFIG_LV_Z_MEM_POOL_SIZE);
    k_work_schedule(&heap_log_work, K_SECONDS(10));
}

static int heap_log_init(void) {
    k_work_schedule(&heap_log_work, K_SECONDS(10));
    return 0;
}

SYS_INIT(heap_log_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
