/*
 * src/Console/MCP/ClientInstaller.cpp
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

#include "ClientInstaller.hpp"

/* Project configuration. */
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <initializer_list>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "FastJSON.hpp"
#include "IO/IO.hpp"
#include "Process.hpp"

namespace EmEn::Console::MCP
{
	using namespace Base;

	namespace
	{
		/** @brief The longest a `claude` run may last (Node starts, `get` checks the server's health). */
		constexpr std::chrono::milliseconds ClaudeTimeout{60000};

		/** @brief The largest Claude Desktop configuration read. */
		constexpr std::uintmax_t MaxDesktopConfigBytes{std::uintmax_t{4} * 1024 * 1024};

		/** @brief The CLI's output quoted back to the user, at most. */
		constexpr std::size_t QuotedOutputBytes{600};

		/**
		 * @brief Returns the start of a program's output, for a message.
		 * @param output The output.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		quoted (const std::string & output) noexcept
		{
			auto text = output.size() > QuotedOutputBytes ? output.substr(0, QuotedOutputBytes) + "…" : output;

			while ( !text.empty() && ( text.back() == '\n' || text.back() == '\r' || text.back() == ' ' ) )
			{
				text.pop_back();
			}

			return text;
		}

		/**
		 * @brief Returns the value of a "Key: value" line of `claude mcp get`, empty when absent.
		 * @param output The output.
		 * @param key The key, with its colon ("Scope:").
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		lineValue (const std::string & output, std::string_view key) noexcept
		{
			const auto keyPosition = output.find(key);

			if ( keyPosition == std::string::npos )
			{
				return {};
			}

			const auto start = output.find_first_not_of(' ', keyPosition + key.size());
			const auto end = output.find_first_of("\r\n", keyPosition);

			if ( start == std::string::npos || ( end != std::string::npos && start >= end ) )
			{
				return {};
			}

			return output.substr(start, end == std::string::npos ? std::string::npos : end - start);
		}

		/**
		 * @brief The Claude Code CLI, when it can be run.
		 */
		struct ClaudeCLI final
		{
			std::optional< std::filesystem::path > executable;
			/** @brief The word that runs it in a user's terminal: `claude`, or its full path when PATH did not give it. */
			std::string program{"claude"};
			/** @brief Why it cannot be run, empty when it can. */
			std::string unavailable;
		};

		/**
		 * @brief Writes a program's path as the first word of a command a user copies into a terminal.
		 * @note Bare when it holds only path characters: a quoted first word is a string, not a command, for PowerShell
		 * (it needs `& "…"`, which cmd.exe reads as a separator). Quoted otherwise (a space): right for cmd.exe and the
		 * POSIX shells.
		 * @param path The program's path.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		programWord (const std::string & path) noexcept
		{
			const auto plain = std::all_of(path.cbegin(), path.cend(), [] (char character) {
				return ( character >= 'a' && character <= 'z' ) || ( character >= 'A' && character <= 'Z' ) || ( character >= '0' && character <= '9' ) ||
					character == '/' || character == '\\' || character == ':' || character == '.' || character == '_' || character == '-' || character == '+';
			});

			return plain && !path.empty() ? path : ClientInstaller::quotedArgument(path);
		}

		/**
		 * @brief Looks for the `claude` command: in PATH, then in the installers' known locations.
		 * @param context The known locations.
		 * @return ClaudeCLI
		 */
		[[nodiscard]]
		ClaudeCLI
		findClaude (const ClientInstallerContext & context) noexcept
		{
			ClaudeCLI cli;
			cli.executable = findExecutable("claude");

			/* NOTE: a path is returned only when it names a runnable file (findExecutable()'s path form). */
			for ( const auto & location : context.claudeKnownLocations )
			{
				if ( cli.executable.has_value() )
				{
					break;
				}

				if ( !location.empty() )
				{
					cli.executable = findExecutable(IO::toU8String(location));

					if ( cli.executable.has_value() )
					{
						cli.program = programWord(IO::toU8String(*cli.executable));
					}
				}
			}

			if ( !cli.executable.has_value() )
			{
				cli.unavailable = "Claude Code's command 'claude' is neither in PATH nor in its installers' usual places: run the command below in a terminal.";

				return cli;
			}

			if constexpr ( IsWindows )
			{
				/* NOTE: npm installs claude.cmd, which runs only through cmd.exe: runProcess() refuses it (owner decision
				 * 2026-12-12, "BatBadBut"). The native installer's claude.exe runs. */
				auto extension = IO::toU8String(cli.executable->extension());

				for ( auto & character : extension )
				{
					character = character >= 'A' && character <= 'Z' ? static_cast< char >(character - 'A' + 'a') : character;
				}

				if ( extension == ".cmd" || extension == ".bat" )
				{
					cli.unavailable = "Claude Code is installed as a script (" + IO::toU8String(cli.executable->filename()) + "), which the engine does not run: run the command below in a terminal.";
					cli.executable.reset();
				}
			}

			return cli;
		}

