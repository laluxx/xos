// Pure transition policy; the QML view owns image loading and animation.
// A request is either unchanged, a clear, a load, or a ready/error result.
function plan(artwork, failed, current, next, running) {
    if (running)
        return "wait";
    const wanted = artwork === failed ? "" : artwork;
    if (wanted === current.requested && (wanted === "" || current.ready))
        return "discard";
    if (wanted === "")
        return current.ready ? "fade-out" : "discard";
    if (next.requested !== wanted)
        return "load";
    if (next.failed)
        return "fail";
    if (next.ready)
        return "fade-in";
    return "wait";
}

// Presentation status must refer to the committed front slot, not merely
// the newly decoded image. URLs stay local to the view.
function presentation(wanted, failed, current, incoming, fading) {
    const displayed = current?.ready ? current.requested : "";
    const error = wanted !== "" && wanted === failed;
    return {
        displayed,
        pending: wanted !== "" && wanted !== displayed && !error,
        error,
        visible: displayed !== "" || (fading && !!incoming?.ready),
    };
}
