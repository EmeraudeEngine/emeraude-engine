/*
 * src/Scenes/AVConsole/Manager.hpp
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
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

/* Local inclusions for inheritances. */
#include "NameableTrait.hpp"
#include "Console/ControllableTrait.hpp"
#include "ObserverTrait.hpp"
#include "ObservableTrait.hpp"

/* Local inclusions for usages. */
#include "AbstractVirtualDevice.hpp"
#include "CoreTypes.hpp"
#include "Hash/FNV1a.hpp"
#include "Mutex.hpp"
#include "ThreadSafety.hpp"
#include "Types.hpp"

namespace EmEn::Audio
{
	class Manager;
}

namespace EmEn::Graphics
{
	class Renderer;
}

namespace EmEn::Scenes::AVConsole
{
	/**
	 * @brief The audio/video manager links every virtual audio/video input/output from a scene.
	 * @note [OBS][STATIC-OBSERVER][STATIC-OBSERVABLE]
	 * @extends EmEn::Base::NameableTrait The audio/video manager can have a name according to a scene.
	 * @extends EmEn::Console::ControllableTrait The audio/video manager is usable from the console.
	 * @extends EmEn::Base::ObserverTrait The audio/video manager wants to get notifications from devices.
	 * @extends EmEn::Base::ObserverTrait The audio/video manager dispatches device configuration changes.
	 */
	class EMEN_API Manager final : public Base::NameableTrait, public Console::ControllableTrait, public Base::ObserverTrait, public Base::ObservableTrait
	{
		public:

			/** @brief Observable notification codes. */
			enum NotificationCode : std::uint8_t
			{
				VideoDeviceAdded,
				VideoDeviceRemoved,
				AudioDeviceAdded,
				AudioDeviceRemoved,
				RenderToShadowMapAdded,
				RenderToTextureAdded,
				RenderToViewAdded,
				/* Enumeration boundary. */
				MaxEnum
			};

			/** @brief Observable class identification. */
			static constexpr auto ClassId{"AVConsoleManager"};

			/** @brief The reserved name for the default view device. */
			static const std::string DefaultViewName;
			static const std::string DefaultSpeakerName;

			/**
			 * @brief Constructs the audio/video manager.
			 * @param name A reference to a string.
			 * @param graphicsRenderer A reference to the graphics renderer.
			 * @param audioManager A reference to the audio manager.
			 */
			Manager (const std::string & name, Graphics::Renderer & graphicsRenderer, Audio::Manager & audioManager) noexcept;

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
			 * @brief Shares the audio video managers.
			 * @return const EngineContext &
			 */
			[[nodiscard]]
			const EngineContext &
			engineContext () const noexcept
			{
				return m_engineContext;
			}

			/**
			 * @brief Shares the audio video managers.
			 * @return EngineContext &
			 */
			[[nodiscard]]
			EngineContext &
			engineContext () noexcept
			{
				return m_engineContext;
			}

			/**
			 * @brief Shares the graphics renderer service.
			 * @return Graphics::Renderer &
			 */
			[[nodiscard]]
			Graphics::Renderer &
			graphicsRenderer () const noexcept
			{
				return m_engineContext.graphicsRenderer;
			}

			/**
			 * @brief Shares the audio manager service.
			 * @return Audio::Manager &
			 */
			[[nodiscard]]
			Audio::Manager &
			audioManager () const noexcept
			{
				return m_engineContext.audioManager;
			}

