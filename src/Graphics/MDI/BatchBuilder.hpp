/*
 * src/Graphics/MDI/BatchBuilder.hpp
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
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

/* Local inclusions for usages. */
#include "Scenes/RenderBatch.hpp"

namespace EmEn::Vulkan
{
	class CommandBuffer;
	class DeferredDestructor;
	class DescriptorSet;
	class Device;
	class IndirectBuffer;
}

namespace EmEn::Saphir
{
	class Program;
}

namespace EmEn::Graphics
{
	namespace RenderTarget
	{
		class Abstract;
	}

	namespace Renderable
	{
		class Abstract;
	}

	class BindlessTextureManager;
}

namespace EmEn::Graphics::MDI
{
	/**
	 * @brief The draws of one frame through the multi-draw indirect path, published for the console.
	 */
	struct EMEN_API Statistics final
	{
		/** @brief vkCmdDrawIndexedIndirect calls recorded. */
		uint32_t indirectCalls{0};
		/** @brief Objects drawn by those calls. */
		uint32_t indirectDraws{0};
		/** @brief Objects drawn one by one (render()), because they cannot join a batch or are alone in theirs. */
		uint32_t individualDraws{0};
		/** @brief Objects of a batch drawn one by one because the indirect buffer could not grow. */
		uint32_t refusedDraws{0};
		/** @brief The indirect commands the buffer of the frame holds. */
		uint32_t commandCapacity{0};
	};

