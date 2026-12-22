/*
 * src/Console/MCP/Server.hpp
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
#include <map>
#include <memory>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions for usages. */
#include "Configuration.hpp"
#include "Console/Output.hpp"
#include "Mutex.hpp"
#include "Network/HTTPServer.hpp"
#include "Protocol.hpp"
#include "ThreadSafety.hpp"

namespace EmEn
{
	class Identification;
}

namespace EmEn::Console
{
	class Controller;
	struct DeferralState;
}

namespace EmEn::Console::MCP
{
	/**
	 * @brief The engine's MCP server: Streamable HTTP on one endpoint (`/mcp`), dual-era (see Protocol.hpp).
	 * @note The HTTP/1.1 layer — parsing, limits, timeouts, the Host / Origin / bearer checks — is emeraude-base's
	 * Network::HTTPServer (shared with resource sharing since 2026-10-04). This class is the MCP protocol on top.
	 * @note Threading, the rule that makes it safe: every socket operation happens on the server's own
	 * network thread, and the console tree is only read on the MAIN thread. A request that needs the tree
	 * (`tools/list`, `tools/call`) is queued; Controller::poll() calls processPendingRequests() between two
	 * frames, which runs it and posts the answer back to the network thread. Nothing else is shared.
	 * @note Security: bound to loopback by default; a non-loopback address refuses to start without a bearer
	 * token; the `Origin` header (DNS rebinding — CEF renders web pages in this very process) and the `Host`
	 * header are validated on every request; sizes, connections and idle time are bounded.
	 */
	class Server final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"MCPServer"};

			/** @brief The only path served. */
			static constexpr auto EndpointPath{"/mcp"};

			/** @brief Maximum size of the request line and headers. */
			static constexpr size_t MaxHeaderBytes{16384};

			/** @brief Maximum size of a request body. */
			static constexpr size_t MaxBodyBytes{1048576};

			/** @brief Maximum number of simultaneous connections (notification streams included). */
			static constexpr size_t MaxConnections{16};

			/** @brief Maximum number of requests waiting for the main thread, all connections together. */
			static constexpr size_t MaxPendingRequests{64};

			/** @brief Time allowed to receive a whole request once its first byte arrived, in seconds. */
			static constexpr uint32_t RequestTimeoutSeconds{30};

			/** @brief Time an idle keep-alive connection is kept open, in seconds. */
			static constexpr uint32_t IdleTimeoutSeconds{120};

			/** @brief Period of the keep-alive comment on a notification stream, in seconds. */
			static constexpr uint32_t StreamKeepAliveSeconds{15};

			/**
			 * @brief Constructs and starts the server.
			 * @param address The bind address (an IP address).
			 * @param port The TCP port.
			 * @param fallbackToEphemeralPort When the port is taken, listen on one the system chooses (the discovery file
			 * tells the clients); false = a taken port leaves the server closed.
			 * @param bearerToken The token every request must carry. The Controller never passes an empty one (it makes a
			 * random token when Core/MCP/BearerToken is empty); empty is still accepted on loopback, for a test.
			 * @param identification The application identification: the announced `serverInfo` is the application's.
			 * Read during the construction only.
			 * @param configuration The application's MCP configuration: its client name (the tool-name budget), its
			 * guide (checked here: longer than Configuration::MaxInstructionsBytes, it is refused as a whole with an
			 * error and the engine's instructions are announced alone) and its exposure list. Copied.
			 */
			Server (const std::string & address, uint16_t port, bool fallbackToEphemeralPort, std::string bearerToken, const Identification & identification, const Configuration & configuration) noexcept;

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			Server (const Server & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			Server (Server && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return Server &
			 */
			Server & operator= (const Server & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return Server &
			 */
			Server & operator= (Server && copy) noexcept = delete;

			/**
			 * @brief Stops the server: notification streams get a graceful closure, then every socket closes.
			 */
			~Server ();

			/**
			 * @brief Returns whether the server is accepting connections.
			 * @return bool
			 */
			[[nodiscard]]
			bool isRunning () const noexcept;

			/**
			 * @brief Returns the name MCP clients should register the server under (validated, or derived from the
			 * application's name).
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			clientName () const noexcept
			{
				return m_clientName;
			}

			/**
			 * @brief Returns the port actually bound (the ephemeral one after a fallback), 0 when not running.
			 * @return uint16_t
			 */
			[[nodiscard]]
			uint16_t
			port () const noexcept
			{
				return m_http.port();
			}

			/**
			 * @brief Returns the token every request must carry (empty = none).
			 * @warning A secret: never trace it. It goes to the discovery file only.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			bearerToken () const noexcept
			{
				return m_http.options().bearerToken;
			}

			/**
			 * @brief Returns the endpoint URL, e.g. "http://127.0.0.1:17778/mcp" (empty when not running).
			 * @return std::string
			 */
			[[nodiscard]]
			std::string endpoint () const noexcept;

			/**
			 * @brief Runs the queued requests that need the console tree, and announces a changed tool list.
			 * @note MAIN THREAD ONLY (Controller::poll()).
			 * @param controller The console controller.
			 * @return bool True when a command that does not declare itself read-only was run (Controller::StateCommandExecuted).
			 */
			[[nodiscard]]
			bool processPendingRequests (const Controller & controller) noexcept;

		private:

			using Connection = Base::Network::HTTPServerConnection;

			/** @brief A request that needs the main thread. */
			struct PendingRequest
			{
				std::weak_ptr< Connection > connection;
				Json::Value id;
				std::string method;
				Json::Value params;
				bool modern{false};
			};

			/** @brief A tools/call whose command deferred its result (Console::Deferral). Main thread only. */
			struct WaitingCall
			{
				std::weak_ptr< Connection > connection;
				Json::Value id;
				std::string toolName;
				std::shared_ptr< DeferralState > state;
				/** @brief The deferral's fallback, the answer if the wait runs out. */
				Outputs fallbackOutputs;
				bool fallbackSucceeded{false};
				bool modern{false};
			};

			/** @brief What a notification stream asked for. Network thread only. */
			struct Stream
			{
				Json::Value subscriptionId;
				bool modern{false};
				bool toolsListChanged{false};
			};

			/**
			 * @brief Applies the MCP routing to a request that passed the HTTP checks (network thread).
			 * @param connection The connection.
			 */
			void handleRequest (const std::shared_ptr< Connection > & connection) noexcept;

			/**
			 * @brief Handles one JSON-RPC message: validation, era, dispatch (network thread).
			 * @param connection The connection.
			 */
			void handlePost (const std::shared_ptr< Connection > & connection) noexcept;

			/**
			 * @brief Answers the handshake era's `initialize` (network thread).
			 * @param connection The connection.
			 * @param id The request id.
			 * @param requestedVersion The protocol version the client asked for (empty when it gave none).
			 */
			void handleInitialize (Connection & connection, const Json::Value & id, const std::string & requestedVersion) const noexcept;

			/**
			 * @brief Turns a connection into a notification stream (network thread).
			 * @param connection The connection.
			 * @param modern Whether it is a `subscriptions/listen` stream (acknowledged, tagged).
			 * @param subscriptionId The subscription id (the request id), for a modern stream.
			 * @param toolsListChanged Whether list changes are wanted.
			 */
			void startStream (Connection & connection, bool modern, const Json::Value & subscriptionId, bool toolsListChanged) noexcept;

			/**
			 * @brief Ends a notification stream at shutdown: a modern subscription gets its final response (network
			 * thread).
			 * @param connection The connection.
			 */
			void closeStreamGracefully (Connection & connection) noexcept;

			/**
			 * @brief Queues a request for the main thread (network thread).
			 * @param request The request [std::move].
			 * @return bool False when the queue is full.
			 */
			[[nodiscard]]
			bool enqueue (PendingRequest request) noexcept;

			/**
			 * @brief Sends `notifications/tools/list_changed` on every notification stream that asked for it
			 * (network thread).
			 */
			void broadcastToolsListChanged () noexcept;

			/**
			 * @brief Posts a JSON answer to a connection, if it is still open (any thread).
			 * @param connection The connection.
			 * @param body The serialized JSON [std::move].
			 */
			void postAnswer (const std::weak_ptr< Connection > & connection, std::string body) noexcept;

			/**
			 * @brief Posts a tools/call result to a connection, if it is still open (main thread; the result is built
			 * on the network thread, where an image output is read and reduced).
			 * @param connection The connection.
			 * @param id The request id.
			 * @param modern Whether the request is of the modern era.
			 * @param toolName The tool, named in the trace of an invalid UTF-8 output.
			 * @param succeeded Whether the command succeeded.
			 * @param outputs The command's outputs [std::move].
			 */
			void postToolResult (const std::weak_ptr< Connection > & connection, const Json::Value & id, bool modern, const std::string & toolName, bool succeeded, Outputs outputs) noexcept;

			/**
			 * @brief Holds a tools/call until its command completes its deferral, or until the deferral's wait runs
			 * out (main thread).
			 * @param call The waiting call [std::move].
			 */
			void waitForDeferral (WaitingCall call) noexcept;

			/**
			 * @brief Answers the fallback of every waiting call whose wait ran out, and forgets the answered ones
			 * (main thread).
			 */
			void expireWaitingCalls () noexcept;

			/** @brief The announced identity and instructions (identity sentence, engine text, application supplement).
			 * Written by the constructor BEFORE the network thread starts, never afterwards: read by both threads
			 * without a lock. */
			Announcement m_announcement;
			/** @brief The application's configuration (the exposure list is read on the main thread only). */
			Configuration m_configuration;
			/** @brief The client name in use and the tool-name budget it leaves. Written by the constructor only. */
			std::string m_clientName;
			size_t m_maxToolNameLength;
			Base::Network::HTTPServer m_http;
			/** @brief The notification streams by connection id, touched on the network thread only. */
			std::map< uint64_t, Stream > m_streams;
			Base::Mutex m_queueMutex;
			std::vector< PendingRequest > m_pendingRequests EMEN_GUARDED_BY(m_queueMutex);
			/** @brief The tools/call waiting for a deferred result (main thread). */
			std::vector< WaitingCall > m_waitingCalls;
			/** @brief The tool-name refusals last traced (main thread), so each is reported once. */
			std::vector< std::string > m_reportedRejections;
			/** @brief The exposure-list paths last traced as covering nothing (main thread), so each is reported once. */
			std::vector< std::string > m_reportedUnmatchedPaths;
			uint64_t m_announcedTreeRevision{0};
	};
}