		/**
		 * @brief Runs `claude` with arguments.
		 * @param claude The executable.
		 * @param arguments The arguments.
		 * @param stopToken The stop.
		 * @return ProcessResult
		 */
		[[nodiscard]]
		ProcessResult
		runClaude (const std::filesystem::path & claude, std::vector< std::string > arguments, const std::stop_token & stopToken) noexcept
		{
			ProcessOptions options;
			options.executable = claude;
			options.arguments = std::move(arguments);
			options.timeout = ClaudeTimeout;

			return runProcess(options, stopToken);
		}

		/**
		 * @brief Returns the status of the relay's registration with Claude Code.
		 * @param context The paths and the name.
		 * @param stopToken The stop.
		 * @return Json::Value {"available", "registered", "current", "scope", "message", "command", "executable"}.
		 */
		[[nodiscard]]
		Json::Value
		claudeCodeStatus (const ClientInstallerContext & context, const std::stop_token & stopToken) noexcept
		{
			const auto cli = findClaude(context);

			Json::Value status{Json::objectValue};
			status["command"] = ClientInstaller::claudeCodeCommand(context, cli.program);
			status["executable"] = cli.executable.has_value() ? IO::toU8String(*cli.executable) : std::string{};
			status["registered"] = false;
			status["current"] = false;

			if ( !cli.executable.has_value() )
			{
				status["available"] = false;
				status["message"] = cli.unavailable;

				return status;
			}

			status["available"] = true;

			const auto result = runClaude(*cli.executable, {"mcp", "get", context.name}, stopToken);

			if ( result.outcome != ProcessOutcome::Exited )
			{
				status["message"] = std::string{"'claude mcp get' did not run to its end ("} + to_cstring(result.outcome) + ").";

				return status;
			}

			if ( result.exitCode != 0 )
			{
				status["message"] = "Not registered with Claude Code.";

				return status;
			}

			/* NOTE: `claude mcp get` prints "Command: <program>" and "Args: <arguments joined by spaces>" (Claude Code 2.1). */
			const auto current = lineValue(result.output, "Command:") == IO::toU8String(context.relay) &&
				lineValue(result.output, "Args:").find(IO::toU8String(context.discoveryFile)) != std::string::npos;

			status["registered"] = true;
			status["current"] = current;
			status["scope"] = lineValue(result.output, "Scope:");
			status["message"] = current ?
				"Registered with Claude Code." :
				"Registered with Claude Code, but not to this application's relay (another copy, or an older entry): install again to replace it.";

			return status;
		}

