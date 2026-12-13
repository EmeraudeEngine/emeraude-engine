/*
 * tools/mcp-relay/Relay.cpp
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

#include "Relay.hpp"

/* STL inclusions. */
#include <algorithm>
#include <functional>
#include <limits>
#include <new>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "FastJSON.hpp"
#include "IO/IO.hpp"
#include "Logging/Logging.hpp"
#include "SSEDecoder.hpp"

namespace EmEn::MCPRelay
{
	using namespace Base;

	namespace
	{
		/* JSON-RPC error codes. */
		constexpr int ParseErrorCode{-32700};
		constexpr int InvalidRequestCode{-32600};
		constexpr int MethodNotFoundCode{-32601};
		constexpr int InternalErrorCode{-32603};

		/**
		 * @brief Returns a member of a JSON object, a null value for anything else (never jsoncpp's assertion).
		 * @param node The node.
		 * @param key The member's name.
		 * @return const Json::Value &
		 */
		[[nodiscard]]
		const Json::Value &
		member (const Json::Value & node, const char * key) noexcept
		{
			static const Json::Value Null{Json::nullValue};

			if ( !node.isObject() || !node.isMember(key) )
			{
				return Null;
			}

			return node[key];
		}

		/**
		 * @brief Returns a string member, empty for anything else.
		 * @param node The node.
		 * @param key The member's name.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		stringMember (const Json::Value & node, const char * key) noexcept
		{
			return FastJSON::asValue< std::string >(member(node, key)).value_or(std::string{});
		}

		/**
		 * @brief Returns the id of a message, when it can be echoed (a string or an integer), else null.
		 * @param message The message.
		 * @return Json::Value
		 */
		[[nodiscard]]
		Json::Value
		echoableId (const Json::Value & message) noexcept
		{
			const auto & id = member(message, "id");

			return id.isString() || id.isIntegral() ? id : Json::Value{Json::nullValue};
		}

		/**
		 * @brief Returns the modern era's protocol version a message declares in its `_meta`, empty for the handshake era.
		 * @param message The message.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		modernVersionOf (const Json::Value & message) noexcept
		{
			return stringMember(member(member(message, "params"), "_meta"), Relay::MetaProtocolVersionKey);
		}

		/**
		 * @brief Returns whether a media type is the given one, parameters ignored.
		 * @param contentType The Content-Type value.
		 * @param mediaType The media type, lowercase.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isMediaType (std::string contentType, std::string_view mediaType) noexcept
		{
			std::ranges::transform(contentType, contentType.begin(), [] (char character) {
				return character >= 'A' && character <= 'Z' ? static_cast< char >(character - 'A' + 'a') : character;
			});

			return contentType.starts_with(mediaType);
		}
	}

	Relay::Relay (std::filesystem::path discoveryFile, std::string name) noexcept
		: m_pollTimer{m_ioContext},
		m_firstVerdictTimer{m_ioContext},
		m_discoveryFile{std::move(discoveryFile)},
		m_name{std::move(name)}
	{

	}

	int
	Relay::run () noexcept
	{
		m_workGuard.emplace(asio::make_work_guard(m_ioContext));

		Logging::info(ClassId, "Relaying stdio to the MCP server described in " + IO::toU8String(m_discoveryFile) + '.');

		const auto started = m_reader.start(
			[this] (std::string line, bool tooLong) {
				asio::post(m_ioContext, [this, movedLine = std::move(line), tooLong] {
					this->onClientLine(movedLine, tooLong);
				});
			},
			[this] {
				asio::post(m_ioContext, [this] {
					Logging::info(ClassId, "The client closed the standard input: the relay ends.");

					this->stop(0);
				});
			}
		);

		if ( !started )
		{
			return 1;
		}

		asio::post(m_ioContext, [this] {
			this->poll();
		});

		m_firstVerdictTimer.expires_after(FirstVerdictTimeout);
		m_firstVerdictTimer.async_wait([this] (const asio::error_code & error) {
			if ( error || m_stopping )
			{
				return;
			}

			this->concludeFirstVerdict();
		});

		static_cast< void >(m_ioContext.run());

		m_reader.stop();

		return m_exitCode;
	}

	void
	Relay::onClientLine (const std::string & line, bool tooLong) noexcept
	{
		if ( m_stopping )
		{
			return;
		}

		/* NOTE: held until the relay knows whether the application runs (FirstVerdictTimeout): the client's first
		 * initialize then reaches the application when it runs. */
		if ( !m_firstVerdictReached )
		{
			m_earlyLines.emplace_back(line, tooLong);

			/* NOTE: posted after the lines already queued: the queue never exceeds MaxPendingMessages, and the verdict
			 * never calls back into this function. */
			if ( m_earlyLines.size() == MaxPendingMessages )
			{
				asio::post(m_ioContext, [this] {
					this->concludeFirstVerdict();
				});
			}

			return;
		}

