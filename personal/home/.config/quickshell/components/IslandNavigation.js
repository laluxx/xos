// Pure navigation policy shared by the island and its headless tests.
// Instance IDs identify visits, not panels: returning through history restores
// the original visit, while opening a new one always advances the serial.
function initial() {
    return {current: null, history: [], serial: 0};
}

function historyLimit(limit) {
    return Number.isFinite(limit) ? Math.max(0, Math.min(16, Math.floor(limit))) : 16;
}

// Only values that can safely outlive a panel belong in its context.
// Copy the allowed primitive fields; never retain a delegate or service object.
function validString(value, limit) {
    return typeof value === "string" && value.length <= limit && !value.includes("\0");
}

function copyContext(context) {
    const result = {};
    if (!context || typeof context !== "object" || Array.isArray(context))
        return result;
    const owns = key => Object.prototype.hasOwnProperty.call(context, key);
    for (const [key, limit] of [["directory", 4096], ["query", 1024]])
        if (owns(key) && validString(context[key], limit))
            result[key] = context[key];
    if (owns("cycle") && Number.isSafeInteger(context.cycle) && context.cycle >= 0)
        result.cycle = context.cycle;
    if (owns("sessionId") && Number.isSafeInteger(context.sessionId) && context.sessionId > 0)
        result.sessionId = context.sessionId;
    return result;
}

function withLimit(state, limit) {
    if (state.history.length <= limit)
        return state;
    return {
        current: state.current,
        history: state.history.slice(state.history.length - limit),
        serial: state.serial
    };
}

// History is ordered oldest to newest. A limit of zero disables remembering
// previous visits without disabling panel transitions.
function reduce(state, action, limit) {
    const bounded = historyLimit(limit);
    state = withLimit(state, bounded);
    if (!action)
        return state;

    switch (action.type) {
    case "open":
    case "push":
    case "replace": {
        if (typeof action.panelId !== "string" || !action.panelId.trim())
            break;
        const context = copyContext(action.context);
        if (action.type === "open" && state.current
                && state.current.panelId === action.panelId && Object.keys(context).length === 0)
            break;
        const serial = state.serial + 1;
        const current = {
            panelId: action.panelId,
            instanceId: serial,
            context,
            focusKey: validString(action.focusKey, 128) ? action.focusKey : ""
        };
        let history = action.type === "open" ? [] : state.history;
        if (action.type === "push" && state.current)
            history = [...history, state.current];
        return withLimit({current, history, serial}, bounded);
    }
    case "back":
        // Restoring the entry preserves its context, focus and visit identity.
        if (state.history.length) {
            const history = state.history.slice(0, -1);
            return {
                current: state.history[state.history.length - 1],
                history,
                serial: state.serial
            };
        }
        break;
    case "close":
        if (state.current || state.history.length)
            return {current: null, history: [], serial: state.serial};
        break;
    case "focus":
        // A delayed focus event from an outgoing visit cannot modify the
        // incoming visit, even when both display the same panel.
        if (state.current && action.instanceId === state.current.instanceId) {
            const old = state.current;
            const patch = copyContext(action.context);
            const focusKey = validString(action.focusKey, 128) ? action.focusKey : old.focusKey;
            const contextChanged = Object.keys(patch).some(key => patch[key] !== old.context[key]);
            if (focusKey !== old.focusKey || contextChanged) {
                const current = {
                    panelId: old.panelId,
                    instanceId: old.instanceId,
                    context: contextChanged ? Object.assign({}, old.context, patch) : old.context,
                    focusKey
                };
                return {current, history: state.history, serial: state.serial};
            }
        }
        break;
    case "trim":
        break;
    }
    return state;
}

if (typeof module !== "undefined")
    module.exports = {initial, reduce};
