import QtQuick
import QtTest
import "../../theme/MotionTokens.js" as Tokens
import "../../theme/MorphGeometry.js" as Morph

TestCase {
    name: "SemanticMotionPolicy"
    function test_override_and_inheritance() {
        const v = Tokens.editOverride({}, "geometry", "scale", 50)
        compare(Tokens.resolvedDuration("geometry", true, 1, 380, v), 250)
        compare(Tokens.resolvedDuration("feedback", true, 1, 140, v), 200)
        compare(Tokens.resolvedDuration("geometry", true, 0, 380, v), 0)
        compare(Object.keys(Tokens.editOverride(v, "geometry", "scale", null)).length, 0)
    }
    function test_reversal() {
        const a = Qt.size(100, 40), b = Qt.size(900, 600)
        const current = Qt.size(Morph.coordinate(a.width, b.width, .25), Morph.coordinate(a.height, b.height, .25))
        compare(Morph.duration(current, a, a, b, 500, true), 125)
        compare(Morph.coordinate(current.width, a.width, 0), current.width)
        compare(Morph.coordinate(current.height, a.height, 1), a.height)
    }
}