		/**
		 * @brief Registers the relay with Claude Code, or removes it.
		 * @param install True to register, false to remove.
		 * @param context The paths and the name.
		 * @param outcome Receives "ok", "message" and, when the user must act, "command".
		 * @param stopToken The stop.
		 */
		void
		changeClaudeCode (bool install, const ClientInstallerContext & context, Json::Value & outcome, const std::stop_token & stopToken) noexcept
		{
			const auto cli = findClaude(context);

			if ( !cli.executable.has_value() )
			{
				outcome["ok"] = false;
				outcome["message"] = cli.unavailable;
				outcome["command"] = install ? ClientInstaller::claudeCodeCommand(context, cli.program) : cli.program + " mcp remove --scope user " + context.name;

				return;
			}

			/* NOTE: an install replaces the user-scope entry (owner decision 2026-12-12): its absence is not an error. */
			const auto removed = runClaude(*cli.executable, {"mcp", "remove", "--scope", "user", context.name}, stopToken);

			if ( removed.outcome != ProcessOutcome::Exited )
			{
				outcome["ok"] = false;
				outcome["message"] = std::string{"'claude mcp remove' did not run to its end ("} + to_cstring(removed.outcome) + ").";

				return;
			}

			if ( !install )
			{
				outcome["ok"] = removed.exitCode == 0;
				outcome["message"] = removed.exitCode == 0 ?
					"Removed from Claude Code (user scope)." :
					"Claude Code did not remove it: " + quoted(removed.output);

				return;
			}

			if ( stopToken.stop_requested() )
			{
				outcome["ok"] = false;
				outcome["message"] = "Stopped.";

				return;
			}

			const auto added = runClaude(*cli.executable, {
				"mcp", "add", "--scope", "user", context.name, "--",
				IO::toU8String(context.relay), IO::toU8String(context.discoveryFile), "--name", context.name
			}, stopToken);

			if ( added.outcome != ProcessOutcome::Exited || added.exitCode != 0 )
			{
				outcome["ok"] = false;
				outcome["message"] = added.outcome != ProcessOutcome::Exited ?
					std::string{"'claude mcp add' did not run to its end ("} + to_cstring(added.outcome) + ")." :
					"Claude Code refused the registration: " + quoted(added.output);
				outcome["command"] = ClientInstaller::claudeCodeCommand(context, cli.program);

				return;
			}

			outcome["ok"] = true;
			outcome["message"] = "Registered with Claude Code (user scope): it is available in every new Claude Code session (or after /mcp in a running one).";
		}

		/**
		 * @brief Reads Claude Desktop's configuration file.
		 * @param filepath The file.
		 * @param reason Set when the file exists and cannot be read.
		 * @return std::optional< std::string > The content, empty when the file does not exist; nothing when it cannot be
		 * read.
		 */
		[[nodiscard]]
		std::optional< std::string >
		readDesktopConfig (const std::filesystem::path & filepath, std::string & reason) noexcept
		{
			if ( !IO::fileExists(filepath) )
			{
				return std::string{};
			}

			std::error_code ec;
			const auto bytes = std::filesystem::file_size(filepath, ec);

			if ( ec || bytes > MaxDesktopConfigBytes )
			{
				reason = "Claude Desktop's configuration file cannot be sized or is larger than 4 MiB: not touched.";

				return std::nullopt;
			}

			std::string content;

			if ( !IO::fileGetContents(filepath, content) )
			{
				reason = "Claude Desktop's configuration file cannot be read: not touched.";

				return std::nullopt;
			}

			return content;
		}

