/*
 * src/Graphics/Recorder.cpp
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

#include "Recorder.hpp"

/* Project configuration. */
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <compare>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <system_error>
#include <thread>
#include <utility>

/* Third-party inclusions. */
#include "vpx/vp8cx.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/VideoFrameConverter.hpp"
#include "IO/IO.hpp"
#include "PrimaryServices.hpp"
#include "Renderer.hpp"
#include "RenderTarget/Abstract.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "String.hpp"
#include "Tracer.hpp"
#include "VideoColorConversion.hpp"
#include "Vulkan/CommandPool.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/ImageView.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/PhysicalDevice.hpp"
#include "Vulkan/Queue.hpp"
#include "Vulkan/Sync/BufferMemoryBarrier.hpp"
#include "Vulkan/Sync/ImageMemoryBarrier.hpp"
#include "Vulkan/Types.hpp"
#if IS_X86_ARCH
#include "cpu_features/cpuinfo_x86.h"
#include <immintrin.h>
#endif

namespace EmEn::Graphics
{
	using namespace Base;

	namespace
	{
	/* Helper to write a little-endian value to a byte buffer. */
	void
	writeLE16 (uint8_t * dst, uint16_t value) noexcept
	{
		dst[0] = static_cast< uint8_t >(value & 0xFF);
		dst[1] = static_cast< uint8_t >((value >> 8) & 0xFF);
	}

	void
	writeLE32 (uint8_t * dst, uint32_t value) noexcept
	{
		dst[0] = static_cast< uint8_t >(value & 0xFF);
		dst[1] = static_cast< uint8_t >((value >> 8) & 0xFF);
		dst[2] = static_cast< uint8_t >((value >> 16) & 0xFF);
		dst[3] = static_cast< uint8_t >((value >> 24) & 0xFF);
	}

	void
	writeLE64 (uint8_t * dst, uint64_t value) noexcept
	{
		for ( int i = 0; i < 8; i++ )
		{
			dst[i] = static_cast< uint8_t >((value >> (i * 8)) & 0xFF);
		}
	}

	/**
	 * @brief Writes to a recording's output file; the first failure is traced and latched.
	 * @note Owner ruling (2026-10-01): a failed write (a full disk, a removed drive) STOPS the recording — nothing more
	 * is written after it, and the recorder closes the session at its next capture.
	 * @param file The output file.
	 * @param data The bytes.
	 * @param size Their count.
	 * @param path The file's path, for the trace.
	 * @param failed The session's latch.
	 * @return bool
	 */
	[[nodiscard]]
	bool
	writeOutput (std::FILE * file, const void * data, size_t size, const std::filesystem::path & path, std::atomic< bool > & failed) noexcept
	{
		if ( failed.load(std::memory_order_acquire) || file == nullptr )
		{
			return false;
		}

		if ( std::fwrite(data, 1, size, file) == size )
		{
			return true;
		}

		const std::error_code error{errno, std::generic_category()};

		TraceError{Recorder::ClassId} << "Unable to write to " << IO::toU8String(path) << " (" << Base::IO::systemErrorText(error) << ") ! The recording stops, the video is truncated.";

		failed.store(true, std::memory_order_release);

		return false;
	}

	/**
	 * @brief Closes a recording's output file, a failed final flush counting as a failed write.
	 * @param file The output file, released from its owner (may be nullptr).
	 * @param path The file's path, for the trace.
	 * @param failed The session's latch.
	 */
	void
	closeOutput (std::FILE * file, const std::filesystem::path & path, std::atomic< bool > & failed) noexcept
	{
		if ( file == nullptr )
		{
			return;
		}

		if ( std::fclose(file) != 0 && !failed.load(std::memory_order_acquire) )
		{
			const std::error_code error{errno, std::generic_category()};

			TraceError{Recorder::ClassId} << "Unable to close " << IO::toU8String(path) << " (" << Base::IO::systemErrorText(error) << ") ! The video is truncated.";

			failed.store(true, std::memory_order_release);
		}
	}

	/**
	 * @brief Opens a recording's output file for binary writing (truncated).
	 * @note Windows opens through _wfopen_s() (UTF-16 path; _wfopen() is deprecated by the MSVC CRT, C4996).
	 * @param path The file's path.
	 * @return std::FILE * The open stream, or nullptr on failure.
	 */
	[[nodiscard]]
	std::FILE *
	openOutputFile (const std::filesystem::path & path) noexcept
	{
		/* NOTE: Opening a FIFO for writing blocked forever (2026-10-18): only a missing path or a regular file. */
		if ( !Base::IO::isWritableTarget(path) )
		{
			return nullptr;
		}

#ifdef _WIN32
		std::FILE * file = nullptr;

		if ( _wfopen_s(&file, path.c_str(), L"wb") != 0 )
		{
			return nullptr;
		}

		return file;
#else
		return std::fopen(path.c_str(), "wb");
#endif
	}
	}

	/* BT.709 limited-range coefficients: the single source of truth lives in
	 * VideoColorConversion.hpp, shared with the GPU compute converter. The VP9
	 * bitstream is tagged accordingly at encoder setup (VP9E_SET_COLOR_SPACE). */
	using namespace VideoColor;

	namespace
	{
	/* Forward declarations for BGRA-to-I420 conversion variants. */
	void BGRAToI420_Scalar (const uint8_t * bgra, uint32_t w, uint32_t h, uint8_t * y, uint8_t * u, uint8_t * v) noexcept;

#if IS_X86_ARCH
	#ifndef _MSC_VER
	__attribute__((target("sse4.1"))) void BGRAToI420_SSE41 (const uint8_t * bgra, uint32_t w, uint32_t h, uint8_t * y, uint8_t * u, uint8_t * v) noexcept;

	__attribute__((target("avx2"))) void BGRAToI420_AVX2 (const uint8_t * bgra, uint32_t w, uint32_t h, uint8_t * y, uint8_t * u, uint8_t * v) noexcept;
	#else
	void BGRAToI420_SSE41 (const uint8_t * bgra, uint32_t w, uint32_t h, uint8_t * y, uint8_t * u, uint8_t * v) noexcept;

	void BGRAToI420_AVX2 (const uint8_t * bgra, uint32_t w, uint32_t h, uint8_t * y, uint8_t * u, uint8_t * v) noexcept;
	#endif
#endif
	}

	const char *
	Recorder::qualityPresetToString (QualityPreset preset) noexcept
	{
		switch ( preset )
		{
			case QualityPreset::Low: return "Low";
			case QualityPreset::Medium: return "Medium";
			case QualityPreset::High: return "High";
			case QualityPreset::Ultra: return "Ultra";
		}

		return "Medium";
	}

	Recorder::Recorder (PrimaryServices & primaryServices, Renderer & renderer) noexcept
		: ServiceInterface{ClassId},
		m_primaryServices{primaryServices},
		m_renderer{renderer}
	{

	}

	bool
	Recorder::onInitialize () noexcept
	{
		auto & settings = m_primaryServices.settings();

		if ( !settings.getOrSetDefault< bool >(RushMakerEnableVideoKey, DefaultRushMakerEnabled) )
		{
			return false;
		}

		/* NOTE: Owner ruling (2026-10-01): a value outside its range (0 included) warns and takes the default. */
		m_targetFramerate = settings.getOrSetDefaultInRange< unsigned int >(RushMakerVideoFramerateKey, DefaultRushMakerVideoFramerate, MinRushMakerVideoFramerate, MaxRushMakerVideoFramerate);
		m_showStatistics = settings.getOrSetDefault< bool >(RushMakerShowInformationKey, DefaultRushMakerShowInformation);
		m_forceCPUEncoding = settings.getOrSetDefault< bool >(RushMakerForceCPUEncodingKey, DefaultRushMakerForceCPUEncoding);

		const auto preset = String::toLower(settings.getOrSetDefault< std::string >(RushMakerQualityPresetKey, DefaultRushMakerQualityPreset));

		if ( preset == "low" )
		{
			m_qualityPreset = QualityPreset::Low;
		}
		else if ( preset == "medium" )
		{
			m_qualityPreset = QualityPreset::Medium;
		}
		else if ( preset == "high" )
		{
			m_qualityPreset = QualityPreset::High;
		}
		else if ( preset == "ultra" )
		{
			m_qualityPreset = QualityPreset::Ultra;
		}
		else
		{
			TraceWarning{ClassId} << "Unknown video quality preset '" << preset << "', defaulting to Medium.";

			m_qualityPreset = QualityPreset::Medium;
		}

		m_maxQueuedFrames = settings.getOrSetDefaultInRange< uint32_t >(RushMakerMaxQueuedFramesKey, DefaultRushMakerMaxQueuedFrames, MinRushMakerMaxQueuedFrames, MaxRushMakerMaxQueuedFrames);

		/* Select the best BGRA-to-I420 conversion path based on CPU features. */
#if IS_X86_ARCH
		{
			const auto features = cpu_features::GetX86Info().features;

			if ( features.avx2 )
			{
				m_bgraToI420 = BGRAToI420_AVX2;

				TraceInfo{ClassId} << "BGRAToI420: using AVX2 path.";
			}
			else if ( features.sse4_1 )
			{
				m_bgraToI420 = BGRAToI420_SSE41;

				TraceInfo{ClassId} << "BGRAToI420: using SSE4.1 path.";
			}
			else
			{
				m_bgraToI420 = BGRAToI420_Scalar;

				TraceInfo{ClassId} << "BGRAToI420: using scalar path.";
			}
		}
#else
		m_bgraToI420 = BGRAToI420_Scalar;

		TraceInfo{ClassId} << "BGRAToI420: using scalar path.";
#endif

		const char * encoder = "software VP9 (no hardware support)";

		if ( this->hardwarePath() )
		{
			encoder = "hardware H.265";
		}
		else if ( m_forceCPUEncoding )
		{
			encoder = "software VP9 (forced by settings)";
		}
		else if ( this->hardwareEncodeWithheld() )
		{
			encoder = "software VP9 (the AMD hardware H.265 encode writes undecodable streams: withheld)";
		}

		TraceInfo{ClassId} << "Video recording configured : " << m_targetFramerate << " FPS (studio CFR), Preset: " << qualityPresetToString(m_qualityPreset) << ", Encoder: " << encoder;

		return true;
	}

	bool
	Recorder::onTerminate () noexcept
	{
		if ( m_isRecording )
		{
			this->stopRecording();
		}

		/* The rendering thread is joined and it waited the device idle on its way out (Core::renderingTask()):
		 * every copy submitted with a frame is complete, and none is left half recorded. */
		this->onDeviceIdle();

		std::vector< std::unique_ptr< EncodingSession > > finishingSessions;

		{
			const Base::MutexLock lock{m_captureAccess};

			if ( m_sessionOpen.load(std::memory_order_acquire) )
			{
				this->harvestTransfers(true);
				this->closeSession();
			}

			finishingSessions = std::exchange(m_finishingSessions, {});
		}

		/* Force-join all background encoding sessions at shutdown, outside the lock: they were taken out under it.
		 * NOTE: A rush is always completed, never cut (owner decision, 2026-10-17): a quit right after a software rush
		 * waits for its encode (12.7 s measured on an Apple M6 at 2560x1440). The wait is announced, then timed. */
		for ( auto & session : finishingSessions )
		{
			if ( session->finished.load(std::memory_order_acquire) )
			{
				session->encodingThread.join();

				continue;
			}

			size_t framesLeft = 0;

			{
				const Base::MutexLock lock{session->queueMutex};

				framesLeft = session->frameQueue.size();
			}

			TraceInfo{ClassId} << "The shutdown waits for the rush " << IO::toU8String(session->outputPath) << " to finish encoding: " << framesLeft << " captured frame(s) still queued (the file is completed, never cut).";

			const auto waitStart = std::chrono::steady_clock::now();

			session->encodingThread.join();

			const auto waited = std::chrono::duration< double >(std::chrono::steady_clock::now() - waitStart).count();

			TraceInfo{ClassId} << "The rush " << IO::toU8String(session->outputPath) << " finished encoding after " << waited << " s of shutdown wait.";
		}

		finishingSessions.clear();

		return true;
	}

	bool
	Recorder::isRecording () const noexcept
	{
		return m_isRecording;
	}

	bool
	Recorder::hardwarePath () const noexcept
	{
		if ( m_forceCPUEncoding )
		{
			return false;
		}

		const auto device = m_renderer.device();

		return device != nullptr && device->videoEncodeH265Enabled() && !this->hardwareEncodeWithheld();
	}

