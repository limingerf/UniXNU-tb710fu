#!/usr/bin/env bash
set -euo pipefail

: "${UNIXNU_ROOT:?set UNIXNU_ROOT to the UniXNU checkout}"
: "${UNIXNU_DEVICE:?set UNIXNU_DEVICE to the persistent device checkout}"
: "${UNIXNU_OUT:?set UNIXNU_OUT to the persistent output root}"
JOBS="${UNIXNU_JOBS:-2}"
LOG_DIR="${UNIXNU_LOG_DIR:-$UNIXNU_OUT/logs}"
PYTHON="${UNIXNU_PYTHON:-python3}"

for toolchain_bin in "${UNIXNU_TOOLCHAIN_BIN:-}" /opt/homebrew/bin /usr/local/bin; do
  if [ -n "$toolchain_bin" ] && [ -x "$toolchain_bin/cmake" ]; then
    PATH="$toolchain_bin:$PATH"
    export PATH
    break
  fi
done
command -v cmake >/dev/null 2>&1 || { echo "cmake is required in PATH" >&2; exit 2; }

case "$JOBS" in
  ''|*[!0-9]*) echo "UNIXNU_JOBS must be a positive integer" >&2; exit 2 ;;
  0) echo "UNIXNU_JOBS must be a positive integer" >&2; exit 2 ;;
esac

mkdir -p "$LOG_DIR"
LOCK="$LOG_DIR/kernel-build.lock"
if ! mkdir "$LOCK" 2>/dev/null; then
  echo "another local kernel build is active: $LOCK" >&2
  exit 3
fi

monitor_pid=""
cleanup() {
  if [ -n "$monitor_pid" ]; then
    kill "$monitor_pid" 2>/dev/null || true
  fi
  rmdir "$LOCK" 2>/dev/null || true
}
trap cleanup EXIT

STAMP="$(date -u +%Y%m%dT%H%M%SZ)"
LOG="$LOG_DIR/kernel-$STAMP.log"
MONITOR="$LOG_DIR/kernel-$STAMP.monitor"
EXIT_FILE="$LOG_DIR/kernel-$STAMP.exit"

(
  while [ ! -f "$EXIT_FILE" ]; do
    printf '%s ' "$(date -u +%FT%TZ)" >> "$MONITOR"
    /usr/sbin/sysctl -n kern.memorystatus_available_pages kern.memorystatus_vm_pressure_level vm.memory_pressure | tr '\n' ' ' >> "$MONITOR" 2>&1 || true
    printf '\n' >> "$MONITOR"
    sleep 10
  done
) &
monitor_pid=$!

set +e
"$PYTHON" "$UNIXNU_ROOT/unixnu" build kernel \
  -D "$UNIXNU_DEVICE" --out "$UNIXNU_OUT" --local "$UNIXNU_DEVICE" \
  -j "$JOBS" "$@" > "$LOG" 2>&1
rc=$?
set -e

printf '%s\n' "$rc" > "$EXIT_FILE"
printf 'exit=%s\nlog=%s\nmonitor=%s\n' "$rc" "$LOG" "$MONITOR"
exit "$rc"
