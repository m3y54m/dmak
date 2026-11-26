#include <assert.h>
#include "../main/dmak_pairing_policy.h"

int main(void)
{
    assert(!dmak_pairing_window_active(0, 0));
    assert(dmak_pairing_window_active(100, 99));
    assert(!dmak_pairing_window_active(100, 100));

    /* A stored bond can reconnect with no open pairing window. */
    assert(dmak_encrypted_peer_allowed(true, true, true, 1, false, false));
    /* New bonds are accepted only before the window expires. */
    assert(dmak_encrypted_peer_allowed(true, true, true, 1, true, true));
    assert(!dmak_encrypted_peer_allowed(true, true, true, 1, true, false));
    /* Encryption, a completed bond and a successful lookup are all required. */
    assert(!dmak_encrypted_peer_allowed(false, true, true, 1, false, false));
    assert(!dmak_encrypted_peer_allowed(true, false, true, 1, false, false));
    assert(!dmak_encrypted_peer_allowed(true, true, false, 1, false, false));
    assert(!dmak_encrypted_peer_allowed(true, true, true, 0, false, false));
    assert(!dmak_encrypted_peer_allowed(true, true, true, -1, false, true));
    return 0;
}
