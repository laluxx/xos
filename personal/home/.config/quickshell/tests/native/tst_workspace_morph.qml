import QtQuick
import QtTest
import "../../components/WorkspaceMorph.js" as Morph
TestCase {
    name: "WorkspaceMorph"
    function test_retarget() {
        let state = Morph.advance(Morph.stationary("dots"),"kanji",50,250)
        let retarget = Morph.advance(state,"rings",0,250)
        compare(retarget.x,state.x)
        compare(retarget.v,state.v)
        for(let i=0;i<120;i++) retarget=Morph.advance(retarget,"rings",8.3,250)
        compare(retarget.x,Morph.stationary("rings").x)
        verify(!retarget.pending)
    }
    function test_sparse() {
        compare(Morph.candidates(0,3,[999999],2,999999),[1,2,3,999999])
    }
}
