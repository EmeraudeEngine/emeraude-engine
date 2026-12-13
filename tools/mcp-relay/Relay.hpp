/*
 * tools/mcp-relay/Relay.hpp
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
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "asio.hpp"
#include "Network/asio_throw_exception.hpp" // IWYU pragma: always_keep
#include "json/json.h"

/* Local inclusions for usages. */
#include "Endpoint.hpp"
#include "Exchange.hpp"
#include "StandardStreams.hpp"

namespace EmEn::MCPRelay
{
	/**
	 * @brief The relay between an MCP client speaking stdio (Claude Code, Claude Desktop) and the application's MCP
	 * server (Streamable HTTP on loopback), across the application's restarts.
	 * @note A transparent bridge for both protocol eras (owner decision 2026-12-12): each client message is POSTed as is
	 * (the modern era's MCP-Protocol-Version / Mcp-Method / Mcp-Name headers are rebuilt from the message, the handshake
	 * era's MCP-Protocol-Version from the negotiated version); a JSON answer goes back as one line, an event-stream
	 * answer event by event.
	 * @note While the application runs, the relay holds the handshake era's server-to-client stream (GET) open: it
	 * carries notifications/tools/list_changed and proves the application alive (the server sends a comment every 15 s;
	 * 45 s of silence = gone). While it does not, the relay reads the discovery file every second and, for a client of
	 * the handshake era, answers by itself: initialize (its own instructions), ping, an empty tools/list, a tools/call
	 * that says to open the application; a notifications/tools/list_changed tells the client each time the application
	 * comes or goes. A client of the modern era gets an "application closed" error.
	 * @note One thread runs everything (run()); the standard input is read on the reader's thread, which posts each
	 * line here. Every handler that captures 'this' is queued in m_ioContext, which only run() executes: none runs
	 * once run() returned, and the io_context (declared first) destroys the unrun ones last.
	 */
	class Relay final
	{
		public:

			/** @brief Class identifier, the log tag. */
			static constexpr auto ClassId{"MCPRelay"};

			/** @brief The interval of the discovery file's reading while the application is away (owner decision 2026-12-12). */
			static constexpr std::chrono::milliseconds PollInterval{1000};

			/**
			 * @brief The longest the client's first messages wait for the relay's first verdict (present or away).
			 * @note 2026-12-13 (owner decision): a client sends initialize as soon as it started the relay, before the first
			 * reading of the discovery file concluded; answered at once, it got the "not running" answer while the
			 * application ran, and never the application's own instructions. On the loopback the verdict takes
			 * milliseconds; this bound only matters for a server that accepts the connection and never answers.
			 */
			static constexpr std::chrono::milliseconds FirstVerdictTimeout{2000};

			/** @brief The silence after which the application's stream is considered dead (three of its 15 s keep-alives). */
			static constexpr std::chrono::milliseconds StreamIdleTimeout{45000};

			/** @brief The largest answer relayed (a capture's image is a few MB). */
			static constexpr uint64_t MaxAnswerBytes{64ULL * 1024 * 1024};

			/** @brief The most messages forwarded and not answered yet; beyond, a message is refused at once. */
			static constexpr std::size_t MaxPendingMessages{64};

			/**
			 * @brief The handshake-era protocol revisions the relay answers by itself, newest first.
			 * @note Mirrors Console::MCP::LegacyVersions (src/Console/MCP/Protocol.hpp): the relay links the foundation
			 * library only. Keep both in step.
			 */
			static constexpr std::array< const char *, 3 > HandshakeVersions{"2025-11-25", "2025-06-18", "2025-03-26"};

			/** @brief The `_meta` key of the modern era's protocol version (Console::MCP::MetaProtocolVersionKey). */
			static constexpr auto MetaProtocolVersionKey{"io.modelcontextprotocol/protocolVersion"};

			/**
			 * @brief Constructs the relay.
			 * @param discoveryFile The absolute path of the application's discovery file.
			 * @param name The application's MCP client name, announced while it is closed (the discovery file's
			 * clientName replaces it once read).
			 */
			Relay (std::filesystem::path discoveryFile, std::string name) noexcept;

			Relay (const Relay & copy) noexcept = delete;
			Relay (Relay && copy) noexcept = delete;
			Relay & operator= (const Relay & copy) noexcept = delete;
			Relay & operator= (Relay && copy) noexcept = delete;

			/**
			 * @brief Stops the standard input reader (it posts nothing any more), then releases the rest.
			 */
			~Relay () = default;

			/**
			 * @brief Runs the relay until the client closes the standard input or the standard output.
			 * @return int The exit code: 0 when the client closed the input, 1 when the output failed or the reader could
			 * not start.
			 */
			[[nodiscard]]
			int run () noexcept;

		private:

			/** @brief A message forwarded to the application and not answered yet. */
			struct PendingMessage final
			{
				std::shared_ptr< Exchange > exchange;
				Json::Value message;
			};

			/**
			 * @brief Receives a line of the client: held until the first verdict, handled after.
			 * @param line The line.
			 * @param tooLong Whether the line was dropped for its size.
			 */
			void onClientLine (const std::string & line, bool tooLong) noexcept;

			/**
			 * @brief Handles a line of the client (parse, then forward or answer as away).
			 * @param line The line.
			 * @param tooLong Whether the line was dropped for its size.
			 */
			void handleClientLine (const std::string & line, bool tooLong) noexcept;

