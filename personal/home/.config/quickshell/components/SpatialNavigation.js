// Pure directional policy. Coordinates are visible rectangles in a common
// space. Prefer candidates in the same projected lane, then proximity. Ties
// retain traversal order; do not wrap across unrelated edges of a panel.
function valid(r) {
    return r && [r.x, r.y, r.width, r.height].every(Number.isFinite)
        && r.width > 0 && r.height > 0;
}

function intersection(a, b) {
    if (!valid(a) || !valid(b)) return null;
    const x = Math.max(a.x, b.x), y = Math.max(a.y, b.y);
    const width = Math.min(a.x + a.width, b.x + b.width) - x;
    const height = Math.min(a.y + a.height, b.y + b.height) - y;
    return width > 0 && height > 0 ? {x, y, width, height} : null;
}

function choose(rects, current, direction) {
    const horizontal = direction === 'left' || direction === 'right';
    if (!horizontal && direction !== 'up' && direction !== 'down') return -1;
    const sign = direction === 'left' || direction === 'up' ? -1 : 1;
    const origin = rects[current];
    if (!valid(origin)) {
        const indices = rects.map((r, i) => valid(r) ? i : -1).filter(i => i >= 0);
        return indices.length ? indices[sign > 0 ? 0 : indices.length - 1] : -1;
    }
    const axis = horizontal ? 'x' : 'y', cross = horizontal ? 'y' : 'x';
    const extent = horizontal ? 'width' : 'height', span = horizontal ? 'height' : 'width';
    let best = -1, bestLane = Infinity, bestDistance = Infinity;
    for (let i = 0; i < rects.length; i++) {
        const r = rects[i];
        if (i === current || !valid(r)) continue;
        const forward = sign * (r[axis] + r[extent]/2 - origin[axis] - origin[extent]/2);
        if (forward <= .5) continue;
        const crossDistance = Math.abs(r[cross] + r[span]/2 - origin[cross] - origin[span]/2);
        const lane = Math.min(r[cross]+r[span], origin[cross]+origin[span]) > Math.max(r[cross], origin[cross]) ? 0 : 1;
        const distance = forward*forward + 2*crossDistance*crossDistance;
        if (lane < bestLane || (lane === bestLane && distance < bestDistance)) {
            best = i; bestLane = lane; bestDistance = distance;
        }
    }
    return best;
}

// A row-major grid never wraps horizontally. Vertical movement into a ragged
// final row clamps to its final cell, keeping the direction meaningful.
function gridStep(index, count, columns, direction) {
    if (!Number.isInteger(count) || count <= 0) return -1;
    if (!Number.isInteger(columns) || columns <= 0) return -1;
    if (!['left','right','up','down'].includes(direction)) return index;
    if (!Number.isInteger(index) || index < 0 || index >= count)
        return direction === 'left' || direction === 'up' ? count-1 : 0;
    const row = Math.floor(index / columns), col = index % columns;
    if (direction === 'left') return col > 0 ? index-1 : index;
    if (direction === 'right') return col+1 < columns && index+1 < count ? index+1 : index;
    if (direction === 'up') return row > 0 ? index-columns : index;
    const start = (row+1)*columns;
    return start < count ? Math.min(start+col, count-1) : index;
}

// QML adapter: the island uses a native FocusScope, so startup does not
// depend on resolving another directory-exported QML type. Pass Qt in as
// an argument so the policy can also be exercised with fake item trees.
function hasFocusedChild(item) {
    for (const child of item.children || []) {
        if (child.activeFocus || hasFocusedChild(child)) return true;
    }
    return false;
}

function editorFocused(item) {
    if (item.activeFocus && typeof item.inputMethodComposing === 'boolean') return true;
    for (const child of item.children || []) {
        if (editorFocused(child)) return true;
    }
    return false;
}

function eligible(item) {
    return item.visible && item.enabled && item.opacity > 0;
}

function visibleRect(scope, item, qt) {
    if (!eligible(item)) return null;
    let rect = item.mapToItem(scope, qt.rect(0, 0, item.width, item.height));
    let parent = item.parent;
    for (; parent && parent !== scope; parent = parent.parent) {
        if (!eligible(parent)) return null;
        if (parent.clip) {
            rect = intersection(rect, parent.mapToItem(scope, qt.rect(0, 0, parent.width, parent.height)));
            if (!rect) return null;
        }
    }
    // Do not admit items belonging to another focus scope or surface.
    if (parent !== scope) return null;
    return intersection(rect, qt.rect(0, 0, scope.width, scope.height));
}

function candidates(scope, item, qt, items, rects) {
    if (!eligible(item)) return;
    if (item.activeFocusOnTab) {
        const rect = visibleRect(scope, item, qt);
        if (rect) { items.push(item); rects.push(rect); }
    }
    for (const child of item.children || []) candidates(scope, child, qt, items, rects);
}

function focusStep(scope, direction, qt) {
    const content = scope.contentRoot;
    if (!scope.keyboardAllowed || !scope.spatialEnabled || !content || editorFocused(content)) return false;
    const items = [], rects = [];
    candidates(scope, content, qt, items, rects);
    // Prefer the actual active control over an eligible containing scope.
    let current = items.findIndex(item => item.activeFocus && !hasFocusedChild(item));
    if (current < 0) current = items.findIndex(item => item.activeFocus || hasFocusedChild(item));
    const next = choose(rects, current, direction);
    if (next < 0) return false;
    items[next].forceActiveFocus(qt.TabFocusReason);
    return true;
}

function scheduleFallback(scope, qt) {
    const ticket = ++scope.generation;
    if (!scope.keyboardAllowed || !scope.activeFocus || !scope.contentRoot) return;
    qt.callLater(() => {
        if (!scope || ticket !== scope.generation || !scope.keyboardAllowed || !scope.activeFocus || !scope.contentRoot) return;
        if (!hasFocusedChild(scope.contentRoot)) {
            if (typeof scope.contentRoot.focusEntry === "function") scope.contentRoot.focusEntry();
            else if (!scope.contentRoot.activeFocus) scope.contentRoot.forceActiveFocus();
        }
    });
}
