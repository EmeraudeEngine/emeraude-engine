/*
 * src/Graphics/Effects/Atmosphere/SmokeLightGrid.cpp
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

#include "SmokeLightGrid.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <ranges>
#include <set>
#include <string_view>
#include <type_traits>
#include <utility>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/Effects/Shared/BlastFieldGLSL.hpp"
#include "Graphics/Effects/Shared/LightFalloffGLSL.hpp"
#include "Graphics/Renderer.hpp"
#include "Math/Base.hpp"
#include "Mutex.hpp"
#include "PrimaryServices.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/Types.hpp"
#include "Scenes/Component/Abstract.hpp"
#include "Scenes/Component/AbstractLightEmitter.hpp"
#include "Scenes/Component/PointLight.hpp"
#include "Scenes/Component/SpotLight.hpp"
#include "Scenes/LightSet.hpp"
#include "Tracer.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/ComputePipeline.hpp"
#include "Vulkan/DescriptorPool.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/PipelineLayout.hpp"
#include "Vulkan/ShaderModule.hpp"
#include "Vulkan/Sync/GlobalMemoryBarrier.hpp"
#include "Vulkan/Sync/ImageMemoryBarrier.hpp"
#include "Vulkan/UniformBufferObject.hpp"

namespace
{
	using namespace EmEn;
	using Graphics::Effects::Atmosphere::SmokeLightGrid;

	constexpr auto TracerTag{SmokeLightGrid::ClassId};

	/* The bindings of the shaders, after those the caller names (SmokeLightGrid::NoiseBinding to FrameBinding). */
	constexpr uint32_t LampsBinding{3};
	constexpr uint32_t MediumImageBinding{4};
	constexpr uint32_t FireImageBinding{5};
	constexpr uint32_t LightImageBinding{6};
	constexpr uint32_t OpeningsImageBinding{7};
	constexpr uint32_t MediumBinding{8};
	constexpr uint32_t FireBinding{9};

	/** @brief How many cells a side a group of a shader works on. ⚠️ Mirrored in BatchGLSL. */
	constexpr uint32_t GroupSize{4};

	/** @brief The size of a lamp whose source is not known, in metres: a bulb in its lantern. */
	constexpr float LeastLampRadius{0.2F};

	/** @brief What a dispatch reads: the explosions of the group. */
	struct BatchConstants
	{
		/** @brief Their index in the frame. */
		std::array< int32_t, SmokeLightGrid::BatchSize > volumes{};
		/** @brief How many points a ray toward a lamp reads. */
		int32_t stepCount{0};
	};

	static_assert(sizeof(BatchConstants) == 36, "BatchConstants must match the GLSL push constant block !");
	static_assert(SmokeLightGrid::BatchSize == 8, "The GLSL block holds two ivec4 !");
	static_assert(SmokeLightGrid::MediumSize % GroupSize == 0 && SmokeLightGrid::LightSize % GroupSize == 0 && SmokeLightGrid::FireSize == GroupSize, "The grids are filled group by group !");

	/** @brief What every shader begins with, after the sizes of the grids. */
	constexpr auto BatchGLSL = R"GLSL(
layout(local_size_x = 4, local_size_y = 4, local_size_z = 4) in;

layout(push_constant) uniform EmSmokeBatch
{
	ivec4 volumes[2];	/* The explosions, by index in the frame. */
	int stepCount;		/* How many points a ray toward a lamp reads. */
} emBatch;

/* The half extents of the box of a volume, in metres. */
vec3
halfExtentsOf (EmCloud volume)
{
	return vec3(volume.axisX.w, volume.axisY.w, volume.axisZ.w);
}
)GLSL";

	/** @brief 1. What stops the light, and what the fire gives, at every cell. */
	constexpr auto MediumShaderMain = R"GLSL(
layout(set = 0, binding = EMEN_SMOKE_MEDIUM_IMAGE_BINDING, rgba16f) uniform writeonly image3D emMediumImage;

void
main ()
{
	ivec3 texel = ivec3(gl_GlobalInvocationID);
	int slot = texel.x / EmMediumCells;
	int volumeIndex = emBatch.volumes[slot >> 2][slot & 3];
	EmCloud volume = emFrame.clouds[MaxClouds + volumeIndex];
	EmBlast blast = emFrame.blasts[volumeIndex];
	vec3 cellSize = 2.0 * halfExtentsOf(volume) / float(EmMediumCells);
	vec3 box = (vec3(texel - ivec3(slot * EmMediumCells, 0, 0)) + 0.5) * (2.0 / float(EmMediumCells)) - 1.0;
	float empty;

	/* A point stands for the whole cell: the billows it cannot hold are already averaged in the noise. */
	EmBlastSample soot = emBlastField(volume, blast, box, max(cellSize.x, max(cellSize.y, cellSize.z)), empty);
	vec3 glow = vec3(0.0);

	if ( soot.density > 0.0 )
	{
		glow = min(soot.density * smoothstep(0.0, 0.1, soot.heat) * combustionGlow(volume, soot.heat), vec3(EmLargestLight));
	}

	imageStore(emMediumImage, texel, vec4(glow, soot.density * volume.centerAndExtinction.w + soot.dust * blast.ring.w));
}
)GLSL";

	/** @brief 2. The fire, gathered in a few sources: each one where the light of its cells is, and as large. */
	constexpr auto FireShaderMain = R"GLSL(
