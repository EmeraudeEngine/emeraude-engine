/*
 * src/Audio/ExternalInput.hpp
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
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stop_token>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "AL/al.h"
#include "AL/alc.h"

/* Local inclusions for inheritances. */
#include "ServiceInterface.hpp"

/* Local inclusions for usages. */
#include "Audio/OpenALHandles.hpp"
#include "Thread.hpp"
#include "WaveFactory/Types.hpp"

/* Forward declarations. */
namespace EmEn
{
	class PrimaryServices;
}

namespace EmEn::Audio
{
	/**
	 * @brief Class that define a device to grab audio from outside the engine like a real microphone.
	 * @details The service only lists the capture devices at initialization: the selected one is opened at the first
	 * recording, and stays open until the service terminates (owner decision 2026-12-19: a start-up never opens the
	 * user's microphone, and never waits for the macOS permission dialog — it waited 404 s on 2026-12-01).
	 * @extends EmEn::ServiceInterface This is a service.
	 */
	class EMEN_API ExternalInput final : public ServiceInterface
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"AudioExternalInputService"};

			/**
			 * @brief Constructs the external audio input.
			 * @param primaryServices Reference to primary services for settings and filesystem access.
			 */
			explicit ExternalInput (PrimaryServices & primaryServices) noexcept;

			/**
			 * @brief Returns a list a available input audio devices.
			 * @return bool
			 */
			[[nodiscard]]
			const std::vector< std::string > &
			availableInputDevices () const noexcept
			{
				return m_availableDevices;
			}

			/**
			 * @brief Returns whether the capture is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isRecording () const noexcept
			{
				return m_isRecording;
			}

			/**
			 * @brief Starts the recording in memory mode.
			 * @note Samples are accumulated in RAM. Use saveRecord() to write them to disk.
			 * @note Opens the capture device at the first recording (openDevice()). Main thread.
			 * @return bool False when the service is not usable, the device could not be opened (on macOS: the microphone
			 * access not granted yet, see openDevice()), while already recording, or when the system refused the
			 * recording thread (traced): nothing records then.
			 */
			[[nodiscard]]
			bool start () noexcept;

			/**
			 * @brief Starts the recording in streaming mode.
			 * @details Samples are written directly to a WAV file as they are captured.
			 * The file header is patched when stop() is called.
			 * @note Opens the capture device at the first recording (openDevice()), before the file. Main thread.
			 * @param outputPath The output WAV file path.
			 * @return true if the device and the file were opened and the recording thread started.
			 */
			[[nodiscard]]
			bool start (const std::filesystem::path & outputPath) noexcept;

			/**
			 * @brief Stops the recording.
			 * @details In streaming mode, finalizes the WAV header and closes the file.
			 */
			void stop () noexcept;

			/**
			 * @brief Saves the in-memory recording to file.
			 * @note Only valid after a memory-mode recording (start() without path).
			 * @param filepath A reference to a filesystem path.
			 * @return bool
			 */
			[[nodiscard]]
			bool saveRecord (const std::filesystem::path & filepath) const noexcept;

		private:

			/** @copydoc EmEn::ServiceInterface::onInitialize() */
			bool onInitialize () noexcept override;

			/** @copydoc EmEn::ServiceInterface::onTerminate() */
			bool onTerminate () noexcept override;

			/**
			 * @brief Queries the available basic audio device and save it.
			 * @return bool
			 */
			bool selectDevice () noexcept;

			/**
			 * @brief Opens the selected capture device, once: a device already open is kept.
			 * @details On macOS, the microphone access is read first (PlatformSpecific::requestMicrophoneAccess()): an
			 * access never asked is requested asynchronously and this opening is refused, a denied one is refused — the
			 * opening never waits for the user's answer.
			 * @note Main thread, never while recording (the capture thread reads the device).
			 * @return bool False when the service is not usable, the access is not granted, or OpenAL refused the device
			 * (each traced).
			 */
			[[nodiscard]]
			bool openDevice () noexcept;

			/**
			 * @brief The capture thread: moves the captured samples into the recording every 5 ms until its stop is
			 * requested, then drains what the device still holds (stop() stopped the capture first).
			 * @param stopToken The thread's stop token (Base::Thread).
			 */
			void recordingTask (const std::stop_token & stopToken) noexcept;

			/**
			 * @brief Moves the samples the capture device holds into the recording (the stream or the buffer).
			 * @note On the capture thread, between start() and the join of stop().
			 */
			void captureAvailableSamples () noexcept;

			/**
			 * @brief Starts the recording thread of a recording just begun; on a refusal, ends that recording.
			 * @return bool
			 */
			[[nodiscard]]
			bool startRecordingThread () noexcept;

			/**
			 * @brief Writes a standard 44-byte WAV header.
			 * @param stream The output stream to write to.
			 * @param dataSize The size of the data chunk (0 for placeholder).
			 * @return bool
			 */
			bool writeWAVHeader (std::ostream & stream, uint32_t dataSize) const noexcept;

			PrimaryServices & m_primaryServices; ///< Primary services for settings and filesystem access.
			std::vector< std::string > m_availableDevices;
			std::string m_selectedDeviceName;
			/* NOTE: Owned (Ave Robustus II P3): onTerminate() closes it with its check, the holder closes what is left. */
			ALCCaptureDeviceHandle m_device;
			Base::WaveFactory::Frequency m_frequency{Base::WaveFactory::Frequency::PCM48000Hz};
			/* Memory mode. */
			std::vector< ALshort > m_samples;
			/* NOTE: The capture thread's scratch buffer in streaming mode (kept between polls: no allocation per poll). */
			std::vector< ALshort > m_streamBuffer;
			/* Streaming mode. */
			std::filesystem::path m_outputPath;
			std::ofstream m_outputFileStream;
			uint32_t m_streamByteCount{0};
			/* NOTE: The capture buffer of the device, in samples: read from the settings at initialization, used at the
			 * opening. */
			ALCsizei m_bufferSampleCount{0};
			/* Common. */
			bool m_showInformation{false};
			/* NOTE: Main thread only (the capture thread stops through its stop token: no shared flag). */
			bool m_isRecording{false};
			/* NOTE: Written by the main thread before the capture thread starts and after it is joined only. */
			bool m_streamingMode{false};
			/* NOTE: LAST on purpose (Ave Robustus II, member order): the capture thread uses the members above, so it is
			 * destroyed (stopped and joined) first. */
			Base::Thread m_process;
	};
}
