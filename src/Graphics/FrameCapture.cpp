/*
 * src/Graphics/FrameCapture.cpp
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

#include "FrameCapture.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cstddef>
#include <fstream>
#include <iomanip>
#include <ratio>
#include <span>
#include <sstream>
#include <stop_token>
#include <system_error>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "IO/IO.hpp"
#include "PixelFactory/FileIO.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "PixelFactory/Processor.hpp"
#include "PixelFactory/Types.hpp"
#include "ThreadPool.hpp"
#include "Tracer.hpp"
#include "Vulkan/Buffer.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/Sync/BufferMemoryBarrier.hpp"
#include "Vulkan/Sync/ImageMemoryBarrier.hpp"

namespace EmEn::Graphics
{
	using namespace Base;
	using namespace Base::PixelFactory;

	namespace
	{
		/**
		 * @brief Writes a float array as a JSON array.
		 * @param output The stream.
		 * @param values The values.
		 */
		template< size_t count_t >
		void
		writeArray (std::ostream & output, const std::array< float, count_t > & values)
		{
			output << '[';

			for ( size_t index = 0; index < count_t; ++index )
			{
				output << (index > 0 ? ", " : "") << values[index];
			}

			output << ']';
		}

		/** @brief What follows the stem in the files of a screenshot, of a temporal capture and of its JSON. */
		constexpr std::array< std::string_view, 3 > CaptureSuffixes{".png", "-0.png", ".json"};
	}

	int64_t
	FrameCapture::firstFreeStem (const std::filesystem::path & directory, std::string_view prefix, std::span< const std::string_view > suffixes, int64_t notBefore) noexcept
	{
		const auto now = std::chrono::duration_cast< std::chrono::seconds >(std::chrono::system_clock::now().time_since_epoch()).count();
		const auto first = std::max< int64_t >(now, notBefore);

		const auto taken = [&directory, prefix, suffixes] (int64_t stem) noexcept {
			const auto number = std::to_string(stem);

			return std::ranges::any_of(suffixes, [&directory, prefix, &number] (std::string_view suffix) noexcept {
				std::string name;
				name.reserve(prefix.size() + number.size() + suffix.size());
				name.append(prefix).append(number).append(suffix);

				std::error_code error;

				return std::filesystem::exists(directory / IO::u8path(name), error);
			});
		};

		auto stem = first;

		/* NOTE: Bounded (StemSearchSpan): past it the candidate is returned taken, and the write refuses to overwrite. */
		while ( stem - first < StemSearchSpan && taken(stem) )
		{
			++stem;
		}

		return stem;
	}

	FrameCapture::FrameCapture () noexcept = default;

	FrameCapture::~FrameCapture () = default;

	bool
	FrameCapture::arm (const std::shared_ptr< Vulkan::Device > & device, const std::shared_ptr< ThreadPool > & threadPool, uint32_t width, uint32_t height, uint32_t frameCount, const std::filesystem::path & directory, bool temporal, std::string & error) noexcept
	{
		if ( device == nullptr || threadPool == nullptr )
		{
			error = "No device or thread pool to capture with.";

			return false;
		}

		if ( width == 0 || height == 0 || frameCount == 0 )
		{
			error = "Nothing to capture (empty swap-chain or zero frames).";

			return false;
		}

		const auto frameBytes = static_cast< uint64_t >(width) * height * 4;

		if ( frameBytes * frameCount > MaxCaptureBytes )
		{
			std::stringstream message;
			constexpr uint64_t MiB{1024ULL * 1024ULL};

			message << frameCount << " frames of " << width << "x" << height << " need " << (frameBytes * frameCount) / MiB << " MiB of staging memory, above the " << MaxCaptureBytes / MiB << " MiB a capture may hold (at most " << MaxCaptureBytes / frameBytes << " frames at this size).";
			error = message.str();

			return false;
		}

		{
			const Base::MutexLock lock{m_access};

			if ( m_state != State::Idle )
			{
				error = m_cancelled ?
					"The previous capture timed out and its frames are still on the GPU: retry in a moment." :
					"A capture is already in progress.";

				return false;
			}

			/* Reserved: a concurrent arm() is refused while the buffers are allocated outside the lock. */
			m_state = State::Writing;
		}

		/* The staging buffers, allocated here so the captured frames pay nothing but their copy. */
		std::vector< CapturedFrame > frames(frameCount);

		for ( auto & frame : frames )
		{
			frame.stagingBuffer = std::make_unique< Vulkan::Buffer >(device, static_cast< VkBufferCreateFlags >(0), frameBytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true);
			frame.stagingBuffer->setMemoryFamily(Vulkan::MemoryFamily::Readback, ClassId);
			frame.stagingBuffer->setHostReadable(true);

			if ( !frame.stagingBuffer->createOnHardware() )
			{
				error = "Unable to allocate the capture staging buffers.";

				const Base::MutexLock lock{m_access};

				m_state = State::Idle;

				return false;
			}
		}

		const Base::MutexLock lock{m_access};

		m_frames = std::move(frames);
		m_threadPool = threadPool;
		m_directory = directory;

		/* ⚠️ A UNIQUE stem, still "<unix seconds>": two captures in one second shared a name, and the second
		 * failed to write its file ("does it already exist?"). A second already used — by this process (m_lastStem)
		 * or by a file on disk — moves the stem to the next free one (firstFreeStem(), shared with the dumps). */
		m_stem = FrameCapture::firstFreeStem(directory, {}, CaptureSuffixes, m_lastStem + 1);
		m_lastStem = m_stem;

		m_width = width;
		m_height = height;
		m_nextFrame = 0;
		m_temporal = temporal;
		m_result = {};
		m_resultReady = false;
		m_state = State::Armed;
		m_wantsFrames.store(true, std::memory_order_release);

		return true;
	}

	FrameCapture::Result
	FrameCapture::waitForCompletion (std::chrono::milliseconds timeout, uint32_t triggerFrame, const std::function< void () > & trigger) noexcept
	{
		const auto deadline = std::chrono::steady_clock::now() + timeout;

		/* The trigger first: once triggerFrame frames are submitted (confirmSubmit() notifies each one), run it without
		 * the lock — it may be any console command, the render thread keeps submitting meanwhile. */
		if ( trigger )
		{
			bool reached = false;

			{
				Base::MutexLock lock{m_access};

				reached = m_completion.waitUntil(lock, deadline, [this, triggerFrame] () EMEN_REQUIRES(m_access) {
					return m_resultReady || m_state != State::Armed || m_nextFrame >= triggerFrame;
				}) && !m_resultReady && m_state == State::Armed;
			}

			if ( reached )
			{
				trigger();
			}
		}

		Base::MutexLock lock{m_access};

		if ( !m_completion.waitUntil(lock, deadline, [this] () EMEN_REQUIRES(m_access) {
			return m_resultReady;
		}) )
		{
			/* Being encoded: the files will exist, the pool finishes them. */
			if ( m_state == State::Writing )
			{
				return {.files = {}, .error = "The capture did not complete in time: its files are still being written.", .success = false};
			}

			/* ⚠️ CANCELLED, not left armed: stop asking for frames, let the copies already recorded drain through
			 * their fences, and go back to idle without writing anything. */
			if ( m_state == State::Armed )
			{
				m_wantsFrames.store(false, std::memory_order_release);
				m_cancelled = true;

				static_cast< void >(this->releaseIfCancelledAndDrained());
			}

			/* NOTE: the capture cannot tell why no frame came: a minimized / hidden window, or a frame held back by a
			 * load still running on the rendering path (an asset uploading, a scene building) — say both. */
			std::stringstream message;
			message << "No frame was presented within " << timeout.count() << " ms: the capture was cancelled. The window is not rendering, or a load (an asset upload, a scene still building) is holding the frames back: retry once it is done.";

			return {.files = {}, .error = message.str(), .success = false};
		}

		m_resultReady = false;

		return std::move(m_result);
	}

	bool
	FrameCapture::busy () const noexcept
	{
		const Base::MutexLock lock{m_access};

		return m_state != State::Idle;
	}

	bool
	FrameCapture::recordCopy (const Vulkan::CommandBuffer & commandBuffer, const Vulkan::Image & image, VkImageLayout finalLayout, uint32_t frameSlot, const FrameMetadata & metadata) noexcept
	{
		const Base::MutexLock lock{m_access};

		if ( m_state != State::Armed || m_nextFrame >= m_frames.size() || !m_result.error.empty() )
		{
			return false;
		}

		const auto & createInfo = image.createInfo();

		if ( createInfo.extent.width != m_width || createInfo.extent.height != m_height )
		{
			m_result.error = "The swap-chain was resized during the capture.";
			m_wantsFrames.store(false, std::memory_order_release);

			return false;
		}

		switch ( createInfo.format )
		{
			case VK_FORMAT_B8G8R8A8_UNORM :
			case VK_FORMAT_B8G8R8A8_SRGB :
				m_swapRedBlue = true;
				break;

			case VK_FORMAT_R8G8B8A8_UNORM :
			case VK_FORMAT_R8G8B8A8_SRGB :
				m_swapRedBlue = false;
				break;

			default :
			{
				std::stringstream message;
				message << "The swap-chain format " << createInfo.format << " is not an 8-bit RGBA/BGRA format: it cannot be written as a PNG.";
				m_result.error = message.str();
				m_wantsFrames.store(false, std::memory_order_release);

				return false;
			}
		}

		auto & frame = m_frames[m_nextFrame];

		/* The last pass left the image in its final layout (the render pass finalLayout): its colour writes are
		 * made available to the transfer, then the image goes back to that layout for the present, which waits on
		 * the semaphore this very submit signals. */
		commandBuffer.pipelineBarrier(
			Vulkan::Sync::ImageMemoryBarrier{image, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, finalLayout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT},
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			VK_PIPELINE_STAGE_TRANSFER_BIT
		);

		commandBuffer.copyImageToBuffer(image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, *frame.stagingBuffer);

		commandBuffer.pipelineBarrier(
			Vulkan::Sync::ImageMemoryBarrier{image, VK_ACCESS_TRANSFER_READ_BIT, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, finalLayout, VK_IMAGE_ASPECT_COLOR_BIT},
			VK_PIPELINE_STAGE_TRANSFER_BIT,
			VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT
		);

		/* The copy is made visible to the host reads that follow the fence. */
		commandBuffer.pipelineBarrier(
			Vulkan::Sync::BufferMemoryBarrier{*frame.stagingBuffer, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT},
			VK_PIPELINE_STAGE_TRANSFER_BIT,
			VK_PIPELINE_STAGE_HOST_BIT
		);

		frame.metadata = metadata;
		frame.recordTime = std::chrono::steady_clock::now();
		frame.frameSlot = frameSlot;
		frame.recorded = true;

		return true;
	}

	void
	FrameCapture::confirmSubmit (bool submitted) noexcept
	{
		const Base::MutexLock lock{m_access};

		if ( m_state != State::Armed || m_nextFrame >= m_frames.size() || !m_frames[m_nextFrame].recorded )
		{
			return;
		}

		auto & frame = m_frames[m_nextFrame];

		if ( m_cancelled )
		{
			/* The waiter is gone: an abandoned copy is simply done, a submitted one drains at its fence. */
			if ( submitted )
			{
				frame.submitted = true;
			}
			else
			{
				frame.complete = true;
			}

			m_nextFrame++;

			static_cast< void >(this->releaseIfCancelledAndDrained());

			return;
		}

		if ( submitted )
		{
			frame.submitted = true;
		}
		else
		{
			/* Never executed: its buffer is free, and a temporal capture cannot have a hole. */
			frame.complete = true;

			m_result.error = "A frame of the capture was abandoned before its submit.";
		}

		m_nextFrame++;

		/* A waiter with a trigger counts the submitted frames (waitForCompletion()). */
		m_completion.notifyAll();

		if ( m_nextFrame == m_frames.size() || !m_result.error.empty() )
		{
			m_wantsFrames.store(false, std::memory_order_release);
		}
	}

	void
	FrameCapture::onFrameSlotRetired (uint32_t frameSlot) noexcept
	{
		{
			const Base::MutexLock lock{m_access};

			if ( m_state != State::Armed )
			{
				return;
			}

			for ( auto & frame : m_frames )
			{
				if ( frame.submitted && !frame.complete && frame.frameSlot == frameSlot )
				{
					frame.complete = true;
				}
			}

			if ( m_cancelled )
			{
				static_cast< void >(this->releaseIfCancelledAndDrained());

				return;
			}

			/* Done when no recorded copy is still on the GPU, and either every frame was captured or the capture failed. */
			const bool failed = !m_result.error.empty();
			const bool finished = failed || m_nextFrame == m_frames.size();
			const bool drained = std::ranges::all_of(m_frames, [] (const CapturedFrame & frame) {
				return !frame.submitted || frame.complete;
			});

			if ( !finished || !drained )
			{
				return;
			}

			if ( failed )
			{
				auto error = std::move(m_result.error);

				m_frames.clear();

				this->publish({.files = {}, .error = std::move(error), .success = false});

				return;
			}

			m_state = State::Writing;
		}

		/* Outside the lock: the pool may run the task at once. The capture owns its writer (m_writer): `this` is safe.
		 * A refused task (the pool stopping) writes here. Every path that does not write returned under the lock. */
		m_writer = m_threadPool->submit([this] (const std::stop_token &) {
			this->writeFiles();
		});

		if ( !m_writer.valid() )
		{
			this->writeFiles();
		}
	}

	void
	FrameCapture::abandon (const std::string & reason) noexcept
	{
		const Base::MutexLock lock{m_access};

		if ( m_state != State::Armed )
		{
			return;
		}

		m_frames.clear();

		this->publish({.files = {}, .error = reason, .success = false});
	}

	void
	FrameCapture::finish (const std::string & reason) noexcept
	{
		this->abandon(reason);

		const bool writing = !m_writer.finished();

		if ( writing )
		{
			TraceInfo{ClassId} << "A capture is still being written: waiting for its files...";
		}

		/* A running writer ends its files; one that had not started never runs, and its frames are still here. */
		m_writer.reset();

		bool leftToWrite = false;

		{
			const Base::MutexLock lock{m_access};

			leftToWrite = m_state == State::Writing && !m_frames.empty();
		}

		if ( leftToWrite )
		{
			this->writeFiles();
		}

		if ( writing || leftToWrite )
		{
			const Base::MutexLock lock{m_access};

			/* Nobody waits for this result any more: a failure is told here, or never. */
			if ( !m_result.error.empty() )
			{
				TraceError{ClassId} << m_result.error;
			}
		}
	}

	void
	FrameCapture::writeFiles () noexcept
	{
		/* The capture is taken out under the lock, then read back and encoded without it: while it is Writing, every
		 * other path refuses (arm() wants Idle, abandon() wants Armed) or waits (finish()), and the copies make that
		 * provable. */
		std::vector< CapturedFrame > frames;
		std::filesystem::path directory;
		int64_t stem{0};
		uint32_t width{0};
		uint32_t height{0};
		bool temporal{false};
		bool swapRedBlue{false};

		{
			const Base::MutexLock lock{m_access};

			frames = std::exchange(m_frames, {});
			directory = m_directory;
			stem = m_stem;
			width = m_width;
			height = m_height;
			temporal = m_temporal;
			swapRedBlue = m_swapRedBlue;
		}

		const auto frameCount = frames.size();
		const auto frameBytes = static_cast< size_t >(width) * height * 4;

		std::vector< std::filesystem::path > files(frameCount);
		std::vector< uint8_t > written(frameCount, 0);

		const auto encode = [&] (size_t index) {
			auto & frame = frames[index];

			std::stringstream filename;
			filename << stem;

			if ( temporal )
			{
				filename << '-' << index;
			}

			filename << ".png";

			files[index] = directory / IO::u8path(filename.str());

			const auto * pointer = frame.stagingBuffer->mapMemoryAs< uint8_t >();

			if ( pointer == nullptr )
			{
				return;
			}

			Pixmap< uint8_t > pixmap;
			const bool copied = pixmap.initialize(width, height, ChannelMode::RGBA, std::span< const uint8_t >{pointer, frameBytes});

			frame.stagingBuffer->unmapMemory();

			if ( !copied )
			{
				return;
			}

			if ( swapRedBlue )
			{
				pixmap = Processor< uint8_t >::swapChannels(pixmap, false);
			}

			pixmap = Processor< uint8_t >::toRGB(pixmap);

			written[index] = FileIO::write(pixmap, files[index]) ? 1 : 0;
		};

		m_threadPool->parallelFor(size_t{0}, frameCount, encode);

		Result result;

		for ( size_t index = 0; index < frameCount; ++index )
		{
			if ( written[index] == 0 )
			{
				result.error = "Unable to write " + Base::IO::toU8String(files[index]) + " (does it already exist?).";

				break;
			}
		}

		/* The metadata of a temporal capture: everything that moves a pixel from one frame to the next. */
		if ( result.error.empty() && temporal )
		{
			const auto jsonPath = directory / IO::u8path(std::to_string(stem) + ".json");
			std::ofstream json{jsonPath};

			if ( !json.is_open() )
			{
				result.error = "Unable to write " + Base::IO::toU8String(jsonPath) + ".";
			}
			else
			{
				json << std::setprecision(9);
				json << "{\n";
				json << "\t\"stem\": " << stem << ",\n";
				json << "\t\"frameCount\": " << frameCount << ",\n";
				json << "\t\"width\": " << width << ",\n";
				json << "\t\"height\": " << height << ",\n";
				json << "\t\"frames\": [\n";

				const auto origin = frames.front().recordTime;
				auto previous = origin;

				for ( size_t index = 0; index < frameCount; ++index )
				{
					const auto & frame = frames[index];
					const auto & meta = frame.metadata;
					const auto timeMS = std::chrono::duration< double, std::milli >(frame.recordTime - origin).count();
					const auto deltaMS = std::chrono::duration< double, std::milli >(frame.recordTime - previous).count();

					previous = frame.recordTime;

					json << "\t\t{\n";
					json << "\t\t\t\"index\": " << index << ",\n";
					json << "\t\t\t\"file\": \"" << Base::IO::toU8String(files[index].filename()) << "\",\n";
					json << "\t\t\t\"rendererFrame\": " << meta.rendererFrame << ",\n";
					json << "\t\t\t\"recordTimeMS\": " << timeMS << ",\n";
					json << "\t\t\t\"deltaMS\": " << deltaMS << ",\n";
					json << "\t\t\t\"temporalDiscontinuity\": " << (meta.temporalDiscontinuity ? "true" : "false") << ",\n";
					json << "\t\t\t\"viewDiscontinuity\": " << (meta.viewDiscontinuity ? "true" : "false") << ",\n";
					json << "\t\t\t\"jitterNDC\": ";
					writeArray(json, meta.jitterNDC);
					json << ",\n";
					json << "\t\t\t\"jitterPixels\": [" << meta.jitterNDC[0] * 0.5F * static_cast< float >(width) << ", " << meta.jitterNDC[1] * 0.5F * static_cast< float >(height) << "],\n";
					json << "\t\t\t\"cameraPosition\": ";
					writeArray(json, meta.cameraPosition);
					json << ",\n";
					json << "\t\t\t\"viewMatrix\": ";
					writeArray(json, meta.viewMatrix);
					json << ",\n";

					if ( meta.hasCamera )
					{
						json << "\t\t\t\"exposure\": {\"auto\": " << (meta.autoExposure ? "true" : "false") << ", \"aperture\": " << meta.aperture << ", \"shutterSpeed\": " << meta.shutterSpeed << ", \"sensitivity\": " << meta.sensitivity << ", \"compensation\": " << meta.exposureCompensation << ", \"preExposure\": " << meta.preExposure << ", \"displayExposure\": " << meta.displayExposure << "}\n";
					}
					else
					{
						json << "\t\t\t\"exposure\": null\n";
					}

					json << "\t\t}" << (index + 1 < frameCount ? "," : "") << "\n";
				}

				json << "\t]\n";
				json << "}\n";

				files.push_back(jsonPath);
			}
		}

		if ( result.error.empty() )
		{
			result.files = std::move(files);
			result.success = true;
		}

		/* The staging buffers are released before the result is published, as the capture's last act. */
		frames.clear();

		const Base::MutexLock lock{m_access};

		this->publish(std::move(result));
	}

	void
	FrameCapture::publish (Result && result) noexcept
	{
		m_result = std::move(result);
		m_resultReady = true;
		m_state = State::Idle;
		m_cancelled = false;
		m_wantsFrames.store(false, std::memory_order_release);

		m_completion.notifyAll();
	}

	bool
	FrameCapture::framesDrained () const noexcept
	{
		return std::ranges::all_of(m_frames, [] (const CapturedFrame & frame) {
			return !frame.recorded || frame.complete;
		});
	}

	bool
	FrameCapture::releaseIfCancelledAndDrained () noexcept
	{
		if ( !m_cancelled || !this->framesDrained() )
		{
			return false;
		}

		/* Nobody waits for it any more: release the buffers, write nothing, publish nothing. */
		m_frames.clear();
		m_result = {};
		m_resultReady = false;
		m_cancelled = false;
		m_state = State::Idle;

		TraceInfo{ClassId} << "A timed-out capture was cancelled and its frames released.";

		return true;
	}
}
