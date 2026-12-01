/*
 * src/Vulkan/AccelerationStructureBuilder.cpp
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

#include "AccelerationStructureBuilder.hpp"

/* STL inclusions. */
#include <ios>
#include <span>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Buffer.hpp"
#include "CommandBuffer.hpp"
#include "CommandPool.hpp"
#include "Device.hpp"
#include "Queue.hpp"
#include "Sync/Fence.hpp"
#include "Tracer.hpp"
#include "Vulkan/AccelerationStructure.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/MemoryRegion.hpp"
#include "Vulkan/Types.hpp"

namespace EmEn::Vulkan
{
	using namespace Base;

	AccelerationStructureBuilder::AccelerationStructureBuilder (const std::shared_ptr< Device > & device) noexcept
		: m_device{device}
	{

	}

	AccelerationStructureBuilder::~AccelerationStructureBuilder () noexcept
	{
		m_commandBuffer = nullptr;
		m_fence = nullptr;
		m_commandPool.reset();
	}

	bool
	AccelerationStructureBuilder::initialize () noexcept
	{
		if ( m_device == nullptr )
		{
			Tracer::error(ClassId, "No device provided !");

			return false;
		}

		const auto deviceHandle = m_device->handle();

		/* 1. Load extension function pointers.
		 * NOTE: vkGetBufferDeviceAddress is core in Vulkan 1.2+ (no KHR suffix needed).
		 * The KHR variant requires the VK_KHR_buffer_device_address extension to be explicitly
		 * enabled, so we try the core name first, then fall back to the KHR alias. */
		m_fpGetBuildSizes = reinterpret_cast< PFN_vkGetAccelerationStructureBuildSizesKHR >(vkGetDeviceProcAddr(deviceHandle, "vkGetAccelerationStructureBuildSizesKHR"));
		m_fpCmdBuild = reinterpret_cast< PFN_vkCmdBuildAccelerationStructuresKHR >(vkGetDeviceProcAddr(deviceHandle, "vkCmdBuildAccelerationStructuresKHR"));
		m_fpGetBufferDeviceAddress = reinterpret_cast< PFN_vkGetBufferDeviceAddressKHR >(vkGetDeviceProcAddr(deviceHandle, "vkGetBufferDeviceAddress"));

		if ( m_fpGetBufferDeviceAddress == nullptr )
		{
			m_fpGetBufferDeviceAddress = reinterpret_cast< PFN_vkGetBufferDeviceAddressKHR >(vkGetDeviceProcAddr(deviceHandle, "vkGetBufferDeviceAddressKHR"));
		}

		if ( m_fpGetBuildSizes == nullptr || m_fpCmdBuild == nullptr || m_fpGetBufferDeviceAddress == nullptr )
		{
			TraceError{ClassId} <<
				"Unable to load acceleration structure build function pointers !"
				" GetBuildSizes=" << (m_fpGetBuildSizes != nullptr ? "OK" : "NULL") <<
				" CmdBuild=" << (m_fpCmdBuild != nullptr ? "OK" : "NULL") <<
				" GetBufferDeviceAddress=" << (m_fpGetBufferDeviceAddress != nullptr ? "OK" : "NULL") << " !";

			return false;
		}

		/* 2. Cache queue family indices for ownership transfer barriers. */
		m_graphicsFamilyIndex = m_device->getGraphicsFamilyIndex();

		/* 3. Create command pool for graphics queue (AS builds require graphics or compute queue). */
		m_commandPool = std::make_shared< CommandPool >(m_device, m_graphicsFamilyIndex, true, true, false);

		if ( !m_commandPool->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create the command pool !");

			return false;
		}

		/* NOTE: The command buffer and the fence are guarded: created under the lock like every later use. */
		const Base::MutexLock lock{m_buildAccess};

		/* 4. Create command buffer. */
		m_commandBuffer = std::make_unique< CommandBuffer >(m_commandPool, true);

		if ( !m_commandBuffer->isCreated() )
		{
			Tracer::error(ClassId, "Unable to create the command buffer !");

			return false;
		}

		/* 5. Create fence for synchronization. */
		m_fence = std::make_unique< Sync::Fence >(m_device, 0);

		if ( !m_fence->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create the fence !");

			return false;
		}

		Tracer::success(ClassId, "Acceleration structure builder initialized.");

		return true;
	}