layout(set = 0, binding = EMEN_SMOKE_MEDIUM_BINDING) uniform sampler3D emMediumTex;
layout(set = 0, binding = EMEN_SMOKE_FIRE_IMAGE_BINDING, rgba16f) uniform writeonly image3D emFireImage;

void
main ()
{
	const int side = EmMediumCells / EmFireCells;

	ivec3 texel = ivec3(gl_GlobalInvocationID);
	int slot = texel.x / EmFireCells;
	vec3 halfExtents = halfExtentsOf(emFrame.clouds[MaxClouds + emBatch.volumes[slot >> 2][slot & 3]]);
	ivec3 first = ivec3(texel.x - slot * EmFireCells, texel.yz) * side;

	vec3 light = vec3(0.0);
	vec3 place = vec3(0.0);
	float farness = 0.0;
	float weightSum = 0.0;

	for ( int index = 0; index < side * side * side; ++index )
	{
		ivec3 cell = first + ivec3(index % side, (index / side) % side, index / (side * side));
		vec3 glow = texelFetch(emMediumTex, cell + ivec3(slot * EmMediumCells, 0, 0), 0).rgb;
		float weight = dot(glow, vec3(0.2126, 0.7152, 0.0722));
		vec3 metres = ((vec3(cell) + 0.5) * (2.0 / float(EmMediumCells)) - 1.0) * halfExtents;

		light += glow;
		place += weight * metres;
		farness += weight * dot(metres, metres);
		weightSum += weight;
	}

	if ( weightSum > 0.0 )
	{
		place /= weightSum;
		farness = max(farness / weightSum - dot(place, place), 0.0);
	}

	/* The light: a mean, whose sum could pass what a 16-bit float holds. */
	imageStore(emFireImage, texel, vec4(light / float(side * side * side), 0.0));
	imageStore(emFireImage, texel + ivec3(0, 0, EmFireCells), vec4(place / halfExtents, farness));
}
)GLSL";

	/** @brief 3. The light at every cell. */
	constexpr auto LightShaderMain = R"GLSL(
layout(set = 0, binding = EMEN_SMOKE_MEDIUM_BINDING) uniform sampler3D emMediumTex;
layout(set = 0, binding = EMEN_SMOKE_FIRE_BINDING) uniform sampler3D emFireTex;
layout(set = 0, binding = EMEN_SMOKE_LIGHT_IMAGE_BINDING, rgba16f) uniform writeonly image3D emLightImage;
layout(set = 0, binding = EMEN_SMOKE_OPENINGS_IMAGE_BINDING, rgba8) uniform writeonly image3D emOpeningsImage;

/* How many points a ray toward a source of the fire, and one toward what stands around, reads. */
const int FireStepCount = 6;
const int AroundStepCount = 8;
/* The share of its light a source keeps: against the light which leaves the explosion for good (BlastField::LightCurve), the sources and
 * emSmokeOpening() give 1.0 to 1.8 times too much, at every distance and every age. */
const float FireShare = 0.7;

/* What the smoke stops from a point to another, both in the box, [-1, 1]. */
float
opticalDepth (int slot, vec3 from, vec3 to, float metres, int stepCount)
{
	vec3 size = vec3(textureSize(emMediumTex, 0));
	float sum = 0.0;

	for ( int index = 0; index < stepCount; ++index )
	{
		vec3 box = mix(from, to, (float(index) + 0.5) / float(stepCount));
		/* Never past the middle of the last cell: the next one belongs to another explosion. */
		vec3 cell = clamp((box * 0.5 + 0.5) * float(EmMediumCells), 0.5, float(EmMediumCells) - 0.5);

		sum += textureLod(emMediumTex, (cell + vec3(float(slot * EmMediumCells), 0.0, 0.0)) / size, 0.0).a;
	}

	return sum * metres / float(stepCount);
}

/* The share of a light which goes through the smoke. Part of what is stopped is scattered forward and goes on: three octaves of the same
 * law, each one stopped less (Wrenninge et al., Oz: The Great and Volumetric, SIGGRAPH 2013). */
float
emSmokeOpening (float depth)
{
	return 0.65 * exp(-depth) + 0.25 * exp(-0.35 * depth) + 0.10 * exp(-0.12 * depth);
}

/* How far the box ends, in metres. 'way' is a direction in the box, per metre. */
float
leavesBox (vec3 box, vec3 way)
{
	vec3 ends = (vec3(way.x >= 0.0 ? 1.0 : -1.0, way.y >= 0.0 ? 1.0 : -1.0, way.z >= 0.0 ? 1.0 : -1.0) - box) / mix(way, vec3(1.0e-9), equal(way, vec3(0.0)));

	return max(min(abs(ends.x), min(abs(ends.y), abs(ends.z))), 0.0);
}

/* The light a surface sends back where a ray meets it: the sun, the sky, the lamps and the fire, none of them shaded. */
vec3
surfaceLight (int volumeIndex, int lampCount, vec3 worldPosition, vec3 normal, vec3 sky, vec3 fireCentre)
{
	EmBlast blast = emFrame.blasts[volumeIndex];
	vec3 light = sky * EmPi * (0.5 + 0.5 * normal.y);

	if ( emFrame.sunDirection.y < 0.0 )
	{
		light += emFrame.sunIlluminance.rgb * max(-dot(normal, emFrame.sunDirection.xyz), 0.0);
	}

	for ( int index = 0; index < lampCount; ++index )
	{
		vec3 toLamp;
		vec3 received = emSmokeLampLight(emSmokeLamps[volumeIndex * EmMaxSmokeLamps + index], worldPosition, 0.0, toLamp);

		light += received * max(dot(normal, toLamp), 0.0);
	}

	vec3 toFire = fireCentre - worldPosition;
	float squared = dot(toFire, toFire);

	light += blast.light.rgb * (max(dot(normal, toFire), 0.0) * inversesqrt(max(squared, 1.0e-6)) / (squared + 0.1 * blast.ball.z * blast.ball.z));

	return light * (emFrame.ambient.y / EmPi);
}

