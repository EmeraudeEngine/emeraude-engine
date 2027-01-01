/*
 * src/Graphics/DeferredLightResolve.cpp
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

#include "DeferredLightResolve.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <set>
#include <span>
#include <string>
#include <utility>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/Effects/Shared/LightFalloffGLSL.hpp"
#include "Graphics/Effects/Shared/SmokeShadowGLSL.hpp"
#include "Graphics/Frustum.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/SceneRenderTarget.hpp"
#include "Graphics/SmokeShadow.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "Math/Matrix.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "Math/Vector.hpp"
#include "Mutex.hpp"
#include "Saphir/Declaration/Function.hpp"
#include "Saphir/LightGenerator.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/Types.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/Component/Abstract.hpp"
#include "Scenes/Component/AbstractLightEmitter.hpp"
#include "Scenes/Component/PointLight.hpp"
#include "Scenes/Component/SpotLight.hpp"
#include "Scenes/LightSet.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/ComputePipeline.hpp"
#include "Vulkan/DeferredDestructor.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Framebuffer.hpp"
#include "Vulkan/GraphicsPipeline.hpp"
#include "Vulkan/ImageView.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/PipelineLayout.hpp"
#include "Vulkan/RenderPass.hpp"
#include "Vulkan/RenderSubPass.hpp"
#include "Vulkan/ShaderModule.hpp"
#include "Vulkan/ShaderStorageBufferObject.hpp"
#include "Vulkan/Sync/ImageMemoryBarrier.hpp"

/* Forward declarations. */
namespace EmEn
{
	class Settings;
}

namespace EmEn::Graphics
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Vulkan;

	namespace
	{
		/** @brief One light of the resolve buffer (std430, 64 bytes), in the VIEW space of the frame. */
		struct DeferredLightData
		{
			/* xyz = position (view space, metres), w = radius (0 = unbounded). */
			std::array< float, 4 > positionRadius;
			/* rgb = emission chromaticity, a = intensity (candela). */
			std::array< float, 4 > colorIntensity;
			/* xyz = spot direction (view space, normalised), w = type (1 point, 2 spot). */
			std::array< float, 4 > directionType;
			/* x = cos(inner angle), y = cos(outer angle), z = the colour projection's kind (NoProjection...). */
			std::array< float, 4 > cone;
		};

		static_assert(sizeof(DeferredLightData) == 64, "DeferredLightData must be 64 bytes (std430).");

		/** @brief What DeferredLightData::cone[2] holds: how the resolve samples the light's colour projection. */
		constexpr float NoProjection{0.0F};
		constexpr float PictureProjection{1.0F}; /**< A 2D picture at the pixel's projection coordinates (a spot light). */
		constexpr float CubemapProjection{2.0F}; /**< A cubemap along the light → pixel direction (a point light). */

		/** @brief The colour projection of one light of the resolve buffer (std430, 80 bytes), at the light's own index. */
		struct DeferredProjectionData
		{
			/* A picture: the frame's VIEW space → the light's projection coordinates (its published matrix × the inverse
			 * view). A cubemap: the inverse view, whose rotation brings the light → pixel direction back to world space. */
			std::array< float, 16 > viewToProjection;
			/* x = the texture's bindless index (uint bits), y = the boost. */
			std::array< float, 4 > textureBoost;
		};

		static_assert(sizeof(DeferredProjectionData) == 80, "DeferredProjectionData must be 80 bytes (std430).");

		/** @brief Push constants of the resolve and of the tile culling (96 bytes, the GLSL blocks below). */
		struct ResolvePushConstants
		{
			std::array< float, 16 > inverseProjection;
			float inverseExtentX;
			float inverseExtentY;
			uint32_t lightCount;
			/* The tiles per row of the culling grid. */
			uint32_t tileCountX;
			/* 0 = every light in every tile (the per-pixel loop of before, the exactness A/B), else culled. */
			uint32_t tileCullingEnabled;
			/* The view's pre-exposure: the resolve writes radiance into the scene colour like any scene program
			 * (scene colour = nits × E_pre). The tile culling ignores it. */
			float preExposure;
			/* The shadow of the smoke (Graphics::SmokeShadow): one bit per explosion, then the slots of its two textures, the density in the low
			 * half. The tile culling ignores them. */
			uint32_t smokeCasters;
			uint32_t smokeSlots;
		};

		static_assert(sizeof(ResolvePushConstants) == 96, "ResolvePushConstants must be 96 bytes.");

		/** @brief The shared fullscreen triangle (IndirectPostProcessEffect's, same name: one module). */
		constexpr auto FullscreenVertexShader = R"GLSL(
#version 450

layout(location = 0) out vec2 vUV;

void main()
{
	vUV = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
	gl_Position = vec4(vUV * 2.0 - 1.0, 0.0, 1.0);
}
)GLSL";

		/* The forward light pass's BRDF, term for term (Saphir/LightGenerator.PBR.cpp: a generated point-light pass
		 * of a plain metallic-roughness material reads exactly this), fed from the G-buffer. Only the pixels carrying
		 * the deferred-lighting bit are shaded: every other one keeps its forward passes.
		 * In two parts: the functions of a surface which stands for many stand between them (resolveFragmentShader()). */
		constexpr auto ResolveFragmentShaderHead = R"GLSL(
#version 450
#extension GL_EXT_nonuniform_qualifier : require

layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D normalsTex;
layout(set = 0, binding = 1) uniform sampler2D materialPropertiesTex;
layout(set = 0, binding = 2) uniform sampler2D albedoTex;
layout(set = 0, binding = 3) uniform sampler2D depthTex;

struct DeferredLight
{
	vec4 positionRadius;
	vec4 colorIntensity;
	vec4 directionType;
	vec4 cone;
};

layout(std430, set = 0, binding = 4) readonly buffer DeferredLights
{
	DeferredLight lights[];
};

/* One bit per light per tile (TileCullComputeShader). */
layout(std430, set = 0, binding = 5) readonly buffer TileMasks
{
	uint tileMasks[];
};

/* The colour projection of a light (a gobo), at the light's own index: read only when lights[index].cone.z says so. */
struct DeferredProjection
{
	mat4 viewToProjection;
	vec4 textureBoost;
};

layout(std430, set = 0, binding = 6) readonly buffer DeferredProjections
{
	DeferredProjection projections[];
};

/* The bindless tables (BindlessTextureManager): the pictures and the cubemaps the lights project. */
layout(set = 1, binding = 1) uniform sampler2D textures2D[];
layout(set = 1, binding = 2) uniform sampler3D textures3D[];
layout(set = 1, binding = 3) uniform samplerCube texturesCube[];

layout(push_constant) uniform PushConstants
{
	mat4 inverseProjection;
	vec2 inverseExtent;
	uint lightCount;
	uint tileCountX;
	uint tileCullingEnabled;
	float preExposure;
	uint smokeCasters;
	uint smokeSlots;
};

#define TILE_SIZE 16u
#define LIGHT_WORD_COUNT 32u

)GLSL" EMEN_LIGHT_FALLOFF_GLSL EMEN_SMOKE_SHADOW_GLSL("textures3D");

		constexpr auto ResolveFragmentShaderBody = R"GLSL(
