set(srcs "main.c" "dmak_gap.c")

if(CONFIG_DMAK_ROLE_MOUSE)
    list(APPEND srcs "role_mouse.c")
elseif(CONFIG_DMAK_ROLE_KEYBOARD)
    list(APPEND srcs "role_keyboard.c")
endif()

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "."
                       REQUIRES esp_hid bt
                       PRIV_REQUIRES nvs_flash esp_driver_gpio esp_timer)
