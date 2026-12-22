/*
 * src/Console/Controller.cpp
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

#include "Controller.hpp"

/* Project configuration. */
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <algorithm>
#include <charconv>
#include <chrono>
#include <filesystem>
#include <ranges>
#include <sstream>
#include <string_view>
#include <system_error>
#include <variant>

/* Third-party inclusions. */
#include "asio.hpp"
#include "json/json.h"

/* Local inclusions. */
#include "Any.hpp"
#include "Arguments.hpp"
#include "BlobTrait.hpp"
#include "Console/Argument.hpp"
#include "Console/Command.hpp"
#include "Console/CommandSignature.hpp"
#include "Console/ControllableTrait.hpp"
#include "Console/Deferral.hpp"
#include "Console/MCP/ClientInstaller.hpp"
#include "Console/MCP/Configuration.hpp"
#include "Console/MCP/Server.hpp"
#include "Console/Output.hpp"
#include "Console/Parameter.hpp"
#include "Console/RemoteListener.hpp"
#include "Console/Types.hpp"
#include "CoreTypes.hpp"
#include "FastJSON.hpp"
#include "FileSystem.hpp"
#include "IO/IO.hpp"
#include "Identification.hpp"
#include "Logging/Severity.hpp"
#include "Network/SecureRandom.hpp"
#include "PrimaryServices.hpp"
#include "RemoteProtocol.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "String.hpp"
#include "Tracer.hpp"
#include "Version.hpp"

namespace EmEn::Console
{
	using namespace Base;

	namespace
	{
		/**
		 * @brief Writes the outcome of an MCP client operation as one line for the journal.
		 * @param document The outcome, JSON (MCP::ClientInstaller::run(), stringified).
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		describeMCPClientOutcome (const std::string & document) noexcept
		{
			const auto root = FastJSON::getRootFromString(document, 16, true);

			if ( !root.has_value() || !root->isObject() )
			{
				return "MCP client operation ended with an unreadable outcome.";
			}

			const auto & outcome = *root;
			std::string line{"MCP client operation '"};
			line += FastJSON::getValue< std::string >(outcome, "operation").value_or("?");
			line += "' for '";
			line += FastJSON::getValue< std::string >(outcome, "client").value_or("?");
			line += FastJSON::getValue< bool >(outcome, "ok").value_or(false) ? "' ended" : "' failed";

			if ( const auto message = FastJSON::getValue< std::string >(outcome, "message"); message.has_value() )
			{
				line += ": ";
				line += *message;
			}

			if ( outcome.isMember("status") && outcome["status"].isObject() )
			{
				const auto & status = outcome["status"];

				for ( const auto & client : status.getMemberNames() )
				{
					line += " [";
					line += client;
					line += ": ";
					line += FastJSON::getValue< std::string >(status[client], "message").value_or("no message");

					if ( const auto executable = FastJSON::getValue< std::string >(status[client], "executable"); executable.has_value() && !executable->empty() )
					{
						line += " Executable: ";
						line += *executable;
					}
					line += ']';
				}
			}

			return line;
		}
	}

	std::atomic< uint64_t > Controller::s_consoleTreeRevision{0};

	bool
	Controller::onInitialize () noexcept
	{
		auto & settings = m_primaryServices.settings();
		const auto & arguments = m_primaryServices.arguments();

		/* NOTE: all three keys are read (and written on first run) even when the listener stays
		 * off, so an operator finds them in settings.json without reading the source. */
		/* NOTE: like the console keys, the MCP keys are written on first run even when the server stays off. */
		/* NOTE: the application may change the defaults (MCP::Configuration); the settings file still wins. */
		auto MCPEnabled = settings.getOrSetDefault< bool >(MCPEnabledKey, m_MCPConfiguration.enabledByDefault().value_or(DefaultMCPEnabled));
		static_cast< void >(settings.getOrSetDefault< std::string >(MCPAddressKey, DefaultMCPAddress));
		static_cast< void >(settings.getOrSetDefault< uint16_t >(MCPPortKey, m_MCPConfiguration.defaultPort().value_or(DefaultMCPPort)));
		static_cast< void >(settings.getOrSetDefault< std::string >(MCPBearerTokenKey, DefaultMCPBearerToken));

		/* NOTE: --enable-mcp=PORT opens the server for this run only, on the loopback, on that very port, in memory. */
		if ( const auto port = arguments.getPort(EnableMCPArgument) )
		{
			MCPEnabled = true;
			m_MCPArgumentPort = port;

			TraceInfo{ClassId} << EnableMCPArgument << " : the MCP server opens on " << ArgumentListenAddress << ':' << port.value() << " for this run (settings untouched).";
		}

		if ( MCPEnabled )
		{
			static_cast< void >(this->startMCPServer());
		}
		else
		{
			TraceInfo{ClassId} << "MCP server disabled (" << MCPEnabledKey << " = false).";
		}

