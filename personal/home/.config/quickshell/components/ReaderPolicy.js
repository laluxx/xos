// Search offsets are UTF-16 positions in the rendered document, matching
// TextEdit's selection API. Literal patterns cannot execute regex syntax.
const matchLimit = 2000;
function matches(text, query, caseSensitive) {
    if (typeof text !== 'string' || typeof query !== 'string' || !query || query.length > 256)
        return {ranges:[], limited:false};
    const pattern = query.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');
    const regex = new RegExp(pattern, caseSensitive ? 'g' : 'gi');
    const ranges = [];
    let hit;
    while ((hit = regex.exec(text)) !== null) {
        if (ranges.length === matchLimit) return {ranges, limited:true};
        ranges.push([hit.index, hit.index + hit[0].length]);
    }
    return {ranges, limited:false};
}
function step(index, count, direction) {
    if (count <= 0) return -1;
    if (index < 0 || index >= count) return direction < 0 ? count - 1 : 0;
    return (index + (direction < 0 ? -1 : 1) + count) % count;
}
function position(offset, height, viewport) {
    return Math.max(0, Math.min(Math.max(0, height - viewport), Number.isFinite(offset) ? offset : 0));
}
function reveal(offset, height, viewport, top, bottom, margin) {
    if (top < offset + margin) return position(top - margin, height, viewport);
    if (bottom > offset + viewport - margin) return position(bottom - viewport + margin, height, viewport);
    return position(offset, height, viewport);
}
function atEnd(offset, height, viewport) { return height - viewport - offset <= 24; }
function progress(offset, height, viewport) {
    const span = height - viewport;
    return span <= 0 ? 1 : position(offset, height, viewport) / span;
}

// The retained suffix of a rolling log is a prefix of its next publication.
// Prefix matching is linear even for repetitive logs.
function overlap(previous, next) {
    if (!previous || !next) return 0;
    const size = Math.min(previous.length, next.length);
    const prefix = new Int32Array(size);
    for (let i = 1, k = 0; i < size; i++) {
        while (k && next[i] !== next[k]) k = prefix[k - 1];
        if (next[i] === next[k]) k++;
        prefix[i] = k;
    }
    let k = 0;
    for (let i = previous.length - size; i < previous.length; i++) {
        while (k && previous[i] !== next[k]) k = prefix[k - 1];
        if (previous[i] === next[k]) k++;
    }
    return k;
}
function retainedOffset(offset, dropped, retained) {
    return offset >= dropped && offset <= dropped + retained ? offset - dropped : -1;
}
function exactMatch(ranges, start, end) {
    return ranges.findIndex(range => range[0] === start && range[1] === end);
}

// A bounded outline of ordinary Markdown headings. Only navigate to a
// matching rendered paragraph; never treat a source offset as a Qt offset.
function headingText(value) {
    return value.replace(/!?(\[([^\]]+)\])\([^)]*\)/g, '$2')
        .replace(/(\*\*|__|~~|\x60+)(.*?)\1/g, '$2')
        .replace(/(^|\s)[*_]([^*_]+)[*_](?=\s|$|[.,:;!?])/g, '$1$2')
        .replace(/\\([!"#$%&'()*+,\-./:;<=>?@[\]\\^_`{|}~])/g, '$1')
        .replace(/\s+/g, ' ').trim();
}
function outline(source, rendered) {
    const headings = [], lines = source.split(/\r?\n/);
    let fence = '', previous = '';
    for (const line of lines) {
        const marker = /^ {0,3}(`{3,}|~{3,})(.*)$/.exec(line);
        if (marker) {
            if (!fence) fence = marker[1];
            else if (marker[1][0] === fence[0] && marker[1].length >= fence.length && !marker[2].trim()) fence = '';
            previous = '';
            continue;
        }
        if (fence) continue;
        const atx = /^ {0,3}(#{1,6})(?:\s+|$)(.*)$/.exec(line);
        const setext = /^ {0,3}(=+|-+)\s*$/.exec(line);
        if (atx) headings.push({level:atx[1].length, title:headingText(atx[2].replace(/\s+#+\s*$/, ''))});
        else if (setext && previous && !/^\s*([-+*>#]|\d+[.)]\s)/.test(previous))
            headings.push({level:setext[1][0] === '=' ? 1 : 2, title:headingText(previous)});
        previous = atx || setext ? '' : line.trim();
        if (headings.length === 100) break;
    }
    const result = [], paragraphs = rendered.split(/[\n\u2029]/);
    let offset = 0, index = 0;
    // A map avoids repeatedly walking the remaining document if a source
    // heading is not represented by a rendered paragraph.
    const positions = new Map();
    for (const paragraph of paragraphs) {
        const key = paragraph.replace(/\s+/g, ' ').trim();
        if (!positions.has(key)) positions.set(key, []);
        positions.get(key).push(offset);
        offset += paragraph.length + 1;
    }
    for (const heading of headings) {
        if (!heading.title) continue;
        const candidates = positions.get(heading.title) || [];
        const hit = candidates.find(value => value >= index);
        if (hit === undefined) continue;
        result.push({title:heading.title, level:heading.level, offset:hit});
        index = hit + 1;
    }
    return result;
}
function sectionAt(sections, offset) {
    let current = -1;
    for (let i = 0; i < sections.length && sections[i].offset <= offset; i++) current = i;
    return current;
}
if (typeof module !== 'undefined') module.exports = {matches, step, position, reveal, atEnd, progress, overlap, retainedOffset, exactMatch, outline, sectionAt};
