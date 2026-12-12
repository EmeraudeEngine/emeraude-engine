/*
 * tools/mcp-relay/main.cpp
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

/* STL inclusions. */
#include <cstddef>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

/* Local inclusions. */
#include "emeraude_platform.hpp"
#include "IO/IO.hpp"
#include "Logging/Logging.hpp"
#include "Relay.hpp"
#include "StandardStreams.hpp"

#if IS_WINDOWS
	#include "String.hpp"
#endif

namespace
{
	constexpr auto LogTag{"MCPRelay"};

	constexpr auto Usage{
		"Usage: emeraude-mcp-relay <discovery file> [--name <name>]\n"
		"Relays an MCP client speaking stdio (one JSON-RPC message per line) to the MCP server of an application built on\n"
		"Emeraude-Engine, across its restarts. <discovery file> is the ABSOLUTE path of the file the application writes\n"
		"while its MCP server runs (mcp-endpoint.json in its configuration directory). --name is the name announced while\n"
		"the application is closed. Logs go to the standard error."
	};

	/**
	 * @brief Runs the relay from the arguments, UTF-8.
	 * @param arguments The arguments, the program's name excluded.
	 * @return int The exit code: the relay's, 2 for wrong arguments.
	 */
	int
	runFromArguments (const std::vector< std::string > & arguments) noexcept
	{
		/* NOTE: before any log: the default sink would write Info to the standard output, the protocol's channel. */
		EmEn::MCPRelay::sendLogsToStandardError();

		std::string discoveryFile;
		std::string name;

		for ( std::size_t index = 0; index < arguments.size(); ++index )
		{
			const auto & argument = arguments[index];

			if ( argument == "--help" || argument == "-h" )
			{
				EmEn::Base::Logging::info(LogTag, Usage);

				return 0;
			}

			if ( argument == "--name" )
			{
				if ( index + 1 >= arguments.size() )
				{
					EmEn::Base::Logging::error(LogTag, std::string{"--name needs a value.\n"} + Usage);

					return 2;
				}

				name = arguments[++index];

				continue;
			}

			if ( argument.starts_with("--") || !discoveryFile.empty() )
			{
				EmEn::Base::Logging::error(LogTag, "Unexpected argument '" + argument + "'.\n" + Usage);

				return 2;
			}

			discoveryFile = argument;
		}

		const auto discoveryPath = EmEn::Base::IO::u8path(discoveryFile);

		if ( discoveryFile.empty() || !discoveryPath.is_absolute() )
		{
			EmEn::Base::Logging::error(LogTag, std::string{"The discovery file must be given by its ABSOLUTE path.\n"} + Usage);

			return 2;
		}

		EmEn::MCPRelay::ignoreBrokenPipeSignal();

		EmEn::MCPRelay::Relay relay{discoveryPath, name};

		return relay.run();
	}
}

#if IS_WINDOWS
/* NOTE: wmain(): the arguments in UTF-16, whatever the ANSI code page (a user name with an accent in the path). */
int
wmain (int argc, wchar_t * argv[])
{
	std::vector< std::string > arguments;

	if ( argc > 1 && argv != nullptr )
	{
		for ( const wchar_t * wide : std::span{argv, static_cast< std::size_t >(argc)}.subspan(1) )
		{
			const std::wstring_view view{wide};

			arguments.emplace_back(EmEn::Base::String::utf16ToUTF8(std::u16string{view.begin(), view.end()}));
		}
	}

	return runFromArguments(arguments);
}
#else
int
main (int argc, char * argv[])
{
	std::vector< std::string > arguments;

	if ( argc > 1 && argv != nullptr )
	{
		for ( const char * argument : std::span{argv, static_cast< std::size_t >(argc)}.subspan(1) )
		{
			arguments.emplace_back(argument);
		}
	}

	return runFromArguments(arguments);
}
#endif
