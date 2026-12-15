import QtQuick
import QtTest
import "../../desktop/SpectrumPolicy.js" as Policy

TestCase {
    name: "ContinuousContour25"
    function test_partial() {
        const o=Policy.normalise({composition:"contour",left:false,top:false})
        verify(Policy.contourAvailable(o,1920,1080))
        const basis=Policy.contourBasis(1920,1080,o)
        const sections=Policy.contourSections(basis)
        let count=0
        for(const edge of ["top","right","bottom","left"]) count+=sections[edge].length-1
        compare(count,basis.length)
    }
    function test_tiles() {
        const o=Policy.normalise({contourDepth:55})
        const tiles=Policy.contourTiles(1920,1080,o)
        compare(tiles.length,4)
        verify(tiles.reduce((total,t)=>total+t.width*t.height,0)<1920*1080)
    }
}