vec3 fresnelSchlick (float cosTheta, vec3 F0)
{
	return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

float distributionGGX (vec3 N, vec3 H, float roughness)
{
	float a = roughness * roughness;
	float a2 = a * a;
	float NdotH = max(dot(N, H), 0.0);
	float NdotH2 = NdotH * NdotH;
	float denom = (NdotH2 * (a2 - 1.0) + 1.0);
	return a2 / (3.14159265 * denom * denom);
}

float geometrySchlickGGX (float NdotV, float roughness)
{
	float r = roughness + 1.0;
	float k = (r * r) / 8.0;
	return NdotV / (NdotV * (1.0 - k) + k);
}

void main()
{
	const ivec2 pixel = ivec2(gl_FragCoord.xy);

	/* The deferred-lighting bit: R low nibble, bit 0 (LightGenerator::materialPropertiesExpression()). */
	const vec4 materialProperties = texelFetch(materialPropertiesTex, pixel, 0);
	const uint materialBits = uint(materialProperties.r * 255.0 + 0.5);

	if ( (materialBits & 1u) == 0u )
	{
		discard;
	}

	/* The view-space position, rebuilt with the frame's jittered projection (the one the depth was rasterised with). */
	const float depth = texelFetch(depthTex, pixel, 0).r;
	const vec4 ndc = vec4(gl_FragCoord.xy * inverseExtent * 2.0 - 1.0, depth, 1.0);
	const vec4 viewPosition = inverseProjection * ndc;
	const vec3 P = viewPosition.xyz / viewPosition.w;

	/* The G-buffer normal is ALREADY oriented toward the viewer by the ambient pass, from the GEOMETRIC side
	 * (LightGenerator.PBR.cpp, two-sided lighting). ⚠️ Never re-orient it here from the normal itself: a normal-map
	 * texel leaning away from a grazing view is legitimate on a front face, and turning it over lit the mortar
	 * grooves of Sponza's walls (measured 2026-10-04; docs/caution-points.md § Two-sided normals). */
	const vec4 normalRoughness = texelFetch(normalsTex, pixel, 0);
	const vec3 V = normalize(-P);
	const vec3 N = normalize(normalRoughness.xyz);

	/* normals.a = SAA roughness + round(metalness) * 2 (SceneRendering's G-buffer packing). */
	const float surfaceRoughness = normalRoughness.a >= 1.5 ? normalRoughness.a - 2.0 : normalRoughness.a;

	/* A surface which stands for many (an imposter): the light of all its normals, not of their mean alone. */
	const float normalAgreement = emNormalAgreement(materialProperties);
	const float roughness = normalAgreement < 1.0 ? emSpreadRoughness(surfaceRoughness, normalAgreement) : surfaceRoughness;

	/* albedo.a = the diffuse weight (1 - m)(1 - transmission); an eligible surface does not transmit. */
	const vec4 albedoWeight = texelFetch(albedoTex, pixel, 0);
	const vec3 albedo = albedoWeight.rgb;
	const float metalness = clamp(1.0 - albedoWeight.a, 0.0, 1.0);
	const vec3 F0 = mix(vec3(0.04), albedo, metalness);

	const float NdotV = max(dot(N, V), 0.0);
	const float geometryV = geometrySchlickGGX(NdotV, roughness);

	vec3 radianceSum = vec3(0.0);

	/* The shadow of the smoke is read in world space: the rows of the view's transform back stand beside the boxes. */
	const uvec3 smoke = uvec3(smokeCasters, smokeSlots & 0xFFFFu, smokeSlots >> 16u);
	mat3 worldFromView = mat3(1.0);
	vec3 worldPosition = P;

	if ( smoke.x != 0u )
	{
		const vec4 row0 = texelFetch(textures3D[smoke.z], ivec3(0, )GLSL" EMEN_SMOKE_SHADOW_VIEW_ROW_GLSL R"GLSL(, 0), 0);
		const vec4 row1 = texelFetch(textures3D[smoke.z], ivec3(1, )GLSL" EMEN_SMOKE_SHADOW_VIEW_ROW_GLSL R"GLSL(, 0), 0);
		const vec4 row2 = texelFetch(textures3D[smoke.z], ivec3(2, )GLSL" EMEN_SMOKE_SHADOW_VIEW_ROW_GLSL R"GLSL(, 0), 0);

		worldFromView = transpose(mat3(row0.xyz, row1.xyz, row2.xyz));
		worldPosition = worldFromView * P + vec3(row0.w, row1.w, row2.w);
	}

	/* Only the lights of this pixel's tile, in light order (the bits ascend): the culling pass dropped the others,
	 * those whose reach misses the tile's frustum or its depth range. */
	const uint tileIndex = (uint(pixel.y) / TILE_SIZE) * tileCountX + (uint(pixel.x) / TILE_SIZE);
	const uint wordCount = (lightCount + 31u) / 32u;

	for ( uint word = 0u; word < wordCount; ++word )
	{
		uint bits = tileMasks[tileIndex * LIGHT_WORD_COUNT + word];

		while ( bits != 0u )
		{
			const uint index = word * 32u + uint(findLSB(bits));

			bits &= bits - 1u;

				const vec4 positionRadius = lights[index].positionRadius;
				const vec3 toLight = positionRadius.xyz - P;
				const float distanceSquared = dot(toLight, toLight);
				const float radius = positionRadius.w;

				/* Out of reach: the falloff window is exactly zero there. */
				if ( radius > 0.0 && distanceSquared >= radius * radius )
				{
					continue;
				}

				const float lightDistance = sqrt(distanceSquared);
				const vec3 L = toLight / max(lightDistance, 0.0001);

				float lightFactor = emLightFalloff(lightDistance, radius);

				/* The spot cone, with the forward pass's epsilon guard (a hard-edged spot has inner == outer). */
				if ( lights[index].directionType.w > 1.5 )
				{
					const vec4 cone = lights[index].cone;
					const float theta = dot(-L, lights[index].directionType.xyz);
					const float epsilon = max(cone.x - cone.y, 0.0001);

					lightFactor *= clamp((theta - cone.y) / epsilon, 0.0, 1.0);
				}

				const float meanNormalCosine = dot(N, L);
				const float NdotL = max(meanNormalCosine, 0.0);
				const float diffuseNdotL = normalAgreement < 1.0 ? emSpreadDiffuseCosine(meanNormalCosine, normalAgreement) : NdotL;

				if ( lightFactor <= 0.0 || diffuseNdotL <= 0.0 )
				{
					continue;
				}

				/* Never for a light too weak to be seen. */
				if ( smoke.x != 0u && lightFactor * lights[index].colorIntensity.a * preExposure > )GLSL" EMEN_SMOKE_SHADOW_LEAST_LIGHT_GLSL R"GLSL( )
				{
					lightFactor *= emSmokeShadow(smoke, worldPosition, worldFromView * L, lightDistance);
				}

				const vec3 H = normalize(V + L);

				const float NDF = distributionGGX(N, H, roughness);
				const float G = geometryV * geometrySchlickGGX(NdotL, roughness);
				const vec3 F = fresnelSchlick(max(dot(H, V), 0.0), F0);

				const vec3 specular = (NDF * G * F) / (4.0 * NdotV * NdotL + 0.0001);
				const vec3 kD = (vec3(1.0) - F) * (1.0 - metalness);

				/* The light's colour projection, the forward pass's projectionColor term for term: the picture at the
				 * pixel's projection coordinates (a spot), the cubemap along the light → pixel direction (a point light),
				 * then the boost. The base mip level: this loop has no screen derivative to give. */
				vec3 projectionColor = vec3(1.0);
				const float projectionKind = lights[index].cone.z;

				if ( projectionKind > 0.5 )
				{
					const uint projectionTexture = floatBitsToUint(projections[index].textureBoost.x);
					vec3 picture;

					if ( projectionKind < 1.5 )
					{
						const vec4 coordinates = projections[index].viewToProjection * vec4(P, 1.0);

						picture = textureLod(textures2D[nonuniformEXT(projectionTexture)], coordinates.xy / coordinates.w, 0.0).rgb;
					}
					else
					{
						picture = textureLod(texturesCube[nonuniformEXT(projectionTexture)], mat3(projections[index].viewToProjection) * (-L), 0.0).rgb;
					}

					const float boost = projections[index].textureBoost.y;

					projectionColor = boost > 0.0 ? vec3(1.0) + picture * boost : picture;
				}

				const vec4 colorIntensity = lights[index].colorIntensity;
				const vec3 radiance = colorIntensity.rgb * projectionColor * colorIntensity.a * lightFactor;

				radianceSum += (kD * albedo / 3.14159265 * diffuseNdotL + specular * NdotL) * radiance;
		}
	}

	outColor = vec4(radianceSum * preExposure, 0.0);
}
)GLSL";

		/**
		 * @brief Returns the fragment shader of the resolve, the functions of a surface which stands for many taken where the
		 * forward passes and the resolve of the directional lights take them.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		resolveFragmentShader () noexcept
		{
			std::string source{ResolveFragmentShaderHead};

			for ( const auto & function : Saphir::LightGenerator::normalSpreadFunctions() )
			{
				source += '\n';
				source += function.sourceCode();
			}

			source += "\nfloat emNormalAgreement (vec4 materialProperties)\n{\n\treturn " + Saphir::LightGenerator::unpackedNormalAgreement("materialProperties") + ";\n}\n";
			source += ResolveFragmentShaderBody;

			return source;
		}

		static_assert(DeferredLightResolve::TileSize == 16 && DeferredLightResolve::LightWordCount == 32, "TILE_SIZE / LIGHT_WORD_COUNT are written in the GLSL.");

		/* The tile culling: one 16 × 16 workgroup per tile. Its depth range over the pixels the resolve shades (the
		 * deferred-lighting bit), then every light's sphere against the tile's four side planes and that range, one bit per
		 * light. A tile without such a pixel keeps an empty mask. The planes come from the same JITTERED inverse projection
		 * the resolve rebuilds its positions with; each one passes through two depths of a tile edge, so a perspective or
		 * an orthographic projection both work, and it is oriented by the tile's centre (no handedness assumed). */
		constexpr auto TileCullComputeShader = R"GLSL(
#version 450

layout(local_size_x = 16, local_size_y = 16, local_size_z = 1) in;