		/* NOTE: whatever the server's state: the relay serves the AI clients, not this run. */
		this->removeStaleMCPRelay();

		auto remoteListenerEnabled = settings.getOrSetDefault< bool >(ConsoleEnableRemoteListenerKey, DefaultConsoleEnableRemoteListener);
		m_remoteListenerAddress = settings.getOrSetDefault< std::string >(ConsoleRemoteListenerAddressKey, DefaultConsoleRemoteListenerAddress);
		m_remoteListenerPort = settings.getOrSetDefault< uint16_t >(ConsoleRemoteListenerPortKey, DefaultConsoleRemoteListenerPort);

		/* NOTE: --enable-remote-console=PORT opens the listener for this run only, on the loopback, in memory. */
		if ( const auto port = arguments.getPort(EnableRemoteConsoleArgument) )
		{
			remoteListenerEnabled = true;
			m_remoteListenerAddress = ArgumentListenAddress;
			m_remoteListenerPort = port.value();

			TraceInfo{ClassId} << EnableRemoteConsoleArgument << " : the remote console opens on " << m_remoteListenerAddress << ':' << m_remoteListenerPort << " for this run (settings untouched).";
		}

		if ( !remoteListenerEnabled )
		{
			TraceInfo{ClassId} << "Remote console disabled (" << ConsoleEnableRemoteListenerKey << " = false). Set it to true, or press Shift+F10 in the application, to drive it over TCP.";

			return true;
		}

		if ( !this->startRemoteListener(m_remoteListenerAddress, m_remoteListenerPort) )
		{
			TraceWarning{ClassId} << "Remote listener failed to initialize, remote console will be unavailable.";
		}

		return true;
	}

	void
	Controller::removeStaleMCPRelay () const noexcept
	{
		if constexpr ( IsWindows )
		{
			const auto staleRelay = m_primaryServices.fileSystem().binaryDirectory() / ( std::string{MCP::ClientInstaller::RelayName} + ".exe.old" );
			std::error_code errorCode;

			/* NOTE: one call: remove() answers false with no error when the file is absent, the usual case. Not
			 * IO::eraseFile(), which reports a refusal as an error: here a refusal is expected (owner decision
			 * 2026-12-20: a notice). */
			if ( std::filesystem::remove(staleRelay, errorCode) )
			{
				TraceInfo{ClassId} << "Removed " << IO::toU8String(staleRelay) << ", the MCP relay an update replaced.";
			}
			else if ( errorCode )
			{
				TraceInfo{ClassId} << "Kept " << IO::toU8String(staleRelay) << ", the MCP relay an update replaced (" << IO::systemErrorText(errorCode) << "): an AI client still runs it, or this user cannot write there. The next start tries again.";
			}
		}
	}

	bool
	Controller::startMCPServer () noexcept
	{
		if ( m_MCPServer != nullptr )
		{
			return true;
		}

		auto & settings = m_primaryServices.settings();

		std::string address{ArgumentListenAddress};
		uint16_t port = 0;
		/* NOTE: a port asked on the command line is a test's port: taken, the server stays closed rather than move. */
		bool fallbackToEphemeralPort = false;

		if ( m_MCPArgumentPort )
		{
			port = m_MCPArgumentPort.value();
		}
		else
		{
			address = settings.getOrSetDefault< std::string >(MCPAddressKey, DefaultMCPAddress);
			port = settings.getOrSetDefault< uint16_t >(MCPPortKey, m_MCPConfiguration.defaultPort().value_or(DefaultMCPPort));
			fallbackToEphemeralPort = true;
		}

		auto bearerToken = settings.getOrSetDefault< std::string >(MCPBearerTokenKey, DefaultMCPBearerToken);

		/* NOTE: never open without a token (owner decision, 2026-12-11): any local process could drive the application.
		 * A new one at each start, given to the clients by the discovery file only. */
		if ( bearerToken.empty() )
		{
			bearerToken = Network::secureRandomHex();

			if ( bearerToken.empty() )
			{
				TraceError{ClassId} << "The MCP server stays closed : no random token could be made (see above), and it never opens without one.";

				return false;
			}
		}

		auto server = std::make_unique< MCP::Server >(address, port, fallbackToEphemeralPort, std::move(bearerToken), m_identification, m_MCPConfiguration);

		if ( !server->isRunning() )
		{
			TraceWarning{ClassId} << "The MCP server failed to start (see above); MCP clients will be refused.";

			return false;
		}

		m_MCPServer = std::move(server);

		if ( !this->writeMCPDiscoveryFile() )
		{
			TraceWarning{ClassId} << "The MCP server runs on " << m_MCPServer->endpoint() << ", but its discovery file could not be written (see above) : a client that reads it will not find the server.";
		}

		return true;
	}

