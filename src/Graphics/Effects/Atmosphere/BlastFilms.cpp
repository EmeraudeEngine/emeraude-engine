/*
 * src/Graphics/Effects/Atmosphere/BlastFilms.cpp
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

#include "BlastFilms.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <ranges>
#include <string_view>
#include <type_traits>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Effects/Shared/BlastFieldGLSL.hpp"
#include "Graphics/Effects/Shared/MediumVolumeGLSL.hpp"
#include "Graphics/Effects/Shared/SmokeLightGLSL.hpp"
#include "Graphics/Effects/Shared/SmokeShadowGLSL.hpp"
#include "Graphics/Renderer.hpp"
#include "Math/Base.hpp"
#include "PrimaryServices.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/Types.hpp"
#include "Tracer.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/ComputePipeline.hpp"
#include "Vulkan/DeferredDestructor.hpp"
#include "Vulkan/DescriptorPool.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/PhysicalDevice.hpp"
#include "Vulkan/ShaderModule.hpp"
#include "Vulkan/Sync/GlobalMemoryBarrier.hpp"
#include "Vulkan/Sync/ImageMemoryBarrier.hpp"
#include "Vulkan/UniformBufferObject.hpp"

namespace
{
	using namespace EmEn;
	using Graphics::BlastField;
	using Graphics::Effects::Atmosphere::BlastFilms;

	constexpr auto TracerTag{BlastFilms::ClassId};

	/* The bindings of the shaders, after those the caller names (BlastFilms::NoiseBinding and RampBinding). */
	constexpr uint32_t ImageBlockBinding{2};
	constexpr uint32_t MediumImageBinding{3};
	constexpr uint32_t SurroundingsImageBinding{4};
	constexpr uint32_t LightImageBinding{5};
	constexpr uint32_t AnswerImageBinding{6};
	constexpr uint32_t MediumBinding{7};
	constexpr uint32_t SurroundingsBinding{8};

	/** @brief How many cells a side a group of a grid's shader works on, and how many texels a side one of the image's. ⚠️ Mirrored in the GLSL. */
	constexpr uint32_t GridGroupSize{4};
	constexpr uint32_t ImageGroupSize{8};

	static_assert(BlastFilms::MediumSize % GridGroupSize == 0 && BlastFilms::LightSize % GridGroupSize == 0 && BlastFilms::ImageSize % ImageGroupSize == 0, "The grids and the images are filled group by group !");

	/** @brief How the images are spread over the life of an explosion: most of them where it changes fast. */
	constexpr auto TimeCurve{1.7F};

	/** @brief The first image, in natural times: at 0 there is nothing yet. */
	constexpr auto FirstAge{0.004F};

	/** @brief The last image, as a share of the life: at the end there is nothing left. */
	constexpr auto LastShare{0.999F};

	/** @brief The seed every film is taken with. */
	constexpr auto FilmSeed{1.7F};

	/** @brief How upright the surface of an explosion is when its film stands on a ground: the cosine of its slope. */
	constexpr auto GroundSlope{0.9F};

	/** @brief What the ball shows of the farthest its jets may ever reach. */
	constexpr auto ReachShare{0.80F};

	/** @brief The least half width of an image, in radii. */
	constexpr auto LeastReach{0.3F};

	/** @brief The room an image leaves around the explosion, along both axes: its edge fades. */
	constexpr auto WidthMargin{1.12F};
	constexpr auto HeightMargin{1.06F};

	/** @brief How many images without being asked for before a film which is not whole is dropped, then one which is. */
	constexpr uint32_t DroppedAfter{2};
	constexpr uint32_t ReplacedAfter{120};

	/** @brief What the shaders read of an image (std140). Lengths in radii. */
	struct ImageBlock
	{
		Graphics::MediumVolumeBlock volume{};
		Graphics::BlastBlock blast{};
		/** @brief x = half width, y = half height, z = half depth of what is seen, w = the height under which there is nothing. */
		std::array< float, 4 > card{};
		/** @brief xyz = the middle of the image, w = its place in the depth of the textures. */
		std::array< float, 4 > middle{};
		/** @brief xy = the cosine and the sine of the angle it is taken from. */
		std::array< float, 4 > angle{};
	};

	static_assert(sizeof(ImageBlock) == sizeof(Graphics::MediumVolumeBlock) + sizeof(Graphics::BlastBlock) + 48, "ImageBlock must match the GLSL std140 block !");

	/** @brief What every shader begins with, after what the caller declares. */
	constexpr auto ImageGLSL = R"GLSL(
layout(set = 0, binding = EMEN_FILM_BLOCK_BINDING, std140) uniform EmFilmImage
{
	EmCloud volume;
	EmBlast blast;
	vec4 card;		/* x = half width, y = half height, z = half depth of what is seen, w = the height under which there is nothing. */
	vec4 middle;	/* xyz = the middle of the image, w = its place in the depth of the textures. */
	vec4 angle;		/* xy = the cosine and the sine of the angle it is taken from. */
} emFilm;

/* The half extents of the box of the explosion, in radii: its film is taken on a radius of one metre. */
vec3
halfExtents ()
{
	return vec3(emFilm.volume.axisX.w, emFilm.volume.axisY.w, emFilm.volume.axisZ.w);
}

