import QtQuick
import QtTest
import "../../components/RenderDemand.js" as Demand

TestCase {
    name: "RenderDemand27"
    function test_hidden() {
        verify(!Demand.barFace(true,true,1,-80,-80,35))
        verify(Demand.barFace(true,true,1,-80,-80,100))
        verify(Demand.barWindow(false,true,false))
        verify(!Demand.dockContent(true,false,1))
        verify(Demand.desktopContent(true,true,true))
    }
    function test_shadow() {
        compare(Demand.shadowHeight(2160,40,40,90),256)
        compare(Demand.shadowHeight(100,90,160,50),100)
    }
}
