# Emission ramps — what a fire emits against its heat (2026-12-25)

> Lot 2 of the item `fire-and-explosion-volumes`. What draws with a ramp: the flame (doc 49). The ramps of a frame travel in one
> small HDR texture, a row each: the colour at a luminance of 1, and the base-2 logarithm of that luminance, which the contrast of a
> volume multiplies in the shader.

A volume that burns holds a temperature, never a colour. The ramp turns it into light. The calculation is emeraude-base's
(`PixelFactory::EmissionRamp` and `blackBodyLight()`, base source-tree doc 39); the engine adds the file.

**Owner decisions:**
- one small HDR texture for all the ramps, one row of 256 texels per ramp, one fetch per step (2026-12-24);
- lumens first: the author gives a luminous power, the ramp only shares it out between the hot and the cold (2026-12-24);
- the black body keeps its real contrast, a value per volume softens it (2026-12-25);
- an artist's ramp is a named file, shared by several fires; no second way through the code (2026-12-25).

## The file

`Graphics::EmissionRampResource`, data store `EmissionRamps`, container "Emission ramp manager":

```json
{
	"Stops": [
		{ "Heat": 0.0, "Color": [1.0, 0.0, 0.0], "Luminance": 0.0 },
		{ "Heat": 0.4, "Color": [1.0, 0.0, 0.0], "Luminance": 200.0 },
		{ "Heat": 1.0, "Color": [1.0, 0.8, 0.3], "Luminance": 20000.0 }
	]
}
```

- 2 to 64 stops, `Heat` strictly increasing in [0, 1]. The ramp holds its first and last values beyond them.
- `Color` is the hue only, taken raw like every light's colour (doc 13-12 § 03): `Luminance`, in cd/m² (nits), says how bright.
- What counts is the RATIO between the luminances of a ramp: the volume's lumens scale the whole of it.
- A file that describes no ramp is refused with a message that names the stop or the rule. The default resource is the black
  body: a volume that names nothing burns like a real fire.

## Parity (Unreal Engine 5, Unity)

- Unreal: the material node `BlackBody` (a temperature in, a colour out, no contrast) or a colour curve asset, packed with
  others in a curve atlas; Unity: a `Gradient` in HDR on the VFX Graph.
- Here: the same two ways, plus the contrast on the physical one; the luminance is in cd/m² in both.

## Proof

- The calculation: 15 unit tests in emeraude-base (`PixelFactoryBlackBody.*`, `PixelFactoryEmissionRamp.*`).
- The file (2026-12-25, Linux, RTX 3070 Ti, `forest`, a scratch store given by `--add-data-directory`, `loadResource()` then
  `resourceStatus()` on the console): two good files `Loaded`; eight bad ones `Failed`, each with its message (a root that is no
  object, no `Stops`, one stop, 65 stops, stops out of order, a text for a number, a lit black stop, a JSON syntax error);
  0 `VUID-`, exit 0. Not run on macOS nor Windows.
