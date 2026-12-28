/*
 * src/Graphics/SharedUniformBuffer.hpp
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
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for usages. */
#include "Mutex.hpp"
#include "ScopedRegistration.hpp"
#include "ThreadSafety.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/UniformBufferObject.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics
	{
		class Renderer;
	}

	namespace Vulkan
	{
		class Device;
	}
}

namespace EmEn::Graphics
{
	/**
	 * @brief The shared uniform buffer class.
	 * @note This is a higher concept to manage an UBO to store multiple data with a fixed-sized structure. Always
	 * owned by a std::shared_ptr (SharedUBOManager): a seat's token reaches the buffer through a weak reference.
	 */
	class EMEN_API SharedUniformBuffer final : public std::enable_shared_from_this< SharedUniformBuffer >
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SharedUniformBuffer"};

			using descriptor_set_creator_t = std::function< std::unique_ptr< Vulkan::DescriptorSet > (Renderer & renderer, Vulkan::UniformBufferObject & uniformBufferObject) >;

			/**
			 * @brief Constructs a shared uniform buffer.
			 * @param device A reference to the device smart pointer.
			 * @param uniformBlockSize The size of the uniform block.
			 * @param maxElementCount The max number of elements to hold in one UBO. Default, compute the maximum according to structure size and UBO properties. Default is the max limit.
			 */
			SharedUniformBuffer (const std::shared_ptr< Vulkan::Device > & device, uint32_t uniformBlockSize, uint32_t maxElementCount = 0, uint32_t frameCount = 1) noexcept;

			/**
			 * @brief Constructs a shared uniform buffer with a unique descriptor set.
			 * @note This version uses a dynamic uniform buffer to switch from element to element instead of binding another descriptor set.
			 * @warning The descriptor set is unique for all elements, so all other binds will be the same for each element.
			 * @param device A reference to the device smart pointer.
			 * @param renderer A reference to the graphics renderer.
			 * @param descriptorSetCreator A reference to a lambda to build the associated descriptor set.
			 * @param uniformBlockSize The size of the uniform block.
			 * @param maxElementCount The max number of elements to hold in one UBO. Default, compute the maximum according to structure size and UBO properties. Default is the max limit.
			 */
			SharedUniformBuffer (const std::shared_ptr< Vulkan::Device > & device, Renderer & renderer, const descriptor_set_creator_t & descriptorSetCreator, uint32_t uniformBlockSize, uint32_t maxElementCount = 0, uint32_t frameCount = 1) noexcept;

