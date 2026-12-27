/*
 * src/Graphics/Effects/Atmosphere/SmokeLightGrid.hpp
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
#include <span>
#include <stop_token>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for usages. */
#include "Graphics/Effects/Shared/MediumVolumeGLSL.hpp"
#include "Graphics/Effects/Shared/SmokeLightGLSL.hpp" // IWYU pragma: keep (sizeof(SmokeLampBlocks): the complete type)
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
		class Renderer;
		struct BlastBlock;
	}

	namespace Scenes
	{
		class LightSet;

		namespace Component
		{
			class AbstractLightEmitter;
		}
	}

	namespace Vulkan
	{
		class CommandBuffer;
		class ComputePipeline;
		class DescriptorPool;
		class DescriptorSet;
		class Image;
		class ImageView;
		class PipelineLayout;
		class Sampler;
		class UniformBufferObject;
	}
}

namespace EmEn::Graphics::Effects::Atmosphere
{
	/**
	 * @brief The light inside the smoke and the dust of the explosions: what the lamps, the fire, the sky, the ground and the sun send to every
	 * place of them, through the smoke which stands in between.
	 * @note Owner decision (2026-12-26): a small grid of light per explosion, written by compute shaders at every frame, read once per step
	 * by the march (VolumetricMedia). Its cost does not depend on the size of the explosion on screen.
	 * @note Three passes per explosion, in the order of the frame:
	 *  1. the MEDIUM: how much the smoke and the dust stop the light and how much the fire gives, on 32 cells a side;
	 *  2. the FIRE: gathered in 64 sources, each where its light is;
	 *  3. the LIGHT, on 16 cells a side: a ray toward every lamp, every source of the fire, the sun, and 14 directions around.
	 * The two grids of the first ones serve a few explosions at a time, one group after the other; those of the third one are what the march
	 * reads: one place for each explosion.
	 * @note The idea of a coarse grid of light beside a fine march: M. Wrenninge, C. Kulla, V. Lundqvist, *Oz: The Great and Volumetric*,
	 * SIGGRAPH 2013 Talks, for the light scattered several times (its attenuations by octaves); S. Hillaire, *Physically-based & Unified
	 * Volumetric Rendering in Frostbite*, SIGGRAPH 2015, for the step which keeps the energy. Unreal Engine's Heterogeneous Volumes keep a
	 * lighting cache of the same kind.
	 * @note ⚠️ A lamp lights the smoke through a wall, as every lamp without a shadow does for the objects; so does one which casts a shadow. The smoke
	 * shades the scene through another grid, SmokeShadowGrid.
	 */
	class EMEN_API SmokeLightGrid final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SmokeLightGrid"};

			/** @brief The cells a side of the grid of the medium. */
			static constexpr uint32_t MediumSize{32};

			/** @brief The cells a side of the grid of light. ⚠️ Mirrored in SmokeLightGLSL. */
			static constexpr uint32_t LightSize{16};

			/** @brief The sources of the fire, a side. */
			static constexpr uint32_t FireSize{4};

			/** @brief How many explosions are lit together: what the grids of the medium and of the fire hold. */
			static constexpr uint32_t BatchSize{8};

			/** @brief How many explosions stand side by side in the textures of the light. ⚠️ Mirrored in SmokeLightGLSL. */
			static constexpr uint32_t ColumnCount{8};

			/** @brief The light a volume gives to the scene, and how large it is: a lamp for the smoke of the others. */
			struct EMEN_API Companion
			{
				/** @brief The light, to tell it from the others: ⚠️ never read through. */
				const Scenes::Component::AbstractLightEmitter * light{nullptr};
				/** @brief The size of the fire, in metres: nothing is lit from nearer. */
				float fireRadius{0.0F};
			};

			/** @brief The explosions of a frame, one entry of each at the same index. */
			struct EMEN_API Volumes
			{
				std::span< const MediumVolumeBlock > boxes;
				/** @brief All zero for a flame. gatherLamps() writes how many lamps each one takes. */
				std::span< BlastBlock > blasts;
				/** @brief The own light of each: its fire is in its grid already. */
				std::span< const Scenes::Component::AbstractLightEmitter * const > ownLights;
			};

			/** @brief What the lamps of a frame are read with. */
			struct EMEN_API LampView
			{
				/** @brief The scene's lights, or nullptr. */
				const Scenes::LightSet * lightSet{nullptr};
				/** @brief The render state slot latched by the frame. */
				uint32_t readStateIndex{0};
				/** @brief The scale of the scene colour. */
				float preExposure{1.0F};
				/** @brief Where the frame is seen from: a lamp ends at its draw distance. */
				Base::Math::Vector< 3, float > viewPosition;
			};

			/** @brief A texture the shaders read. */
			struct EMEN_API Texture
			{
				const Vulkan::Image * image{nullptr};
				const Vulkan::ImageView * view{nullptr};
				const Vulkan::Sampler * sampler{nullptr};
			};

			/** @brief What the shaders read besides the grids: the frame's own. Nothing is recorded when one is missing. */
			struct EMEN_API Inputs
			{
				/** @brief The block of the frame. */
				const Vulkan::UniformBufferObject * frame{nullptr};
				/** @brief The noise of the flames. */
				Texture noise;
				/** @brief The colours of the fires. */
				Texture ramps;
				/** @brief How many points a ray toward a lamp reads. */
				uint32_t stepCount{0};
			};

