/*
 * src/Graphics/Effects/Resolve/TAA.cpp
 * This file is part of Emeraude-Engine
 *
 * Copyright (C) 2010-2026 - Sébastien Léon Claude Christian Bémelmans "LondNoir" <londnoir@gmail.com>
 *
 * Emeraude-Engine is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * Emeraude-Engine is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with Emeraude-Engine; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 * Complete project and additional information can be found at :
 * https://github.com/EmeraudeEngine/emeraude-engine
 *
 * --- THIS IS AUTOMATICALLY GENERATED, DO NOT CHANGE ---
 */

#include "TAA.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <string>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Effects/Shared/ReactiveMaskGLSL.hpp"
#include "Graphics/Effects/Shared/ViewReconstructionGLSL.hpp"
#include "Graphics/FrameView.hpp"
#include "Graphics/Renderer.hpp"
#include "Math/Vector.hpp"
#include "PrimaryServices.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/Types.hpp"
#include "Scenes/MediumVolumeSet.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/LayoutManager.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class DescriptorSetLayout;
}

static constexpr auto TracerTag{"TAAEffect"};

namespace
{
	using namespace EmEn;

	/* ---- Push Constants ---- */

	struct TAAPushConstants
	{
		float texelSizeX;
		float texelSizeY;
		float alpha;
		float varianceGamma;
		float lumaWeighting;
		/* Current-frame jitter in UV units (NDC * 0.5). The resolve converts it to texels and
		 * folds it into the sub-pixel distance of each reconstruction tap: the scene was
		 * rasterized with that offset, so the source must be reconstructed back at pixel
		 * centers. Without it the current sample and the neighborhood statistics tremble with
		 * the jitter phase and the variance clip drags the history along. */
		float jitterUVX;
		float jitterUVY;
		/* > 0.5: paint in red every pixel whose 3x3 reconstruction holds a non-finite scene texel
		 * (Core/Graphics/PostProcessing/DebugNonFinite). */
		float debugNonFinite;
		/* The tone mapper's RESIDUAL exposure (FrameContext::residualExposure: chain value -> display), 0 when unknown: the Karis weights and the
		 * anti-flicker contrast are computed on the DISPLAY luminance, never on nits. */
		float displayExposure;
		/* 0 for the resolve itself. 1-3 only in the SECOND pass the debug view records into its own target
		 * (Core/Graphics/PostProcessing/TemporalAA/DebugView): the history stays the real one. */
		float debugView;
		/* 1 when the reactive mask (binding 4) is the real one, 0 when the scene has none and a stand-in is bound. */
		float reactiveEnabled;
		/* r = this frame's pre-exposure / the one the history was written at (scene-colour pre-exposure D5), 1
		 * without a usable history. */
		float historyRescale;
		/* The large-change test's relative threshold (TemporalAA/LargeChangeThreshold), 1 = off. */
		float largeChangeThreshold;
	};

	static_assert(sizeof(TAAPushConstants) == 52, "TAAPushConstants must be 52 bytes.");

	/** @brief The volumetric media's bindings: what they let through and how far their light asks this pass to forget its history, then
	 * where they stand. */
	constexpr uint32_t MediaBinding{5};
	constexpr uint32_t MediaStandingBinding{6};
	/** @brief The view reconstruction's binding (after the seven samplers: getInputLayout(7, 1)). The history carries
	 * the LINEAR depth of its surface in alpha, read through it. */
	constexpr uint32_t ViewBinding{7};

	/* ---- GLSL Shader Sources ----
	 *
	 * Technique credits (state-of-the-art TAA composition):
	 * - Variance clipping in YCoCg space: M. Salvi, "An Excursion in Temporal Supersampling",
	 *   GDC 2016. AABB clipping helper after Playdead's INSIDE TAA (L. Pedersen, GDC 2016).
	 * - History reprojection with 9-tap Catmull-Rom on 5 bilinear fetches: J. Jimenez,
	 *   "Filmic SMAA", SIGGRAPH 2016 (widely redistributed, e.g. MJP's DX12 samples, MIT).
	 * - HDR inverse-luminance blend weighting: B. Karis, "High Quality Temporal
	 *   Supersampling", SIGGRAPH 2014.
	 * - Depth-nearest velocity dilation: same 3x3 closest-depth search as the engine's
	 *   RTGI temporal resolve (shared convention: velocity NDC delta * 0.5 = UV delta).
	 * - Filtered source reconstruction at pixel center: B. Karis, ibid. ("treat the new frame
	 *   as a set of sub-samples and filter over a local neighborhood"), with
	 *   Mitchell-Netravali weights (D. Mitchell & A. Netravali, "Reconstruction Filters in
	 *   Computer Graphics", SIGGRAPH 1988, B = C = 1/3) evaluated at each tap's sub-pixel
	 *   distance -- cf. A. Tardif, "Temporal Antialiasing Starter Pack" (which also flags
	 *   folding the current jitter into that distance) and M. Pettineo's reconstruction-filter
	 *   comparison (Mitchell preferred over Catmull-Rom: less pronounced negative lobes).
	 * - History rejection by DEPTH (2026-09-23, owner's design): the colour clip is applied only where the depth the
	 *   history accumulated is no longer in the 3x3 depth range. Karis 2014 names the defect a colour clip causes on
	 *   still content ("camera is static but some pixels flicker… history gets clamped"), the TAA survey (Yang, Liu,
	 *   Salvi, CGF 2020, § 6.3) its cause; depth-based disocclusion tests are the survey's § 4.2 geometric rejection.
	 * - LARGE-CHANGE test (2026-11-01, owner decision): what the depth cannot see, a shading change on unchanged geometry,
	 *   is caught on the 5x5 MEAN exposed luminance of the history against this frame (the neighbourhood statistics of
	 *   NVIDIA's RELAX / ReBLUR, D. Zhdan, Ray Tracing Gems II, 2021, as the GI denoiser's anti-lag). A mean over 25
	 *   pixels averages the sub-pixel detail that made the per-pixel colour clip shimmer.
	 * - History deringing: the bicubic result is clamped to its 2x2 bilinear footprint (AMD FidelityFX FSR2,
	 *   `ffx_fsr2_sample.h`, MIT), so its negative lobes cannot build dark/bright seams frame after frame.
	 * - Karis weights on the EXPOSED luminance (UE4 `HdrWeight4(C, Exposure)`, FSR2 `PrepareRgb`, HDRP pre-exposure):
	 *   in nits, `1 / (1 + L)` is `1 / L` and the blend becomes a harmonic mean dominated by the darkest sample. */

