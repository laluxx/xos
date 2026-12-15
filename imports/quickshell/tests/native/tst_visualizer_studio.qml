import QtQuick
import QtTest
import "../../desktop/SpectrumPolicy.js" as Spectrum
TestCase {
    name: "VisualizerStudio"
    function test_inheritance() {
        const rows = [ {monitor:"",edge:"top",values:{depth:150}},
                       {monitor:"DP-1",edge:"",values:{depth:90}},
                       {monitor:"DP-1",edge:"top",values:{depth:45}} ]
        compare(Spectrum.edgeOptions({},rows,"DP-1","top").depth,45)
        compare(Spectrum.edgeOptions({},rows,"DP-2","top").depth,150)
        const reset = Spectrum.editOverride(rows,"DP-1","top","depth",undefined)
        compare(Spectrum.edgeOptions({},reset,"DP-1","top").depth,90)
        compare(rows.length,3)
    }
    function test_roundtrip() {
        const state = Spectrum.snapshot({palette:"artwork"},[])
        const imported = Spectrum.importPreset(Spectrum.exportPreset("Test",state))
        verify(imported !== null)
        verify(Spectrum.sameSnapshot(state,imported))
        compare(Spectrum.importPreset("{}"),null)
    }
    function test_asymmetric_geometry() {
        const rows = [{monitor:"",edge:"top",values:{depth:200}},
                      {monitor:"",edge:"bottom",values:{depth:100}}]
        const boxes = Spectrum.studioBoxes(1000,600,{inset:5},rows,"DP-1")
        compare(boxes[0].height,200)
        compare(boxes[1].height,100)
        compare(boxes[2].y,205)
        compare(boxes[2].height,290)
    }
}
