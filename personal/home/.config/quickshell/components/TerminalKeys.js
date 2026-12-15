// Pure translation from Qt keyboard events to a conservative VT100 byte stream.
function input(event, qt) {
    const key = event.key, ctrl = Boolean(event.modifiers & qt.ControlModifier);
    const alt = Boolean(event.modifiers & qt.AltModifier);
    const special = [[qt.Key_Return,"\r"],[qt.Key_Enter,"\r"],[qt.Key_Backspace,"\x7f"],
        [qt.Key_Tab,"\t"],[qt.Key_Backtab,"\x1b[Z"],[qt.Key_Escape,"\x1b"],
        [qt.Key_Up,"\x1b[A"],[qt.Key_Down,"\x1b[B"],[qt.Key_Right,"\x1b[C"],[qt.Key_Left,"\x1b[D"],
        [qt.Key_Home,"\x1b[H"],[qt.Key_End,"\x1b[F"],[qt.Key_Delete,"\x1b[3~"],
        [qt.Key_Insert,"\x1b[2~"],[qt.Key_PageUp,"\x1b[5~"],[qt.Key_PageDown,"\x1b[6~"]];
    if (event.modifiers & qt.MetaModifier) return "";
    let text = "";
    if (ctrl && key >= qt.Key_A && key <= qt.Key_Z) text = String.fromCharCode(key - qt.Key_A + 1);
    else if (ctrl && key === qt.Key_Space) text = "\x00";
    else if (ctrl && key === qt.Key_BracketLeft) text = "\x1b";
    else if (ctrl && key === qt.Key_Backslash) text = "\x1c";
    else if (ctrl && key === qt.Key_BracketRight) text = "\x1d";
    else if (special.some(pair => pair[0] === key)) text = special.find(pair => pair[0] === key)[1];
    else if (!ctrl) text = event.text || "";
    return text && alt ? "\x1b" + text : text;
}
