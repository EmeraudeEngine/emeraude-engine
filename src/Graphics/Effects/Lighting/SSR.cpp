/*
 * src/Graphics/Effects/Lighting/SSR.cpp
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

#include "SSR.hpp"

/* STL inclusions. */
#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>
#include <string>
#include <utility>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/Effects/Shared/EnvironmentBRDFGLSL.hpp"
#include "Graphics/Effects/Shared/ReflectedMediaGLSL.hpp"
#include "Graphics/Effects/Shared/ViewDepthGLSL.hpp"
#include "Graphics/Effects/Shared/ViewReconstructionGLSL.hpp"
#include "Graphics/FrameView.hpp"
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
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/DescriptorPool.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/ImageView.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/PipelineLayout.hpp"
#include "Vulkan/Sampler.hpp"
#include "Vulkan/ShaderModule.hpp"
#include "Vulkan/Sync/ImageMemoryBarrier.hpp"
#include "Vulkan/TextureInterface.hpp"

namespace
{
	using namespace EmEn;

	/** @brief The view reconstruction's bindings: after the trace's two samplers, after the resolve's six. */
	constexpr uint32_t TraceViewBinding{2};
	constexpr uint32_t ResolveViewBinding{6};

	/** @brief The two samplers of the smoke (withoutSmokeGLSL()): after the resolve's view, after the copy's destination. */
	constexpr uint32_t ResolveSmokeBinding{7};
	constexpr uint32_t ColorCopySmokeBinding{2};
	/** @brief The length the trace gives to a ray which met nothing, in metres: the target holds 16-bit floats. Its shader has the same. */
	constexpr float SSRFarDistance{65000.0F};

	/* The levels of the Hi-Z pyramid: its coarsest cell is 64 texels wide. Its size is rounded UP to a whole number of these cells
	 * (hiZExtent()), so that every mip is the exact half of the one before: rounded down (45 rows, then 22), the edge of the screen belongs
	 * to no texel, a ray reads out of the image there, and a depth of 0 is "nothing drawn". Unreal Engine rounds its own to a power of two. */
	constexpr uint32_t HiZLevelCount{7U};

	[[nodiscard]]
	constexpr
	uint32_t
	hiZExtent (uint32_t traceExtent) noexcept
	{
		constexpr uint32_t CoarsestCell{1U << (HiZLevelCount - 1U)};

		return (traceExtent + CoarsestCell - 1U) / CoarsestCell * CoarsestCell;
	}

	static_assert(hiZExtent(360U) == 384U && hiZExtent(640U) == 640U && hiZExtent(1U) == 64U);

	/* Hi-Z pyramid: mip 0 = scene depth copy. */
	constexpr auto SSRHiZCopyComputeShader = R"GLSL(
#version 450
)GLSL" EMEN_VIEW_DEPTH_GLSL R"GLSL(
layout(local_size_x = 8, local_size_y = 8) in;

layout(set = 0, binding = 0) uniform sampler2D srcDepth;
layout(set = 0, binding = 1, r32f) uniform writeonly image2D dstMip;

layout(push_constant) uniform PushConstants
{
	int destWidth;
	int destHeight;
	int sourceMaxX;
	int sourceMaxY;
};

void main()
{
	ivec2 p = ivec2(gl_GlobalInvocationID.xy);

	/* The image is a little larger than the screen (hiZExtent()): nothing is drawn there. */
	if (p.x >= destWidth || p.y >= destHeight)
	{
		imageStore(dstMip, p, vec4(EmFarPlaneDepth));
		return;
	}

	/* ⚠️ The destination is NOT necessarily the source resolution: with pixel doubling the trace
	 * target is half-res while the scene depth is full-res. Fetching `p` directly copied the
	 * source's top-left CORNER 1:1 into the whole pyramid — `sourceMaxX/Y` only ever clamped, they
	 * never scaled. Measured on a RenderDoc capture: mip 0 held the top-left quarter of the scene
	 * magnified 2x (88% of its texels at the far plane), so the march compared its rays against
	 * depths belonging to entirely different pixels and kept hits on barely 3% of the screen.
	 * The colour pyramid below always did this correctly; mip 0 of the Hi-Z never did.
	 *
	 * The reduction keeps the NEAREST, and mip 0 is no exception: averaging depths would invent a surface
	 * halfway between two of them and break the pyramid's conservative property. */
	ivec2 sMax = ivec2(sourceMaxX, sourceMaxY);
	ivec2 srcSize = sMax + ivec2(1);
	ivec2 destSize = ivec2(destWidth, destHeight);

	ivec2 base = (p * srcSize) / destSize;
	ivec2 last = min(((p + ivec2(1)) * srcSize) / destSize - ivec2(1), sMax);
	last = clamp(last, base, base + ivec2(3));   /* 1:1 and 2:1 in practice; bounded regardless. */

	float nearest = EmFarPlaneDepth;

	for ( int y = base.y; y <= last.y; ++y )
	{
		for ( int x = base.x; x <= last.x; ++x )
		{
			nearest = emNearestDepth(nearest, texelFetch(srcDepth, ivec2(x, y), 0).r);
		}
	}

	imageStore(dstMip, p, vec4(nearest));
}
)GLSL";

	/* Hi-Z pyramid: mip N = the NEAREST of the 2x2 of mip N-1. It keeps the pyramid CONSERVATIVE:
	 * a coarse cell can never report farther than its nearest content, so the hierarchical
	 * traversal never tunnels through geometry (Uludag, GPU Pro 5). */
	constexpr auto SSRHiZReduceComputeShader = R"GLSL(
#version 450
)GLSL" EMEN_VIEW_DEPTH_GLSL R"GLSL(
layout(local_size_x = 8, local_size_y = 8) in;

layout(set = 0, binding = 0) uniform sampler2D srcMip;
layout(set = 0, binding = 1, r32f) uniform writeonly image2D dstMip;

layout(push_constant) uniform PushConstants
{
	int destWidth;
	int destHeight;
	int sourceMaxX;
	int sourceMaxY;
};

void main()
{
	ivec2 p = ivec2(gl_GlobalInvocationID.xy);

	if (p.x >= destWidth || p.y >= destHeight)
	{
		return;
	}

	ivec2 s = p * 2;
	ivec2 sMax = ivec2(sourceMaxX, sourceMaxY);

	float d0 = texelFetch(srcMip, min(s, sMax), 0).r;
	float d1 = texelFetch(srcMip, min(s + ivec2(1, 0), sMax), 0).r;
	float d2 = texelFetch(srcMip, min(s + ivec2(0, 1), sMax), 0).r;
	float d3 = texelFetch(srcMip, min(s + ivec2(1, 1), sMax), 0).r;

	imageStore(dstMip, p, vec4(emNearestDepth(emNearestDepth(d0, d1), emNearestDepth(d2, d3))));
}
)GLSL";

	/**
	 * @brief Returns `vec4 emWithoutSmoke (sampler2D picture, vec2 uv, uint smoke)`: the picture without the smoke of sprites, and the share of the
	 * surface behind which is seen through it. The colour is already weighted by that share: it is filtered and blended as it is.
	 * @note A smoke writes no depth. A reflected ray meets the wall BEHIND it, and the picture there shows the smoke: it was mirrored as a paint on that
	 * wall, cut where the rays stop meeting it. The picture is C = S + P (AirGridGLSL.hpp): without the light P of the sprites stays the wall S as the
	 * smoke lets it through, 1 - a. Where the frame does not keep P apart, a hit under a smoke is given up: ⚠️ by its share alone, a white smoke in full
	 * sun, hundreds of times brighter than a wall in the shade, would still be seen where it covers one hundredth.
	 * @param firstBinding The binding of the light of the sprites; the reactive mask (their coverage in its green) takes the next one.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string
	withoutSmokeGLSL (uint32_t firstBinding) noexcept
	{
		return
			"layout(set = 0, binding = " + std::to_string(firstBinding) + ") uniform sampler2D smokeLightTex;\n"
			"layout(set = 0, binding = " + std::to_string(firstBinding + 1U) + ") uniform sampler2D smokeCoverTex;\n"
			R"GLSL(
/* 'smoke': 0 = the frame has no mask, 1 = it tells what the sprites cover, 2 = it keeps their light apart too. */
vec4
emWithoutSmoke (sampler2D picture, vec2 uv, uint smoke)
{
	vec3 color = textureLod(picture, uv, 0.0).rgb;

	if ( smoke == 0u )
	{
		return vec4(color, 1.0);
	}

	float covered = textureLod(smokeCoverTex, uv, 0.0).g;

	if ( covered <= 0.0 )
	{
		return vec4(color, 1.0);
	}

	if ( smoke == 2u )
	{
		return vec4(max(color - textureLod(smokeLightTex, uv, 0.0).rgb, vec3(0.0)), 1.0 - covered);
	}

	/* Nothing is left of the hit from one fiftieth on. */
	float seen = max(1.0 - 50.0 * covered, 0.0);

	return vec4(color * seen, seen);
}
)GLSL";
	}

	/* Color pyramid mip 0: the input color without the smoke of the sprites, the same tent as the
	 * downsample below. The header, then withoutSmokeGLSL(), then the body. */
	constexpr auto SSRColorCopyComputeShader = R"GLSL(
#version 450

layout(local_size_x = 8, local_size_y = 8) in;

layout(set = 0, binding = 0) uniform sampler2D srcColor;
layout(set = 0, binding = 1, rgba16f) uniform writeonly image2D dstMip;

layout(push_constant) uniform PushConstants
{
	int destWidth;
	int destHeight;
	int sourceMaxX;
	int sourceMaxY;
	uint smoke;
};
)GLSL";

	constexpr auto SSRColorCopyComputeBody = R"GLSL(
void main()
{
	ivec2 p = ivec2(gl_GlobalInvocationID.xy);

	if (p.x >= destWidth || p.y >= destHeight)
	{
		return;
	}

	vec2 invSrc = 1.0 / vec2(float(sourceMaxX + 1), float(sourceMaxY + 1));
	/* Center of the destination texel's 2x2 source footprint. */
	vec2 uv = (vec2(p) * 2.0 + 1.0) * invSrc;

	imageStore(dstMip, p, 0.25 * (
		emWithoutSmoke(srcColor, uv + vec2(-0.5, -0.5) * invSrc, smoke) +
		emWithoutSmoke(srcColor, uv + vec2( 0.5, -0.5) * invSrc, smoke) +
		emWithoutSmoke(srcColor, uv + vec2(-0.5,  0.5) * invSrc, smoke) +
		emWithoutSmoke(srcColor, uv + vec2( 0.5,  0.5) * invSrc, smoke)));
}
)GLSL";

	/* Color pyramid downsample: 4 bilinear taps at the corners of the destination texel's
	 * source footprint — a 4x4 tent. Repeated across the chain it converges toward the
	 * gaussian pre-convolution the cone lookup interpolates (Uludag, GPU Pro 5). It builds every
	 * mip after the first one; the alpha is the share seen through a smoke, 1 without any. */
	constexpr auto SSRColorDownsampleComputeShader = R"GLSL(
#version 450

layout(local_size_x = 8, local_size_y = 8) in;

