// Foreground inspection chooses an existing surface; it does not create a
// workspace or operate on clients. Prefer the monitor with keyboard focus.
function screenFor(surfaces, preferred, fallback) {
    const owns = name => typeof name === "string" && name !== ""
        && Object.prototype.hasOwnProperty.call(surfaces || {}, name) && !!surfaces[name];
    return owns(preferred) ? preferred : owns(fallback) ? fallback : "";
}

function shouldLeave(event, data) {
    return ["workspacev2", "activespecialv2", "openwindow", "focusedmon"].includes(event)
        || (event === "fullscreen" && data === "1");
}
