set(srcs "main.c" "dmak_gap.c")

if(DEFINED CONFIG_DMAK_PAIRING_PIN AND NOT CONFIG_DMAK_PAIRING_PIN MATCHES "^[0-9][0-9][0-9][0-9][0-9][0-9]$")
    message(FATAL_ERROR "DMAK_PAIRING_PIN must contain exactly six decimal digits")
endif()

if(CONFIG_DMAK_ROLE_MOUSE)
    list(APPEND srcs "role_mouse.c")
elseif(CONFIG_DMAK_ROLE_KEYBOARD)
    list(APPEND srcs "role_keyboard.c")
endif()

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "."
                       REQUIRES esp_hid bt
                       PRIV_REQUIRES nvs_flash esp_driver_gpio esp_timer)
