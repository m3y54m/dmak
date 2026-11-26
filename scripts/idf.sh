#!/usr/bin/env bash
# Runs idf.py for one firmware role with its own build dir and sdkconfig.
# Usage: scripts/idf.sh <mouse|keyboard> <idf.py args...>
set -euo pipefail

role="${1:-}"
case "$role" in
    mouse | keyboard) shift ;;
    *)
        echo "usage: $0 <mouse|keyboard> <idf.py args...>" >&2
        exit 64
        ;;
esac

if [[ ${DMAK_PAIRING_PIN+x} && ! "${DMAK_PAIRING_PIN}" =~ ^[0-9]{6}$ ]]; then
    echo "DMAK_PAIRING_PIN must contain exactly six decimal digits" >&2
    exit 64
fi

cd "$(dirname "$0")/.."

export IDF_PATH="${IDF_PATH:-$HOME/esp/esp-idf}"
if [[ ! -f "$IDF_PATH/export.sh" ]]; then
    echo "ESP-IDF not found at $IDF_PATH. Run 'mise bootstrap' first." >&2
    exit 1
fi
# shellcheck disable=SC1091
. "$IDF_PATH/export.sh" > /dev/null

args=(
    -B "build/$role"
    -D "SDKCONFIG=sdkconfig.$role"
    -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.defaults.$role"
)

if [[ ! -f "sdkconfig.$role" ]]; then
    idf.py "${args[@]}" set-target esp32c3
fi

if [[ ${DMAK_PAIRING_PIN+x} ]]; then
    if grep -q '^CONFIG_DMAK_PAIRING_PIN=' "sdkconfig.$role"; then
        sed -i "s/^CONFIG_DMAK_PAIRING_PIN=.*/CONFIG_DMAK_PAIRING_PIN=\"$DMAK_PAIRING_PIN\"/" "sdkconfig.$role"
    else
        printf 'CONFIG_DMAK_PAIRING_PIN="%s"\n' "$DMAK_PAIRING_PIN" >> "sdkconfig.$role"
    fi
fi

exec idf.py "${args[@]}" "$@"
