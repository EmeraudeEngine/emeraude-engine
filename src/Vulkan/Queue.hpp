/*
 * src/Vulkan/Queue.hpp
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
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "AbstractObject.hpp"

/* Local inclusions for usages. */
#include "PendingSubmissions.hpp" // IWYU pragma: keep (complete type: std::span< const SubmissionPoint > requires its element type complete, [span.overview])
#include "Tracer.hpp"

namespace EmEn::Vulkan
{
	class Device;
	class CommandBuffer;
	enum class SwapChainStatus : uint8_t;
}

namespace EmEn::Vulkan
{
	/**
	 * @brief Structure for synchronization parameters for a queue submission.
	 */
	struct EMEN_API SynchInfo
	{
		/**
		 * @brief Adds a wait info structure for semaphores.
		 * @param semaphores A list of semaphore handles.
		 * @param stages A list of flag mask for stages to wait.
		 * @return SynchInfo &
		 */
		SynchInfo &
		waits (std::span< const VkSemaphore > semaphores, std::span< const VkPipelineStageFlags > stages)
		{
			waitSemaphores = semaphores;
			waitStages = stages;

			return *this;
		}

		/**
		 * @brief Adds a signal info structure for semaphores.
		 * @param semaphores A list of semaphore handles.
		 * @return SynchInfo &
		 */
		SynchInfo &
		signals (std::span< const VkSemaphore > semaphores)
		{
			signalSemaphores = semaphores;

			return *this;
		}

		/**
		 * @brief Adds a fence to signal.
		 * @param fenceHandle A fence handle.
		 * @return SynchInfo &
		 */
		SynchInfo &
		withFence (VkFence fenceHandle)
		{
			fence = fenceHandle;

			return *this;
		}

		/**
		 * @brief Makes the submission wait, on the GPU, for completion points of queue timelines.
		 * @note The whole batch waits (VK_PIPELINE_STAGE_ALL_COMMANDS_BIT): a point is a write the batch may read or
		 * overwrite (an upload, Device::uploadFrontier(); an earlier write of the same object). The wait is also a
		 * memory dependency, so the writes are VISIBLE to the batch, whatever queue made them — a point on the
		 * submitting queue itself included (an earlier submission). No CPU wait: the GPU resolves an already reached
		 * value at once. Every point must come from SynchInfo::tracksCompletion() (a queue with a timeline).
		 * @param points A list of completion points.
		 * @return SynchInfo &
		 */
		SynchInfo &
		waitsFor (std::span< const SubmissionPoint > points)
		{
			waitPoints = points;

			return *this;
		}

		/**
		 * @brief Asks the submission to also signal the queue's timeline semaphore, and to report the value.
		 * @note The value is the submission's completion point on this queue: Queue::isReached(value) turns
		 * true once every command submitted up to it has completed. A resource written by the submission
		 * records it (Vulkan::PendingSubmissions) so its destruction waits for it.
		 * @param signalledValue A writable reference receiving the timeline value, 0 if the submission failed.
		 * @return SynchInfo &
		 */
		SynchInfo &
		tracksCompletion (uint64_t & signalledValue)
		{
			timelineValue = &signalledValue;

			return *this;
		}

		std::span< const VkSemaphore > waitSemaphores;
		std::span< const VkPipelineStageFlags > waitStages;
		std::span< const VkSemaphore > signalSemaphores;
		std::span< const SubmissionPoint > waitPoints;
		VkFence fence{VK_NULL_HANDLE};
		uint64_t * timelineValue{nullptr};
	};

