import QtQuick
import QtTest
import "../../desktop/SpectrumPolicy.js" as Spectrum
TestCase {
    name: "SpectrumPolicy"
    function test_bounds() {
        const boxes = Spectrum.boxes(1920, 1080, {depth:100,inset:5})
        compare(boxes.length, 4)
        compare(boxes[2].y, 105)
        compare(boxes[2].height, 870)
    }
    function test_envelope() {
        const frame = Spectrum.zero().map(() => 1)
        const result = Spectrum.response(frame, Spectrum.zero(), Spectrum.zero(), {attack:0}, 33)
        verify(result.audible)
        compare(result.bands.length, 64)
        verify(result.bands.every(value => value >= 0 && value <= 1))
    }
}