		this->handleClientLine(line, tooLong);
	}

	void
	Relay::handleClientLine (const std::string & line, bool tooLong) noexcept
	{
		if ( m_stopping )
		{
			return;
		}

		if ( tooLong )
		{
			this->sendError(Json::Value{Json::nullValue}, InvalidRequestCode, "The message is longer than the relay accepts (8 MiB): refused.");

			return;
		}

		if ( std::ranges::all_of(line, [] (char character) { return character == ' ' || character == '\t' || character == '\r'; }) )
		{
			return;
		}

		const auto parsed = FastJSON::getRootFromString(line, 64, true);

		if ( !parsed.has_value() )
		{
			this->sendError(Json::Value{Json::nullValue}, ParseErrorCode, "Parse error: the line is not a JSON document.");

			return;
		}

		const auto & message = *parsed;

		if ( message.isArray() )
		{
			this->sendError(Json::Value{Json::nullValue}, InvalidRequestCode, "JSON-RPC batches are not supported.");

			return;
		}

		if ( !message.isObject() || stringMember(message, "jsonrpc") != "2.0" )
		{
			this->sendError(echoableId(message), InvalidRequestCode, "Not a JSON-RPC 2.0 message.");

			return;
		}

		if ( !message.isMember("method") )
		{
			/* NOTE: an answer of the client: the server never asks it anything (no sampling, no elicitation). */
			Logging::warning(ClassId, "A message of the client that is not a request was ignored.");

			return;
		}

		if ( !message["method"].isString() )
		{
			if ( message.isMember("id") )
			{
				this->sendError(echoableId(message), InvalidRequestCode, "'method' must be a string.");
			}

			return;
		}

		this->onClientMessage(message, line);
	}

	void
	Relay::onClientMessage (const Json::Value & message, std::string raw) noexcept
	{
		if ( stringMember(message, "method") == "notifications/initialized" )
		{
			m_clientInitialized = true;
		}

		if ( m_present && m_endpoint.has_value() )
		{
			this->forward(message, std::move(raw));
		}
		else
		{
			this->answerWhileAway(message);
		}
	}

	void
	Relay::answerWhileAway (const Json::Value & message) noexcept
	{
		/* A notification needs no answer, and has no one to go to. */
		if ( !message.isMember("id") )
		{
			return;
		}

		const auto id = echoableId(message);

		if ( !modernVersionOf(message).empty() )
		{
			/* NOTE: the modern era is relayed, not imitated (owner decision 2026-12-12). */
			this->sendError(id, InternalErrorCode, this->awayText());

			return;
		}

		const auto method = stringMember(message, "method");

		Json::Value answer{Json::objectValue};
		answer["jsonrpc"] = "2.0";
		answer["id"] = id;

		if ( method == "initialize" )
		{
			const auto requested = stringMember(member(message, "params"), "protocolVersion");
			const auto known = std::ranges::any_of(HandshakeVersions, [&requested] (const char * version) {
				return requested == version;
			});

			m_negotiatedVersion = known ? requested : std::string{HandshakeVersions.front()};

			Json::Value result{Json::objectValue};
			result["protocolVersion"] = m_negotiatedVersion;
			result["capabilities"]["tools"]["listChanged"] = true;
			result["serverInfo"]["name"] = this->name();
			result["serverInfo"]["title"] = this->name() + " (not running)";
			result["serverInfo"]["version"] = m_endpoint.has_value() && !m_endpoint->version.empty() ? m_endpoint->version : std::string{"0"};
			result["instructions"] = this->awayText() + " The application's own instructions are given when a client connects: reconnect this server once the application runs to read them.";

			answer["result"] = std::move(result);
		}
		else if ( method == "ping" )
		{
			answer["result"] = Json::Value{Json::objectValue};
		}
		else if ( method == "tools/list" )
		{
			answer["result"]["tools"] = Json::Value{Json::arrayValue};
		}
		else if ( method == "tools/call" )
		{
			Json::Value text{Json::objectValue};
			text["type"] = "text";
			text["text"] = this->awayText();

			answer["result"]["content"] = Json::Value{Json::arrayValue};
			answer["result"]["content"].append(std::move(text));
			answer["result"]["isError"] = true;
		}
		else
		{
			this->sendError(id, MethodNotFoundCode, "Method not found: " + method + " (" + this->name() + " is not running).");

			return;
		}

		this->send(answer);
	}

