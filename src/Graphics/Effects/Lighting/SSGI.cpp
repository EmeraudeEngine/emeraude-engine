/*
 * src/Graphics/Effects/Lighting/SSGI.cpp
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

#include "SSGI.hpp"

/* STL inclusions. */
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <string>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/Effects/Shared/CompactDepthGLSL.hpp"
#include "Graphics/Effects/Shared/GBufferTexelGLSL.hpp"
#include "Graphics/Effects/Shared/ViewDepthGLSL.hpp"
#include "Graphics/Effects/Shared/ViewReconstructionGLSL.hpp"
#include "Graphics/FrameView.hpp"
#include "Graphics/PerceptualQualityFactor.hpp"
#include "Graphics/Renderer.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"
#include "PrimaryServices.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/Types.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/TextureInterface.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class CommandBuffer;
	class DescriptorSetLayout;
}

namespace
{
	using namespace EmEn;

	/** @brief How many G-buffer texels a pixel of the two passes covers along each side: they run at half resolution.
	 * The ONE statement of it — create() sizes the targets with it and gives it to the shaders (GBufferTexelGLSL). */
	constexpr uint32_t Reduction{2};

	/** @brief The 16-bit copy of the depth the two passes take their samples in (CompactDepthGLSL). */
	constexpr auto CompactDepthFormat{VK_FORMAT_R16_UINT};

	/** @brief The horizon's texture of the samples (after the depth and the normals), then its view reconstruction. */
	constexpr uint32_t HorizonSampleDepthBinding{2};
	constexpr uint32_t HorizonViewBinding{3};
	/** @brief The trace's material-properties sampler (the light-face bit of a hit), its texture of the samples and its sky-visibility
	 * sampler, then its view reconstruction: after five samplers, or six with the sky visibility. */
	constexpr uint32_t TraceMaterialPropertiesBinding{3};
	constexpr uint32_t TraceSampleDepthBinding{4};
	constexpr uint32_t TraceSkyVisibilityBinding{5};
	constexpr uint32_t TraceViewBinding{5};
	constexpr uint32_t TraceSkyViewBinding{6};

	/* The copy of the depth, after its version, EMEN_VIEW_DEPTH_GLSL and the code's two sources (CompactDepthGLSL). */
	constexpr auto SSGICompactDepthFragmentShader = R"GLSL(
layout(location = 0) in vec2 vUV;
layout(location = 0) out uint outCode;

layout(set = 0, binding = 0) uniform sampler2D depthTex;

void main()
{
	outCode = emCompactDepth(texelFetch(depthTex, ivec2(gl_FragCoord.xy), 0).r);
}
)GLSL";

	/* SSGI sky-visibility pass: a GTAO horizon search (Jimenez, Wu, Pesce, Jarabo, "Practical
	 * Realtime Strategies for Accurate Indirect Occlusion", SIGGRAPH 2016 courses; implementation
	 * reference: Intel XeGTAO, MIT licence, https://github.com/GameTechDev/XeGTAO — the slice
	 * integral, the arc formula and the bent-normal integrals below are transcribed from it).
	 *
	 * WHAT IT IS FOR. The traced lane measures the sky with rays: RTGI casts each hemisphere ray to
	 * the FAR PLANE, and a ray that escapes returns sky radiance. The screen-space lane had no sky
	 * term at all, so the scene kept the raster's own diffuse IBL leg at full weight — the
	 * irradiance cubemap applied as if every surface saw the whole sky. Measured on `sponza`
	 * (2026-09-13, upper gallery, exposure PINNED at f/11 - 1/250 s - ISO 100, 2880x1620, 0 VUID):
	 * 11.2/255 mean on the traced lane against 52.8 on the screen-space one, the galleries lit as
	 * if the courtyard had no roof. With this pass: 29.2. The acceptance table (including the
	 * open-sky case) is in the graphics doc 13-12 § 18.
	 *
	 * WHAT IT COMPUTES. Per pixel, N slices (planes through the view vector) are walked on BOTH
	 * sides; each depth sample updates that side's HORIZON (the highest angle from the view vector
	 * an occluder reaches). The arc between the two horizons, integrated against the cosine lobe of
	 * the surface normal, is the visibility V; the mean direction of that arc is the BENT NORMAL.
	 * The trace pass then samples the baked irradiance cubemap along the bent normal and scales it
	 * by V — the sky irradiance the pixel actually receives.
	 *
	 * ⚠️ THE INVARIANT (2026-12-24, graphics doc 13-12 § 18): an open plane under the sky reads V = 1 from EVERY view.
	 * V must not depend on the camera — the denoiser's history lays two views side by side, and an error that follows
	 * the view draws the old edge of the screen on a plain floor. Three rules hold it:
	 * - the slices are uniform around the VIEW VECTOR, not on the screen as in XeGTAO (same correction as Mirko Salm's
	 *   GT-VBAO, https://www.shadertoy.com/view/XXGSDd, 2024; derived here, no code taken);
	 * - a sample lies ON the surface AND in its slice: the stored depth is interpolated at the sample's own UV
	 *   (sampleHorizonCos()). XeGTAO moves the sample to the centre of its nearest texel instead, out of the slice;
	 * - V is the visible arc over the OPEN one, summed on the same slices: their noise cancels, instead of being cut on
	 *   one side by a clamp to 1.
	 * It holds for a normal on the eye's side, or tilted a little past it by a normal map: the arc integrals are not
	 * defined for a surface seen from behind.
	 *
	 * ⚠️ An occluder OFF SCREEN is invisible to this search (a roof behind the camera). That is the
	 * structural limit of the lane, not a defect of this pass: out-of-frame samples are skipped
	 * rather than clamped to the border, because a clamped sampler recycles the edge depth and
	 * paints a false occlusion band along the frame (the trap the SSAO kernel documents).
	 *
	 * Descriptor set 0 (input textures — per-frame):
	 *   binding 0: depth texture
	 *   binding 1: normals texture (view space)
	 *   binding 2: the depth of the samples, the same texture or its 16-bit copy (CompactDepthGLSL)
	 *   binding 3: the view reconstruction (ViewReconstructionGLSL)
	 */
	constexpr auto SSGIHorizonFragmentShader = R"GLSL(
layout(location = 0) in vec2 vUV;
/* xyz = WORLD-space bent normal, w = cosine-weighted visibility. */
layout(location = 0) out vec4 outBentVisibility;

layout(set = 0, binding = 0) uniform sampler2D depthTex;
layout(set = 0, binding = 1) uniform sampler2D normalTex;
layout(set = 0, binding = 2) uniform EmSampleDepthSampler sampleDepthTex;
)GLSL";

	/* The horizon search's body, after its header, the G-buffer texel helpers and the view reconstruction (binding 3). */
	constexpr auto SSGIHorizonFragmentBody = R"GLSL(
layout(push_constant) uniform PushConstants
{
	vec4 invViewCol0;	/* xyz = inverse view rotation column 0, w = search radius in world units. */
	vec4 invViewCol1;	/* xyz = inverse view rotation column 1, w = falloff range (fraction of the radius). */
	vec4 invViewCol2;	/* xyz = inverse view rotation column 2, w = animated-noise frame index (< 0 = frozen). */
	uint sliceCount;
	uint stepCount;
};

const float PI = 3.14159265;
const float PI_HALF = 1.57079633;

/* Reconstruct the RECONSTRUCTION-space position from UV and depth: view space with Z negated (the distance along the
 * view axis is positive, view-space Z is negative in front of the camera), which is the space the whole screen-space
 * family works in — through the frame's inverse projection (ViewReconstructionGLSL), never a scalar linearisation: the
 * chain's clip planes were frozen at 0.1 / 1000, up to 2.1x off with a wide lens (2026-10-25). The FAST helper: called in
 * the horizon march, the full matrix product is what a marching loop must not pay (graphics doc 13-12 § 41). */
vec3 reconstructPosition (vec2 uv, float depth)
{
	vec3 viewPosition = emViewPositionFast(uv, depth);

	return vec3(viewPosition.xy, -viewPosition.z);
}

/* PCG integer hash -> decorrelated white noise from integer pixel coordinates (same generator as
 * the trace pass: a fract(sin(dot(...))) hash beats against float precision and freezes into a
 * grid the denoiser cannot remove). */
uint pcgHash (uint v)
{
	v = v * 747796405u + 2891336453u;
	uint s = ((v >> ((v >> 28u) + 4u)) ^ v) * 277803737u;
	return (s >> 22u) ^ s;
}

vec2 hash2 (uvec2 p)
{
	uint h = pcgHash(p.x + pcgHash(p.y));
	return vec2(float(h & 0xffffu), float((h >> 16u) & 0xffffu)) * (1.0 / 65535.0);
}

