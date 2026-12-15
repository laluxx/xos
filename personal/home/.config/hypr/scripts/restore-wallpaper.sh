#!/bin/sh
# Paint the saved wallpaper as soon as awww is ready. Started before the shell
# so the first frame has a wallpaper instead of waiting for a QML service.
set -eu

if ! command -v awww >/dev/null 2>&1; then
    exit 0
fi

if ! awww query >/dev/null 2>&1; then
    awww-daemon >/dev/null 2>&1 &
fi

tries=0
while ! awww query >/dev/null 2>&1; do
    tries=$((tries + 1))
    if [ "$tries" -ge 100 ]; then
        exit 1
    fi
    sleep 0.1
done

exec python3 "${XDG_CONFIG_HOME:-$HOME/.config}/quickshell/scripts/theme_manager.py" restore
