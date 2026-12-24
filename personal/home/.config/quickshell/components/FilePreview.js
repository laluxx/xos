// Pure preview policy: only an exact row from the current snapshot may be read.
function request(row, rows) {
    if (!row || !Array.isArray(rows) || typeof row.path !== 'string' || !row.path.startsWith('/') || row.path.length > 4096 || row.path.includes('\0')) return null;
    const live = rows.find(r => r.path === row.path);
    if (!live || live.directory || live.symlink || !Array.isArray(live.identity) || live.identity.length !== 5 || !live.identity.every(v => typeof v === 'string' && /^-?[0-9]{1,24}$/.test(v))) return null;
    return {path: live.path, identity: live.identity.slice()};
}
function valid(reply) {
    if (!reply || typeof reply !== 'object') return false;
    if (reply.kind === 'text') return typeof reply.text === 'string' && reply.text.length <= 131072 && typeof reply.truncated === 'boolean';
    if (reply.kind === 'image') return typeof reply.png === 'string' && reply.png.length <= 5592408 && reply.png.length % 4 === 0 && reply.png.startsWith('iVBORw0KGgo') && /^[A-Za-z0-9+/]+={0,2}$/.test(reply.png) &&
        [reply.width, reply.height, reply.previewWidth, reply.previewHeight].every(n => Number.isInteger(n) && n > 0) && reply.width * reply.height <= 16000000 && reply.previewWidth <= 960 && reply.previewHeight <= 960;
    return ['unsupported', 'error'].includes(reply.kind) && typeof reply.message === 'string' && reply.message.length <= 256;
}
function icon(row) {
    if (!row) return "󰈔";
    if (row.directory) return "󰉋";
    if (row.symlink) return "󰌹";
    const name = String(row.name || "").toLowerCase();
    if (/\.(png|jpe?g|webp|gif|bmp|svg|avif|heic)$/.test(name)) return "󰋩";
    if (/\.(mp3|wav|flac|ogg|m4a|opus)$/.test(name)) return "󰎆";
    if (/\.(mp4|mkv|webm|mov|avi)$/.test(name)) return "󰕧";
    if (/\.(zip|gz|tar|xz|zst|7z|rar)$/.test(name)) return "󰗄";
    if (/\.(js|ts|py|c|h|cpp|rs|go|qml|sh|json|toml|yaml|yml)$/.test(name)) return "󰅨";
    if (/\.(txt|md|log|pdf|docx|odt)$/.test(name)) return "󰈙";
    return "󰈔";
}
function role(row) {
    if (!row) return "file";
    if (row.symlink) return "clip";
    if (row.directory) return "panel";
    const glyph = icon(row);
    if (glyph === "󰋩" || glyph === "󰕧" || glyph === "󰎆") return "media";
    if (glyph === "󰗄") return "command";
    if (glyph === "󰅨") return "window";
    if (glyph === "󰈙") return "calculation";
    return "file";
}
function current(row, rows, expected) {
    const fresh = request(row, rows);
    return !!fresh && !!expected && fresh.path === expected.path && fresh.identity.every((v, i) => v === expected.identity[i]);
}
if (typeof module !== 'undefined') module.exports = {request, valid, current, icon, role};
