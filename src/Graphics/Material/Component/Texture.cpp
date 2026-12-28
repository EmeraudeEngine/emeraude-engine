/*
 * src/Graphics/Material/Component/Texture.cpp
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

#include "Texture.hpp"

/* STL inclusions. */
#include <cstdint>
#include <sstream>
#include <string>
#include <utility>

/* Local inclusions. */
#include "Graphics/GPUTextureSet.hpp"
#include "Graphics/ImageResource.hpp"
#include "Graphics/TextureResource/AnimatedTexture2D.hpp"
#include "Graphics/TextureResource/StoreTexture.hpp"
#include "Graphics/TextureResource/Texture1D.hpp"
#include "Graphics/TextureResource/Texture2D.hpp"
#include "Graphics/TextureResource/Texture3D.hpp"
#include "Graphics/TextureResource/TextureCubemap.hpp"
#include "Graphics/Types.hpp"
#include "Resources/Container.hpp"
#include "Resources/ResourceTrait.hpp"
#include "Resources/Types.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics::Material::Component
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Saphir;

	bool
	Texture::hasExpectedColorSpace (const std::string & variableName, const std::shared_ptr< TextureResource::Abstract > & texture, PixelFactory::Channel sourceChannel) noexcept
	{
		if ( texture == nullptr )
		{
			TraceError{ClassId} << "No texture resource for the material variable '" << variableName << "' !";

			return false;
		}

		/* NOTE: The default stand-in, and an alpha read (linear in every format), fit either colour space. */
		if ( texture->name() == Resources::Default || sourceChannel == PixelFactory::Channel::Alpha )
		{
			return true;
		}

		const bool expectsSRGB = variableName.ends_with("Color");

		if ( texture->isSRGB() == expectsSRGB )
		{
			return true;
		}

		TraceError{ClassId} <<
			"The texture '" << texture->name() << "' is " << ( texture->isSRGB() ? "sRGB" : "linear" ) << ", "
			"the material variable '" << variableName << "' samples a " << ( expectsSRGB ? "colour (sRGB)" : "data (linear)" ) << " texture ! "
			"Request it with TextureResource::getStoreTexture(), or create it with that colour space.";

		return false;
	}

	Texture::Texture (const char * samplerName, std::string variableName, const SurfaceDefinition::TextureDeclaration & declaration, Resources::AbstractServiceProvider & serviceProvider) noexcept
		: m_samplerName{samplerName},
		m_variableName{std::move(variableName)},
		m_UVWScale{declaration.UVWScale},
		m_UVWOffset{declaration.UVWOffset},
		m_UVWChannel{declaration.UVWChannel},
		m_sourceChannel{declaration.sourceChannel},
		m_alphaEnabled{declaration.alphaEnabled}
	{
		/* NOTE: The colour space is part of the texture's IDENTITY (owner decision 2026-10-14): the definition asks for it
		 * from the component, the variable samples it by its name. The two must agree. */
		if ( declaration.usage.sRGB != m_variableName.ends_with("Color") )
		{
			TraceError{ClassId} <<
				"The texture '" << declaration.resourceName << "' is declared " << ( declaration.usage.sRGB ? "sRGB" : "linear" ) << ", "
				"the material variable '" << m_variableName << "' samples the other colour space !";

			return;
		}

		m_textureResource = findStoreTexture(declaration.kind, declaration.resourceName, declaration.usage, serviceProvider);

		if ( m_textureResource == nullptr )
		{
			TraceError{ClassId} << "Unable to find " << to_cstring(declaration.kind) << " '" << declaration.resourceName << "' !";

			return;
		}

		/* NOTE: Make a copy for the texture interface smart-point. */
		m_texture = m_textureResource;
	}

	std::shared_ptr< TextureResource::Abstract >
	Texture::findStoreTexture (FillingType fillingType, const std::string & resourceName, const TextureResource::Usage & usage, Resources::AbstractServiceProvider & serviceProvider) noexcept
	{
		/* NOTE: A PACKED texture (graphics § 39) is no store file: the material's planner created it with its own
		 * identity (colour space, normal flip), which the usage of one of its readers does not change — the opacity
		 * reads the A of an sRGB albedo, and alpha is linear in every format. */
		/* NOTE: The same for a GPU-ready texture (graphics § 40): the planner created it with the identity its purpose
		 * gives. */
		if ( fillingType == FillingType::Texture && (resourceName.starts_with(PackRecipe::NamePrefix) || resourceName.starts_with(GPUTextureSet::NamePrefix)) )
		{
			auto * container = serviceProvider.container< TextureResource::Texture2D >();

			if ( container == nullptr || !container->isResourceExists(resourceName) )
			{
				TraceError{ClassId} << "The packed or GPU texture '" << resourceName << "' was not created by its material !";

				return nullptr;
			}

			return container->getResource(resourceName);
		}

		switch ( fillingType )
		{
			case FillingType::Gradient :
				return TextureResource::getStoreTexture(*serviceProvider.container< TextureResource::Texture1D >(), resourceName, usage);

			case FillingType::Texture :
				return TextureResource::getStoreTexture(*serviceProvider.container< TextureResource::Texture2D >(), resourceName, usage);

			case FillingType::VolumeTexture :
				return TextureResource::getStoreTexture(*serviceProvider.container< TextureResource::Texture3D >(), resourceName, usage);

			case FillingType::Cubemap :
				return TextureResource::getStoreTexture(*serviceProvider.container< TextureResource::TextureCubemap >(), resourceName, usage);

			case FillingType::AnimatedTexture :
				return TextureResource::getStoreTexture(*serviceProvider.container< TextureResource::AnimatedTexture2D >(), resourceName, usage);

			case FillingType::Value :
			case FillingType::Color :
			case FillingType::None :
			case FillingType::AlphaChannelAsValue :
			case FillingType::Automatic :
				break;
		}

		Tracer::error(ClassId, "Invalid texture type !");

		return nullptr;
	}

	bool
	Texture::create (Renderer & renderer, uint32_t & binding, const std::stop_token & stopToken) noexcept
	{
		m_binding = binding++;

		/* NOTE: A texture component must have the texture interface! */
		if ( m_texture == nullptr )
		{
			return false;
		}

		/* NOTE: A texture component can only create a texture
		 * on hardware if a texture resource is used. */
		if ( m_textureResource != nullptr )
		{
			if ( m_textureResource->isCreated() )
			{
				return true;
			}

			return m_textureResource->createTexture(renderer, stopToken);
		}

		return m_texture->isCreated();
	}

	Key
	Texture::textureType () const noexcept
	{
		using namespace Saphir::Keys;

		switch ( m_texture->type() )
		{
			case Vulkan::TextureType::Texture1D :
				return GLSL::Sampler1D;

			case Vulkan::TextureType::Texture2D :
				return GLSL::Sampler2D;

			case Vulkan::TextureType::Texture3D :
				return GLSL::Sampler3D;

			case Vulkan::TextureType::TextureCube :
				return GLSL::SamplerCube;

			case Vulkan::TextureType::Texture1DArray :
				return GLSL::Sampler1DArray;

			case Vulkan::TextureType::Texture2DArray :
				return GLSL::Sampler2DArray;

			case Vulkan::TextureType::TextureCubeArray :
				return GLSL::SamplerCubeArray;
		}

		Tracer::error(ClassId, "Unable to determine texture type !");

		return nullptr;
	}

	std::ostream &
	operator<< (std::ostream & out, const Texture & obj)
	{
		return out << Texture::ClassId << "." "\n"
			"Texture uniform name: " << obj.m_samplerName << "\n"
			"Variable name: " << obj.m_variableName << "\n"
			"Texture type (component level): " << obj.textureType() << "\n"
			"Is volumetric texture ? (component level): " << ( obj.isVolumetricTexture() ? "yes" : "no" ) << "\n"
			"Texture resource name: " << ( obj.m_textureResource != nullptr ? obj.m_textureResource->name() : "N/A (TextureInterface)" ) << "\n"
			"UVW scale: " << obj.m_UVWScale << "\n"
			"Alpha channel enabled: " << ( obj.m_alphaEnabled ? "yes" : "no" ) << "\n"
			"Binding point : " << obj.m_binding << "\n";
	}

	std::string
	to_string (const Texture & obj) noexcept
	{
		std::stringstream output;

		output << obj;

		return output.str();
	}
}
