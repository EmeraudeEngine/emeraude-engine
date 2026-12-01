/*
 * src/Vulkan/TransferManager.cpp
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

#include "TransferManager.hpp"

/* STL inclusions. */
#include <algorithm>
#include <chrono>
#include <compare>
#include <cstddef>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

/* Local inclusions. */
#include "Buffer.hpp"
#include "CommandBuffer.hpp"
#include "Device.hpp"
#include "Image.hpp"
#include "Math/Base.hpp"
#include "PixelFactory/Types.hpp"
#include "Sync/Fence.hpp"
#include "Sync/ImageMemoryBarrier.hpp"
#include "Vulkan/BufferTransferOperation.hpp"
#include "Vulkan/CommandPool.hpp"
#include "Vulkan/ImageTransferOperation.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/Queue.hpp"
#include "Vulkan/Types.hpp"

namespace EmEn::Vulkan
{
	using namespace Base;
	using namespace Base::PixelFactory;

	namespace
	{
		/** @brief How the values of one image layer leave the staging buffer as floats. */
		enum class FloatLayout : uint8_t
		{
			/** Four half-floats per pixel: R16G16B16A16_SFLOAT. */
			HalfRGBA,
			/** One 32-bit float per pixel: the depth of D32_SFLOAT and D32_SFLOAT_S8_UINT. */
			Float32,
			/** One 16-bit unsigned normalized value per pixel: the depth of D16_UNORM and D16_UNORM_S8_UINT. */
			UNorm16,
			/** One 32-bit word per pixel, its low 24 bits an unsigned normalized value: the depth of
			 * X8_D24_UNORM_PACK32 and D24_UNORM_S8_UINT. */
			UNorm24
		};

		/**
		 * @brief Returns whether a format holds a depth.
		 * @param format The format of an image.
		 * @return bool
		 */
		[[nodiscard]]
		constexpr
		bool
		isDepthFormat (VkFormat format) noexcept
		{
			switch ( format )
			{
				case VK_FORMAT_D16_UNORM :
				case VK_FORMAT_X8_D24_UNORM_PACK32 :
				case VK_FORMAT_D32_SFLOAT :
				case VK_FORMAT_D16_UNORM_S8_UINT :
				case VK_FORMAT_D24_UNORM_S8_UINT :
				case VK_FORMAT_D32_SFLOAT_S8_UINT :
					return true;

				default :
					return false;
			}
		}

		/**
		 * @brief Returns the aspects a layout transition of an image must name to read one of them.
		 * @note A combined depth / stencil image changes its layout as a whole: a barrier naming its depth alone is
		 * invalid without separate depth / stencil layouts.
		 * @param format The format of the image.
		 * @param aspectMask The aspect which is read.
		 * @return VkImageAspectFlags
		 */
		[[nodiscard]]
		constexpr
		VkImageAspectFlags
		transitionAspects (VkFormat format, VkImageAspectFlags aspectMask) noexcept
		{
			switch ( format )
			{
				case VK_FORMAT_D16_UNORM_S8_UINT :
				case VK_FORMAT_D24_UNORM_S8_UINT :
				case VK_FORMAT_D32_SFLOAT_S8_UINT :
					return VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;

				default :
					return aspectMask;
			}
		}

		/**
		 * @brief Returns how an aspect of a format is read as floats.
		 * @param format The format of the image.
		 * @param aspectMask The aspect which is read.
		 * @return std::optional< FloatLayout > Nothing for what is not read as floats.
		 */
		[[nodiscard]]
		constexpr
		std::optional< FloatLayout >
		floatLayoutOf (VkFormat format, VkImageAspectFlags aspectMask) noexcept
		{
			if ( format == VK_FORMAT_R16G16B16A16_SFLOAT && aspectMask == VK_IMAGE_ASPECT_COLOR_BIT )
			{
				return FloatLayout::HalfRGBA;
			}

			if ( aspectMask != VK_IMAGE_ASPECT_DEPTH_BIT )
			{
				return std::nullopt;
			}

			switch ( format )
			{
				case VK_FORMAT_D32_SFLOAT :
				case VK_FORMAT_D32_SFLOAT_S8_UINT :
					return FloatLayout::Float32;

				case VK_FORMAT_D16_UNORM :
				case VK_FORMAT_D16_UNORM_S8_UINT :
					return FloatLayout::UNorm16;

				case VK_FORMAT_X8_D24_UNORM_PACK32 :
				case VK_FORMAT_D24_UNORM_S8_UINT :
					return FloatLayout::UNorm24;

				default :
					return std::nullopt;
			}
		}

		/**
		 * @brief Returns the number of bytes one pixel takes in the staging buffer.
		 * @param layout How the layer is read.
		 * @return size_t
		 */
		[[nodiscard]]
		constexpr
		size_t
		bytesPerPixel (FloatLayout layout) noexcept
		{
			switch ( layout )
			{
				case FloatLayout::HalfRGBA :
					return 4 * sizeof(uint16_t);

				case FloatLayout::UNorm16 :
					return sizeof(uint16_t);

				case FloatLayout::Float32 :
				case FloatLayout::UNorm24 :
					return sizeof(uint32_t);
			}

			return 0;
		}

