#!/bin/bash
# The six TB710FU controls are now part of OPDTouchControl.
set -euo pipefail
suite="$(cd "$(dirname "$0")/../tb710fu-touch-suite/OPDTouchControl" && pwd)"
if [[ $# == 0 ]]; then
    out="$(mktemp -d "$HOME/Library/Caches/tb710fu-ui.XXXXXXXX")"
    bash "$suite/build_and_install.sh" "$out"
else
    out="$1"
fi
exec bash "$suite/install.sh" "$out/OPDTouchControl.app"