/* What the fire of a sample gives, per radius. */
vec3
fireOf (EmBlastSample soot)
{
	return soot.density > 0.0 ? soot.density * smoothstep(0.0, 0.1, soot.heat) * combustionGlow(emFilm.volume, soot.heat) : vec3(0.0);
}
)GLSL";

	/** @brief 1. What stops the light, and what the fire gives, at every cell. */
	constexpr auto MediumShaderMain = R"GLSL(
layout(local_size_x = 4, local_size_y = 4, local_size_z = 4) in;

layout(set = 0, binding = EMEN_FILM_MEDIUM_IMAGE_BINDING, rgba16f) uniform writeonly image3D emMediumImage;

void
main ()
{
	ivec3 texel = ivec3(gl_GlobalInvocationID);
	vec3 cellSize = 2.0 * halfExtents() / float(EmMediumCells);
	vec3 box = (vec3(texel) + 0.5) * (2.0 / float(EmMediumCells)) - 1.0;
	float empty;

	EmBlastSample soot = emBlastField(emFilm.volume, emFilm.blast, box, max(cellSize.x, max(cellSize.y, cellSize.z)), empty);

	imageStore(emMediumImage, texel, vec4(fireOf(soot), soot.density * emFilm.volume.centerAndExtinction.w + soot.dust * emFilm.blast.ring.w));
}
)GLSL";

	/** @brief 2. What each point receives of its own fire, and how open it is along the six axes. ⚠️ The fire as SmokeLightGrid gathers it, in a
	 * few sources: a film is as bright as the volume it stands for. Every group gathers them for itself, one an invocation. */
	constexpr auto SurroundingsShaderMain = R"GLSL(
layout(local_size_x = 4, local_size_y = 4, local_size_z = 4) in;

layout(set = 0, binding = EMEN_FILM_MEDIUM_BINDING) uniform sampler3D emMediumTex;
layout(set = 0, binding = EMEN_FILM_SURROUNDINGS_IMAGE_BINDING, rgba16f) uniform writeonly image3D emSurroundingsImage;

const int SourceCells = 4;
const int SourceCount = SourceCells * SourceCells * SourceCells;
/* How many points a ray toward a source, and one toward the outside, reads. */
const int FireStepCount = 6;
const int StepCount = 10;

/* rgb = the light of a source. */
shared vec4 emSourceLights[SourceCount];
/* xyz = its place, w = how far its cells stand from it, squared. */
shared vec4 emSourcePlaces[SourceCount];

/* The share of a light which goes through the smoke (SmokeShadowGLSL.hpp). */
float
emSmokeOpening (float depth)
{
	return )GLSL" EMEN_SMOKE_OPENING_GLSL R"GLSL(;
}

/* Gathers the light of a few cells of the medium in one source. */
void
gatherSource (int source, vec3 size)
{
	const int side = EmMediumCells / SourceCells;

	ivec3 first = ivec3(source % SourceCells, (source / SourceCells) % SourceCells, source / (SourceCells * SourceCells)) * side;
	vec3 light = vec3(0.0);
	vec3 place = vec3(0.0);
	float farness = 0.0;
	float weightSum = 0.0;

	for ( int index = 0; index < side * side * side; ++index )
	{
		ivec3 cell = first + ivec3(index % side, (index / side) % side, index / (side * side));
		vec3 glow = texelFetch(emMediumTex, cell, 0).rgb;
		float weight = dot(glow, vec3(0.2126, 0.7152, 0.0722));
		vec3 point = ((vec3(cell) + 0.5) * (2.0 / float(EmMediumCells)) - 1.0) * size;

		light += glow;
		place += weight * point;
		farness += weight * dot(point, point);
		weightSum += weight;
	}

	if ( weightSum > 0.0 )
	{
		place /= weightSum;
		farness = max(farness / weightSum - dot(place, place), 0.0);
	}

	/* The glow is given per radius: over the cells of the source. */
	emSourceLights[source] = vec4(light * (8.0 * size.x * size.y * size.z / float(EmMediumCells * EmMediumCells * EmMediumCells)), 0.0);
	emSourcePlaces[source] = vec4(place, farness);
}