			/** @brief The bindings the declarations of the caller name: the noise of the flames, the ramps, the block of the frame. */
			static constexpr uint32_t NoiseBinding{0};
			static constexpr uint32_t RampBinding{1};
			static constexpr uint32_t FrameBinding{2};

			/**
			 * @brief Constructs the grids.
			 * @param renderer A reference to the graphics renderer.
			 */
			explicit SmokeLightGrid (Renderer & renderer) noexcept;

			SmokeLightGrid (const SmokeLightGrid & copy) noexcept = delete;
			SmokeLightGrid (SmokeLightGrid && copy) noexcept = delete;
			SmokeLightGrid & operator= (const SmokeLightGrid & copy) noexcept = delete;
			SmokeLightGrid & operator= (SmokeLightGrid && copy) noexcept = delete;

			/**
			 * @brief Destructs the grids: stops and waits for the job which builds the pipelines.
			 */
			~SmokeLightGrid ();

			/**
			 * @brief Creates the textures and the blocks, and starts the job which builds the pipelines.
			 * @param declarations The GLSL of what the shaders read of the frame, from `#version` on: the volumes, their fields, the block, on the
			 * bindings above, `combustionGlow()`, `combustionScale()` and `lightAround()`.
			 * @return bool
			 */
			[[nodiscard]]
			bool create (std::string declarations) noexcept;

			/** @brief Destroys everything. */
			void destroy () noexcept;

			/** @brief Asks the job to stop, without waiting for it. */
			void requestStop () noexcept;

			/** @brief Returns whether the job gave the pipelines. */
			[[nodiscard]]
			IndirectPostProcessEffect::Readiness readiness () const noexcept;

			/**
			 * @brief Chooses the lamps of every explosion, the strongest ones on its smoke, and uploads them [RENDER THREAD].
			 * @param volumes The explosions of the frame, written in their final order.
			 * @param companions The lights every volume of the scene gives, in view or not.
			 * @param view A reference to what the lamps are read with.
			 * @return bool False when the lamps could not be uploaded.
			 */
			[[nodiscard]]
			bool gatherLamps (const Volumes & volumes, std::span< const Companion > companions, const LampView & view) noexcept;

			/**
			 * @brief Records what lights the explosions gatherLamps() was given, outside any render pass [RENDER THREAD].
			 * @note Without an explosion it only makes the textures readable, once: the march binds them for a flame alone too.
			 * @pre readiness() is Ready.
			 * @param commandBuffer A reference to the command buffer.
			 * @param inputs A reference to what the shaders read.
			 * @return bool False when nothing may be read of the grids.
			 */
			[[nodiscard]]
			bool record (const Vulkan::CommandBuffer & commandBuffer, const Inputs & inputs) noexcept;

			/**
			 * @brief Writes the grids and the lamps of the frame into the set of a march.
			 * @param descriptorSet A reference to the set.
			 * @param lightBinding The binding of the light; the one of the openings comes right after.
			 * @param lampBinding The binding of the lamps.
			 * @return bool
			 */
			[[nodiscard]]
			bool writeTo (const Vulkan::DescriptorSet & descriptorSet, uint32_t lightBinding, uint32_t lampBinding) const noexcept;

		private:

			/**
			 * @brief Creates the layout, the descriptor sets and the blocks of the lamps.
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

			Renderer & m_renderer;
			/* What the smoke stops (alpha) and what its fire gives (rgb). */
			StorageTexture3D m_medium{"SmokeMedium", {MediumSize * BatchSize, MediumSize, MediumSize}, VK_FORMAT_R16G16B16A16_SFLOAT};
			/* The sources of the fire: their light in the front half of the depth, their places in the other one. */
			StorageTexture3D m_fire{"SmokeFire", {FireSize * BatchSize, FireSize, FireSize * 2}, VK_FORMAT_R16G16B16A16_SFLOAT};
			StorageTexture3D m_light{"SmokeLight", {LightSize * ColumnCount, LightSize * (MaxCombustionVolumes / ColumnCount), LightSize}, VK_FORMAT_R16G16B16A16_SFLOAT};
			StorageTexture3D m_openings{"SmokeOpenings", {LightSize * ColumnCount, LightSize * (MaxCombustionVolumes / ColumnCount), LightSize}, VK_FORMAT_R8G8B8A8_UNORM};
			std::vector< std::unique_ptr< Vulkan::UniformBufferObject > > m_lampUBOs;
			std::shared_ptr< Vulkan::DescriptorPool > m_descriptorPool;
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_descriptorSets;
			std::shared_ptr< Vulkan::PipelineLayout > m_layout;
			/* Written by the job: never read before readiness() answers Ready. */
			std::unique_ptr< Vulkan::ComputePipeline > m_mediumPipeline;
			std::unique_ptr< Vulkan::ComputePipeline > m_firePipeline;
			std::unique_ptr< Vulkan::ComputePipeline > m_lightPipeline;
			/* The explosions of the frame, by index, then those of them which are marched: the others are drawn by their film alone, which needs
			 * lamps but no grid. RENDER THREAD. */
			Base::StaticVector< uint32_t, MaxCombustionVolumes > m_explosions;
			Base::StaticVector< uint32_t, MaxCombustionVolumes > m_marched;
			/* The textures of the light were written once at least. */
			bool m_isReadable{false};
			/* Builds the pipelines. The last member: its destruction stops and waits for the job, which writes the others. */
			Base::TaskHandle m_job;
	};
}
