import QtQuick
import QtTest
import "../../desktop/SpectrumPolicy.js" as Spectrum
import "../../theme/MorphGeometry.js" as Morph
import "../../desktop" as Desktop

TestCase {
    name: "ContinuousPerimeter"
    when: windowShown
    width: 400; height: 240
    Desktop.SpectrumContour {
        id: contour
        width: 400; height: 240
        options: Spectrum.normalise({contourStyle:"ribbon",contourDetail:64})
        bands: Spectrum.sample()
    }
    function test_closedPath() {
        compare(contour.outer.length,65)
        compare(contour.outer[0].x,contour.outer[64].x)
        compare(contour.outer[0].y,contour.outer[64].y)
        compare(contour.mesh.ribbon.length,131)
    }
    function test_inertialReversal() {
        const a=Morph.tick(Morph.segment(Morph.stationary({width:100,height:20}),{width:500,height:150},400,[],"Linear"),100)
        const b=Morph.segment(a,{width:100,height:20},100,[],"Linear")
        compare(b.shown.width,a.shown.width)
        verify(Morph.tick(b,1).shown.width>a.shown.width)
        compare(Morph.tick(b,100).shown.width,100)
    }
}
