/*
 * src/Scenes/AVConsole/Manager.cpp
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

#include "Manager.hpp"

/* STL inclusions. */
#include <ranges>
#include <sstream>

/* Local inclusions. */
#include "Any.hpp"
#include "BlobTrait.hpp"
#include "Scenes/AVConsole/AbstractVirtualDevice.hpp"
#include "Scenes/AVConsole/Types.hpp"
#include "Tracer.hpp"

namespace EmEn::Scenes::AVConsole
{
	using namespace Base;
	using namespace Graphics;

	const std::string Manager::DefaultViewName{"DefaultView"};
	const std::string Manager::DefaultSpeakerName{"DefaultSpeaker"};

	Manager::Manager (const std::string & name, Renderer & graphicsRenderer, Audio::Manager & audioManager) noexcept
		: NameableTrait{name + ClassId},
		ControllableTrait{ClassId},
		m_engineContext{graphicsRenderer, audioManager}
	{

	}

	bool
	Manager::addVideoDeviceNoLock (const std::shared_ptr< AbstractVirtualDevice > & device, bool primaryDevice) noexcept
	{
		if ( device->deviceType() != DeviceType::Video )
		{
			TraceWarning{ClassId} << "The virtual device '" << device->id() << "' is not a video device !";

			return false;
		}

		if ( !m_virtualVideoDevices.contains(device->id()) )
		{
			if ( !m_virtualVideoDevices.emplace(device->id(), device).second )
			{
				TraceWarning{ClassId} << "Unable to register the virtual video device '" << device->id() << "' !";

				return false;
			}

			TraceSuccess{ClassId} << "New virtual video device '" << device->id() << "' available !";

			this->notify(VideoDeviceAdded, device);
		}
		else
		{
			TraceInfo{ClassId} << "Virtual video device '" << device->id() << "' already registered !";
		}

		/* NOTE: Set the device as primary if requested and even if it is already registered. */
		if ( primaryDevice )
		{
			switch ( device->allowedConnexionType() )
			{
				case ConnexionType::Output :
					TraceDebug{ClassId} << "Virtual video device '" << device->id() << "' declared as primary input (I.e. Camera) !";

					m_primaryInputVideoDeviceId = device->id();
					break;

				case ConnexionType::Input :
				case ConnexionType::Both :
					TraceDebug{ClassId} << "Virtual video device '" << device->id() << "' declared as primary output (I.e. Screen) !";

					m_primaryOutputVideoDeviceId = device->id();
					break;
			}
		}

		return true;
	}

	bool
	Manager::addAudioDeviceNoLock (const std::shared_ptr< AbstractVirtualDevice > & device, bool primaryDevice) noexcept
	{
		if ( device->deviceType() != DeviceType::Audio )
		{
			TraceWarning{ClassId} << "The virtual device '" << device->id() << "' is not an audio device !";

			return false;
		}

		if ( !m_virtualAudioDevices.contains(device->id()) )
		{
			if ( !m_virtualAudioDevices.emplace(device->id(), device).second )
			{
				TraceWarning{ClassId} << "Unable to register the virtual audio device '" << device->id() << "' !";

				return false;
			}

			TraceSuccess{ClassId} << "New virtual audio device '" << device->id() << "' available !";

			this->notify(AudioDeviceAdded, device);
		}
		else
		{
			TraceInfo{ClassId} << "Virtual audio device '" << device->id() << "' already registered !";
		}

		/* NOTE: Set the device as primary if requested and even if it is already registered. */
		if ( primaryDevice )
		{
			switch ( device->allowedConnexionType() )
			{
				case ConnexionType::Output :
					TraceDebug{ClassId} << "Virtual audio device '" << device->id() << "' declared as primary input (I.e. Microphone) !";

					m_primaryInputAudioDeviceId = device->id();
					break;

				case ConnexionType::Input :
				case ConnexionType::Both :
					TraceDebug{ClassId} << "Virtual audio device '" << device->id() << "' declared as primary output (I.e. Speaker) !";

					m_primaryOutputAudioDeviceId = device->id();
					break;
			}
		}

		return true;
	}

