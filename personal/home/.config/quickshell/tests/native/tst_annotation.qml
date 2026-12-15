import QtQuick
import QtTest
import "../../annotation/InkPolicy.js" as Ink
import "../../annotation/InkPaint.js" as Paint
TestCase {
    name: "AnnotationInk"
    when: windowShown
    function test_qml_runtime_policy() {
        const s=Ink.begin("pen",2,2,0,{width:6})
        for(let i=1;i<100;i++)Ink.append(s,i*3,10,i*4,false)
        const o=Ink.seal(s)
        verify(o.chunks.length>1)
        const d=Ink.document();verify(Ink.commit(d,[o]));verify(Ink.undo(d));compare(d.objects.length,0);verify(Ink.redo(d));compare(d.objects.length,1)
    }
    function test_canvas() {
        const s=Ink.begin("marker",10,10,0,{width:5})
        Ink.append(s,60,10,20,true)
        canvas.ink=Ink.seal(s);canvas.requestPaint();tryCompare(canvas,"paintedOnce",true,3000)
    }
    Canvas {
        id:canvas;width:80;height:30
        property var ink:null
        property bool paintedOnce:false
        onPaint: {if(ink){const ctx=getContext("2d");Paint.draw(ctx,ink,"sans-serif",{x:0,y:0,w:width,h:height});paintedOnce=true}}
    }
}