			/**
			 * @brief Returns whether a virtual video device exists.
			 * @param deviceId A reference to a string.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isVideoDeviceExists (const std::string & deviceId) const noexcept
			{
				const Base::MutexLock lock{m_deviceAccess};

				return m_virtualVideoDevices.contains(deviceId);
			}

			/**
			 * @brief Returns whether a virtual audio device exists.
			 * @param deviceId A reference to a string.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isAudioDeviceExists (const std::string & deviceId) const noexcept
			{
				const Base::MutexLock lock{m_deviceAccess};

				return m_virtualAudioDevices.contains(deviceId);
			}

			/**
			 * @brief Returns whether a primary video output is set.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasPrimaryVideoOutput () const noexcept
			{
				const Base::MutexLock lock{m_deviceAccess};

				return !m_primaryOutputVideoDeviceId.empty();
			}

			/**
			 * @brief Returns whether a primary audio output is set.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasPrimaryAudioOutput () const noexcept
			{
				const Base::MutexLock lock{m_deviceAccess};

				return !m_primaryOutputAudioDeviceId.empty();
			}

			/**
			 * @brief Returns a video device by its name.
			 * @param deviceId A reference to a string.
			 * @return std::shared_ptr< AbstractVirtualDevice >
			 */
			[[nodiscard]]
			std::shared_ptr< AbstractVirtualDevice >
			getVideoDevice (const std::string & deviceId) const noexcept
			{
				const Base::MutexLock lock{m_deviceAccess};

				return this->getVideoDeviceNoLock(deviceId);
			}

			/**
			 * @brief Returns an audio device by its name.
			 * @param deviceId A reference to a string.
			 * @return std::shared_ptr< AbstractVirtualDevice >
			 */
			[[nodiscard]]
			std::shared_ptr< AbstractVirtualDevice >
			getAudioDevice (const std::string & deviceId) const noexcept
			{
				const Base::MutexLock lock{m_deviceAccess};

				return this->getAudioDeviceNoLock(deviceId);
			}

			/**
			 * @brief Returns a list of video sources.
			 * @return std::vector< std::shared_ptr< AbstractVirtualDevice > >
			 */
			[[nodiscard]]
			std::vector< std::shared_ptr< AbstractVirtualDevice > >
			getVideoDeviceSources () const noexcept
			{
				const Base::MutexLock lock{m_deviceAccess};

				return this->getVideoDeviceSourcesNoLock();
			}

			/**
			 * @brief Returns a list of audio sources.
			 * @return std::vector< std::shared_ptr< AbstractVirtualDevice > >
			 */
			[[nodiscard]]
			std::vector< std::shared_ptr< AbstractVirtualDevice > >
			getAudioDeviceSources () const noexcept
			{
				const Base::MutexLock lock{m_deviceAccess};

				return this->getAudioDeviceSourcesNoLock();
			}

			/**
			 * @brief Returns the primary video device.
			 * @return std::shared_ptr< AbstractVirtualDevice >
			 */
			[[nodiscard]]
			std::shared_ptr< AbstractVirtualDevice >
			getPrimaryVideoDevice () const noexcept
			{
				const Base::MutexLock lock{m_deviceAccess};

				if ( m_primaryOutputVideoDeviceId.empty() )
				{
					return nullptr;
				}

				return this->getVideoDeviceNoLock(m_primaryOutputVideoDeviceId);
			}

			/**
			 * @brief Returns the primary audio device.
			 * @return std::shared_ptr< AbstractVirtualDevice >
			 */
			[[nodiscard]]
			std::shared_ptr< AbstractVirtualDevice >
			getPrimaryAudioDevice () const noexcept
			{
				const Base::MutexLock lock{m_deviceAccess};

				if ( m_primaryOutputAudioDeviceId.empty() )
				{
					return nullptr;
				}

				return this->getAudioDeviceNoLock(m_primaryOutputAudioDeviceId);
			}

			/**
			 * @brief Adds a virtual video device.
			 * @param device A reference to a virtual video device smart pointer.
			 * @param primaryDevice Set the device as primary for its connexion type. Default false.
			 * @return bool
			 */
			bool
			addVideoDevice (const std::shared_ptr< AbstractVirtualDevice > & device, bool primaryDevice = false) noexcept
			{
				const Base::MutexLock lock{m_deviceAccess};

				return this->addVideoDeviceNoLock(device, primaryDevice);
			}