/* The horizon a sample raises on its side of a slice: the cosine of its angle to V, or lowHorizonCos (the tangent plane)
 * when it raises nothing.
 * THE POINT. The value a depth buffer stores is affine in the screen UV over a plane, in perspective as in orthographic:
 * interpolated between the four texels around the UV, it is the plane's own. The nearest texel's depth unprojected at the
 * sample's UV is a point beside the surface, and a horizon search keeps the highest one: a floor then hides the sky from
 * itself (graphics doc 13-12 § 18). Written a + (b - a) * t: four equal depths give that depth, to the bit, which
 * mix() does not promise. The gather reads the corner its four texels share: its footprint cannot disagree with the
 * weights by a rounding.
 * THE FADE (falloff: x = slope, y = offset) reads the farther of two distances: the point's, and the front-most of the
 * four texels'. Across a silhouette the point floats in the gap between the two surfaces. With its own distance alone, an
 * object out of the radius put an occluder inside it, on the view ray, and a dark halo on the wall behind.
 * ⚠️ Out of the image, a sample is SKIPPED, never clamped — see the header. The background occludes nothing. */
float sampleHorizonCos (vec2 uv, ivec2 gbufferSize, vec3 P, vec3 V, float lowHorizonCos, vec2 falloff)
{
	vec2 position = uv * vec2(gbufferSize) - 0.5;

	if (any(lessThan(position, vec2(0.0))) || any(greaterThan(position, vec2(gbufferSize - ivec2(1)))))
	{
		return lowHorizonCos;
	}

	vec2 firstTexel = floor(position);
	vec2 weight = position - firstTexel;
	/* x = (0, 1), y = (1, 1), z = (1, 0), w = (0, 0). */
	vec4 quad = emSampleDepths(textureGather(sampleDepthTex, (firstTexel + 1.0) / vec2(gbufferSize), 0));
	float frontDepth = emNearestDepth(emNearestDepth(quad.x, quad.y), emNearestDepth(quad.z, quad.w));

	if (emNothingDrawn(frontDepth))
	{
		return lowHorizonCos;
	}

	vec2 rows = quad.wx + (quad.zy - quad.wx) * weight.x;
	vec3 delta = reconstructPosition(uv, rows.x + (rows.y - rows.x) * weight.y) - P;
	float deltaLength = length(delta);

	if (deltaLength <= 0.00001)
	{
		return lowHorizonCos;
	}

	float fadeDistance = max(deltaLength, distance(reconstructPosition(uv, frontDepth), P));

	return mix(lowHorizonCos, dot(delta / deltaLength, V), clamp(fadeDistance * falloff.x + falloff.y, 0.0, 1.0));
}

