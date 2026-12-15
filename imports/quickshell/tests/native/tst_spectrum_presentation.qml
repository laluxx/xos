import QtQuick
import QtTest
import "../../desktop/SpectrumPolicy.js" as Spectrum

TestCase {
    name: "SpectrumPresentation"
    when: windowShown
    property var presentationOptions: Spectrum.normalise({blendTime:32, peaks:true})
    property var presentationState: Spectrum.settled()
    FrameAnimation {
        running: presentationState.pending
        onTriggered: presentationState = Spectrum.advance(presentationState, frameTime * 1000, presentationOptions)
    }
    function test_nativeClockSettles() {
        const bands = Spectrum.zero().map(() => 0.8)
        const target = Spectrum.frame(bands, bands, true)
        presentationState = Spectrum.retarget(Spectrum.settled(), target, presentationOptions)
        verify(presentationState.pending)
        tryVerify(() => !presentationState.pending, 2000)
        compare(presentationState.shown.bands[0], 0.8)
    }
    function test_retargetWithoutJump() {
        const target = Spectrum.frame(Spectrum.zero().map(() => 1), Spectrum.zero().map(() => 1), true)
        const first = Spectrum.advance(Spectrum.retarget(Spectrum.settled(), target, presentationOptions), 8, presentationOptions)
        const next = Spectrum.retarget(first, Spectrum.frame(Spectrum.zero(), Spectrum.zero(), true), presentationOptions)
        compare(next.shown.bands[0], first.shown.bands[0])
        compare(Spectrum.advance(next, 32, presentationOptions).shown.bands[0], 0)
    }
}
