// A menu chord is intentionally not a global text-editor shortcut.
// Return a semantic direction, leaving all other modifier combinations alone.
function direction(key, modifiers, qt) {
    if (modifiers !== qt.ControlModifier)
        return "";
    switch (key) {
    case qt.Key_N: return "down";
    case qt.Key_P: return "up";
    case qt.Key_F: return "right";
    case qt.Key_B: return "left";
    default: return "";
    }
}

function handle(event, qt, actions) {
    const action = actions[direction(event.key, event.modifiers, qt)];
    if (typeof action !== "function")
        return false;
    action();
    event.accepted = true;
    return true;
}

// C-g cancels only a shell menu; never install it as a compositor shortcut.
function dismiss(event, qt) {
    return event.key === qt.Key_G && event.modifiers === qt.ControlModifier;
}
