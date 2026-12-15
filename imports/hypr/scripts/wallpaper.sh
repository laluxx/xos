#!/bin/bash
# Wallpaper changer script - cycles through wallpapers with grow animation at cursor
WALLPAPER_DIR="$HOME/Pictures/Wallpapers"
STATE_FILE="$HOME/.config/hypr/.current_wallpaper"

# Check if awww is installed
if ! command -v awww &> /dev/null; then
    echo "Error: awww is not installed"
    echo "Install with: yay -S awww"
    exit 1
fi

# Check if wallpaper directory exists
if [ ! -d "$WALLPAPER_DIR" ]; then
    echo "Error: Wallpaper directory not found: $WALLPAPER_DIR"
    exit 1
fi

# Get list of image files (common formats)
mapfile -t wallpapers < <(find "$WALLPAPER_DIR" -maxdepth 1 -type f \
    \( -iname "*.jpg" -o -iname "*.jpeg" -o -iname "*.png" -o -iname "*.gif" -o -iname "*.webp" \) \
    | sort)

# Check if any wallpapers found
if [ ${#wallpapers[@]} -eq 0 ]; then
    echo "Error: No wallpapers found in $WALLPAPER_DIR"
    exit 1
fi

# Get current wallpaper from state file
current_wallpaper=""
if [ -f "$STATE_FILE" ]; then
    current_wallpaper=$(cat "$STATE_FILE")
fi

# Find next wallpaper
next_wallpaper=""
if [ -z "$current_wallpaper" ]; then
    # No current wallpaper, use first one
    next_wallpaper="${wallpapers[0]}"
else
    # Find current wallpaper in array
    for i in "${!wallpapers[@]}"; do
        if [ "${wallpapers[$i]}" = "$current_wallpaper" ]; then
            # Found current, get next (cycle to first if at end)
            next_index=$(( (i + 1) % ${#wallpapers[@]} ))
            next_wallpaper="${wallpapers[$next_index]}"
            break
        fi
    done

    # If current wallpaper not found in list, use first one
    if [ -z "$next_wallpaper" ]; then
        next_wallpaper="${wallpapers[0]}"
    fi
fi

# Get cursor position from hyprctl
cursor_pos=$(hyprctl cursorpos 2>/dev/null)

if [ -n "$cursor_pos" ]; then
    # Parse "X, Y" format from hyprctl output
    cursor_x=$(echo "$cursor_pos" | cut -d',' -f1 | tr -d ' ')
    cursor_y=$(echo "$cursor_pos" | cut -d',' -f2 | tr -d ' ')

    # Set wallpaper with grow animation at cursor position (with inverted Y)
    awww img "$next_wallpaper" \
        --transition-type grow \
        --transition-fps 144 \
        --transition-step 200 \
        --transition-pos "$cursor_x,$cursor_y" \
        --invert-y
else
    # Fallback to center if cursor position unavailable
    awww img "$next_wallpaper" \
        --transition-type grow \
        --transition-fps 144 \
        --transition-step 90 \
        --transition-pos center
fi

# Save current wallpaper to state file
echo "$next_wallpaper" > "$STATE_FILE"

echo "Wallpaper changed to: $(basename "$next_wallpaper")"
