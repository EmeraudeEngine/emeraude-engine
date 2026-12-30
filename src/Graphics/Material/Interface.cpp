/*
 * src/Graphics/Material/Interface.cpp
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

#include "Interface.hpp"

/* STL inclusions. */
#include <optional>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "GPURTMaterialData.hpp"
#include "Helpers.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics::Material
{
	using namespace Base;

	constexpr auto TracerTag{"MaterialInterface"};

	void
	Interface::exportRTMaterialData (GPURTMaterialData & outData) const noexcept
	{
		/* Default: gray dielectric with no textures. */
		outData = GPURTMaterialData{};
	}

	void
	Interface::collectRTTextures (std::vector< RTTextureSlot > & /*outSlots*/) const noexcept
	{
		/* Default: no textures. */
	}

	void
	Interface::exportRTTable (std::vector< float > & /*words*/) const noexcept
	{
		/* Default: no table. */
	}

	void
	Interface::collectRTArrayTextures (std::vector< std::shared_ptr< Vulkan::TextureInterface > > & /*textures*/) const noexcept
	{
		/* Default: no array texture. */
	}

	bool
	Interface::onDependenciesLoaded (const std::stop_token & stopToken) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{TracerTag} << "The material resource '" << this->name() << "' is already created !";

			return true;
		}

		/* Every dependency is loaded and nothing is on the GPU yet: the only window where a material
		 * may still change its flags after measuring a texture it depends on. */
		this->onBeforeCreation();

		if ( !this->create(this->serviceProvider().graphicsRenderer(), stopToken) )
		{
			/* NOTE: A creation the load's stop cut short is no error (the load ends abandoned, silently). */
			if ( !stopToken.stop_requested() )
			{
				TraceError{TracerTag} << "Unable to load the material resource '" << this->name() << "' into the GPU!";
			}

			return false;
		}

		this->enableFlag(IsCreated);

		return true;
	}

	void
	Interface::enableBlendingFromJson (const Json::Value & data) noexcept
	{
		const auto blendingMode = Material::getBlendingModeFromJSON(data);

		if ( blendingMode && blendingMode != BlendingMode::None )
		{
			this->enableBlending(blendingMode.value());
		}
	}
}