			/**
			 * @brief Adds a virtual audio device.
			 * @param device A reference to a virtual audio device smart pointer.
			 * @param primaryDevice Set the device as primary for its connexion type. Default false.
			 * @return bool
			 */
			bool
			addAudioDevice (const std::shared_ptr< AbstractVirtualDevice > & device, bool primaryDevice = false) noexcept
			{
				const Base::MutexLock lock{m_deviceAccess};

				return this->addAudioDeviceNoLock(device, primaryDevice);
			}

			/**
			 * @brief Removes a virtual video device.
			 * @param device A reference to a virtual video device smart pointer.
			 * @return bool
			 */
			bool removeVideoDevice (const std::shared_ptr< AbstractVirtualDevice > & device) noexcept;

			/**
			 * @brief Removes a virtual audio device.
			 * @param device A reference to a virtual audio device smart pointer.
			 * @return bool
			 */
			bool removeAudioDevice (const std::shared_ptr< AbstractVirtualDevice > & device) noexcept;

			/**
			 * @brief Connects two video devices.
			 * @param sourceDeviceId A reference to a string of an output virtual video device id.
			 * @param targetDeviceId A reference to a string of an input virtual video device id.
			 * @return bool
			 */
			bool connectVideoDevices (const std::string & sourceDeviceId, const std::string & targetDeviceId) noexcept;

			/**
			 * @brief Connects two audio devices.
			 * @param sourceDeviceId A reference to a string of an output virtual audio device id.
			 * @param targetDeviceId A reference to a string of an input virtual audio device id.
			 * @return bool
			 */
			bool connectAudioDevices (const std::string & sourceDeviceId, const std::string & targetDeviceId) noexcept;

			/**
			 * @brief Auto-connects the primary video devices.
			 * @return bool
			 */
			bool autoConnectPrimaryVideoDevices () noexcept;

			/**
			 * @brief Switches the PRIMARY video output to another source device (camera cut).
			 * @note Disconnects every source currently feeding the primary output, then
			 * connects the requested one. The physical camera contract completes the cut:
			 * see Scene::switchToCamera() which also transfers the active-camera authority.
			 * Before the primary output exists (a scene built but not enabled yet), the cut is PENDING: the source
			 * becomes the primary input, and autoConnectPrimaryVideoDevices() connects it at the scene's first
			 * enable() — the equivalent of a view target set before play starts.
			 * @param sourceDeviceId The identifier of the new source video device.
			 * @return bool Whether the switch succeeded (or is pending); false for an unknown device or one that
			 * cannot be a source.
			 */
			[[nodiscard]]
			bool switchPrimaryVideoSource (const std::string & sourceDeviceId) noexcept;

			/**
			 * @brief Auto-connects the primary audio devices.
			 * @return bool
			 */
			bool autoConnectPrimaryAudioDevices () noexcept;

			/**
			 * @brief Returns a printable device List.
			 * @param deviceType The type of devices. Default both.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string getDeviceList (DeviceType deviceType = DeviceType::Both) const noexcept;

			/**
			 * @brief Returns a printable state of connexions.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string getConnexionStates () const noexcept;

			/**
			 * @brief Clears all devices from the console.
			 */
			void clear () noexcept;

		private:

			/** @copydoc EmEn::Base:ObserverTrait::onNotification() */
			[[nodiscard]]
			bool onNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept override;

			/** @copydoc EmEn::Console::ControllableTrait::onRegisterToConsole. */
			void onRegisterToConsole () noexcept override;

			/**
			 * @brief Adds a virtual video device.
			 * @note This method doesn't lock the access mutex.
			 * @param device A reference to a virtual video device smart pointer.
			 * @param primaryDevice Set the device as primary for its connexion type.
			 * @return bool
			 */
			bool addVideoDeviceNoLock (const std::shared_ptr< AbstractVirtualDevice > & device, bool primaryDevice) noexcept EMEN_REQUIRES(m_deviceAccess);

