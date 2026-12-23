/*
 * src/Graphics/FrameCapture.hpp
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
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for usages. */
#include "ConditionVariable.hpp"
#include "Mutex.hpp"
#include "ThreadPool.hpp"
#include "ThreadSafety.hpp"
#include "Vulkan/Buffer.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Vulkan
	{
		class CommandBuffer;
		class Device;
		class Image;
	}
}

namespace EmEn::Graphics
{
	/**
	 * @brief Captures the PRESENTED frames, copied inside their own frame: after the last pass that writes the
	 * swap-chain image (the UI overlay included) and before the submit, while the image is still ACQUIRED.
	 * @note Owner request 2026-09-23. It replaces the former SwapChain::capture(), which downloaded an image the
	 * presentation engine owned (UNASSIGNED-non-acquired-swapchain-image-used on MoltenVK and the Windows
	 * layers). Two uses of the same mechanism:
	 *  - a SCREENSHOT: one frame, written as `<unix seconds>.png`; ⚠️ the stem is UNIQUE per process and on disk
	 *    (2026-09-24): a capture in a second already used takes the next free second — two screenshots in one
	 *    second used to collide, and the second failed to write its file;
	 *  - a TEMPORAL CAPTURE (a development tool against shimmer and temporal artefacts): N CONSECUTIVE presented
	 *    frames, written as `<unix seconds>-<n>.png` (n from 0), plus `<unix seconds>.json` with the per-frame
	 *    metadata (frame serial, CPU time, TAA jitter, camera, exposure).
	 * The copies ride the frames' own submits and fences. During a capture the render thread only RECORDS one
	 * image-to-buffer copy per frame: nothing is read on the CPU before the last frame's fence has passed (owner
	 * decision 2026-09-23), so the captured frames are the frames of a normal run. The read-back, the PNG
	 * encoding and the files happen afterwards on the thread pool.
	 * @warning With a MAILBOX present mode a presented image may be replaced before it is displayed: the capture
	 * holds every image SUBMITTED for presentation, which is what the renderer produced frame after frame.
	 */
	class EMEN_API FrameCapture final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"FrameCapture"};

			/** @brief The staging memory one capture may hold (every frame of a temporal capture is kept until its end). */
			static constexpr uint64_t MaxCaptureBytes{1024ULL * 1024ULL * 1024ULL};

			/** @brief The default frame count of a temporal capture. */
			static constexpr uint32_t DefaultTemporalFrameCount{5};

			/**
			 * @brief What the renderer knows of a frame when it records its copy.
			 */
			struct FrameMetadata
			{
				std::array< float, 16 > viewMatrix{};
				std::array< float, 3 > cameraPosition{};
				std::array< float, 2 > jitterNDC{};
				float aperture{0.0F};
				float shutterSpeed{0.0F};
				float sensitivity{0.0F};
				float exposureCompensation{0.0F};
				/* The frame's pre-exposure (scene colour = nits × E_pre) and the exposure the tone mapper displayed it
				 * with (nits -> display; 0 without a tone mapper): scene-colour pre-exposure D9. */
				float preExposure{1.0F};
				float displayExposure{0.0F};
				uint64_t rendererFrame{0};
				bool autoExposure{false};
				bool hasCamera{false};
				/* Whether a temporal discontinuity marked the frame (the large-change variants of TAA and the GI anti-lag
				 * ran): graphics doc 13-12 § 43. */
				bool temporalDiscontinuity{false};
				/* Whether the previous frame was not this one's past (a camera cut, another scene, the first frame): the
				 * temporal integrators dropped their history (FrameView::frameHistoryContinues()). */
				bool viewDiscontinuity{false};
			};

			/**
			 * @brief The outcome of a capture, handed to the waiter.
			 */
			struct Result
			{
				std::vector< std::filesystem::path > files;
				std::string error;
				bool success{false};
			};

			/**
			 * @brief Constructs the frame capture service.
			 * @note Out of line with the destructor: written when Buffer was only forward-declared here (an inline
			 * constructor made MSVC instantiate the unique_ptr's deleter, C2027); Buffer.hpp is included since 2026-11-03
			 * (include-what-you-use).
			 */
			FrameCapture () noexcept;

			/**
			 * @brief Destructs the frame capture service.
			 */
			~FrameCapture ();

			FrameCapture (const FrameCapture & copy) noexcept = delete;
			FrameCapture (FrameCapture && copy) noexcept = delete;
			FrameCapture & operator= (const FrameCapture & copy) noexcept = delete;
			FrameCapture & operator= (FrameCapture && copy) noexcept = delete;

			/** @brief The most seconds firstFreeStem() looks ahead of the clock for a free stem. */
			static constexpr int64_t StemSearchSpan{3600};

			/**
			 * @brief Returns the first FREE stem of a capture's files: the current second ("<unix seconds>"), moved
			 * forward while a file "<prefix><stem><suffix>" exists in the directory for one of the suffixes.
			 * @note The one naming rule of everything written to the captures directory (a screenshot, a temporal
			 * capture, a render target's dump): two captures in one second shared a name, and the second failed to
			 * write its file. A stem may therefore run a few seconds ahead of the clock in a burst: read the path a
			 * command answers, never rebuild it.
			 * @note Bounded: StemSearchSpan seconds ahead at most. Past it the last candidate is returned as it is,
			 * and the write refuses to overwrite (PixelFactory::FileIO::write()): an explicit failure, never a lost file.
			 * @note Thread-safe by itself (it reads the directory); two callers at once may get the same stem — the
			 * caller which needs more keeps its own "not before" (FrameCapture does, under its lock).
			 * @param directory A reference to the captures directory.
			 * @param prefix What precedes the stem in the file names; empty for a screenshot.
			 * @param suffixes What follows the stem in each file the capture writes (".png", "-layer3.pfm", ...).
			 * @param notBefore The smallest stem accepted, for a caller which already used the earlier ones. Default 0.
			 * @return int64_t
			 */
			[[nodiscard]]
			static int64_t firstFreeStem (const std::filesystem::path & directory, std::string_view prefix, std::span< const std::string_view > suffixes, int64_t notBefore = 0) noexcept;

			/**
			 * @brief Arms a capture of the next @a frameCount presented frames. Thread-safe.
			 * @note Allocates the staging buffers now, on the caller's thread, so the frames being captured pay nothing
			 * but their copy.
			 * @param device The device.
			 * @param threadPool The pool the read-back and the PNG encoding run on.
			 * @param width The swap-chain width.
			 * @param height The swap-chain height.
			 * @param frameCount The number of consecutive frames, 1 for a screenshot.
			 * @param directory The directory the files are written in.
			 * @param temporal True for a temporal capture (numbered files and a metadata JSON).
			 * @param error A reference to a string receiving the reason of a refusal.
			 * @return bool
			 */
			[[nodiscard]]
			bool arm (const std::shared_ptr< Vulkan::Device > & device, const std::shared_ptr< Base::ThreadPool > & threadPool, uint32_t width, uint32_t height, uint32_t frameCount, const std::filesystem::path & directory, bool temporal, std::string & error) noexcept;

			/**
			 * @brief Waits for the armed capture to finish, files written. Thread-safe; never call it on the render thread.
			 * @note ⚠️ On a TIMEOUT the capture is CANCELLED (2026-09-24): it stops asking for frames, the copies already
			 * on the GPU drain through their fences, and it goes back to idle without writing anything. It used to stay
			 * armed: the next request was refused ("A capture is already in progress") and its late result was
			 * published to nobody (Windows, a screenshot right after a scene switch).
			 * @param timeout The longest wait (the trigger's wait included).
			 * @param triggerFrame With a trigger: the number of frames submitted before it runs (1 to the frame count − 1).
			 * @param trigger Optional: run ONCE on the waiting thread, without the capture's lock, as soon as triggerFrame
			 * frames are submitted (a temporal capture that starts before the event it records). Not run when the
			 * capture ends, fails or times out first.
			 * @return Result
			 */
			[[nodiscard]]
			Result waitForCompletion (std::chrono::milliseconds timeout, uint32_t triggerFrame = 0, const std::function< void () > & trigger = {}) noexcept;

			/**
			 * @brief RENDER THREAD. Returns whether a capture wants the frame being recorded: one atomic load, no lock.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			wantsFrame () const noexcept
			{
				return m_wantsFrames.load(std::memory_order_acquire);
			}

			/**
			 * @brief Returns whether the armed capture still needs frames to be RENDERED: frames to copy, or the fence
			 * waits of later frames that retire the copies already submitted (a copy completes framesInFlight() frames
			 * after its own). Also true while a cancelled capture drains. One atomic load, no lock.
			 * @note The on-demand rendering gate reads it (Core::renderingTask()): the waiter blocks the main thread,
			 * which in a CEF application is the only source of redraw requests, so nothing else would wake the
			 * rendering thread (a downstream application, 2026-09-30: every screenshot timed out).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			needsFrames () const noexcept
			{
				return m_state.load(std::memory_order_acquire) == State::Armed;
			}

			/**
			 * @brief Returns whether a capture is armed or still being written.
			 * @return bool
			 */
			[[nodiscard]]
			bool busy () const noexcept;

			/**
			 * @brief RENDER THREAD. Records the copy of the acquired swap-chain image into the capture's next staging
			 * buffer, when a capture wants this frame.
			 * @param commandBuffer The frame's command buffer, outside any render pass.
			 * @param image The acquired swap-chain color image.
			 * @param finalLayout The layout the last pass left the image in (PRESENT_SRC, or COLOR_ATTACHMENT headless).
			 * @param frameSlot The frame-in-flight slot whose fence guards this submit.
			 * @param metadata What the renderer knows of the frame.
			 * @return bool True when a copy was recorded (the caller then confirms or cancels it after its submit).
			 */
			bool recordCopy (const Vulkan::CommandBuffer & commandBuffer, const Vulkan::Image & image, VkImageLayout finalLayout, uint32_t frameSlot, const FrameMetadata & metadata) noexcept;

			/**
			 * @brief RENDER THREAD. Tells the capture whether the frame whose copy was recorded reached the queue.
			 * @param submitted False when the frame was abandoned: the capture then fails, a temporal capture cannot have
			 * a hole.
			 */
			void confirmSubmit (bool submitted) noexcept;

			/**
			 * @brief RENDER THREAD. Called right after a frame slot's fence wait: every copy submitted with that slot is
			 * complete. Once the last frame's copy is, the read-back is handed to the thread pool.
			 * @param frameSlot The frame-in-flight slot whose fence just passed.
			 */
			void onFrameSlotRetired (uint32_t frameSlot) noexcept;

			/**
			 * @brief Abandons an ARMED capture (the swap-chain is being recreated). A capture already handed to its writer is
			 * left alone: its frames are complete, its files will be written.
			 * @warning The GPU must be idle, or the frames of the capture retired.
			 * @param reason Why.
			 */
			void abandon (const std::string & reason) noexcept;

			/**
			 * @brief Ends the capture in progress before the device goes: an armed capture is abandoned, one being written is
			 * written WHOLE, on the calling thread when its job had not started yet. On return no staging buffer is left.
			 * @note Blocks for the read-back, the encoding and the files (a temporal capture: up to MaxCaptureBytes). It never
			 * waits for the pool's other jobs: a queued writer is taken back from the pool.
			 * @pre The device is alive and idle, and the rendering thread has ended: nothing arms or feeds a capture any more.
			 * @param reason Why, told to the waiter of an armed capture.
			 */
			void finish (const std::string & reason) noexcept;

		private:

			/**
			 * @brief One captured frame.
			 */
			struct CapturedFrame
			{
				std::unique_ptr< Vulkan::Buffer > stagingBuffer;
				FrameMetadata metadata{};
				std::chrono::steady_clock::time_point recordTime;
				uint32_t frameSlot{0};
				bool recorded{false};
				bool submitted{false};
				bool complete{false};
			};

			/**
			 * @brief The state of the capture in progress.
			 */
			enum class State : uint8_t
			{
				Idle,
				Armed,
				Writing
			};

			/**
			 * @brief Reads every frame back, writes the PNG files and the JSON, then publishes the result. Runs on the
			 * thread pool.
			 */
			void writeFiles () noexcept;

			/**
			 * @brief Publishes the result and wakes the waiter. The lock must be held.
			 * @param result The result.
			 */
			void publish (Result && result) noexcept EMEN_REQUIRES(m_access);

			/**
			 * @brief Returns whether no recorded copy of the capture can still be read or written by the GPU. The lock
			 * must be held.
			 * @note A copy RECORDED but not yet confirmed is in flight too: its command buffer references the buffer.
			 * @return bool
			 */
			[[nodiscard]]
			bool framesDrained () const noexcept EMEN_REQUIRES(m_access);

			/**
			 * @brief Finishes a cancelled capture once its frames are drained. The lock must be held.
			 * @return bool True when the capture was released.
			 */
			bool releaseIfCancelledAndDrained () noexcept EMEN_REQUIRES(m_access);

			mutable Base::Mutex m_access;
			Base::ConditionVariable m_completion;
			std::vector< CapturedFrame > m_frames EMEN_GUARDED_BY(m_access);
			std::shared_ptr< Base::ThreadPool > m_threadPool;
			std::filesystem::path m_directory EMEN_GUARDED_BY(m_access);
			Result m_result EMEN_GUARDED_BY(m_access);
			int64_t m_stem EMEN_GUARDED_BY(m_access){0};
			/* The last stem handed out: a stem is never reused within a process. */
			int64_t m_lastStem EMEN_GUARDED_BY(m_access){0};
			uint32_t m_width EMEN_GUARDED_BY(m_access){0};
			uint32_t m_height EMEN_GUARDED_BY(m_access){0};
			uint32_t m_nextFrame EMEN_GUARDED_BY(m_access){0};
			/* Written under m_access; atomic only so needsFrames() can read it lock-free from the rendering thread. */
			std::atomic< State > m_state{State::Idle};
			std::atomic_bool m_wantsFrames{false};
			bool m_swapRedBlue EMEN_GUARDED_BY(m_access){false};
			bool m_temporal EMEN_GUARDED_BY(m_access){false};
			bool m_resultReady EMEN_GUARDED_BY(m_access){false};
			/* The waiter gave up: release the frames once the GPU is done with them, write nothing, publish nothing. */
			bool m_cancelled EMEN_GUARDED_BY(m_access){false};
			/* NOTE: LAST (Ave Robustus II): the file writer reads the members above through `this`; destroyed first, its
			 * handle waits for it (writing is not interrupted: the files of a capture are written whole). That wait is too
			 * late for the staging buffers, whose device is gone by then: finish() ends the writer before. */
			Base::TaskHandle m_writer;
	};
}