void
main ()
{
	ivec3 texel = ivec3(gl_GlobalInvocationID);
	int slot = texel.x / EmLightCells;
	int volumeIndex = emBatch.volumes[slot >> 2][slot & 3];
	ivec3 cell = texel - ivec3(slot * EmLightCells, 0, 0);
	ivec3 target = cell + ivec3(volumeIndex % EmLightColumns, volumeIndex / EmLightColumns, 0) * EmLightCells;

	EmCloud volume = emFrame.clouds[MaxClouds + volumeIndex];
	EmBlast blast = emFrame.blasts[volumeIndex];
	vec3 halfExtents = halfExtentsOf(volume);
	vec3 box = (vec3(cell) + 0.5) * (2.0 / float(EmLightCells)) - 1.0;
	vec3 worldPosition = volume.centerAndExtinction.xyz + volume.axisX.xyz * (box.x * volume.axisX.w) + volume.axisY.xyz * (box.y * volume.axisY.w) + volume.axisZ.xyz * (box.z * volume.axisZ.w);
	vec3 cellSize = 2.0 * halfExtents / float(EmLightCells);
	/* Nearer than half a cell, the light of a lamp changes too fast for the grid. */
	float leastSquared = 0.5 * dot(cellSize, cellSize);
	int stepCount = max(emBatch.stepCount, 1);
	int lampCount = clamp(int(blast.middle.w), 0, EmMaxSmokeLamps);

	vec3 light = vec3(0.0);
	vec4 openings = vec4(1.0);

	/* ---- The lamps: the strong ones are lit at the point of the smoke itself, only what hides them is kept. ---- */
	for ( int index = 0; index < lampCount; ++index )
	{
		bool isStrong = index < EmMaxStrongSmokeLamps;
		EmSmokeLamp lamp = emSmokeLamps[volumeIndex * EmMaxSmokeLamps + index];
		vec3 toLamp;
		vec3 received = emSmokeLampLight(lamp, worldPosition, isStrong ? 0.0 : leastSquared, toLamp);

		/* ⚠️ A strong lamp is always followed: a cell out of its beam still counts for its neighbours. */
		if ( !isStrong && max(received.r, max(received.g, received.b)) <= 0.0 )
		{
			continue;
		}

		vec3 way = toBoxDirection(volume, toLamp);
		float metres = min(leavesBox(box, way), distance(lamp.position.xyz, worldPosition));
		float opening = emSmokeOpening(opticalDepth(slot, box, box + way * metres, metres, stepCount));

		if ( isStrong )
		{
			openings[index] = opening;
		}
		else
		{
			light += received * opening;
		}
	}

	/* ---- The fire. ---- */
	if ( max(blast.light.r, max(blast.light.g, blast.light.b)) > 0.0 )
	{
		/* The glow is given per metre, over the cells of a source. */
		float volumeOfSource = 8.0 * halfExtents.x * halfExtents.y * halfExtents.z / float(EmFireCells * EmFireCells * EmFireCells);
		float scale = combustionScale(volume) * volumeOfSource * FireShare;

		for ( int index = 0; index < EmFireCells * EmFireCells * EmFireCells; ++index )
		{
			ivec3 source = ivec3(slot * EmFireCells + index % EmFireCells, (index / EmFireCells) % EmFireCells, index / (EmFireCells * EmFireCells));
			vec3 glow = texelFetch(emFireTex, source, 0).rgb;

			if ( max(glow.r, max(glow.g, glow.b)) <= 0.0 )
			{
				continue;
			}

			vec4 place = texelFetch(emFireTex, source + ivec3(0, 0, EmFireCells), 0);
			float squared = dot((place.xyz - box) * halfExtents, (place.xyz - box) * halfExtents);

			light += glow * (scale / (squared + place.w + 0.25 * leastSquared) * emSmokeOpening(opticalDepth(slot, box, place.xyz, sqrt(squared), FireStepCount)));
		}
	}

	light *= EmSmokeGain * EmSmokePhase;

	/* ---- What stands around: the sky, the ground, the surface it bursts against. ---- */
	EmAround around = lightAround();
	/* The point of the surface it bursts against, and the middle of its fire. */
	vec3 surfacePoint = volume.centerAndExtinction.xyz - blast.middle.xyz * blast.ball.z;
	vec3 fireCentre = surfacePoint + blast.centre.xyz * blast.ball.z;
	float over = dot(worldPosition - surfacePoint, blast.normal.xyz);
	vec3 sum = vec3(0.0);

	for ( int index = 0; index < 14; ++index )
	{
		vec3 direction;

		if ( index < 6 )
		{
			direction = vec3(0.0);
			direction[index >> 1] = (index & 1) == 0 ? 1.0 : -1.0;
		}
		else
		{
			direction = vec3((index & 1) == 0 ? 1.0 : -1.0, (index & 2) == 0 ? 1.0 : -1.0, (index & 4) == 0 ? 1.0 : -1.0) * 0.57735026919;
		}

		float facing = dot(direction, blast.normal.xyz);
		vec3 seen = direction.y >= -0.05 ? around.sky : around.ground;

		if ( blast.ball.y > 0.0 && facing < -0.05 )
		{
			seen = surfaceLight(volumeIndex, lampCount, worldPosition + direction * (max(over, 0.0) / -facing), blast.normal.xyz, around.sky, fireCentre);
		}

		if ( max(seen.r, max(seen.g, seen.b)) <= 0.0 )
		{
			continue;
		}

		vec3 way = toBoxDirection(volume, direction);
		float metres = leavesBox(box, way);

		sum += seen * exp(-opticalDepth(slot, box, box + way * metres, metres, AroundStepCount));
	}

	light += sum / 14.0;

	/* ---- The sun: what the smoke lets through. ---- */
	float sunOpening = 1.0;

	if ( emFrame.sunDirection.y < 0.0 && max(emFrame.sunIlluminance.r, max(emFrame.sunIlluminance.g, emFrame.sunIlluminance.b)) > 0.0 )
	{
		vec3 way = toBoxDirection(volume, -emFrame.sunDirection.xyz);
		float metres = leavesBox(box, way);

		sunOpening = emSmokeOpening(opticalDepth(slot, box, box + way * metres, metres, stepCount));
	}

	imageStore(emLightImage, target, vec4(min(light, vec3(EmLargestLight)), sunOpening));
	imageStore(emOpeningsImage, target, openings);
}
)GLSL";

	/**
	 * @brief Returns a line of GLSL which declares a whole constant.
	 * @param name The name.
	 * @param value The value.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string
	constant (std::string_view name, uint32_t value) noexcept
	{
		std::string line{"const int "};
		line += name;
		line += " = ";
		line += std::to_string(value);
		line += ";\n";

		return line;
	}

	/**
	 * @brief Returns a preprocessor line naming a binding.
	 * @param name The name.
	 * @param index The binding.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string
	defineBinding (std::string_view name, uint32_t index) noexcept
	{
		std::string line{"#define "};
		line += name;
		line += ' ';
		line += std::to_string(index);
		line += '\n';

		return line;
	}

	/** @brief A lamp, while the strongest ones are looked for. */
	struct Candidate
	{
		Graphics::SmokeLampBlock block;
		/** @brief Where it is. */
		Base::Math::Vector< 3, float > position;
		/** @brief Where it shines, and the cosine of its outer cone; not read for a point light. */
		Base::Math::Vector< 3, float > direction;
		float outerCosine{-1.0F};
		/** @brief Its luminance, exposed. */
		float intensity{0.0F};
		const Scenes::Component::AbstractLightEmitter * light{nullptr};
		bool isSpot{false};
	};

	/**
	 * @brief Returns how strong a lamp is on a volume: the illuminance at its nearest point. 0 when it does not reach it.
	 * @param lamp A reference to the lamp.
	 * @param volume A reference to the block of the volume: its box, along the axes of the world.
	 * @return float
	 */
	[[nodiscard]]
	float
	strengthOn (const Candidate & lamp, const Graphics::MediumVolumeBlock & volume) noexcept
	{
		using namespace Base::Math;

		const Vector< 3, float > centre{volume.centerAndExtinction[0], volume.centerAndExtinction[1], volume.centerAndExtinction[2]};
		const Vector< 3, float > halfExtents{volume.axisX[3], volume.axisY[3], volume.axisZ[3]};

		const auto toCentre = centre - lamp.position;
		const Vector< 3, float > gap{
			std::max(std::abs(toCentre[X]) - halfExtents[X], 0.0F),
			std::max(std::abs(toCentre[Y]) - halfExtents[Y], 0.0F),
			std::max(std::abs(toCentre[Z]) - halfExtents[Z], 0.0F)
		};
		const auto nearestSquared = gap.lengthSquared();
		const auto reach = lamp.block.intensity[3];

		if ( reach > 0.0F && nearestSquared >= reach * reach )
		{
			return 0.0F;
		}

		if ( lamp.isSpot )
		{
			/* The volume as the sphere around its box: does the beam touch it ? */
			const auto distance = toCentre.length();
			const auto radius = halfExtents.length();

			if ( distance > radius )
			{
				const auto offAxis = arcCosine(std::clamp(Vector< 3, float >::dotProduct(toCentre, lamp.direction) / distance, -1.0F, 1.0F));

				if ( offAxis - arcSine(radius / distance) >= arcCosine(std::clamp(lamp.outerCosine, -1.0F, 1.0F)) )
				{
					return 0.0F;
				}
			}
		}

		/* Within a metre every lamp is near: what it gives counts then, no longer the distance. */
		return lamp.intensity / std::max(nearestSquared, 1.0F);
	}

	/** @brief The lamps an explosion keeps: the strongest ones, the strongest first. */
	class KeptLamps final
	{
		public:

			/**
			 * @brief Takes a lamp in its place. The last one of a full list goes; a lamp of no strength is not taken.
			 * @param lamp A reference to the lamp.
			 * @param strength How strong it is on the explosion.
			 */
			void
			offer (const Graphics::SmokeLampBlock & lamp, float strength) noexcept
			{
				if ( strength <= 0.0F )
				{
					return;
				}

				const auto strengths = std::span{m_strengths};
				const auto lamps = std::span{m_lamps};
				size_t place = m_count;

				/* The ones it passes move down. */
				while ( place > 0 && strengths[place - 1] < strength )
				{
					if ( place < lamps.size() )
					{
						strengths[place] = strengths[place - 1];
						lamps[place] = lamps[place - 1];
					}

					--place;
				}

				if ( place < lamps.size() )
				{
					strengths[place] = strength;
					lamps[place] = lamp;
					m_count = std::min(m_count + 1, lamps.size());
				}
			}

			/** @brief Returns the lamps, the strongest first. */
			[[nodiscard]]
			std::span< const Graphics::SmokeLampBlock >
			lamps () const noexcept
			{
				return std::span{m_lamps}.first(m_count);
			}

		private:

			std::array< float, Graphics::MaxSmokeLamps > m_strengths{};
			std::array< Graphics::SmokeLampBlock, Graphics::MaxSmokeLamps > m_lamps{};
			size_t m_count{0};
	};

	/** @brief Where a kind of light writes its values in its block. */
	struct LightOffsets
	{
		size_t position{0};
		size_t color{0};
		size_t intensity{0};
		size_t radius{0};
	};

	/** @brief Returns the offsets of a kind of light. */
	template< typename light_t >
	[[nodiscard]]
	constexpr
	LightOffsets
	offsetsOf () noexcept
	{
		return {.position = light_t::PositionOffset, .color = light_t::ColorOffset, .intensity = light_t::IntensityOffset, .radius = light_t::RadiusOffset};
	}

	/**
	 * @brief Returns what is left of a light at its distance from the eye: its draw distance and the fade before it.
	 * @param light A reference to the light.
	 * @param position A reference to where it stands.
	 * @param view A reference to what the lamps of the frame are read with.
	 * @return float
	 */
	[[nodiscard]]
	float
	drawnShare (const Scenes::Component::AbstractLightEmitter & light, const Base::Math::Vector< 3, float > & position, const SmokeLightGrid::LampView & view) noexcept
	{
		const auto & drawDistance = light.publishedDrawDistance(view.readStateIndex);

		if ( drawDistance.distance <= 0.0F )
		{
			return 1.0F;
		}

		const auto left = drawDistance.distance - (position - view.viewPosition).length();

		if ( left <= 0.0F )
		{
			return 0.0F;
		}

		return drawDistance.fadeRange > 0.0F ? std::min(left / drawDistance.fadeRange, 1.0F) : 1.0F;
	}

	/**
	 * @brief Reads what a light gives in this frame, or nothing: off, black, or past its draw distance.
	 * @param light A reference to the light.
	 * @param offsets Where its values stand in its block.
	 * @param companions The lights of the volumes: the size of their fires.
	 * @param view A reference to what the lamps of the frame are read with.
	 * @return std::optional< Candidate >
	 */
	[[nodiscard]]
	std::optional< Candidate >
	readLight (const Scenes::Component::AbstractLightEmitter & light, const LightOffsets & offsets, std::span< const SmokeLightGrid::Companion > companions, const SmokeLightGrid::LampView & view) noexcept
	{
		using namespace Base::Math;

		if ( !light.publishedEnabled(view.readStateIndex) )
		{
			return std::nullopt;
		}

		const auto block = std::span{light.publishedBlock(view.readStateIndex)};
		const Vector< 3, float > position{block[offsets.position], block[offsets.position + 1], block[offsets.position + 2]};
		const auto intensity = block[offsets.intensity] * view.preExposure * drawnShare(light, position, view);
		const auto red = block[offsets.color] * intensity;
		const auto green = block[offsets.color + 1] * intensity;
		const auto blue = block[offsets.color + 2] * intensity;
		const auto luminance = (0.2126F * red) + (0.7152F * green) + (0.0722F * blue);

		if ( !(luminance > 0.0F) || !std::isfinite(luminance) )
		{
			return std::nullopt;
		}

		/* The light of a fire comes from all of it, not from a point. */
		const auto companion = std::ranges::find(companions, &light, &SmokeLightGrid::Companion::light);
		const auto size = std::max(companion != companions.end() ? companion->fireRadius : 0.0F, LeastLampRadius);

		return Candidate{
			.block = {
				.position = {position[X], position[Y], position[Z], size * size},
				.intensity = {red, green, blue, block[offsets.radius]}
			},
			.position = position,
			.direction = {},
			.intensity = luminance,
			.light = &light
		};
	}

	/**
	 * @brief Gives a lamp the beam of a spot light, the same as on the objects (DeferredLightResolve): full within the inner cone, nothing out
	 * of the outer one.
	 * @param lamp A reference to the lamp.
	 * @param light A reference to the spot light.
	 * @param readStateIndex The render state slot latched by the frame.
	 */
	void
	giveBeam (Candidate & lamp, const Scenes::Component::SpotLight & light, uint32_t readStateIndex) noexcept
	{
		using namespace Base::Math;
		using Scenes::Component::SpotLight;

		const auto block = std::span{light.publishedBlock(readStateIndex)};

		lamp.isSpot = true;
		lamp.direction = Vector< 3, float >{block[SpotLight::DirectionOffset], block[SpotLight::DirectionOffset + 1], block[SpotLight::DirectionOffset + 2]}.normalized();
		lamp.outerCosine = block[SpotLight::OuterCosAngleOffset];

		const auto slope = 1.0F / std::max(block[SpotLight::InnerCosAngleOffset] - lamp.outerCosine, 0.0001F);

		lamp.block.beam = {-lamp.direction[X] * slope, -lamp.direction[Y] * slope, -lamp.direction[Z] * slope, -lamp.outerCosine * slope};
	}
}