layout(set = 0, binding = 0) uniform sampler2D srcColor;
layout(set = 0, binding = 1, rgba16f) uniform writeonly image2D dstMip;

layout(push_constant) uniform PushConstants
{
	int destWidth;
	int destHeight;
	int sourceMaxX;
	int sourceMaxY;
};

void main()
{
	ivec2 p = ivec2(gl_GlobalInvocationID.xy);

	if (p.x >= destWidth || p.y >= destHeight)
	{
		return;
	}

	vec2 srcSize = vec2(float(sourceMaxX + 1), float(sourceMaxY + 1));
	vec2 invSrc = 1.0 / srcSize;
	/* Center of the destination texel's 2x2 source footprint. */
	vec2 uv = (vec2(p) * 2.0 + 1.0) * invSrc;

	imageStore(dstMip, p, 0.25 * (
		texture(srcColor, uv + vec2(-0.5, -0.5) * invSrc) +
		texture(srcColor, uv + vec2( 0.5, -0.5) * invSrc) +
		texture(srcColor, uv + vec2(-0.5,  0.5) * invSrc) +
		texture(srcColor, uv + vec2( 0.5,  0.5) * invSrc)));
}
)GLSL";

	constexpr auto SSRTraceFragmentShader = R"GLSL(
#version 450

/* Hi-Z screen-space ray tracing (Uludag, "Hi-Z Screen-Space Cone-Traced Reflections",
 * GPU Pro 5 — the UE-class traversal). The ray walks a NEAREST-depth pyramid: coarse mips are
 * skipped in exponential steps while the ray is in front of everything, refinement descends
 * only where a hit is possible, convergence lands at mip 0 with pixel precision. No linear
 * stride, no per-step thickness heuristic — the banding of the former linear march cannot
 * exist by construction. */
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outHit;

/* What a ray which met nothing writes for its length: SSRFarDistance, in the C++. */
const float FarDistance = 65000.0;

layout(set = 0, binding = 0) uniform sampler2D normalTex;
layout(set = 0, binding = 1) uniform sampler2D hiZTex;
)GLSL";

	/* The trace's body, after its header and the view reconstruction (binding 2). */
	constexpr auto SSRTraceFragmentBody = R"GLSL(
layout(push_constant) uniform PushConstants
{
	float traceWidth;
	float traceHeight;
	float maxDistance;
	float thickness;
	float fadeScreenEdge;
	uint maxSteps;
	uint hiZMaxLevel;
	uint padding;
};

/* The trace's "reconstruction space": view-space X and Y, and the distance along the view axis as a POSITIVE Z — through
 * the frame's projection and its inverse (ViewReconstructionGLSL), never a scalar linearisation: the chain's clip planes
 * were frozen at 0.1 / 1000, up to 2.1x off with a wide lens (2026-10-25). The depth of a view position depends on its
 * Z alone (perspective, jittered or not, and orthographic), so X = Y = 0 stand in. */
float linearizeDepth (float depth)
{
	return emViewDepth(vec2(0.5), depth);
}

/* Inverse of linearizeDepth: view-space Z (positive) to the [0,1] depth-buffer value. */
float delinearizeDepth (float viewZ)
{
	return emDepthFromView(vec3(0.0, 0.0, -viewZ));
}

/* Reconstruct the position from UV and depth. */
vec3 reconstructPosition (vec2 uv, float depth)
{
	vec3 viewPosition = emViewPosition(uv, depth);

	return vec3(viewPosition.xy, -viewPosition.z);
}

/* Project a position back to screen UV. */
vec2 projectToUV (vec3 viewPos)
{
	return emUVFromView(vec3(viewPos.xy, -viewPos.z));
}

/* Screen-edge fade: 0 at edges, 1 at center. */
float screenEdgeFade (vec2 uv)
{
	vec2 fade = smoothstep(vec2(0.0), vec2(fadeScreenEdge), uv)
			  * smoothstep(vec2(0.0), vec2(fadeScreenEdge), vec2(1.0) - uv);
	return fade.x * fade.y;
}

/* Interleaved gradient noise (Jimenez) — per-pixel ray start jitter. */
float interleavedGradientNoise (vec2 pixel)
{
	return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
}

void main()
{
	/* The screen in the pyramid, whose image is a little larger. */
	vec2 mip0Size = vec2(traceWidth, traceHeight);

	/* texelFetch (no bilinear filtering): depth/normals interpolated across geometric
	 * edges produce smeared silhouettes. Mip 0 of the pyramid IS the scene depth. */
	ivec2 centerCoord = ivec2(vUV * mip0Size);
	float centerDepth = texelFetch(hiZTex, centerCoord, 0).r;

	/* Skip far-plane fragments. */
	if (emNothingDrawn(centerDepth))
	{
		outHit = vec4(0.0);
		return;
	}

	vec3 viewPos = reconstructPosition(vUV, centerDepth);

	/* Read view-space normal and packed roughness+metalness from MRT.
	 * Alpha encoding: alpha = roughness + metalness * 2.0
	 * Decode: metalness = (alpha >= 2.0) ? 1.0 : 0.0; roughness = alpha - metalness * 2.0; */
	vec4 normalData = texelFetch(normalTex, ivec2(vUV * vec2(textureSize(normalTex, 0))), 0);
	vec3 rawN = normalData.rgb;
	float packedRM = normalData.a;
	float roughness = packedRM >= 2.0 ? packedRM - 2.0 : packedRM;

	if (dot(rawN, rawN) < 0.0001)
	{
		outHit = vec4(0.0);
		return;
	}

	/* Skip expensive traversal for very rough surfaces only: the cone-traced resolve
	 * turns mid-roughness hits into physically blurred reflections (they used to be
	 * faded out at 0.5 because the sharp fetch looked wrong on them). */
	if (roughness > 0.85)
	{
		outHit = vec4(0.0);
		return;
	}

	vec3 normal = normalize(vec3(rawN.x, rawN.y, -rawN.z));

	/* Compute reflection direction in reconstruction space. */
	vec3 viewDir = normalize(viewPos);
	vec3 reflDir = reflect(viewDir, normal);

	/* ---- Ray endpoints in Hi-Z space: xy in mip-0 TEXELS, z in [0,1] depth. A projective
	 * transform maps 3D lines to lines, so linear interpolation here is exact. ---- */

	/* A ray travelling BACK toward the eye is CLIPPED to the near plane, never rejected: its
	 * screen-space segment is perfectly marchable, and what used to fail was only the
	 * projection of an endpoint that had crossed BEHIND the eye. The former wholesale
	 * rejection ('reflDir.z < 0.0' -> return) discarded every reflection of the geometry
	 * BETWEEN the surface and the camera — on a mirror sphere that is the entire near floor,
	 * measured as a hard wall at hitUV.y = 0.578 with 67% of the hits piled against it while
	 * the lower 42% of the screen was never reached once.
	 * (McGuire & Mara, "Efficient GPU Screen-Space Ray Tracing", JCGT 3(4), 2014, § 3.)
	 * A surface sitting ON the near plane clips to a zero-length ray, which the degenerate
	 * screen-motion guard below rejects. */
	float rayLength = maxDistance;

	if (reflDir.z < 0.0)
	{
		/* The distance decreases along the ray: solve its near-plane crossing and stop just short. */
		rayLength = clamp((linearizeDepth(EmNearPlaneDepth) * 1.01 - viewPos.z) / reflDir.z, 0.0, rayLength);
	}

	vec3 viewEnd = viewPos + reflDir * rayLength;

	vec3 P0 = vec3(vUV * mip0Size, centerDepth);
	vec3 P1 = vec3(projectToUV(viewEnd) * mip0Size, delinearizeDepth(viewEnd.z));
	vec3 D = P1 - P0;
	bool goesAway = emIsNearer(P0.z, P1.z);

	/* Guard against degenerate screen motion. */
	vec2 absD = abs(D.xy);
	if (max(absD.x, absD.y) < 0.01)
	{
		outHit = vec4(0.0);
		return;
	}

	vec2 invD = vec2(
		abs(D.x) > 1e-6 ? 1.0 / D.x : 1e18,
		abs(D.y) > 1e-6 ? 1.0 / D.y : 1e18
	);
	/* Epsilon nudging the parametric point into the NEXT cell at a boundary crossing. */
	float tEpsilon = 0.05 / max(absD.x, absD.y);

	/* Start offset: 1-2 texels along the ray, jittered per pixel (interleaved gradient
	 * noise) — avoids self-intersection and breaks sub-pixel aliasing into fine noise
	 * the bilateral blur absorbs. */
	float t = (1.0 + interleavedGradientNoise(gl_FragCoord.xy)) / max(absD.x, absD.y);

	int level = 1;
	const int maxLevel = int(hiZMaxLevel);
	bool hit = false;
	vec3 P = P0 + D * t;

	for (uint i = 0u; i < maxSteps; ++i)
	{
		if (t > 1.0 || level < 0)
		{
			break;
		}

		P = P0 + D * t;

		if (P.x < 0.0 || P.y < 0.0 || P.x >= mip0Size.x || P.y >= mip0Size.y)
		{
			break;
		}

		float cell = float(1 << level);
		vec2 cellIdx = floor(P.xy / cell);
		float nearest = texelFetch(hiZTex, ivec2(cellIdx), level).r;

		/* Parametric exit of the current cell. */
		vec2 boundary = (cellIdx + step(vec2(0.0), D.xy)) * cell;
		vec2 tB2 = (boundary - P0.xy) * invD;
		float tBoundary = min(tB2.x, tB2.y) + tEpsilon;

		/* Parametric crossing of this cell's nearest-depth plane. 1e18 means "no crossing", and
		 * that is the CORRECT answer for a camera-ward ray (reachable since the ray is clipped
		 * instead of rejected): the distance DECREASES along such a ray, so
		 * one already in front of this cell's nearest surface can never meet it. The free-flight
		 * branch below is then right, not a missed refinement. */
		float tPlane = goesAway && abs(D.z) > 1e-12 ? (nearest - P0.z) / D.z : 1e18;

		if (emIsNearer(P.z, nearest) && tPlane >= tBoundary)
		{
			/* The whole span through this cell stays in FRONT of everything it contains:
			 * free flight — jump to the cell exit and coarsen. */
			t = tBoundary;
			level = min(level + 1, maxLevel);

			continue;
		}

		if (level > 0)
		{
			/* Potential intersection inside this cell: advance to the nearest-depth crossing
			 * (never past the cell exit) and REFINE. */
			if (emIsNearer(P.z, nearest))
			{
				t = clamp(tPlane, t, tBoundary - tEpsilon);
			}

			level--;

			continue;
		}

		/* Level 0: exact texel. Advance to the crossing and classify with the
		 * view-space thickness (the only heuristic left — it classifies BEHIND
		 * from IN CONTACT, it no longer drives the march). */
		if (emIsNearer(P.z, nearest))
		{
			t = clamp(tPlane, t, tBoundary - tEpsilon);
			P = P0 + D * t;
		}

		float rayLin = linearizeDepth(P.z);
		float sceneLin = linearizeDepth(nearest);
		float diff = rayLin - sceneLin;
		float adaptiveThickness = thickness * max(1.0, sceneLin * 0.05);

		if (diff >= -0.001 && diff <= adaptiveThickness)
		{
			hit = true;

			break;
		}

		/* Passed BEHIND thick geometry: step out of this texel and resume coarse. */
		t = tBoundary;
		level = 1;
	}

	/* Compute confidence from multiple fade factors. */
	float confidence = 0.0;
	float rayDist = 0.0;
	vec2 hitUV = vec2(0.0);

	if (hit)
	{
		hitUV = P.xy / mip0Size;

		vec3 viewHit = reconstructPosition(hitUV, P.z);
		rayDist = distance(viewHit, viewPos);

		/* Distance fade. */
		float distFade = 1.0 - clamp(rayDist / maxDistance, 0.0, 1.0);

		/* Screen edge fade. */
		float edgeFade = screenEdgeFade(hitUV);

		/* Facing fade: reflections nearly parallel to the view direction are weak. */
		float facingFade = 1.0 - pow(max(0.0, dot(viewDir, reflDir)), 5.0);

		/* Roughness fade: with the cone-traced resolve, mid-roughness reflections are
		 * BLURRED instead of suppressed — the fade only retires the truly diffuse tail
		 * where the specular lobe carries no readable image. */
		float roughnessFade = 1.0 - smoothstep(0.55, 0.85, roughness);

		confidence = distFade * edgeFade * facingFade * roughnessFade;
	}

	/* w = how far the ray goes before it meets a surface, for what burns along it (0 = nothing is reflected). A ray which found nothing on
	 * the screen may have met something out of it: nobody knows, and it goes on. */
	outHit = vec4(hitUV, confidence, hit ? max(rayDist, 1.0e-3) : FarDistance);
}
)GLSL";

	/* Resolve pass: reads the trace hit data and the scene color, and outputs the reflection in
	 * the SAME premultiplied contract as the RTR trace: (color · fresnelTint · confidence,
	 * confidence), where the confidence CARRIES the scalar Fresnel lobe weight. The blur then
	 * filters colors (not UV coordinates) and the combine's division by the filtered confidence
	 * renormalizes the color while the confidence itself is the mix weight.
	 * ⚠️ The Fresnel MUST be in the confidence, not only on the color. Until Sep 2026 the color
	 * carried `× hitFresnel` while the confidence did not, and the output was not premultiplied:
	 * the combine then removed `confidence · intensity · reflectivity` (≈ 43 % on a roughness-0.5
	 * dielectric floor) of the pixel's own shading and added only `F · intensity · reflectivity`
	 * (≈ 2 %) of reflection — every participating dielectric got DARKER under SSR (measured
	 * −16 % on the global-illumination floor) while RTR, whose confidence had the Fresnel all
	 * along, moved the same floor by +2 %.
	 * When the trace has no hit (confidence zero), falls back to the environment cubemap. */
	constexpr auto SSRResolveFragmentShader = R"GLSL(
