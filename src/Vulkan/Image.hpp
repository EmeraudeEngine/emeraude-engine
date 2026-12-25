/*
 * src/Vulkan/Image.hpp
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
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <cstddef> // IWYU pragma: keep (std::size_t: <cstdint> provides it with libstdc++ only)
#include <cstdint>
#include <memory>
#include <span>
#include <type_traits>

/* Third-party forward declarations (see Device.hpp note). */
using VmaAllocation = struct VmaAllocation_T *;
/* NOTE: Buffer.hpp repeats the same forward typedef; IWYU 0.23 credits it to that header. */
// IWYU pragma: no_include "Vulkan/Buffer.hpp"

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "AbstractDeviceDependentObject.hpp"

/* Local inclusions for usages. */
#include "DeviceMemory.hpp"
#include "ExternalImageDescriptor.hpp" // IWYU pragma: keep (the IS_WINDOWS / IS_MACOS import factories)
#include "MemoryFamily.hpp"
#include "PendingSubmissions.hpp"
#include "PixelFactory/Pixmap.hpp"

#if IS_WINDOWS
#undef min
#undef max
#endif

namespace EmEn
{
	namespace Base::PixelFactory
	{
		struct VolumeView;
	}

	namespace Graphics
	{
		class ImageResource;
		class CubemapResource;
		class MovieResource;
		class CubemapMovieResource;
	}

	namespace Vulkan
	{
		class Device;
		class MemoryRegion;
		class Queue;
		class TransferManager;
	}
}

