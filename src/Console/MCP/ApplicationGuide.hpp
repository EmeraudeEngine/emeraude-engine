/*
 * src/Console/MCP/ApplicationGuide.hpp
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

/* STL inclusions. */
#include <cstddef>
#include <string>
#include <string_view>

namespace EmEn::Console::MCP
{
	/**
	 * @brief What an application built on the engine adds to the MCP server's announcement: its own guidance for
	 * the model, sent after the engine's instructions (`initialize`, `server/discover`).
	 * @note Given to Core's constructor, because the MCP server starts INSIDE that constructor: nothing the
	 * application does later (a setter, an overridden hook) could reach a client that connects at start-up.
	 * The server copies the text when it starts; it never changes afterwards.
	 * @note The identity the server announces needs nothing here: `serverInfo` is built from the Identification
	 * (application name and version) Core already receives.
	 * @note The text is the APPLICATION's: its domain, its units, which of its tools to call first. It is checked
	 * when the server starts — longer than MaxInstructionsBytes, it is refused as a whole (an error is traced and
	 * the engine's instructions are announced alone); an invalid UTF-8 sequence is replaced with U+FFFD.
	 * @warning A client may cut the announced instructions (MCP::ClientInstructionsBudget): put what matters first.
	 */
	class ApplicationGuide final
	{
		public:

			/** @brief The longest instructions supplement accepted, in bytes (owner decision, 2026-11-28). */
			static constexpr size_t MaxInstructionsBytes{4096};

			/**
			 * @brief Constructs an empty guide: the server announces the engine's instructions alone.
			 */
			ApplicationGuide () noexcept = default;

			/**
			 * @brief Constructs a guide from the application's instructions supplement.
			 * @param instructions The text, UTF-8, at most MaxInstructionsBytes bytes. It is copied.
			 */
			explicit
			ApplicationGuide (std::string_view instructions) noexcept
				: m_instructions{instructions}
			{

			}

			/**
			 * @brief Returns the instructions supplement, as given (not validated yet).
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			instructions () const noexcept
			{
				return m_instructions;
			}

		private:

			std::string m_instructions;
	};
}
