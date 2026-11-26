#pragma once

#include <stdbool.h>
#include <stdint.h>

static inline bool dmak_pairing_window_active(int64_t until, int64_t now)
{
    return until != 0 && now < until;
}

static inline bool dmak_encrypted_peer_allowed(bool encrypted, bool authenticated, bool bonded,
                                               int stored_bond, bool pending,
                                               bool pairing_open)
{
    return encrypted && authenticated && bonded && stored_bond == 1 && (!pending || pairing_open);
}
