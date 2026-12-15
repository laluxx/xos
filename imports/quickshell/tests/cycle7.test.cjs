const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const read = name => fs.readFileSync(path.join(__dirname, '..', name), 'utf8');
const spatial = vm.createContext({});
vm.runInContext(read('components/SpatialNavigation.js'), spatial);
const plain = v => JSON.parse(JSON.stringify(v));

function fixture() {
    const jobs = [], calls = [];
    const qt = {rect:(x,y,width,height)=>({x,y,width,height}), TabFocusReason:1, callLater:fn=>jobs.push(fn)};
    const scope = {width:100,height:100,keyboardAllowed:true,spatialEnabled:true,activeFocus:true,generation:0,children:[]};
    function item(parent, name, x, y, width, height, overrides={}) {
        const node = {parent,children:[],name,visible:true,enabled:true,opacity:1,width,height,
            mapToItem:(_,rect)=>({...rect,x:rect.x+x,y:rect.y+y}),
            forceActiveFocus:reason=>calls.push([name,reason]), ...overrides};
        parent.children.push(node); return node;
    }
    const content = scope.contentRoot = item(scope,'content',0,0,100,100);
    return {scope,content,item,qt,jobs,calls};
}

test('island startup uses a built-in FocusScope instead of PanelFocus type resolution',()=>{
    const qml=read('bar/widgets/DynamicIsland.qml');
    assert.match(qml,/FocusScope\s*\{\s*id: panelScope/);
    assert.doesNotMatch(qml,/^\s*PanelFocus\s*\{/m);
    assert.match(qml,/Spatial\.focusStep\(panelScope, direction, Qt\)/);
    assert.match(qml,/Spatial\.scheduleFallback\(panelScope, Qt\)/);
    assert.match(read('components/PanelFocus.qml'),/Spatial\.focusStep\(root, direction, Qt\)/);
});
test('fallback executes only the latest generation',()=>{
    const {scope,qt,jobs,calls}=fixture();
    spatial.scheduleFallback(scope,qt); spatial.scheduleFallback(scope,qt);
    jobs.forEach(fn=>fn()); assert.deepEqual(calls,[['content',undefined]]);
});
test('closing a panel invalidates pending focus fallback',()=>{
    const {scope,qt,jobs,calls}=fixture();
    spatial.scheduleFallback(scope,qt); scope.keyboardAllowed=false; spatial.scheduleFallback(scope,qt);
    jobs.forEach(fn=>fn()); assert.deepEqual(calls,[]);
});
test('fallback preserves a focused nested editor',()=>{
    const {scope,content,item,qt,jobs,calls}=fixture();
    const group=item(content,'group',0,0,50,50);
    item(group,'editor',0,0,20,20,{activeFocus:true,inputMethodComposing:false});
    spatial.scheduleFallback(scope,qt); jobs.forEach(fn=>fn());
    assert.deepEqual(calls,[]); assert.equal(spatial.focusStep(scope,'right',qt),false);
});
test('clipped, disabled, hidden and unrelated controls are excluded',()=>{
    const {scope,content,item,qt}=fixture();
    const clip=item(content,'clip',0,0,40,40,{clip:true});
    const visible=item(clip,'visible',30,30,30,30);
    assert.deepEqual(plain(spatial.visibleRect(scope,visible,qt)),{x:30,y:30,width:10,height:10});
    assert.equal(spatial.visibleRect(scope,item(clip,'outside',45,0,20,20),qt),null);
    for (const extra of [{visible:false},{enabled:false},{opacity:0}])
        assert.equal(spatial.visibleRect(scope,item(content,'excluded',0,0,20,20,extra),qt),null);
    const foreign={children:[],visible:true,enabled:true,opacity:1};
    assert.equal(spatial.visibleRect(scope,item(foreign,'foreign',0,0,20,20),qt),null);
});
test('directional movement uses the active leaf, not its enclosing scope',()=>{
    const {scope,content,item,qt,calls}=fixture();
    const group=item(content,'group',0,0,80,30,{activeFocusOnTab:true,activeFocus:true});
    item(group,'active',0,0,20,20,{activeFocusOnTab:true,activeFocus:true});
    item(group,'next',25,0,20,20,{activeFocusOnTab:true});
    assert.equal(spatial.focusStep(scope,'right',qt),true);
    assert.deepEqual(calls,[['next',1]]);
});
test('no focus ownership means no fallback or directional action',()=>{
    const {scope,content,item,qt,jobs,calls}=fixture();
    item(content,'button',10,10,20,20,{activeFocusOnTab:true});
    scope.keyboardAllowed=false; spatial.scheduleFallback(scope,qt);
    assert.equal(spatial.focusStep(scope,'down',qt),false);
    assert.deepEqual(jobs,[]); assert.deepEqual(calls,[]);
});
