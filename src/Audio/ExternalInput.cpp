/*
 * src/Audio/ExternalInput.cpp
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

#include "ExternalInput.hpp"

/* Project configuration. */
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <algorithm> // IWYU pragma: keep (std::ranges::find_if is <algorithm>'s by the standard; libstdc++ defines it in a header <ranges> re-exports)
#include <chrono>
#include <cstddef>
#include <memory>
#include <ranges>
#include <string_view> // IWYU pragma: keep (string literals converted to std::string_view at the Tracer, Arguments and Settings calls; libc++ asks for it, libstdc++ reaches it through another header)
#include <thread>

/* Third-party inclusions. */
#include "AL/alc.h"

/* Local inclusions. */
#include "Arguments.hpp"
#include "BlobTrait.hpp"
#if IS_MACOS
	#include "PlatformSpecific/Helpers.hpp"
#endif
#include "PrimaryServices.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "Tracer.hpp"
#include "WaveFactory/FileIO.hpp"
#include "WaveFactory/Wave.hpp"

namespace EmEn::Audio
{
	using namespace Base;

	ExternalInput::ExternalInput (PrimaryServices & primaryServices) noexcept
		: ServiceInterface{ClassId},
		m_primaryServices{primaryServices}
	{

	}

	bool
	ExternalInput::selectDevice () noexcept
	{
		/* NOTE: Check for the audio device enumeration. */
		if ( alcIsExtensionPresent(nullptr, "ALC_EXT_CAPTURE") == ALC_FALSE )
		{
			Tracer::error(ClassId, "OpenAL extension 'ALC_EXT_CAPTURE' not available!");

			return false;
		}

		m_availableDevices.clear();

		const auto * devices = alcGetString(nullptr, ALC_CAPTURE_DEVICE_SPECIFIER);

		if ( devices == nullptr )
		{
			Tracer::error(ClassId, "There is no capture audio devices!");

			return false;
		}

		while ( *devices != '\0' )
		{
			m_availableDevices.emplace_back(devices);

			devices += m_availableDevices.back().length() + 1;
		}

		if ( m_availableDevices.empty() )
		{
			return false;
		}

		const auto * defaultDeviceName = alcGetString(nullptr, ALC_CAPTURE_DEFAULT_DEVICE_SPECIFIER);

		if ( m_selectedDeviceName.empty() || m_selectedDeviceName == DefaultAudioCaptureDeviceName )
		{
			m_selectedDeviceName.assign(defaultDeviceName);
		}
		else
		{
			/* NOTE: Check if the previous selected device from settings is still available. */
			const auto deviceIt = std::ranges::find_if(m_availableDevices, [this] (const std::string & deviceName) {
				return deviceName == m_selectedDeviceName;
			});

			if ( deviceIt == m_availableDevices.cend() )
			{
				TraceWarning{ClassId} << "The selected input audio device '" << m_selectedDeviceName << "' is not available anymore!";

				m_selectedDeviceName.assign(defaultDeviceName);
			}
		}

		return true;
	}

