#!/bin/bash
# Runs build.sh logging output to /var/tmp/pardusm-build.log and appends exit code.
# Usage: ./scripts/build-background.sh [--detach] [device]
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
LOG_FILE=/var/tmp/pardusm-build.log

if [ "${1:-}" = "--detach" ] || [ "${1:-}" = "--ayrik" ]; then
    shift
    sudo -v || exit 1
    rm -f "$LOG_FILE" 2>/dev/null || sudo rm -f "$LOG_FILE"
    if [ -d /run/systemd/system ] && command -v systemd-run >/dev/null; then
        mapfile -t ENV_ARGS < <(env | grep -E '^PARDUSM_[A-Z0-9_]+=' | sed 's/^/--setenv=/' || true)
        UNIT_NAME="pardusm-build-$(date +%s)"
        sudo systemd-run --unit="$UNIT_NAME" --collect --quiet "${ENV_ARGS[@]}" \
            --setenv=PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin \
            bash "$ROOT_DIR/scripts/build-background.sh" "${1:-qemu}" || exit 1
        echo "Build started as systemd unit ($UNIT_NAME). Follow: tail -f $LOG_FILE"
        exit 0
    fi
    setsid nohup bash "$0" "${1:-qemu}" >/dev/null 2>&1 < /dev/null &
    echo "Build detached in background (pid $!). Follow: tail -f $LOG_FILE"
    exit 0
fi

mapfile -t PM_ENV < <(env | grep -E '^PARDUSM_[A-Z0-9_]+=' || true)
# Keep log owned by invoking user rather than root
# shellcheck disable=SC2024
sudo env "${PM_ENV[@]}" "$ROOT_DIR/build.sh" "${1:-qemu}" > "$LOG_FILE" 2>&1
rc=$?
echo "EXIT_CODE=$rc" >> "$LOG_FILE"
exit $rc