	/**
	 * @brief Defines a device working queue.
	 * @extends EmEn::Vulkan::AbstractObject A queue is directly created by the device, so a simple object is perfect.
	 */
	class EMEN_LEAN_API Queue final : public AbstractObject
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"VulkanQueue"};

			/** @brief The signal-semaphore capacity of a tracked submission, the queue timeline included. */
			static constexpr size_t MaxTrackedSignalSemaphores{8};

			/** @brief The wait capacity of a submission with completion points: binary semaphores plus one timeline per
			 * queue of the device (Device holds at most 32 queues). */
			static constexpr size_t MaxWaitSemaphores{48};

			static inline std::atomic_int s_queueInstanceCounter{0};

			/**
			 * @brief Constructs a device queue.
			 * @note The device OWNS its queues (Device::m_queues) and destroys them before its handle, so the queue
			 * keeps a non-owning reference: a shared pointer back to the owner was an ownership cycle that kept a
			 * device whose creation failed alive forever, its VkDevice never destroyed (Ave Robustus II).
			 * @param device A reference to the owning device, which outlives the queue.
			 * @param queue The handle of the queue.
			 * @param familyQueueIndex Set which family queue is used to create this queue.
			 */
			Queue (Device & device, VkQueue queue, uint32_t familyQueueIndex) noexcept
				: m_device{device},
				m_handle{queue},
				m_familyQueueIndex{familyQueueIndex}
			{
				const int count = ++s_queueInstanceCounter;

				TraceDebug{ClassId} << "New Queue created! Handle: " << static_cast< void * >(m_handle) << ". Instance count: " << count;

				this->setCreated();
			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			Queue (const Queue & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			Queue (Queue && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 */
			Queue & operator= (const Queue & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 */
			Queue & operator= (Queue && copy) noexcept = delete;

			/**
			 * @brief Destructs the device queue.
			 */
			~Queue () override
			{
				this->destroyTimeline();

				this->setDestroyed();
			}

			/**
			 * @brief Creates the timeline semaphore that numbers the tracked submissions of this queue.
			 * @note Called once by the device after the queue is retrieved. Timeline semaphores are core in
			 * Vulkan 1.2 and the device requires the feature. Without it, a tracked submission is refused.
			 * @return bool
			 */
			[[nodiscard]]
			bool createTimeline () noexcept;

			/**
			 * @brief Returns whether the queue owns its timeline semaphore.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasTimeline () const noexcept
			{
				return m_timeline != VK_NULL_HANDLE;
			}

			/**
			 * @brief Returns whether every submission tracked up to a timeline value has completed.
			 * @note A value of 0 (nothing tracked) is always reached. A failed counter read answers false: the
			 * caller keeps waiting rather than destroying something the GPU may still use.
			 * @param value A value received from SynchInfo::tracksCompletion().
			 * @return bool
			 */
			[[nodiscard]]
			bool isReached (uint64_t value) const noexcept;

			/**
			 * @brief Returns the queue's timeline semaphore, the one SynchInfo::waitsFor() waits on.
			 * @return VkSemaphore VK_NULL_HANDLE when the queue has none.
			 */
			[[nodiscard]]
			VkSemaphore
			timelineHandle () const noexcept
			{
				return m_timeline;
			}

			/**
			 * @brief Blocks until every submission tracked up to a timeline value has completed.
			 * @param value A value received from SynchInfo::tracksCompletion().
			 * @param timeoutNanoseconds The maximum wait.
			 * @return bool False on a timeout or an error (a lost device).
			 */
			[[nodiscard]]
			bool waitUntilReached (uint64_t value, uint64_t timeoutNanoseconds) const noexcept;

			/**
			 * @brief Returns this queue uses the queue family index of the physical device.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			familyQueueIndex () const noexcept
			{
				return m_familyQueueIndex;
			}

			/**
			 * @brief Returns the queue handle.
			 * @note Provided for interop with external libraries (e.g. ImGUI) that require
			 * a raw VkQueue. Engine code must go through submit()/present() instead.
			 * @return VkQueue
			 */
			[[nodiscard]]
			VkQueue
			handle () const noexcept
			{
				return m_handle;
			}

			/**
			 * @brief Submits a command buffer to the queue.
			 * @param commandBuffer A reference to a command buffer smart pointer.
			 * @return bool
			 */
			[[nodiscard]]
			bool submit (const CommandBuffer & commandBuffer) const noexcept;

			/**
			 * @brief Submits a command buffer to the queue with synchronization info.
			 * @param commandBuffer A reference to a command buffer smart pointer.
			 * @param synchInfo A reference to a syncInfo.
			 * @return bool
			 */
			[[nodiscard]]
			bool submit (const CommandBuffer & commandBuffer, const SynchInfo & synchInfo) const noexcept;

			/**
			 * @brief Submits synchronization only, without any command buffer.
			 * @note This is the engine contract for draining pending semaphore signals: a
			 * binary semaphore that was signaled (by vkAcquireNextImageKHR() or by an earlier
			 * submission) MUST be waited on exactly once. When a frame is abandoned after
			 * those signals happened, this empty batch consumes them and optionally signals
			 * the frame fence, so the synchronization state stays consistent instead of
			 * leaking a signaled semaphore into the next frame.
			 * @param synchInfo A reference to a syncInfo.
			 * @return bool
			 */
			[[nodiscard]]
			bool submit (const SynchInfo & synchInfo) const noexcept;

			/**
			 * @brief Submits a present info structure.
			 * @param presentInfo A pointer to a presentInfo structure.
			 * @param swapChainStatus A writable reference to the atomic swap-chain status.
			 * @return bool
			 */
			bool present (const VkPresentInfoKHR * presentInfo, std::atomic<SwapChainStatus> & swapChainStatus) const noexcept;

			/**
			 * @brief Waits for the queue to complete work.
			 * @note Don't use this method of synchronization.
			 */
			[[nodiscard]]
			bool waitIdle () const noexcept;

		private:

			/**
			 * @brief Destroys the timeline semaphore.
			 */
			void destroyTimeline () noexcept;

			Device & m_device;
			VkQueue m_handle;
			VkSemaphore m_timeline{VK_NULL_HANDLE};
			/* NOTE: Written under the device lock that also serializes vkQueueSubmit(), so the values reach
			 * the queue in increasing order — the timeline's own validity rule. */
			mutable uint64_t m_lastTimelineValue{0};
			uint32_t m_familyQueueIndex;
	};
}
