/*
 * src/Console/Controller.hpp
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
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iosfwd>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions for inheritances. */
#include "ServiceInterface.hpp"
#include "ObservableTrait.hpp"

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"
#include "CommandResult.hpp"
#include "MCP/ClientInstaller.hpp"
#include "MCP/Configuration.hpp"
#include "MCP/Server.hpp"
#include "Output.hpp"
#include "RemoteListener.hpp"

/* Forward declarations */
namespace EmEn
{
	class Identification;
	class PrimaryServices;
}

namespace EmEn::Console
{
	class ControllableTrait;
	class Expression;

	/**
	 * @brief The console controller service class.
	 * @note [OBS][STATIC-OBSERVABLE]
	 * @extends EmEn::ServiceInterface This is a service.
	 * @extends EmEn::Base::ObservableTrait This is a service is observable.
	 */
	class EMEN_API Controller final : public ServiceInterface, public Base::ObservableTrait
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ConsoleControllerService"};

			/**
			 * @brief Opens the remote console FOR ONE RUN on this port (`--enable-remote-console=PORT`), on 127.0.0.1,
			 * whatever Core/Console/EnableRemoteListener and its port say; the settings are not written.
			 */
			static constexpr auto EnableRemoteConsoleArgument{"--enable-remote-console"};

			/**
			 * @brief Starts the MCP server FOR ONE RUN on this port (`--enable-mcp=PORT`), on 127.0.0.1, whatever
			 * Core/MCP/Enabled and its port say; the settings are not written. The bearer token still comes from the settings.
			 */
			static constexpr auto EnableMCPArgument{"--enable-mcp"};

			/** @brief The address a control opened by an argument listens on: never the network. */
			static constexpr auto ArgumentListenAddress{"127.0.0.1"};

			/** @brief Observable notification codes. */
			enum NotificationCode : std::uint8_t
			{
				Exit,
				HardExit,
				/** @brief An MCP client operation ended (startMCPClientOperation()); the data is its outcome, a JSON
				 * std::string: {"operation", "client", "ok", "message", "command"?, "status": {"claude-code": …}}. */
				MCPClientsChanged,
				/** @brief A command that does not declare itself read-only (CommandHint::ReadOnly) was run, from the console or
				 * as an MCP tool: what the application shows may have changed. No data. */
				StateCommandExecuted,
				/* Enumeration boundary. */
				MaxEnum
			};