namespace EmEn::Vulkan
{
	/**
	 * @brief The vulkan image-specific buffer class.
	 * @extends std::enable_shared_from_this Adds the ability to self-replicate the smart pointer.
	 * @extends EmEn::Vulkan::AbstractDeviceDependentObject This object needs a device.
	 */
	class EMEN_LEAN_API Image final : public AbstractDeviceDependentObject
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"VulkanImage"};

			/**
			 * @brief Constructs an image.
			 * @param device A reference to a device smart pointer.
			 * @param imageType The type of image.
			 * @param format The format of the image.
			 * @param extent A reference to an VkExtent3D for the image dimensions.
			 * @param usageFlags The usage purpose of the image.
			 * @param createFlags The creation info flags. Default none.
			 * @param mipLevels The number of mip-levels. Default 1.
			 * @param arrayLayers The number of array levels. Default 1.
			 * @param samples The number of samples (multisampling). Default VK_SAMPLE_COUNT_1_BIT.
			 * @param imageTiling The image tiling (memory layout). Default VK_IMAGE_TILING_OPTIMAL.
			 * @param hostVisible Whether the image memory should be host visible for direct CPU access. Default false.
			 */
			Image (const std::shared_ptr< Device > & device, VkImageType imageType, VkFormat format, const VkExtent3D & extent, VkImageUsageFlags usageFlags, VkImageCreateFlags createFlags = 0, uint32_t mipLevels = 1, uint32_t arrayLayers = 1, VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT, VkImageTiling imageTiling = VK_IMAGE_TILING_OPTIMAL, bool hostVisible = false) noexcept
				: AbstractDeviceDependentObject{device},
				m_hostVisible{hostVisible}
			{
				m_createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
				m_createInfo.pNext = nullptr;
				m_createInfo.flags = createFlags;
				m_createInfo.imageType = imageType;
				m_createInfo.format = format;
				m_createInfo.extent = extent;
				m_createInfo.mipLevels = mipLevels;
				m_createInfo.arrayLayers = arrayLayers;
				m_createInfo.samples = samples;
				m_createInfo.tiling = imageTiling;
				m_createInfo.usage = usageFlags;
				/* TODO: If one day we had to share an image between a dedicated compute and graphics family, we need to describe it here. */
				{
					m_createInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
					m_createInfo.queueFamilyIndexCount = 0;
					m_createInfo.pQueueFamilyIndices = nullptr;
				}
				m_createInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; /* NOTE: The initial layout is undefined by design but can be VK_IMAGE_LAYOUT_PREINITIALIZED. */
			}

			/**
			 * @brief Constructs an image with a createInfo.
			 * @param device A reference to a smart pointer of the device.
			 * @param createInfo A reference to the createInfo.
			 */
			Image (const std::shared_ptr< Device > & device, const VkImageCreateInfo & createInfo) noexcept
				: AbstractDeviceDependentObject{device},
				m_createInfo{createInfo}
			{

			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			Image (const Image & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			Image (Image && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return Image &
			 */
			Image & operator= (const Image & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return Image &
			 */
			Image & operator= (Image && copy) noexcept = delete;

			/**
			 * @brief Destructs the image.
			 */
			~Image () override
			{
				this->destroyFromHardware();
			}

			/** @copydoc EmEn::Vulkan::AbstractDeviceDependentObject::createOnHardware() */
			bool createOnHardware () noexcept override;

			/** @copydoc EmEn::Vulkan::AbstractDeviceDependentObject::destroyFromHardware() */
			bool destroyFromHardware () noexcept override;

			/**
			 * @brief Records a submission that writes this image (an upload), so its destruction outlives it.
			 * @param queue A reference to the queue of the submission.
			 * @param value The timeline value received from SynchInfo::tracksCompletion().
			 */
			void
			recordPendingSubmission (const Queue & queue, uint64_t value) noexcept
			{
				m_pendingSubmissions.record(queue, value);
			}

			/**
			 * @brief Returns the completion points of the submissions still writing this image, for a new write to wait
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
			 * @brief Returns the image vulkan handle.
			 * @return VkImage
			 */
			[[nodiscard]]
			VkImage
			handle () const noexcept
			{
				return m_handle;
			}

			/**
			 * @brief Returns the image createInfo.
			 * @return const VkImageCreateInfo &
			 */
			[[nodiscard]]
			const VkImageCreateInfo &
			createInfo () const noexcept
			{
				return m_createInfo;
			}

			/**
			 * @brief Sets the current image layout.
			 * @warning This should be called after image manipulation on GPU.
			 * @param imageLayout The Vulkan image layout.
			 */
			void
			setCurrentImageLayout (VkImageLayout imageLayout) noexcept
			{
				m_currentImageLayout = imageLayout;
			}

			/**
			 * @brief Returns the current image layout.
			 * @return VkImageLayout
			 */
			[[nodiscard]]
			VkImageLayout
			currentImageLayout () const noexcept
			{
				return m_currentImageLayout;
			}

			/**
			 * @brief Returns the image width.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			width () const noexcept
			{
				return m_createInfo.extent.width;
			}

			/**
			 * @brief Returns the image height.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			height () const noexcept
			{
				return m_createInfo.extent.height;
			}

			/**
			 * @brief Returns the image depth.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			depth () const noexcept
			{
				return m_createInfo.extent.depth;
			}

			/**
			 * @brief Declares what the image's memory is for, and which class owns it.
			 * @note Must be called before createOnHardware(). The allocator names the allocation
			 * "<Family>/<owner>" (in Release too, where the debug identifier is empty) and the device's memory ledger
			 * counts its creation, destruction and uploads under the family. A swap-chain image is not counted (the
			 * presentation engine owns its memory).
			 * @param family The memory family.
			 * @param ownerClassId A STATIC string, the owning class's ClassId: only the pointer is kept. Nullptr keeps
			 * the image's own ClassId.
			 */
			void
			setMemoryFamily (MemoryFamily family, const char * ownerClassId) noexcept
			{
				m_memoryFamily = family;
				m_memoryOwner = ownerClassId != nullptr ? ownerClassId : ClassId;
			}

			/**
			 * @brief Counts a direct CPU write into this image's mapped memory in the device's memory ledger.
			 * @note A caller that writes through mapMemory() reports the bytes it REALLY wrote, once per write.
			 * @param bytes The bytes written.
			 */
			void noteHostWritten (VkDeviceSize bytes) const noexcept;

			/**
			 * @brief Returns the family the image's memory is counted under.
			 * @return MemoryFamily
			 */
			[[nodiscard]]
			MemoryFamily
			memoryFamily () const noexcept
			{
				return m_memoryFamily;
			}

			/**
			 * @brief Returns the size of the device memory this image holds, as the allocator gave it (alignment and
			 * mip chain included).
			 * @note 0 before the creation, after the destruction, and for a swap-chain or imported image (the memory
			 * is not ours). Written by createOnHardware() on the creating thread: read it from another thread only
			 * after a happens-before edge (e.g. the owning resource's loaded status).
			 * @return VkDeviceSize
			 */
			[[nodiscard]]
			VkDeviceSize
			deviceMemoryBytes () const noexcept
			{
				return m_deviceMemoryBytes;
			}

			/**
			 * @brief Returns the color count.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			colorCount () const noexcept
			{
				switch ( m_createInfo.format )
				{
					/* NOTE: RGBA */
					case VK_FORMAT_R8G8B8A8_UNORM :
					case VK_FORMAT_R8G8B8A8_SRGB :
					case VK_FORMAT_R8G8B8A8_SNORM :
					case VK_FORMAT_R64G64B64A64_SFLOAT :
					case VK_FORMAT_R32G32B32A32_SFLOAT :
						return 4;

					/* NOTE: RGB */
					case VK_FORMAT_R8G8B8_UNORM :
					case VK_FORMAT_R8G8B8_SRGB :
					case VK_FORMAT_R8G8B8_SNORM :
					case VK_FORMAT_R64G64B64_SFLOAT :
					case VK_FORMAT_R32G32B32_SFLOAT :
						return 3;

					/* NOTE: GRAY+ALPHA */
					case VK_FORMAT_R8G8_UNORM :
					case VK_FORMAT_R8G8_SRGB :
					case VK_FORMAT_R8G8_SNORM :
					case VK_FORMAT_R64G64_SFLOAT :
					case VK_FORMAT_R32G32_SFLOAT :
						return 2;

					/* NOTE: GRAY */
					case VK_FORMAT_R8_UNORM :
					case VK_FORMAT_R8_SRGB :
					case VK_FORMAT_R8_SNORM :
					case VK_FORMAT_R64_SFLOAT :
					case VK_FORMAT_R32_SFLOAT :
						return 1;

					/* NOTE: Unhandled */
					case VK_FORMAT_UNDEFINED :
					default :
						return 0;
				}
			}

			/**
			 * @brief Returns the pixel bytes.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			pixelBytes () const noexcept
			{
				switch ( m_createInfo.format )
				{
					/* NOTE: RGBA */
					case VK_FORMAT_R8G8B8A8_UNORM :
					case VK_FORMAT_R8G8B8A8_SRGB :
						return 4 * sizeof(uint8_t);
					case VK_FORMAT_R8G8B8A8_SNORM :
						return 4 * sizeof(int8_t);
					case VK_FORMAT_R64G64B64A64_SFLOAT :
						return 4 * sizeof(double);
					case VK_FORMAT_R32G32B32A32_SFLOAT :
						return 4 * sizeof(float);
					case VK_FORMAT_R16G16B16A16_SFLOAT :
					case VK_FORMAT_R16G16B16A16_UNORM :
						return 4 * sizeof(uint16_t);

					/* NOTE: RGB */
					case VK_FORMAT_R8G8B8_UNORM :
					case VK_FORMAT_R8G8B8_SRGB :
						return 3 * sizeof(uint8_t);
					case VK_FORMAT_R8G8B8_SNORM :
						return 3 * sizeof(int8_t);
					case VK_FORMAT_R64G64B64_SFLOAT :
						return 3 * sizeof(double);
					case VK_FORMAT_R32G32B32_SFLOAT :
						return 3 * sizeof(float);
					case VK_FORMAT_R16G16B16_SFLOAT :
					case VK_FORMAT_R16G16B16_UNORM :
						return 3 * sizeof(uint16_t);

					/* NOTE: GRAY+ALPHA */
					case VK_FORMAT_R8G8_UNORM :
					case VK_FORMAT_R8G8_SRGB :
						return 2 * sizeof(uint8_t);
					case VK_FORMAT_R8G8_SNORM :
						return 2 * sizeof(int8_t);
					case VK_FORMAT_R64G64_SFLOAT :
						return 2 * sizeof(double);
					case VK_FORMAT_R32G32_SFLOAT :
						return 2 * sizeof(float);
					case VK_FORMAT_R16G16_SFLOAT :
					case VK_FORMAT_R16G16_UNORM :
						return 2 * sizeof(uint16_t);

					/* NOTE: GRAY */
					case VK_FORMAT_R8_UNORM :
					case VK_FORMAT_R8_SRGB :
						return sizeof(uint8_t);
					case VK_FORMAT_R8_SNORM :
						return sizeof(int8_t);
					case VK_FORMAT_R64_SFLOAT :
						return sizeof(double);
					case VK_FORMAT_R32_SFLOAT :
						return sizeof(float);
					case VK_FORMAT_R16_SFLOAT :
					case VK_FORMAT_R16_UNORM :
						return sizeof(uint16_t);

					/* NOTE: Unhandled */
					case VK_FORMAT_UNDEFINED :
					default :
						return 0;
				}
			}

			/**
			 * @brief Returns the image size in bytes.
			 * @warning This information comes from the creation info with no mipmap, not the device memory.
			 * @return VkDeviceSize
			 */
			[[nodiscard]]
			VkDeviceSize
			bytes () const noexcept
			{
				return
					static_cast< VkDeviceSize >(this->width()) *
					static_cast< VkDeviceSize >(this->height()) *
					static_cast< VkDeviceSize >(this->depth()) *
					static_cast< VkDeviceSize >(this->pixelBytes());
			}

			/**
			 * @brief Creates, allocates and returns a usable image.
			 * @param transferManager A reference to a transfer manager.
			 * @param pixmap A reference to a pixmap.
			 * @return bool
			 */
			[[nodiscard]]
			bool create (TransferManager & transferManager, const Base::PixelFactory::Pixmap< uint8_t > & pixmap) noexcept;

			/**
			 * @brief Creates, allocates and returns a usable image.
			 * @param transferManager A reference to a transfer manager.
			 * @param imageResource A reference to an image resource smart pointer.
			 * @return bool
			 */
			[[nodiscard]]
			bool create (TransferManager & transferManager, const std::shared_ptr< Graphics::ImageResource > & imageResource) noexcept;

			/**
			 * @brief Creates, allocates and returns a usable image.
			 * @param transferManager A reference to a transfer manager.
			 * @param cubemapResource A reference to a cubemap resource smart pointer.
			 * @return bool
			 */
			[[nodiscard]]
			bool create (TransferManager & transferManager, const std::shared_ptr< Graphics::CubemapResource > & cubemapResource) noexcept;

			/**
			 * @brief Creates, allocates and returns a usable image.
			 * @param transferManager A reference to a transfer manager.
			 * @param movieResource A reference to a movie resource smart pointer.
			 * @return bool
			 */
			[[nodiscard]]
			bool create (TransferManager & transferManager, const std::shared_ptr< Graphics::MovieResource > & movieResource) noexcept;

			/**
			 * @brief Creates, allocates and returns a usable image.
			 * @param transferManager A reference to a transfer manager.
			 * @param cubemapMovieResource A reference to a cubemap movie resource smart pointer.
			 * @return bool
			 */
			[[nodiscard]]
			bool create (TransferManager & transferManager, const std::shared_ptr< Graphics::CubemapMovieResource > & cubemapMovieResource) noexcept;

			/**
			 * @brief Describes one level of a pre-built mip chain for upload: block-compressed data, or uncompressed pixels
			 * tightly packed (rows of width × texel bytes).
			 */
			struct MipLevelData
			{
				const uint8_t * data{nullptr};
				uint32_t size{0};
				uint32_t width{0};
				uint32_t height{0};
				/** @brief The slices of the level: 1 but for a 3D image. */
				uint32_t depth{1};
			};

			/**
			 * @brief Creates the image and uploads a pre-built mip chain, for one or several array layers.
			 * @note Every level is copied as given, nothing is blitted: the block-compressed formats (BC7, BC5, BC4 — they
			 * cannot be blitted) and the uncompressed chains the CPU filters (MipChain::build(), graphics § 39 § The mip
			 * filter). The image needs no TRANSFER_SRC usage.
			 * @param transferManager A reference to the transfer manager.
			 * @param mips A span of mip level descriptors, LAYER-major: the mip chain of layer 0 (level 0 first), then
			 * layer 1's, and so on — every layer with the same mip count.
			 * @param layerCount The array layers the span covers. Default 1.
			 * @return bool False on an empty span or one that does not split into `layerCount` equal chains.
			 */
			[[nodiscard]]
			bool createFromMipChain (TransferManager & transferManager, std::span< const MipLevelData > mips, uint32_t layerCount = 1) noexcept;

			/**
			 * @brief Creates a 3D image and uploads a volume with its mip chain, every level computed on the CPU
			 * (PixelFactory::reduceVolume(): the exact box mean of the level before).
			 * @note ⚠️ The ONLY way to fill a 3D image that has several levels: they are never blitted. MoltenVK 1.4.2 divides
			 * the source depth of a scaled 3D blit by the DESTINATION level's: each level held the whole volume in its first
			 * half and the last slice in the other, and the clouds lost their self-shadow on macOS (docs/caution-points.md,
			 * December 2026). The content is the same on every GPU, too.
			 * @param transferManager A reference to the transfer manager.
			 * @param base The level 0: the image's extent, as many channels as a texel of its format has bytes.
			 * @return bool False when the volume is not the image's level 0, or on a failed creation or upload (logged).
			 */
			[[nodiscard]]
			bool createFromVolume (TransferManager & transferManager, const Base::PixelFactory::VolumeView & base) noexcept;

			/**
			 * @brief Writes raw data to this image using a staging buffer.
			 * @note The mip levels, if any, are blitted from it on the GPU. Refused for a 3D image that has some: use
			 * createFromVolume().
			 * @param transferManager A reference to a transfer manager.
			 * @param memoryRegion A reference to a memory region structure.
			 * @return bool
			 */
			bool writeData (TransferManager & transferManager, const MemoryRegion & memoryRegion) noexcept;

			/**
			 * @brief Writes data into a SUB-REGION of the image, preserving the pixels outside it.
			 * @note The memory region describes the source bytes (they are written at offset 0 of the
			 * staging buffer); the copy region says where they land in the image.
			 * @warning Requires a fully uploaded image (VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) -
			 * returns false otherwise so the caller can fall back to a full writeData().
			 * @param transferManager A reference to the transfer manager.
			 * @param readerQueue A reference to the queue whose frames sample the image (the renderer's graphics queue):
			 * the region is written on it, ordered after the frames already submitted there.
			 * @param memoryRegion A reference to the source memory region.
			 * @param region The buffer-to-image copy region to update.
			 * @return bool
			 */
			bool writeDataRegion (TransferManager & transferManager, Queue & readerQueue, const MemoryRegion & memoryRegion, const VkBufferImageCopy & region) noexcept;

			/**
			 * @brief Returns whether the image memory is host visible.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isHostVisible () const noexcept
			{
				return m_hostVisible;
			}

			/**
			 * @brief Maps the image memory to be able to write in it.
			 * @note Only works if the image was created with hostVisible = true.
			 * @return void* Pointer to the mapped memory, or nullptr on failure.
			 */
			[[nodiscard]]
			void * mapMemory () const noexcept;

			/**
			 * @brief Maps the image memory to be able to write in it with a specific type.
			 * @tparam pointer_t The type of the pointer.
			 * @return pointer_t* Pointer to the mapped memory, or nullptr on failure.
			 */
			template< typename pointer_t >
			[[nodiscard]]
			pointer_t *
			mapMemoryAs () const noexcept
			{
				return static_cast< pointer_t * >(this->mapMemory());
			}

			/**
			 * @brief Unmaps the image memory.
			 */
			void unmapMemory () const noexcept;

			/**
			 * @brief Returns the row pitch (stride) of the image in bytes.
			 * @note Only valid for LINEAR tiling images. For OPTIMAL tiling, returns 0.
			 * @return VkDeviceSize The row pitch in bytes, or 0 if not applicable.
			 */
			[[nodiscard]]
			VkDeviceSize rowPitch () const noexcept;

			/**
			 * @brief Creates an image object from a vulkan handle form the swap chain.
			 * @param device A reference to a device smart pointer.
			 * @param handle The handle provided by the swap chain.
			 * @param createInfo A reference to the creation info used to create the swap chain.
			 * @return std::shared_ptr< Image >
			 */
			[[nodiscard]]
			static std::shared_ptr< Image > createFromSwapChain (const std::shared_ptr< Device > & device, VkImage handle, const VkSwapchainCreateInfoKHR & createInfo) noexcept;