	bool
	Recorder::hardwareEncodeWithheld () const noexcept
	{
		/* NOTE: Owner decision 2026-10-15. On AMD (RADV, VCN2 Radeon RENOIR, Mesa 26.0.8) every variant tried wrote
		 * well-formed parameter sets and slice headers but slice DATA that desyncs within the first CTB rows (VBR, constant
		 * QP, a 64-aligned extent, explicit slice SAO, SAO off), while NVIDIA decodes clean on the same machine and build:
		 * a driver defect candidate (engine item video-encoder-h265-transfer-on-encode-only-queue). The software VP9 path
		 * makes valid rushes; this is withdrawn once the cause is settled. */
		constexpr uint32_t AMDVendorID{0x1002};

		const auto device = m_renderer.device();

		return device != nullptr && device->videoEncodeH265Enabled() && device->physicalDevice()->propertiesVK10().vendorID == AMDVendorID;
	}

	const char *
	Recorder::videoFileExtension () const noexcept
	{
		return this->hardwarePath() ? "h265" : "ivf";
	}

	unsigned int
	Recorder::recommendedAudioBitrate () const noexcept
	{
		switch ( m_qualityPreset )
		{
			case QualityPreset::Low: return 128;
			case QualityPreset::Medium: return 192;
			case QualityPreset::High: return 256;
			case QualityPreset::Ultra: return 320;
		}

		return 192;
	}

	bool
	Recorder::shouldCaptureFrame () const noexcept
	{
		if ( !m_isRecording )
		{
			return false;
		}

		return this->cfrSlotAt(std::chrono::steady_clock::now()) > m_lastCapturedSlot;
	}

	int64_t
	Recorder::cfrSlotAt (std::chrono::steady_clock::time_point instant) const noexcept
	{
		const auto elapsed = std::chrono::duration< double >(instant - m_recordStartTime);

		return static_cast< int64_t >(std::floor(elapsed.count() * static_cast< double >(m_targetFramerate)));
	}

	bool
	Recorder::startRecording (const std::filesystem::path & outputPath) noexcept
	{
		if ( !this->usable() )
		{
			Tracer::warning(ClassId, "The video recorder was not initialized.");

			return false;
		}

		const Base::MutexLock lock{m_captureAccess};

		if ( m_isRecording )
		{
			TraceWarning{ClassId} << "Already recording !";

			return false;
		}

		if ( m_sessionOpen.load(std::memory_order_acquire) )
		{
			TraceWarning{ClassId} << "The previous rush is still closing (its last frame copies are on the GPU): retry in a moment.";

			return false;
		}

		/* Clean up any finished background encoding sessions. */
		this->cleanupFinishedSessions();

		/* Get framebuffer dimensions. */
		const auto renderTarget = m_renderer.mainRenderTarget();

		if ( renderTarget == nullptr )
		{
			TraceError{ClassId} << "No main render target available !";

			return false;
		}

		const auto & ext = renderTarget->extent();
		m_recordWidth = ext.width;
		m_recordHeight = ext.height;

		if ( m_recordWidth == 0 || m_recordHeight == 0 )
		{
			TraceError{ClassId} << "Invalid framebuffer dimensions !";

			return false;
		}

		/* Ensure width and height are even (required by the 4:2:0 chroma). */
		m_recordWidth &= ~1U;
		m_recordHeight &= ~1U;

		/* Hardware Vulkan Video H.265 path: the frame never reaches system memory. */
		if ( this->hardwarePath() )
		{
			return this->startHardwareRecording(outputPath);
		}

		/* Create a new encoding session. */
		m_currentSession = std::make_unique< EncodingSession >();
		m_currentSession->recordWidth = m_recordWidth;
		m_currentSession->recordHeight = m_recordHeight;
		m_currentSession->targetFramerate = m_targetFramerate;
		m_currentSession->maxQueuedFrames = m_maxQueuedFrames;
		m_currentSession->showStatistics = m_showStatistics;
		m_currentSession->bgraToI420 = m_bgraToI420;
		m_currentSession->outputPath = outputPath;

		/* Open output file. */
		m_currentSession->outputFile.reset(openOutputFile(outputPath));

		if ( m_currentSession->outputFile == nullptr )
		{
			TraceError{ClassId} << "Unable to open output file " << IO::toU8String(outputPath) << " !";

			m_currentSession.reset();

			return false;
		}

		/* Initialize VP9 encoder. */
		vpx_codec_enc_cfg_t cfg{};

		if ( vpx_codec_enc_config_default(vpx_codec_vp9_cx(), &cfg, 0) != VPX_CODEC_OK )
		{
			TraceError{ClassId} << "Unable to get default VP9 encoder configuration !";

			m_currentSession.reset();

			return false;
		}

		cfg.g_w = m_recordWidth;
		cfg.g_h = m_recordHeight;
		cfg.g_timebase.num = 1;
		cfg.g_timebase.den = static_cast< int >(m_targetFramerate); /* At most MaxRushMakerVideoFramerate. */

		/* ONE mode, quality-first (studio — owner decision, Aug 2026): VBR with
		 * lookahead. Encoder latency is irrelevant because missing capture slots are
		 * filled downstream by duplicated frames (constant frame rate output); only
		 * the image quality matters. A future REALTIME need is a separate concept
		 * ("Streamer"), not a mode of this recorder. */
		cfg.rc_end_usage = VPX_VBR;
		/* Allow lookahead/buffering for better compression. */
		cfg.g_lag_in_frames = 16;

		/* AQ Mode 0 = Complexity (good for quality). */
		constexpr unsigned int aqMode = 0;

		unsigned int bitrate = 5000;
		int cpuUsed = 3;

		switch ( m_qualityPreset )
		{
			case QualityPreset::Low:	bitrate = 2000; cpuUsed = 4; break;
			case QualityPreset::Medium: bitrate = 5000; cpuUsed = 3; break;
			case QualityPreset::High:   bitrate = 12000; cpuUsed = 2; break;
			case QualityPreset::Ultra:  bitrate = 25000; cpuUsed = 1; break;
		}

		cfg.rc_target_bitrate = bitrate;
		/* Leave the engine its cores: the recorder is a background studio tool and the
		 * runtime must stay interactive during capture (half the cores at cpuUsed=1
		 * measurably starved the logic and rendering threads). */
		cfg.g_threads = std::max(2U, std::thread::hardware_concurrency() / 4);
		cfg.g_profile = 0; /* 8-bit 4:2:0 (I420). */
		cfg.g_error_resilient = VPX_ERROR_RESILIENT_DEFAULT;

		if ( vpx_codec_enc_init(&m_currentSession->codec, vpx_codec_vp9_cx(), &cfg, 0) != VPX_CODEC_OK )
		{
			TraceError{ClassId} << "VP9 encoder initialization failed !";

			m_currentSession.reset();

			return false;
		}

		m_currentSession->codecInitialized = true;

		m_currentSession->cpuUsedBase = cpuUsed;
		/* Warm-start the adaptive speed with the value the previous session converged
		 * to on this machine/resolution, so a new rush does not replay the ramp-up. */
		m_currentSession->cpuUsedCurrent = std::max(cpuUsed, m_adaptedCpuUsed);

		/* Apply controls. */
		vpx_codec_control(&m_currentSession->codec, VP8E_SET_CPUUSED, m_currentSession->cpuUsedCurrent.load());
		vpx_codec_control(&m_currentSession->codec, VP9E_SET_AQ_MODE, aqMode);
		vpx_codec_control(&m_currentSession->codec, VP9E_SET_ROW_MT, 1);
		vpx_codec_control(&m_currentSession->codec, VP9E_SET_TILE_COLUMNS, 2);
		vpx_codec_control(&m_currentSession->codec, VP9E_SET_FRAME_PARALLEL_DECODING, 1);
		/* Tag the bitstream with the actual conversion matrix (BT.709 limited range),
		 * otherwise players assume BT.601 for the HD content and shift hues. */
		vpx_codec_control(&m_currentSession->codec, VP9E_SET_COLOR_SPACE, VPX_CS_BT_709);
		vpx_codec_control(&m_currentSession->codec, VP9E_SET_COLOR_RANGE, VPX_CR_STUDIO_RANGE);

		/* Allocate VPX image. */
		if ( vpx_img_alloc(&m_currentSession->vpxImage, VPX_IMG_FMT_I420, m_recordWidth, m_recordHeight, 1) == nullptr )
		{
			TraceError{ClassId} << "VPX image allocation failed !";

			m_currentSession.reset();

			return false;
		}

		/* Write IVF file header. */
		if ( !m_currentSession->writeIVFFileHeader() )
		{
			TraceError{ClassId} << "Failed to write IVF file header !";

			m_currentSession.reset();

			return false;
		}

		m_recordStartTime = std::chrono::steady_clock::now();
		m_lastCapturedSlot = -1;

		/* Create async GPU readback resources. */
		if ( !this->createAsyncResources() )
		{
			TraceError{ClassId} << "Failed to create async readback resources !";

			m_currentSession.reset();

			return false;
		}

		/* Start encoding thread. */
		m_recordedSlot = NoSlot;
		m_stopPending = false;
		m_extentMismatchTraced = false;
		if ( !m_currentSession->encodingThread.start([session = m_currentSession.get()] (const std::stop_token & stopToken) { session->encodingThreadFunc(stopToken); }) )
		{
			/* The system refused the thread (Base::Thread traced why): the recording is refused (owner policy, 2026-10-07). */
			TraceError{ClassId} << "Unable to start the encoding thread: the recording is refused !";

			this->destroyAsyncResources();

			m_currentSession.reset();

			return false;
		}

		m_sessionOpen.store(true, std::memory_order_release);
		m_isRecording.store(true, std::memory_order_release);

		TraceSuccess{ClassId} << "Recording started : " << m_recordWidth << "x" << m_recordHeight << " @ " << m_targetFramerate << " FPS [Studio / " << qualityPresetToString(m_qualityPreset) << "] -> " << IO::toU8String(outputPath);

		return true;
	}

	bool
	Recorder::stopRecording () noexcept
	{
		const Base::MutexLock lock{m_captureAccess};

		if ( !m_isRecording )
		{
			return false;
		}

		this->stopRecordingLocked();

		return true;
	}

	void
	Recorder::stopRecordingLocked () noexcept
	{
		/* No frame records a copy from here on. */
		m_isRecording.store(false, std::memory_order_release);

		/* A copy recorded in a frame, or submitted with one, still has to land: the frame slot's fence releases it on
		 * the rendering thread, which then closes the session (framesInFlight() frames at most). */
		if ( this->copiesInFlight() )
		{
			m_stopPending = true;

			return;
		}

		this->closeSession();
	}

	bool
	Recorder::outputWriteFailed () const noexcept
	{
		if ( m_hardwareSession != nullptr )
		{
			return m_hardwareSession->writeFailed.load(std::memory_order_acquire);
		}

		return m_currentSession != nullptr && m_currentSession->writeFailed.load(std::memory_order_acquire);
	}

	void
	Recorder::closeSession () noexcept
	{
		m_stopPending = false;

		if ( m_hardwareSession != nullptr )
		{
			this->stopHardwareRecording();
		}
		else if ( m_currentSession != nullptr )
		{
			/* A transfer-queue DMA is a short job of its own: wait it, the frame reaches the grab buffer. */
			this->harvestTransfers(true);

			/* Destroy async GPU readback resources (capture is done). */
			this->destroyAsyncResources();

			/* Remember the adapted encoder speed: the next session warm-starts from it
			 * instead of replaying the ramp-up (machine/resolution have not changed). */
			m_adaptedCpuUsed = m_currentSession->cpuUsedCurrent.load();

			/* Request the stop of the session's encoding thread (it drains the remaining frames, then finalizes). */
			m_currentSession->encodingThread.requestStop();

			/* Detach the session — encoding continues in background. */
			TraceSuccess{ClassId} << "Recording stopped (encoding continues in background) -> " << IO::toU8String(m_currentSession->outputPath);

			m_finishingSessions.push_back(std::move(m_currentSession));
		}

		m_sessionOpen.store(false, std::memory_order_release);
	}

	bool
	Recorder::copiesInFlight () const noexcept
	{
		if ( m_hardwareSession != nullptr )
		{
			return std::ranges::any_of(m_hardwareSlots, [] (const HardwareSlot & slot) {
				const auto state = slot.state.load(std::memory_order_acquire);

				return state == CopyState::Recorded || state == CopyState::Submitted;
			});
		}

		return std::ranges::any_of(m_asyncSlots, [] (const AsyncReadbackSlot & slot) {
			return slot.state != CopyState::Free;
		});
	}

