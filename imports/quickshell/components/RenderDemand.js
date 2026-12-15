// Pure render-demand policy. A hidden surface retains its controller, not its
// expensive delegates. Presentation values are the displayed, not target, values.
function barFace(painted, away, opacity, y, hiddenY, visibleBottom) {
    if (painted && !away) return true;
    if (!(opacity > 0)) return false;
    if (!away) return true; // outgoing monitor handoff fade
    return y > hiddenY + 0.01 || y + Math.max(0, visibleBottom || 0) > 0.01;
}

function barWindow(face, edgeArmed, peek) {
    return face || edgeArmed || peek;
}

// Bound the offscreen shadow layers to a conservative band. Quantization avoids
// texture reallocations for each pixel of a moving island; the screen is a cap.
function shadowHeight(screenHeight, currentBottom, targetBottom, padding) {
    const screen = Math.max(0, Number(screenHeight) || 0);
    const need = Math.max(0, currentBottom || 0, targetBottom || 0) + Math.max(0, padding || 0);
    return Math.min(screen, Math.max(1, Math.ceil(need / 128) * 128));
}

function desktopContent(foreground, gaming, covered) {
    return !!foreground || (!gaming && !covered);
}

function dockContent(mapped, requested, slide) {
    return !!mapped && (!!requested || slide < 0.9999);
}

function statsDemand(gaming, explicit) { return !gaming || !!explicit; }
