# dmak – Dummy Mouse and Keyboard

ESP32-C3 firmware that pretends to be an ordinary Bluetooth LE mouse **or** keyboard and
produces a tiny bit of input every ~30 s, so the host never goes idle (no screensaver,
no screen lock). Built with ESP-IDF v6.1.1 and the NimBLE host (HID over GATT).

Which device it simulates is a **build-time choice**; only the selected role is compiled in.

| Role     | What it does every interval                      | Advertised as                             |
|----------|--------------------------------------------------|-------------------------------------------|
| Mouse    | moves the pointer +1 px, then −1 px (net zero)   | "Bluetooth Mouse", appearance `0x03C2`    |
| Keyboard | taps F15 (configurable), nothing visible happens | "Bluetooth Keyboard", appearance `0x03C1` |

Only use this on machines where you are allowed to keep the session unlocked.

## Build and flash

Needs ESP-IDF v6.1.1 (`. ~/esp/esp-idf/export.sh`). Each role uses its own build directory
and sdkconfig so both can coexist:

```sh
# Mouse
idf.py -B build_mouse -D SDKCONFIG=sdkconfig.mouse \
  -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.defaults.mouse" set-target esp32c3
idf.py -B build_mouse -D SDKCONFIG=sdkconfig.mouse -p /dev/ttyACM0 flash monitor

# Keyboard
idf.py -B build_keyboard -D SDKCONFIG=sdkconfig.keyboard \
  -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.defaults.keyboard" set-target esp32c3
idf.py -B build_keyboard -D SDKCONFIG=sdkconfig.keyboard -p /dev/ttyACM0 flash monitor
```

`set-target` is only needed the first time for each build directory. Alternatively, run
`idf.py menuconfig` and pick the role under **DMAK (Dummy Mouse And Keyboard)**.

## Options (menuconfig → DMAK)

| Option                          | Default                                  | Notes |
|---------------------------------|------------------------------------------|-------|
| Simulated device                | Mouse                                    | Mouse or Keyboard |
| Seconds between activity        | 30                                       | 5–3600 |
| Random variation                | ±10 %                                    | keep the worst case below the host idle timeout |
| Keyboard usage ID               | `0x6A` (F15)                             | macOS may map F14/F15 to display brightness; use `0x68` (F13) or `0x47` (Scroll Lock) if needed |
| Device name                     | "Bluetooth Mouse" / "Bluetooth Keyboard" | shown when scanning/pairing |
| Manufacturer / HW / FW revision | "Generic" / 1.0 / 1.0.0                  | Device Information Service |
| PnP vendor / product / version  | `0x16C0` / `0x27DB` / `0x0100`           | shared hobby VID; do not use a real vendor's ID |

## Pairing

1. Flash the firmware; it starts advertising immediately.
2. On the host add a Bluetooth device and choose "Bluetooth Mouse" / "Bluetooth Keyboard"
   ("Just Works", no PIN). Bonds are stored in NVS, so it reconnects by itself after a
   reboot or sleep.
3. Activity starts once the link is encrypted, about one interval later.

Public identity: no Espressif/ESP/dmak strings are advertised. The factory MAC (Espressif
OUI) is not used; a random static address is generated on first boot and kept in NVS.
Flashing the other role generates a new address and clears bonds, so remove the old device
from the host's Bluetooth list when switching roles.

## Layout

- [main/main.c](main/main.c) – init, HID device, activity task (interval + jitter)
- [main/dmak_gap.c](main/dmak_gap.c) – address, advertising, pairing/bonding, connection handling
- [main/role_mouse.c](main/role_mouse.c), [main/role_keyboard.c](main/role_keyboard.c) – report map and one burst of input
- [main/Kconfig.projbuild](main/Kconfig.projbuild) – build options