	/* ⚠️ Split into adjacent raw literals (byte-identical once concatenated): MSVC caps ONE literal at 16380 bytes
	 * (C2026, docs/caution-points.md). Keep every piece well under it when the shader grows. */
	constexpr auto TAAResolveHeader = R"GLSL(
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outResolved;

layout(set = 0, binding = 0) uniform sampler2D sceneTex;
layout(set = 0, binding = 1) uniform sampler2D depthTex;
layout(set = 0, binding = 2) uniform sampler2D velocityTex;
layout(set = 0, binding = 3) uniform sampler2D historyTex;
layout(set = 0, binding = 4) uniform sampler2D reactiveTex;
#ifdef EMEN_TAA_MEDIA
/* The volumetric media (VolumetricMedia): R = what they let through, G = how far they ask this pass to forget; A of the other = where they
 * stand, in metres along the ray. */
layout(set = 0, binding = 5) uniform sampler2D mediaTex;
layout(set = 0, binding = 6) uniform sampler2D mediaStandingTex;
#endif
)GLSL";

	constexpr auto TAAResolveFragmentShader = R"GLSL(
layout(push_constant) uniform PushConstants
{
	float texelSizeX;
	float texelSizeY;
	float alpha;
	float varianceGamma;
	float lumaWeighting;
	float jitterUVX;
	float jitterUVY;
	float debugNonFinite;
	float displayExposure;
	float debugView;
	float reactiveEnabled;
	float historyRescale;
	float largeChangeThreshold;
};

/* The large-change test's 5x5 box mean from 3x3 BILINEAR taps: a tap 1.5 texels off the centre averages texels 1 and 2
 * equally, so the taps at -1.5, 0, +1.5 weighted 2, 1, 2 sum the five texels of a row exactly (2 x 2 + 1 x 2 + 1 = 25 in
 * 2D). 9 fetches per image instead of 25 — the same mean on this frame's texel-centred taps, under LINEAR filtering (the
 * history is an IntermediateRenderTarget, always linear; a scene target follows Core/Graphics/Texture/MagFilter, and
 * "nearest" picks one texel of each pair: still a 9-texel neighbourhood mean). */
const float LargeChangeOffsets[3] = float[3](-1.5, 0.0, 1.5);
const float LargeChangeWeights[3] = float[3](2.0, 1.0, 2.0);
/* The least share of a pixel a smoke covers for its history to be tagged: half a code of the mask, all that is drawn (the floor of
 * SceneRendering for such a sprite). ⚠️ 4 codes until 2026-12-27: in full sun what lies under them is brighter than a wall in the shade, and
 * the history kept it: one pale contour line per frame around a smoke which moves (`city` at noon). */
const float CoveredTagThreshold = 0.002;
/* How far the depth of the history stands outside this frame's 3x3 range, as a share of it: the same surface up to the first, another one
 * from the second. In between the history is clipped in step (owner decision, 2027-01-02). */
const float SameSurfaceGap = 0.01;
const float OtherSurfaceGap = 0.03;
#ifdef EMEN_TAA_MEDIA
/* The opacity from which a medium owns its pixel: its motion is then the one the history is read with. */
const float MediaOwnsPixel = 0.5;
/* The least opacity which shows: half a code of 255, as for a smoke of sprites (CoveredTagThreshold). */
const float MediaVeilFloor = 0.002;
/* How far a medium slides over what stands behind it, in pixels from a frame to the next, for the history to be clipped: over the twenty
 * frames of the accumulation, the first draws a trail of half a pixel, the second one of two. */
const float MediaSlideStart = 0.025;
const float MediaSlideFull = 0.1;
#endif

/* The distance along the view axis, through the frame's inverse projection (ViewReconstructionGLSL). It does not depend
 * on the screen position (perspective and orthographic alike, the jitter only shifts X and Y), so a neighbour's depth is
 * read at this pixel's uv. The frozen clip planes read it up to 2.1x too far with a wide lens (2026-10-25). */
float linearizeDepth(float depth)
{
	return emViewDepth(vUV, depth);
}

float luminanceOf(vec3 color)
{
	return dot(color, vec3(0.2126, 0.7152, 0.0722));
}

/* WATER IN THE HISTORY: the last bit of the 16-bit depth the history keeps. It costs no memory, and the depth half of its precision: 0.2 % at
 * worst, against the 1 % of the test which reads it. The attachment holds the value exactly: it is one of its own. */
float taggedDepth(float depth, bool water)
{
	uint bits = packHalf2x16(vec2(water ? min(depth, 65472.0) : depth, 0.0));

	return unpackHalf2x16((bits & 0xFFFEu) | (water ? 1u : 0u)).x;
}

float holdsWater(float tag)
{
	return float(packHalf2x16(vec2(abs(tag), 0.0)) & 1u);
}

/* DEBUG VIEW of the resolve's decision (Core/Graphics/PostProcessing/TemporalAA/DebugView). Recorded by a SECOND pass
 * into its own target, never into the history: the pixels it explains are those of the real feedback loop. `colour` is
 * display-referred (0-1 after the exposure), laid over a dim grey of the scene so the silhouettes stay readable. */
vec4 debugOutput(vec3 colour, vec3 current)
{
	float exposure = displayExposure > 0.0 ? displayExposure : 1.0;
	float context = 0.25 * clamp(luminanceOf(current) * exposure, 0.0, 1.0);

	return vec4((vec3(context) + colour) / exposure, 1.0);
}

vec3 RGBToYCoCg(vec3 c)
{
	return vec3(
		 0.25 * c.r + 0.5 * c.g + 0.25 * c.b,
		 0.5  * c.r             - 0.5  * c.b,
		-0.25 * c.r + 0.5 * c.g - 0.25 * c.b
	);
}

vec3 YCoCgToRGB(vec3 c)
{
	return vec3(
		c.x + c.y - c.z,
		c.x       + c.z,
		c.x - c.y - c.z
	);
}

/* Mitchell-Netravali reconstruction filter, B = C = 1/3 (the paper's recommended
 * compromise between ringing and blur), support radius 2 -- which is why a 3x3 tap set
 * is enough to cover it for any sub-pixel jitter below half a texel. Sharper than a
 * B-spline, milder negative lobes than Catmull-Rom; the caller clamps the result to
 * zero because those lobes can still undershoot on HDR edges. */
float mitchellNetravali(float x)
{
	const float B = 1.0 / 3.0;
	const float C = 1.0 / 3.0;

	float x2 = x * x;
	float x3 = x2 * x;

	if (x < 1.0)
	{
		return ((12.0 - 9.0 * B - 6.0 * C) * x3
		      + (-18.0 + 12.0 * B + 6.0 * C) * x2
		      + (6.0 - 2.0 * B)) / 6.0;
	}

	if (x < 2.0)
	{
		return ((-B - 6.0 * C) * x3
		      + (6.0 * B + 30.0 * C) * x2
		      + (-12.0 * B - 48.0 * C) * x
		      + (8.0 * B + 24.0 * C)) / 6.0;
	}

	return 0.0;
}

/* Clips a point toward the AABB center (Playdead INSIDE): keeps more history
 * energy than a plain clamp when the history sits outside one axis only. */
vec3 clipToAABB(vec3 aabbMin, vec3 aabbMax, vec3 point)
{
	vec3 center = 0.5 * (aabbMax + aabbMin);
	vec3 extents = 0.5 * (aabbMax - aabbMin) + 1e-6;

	vec3 offset = point - center;
	vec3 absUnit = abs(offset / extents);
	float maxUnit = max(absUnit.x, max(absUnit.y, absUnit.z));

	if (maxUnit > 1.0)
	{
		return center + offset / maxUnit;
	}

	return point;
}

