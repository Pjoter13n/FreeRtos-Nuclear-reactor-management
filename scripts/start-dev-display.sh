#!/bin/sh
set -eu

DISPLAY="${DISPLAY:-:99}"
export DISPLAY

ensure_only=false
if [ "${1:-}" = "--ensure" ]; then
    ensure_only=true
    shift
fi

ensure_background_process() {
    name=$1
    shift
    pid_file="/tmp/${name}.pid"
    log_file="/tmp/${name}.log"
    pid=

    if [ -r "$pid_file" ]; then
        IFS= read -r pid < "$pid_file" || true
        if [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null; then
            return
        fi
    fi

    "$@" >"$log_file" 2>&1 &
    pid=$!
    printf '%s\n' "$pid" > "$pid_file"
    sleep 0.1
    if ! kill -0 "$pid" 2>/dev/null; then
        printf 'Error: %s failed to start. See %s.\n' "$name" "$log_file" >&2
        return 1
    fi
}

if ! xdpyinfo -display "$DISPLAY" >/dev/null 2>&1; then
    Xvfb "$DISPLAY" -screen 0 1100x840x24 >/tmp/xvfb.log 2>&1 &
    xvfb_pid=$!
    printf '%s\n' "$xvfb_pid" > /tmp/xvfb.pid

    attempt=0
    while ! xdpyinfo -display "$DISPLAY" >/dev/null 2>&1; do
        if ! kill -0 "$xvfb_pid" 2>/dev/null; then
            wait "$xvfb_pid" || true
            printf 'Error: Xvfb exited before display %s became available. See /tmp/xvfb.log.\n' "$DISPLAY" >&2
            exit 1
        fi

        attempt=$((attempt + 1))
        if [ "$attempt" -ge 50 ]; then
            printf 'Error: Xvfb did not make display %s available within 5 seconds.\n' "$DISPLAY" >&2
            kill "$xvfb_pid" 2>/dev/null || true
            exit 1
        fi

        sleep 0.1
    done
fi

ensure_background_process openbox openbox
ensure_background_process x11vnc x11vnc -display "$DISPLAY" -forever -shared -nopw -localhost -rfbport 5900 -quiet
ensure_background_process websockify websockify --web=/usr/share/novnc/ 6080 localhost:5900

if [ "$ensure_only" = true ]; then
    printf 'GUI display %s is ready.\n' "$DISPLAY" >&2
    exit 0
fi

printf '%s\n' "GUI display: http://localhost:6080/vnc.html?autoconnect=1" >&2
exec "$@"