			/**
			 * @brief Handles a JSON-RPC request or notification of the client.
			 * @param message The message, an object with a "method" string.
			 * @param raw The message's text, forwarded as is.
			 */
			void onClientMessage (const Json::Value & message, std::string raw) noexcept;

			/**
			 * @brief Answers a message by itself while the application is away.
			 * @param message The message.
			 */
			void answerWhileAway (const Json::Value & message) noexcept;

			/**
			 * @brief Forwards a message to the application.
			 * @param message The message.
			 * @param raw The message's text.
			 */
			void forward (const Json::Value & message, std::string raw) noexcept;

			/**
			 * @brief Concludes a forwarded message once its exchange ended.
			 * @param key The message's key in m_pending.
			 * @param end How the exchange ended.
			 * @param status The HTTP status (0 without a response).
			 * @param contentType The answer's media type.
			 * @param answer The answer's body (a JSON answer only).
			 */
			void conclude (uint64_t key, ExchangeEnd end, int status, const std::string & contentType, const std::string & answer) noexcept;

			/**
			 * @brief Concludes a message the application did not take (no connection, or its token refused).
			 * @param message The message.
			 * @param tokenRefused True for a 401, false when no connection was made.
			 */
			void concludeNotTaken (const Json::Value & message, bool tokenRefused) noexcept;

			/**
			 * @brief Concludes a message the application answered with a complete HTTP response.
			 * @param message The message.
			 * @param status The HTTP status.
			 * @param contentType The answer's media type.
			 * @param answer The answer's body (a JSON answer only).
			 */
			void concludeAnswered (const Json::Value & message, int status, const std::string & contentType, const std::string & answer) noexcept;

			/**
			 * @brief Records the protocol version the application negotiated in its answer to initialize.
			 * @param answer The JSON-RPC answer.
			 */
			void captureNegotiatedVersion (const std::string & answer) noexcept;

			/** @brief Reads the discovery file and, when it names a server, opens its event stream. */
			void poll () noexcept;

			/**
			 * @brief Marks the first verdict reached (present or away) and handles, in order, the client's lines held until
			 * then. Called once the first poll concluded, or by the FirstVerdictTimeout timer, or (posted) when the held
			 * lines reach MaxPendingMessages; does nothing the second time.
			 */
			void concludeFirstVerdict () noexcept;

			/** @brief Reads the discovery file again in PollInterval. */
			void schedulePoll () noexcept;

			/**
			 * @brief Marks the application present: its event stream was accepted.
			 * @param endpoint The endpoint of that stream.
			 */
			void eventStreamAccepted (const Endpoint & endpoint) noexcept;

			/**
			 * @brief Marks the application away once its event stream ended (or was never accepted), and polls again.
			 * @param accepted Whether the stream had been accepted.
			 * @param status The HTTP status of the stream's response (0 without a response).
			 * @param end How the exchange ended.
			 */
			void eventStreamEnded (bool accepted, int status, ExchangeEnd end) noexcept;

			/**
			 * @brief Records whether the application is there, and tells an initialized client its tools changed.
			 * @param present Whether it is.
			 */
			void setApplicationPresent (bool present) noexcept;

			/**
			 * @brief Sends a message to the client, on one line; a failed write stops the relay.
			 * @param message The message.
			 */
			void send (const Json::Value & message) noexcept;

			/**
			 * @brief Sends a text the application wrote, on one line; a failed write stops the relay.
			 * @param json The JSON text.
			 */
			void sendText (std::string json) noexcept;

			/**
			 * @brief Sends a JSON-RPC error.
			 * @param id The request's id.
			 * @param code The error code.
			 * @param text The message.
			 */
			void sendError (const Json::Value & id, int code, const std::string & text) noexcept;

			/**
			 * @brief Ends the relay: every exchange cancelled, the poll stopped, run() returns.
			 * @param exitCode The code run() returns.
			 */
			void stop (int exitCode) noexcept;

			/**
			 * @brief Returns the name the relay announces.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string & name () const noexcept;

			/**
			 * @brief Returns the text that says the application is not running.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string awayText () const noexcept;

			/* NOTE: declared FIRST, destroyed LAST: the exchanges and the handlers it holds go before it. */
			asio::io_context m_ioContext;
			std::optional< asio::executor_work_guard< asio::io_context::executor_type > > m_workGuard;
			asio::steady_timer m_pollTimer;
			asio::steady_timer m_firstVerdictTimer;
			std::filesystem::path m_discoveryFile;
			std::string m_name;
			std::string m_discoveredName;
			std::optional< Endpoint > m_endpoint;
			std::shared_ptr< Exchange > m_eventStream;
			std::map< uint64_t, PendingMessage > m_pending;
			/* NOTE: the client's lines received before the first verdict: [line, too long]. */
			std::vector< std::pair< std::string, bool > > m_earlyLines;
			std::string m_lastAwayReason;
			std::string m_negotiatedVersion;
			uint64_t m_nextKey{0};
			int m_exitCode{0};
			bool m_present{false};
			bool m_firstVerdictReached{false};
			bool m_clientInitialized{false};
			bool m_stopping{false};
			/* NOTE: declared LAST, destroyed FIRST: its thread posts into m_ioContext until it is joined. */
			StandardInputReader m_reader;
	};
}