	bool
	Manager::removeVideoDevice (const std::shared_ptr< AbstractVirtualDevice > & device) noexcept
	{
		const Base::MutexLock lock{m_deviceAccess};

		if ( device->deviceType() != DeviceType::Video )
		{
			TraceWarning{ClassId} << "The virtual device '" << device->id() << "' is not a video device !";

			return false;
		}

		device->disconnectFromAll(m_engineContext, true);

		if ( m_virtualVideoDevices.erase(device->id()) <= 0 )
		{
			TraceInfo{ClassId} << "There is no virtual video device '" << device->id() << "' registered !";

			return false;
		}

		TraceSuccess{ClassId} << "Virtual video device '" << device->id() << "' removed !";

		this->notify(VideoDeviceRemoved, device);

		return true;
	}

	bool
	Manager::removeAudioDevice (const std::shared_ptr< AbstractVirtualDevice > & device) noexcept
	{
		const Base::MutexLock lock{m_deviceAccess};

		if ( device->deviceType() != DeviceType::Audio )
		{
			TraceWarning{ClassId} << "The virtual device '" << device->id() << "' is not an audio device !";

			return false;
		}

		device->disconnectFromAll(m_engineContext, true);

		if ( m_virtualAudioDevices.erase(device->id()) <= 0 )
		{
			TraceInfo{ClassId} << "There is no virtual audio device '" << device->id() << "' registered !";

			return false;
		}

		TraceSuccess{ClassId} << "Virtual audio device '" << device->id() << "' removed !";

		this->notify(AudioDeviceRemoved, device);

		return true;
	}

	std::vector< std::shared_ptr< AbstractVirtualDevice > >
	Manager::getVideoDeviceSourcesNoLock () const noexcept
	{
		std::vector< std::shared_ptr< AbstractVirtualDevice > > list{};
		list.reserve(m_virtualVideoDevices.size());

		for ( const auto & device : std::ranges::views::values(m_virtualVideoDevices) )
		{
			if ( device->allowedConnexionType() == ConnexionType::Output )
			{
				list.emplace_back(device);
			}
		}

		return list;
	}

	std::vector< std::shared_ptr< AbstractVirtualDevice > >
	Manager::getAudioDeviceSourcesNoLock () const noexcept
	{
		std::vector< std::shared_ptr< AbstractVirtualDevice > > list{};
		list.reserve(m_virtualAudioDevices.size());

		for ( const auto & device : std::ranges::views::values(m_virtualAudioDevices) )
		{
			if ( device->allowedConnexionType() == ConnexionType::Output )
			{
				list.emplace_back(device);
			}
		}

		return list;
	}

	bool
	Manager::connectVideoDevices (const std::string & sourceDeviceId, const std::string & targetDeviceId) noexcept
	{
		std::shared_ptr< AbstractVirtualDevice > sourceDevice;
		std::shared_ptr< AbstractVirtualDevice > targetDevice;

		{
			const Base::MutexLock lock{m_deviceAccess};

			sourceDevice = this->getVideoDeviceNoLock(sourceDeviceId);

			if ( sourceDevice == nullptr )
			{
				TraceError{ClassId} << "Unable to find virtual video device '" << sourceDeviceId << "' as source device to connect !";

				return false;
			}

			targetDevice = this->getVideoDeviceNoLock(targetDeviceId);

			if ( targetDevice == nullptr )
			{
				TraceError{ClassId} << "Unable to find virtual video device '" << targetDeviceId << "' as target device to connect !";

				return false;
			}
		}

		if ( sourceDevice->isConnectedWith(targetDevice, ConnexionType::Output) )
		{
			return true;
		}

		switch ( sourceDevice->connect(m_engineContext, targetDevice, true) )
		{
			case ConnexionResult::Success :
				TraceSuccess{ClassId} << "The video device '" << sourceDeviceId << "' is connected to '" << targetDeviceId << "' !";

				break;

			case ConnexionResult::Failure :
				TraceError{ClassId} << "Unable to connect video device '" << sourceDeviceId << "' to '" << targetDeviceId << "' !";

				return false;

			case ConnexionResult::DifferentDeviceType :
				TraceError{ClassId} << "The device '" << sourceDeviceId << "' or '" << targetDeviceId << "' is not a video device !";

				return false;

			case ConnexionResult::NotAllowed :
				TraceError{ClassId} << "The device '" << sourceDeviceId << "' and '" << targetDeviceId << "' are not allowed to connect !";

				return false;
		}

		return true;
	}

