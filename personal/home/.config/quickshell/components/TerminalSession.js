// Session names and request tickets are intentionally ephemeral. A response
// belongs to one selected session and one visible visit, never to the next tab.
function name(value) {
    if (typeof value !== 'string' || /[\u0000-\u001f\u007f-\u009f]/.test(value)) return '';
    const text=value.trim();
    return text.length > 0 && text.length <= 48 ? text : '';
}
function directory(value) {
    return typeof value==='string' && value.startsWith('/') && value.length<=4096 && !value.includes('\0');
}
function ticket(serial,session) {
    return {id:serial>=2147483647?1:serial+1,session};
}
function matches(pending,session,response,shown,locked) {
    return !!pending && shown && !locked && pending.session===session && Number.isInteger(response?.request) && response.request===pending.id;
}
function transcript(response) {
    return typeof response?.text==='string' && response.text.length<=262144 && typeof response.truncated==='boolean';
}
function visibleText(rows) {
    return rows.map(row=>row.map(run=>typeof run[1]==='string'?run[1]:'').join('').replace(/ +$/,'')).join('\n');
}
if(typeof module!=='undefined') module.exports={name,directory,ticket,matches,transcript,visibleText};
