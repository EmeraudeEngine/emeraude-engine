/*
 * src/Audio/Manager.hpp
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
#include <cstddef> // IWYU pragma: keep (std::size_t: <cstdint> provides it with libstdc++ only)
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "AL/al.h"
#include "AL/alc.h"

/* Local inclusions for inheritances. */
#include "ServiceInterface.hpp"
#include "ObservableTrait.hpp"
#include "Console/ControllableTrait.hpp"

/* Local inclusions for usages. */
#include "Audio/EffectSlot.hpp"
#include "Audio/ExternalInput.hpp"
#include "Audio/ListenerMedium.hpp"
#include "Audio/MIDILevelCache.hpp"
#include "Audio/OpenALHandles.hpp"
#include "Audio/Recorder.hpp"
#include "Audio/TrackMixer.hpp"
#include "Hash/FNV1a.hpp"
#include "Mutex.hpp"
#include "SettingKeys.hpp"
#include "Source.hpp"
#include "ThreadSafety.hpp"
#include "Types.hpp"
#include "WaveFactory/Types.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Audio
	{
		namespace Effects
		{
			class Abstract;
		}

		class SoundResource;
	}

	namespace Physics
	{
		class EnvironmentPhysicalProperties;
	}

	namespace Resources
	{
		class Manager;
	}

	class PrimaryServices;
	class Settings;
}

namespace EmEn::Audio
{
	constexpr auto InfoSound{"builtin.info"};
	constexpr auto ErrorSound{"builtin.error"};
	constexpr auto WarningSound{"builtin.warning"};
	constexpr auto SuccessSound{"builtin.success"};

