/*
 * src/Graphics/Effects/Lighting/RTGI.cpp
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

#include "RTGI.hpp"

/* STL inclusions. */
#include <array>
#include <string>

/* Third-party inclusions. */
#include "Graphics/RayTracingFrame.hpp"
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Effects/Shared/IrradianceProbesGLSL.hpp"
#include "Graphics/Effects/Shared/LightFalloffGLSL.hpp"
#include "Graphics/Effects/Shared/LineLightGLSL.hpp"
#include "Graphics/Effects/Shared/RTAlphaTestGLSL.hpp"
#include "Graphics/Effects/Shared/RTLayeredGLSL.hpp"
#include "Graphics/Effects/Shared/StarMaskGLSL.hpp"
#include "Graphics/Effects/Shared/TracedLightGLSL.hpp"
#include "Graphics/Effects/Shared/ViewDepthGLSL.hpp"
#include "Graphics/IndirectPostProcessEffect.hpp"
#include "Math/Vector.hpp"
#include "PrimaryServices.hpp"
#include "Saphir/Types.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"

/* Local inclusions. */
#include "Graphics/FrameView.hpp"
#include "Graphics/PerceptualQualityFactor.hpp"
#include "Graphics/Renderer.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Tracer.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/GPUProfiler.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
}

namespace
{
	using namespace EmEn;

	/* RTGI trace pass: one traced diffuse bounce per frame, plus the multi-bounce
	 * temporal feedback. For each pixel, casts hemisphere rays against the TLAS. On hit,
	 * samples the surface albedo (bindless texture or scalar), computes direct lighting
	 * at the hit point, and re-injects the hit surface's accumulated indirect irradiance
	 * from the previous frame's history (geometric series → multi-bounce at steady state).
	 * The output is DEMODULATED: no receiver albedo — the whole denoise/temporal chain
	 * carries irradiance and the combine pass re-applies the albedo at full resolution.
	 *
	 * Descriptor set 0 (RT data — the frame's ray-tracing set, FrameContext::rayTracing):
	 *   binding 0: accelerationStructureEXT (TLAS)
	 *   binding 1: RTMeshMetaData SSBO
	 *   binding 2: RTMaterialData SSBO
	 *   binding 3: RTLightData SSBO
	 *
	 * Descriptor set 1 (input textures + frame UBO — per-frame):
	 *   binding 0: depth texture
	 *   binding 1: normals texture
	 *   binding 2: unused since Sep 2026 (held the GI history the multi-bounce feedback read; that
	 *              feedback now comes from the irradiance probe volume, set 3)
	 *   binding 3: frame UBO (matrices + parameters — exceeds the 128-byte push constant minimum)
	 *
	 * Descriptor set 2 (bindless textures — from BindlessTextureManager):
	 *   binding 1: sampler2D[] (2D texture array)
	 *
	 * Descriptor set 3 (irradiance probe volume — RayTracing::irradianceProbeVolume()):
	 *   bindings 3-5: parameters UBO + the two atlases, see Effects/Shared/IrradianceProbesGLSL.hpp
	 */
	constexpr auto RTGITraceFragmentShaderHead = R"GLSL(
#version 460
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference2 : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_scalar_block_layout : require
#extension GL_EXT_nonuniform_qualifier : require

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outIndirect;

/* Buffer reference types for vertex/index data access via device addresses. */
layout(buffer_reference, scalar) readonly buffer VertexBuffer { float v[]; };
layout(buffer_reference, scalar) readonly buffer IndexBuffer { uint i[]; };

/* RT data (set 0). */
layout(set = 0, binding = 0) uniform accelerationStructureEXT topLevelAS;

layout(set = 0, binding = 1) readonly buffer MeshMetaData
{
	uvec4 meshEntries[];
} meshSSBO;

layout(set = 0, binding = 2) readonly buffer MaterialData
{
	vec4 materials[];
} materialSSBO;

layout(set = 0, binding = 3) readonly buffer LightData
{
	vec4 lights[];
} lightSSBO;
)GLSL" EMEN_RT_SUBGEOMETRY_GLSL EMEN_VIEW_DEPTH_GLSL R"GLSL(

/* Input textures + frame UBO (set 1). */
layout(set = 1, binding = 0) uniform sampler2D depthTex;
layout(set = 1, binding = 1) uniform sampler2D normalTex;

layout(set = 1, binding = 3, std140) uniform FrameData
{
	mat4 invRelativeViewProj;
	mat4 prevViewProj;
	vec4 invViewCol0;	/* xyz = inverse view rotation column 0, w = camera position X. */
	vec4 invViewCol1;	/* xyz = inverse view rotation column 1, w = camera position Y. */
	vec4 invViewCol2;	/* xyz = inverse view rotation column 2, w = camera position Z. */
	vec4 prevCamPos;	/* xyz = previous frame camera position, w = unused. */
	vec4 traceParams;	/* x = maxDistance, y = bias, z = sampleCount, w = animated-noise frame index (R2). */
	vec4 temporalParams;	/* x = alpha, y = depthTolerance, z = normalThreshold, w = flags (bit0 variance clip, bit1 animated noise). */
	vec4 bounceParams;	/* x = multiBounceStrength, y = the frame's pre-exposure (the slot of the clamp that died with the screen-history feedback), z = variance-clip gamma, w = accumulation cap. */
	vec4 skyParams;		/* x = sky luminance in nits (0 = no sky), y = sky ray distance, z = ambient-occlusion lane range (0 = lane disarmed), w = RT light count. */
	vec4 skyStarMask;	/* xyz = direction toward the in-texture celestial body, w = cone half-angle in radians (0 = none). */
	vec4 antiLagParams;	/* The denoiser's (unused here). */
	uvec4 iblParams;	/* x = the frame's IBL group in the bindless table (BindlessTextureManager::iblSlotBase()). */
};

/* Bindless textures (set 2). Binding 1 = 2D texture array, binding 3 = cubemap array whose
 * reserved slot 0 always holds the ACTIVE SCENE's environment cubemap (the
 * BindlessTextureManager keeps it in sync and parks the engine default when a scene has none
 * — hence the luminance guard below rather than a null test). */
layout(set = 2, binding = 1) uniform sampler2D textures2D[];
layout(set = 2, binding = 3) uniform samplerCube texturesCube[];

/* A layered material at a hit: the ray tables (set 0, binding 5) and the stack itself. A diffuse bounce takes the
 * MEANS of the layers: no slice is read. See Effects/Shared/RTLayeredGLSL.hpp. */
)GLSL" EMEN_RT_LAYERED_GLSL(2);

	/* The rest of the program. ⚠️ Two constants, joined where the module is built: once its pieces are joined, a
	 * string literal over 65535 bytes is refused by MSVC (C1091) and by clang's -Woverlength-strings; the stack of
	 * the layered materials took this program past it (docs/caution-points.md). */
	constexpr auto RTGITraceFragmentShaderBody = R"GLSL(

/* How wide a diffuse ray stands on what it hits, per metre travelled: what the noises and the masks of a layered
 * material are filtered over. A bounce gathers a wide lobe, and the denoiser shares it between pixels and frames. */
const float RtDiffuseFootprint = 0.25;

