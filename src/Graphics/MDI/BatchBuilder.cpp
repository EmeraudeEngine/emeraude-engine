/*
 * src/Graphics/MDI/BatchBuilder.cpp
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

#include "BatchBuilder.hpp"

/* STL inclusions. */
#include <algorithm>
#include <limits>
#include <ranges>
#include <utility>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "Graphics/Types.hpp"
#include "Tracer.hpp"
#include "Vulkan/DeferredDestructor.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/IndirectBuffer.hpp"
#include "Vulkan/PhysicalDevice.hpp"

namespace EmEn::Graphics::MDI
{
	static_assert(sizeof(VkDrawIndexedIndirectCommand) == 20, "The indirect command stride is the packed VkDrawIndexedIndirectCommand.");

	BatchBuilder::BatchBuilder (const std::shared_ptr< Vulkan::Device > & device, Vulkan::DeferredDestructor & deferredDestructor, uint32_t framesInFlight) noexcept
		: m_device{device},
		m_deferredDestructor{deferredDestructor},
		m_framesInFlight{framesInFlight}
	{
		m_entries.reserve(InitialCommandCapacity);
		m_segments.reserve(InitialCommandCapacity);
	}

	BatchBuilder::~BatchBuilder ()
	{
		/* NOTE: The renderer may release the builder while frames in flight still read the commands. */
		for ( auto & indirectBuffer : m_indirectBuffers )
		{
			m_deferredDestructor.retireObject(std::move(indirectBuffer));
		}
	}

	bool
	BatchBuilder::createResources () noexcept
	{
		if ( m_device == nullptr || m_framesInFlight == 0 )
		{
			Tracer::error(ClassId, "No Vulkan device or no frame in flight !");

			return false;
		}

		/* NOTE: multiDrawIndirect is a required feature, so the limit is at least 2^16 - 1; one draw per call
		 * otherwise, and no batch ever forms. */
		m_maxDrawsPerCall = std::max(m_device->physicalDevice()->propertiesVK10().limits.maxDrawIndirectCount, 1U);

		std::vector< std::unique_ptr< Vulkan::IndirectBuffer > > indirectBuffers;
		indirectBuffers.reserve(m_framesInFlight);

		for ( uint32_t frame = 0; frame < m_framesInFlight; ++frame )
		{
			auto indirectBuffer = std::make_unique< Vulkan::IndirectBuffer >(m_device, static_cast< VkDeviceSize >(InitialCommandCapacity) * sizeof(VkDrawIndexedIndirectCommand));

			if ( !indirectBuffer->createOnHardware() )
			{
				Tracer::error(ClassId, "Failed to create an indirect buffer !");

				return false;
			}

			indirectBuffers.emplace_back(std::move(indirectBuffer));
		}

		m_indirectBuffers = std::move(indirectBuffers);

		TraceSuccess{ClassId} << "Multi-draw indirect ready: " << m_framesInFlight << " indirect buffers of " << InitialCommandCapacity << " commands, " << m_maxDrawsPerCall << " draws per call at most.";

		return true;
	}

	void
	BatchBuilder::beginFrame (uint32_t frameIndex) noexcept
	{
		m_publishedIndirectCalls.store(m_frameStatistics.indirectCalls, std::memory_order_relaxed);
		m_publishedIndirectDraws.store(m_frameStatistics.indirectDraws, std::memory_order_relaxed);
		m_publishedIndividualDraws.store(m_frameStatistics.individualDraws, std::memory_order_relaxed);
		m_publishedRefusedDraws.store(m_frameStatistics.refusedDraws, std::memory_order_relaxed);
		m_publishedCommandCapacity.store(m_frameStatistics.commandCapacity, std::memory_order_relaxed);

		m_frameStatistics = Statistics{};
		m_currentFrameIndex = frameIndex;
		m_commandCursor = 0;
		m_frameStarted = frameIndex < m_indirectBuffers.size();
	}

	Statistics
	BatchBuilder::lastFrameStatistics () const noexcept
	{
		return Statistics{
			.indirectCalls = m_publishedIndirectCalls.load(std::memory_order_relaxed),
			.indirectDraws = m_publishedIndirectDraws.load(std::memory_order_relaxed),
			.individualDraws = m_publishedIndividualDraws.load(std::memory_order_relaxed),
			.refusedDraws = m_publishedRefusedDraws.load(std::memory_order_relaxed),
			.commandCapacity = m_publishedCommandCapacity.load(std::memory_order_relaxed)
		};
	}