	bool
	ExternalInput::onInitialize () noexcept
	{
		auto & settings = m_primaryServices.settings();

		if ( !settings.getOrSetDefault< bool >(AudioCaptureEnableKey, DefaultAudioCaptureEnable) )
		{
			return false;
		}

		const auto & arguments = m_primaryServices.arguments();

		m_showInformation =
			settings.getOrSetDefault< bool >(AudioShowInformationKey, DefaultAudioShowInformation) ||
			arguments.isSwitchPresent("--show-all-infos") ||
			arguments.isSwitchPresent("--show-audio-infos");

		/* First, read setting for a desired input audio device. */
		m_selectedDeviceName = settings.getOrSetDefault< std::string >(AudioCaptureDeviceNameKey, DefaultAudioCaptureDeviceName);

		/* Then, check the audio capture system. */
		if ( !this->selectDevice() )
		{
			Tracer::error(ClassId, "There is no audio input device on the system!");

			return false;
		}

		if ( m_showInformation )
		{
			TraceInfo trace{ClassId};

			trace << "OpenAL Capture audio devices :";

			for ( const auto & deviceName : m_availableDevices )
			{
				trace << "\n - " << deviceName;
			}

			trace << "\nDefault: " << m_selectedDeviceName;
		}

		/* Save available capture devices to settings for easy editing. */
		settings.clearArray(AudioCaptureAvailableDevicesKey);

		for ( const auto & deviceName : m_availableDevices )
		{
			settings.setInArray(AudioCaptureAvailableDevicesKey, deviceName);
		}

		/* Checks configuration file */
		const auto bufferSize = settings.getOrSetDefaultInRange< int32_t >(AudioCaptureBufferSizeKey, DefaultAudioCaptureBufferSize, MinAudioCaptureBufferSize, MaxAudioCaptureBufferSize);
		m_frequency = WaveFactory::Frequency::fromHz(settings.getOrSetDefault< int32_t >(AudioCaptureFrequencyKey, DefaultAudioCaptureFrequency));

		if ( !m_frequency.isValid() )
		{
			TraceWarning{ClassId} <<
				"Invalid recorder frequency in settings file! "
				"Leaving to default " << DefaultAudioCaptureFrequency << " Hz.";

			m_frequency = WaveFactory::Frequency::PCM48000Hz;
		}

		/* NOTE: The range above bounds it (at most 1024 KiB of samples): no overflow. */
		m_bufferSampleCount = static_cast< ALCsizei >(bufferSize * 1024);

		/* NOTE: The device is NOT opened here (owner decision 2026-12-19): the first recording opens it (openDevice()). A
		 * start-up opened the user's microphone at every launch, test instances included, and on macOS waited for the
		 * permission dialog (404 s, 2026-12-01). */
		TraceInfo{ClassId} << "The input audio device '" << m_selectedDeviceName << "' will be opened at the first recording.";

		return true;
	}

	bool
	ExternalInput::openDevice () noexcept
	{
		if ( m_device != nullptr )
		{
			return true;
		}

		if ( !this->usable() )
		{
			TraceError{ClassId} << "The audio capture service is not available ('" << AudioCaptureEnableKey << "' false, or no capture device) !";

			return false;
		}

#if IS_MACOS
		/* NOTE: The camera's rule (owner decision 2026-12-19): CoreAudio waits for the user's answer inside
		 * alcCaptureOpenDevice() when the access was never asked, so it is asked here, asynchronously. */
		auto accessGranted = false;

		switch ( PlatformSpecific::requestMicrophoneAccess() )
		{
			case PlatformSpecific::MicrophoneAccess::Granted :
				accessGranted = true;
				break;

			case PlatformSpecific::MicrophoneAccess::Requested :
				TraceWarning{ClassId} << "Microphone access requested: grant it, then start the recording again.";
				break;

			case PlatformSpecific::MicrophoneAccess::Denied :
				TraceError{ClassId} << "Microphone access is denied (System Settings > Privacy & Security > Microphone) !";
				break;
		}

		if ( !accessGranted )
		{
			return false;
		}
#endif

		m_device.reset(alcCaptureOpenDevice(
			m_selectedDeviceName.c_str(),
			static_cast< ALuint >(m_frequency.hz()),
			AL_FORMAT_MONO16,
			m_bufferSampleCount
		));

		if ( m_device == nullptr )
		{
			TraceError{ClassId} << "Unable to open the input audio device '" << m_selectedDeviceName << "' !";

			return false;
		}

		TraceSuccess{ClassId} << "The input audio device '" << alcGetString(m_device.get(), ALC_CAPTURE_DEVICE_SPECIFIER) << "' opened !";

		return true;
	}