/* Irradiance probe volume (set 3): the radiance cache the multi-bounce feedback reads at every hit. */
)GLSL" EMEN_IRRADIANCE_PROBES_GLSL(3) R"GLSL(

/* Reserved bindless slot of the scene environment cubemap (BindlessTextureManager). */
const uint EnvironmentCubemapSlot = 0u;

/* Radiance of the sky in a given direction, in nits.
 * The cubemap is LDR (display-referred colour), the physical scale is the background's declared
 * luminance — the same value the skybox renders with, so the lighting and the visible sky cannot
 * disagree. THE SKY IS A LIGHT SOURCE: without this, a ray that escapes contributes nothing and
 * every shadow is lit by bounces alone (Sponza on the Moon).
 * ⚠️ The celestial body declared IN the texture is MASKED (emMaskStar, the IBL bake's own mask): its light
 * comes from the analytic directional light, with shadows. This note used to say no exclusion was needed — true
 * of an LDR sky, whose painted sun clamps to the sky's level, false of an HDR one: on Sponza's Kloppenheim 05 the
 * disc carries ~80 % of the sky's illuminance, and a GI ray landing on it brought the sun back a second time,
 * unshadowed, as rare enormous samples (2026-10-05, Effects/Shared/StarMaskGLSL.hpp; on the probe volume, which
 * shares the defect, they flashed whole frames). */
)GLSL" EMEN_STAR_MASK_GLSL R"GLSL(
vec3 skyRadiance (vec3 direction)
{
	if (skyParams.x <= 0.0)
	{
		return vec3(0.0);
	}

	/* ENGINE CUBEMAP CONVENTION (Y-UP): a world direction D samples the cubemap RAW, as D itself.
	 * ⚠️ The comment here used to justify a `(D.x, -D.y, D.z)` negation that the Y-up flip deleted —
	 * the code below already sampled the raw direction, so the text described a compensation that
	 * was no longer there. Same contract as the skybox (Material/Helpers.cpp) and the material
	 * reflections: no negation anywhere. */
	/* The mask's rim is widened by one texel of the cubemap's top level. */
	const float rimWidening = 1.5707963 / float(textureSize(texturesCube[nonuniformEXT(iblParams.x + EnvironmentCubemapSlot)], 0).x);
	const vec3 skyDirection = emMaskStar(direction, skyStarMask, rimWidening);

	return texture(texturesCube[nonuniformEXT(iblParams.x + EnvironmentCubemapSlot)], skyDirection).rgb * skyParams.x;
}

/* NOTE: GLSL has no built-in PI constant. */
const float PI = 3.14159265;

/* Material flag bits (must match GPURTMaterialData). */
const uint HasAlbedoTexture = 1u;
const uint HasMetalnessTexture = 1u << 3;
const uint HasEmissionTexture = 1u << 4;
const uint IsEmissive = 1u << 6;
const uint HasOpacityTexture = 1u << 7;
const uint IsAlphaTest = 1u << 8;
const uint IsBlended = 1u << 10;
const uint IsLightFace = 1u << 11;
/* A BLEND material declares no cutoff of its own; rays treat it as a cutout at this value.
   Mirrors GPURTMaterialData::RTBlendedCutoff and the shared rtCandidateIsSolid(). */
const float RTBlendedCutoff = 0.5;

/* Packed texel channel index (0:R, 1:G, 2:B, 3:A) — matches
 * GPURTMaterialData::MetalnessChannelShift. */
const uint MetalnessChannelShift = 18u;
const uint ChannelMask = 3u;

/* Light type constants. */
const float LIGHT_DIRECTIONAL = 0.0;
const float LIGHT_POINT = 1.0;
const float LIGHT_SPOT = 2.0;

/* Read vertex attribute (vec3) from vertex buffer at given float offset. */
vec3 readVertexVec3 (VertexBuffer vb, uint vertexIndex, uint strideFloats, uint attrOffsetFloats)
{
	uint base = vertexIndex * strideFloats + attrOffsetFloats;
	return vec3(vb.v[base], vb.v[base + 1u], vb.v[base + 2u]);
}

/* Read vertex attribute (vec2) from vertex buffer at given float offset. */
vec2 readVertexVec2 (VertexBuffer vb, uint vertexIndex, uint strideFloats, uint attrOffsetFloats)
{
	uint base = vertexIndex * strideFloats + attrOffsetFloats;
	return vec2(vb.v[base], vb.v[base + 1u]);
}

/* Shared mesh data unpacking. */
struct MeshAccessor
{
	VertexBuffer vb;
	IndexBuffer ib;
	uint strideFloats;
	uint normalOffsetFloats;
	uint uvOffsetFloats;
	uint idx0, idx1, idx2;
};

/* GPUMeshMetaData layout: 3 uvec4 per instance (see RTR.cpp for details).
 * ⚠️ primitiveIndex is relative to the HIT sub-geometry, the index buffer is shared by all of
 * them: rtHitFirstIndex() rebases it (see EMEN_RT_SUBGEOMETRY_GLSL). */
MeshAccessor getMeshAccessor (uint instanceIndex, uint geomIdx, uint primitiveIndex)
{
	MeshAccessor m;

	uvec4 meta0 = meshSSBO.meshEntries[instanceIndex * 3u];
	uvec4 meta1 = meshSSBO.meshEntries[instanceIndex * 3u + 1u];

	m.vb = VertexBuffer(uvec2(meta0.x, meta0.y));
	m.ib = IndexBuffer(uvec2(meta0.z, meta0.w));
	m.strideFloats = meta1.x / 4u;
	m.uvOffsetFloats = meta1.y / 4u;
	m.normalOffsetFloats = meta1.z / 4u;

	uint base = rtHitFirstIndex(instanceIndex, geomIdx) + primitiveIndex * 3u;

	m.idx0 = m.ib.i[base];
	m.idx1 = m.ib.i[base + 1u];
	m.idx2 = m.ib.i[base + 2u];

	return m;
}

/* Interpolate the shading normal at the hit point.
 * ⚠️ Returns vec3(0.0) — never a NaN — when the interpolation degenerates (zero vertex normals,
 * or a mesh table row not yet filled): normalize(0) is NaN, that NaN became the ORIGIN of the
 * shadow rays traced from the hit, and a NaN ray query is a DEVICE LOSS on NVIDIA. The caller
 * resolves a zero normal to a finite fallback (facing the ray). */
vec3 getHitNormal (MeshAccessor m, vec2 bary)
{
	vec3 n0 = readVertexVec3(m.vb, m.idx0, m.strideFloats, m.normalOffsetFloats);
	vec3 n1 = readVertexVec3(m.vb, m.idx1, m.strideFloats, m.normalOffsetFloats);
	vec3 n2 = readVertexVec3(m.vb, m.idx2, m.strideFloats, m.normalOffsetFloats);

	vec3 n = n0 * (1.0 - bary.x - bary.y) + n1 * bary.x + n2 * bary.y;
	float lengthSquared = dot(n, n);

	return lengthSquared > 1e-12 ? n * inversesqrt(lengthSquared) : vec3(0.0);
}

/* Interpolate UV at hit point. */
vec2 getHitUV (MeshAccessor m, vec2 bary)
{
	vec2 uv0 = readVertexVec2(m.vb, m.idx0, m.strideFloats, m.uvOffsetFloats);
	vec2 uv1 = readVertexVec2(m.vb, m.idx1, m.strideFloats, m.uvOffsetFloats);
	vec2 uv2 = readVertexVec2(m.vb, m.idx2, m.strideFloats, m.uvOffsetFloats);

	return uv0 * (1.0 - bary.x - bary.y) + uv1 * bary.x + uv2 * bary.y;
}

/* PCG integer hash → decorrelated white noise from integer pixel coordinates.
 * The previous fract(sin(dot(...))) hash is a deterministic function of screen position with
 * float-precision beating: it produced a fixed, scene-independent grid/banding pattern, identical
 * on every GPU, that the spatial denoiser cannot remove. PCG gives proper per-pixel white noise. */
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
vec3 hemispherePoint (uint i, uint sampleCount, vec2 noise)
{
	float fi = float(i);
	float angle = fi * 2.399963 + noise.x * 6.283185;
	float r = sqrt((fi + 0.5) / float(sampleCount));
	float z = sqrt(1.0 - r * r);
	return vec3(cos(angle) * r, sin(angle) * r, z);
}

/* Multi-bounce feedback: the indirect irradiance the HIT surface receives, read from the
 * irradiance probe volume (E / PI, the same demodulated convention as this effect's own
 * history), so the CALLER multiplies it by the HIT surface's albedo to turn it into outgoing
 * radiance; the geometric series is damped by that albedo product and converges as long as
 * the albedo is physical (< 1).
 * ⚠️ Until Sep 2026 this read the previous frame's RESOLVED HISTORY reprojected to the hit — a
 * screen-space quantity: a hit on a surface that was off screen (or occluded, or disoccluded)
 * had NO feedback, and the multi-bounce vanished exactly where the bounce light came from
 * off-screen. Measured on global-illumination: the green column's face lit by bounce light
 * alone read 64 with the feedback on and 65 with it off, while the same face reflected in a
 * mirror through the probe-fed RTR read 214. The probes hold that light for the whole
 * volume, on screen or not, and they are what the reflections already used: ONE estimator of
 * the multi-bounce for the primary surfaces and the reflected ones. The former `bounceParams.y`
 * clamp (anti-firefly for the noisy per-pixel history) has no purpose on a converged probe
 * average and is gone; the slot carries the pre-exposure now. */
vec3 probeFeedback (vec3 hitPos, vec3 hitNormal, vec3 rayDirection)
{
	if (bounceParams.x <= 0.0)
	{
		return vec3(0.0);
	}

	return probeIrradiance(hitPos, hitNormal, -rayDirection) * bounceParams.x;
}

)GLSL" EMEN_RT_ALPHA_TEST_GLSL_FUNCTIONS R"GLSL(
/* Shadow ray: returns 1.0 when the path from the surface toward the light is unoccluded,
 * 0.0 otherwise. TerminateOnFirstHit: the first CONFIRMED candidate ends the traversal.
 * ⚠️ NOT gl_RayFlagsOpaqueEXT: that flag accepts every triangle of an alpha-tested instance
 * whole, and the ivy of Sponza cast a SOLID shadow at every bounce hit while the raster drew
 * leaves. The candidates are judged by the shared alpha-test rule (RTAlphaTestGLSL.hpp). */
float shadowRayVisibility (vec3 origin, vec3 direction, float maxT)
{
	/* ⚠️ The spec forbids a NaN operand (VUID-RuntimeSpirv-OpRayQueryInitializeKHR-06351) and
	 * NVIDIA answers one with a DEVICE LOSS — measured on Sponza under GPU-assisted validation,
	 * 2026-09-13: a degenerate hit normal made the shadow-ray origin NaN, and 22 point lights
	 * turned one bad hit into 22 illegal queries. A non-finite ray has no meaningful occluder. */
	if (any(isnan(origin)) || any(isinf(origin)) || any(isnan(direction)))
	{
		return 1.0;
	}

	rayQueryEXT shadowQuery;
	rayQueryInitializeEXT(
		shadowQuery, topLevelAS,
		gl_RayFlagsTerminateOnFirstHitEXT, 0xFF,
		origin, 0.0, direction, maxT
	);

	while (rayQueryProceedEXT(shadowQuery))
	{
)GLSL" EMEN_RT_CONFIRM_ALPHA_TESTED_CANDIDATE(shadowQuery) R"GLSL(
	}

	return rayQueryGetIntersectionTypeEXT(shadowQuery, true) == gl_RayQueryCommittedIntersectionNoneEXT ? 1.0 : 0.0;
}

)GLSL" EMEN_LIGHT_FALLOFF_GLSL EMEN_LINE_LIGHT_GLSL EMEN_TRACED_LIGHT_GLSL R"GLSL(
/* Compute direct lighting at hit point (Lambert diffuse over all scene lights).
 * lightCount is the frame's RT light count (skyParams.w of the frame block, RayTracingFrame::lightCount), capped at 16.
 * Each contribution is gated by a shadow ray: without the occlusion test, every hit
 * point receives the light straight through walls and the indirect pass floods
 * shadowed areas (the raster direct pass is shadow-mapped, the GI must match). */
vec3 computeDirectLighting (vec3 hitPos, vec3 hitNormal, uint lightCount)
{
	vec3 totalLight = vec3(0.0);

	for (uint i = 0u; i < lightCount; i++)
	{
		uint base = i * EmTracedLightStride;
		vec4 colorIntensity = lightSSBO.lights[base];
		vec4 posRadius = lightSSBO.lights[base + 1u];
		vec4 dirType = lightSSBO.lights[base + 2u];

		vec3 lightColor = colorIntensity.rgb * colorIntensity.a;
		float type = dirType.w;

		/* A line segment (Scenes::Component::LineLight, one entry per segment): the analytic integral of the tube
		 * (Graphics/Effects/Shared/LineLightGLSL.hpp) — an illuminance, like the punctual terms below. No shadow ray: a
		 * line light casts no shadow yet. */
		if (type > 2.5)
		{
			vec3 lineEnd = posRadius.xyz + dirType.xyz;
			float lineReach = emLineReach(length(hitPos - emLineClosest(posRadius.xyz, lineEnd, hitPos)), posRadius.w);

			totalLight += lightColor * emLineIrradiance(posRadius.xyz, lineEnd, hitPos, hitNormal, lightSSBO.lights[base + 3u].x) * lineReach;

			continue;
		}

		vec3 L;
		float attenuation = 1.0;
		/* Directional lights: any hit toward the light occludes, whatever the distance. */
		float shadowDistance = 10000.0;

		if (type < 0.5)
		{
			/* Directional light. */
			L = normalize(-dirType.xyz);
		}
		else
		{
			/* Point or spot light. */
			vec3 toLight = posRadius.xyz - hitPos;
			float dist = length(toLight);
			L = toLight / max(dist, 0.0001);
			shadowDistance = dist;

			/* The photometric falloff shared with the raster light pass: windowed inverse square
			 * (Graphics/Effects/Shared/LightFalloffGLSL.hpp, restored 2026-09-25 — the lanes run ONE curve). */
			attenuation = emLightFalloff(dist, posRadius.w);

			/* Spot light cone. */
			if (type > 1.5)
			{
				vec4 spotParams = lightSSBO.lights[base + 3u];
				float innerCos = spotParams.x;
				float outerCos = spotParams.y;
				float cosAngle = dot(-L, normalize(dirType.xyz));
				attenuation *= clamp((cosAngle - outerCos) / max(innerCos - outerCos, 0.0001), 0.0, 1.0);
			}
		}

		float NdotL = max(dot(hitNormal, L), 0.0);

		/* Skip the shadow ray when the light cannot contribute anyway. */
		if (NdotL * attenuation <= 0.0)
		{
			continue;
		}

		/* The light's colour projection (a gobo), as the raster light pass applies it: the bounce carries the light
		 * the pattern lets through, not the light's full cone. */
		lightColor *= emTracedLightProjection(base, hitPos, -L);
		lightColor *= emTracedLightThroughSea(base, hitPos);

		float visibility = 1.0;

		/* Only shadow-ray the lights that cast shadows in the raster passes (flag in the
		 * 4th SSBO vec4): a light without a shadow map deliberately shines through geometry
		 * on screen, and the indirect bounce must match the rendered scene. */
		if (lightSSBO.lights[base + 3u].z > 0.5)
		{
			/* traceParams.y = bias (frame UBO). */
			vec3 shadowOrigin = hitPos + hitNormal * max(traceParams.y, 0.001);
			visibility = shadowRayVisibility(shadowOrigin, L, shadowDistance);
		}

		totalLight += lightColor * NdotL * attenuation * visibility;
	}

	return totalLight;
}

)GLSL" R"GLSL(
void main()
{
	float depth = texture(depthTex, vUV).r;

	/* Skip far-plane fragments.
	 * ⚠️ ALPHA IS 1.0, not 0: it carries the ambient-occlusion lane (see the loop below), where
	 * 1 means UNOCCLUDED. Writing 0 here painted the sky and every normal-less fragment with
	 * full occlusion — the alpha of this target was dead until Sep 2026 and both early-outs
	 * cleared it to zero. */
	if (emNothingDrawn(depth))
	{
		outIndirect = vec4(0.0, 0.0, 0.0, 1.0);
		return;
	}

	/* Read view-space normal from MRT. */
	vec4 normalData = texture(normalTex, vUV);
	vec3 rawN = normalData.rgb;

	if (dot(rawN, rawN) < 0.0001)
	{
		outIndirect = vec4(0.0, 0.0, 0.0, 1.0);
		return;
	}

	/* Reconstruct the world position from NDC + depth. */
	vec2 ndc = vUV * 2.0 - 1.0;
	vec4 clipPos = vec4(ndc, depth, 1.0);
	/* ⚠️⚠️ CAMERA-RELATIVE: the matrix inverts projection × view ROTATION (the infinity view), so this
	 * is the offset from the eye and the world position is the camera plus it. The float inverse of
	 * the FULL view-projection put the surface 4 cm (10 m away) to 4.4 m (200 m away, 7.8 km from the
	 * world origin) off, differently at every pose (2026-09-25). */
	vec4 wp = invRelativeViewProj * clipPos;
	vec3 relativePos = wp.xyz / wp.w;
	vec3 worldPos = vec3(invViewCol0.w, invViewCol1.w, invViewCol2.w) + relativePos;

	/* Unpack the frame UBO scalars. */
	float maxDistance = traceParams.x;
	float bias = traceParams.y;
	uint sampleCount = uint(traceParams.z);
	/* How far a ray must travel before "nothing hit" may be called sky (see the gather). */
	float skyDistance = max(skyParams.y, maxDistance);

	/* Transform view-space normal to world space. */
	mat3 invViewRot = mat3(invViewCol0.xyz, invViewCol1.xyz, invViewCol2.xyz);
	vec3 worldNormal = normalize(invViewRot * normalize(rawN));

	/* Build a tangent frame (TBN) around the world normal for hemisphere sampling. */
	vec3 up = abs(worldNormal.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
	vec3 tangent = normalize(cross(up, worldNormal));
	vec3 bitangent = cross(worldNormal, tangent);
	mat3 TBN = mat3(tangent, bitangent, worldNormal);

	/* Per-pixel random rotation to break banding. */
	vec2 noiseVec = hash2(uvec2(gl_FragCoord.xy));

	/* Temporal decorrelation (flag bit 1, requires the temporal resolve): advance the
	 * per-pixel rotation every frame along the R2 low-discrepancy sequence (M. Roberts,
	 * "The Unreasonable Effectiveness of Quasirandom Sequences", 2018) so the temporal
	 * EMA AVERAGES the estimator error over the frames instead of freezing it as a
	 * static pattern — which TAA's sub-pixel resampling turns into visible shimmer
	 * (owner-isolated, 2026-08-05: TAA -> FXAA froze the noise). The flag is NEVER set
	 * when the temporal chain is off: animated noise without accumulation boils. */
	if ((uint(temporalParams.w) & 2u) != 0u)
	{
		noiseVec = fract(noiseVec + traceParams.w * vec2(0.7548776662, 0.5698402909));
	}

	/* Adaptive bias: scale with camera distance AND grazing angle.
	 * Distance: pixel footprint grows → needs larger offset.
	 * NdotV: at grazing angles, rays easily clip the surface → needs extra offset. */
	vec3 viewDir = normalize(relativePos);
	float cameraDist = length(relativePos);
	float NdotV = max(abs(dot(worldNormal, -viewDir)), 0.001);
	float grazingFactor = 1.0 / NdotV;
	float adaptiveBias = bias * max(1.0, cameraDist) * min(grazingFactor, 10.0);

	/* Offset ray origin along normal to prevent self-intersection. */
	vec3 rayOrigin = worldPos + worldNormal * adaptiveBias;

	/* The lights written THIS frame (RayTracingFrame::lightCount, as RTR and the probes read it), still capped at 16 for
	 * the GI bounces (the SSBO holds 128: the cap is a deliberate cost bound, one shadow ray per light per bounce).
	 * ⚠️ Until 2026-09-25 it walked min(SSBO length, 16) slots whatever the count: the packer never clears the tail,
	 * so a light disabled since (the sun course at dusk shifts the later lights down one slot) left a stale copy
	 * counted twice. */
	uint lightCount = min(min(uint(skyParams.w + 0.5), 16u), uint(lightSSBO.lights.length()) / EmTracedLightStride);

	/* Accumulate indirect radiance. */
	vec3 indirectLight = vec3(0.0);

	/* AMBIENT-OCCLUSION LANE (Sep 2026). The consumer's range, 0 = disarmed. The rays below are
	 * already cast for the indirect diffuse and already carry their hit distance, so the
	 * occlusion costs an add and a multiply per sample — no extra ray, no extra pass. The
	 * estimator is transcribed from the RTAO trace it replaces (distance-weighted, closer hits
	 * occlude more), and it is strictly BETTER here: RTAO traces with TerminateOnFirstHit, so its
	 * hit distance is *a* hit within its range, while this ray commits the CLOSEST hit over the
	 * whole sky distance. Same occlusion set, exact distance weight. */
	float aoMaxDistance = skyParams.z;
	float aoOcclusion = 0.0;

	for (uint i = 0u; i < sampleCount; ++i)
	{
		vec3 sampleDir = TBN * hemispherePoint(i, sampleCount, noiseVec);

		/* Ensure the sample direction is in the hemisphere of the normal. */
		if (dot(sampleDir, worldNormal) < 0.0)
		{
			sampleDir = -sampleDir;
		}

		/* Trace ONE ray that answers both questions at once — the bounce and the sky.
		 * tMax is the SKY distance, not the bounce distance: "nothing hit within 8 m" does not
		 * mean "sees the sky", it means the bounce range is empty. Stopping there and calling
		 * it sky would light the far end of a corridor through 15 m of building. So the ray
		 * runs to the sky distance and the three outcomes are read from the hit distance:
		 *   miss              -> the sky is visible in that direction (a light source);
		 *   hit beyond range  -> geometry blocks the sky, too far to carry a bounce (nothing);
		 *   hit within range  -> a real bounce, shaded below.
		 * tMin is a tiny CONSTANT, decoupled from the adaptive origin offset (same fix as
		 * RTAO): a tMin equal to the adaptive bias skips real geometry closer than it and
		 * leaks light at wall/floor creases. */
		/* ⚠️ NOT gl_RayFlagsOpaqueEXT: a cutout instance (foliage, fences) is FORCE_NO_OPAQUE and
		 * hands its triangles over as candidates for the shader to judge — the opaque flag
		 * overrode that and a leaf blocked the sky as a solid quad. Same rule as RTR. */
		rayQueryEXT rayQuery;
		rayQueryInitializeEXT(
			rayQuery, topLevelAS, gl_RayFlagsNoneEXT, 0xFF,
			rayOrigin, 0.001, sampleDir, skyDistance
		);

	while (rayQueryProceedEXT(rayQuery))
	{
)GLSL" EMEN_RT_CONFIRM_ALPHA_TESTED_CANDIDATE(rayQuery) R"GLSL(
	}

		if (rayQueryGetIntersectionTypeEXT(rayQuery, true) != gl_RayQueryCommittedIntersectionTriangleEXT)
		{
			/* The ray escaped: this direction sees the sky. Cosine weighting is implicit in the
			 * hemisphere distribution, so the radiance enters the estimator unmodified (the
			 * 1/N is applied once after the loop; the receiver albedo at the combine). */
			indirectLight += skyRadiance(sampleDir);

			continue;
		}

		{
			float hitT = rayQueryGetIntersectionTEXT(rayQuery, true);

			/* ⚠️ The occlusion is accumulated HERE, before the bounce-range rejection below: the
			 * two ranges are independent (the AO range is a near field, ~2 m; the bounce range is
			 * ~8 m), so a hit rejected as "too far to bounce" can still be well inside the AO
			 * range — and one rejected for the AO can still carry a bounce. */
			if (aoMaxDistance > 0.0 && hitT < aoMaxDistance)
			{
				aoOcclusion += 1.0 - clamp(hitT / aoMaxDistance, 0.0, 1.0);
			}

			/* Geometry occludes the sky but sits outside the bounce range: it contributes no
			 * light, and that ABSENCE is the shadowing — this is what carves the vertical
			 * gradient of a courtyard out of the sky term. */
			if (hitT > maxDistance)
			{
				continue;
			}

			uint instanceIndex = rayQueryGetIntersectionInstanceCustomIndexEXT(rayQuery, true);
			uint primitiveIndex = rayQueryGetIntersectionPrimitiveIndexEXT(rayQuery, true);
			vec2 barycentrics = rayQueryGetIntersectionBarycentricsEXT(rayQuery, true);

			/* Unpack mesh data. The sub-geometry picks both the triangle (its first index rebases
			 * the geometry-relative primitive index) and the material (shared RT rule). */
			uint geomIdx = rayQueryGetIntersectionGeometryIndexEXT(rayQuery, true);
			MeshAccessor mesh = getMeshAccessor(instanceIndex, geomIdx, primitiveIndex);
			uint materialIndex = rtHitMaterialIndex(instanceIndex, geomIdx);
			uint matBase = materialIndex * RTMaterialStride;

			vec3 albedo = materialSSBO.materials[matBase].rgb;
			uint flags = floatBitsToUint(materialSSBO.materials[matBase + 4u].w);

			/* Sample bindless albedo texture if available. */
			if ((flags & HasAlbedoTexture) != 0u)
			{
				int texIndex = floatBitsToInt(materialSSBO.materials[matBase + 5u].x);

				if (texIndex >= 0)
				{
					vec2 hitUV = getHitUV(mesh, barycentrics);
					albedo = texture(textures2D[nonuniformEXT(texIndex)], hitUV).rgb;
				}
			}

			/* A bounce is a DIFFUSE event, so the base color must become the DIFFUSE albedo: a
			 * metal has no diffuse lobe (its base color is the F0 of its specular one), and
			 * shading one as a Lambertian sheet re-emits energy it never scatters that way —
			 * gold (baseColor 1.00/0.72/0.32, metalness 1) bounced 72% of the light back into
			 * the scene. Same convention as the receiver side (the albedo G-buffer carries the
			 * diffuse albedo too) and as NVIDIA MathLib: baseColor * saturate(1 - metalness).
			 * ⚠️ It also damps the multi-bounce series through the SAME albedo product, which is
			 * what keeps that geometric series convergent. */
			float hitMetalness = materialSSBO.materials[matBase + 1u].y;

			if ((flags & HasMetalnessTexture) != 0u)
			{
				int metalTexIndex = floatBitsToInt(materialSSBO.materials[matBase + 5u].w);

				if (metalTexIndex >= 0)
				{
					vec2 metalUV = getHitUV(mesh, barycentrics);
					hitMetalness *= texture(textures2D[nonuniformEXT(metalTexIndex)], metalUV)[(flags >> MetalnessChannelShift) & ChannelMask];
				}
			}

			albedo *= 1.0 - clamp(hitMetalness, 0.0, 1.0);

			/* Compute world-space hit position and geometric normal. */
			vec3 hitPos = rayOrigin + sampleDir * hitT;

			vec3 objectNormal = getHitNormal(mesh, barycentrics);
			mat4x3 objectToWorld = rayQueryGetIntersectionObjectToWorldEXT(rayQuery, true);
			vec3 worldNormal = mat3(objectToWorld) * objectNormal;
			float worldNormalLengthSquared = dot(worldNormal, worldNormal);
			/* A degenerate normal (zero attribute, zero-scale instance) faces the ray: finite, so
			 * the shadow rays below stay legal (see getHitNormal). */
			vec3 hitNormal = worldNormalLengthSquared > 1e-12 ? worldNormal * inversesqrt(worldNormalLengthSquared) : -sampleDir;

			/* A stack of layers: the same rules and the same masks as the raster, each layer taken at the mean of its
			 * slices (the record above only holds the ground's). */
			if ((flags & IsLayered) != 0u)
			{
				vec3 surfacePosition = rayQueryGetIntersectionWorldToObjectEXT(rayQuery, true) * vec4(hitPos, 1.0);
				float footprint = hitT * RtDiffuseFootprint;
				RtLayeredSurface layered = rtLayeredSurface(rtMaterialTable(matBase), rtInstanceMasks(instanceIndex), hitPos, surfacePosition.xz, hitNormal, vec2(0.0), 1.0, footprint, footprint, 1.0, false, mat3(1.0), false);

				albedo = layered.albedo * (1.0 - clamp(layered.metalness, 0.0, 1.0));
			}

			/* Compute direct lighting at the hit point. */
			vec3 lighting = computeDirectLighting(hitPos, hitNormal, lightCount);

			/* The indirect radiance is the hit surface's albedo lit by direct light
			 * (one traced bounce), PLUS the indirect irradiance the hit surface receives from
			 * the irradiance probe volume (multi-bounce feedback, Sep 2026 — the probes hold it
			 * for the whole volume, on screen or not; the screen history it replaced could not).
			 * The feedback IS multiplied by the hit albedo: the probes store DEMODULATED
			 * irradiance (E / PI, receiver albedo deferred), so the hit albedo converts it back
			 * into outgoing radiance here — exactly the shading the probes apply to their own
			 * bounce hits, which is what makes the two estimators one.
			 * Cosine-weighted by the hemisphere sampling (implicit in the distribution).
			 *
			 * Range fade: the transfer itself is already governed by the solid angle, so a
			 * fade proportional to the distance is NOT physical — it used to run linearly from
			 * the surface, halving a bounce found at mid-range and costing about a factor two
			 * of indirect energy against the screen-space path (measured on Sponza). It now
			 * only smooths the LAST FIFTH of the range, whose sole purpose is to keep geometry
			 * from popping as it crosses the maxDistance boundary. */
			float distFade = 1.0 - smoothstep(maxDistance * 0.8, maxDistance, hitT);

			/* A FREE emitter is a source of the indirect diffuse: its emission (nits, like the reflected term) leaves
			 * the hit toward the receiver, as in the probe volume and as SSGI reads it on screen. The visible FACE of a
			 * light is not (IsLightFace, graphics doc 13-12 § 42): its emission is the light's own, already counted by
			 * computeDirectLighting() at every hit, and re-emitting it counted every lamp twice (labyrinth: the
			 * screen-space lane returned 4.7 times the direct light, 2026-10-25). Until then this lane added no emission
			 * at all, so a free emitter (an exit sign, a neon) lit nothing here.
			 * ⚠️ A hemisphere ray finds a small bright emitter rarely: unbiased but noisy (fireflies the denoiser has to
			 * absorb). Sampling the emissive triangles as lights is the production cure (item rt-many-lights-sampling). */
			vec3 emission = vec3(0.0);

			if ((flags & (IsEmissive | IsLightFace)) == IsEmissive)
			{
				emission = materialSSBO.materials[matBase + 3u].rgb * materialSSBO.materials[matBase + 4u].x;

				if ((flags & HasEmissionTexture) != 0u)
				{
					int emissionTexIndex = floatBitsToInt(materialSSBO.materials[matBase + 6u].x);

					if (emissionTexIndex >= 0)
					{
						emission *= texture(textures2D[nonuniformEXT(emissionTexIndex)], getHitUV(mesh, barycentrics)).rgb;
					}
				}
			}

			/* Lambert BRDF energy conservation: divide by PI. */
			indirectLight += ((albedo / PI) * lighting + albedo * probeFeedback(hitPos, hitNormal, sampleDir) + emission) * distFade;
		}
	}

	/* Normalize by sample count. The signal stays DEMODULATED (irradiance estimate, NO receiver
	 * albedo): the blur/temporal chain then denoises a smooth signal, and the albedo is
	 * re-applied at FULL resolution in the combine pass — half-res + bilateral blur no longer
	 * destroy the texture detail in GI-dominated (dark) areas. Standard albedo demodulation,
	 * as in SVGF (Schied et al. 2017, HPG) and NVIDIA NRD. */
	indirectLight = indirectLight / float(sampleCount);

	/* Publish the occlusion lane. Same reduction and same camera-distance fadeout as the RTAO
	 * trace: the AO is a NEAR-FIELD effect and fades to 1 (unoccluded) beyond 20x its range, so
	 * a distant wall does not carry a half-resolution occlusion nobody can read. A disarmed lane
	 * publishes 1.0, which is the neutral value of the consumer's multiply. */
	float ao = 1.0;

	if (aoMaxDistance > 0.0)
	{
		float aoFade = clamp(cameraDist / (aoMaxDistance * 20.0), 0.0, 1.0);

		ao = mix(clamp(1.0 - aoOcclusion / float(sampleCount), 0.0, 1.0), 1.0, aoFade);
	}

	/* PRE-EXPOSURE (scene-colour pre-exposure, step 5): everything above is in nits (lights, sky, probes); the trace
	 * is combined into the scene colour, which holds nits × E_pre. RGB only: the occlusion lane is unitless. */
	outIndirect = vec4(indirectLight * bounceParams.y, ao);
}
)GLSL";

	static_assert(std::char_traits< char >::length(RTGITraceFragmentShaderHead) <= EmEn::Graphics::Effects::MaxProgramLiteralBytes, "One string literal over 65535 bytes: MSVC C1091, clang -Woverlength-strings. Split the program.");
	static_assert(std::char_traits< char >::length(RTGITraceFragmentShaderBody) <= EmEn::Graphics::Effects::MaxProgramLiteralBytes, "One string literal over 65535 bytes: MSVC C1091, clang -Woverlength-strings. Split the program.");

}

