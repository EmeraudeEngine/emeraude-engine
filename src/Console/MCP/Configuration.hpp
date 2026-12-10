/*
 * src/Console/MCP/Configuration.hpp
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
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace EmEn::Console::MCP
{
	/**
	 * @brief How an application built on the engine shapes its MCP server: the name clients register it under,
	 * its guidance for the model, its default parameters and which part of the engine it exposes.
	 * @note Given to Core's constructor, because the MCP server starts INSIDE that constructor: nothing the
	 * application does later (a setter, an overridden hook) could reach a client that connects at start-up.
	 * The server copies what it needs when it starts; it never changes afterwards.
	 * @note Built with chained setters:
	 * @code
	 * Console::MCP::Configuration{}
	 *     .setClientName("MyApp")
	 *     .setGuide(MyAppInstructions)
	 *     .setDefaultPort(17780)
	 *     .expose("Core.WindowService")
	 *     .expose("Core.RendererService.screenshot")
	 * @endcode
	 * @note The identity the server announces (`serverInfo`) needs nothing here: it is built from the
	 * Identification (application name and version) Core already receives.
	 */
	class Configuration final
	{
		public:

			/** @brief The longest instructions supplement accepted, in bytes (owner decision, 2026-11-28). */
			static constexpr size_t MaxInstructionsBytes{4096};

			/**
			 * @brief The longest full tool name a client accepts. Claude Code calls a tool `mcp__<client name>__<tool>`
			 * and refuses a name over 64 characters.
			 */
			static constexpr size_t ClientToolNameLimit{64};

			/** @brief The characters a client adds around the client name: `mcp__` and `__`. */
			static constexpr size_t ClientToolNameDecoration{7};

			/** @brief The longest client name accepted: it leaves at least 33 characters to the tool names. */
			static constexpr size_t MaxClientNameLength{24};

			/** @brief The root of the engine's console tree: the exposure list filters this tree only. */
			static constexpr std::string_view EngineTreeRoot{"Core"};

			/**
			 * @brief Constructs the default configuration: the name derived from the application's, no guide, the
			 * engine's default parameters, everything exposed.
			 */
			Configuration () noexcept = default;

			/**
			 * @brief Sets the name MCP clients register the application under (`claude mcp add <name> …`).
			 * @note The tool names are budgeted for it: ClientToolNameLimit − ClientToolNameDecoration − its length.
			 * Checked when the server starts: 1 to MaxClientNameLength characters of `A-Za-z0-9_-`, otherwise it is
			 * refused with an error and the name derived from the application's is used.
			 * @param name The name.
			 * @return Configuration &
			 */
			Configuration &
			setClientName (std::string_view name) noexcept
			{
				m_clientName = name;

				return *this;
			}

			/**
			 * @brief Sets the application's guidance for the model, announced after the engine's instructions.
			 * @note The text is the APPLICATION's: its domain, its units, which of its tools to call first. Checked
			 * when the server starts: longer than MaxInstructionsBytes, it is refused as a whole (an error is traced
			 * and the engine's instructions are announced alone); an invalid UTF-8 sequence is replaced with U+FFFD.
			 * @warning A client may cut the announced instructions (MCP::ClientInstructionsBudget): put what matters first.
			 * @param instructions The text, UTF-8. It is copied.
			 * @return Configuration &
			 */
			Configuration &
			setGuide (std::string_view instructions) noexcept
			{
				m_guide = instructions;

				return *this;
			}

			/**
			 * @brief Sets whether the server starts when the settings do not say (the `Core/MCP/Enabled` default).
			 * @note A default only: the value written in the settings file wins.
			 * @param enabled The state.
			 * @return Configuration &
			 */
			Configuration &
			setEnabledByDefault (bool enabled) noexcept
			{
				m_enabledByDefault = enabled;

				return *this;
			}

			/**
			 * @brief Sets the port used when the settings do not say (the `Core/MCP/Port` default).
			 * @note A default only: the value written in the settings file wins.
			 * @param port The TCP port.
			 * @return Configuration &
			 */
			Configuration &
			setDefaultPort (uint16_t port) noexcept
			{
				m_defaultPort = port;

				return *this;
			}

			/**
			 * @brief Exposes a part of the engine's console tree as tools: a whole branch (`Core.WindowService`) or a
			 * single command (`Core.RendererService.screenshot`), written as the console shows it.
			 * @note Without any call, the whole engine is exposed. After one, only what is listed is: the list is an
			 * allowlist, so an engine service added later stays hidden until the application lists it. The
			 * application's own console objects are always exposed. A hidden command remains a console command.
			 * @param consolePath The dotted console path, starting with EngineTreeRoot.
			 * @return Configuration &
			 */
			Configuration &
			expose (std::string_view consolePath) noexcept
			{
				m_exposedPaths.emplace_back(consolePath);

				return *this;
			}

			/**
			 * @brief Returns the client name as given (empty when none was given, not validated yet).
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			clientName () const noexcept
			{
				return m_clientName;
			}

			/**
			 * @brief Returns the guide as given (not validated yet).
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			guide () const noexcept
			{
				return m_guide;
			}

			/**
			 * @brief Returns the application's default for `Core/MCP/Enabled`, if it gave one.
			 * @return std::optional< bool >
			 */
			[[nodiscard]]
			std::optional< bool >
			enabledByDefault () const noexcept
			{
				return m_enabledByDefault;
			}

			/**
			 * @brief Returns the application's default for `Core/MCP/Port`, if it gave one.
			 * @return std::optional< uint16_t >
			 */
			[[nodiscard]]
			std::optional< uint16_t >
			defaultPort () const noexcept
			{
				return m_defaultPort;
			}

			/**
			 * @brief Returns the exposure list as given (empty = the whole engine).
			 * @return const std::vector< std::string > &
			 */
			[[nodiscard]]
			const std::vector< std::string > &
			exposedPaths () const noexcept
			{
				return m_exposedPaths;
			}

			/**
			 * @brief Returns whether a console path is exposed: outside the engine's tree, always; inside it, when the
			 * list is empty or when the path is a listed one or lies under one.
			 * @param consolePath The dotted console path of a command.
			 * @return bool
			 */
			[[nodiscard]]
			bool isExposed (std::string_view consolePath) const noexcept;

			/**
			 * @brief Returns whether a listed path covers a console path: the same path, or the path lies under it.
			 * @param listedPath A path of the exposure list.
			 * @param consolePath The dotted console path of a command.
			 * @return bool
			 */
			[[nodiscard]]
			static bool covers (std::string_view listedPath, std::string_view consolePath) noexcept;

			/**
			 * @brief Returns whether a client name is valid: 1 to MaxClientNameLength characters of `A-Za-z0-9_-`.
			 * @param name The name.
			 * @return bool
			 */
			[[nodiscard]]
			static bool isValidClientName (std::string_view name) noexcept;

			/**
			 * @brief Returns a valid client name made from an application name: every character outside
			 * `A-Za-z0-9_-` dropped, cut to MaxClientNameLength; "emeraude" when nothing is left.
			 * @param applicationName The application name.
			 * @return std::string
			 */
			[[nodiscard]]
			static std::string clientNameFrom (std::string_view applicationName) noexcept;

			/**
			 * @brief Returns the longest tool name a client registering the server under this name accepts.
			 * @param clientName A valid client name.
			 * @return size_t
			 */
			[[nodiscard]]
			static constexpr
			size_t
			maxToolNameLength (std::string_view clientName) noexcept
			{
				return ClientToolNameLimit - ClientToolNameDecoration - clientName.size();
			}

		private:

			std::string m_clientName;
			std::string m_guide;
			std::optional< bool > m_enabledByDefault;
			std::optional< uint16_t > m_defaultPort;
			std::vector< std::string > m_exposedPaths;
	};
}
