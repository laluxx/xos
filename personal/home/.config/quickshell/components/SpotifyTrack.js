// Exact identity only. Reject contradictory metadata rather than guessing.
function uri(metadata) {
    if (!metadata) return ''
    let found = ''
    for (const key of ['xesam:url','mpris:trackid']) {
        const value = String(metadata[key] ?? '')
        const match = /^(?:spotify:track:|\/com\/spotify\/track\/)([A-Za-z0-9]{22})$/.exec(value)
            || /^https:\/\/open\.spotify\.com\/track\/([A-Za-z0-9]{22})(?:[?#][^\s]*)?$/.exec(value)
        if (!match) continue
        const current = 'spotify:track:' + match[1]
        if (found && found !== current) return ''
        found = current
    }
    return found
}