layout(set = 0, binding = 1) uniform sampler2D materialPropertiesTex;
layout(set = 0, binding = 3) uniform sampler2D depthTex;

struct DeferredLight
{
	vec4 positionRadius;
	vec4 colorIntensity;
	vec4 directionType;
	vec4 cone;
};

layout(std430, set = 0, binding = 4) readonly buffer DeferredLights
{
	DeferredLight lights[];
};

layout(std430, set = 0, binding = 5) writeonly buffer TileMasks
{
	uint tileMasks[];
};

layout(push_constant) uniform PushConstants
{
	mat4 inverseProjection;
	vec2 inverseExtent;
	uint lightCount;
	uint tileCountX;
	uint tileCullingEnabled;
	uint padding0;
	uint padding1;
	uint padding2;
};

#define TILE_SIZE 16u
#define LIGHT_WORD_COUNT 32u

shared uint sMinZ;
shared uint sMaxZ;
shared uint sHasPixel;
shared uint sMask[LIGHT_WORD_COUNT];

/* A float as an unsigned integer of the same order (negative values included), for the atomic min / max. */
uint orderedFromFloat (float value)
{
	const uint bits = floatBitsToUint(value);

	return (bits & 0x80000000u) != 0u ? ~bits : (bits | 0x80000000u);
}

float floatFromOrdered (uint ordered)
{
	return uintBitsToFloat((ordered & 0x80000000u) != 0u ? (ordered & 0x7FFFFFFFu) : ~ordered);
}

vec3 unproject (vec2 pixelPosition, float ndcDepth)
{
	const vec4 position = inverseProjection * vec4(pixelPosition * inverseExtent * 2.0 - 1.0, ndcDepth, 1.0);

	return position.xyz / position.w;
}