		/**
		 * @brief Returns the status of the relay's entry in Claude Desktop's configuration.
		 * @param context The paths and the name.
		 * @return Json::Value {"available", "registered", "current", "message", "file"}.
		 */
		[[nodiscard]]
		Json::Value
		claudeDesktopStatus (const ClientInstallerContext & context) noexcept
		{
			Json::Value status{Json::objectValue};
			status["file"] = IO::toU8String(context.claudeDesktopConfigFile);
			status["registered"] = false;
			status["current"] = false;

			if ( !IO::directoryExists(context.claudeDesktopConfigFile.parent_path()) )
			{
				status["available"] = false;
				status["message"] = "Claude Desktop is not installed on this machine (no " + IO::toU8String(context.claudeDesktopConfigFile.parent_path()) + ").";

				return status;
			}

			status["available"] = true;

			std::string reason;
			const auto read = readDesktopConfig(context.claudeDesktopConfigFile, reason);

			if ( !read.has_value() )
			{
				status["message"] = reason;

				return status;
			}

			const auto & content = *read;
			const auto root = content.empty() ? std::optional< Json::Value >{Json::Value{Json::objectValue}} : FastJSON::getRootFromString(content, 64, true);

			if ( !root.has_value() || !root->isObject() )
			{
				status["message"] = "Claude Desktop's configuration file is not a JSON object.";

				return status;
			}

			const auto & servers = root->isMember("mcpServers") ? (*root)["mcpServers"] : Json::Value{Json::nullValue};

			if ( !servers.isObject() || !servers.isMember(context.name) || !servers[context.name].isObject() )
			{
				status["message"] = "Not registered with Claude Desktop.";

				return status;
			}

			const auto command = FastJSON::getValue< std::string >(servers[context.name], "command");
			const auto current = command.has_value() && *command == IO::toU8String(context.relay);

			status["registered"] = true;
			status["current"] = current;
			status["message"] = current ?
				"Registered with Claude Desktop (quit and restart Claude Desktop after a change)." :
				"Registered with Claude Desktop, but not to this application's relay: install again to replace it.";

			return status;
		}

		/**
		 * @brief Writes Claude Desktop's configuration file, the former one kept as ".bak".
		 * @param filepath The file.
		 * @param content The new content.
		 * @param reason Set on a failure.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		writeDesktopConfig (const std::filesystem::path & filepath, const std::string & content, std::string & reason) noexcept
		{
			if ( IO::fileExists(filepath) )
			{
				auto backup = filepath;
				backup += ".bak";

				std::error_code ec;
				std::filesystem::copy_file(filepath, backup, std::filesystem::copy_options::overwrite_existing, ec);

				if ( ec )
				{
					reason = "The copy of Claude Desktop's configuration (" + IO::toU8String(backup) + ") could not be written (" + IO::systemErrorText(ec) + "): nothing changed.";

					return false;
				}
			}

			if ( !IO::filePutContentsAside(filepath, content) )
			{
				reason = "Claude Desktop's configuration file could not be written: it is unchanged.";

				return false;
			}

			return true;
		}

		/**
		 * @brief Merges the relay's entry into Claude Desktop's configuration, or removes it.
		 * @param install True to merge, false to remove.
		 * @param context The paths and the name.
		 * @param outcome Receives "ok" and "message".
		 */
		void
		changeClaudeDesktop (bool install, const ClientInstallerContext & context, Json::Value & outcome) noexcept
		{
			const auto & filepath = context.claudeDesktopConfigFile;

			if ( !IO::directoryExists(filepath.parent_path()) )
			{
				outcome["ok"] = false;
				outcome["message"] = "Claude Desktop is not installed on this machine (no " + IO::toU8String(filepath.parent_path()) + "): nothing was created.";

				return;
			}

			std::string reason;
			const auto read = readDesktopConfig(filepath, reason);

			if ( !read.has_value() )
			{
				outcome["ok"] = false;
				outcome["message"] = reason;

				return;
			}

			const auto & content = *read;

			if ( !install && content.empty() )
			{
				outcome["ok"] = true;
				outcome["message"] = "Not registered with Claude Desktop: nothing to remove.";

				return;
			}

			const auto changed = install ?
				ClientInstaller::withDesktopEntry(content, context, reason) :
				ClientInstaller::withoutDesktopEntry(content, context, reason);

			if ( !changed.has_value() )
			{
				outcome["ok"] = reason.empty();
				outcome["message"] = reason.empty() ? std::string{"Not registered with Claude Desktop: nothing to remove."} : reason;

				return;
			}

			if ( !writeDesktopConfig(filepath, *changed, reason) )
			{
				outcome["ok"] = false;
				outcome["message"] = reason;

				return;
			}

			outcome["ok"] = true;
			outcome["message"] = install ?
				"Registered with Claude Desktop: quit and restart Claude Desktop to see it." :
				"Removed from Claude Desktop: quit and restart Claude Desktop.";
		}