	void
	Controller::stopMCPServer () noexcept
	{
		if ( m_MCPServer == nullptr )
		{
			return;
		}

		/* NOTE: the file first: a client must not read the endpoint of a server already gone. */
		this->removeMCPDiscoveryFile();

		m_MCPServer.reset();
	}

	bool
	Controller::writeMCPDiscoveryFile () noexcept
	{
		const auto & directory = m_primaryServices.fileSystem().configDirectory();

		if ( directory.empty() )
		{
			TraceError{ClassId} << "No configuration directory : the MCP discovery file cannot be written.";

			return false;
		}

		/* NOTE: a run opened by --enable-mcp=PORT (a test beside the user's instance) writes its own file, named after
		 * its port: it never replaces the file of the instance that follows the settings (owner decision, 2026-12-11). */
		auto filepath = m_MCPArgumentPort ?
			directory / (std::string{MCPDiscoveryFilePrefix} + '-' + std::to_string(m_MCPArgumentPort.value()) + ".json") :
			directory / MCPDiscoveryFilename;

		/* NOTE: one separator in the traced and reported path (Windows appended a backslash to "C:/…/config"). */
		filepath.make_preferred();

		Json::Value root{Json::objectValue};
		root["url"] = m_MCPServer->endpoint();
		root["port"] = m_MCPServer->port();
		root["token"] = m_MCPServer->bearerToken();
		root["pid"] = Tracer::getInstance().processID();
		root["clientName"] = m_MCPServer->clientName();
		root["application"] = m_identification.applicationName();
		root["version"] = to_string(m_identification.applicationVersion());

		auto content = FastJSON::stringify(root);
		content.push_back('\n');

		/* NOTE: the file is made private BEFORE the token is written into it. POSIX: 0600. Windows: std::filesystem
		 * only toggles the read-only attribute; the file keeps the ACL it inherits from the configuration directory,
		 * in the user's profile: the user, SYSTEM and the administrators (measured 2026-12-11; owner decision: no
		 * explicit ACL, an administrator can take any file anyway). */
		const auto temporaryPath = IO::temporarySiblingPath(filepath);
		std::error_code ec;

		const auto written = [&] {
			if ( !IO::filePutContents(temporaryPath, std::string_view{}) )
			{
				return false;
			}

			std::filesystem::permissions(temporaryPath, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, std::filesystem::perm_options::replace, ec);

			if ( ec )
			{
				TraceError{ClassId} << "Unable to make " << IO::toU8String(temporaryPath) << " private (" << IO::systemErrorText(ec) << ") : the MCP token is not written into it.";

				return false;
			}

			return IO::filePutContents(temporaryPath, content) && IO::renameFile(temporaryPath, filepath);
		}();

		if ( !written )
		{
			if ( IO::fileExists(temporaryPath) )
			{
				static_cast< void >(IO::eraseFile(temporaryPath));
			}

			return false;
		}

		m_MCPDiscoveryFile = filepath;
		m_MCPDiscoveryContent = std::move(content);

		/* NOTE: the token is never traced: a client reads it in the file. */
		TraceInfo{ClassId} <<
			"The MCP endpoint and its token are in " << IO::toU8String(filepath) << " (not readable by other users). "
			"A client reads them there, e.g. claude mcp add --transport http " << m_MCPServer->clientName() << ' ' << m_MCPServer->endpoint() <<
			" --header \"Authorization: Bearer <token>\".";

		return true;
	}

	void
	Controller::removeMCPDiscoveryFile () noexcept
	{
		if ( m_MCPDiscoveryFile.empty() )
		{
			return;
		}

		std::string onDisk;

		/* NOTE: another instance sharing this configuration directory may have written its own file since: leave it. */
		if ( IO::fileExists(m_MCPDiscoveryFile) && IO::fileGetContents(m_MCPDiscoveryFile, onDisk) && onDisk == m_MCPDiscoveryContent )
		{
			static_cast< void >(IO::eraseFile(m_MCPDiscoveryFile));
		}

		m_MCPDiscoveryFile.clear();
		m_MCPDiscoveryContent.clear();
	}

	bool
	Controller::startRemoteListener (const std::string & address, uint16_t port) noexcept
	{
		/* ⚠️ Bind the new listener BEFORE dropping the working one: a refused bind (privileged
		 * port, address in use) used to leave the console closed with no way back in on a
		 * headless host. */
		auto candidate = std::make_unique< RemoteListener >(address, port);

		if ( !candidate->isRunning() )
		{
			return false;
		}

		this->stopRemoteListener();

		m_remoteListener = std::move(candidate);

		return true;
	}

	void
	Controller::stopRemoteListener () noexcept
	{
		if ( m_remoteListener != nullptr )
		{
			TraceInfo{ClassId} << "Stopping the remote console on " << this->remoteListenerEndpoint() << ".";

			m_remoteListener.reset();
		}
	}

