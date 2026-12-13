# Custom behaviors for this config. Mouse reports are only sent from the
# central (left) half, so the behavior is only compiled there.
if ((NOT CONFIG_ZMK_SPLIT) OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_sources_ifdef(CONFIG_ZMK_BEHAVIOR_MOUSE_JIGGLER app PRIVATE src/behaviors/behavior_mouse_jiggler.c)
endif()

# Debug: periodic LVGL memory pool report (both halves).
target_sources_ifdef(CONFIG_ZMK_DISPLAY_HEAP_LOG app PRIVATE src/display_heap_log.c)

# Zen screen: delayed layer line + jiggler heading (left half only).
target_include_directories(app PRIVATE include)
target_sources_ifdef(CONFIG_ZMK_ZEN_LAYER_STATUS app PRIVATE src/zen_status.c)

# Zen e-ink driver with no-flash partial refresh (both halves).
target_sources_ifdef(CONFIG_ZEN_EPD app PRIVATE src/display/zen_epd.c)
