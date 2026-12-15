// No side effects: the UI owns the timer and dispatches only a "run".
// The minimum interval prevents a double-click (or key bounce) from being
// mistaken for a deliberate confirmation. The expiry is also checked here,
// so a delayed timer cannot extend the confirmation window.
const minimumMs = 250;
const maximumMs = 3000;

function request(action, armed, armedAt, now) {
    if (!action || !action.id)
        return "ignore";
    if (!action.destructive)
        return "run";
    if (armed !== action.id || !Number.isFinite(armedAt) || now < armedAt
        || now - armedAt >= maximumMs)
        return "arm";
    return now - armedAt < minimumMs ? "wait" : "run";
}

function timeoutMs() { return maximumMs; }
