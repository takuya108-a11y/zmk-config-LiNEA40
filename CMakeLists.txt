if(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_sources(app PRIVATE config/src/kanten_gatt_status.c)
endif()