		/**
		 * @brief Writes a JSON document for a human: tab indentation, a final line feed.
		 * @param root The document.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		styled (const Json::Value & root) noexcept
		{
			Json::StreamWriterBuilder builder{};
			builder["indentation"] = "\t";
			builder["emitUTF8"] = true;

			auto text = Json::writeString(builder, root);
			text.push_back('\n');

			return text;
		}

		/**
		 * @brief Returns the status of one client.
		 * @param client The client.
		 * @param context The paths and the name.
		 * @param stopToken The stop.
		 * @return Json::Value
		 */
		[[nodiscard]]
		Json::Value
		statusOf (Client client, const ClientInstallerContext & context, const std::stop_token & stopToken) noexcept
		{
			switch ( client )
			{
				case Client::ClaudeCode :
					return claudeCodeStatus(context, stopToken);

				case Client::ClaudeDesktop :
					return claudeDesktopStatus(context);
			}

			return Json::Value{Json::objectValue};
		}
	}

	std::optional< Client >
	clientFrom (std::string_view identifier) noexcept
	{
		for ( const auto client : {Client::ClaudeCode, Client::ClaudeDesktop} )
		{
			if ( identifier == to_cstring(client) )
			{
				return client;
			}
		}

		return std::nullopt;
	}

	bool
	ClientInstaller::start (ClientOperation operation, std::optional< Client > client, ClientInstallerContext context, Deferral deferral) noexcept
	{
		if ( m_thread.joinable() )
		{
			return false;
		}

		{
			const MutexLock lock{m_finishedMutex};

			m_outcome.reset();
		}

		m_deferral = std::move(deferral);

		/* NOTE: 'this' is safe: this object owns the thread, and its destructor stops and joins it (declared last). */
		const auto started = m_thread.start([this, operation, client, movedContext = std::move(context)] (const std::stop_token & stopToken) {
			auto outcome = FastJSON::stringify(run(operation, client, movedContext, stopToken));

			const MutexLock lock{m_finishedMutex};

			m_outcome = std::move(outcome);
		});

		if ( !started )
		{
			m_deferral = Deferral{};

			return false;
		}

		return true;
	}

	void
	ClientInstaller::stop () noexcept
	{
		static_cast< void >(m_thread.requestStop());
		m_thread.join();

		{
			const MutexLock lock{m_finishedMutex};

			m_outcome.reset();
		}

		m_deferral = Deferral{};
	}

	std::optional< ClientInstaller::Finished >
	ClientInstaller::takeFinished () noexcept
	{
		if ( !m_thread.joinable() )
		{
			return std::nullopt;
		}

		std::optional< std::string > outcome;

		{
			const MutexLock lock{m_finishedMutex};

			outcome = std::exchange(m_outcome, std::nullopt);
		}

		if ( !outcome.has_value() )
		{
			return std::nullopt;
		}

		/* NOTE: the outcome is the thread's last act: the join returns at once. */
		m_thread.join();

		return Finished{.deferral = std::exchange(m_deferral, Deferral{}), .outcome = std::move(*outcome)};
	}