			/**
			 * @brief Adds a virtual audio device.
			 * @note This method doesn't lock the access mutex.
			 * @param device A reference to a virtual audio device smart pointer.
			 * @param primaryDevice Set the device as primary for its connexion type.
			 * @return bool
			 */
			bool addAudioDeviceNoLock (const std::shared_ptr< AbstractVirtualDevice > & device, bool primaryDevice) noexcept EMEN_REQUIRES(m_deviceAccess);

			/**
			 * @brief Returns a video device by its name.
			 * @note This method doesn't lock the access mutex.
			 * @param deviceId A reference to a string.
			 * @return std::shared_ptr< AbstractVirtualDevice >
			 */
			std::shared_ptr< AbstractVirtualDevice >
			getVideoDeviceNoLock (const std::string & deviceId) const noexcept EMEN_REQUIRES(m_deviceAccess)
			{
				const auto deviceIt = m_virtualVideoDevices.find(deviceId);

				if ( deviceIt == m_virtualVideoDevices.cend() )
				{
					return nullptr;
				}

				return deviceIt->second;
			}

			/**
			 * @brief Returns an audio device by its name.
			 * @note This method doesn't lock the access mutex.
			 * @param deviceId A reference to a string.
			 * @return std::shared_ptr< AbstractVirtualDevice >
			 */
			std::shared_ptr< AbstractVirtualDevice >
			getAudioDeviceNoLock (const std::string & deviceId) const noexcept EMEN_REQUIRES(m_deviceAccess)
			{
				const auto deviceIt = m_virtualAudioDevices.find(deviceId);

				if ( deviceIt == m_virtualAudioDevices.cend() )
				{
					return nullptr;
				}

				return deviceIt->second;
			}

			/**
			 * @brief Returns a list of video sources.
			 * @note This method doesn't lock the access mutex.
			 * @return std::vector< std::shared_ptr< AbstractVirtualDevice > >
			 */
			[[nodiscard]]
			std::vector< std::shared_ptr< AbstractVirtualDevice > > getVideoDeviceSourcesNoLock () const noexcept EMEN_REQUIRES(m_deviceAccess);

			/**
			 * @brief Returns a list of audio sources.
			 * @note This method doesn't lock the access mutex.
			 * @return std::vector< std::shared_ptr< AbstractVirtualDevice > >
			 */
			[[nodiscard]]
			std::vector< std::shared_ptr< AbstractVirtualDevice > > getAudioDeviceSourcesNoLock () const noexcept EMEN_REQUIRES(m_deviceAccess);

			/**
			 * @brief Automatically selects a primary input video device.
			 * @note This method doesn't lock the access mutex.
			 * @note If a primary device is already selected, the function won't change anything.
			 * @return bool
			 */
			bool autoSelectPrimaryInputVideoDevice () noexcept EMEN_REQUIRES(m_deviceAccess);

			/**
			 * @brief Automatically selects a primary input audio device.
			 * @note This method doesn't lock the access mutex.
			 * @note If a primary device is already selected, the function won't change anything.
			 * @return bool
			 */
			bool autoSelectPrimaryInputAudioDevice () noexcept EMEN_REQUIRES(m_deviceAccess);

			EngineContext m_engineContext;
			std::unordered_map< std::string, std::shared_ptr< AbstractVirtualDevice > > m_virtualVideoDevices EMEN_GUARDED_BY(m_deviceAccess);
			std::unordered_map< std::string, std::shared_ptr< AbstractVirtualDevice > > m_virtualAudioDevices EMEN_GUARDED_BY(m_deviceAccess);
			std::string m_primaryInputVideoDeviceId EMEN_GUARDED_BY(m_deviceAccess); /* Like a camera. */
			std::string m_primaryOutputVideoDeviceId EMEN_GUARDED_BY(m_deviceAccess); /* Like a view. */
			std::string m_primaryInputAudioDeviceId EMEN_GUARDED_BY(m_deviceAccess); /* Like a microphone. */
			std::string m_primaryOutputAudioDeviceId EMEN_GUARDED_BY(m_deviceAccess); /* Like a speaker. */
			mutable Base::Mutex m_deviceAccess;
	};
}