	void
	Relay::forward (const Json::Value & message, std::string raw) noexcept
	{
		/* NOTE: the caller forwards only while the application is present, which sets the endpoint; checked anyway. */
		if ( !m_endpoint.has_value() )
		{
			this->answerWhileAway(message);

			return;
		}

		const auto hasId = message.isMember("id");

		if ( m_pending.size() >= MaxPendingMessages )
		{
			if ( hasId )
			{
				this->sendError(echoableId(message), InternalErrorCode, "The relay already waits for 64 answers of the application: refused.");
			}

			return;
		}

		const auto method = stringMember(message, "method");
		const auto modernVersion = modernVersionOf(message);

		ExchangeRequest request;
		request.method = "POST";
		request.headers.emplace_back("Content-Type", "application/json");
		request.headers.emplace_back("Accept", "application/json, text/event-stream");

		if ( !modernVersion.empty() )
		{
			/* NOTE: the modern era carries in headers what the body says (the server refuses a mismatch). */
			request.headers.emplace_back("MCP-Protocol-Version", encodeHeaderValue(modernVersion));
			request.headers.emplace_back("Mcp-Method", encodeHeaderValue(method));

			if ( const auto & toolName = member(member(message, "params"), "name"); method == "tools/call" && toolName.isString() )
			{
				request.headers.emplace_back("Mcp-Name", encodeHeaderValue(FastJSON::asValue< std::string >(toolName).value_or(std::string{})));
			}
		}
		else if ( method != "initialize" && !m_negotiatedVersion.empty() )
		{
			request.headers.emplace_back("MCP-Protocol-Version", m_negotiatedVersion);
		}

		request.body = std::move(raw);
		request.maxBodyBytes = MaxAnswerBytes;

		/* The answer's state, shared by the handlers of its exchange. */
		struct AnswerState final
		{
			std::string contentType;
			std::string body;
			std::unique_ptr< SSEDecoder > decoder;
			int status{0};
		};

		const auto key = m_nextKey++;
		auto state = std::make_shared< AnswerState >();

		ExchangeHandlers handlers;
		handlers.onHeaders = [this, state] (int status, const std::string & contentType) {
			state->status = status;
			state->contentType = contentType;

			if ( isMediaType(contentType, "text/event-stream") )
			{
				state->decoder = std::make_unique< SSEDecoder >(MaxAnswerBytes, [this] (std::string data) {
					this->sendText(std::move(data));
				});
			}
		};
		handlers.onBody = [state] (std::string_view bytes) {
			if ( state->decoder != nullptr )
			{
				state->decoder->feed(bytes);

				if ( state->decoder->takeOverflow() )
				{
					Logging::warning(ClassId, "An event of the application's stream was larger than the relay accepts: dropped.");
				}
			}
			else
			{
				state->body.append(bytes);
			}
		};
		handlers.onEnd = [this, key, state] (ExchangeEnd end) {
			this->conclude(key, end, state->status, state->contentType, state->body);
		};

		auto exchange = Exchange::start(m_ioContext, *m_endpoint, request, std::move(handlers));

		if ( exchange == nullptr )
		{
			if ( hasId )
			{
				this->sendError(echoableId(message), InternalErrorCode, "The message could not be sent to the application (see the relay's log).");
			}

			return;
		}

		m_pending.emplace(key, PendingMessage{.exchange = std::move(exchange), .message = message});
	}

	void
	Relay::conclude (uint64_t key, ExchangeEnd end, int status, const std::string & contentType, const std::string & answer) noexcept
	{
		const auto pendingIt = m_pending.find(key);

		if ( pendingIt == m_pending.end() )
		{
			return;
		}

		const auto message = std::move(pendingIt->second.message);
		m_pending.erase(pendingIt);

		if ( m_stopping || end == ExchangeEnd::Cancelled )
		{
			return;
		}

		if ( end == ExchangeEnd::Refused || ( end == ExchangeEnd::Complete && status == 401 ) )
		{
			this->concludeNotTaken(message, end == ExchangeEnd::Complete);

			return;
		}

		if ( end == ExchangeEnd::Complete )
		{
			this->concludeAnswered(message, status, contentType, answer);

			return;
		}

		if ( message.isMember("id") )
		{
			this->sendError(echoableId(message), InternalErrorCode, this->name() + " closed the connection before answering (it may have stopped).");
		}
	}

