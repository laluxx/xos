function initial() {
    return { showing: 0, progress: 1, pass: 0 };
}

function advance(showing, pass) {
    return { showing: 1 - showing, progress: 0, pass: pass + 1 };
}
