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
if(CONFIG_ZMK_ZEN_LAYER_STATUS)
  # The connection icons, from ZMK's Zen board (no longer built there since
  # the board's own connection widget is off).
  set(ZEN_ICONS ${APPLICATION_SOURCE_DIR}/boards/lowprokb/corneish_zen/widgets/icons)
  target_sources(app PRIVATE
    ${ZEN_ICONS}/USB_connected.c
    ${ZEN_ICONS}/bluetooth_disconnected_right.c
    ${ZEN_ICONS}/bluetooth_connected_1.c ${ZEN_ICONS}/bluetooth_connected_2.c
    ${ZEN_ICONS}/bluetooth_connected_3.c ${ZEN_ICONS}/bluetooth_connected_4.c
    ${ZEN_ICONS}/bluetooth_connected_5.c
    ${ZEN_ICONS}/bluetooth_advertising_1.c ${ZEN_ICONS}/bluetooth_advertising_2.c
    ${ZEN_ICONS}/bluetooth_advertising_3.c ${ZEN_ICONS}/bluetooth_advertising_4.c
    ${ZEN_ICONS}/bluetooth_advertising_5.c)
endif()

# Zen e-ink driver with no-flash partial refresh (both halves).
target_sources_ifdef(CONFIG_ZEN_EPD app PRIVATE src/display/zen_epd.c)
