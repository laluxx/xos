.pragma library

var panels = ["board", "notes", "calendar", "files", "launcher", "controls"]

function safeUrl(value) {
    return typeof value === "string" && value.length <= 2048
        && /^https?:\/\/[^\s/@:]+(?::\d+)?(?:[/?#][^\s]*)?$/i.test(value)
        && !/[\u0000-\u0020\u007f\\]/.test(value)
}

function action(row) {
    if (!row || typeof row.label !== "string" || !row.label.trim()
            || typeof row.value !== "string" || !row.value.trim() || row.value.length > 8192) return null
    if (["link", "copy", "prompt", "panel", "task", "email"].indexOf(row.kind) < 0) return null
    if (row.kind === "link" && !safeUrl(row.value)) return null
    if (row.kind === "panel" && panels.indexOf(row.value) < 0) return null
    if (row.kind === "email" && !/^[A-Za-z0-9_-]{1,256}$/.test(row.value)) return null
    return {kind:row.kind, label:row.label.slice(0,100), detail:String(row.detail || "").slice(0,200), value:row.value}
}

// Render only the body string while the schema-constrained response streams.
// Ignore an incomplete escape sequence until the next chunk arrives.
function partialBody(raw) {
    var match = /"body"\s*:\s*"/.exec(raw)
    if (!match) return ""
    var input = raw.slice(match.index + match[0].length), result = ""
    for (var i = 0; i < input.length; i++) {
        var c = input[i]
        if (c === '"') break
        if (c !== "\\") { result += c; continue }
        if (++i >= input.length) break
        c = input[i]
        if (c === "u") {
            var hex = input.slice(i + 1, i + 5)
            if (!/^[0-9a-f]{4}$/i.test(hex)) break
            result += String.fromCharCode(parseInt(hex,16)); i += 4
        } else {
            var escapes = {n:"\n", r:"\r", t:"\t", b:"\b", f:"\f", '"':'"', "\\":"\\", "/":"/"}
            result += escapes[c] === undefined ? c : escapes[c]
        }
    }
    return result.slice(0,32768)
}

function icon(kind) {
    return ({link:"↗", email:"↗", copy:"⧉", prompt:"↳", panel:"◫", task:"＋"})[kind] || "→"
}

function caption(row) {
    if (row.kind === "link") return row.value.replace(/^https?:\/\//i, "").split('/')[0]
    return ({email:"Open email · Gmail", copy:"Copy to clipboard", prompt:"Ask a follow-up", panel:"Open in your island", task:"Add to your tasks"})[row.kind] || ""
}