#version 450
#extension GL_EXT_nonuniform_qualifier : require

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outResolve;

layout(set = 0, binding = 0) uniform sampler2D colorTex;
layout(set = 0, binding = 1) uniform sampler2D traceTex;
layout(set = 0, binding = 2) uniform sampler2D depthTex;
layout(set = 0, binding = 3) uniform sampler2D normalTex;
/* Pre-convolved color pyramid (half-res base): the cone lookup source. */
layout(set = 0, binding = 4) uniform sampler2D pyramidTex;
/* Scene albedo: the primary-surface Fresnel COLOR tints the resolved reflection.
 * ⚠️ Read .rgb only — the BASE colour; .a is the diffuse weight the GI combines apply. A diffuse
 * albedo in the rgb lanes would read 0 for every metal and kill its reflection. */
layout(set = 0, binding = 5) uniform sampler2D albedoTex;
)GLSL";

	/* The resolve's body, after its header and the view reconstruction (binding 6). */
	constexpr auto SSRResolveFragmentBody = R"GLSL(

/* Bindless textures (set 1): the reserved cube slot 2 holds the ACTIVE SCENE's
 * GGX-prefiltered environment, re-baked at every background switch (the old dedicated
 * envCubemap binding never had a caller — the fallback was a black cubemap forever). */
layout(set = 1, binding = 3) uniform samplerCube texturesCube[];

const uint PrefilteredCubemapSlot = 2u;
const float PrefilteredMaxLod = 5.0;

layout(push_constant) uniform PushConstants
{
	vec4 invViewCol0;
	vec4 invViewCol1;
	vec4 invViewCol2;
	float texelSizeX, texelSizeY;
	float envFallbackIntensity;
	float intensity;
	float pyramidLodOffset;
	float pyramidMaxLod;
	float skyLuminance;
	float debugNonFinite;
	/* The frame's IBL group in the bindless table (BindlessTextureManager::iblSlotBase()). */
	uint iblSlotBase;
	/* What the frame tells of the smoke of sprites (emWithoutSmoke()). */
	uint smoke;
};

)GLSL" EMEN_ENVIRONMENT_BRDF_GLSL R"GLSL(
void main()
{
	/* texelFetch, NOT texture(): RG carry hit COORDINATES, not a filterable quantity. Trace and
	 * resolve are both half-res today, so vUV lands exactly on a texel centre and bilinear
	 * happens to return that texel untouched — the two are bit-identical as long as that
	 * coupling holds. Move the resolve to full-res and bilinear would fabricate, at every
	 * hit/miss boundary, a UV halfway toward (0,0) carried by a non-zero confidence: the
	 * resolve would then sample the screen corner and believe it. */
	vec4 traceData = texelFetch(traceTex, ivec2(vUV * vec2(textureSize(traceTex, 0))), 0);
	float confidence = traceData.z;

	/* ---- The PRIMARY surface, shared by the hit and the environment-miss paths (the RTR
	 * contract, computed once before branching): view-space position and normal, the packed
	 * roughness / metalness, and the Fresnel split into a SCALAR lobe weight and a NORMALIZED
	 * tint. The weight goes into the confidence (it is what the combine mixes by), the tint
	 * rides on the color (the combine renormalizes the color by the filtered confidence, so a
	 * weight folded into the color alone would be cancelled — and a weight absent from the
	 * confidence lets the mix substitute far more of the pixel than the lobe reflects). ---- */
	float depth = texture(depthTex, vUV).r;

	if (emNothingDrawn(depth))
	{
		outResolve = vec4(0.0);
		return;
	}

	vec4 normalData = texture(normalTex, vUV);
	vec3 rawN = normalData.rgb;

	if (dot(rawN, rawN) < 0.001)
	{
		outResolve = vec4(0.0);
		return;
	}

	/* Alpha encoding: alpha = roughness + metalness * 2.0
	 * Decode: metalness = (alpha >= 2.0) ? 1.0 : 0.0; roughness = alpha - metalness * 2.0; */
	float packedRM = normalData.a;
	float originMetalness = packedRM >= 2.0 ? 1.0 : 0.0;
	float roughness = packedRM - originMetalness * 2.0;

	/* The trace retires the diffuse tail (early-out above 0.85, fade from 0.55) and folds that
	 * fade into its confidence. The environment fallback must obey the SAME fade: a surface the
	 * trace refused to reflect on must not reflect the cubemap instead. */
	float roughnessFade = 1.0 - smoothstep(0.55, 0.85, roughness);

	if (roughnessFade <= 0.0)
	{
		outResolve = vec4(0.0);
		return;
	}

	/* View-space position (standard: Z negative = into screen), through the frame's inverse projection, and the raw
	 * view-space normal. */
	vec3 viewPos = emViewPosition(vUV, depth);
	vec3 viewDir = normalize(viewPos);
	vec3 normal = normalize(rawN);
	float NdotV = max(dot(normal, -viewDir), 0.0);

	/* Primary-surface Fresnel (Schlick) as a COLOR, same model as RTR: a metal tints its
	 * reflection by its albedo (gold reflects gold), a dielectric reflects the physical 4 %
	 * head-on and more at grazing angles.
	 * ⚠️ .rgb of the albedo attachment is the BASE colour (its .a is the diffuse weight the GI
	 * combines apply): a diffuse albedo here reads 0 for every metal and kills its reflection. */
	vec3 albedo = texture(albedoTex, vUV).rgb;
	vec3 F0 = mix(vec3(0.04), albedo, originMetalness);
	/* ⚠️ ROUGHNESS-BOUNDED Fresnel (Lagarde, "Moving Frostbite to PBR", 2014 — the same form
	 * Filament and UE use for the environment term), NOT plain Schlick. Plain Schlick sends F to
	 * 1.0 at grazing incidence, which is right for a smooth flat surface and catastrophic for
	 * anything whose silhouette is everywhere: on Sponza's cypress the mask's EDGE texels carry an
	 * AUTHORED near-tangent normal — measured mean Z +0.272 against +0.676 on the needle body and
	 * +0.980 under the transparent texels, and a blend of those two cannot produce 0.272, so the
	 * rolled edge of the needle is encoded faithfully. NdotV therefore goes to 0 on every
	 * silhouette, F reached 1.0 there, and the composite replaced up to half of each edge pixel
	 * with the sky. (The two-sided flip `N = dot(N,V) < 0 ? -N : N` pushes the same way on a
	 * doubleSided card, but it is the authored normal that was measured.) Since a
	 * dielectric's F0 is a colourless 0.04, fresnelTint is WHITE — the reflection carried none of
	 * the leaf's green, and the canopy washed out to grey (foliage saturation 8.45 % against
	 * 52.88 % with the Reflections slot off, at a pinned exposure and the same frame).
	 * Bounding F90 by (1 - roughness) is what a rough surface physically does: it cannot form a
	 * sharp grazing mirror. Head-on behaviour is unchanged (F still starts at F0), so this does
	 * not touch a smooth metal's reflection.
	 * ⚠️ This applies to the ENVIRONMENT term only (NdotV). The direct-lighting Fresnel uses the
	 * half-vector dot(H,V) and must keep plain Schlick — bounding that one would break the
	 * specular highlight of every light in the scene. */
	vec3 fresnelColor = environmentBRDF(F0, clamp(roughness, 0.0, 1.0), NdotV);
	float fresnel = max(fresnelColor.r, max(fresnelColor.g, fresnelColor.b));
	vec3 fresnelTint = fresnelColor / max(fresnel, 0.001);

	if (confidence > 0.001)
	{
		/* Cone-traced glossy resolve (Uludag, GPU Pro 5 — the second half of the Hi-Z
		 * chapter): a rough surface reflects a CONE, not a line. Its footprint at the hit
		 * is the GGX lobe tangent (alpha = roughness²) times the marched screen distance;
		 * the pre-convolved pyramid is read at the matching LOD. Mirror-sharp rays
		 * (cone < 1 trace texel) keep the full-res color fetch — zero regression. */
		float coneTan = roughness * roughness;
		vec2 deltaTexels = (traceData.xy - vUV) / vec2(texelSizeX, texelSizeY);
		float coneWidthTexels = 2.0 * coneTan * length(deltaTexels);

		/* Without the smoke which stands before the hit: the colour weighted by the share of the surface seen
		 * through it, and that share. */
		vec4 reflColor;

		if (coneWidthTexels <= 1.0)
		{
			reflColor = emWithoutSmoke(colorTex, traceData.xy, smoke);
		}
		else
		{
			float pyramidLOD = clamp(log2(coneWidthTexels) + pyramidLodOffset, 0.0, pyramidMaxLod);
			vec4 sharpColor = emWithoutSmoke(colorTex, traceData.xy, smoke);
			vec4 coneColor = textureLod(pyramidTex, traceData.xy, max(pyramidLOD, 0.0));

			/* Fade in the pyramid over cone width 1..2 texels: hides the half-res step. */
			reflColor = mix(sharpColor, coneColor, clamp(coneWidthTexels - 1.0, 0.0, 1.0));
		}

		/* ⚠️ A NON-FINITE reflected colour is REJECTED, never blended. The scene colour is RGBA16F
		 * (maximum 65 504 nits): a mirror-polished metal under a 100 000 lx sun writes its specular
		 * peak as +Inf, and a ray landing on such a pixel brought Inf here, which the confidence
		 * multiply, the separable blur (radius 2 -> 5x5) and the TAA neighbourhood (-> 7x7) turned
		 * into a plain BLACK square on every glossy surface of the screen-space lane
		 * (owner-captured, light-and-shadow-debug mirror floor, 2026-09-13). The root is the
		 * overflow upstream; this is the filter's own guard: a filter must never ingest NaN/Inf. */
		bool badMix = any(isnan(reflColor)) || any(isinf(reflColor));

		/* DEBUG VIEW (Core/Graphics/PostProcessing/DebugNonFinite): paint WHICH input is non-finite
		 * instead of rejecting it. RED = the sharp colour (colorTex, the grabbed scene colour), BLUE =
		 * the colour pyramid, GREEN = the trace data (hit UV / confidence), MAGENTA = the mixed result
		 * only. Confidence 1 so the combine shows the marker plainly. The extra fetches only run with
		 * the key on. */
		if (debugNonFinite > 0.5)
		{
			vec3 probeSharp = texture(colorTex, traceData.xy).rgb;
			vec3 probeCone = textureLod(pyramidTex, traceData.xy, clamp(log2(max(coneWidthTexels, 1.0)) + pyramidLodOffset, 0.0, pyramidMaxLod)).rgb;
			bool badTrace = any(isnan(traceData)) || any(isinf(traceData));
			bool badSharp = any(isnan(probeSharp)) || any(isinf(probeSharp));
			bool badCone = any(isnan(probeCone)) || any(isinf(probeCone));

			if (badTrace || badSharp || badCone || badMix)
			{
				vec3 marker = badTrace ? vec3(0.0, 1.0, 0.0) : (badSharp ? vec3(1.0, 0.0, 0.0) : (badCone ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 1.0)));

				outResolve = vec4(marker * 2000.0, 1.0);
				return;
			}
		}
		else if (badMix)
		{
			outResolve = vec4(0.0);
			return;
		}

		/* The trace confidence already carries the distance, edge, facing and roughness fades;
		 * the Fresnel lobe weight completes it. PREMULTIPLIED output. */
		confidence *= fresnel;

		outResolve = vec4(reflColor.rgb * fresnelTint, reflColor.a) * confidence;
	}
	else if (envFallbackIntensity > 0.0)
	{
		/* No SSR hit: cubemap fallback. Reflection in view space, then world space for the
		 * cubemap lookup. The world is Y-UP: a world direction samples the cubemap as-is (the
		 * former vec3(D.x, -D.y, D.z) compensation of the Y-DOWN world is deleted). The
		 * prefiltered chain handles the roughness; mip 0 is an exact environment copy. */
		vec3 reflDir = reflect(viewDir, normal);
		mat3 invViewRot = mat3(invViewCol0.xyz, invViewCol1.xyz, invViewCol2.xyz);
		vec3 worldReflDir = invViewRot * reflDir;

		/* A normalized source becomes nits through the sky luminance — the RTR miss path does the
		 * same with its `ambientLight.w`. Without it the fallback injected a [0,1] value into a
		 * chain that lives in nits: invisible under a 17 000 lx sky, a plain constant elsewhere. */
		vec3 envColor = textureLod(texturesCube[nonuniformEXT(iblSlotBase + PrefilteredCubemapSlot)], worldReflDir, clamp(roughness, 0.0, 1.0) * PrefilteredMaxLod).rgb * skyLuminance;

		/* The trust in a screen-space miss (envFallbackIntensity: a miss means "no information",
		 * not "sky") times the same lobe weight and roughness fade a hit would carry. */
		float missConfidence = envFallbackIntensity * fresnel * roughnessFade;

		outResolve = vec4(envColor * fresnelTint * missConfidence, missConfidence);
	}
	else
	{
		outResolve = vec4(0.0);
	}
}
)GLSL";
}