void main()
{
	const uint invocation = gl_LocalInvocationIndex;

	if ( invocation == 0u )
	{
		sMinZ = 0xFFFFFFFFu;
		sMaxZ = 0u;
		sHasPixel = 0u;
	}

	if ( invocation < LIGHT_WORD_COUNT )
	{
		sMask[invocation] = 0u;
	}

	barrier();

	const ivec2 pixel = ivec2(gl_GlobalInvocationID.xy);
	const ivec2 extent = textureSize(depthTex, 0);

	if ( pixel.x < extent.x && pixel.y < extent.y )
	{
		const uint materialBits = uint(texelFetch(materialPropertiesTex, pixel, 0).r * 255.0 + 0.5);

		if ( (materialBits & 1u) != 0u )
		{
			const float viewZ = unproject(vec2(pixel) + 0.5, texelFetch(depthTex, pixel, 0).r).z;

			atomicMin(sMinZ, orderedFromFloat(viewZ));
			atomicMax(sMaxZ, orderedFromFloat(viewZ));
			atomicOr(sHasPixel, 1u);
		}
	}

	barrier();

	if ( sHasPixel != 0u )
	{
		const float minZ = floatFromOrdered(sMinZ);
		const float maxZ = floatFromOrdered(sMaxZ);

		const vec2 tileMin = vec2(gl_WorkGroupID.xy * TILE_SIZE);
		const vec2 tileMax = min(tileMin + float(TILE_SIZE), vec2(extent));
		const vec2 corners[4] = vec2[4](tileMin, vec2(tileMax.x, tileMin.y), tileMax, vec2(tileMin.x, tileMax.y));
		const vec3 center = unproject((tileMin + tileMax) * 0.5, 0.5);

		vec4 planes[4];

		for ( int edge = 0; edge < 4; ++edge )
		{
			const vec3 nearA = unproject(corners[edge], 0.25);
			const vec3 farA = unproject(corners[edge], 0.75);
			const vec3 nearB = unproject(corners[(edge + 1) & 3], 0.25);

			vec3 normal = normalize(cross(farA - nearA, nearB - nearA));

			if ( dot(normal, center - nearA) < 0.0 )
			{
				normal = -normal;
			}

			planes[edge] = vec4(normal, -dot(normal, nearA));
		}

		for ( uint index = invocation; index < lightCount; index += TILE_SIZE * TILE_SIZE )
		{
			const vec4 positionRadius = lights[index].positionRadius;
			const float radius = positionRadius.w;

			/* An unbounded light (radius 0) reaches every tile; culling off, every light does. */
			bool touches = true;

			if ( tileCullingEnabled != 0u && radius > 0.0 )
			{
				touches = positionRadius.z + radius >= minZ && positionRadius.z - radius <= maxZ;

				for ( int edge = 0; edge < 4 && touches; ++edge )
				{
					touches = dot(planes[edge].xyz, positionRadius.xyz) + planes[edge].w >= -radius;
				}
			}

			if ( touches )
			{
				atomicOr(sMask[index >> 5u], 1u << (index & 31u));
			}
		}
	}

	barrier();

	if ( invocation < LIGHT_WORD_COUNT )
	{
		tileMasks[(gl_WorkGroupID.y * tileCountX + gl_WorkGroupID.x) * LIGHT_WORD_COUNT + invocation] = sMask[invocation];
	}
}
)GLSL";

		/**
		 * @brief Writes one light of the snapshot, from its published block, in the frame's view space.
		 * @tparam positionOffset The block offset of the world position.
		 * @tparam colorOffset The block offset of the emission chromaticity.
		 * @tparam intensityOffset The block offset of the intensity.
		 * @tparam radiusOffset The block offset of the radius.
		 * @param block The light's published uniform block (render state slot of the frame).
		 * @param viewMatrix The frame's view matrix.
		 * @param output A reference to the GPU entry.
		 */
		template< size_t positionOffset, size_t colorOffset, size_t intensityOffset, size_t radiusOffset >
		void
		writeCommonTerms (const std::array< float, Scenes::Component::AbstractLightEmitter::MaxUniformBlockElementCount > & block, const Matrix< 4, float > & viewMatrix, DeferredLightData & output) noexcept
		{
			static_assert(positionOffset + 2 < Scenes::Component::AbstractLightEmitter::MaxUniformBlockElementCount && colorOffset + 2 < Scenes::Component::AbstractLightEmitter::MaxUniformBlockElementCount, "Offset out of the published block.");
			static_assert(intensityOffset < Scenes::Component::AbstractLightEmitter::MaxUniformBlockElementCount && radiusOffset < Scenes::Component::AbstractLightEmitter::MaxUniformBlockElementCount, "Offset out of the published block.");

			const Vector< 4, float > worldPosition{block[positionOffset + 0], block[positionOffset + 1], block[positionOffset + 2], 1.0F};
			const auto viewPosition = viewMatrix * worldPosition;

			output.positionRadius[0] = viewPosition[X];
			output.positionRadius[1] = viewPosition[Y];
			output.positionRadius[2] = viewPosition[Z];
			output.positionRadius[3] = block[radiusOffset];
			output.colorIntensity[0] = block[colorOffset + 0];
			output.colorIntensity[1] = block[colorOffset + 1];
			output.colorIntensity[2] = block[colorOffset + 2];
			output.colorIntensity[3] = block[intensityOffset];
		}

		/** @brief The published block of a light (AbstractLightEmitter::publishedBlock()). */
		using PublishedBlock = std::array< float, Scenes::Component::AbstractLightEmitter::MaxUniformBlockElementCount >;

		/** @brief The transforms of the frame. */
		struct FrameTransforms
		{
			Matrix< 4, float > viewFromWorld;
			/* A projected light's matrix is a WORLD one. */
			Matrix< 4, float > worldFromView;
		};

		/**
		 * @brief Writes a spot light of the snapshot, and its colour projection.
		 * @param block The light's published uniform block.
		 * @param transforms The transforms of the frame.
		 * @param entry A reference to the GPU entry of the light.
		 * @param projection A reference to the GPU entry of its projection, left alone when it projects nothing.
		 * @return bool Whether the light projects a texture.
		 */
		[[nodiscard]]
		bool
		writeSpotLight (const PublishedBlock & block, const FrameTransforms & transforms, DeferredLightData & entry, DeferredProjectionData & projection) noexcept
		{
			using Scenes::Component::SpotLight;

			writeCommonTerms< SpotLight::PositionOffset, SpotLight::ColorOffset, SpotLight::IntensityOffset, SpotLight::RadiusOffset >(block, transforms.viewFromWorld, entry);

			/* The direction is a vector: rotated, not translated, then normalised (the view matrix may carry a scale). */
			const Vector< 4, float > worldDirection{block[SpotLight::DirectionOffset + 0], block[SpotLight::DirectionOffset + 1], block[SpotLight::DirectionOffset + 2], 0.0F};
			const auto viewDirection4 = transforms.viewFromWorld * worldDirection;
			auto viewDirection = Vector< 3, float >{viewDirection4[X], viewDirection4[Y], viewDirection4[Z]};
			viewDirection.normalize();

			entry.directionType = {viewDirection[X], viewDirection[Y], viewDirection[Z], 2.0F};
			entry.cone = {block[SpotLight::InnerCosAngleOffset], block[SpotLight::OuterCosAngleOffset], NoProjection, 0.0F};

			/* The colour projection, a picture: the very matrix, index and boost the forward light pass reads in
			 * this published block, the matrix brought to the frame's view space. A texture not registered yet
			 * (still loading) projects nothing, as in the forward pass. */
			if ( std::bit_cast< uint32_t >(block[SpotLight::ColorProjectionIndexOffset]) == Scenes::Component::AbstractLightEmitter::NoColorProjectionTexture )
			{
				return false;
			}

			std::array< float, 16 > lightMatrixData{};
			std::copy_n(std::next(block.cbegin(), SpotLight::LightMatrixOffset), lightMatrixData.size(), lightMatrixData.begin());

			const auto viewToProjection = Matrix< 4, float >{lightMatrixData} * transforms.worldFromView;

			std::copy_n(viewToProjection.data(), projection.viewToProjection.size(), projection.viewToProjection.begin());
			projection.textureBoost = {block[SpotLight::ColorProjectionIndexOffset], block[SpotLight::ColorProjectionBoostOffset], 0.0F, 0.0F};

			entry.cone[2] = PictureProjection;

			return true;
		}

		/**
		 * @brief Writes a point light of the snapshot, and its colour projection.
		 * @param block The light's published uniform block.
		 * @param transforms The transforms of the frame.
		 * @param entry A reference to the GPU entry of the light.
		 * @param projection A reference to the GPU entry of its projection, left alone when it projects nothing.
		 * @return bool Whether the light projects a texture.
		 */
		[[nodiscard]]
		bool
		writePointLight (const PublishedBlock & block, const FrameTransforms & transforms, DeferredLightData & entry, DeferredProjectionData & projection) noexcept
		{
			using Scenes::Component::PointLight;

			writeCommonTerms< PointLight::PositionOffset, PointLight::ColorOffset, PointLight::IntensityOffset, PointLight::RadiusOffset >(block, transforms.viewFromWorld, entry);

			entry.directionType = {0.0F, 0.0F, 0.0F, 1.0F};
			entry.cone = {0.0F, 0.0F, NoProjection, 0.0F};

			/* The colour projection, a still cubemap sampled along the light → pixel direction in WORLD space: the
			 * inverse view brings the view-space direction back (an animated cubemap keeps its forward passes). */
			if ( std::bit_cast< uint32_t >(block[PointLight::ColorProjectionIndexOffset]) == Scenes::Component::AbstractLightEmitter::NoColorProjectionTexture )
			{
				return false;
			}

			std::copy_n(transforms.worldFromView.data(), projection.viewToProjection.size(), projection.viewToProjection.begin());
			projection.textureBoost = {block[PointLight::ColorProjectionIndexOffset], block[PointLight::ColorProjectionBoostOffset], 0.0F, 0.0F};

			entry.cone[2] = CubemapProjection;

			return true;
		}
	}

	DeferredLightResolve::DeferredLightResolve (Renderer & renderer) noexcept
		: m_renderer{renderer}
	{

	}

	DeferredLightResolve::~DeferredLightResolve ()
	{
		this->destroy();
	}

	bool
	DeferredLightResolve::hasGeometryBuffer (const SceneRenderTarget & sceneTarget) noexcept
	{
		return
			sceneTarget.colorImageView() != nullptr &&
			sceneTarget.normalsImageView() != nullptr &&
			sceneTarget.materialPropertiesImageView() != nullptr &&
			sceneTarget.albedoImageView() != nullptr &&
			sceneTarget.depthImageView() != nullptr;
	}

	bool
	DeferredLightResolve::createSharedResources () noexcept
	{
		/* Nearest, clamp-to-edge: every read is a texelFetch() of the pixel itself. */
		m_sampler = m_renderer.getSampler(ClassId, [] (Settings &, VkSamplerCreateInfo & createInfo) {
			createInfo.magFilter = VK_FILTER_NEAREST;
			createInfo.minFilter = VK_FILTER_NEAREST;
			createInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
			createInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			createInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			createInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			createInfo.compareEnable = VK_FALSE;
			createInfo.minLod = 0.0F;
			createInfo.maxLod = 1.0F;
		});

		if ( m_sampler == nullptr )
		{
			Tracer::error(ClassId, "Unable to get the sampler !");

			return false;
		}

		auto & layoutManager = m_renderer.layoutManager();

		m_descriptorSetLayout = layoutManager.getDescriptorSetLayout(ClassId);

		if ( m_descriptorSetLayout == nullptr )
		{
			auto newLayout = layoutManager.prepareNewDescriptorSetLayout(ClassId);
			newLayout->setIdentifier(ClassId, "Resolve", "DescriptorSetLayout");
			/* One set for both passes: the tile culling (compute) reads the material bits, the depth and the lights,
			 * and writes the tile masks the resolve (fragment) reads. */
			newLayout->declareCombinedImageSampler(0, VK_SHADER_STAGE_FRAGMENT_BIT);
			newLayout->declareCombinedImageSampler(1, VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT);
			newLayout->declareCombinedImageSampler(2, VK_SHADER_STAGE_FRAGMENT_BIT);
			newLayout->declareCombinedImageSampler(3, VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT);
			newLayout->declareStorageBuffer(4, VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT);
			newLayout->declareStorageBuffer(5, VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT);
			newLayout->declareStorageBuffer(6, VK_SHADER_STAGE_FRAGMENT_BIT);

			if ( !layoutManager.createDescriptorSetLayout(newLayout) )
			{
				Tracer::error(ClassId, "Unable to create the descriptor set layout !");

				return false;
			}

			m_descriptorSetLayout = layoutManager.getDescriptorSetLayout(ClassId);

			if ( m_descriptorSetLayout == nullptr )
			{
				return false;
			}
		}

		/* One light buffer and one projection buffer per frame in flight: rewritten every frame, never while a frame in flight
		 * reads them (the frame's fence was waited before recording). What a failure further down left behind was never given to
		 * a frame. */
		m_lightBuffers.clear();
		m_projectionBuffers.clear();

		for ( uint32_t frameIndex = 0; frameIndex < m_renderer.framesInFlight(); ++frameIndex )
		{
			auto lightBuffer = std::make_unique< ShaderStorageBufferObject >(m_renderer.device(), static_cast< VkDeviceSize >(MaxLights * sizeof(DeferredLightData)));
			lightBuffer->setIdentifier(ClassId, "Lights", "ShaderStorageBufferObject");

			if ( !lightBuffer->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create a light buffer !");

				return false;
			}

			auto projectionBuffer = std::make_unique< ShaderStorageBufferObject >(m_renderer.device(), static_cast< VkDeviceSize >(MaxLights * sizeof(DeferredProjectionData)));
			projectionBuffer->setIdentifier(ClassId, "Projections", "ShaderStorageBufferObject");

			if ( !projectionBuffer->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create a projection buffer !");

				return false;
			}

			m_projectionBuffers.emplace_back(std::move(projectionBuffer));
			m_lightBuffers.emplace_back(std::move(lightBuffer));
		}

		/* Set 1 = the bindless table (the textures the lights project). A scene renderer always has it. */
		const auto bindlessLayout = m_renderer.bindlessTextureManager().descriptorSetLayout();

		if ( bindlessLayout == nullptr )
		{
			Tracer::error(ClassId, "The bindless texture table has no layout: the lights keep their forward passes !");

			return false;
		}

		StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
		sets.emplace_back(m_descriptorSetLayout);
		sets.emplace_back(bindlessLayout);

		m_pipelineLayout = layoutManager.getPipelineLayout(sets, {
			VkPushConstantRange{
				.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT,
				.offset = 0,
				.size = sizeof(ResolvePushConstants)
			}
		});

		if ( m_pipelineLayout == nullptr )
		{
			Tracer::error(ClassId, "Unable to create the pipeline layout !");

			return false;
		}

		/* The directional lights: the same G-buffer set, the light's own set, the same bindless table. */
		const auto lightLayout = Scenes::LightSet::getDescriptorSetLayout(layoutManager);

		if ( lightLayout == nullptr )
		{
			Tracer::error(ClassId, "Unable to get the descriptor set layout of the lights !");

			return false;
		}

		StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > directionalSets;
		directionalSets.emplace_back(m_descriptorSetLayout);
		directionalSets.emplace_back(lightLayout);
		directionalSets.emplace_back(bindlessLayout);

		m_directionalPipelineLayout = layoutManager.getPipelineLayout(directionalSets, {
			VkPushConstantRange{
				.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
				.offset = 0,
				.size = sizeof(DeferredGeometryGLSL::Constants)
			}
		});

		if ( m_directionalPipelineLayout == nullptr )
		{
			Tracer::error(ClassId, "Unable to create the pipeline layout of the directional lights !");

			return false;
		}

		/* The tile culling: independent of the target's size (the grid is a push constant, the masks a binding). */
		{
			const auto computeModule = m_renderer.shaderManager().getShaderModuleFromSourceCode(m_renderer.device(), "DeferredLightTileCullCS", Saphir::ShaderType::ComputeShader, TileCullComputeShader);

			if ( computeModule == nullptr )
			{
				Tracer::error(ClassId, "Unable to compile the tile culling shader !");

				return false;
			}

			auto cullPipeline = std::make_unique< ComputePipeline >(m_pipelineLayout);
			cullPipeline->setIdentifier(ClassId, "TileCull", "ComputePipeline");
			cullPipeline->setShaderModule(computeModule->handle());

			if ( !cullPipeline->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create the tile culling pipeline !");

				return false;
			}

			m_cullPipeline = std::move(cullPipeline);
		}

		/* MaxLights at most: prepare() never grows it again. */
		m_lights.reserve(MaxLights);

		m_sharedResourcesCreated = true;

		return true;
	}

	bool
	DeferredLightResolve::createDescriptorSets () noexcept
	{
		/* What a failure further down left behind was never given to a frame. */
		m_descriptorSets.clear();

		for ( size_t frameIndex = 0; frameIndex < m_lightBuffers.size(); ++frameIndex )
		{
			auto descriptorSet = std::make_unique< DescriptorSet >(m_renderer.descriptorPool(), m_descriptorSetLayout);
			descriptorSet->setIdentifier(ClassId, "Resolve", "DescriptorSet");

			if ( !descriptorSet->create() )
			{
				Tracer::error(ClassId, "Unable to create a descriptor set !");

				return false;
			}

			if ( !descriptorSet->writeStorageBuffer(4, m_lightBuffers[frameIndex]->getDescriptorInfo(0, static_cast< uint32_t >(MaxLights * sizeof(DeferredLightData)))) )
			{
				Tracer::error(ClassId, "Unable to bind a light buffer !");

				return false;
			}

			if ( !descriptorSet->writeStorageBuffer(6, m_projectionBuffers[frameIndex]->getDescriptorInfo(0, static_cast< uint32_t >(MaxLights * sizeof(DeferredProjectionData)))) )
			{
				Tracer::error(ClassId, "Unable to bind a projection buffer !");

				return false;
			}

			m_descriptorSets.emplace_back(std::move(descriptorSet));
		}

		return true;
	}

	bool
	DeferredLightResolve::createTargetResources (const SceneRenderTarget & sceneTarget) noexcept
	{
		/* The previous target's objects may still be read by a frame in flight. */
		auto & deferredDestructor = m_renderer.deferredDestructor();

		if ( m_pipeline != nullptr )
		{
			deferredDestructor.retireObject(std::move(m_pipeline));
		}

		for ( auto & pipeline : m_directionalPipelines )
		{
			if ( pipeline != nullptr )
			{
				deferredDestructor.retireObject(std::move(pipeline));
			}
		}

		m_directionalPipelineFailures.fill(false);

		if ( m_framebuffer != nullptr )
		{
			deferredDestructor.retireObject(std::move(m_framebuffer));
		}

		if ( m_renderPass != nullptr )
		{
			deferredDestructor.retireObject(std::move(m_renderPass));
		}

		m_targetColorView.reset();

		for ( auto & tileMaskBuffer : m_tileMaskBuffers )
		{
			deferredDestructor.retireObject(std::move(tileMaskBuffer));
		}

		m_tileMaskBuffers.clear();

		/* ⚠️ The sets go with the tile masks they name, never kept for the next target: a frame with a sun and no lamp does not
		 * write that binding, so it bound a set which still named masks released after their delay
		 * (VUID-vkDestroyBuffer-buffer-00922 at a scene switch, 2027-01-01). */
		for ( auto & descriptorSet : m_descriptorSets )
		{
			deferredDestructor.retireObject(std::move(descriptorSet));
		}

		if ( !this->createDescriptorSets() )
		{
			return false;
		}

		/* The scene colour, LOADED and stored back: the resolve ADDS onto what the ambient and the forward light passes
		 * wrote. The reactive mask beside it when the target has one: the directional lights raise it where the caustics of a
		 * sea move over a still surface. Same layouts as the scene target's own passes (COLOR_ATTACHMENT_OPTIMAL on both ends). */
		const auto colorView = sceneTarget.colorImageView();
		const auto reactiveView = sceneTarget.reactiveImageView();

		auto renderPass = std::make_shared< RenderPass >(m_renderer.device(), 0);
		renderPass->setIdentifier(ClassId, "Resolve", "RenderPass");

		RenderSubPass subPass{VK_PIPELINE_BIND_POINT_GRAPHICS, 0};

		const auto addAttachment = [&renderPass, &subPass] (uint32_t index, VkFormat format) {
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = format,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
				.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			});

			subPass.addColorAttachment(index, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		};

		addAttachment(0, sceneTarget.colorFormat());

		if ( reactiveView != nullptr )
		{
			addAttachment(1, sceneTarget.reactiveFormat());
		}

		renderPass->addSubPass(subPass);

		/* The opaque half wrote these images before; the translucent half writes them after. */
		renderPass->addSubPassDependency(VkSubpassDependency{
			.srcSubpass = VK_SUBPASS_EXTERNAL,
			.dstSubpass = 0,
			.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
			.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
			.dependencyFlags = 0
		});

		renderPass->addSubPassDependency(VkSubpassDependency{
			.srcSubpass = 0,
			.dstSubpass = VK_SUBPASS_EXTERNAL,
			.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
			.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
			.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT,
			.dependencyFlags = 0
		});

		if ( !renderPass->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create the render pass !");

			return false;
		}

		const auto & extent = sceneTarget.extent();

		auto framebuffer = std::make_shared< Framebuffer >(renderPass, VkExtent2D{extent.width, extent.height});
		framebuffer->setIdentifier(ClassId, "Resolve", "Framebuffer");
		framebuffer->addAttachment(colorView->handle());

		if ( reactiveView != nullptr )
		{
			framebuffer->addAttachment(reactiveView->handle());
		}

		if ( !framebuffer->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create the framebuffer !");

			return false;
		}

		m_renderPass = std::move(renderPass);
		m_framebuffer = std::move(framebuffer);
		m_targetColorView = colorView;
		m_targetWidth = extent.width;
		m_targetHeight = extent.height;
		m_hasReactiveAttachment = reactiveView != nullptr;

		return true;
	}

	bool
	DeferredLightResolve::createPunctualTargetResources (const SceneRenderTarget & sceneTarget) noexcept
	{
		/* The tile masks, one buffer per frame in flight (written by this frame's culling, read by its resolve), device
		 * local: LightWordCount words per tile. */
		const auto & extent = sceneTarget.extent();

		m_tileCountX = (extent.width + TileSize - 1) / TileSize;
		m_tileCountY = (extent.height + TileSize - 1) / TileSize;

		/* What a failure further down left behind was never given to a frame. */
		m_tileMaskBuffers.clear();

		const auto maskBytes = static_cast< VkDeviceSize >(m_tileCountX) * m_tileCountY * LightWordCount * sizeof(uint32_t);

		for ( uint32_t frameIndex = 0; frameIndex < m_renderer.framesInFlight(); ++frameIndex )
		{
			auto tileMaskBuffer = std::make_unique< ShaderStorageBufferObject >(m_renderer.device(), maskBytes, false);
			tileMaskBuffer->setIdentifier(ClassId, "TileMasks", "ShaderStorageBufferObject");

			if ( !tileMaskBuffer->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create a tile mask buffer !");

				m_tileMaskBuffers.clear();

				return false;
			}

			m_tileMaskBuffers.emplace_back(std::move(tileMaskBuffer));
		}

		m_pipeline = this->createResolvePipeline("Resolve", m_renderer.shaderManager().getShaderModuleFromSourceCode(m_renderer.device(), "DeferredLightResolveFS", Saphir::ShaderType::FragmentShader, resolveFragmentShader()), m_pipelineLayout, false);

		return m_pipeline != nullptr;
	}

	std::shared_ptr< GraphicsPipeline >
	DeferredLightResolve::createResolvePipeline (const char * name, const std::shared_ptr< ShaderModule > & fragmentModule, const std::shared_ptr< PipelineLayout > & pipelineLayout, bool writesReactive) const noexcept
	{
		const auto vertexModule = m_renderer.shaderManager().getShaderModuleFromSourceCode(m_renderer.device(), "FullscreenPostProcessVS", Saphir::ShaderType::VertexShader, FullscreenVertexShader);

		if ( vertexModule == nullptr || fragmentModule == nullptr )
		{
			TraceError{ClassId} << "Unable to compile the shaders of the pipeline '" << name << "' !";

			return nullptr;
		}

		auto pipeline = std::make_shared< GraphicsPipeline >(m_renderer.device());
		pipeline->setIdentifier(ClassId, name, "GraphicsPipeline");

		StaticVector< std::shared_ptr< ShaderModule >, 5 > shaderModules;
		shaderModules.emplace_back(vertexModule);
		shaderModules.emplace_back(fragmentModule);

		if ( !pipeline->configureShaderStages(shaderModules) || !pipeline->configureEmptyVertexInputState() || !pipeline->configureInputAssemblyState(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST) )
		{
			return nullptr;
		}

		StaticVector< VkDynamicState, 16 > dynamicStates;
		dynamicStates.emplace_back(VK_DYNAMIC_STATE_VIEWPORT);
		dynamicStates.emplace_back(VK_DYNAMIC_STATE_SCISSOR);

		if ( !pipeline->configureDynamicStates(dynamicStates) || !pipeline->configureViewportState(m_targetWidth, m_targetHeight) )
		{
			return nullptr;
		}

		VkPipelineRasterizationStateCreateInfo rasterization{};
		rasterization.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
		rasterization.rasterizerDiscardEnable = VK_FALSE;
		rasterization.polygonMode = VK_POLYGON_MODE_FILL;
		rasterization.cullMode = VK_CULL_MODE_NONE;
		rasterization.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
		rasterization.depthBiasEnable = VK_FALSE;
		rasterization.lineWidth = 1.0F;

		if ( !pipeline->configureRasterizationState(rasterization) || !pipeline->configureMultisampleState(1) )
		{
			return nullptr;
		}

		VkPipelineDepthStencilStateCreateInfo depthStencil{};
		depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
		depthStencil.depthTestEnable = VK_FALSE;
		depthStencil.depthWriteEnable = VK_FALSE;
		depthStencil.stencilTestEnable = VK_FALSE;

		if ( !pipeline->configureDepthStencilState(depthStencil) )
		{
			return nullptr;
		}

		/* Additive over the scene colour, RGB only: the alpha keeps what the ambient pass wrote (an opaque forward light
		 * pass rewrites the same albedo alpha, so leaving it is the identical result). */
		StaticVector< VkPipelineColorBlendAttachmentState, 8 > attachments;
		attachments.emplace_back(VkPipelineColorBlendAttachmentState{
			.blendEnable = VK_TRUE,
			.srcColorBlendFactor = VK_BLEND_FACTOR_ONE,
			.dstColorBlendFactor = VK_BLEND_FACTOR_ONE,
			.colorBlendOp = VK_BLEND_OP_ADD,
			.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
			.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
			.alphaBlendOp = VK_BLEND_OP_ADD,
			.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT
		});

		/* The reactive mask: the highest request wins, as in the forward passes (Saphir::Generator::SceneRendering). A pass which
		 * asks nothing leaves it alone. */
		if ( m_hasReactiveAttachment )
		{
			attachments.emplace_back(VkPipelineColorBlendAttachmentState{
				.blendEnable = writesReactive ? VK_TRUE : VK_FALSE,
				.srcColorBlendFactor = VK_BLEND_FACTOR_ONE,
				.dstColorBlendFactor = VK_BLEND_FACTOR_ONE,
				.colorBlendOp = VK_BLEND_OP_MAX,
				.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
				.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
				.alphaBlendOp = VK_BLEND_OP_MAX,
				.colorWriteMask = writesReactive ? static_cast< VkColorComponentFlags >(VK_COLOR_COMPONENT_R_BIT) : 0U
			});
		}

		VkPipelineColorBlendStateCreateInfo colorBlend{};
		colorBlend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
		colorBlend.logicOpEnable = VK_FALSE;

		if ( !pipeline->configureColorBlendState(attachments, colorBlend) || !pipeline->finalize(m_renderPass, pipelineLayout, false, false) )
		{
			TraceError{ClassId} << "Unable to create the pipeline '" << name << "' !";

			return nullptr;
		}

		return pipeline;
	}

	bool
	DeferredLightResolve::prepare (const SceneRenderTarget & sceneTarget, const Scenes::LightSet & lightSet, uint32_t readStateIndex, const ViewMatricesInterface & viewMatrices, const Request & request) noexcept
	{
		m_lights.clear();
		m_invisibleLights.clear();
		m_candidates.clear();
		m_directionalCandidates.clear();
		m_directionalLights.clear();
		m_statisticDirectional.store(0, std::memory_order_relaxed);

		if ( !hasGeometryBuffer(sceneTarget) )
		{
			return false;
		}

		/* Every resource is made HERE, before the scene skips a single forward pass: once the snapshot is handed to
		 * Scene::renderOpaque(), record() must not be able to fail. */
		if ( !m_sharedResourcesCreated && !this->createSharedResources() )
		{
			return false;
		}

		/* The resolve's shaders read the bindless table (the textures the lights project, the clouds, the sea, the smoke):
		 * without the table's set this frame, every light keeps its forward passes. */
		if ( m_renderer.bindlessTextureManager().descriptorSet() == nullptr )
		{
			return false;
		}

		if ( request.punctualLights && !this->selectPunctualLights(lightSet, readStateIndex, viewMatrices, request.shadowMaps) )
		{
			m_lights.clear();
		}

		if ( request.directionalLights )
		{
			this->selectDirectionalLights(lightSet, readStateIndex, viewMatrices, request.shadowMaps);
		}

		if ( m_lights.empty() && m_directionalCandidates.empty() )
		{
			return false;
		}

		if ( (m_renderPass == nullptr || m_targetColorView.lock() != sceneTarget.colorImageView()) && !this->createTargetResources(sceneTarget) )
		{
			m_lights.clear();
			m_directionalCandidates.clear();

			return false;
		}

		/* The pipelines only for a frame that has something to resolve (a scene without lamp never compiles theirs). */
		if ( !m_lights.empty() && m_pipeline == nullptr && !this->createPunctualTargetResources(sceneTarget) )
		{
			m_lights.clear();
		}

		std::ranges::sort(m_lights);

		this->prepareDirectionalPipelines();

		return !m_lights.empty() || !m_directionalLights.empty();
	}

	struct DeferredLightResolve::PunctualSorting
	{
		const Frustum * frustum{nullptr};
		Vector< 3, float > viewPosition;
		uint32_t readStateIndex{0};
		/** @brief The rank of the next light the resolve can shade in the light set's walk. */
		uint32_t order{0};
		uint32_t invisible{0};
		uint32_t distant{0};
		/** @brief The distant lights which the resolve cannot shade. */
		uint32_t distantForward{0};
	};

	struct DeferredLightResolve::PunctualPlacement
	{
		Vector< 3, float > position;
		/** @brief 0 = unbounded. */
		float radius{0.0F};
		bool isSpot{false};
	};

	void
	DeferredLightResolve::sortResolvableLight (const Scenes::Component::AbstractLightEmitter & light, const PunctualPlacement & placement, PunctualSorting & sorting) noexcept
	{
		const auto & drawDistance = light.publishedDrawDistance(sorting.readStateIndex);
		const auto distance = (placement.position - sorting.viewPosition).length();
		const auto order = sorting.order++;

		if ( drawDistance.distance > 0.0F && distance >= drawDistance.distance )
		{
			m_invisibleLights.emplace_back(&light);

			++sorting.distant;

			return;
		}

		if ( placement.radius > 0.0F && !sorting.frustum->isSeeing(Space3D::Sphere< float >{placement.radius, placement.position}) )
		{
			m_invisibleLights.emplace_back(&light);

			++sorting.invisible;

			return;
		}

		const auto fadeStart = drawDistance.distance - drawDistance.fadeRange;

		m_candidates.emplace_back(Candidate{
			.light = &light,
			.rank = placement.radius > 0.0F ? std::max(0.0F, distance - placement.radius) : distance,
			.fade = drawDistance.fadeRange > 0.0F && distance > fadeStart ? (drawDistance.distance - distance) / drawDistance.fadeRange : 1.0F,
			.order = order,
			.isSpot = placement.isSpot
		});
	}

	void
	DeferredLightResolve::sortForwardLight (const Scenes::Component::AbstractLightEmitter & light, const PunctualPlacement & placement, PunctualSorting & sorting) noexcept
	{
		const auto & drawDistance = light.publishedDrawDistance(sorting.readStateIndex);

		if ( drawDistance.distance > 0.0F && light.publishedEnabled(sorting.readStateIndex) && (placement.position - sorting.viewPosition).length() >= drawDistance.distance )
		{
			m_invisibleLights.emplace_back(&light);

			++sorting.distantForward;
		}
	}

	void
	DeferredLightResolve::keepClosestCandidates () noexcept
	{
		if ( m_candidates.size() <= MaxLights )
		{
			return;
		}

		/* Ties by walk order: the same frame state always selects the same lights. */
		const auto closerFirst = [] (const Candidate & lhs, const Candidate & rhs) noexcept {
			return lhs.rank < rhs.rank || (!(rhs.rank < lhs.rank) && lhs.order < rhs.order);
		};

		const auto keptEnd = m_candidates.begin() + static_cast< std::ptrdiff_t >(MaxLights);

		std::ranges::nth_element(m_candidates, keptEnd, closerFirst);

		/* The others are DROPPED (owner, 2026-10-28): skipped like the invisible ones. They used to go to the forward passes, which
		 * re-draw the geometry once per light — 4640 of them took 461 ms of a city's scene pass. */
		for ( auto dropped = keptEnd; dropped != m_candidates.end(); ++dropped )
		{
			m_invisibleLights.emplace_back(dropped->light);
		}

		m_candidates.erase(keptEnd, m_candidates.end());

		/* Back in walk order: a scene under the limit fills the buffer exactly as one without a limit. */
		std::ranges::sort(m_candidates, {}, &Candidate::order);
	}

	void
	DeferredLightResolve::answerSelectionRequest (size_t visibleCount) noexcept
	{
		/* Copied only when asked: a frame nobody asks about pays nothing. */
		if ( !m_selectionRequested.exchange(false, std::memory_order_acq_rel) )
		{
			return;
		}

		const Base::MutexLock selectionLock{m_selectionAccess};

		m_selection.frameSerial = m_renderer.renderedFrameSerial();
		m_selection.visible = static_cast< uint32_t >(visibleCount);
		m_selection.lights.clear();
		m_selection.lights.reserve(m_candidates.size());

		/* The names never change (NameableTrait). */
		for ( const auto & candidate : m_candidates )
		{
			const auto & entity = candidate.light->parentEntity();

			m_selection.lights.emplace_back(SelectedLight{
				.entityName = entity.name(),
				.componentName = candidate.light->name(),
				.entityCreationNumber = entity.creationNumber(),
				.linkOrdinal = candidate.light->linkOrdinal(),
				.isSpot = candidate.isSpot
			});
		}
	}

	bool
	DeferredLightResolve::selectPunctualLights (const Scenes::LightSet & lightSet, uint32_t readStateIndex, const ViewMatricesInterface & viewMatrices, bool shadowMapsEnabled) noexcept
	{
		const auto & lightBuffer = *m_lightBuffers[m_renderer.currentFrameIndex() % m_lightBuffers.size()];
		const auto & projectionBuffer = *m_projectionBuffers[m_renderer.currentFrameIndex() % m_projectionBuffers.size()];
		auto * gpuData = lightBuffer.mapMemoryAs< DeferredLightData >();

		if ( gpuData == nullptr )
		{
			Tracer::error(ClassId, "Unable to map the light buffer !");

			return false;
		}

		auto * projectionData = projectionBuffer.mapMemoryAs< DeferredProjectionData >();

		if ( projectionData == nullptr )
		{
			Tracer::error(ClassId, "Unable to map the projection buffer !");

			lightBuffer.unmapMemory();

			return false;
		}

		/* One projection entry per light slot: at most MaxLights lights are written below. */
		const std::span< DeferredProjectionData > projections{projectionData, MaxLights};

		const auto & viewMatrix = viewMatrices.viewMatrix(readStateIndex, false, 0);
		const FrameTransforms transforms{.viewFromWorld = viewMatrix, .worldFromView = viewMatrix.inverse()};

		PunctualSorting sorting{.frustum = &viewMatrices.frustum(readStateIndex, 0), .viewPosition = viewMatrices.position(readStateIndex), .readStateIndex = readStateIndex};

		size_t visibleCount = 0;
		/* The projection entries written this frame, for the memory ledger (one per projecting light). */
		size_t projectionCount = 0;

		{
			/* The light set holds the lights until the snapshot is written. */
			const Base::MutexLock lock{lightSet.mutex()};

			using Scenes::Component::PointLight;
			using Scenes::Component::SpotLight;

			/* 1. Every lamp is sorted from its published block, the frame's render state. */
			for ( const auto & light : lightSet.pointLights() )
			{
				const auto & block = light->publishedBlock(readStateIndex);
				const PunctualPlacement placement{.position = {block[PointLight::PositionOffset + 0], block[PointLight::PositionOffset + 1], block[PointLight::PositionOffset + 2]}, .radius = block[PointLight::RadiusOffset], .isSpot = false};

				/* A point light's projection is resolved when it is a STILL cubemap: an animated one is a frame of a cubemap
				 * array, a table the resolve does not read (it keeps its forward passes). */
				const auto projectionResolved = std::bit_cast< uint32_t >(block[PointLight::ColorProjectionFrameIndexOffset]) == Scenes::Component::AbstractLightEmitter::NoColorProjectionTexture;

				if ( Scenes::LightSet::isDeferredPunctualLight(*light, readStateIndex, shadowMapsEnabled, projectionResolved) )
				{
					this->sortResolvableLight(*light, placement, sorting);
				}
				else
				{
					this->sortForwardLight(*light, placement, sorting);
				}
			}

			for ( const auto & light : lightSet.spotLights() )
			{
				const auto & block = light->publishedBlock(readStateIndex);
				const PunctualPlacement placement{.position = {block[SpotLight::PositionOffset + 0], block[SpotLight::PositionOffset + 1], block[SpotLight::PositionOffset + 2]}, .radius = block[SpotLight::RadiusOffset], .isSpot = true};

				/* A spot's projection is a picture: always resolved. */
				if ( Scenes::LightSet::isDeferredPunctualLight(*light, readStateIndex, shadowMapsEnabled, true) )
				{
					this->sortResolvableLight(*light, placement, sorting);
				}
				else
				{
					this->sortForwardLight(*light, placement, sorting);
				}
			}

			visibleCount = m_candidates.size();

			/* 2. The budget, then the console's readout, in the buffer order step 3 writes. */
			this->keepClosestCandidates();
			this->answerSelectionRequest(visibleCount);

			/* 3. The snapshot and the buffer, in the SAME order; the snapshot is then sorted for the forward skip's
			 * lookup (the buffer order is free, the lookup only asks "is this light in it"). At most MaxLights
			 * candidates remain: every emplace_back() below is within capacity. */
			for ( const auto & candidate : m_candidates )
			{
				const auto & block = candidate.light->publishedBlock(readStateIndex);
				auto & entry = gpuData[m_lights.size()];
				auto & projection = *std::next(projections.begin(), static_cast< std::ptrdiff_t >(m_lights.size()));

				if ( candidate.isSpot ? writeSpotLight(block, transforms, entry, projection) : writePointLight(block, transforms, entry, projection) )
				{
					++projectionCount;
				}

				/* The fade before the draw distance (1 elsewhere). */
				entry.colorIntensity[3] *= candidate.fade;

				m_lights.emplace_back(candidate.light);
			}
		}

		std::ranges::sort(m_invisibleLights);

		const auto droppedCount = static_cast< uint32_t >(visibleCount - m_lights.size());

		m_statisticEligible.store(static_cast< uint32_t >(visibleCount) + sorting.invisible + sorting.distant, std::memory_order_relaxed);
		m_statisticInvisible.store(sorting.invisible, std::memory_order_relaxed);
		m_statisticDistant.store(sorting.distant + sorting.distantForward, std::memory_order_relaxed);
		m_statisticResolved.store(static_cast< uint32_t >(m_lights.size()), std::memory_order_relaxed);
		m_statisticDropped.store(droppedCount, std::memory_order_relaxed);

		/* Never a silent drop: said once each time the budget starts overflowing (render thread only). */
		if ( droppedCount > 0 && !m_overflowReported )
		{
			TraceWarning{ClassId} << visibleCount << " visible lights for a budget of " << MaxLights << ": the " << droppedCount << " farthest are not drawn. Give the lamps a draw distance (AbstractLightEmitter::setDrawDistance()).";
		}

		m_overflowReported = droppedCount > 0;

		projectionBuffer.unmapMemory();
		lightBuffer.unmapMemory();

		projectionBuffer.noteHostWritten(static_cast< VkDeviceSize >(projectionCount * sizeof(DeferredProjectionData)));
		lightBuffer.noteHostWritten(static_cast< VkDeviceSize >(m_lights.size() * sizeof(DeferredLightData)));

		return true;
	}

	bool
	DeferredLightResolve::record (const CommandBuffer & commandBuffer, const SceneRenderTarget & sceneTarget, uint32_t readStateIndex, const ViewMatricesInterface & viewMatrices, const SmokeShadow & smokeShadow) noexcept
	{
		/* prepare() made every resource for this target; a mismatch here is a call-order defect. */
		if ( (m_lights.empty() && m_directionalLights.empty()) || m_renderPass == nullptr || m_targetColorView.lock() != sceneTarget.colorImageView() )
		{
			return false;
		}

		const bool hasPunctualLights = !m_lights.empty() && m_pipeline != nullptr && m_cullPipeline != nullptr && !m_tileMaskBuffers.empty();

		const auto & normalsImage = *sceneTarget.normalsImage();
		const auto & materialPropertiesImage = *sceneTarget.materialPropertiesImage();
		const auto & albedoImage = *sceneTarget.albedoImage();
		const auto & depthImage = *sceneTarget.depthStencilImage();

		/* The bindless table the resolve's shader reads: prepare() checked it for this frame. */
		const auto * bindlessSet = m_renderer.bindlessTextureManager().descriptorSet();

		if ( bindlessSet == nullptr )
		{
			return false;
		}

		const auto frameSlot = m_renderer.currentFrameIndex();
		const auto & descriptorSet = *m_descriptorSets[frameSlot % m_descriptorSets.size()];

		if ( hasPunctualLights )
		{
			const auto & tileMaskBuffer = *m_tileMaskBuffers[frameSlot % m_tileMaskBuffers.size()];
			const auto maskBytes = static_cast< uint32_t >(static_cast< VkDeviceSize >(m_tileCountX) * m_tileCountY * LightWordCount * sizeof(uint32_t));

			static_cast< void >(descriptorSet.writeStorageBuffer(5, tileMaskBuffer.getDescriptorInfo(0, maskBytes)));
		}

		static_cast< void >(descriptorSet.writeCombinedImageSampler(0, *sceneTarget.normalsImageView(), *m_sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
		static_cast< void >(descriptorSet.writeCombinedImageSampler(1, *sceneTarget.materialPropertiesImageView(), *m_sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
		static_cast< void >(descriptorSet.writeCombinedImageSampler(2, *sceneTarget.albedoImageView(), *m_sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
		static_cast< void >(descriptorSet.writeCombinedImageSampler(3, *sceneTarget.depthImageView(), *m_sampler, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL));

		/* G-buffer: attachments → read-only, in one batch. */
		{
			const std::array< VkImageMemoryBarrier, 4 > barriers{
				Sync::ImageMemoryBarrier{normalsImage, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}.get(),
				Sync::ImageMemoryBarrier{materialPropertiesImage, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}.get(),
				Sync::ImageMemoryBarrier{albedoImage, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}.get(),
				Sync::ImageMemoryBarrier{depthImage, VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_DEPTH_BIT}.get()
			};

			commandBuffer.pipelineBarrier(barriers, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
		}

		const auto & extent = sceneTarget.extent();
		const auto inverseProjection = viewMatrices.projectionMatrix(readStateIndex).inverse();

		ResolvePushConstants pushConstants{};
		std::copy_n(inverseProjection.data(), pushConstants.inverseProjection.size(), pushConstants.inverseProjection.begin());
		pushConstants.inverseExtentX = 1.0F / static_cast< float >(extent.width);
		pushConstants.inverseExtentY = 1.0F / static_cast< float >(extent.height);
		pushConstants.lightCount = static_cast< uint32_t >(m_lights.size());
		pushConstants.tileCountX = m_tileCountX;
		pushConstants.tileCullingEnabled = m_tileCullingEnabled.load(std::memory_order_relaxed) ? 1U : 0U;
		pushConstants.preExposure = viewMatrices.preExposure();
		pushConstants.smokeCasters = smokeShadow.casters;
		pushConstants.smokeSlots = smokeShadow.densitySlot | (smokeShadow.boxesSlot << 16U);

		if ( hasPunctualLights )
		{
			/* The tile culling: one workgroup per tile; then its masks to the resolve's fragment reads. The previous frame
			 * that used this slot's masks was fenced before recording. */
			commandBuffer.bind(*m_cullPipeline);
			commandBuffer.bind(descriptorSet, *m_pipelineLayout, VK_PIPELINE_BIND_POINT_COMPUTE, 0);
			vkCmdPushConstants(commandBuffer.handle(), m_pipelineLayout->handle(), VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(pushConstants), &pushConstants);
			commandBuffer.dispatch(m_tileCountX, m_tileCountY, 1);

			{
				const std::array< VkMemoryBarrier, 1 > maskBarrier{
					VkMemoryBarrier{
						.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
						.pNext = nullptr,
						.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
						.dstAccessMask = VK_ACCESS_SHADER_READ_BIT
					}
				};

				commandBuffer.pipelineBarrier(maskBarrier, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
			}
		}

		/* Every attachment is loaded: the values are not read, but one is owed per attachment. */
		const std::array< VkClearValue, 2 > clearValues{};

		commandBuffer.beginRenderPass(*m_framebuffer, sceneTarget.renderArea(), std::span< const VkClearValue >{clearValues.data(), m_hasReactiveAttachment ? size_t{2} : size_t{1}}, VK_SUBPASS_CONTENTS_INLINE);

		const VkViewport viewport{
			.x = 0.0F,
			.y = 0.0F,
			.width = static_cast< float >(extent.width),
			.height = static_cast< float >(extent.height),
			.minDepth = 0.0F,
			.maxDepth = 1.0F
		};
		vkCmdSetViewport(commandBuffer.handle(), 0, 1, &viewport);

		const VkRect2D scissor = sceneTarget.renderArea();
		vkCmdSetScissor(commandBuffer.handle(), 0, 1, &scissor);

		if ( hasPunctualLights )
		{
			commandBuffer.bind(*m_pipeline);
			vkCmdPushConstants(commandBuffer.handle(), m_pipelineLayout->handle(), VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(pushConstants), &pushConstants);
			commandBuffer.bind(descriptorSet, *m_pipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS, 0);
			commandBuffer.bind(*bindlessSet, *m_pipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS, 1);
			commandBuffer.draw(3, 1);
		}

		this->recordDirectionalLights(commandBuffer, descriptorSet, *bindlessSet, sceneTarget, viewMatrices, smokeShadow);

		commandBuffer.endRenderPass();

		/* G-buffer: read-only → attachments, for the translucent half (LOAD), in one batch. The resume pass carries no
		 * subpass dependency (it must stay render-pass compatible with the CLEAR pass), so the global memory barrier also
		 * publishes what this barrier batch does not transition — the colour, the velocity, the reactive mask written by
		 * the opaque half and the resolve — to the attachment reads and writes of the translucent half. */
		{
			const std::array< VkMemoryBarrier, 1 > memoryBarriers{
				VkMemoryBarrier{
					.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
					.pNext = nullptr,
					.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
					.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT
				}
			};

			const std::array< VkImageMemoryBarrier, 4 > barriers{
				Sync::ImageMemoryBarrier{normalsImage, VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}.get(),
				Sync::ImageMemoryBarrier{materialPropertiesImage, VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}.get(),
				Sync::ImageMemoryBarrier{albedoImage, VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}.get(),
				Sync::ImageMemoryBarrier{depthImage, VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_ASPECT_DEPTH_BIT}.get()
			};

			commandBuffer.pipelineBarrier(memoryBarriers, {}, barriers, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT);
		}

		return true;
	}

	void
	DeferredLightResolve::destroy () noexcept
	{
		m_lights.clear();
		m_invisibleLights.clear();
		m_candidates.clear();
		m_directionalCandidates.clear();
		m_directionalLights.clear();
		m_directionalGeometry.reset();
		m_pipeline.reset();
		m_directionalPipelines = {};
		m_directionalPipelineFailures.fill(false);
		m_directionalPipelineLayout.reset();
		m_framebuffer.reset();
		m_renderPass.reset();
		m_targetColorView.reset();
		m_cullPipeline.reset();
		m_tileMaskBuffers.clear();
		m_tileCountX = 0;
		m_tileCountY = 0;
		m_pipelineLayout.reset();
		m_descriptorSets.clear();
		m_lightBuffers.clear();
		m_projectionBuffers.clear();
		m_descriptorSetLayout.reset();
		m_sampler.reset();

		m_sharedResourcesCreated = false;
	}

	DeferredLightResolve::Selection
	DeferredLightResolve::requestSelection () noexcept
	{
		Selection selection;

		{
			const Base::MutexLock lock{m_selectionAccess};

			selection = m_selection;
		}

		m_selectionRequested.store(true, std::memory_order_release);

		return selection;
	}
}
