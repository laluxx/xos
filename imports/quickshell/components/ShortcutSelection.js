// Shared selection and confirmation state for both key browsers. A second
// intentional activation is required for arbitrary configured legacy commands.
function choose(state, id) {
    return state.id === id ? state : { id: id, armed: 0 };
}

function request(state, id, confirm, now) {
    const next = choose(state, id);
    if (!confirm) return { state: next, run: true };
    const elapsed = now - next.armed;
    if (next.armed && elapsed >= 250 && elapsed <= 3000)
        return { state: { id: id, armed: 0 }, run: true };
    if (next.armed && elapsed >= 0 && elapsed < 250)
        return { state: next, run: false };
    return { state: { id: id, armed: now }, run: false };
}