	bool
	Recorder::recordFrameCopy (const Vulkan::CommandBuffer & commandBuffer, const Vulkan::Image & image, VkImageLayout finalLayout, uint32_t frameSlot) noexcept
	{
		const Base::MutexLock lock{m_captureAccess};

		if ( !m_isRecording || m_recordedSlot != NoSlot )
		{
			return false;
		}

		/* The encoding thread could not write the file (traced there): the recording stops here, at a frame boundary. */
		if ( this->outputWriteFailed() )
		{
			TraceError{ClassId} << "Recording stopped: its output file can no longer be written.";

			this->stopRecordingLocked();

			return false;
		}

		/* The recording size is locked at start: a resized swap-chain cannot be copied into the slots any more. The
		 * slots it opens become CFR duplicates of the last good frame. */
		if ( const auto & extent = image.createInfo().extent; (extent.width & ~1U) != m_recordWidth || (extent.height & ~1U) != m_recordHeight )
		{
			if ( !m_extentMismatchTraced )
			{
				TraceWarning{ClassId} << "The swap-chain is " << extent.width << "x" << extent.height << " while the rush records " << m_recordWidth << "x" << m_recordHeight << ": frames are no longer captured until it comes back to that size.";

				m_extentMismatchTraced = true;
			}

			return false;
		}

		const auto slotIndex = m_hardwareSession != nullptr ?
			this->recordHardwareCopy(commandBuffer, image, finalLayout) :
			this->recordReadbackCopy(commandBuffer, image, finalLayout);

		if ( slotIndex == NoSlot )
		{
			return false;
		}

		const auto cfrSlot = this->cfrSlotAt(std::chrono::steady_clock::now());

		if ( m_hardwareSession != nullptr )
		{
			auto & slot = m_hardwareSlots[slotIndex];
			slot.cfrSlot = cfrSlot;
			slot.frameSlot = frameSlot;
			slot.state.store(CopyState::Recorded, std::memory_order_release);
		}
		else
		{
			auto & slot = m_asyncSlots[slotIndex];
			slot.cfrSlot = cfrSlot;
			slot.frameSlot = frameSlot;
			slot.state = CopyState::Recorded;
		}

		m_lastCapturedSlot = cfrSlot;
		m_recordedSlot = slotIndex;

		return true;
	}

	void
	Recorder::confirmSubmit (bool submitted) noexcept
	{
		const Base::MutexLock lock{m_captureAccess};

		if ( m_recordedSlot == NoSlot )
		{
			return;
		}

		/* An abandoned frame never executed its copy: the slot is free again, and its CFR slot is filled downstream. */
		const auto state = submitted ? CopyState::Submitted : CopyState::Free;

		if ( m_hardwareSession != nullptr )
		{
			m_hardwareSlots[m_recordedSlot].state.store(state, std::memory_order_release);
		}
		else
		{
			m_asyncSlots[m_recordedSlot].state = state;

			if ( submitted && m_currentSession != nullptr )
			{
				++m_currentSession->captureCount;
			}
		}

		m_recordedSlot = NoSlot;

		if ( m_stopPending && !this->copiesInFlight() )
		{
			this->closeSession();
		}
	}

	void
	Recorder::onFrameSlotRetired (uint32_t frameSlot) noexcept
	{
		if ( !m_sessionOpen.load(std::memory_order_acquire) )
		{
			return;
		}

		const Base::MutexLock lock{m_captureAccess};

		if ( !m_sessionOpen.load(std::memory_order_acquire) )
		{
			return;
		}

		this->retireCopies(frameSlot, false);
		this->harvestTransfers(false);

		if ( m_stopPending && !this->copiesInFlight() )
		{
			this->closeSession();
		}
	}

	void
	Recorder::onDeviceIdle () noexcept
	{
		if ( !m_sessionOpen.load(std::memory_order_acquire) )
		{
			return;
		}

		const Base::MutexLock lock{m_captureAccess};

		if ( !m_sessionOpen.load(std::memory_order_acquire) )
		{
			return;
		}

		this->retireCopies(0, true);
		this->harvestTransfers(false);

		if ( m_stopPending && !this->copiesInFlight() )
		{
			this->closeSession();
		}
	}

