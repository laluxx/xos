#!/usr/bin/env bash
set -euo pipefail

clip_dir="$HOME/Videos/clips"
clip_icon="$HOME/.config/hypr/icons/clips.svg"
mkdir -p "$clip_dir"

if ! killall -SIGUSR1 gpu-screen-recorder; then
    notify-send --icon="$clip_icon" "Clip" "Replay recorder is not running" -t 2000
    exit 1
fi

if [ "${1:-}" = "-v" ]; then
    sleep 1
    latest_clip=$(find "$clip_dir" -maxdepth 1 -type f -name '*.mp4' -printf '%T@ %p\n' | sort -nr | head -n 1 | cut -d' ' -f2-)
    if [ -z "$latest_clip" ]; then
        notify-send --icon="$clip_icon" "Clip" "No saved clips found in $clip_dir" -t 2000
        exit 1
    fi
    notify-send --icon="$clip_icon" "Clip" "Saved last 2 minutes" -t 2000
    mpv "$latest_clip"
else
    notify-send --icon="$clip_icon" "Clip" "Saving the last 2 minutes" -t 2000
fi
