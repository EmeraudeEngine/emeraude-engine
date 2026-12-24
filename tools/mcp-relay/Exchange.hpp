/*
 * tools/mcp-relay/Exchange.hpp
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
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "asio.hpp"
#include "Network/asio_throw_exception.hpp" // IWYU pragma: always_keep

/* Local inclusions for usages. */
#include "Network/HTTPResponseParser.hpp"

/* Forward declarations */
namespace EmEn::MCPRelay
{
	struct Endpoint;
}

namespace EmEn::MCPRelay
{
	/** @brief How an exchange ended. */
	enum class ExchangeEnd : uint8_t
	{
		Complete,   /* The whole response was read. */
		Refused,    /* No connection: nothing was sent (the application is not listening). */
		Broken,     /* The connection was lost, or the response was malformed, once the request was sent. */
		TimedOut,   /* Nothing was received for the idle timeout. */
		Cancelled   /* cancel() was called. */
	};

	/**
	 * @brief What an exchange sends.
	 */
	struct ExchangeRequest final
	{
		/** @brief "POST" or "GET". */
		std::string method;
		/** @brief Extra headers, after Host, Authorization, User-Agent and Connection; checked by start(). */
		std::vector< std::pair< std::string, std::string > > headers;
		/** @brief The body (a POST's JSON-RPC message). */
		std::string body;
		/** @brief The longest silence accepted once connected; zero waits for ever (a tool call may last minutes). */
		std::chrono::milliseconds idleTimeout{0};
		/** @brief The largest body read (a stream's total). */
		uint64_t maxBodyBytes{0};
	};

	/**
	 * @brief The handlers of an exchange, all called on the io_context's thread.
	 * @note onEnd is called exactly once, the last to START; onHeaders at most once, before any onBody.
	 * @note A handler may cancel its own exchange: onEnd then runs inside it, and the handlers (with what they hold) live
	 * until the calling one returned.
	 */
	struct ExchangeHandlers final
	{
		std::function< void (int status, const std::string & contentType) > onHeaders;
		std::function< void (std::string_view bytes) > onBody;
		std::function< void (ExchangeEnd end) > onEnd;
	};

	/**
	 * @brief One HTTP/1.1 request to the application's MCP server, on its own loopback connection, the response read
	 * as it arrives (a text/event-stream body is handed over piece by piece).
	 * @note Asynchronous on one io_context: every member and handler runs on the thread that runs it. Each pending
	 * operation holds the exchange (shared_from_this()), so it lives until its last completion; the owner keeps a
	 * shared_ptr only to cancel it.
	 * @note "Connection: close": a new connection per message (loopback, no TLS: the cost is a few tens of
	 * microseconds, and no reused connection can have been closed by the server in between).
	 */
	class Exchange final : public std::enable_shared_from_this< Exchange >
	{
		private:

			/** @brief Construction is reserved to start(): an exchange always lives in a shared_ptr. */
			struct Key final
			{
				explicit Key () noexcept = default;
			};

		public:

			/** @brief Class identifier, the log tag. */
			static constexpr auto ClassId{"MCPRelayExchange"};

			/**
			 * @brief Constructs an exchange; use start().
			 */
			Exchange (Key key, asio::io_context & ioContext, const Endpoint & endpoint, const ExchangeRequest & request, ExchangeHandlers handlers) noexcept;

			/**
			 * @brief Starts an exchange.
			 * @note Refused (nullptr, logged, no handler called) when a header name or value is invalid (CR, LF, a control
			 * character: a header injected from a client's message would be a request smuggled to the server).
			 * @param ioContext The io_context that runs it.
			 * @param endpoint The server.
			 * @param request What to send.
			 * @param handlers The handlers.
			 * @return std::shared_ptr< Exchange >
			 */
			[[nodiscard]]
			static std::shared_ptr< Exchange > start (asio::io_context & ioContext, const Endpoint & endpoint, const ExchangeRequest & request, ExchangeHandlers handlers) noexcept;

			/**
			 * @brief Ends the exchange: the connection is closed, onEnd(Cancelled) follows unless it already ended.
			 * @note io_context thread only.
			 */
			void cancel () noexcept;

		private:

			/** @brief Connects, then writes the request. */
			void connect () noexcept;

			/** @brief Writes the request. */
			void write () noexcept;

			/** @brief Reads the next bytes of the response. */
			void read () noexcept;

			/**
			 * @brief Hands what the parser decoded to the handlers.
			 * @param result The parser's result for the last bytes.
			 */
			void deliver (Base::Network::HTTPResponseParser::Result result) noexcept;

			/** @brief Arms the idle timer, when the request has one. */
			void armIdleTimer () noexcept;

			/**
			 * @brief Ends the exchange once: closes the connection, calls onEnd.
			 * @param end How it ended.
			 */
			void finish (ExchangeEnd end) noexcept;

			static constexpr std::size_t ReadChunkSize{16384};

			asio::ip::tcp::socket m_socket;
			asio::steady_timer m_idleTimer;
			asio::ip::tcp::endpoint m_serverEndpoint;
			std::string m_requestBytes;
			Base::Network::HTTPResponseParser m_parser;
			/* Shared with deliver() while it calls a handler; empty once the exchange ended. */
			std::shared_ptr< ExchangeHandlers > m_handlers;
			std::array< char, ReadChunkSize > m_buffer{};
			std::chrono::milliseconds m_idleTimeout;
			bool m_connected{false};
			bool m_headersDelivered{false};
			bool m_finished{false};
	};
}