	std::string
	Controller::remoteListenerEndpoint () const noexcept
	{
		if ( !this->isRemoteListenerRunning() )
		{
			return {};
		}

		std::stringstream endpoint;
		endpoint << m_remoteListener->address() << ':' << m_remoteListener->port();

		return endpoint.str();
	}

	void
	Controller::requestRemoteListenerRestart (const std::string & address, uint16_t port) noexcept
	{
		m_pendingRemoteListenerRestart = std::make_pair(address, port);
	}

	bool
	Controller::parseEndpoint (const std::string & input, const std::string & defaultAddress, std::string & address, uint16_t & port) noexcept
	{
		const auto text = String::trim(input);

		if ( text.empty() )
		{
			return false;
		}

		std::string portText;

		/* "[::1]:7777" — bracketed IPv6 literal. */
		if ( text.front() == '[' )
		{
			const auto closing = text.find(']');

			if ( closing == std::string::npos || closing + 1 >= text.size() || text[closing + 1] != ':' )
			{
				return false;
			}

			address = text.substr(1, closing - 1);
			portText = text.substr(closing + 2);
		}
		else if ( const auto colon = text.rfind(':'); colon != std::string::npos )
		{
			/* "0.0.0.0:7777" — one colon only, otherwise it is a bare IPv6 literal without a port. */
			if ( text.find(':') != colon )
			{
				return false;
			}

			address = text.substr(0, colon);
			portText = text.substr(colon + 1);
		}
		else
		{
			/* "7777" — the port alone, on the configured address. */
			address = defaultAddress;
			portText = text;
		}

		if ( address.empty() || portText.empty() || portText.size() > 5 || !std::ranges::all_of(portText, [] (char character) {
			return character >= '0' && character <= '9';
		}) )
		{
			return false;
		}

		/* The address must be an IP literal: make_address() does not resolve names, so a hostname
		 * or a typo would silently fall back to loopback while the caller is told it succeeded. */
		asio::error_code addressError;

		static_cast< void >(asio::ip::make_address(address, addressError));

		if ( addressError )
		{
			return false;
		}

		/* NOTE: std::from_chars, not the throwing std::stoul (the text is digits only, at most five of them). */
		uint32_t value = 0;

		if ( const auto [end, error] = std::from_chars(portText.data(), portText.data() + portText.size(), value); error != std::errc{} || value < 1 || value > 65535 )
		{
			return false;
		}

		port = static_cast< uint16_t >(value);

		return true;
	}

	bool
	Controller::onTerminate () noexcept
	{
		/* The MCP server first: its pending requests reference the console tree cleared below. */
		this->stopMCPServer();

		/* An MCP client operation in flight is stopped (a running 'claude' is killed); its deferral is never completed. */
		m_MCPClientInstaller.stop();

		if ( m_remoteListener != nullptr )
		{
			m_remoteListener.reset();
		}

		this->detachAll();

		return true;
	}

	Controller::~Controller ()
	{
		this->detachAll();
	}

	void
	Controller::detachAll () noexcept
	{
		for ( auto * controllable : m_consoleObjects | std::views::values )
		{
			if ( controllable != nullptr && controllable->m_console == this )
			{
				controllable->m_console = nullptr;
			}
		}

		m_consoleObjects.clear();
	}

	bool
	Controller::add (ControllableTrait & controllable) noexcept
	{
		if ( m_consoleObjects.contains(controllable.identifier()) )
		{
			TraceError{ClassId} << "Console object named '" << controllable.identifier() << "' already exists !";

			return false;
		}

		const auto inserted = m_consoleObjects.emplace(controllable.identifier(), &controllable).second;

		if ( inserted )
		{
			controllable.m_console = this;

			Controller::markConsoleTreeChanged();
		}

		return inserted;
	}

	bool
	Controller::remove (const std::string & identifier) noexcept
	{
		const auto objectIt = m_consoleObjects.find(identifier);

		if ( objectIt == m_consoleObjects.cend() )
		{
			return false;
		}

		if ( objectIt->second != nullptr && objectIt->second->m_console == this )
		{
			objectIt->second->m_console = nullptr;
		}

		m_consoleObjects.erase(objectIt);

		Controller::markConsoleTreeChanged();

		return true;
	}

	bool
	Controller::remove (const ControllableTrait & pointer) noexcept
	{
		for ( auto it = m_consoleObjects.begin(); it != m_consoleObjects.end(); ++it )
		{
			if ( it->second == &pointer )
			{
				if ( it->second->m_console == this )
				{
					it->second->m_console = nullptr;
				}

				m_consoleObjects.erase(it);

				Controller::markConsoleTreeChanged();

				return true;
			}
		}

		return false;
	}

