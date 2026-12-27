/*
 * src/Graphics/Effects/Atmosphere/BlastFilms.hpp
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

#pragma once

/* Project configuration. */
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <cstdint>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for usages. */
#include "Graphics/BlastField.hpp"
#include "Graphics/Effects/Atmosphere/SmokeLightGrid.hpp"
#include "Graphics/IndirectPostProcessEffect.hpp"
#include "Graphics/StorageTexture3D.hpp"
#include "Math/Vector.hpp"
#include "StaticVector.hpp"
#include "ThreadPool.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics
	{
		class EmissionRampResource;
		class Renderer;
	}

	namespace Vulkan
	{
		class CommandBuffer;
		class ComputePipeline;
		class DescriptorPool;
		class DescriptorSet;
		class PipelineLayout;
		class UniformBufferObject;
	}
}

namespace EmEn::Graphics::Effects::Atmosphere
{
	/**
	 * @brief The light version of the explosions: each look is filmed once by the engine itself, its own volume marched from the side into a
	 * few images, then replayed on a card turned to the eye.
	 * @note Owner decision (2026-12-27): the largest explosions on screen stay volumes, the others are drawn by their film. Nothing is
	 * prepared by an artist, and a look which changes is filmed again.
	 * @note An explosion is a closed form of its age where every length is a share of its radius (BlastField): ONE film serves every size.
	 * A texel holds no picture but what the picture is made of, so a card is lit like the smoke it stands for:
	 *  - the light of the fire which leaves it, with what the smoke sends back of it, over the light of the hottest soot;
	 *  - what it hides;
	 *  - what it sends back of a light which comes along each of the six axes, what stands in between counted;
	 *  - the share of the dust in that, and how far in front of the card it stands.
	 * @note The idea of keeping what a smoke sends back of a light from each axis: the six-way lighting of the smoke sprites (R. Geary,
	 * V. Schneider and others in the visual effects of the games since 2015; Unity's VFX Graph and Unreal Engine 5 both draw such sprites, which an
	 * artist bakes in another program). Here the engine films them.
	 * @note Three compute passes for one image, one image per frame: the medium on 32 cells a side, what the light finds through it on 16 cells a
	 * side, then a ray for each texel.
	 */
	class EMEN_API BlastFilms final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"BlastFilms"};

			/** @brief The texels a side of an image. */
			static constexpr uint32_t ImageSize{96};

			/** @brief The images of a film: closer to each other at the start. */
			static constexpr uint32_t ImageCount{48};

			/** @brief The most films held at once: past them, the one asked for the longest ago gives its place. */
			static constexpr uint32_t MaxFilms{8};

			/** @brief The cells a side of the grid of the medium, and of the one of the light. */
			static constexpr uint32_t MediumSize{32};
			static constexpr uint32_t LightSize{16};

			/** @brief The angle a film is taken from, above the horizon, in radians: five degrees. */
			static constexpr float Pitch{0.0872664626F};

			/** @brief How far the eye may stand from the axis of a card before it leans, in radians: an eighth of a turn. */
			static constexpr float LargestAngle{0.785398163F};

			/** @brief The samplers a pass which draws the cards binds (writeTo()). */
			static constexpr uint32_t SamplerCount{2};

			/** @brief The bindings the declarations of the caller name: the noise of the flames, the ramps. */
			static constexpr uint32_t NoiseBinding{0};
			static constexpr uint32_t RampBinding{1};

			/** @brief What is filmed: whatever changes the picture of an explosion but its size, its seed, its power and its place. */
			struct EMEN_API Look
			{
				/** @brief Without a seed nor a flash, against a flat ground or in the air (lookOf()). */
				BlastField::Shape shape;
				BlastField::Glow glow;
				/** @brief The artist's ramp, null for the black body. */
				std::shared_ptr< EmissionRampResource > ramp;
				/** @brief The share of the light around the smoke, then the dust, send back, in linear sRGB. */
				Base::Math::Vector< 3, float > smokeColor;
				Base::Math::Vector< 3, float > dustColor;

				/**
				 * @brief Returns whether another look gives the same film.
				 * @param other A reference to the other look.
				 * @return bool
				 */
				[[nodiscard]]
				bool isSameAs (const Look & other) const noexcept;
			};

			/** @brief The card of a film at an age. Lengths in radii of the explosion. */
			struct EMEN_API Card
			{
				/** @brief The place in the film, in images, in [0, ImageCount - 1]. */
				float image{0.0F};
				float halfWidth{0.0F};
				float halfHeight{0.0F};
				/** @brief How far its middle stands over what it turns around: the ground under the explosion, or 0 around the centre of the ball. */
				float lift{0.0F};
			};

			/** @brief What the shaders read besides their own. Nothing is recorded when one is missing. */
			struct EMEN_API Inputs
			{
				/** @brief The noise of the flames. */
				SmokeLightGrid::Texture noise;
				/** @brief The colours of the fires. */
				SmokeLightGrid::Texture ramps;
				/** @brief The row of the ramp of upcoming(). */
				uint32_t rampRow{0};
			};

			/**
			 * @brief Constructs an empty library.
			 * @param renderer A reference to the graphics renderer.
			 */
			explicit BlastFilms (Renderer & renderer) noexcept;

			BlastFilms (const BlastFilms & copy) noexcept = delete;
			BlastFilms (BlastFilms && copy) noexcept = delete;
			BlastFilms & operator= (const BlastFilms & copy) noexcept = delete;
			BlastFilms & operator= (BlastFilms && copy) noexcept = delete;

			/**
			 * @brief Destructs the library: stops and waits for the job which builds the pipelines.
			 */
			~BlastFilms ();

			/**
			 * @brief Returns the look a film is taken of, for an explosion.
			 * @note Against a ground or nearly one, the explosion stands on it. Against a wall or a ceiling, and in the air, the film shows a whole
			 * ball: the scene hides what goes into the wall, and the dust which flies along it is not there.
			 * @param shape A reference to the shape of the explosion.
			 * @param glow A reference to how its soot glows.
			 * @param ramp The artist's ramp, null for the black body.
			 * @param smokeColor A reference to the colour of the smoke.
			 * @param dustColor A reference to the colour of the dust.
			 * @return Look
			 */
			[[nodiscard]]
			static Look lookOf (const BlastField::Shape & shape, const BlastField::Glow & glow, std::shared_ptr< EmissionRampResource > ramp, const Base::Math::Vector< 3, float > & smokeColor, const Base::Math::Vector< 3, float > & dustColor) noexcept;

			/**
			 * @brief Returns whether an explosion is filmed on its ground, not as a whole ball.
			 * @param shape A reference to the shape of the explosion.
			 * @return bool
			 */
			[[nodiscard]]
			static bool isOnGround (const BlastField::Shape & shape) noexcept;

			/**
			 * @brief Returns the card of a film at an age.
			 * @param look A reference to the look.
			 * @param age The age, in natural times.
			 * @return Card
			 */
			[[nodiscard]]
			static Card cardAt (const Look & look, float age) noexcept;

			/**
			 * @brief Creates the grids and the blocks, and starts the job which builds the pipelines.
			 * @param declarations The GLSL of what the shaders read of an explosion, from `#version` on: `EmCloud`, `EmBlast`, `emBlastField()` and
			 * `combustionGlow()`, on the bindings above.
			 * @return bool
			 */
			[[nodiscard]]
			bool create (std::string declarations) noexcept;

			/** @brief Destroys everything, the films included. */
			void destroy () noexcept;

			/** @brief Asks the job to stop, without waiting for it. */
			void requestStop () noexcept;

			/** @brief Returns whether the job gave the pipelines. */
			[[nodiscard]]
			IndirectPostProcessEffect::Readiness readiness () const noexcept;

			/**
			 * @brief Asks for the film of a look [RENDER THREAD]: every frame it may be shown, or it ends by giving its place.
			 * @param look A reference to the look.
			 * @return std::optional< uint32_t > The place of the film, once it is whole. Until then it is taken as soon as there is room.
			 */
			std::optional< uint32_t > ask (const Look & look) noexcept;

			/**
			 * @brief Returns the look the next image is taken of [RENDER THREAD].
			 * @return const Look * Nullptr when there is nothing to film.
			 */
			[[nodiscard]]
			const Look * upcoming () const noexcept;

			/**
			 * @brief Records what takes the next image, outside any render pass, once per rendered frame [RENDER THREAD].
			 * @note Without anything to film it only makes the textures readable, once: the passes which draw the cards bind them anyway.
			 * @pre readiness() is Ready.
			 * @param commandBuffer A reference to the command buffer.
			 * @param inputs A reference to what the shaders read.
			 * @return bool False when an image could not be taken.
			 */
			[[nodiscard]]
			bool record (const Vulkan::CommandBuffer & commandBuffer, const Inputs & inputs) noexcept;

			/** @brief Returns whether the textures of the films may be bound. */
			[[nodiscard]]
			bool
			isReadable () const noexcept
			{
				return m_isReadable;
			}

			/**
			 * @brief Returns where an image stands in the depth of the textures, in texels: what the shaders read an explosion at.
			 * @param film The place of the film.
			 * @param image The place in the film, in images, in [0, ImageCount - 1].
			 * @return float
			 */
			[[nodiscard]]
			static
			float
			sliceOf (uint32_t film, float image) noexcept
			{
				return static_cast< float >(film * ImageCount) + image + 0.5F;
			}

			/**
			 * @brief Writes the films into the set of a pass which draws the cards.
			 * @param descriptorSet A reference to the set.
			 * @param firstBinding The first of the SamplerCount bindings.
			 * @return bool
			 */
			[[nodiscard]]
			bool writeTo (const Vulkan::DescriptorSet & descriptorSet, uint32_t firstBinding) const noexcept;

		private:

			/** @brief A film, whole or not. */
			struct Film
			{
				Look look;
				/** @brief The images taken so far. */
				uint32_t taken{0};
				/** @brief How many images were recorded, of any film, since it was asked for. */
				uint32_t idleFrames{0};
				/** @brief Asked for since the last record(). */
				bool isAsked{false};
			};

			/** @brief The two textures of the films. */
			struct Textures
			{
				/** @brief rgb = the light of the fire, a = what is hidden. */
				std::shared_ptr< StorageTexture3D > light;
				/** @brief Two images one over the other: what is sent back along +X, -X, +Y, -Y; then along +Z, -Z, the share of the dust and how
				 * far in front of the card it stands, both times what is hidden. */
				std::shared_ptr< StorageTexture3D > answer;
				/** @brief How many films they hold. */
				uint32_t capacity{0};
			};

			/**
			 * @brief Creates the textures for a number of films.
			 * @param capacity The number; 0 for a single texel, which is only there to be bound.
			 * @return Textures Both null when one could not be created.
			 */
			[[nodiscard]]
			Textures createTextures (uint32_t capacity) const noexcept;

			/**
			 * @brief Creates the layout, the descriptor sets and the blocks.
			 * @return bool
			 */
			[[nodiscard]]
			bool createBindings () noexcept;

			/**
			 * @brief Builds the three pipelines [THREAD POOL].
			 * @param declarations A reference to the declarations given to create().
			 * @param stopToken A reference to the stop token.
			 */
			void buildPipelines (const std::string & declarations, const std::stop_token & stopToken) noexcept;

			/**
			 * @brief Returns the place of the film the next image is taken of.
			 * @return std::optional< uint32_t >
			 */
			[[nodiscard]]
			std::optional< uint32_t > upcomingFilm () const noexcept;

			/** @brief Counts how long ago each film was asked for, and drops the ones nobody waits for any more. */
			void ageFilms () noexcept;

			/**
			 * @brief Makes room for a film, and keeps those which are there.
			 * @param commandBuffer A reference to the command buffer.
			 * @param film The place of the film.
			 * @return bool
			 */
			[[nodiscard]]
			bool makeRoom (const Vulkan::CommandBuffer & commandBuffer, uint32_t film) noexcept;

			/**
			 * @brief Uploads what the shaders read of an image.
			 * @param place The place of its film.
			 * @param inputs A reference to what the shaders read besides: the row of its ramp.
			 * @return bool
			 */
			[[nodiscard]]
			bool uploadImage (uint32_t place, const Inputs & inputs) const noexcept;

			Renderer & m_renderer;
			/* What the smoke stops (alpha) and what its fire gives (rgb), for the image being taken. */
			StorageTexture3D m_medium{"BlastFilmMedium", {MediumSize, MediumSize, MediumSize}, VK_FORMAT_R16G16B16A16_SFLOAT};
			/* Three grids one behind the other: the light of the fire a point receives; how open it is along +X, -X, +Y, -Y; along +Z, -Z. */
			StorageTexture3D m_surroundings{"BlastFilmSurroundings", {LightSize, LightSize, LightSize * 3}, VK_FORMAT_R16G16B16A16_SFLOAT};
			Textures m_textures;
			std::vector< std::unique_ptr< Vulkan::UniformBufferObject > > m_blocks;
			std::shared_ptr< Vulkan::DescriptorPool > m_descriptorPool;
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_descriptorSets;
			std::shared_ptr< Vulkan::PipelineLayout > m_layout;
			/* Written by the job: never read before readiness() answers Ready. */
			std::unique_ptr< Vulkan::ComputePipeline > m_mediumPipeline;
			std::unique_ptr< Vulkan::ComputePipeline > m_surroundingsPipeline;
			std::unique_ptr< Vulkan::ComputePipeline > m_imagePipeline;
			/* RENDER THREAD. The place of a film here is its place in the textures. */
			Base::StaticVector< Film, MaxFilms > m_films;
			/* The textures were written once at least. */
			bool m_isReadable{false};
			/* The room for one more film was refused: said once, never tried again. */
			bool m_isFull{false};
			/* Builds the pipelines. The last member: its destruction stops and waits for the job, which writes the others. */
			Base::TaskHandle m_job;
	};
}