		/**
		 * @brief Decodes a mapped staging buffer into floats, as the layout says.
		 * @param mapped The start of the mapped buffer, holding at least values.size() values of the layout's type.
		 * @param layout How the layer is read.
		 * @param values The floats to fill: four per pixel for HalfRGBA, one otherwise.
		 */
		void
		decodeAsFloats (const void * mapped, FloatLayout layout, std::span< float > values) noexcept
		{
			switch ( layout )
			{
				case FloatLayout::HalfRGBA :
					std::ranges::transform(std::span< const uint16_t >{static_cast< const uint16_t * >(mapped), values.size()}, values.begin(), [] (uint16_t half) {
						return Math::halfToFloat(half);
					});
					break;

				case FloatLayout::Float32 :
					std::ranges::copy(std::span< const float >{static_cast< const float * >(mapped), values.size()}, values.begin());
					break;

				case FloatLayout::UNorm16 :
					std::ranges::transform(std::span< const uint16_t >{static_cast< const uint16_t * >(mapped), values.size()}, values.begin(), [] (uint16_t depth) {
						return static_cast< float >(depth) / 65535.0F;
					});
					break;

				case FloatLayout::UNorm24 :
					std::ranges::transform(std::span< const uint32_t >{static_cast< const uint32_t * >(mapped), values.size()}, values.begin(), [] (uint32_t word) {
						return static_cast< float >(word & 0x00FFFFFFU) / 16777215.0F;
					});
					break;
			}
		}
	}

	bool
	TransferManager::onInitialize () noexcept
	{
		if ( m_device == nullptr || !m_device->isCreated() )
		{
			Tracer::error(ClassId, "No valid device set at startup !");

			return false;
		}

		m_transferCommandPool = std::make_shared< CommandPool >(m_device, m_device->getPrimaryTransferFamilyIndex(), true, true, false);
		m_transferCommandPool->setIdentifier(ClassId, "Transfer", "CommandPool");

		if ( !m_transferCommandPool->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create the transfer command pool !");

			m_transferCommandPool.reset();

			return false;
		}

		/* NOTE: The transition command buffer and fence are guarded: initialized under the lock like every later use. */
		const Base::MutexLock lock{m_transferOperationsAccess};

		/* Read the queue configuration from the device. */
		if ( m_device->hasBasicSupport() )
		{
			m_imageLayoutTransitionCommandBuffer = std::make_unique< CommandBuffer >(m_transferCommandPool, true);
			m_imageLayoutTransitionCommandBuffer->setIdentifier(ClassId, "ImageLayoutTransition", "CommandBuffer");
		}
		else
		{
			m_graphicsCommandPool = std::make_shared< CommandPool >(m_device, m_device->getPrimaryFamilyIndex(), true, true, false);
			m_graphicsCommandPool->setIdentifier(ClassId, "Specific", "CommandPool");

			if ( !m_graphicsCommandPool->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create the specific command pool !");

				m_graphicsCommandPool.reset();

				return false;
			}

			m_imageLayoutTransitionCommandBuffer = std::make_unique< CommandBuffer >(m_graphicsCommandPool, true);
			m_imageLayoutTransitionCommandBuffer->setIdentifier(ClassId, "ImageLayoutTransition", "CommandBuffer");
		}

		m_imageLayoutTransitionFence = std::make_unique< Sync::Fence >(m_device);
		m_imageLayoutTransitionFence->setIdentifier(ClassId, "ImageLayoutTransition", "Fence");

		if ( !m_imageLayoutTransitionFence->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create the image layout transition fence !");

			m_imageLayoutTransitionFence = nullptr;

			return false;
		}

		return true;
	}

	bool
	TransferManager::onTerminate () noexcept
	{
		m_device->waitIdle("TransferManager::onTerminate()");

		{
			const Base::MutexLock lock{m_transferOperationsAccess};

			m_imageLayoutTransitionFence = nullptr;
			m_imageLayoutTransitionCommandBuffer = nullptr;

			m_bufferTransferOperations.clear();
			m_imageTransferOperations.clear();

			/* The queue belongs to the device released below. */
			m_readBackQueue = nullptr;
		}

		m_graphicsCommandPool.reset();
		m_transferCommandPool.reset();

		m_device.reset();

		return true;
	}

	void
	TransferManager::setReadBackQueue (const Queue * queue) noexcept
	{
		const Base::MutexLock lock{m_transferOperationsAccess};

		m_readBackQueue = queue;
	}