/* Sharpness-preserving history fetch: 9-tap Catmull-Rom collapsed onto 5 bilinear
 * fetches (Jimenez, Filmic SMAA). Bilinear history sampling blurs the accumulation
 * to mush within a second of camera motion — the filter choice is load-bearing. */
vec3 sampleHistoryCatmullRom(vec2 uv, vec2 texelSize)
{
	vec2 samplePos = uv / texelSize;
	vec2 texPos1 = floor(samplePos - 0.5) + 0.5;
	vec2 f = samplePos - texPos1;

	vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
	vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
	vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
	vec2 w3 = f * f * (-0.5 + 0.5 * f);

	vec2 w12 = w1 + w2;
	vec2 offset12 = w2 / w12;

	vec2 texPos0 = (texPos1 - 1.0) * texelSize;
	vec2 texPos3 = (texPos1 + 2.0) * texelSize;
	vec2 texPos12 = (texPos1 + offset12) * texelSize;

	vec3 result =
		texture(historyTex, vec2(texPos0.x,  texPos0.y)).rgb  * (w0.x  * w0.y) +
		texture(historyTex, vec2(texPos12.x, texPos0.y)).rgb  * (w12.x * w0.y) +
		texture(historyTex, vec2(texPos3.x,  texPos0.y)).rgb  * (w3.x  * w0.y) +
		texture(historyTex, vec2(texPos0.x,  texPos12.y)).rgb * (w0.x  * w12.y) +
		texture(historyTex, vec2(texPos12.x, texPos12.y)).rgb * (w12.x * w12.y) +
		texture(historyTex, vec2(texPos3.x,  texPos12.y)).rgb * (w3.x  * w12.y) +
		texture(historyTex, vec2(texPos0.x,  texPos3.y)).rgb  * (w0.x  * w3.y) +
		texture(historyTex, vec2(texPos12.x, texPos3.y)).rgb  * (w12.x * w3.y) +
		texture(historyTex, vec2(texPos3.x,  texPos3.y)).rgb  * (w3.x  * w3.y);

	/* DERINGING (FSR2): the result is bounded by its 2x2 bilinear footprint. Without it the negative lobes
	 * overshoot on an edge, the overshoot becomes next frame's history, and a still image grows dark/bright seams
	 * along its contrasts (measured on the clouds of `relief` once the clip was relaxed). It also removes the
	 * HDR undershoot below zero the lobes used to need a max() for. */
	vec2 footprint = texPos1 * texelSize;
	vec3 c00 = texture(historyTex, footprint).rgb;
	vec3 c10 = texture(historyTex, footprint + vec2(texelSize.x, 0.0)).rgb;
	vec3 c01 = texture(historyTex, footprint + vec2(0.0, texelSize.y)).rgb;
	vec3 c11 = texture(historyTex, footprint + texelSize).rgb;

	return clamp(result, min(min(c00, c10), min(c01, c11)), max(max(c00, c10), max(c01, c11)));
}

)GLSL" R"GLSL(
void main()
{
	vec2 texel = vec2(texelSizeX, texelSizeY);

	/* SOURCE RECONSTRUCTION (Karis): the scene and its G-buffer were rasterized with a
	 * sub-pixel projection offset, so the source is a set of sub-samples, NOT an image
	 * sampled at pixel centers. Reconstruct the pixel-center value by filtering the 3x3
	 * neighborhood: the tap at texel offset (x, y) carries the scene value belonging at
	 * (x, y) - jitter, hence that is the distance to feed the reconstruction filter.
	 *
	 * Taps land exactly on TEXEL CENTERS (vUV, never vUV + jitter): a fractional offset
	 * would make every tap a bilinear blend whose blur depends on the jitter phase, which
	 * is precisely what made the previous single-tap version breathe over the jitter cycle
	 * (measured: a Laplacian-correlated temporal residual, 2.6x the TAA-off baseline).
	 * The same taps feed the variance clip below, so the moments are crisp and
	 * phase-independent too. */
	vec2 jitterTexels = vec2(jitterUVX, jitterUVY) / texel;

	vec3 sourceTotal = vec3(0.0);
	float sourceWeightTotal = 0.0;
	vec3 m1 = vec3(0.0);
	vec3 m2 = vec3(0.0);
	/* The colours really present in the 3x3: what the variance box may not leave. */
	vec3 tapLeast = vec3(1e30);
	vec3 tapMost = vec3(-1e30);
	/* The REACTIVE mask over the SAME 3x3 footprint as the reconstruction: a pixel whose current colour borrows a
	 * reactive neighbour's light is reactive too. Read at the centre only, the neighbours of a sweeping laser took a
	 * share of its light into an untagged history that nothing ever rejected — a fan of red streaks (2026-09-29). */
	float reactive = 0.0;
	/* The fourth channel: this pixel shows WATER, and one of the same footprint does (the shoreline moves with the jitter too). */
	bool waterHere = false;
	bool waterNear = false;
	/* The second channel: how much of the pixel the blended sprites cover (a smoke), over the same footprint. */
	float covered = 0.0;
#ifdef EMEN_TAA_MEDIA
	/* What the volumetric flames ask, drawn after the scene pass, over the same footprint. */
	float media = 0.0;
	/* The most they hide over it, and where: the end of a cloud is a dither, one pixel holds some of it and the next one none. */
	float mediaVeil = 0.0;
	vec2 mediaOffset = vec2(0.0);
#endif

	for (int y = -1; y <= 1; y++)
	{
		for (int x = -1; x <= 1; x++)
		{
			if (reactiveEnabled > 0.5)
			{
				vec4 distrust = texture(reactiveTex, vUV + vec2(x, y) * texel);
				bool showsWater = distrust.a > 0.5;
				reactive = max(reactive, distrust.r);
				covered = max(covered, distrust.g);
				waterHere = waterHere || (showsWater && x == 0 && y == 0);
				waterNear = waterNear || showsWater;
			}

#ifdef EMEN_TAA_MEDIA
			vec2 medium = texture(mediaTex, vUV + vec2(x, y) * texel).rg;
			media = max(media, medium.g);

			if ( 1.0 - medium.r > mediaVeil )
			{
				mediaVeil = 1.0 - medium.r;
				mediaOffset = vec2(x, y) * texel;
			}
#endif

			vec3 tap = texture(sceneTex, vUV + vec2(x, y) * texel).rgb;

			vec3 tapYCoCg = RGBToYCoCg(tap);
			m1 += tapYCoCg;
			m2 += tapYCoCg * tapYCoCg;
			tapLeast = min(tapLeast, tapYCoCg);
			tapMost = max(tapMost, tapYCoCg);

			float weight = mitchellNetravali(length(vec2(x, y) - jitterTexels));

			sourceTotal += tap * weight;
			sourceWeightTotal += weight;
		}
	}

	/* DEBUG VIEW (Core/Graphics/PostProcessing/DebugNonFinite): paint in flat red every pixel whose
	 * 3x3 reconstruction footprint holds a NON-FINITE scene texel. Off, the max() below turns a NaN
	 * into 0 on NVIDIA — a black pixel that hides its cause; painted, the offending texels draw
	 * themselves (born from the 7x7 black squares of 2026-09-13, never caught in the act). */
	if (debugNonFinite > 0.5 && (any(isnan(sourceTotal)) || any(isinf(sourceTotal))))
	{
		outResolved = vec4(2000.0, 0.0, 0.0, 1.0);
		return;
	}

	/* Normalized (the truncated support does not sum to one), clamped because the filter's
	 * negative lobes can undershoot below zero on HDR edges. */
	vec3 current = max(sourceTotal / max(sourceWeightTotal, 1e-6), vec3(0.0));

	/* The history's ALPHA is the linear depth of the surface it accumulated (the TAA output doubles as the
	 * history; downstream nothing reads that alpha — the tone mapper writes 1). It is what tells a pixel that
	 * still shows the SAME surface from one an object just uncovered. */
	float centerDepth = linearizeDepth(texture(depthTex, vUV).r);

	/* First frame after (re)creation: the history image is uninitialized. */
	if (alpha >= 1.0)
	{
		outResolved = vec4(current, taggedDepth(centerDepth, waterHere));
		return;
	}

	/* Velocity DILATION: use the velocity of the 3x3 neighbour closest to the camera,
	 * so thin foreground silhouettes drag their motion over the background edge pixels
	 * instead of smearing (same convention as the RTGI temporal resolve). */
	vec2 closestOffset = vec2(0.0);
	float closestDepth = texture(depthTex, vUV).r;
	/* The 3x3 depth RANGE of this frame (linearized below): the depth is rasterized with the jitter too, so a
	 * pixel on an edge sees one surface or the other depending on the phase — its own depth alone would call
	 * the horizon "changed" every other frame. */
	float farthestDepth = closestDepth;

	for (int y = -1; y <= 1; y++)
	{
		for (int x = -1; x <= 1; x++)
		{
			vec2 offset = vec2(x, y) * texel;
			float d = texture(depthTex, vUV + offset).r;

			if (emIsNearer(d, closestDepth))
			{
				closestDepth = d;
				closestOffset = offset;
			}

			farthestDepth = emFarthestDepth(farthestDepth, d);
		}
	}

	/* Motion vectors are jitter-free by construction (no matrix carries the jitter -- it is
	 * applied to gl_Position by a per-draw push constant). NDC delta -> UV delta.
	 * Sampled at TEXEL CENTERS: bilinear filtering across a depth or velocity
	 * discontinuity invents values that exist on neither surface. */
	vec2 surfaceVelocity = texture(velocityTex, vUV + closestOffset).rg;
	vec2 velocity = surfaceVelocity;
#ifdef EMEN_TAA_MEDIA
	/* THE MEDIA MOVE AS WHAT STANDS WHERE THEY ARE, not as the surface behind them (2026-12-28): a cloud writes neither depth nor velocity, so its
	 * history was read with the motion of the sky, and a walk under it drew a trail on its whole outline (`forest`). The march knows where they
	 * stand: their point is projected into the previous picture. Under a rotation alone nothing changes, whatever the distance.
	 * ⚠️ The medium of the whole 3x3, not of this pixel alone: the history of a pixel it has just left is clipped to a box which still holds its
	 * last dithered pixels, and must be clipped again the next frame. Read here alone, a grid of dots followed every cloud. */
	float mediaSlide = 0.0;

	if ( mediaVeil > MediaVeilFloor )
	{
		vec2 mediaUV = vUV + mediaOffset;
		vec3 mediaPosition = normalize(emRelativePosition(mediaUV, EmFarPlaneDepth)) * texture(mediaStandingTex, mediaUV).a;
		vec2 mediaPreviousUV;

		if ( emPreviousUV(vec4(mediaPosition, 1.0), mediaPreviousUV) )
		{
			/* The point seen at a pixel stands at its uv - jitter without the jitter; the previous position holds none. */
			vec2 mediaVelocity = (mediaUV - vec2(jitterUVX, jitterUVY) - mediaPreviousUV) * 2.0;

			mediaSlide = smoothstep(MediaSlideStart, MediaSlideFull, length((mediaVelocity - surfaceVelocity) * 0.5 / texel));

			if ( mediaVeil >= MediaOwnsPixel )
			{
				velocity = mediaVelocity;
			}
		}
	}
#endif
	vec2 prevUV = vUV - velocity * 0.5;
	/* The reprojection distance in PIXELS: 0 on a parked camera (measured exactly 0, sky included). */
	float motionPixels = length(velocity * 0.5 / texel);

	if (any(lessThan(prevUV, vec2(0.0))) || any(greaterThan(prevUV, vec2(1.0))))
	{
		/* Off-screen reprojection: no usable history (magenta in every debug view). */
		outResolved = debugView > 0.5 ? debugOutput(vec3(1.0, 0.0, 1.0), current) : vec4(current, taggedDepth(centerDepth, waterHere));
		return;
	}

	/* PRE-EXPOSURE (D5): the history holds the scene colour at the pre-exposure of the frame that wrote it. RGB only:
	 * the alpha is the linear depth. */
	vec3 history = sampleHistoryCatmullRom(prevUV, texel) * historyRescale;

	/* Never let a stray NaN/Inf poison the feedback loop permanently. */
	if (any(isnan(history)) || any(isinf(history)))
	{
		history = current;
	}
)GLSL" R"GLSL(
	/* History rectification: VARIANCE CLIPPING in YCoCg (Salvi). The 3x3 first and
	 * second moments build a statistical AABB (mu +/- gamma * sigma) that follows the
	 * local signal much tighter than a min/max hull — stale history gets pulled in
	 * (anti-ghosting) without the min/max flicker on high-frequency detail.
	 * The moments come from the reconstruction loop above: same taps, one pass. */
	vec3 mu = m1 / 9.0;
	vec3 sigma = sqrt(max(m2 / 9.0 - mu * mu, vec3(0.0)));

	/* THE DEPTH DECIDES (owner, 2026-09-23: "le depth buffer ne se filtre pas par le TAA, pourquoi ne pas l'utiliser
	 * pour savoir ce qui a bougé ?"). The colour clip compared the history — the filtered accumulation of every
	 * jitter phase — with the RAW jittered 3x3 of this frame; on sub-pixel detail the two differ by construction,
	 * and the clip read that difference as a change and threw the history away every frame (21/255 of shimmer on
	 * a parked camera, with a reprojection measured exactly 0). The depth is never filtered: the history keeps the
	 * linear depth of the surface it accumulated, and the history is rejected (clipped) only where that surface is
	 * no longer in this pixel's neighbourhood — a disocclusion, or a reprojection that landed on another surface.
	 * ⚠️ What the depth cannot see: a SHADING change on unchanged geometry (a moving shadow, a light switched on,
	 * an animated texture, a reflection, a translucent surface outside the depth buffer). Those now fade over the
	 * accumulation (~1/alpha frames) instead of snapping. */
	/* SAME SURFACE: the depth the history accumulated lies within this frame's 3x3 depth range (1 % margin). An
	 * object that left the pixel fails it (its depth is nowhere in the background's neighbourhood); a jittered
	 * edge passes it (both surfaces are in the range). */
	/* The history alpha is the SIGNED linear depth: negative = the history holds MOVING content (below). Read with a
	 * gather and blended by hand on the magnitudes, which is exactly the bilinear read of an unsigned depth: a
	 * filtered signed value would average a marked and an unmarked texel of the same surface towards 0. */
	vec2 historyTexel = prevUV / texel - 0.5;
	vec2 historyFraction = fract(historyTexel);
	vec4 historyTags = textureGather(historyTex, (floor(historyTexel) + 1.0) * texel, 3);
	vec4 historyMagnitudes = abs(historyTags);
	float historyDepth = mix(
		mix(historyMagnitudes.w, historyMagnitudes.z, historyFraction.x),
		mix(historyMagnitudes.x, historyMagnitudes.y, historyFraction.x),
		historyFraction.y
	);
	bool historyMarked = any(lessThan(historyTags, vec4(0.0)));
	/* How much of the history is WATER (taggedDepth()), the same bilinear read. */
	vec4 historyWaters = vec4(holdsWater(historyTags.x), holdsWater(historyTags.y), holdsWater(historyTags.z), holdsWater(historyTags.w));
	float historyWater = mix(
		mix(historyWaters.w, historyWaters.z, historyFraction.x),
		mix(historyWaters.x, historyWaters.y, historyFraction.x),
		historyFraction.y
	);
	/* A ZERO tag is the REACTIVE mark (below): a linear depth is never 0 (at least the near plane), so it costs the depth
	 * nothing. */
	bool historyReactive = any(equal(historyTags, vec4(0.0)));
	float nearestLinear = linearizeDepth(closestDepth);
	float farthestLinear = linearizeDepth(farthestDepth);
	bool sameSurface = historyDepth >= nearestLinear * (1.0 - SameSurfaceGap) && historyDepth <= farthestLinear * (1.0 + SameSurfaceGap);

	/* ANOTHER SURFACE, BY DEGREES (owner decision, 2027-01-02). A surface which moves along the sight is not at the depth it had a frame ago: a
	 * swell at 12 frames per second crosses the 1 % by itself. Cut there, a row kept its history and the next one lost it, and the foam ended
	 * on a comb. FSR 2 grades its depth clip too.
	 * ⚠️ Never the smoothstep alone: the depth of the sky is infinite, its bilinear read may be a NaN, and both must reject as they always did. */
	float depthGap = max(1.0 - historyDepth / nearestLinear, historyDepth / farthestLinear - 1.0);
	float otherSurface = sameSurface ? 0.0 : (depthGap < OtherSurfaceGap ? smoothstep(SameSurfaceGap, OtherSurfaceGap, depthGap) : 1.0);

	/* MOTION MARKER (owner decision, 2026-09-28, option B): the depth cannot separate a thin moving object from the
	 * ground it stands on (at a grazing angle the ground's 3x3 range holds the object's depth), and a 1-3 px blade is
	 * a jittered edge almost everywhere, so its colour entered the history tagged with the ground's depth and was
	 * never rejected once the blade had gone — 1-px lines, one per logic tick. The history is therefore MARKED
	 * where the dilation brought a FOREIGN motion (a neighbour's velocity more than half a pixel away from this
	 * pixel's own: a moving object over or next to this pixel), and the mark lasts while the pixel stays on an EDGE
	 * (3x3 depth range above 5 %) — between two logic ticks nothing moves, the blade stands still and its edge
	 * pixels keep their mark. A marked history whose neighbourhood is no longer an edge has lost the object: it is
	 * rejected (clipped) like a disocclusion. A still scene never marks anything, so the 2026-09-23 depth rule — no
	 * colour clip on unchanged geometry — is untouched by construction. */
	vec2 ownVelocity = texture(velocityTex, vUV).rg;
	float dilationPixels = length((surfaceVelocity - ownVelocity) * 0.5 / texel);
	bool foreignMotion = dilationPixels > 0.5;
	bool edge = farthestLinear > nearestLinear * 1.05;
	bool objectLeft = historyMarked && !edge;

	/* THE WATER IS KNOWN BY WHAT IT IS (owner decision, 2027-01-01). Where a swell meets a shore, the water which draws back and the wet sand it
	 * uncovers stand at the same depth within the margin above, and the sand has no motion of its own: the foam stayed in the history, one line
	 * per position of the waterline. The history holds water or it does not (taggedDepth()), and is rejected where that changed. Water seen
	 * anywhere in the 3x3 is no change: a still shoreline falls on both sides with the jitter, and keeps its accumulation. Told by its speed
	 * instead, the water was right and the foliage was not: a leaf crosses any threshold all the time (`forest`, 3.6 -> 5 % rejected). */
	bool waterLeft = historyWater > 0.01 && !waterNear;
	bool waterCame = waterHere && historyWater < 0.5;
	bool waterOut = waterHere || (waterNear && historyWater >= 0.5);
	/* The REACTIVE mask (FSR 2's reactive mask, UE's responsive AA): light the velocity cannot explain — a beam that
	 * re-strikes its arc draws a new shape in place, with no motion to reproject. Where it is set the current frame
	 * wins (blendAlpha -> 1 below), and the history is tagged REACTIVE (alpha 0, see the output): next frame, when the
	 * arc has struck elsewhere, that history holds a light no longer there and is rejected UNCONDITIONALLY — unlike the
	 * motion marker, even on a depth edge. Averaged instead, twelve re-strikes a second converged to a straight white
	 * line between the arc's fixed ends; with the motion marker alone, the line survived exactly on the HORIZON, the
	 * edge band the marker keeps (measured 2026-09-28, `beams`). */
	bool reactiveOut = reactive > EmReactiveTagged;
	/* A smoke tags its history too, however thin: once it has moved on, nothing else tells that the history still holds it. The
	 * pixels whose depth rejects the history anyway (the edges) showed the present image, drawn as lines through a smoke already
	 * gone (`city`, 2026-12-27). */
	reactiveOut = reactiveOut || covered > CoveredTagThreshold;
#ifdef EMEN_TAA_MEDIA
	/* A flame tags its history too: where it was is known the next frame, whatever stands behind it. */
	reactiveOut = reactiveOut || media > 0.5;
	/* And what slides over the picture: one history cannot follow the medium AND what is seen through it, and where the medium has just been
	 * only this tag tells the next frame. */
	reactiveOut = reactiveOut || mediaSlide > 0.0;
#endif
	bool rejected = objectLeft || waterLeft || waterCame || historyReactive;
	bool markOut = foreignMotion || (historyMarked && edge);

	/* LARGE CHANGE (owner decision 2026-11-01): what the depth cannot see — a SHADING change on unchanged geometry (a
	 * time-of-day jump, a light switched on). The mean EXPOSED luminance of this frame's 5x5 neighbourhood against the
	 * history's, reprojected with this pixel's motion. Over 25 pixels a sub-pixel detail's jitter phase weighs 1/25: that
	 * per-pixel difference is what made the former colour clip shimmer on a parked camera (2026-09-23). Above
	 * largeChangeThreshold of the larger mean the history is clipped like a disocclusion, ramped to full at twice it so
	 * the noise cannot toggle it. Without it, the city's sunset jump faded at the stationary alpha: ~3 s at 35-45 FPS on
	 * the M6 (macOS-PA, 2026-11-01). The relative gap never reaches 1: a threshold of 1 switches the test off. */
	float largeChange = 0.0;

	/* Compiled into the variant of the frames FrameContext::temporalDiscontinuity marks only (owner decision 2026-11-03,
	 * graphics doc 13-12 § 43): switched off by the uniform branch below, the block still cost the Intel
	 * iGPU ~0.32 ms. */
#ifdef EMEN_TAA_LARGE_CHANGE
	if (largeChangeThreshold < 1.0)
	{
		float currentSum = 0.0;
		float historySum = 0.0;

		for (int y = 0; y < 3; y++)
		{
			for (int x = 0; x < 3; x++)
			{
				vec2 offset = vec2(LargeChangeOffsets[x], LargeChangeOffsets[y]) * texel;
				float weight = LargeChangeWeights[x] * LargeChangeWeights[y];
				currentSum += weight * luminanceOf(texture(sceneTex, vUV + offset).rgb);
				historySum += weight * luminanceOf(texture(historyTex, prevUV + offset).rgb);
			}
		}

		float exposure = displayExposure > 0.0 ? displayExposure : 1.0;
		float currentMean = currentSum / 25.0 * exposure;
		float historyMean = historySum / 25.0 * historyRescale * exposure;
		/* A small absolute floor (exposed units) keeps the near-black from tripping on rounding. */
		float tolerance = largeChangeThreshold * max(currentMean, historyMean) + 1e-3;
		float excess = abs(historyMean - currentMean) / tolerance;

		/* A non-finite neighbour adds nothing here: the centre's own guard above already handles a poisoned history. */
		largeChange = (isnan(excess) || isinf(excess)) ? 0.0 : clamp(excess - 1.0, 0.0, 1.0);
	}
#endif

	/* What a smoke covers is CLIPPED, never replaced: it is as smooth as a flame (below). Replaced as a beam is, the edges of what
	 * stands before it lost their anti-aliasing (`city`, 2026-12-27). Whole as soon as the tag is laid, never by the share it covers:
	 * the next frame clips the whole of a tagged history, and where a fast smoke had just arrived the two met on a hard step. */
	float rejection = rejected ? 1.0 : max(otherSurface, max(largeChange, smoothstep(0.0, CoveredTagThreshold, covered)));

#ifdef EMEN_TAA_MEDIA
	/* A FLAME IS CLIPPED, NEVER REPLACED: it is smooth, so the variance box of its 3x3 holds its present light and nothing of
	 * the past, while an edge seen through it has a wide box and keeps its accumulation. Replaced as a beam is, every edge
	 * behind a flame trembled with the jitter (up to 136 / 255 on a parked camera). */
	rejection = max(rejection, max(clamp(media, 0.0, 1.0), mediaSlide));
#endif

	/* So is what ADDS its light with no depth (a flame, a spark drawn as a sprite), which asks for it in the reactive mask. */
	bool clipAsked = reactive > EmReactiveTagged && reactive < EmReactiveReplaced;
	rejection = clipAsked ? 1.0 : rejection;

	if (rejection > 0.0)
	{
		/* The box stays among the colours of the 3x3: on a pale ground with thin lines, mu - sigma is darker than its darkest pixel, and what was
		 * left of a figure which had moved on survived there as dark grains (2027-01-02, `animation-debug`). */
		vec3 clippedYCoCg = clipToAABB(
			max(mu - varianceGamma * sigma, tapLeast),
			min(mu + varianceGamma * sigma, tapMost),
			RGBToYCoCg(history)
		);
		history = mix(history, max(YCoCgToRGB(clippedYCoCg), vec3(0.0)), rejection);
	}

	/* A stationary pixel averages over more frames: at alpha 0.1 the EMA still lets 13.6 % of the first jitter
	 * harmonic through (8-phase Halton), at 0.05 half of it. One pixel of motion restores the configured alpha. */
	float blendAlpha = alpha * mix(0.5, 1.0, clamp(motionPixels, 0.0, 1.0));

	/* The reactive mask overrides it: at 1 the history is ignored. Where an overlay WAS, the history is tagged and the clip above
	 * removes it: the box holds nothing of it, unless a beam stands in the 3x3 now — `reactive` is then its own, read over that same
	 * 3x3, and replaces the history. ⚠️ Read at the centre only, it let the old light of a sweeping laser survive beside its new
	 * position: a fan of red streaks (measured 2026-09-29 on `beams`, macOS and Linux, ScreenSpace lane). */
	blendAlpha = clipAsked ? blendAlpha : mix(blendAlpha, 1.0, clamp(reactive, 0.0, 1.0));

	vec3 result;

	if (lumaWeighting > 0.5 && displayExposure > 0.0)
	{
		/* HDR accumulation guard (Karis): inverse-luminance weights tame fireflies — a single very bright jittered
		 * sample no longer flashes the whole pixel. ⚠️ On the EXPOSED luminance: the scene buffer is in nits, and
		 * `1 / (1 + L)` of a sunlit ground (thousands of nits) is `1 / L`, a harmonic mean that let a dark history
		 * texel outweigh a bright current one thousands of times (it stuck dark seams in the sky of `relief`). */
		float weightCurrent = blendAlpha / (1.0 + luminanceOf(current) * displayExposure);
		float weightHistory = (1.0 - blendAlpha) / (1.0 + luminanceOf(history) * displayExposure);

		result = (current * weightCurrent + history * weightHistory) / max(weightCurrent + weightHistory, 1e-6);
	}
	else
	{
		result = mix(history, current, blendAlpha);
	}

	if (debugView > 0.5)
	{
		vec3 colour;

		if (debugView < 1.5)
		{
			/* 1 — THE DECISION: red = history rejected (clipped, by the depth or by a large change, their
			 * ramps in shades, or by the motion marker), green = what
			 * the dilation changed (the velocity taken from the nearest 3x3 neighbour against the pixel's own, 1 px =
			 * full — on a grazing ground the nearest neighbour is always another pixel, so "a neighbour was taken"
			 * alone lights everything; above half a pixel it marks the history), blue = reprojection length (8 px =
			 * full). */
			colour = vec3(
				rejection,
				clamp(dilationPixels, 0.0, 1.0),
				clamp(motionPixels / 8.0, 0.0, 1.0)
			);
		}
		else if (debugView < 2.5)
		{
			/* 2 — THE HISTORY DEPTH against this frame's 3x3 range: red = nearer than the nearest, blue = farther
			 * than the farthest, in shades up to the gap of another surface, uncoloured = inside; green = the history carries the MOTION MARKER (yellow = marked
			 * and rejected because its neighbourhood is no longer an edge). */
			colour = historyDepth < nearestLinear ? vec3(otherSurface, 0.0, 0.0) : vec3(0.0, 0.0, otherSurface);
			colour.g = historyMarked ? 1.0 : 0.0;
			colour.r = objectLeft ? 1.0 : colour.r;
		}
		else
		{
			/* 3 — WHAT THE BLEND KEEPS: the exposed luminance gap between the history it blends (after the
			 * rectification) and this frame's reconstruction; 1/8 of the display range = full red. A ghost is a
			 * lasting gap on a pixel whose history is not rejected. */
			float exposure = displayExposure > 0.0 ? displayExposure : 1.0;
			float gap = abs(luminanceOf(history) - luminanceOf(current)) * exposure;

			colour = vec3(clamp(gap * 8.0, 0.0, 1.0), 0.0, 0.0);
		}

		outResolved = debugOutput(colour, current);
		return;
	}

	/* History alpha: the signed linear depth (negative = motion mark, its last bit = water), or 0 = the reactive mark (one frame long). */
	float depthOut = taggedDepth(centerDepth, waterOut);

	outResolved = vec4(result, reactiveOut ? 0.0 : (markOut ? -depthOut : depthOut));
}
)GLSL";

}

