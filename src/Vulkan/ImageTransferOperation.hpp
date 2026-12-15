/*
 * src/Vulkan/ImageTransferOperation.hpp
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
#include <chrono>
#include <cstddef>
#include <memory>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for usages. */
#include "Buffer.hpp"
#include "CommandBuffer.hpp"
#include "Sync/Fence.hpp"
#include "Sync/Semaphore.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class CommandPool;
	class Device;
	class Image;
	class Queue;
}

namespace EmEn::Vulkan
{
	/**
	 * @brief This class is responsible for sending an image on the GPU.
	 */
	class EMEN_API ImageTransferOperation final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"VulkanImageTransferOperation"};

			/**
			 * @brief Constructs an image transfer operation.
			 */
			ImageTransferOperation () noexcept = default;

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			ImageTransferOperation (const ImageTransferOperation & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			ImageTransferOperation (ImageTransferOperation && copy) noexcept = default;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return ImageTransferOperation &
			 */
			ImageTransferOperation & operator= (const ImageTransferOperation & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return ImageTransferOperation &
			 */
			ImageTransferOperation & operator= (ImageTransferOperation && copy) noexcept = default;

			/**
			 * @brief Destructs the image transfer operation.
			 */
			~ImageTransferOperation ()
			{
				this->destroyFromHardware();
			}

			/**
			 * @brief Creates the staging buffer and synchronization primitives on the device.
			 * @note On a single family device, the 'graphicsCommandPool' can be null and the 'transferCommandPool' will be used for the two steppes.
			 * @param transferCommandPool A reference to the command pool smart-point for transferring data.
			 * @param graphicsCommandPool A reference to the command pool smart-point for graphics configuration. This can be nullptr.
			 * @param initialReservedBytes The reserved bytes for the initial staging buffer.
			 * @return bool
			 */
			[[nodiscard]]
			bool createOnHardware (const std::shared_ptr< CommandPool > & transferCommandPool, const std::shared_ptr< CommandPool > & graphicsCommandPool, size_t initialReservedBytes) noexcept;

			/**
			 * @brief Destroys the staging buffer and synchronization primitives from the device.
			 */
			void destroyFromHardware () noexcept;

			/**
			 * @brief Transfers a buffer from the CPU to the GPU.
			 * @param device A reference to the device smart-pointer.
			 * @param dstImage A reference to the destination image (GPU side).
			 * @param offset The offset in the staging buffer where the date to copy starts. Default 0.
			 * @return bool
			 */
			[[nodiscard]]
			bool transfer (const std::shared_ptr< Device > & device, Image & dstImage, size_t offset = 0) const noexcept;

			/**
			 * @brief Transfers pre-compressed multi-mip data from staging buffer to GPU.
			 * @note This uploads all mip levels and transitions to SHADER_READ_ONLY_OPTIMAL
			 * without generating mipmaps via vkCmdBlitImage (compressed formats don't support blit).
			 * @param device A reference to the device smart-pointer.
			 * @param dstImage A reference to the destination image (GPU side, must have BC7 format).
			 * @param mipRegions A vector of buffer-to-image copy regions, one per mip level.
			 * @return bool
			 */
			[[nodiscard]]
			bool transferCompressed (const std::shared_ptr< Device > & device, Image & dstImage, const std::vector< VkBufferImageCopy > & mipRegions) const noexcept;

			/**
			 * @brief Transfers a sub-region of an image, PRESERVING the pixels outside it.
			 * @note This is what separates it from transfer() and transferCompressed(): both barrier
			 * from VK_IMAGE_LAYOUT_UNDEFINED, which permits the driver to DISCARD the existing
			 * contents - correct and optimal for a full-image upload, and silent corruption for a
			 * partial one. This one barriers from SHADER_READ_ONLY_OPTIMAL instead, which is also
			 * why the image must already hold a complete upload.
			 * @warning The destination image MUST currently be in VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
			 * (i.e. it has been fully uploaded at least once). The method refuses anything else rather
			 * than producing an undefined result - the caller falls back to a full upload.
			 * @param device A reference to the device smart-pointer.
			 * @param readerQueue A reference to the queue whose submitted work samples the image (the renderer's): the
			 * region is written on it, so its barrier orders the write after every frame already submitted there and
			 * before every frame submitted after it. A graphics-family queue.
			 * @param dstImage A reference to the destination image (GPU side).
			 * @param region The buffer-to-image copy region to update.
			 * @return bool
			 */
			[[nodiscard]]
			bool transferRegion (const std::shared_ptr< Device > & device, Queue & readerQueue, Image & dstImage, const VkBufferImageCopy & region) const noexcept;

			/**
			 * @brief Returns whether the image transfer operation is valid for usage.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isCreated () const
			{
				if ( m_stagingBuffer == nullptr )
				{
					return false;
				}

				if ( m_transferCommandBuffer == nullptr )
				{
					return false;
				}

				if ( m_graphicsCommandBuffer == nullptr )
				{
					return false;
				}

				if ( m_operationFence == nullptr )
				{
					return false;
				}

				if ( m_semaphore == nullptr )
				{
					return false;
				}

				return true;
			}

			/**
			 * @brief Returns if this transfer operation is available for a new transfer.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isAvailable () const noexcept
			{
				if ( m_operationFence == nullptr )
				{
					return false;
				}

				return m_operationFence->getStatus() == Sync::FenceStatus::Ready;
			}

			/**
			 * @brie Declares the operation in use for a new transfer.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			setRequestedForTransfer () const noexcept
			{
				if ( m_operationFence == nullptr )
				{
					return false;
				}

				if ( !(*m_transferCommandBuffer).reset() || !(*m_graphicsCommandBuffer).reset() )
				{
					return false;
				}

				return (*m_operationFence).reset();
			}

			/**
			 * @brief Returns the access of the staging buffer to write data.
			 * @return Buffer *
			 */
			[[nodiscard]]
			Buffer *
			stagingBuffer () const noexcept
			{
				return m_stagingBuffer.get();
			}

			/**
			 * @brief Returns the staging buffer capacity.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			bytes () const noexcept
			{
				if ( m_stagingBuffer == nullptr )
				{
					return 0;
				}

				return m_stagingBuffer->bytes();
			}

			/**
			 * @brief Resizes the staging buffer to a new capacity.
			 * @param bytes New bytes size.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			expanseStagingBufferCapacityTo (size_t bytes) const noexcept
			{
				if ( m_stagingBuffer == nullptr )
				{
					return false;
				}

				return m_stagingBuffer->recreateOnHardware(bytes);
			}

			/**
			 * @brief Records the moment this operation was last reserved for a transfer.
			 * @note Called under the transfer manager's lock, like every use of an operation.
			 * @param now The reservation time.
			 */
			void
			setLastUse (std::chrono::steady_clock::time_point now) noexcept
			{
				m_lastUse = now;
			}

			/**
			 * @brief Returns the moment this operation was last reserved for a transfer.
			 * @return std::chrono::steady_clock::time_point
			 */
			[[nodiscard]]
			std::chrono::steady_clock::time_point
			lastUse () const noexcept
			{
				return m_lastUse;
			}

		private:

			/**
			 * @brief Performs the first step of image transfer.
			 * @param device A reference to the device smart-pointer.
			 * @param dstImage A reference to the destination image (GPU side).
			 * @param offset An offset in the image buffer where to start writing data.
			 * @return bool
			 */
			[[nodiscard]]
			bool transferToGPU (const std::shared_ptr< Device > & device, Image & dstImage, VkDeviceSize offset) const noexcept;

			/**
			 * @brief Performs the second step of image transfer.
			 * @param device A reference to the device smart-pointer.
			 * @param dstImage A reference to the destination image (GPU side).
			 * @return bool
			 */
			[[nodiscard]]
			bool finalizeForGPU (const std::shared_ptr< Device > & device, Image & dstImage) const noexcept;

			std::unique_ptr< Buffer > m_stagingBuffer;
			std::unique_ptr< CommandBuffer > m_transferCommandBuffer;
			std::unique_ptr< CommandBuffer > m_graphicsCommandBuffer;
			std::unique_ptr< Sync::Fence > m_operationFence;
			std::unique_ptr< Sync::Semaphore > m_semaphore;
			std::chrono::steady_clock::time_point m_lastUse;
	};
}