#if IS_WINDOWS
			/**
			 * @brief Imports a Direct3D 11 shared texture (DXGI shared HANDLE) as a Vulkan image (zero-copy CEF accelerated paint).
			 * @note The image is created with VK_IMAGE_USAGE_TRANSFER_SRC_BIT: the expected use is a single
			 * GPU→GPU copy toward an engine-owned image (Overlay::Surface). Memory is allocated as a dedicated
			 * import (VkMemoryDedicatedAllocateInfo + VkImportMemoryWin32HandleInfoKHR), bypassing VMA — VMA
			 * cannot import external memory.
			 * @warning The HANDLE is only borrowed and is NEVER closed by the engine. For CEF, the handle is
			 * pool-managed and only valid during the OnAcceleratedPaint callback: the returned image (and any
			 * GPU work reading it) must be finished and destroyed before the callback returns.
			 * @param device A reference to a device smart pointer. VK_KHR_external_memory_win32 must be enabled (see Device::externalMemoryWin32Enabled()).
			 * @param descriptor A reference to the external image descriptor (handleType must be Win32D3D11Texture).
			 * @return std::shared_ptr< Image > The imported image, or nullptr on failure.
			 */
			[[nodiscard]]
			static std::shared_ptr< Image > importFromWin32Handle (const std::shared_ptr< Device > & device, const ExternalImageDescriptor & descriptor) noexcept;
