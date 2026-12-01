/*
 * src/Vulkan/Device.hpp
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
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

/* Third-party forward declarations (the VMA implementation header is only
 * needed by the few .cpp files that call vma* functions — VmaAllocator is
 * an opaque handle, identical to VMA's own VK_DEFINE_HANDLE definition). */
using VmaAllocator = struct VmaAllocator_T *;

/* Third-party inclusions. */
#include "volk.h"
/* NOTE: The forward typedef above stands for VMA's header (an opaque handle). */
// IWYU pragma: no_include <vk_mem_alloc.h>

/* Local inclusions for inheritances. */
#include "AbstractObject.hpp"
#include "NameableTrait.hpp"

/* Local inclusions for usages. */
#include "DeviceQueueConfiguration.hpp"
#include "MemoryFamily.hpp"
#include "Mutex.hpp"
#include "PendingSubmissions.hpp"
#include "PhysicalDevice.hpp"
#include "StaticVector.hpp"
#include "ThreadSafety.hpp"
#include "Types.hpp"
#include "Vulkan/Queue.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class Instance;
	class DeviceRequirements;
	class DeferredDestructor;
}

namespace EmEn::Vulkan
{
	/**
	 * @brief Defines a logical device from a physical device.
	 * @extends EmEn::Vulkan::AbstractObject This is the device, so a simple object is ok.
	 * @extends EmEn::Base::NameableTrait To set a name on a device.
	 */
	class EMEN_LEAN_API Device final : public std::enable_shared_from_this< Device >, public AbstractObject, public Base::NameableTrait
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"VulkanDevice"};

			/** @brief The wait granted by destroyAfter() without a renderer: far above any upload, below a hung device. */
			static constexpr uint64_t DestroyAfterTimeoutNanoseconds{10'000'000'000ULL};

			/**
			 * @brief Constructs a device.
			 * @param instance A reference to the Vulkan instance.
			 * @param deviceName A string [std::move].
			 * @param physicalDevice A reference to a physical device smart pointer.
			 * @param showInformation Enable the device information in the terminal.
			 */
			Device (const Instance & instance, std::string deviceName, const std::shared_ptr< PhysicalDevice > & physicalDevice, bool showInformation) noexcept
				: NameableTrait{std::move(deviceName)},
				m_instance{instance},
				m_physicalDevice{physicalDevice},
				m_showInformation{showInformation}
			{

			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			Device (const Device & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			Device (Device && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 */
			Device & operator= (const Device & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 */
			Device & operator= (Device && copy) noexcept = delete;

			/**
			 * @brief Destructs the device.
			 */
			~Device () override
			{
				this->destroy();
			}

			/**
			 * @brief Creates a device.
			 * @param requirements A reference to a device requirement.
			 * @param extensions A reference to a vector of extensions.
			 * @param useVMA Use Vulkan Memory Allocator.
			 * @return bool
			 */
			[[nodiscard]]
			bool create (DeviceRequirements & requirements, const std::vector< const char * > & extensions, bool useVMA) noexcept;

			/**
			 * @brief Destroys the device.
			 */
			void destroy () noexcept;

			/**
			 * @brief Returns the physical device smart pointer.
			 * @return std::shared_ptr< PhysicalDevice >
			 */
			[[nodiscard]]
			std::shared_ptr< PhysicalDevice >
			physicalDevice () const noexcept
			{
				return m_physicalDevice;
			}

			/**
			 * @brief Returns the pipeline cache the driver may reuse across pipeline creations.
			 * @note VK_NULL_HANDLE when the feature is disabled or the cache failed to be created,
			 * which every vkCreate*Pipelines call accepts as "no cache".
			 * @note The PUBLISHED cache: the live (empty at start) cache until a restore published the
			 * restored one (restorePipelineCache(), possibly from another thread). An acquire load,
			 * paired with the release store of the publication. A caller reads it ONCE per
			 * vkCreate*Pipelines call and never keeps it across calls; a handle read just before a
			 * publication stays valid: both caches live until destroy().
			 * @warning The returned object is INTERNALLY synchronized by the specification: it may
			 * be handed to concurrent vkCreate*Pipelines calls without external locking.
			 * @return VkPipelineCache
			 */
			[[nodiscard]]
			VkPipelineCache
			pipelineCache () const noexcept
			{
				return m_pipelineCache.load(std::memory_order_acquire);
			}

			/**
			 * @brief Creates the LIVE pipeline cache, empty, and publishes it.
			 * @note Cheap (no driver compile): the cache every pipeline uses until a restore publishes its
			 * own. Called once, before any pipeline is created.
			 * @return bool False when the driver refused it (traced): pipelines are then created without a cache.
			 */
			[[nodiscard]]
			bool createPipelineCache () noexcept;

			/**
			 * @brief Creates the RESTORED pipeline cache from a saved blob and publishes it.
			 * @note Any thread, once: the driver may compile the whole blob inside this call (MoltenVK on a
			 * cold Metal cache: 114 s for 40.7 MB on an M6), which is why Graphics::Renderer runs it on a
			 * worker. Pipelines created meanwhile use the live cache; getPipelineCacheData() merges both.
			 * @warning The caller MUST have validated the blob first (see Graphics::Renderer): the
			 * specification's "incompatible data is ignored" promise is gated by valid-usage rules
			 * that make corrupt, truncated or foreign bytes UNDEFINED BEHAVIOUR — real drivers
			 * crash inside vkCreatePipelineCache on such input.
			 * @pre The call has returned before destroy() (the caller joins its thread first): a
			 * destruction during the call is a contract fault, traced and aborted.
			 * @param blob The validated blob.
			 * @return bool False when the driver refused it or a restore already ran (traced): the live cache stays published.
			 */
			[[nodiscard]]
			bool restorePipelineCache (std::span< const uint8_t > blob) noexcept;

			/**
			 * @brief Returns whether restorePipelineCache() is running (on any thread).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			pipelineCacheRestoreInFlight () const noexcept
			{
				return m_pipelineCacheRestoreInFlight.load(std::memory_order_acquire);
			}

			/**
			 * @brief Retrieves the driver-side pipeline cache content, ready to be persisted.
			 * @note With a restored cache, its content and the live cache's (the pipelines compiled
			 * before the restore ended) are MERGED into a temporary cache this call creates and
			 * destroys: vkMergePipelineCaches needs its destination externally synchronized, and only
			 * this call knows it, so a pipeline created meanwhile on another thread is no hazard.
			 * @note Uses the two-call idiom and zeroes the destination first: drivers are known to
			 * leave the padding uninitialized, which both breaks hash stability and leaks process
			 * memory into the file.
			 * @pre No restore in flight (the caller joined it).
			 * @param data A reference to the destination byte vector.
			 * @return bool
			 */
			[[nodiscard]]
			bool getPipelineCacheData (std::vector< uint8_t > & data) const noexcept;

			/**
			 * @brief Returns the device handle.
			 * @return VkDevice
			 */
			[[nodiscard]]
			VkDevice
			handle () const noexcept
			{
				return m_deviceHandle;
			}

			/**
			 * @brief Returns whether the memory allocator is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			useMemoryAllocator () const noexcept
			{
				return m_useMemoryAllocator;
			}

			/**
			 * @brief Returns a human-readable summary of the GPU memory the allocator holds.
			 *
			 * @note Reports what VMA has RESERVED from the driver (block bytes) alongside what is
			 * actually in use (allocation bytes). The gap between the two is the suballocator's
			 * slack, and it is the number that matters when many small buffers are created: a
			 * thousand tiny allocations can reserve orders of magnitude more than they hold.
			 *
			 * @note Without this, "the process eats memory" cannot be told from "the GPU
			 * allocator eats memory", and the search starts in the wrong place — which is exactly
			 * what happened while chasing a 26 MB-per-instance-object cost.
			 *
			 * @return std::string
			 */
			[[nodiscard]]
			std::string memoryStatisticsString () const noexcept;

			/** @brief One memory heap: its budget (VK_EXT_memory_budget through VMA) and what this process holds. */
			struct MemoryHeapBudget
			{
				uint32_t heapIndex{0};
				/** @brief What the process may use before the driver starts paging or failing (an estimate). */
				uint64_t budget{0};
				/** @brief What the process uses on that heap, all allocators included (an estimate). */
				uint64_t usage{0};
				/** @brief What VMA's allocations hold on it. */
				uint64_t allocationBytes{0};
				/** @brief What VMA reserved from the driver on it (its blocks). */
				uint64_t blockBytes{0};
				/** @brief The heap's size. */
				uint64_t size{0};
				bool deviceLocal{false};
			};

			/**
			 * @brief Returns the budget and usage of every memory heap.
			 * @note Without VK_EXT_memory_budget, VMA estimates the budget as 80 % of the heap size.
			 * @return std::vector< MemoryHeapBudget > Empty without an allocator.
			 */
			[[nodiscard]]
			std::vector< MemoryHeapBudget > memoryBudgets () const noexcept;

			/**
			 * @brief Returns VMA's detailed statistics as JSON: every block and every allocation (type, size,
			 * usage flags, name when one was set), per memory type.
			 * @note Megabytes on a large scene; built on demand only (a console report), never per frame.
			 * @return std::string Empty without an allocator.
			 */
			[[nodiscard]]
			std::string memoryDetailedStatisticsJSON () const noexcept;

			/**
			 * @brief Returns the heap index of a memory type.
			 * @param memoryTypeIndex The memory type index.
			 * @return std::optional< uint32_t > Nothing for an out-of-range index or without an allocator.
			 */
			[[nodiscard]]
			std::optional< uint32_t > memoryTypeHeapIndex (uint32_t memoryTypeIndex) const noexcept;

			/**
			 * @brief Returns the memory allocator handle.
			 * @return VmaAllocator
			 */
			[[nodiscard]]
			VmaAllocator
			memoryAllocatorHandle () const noexcept
			{
				return m_memoryAllocatorHandle;
			}

			/**
			 * @brief Returns the movement of GPU memory per family (allocations, frees, uploads since start).
			 * @note Thread-safe (relaxed atomic counters). Buffers and images count themselves into it at their real
			 * creation and destruction, the transfers at each staging copy.
			 * @return MemoryLedger &
			 */
			[[nodiscard]]
			MemoryLedger &
			memoryLedger () noexcept
			{
				return m_memoryLedger;
			}

			/**
			 * @brief Returns the movement of GPU memory per family.
			 * @return const MemoryLedger &
			 */
			[[nodiscard]]
			const MemoryLedger &
			memoryLedger () const noexcept
			{
				return m_memoryLedger;
			}

			/**
			 * @brief Returns whether the device has only one family queue for all.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasBasicSupport () const noexcept
			{
				return m_basicSupport;
			}

			/**
			 * @brief Returns whether ray tracing extensions are enabled on this device.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			rayTracingEnabled () const noexcept
			{
				return m_rayTracingEnabled;
			}

			/**
			 * @brief Returns whether the samplerAnisotropy feature is enabled (the scene renderer's targets; a sampler may
			 * use anisotropic filtering only then).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			samplerAnisotropyEnabled () const noexcept
			{
				return m_samplerAnisotropyEnabled;
			}

			/**
			 * @brief Returns the device's effective Vulkan API version: the application's target (the instance's
			 * apiVersion) clamped to what the device reports, major.minor only. No functionality above it is used.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			apiVersion () const noexcept
			{
				return m_apiVersion;
			}

			/**
			 * @brief Returns whether the Vulkan 1.2 `hostQueryReset` feature is enabled (vkResetQueryPool from the host).
			 * @note OPTIONAL: the GPU profiler times the side submissions (shadow maps, render-to-textures) with it.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hostQueryResetEnabled () const noexcept
			{
				return m_hostQueryResetEnabled;
			}

			/**
			 * @brief Returns whether the Vulkan 1.0 `geometryShader` feature is enabled (the geometry stage).
			 * @note OPTIONAL: requested when the device advertises it (never on MoltenVK). The TBN space display needs it.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			geometryShaderEnabled () const noexcept
			{
				return m_geometryShaderEnabled;
			}

			/**
			 * @brief Registers the renderer's deferred-destruction queue (nullptr unregisters it).
			 * @note Destroying a GPU object still written by a pending upload goes through it
			 * (destroyAfter()). The renderer unregisters it BEFORE flushing it at its termination.
			 * @param deferredDestructor A pointer to the queue, owned by the renderer, or nullptr.
			 */
			void setDeferredDestructor (DeferredDestructor * deferredDestructor) noexcept;

			/**
			 * @brief Runs a destruction once the GPU has completed every submission that still uses the object.
			 * @note THE path of a Vulkan object released while an upload writes it (VUID-vkDestroyBuffer-buffer-00922,
			 * VUID-vkDestroyImage-image-01000): with a registered deferred destructor, the destruction is retired
			 * there (frames-in-flight delay AND the points reached); without one (no renderer, its termination), the
			 * calling thread waits for the points, then destroys.
			 * @param points The completion points not reached yet (PendingSubmissions::takeUnreached()).
			 * @param destruction The destruction, owning the handles it destroys.
			 */
			void destroyAfter (const PendingSubmissions::Points & points, std::function< void () > destruction) noexcept;

			/**
			 * @brief Returns whether VK_EXT_mesh_shader is enabled on this device (task and mesh stages).
			 * @note OPTIONAL, like the geometry stage: enabled when the device advertises it (never on
			 * MoltenVK, 2026-09-22). A consumer keeps its classic vertex path when this is false.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			meshShadersEnabled () const noexcept
			{
				return m_meshShadersEnabled;
			}

			/**
			 * @brief Returns TASK | MESH when mesh shaders are enabled, 0 otherwise: what a descriptor-set layout read by
			 * a mesh-shading program ORs into its stage flags.
			 * @note A layout may only name the task and mesh stages on a device that enabled them, so the flags are
			 * conditional; shared layouts (view, instance transforms, lights, materials) take them unconditionally
			 * otherwise, which costs nothing on the vertex path.
			 * @return VkShaderStageFlags
			 */
			[[nodiscard]]
			VkShaderStageFlags
			meshShadingStages () const noexcept
			{
				return m_meshShadersEnabled ? VK_SHADER_STAGE_TASK_BIT_EXT | VK_SHADER_STAGE_MESH_BIT_EXT : static_cast< VkShaderStageFlags >(0);
			}

			/**
			 * @brief Returns vkCmdDrawMeshTasksEXT, or null when mesh shaders are not enabled.
			 * @return PFN_vkCmdDrawMeshTasksEXT
			 */
			[[nodiscard]]
			PFN_vkCmdDrawMeshTasksEXT
			cmdDrawMeshTasks () const noexcept
			{
				return m_fpCmdDrawMeshTasks;
			}

			/**
			 * @brief Returns vkCmdDrawMeshTasksIndirectEXT, or null when mesh shaders are not enabled.
			 * @return PFN_vkCmdDrawMeshTasksIndirectEXT
			 */
			[[nodiscard]]
			PFN_vkCmdDrawMeshTasksIndirectEXT
			cmdDrawMeshTasksIndirect () const noexcept
			{
				return m_fpCmdDrawMeshTasksIndirect;
			}

			/**
			 * @brief Returns vkCmdDrawMeshTasksIndirectCountEXT, or null when mesh shaders are not enabled.
			 * @return PFN_vkCmdDrawMeshTasksIndirectCountEXT
			 */
			[[nodiscard]]
			PFN_vkCmdDrawMeshTasksIndirectCountEXT
			cmdDrawMeshTasksIndirectCount () const noexcept
			{
				return m_fpCmdDrawMeshTasksIndirectCount;
			}

			/**
			 * @brief Returns whether Vulkan Video H.265 hardware encode is available on this device.
			 * @note True when VK_KHR_video_queue + VK_KHR_video_encode_queue + VK_KHR_video_encode_h265
			 * are enabled AND a VIDEO_ENCODE queue family was configured. The RushMaker uses the
			 * hardware path when true, the software VP9 fallback otherwise.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			videoEncodeH265Enabled () const noexcept
			{
				return m_videoEncodeH265Enabled;
			}

			/**
			 * @brief Returns the queue family index for video-encode queues.
			 * @warning Be sure of calling Device::videoEncodeH265Enabled() before trusting the index.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			getVideoEncodeFamilyIndex () const noexcept
			{
				return m_videoEncodeQueueConfiguration.queueFamilyIndex();
			}

			/**
			 * @brief Returns a video-encode queue.
			 * @warning This may return a nullptr!
			 * @param priority The priority of the queue.
			 * @return Queue *
			 */
			[[nodiscard]]
			Queue *
			getVideoEncodeQueue (QueuePriority priority) const noexcept
			{
				if ( !m_videoEncodeQueueConfiguration.enabled() )
				{
					return nullptr;
				}

				return m_videoEncodeQueueConfiguration.queue(priority);
			}

			/**
			 * @brief Returns whether the Win32 external-memory import extension (VK_KHR_external_memory_win32) is enabled on this device.
			 * @note Used by the zero-copy CEF accelerated-paint path to import D3D11 shared textures as Vulkan images. Always false outside Windows.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			externalMemoryWin32Enabled () const noexcept
			{
				return m_externalMemoryWin32Enabled;
			}

			/**
			 * @brief Returns whether VK_EXT_metal_objects is enabled on this device (macOS IOSurface import, see Image::importFromIOSurface()).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			metalObjectsEnabled () const noexcept
			{
				return m_metalObjectsEnabled;
			}

			/**
			 * @brief Returns whether the device has been set up for graphics.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasGraphicsQueues () const noexcept
			{
				return m_graphicsQueueConfiguration.enabled();
			}

			/**
			 * @brief Returns the queue family index for graphics queues.
			 * @note This may return the same family queue index from another configuration.
			 * @warning Be sure of calling Device::hasGraphicsQueues() before trusting the index.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			getGraphicsFamilyIndex () const noexcept
			{
				return m_graphicsQueueConfiguration.queueFamilyIndex();
			}

			/**
			 * @brief Returns a graphics queue.
			 * @note This may return the same queue as another configuration.
			 * @warning This may return a nullptr!
			 * @param priority The priority of the queue.
			 * @return Queue *
			 */
			[[nodiscard]]
			Queue *
			getGraphicsQueue (QueuePriority priority) const noexcept
			{
				if ( !m_graphicsQueueConfiguration.enabled() )
				{
					return nullptr;
				}

				return m_graphicsQueueConfiguration.queue(priority);
			}

			/**
			 * @brief Returns whether the device has been set up for compute queues.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasComputeQueues () const noexcept
			{
				return m_computeQueueConfiguration.enabled();
			}

			/**
			 * @brief Returns the queue family index for compute queues.
			 * @note This may return the same family queue index from another configuration.
			 * @warning Be sure of calling Device::hasComputeQueues() before trusting the index.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			getComputeFamilyIndex () const noexcept
			{
				return m_computeQueueConfiguration.queueFamilyIndex();
			}

			/**
			 * @brief Returns a compute queue.
			 * @note This may return the same queue as another configuration.
			 * @warning This may return a nullptr!
			 * @param priority The priority of the queue.
			 * @return Queue *
			 */
			[[nodiscard]]
			Queue *
			getComputeQueue (QueuePriority priority) const noexcept
			{
				if ( !m_computeQueueConfiguration.enabled() )
				{
					return nullptr;
				}

				return m_computeQueueConfiguration.queue(priority);
			}

			/**
			 * @brief Returns whether the device has been set up for transfer-only queues.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasTransferQueues () const noexcept
			{
				return m_transferQueueConfiguration.enabled();
			}

			/**
			 * @brief Returns the transfer-only queue family index.
			 * @note This may return the same family queue index from another configuration.
			 * @warning Be sure of calling Device::hasTransferQueues() before trusting the index.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			getTransferFamilyIndex () const noexcept
			{
				return m_transferQueueConfiguration.queueFamilyIndex();
			}

			/**
			 * @brief Returns a transfer-only queue.
			 * @note This may return the same queue as another configuration.
			 * @warning This may return a nullptr!
			 * @param priority The priority of the queue.
			 * @return Queue *
			 */
			[[nodiscard]]
			Queue *
			getTransferQueue (QueuePriority priority) const noexcept
			{
				if ( !m_transferQueueConfiguration.enabled() )
				{
					return nullptr;
				}

				return m_transferQueueConfiguration.queue(priority);
			}

			/**
			 * @brief Returns the transfer-only queue family index for graphics if available.
			 * @note This may return the same family queue index from the graphics configuration.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			getGraphicsTransferFamilyIndex () const noexcept
			{
				if ( !m_transferQueueConfiguration.enabled() )
				{
					return m_graphicsQueueConfiguration.queueFamilyIndex();
				}

				return m_transferQueueConfiguration.queueFamilyIndex();
			}

			/**
			 * @brief Returns a transfer-only queue for graphics if available.
			 * @note This may return a queue from the graphics configuration.
			 * @warning This may return a nullptr!
			 * @param priority The priority of the queue.
			 * @return Queue *
			 */
			[[nodiscard]]
			Queue *
			getGraphicsTransferQueue (QueuePriority priority) const noexcept
			{
				if ( !m_transferQueueConfiguration.enabled() )
				{
					return m_graphicsQueueConfiguration.queue(priority);
				}

				return m_transferQueueConfiguration.queue(priority);
			}

			/**
			 * @brief Waits every queue of the transfer configuration to be idle.
			 * @note Queues are distributed round-robin: waiting a single queue does NOT
			 * guarantee a previously submitted transfer has completed — it may sit on a
			 * sibling queue. Use this before reading freshly uploaded buffer content
			 * from another queue family (e.g. acceleration-structure builds).
			 * Falls back to the graphics configuration when there is no dedicated
			 * transfer family (transfers then run on graphics queues).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			waitTransferQueuesIdle () const noexcept
			{
				const auto & configuration = m_transferQueueConfiguration.enabled()
					? m_transferQueueConfiguration
					: m_graphicsQueueConfiguration;

				bool success = true;

				for ( auto priority : {QueuePriority::High, QueuePriority::Medium, QueuePriority::Low} )
				{
					for ( const auto * queue : configuration.queues(priority) )
					{
						if ( queue != nullptr && !queue->waitIdle() )
						{
							success = false;
						}
					}
				}

				return success;
			}

			/**
			 * @brief Returns the transfer-only queue family index for compute if available.
			 * @note This may return the same family queue index from the compute configuration.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			getComputeTransferFamilyIndex () const noexcept
			{
				if ( !m_transferQueueConfiguration.enabled() )
				{
					return m_computeQueueConfiguration.queueFamilyIndex();
				}

				return m_transferQueueConfiguration.queueFamilyIndex();
			}

			/**
			 * @brief Returns a transfer-only queue for compute if available.
			 * @note This may return a queue from the compute configuration.
			 * @warning This may return a nullptr!
			 * @param priority The priority of the queue.
			 * @return Queue *
			 */
			[[nodiscard]]
			Queue *
			getComputeTransferQueue (QueuePriority priority) const noexcept
			{
				if ( !m_transferQueueConfiguration.enabled() )
				{
					return m_computeQueueConfiguration.queue(priority);
				}

				return m_transferQueueConfiguration.queue(priority);
			}

			/**
			 * @brief Returns the family index of the device's PRIMARY role: graphics when the device has graphics queues,
			 * compute otherwise (the physics device).
			 * @note What the transfer manager and the transfer operations work on, so one code path serves a graphics and
			 * a compute-only device alike (owner decision 2026-10-11: a TransferManager takes the role of its device).
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			getPrimaryFamilyIndex () const noexcept
			{
				return m_graphicsQueueConfiguration.enabled() ? m_graphicsQueueConfiguration.queueFamilyIndex() : m_computeQueueConfiguration.queueFamilyIndex();
			}

			/**
			 * @brief Returns a queue of the device's primary role (see getPrimaryFamilyIndex()).
			 * @warning This may return a nullptr!
			 * @param priority The queue priority.
			 * @return Queue *
			 */
			[[nodiscard]]
			Queue *
			getPrimaryQueue (QueuePriority priority) const noexcept
			{
				return m_graphicsQueueConfiguration.enabled() ? this->getGraphicsQueue(priority) : this->getComputeQueue(priority);
			}

			/**
			 * @brief Returns the transfer family index of the device's primary role (the transfer-only family if any).
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			getPrimaryTransferFamilyIndex () const noexcept
			{
				return m_graphicsQueueConfiguration.enabled() ? this->getGraphicsTransferFamilyIndex() : this->getComputeTransferFamilyIndex();
			}

			/**
			 * @brief Returns a transfer queue of the device's primary role (the transfer-only family if any).
			 * @warning This may return a nullptr!
			 * @param priority The queue priority.
			 * @return Queue *
			 */
			[[nodiscard]]
			Queue *
			getPrimaryTransferQueue (QueuePriority priority) const noexcept
			{
				return m_graphicsQueueConfiguration.enabled() ? this->getGraphicsTransferQueue(priority) : this->getComputeTransferQueue(priority);
			}

			/**
			 * @brief Waits for a device to become idle.
			 * @param location A point to string.
			 */
			void waitIdle (const char * location) const noexcept;

			/**
			 * @brief Finds the suitable memory type.
			 * @param memoryTypeFilter The memory type.
			 * @param propertyFlags The access type of memory requested.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t findMemoryType (uint32_t memoryTypeFilter, VkMemoryPropertyFlags propertyFlags) const noexcept;

			/**
			 * @brief Finds a supported format from a device.
			 * @param formats A reference to a format vector.
			 * @param tiling The image tiling the format must support.
			 * @param featureFlags The format features required for the tiling.
			 * @return VkFormat
			 */
			[[nodiscard]]
			VkFormat findSupportedFormat (const std::vector< VkFormat > & formats, VkImageTiling tiling, VkFormatFeatureFlags featureFlags) const noexcept;

			/**
			 * @brief Returns the sample count to use for a desired one: the highest count that the colour AND the depth
			 * attachments support, at most the desired one (1 when none is).
			 * @param samples The number of samples desired (any value, typically from the settings).
			 * @return uint32_t A sample count, also a valid VkSampleCountFlagBits value.
			 */
			[[nodiscard]]
			uint32_t checkMultisampleCount (uint32_t samples) const noexcept;

			/**
			 * @brief Returns sample flag for Vulkan.
			 * @param samples The number of samples desired.
			 * @return VkSampleCountFlagBits
			 */
			[[nodiscard]]
			static VkSampleCountFlagBits getSampleCountFlag (uint32_t samples) noexcept;

			/**
			 * @brief Locks the access to the device (queue submissions, presentation, idle waits) for the lifetime of
			 * the returned guard.
			 * @note A guard, never a manual lock() / unlock() pair (Ave Robustus II, CP.20): the former BasicLockable
			 * interface released a mutex the thread-safety analysis could not follow (libc++ annotates std::mutex).
			 * @return std::unique_lock< std::mutex > Holds the device access until it is destroyed.
			 */
			[[nodiscard]]
			std::unique_lock< std::mutex >
			lockAccess () const noexcept
			{
				return std::unique_lock< std::mutex >{m_logicalDeviceAccess};
			}

			/**
			 * @brief Records a GPU diagnostic checkpoint into a command buffer (VK_NV_device_diagnostic_checkpoints).
			 * @note No-op when the extension is unavailable. The marker MUST point to storage that stays
			 * valid until a device-lost readback — always pass a string literal (static storage).
			 * @param commandBuffer The command buffer currently being recorded.
			 * @param marker A static string identifying the GPU command region.
			 */
			void setCheckpoint (VkCommandBuffer commandBuffer, const char * marker) const noexcept;

			/**
			 * @brief Dumps all available GPU fault diagnostics after a VK_ERROR_DEVICE_LOST.
			 * @note Best-effort and self-guarded: reports only once per device. Combines VK_EXT_device_fault
			 * (faulting GPU addresses) and VK_NV_device_diagnostic_checkpoints (last command region reached).
			 * Takes NO device lock — safe to call from within a locked submit/wait path.
			 * @note It also LATCHES the device as lost (isLost()): every observation of VK_ERROR_DEVICE_LOST calls it.
			 * @param context A short string naming the CPU call site that observed the loss.
			 */
			void dumpDeviceLostDiagnostics (const char * context) const noexcept;

			/**
			 * @brief Returns whether the device was lost (a VK_ERROR_DEVICE_LOST was observed, latched for good).
			 * @details Once lost, the queues refuse every submit, the fences every wait and reset (they return false at
			 * once, without a Vulkan call): nothing pending can complete, destroying stays legal (Vulkan spec, "Lost
			 * Device"), and the engine stops (Core::stopOnDeviceLoss()). Thread-safe.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isLost () const noexcept
			{
				return m_deviceLostReported.load(std::memory_order_acquire);
			}

			/**
			 * @brief Records an allocation refused for lack of video memory.
			 * @details It stops nothing by itself: a load whose allocation fails stays a failed load (owner decision
			 * 2026-11-10). It only names the cause when the renderer gives up its swap-chain
			 * (Graphics::Renderer::isSwapChainGivenUpForVideoMemory()). Thread-safe, no lock.
			 * @param result The result of the refused allocation: anything but VK_ERROR_OUT_OF_DEVICE_MEMORY is ignored.
			 */
			void
			noteAllocationResult (VkResult result) const noexcept
			{
				if ( result == VK_ERROR_OUT_OF_DEVICE_MEMORY )
				{
					m_lastOutOfDeviceMemory.store(std::chrono::steady_clock::now().time_since_epoch().count(), std::memory_order_relaxed);
				}
			}

			/**
			 * @brief Returns whether an allocation was refused for lack of video memory within this delay.
			 * @note Thread-safe, no lock.
			 * @param delay The delay to look back.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			outOfDeviceMemoryWithin (std::chrono::steady_clock::duration delay) const noexcept
			{
				const auto last = m_lastOutOfDeviceMemory.load(std::memory_order_relaxed);

				if ( last == 0 )
				{
					return false;
				}

				return std::chrono::steady_clock::now().time_since_epoch().count() - last <= delay.count();
			}

			/** @brief The capacity of the upload frontier: one point per queue of the device. */
			static constexpr size_t MaxQueues{32};

			/** @brief The latest upload point of every queue that received one. */
			using UploadFrontier = Base::StaticVector< SubmissionPoint, MaxQueues >;

			/**
			 * @brief Publishes the completion point of a submission that WRITES a buffer or an image (an upload, a layout
			 * transition), so that every later reader waits for it (uploadFrontier()).
			 * @details An upload returns as soon as it is SUBMITTED, on a queue picked round-robin, while the renderer
			 * reads on its own fixed queue: nothing else orders the write before the first read (a SYNC-HAZARD on a
			 * single-queue device, no execution order at all across queues). One point per queue: a queue completes in
			 * order, so its latest value covers the earlier ones. Thread-safe (any loading thread).
			 * @param queue A reference to the queue the submission went to.
			 * @param value The timeline value received from SynchInfo::tracksCompletion(). 0 is ignored.
			 */
			void publishUploadPoint (const Queue & queue, uint64_t value) noexcept;

			/**
			 * @brief Returns the latest upload point of every queue, for a submission that may read uploaded data to wait
			 * for them on the GPU (SynchInfo::waitsFor()).
			 * @note Take it AFTER recording the batch, right before submitting it: a resource found ready while recording
			 * published its point before it became ready, so the batch waits for it. A point is never dropped once
			 * reached: waiting a reached value costs the GPU nothing, and only a GPU wait makes the write VISIBLE to
			 * another queue. Thread-safe.
			 * @return UploadFrontier
			 */
			[[nodiscard]]
			UploadFrontier uploadFrontier () const noexcept;

		private:

			/**
			 * @brief Creates the Vulkan memory allocator for this device.
			 * @note The memory allocator is part of the device to follow the recommendation that says one allocator per device.
			 * @return bool
			 */
			[[nodiscard]]
			bool createMemoryAllocator () noexcept;

			/**
			 * @brief Destroys the Vulkan memory allocator for this device.
			 */
			void destroyMemoryAllocator () noexcept;

			/**
			 * @brief Adds a queue family to the createInfos list and returns the number of queues in this family.
			 * @return uint32_t
			 */
			[[nodiscard]]
			static
			uint32_t addQueueFamilyToCreateInfo (uint32_t queueFamilyIndex, const Base::StaticVector< VkQueueFamilyProperties2, PhysicalDevice::MaxQueueFamilies > & queueFamilyProperties, Base::StaticVector< VkDeviceQueueCreateInfo, 8 > & queueCreateInfos, std::map< uint32_t, Base::StaticVector< float, DeviceQueueConfiguration::MaxQueuesPerFamily > > & queuePriorities) noexcept;

			/**
			 * @brief Prepares queues for a graphics and compute device.
			 * @param requirements A reference to the device requirements.
			 * @param queueFamilyProperties A reference to the family properties.
			 * @param queueCreateInfos A writable reference to the queue creation information vector.
			 * @param queuePriorities A writable reference to a map for queue priorities.
			 * @return bool
			 */
			[[nodiscard]]
			bool searchGraphicsAndComputeQueueConfiguration (const DeviceRequirements & requirements, const Base::StaticVector< VkQueueFamilyProperties2, PhysicalDevice::MaxQueueFamilies > & queueFamilyProperties, Base::StaticVector< VkDeviceQueueCreateInfo, 8 > & queueCreateInfos, std::map< uint32_t, Base::StaticVector< float, DeviceQueueConfiguration::MaxQueuesPerFamily > > & queuePriorities) noexcept;

			/**
			 * @brief Prepares queues for a graphics device.
			 * @param requirements A reference to the device requirements.
			 * @param queueFamilyProperties A reference to the family properties.
			 * @param queueCreateInfos A writable reference to the queue creation information vector.
			 * @param queuePriorities A writable reference to a map for queue priorities.
			 * @return bool
			 */
			[[nodiscard]]
			bool searchGraphicsQueueConfiguration (const DeviceRequirements & requirements, const Base::StaticVector< VkQueueFamilyProperties2, PhysicalDevice::MaxQueueFamilies > & queueFamilyProperties, Base::StaticVector< VkDeviceQueueCreateInfo, 8 > & queueCreateInfos, std::map< uint32_t, Base::StaticVector< float, DeviceQueueConfiguration::MaxQueuesPerFamily > > & queuePriorities) noexcept;

			/**
			 * @brief Prepares queues for a compute device.
			 * @param queueFamilyProperties A reference to the family properties.
			 * @param queueCreateInfos A writable reference to the queue creation information vector.
			 * @param queuePriorities A writable reference to a map for queue priorities.
			 * @return bool
			 */
			[[nodiscard]]
			bool searchComputeQueueConfiguration (const Base::StaticVector< VkQueueFamilyProperties2, PhysicalDevice::MaxQueueFamilies > & queueFamilyProperties, Base::StaticVector< VkDeviceQueueCreateInfo, 8 > & queueCreateInfos, std::map< uint32_t, Base::StaticVector< float, DeviceQueueConfiguration::MaxQueuesPerFamily > > & queuePriorities) noexcept;

			/**
			 * @brief Prepares transfer-only queues for the device (optional).
			 * @param queueFamilyProperties A reference to the family properties.
			 * @param queueCreateInfos A writable reference to the queue creation information vector.
			 * @param queuePriorities A writable reference to a map for queue priorities.
			 * @return bool
			 */
			[[nodiscard]]
			bool searchTransferOnlyQueueConfiguration (const Base::StaticVector< VkQueueFamilyProperties2, PhysicalDevice::MaxQueueFamilies > & queueFamilyProperties, Base::StaticVector< VkDeviceQueueCreateInfo, 8 > & queueCreateInfos, std::map< uint32_t, Base::StaticVector< float, DeviceQueueConfiguration::MaxQueuesPerFamily > > & queuePriorities) noexcept;

			/**
			 * @brief Searches a queue family with video-encode capability (Vulkan Video).
			 * @note Only called when the video-encode extensions were enabled by the instance.
			 * @param queueFamilyProperties A reference to the family properties.
			 * @param queueCreateInfos A writable reference to the queue create infos.
			 * @param queuePriorities A writable reference to the queue priorities.
			 * @return bool True when a VIDEO_ENCODE queue family was configured.
			 */
			bool searchVideoEncodeQueueConfiguration (const Base::StaticVector< VkQueueFamilyProperties2, PhysicalDevice::MaxQueueFamilies > & queueFamilyProperties, Base::StaticVector< VkDeviceQueueCreateInfo, 8 > & queueCreateInfos, std::map< uint32_t, Base::StaticVector< float, DeviceQueueConfiguration::MaxQueuesPerFamily > > & queuePriorities) noexcept;

			/**
			 * @brief Creates the device with the defined and verified queues.
			 * @param requirements A reference to a device requirement.
			 * @param queueCreateInfos A reference to a list of CreateInfo for Vulkan queues.
			 * @param extensions A reference to a list of extensions to enable with the device.
			 * @return bool
			 */
			[[nodiscard]]
			bool createDevice (const DeviceRequirements & requirements, const Base::StaticVector< VkDeviceQueueCreateInfo, 8 > & queueCreateInfos, const std::vector< const char * > & extensions) noexcept;

			/**
			 * @brief Installs queues generated from the device.
			 * @param queuePriorityValues A reference to a map for the initial priorities selected.
			 * @param configuration A writable reference to the current configuration.
			 * @return bool
			 */
			[[nodiscard]]
			bool installQueues (const std::map< uint32_t, Base::StaticVector< float, DeviceQueueConfiguration::MaxQueuesPerFamily > > & queuePriorityValues, const DeviceQueueConfiguration & configuration) noexcept;

			const Instance & m_instance;
			std::shared_ptr< PhysicalDevice > m_physicalDevice;
			VkDevice m_deviceHandle{VK_NULL_HANDLE};
			VmaAllocator m_memoryAllocatorHandle{VK_NULL_HANDLE};
			MemoryLedger m_memoryLedger;
			/* NOTE: The pipeline caches use atomics only, no mutex: the live one is written once before any
			 * pipeline exists, the restored one once by the restore (any thread), and m_pipelineCache publishes
			 * one of them (release store, acquire load in pipelineCache()). Both are destroyed by destroy() only,
			 * after the restore returned (m_pipelineCacheRestoreInFlight). */
			static_assert(std::atomic< VkPipelineCache >::is_always_lock_free);
			std::atomic< VkPipelineCache > m_livePipelineCache{VK_NULL_HANDLE};
			std::atomic< VkPipelineCache > m_restoredPipelineCache{VK_NULL_HANDLE};
			std::atomic< VkPipelineCache > m_pipelineCache{VK_NULL_HANDLE};
			PFN_vkGetDeviceFaultInfoEXT m_fpGetDeviceFaultInfo{nullptr};
			/* NOTE: Set by create() before vkCreateDevice(); read only afterwards. */
			uint32_t m_apiVersion{VK_API_VERSION_1_1};
			PFN_vkGetQueueCheckpointDataNV m_fpGetQueueCheckpointData{nullptr};
			PFN_vkCmdSetCheckpointNV m_fpCmdSetCheckpoint{nullptr};
			PFN_vkCmdDrawMeshTasksEXT m_fpCmdDrawMeshTasks{nullptr};
			PFN_vkCmdDrawMeshTasksIndirectEXT m_fpCmdDrawMeshTasksIndirect{nullptr};
			PFN_vkCmdDrawMeshTasksIndirectCountEXT m_fpCmdDrawMeshTasksIndirectCount{nullptr};
			Base::StaticVector< std::unique_ptr< Queue >, 32 > m_queues;
			DeviceQueueConfiguration m_graphicsQueueConfiguration;
			DeviceQueueConfiguration m_computeQueueConfiguration;
			DeviceQueueConfiguration m_transferQueueConfiguration;
			DeviceQueueConfiguration m_videoEncodeQueueConfiguration;
			mutable std::mutex m_logicalDeviceAccess;
			DeferredDestructor * m_deferredDestructor EMEN_GUARDED_BY(m_deferredDestructorAccess){nullptr};
			Base::Mutex m_deferredDestructorAccess;
			UploadFrontier m_uploadFrontier EMEN_GUARDED_BY(m_uploadFrontierAccess);
			mutable Base::Mutex m_uploadFrontierAccess;
			/** @brief The steady-clock tick of the last allocation refused for lack of video memory (0: never). */
			mutable std::atomic< std::chrono::steady_clock::rep > m_lastOutOfDeviceMemory{0};
			mutable std::atomic_bool m_deviceLostReported{false};
			/** @brief Set for the duration of restorePipelineCache(): destroy() during it is a contract fault. */
			std::atomic_bool m_pipelineCacheRestoreInFlight{false};
			bool m_showInformation{false};
			bool m_basicSupport{false};
			bool m_videoEncodeH265Enabled{false};
			bool m_useMemoryAllocator{false};
			bool m_rayTracingEnabled{false};
			bool m_meshShadersEnabled{false};
			bool m_hostQueryResetEnabled{false};
			bool m_geometryShaderEnabled{false};
			bool m_externalMemoryWin32Enabled{false};
			bool m_metalObjectsEnabled{false};
			bool m_memoryBudgetEnabled{false};
			bool m_samplerAnisotropyEnabled{false};
			bool m_bufferDeviceAddressEnabled{false};
	};
}