namespace EmEn::Graphics::Effects::Atmosphere
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Vulkan;

	SmokeLightGrid::SmokeLightGrid (Renderer & renderer) noexcept
		: m_renderer{renderer}
	{

	}

	SmokeLightGrid::~SmokeLightGrid ()
	{
		this->destroy();
	}

	bool
	SmokeLightGrid::create (std::string declarations) noexcept
	{
		if ( !m_medium.create(m_renderer) || !m_fire.create(m_renderer) || !m_light.create(m_renderer) || !m_openings.create(m_renderer) || !this->createBindings() )
		{
			TraceError{TracerTag} << "The grids of the light of the smoke could not be created !";

			return false;
		}

		/* NOTE: `this` outlives the job: its handle, the last member, stops and waits for it. */
		auto work = [this, movedDeclarations = std::move(declarations)] (const std::stop_token & stopToken) {
			this->buildPipelines(movedDeclarations, stopToken);
		};

		if ( const auto threadPool = m_renderer.primaryServices().threadPool(); threadPool != nullptr )
		{
			m_job = threadPool->submit(std::move(work));
		}
		else
		{
			work(std::stop_token{});
		}

		return true;
	}

	bool
	SmokeLightGrid::createBindings () noexcept
	{
		constexpr auto LayoutId{"SmokeLight"};
		auto & layoutManager = m_renderer.layoutManager();
		auto setLayout = layoutManager.getDescriptorSetLayout(LayoutId);

		if ( setLayout == nullptr )
		{
			setLayout = layoutManager.prepareNewDescriptorSetLayout(LayoutId);
			setLayout->setIdentifier(ClassId, LayoutId, "DescriptorSetLayout");
			setLayout->declareCombinedImageSampler(NoiseBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareCombinedImageSampler(RampBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareUniformBuffer(FrameBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareUniformBuffer(LampsBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareStorageImage(MediumImageBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareStorageImage(FireImageBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareStorageImage(LightImageBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareStorageImage(OpeningsImageBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareCombinedImageSampler(MediumBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareCombinedImageSampler(FireBinding, VK_SHADER_STAGE_COMPUTE_BIT);

			if ( !layoutManager.createDescriptorSetLayout(setLayout) )
			{
				return false;
			}
		}

		StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
		sets.emplace_back(setLayout);
		/* Set 1 = the bindless table: the light of the sky. */
		sets.emplace_back(m_renderer.bindlessTextureManager().descriptorSetLayout());

		m_layout = layoutManager.getPipelineLayout(sets, {VkPushConstantRange{.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, .offset = 0, .size = sizeof(BatchConstants)}});

		if ( m_layout == nullptr )
		{
			return false;
		}

		/* A pool of its own: the shared one holds no storage image. */
		const auto frameCount = m_renderer.framesInFlight();
		const std::vector< VkDescriptorPoolSize > poolSizes{
			{.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = frameCount * 4},
			{.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = frameCount * 2},
			{.type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .descriptorCount = frameCount * 4}
		};

		m_descriptorPool = std::make_shared< DescriptorPool >(m_renderer.device(), poolSizes, frameCount, VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT);
		m_descriptorPool->setIdentifier(ClassId, "Main", "DescriptorPool");

		if ( !m_descriptorPool->createOnHardware() )
		{
			return false;
		}

		m_descriptorSets.reserve(frameCount);
		m_lampUBOs.reserve(frameCount);

		for ( uint32_t frame = 0; frame < frameCount; ++frame )
		{
			const auto suffix = "-F" + std::to_string(frame);

			auto & lamps = m_lampUBOs.emplace_back(std::make_unique< UniformBufferObject >(m_renderer.device(), sizeof(SmokeLampBlocks)));
			lamps->setIdentifier(ClassId, "Lamps" + suffix, "UniformBufferObject");

			auto & set = m_descriptorSets.emplace_back(std::make_unique< DescriptorSet >(m_descriptorPool, setLayout));
			set->setIdentifier(ClassId, "Main" + suffix, "DescriptorSet");

			/* The grids never change. The two first ones stay in one layout, for the shaders which write them and those which read them. */
			const auto isReady =
				lamps->createOnHardware() && set->create() &&
				set->writeUniformBufferObject(LampsBinding, *lamps) &&
				set->writeStorageImage(MediumImageBinding, *m_medium.storageView()) &&
				set->writeStorageImage(FireImageBinding, *m_fire.storageView()) &&
				set->writeStorageImage(LightImageBinding, *m_light.storageView()) &&
				set->writeStorageImage(OpeningsImageBinding, *m_openings.storageView()) &&
				set->writeCombinedImageSampler(MediumBinding, *m_medium.imageView(), *m_medium.sampler(), VK_IMAGE_LAYOUT_GENERAL) &&
				set->writeCombinedImageSampler(FireBinding, *m_fire.imageView(), *m_fire.sampler(), VK_IMAGE_LAYOUT_GENERAL);

			if ( !isReady )
			{
				return false;
			}
		}

		return true;
	}

	void
	SmokeLightGrid::buildPipelines (const std::string & declarations, const std::stop_token & stopToken) noexcept
	{
		std::string head{declarations};
		head += defineBinding("EMEN_SMOKE_LAMPS_BINDING", LampsBinding);
		head += defineBinding("EMEN_SMOKE_MEDIUM_IMAGE_BINDING", MediumImageBinding);
		head += defineBinding("EMEN_SMOKE_FIRE_IMAGE_BINDING", FireImageBinding);
		head += defineBinding("EMEN_SMOKE_LIGHT_IMAGE_BINDING", LightImageBinding);
		head += defineBinding("EMEN_SMOKE_OPENINGS_IMAGE_BINDING", OpeningsImageBinding);
		head += defineBinding("EMEN_SMOKE_MEDIUM_BINDING", MediumBinding);
		head += defineBinding("EMEN_SMOKE_FIRE_BINDING", FireBinding);
		head += constant("EmMediumCells", MediumSize);
		head += constant("EmFireCells", FireSize);
		head += constant("EmLightCells", LightSize);
		head += constant("EmLightColumns", ColumnCount);
		/* Under what a 16-bit float ends at. */
		head += "const float EmLargestLight = 60000.0;\n";
		head += BatchGLSL;

		const auto build = [&] (const std::string & name, const std::string & source) -> std::unique_ptr< ComputePipeline > {
			/* The driver's compilation cannot be cut short: at least the next one does not start. */
			if ( stopToken.stop_requested() )
			{
				return nullptr;
			}

			const auto module = m_renderer.shaderManager().getShaderModuleFromSourceCode(m_renderer.device(), name, Saphir::ShaderType::ComputeShader, source);

			if ( module == nullptr )
			{
				TraceError{TracerTag} << "Failed to compile the shader '" << name << "' !";

				return nullptr;
			}

			auto pipeline = std::make_unique< ComputePipeline >(m_layout);
			pipeline->setIdentifier(ClassId, name, "ComputePipeline");
			pipeline->setShaderModule(module->handle());

			if ( !pipeline->createOnHardware() )
			{
				TraceError{TracerTag} << "Failed to create the pipeline '" << name << "' !";

				return nullptr;
			}

			return pipeline;
		};

		m_mediumPipeline = build("SmokeMediumCS", head + MediumShaderMain);
		m_firePipeline = build("SmokeFireCS", head + FireShaderMain);

		auto lightSource = head;
		lightSource += EMEN_LIGHT_FALLOFF_GLSL;
		lightSource += SmokeLampsGLSL;
		lightSource += LightShaderMain;

		m_lightPipeline = build("SmokeLightCS", lightSource);
	}

	void
	SmokeLightGrid::requestStop () noexcept
	{
		m_job.requestStop();
	}

	IndirectPostProcessEffect::Readiness
	SmokeLightGrid::readiness () const noexcept
	{
		using Readiness = IndirectPostProcessEffect::Readiness;

		/* NOTE: The job first: until it is over, the pipelines are its own. */
		if ( !m_job.finished() )
		{
			return Readiness::Preparing;
		}

		return m_mediumPipeline != nullptr && m_firePipeline != nullptr && m_lightPipeline != nullptr ? Readiness::Ready : Readiness::Failed;
	}

	void
	SmokeLightGrid::destroy () noexcept
	{
		/* The job first: it writes the pipelines. */
		m_job.reset();

		m_mediumPipeline.reset();
		m_firePipeline.reset();
		m_lightPipeline.reset();
		m_descriptorSets.clear();
		m_descriptorPool = nullptr;
		m_lampUBOs.clear();
		m_layout.reset();
		m_openings.destroy();
		m_light.destroy();
		m_fire.destroy();
		m_medium.destroy();
		m_explosions.clear();
		m_isReadable = false;
	}

	bool
	SmokeLightGrid::gatherLamps (const Volumes & volumes, std::span< const Companion > companions, const LampView & view) noexcept
	{
		m_explosions.clear();

		const auto count = std::min({volumes.boxes.size(), volumes.blasts.size(), volumes.ownLights.size(), static_cast< size_t >(MaxCombustionVolumes)});

		for ( size_t index = 0; index < count; ++index )
		{
			if ( volumes.blasts[index].ball[0] > 0.0F )
			{
				m_explosions.emplace_back(static_cast< uint32_t >(index));
			}
		}

		if ( m_explosions.empty() )
		{
			return true;
		}

		std::array< KeptLamps, MaxCombustionVolumes > kept{};

		const auto offer = [&] (const Candidate & lamp) {
			for ( const auto index : m_explosions )
			{
				/* Its own fire is in its grid already. */
				if ( volumes.ownLights[index] != lamp.light )
				{
					std::next(kept.begin(), static_cast< std::ptrdiff_t >(index))->offer(lamp.block, strengthOn(lamp, volumes.boxes[index]));
				}
			}
		};

		if ( view.lightSet != nullptr )
		{
			using Scenes::Component::PointLight;
			using Scenes::Component::SpotLight;

			const auto & lightSet = *view.lightSet;
			const MutexLock lock{lightSet.mutex()};

			for ( const auto & light : lightSet.pointLights() )
			{
				if ( const auto lamp = readLight(*light, offsetsOf< PointLight >(), companions, view); lamp.has_value() )
				{
					offer(*lamp);
				}
			}

			for ( const auto & light : lightSet.spotLights() )
			{
				if ( auto lamp = readLight(*light, offsetsOf< SpotLight >(), companions, view); lamp.has_value() )
				{
					giveBeam(*lamp, *light, view.readStateIndex);
					offer(*lamp);
				}
			}
		}

		SmokeLampBlocks blocks{};

		for ( const auto index : m_explosions )
		{
			const auto lamps = std::next(kept.begin(), static_cast< std::ptrdiff_t >(index))->lamps();

			std::ranges::copy(lamps, std::next(blocks.begin(), static_cast< std::ptrdiff_t >(index) * static_cast< std::ptrdiff_t >(MaxSmokeLamps)));
			volumes.blasts[index].middle[3] = static_cast< float >(lamps.size());
		}

		const auto & buffer = *m_lampUBOs[m_renderer.currentFrameIndex()];
		auto * const target = buffer.mapMemoryAs< SmokeLampBlocks >(0, VK_WHOLE_SIZE);

		if ( target == nullptr )
		{
			return false;
		}

		*target = blocks;

		buffer.unmapMemory();
		buffer.noteHostWritten(sizeof(SmokeLampBlocks));

		return true;
	}

	bool
	SmokeLightGrid::record (const CommandBuffer & commandBuffer, const Inputs & inputs) noexcept
	{
		const auto isWhole = [] (const Texture & texture) {
			return texture.image != nullptr && texture.view != nullptr && texture.sampler != nullptr;
		};

		if ( inputs.frame == nullptr || !isWhole(inputs.noise) || !isWhole(inputs.ramps) )
		{
			return false;
		}

		/* Every tile the march reads is written below: what the images held is dropped. */
		const auto toLayout = [&] (const StorageTexture3D & texture, VkAccessFlags srcAccess, VkAccessFlags dstAccess, VkImageLayout oldLayout, VkImageLayout newLayout, VkPipelineStageFlags srcStage, VkPipelineStageFlags dstStage) {
			commandBuffer.pipelineBarrier(Sync::ImageMemoryBarrier{*texture.image(), srcAccess, dstAccess, oldLayout, newLayout}, srcStage, dstStage);
		};

		if ( m_explosions.empty() )
		{
			/* Flames alone: the shaders of the march name the grids, and read nothing in them. */
			if ( !m_isReadable )
			{
				for ( const auto * const texture : {&m_light, &m_openings} )
				{
					toLayout(*texture, 0, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
				}

				m_isReadable = true;
			}

			return true;
		}

		const auto * const bindlessSet = m_renderer.bindlessTextureManager().descriptorSet();
		const auto & descriptorSet = *m_descriptorSets[m_renderer.currentFrameIndex()];

		if ( bindlessSet == nullptr ||
			 !descriptorSet.writeCombinedImageSampler(NoiseBinding, *inputs.noise.image, *inputs.noise.view, *inputs.noise.sampler) ||
			 !descriptorSet.writeCombinedImageSampler(RampBinding, *inputs.ramps.image, *inputs.ramps.view, *inputs.ramps.sampler) ||
			 !descriptorSet.writeUniformBufferObject(FrameBinding, *inputs.frame) )
		{
			return false;
		}

		/* The frame before may still work on them, or read them. */
		for ( const auto * const texture : {&m_medium, &m_fire} )
		{
			toLayout(*texture, 0, VK_ACCESS_SHADER_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
		}

		for ( const auto * const texture : {&m_light, &m_openings} )
		{
			toLayout(*texture, 0, VK_ACCESS_SHADER_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
		}

		commandBuffer.bind(descriptorSet, *m_layout, VK_PIPELINE_BIND_POINT_COMPUTE, 0);
		commandBuffer.bind(*bindlessSet, *m_layout, VK_PIPELINE_BIND_POINT_COMPUTE, 1);

		/* What a pass wrote, for the next one; and what it read, before the next group writes over it. */
		const auto finishPass = [&] {
			commandBuffer.pipelineBarrier(Sync::GlobalMemoryBarrier{VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT}, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
		};

		const auto explosions = std::span{m_explosions.data(), m_explosions.size()};

		for ( size_t first = 0; first < explosions.size(); first += BatchSize )
		{
			const auto batch = explosions.subspan(first, std::min< size_t >(BatchSize, explosions.size() - first));
			const auto batchCount = static_cast< uint32_t >(batch.size());

			BatchConstants constants;
			constants.stepCount = static_cast< int32_t >(inputs.stepCount);
			std::ranges::transform(batch, constants.volumes.begin(), [] (uint32_t index) { return static_cast< int32_t >(index); });

			vkCmdPushConstants(commandBuffer.handle(), m_layout->handle(), VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(constants), &constants);

			if ( first > 0 )
			{
				finishPass();
			}

			commandBuffer.bind(*m_mediumPipeline);
			commandBuffer.dispatch(batchCount * (MediumSize / GroupSize), MediumSize / GroupSize, MediumSize / GroupSize);
			finishPass();

			commandBuffer.bind(*m_firePipeline);
			commandBuffer.dispatch(batchCount, 1, 1);
			finishPass();

			commandBuffer.bind(*m_lightPipeline);
			commandBuffer.dispatch(batchCount * (LightSize / GroupSize), LightSize / GroupSize, LightSize / GroupSize);
		}

		for ( const auto * const texture : {&m_light, &m_openings} )
		{
			toLayout(*texture, VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
		}

		m_isReadable = true;

		return true;
	}

	bool
	SmokeLightGrid::writeTo (const DescriptorSet & descriptorSet, uint32_t lightBinding, uint32_t lampBinding) const noexcept
	{
		return
			descriptorSet.writeCombinedImageSampler(lightBinding, *m_light.imageView(), *m_light.sampler(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) &&
			descriptorSet.writeCombinedImageSampler(lightBinding + 1, *m_openings.imageView(), *m_openings.sampler(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) &&
			descriptorSet.writeUniformBufferObject(lampBinding, *m_lampUBOs[m_renderer.currentFrameIndex()]);
	}
}