	std::unique_ptr< AccelerationStructure >
	AccelerationStructureBuilder::buildBLAS (const std::vector< BLASGeometryInput > & geometries, bool allowUpdate) noexcept
	{
		if ( geometries.empty() )
		{
			Tracer::error(ClassId, "No geometries provided for BLAS build !");

			return nullptr;
		}

		const Base::MutexLock lock{m_buildAccess};

		/* Device already lost: refuse silently (the loss is reported once, loudly, at detection).
		 * Logging per call here floods the console and hides the first, real fault. */
		if ( m_deviceLost )
		{
			return nullptr;
		}

		/* Wait for pending buffer transfers before reading vertex/index data.
		 * Only stall the transfer queues — the graphics/present queue keeps
		 * running so the renderer is not blocked during scene loading.
		 * NOTE: ALL transfer queues must be waited: they are distributed
		 * round-robin, so the upload of the very buffers this build reads may
		 * sit on a sibling queue. Waiting a single queue let the build read
		 * mid-DMA vertex data — garbage triangles that could stall the GPU
		 * acceleration-structure unit (Xid 109 CTX SWITCH TIMEOUT). */
		if ( !m_device->waitTransferQueuesIdle() )
		{
			Tracer::error(ClassId, "Transfer queues wait failed !");

			m_deviceLost = true;

			return nullptr;
		}

		const auto deviceHandle = m_device->handle();

		/* Per-sub-geometry build state. */
		std::vector< VkAccelerationStructureGeometryKHR > asGeometries;
		std::vector< VkAccelerationStructureBuildRangeInfoKHR > buildRangeInfos;
		std::vector< uint32_t > primitiveCounts;
		asGeometries.reserve(geometries.size());
		buildRangeInfos.reserve(geometries.size());
		primitiveCounts.reserve(geometries.size());

		/* CPU-uploaded index buffers (one per sub-geometry that uses cpuIndices) must
		 * outlive the build submission — keep them in this vector. */
		std::vector< Buffer > cpuIndexBuffers;
		cpuIndexBuffers.reserve(geometries.size());

		uint32_t totalPrimitives = 0;

		for ( const auto & geometry : geometries )
		{
			/* Get vertex buffer device address. */
			VkBufferDeviceAddressInfo vertexAddressInfo{};
			vertexAddressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
			vertexAddressInfo.buffer = geometry.vertexBuffer;
			const auto vertexAddress = m_fpGetBufferDeviceAddress(deviceHandle, &vertexAddressInfo);

			/* Handle index buffer: either from CPU indices (temporary upload) or existing GPU buffer. */
			VkDeviceAddress indexAddress = 0;
			uint32_t effectiveIndexCount = 0;
			uint32_t effectiveFirstIndex = 0;

			if ( geometry.cpuIndices != nullptr && geometry.cpuIndexCount > 0 )
			{
				const auto bufferSize = static_cast< VkDeviceSize >(geometry.cpuIndexCount * sizeof(uint32_t));

				cpuIndexBuffers.emplace_back(m_device, 0, bufferSize, VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR, true);
				auto & cpuIndexBuffer = cpuIndexBuffers.back();
				cpuIndexBuffer.setMemoryFamily(MemoryFamily::RayTracing, ClassId);

				if ( !cpuIndexBuffer.createOnHardware() )
				{
					Tracer::error(ClassId, "Unable to create temporary index buffer for BLAS build !");

					return nullptr;
				}

				if ( !cpuIndexBuffer.writeData(MemoryRegion{geometry.cpuIndices, bufferSize}) )
				{
					Tracer::error(ClassId, "Unable to write temporary index data for BLAS build !");

					return nullptr;
				}

				VkBufferDeviceAddressInfo cpuIndexAddressInfo{};
				cpuIndexAddressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
				cpuIndexAddressInfo.buffer = cpuIndexBuffer.handle();
				indexAddress = m_fpGetBufferDeviceAddress(deviceHandle, &cpuIndexAddressInfo);
				effectiveIndexCount = geometry.cpuIndexCount;
				effectiveFirstIndex = 0;
			}
			else if ( geometry.indexBuffer != VK_NULL_HANDLE )
			{
				VkBufferDeviceAddressInfo indexAddressInfo{};
				indexAddressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
				indexAddressInfo.buffer = geometry.indexBuffer;
				indexAddress = m_fpGetBufferDeviceAddress(deviceHandle, &indexAddressInfo);
				effectiveIndexCount = geometry.indexCount;
				effectiveFirstIndex = geometry.firstIndex;
			}

			const bool hasIndices = indexAddress != 0;

			VkAccelerationStructureGeometryTrianglesDataKHR trianglesData{};
			trianglesData.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
			trianglesData.pNext = nullptr;
			trianglesData.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
			trianglesData.vertexData.deviceAddress = vertexAddress;
			trianglesData.vertexStride = geometry.vertexStride;
			trianglesData.maxVertex = geometry.vertexCount - 1;
			trianglesData.indexType = hasIndices ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_NONE_KHR;
			trianglesData.indexData.deviceAddress = indexAddress;
			trianglesData.transformData.deviceAddress = 0;

			VkAccelerationStructureGeometryKHR asGeometry{};
			asGeometry.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
			asGeometry.pNext = nullptr;
			asGeometry.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
			asGeometry.geometry.triangles = trianglesData;
			asGeometry.flags = VK_GEOMETRY_OPAQUE_BIT_KHR;

			const uint32_t primitiveCount = hasIndices
				? effectiveIndexCount / 3
				: geometry.vertexCount / 3;

			VkAccelerationStructureBuildRangeInfoKHR buildRangeInfo{};
			buildRangeInfo.primitiveCount = primitiveCount;
			/* primitiveOffset is the byte offset to the first index for this sub-geometry. */
			buildRangeInfo.primitiveOffset = effectiveFirstIndex * static_cast< uint32_t >(sizeof(uint32_t));
			buildRangeInfo.firstVertex = 0;
			buildRangeInfo.transformOffset = 0;

			asGeometries.emplace_back(asGeometry);
			buildRangeInfos.emplace_back(buildRangeInfo);
			primitiveCounts.emplace_back(primitiveCount);
			totalPrimitives += primitiveCount;
		}

		/* Query build sizes — passes ALL primitive counts so the implementation
		 * accounts for the cumulative geometry size. */
		VkAccelerationStructureBuildGeometryInfoKHR buildGeometryInfo{};
		buildGeometryInfo.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
		buildGeometryInfo.pNext = nullptr;
		buildGeometryInfo.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
		buildGeometryInfo.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;

		if ( allowUpdate )
		{
			buildGeometryInfo.flags |= VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR;
		}

		buildGeometryInfo.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
		buildGeometryInfo.geometryCount = static_cast< uint32_t >(asGeometries.size());
		buildGeometryInfo.pGeometries = asGeometries.data();

		VkAccelerationStructureBuildSizesInfoKHR buildSizesInfo{};
		buildSizesInfo.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;

		m_fpGetBuildSizes(deviceHandle, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &buildGeometryInfo, primitiveCounts.data(), &buildSizesInfo);

		/* Create the acceleration structure. */
		auto blas = std::make_unique< AccelerationStructure >(m_device, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR, buildSizesInfo.accelerationStructureSize);

		if ( !blas->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create BLAS (" << buildSizesInfo.accelerationStructureSize << " bytes) !";

			return nullptr;
		}

		if ( allowUpdate )
		{
			blas->setUpdateScratchSize(buildSizesInfo.updateScratchSize);
		}

		/* Create scratch buffer (over-allocate for alignment padding). */
		constexpr VkDeviceSize ScratchAlignment = 256;
		const auto scratchAllocSize = buildSizesInfo.buildScratchSize + ScratchAlignment;
		Buffer scratchBuffer{m_device, 0, scratchAllocSize, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, false};
		scratchBuffer.setMemoryFamily(MemoryFamily::RayTracing, ClassId);

		if ( !scratchBuffer.createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create BLAS scratch buffer !");

			return nullptr;
		}

		VkBufferDeviceAddressInfo scratchAddressInfo{};
		scratchAddressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
		scratchAddressInfo.buffer = scratchBuffer.handle();
		const auto scratchAddress = m_fpGetBufferDeviceAddress(deviceHandle, &scratchAddressInfo);
		const auto alignedScratchAddress = (scratchAddress + ScratchAlignment - 1) & ~(ScratchAlignment - 1);

		buildGeometryInfo.dstAccelerationStructure = blas->handle();
		buildGeometryInfo.scratchData.deviceAddress = alignedScratchAddress;

		/* Build needs an array of pointers to build range infos, one per geometry. */
		std::vector< const VkAccelerationStructureBuildRangeInfoKHR * > pBuildRangeInfos;
		pBuildRangeInfos.reserve(buildRangeInfos.size());

		const auto * rangeBase = buildRangeInfos.data();

		/* vkCmdBuildAccelerationStructuresKHR expects an array of ranges
		 * (one per build), each range itself being a pointer to an array of
		 * VkAccelerationStructureBuildRangeInfoKHR (one per geometry). For a
		 * single build with N geometries, we pass &rangeBase as the outer
		 * array of size 1, and rangeBase itself is an array of N infos. */
		const auto * pSingleBuildRangeArray = rangeBase;

		TraceDebug{ClassId} <<
			"BLAS build: subGeometries=" << asGeometries.size() <<
			" totalPrimitives=" << totalPrimitives <<
			" scratchSize=" << buildSizesInfo.buildScratchSize <<
			" asSize=" << buildSizesInfo.accelerationStructureSize;

		/* Record and submit the build command.
		 * NOTE: NO queue family ownership acquire here. A release is a ONE-SHOT token, and this
		 * build is not necessarily the first graphics-queue reader of these buffers (two
		 * instances of the same skeletal mesh each build their own refit-able BLAS from the very
		 * same vertex buffer — the second acquire had nothing to match,
		 * VUID-vkQueueSubmit-pSubmits-02207, and the whole submission was rejected). The
		 * ownership is acquired ONCE, at upload time, by BufferTransferOperation: an uploaded
		 * buffer already belongs to the graphics family when it gets here. */
		if ( !this->submitOneShot([&] (VkCommandBuffer cmdBuf) {
			VkMemoryBarrier memoryBarrier{};
			memoryBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
			memoryBarrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
			memoryBarrier.dstAccessMask = VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR | VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR | VK_ACCESS_SHADER_READ_BIT;

			vkCmdPipelineBarrier(
				cmdBuf,
				VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
				VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
				0,
				1, &memoryBarrier,
				0, nullptr,
				0, nullptr
			);

			m_fpCmdBuild(cmdBuf, 1, &buildGeometryInfo, &pSingleBuildRangeArray);
		}) )
		{
			Tracer::error(ClassId, "BLAS build command submission failed !");

			return nullptr;
		}

		TraceDebug{ClassId} << "BLAS built successfully (" << asGeometries.size() << " sub-geometries, " << totalPrimitives << " triangles, " << buildSizesInfo.accelerationStructureSize << " bytes).";

		return blas;
	}

