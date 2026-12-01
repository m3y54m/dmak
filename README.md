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

## Setup, build and flash (mise)

The project is driven by [mise](https://mise.jdx.dev) ([mise.toml](mise.toml)). On
Debian/Ubuntu, `./bin/mise` downloads a pinned mise by itself, so nothing else is needed first:

```sh
./bin/mise trust
./bin/mise bootstrap          # apt packages, ESP-IDF v6.1.1 in ~/esp/esp-idf, ESP32-C3 toolchain
```

(`mise bootstrap --dry-run` previews it. With mise already installed, plain `mise` works too.)

| Task | What it does |
|------|--------------|
| `mise run build` | build both variants |
| `mise run build:mouse` / `build:keyboard` | build one variant |
| `mise run flash:mouse` / `flash:keyboard` | build and flash one variant |
| `mise run monitor:mouse` / `monitor:keyboard` | serial monitor (needs a terminal, `Ctrl+]` exits) |
| `mise run menuconfig:mouse` / `menuconfig:keyboard` | open menuconfig |
| `mise run clean` | remove build dirs and generated sdkconfig files |

The board port defaults to `/dev/ttyACM0`; override it with `ESPPORT=/dev/ttyACM1 mise run flash:mouse`.

Each role has its own build directory and sdkconfig (`build/<role>`, `sdkconfig.<role>`), created
by [scripts/idf.sh](scripts/idf.sh) from `sdkconfig.defaults` + `sdkconfig.defaults.<role>`.
Without mise, source ESP-IDF's `export.sh` and run `scripts/idf.sh mouse flash monitor`.

## Options (menuconfig → DMAK)

| Option                          | Default                                  | Notes |
|---------------------------------|------------------------------------------|-------|
| Simulated device                | Mouse                                    | Mouse or Keyboard |
| Seconds between activity        | 30                                       | 5–3600 |
| Random variation                | ±10 %                                    | keep the worst case below the host idle timeout |
| Pairing passkey                 | `123456`                                 | six digits; change this publicly known default |
| Keyboard usage ID               | `0x6A` (F15)                             | macOS may map F14/F15 to display brightness; use `0x68` (F13) or `0x47` (Scroll Lock) if needed |
| Device name                     | "Bluetooth Mouse" / "Bluetooth Keyboard" | shown when scanning/pairing |
| Manufacturer / HW / FW revision | "Generic" / 1.0 / 1.0.0                  | Device Information Service |
| PnP vendor / product / version  | `0x16C0` / `0x27DB` / `0x0100`           | shared hobby VID; do not use a real vendor's ID |

## Pairing

1. Flash the firmware and let it boot normally. Hold the SuperMini's **BOOT** button
   (GPIO9) for at least one second, then release it. Do not hold BOOT while resetting
   or powering on: that can enter the download bootloader instead.
2. Within 60 seconds, add a Bluetooth device on the host and choose "Bluetooth Mouse"
   / "Bluetooth Keyboard". Enter the six-digit passkey on the host when prompted. The
   default is `123456`; **change it before use**. Only one device can be connected at
   a time; disconnect an existing host before pairing another. The serial monitor
   reports when the pairing window opens and closes.
3. Bonds are stored in NVS. Bonded hosts can reconnect without pressing the button;
   new hosts are rejected outside the pairing window. If a host has forgotten its bond,
   open the pairing window before trying again.
4. Activity starts once the link is encrypted, authenticated and bonded, about one
   interval later. The pairing window closes after a successful pairing or a failed
   attempt; press BOOT again to retry.

Set a custom PIN via menuconfig or as a build parameter, for example:

```sh
DMAK_PAIRING_PIN=004271 ./bin/mise run flash:keyboard
```

The value must contain exactly six decimal digits. The parameter updates the selected
role's `sdkconfig` and persists for subsequent builds; omit it to keep that value.
The PIN is compiled into the firmware and saved in the local `sdkconfig`, so it is not
protected from someone with access to those files or the device's flash. A fixed PIN
is weaker than a fresh randomly generated passkey. Pair in a trusted environment.

Existing unauthenticated bonds from older firmware cannot reconnect: remove the device
from the host and pair again.

The HID characteristics require an encrypted, authenticated link (NimBLE Security
Level 3, as HOGP requires). macOS and iOS ignore input from HID services that are
readable without encryption, so after upgrading from firmware that did not enforce
this, remove the device from the host and pair again. A `sdkconfig.<role>` generated
before this change keeps the old values; run `mise run clean` or set
`CONFIG_BT_NIMBLE_SM_LVL=3` and `CONFIG_BT_NIMBLE_SVC_BAS_BATTERY_LEVEL_NOTIFY=y` in it. Changing the PIN affects new pairings; existing
authenticated bonds can still reconnect without entering the new PIN.

Public identity: no Espressif/ESP/dmak strings are advertised. The factory MAC (Espressif
OUI) is not used; a random static address is generated on first boot and kept in NVS.
Flashing the other role generates a new address and clears bonds, so remove the old device
from the host's Bluetooth list when switching roles.

## Layout

```text
.
├── bin/
│   └── mise                         # pinned mise launcher
├── main/
│   ├── CMakeLists.txt               # includes sources for the selected role
│   ├── Kconfig.projbuild            # DMAK build options
│   ├── dmak_gap.c                   # BLE address, advertising, pairing and connections
│   ├── dmak_gap.h
│   ├── dmak_pairing_policy.h        # pairing and bond policy
│   ├── dmak_role.h                  # shared role interface
│   ├── main.c                       # initialization, HID device and activity task
│   ├── role_keyboard.c              # keyboard report map and activity
│   └── role_mouse.c                 # mouse report map and activity
├── scripts/
│   └── idf.sh                       # runs idf.py with role-specific settings
├── tests/
│   └── pairing_policy.c             # pairing policy tests
├── CMakeLists.txt                   # ESP-IDF project entry point
├── .gitignore
├── LICENSE
├── mise.toml                        # tool bootstrap and project tasks
├── README.md
├── sdkconfig.defaults               # shared ESP-IDF defaults
├── sdkconfig.defaults.keyboard      # keyboard-specific defaults
└── sdkconfig.defaults.mouse         # mouse-specific defaults
```

`build/<role>/` and `sdkconfig.<role>` are generated locally for each role and are
ignored by git.
