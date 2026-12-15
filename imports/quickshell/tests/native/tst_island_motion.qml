import QtQuick
import QtTest
import "../../theme/MorphGeometry.js" as M
import "../../components/IslandMotion.js" as P

Item {
    width: 320; height: 160
    property var geometryState: M.stationary({width:100,height:40})
    property var reveal: P.settled(0)
    property var samples: ({values:[],cursor:0,count:0})
    FrameAnimation {
        id: driver
        running: geometryState.pending || reveal.running
        onTriggered: {
            const dt=frameTime*1000
            P.record(samples,dt,128)
            if (geometryState.pending) geometryState=M.tick(geometryState,dt)
            if (reveal.running) reveal=P.advance(reveal,dt)
        }
    }
    Rectangle { width: geometryState.shown.width; height: geometryState.shown.height; opacity: reveal.value }
    TestCase {
        name: "IslandMotionClock"
        when: windowShown
        function test_interruption_and_idle() {
            geometryState=M.retarget(geometryState,{width:280,height:140},180,[],"OutCubic")
            reveal=P.start(reveal,1,120,true)
            tryVerify(()=>samples.count>1,1000)
            const prior=geometryState.shown.width
            geometryState=M.retarget(geometryState,{width:100,height:40},100,[],"Linear")
            compare(geometryState.shown.width,prior)
            reveal=P.start(reveal,0,80,false)
            tryCompare(driver,"running",false,1500)
            compare(geometryState.shown.width,100)
            compare(reveal.value,0)
            const count=samples.count
            wait(70)
            compare(samples.count,count)
            verify(count>1)
        }
        function test_reduced_motion() {
            geometryState=M.retarget(geometryState,{width:200,height:60},0,[],"Linear")
            reveal=P.start(reveal,1,0,true)
            compare(driver.running,false)
            compare(geometryState.shown.width,200)
            compare(reveal.value,1)
        }
    }
}