	void
	AccelerationStructureBuilder::recordBLASRefit (VkCommandBuffer cmdBuf, const AccelerationStructure & blas, const std::vector< BLASGeometryInput > & geometries, VkDeviceAddress scratchAddress) noexcept
	{
		if ( m_deviceLost || geometries.empty() )
		{
			return;
		}

		const auto deviceHandle = m_device->handle();

		/* NOTE: These arrays are consumed by vkCmdBuildAccelerationStructuresKHR at RECORD
		 * time (the driver copies the build description into the command buffer), so
		 * stack-local storage is sufficient here. */
		std::vector< VkAccelerationStructureGeometryKHR > asGeometries;
		std::vector< VkAccelerationStructureBuildRangeInfoKHR > buildRangeInfos;
		asGeometries.reserve(geometries.size());
		buildRangeInfos.reserve(geometries.size());

		for ( const auto & geometry : geometries )
		{
			/* The refit path does not support CPU-converted indices (TriangleStrip):
			 * skinned geometry is always an indexed TriangleList. */
			if ( geometry.cpuIndices != nullptr )
			{
				Tracer::error(ClassId, "BLAS refit does not support CPU-side indices !");

				return;
			}

			VkBufferDeviceAddressInfo vertexAddressInfo{};
			vertexAddressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
			vertexAddressInfo.buffer = geometry.vertexBuffer;
			const auto vertexAddress = m_fpGetBufferDeviceAddress(deviceHandle, &vertexAddressInfo);

			VkDeviceAddress indexAddress = 0;

			if ( geometry.indexBuffer != VK_NULL_HANDLE )
			{
				VkBufferDeviceAddressInfo indexAddressInfo{};
				indexAddressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
				indexAddressInfo.buffer = geometry.indexBuffer;
				indexAddress = m_fpGetBufferDeviceAddress(deviceHandle, &indexAddressInfo);
			}

			const bool hasIndices = indexAddress != 0;

			VkAccelerationStructureGeometryTrianglesDataKHR trianglesData{};
			trianglesData.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
			trianglesData.pNext = nullptr;
			trianglesData.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
			trianglesData.vertexData.deviceAddress = vertexAddress;
			trianglesData.vertexStride = geometry.vertexStride;
			trianglesData.maxVertex = geometry.vertexCount - 1;
			trianglesData.indexType = hasIndices ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_NONE_KHR;
			trianglesData.indexData.deviceAddress = indexAddress;
			trianglesData.transformData.deviceAddress = 0;

			VkAccelerationStructureGeometryKHR asGeometry{};
			asGeometry.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
			asGeometry.pNext = nullptr;
			asGeometry.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
			asGeometry.geometry.triangles = trianglesData;
			asGeometry.flags = VK_GEOMETRY_OPAQUE_BIT_KHR;

			VkAccelerationStructureBuildRangeInfoKHR buildRangeInfo{};
			buildRangeInfo.primitiveCount = (hasIndices ? geometry.indexCount : geometry.vertexCount) / 3;
			buildRangeInfo.primitiveOffset = geometry.firstIndex * static_cast< uint32_t >(sizeof(uint32_t));
			buildRangeInfo.firstVertex = 0;
			buildRangeInfo.transformOffset = 0;

			asGeometries.emplace_back(asGeometry);
			buildRangeInfos.emplace_back(buildRangeInfo);
		}

		/* Flags MUST match the original build (PREFER_FAST_TRACE | ALLOW_UPDATE). */
		VkAccelerationStructureBuildGeometryInfoKHR buildGeometryInfo{};
		buildGeometryInfo.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
		buildGeometryInfo.pNext = nullptr;
		buildGeometryInfo.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
		buildGeometryInfo.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR;
		buildGeometryInfo.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR;
		buildGeometryInfo.srcAccelerationStructure = blas.handle();
		buildGeometryInfo.dstAccelerationStructure = blas.handle();
		buildGeometryInfo.geometryCount = static_cast< uint32_t >(asGeometries.size());
		buildGeometryInfo.pGeometries = asGeometries.data();
		buildGeometryInfo.scratchData.deviceAddress = scratchAddress;

		const auto * pSingleBuildRangeArray = buildRangeInfos.data();

		m_fpCmdBuild(cmdBuf, 1, &buildGeometryInfo, &pSingleBuildRangeArray);
	}