namespace EmEn::Graphics::Effects::Lighting
{
	using namespace Base;
	using namespace Vulkan;
	using namespace Saphir;

	bool
	SSR::create (uint32_t width, uint32_t height) noexcept
	{
		auto & renderer = this->renderer();

		auto & settings = renderer.primaryServices().settings();

		/* Pixel doubling: half-res working targets to save performance. Default FALSE
		 * (owner decision): screen-space effects run full-res — they are the cheap tier of
		 * the reflection ladder, definition is their selling point. */
		const auto pixelDoubling = settings.getOrSetDefault< bool >(GraphicsPPReflectionsSSPixelDoublingKey, DefaultGraphicsPPReflectionsSSPixelDoubling);
		const auto halfW = traceSize(width, pixelDoubling);
		const auto halfH = traceSize(height, pixelDoubling);

		/* Bilateral blur quality knobs. */
		m_blurRadius = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPReflectionsSSBlurRadiusKey, DefaultGraphicsPPReflectionsSSBlurRadius, MinGraphicsPPReflectionsSSBlurRadius, MaxGraphicsPPReflectionsSSBlurRadius);
		m_depthSigma = settings.getOrSetDefault< float >(GraphicsPPReflectionsSSDepthSigmaKey, DefaultGraphicsPPReflectionsSSDepthSigma);
		m_normalSigma = settings.getOrSetDefault< float >(GraphicsPPReflectionsSSNormalSigmaKey, DefaultGraphicsPPReflectionsSSNormalSigma);
		m_debugNonFinite = settings.getOrSetDefault< bool >(GraphicsPPDebugNonFiniteKey, DefaultGraphicsPPDebugNonFinite);

		/* Trace target (half-res, RGBA16F: hitUV.xy + confidence.z). */
		if ( !m_traceTarget.create(renderer, halfW, halfH, VK_FORMAT_R16G16B16A16_SFLOAT, "SSR_Trace") )
		{
			TraceError{ClassId} << "Failed to create SSR trace target !";

			return false;
		}

		/* Resolve target (half-res, RGBA16F: reflected color RGB + confidence A). */
		if ( !m_resolveTarget.create(renderer, halfW, halfH, VK_FORMAT_R16G16B16A16_SFLOAT, "SSR_Resolve") )
		{
			TraceError{ClassId} << "Failed to create SSR resolve target !";

			return false;
		}

		/* Blur targets (half-res, RGBA16F). */
		if ( !m_blurHTarget.create(renderer, halfW, halfH, VK_FORMAT_R16G16B16A16_SFLOAT, "SSR_BlurH") )
		{
			TraceError{ClassId} << "Failed to create SSR blur H target !";

			return false;
		}

		if ( !m_blurVTarget.create(renderer, halfW, halfH, VK_FORMAT_R16G16B16A16_SFLOAT, "SSR_BlurV") )
		{
			TraceError{ClassId} << "Failed to create SSR blur V target !";

			return false;
		}

		/* ---- Descriptor set layouts ---- */
		auto & layoutManager = renderer.layoutManager();

		/* Trace input (normals + Hi-Z pyramid): 2 combined image samplers at bindings 0,1, the view reconstruction at 2. */
		auto traceInputLayout = this->getInputLayout(2, 1);

		/* Resolve input (color + trace + depth + normals + pyramid + albedo, the view reconstruction, the smoke): 9 bindings, custom. */
		auto resolveInputLayout = layoutManager.getDescriptorSetLayout("SSRResolveInputSmoke");

		if ( resolveInputLayout == nullptr )
		{
			resolveInputLayout = layoutManager.prepareNewDescriptorSetLayout("SSRResolveInputSmoke");
			resolveInputLayout->setIdentifier(ClassId, "SSRResolveInputSmoke", "DescriptorSetLayout");
			resolveInputLayout->declareCombinedImageSampler(0, VK_SHADER_STAGE_FRAGMENT_BIT);
			resolveInputLayout->declareCombinedImageSampler(1, VK_SHADER_STAGE_FRAGMENT_BIT);
			resolveInputLayout->declareCombinedImageSampler(2, VK_SHADER_STAGE_FRAGMENT_BIT);
			resolveInputLayout->declareCombinedImageSampler(3, VK_SHADER_STAGE_FRAGMENT_BIT);
			/* Binding 4: the pre-convolved color pyramid (cone-traced glossy lookup). */
			resolveInputLayout->declareCombinedImageSampler(4, VK_SHADER_STAGE_FRAGMENT_BIT);
			/* Binding 5: the scene albedo — the primary-surface Fresnel COLOR (same model as
			 * RTR: F0 = mix(0.04, albedo, metalness)) tints the resolved reflection. */
			resolveInputLayout->declareCombinedImageSampler(5, VK_SHADER_STAGE_FRAGMENT_BIT);
			/* Binding 6: the view reconstruction (ViewReconstructionGLSL). */
			resolveInputLayout->declareUniformBuffer(ResolveViewBinding, VK_SHADER_STAGE_FRAGMENT_BIT);
			/* Bindings 7 and 8: the light of the sprites and what they cover (withoutSmokeGLSL()). */
			resolveInputLayout->declareCombinedImageSampler(ResolveSmokeBinding, VK_SHADER_STAGE_FRAGMENT_BIT);
			resolveInputLayout->declareCombinedImageSampler(ResolveSmokeBinding + 1U, VK_SHADER_STAGE_FRAGMENT_BIT);
			/* NOTE: The environment fallback reads the bindless prefiltered slot (set 1). */

			if ( !layoutManager.createDescriptorSetLayout(resolveInputLayout) )
			{
				return false;
			}
		}

		if ( traceInputLayout == nullptr || resolveInputLayout == nullptr )
		{
			return false;
		}

		/* ---- Pipeline layouts ---- */
		{
			StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
			sets.emplace_back(traceInputLayout);

			m_traceLayout = layoutManager.getPipelineLayout(sets, {
				VkPushConstantRange{
					.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
					.offset = 0,
					.size = sizeof(TracePushConstants)
				}
			});
		}

		{
			/* Resolve: set 0 = inputs, set 1 = bindless textures (prefiltered environment
			 * fallback, reserved cube slot 2). */
			StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
			sets.emplace_back(resolveInputLayout);
			sets.emplace_back(this->renderer().bindlessTextureManager().descriptorSetLayout());

			m_resolveLayout = layoutManager.getPipelineLayout(sets, {
				VkPushConstantRange{
					.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
					.offset = 0,
					.size = sizeof(ResolvePushConstants)
				}
			});
		}