void
main ()
{
	vec3 size = halfExtents();

	gatherSource(int(gl_LocalInvocationIndex), size);

	memoryBarrierShared();
	barrier();

	ivec3 texel = ivec3(gl_GlobalInvocationID);
	vec3 box = (vec3(texel) + 0.5) * (2.0 / float(EmLightCells)) - 1.0;
	vec3 point = box * size;
	vec3 cellSize = 2.0 * size / float(EmLightCells);
	float leastSquared = 0.5 * dot(cellSize, cellSize);
	vec3 fire = vec3(0.0);

	for ( int source = 0; source < SourceCount; ++source )
	{
		vec3 glow = emSourceLights[source].rgb;

		if ( max(glow.r, max(glow.g, glow.b)) <= 0.0 )
		{
			continue;
		}

		vec4 place = emSourcePlaces[source];
		float squared = dot(place.xyz - point, place.xyz - point);
		float depth = 0.0;

		for ( int stepIndex = 0; stepIndex < FireStepCount; ++stepIndex )
		{
			vec3 between = mix(point, place.xyz, (float(stepIndex) + 0.5) / float(FireStepCount)) / size;

			depth += textureLod(emMediumTex, between * 0.5 + 0.5, 0.0).a;
		}

		fire += glow * (emSmokeOpening(depth * sqrt(squared) / float(FireStepCount)) / (squared + place.w + 0.25 * leastSquared));
	}

	float openings[6];

	for ( int index = 0; index < 6; ++index )
	{
		vec3 way = vec3(0.0);
		float side = (index & 1) == 0 ? 1.0 : -1.0;

		way[index >> 1] = side / size[index >> 1];

		/* How far the box ends. */
		float end = (1.0 - side * box[index >> 1]) * size[index >> 1];
		float depth = 0.0;
		float from = 0.0;

		for ( int stepIndex = 0; stepIndex < StepCount; ++stepIndex )
		{
			/* Closer to each other near the point: what stands there counts the most. */
			float to = end * pow(float(stepIndex + 1) / float(StepCount), 1.6);

			depth += textureLod(emMediumTex, (box + way * (0.5 * (from + to))) * 0.5 + 0.5, 0.0).a * (to - from);
			from = to;
		}

		openings[index] = emSmokeOpening(depth);
	}

	imageStore(emSurroundingsImage, texel, vec4(fire * (EmSmokeGain * EmSmokePhase * EmSmokeFireShare), 0.0));
	imageStore(emSurroundingsImage, texel + ivec3(0, 0, EmLightCells), vec4(openings[0], openings[1], openings[2], openings[3]));
	imageStore(emSurroundingsImage, texel + ivec3(0, 0, 2 * EmLightCells), vec4(openings[4], openings[5], 0.0, 0.0));
}
)GLSL";

	/** @brief 3. A ray for each texel. */
	constexpr auto ImageShaderMain = R"GLSL(
layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(set = 0, binding = EMEN_FILM_SURROUNDINGS_BINDING) uniform sampler3D emSurroundingsTex;
layout(set = 0, binding = EMEN_FILM_LIGHT_IMAGE_BINDING, rgba16f) uniform writeonly image3D emLightImage;
layout(set = 0, binding = EMEN_FILM_ANSWER_IMAGE_BINDING, rgba8) uniform writeonly image3D emAnswerImage;

const int StepCount = 160;
/* Below this transmittance nothing behind shows. */
const float LeastTransmittance = 0.004;
const vec3 Luminance = vec3(0.2126, 0.7152, 0.0722);

/* One of the three grids of the surroundings. */
vec4
surroundings (vec3 box, int grid)
{
	vec3 cell = clamp((box * 0.5 + 0.5) * float(EmLightCells), 0.5, float(EmLightCells) - 0.5);

	return textureLod(emSurroundingsTex, vec3(cell.xy, cell.z + float(grid * EmLightCells)) / vec3(textureSize(emSurroundingsTex, 0)), 0.0);
}