	std::unique_ptr< TLASBuildRequest >
	AccelerationStructureBuilder::prepareTLAS (const std::vector< TLASInstanceInput > & instances) noexcept
	{
		const Base::MutexLock lock{m_buildAccess};

		/* Device already lost: refuse silently (reported once at detection). */
		if ( m_deviceLost )
		{
			return nullptr;
		}

		if ( instances.empty() )
		{
			Tracer::error(ClassId, "No instances provided for TLAS prepare !");

			return nullptr;
		}

		const auto deviceHandle = m_device->handle();

		/* 1. Create VkAccelerationStructureInstanceKHR array. */
		std::vector< VkAccelerationStructureInstanceKHR > vkInstances;
		vkInstances.reserve(instances.size());

		for ( const auto & input : instances )
		{
			VkAccelerationStructureInstanceKHR instance{};
			instance.transform = input.transform;
			instance.instanceCustomIndex = input.instanceCustomIndex & 0x00FFFFFF;
			/* NOTE: The Vulkan fields are bit-fields (24-bit index and offset, 8-bit mask and flags): every value is kept to its width. */
			instance.mask = input.mask & 0xFFU;
			instance.instanceShaderBindingTableRecordOffset = input.shaderBindingTableRecordOffset & 0x00FFFFFF;
			instance.flags = input.flags & 0xFFU;
			instance.accelerationStructureReference = input.blasDeviceAddress;

			vkInstances.emplace_back(instance);
		}

		/* 2. Create per-request instance buffer (owned by the request to survive until GPU is done). */
		const auto instanceBufferSize = static_cast< VkDeviceSize >(vkInstances.size() * sizeof(VkAccelerationStructureInstanceKHR));

		auto instanceBuffer = std::make_unique< Buffer >(m_device, 0, instanceBufferSize, VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR, true);
		instanceBuffer->setMemoryFamily(MemoryFamily::RayTracing, ClassId);

		/* NOTE: The instance data address must be 16-byte aligned (VUID-vkCmdBuildAccelerationStructuresKHR-pInfos-03715):
		 * the memory requirements alone gave a 4-byte aligned address on AMD, and the build lost the device. */
		constexpr VkDeviceSize InstanceDataAlignment{16};

		instanceBuffer->setMinimumAlignment(InstanceDataAlignment);

		if ( !instanceBuffer->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create TLAS instance buffer !");

			return nullptr;
		}

		if ( !instanceBuffer->writeData(MemoryRegion{vkInstances.data(), instanceBufferSize}) )
		{
			Tracer::error(ClassId, "Unable to write TLAS instance data !");

			return nullptr;
		}

		VkBufferDeviceAddressInfo instanceAddressInfo{};
		instanceAddressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
		instanceAddressInfo.buffer = instanceBuffer->handle();
		const auto instanceAddress = m_fpGetBufferDeviceAddress(deviceHandle, &instanceAddressInfo);

		if ( instanceAddress % InstanceDataAlignment != 0 )
		{
			TraceError{ClassId} << "The TLAS instance buffer address 0x" << std::hex << instanceAddress << std::dec << " is not " << InstanceDataAlignment << "-byte aligned, the build is refused !";

			return nullptr;
		}

		/* 3. Build the request object. Keep structs alive for deferred recording. */
		auto request = std::make_unique< TLASBuildRequest >();
		request->instanceBuffer = std::move(instanceBuffer);

		request->instancesData.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
		request->instancesData.pNext = nullptr;
		request->instancesData.arrayOfPointers = VK_FALSE;
		request->instancesData.data.deviceAddress = instanceAddress;

		request->asGeometry.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
		request->asGeometry.pNext = nullptr;
		request->asGeometry.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
		request->asGeometry.geometry.instances = request->instancesData;
		request->asGeometry.flags = 0;

		const auto primitiveCount = static_cast< uint32_t >(vkInstances.size());

		/* 4. Query build sizes. */
		request->buildGeometryInfo.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
		request->buildGeometryInfo.pNext = nullptr;
		request->buildGeometryInfo.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
		request->buildGeometryInfo.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
		request->buildGeometryInfo.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
		request->buildGeometryInfo.geometryCount = 1;
		request->buildGeometryInfo.pGeometries = &request->asGeometry;

		VkAccelerationStructureBuildSizesInfoKHR buildSizesInfo{};
		buildSizesInfo.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;

		m_fpGetBuildSizes(deviceHandle, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &request->buildGeometryInfo, &primitiveCount, &buildSizesInfo);

		/* 5. Create the acceleration structure. */
		request->tlas = std::make_unique< AccelerationStructure >(m_device, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR, buildSizesInfo.accelerationStructureSize);

		if ( !request->tlas->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create TLAS (" << buildSizesInfo.accelerationStructureSize << " bytes) !";

			return nullptr;
		}

		/* 6. Create per-request scratch buffer (owned by the request to survive until GPU is done). */
		constexpr VkDeviceSize ScratchAlignment = 256;
		const auto scratchAllocSize = buildSizesInfo.buildScratchSize + ScratchAlignment;

		auto scratchBuffer = std::make_unique< Buffer >(m_device, 0, scratchAllocSize, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, false);
		scratchBuffer->setMemoryFamily(MemoryFamily::RayTracing, ClassId);

		if ( !scratchBuffer->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create TLAS scratch buffer !");

			return nullptr;
		}

		VkBufferDeviceAddressInfo scratchAddressInfo{};
		scratchAddressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
		scratchAddressInfo.buffer = scratchBuffer->handle();
		const auto scratchAddress = m_fpGetBufferDeviceAddress(deviceHandle, &scratchAddressInfo);
		const auto alignedScratchAddress = (scratchAddress + ScratchAlignment - 1) & ~(ScratchAlignment - 1);

		request->scratchBuffer = std::move(scratchBuffer);

		/* 7. Fill build info with the created AS and scratch buffer. */
		request->buildGeometryInfo.dstAccelerationStructure = request->tlas->handle();
		request->buildGeometryInfo.scratchData.deviceAddress = alignedScratchAddress;

		request->buildRangeInfo.primitiveCount = primitiveCount;
		request->buildRangeInfo.primitiveOffset = 0;
		request->buildRangeInfo.firstVertex = 0;
		request->buildRangeInfo.transformOffset = 0;

		return request;
	}