	void
	Relay::concludeNotTaken (const Json::Value & message, bool tokenRefused) noexcept
	{
		/* NOTE: nothing was executed: the application went away (or came back with a new token) since the last poll. Its
		 * stream ends with it; the message is answered as while it is away. */
		Logging::info(ClassId, std::string{"The application did not take a message ("} + ( tokenRefused ? "token refused" : "no connection" ) + "): it is looked for again.");

		if ( m_eventStream != nullptr )
		{
			const auto stream = m_eventStream;
			stream->cancel();
		}
		else
		{
			this->setApplicationPresent(false);
		}

		this->answerWhileAway(message);
	}

	void
	Relay::concludeAnswered (const Json::Value & message, int status, const std::string & contentType, const std::string & answer) noexcept
	{
		if ( isMediaType(contentType, "application/json") && !answer.empty() )
		{
			if ( stringMember(message, "method") == "initialize" )
			{
				this->captureNegotiatedVersion(answer);
			}

			this->sendText(answer);

			return;
		}

		/* A notification's 202, or an answer already sent event by event. */
		if ( status == 202 || isMediaType(contentType, "text/event-stream") )
		{
			return;
		}

		if ( message.isMember("id") )
		{
			this->sendError(echoableId(message), InternalErrorCode, this->name() + "'s MCP server answered HTTP " + std::to_string(status) + " without a JSON-RPC answer.");
		}
	}

	void
	Relay::captureNegotiatedVersion (const std::string & answer) noexcept
	{
		const auto parsed = FastJSON::getRootFromString(answer, 64, true);

		if ( !parsed.has_value() )
		{
			return;
		}

		if ( auto version = stringMember(member(*parsed, "result"), "protocolVersion"); !version.empty() )
		{
			m_negotiatedVersion = std::move(version);
		}
	}

	void
	Relay::poll () noexcept
	{
		if ( m_stopping || m_eventStream != nullptr )
		{
			return;
		}

		std::string reason;
		auto endpoint = readDiscoveryFile(m_discoveryFile, reason);

		if ( !endpoint.has_value() )
		{
			if ( reason != m_lastAwayReason )
			{
				Logging::info(ClassId, "Waiting for the application: " + reason + '.');

				m_lastAwayReason = std::move(reason);
			}

			m_endpoint.reset();
			this->setApplicationPresent(false);
			this->concludeFirstVerdict();
			this->schedulePoll();

			return;
		}

		ExchangeRequest request;
		request.method = "GET";
		request.headers.emplace_back("Accept", "text/event-stream");
		request.idleTimeout = StreamIdleTimeout;
		request.maxBodyBytes = std::numeric_limits< uint64_t >::max();

		/* The stream's state, shared by the handlers of its exchange. */
		struct StreamState final
		{
			Endpoint endpoint;
			std::unique_ptr< SSEDecoder > decoder;
			int status{0};
			bool accepted{false};
		};

		auto state = std::make_shared< StreamState >();
		state->endpoint = *endpoint;

		ExchangeHandlers handlers;
		handlers.onHeaders = [this, state] (int status, const std::string & contentType) {
			state->status = status;

			if ( status != 200 || !isMediaType(contentType, "text/event-stream") )
			{
				return;
			}

			state->accepted = true;
			state->decoder = std::make_unique< SSEDecoder >(MaxAnswerBytes, [this] (std::string data) {
				/* NOTE: a client of the handshake era is told nothing before it said it is initialized. */
				if ( m_clientInitialized )
				{
					this->sendText(std::move(data));
				}
			});

			this->eventStreamAccepted(state->endpoint);
		};
		handlers.onBody = [state] (std::string_view bytes) {
			if ( state->decoder != nullptr )
			{
				state->decoder->feed(bytes);
			}
		};
		handlers.onEnd = [this, state] (ExchangeEnd end) {
			this->eventStreamEnded(state->accepted, state->status, end);
		};

		m_eventStream = Exchange::start(m_ioContext, *endpoint, request, std::move(handlers));

		if ( m_eventStream == nullptr )
		{
			this->concludeFirstVerdict();
			this->schedulePoll();
		}
	}

	void
	Relay::eventStreamAccepted (const Endpoint & endpoint) noexcept
	{
		m_endpoint = endpoint;
		m_lastAwayReason.clear();

		if ( !endpoint.clientName.empty() )
		{
			m_discoveredName = endpoint.clientName;
		}

		Logging::info(ClassId, "Connected to " + this->name() + " on " + endpoint.hostHeader + '.');

		this->setApplicationPresent(true);
		this->concludeFirstVerdict();
	}