void
main ()
{
	ivec2 texel = ivec2(gl_GlobalInvocationID.xy);
	vec2 place = (vec2(texel) + 0.5) * (2.0 / float(EmImageSize)) - 1.0;
	vec3 toEye = vec3(0.0, emFilm.angle.y, emFilm.angle.x);
	vec3 up = vec3(0.0, emFilm.angle.x, -emFilm.angle.y);
	vec3 from = emFilm.middle.xyz + vec3(place.x * emFilm.card.x, 0.0, 0.0) + up * (place.y * emFilm.card.y) + toEye * emFilm.card.z;
	float stepLength = 2.0 * emFilm.card.z / float(StepCount);
	float footprint = max(stepLength, 2.0 * max(emFilm.card.x, emFilm.card.y) / float(EmImageSize));
	vec3 size = halfExtents();
	float smokeLuminance = dot(emFilm.volume.albedo.rgb, Luminance);
	float dustLuminance = dot(emFilm.blast.dustColor.rgb, Luminance);

	vec3 light = vec3(0.0);
	float transmittance = 1.0;
	/* What the soot, then the dust, send back of a light nothing hides. */
	float sootShare = 0.0;
	float dustShare = 0.0;
	float standing = 0.0;
	vec4 answerXY = vec4(0.0);
	vec2 answerZ = vec2(0.0);

	for ( int index = 0; index < StepCount && transmittance > LeastTransmittance; )
	{
		float t = (float(index) + 0.5) * stepLength;
		vec3 point = from - toEye * t;

		if ( point.y < emFilm.card.w )
		{
			break;
		}

		vec3 box = (point - emFilm.blast.middle.xyz) / size;
		float empty;
		EmBlastSample soot = emBlastField(emFilm.volume, emFilm.blast, box, footprint, empty);

		index += int(clamp(empty / stepLength, 1.0, float(StepCount)));

		float smokeSigmaT = soot.density * emFilm.volume.centerAndExtinction.w;
		float dustSigmaT = soot.dust * emFilm.blast.ring.w;
		float sigmaT = smokeSigmaT + dustSigmaT;

		if ( sigmaT <= 0.0 )
		{
			continue;
		}

		float stepTransmittance = exp(-sigmaT * stepLength);
		/* As the march of the volumes. */
		float way = transmittance * (sigmaT * stepLength > 1.0e-3 ? (1.0 - stepTransmittance) / sigmaT : stepLength);
		float folded = smokeSigmaT * mix(1.0, soot.shade, EmSmokeFoldShade);
		float sent = (folded * smokeLuminance + dustSigmaT * dustLuminance) * way;

		light += (fireOf(soot) + (emFilm.volume.albedo.rgb * folded + emFilm.blast.dustColor.rgb * dustSigmaT) * surroundings(box, 0).rgb) * way;
		sootShare += folded * smokeLuminance * way;
		dustShare += dustSigmaT * dustLuminance * way;
		answerXY += surroundings(box, 1) * sent;
		answerZ += surroundings(box, 2).xy * sent;
		standing += transmittance * (1.0 - stepTransmittance) * t;
		transmittance *= stepTransmittance;
	}

	float hidden = 1.0 - transmittance;
	/* How far in front of the middle, over the half depth, times what is hidden: the filter of the texture then weights it. */
	float before = hidden - standing / emFilm.card.z;
	int slice = int(emFilm.middle.w);

	imageStore(emLightImage, ivec3(texel, slice), vec4(light, hidden));
	imageStore(emAnswerImage, ivec3(texel, slice), sqrt(clamp(answerXY, 0.0, 1.0)));
	imageStore(emAnswerImage, ivec3(texel.x, texel.y + EmImageSize, slice), vec4(sqrt(clamp(answerZ, 0.0, 1.0)), hidden * dustShare / max(sootShare + dustShare, 1.0e-6), clamp(before * 0.5 + 0.5, 0.0, 1.0)));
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

	/** @brief Returns how long the film of a shape lasts, in natural times. */
	[[nodiscard]]
	float
	lifeOf (const BlastField::Shape & shape) noexcept
	{
		return BlastField::duration(shape) * LastShare;
	}

	/** @brief Where an explosion stands at a moment, in radii. */
	struct Extent
	{
		float half{0.0F};
		float bottom{0.0F};
		float top{0.0F};
	};

	/**
	 * @brief Returns where the explosion of a film stands at a moment.
	 * @param shape A reference to the shape: on its ground, or a whole ball.
	 * @param moment A reference to its state at that moment.
	 * @return Extent
	 */
	[[nodiscard]]
	Extent
	extentOf (const BlastField::Shape & shape, const BlastField::Moment & moment) noexcept
	{
		const auto reach = std::max(BlastField::reachOf(moment) * ReachShare, LeastReach);
		const auto height = moment.centre[Base::Math::Y];

		return {
			.half = std::max(reach, BlastField::dustReachOf(moment)),
			.bottom = BlastFilms::isOnGround(shape) ? 0.0F : height - reach,
			.top = height + reach
		};
	}

	/** @brief Returns the half of what an image shows across, then upward before it leans, in radii. */
	[[nodiscard]]
	std::array< float, 2 >
	halfSizesOf (const Extent & extent) noexcept
	{
		return {extent.half * WidthMargin, (extent.top - extent.bottom) * 0.5F * HeightMargin};
	}
}

