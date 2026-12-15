import QtQuick
import QtTest
import "../../components/DesktopFocus.js" as Focus
import "../../components/LauncherMetrics.js" as Metrics
import "../../components/UniversalSearch.js" as Search

TestCase {
    name: "Cycle16Policies"
    function test_desktop_target() {
        compare(Focus.screenFor({"DP-1": {}, "HDMI-A-1": {}}, "DP-1", "HDMI-A-1"), "DP-1")
        compare(Focus.screenFor({}, "DP-1", ""), "")
        verify(Focus.shouldLeave("workspacev2", ""))
    }
    function test_metrics() {
        compare(Metrics.density("normal").row, 57)
        compare(Metrics.width(900), 800)
        compare(Metrics.iconPixels(38, 1.25), 48)
    }
    function test_history() {
        compare(Search.cleanRecent(['["app","kitty.desktop"]','["clip","private"]']).length, 1)
    }
}
