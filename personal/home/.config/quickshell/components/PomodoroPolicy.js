// Pure, explicit phase transitions. A focus completion counts once; breaks do not.
function next(phase, completed, rounds) {
    const count = Math.max(0, Math.floor(Number(completed) || 0));
    const interval = Math.max(1, Math.min(12, Math.floor(Number(rounds) || 4)));
    if (phase !== "focus") return {phase:"focus", completed:count};
    const n = count + 1;
    return {phase:n % interval === 0 ? "long" : "break", completed:n};
}
function duration(phase, focus, rest, longRest) {
    const minutes = Number(phase === "long" ? longRest : phase === "break" ? rest : focus);
    return Math.max(1, Math.min(180, Number.isFinite(minutes) ? minutes : 25)) * 60000;
}
function validSnapshot(value) {
    return value && value.version === 1 && typeof value.running === "boolean" && typeof value.paused === "boolean"
        && typeof value.pomodoro === "boolean" && ["focus","break","long"].includes(value.phase)
        && Number.isSafeInteger(value.completed) && value.completed >= 0
        && [value.endsAt,value.duration,value.remaining].every(x => typeof x === "number" && Number.isFinite(x) && x >= 0)
        && value.duration <= 365 * 86400000 && typeof value.label === "string" && value.label.length <= 4096;
}