		if ( m_traceLayout == nullptr || m_resolveLayout == nullptr )
		{
			return false;
		}

		/* ---- Compile shaders ---- */
		auto & shaderManager = renderer.shaderManager();
		const auto & device = renderer.device();

		const auto vertexModule = this->getFullscreenVertexShader();
		const auto traceFragment = shaderManager.getShaderModuleFromSourceCode(device, "SSR_Trace_FS", ShaderType::FragmentShader, std::string{SSRTraceFragmentShader} + ViewReconstructionGLSL::sourceGLSL(0, TraceViewBinding) + SSRTraceFragmentBody);
		const auto resolveFragment = shaderManager.getShaderModuleFromSourceCode(device, "SSR_Resolve_FS", ShaderType::FragmentShader, std::string{SSRResolveFragmentShader} + ViewReconstructionGLSL::sourceGLSL(0, ResolveViewBinding) + withoutSmokeGLSL(ResolveSmokeBinding) + SSRResolveFragmentBody);

		if ( vertexModule == nullptr || traceFragment == nullptr || resolveFragment == nullptr )
		{
			TraceError{ClassId} << "Failed to compile SSR shaders !";

			return false;
		}

		/* ---- Create pipelines ---- */
		m_tracePipeline = this->createFullscreenPipeline(ClassId, "SSR_Trace", vertexModule, traceFragment, m_traceLayout, m_traceTarget);
		m_resolvePipeline = this->createFullscreenPipeline(ClassId, "SSR_Resolve", vertexModule, resolveFragment, m_resolveLayout, m_resolveTarget);

		if ( m_tracePipeline == nullptr || m_resolvePipeline == nullptr )
		{
			return false;
		}

		/* ---- Create descriptor sets ---- */
		/* Trace: reads depth + normals (updated per-frame). */
		m_tracePerFrame = this->createPerFrameDescriptorSets(traceInputLayout, ClassId, "Trace_DescSet");

		if ( m_tracePerFrame.empty() )
		{
			return false;
		}

		/* Resolve: reads color (binding 0, per-frame), trace (binding 1, fixed),
		 * depth (binding 2, per-frame), normals (binding 3, per-frame); the environment
		 * fallback reads the bindless prefiltered slot (set 1, always current). */
		{
			m_resolvePerFrame = this->createPerFrameDescriptorSets(resolveInputLayout, ClassId, "Resolve_DescSet");

			if ( m_resolvePerFrame.empty() )
			{
				return false;
			}

			for ( const auto & descriptorSet : m_resolvePerFrame )
			{
				/* Binding 1: trace result (same target every frame). */
				if ( !descriptorSet->writeCombinedImageSampler(1, m_traceTarget) )
				{
					return false;
				}
			}
		}