	/**
	 * @brief The audio manager service class.
	 * @note [OBS][STATIC-OBSERVABLE]
	 * @extends EmEn::ServiceInterface This is a service.
	 * @extends EmEn::Base::ObservableTrait This service is observable.
	 * @extends EmEn::Console::ControllableTrait The console can control the audio manager.
	 */
	class EMEN_API Manager final : public ServiceInterface, public Base::ObservableTrait, public Console::ControllableTrait
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"AudioManagerService"};

			/** @brief Observable notification codes. */
			enum NotificationCode : std::uint8_t
			{
				SpeakerCreated,
				SpeakerDestroyed,
				/* Enumeration boundary. */
				MaxEnum
			};

			/**
			 * @brief Constructs an audio manager.
			 * @param primaryServices A reference to primary services.
			 * @param resourceManager A reference to the resource manager.
			 */
			Manager (PrimaryServices & primaryServices, Resources::Manager & resourceManager) noexcept
				: ServiceInterface{ClassId},
				ControllableTrait{ClassId},
				m_primaryServices{primaryServices},
				m_resourceManager{resourceManager}
			{

			}

			/**
			 * @brief Destructs the audio manager.
			 */
			~Manager () override = default;

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			Manager (const Manager & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			Manager (Manager && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return Manager &
			 */
			Manager & operator= (const Manager & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return Manager &
			 */
			Manager & operator= (Manager && copy) noexcept = delete;

			/**
			 * @brief Returns the unique identifier for this class [Thread-safe].
			 * @return size_t
			 */
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(ClassId);
			}

			/** @copydoc EmEn::Base::ObservableTrait::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/** @copydoc EmEn::Base::ObservableTrait::is() const */
			[[nodiscard]]
			bool
			is (size_t classUID) const noexcept override
			{
				return classUID == getClassUID();
			}

			/**
			 * @brief Returns the reference to the audio external input service.
			 * @return ExternalInput &
			 */
			[[nodiscard]]
			ExternalInput &
			externalInput () noexcept
			{
				return m_externalInput;
			}

			/**
			 * @brief Returns the reference to the audio external input service.
			 * @return const ExternalInput &
			 */
			[[nodiscard]]
			const ExternalInput &
			externalInput () const noexcept
			{
				return m_externalInput;
			}

			/**
			 * @brief Returns the reference to the audio recorder.
			 * @return Recorder &
			 */
			[[nodiscard]]
			Recorder &
			recorder () noexcept
			{
				return m_recorder;
			}

			/**
			 * @brief Returns the reference to the audio recorder.
			 * @return const Recorder &
			 */
			[[nodiscard]]
			const Recorder &
			recorder () const noexcept
			{
				return m_recorder;
			}

			/**
			 * @brief Returns the reference to the track mixer service.
			 * @return TrackMixer &
			 */
			[[nodiscard]]
			TrackMixer &
			trackMixer () noexcept
			{
				return m_trackMixer;
			}

			/**
			 * @brief Returns the reference to the track mixer service.
			 * @return const TrackMixer &
			 */
			[[nodiscard]]
			const TrackMixer &
			trackMixer () const noexcept
			{
				return m_trackMixer;
			}

			/**
			 * @brief Returns what keeps the level of the MIDI songs from a launch to the next.
			 * @return const MIDILevelCache &
			 */
			[[nodiscard]]
			const MIDILevelCache &
			midiLevelCache () const noexcept
			{
				return m_midiLevelCache;
			}

			/**
			 * @brief Sets the main state of the audio manager.
			 * @note If the audio has been disabled at startup, this method will have no effect.
			 * @param state The state.
			 */
			void enableAudio (bool state) noexcept;

			/**
			 * @brief Returns a list a available output audio devices.
			 * @return bool
			 */
			[[nodiscard]]
			const std::vector< std::string > &
			availableOutputDevices () const noexcept
			{
				return m_availableDevices;
			}

			/**
			 * @brief Returns the selected output device name.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			selectedOutputDeviceName () const noexcept
			{
				return m_selectedDeviceName;
			}

			/**
			 * @brief Plays a sound on the default source.
			 * @note ANY THREAD. Nothing is played once the audio is shut down.
			 * @param sound A reference to a sound resource smart pointer.
			 * @param mode The mode. Default Once.
			 * @param gain The gain of the channel to play the sound.
			 */
			void play (const std::shared_ptr< SoundResource > & sound, PlayMode mode = PlayMode::Once, float gain = 1.0F) const noexcept EMEN_EXCLUDES(m_sourcePoolMutex);

			/**
			 * @brief Plays a sound on the default source.
			 * @param resourceName A reference to a string for a resource. TODO: Should be a string_view.
			 * @param mode The play mode. Default Once.
			 * @param gain The gain of the channel to play the sound.
			 */
			void play (const std::string & resourceName, PlayMode mode = PlayMode::Once, float gain = 1.0F) const noexcept EMEN_EXCLUDES(m_sourcePoolMutex);

			/**
			 * @brief Generates procedural sounds for basic events.
			 */
			void generateBuiltinSounds () noexcept;

			/**
			 * @brief Returns the API (OpenAL) information.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string getAPIInformation () const noexcept;

			/**
			 * @brief Sets the main level.
			 * @param gain The gain from 0.0 to 1.0.
			 */
			void setMainLevel (float gain) noexcept;

			/**
			 * @brief Returns the  main level.
			 * @return float
			 */
			[[nodiscard]]
			float mainLevel () const noexcept;

			/**
			 * @brief Sets the volume of a family of sounds, heard at once on every source of that family, a playing one
			 * included.
			 * @note ANY THREAD. Under the main level (setMainLevel()) and beside the music, whose volume is the track
			 * mixer's (TrackMixer::setVolume()). The settings are not written: the application decides when a volume is
			 * kept (Core/Audio/SFXVolume, Core/Audio/AmbienceVolume, read at the initialization).
			 * @param family The family.
			 * @param volume The volume, held in [0, 1]. A non-finite one is refused (traced).
			 * @return bool False when the volume was refused.
			 */
			bool setFamilyVolume (SoundFamily family, float volume) noexcept EMEN_EXCLUDES(m_sourcePoolMutex);

			/**
			 * @brief Returns the volume of a family of sounds.
			 * @param family The family.
			 * @return float
			 */
			[[nodiscard]]
			float familyVolume (SoundFamily family) const noexcept EMEN_EXCLUDES(m_sourcePoolMutex);

			/**
			 * @brief Moves a source to another family of sounds, heard at once at the volume of that one.
			 * @param source A reference to a source, of the pool (requestSource()) or not.
			 * @param family The family.
			 */
			void setSourceFamily (Source & source, SoundFamily family) const noexcept EMEN_EXCLUDES(m_sourcePoolMutex);

			/**
			 * @brief Changes the sound properties.
			 * @param properties A reference to an environment physical property structure.
			 */
			void setEnvironmentSoundProperties (const Physics::EnvironmentPhysicalProperties & properties) noexcept;

			/**
			 * @brief States what the medium around the listener does to every sound of the source pool: the gains of
			 * the direct path, the reverberation, the speed of sound.
			 * @note Whoever knows the listener's surroundings decides the values and states them again whenever they
			 * change (Scenes::Scene, each logic cycle, from the listener's depth under its sea); the same medium stated
			 * twice costs a comparison. The music and the default source are left alone (ListenerMedium).
			 * @note The reverberation is the one medium the engine has so far: the water's (EFX's "underwater"
			 * preset, Creative Labs' efx-presets.h shipped with OpenAL Soft).
			 * @note ANY THREAD.
			 * @param medium The medium. Refused (traced) when a value is not one the manager takes
			 * (ListenerMedium::isValid()): nothing changes.
			 */
			void setListenerMedium (const ListenerMedium & medium) noexcept;

			/**
			 * @brief Returns the medium around the listener, as last stated (the open air by default).
			 * @note ANY THREAD.
			 * @return ListenerMedium
			 */
			[[nodiscard]]
			ListenerMedium listenerMedium () const noexcept;

			/**
			 * @brief Sets the listener properties.
			 * @param properties An array of parameters. The first 3 floats are for position,
			 * the next 3 floats are for orientation, and the 3 last for velocity.
			 */
			void setListenerProperties (const std::array< ALfloat, 12 > & properties) noexcept;

			/**
			 * @brief Returns the listener properties by reference.
			 * @param properties An array of parameters. The first 3 floats are for position,
			 * the next 3 floats are for orientation, and the 3 last for velocity.
			 */
			void listenerProperties (std::array< ALfloat, 12 > & properties) const noexcept;

			/**
			 * @brief Sets meters per unit.
			 * @note Requires EFX extension.
			 * @param meters The speed in meters par unit.
			 */
			void setMetersPerUnit (float meters) noexcept;

			/**
			 * @brief Returns meters per unit.
			 * @note Requires EFX extension.
			 * @return float
			 */
			[[nodiscard]]
			float metersPerUnit () const noexcept;

			/**
			 * @brief Returns the ALC version as a string.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string getALCVersionString () const noexcept;

			/**
			 * @brief Returns the EFX version as a string.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string getEFXVersionString () const noexcept;

			/**
			 * @brief Returns the number of available audio sources.
			 * @return size_t.
			 */
			[[nodiscard]]
			size_t getAvailableSourceCount () const noexcept;

			/**
			 * @brief Returns an available audio source.
			 * @param family What the source will play for the listener: it follows the volume of that family.
			 * @return SourceRequest Null when every source of the pool is taken.
			 */
			[[nodiscard]]
			SourceRequest requestSource (SoundFamily family) noexcept;

			/**
			 * @brief Returns the playback frequency.
			 * @return Frequency
			 */
			[[nodiscard]]
			Base::WaveFactory::Frequency
			frequencyPlayback () const noexcept
			{
				return m_playbackFrequency;
			}

			/**
			 * @brief Returns the music chunk size for streaming.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			musicChunkSize () const noexcept
			{
				return m_musicChunkSize;
			}

			/**
			 * @brief Returns whether the audio layer is disabled.
			 * @return bool
			 */
			[[nodiscard]]
			static
			bool
			isAudioSystemAvailable () noexcept
			{
				return s_audioSystemAvailable;
			}

			/**
			 * @brief Returns the main state of the audio manager.
			 * @return bool
			 */
			[[nodiscard]]
			static
			bool
			isAudioEnabled () noexcept
			{
				return s_audioEnabled;
			}

		private:

			/**
			 * @brief Releases the default source and the source pool, the context they were created on still current.
			 * @note Called by onTerminate() BEFORE the sub-services: the sources were created after the recorder, on its
			 * game context when it is up (the reverse of their creation). A SourceRequest still held here is a contract
			 * fault (owner decision 2026-10-16): traced, aborted in Debug; in Release the pool is kept (no source is
			 * destroyed under its holder).
			 */
			void releaseSources () noexcept EMEN_EXCLUDES(m_sourcePoolMutex);

			/**
			 * @brief Returns the volume of a family of sounds, the pool held.
			 * @param family The family.
			 * @return float
			 */
			[[nodiscard]]
			float volumeOf (SoundFamily family) const noexcept EMEN_REQUIRES(m_sourcePoolMutex);

			/**
			 * @brief Creates the reverberation of the listener's medium and the effect slot the sources are sent to.
			 * @note Called by onInitialize() once the source pool exists, on the same context. A failure is traced and
			 * leaves the medium without reverberation: its gains still apply.
			 */
			void createListenerReverb () noexcept;

			/**
			 * @brief Deletes the OpenAL buffer of every sound resource (SoundResource::releaseBuffers()).
			 * @note Called by onTerminate() after the sources and every sub-service but the recorder, before the
			 * recorder and the devices: the resource manager, which holds the resources, terminates after this service
			 * (owner decision 2026-10-16). The resource jobs are stopped by then (Core), so no loader writes a buffer.
			 */
			void releaseResourceBuffers () noexcept;

			/** @copydoc EmEn::ServiceInterface::onInitialize() */
			bool onInitialize () noexcept override;

			/** @copydoc EmEn::ServiceInterface::onTerminate() */
			bool onTerminate () noexcept override;

			/** @copydoc EmEn::Console::ControllableTrait::onRegisterToConsole. */
			void onRegisterToConsole () noexcept override;

			/**
			 * @brief Queries the available basic audio device and save it.
			 * @param useExtendedAPI Use the extended API version of querying audio devices.
			 * @return bool
			 */
			bool selectedOutputDevice (bool useExtendedAPI) noexcept;

			/**
			 * @brief Selects an output audio device to play sound and create a context with it.
			 * @param settings A reference to the settings.
			 * @return bool
			 */
			[[nodiscard]]
			bool setupAudioOutputDevice (Settings & settings) noexcept;

			/**
			 * @brief Gives a source back to the pool, the deleter of every SourceRequest.
			 * @post The source is stopped, empty and back to its OpenAL defaults (Source::resetToDefaults()).
			 * @param source A pointer to a source of this pool, or nullptr (ignored).
			 */
			void releaseSource (Source * source) noexcept;

			/**
			 * @brief Sets the doppler effect factor.
			 * @param dopplerFactor The doppler effect factor.
			 */
			void setDopplerFactor (float dopplerFactor) noexcept;

			/**
			 * @brief Returns the current doppler effect factor.
			 * @return float
			 */
			[[nodiscard]]
			float dopplerFactor () const noexcept;

			/**
			 * @brief Sets the speed of sound.
			 * @param speed The value in unit per second.
			 */
			void setSpeedOfSound (float speed) noexcept;

			/**
			 * @brief Returns the current speed of sound.
			 * @return float
			 */
			[[nodiscard]]
			float speedOfSound () const noexcept;

			/**
			 * @brief Sets the distance model for the sound attenuation.
			 * @param model One of the DistanceModel enum values.
			 */
			void setDistanceModel (DistanceModel model) noexcept;

			/**
			 * @brief Returns the current distance model in use for the sound attenuation.
			 * @return DistanceModel
			 */
			[[nodiscard]]
			DistanceModel distanceModel () const noexcept;

			/**
			 * @brief Returns the device attributes.
			 * @return std::vector< ALCint >
			 */
			[[nodiscard]]
			std::vector< ALCint > getDeviceAttributes () const noexcept;

			/**
			 * @brief Gets and save a copy of the context attributes into the manager.
			 * @return bool
			 */
			bool saveContextAttributes () noexcept;

			/** @brief No audio device found to play sound. */
			static inline std::atomic_bool s_audioSystemAvailable{false};
			/** @brief Dynamic switch for audio playback. Even if the audio system is available. */
			static inline std::atomic_bool s_audioEnabled{false};

			PrimaryServices & m_primaryServices;
			Resources::Manager & m_resourceManager;
			MIDILevelCache m_midiLevelCache;
			ExternalInput m_externalInput{m_primaryServices};
			Recorder m_recorder{m_primaryServices, *this};
			TrackMixer m_trackMixer{m_primaryServices, m_resourceManager, *this};
			std::vector< ServiceInterface * > m_subServicesEnabled;
			std::vector< std::string > m_availableDevices;
			std::string m_selectedDeviceName;
			/* NOTE: Owned (Ave Robustus II P3): the device before its context, destroyed after it. onTerminate() closes them in
			 * order; the holders close what a half-done onInitialize() left (a service never initialized is never
			 * terminated: a context creation failure used to leave the device open). */
			ALCDeviceHandle m_device;
			ALCContextHandle m_context;
			std::map< ALCint, ALCint > m_contextAttributes;
			Base::WaveFactory::Frequency m_playbackFrequency{Base::WaveFactory::Frequency::PCM48000Hz};
			size_t m_musicChunkSize{DefaultAudioMusicChunkSize};
			mutable Base::Mutex m_sourcePoolMutex;
			/** @brief The source of play(). Created and destroyed under the lock, like the pool. */
			std::shared_ptr< Source > m_defaultSource EMEN_GUARDED_BY(m_sourcePoolMutex);
			std::vector< std::shared_ptr< Source > > m_allSources EMEN_GUARDED_BY(m_sourcePoolMutex);
			std::vector< Source * > m_availableSources EMEN_GUARDED_BY(m_sourcePoolMutex);
			/* NOTE: The listener's medium. Declared after the pool: the sources are sent to this slot, and an effect slot
			 * is deleted once nothing is sent to it (releaseSources() releases them in that order). */
			std::shared_ptr< Effects::Abstract > m_listenerReverb EMEN_GUARDED_BY(m_sourcePoolMutex);
			std::unique_ptr< EffectSlot > m_listenerReverbSlot EMEN_GUARDED_BY(m_sourcePoolMutex);
			ListenerMedium m_listenerMedium EMEN_GUARDED_BY(m_sourcePoolMutex);
			float m_effectsVolume EMEN_GUARDED_BY(m_sourcePoolMutex){DefaultAudioSFXVolume};
			float m_ambienceVolume EMEN_GUARDED_BY(m_sourcePoolMutex){DefaultAudioAmbienceVolume};
			bool m_showInformation{false};
			bool m_usingAdvancedEnumeration{false};
			bool m_prebuiltSoundsGenerated{false};
	};
}