	void
	AccelerationStructureBuilder::recordTLASBuild (VkCommandBuffer cmdBuf, TLASBuildRequest & request) noexcept
	{
		const auto * pBuildRangeInfo = &request.buildRangeInfo;

		m_fpCmdBuild(cmdBuf, 1, &request.buildGeometryInfo, &pBuildRangeInfo);

		/* Memory barrier: ensure the TLAS build completes before fragment shaders read it.
		 * NOTE: The engine uses ray queries (GL_EXT_ray_query) in fragment/compute shaders,
		 * NOT dedicated ray tracing pipelines. The correct dst stage is FRAGMENT_SHADER,
		 * not RAY_TRACING_SHADER (which requires VK_KHR_ray_tracing_pipeline). */
		VkMemoryBarrier memoryBarrier{};
		memoryBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
		memoryBarrier.srcAccessMask = VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;
		memoryBarrier.dstAccessMask = VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR | VK_ACCESS_SHADER_READ_BIT;

		vkCmdPipelineBarrier(
			cmdBuf,
			VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
			0,
			1, &memoryBarrier,
			0, nullptr,
			0, nullptr
		);
	}

	template< typename function_t >
	bool
	AccelerationStructureBuilder::submitOneShot (function_t && recordCommands) noexcept EMEN_REQUIRES(m_buildAccess)
	{
		/* 1. Reset and begin command buffer. */
		if ( !(*m_commandBuffer).reset() )
		{
			return false;
		}

		if ( !m_commandBuffer->begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT) )
		{
			return false;
		}