	bool
	Manager::connectAudioDevices (const std::string & sourceDeviceId, const std::string & targetDeviceId) noexcept
	{
		std::shared_ptr< AbstractVirtualDevice > sourceDevice;
		std::shared_ptr< AbstractVirtualDevice > targetDevice;

		{
			const Base::MutexLock lock{m_deviceAccess};

			sourceDevice = this->getAudioDeviceNoLock(sourceDeviceId);

			if ( sourceDevice == nullptr )
			{
				TraceError{ClassId} << "Unable to find virtual audio device '" << sourceDeviceId << "' as source device to connect !";

				return false;
			}

			targetDevice = this->getAudioDeviceNoLock(targetDeviceId);

			if ( targetDevice == nullptr )
			{
				TraceError{ClassId} << "Unable to find virtual audio device '" << targetDeviceId << "' as target device to connect !";

				return false;
			}
		}

		if ( sourceDevice->isConnectedWith(targetDevice, ConnexionType::Output) )
		{
			return true;
		}

		switch ( sourceDevice->connect(m_engineContext, targetDevice, true) )
		{
			case ConnexionResult::Success :
				TraceSuccess{ClassId} << "The audio device '" << sourceDeviceId << "' is connected to '" << targetDeviceId << "' !";

				break;

			case ConnexionResult::Failure :
				TraceError{ClassId} << "Unable to connect audio device '" << sourceDeviceId << "' to '" << targetDeviceId << "' !";

				return false;

			case ConnexionResult::DifferentDeviceType :
				TraceError{ClassId} << "The device '" << sourceDeviceId << "' or '" << targetDeviceId << "' is not an audio device !";

				return false;

			case ConnexionResult::NotAllowed :
				TraceError{ClassId} << "The audio device '" << sourceDeviceId << "' and '" << targetDeviceId << "' are not allowed to connect !";

				return false;
		}

		return true;
	}

	bool
	Manager::autoConnectPrimaryVideoDevices () noexcept
	{
		std::string sourceId;
		std::string targetId;

		{
			const Base::MutexLock lock{m_deviceAccess};

			if ( !this->autoSelectPrimaryInputVideoDevice() )
			{
				Tracer::error(ClassId, "There is no input primary video device declared !");

				return false;
			}

			if ( m_primaryOutputVideoDeviceId.empty() )
			{
				Tracer::info(ClassId, "There is no output primary video device declared ! Creating a view ...");

				return false;
			}

			sourceId = m_primaryInputVideoDeviceId;
			targetId = m_primaryOutputVideoDeviceId;
		}

		TraceDebug{ClassId} << "Connecting devices : " << sourceId << " => " << targetId;

		return this->connectVideoDevices(sourceId, targetId);
	}

