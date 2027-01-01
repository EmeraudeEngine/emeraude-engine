/*
 * src/Graphics/Material/StoreMaterial.hpp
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
#include <memory>
#include <optional>
#include <string>
#include <string_view>

/* Forward declarations. */
namespace EmEn
{
	namespace Resources
	{
		class AbstractServiceProvider;
	}

	namespace Graphics::Material
	{
		class Interface;
	}
}

namespace EmEn::Graphics::Material
{
	/**
	 * @brief Returns whether a class of material can be named by a file of the data stores (a mesh, a ground, a scene).
	 * @param classId The class identifier, as the "MaterialType" key writes it.
	 * @return bool
	 */
	[[nodiscard]]
	bool isStoreMaterial (std::string_view classId) noexcept;

	/**
	 * @brief Returns a material of the store, from its class and its name.
	 * @param serviceProvider A reference to the service provider.
	 * @param classId The class identifier.
	 * @param name The name of the material. An unknown one gives the default material of the class, with a warning.
	 * @return std::shared_ptr< Interface > nullptr for a class no file can name.
	 */
	[[nodiscard]]
	std::shared_ptr< Interface > getStoreMaterial (Resources::AbstractServiceProvider & serviceProvider, std::string_view classId, const std::string & name) noexcept;

	/**
	 * @brief Finds the class of a material given by its name alone: a file of the store, or a material the
	 * application made and gave to the resources.
	 * @note Reads the file: for a name given without its class (a console command), never per frame.
	 * @param serviceProvider A reference to the service provider.
	 * @param name The name of the material.
	 * @return std::optional< std::string_view > The class identifier (for a file, StandardResource when its content says
	 * nothing else). std::nullopt when no material a file can name bears that name.
	 */
	[[nodiscard]]
	std::optional< std::string_view > storeMaterialClass (Resources::AbstractServiceProvider & serviceProvider, const std::string & name) noexcept;
}
