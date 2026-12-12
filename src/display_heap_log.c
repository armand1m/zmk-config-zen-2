/*
 * Debug aid: every 10 s, log how much of the LVGL (display) memory pool is in
 * use. Enable with CONFIG_ZMK_DISPLAY_HEAP_LOG=y and USB logging; see README.
 *
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/mem_stats.h>
#include <lvgl_mem.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

static void heap_log(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(heap_log_work, heap_log);

static void heap_log(struct k_work *work) {
    struct sys_memory_stats stats;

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
