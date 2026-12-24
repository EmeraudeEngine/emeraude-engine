/*
 * src/Vulkan/CommandBuffer.hpp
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

/* Project configuration. */
#include "emeraude_config.hpp"

/* STL inclusions. */
#include <cstddef>
#include <cstdint>
#include <array>
#include <memory>
#include <span>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "AbstractObject.hpp"

/* Local inclusions for usages. */
#include "CommandPool.hpp"
#include "Framebuffer.hpp"
#include "PixelFactory/Color.hpp"
#include "Tracer.hpp"
#include "Vulkan/RenderPass.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Vulkan
	{
		namespace Sync
		{
			class Event;
			class GlobalMemoryBarrier;
			class BufferMemoryBarrier;
			class ImageMemoryBarrier;
		}

		class GraphicsPipeline;
		class ComputePipeline;
		class DescriptorSet;
		class PipelineLayout;
		class VertexBufferObject;
		class IndexBufferObject;
		class Buffer;
		class Image;
	}

	namespace Graphics::Geometry
	{
		class Interface;
	}
}

namespace EmEn::Vulkan
{
	/**
	 * @brief The command buffer wrapper class
	 * @extends EmEn::Vulkan::AbstractObject This object will use the command pool to get the device.
	 */
	class EMEN_LEAN_API CommandBuffer final : public AbstractObject
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"VulkanCommandBuffer"};

			/**
			 * @brief Constructs a command buffer.
			 * @param commandPool The reference to the command pool smart pointer.
			 * @param primaryLevel Set command as primary or secondary.
			 */
			explicit
			CommandBuffer (const std::shared_ptr< CommandPool > & commandPool, bool primaryLevel) noexcept
				: m_commandPool{commandPool},
				m_primaryLevel{primaryLevel}
			{
				if constexpr ( IsDebug )
				{
					if ( commandPool == nullptr || !commandPool->isCreated() )
					{
						Tracer::error(ClassId, "Command pool is null or not created to allocate this command buffer !");

						return;
					}
				}

				m_handle = m_commandPool->allocateCommandBuffer(primaryLevel);

				if ( m_handle == VK_NULL_HANDLE )
				{
					return;
				}

				this->setCreated();
			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			CommandBuffer (const CommandBuffer & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			CommandBuffer (CommandBuffer && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 */
			CommandBuffer & operator= (const CommandBuffer & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 */
			CommandBuffer & operator= (CommandBuffer && copy) noexcept = delete;

			/**
			 * @brief Destructs the command buffer.
			 */
			~CommandBuffer () override
			{
				if ( m_commandPool == nullptr || !m_commandPool->isCreated() )
				{
					Tracer::error(ClassId, "No or uninitialized command pool to destroy this command buffer !");

					return;
				}

				if ( m_handle != VK_NULL_HANDLE )
				{
					m_commandPool->freeCommandBuffer(m_handle);

					m_handle = VK_NULL_HANDLE;
				}

				this->setDestroyed();
			}

			/**
			 * @brief Returns the command buffer vulkan handle.
			 * @return VkCommandBuffer
			 */
			[[nodiscard]]
			VkCommandBuffer
			handle () const noexcept
			{
				return m_handle;
			}

			/**
			 * @brief Returns the responsible command pool smart pointer.
			 * @return std::shared_ptr< CommandPool >
			 */
			[[nodiscard]]
			std::shared_ptr< CommandPool >
			commandPool () const noexcept
			{
				return m_commandPool;
			}

			/**
			 * @brief Records a GPU diagnostic checkpoint (VK_NV_device_diagnostic_checkpoints) into this command buffer
			 * being recorded: a lost device names the last marker reached (Device::dumpDeviceLostDiagnostics()).
			 * @note No-op without the extension (Device::setCheckpoint()). The marker MUST have static storage (a string
			 * literal): the driver keeps the pointer until a device-lost readback.
			 * @param marker A static string naming the GPU work that follows.
			 */
			void setCheckpoint (const char * marker) const noexcept;

			/**
			 * @brief Returns whether the buffer level is primary.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isBufferLevelPrimary () const noexcept
			{
				return m_primaryLevel;
			}

			/**
			 * @brief Begins registering commands.
			 * @param vkFlags A Vulkan flag for the command buffer usage. Default none.
			 *  - VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT: The command buffer will be re-recorded right after executing it once.
			 *  - VK_COMMAND_BUFFER_USAGE_RENDER_PASS_CONTINUE_BIT: This is a secondary command buffer that will be entirely within a single render pass.
			 *  - VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT: The command buffer can be resubmitted while it is also already pending execution.
			 * @return bool
			 */
			[[nodiscard]]
			bool begin (VkCommandBufferUsageFlagBits vkFlags = VkCommandBufferUsageFlagBits{}) const noexcept;

			/**
			 * @brief Ends registering commands.
			 * @return bool
			 */
			[[nodiscard]]
			bool end () const noexcept;

			/**
			 * @brief Reset the command buffer.
			 * @param vkFlags The reset flags. Default none.
			 *  - VK_COMMAND_BUFFER_RESET_RELEASE_RESOURCES_BIT: The command buffer will clear the allocated memory.
			 * @return bool
			 */
			[[nodiscard]]
			bool reset (VkCommandBufferResetFlags vkFlags = 0) const noexcept;

			/**
			 * @brief Registers a render pass begin.
			 * @param framebuffer A reference to a framebuffer.
			 * @param renderArea The render area.
			 * @param clearValues The framebuffer clear values.
			 * @param subpassContents How the commands of the first subpass are provided (inline or secondary command buffers).
			 */
			void beginRenderPass (const Framebuffer & framebuffer, const VkRect2D & renderArea, const std::array< VkClearValue, 2 > & clearValues, VkSubpassContents subpassContents) const noexcept;

			/**
			 * @brief Registers a render pass begin with variable clear value count.
			 * @tparam array_size_t The number of clear values (must be > 0 and != 2 to avoid ambiguity).
			 * @param framebuffer A reference to a framebuffer.
			 * @param renderArea The render area.
			 * @param clearValues The framebuffer clear values.
			 * @param subpassContents How the commands of the first subpass are provided (inline or secondary command buffers).
			 */
			template< size_t array_size_t >
			void
			beginRenderPass (const Framebuffer & framebuffer, const VkRect2D & renderArea, const std::array< VkClearValue, array_size_t > & clearValues, VkSubpassContents subpassContents) const noexcept
				/* Zero clear values is legal Vulkan (every attachment loads DONT_CARE —
				 * the shared denoise pass); 2 keeps resolving to the non-template overload. */
				requires (array_size_t != 2)
			{
				VkRenderPassBeginInfo renderPassBeginInfo{};
				renderPassBeginInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
				renderPassBeginInfo.pNext = nullptr;
				renderPassBeginInfo.renderPass = framebuffer.renderPass()->handle();
				renderPassBeginInfo.framebuffer = framebuffer.handle();
				renderPassBeginInfo.renderArea = renderArea;
				renderPassBeginInfo.clearValueCount = static_cast< uint32_t >(array_size_t);
				renderPassBeginInfo.pClearValues = clearValues.data();

				vkCmdBeginRenderPass(m_handle, &renderPassBeginInfo, subpassContents);
			}

			/**
			 * @brief Registers a render pass begin with clear values counted at run time (a target that builds the list
			 * of its own attachments, SceneRenderTarget::clearValues()).
			 * @param framebuffer A reference to a framebuffer.
			 * @param renderArea The render area.
			 * @param clearValues The framebuffer clear values, one per attachment.
			 * @param subpassContents How the commands of the first subpass are provided (inline or secondary command buffers).
			 */
			void
			beginRenderPass (const Framebuffer & framebuffer, const VkRect2D & renderArea, std::span< const VkClearValue > clearValues, VkSubpassContents subpassContents) const noexcept
			{
				VkRenderPassBeginInfo renderPassBeginInfo{};
				renderPassBeginInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
				renderPassBeginInfo.pNext = nullptr;
				renderPassBeginInfo.renderPass = framebuffer.renderPass()->handle();
				renderPassBeginInfo.framebuffer = framebuffer.handle();
				renderPassBeginInfo.renderArea = renderArea;
				renderPassBeginInfo.clearValueCount = static_cast< uint32_t >(clearValues.size());
				renderPassBeginInfo.pClearValues = clearValues.data();

				vkCmdBeginRenderPass(m_handle, &renderPassBeginInfo, subpassContents);
			}

			/**
			 * @brief Registers a render pass end.
			 */
			void endRenderPass () const noexcept;

			/**
			 * @brief Registers an update buffer command.
			 * @param buffer A reference to the buffer.
			 * @param dstOffset The byte offset into the buffer to execute updating, and must be a multiple of 4.
			 * @param dataSize The number of bytes to update, and must be a multiple of 4.
			 * @param pData A pointer to the source data for the buffer processLogics, and must be at least dataSize bytes in size.
			 */
			void update (const Buffer & buffer, VkDeviceSize dstOffset, VkDeviceSize dataSize, const void * pData) const noexcept;

			/**
			 * @brief Registers a fill buffer command.
			 * @param buffer A reference to the buffer.
			 * @param dstOffset The byte offset into the buffer at which to execute filling, and must be a multiple of 4.
			 * @param size The number of bytes to fill, and must be either a multiple of 4 or VK_WHOLE_SIZE to fill the range from offset to the end of the buffer. If VK_WHOLE_SIZE is used and the remaining size of the buffer is not a multiple of 4, then the nearest smaller multiple is used.
			 * @param data The 4-byte word written repeatedly to the buffer to fill size bytes of data. The data word is written to memory according to the host endianness.
			 */
			void fill (const Buffer & buffer, VkDeviceSize dstOffset, VkDeviceSize size, uint32_t data) const noexcept;

			/**
			 * @brief Registers a buffer to buffer copy command.
			 * @note A recording primitive: resource uploads go through Vulkan::TransferManager, which records with it.
			 * @param src A reference to the buffer.
			 * @param dst A reference to the buffer.
			 * @param srcOffset The source buffer start for reading. Default 0.
			 * @param dstOffset The destination buffer start for writing. Default 0.
			 * @param size The size of a copy. Default the whole source buffer.
			 */
			void copy (const Buffer & src, const Buffer & dst, VkDeviceSize srcOffset = 0, VkDeviceSize dstOffset = 0, VkDeviceSize size = VK_WHOLE_SIZE) const noexcept;

			/**
			 * @brief Registers an image to image copy command.
			 * @note A recording primitive: resource uploads go through Vulkan::TransferManager, which records with it.
			 * @param src A reference to the image.
			 * @param dst A reference to the image.
			 */
			void copy (const Image & src, const Image & dst) const noexcept;

			/**
			 * @brief Registers a buffer to image copy command.
			 * @note A recording primitive: resource uploads go through Vulkan::TransferManager, which records with it.
			 * @param src A reference to the buffer.
			 * @param dst A reference to the image.
			 * @param srcOffset The source buffer start for reading. Default 0.
			 */
			void copy (const Buffer & src, const Image & dst, VkDeviceSize srcOffset = 0) const noexcept;

			/**
			 * @brief Registers an image to a buffer copy command.
			 * @note A recording primitive: resource uploads go through Vulkan::TransferManager, which records with it.
			 * @param src A reference to the image.
			 * @param dst A reference to the buffer.
			 */
			void copy (const Image & src, const Buffer & dst) const noexcept;

			/**
			 * @brief Registers the copy of an image's first layer and mip, whole extent, into a buffer, tightly packed.
			 * @param src A reference to the image.
			 * @param srcLayout The layout the image is in when the copy executes (TRANSFER_SRC_OPTIMAL or GENERAL).
			 * @param dst A reference to the buffer, at least width × height × texel size bytes.
			 * @param aspectMask The image aspect to copy. Default color.
			 */
			void copyImageToBuffer (const Image & src, VkImageLayout srcLayout, const Buffer & dst, VkImageAspectFlags aspectMask = VK_IMAGE_ASPECT_COLOR_BIT) const noexcept;

			/**
			 * @brief Registers the copy of an explicit region of an image into a buffer.
			 * @note Same contract as the whole-extent overload, but the caller controls the subresource, the offsets
			 * and the extent (e.g. an even-sized crop of an odd-sized swap-chain image). No clamping is performed.
			 * @param src A reference to the image.
			 * @param srcLayout The layout the image is in when the copy executes (TRANSFER_SRC_OPTIMAL or GENERAL).
			 * @param dst A reference to the buffer, large enough for the region.
			 * @param region A reference to the copy region.
			 */
			void copyImageToBuffer (const Image & src, VkImageLayout srcLayout, const Buffer & dst, const VkBufferImageCopy & region) const noexcept;

			/**
			 * @brief Registers an image to image blit command.
			 * @note A recording primitive: resource uploads go through Vulkan::TransferManager, which records with it.
			 * @param src A reference to the image.
			 * @param dst A reference to the buffer.
			 */
			void blit (const Image & src, const Image & dst) const noexcept;

			/**
			 * @brief Registers an image to image blit command with explicit layouts.
			 * @param src A reference to the source image.
			 * @param srcLayout The current layout of the source image.
			 * @param dst A reference to the destination image.
			 * @param dstLayout The current layout of the destination image.
			 * @param filter The filter to apply during the blit. Default linear.
			 */
			void blitImage (const Image & src, VkImageLayout srcLayout, const Image & dst, VkImageLayout dstLayout, VkFilter filter = VK_FILTER_LINEAR) const noexcept;

			/**
			 * @brief Blits an explicit region from a source image to a destination image.
			 * @note Same contract as the whole-image overload, but the caller fully controls the
			 * subresources and offsets — mip-chain generation blits an image onto itself, level
			 * N-1 to level N, which the whole-image overload cannot express.
			 * @param src A reference to the source image.
			 * @param srcLayout The current layout of the source image subresource.
			 * @param dst A reference to the destination image.
			 * @param dstLayout The current layout of the destination image subresource.
			 * @param region A reference to the blit region.
			 * @param filter The filter to apply during the blit. Default linear.
			 */
			void blitImage (const Image & src, VkImageLayout srcLayout, const Image & dst, VkImageLayout dstLayout, const VkImageBlit & region, VkFilter filter = VK_FILTER_LINEAR) const noexcept;

			/**
			 * @brief Copies a region from a source image to a destination image.
			 * @note Unlike blitImage, this performs an exact pixel copy (no filtering/scaling).
			 * Supports depth formats that may not have blit support.
			 * Source and destination must have the same format and compatible dimensions.
			 * @param src A reference to the source image.
			 * @param srcLayout The current layout of the source image.
			 * @param dst A reference to the destination image.
			 * @param dstLayout The current layout of the destination image.
			 * @param aspectMask The image aspect to copy (e.g. VK_IMAGE_ASPECT_DEPTH_BIT).
			 */
			void copyImage (const Image & src, VkImageLayout srcLayout, const Image & dst, VkImageLayout dstLayout, VkImageAspectFlags aspectMask = VK_IMAGE_ASPECT_COLOR_BIT) const noexcept;

			/**
			 * @brief Copies an explicit region from a source image to a destination image.
			 * @note Same contract as the extent-clamped overload, but the caller fully controls
			 * offsets and extent (e.g. compositing a small image at an offset in a bigger one).
			 * The region must be valid for both images — no clamping is performed here.
			 * @param src A reference to the source image.
			 * @param srcLayout The current layout of the source image.
			 * @param dst A reference to the destination image.
			 * @param dstLayout The current layout of the destination image.
			 * @param region A reference to the copy region.
			 */
			void copyImage (const Image & src, VkImageLayout srcLayout, const Image & dst, VkImageLayout dstLayout, const VkImageCopy & region) const noexcept;

			/**
			 * @brief Clears the color part of the image.
			 * @param image A reference to a command buffer.
			 * @param imageLayout Specifies the current layout of the image subresource ranges to be cleared, and must be VK_IMAGE_LAYOUT_SHARED_PRESENT_KHR, VK_IMAGE_LAYOUT_GENERAL or VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL.
			 * @param color A reference to a color. Default black.
			 */
			void clearColor (const Image & image, VkImageLayout imageLayout, const Base::PixelFactory::Color< float > & color = {}) const noexcept;

			/**
			 * @brief Clears the depth/stencil part of the image.
			 * @param image A reference to a command buffer.
			 * @param imageLayout Specifies the current layout of the image subresource ranges to be cleared, and must be VK_IMAGE_LAYOUT_SHARED_PRESENT_KHR, VK_IMAGE_LAYOUT_GENERAL or VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL.
			 */
			void clearDepthStencil (const Image & image, VkImageLayout imageLayout) const noexcept;

			/**
			 * @brief Set a pipeline barrier. Full version.
			 * @param memoryBarriers A span of memory barriers.
			 * @param bufferMemoryBarriers A span of buffer memory barriers.
			 * @param imageMemoryBarriers A span of image memory barriers.
			 * @param srcStageMask A bitmask of VkPipelineStageFlagBits specifying the source stages.
			 * @param dstStageMask A bitmask of VkPipelineStageFlagBits specifying the destination stages.
			 * @param dependencyFlags The dependency flags. Default none.
			 */
			void pipelineBarrier (std::span< const VkMemoryBarrier > memoryBarriers, std::span< const VkBufferMemoryBarrier > bufferMemoryBarriers, std::span< const VkImageMemoryBarrier > imageMemoryBarriers, VkPipelineStageFlags srcStageMask, VkPipelineStageFlags dstStageMask, VkDependencyFlags dependencyFlags = 0) const noexcept;

			/**
			 * @brief Set a pipeline memory barrier.
			 * @param memoryBarriers A span of memory barriers.
			 * @param srcStageMask A bitmask of VkPipelineStageFlagBits specifying the source stages.
			 * @param dstStageMask A bitmask of VkPipelineStageFlagBits specifying the destination stages.
			 * @param dependencyFlags The dependency flags. Default none.
			 */
			void pipelineBarrier (std::span< const VkMemoryBarrier > memoryBarriers, VkPipelineStageFlags srcStageMask, VkPipelineStageFlags dstStageMask, VkDependencyFlags dependencyFlags = 0) const noexcept;

			/**
			 * @brief Set a pipeline buffer memory barrier.
			 * @param bufferMemoryBarriers A span of buffer memory barriers.
			 * @param srcStageMask A bitmask of VkPipelineStageFlagBits specifying the source stages.
			 * @param dstStageMask A bitmask of VkPipelineStageFlagBits specifying the destination stages.
			 * @param dependencyFlags The dependency flags. Default none.
			 */
			void pipelineBarrier (std::span< const VkBufferMemoryBarrier > bufferMemoryBarriers, VkPipelineStageFlags srcStageMask, VkPipelineStageFlags dstStageMask, VkDependencyFlags dependencyFlags = 0) const noexcept;

			/**
			 * @brief Set a pipeline image memory barrier.
			 * @param imageMemoryBarriers A span of image memory barriers.
			 * @param srcStageMask A bitmask of VkPipelineStageFlagBits specifying the source stages.
			 * @param dstStageMask A bitmask of VkPipelineStageFlagBits specifying the destination stages.
			 * @param dependencyFlags The dependency flags. Default none.
			 */
			void pipelineBarrier (std::span< const VkImageMemoryBarrier > imageMemoryBarriers, VkPipelineStageFlags srcStageMask, VkPipelineStageFlags dstStageMask, VkDependencyFlags dependencyFlags = 0) const noexcept;

			/**
			 * @brief Set a pipeline memory barrier.
			 * @param memoryBarrier A reference to the memory barrier.
			 * @param srcStageMask A bitmask of VkPipelineStageFlagBits specifying the source stages.
			 * @param dstStageMask A bitmask of VkPipelineStageFlagBits specifying the destination stages.
			 * @param dependencyFlags The dependency flags. Default none.
			 */
			void pipelineBarrier (const Sync::GlobalMemoryBarrier & memoryBarrier, VkPipelineStageFlags srcStageMask, VkPipelineStageFlags dstStageMask, VkDependencyFlags dependencyFlags = 0) const noexcept;

			/**
			 * @brief Set a pipeline buffer memory barrier.
			 * @param bufferMemoryBarrier A reference to a buffer memory barrier.
			 * @param srcStageMask A bitmask of VkPipelineStageFlagBits specifying the source stages.
			 * @param dstStageMask A bitmask of VkPipelineStageFlagBits specifying the destination stages.
			 * @param dependencyFlags The dependency flags. Default none.
			 */
			void pipelineBarrier (const Sync::BufferMemoryBarrier & bufferMemoryBarrier, VkPipelineStageFlags srcStageMask, VkPipelineStageFlags dstStageMask, VkDependencyFlags dependencyFlags = 0) const noexcept;

			/**
			 * @brief Set a pipeline image memory barrier.
			 * @param imageMemoryBarrier A reference to an image memory barrier.
			 * @param srcStageMask A bitmask of VkPipelineStageFlagBits specifying the source stages.
			 * @param dstStageMask A bitmask of VkPipelineStageFlagBits specifying the destination stages.
			 * @param dependencyFlags The dependency flags. Default none.
			 */
			void pipelineBarrier (const Sync::ImageMemoryBarrier & imageMemoryBarrier, VkPipelineStageFlags srcStageMask, VkPipelineStageFlags dstStageMask, VkDependencyFlags dependencyFlags = 0) const noexcept;

			/**
			 * @brief Sets the event status in a command buffer.
			 * @param event A reference to a command buffer smart pointer.
			 * @param flags A pipeline stage flags.
			 */
			void setEvent (const Sync::Event & event, VkPipelineStageFlags flags) const noexcept;

			/**
			 * @brief Resets the event status in a command buffer.
			 * @param event A reference to a command buffer smart pointer.
			 * @param flags A pipeline stage flags.
			 */
			void resetEvent (const Sync::Event & event, VkPipelineStageFlags flags) const noexcept;

			/**
			 * @brief Waits for events in command.
			 * @param events A span of events.
			 * @param srcFlags A pipeline source stage flags.
			 * @param dstFlags A pipeline destination stage flags.
			 * @param memoryBarriers A span of memory barriers. Default empty.
			 * @param bufferMemoryBarriers A span of buffer memory barriers. Default empty.
			 * @param imageMemoryBarriers A span of image memory barriers. Default empty.
			 */
			void waitEvents (std::span< const VkEvent > events, VkPipelineStageFlags srcFlags, VkPipelineStageFlags dstFlags, std::span< const VkMemoryBarrier > memoryBarriers = {}, std::span< const VkBufferMemoryBarrier > bufferMemoryBarriers = {}, std::span< const VkImageMemoryBarrier > imageMemoryBarriers = {}) const noexcept;

			/**
			 * @brief Binds a graphics pipeline.
			 * @param graphicsPipeline A reference to a graphics pipeline.
			 */
			void bind (const GraphicsPipeline & graphicsPipeline) const noexcept;

			/**
			 * @brief Binds a compute pipeline.
			 * @param computePipeline A reference to a compute pipeline.
			 */
			void bind (const ComputePipeline & computePipeline) const noexcept;

			/**
			 * @brief Dispatches a compute shader.
			 * @param groupCountX Number of workgroups in X.
			 * @param groupCountY Number of workgroups in Y.
			 * @param groupCountZ Number of workgroups in Z.
			 */
			void dispatch (uint32_t groupCountX, uint32_t groupCountY, uint32_t groupCountZ) const noexcept;

			/**
			 * @brief Updates a range of the push constants of a pipeline layout.
			 * @note For an application recording its own passes with the wrappers: the Vulkan entry points themselves
			 * are not exported by the engine library.
			 * @param pipelineLayout A reference to the pipeline layout declaring the range.
			 * @param stageFlags The shader stages the range was declared for.
			 * @param offset The first byte updated.
			 * @param size The number of bytes updated.
			 * @param values A pointer to the new values.
			 */
			void pushConstants (const PipelineLayout & pipelineLayout, VkShaderStageFlags stageFlags, uint32_t offset, uint32_t size, const void * values) const noexcept;

			/**
			 * @brief Binds a single vertex buffer objects.
			 * @param vertexBufferObject A reference to a VBO.
			 * @param offset The starting point to read the VBO. Default 0.
			 */
			void bind (const VertexBufferObject & vertexBufferObject, VkDeviceSize offset = 0) const noexcept;

			/**
			 * @brief Binds an index buffer object.
			 * @param indexBufferObject A reference to an IBO.
			 * @param offset The starting point to read the IBO. Default 0.
			 * @param indexType The data type of index. Default unsigned int.
			 */
			void bind (const IndexBufferObject & indexBufferObject, VkDeviceSize offset = 0, VkIndexType indexType = VK_INDEX_TYPE_UINT32) const noexcept;

			/**
			 * @brief Binds a single descriptor set.
			 * @param descriptorSet A reference to a descriptor set.
			 * @param pipelineLayout A reference to a pipeline layout.
			 * @param bindPoint The target binding point in the pipeline.
			 * @param firstSet The first set.
			 */
			void bind (const DescriptorSet & descriptorSet, const PipelineLayout & pipelineLayout, VkPipelineBindPoint bindPoint, uint32_t firstSet) const noexcept;

			/**
			 * @brief Binds a single descriptor set.
			 * @param descriptorSet A reference to a descriptor set.
			 * @param pipelineLayout A reference to a pipeline layout.
			 * @param bindPoint The target binding point in the pipeline.
			 * @param firstSet The first set.
			 * @param dynamicOffset ??? TODO: Define it
			 */
			void bind (const DescriptorSet & descriptorSet, const PipelineLayout & pipelineLayout, VkPipelineBindPoint bindPoint, uint32_t firstSet, uint32_t dynamicOffset) const noexcept;

			/**
			 * @brief Binds a single geometry.
			 * @param geometry A reference to the geometry.
			 * @param subGeometryIndex A sub geometry layer index being drawn.
			 */
			void bind (const Graphics::Geometry::Interface & geometry, uint32_t subGeometryIndex) const noexcept;

			/**
			 * @brief Binds a single geometry using a model vertex buffer object for location.
			 * @param geometry A reference to the geometry.
			 * @param modelVBO A reference to a vertex buffer object.
			 * @param subGeometryIndex A sub geometry layer index being drawn.
			 * @param modelVBOOffset The offset in the model vertex buffer object.
			 */
			void bind (const Graphics::Geometry::Interface & geometry, const VertexBufferObject & modelVBO, uint32_t subGeometryIndex, VkDeviceSize modelVBOOffset) const noexcept;

			/**
			 * @brief Registers a draw command.
			 * @param geometry A reference to the geometry.
			 */
			void draw (const Graphics::Geometry::Interface & geometry) const noexcept;

			/**
			 * @brief Registers a draw command.
			 * @param geometry A reference to the geometry.
			 * @param instanceCount The number of instances.
			 */
			void draw (const Graphics::Geometry::Interface & geometry, uint32_t instanceCount) const noexcept;

			/**
			 * @brief Registers a draw command.
			 * @param geometry A reference to the geometry.
			 * @param subGeometryIndex A sub geometry layer index being drawn.
			 * @param instanceCount The number of instances.
			 */
			void draw (const Graphics::Geometry::Interface & geometry, uint32_t subGeometryIndex, uint32_t instanceCount) const noexcept;

			/**
			 * @brief Draws a geometry with an explicit firstInstance value.
			 * @note Used by the non-instanced InstanceTransforms path: the SSBO slot is
			 * encoded in firstInstance and read back as gl_InstanceIndex (instanceCount == 1).
			 * A distinct method name — an overload of draw() with a trailing firstInstance
			 * would be ambiguous against the subGeometryIndex form (identical uint32_t tails).
			 * @param geometry A reference to the geometry.
			 * @param firstInstance The firstInstance draw parameter (InstanceTransforms slot).
			 * @param instanceCount The number of instances.
			 */
			void drawWithFirstInstance (const Graphics::Geometry::Interface & geometry, uint32_t firstInstance, uint32_t instanceCount) const noexcept;

			/**
			 * @brief Draws a sub-geometry with an explicit firstInstance value.
			 * @param geometry A reference to the geometry.
			 * @param firstInstance The firstInstance draw parameter (InstanceTransforms slot).
			 * @param subGeometryIndex The sub-geometry index (the material layer; never an animation frame).
			 * @param instanceCount The number of instances.
			 */
			void drawWithFirstInstance (const Graphics::Geometry::Interface & geometry, uint32_t firstInstance, uint32_t subGeometryIndex, uint32_t instanceCount) const noexcept;

			/**
			 * @brief Registers an indexed draw command with explicit range.
			 * @param indexOffset The starting index in the index buffer.
			 * @param indexCount The number of indices to draw.
			 * @param instanceCount The number of instances.
			 */
			void drawIndexed (uint32_t indexOffset, uint32_t indexCount, uint32_t instanceCount, uint32_t firstInstance = 0) const noexcept;

			/**
			 * @brief Registers a non-indexed draw command without geometry binding.
			 * @note Useful for fullscreen triangle passes where vertices are generated in the vertex shader.
			 * @param vertexCount The number of vertices to draw.
			 * @param instanceCount The number of instances.
			 * @param firstVertex The index of the first vertex. Default 0.
			 * @param firstInstance The index of the first instance. Default 0.
			 */
			void draw (uint32_t vertexCount, uint32_t instanceCount, uint32_t firstVertex = 0, uint32_t firstInstance = 0) const noexcept;

			/**
			 * @brief Registers a multi-draw indexed indirect command.
			 *
			 * Issues drawCount indexed draw commands from an indirect buffer.
			 * Each draw reads a VkDrawIndexedIndirectCommand struct at the given stride.
			 * Used for Multi-Draw Indirect (MDI) rendering where draw parameters are
			 * sourced from a GPU buffer.
			 *
			 * @param buffer The indirect command buffer handle.
			 * @param offset Byte offset into the buffer for the first command.
			 * @param drawCount Number of draws to issue.
			 * @param stride Byte stride between consecutive commands.
			 */
			void drawIndexedIndirect (VkBuffer buffer, VkDeviceSize offset, uint32_t drawCount, uint32_t stride) const noexcept;

			/**
			 * @brief Registers a mesh-shading draw: groupCountX × Y × Z workgroups of the first stage of the
			 * bound pipeline (the task stage, or the mesh stage when there is none).
			 * @note OPTIONAL stages: only valid when Device::meshShadersEnabled(). Called otherwise, it is
			 * refused with an error instead of crashing on a null entry point.
			 * @param groupCountX Workgroups on X.
			 * @param groupCountY Workgroups on Y. Default 1.
			 * @param groupCountZ Workgroups on Z. Default 1.
			 */
			void drawMeshTasks (uint32_t groupCountX, uint32_t groupCountY = 1, uint32_t groupCountZ = 1) const noexcept;

			/**
			 * @brief Registers drawCount mesh-shading draws read from a buffer of VkDrawMeshTasksIndirectCommandEXT.
			 * @note Only valid when Device::meshShadersEnabled().
			 * @param buffer The indirect buffer handle.
			 * @param offset Byte offset of the first command.
			 * @param drawCount Number of draws.
			 * @param stride Byte stride between commands.
			 */
			void drawMeshTasksIndirect (VkBuffer buffer, VkDeviceSize offset, uint32_t drawCount, uint32_t stride) const noexcept;

			/**
			 * @brief Registers mesh-shading draws whose COUNT is read from a GPU buffer (GPU-driven culling).
			 * @note Only valid when Device::meshShadersEnabled() (the entry point is part of VK_EXT_mesh_shader
			 * and needs drawIndirectCount, core in Vulkan 1.2).
			 * @param buffer The indirect buffer handle.
			 * @param offset Byte offset of the first command.
			 * @param countBuffer The buffer holding the draw count.
			 * @param countBufferOffset Byte offset of the count.
			 * @param maxDrawCount The ceiling on the count.
			 * @param stride Byte stride between commands.
			 */
			void drawMeshTasksIndirectCount (VkBuffer buffer, VkDeviceSize offset, VkBuffer countBuffer, VkDeviceSize countBufferOffset, uint32_t maxDrawCount, uint32_t stride) const noexcept;

		private:

			VkCommandBuffer m_handle{VK_NULL_HANDLE};
			std::shared_ptr< CommandPool > m_commandPool;
			bool m_primaryLevel;
	};
}