	void
	Controller::complete (std::string & input) const noexcept
	{
		if ( input.empty() )
		{
			return;
		}

		/* Checks form multiple commands. */
		const auto commandsList = String::explode(input, ';', false);

		/* We only check the last term. */
		Expression expression(*commandsList.crbegin());

		if ( expression.isValid() )
		{
			return;
		}

		auto identifier = expression.nextIdentifier();

		std::vector< std::string > terms;

		/* For each register object in the console. */
		loopOverObjectsName(m_consoleObjects, expression, identifier, terms);

		/* Shows the result */
		switch ( terms.size() )
		{
			case 1 :
				input += String::right(*terms.begin(), identifier);

			break;

			case 0 :

				Tracer::warning(ClassId, "No match found !");

			break;

			default:

				for ( auto & term : terms )
				{
					Tracer::info(ClassId, term);
				}

			break;
		}
	}

	void
	Controller::executeCommand (const std::string & fullCommand) noexcept
	{
		Outputs tempOutputs;

		this->executeCommand(fullCommand, tempOutputs);

		for ( const auto & output : tempOutputs )
		{
			/* NOTE: a deferred result's mark has no text; the fallback before it is the answer here. */
			if ( output.kind() == OutputKind::Deferred )
			{
				continue;
			}

			if ( output.severity() == Severity::Error || output.severity() == Severity::Fatal )
			{
				Tracer::error(ClassId, output.message());
			}
			else if ( output.severity() == Severity::Warning )
			{
				Tracer::warning(ClassId, output.message());
			}
			else
			{
				Tracer::info(ClassId, output.message());
			}
		}
	}

	CommandResult
	Controller::startMCPClientOperation (MCP::ClientOperation operation, std::optional< MCP::Client > client) noexcept
	{
		if ( operation != MCP::ClientOperation::Status && !client.has_value() )
		{
			return CommandResult::error("An install or an uninstall names its client: claude-code or claude-desktop.");
		}

		if ( m_MCPClientInstaller.isBusy() )
		{
			return CommandResult::error("An MCP client operation is already running: wait for its outcome.");
		}

		const auto & fileSystem = m_primaryServices.fileSystem();

		MCP::ClientInstallerContext context;
		context.relay = fileSystem.binaryDirectory() / ( std::string{MCP::ClientInstaller::RelayName} + ( IsWindows ? ".exe" : "" ) );

		/* NOTE: always the file of the instance that follows the settings, never a --enable-mcp=PORT one (owner decision
		 * 2026-12-12): the registration outlives this run. */
		context.discoveryFile = fileSystem.configDirectory() / MCPDiscoveryFilename;

		/* NOTE: Claude Desktop's configuration directory (macOS and Windows: Anthropic's documented locations; Linux has
		 * no official build, ~/.config/Claude is the community one). */
		context.claudeDesktopConfigFile = fileSystem.userDirectory();

		if constexpr ( IsMacOS )
		{
			context.claudeDesktopConfigFile /= "Library";
			context.claudeDesktopConfigFile /= "Application Support";
		}
		else if constexpr ( IsWindows )
		{
			context.claudeDesktopConfigFile /= "AppData";
			context.claudeDesktopConfigFile /= "Roaming";
		}
		else
		{
			context.claudeDesktopConfigFile /= ".config";
		}

		context.claudeDesktopConfigFile /= "Claude";
		context.claudeDesktopConfigFile /= "claude_desktop_config.json";

		/* NOTE: where Claude Code's installers put `claude` (owner decision 2026-12-12): the native installer's
		 * ~/.local/bin, then the older ~/.claude/local; never an npm script on Windows (.cmd, refused). */
		if constexpr ( IsWindows )
		{
			context.claudeKnownLocations.emplace_back(fileSystem.userDirectory() / ".local" / "bin" / "claude.exe");
		}
		else
		{
			context.claudeKnownLocations.emplace_back(fileSystem.userDirectory() / ".local" / "bin" / "claude");
			context.claudeKnownLocations.emplace_back(fileSystem.userDirectory() / ".claude" / "local" / "claude");
		}

		context.relay.make_preferred();
		context.discoveryFile.make_preferred();
		context.claudeDesktopConfigFile.make_preferred();

		for ( auto & location : context.claudeKnownLocations )
		{
			location.make_preferred();
		}

		/* NOTE: the name the server announces (MCP::Server's resolution, without its trace). */
		const auto & declaredName = m_MCPConfiguration.clientName();
		context.name = MCP::Configuration::isValidClientName(declaredName) ? declaredName : MCP::Configuration::clientNameFrom(m_identification.applicationName());

		if ( operation == MCP::ClientOperation::Install )
		{
			this->setMCPEnabled(true);
		}

		Json::Value running{Json::objectValue};
		running["operation"] = MCP::to_cstring(operation);
		running["client"] = client.has_value() ? MCP::to_cstring(*client) : "all";
		running["status"] = "running";
		running["note"] = "The operation runs; when it ends its outcome is traced and Core.lastMCPClientOutcome() returns it.";

		auto deferral = Deferral::create(std::chrono::seconds{MCP::ClientInstaller::DeferralWaitSeconds}, CommandResult::json(FastJSON::stringify(running)));

		if ( !m_MCPClientInstaller.start(operation, client, std::move(context), deferral) )
		{
			return CommandResult::error("The MCP client operation could not start (see the log).");
		}

		return CommandResult::deferred(deferral);
	}

