## The metering of the auto-exposure (2027-01-02)

What the auto-exposure measures, and on which pixels. What it does with the measure (the key, the ISO, then the shutter):
[topic 23](23-background-photometric-contract-the-sky-is-a-light-source-au.md). Code: `Effects/Camera/LuminanceHistogram.{hpp,cpp}`, `AdaptationFragmentShader` in
`Effects/Camera/ToneMapping.cpp`.

### The mechanism

1. **The histogram.** One compute dispatch (16 × 16 workgroups) reads EVERY texel of the scene colour once, turns it back into nits (÷ E_pre) and files it by the logarithm of its luminance:
   256 bins from 1e-4 nit to e^16 nits (8.9 million), 0.14 EV each. Each bin also sums where its texels stand inside it, in 64 steps, so the width of a bin does not show in the result.
2. **Two kinds of texels weigh nothing**, and are counted apart: the BLACK ones (1e-4 nit or less) and the INVALID ones (a colour that is not a number). An infinite colour is filed in the last bin.
3. **The average.** The adaptation pass takes the lit texels between two percentiles of their luminance, 10 and 90 by default, and averages the logarithm. A bin across a percentile counts for its part inside.
4. **The adaptation**, unchanged: an exponential step toward the measure, 2.0 /s when the scene brightens, 1.5 /s when it darkens, in a 1 × 1 `R32G32_SFLOAT` history.
5. **Nothing lit**: the history is HELD. On a history that never saw light, the first lit frame sets it at once instead of approaching it: no white flash when a level starts on a black screen.

`Camera::setMeteringPercentiles(low, high)` sets the two percentiles of a camera, clamped to [0, 99] and [low + 1, 100]; `Camera.getState` answers them (`exposure.meteringLowPercentile`, `meteringHighPercentile`).
The console sets them live: `Camera.setMeteringPercentiles(entity, component, lowest, highest)`, which REFUSES what the C++ setter clamps.

### Why (owner decisions, 2027-01-02)

Until then the picture was reduced by half, then by 4 per pass, down to one texel, each tap floored at 1e-4 nit. Two defects:

- **A black background pulled the exposure**: each black pixel counted for seven orders of magnitude under a lit ground. A ground under 5000 lx with no sky metered 0.156 nit and was drawn white.
- **The level depended on the resolution**: a level that is not exactly 4 × the next one leaves texels no tap reads. Simulated on the chain's own sizes, 77 % of the picture was never read at 1280 × 720 and 56 % at 1920 × 1080,
  not the same parts: the atrium metered +0.53 EV from one to the other. The simulation gave the engine's own figures on six still scenes within 2 %.

The owner chose the histogram ("Histogramme"), the black pixels left out ("Ils ne comptent pas") and the 10 and 90 percentiles, a setting of the camera ("De 10 à 90 %").

Unreal Engine 5 and Unity HDRP meter on a histogram with two percentiles too (10 and 90 by default in
[Unreal's camera settings](https://docs.unrealengine.com/5.0/en-US/PythonAPI/class/CameraExposureSettings.html)). Equal on the mechanism; a percentile alone does not save a small object in the void, the black
texels left out do.

### Measured

Run [`2027-01-02-rtx-3070-ti-luminance-histogram-metering`](../../../rundb/2027-01-02-rtx-3070-ti-luminance-histogram-metering.md): the values before and after, the two resolutions, the black picture, the percentiles, the GPU cost.
On macOS and Windows: runs [`2027-01-02-apple-m6-histogram-metering-and-wet-sand`](../../../rundb/2027-01-02-apple-m6-histogram-metering-and-wet-sand.md) and
[`2027-01-02-rtx-3500-ada-histogram-metering-and-wet-sand`](../../../rundb/2027-01-02-rtx-3500-ada-histogram-metering-and-wet-sand.md): the same nits in the same lane, +0.05 and +0.01 ms.

### ⚠️ Traps

- **A meter places what it sees on middle grey.** A white ground alone in the void is drawn grey (102 / 255), not white: the same as a real light meter on a white sheet. `setExposureCompensation()` is the answer, as with a real camera.
- **Few lit texels decide alone.** When 99 % of the picture is black, the exposure is that of the remaining 1 %: stars, a lamp far away. Their size in pixels follows the resolution, and so does the measure of a night sky.
- **The histogram must add up**: bins + black + invalid = the texels read. The reader refuses one that does not (a corrupt read of the video memory) and holds the history. `ToneMapping::meteredRejectedCount()` counts those frames AND the
  frames with an invalid texel; a black picture is not one of them.
- **No `isnan()` / `isinf()` in these shaders**: Metal compiles with fast math, under which they may be folded away. The histogram reads the exponent bits, the history is tested by a range (`docs/caution-points.md` § *the auto-exposure EMA had no
  sanitisation*).
- **One buffer for all the frames in flight**: they run in order on the graphics queue, and `record()` waits for the previous reader. Recording it on another queue would need one buffer per frame.

### Known gaps

- No weight by the place in the picture (a spot, the centre, a mask): Unity HDRP has them.
- No curve of the compensation by the scene's luminance: both engines have one, to keep a night dark.