#endif

#if IS_MACOS
			/**
			 * @brief Imports an IOSurface as a Vulkan image through VK_EXT_metal_objects (zero-copy CEF accelerated paint).
			 * @note The image is created with VK_IMAGE_USAGE_TRANSFER_SRC_BIT: the expected use is a single
			 * GPU→GPU copy toward an engine-owned image (Overlay::Surface). Unlike the Win32 path this is not
			 * Vulkan external memory: MoltenVK builds the backing MTLTexture directly from the IOSurface at
			 * image creation (VkImportMetalIOSurfaceInfoEXT); the dedicated allocation only satisfies the
			 * binding contract.
			 * @warning The IOSurface is only borrowed and is NEVER released by the engine. For CEF, the surface
			 * is pool-managed and only valid during the OnAcceleratedPaint callback: the returned image (and any
			 * GPU work reading it) must be finished and destroyed before the callback returns.
			 * @param device A reference to a device smart pointer. VK_EXT_metal_objects must be enabled (see Device::metalObjectsEnabled()).
			 * @param descriptor A reference to the external image descriptor (handleType must be IOSurface).
			 * @return std::shared_ptr< Image > The imported image, or nullptr on failure.
			 */
			[[nodiscard]]
			static std::shared_ptr< Image > importFromIOSurface (const std::shared_ptr< Device > & device, const ExternalImageDescriptor & descriptor) noexcept;
