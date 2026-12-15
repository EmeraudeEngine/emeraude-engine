/*
 * src/Scenes/AVConsole/AbstractVirtualDevice.hpp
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
#include <cassert>
#include <cstdint>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <type_traits>

/* Local inclusions for usages. */
#include "Math/CartesianFrame.hpp"
#include "Math/Vector.hpp"
#include "Mutex.hpp"
#include "ThreadSafety.hpp"
#include "Types.hpp"

/* Forward declarations. */
namespace EmEn
{
	struct EngineContext;

	namespace Graphics::RenderTarget
	{
		class Abstract;
	}
}

namespace EmEn::Scenes::AVConsole
{
	/**
	 * @brief This is the base class of each virtual multimedia device in the 3D world.
	 * @extends std::enable_shared_from_this
	 */
	class EMEN_LEAN_API AbstractVirtualDevice : public std::enable_shared_from_this< AbstractVirtualDevice >
	{
		public:

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			AbstractVirtualDevice (const AbstractVirtualDevice & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			AbstractVirtualDevice (AbstractVirtualDevice && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return AbstractVirtualDevice &
			 */
			AbstractVirtualDevice & operator= (const AbstractVirtualDevice & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return AbstractVirtualDevice &
			 */
			AbstractVirtualDevice & operator= (AbstractVirtualDevice && copy) noexcept = delete;

			/**
			 * @brief Destructs an abstract device.
			 */
			virtual ~AbstractVirtualDevice () = default;

			/**
			 * @brief Returns this device as a render target, if it is one.
			 * @note Replaces the down-cast to Graphics::RenderTarget::Abstract (the cascade builds without RTTI): the
			 * render targets override both forms and return themselves. To share the device's ownership, build the
			 * render target's std::shared_ptr with the aliasing constructor on the device's own pointer.
			 * @return Graphics::RenderTarget::Abstract * nullptr when the device is not a render target.
			 */
			[[nodiscard]]
			virtual
			Graphics::RenderTarget::Abstract *
			asRenderTarget () noexcept
			{
				return nullptr;
			}

			/**
			 * @copydoc asRenderTarget()
			 * @return const Graphics::RenderTarget::Abstract * nullptr when the device is not a render target.
			 */
			[[nodiscard]]
			virtual
			const Graphics::RenderTarget::Abstract *
			asRenderTarget () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns the device id.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			id () const noexcept
			{
				return m_id;
			}

			/**
			 * @brief Returns the device type.
			 * @return DeviceType
			 */
			[[nodiscard]]
			DeviceType
			deviceType () const noexcept
			{
				return m_type;
			}

			/**
			 * @brief Returns the device allowed a connexion type.
			 * @return ConnexionType
			 */
			[[nodiscard]]
			ConnexionType
			allowedConnexionType () const noexcept
			{
				return m_allowedConnexionType;
			}

			/**
			 * @brief Returns whether at least one virtual device is connected as an input.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasInputConnected () const noexcept
			{
				const Base::MutexLock lock{m_IOAccess};

				return !m_inputDevicesConnected.empty();
			}

			/**
			 * @brief Returns whether at least one virtual device is connected as an output.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasOutputConnected () const noexcept
			{
				const Base::MutexLock lock{m_IOAccess};

				return !m_outputDevicesConnected.empty();
			}

			/**
			 * @brief Executes a function over each input.
			 * @tparam function_t The type of function. Signature: void (const std::shared_ptr< AbstractVirtualDevice > &)
			 * @param processInput The function to execute, called once per input (never forwarded: it is called again).
			 */
			template< typename function_t >
			void
			forEachInputs (function_t && processInput) const noexcept
				requires (std::is_invocable_v< function_t, const std::shared_ptr< AbstractVirtualDevice > & >)
			{
				const Base::MutexLock lock{m_IOAccess};

				for ( const auto & input : m_inputDevicesConnected )
				{
					processInput(input.lock());
				}
			}

			/**
			 * @brief Executes a function over each output.
			 * @tparam function_t The type of function. Signature: void (const std::shared_ptr< AbstractVirtualDevice > &)
			 * @param processOutput The function to execute, called once per output (never forwarded: it is called again).
			 */
			template< typename function_t >
			void
			forEachOutputs (function_t && processOutput) const noexcept
				requires (std::is_invocable_v< function_t, const std::shared_ptr< AbstractVirtualDevice > & >)
			{
				const Base::MutexLock lock{m_IOAccess};

				for ( const auto & output : m_outputDevicesConnected )
				{
					processOutput(output.lock());
				}
			}

			/**
			 * @brief Returns whether a device is connected.
			 * @param device A reference to a virtual device smart pointer.
			 * @param direction The connexion direction tested. ConnexionType::Both means as input or output.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isConnectedWith (const std::shared_ptr< AbstractVirtualDevice > & device, ConnexionType direction) const noexcept
			{
				const Base::MutexLock lock{m_IOAccess};

				if ( direction == ConnexionType::Input || direction == ConnexionType::Both )
				{
					return m_inputDevicesConnected.contains(device);
				}

				/* NOTE: Both are already tested above. */
				if ( direction == ConnexionType::Output /*|| direction == ConnexionType::Both*/ )
				{
					return m_outputDevicesConnected.contains(device);
				}

				return false;
			}

			/**
			 * @brief Checks if a target device input can be connected to this device output.
			 * @param targetDevice A reference to a virtual device smart pointer.
			 * @return ConnexionResult
			 */
			[[nodiscard]]
			ConnexionResult
			canConnect (const std::shared_ptr< AbstractVirtualDevice > & targetDevice) const noexcept
			{
				/* NOTE: A device is never its own target (connect() would lock its own mutex twice). */
				if ( targetDevice == nullptr || targetDevice.get() == this )
				{
					return ConnexionResult::NotAllowed;
				}

				/* NOTE: Avoid connecting an audio device with a video device -> non sens! */
				if ( m_type != targetDevice->m_type )
				{
					return ConnexionResult::DifferentDeviceType;
				}

				/* NOTE: As connexions go from device output to another device input, this device must allow outputting! */
				if ( m_allowedConnexionType == ConnexionType::Input || targetDevice->m_allowedConnexionType == ConnexionType::Output )
				{
					return ConnexionResult::NotAllowed;
				}

				return ConnexionResult::Success;
			}

			/**
			 * @brief Connects a virtual device to output.
			 * @note this[Output] -> target[Input]
			 * @param engineContext A reference to the audio video managers.
			 * @param targetDevice A reference to a virtual device smart pointer.
			 * @param fireEvents Set to fire or not events on connexion.
			 * @return ConnexionResult
			 */
			ConnexionResult connect (EngineContext & engineContext, const std::shared_ptr< AbstractVirtualDevice > & targetDevice, bool fireEvents) noexcept;

			/**
			 * @brief Disconnects the output of this virtual device from the input of a virtual device.
			 * @param engineContext A reference to the audio video managers.
			 * @param targetDevice A reference to a virtual device smart pointer.
			 * @param fireEvents Set to fire or not events on disconnection.
			 * @return ConnexionResult
			 */
			ConnexionResult disconnect (EngineContext & engineContext, const std::shared_ptr< AbstractVirtualDevice > & targetDevice, bool fireEvents) noexcept;

			/**
			 * @brief Disconnects the device from everything.
			 * @param engineContext A reference to the audio video managers.
			 * @param fireEvents Set to fire or not events on disconnection.
			 */
			void disconnectFromAll (EngineContext & engineContext, bool fireEvents) noexcept;

			/**
			 * @brief Returns a printable state of connexions.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string getConnexionState () const noexcept;

			/**
			 * @brief Returns the video device type.
			 * @warning Ignored on audio device.
			 * @return VideoType
			 */
			[[nodiscard]]
			virtual
			VideoType
			videoType () const noexcept
			{
				/* NOTE: Only a video device should override this method! */
				assert(m_type == DeviceType::Audio);

				return VideoType::NotVideoDevice;
			}

			/**
			 * @brief Updates the video device properties to change render targets matrices.
			 * @note This can be used to transfer through a video device chain.
			 * @warning Ignored on audio device.
			 * @param fovOrNear The field of view if the render target uses a perspective projection or near value for orthographic projection.
			 * @param distanceOrFar The distance if the render target uses a perspective projection or far value for orthographic projection.
			 * @param isOrthographicProjection Orthographic projection instead of perspective.
			 */
			virtual
			void
			updateVideoDeviceProperties ([[maybe_unused]] float fovOrNear, [[maybe_unused]] float distanceOrFar, [[maybe_unused]] bool isOrthographicProjection) noexcept
			{
				/* NOTE: Only a video device should override this method! */
				assert(m_type == DeviceType::Audio);
			}

			/**
			 * @brief Tells the device how close the nearest object it must not clip is, in metres.
			 * @note A SEPARATE hook rather than a fourth parameter on updateVideoDeviceProperties():
			 * that signature already overloads its two arguments by projection mode, only the
			 * perspective path has any use for this, and a defaulted no-op here leaves the five other
			 * video devices and every audio device untouched.
			 * @warning ⚠️⚠️ IT IS THE SWAP CHAIN THAT A SCENE CAMERA CONNECTS TO, so ignoring this is
			 * NOT a safe default for it — an earlier version of this comment claimed the opposite and
			 * the two smallest conformance models rendered entirely empty as a result. The view
			 * matrices live in FIVE separate owners (SwapChain, SceneRenderTarget, View, Texture,
			 * ShadowMap) with no common holder, and each one that carries a perspective projection
			 * must forward this. Only ShadowMap legitimately ignores it: a light's frustum has no
			 * "subject". What is NEVER correct is assuming a scale: see
			 * Graphics::ViewMatricesInterface::setNearestObjectDistance() for what the hard-coded
			 * 0.1 m cost — a millimetric subject rendering nothing at all, and a kilometric scene
			 * spending its depth precision in the first ten centimetres.
			 * @param distance The distance in metres.
			 */
			virtual
			void
			updateNearestObjectDistance ([[maybe_unused]] float distance) noexcept
			{
				/* NOTE: a device that has no projection of its own simply has nothing to do here. */
			}

			/**
			 * @brief Returns the world coordinates of this device.
			 * @return Base::Math::CartesianFrame< float >
			 */
			[[nodiscard]]
			virtual Base::Math::CartesianFrame< float > getWorldCoordinates () const noexcept = 0;

			/**
			 * @brief Updates the device from object coordinates in world space holding it.
			 * @param worldCoordinates A reference to the coordinates of the device.
			 * @param worldVelocity A reference to the velocity vector of the device.
			 */
			virtual void updateDeviceFromCoordinates (const Base::Math::CartesianFrame< float > & worldCoordinates, const Base::Math::Vector< 3, float > & worldVelocity) noexcept = 0;

		protected:

			/**
			 * @brief Constructs an abstract device.
			 * @param name A reference to a string for the device name.
			 * @param type The type of the device.
			 * @param allowedConnexionType The type of connexion this virtual device allows.
			 */
			explicit
			AbstractVirtualDevice (const std::string & name, DeviceType type, ConnexionType allowedConnexionType) noexcept
				: m_id{buildDeviceId(name)},
				m_type{type},
				m_allowedConnexionType{allowedConnexionType}
			{

			}

			/**
			 * @brief Event fired when a virtual device is connected to input.
			 * @note This method uses a pointer instead of a reference to ease the dynamic cast. It will never be null.
			 * @param engineContext A reference to the audio video managers.
			 * @param inputDevice A reference to the virtual device.
			 */
			virtual
			void
			onInputDeviceConnected ([[maybe_unused]] EngineContext & engineContext, [[maybe_unused]] AbstractVirtualDevice & inputDevice) noexcept
			{

			}

			/**
			 * @brief Event fired when a virtual device is connected to output.
			 * @note This method uses a pointer instead of a reference to ease the dynamic cast. It will never be null.
			 * @param engineContext A reference to the audio video managers.
			 * @param outputDevice A reference to the virtual device.
			 */
			virtual
			void
			onOutputDeviceConnected ([[maybe_unused]] EngineContext & engineContext, [[maybe_unused]] AbstractVirtualDevice & outputDevice) noexcept
			{

			}

			/**
			 * @brief Event fired when a virtual device is disconnected to input.
			 * @note This method uses a pointer instead of a reference to ease the dynamic cast. It will never be null.
			 * @param engineContext A reference to the audio video managers.
			 * @param inputDevice A reference to the virtual device.
			 */
			virtual
			void
			onInputDeviceDisconnected ([[maybe_unused]] EngineContext & engineContext, [[maybe_unused]] AbstractVirtualDevice & inputDevice) noexcept
			{

			}

			/**
			 * @brief Event fired when a virtual device is disconnected to output.
			 * @note This method uses a pointer instead of a reference to ease the dynamic cast. It will never be null.
			 * @param engineContext A reference to the audio video managers.
			 * @param outputDevice A reference to the virtual device.
			 */
			virtual
			void
			onOutputDeviceDisconnected ([[maybe_unused]] EngineContext & engineContext, [[maybe_unused]] AbstractVirtualDevice & outputDevice) noexcept
			{

			}

		private:

			/**
			 * @brief Builds a device id using the instance address for uniqueness.
			 * @param name A reference to a string for the device name.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			buildDeviceId (const std::string & name) noexcept
			{
				std::stringstream deviceId;

				/* Use the memory address of this instance to guarantee uniqueness. */
				deviceId << name << '_' << std::hex << reinterpret_cast< uintptr_t >(this);

				return deviceId.str();
			}

			const std::string m_id;
			const DeviceType m_type;
			const ConnexionType m_allowedConnexionType;
			/* NOTE: Ordered by OWNER (std::owner_less<>): nothing is hashed, so an expired device is still a valid key. The
			 * former unordered_set hashed through a shared_ptr built from the weak_ptr, which throws (an abort here) on an
			 * expired one — on a rehash with MSVC, which does not cache hashes (triad 2026-10-01). */
			std::set< std::weak_ptr< AbstractVirtualDevice >, std::owner_less<> > m_inputDevicesConnected EMEN_GUARDED_BY(m_IOAccess);
			std::set< std::weak_ptr< AbstractVirtualDevice >, std::owner_less<> > m_outputDevicesConnected EMEN_GUARDED_BY(m_IOAccess);
			mutable Base::Mutex m_IOAccess;
	};
}
