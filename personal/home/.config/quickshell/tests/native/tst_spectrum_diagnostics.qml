import QtQuick
import QtTest
import "../../desktop/SpectrumDiagnostics.js" as Diagnostics
import "../../desktop/SpectrumPolicy.js" as Spectrum

TestCase {
    name: "SpectrumDiagnostics"
    function test_surfaceLifecycle() {
        const state = Diagnostics.create()
        const strips = Spectrum.studioBoxes(1920,1080,{glowStrength:50},[],"DP-1")
        const token = Diagnostics.register(state, Diagnostics.resources(strips,true,1,Spectrum.effectPlan))
        compare(Diagnostics.summary(state,0).resources.glowLayers,4)
        Diagnostics.update(state,token,Diagnostics.resources(strips,false,1,Spectrum.effectPlan))
        compare(Diagnostics.summary(state,0).resources.shaderPasses,0)
        compare(Diagnostics.summary(state,0).resources.surfaces,1)
        Diagnostics.remove(state,token)
        compare(Diagnostics.summary(state,0).resources.surfaces,0)
    }
    function test_frameHistogram() {
        const state = Diagnostics.create()
        Diagnostics.observeClock(state, 6.94)
        Diagnostics.observeClock(state, 16.67)
        compare(Diagnostics.summary(state,0).clock.p95UpperMs,17)
        compare(Diagnostics.summary(state,0).clock.samples,2)
    }
}
