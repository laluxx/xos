// Semantic roles are shared by launcher rows, search and inspector. No
// per-application hardcoded colours; unknown types follow the theme accent.
function role(kind, id, source) {
    if (kind === "mode") kind = id;
    if (id === "now-playing" || source === "media") return "media";
    switch (kind) {
    case "calculate": case "calculation": case "toggle": return "green";
    case "desk": case "action": case "command": case "emoji": return "amber";
    case "window": case "windows": case "workspace": case "timer": return "blue";
    case "clipboard": case "clip": return "violet";
    case "setting": case "panel": case "location": return "teal";
    case "notification": return "amber";
    case "universal": return "violet";
    default: return "accent";
    }
}
// The result's role is a cue, not its only label. Blend semantic colours
// toward foreground on light/dark palettes for usable glyph contrast.
function luminance(c) {
    const linear = x => x <= .04045 ? x / 12.92 : Math.pow((x + .055) / 1.055, 2.4);
    return .2126 * linear(c.r) + .7152 * linear(c.g) + .0722 * linear(c.b);
}
function contrast(a, b) {
    const x = luminance(a), y = luminance(b);
    return (Math.max(x,y) + .05) / (Math.min(x,y) + .05);
}
function ink(base, ground, foreground) {
    for (let i=0; i<=10; ++i) {
        const t=i/10;
        const c={r:base.r+(foreground.r-base.r)*t,g:base.g+(foreground.g-base.g)*t,b:base.b+(foreground.b-base.b)*t};
        if (contrast(c,ground)>=4.5) return c;
    }
    return {r:foreground.r,g:foreground.g,b:foreground.b};
}
// A grayscale foreground that meets normal-text contrast, even on a
// tinted system ground. Choose the endpoint with the higher contrast.
function neutral(ground) {
    const white = {r:1,g:1,b:1}, black = {r:0,g:0,b:0};
    const light = contrast(white,ground) >= contrast(black,ground);
    const v = light ? .68 : .30;
    return ink({r:v,g:v,b:v},ground,light ? white : black);
}
if (typeof module !== "undefined") module.exports = {role, luminance, contrast, ink, neutral};