	uint32_t
	BatchBuilder::buildSegments (const Scenes::RenderBatch::List & renderList, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t readStateIndex) noexcept
	{
		m_entries.clear();
		m_segments.clear();

		BatchKey currentKey{};
		bool batchOpen = false;

		for ( const auto & renderBatch : renderList | std::views::values )
		{
			const auto & instance = renderBatch.renderableInstance();

			/* NOTE: Skipped as the regular loop would fail on it: render() needs the renderable. */
			if ( instance == nullptr || instance->renderable() == nullptr )
			{
				continue;
			}

			/* NOTE: A render list holds far fewer than 2^32 entries (one per visible layer). */
			const auto entryIndex = static_cast< uint32_t >(m_entries.size());

			m_entries.emplace_back(&renderBatch);

			const auto layerIndex = renderBatch.subGeometryIndex();
			const auto LODLevel = renderBatch.LODLevel();
			const auto * program = instance->indirectDrawProgram(renderTarget, layerIndex, LODLevel);

			if ( program == nullptr )
			{
				m_segments.emplace_back(Segment{.firstEntry = entryIndex, .entryCount = 1, .firstCommand = 0, .indirect = false});
				batchOpen = false;

				continue;
			}

			const BatchKey key{
				.program = program,
				.renderable = instance->renderable(),
				.layerIndex = layerIndex,
				.LODLevel = LODLevel,
				.animationFrame = instance->animationFrameIndex(readStateIndex, layerIndex)
			};

			if ( batchOpen && key == currentKey && m_segments.back().entryCount < m_maxDrawsPerCall )
			{
				++m_segments.back().entryCount;

				continue;
			}

			m_segments.emplace_back(Segment{.firstEntry = entryIndex, .entryCount = 1, .firstCommand = 0, .indirect = true});
			currentKey = key;
			batchOpen = true;
		}

		/* A batch of one draw is the regular draw: only the batches of two or more take commands. */
		uint32_t commandCount = 0;

		for ( auto & segment : m_segments )
		{
			if ( segment.indirect && segment.entryCount < 2 )
			{
				segment.indirect = false;
			}

			if ( segment.indirect )
			{
				commandCount += segment.entryCount;
			}
		}

		return commandCount;
	}

	bool
	BatchBuilder::reserveCommands (uint32_t commandCount) noexcept
	{
		auto & indirectBuffer = m_indirectBuffers[m_currentFrameIndex];
		const auto capacity = static_cast< uint64_t >(indirectBuffer->bytes() / sizeof(VkDrawIndexedIndirectCommand));
		const auto required = static_cast< uint64_t >(m_commandCursor) + commandCount;

		if ( required <= capacity )
		{
			return true;
		}

		/* NOTE: The draws already recorded this frame read the current buffer: it is retired, never rewritten, and
		 * the new one starts empty. The deferred destructor releases the old one once no frame can read it.
		 * ⚠️ Sized for the WHOLE frame so far (cursor + this call), not for this call alone: several renderOpaque()
		 * calls of one frame that each fit but not together would otherwise recreate a buffer of the same size at
		 * every frame. */
		uint64_t newCapacity = std::max< uint64_t >(capacity, InitialCommandCapacity);

		while ( newCapacity < required )
		{
			newCapacity *= 2;
		}

		if ( newCapacity > std::numeric_limits< uint32_t >::max() )
		{
			if ( !std::exchange(m_failureReported, true) )
			{
				TraceError{ClassId} << "The indirect commands of one frame would exceed 2^32 (" << required << " asked) ! The batches are drawn one by one (traced once until they are drawn again).";
			}

			return false;
		}

		auto newBuffer = std::make_unique< Vulkan::IndirectBuffer >(m_device, newCapacity * sizeof(VkDrawIndexedIndirectCommand));

		if ( !newBuffer->createOnHardware() )
		{
			if ( !std::exchange(m_failureReported, true) )
			{
				TraceError{ClassId} << "Unable to grow the indirect buffer of frame #" << m_currentFrameIndex << " to " << newCapacity << " commands ! The batches are drawn one by one (traced once until they are drawn again).";
			}

			return false;
		}

		TraceInfo{ClassId} << "Frame slot " << m_currentFrameIndex << ": the indirect buffer grew to " << newCapacity << " commands (" << commandCount << " asked, " << m_commandCursor << " already written).";

		m_deferredDestructor.retireObject(std::move(indirectBuffer));
		indirectBuffer = std::move(newBuffer);
		m_commandCursor = 0;

		return true;
	}

