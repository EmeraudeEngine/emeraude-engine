/*
 * src/Graphics/Effects/Atmosphere/SmokeShadowGrid.hpp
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
#include <array>
#include <cstdint>
#include <memory>
#include <stop_token>
#include <vector>

/* Local inclusions for usages. */
#include "Graphics/Effects/Shared/BlastFieldGLSL.hpp" // IWYU pragma: keep (sizeof(BlastBlock): the complete type)
#include "Graphics/Effects/Shared/MediumVolumeGLSL.hpp" // IWYU pragma: keep (sizeof(MediumVolumeBlock): the complete type)
#include "Graphics/IndirectPostProcessEffect.hpp"
#include "ThreadPool.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics
	{
		class Renderer;
		class StorageTexture3D;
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
	 * @brief The smoke and the dust of the explosions as every lit surface reads them, to be shaded: on the ground and on the walls, from the sun and
	 * from the lamps.
	 * @note Owner decision (2026-12-26): the sun AND the lamps. A shadow map would be needed for each light; here the smoke itself is kept, coarse, and a
	 * lit point follows its own ray through it (`emSmokeShadow()`, Shared/SmokeShadowGLSL.hpp): one texture for every light.
	 * @note One compute pass, before the scene is drawn: 32 cells a side per explosion, four explosions in the four channels of a tile. An explosion casts
	 * its shadow in view or not.
	 * @note ⚠️ MaxCasters of them, the nearest ones: every light of a pixel looks through every one. With the 32 a frame may draw, the shadows alone took 27 ms.
	 * @note The same idea as the volumetric shadow maps of Unreal Engine's Heterogeneous Volumes, without a map per light. S. Hillaire, *Physically-based &
	 * Unified Volumetric Rendering in Frostbite*, SIGGRAPH 2015: the extinction kept in volumes around the participating media, read by the lights.
	 * @note ⚠️ What a ray tracer lights (indirect light, reflections), the shafts of light, the probes and the baked textures do not see this shadow.
	 */
	class EMEN_API SmokeShadowGrid final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SmokeShadowGrid"};

			/** @brief The cells a side of the box of an explosion. ⚠️ Mirrored in SmokeShadowGLSL. */
			static constexpr uint32_t GridSize{32};

			/** @brief How many explosions share a tile, one per channel. ⚠️ Mirrored in SmokeShadowGLSL. */
			static constexpr uint32_t ExplosionsPerTile{4};

			/** @brief The most explosions which cast a shadow on a frame. ⚠️ Mirrored in SmokeShadowGLSL. */
			static constexpr uint32_t MaxCasters{8};

			/** @brief The tiles, side by side. ⚠️ Mirrored in SmokeShadowGLSL. */
			static constexpr uint32_t TileCount{MaxCasters / ExplosionsPerTile};

			/** @brief What the smoke of a frame is written from (std140): the explosions, in view or not, one entry of each array at the same index. */
			struct EMEN_API Casters
			{
				/** @brief Their boxes, along the axes of the world. */
				std::array< MediumVolumeBlock, MaxCasters > boxes{};
				std::array< BlastBlock, MaxCasters > blasts{};
				/** @brief xyz = where the light an explosion gives stands, w = 1, or 0 when it gives none. */
				std::array< std::array< float, 4 >, MaxCasters > lights{};
				/** @brief The three rows of the transform from the main view to the world. */
				std::array< std::array< float, 4 >, 3 > viewToWorld{};
			};

			static_assert(sizeof(Casters) == (MaxCasters * (112 + 176 + 16)) + 48, "Casters must match the GLSL std140 block !");
			static_assert(sizeof(Casters) <= 16384, "Casters must fit the uniform range every device gives !");

			/** @brief The noise of the flames: the smoke is written with it. */
			struct EMEN_API Noise
			{
				const Vulkan::Image * image{nullptr};
				const Vulkan::ImageView * view{nullptr};
				const Vulkan::Sampler * sampler{nullptr};
			};

			/**
			 * @brief Constructs the grid.
			 * @param renderer A reference to the graphics renderer.
			 */
			explicit SmokeShadowGrid (Renderer & renderer) noexcept;

			SmokeShadowGrid (const SmokeShadowGrid & copy) noexcept = delete;
			SmokeShadowGrid (SmokeShadowGrid && copy) noexcept = delete;
			SmokeShadowGrid & operator= (const SmokeShadowGrid & copy) noexcept = delete;
			SmokeShadowGrid & operator= (SmokeShadowGrid && copy) noexcept = delete;

			/**
			 * @brief Destructs the grid: stops and waits for the job which builds the pipeline.
			 */
			~SmokeShadowGrid ();

			/**
			 * @brief Creates the textures and the blocks, and starts the job which builds the pipeline.
			 * @return bool
			 */
			[[nodiscard]]
			bool create () noexcept;

			/** @brief Destroys everything. */
			void destroy () noexcept;

			/** @brief Asks the job to stop, without waiting for it. */
			void requestStop () noexcept;

			/** @brief Returns whether the job gave the pipeline. */
			[[nodiscard]]
			IndirectPostProcessEffect::Readiness readiness () const noexcept;

			/**
			 * @brief Uploads the explosions of a frame [RENDER THREAD]. Once it answered true, record() writes them.
			 * @pre readiness() is Ready.
			 * @param casters A reference to the explosions.
			 * @param count How many there are. @pre At most MaxCasters.
			 * @param noise A reference to the noise of the flames.
			 * @return bool False when nothing may be read of the grid on this frame, 0 explosion included.
			 */
			[[nodiscard]]
			bool upload (const Casters & casters, uint32_t count, const Noise & noise) noexcept;

			/**
			 * @brief Records what writes the smoke uploaded on this frame, outside any render pass, before the first surface which reads it [RENDER THREAD].
			 * @param commandBuffer A reference to the command buffer.
			 */
			void record (const Vulkan::CommandBuffer & commandBuffer) noexcept;

			/** @brief Returns whether there is something to record. */
			[[nodiscard]]
			bool
			isPending () const noexcept
			{
				return m_pendingCount > 0;
			}

			/** @brief Returns what the smoke stops, in 1/m; null before create(). */
			[[nodiscard]]
			const std::shared_ptr< StorageTexture3D > &
			density () const noexcept
			{
				return m_density;
			}

			/** @brief Returns where the explosions stand; null before create(). */
			[[nodiscard]]
			const std::shared_ptr< StorageTexture3D > &
			boxes () const noexcept
			{
				return m_boxes;
			}

		private:

			/**
			 * @brief Creates the layout, the descriptor sets and the blocks.
			 * @return bool
			 */
			[[nodiscard]]
			bool createBindings () noexcept;

			/**
			 * @brief Builds the pipeline [THREAD POOL].
			 * @param stopToken A reference to the stop token.
			 */
			void buildPipeline (const std::stop_token & stopToken) noexcept;

			Renderer & m_renderer;
			/* Shared with the bindless set of the scene, which reads them by slot. */
			std::shared_ptr< StorageTexture3D > m_density;
			std::shared_ptr< StorageTexture3D > m_boxes;
			std::vector< std::unique_ptr< Vulkan::UniformBufferObject > > m_casterUBOs;
			std::shared_ptr< Vulkan::DescriptorPool > m_descriptorPool;
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_descriptorSets;
			std::shared_ptr< Vulkan::PipelineLayout > m_layout;
			/* Written by the job: never read before readiness() answers Ready. */
			std::unique_ptr< Vulkan::ComputePipeline > m_pipeline;
			/* The explosions uploaded and not recorded yet. RENDER THREAD. */
			uint32_t m_pendingCount{0};
			/* Builds the pipeline. The last member: its destruction stops and waits for the job, which writes the others. */
			Base::TaskHandle m_job;
	};
}
