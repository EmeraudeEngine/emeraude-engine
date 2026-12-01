/*
 * src/Vulkan/Buffer.hpp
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
#include <vector>

/* Third-party forward declarations (see Device.hpp note). */
using VmaAllocation = struct VmaAllocation_T *;

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "AbstractDeviceDependentObject.hpp"
#include "MemoryFamily.hpp"

/* Local inclusions for usages. */
#include "BlobTrait.hpp"
#include "DeviceMemory.hpp"
#include "MemoryRegion.hpp"
#include "Mutex.hpp"
#include "PendingSubmissions.hpp"
#include "Tracer.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class Device;
	class Queue;
	class TransferManager;
}

namespace EmEn::Vulkan
{
	/**
	 * @brief Defines the base class of all buffers in Vulkan API.
	 * @extends EmEn::Vulkan::AbstractDeviceDependentObject To allocate memory on a device.
	 */
	class EMEN_LEAN_API Buffer : public AbstractDeviceDependentObject
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"VulkanBuffer"};

			/**
			 * @brief Constructs a buffer.
			 * @param device A reference to a device smart pointer.
			 * @param createFlags The createInfo flags.
			 * @param size The size in bytes.
			 * @param usageFlags The buffer usage flags.
			 * @param hostVisible Tells if the buffer must be accessible by the CPU.
			 */
			Buffer (const std::shared_ptr< Device > & device, VkBufferCreateFlags createFlags, VkDeviceSize size, VkBufferUsageFlags usageFlags, bool hostVisible) noexcept
				: AbstractDeviceDependentObject{device},
				m_hostVisible{hostVisible}
			{
				m_createInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
				m_createInfo.pNext = nullptr;
				m_createInfo.flags = createFlags;
				m_createInfo.size = size;
				m_createInfo.usage = usageFlags;
				/* TODO: If one day we had to share a buffer between a dedicated compute and graphics family, we need to describe it here. */
				m_createInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
				m_createInfo.queueFamilyIndexCount = 0;
				m_createInfo.pQueueFamilyIndices = nullptr;
			}

			/**
			 * @brief Constructs a buffer with a createInfo.
			 * @param device A reference to a smart pointer of the device.
			 * @param createInfo A reference to the createInfo.
			 * @param hostVisible Tells if the buffer must be accessible by the CPU.
			 */
			Buffer (const std::shared_ptr< Device > & device, const VkBufferCreateInfo & createInfo, bool hostVisible) noexcept
				: AbstractDeviceDependentObject{device},
				m_createInfo{createInfo},
				m_hostVisible{hostVisible}
			{

			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			Buffer (const Buffer & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param other A reference to the copied instance.
			 */
			Buffer (Buffer && other) noexcept;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 */
			Buffer & operator= (const Buffer & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param other A reference to the copied instance.
			 */
			Buffer & operator= (Buffer && other) noexcept;

			/**
			 * @brief Destructs the buffer.
			 */
			~Buffer () override
			{
				this->destroyFromHardware();
			}

			/** @copydoc EmEn::Vulkan::AbstractDeviceDependentObject::createOnHardware() */
			bool createOnHardware () noexcept final;

			/** @copydoc EmEn::Vulkan::AbstractDeviceDependentObject::destroyFromHardware() */
			bool destroyFromHardware () noexcept final;

			/**
			 * @brief Records a submission that writes this buffer (an upload), so its destruction outlives it.
			 * @param queue A reference to the queue of the submission.
			 * @param value The timeline value received from SynchInfo::tracksCompletion().
			 */
			void
			recordPendingSubmission (const Queue & queue, uint64_t value) noexcept
			{
				m_pendingSubmissions.record(queue, value);
			}

			/**
			 * @brief Returns the completion points of the submissions still writing this buffer, for a new write to wait
			 * for them (SynchInfo::waitsFor()).
			 * @return PendingSubmissions::Points
			 */
			[[nodiscard]]
			PendingSubmissions::Points
			pendingWrites () const noexcept
			{
				return m_pendingSubmissions.points();
			}

			/**
			 * @brief Recreates a new buffer on the device.
			 * @param size The new size of the buffer in bytes.
			 * @return bool
			 */
			bool
			recreateOnHardware (VkDeviceSize size) noexcept
			{
				m_createInfo.size = size;

				this->destroyFromHardware();

				return this->createOnHardware();
			}

			/**
			 * @brief Returns whether the buffer can be read or written by the CPU directly.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isHostVisible () const noexcept
			{
				return m_hostVisible;
			}

			/**
			 * @brief Marks this buffer for GPU-to-CPU readback with CPU-cached memory.
			 * @note Must be called before createOnHardware(). Only meaningful for host-visible buffers.
			 * @param readable True to use cached memory (fast CPU reads), false for write-combined (fast CPU writes).
			 */
			void
			setHostReadable (bool readable) noexcept
			{
				m_hostReadable = readable;
			}

			/**
			 * @brief Requests a dedicated device memory allocation for this buffer (its own VkDeviceMemory).
			 * @note Must be called before createOnHardware(). With VMA this sets
			 * VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT; the non-VMA path is always dedicated.
			 * Use it for a buffer that must not share its device memory with other buffers, e.g. a
			 * descriptor-referenced host-visible buffer on MoltenVK, where a shared VMA block is one
			 * MTLBuffer whose argument-buffer residency is tracked per buffer (see
			 * RenderableInstance::Abstract::createSkinningResources()).
			 * @param dedicated True to allocate the buffer in its own device memory.
			 */
			void
			setDedicatedMemory (bool dedicated) noexcept
			{
				m_dedicatedMemory = dedicated;
			}

			/**
			 * @brief Declares what the buffer's memory is for, and which class owns it.
			 * @note Must be called before createOnHardware(). The allocator names the allocation
			 * "<Family>/<owner>" (in Release too, where the debug identifier is empty) and the device's memory ledger
			 * counts its creation, destruction and uploads under the family. The typed buffers (vertex, index,
			 * uniform, storage, indirect) set their family themselves; a caller may refine the owner.
			 * @param family The memory family.
			 * @param ownerClassId A STATIC string, the owning class's ClassId: only the pointer is kept. Nullptr keeps
			 * the buffer's own ClassId.
			 */
			void
			setMemoryFamily (MemoryFamily family, const char * ownerClassId) noexcept
			{
				m_memoryFamily = family;
				m_memoryOwner = ownerClassId != nullptr ? ownerClassId : ClassId;
			}

			/**
			 * @brief Counts a direct CPU write into this buffer's mapped memory in the device's memory ledger.
			 * @note writeData() counts itself. A caller that writes through mapMemory() reports the bytes it REALLY
			 * wrote, once per write, after writing (a read through a mapping is not reported).
			 * @param bytes The bytes written.
			 */
			void noteHostWritten (VkDeviceSize bytes) const noexcept;

			/**
			 * @brief Returns the family the buffer's memory is counted under.
			 * @return MemoryFamily
			 */
			[[nodiscard]]
			MemoryFamily
			memoryFamily () const noexcept
			{
				return m_memoryFamily;
			}

			/**
			 * @brief Returns whether the buffer was requested in its own device memory allocation.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDedicatedMemory () const noexcept
			{
				return m_dedicatedMemory;
			}

			/**
			 * @brief Requests a minimum alignment of the buffer's memory, so of its device address.
			 * @note Must be called before createOnHardware(). vkGetBufferMemoryRequirements() may answer a smaller one (4
			 * on AMD for a host-visible buffer), while a consumer of the device address can need more: the instance data
			 * of an acceleration structure build must be 16-byte aligned (VUID-vkCmdBuildAccelerationStructuresKHR-pInfos-03715).
			 * With VMA this goes through vmaCreateBufferWithAlignment(); the non-VMA path binds the buffer at the start
			 * of its own allocation.
			 * @param alignment A power of two, or 0 for the memory requirements alone.
			 */
			void
			setMinimumAlignment (VkDeviceSize alignment) noexcept
			{
				m_minimumAlignment = alignment;
			}

			/**
			 * @brief Returns the minimum alignment requested for the buffer's memory (0 = none).
			 * @return VkDeviceSize
			 */
			[[nodiscard]]
			VkDeviceSize
			minimumAlignment () const noexcept
			{
				return m_minimumAlignment;
			}

			/**
			 * @brief Returns the buffer vulkan handle.
			 * @return VkBuffer
			 */
			[[nodiscard]]
			VkBuffer
			handle () const noexcept
			{
				return m_handle;
			}

			/**
			 * @brief Returns the buffer createInfo.
			 * @return const VkBufferCreateInfo &
			 */
			[[nodiscard]]
			const VkBufferCreateInfo &
			createInfo () const noexcept
			{
				return m_createInfo;
			}

			/**
			 * @brief Returns the buffer creation flags.
			 * @return VkBufferCreateFlags
			 */
			[[nodiscard]]
			VkBufferCreateFlags
			createFlags () const noexcept
			{
				return m_createInfo.flags;
			}

			/**
			 * @brief Returns the buffer size in bytes.
			 * @warning This information comes from the createInfo, not the device memory.
			 * @return VkDeviceSize
			 */
			[[nodiscard]]
			VkDeviceSize
			bytes () const noexcept
			{
				return m_createInfo.size;
			}

			/**
			 * @brief Returns the buffer usage flags.
			 * @return VkBufferUsageFlags
			 */
			[[nodiscard]]
			VkBufferUsageFlags
			usageFlags () const noexcept
			{
				return m_createInfo.usage;
			}

			/**
			 * @brief Writes data into the device (GPU side) video memory.
			 * @param transferManager A reference to a transfer manager.
			 * @param memoryRegion A reference to the memory region.
			 * @return bool
			 */
			[[nodiscard]]
			bool transferData (TransferManager & transferManager, const MemoryRegion & memoryRegion) noexcept;

			/**
			 * @brief Writes data into the device (GPU side) video memory.
			 * @param transferManager  A reference to a transfer manager.
			 * @param data A reference to a vector.
			 * @return bool
			 */
			template< typename data_t >
			[[nodiscard]]
			bool
			transferData (TransferManager & transferManager, const std::vector< data_t > & data) noexcept
			{
				const auto bytes = data.size() * sizeof(data_t);

				if ( !this->transferData(transferManager, MemoryRegion{data.data(), bytes}) )
				{
					TraceError{ClassId} << "Unable to transfer " << bytes << " bytes into the buffer !";

					return false;
				}

				return true;
			}

			/**
			 * @brief Writes data into the host (CPU side) video memory.
			 * @warning Only available for host buffers.
			 * @param memoryRegion A reference to a memory region to perform the copy from source to destination.
			 * @return bool
			 */
			bool writeData (const MemoryRegion & memoryRegion) const noexcept;

			/**
			 * @brief Writes data into the host (CPU side) video memory.
			 * @warning Only available for host buffers.
			 * @param memoryRegions A reference to a list of memory region to perform the copy from source to destination.
			 * @return bool
			 */
			bool writeData (const std::vector< MemoryRegion > & memoryRegions) noexcept;

			/**
			 * @brief Writes data into the host (CPU side) video memory.
			 * @warning Only available for host buffers.
			 * @param data A reference to a vector.
			 * @return bool
			 */
			template< typename data_t >
			[[nodiscard]]
			bool
			writeData (const std::vector< data_t > & data) noexcept
			{
				const auto bytes = data.size() * sizeof(data_t);

				if ( !this->writeData(MemoryRegion{data.data(), bytes}) )
				{
					TraceError{ClassId} << "Unable to write " << bytes << " bytes into the buffer !";

					return false;
				}

				return true;
			}

			/**
			 * @brief Maps the video memory to be able to write in it.
			 * @warning Only available for host buffers.
			 * @param offset The beginning of the map. Default 0.
			 * @param size The size of the mapping. Default whole size.
			 * @return void *
			 */
			void * mapMemory (VkDeviceSize offset = 0, VkDeviceSize size = VK_WHOLE_SIZE) const noexcept;

			/**
			 * @brief Maps the video memory to be able to write in it with a specific type.
			 * @warning Only available for host buffers.
			 * @param offset The beginning of the map. Default 0.
			 * @param size The size of the mapping. Default whole size.
			 * @return pointer_t *
			 */
			template< typename pointer_t >
			[[nodiscard]]
			pointer_t *
			mapMemoryAs (VkDeviceSize offset = 0, VkDeviceSize size = VK_WHOLE_SIZE) const noexcept
			{
				return static_cast< pointer_t * >(this->mapMemory(offset, size));
			}

			/**
			 * @brief Unmaps the video memory.
			 * @warning Only available for host buffers.
			 * @param offset The beginning of the map. Default 0.
			 * @param size The size of the mapping. Default whole size.
			 */
			void unmapMemory (VkDeviceSize offset = 0, VkDeviceSize size = VK_WHOLE_SIZE) const noexcept;

			/**
			 * @brief Returns the descriptor buffer info.
			 * @param offset Where to start in the buffer.
			 * @param range The data length after offset.
			 * @return VkDescriptorBufferInfo
			 */
			[[nodiscard]]
			VkDescriptorBufferInfo
			getDescriptorInfo (uint32_t offset, uint32_t range) const noexcept
			{
				VkDescriptorBufferInfo descriptorInfo{};
				descriptorInfo.buffer = m_handle;
				descriptorInfo.offset = static_cast< VkDeviceSize >(offset);
				descriptorInfo.range = range;

				return descriptorInfo;
			}

		private:

			/**
			 * @brief Creates the buffer using the Vulkan API.
			 * @return bool
			 */
			[[nodiscard]]
			bool createManually () noexcept;

			/**
			 * @brief Destroys the buffer using the Vulkan API.
			 * @return bool
			 */
			[[nodiscard]]
			bool destroyManually () noexcept;

			/**
			 * @brief Creates the buffer using Vulkan Memory Allocator.
			 * @return bool
			 */
			[[nodiscard]]
			bool createWithVMA () noexcept;

			/**
			 * @brief Destroys the buffer using Vulkan Memory Allocator.
			 * @return bool
			 */
			[[nodiscard]]
			bool destroyWithVMA () noexcept;

			/**
			 * @brief Hands the buffer and its memory to Device::destroyAfter() when an upload still writes it.
			 * @return bool True when the destruction was handed over (nothing left to destroy here).
			 */
			[[nodiscard]]
			bool destroyAfterPendingSubmissions () noexcept;

			/**
			 * @brief Names the VMA allocation after the family and the owner, and counts it in the device's ledger.
			 * @param bytes The bytes the memory really takes.
			 */
			void noteMemoryCreated (VkDeviceSize bytes) noexcept;

			/**
			 * @brief Counts the memory noted at creation as destroyed in the device's ledger, once.
			 * @note Called where the memory is REALLY freed; a deferred destruction calls the ledger itself.
			 */
			void noteMemoryDestroyed () noexcept;

			VkBuffer m_handle{VK_NULL_HANDLE};
			VkBufferCreateInfo m_createInfo{};
			std::unique_ptr< DeviceMemory > m_deviceMemory;
			VmaAllocation m_memoryAllocation{VK_NULL_HANDLE};
			VkDeviceSize m_minimumAlignment{0};
			PendingSubmissions m_pendingSubmissions;
			mutable Base::Mutex m_hostMemoryAccess;
			/* NOTE: The bytes counted in the device's ledger at creation, so that the destruction subtracts exactly
			 * them; zero when nothing is counted (not created, or already noted as destroyed). */
			VkDeviceSize m_countedBytes{0};
			const char * m_memoryOwner{ClassId};
			MemoryFamily m_memoryFamily{MemoryFamily::Unclassified};
			bool m_hostVisible{false};
			bool m_hostReadable{false};
			bool m_dedicatedMemory{false};
	};
}