void main()
{
	/* The G-buffer texel this pixel stands for (GBufferTexelGLSL): at half resolution vUV is the corner four texels
	 * share, where a NEAREST read returns one of the four on the rounding of the UV (the 10 px column grid at
	 * 1280 x 720, graphics doc 13-12 § 45). Depth and normal come from THAT texel, and the centre is unprojected at
	 * its centre, never at vUV. */
	const ivec2 gbufferSize = textureSize(depthTex, 0);
	const ivec2 centerTexel = emGBufferTexel(gbufferSize);
	const vec2 centerUV = emGBufferTexelUV(centerTexel, gbufferSize);
	float centerDepth = texelFetch(depthTex, centerTexel, 0).r;

	/* Background: nothing to occlude, and the trace pass skips those pixels anyway. */
	if (emNothingDrawn(centerDepth))
	{
		outBentVisibility = vec4(0.0, 0.0, 0.0, 1.0);

		return;
	}

	vec3 rawN = texelFetch(normalTex, centerTexel, 0).rgb;

	if (dot(rawN, rawN) < 0.0001)
	{
		outBentVisibility = vec4(0.0, 0.0, 0.0, 1.0);

		return;
	}

	mat3 invViewRot = mat3(invViewCol0.xyz, invViewCol1.xyz, invViewCol2.xyz);
	float radius = invViewCol0.w;
	float falloffFraction = invViewCol1.w;
	float noiseFrameIndex = invViewCol2.w;

	vec3 P = reconstructPosition(centerUV, centerDepth);
	/* Reconstruction space: the view-space normal with Z negated. */
	vec3 N = normalize(vec3(rawN.x, rawN.y, -rawN.z));
	/* The direction from the surface back to the eye — the axis every slice turns around. An orthographic camera (its clip
	 * w does not depend on the depth) sees every pixel along the view axis: from P, the samples left their slice there. */
	vec3 V = emView.projection[2][3] == 0.0 ? vec3(0.0, 0.0, -1.0) : normalize(-P);

	/* Distance falloff of an occluder, XeGTAO's affine form. ⚠️ The fraction is SMALL here on
	 * purpose (0.2 by default, not XeGTAO's 0.615): a far roof must occlude the sky at full
	 * strength, and the fade exists only to keep geometry from popping as it crosses the radius. */
	float falloffRange = max(falloffFraction * radius, 0.0001);
	vec2 falloff = vec2(-1.0, radius * (1.0 - falloffFraction)) / falloffRange + vec2(0.0, 1.0);

	vec2 noise = hash2(uvec2(gl_FragCoord.xy));

	if (noiseFrameIndex >= 0.0)
	{
		/* R2 low-discrepancy sequence (Roberts 2018) — the same temporal decorrelation the trace
		 * uses, so the shared denoiser AVERAGES the estimator error instead of freezing it. */
		noise = fract(noise + noiseFrameIndex * vec2(0.7548776662, 0.5698402909));
	}

	/* The view-space displacement of ONE whole UV unit along each screen axis, at the centre's depth-buffer value. At a
	 * constant depth value the view Z is constant and the view XY are affine in the UV — in perspective (jittered or
	 * not) as in orthographic — so these differences are exact, not a local approximation, and the out-of-screen UV is
	 * only an operand of the matrix. uvToViewY carries the projection's Y direction. The inverse gives the UV of a
	 * displacement in that plane. */
	vec2 uvToViewX = reconstructPosition(centerUV + vec2(1.0, 0.0), centerDepth).xy - P.xy;
	vec2 uvToViewY = reconstructPosition(centerUV + vec2(0.0, 1.0), centerDepth).xy - P.xy;
	mat2 viewToUV = inverse(mat2(uvToViewX, uvToViewY));

	/* Two directions that make an orthonormal frame with V: the plane the slices are spread in. */
	vec3 sliceX = normalize(cross(V, abs(V.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
	vec3 sliceY = cross(V, sliceX);

	/* What one step of the samples' depth spans here, in metres along the view axis (the rule of SSAO's depthStepMetres()). It grows
	 * as the distance, like a texel, and stays under it: 0.02 to 0.04 % of the distance in 16 bits, a quarter of a texel at 1280 pixels. */
	float depthStep = abs(reconstructPosition(centerUV, min(centerDepth + emSampleDepthStep(centerDepth), EmNearPlaneDepth)).z - P.z);

	float visibleArc = 0.0;
	float openArc = 0.0;
	vec3 bentNormal = vec3(0.0);

	for (uint slice = 0u; slice < sliceCount; ++slice)
	{
		float phi = (float(slice) + noise.x) / float(sliceCount) * PI;

		/* The slice: (V, sliceTangent) spans its plane, ORTHONORMAL as the arc integrals below assume, and axisVec is
		 * the plane's normal. ⚠️ phi turns around V. Uniform on the SCREEN instead, the slices crowd along the
		 * long side of the image (its aspect) and across the ray of a pixel away from the centre: their mean then
		 * depends on the view — 0.80 for an open floor seen edge-on at the centre of a 16:9 image, where it must be 1. */
		vec3 sliceTangent = sliceX * cos(phi) + sliceY * sin(phi);

		/* Where the slice goes on the screen: the tangent brought along the ray into the plane of constant depth. It
		 * cannot vanish (a projection along V never shortens a vector perpendicular to V), and V.z is never 0 on a
		 * visible point. uvPerUnit is the UV of one world unit in that direction. */
		vec2 uvPerUnit = viewToUV * normalize(sliceTangent.xy - V.xy * (sliceTangent.z / V.z));

		/* The shortest step: one texel along the direction's longer axis (XeGTAO's minimum is 1.3), and four steps of the
		 * samples' depth. Under it two depths differ by their rounding: the point found stands anywhere above the surface. A
		 * slope 2 km away read V = 0.91 instead of 1 with the texel alone. */
		vec2 texelsPerUnit = abs(uvPerUnit * vec2(gbufferSize));
		float shortestStep = max(1.0 / max(texelsPerUnit.x, texelsPerUnit.y), 4.0 * depthStep);

		vec3 axisVec = cross(sliceTangent, V);
		/* The normal projected into the slice plane, and its angle to the view vector. */
		vec3 projectedNormal = N - axisVec * dot(N, axisVec);
		float projectedNormalLength = length(projectedNormal);

		if (projectedNormalLength < 0.0001)
		{
			continue;
		}

		float cosNorm = clamp(dot(projectedNormal, V) / projectedNormalLength, -1.0, 1.0);
		float n = (dot(sliceTangent, projectedNormal) < 0.0 ? -1.0 : 1.0) * acos(cosNorm);
		float sinN = sin(n);

		/* Horizons start on the TANGENT PLANE (nothing occludes), one per side. */
		float lowHorizonCos0 = cos(n + PI_HALF);
		float lowHorizonCos1 = cos(n - PI_HALF);
		float horizonCos0 = lowHorizonCos0;
		float horizonCos1 = lowHorizonCos1;

		for (uint step = 0u; step < stepCount; ++step)
		{
			/* Quadratic step distribution: detail in the near field, reach in the far one. */
			float stepNorm = (float(step) + noise.y) / float(stepCount);
			vec2 uvOffset = uvPerUnit * max(radius * stepNorm * stepNorm, shortestStep);

			horizonCos0 = max(horizonCos0, sampleHorizonCos(centerUV + uvOffset, gbufferSize, P, V, lowHorizonCos0, falloff));
			horizonCos1 = max(horizonCos1, sampleHorizonCos(centerUV - uvOffset, gbufferSize, P, V, lowHorizonCos1, falloff));
		}

		/* The two horizon angles, signed around the view vector and clamped to the hemisphere of
		 * the projected normal. */
		float h0 = n + clamp(-acos(clamp(horizonCos1, -1.0, 1.0)) - n, -PI_HALF, PI_HALF);
		float h1 = n + clamp(acos(clamp(horizonCos0, -1.0, 1.0)) - n, -PI_HALF, PI_HALF);

		/* Visibility: the cosine-weighted arc integral of the unoccluded part of the slice, and the same integral with
		 * nothing in the way (both horizons on the tangent plane). */
		float iarc0 = (cosNorm + 2.0 * h0 * sinN - cos(2.0 * h0 - n)) * 0.25;
		float iarc1 = (cosNorm + 2.0 * h1 * sinN - cos(2.0 * h1 - n)) * 0.25;
		visibleArc += projectedNormalLength * (iarc0 + iarc1);
		openArc += projectedNormalLength * (cosNorm + n * sinN);

		/* Bent normal: the same arc, integrated as a DIRECTION — t0 along the slice tangent, t1
		 * along the view vector (XeGTAO's closed forms). */
		float t0 = (6.0 * sin(h0 - n) - sin(3.0 * h0 - n) + 6.0 * sin(h1 - n) - sin(3.0 * h1 - n) + 16.0 * sinN - 3.0 * (sin(h0 + n) + sin(h1 + n))) / 12.0;
		float t1 = (-cos(3.0 * h0 - n) - cos(3.0 * h1 - n) + 8.0 * cos(n) - 3.0 * (cos(h0 + n) + cos(h1 + n))) / 12.0;
		bentNormal += (sliceTangent * t0 + V * t1) * projectedNormalLength;
	}

	/* openArc averages 1 over every direction, but three slices give 0.91 to 1.05 on a surface seen edge-on. Dividing by
	 * it, instead of by sliceCount, gives exactly 1 when no sample rises above the tangent plane, and keeps 0 when both
	 * horizons reach the view vector. It is ~0 when nothing was measured: ONE slice that misses the normal, or a normal
	 * turned away from the eye. */
	float visibility = openArc > 0.0001 ? clamp(visibleArc / openArc, 0.0, 1.0) : 1.0;

	/* Reconstruction space -> view space (Z back) -> world space, for the irradiance lookup. */
	vec3 bentNormalWorld = invViewRot * vec3(N.x, N.y, -N.z);

	if (dot(bentNormal, bentNormal) > 0.00000001)
	{
		bentNormal = normalize(bentNormal);
		bentNormalWorld = invViewRot * vec3(bentNormal.x, bentNormal.y, -bentNormal.z);
	}

	/* Safety net: a non-finite value here would reach the trace as a NaN irradiance and black out
	 * the pixel through the whole denoiser history. */
	if (any(isnan(bentNormalWorld)) || any(isinf(bentNormalWorld)) || isnan(visibility) || isinf(visibility))
	{
		outBentVisibility = vec4(0.0, 0.0, 0.0, 1.0);

		return;
	}

	outBentVisibility = vec4(bentNormalWorld, visibility);
}
)GLSL";

	/* SSGI trace pass: one-bounce diffuse indirect lighting via screen-space ray marching.
	 * For each pixel, casts cosine-weighted hemisphere rays through the depth buffer.
	 * On hit, samples the scene color at the hit UV to produce indirect radiance
	 * (color bleeding). This is the screen-space approximation of RTGI.
	 *
	 * Descriptor set 0 (input textures — per-frame):
	 *   binding 0: depth texture
	 *   binding 1: normals texture
	 *   binding 2: scene color texture (HDR, for bounce color sampling)
	 *   binding 3: material properties (packed nibbles: the light-face bit of a hit, R low nibble bit 1)
	 *   binding 4: the depth of the samples, the depth texture or its 16-bit copy (CompactDepthGLSL)
	 *   binding 5: sky visibility (bent normal + V), the previous pass of this same effect —
	 *              declared by the EMEN_SSGI_SKY_VISIBILITY variant only
	 *   binding 5 (6 with the sky visibility): the view reconstruction (ViewReconstructionGLSL), spliced by create()
	 *
	 * Descriptor set 1 (bindless textures, sky-visibility variant only — BindlessTextureManager):
	 *   binding 3: samplerCube[] whose reserved slot 1 holds the scene's baked irradiance cubemap
	 *
	 * ⚠️ The source below carries NO `#version`: createPipelines() prepends it, followed by the variant's
	 * define and extension, then what reads the samples. A `#extension` must precede every non-preprocessor token, so it cannot
	 * be moved inside the `#ifdef` blocks below.
	 */
	constexpr auto SSGITraceFragmentShaderBody = R"GLSL(
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outIndirect;

layout(set = 0, binding = 0) uniform sampler2D depthTex;
layout(set = 0, binding = 1) uniform sampler2D normalTex;
layout(set = 0, binding = 2) uniform sampler2D colorTex;
layout(set = 0, binding = 3) uniform sampler2D materialPropsTex;
layout(set = 0, binding = 4) uniform EmSampleDepthSampler sampleDepthTex;

#ifdef EMEN_SSGI_SKY_VISIBILITY
layout(set = 0, binding = 5) uniform sampler2D horizonTex;
layout(set = 1, binding = 3) uniform samplerCube texturesCube[];

/* Reserved bindless slot of the scene's baked irradiance cubemap (BindlessTextureManager).
 * It stores E/pi, normalized, and is parked on the engine's BLACK default when the scene derives
 * no lighting from a sky — which is why the sky luminance below doubles as the "there is a sky"
 * flag, exactly as it does for RTGI. */
const uint IrradianceCubemapSlot = 1u;
#endif
)GLSL";

	/* The trace's body, after its header, the G-buffer texel helpers and the view reconstruction (binding 5, or 6 with
	 * the sky visibility). */
	constexpr auto SSGITraceFragmentShaderMain = R"GLSL(
layout(push_constant) uniform PushConstants
{
	float texelSizeX;
	float texelSizeY;
	float maxDistance;
	float thickness;
	uint sampleCount;
	uint stepCount;
	float noiseFrameIndex;	/* R2 sequence index; < 0 = frozen pattern. */
	float skyLuminance;		/* Scale of the irradiance cubemap, in nits (0 = no sky). */
	uint iblSlotBase;		/* The frame's IBL group in the bindless table (BindlessTextureManager::iblSlotBase()). */
};

/* The trace's "reconstruction space": view-space X and Y, and the distance along the view axis as a POSITIVE Z — through
 * the frame's projection and its inverse (ViewReconstructionGLSL), never a scalar linearisation: the chain's clip planes
 * were frozen at 0.1 / 1000, up to 2.1x off with a wide lens (2026-10-25). The depth of a view position depends on its
 * Z alone (perspective, jittered or not, and orthographic), so X = Y = 0 stand in. */
float linearizeDepth (float depth)
{
	return emViewDepthFast(depth);
}

/* Reconstruct the position from UV and depth. The FAST helpers: called at every march step and refinement step, the
 * full matrix product cost +0.73 ms on an Intel iGPU (graphics doc 13-12 § 41). */
vec3 reconstructPosition (vec2 uv, float depth)
{
	vec3 viewPosition = emViewPositionFast(uv, depth);

	return vec3(viewPosition.xy, -viewPosition.z);
}

/* Project a position back to screen UV. */
vec2 projectToUV (vec3 viewPos)
{
	return emUVFromViewFast(vec3(viewPos.xy, -viewPos.z));
}

/* PCG integer hash → decorrelated white noise from integer pixel coordinates (same
 * upgrade as RTGI: the former fract(sin(dot(...))) hash has float-precision beating and
 * produced a fixed grid/banding pattern the spatial denoiser cannot remove). */
uint pcgHash (uint v)
{
	v = v * 747796405u + 2891336453u;
	uint s = ((v >> ((v >> 28u) + 4u)) ^ v) * 277803737u;
	return (s >> 22u) ^ s;
}

vec2 hash2 (uvec2 p)
{
	uint h = pcgHash(p.x + pcgHash(p.y));
	return vec2(float(h & 0xffffu), float((h >> 16u) & 0xffffu)) * (1.0 / 65535.0);
}

/* Generate a cosine-weighted hemisphere sample direction. */
vec3 hemispherePoint (uint i, vec2 noise)
{
	float fi = float(i);
	float angle = fi * 2.399963 + noise.x * 6.283185;
	float r = sqrt((fi + 0.5) / float(sampleCount));
	float z = sqrt(1.0 - r * r);
	return vec3(cos(angle) * r, sin(angle) * r, z);
}

/* Screen-edge fade: 0 at edges, 1 at center. */
float screenEdgeFade (vec2 uv)
{
	vec2 fade = smoothstep(vec2(0.0), vec2(0.05), uv)
			  * smoothstep(vec2(0.0), vec2(0.05), vec2(1.0) - uv);
	return fade.x * fade.y;
}

void main()
{
	/* The G-buffer texel this pixel stands for (GBufferTexelGLSL): at half resolution vUV is the corner four texels
	 * share, where a NEAREST read returns one of the four on the rounding of the UV (the 10 px column grid at
	 * 1280 x 720, graphics doc 13-12 § 45). Depth and normal come from THAT texel, and the centre is unprojected at
	 * its centre, never at vUV. */
	const ivec2 gbufferSize = textureSize(depthTex, 0);
	const ivec2 centerTexel = emGBufferTexel(gbufferSize);
	const vec2 centerUV = emGBufferTexelUV(centerTexel, gbufferSize);
	float centerDepth = texelFetch(depthTex, centerTexel, 0).r;

	/* Skip far-plane fragments. */
	if (emNothingDrawn(centerDepth))
	{
		outIndirect = vec4(0.0);
		return;
	}

	vec3 centerPos = reconstructPosition(centerUV, centerDepth);

	/* Read view-space normal from MRT normal buffer. */
	vec3 rawN = texelFetch(normalTex, centerTexel, 0).rgb;

	if (dot(rawN, rawN) < 0.0001)
	{
		outIndirect = vec4(0.0);
		return;
	}

	/* Convert to reconstruction space (Z negated: linearDepth is positive,
	 * view-space Z is negative for objects in front of the camera). */
	vec3 normal = normalize(vec3(rawN.x, rawN.y, -rawN.z));

	/* Per-pixel random rotation to break banding. Temporal decorrelation: advance the
	 * rotation every frame along the R2 low-discrepancy sequence (Roberts 2018) so the
	 * GIDenoiser resolve AVERAGES the estimator error instead of freezing it as a static
	 * pattern (stable outliers read as "converged signal" the variance guide protects).
	 * The index is negative when the temporal chain is off: animated noise without
	 * accumulation boils. */
	vec2 noiseVec = hash2(uvec2(gl_FragCoord.xy));

	if (noiseFrameIndex >= 0.0)
	{
		noiseVec = fract(noiseVec + noiseFrameIndex * vec2(0.7548776662, 0.5698402909));
	}

	/* Build a tangent-space basis around the view-space normal.
	 * Robust construction: pick an up vector not parallel to the normal, then cross (same method
	 * as RTGI). The previous noise-based Gram-Schmidt degenerated to normalize(0) = NaN whenever the
	 * noise vector aligned with the normal (side walls seen edge-on) — the NaN then propagated
	 * through the apply pass (color += NaN) and blacked out whole surfaces. The per-sample random
	 * rotation is already provided by hemispherePoint() via noiseVec, so a deterministic basis here
	 * is fine. */
	vec3 up = abs(normal.z) < 0.999 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
	vec3 tangent = normalize(cross(up, normal));
	vec3 bitangent = cross(normal, tangent);
	mat3 TBN = mat3(tangent, bitangent, normal);

	/* Compute stride length from max distance and step count. */
	float strideLen = maxDistance / float(stepCount);

	/* Adaptive stride: scale with depth so distant pixels cover more ground. */
	float adaptiveStride = strideLen * max(1.0, centerPos.z * 0.1);

	/* Accumulate indirect radiance. */
	vec3 indirectLight = vec3(0.0);

	for (uint i = 0u; i < sampleCount; ++i)
	{
		vec3 sampleDir = TBN * hemispherePoint(i, noiseVec);

		/* Ensure the sample direction is in the hemisphere of the normal. */
		if (dot(sampleDir, normal) < 0.0)
		{
			sampleDir = -sampleDir;
		}

		/* Ray march through the depth buffer. Instead of requiring the ray to LAND inside a thin
		 * thickness window (which a coarse march over-steps — the reason SSGI missed adjacent visible
		 * light while SSR, with 128 fine steps, did not), we detect the FRONT->BEHIND crossing
		 * (prevDiff < 0, diff > 0) and binary-refine the intersection. This catches surfaces the
		 * step size would otherwise skip, at a fraction of SSR's per-ray budget. */
		bool hit = false;
		vec2 hitUV = vec2(0.0);
		float hitDist = 0.0;

		float prevDiff = -1.0;
		vec3 prevRayPos = centerPos;

		for (uint s = 1u; s <= stepCount; ++s)
		{
			vec3 rayPos = centerPos + sampleDir * adaptiveStride * float(s);

			/* Project to screen space. */
			vec2 sampleUV = projectToUV(rayPos);

			/* Out of screen bounds. */
			if (any(lessThan(sampleUV, vec2(0.0))) || any(greaterThan(sampleUV, vec2(1.0))))
			{
				break;
			}

			/* Compare depth at the projected position. */
			float sampleDepth = linearizeDepth(emSampleDepth(texture(sampleDepthTex, sampleUV)));
			float diff = rayPos.z - sampleDepth;

			/* Adaptive thickness based on distance (distant surfaces need larger threshold). */
			float adaptiveThick = thickness * max(1.0, sampleDepth * 0.05);

			/* Crossing: the ray went from in front of the surface to behind it. */
			if (prevDiff < 0.0 && diff > 0.0)
			{
				/* Binary-refine the intersection between the last two samples. */
				vec3 lo = prevRayPos;
				vec3 hi = rayPos;

				for (uint b = 0u; b < 8u; ++b)
				{
					vec3 mid = 0.5 * (lo + hi);
					float midDepth = linearizeDepth(emSampleDepth(texture(sampleDepthTex, projectToUV(mid))));

					if (mid.z - midDepth > 0.0)
					{
						hi = mid;
					}
					else
					{
						lo = mid;
					}
				}

				vec2 refUV = projectToUV(hi);
				float refDepth = linearizeDepth(emSampleDepth(texture(sampleDepthTex, refUV)));

				/* Reject false crossings (silhouette / background gap): after refinement the ray
				 * must sit just behind the surface, not far behind it. */
				if ((hi.z - refDepth) < adaptiveThick)
				{
					hitUV = refUV;
					hitDist = length(hi - centerPos);
					hit = true;
					break;
				}
			}

			prevDiff = diff;
			prevRayPos = rayPos;
		}

		if (hit)
		{
			/* The scene colour at the hit point (the indirect bounce), and its material properties, from the SAME texel:
			 * a filtered colour read beside a nearest flag read let a panel's edge leak half of its 7 800 nits into a
			 * texel flagged "wall" (2026-10-25). */
			ivec2 colorTexel = clamp(ivec2(hitUV * vec2(textureSize(colorTex, 0))), ivec2(0), textureSize(colorTex, 0) - 1);
			ivec2 hitTexel = clamp(ivec2(hitUV * vec2(textureSize(materialPropsTex, 0))), ivec2(0), textureSize(materialPropsTex, 0) - 1);
			vec3 hitColor = texelFetch(colorTex, colorTexel, 0).rgb;

			/* ⚠️ THE FACE OF A LIGHT brings nothing back (graphics doc 13-12 § 42): its pixel is the emission of a lamp
			 * whose light already reached every surface directly, so sampling it counted the lamp twice — labyrinth's
			 * walls received 4.7 times the direct light from their panels, where the traced lane read 0.26 (2026-10-25).
			 * A screen pixel cannot be split into emission and reflection (that needs an emission attachment), so the
			 * WHOLE hit is dropped: the reflected part lost is under 1 % for a 7 800-nit panel. Owner decision
			 * 2026-10-25 (an approximation by intent — see the doc before changing it). The ray still stops here: the
			 * panel occludes what lies behind it. Packed data: texelFetch, never a filtered read. */
			if ((uint(texelFetch(materialPropsTex, hitTexel, 0).r * 255.0 + 0.5) & 2u) != 0u)
			{
				hitColor = vec3(0.0);
			}

			/* Range fade — the RTGI curve, verbatim (Sep 2026): the transfer is already governed by
			 * the solid angle, so a fade proportional to the distance is NOT physical. This lane kept
			 * the linear `1 - hitDist / maxDistance` after RTGI retired it, halving every bounce found
			 * at mid-range; the two occupants of the IndirectDiffuse slot then differed by their
			 * attenuation as well as by their technique, and an A/B compared both at once. The fade
			 * only smooths the LAST FIFTH of the range, whose sole purpose is to keep geometry from
			 * popping as it crosses the maxDistance boundary. */
			float distFade = 1.0 - smoothstep(maxDistance * 0.8, maxDistance, hitDist);

			/* Screen edge fade at hit point to avoid artifacts at screen borders. */
			float edgeFade = screenEdgeFade(hitUV);

			/* hitColor is already the hit surface's outgoing radiance (the lit colour buffer),
			 * i.e. L_i. With cosine-weighted sampling the diffuse estimate is albedo * mean(L_i)
			 * (the receiver albedo is applied in the apply pass / omitted for white surfaces);
			 * there must be NO extra 1/PI here — dividing by PI made SSGI ~3.14x too dark. */
			indirectLight += hitColor * distFade * edgeFade;
		}
	}

	/* Normalize by sample count. Intensity is applied in the apply pass. */
	indirectLight = indirectLight / float(sampleCount);

#ifdef EMEN_SSGI_SKY_VISIBILITY
	/* THE SKY, the other half of the indirect diffuse — the half this lane used to leave to the
	 * raster, unoccluded (see the sky-visibility pass above). Same demodulated convention as the
	 * bounce: this is an irradiance E/pi in nits, the receiver's albedo is applied ONCE, at the
	 * combine. It matches the raster leg it takes over term for term — the same cubemap, the same
	 * luminance scale — with the visibility the raster could not measure.
	 * ⚠️ The bent normal is already WORLD space and the cubemap is sampled RAW (Y-up convention,
	 * no negation anywhere — same contract as the skybox and the material reflections). */
	vec4 skyVisibility = texture(horizonTex, vUV);

	indirectLight += texture(texturesCube[nonuniformEXT(iblSlotBase + IrradianceCubemapSlot)], skyVisibility.xyz).rgb * skyLuminance * skyVisibility.w;
#endif

	/* Safety net: never let a NaN/Inf or negative value reach the apply pass (color += gi would
	 * otherwise black out or blow up the pixel). */
	if (any(isnan(indirectLight)) || any(isinf(indirectLight)))
	{
		indirectLight = vec3(0.0);
	}

	indirectLight = max(indirectLight, vec3(0.0));

	outIndirect = vec4(indirectLight, 1.0);
}
)GLSL";

}