	bool
	ExternalInput::onTerminate () noexcept
	{
		auto & settings = m_primaryServices.settings();

		/* NOTE: A recording still running is ended properly first (its file finalized); then the capture thread, if any,
		 * is stopped and joined. */
		this->stop();

		m_process.requestStop();
		m_process.join();

		/* NOTE: Release the input audio device: taken back from its holder, closed here with its check. */
		if ( auto * device = m_device.release(); device != nullptr )
		{
			if ( alcCaptureCloseDevice(device) == ALC_TRUE )
			{
				TraceSuccess{ClassId} << "The input audio device '" << m_selectedDeviceName << "' closed !";

				settings.set< std::string >(AudioCaptureDeviceNameKey, m_selectedDeviceName);
			}
			else
			{
				TraceError{ClassId} << "Unable to close the input audio device '" << m_selectedDeviceName << "' !";
			}
		}

		return true;
	}

	bool
	ExternalInput::start () noexcept
	{
		if ( m_isRecording || !this->openDevice() )
		{
			return false;
		}

		m_samples.clear();
		m_streamingMode = false;

		alcCaptureStart(m_device.get());

		m_isRecording = true;

		return this->startRecordingThread();
	}

	bool
	ExternalInput::start (const std::filesystem::path & outputPath) noexcept
	{
		if ( m_isRecording || !this->openDevice() )
		{
			return false;
		}

		m_outputPath = outputPath;
		m_outputFileStream.open(m_outputPath, std::ios::binary | std::ios::out | std::ios::trunc);

		if ( !m_outputFileStream.is_open() )
		{
			TraceError{ClassId} << "Unable to open output file " << m_outputPath << " for writing!";

			return false;
		}

		/* Write placeholder WAV header. */
		if ( !this->writeWAVHeader(m_outputFileStream, 0) )
		{
			TraceError{ClassId} << "Unable to write WAV header to " << m_outputPath << "!";
			m_outputFileStream.close();

			return false;
		}

		m_streamByteCount = 0;
		m_streamingMode = true;

		alcCaptureStart(m_device.get());

		m_isRecording = true;

		return this->startRecordingThread();
	}

	bool
	ExternalInput::startRecordingThread () noexcept
	{
		if ( m_process.start([this] (const std::stop_token & stopToken) { this->recordingTask(stopToken); }) )
		{
			return true;
		}

		/* The system refused the thread (Base::Thread traced why): the recording is refused (owner policy, 2026-10-07). */
		TraceError{ClassId} << "Unable to start the recording thread: the recording is refused !";

		alcCaptureStop(m_device.get());

		m_isRecording = false;

		if ( m_outputFileStream.is_open() )
		{
			m_outputFileStream.close();
		}

		return false;
	}

	void
	ExternalInput::stop () noexcept
	{
		if ( m_device == nullptr || !m_isRecording )
		{
			return;
		}

		alcCaptureStop(m_device.get());

		m_isRecording = false;

		/* Stop and join the capture thread: it drains what the device still holds before it returns. */
		m_process.requestStop();
		m_process.join();

		/* Streaming mode: finalize the WAV header and close the file. */
		if ( m_streamingMode && m_outputFileStream.is_open() )
		{
			/* Patch the header sizes. */
			const auto totalFileSize = m_streamByteCount + 36; /* RIFF chunk size = file size - 8. */

			/* 1. Patch RIFF chunk size (Byte 4). */
			m_outputFileStream.seekp(4, std::ios::beg);
			m_outputFileStream.write(reinterpret_cast< const char * >(&totalFileSize), 4);

			/* 2. Patch data chunk size (Byte 40). */
			m_outputFileStream.seekp(40, std::ios::beg);
			m_outputFileStream.write(reinterpret_cast< const char * >(&m_streamByteCount), 4);

			m_outputFileStream.close();

			TraceSuccess{ClassId} << "Voice-over saved: " << m_streamByteCount / sizeof(int16_t) << " samples -> " << m_outputPath;

			m_streamingMode = false;
			m_outputPath.clear();
		}
	}

