/*
 * src/Console/MCP/ClientInstaller.hpp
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
#include <cstdint>
#include <filesystem>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions for usages. */
#include "Console/Deferral.hpp"
#include "Mutex.hpp"
#include "Thread.hpp"
#include "ThreadSafety.hpp"

namespace EmEn::Console::MCP
{
	/** @brief The MCP clients the engine registers its relay with (owner decision 2026-12-12). */
	enum class Client : uint8_t
	{
		ClaudeCode,
		ClaudeDesktop
	};

	/**
	 * @brief Returns the identifier of a client, as the console commands take it.
	 * @param client The client.
	 * @return const char * "claude-code" or "claude-desktop".
	 */
	[[nodiscard]]
	constexpr
	const char *
	to_cstring (Client client) noexcept
	{
		switch ( client )
		{
			case Client::ClaudeCode :
				return "claude-code";

			case Client::ClaudeDesktop :
				return "claude-desktop";
		}

		return "unknown";
	}

	/**
	 * @brief Returns the client an identifier names.
	 * @param identifier "claude-code" or "claude-desktop".
	 * @return std::optional< Client >
	 */
	[[nodiscard]]
	std::optional< Client > clientFrom (std::string_view identifier) noexcept;

	/** @brief What the installer does. */
	enum class ClientOperation : uint8_t
	{
		Install,
		Uninstall,
		Status
	};

	/**
	 * @brief Returns the name of an operation, as the outcome gives it.
	 * @param operation The operation.
	 * @return const char * "install", "uninstall" or "status".
	 */
	[[nodiscard]]
	constexpr
	const char *
	to_cstring (ClientOperation operation) noexcept
	{
		switch ( operation )
		{
			case ClientOperation::Install :
				return "install";

			case ClientOperation::Uninstall :
				return "uninstall";

			case ClientOperation::Status :
				return "status";
		}

		return "unknown";
	}

	/**
	 * @brief Everything an operation needs, gathered on the main thread before it starts.
	 */
	struct ClientInstallerContext final
	{
		/** @brief The relay beside the application's binary (emeraude-mcp-relay). */
		std::filesystem::path relay;
		/** @brief The discovery file of the instance that follows the settings (Controller::MCPDiscoveryFilename). */
		std::filesystem::path discoveryFile;
		/** @brief Claude Desktop's configuration file (claude_desktop_config.json). */
		std::filesystem::path claudeDesktopConfigFile;
		/** @brief Where Claude Code's installers put `claude`, tried in order when PATH has none: an application started
		 * from a desktop launcher often lacks ~/.local/bin in its PATH. */
		std::vector< std::filesystem::path > claudeKnownLocations;
		/** @brief The name the server is registered under: the application's MCP client name. */
		std::string name;
	};

	/**
	 * @brief Registers the engine's MCP relay with an MCP client, removes it, or reads whether it is there.
	 * @note Claude Code through its own CLI, never by editing its files (owner decision 2026-12-12):
	 * `claude mcp remove --scope user <name>` then `claude mcp add --scope user <name> -- <relay> <discovery file>
	 * --name <name>` (an install replaces the user-scope entry: the relay may have moved), `claude mcp get <name>` for
	 * the status. `claude` is searched in PATH, then in ClientInstallerContext::claudeKnownLocations. When it is in neither, or is an npm script on Windows (a .cmd that Base::runProcess() refuses),
	 * the result carries the command for the user to run; that command names `claude` by its full path when it was found
	 * only at a known location, and the Claude Code status names the binary that runs ("executable", empty when none).
	 * @note Claude Desktop through its configuration file: the entry `mcpServers.<name>` is merged in, the file before
	 * it kept as `claude_desktop_config.json.bak`, the new one written aside then renamed. A file that is not a JSON
	 * object is never touched; a missing Claude directory means Claude Desktop is not installed: refused, nothing is
	 * created. jsoncpp rewrites the file with sorted keys and its own indentation (the values are kept).
	 * @note One operation at a time, on a thread of its own (a `claude` run lasts seconds). start() and takeFinished()
	 * are MAIN THREAD ONLY; the destructor stops the operation (a running `claude` is killed) and joins it.
	 */
	class ClientInstaller final
	{
		public:

			/** @brief Class identifier, the log tag. */
			static constexpr auto ClassId{"MCPClientInstaller"};

			/** @brief The file name of the relay beside the application's binary (".exe" added on Windows). */
			static constexpr auto RelayName{"emeraude-mcp-relay"};

			/** @brief How long a command that starts an operation holds an MCP client's answer (Console::Deferral). */
			static constexpr auto DeferralWaitSeconds{60};

			/**
			 * @brief What an operation ends with.
			 */
			struct Finished final
			{
				/** @brief The command's deferral, to complete with the outcome. */
				Deferral deferral;
				/** @brief The outcome, JSON: {"operation", "client", "ok", "message", "command"?, "status": {client: …}}. */
				std::string outcome;
			};

