import QtQuick
import QtTest
import "../../components/ArtworkPalette.js" as Palette
TestCase {
    name: "ArtworkPalette"
    function test_transition() {
        const mixed = Palette.mix([0,0,0],[1,1,1],0.5)
        fuzzyCompare(mixed[0],0.735356983,0.000001)
        compare(Palette.committed([],"new","old"),"old")
        compare(Palette.committed([],"","old"),"")
    }
    function test_contrast() {
        const inks = Palette.select([{rgb:[10,10,10],weight:1}],[[0.1,0.4,0.8],[0.5,0.6,0.9]],[0,0,0])
        verify(inks.every(c => Palette.contrast(c,[0,0,0]) >= 3))
        verify(inks.every(c => Palette.contrast(c,Palette.foreground(c)) >= 4.5))
    }
}