namespace EmEn::Graphics::Effects::Resolve
{
	using namespace Base;
	using namespace Vulkan;
	using namespace Saphir;

	bool
	TAA::create (uint32_t width, uint32_t height) noexcept
	{
		auto & renderer = this->renderer();

		/* User-facing parameters, engine-wide and persisted in the settings file.
		 * These override any constructor-provided values. */
		auto & settings = renderer.primaryServices().settings();
		m_parameters.alpha = settings.getOrSetDefaultInRange< float >(GraphicsPPTemporalAAAlphaKey, DefaultGraphicsPPTemporalAAAlpha, MinGraphicsPPTemporalAAAlpha, MaxGraphicsPPTemporalAAAlpha, true);
		m_parameters.varianceGamma = settings.getOrSetDefaultInRange< float >(GraphicsPPTemporalAAVarianceGammaKey, DefaultGraphicsPPTemporalAAVarianceGamma, MinGraphicsPPTemporalAAVarianceGamma, MaxGraphicsPPTemporalAAVarianceGamma, true);
		m_parameters.largeChangeThreshold = settings.getOrSetDefaultInRange< float >(GraphicsPPTemporalAALargeChangeThresholdKey, DefaultGraphicsPPTemporalAALargeChangeThreshold, MinGraphicsPPTemporalAALargeChangeThreshold, MaxGraphicsPPTemporalAALargeChangeThreshold, true);
		m_parameters.lumaWeighting = settings.getOrSetDefault< bool >(GraphicsPPTemporalAALumaWeightingKey, DefaultGraphicsPPTemporalAALumaWeighting);
		m_parameters.debugNonFinite = settings.getOrSetDefault< bool >(GraphicsPPDebugNonFiniteKey, DefaultGraphicsPPDebugNonFinite);
		m_parameters.debugView = std::min(settings.getOrSetDefault< uint32_t >(GraphicsPPTemporalAADebugViewKey, DefaultGraphicsPPTemporalAADebugView), 3U);

		/* History starts invalid: the first frame after (re)creation must not read the
		 * uninitialized ping-pong images (alpha forced to 1). The default resize()
		 * (destroy + create) resets this naturally on swap-chain recreation. */
		m_historyValid = false;
		m_historyWriteIndex = 0;

		/* Full-resolution HDR ping-pong: the resolve output doubles as the history. */
		for ( size_t index = 0; index < 2; ++index )
		{
			if ( !m_historyTargets[index].create(renderer, width, height, VK_FORMAT_R16G16B16A16_SFLOAT, "TAA_History" + std::to_string(index)) )
			{
				TraceError{TracerTag} << "Failed to create TAA history target #" << index << " !";

				return false;
			}
		}

		/* The debug view's own target: the second pass writes there, the history is never painted. */
		if ( m_parameters.debugView != 0U && !m_debugTarget.create(renderer, width, height, VK_FORMAT_R16G16B16A16_SFLOAT, "TAA_DebugView") )
		{
			TraceError{TracerTag} << "Failed to create the TAA debug view target !";

			return false;
		}

		/* Compile shaders. */
		const auto vertexModule = this->getFullscreenVertexShader();

		/* The variants, a test compiled in only where it serves (owner decision 2026-11-03, graphics doc 13-12 § 43): the
		 * large-change test on the frames FrameContext::temporalDiscontinuity marks, the media's motion and mask while the scene holds one. */
		const std::string resolveBody = std::string{TAAResolveHeader} + ReactiveMaskGLSL::BandsGLSL + ViewReconstructionGLSL::sourceGLSL(0, ViewBinding) + TAAResolveFragmentShader;

		if ( vertexModule == nullptr )
		{
			TraceError{TracerTag} << "Failed to compile the TAA vertex shader !";

			return false;
		}

		/* Descriptor set layout: scene color + depth + velocity + history + reactive mask + the two of the media, the view reconstruction. */
		auto descriptorSetLayout = this->getInputLayout(7, 1);

		if ( descriptorSetLayout == nullptr )
		{
			TraceError{TracerTag} << "Failed to create descriptor set layout !";

			return false;
		}

		/* Pipeline layout. */
		{
			StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
			sets.emplace_back(descriptorSetLayout);

			m_pipelineLayout = renderer.layoutManager().getPipelineLayout(sets, {
				VkPushConstantRange{
					.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
					.offset = 0,
					.size = sizeof(TAAPushConstants)
				}
			});
		}

		if ( m_pipelineLayout == nullptr )
		{
			TraceError{TracerTag} << "Failed to create pipeline layout !";

			return false;
		}

		/* Graphics pipeline. NOTE: Created against [0], recorded into either ping-pong
		 * target — Vulkan render pass compatibility (identical format/ops), same trick
		 * as the RTGI temporal pass. */
		size_t variant = 0;

		for ( auto & pipeline : m_pipelines )
		{
			std::string name{"TAAResolve"};
			std::string source{"#version 450\n"};

			if ( (variant & LargeChangeVariant) != 0 )
			{
				name += "LargeChange";
				source += "#define EMEN_TAA_LARGE_CHANGE 1\n";
			}

			if ( (variant & MediaVariant) != 0 )
			{
				name += "Media";
				source += "#define EMEN_TAA_MEDIA 1\n";
			}

			const auto fragmentModule = renderer.shaderManager().getShaderModuleFromSourceCode(renderer.device(), name + "FS", Saphir::ShaderType::FragmentShader, source + resolveBody);

			if ( fragmentModule == nullptr )
			{
				TraceError{TracerTag} << "Failed to compile the shader '" << name << "FS' !";

				return false;
			}

			pipeline = this->createFullscreenPipeline(ClassId, name, vertexModule, fragmentModule, m_pipelineLayout, m_historyTargets[0]);

			if ( pipeline == nullptr )
			{
				TraceError{TracerTag} << "Failed to create the pipeline '" << name << "' !";

				return false;
			}

			++variant;
		}

		/* Per-frame descriptor sets. */
		m_descriptorSets = this->createPerFrameDescriptorSets(descriptorSetLayout, ClassId, "TAADescSet");

		if ( m_descriptorSets.empty() )
		{
			TraceError{TracerTag} << "Failed to create per-frame descriptor sets !";

			return false;
		}

		return true;
	}