	void
	Controller::poll () noexcept
	{
		/* A start or stop asked by setMCPEnabled() (any thread), applied here on the main thread. */
		if ( const auto requested = m_requestedMCPState.exchange(MCPNoRequest, std::memory_order_acq_rel); requested != MCPNoRequest )
		{
			const auto enabled = requested == MCPRequestedOn;

			/* NOTE: a run opened by --enable-mcp promised to leave the settings untouched: the switch holds for this run only
			 * (owner decision, 2026-12-11). */
			if ( !m_MCPArgumentPort )
			{
				m_primaryServices.settings().set(MCPEnabledKey, enabled);
			}

			if ( enabled )
			{
				if ( this->startMCPServer() )
				{
					TraceSuccess{ClassId} << "MCP server started on " << m_MCPServer->endpoint() << '.';
				}
			}
			else if ( m_MCPServer != nullptr )
			{
				this->stopMCPServer();
			}
		}

		/* NOTE: completed before the MCP server's pending requests are processed: a waiting tools/call answers this cycle. */
		if ( auto finished = m_MCPClientInstaller.takeFinished(); finished.has_value() )
		{
			static_cast< void >(finished->deferral.complete(CommandResult::json(finished->outcome)));

			TraceInfo{ClassId} << describeMCPClientOutcome(finished->outcome);

			m_lastMCPClientOutcome = finished->outcome;

			this->notify(MCPClientsChanged, std::move(finished->outcome));
		}

		/* NOTE: The tools run their command's binding themselves, not through executeCommand(). */
		if ( m_MCPServer != nullptr && m_MCPServer->processPendingRequests(*this) )
		{
			this->notify(StateCommandExecuted);
		}

		/* A restart asked by a console command is applied here, before draining: the command's
		 * response already left on the previous listener. */
		if ( m_pendingRemoteListenerRestart )
		{
			const auto [address, port] = *m_pendingRemoteListenerRestart;

			m_pendingRemoteListenerRestart.reset();

			if ( this->startRemoteListener(address, port) )
			{
				TraceSuccess{ClassId} << "Remote console restarted on " << this->remoteListenerEndpoint() << ".";
			}
			else
			{
				TraceError{ClassId} << "Remote console restart on " << address << ':' << port << " failed (port in use, privileged or address not local); staying on " << ( this->isRemoteListenerRunning() ? this->remoteListenerEndpoint() : std::string{"nothing — the console is closed"} ) << ".";
			}
		}

		if ( m_remoteListener != nullptr )
		{
			RemoteListener::PendingCommand pending;

			while ( m_remoteListener->popCommand(pending) )
			{
				Outputs outputs;
				bool succeeded = false;

				/* JSON input: route to the registered JSON handler. */
				if ( !pending.command.empty() && pending.command[0] == '{' && m_jsonHandler )
				{
					succeeded = m_jsonHandler(pending.command, outputs);

					this->notify(StateCommandExecuted);
				}
				else
				{
					succeeded = this->executeCommand(pending.command, outputs);
				}

				/* NOTE: The reply is JSON, hence UTF-8: an invalid sequence becomes U+FFFD, and the command is named so
				 * that its source defect stays visible (owner decision 2026-10-12). */
				if ( replaceInvalidUTF8(outputs) )
				{
					TraceWarning{ClassId} << "The command '" << pending.command << "' answered invalid UTF-8 : each invalid sequence was replaced with U+FFFD. Fix its source.";
				}

				/* ⚠️ ALWAYS answer, even with no output: a client waits for exactly one line per request,
				 * and a silent command used to leave it hanging until its timeout. */
				if ( pending.client != nullptr )
				{
					m_remoteListener->respond(pending.client, RemoteProtocol::serializeResponse(succeeded, outputs));
				}
			}
		}
	}

