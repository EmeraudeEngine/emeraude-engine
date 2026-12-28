/*
 * src/Graphics/Material/SurfaceDefinition.cpp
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

#include "SurfaceDefinition.hpp"

/* STL inclusions. */
#include <algorithm>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "FastJSON.hpp"
#include "Graphics/Material/Component/Texture.hpp"
#include "Graphics/Material/Helpers.hpp"
#include "Math/Base.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics::Material
{
	using namespace Base;
	using Component::Texture;

	namespace
	{
		/** @brief The components which are only ever a texture, with the key of their block. */
		constexpr std::array< std::pair< const char *, ComponentType >, 7 > Maps{{
			{ReflectivityMapString, ComponentType::ReflectivityMap},
			{ClearCoatRoughnessString, ComponentType::ClearCoatRoughness},
			{ClearCoatNormalString, ComponentType::ClearCoatNormal},
			{SpecularColorString, ComponentType::SpecularColor},
			{IridescenceThicknessString, ComponentType::IridescenceThickness},
			{VolumeThicknessString, ComponentType::VolumeThickness},
			{SheenRoughnessString, ComponentType::SheenRoughness}
		}};
	}

	const SurfaceDefinition::Component SurfaceDefinition::EmptyComponent{};

	bool
	SurfaceDefinition::readComponent (const Json::Value & data, ComponentType type, std::string_view materialName) noexcept
	{
		m_materialName = materialName;

		switch ( type )
		{
			case ComponentType::Albedo : return this->readAlbedo(data);
			case ComponentType::Roughness : return this->readRoughness(data);
			case ComponentType::Metalness : return this->readMetalness(data);
			case ComponentType::Normal : return this->readNormal(data);
			case ComponentType::Displacement : return this->readHeight(data);
			case ComponentType::Reflection : return this->readReflection(data);
			case ComponentType::Refraction : return this->readRefraction(data);
			case ComponentType::AutoIllumination : return this->readAutoIllumination(data);
			case ComponentType::Opacity : return this->readOpacity(data);
			case ComponentType::AmbientOcclusion : return this->readAmbientOcclusion(data);
			case ComponentType::ClearCoat : return this->readClearCoat(data);
			case ComponentType::Subsurface : return this->readSubsurface(data);
			case ComponentType::Sheen : return this->readSheen(data);
			case ComponentType::Anisotropy : return this->readAnisotropy(data);
			case ComponentType::Transmission : return this->readTransmission(data);
			case ComponentType::Iridescence : return this->readIridescence(data);
			default :
				break;
		}

		for ( const auto & [key, mapType] : Maps )
		{
			if ( mapType == type )
			{
				return this->readMap(data, key, type) != BlockResult::Refused;
			}
		}

		TraceError{ClassId} << "The component " << to_cstring(type) << " is not one a material definition declares by itself !";

		return false;
	}

	bool
	SurfaceDefinition::usesTexture () const noexcept
	{
		return std::ranges::any_of(m_components, [] (const Component & component) {
			return component.filling == Filling::Texture;
		});
	}

	bool
	SurfaceDefinition::read (const Json::Value & data, std::string_view materialName) noexcept
	{
		*this = SurfaceDefinition{};
		m_materialName = materialName;

		/* NOTE: The order is the one the standard material always read in; a refusal names its component. */
		const std::array< std::pair< bool (SurfaceDefinition::*) (const Json::Value &) noexcept, const char * >, 17 > readers{{
			{&SurfaceDefinition::readAlbedo, "albedo"},
			{&SurfaceDefinition::readRoughness, "roughness"},
			{&SurfaceDefinition::readMetalness, "metalness"},
			{&SurfaceDefinition::readNormal, "normal"},
			{&SurfaceDefinition::readHeight, "height"},
			{&SurfaceDefinition::readReflection, "reflection"},
			{&SurfaceDefinition::readRefraction, "refraction"},
			{&SurfaceDefinition::readAutoIllumination, "auto-illumination"},
			{&SurfaceDefinition::readOpacity, "opacity"},
			{&SurfaceDefinition::readAmbientOcclusion, "ambient occlusion"},
			{&SurfaceDefinition::readClearCoat, "clear coat"},
			{&SurfaceDefinition::readSubsurface, "subsurface"},
			{&SurfaceDefinition::readSheen, "sheen"},
			{&SurfaceDefinition::readAnisotropy, "anisotropy"},
			{&SurfaceDefinition::readTransmission, "transmission"},
			{&SurfaceDefinition::readIridescence, "iridescence"},
			{&SurfaceDefinition::readSpecular, "specular"}
		}};

		for ( const auto & [reader, label] : readers )
		{
			if ( !(this->*reader)(data) )
			{
				TraceError{ClassId} << "Error while parsing the " << label << " component for PBR material '" << m_materialName << "' resource from JSON file !" "\n" "Data : " << data;

				return false;
			}
		}

		/* NOTE: The maps: top-level components named after their ComponentType, never nested in a function's own block
		 * and never conditional on how that block was filled. Adding a map is adding ONE line to Maps. */
		for ( const auto & [key, type] : Maps )
		{
			if ( this->readMap(data, key, type) == BlockResult::Refused )
			{
				TraceError{ClassId} << "Error while parsing the '" << key << "' texture map for PBR material '" << m_materialName << "' resource from JSON file !";

				return false;
			}
		}

		/* The matter and the contact of the surface (optional "PhysicalMaterial" object). A refused object is reported
		 * and leaves the defaults: the material still draws. */
		static_cast< void >(m_physicalMaterial.load(data));

		this->readTopLevel(data);

		return true;
	}

	bool
	SurfaceDefinition::readTexture (ComponentType type, FillingType kind, const Json::Value & textureData) noexcept
	{
		auto & component = this->slot(type);
		auto & texture = component.texture;

		if ( !textureData.isObject() || !textureData.isMember(Texture::JKResourceName) )
		{
			TraceError{ClassId} << "There is no '" << Texture::JKResourceName << "' key in the " << to_cstring(type) << " texture of material '" << m_materialName << "' !";

			return false;
		}

		auto resourceName = FastJSON::getValue< std::string >(textureData, Texture::JKResourceName);

		if ( !resourceName.has_value() )
		{
			TraceError{ClassId} << "The key '" << Texture::JKResourceName << "' of the " << to_cstring(type) << " texture of material '" << m_materialName << "' must be a string !";

			return false;
		}

		texture = TextureDeclaration{};
		texture.resourceName = std::move(*resourceName);
		texture.kind = kind;
		texture.sourceChannel = defaultSourceChannel(type);

		/* NOTE: The colour space and the normal map flip are part of the texture's IDENTITY (owner decision
		 * 2026-10-14): the texture is requested with them. A perceptual colour (albedo, emissive...) is encoded in sRGB;
		 * "FlipNormalMapY": true converts a Direct3D-style normal map (+Y down) into the Khronos convention. */
		texture.usage.sRGB = isColor(type);
		texture.usage.normalMap = isNormalMap(type);

		if ( textureData.isMember(Texture::JKFlipNormalMapY) )
		{
			const auto flip = FastJSON::getValue< bool >(textureData, Texture::JKFlipNormalMapY);

			if ( !flip.has_value() )
			{
				TraceError{ClassId} << "The key '" << Texture::JKFlipNormalMapY << "' in Json structure must be a boolean !";

				return false;
			}

			texture.usage.flipNormalMapY = *flip;
		}

		readSamplingOptions(textureData, texture);

		component.filling = Filling::Texture;

		return true;
	}

	void
	SurfaceDefinition::readSamplingOptions (const Json::Value & textureData, TextureDeclaration & texture) noexcept
	{
		/* The optional set of texture coordinates. */
		if ( textureData.isMember(Texture::JKChannel) )
		{
			if ( const auto channel = FastJSON::asValue< uint32_t >(textureData[Texture::JKChannel]); channel.has_value() )
			{
				texture.UVWChannel = *channel;
			}
			else
			{
				TraceWarning{ClassId} <<
					"The '" << Texture::JKChannel << "' key in Json structure is not an unsigned integer ! "
					"Leaving UVW channel to 0 ...";
			}
		}

		/* The optional source colour channel (a scalar component reading a packed texture). */
		if ( textureData.isMember(Texture::JKSourceChannel) )
		{
			if ( const auto channel = FastJSON::asValue< uint32_t >(textureData[Texture::JKSourceChannel]); channel.has_value() && *channel <= 3 )
			{
				texture.sourceChannel = static_cast< PixelFactory::Channel >(*channel);
			}
			else
			{
				TraceWarning{ClassId} <<
					"The '" << Texture::JKSourceChannel << "' key in Json structure is not numeric (0:R, 1:G, 2:B, 3:A) ! "
					"Leaving the component's default source channel ...";
			}
		}

		/* The optional scale, then the offset (uv * scale + offset). A refused array leaves what it had written. */
		const auto readVector3 = [&textureData] (const char * key, Math::Vector< 3, float > & target) {
			if ( !textureData.isMember(key) )
			{
				return;
			}

			const auto & jsonNode = textureData[key];

			if ( !jsonNode.isArray() )
			{
				TraceError{ClassId} << "The '" << key << "' key must be a numeric value array ! ";

				return;
			}

			for ( uint32_t index = 0; index < 3; index++ )
			{
				const auto value = FastJSON::asValue< float >(jsonNode[index]);

				if ( !value.has_value() )
				{
					TraceError{ClassId} << "Json array #" << index << " value is not a finite number !";

					return;
				}

				target[index] = *value;
			}
		};

		readVector3(Texture::JKUVWScale, texture.UVWScale);
		readVector3(Texture::JKUVWOffset, texture.UVWOffset);

		if ( textureData.isMember(Texture::JKEnableAlpha) )
		{
			if ( const auto enabled = FastJSON::asValue< bool >(textureData[Texture::JKEnableAlpha]); enabled.has_value() )
			{
				texture.alphaEnabled = *enabled;
			}
			else
			{
				TraceError{ClassId} << "The '" << Texture::JKEnableAlpha << "' key in Json structure is not a boolean !";
			}
		}
	}

	SurfaceDefinition::BlockResult
	SurfaceDefinition::readMap (const Json::Value & data, const char * key, ComponentType type) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		/* Absent is not an error: parseComponentBase() returns true with FillingType::None. */
		if ( !parseComponentBase(data, key, fillingType, componentData, true) )
		{
			return BlockResult::Refused;
		}

		switch ( fillingType )
		{
			case FillingType::None :
				return BlockResult::Absent;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
				return this->readTexture(type, fillingType, componentData) ? BlockResult::Read : BlockResult::Refused;

			default:
				TraceError{ClassId} << "The '" << key << "' component of material '" << m_materialName << "' only takes a texture !";

				return BlockResult::Refused;
		}
	}

	bool
	SurfaceDefinition::readAlbedo (const Json::Value & data) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		/* Try "Albedo" first, fallback to "Diffuse" for the older material format. */
		const char * blockKey = AlbedoString;

		if ( !parseComponentBase(data, AlbedoString, fillingType, componentData, true) )
		{
			return false;
		}

		if ( fillingType == FillingType::None )
		{
			blockKey = DiffuseString;

			if ( !parseComponentBase(data, DiffuseString, fillingType, componentData, true) )
			{
				return false;
			}
		}

		switch ( fillingType )
		{
			case FillingType::Color :
				this->slot(ComponentType::Albedo).color = parseColorComponent(componentData);
				this->slot(ComponentType::Albedo).filling = Filling::Color;

				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
				if ( !this->readTexture(ComponentType::Albedo, fillingType, componentData) )
				{
					return false;
				}

				/* Rule 2 of the opacity contract on the ALBEDO's alpha (owner, 2026-10-05): an explicit AlphaThreshold
				 * in the albedo block selects the binary CUTOUT on the alpha the albedo texture carries. */
				m_albedo.alphaThreshold = FastJSON::getValue< float >(data[blockKey], JKAlphaThreshold);

				return true;

			case FillingType::None :
			default:
				TraceError{ClassId} << "The albedo component (mandatory) is not present or invalid in PBR material '" << m_materialName << "' resource JSON file ! Tried both 'Albedo' and 'Diffuse' keys.";

				return false;
		}
	}

	bool
	SurfaceDefinition::readRoughness (const Json::Value & data) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, RoughnessString, fillingType, componentData, true) )
		{
			return false;
		}

		auto & roughness = this->slot(ComponentType::Roughness);

		switch ( fillingType )
		{
			case FillingType::Value :
				roughness.value = parseValueComponent(componentData);
				roughness.filling = Filling::Value;

				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
				if ( !this->readTexture(ComponentType::Roughness, fillingType, componentData) )
				{
					return false;
				}

				/* NOTE: With a texture the scalar is the MULTIPLYING factor, neutral 1.0. */
				roughness.factor = FastJSON::getValue< float >(data[RoughnessString], JKValue).value_or(DefaultTextureFactor);

				return true;

			case FillingType::None :
				break;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << m_materialName << "' resource roughness component !";

				return false;
		}

		/* Fallback: the "Specular" key of the older material format, inverted. */
		if ( !parseComponentBase(data, SpecularString, fillingType, componentData, true) )
		{
			return false;
		}

		switch ( fillingType )
		{
			case FillingType::Value :
				/* Specular value → roughness (inverted): high specular = low roughness. */
				roughness.value = 1.0F - parseValueComponent(componentData);
				roughness.filling = Filling::Value;

				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
				/* A specular / gloss map read as the roughness: the sample is inverted. */
				if ( !this->readTexture(ComponentType::Roughness, fillingType, componentData) )
				{
					return false;
				}

				m_roughness.inverted = true;
				roughness.factor = FastJSON::getValue< float >(data[SpecularString], JKValue).value_or(DefaultTextureFactor);

				return true;

			case FillingType::Color :
			case FillingType::None :
			{
				/* A legacy Phong specular COLOUR, or a bare 'Shininess': the manifest's "Shininess" is an authored
				 * GLOSSINESS [0,1], roughness = 1 - glossiness (Khronos archived spec-gloss extension).
				 * ⚠️ The "F0 = specular colour" half is DELIBERATELY not applied: legacy Phong colours are highlight
				 * intensities (bright greys), read as F0 they give a near-mirror. F0 stays the dielectric default. */
				const auto shininess = FastJSON::getValue< float >(data[SpecularString], JKShininess);

				roughness.value = shininess.has_value() ? 1.0F - Math::clampToUnit(shininess.value()) : DefaultRoughness;
				roughness.filling = Filling::Value;

				return true;
			}

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << m_materialName << "' resource roughness component (from Specular fallback) !";

				return false;
		}
	}

	bool
	SurfaceDefinition::readMetalness (const Json::Value & data) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, MetalnessString, fillingType, componentData, true) )
		{
			return false;
		}

		switch ( fillingType )
		{
			case FillingType::Value :
				this->slot(ComponentType::Metalness).value = parseValueComponent(componentData);
				this->slot(ComponentType::Metalness).filling = Filling::Value;

				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
				if ( !this->readTexture(ComponentType::Metalness, fillingType, componentData) )
				{
					return false;
				}

				/* NOTE: With a texture the scalar is the MULTIPLYING factor, neutral 1.0 (the default metalness would
				 * zero the texture out). */
				this->slot(ComponentType::Metalness).factor = FastJSON::getValue< float >(data[MetalnessString], JKValue).value_or(DefaultTextureFactor);

				return true;

			case FillingType::None :
				/* The metalness is optional: a dielectric. */
				this->slot(ComponentType::Metalness).value = DefaultMetalness;
				this->slot(ComponentType::Metalness).filling = Filling::Value;

				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << m_materialName << "' resource metalness component !";

				return false;
		}
	}

	bool
	SurfaceDefinition::readNormal (const Json::Value & data) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, NormalString, fillingType, componentData, true) )
		{
			return false;
		}

		switch ( fillingType )
		{
			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
				if ( !this->readTexture(ComponentType::Normal, fillingType, componentData) )
				{
					return false;
				}

				this->slot(ComponentType::Normal).factor = FastJSON::getValue< float >(data[NormalString], JKScale).value_or(DefaultNormalScale);

				return true;

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << m_materialName << "' resource normal component !";

				return false;
		}
	}

	bool
	SurfaceDefinition::readHeight (const Json::Value & data) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, HeightString, fillingType, componentData, true) )
		{
			return false;
		}

		switch ( fillingType )
		{
			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
			{
				if ( !this->readTexture(ComponentType::Displacement, fillingType, componentData) )
				{
					return false;
				}

				const auto & block = data[HeightString];

				this->slot(ComponentType::Displacement).factor = FastJSON::getValue< float >(block, JKScale).value_or(DefaultHeightScale);

				/* Optional: the material's own layer count, and the geometry-to-parallax band of a mesh-shading surface. */
				if ( block.isMember(JKParallaxIterations) )
				{
					m_height.iterations = FastJSON::getValue< int32_t >(block, JKParallaxIterations);

					if ( !m_height.iterations.has_value() )
					{
						TraceWarning{ClassId} << "Material '" << m_materialName << "' : '" << JKParallaxIterations << "' must be an integer, ignored !";
					}
				}

				if ( block.isMember(JKParallaxHandover) )
				{
					m_height.handover = FastJSON::getValue< Math::Vector< 2, float > >(block, JKParallaxHandover);

					if ( !m_height.handover.has_value() )
					{
						TraceWarning{ClassId} << "Material '" << m_materialName << "' : '" << JKParallaxHandover << "' must be [start, end] in metres, ignored !";
					}
				}

				return true;
			}

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << m_materialName << "' resource height component !";

				return false;
		}
	}

	bool
	SurfaceDefinition::readReflection (const Json::Value & data) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, ReflectionString, fillingType, componentData, true) )
		{
			return false;
		}

		switch ( fillingType )
		{
			case FillingType::Automatic :
				/* The scene's environment cubemap, at render time. */
				m_reflection.IBLIntensity = FastJSON::getValue< float >(componentData, JKIBLIntensity).value_or(DefaultIBLIntensity);
				this->slot(ComponentType::Reflection).filling = Filling::Automatic;

				return true;

			case FillingType::Value :
				/* A reflectivity for the post-process reflections only: no cubemap.
				 * ⚠️ For a 'Value' type the block's data is the NUMBER itself. */
				this->slot(ComponentType::Reflection).value = parseValueComponent(componentData);
				this->slot(ComponentType::Reflection).filling = Filling::Value;

				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
				if ( !this->readTexture(ComponentType::Reflection, fillingType, componentData) )
				{
					return false;
				}

				/* The artistic override: the optional 'Amount' scales the mix, neutral at 1.0. */
				this->slot(ComponentType::Reflection).factor = FastJSON::getValue< float >(data[ReflectionString], JKAmount).value_or(DefaultReflectionAmount);

				return true;

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << m_materialName << "' resource reflection component !";

				return false;
		}
	}

	bool
	SurfaceDefinition::readRefraction (const Json::Value & data) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, RefractionString, fillingType, componentData, true) )
		{
			return false;
		}

		switch ( fillingType )
		{
			case FillingType::Automatic :
				/* The scene's environment cubemap, at render time. */
				m_refraction.IOR = FastJSON::getValue< float >(componentData, JKIOR).value_or(DefaultIOR);
				this->slot(ComponentType::Refraction).filling = Filling::Automatic;

				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
				if ( !this->readTexture(ComponentType::Refraction, fillingType, componentData) )
				{
					return false;
				}

				m_refraction.IOR = FastJSON::getValue< float >(data[RefractionString], JKIOR).value_or(DefaultIOR);
				this->slot(ComponentType::Refraction).factor = FastJSON::getValue< float >(data[RefractionString], JKAmount).value_or(DefaultRefractionAmount);

				return true;

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << m_materialName << "' resource refraction component !";

				return false;
		}
	}

	bool
	SurfaceDefinition::readAutoIllumination (const Json::Value & data) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, AutoIlluminationString, fillingType, componentData, true) )
		{
			return false;
		}

		switch ( fillingType )
		{
			case FillingType::Color :
				this->slot(ComponentType::AutoIllumination).color = parseColorComponent(componentData);
				this->slot(ComponentType::AutoIllumination).factor = FastJSON::getValue< float >(data[AutoIlluminationString], JKAmount).value_or(DefaultAutoIlluminationAmount);
				this->slot(ComponentType::AutoIllumination).filling = Filling::Color;

				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
				if ( !this->readTexture(ComponentType::AutoIllumination, fillingType, componentData) )
				{
					return false;
				}

				this->slot(ComponentType::AutoIllumination).factor = FastJSON::getValue< float >(data[AutoIlluminationString], JKAmount).value_or(DefaultAutoIlluminationAmount);

				return true;

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << m_materialName << "' resource auto-illumination component !";

				return false;
		}
	}

	bool
	SurfaceDefinition::readOpacity (const Json::Value & data) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, OpacityString, fillingType, componentData, true) )
		{
			return false;
		}

		switch ( fillingType )
		{
			case FillingType::Value :
				/* Rule 1: a global value is a uniform transparency (blending). */
				this->slot(ComponentType::Opacity).value = parseValueComponent(componentData);
				this->slot(ComponentType::Opacity).filling = Filling::Value;

				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
				if ( !this->readTexture(ComponentType::Opacity, fillingType, componentData) )
				{
					return false;
				}

				this->slot(ComponentType::Opacity).factor = FastJSON::getValue< float >(data[OpacityString], JKAmount).value_or(DefaultOpacity);

				/* The 3-rule contract: an explicit AlphaThreshold selects the binary CUTOUT (rule 2); without it the map
				 * is a per-pixel alpha scale (rule 3), blending. */
				m_opacity.alphaThreshold = FastJSON::getValue< float >(data[OpacityString], JKAlphaThreshold);

				return true;

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << m_materialName << "' resource opacity component !";

				return false;
		}
	}

	bool
	SurfaceDefinition::readAmbientOcclusion (const Json::Value & data) noexcept
	{
		switch ( this->readMap(data, AmbientOcclusionString, ComponentType::AmbientOcclusion) )
		{
			case BlockResult::Refused :
				return false;

			case BlockResult::Absent :
				return true;

			case BlockResult::Read :
				break;
		}

		/* NOTE: 'Amount': what multiplies the map. */
		this->slot(ComponentType::AmbientOcclusion).factor = FastJSON::getValue< float >(data[AmbientOcclusionString], JKAmount).value_or(DefaultAOIntensity);

		return true;
	}

	bool
	SurfaceDefinition::readClearCoat (const Json::Value & data) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, ClearCoatString, fillingType, componentData, true) )
		{
			return false;
		}

		switch ( fillingType )
		{
			case FillingType::Value :
				this->slot(ComponentType::ClearCoat).value = parseValueComponent(componentData);
				this->slot(ComponentType::ClearCoat).filling = Filling::Value;
				m_clearCoat.roughness = FastJSON::getValue< float >(data[ClearCoatString], JKRoughness).value_or(DefaultClearCoatRoughness);

				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
				if ( !this->readTexture(ComponentType::ClearCoat, fillingType, componentData) )
				{
					return false;
				}

				this->slot(ComponentType::ClearCoat).factor = FastJSON::getValue< float >(data[ClearCoatString], JKValue).value_or(DefaultTextureFactor);
				m_clearCoat.roughness = FastJSON::getValue< float >(data[ClearCoatString], JKRoughness).value_or(DefaultClearCoatRoughness);

				return true;

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << m_materialName << "' resource clear coat component !";

				return false;
		}
	}

	bool
	SurfaceDefinition::readSubsurface (const Json::Value & data) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, SubsurfaceString, fillingType, componentData, true) )
		{
			return false;
		}

		switch ( fillingType )
		{
			case FillingType::Value :
				this->slot(ComponentType::Subsurface).value = parseValueComponent(componentData);
				this->slot(ComponentType::Subsurface).filling = Filling::Value;
				break;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
				if ( !this->readTexture(ComponentType::Subsurface, fillingType, componentData) )
				{
					return false;
				}

				this->slot(ComponentType::Subsurface).factor = FastJSON::getValue< float >(data[SubsurfaceString], JKValue).value_or(DefaultTextureFactor);
				break;

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << m_materialName << "' resource subsurface component !";

				return false;
		}

		m_subsurface.radius = FastJSON::getValue< float >(data[SubsurfaceString], JKRadius).value_or(DefaultSubsurfaceRadius);

		{
			const auto & colorData = data[SubsurfaceString][JKColor];

			m_subsurface.color = colorData.isArray() ? parseColorComponent(colorData) : DefaultSubsurfaceColor;
		}

		/* NOTE: The thickness map is read only beside a declared subsurface; a block that is not a texture is ignored
		 * here as an absent one was (its own refusal is traced). */
		FillingType thicknessFillingType{};
		Json::Value thicknessData{};

		if ( parseComponentBase(data, SubsurfaceThicknessString, thicknessFillingType, thicknessData, true) && thicknessFillingType != FillingType::None )
		{
			return this->readTexture(ComponentType::SubsurfaceThickness, thicknessFillingType, thicknessData);
		}

		return true;
	}

	bool
	SurfaceDefinition::readSheen (const Json::Value & data) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, SheenString, fillingType, componentData, true) )
		{
			return false;
		}

		switch ( fillingType )
		{
			case FillingType::Color :
				this->slot(ComponentType::Sheen).color = parseColorComponent(componentData);
				this->slot(ComponentType::Sheen).filling = Filling::Color;
				m_sheen.roughness = FastJSON::getValue< float >(data[SheenString], JKRoughness).value_or(DefaultSheenRoughness);

				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
			{
				if ( !this->readTexture(ComponentType::Sheen, fillingType, componentData) )
				{
					return false;
				}

				const auto & colorData = data[SheenString][JKColor];

				m_sheen.color = colorData.isArray() ? parseColorComponent(colorData) : DefaultSheenColor;
				m_sheen.roughness = FastJSON::getValue< float >(data[SheenString], JKRoughness).value_or(DefaultSheenRoughness);

				return true;
			}

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << m_materialName << "' resource sheen component !";

				return false;
		}
	}

	bool
	SurfaceDefinition::readAnisotropy (const Json::Value & data) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, AnisotropyString, fillingType, componentData, true) )
		{
			return false;
		}

		switch ( fillingType )
		{
			case FillingType::Value :
				this->slot(ComponentType::Anisotropy).value = parseValueComponent(componentData);
				this->slot(ComponentType::Anisotropy).filling = Filling::Value;
				m_anisotropy.rotation = FastJSON::getValue< float >(data[AnisotropyString], JKRotation).value_or(DefaultAnisotropyRotation);

				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
				if ( !this->readTexture(ComponentType::Anisotropy, fillingType, componentData) )
				{
					return false;
				}

				this->slot(ComponentType::Anisotropy).factor = FastJSON::getValue< float >(data[AnisotropyString], JKValue).value_or(DefaultAnisotropyTextureFactor);
				m_anisotropy.rotation = FastJSON::getValue< float >(data[AnisotropyString], JKRotation).value_or(DefaultAnisotropyRotation);

				return true;

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << m_materialName << "' resource anisotropy component !";

				return false;
		}
	}

	bool
	SurfaceDefinition::readTransmission (const Json::Value & data) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, TransmissionString, fillingType, componentData, true) )
		{
			return false;
		}

		switch ( fillingType )
		{
			case FillingType::Value :
				this->slot(ComponentType::Transmission).value = parseValueComponent(componentData);
				this->slot(ComponentType::Transmission).filling = Filling::Value;
				break;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
				if ( !this->readTexture(ComponentType::Transmission, fillingType, componentData) )
				{
					return false;
				}

				this->slot(ComponentType::Transmission).factor = FastJSON::getValue< float >(data[TransmissionString], JKValue).value_or(DefaultTextureFactor);
				break;

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << m_materialName << "' resource transmission component !";

				return false;
		}

		const auto & block = data[TransmissionString];
		const auto & attenuationColorData = block[JKAttenuationColor];

		m_transmission.attenuationColor = attenuationColorData.isArray() ? parseColorComponent(attenuationColorData) : DefaultAttenuationColor;
		m_transmission.attenuationDistance = FastJSON::getValue< float >(block, JKAttenuationDistance).value_or(DefaultAttenuationDistance);
		m_transmission.thickness = FastJSON::getValue< float >(block, JKThickness).value_or(DefaultThicknessFactor);

		/* Where the transmitted light comes from: the rendered scene behind the surface on "ScreenSpace" (the grab pass),
		 * the environment cubemap otherwise. */
		m_transmission.screenSpace = FastJSON::getValue< bool >(block, JKScreenSpace).value_or(false);

		return true;
	}

	bool
	SurfaceDefinition::readIridescence (const Json::Value & data) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, IridescenceString, fillingType, componentData, true) )
		{
			return false;
		}

		switch ( fillingType )
		{
			case FillingType::Value :
				this->slot(ComponentType::Iridescence).value = parseValueComponent(componentData);
				this->slot(ComponentType::Iridescence).filling = Filling::Value;
				break;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
				if ( !this->readTexture(ComponentType::Iridescence, fillingType, componentData) )
				{
					return false;
				}

				this->slot(ComponentType::Iridescence).factor = FastJSON::getValue< float >(data[IridescenceString], JKValue).value_or(DefaultTextureFactor);
				break;

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << m_materialName << "' resource iridescence component !";

				return false;
		}

		m_iridescence.IOR = FastJSON::getValue< float >(data[IridescenceString], JKIOR).value_or(DefaultIridescenceIOR);
		m_iridescence.thicknessMin = FastJSON::getValue< float >(data[IridescenceString], JKThicknessMin).value_or(DefaultIridescenceThicknessMin);
		m_iridescence.thicknessMax = FastJSON::getValue< float >(data[IridescenceString], JKThicknessMax).value_or(DefaultIridescenceThicknessMax);

		return true;
	}

	bool
	SurfaceDefinition::readSpecular (const Json::Value & data) noexcept
	{
		/* NOTE: KHR_materials_specular. The component reads like every other one:
		 * { "Type": "Value", "Data": <factor>, "Color": [r, g, b(, a)] }. An absent component keeps the defaults (factor 1,
		 * white); anything present of the wrong shape refuses the material. */
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, SpecularKHRString, fillingType, componentData, true) )
		{
			return false;
		}

		if ( fillingType == FillingType::None )
		{
			return true;
		}

		if ( fillingType != FillingType::Value )
		{
			TraceError{ClassId} << "The '" << SpecularKHRString << "' component only takes the type 'Value' (KHR_materials_specular's factor) !";

			return false;
		}

		m_specular.factor = FastJSON::asValue< float >(componentData);

		if ( !m_specular.factor.has_value() )
		{
			TraceError{ClassId} << "The '" << SpecularKHRString << "' factor must be a finite number !";

			return false;
		}

		const auto & specularData = data[SpecularKHRString];

		if ( specularData.isMember(JKColor) )
		{
			const auto & colorData = specularData[JKColor];

			if ( !colorData.isArray() )
			{
				TraceError{ClassId} << "The '" << SpecularKHRString << "' color must be a JSON array !";

				return false;
			}

			m_specular.color = parseColorComponent(colorData);
		}

		return true;
	}

	void
	SurfaceDefinition::readTopLevel (const Json::Value & data) noexcept
	{
		/* NOTE: jsoncpp's member access aborts on anything but an object (or null). */
		if ( !data.isObject() )
		{
			return;
		}

		const auto readNumber = [&data] (const char * key, float fallback, std::optional< float > & target) {
			if ( data.isMember(key) )
			{
				target = FastJSON::getValue< float >(data, key).value_or(fallback);
			}
		};

		readNumber(DispersionString, DefaultDispersion, m_topLevel.dispersion);
		/* The material's index of refraction (KHR_materials_ior), at the TOP LEVEL: it has the last word over the one of
		 * the 'Refraction' block. */
		readNumber(JKIOR, DefaultIOR, m_topLevel.IOR);
		readNumber(EmissiveStrengthString, DefaultEmissiveStrength, m_topLevel.emissiveStrength);
		readNumber(FogResponseString, DefaultFogResponse, m_topLevel.fogResponse);
		readNumber(DoFMaskString, DefaultDoFMask, m_topLevel.DoFMask);
		readNumber(AOResponseString, DefaultAOResponse, m_topLevel.AOResponse);

		/* The visible face of light sources (a lamp's panel). Absent = a free emitter. */
		if ( data.isMember(LightFaceString) )
		{
			m_topLevel.lightFace = FastJSON::getValue< bool >(data, LightFaceString);

			if ( !m_topLevel.lightFace.has_value() )
			{
				TraceWarning{ClassId} << "The key '" << LightFaceString << "' of material '" << m_materialName << "' is not a boolean, ignored !";
			}
		}
	}
}