			ClientInstaller () noexcept = default;

			ClientInstaller (const ClientInstaller & copy) noexcept = delete;
			ClientInstaller (ClientInstaller && copy) noexcept = delete;
			ClientInstaller & operator= (const ClientInstaller & copy) noexcept = delete;
			ClientInstaller & operator= (ClientInstaller && copy) noexcept = delete;

			/**
			 * @brief Stops the operation in flight and joins its thread.
			 */
			~ClientInstaller () = default;

			/**
			 * @brief Starts an operation.
			 * @note MAIN THREAD ONLY.
			 * @param operation What to do.
			 * @param client The client; nothing for a status of both.
			 * @param context The paths and the name.
			 * @param deferral The command's deferral, completed when the operation ends.
			 * @return bool False when an operation is already running, or when its thread could not start (nothing runs).
			 */
			[[nodiscard]]
			bool start (ClientOperation operation, std::optional< Client > client, ClientInstallerContext context, Deferral deferral) noexcept;

			/**
			 * @brief Returns the operation that ended since the last call, its thread joined.
			 * @note MAIN THREAD ONLY (Console::Controller::poll()).
			 * @return std::optional< Finished >
			 */
			[[nodiscard]]
			std::optional< Finished > takeFinished () noexcept;

			/**
			 * @brief Stops the operation in flight (a running `claude` is killed), joins its thread and drops its outcome.
			 * @note MAIN THREAD ONLY. The deferral is released without a completion: its caller gets the fallback.
			 */
			void stop () noexcept;

			/**
			 * @brief Returns whether an operation runs or waits for takeFinished().
			 * @note MAIN THREAD ONLY.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isBusy () const noexcept
			{
				return m_thread.joinable();
			}

			/**
			 * @brief Runs an operation to its end, on the calling thread.
			 * @note Blocking (seconds for Claude Code). Public for the operation's thread; a caller of its own must own
			 * a thread for it.
			 * @param operation What to do.
			 * @param client The client; nothing for a status of both.
			 * @param context The paths and the name.
			 * @param stopToken Ends a running `claude` at once (killed).
			 * @return Json::Value The outcome.
			 */
			[[nodiscard]]
			static Json::Value run (ClientOperation operation, std::optional< Client > client, const ClientInstallerContext & context, const std::stop_token & stopToken) noexcept;

			/**
			 * @brief Returns the command a user runs to register the relay with Claude Code by hand.
			 * @param context The paths and the name.
			 * @param program The word that runs Claude Code in a terminal: `claude` when it is in PATH or found nowhere,
			 * else its full path (quoted only when it holds a space or another shell character) — a terminal may lack the
			 * known location in its PATH too (owner decision 2026-12-12).
			 * @return std::string
			 */
			[[nodiscard]]
			static std::string claudeCodeCommand (const ClientInstallerContext & context, const std::string & program) noexcept;

			/**
			 * @brief Quotes one argument of a command a user copies into a terminal.
			 * @note A Windows path keeps its backslashes and only a quote is escaped; elsewhere a quote and a backslash are.
			 * @param text The argument.
			 * @return std::string
			 */
			[[nodiscard]]
			static std::string quotedArgument (const std::string & text) noexcept;

			/**
			 * @brief Returns a Claude Desktop configuration with the relay's entry merged in.
			 * @param content The file's content, empty for a file that does not exist.
			 * @param context The paths and the name.
			 * @param reason Set when nothing is returned.
			 * @return std::optional< std::string > The new content; nothing when the content is not a JSON object or its
			 * "mcpServers" is not an object.
			 */
			[[nodiscard]]
			static std::optional< std::string > withDesktopEntry (const std::string & content, const ClientInstallerContext & context, std::string & reason) noexcept;

			/**
			 * @brief Returns a Claude Desktop configuration without the relay's entry.
			 * @param content The file's content.
			 * @param context The paths and the name (the entry's name).
			 * @param reason Set when the content is refused; left empty when there is simply nothing to remove.
			 * @return std::optional< std::string > The new content; nothing when the content is not a JSON object (reason
			 * set) or holds no such entry (reason empty).
			 */
			[[nodiscard]]
			static std::optional< std::string > withoutDesktopEntry (const std::string & content, const ClientInstallerContext & context, std::string & reason) noexcept;

		private:

			/* NOTE: the outcome is written by the operation's thread and read by the main thread. */
			mutable Base::Mutex m_finishedMutex;
			std::optional< std::string > m_outcome EMEN_GUARDED_BY(m_finishedMutex);
			/** @brief The deferral of the running operation. Main thread only. */
			Deferral m_deferral;
			/* NOTE: declared LAST, destroyed FIRST: the stop and the join come before the state it writes is released. */
			Base::Thread m_thread;
	};
}