		/* ---- Hi-Z depth pyramid (nearest-reduction mip chain) ---- */
		{
			const auto & localDevice = renderer.device();

			m_hiZMipCount = HiZLevelCount;

			m_hiZImage = std::make_shared< Image >(
				localDevice,
				VK_IMAGE_TYPE_2D,
				VK_FORMAT_R32_SFLOAT,
				VkExtent3D{
					.width = hiZExtent(halfW),
					.height = hiZExtent(halfH),
					.depth = 1U
				},
				VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
				0,
				m_hiZMipCount
			);
			m_hiZImage->setIdentifier(ClassId, "HiZPyramid", "Image");
			m_hiZImage->setMemoryFamily(Vulkan::MemoryFamily::EffectTarget, ClassId);

			if ( !m_hiZImage->createOnHardware() )
			{
				TraceError{ClassId} << "Failed to create the Hi-Z pyramid image !";

				return false;
			}

			/* Per-mip views (storage writes + reduce reads) and the full-chain view (trace). */
			m_hiZMipViews.reserve(m_hiZMipCount);

			for ( uint32_t mip = 0; mip < m_hiZMipCount; mip++ )
			{
				auto view = std::make_shared< ImageView >(
					m_hiZImage,
					VK_IMAGE_VIEW_TYPE_2D,
					VkImageSubresourceRange{
						.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
						.baseMipLevel = mip,
						.levelCount = 1U,
						.baseArrayLayer = 0U,
						.layerCount = 1U
					}
				);
				view->setIdentifier(ClassId, "HiZMip" + std::to_string(mip), "ImageView");

				if ( !view->createOnHardware() )
				{
					return false;
				}

				m_hiZMipViews.emplace_back(view);
			}

			m_hiZFullView = std::make_shared< ImageView >(
				m_hiZImage,
				VK_IMAGE_VIEW_TYPE_2D,
				VkImageSubresourceRange{
					.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
					.baseMipLevel = 0U,
					.levelCount = m_hiZMipCount,
					.baseArrayLayer = 0U,
					.layerCount = 1U
				}
			);
			m_hiZFullView->setIdentifier(ClassId, "HiZFull", "ImageView");

			if ( !m_hiZFullView->createOnHardware() )
			{
				return false;
			}

			/* NEAREST/clamp sampler: the traversal reads exact texels per mip. */
			m_hiZSampler = renderer.getSampler("SSRHiZ", [this] (Settings &, VkSamplerCreateInfo & createInfo) {
				createInfo.magFilter = VK_FILTER_NEAREST;
				createInfo.minFilter = VK_FILTER_NEAREST;
				createInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
				createInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
				createInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
				createInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
				createInfo.anisotropyEnable = VK_FALSE;
				createInfo.maxLod = static_cast< float >(m_hiZMipCount);
			});

			if ( m_hiZSampler == nullptr )
			{
				return false;
			}

			/* Compute pipelines (IBLBaker pattern): binding 0 = source sampler, 1 = dest storage. */
			m_hiZDSLayout = std::make_shared< DescriptorSetLayout >(localDevice, "SSRHiZDSLayout");

			{
				VkDescriptorSetLayoutBinding binding{};
				binding.binding = 0;
				binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
				binding.descriptorCount = 1;
				binding.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
				m_hiZDSLayout->declare(binding);
			}

			{
				VkDescriptorSetLayoutBinding binding{};
				binding.binding = 1;
				binding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
				binding.descriptorCount = 1;
				binding.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
				m_hiZDSLayout->declare(binding);
			}

			if ( !m_hiZDSLayout->createOnHardware() )
			{
				return false;
			}

			VkPushConstantRange pushConstantRange{};
			pushConstantRange.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
			pushConstantRange.offset = 0;
			pushConstantRange.size = sizeof(HiZPushConstants);

			m_hiZPipelineLayout = std::make_shared< PipelineLayout >(
				localDevice, "SSRHiZPipelineLayout",
				StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 >{m_hiZDSLayout},
				StaticVector< VkPushConstantRange, 4 >{pushConstantRange}
			);

			if ( !m_hiZPipelineLayout->createOnHardware() )
			{
				return false;
			}

			const auto copyModule = shaderManager.getShaderModuleFromSourceCode(localDevice, "SSR_HiZCopy_CS", ShaderType::ComputeShader, SSRHiZCopyComputeShader);
			const auto reduceModule = shaderManager.getShaderModuleFromSourceCode(localDevice, "SSR_HiZReduce_CS", ShaderType::ComputeShader, SSRHiZReduceComputeShader);

			if ( copyModule == nullptr || reduceModule == nullptr )
			{
				TraceError{ClassId} << "Failed to compile the Hi-Z compute shaders !";

				return false;
			}

			m_hiZCopyPipeline = std::make_unique< ComputePipeline >(m_hiZPipelineLayout);
			m_hiZCopyPipeline->setShaderModule(copyModule->handle());

			m_hiZReducePipeline = std::make_unique< ComputePipeline >(m_hiZPipelineLayout);
			m_hiZReducePipeline->setShaderModule(reduceModule->handle());

			if ( !m_hiZCopyPipeline->createOnHardware() || !m_hiZReducePipeline->createOnHardware() )
			{
				return false;
			}

			/* Descriptor sets: per-frame copy set (scene depth changes descriptor per frame),
			 * fixed reduce set per destination mip. The pool also carries the COLOR pyramid
			 * sets created below (per-frame copy + fixed per-mip downsample). */
			const auto framesInFlight = renderer.framesInFlight();

			/* Color pyramid dimensioning: half-res base, chain down to ~8 px. */
			const uint32_t pyramidBaseW = std::max(1U, width / 2U);
			const uint32_t pyramidBaseH = std::max(1U, height / 2U);

			m_colorPyramidMipCount = std::clamp(static_cast< uint32_t >(std::bit_width(std::min(pyramidBaseW, pyramidBaseH))) - 3U, 1U, 8U);

			const uint32_t computeSetCount = (framesInFlight * 2U) + m_hiZMipCount + m_colorPyramidMipCount;

			const std::vector< VkDescriptorPoolSize > poolSizes{
				/* The colour copy samples the smoke beside its source. */
				{.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = computeSetCount + (framesInFlight * 2U)},
				{.type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .descriptorCount = computeSetCount}
			};

			m_hiZDescriptorPool = std::make_shared< DescriptorPool >(localDevice, poolSizes, computeSetCount, VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT);

			if ( !m_hiZDescriptorPool->createOnHardware() )
			{
				return false;
			}

			/* Raw descriptor writes (IBLBaker pattern): the storage destination has no
			 * helper, and the pyramid is SAMPLED in GENERAL layout during the reduction
			 * chain — the layouts must be exact. */
			const auto writeStorageDest = [&localDevice] (const DescriptorSet & descriptorSet, const ImageView & destView) {
				VkDescriptorImageInfo destInfo{};
				destInfo.sampler = VK_NULL_HANDLE;
				destInfo.imageView = destView.handle();
				destInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

				VkWriteDescriptorSet write{};
				write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
				write.dstSet = descriptorSet.handle();
				write.dstBinding = 1;
				write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
				write.descriptorCount = 1;
				write.pImageInfo = &destInfo;

				vkUpdateDescriptorSets(localDevice->handle(), 1, &write, 0, nullptr);
			};

			const auto writeSampledSource = [&localDevice, this] (const DescriptorSet & descriptorSet, const ImageView & sourceView, VkImageLayout layout) {
				VkDescriptorImageInfo sourceInfo{};
				sourceInfo.sampler = m_hiZSampler->handle();
				sourceInfo.imageView = sourceView.handle();
				sourceInfo.imageLayout = layout;

				VkWriteDescriptorSet write{};
				write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
				write.dstSet = descriptorSet.handle();
				write.dstBinding = 0;
				write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
				write.descriptorCount = 1;
				write.pImageInfo = &sourceInfo;

				vkUpdateDescriptorSets(localDevice->handle(), 1, &write, 0, nullptr);
			};

			m_hiZCopyPerFrame.reserve(framesInFlight);

			for ( uint32_t frame = 0; frame < framesInFlight; frame++ )
			{
				auto descriptorSet = std::make_unique< DescriptorSet >(m_hiZDescriptorPool, m_hiZDSLayout);
				descriptorSet->setIdentifier(ClassId, "HiZCopy_DescSet" + std::to_string(frame), "DescriptorSet");

				if ( !descriptorSet->create() )
				{
					return false;
				}

				writeStorageDest(*descriptorSet, *m_hiZMipViews[0]);

				m_hiZCopyPerFrame.emplace_back(std::move(descriptorSet));
			}

			m_hiZReduceSets.reserve(m_hiZMipCount);

			for ( uint32_t mip = 1; mip < m_hiZMipCount; mip++ )
			{
				auto descriptorSet = std::make_unique< DescriptorSet >(m_hiZDescriptorPool, m_hiZDSLayout);
				descriptorSet->setIdentifier(ClassId, "HiZReduce_DescSet" + std::to_string(mip), "DescriptorSet");

				if ( !descriptorSet->create() )
				{
					return false;
				}

				/* The reduction samples the previous mip while the image is in GENERAL. */
				writeSampledSource(*descriptorSet, *m_hiZMipViews[mip - 1], VK_IMAGE_LAYOUT_GENERAL);
				writeStorageDest(*descriptorSet, *m_hiZMipViews[mip]);

				m_hiZReduceSets.emplace_back(std::move(descriptorSet));
			}

			/* The trace reads the full pyramid chain (binding 1) after the final
			 * GENERAL -> SHADER_READ_ONLY transition, same for every frame. */
			for ( const auto & descriptorSet : m_tracePerFrame )
			{
				VkDescriptorImageInfo pyramidInfo{};
				pyramidInfo.sampler = m_hiZSampler->handle();
				pyramidInfo.imageView = m_hiZFullView->handle();
				pyramidInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

				VkWriteDescriptorSet write{};
				write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
				write.dstSet = descriptorSet->handle();
				write.dstBinding = 1;
				write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
				write.descriptorCount = 1;
				write.pImageInfo = &pyramidInfo;

				vkUpdateDescriptorSets(localDevice->handle(), 1, &write, 0, nullptr);
			}

			/* ---- Pre-convolved color pyramid (cone-traced glossy, Uludag GPU Pro 5) ---- */
			{
				m_colorPyramidImage = std::make_shared< Image >(
					localDevice,
					VK_IMAGE_TYPE_2D,
					VK_FORMAT_R16G16B16A16_SFLOAT,
					VkExtent3D{
						.width = pyramidBaseW,
						.height = pyramidBaseH,
						.depth = 1U
					},
					VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
					0,
					m_colorPyramidMipCount
				);
				m_colorPyramidImage->setIdentifier(ClassId, "ColorPyramid", "Image");
				m_colorPyramidImage->setMemoryFamily(Vulkan::MemoryFamily::EffectTarget, ClassId);

				if ( !m_colorPyramidImage->createOnHardware() )
				{
					TraceError{ClassId} << "Failed to create the color pyramid image !";

					return false;
				}

				m_colorPyramidMipViews.reserve(m_colorPyramidMipCount);

				for ( uint32_t mip = 0; mip < m_colorPyramidMipCount; mip++ )
				{
					auto view = std::make_shared< ImageView >(
						m_colorPyramidImage,
						VK_IMAGE_VIEW_TYPE_2D,
						VkImageSubresourceRange{
							.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
							.baseMipLevel = mip,
							.levelCount = 1U,
							.baseArrayLayer = 0U,
							.layerCount = 1U
						}
					);
					view->setIdentifier(ClassId, "ColorPyramidMip" + std::to_string(mip), "ImageView");

					if ( !view->createOnHardware() )
					{
						return false;
					}

					m_colorPyramidMipViews.emplace_back(view);
				}

				m_colorPyramidFullView = std::make_shared< ImageView >(
					m_colorPyramidImage,
					VK_IMAGE_VIEW_TYPE_2D,
					VkImageSubresourceRange{
						.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
						.baseMipLevel = 0U,
						.levelCount = m_colorPyramidMipCount,
						.baseArrayLayer = 0U,
						.layerCount = 1U
					}
				);
				m_colorPyramidFullView->setIdentifier(ClassId, "ColorPyramidFull", "ImageView");

				if ( !m_colorPyramidFullView->createOnHardware() )
				{
					return false;
				}

				/* TRILINEAR/clamp: the downsample taps bilinear corners, the cone lookup
				 * interpolates between mips. */
				m_colorPyramidSampler = renderer.getSampler("SSRColorPyramid", [] (Settings &, VkSamplerCreateInfo & createInfo) {
					createInfo.magFilter = VK_FILTER_LINEAR;
					createInfo.minFilter = VK_FILTER_LINEAR;
					createInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
					createInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
					createInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
					createInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
					createInfo.anisotropyEnable = VK_FALSE;
					createInfo.maxLod = VK_LOD_CLAMP_NONE;
				});

				if ( m_colorPyramidSampler == nullptr )
				{
					return false;
				}

				const auto downsampleModule = shaderManager.getShaderModuleFromSourceCode(localDevice, "SSR_ColorDownsample_CS", ShaderType::ComputeShader, SSRColorDownsampleComputeShader);

				if ( downsampleModule == nullptr )
				{
					TraceError{ClassId} << "Failed to compile the color pyramid downsample shader !";

					return false;
				}

				/* Same push constants and DS shape as the Hi-Z build: the layouts are shared. */
				m_colorDownsamplePipeline = std::make_unique< ComputePipeline >(m_hiZPipelineLayout);
				m_colorDownsamplePipeline->setShaderModule(downsampleModule->handle());

				if ( !m_colorDownsamplePipeline->createOnHardware() || !this->createColorCopyPipeline() )
				{
					return false;
				}

				const auto writePyramidSource = [&localDevice, this] (const DescriptorSet & descriptorSet, const ImageView & sourceView, VkImageLayout layout) {
					VkDescriptorImageInfo sourceInfo{};
					sourceInfo.sampler = m_colorPyramidSampler->handle();
					sourceInfo.imageView = sourceView.handle();
					sourceInfo.imageLayout = layout;

					VkWriteDescriptorSet write{};
					write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
					write.dstSet = descriptorSet.handle();
					write.dstBinding = 0;
					write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
					write.descriptorCount = 1;
					write.pImageInfo = &sourceInfo;

					vkUpdateDescriptorSets(localDevice->handle(), 1, &write, 0, nullptr);
				};

				m_colorCopyPerFrame.reserve(framesInFlight);

				for ( uint32_t frame = 0; frame < framesInFlight; frame++ )
				{
					auto descriptorSet = std::make_unique< DescriptorSet >(m_hiZDescriptorPool, m_colorCopyDSLayout);
					descriptorSet->setIdentifier(ClassId, "ColorCopy_DescSet" + std::to_string(frame), "DescriptorSet");

					if ( !descriptorSet->create() )
					{
						return false;
					}

					writeStorageDest(*descriptorSet, *m_colorPyramidMipViews[0]);

					m_colorCopyPerFrame.emplace_back(std::move(descriptorSet));
				}

				m_colorReduceSets.reserve(m_colorPyramidMipCount);

				for ( uint32_t mip = 1; mip < m_colorPyramidMipCount; mip++ )
				{
					auto descriptorSet = std::make_unique< DescriptorSet >(m_hiZDescriptorPool, m_hiZDSLayout);
					descriptorSet->setIdentifier(ClassId, "ColorReduce_DescSet" + std::to_string(mip), "DescriptorSet");

					if ( !descriptorSet->create() )
					{
						return false;
					}

					/* The downsample samples the previous mip while the image is in GENERAL. */
					writePyramidSource(*descriptorSet, *m_colorPyramidMipViews[mip - 1], VK_IMAGE_LAYOUT_GENERAL);
					writeStorageDest(*descriptorSet, *m_colorPyramidMipViews[mip]);

					m_colorReduceSets.emplace_back(std::move(descriptorSet));
				}

				/* The resolve reads the full chain (binding 4), same view every frame. */
				for ( const auto & descriptorSet : m_resolvePerFrame )
				{
					VkDescriptorImageInfo pyramidInfo{};
					pyramidInfo.sampler = m_colorPyramidSampler->handle();
					pyramidInfo.imageView = m_colorPyramidFullView->handle();
					pyramidInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

					VkWriteDescriptorSet write{};
					write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
					write.dstSet = descriptorSet->handle();
					write.dstBinding = 4;
					write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
					write.descriptorCount = 1;
					write.pImageInfo = &pyramidInfo;

					vkUpdateDescriptorSets(localDevice->handle(), 1, &write, 0, nullptr);
				}
			}
		}

