import QtQuick
import QtTest
import "../../desktop/SpectrumPolicy.js" as Spectrum
TestCase {
    name: "SpectrumEffects"
    function test_reflection() {
        const top = Spectrum.effectPlan("top", 640, 100, {reflectionStrength:50, reflectionDepth:25})
        compare(top.main.y, 25)
        compare(top.main.height, 75)
        compare(top.mirror.height, 25)
        verify(top.reflect)
        const right = Spectrum.effectPlan("right", 100, 640, {reflectionStrength:50, reflectionDepth:25})
        compare(right.mirror.x, 75)
        compare(right.main.width, 75)
    }
    function test_recipe() {
        const next = Spectrum.applyEffectRecipe({depth:225,top:false}, "halo")
        compare(next.depth,225)
        compare(next.top,false)
        compare(next.glowQuality,50)
        compare(Spectrum.effectRecipeName(next),"halo")
    }
    function test_ribbon() {
        const value = Spectrum.scaledBands([0.5],50,55)[0]
        fuzzyCompare(Math.pow(value,0.55), Math.pow(0.5,0.55)*0.5, 0.000001)
    }
}
