/*
 * tools/mcp-relay/Endpoint.hpp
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
#include <string>
#include <string_view>

/*
 * The MCP relay (emeraude-mcp-relay): the application's discovery file, read into the endpoint the relay talks to.
 * The engine writes the file while its MCP server runs (Console::Controller::writeMCPDiscoveryFile(): one JSON object,
 * url, port, token, pid, clientName, application, version) and removes it when the server stops.
 */
namespace EmEn::MCPRelay
{
	/** @brief The largest discovery file read (the engine writes a few hundred bytes). */
	static constexpr std::uintmax_t MaxDiscoveryFileBytes{65536};

	/**
	 * @brief Where the application's MCP server listens, and how to be let in.
	 */
	struct Endpoint final
	{
		/** @brief The loopback address to connect to, numeric ("127.0.0.1", "::1"). */
		std::string address;
		/** @brief The value of the Host header ("127.0.0.1:17778", "[::1]:17778"). */
		std::string hostHeader;
		/** @brief The request target ("/mcp"). */
		std::string target;
		/** @brief The bearer token, never logged. */
		std::string token;
		/** @brief The MCP client name the application declared (its tool-name prefix), empty when the file had none. */
		std::string clientName;
		/** @brief The application's version, empty when the file had none. */
		std::string version;
		/** @brief The TCP port. */
		uint16_t port{0};
	};

	/**
	 * @brief Reads an endpoint from the content of a discovery file.
	 * @note Refused, with the reason: not a JSON object, no "url" or no "token" string, a URL that is not
	 * "http://<host>:<port>/<path>", a host that is not a loopback address (the relay speaks cleartext HTTP: the token
	 * must never leave the machine), an empty token.
	 * @param content The file's bytes.
	 * @param reason Set to the refusal's reason (one sentence) when nothing is returned.
	 * @return std::optional< Endpoint >
	 */
	[[nodiscard]]
	std::optional< Endpoint > parseDiscovery (const std::string & content, std::string & reason) noexcept;

	/**
	 * @brief Reads the discovery file.
	 * @param filepath The absolute path of the file.
	 * @param reason Set to the reason (one sentence) when nothing is returned: no file, unreadable, too large, refused
	 * by parseDiscovery().
	 * @return std::optional< Endpoint >
	 */
	[[nodiscard]]
	std::optional< Endpoint > readDiscoveryFile (const std::filesystem::path & filepath, std::string & reason) noexcept;

	/**
	 * @brief Encodes a value for an MCP request header (Mcp-Method, Mcp-Name): kept as is when it is printable ASCII
	 * without leading or trailing space, else "=?base64?<base64 of the UTF-8 bytes>?=" (the form the engine's server
	 * decodes, Console::MCP::decodeHeaderValue()). Never carries a CR, an LF or a control character.
	 * @param value The value.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string encodeHeaderValue (std::string_view value) noexcept;

	/**
	 * @brief Puts a JSON text on one line: every CR and LF becomes a space.
	 * @note Safe for any valid JSON: a string cannot hold a raw CR or LF (they are escaped), so only the whitespace
	 * between tokens changes. The stdio transport frames one message per line.
	 * @param json The JSON text.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string toSingleLine (std::string json) noexcept;
}