		return true;
	}

	bool
	SSR::createColorCopyPipeline () noexcept
	{
		auto & renderer = this->renderer();
		const auto & device = renderer.device();

		m_colorCopyDSLayout = std::make_shared< DescriptorSetLayout >(device, "SSRColorCopyDSLayout");
		m_colorCopyDSLayout->declareCombinedImageSampler(0, VK_SHADER_STAGE_COMPUTE_BIT);
		m_colorCopyDSLayout->declareStorageImage(1, VK_SHADER_STAGE_COMPUTE_BIT);
		m_colorCopyDSLayout->declareCombinedImageSampler(ColorCopySmokeBinding, VK_SHADER_STAGE_COMPUTE_BIT);
		m_colorCopyDSLayout->declareCombinedImageSampler(ColorCopySmokeBinding + 1U, VK_SHADER_STAGE_COMPUTE_BIT);

		if ( !m_colorCopyDSLayout->createOnHardware() )
		{
			return false;
		}

		m_colorCopyPipelineLayout = std::make_shared< PipelineLayout >(
			device, "SSRColorCopyPipelineLayout",
			StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 >{m_colorCopyDSLayout},
			StaticVector< VkPushConstantRange, 4 >{VkPushConstantRange{
				.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
				.offset = 0,
				.size = sizeof(ColorCopyPushConstants)
			}}
		);

		if ( !m_colorCopyPipelineLayout->createOnHardware() )
		{
			return false;
		}

		const auto copyModule = renderer.shaderManager().getShaderModuleFromSourceCode(device, "SSR_ColorCopy_CS", ShaderType::ComputeShader, std::string{SSRColorCopyComputeShader} + withoutSmokeGLSL(ColorCopySmokeBinding) + SSRColorCopyComputeBody);

		if ( copyModule == nullptr )
		{
			TraceError{ClassId} << "Failed to compile the color pyramid copy shader !";

			return false;
		}

		m_colorCopyPipeline = std::make_unique< ComputePipeline >(m_colorCopyPipelineLayout);
		m_colorCopyPipeline->setShaderModule(copyModule->handle());

		return m_colorCopyPipeline->createOnHardware();
	}

	uint32_t
	SSR::writeSmokeInputs (const DescriptorSet & descriptorSet, uint32_t firstBinding, const TextureInterface & inputColor, const FrameContext & context) const noexcept
	{
		const auto hasMask = context.reactive != nullptr;
		const auto isApart = hasMask && context.spritesInPicture != nullptr;

		/* The pyramid's sampler, bilinear as the colour's: the light of the sprites is taken out of a colour filtered the same way. The input
		 * colour stands in for what the frame has not, and is not read. */
		const auto write = [this, &descriptorSet] (uint32_t binding, const TextureInterface & texture) {
			const auto view = texture.imageView();

			return view != nullptr && descriptorSet.writeCombinedImageSampler(binding, *view, *m_colorPyramidSampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
		};

		if ( !write(firstBinding, isApart ? *context.spritesInPicture : inputColor) || !write(firstBinding + 1U, hasMask ? *context.reactive : inputColor) )
		{
			return 0U;
		}

		if ( isApart )
		{
			return 2U;
		}

		return hasMask ? 1U : 0U;
	}

	void
	SSR::destroy () noexcept
	{
		m_resolvePerFrame.clear();
		m_tracePerFrame.clear();
		m_hiZCopyPerFrame.clear();
		m_hiZReduceSets.clear();
		m_colorCopyPerFrame.clear();
		m_colorReduceSets.clear();
		m_colorCopyPipeline.reset();
		m_colorCopyPipelineLayout.reset();
		m_colorCopyDSLayout.reset();
		m_colorDownsamplePipeline.reset();
		m_colorPyramidSampler.reset();
		m_colorPyramidFullView.reset();
		m_colorPyramidMipViews.clear();
		m_colorPyramidImage.reset();
		m_hiZDescriptorPool = nullptr;
		m_hiZCopyPipeline.reset();
		m_hiZReducePipeline.reset();
		m_hiZPipelineLayout.reset();
		m_hiZDSLayout.reset();
		m_hiZSampler.reset();
		m_hiZFullView.reset();
		m_hiZMipViews.clear();
		m_hiZImage.reset();

		m_resolvePipeline.reset();
		m_tracePipeline.reset();
		m_resolveLayout.reset();
		m_traceLayout.reset();

		m_media = nullptr;
		m_mediaSource = nullptr;

		m_blurVTarget.destroy();
		m_blurHTarget.destroy();
		m_resolveTarget.destroy();
		m_traceTarget.destroy();
	}

	void
	SSR::recordPreDenoisePasses (const CommandBuffer & commandBuffer, const TextureInterface & inputColor, const FrameContext & context) noexcept
	{
		/* ⚠️ First of all: a frame which gives up below must not lay the media of the one before, whose image may be gone. */
		m_media = nullptr;

		const auto * inputDepth = context.depth;
		const auto * inputNormals = context.normals;

		/* The view reconstruction is made with the chain (PostProcessor::configure() fails without it). */
		if ( context.view == nullptr )
		{
			return;
		}

		const auto frameIndex = this->renderer().currentFrameIndex();

		/* Update the normals descriptor for this frame's trace pass (binding 1, the Hi-Z
		 * pyramid, is fixed — written at creation). */
		if ( inputNormals != nullptr )
		{
			static_cast< void >(m_tracePerFrame[frameIndex]->writeCombinedImageSampler(0, *inputNormals));
		}

		static_cast< void >(m_tracePerFrame[frameIndex]->writeUniformBufferObject(TraceViewBinding, *context.view));
		static_cast< void >(m_resolvePerFrame[frameIndex]->writeUniformBufferObject(ResolveViewBinding, *context.view));

		/* ---- Pass 0: Hi-Z pyramid build (compute) ---- */
		if ( inputDepth != nullptr )
		{
			/* This frame's copy set: scene depth -> mip 0. */
			static_cast< void >(m_hiZCopyPerFrame[frameIndex]->writeCombinedImageSampler(0, *inputDepth));

			/* Whole pyramid: UNDEFINED -> GENERAL (previous content discarded, fully rewritten). */
			{
				const Sync::ImageMemoryBarrier barrier{
					*m_hiZImage,
					0,
					VK_ACCESS_SHADER_WRITE_BIT,
					VK_IMAGE_LAYOUT_UNDEFINED,
					VK_IMAGE_LAYOUT_GENERAL
				};

				commandBuffer.pipelineBarrier(barrier, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
			}

			const auto mip0Width = static_cast< int32_t >(m_hiZImage->createInfo().extent.width);
			const auto mip0Height = static_cast< int32_t >(m_hiZImage->createInfo().extent.height);

			commandBuffer.bind(*m_hiZCopyPipeline);
			commandBuffer.bind(*m_hiZCopyPerFrame[frameIndex], *m_hiZPipelineLayout, VK_PIPELINE_BIND_POINT_COMPUTE, 0);

			{
				const HiZPushConstants pc{
					.destWidth = static_cast< int32_t >(m_traceTarget.width()),
					.destHeight = static_cast< int32_t >(m_traceTarget.height()),
					.sourceMaxX = static_cast< int32_t >(inputDepth->image()->createInfo().extent.width) - 1,
					.sourceMaxY = static_cast< int32_t >(inputDepth->image()->createInfo().extent.height) - 1
				};

				vkCmdPushConstants(commandBuffer.handle(), m_hiZPipelineLayout->handle(), VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(HiZPushConstants), &pc);
				commandBuffer.dispatch(static_cast< uint32_t >((mip0Width + 7) / 8), static_cast< uint32_t >((mip0Height + 7) / 8), 1);
			}

			commandBuffer.bind(*m_hiZReducePipeline);

			for ( uint32_t mip = 1; mip < m_hiZMipCount; mip++ )
			{
				/* Previous mip written -> readable by this reduction. */
				const Sync::ImageMemoryBarrier barrier{
					*m_hiZImage,
					VK_ACCESS_SHADER_WRITE_BIT,
					VK_ACCESS_SHADER_READ_BIT,
					VK_IMAGE_LAYOUT_GENERAL,
					VK_IMAGE_LAYOUT_GENERAL
				};

				commandBuffer.pipelineBarrier(barrier, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);

				const auto destWidth = mip0Width >> mip;
				const auto destHeight = mip0Height >> mip;
				const auto sourceWidth = mip0Width >> (mip - 1);
				const auto sourceHeight = mip0Height >> (mip - 1);

				const HiZPushConstants pc{
					.destWidth = destWidth,
					.destHeight = destHeight,
					.sourceMaxX = sourceWidth - 1,
					.sourceMaxY = sourceHeight - 1
				};

				commandBuffer.bind(*m_hiZReduceSets[mip - 1], *m_hiZPipelineLayout, VK_PIPELINE_BIND_POINT_COMPUTE, 0);
				vkCmdPushConstants(commandBuffer.handle(), m_hiZPipelineLayout->handle(), VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(HiZPushConstants), &pc);
				commandBuffer.dispatch(static_cast< uint32_t >((destWidth + 7) / 8), static_cast< uint32_t >((destHeight + 7) / 8), 1);
			}

			/* Pyramid complete: GENERAL -> SHADER_READ_ONLY for the trace fragment shader
			 * (next frame's first barrier discards from UNDEFINED, so the cycle is closed). */
			{
				const Sync::ImageMemoryBarrier barrier{
					*m_hiZImage,
					VK_ACCESS_SHADER_WRITE_BIT,
					VK_ACCESS_SHADER_READ_BIT,
					VK_IMAGE_LAYOUT_GENERAL,
					VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
				};

				commandBuffer.pipelineBarrier(barrier, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
			}
		}

		/* ---- Pass 0b: pre-convolved color pyramid build (cone-traced glossy source) ---- */
		if ( m_colorPyramidImage != nullptr )
		{
			/* This frame's copy set: input color -> pyramid mip 0 (tent downsample). */
			static_cast< void >(m_colorCopyPerFrame[frameIndex]->writeCombinedImageSampler(0, inputColor));

			const auto smoke = this->writeSmokeInputs(*m_colorCopyPerFrame[frameIndex], ColorCopySmokeBinding, inputColor, context);

			/* Whole pyramid: UNDEFINED -> GENERAL (previous content discarded, fully rewritten). */
			{
				const Sync::ImageMemoryBarrier barrier{
					*m_colorPyramidImage,
					0,
					VK_ACCESS_SHADER_WRITE_BIT,
					VK_IMAGE_LAYOUT_UNDEFINED,
					VK_IMAGE_LAYOUT_GENERAL
				};

				commandBuffer.pipelineBarrier(barrier, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
			}

			const auto & pyramidExtent = m_colorPyramidImage->createInfo().extent;
			const auto baseWidth = static_cast< int32_t >(pyramidExtent.width);
			const auto baseHeight = static_cast< int32_t >(pyramidExtent.height);

			commandBuffer.bind(*m_colorCopyPipeline);
			commandBuffer.bind(*m_colorCopyPerFrame[frameIndex], *m_colorCopyPipelineLayout, VK_PIPELINE_BIND_POINT_COMPUTE, 0);

			{
				const ColorCopyPushConstants pc{
					.destWidth = baseWidth,
					.destHeight = baseHeight,
					.sourceMaxX = static_cast< int32_t >(inputColor.image()->createInfo().extent.width) - 1,
					.sourceMaxY = static_cast< int32_t >(inputColor.image()->createInfo().extent.height) - 1,
					.smoke = smoke
				};

				vkCmdPushConstants(commandBuffer.handle(), m_colorCopyPipelineLayout->handle(), VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ColorCopyPushConstants), &pc);
				commandBuffer.dispatch(static_cast< uint32_t >((baseWidth + 7) / 8), static_cast< uint32_t >((baseHeight + 7) / 8), 1);
			}

			commandBuffer.bind(*m_colorDownsamplePipeline);

			for ( uint32_t mip = 1; mip < m_colorPyramidMipCount; mip++ )
			{
				/* Previous mip written -> readable by this downsample. */
				const Sync::ImageMemoryBarrier barrier{
					*m_colorPyramidImage,
					VK_ACCESS_SHADER_WRITE_BIT,
					VK_ACCESS_SHADER_READ_BIT,
					VK_IMAGE_LAYOUT_GENERAL,
					VK_IMAGE_LAYOUT_GENERAL
				};

				commandBuffer.pipelineBarrier(barrier, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);

				const auto destWidth = std::max(1, baseWidth >> mip);
				const auto destHeight = std::max(1, baseHeight >> mip);
				const auto sourceWidth = std::max(1, baseWidth >> (mip - 1));
				const auto sourceHeight = std::max(1, baseHeight >> (mip - 1));

				const HiZPushConstants pc{
					.destWidth = destWidth,
					.destHeight = destHeight,
					.sourceMaxX = sourceWidth - 1,
					.sourceMaxY = sourceHeight - 1
				};

				commandBuffer.bind(*m_colorReduceSets[mip - 1], *m_hiZPipelineLayout, VK_PIPELINE_BIND_POINT_COMPUTE, 0);
				vkCmdPushConstants(commandBuffer.handle(), m_hiZPipelineLayout->handle(), VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(HiZPushConstants), &pc);
				commandBuffer.dispatch(static_cast< uint32_t >((destWidth + 7) / 8), static_cast< uint32_t >((destHeight + 7) / 8), 1);
			}

			/* Pyramid complete: GENERAL -> SHADER_READ_ONLY for the resolve fragment shader. */
			{
				const Sync::ImageMemoryBarrier barrier{
					*m_colorPyramidImage,
					VK_ACCESS_SHADER_WRITE_BIT,
					VK_ACCESS_SHADER_READ_BIT,
					VK_IMAGE_LAYOUT_GENERAL,
					VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
				};

				commandBuffer.pipelineBarrier(barrier, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
			}
		}

		/* ---- Pass 1: Trace (Hi-Z hierarchical traversal) ---- */
		{
			const TracePushConstants pc{
				.traceWidth = static_cast< float >(m_traceTarget.width()),
				.traceHeight = static_cast< float >(m_traceTarget.height()),
				.maxDistance = m_parameters.maxDistance,
				.thickness = m_parameters.thickness,
				.fadeScreenEdge = m_parameters.fadeScreenEdge,
				.maxSteps = m_parameters.maxSteps,
				.hiZMaxLevel = m_hiZMipCount - 1U,
				.padding = 0U
			};

			IndirectPostProcessEffect::recordFullscreenPass(
				commandBuffer,
				m_traceTarget,
				*m_tracePipeline,
				*m_traceLayout,
				*m_tracePerFrame[frameIndex],
				&pc,
				sizeof(TracePushConstants)
			);
		}

		/* ---- Pass 1 bis: the flames and the explosions the reflected rays cross ----
		 * One effect draws them in both lanes; the combine lays them over the reflection. */
		m_media = m_mediaSource != nullptr ? m_mediaSource->recordReflectedMedia(commandBuffer, {
			.hits = &m_traceTarget,
			.distanceChannel = 3,
			/* The 16-bit float next to it, or anything above: past it nothing was met. */
			.farDistance = SSRFarDistance * 0.99F
		}, context) : nullptr;

		/* ---- Pass 2: Resolve (sample reflected color at hitUV, cubemap fallback on miss) ---- */
		{
			/* Update per-frame descriptors: color (binding 0), depth (binding 2), normals (binding 3). */
			static_cast< void >(m_resolvePerFrame[frameIndex]->writeCombinedImageSampler(0, inputColor));

			if ( inputDepth != nullptr )
			{
				static_cast< void >(m_resolvePerFrame[frameIndex]->writeCombinedImageSampler(2, *inputDepth));
			}

			if ( inputNormals != nullptr )
			{
				static_cast< void >(m_resolvePerFrame[frameIndex]->writeCombinedImageSampler(3, *inputNormals));
			}

			/* Primary-surface albedo for the Fresnel tint: requiresAlbedo() guarantees the
			 * attachment exists and the PostProcessor skips the effect while it is null. */
			if ( context.albedo != nullptr )
			{
				static_cast< void >(m_resolvePerFrame[frameIndex]->writeCombinedImageSampler(5, *context.albedo));
			}

			/* Compute inverse view matrix for cubemap fallback.
			 * The frame's view: the matrices that produced the depth buffer. */
			const auto & viewMat = context.frameView->viewMatrix();
			const auto invView = viewMat.inverse();
			const auto * inv = invView.data();

			const ResolvePushConstants resolvePC{
				.invViewCol0 = {inv[0], inv[1], inv[2], 0.0F},
				.invViewCol1 = {inv[4], inv[5], inv[6], 0.0F},
				.invViewCol2 = {inv[8], inv[9], inv[10], 0.0F},
				.texelSizeX = 1.0F / static_cast< float >(m_resolveTarget.width()),
				.texelSizeY = 1.0F / static_cast< float >(m_resolveTarget.height()),
				.envFallbackIntensity = m_parameters.envFallbackIntensity,
				.intensity = m_parameters.intensity,
				/* Cone width is measured in TRACE texels; the pyramid base is half the
				 * effect resolution — the offset converts one into the other. */
				.pyramidLodOffset = -std::log2(static_cast< float >(m_traceTarget.width()) / static_cast< float >(std::max(1U, m_colorPyramidImage != nullptr ? m_colorPyramidImage->createInfo().extent.width : m_traceTarget.width()))),
				.pyramidMaxLod = static_cast< float >(m_colorPyramidMipCount > 0U ? m_colorPyramidMipCount - 1U : 0U),
				/* The environment fallback samples a normalized cubemap: scaled into nits exactly
				 * as the RTR miss path is (FrameContext::skyLuminance, 0 under a closed scene). */
				/* PRE-EXPOSURE (step 6, D8): the sky miss is synthesised in nits, the scene colour it stands
				 * in for holds nits × E_pre. The scene-colour samples are already at that scale. */
				.skyLuminance = context.skyLuminance * context.preExposure,
				.debugNonFinite = m_debugNonFinite ? 1.0F : 0.0F,
				.iblSlotBase = BindlessTextureManager::iblSlotBase(frameIndex),
				.smoke = this->writeSmokeInputs(*m_resolvePerFrame[frameIndex], ResolveSmokeBinding, inputColor, context)
			};

			IndirectPostProcessEffect::recordFullscreenPass(
				commandBuffer,
				m_resolveTarget,
				*m_resolvePipeline,
				*m_resolveLayout,
				*m_resolvePerFrame[frameIndex],
				&resolvePC,
				sizeof(ResolvePushConstants),
				this->renderer().bindlessTextureManager().descriptorSet()
			);
		}
	}

	IndirectPostProcessEffect::DenoiseContribution
	SSR::denoiseContribution (const FrameContext & /*context*/) noexcept
	{
		DenoiseContribution contribution;
		contribution.prefix = "ssr";
		contribution.source = &m_resolveTarget;
		contribution.targetH = &m_blurHTarget;
		contribution.targetV = &m_blurVTarget;
		contribution.needsDepth = true;
		contribution.needsNormals = true;
		contribution.dynamics = Base::Math::Vector< 4, float >{m_depthSigma, m_normalSigma, static_cast< float >(m_blurRadius), 0.0F};

		/* Same bilateral kernel as the retired SSR_Blur_FS pass: depth/normal-aware
		 * separable filter, radius scaled by the surface roughness (polished surfaces
		 * keep mirror-sharp reflections). dynamics0 = {depthSigma, normalSigma, blurRadius}. */
		contribution.code =
			"\tvec2 ssrTexel = 1.0 / vec2(textureSize(ssrSrc, 0));\n"
			"\tvec4 ssrCenterVal = texture(ssrSrc, vUV);\n"
			"\tfloat ssrCenterDepth = texture(emDepth, vUV).r;\n"
			"\tvec3 ssrCenterNormal = texture(emNormals, vUV).rgb;\n"
			"\tvec4 ssrResult = ssrCenterVal;\n"
			"\tif (!emNothingDrawn(ssrCenterDepth))\n"
			"\t{\n"
			"\t\tvec4 ssrSum = vec4(0.0);\n"
			"\t\tfloat ssrTotalWeight = 0.0;\n"
			"\t\t/* Roughness-scaled radius: polished surfaces keep mirror-sharp reflections. */\n"
			"\t\tfloat ssrPackedRM = texture(emNormals, vUV).a;\n"
			"\t\tfloat ssrCenterRoughness = ssrPackedRM >= 2.0 ? ssrPackedRM - 2.0 : ssrPackedRM;\n"
			"\t\tint ssrRadius = max(1, int(emDyn.ssrDynamics0.z * smoothstep(0.02, 0.5, ssrCenterRoughness)));\n"
			"\t\tfloat ssrSpatialSigma = float(ssrRadius) * 0.5;\n"
			"\t\tfloat ssrInvSpatialSigma2 = 1.0 / (2.0 * ssrSpatialSigma * ssrSpatialSigma);\n"
			"\t\tfloat ssrInvDepthSigma2 = 1.0 / (2.0 * emDyn.ssrDynamics0.x * emDyn.ssrDynamics0.x);\n"
			"\t\tfor (int ssrI = -ssrRadius; ssrI <= ssrRadius; ssrI++)\n"
			"\t\t{\n"
			"\t\t\tvec2 ssrSampleUV = vUV + emDenoiseDir * ssrTexel * float(ssrI);\n"
			"\t\t\tvec4 ssrSampleVal = texture(ssrSrc, ssrSampleUV);\n"
			"\t\t\tfloat ssrSampleDepth = texture(emDepth, ssrSampleUV).r;\n"
			"\t\t\tvec3 ssrSampleNormal = texture(emNormals, ssrSampleUV).rgb;\n"
			"\t\t\tfloat ssrSpatialW = exp(-float(ssrI * ssrI) * ssrInvSpatialSigma2);\n"
			"\t\t\tfloat ssrDepthDiff = abs(ssrCenterDepth - ssrSampleDepth);\n"
			"\t\t\tfloat ssrDepthW = exp(-ssrDepthDiff * ssrDepthDiff * ssrInvDepthSigma2);\n"
			"\t\t\tfloat ssrNormalDot = max(dot(ssrCenterNormal, ssrSampleNormal), 0.0);\n"
			"\t\t\tfloat ssrNormalW = pow(ssrNormalDot, 1.0 / max(emDyn.ssrDynamics0.y, 0.001));\n"
			"\t\t\tfloat ssrW = ssrSpatialW * ssrDepthW * ssrNormalW;\n"
			"\t\t\tssrSum += ssrSampleVal * ssrW;\n"
			"\t\t\tssrTotalWeight += ssrW;\n"
			"\t\t}\n"
			"\t\tssrResult = (ssrTotalWeight > 0.0) ? ssrSum / ssrTotalWeight : ssrCenterVal;\n"
			"\t}\n";

		return contribution;
	}

	IndirectPostProcessEffect::CombineContribution
	SSR::combineContribution (const FrameContext & /*context*/) const noexcept
	{
		CombineContribution contribution;
		contribution.prefix = "ssr";
		contribution.samplers.emplace_back(CombineSamplerInput{.nameSuffix = "Tex", .texture = &m_blurVTarget});
		/* What burns along the rays; any image when nothing does (Dynamics0.y = 0): the shader stays the same, nothing is compiled at the first fire. */
		contribution.samplers.emplace_back(CombineSamplerInput{.nameSuffix = Shared::ReflectedMediaSampler, .texture = m_media != nullptr ? m_media : static_cast< const TextureInterface * >(&m_blurVTarget)});
		contribution.needsDepth = true;
		contribution.needsMaterialProperties = true;
		contribution.appliesToSurface = true;
		contribution.dynamics.emplace_back(Base::Math::Vector< 4, float >{m_parameters.intensity, m_media != nullptr ? 1.0F : 0.0F, 0.0F, 0.0F});

		/* Same math as the retired SSR_Composite_FS pass: reflectivity decoded from the
		 * material properties G-buffer (R channel, high nibble), then a confidence-weighted
		 * mix — the /confidence division renormalizes the premultiplied blurred reflection. */
		contribution.code =
			"\tvec4 ssrData = texture(ssrTex, vUV);\n"
			"\tfloat ssrReflectivity = float(uint(texture(emMaterialProps, vUV).r * 255.0) >> 4u) / 15.0;\n"
			"\tfloat ssrConfidence = ssrData.a;\n"
			"\tvec3 ssrColor = ssrData.rgb / max(ssrConfidence, 0.001);\n"
			"\tfloat ssrAmount = ssrConfidence > 0.001 ? ssrConfidence * emDyn.ssrDynamics0.x * ssrReflectivity : 0.0;\n"
			+ Shared::applyReflectionGLSL("ssr", "emDyn.ssrDynamics0.y");

		return contribution;
	}
}
