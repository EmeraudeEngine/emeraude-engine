## The direct effects: live values, and when one starts a pass (2026-12-23)

The display effects of the scene's stack, then the lens effects of the camera, are drawn after the chain.
`DirectPostProcessEffect` is what a camera or a stack lists; `MergedPostProcessEffect` is its C++ family, whose effects
append their GLSL to a shared shader. The other family, effects written in a file: [topic 48](48-effects-written-in-a-file.md). Lot 3 of [`saphir-v2-proposal.md`](../../../saphir-v2-proposal.md).

### Values are live

An effect splits what it is in two (`captureState()`, once per frame, on the render thread):

- its **structure**, a number that selects the code (a mode, an optional step): it is in the program's key;
- its **values**, at most `MergedEffectState::MaxValues` floats, read by the shader from a uniform block (`ubEffects`, set 0,
  binding 4). Changing one never compiles anything.

A setter may be called from any thread while the effect is on screen (`LiveValue`, a relaxed atomic per value: two values set
together may show one frame apart). A non-finite value is refused with a warning.

⚠️ Until 2026-12-23 the values were GLSL literals and the key was the effect's `cacheIdentity()`: a setter called once the
program existed changed NOTHING on screen (`sprite`, `ColorGrading`: brightness +0.5 and saturation 0 left the image at 52.5,
a new effect with the same values gave 156.8). Now 162.5 against 162.4.

- A step whose value decides whether it runs (gamma, hue, white balance, levels) is an `if` in the shader, never a structure.
- `DustAndHair` caps its counts (`MaxCount`, 256): they bound a loop per pixel.
- A disabled lens or display effect is not drawn (its state was ignored before).

### When an effect starts a pass

`PostProcessor::prepareDirectPostProcessEffects()` merges the effects into one pass as long as each works on the pixel the
previous one left. An effect that replaces that pixel by its own reading of the image (`overrideFragmentFetching()`: `FXAA`,
`FXAASharpen`, `ChromaticAberration`, `Pixelation`, `VerticalJitter`) **starts a new pass** when others come before it, and
reads their result. Every pass but the last goes to a working image, outside the final render pass; the last one is drawn by
`executeDirectPostProcessEffects()`.

⚠️ Until 2026-12-23 all of them shared one shader and one source image, so such an effect ERASED the ones before it without an
error. `FXAASharpen` is in every stack: 8 of the 13 camera presets (Vintage, Super 8, the three "Analog 80s", Golden Hour, Blue
Hour, Retro 8 bits) had neither anti-aliasing nor sharpening, and Vintage had lost its chromatic aberration to its jitter.
Two `FXAASharpen` did not compile, and the image lost all its effects.

| | |
|---|---|
| Passes | One, plus one per overriding effect that is not the first: 2 for those presets, 3 for Vintage |
| Working images | One, two from three passes on; `A2B10G10R10`, 4 bytes per pixel (8 MB in 1080p, 59 MB in 5120 × 2880), made when first needed, retired after 600 frames without use |
| Cost of a pass | About 0.01 ms (RTX 3070 Ti, Release, 1280 × 720, 0 validation layer): `DirectEffects` 0.038 + `FinalComposite` 0.011, against 0.040 in one pass; two more passes 0.048 + 0.011 |
| Reference | Unreal and Unity draw FXAA apart from the pass that holds their chromatic aberration |

An effect that reads its NEIGHBOURS and keeps the pixel (`PhosphorBloom`, `ChromaBleeding`, `SignalGhosting`, `VHSAberration`,
`Sharpen`) stays merged: its halo or ghost comes from the image at the entry of the pass (owner decision, 2026-12-23: the exact
form would cost up to five passes for the tape styles and change their tuned look).

### Failures

A program that cannot be generated draws its pass without its effects. Working images or descriptor sets that cannot be made:
the first pass alone is drawn, in the final one, with one error per episode.

### Verified

Linux, RTX 3070 Ti, 0 `VUID-`, the layer loaded: the generated GLSL of 36 variants identical to the one before, once the values
are put back. Saturation 0, then `Pixelation(1)`, then `VerticalJitter(0)`: grey (mean channel spread 0.00), in colour before
(15.6 and 18.6). Two `FXAASharpen`: drawn. The 13 presets: drawn, no error.
macOS (Apple M6, MoltenVK 1.4.2), engine `develop` 07e369bd: the same 20 cases, grey 0.00, 0 `VUID-`; `DirectEffects` + `FinalComposite`
about 0.021 ms without an effect, 0.034 with one more pass, 0.044 with two (Release, 1280 × 720, 3 launches).
Windows (RTX 3500 Ada, driver 597.34), same head: the same 20 cases, 2 launches, grey 0.00, 0 `VUID-`. Values set from another thread while
the effect is drawn, under ThreadSanitizer (Linux, llvmpipe): 0 report. Not verified: AMD.
