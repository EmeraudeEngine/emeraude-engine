/*
 * tools/mcp-relay/Exchange.cpp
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

#include "Exchange.hpp"

/* STL inclusions. */
#include <new>
#include <string>
#include <system_error>
#include <utility>

/* Local inclusions. */
#include "Endpoint.hpp"
#include "Logging/Logging.hpp"
#include "Network/HTTPHeaders.hpp"
#include "Network/HTTPResponse.hpp"
#include "Network/SocketInheritance.hpp"

namespace EmEn::MCPRelay
{
	using namespace Base;

	namespace
	{
		/**
		 * @brief The parser limits of a request: the header section as the base's default, the body as asked.
		 * @param maxBodyBytes The largest body.
		 * @return Network::HTTPResponseParserLimits
		 */
		[[nodiscard]]
		Network::HTTPResponseParserLimits
		limitsFor (uint64_t maxBodyBytes) noexcept
		{
			Network::HTTPResponseParserLimits limits;
			limits.maxBodySize = maxBodyBytes;

			return limits;
		}

		/**
		 * @brief Returns the server's socket endpoint.
		 * @pre The address parses (Exchange::start() refused the endpoint otherwise).
		 * @param endpoint The endpoint.
		 * @return asio::ip::tcp::endpoint
		 */
		[[nodiscard]]
		asio::ip::tcp::endpoint
		serverEndpointOf (const Endpoint & endpoint) noexcept
		{
			asio::error_code ec;

			return asio::ip::tcp::endpoint{asio::ip::make_address(endpoint.address, ec), endpoint.port};
		}

		/**
		 * @brief Returns the bytes of a request: its request line, its header section, its body.
		 * @pre Every header name and value was checked (Exchange::start()).
		 * @param endpoint The endpoint.
		 * @param request The request.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		requestBytesOf (const Endpoint & endpoint, const ExchangeRequest & request) noexcept
		{
			std::string bytes;

			const auto appendField = [&bytes] (std::string_view name, std::string_view value) {
				bytes += name;
				bytes += ": ";
				bytes += value;
				bytes += "\r\n";
			};

			bytes += request.method;
			bytes += ' ';
			bytes += endpoint.target;
			bytes += " HTTP/1.1\r\n";

			appendField("Host", endpoint.hostHeader);
			bytes += "Authorization: Bearer ";
			bytes += endpoint.token;
			bytes += "\r\n";
			appendField("User-Agent", "emeraude-mcp-relay");
			appendField("Connection", "close");

			for ( const auto & [name, value] : request.headers )
			{
				appendField(name, value);
			}

			if ( request.method == "POST" )
			{
				appendField("Content-Length", std::to_string(request.body.size()));
			}

			bytes += "\r\n";
			bytes += request.body;

			return bytes;
		}
	}

	Exchange::Exchange (Key /*key*/, asio::io_context & ioContext, const Endpoint & endpoint, const ExchangeRequest & request, ExchangeHandlers handlers) noexcept
		: m_socket{ioContext},
		m_idleTimer{ioContext},
		m_serverEndpoint{serverEndpointOf(endpoint)},
		m_requestBytes{requestBytesOf(endpoint, request)},
		m_parser{limitsFor(request.maxBodyBytes)},
		m_handlers{std::make_shared< ExchangeHandlers >(std::move(handlers))},
		m_idleTimeout{request.idleTimeout}
	{

	}

	std::shared_ptr< Exchange >
	Exchange::start (asio::io_context & ioContext, const Endpoint & endpoint, const ExchangeRequest & request, ExchangeHandlers handlers) noexcept
	{
		/* NOTE: the token comes from a file and the MCP header values from the client's messages: every field is
		 * checked, a CR or an LF would end the header section and smuggle a request. */
		if ( !Network::HTTPHeaders::isFieldValueValid(endpoint.token) || !Network::HTTPHeaders::isFieldValueValid(endpoint.hostHeader) )
		{
			Logging::error(ClassId, "The token or the host of the discovery file holds a forbidden character: nothing is sent.");

			return nullptr;
		}

		for ( const auto & [name, value] : request.headers )
		{
			if ( !Network::HTTPHeaders::isFieldNameValid(name) || !Network::HTTPHeaders::isFieldValueValid(value) )
			{
				Logging::error(ClassId, "The header '" + name + "' would carry a forbidden character: the message is not sent.");

				return nullptr;
			}
		}

		asio::error_code ec;
		static_cast< void >(asio::ip::make_address(endpoint.address, ec));

		if ( ec || endpoint.port == 0 )
		{
			Logging::error(ClassId, "The endpoint '" + endpoint.address + "' is not a numeric address: nothing is sent.");

			return nullptr;
		}

		auto exchange = std::make_shared< Exchange >(Key{}, ioContext, endpoint, request, std::move(handlers));
		exchange->connect();

		return exchange;
	}

