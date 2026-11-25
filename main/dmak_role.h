#pragma once

#include <stdint.h>
#include "esp_hidd.h"

/* One implementation of this is compiled in, selected by CONFIG_DMAK_ROLE_*. */
typedef struct {
    const uint8_t *report_map;
    uint16_t report_map_len;
    uint16_t appearance;
    /* Sends one burst of fake input. Blocks for a few tens of ms. */
    void (*activity)(esp_hidd_dev_t *dev);
} dmak_role_t;

extern const dmak_role_t dmak_role;