			/**
			 * @brief Returns whether the shared uniform buffer is usable.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			usable () const noexcept
			{
				return m_bankCount.load(std::memory_order_acquire) > 0;
			}

			/**
			 * @brief Returns whether the shared uniform buffer is dynamic (use a single descriptor set).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDynamic () const noexcept
			{
				/* NOTE: Only the dynamic flavour's constructor keeps the renderer (set once, never changed). */
				return m_renderer != nullptr;
			}

			/**
			 * @brief Returns the uniform buffer object pointer.
			 * @param index The element index.
			 * @return const UniformBufferObject *
			 */
			[[nodiscard]]
			const Vulkan::UniformBufferObject * uniformBufferObject (uint32_t index) const noexcept;

			/**
			 * @brief Returns the uniform buffer object pointer.
			 * @param index The element index.
			 * @return UniformBufferObject *
			 */
			[[nodiscard]]
			Vulkan::UniformBufferObject * uniformBufferObject (uint32_t index) noexcept;

			/**
			 * @brief Returns the descriptor set pointer.
			 * @param index The element index.
			 * @return UniformBufferObject *
			 */
			[[nodiscard]]
			Vulkan::DescriptorSet * descriptorSet (uint32_t index) const noexcept;

			/**
			 * @brief Takes a free seat for an element (the buffer grows a bank when every seat is taken).
			 * @param element A raw pointer to the element (an identity only, never dereferenced).
			 * @param offset A reference to an unsigned integer to get the seat index.
			 * @return Base::ScopedRegistration The seat: its end frees it, by its index (Ave Robustus II P4, 2026-10-16).
			 * Empty when the buffer cannot grow any further (traced).
			 * @pre The buffer is owned by a std::shared_ptr: the token holds a weak reference, so the seat may outlive
			 * the buffer (its end then does nothing).
			 * @note Thread-safe (the seat table's lock), from the resource pool and the render thread.
			 */
			[[nodiscard]]
			Base::ScopedRegistration addElement (const void * element, uint32_t & offset) noexcept;

			/**
			 * @brief Returns the number of elements present in the buffer.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t elementCount () const noexcept;

			/**
			 * @brief Writes element data to the UBO.
			 * @param index The element index.
			 * @param frameIndex The frame-in-flight region, below frameCount() (refused and traced otherwise).
			 * @param data A pointer to the source data, uniform-block-size bytes.
			 * @return bool False when the element's bank does not exist or the region is beyond frameCount().
			 */
			[[nodiscard]]
			bool writeElementData (uint32_t index, uint32_t frameIndex, const void * data) noexcept;

			/**
			 * @brief Returns the element aligned size in the UBO.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			blockAlignedSize () const noexcept
			{
				return m_blockAlignedSize;
			}

			/**
			 * @brief Returns how many frame-in-flight regions each bank is split into.
			 * @note ⚠️ Consumers MUST bound their region index with this, not with a compile-time
			 * maximum: addressing a region beyond it lands past the end of the buffer.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			frameCount () const noexcept
			{
				return m_frameCount;
			}

			/**
			 * @brief Returns the byte offset for an element within its UBO.
			 * @note This is the LOCAL offset within the specific UBO that holds the element.
			 *	   Use this for descriptor set binding or direct buffer access.
			 * @param elementIndex The global element index.
			 * @param frameIndex The frame-in-flight region, below frameCount(). Default 0.
			 * @return VkDeviceSize The byte offset within the UBO.
			 */
			[[nodiscard]]
			VkDeviceSize
			getByteOffsetForElement (uint32_t elementIndex, uint32_t frameIndex = 0) const noexcept
			{
				/* NOTE: When multiple UBOs exist, convert global index to local index within that UBO.
				 * Example: With maxElementCountPerUBO=256, element 300 is at local index 44 in UBO #1.
				 * ⚠️ The FRAME dimension lives INSIDE this offset, deliberately. Every light of a
				 * scene shares ONE descriptor set and only the dynamic offset tells them apart, so
				 * giving each frame-in-flight its own descriptor set instead would re-open the
				 * defect recorded at RenderableInstance/Abstract.cpp — a redundancy check blind to
				 * the offset made a single light light the whole scene. Folded in here, the existing
				 * offset comparison keeps working untouched. */
				const auto localIndex = elementIndex % m_maxElementCountPerUBO;

				return (static_cast< VkDeviceSize >(frameIndex) * m_frameStride) + (static_cast< VkDeviceSize >(localIndex) * m_blockAlignedSize);
			}

			/**
			 * @brief Returns a fully configured VkDescriptorBufferInfo for an element.
			 * @note This is the preferred method for getting descriptor info as it ensures
			 *	   the correct byte offset calculation is always used.
			 * @param elementIndex The global element index.
			 * @param frameIndex The frame-in-flight region, below frameCount(). Default 0.
			 * @return VkDescriptorBufferInfo Ready to use in vkUpdateDescriptorSets. Empty (null buffer) when the element's
			 * bank does not exist or the region is beyond frameCount() (traced).
			 */
			[[nodiscard]]
			VkDescriptorBufferInfo getDescriptorInfoForElement (uint32_t elementIndex, uint32_t frameIndex = 0) const noexcept;

		private:

			/**
			 * @brief Computes internal sizes of the UBO.
			 * @param elementCount The desired element count for the whole shared uniform buffer.
			 * @return uint32_t The number of banks to create; 0, with an error, when the block has no seat in a frame's
			 * region of a bank (the buffer is then never usable()).
			 */
			[[nodiscard]]
			uint32_t computeBlockAlignment (uint32_t elementCount) noexcept;

			/**
			 * @brief Adds a buffer to the UBO list without creating a descriptor set associated.
			 * @return bool
			 */
			[[nodiscard]]
			bool addBuffer () noexcept EMEN_REQUIRES(m_elementsAccess);

			/**
			 * @brief Adds a buffer to the UBO list.
			 * @param renderer A reference to the renderer.
			 * @param descriptorSetCreator A reference to a lambda to build the associated descriptor set.
			 * @return bool
			 */
			[[nodiscard]]
			bool addBuffer (Renderer & renderer, const descriptor_set_creator_t & descriptorSetCreator) noexcept EMEN_REQUIRES(m_elementsAccess);

			/**
			 * @brief The byte size of one bank.
			 * @note ⚠️ The device limit is a CEILING, never the size to allocate: desktop AMD reports
			 * a `maxUniformBufferRange` in the gigabytes, and allocating that was the defect the old
			 * "this doesn't work with desktop AMD graphics card" note referred to — which is why the
			 * limit had been commented out in favour of a bare 65536. Take the smaller of the two:
			 * a device that offers less is honoured, a device that offers absurdly more is capped.
			 * Capacity comes from MORE BANKS, not from a bigger one.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t bankSize () const noexcept;

			/**
			 * @brief Adds one bank using the flavour this buffer was constructed with.
			 * @warning The caller MUST hold m_elementsAccess.
			 * @return bool
			 */
			[[nodiscard]]
			bool growOneBank () noexcept EMEN_REQUIRES(m_elementsAccess);

			/**
			 * @brief The highest number of banks a shared uniform buffer will ever allocate.
			 * @note ⚠️ Load-bearing: both bank vectors are RESERVED to it at construction so that a
			 * later push_back can never reallocate them. A material writes its own block through
			 * writeElementData() from the logic thread while another material is still loading and
			 * may be adding a bank — with a reallocation those readers would be indexing freed
			 * storage. Reserved, the growth only appends, and a reader only ever indexes a bank
			 * that already existed when it got its seat. A bank is allocated only when the previous ones
			 * are full: 256 banks is 16 MiB of uniform memory at the 64 KiB cap (the frame-in-flight
			 * regions inside), 113 material or spot light blocks per bank (measured), 28 928 in all.
			 * @note 64 until 2026-10-28: `city` at side 128 has 5800 street lamps and 1708 traffic
			 * signals, 7508 spot lights against 7232 seats (owner: raise the ceiling).
			 */
			static constexpr uint32_t MaxBankCount{256};

			/**
			 * @brief Returns the right UBO index from element index.
			 * @param index The element index.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			bufferIndex (uint32_t index) const noexcept
			{
				return static_cast< uint32_t >(std::floor(static_cast< double >(index) / static_cast< double >(m_maxElementCountPerUBO)));
			}

			std::shared_ptr< Vulkan::Device > m_device;
			/* NOTE: Kept so the buffer can grow a bank on its own AFTER construction. The dynamic
			 * flavour needs its renderer and its descriptor-set recipe to build the bank's
			 * descriptor set; the plain flavour leaves both empty and grows through addBuffer(). */
			Renderer * m_renderer{nullptr};
			descriptor_set_creator_t m_descriptorSetCreator;
			uint32_t m_uniformBlockSize;
			uint32_t m_maxElementCountPerUBO{0};
			uint32_t m_blockAlignedSize{0};
			/**
			 * @brief Number of frame-in-flight regions each bank is split into.
			 * @note 1 means "not frame-partitioned": only for content that never changes while the GPU reads it. The
			 * lights and the materials (their dynamic properties) are partitioned by the renderer's frames in flight.
			 */
			uint32_t m_frameCount{1};
			/** @brief Byte distance between two frame regions of the same bank. */
			uint32_t m_frameStride{0};
			/* NOTE: Grown under m_elementsAccess (or in the constructor) and never reallocated (reserved for MaxBankCount),
			 * read WITHOUT the lock by the hot paths (uniformBufferObject(), descriptorSet(), writeElementData()): a reader
			 * bounds its index with m_bankCount, never with size(), which a growth writes concurrently. */
			std::vector< std::unique_ptr< Vulkan::UniformBufferObject > > m_uniformBufferObjects;
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_descriptorSets;
			/** @brief The banks fully built (the buffer created, the descriptor set of the dynamic flavour too), published
			 * (release) once a bank is complete: below it, every slot of the two vectors is safe to read (acquire). */
			std::atomic< uint32_t > m_bankCount{0};
			/**
			 * @brief Returns the token of a seat just taken.
			 * @param offset The seat index.
			 * @param element The element that took it.
			 * @return Base::ScopedRegistration
			 */
			[[nodiscard]]
			Base::ScopedRegistration seatToken (uint32_t offset, const void * element) noexcept;

			/**
			 * @brief Frees a seat (the undo of addElement()'s token); a seat that no longer holds this element is left.
			 * @param offset The seat index.
			 * @param element The element that took it.
			 */
			void releaseSeat (uint32_t offset, const void * element) noexcept;

			std::vector< const void * > m_elements EMEN_GUARDED_BY(m_elementsAccess);
			/* NOTE: Guards the seat table only. Owners are registered concurrently from the resource
			 * thread pool, and claiming a seat is a scan followed by a write: without this lock two
			 * owners can claim the same seat, hence the same UBO offset, and then silently overwrite
			 * each other's uniform block. It does NOT guard writeElementData(): once a seat is granted
			 * its owner holds it exclusively and writes to a byte range that belongs to no one else. */
			mutable Base::Mutex m_elementsAccess;
	};
}