	void
	TAA::destroy () noexcept
	{
		m_descriptorSets.clear();

		for ( auto & pipeline : m_pipelines )
		{
			pipeline.reset();
		}

		m_pipelineLayout.reset();

		for ( auto & target : m_historyTargets )
		{
			target.destroy();
		}

		m_debugTarget.destroy();

		m_historyValid = false;
		m_historyWriteIndex = 0;
	}

	/* ---- Execute ---- */

	const TextureInterface &
	TAA::execute (const CommandBuffer & commandBuffer, const TextureInterface & inputColor, const FrameContext & context) noexcept
	{
		/* The view reconstruction is made with the chain (PostProcessor::configure() fails without it). */
		if ( context.view == nullptr )
		{
			return inputColor;
		}

		const auto frameIndex = this->renderer().currentFrameIndex();

		const uint32_t writeIdx = m_historyWriteIndex;
		const uint32_t readIdx = 1U - writeIdx;

		/* Update the per-frame descriptor set: current input + history ping-pong. */
		static_cast< void >(m_descriptorSets[frameIndex]->writeCombinedImageSampler(0, inputColor));

		if ( context.depth != nullptr )
		{
			static_cast< void >(m_descriptorSets[frameIndex]->writeCombinedImageSampler(1, *context.depth));
		}

		if ( context.velocity != nullptr )
		{
			static_cast< void >(m_descriptorSets[frameIndex]->writeCombinedImageSampler(2, *context.velocity));
		}

		static_cast< void >(m_descriptorSets[frameIndex]->writeCombinedImageSampler(3, m_historyTargets[readIdx]));

		/* The reactive mask, or the input colour as a stand-in the shader never reads (reactiveEnabled = 0): the binding
		 * is statically used, so it must always hold a valid image. */
		static_cast< void >(m_descriptorSets[frameIndex]->writeCombinedImageSampler(4, context.reactive != nullptr ? *context.reactive : inputColor));

		/* The producer writes its targets on every frame the scene holds a medium (PostProcessStack::syncSlotPairings()). Without one, the same
		 * stand-in, which the variant recorded does not read. */
		const bool withMedia = m_mediaTransmittance != nullptr && m_mediaStanding != nullptr && context.clouds != nullptr && !context.clouds->empty();
		const bool withCombustion = withMedia && context.clouds->combustionCount() > 0;

		static_cast< void >(m_descriptorSets[frameIndex]->writeCombinedImageSampler(MediaBinding, withMedia ? *m_mediaTransmittance : inputColor));
		static_cast< void >(m_descriptorSets[frameIndex]->writeCombinedImageSampler(MediaStandingBinding, withMedia ? *m_mediaStanding : inputColor));
		static_cast< void >(m_descriptorSets[frameIndex]->writeUniformBufferObject(ViewBinding, *context.view));

		/* A view that is not the previous frame's (a camera cut, another scene): the history is another picture. */
		if ( context.frameView != nullptr && !context.frameView->frameHistoryContinues() )
		{
			m_historyValid = false;
		}

		/* Without velocity there is no valid reprojection: pass the input through
		 * (alpha 1) rather than accumulating a smear. */
		const bool historyUsable = m_historyValid && context.velocity != nullptr && context.depth != nullptr;

		/* PRE-EXPOSURE (D5): r from two stored values — this frame's and the history's own — never accumulated, and
		 * 1 after any reset (the HDRP white-flash bug: a stale previous exposure on the frame after a reset). */
		const auto preExposure = std::isfinite(context.preExposure) && context.preExposure > 0.0F ? context.preExposure : 1.0F;
		const auto historyRescale = historyUsable && m_historyPreExposure > 0.0F ? preExposure / m_historyPreExposure : 1.0F;

		/* The large-change variant on the frames a discontinuity marks (and only where the test is on: 1 = off). */
		const bool withLargeChange = context.temporalDiscontinuity && m_parameters.largeChangeThreshold < 1.0F;
		const auto variant = (withLargeChange ? LargeChangeVariant : 0) | (withMedia ? MediaVariant : 0);
		const auto & pipeline = **std::next(m_pipelines.cbegin(), static_cast< std::ptrdiff_t >(variant));

		const TAAPushConstants pc{
			.texelSizeX = 1.0F / static_cast< float >(m_historyTargets[writeIdx].width()),
			.texelSizeY = 1.0F / static_cast< float >(m_historyTargets[writeIdx].height()),
			.alpha = historyUsable ? m_parameters.alpha : 1.0F,
			.varianceGamma = m_parameters.varianceGamma,
			.lumaWeighting = m_parameters.lumaWeighting ? 1.0F : 0.0F,
			/* NDC jitter -> UV units (frame-history contract, see the shader note). */
			.jitterUVX = context.projectionJitter.x() * 0.5F,
			.jitterUVY = context.projectionJitter.y() * 0.5F,
			.debugNonFinite = m_parameters.debugNonFinite ? 1.0F : 0.0F,
			.displayExposure = context.residualExposure,
			.debugView = 0.0F,
			.reactiveEnabled = context.reactive != nullptr ? 1.0F : 0.0F,
			.historyRescale = historyRescale,
			.largeChangeThreshold = m_parameters.largeChangeThreshold * (withCombustion ? MediaLargeChangeShare : 1.0F)
		};

		IndirectPostProcessEffect::recordFullscreenPass(
			commandBuffer,
			m_historyTargets[writeIdx],
			pipeline,
			*m_pipelineLayout,
			*m_descriptorSets[frameIndex],
			&pc,
			sizeof(pc)
		);

		/* Flip the ping-pong: the freshly resolved image becomes next frame's history. */
		m_historyWriteIndex = readIdx;
		m_historyValid = true;
		m_historyPreExposure = preExposure;

		/* DEBUG VIEW: the same resolve recorded a second time with the same inputs (the history read above is
		 * untouched by the first pass, which wrote the other ping-pong image), painting its decision into its own
		 * target — shown instead of the resolve, while the history keeps accumulating for real. Same format as the
		 * history: the pipeline created against it is render-pass compatible. */
		if ( m_parameters.debugView != 0U )
		{
			auto debugPushConstants = pc;
			debugPushConstants.debugView = static_cast< float >(m_parameters.debugView);

			IndirectPostProcessEffect::recordFullscreenPass(
				commandBuffer,
				m_debugTarget,
				pipeline,
				*m_pipelineLayout,
				*m_descriptorSets[frameIndex],
				&debugPushConstants,
				sizeof(debugPushConstants)
			);

			return m_debugTarget;
		}

		return m_historyTargets[writeIdx];
	}
}
