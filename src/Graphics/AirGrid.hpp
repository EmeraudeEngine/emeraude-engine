/*
 * src/Graphics/AirGrid.hpp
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
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stop_token>
#include <vector>

/* Local inclusions for usages. */
#include "ThreadPool.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics
	{
		struct AirDescription;
		class FrameView;
		class Renderer;
		class StorageTexture3D;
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

namespace EmEn::Graphics
{
	/**
	 * @brief The air between the eye and any point of the view, for what floats before the surfaces: the sprites blended over the scene (a smoke, a
	 * flame, a spark) read it at their own distance when they are drawn (Effects/Shared/AirGridGLSL.hpp).
	 * @note Owner decision (2026-12-27): "Chaque particule calcule sa propre brume, comme Unreal et Unity". Those two integrate the light in such a grid
	 * from one cell to the next over several frames; here one compute pass marches every column from the eye, with the very air the passes of the chain
	 * lay over the surfaces (AirDescription), and nothing is kept from the frame before.
	 * @note S. Hillaire, *Physically-based & Unified Volumetric Rendering in Frostbite*, SIGGRAPH 2015: the integration of a step. B. Wronski, *Volumetric
	 * Fog*, SIGGRAPH 2014: the grid.
	 * @note Nothing is created before the first frame which asks for it. RENDER THREAD.
	 */
	class EMEN_API AirGrid final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"AirGrid"};

			/**
			 * @brief Constructs the grid.
			 * @param renderer A reference to the graphics renderer.
			 */
			explicit AirGrid (Renderer & renderer) noexcept;

			AirGrid (const AirGrid & copy) noexcept = delete;
			AirGrid (AirGrid && copy) noexcept = delete;
			AirGrid & operator= (const AirGrid & copy) noexcept = delete;
			AirGrid & operator= (AirGrid && copy) noexcept = delete;

			/**
			 * @brief Destructs the grid: stops and waits for the job which builds the pipelines.
			 */
			~AirGrid ();

			/**
			 * @brief Returns the grid once it can be written, and creates it on the first call.
			 * @return std::shared_ptr< StorageTexture3D > Null while the pipelines are being built, or when the creation failed.
			 */
			[[nodiscard]]
			std::shared_ptr< StorageTexture3D > request () noexcept;

			/**
			 * @brief Records what writes the grid, outside any render pass, before the first sprite which reads it.
			 * @pre request() gave the grid on this frame.
			 * @param commandBuffer A reference to the command buffer.
			 * @param frameView A reference to the main view of the frame.
			 * @param air A reference to the air of the frame. One without fog nor haze writes a clear air.
			 * @param reach How far the grid goes, in metres of depth. @pre Above zero.
			 */
			void record (const Vulkan::CommandBuffer & commandBuffer, const FrameView & frameView, const AirDescription & air, float reach) noexcept;

			/** @brief Destroys everything. */
			void destroy () noexcept;

		private:

			/** @brief One pipeline for each fog (AirDescription::Fog), without the haze, then with it. */
			static constexpr size_t PipelineCount{6};

			/**
			 * @brief Creates the texture and the blocks, and starts the job which builds the pipelines.
			 * @return bool
			 */
			[[nodiscard]]
			bool create () noexcept;

			/**
			 * @brief Creates the layout, the descriptor sets and the blocks.
			 * @return bool
			 */
			[[nodiscard]]
			bool createBindings () noexcept;

			/**
			 * @brief Builds the pipelines [THREAD POOL].
			 * @param stopToken A reference to the stop token.
			 */
			void buildPipelines (const std::stop_token & stopToken) noexcept;

			/**
			 * @brief Writes the air of the frame in its block, and binds what it is read from.
			 * @param frameIndex The frame in flight.
			 * @param frameView A reference to the main view of the frame.
			 * @param air A reference to the air of the frame.
			 * @param reach How far the grid goes, in metres of depth.
			 * @return bool False when the air cannot be read on this frame.
			 */
			[[nodiscard]]
			bool writeInputs (uint32_t frameIndex, const FrameView & frameView, const AirDescription & air, float reach) const noexcept;

			Renderer & m_renderer;
			/* Shared with the bindless set of the scene, which reads it by slot. */
			std::shared_ptr< StorageTexture3D > m_grid;
			std::vector< std::unique_ptr< Vulkan::UniformBufferObject > > m_airUBOs;
			std::vector< std::unique_ptr< Vulkan::UniformBufferObject > > m_cascadeUBOs;
			std::shared_ptr< Vulkan::DescriptorPool > m_descriptorPool;
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_descriptorSets;
			std::shared_ptr< Vulkan::PipelineLayout > m_layout;
			/* Written by the job: never read before it is over. */
			std::array< std::unique_ptr< Vulkan::ComputePipeline >, PipelineCount > m_pipelines;
			/* The creation failed: it is not tried again. */
			bool m_failed{false};
			/* Builds the pipelines. The last member: its destruction stops and waits for the job, which writes the others. */
			Base::TaskHandle m_job;
	};
}