		/* 2. Record commands. Bracket them with GPU checkpoints so a DEVICE_LOST during an
		 * acceleration-structure build is pinpointed to this region (VK_NV_device_diagnostic_checkpoints). */
		m_device->setCheckpoint(m_commandBuffer->handle(), "AS-build:begin");
		std::forward< function_t >(recordCommands)(m_commandBuffer->handle());
		m_device->setCheckpoint(m_commandBuffer->handle(), "AS-build:end");

		/* 3. End recording. */
		if ( !m_commandBuffer->end() )
		{
			return false;
		}

		/* 4. Submit to graphics queue. */
		auto * queue = m_device->getGraphicsQueue(QueuePriority::High);

		if ( queue == nullptr )
		{
			Tracer::error(ClassId, "No graphics queue available for AS build !");

			return false;
		}

		if ( !(*m_fence).reset() )
		{
			return false;
		}

		/* NOTE: The build reads uploaded vertex / index buffers: it waits for the uploads on the GPU
		 * (Device::uploadFrontier()). The host wait on the transfer queues above does not cover an ownership acquire
		 * submitted on another queue of the graphics family, nor makes the copies visible to this queue. */
		const auto uploads = m_device->uploadFrontier();

		SynchInfo synchInfo;
		synchInfo.withFence(m_fence->handle()).waitsFor({uploads.data(), uploads.size()});

