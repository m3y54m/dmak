#pragma once

#include <stdbool.h>
#include "esp_err.h"

/* Called from the NimBLE host task when the link becomes usable (connected
 * and encrypted) or goes away. */
typedef void (*dmak_link_cb_t)(bool ready);

/* Configures pairing/bonding. Call before the NimBLE host task is started. */
void dmak_gap_init(dmak_link_cb_t link_cb);

/* Allow new or replacement bonds for a limited time after physical approval. */
void dmak_gap_open_pairing(void);
void dmak_gap_check_pairing_timeout(void);

/* Sets identity (address, name, appearance, DIS) and starts advertising.
 * Call once the host has synced with the controller. */
esp_err_t dmak_gap_start(void);
