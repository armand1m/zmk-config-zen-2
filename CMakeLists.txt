# Custom behaviors for this config. Mouse reports are only sent from the
# central (left) half, so the behavior is only compiled there.
if ((NOT CONFIG_ZMK_SPLIT) OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_sources_ifdef(CONFIG_ZMK_BEHAVIOR_MOUSE_JIGGLER app PRIVATE src/behaviors/behavior_mouse_jiggler.c)
endif()