	Json::Value
	ClientInstaller::run (ClientOperation operation, std::optional< Client > client, const ClientInstallerContext & context, const std::stop_token & stopToken) noexcept
	{
		Json::Value outcome{Json::objectValue};
		outcome["operation"] = to_cstring(operation);
		outcome["client"] = client.has_value() ? to_cstring(*client) : "all";
		outcome["name"] = context.name;
		outcome["status"] = Json::Value{Json::objectValue};

		if ( operation == ClientOperation::Status || !client.has_value() )
		{
			for ( const auto each : {Client::ClaudeCode, Client::ClaudeDesktop} )
			{
				if ( !client.has_value() || *client == each )
				{
					outcome["status"][to_cstring(each)] = statusOf(each, context, stopToken);
				}
			}

			outcome["ok"] = true;

			return outcome;
		}

		if ( operation == ClientOperation::Install && !IO::fileExists(context.relay) )
		{
			outcome["ok"] = false;
			outcome["message"] = "The MCP relay is not beside the application (" + IO::toU8String(context.relay) + "): this build did not ship it.";

			return outcome;
		}

		const auto install = operation == ClientOperation::Install;

		switch ( *client )
		{
			case Client::ClaudeCode :
				changeClaudeCode(install, context, outcome, stopToken);
				break;

			case Client::ClaudeDesktop :
				changeClaudeDesktop(install, context, outcome);
				break;
		}

		if ( !stopToken.stop_requested() )
		{
			outcome["status"][to_cstring(*client)] = statusOf(*client, context, stopToken);
		}

		return outcome;
	}

	std::string
	ClientInstaller::quotedArgument (const std::string & text) noexcept
	{
		std::string quotedText{"\""};

		for ( const auto character : text )
		{
			if ( character == '"' || character == '\\' )
			{
				if constexpr ( IsWindows )
				{
					/* NOTE: a Windows path keeps its backslashes: only a quote is escaped. */
					if ( character == '\\' )
					{
						quotedText.push_back(character);

						continue;
					}
				}

				quotedText.push_back('\\');
			}

			quotedText.push_back(character);
		}

		quotedText.push_back('"');

		return quotedText;
	}

	std::string
	ClientInstaller::claudeCodeCommand (const ClientInstallerContext & context, const std::string & program) noexcept
	{
		return program + " mcp add --scope user " + context.name + " -- " + quotedArgument(IO::toU8String(context.relay)) + ' ' + quotedArgument(IO::toU8String(context.discoveryFile)) + " --name " + context.name;
	}

	std::optional< std::string >
	ClientInstaller::withDesktopEntry (const std::string & content, const ClientInstallerContext & context, std::string & reason) noexcept
	{
		auto root = content.empty() ? std::optional< Json::Value >{Json::Value{Json::objectValue}} : FastJSON::getRootFromString(content, 64, true);

		if ( !root.has_value() || !root->isObject() )
		{
			reason = "Claude Desktop's configuration file is not a JSON object: not touched.";

			return std::nullopt;
		}

		if ( root->isMember("mcpServers") && !(*root)["mcpServers"].isObject() )
		{
			reason = "The \"mcpServers\" of Claude Desktop's configuration is not an object: not touched.";

			return std::nullopt;
		}

		Json::Value entry{Json::objectValue};
		entry["command"] = IO::toU8String(context.relay);
		entry["args"] = Json::Value{Json::arrayValue};
		entry["args"].append(IO::toU8String(context.discoveryFile));
		entry["args"].append("--name");
		entry["args"].append(context.name);

		(*root)["mcpServers"][context.name] = std::move(entry);

		return styled(*root);
	}

	std::optional< std::string >
	ClientInstaller::withoutDesktopEntry (const std::string & content, const ClientInstallerContext & context, std::string & reason) noexcept
	{
		reason.clear();

		auto root = FastJSON::getRootFromString(content, 64, true);

		if ( !root.has_value() || !root->isObject() )
		{
			reason = "Claude Desktop's configuration file is not a JSON object: not touched.";

			return std::nullopt;
		}

		if ( !root->isMember("mcpServers") || !(*root)["mcpServers"].isObject() || !(*root)["mcpServers"].isMember(context.name) )
		{
			/* Nothing to remove: no reason. */
			return std::nullopt;
		}

		(*root)["mcpServers"].removeMember(context.name);

		return styled(*root);
	}
}
