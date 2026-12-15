// Source: caelestia/config/AppearanceConfig.qml. Keep the reference values
// distinct from the active shell's logical-pixel mapping and legacy metrics.
const reference = {
    rounding: { small: 12, normal: 17, large: 25, full: 1000 },
    spacing: { small: 7, smaller: 10, normal: 12, larger: 15, large: 20 },
    padding: { small: 5, smaller: 7, normal: 10, larger: 12, large: 15 },
    font: { small: 11, smaller: 12, normal: 13, larger: 15, large: 18, extraLarge: 28 },
    family: { sans: "Rubik", mono: "CaskaydiaCove NF", material: "Material Symbols Rounded", clock: "Rubik" }
};

const legacy = {
    rounding: { small: 8, normal: 12, large: 18, full: 999 },
    spacing: { small: 4, smaller: 7, normal: 10, larger: 14, large: 20 },
    padding: { small: 4, smaller: 6, normal: 10, larger: 14, large: 16 },
    font: { small: 10, smaller: 11, normal: 13, larger: 14, large: 16, extraLarge: 30 }
};

function preset(id) {
    return id === "caelestia" ? "caelestia" : "impasto";
}

function scale(value, min, max) {
    return typeof value === "number" && Number.isFinite(value)
        ? Math.max(min, Math.min(max, value)) / 100 : 1;
}

// Typography uses logical pixels, not Caelestia's pointSize API. The numeric
// reference values are intentionally adopted as logical pixels to preserve
// fit in existing fixed-height bar surfaces; no DPI-dependent conversion.
function metrics(id, rounding, spacing, padding, font) {
    const base = preset(id) === "caelestia" ? reference : legacy;
    function group(name, value, min, max) {
        const result = {};
        const factor = scale(value, min, max);
        for (const key of Object.keys(base[name]))
            result[key] = Math.round(base[name][key] * factor);
        return result;
    }
    return {
        rounding: group("rounding", rounding, 0, 150),
        spacing: group("spacing", spacing, 75, 125),
        padding: group("padding", padding, 75, 125),
        font: group("font", font, 85, 120)
    };
}

// The original reference's state-layer opacities, without an extra mask.
function stateOpacity(id, enabled, pressed, hovered) {
    if (!enabled) return 0;
    const classic = preset(id) === "impasto";
    return pressed ? (classic ? 0.13 : 0.10) : hovered ? (classic ? 0.075 : 0.08) : 0;
}