	bool
	Manager::switchPrimaryVideoSource (const std::string & sourceDeviceId) noexcept
	{
		std::shared_ptr< AbstractVirtualDevice > targetDevice;
		std::vector< std::shared_ptr< AbstractVirtualDevice > > previousSources;
		std::string targetDeviceId;

		{
			const Base::MutexLock lock{m_deviceAccess};

			const auto sourceDevice = this->getVideoDeviceNoLock(sourceDeviceId);

			if ( sourceDevice == nullptr )
			{
				TraceError{ClassId} << "Unable to find virtual video device '" << sourceDeviceId << "' to switch to !";

				return false;
			}

			/* A cut before the primary output exists (a scene built but not enabled yet): the source becomes the primary
			 * input, and autoConnectPrimaryVideoDevices() connects it when the scene is enabled for the first time
			 * (autoSelectPrimaryInputVideoDevice() keeps an input already chosen). */
			if ( m_primaryOutputVideoDeviceId.empty() )
			{
				if ( sourceDevice->allowedConnexionType() == ConnexionType::Input )
				{
					TraceError{ClassId} << "The virtual video device '" << sourceDeviceId << "' is not a source: it cannot be cut to !";

					return false;
				}

				m_primaryInputVideoDeviceId = sourceDeviceId;

				TraceDebug{ClassId} << "No primary video output yet: '" << sourceDeviceId << "' will be connected to it when it is declared.";

				return true;
			}

			targetDeviceId = m_primaryOutputVideoDeviceId;
			targetDevice = this->getVideoDeviceNoLock(targetDeviceId);

			if ( targetDevice == nullptr )
			{
				TraceError{ClassId} << "Unable to find the primary output video device '" << targetDeviceId << "' !";

				return false;
			}

			/* Collect every OTHER source currently feeding the primary output:
			 * a render target must have a single point of view. */
			for ( const auto & device : this->getVideoDeviceSourcesNoLock() )
			{
				if ( device != sourceDevice && device->isConnectedWith(targetDevice, ConnexionType::Output) )
				{
					previousSources.emplace_back(device);
				}
			}

			m_primaryInputVideoDeviceId = sourceDeviceId;
		}

		for ( const auto & device : previousSources )
		{
			device->disconnect(m_engineContext, targetDevice, true);
		}

		return this->connectVideoDevices(sourceDeviceId, targetDeviceId);
	}

	bool
	Manager::autoConnectPrimaryAudioDevices () noexcept
	{
		std::string sourceId;
		std::string targetId;

		{
			const Base::MutexLock lock{m_deviceAccess};

			if ( !this->autoSelectPrimaryInputAudioDevice() )
			{
				Tracer::error(ClassId, "There is no input primary audio device declared !");

				return false;
			}

			if ( m_primaryOutputAudioDeviceId.empty() )
			{
				Tracer::info(ClassId, "There is no output primary audio device declared ! Creating a speaker ...");

				return false;
			}

			sourceId = m_primaryInputAudioDeviceId;
			targetId = m_primaryOutputAudioDeviceId;
		}

		TraceDebug{ClassId} << "Connecting devices : " << sourceId << " => " << targetId;

		return this->connectAudioDevices(sourceId, targetId);
	}

	std::string
	Manager::getConnexionStates () const noexcept
	{
		const Base::MutexLock lock{m_deviceAccess};

		std::stringstream string;

		string << "Video routes :" "\n";

		for ( const auto & device : this->getVideoDeviceSourcesNoLock() )
		{
			string << device->getConnexionState();
		}

		string << "Audio routes :" "\n";

		for ( const auto & device : this->getAudioDeviceSourcesNoLock() )
		{
			string << device->getConnexionState();
		}

		return string.str();
	}

