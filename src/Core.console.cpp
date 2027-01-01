/*
 * src/Core.console.cpp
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

#include "Core.hpp"

/* STL inclusions. */
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "Console/CommandResult.hpp"
#include "Console/Controller.hpp"
#include "Console/MCP/ClientInstaller.hpp"
#include "Console/Output.hpp"
#include "Console/Parameter.hpp"
#include "Console/Types.hpp"
#include "CoreTypes.hpp"
#include "FastJSON.hpp"
#include "IO/IO.hpp"
#include "Logging/Severity.hpp"

namespace EmEn
{
	using namespace Base;

	void
	Core::onRegisterToConsole () noexcept
	{
		this->bindCommand("remoteConsoleStatus", "Returns the remote console state as JSON (running, endpoint), the MCP endpoint and the path of its discovery file (null when the MCP server is off).", [this] () {
			Json::Value state{Json::objectValue};
			state["running"] = m_consoleController.isRemoteListenerRunning();

			if ( m_consoleController.isRemoteListenerRunning() )
			{
				state["endpoint"] = m_consoleController.remoteListenerEndpoint();
			}

			const auto MCPEndpoint = m_consoleController.MCPEndpoint();
			state["mcp"] = MCPEndpoint.empty() ? Json::Value{Json::nullValue} : Json::Value{MCPEndpoint};

			/* NOTE: the file's path only, never the token it holds. */
			const auto & discoveryFile = m_consoleController.MCPDiscoveryFile();
			state["mcpDiscoveryFile"] = discoveryFile.empty() ? Json::Value{Json::nullValue} : Json::Value{IO::toU8String(discoveryFile)};

			return Console::CommandResult::json(FastJSON::stringify(state));
		}, Console::CommandHint::ReadOnly);

		/* NOTE: console only: an MCP client would cut its own connection, and a client must not open the door itself. */
		this->bindCommand("setMCPEnabled", "Starts or stops the MCP server on the next cycle and saves Core/MCP/Enabled; a start writes the discovery file with a new token.",
			{
				{"enabled", "true to start the MCP server, false to stop it."}
			},
			[this] (bool enabled) {
				m_consoleController.setMCPEnabled(enabled);

				return Console::CommandResult::success(enabled ?
					"The MCP server starts on the next cycle; remoteConsoleStatus() then gives its endpoint and discovery file." :
					"The MCP server stops on the next cycle; its clients are disconnected and the discovery file is removed.");
			}, Console::CommandHint::None, Console::CommandExposure::ConsoleOnly);

		/* NOTE: console only, like setMCPEnabled(): registering a client opens the door, and an MCP client calling the status
		 * would have `claude mcp get` start a second connection to this very server in the middle of its call. */
		this->bindCommand("installMCPClient", "Registers this application's MCP relay with an MCP client (claude-code: through `claude mcp add --scope user`; claude-desktop: its configuration file, the former one kept as .bak) and starts the MCP server. The outcome comes when the operation ends (seconds).",
			{
				{"client", "claude-code or claude-desktop."}
			},
			[this] (const std::string & client) {
				const auto parsed = Console::MCP::clientFrom(client);

				if ( !parsed.has_value() )
				{
					return Console::CommandResult::error("Unknown MCP client '" + client + "': claude-code or claude-desktop.");
				}

				return m_consoleController.startMCPClientOperation(Console::MCP::ClientOperation::Install, parsed);
			}, Console::CommandHint::None, Console::CommandExposure::ConsoleOnly);

		this->bindCommand("uninstallMCPClient", "Removes this application's MCP relay from an MCP client (the MCP server keeps running). The outcome comes when the operation ends.",
			{
				{"client", "claude-code or claude-desktop."}
			},
			[this] (const std::string & client) {
				const auto parsed = Console::MCP::clientFrom(client);

				if ( !parsed.has_value() )
				{
					return Console::CommandResult::error("Unknown MCP client '" + client + "': claude-code or claude-desktop.");
				}

				return m_consoleController.startMCPClientOperation(Console::MCP::ClientOperation::Uninstall, parsed);
			}, Console::CommandHint::None, Console::CommandExposure::ConsoleOnly);

		this->bindCommand("mcpClientStatus", "Returns, as JSON, whether this application's MCP relay is registered with Claude Code and Claude Desktop (seconds: runs `claude mcp get`).", [this] () {
			return m_consoleController.startMCPClientOperation(Console::MCP::ClientOperation::Status, std::nullopt);
		}, Console::CommandHint::ReadOnly, Console::CommandExposure::ConsoleOnly);

		/* NOTE: a console caller gets only the fallback of the three commands above (their result is deferred): this is
		 * how it reads the outcome once the operation ended. Console only like them (owner decision 2026-12-12). */
		this->bindCommand("lastMCPClientOutcome", "Returns, as JSON, the outcome of the last MCP client operation that ended (installMCPClient, uninstallMCPClient, mcpClientStatus), at once; nothing is run.", [this] () {
			const auto & outcome = m_consoleController.lastMCPClientOutcome();

			if ( outcome.empty() )
			{
				return Console::CommandResult::info("No MCP client operation has ended yet.");
			}

			return Console::CommandResult::json(outcome);
		}, Console::CommandHint::ReadOnly, Console::CommandExposure::ConsoleOnly);

		this->bindCommand("restartRemoteConsole", "Moves the remote console to another endpoint on the next cycle (this connection is closed).",
			{
				{"endpoint", "A port (1-65535), address:port or [ipv6]:port."}
			},
			[this] (const std::string & endpoint) {
				std::string address;
				uint16_t port = 0;

				if ( !Console::Controller::parseEndpoint(endpoint, m_consoleController.defaultRemoteListenerAddress(), address, port) )
				{
					return Console::CommandResult::error("Invalid endpoint. Expected a port (1-65535), address:port or [ipv6]:port.");
				}

				m_consoleController.requestRemoteListenerRestart(address, port);

				return Console::CommandResult::success("The remote console will move to " + address + ':' + std::to_string(port) + " on the next cycle; this connection closes. Reconnect there.");
			});

		this->bindCommand("toggleRecording", "Toggles the RushMaker audio/video recording (same as Shift+Ctrl+F12).", [this] () {
			/* RushMaker toggle (same as Shift+Ctrl+F12), for AI-driven capture sessions. */
			if ( this->rushRecording() )
			{
				this->stopAudioVideoRecording();

				return Console::CommandResult::success("Recording stopped (encoding finishes in background).");
			}

			if ( !this->startAudioVideoRecording() )
			{
				return Console::CommandResult::error("Unable to start the recording !");
			}

			return Console::CommandResult::success("Recording started.");
		});

		this->bindCommand("togglePhysicalSimulation", "Toggles the physical simulation (collisions, boundaries, ground response) of the active scene.", [this] () {
			/* Debug affordance: isolates a rendering or logic defect from a physics one without
			 * a rebuild. Not a pause — entities keep moving, only the collision resolution stops. */
			const auto state = !this->physicalSimulationEnabled();

			this->enablePhysicalSimulation(state);

			return Console::CommandResult::success(state ? "Physical simulation ENABLED." : "Physical simulation DISABLED (entities move, nothing collides).");
		});

		this->bindCommand("openFiles", "Opens files as if they were dropped onto the window (viewers, audio, JSON stores or scene), and answers what became of each one. A running demo scene is never disturbed.",
			{
				{"filepaths", "Absolute paths of the files to open; quote a path that contains a comma or a parenthesis."}
			},
			[this] (const std::vector< std::string > & paths) {
				/* NOTE: Exercises the whole dropped-files pipeline without a real drag and drop,
				 * which cannot be produced from the remote console. */
				if ( paths.empty() )
				{
					return Console::CommandResult::error("openFiles(): give at least one file path.");
				}

				/* NOTE: Bounded (owner ruling 2026-10-01): every file loads synchronously on the main thread. */
				constexpr size_t MaxFileCount{64};

				if ( paths.size() > MaxFileCount )
				{
					return Console::CommandResult::error("openFiles(): at most " + std::to_string(MaxFileCount) + " files per call.");
				}

				Console::Outputs outputs;
				std::vector< std::filesystem::path > filepaths;
				filepaths.reserve(paths.size());

				for ( const auto & path : paths )
				{
					auto filepath = IO::u8path(path);

					/* NOTE: Absolute paths only, as the help says (owner ruling 2026-10-01): a relative one resolved against
					 * the working directory of the process. */
					if ( !filepath.is_absolute() )
					{
						outputs.emplace_back(Severity::Warning, "The path '" + path + "' is not absolute! Skipping ...");

						continue;
					}

					if ( !IO::fileExists(filepath) )
					{
						/* NOTE: IO::fileExists() is false for a missing path AND for an existing one that is not a regular file
						 * (a directory, a FIFO): the message says both (macOS peer, 2026-10-18). */
						outputs.emplace_back(Severity::Warning, "The file '" + path + "' does not exist or is not a regular file! Skipping ...");

						continue;
					}

					filepaths.emplace_back(std::move(filepath));
				}

				if ( filepaths.empty() )
				{
					outputs.emplace_back(Severity::Error, "No usable file to open !");

					return Console::CommandResult::fromOutputs(std::move(outputs), false);
				}

				const auto fileCount = filepaths.size();

				/* NOTE: The reply said "submitted" with a success even when no file could be opened, then "taken" for a
				 * file a viewer had ignored because a scene was running, or a stage had refused (2027-01-01). */
				const auto openings = this->openFiles(filepaths);

				for ( const auto & [outcome, notice] : openings )
				{
					outputs.emplace_back(outcome == FileOutcome::Opened ? Severity::Success : Severity::Warning, notice);
				}

				const auto countOutcome = [&openings] (FileOutcome expected) {
					return std::ranges::count_if(openings, [expected] (const FileOpening & opening) {
						return opening.outcome == expected;
					});
				};

				const auto openedCount = countOutcome(FileOutcome::Opened);
				const auto refusedCount = countOutcome(FileOutcome::Refused);
				const auto ignoredCount = countOutcome(FileOutcome::Ignored);
				const auto takenCount = fileCount - std::min(openings.size(), fileCount);
				const auto fileCountText = std::to_string(fileCount);

				/* NOTE: The application answers for the files it consumes: nothing is known of them here. */
				const auto succeeded = openedCount > 0 || takenCount > 0;

				auto summary = succeeded ?
					std::to_string(openedCount) + " of " + fileCountText + " file(s) opened" :
					"None of the " + fileCountText + " file(s) was opened";

				if ( takenCount > 0 )
				{
					summary += ", " + std::to_string(takenCount) + " taken by the application";
				}

				if ( refusedCount > 0 )
				{
					summary += ", " + std::to_string(refusedCount) + " refused";
				}

				if ( ignoredCount > 0 )
				{
					summary += ", " + std::to_string(ignoredCount) + " ignored";
				}

				outputs.emplace_back(succeeded ? Severity::Success : Severity::Error, summary + '.');

				return Console::CommandResult::fromOutputs(std::move(outputs), succeeded);
			});

		this->bindCommand("cycleAnimation", "Walks the animations of the model shown by the viewer: OFF -> clip 1 -> ... -> OFF (same as the space bar).", [this] () {
			/* NOTE: The remote counterpart of the space bar, calling the very same code. It predates the
			 * console key injection reaching Core-level bindings, and stays the deterministic way in. */
			if ( !this->cycleViewerAnimation() )
			{
				return Console::CommandResult::error("Nothing to cycle: the model viewer must be the active scene and its asset must carry animations.");
			}

			return Console::CommandResult::success("Animation cycled.");
		});

		this->bindCommand("resetAnimation", "Forces the model shown by the viewer back to its rest pose, in one call and without drawing a notification. Use it before an automated capture.", [this] () {
			/* NOTE: The deterministic counterpart of cycleAnimation(). Reaching the rest pose with
			 * the cycle alone takes as many calls as the asset has clips, and the caller cannot know
			 * how many without tracking the state itself — so an automated capture had no way to
			 * guarantee a known pose. It draws NO notification, on purpose: the toast is what would
			 * end up burnt into the screenshot. */
			if ( !this->resetViewerAnimation() )
			{
				return Console::CommandResult::error("The model viewer is not the active scene.");
			}

			return Console::CommandResult::success("Animation reset to the rest pose.");
		}, Console::CommandHint::Idempotent);

		this->bindCommand("exit,quit,shutdown", "Quits the application (settings are saved). The application is asked first, as with the window's close button: it may save, or its user may keep it open. If it has not quit some seconds later, force=true forces the quit: ask the user first, unsaved work is lost.",
			{
				{"force", "Force a quit the application has not agreed to. Accepted only once a quit was refused for 10 s or more (exit without force first)."}
			},
			[this] (std::optional< bool > force) {
				const auto delaySeconds = std::to_string(ForceQuitMinimumDelay.count());

				if ( force.value_or(false) )
				{
					const auto timeLeft = this->forceStopFromConsole();

					if ( !timeLeft.has_value() )
					{
						return Console::CommandResult::error("No refused quit is pending: call exit without force first. The application gets " + delaySeconds + " s to agree before a quit can be forced (if its user chose to keep it open, it is no longer quitting).");
					}

					if ( timeLeft->count() > 0 )
					{
						return Console::CommandResult::error("The application was asked to quit less than " + delaySeconds + " s ago and may still be saving: a quit can be forced in " + std::to_string(timeLeft->count()) + " s.");
					}

					return Console::CommandResult::warning("Quit forced: the application had not agreed within " + delaySeconds + " s (exit code " + std::to_string(ForceQuitExitCode) + ").");
				}

				this->requestStop(EXIT_SUCCESS, StopOrigin::Console);

				if ( !m_isMainLoopRunning )
				{
					return Console::CommandResult::success("The application agreed: it is quitting.");
				}

				return Console::CommandResult::info("Quit requested: the application was asked first; it may save, or its user may keep it open. If it still answers " + delaySeconds + " s after the first request, exit with force=true forces the quit (ask the user first: unsaved work is lost).");
			}, Console::CommandHint::Destructive);
	}
}