	bool
	TransferManager::transitionImageLayout (Image & image, VkImageAspectFlags aspectMask, VkImageLayout oldLayout, VkImageLayout newLayout) const noexcept
	{
		const Base::MutexLock lock{m_transferOperationsAccess};

		if ( !(*m_imageLayoutTransitionFence).reset() )
		{
			TraceError{ClassId} << "Unable to reset the image layout transition fence for the image '" << image.identifier() << "' !";

			return false;
		}

		if ( !m_imageLayoutTransitionCommandBuffer->begin() )
		{
			TraceError{ClassId} << "Unable to begin the image layout transition command buffer for the image '" << image.identifier() << "' !";

			return false;
		}

		/* NOTE: GPU checkpoint — pinpoints a DEVICE_LOST that strikes during a transfer-queue layout transition. */
		m_device->setCheckpoint(m_imageLayoutTransitionCommandBuffer->handle(), "transfer:image-layout-transition");

		VkAccessFlags srcAccessMask = VK_IMAGE_ASPECT_NONE;
		VkAccessFlags dstAccessMask = VK_IMAGE_ASPECT_NONE;

		VkPipelineStageFlags sourceStage = VK_PIPELINE_STAGE_NONE;
		VkPipelineStageFlags destinationStage = VK_PIPELINE_STAGE_NONE;

		if ( oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL )
		{
			srcAccessMask = VK_IMAGE_ASPECT_NONE;
			dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

			sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
			destinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
		}
		else if ( oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL )
		{
			srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
			dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

			sourceStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
			destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
		}
		else if ( oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL )
		{
			srcAccessMask = VK_IMAGE_ASPECT_NONE;
			dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

			sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
			destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
		}
		else if ( oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL )
		{
			srcAccessMask = VK_IMAGE_ASPECT_NONE;
			dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;

			sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
			destinationStage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
		}
		else if ( oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL )
		{
			srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
			dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

			sourceStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
			destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
		}
		else if ( oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL )
		{
			srcAccessMask = VK_IMAGE_ASPECT_NONE;
			dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

			sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
			destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
		}
		else
		{
			TraceError{ClassId} << "Unsupported layout transition for the image '" << image.identifier() << "' !";

			return false;
		}

		const Sync::ImageMemoryBarrier barrier{image, srcAccessMask, dstAccessMask, oldLayout, newLayout, aspectMask};

		m_imageLayoutTransitionCommandBuffer->pipelineBarrier(barrier, sourceStage, destinationStage);

		if ( !m_imageLayoutTransitionCommandBuffer->end() )
		{
			TraceError{ClassId} << "Unable to end the image layout transition command buffer for the image '" << image.identifier() << "' !";

			return false;
		}

		const auto * queue = m_device->getPrimaryQueue(QueuePriority::High);

		/* NOTE: This write of the image waits for its previous writes, and its readers wait for it on the GPU
		 * (Device::uploadFrontier()): the fence wait below orders the HOST only, never another queue's reads. */
		const auto previousWrites = image.pendingWrites();

		uint64_t writeValue = 0;

		if ( !queue->submit(*m_imageLayoutTransitionCommandBuffer, SynchInfo{}.waitsFor({previousWrites.data(), previousWrites.size()}).withFence(m_imageLayoutTransitionFence->handle()).tracksCompletion(writeValue)) )
		{
			TraceError{ClassId} << "Unable to submit the image layout transition command buffer for the image '" << image.identifier() << "' !";

			return false;
		}

		image.recordPendingSubmission(*queue, writeValue);
		m_device->publishUploadPoint(*queue, writeValue);

		if ( !m_imageLayoutTransitionFence->wait() )
		{
			TraceError{ClassId} << "Unable to wait the image layout transition command fence for the image '" << image.identifier() << "' !";

			return false;
		}

		image.setCurrentImageLayout(newLayout);

		return true;
	}

	bool
	TransferManager::downloadBuffer (const Buffer & sourceBuffer, std::span< std::byte > destination) noexcept
	{
		/* [VULKAN-CPU-SYNC] Transfer from GPU (Abusive lock!) */
		const Base::MutexLock lock{m_transferOperationsAccess};

		if ( !this->usable() )
		{
			TraceError{ClassId} << "The transfer manager is not usable !";

			return false;
		}

		if ( (sourceBuffer.createInfo().usage & VK_BUFFER_USAGE_TRANSFER_SRC_BIT) == 0 )
		{
			TraceError{ClassId} << "The buffer '" << sourceBuffer.identifier() << "' has not been created with VK_BUFFER_USAGE_TRANSFER_SRC_BIT, it cannot be downloaded !";

			return false;
		}

		const auto bytes = sourceBuffer.bytes();

		if ( bytes == 0 || destination.size() != bytes )
		{
			TraceError{ClassId} << "The buffer '" << sourceBuffer.identifier() << "' holds " << bytes << " bytes, the destination " << destination.size() << " !";

			return false;
		}

		/* NOTE: A temporary staging buffer of its own, CPU-cached for the read: a reusable transfer operation is only
		 * freed by its own fence, which a download does not signal. */
		const auto stagingBuffer = std::make_unique< Buffer >(m_device, 0, bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true);
		stagingBuffer->setHostReadable(true);
		stagingBuffer->setIdentifier(ClassId, "BufferDownload", "Buffer");
		stagingBuffer->setMemoryFamily(MemoryFamily::Readback, ClassId);

		if ( !stagingBuffer->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create a " << bytes << " bytes download buffer !";

			return false;
		}

		const auto commandPool = m_graphicsCommandPool ? m_graphicsCommandPool : m_transferCommandPool;
		const auto commandBuffer = std::make_unique< CommandBuffer >(commandPool, true);
		commandBuffer->setIdentifier(ClassId, "BufferDownload", "CommandBuffer");

		if ( !commandBuffer->begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT) )
		{
			TraceError{ClassId} << "Unable to begin the buffer download command buffer !";

			return false;
		}

		/* GPU checkpoint (VK_NV_device_diagnostic_checkpoints): a lost device names the last region reached. */
		commandBuffer->setCheckpoint("transfer:buffer-download");

		commandBuffer->copy(sourceBuffer, *stagingBuffer, 0, 0, bytes);

		if ( !commandBuffer->end() )
		{
			TraceError{ClassId} << "Unable to end the buffer download command buffer !";

			return false;
		}

		const auto downloadFence = std::make_unique< Sync::Fence >(m_device, 0);
		downloadFence->setIdentifier(ClassId, "BufferDownload", "Fence");

		if ( !downloadFence->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create the buffer download fence !";

			return false;
		}

		const auto * queue = m_device->getPrimaryQueue(QueuePriority::High);