	void
	Exchange::cancel () noexcept
	{
		this->finish(ExchangeEnd::Cancelled);
	}

	void
	Exchange::connect () noexcept
	{
		asio::error_code ec;

		/* NOTE: a socket private to this process from its creation (a program started meanwhile inherits nothing). */
		if ( !Network::openPrivately(m_socket, m_serverEndpoint.protocol(), ec) )
		{
			Logging::error(ClassId, "A socket could not be opened (" + ec.message() + ").");

			/* NOTE: onEnd is never called from start() itself: the caller registers the exchange first. */
			asio::post(m_socket.get_executor(), [self = this->shared_from_this()] {
				self->finish(ExchangeEnd::Refused);
			});

			return;
		}

		this->armIdleTimer();

		m_socket.async_connect(m_serverEndpoint, [self = this->shared_from_this()] (const asio::error_code & error) {
			if ( self->m_finished )
			{
				return;
			}

			if ( error )
			{
				self->finish(ExchangeEnd::Refused);

				return;
			}

			self->m_connected = true;
			self->write();
		});
	}

	void
	Exchange::write () noexcept
	{
		asio::async_write(m_socket, asio::buffer(m_requestBytes), [self = this->shared_from_this()] (const asio::error_code & error, std::size_t /*bytes*/) {
			if ( self->m_finished )
			{
				return;
			}

			if ( error )
			{
				self->finish(ExchangeEnd::Broken);

				return;
			}

			self->armIdleTimer();
			self->read();
		});
	}

	void
	Exchange::read () noexcept
	{
		m_socket.async_read_some(asio::buffer(m_buffer), [self = this->shared_from_this()] (const asio::error_code & error, std::size_t bytes) {
			if ( self->m_finished )
			{
				return;
			}

			if ( error )
			{
				/* NOTE: "Connection: close": the end of the connection may be the end of a body read until close. */
				self->deliver(error == asio::error::eof ? self->m_parser.finish() : Network::HTTPResponseParser::Result::Failure);

				if ( !self->m_finished )
				{
					self->finish(ExchangeEnd::Broken);
				}

				return;
			}

			self->armIdleTimer();
			self->deliver(self->m_parser.feed(self->m_buffer.data(), bytes));

			if ( !self->m_finished )
			{
				self->read();
			}
		});
	}

	void
	Exchange::deliver (Network::HTTPResponseParser::Result result) noexcept
	{
		/* NOTE: a handler may end this exchange (the client is gone: Relay::stop() cancels it). finish() then lets the
		 * handlers go: held here, the running one and the decoder it feeds are not destroyed under its feet. */
		const auto handlers = m_handlers;

		if ( handlers == nullptr )
		{
			return;
		}

		if ( !m_headersDelivered && m_parser.headersComplete() )
		{
			m_headersDelivered = true;

			if ( handlers->onHeaders )
			{
				const auto & response = m_parser.response();

				handlers->onHeaders(response.codeResponse(), response.value("content-type"));
			}
		}

		if ( m_finished )
		{
			return;
		}

		if ( auto & body = m_parser.body(); !body.empty() )
		{
			const auto chunk = std::exchange(body, std::string{});

			if ( handlers->onBody )
			{
				handlers->onBody(chunk);
			}
		}

		/* cppcheck-suppress knownConditionTrueFalse ; onBody() may have ended this exchange (Relay::stop()). */
		if ( m_finished )
		{
			return;
		}

		switch ( result )
		{
			case Network::HTTPResponseParser::Result::Complete :
				this->finish(ExchangeEnd::Complete);
				break;

			case Network::HTTPResponseParser::Result::Failure :
				this->finish(ExchangeEnd::Broken);
				break;

			case Network::HTTPResponseParser::Result::NeedMoreData :
				break;
		}
	}

	void
	Exchange::armIdleTimer () noexcept
	{
		if ( m_idleTimeout.count() <= 0 )
		{
			return;
		}

		m_idleTimer.expires_after(m_idleTimeout);
		m_idleTimer.async_wait([self = this->shared_from_this()] (const asio::error_code & error) {
			/* NOTE: a re-arm cancels the previous wait (operation_aborted). */
			if ( error || self->m_finished )
			{
				return;
			}

			self->finish(self->m_connected ? ExchangeEnd::TimedOut : ExchangeEnd::Refused);
		});
	}

	void
	Exchange::finish (ExchangeEnd end) noexcept
	{
		if ( m_finished )
		{
			return;
		}

		m_finished = true;

		asio::error_code ec;
		m_idleTimer.cancel();
		m_socket.shutdown(asio::ip::tcp::socket::shutdown_both, ec);
		m_socket.close(ec);

		/* NOTE: the handler may drop the owner's last reference: the pending completions still hold this exchange. */
		if ( const auto handlers = std::exchange(m_handlers, nullptr); handlers != nullptr && handlers->onEnd )
		{
			handlers->onEnd(end);
		}
	}
}
