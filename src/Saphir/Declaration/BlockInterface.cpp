/*
 * src/Saphir/Declaration/BlockInterface.cpp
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

#include "BlockInterface.hpp"

/* STL inclusions. */
#include <algorithm>
#include <string_view>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Saphir/Declaration/Structure.hpp"
#include "Tracer.hpp"

namespace EmEn::Saphir::Declaration
{
	using namespace Saphir::Keys;

	bool
	BlockInterface::addStructureDeclaration (Key name, const Structure & structure) noexcept
	{
		if ( name == nullptr ) [[unlikely]]
		{
			TraceError{"BlockInterface"} << "A structure declaration needs a name !";

			return false;
		}

		const std::string_view nameView{name};

		if ( std::ranges::any_of(m_structureDeclarations, [nameView] (const auto & declaration) { return declaration.first == nameView; }) )
		{
			TraceError{"BlockInterface"} << "This block interface has already declared a structure named '" << name << "' !";

			return false;
		}

		m_structureDeclarations.emplace_back(std::string{nameView}, structure);

		return true;
	}
}
