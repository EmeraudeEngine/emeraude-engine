/*
 * tools/mcp-relay/Endpoint.cpp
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

#include "Endpoint.hpp"

/* STL inclusions. */
#include <algorithm>
#include <system_error>

/* Third-party inclusions. */
#include "asio.hpp"
#include "Network/asio_throw_exception.hpp" // IWYU pragma: always_keep
#include "json/json.h"

/* Local inclusions. */
#include "FastJSON.hpp"
#include "IO/IO.hpp"
#include "Network/URI.hpp"
#include "Network/Hostname.hpp"
#include "Network/URIDomain.hpp"
#include "String.hpp"

namespace EmEn::MCPRelay
{
	using namespace Base;

	namespace
	{
		/**
		 * @brief Returns the numeric loopback address a host names, nothing for any other host.
		 * @param host The host of the URL, brackets of an IPv6 literal included or not.
		 * @return std::optional< asio::ip::address >
		 */
		[[nodiscard]]
		std::optional< asio::ip::address >
		loopbackAddressOf (std::string host) noexcept
		{
			if ( host.size() >= 2 && host.front() == '[' && host.back() == ']' )
			{
				host = host.substr(1, host.size() - 2);
			}

			if ( host == "localhost" )
			{
				return asio::ip::make_address_v4("127.0.0.1");
			}

			asio::error_code ec;
			auto address = asio::ip::make_address(host, ec);

			if ( ec || !address.is_loopback() )
			{
				return std::nullopt;
			}

			return address;
		}
	}

	std::optional< Endpoint >
	parseDiscovery (const std::string & content, std::string & reason) noexcept
	{
		const auto root = FastJSON::getRootFromString(content, 8, true);

		if ( !root.has_value() || !root->isObject() )
		{
			reason = "the discovery file is not a JSON object";

			return std::nullopt;
		}

		const auto url = FastJSON::getValue< std::string >(*root, "url");
		const auto token = FastJSON::getValue< std::string >(*root, "token");

		if ( !url.has_value() || !token.has_value() || token->empty() )
		{
			reason = R"(the discovery file has no "url" or no "token")";

			return std::nullopt;
		}

		const Network::URI uri{*url};

		if ( uri.empty() || uri.scheme() != "http" )
		{
			reason = "the discovery file's url is not an http:// URL";

			return std::nullopt;
		}

		const auto port = uri.uriDomain().port();

		if ( port == 0 || port > 65535 )
		{
			reason = "the discovery file's url has no valid port";

			return std::nullopt;
		}

		/* NOTE: hostname().name(), not host(): host() appends the port ("127.0.0.1:17778"). */
		const auto address = loopbackAddressOf(uri.uriDomain().hostname().name());

		if ( !address.has_value() )
		{
			/* NOTE: the relay speaks cleartext HTTP: the token must never leave the machine. */
			reason = "the discovery file's url is not a loopback address (refused: the token would travel in clear)";

			return std::nullopt;
		}

		Endpoint endpoint;
		endpoint.address = address->to_string();
		endpoint.port = static_cast< uint16_t >(port);
		endpoint.hostHeader = ( address->is_v6() ? '[' + endpoint.address + ']' : endpoint.address ) + ':' + std::to_string(port);
		endpoint.target = uri.encodedPath().empty() ? std::string{"/"} : uri.encodedPath();
		endpoint.token = *token;
		endpoint.clientName = FastJSON::getValue< std::string >(*root, "clientName").value_or(std::string{});
		endpoint.version = FastJSON::getValue< std::string >(*root, "version").value_or(std::string{});

		return endpoint;
	}

	std::optional< Endpoint >
	readDiscoveryFile (const std::filesystem::path & filepath, std::string & reason) noexcept
	{
		std::error_code ec;

		if ( !std::filesystem::is_regular_file(filepath, ec) )
		{
			reason = "no discovery file (the application is closed, or its AI assistant connection is off)";

			return std::nullopt;
		}

		const auto bytes = std::filesystem::file_size(filepath, ec);

		if ( ec || bytes > MaxDiscoveryFileBytes )
		{
			reason = "the discovery file cannot be sized or is too large";

			return std::nullopt;
		}

		std::string content;

		if ( !IO::fileGetContents(filepath, content) )
		{
			reason = "the discovery file cannot be read";

			return std::nullopt;
		}

		return parseDiscovery(content, reason);
	}

	std::string
	encodeHeaderValue (std::string_view value) noexcept
	{
		const auto plain = !value.empty() && value.front() != ' ' && value.back() != ' ' && std::ranges::all_of(value, [] (char character) {
			return character >= 0x20 && character <= 0x7E;
		});

		if ( plain )
		{
			return std::string{value};
		}

		return "=?base64?" + String::encodeBase64(value) + "?=";
	}

	std::string
	toSingleLine (std::string json) noexcept
	{
		std::ranges::replace(json, '\r', ' ');
		std::ranges::replace(json, '\n', ' ');

		return json;
	}
}
