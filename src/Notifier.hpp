/*
 * src/Notifier.hpp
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
#include <memory>
#include <ratio>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions for inheritances. */
#include "ServiceInterface.hpp"

/* Local inclusions for usages. */
#include "BlobTrait.hpp"
#include "Mutex.hpp"
#include "ObserverTrait.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/TextProcessor.hpp"
#include "ThreadSafety.hpp"
#include "Time/EventTrait.hpp"

namespace EmEn::Graphics
{
	class FontResource;
}

namespace EmEn::Overlay
{
	class Manager;
	class Surface;
	class UIScreen;
}

namespace EmEn
{
	/**
	 * @brief The on-screen notifier service.
	 * @note [OBS][STATIC-OBSERVER]
	 * @extends EmEn::ServiceInterface This is a service.
	 * @extends EmEn::Base::ObserverTrait The notifier wants to listen to overlay manager changes.
	 * @extends EmEn::Base::Time::EventTrait The notifier uses a timer to hide a message.
	 */
	class EMEN_API Notifier final : public ServiceInterface, public Base::ObserverTrait, public Base::Time::EventTrait< uint32_t, std::milli >
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"NotifierService"};

			static constexpr uint32_t DefaultDuration{3000};
			static constexpr auto ScreenName{"NotifierScreen"};

			/**
			 * @brief Constructs the notifier service.
			 * @param overlayManager A reference to the overlay manager.
			 */
			explicit
			Notifier (Overlay::Manager & overlayManager) noexcept
				: ServiceInterface{ClassId},
				m_overlayManager{overlayManager}
			{

			}

			/**
			 * @brief Sets the background color of the notifier display.
			 * @param color A reference to a color.
			 */
			void
			setClearColor (const Base::PixelFactory::Color< float > & color) noexcept
			{
				m_clearColor = color;
			}

			/**
			 * @brief Returns the background color of the notifier display.
			 * @return const Base::PixelFactory::Color< float > &
			 */
			[[nodiscard]]
			const Base::PixelFactory::Color< float > &
			clearColor () const noexcept
			{
				return m_clearColor;
			}

			/**
			 * @brief Notifies a message.
			 * @param message A reference to a string.
			 * @param duration The delay of the message staying on screen. Default 3 seconds.
			 */
			void
			push (const std::string & message, uint32_t duration = DefaultDuration) noexcept
			{
				/* NOTE: Any thread may notify (an observer runs on the notifying thread: the track mixer's event thread,
				 * a loading thread): the list is shared with the lifetime timer and the renderer. Whether the notifier
				 * accepts is read under the same lock (m_accepting), never through usable(). */
				const Base::MutexLock lock{m_notificationAccess};

				if ( !m_accepting )
				{
					return;
				}

				m_notifications.emplace_back(message, static_cast< int32_t >(duration));
			}

			/**
			 * @brief Notifies a message.
			 * @param message A reference to a blob.
			 * @param duration The delay of the message staying on screen. Default 3 seconds.
			 */
			void
			push (const Base::BlobTrait & message, uint32_t duration = DefaultDuration) noexcept
			{
				const Base::MutexLock lock{m_notificationAccess};

				if ( !m_accepting )
				{
					return;
				}

				m_notifications.emplace_back(message.get(), static_cast< int32_t >(duration));
			}

			/**
			 * @brief Clears the notification display.
			 */
			void clear () noexcept;

		private:

			/** @copydoc EmEn::ServiceInterface::onInitialize() */
			bool onInitialize () noexcept override;

			/** @copydoc EmEn::ServiceInterface::onTerminate() */
			bool onTerminate () noexcept override;

			/** @copydoc EmEn::Base::ObserverTrait::onNotification() */
			[[nodiscard]]
			bool onNotification (const Base::ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept override;

			/**
			 * @brief Renders the notification on the pixmap.
			 */
			void renderNotifications () noexcept;

			/**
			 * @brief Requests the fonts of the setting Core/Video/Overlay/FallbackFonts, loaded in the background.
			 */
			void requestFallbackFonts () noexcept;

			/**
			 * @brief Gives the text processor the fallback fonts loaded so far. A box stands for a missing character until
			 * then, and the next refresh of the notification draws it.
			 * @note Under the surface's buffer lock, as every use of the processor.
			 */
			void updateFallbackFonts () noexcept;

			/**
			 * @brief Clears the pixmap.
			 * @param bgColor A reference to a background color.
			 */
			void clearDisplay (const Base::PixelFactory::Color< float > & bgColor) const noexcept;

			Overlay::Manager & m_overlayManager;
			std::shared_ptr< Overlay::UIScreen > m_screen;
			std::shared_ptr< Overlay::Surface > m_surface;
			std::shared_ptr< Graphics::FontResource > m_font;
			/* NOTE: Declared BEFORE the processor, which reads them. */
			std::vector< std::shared_ptr< Graphics::FontResource > > m_fallbackFonts;
			Base::PixelFactory::TextProcessor< uint8_t > m_processor;
			Base::PixelFactory::Color< float > m_clearColor{Base::PixelFactory::TranslucentDarkGrey};
			/* NOTE: The lock of the notification list, Clang-checked (decision D12). Taken after the surface's buffer
			 * lock in renderNotifications(), never before it. */
			mutable Base::Mutex m_notificationAccess;
			std::vector< std::pair< std::string, int32_t > > m_notifications EMEN_GUARDED_BY(m_notificationAccess);
			/* NOTE: True from the end of onInitialize() to the start of onTerminate(): push() accepts only then. */
			bool m_accepting EMEN_GUARDED_BY(m_notificationAccess){false};
			/* NOTE: True while a fallback font is not loaded yet. Under the surface's buffer lock, as the processor. */
			bool m_fallbackFontsPending{false};
			/* NOTE: LAST (Ave Robustus II): its callback uses the members above; destroyed first, it stops and joins the
			 * timer before they go — also when onInitialize() failed and onTerminate() never runs. */
			Base::Time::TimerHandle m_timer;
	};
}