	/**
	 * @brief Draws the unlit opaque render list through multi-draw indirect: consecutive draws that share everything
	 * but their model matrix become ONE vkCmdDrawIndexedIndirect with the regular program.
	 *
	 * The regular program already reads each model matrix (and the previous one, for the motion vectors) from the
	 * scene's InstanceTransforms SSBO, at the slot the draw's firstInstance gives. An indirect command carries its
	 * own firstInstance, so a batch is the regular draws of several instances with one bind of the pipeline, the
	 * geometry, the push constants and the descriptor sets. What cannot share them is drawn exactly as without MDI,
	 * in the order of the list (RenderableInstance::Abstract::indirectDrawProgram()).
	 *
	 * The indirect commands are frame-linear: every render() of a frame (render-to-textures, then the views)
	 * appends to the buffer of that frame in flight, which grows when needed — the previous one is retired through
	 * the deferred destructor, still read by the draws already recorded. beginFrame() rewinds it.
	 *
	 * @note RENDER thread only, except lastFrameStatistics() (any thread).
	 */
	class EMEN_API BatchBuilder final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"MDIBatchBuilder"};

			/** @brief The indirect commands each frame in flight holds at first (20 KiB). */
			static constexpr uint32_t InitialCommandCapacity{1024};

			/**
			 * @brief Constructs an MDI batch builder.
			 * @param device A reference to the Vulkan device smart pointer.
			 * @param deferredDestructor A reference to the renderer's deferred destructor, which outlives this object
			 * (Renderer member declared before it).
			 * @param framesInFlight Number of frames in flight, above 0.
			 */
			BatchBuilder (const std::shared_ptr< Vulkan::Device > & device, Vulkan::DeferredDestructor & deferredDestructor, uint32_t framesInFlight) noexcept;

			/**
			 * @brief Copy constructor (deleted).
			 */
			BatchBuilder (const BatchBuilder &) = delete;

			/**
			 * @brief Move constructor (deleted).
			 */
			BatchBuilder (BatchBuilder &&) = delete;

			/**
			 * @brief Copy assignment (deleted).
			 */
			BatchBuilder & operator= (const BatchBuilder &) = delete;

			/**
			 * @brief Move assignment (deleted).
			 */
			BatchBuilder & operator= (BatchBuilder &&) = delete;

			/**
			 * @brief Destructor. Retires the indirect buffers through the deferred destructor: frames in flight may
			 * still read them.
			 */
			~BatchBuilder ();

			/**
			 * @brief Creates one indirect buffer per frame in flight and reads the device's maxDrawIndirectCount.
			 * @return bool False when a buffer could not be created: the renderer then runs without MDI.
			 */
			[[nodiscard]]
			bool createResources () noexcept;

			/**
			 * @brief Returns whether the resources are created.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isReady () const noexcept
			{
				return !m_indirectBuffers.empty();
			}

			/**
			 * @brief Starts a frame: publishes the statistics of the previous one and rewinds the indirect commands of
			 * this frame in flight, whose previous use the renderer's fence wait has completed.
			 * @note RENDER thread, from Renderer::beginFrame(), before any render() of the frame.
			 * @param frameIndex The frame in flight about to be recorded.
			 */
			void beginFrame (uint32_t frameIndex) noexcept;

			/**
			 * @brief Records the draws of a state-sorted render list: the batches through vkCmdDrawIndexedIndirect,
			 * every other entry through RenderableInstance::Abstract::render(), in the order of the list.
			 * @note RENDER thread, inside the render pass, after the scene's prepareRender() for this target staged
			 * the instance transforms (the slots the commands carry).
			 * @param renderList The state-sorted render list (unlit opaque).
			 * @param renderTarget A reference to the render target.
			 * @param commandBuffer The command buffer recording the pass.
			 * @param frameIndex The frame in flight being recorded: the one beginFrame() started.
			 * @param readStateIndex The render state slot the frame latched.
			 * @param bindlessTexturesManager A pointer to the bindless texture manager. Can be nullptr.
			 * @param sceneTransformsDS The scene's InstanceTransforms descriptor set of this frame.
			 */
			void render (const Scenes::RenderBatch::List & renderList, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer, uint32_t frameIndex, uint32_t readStateIndex, const BindlessTextureManager * bindlessTexturesManager, const Vulkan::DescriptorSet * sceneTransformsDS) noexcept;

			/**
			 * @brief Returns the statistics of the last completed frame.
			 * @note Any thread: each counter is published atomically (relaxed); two counters may come from two
			 * consecutive frames.
			 * @return Statistics
			 */
			[[nodiscard]]
			Statistics lastFrameStatistics () const noexcept;

		private:

			/** @brief A run of consecutive render list entries drawn the same way. */
			struct Segment final
			{
				/** @brief The first entry in m_entries. */
				uint32_t firstEntry{0};
				/** @brief The entries of the run. */
				uint32_t entryCount{0};
				/** @brief The index of the first indirect command in the frame's buffer. */
				uint32_t firstCommand{0};
				/** @brief Whether the run is one indirect batch (false: each entry through render()). */
				bool indirect{false};
			};

			/** @brief What the draws of one batch share. */
			struct BatchKey final
			{
				const Saphir::Program * program{nullptr};
				const Renderable::Abstract * renderable{nullptr};
				uint32_t layerIndex{0};
				uint32_t LODLevel{0};
				uint32_t animationFrame{0};

				[[nodiscard]]
				bool operator== (const BatchKey &) const noexcept = default;
			};

			/**
			 * @brief Splits the render list into runs (m_entries, m_segments).
			 * @param renderList The state-sorted render list.
			 * @param renderTarget A reference to the render target.
			 * @param readStateIndex The render state slot the frame latched.
			 * @return uint32_t The indirect commands the batches of two draws or more need.
			 */
			[[nodiscard]]
			uint32_t buildSegments (const Scenes::RenderBatch::List & renderList, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t readStateIndex) noexcept;

			/**
			 * @brief Makes room for commands after the cursor of the current frame, growing its buffer if needed.
			 * @param commandCount The commands to append, above 0.
			 * @return bool False when the buffer could not grow.
			 */
			[[nodiscard]]
			bool reserveCommands (uint32_t commandCount) noexcept;

			/**
			 * @brief Writes the commands of the batches into the current frame's buffer, from the cursor.
			 * @return bool False when the buffer could not be mapped.
			 */
			[[nodiscard]]
			bool writeCommands () noexcept;

			/**
			 * @brief Marks every batch as drawn one by one.
			 */
			void dropBatches () noexcept;

			std::shared_ptr< Vulkan::Device > m_device;
			Vulkan::DeferredDestructor & m_deferredDestructor;
			std::vector< std::unique_ptr< Vulkan::IndirectBuffer > > m_indirectBuffers;
			std::vector< const Scenes::RenderBatch * > m_entries;
			std::vector< Segment > m_segments;
			Statistics m_frameStatistics;
			std::atomic< uint32_t > m_publishedIndirectCalls{0};
			std::atomic< uint32_t > m_publishedIndirectDraws{0};
			std::atomic< uint32_t > m_publishedIndividualDraws{0};
			std::atomic< uint32_t > m_publishedRefusedDraws{0};
			std::atomic< uint32_t > m_publishedCommandCapacity{0};
			uint32_t m_framesInFlight;
			uint32_t m_maxDrawsPerCall{1};
			uint32_t m_currentFrameIndex{0};
			uint32_t m_commandCursor{0};
			bool m_frameStarted{false};
			/** @brief Whether a failure of the indirect buffer was traced and no batch has been drawn since. */
			bool m_failureReported{false};
	};
}
