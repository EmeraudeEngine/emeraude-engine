/*
 * src/Window.console.cpp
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

#include "Window.hpp"

/* STL inclusions. */
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "Console/CommandResult.hpp"
#include "Console/Parameter.hpp"
#include "Console/Types.hpp"
#include "FastJSON.hpp"

namespace EmEn
{
	void
	Window::onRegisterToConsole () noexcept
	{
		this->bindCommand("resize", "Resizes the window (320x240 minimum).",
			{
				{"width", "New window width, in screen coordinates."},
				{"height", "New window height, in screen coordinates."}
			},
			[this] (int32_t width, int32_t height) {
				if ( width < 320 || height < 240 )
				{
					return Console::CommandResult::error("Minimum size is 320x240.");
				}

				/* NOTE: Refused past the device and monitor limits (owner ruling 2026-10-01): the framebuffer of a too large
				 * window exhausted the GPU memory and lost the device. */
				if ( const auto maximum = this->maximumWindowSize(); std::cmp_greater(width, maximum[0]) || std::cmp_greater(height, maximum[1]) )
				{
					return Console::CommandResult::error("The size " + std::to_string(width) + "x" + std::to_string(height) + " is past the limits: at most " + std::to_string(maximum[0]) + "x" + std::to_string(maximum[1]) + ".");
				}

				if ( !this->resize(width, height) )
				{
					return Console::CommandResult::error("Failed to resize window !");
				}

				/* NOTE: The REQUESTED size: the window system applies it asynchronously and may clamp it (to the desktop on
				 * Windows). getState() reads the size applied. */
				return Console::CommandResult::success("Window resize to " + std::to_string(width) + "x" + std::to_string(height) + " requested (getState() gives the size applied).");
			}, Console::CommandHint::Idempotent);

		this->bindCommand("iconify", "Minimises the window; getState() then says \"iconified\": true (where the window system reports it: not on Wayland). Refused in window-less mode.", [this] () {
			if ( m_windowLess )
			{
				return Console::CommandResult::error("There is no window to minimise in window-less mode.");
			}

			this->iconify();

			/* NOTE: The REQUEST: the window system applies it asynchronously. getState() reads the state applied. */
			return Console::CommandResult::success("Window minimise requested (getState() gives the state applied).");
		}, Console::CommandHint::Idempotent);

		this->bindCommand("getBackOnDesktop", "Restores a minimised window on the desktop; does nothing to a window which is not minimised. Refused in window-less mode.", [this] () {
			if ( m_windowLess )
			{
				return Console::CommandResult::error("There is no window to restore in window-less mode.");
			}

			this->getBackOnDesktop();

			return Console::CommandResult::success("Window restore requested (getState() gives the state applied).");
		}, Console::CommandHint::Idempotent);

		/* NOTE: Owner decision 2026-12-19: the window system's own maximise, typed, so an AI or a test reaches it without
		 * the user interface (on macOS it is -[NSWindow zoom:], what Window > Zoom does, and a locked session refuses
		 * the menu to scripting). */
		this->bindCommand("maximize", "Maximises the window the window system's way (macOS: the zoom of Window > Zoom); does nothing to a window already maximised; getState() then says \"maximized\": true. Refused in window-less mode.", [this] () {
			if ( m_windowLess )
			{
				return Console::CommandResult::error("There is no window to maximise in window-less mode.");
			}

			this->maximizeSize();

			/* NOTE: The REQUEST: the window system applies it asynchronously (an animation on macOS). getState() reads the
			 * state applied. */
			return Console::CommandResult::success("Window maximise requested (getState() gives the state applied).");
		}, Console::CommandHint::Idempotent);

		this->bindCommand("restore", "Brings a maximised window back to its size and place before maximize(); does nothing to a window which is not maximised. Refused in window-less mode.", [this] () {
			if ( m_windowLess )
			{
				return Console::CommandResult::error("There is no window to restore in window-less mode.");
			}

			this->restoreSize();

			return Console::CommandResult::success("Window restore requested (getState() gives the state applied).");
		}, Console::CommandHint::Idempotent);

		this->bindCommand("getState", "Returns the window state as JSON (size, position, framebuffer, scale, whether it is minimised or maximised).", [this] () {
			const auto & state = this->state();

			/* NOTE: A JSON document, not a stream: a stream wrote a non-finite scale as "nan" and followed the global
			 * locale (a decimal comma), both invalid JSON. */
			Json::Value json{Json::objectValue};
			json["windowWidth"] = state.windowWidth;
			json["windowHeight"] = state.windowHeight;
			json["windowXPosition"] = state.windowXPosition;
			json["windowYPosition"] = state.windowYPosition;
			json["framebufferWidth"] = state.framebufferWidth;
			json["framebufferHeight"] = state.framebufferHeight;
			json["contentXScale"] = static_cast< double >(std::isfinite(state.contentXScale) ? state.contentXScale : 0.0F);
			json["contentYScale"] = static_cast< double >(std::isfinite(state.contentYScale) ? state.contentYScale : 0.0F);
			/* NOTE: As the window system reports it (GLFW_ICONIFIED): always false on Wayland and in window-less mode. */
			json["iconified"] = this->isIconified();
			/* NOTE: As the window system reports it (GLFW_MAXIMIZED: on macOS, -[NSWindow isZoomed]): always false in
			 * window-less mode. */
			json["maximized"] = this->isSizeMaximized();

			return Console::CommandResult::json(Base::FastJSON::stringify(json));
		}, Console::CommandHint::ReadOnly);
	}
}
