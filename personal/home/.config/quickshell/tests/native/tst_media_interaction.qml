import QtQuick
import QtTest
import "../../components/MediaInteraction.js" as Media

TestCase {
    name: "MediaInteraction"
    function test_scrub() {
        compare(Media.fraction(25, 100), 0.25)
        compare(Media.fraction(20, 0), null)
        compare(Media.commit("a", "b", 0.25, true), null)
        compare(Media.commit("a", "a", 0.25, true), 0.25)
        compare(Media.commit("a", "a", 0.25, false), null)
    }
    function test_relative() {
        compare(Media.seekTarget(10, 100, -20), 0)
        compare(Media.seekTarget(90, 100, 20), 1)
        compare(Media.clock(3661), "1:01:01")
        compare(Media.nextIndex(3, 0, -1), 2)
    }
}
