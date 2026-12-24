/*
 * src/Vulkan/PhysicalDevice.hpp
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
#include <algorithm>
#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for usages. */
#include "PortabilitySubset.hpp"
#include "StaticVector.hpp"
#include "Version.hpp"
#include "Types.hpp"

namespace EmEn::Vulkan
{
	/**
	 * @brief The physical device class to build a logical vulkan device.
	 */
	class EMEN_LEAN_API PhysicalDevice final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"VulkanPhysicalDevice"};

			/**
			 * @brief The most queue families the engine reads from a device.
			 * @note Owner ruling (2026-10-01, with the per-family queue cap): a device reporting more (none does today, six at
			 * most) has its first ones used, with a warning.
			 */
			static constexpr size_t MaxQueueFamilies{8};

			/**
			 * @brief Constructs a physical device.
			 * @param physicalDevice A reference to the physical device handle.
			 * @param instanceAPIVersion The instance's apiVersion (the application's target): every query is made at the
			 * effective version, the lower of it and the device's (the validation layer refuses a 1.3 query on a 1.4
			 * device of a 1.2 instance: UNASSIGNED-API-Version-Violation, measured 2026-10-15).
			 */
			PhysicalDevice (const VkPhysicalDevice & physicalDevice, uint32_t instanceAPIVersion) noexcept;

			/**
			 * @brief Returns the vulkan handle.
			 * @return VkPhysicalDevice
			 */
			[[nodiscard]]
			VkPhysicalDevice
			handle () const noexcept
			{
				return m_physicalDevice;
			}

			/**
			 * @brief Returns the physical device features.
			 * @return const VkPhysicalDeviceFeatures2 &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceFeatures2 &
			features () const noexcept
			{
				return m_features;
			}

			/**
			 * @brief Returns the physical device feature list from Vulkan 1.0 API.
			 * @return const VkPhysicalDeviceFeatures &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceFeatures &
			featuresVK10 () const noexcept
			{
				return m_features.features;
			}

			/**
			 * @brief Returns the physical device feature list from Vulkan 1.1 API.
			 * @return const VkPhysicalDeviceVulkan11Features &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceVulkan11Features &
			featuresVK11 () const noexcept
			{
				return m_featuresVK11;
			}

			/**
			 * @brief Returns the physical device feature list from Vulkan 1.2 API.
			 * @return const VkPhysicalDeviceVulkan12Features &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceVulkan12Features &
			featuresVK12 () const noexcept
			{
				return m_featuresVK12;
			}

			/**
			 * @brief Returns the physical device feature list from Vulkan 1.3 API.
			 * @return const VkPhysicalDeviceVulkan13Features &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceVulkan13Features &
			featuresVK13 () const noexcept
			{
				return m_featuresVK13;
			}

			/**
			 * @brief Returns prefetched physical device properties structure (VK11).
			 * @return const VkPhysicalDeviceProperties2 &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceProperties2 &
			properties () const noexcept
			{
				return m_properties;
			}

			/**
			 * @brief Returns prefetched physical device properties from Vulkan 1.0 API.
			 * @return const VkPhysicalDeviceProperties &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceProperties &
			propertiesVK10 () const noexcept
			{
				return m_properties.properties;
			}

			/**
			 * @brief Returns the identity of the device (LUID when the driver reports one, UUID) to compare it with an
			 * adapter used elsewhere (DXGI, another process). See Instance::preferGraphicsDevice().
			 * @return DeviceIdentity
			 */
			[[nodiscard]]
			DeviceIdentity
			identity () const noexcept
			{
				DeviceIdentity identity{};

				static_assert(sizeof(identity.LUID) == VK_LUID_SIZE && sizeof(identity.UUID) == VK_UUID_SIZE);

				std::ranges::copy(m_propertiesVK11.deviceLUID, identity.LUID.begin());
				std::ranges::copy(m_propertiesVK11.deviceUUID, identity.UUID.begin());
				identity.hasLUID = m_propertiesVK11.deviceLUIDValid == VK_TRUE;
				identity.hasUUID = true;

				return identity;
			}

			/**
			 * @brief Returns prefetched physical device properties from Vulkan 1.1 API.
			 * @return const VkPhysicalDeviceVulkan11Properties &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceVulkan11Properties &
			propertiesVK11 () const noexcept
			{
				return m_propertiesVK11;
			}

			/**
			 * @brief Returns prefetched physical device properties from Vulkan 1.2 API.
			 * @return const VkPhysicalDeviceVulkan12Properties &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceVulkan12Properties &
			propertiesVK12 () const noexcept
			{
				return m_propertiesVK12;
			}

			/**
			 * @brief Returns prefetched physical device properties from Vulkan 1.3 API.
			 * @return const VkPhysicalDeviceVulkan13Properties &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceVulkan13Properties &
			propertiesVK13 () const noexcept
			{
				return m_propertiesVK13;
			}

			/**
			 * @brief Returns the physical device acceleration structure features (KHR extension).
			 * @return const VkPhysicalDeviceAccelerationStructureFeaturesKHR &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceAccelerationStructureFeaturesKHR &
			accelerationStructureFeatures () const noexcept
			{
				return m_accelerationStructureFeatures;
			}

			/**
			 * @brief Returns whether the device advertises VK_KHR_portability_subset.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasPortabilitySubset () const noexcept
			{
				return m_hasPortabilitySubset;
			}

			/**
			 * @brief Returns the portability subset features the device SUPPORTS.
			 * @note All-zero when the extension is absent. These are the values to copy into
			 * DeviceRequirements: requesting a feature the device does not support fails device
			 * creation, and requesting nothing leaves them all disabled.
			 * @return const PortabilitySubset::Features &
			 */
			[[nodiscard]]
			const PortabilitySubset::Features &
			portabilitySubsetFeatures () const noexcept
			{
				return m_portabilitySubsetFeatures;
			}

			/**
			 * @brief Returns whether the device advertises VK_EXT_mesh_shader AND supports the mesh stage.
			 * @note Optional, like the geometry stage: nothing requires it, a consumer asks here (or on the
			 * logical device, Device::meshShadersEnabled()) and keeps a classic path otherwise. MoltenVK does
			 * not expose the extension (checked 2026-09-22), so it is never true on macOS today.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			supportsMeshShaders () const noexcept
			{
				return m_hasMeshShaderExtension && m_meshShaderFeatures.meshShader == VK_TRUE;
			}

			/**
			 * @brief Returns the mesh shader features the device reports (all VK_FALSE without the extension).
			 * @return const VkPhysicalDeviceMeshShaderFeaturesEXT &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceMeshShaderFeaturesEXT &
			meshShaderFeatures () const noexcept
			{
				return m_meshShaderFeatures;
			}

			/**
			 * @brief Returns the mesh shader limits of the device (zeros without the extension): output
			 * vertices and primitives per workgroup, workgroup sizes and counts, payload size...
			 * @return const VkPhysicalDeviceMeshShaderPropertiesEXT &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceMeshShaderPropertiesEXT &
			meshShaderProperties () const noexcept
			{
				return m_meshShaderProperties;
			}

			/**
			 * @brief Returns whether a comparison sampler can be WRITTEN into a descriptor set.
			 *
			 * @note This is the `mutableComparisonSamplers` feature of `VK_KHR_portability_subset`,
			 * and its name is the whole point: Metal only accepts a comparison sampler once the
			 * feature is ENABLED at device creation. A device without the portability subset has no
			 * such restriction, hence the permissive answer.
			 *
			 * @warning Ignoring this returns garbage, silently. The descriptor write is rejected
			 * (`VUID-VkDescriptorImageInfo-mutableComparisonSamplers-04450`), so the descriptor stays
			 * **unwritten**, and every draw sampling it reads an undefined descriptor
			 * (`VUID-vkCmdDrawIndexed-None-08114`). On the shadow-map binding that kills direct
			 * lighting, feeds the auto-exposure nonsense and fills the frame with artifacts.
			 *
			 * @return bool
			 */
			[[nodiscard]]
			bool
			supportsMutableComparisonSamplers () const noexcept
			{
				return !m_hasPortabilitySubset || m_portabilitySubsetFeatures.mutableComparisonSamplers == VK_TRUE;
			}

			/**
			 * @brief Returns the physical device ray query features (KHR extension).
			 * @return const VkPhysicalDeviceRayQueryFeaturesKHR &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceRayQueryFeaturesKHR &
			rayQueryFeatures () const noexcept
			{
				return m_rayQueryFeatures;
			}

			/**
			 * @brief Returns whether the device supports timeline semaphores (core 1.2, or VK_KHR_timeline_semaphore below):
			 * the engine's GPU-lifetime tracking needs them at every target.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			supportsTimelineSemaphore () const noexcept
			{
				return m_featuresVK12.timelineSemaphore == VK_TRUE || m_timelineSemaphoreFeatures.timelineSemaphore == VK_TRUE;
			}

			/**
			 * @brief Returns whether the device advertises VK_KHR_timeline_semaphore (the timelines of a device below 1.2).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasTimelineSemaphoreExtension () const noexcept
			{
				return m_hasTimelineSemaphoreExtension;
			}

			/**
			 * @brief Returns whether the device answers the Vulkan 1.1 queries (vkGetPhysicalDevice*2): a 1.0 device is
			 * described by the 1.0 queries only, its 1.1+ structures stay empty.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasExtendedQueries () const noexcept
			{
				return m_extendedQueries;
			}

			/**
			 * @brief Returns whether this device writes out of bounds when it builds an acceleration structure: Mesa's software
			 * device (llvmpipe) from 25.1 to 26.2, when its vectors do not hold 8 values (every arm64 processor: 4).
			 * @note Its sort of the acceleration structure's leaves is written for 8 lanes (`lvp_radix_sort_config`), whatever
			 * the device has: the process dies on a SIGSEGV at the first build, without a validation message. Mesa 26.3
			 * replaced that sort. Measured on arm64 and on x86_64 (docs/caution-points.md, 2026-12-24).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasBrokenAccelerationStructureBuild () const noexcept
			{
				constexpr Base::Version FirstBrokenVersion{25, 1, 0};
				constexpr Base::Version FirstFixedVersion{26, 3, 0};
				constexpr uint32_t SortLaneCount{8};

				const auto driverVersion = this->DriverVersion();

				return m_propertiesVK12.driverID == VK_DRIVER_ID_MESA_LLVMPIPE
					&& m_propertiesVK11.subgroupSize != SortLaneCount
					&& driverVersion >= FirstBrokenVersion
					&& driverVersion < FirstFixedVersion;
			}

			/**
			 * @brief Returns whether the physical device supports ray tracing (ray query + acceleration structures) and can be
			 * trusted with it.
			 * @see hasBrokenAccelerationStructureBuild()
			 * @return bool
			 */
			[[nodiscard]]
			bool
			supportsRayTracing () const noexcept
			{
				return m_accelerationStructureFeatures.accelerationStructure == VK_TRUE
					&& m_rayQueryFeatures.rayQuery == VK_TRUE
					&& !this->hasBrokenAccelerationStructureBuild();
			}

			/**
			 * @brief Returns the device type as a string.
			 * @note Shortcut to PhysicalDevice::properties().
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			deviceType () const noexcept
			{
				switch ( m_properties.properties.deviceType )
				{
					case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU :
						return "Integrated GPU device";

					case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU :
						return "Discrete GPU device";

					case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU :
						return "Virtual GPU device";

					case VK_PHYSICAL_DEVICE_TYPE_CPU :
						return "CPU device";

					case VK_PHYSICAL_DEVICE_TYPE_OTHER :
					default :
						return "Other device";
				}
			}

			/**
			 * @brief Returns the device name as a string.
			 * @note Shortcut to PhysicalDevice::properties().
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			deviceName () const noexcept
			{
				return m_properties.properties.deviceName;
			}

			/**
			 * @brief Returns whether this device is a translation layer over another graphics API rather than a native
			 * driver: Microsoft's Vulkan-on-Direct3D 12 layer (Mesa "Dozen", shipped by the Windows "OpenCL, OpenGL & Vulkan
			 * Compatibility Pack"), listed as "Microsoft Direct3D12 (<the GPU>)" with the SAME LUID as the native driver.
			 * @note Production, 2026-11-10: picked as the application's preferred device on Windows machines since 8.0.2;
			 * the shared textures of the web views could not be imported on it. Ranked below every native device
			 * (Instance::rankDevices()), never refused: some machines have no other Vulkan driver.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isTranslationLayer () const noexcept
			{
				return m_propertiesVK12.driverID == VK_DRIVER_ID_MESA_DOZEN || std::string_view{m_properties.properties.deviceName}.starts_with("Microsoft Direct3D12 (");
			}

			/**
			 * @brief Returns the API driver version.
			 * @note Shortcut to PhysicalDevice::properties().
			 * @return Libraries::Version
			 */
			[[nodiscard]]
			Base::Version
			APIDriver () const noexcept
			{
				return Base::Version{m_properties.properties.apiVersion};
			}

			/**
			 * @brief Returns the API driver as a string.
			 * @note Shortcut to PhysicalDevice::properties().
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			APIDriverString () const noexcept
			{
				return to_string(this->APIDriver());
			}

			/**
			 * @brief Returns the driver version.
			 * @note Shortcut to PhysicalDevice::properties().
			 * @return Libraries::Version
			 */
			[[nodiscard]]
			Base::Version
			DriverVersion () const noexcept
			{
				return Base::Version{m_properties.properties.driverVersion};
			}

			/**
			 * @brief Returns the driver version as a string, decoded with the vendor's own packing.
			 * @note VkPhysicalDeviceProperties::driverVersion is vendor-encoded, unlike apiVersion: NVIDIA packs
			 * 10.8.8.6 bits ("615.71.09", "616.92"), Intel on Windows 18.14 bits ("101.5333"), and on macOS every device
			 * reports the MoltenVK version as 10000 * major + 100 * minor + patch ("MoltenVK 1.4.1"); the others follow
			 * VK_MAKE_API_VERSION. DriverVersion() keeps the generic decoding (wrong for those cases).
			 * @return std::string
			 * @version 1.0.0
			 */
			[[nodiscard]]
			std::string DriverVersionString () const noexcept;

			/**
			 * @brief Returns the vendor enum.
			 * @note Shortcut to PhysicalDevice::properties().
			 * @return Vendor
			 */
			[[nodiscard]]
			Vendor
			vendor () const noexcept
			{
				return toVendor(m_properties.properties.vendorID);
			}

			/**
			 * @brief Returns the vendor ID as a string.
			 * @note Shortcut to PhysicalDevice::properties().
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			vendorString () const noexcept
			{
				const auto vendorEnum = this->vendor();

				if ( vendorEnum != Vendor::Unknown )
				{
					return std::string{to_cstring(vendorEnum)} + " (" + std::to_string(m_properties.properties.vendorID) + ")";
				}

				return std::to_string(m_properties.properties.vendorID);
			}

			/**
			 * @brief Returns the device ID as a string.
			 * @note Shortcut to PhysicalDevice::properties().
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			deviceId () const noexcept
			{
				return std::to_string(m_properties.properties.deviceID);
			}

			/**
			 * @brief Returns the pipeline cache UUID as a string.
			 * @note Shortcut to PhysicalDevice::properties().
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			pipelineCacheUUID () const noexcept
			{
				return PhysicalDevice::UUIDToString(m_properties.properties.pipelineCacheUUID);
			}

			/**
			 * @brief Returns prefetched physical device memory properties from Vulkan 1.0.
			 * @return const VkPhysicalDeviceMemoryProperties &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceMemoryProperties &
			memoryPropertiesVK10 () const noexcept
			{
				return m_memoryProperties.memoryProperties;
			}

			/**
			 * @brief Returns prefetched physical device memory properties from Vulkan 1.1.
			 * @return const VkPhysicalDeviceMemoryProperties2 &
			 */
			[[nodiscard]]
			const VkPhysicalDeviceMemoryProperties2 &
			memoryPropertiesVK11 () const noexcept
			{
				return m_memoryProperties;
			}

			/**
			 * @brief Returns prefetched physical device queue family properties from Vulkan 1.1.
			 * @return const Base::StaticVector< VkQueueFamilyProperties2, MaxQueueFamilies > &
			 */
			[[nodiscard]]
			const Base::StaticVector< VkQueueFamilyProperties2, MaxQueueFamilies > &
			queueFamilyPropertiesVK11 () const noexcept
			{
				return m_queueFamilyProperties;
			}

			/**
			 * @brief Returns the index of the family queue type from the physical device.
			 * @param type The type of the family queue.
			 * @return uint32_t
			 */
			[[nodiscard]]
			std::optional< uint32_t > getFamilyQueueIndex (VkQueueFlagBits type) const noexcept;

			/**
			 * @brief Returns prefetched physical device tool properties.
			 * @return const std::vector< VkPhysicalDeviceToolProperties > &
			 */
			[[nodiscard]]
			const std::vector< VkPhysicalDeviceToolProperties > &
			toolProperties () const noexcept
			{
				return m_toolProperties;
			}

			/**
			 * @brief Returns prefetched physical device display properties.
			 * @return const std::vector< VkDisplayPropertiesKHR > &
			 */
			[[nodiscard]]
			const std::vector< VkDisplayPropertiesKHR > &
			displayProperties () const noexcept
			{
				return m_displayProperties;
			}

			/**
			 * @brief Returns prefetched physical device display plane properties.
			 * @return const std::vector< VkDisplayPlanePropertiesKHR > &
			 */
			[[nodiscard]]
			const std::vector< VkDisplayPlanePropertiesKHR > &
			displayPlaneProperties () const noexcept
			{
				return m_displayPlaneProperties;
			}

			/**
			 * @brief Returns prefetched physical device fragment shading rates.
			 * @return const std::vector< VkDisplayPlanePropertiesKHR > &
			 */
			[[nodiscard]]
			const std::vector< VkPhysicalDeviceFragmentShadingRateKHR > &
			fragmentShadingRates () const noexcept
			{
				return m_fragmentShadingRates;
			}

			/**
			 * @brief Returns prefetched physical device time domains.
			 * @return const std::vector< VkTimeDomainEXT > &
			 */
			[[nodiscard]]
			const std::vector< VkTimeDomainEXT > &
			timeDomains () const noexcept
			{
				return m_timeDomains;
			}

			/**
			 * @brief Returns prefetched physical device framebuffer mixed samples combinations.
			 * @return const std::vector< VkTimeDomainEXT > &
			 */
			[[nodiscard]]
			const std::vector< VkFramebufferMixedSamplesCombinationNV > &
			framebufferMixedSamplesCombinations () const noexcept
			{
				return m_framebufferMixedSamplesCombinations;
			}

			/**
			 * @brief Returns the physical device format properties.
			 * @param format The image format.
			 * @return VkFormatProperties
			 */
			[[nodiscard]]
			VkFormatProperties getFormatProperties (VkFormat format) const noexcept;

			/**
			 * @brief Returns whether the device exposes a large DEVICE_LOCAL + HOST_VISIBLE + HOST_COHERENT
			 * memory type — integrated GPUs, software rasterizers, or discrete GPUs with full Resizable BAR.
			 * When true a CPU-mapped image can live in device-local memory (sampled without crossing PCIe),
			 * so direct mapping beats a staging upload. The legacy 256 MiB BAR does not qualify.
			 * @return bool
			 */
			[[nodiscard]]
			bool hasMappableDeviceLocalMemory () const noexcept;

			/**
			 * @brief Returns the physical device image format properties.
			 * @param format The image format.
			 * @param type The image type.
			 * @param tiling The image tiling.
			 * @param usage The image usage flags.
			 * @param flags The image create flags.
			 * @return VkImageFormatProperties
			 */
			[[nodiscard]]
			VkImageFormatProperties getImageFormatProperties (VkFormat format, VkImageType type, VkImageTiling tiling, VkImageUsageFlags usage, VkImageCreateFlags flags) const noexcept;

			/**
			 * @brief Returns the physical device sparse image format properties.
			 * @param format The image format.
			 * @param type The image type.
			 * @param tiling The image tiling.
			 * @param usage The image usage flags.
			 * @param samples The sample count.
			 * @return std::vector< VkSparseImageFormatProperties >
			 */
			[[nodiscard]]
			std::vector< VkSparseImageFormatProperties > getSparseImageFormatProperties (VkFormat format, VkImageType type, VkImageTiling tiling, VkImageUsageFlags usage, VkSampleCountFlagBits samples) const noexcept;

			/**
			 * @brief Returns the physical device external image format properties.
			 * @param format The image format.
			 * @param type The image type.
			 * @param tiling The image tiling.
			 * @param usage The image usage flags.
			 * @param flags The image create flags.
			 * @param externalHandleType The external memory handle type.
			 * @return VkExternalImageFormatPropertiesNV
			 */
			[[nodiscard]]
			VkExternalImageFormatPropertiesNV getExternalFormatProperties (VkFormat format, VkImageType type, VkImageTiling tiling, VkImageUsageFlags usage, VkImageCreateFlags flags, VkExternalMemoryHandleTypeFlagsNV externalHandleType) const noexcept;

			/**
			 * @brief Returns whether an image with the given properties can be IMPORTED from an external memory handle type (core Vulkan 1.1 query).
			 * @note Used by the zero-copy CEF accelerated-paint path (e.g. VK_EXTERNAL_MEMORY_HANDLE_TYPE_D3D11_TEXTURE_BIT on Windows) to validate the import before creating the image.
			 * @param format The image format.
			 * @param type The image type.
			 * @param tiling The image tiling.
			 * @param usage The image usage flags.
			 * @param externalHandleType The external memory handle type to test.
			 * @return bool True when the driver reports VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT for this combination.
			 */
			[[nodiscard]]
			bool supportsExternalImageImport (VkFormat format, VkImageType type, VkImageTiling tiling, VkImageUsageFlags usage, VkExternalMemoryHandleTypeFlagBits externalHandleType) const noexcept;

			/**
			 * @brief Returns the physical device external buffer properties.
			 * @param pExternalBufferInfo A pointer to the external buffer description.
			 * @return VkExternalBufferProperties
			 */
			[[nodiscard]]
			VkExternalBufferProperties getExternalBufferProperties (const VkPhysicalDeviceExternalBufferInfo * pExternalBufferInfo) const noexcept;

			/**
			 * @brief Returns the physical device external fence properties.
			 * @param pExternalFenceInfo A pointer to the external fence description.
			 * @return VkExternalFenceProperties
			 */
			[[nodiscard]]
			VkExternalFenceProperties getExternalFenceProperties (const VkPhysicalDeviceExternalFenceInfo * pExternalFenceInfo) const noexcept;

			/**
			 * @brief Returns the physical device external semaphore properties.
			 * @param pExternalSemaphoreInfo A pointer to the external semaphore description.
			 * @return VkExternalSemaphoreProperties
			 */
			[[nodiscard]]
			VkExternalSemaphoreProperties getExternalSemaphoreProperties (const VkPhysicalDeviceExternalSemaphoreInfo * pExternalSemaphoreInfo) const noexcept;

			/**
			 * @brief Returns the physical device surface support.
			 * @param surface The surface handle.
			 * @param queueFamilyIndex The queue family index.
			 * @return bool
			 */
			[[nodiscard]]
			bool getSurfaceSupport (VkSurfaceKHR surface, uint32_t queueFamilyIndex) const noexcept;

			/**
			 * @brief Returns the physical device surface capabilities.
			 * @param surface The surface handle.
			 * @return VkSurfaceCapabilitiesKHR
			 */
			[[nodiscard]]
			VkSurfaceCapabilitiesKHR getSurfaceCapabilities (VkSurfaceKHR surface) const noexcept;

			/**
			 * @brief Returns the physical device surface formats.
			 * @param surface The surface handle.
			 * @return std::vector< VkSurfaceFormatKHR >
			 */
			[[nodiscard]]
			std::vector< VkSurfaceFormatKHR > getSurfaceFormats (VkSurfaceKHR surface) const noexcept;

			/**
			 * @brief Returns the physical device surface present modes.
			 * @param surface The surface handle.
			 * @return std::vector< VkPresentModeKHR >
			 */
			[[nodiscard]]
			std::vector< VkPresentModeKHR > getSurfacePresentModes (VkSurfaceKHR surface) const noexcept;

			/**
			 * @brief Returns the physical device queue family performance query passes.
			 * @param pPerformanceQueryCreateInfos A pointer to the performance query pool create info.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t getQueueFamilyPerformanceQueryPasses (const VkQueryPoolPerformanceCreateInfoKHR * pPerformanceQueryCreateInfos) const noexcept;

			/**
			 * @brief Returns the physical device multisample properties.
			 * @param samples The sample count.
			 * @return VkMultisamplePropertiesEXT
			 */
			[[nodiscard]]
			VkMultisamplePropertiesEXT getMultisampleProperties (VkSampleCountFlagBits samples) const noexcept;

			/**
			 * @brief Returns a list of validation layers available from a physical device.
			 * @return std::vector< VkLayerProperties >
			 */
			[[deprecated("Vulkan has deprecated the device layer for instance layer only.")]]
			[[nodiscard]]
			std::vector< VkLayerProperties > getValidationLayers () const noexcept;

			/**
			 * @brief Returns a list of extensions available from a physical device.
			 * @param pLayerName Default nullptr.
			 * @return std::vector< VkExtensionProperties >
			 */
			[[nodiscard]]
			std::vector< VkExtensionProperties > getExtensions (const char * pLayerName = nullptr) const noexcept;

			/**
			 * @brief Returns printable information about the physical device.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string getPhysicalDeviceInformation () const noexcept;

			/**
			 * @brief Returns the total queue the device can handle.
			 * @note This is mainly to have a raw score from the device for selection.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t getTotalQueueCount () const noexcept;

			/**
			 * @brief Returns the sample counts a framebuffer supports for BOTH its colour and its depth attachments.
			 * @note The intersection (bitwise AND) of the two masks: a count is usable only when each attachment
			 * supports it. The masks may have gaps, so their numeric minimum is not their intersection.
			 * @return VkSampleCountFlags
			 */
			[[nodiscard]]
			VkSampleCountFlags
			supportedFramebufferSampleCounts () const noexcept
			{
				return m_properties.properties.limits.framebufferColorSampleCounts & m_properties.properties.limits.framebufferDepthSampleCounts;
			}

			/**
			 * @brief Gets the maximum sample count the GPU can handle for multisample rendering (colour and depth).
			 * @see supportedFramebufferSampleCounts()
			 * @return VkSampleCountFlagBits
			 */
			[[nodiscard]]
			VkSampleCountFlagBits
			getMaxAvailableSampleCount () const noexcept
			{
				return PhysicalDevice::highestSampleCountAtMost(this->supportedFramebufferSampleCounts(), 64);
			}

			/**
			 * @brief Returns the highest sample count of a support mask that does not exceed a requested count.
			 * @note A Vulkan sample-count bit is its own count (VK_SAMPLE_COUNT_4_BIT == 4). When no bit of the mask is at
			 * or below the request (a request of 0 or 1 included), the answer is VK_SAMPLE_COUNT_1_BIT, which every
			 * framebuffer supports.
			 * @param supported A mask of supported sample counts.
			 * @param requested The highest acceptable count (any value, not only a power of two).
			 * @return VkSampleCountFlagBits
			 */
			[[nodiscard]]
			static
			constexpr
			VkSampleCountFlagBits
			highestSampleCountAtMost (VkSampleCountFlags supported, uint32_t requested) noexcept
			{
				for ( uint32_t count = VK_SAMPLE_COUNT_64_BIT; count > VK_SAMPLE_COUNT_1_BIT; count >>= 1U )
				{
					if ( count <= requested && (supported & count) != 0U )
					{
						return static_cast< VkSampleCountFlagBits >(count);
					}
				}

				return VK_SAMPLE_COUNT_1_BIT;
			}

			/**
			 * @brief Converts UUID from vulkan to a printable string.
			 * @param uuid A point to uuid structure.
			 * @return std::string
			 */
			[[nodiscard]]
			static std::string UUIDToString (std::span< const uint8_t, VK_UUID_SIZE > uuid) noexcept;

		private:

			VkPhysicalDevice m_physicalDevice;
			VkPhysicalDeviceFeatures2 m_features{};
			VkPhysicalDeviceVulkan11Features m_featuresVK11{};
			VkPhysicalDeviceVulkan12Features m_featuresVK12{};
			VkPhysicalDeviceVulkan13Features m_featuresVK13{};
			VkPhysicalDeviceAccelerationStructureFeaturesKHR m_accelerationStructureFeatures{};
			VkPhysicalDeviceRayQueryFeaturesKHR m_rayQueryFeatures{};
			/* NOTE: Queried only on a device below 1.2 advertising VK_KHR_timeline_semaphore (1.2 has it in m_featuresVK12). */
			VkPhysicalDeviceTimelineSemaphoreFeatures m_timelineSemaphoreFeatures{};
			/* Resolved in the constructor; only populated when the extension is advertised. */
			PortabilitySubset::Features m_portabilitySubsetFeatures{};
			VkPhysicalDeviceMeshShaderFeaturesEXT m_meshShaderFeatures{};
			VkPhysicalDeviceMeshShaderPropertiesEXT m_meshShaderProperties{};
			bool m_hasPortabilitySubset{false};
			bool m_hasMeshShaderExtension{false};
			bool m_hasTimelineSemaphoreExtension{false};
			bool m_extendedQueries{false};
			VkPhysicalDeviceProperties2 m_properties{};
			VkPhysicalDeviceVulkan11Properties m_propertiesVK11{};
			VkPhysicalDeviceVulkan12Properties m_propertiesVK12{};
			VkPhysicalDeviceVulkan13Properties m_propertiesVK13{};
			VkPhysicalDeviceMemoryProperties2 m_memoryProperties{};
			Base::StaticVector< VkQueueFamilyProperties2, MaxQueueFamilies > m_queueFamilyProperties;
			std::vector< VkPhysicalDeviceToolProperties > m_toolProperties;
			std::vector< VkDisplayPropertiesKHR > m_displayProperties;
			std::vector< VkDisplayPlanePropertiesKHR > m_displayPlaneProperties;
			std::vector< VkPhysicalDeviceFragmentShadingRateKHR > m_fragmentShadingRates;
			std::vector< VkTimeDomainEXT > m_timeDomains;
			std::vector< VkFramebufferMixedSamplesCombinationNV > m_framebufferMixedSamplesCombinations;
	};
}
