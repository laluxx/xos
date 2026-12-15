// Surface-independent identities and capability projections. A dock action is
// scoped to one application and (when applicable) one current window address.
function addressValid(address) {
    return typeof address === "string" && /^0x[0-9a-f]+$/i.test(address);
}

function dockRows(item) {
    if (!item || !item.key) return [];
    const raw = item.windows || [];
    const windows = raw.filter(w => addressValid(w.address) && raw.filter(other => other.address === w.address).length === 1);
    const rows = windows.map(w => ({id:"window:" + w.address,
        label:w.title || w.address, subtitle:w.minimized ? "Minimized" : "Workspace " + w.workspace,
        address:w.address, front:!!w.front, icon:"󰖯"}));
    if (item.id) {
        rows.push({id:"launch", label:item.running ? "New window" : "Open", icon:"󰀻"});
        rows.push({id:"pin", label:item.pinned ? "Remove from the dock" : "Keep in the dock", icon:"󰐅"});
        rows.push({id:"copy-id", label:"Copy desktop entry ID", icon:"󰅍"});
    }
    if (windows.length === 1) {
        const w = windows[0];
        rows.push({id:w.minimized ? "restore" : "minimize", label:w.minimized ? "Restore window" : "Minimize window", address:w.address, icon:"󰖰"});
    }
    if (windows.length && windows.length === raw.length) rows.push({id:"close", label:windows.length > 1 ? "Close all windows" : "Close window",
        icon:"󰅖", destructive:true, signature:JSON.stringify(windows.map(w=>w.address).sort())});
    return rows;
}

function exact(rows, id) {
    const found = rows.filter(row => row.id === id);
    return found.length === 1 ? found[0] : null;
}

// Confirmation must not silently expand to a new window set.
function confirmationKey(row) {
    return row ? JSON.stringify([row.id, row.signature || "", row.address || ""]) : "";
}

function restore(rows, id) {
    const row = exact(rows, id);
    return row ? rows.indexOf(row) : rows.length ? 0 : -1;
}

function notificationKey(entry) {
    if (!entry || !Number.isSafeInteger(entry.id) || !Number.isFinite(entry.time)) return "";
    return JSON.stringify([entry.id, entry.time]);
}

function notificationTarget(entries, key) {
    if (!key) return null;
    const matches = entries.filter(entry => notificationKey(entry) === key);
    return matches.length === 1 ? matches[0] : null;
}
