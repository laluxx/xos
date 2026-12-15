import QtQuick
import QtTest
import "../../desktop/AudioDynamics.js" as Dynamics
import "../../desktop/SpectrumPolicy.js" as Policy
TestCase {
    name: "AudioDynamics26"
    function test_gain() {
        const o=Policy.normalise({audioAdaptive:true,audioMaxGain:180})
        let state=Dynamics.create()
        for(let i=0;i<400;i++) state=Dynamics.advance(state,new Array(64).fill(.1),o,33).state
        verify(Math.abs(state.gain-1.8)<.002)
    }
    function test_profiles() {
        const o=Policy.profileOptions({top:false,scope:"focused"},"aurora")
        compare(o.top,false);compare(o.scope,"focused");compare(Policy.activeProfile(o),"aurora")
        compare(Policy.phaseTarget(90,0),100)
    }
}