	std::string
	Manager::getDeviceList (DeviceType deviceType) const noexcept
	{
		const Base::MutexLock lock{m_deviceAccess};

		std::stringstream string;

		if ( deviceType == DeviceType::Video || deviceType == DeviceType::Both )
		{
			{
				size_t count = 0;

				string << "Video input devices :" "\n";

				for ( const auto & [name, device] : m_virtualVideoDevices )
				{
					const auto deviceConnexionType = device->allowedConnexionType();

					if ( deviceConnexionType == ConnexionType::Output || deviceConnexionType == ConnexionType::Both )
					{
						string << " - '" << name << "'" "\n";

						count++;
					}
				}

				if ( count == 0 )
				{
					string << " None !" "\n";
				}
			}

			{
				size_t count = 0;

				string << "Video output devices :" "\n";

				for ( const auto & [name, device] : m_virtualVideoDevices )
				{
					const auto deviceConnexionType = device->allowedConnexionType();

					if ( deviceConnexionType == ConnexionType::Input || deviceConnexionType == ConnexionType::Both )
					{
						string << " - '" << name << "'" "\n";

						count++;
					}
				}

				if ( count == 0 )
				{
					string << " None !" "\n";
				}
			}
		}

		if ( deviceType == DeviceType::Audio || deviceType == DeviceType::Both )
		{
			{
				size_t count = 0;

				string << "Audio input devices :" "\n";

				for ( const auto & [name, device] : m_virtualAudioDevices )
				{
					const auto deviceConnexionType = device->allowedConnexionType();

					if ( deviceConnexionType == ConnexionType::Output || deviceConnexionType == ConnexionType::Both )
					{
						string << " - '" << name << "'" "\n";

						count++;
					}
				}

				if ( count == 0 )
				{
					string << " None !" "\n";
				}
			}

			{
				size_t count = 0;

				string << "Audio output devices :" "\n";

				for ( const auto & [name, device] : m_virtualAudioDevices )
				{
					const auto deviceConnexionType = device->allowedConnexionType();

					if ( deviceConnexionType == ConnexionType::Input || deviceConnexionType == ConnexionType::Both )
					{
						string << " - '" << name << "'" "\n";

						count++;
					}
				}

				if ( count == 0 )
				{
					string << " None !" "\n";
				}
			}
		}

		return string.str();
	}

	void
	Manager::clear () noexcept
	{
		const Base::MutexLock lock{m_deviceAccess};

		/* NOTE: Clearing the primary device names. */
		m_primaryOutputAudioDeviceId.clear();
		m_primaryInputAudioDeviceId.clear();
		m_primaryOutputVideoDeviceId.clear();
		m_primaryInputVideoDeviceId.clear();

		m_virtualVideoDevices.clear();
		m_virtualAudioDevices.clear();
	}

	bool
	Manager::onNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & /*data*/) noexcept
	{
		/* NOTE: Don't know what it is, goodbye! */
		TraceDebug{ClassId} <<
			"Received an unhandled notification (Code:" << notificationCode << ") from observable (UID:" << observable->classUID() << ")  ! "
			"Forgetting it ...";

		return false;
	}

	bool
	Manager::autoSelectPrimaryInputVideoDevice () noexcept
	{
		if ( m_primaryInputVideoDeviceId.empty() )
		{
			const auto selectedDeviceIt = std::ranges::find_if(m_virtualVideoDevices, [] (const auto & deviceIt) {
				return deviceIt.second->allowedConnexionType() == ConnexionType::Output;
			});

			if ( selectedDeviceIt == m_virtualVideoDevices.cend() )
			{
				return false;
			}

			m_primaryInputVideoDeviceId = selectedDeviceIt->first;
		}

		return true;
	}

	bool
	Manager::autoSelectPrimaryInputAudioDevice () noexcept
	{
		if ( m_primaryInputAudioDeviceId.empty() )
		{
			const auto selectedDeviceIt = std::ranges::find_if(m_virtualAudioDevices, [] (const auto & deviceIt) {
				return deviceIt.second->allowedConnexionType() == ConnexionType::Output;
			});

			if ( selectedDeviceIt == m_virtualAudioDevices.cend() )
			{
				return false;
			}

			m_primaryInputAudioDeviceId = selectedDeviceIt->first;
		}

		return true;
	}
}
