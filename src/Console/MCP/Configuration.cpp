/*
 * src/Console/MCP/Configuration.cpp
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

#include "Configuration.hpp"

/* STL inclusions. */
#include <algorithm>

namespace EmEn::Console::MCP
{
	namespace
	{
		/**
		 * @brief Returns whether a character may appear in a client name.
		 * @param character The character.
		 * @return bool
		 */
		[[nodiscard]]
		constexpr
		bool
		isClientNameCharacter (char character) noexcept
		{
			return ( character >= 'a' && character <= 'z' ) || ( character >= 'A' && character <= 'Z' ) || ( character >= '0' && character <= '9' ) || character == '_' || character == '-';
		}
	}

	bool
	Configuration::covers (std::string_view listedPath, std::string_view consolePath) noexcept
	{
		if ( !consolePath.starts_with(listedPath) )
		{
			return false;
		}

		/* "Core.Window" must not cover "Core.WindowService.resize": only the same path or a dotted child. */
		return consolePath.size() == listedPath.size() || consolePath[listedPath.size()] == '.';
	}

	bool
	Configuration::isExposed (std::string_view consolePath) const noexcept
	{
		if ( m_exposedPaths.empty() || !covers(EngineTreeRoot, consolePath) )
		{
			return true;
		}

		return std::ranges::any_of(m_exposedPaths, [consolePath] (const std::string & listedPath) {
			return covers(listedPath, consolePath);
		});
	}

	bool
	Configuration::isValidClientName (std::string_view name) noexcept
	{
		if ( name.empty() || name.size() > MaxClientNameLength )
		{
			return false;
		}

		return std::ranges::all_of(name, isClientNameCharacter);
	}

	std::string
	Configuration::clientNameFrom (std::string_view applicationName) noexcept
	{
		std::string name;

		for ( const auto character : applicationName )
		{
			if ( name.size() == MaxClientNameLength )
			{
				break;
			}

			if ( isClientNameCharacter(character) )
			{
				name += character;
			}
		}

		if ( name.empty() )
		{
			name = "emeraude";
		}

		return name;
	}
}