	bool
	Controller::executeCommand (const std::string & command, Outputs & outputs) noexcept
	{
		TraceInfo{ClassId} << "Executing command: " << command;

		/* Checks for built-in command first ! */
		if ( command.find('.') == std::string::npos )
		{
			return this->executeBuiltInCommand(command, outputs);
		}

		/* Parse the command expression. */
		Expression expression(command);

		if ( !expression.isValid() )
		{
			outputs.emplace_back(Severity::Error, "Invalid command !");

			return false;
		}

		/* Gets the first identifier.
		 * NOTE: It is useless to check if it's empty here. */
		const auto identifier = expression.nextIdentifier();

		/* Retrieve the base object. */
		const auto objectIt = m_consoleObjects.find(identifier);

		if ( objectIt == m_consoleObjects.cend() )
		{
			outputs.emplace_back(Severity::Error, std::stringstream{} << "Console object '" << identifier << "' not found !");

			return false;
		}

		/* Send the command to this object. */
		const auto succeeded = objectIt->second->execute(expression, outputs);

		/* NOTE: Whatever it answered: a command that failed may have changed a part of the state. */
		if ( expression.ranStateCommand() )
		{
			this->notify(StateCommandExecuted);
		}

		return succeeded;
	}

	bool
	Controller::loopOverObjectsName (const std::map< std::string, ControllableTrait * > & objects, Expression & expression, std::string & identifier, std::vector< std::string > & suggestions) noexcept
	{
		for ( const auto & [name, controllable] : objects )
		{
			/* Perfect match. */
			if ( identifier == name )
			{
				/* As we check a new depth, we don't want old suggestions */
				suggestions.clear();

				controllable->complete(expression, identifier, suggestions);

				return true;
			}

			if ( name.starts_with(identifier) )
			{
				suggestions.emplace_back(name);
			}
		}

		return false;
	}

	void
	Controller::dumpControllable (const ControllableTrait & controllable, std::stringstream & out, const std::string & path) noexcept
	{
		const auto & commands = controllable.commands();

		if ( !commands.empty() )
		{
			for ( const auto & [name, command] : commands )
			{
				out << "  " << path << "." << name << "()\n"
					<< "	  " << command.help() << "\n";

				const auto & signature = command.signature();

				for ( const auto & parameter : signature.parameters() )
				{
					out << "	    " << parameter.name() << " (" << to_cstring(parameter.type());

					if ( parameter.arity() == ParameterArity::Variadic )
					{
						out << ", zero or more";
					}
					else if ( parameter.isOmittable() )
					{
						out << ", optional";
					}

					out << ") ";

					if ( !parameter.title().empty() )
					{
						out << parameter.title() << ": ";
					}

					out << parameter.description();

					if ( parameter.isConstrained() )
					{
						out << " [" << parameter.constraintText() << "]";
					}

					out << "\n";

					for ( const auto & choice : parameter.choices() )
					{
						/* NOTE: A value without a label is already in the constraint text above. */
						if ( !choice.label.empty() )
						{
							out << "	        " << choice.value << " = " << choice.label << "\n";
						}
					}
				}

				if ( const auto hints = signature.hintsText(); !hints.empty() )
				{
					out << "	    [" << hints << "]\n";
				}

				if ( signature.exposure() == CommandExposure::ConsoleOnly )
				{
					out << "	    [console only : not an MCP tool]\n";
				}
			}
		}

		for ( const auto & [subName, subPtr] : controllable.subObjects() )
		{
			if ( subPtr != nullptr )
			{
				Controller::dumpControllable(*subPtr, out, String::concatenate(path, ".", subName));
			}
		}
	}

	namespace
	{
		/**
		 * @brief Converts an argument (a parameter's default value) to its JSON value.
		 * @param argument The argument.
		 * @return Json::Value
		 */
		[[nodiscard]]
		Json::Value
		argumentToJson (const Argument & argument) noexcept
		{
			if ( const auto * boolean = std::get_if< bool >(&argument.value()) )
			{
				return {*boolean};
			}

			if ( const auto * integer = std::get_if< int32_t >(&argument.value()) )
			{
				return {*integer};
			}

			if ( const auto * number = std::get_if< float >(&argument.value()) )
			{
				return {static_cast< double >(*number)};
			}

			if ( const auto * text = std::get_if< std::string >(&argument.value()) )
			{
				return {*text};
			}

			return {Json::nullValue};
		}