		if ( !queue->submit(*m_commandBuffer, synchInfo) )
		{
			Tracer::error(ClassId, "Queue submit failed !");

			return false;
		}

		/* 5. Wait for completion. */
		if ( !m_fence->wait() )
		{
			/* This is the FIRST detection of the device loss (the sticky flag silences all
			 * subsequent build attempts). Report it once, loudly — this is THE fault to investigate;
			 * the GPU faulted on a prior submission (look just above this line for the cause). */
			Tracer::error(ClassId, "DEVICE LOST detected on acceleration-structure build fence wait — ray tracing is now disabled for this session. Look at the messages just BEFORE this one for the faulting command.");

			m_deviceLost = true;

			/* Try to wait for the device to idle to release the pending
			 * command buffer, preventing cascade errors on subsequent
			 * reset attempts. */
			m_device->waitIdle("AccelerationStructureBuilder::submitOneShot - recovery");

			return false;
		}

		return true;
	}

	VkDeviceAddress
	AccelerationStructureBuilder::getBufferDeviceAddress (VkBuffer buffer) const noexcept
	{
		if ( m_fpGetBufferDeviceAddress == nullptr || buffer == VK_NULL_HANDLE )
		{
			return 0;
		}

		VkBufferDeviceAddressInfo addressInfo{};
		addressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
		addressInfo.buffer = buffer;

		return m_fpGetBufferDeviceAddress(m_device->handle(), &addressInfo);
	}
}