			/**
			 * @brief Constructs the console controller.
			 * @param primaryServices A reference to primary services.
			 * @param identification The application identification, which must outlive the controller: the MCP
			 * server announces the application's name and version.
			 * @param MCPConfiguration The application's MCP configuration (client name, guide, default parameters,
			 * exposure) [std::move]. Default: the engine's.
			 */
			Controller (PrimaryServices & primaryServices, const Identification & identification, MCP::Configuration MCPConfiguration = {}) noexcept
				: ServiceInterface{ClassId},
				m_primaryServices{primaryServices},
				m_identification{identification},
				m_MCPConfiguration{std::move(MCPConfiguration)}
			{

			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			Controller (const Controller & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			Controller (Controller && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return Controller &
			 */
			Controller & operator= (const Controller & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return Controller &
			 */
			Controller & operator= (Controller && copy) noexcept = delete;

			/**
			 * @brief Destructs the console controller: the objects still registered at its root forget it (they would
			 * otherwise remove themselves from a destroyed console).
			 */
			~Controller () override;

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
			 * @brief Starts the remote listener on an endpoint, replacing a running one.
			 * @note The boot-time policy is Core/Console/EnableRemoteListener; this is the live
			 * path (Shift+F10 dialog, restartRemoteConsole console command). Nothing is written to
			 * the settings: the console is closed again at the next launch.
			 * @param address The bind address ("127.0.0.1", "0.0.0.0", "::" ...).
			 * @param port The TCP port.
			 * @return bool True when the listener is up on that endpoint.
			 */
			bool startRemoteListener (const std::string & address, uint16_t port) noexcept;

			/**
			 * @brief Stops the remote listener, if any. Clients are disconnected.
			 */
			void stopRemoteListener () noexcept;

			/**
			 * @brief Returns whether the remote listener is up.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isRemoteListenerRunning () const noexcept
			{
				return m_remoteListener != nullptr && m_remoteListener->isRunning();
			}

			/**
			 * @brief Returns the endpoint the remote listener is bound to, "address:port", empty when down.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string remoteListenerEndpoint () const noexcept;

			/**
			 * @brief Returns the bind address configured in the settings (Core/Console/RemoteListenerAddress).
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			defaultRemoteListenerAddress () const noexcept
			{
				return m_remoteListenerAddress;
			}

			/**
			 * @brief Returns the port configured in the settings (Core/Console/RemoteListenerPort).
			 * @return uint16_t
			 */
			[[nodiscard]]
			uint16_t
			defaultRemoteListenerPort () const noexcept
			{
				return m_remoteListenerPort;
			}

			/**
			 * @brief Schedules a restart of the remote listener for the beginning of the next poll().
			 * @note For a command executed BY the listener: replacing it while poll() is draining its
			 * queue would destroy the socket the response goes to. The response is sent on the current
			 * endpoint, the switch happens one cycle later.
			 * @param address The bind address.
			 * @param port The TCP port.
			 */
			void requestRemoteListenerRestart (const std::string & address, uint16_t port) noexcept;

			/**
			 * @brief Parses a user-typed endpoint: "7777", "0.0.0.0:7777" or "[::1]:7777".
			 * @param input The typed text.
			 * @param defaultAddress The address used when the input holds a bare port.
			 * @param address [out] The bind address.
			 * @param port [out] The port (1-65535).
			 * @return bool False when the text is not a valid endpoint.
			 */
			[[nodiscard]]
			static bool parseEndpoint (const std::string & input, const std::string & defaultAddress, std::string & address, uint16_t & port) noexcept;

			/**
			 * @brief Adds a controllable object to the console.
			 * @param controllable A reference to the controllable object to add.
			 * @return bool
			 */
			bool add (ControllableTrait & controllable) noexcept;

			/**
			 * @brief Removes a controllable object from the console using the identifier.
			 * @param identifier The identifier of the controllable object.
			 * @return bool
			 */
			bool remove (const std::string & identifier) noexcept;

			/**
			 * @brief Removes a controllable object from the console.
			 * @param pointer A reference to the controllable object to remove.
			 * @return bool
			 */
			bool remove (const ControllableTrait & pointer) noexcept;

			/**
			 * @brief Tries to guess the next term in the console input.
			 * @param input A writable reference to a string.
			 */
			void complete (std::string & input) const noexcept;

			/**
			 * @brief Executes a command.
			 * @param fullCommand A reference to a string holding the raw command.
			 */
			void executeCommand (const std::string & fullCommand) noexcept;

			/**
			 * @brief Executes a command and collects outputs.
			 * @param command A reference to a string holding the raw command.
			 * @param outputs A writable reference to a vector of console outputs.
			 * @return bool
			 */
			bool executeCommand (const std::string & command, Outputs & outputs) noexcept;

			/** @brief Callback type for JSON scene descriptions received via TCP. */
			using JsonHandler = std::function< bool (const std::string &, Outputs &) >;

			/**
			 * @brief Polls pending remote console commands.
			 */
			void poll () noexcept;

			/**
			 * @brief Sets a handler for JSON input received via TCP (lines starting with '{').
			 * @param handler The callback function.
			 */
			void
			setJsonHandler (JsonHandler handler) noexcept
			{
				m_jsonHandler = std::move(handler);
			}

			/** @brief The name of the MCP discovery file, written in the configuration directory while the server runs.
			 * A run opened by --enable-mcp=PORT writes "mcp-endpoint-<PORT>.json" instead (MCPDiscoveryFilePrefix). */
			static constexpr auto MCPDiscoveryFilename{"mcp-endpoint.json"};
			static constexpr auto MCPDiscoveryFilePrefix{"mcp-endpoint"};

			/**
			 * @brief Asks to start or stop the MCP server: the next poll() applies it on the main thread and saves
			 * Core/MCP/Enabled, so the choice holds at the next launch (not in a run opened by --enable-mcp=PORT, which
			 * leaves the settings untouched).
			 * @note Thread-safe, inline on purpose: an application calls it from any thread, and nothing has to be exported.
			 * @note A start uses the settings of that moment (address, port, token) and a NEW random token when
			 * Core/MCP/BearerToken is empty; a launch with --enable-mcp=PORT keeps that port. A stop disconnects the
			 * clients and removes the discovery file.
			 * @param enabled True to start the server, false to stop it.
			 */
			void
			setMCPEnabled (bool enabled) noexcept
			{
				m_requestedMCPState.store(enabled ? MCPRequestedOn : MCPRequestedOff, std::memory_order_release);
			}

			/**
			 * @brief Starts an operation on the MCP clients the relay is registered with: install, uninstall, status
			 * (MCP::ClientInstaller, owner decisions 2026-12-12).
			 * @note Main thread only. The operation runs on the installer's thread; its outcome completes the returned
			 * deferral (an MCP caller waits up to MCP::ClientInstaller::DeferralWaitSeconds) and is notified as
			 * MCPClientsChanged by poll(). An install also asks the MCP server to start (setMCPEnabled(true)): the relay
			 * has nothing to reach otherwise.
			 * @param operation What to do.
			 * @param client The client; nothing for a status of both (an install or uninstall needs one).
			 * @return CommandResult A deferred result, or an error when an operation already runs.
			 */
			[[nodiscard]]
			CommandResult startMCPClientOperation (MCP::ClientOperation operation, std::optional< MCP::Client > client) noexcept;

			/**
			 * @brief Returns the outcome of the last MCP client operation that ended (MCP::ClientInstaller::run()), a JSON
			 * document; empty before the first one.
			 * @note Main thread only. A console caller gets only the fallback of a deferred result: this is how it reads
			 * the outcome afterwards (Core.lastMCPClientOutcome(), owner decision 2026-12-12).
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			lastMCPClientOutcome () const noexcept
			{
				return m_lastMCPClientOutcome;
			}

			/**
			 * @brief Returns whether the MCP server is running.
			 * @note Main thread only.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isMCPServerRunning () const noexcept
			{
				return m_MCPServer != nullptr;
			}

			/**
			 * @brief Returns the discovery file the running server is described in, empty when none was written.
			 * @note Main thread only.
			 * @return const std::filesystem::path &
			 */
			[[nodiscard]]
			const std::filesystem::path &
			MCPDiscoveryFile () const noexcept
			{
				return m_MCPDiscoveryFile;
			}

			/**
			 * @brief Returns the MCP endpoint URL, or an empty string when the MCP server is not running.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			MCPEndpoint () const noexcept
			{
				return m_MCPServer != nullptr ? m_MCPServer->endpoint() : std::string{};
			}

			/**
			 * @brief Returns the top-level console objects (the roots of the command tree).
			 * @note Main thread only, like every access to the tree.
			 * @return const std::map< std::string, ControllableTrait * > &
			 */
			[[nodiscard]]
			const std::map< std::string, ControllableTrait * > &
			objects () const noexcept
			{
				return m_consoleObjects;
			}

			/**
			 * @brief Records that the console tree changed: an object or a command appeared or vanished.
			 * @note Called by ControllableTrait and by add()/remove(), on the main thread. A machine client
			 * (MCP) compares consoleTreeRevision() between two frames to announce `tools/list_changed`
			 * (the active scene's `PostProcess` node comes and goes with the scene).
			 */
			static
			void
			markConsoleTreeChanged () noexcept
			{
				s_consoleTreeRevision.fetch_add(1, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns the console tree revision, incremented at every change of the tree.
			 * @return uint64_t
			 */
			[[nodiscard]]
			static
			uint64_t
			consoleTreeRevision () noexcept
			{
				return s_consoleTreeRevision.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Loop over object names.
			 * FIXME Checks this method, this should be non-static.
			 * @param objects The list of register objects to the console.
			 * @param expression A writable reference to a console expression.
			 * @param identifier A writable reference to a string.
			 * @param suggestions A writable reference to a string list to set found suggestions.
			 * @return bool
			 */
			static bool loopOverObjectsName (const std::map< std::string, ControllableTrait * > & objects, Expression & expression, std::string & identifier, std::vector< std::string > & suggestions) noexcept;

			/**
			 * @brief Recursively appends the help tree of a controllable to an output stream.
			 * @note Public so ControllableTrait::checkBuiltInCommands can delegate scoped `.help()` calls here.
			 * @param controllable A reference to the controllable to dump.
			 * @param out A writable reference to the output string stream.
			 * @param path The dotted path accumulated so far (e.g. "Core.RendererService").
			 */
			static void dumpControllable (const ControllableTrait & controllable, std::stringstream & out, const std::string & path) noexcept;

			/**
			 * @brief Returns every command of the console tree as a JSON document: path, description,
			 * parameters (name, type, arity, description, default) and hints.
			 * @note The machine-readable twin of `help`, answered by the `describeCommands()` built-in.
			 * It is what a client builds tool schemas from (the MCP server, the conformance bench).
			 * @return std::string
			 */
			[[nodiscard]]
			std::string describeCommands () const noexcept;

		private:

			/** @copydoc EmEn::ServiceInterface::onInitialize() */
			bool onInitialize () noexcept override;

			/** @copydoc EmEn::ServiceInterface::onTerminate() */
			bool onTerminate () noexcept override;

			/**
			 * @brief Forgets every registered object, and clears the console back-pointer of each one this console holds.
			 * @note ⚠️ Both onTerminate() and the destructor go through it. onTerminate() used to clear the map alone: an
			 * object registered here kept its back-pointer, and destroyed after the console (Core: its console is a
			 * member, its ControllableTrait a base) called remove() on the dead console — a heap-use-after-free on
			 * MSVC, whose std::map keeps its head node on the heap (found by AddressSanitizer on Windows, 2026-10-17).
			 */
			void detachAll () noexcept;

			/**
			 * @brief Checks and execute built-in console commands such as "help".
			 * @param command A reference to a string holding the raw command.
			 * @param outputs A writable reference to a vector of console outputs.
			 * @return bool
			 */
			[[nodiscard]]
			bool executeBuiltInCommand (const std::string & command, Outputs & outputs) noexcept;

			/**
			 * @brief Starts the MCP server with the current settings (or the --enable-mcp port), then writes the discovery
			 * file. A server already running is kept.
			 * @note Main thread only. Never opens without a token: an empty Core/MCP/BearerToken gets a random one, and a
			 * generator failure keeps the server closed.
			 * @return bool True when the server runs.
			 */
			bool startMCPServer () noexcept;

			/**
			 * @brief Windows: deletes the `emeraude-mcp-relay.exe.old` an update left beside the binary. An installer
			 * replaces a relay that an AI client still runs by renaming it there first (console doc 08-7c § Shipping on
			 * Windows); that file stays locked until its client stops the old relay. Elsewhere: nothing (an installer
			 * renames the new file over the running one, which keeps its unlinked file: nothing is left behind).
			 * @note Main thread, once, from onInitialize(): one file-system call, nothing when the file is absent. Best
			 * effort: a refused removal (the old relay still runs, or the directory is not writable by this user) is an
			 * information line, and the next start tries again.
			 */
			void removeStaleMCPRelay () const noexcept;

			/**
			 * @brief Removes the discovery file, then stops the MCP server (clients are disconnected). Main thread only.
			 */
			void stopMCPServer () noexcept;

			/**
			 * @brief Writes the discovery file of the running server: endpoint, port, token, client name. Readable by the
			 * user only, written aside then renamed (a reader never sees half of it).
			 * @return bool
			 */
			bool writeMCPDiscoveryFile () noexcept;

			/**
			 * @brief Removes the discovery file, if it still holds what this process wrote (another instance may have
			 * written its own since).
			 */
			void removeMCPDiscoveryFile () noexcept;

			/** @brief The values of m_requestedMCPState. */
			static constexpr int MCPNoRequest{-1};
			static constexpr int MCPRequestedOff{0};
			static constexpr int MCPRequestedOn{1};

			static constexpr auto InputTextName{"Input"};
			static constexpr auto OutputTextName{"Output"};

			static std::atomic< uint64_t > s_consoleTreeRevision;

			PrimaryServices & m_primaryServices;
			const Identification & m_identification;
			/** @brief How the application shapes its MCP server (MCP::Configuration), handed to the server when it starts. */
			MCP::Configuration m_MCPConfiguration;
			std::map< std::string, ControllableTrait * > m_consoleObjects;
			std::vector< std::string > m_history;
			std::unique_ptr< RemoteListener > m_remoteListener;
			/** @brief The MCP server (Core/MCP/Enabled), independent of the TCP console. */
			std::unique_ptr< MCP::Server > m_MCPServer;
			/** @brief The registration of the relay with the MCP clients (one operation at a time, its own thread). */
			MCP::ClientInstaller m_MCPClientInstaller;
			/** @brief The outcome of the last MCP client operation that ended, JSON (main thread), empty before the first. */
			std::string m_lastMCPClientOutcome;
			/** @brief The port given by --enable-mcp=PORT: the server always opens there, on loopback, with no fallback. */
			std::optional< uint16_t > m_MCPArgumentPort;
			/** @brief The discovery file written for the running server, and what was written in it. */
			std::filesystem::path m_MCPDiscoveryFile;
			std::string m_MCPDiscoveryContent;
			/** @brief A start or stop asked by setMCPEnabled() (any thread), applied by poll(). */
			std::atomic< int > m_requestedMCPState{MCPNoRequest};
			std::string m_remoteListenerAddress;
			std::optional< std::pair< std::string, uint16_t > > m_pendingRemoteListenerRestart;
			JsonHandler m_jsonHandler;
			uint16_t m_remoteListenerPort{0};
	};
}