		/**
		 * @brief Appends the description of every command of a sub-tree to a JSON array.
		 * @param controllable The root of the sub-tree.
		 * @param path The dotted path of that root.
		 * @param commands The JSON array.
		 */
		void
		describeControllable (const ControllableTrait & controllable, const std::string & path, Json::Value & commands) noexcept
		{
			for ( const auto & [name, command] : controllable.commands() )
			{
				Json::Value entry{Json::objectValue};
				entry["path"] = String::concatenate(path, ".", name);
				entry["help"] = command.help();

				const auto & signature = command.signature();

				Json::Value parameters{Json::arrayValue};

				for ( const auto & parameter : signature.parameters() )
				{
					Json::Value item{Json::objectValue};
					item["name"] = parameter.name();
					item["type"] = to_cstring(parameter.type());
					item["description"] = parameter.description();

					switch ( parameter.arity() )
					{
						case ParameterArity::Required :
							item["arity"] = parameter.defaultValue().has_value() ? "optional" : "required";
							break;

						case ParameterArity::Optional :
							item["arity"] = "optional";
							break;

						case ParameterArity::Variadic :
							item["arity"] = "variadic";
							break;
					}

					if ( const auto & defaultValue = parameter.defaultValue(); defaultValue.has_value() )
					{
						item["default"] = argumentToJson(*defaultValue);
					}

					if ( !parameter.title().empty() )
					{
						item["title"] = parameter.title();
					}

					if ( const auto & minimum = parameter.minimum(); minimum.has_value() )
					{
						item["minimum"] = argumentToJson(*minimum);
					}

					if ( const auto & maximum = parameter.maximum(); maximum.has_value() )
					{
						item["maximum"] = argumentToJson(*maximum);
					}

					if ( !parameter.choices().empty() )
					{
						Json::Value choices{Json::arrayValue};

						for ( const auto & choice : parameter.choices() )
						{
							Json::Value choiceItem{Json::objectValue};
							choiceItem["value"] = choice.value;
							choiceItem["label"] = choice.label;

							choices.append(std::move(choiceItem));
						}

						item["choices"] = std::move(choices);
					}

					parameters.append(std::move(item));
				}

				entry["parameters"] = std::move(parameters);

				Json::Value hints{Json::arrayValue};

				if ( hasHint(signature.hints(), CommandHint::ReadOnly) )
				{
					hints.append("readOnly");
				}

				if ( hasHint(signature.hints(), CommandHint::Destructive) )
				{
					hints.append("destructive");
				}

				if ( hasHint(signature.hints(), CommandHint::Idempotent) )
				{
					hints.append("idempotent");
				}

				entry["hints"] = std::move(hints);
				entry["exposure"] = to_cstring(signature.exposure());

				commands.append(std::move(entry));
			}

			for ( const auto & [subName, subPtr] : controllable.subObjects() )
			{
				if ( subPtr != nullptr )
				{
					describeControllable(*subPtr, String::concatenate(path, ".", subName), commands);
				}
			}
		}
	}

	std::string
	Controller::describeCommands () const noexcept
	{
		Json::Value commands{Json::arrayValue};

		for ( const auto & [name, controllable] : m_consoleObjects )
		{
			if ( controllable != nullptr )
			{
				describeControllable(*controllable, name, commands);
			}
		}

		return FastJSON::stringify(commands);
	}

	bool
	Controller::executeBuiltInCommand (const std::string & command, Outputs & outputs) noexcept
	{
		if ( command == "help" || command == "help()" || command == "lsfunc()" )
		{
			std::stringstream message;

			message <<
				"Remote Console — available commands\n"
				"\n"
				"Top-level built-ins:\n"
				"  help, help(), lsfunc()  Show this recursive command reference\n"
				"  listObjects, lsobj()	List top-level controllable objects\n"
				"  exit, quit, shutdown	Graceful shutdown (saves settings)\n"
				"  hardExit				Immediate shutdown (no save)\n"
				"  describeCommands()      Every command as JSON (parameters, types, hints)\n"
				"\n"
				"Per-object built-ins (any depth):\n"
				"  <path>.lsfunc()		 List commands bound at that level\n"
				"  <path>.lsobj()		  List sub-objects at that level\n"
				"  <path>.help()		   Recursive dump from that level\n"
				"\n"
				"Registered objects and commands:\n";

			for ( const auto & [name, controllable] : m_consoleObjects )
			{
				if ( controllable != nullptr )
				{
					Controller::dumpControllable(*controllable, message, name);
				}
			}

			outputs.emplace_back(Severity::Info, message);

			return true;
		}

		if ( command == "listObjects" || command == "lsobj()" )
		{
			std::stringstream message;

			for ( const auto & objectName : std::ranges::views::keys(m_consoleObjects) )
			{
				message << "'" << objectName << "'" "\n";
			}

			outputs.emplace_back(Severity::Info, message);

			return true;
		}

		if ( command == "describeCommands" || command == "describeCommands()" )
		{
			outputs.emplace_back(Output::json(this->describeCommands()));

			return true;
		}

		if ( command == "exit" || command == "quit" || command == "shutdown" )
		{
			outputs.emplace_back(Severity::Success, "Goodbye !");

			this->notify(Exit);

			return true;
		}

		if ( command == "hardExit" )
		{
			outputs.emplace_back(Severity::Warning, "Wild exit command invoked !");

			this->notify(HardExit);

			return true;
		}

		outputs.emplace_back(Severity::Error, "Invalid command !");

		return false;
	}
}