namespace EmEn::Graphics::Effects::Lighting
{
	using namespace Base;
	using namespace Vulkan;
	using namespace Saphir;

	bool
	RTGI::create (uint32_t width, uint32_t height) noexcept
	{
		auto & renderer = this->renderer();

		auto & settings = renderer.primaryServices().settings();

		/* Pixel doubling: half-res for performance (default), full-res for quality. */
		const auto pixelDoubling = settings.getOrSetDefault< bool >(GraphicsPPIndirectDiffuseRTPixelDoublingKey, DefaultGraphicsPPIndirectDiffuseRTPixelDoubling);
		const auto halfW = traceSize(width, pixelDoubling);
		const auto halfH = traceSize(height, pixelDoubling);

		/* User-facing parameters, engine-wide and persisted in the settings file.
		 * These override any constructor-provided values. */
		m_parameters.maxDistance = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseMaxDistanceKey, DefaultGraphicsPPIndirectDiffuseMaxDistance);
		m_parameters.intensity = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseIntensityKey, DefaultGraphicsPPIndirectDiffuseIntensity);
		m_parameters.bias = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseRTBiasKey, DefaultGraphicsPPIndirectDiffuseRTBias);
		m_parameters.sampleCount = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPIndirectDiffuseSampleCountKey, DefaultGraphicsPPIndirectDiffuseSampleCount, MinGraphicsPPIndirectDiffuseSampleCount, MaxGraphicsPPIndirectDiffuseSampleCount);
		m_parameters.depthSigma = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseDepthSigmaKey, DefaultGraphicsPPIndirectDiffuseDepthSigma);
		m_parameters.normalSigma = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseNormalSigmaKey, DefaultGraphicsPPIndirectDiffuseNormalSigma);
		m_parameters.luminanceSigma = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseDenoiserLuminanceSigmaKey, DefaultGraphicsPPIndirectDiffuseDenoiserLuminanceSigma);
		m_parameters.atrousIterations = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPIndirectDiffuseDenoiserIterationsKey, DefaultGraphicsPPIndirectDiffuseDenoiserIterations, MinGraphicsPPIndirectDiffuseDenoiserIterations, MaxGraphicsPPIndirectDiffuseDenoiserIterations);
		m_parameters.denoiserMaxAccumulation = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPIndirectDiffuseDenoiserMaxAccumulationKey, DefaultGraphicsPPIndirectDiffuseDenoiserMaxAccumulation, MinGraphicsPPIndirectDiffuseDenoiserMaxAccumulation, MaxGraphicsPPIndirectDiffuseDenoiserMaxAccumulation);
		m_parameters.denoiserAntiLag = settings.getOrSetDefault< bool >(GraphicsPPIndirectDiffuseDenoiserAntiLagKey, DefaultGraphicsPPIndirectDiffuseDenoiserAntiLag);
		m_parameters.denoiserAntiLagFastFrames = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPIndirectDiffuseDenoiserAntiLagFastFramesKey, DefaultGraphicsPPIndirectDiffuseDenoiserAntiLagFastFrames, MinGraphicsPPIndirectDiffuseDenoiserAntiLagFastFrames, MaxGraphicsPPIndirectDiffuseDenoiserAntiLagFastFrames);
		m_parameters.denoiserAntiLagSigma = settings.getOrSetDefaultInRange< float >(GraphicsPPIndirectDiffuseDenoiserAntiLagSigmaKey, DefaultGraphicsPPIndirectDiffuseDenoiserAntiLagSigma, MinGraphicsPPIndirectDiffuseDenoiserAntiLagSigma, MaxGraphicsPPIndirectDiffuseDenoiserAntiLagSigma);
		m_parameters.denoiserAntiLagTemporalSigma = settings.getOrSetDefaultInRange< float >(GraphicsPPIndirectDiffuseDenoiserAntiLagTemporalSigmaKey, DefaultGraphicsPPIndirectDiffuseDenoiserAntiLagTemporalSigma, MinGraphicsPPIndirectDiffuseDenoiserAntiLagTemporalSigma, MaxGraphicsPPIndirectDiffuseDenoiserAntiLagTemporalSigma);
		m_parameters.denoiserAntiLagResetRatio = settings.getOrSetDefaultInRange< float >(GraphicsPPIndirectDiffuseDenoiserAntiLagResetRatioKey, DefaultGraphicsPPIndirectDiffuseDenoiserAntiLagResetRatio, MinGraphicsPPIndirectDiffuseDenoiserAntiLagResetRatio, MaxGraphicsPPIndirectDiffuseDenoiserAntiLagResetRatio);
		m_parameters.denoiserAccumulationCounter = settings.getOrSetDefault< bool >(GraphicsPPIndirectDiffuseDenoiserAccumulationCounterKey, DefaultGraphicsPPIndirectDiffuseDenoiserAccumulationCounter);
		m_parameters.temporalAlpha = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseTemporalAlphaKey, DefaultGraphicsPPIndirectDiffuseTemporalAlpha);
		m_parameters.temporalDepthTolerance = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseTemporalDepthToleranceKey, DefaultGraphicsPPIndirectDiffuseTemporalDepthTolerance);
		m_parameters.temporalNormalThreshold = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseTemporalNormalThresholdKey, DefaultGraphicsPPIndirectDiffuseTemporalNormalThreshold);
		m_parameters.temporalVarianceGamma = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseTemporalVarianceGammaKey, DefaultGraphicsPPIndirectDiffuseTemporalVarianceGamma);
		m_parameters.multiBounceStrength = settings.getOrSetDefault< float >(GraphicsPPIndirectDiffuseRTMultiBounceStrengthKey, DefaultGraphicsPPIndirectDiffuseRTMultiBounceStrength);
		m_parameters.denoiserDebugView = settings.getOrSetDefault< uint32_t >(GraphicsPPIndirectDiffuseDenoiserDebugViewKey, DefaultGraphicsPPIndirectDiffuseDenoiserDebugView);
		m_parameters.temporalEnabled = settings.getOrSetDefault< bool >(GraphicsPPIndirectDiffuseTemporalEnabledKey, DefaultGraphicsPPIndirectDiffuseTemporalEnabled);
		m_parameters.temporalNeighborhoodClamp = settings.getOrSetDefault< bool >(GraphicsPPIndirectDiffuseTemporalNeighborhoodClampKey, DefaultGraphicsPPIndirectDiffuseTemporalNeighborhoodClamp);
		m_parameters.temporalAnimatedNoise = settings.getOrSetDefault< bool >(GraphicsPPIndirectDiffuseTemporalAnimatedNoiseKey, DefaultGraphicsPPIndirectDiffuseTemporalAnimatedNoise);
		m_parameters.multiBounceEnabled = settings.getOrSetDefault< bool >(GraphicsPPIndirectDiffuseRTMultiBounceEnabledKey, DefaultGraphicsPPIndirectDiffuseRTMultiBounceEnabled);

		/* Trace target (half-res, RGBA16F: indirect radiance RGB). */
		if ( !m_traceTarget.create(renderer, halfW, halfH, VK_FORMAT_R16G16B16A16_SFLOAT, "RTGI_Trace") )
		{
			TraceError{ClassId} << "Failed to create RTGI trace target !";

			return false;
		}

		/* The denoiser component (temporal resolve + moments + à-trous + histories + frame
		 * UBO). Created BEFORE the trace descriptor sets: they bind its frame UBO and, when
		 * the temporal chain is active, its history texture. */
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
			TraceError{ClassId} << "Failed to create the RTGI denoiser component !";

			return false;
		}

		/* ---- Descriptor set layouts ---- */

		/* Trace input (set 1): depth + normals + GI history samplers, plus the frame UBO
		 * (the per-frame data outgrew the 128-byte push constant minimum). The receiver
		 * albedo is NOT read here anymore — the trace outputs demodulated irradiance and
		 * the combine pass re-applies the albedo at full resolution. */
		auto traceInputLayout = this->getInputLayout(3, 1);

		if ( traceInputLayout == nullptr )
		{
			return false;
		}

		/* ---- The trace pipeline layout, on the family's set convention (AbstractRayTracedEffect): set 0 = what the
		 * frame traces, set 1 = the input textures + the frame UBO, set 2 = the bindless textures, set 3 = the
		 * irradiance probes — the multi-bounce feedback reads them at every hit, so without the volume the effect is
		 * not created (the stack falls back to SSGI). No push constants: the per-frame data lives in the UBO. ---- */
		if ( !this->createTraceLayout(ClassId, traceInputLayout, RadianceCache::Read) )
		{
			return false;
		}

		/* ---- Compile shaders ---- */
		auto & shaderManager = renderer.shaderManager();
		const auto & device = renderer.device();

		const auto vertexModule = this->getFullscreenVertexShader();
		const auto traceFragment = shaderManager.getShaderModuleFromSourceCode(device, "RTGI_Trace_FS", ShaderType::FragmentShader, std::string{RTGITraceFragmentShaderHead} + RTGITraceFragmentShaderBody);

		if ( vertexModule == nullptr || traceFragment == nullptr )
		{
			TraceError{ClassId} << "Failed to compile RTGI shaders !";

			return false;
		}

		/* ---- Create pipelines ---- */
		m_tracePipeline = this->createFullscreenPipeline(ClassId, "RTGI_Trace", vertexModule, traceFragment, this->traceLayout(), m_traceTarget);

		if ( m_tracePipeline == nullptr )
		{
			return false;
		}

		/* ---- Create descriptor sets ---- */

		/* Trace: set 1 reads depth + normals + history (updated per-frame),
		 * plus the denoiser's frame UBO (written once here, rewritten CPU-side every frame). */
		m_tracePerFrame = this->createPerFrameDescriptorSets(traceInputLayout, ClassId, "Trace_DescSet");

		if ( m_tracePerFrame.empty() )
		{
			return false;
		}

		for ( size_t f = 0; f < m_tracePerFrame.size(); ++f )
		{
			if ( !m_tracePerFrame[f]->writeUniformBufferObject(3, m_denoiser.frameUBO(static_cast< uint32_t >(f))) )
			{
				return false;
			}

			/* Binding 2 of the trace input layout (a shared 3-sampler + UBO shape) is no longer read:
			 * it held the GI history the multi-bounce feedback reprojected until Sep 2026, and the
			 * feedback now comes from the irradiance probe volume (set 3). An unwritten binding a
			 * shader does not statically use is valid, so nothing is bound there. */
		}

		/* Combine source default: the raw trace. recordOverlayPasses() retargets it to the
		 * denoiser output every frame when the temporal chain is active. */
		m_combineSource = &m_traceTarget;

		return true;
	}

	void
	RTGI::destroy () noexcept
	{
		m_combineSource = nullptr;

		m_tracePerFrame.clear();

		m_tracePipeline.reset();
		this->destroyTraceLayout();

		m_denoiser.destroy();

		m_traceTarget.destroy();
	}

	void
	RTGI::recordOverlayPasses (const CommandBuffer & commandBuffer, const TextureInterface & /*inputColor*/, const FrameContext & context) noexcept
	{
		const auto * inputDepth = context.depth;
		const auto * inputNormals = context.normals;

		const auto frameIndex = this->renderer().currentFrameIndex();

		/* ---- Per-frame descriptor updates (trace pass) ---- */

		if ( inputDepth != nullptr )
		{
			static_cast< void >(m_tracePerFrame[frameIndex]->writeCombinedImageSampler(0, *inputDepth));
		}

		if ( inputNormals != nullptr )
		{
			static_cast< void >(m_tracePerFrame[frameIndex]->writeCombinedImageSampler(1, *inputNormals));
		}

		/* ---- Frame UBO (assembled by the denoiser: matrices + temporal parameters;
		 * RTGI only supplies its trace scalars) ----
		 * THE SKY IS A LIGHT SOURCE. The luminance comes from the scene background
		 * (0 = no background, no sky light). The sky distance is how far a ray must
		 * travel before "hit nothing" may be read as "sees the sky": the far plane is
		 * the frame's own "nothing beyond this exists" bound, so distant geometry can
		 * never be mistaken for open sky.
		 * ⚠️ The REAL far plane of the main view (Core/Graphics/ViewDistance), never the chain's former frozen
		 * 1000 m copy: until 2026-10-25 geometry between 1 km and the view distance could not hide the sky
		 * (graphics doc 13-12 § 41). */
		static_cast< void >(m_denoiser.updateFrameData(frameIndex, *context.frameView, GIDenoiser::FrameInputs{
			.traceMaxDistance = m_parameters.maxDistance,
			.traceBias = m_parameters.bias,
			.traceSampleCount = static_cast< float >(detailCount({.setting = m_parameters.sampleCount, .leastShare = 0.5F}, context.frameView->perceptualQualityFactor())),
			.bounceStrength = m_parameters.multiBounceEnabled ? m_parameters.multiBounceStrength : 0.0F,
			.skyLuminance = context.skyLuminance,
			.skyDistance = context.frameView->farPlane(),
			/* Ambient-occlusion lane: the CONSUMER's range, handed over by the stack's slot
			 * pairing (0 = no consumer this frame, the shader publishes the neutral 1.0). */
			.occlusionMaxDistance = m_occlusionLaneRange,
			.lightCount = context.rayTracing->lightCount,
			.skyStarMask = context.skyStarMask,
			.preExposure = context.preExposure
		}));

		/* ---- Pass 1: Ray Trace GI ---- */
		{
			/* ⚠️ The whole effect used to be ONE opaque `RTGIEffect/internal` scope, and it is
			 * ~70 % of the frame: the most expensive thing the engine does had no internal
			 * attribution at all, so nobody could tell the trace from the denoiser without an
			 * A/B of settings. The sub-scopes nest under it (the profiler tracks depth) and cost
			 * nothing when the profiler is off — ScopedZone on a null profiler is a no-op. */
			const Vulkan::GPUProfiler::ScopedZone profilingZone{this->renderer().gpuProfiler(), commandBuffer, ClassId, "trace"};

			/* Custom recording: bind set 0 (RT) from Renderer, set 1 (input textures + UBO) per-frame. */
			m_traceTarget.beginRenderPass(commandBuffer);

			commandBuffer.bind(*m_tracePipeline);

			const VkViewport viewport{
				.x = 0.0F,
				.y = 0.0F,
				.width = static_cast< float >(m_traceTarget.width()),
				.height = static_cast< float >(m_traceTarget.height()),
				.minDepth = 0.0F,
				.maxDepth = 1.0F
			};
			vkCmdSetViewport(commandBuffer.handle(), 0, 1, &viewport);

			const VkRect2D scissor{
				.offset = {
					.x = 0,
					.y = 0
				},
				.extent = {
					.width = m_traceTarget.width(),
					.height = m_traceTarget.height()
				}
			};
			vkCmdSetScissor(commandBuffer.handle(), 0, 1, &scissor);

			/* The sets of the trace pass, on the family's convention: what THIS frame traces (0), this effect's inputs
			 * (1), the bindless textures (2) and the irradiance probes (3). */
			this->bindTraceSets(commandBuffer, *m_tracePerFrame[frameIndex], context, frameIndex);

			commandBuffer.draw(3, 1);

			m_traceTarget.endRenderPass(commandBuffer);
		}

		/* ---- Denoise chain (SVGF order): temporal resolve on the RAW trace + moments
		 * accumulation + normal history, then the variance-guided à-trous iterations.
		 * The combine consumes the denoiser output (the raw trace when the temporal
		 * chain is off — diagnostic mode, no spatial filter without its variance guide). */
		m_combineSource = m_denoiser.recordResolve(commandBuffer, m_traceTarget, context);
	}

	bool
	RTGI::providesIndirectDiffuse () const noexcept
	{
		/* NOTE: By nature: its miss branch integrates the sky. Whether it can RUN in a frame is not answered here: the
		 * stack asks its one gate (PostProcessStack::hasEnabledIndirectDiffuseProvider() → canOccupantRun()), the gate
		 * the executor records with — claiming the indirect diffuse while the trace cannot run would leave the frame
		 * with NO diffuse sky at all. */
		return true;
	}

	IndirectPostProcessEffect::CombineContribution
	RTGI::combineContribution (const FrameContext & /*context*/) const noexcept
	{
		/* Denoiser debug views (diagnostic): draw the denoiser internals INSTEAD of the GI
		 * contribution. */
		if ( m_parameters.denoiserDebugView != 0U && m_denoiser.temporalActive() )
		{
			return m_denoiser.debugCombineContribution("rtgi", m_parameters.denoiserDebugView);
		}

		CombineContribution contribution;
		contribution.prefix = "rtgi";
		contribution.samplers.emplace_back(CombineSamplerInput{.nameSuffix = "Tex", .texture = m_combineSource});
		contribution.needsMaterialProperties = true;
		contribution.needsAlbedo = true;
		contribution.appliesToSurface = true;
		contribution.dynamics.emplace_back(Base::Math::Vector< 4, float >{m_parameters.intensity, 0.0F, 0.0F, 0.0F});

		/* The traced signal is DEMODULATED irradiance: the receiver DIFFUSE albedo — albedo
		 * G-buffer `rgb * a`, the base colour times the diffuse weight
		 * (1 - metalness)(1 - transmission) — is re-applied HERE, at full resolution, so the
		 * half-res trace + bilateral blur + temporal chain never touch the texture detail
		 * (albedo demodulation, as in SVGF / NVIDIA NRD — same convention as SSGI). Emissive
		 * surfaces reject GI (they emit their own light), then the user intensity scales the
		 * additive blend. */
		contribution.code =
			"\tvec3 rtgiGI = texture(rtgiTex, vUV).rgb;\n"
			"\tvec4 rtgiAlbedo = texture(emAlbedo, vUV);\n"
			"\trtgiGI *= rtgiAlbedo.rgb * rtgiAlbedo.a;\n"
			"\tvec4 rtgiMp = texture(emMaterialProps, vUV);\n"
			"\tfloat rtgiEmissive = float(uint(rtgiMp.b * 255.0) & 0xFu) / 15.0;\n"
			"\trtgiGI *= (1.0 - rtgiEmissive);\n"
			"\tem_Color.rgb += rtgiGI * emDyn.rtgiDynamics0.x;\n";

		return contribution;
	}
}