		if ( !queue->submit(*commandBuffer, SynchInfo{}.withFence(downloadFence->handle())) || !downloadFence->wait() )
		{
			TraceError{ClassId} << "Unable to download the buffer '" << sourceBuffer.identifier() << "' !";

			return false;
		}

		const auto * pointer = stagingBuffer->mapMemoryAs< const std::byte >();

		if ( pointer == nullptr )
		{
			return false;
		}

		std::copy_n(pointer, bytes, destination.data());

		stagingBuffer->unmapMemory();

		return true;
	}

	bool
	TransferManager::isImageLayerDownloadable (const Image & sourceImage, uint32_t arrayLayer) const noexcept
	{
		if ( !this->usable() )
		{
			TraceError{ClassId} << "The transfer manager is not usable !";

			return false;
		}

		const auto & imageCreateInfo = sourceImage.createInfo();

		/* NOTE: Reading an image back is a TRANSFER_SRC operation, and no layout transition can
		 * substitute for the missing usage: vkCmdCopyImageToBuffer and vkCmdBlitImage both require
		 * VK_IMAGE_USAGE_TRANSFER_SRC_BIT on the source (VUID-vkCmdCopyImageToBuffer-srcImage-00186,
		 * VUID-vkCmdBlitImage-srcImage-00219). This used to fall back on "transition the source to
		 * GENERAL and blit it into a scratch image", which is invalid by construction — GENERAL
		 * grants a layout, never a usage — and only produced validation errors. Fail here instead:
		 * an image the engine intends to read back must DECLARE it at creation. */
		if ( (imageCreateInfo.usage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) == 0 )
		{
			TraceError{ClassId} <<
				"The image '" << sourceImage.identifier() << "' has not been created with "
				"VK_IMAGE_USAGE_TRANSFER_SRC_BIT, it cannot be downloaded ! "
				"Add the usage flag where the image is created.";

			return false;
		}

		/* NOTE: Refused, never clamped: the caller would get another layer's pixels without knowing it (the copy read
		 * layer 0 whatever was asked until 2026-11-14). */
		if ( arrayLayer >= imageCreateInfo.arrayLayers )
		{
			TraceError{ClassId} << "The image '" << sourceImage.identifier() << "' has " << imageCreateInfo.arrayLayers << " array layer(s), the layer " << arrayLayer << " cannot be downloaded !";

			return false;
		}

		return true;
	}

	std::unique_ptr< Buffer >
	TransferManager::copyImageLayerToHostBuffer (const Image & sourceImage, const ImageLayerRead & read, size_t requiredBytes) noexcept
	{
		/* ⚠️ The copy is submitted on the queue which RENDERS the image, and on no other (setReadBackQueue()). */
		if ( m_readBackQueue == nullptr )
		{
			TraceError{ClassId} << "No read-back queue: the owner of the images names the queue which renders them (setReadBackQueue()) !";

			return nullptr;
		}

		const auto currentLayout = read.currentLayout;
		const auto aspectMask = read.aspectMask;
		const auto barrierAspects = transitionAspects(sourceImage.createInfo().format, aspectMask);

		/* NOTE: A temporary staging buffer of its own, CPU-cached for the read. A reusable image transfer operation is
		 * only freed by its own fence, which this download never signalled: every call used to leave one reserved for
		 * the engine's life (measured 2026-10-04: 13 operations busy after 13 downloads). */
		auto stagingBuffer = std::make_unique< Buffer >(m_device, 0, requiredBytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true);
		stagingBuffer->setHostReadable(true);
		stagingBuffer->setIdentifier(ClassId, "ImageDownload", "Buffer");
		stagingBuffer->setMemoryFamily(MemoryFamily::Readback, ClassId);

		if ( !stagingBuffer->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create a " << requiredBytes << " bytes download buffer !";

			return nullptr;
		}

		/* Use graphics command pool to match the graphics queue family. */
		auto commandPool = m_graphicsCommandPool ? m_graphicsCommandPool : m_transferCommandPool;
		auto commandBuffer = std::make_unique< CommandBuffer >(commandPool, true);
		commandBuffer->setIdentifier(ClassId, "ImageDownload", "CommandBuffer");

		if ( !commandBuffer->begin() )
		{
			TraceError{ClassId} << "Unable to begin image download command buffer !";

			return nullptr;
		}

		/* GPU checkpoint (VK_NV_device_diagnostic_checkpoints): a lost device names the last region reached. */
		commandBuffer->setCheckpoint("transfer:image-download");

		/* The source declares TRANSFER_SRC_BIT (verified above): transition it straight to
		 * TRANSFER_SRC_OPTIMAL, the copy reads it from there. */
		if ( currentLayout != VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL )
		{
			VkAccessFlags srcAccessMask = VK_ACCESS_NONE;
			VkPipelineStageFlags sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;

			if ( currentLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL || currentLayout == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR )
			{
				srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
				sourceStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			}
			else if ( currentLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL )
			{
				srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
				sourceStage = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
			}
			else if ( currentLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL )
			{
				srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
				sourceStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
			}
			else if ( currentLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL )
			{
				/* A shadow map between two frames: sampled by the lighting, tested by its own pass. */
				srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
				sourceStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
			}

			const Sync::ImageMemoryBarrier barrier{
				sourceImage,
				srcAccessMask,
				VK_ACCESS_TRANSFER_READ_BIT,
				currentLayout,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				barrierAspects
			};
			commandBuffer->pipelineBarrier(barrier, sourceStage, VK_PIPELINE_STAGE_TRANSFER_BIT);
		}

		/* Copy the source image into the staging buffer. */
		VkBufferImageCopy region{};
		region.bufferOffset = 0;
		region.bufferRowLength = 0;
		region.bufferImageHeight = 0;
		region.imageSubresource.aspectMask = aspectMask;
		region.imageSubresource.mipLevel = 0;
		region.imageSubresource.baseArrayLayer = read.arrayLayer;
		region.imageSubresource.layerCount = 1;
		region.imageOffset = {.x = 0, .y = 0, .z = 0};
		region.imageExtent = sourceImage.createInfo().extent;

		vkCmdCopyImageToBuffer(
			commandBuffer->handle(),
			sourceImage.handle(),
			VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
			stagingBuffer->handle(),
			1,
			&region
		);

		/* Transition source back to original layout if we modified it directly. */
		if ( currentLayout != VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL )
		{
			VkAccessFlags dstAccessMask = VK_ACCESS_NONE;
			VkPipelineStageFlags destinationStage = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;

			if ( currentLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL || currentLayout == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR )
			{
				dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
				destinationStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			}
			else if ( currentLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL )
			{
				dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
				destinationStage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
			}
			else if ( currentLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL )
			{
				dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
				destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
			}
			else if ( currentLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL )
			{
				dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
				destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
			}

			const Sync::ImageMemoryBarrier barrier{
				sourceImage,
				VK_ACCESS_TRANSFER_READ_BIT,
				dstAccessMask,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				currentLayout,
				barrierAspects
			};
			commandBuffer->pipelineBarrier(barrier, VK_PIPELINE_STAGE_TRANSFER_BIT, destinationStage);
		}

		if ( !commandBuffer->end() )
		{
			TraceError{ClassId} << "Unable to end image download command buffer !";

			return nullptr;
		}

		// Create fence for synchronization
		auto downloadFence = std::make_unique< Sync::Fence >(m_device, 0);
		downloadFence->setIdentifier(ClassId, "ImageDownload", "Fence");

		if ( !downloadFence->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create image download fence !";

			return nullptr;
		}

		/* Submit and wait.
		 * ⚠️ On the queue which renders the image, never on "a" queue of the family (Device::getPrimaryQueue() hands
		 * them out in rotation): the submissions of one queue are ordered, so the two barriers above place the copy
		 * after the last pass which wrote the image and the next pass after the copy. On another queue nothing
		 * ordered them — neither the barriers nor a Device::waitIdle() before the call, the render thread being free
		 * to submit meanwhile: faces 4 and 5 of a shadow cube were read empty, the copy landing between the two
		 * groups of views of its multiview pass (2026-11-15). */
		if ( !m_readBackQueue->submit(*commandBuffer, SynchInfo{}.withFence(downloadFence->handle())) )
		{
			TraceError{ClassId} << "Unable to submit image download command buffer !";

			return nullptr;
		}

		if ( !downloadFence->wait() )
		{
			TraceError{ClassId} << "Unable to wait for image download fence !";

			return nullptr;
		}

		return stagingBuffer;
	}

	bool
	TransferManager::downloadImage (const Image & sourceImage, uint32_t arrayLayer, VkImageLayout currentLayout, VkImageAspectFlags aspectMask, Pixmap< uint8_t > & pixmap) noexcept
	{
		/* [VULKAN-CPU-SYNC] Transfer from GPU (Abusive lock!) */
		const Base::MutexLock lock{m_transferOperationsAccess};

		if ( !this->isImageLayerDownloadable(sourceImage, arrayLayer) )
		{
			return false;
		}

		const auto & imageCreateInfo = sourceImage.createInfo();
		const auto extent = imageCreateInfo.extent;
		const auto format = imageCreateInfo.format;

		/* Calculate bytes per pixel based on format. */
		/* NOTE: A depth is not a byte. Until 2026-11-14 the depth formats were sized at four bytes per pixel and handed to
		 * a one-channel 8-bit pixmap, which refused that size AFTER the GPU copy: no depth was ever read back. A depth
		 * goes into a Pixmap< float > (the other overload); the stencil of a combined format is not read. */
		if ( isDepthFormat(format) )
		{
			TraceError{ClassId} << "The image '" << sourceImage.identifier() << "' has the depth format " << static_cast< int32_t >(format) << ": a depth is downloaded as floats, into a Pixmap< float > !";

			return false;
		}

		uint32_t bytesPerPixel = 0;
		ChannelMode channelMode = ChannelMode::RGBA;

		switch ( format )
		{
			case VK_FORMAT_R8G8B8A8_UNORM:
			case VK_FORMAT_B8G8R8A8_UNORM:
			case VK_FORMAT_R8G8B8A8_SRGB:
			case VK_FORMAT_B8G8R8A8_SRGB:
				bytesPerPixel = 4;
				channelMode = ChannelMode::RGBA;
				break;

			case VK_FORMAT_R8G8B8_UNORM:
			case VK_FORMAT_B8G8R8_UNORM:
			case VK_FORMAT_R8G8B8_SRGB:
			case VK_FORMAT_B8G8R8_SRGB:
				bytesPerPixel = 3;
				channelMode = ChannelMode::RGB;
				break;

			case VK_FORMAT_S8_UINT:
				bytesPerPixel = 1; /* Stencil only. */
				channelMode = ChannelMode::Grayscale;
				break;

			default:
				/* NOTE: Owner ruling (2026-10-01): an unknown format is REFUSED. Sizing it as RGBA8 gave a 16-bit
				 * colour target (8 bytes per pixel) a staging buffer half too small: the GPU copy wrote past it. */
				TraceError{ClassId} << "The image '" << sourceImage.identifier() << "' has the format " << static_cast< int32_t >(format) << ", which cannot be downloaded as bytes (8-bit RGB(A) / BGR(A), UNORM or sRGB, and S8_UINT only; R16G16B16A16_SFLOAT goes into a Pixmap< float >) !";

				return false;
		}

		const size_t requiredBytes = static_cast< size_t >(extent.width) * extent.height * bytesPerPixel;

		const auto stagingBuffer = this->copyImageLayerToHostBuffer(sourceImage, {.arrayLayer = arrayLayer, .currentLayout = currentLayout, .aspectMask = aspectMask}, requiredBytes);

		if ( stagingBuffer == nullptr )
		{
			return false;
		}

		/* Map staging buffer and copy to pixmap. */
		auto * pointer = stagingBuffer->mapMemoryAs< uint8_t >();

		if ( pointer == nullptr )
		{
			return false;
		}

		/* Copy data from staging buffer to pixmap. */
		const auto copied = pixmap.initialize(extent.width, extent.height, channelMode, {pointer, requiredBytes});

		stagingBuffer->unmapMemory();

		return copied;
	}

	bool
	TransferManager::downloadImage (const Image & sourceImage, uint32_t arrayLayer, VkImageLayout currentLayout, VkImageAspectFlags aspectMask, Pixmap< float > & pixmap) noexcept
	{
		/* [VULKAN-CPU-SYNC] Transfer from GPU (Abusive lock!) */
		const Base::MutexLock lock{m_transferOperationsAccess};

		if ( !this->isImageLayerDownloadable(sourceImage, arrayLayer) )
		{
			return false;
		}

		const auto & imageCreateInfo = sourceImage.createInfo();
		const auto extent = imageCreateInfo.extent;

		/* NOTE: A short list, on purpose (owner ruling 2026-10-01: an unknown format is refused, the staging buffer is
		 * sized from the real one): the colour of R16G16B16A16_SFLOAT — the engine's HDR targets — and the depth of
		 * the six depth formats, one value per pixel (a shadow map; 2026-11-14). */
		const auto layout = floatLayoutOf(imageCreateInfo.format, aspectMask);

		if ( !layout.has_value() )
		{
			TraceError{ClassId} << "The image '" << sourceImage.identifier() << "' has the format " << static_cast< int32_t >(imageCreateInfo.format) << ", whose aspect " << aspectMask << " cannot be downloaded as floats (the colour of R16G16B16A16_SFLOAT, or the depth of a depth format) !";

			return false;
		}

		const bool isColor = *layout == FloatLayout::HalfRGBA;
		const size_t pixelCount = static_cast< size_t >(extent.width) * extent.height;

		const auto stagingBuffer = this->copyImageLayerToHostBuffer(sourceImage, {.arrayLayer = arrayLayer, .currentLayout = currentLayout, .aspectMask = aspectMask}, pixelCount * bytesPerPixel(*layout));

		if ( stagingBuffer == nullptr )
		{
			return false;
		}

		if ( !pixmap.initialize(extent.width, extent.height, isColor ? ChannelMode::RGBA : ChannelMode::Grayscale) )
		{
			TraceError{ClassId} << "Unable to initialize a " << extent.width << "x" << extent.height << " floating-point pixmap !";

			return false;
		}

		const auto * mapped = stagingBuffer->mapMemory();

		if ( mapped == nullptr )
		{
			return false;
		}

		/* NOTE: Every value is kept as the GPU wrote it, a NaN or an infinity included: the caller decides. */
		decodeAsFloats(mapped, *layout, pixmap.data());

		stagingBuffer->unmapMemory();

		return true;
	}

	void
	TransferManager::noteUploaded (MemoryFamily family, size_t bytes) const noexcept
	{
		if ( m_device != nullptr )
		{
			m_device->memoryLedger().noteUploaded(family, bytes);
		}
	}

	BufferTransferOperation *
	TransferManager::getAndReserveBufferTransferOperation (size_t requiredBytes) noexcept
	{
		BufferTransferOperation * operation = nullptr;

		/* Try to get an existing one with the right size... */
		for ( auto & transferOperation : m_bufferTransferOperations )
		{
			if ( !transferOperation.isAvailable() )
			{
				continue;
			}

			if ( requiredBytes <= transferOperation.bytes() )
			{
				//TraceDebug{ClassId} << "Re-use a buffer transfer operation of " << transferOperation.bytes() << " bytes for " << requiredBytes << " bytes! (A)";

				operation = &transferOperation;

				break;
			}
		}

		/* Try to get a free one for reallocation. */
		if ( operation == nullptr )
		{
			for ( auto & transferOperation : m_bufferTransferOperations )
			{
				if ( !transferOperation.isAvailable() )
				{
					continue;
				}

				if ( requiredBytes > transferOperation.bytes() )
				{
					//TraceDebug{ClassId} << "Resizing buffer transfer operation (" << transferOperation.bytes() << " bytes -> " << requiredBytes << " bytes) ...";

					if ( !transferOperation.expanseStagingBufferCapacityTo(requiredBytes) )
					{
						continue;
					}
				}
				/*else
				{
					TraceDebug{ClassId} << "Re-use a buffer transfer operation of " << transferOperation.bytes() << " bytes for " << requiredBytes << " bytes! (B)";
				}*/

				operation = &transferOperation;

				break;
			}
		}

		/* ... Or create a new one. */
		if ( operation == nullptr )
		{
			//TraceDebug{ClassId} << "Creating a new buffer transfer operation of " << requiredBytes << " bytes ...";

			auto & transferOperation = m_bufferTransferOperations.emplace_back();

			if ( !transferOperation.createOnHardware(m_transferCommandPool, m_graphicsCommandPool, requiredBytes) )
			{
				TraceError{ClassId} << "Unable to create a new staging buffer of " << requiredBytes << " bytes !";

				/* NOTE: A half-built operation has no fence: it would never be available, never reused nor released. */
				m_bufferTransferOperations.pop_back();

				return nullptr;
			}

			operation = &transferOperation;
		}

		if ( !operation->setRequestedForTransfer() )
		{
			TraceError{ClassId} << "Unable to get an available buffer transfer operation !";

			return nullptr;
		}

		operation->setLastUse(std::chrono::steady_clock::now());

		return operation;
	}

	ImageTransferOperation *
	TransferManager::getAndReserveImageTransferOperation (size_t requiredBytes) noexcept
	{
		ImageTransferOperation * operation = nullptr;

		/* Try to get an existing one with the right size... */
		for ( auto & transferOperation : m_imageTransferOperations )
		{
			if ( !transferOperation.isAvailable() )
			{
				continue;
			}

			if ( requiredBytes <= transferOperation.bytes() )
			{
				//TraceDebug{ClassId} << "Re-use an image transfer operation of " << transferOperation.bytes() << " bytes for " << requiredBytes << " bytes! (A)";

				operation = &transferOperation;

				break;
			}
		}

		/* Try to get a free one for reallocation. */
		if ( operation == nullptr )
		{
			for ( auto & transferOperation : m_imageTransferOperations )
			{
				if ( !transferOperation.isAvailable() )
				{
					continue;
				}

				if ( requiredBytes > transferOperation.bytes() )
				{
					//TraceDebug{ClassId} << "Resizing image transfer operation (" << transferOperation.bytes() << " bytes -> " << requiredBytes << " bytes) ...";

					if ( !transferOperation.expanseStagingBufferCapacityTo(requiredBytes) )
					{
						continue;
					}
				}
				/*else
				{
					TraceDebug{ClassId} << "Re-use an image transfer operation of " << transferOperation.bytes() << " bytes for " << requiredBytes << " bytes! (B)";
				}*/

				operation = &transferOperation;

				break;
			}
		}

		/* ... Or create a new one. */
		if ( operation == nullptr )
		{
			//TraceDebug{ClassId} << "Creating an image buffer transfer operation of " << requiredBytes << " bytes ...";

			auto & transferOperation = m_imageTransferOperations.emplace_back();

			if ( !transferOperation.createOnHardware(m_transferCommandPool, m_graphicsCommandPool, requiredBytes) )
			{
				TraceError{ClassId} << "Unable to create a new staging buffer of " << requiredBytes << " bytes !";

				/* NOTE: A half-built operation has no fence: it would never be available, never reused nor released. */
				m_imageTransferOperations.pop_back();

				return nullptr;
			}

			operation = &transferOperation;
		}

		if ( !operation->setRequestedForTransfer() )
		{
			TraceError{ClassId} << "Unable to get an available image transfer operation !";

			return nullptr;
		}

		operation->setLastUse(std::chrono::steady_clock::now());

		return operation;
	}

	void
	TransferManager::releaseIdleStagingBuffers () noexcept
	{
		/* NOTE: The analysis follows a try_lock() in a condition and the guard adopting it right after. */
		if ( !m_transferOperationsAccess.try_lock() )
		{
			return;
		}

		const Base::MutexLock lock{m_transferOperationsAccess, std::adopt_lock};

		const auto now = std::chrono::steady_clock::now();
		const auto intervalElapsed = now - m_lastStagingRelease >= StagingReleaseInterval;

		/* NOTE: std::erase_if applies the predicate exactly once per element, so the counters are exact. */
		const auto isReleasable = [this, now, intervalElapsed] (const auto & operation) noexcept {
			if ( !operation.isAvailable() )
			{
				return false;
			}

			if ( operation.bytes() <= StagingLargeBytes && ( !intervalElapsed || now - operation.lastUse() < StagingIdleDelay ) )
			{
				return false;
			}

			m_releasedStagingCount++;
			m_releasedStagingBytes += operation.bytes();

			return true;
		};

		std::erase_if(m_bufferTransferOperations, isReleasable);
		std::erase_if(m_imageTransferOperations, isReleasable);

		if ( !intervalElapsed )
		{
			return;
		}

		m_lastStagingRelease = now;

		/* NOTE: One line per interval at most: the large-buffer rule may release on every frame of a load. */
		if ( m_releasedStagingCount > 0 )
		{
			TraceInfo{ClassId} <<
				m_releasedStagingCount << " staging buffer" << ( m_releasedStagingCount > 1 ? "s" : "" ) << " released (" << ( static_cast< double >(m_releasedStagingBytes) / 1048576.0 ) << " MiB), " <<
				m_bufferTransferOperations.size() << " buffer and " << m_imageTransferOperations.size() << " image transfer operations kept.";

			m_releasedStagingCount = 0;
			m_releasedStagingBytes = 0;
		}
	}

	bool
	TransferManager::clearDepthImage (Image & image, float depthValue, uint32_t stencilValue) const noexcept
	{
		const Base::MutexLock lock{m_transferOperationsAccess};

		if ( !(*m_imageLayoutTransitionFence).reset() )
		{
			TraceError{ClassId} << "Unable to reset the fence for clearing the depth image '" << image.identifier() << "' !";

			return false;
		}

		if ( !m_imageLayoutTransitionCommandBuffer->begin() )
		{
			TraceError{ClassId} << "Unable to begin the command buffer for clearing the depth image '" << image.identifier() << "' !";

			return false;
		}

		/* GPU checkpoint (VK_NV_device_diagnostic_checkpoints): a lost device names the last region reached. */
		m_imageLayoutTransitionCommandBuffer->setCheckpoint("transfer:clear-depth-image");

		VkClearDepthStencilValue clearValue{};
		clearValue.depth = depthValue;
		clearValue.stencil = stencilValue;

		VkImageSubresourceRange subresourceRange{};
		subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
		subresourceRange.baseMipLevel = 0;
		subresourceRange.levelCount = 1;
		subresourceRange.baseArrayLayer = 0;
		subresourceRange.layerCount = image.createInfo().arrayLayers;

		vkCmdClearDepthStencilImage(
			m_imageLayoutTransitionCommandBuffer->handle(),
			image.handle(),
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
			&clearValue,
			1,
			&subresourceRange
		);

		if ( !m_imageLayoutTransitionCommandBuffer->end() )
		{
			TraceError{ClassId} << "Unable to end the command buffer for clearing the depth image '" << image.identifier() << "' !";

			return false;
		}

		const auto * queue = m_device->getPrimaryQueue(QueuePriority::High);

		/* NOTE: This write of the image waits for its previous writes, and its readers wait for it on the GPU
		 * (Device::uploadFrontier()): the fence wait below orders the HOST only, never another queue's reads. */
		const auto previousWrites = image.pendingWrites();

		uint64_t writeValue = 0;

		if ( !queue->submit(*m_imageLayoutTransitionCommandBuffer, SynchInfo{}.waitsFor({previousWrites.data(), previousWrites.size()}).withFence(m_imageLayoutTransitionFence->handle()).tracksCompletion(writeValue)) )
		{
			TraceError{ClassId} << "Unable to submit the command buffer for clearing the depth image '" << image.identifier() << "' !";

			return false;
		}

		image.recordPendingSubmission(*queue, writeValue);
		m_device->publishUploadPoint(*queue, writeValue);

		if ( !m_imageLayoutTransitionFence->wait() )
		{
			TraceError{ClassId} << "Unable to wait the fence for clearing the depth image '" << image.identifier() << "' !";

			return false;
		}

		return true;
	}

	bool
	TransferManager::clearColorImage (Image & image, VkClearColorValue clearColor) const noexcept
	{
		const Base::MutexLock lock{m_transferOperationsAccess};

		if ( !(*m_imageLayoutTransitionFence).reset() )
		{
			TraceError{ClassId} << "Unable to reset the fence for clearing the color image '" << image.identifier() << "' !";

			return false;
		}

		if ( !m_imageLayoutTransitionCommandBuffer->begin() )
		{
			TraceError{ClassId} << "Unable to begin the command buffer for clearing the color image '" << image.identifier() << "' !";

			return false;
		}

		/* GPU checkpoint (VK_NV_device_diagnostic_checkpoints): a lost device names the last region reached. */
		m_imageLayoutTransitionCommandBuffer->setCheckpoint("transfer:clear-color-image");

		/* EVERY mip level: an image cleared at mip 0 only leaves its chain undefined, and a sampler
		 * minifying it reads garbage (the imposter atlas samples its mips before its first bake). */
		VkImageSubresourceRange subresourceRange{};
		subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		subresourceRange.baseMipLevel = 0;
		subresourceRange.levelCount = image.createInfo().mipLevels;
		subresourceRange.baseArrayLayer = 0;
		subresourceRange.layerCount = image.createInfo().arrayLayers;

		vkCmdClearColorImage(
			m_imageLayoutTransitionCommandBuffer->handle(),
			image.handle(),
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
			&clearColor,
			1,
			&subresourceRange
		);

		if ( !m_imageLayoutTransitionCommandBuffer->end() )
		{
			TraceError{ClassId} << "Unable to end the command buffer for clearing the color image '" << image.identifier() << "' !";

			return false;
		}

		const auto * queue = m_device->getPrimaryQueue(QueuePriority::High);

		/* NOTE: This write of the image waits for its previous writes, and its readers wait for it on the GPU
		 * (Device::uploadFrontier()): the fence wait below orders the HOST only, never another queue's reads. */
		const auto previousWrites = image.pendingWrites();

		uint64_t writeValue = 0;

		if ( !queue->submit(*m_imageLayoutTransitionCommandBuffer, SynchInfo{}.waitsFor({previousWrites.data(), previousWrites.size()}).withFence(m_imageLayoutTransitionFence->handle()).tracksCompletion(writeValue)) )
		{
			TraceError{ClassId} << "Unable to submit the command buffer for clearing the color image '" << image.identifier() << "' !";

			return false;
		}

		image.recordPendingSubmission(*queue, writeValue);
		m_device->publishUploadPoint(*queue, writeValue);

		if ( !m_imageLayoutTransitionFence->wait() )
		{
			TraceError{ClassId} << "Unable to wait the fence for clearing the color image '" << image.identifier() << "' !";

			return false;
		}

		return true;
	}
}
