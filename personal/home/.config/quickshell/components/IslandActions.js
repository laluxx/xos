// Contextual actions describe a source, destination and required live input.
// Presentation may discover these descriptors; execution always revalidates
// the source and capabilities against the current service state.
const descriptors = [
    {id:"files.openTerminal", source:"files", destination:"terminal", title:"Open terminal here", icon:"󰆍", requiredContext:["directory"]},
    {id:"terminal.browseDirectory", source:"terminal", destination:"files", title:"Browse current shell directory", icon:"󰉋", requiredContext:["directory"]}
];
function descriptor(id) { return descriptors.find(item => item.id === id) || null; }
function available(id, state, context) {
    const action = descriptor(id);
    if (!action || !state || !context || state.locked || !state.enabled || state.picking || state.panel !== action.source) return false;
    const directory = context.directory;
    if (typeof directory !== "string" || !directory.startsWith("/") || directory.length > 4096 || directory.includes("\0")) return false;
    if (id === "files.openTerminal") return !!state.filesReady && !!state.canStartTerminal && directory === state.directory;
    return !!state.hasSession && !state.filesWriting && directory === state.verifiedDirectory && !!state.directoryGrant;
}
// The launcher advertises an explicit local release request, without scanning
// or claiming that a particular release is installed. The panel owns reading.
function releaseQuery(term) {
    if (typeof term !== "string") return 0;
    const match = /^(?:cycle|changelog)\s+(\d{1,4})$/i.exec(term.trim());
    return match ? Number(match[1]) : 0;
}
if (typeof module !== "undefined") module.exports = {descriptors, descriptor, available, releaseQuery};
