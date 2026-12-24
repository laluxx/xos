import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Quickshell
import Quickshell.Wayland
import Quickshell.Io
import "../theme"
import "../services"
import "../components"
import "../components/LauncherVisual.js" as Contrast
import "InkPolicy.js" as Ink
import "InkPaint.js" as Paint

PanelWindow {
    id: root
    required property var controller
    readonly property var doc: controller.scene
    property int revision: 0
    property var draft: null
    property var draftBox: null
    property int selected: -1
    property var moveOrigin: null
    property var moveOffset: null
    property string exportPath: ""
    property bool exportPending: false
    readonly property string exportDir: (Quickshell.env("XDG_DATA_HOME") || Quickshell.env("HOME") + "/.local/share") + "/quickshell/annotations"
    property var erased: null
    property var eraseOrigin: null
    property bool paletteOpen: false
    property bool helpOpen: false
    property bool toolbarShown: SettingsService.annotationToolbar
    readonly property color chrome: SettingsService.annotationOled && Contrast.luminance(Theme.text) >= .55 && Contrast.luminance(Theme.textMuted) >= .18 ? "#080808" : Theme.island
    property bool editing: false
    readonly property var editor: textLoader.item?.field ?? null
    property point textOrigin: Qt.point(0,0)
    property string notice: ""
    property int paintCount: 0
    property real paintMs: 0
    readonly property var style: controller.brush
    readonly property string tool: controller.tool
    readonly property var toolRows: [["B","Pen","pen","󰏫"],["M","Marker","marker","󰸱"],["L","Line","line","╱"],["A","Arrow","arrow","↗"],["R","Box","rectangle","□"],["O","Oval","ellipse","○"],["T","Text","text","󰉿"],["E","Erase","eraser","󰇾"],["V","Move","select","󰆾"]]
    readonly property string inkFont: handwriting.status === FontLoader.Ready ? handwriting.name : Theme.fontFamily
    FontLoader {
        id: handwriting
        source: "file://" + (Quickshell.env("XDG_DATA_HOME") || Quickshell.env("HOME") + "/.local/share") + "/quickshell/fonts/Excalifont-Regular.ttf"
        onStatusChanged: if(status === FontLoader.Ready)canvas?.requestPaint()
    }
    color: "transparent"
    visible: true
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.layer: WlrLayer.Overlay
    WlrLayershell.namespace: "impasto-annotation"
    WlrLayershell.keyboardFocus: controller.passive ? WlrKeyboardFocus.None : WlrKeyboardFocus.Exclusive
    mask: controller.passive ? emptyInput : null
    Region { id: emptyInput; width: 0; height: 0 }
    Connections { target: root.controller; function onPassiveChanged(): void { if (!root.controller.passive) keys.forceActiveFocus() } }
    anchors { top: true; bottom: true; left: true; right: true }

    function changeStyle(key,value): void { const s=Object.assign({},style);s[key]=value;controller.brush=Ink.settings(s) }
    function setTool(name): void { cancelGesture();controller.tool=name;selected=-1;paletteOpen=false;keys.forceActiveFocus();canvas.requestPaint() }
    function dirty(box): void {
        if (!box) return
        const x=Math.max(0,Math.floor(box.x)-2),y=Math.max(0,Math.floor(box.y)-2)
        const X=Math.min(canvas.width,Math.ceil(box.x+box.w)+2),Y=Math.min(canvas.height,Math.ceil(box.y+box.h)+2)
        if(X>x&&Y>y) canvas.markDirty(Qt.rect(x,y,X-x,Y-y))
    }
    function resetDraft(): void { draft=null;draftBox=null;moveOrigin=null;moveOffset=null;erased=null;eraseOrigin=null }
    function cancelGesture(): void { resetDraft();selected=-1;if(editor)editor.text="";editing=false;canvas.requestPaint() }
    function commit(objects): void {
        if(Ink.commit(doc,objects)){ revision++;notice="" }
        else if(objects.length>Ink.limits.objects||Ink.count(objects)>Ink.limits.totalPoints) notice="Drawing limit reached · undo or clear"
        resetDraft();canvas.requestPaint()
    }
    function undo(): void {cancelGesture();if(Ink.undo(doc))revision++;canvas.requestPaint()}
    function redo(): void {cancelGesture();if(Ink.redo(doc))revision++;canvas.requestPaint()}
    function clear(): void {cancelGesture();commit([])}
    function editSelection(action, dx, dy): void {
        if (selected<0 || draft || erased || moveOrigin) return
        const before=doc.objects
        selected=Ink.editObject(doc,selected,action,dx,dy)
        if (before!==doc.objects) {revision++;canvas.requestPaint()}
        keys.forceActiveFocus()
    }
    function applyPreset(name): void {controller.brush=Ink.preset(name,style);if(name==='highlight')controller.tool='marker';else controller.tool='pen';cancelGesture();keys.forceActiveFocus()}
    function deleteSelection(): void {if(selected<0)return;const a=doc.objects.slice();a.splice(selected,1);selected=-1;commit(a)}
    function start(x,y): void {
        notice=""
        if (!editing) keys.forceActiveFocus()
        if (editing) {finishText();return}
        if (tool==='text') {textOrigin=Qt.point(x,y);editing=true;return}
        if (tool==='eraser') {erased=doc.objects.slice();eraseOrigin={x,y};erase(x,y);return}
        if (tool==='select') {selected=Ink.pick(doc.objects,{x,y},4);if(selected>=0)moveOrigin={x,y};canvas.requestPaint();return}
        draft=Ink.begin(tool,x,y,Date.now(),style);draftBox=Ink.bounds(draft);dirty(draftBox)
    }
    function erase(x,y): void {
        if(!erased)return
        const next={x,y}, result=Ink.eraseSweep(erased,eraseOrigin||next,next,style.width)
        eraseOrigin=next
        if(result.dirty){erased=result.objects;dirty(result.dirty)}
    }
    function update(x,y,mods,last): void {
        if(erased){erase(x,y);return}
        if(moveOrigin&&selected>=0){const old=draftBox||doc.objects[selected].box;moveOffset={x:x-moveOrigin.x,y:y-moveOrigin.y};draftBox=Ink.shiftedBox(doc.objects[selected].box,moveOffset.x,moveOffset.y);dirty(Ink.union(old,draftBox));return}
        if(!draft)return
        if(draft.points.length>=Ink.limits.points){notice="Stroke limit reached · release to finish";return}
        if((mods&Qt.ShiftModifier)&&!['pen','marker'].includes(tool)){const q=Ink.constrained(draft.points[0],x,y,tool);x=q.x;y=q.y}
        const old=draftBox, previous=draft.points[draft.points.length-1]
        if(Ink.append(draft,x,y,Date.now(),last)) {
            if(['pen','marker'].includes(tool)){const p=draft.points[draft.points.length-1],changed=Ink.union(Ink.pointBox(previous),Ink.pointBox(p));draftBox=Ink.union(old,changed);dirty(changed)}
            else {draftBox=Ink.bounds(draft);dirty(Ink.union(old,draftBox))}
        }
    }
    function finish(x,y,mods): void {
        update(x,y,mods,true)
        if(erased){commit(erased);return}
        if(moveOrigin){if(moveOffset&&(moveOffset.x||moveOffset.y)){const a=doc.objects.slice();a[selected]=Ink.translated(a[selected],moveOffset.x,moveOffset.y);commit(a)}else resetDraft();return}
        if(draft){commit(doc.objects.concat([Ink.seal(draft)]))}
    }
    function savePng(): void {
        if (exportPending || makeDirectory.running || editing) return
        cancelGesture(); exportPath=exportDir+"/annotation-"+Date.now()+".png"
        makeDirectory.command=["mkdir","-p","--",exportDir];makeDirectory.running=true
    }
    Process {
        id: makeDirectory
        onExited: code => { if (code===0){root.exportPending=true;canvas.requestPaint()}else root.notice="Could not create export directory" }
    }
    function finishText(): void {
        const text=(editor?.text ?? "").trim().slice(0,Ink.limits.text)
        if(editor)editor.text="";editing=false;keys.forceActiveFocus()
        if(text){const d=Ink.begin('text',textOrigin.x,textOrigin.y,Date.now(),style);d.text=text;commit(doc.objects.concat([Ink.seal(d)]))}
    }
    FocusScope {
        id: keys
        anchors.fill: parent
        focus: true
        Component.onCompleted: forceActiveFocus()
        Keys.onPressed: event => {
            if ((root.exportPending || makeDirectory.running) && event.key !== Qt.Key_Escape) { event.accepted=true;return }
            const ctrl=(event.modifiers&Qt.ControlModifier)!==0,shift=(event.modifiers&Qt.ShiftModifier)!==0
            if (event.isAutoRepeat && event.key!==Qt.Key_BracketLeft && event.key!==Qt.Key_BracketRight) {event.accepted=true;return}
            if(event.key===Qt.Key_Escape||(ctrl&&event.key===Qt.Key_G)){
                if(root.editing){root.cancelGesture();keys.forceActiveFocus()}
                else if(root.paletteOpen||root.helpOpen){root.paletteOpen=false;root.helpOpen=false}
                else if(root.draft||root.erased||root.moveOrigin)root.cancelGesture()
                else root.controller.close()
            } else if(ctrl&&event.key===Qt.Key_Z){if(shift)root.redo();else root.undo()}
            else if(ctrl&&event.key===Qt.Key_Y)root.redo()
            else if(ctrl&&event.key===Qt.Key_D)root.editSelection('duplicate',0,0)
            else if(ctrl&&event.key===Qt.Key_PageUp)root.editSelection('front',0,0)
            else if(ctrl&&event.key===Qt.Key_PageDown)root.editSelection('back',0,0)
            else if(!ctrl&&root.selected>=0&&[Qt.Key_Left,Qt.Key_Right,Qt.Key_Up,Qt.Key_Down].includes(event.key)){
                const step=shift?10:1
                root.editSelection('move',event.key===Qt.Key_Left?-step:event.key===Qt.Key_Right?step:0,event.key===Qt.Key_Up?-step:event.key===Qt.Key_Down?step:0)
            }
            else if(!ctrl&&event.key>=Qt.Key_1&&event.key<=Qt.Key_4)root.applyPreset(['fine','ink','bold','highlight'][event.key-Qt.Key_1])
            else if(ctrl&&event.key===Qt.Key_S)root.savePng()
            else if(ctrl&&event.key===Qt.Key_Backspace)root.clear()
            else if(event.key===Qt.Key_Delete)root.deleteSelection()
            else if(event.key===Qt.Key_C&&!ctrl&&!root.editing){root.paletteOpen=!root.paletteOpen;root.helpOpen=false}
            else if(event.key===Qt.Key_H||event.key===Qt.Key_F1){root.helpOpen=!root.helpOpen;root.paletteOpen=false}
            else if(event.key===Qt.Key_P&&!ctrl){root.cancelGesture();root.paletteOpen=false;root.helpOpen=false;root.controller.passive=true}
            else if(event.key===Qt.Key_Tab){root.toolbarShown=!root.toolbarShown;root.paletteOpen=false;root.helpOpen=false}
            else if(event.key===Qt.Key_BracketLeft)root.changeStyle('width',root.style.width-1)
            else if(event.key===Qt.Key_BracketRight)root.changeStyle('width',root.style.width+1)
            else if(!ctrl){const map={B:'pen',M:'marker',L:'line',A:'arrow',R:'rectangle',O:'ellipse',T:'text',E:'eraser',V:'select'};const name=map[event.text.toUpperCase()];if(!name)return;root.setTool(name)}
            else return
            event.accepted=true
        }
        Canvas {
            id: canvas
            anchors.fill: parent
            renderTarget: Canvas.Image
            // No timer or requestAnimationFrame loop. Qt coalesces dirty regions.
            onPaint: region => {
                if(!root.doc||!region.width||!region.height)return
                const start=Date.now(),ctx=getContext('2d'),box={x:region.x,y:region.y,w:region.width,h:region.height}
                ctx.save();ctx.beginPath();ctx.rect(box.x,box.y,box.w,box.h);ctx.clip();ctx.clearRect(box.x,box.y,box.w,box.h)
                const objects=root.erased||root.doc.objects
                for(let i=0;i<objects.length;i++){
                    if(root.moveOrigin&&root.moveOffset&&i===root.selected){
                        const offset=root.moveOffset;ctx.save();ctx.translate(offset.x,offset.y);Paint.draw(ctx,objects[i],root.inkFont,Ink.shiftedBox(box,-offset.x,-offset.y));ctx.restore();continue
                    }
                    if(Ink.overlaps(objects[i].box,box))Paint.draw(ctx,objects[i],root.inkFont,box)
                }
                if(root.draft)Paint.draw(ctx,root.draft,root.inkFont,box)
                if(root.tool==='select'&&root.selected>=0&&root.doc.objects[root.selected]){
                    const b=root.draftBox||root.doc.objects[root.selected].box;ctx.strokeStyle='#b7a4ed';ctx.lineWidth=1;ctx.setLineDash([4,4]);ctx.strokeRect(b.x,b.y,b.w,b.h);ctx.setLineDash([])
                }
                ctx.restore();root.paintCount++;root.paintMs+=Math.max(0,Date.now()-start)
            }
            onPainted: { if(root.exportPending){root.exportPending=false;root.notice=save(root.exportPath)?"Saved · "+root.exportPath:"PNG export failed"} }
            onAvailableChanged: if(available)requestPaint()
            onWidthChanged: if(available)requestPaint()
            onHeightChanged: if(available)requestPaint()
        }
        MouseArea {
            anchors.fill: parent
            enabled: !root.controller.passive && !root.exportPending && !makeDirectory.running
            acceptedButtons: Qt.LeftButton|Qt.RightButton
            cursorShape: root.tool==='text'?Qt.IBeamCursor:root.tool==='select'?Qt.OpenHandCursor:Qt.CrossCursor
            onPressed: mouse => {if(mouse.button===Qt.RightButton){root.cancelGesture();return}root.start(mouse.x,mouse.y)}
            onPositionChanged: mouse => {if(pressedButtons&Qt.LeftButton)root.update(mouse.x,mouse.y,mouse.modifiers,false)}
            onReleased: mouse => {if(mouse.button===Qt.LeftButton&&!root.editing)root.finish(mouse.x,mouse.y,mouse.modifiers)}
            onCanceled: if(!root.editing)root.cancelGesture()
        }
        // Toolbar geometry does not affect canvas size or reallocate its image.
        MotionScalar {id:reveal;destination:root.toolbarShown&&!root.controller.passive?1:0;animateInitial:true;role:"enter";animate:!root.controller.passive}
        Loader {
            id: toolbar
            anchors.horizontalCenter: parent.horizontalCenter
            y: 18-10*(1-reveal.value)
            width: Math.min(parent.width-24, item?.naturalWidth ?? parent.width-24)
            height: 48
            opacity: reveal.value
            active: !root.controller.passive && (root.toolbarShown || reveal.state.pending)
            enabled: root.toolbarShown && !root.controller.passive
            sourceComponent: Rectangle {
                readonly property real naturalWidth: toolsRow.implicitWidth+20
                radius: 15
                color: root.chrome
                border.color: Qt.alpha(Theme.text,.18)
                border.width: 1
                MouseArea {anchors.fill:parent}
                Flickable {
                    anchors.fill: parent; anchors.margins: 8; contentWidth:toolsRow.implicitWidth;contentHeight:height;clip:true
                    RowLayout {
                        id: toolsRow
                        height: parent.height;spacing:4
                        Repeater {
                            model:root.toolRows
                            IconButton {
                                required property var modelData
                                visible: !SettingsService.annotationToolLabels
                                icon:modelData[3];iconSize:16;active:root.tool===modelData[2]
                                accessibleName:modelData[1]+" ("+modelData[0]+")"
                                accessibleCheckable:true;accessibleChecked:active
                                onClicked:root.setTool(modelData[2])
                                Controls.ToolTip.visible: hovered && enabled
                                Controls.ToolTip.delay: 450
                                Controls.ToolTip.text: accessibleName
                            }
                        }
                        Repeater {
                            model:root.toolRows
                            PillButton {required property var modelData;visible:SettingsService.annotationToolLabels;text:modelData[0]+" · "+modelData[1];active:root.tool===modelData[2];onClicked:root.setTool(modelData[2])}
                        }
                        Rectangle {width:26;height:26;radius:13;color:root.style.color;border.color:Theme.text;MouseArea{anchors.fill:parent;onClicked:{root.paletteOpen=!root.paletteOpen;root.helpOpen=false}}}
                        IconButton {icon:"󰆝";accessibleName:"Undo";enabled:!!root.doc&&root.revision>=0&&root.doc.undo.length>0;onClicked:root.undo()}
                        IconButton {icon:"󰑎";accessibleName:"Redo";enabled:!!root.doc&&root.revision>=0&&root.doc.redo.length>0;onClicked:root.redo()}
                        PillButton {text:"Present";onClicked:{root.cancelGesture();root.controller.passive=true;root.paletteOpen=false;root.helpOpen=false}}
                        PillButton {text:"?";onClicked:{root.helpOpen=!root.helpOpen;root.paletteOpen=false}}
                        IconButton {icon:"󰅖";accessibleName:"Close annotation";onClicked:root.controller.close()}
                    }
                }
            }
        }
        MotionScalar {id:paletteMotion;destination:root.paletteOpen&&!root.controller.passive?1:0;role:"enter";animate:!root.controller.passive}
        MotionScalar {id:helpMotion;destination:root.helpOpen&&!root.controller.passive?1:0;role:"enter";animate:!root.controller.passive}
        Loader {
            id: paletteLoader
            active:!root.controller.passive && (root.paletteOpen || paletteMotion.state.pending)
            opacity:paletteMotion.value
            enabled:root.paletteOpen
            anchors.top:toolbar.bottom;anchors.topMargin:8;anchors.horizontalCenter:parent.horizontalCenter
            sourceComponent: Rectangle {
                width:Math.min(keys.width-24,440);height:column.implicitHeight+24;radius:15;color:root.chrome;border.color:Qt.alpha(Theme.text,.18)
                MouseArea{anchors.fill:parent}
                ColumnLayout {
                    id:column;anchors.fill:parent;anchors.margins:12;spacing:6
                    RowLayout {
                        Repeater {
                            model:['#ff637d','#ffa94d','#ffd43b','#51cf66','#22b8cf','#748ffc','#da77f2','#ffffff','#111111']
                            Rectangle {required property string modelData;Layout.fillWidth:true;implicitWidth:30;implicitHeight:30;radius:8;color:modelData;border.width:root.style.color===modelData?3:1;border.color:Theme.text;MouseArea{anchors.fill:parent;onClicked:root.changeStyle('color',modelData)}}
                        }
                    }
                    RowLayout {
                        Repeater {model:[["Fine","fine"],["Ink","ink"],["Bold","bold"],["Highlight","highlight"]];PillButton {required property var modelData;text:modelData[0];Layout.fillWidth:true;onClicked:root.applyPreset(modelData[1])}}
                    }
                    RowLayout {
                        Text {text:"Custom color";color:Theme.text}
                        Controls.TextField {id:hex;Layout.fillWidth:true;text:root.style.color;maximumLength:7;selectByMouse:true;Keys.onEscapePressed:{root.paletteOpen=false;keys.forceActiveFocus()}
                            onAccepted:{root.changeStyle('color',text);keys.forceActiveFocus()}}
                        PillButton {text:"Apply";onClicked:{root.changeStyle('color',hex.text);keys.forceActiveFocus()}}
                    }
                    Repeater {
                        model:[["R",0,"#ff637d"],["G",1,"#51cf66"],["B",2,"#748ffc"]]
                        RowLayout {
                            required property var modelData
                            Text {text:modelData[0];color:modelData[2];Layout.preferredWidth:20}
                            Controls.Slider {Layout.fillWidth:true;from:0;to:255;stepSize:1;value:parseInt(root.style.color.slice(1+modelData[1]*2,3+modelData[1]*2),16);onMoved:{const pos=1+modelData[1]*2;root.changeStyle("color",root.style.color.slice(0,pos)+Math.round(value).toString(16).padStart(2,"0")+root.style.color.slice(pos+2))}}
                        }
                    }
                    Repeater {
                        model:[['width','Brush width',1,40,1],['opacity','Opacity',0.1,1,0.05],['smoothing','Streamline',0,0.85,0.05],['thinning','Pressure thinning',0,0.85,0.05],['fontSize','Text size',12,96,1],['markerAlpha','Marker opacity',0.1,1,0.05],['shapeFill','Shape fill',0,1,0.05]]
                        RowLayout {
                            required property var modelData
                            Layout.fillWidth:true
                            Text {text:modelData[1];color:Theme.text;Layout.preferredWidth:110}
                            Controls.Slider {Layout.fillWidth:true;from:modelData[2];to:modelData[3];stepSize:modelData[4];value:root.style[modelData[0]];onMoved:root.changeStyle(modelData[0],value)}
                            Text {text:Math.round(root.style[modelData[0]]*100)/100;color:Theme.text;Layout.preferredWidth:35}
                        }
                    }
                    RowLayout {
                        PillButton {text:"Reset brush";onClicked:root.controller.brush=Ink.settings({})}
                        PillButton {text:"Save defaults";onClicked:{root.controller.saveBrush();root.notice="Brush defaults saved to active profile"}}
                        PillButton {text:"Done";onClicked:{root.paletteOpen=false;keys.forceActiveFocus()}}
                    }
                }
            }
        }
        Loader {
            active:!root.controller.passive && (root.helpOpen || helpMotion.state.pending)
            opacity:helpMotion.value
            enabled:root.helpOpen
            anchors.top:toolbar.bottom;anchors.topMargin:8;anchors.horizontalCenter:parent.horizontalCenter
            sourceComponent: Rectangle {
                width:Math.min(keys.width-24,390);height:helpText.implicitHeight+30;radius:15;color:root.chrome;border.color:Qt.alpha(Theme.text,.18)
                MouseArea{anchors.fill:parent}
                Text {id:helpText;anchors.fill:parent;anchors.margins:15;color:Theme.text;wrapMode:Text.WordWrap;text:"B pen · M marker · L line · A arrow\nR rectangle · O ellipse · T text · E eraser\nV select / move · C color and brush\n[ / ] width · Shift constrain shapes\nCtrl+Z undo · Ctrl+Shift+Z redo\nDelete selection · Ctrl+Backspace clear (undoable)\nCtrl+D duplicate · Ctrl+PgUp/PgDn layer order\nArrows nudge · Shift+arrows 10px · 1–4 brush presets\nCtrl+S save transparent PNG\nTab toolbar · H help · P present (Super+A returns)\nEsc / Ctrl+G close\nText: Ctrl+Enter commit · Esc cancel"}
            }
        }
        Loader {
            id:textLoader
            active:root.editing
            onLoaded: if(item)item.field.forceActiveFocus()
            x:Math.min(Math.max(4,root.textOrigin.x),Math.max(4,keys.width-width-4));y:Math.min(Math.max(4,root.textOrigin.y),Math.max(4,keys.height-height-4))
            width:Math.min(450,keys.width-8);height:Math.min(170,keys.height-8)
            sourceComponent: Rectangle {
                property alias field: editor
                radius:12;color:Theme.island;border.color:root.style.color
                Controls.TextArea {
                    id:editor;anchors.left:parent.left;anchors.right:parent.right;anchors.top:parent.top;anchors.bottom:textActions.top;anchors.margins:8;color:root.style.color;font.family:root.inkFont;font.pixelSize:root.style.fontSize;wrapMode:TextEdit.NoWrap;placeholderText:"Write annotation…";background:null
                    Keys.priority:Keys.BeforeItem
                    Keys.onPressed:event=>{
                        if(event.key===Qt.Key_Escape||(event.key===Qt.Key_G&&(event.modifiers&Qt.ControlModifier))){root.cancelGesture();keys.forceActiveFocus();event.accepted=true}
                        else if((event.key===Qt.Key_Return||event.key===Qt.Key_Enter)&&(event.modifiers&Qt.ControlModifier)){root.finishText();event.accepted=true}
                        else if(text.length>=Ink.limits.text&&event.text.length>0){event.accepted=true}
                    }
                    onTextChanged:if(text.length>Ink.limits.text)text=text.slice(0,Ink.limits.text)
                }
                Row {id:textActions;anchors.bottom:parent.bottom;anchors.right:parent.right;anchors.margins:6;spacing:6
                    PillButton {text:"Cancel";onClicked:{root.cancelGesture();keys.forceActiveFocus()}}
                    PillButton {text:"Place text";active:true;onClicked:root.finishText()}
                }
            }
        }
        Text {anchors.bottom:parent.bottom;anchors.horizontalCenter:parent.horizontalCenter;anchors.bottomMargin:18;color:Theme.text;text:root.notice||"B pen · C color · T text · H help · Esc close";visible:root.toolbarShown && !root.controller.passive && (SettingsService.annotationHints || root.notice!=="");width:Math.min(parent.width-24,implicitWidth);elide:Text.ElideMiddle;font.pixelSize:12;style:Text.Outline;styleColor:Theme.island}
    }
}