	bool
	BatchBuilder::writeCommands () noexcept
	{
		const auto & indirectBuffer = m_indirectBuffers[m_currentFrameIndex];
		auto * commands = indirectBuffer->mapMemoryAs< VkDrawIndexedIndirectCommand >();

		if ( commands == nullptr )
		{
			if ( !std::exchange(m_failureReported, true) )
			{
				TraceError{ClassId} << "Unable to map the indirect buffer of frame #" << m_currentFrameIndex << " ! The batches are drawn one by one (traced once until they are drawn again).";
			}

			return false;
		}

		uint32_t written = 0;

		for ( auto & segment : m_segments )
		{
			if ( !segment.indirect )
			{
				continue;
			}

			segment.firstCommand = m_commandCursor;

			for ( uint32_t index = 0; index < segment.entryCount; ++index )
			{
				const auto * entry = m_entries[segment.firstEntry + index];

				commands[m_commandCursor] = entry->renderableInstance()->indirectCommand(entry->subGeometryIndex(), entry->LODLevel());

				++m_commandCursor;
				++written;
			}
		}

		indirectBuffer->unmapMemory();
		indirectBuffer->noteHostWritten(static_cast< VkDeviceSize >(written) * sizeof(VkDrawIndexedIndirectCommand));

		return true;
	}

	void
	BatchBuilder::dropBatches () noexcept
	{
		for ( auto & segment : m_segments )
		{
			if ( segment.indirect )
			{
				m_frameStatistics.refusedDraws += segment.entryCount;
				segment.indirect = false;
			}
		}
	}

	void
	BatchBuilder::render (const Scenes::RenderBatch::List & renderList, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer, uint32_t frameIndex, uint32_t readStateIndex, const BindlessTextureManager * bindlessTexturesManager, const Vulkan::DescriptorSet * sceneTransformsDS) noexcept
	{
		const auto commandCount = this->buildSegments(renderList, renderTarget, readStateIndex);

		if ( commandCount > 0 )
		{
			/* NOTE: A contract fault of the caller: the commands would overwrite a buffer a frame in flight reads. */
			if ( !m_frameStarted || frameIndex != m_currentFrameIndex )
			{
				TraceError{ClassId} << "render() for frame #" << frameIndex << " outside its beginFrame() (frame #" << m_currentFrameIndex << ") ! The batches are drawn one by one.";

				this->dropBatches();
			}
			else if ( !this->reserveCommands(commandCount) || !this->writeCommands() )
			{
				this->dropBatches();
			}
			else
			{
				/* NOTE: A failure of the indirect buffer is traced once per episode: the next one is traced again. */
				m_failureReported = false;
			}
		}

		if ( m_frameStarted )
		{
			m_frameStatistics.commandCapacity = static_cast< uint32_t >(m_indirectBuffers[m_currentFrameIndex]->bytes() / sizeof(VkDrawIndexedIndirectCommand));
		}

		RenderableInstance::RenderStateTracker tracker{};

		for ( const auto & segment : m_segments )
		{
			if ( segment.indirect )
			{
				const auto * first = m_entries[segment.firstEntry];
				const auto offset = static_cast< VkDeviceSize >(segment.firstCommand) * sizeof(VkDrawIndexedIndirectCommand);

				if ( first->renderableInstance()->renderIndirect(readStateIndex, renderTarget, frameIndex, first->subGeometryIndex(), first->LODLevel(), commandBuffer, tracker, bindlessTexturesManager, sceneTransformsDS, m_indirectBuffers[m_currentFrameIndex]->handle(), offset, segment.entryCount) )
				{
					m_frameStatistics.indirectCalls++;
					m_frameStatistics.indirectDraws += segment.entryCount;

					continue;
				}

				/* NOTE: renderIndirect() traced why; its instances take the regular path below. */
			}

			for ( uint32_t index = 0; index < segment.entryCount; ++index )
			{
				const auto * entry = m_entries[segment.firstEntry + index];

				entry->renderableInstance()->render(readStateIndex, renderTarget, frameIndex, nullptr, RenderPassType::SimplePass, entry->subGeometryIndex(), entry->worldCoordinates(), commandBuffer, tracker, entry->LODLevel(), bindlessTexturesManager, sceneTransformsDS);

				m_frameStatistics.individualDraws++;
			}
		}
	}
}