	bool
	ExternalInput::saveRecord (const std::filesystem::path & filepath) const noexcept
	{
		if ( m_isRecording )
		{
			Tracer::warning(ClassId, "The recorder is still running !");

			return false;
		}

		if ( m_samples.empty() )
		{
			Tracer::warning(ClassId, "There is no record to save !");

			return false;
		}

		WaveFactory::Wave< int16_t > wave;

		if ( !wave.initialize(m_samples, WaveFactory::Channels::Mono, m_frequency) )
		{
			Tracer::error(ClassId, "Unable to initialize wave data !");

			return false;
		}

		if ( !WaveFactory::FileIO::write(wave, filepath) )
		{
			Tracer::error(ClassId, "Unable to save the record to a file !");

			return false;
		}

		return true;
	}

	void
	ExternalInput::recordingTask (const std::stop_token & stopToken) noexcept
	{
		/* NOTE: The capture buffer holds at least 1 KiB of samples (about 21 ms at 48 kHz, MinAudioCaptureBufferSize):
		 * a 5 ms poll never lets it overflow. The loop used to poll without any pause (a core at 100 % while
		 * recording). */
		while ( !stopToken.stop_requested() )
		{
			this->captureAvailableSamples();

			std::this_thread::sleep_for(std::chrono::milliseconds{5});
		}

		/* NOTE: stop() stopped the capture before requesting this stop: what the device still holds is the end of the
		 * recording. */
		this->captureAvailableSamples();
	}

	void
	ExternalInput::captureAvailableSamples () noexcept
	{
		ALCint sampleCount = 0;

		alcGetIntegerv(m_device.get(), ALC_CAPTURE_SAMPLES, 1, &sampleCount);

		if ( sampleCount <= 0 )
		{
			return;
		}

		if ( m_streamingMode )
		{
			m_streamBuffer.resize(static_cast< size_t >(sampleCount));

			alcCaptureSamples(m_device.get(), m_streamBuffer.data(), sampleCount);

			const auto bytes = static_cast< size_t >(sampleCount) * sizeof(int16_t);
			m_outputFileStream.write(reinterpret_cast< const char * >(m_streamBuffer.data()), static_cast< std::streamsize >(bytes));
			m_streamByteCount += static_cast< uint32_t >(bytes);
		}
		else
		{
			const auto offset = m_samples.size();

			m_samples.resize(offset + static_cast< size_t >(sampleCount));

			alcCaptureSamples(m_device.get(), &m_samples[offset], sampleCount);
		}
	}

	bool
	ExternalInput::writeWAVHeader (std::ostream & stream, uint32_t dataSize) const noexcept
	{
		/* Standard WAV Header (44 bytes for 16-bit PCM Mono). */
		const uint32_t riffSize = dataSize + 36;
		const uint16_t audioFormat = 1; /* PCM */
		const uint16_t numChannels = 1; /* Mono */
		const auto sampleRate = m_frequency.hz();
		const uint32_t byteRate = sampleRate * numChannels * static_cast< uint32_t >(sizeof(int16_t)); /* The WAV header field is 32-bit. */
		const uint16_t blockAlign = numChannels * sizeof(int16_t);
		const uint16_t bitsPerSample = 16;

		stream.write("RIFF", 4);
		stream.write(reinterpret_cast< const char * >(&riffSize), 4);
		stream.write("WAVE", 4);

		stream.write("fmt ", 4);
		const uint32_t fmtChunkSize = 16;
		stream.write(reinterpret_cast< const char * >(&fmtChunkSize), 4);
		stream.write(reinterpret_cast< const char * >(&audioFormat), 2);
		stream.write(reinterpret_cast< const char * >(&numChannels), 2);
		stream.write(reinterpret_cast< const char * >(&sampleRate), 4);
		stream.write(reinterpret_cast< const char * >(&byteRate), 4);
		stream.write(reinterpret_cast< const char * >(&blockAlign), 2);
		stream.write(reinterpret_cast< const char * >(&bitsPerSample), 2);

		stream.write("data", 4);
		stream.write(reinterpret_cast< const char * >(&dataSize), 4);

		return stream.good();
	}
}