namespace EmEn::Graphics::Effects::Lighting
{
	using namespace Base;
	using namespace Vulkan;
	using namespace Saphir;

	bool
	SSGI::create (uint32_t width, uint32_t height) noexcept
	{
		auto & renderer = this->renderer();

		auto & settings = renderer.primaryServices().settings();

		/* User-facing parameters, engine-wide and persisted in the settings file.
		 * These override any constructor-provided values. */
		m_parameters.maxDistance = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseMaxDistanceKey, DefaultGraphicsPPIndirectDiffuseMaxDistance);
		m_parameters.intensity = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseIntensityKey, DefaultGraphicsPPIndirectDiffuseIntensity);
		m_parameters.thickness = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseSSThicknessKey, DefaultGraphicsPPIndirectDiffuseSSThickness);
		m_parameters.sampleCount = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPIndirectDiffuseSampleCountKey, DefaultGraphicsPPIndirectDiffuseSampleCount, MinGraphicsPPIndirectDiffuseSampleCount, MaxGraphicsPPIndirectDiffuseSampleCount);
		m_parameters.stepCount = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPIndirectDiffuseSSStepCountKey, DefaultGraphicsPPIndirectDiffuseSSStepCount, MinGraphicsPPIndirectDiffuseSSStepCount, MaxGraphicsPPIndirectDiffuseSSStepCount);
		m_parameters.skyVisibilityEnabled = settings.getOrSetDefault< bool >(GraphicsPPIndirectDiffuseSSSkyVisibilityEnabledKey, DefaultGraphicsPPIndirectDiffuseSSSkyVisibilityEnabled);
		m_parameters.skyVisibilityRadius = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseSSSkyVisibilityRadiusKey, DefaultGraphicsPPIndirectDiffuseSSSkyVisibilityRadius);
		m_parameters.skyVisibilityFalloffRange = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseSSSkyVisibilityFalloffRangeKey, DefaultGraphicsPPIndirectDiffuseSSSkyVisibilityFalloffRange);
		m_parameters.skyVisibilitySliceCount = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPIndirectDiffuseSSSkyVisibilitySliceCountKey, DefaultGraphicsPPIndirectDiffuseSSSkyVisibilitySliceCount, MinGraphicsPPIndirectDiffuseSSSkyVisibilitySliceCount, MaxGraphicsPPIndirectDiffuseSSSkyVisibilitySliceCount);
		m_parameters.skyVisibilityStepCount = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPIndirectDiffuseSSSkyVisibilityStepCountKey, DefaultGraphicsPPIndirectDiffuseSSSkyVisibilityStepCount, MinGraphicsPPIndirectDiffuseSSSkyVisibilityStepCount, MaxGraphicsPPIndirectDiffuseSSSkyVisibilityStepCount);
		m_parameters.depthSigma = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseDepthSigmaKey, DefaultGraphicsPPIndirectDiffuseDepthSigma);
		m_parameters.normalSigma = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseNormalSigmaKey, DefaultGraphicsPPIndirectDiffuseNormalSigma);
		m_parameters.luminanceSigma = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseDenoiserLuminanceSigmaKey, DefaultGraphicsPPIndirectDiffuseDenoiserLuminanceSigma);
		m_parameters.atrousIterations = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPIndirectDiffuseDenoiserIterationsKey, DefaultGraphicsPPIndirectDiffuseDenoiserIterations, MinGraphicsPPIndirectDiffuseDenoiserIterations, MaxGraphicsPPIndirectDiffuseDenoiserIterations);
		m_parameters.temporalAlpha = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseTemporalAlphaKey, DefaultGraphicsPPIndirectDiffuseTemporalAlpha);
		m_parameters.temporalDepthTolerance = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseTemporalDepthToleranceKey, DefaultGraphicsPPIndirectDiffuseTemporalDepthTolerance);
		m_parameters.temporalNormalThreshold = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseTemporalNormalThresholdKey, DefaultGraphicsPPIndirectDiffuseTemporalNormalThreshold);
		m_parameters.temporalVarianceGamma = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseTemporalVarianceGammaKey, DefaultGraphicsPPIndirectDiffuseTemporalVarianceGamma);
		m_parameters.denoiserMaxAccumulation = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPIndirectDiffuseDenoiserMaxAccumulationKey, DefaultGraphicsPPIndirectDiffuseDenoiserMaxAccumulation, MinGraphicsPPIndirectDiffuseDenoiserMaxAccumulation, MaxGraphicsPPIndirectDiffuseDenoiserMaxAccumulation);
		m_parameters.denoiserAntiLag = settings.getOrSetDefault< bool >(GraphicsPPIndirectDiffuseDenoiserAntiLagKey, DefaultGraphicsPPIndirectDiffuseDenoiserAntiLag);
		m_parameters.denoiserAntiLagFastFrames = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPIndirectDiffuseDenoiserAntiLagFastFramesKey, DefaultGraphicsPPIndirectDiffuseDenoiserAntiLagFastFrames, MinGraphicsPPIndirectDiffuseDenoiserAntiLagFastFrames, MaxGraphicsPPIndirectDiffuseDenoiserAntiLagFastFrames);
		m_parameters.denoiserAntiLagSigma = settings.getOrSetDefaultInRange< float >(GraphicsPPIndirectDiffuseDenoiserAntiLagSigmaKey, DefaultGraphicsPPIndirectDiffuseDenoiserAntiLagSigma, MinGraphicsPPIndirectDiffuseDenoiserAntiLagSigma, MaxGraphicsPPIndirectDiffuseDenoiserAntiLagSigma);
		m_parameters.denoiserAntiLagTemporalSigma = settings.getOrSetDefaultInRange< float >(GraphicsPPIndirectDiffuseDenoiserAntiLagTemporalSigmaKey, DefaultGraphicsPPIndirectDiffuseDenoiserAntiLagTemporalSigma, MinGraphicsPPIndirectDiffuseDenoiserAntiLagTemporalSigma, MaxGraphicsPPIndirectDiffuseDenoiserAntiLagTemporalSigma);
		m_parameters.denoiserAntiLagResetRatio = settings.getOrSetDefaultInRange< float >(GraphicsPPIndirectDiffuseDenoiserAntiLagResetRatioKey, DefaultGraphicsPPIndirectDiffuseDenoiserAntiLagResetRatio, MinGraphicsPPIndirectDiffuseDenoiserAntiLagResetRatio, MaxGraphicsPPIndirectDiffuseDenoiserAntiLagResetRatio);
		m_parameters.denoiserDebugView = settings.getOrSetDefault< uint32_t >(GraphicsPPIndirectDiffuseDenoiserDebugViewKey, DefaultGraphicsPPIndirectDiffuseDenoiserDebugView);
		m_parameters.denoiserAccumulationCounter = settings.getOrSetDefault< bool >(GraphicsPPIndirectDiffuseDenoiserAccumulationCounterKey, DefaultGraphicsPPIndirectDiffuseDenoiserAccumulationCounter);
		m_parameters.temporalEnabled = settings.getOrSetDefault< bool >(GraphicsPPIndirectDiffuseTemporalEnabledKey, DefaultGraphicsPPIndirectDiffuseTemporalEnabled);
		m_parameters.temporalNeighborhoodClamp = settings.getOrSetDefault< bool >(GraphicsPPIndirectDiffuseTemporalNeighborhoodClampKey, DefaultGraphicsPPIndirectDiffuseTemporalNeighborhoodClamp);
		m_parameters.temporalAnimatedNoise = settings.getOrSetDefault< bool >(GraphicsPPIndirectDiffuseTemporalAnimatedNoiseKey, DefaultGraphicsPPIndirectDiffuseTemporalAnimatedNoise);

		const auto halfW = GBufferTexelGLSL::reducedSize(width, Reduction);
		const auto halfH = GBufferTexelGLSL::reducedSize(height, Reduction);

		/* Trace target (half-res, RGBA16F: indirect radiance RGB). */
		if ( !m_traceTarget.create(renderer, halfW, halfH, VK_FORMAT_R16G16B16A16_SFLOAT, "SSGI_Trace") )
		{
			TraceError{ClassId} << "Failed to create SSGI trace target !";

			return false;
		}

		/* ---- The sky-visibility half of the estimator ----
		 * It needs the bindless table (the baked irradiance cubemap lives in a reserved slot of it).
		 * ⚠️ Missing table = NO sky term, but the effect is still created: the bounce half is the
		 * screen-space lane's fallback and must keep running. The consequence of the flag is the
		 * OWNERSHIP — with no sky term this effect does not claim the indirect diffuse, so the
		 * scene keeps the raster's own diffuse IBL leg and the frame still has a sky. */
		auto bindlessLayout = renderer.bindlessTextureManager().descriptorSetLayout();

		if ( m_parameters.skyVisibilityEnabled && bindlessLayout == nullptr )
		{
			TraceWarning{ClassId} << "The bindless texture table is not available: the screen-space lane runs WITHOUT its sky term, the raster keeps the unoccluded diffuse IBL leg !";
		}

		m_skyVisibilityActive = m_parameters.skyVisibilityEnabled && bindlessLayout != nullptr;

		if ( m_skyVisibilityActive && !m_horizonTarget.create(renderer, halfW, halfH, VK_FORMAT_R16G16B16A16_SFLOAT, "SSGI_SkyVisibility") )
		{
			TraceError{ClassId} << "Failed to create the SSGI sky-visibility target !";

			return false;
		}

		/* The 16-bit copy of the depth (full resolution). */
		if ( !m_compactDepthTarget.create(renderer, width, height, CompactDepthFormat, "SSGI_CompactDepth") )
		{
			TraceError{ClassId} << "Failed to create the SSGI compact depth target !";

			return false;
		}

		/* The denoiser component (temporal resolve + moments + à-trous + histories) —
		 * SSGI's FIRST temporal accumulation. */
		m_denoiser.setTemporalEnabled(m_parameters.temporalEnabled);
		m_denoiser.setParameters(GIDenoiser::Parameters{
			.depthSigma = m_parameters.depthSigma,
			.normalSigma = m_parameters.normalSigma,
			.luminanceSigma = m_parameters.luminanceSigma,
			.atrousIterations = m_parameters.atrousIterations,
			.temporalAlpha = m_parameters.temporalAlpha,
			.temporalDepthTolerance = m_parameters.temporalDepthTolerance,
			.temporalNormalThreshold = m_parameters.temporalNormalThreshold,
			.temporalVarianceGamma = m_parameters.temporalVarianceGamma,
			.maxAccumulation = m_parameters.denoiserMaxAccumulation,
			.antiLagFastFrames = m_parameters.denoiserAntiLagFastFrames,
			.antiLagSigmaScale = m_parameters.denoiserAntiLagSigma,
			.antiLagTemporalSigmaScale = m_parameters.denoiserAntiLagTemporalSigma,
			.antiLagResetRatio = m_parameters.denoiserAntiLagResetRatio,
			.temporalNeighborhoodClamp = m_parameters.temporalNeighborhoodClamp,
			.temporalAnimatedNoise = m_parameters.temporalAnimatedNoise,
			.accumulationCounter = m_parameters.denoiserAccumulationCounter,
			.antiLag = m_parameters.denoiserAntiLag
		});

		if ( !m_denoiser.create(halfW, halfH) )
		{
			TraceError{ClassId} << "Failed to create the SSGI denoiser component !";

			return false;
		}

		/* ---- Descriptor set layouts (shared) ---- */
		/* The trace reads depth + normals + scene colour + material properties + the samples' depth, plus the sky visibility when
		 * it has one, then the view reconstruction. */
		auto traceInputLayout = this->getInputLayout(m_skyVisibilityActive ? TraceSkyViewBinding : TraceViewBinding, 1);

		if ( traceInputLayout == nullptr )
		{
			return false;
		}

		/* ---- Pipeline layouts ---- */
		auto & layoutManager = renderer.layoutManager();

		{
			StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
			sets.emplace_back(traceInputLayout);

			/* Set 1 = the bindless table, where recordFullscreenPass() binds it. */
			if ( m_skyVisibilityActive )
			{
				sets.emplace_back(bindlessLayout);
			}

			m_traceLayout = layoutManager.getPipelineLayout(sets, {VkPushConstantRange{
				.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
				.offset = 0,
				.size = sizeof(TracePushConstants)
			}});
		}

		if ( m_traceLayout == nullptr )
		{
			return false;
		}

		if ( m_skyVisibilityActive )
		{
			auto horizonInputLayout = this->getInputLayout(HorizonViewBinding, 1);

			if ( horizonInputLayout == nullptr )
			{
				return false;
			}

			StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
			sets.emplace_back(horizonInputLayout);

			m_horizonLayout = layoutManager.getPipelineLayout(sets, {VkPushConstantRange{
				.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
				.offset = 0,
				.size = sizeof(HorizonPushConstants)
			}});

			if ( m_horizonLayout == nullptr )
			{
				return false;
			}

			m_horizonPerFrame = this->createPerFrameDescriptorSets(horizonInputLayout, ClassId, "SkyVisibility_DescSet");

			if ( m_horizonPerFrame.empty() )
			{
				return false;
			}
		}

		/* ---- Compile shaders ---- */
		const auto vertexModule = this->getFullscreenVertexShader();

		if ( vertexModule == nullptr )
		{
			TraceError{ClassId} << "Failed to compile the SSGI vertex shader !";

			return false;
		}

		if ( !this->createCompactDepthPass(vertexModule) )
		{
			return false;
		}

		/* ---- Create pipelines: the variants of each pass (see Variant) ---- */
		for ( const auto variant : {Variant::Matrix, Variant::Sparse, Variant::SparseCompact} )
		{
			if ( !this->createPipelines(variant, vertexModule) )
			{
				return false;
			}
		}

		/* ---- Create descriptor sets ---- */

		/* Trace: reads depth + normals + scene color (all updated per-frame). */
		m_tracePerFrame = this->createPerFrameDescriptorSets(traceInputLayout, ClassId, "Trace_DescSet");

		if ( m_tracePerFrame.empty() )
		{
			return false;
		}

		/* Combine source default: the raw trace. recordOverlayPasses() retargets it to the
		 * denoiser output every frame when the temporal chain is active. */
		m_combineSource = &m_traceTarget;

		return true;
	}

	bool
	SSGI::createCompactDepthPass (const std::shared_ptr< ShaderModule > & vertexModule) noexcept
	{
		auto & renderer = this->renderer();

		const auto inputLayout = this->getInputLayout(1);

		if ( inputLayout == nullptr )
		{
			return false;
		}

		StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
		sets.emplace_back(inputLayout);

		m_compactDepthLayout = renderer.layoutManager().getPipelineLayout(sets, {});

		if ( m_compactDepthLayout == nullptr )
		{
			return false;
		}

		const auto fragmentModule = renderer.shaderManager().getShaderModuleFromSourceCode(renderer.device(), "SSGI_CompactDepth_FS", ShaderType::FragmentShader, std::string{"#version 450\n"} + EMEN_VIEW_DEPTH_GLSL + CompactDepthGLSL::ConstantsGLSL + CompactDepthGLSL::EncodeGLSL + SSGICompactDepthFragmentShader);

		if ( fragmentModule == nullptr )
		{
			TraceError{ClassId} << "Failed to compile the SSGI compact depth shader !";

			return false;
		}

		m_compactDepthPipeline = this->createFullscreenPipeline(ClassId, "SSGI_CompactDepth", vertexModule, fragmentModule, m_compactDepthLayout, m_compactDepthTarget);

		if ( m_compactDepthPipeline == nullptr )
		{
			return false;
		}

		m_compactDepthPerFrame = this->createPerFrameDescriptorSets(inputLayout, ClassId, "CompactDepth_DescSet");

		return !m_compactDepthPerFrame.empty();
	}

	bool
	SSGI::createPipelines (Variant variant, const std::shared_ptr< ShaderModule > & vertexModule) noexcept
	{
		auto & shaderManager = this->renderer().shaderManager();
		const auto & device = this->renderer().device();

		const auto form = variant == Variant::Matrix ? ViewReconstructionGLSL::ProjectionForm::Matrix : ViewReconstructionGLSL::ProjectionForm::Sparse;
		const auto samples = CompactDepthGLSL::sourceGLSL(variant == Variant::SparseCompact ? CompactDepthGLSL::SampleForm::Compact : CompactDepthGLSL::SampleForm::Raw);
		constexpr std::array< const char *, VariantCount > Suffixes{"_Matrix", "_Sparse", "_SparseCompact"};
		const auto index = static_cast< std::ptrdiff_t >(variant);
		const std::string suffix{*std::next(Suffixes.cbegin(), index)};

		/* ⚠️ The sky is decided HERE, once: its block declares a sampler the no-sky pipeline
		 * layout does not carry, and a `#extension` cannot live inside an `#ifdef` block. */
		const std::string traceSource =
			std::string{m_skyVisibilityActive ? "#version 450\n#define EMEN_SSGI_SKY_VISIBILITY 1\n#extension GL_EXT_nonuniform_qualifier : require\n" : "#version 450\n"} +
			samples +
			SSGITraceFragmentShaderBody +
			GBufferTexelGLSL::sourceGLSL(Reduction) +
			ViewReconstructionGLSL::sourceGLSL(0, m_skyVisibilityActive ? TraceSkyViewBinding : TraceViewBinding, form) +
			SSGITraceFragmentShaderMain;

		const auto traceFragment = shaderManager.getShaderModuleFromSourceCode(device, (m_skyVisibilityActive ? "SSGI_TraceSky_FS" : "SSGI_Trace_FS") + suffix, ShaderType::FragmentShader, traceSource);

		if ( traceFragment == nullptr )
		{
			TraceError{ClassId} << "Failed to compile the SSGI trace shader (" << suffix << ") !";

			return false;
		}

		auto & tracePipeline = *std::next(m_tracePipelines.begin(), index);
		tracePipeline = this->createFullscreenPipeline(ClassId, "SSGI_Trace" + suffix, vertexModule, traceFragment, m_traceLayout, m_traceTarget);

		if ( tracePipeline == nullptr )
		{
			return false;
		}

		if ( !m_skyVisibilityActive )
		{
			return true;
		}

		const auto horizonFragment = shaderManager.getShaderModuleFromSourceCode(device, "SSGI_SkyVisibility_FS" + suffix, ShaderType::FragmentShader, std::string{"#version 450\n"} + samples + SSGIHorizonFragmentShader + GBufferTexelGLSL::sourceGLSL(Reduction) + ViewReconstructionGLSL::sourceGLSL(0, HorizonViewBinding, form) + SSGIHorizonFragmentBody);

		if ( horizonFragment == nullptr )
		{
			TraceError{ClassId} << "Failed to compile the SSGI sky-visibility shader (" << suffix << ") !";

			return false;
		}

		auto & horizonPipeline = *std::next(m_horizonPipelines.begin(), index);
		horizonPipeline = this->createFullscreenPipeline(ClassId, "SSGI_SkyVisibility" + suffix, vertexModule, horizonFragment, m_horizonLayout, m_horizonTarget);

		return horizonPipeline != nullptr;
	}

	void
	SSGI::destroy () noexcept
	{
		m_combineSource = nullptr;

		/* ⚠️ Cleared BEFORE anything is released: it is what providesIndirectDiffuse() answers, and
		 * a destroyed effect still claiming the indirect diffuse would leave the scene with its
		 * raster IBL leg off and nothing to composite the sky. */
		m_skyVisibilityActive = false;

		m_compactDepthPerFrame.clear();
		m_horizonPerFrame.clear();
		m_tracePerFrame.clear();

		m_compactDepthPipeline.reset();
		m_compactDepthLayout.reset();

		for ( auto & pipeline : m_horizonPipelines )
		{
			pipeline.reset();
		}

		m_horizonLayout.reset();

		for ( auto & pipeline : m_tracePipelines )
		{
			pipeline.reset();
		}

		m_traceLayout.reset();

		m_denoiser.destroy();

		m_compactDepthTarget.destroy();
		m_horizonTarget.destroy();
		m_traceTarget.destroy();
	}

	SSGI::Variant
	SSGI::recordCompactDepth (const CommandBuffer & commandBuffer, const FrameContext & context) const noexcept
	{
		if ( !context.viewProjectionSparse )
		{
			return Variant::Matrix;
		}

		/* The projection's element (column 2, row 3): clip w = -z in perspective, a constant (0 here) in orthographic, where the
		 * code would be coarse near the camera (CompactDepthGLSL). */
		constexpr size_t ClipWFromViewZ{11};

		if ( context.depth == nullptr || context.depth->sampler() == nullptr || context.frameView->projectionMatrix()[ClipWFromViewZ] == 0.0F )
		{
			return Variant::Sparse;
		}

		const auto & descriptorSet = *m_compactDepthPerFrame[this->renderer().currentFrameIndex()];

		if ( !descriptorSet.writeCombinedImageSampler(0, *context.depth) )
		{
			return Variant::Sparse;
		}

		IndirectPostProcessEffect::recordFullscreenPass(commandBuffer, m_compactDepthTarget, *m_compactDepthPipeline, *m_compactDepthLayout, descriptorSet, nullptr, 0);

		return Variant::SparseCompact;
	}

	void
	SSGI::writeSampleDepth (const DescriptorSet & descriptorSet, uint32_t bindingIndex, const TextureInterface & depth, Variant variant) const noexcept
	{
		if ( variant != Variant::SparseCompact )
		{
			static_cast< void >(descriptorSet.writeCombinedImageSampler(bindingIndex, depth));

			return;
		}

		/* ⚠️ The depth's own NEAREST sampler: the one of a render target is linear, and an integer texture cannot be filtered. */
		static_cast< void >(descriptorSet.writeCombinedImageSampler(bindingIndex, *m_compactDepthTarget.imageView(), *depth.sampler(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
	}

	void
	SSGI::recordOverlayPasses (const CommandBuffer & commandBuffer, const TextureInterface & inputColor, const FrameContext & context) noexcept
	{
		const auto * inputDepth = context.depth;
		const auto * inputNormals = context.normals;

		/* The view reconstruction is made with the chain (PostProcessor::configure() fails without it). */
		if ( context.view == nullptr )
		{
			return;
		}

		const auto frameIndex = this->renderer().currentFrameIndex();
		/* ---- Pass 0: the 16-bit copy of the depth, when the view allows it: it names the variant of the two passes. ---- */
		const auto variant = this->recordCompactDepth(commandBuffer, context);
		const auto variantIndex = static_cast< std::ptrdiff_t >(variant);

		/* Update depth + normals + scene color descriptors for this frame's trace pass. */
		if ( inputDepth != nullptr )
		{
			static_cast< void >(m_tracePerFrame[frameIndex]->writeCombinedImageSampler(0, *inputDepth));
			this->writeSampleDepth(*m_tracePerFrame[frameIndex], TraceSampleDepthBinding, *inputDepth, variant);
		}

		if ( inputNormals != nullptr )
		{
			static_cast< void >(m_tracePerFrame[frameIndex]->writeCombinedImageSampler(1, *inputNormals));
		}

		static_cast< void >(m_tracePerFrame[frameIndex]->writeCombinedImageSampler(2, inputColor));

		if ( context.materialProperties != nullptr )
		{
			static_cast< void >(m_tracePerFrame[frameIndex]->writeCombinedImageSampler(TraceMaterialPropertiesBinding, *context.materialProperties));
		}

		static_cast< void >(m_tracePerFrame[frameIndex]->writeUniformBufferObject(m_skyVisibilityActive ? TraceSkyViewBinding : TraceViewBinding, *context.view));

		if ( m_skyVisibilityActive )
		{
			static_cast< void >(m_tracePerFrame[frameIndex]->writeCombinedImageSampler(TraceSkyVisibilityBinding, m_horizonTarget));
			static_cast< void >(m_horizonPerFrame[frameIndex]->writeUniformBufferObject(HorizonViewBinding, *context.view));

			if ( inputDepth != nullptr )
			{
				static_cast< void >(m_horizonPerFrame[frameIndex]->writeCombinedImageSampler(0, *inputDepth));
				this->writeSampleDepth(*m_horizonPerFrame[frameIndex], HorizonSampleDepthBinding, *inputDepth, variant);
			}

			if ( inputNormals != nullptr )
			{
				static_cast< void >(m_horizonPerFrame[frameIndex]->writeCombinedImageSampler(1, *inputNormals));
			}
		}

		/* ---- Frame UBO of the denoiser (matrices + temporal parameters; SSGI has no feedback
		 * loop, and its sky term is composed in the trace itself — the trace scalars travel
		 * through its own push constants, only the noise index below is shared). ---- */
		const bool animated = m_denoiser.temporalActive() && m_parameters.temporalAnimatedNoise;
		const auto noiseFrameIndex = static_cast< float >(m_denoiser.noiseFrameIndex());

		/* The pre-exposure rescales the denoiser's history (D5); SSGI's trace reads the pre-exposed scene colour. */
		static_cast< void >(m_denoiser.updateFrameData(frameIndex, *context.frameView, GIDenoiser::FrameInputs{.preExposure = context.preExposure}));

		/* ---- Pass 1: sky visibility (GTAO horizon search) ----
		 * FIRST: the trace reads its result. */
		if ( m_skyVisibilityActive )
		{
			/* The frame's view: the SAME view matrix that produced the depth buffer. */
			const auto & viewMat = context.frameView->viewMatrix();
			const auto invView = viewMat.inverse();

			const HorizonPushConstants pc{
				.invViewCol0 = {invView[0], invView[1], invView[2], m_parameters.skyVisibilityRadius},
				.invViewCol1 = {invView[4], invView[5], invView[6], m_parameters.skyVisibilityFalloffRange},
				.invViewCol2 = {invView[8], invView[9], invView[10], animated ? noiseFrameIndex : -1.0F},
				.sliceCount = m_parameters.skyVisibilitySliceCount,
				.stepCount = m_parameters.skyVisibilityStepCount
			};

			IndirectPostProcessEffect::recordFullscreenPass(
				commandBuffer,
				m_horizonTarget,
				**std::next(m_horizonPipelines.cbegin(), variantIndex),
				*m_horizonLayout,
				*m_horizonPerFrame[frameIndex],
				&pc,
				sizeof(HorizonPushConstants)
			);
		}

		/* ---- Pass 2: Screen-Space GI Trace ---- */
		{
			const TracePushConstants pc{
				.texelSizeX = 1.0F / static_cast< float >(m_traceTarget.width()),
				.texelSizeY = 1.0F / static_cast< float >(m_traceTarget.height()),
				.maxDistance = m_parameters.maxDistance,
				.thickness = m_parameters.thickness,
				.sampleCount = detailCount({.setting = m_parameters.sampleCount, .leastShare = 0.5F}, context.frameView->perceptualQualityFactor()),
				.stepCount = detailCount({.setting = m_parameters.stepCount, .leastShare = 0.5F}, context.frameView->perceptualQualityFactor()),
				.noiseFrameIndex = animated ? noiseFrameIndex : -1.0F,
				/* PRE-EXPOSURE (step 6, D8): the sky term × E_pre, like the scene-colour samples it is summed with. */
				.skyLuminance = m_skyVisibilityActive ? context.skyLuminance * context.preExposure : 0.0F,
				.iblSlotBase = BindlessTextureManager::iblSlotBase(frameIndex)
			};

			IndirectPostProcessEffect::recordFullscreenPass(
				commandBuffer,
				m_traceTarget,
				**std::next(m_tracePipelines.cbegin(), variantIndex),
				*m_traceLayout,
				*m_tracePerFrame[frameIndex],
				&pc,
				sizeof(TracePushConstants),
				m_skyVisibilityActive ? this->renderer().bindlessTextureManager().descriptorSet() : nullptr
			);
		}

		/* ---- Denoise chain (SVGF order): temporal resolve on the RAW trace + moments
		 * accumulation + normal history, then the variance-guided à-trous iterations. */
		m_combineSource = m_denoiser.recordResolve(commandBuffer, m_traceTarget, context);
	}

	bool
	SSGI::providesIndirectDiffuse () const noexcept
	{
		/* ⚠️ The SAME gate the sky term actually runs on — see the header. An effect claiming the
		 * indirect diffuse composites the sky ITSELF, with the visibility it measures, and the
		 * scene switches its raster leg off: claiming it without a sky term would leave the frame
		 * with no sky at all (the failure RTGI's own gate exists to prevent). */
		return m_skyVisibilityActive && this->isCreated();
	}

	IndirectPostProcessEffect::CombineContribution
	SSGI::combineContribution (const FrameContext & /*context*/) const noexcept
	{
		/* Denoiser debug views (diagnostic): draw the denoiser internals INSTEAD of the GI
		 * contribution. */
		if ( m_parameters.denoiserDebugView != 0U && m_denoiser.temporalActive() )
		{
			return m_denoiser.debugCombineContribution("ssgi", m_parameters.denoiserDebugView);
		}

		CombineContribution contribution;
		contribution.prefix = "ssgi";
		contribution.samplers.emplace_back(CombineSamplerInput{.nameSuffix = "Tex", .texture = m_combineSource});
		contribution.needsMaterialProperties = true;
		contribution.needsAlbedo = true;
		contribution.appliesToSurface = true;
		contribution.dynamics.emplace_back(Base::Math::Vector< 4, float >{m_parameters.intensity, 0.0F, 0.0F, 0.0F});

		/* Same math as the retired SSGI_Apply_FS pass: emissive surfaces reject GI
		 * (they emit their own light), the indirect diffuse is modulated by the
		 * receiver's DIFFUSE albedo = albedo G-buffer `rgb * a` (base colour times the
		 * diffuse weight (1 - metalness)(1 - transmission) — the base colour alone would
		 * light a metal, which has no diffuse lobe; without any albedo a coloured surface
		 * lit only by indirect light shows the raw incoming grey light), then the user
		 * intensity scales the additive blend.
		 * ⚠️ Since Sep 2026 the trace also carries the SKY irradiance (sky-visibility pass), and
		 * that is deliberate: the raster leg this effect takes over multiplied the very same
		 * cubemap by the very same base colour, so the demodulated convention holds for both
		 * halves of the estimator and the albedo is applied exactly ONCE, here. */
		contribution.code =
			"\tvec3 ssgiGI = texture(ssgiTex, vUV).rgb;\n"
			"\tvec4 ssgiMp = texture(emMaterialProps, vUV);\n"
			"\tfloat ssgiEmissive = float(uint(ssgiMp.b * 255.0) & 0xFu) / 15.0;\n"
			"\tssgiGI *= (1.0 - ssgiEmissive);\n"
			"\tvec4 ssgiAlbedo = texture(emAlbedo, vUV);\n"
			"\tssgiGI *= ssgiAlbedo.rgb * ssgiAlbedo.a;\n"
			"\tem_Color.rgb += ssgiGI * emDyn.ssgiDynamics0.x;\n";

		return contribution;
	}
}
