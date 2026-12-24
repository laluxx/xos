import QtQuick
import QtTest
import "../../desktop/SpectrumPolicy.js" as Spectrum
import "../../theme/MorphGeometry.js" as Morph

TestCase {
    name: "ContinuousPerimeter"
    when: windowShown
    width: 400; height: 240
    function test_closedPath() {
        const options=Spectrum.normalise({contourStyle:"ribbon",contourDetail:64})
        const basis=Spectrum.contourBasis(width,height,options)
        const mesh=Spectrum.contourMesh(basis,width,height,Spectrum.sample(),options)
        compare(mesh.outer.length,65)
        compare(mesh.outer[0].x,mesh.outer[64].x)
        compare(mesh.outer[0].y,mesh.outer[64].y)
        compare(mesh.ribbon.length,131)
    }
    function test_inertialReversal() {
        const a=Morph.tick(Morph.segment(Morph.stationary({width:100,height:20}),{width:500,height:150},400,[],"Linear"),100)
        const b=Morph.segment(a,{width:100,height:20},100,[],"Linear")
        compare(b.shown.width,a.shown.width)
        verify(Morph.tick(b,1).shown.width>a.shown.width)
        compare(Morph.tick(b,100).shown.width,100)
    }
}