namespace EmEn::Graphics::Effects::Atmosphere
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Vulkan;

	bool
	BlastFilms::Look::isSameAs (const Look & other) const noexcept
	{
		/* NOTE: What tells two films apart, value for value: a change, however small, is another look. */
		const auto values = [] (const Look & look) {
			const auto & filmed = look.shape;

			return std::array< float, 19 >{
				filmed.violence, filmed.jetCount, filmed.jetLength, filmed.fireDuration, filmed.opticalThickness, filmed.smokeDuration, filmed.mushroom, filmed.dust, filmed.groundContact, filmed.depth,
				look.glow.contrast, look.glow.coldest, look.glow.hottest,
				look.smokeColor[X], look.smokeColor[Y], look.smokeColor[Z],
				look.dustColor[X], look.dustColor[Y], look.dustColor[Z]
			};
		};

		return ramp == other.ramp && std::ranges::equal(values(*this), values(other));
	}

	BlastFilms::BlastFilms (Renderer & renderer) noexcept
		: m_renderer{renderer}
	{

	}

	BlastFilms::~BlastFilms ()
	{
		this->destroy();
	}

	bool
	BlastFilms::isOnGround (const BlastField::Shape & shape) noexcept
	{
		return shape.groundContact > 0.0F && shape.normal[Y] >= GroundSlope;
	}

	BlastFilms::Look
	BlastFilms::lookOf (const BlastField::Shape & shape, const BlastField::Glow & glow, std::shared_ptr< EmissionRampResource > ramp, const Vector< 3, float > & smokeColor, const Vector< 3, float > & dustColor) noexcept
	{
		Look look{.shape = shape, .glow = glow, .ramp = std::move(ramp), .smokeColor = smokeColor, .dustColor = dustColor};

		/* What the film does not hold, or holds once for all. */
		look.shape.flash = 0.0F;
		look.shape.seed = FilmSeed;
		look.shape.depth = BlastField::Shape{}.depth;
		look.shape.normal = BlastField::Shape{}.normal;

		if ( !isOnGround(shape) )
		{
			look.shape.groundContact = 0.0F;
			look.shape.dust = 0.0F;
			look.dustColor = {};
		}

		return look;
	}

	BlastFilms::Card
	BlastFilms::cardAt (const Look & look, float age) noexcept
	{
		const auto life = lifeOf(look.shape);
		const auto share = std::clamp(age / life, 0.0F, 1.0F);
		const auto [width, height] = halfSizesOf(extentOf(look.shape, BlastField::momentAt(look.shape, std::clamp(age, 0.0F, life))));

		return {
			.image = power(share, 1.0F / TimeCurve) * static_cast< float >(ImageCount - 1),
			.halfWidth = width,
			.halfHeight = (height * cosine(Pitch)) + (width * sine(Pitch)),
			.lift = isOnGround(look.shape) ? height : 0.0F
		};
	}

	bool
	BlastFilms::create (std::string declarations) noexcept
	{
		if ( !m_medium.create(m_renderer) || !m_surroundings.create(m_renderer) || !this->createBindings() )
		{
			TraceError{TracerTag} << "What films the explosions could not be created !";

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

	BlastFilms::Textures
	BlastFilms::createTextures (uint32_t capacity) const noexcept
	{
		/* NOTE: They are copied into larger ones when a film more is asked for (makeRoom()). */
		constexpr VkImageUsageFlags Copied{VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};
		const auto side = capacity > 0 ? ImageSize : 1U;
		const auto depth = capacity > 0 ? ImageCount * capacity : 1U;

		Textures textures{
			.light = std::make_shared< StorageTexture3D >("BlastFilmLight", VkExtent3D{side, side, depth}, VK_FORMAT_R16G16B16A16_SFLOAT, Copied),
			.answer = std::make_shared< StorageTexture3D >("BlastFilmAnswer", VkExtent3D{side, side * 2U, depth}, VK_FORMAT_R8G8B8A8_UNORM, Copied),
			.capacity = capacity
		};

		if ( !textures.light->create(m_renderer) || !textures.answer->create(m_renderer) )
		{
			return {};
		}

		return textures;
	}

	bool
	BlastFilms::createBindings () noexcept
	{
		constexpr auto LayoutId{"BlastFilms"};
		auto & layoutManager = m_renderer.layoutManager();
		auto setLayout = layoutManager.getDescriptorSetLayout(LayoutId);

		if ( setLayout == nullptr )
		{
			setLayout = layoutManager.prepareNewDescriptorSetLayout(LayoutId);
			setLayout->setIdentifier(ClassId, LayoutId, "DescriptorSetLayout");
			setLayout->declareCombinedImageSampler(NoiseBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareCombinedImageSampler(RampBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareUniformBuffer(ImageBlockBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareStorageImage(MediumImageBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareStorageImage(SurroundingsImageBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareStorageImage(LightImageBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareStorageImage(AnswerImageBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareCombinedImageSampler(MediumBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareCombinedImageSampler(SurroundingsBinding, VK_SHADER_STAGE_COMPUTE_BIT);

			if ( !layoutManager.createDescriptorSetLayout(setLayout) )
			{
				return false;
			}
		}

		StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
		sets.emplace_back(setLayout);

		m_layout = layoutManager.getPipelineLayout(sets);

		if ( m_layout == nullptr )
		{
			return false;
		}

		/* A pool of its own: the shared one holds no storage image. */
		const auto frameCount = m_renderer.framesInFlight();
		const std::vector< VkDescriptorPoolSize > poolSizes{
			{.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = frameCount * 4},
			{.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = frameCount},
			{.type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .descriptorCount = frameCount * 4}
		};

		m_descriptorPool = std::make_shared< DescriptorPool >(m_renderer.device(), poolSizes, frameCount, VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT);
		m_descriptorPool->setIdentifier(ClassId, "Main", "DescriptorPool");

		if ( !m_descriptorPool->createOnHardware() )
		{
			return false;
		}

		m_descriptorSets.reserve(frameCount);
		m_blocks.reserve(frameCount);

		for ( uint32_t frame = 0; frame < frameCount; ++frame )
		{
			const auto suffix = "-F" + std::to_string(frame);

			auto & block = m_blocks.emplace_back(std::make_unique< UniformBufferObject >(m_renderer.device(), sizeof(ImageBlock)));
			block->setIdentifier(ClassId, "Image" + suffix, "UniformBufferObject");

			auto & set = m_descriptorSets.emplace_back(std::make_unique< DescriptorSet >(m_descriptorPool, setLayout));
			set->setIdentifier(ClassId, "Main" + suffix, "DescriptorSet");

			/* The grids never change; the textures of the films do (record()). */
			const auto isReady =
				block->createOnHardware() && set->create() &&
				set->writeUniformBufferObject(ImageBlockBinding, *block) &&
				set->writeStorageImage(MediumImageBinding, *m_medium.storageView()) &&
				set->writeStorageImage(SurroundingsImageBinding, *m_surroundings.storageView()) &&
				set->writeCombinedImageSampler(MediumBinding, *m_medium.imageView(), *m_medium.sampler(), VK_IMAGE_LAYOUT_GENERAL) &&
				set->writeCombinedImageSampler(SurroundingsBinding, *m_surroundings.imageView(), *m_surroundings.sampler(), VK_IMAGE_LAYOUT_GENERAL);

			if ( !isReady )
			{
				return false;
			}
		}

		return true;
	}

	void
	BlastFilms::buildPipelines (const std::string & declarations, const std::stop_token & stopToken) noexcept
	{
		std::string head{declarations};
		head += defineBinding("EMEN_FILM_BLOCK_BINDING", ImageBlockBinding);
		head += defineBinding("EMEN_FILM_MEDIUM_IMAGE_BINDING", MediumImageBinding);
		head += defineBinding("EMEN_FILM_SURROUNDINGS_IMAGE_BINDING", SurroundingsImageBinding);
		head += defineBinding("EMEN_FILM_LIGHT_IMAGE_BINDING", LightImageBinding);
		head += defineBinding("EMEN_FILM_ANSWER_IMAGE_BINDING", AnswerImageBinding);
		head += defineBinding("EMEN_FILM_MEDIUM_BINDING", MediumBinding);
		head += defineBinding("EMEN_FILM_SURROUNDINGS_BINDING", SurroundingsBinding);
		head += constant("EmMediumCells", MediumSize);
		head += constant("EmLightCells", LightSize);
		head += constant("EmImageSize", ImageSize);
		head += SmokeScatteringGLSL;
		head += ImageGLSL;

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

		m_mediumPipeline = build("BlastFilmMediumCS", head + MediumShaderMain);
		m_surroundingsPipeline = build("BlastFilmSurroundingsCS", head + SurroundingsShaderMain);
		m_imagePipeline = build("BlastFilmImageCS", head + ImageShaderMain);
	}

	void
	BlastFilms::requestStop () noexcept
	{
		m_job.requestStop();
	}

	IndirectPostProcessEffect::Readiness
	BlastFilms::readiness () const noexcept
	{
		using Readiness = IndirectPostProcessEffect::Readiness;

		/* NOTE: The job first: until it is over, the pipelines are its own. */
		if ( !m_job.finished() )
		{
			return Readiness::Preparing;
		}

		return m_mediumPipeline != nullptr && m_surroundingsPipeline != nullptr && m_imagePipeline != nullptr ? Readiness::Ready : Readiness::Failed;
	}

	void
	BlastFilms::destroy () noexcept
	{
		/* The job first: it writes the pipelines. */
		m_job.reset();

		m_mediumPipeline.reset();
		m_surroundingsPipeline.reset();
		m_imagePipeline.reset();
		m_descriptorSets.clear();
		m_descriptorPool = nullptr;
		m_blocks.clear();
		m_layout.reset();
		m_textures = {};
		m_surroundings.destroy();
		m_medium.destroy();
		m_films.clear();
		m_isReadable = false;
		m_isFull = false;
	}

	std::optional< uint32_t >
	BlastFilms::ask (const Look & look) noexcept
	{
		if ( auto * const film = std::ranges::find_if(m_films, [&look] (const Film & candidate) { return candidate.look.isSameAs(look); }); film != m_films.end() )
		{
			film->isAsked = true;
			film->idleFrames = 0;

			return film->taken == ImageCount ? std::optional{static_cast< uint32_t >(std::distance(m_films.begin(), film))} : std::nullopt;
		}

		/* Begun, and nobody waits for it any more: a look which is being changed leaves some at every frame. */
		auto * place = std::ranges::find_if(m_films, [] (const Film & film) { return film.taken < ImageCount && film.idleFrames >= DroppedAfter; });

		if ( place == m_films.end() && !m_films.full() && !m_isFull )
		{
			m_films.emplace_back();
			place = std::prev(m_films.end());
		}

		if ( place == m_films.end() )
		{
			place = std::ranges::max_element(m_films, {}, &Film::idleFrames);

			if ( place == m_films.end() || place->idleFrames < ReplacedAfter )
			{
				return std::nullopt;
			}
		}

		*place = Film{.look = look, .isAsked = true};

		return std::nullopt;
	}

	std::optional< uint32_t >
	BlastFilms::upcomingFilm () const noexcept
	{
		/* The one which is the furthest along: a film is only shown once it is whole. */
		std::optional< uint32_t > chosen;
		uint32_t furthest = 0;
		uint32_t place = 0;

		for ( const auto & film : m_films )
		{
			if ( film.taken < ImageCount && film.idleFrames < DroppedAfter && (!chosen.has_value() || film.taken > furthest) )
			{
				chosen = place;
				furthest = film.taken;
			}

			++place;
		}

		return chosen;
	}

	const BlastFilms::Look *
	BlastFilms::upcoming () const noexcept
	{
		const auto film = this->upcomingFilm();

		return film.has_value() ? &m_films[*film].look : nullptr;
	}

	void
	BlastFilms::ageFilms () noexcept
	{
		for ( auto & film : m_films )
		{
			if ( !std::exchange(film.isAsked, false) )
			{
				/* NOTE: A count which stops where it says all it has to. */
				film.idleFrames = std::min(film.idleFrames + 1U, ReplacedAfter);
			}
		}
	}

	bool
	BlastFilms::makeRoom (const CommandBuffer & commandBuffer, uint32_t film) noexcept
	{
		if ( film < m_textures.capacity )
		{
			return true;
		}

		/* Room for every film asked for so far: those which are announced come together. */
		const auto deepest = m_renderer.device()->physicalDevice()->propertiesVK10().limits.maxImageDimension3D / ImageCount;
		const auto capacity = std::min(static_cast< uint32_t >(m_films.size()), deepest);

		if ( film >= capacity )
		{
			return false;
		}

		auto textures = this->createTextures(capacity);

		if ( textures.light == nullptr )
		{
			return false;
		}

		const auto toLayout = [&] (const StorageTexture3D & texture, VkAccessFlags srcAccess, VkAccessFlags dstAccess, VkImageLayout oldLayout, VkImageLayout newLayout, VkPipelineStageFlags srcStage, VkPipelineStageFlags dstStage) {
			commandBuffer.pipelineBarrier(Sync::ImageMemoryBarrier{*texture.image(), srcAccess, dstAccess, oldLayout, newLayout}, srcStage, dstStage);
		};

		const auto moveTo = [&] (const std::shared_ptr< StorageTexture3D > & before, const StorageTexture3D & after) {
			if ( m_textures.capacity > 0 )
			{
				toLayout(*before, VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
				toLayout(after, 0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);

				constexpr VkImageSubresourceLayers Layers{.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1};

				commandBuffer.copyImage(*before->image(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, *after.image(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VkImageCopy{
					.srcSubresource = Layers,
					.srcOffset = {},
					.dstSubresource = Layers,
					.dstOffset = {},
					.extent = before->image()->createInfo().extent
				});

				toLayout(after, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
			}
			else
			{
				toLayout(after, 0, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
			}

			/* The frames in flight may still read the ones before. */
			m_renderer.deferredDestructor().retireObject(before);
		};

		moveTo(m_textures.light, *textures.light);
		moveTo(m_textures.answer, *textures.answer);

		m_textures = std::move(textures);

		return true;
	}

	bool
	BlastFilms::uploadImage (uint32_t place, const Inputs & inputs) const noexcept
	{
		const auto & film = m_films[place];
		const auto & shape = film.look.shape;
		const auto life = lifeOf(shape);
		const auto age = std::max(life * power(static_cast< float >(film.taken) / static_cast< float >(ImageCount - 1), TimeCurve), std::min(FirstAge, life));
		const auto moment = BlastField::momentAt(shape, age);
		const auto extent = extentOf(shape, moment);
		const auto card = cardAt(film.look, age);
		const auto [width, height] = halfSizesOf(extent);
		const auto middle = (extent.bottom + extent.top) * 0.5F;
		const auto isGrounded = isOnGround(shape);

		ImageBlock block;
		/* A radius of one metre, along the axes of the world: what the explosion holds is then a share of its radius. */
		block.volume.centerAndExtinction = {0.0F, 0.0F, 0.0F, moment.opticalThickness};
		block.volume.axisX = {1.0F, 0.0F, 0.0F, extent.half};
		block.volume.axisY = {0.0F, 1.0F, 0.0F, (extent.top - extent.bottom) * 0.5F};
		block.volume.axisZ = {0.0F, 0.0F, 1.0F, extent.half};
		block.volume.shape = {static_cast< float >(inputs.rampRow), 0.0F, film.look.glow.contrast, 1.0F};
		block.volume.look = {0.0F, 0.0F, film.look.glow.coldest, film.look.glow.hottest};
		block.volume.albedo = {film.look.smokeColor[X], film.look.smokeColor[Y], film.look.smokeColor[Z], 0.0F};

		block.blast.ball = {moment.radius, shape.groundContact, 1.0F, BlastField::depthOf(shape)};
		block.blast.centre = {moment.centre[X], moment.centre[Y], moment.centre[Z], shape.seed};
		block.blast.middle = {0.0F, middle, 0.0F, 0.0F};
		block.blast.normal = {shape.normal[X], shape.normal[Y], shape.normal[Z], 0.0F};
		block.blast.motion = {moment.roll, moment.stem, moment.drift, moment.erosion};
		block.blast.fire = {moment.heat, moment.jets, shape.jetCount, moment.streaks};
		block.blast.ring = {moment.ringRadius, moment.ringWidth, moment.dust, Graphics::BlastDustOpticalThickness};
		block.blast.dustColor = {film.look.dustColor[X], film.look.dustColor[Y], film.look.dustColor[Z], 0.0F};

		/* ⚠️ The same card as the one the film is shown on (cardAt()), and the same depth (BlastCardGLSL.hpp). */
		block.card = {card.halfWidth, card.halfHeight, (width * cosine(Pitch)) + (height * sine(Pitch)), isGrounded ? 0.0F : -BlastField::NoSurface};
		block.middle = {0.0F, isGrounded ? card.lift : moment.centre[Y], 0.0F, static_cast< float >((place * ImageCount) + film.taken)};
		block.angle = {cosine(Pitch), sine(Pitch), 0.0F, 0.0F};

		const auto & buffer = *m_blocks[m_renderer.currentFrameIndex()];
		auto * const target = buffer.mapMemoryAs< ImageBlock >(0, VK_WHOLE_SIZE);

		if ( target == nullptr )
		{
			return false;
		}

		*target = block;

		buffer.unmapMemory();
		buffer.noteHostWritten(sizeof(ImageBlock));

		return true;
	}

	bool
	BlastFilms::record (const CommandBuffer & commandBuffer, const Inputs & inputs) noexcept
	{
		const auto place = this->upcomingFilm();

		this->ageFilms();

		const auto toLayout = [&] (const StorageTexture3D & texture, VkAccessFlags srcAccess, VkAccessFlags dstAccess, VkImageLayout oldLayout, VkImageLayout newLayout, VkPipelineStageFlags srcStage, VkPipelineStageFlags dstStage) {
			commandBuffer.pipelineBarrier(Sync::ImageMemoryBarrier{*texture.image(), srcAccess, dstAccess, oldLayout, newLayout}, srcStage, dstStage);
		};

		if ( !place.has_value() )
		{
			if ( m_isReadable )
			{
				return true;
			}

			/* Nothing was ever filmed: the passes name the textures, and read nothing in them. */
			m_textures = this->createTextures(0);

			if ( m_textures.light == nullptr )
			{
				return false;
			}

			for ( const auto & texture : {m_textures.light, m_textures.answer} )
			{
				toLayout(*texture, 0, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
			}

			m_isReadable = true;

			return true;
		}

		const auto isWhole = [] (const SmokeLightGrid::Texture & texture) {
			return texture.image != nullptr && texture.view != nullptr && texture.sampler != nullptr;
		};

		if ( !isWhole(inputs.noise) || !isWhole(inputs.ramps) )
		{
			return false;
		}

		if ( !this->makeRoom(commandBuffer, *place) )
		{
			TraceWarning{TracerTag} << "There is no room for the film of one more explosion: it stays a volume. " << m_textures.capacity << " are kept.";

			/* Those which have no place in the textures are the last ones. */
			while ( m_films.size() > m_textures.capacity )
			{
				m_films.pop_back();
			}

			m_isFull = true;

			return m_isReadable;
		}

		m_isReadable = true;

		auto & film = m_films[*place];
		const auto & descriptorSet = *m_descriptorSets[m_renderer.currentFrameIndex()];

		if ( !this->uploadImage(*place, inputs) ||
			 !descriptorSet.writeCombinedImageSampler(NoiseBinding, *inputs.noise.image, *inputs.noise.view, *inputs.noise.sampler) ||
			 !descriptorSet.writeCombinedImageSampler(RampBinding, *inputs.ramps.image, *inputs.ramps.view, *inputs.ramps.sampler) ||
			 !descriptorSet.writeStorageImage(LightImageBinding, *m_textures.light->storageView()) ||
			 !descriptorSet.writeStorageImage(AnswerImageBinding, *m_textures.answer->storageView()) )
		{
			return false;
		}

		/* The frame before may still work on them. */
		for ( const auto * const texture : {&m_medium, &m_surroundings} )
		{
			toLayout(*texture, 0, VK_ACCESS_SHADER_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
		}

		/* The frame before may still show the other films, which stay as they are. */
		for ( const auto & texture : {m_textures.light, m_textures.answer} )
		{
			toLayout(*texture, 0, VK_ACCESS_SHADER_WRITE_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
		}

		commandBuffer.bind(descriptorSet, *m_layout, VK_PIPELINE_BIND_POINT_COMPUTE, 0);

		/* What a pass wrote, for the next one. */
		const auto finishPass = [&] {
			commandBuffer.pipelineBarrier(Sync::GlobalMemoryBarrier{VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT}, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
		};

		commandBuffer.bind(*m_mediumPipeline);
		commandBuffer.dispatch(MediumSize / GridGroupSize, MediumSize / GridGroupSize, MediumSize / GridGroupSize);
		finishPass();

		commandBuffer.bind(*m_surroundingsPipeline);
		commandBuffer.dispatch(LightSize / GridGroupSize, LightSize / GridGroupSize, LightSize / GridGroupSize);
		finishPass();

		commandBuffer.bind(*m_imagePipeline);
		commandBuffer.dispatch(ImageSize / ImageGroupSize, ImageSize / ImageGroupSize, 1);

		for ( const auto & texture : {m_textures.light, m_textures.answer} )
		{
			toLayout(*texture, VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
		}

		if ( ++film.taken == ImageCount )
		{
			TraceInfo{TracerTag} << "The film " << *place + 1U << " of an explosion is whole (" << (BlastFilms::isOnGround(film.look.shape) ? "on its ground" : "in the air") << ").";
		}

		return true;
	}

	bool
	BlastFilms::writeTo (const DescriptorSet & descriptorSet, uint32_t firstBinding) const noexcept
	{
		return
			m_isReadable &&
			descriptorSet.writeCombinedImageSampler(firstBinding, *m_textures.light->imageView(), *m_textures.light->sampler(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) &&
			descriptorSet.writeCombinedImageSampler(firstBinding + 1, *m_textures.answer->imageView(), *m_textures.answer->sampler(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
	}
}