	void
	Recorder::retireCopies (uint32_t frameSlot, bool everyFrameSlot) noexcept
	{
		if ( m_hardwareSession != nullptr )
		{
			for ( size_t index = 0; index < HardwareSlotCount; index++ )
			{
				auto & slot = m_hardwareSlots[index];

				if ( slot.state.load(std::memory_order_acquire) != CopyState::Submitted || (!everyFrameSlot && slot.frameSlot != frameSlot) )
				{
					continue;
				}

				/* The snapshot is complete: the encoding thread converts it and frees the slot. A frame slot carries
				 * one copy at most, and frame slots retire in submission order, so the queue keeps capture order. */
				slot.state.store(CopyState::Queued, std::memory_order_release);

				{
					const Base::MutexLock queueLock{m_hardwareSession->queueMutex};

					m_hardwareSession->readySlots.push_back(index);
				}

				m_hardwareSession->queueCV.notify_one();
			}

			return;
		}

		if ( m_currentSession == nullptr )
		{
			return;
		}

		for ( size_t index = 0; index < AsyncBufferCount; index++ )
		{
			auto & slot = m_asyncSlots[index];

			if ( slot.state != CopyState::Submitted || (!everyFrameSlot && slot.frameSlot != frameSlot) )
			{
				continue;
			}

			if ( !m_useTransferQueue )
			{
				this->harvestReadback(index);

				continue;
			}

			/* The device-local copy is complete: the transfer queue moves it to the host on the DMA engine. The frame's
			 * fence was waited on the host, which orders this submit after it. */
			const auto * transferQueue = m_renderer.device()->getGraphicsTransferQueue(Vulkan::QueuePriority::High);
			const auto frameBytes = static_cast< VkDeviceSize >(m_recordWidth) * m_recordHeight * 4;

			if ( transferQueue == nullptr ||
				!(*slot.transferCommandBuffer).reset() ||
				!slot.transferCommandBuffer->begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT) )
			{
				slot.state = CopyState::Free;

				continue;
			}

			slot.transferCommandBuffer->copy(*slot.deviceLocalBuffer, *slot.stagingBuffer, 0, 0, frameBytes);

			if ( !slot.transferCommandBuffer->end() || !(*slot.fence).reset() || !transferQueue->submit(*slot.transferCommandBuffer, Vulkan::SynchInfo{}.withFence(slot.fence->handle())) )
			{
				slot.state = CopyState::Free;

				continue;
			}

			slot.state = CopyState::Transferring;
		}
	}

	void
	Recorder::harvestTransfers (bool wait) noexcept
	{
		if ( m_currentSession == nullptr || !m_useTransferQueue )
		{
			return;
		}

		for ( size_t index = 0; index < AsyncBufferCount; index++ )
		{
			auto & slot = m_asyncSlots[index];

			if ( slot.state != CopyState::Transferring )
			{
				continue;
			}

			if ( wait )
			{
				static_cast< void >(slot.fence->wait());
			}
			else if ( slot.fence->getStatus() != Vulkan::Sync::FenceStatus::Ready )
			{
				continue;
			}

			this->harvestReadback(index);
		}
	}

	size_t
	Recorder::recordReadbackCopy (const Vulkan::CommandBuffer & commandBuffer, const Vulkan::Image & image, VkImageLayout finalLayout) noexcept
	{
		/* Backpressure: when the encoder falls behind, stop capturing so the grab buffer stays bounded. The skipped
		 * slots become duplicated frames in the CFR output — the timeline never drifts. */
		{
			const Base::MutexLock lock{m_currentSession->queueMutex};

			if ( m_currentSession->frameQueue.size() >= m_maxQueuedFrames )
			{
				++m_currentSession->skippedCaptures;

				return NoSlot;
			}
		}

		size_t slotIndex = NoSlot;

		for ( size_t index = 0; index < AsyncBufferCount; index++ )
		{
			if ( m_asyncSlots[index].state == CopyState::Free )
			{
				slotIndex = index;

				break;
			}
		}

		if ( slotIndex == NoSlot )
		{
			++m_currentSession->skippedCaptures;

			return NoSlot;
		}

		auto & slot = m_asyncSlots[slotIndex];
		const auto & destination = m_useTransferQueue ? *slot.deviceLocalBuffer : *slot.stagingBuffer;

		/* The last pass left the image in its final layout: its colour writes are made available to the transfer, then
		 * the image goes back to that layout for the present, which waits on the semaphore this very submit signals. */
		commandBuffer.pipelineBarrier(
			Vulkan::Sync::ImageMemoryBarrier{image, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, finalLayout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT},
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			VK_PIPELINE_STAGE_TRANSFER_BIT
		);

		VkBufferImageCopy region{};
		region.imageSubresource = {
			.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
			.mipLevel = 0,
			.baseArrayLayer = 0,
			.layerCount = 1
		};
		region.imageExtent = {
			.width = m_recordWidth,
			.height = m_recordHeight,
			.depth = 1
		};

		commandBuffer.copyImageToBuffer(image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, destination, region);

		commandBuffer.pipelineBarrier(
			Vulkan::Sync::ImageMemoryBarrier{image, VK_ACCESS_TRANSFER_READ_BIT, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, finalLayout, VK_IMAGE_ASPECT_COLOR_BIT},
			VK_PIPELINE_STAGE_TRANSFER_BIT,
			VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT
		);

		/* The copy is made visible to the host reads that follow the fence (the transfer-queue DMA is ordered by the
		 * host wait of that fence instead). */
		if ( !m_useTransferQueue )
		{
			commandBuffer.pipelineBarrier(
				Vulkan::Sync::BufferMemoryBarrier{*slot.stagingBuffer, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT},
				VK_PIPELINE_STAGE_TRANSFER_BIT,
				VK_PIPELINE_STAGE_HOST_BIT
			);
		}

		return slotIndex;
	}

	size_t
	Recorder::recordHardwareCopy (const Vulkan::CommandBuffer & commandBuffer, const Vulkan::Image & image, VkImageLayout finalLayout) noexcept
	{
		/* Find a free snapshot slot; when the encoder is behind (it should never be — this is silicon), the capture is
		 * skipped and becomes a CFR duplicate. */
		size_t slotIndex = NoSlot;

		for ( size_t index = 0; index < HardwareSlotCount; index++ )
		{
			if ( m_hardwareSlots[index].state.load(std::memory_order_acquire) == CopyState::Free )
			{
				slotIndex = index;

				break;
			}
		}

		if ( slotIndex == NoSlot )
		{
			++m_hardwareSession->skippedCaptures;

			return NoSlot;
		}

		const auto & snapshot = *m_hardwareSlots[slotIndex].image;

		/* Swap-chain: final layout -> TRANSFER_SRC, its colour writes made available to the transfer. The snapshot's
		 * previous content is fully overwritten (UNDEFINED). */
		{
			const std::array< VkImageMemoryBarrier, 2 > barriers{
				Vulkan::Sync::ImageMemoryBarrier{image, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, finalLayout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT}.get(),
				Vulkan::Sync::ImageMemoryBarrier{snapshot, 0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT}.get()
			};

			commandBuffer.pipelineBarrier({}, {}, barriers, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
		}

		VkImageCopy region{};
		region.srcSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1};
		region.dstSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1};
		region.extent = {.width = m_recordWidth, .height = m_recordHeight, .depth = 1};

		commandBuffer.copyImage(image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, snapshot, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, region);

		/* Swap-chain back to its final layout for the present; snapshot to SHADER_READ_ONLY for the converter, which
		 * reads it after the frame's fence. */
		commandBuffer.pipelineBarrier(
			Vulkan::Sync::ImageMemoryBarrier{image, VK_ACCESS_TRANSFER_READ_BIT, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, finalLayout, VK_IMAGE_ASPECT_COLOR_BIT},
			VK_PIPELINE_STAGE_TRANSFER_BIT,
			VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT
		);

		commandBuffer.pipelineBarrier(
			Vulkan::Sync::ImageMemoryBarrier{snapshot, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT},
			VK_PIPELINE_STAGE_TRANSFER_BIT,
			VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT
		);

		return slotIndex;
	}

	void
	Recorder::EncodingSession::encodingThreadFunc (const std::stop_token & stopToken) noexcept
	{
		FrameSlot localFrame;

		/* Stats tracking. */
		auto statsLastTime = std::chrono::steady_clock::now();
		auto lastAdaptTime = statsLastTime;
		uint64_t statsFrameCount = 0;
		uint64_t statsEncodedBytes = 0;
		uint64_t lastCaptureCount = captureCount.load();
		size_t depthAfterPop = 0;

		while ( true )
		{
			/* Wait for a frame to be available or thread stop signal. */
			{
				Base::MutexLock lock{queueMutex};

				/* NOTE: False only when the stop is requested AND the queue is empty: the frames queued before the stop are
				 * still encoded. */
				if ( !queueCV.wait(lock, stopToken, [this] () EMEN_REQUIRES(queueMutex) {
					return !frameQueue.empty();
				}) )
				{
					break; /* Thread stop requested and queue is drained. */
				}

				/* Move frame data out of the queue (zero-copy). */
				localFrame = std::move(frameQueue.front());
				frameQueue.pop_front();

				depthAfterPop = frameQueue.size();
			}

			/* Adaptive encoder speed: the quality floats to the best the CPU can
			 * sustain at the capture rate. A grab buffer stuck at its bound means the
			 * encoder is the bottleneck (captures are being skipped and duplicated
			 * downstream): trade encoding effort for REAL frames. Ease back toward
			 * the preset effort once the buffer drains. */
			if ( const auto nowAdapt = std::chrono::steady_clock::now(); nowAdapt - lastAdaptTime >= std::chrono::seconds{1} )
			{
				lastAdaptTime = nowAdapt;

				const auto speed = cpuUsedCurrent.load();

				/* Speed 5 is the ceiling of libvpx's good-quality mode (6+ belongs to
				 * the realtime path, which this recorder does not use). */
				if ( depthAfterPop + 2 >= maxQueuedFrames && speed < 5 )
				{
					cpuUsedCurrent = speed + 1;
					vpx_codec_control(&codec, VP8E_SET_CPUUSED, speed + 1);

					TraceInfo{Recorder::ClassId} << "Grab buffer full: encoder speed raised to cpuUsed=" << speed + 1 << " to keep real frames flowing.";
				}
				else if ( depthAfterPop <= maxQueuedFrames / 4 && speed > cpuUsedBase )
				{
					cpuUsedCurrent = speed - 1;
					vpx_codec_control(&codec, VP8E_SET_CPUUSED, speed - 1);

					TraceInfo{Recorder::ClassId} << "Encoder ahead: speed lowered back to cpuUsed=" << speed - 1 << " (quality recovering).";
				}
			}

			/* CFR slot of this frame (wall-clock); keep the sequence strictly
			 * monotonic when clock jitter lands two captures in the same slot. */
			auto pts = localFrame.pts;

			if ( pts <= lastEncodedPts )
			{
				pts = lastEncodedPts + 1;
			}

			/* Constant frame rate: fill the missing slots (renderer slower than the
			 * target FPS, backpressure skips) by re-encoding the PREVIOUS image —
			 * vpxImage still holds its planes until the conversion below overwrites
			 * them, and a static VP9 frame costs almost nothing. The timeline stays
			 * gapless so playback never judders and the audio tracks stay in sync. */
			if ( lastEncodedPts >= 0 )
			{
				for ( auto fill = lastEncodedPts + 1; fill < pts; fill++ )
				{
					if ( !this->encodeImageAt(fill, statsEncodedBytes) )
					{
						break;
					}

					frameCount++;
					duplicatedFrames++;
					lastEncodedPts = fill;
				}
			}

			/* Convert BGRA to I420 using the selected SIMD path. */
			bgraToI420(
				localFrame.data.data(),
				recordWidth, recordHeight,
				vpxImage.planes[0],
				vpxImage.planes[1],
				vpxImage.planes[2]
			);

			if ( !this->encodeImageAt(pts, statsEncodedBytes) )
			{
				continue;
			}

			frameCount++;
			lastEncodedPts = pts;

			/* Recycle the frame buffer back to the free pool. */
			{
				const Base::MutexLock lock{queueMutex};

				freeFrames.push_back(std::move(localFrame));
			}

			/* Periodic stats output. */
			if ( showStatistics )
			{
				statsFrameCount++;

				const auto now = std::chrono::steady_clock::now();
				const auto elapsed = std::chrono::duration_cast< std::chrono::milliseconds >(now - statsLastTime).count();

				if ( elapsed >= 500 )
				{
					const double encodeFPS = static_cast< double >(statsFrameCount) * 1000.0 / static_cast< double >(elapsed);
					const double bitrateKbps = static_cast< double >(statsEncodedBytes) * 8.0 / static_cast< double >(elapsed);

					const uint64_t currentCaptures = captureCount.load();
					const double captureFPS = static_cast< double >(currentCaptures - lastCaptureCount) * 1000.0 / static_cast< double >(elapsed);

					size_t queueDepth = 0;

					{
						const Base::MutexLock lock{queueMutex};

						queueDepth = frameQueue.size();
					}

					TraceInfo{Recorder::ClassId}
						<< "[Stats] Frames: " << frameCount
						<< " | Capture: " << captureFPS << "/" << targetFramerate << " FPS"
						<< " | Encode: " << encodeFPS << " FPS"
						<< " | Queue: " << queueDepth
						<< " | Skipped: " << skippedCaptures.load()
						<< " | Duplicated: " << duplicatedFrames
						<< " | Speed: " << cpuUsedCurrent.load()
						<< " | Bitrate: " << bitrateKbps << " kbps";

					statsLastTime = now;
					statsFrameCount = 0;
					statsEncodedBytes = 0;
					lastCaptureCount = currentCaptures;
				}
			}
		}

		/* Queue drained and thread stop requested — finalize the session. */
		this->finalize();
		finished = true;
	}

	bool
	Recorder::EncodingSession::encodeImageAt (vpx_codec_pts_t pts, uint64_t & encodedBytes) noexcept
	{
		/* The file can no longer be written: the frames still queued are dropped, not encoded for nothing. */
		if ( writeFailed.load(std::memory_order_acquire) )
		{
			return true;
		}

		/* NOTE: GOOD_QUALITY deadline — the studio recorder has no realtime notion
		 * (owner decision, Aug 2026): the encoder works in libvpx's quality path and
		 * takes the time each frame needs. Throughput is protected by the ADAPTIVE
		 * cpuUsed (1..5 inside the good-quality mode) and by the grab buffer, never
		 * by lowering the per-frame time budget. */
		const auto encodeResult = vpx_codec_encode(
			&codec,
			&vpxImage,
			pts,
			1, /* Duration = 1 tick for stable rate control. */
			0,
			VPX_DL_GOOD_QUALITY
		);

		if ( encodeResult != VPX_CODEC_OK )
		{
			TraceError{Recorder::ClassId} << "VP9 encoding failed for frame " << frameCount << " : " << vpx_codec_err_to_string(encodeResult);

			return false;
		}

		/* Write encoded packets to the IVF file. */
		const vpx_codec_cx_pkt_t * pkt = nullptr;
		vpx_codec_iter_t iter = nullptr;

		while ( (pkt = vpx_codec_get_cx_data(&codec, &iter)) != nullptr )
		{
			if ( pkt->kind == VPX_CODEC_CX_FRAME_PKT )
			{
				/* NOTE: a failed write is traced and latched once (writeOutput()); the recorder then stops the session. */
				if ( this->writeIVFFrame(pkt->data.frame.buf, pkt->data.frame.sz, static_cast< uint64_t >(pkt->data.frame.pts)) )
				{
					encodedBytes += pkt->data.frame.sz;
				}
			}
		}

		return true;
	}

	void
	Recorder::EncodingSession::finalize () noexcept
	{
		/* Flush encoder: keep sending NULL frames until no packet comes out — with
		 * g_lag_in_frames = 16 a single flush call would leave up to 16 lookahead
		 * frames inside the encoder. */
		if ( codecInitialized && !writeFailed.load(std::memory_order_acquire) )
		{
			auto flushPts = lastEncodedPts + 1;
			bool gotPackets = true;

			while ( gotPackets )
			{
				vpx_codec_encode(&codec, nullptr, flushPts++, 1, 0, VPX_DL_GOOD_QUALITY);

				gotPackets = false;

				const vpx_codec_cx_pkt_t * pkt = nullptr;
				vpx_codec_iter_t iter = nullptr;

				while ( (pkt = vpx_codec_get_cx_data(&codec, &iter)) != nullptr )
				{
					if ( pkt->kind == VPX_CODEC_CX_FRAME_PKT )
					{
						/* NOTE: these frames were counted as images when they went in: writeIVFFrame() counts them as written. */
						static_cast< void >(this->writeIVFFrame(pkt->data.frame.buf, pkt->data.frame.sz, static_cast< uint64_t >(pkt->data.frame.pts)));

						gotPackets = true;
					}
				}
			}
		}

		/* Patch frame count in IVF header (a truncated file keeps 0: its frames are what is there). */
		if ( !writeFailed.load(std::memory_order_acquire) && !this->patchIVFFrameCount() )
		{
			TraceWarning{Recorder::ClassId} << "Failed to patch the IVF frame count in " << IO::toU8String(outputPath) << " !";
		}

		/* Close output file. */
		closeOutput(outputFile.release(), outputPath, writeFailed);

		/* Destroy codec and image. */
		if ( codecInitialized )
		{
			vpx_codec_destroy(&codec);
			vpx_img_free(&vpxImage);
			codecInitialized = false;
		}

		/* Release frame buffers. */
		{
			const Base::MutexLock lock{queueMutex};

			frameQueue.clear();
			freeFrames.clear();
		}

		if ( writeFailed.load(std::memory_order_acquire) )
		{
			TraceError{Recorder::ClassId} << "Encoding session TRUNCATED: " << writtenFrames << " frames written to " << IO::toU8String(outputPath) << " before a write failed, the frames after it are lost.";

			return;
		}

		TraceSuccess{Recorder::ClassId} << "Encoding session finalized: " << writtenFrames << " frames written to " << IO::toU8String(outputPath) << " (" << duplicatedFrames << " CFR filler frames, " << skippedCaptures.load() << " captures skipped by backpressure).";
	}

	Recorder::EncodingSession::~EncodingSession () noexcept
	{
		/* NOTE: A session destroyed while its thread still waits: the stop request wakes it (it drains, then finalizes). */
		encodingThread.requestStop();
		encodingThread.join();

		/* Safety net: clean up if finalize() was not called. */
		if ( codecInitialized )
		{
			vpx_codec_destroy(&codec);
			vpx_img_free(&vpxImage);
			codecInitialized = false;
		}

		/* NOTE: the OutputFile deleter closes a file finalize() did not. */
	}

	void
	Recorder::cleanupFinishedSessions () noexcept
	{
		std::erase_if(m_finishingSessions, [] (const auto & session) {
			if ( session->finished.load() )
			{
				session->encodingThread.join();

				return true;
			}

			return false;
		});
	}

	bool
	Recorder::EncodingSession::writeIVFFileHeader () noexcept
	{
		/* IVF file header: 32 bytes.
		 * Bytes 0-3   : "DKIF" signature
		 * Bytes 4-5   : version (0)
		 * Bytes 6-7   : header length (32)
		 * Bytes 8-11  : codec FourCC ("VP90")
		 * Bytes 12-13 : width
		 * Bytes 14-15 : height
		 * Bytes 16-19 : time base denominator — ffmpeg reads this field as den
		 * Bytes 20-23 : time base numerator — ffmpeg reads this field as num
		 * Bytes 24-27 : frame count (patched later)
		 * Bytes 28-31 : unused (0)
		 */
		std::array< uint8_t, 32 > header{};

		header[0] = 'D';
		header[1] = 'K';
		header[2] = 'I';
		header[3] = 'F';

		writeLE16(header.data() + 4, 0);	  /* Version. */
		writeLE16(header.data() + 6, 32);	 /* Header length. */

		header[8]  = 'V';
		header[9]  = 'P';
		header[10] = '9';
		header[11] = '0';

		writeLE16(header.data() + 12, static_cast< uint16_t >(recordWidth));
		writeLE16(header.data() + 14, static_cast< uint16_t >(recordHeight));
		writeLE32(header.data() + 16, targetFramerate); /* Time base denominator (ffmpeg reads as den). */
		writeLE32(header.data() + 20, 1);									/* Time base numerator (ffmpeg reads as num). */
		writeLE32(header.data() + 24, 0);			 /* Frame count (patched on stop). */
		writeLE32(header.data() + 28, 0);			 /* Unused. */

		return writeOutput(outputFile.get(), header.data(), header.size(), outputPath, writeFailed);
	}

	bool
	Recorder::EncodingSession::writeIVFFrameHeader (uint32_t frameSize, uint64_t pts) noexcept
	{
		/* IVF frame header: 12 bytes.
		 * Bytes 0-3 : frame size
		 * Bytes 4-11: presentation timestamp
		 */
		std::array< uint8_t, 12 > header{};

		writeLE32(header.data(), frameSize);
		writeLE64(header.data() + 4, pts);

		return writeOutput(outputFile.get(), header.data(), header.size(), outputPath, writeFailed);
	}

	bool
	Recorder::EncodingSession::writeIVFFrame (const void * data, size_t size, uint64_t pts) noexcept
	{
		/* An IVF frame size is 32 bits: a larger packet cannot be stored (a VP9 frame is far below it). */
		if ( size > std::numeric_limits< uint32_t >::max() )
		{
			TraceError{Recorder::ClassId} << "A " << size << "-byte VP9 packet does not fit an IVF frame ! The recording stops.";

			writeFailed.store(true, std::memory_order_release);

			return false;
		}

		if ( !this->writeIVFFrameHeader(static_cast< uint32_t >(size), pts) || !writeOutput(outputFile.get(), data, size, outputPath, writeFailed) )
		{
			return false;
		}

		writtenFrames++;

		return true;
	}

	bool
	Recorder::EncodingSession::patchIVFFrameCount () const noexcept
	{
		if ( outputFile == nullptr )
		{
			return false;
		}

		/* Seek to byte 24 in the IVF header and write the frame count. */
		if ( std::fseek(outputFile.get(), 24, SEEK_SET) != 0 )
		{
			return false;
		}

		std::array< uint8_t, 4 > buf{};
		writeLE32(buf.data(), static_cast< uint32_t >(writtenFrames));

		if ( std::fwrite(buf.data(), 1, buf.size(), outputFile.get()) != buf.size() )
		{
			return false;
		}

		/* Seek back to end. */
		static_cast< void >(std::fseek(outputFile.get(), 0, SEEK_END));

		return true;
	}

	bool
	Recorder::createAsyncResources () noexcept
	{
		const auto device = m_renderer.device();

		if ( device == nullptr )
		{
			return false;
		}

		/* Detect dedicated transfer queue availability. */
		m_graphicsFamilyIndex = device->getGraphicsFamilyIndex();

		if ( device->hasTransferQueues() && device->getTransferFamilyIndex() != m_graphicsFamilyIndex )
		{
			m_useTransferQueue = true;
			m_transferFamilyIndex = device->getTransferFamilyIndex();

			TraceInfo{ClassId} << "Dedicated transfer queue detected (family " << m_transferFamilyIndex << "), enabling DMA readback path.";
		}
		else
		{
			m_useTransferQueue = false;
		}

		/* NOTE: The copy of the swap-chain image itself is recorded in the frame's command buffer
		 * (recordReadbackCopy()): only the transfer-queue DMA needs command buffers of its own. */
		/* Create transfer command pool if using dedicated transfer queue. */
		if ( m_useTransferQueue )
		{
			m_transferCommandPool = std::make_shared< Vulkan::CommandPool >(device, m_transferFamilyIndex, true, true, false);
			m_transferCommandPool->setIdentifier(ClassId, "TransferReadback", "CommandPool");

			if ( !m_transferCommandPool->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create transfer readback command pool !";

				m_transferCommandPool.reset();

				return false;
			}
		}

		const auto frameBytes = static_cast< VkDeviceSize >(m_recordWidth) * m_recordHeight * 4;

		for ( size_t index = 0; index < AsyncBufferCount; index++ )
		{
			auto & slot = m_asyncSlots[index];

			/* Create a host-visible staging buffer with cached memory for fast CPU reads. */
			slot.stagingBuffer = std::make_unique< Vulkan::Buffer >(device, static_cast< VkBufferCreateFlags >(0), frameBytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true);
			slot.stagingBuffer->setMemoryFamily(Vulkan::MemoryFamily::Video, ClassId);
			slot.stagingBuffer->setHostReadable(true);

			if ( !slot.stagingBuffer->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create async readback staging buffer #" << index << " !";

				return false;
			}

			/* Persistently map the staging buffer to avoid per-frame map/unmap driver calls. */
			slot.mappedPtr = slot.stagingBuffer->mapMemoryAs< uint8_t >();

			if ( slot.mappedPtr == nullptr )
			{
				TraceError{ClassId} << "Unable to persistently map staging buffer #" << index << " !";

				return false;
			}

			slot.state = CopyState::Free;

			/* Create transfer queue resources per slot. */
			if ( m_useTransferQueue )
			{
				/* Device-local intermediate buffer for two-step readback. */
				slot.deviceLocalBuffer = std::make_unique< Vulkan::Buffer >(device, static_cast< VkBufferCreateFlags >(0), frameBytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false);
				slot.deviceLocalBuffer->setMemoryFamily(Vulkan::MemoryFamily::Video, ClassId);

				if ( !slot.deviceLocalBuffer->createOnHardware() )
				{
					TraceError{ClassId} << "Unable to create device-local intermediate buffer #" << index << " !";

					return false;
				}

				/* Transfer command buffer for DMA copy (device-local → host-visible). */
				slot.transferCommandBuffer = std::make_unique< Vulkan::CommandBuffer >(m_transferCommandPool, true);

				if ( !slot.transferCommandBuffer->isCreated() )
				{
					TraceError{ClassId} << "Unable to allocate transfer command buffer #" << index << " !";

					return false;
				}

				/* Created signaled: safe for an unconditional wait on destroy. */
				slot.fence = std::make_unique< Vulkan::Sync::Fence >(device, VK_FENCE_CREATE_SIGNALED_BIT);

				if ( !slot.fence->createOnHardware() )
				{
					TraceError{ClassId} << "Unable to create transfer readback fence #" << index << " !";

					return false;
				}
			}
		}

		return true;
	}

	void
	Recorder::destroyAsyncResources () noexcept
	{
		/* Unconditionally wait on every DMA fence before destroying.
		 * - Never submitted: still SIGNALED from creation → returns immediately.
		 * - Submitted + completed: SIGNALED by GPU → returns immediately.
		 * - Submitted + in-flight: blocks until GPU finishes.
		 * NOTE: The frame copies are behind the renderer's fences, which closeSession() waited for. */
		for ( auto & slot : m_asyncSlots )
		{
			if ( slot.fence != nullptr )
			{
				static_cast< void >(slot.fence->wait());
			}

			slot.state = CopyState::Free;
		}

		/* Destroy in reverse order: command buffers, fences, staging buffers, then pool. */
		for ( auto & slot : m_asyncSlots )
		{
			/* Transfer queue resources. */
			slot.transferCommandBuffer = nullptr;
			slot.fence = nullptr;
			slot.deviceLocalBuffer.reset();

			/* Unmap persistently mapped staging buffer before destroying it. */
			if ( slot.mappedPtr != nullptr )
			{
				slot.stagingBuffer->unmapMemory();
				slot.mappedPtr = nullptr;
			}

			slot.stagingBuffer.reset();
		}

		m_transferCommandPool.reset();
		m_useTransferQueue = false;
	}

	bool
	Recorder::startHardwareRecording (const std::filesystem::path & outputPath) noexcept
	{
		const auto device = m_renderer.device();

		/* GPU BGRA->NV12 converter. */
		m_frameConverter = std::make_unique< VideoFrameConverter >(device, m_renderer.shaderManager());

		if ( !m_frameConverter->create(m_recordWidth, m_recordHeight) )
		{
			Tracer::error(ClassId, "Unable to create the frame converter !");

			m_frameConverter.reset();

			return false;
		}

		/* Hardware encoder settings. ALL-INTRA (idrPeriod 1): every frame is an IDR —
		 * the professional mezzanine layout (ProRes-like): frame-exact seeking, no
		 * error propagation, ideal for editing. It also sidesteps a P-frame DPB
		 * reference issue still under investigation on NVIDIA (see Graphics/AGENTS.md).
		 * Bitrates are raised accordingly (intra costs 2-3x for the same quality). */
		Vulkan::VideoEncoderH265::Settings encoderSettings{};
		encoderSettings.width = m_recordWidth;
		encoderSettings.height = m_recordHeight;
		encoderSettings.frameRate = m_targetFramerate;
		encoderSettings.idrPeriod = 1;

		switch ( m_qualityPreset )
		{
			case QualityPreset::Low:	encoderSettings.averageBitrateKbps = 8000; break;
			case QualityPreset::Medium: encoderSettings.averageBitrateKbps = 16000; break;
			case QualityPreset::High:   encoderSettings.averageBitrateKbps = 30000; break;
			case QualityPreset::Ultra:  encoderSettings.averageBitrateKbps = 60000; break;
		}

		encoderSettings.maximumBitrateKbps = encoderSettings.averageBitrateKbps * 3 / 2;

		m_hardwareEncoder = std::make_unique< Vulkan::VideoEncoderH265 >(device);

		if ( !m_hardwareEncoder->create(encoderSettings) )
		{
			Tracer::error(ClassId, "Unable to create the hardware encoder !");

			m_hardwareEncoder.reset();
			m_frameConverter.reset();

			return false;
		}

		/* Snapshot slots (GPU-only copies of the swap-chain, recorded in the frame's command buffer). */
		for ( auto & slot : m_hardwareSlots )
		{
			slot.image = std::make_shared< Vulkan::Image >(
				device, VK_IMAGE_TYPE_2D, VK_FORMAT_B8G8R8A8_UNORM,
				VkExtent3D{
					.width = m_recordWidth,
					.height = m_recordHeight,
					.depth = 1
				},
				VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
			);
			slot.image->setIdentifier(ClassId, "HardwareSnapshot", "Image");
			slot.image->setMemoryFamily(Vulkan::MemoryFamily::Video, ClassId);

			if ( !slot.image->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create a hardware snapshot image !");

				return false;
			}

			constexpr VkImageSubresourceRange fullRange{
				.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
				.baseMipLevel = 0,
				.levelCount = 1,
				.baseArrayLayer = 0,
				.layerCount = 1
			};

			slot.view = std::make_shared< Vulkan::ImageView >(slot.image, VK_IMAGE_VIEW_TYPE_2D, fullRange);
			slot.view->setIdentifier(ClassId, "HardwareSnapshot", "ImageView");

			if ( !slot.view->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create a hardware snapshot view !");

				return false;
			}

			slot.state.store(CopyState::Free, std::memory_order_release);
		}

		/* Elementary stream file, driver-encoded VPS/SPS/PPS first. */
		m_hardwareSession = std::make_unique< HardwareSession >();
		m_hardwareSession->outputPath = outputPath;

		m_hardwareSession->outputFile.reset(openOutputFile(outputPath));

		if ( m_hardwareSession->outputFile == nullptr )
		{
			TraceError{ClassId} << "Unable to open output file " << IO::toU8String(outputPath) << " !";

			m_hardwareSession.reset();

			return false;
		}

		const auto & header = m_hardwareEncoder->headerBytes();

		if ( !writeOutput(m_hardwareSession->outputFile.get(), header.data(), header.size(), outputPath, m_hardwareSession->writeFailed) )
		{
			m_hardwareSession.reset();

			return false;
		}

		m_recordStartTime = std::chrono::steady_clock::now();
		m_lastCapturedSlot = -1;
		m_recordedSlot = NoSlot;
		m_stopPending = false;
		m_extentMismatchTraced = false;
		if ( !m_hardwareSession->encodingThread.start([this, session = m_hardwareSession.get()] (const std::stop_token & stopToken) { this->hardwareEncodingLoop(*session, stopToken); }) )
		{
			/* The system refused the thread (Base::Thread traced why): the recording is refused (owner policy, 2026-10-07). */
			TraceError{ClassId} << "Unable to start the hardware encoding thread: the recording is refused !";

			m_hardwareSession.reset();

			return false;
		}

		m_sessionOpen.store(true, std::memory_order_release);
		m_isRecording.store(true, std::memory_order_release);

		TraceSuccess{ClassId} << "Recording started : " << m_recordWidth << "x" << m_recordHeight << " @ " << m_targetFramerate << " FPS [Hardware H.265 / " << qualityPresetToString(m_qualityPreset) << "] -> " << IO::toU8String(outputPath);

		return true;
	}

	void
	Recorder::hardwareEncodingLoop (HardwareSession & hardwareSession, const std::stop_token & stopToken) noexcept
	{
		auto * session = &hardwareSession;
		std::vector< uint8_t > packet;

		const auto writePacket = [session, &packet] () {
			if ( writeOutput(session->outputFile.get(), packet.data(), packet.size(), session->outputPath, session->writeFailed) )
			{
				session->frameCount++;
			}
		};

		while ( true )
		{
			size_t slotIndex = 0;

			{
				Base::MutexLock lock{session->queueMutex};

				/* NOTE: False only when the stop is requested AND no slot is ready: the queued slots are still encoded. */
				if ( !session->queueCV.wait(lock, stopToken, [session] () EMEN_REQUIRES(session->queueMutex) {
					return !session->readySlots.empty();
				}) )
				{
					break;
				}

				slotIndex = session->readySlots.front();
				session->readySlots.pop_front();
			}

			/* The frame's fence was waited before the slot was queued (retireCopies()): the snapshot is complete. */
			auto & slot = m_hardwareSlots[slotIndex];

			auto cfrSlot = slot.cfrSlot;

			if ( cfrSlot <= session->lastCfrSlot )
			{
				cfrSlot = session->lastCfrSlot + 1;
			}

			bool wasIDR = false;
			bool failed = false;

			/* Constant frame rate: fill the missing slots by re-encoding the previous
			 * frame (the converter planes still hold it — silicon makes this cheap). */
			if ( session->lastCfrSlot >= 0 )
			{
				for ( auto fill = session->lastCfrSlot + 1; fill < cfrSlot; fill++ )
				{
					if ( !m_hardwareEncoder->encodeFrame(*m_frameConverter->lumaImage(), *m_frameConverter->chromaImage(), packet, wasIDR) )
					{
						Tracer::error(ClassId, "Hardware CFR filler encode failed !");

						failed = true;

						break;
					}

					writePacket();
					session->duplicatedFrames++;
				}
			}

			if ( failed )
			{
				slot.state.store(CopyState::Free, std::memory_order_release);

				break;
			}

			/* Convert this snapshot and free the slot for the capture side. */
			if ( !m_frameConverter->convertFrom(slot.view) )
			{
				Tracer::error(ClassId, "Hardware frame conversion failed !");

				slot.state.store(CopyState::Free, std::memory_order_release);

				break;
			}

			slot.state.store(CopyState::Free, std::memory_order_release);

			if ( !m_hardwareEncoder->encodeFrame(*m_frameConverter->lumaImage(), *m_frameConverter->chromaImage(), packet, wasIDR) )
			{
				Tracer::error(ClassId, "Hardware frame encode failed !");

				break;
			}

			writePacket();
			session->lastCfrSlot = cfrSlot;
		}

		closeOutput(session->outputFile.release(), session->outputPath, session->writeFailed);

		if ( session->writeFailed.load(std::memory_order_acquire) )
		{
			TraceError{ClassId} << "Hardware encoding session TRUNCATED: " << session->frameCount << " frames written to " << IO::toU8String(session->outputPath) << " before a write failed.";

			return;
		}

		TraceSuccess{ClassId} << "Hardware encoding session finalized: " << session->frameCount << " frames written to " << IO::toU8String(session->outputPath) << " (" << session->duplicatedFrames << " CFR filler frames, " << session->skippedCaptures.load() << " captures skipped).";
	}

	void
	Recorder::stopHardwareRecording () noexcept
	{
		/* Stop and drain the encoder thread (its stop token wakes it; hardware: the drain is quasi-instant). */
		m_hardwareSession->encodingThread.requestStop();
		m_hardwareSession->encodingThread.join();

		/* No snapshot copy is on the GPU any more (closeSession() waits for the frames that carried them), and the
		 * encoding thread converted every queued one before leaving. */
		for ( auto & slot : m_hardwareSlots )
		{
			slot.view.reset();
			slot.image.reset();
			slot.state.store(CopyState::Free, std::memory_order_release);
		}

		m_hardwareEncoder.reset();
		m_frameConverter.reset();

		TraceSuccess{ClassId} << "Recording stopped -> " << IO::toU8String(m_hardwareSession->outputPath);

		m_hardwareSession.reset();
	}

	void
	Recorder::harvestReadback (size_t slotIndex) noexcept
	{
		auto & slot = m_asyncSlots[slotIndex];

		/* Acquire a frame buffer from the session's recycling pool (avoids allocation + zero-fill). */
		const auto frameBytes = static_cast< size_t >(m_recordWidth) * m_recordHeight * 4;
		FrameSlot frame;

		{
			const Base::MutexLock lock{m_currentSession->queueMutex};

			if ( !m_currentSession->freeFrames.empty() )
			{
				frame = std::move(m_currentSession->freeFrames.back());
				m_currentSession->freeFrames.pop_back();
			}
		}

		if ( frame.data.size() != frameBytes )
		{
			frame.data.resize(frameBytes);
		}

		/* Copy from persistently mapped staging buffer. */
		std::memcpy(frame.data.data(), slot.mappedPtr, frameBytes);

		/* The CFR slot (wall-clock PTS) of the capture: the video timeline is real time,
		 * which keeps the separately recorded audio in sync. */
		frame.pts = static_cast< vpx_codec_pts_t >(slot.cfrSlot);

		{
			const Base::MutexLock lock{m_currentSession->queueMutex};

			m_currentSession->frameQueue.push_back(std::move(frame));
		}

		m_currentSession->queueCV.notify_one();

		slot.state = CopyState::Free;
	}

	/* ======================================================================
	 * BGRA-to-I420 conversion implementations (Scalar, SSE4.1, AVX2).
	 *
	 * All paths use the shared BT.709 limited-range coefficients declared at
	 * the top of this file and produce identical output.
	 * ====================================================================== */

	namespace
	{
	void
	BGRAToI420_Scalar (const uint8_t * bgra, uint32_t w, uint32_t h,
		uint8_t * y, uint8_t * u, uint8_t * v) noexcept
	{
		const size_t uvW = w >> 1;
		const size_t rowStride = static_cast< size_t >(w) * 4;

		for ( size_t row = 0; row < h; row += 2 )
		{
			const uint8_t * row0 = bgra + (row * rowStride);
			const uint8_t * row1 = row0 + rowStride;
			uint8_t * yRow0 = y + (row * w);
			uint8_t * yRow1 = yRow0 + w;
			uint8_t * uRow = u + ((row >> 1) * uvW);
			uint8_t * vRow = v + ((row >> 1) * uvW);

			for ( size_t col = 0; col < w; col += 2 )
			{
				const auto * p00 = row0 + (col * 4);
				const auto * p01 = p00 + 4;
				const auto * p10 = row1 + (col * 4);
				const auto * p11 = p10 + 4;

				const int B00 = p00[0];
				const int G00 = p00[1];
				const int R00 = p00[2];
				const int B01 = p01[0];
				const int G01 = p01[1];
				const int R01 = p01[2];
				const int B10 = p10[0];
				const int G10 = p10[1];
				const int R10 = p10[2];
				const int B11 = p11[0];
				const int G11 = p11[1];
				const int R11 = p11[2];

				yRow0[col]	 = static_cast< uint8_t >(std::clamp(((YCoefR * R00 + YCoefG * G00 + YCoefB * B00 + 128) >> 8) + 16, 0, 255));
				yRow0[col + 1] = static_cast< uint8_t >(std::clamp(((YCoefR * R01 + YCoefG * G01 + YCoefB * B01 + 128) >> 8) + 16, 0, 255));
				yRow1[col]	 = static_cast< uint8_t >(std::clamp(((YCoefR * R10 + YCoefG * G10 + YCoefB * B10 + 128) >> 8) + 16, 0, 255));
				yRow1[col + 1] = static_cast< uint8_t >(std::clamp(((YCoefR * R11 + YCoefG * G11 + YCoefB * B11 + 128) >> 8) + 16, 0, 255));

				const auto avgR = (R00 + R01 + R10 + R11) >> 2;
				const auto avgG = (G00 + G01 + G10 + G11) >> 2;
				const auto avgB = (B00 + B01 + B10 + B11) >> 2;

				const auto uvIdx = col >> 1;

				uRow[uvIdx] = static_cast< uint8_t >(std::clamp(((UCoefR * avgR + UCoefG * avgG + UCoefB * avgB + 128) >> 8) + 128, 0, 255));
				vRow[uvIdx] = static_cast< uint8_t >(std::clamp(((VCoefR * avgR + VCoefG * avgG + VCoefB * avgB + 128) >> 8) + 128, 0, 255));
			}
		}
	}

#if IS_X86_ARCH
	/* ------------------------------------------------------------------
	 * SSE4.1 implementation — processes 8 pixels per Y iteration,
	 * 4 chroma blocks (8 pixels from 2 rows) per UV iteration.
	 * Uses SSSE3 for Y (maddubs, hadd) and SSE4.1 for UV (mullo_epi32).
	 * ------------------------------------------------------------------ */
#ifndef _MSC_VER
	__attribute__((target("sse4.1")))
#endif
	void
	BGRAToI420_SSE41 (const uint8_t * bgra, uint32_t w, uint32_t h,
		uint8_t * y, uint8_t * u, uint8_t * v) noexcept
	{
		const size_t uvW = w >> 1;
		const size_t rowStride = static_cast< size_t >(w) * 4;

		/* BT.709 Y coefficients for _mm_madd_epi16 (signed 16-bit pairs).
		 * Input byte order per pixel is B,G,R,A → coefficient pairs are [B,G] and [R,0].
		 * Note: _mm_maddubs_epi16 cannot be used here because the G coefficient (157)
		 * exceeds signed char range (-128..127). */
		const __m128i yCoef = _mm_setr_epi16(YCoefB, YCoefG, YCoefR, 0, YCoefB, YCoefG, YCoefR, 0);

		/* Rounding + offset: 128 (rounding) + 16*256 (Y offset pre-shift) = 4224, as 32-bit. */
		const __m128i yBias = _mm_set1_epi32(4224);

		/* UV coefficients: the shared BT.709 set, applied to 16-bit channel sums. */
		const __m128i uCoefR = _mm_set1_epi32(UCoefR);
		const __m128i uCoefG = _mm_set1_epi32(UCoefG);
		const __m128i uCoefB = _mm_set1_epi32(UCoefB);
		const __m128i vCoefR = _mm_set1_epi32(VCoefR);
		const __m128i vCoefG = _mm_set1_epi32(VCoefG);
		const __m128i vCoefB = _mm_set1_epi32(VCoefB);
		const __m128i uvOffset = _mm_set1_epi32(128);
		const __m128i zero = _mm_setzero_si128();

		/* Pass 1: Y plane (full resolution). */
		for ( size_t row = 0; row < h; row++ )
		{
			const uint8_t * srcRow = bgra + (row * rowStride);
			uint8_t * yRow = y + (row * w);
			size_t col = 0;

			for ( ; col + 8 <= w; col += 8 )
			{
				/* Load 8 BGRA pixels = 32 bytes = 2 x 128-bit loads. */
				const __m128i px0 = _mm_loadu_si128(reinterpret_cast< const __m128i * >(srcRow + (col * 4)));	  /* pixels 0-3 */
				const __m128i px1 = _mm_loadu_si128(reinterpret_cast< const __m128i * >(srcRow + (col * 4) + 16)); /* pixels 4-7 */

				/* Unpack BGRA bytes to 16-bit for _mm_madd_epi16. */
				const __m128i lo0 = _mm_unpacklo_epi8(px0, zero); /* [B0,G0,R0,A0, B1,G1,R1,A1] as 16-bit */
				const __m128i hi0 = _mm_unpackhi_epi8(px0, zero); /* [B2,G2,R2,A2, B3,G3,R3,A3] as 16-bit */
				const __m128i lo1 = _mm_unpacklo_epi8(px1, zero); /* [B4,G4,R4,A4, B5,G5,R5,A5] as 16-bit */
				const __m128i hi1 = _mm_unpackhi_epi8(px1, zero); /* [B6,G6,R6,A6, B7,G7,R7,A7] as 16-bit */

				/* _mm_madd_epi16: signed 16-bit multiply-add pairs → 32-bit.
				 * With coef [B,G,R,0]: gives [YCoefB*B+YCoefG*G, YCoefR*R+0] per pixel. */
				const __m128i mad0 = _mm_madd_epi16(lo0, yCoef);
				const __m128i mad1 = _mm_madd_epi16(hi0, yCoef);
				const __m128i mad2 = _mm_madd_epi16(lo1, yCoef);
				const __m128i mad3 = _mm_madd_epi16(hi1, yCoef);

				/* _mm_hadd_epi32 (SSSE3): horizontal add adjacent 32-bit pairs.
				 * Combines (YCoefB*B+YCoefG*G) + (YCoefR*R) per pixel → 4 Y sums per hadd. */
				const __m128i hadd0 = _mm_hadd_epi32(mad0, mad1); /* [Y0, Y1, Y2, Y3] */
				const __m128i hadd1 = _mm_hadd_epi32(mad2, mad3); /* [Y4, Y5, Y6, Y7] */

				/* Add bias (rounding + Y offset) and arithmetic right shift by 8. */
				const __m128i shifted0 = _mm_srai_epi32(_mm_add_epi32(hadd0, yBias), 8);
				const __m128i shifted1 = _mm_srai_epi32(_mm_add_epi32(hadd1, yBias), 8);

				/* Pack 32→16 (signed sat) → 8 (unsigned sat). */
				const __m128i packed16 = _mm_packs_epi32(shifted0, shifted1);
				const __m128i packed8 = _mm_packus_epi16(packed16, zero);

				/* Store 8 Y bytes. */
				_mm_storel_epi64(reinterpret_cast< __m128i * >(yRow + col), packed8);
			}

			/* Scalar tail. */
			for ( ; col < w; col++ )
			{
				const auto * px = srcRow + (col * 4);

				yRow[col] = static_cast< uint8_t >(std::clamp(((YCoefR * px[2] + YCoefG * px[1] + YCoefB * px[0] + 128) >> 8) + 16, 0, 255));
			}
		}

		/* Pass 2: UV planes (2x2 subsampled). */
		for ( size_t row = 0; row < h; row += 2 )
		{
			const uint8_t * row0 = bgra + (row * rowStride);
			const uint8_t * row1 = row0 + rowStride;
			uint8_t * uRow = u + ((row >> 1) * uvW);
			uint8_t * vRow = v + ((row >> 1) * uvW);
			size_t col = 0;

			/* Process 8 pixels (= 4 chroma blocks) per iteration. */
			for ( ; col + 8 <= w; col += 8 )
			{
				/* Load 8 BGRA pixels from each row. */
				const __m128i r0a = _mm_loadu_si128(reinterpret_cast< const __m128i * >(row0 + (col * 4)));
				const __m128i r0b = _mm_loadu_si128(reinterpret_cast< const __m128i * >(row0 + (col * 4) + 16));
				const __m128i r1a = _mm_loadu_si128(reinterpret_cast< const __m128i * >(row1 + (col * 4)));
				const __m128i r1b = _mm_loadu_si128(reinterpret_cast< const __m128i * >(row1 + (col * 4) + 16));

				/* Unpack bytes to 16-bit for arithmetic.
				 * Each 128-bit register holds 4 BGRA pixels = 16 bytes.
				 * Unpack low/high gives us 16-bit channels. */
				const __m128i r0a_lo = _mm_unpacklo_epi8(r0a, zero); /* pixels 0-1 from row0 */
				const __m128i r0a_hi = _mm_unpackhi_epi8(r0a, zero); /* pixels 2-3 from row0 */
				const __m128i r0b_lo = _mm_unpacklo_epi8(r0b, zero); /* pixels 4-5 from row0 */
				const __m128i r0b_hi = _mm_unpackhi_epi8(r0b, zero); /* pixels 6-7 from row0 */
				const __m128i r1a_lo = _mm_unpacklo_epi8(r1a, zero);
				const __m128i r1a_hi = _mm_unpackhi_epi8(r1a, zero);
				const __m128i r1b_lo = _mm_unpacklo_epi8(r1b, zero);
				const __m128i r1b_hi = _mm_unpackhi_epi8(r1b, zero);

				/* Vertical sum: row0 + row1 for each pair of pixel positions.
				 * r0a_lo has pixels 0,1 from row0; r1a_lo has pixels 0,1 from row1. */
				const __m128i va_lo = _mm_add_epi16(r0a_lo, r1a_lo); /* vert sum pixels 0-1 */
				const __m128i va_hi = _mm_add_epi16(r0a_hi, r1a_hi); /* vert sum pixels 2-3 */
				const __m128i vb_lo = _mm_add_epi16(r0b_lo, r1b_lo); /* vert sum pixels 4-5 */
				const __m128i vb_hi = _mm_add_epi16(r0b_hi, r1b_hi); /* vert sum pixels 6-7 */

				/* Horizontal sum of adjacent pixel pairs.
				 * va_lo holds [B0,G0,R0,A0, B1,G1,R1,A1] as 16-bit.
				 * _mm_hadd_epi16(va_lo, va_hi) doesn't help directly because channels are interleaved.
				 *
				 * Instead, extract B,G,R channels for each 2x2 block manually.
				 * Each block pair in va_lo: pixel0 at [0,1,2,3] and pixel1 at [4,5,6,7].
				 * Sum = pixel0_channel + pixel1_channel gives 2x2 block sum. */

				/* For block 0 (cols 0-1): va_lo has vert sums for pixels 0,1.
				 * For block 1 (cols 2-3): va_hi has vert sums for pixels 2,3.
				 * For block 2 (cols 4-5): vb_lo has vert sums for pixels 4,5.
				 * For block 3 (cols 6-7): vb_hi has vert sums for pixels 6,7.
				 *
				 * Each register: [B_even, G_even, R_even, A_even, B_odd, G_odd, R_odd, A_odd]
				 * We need B_even+B_odd, G_even+G_odd, R_even+R_odd per block. */

				/* Extract 32-bit B,G,R channel sums for each chroma block.
				 * Each vsum register = [B0, G0, R0, A0, B1, G1, R1, A1] as 16-bit.
				 * Unpack to 32-bit, add even+odd pixels, then extract scalar channels. */
				/* Note: use shuffle+cvtsi128 (SSE2) instead of _mm_extract_epi32 (SSE4.1)
				 * because GCC does not propagate target attributes to lambdas. */
				auto extractBlockBGR = [&zero](const __m128i & vsum, int32_t & outB, int32_t & outG, int32_t & outR)
				{
					const __m128i even32 = _mm_unpacklo_epi16(vsum, zero);
					const __m128i odd32 = _mm_unpackhi_epi16(vsum, zero);
					const __m128i sum32 = _mm_add_epi32(even32, odd32);

					outB = _mm_cvtsi128_si32(sum32);
					outG = _mm_cvtsi128_si32(_mm_shuffle_epi32(sum32, _MM_SHUFFLE(1, 1, 1, 1)));
					outR = _mm_cvtsi128_si32(_mm_shuffle_epi32(sum32, _MM_SHUFFLE(2, 2, 2, 2)));
				};

				int32_t b0 = 0;
				int32_t g0 = 0;
				int32_t r0x = 0;
				int32_t b1 = 0;
				int32_t g1 = 0;
				int32_t r1x = 0;
				int32_t b2 = 0;
				int32_t g2 = 0;
				int32_t r2x = 0;
				int32_t b3 = 0;
				int32_t g3 = 0;
				int32_t r3x = 0;
				extractBlockBGR(va_lo, b0, g0, r0x);
				extractBlockBGR(va_hi, b1, g1, r1x);
				extractBlockBGR(vb_lo, b2, g2, r2x);
				extractBlockBGR(vb_hi, b3, g3, r3x);

				/* Pack the 4 blocks' B,G,R sums into single vectors. */
				const __m128i bSums = _mm_setr_epi32(b0, b1, b2, b3);
				const __m128i gSums = _mm_setr_epi32(g0, g1, g2, g3);
				const __m128i rSums = _mm_setr_epi32(r0x, r1x, r2x, r3x);

				/* Compute U and V for 4 blocks.
				 * U = (UCoefR*R_sum + UCoefG*G_sum + UCoefB*B_sum + 128*4) >> 10 + 128
				 *   (divide by 4 is folded into >>10 instead of >>8)
				 * V = (VCoefR*R_sum + VCoefG*G_sum + VCoefB*B_sum + 128*4) >> 10 + 128 */
				const __m128i uvRound4 = _mm_set1_epi32(512); /* 128*4 = 512 */

				const __m128i uVal32 = _mm_add_epi32(
					_mm_add_epi32(
						_mm_add_epi32(_mm_mullo_epi32(uCoefR, rSums), _mm_mullo_epi32(uCoefG, gSums)),
						_mm_mullo_epi32(uCoefB, bSums)
					),
					uvRound4
				);
				const __m128i vVal32 = _mm_add_epi32(
					_mm_add_epi32(
						_mm_add_epi32(_mm_mullo_epi32(vCoefR, rSums), _mm_mullo_epi32(vCoefG, gSums)),
						_mm_mullo_epi32(vCoefB, bSums)
					),
					uvRound4
				);

				/* Arithmetic right shift by 10 (combines /4 average + >>8 fixed-point shift). */
				const __m128i uShifted = _mm_add_epi32(_mm_srai_epi32(uVal32, 10), uvOffset);
				const __m128i vShifted = _mm_add_epi32(_mm_srai_epi32(vVal32, 10), uvOffset);

				/* Clamp to [0, 255] via pack chain: 32→16 (signed sat) → 8 (unsigned sat). */
				const __m128i uPacked16 = _mm_packs_epi32(uShifted, zero);
				const __m128i vPacked16 = _mm_packs_epi32(vShifted, zero);
				const __m128i uPacked8 = _mm_packus_epi16(uPacked16, zero);
				const __m128i vPacked8 = _mm_packus_epi16(vPacked16, zero);

				/* Store 4 U and 4 V bytes. */
				const auto uvIdx = col >> 1;
				*reinterpret_cast< uint32_t * >(uRow + uvIdx) = static_cast< uint32_t >(_mm_cvtsi128_si32(uPacked8));
				*reinterpret_cast< uint32_t * >(vRow + uvIdx) = static_cast< uint32_t >(_mm_cvtsi128_si32(vPacked8));
			}

			/* Scalar tail for UV. */
			for ( ; col < w; col += 2 )
			{
				const auto * p00 = row0 + (col * 4);
				const auto * p01 = p00 + 4;
				const auto * p10 = row1 + (col * 4);
				const auto * p11 = p10 + 4;

				const auto avgR = (p00[2] + p01[2] + p10[2] + p11[2]) >> 2;
				const auto avgG = (p00[1] + p01[1] + p10[1] + p11[1]) >> 2;
				const auto avgB = (p00[0] + p01[0] + p10[0] + p11[0]) >> 2;

				const auto uvIdx = col >> 1;

				uRow[uvIdx] = static_cast< uint8_t >(std::clamp(((UCoefR * avgR + UCoefG * avgG + UCoefB * avgB + 128) >> 8) + 128, 0, 255));
				vRow[uvIdx] = static_cast< uint8_t >(std::clamp(((VCoefR * avgR + VCoefG * avgG + VCoefB * avgB + 128) >> 8) + 128, 0, 255));
			}
		}
	}

	/* ------------------------------------------------------------------
	 * AVX2 implementation — processes 16 pixels per Y iteration,
	 * 8 chroma blocks (16 pixels from 2 rows) per UV iteration.
	 * ------------------------------------------------------------------ */
#ifndef _MSC_VER
	__attribute__((target("avx2")))
#endif
	void
	BGRAToI420_AVX2 (const uint8_t * bgra, uint32_t w, uint32_t h,
		uint8_t * y, uint8_t * u, uint8_t * v) noexcept
	{
		const size_t uvW = w >> 1;
		const size_t rowStride = static_cast< size_t >(w) * 4;

		/* BT.709 Y coefficients for _mm256_madd_epi16 (signed 16-bit pairs).
		 * Cannot use _mm256_maddubs_epi16 because G coefficient (157) exceeds signed char range. */
		const __m256i yCoef256 = _mm256_setr_epi16(
			YCoefB, YCoefG, YCoefR, 0,  YCoefB, YCoefG, YCoefR, 0,
			YCoefB, YCoefG, YCoefR, 0,  YCoefB, YCoefG, YCoefR, 0
		);

		const __m256i yBias256 = _mm256_set1_epi32(4224);
		const __m256i zero256 = _mm256_setzero_si256();
		const __m128i zero = _mm_setzero_si128();

		/* UV coefficients (32-bit): the shared BT.709 set. */
		const __m256i uCoefR256 = _mm256_set1_epi32(UCoefR);
		const __m256i uCoefG256 = _mm256_set1_epi32(UCoefG);
		const __m256i uCoefB256 = _mm256_set1_epi32(UCoefB);
		const __m256i vCoefR256 = _mm256_set1_epi32(VCoefR);
		const __m256i vCoefG256 = _mm256_set1_epi32(VCoefG);
		const __m256i vCoefB256 = _mm256_set1_epi32(VCoefB);
		const __m256i uvRound8 = _mm256_set1_epi32(512);
		const __m256i uvOffset256 = _mm256_set1_epi32(128);

		/* Pass 1: Y plane. */
		for ( size_t row = 0; row < h; row++ )
		{
			const uint8_t * srcRow = bgra + (row * rowStride);
			uint8_t * yRow = y + (row * w);
			size_t col = 0;

			for ( ; col + 16 <= w; col += 16 )
			{
				/* Load 16 BGRA pixels = 64 bytes = 2 x 256-bit loads. */
				const __m256i px0 = _mm256_loadu_si256(reinterpret_cast< const __m256i * >(srcRow + (col * 4)));	  /* pixels 0-7 */
				const __m256i px1 = _mm256_loadu_si256(reinterpret_cast< const __m256i * >(srcRow + (col * 4) + 32)); /* pixels 8-15 */

				/* Unpack BGRA bytes to 16-bit within each 128-bit lane. */
				const __m256i lo0 = _mm256_unpacklo_epi8(px0, zero256); /* lane0: pix 0,1 | lane1: pix 4,5 */
				const __m256i hi0 = _mm256_unpackhi_epi8(px0, zero256); /* lane0: pix 2,3 | lane1: pix 6,7 */
				const __m256i lo1 = _mm256_unpacklo_epi8(px1, zero256); /* lane0: pix 8,9 | lane1: pix 12,13 */
				const __m256i hi1 = _mm256_unpackhi_epi8(px1, zero256); /* lane0: pix 10,11 | lane1: pix 14,15 */

				/* _mm256_madd_epi16: signed 16×16→32 multiply-add pairs.
				 * Gives [YCoefB*B+YCoefG*G, YCoefR*R+0] per pixel as 32-bit. */
				const __m256i mad0 = _mm256_madd_epi16(lo0, yCoef256);
				const __m256i mad1 = _mm256_madd_epi16(hi0, yCoef256);
				const __m256i mad2 = _mm256_madd_epi16(lo1, yCoef256);
				const __m256i mad3 = _mm256_madd_epi16(hi1, yCoef256);

				/* Horizontal add 32-bit pairs → per-pixel Y sums (lane-wise). */
				const __m256i hadd0 = _mm256_hadd_epi32(mad0, mad1); /* [Y0,Y1,Y2,Y3 | Y4,Y5,Y6,Y7] */
				const __m256i hadd1 = _mm256_hadd_epi32(mad2, mad3); /* [Y8,Y9,Y10,Y11 | Y12,Y13,Y14,Y15] */

				/* Add bias and arithmetic right shift by 8. */
				const __m256i shifted0 = _mm256_srai_epi32(_mm256_add_epi32(hadd0, yBias256), 8);
				const __m256i shifted1 = _mm256_srai_epi32(_mm256_add_epi32(hadd1, yBias256), 8);

				/* Extract 128-bit lanes and use SSE packing to avoid AVX2 lane-crossing issues.
				 * AVX2 packs_epi32/packus_epi16 are lane-wise — packing with zero256 leaves
				 * gaps of zeros (= black bands) instead of contiguous pixel data. */
				const __m128i s0_lo = _mm256_castsi256_si128(shifted0);	  /* [Y0, Y1, Y2, Y3] */
				const __m128i s0_hi = _mm256_extracti128_si256(shifted0, 1); /* [Y4, Y5, Y6, Y7] */
				const __m128i s1_lo = _mm256_castsi256_si128(shifted1);	  /* [Y8, Y9, Y10, Y11] */
				const __m128i s1_hi = _mm256_extracti128_si256(shifted1, 1); /* [Y12, Y13, Y14, Y15] */

				const __m128i pk16_a = _mm_packs_epi32(s0_lo, s0_hi); /* [Y0...Y7] as int16 */
				const __m128i pk16_b = _mm_packs_epi32(s1_lo, s1_hi); /* [Y8...Y15] as int16 */
				const __m128i result = _mm_packus_epi16(pk16_a, pk16_b); /* [Y0...Y15] as uint8 */

				/* Store 16 Y bytes. */
				_mm_storeu_si128(reinterpret_cast< __m128i * >(yRow + col), result);
			}

			/* Scalar tail. */
			for ( ; col < w; col++ )
			{
				const auto * px = srcRow + (col * 4);

				yRow[col] = static_cast< uint8_t >(std::clamp(((YCoefR * px[2] + YCoefG * px[1] + YCoefB * px[0] + 128) >> 8) + 16, 0, 255));
			}
		}

		/* Pass 2: UV planes (2x2 subsampled).
		 * Process 16 pixels (= 8 chroma blocks) per iteration. */
		for ( size_t row = 0; row < h; row += 2 )
		{
			const uint8_t * row0 = bgra + (row * rowStride);
			const uint8_t * row1 = row0 + rowStride;
			uint8_t * uRow = u + ((row >> 1) * uvW);
			uint8_t * vRow = v + ((row >> 1) * uvW);
			size_t col = 0;

			for ( ; col + 16 <= w; col += 16 )
			{
				/* Load 16 BGRA pixels from each row (64 bytes each = 4 x 128-bit). */
				const __m128i r0_0 = _mm_loadu_si128(reinterpret_cast< const __m128i * >(row0 + (col * 4)));
				const __m128i r0_1 = _mm_loadu_si128(reinterpret_cast< const __m128i * >(row0 + (col * 4) + 16));
				const __m128i r0_2 = _mm_loadu_si128(reinterpret_cast< const __m128i * >(row0 + (col * 4) + 32));
				const __m128i r0_3 = _mm_loadu_si128(reinterpret_cast< const __m128i * >(row0 + (col * 4) + 48));
				const __m128i r1_0 = _mm_loadu_si128(reinterpret_cast< const __m128i * >(row1 + (col * 4)));
				const __m128i r1_1 = _mm_loadu_si128(reinterpret_cast< const __m128i * >(row1 + (col * 4) + 16));
				const __m128i r1_2 = _mm_loadu_si128(reinterpret_cast< const __m128i * >(row1 + (col * 4) + 32));
				const __m128i r1_3 = _mm_loadu_si128(reinterpret_cast< const __m128i * >(row1 + (col * 4) + 48));

				/* Process 8 chroma blocks using the same logic as SSSE3 but for 8 blocks.
				 * Each 128-bit register holds 4 BGRA pixels.
				 * Unpack to 16-bit, vertical sum, then extract per-block channel sums. */

				/* Unpack to 16-bit and vertical sum (avoids std::pair<__m128i> which triggers -Wignored-attributes). */
				__m128i vs0_lo;
				__m128i vs0_hi;
				__m128i vs1_lo;
				__m128i vs1_hi;
				__m128i vs2_lo;
				__m128i vs2_hi;
				__m128i vs3_lo;
				__m128i vs3_hi;

				{
					auto vertSum = [&zero](const __m128i & a, const __m128i & b, __m128i & outLo, __m128i & outHi)
					{
						outLo = _mm_add_epi16(_mm_unpacklo_epi8(a, zero), _mm_unpacklo_epi8(b, zero));
						outHi = _mm_add_epi16(_mm_unpackhi_epi8(a, zero), _mm_unpackhi_epi8(b, zero));
					};

					vertSum(r0_0, r1_0, vs0_lo, vs0_hi); /* blocks 0,1 */
					vertSum(r0_1, r1_1, vs1_lo, vs1_hi); /* blocks 2,3 */
					vertSum(r0_2, r1_2, vs2_lo, vs2_hi); /* blocks 4,5 */
					vertSum(r0_3, r1_3, vs3_lo, vs3_hi); /* blocks 6,7 */
				}

				/* For each block: extract B,G,R channel sums from vertical-summed 16-bit data. */
				/* Note: use shuffle+cvtsi128 (SSE2) instead of _mm_extract_epi32 (SSE4.1)
				 * because GCC does not propagate target attributes to lambdas. */
				auto extractBlockBGR = [&zero](const __m128i & vsum, int32_t & outB, int32_t & outG, int32_t & outR)
				{
					const __m128i even32 = _mm_unpacklo_epi16(vsum, zero);
					const __m128i odd32 = _mm_unpackhi_epi16(vsum, zero);
					const __m128i sum32 = _mm_add_epi32(even32, odd32);

					outB = _mm_cvtsi128_si32(sum32);
					outG = _mm_cvtsi128_si32(_mm_shuffle_epi32(sum32, _MM_SHUFFLE(1, 1, 1, 1)));
					outR = _mm_cvtsi128_si32(_mm_shuffle_epi32(sum32, _MM_SHUFFLE(2, 2, 2, 2)));
				};

				/* Extract B,G,R for all 8 blocks and pack into 256-bit vectors. */
				int32_t b0 = 0;
				int32_t g0 = 0;
				int32_t r0x = 0;
				int32_t b1 = 0;
				int32_t g1 = 0;
				int32_t r1x = 0;
				int32_t b2 = 0;
				int32_t g2 = 0;
				int32_t r2x = 0;
				int32_t b3 = 0;
				int32_t g3 = 0;
				int32_t r3x = 0;
				int32_t b4 = 0;
				int32_t g4 = 0;
				int32_t r4x = 0;
				int32_t b5 = 0;
				int32_t g5 = 0;
				int32_t r5x = 0;
				int32_t b6 = 0;
				int32_t g6 = 0;
				int32_t r6x = 0;
				int32_t b7 = 0;
				int32_t g7 = 0;
				int32_t r7x = 0;
				extractBlockBGR(vs0_lo, b0, g0, r0x);
				extractBlockBGR(vs0_hi, b1, g1, r1x);
				extractBlockBGR(vs1_lo, b2, g2, r2x);
				extractBlockBGR(vs1_hi, b3, g3, r3x);
				extractBlockBGR(vs2_lo, b4, g4, r4x);
				extractBlockBGR(vs2_hi, b5, g5, r5x);
				extractBlockBGR(vs3_lo, b6, g6, r6x);
				extractBlockBGR(vs3_hi, b7, g7, r7x);

				const __m256i bSums = _mm256_setr_epi32(b0, b1, b2, b3, b4, b5, b6, b7);
				const __m256i gSums = _mm256_setr_epi32(g0, g1, g2, g3, g4, g5, g6, g7);
				const __m256i rSums = _mm256_setr_epi32(r0x, r1x, r2x, r3x, r4x, r5x, r6x, r7x);

				/* U = (UCoefR*R + UCoefG*G + UCoefB*B + 512) >> 10 + 128 */
				const __m256i uVal = _mm256_add_epi32(
					_mm256_add_epi32(
						_mm256_add_epi32(_mm256_mullo_epi32(uCoefR256, rSums), _mm256_mullo_epi32(uCoefG256, gSums)),
						_mm256_mullo_epi32(uCoefB256, bSums)
					),
					uvRound8
				);

				const __m256i vVal = _mm256_add_epi32(
					_mm256_add_epi32(
						_mm256_add_epi32(_mm256_mullo_epi32(vCoefR256, rSums), _mm256_mullo_epi32(vCoefG256, gSums)),
						_mm256_mullo_epi32(vCoefB256, bSums)
					),
					uvRound8
				);

				const __m256i uShifted = _mm256_add_epi32(_mm256_srai_epi32(uVal, 10), uvOffset256);
				const __m256i vShifted = _mm256_add_epi32(_mm256_srai_epi32(vVal, 10), uvOffset256);

				/* Pack 32→16→8 with saturation.
				 * _mm256_packs_epi32 works within 128-bit lanes, then permute to fix order. */
				const __m256i uPacked16 = _mm256_packs_epi32(uShifted, zero256);
				const __m256i vPacked16 = _mm256_packs_epi32(vShifted, zero256);
				const __m256i uPermuted = _mm256_permute4x64_epi64(uPacked16, _MM_SHUFFLE(3, 1, 2, 0));
				const __m256i vPermuted = _mm256_permute4x64_epi64(vPacked16, _MM_SHUFFLE(3, 1, 2, 0));
				const __m128i uLo = _mm256_castsi256_si128(uPermuted);
				const __m128i vLo = _mm256_castsi256_si128(vPermuted);
				const __m128i uPacked8 = _mm_packus_epi16(uLo, zero);
				const __m128i vPacked8 = _mm_packus_epi16(vLo, zero);

				/* Store 8 U and 8 V bytes. */
				const auto uvIdx = col >> 1;
				_mm_storel_epi64(reinterpret_cast< __m128i * >(uRow + uvIdx), uPacked8);
				_mm_storel_epi64(reinterpret_cast< __m128i * >(vRow + uvIdx), vPacked8);
			}

			/* Scalar tail for UV. */
			for ( ; col < w; col += 2 )
			{
				const auto * p00 = row0 + (col * 4);
				const auto * p01 = p00 + 4;
				const auto * p10 = row1 + (col * 4);
				const auto * p11 = p10 + 4;

				const auto avgR = (p00[2] + p01[2] + p10[2] + p11[2]) >> 2;
				const auto avgG = (p00[1] + p01[1] + p10[1] + p11[1]) >> 2;
				const auto avgB = (p00[0] + p01[0] + p10[0] + p11[0]) >> 2;

				const auto uvIdx = col >> 1;

				uRow[uvIdx] = static_cast< uint8_t >(std::clamp(((UCoefR * avgR + UCoefG * avgG + UCoefB * avgB + 128) >> 8) + 128, 0, 255));
				vRow[uvIdx] = static_cast< uint8_t >(std::clamp(((VCoefR * avgR + VCoefG * avgG + VCoefB * avgB + 128) >> 8) + 128, 0, 255));
			}
		}
	}
#endif /* IS_X86_ARCH */
	}
}