#endif

			/**
			 * @brief Returns the vulkan image format suitable for this pixmap.
			 * @warngin This method does not handle a packed pixel format.
			 * @tparam precision_t The pixel data precision.
			 * @param colorCount The color count.
			 * @return VkFormat
			 */
			template< typename precision_t >
			[[nodiscard]]
			static
			VkFormat
			getFormat (size_t colorCount, bool sRGB = false) noexcept requires (std::is_arithmetic_v< precision_t >)
			{
				/* Reminder :
				 * [Numeric format][SPIR-V Sampled Type][Description]
				 * UNORM, OpTypeFloat, The components are unsigned normalized values in the range [0,1]
				 * SNORM, OpTypeFloat, The components are signed normalized values in the range [-1,1]
				 * USCALED, OpTypeFloat, The components are unsigned integer values that get converted to floating-point in the range [0,2n-1]
				 * SSCALED, OpTypeFloat, The components are signed integer values that get converted to floating-point in the range [-2n-1,2n-1-1]
				 * UINT, OpTypeInt, The components are unsigned integer values in the range [0,2n-1]
				 * SINT, OpTypeInt, The components are signed integer values in the range [-2n-1,2n-1-1]
				 * UFLOAT, OpTypeFloat, The components are unsigned floating-point numbers (used by packed, shared exponent, and some compressed formats)
				 * SFLOAT, OpTypeFloat, The components are signed floating-point numbers
				 * SRGB, OpTypeFloat, The R, G, and B components are unsigned normalized values that represent values using sRGB nonlinear encoding, while the A component (if one exists) is a regular unsigned normalized value
				 *	n is the number of bits in the component.
				 */

				/* NOTE: Floating point value. */
				if constexpr ( std::is_floating_point_v< precision_t > )
				{
					/* NOTE: float (4 bytes) */
					if constexpr ( sizeof(precision_t) == 4 )
					{
						switch ( colorCount )
						{
							case 4 :
								return VK_FORMAT_R32G32B32A32_SFLOAT;

							case 3 :
								return VK_FORMAT_R32G32B32_SFLOAT;

							case 2 :
								return VK_FORMAT_R32G32_SFLOAT;

							case 1 :
								return VK_FORMAT_R32_SFLOAT;

							default :
								return VK_FORMAT_UNDEFINED;
						}
					}
					/* NOTE: double (8 bytes) */
					else if constexpr ( sizeof(precision_t) == 8 )
					{
						switch ( colorCount )
						{
							case 4 :
								return VK_FORMAT_R64G64B64A64_SFLOAT;

							case 3 :
								return VK_FORMAT_R64G64B64_SFLOAT;

							case 2 :
								return VK_FORMAT_R64G64_SFLOAT;

							case 1 :
								return VK_FORMAT_R64_SFLOAT;

							default :
								return VK_FORMAT_UNDEFINED;
						}
					}
					/* NOTE: A floating point type of another size (a 16-byte long double) has no image format. */
					else
					{
						return VK_FORMAT_UNDEFINED;
					}
				}
				/* NOTE: Integer value (std::is_arithmetic_v: floating point or integral, the chain is exhaustive). */
				else
				{
					/* FIXME: Check for non 8bits format ! */

					/* NOTE: uint8_t (1 byte). */
					if constexpr ( std::is_unsigned_v< precision_t > )
					{
						if ( sRGB )
						{
							switch ( colorCount )
							{
								case 4 :
									return VK_FORMAT_R8G8B8A8_SRGB;

								case 3 :
									return VK_FORMAT_R8G8B8_SRGB;

								case 2 :
									return VK_FORMAT_R8G8_SRGB;

								case 1 :
									return VK_FORMAT_R8_SRGB;

								default :
									return VK_FORMAT_UNDEFINED;
							}
						}

						switch ( colorCount )
						{
							case 4 :
								return VK_FORMAT_R8G8B8A8_UNORM;

							case 3 :
								return VK_FORMAT_R8G8B8_UNORM;

							case 2 :
								return VK_FORMAT_R8G8_UNORM;

							case 1 :
								return VK_FORMAT_R8_UNORM;

							default :
								return VK_FORMAT_UNDEFINED;
						}
					}
					/* NOTE: int8_t (1 byte). */
					else
					{
						switch ( colorCount )
						{
							case 4 :
								return VK_FORMAT_R8G8B8A8_SNORM;

							case 3 :
								return VK_FORMAT_R8G8B8_SNORM;

							case 2 :
								return VK_FORMAT_R8G8_SNORM;

							case 1 :
								return VK_FORMAT_R8_SNORM;

							default :
								return VK_FORMAT_UNDEFINED;
						}
					}
				}
			}

			/**
			 * @brief Returns the number of mip levels possible for a given dimension.
			 * @param width The width of the picture.
			 * @param height The height of the picture.
			 * @return uint32_t
			 */
			[[nodiscard]]
			static
			uint32_t
			getMIPLevels (size_t width, size_t height) noexcept
			{
				return static_cast< uint32_t >(std::floor(std::log2(std::max(width, height)))) + 1;
			}

		private:

			/**
			 * @brief Creates the image using the Vulkan API.
			 * @return bool
			 */
			[[nodiscard]]
			bool createManually () noexcept;

			/**
			 * @brief Destroys the image using the Vulkan API.
			 * @return bool
			 */
			[[nodiscard]]
			bool destroyManually () noexcept;

			/**
			 * @brief Creates the image using Vulkan Memory Allocator.
			 * @return bool
			 */
			[[nodiscard]]
			bool createWithVMA () noexcept;

			/**
			 * @brief Destroys the image using Vulkan Memory Allocator.
			 * @return bool
			 */
			[[nodiscard]]
			bool destroyWithVMA () noexcept;

			/**
			 * @brief Hands the image and its memory to Device::destroyAfter() when an upload still writes it.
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

			VkImage m_handle{VK_NULL_HANDLE};
			VkImageCreateInfo m_createInfo{};
			std::unique_ptr< DeviceMemory > m_deviceMemory;
			VmaAllocation m_memoryAllocation{VK_NULL_HANDLE};
			VkDeviceSize m_deviceMemoryBytes{0};
			VkImageLayout m_currentImageLayout{VK_IMAGE_LAYOUT_UNDEFINED};
			PendingSubmissions m_pendingSubmissions;
			/* NOTE: The bytes counted in the device's ledger at creation, so that the destruction subtracts exactly
			 * them; zero when nothing is counted (not created, imported, or already noted as destroyed). */
			VkDeviceSize m_countedBytes{0};
			const char * m_memoryOwner{ClassId};
			MemoryFamily m_memoryFamily{MemoryFamily::Unclassified};
			bool m_isSwapChainImage{false};
			/* NOTE: True when the image memory was imported from an external handle (CEF accelerated paint).
			 * Destruction always goes through the manual path — VMA never owned this allocation. */
			bool m_isImportedImage{false};
			bool m_hostVisible{false};
	};
}