	void
	Relay::eventStreamEnded (bool accepted, int status, ExchangeEnd end) noexcept
	{
		m_eventStream.reset();

		if ( accepted )
		{
			Logging::info(ClassId, this->name() + " went away (" + std::string{end == ExchangeEnd::TimedOut ? "silent for 45 s" : "its stream ended"} + ").");
		}
		else
		{
			std::string why{"the discovery file names a server that does not answer"};

			if ( status == 401 )
			{
				why = "the application refused the token of its discovery file (a file left by an earlier run?)";
			}
			else if ( status != 0 )
			{
				why = "the application answered HTTP " + std::to_string(status);
			}

			if ( why != m_lastAwayReason )
			{
				Logging::info(ClassId, "Waiting for the application: " + why + '.');

				m_lastAwayReason = std::move(why);
			}
		}

		m_endpoint.reset();
		this->setApplicationPresent(false);
		this->concludeFirstVerdict();
		this->schedulePoll();
	}

	void
	Relay::concludeFirstVerdict () noexcept
	{
		if ( m_firstVerdictReached )
		{
			return;
		}

		m_firstVerdictReached = true;
		m_firstVerdictTimer.cancel();

		/* NOTE: moved out first: a held line may lead to a stop, which must not find the container being iterated. */
		const auto earlyLines = std::move(m_earlyLines);
		m_earlyLines.clear();

		for ( const auto & [line, tooLong] : earlyLines )
		{
			this->handleClientLine(line, tooLong);
		}
	}

	void
	Relay::schedulePoll () noexcept
	{
		if ( m_stopping )
		{
			return;
		}

		m_pollTimer.expires_after(PollInterval);
		m_pollTimer.async_wait([this] (const asio::error_code & error) {
			if ( error || m_stopping )
			{
				return;
			}

			this->poll();
		});
	}

	void
	Relay::setApplicationPresent (bool present) noexcept
	{
		if ( present == m_present )
		{
			return;
		}

		m_present = present;

		/* NOTE: the tools appear or vanish with the application: a client that is told reads tools/list again. */
		if ( m_clientInitialized && !m_stopping )
		{
			Json::Value notification{Json::objectValue};
			notification["jsonrpc"] = "2.0";
			notification["method"] = "notifications/tools/list_changed";

			this->send(notification);
		}
	}

	void
	Relay::send (const Json::Value & message) noexcept
	{
		this->sendText(FastJSON::stringify(message));
	}

	void
	Relay::sendText (std::string json) noexcept
	{
		if ( m_stopping )
		{
			return;
		}

		if ( !writeLineToStandardOutput(toSingleLine(std::move(json))) )
		{
			Logging::info(ClassId, "The client closed the standard output: the relay ends.");

			this->stop(1);
		}
	}

	void
	Relay::sendError (const Json::Value & id, int code, const std::string & text) noexcept
	{
		Json::Value error{Json::objectValue};
		error["jsonrpc"] = "2.0";
		error["id"] = id;
		error["error"]["code"] = code;
		error["error"]["message"] = text;

		this->send(error);
	}

	void
	Relay::stop (int exitCode) noexcept
	{
		if ( m_stopping )
		{
			return;
		}

		m_stopping = true;
		m_exitCode = exitCode;

		m_pollTimer.cancel();
		m_firstVerdictTimer.cancel();

		if ( m_eventStream != nullptr )
		{
			const auto stream = std::move(m_eventStream);
			stream->cancel();
		}

		/* NOTE: a cancel ends in conclude(), which erases its entry: cancel from a copy. */
		std::vector< std::shared_ptr< Exchange > > exchanges;
		exchanges.reserve(m_pending.size());

		for ( const auto & [key, pending] : m_pending )
		{
			exchanges.push_back(pending.exchange);
		}

		for ( const auto & exchange : exchanges )
		{
			exchange->cancel();
		}

		m_workGuard.reset();
	}

	const std::string &
	Relay::name () const noexcept
	{
		static const std::string Fallback{"The application"};

		if ( !m_name.empty() )
		{
			return m_name;
		}

		return m_discoveredName.empty() ? Fallback : m_discoveredName;
	}

	std::string
	Relay::awayText () const noexcept
	{
		return this->name() + " is not running, or its AI assistant connection is switched off. Open it (or switch the connection on): its tools then appear here by themselves.";
	}
}
