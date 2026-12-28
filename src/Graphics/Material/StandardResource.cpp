/*
 * src/Graphics/Material/StandardResource.cpp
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

#include "StandardResource.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <optional>
#include <ranges>
#include <span>
#include <sstream>
#include <stop_token>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Component/Color.hpp"
#include "Component/Interface.hpp"
#include "Component/Texture.hpp"
#include "Component/Value.hpp"
#include "EnvironmentReflection.hpp"
#include "FastJSON.hpp"
#include "GPURTMaterialData.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/CompressedImageResource.hpp"
#include "Graphics/DepthConvention.hpp"
#include "Graphics/Geometry/HeightfieldSurface.hpp"
#include "Graphics/Geometry/Interface.hpp"
#include "Graphics/Geometry/OceanSurface.hpp"
#include "Graphics/GPUTextureSet.hpp"
#include "Graphics/IBLTexture.hpp"
#include "Graphics/ImageResource.hpp"
#include "Graphics/ImposterAtlas.hpp"
#include "Graphics/Material/DirtyFrameRegions.hpp"
#include "Graphics/Material/Interface.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/SharedUniformBuffer.hpp"
#include "Graphics/TexturePacker.hpp"
#include "Graphics/TextureResource/Abstract.hpp"
#include "Graphics/TextureResource/Texture2D.hpp"
#include "Graphics/Types.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "Helpers.hpp"
#include "Math/Base.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/TextureName.hpp"
#include "PrimaryServices.hpp"
#include "Resources/Container.hpp"
#include "Saphir/AbstractVertexStage.hpp"
#include "Saphir/Code.hpp"
#include "Saphir/Declaration/Function.hpp"
#include "Saphir/Declaration/Sampler.hpp"
#include "Saphir/Declaration/StageOutput.hpp"
#include "Saphir/Declaration/Types.hpp"
#include "Saphir/Declaration/UniformBlock.hpp"
#include "Saphir/FragmentShader.hpp"
#include "Saphir/Generator/Abstract.hpp"
#include "Saphir/ImposterGLSL.hpp"
#include "Saphir/Keys.hpp"
#include "Saphir/LightGenerator.hpp"
#include "Saphir/Program.hpp"
#include "Saphir/SetIndexes.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/TextureInterface.hpp"

namespace EmEn::Graphics::Material
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Saphir;
	using namespace Saphir::Keys;
	using namespace Graphics::Material::Component;
	using namespace Vulkan;

	namespace
	{
		/**
		 * @brief Returns the scale a render-target source stores its luminance with: its view's pre-exposure
		 * (WorldCacheScale for a high-precision probe), 1 for a texture that is not a render target.
		 * @note Fixed at the target's construction, so it is final when the material generates its code.
		 * @param texture A reference to the source texture.
		 * @return float
		 */
		[[nodiscard]]
		float
		renderTargetScale (const TextureInterface & texture) noexcept
		{
			if ( const auto * renderTarget = texture.asRenderTarget(); renderTarget != nullptr )
			{
				return renderTarget->viewMatrices().preExposure();
			}

			return 1.0F;
		}

		/** @brief The maps of a definition a GPUTextures entry may serve, and the purpose that serves each (graphics § 40). */
		constexpr std::array< std::pair< const char *, PixelFactory::TexturePurpose >, 8 > GPUTextureMaps{{
			{AlbedoString, PixelFactory::TexturePurpose::Color},
			{OpacityString, PixelFactory::TexturePurpose::Opacity},
			{NormalString, PixelFactory::TexturePurpose::NormalGL},
			{AmbientOcclusionString, PixelFactory::TexturePurpose::AmbientOcclusion},
			{RoughnessString, PixelFactory::TexturePurpose::Roughness},
			{MetalnessString, PixelFactory::TexturePurpose::Metalness},
			{HeightString, PixelFactory::TexturePurpose::Displacement},
			{AutoIlluminationString, PixelFactory::TexturePurpose::Emission}
		}};

		/** @brief The key of a material definition naming its GPUTextures set (graphics § 40, T4). */
		constexpr auto JKTextureSet{"TextureSet"};

		/**
		 * @brief Returns whether a map of a material definition is declared as a 2D texture.
		 * @param source The material definition.
		 * @param key The map's key.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isDeclaredTexture (const Json::Value & source, const char * key) noexcept
		{
			if ( !source.isObject() || !source.isMember(key) )
			{
				return false;
			}

			const auto & block = source[key];

			return block.isObject() && block.isMember(JKData) && block[JKData].isObject() && FastJSON::getValue< std::string >(block, JKType).value_or(std::string{}) == TextureString;
		}

		/** @brief The maps of a definition the texture packer may take, and the role each one plays. */
		constexpr std::array< std::pair< const char *, ComponentType >, 6 > PackableMaps{{
			{AlbedoString, ComponentType::Albedo},
			{OpacityString, ComponentType::Opacity},
			{AmbientOcclusionString, ComponentType::AmbientOcclusion},
			{RoughnessString, ComponentType::Roughness},
			{MetalnessString, ComponentType::Metalness},
			{HeightString, ComponentType::Displacement}
		}};

		/**
		 * @brief Reads a map of a material definition the texture packer may take: a 2D store texture, not packed yet,
		 * without a normal flip.
		 * @param source The material definition.
		 * @param key The map's key.
		 * @param role The role it plays.
		 * @param images The image container.
		 * @return std::optional< PackSource >
		 */
		[[nodiscard]]
		std::optional< PackSource >
		readPackSource (const Json::Value & source, const char * key, ComponentType role, Resources::Container< ImageResource > & images) noexcept
		{
			if ( !source.isObject() || !source.isMember(key) )
			{
				return std::nullopt;
			}

			const auto & block = source[key];

			if ( !block.isObject() || !block.isMember(JKType) || !block.isMember(JKData) || FastJSON::getValue< std::string >(block, JKType).value_or(std::string{}) != TextureString )
			{
				return std::nullopt;
			}

			const auto & data = block[JKData];

			if ( !data.isObject() || FastJSON::getValue< bool >(data, Texture::JKFlipNormalMapY).value_or(false) )
			{
				return std::nullopt;
			}

			const auto name = FastJSON::getValue< std::string >(data, Texture::JKResourceName);

			if ( !name.has_value() || name->starts_with(PackRecipe::NamePrefix) || !images.isResourceExists(*name) )
			{
				return std::nullopt;
			}

			PackSource packSource{};
			packSource.role = role;

			if ( data.isMember(Texture::JKSourceChannel) )
			{
				const auto channel = FastJSON::asValue< uint32_t >(data[Texture::JKSourceChannel]);

				if ( !channel.has_value() || *channel > 3 )
				{
					return std::nullopt;
				}

				packSource.channel = static_cast< PixelFactory::Channel >(*channel);
			}

			/* NOTE: What decides where the map is read (D11): the UV set, the UV scale and the UV offset. */
			Json::Value sampling{Json::objectValue};

			for ( const auto * samplingKey : {Texture::JKChannel, Texture::JKUVWScale, Texture::JKUVWOffset} )
			{
				if ( data.isMember(samplingKey) )
				{
					sampling[samplingKey] = data[samplingKey];
				}
			}

			packSource.samplingKey = FastJSON::stringify(sampling);
			packSource.image = images.getResource(*name);

			return packSource;
		}
	}

	bool
	StandardResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		/* Default PBR material: gray dielectric with medium roughness. */
		this->setAlbedoComponent(DefaultAlbedoColor);
		this->setRoughnessComponent(DefaultRoughness);
		this->setMetalnessComponent(DefaultMetalness);

		return this->setLoadSuccess(true);
	}

	bool
	StandardResource::parseAlbedoComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		/* Try "Albedo" first, fallback to "Diffuse" for Standard material compatibility. */
		const char * blockKey = AlbedoString;

		if ( !parseComponentBase(data, AlbedoString, fillingType, componentData, true) )
		{
			return false;
		}

		if ( fillingType == FillingType::None )
		{
			blockKey = DiffuseString;

			/* Fallback: try "Diffuse" key from Standard material format. */
			if ( !parseComponentBase(data, DiffuseString, fillingType, componentData, true) )
			{
				return false;
			}
		}

		switch ( fillingType )
		{
			case FillingType::Color :
			{
				const auto color = parseColorComponent(componentData);

				if ( !this->setAlbedoComponent(color) )
				{
					return false;
				}
			}
				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
			{
				const auto result = m_components.emplace(ComponentType::Albedo, std::make_unique< Texture >(Uniform::AlbedoSampler, SurfaceAlbedoColor, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);

				/* Rule 2 of the opacity contract on the ALBEDO's alpha (owner, 2026-10-05): an explicit AlphaThreshold
				 * in the albedo block selects the binary CUTOUT on the alpha the albedo texture carries — one texture,
				 * no separate opacity map (a foliage card). Alpha test, the material STAYS OPAQUE: depth write, the
				 * G-buffer and the deferred resolve, cutout shadows and RT hits. The glTF loader's alphaMode MASK takes
				 * the same path. A dedicated Opacity component, when also declared, owns the alpha instead. */
				if ( const auto threshold = FastJSON::getValue< float >(data[blockKey], JKAlphaThreshold) )
				{
					this->enableAlphaTest(threshold.value());
				}
			}
				return true;

			case FillingType::None :
			default:
				TraceError{ClassId} << "The albedo component (mandatory) is not present or invalid in PBR material '" << this->name() << "' resource JSON file ! Tried both 'Albedo' and 'Diffuse' keys.";

				return false;
		}
	}

	bool
	StandardResource::parseRoughnessComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, RoughnessString, fillingType, componentData, true) )
		{
			return false;
		}

		switch ( fillingType )
		{
			case FillingType::Value :
			{
				const auto value = parseValueComponent(componentData);

				if ( !this->setRoughnessComponent(value) )
				{
					return false;
				}
			}
				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
			{
				const auto result = m_components.emplace(ComponentType::Roughness, std::make_unique< Texture >(Uniform::RoughnessSampler, SurfaceRoughness, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);

				/* NOTE: With a texture component the scalar is the MULTIPLYING factor — neutral 1.0. */
				this->setRoughness(FastJSON::getValue< float >(data[RoughnessString], JKValue).value_or(DefaultTextureFactor));
			}
				return true;

			case FillingType::None :
			{
				/* Fallback: try "Specular" key from Standard material format (inverted). */
				if ( !parseComponentBase(data, SpecularString, fillingType, componentData, true) )
				{
					return false;
				}

				switch ( fillingType )
				{
					case FillingType::Value :
					{
						/* Specular value → Roughness (inverted): high specular = low roughness. */
						const auto specularValue = parseValueComponent(componentData);

						if ( !this->setRoughnessComponent(1.0F - specularValue) )
						{
							return false;
						}
					}
						return true;

					case FillingType::Gradient :
					case FillingType::Texture :
					case FillingType::VolumeTexture :
					case FillingType::Cubemap :
					case FillingType::AnimatedTexture :
					{
						/* Specular texture → Roughness texture (inverted automatically). */
						const auto result = m_components.emplace(ComponentType::Roughness, std::make_unique< Texture >(Uniform::RoughnessSampler, SurfaceRoughness, componentData, fillingType, serviceProvider));

						if ( !result.second || result.first->second == nullptr )
						{
							return false;
						}

						this->enableFlag(TextureEnabled);
						this->enableFlag(UsePrimaryTextureCoordinates);

						/* Auto-invert since we're using a specular/gloss map as roughness source. */
						m_invertRoughness = true;

						/* NOTE: With a texture component the scalar is the MULTIPLYING factor — neutral 1.0. */
						this->setRoughness(FastJSON::getValue< float >(data[SpecularString], JKValue).value_or(DefaultTextureFactor));
					}
						return true;

					case FillingType::Color :
					{
						/* Legacy Phong specular COLOR (material merge, Lot 3). The canonical
						 * conversion is roughness = 1 - glossiness (Khronos archived spec-gloss
						 * extension; the manifest "Shininess" IS an authored GLOSSINESS [0,1] —
						 * the 813ea2ea contract, see StandardResource::specularExponentFromGlossiness()).
						 * ⚠️ The Khronos "F0 = specular color" half is DELIBERATELY not applied:
						 * it presumes spec-gloss-authored data where specular is a dielectric F0
						 * (~0.04). Legacy Phong colors are HIGHLIGHT intensities (bright greys) —
						 * mapped raw to F0 they read near-mirror. For a dielectric, the perceptual
						 * equivalent of a bright Phong highlight is the LOW ROUGHNESS the
						 * glossiness already provides; F0 stays the 0.04 dielectric default. */
						const auto shininessOpt = FastJSON::getValue< float >(data[SpecularString], JKShininess);

						this->setRoughnessComponent(shininessOpt.has_value() ? 1.0F - clampToUnit(shininessOpt.value()) : DefaultRoughness);
					}
						return true;

					case FillingType::None :
					{
						/* Last fallback: a bare Shininess value on the Specular component —
						 * an authored GLOSSINESS [0,1], complement = linear roughness (Lot 3). */
						const auto shininessOpt = FastJSON::getValue< float >(data[SpecularString], JKShininess);

						this->setRoughnessComponent(shininessOpt.has_value() ? 1.0F - clampToUnit(shininessOpt.value()) : DefaultRoughness);
					}
						return true;

					default:
						TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource roughness component (from Specular fallback) !";

						return false;
				}
			}

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource roughness component !";

				return false;
		}
	}

	bool
	StandardResource::parseMetalnessComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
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
			{
				const auto value = parseValueComponent(componentData);

				if ( !this->setMetalnessComponent(value) )
				{
					return false;
				}
			}
				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
			{
				const auto result = m_components.emplace(ComponentType::Metalness, std::make_unique< Texture >(Uniform::MetalnessSampler, SurfaceMetalness, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);

				/* NOTE: With a texture component the scalar is the MULTIPLYING factor — neutral 1.0
				 * (DefaultMetalness would ZERO the texture out). */
				this->setMetalness(FastJSON::getValue< float >(data[MetalnessString], JKValue).value_or(DefaultTextureFactor));
			}
				return true;

			case FillingType::None :
				/* Metalness is optional, use default (dielectric). */
				this->setMetalnessComponent(DefaultMetalness);
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource metalness component !";

				return false;
		}
	}

	bool
	StandardResource::parseNormalComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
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
			{
				const auto result = m_components.emplace(ComponentType::Normal, std::make_unique< Texture >(Uniform::NormalSampler, SurfaceNormalVector, componentData, fillingType, serviceProvider, PixelFactory::Channel::Red, true));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);

				this->setNormalScale(FastJSON::getValue< float >(data[NormalString], JKScale).value_or(DefaultNormalScale));
			}
				return true;

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource normal component !";

				return false;
		}
	}

	bool
	StandardResource::parseHeightComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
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
				const auto result = m_components.emplace(ComponentType::Displacement, std::make_unique< Texture >(Uniform::HeightSampler, SurfaceHeightValue, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);

				m_useParallaxOcclusionMapping = true;

				this->setHeightScale(FastJSON::getValue< float >(data[HeightString], JKScale).value_or(DefaultHeightScale));

				/* Optional: the material's own layer count, and the geometry-to-parallax band of a mesh-shading
				 * surface. Absent keys keep the defaults (the POMIterations setting, no band). */
				if ( data[HeightString].isMember(JKParallaxIterations) )
				{
					if ( const auto iterations = FastJSON::getValue< int32_t >(data[HeightString], JKParallaxIterations) )
					{
						this->setParallaxIterations(iterations.value());
					}
					else
					{
						TraceWarning{ClassId} << "Material '" << this->name() << "' : '" << JKParallaxIterations << "' must be an integer, ignored !";
					}
				}

				if ( data[HeightString].isMember(JKParallaxHandover) )
				{
					if ( const auto handover = FastJSON::getValue< Math::Vector< 2, float > >(data[HeightString], JKParallaxHandover) )
					{
						this->setParallaxHandover(handover->x(), handover->y());
					}
					else
					{
						TraceWarning{ClassId} << "Material '" << this->name() << "' : '" << JKParallaxHandover << "' must be [start, end] in metres, ignored !";
					}
				}
			}
				return true;

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource height component !";

				return false;
		}
	}

	bool
	StandardResource::parseReflectionComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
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
			{
				/* Use scene environment cubemap at render time. */
				this->setReflectionComponentFromEnvironmentCubemap(FastJSON::getValue< float >(componentData, JKIBLIntensity).value_or(DefaultIBLIntensity));
			}
				return true;

			case FillingType::Value :
			{
				/* Post-process only reflection: no cubemap IBL, just SSR/RTR via the G-buffer
				 * reflectivity. The scalar shares the ReflectionAmount UBO slot with the artistic
				 * override — the two are mutually exclusive by construction, this branch creates no
				 * Reflection component and the component branch never reaches here. */
				/* ⚠️ parseValueComponent, NOT getValue(componentData, "Amount"): for a Value type
				 * parseComponentBase sets componentData to the NUMBER itself
				 * (`componentData = component["Data"]`), so reading an "Amount" key out of it
				 * always failed and the authored value was silently replaced by the 0.5 fallback.
				 * The path had therefore never honoured its own parameter — which is also why the
				 * documented "publish exactly zero" opt-out did not work. Same helper the Roughness
				 * component uses for the identical shape. */
				this->setPostProcessReflectivity(parseValueComponent(componentData));
			}
				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
			{
				const auto result = m_components.emplace(ComponentType::Reflection, std::make_unique< Texture >(Uniform::ReflectionSampler, SurfaceReflectionColor, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				/* Explicitly authored cubemap: artistic intent, never replaced by SSR/RTR. */
				m_reflectionIsArtistic = true;

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);

				/* D2 artistic override: the optional Amount scales the mix; the neutral 1.0
				 * default leaves it BRDF-controlled. */
				this->setReflectionAmount(FastJSON::getValue< float >(data[ReflectionString], JKAmount).value_or(DefaultReflectionAmount));
			}
				return true;

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource reflection component !";

				return false;
		}
	}

	bool
	StandardResource::parseRefractionComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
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
			{
				/* Use scene environment cubemap at render time. */
				this->setRefractionComponentFromEnvironmentCubemap(FastJSON::getValue< float >(componentData, JKIOR).value_or(DefaultIOR));
			}
				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
			{
				const auto result = m_components.emplace(ComponentType::Refraction, std::make_unique< Texture >(Uniform::RefractionSampler, SurfaceRefractionColor, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);

				this->setIOR(FastJSON::getValue< float >(data[RefractionString], JKIOR).value_or(DefaultIOR));

				/* D2 artistic override: the optional Amount scales the mix; the neutral 1.0
				 * default leaves the blend Fresnel-controlled. */
				this->setRefractionAmount(FastJSON::getValue< float >(data[RefractionString], JKAmount).value_or(DefaultRefractionAmount));
			}
				return true;

			case FillingType::None :
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource refraction component !";

				return false;
		}
	}

	bool
	StandardResource::parseAutoIlluminationComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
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
			{
				const auto color = parseColorComponent(componentData);
				const auto amount = FastJSON::getValue< float >(data[AutoIlluminationString], JKAmount).value_or(DefaultAutoIlluminationAmount);

				if ( !this->setAutoIlluminationComponent(color, amount) )
				{
					return false;
				}
			}
				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
			{
				const auto result = m_components.emplace(ComponentType::AutoIllumination, std::make_unique< Texture >(Uniform::AutoIlluminationSampler, SurfaceAutoIlluminationColor, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);

				/* The texel is multiplied by the emissive colour: white, the identity (its default is black). */
				this->setAutoIlluminationColor(PixelFactory::White);
				this->setAutoIlluminationAmount(FastJSON::getValue< float >(data[AutoIlluminationString], JKAmount).value_or(DefaultAutoIlluminationAmount));
			}
				return true;

			case FillingType::None :
				/* AutoIllumination is optional. */
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource auto-illumination component !";

				return false;
		}
	}

	bool
	StandardResource::parseOpacityComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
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
			{
				/* Rule 1: a global value is a uniform transparency (blending). */
				const auto value = parseValueComponent(componentData);

				if ( !this->setOpacityComponent(value) )
				{
					return false;
				}
			}
				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
			{
				const auto result = m_components.emplace(ComponentType::Opacity, std::make_unique< Texture >(Uniform::OpacitySampler, SurfaceOpacityAmount, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);
				this->enableFlag(OpacityEnabled);

				this->setOpacity(FastJSON::getValue< float >(data[OpacityString], JKAmount).value_or(DefaultOpacity));

				/* Owner's 3-rule contract: an explicit AlphaThreshold key selects the binary
				 * CUTOUT mode (rule 2) — alpha test, the material STAYS OPAQUE. Without it the
				 * map is a grayscale per-pixel alpha scale (rule 3) — blending. */
				if ( const auto threshold = FastJSON::getValue< float >(data[OpacityString], JKAlphaThreshold) )
				{
					this->enableAlphaTest(threshold.value());
				}
				else
				{
					this->enableBlending(BlendingMode::Normal);
				}
			}
				return true;

			case FillingType::None :
				/* Opacity is optional. */
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource opacity component !";

				return false;
		}
	}

	bool
	StandardResource::parseAmbientOcclusionComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, AmbientOcclusionString, fillingType, componentData, true) )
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
				const auto result = m_components.emplace(ComponentType::AmbientOcclusion, std::make_unique< Texture >(Uniform::AmbientOcclusionSampler, SurfaceAmbientOcclusion, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);

				this->setAOIntensity(FastJSON::getValue< float >(data[AmbientOcclusionString], JKAmount).value_or(DefaultAOIntensity));
			}
				return true;

			case FillingType::None :
				/* AmbientOcclusion is optional. */
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource ambient occlusion component !";

				return false;
		}
	}

	bool
	StandardResource::parseReflectivityMapComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		if ( !parseComponentBase(data, ReflectivityMapString, fillingType, componentData, true) )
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
				const auto result = m_components.emplace(ComponentType::ReflectivityMap, std::make_unique< Texture >(Uniform::ReflectivityMapSampler, SurfaceReflectivityMap, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);
			}
				return true;

			case FillingType::None :
				/* ReflectivityMap is optional. */
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource reflectivity map component !";

				return false;
		}
	}

	bool
	StandardResource::parseClearCoatComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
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
			{
				const auto factor = parseValueComponent(componentData);
				const auto roughness = FastJSON::getValue< float >(data[ClearCoatString], JKRoughness).value_or(DefaultClearCoatRoughness);

				if ( !this->setClearCoatComponent(factor, roughness) )
				{
					return false;
				}
			}
				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
			{
				const auto result = m_components.emplace(ComponentType::ClearCoat, std::make_unique< Texture >(Uniform::ClearCoatSampler, SurfaceClearCoatFactor, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);

				this->setClearCoatFactor(FastJSON::getValue< float >(data[ClearCoatString], JKValue).value_or(1.0F));
				this->setClearCoatRoughness(FastJSON::getValue< float >(data[ClearCoatString], JKRoughness).value_or(DefaultClearCoatRoughness));

				/* NOTE: ClearCoatRoughness and ClearCoatNormal are companion MAPS and are read
				 * uniformly with every other one — see parseTextureMapComponent(). They used to be
				 * parsed HERE, inside this Texture branch only, so a clear coat declared as a
				 * scalar Value silently dropped its roughness map. */
			}
				return true;

			case FillingType::None :
				/* ClearCoat is optional. */
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource clear coat component !";

				return false;
		}
	}

	bool
	StandardResource::parseSubsurfaceComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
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
			{
				const auto intensity = parseValueComponent(componentData);
				const auto radius = FastJSON::getValue< float >(data[SubsurfaceString], JKRadius).value_or(DefaultSubsurfaceRadius);
				const auto & colorData = data[SubsurfaceString][JKColor];
				const auto color = colorData.isArray() ? parseColorComponent(colorData) : DefaultSubsurfaceColor;

				if ( !this->setSubsurfaceComponent(intensity, radius, color) )
				{
					return false;
				}

				/* Check for separate SubsurfaceThickness texture. */
				FillingType thicknessFillingType{};
				Json::Value thicknessData{};

				if ( parseComponentBase(data, SubsurfaceThicknessString, thicknessFillingType, thicknessData, true) && thicknessFillingType != FillingType::None )
				{
					const auto thicknessResult = m_components.emplace(ComponentType::SubsurfaceThickness, std::make_unique< Texture >(Uniform::SubsurfaceThicknessSampler, SurfaceSubsurfaceThickness, thicknessData, thicknessFillingType, serviceProvider));

					if ( !thicknessResult.second || thicknessResult.first->second == nullptr )
					{
						return false;
					}

					this->enableFlag(TextureEnabled);
					this->enableFlag(UsePrimaryTextureCoordinates);
				}
			}
				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
			{
				const auto result = m_components.emplace(ComponentType::Subsurface, std::make_unique< Texture >(Uniform::SubsurfaceSampler, SurfaceSubsurfaceIntensity, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);

				this->setSubsurfaceIntensity(FastJSON::getValue< float >(data[SubsurfaceString], JKValue).value_or(1.0F));
				this->setSubsurfaceRadius(FastJSON::getValue< float >(data[SubsurfaceString], JKRadius).value_or(DefaultSubsurfaceRadius));

				{
					const auto & colorData = data[SubsurfaceString][JKColor];
					const auto color = colorData.isArray() ? parseColorComponent(colorData) : DefaultSubsurfaceColor;
					this->setSubsurfaceColor(color);
				}

				/* Check for separate SubsurfaceThickness texture. */
				FillingType thicknessFillingType{};
				Json::Value thicknessData{};

				if ( parseComponentBase(data, SubsurfaceThicknessString, thicknessFillingType, thicknessData, true) && thicknessFillingType != FillingType::None )
				{
					const auto thicknessResult = m_components.emplace(ComponentType::SubsurfaceThickness, std::make_unique< Texture >(Uniform::SubsurfaceThicknessSampler, SurfaceSubsurfaceThickness, thicknessData, thicknessFillingType, serviceProvider));

					if ( !thicknessResult.second || thicknessResult.first->second == nullptr )
					{
						return false;
					}
				}
			}
				return true;

			case FillingType::None :
				/* Subsurface is optional. */
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource subsurface component !";

				return false;
		}
	}

	bool
	StandardResource::parseSheenComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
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
			{
				const auto color = parseColorComponent(componentData);
				const auto roughness = FastJSON::getValue< float >(data[SheenString], JKRoughness).value_or(DefaultSheenRoughness);

				if ( !this->setSheenComponent(color, roughness) )
				{
					return false;
				}
			}
				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
			{
				const auto result = m_components.emplace(ComponentType::Sheen, std::make_unique< Texture >(Uniform::SheenSampler, SurfaceSheenColor, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);

				{
					const auto & colorData = data[SheenString][JKColor];
					const auto color = colorData.isArray() ? parseColorComponent(colorData) : DefaultSheenColor;
					this->setSheenColor(color);
				}

				this->setSheenRoughness(FastJSON::getValue< float >(data[SheenString], JKRoughness).value_or(DefaultSheenRoughness));
			}
				return true;

			case FillingType::None :
				/* Sheen is optional. */
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource sheen component !";

				return false;
		}
	}

	bool
	StandardResource::parseAnisotropyComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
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
			{
				const auto anisotropy = parseValueComponent(componentData);
				const auto rotation = FastJSON::getValue< float >(data[AnisotropyString], JKRotation).value_or(DefaultAnisotropyRotation);

				if ( !this->setAnisotropyComponent(anisotropy, rotation) )
				{
					return false;
				}
			}
				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
			{
				const auto result = m_components.emplace(ComponentType::Anisotropy, std::make_unique< Texture >(Uniform::AnisotropySampler, SurfaceAnisotropy, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);

				this->setAnisotropy(FastJSON::getValue< float >(data[AnisotropyString], JKValue).value_or(0.5F));
				this->setAnisotropyRotation(FastJSON::getValue< float >(data[AnisotropyString], JKRotation).value_or(DefaultAnisotropyRotation));
			}
				return true;

			case FillingType::None :
				/* Anisotropy is optional. */
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource anisotropy component !";

				return false;
		}
	}

	bool
	StandardResource::parseTransmissionComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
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
			{
				const auto factor = parseValueComponent(componentData);
				const auto & attenuationColorData = data[TransmissionString][JKAttenuationColor];
				const auto attenuationColor = attenuationColorData.isArray() ? parseColorComponent(attenuationColorData) : DefaultAttenuationColor;
				const auto attenuationDistance = FastJSON::getValue< float >(data[TransmissionString], JKAttenuationDistance).value_or(DefaultAttenuationDistance);
				const auto thickness = FastJSON::getValue< float >(data[TransmissionString], JKThickness).value_or(DefaultThicknessFactor);

				if ( FastJSON::getValue< bool >(data[TransmissionString], JKScreenSpace).value_or(false) )
				{
					if ( !this->setTransmissionComponentFromGrabPass(factor, attenuationColor, attenuationDistance, thickness) )
					{
						return false;
					}
				}
				else
				{
					if ( !this->setTransmissionComponent(factor, attenuationColor, attenuationDistance, thickness) )
					{
						return false;
					}
				}
			}
				return true;

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
			{
				const auto result = m_components.emplace(ComponentType::Transmission, std::make_unique< Texture >(Uniform::TransmissionSampler, SurfaceTransmissionFactor, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);

				const auto & attenuationColorData = data[TransmissionString][JKAttenuationColor];
				const auto attenuationColor = attenuationColorData.isArray() ? parseColorComponent(attenuationColorData) : DefaultAttenuationColor;
				this->setAttenuationColor(attenuationColor);
				this->setAttenuationDistance(FastJSON::getValue< float >(data[TransmissionString], JKAttenuationDistance).value_or(DefaultAttenuationDistance));
				this->setThicknessFactor(FastJSON::getValue< float >(data[TransmissionString], JKThickness).value_or(DefaultThicknessFactor));
				this->setTransmissionFactor(FastJSON::getValue< float >(data[TransmissionString], JKValue).value_or(1.0F));
			}
				return true;

			case FillingType::None :
				/* Transmission is optional. */
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource transmission component !";

				return false;
		}
	}

	bool
	StandardResource::parseComponents (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
	{
		if ( !this->parseAlbedoComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the albedo component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseRoughnessComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the roughness component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseMetalnessComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the metalness component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseNormalComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the normal component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseHeightComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the height component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseReflectionComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the reflection component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseRefractionComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the refraction component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseAutoIlluminationComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the auto-illumination component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseOpacityComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the opacity component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseAmbientOcclusionComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the ambient occlusion component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseReflectivityMapComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the reflectivity map component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseClearCoatComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the clear coat component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseSubsurfaceComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the subsurface component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseSheenComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the sheen component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseAnisotropyComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the anisotropy component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseTransmissionComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the transmission component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		if ( !this->parseIridescenceComponent(data, serviceProvider) )
		{
			TraceError{ClassId} << "Error while parsing the iridescence component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return false;
		}

		return true;
	}

	bool
	StandardResource::load (const Json::Value & source) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		auto & serviceProvider = this->serviceProvider();

		/* NOTE: The GPU-ready textures (graphics § 40, L2), then the texture packing of the remaining sources (graphics § 39,
		 * L2), rewrite the definition BEFORE any texture is requested. */
		Json::Value resolved;
		const Json::Value & planned = this->planGPUTextures(source, resolved, serviceProvider) ? resolved : source;
		Json::Value packed;
		const Json::Value & data = this->planPackedTextures(planned, packed, serviceProvider) ? packed : planned;

		if ( !this->parseComponents(data, serviceProvider) )
		{
			return this->setLoadSuccess(false);
		}

		/* The matter and the contact of the surface (optional "PhysicalMaterial" object). A refused object is reported
		 * and leaves the defaults: the material still draws. */
		static_cast< void >(m_physicalMaterial.load(data));

		/* Parse optional dispersion value (simple float, not a full component). */
		if ( data.isMember(DispersionString) )
		{
			this->setDispersionComponent(FastJSON::getValue< float >(data, DispersionString).value_or(DefaultDispersion));
		}

		/* Parse optional specular component (KHR_materials_specular). */
		if ( !this->parseSpecularComponent(data) )
		{
			TraceError{ClassId} << "Error while parsing the specular component for PBR material '" << this->name() << "' resource from JSON file !" "\n" "Data : " << data;

			return this->setLoadSuccess(false);
		}

		/* ============================================================================
		 * COMPANION TEXTURE MAPS — one uniform pass, one rule.
		 *
		 * ⚠️ A feature's maps are TOP-LEVEL components named after their `ComponentType`, read
		 * here unconditionally. They are never nested inside the feature's own block and never
		 * conditional on how that block was filled. Before 2026-08-29 the format did neither
		 * consistently: `ClearCoatRoughness` was read only when `ClearCoat` itself happened to be
		 * a texture, and `ClearCoatNormal`, `SpecularColor`, `IridescenceThickness` and
		 * `VolumeThickness` had no JSON path at all — they existed only as C++ setters.
		 *
		 * ⚠️ Adding a map means adding ONE line here. Do not grow a bespoke branch inside a
		 * feature parser again.
		 * ============================================================================ */
		{
			const std::array< std::tuple< const char *, ComponentType, const char *, const char * >, 6 > textureMaps{{
				{ClearCoatRoughnessString, ComponentType::ClearCoatRoughness, Uniform::ClearCoatRoughnessSampler, SurfaceClearCoatRoughness},
				{ClearCoatNormalString, ComponentType::ClearCoatNormal, Uniform::ClearCoatNormalSampler, SurfaceClearCoatNormal},
				{SpecularColorString, ComponentType::SpecularColor, Uniform::SpecularColorSampler, SurfaceSpecularColor},
				{IridescenceThicknessString, ComponentType::IridescenceThickness, Uniform::IridescenceThicknessSampler, SurfaceIridescenceThickness},
				{VolumeThicknessString, ComponentType::VolumeThickness, Uniform::VolumeThicknessSampler, SurfaceVolumeThickness},
				{SheenRoughnessString, ComponentType::SheenRoughness, Uniform::SheenRoughnessSampler, SurfaceSheenRoughness}
			}};

			for ( const auto & [componentName, componentType, samplerName, variableName] : textureMaps )
			{
				if ( !this->parseTextureMapComponent(data, componentName, componentType, samplerName, variableName, serviceProvider) )
				{
					TraceError{ClassId} << "Error while parsing the '" << componentName << "' texture map for PBR material '" << this->name() << "' resource from JSON file !";

					return this->setLoadSuccess(false);
				}
			}
		}

		/* Material index of refraction (KHR_materials_ior), at the TOP LEVEL.
		 * ⚠️ It used to be reachable ONLY from inside the `Refraction` block, so a transmissive
		 * glass that wanted an IOR without a cubemap refraction could not declare one at all. The
		 * IOR belongs to the MATERIAL — since Aug 2026 it drives the dielectric F0 in all four
		 * ambient Fresnel branches, not just refraction. The `Refraction` block still sets it when
		 * present, and runs first, so this key has the last word when both appear. */
		if ( data.isMember(JKIOR) )
		{
			this->setIOR(FastJSON::getValue< float >(data, JKIOR).value_or(DefaultIOR));
		}

		/* Parse optional emissive strength value (KHR_materials_emissive_strength). */
		if ( data.isMember(EmissiveStrengthString) )
		{
			this->setProperty(EmissiveStrengthOffset, std::max(0.0F, FastJSON::getValue< float >(data, EmissiveStrengthString).value_or(DefaultEmissiveStrength)));
		}

		/* Optional per-material atmospheric response. Both are neutral at 1.0, so a manifest that
		 * says nothing keeps today's behaviour exactly. */
		if ( data.isMember(FogResponseString) )
		{
			this->setFogResponse(FastJSON::getValue< float >(data, FogResponseString).value_or(DefaultFogResponse));
		}

		if ( data.isMember(DoFMaskString) )
		{
			this->setDoFMask(FastJSON::getValue< float >(data, DoFMaskString).value_or(DefaultDoFMask));
		}

		if ( data.isMember(AOResponseString) )
		{
			this->setAOResponse(FastJSON::getValue< float >(data, AOResponseString).value_or(DefaultAOResponse));
		}

		/* The visible face of light sources (a lamp's panel): its emission is the lights' own. Absent = a free
		 * emitter, as before the key existed. */
		if ( data.isMember(LightFaceString) )
		{
			if ( const auto lightFace = FastJSON::getValue< bool >(data, LightFaceString); lightFace.has_value() )
			{
				this->setLightFace(lightFace.value());
			}
			else
			{
				TraceWarning{ClassId} << "The key '" << LightFaceString << "' of material '" << this->name() << "' is not a boolean, ignored !";
			}
		}

		if ( m_components.empty() )
		{
			TraceError{ClassId} << "No component could be read from PBR material '" << this->name() << "' resource JSON file !";

			return this->setLoadSuccess(false);
		}

		for ( const auto & component : std::ranges::views::values(m_components) )
		{
			if ( component->type() != Type::Texture )
			{
				continue;
			}

			if ( const auto textureResource = component->textureResource(); !this->addDependency(textureResource) )
			{
				TraceError{ClassId} << "Unable to link the texture '" << textureResource->name() << "' dependency to PBR material '" << this->name() << "' !";

				return this->setLoadSuccess(false);
			}
		}

		return this->setLoadSuccess(true);
	}

	bool
	StandardResource::create (Renderer & renderer, const std::stop_token & stopToken) noexcept
	{
		/* The renderer flushes the dynamic properties this material changes after creation. */
		m_renderer = &renderer;

		if ( m_components.empty() )
		{
			TraceError{ClassId} << "The PBR material resource '" << this->name() << "' has no component !";

			return false;
		}

		/* Component creation (optional). */
		if ( this->usingTexture() && !this->createTextureComponents(renderer, stopToken) )
		{
			return false;
		}

		/* A height map the material did not configure takes the engine-wide layer count, resolved
		 * ONCE here: it is a UBO value, so it never enters the program cache key (it used to be a
		 * GLSL literal, and a program built under one count served every later material). */
		if ( m_useParallaxOcclusionMapping && !m_parallaxIterationsSet )
		{
			const auto iterations = renderer.primaryServices().settings().getOrSetDefault< int >(GraphicsTexturePOMIterationsKey, DefaultGraphicsTexturePOMIterations);

			this->setProperty(ParallaxParametersOffset, static_cast< float >(std::clamp(iterations, 0, MaxParallaxIterations)));
		}

		const auto identifier = this->getSharedUniformBufferIdentifier();

		if ( !this->createElementInSharedBuffer(renderer, identifier) )
		{
			TraceError{ClassId} << "Unable to create the data inside the shared uniform buffer '" << identifier << "' for PBR material '" << this->name() << "' !";

			return false;
		}

		if ( !this->createDescriptorSetLayout(renderer.layoutManager(), identifier) )
		{
			TraceError{ClassId} << "Unable to create the descriptor set layout for PBR material '" << this->name() << "' !";

			return false;
		}

		if ( !this->createDescriptorSet(renderer, *m_sharedUniformBuffer->uniformBufferObject(m_sharedUBOIndex)) )
		{
			TraceError{ClassId} << "Unable to create the descriptor set for PBR material '" << this->name() << "' !";

			return false;
		}

		/* Sync each texture component's UV transform (KHR_texture_transform / JSON "UVW" keys)
		 * into its material UBO slot — the components are the single source of truth. */
		this->syncComponentUVWTransforms();

		/* Initialize the material data in the GPU. */
		if ( !this->writeEveryRegion() )
		{
			Tracer::error(ClassId, "Unable to update the initial video memory !");

			return false;
		}

		return true;
	}

	void
	StandardResource::syncComponentUVWTransforms () noexcept
	{
		/* Reported after the lock is released (no trace under a lock). */
		bool usesSecondarySet = false;
		bool overflowed = false;
		std::optional< uint32_t > unsupportedChannel;

		{
			const Base::MutexLock lock{m_propertiesAccess};

			/* Slot 0 is the identity and every component starts on it, so a material that declares no
			 * transform is bit-exact whatever it indexes. */
			for ( size_t slot = 0; slot < UVWTransformSlots; slot++ )
			{
				this->propertyAt(UVWTransformTableOffset + (slot * 4)) = 1.0F;
				this->propertyAt(UVWTransformTableOffset + (slot * 4) + 1) = 1.0F;
				this->propertyAt(UVWTransformTableOffset + (slot * 4) + 2) = 0.0F;
				this->propertyAt(UVWTransformTableOffset + (slot * 4) + 3) = 0.0F;

				this->propertyAt(UVWRotationTableOffset + (slot * 4)) = 1.0F;
				this->propertyAt(UVWRotationTableOffset + (slot * 4) + 1) = 0.0F;
				this->propertyAt(UVWRotationTableOffset + (slot * 4) + 2) = 0.0F;
				this->propertyAt(UVWRotationTableOffset + (slot * 4) + 3) = 0.0F;
			}

			for ( size_t index = 0; index < UVWIndexVectors * 4; index++ )
			{
				this->propertyAt(UVWIndexTableOffset + index) = 0.0F;
			}

			/* The texture coordinate SET of each map (glTF's TextureInfo.texCoord, JSON "Channel"), folded into the same
			 * UBO entry as its transform: bit 3 (+8) selects the secondary set, bits 0-2 the transform slot (fewer than 8
			 * slots). A VALUE, never a literal: two materials differing only in a map's set share a program (2026-10-03). */
			for ( const auto & [componentType, component] : m_components )
			{
				if ( component->type() != Component::Type::Texture )
				{
					continue;
				}

				const auto * textureComponent = static_cast< const Texture * >(component.get());

				/* A volumetric map keeps its plain 3D lookup (transformedTexCoords()). */
				if ( textureComponent->isVolumetricTexture() )
				{
					continue;
				}

				const auto channel = textureComponent->UVWChannel();

				if ( channel == 1 )
				{
					usesSecondarySet = true;
					this->propertyAt(UVWIndexTableOffset + static_cast< size_t >(componentType)) = SecondaryTextureCoordinatesBit;
				}
				else if ( channel > 1 )
				{
					unsupportedChannel = channel;
				}
			}

			/* ⚠️ EVERY texture component, not a fixed list of six. The transform belongs to the
			 * component (`Texture::UVWScale/UVWOffset/UVWRotation`), so the sheen, clear coat,
			 * specular, iridescence, transmission and volume maps all carry one — they simply had
			 * nowhere to put it. */
			size_t used = 1;

			for ( const auto & [componentType, component] : m_components )
			{
				if ( component->type() != Component::Type::Texture )
				{
					continue;
				}

				const auto * textureComponent = static_cast< const Texture * >(component.get());

				const auto scaleX = textureComponent->UVWScale()[0];
				const auto scaleY = textureComponent->UVWScale()[1];
				const auto offsetX = textureComponent->UVWOffset()[0];
				const auto offsetY = textureComponent->UVWOffset()[1];
				/* ⚠️ The trig is resolved HERE, once per material, not per fragment: the angle is a
				 * material constant, so a sin/cos in the shader would be paid on every pixel of every
				 * frame for a value that never changes. */
				const auto cosine = std::cos(textureComponent->UVWRotation());
				const auto sine = std::sin(textureComponent->UVWRotation());

				/* Slot 0 already holds the identity: a component that declares nothing keeps it. */
				if ( scaleX == 1.0F && scaleY == 1.0F && offsetX == 0.0F && offsetY == 0.0F && textureComponent->UVWRotation() == 0.0F )
				{
					continue;
				}

				/* Reuse an identical entry — the common case by a wide margin: of 1347 materials
				 * measured, 31 of the 38 declaring any transform declare exactly ONE, shared by every
				 * map they carry. */
				size_t slot = 0;

				for ( size_t candidate = 1; candidate < used; candidate++ )
				{
					if ( this->propertyAt(UVWTransformTableOffset + (candidate * 4)) == scaleX
					  && this->propertyAt(UVWTransformTableOffset + (candidate * 4) + 1) == scaleY
					  && this->propertyAt(UVWTransformTableOffset + (candidate * 4) + 2) == offsetX
					  && this->propertyAt(UVWTransformTableOffset + (candidate * 4) + 3) == offsetY
					  && this->propertyAt(UVWRotationTableOffset + (candidate * 4)) == cosine
					  && this->propertyAt(UVWRotationTableOffset + (candidate * 4) + 1) == sine )
					{
						slot = candidate;

						break;
					}
				}

				if ( slot == 0 )
				{
					if ( used >= UVWTransformSlots )
					{
						/* Reported once, and the surplus component keeps the identity: a wrong
						 * transform would be far worse than an absent one, and silence worse still. */
						overflowed = true;

						continue;
					}

					slot = used++;

					this->propertyAt(UVWTransformTableOffset + (slot * 4)) = scaleX;
					this->propertyAt(UVWTransformTableOffset + (slot * 4) + 1) = scaleY;
					this->propertyAt(UVWTransformTableOffset + (slot * 4) + 2) = offsetX;
					this->propertyAt(UVWTransformTableOffset + (slot * 4) + 3) = offsetY;

					this->propertyAt(UVWRotationTableOffset + (slot * 4)) = cosine;
					this->propertyAt(UVWRotationTableOffset + (slot * 4) + 1) = sine;
				}

				/* The set bit written above is kept: the transform slot is added to it. */
				this->propertyAt(UVWIndexTableOffset + static_cast< size_t >(componentType)) += static_cast< float >(slot);
			}
		}

		if ( usesSecondarySet )
		{
			this->enableFlag(UseSecondaryTextureCoordinates);
		}

		if ( unsupportedChannel.has_value() )
		{
			TraceWarning{ClassId} << "PBR material '" << this->name() << "' samples a map with texture coordinate set " << unsupportedChannel.value() << "; only sets 0 and 1 exist, set 0 is used.";
		}

		if ( overflowed )
		{
			TraceWarning{ClassId} <<
				"PBR material '" << this->name() << "' declares more than " << (UVWTransformSlots - 1) <<
				" distinct UV transforms; the surplus maps are sampled untransformed.";
		}

		this->markVideoMemoryDirty();
	}

	bool
	StandardResource::setComponentUVWTransform (ComponentType componentType, const Base::Math::Vector< 2, float > & scale, const Base::Math::Vector< 2, float > & offset, float rotation) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to change a component UV transform.";

			return false;
		}

		const auto componentIt = m_components.find(componentType);

		if ( componentIt == m_components.cend() || componentIt->second->type() != Component::Type::Texture )
		{
			return false;
		}

		auto * textureComponent = static_cast< Texture * >(componentIt->second.get());
		textureComponent->setUVWScale({scale[0], scale[1], 1.0F});
		textureComponent->setUVWOffset({offset[0], offset[1], 0.0F});
		textureComponent->setUVWRotation(rotation);

		return true;
	}

	bool
	StandardResource::setComponentUVWChannel (ComponentType componentType, uint32_t channel) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to change a component texture coordinate set.";

			return false;
		}

		if ( channel > 1 )
		{
			TraceWarning{ClassId} << "PBR material '" << this->name() << "': texture coordinate set " << channel << " does not exist (0 or 1).";

			return false;
		}

		const auto componentIt = m_components.find(componentType);

		if ( componentIt == m_components.cend() || componentIt->second->type() != Component::Type::Texture )
		{
			TraceWarning{ClassId} << "PBR material '" << this->name() << "' has no texture component to set a texture coordinate set on.";

			return false;
		}

		static_cast< Texture * >(componentIt->second.get())->setUVWChannel(channel);

		return true;
	}

	bool
	StandardResource::usePrimaryTextureCoordinatesOnly () noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to change the texture coordinate sets.";

			return false;
		}

		for ( auto & [componentType, component] : m_components )
		{
			if ( component->type() == Component::Type::Texture )
			{
				static_cast< Texture * >(component.get())->setUVWChannel(0);
			}
		}

		return true;
	}

	bool
	StandardResource::createTextureComponents (Renderer & renderer, const std::stop_token & stopToken) noexcept
	{
		m_textureBindings.clear();

		/* NOTE: Starts at 1 because there is the UBO in the first place. */
		uint32_t nextBinding = 1;

		/* NOTE: Walked in ComponentType order (m_components is a std::map since 2026-12-20; this loop already kept that
		 * order before): the bindings, the layout and the generated code never depend on a container's walk. */
		for ( size_t typeIndex = 0; typeIndex < MaxTextureBindings; ++typeIndex )
		{
			const auto componentType = static_cast< ComponentType >(typeIndex);
			const auto componentIt = m_components.find(componentType);

			if ( componentIt == m_components.cend() || componentIt->second == nullptr || componentIt->second->type() != Type::Texture )
			{
				continue;
			}

			auto * component = static_cast< Texture * >(componentIt->second.get());

			if ( !this->createTextureComponent(renderer, componentType, *component, nextBinding, stopToken) )
			{
				return false;
			}

			/* Check if this texture component is animated. */
			if ( const auto * texture = component->texture().get(); texture != nullptr && texture->duration() > 0 )
			{
				this->enableFlag(IsAnimated);
			}
		}

		return true;
	}

	bool
	StandardResource::createTextureComponent (Renderer & renderer, ComponentType componentType, Texture & component, uint32_t & nextBinding, const std::stop_token & stopToken) noexcept
	{
		const auto * texture = component.texture().get();
		auto * sharedBinding = m_textureBindings.end();

		if ( texture != nullptr )
		{
			sharedBinding = std::ranges::find_if(m_textureBindings, [texture] (const TextureBinding & binding) {
				return binding.leader->texture().get() == texture;
			});
		}

		const bool leads = sharedBinding == m_textureBindings.end();

		/* NOTE: create() assigns the binding it receives: a leader takes the next one (and increments it), a component
		 * sharing a texture takes its leader's (the copy's increment is dropped). */
		auto leaderBinding = leads ? 0U : sharedBinding->leader->binding();
		auto & binding = leads ? nextBinding : leaderBinding;

		if ( !component.create(renderer, binding, stopToken) )
		{
			/* NOTE: A creation the load's stop cut short is no error (the load ends abandoned, silently). */
			if ( !stopToken.stop_requested() )
			{
				TraceError{ClassId} << "Unable to create component '" << to_cstring(componentType) << "' of PBR material resource '" << this->name() << "' !";
			}

			return false;
		}

		if ( leads )
		{
			/* NOTE: In capacity: one entry at most per component type, MaxTextureBindings types. */
			m_textureBindings.push_back({.leader = &component, .readByMeshStage = componentType == ComponentType::Displacement});

			return true;
		}

		component.shareSamplerOf(*sharedBinding->leader);

		if ( componentType == ComponentType::Displacement )
		{
			sharedBinding->readByMeshStage = true;
		}

		return true;
	}

	bool
	StandardResource::planPackedTextures (const Json::Value & source, Json::Value & packed, Resources::AbstractServiceProvider & serviceProvider) const noexcept
	{
		const TexturePacker packer{serviceProvider};
		auto * images = serviceProvider.container< ImageResource >();

		if ( !packer.isEnabled() || images == nullptr )
		{
			return false;
		}

		Base::StaticVector< PackSource, PackableMaps.size() > sources;

		for ( const auto & [key, role] : PackableMaps )
		{
			/* NOTE: In capacity: one source per packable map. */
			if ( auto packSource = readPackSource(source, key, role, *images); packSource.has_value() )
			{
				sources.push_back(std::move(*packSource));
			}
		}

		const auto packedRoles = packer.pack({sources.data(), sources.size()}, this->name());

		if ( packedRoles.empty() )
		{
			return false;
		}

		/* NOTE: The definition the parsers read: each packed map reads its packed texture through its channel. */
		packed = source;

		for ( const auto & packedRole : packedRoles )
		{
			for ( const auto & [key, role] : PackableMaps )
			{
				if ( role != packedRole.role )
				{
					continue;
				}

				auto & data = packed[key][JKData];
				data[Texture::JKResourceName] = packedRole.texture->name();

				if ( role != ComponentType::Albedo )
				{
					data[Texture::JKSourceChannel] = static_cast< Json::UInt >(packedRole.channel);
				}
			}
		}

		return true;
	}

	bool
	StandardResource::planGPUTextures (const Json::Value & source, Json::Value & resolved, Resources::AbstractServiceProvider & serviceProvider) const noexcept
	{
		auto * store = serviceProvider.container< CompressedImageResource >();
		auto * textures = serviceProvider.container< TextureResource::Texture2D >();

		if ( store == nullptr || textures == nullptr || !source.isObject() )
		{
			return false;
		}

		/* The set: the "TextureSet" key, else the material's name (T4). */
		auto setName = this->name();

		if ( source.isMember(JKTextureSet) )
		{
			const auto declared = FastJSON::getValue< std::string >(source, JKTextureSet);

			if ( !declared.has_value() || declared->empty() )
			{
				TraceError{ClassId} << "The key '" << JKTextureSet << "' of the material '" << this->name() << "' must be a non-empty string: the material uses its sources.";

				return false;
			}

			setName = *declared;
		}

		const auto set = GPUTextureSet::find(*store, setName);

		if ( set.empty() )
		{
			return false;
		}

		/* L4: an entry is checked against its bake's fingerprint when its sources are present (T11). */
		const auto * images = serviceProvider.container< ImageResource >();
		const auto checkEntries = images != nullptr && serviceProvider.primaryServices().settings().getOrSetDefault< bool >(GraphicsTextureCheckGPUTexturesKey, DefaultGraphicsTextureCheckGPUTextures);
		GPUTextureSet::SourceHashes hashes;
		/* NOTE: An entry serves up to four components: each finding (an entry and its reason) is reported once — a
		 * changed source stales every component of the entry, a changed recipe only its own. */
		std::vector< std::string > reported;
		bool rewritten = false;

		for ( const auto & [key, purpose] : GPUTextureMaps )
		{
			const auto * slot = set.slot(purpose);

			/* NOTE: Only a component declared as a texture: the material decides which components exist (owner). */
			if ( slot == nullptr || !isDeclaredTexture(source, key) )
			{
				continue;
			}

			if ( checkEntries )
			{
				std::string reason;
				const auto freshness = GPUTextureSet::check(*slot, source[key][JKData], *images, hashes, reason);
				auto finding = slot->entry + '|' + reason;
				const auto firstReport = std::ranges::find(reported, finding) == reported.end();

				if ( firstReport && (freshness == GPUTextureSet::Freshness::NoFingerprint || freshness == GPUTextureSet::Freshness::Stale) )
				{
					reported.push_back(std::move(finding));
				}

				switch ( freshness )
				{
					case GPUTextureSet::Freshness::Fresh :
					case GPUTextureSet::Freshness::Unverifiable :
						break;

					case GPUTextureSet::Freshness::NoFingerprint :
						if ( firstReport )
						{
							TraceWarning{ClassId} << "Material '" << this->name() << "': the GPU texture '" << slot->entry << "' has no bake fingerprint, it cannot be checked against its sources (graphics § 40).";
						}
						break;

					case GPUTextureSet::Freshness::Stale :
						if ( firstReport )
						{
							TraceWarning{ClassId} << "Material '" << this->name() << "': the GPU texture '" << slot->entry << "' is stale (" << reason << "): what it serves for this reason uses its sources for this run. Bake it again (graphics § 40).";
						}
						continue;
				}
			}

			const auto texture = GPUTextureSet::texture(*textures, *store, *slot);

			if ( texture == nullptr )
			{
				continue;
			}

			if ( !rewritten )
			{
				resolved = source;
				rewritten = true;
			}

			auto & data = resolved[key][JKData];
			data[Texture::JKResourceName] = texture->name();
			/* NOTE: A GPU normal map is in the engine's convention already: the tool converted a Direct3D source. */
			data.removeMember(Texture::JKFlipNormalMapY);

			if ( slot->channels.channelCount == 1 )
			{
				data[Texture::JKSourceChannel] = static_cast< Json::UInt >(slot->channels.firstChannel);
			}
			else
			{
				data.removeMember(Texture::JKSourceChannel);
			}

			TraceDebug{ClassId} << "Material '" << this->name() << "': " << key << " reads the GPU texture '" << slot->entry << "'.";
		}

		return rewritten;
	}

	bool
	StandardResource::declareSource (const char * key, ComponentType type, const TextureSource & source, Json::Value block, bool enableAlpha) noexcept
	{
		if ( source.image.empty() )
		{
			TraceError{ClassId} << "Material '" << this->name() << "': the " << key << " source has no image name !";

			return false;
		}

		if ( !std::isfinite(source.uvScale.x()) || !std::isfinite(source.uvScale.y()) || !std::isfinite(source.uvOffset.x()) || !std::isfinite(source.uvOffset.y()) )
		{
			TraceError{ClassId} << "Material '" << this->name() << "': the " << key << " source has a non-finite UV scale or offset !";

			return false;
		}

		if ( m_components.contains(type) || m_declaredSources.isMember(key) )
		{
			TraceError{ClassId} << "Material '" << this->name() << "': its " << key << " component is already set !";

			return false;
		}

		/* NOTE: The JSON definition format (graphics § 40, L5): the declaration is resolved by the JSON code. */
		Json::Value data{Json::objectValue};
		data[Texture::JKResourceName] = source.image;

		if ( source.channel != PixelFactory::Channel::Red )
		{
			data[Texture::JKSourceChannel] = static_cast< Json::UInt >(source.channel);
		}

		if ( source.uvChannel != 0 )
		{
			data[Texture::JKChannel] = static_cast< Json::UInt >(source.uvChannel);
		}

		if ( source.uvScale.x() != 1.0F || source.uvScale.y() != 1.0F )
		{
			data[Texture::JKUVWScale] = Json::Value{Json::arrayValue};
			data[Texture::JKUVWScale].append(static_cast< double >(source.uvScale.x()));
			data[Texture::JKUVWScale].append(static_cast< double >(source.uvScale.y()));
			data[Texture::JKUVWScale].append(1.0);
		}

		if ( source.uvOffset.x() != 0.0F || source.uvOffset.y() != 0.0F )
		{
			data[Texture::JKUVWOffset] = Json::Value{Json::arrayValue};
			data[Texture::JKUVWOffset].append(static_cast< double >(source.uvOffset.x()));
			data[Texture::JKUVWOffset].append(static_cast< double >(source.uvOffset.y()));
			data[Texture::JKUVWOffset].append(0.0);
		}

		if ( source.flipNormalY )
		{
			data[Texture::JKFlipNormalMapY] = true;
		}

		if ( enableAlpha )
		{
			data[Texture::JKEnableAlpha] = true;
		}

		block[JKType] = TextureString;
		block[JKData] = std::move(data);
		m_declaredSources[key] = std::move(block);

		return true;
	}

	bool
	StandardResource::setTextureSet (const std::string & setName) noexcept
	{
		if ( setName.empty() )
		{
			TraceError{ClassId} << "Material '" << this->name() << "': an empty texture set name is refused !";

			return false;
		}

		m_declaredSources[JKTextureSet] = setName;

		return true;
	}

	bool
	StandardResource::setAlbedoComponent (const TextureSource & source, bool enableAlpha) noexcept
	{
		return this->declareSource(AlbedoString, ComponentType::Albedo, source, Json::Value{Json::objectValue}, enableAlpha);
	}

	bool
	StandardResource::setOpacityComponent (const TextureSource & source, float amount) noexcept
	{
		Json::Value block{Json::objectValue};
		block[JKAmount] = static_cast< double >(amount);

		return std::isfinite(amount) && this->declareSource(OpacityString, ComponentType::Opacity, source, std::move(block), false);
	}

	bool
	StandardResource::setNormalComponent (const TextureSource & source, float scale) noexcept
	{
		Json::Value block{Json::objectValue};
		block[JKScale] = static_cast< double >(scale);

		return std::isfinite(scale) && this->declareSource(NormalString, ComponentType::Normal, source, std::move(block), false);
	}

	bool
	StandardResource::setAmbientOcclusionComponent (const TextureSource & source, float intensity) noexcept
	{
		Json::Value block{Json::objectValue};
		block[JKAmount] = static_cast< double >(intensity);

		return std::isfinite(intensity) && this->declareSource(AmbientOcclusionString, ComponentType::AmbientOcclusion, source, std::move(block), false);
	}

	bool
	StandardResource::setRoughnessComponent (const TextureSource & source, float value) noexcept
	{
		Json::Value block{Json::objectValue};
		block[JKValue] = static_cast< double >(value);

		return std::isfinite(value) && this->declareSource(RoughnessString, ComponentType::Roughness, source, std::move(block), false);
	}

	bool
	StandardResource::setMetalnessComponent (const TextureSource & source, float value) noexcept
	{
		Json::Value block{Json::objectValue};
		block[JKValue] = static_cast< double >(value);

		return std::isfinite(value) && this->declareSource(MetalnessString, ComponentType::Metalness, source, std::move(block), false);
	}

	bool
	StandardResource::setHeightComponent (const TextureSource & source, float scale) noexcept
	{
		Json::Value block{Json::objectValue};
		block[JKScale] = static_cast< double >(scale);

		return std::isfinite(scale) && this->declareSource(HeightString, ComponentType::Displacement, source, std::move(block), false);
	}

	bool
	StandardResource::setAutoIlluminationComponent (const TextureSource & source, float amount) noexcept
	{
		Json::Value block{Json::objectValue};
		block[JKAmount] = static_cast< double >(amount);

		return std::isfinite(amount) && this->declareSource(AutoIlluminationString, ComponentType::AutoIllumination, source, std::move(block), false);
	}

	bool
	StandardResource::onLoadFinishing () noexcept
	{
		/* NOTE: Only the components declared by their source (L5): a JSON definition was resolved by load(). */
		if ( m_declaredSources.empty() )
		{
			return true;
		}

		auto & serviceProvider = this->serviceProvider();
		const auto declared = std::exchange(m_declaredSources, Json::Value{Json::objectValue});

		/* The same resolution as a JSON definition: the GPU-ready textures, then the repack of the remaining sources. */
		Json::Value resolved;
		const Json::Value & planned = this->planGPUTextures(declared, resolved, serviceProvider) ? resolved : declared;
		Json::Value packed;
		const Json::Value & data = this->planPackedTextures(planned, packed, serviceProvider) ? packed : planned;

		using Parser = bool (StandardResource::*)(const Json::Value &, Resources::AbstractServiceProvider &) noexcept;

		const std::array< std::tuple< const char *, ComponentType, Parser >, 8 > parsers{{
			{AlbedoString, ComponentType::Albedo, &StandardResource::parseAlbedoComponent},
			{OpacityString, ComponentType::Opacity, &StandardResource::parseOpacityComponent},
			{NormalString, ComponentType::Normal, &StandardResource::parseNormalComponent},
			{AmbientOcclusionString, ComponentType::AmbientOcclusion, &StandardResource::parseAmbientOcclusionComponent},
			{RoughnessString, ComponentType::Roughness, &StandardResource::parseRoughnessComponent},
			{MetalnessString, ComponentType::Metalness, &StandardResource::parseMetalnessComponent},
			{HeightString, ComponentType::Displacement, &StandardResource::parseHeightComponent},
			{AutoIlluminationString, ComponentType::AutoIllumination, &StandardResource::parseAutoIlluminationComponent}
		}};

		for ( const auto & [key, type, parser] : parsers )
		{
			if ( !data.isMember(key) )
			{
				continue;
			}

			if ( !(this->*parser)(data, serviceProvider) )
			{
				TraceError{ClassId} << "Material '" << this->name() << "': unable to resolve its " << key << " source !";

				return false;
			}

			const auto component = m_components.find(type);

			if ( component == m_components.end() || component->second == nullptr || component->second->type() != Type::Texture )
			{
				TraceError{ClassId} << "Material '" << this->name() << "': its " << key << " source made no texture component !";

				return false;
			}

			if ( const auto texture = component->second->textureResource(); !this->addDependency(texture) )
			{
				TraceError{ClassId} << "Material '" << this->name() << "': unable to link the texture of its " << key << " source !";

				return false;
			}
		}

		return true;
	}

	size_t
	StandardResource::distinctTextureCount () const noexcept
	{
		Base::StaticVector< const Vulkan::TextureInterface *, MaxTextureBindings > textures;

		for ( const auto & component : std::ranges::views::values(m_components) )
		{
			if ( component == nullptr || component->type() != Type::Texture )
			{
				continue;
			}

			/* NOTE: In capacity: m_components holds one component per type, at most MaxTextureBindings. */
			if ( const auto * texture = component->texture().get(); std::ranges::find(textures, texture) == textures.end() )
			{
				textures.push_back(texture);
			}
		}

		return textures.size();
	}

	std::string
	StandardResource::getSharedUniformBufferIdentifier () const noexcept
	{
		std::stringstream identifier{};

		/* NOTE: The count of DISTINCT textures: components sharing a texture share one binding (graphics § 39). */
		const auto textureCount = this->distinctTextureCount();

		identifier << ClassId;

		if ( textureCount > 0 )
		{
			identifier << textureCount << "Textures";
		}
		else
		{
			identifier << "Simple";
		}

		return identifier.str();
	}

	bool
	StandardResource::createElementInSharedBuffer (Renderer & renderer, const std::string & identifier) noexcept
	{
		m_sharedUniformBuffer = this->getSharedUniformBuffer(renderer, identifier);

		if ( m_sharedUniformBuffer == nullptr )
		{
			Tracer::error(ClassId, "Unable to get the shared uniform buffer !");

			return false;
		}

		m_sharedUBOSeat = m_sharedUniformBuffer->addElement(this, m_sharedUBOIndex);

		if ( !m_sharedUBOSeat.active() )
		{
			Tracer::error(ClassId, "Unable to add the PBR material to the shared uniform buffer !");

			return false;
		}

		return true;
	}

	bool
	StandardResource::createDescriptorSetLayout (LayoutManager & layoutManager, const std::string & uniformBufferIdentifier) noexcept
	{
		/* NOTE: A mesh-shading surface displaces its vertices by the material's height map (heightScale,
		 * UV transforms in this UBO), so the UBO and the height sampler are read by the mesh stage too. */
		const auto meshStages = layoutManager.device()->meshShadingStages();

		/* NOTE: The layout is shared by every material with the same bindings: the UBO bucket's identifier (the
		 * distinct texture count) says how many, and WHICH binding the mesh stage reads must be part of the key too —
		 * keyed on the count alone, the first material to build the layout decided the stage flags of all the others. */
		std::string identifier{uniformBufferIdentifier};

		if ( meshStages != 0 )
		{
			for ( size_t index = 0; index < m_textureBindings.size(); ++index )
			{
				if ( m_textureBindings[index].readByMeshStage )
				{
					identifier += "MeshBinding" + std::to_string(index + 1);
				}
			}
		}

		m_descriptorSetLayout = layoutManager.getDescriptorSetLayout(identifier);

		if ( m_descriptorSetLayout == nullptr )
		{
			uint32_t bindingPoint = 0;

			auto newLayout = layoutManager.prepareNewDescriptorSetLayout(identifier);
			newLayout->setIdentifier(ClassId, identifier, "DescriptorSetLayout");

			/* Declare the UBO for the material properties. */

			newLayout->declareUniformBuffer(bindingPoint++, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | meshStages);

			/* Declare one sampler per DISTINCT texture, in binding order (createTextureComponents()). */
			for ( const auto & textureBinding : m_textureBindings )
			{
				newLayout->declareCombinedImageSampler(bindingPoint++, textureBinding.readByMeshStage ? VK_SHADER_STAGE_FRAGMENT_BIT | meshStages : static_cast< VkShaderStageFlags >(VK_SHADER_STAGE_FRAGMENT_BIT));
			}

			if ( !layoutManager.createDescriptorSetLayout(newLayout) )
			{
				return false;
			}

			/* NOTE: Another thread may have registered the same layout first.
			 * Re-fetch to ensure we hold the canonical instance from the manager. */
			m_descriptorSetLayout = layoutManager.getDescriptorSetLayout(identifier);

			if ( m_descriptorSetLayout == nullptr )
			{
				return false;
			}
		}

		return true;
	}

	bool
	StandardResource::createDescriptorSet (Renderer & renderer, const UniformBufferObject & /*uniformBufferObject*/) noexcept
	{
		/* One descriptor set per frame in flight, each on its own region of the block (Interface::updateVideoMemory()).
		 * The textures are the same in every set. */
		const auto regionCount = m_sharedUniformBuffer->frameCount();

		if ( regionCount > m_descriptorSets.capacity() )
		{
			TraceError{ClassId} << "The shared uniform buffer has " << regionCount << " frame regions, beyond " << m_descriptorSets.capacity() << " for PBR material '" << this->name() << "' !";

			return false;
		}

		m_descriptorSets.clear();

		for ( uint32_t region = 0; region < regionCount; ++region )
		{
			auto descriptorSet = std::make_unique< DescriptorSet >(renderer.descriptorPool(), m_descriptorSetLayout);
			descriptorSet->setIdentifier(ClassId, this->name(), "DescriptorSet");

			if ( !descriptorSet->create() )
			{
				TraceError{ClassId} << "Unable to create the descriptor set #" << region << " for PBR material '" << this->name() << "' !";

				return false;
			}

			uint32_t bindingPoint = 0;

			if ( !descriptorSet->writeUniformBuffer(bindingPoint++, m_sharedUniformBuffer->getDescriptorInfoForElement(m_sharedUBOIndex, region)) )
			{
				TraceError{ClassId} << "Unable to write the uniform buffer to the descriptor set #" << region << " of PBR material '" << this->name() << "' !";

				return false;
			}

			/* One write per DISTINCT texture, in binding order (createTextureComponents()). */
			for ( const auto & textureBinding : m_textureBindings )
			{
				if ( !descriptorSet->writeCombinedImageSampler(bindingPoint++, *textureBinding.leader->texture()) )
				{
					TraceError{ClassId} << "Unable to write the texture to the descriptor set #" << region << " of PBR material '" << this->name() << "' !";

					return false;
				}
			}

			m_descriptorSets.emplace_back(std::move(descriptorSet));
		}

		return true;
	}

	void
	StandardResource::markVideoMemoryDirty () noexcept
	{
		/* Before the creation armed the regions, it writes every region itself. */
		if ( m_dirtyRegions.raiseAll() )
		{
			this->requestFlush();
		}
	}

	void
	StandardResource::requestFlush () noexcept
	{
		if ( m_renderer != nullptr )
		{
			m_renderer->requestMaterialVideoMemoryUpdate(std::static_pointer_cast< Interface >(this->weak_from_this().lock()));
		}
	}

	bool
	StandardResource::writeEveryRegion () noexcept
	{
		const Base::MutexLock lock{m_propertiesAccess};

		/* Armed BEFORE the write, under the lock: a change written after this section raises every region and
		 * registers; a change written before it is in this write. */
		m_dirtyRegions.arm(m_sharedUniformBuffer->frameCount());

		for ( uint32_t region = 0; region < m_sharedUniformBuffer->frameCount(); ++region )
		{
			if ( !m_sharedUniformBuffer->writeElementData(m_sharedUBOIndex, region, m_materialProperties.data()) )
			{
				return false;
			}
		}

		return true;
	}

	bool
	StandardResource::updateVideoMemory (uint32_t frameIndex) noexcept
	{
		bool success = true;

		/* Lowered BEFORE the properties are read: a change written during the copy raises the region again. */
		if ( m_dirtyRegions.lower(frameIndex) )
		{
			const Base::MutexLock lock{m_propertiesAccess};

			success = m_sharedUniformBuffer != nullptr && m_sharedUniformBuffer->writeElementData(m_sharedUBOIndex, frameIndex, m_materialProperties.data());
		}

		/* The regions of the other frames in flight still hold the older copy: the next flushes rewrite them. */
		if ( m_dirtyRegions.needsAnotherFlush() )
		{
			this->requestFlush();
		}

		return success;
	}

	const std::array< float, StandardResource::MaterialPropertiesSize > &
	StandardResource::neutralMaterialProperties () noexcept
	{
		static const std::array< float, MaterialPropertiesSize > properties{
				/* Albedo color (4) */
				DefaultAlbedoColor.red(), DefaultAlbedoColor.green(), DefaultAlbedoColor.blue(), DefaultAlbedoColor.alpha(),
				/* Roughness (1), Metalness (1), NormalScale (1), SpecularFactor (1) */
				DefaultRoughness, DefaultMetalness, DefaultNormalScale, DefaultSpecularFactor,
				/* IOR (1), IBLIntensity (1), AutoIlluminationAmount (1), AOIntensity (1) */
				DefaultIOR, DefaultIBLIntensity, DefaultAutoIlluminationAmount, DefaultAOIntensity,
				/* AutoIlluminationColor (4) */
				DefaultAutoIlluminationColor.red(), DefaultAutoIlluminationColor.green(), DefaultAutoIlluminationColor.blue(), DefaultAutoIlluminationColor.alpha(),
				/* ClearCoatFactor (1), ClearCoatRoughness (1), SubsurfaceIntensity (1), SubsurfaceRadius (1) */
				DefaultClearCoatFactor, DefaultClearCoatRoughness, DefaultSubsurfaceIntensity, DefaultSubsurfaceRadius,
				/* SubsurfaceColor (4) */
				DefaultSubsurfaceColor.red(), DefaultSubsurfaceColor.green(), DefaultSubsurfaceColor.blue(), DefaultSubsurfaceColor.alpha(),
				/* SheenColor (4) */
				DefaultSheenColor.red(), DefaultSheenColor.green(), DefaultSheenColor.blue(), DefaultSheenColor.alpha(),
				/* SheenRoughness (1), Anisotropy (1), AnisotropyRotation (1), TransmissionFactor (1) */
				DefaultSheenRoughness, DefaultAnisotropy, DefaultAnisotropyRotation, DefaultTransmissionFactor,
				/* AttenuationColor (4) */
				DefaultAttenuationColor.red(), DefaultAttenuationColor.green(), DefaultAttenuationColor.blue(), DefaultAttenuationColor.alpha(),
				/* AttenuationDistance (1), ThicknessFactor (1), HeightScale (1), IridescenceFactor (1) */
				DefaultAttenuationDistance, DefaultThicknessFactor, DefaultHeightScale, DefaultIridescenceFactor,
				/* IridescenceIOR (1), IridescenceThicknessMin (1), IridescenceThicknessMax (1), Dispersion (1) */
				DefaultIridescenceIOR, DefaultIridescenceThicknessMin, DefaultIridescenceThicknessMax, DefaultDispersion,
				/* SpecularColorFactor (4) */
				DefaultSpecularColor.red(), DefaultSpecularColor.green(), DefaultSpecularColor.blue(), DefaultSpecularColor.alpha(),
				/* EmissiveStrength (1), ClearCoatNormalScale (1), Opacity (1), AlphaThreshold (1) */
				DefaultEmissiveStrength, DefaultClearCoatNormalScale, DefaultOpacity, DefaultAlphaThreshold,
				/* ReflectionAmount (1), RefractionAmount (1), FogResponse (1), DoFMask (1) */
				DefaultReflectionAmount, DefaultRefractionAmount, DefaultFogResponse, DefaultDoFMask,
				/* UV transform table (4 x vec4 = scale.xy, offset.zw). Every entry starts at the
				 * identity, so a material that declares nothing is unchanged whatever it indexes. */
				1.0F, 1.0F, 0.0F, 0.0F,
				1.0F, 1.0F, 0.0F, 0.0F,
				1.0F, 1.0F, 0.0F, 0.0F,
				1.0F, 1.0F, 0.0F, 0.0F,
				/* UV ROTATION table (4 x vec4 = cos, sin, 0, 0), one entry per transform slot.
				 * ⚠️ (1, 0) is cos(0)/sin(0): the neutral rotation, which is what keeps every
				 * non-rotating material bit-exact. */
				1.0F, 0.0F, 0.0F, 0.0F,
				1.0F, 0.0F, 0.0F, 0.0F,
				1.0F, 0.0F, 0.0F, 0.0F,
				1.0F, 0.0F, 0.0F, 0.0F,
				/* Per-ComponentType index into the two tables above, four to a vec4. All zero:
				 * every component reads slot 0, the identity. */
				0.0F, 0.0F, 0.0F, 0.0F,
				0.0F, 0.0F, 0.0F, 0.0F,
				0.0F, 0.0F, 0.0F, 0.0F,
				0.0F, 0.0F, 0.0F, 0.0F,
				0.0F, 0.0F, 0.0F, 0.0F,
				0.0F, 0.0F, 0.0F, 0.0F,
				0.0F, 0.0F, 0.0F, 0.0F,
				/* Parallax (max layers, fade start, fade end, unused). 0 layers = no ray march; a
				 * material with a height map gets 'Core/Graphics/Texture/POMIterations' at creation
				 * unless it chose its own count. */
				0.0F, DefaultParallaxFadeStart, DefaultParallaxFadeEnd, 0.0F,
				/* Parallax handover (geometry-to-parallax start, end, unused, unused): 0, 0 = none. Only a
				 * mesh-shading surface reads it (setParallaxHandover()). */
				0.0F, 0.0F, 0.0F, 0.0F,
				/* Octahedral imposter bounds (centre.xyz, radius) and grid (views per side, 1 / views, relief at the bake's near
				 * plane and at its far plane, in radii). Read only by an imposter material (setImposterAtlas()). */
				0.0F, 0.0F, 0.0F, 1.0F,
				2.0F, 0.5F, 0.0F, 0.0F,
				/* Shore foam colour (rgb, coverage) and parameters (band width m, cells per metre, roughness, unused). Read only
				 * with ShoreFoamEnabled (enableShoreFoam()). */
				1.0F, 1.0F, 1.0F, 1.0F,
				1.5F, 1.0F, 0.9F, 0.0F,
				/* Light face (1 = the visible face of light sources, unused, unused, unused): 0 = a free emitter, which
				 * every indirect-diffuse estimator counts (setLightFace()). */
				0.0F, 0.0F, 0.0F, 0.0F,
				/* AO response (post-process ambient occlusion, unused, unused, unused): fully affected (setAOResponse()). */
				DefaultAOResponse, 0.0F, 0.0F, 0.0F,
				/* Volume reflectance (red, green, blue, unused): a dark volume (the water's, setWaterVolume()). */
				0.0F, 0.0F, 0.0F, 0.0F
					};

		return properties;
	}

	void
	StandardResource::destroy () noexcept
	{
		/* First: no change registers the material any more. */
		m_dirtyRegions.disarm();

		m_sharedUBOSeat.reset();

		/* Reset to defaults. */
		this->resetFlags();

		/* Reset member variables. */
		m_physicalMaterial.reset();
		/* NOTE: Before the components: the bindings point at them. */
		m_textureBindings.clear();
		m_components.clear();
		m_blendingMode = BlendingMode::None;
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties = neutralMaterialProperties();
		}
		m_useParallaxOcclusionMapping = false;
		m_parallaxIterationsSet = false;
		m_descriptorSetLayout.reset();
		m_descriptorSets.clear();
		m_sharedUniformBuffer.reset();
		m_sharedUBOIndex = 0;
	}

	bool
	StandardResource::isComplex () const noexcept
	{
		return this->isComponentPresent(ComponentType::Reflection) || this->isComponentPresent(ComponentType::Refraction) || m_isUsingEnvironmentCubemap || m_isUsingEnvironmentCubemapForRefraction || m_isUsingEnvironmentCubemapForTransmission || m_isUsingGrabPassForTransmission || m_useParallaxOcclusionMapping;
	}

	const Physics::PhysicalMaterial &
	StandardResource::physicalMaterial () const noexcept
	{
		return m_physicalMaterial;
	}

	Physics::PhysicalMaterial &
	StandardResource::physicalMaterial () noexcept
	{
		return m_physicalMaterial;
	}

	uint32_t
	StandardResource::frameCount () const noexcept
	{
		if ( !this->isFlagEnabled(IsAnimated) )
		{
			return 1;
		}

		for ( const auto & component : std::ranges::views::values(m_components) )
		{
			if ( component->texture() != nullptr && component->texture()->duration() > 0 )
			{
				return component->texture()->frameCount();
			}
		}

		return 1;
	}

	uint32_t
	StandardResource::duration () const noexcept
	{
		if ( !this->isFlagEnabled(IsAnimated) )
		{
			return 0;
		}

		for ( const auto & component : std::ranges::views::values(m_components) )
		{
			if ( component->texture() != nullptr && component->texture()->duration() > 0 )
			{
				return component->texture()->duration();
			}
		}

		return 0;
	}

	uint32_t
	StandardResource::frameIndexAt (uint32_t sceneTime) const noexcept
	{
		if ( !this->isFlagEnabled(IsAnimated) )
		{
			return 0;
		}

		for ( const auto & component : std::ranges::views::values(m_components) )
		{
			if ( component->texture() != nullptr && component->texture()->duration() > 0 )
			{
				return component->texture()->frameIndexAt(sceneTime);
			}
		}

		return 0;
	}

	void
	StandardResource::enableBlending (BlendingMode mode) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} << "The resource '" << this->name() << "' is already created ! Unable to enable a blending mode.";

			return;
		}

		this->enableFlag(BlendingEnabled);

		m_blendingMode = mode;
	}

	BlendingMode
	StandardResource::blendingMode () const noexcept
	{
		if ( !this->isFlagEnabled(BlendingEnabled) )
		{
			return BlendingMode::None;
		}

		return m_blendingMode;
	}

	void
	StandardResource::exportRTMaterialData (GPURTMaterialData & outData) const noexcept
	{
		outData = GPURTMaterialData{};

		/* One consistent copy, read under the lock (SceneMetaData calls this on the render thread). */
		const auto properties = this->propertiesSnapshot();

		/* Albedo. */
		outData.albedo[0] = properties[AlbedoColorOffset];
		outData.albedo[1] = properties[AlbedoColorOffset + 1];
		outData.albedo[2] = properties[AlbedoColorOffset + 2];
		outData.albedo[3] = properties[AlbedoColorOffset + 3];

		/* Core PBR scalars. */
		outData.roughness = properties[RoughnessOffset];
		outData.metalness = properties[MetalnessOffset];

		/* Smoothness/gloss source: the RT hit shading must invert the sampled texel
		 * exactly like the raster roughness component codegen does. */
		if ( m_invertRoughness )
		{
			outData.flags |= GPURTMaterialData::RoughnessTexInverted;
		}
		outData.ior = properties[IOROffset];
		outData.specularFactor = properties[SpecularFactorOffset];

		/* Specular color (KHR_materials_specular). */
		outData.specularColor[0] = properties[SpecularColorOffset];
		outData.specularColor[1] = properties[SpecularColorOffset + 1];
		outData.specularColor[2] = properties[SpecularColorOffset + 2];
		outData.specularColor[3] = properties[SpecularColorOffset + 3];

		/* Emission. */
		const auto autoIllumAmount = properties[AutoIlluminationAmountOffset];

		if ( autoIllumAmount > 0.0F )
		{
			outData.emissionColor[0] = properties[AutoIlluminationColorOffset];
			outData.emissionColor[1] = properties[AutoIlluminationColorOffset + 1];
			outData.emissionColor[2] = properties[AutoIlluminationColorOffset + 2];
			outData.emissionColor[3] = properties[AutoIlluminationColorOffset + 3];
			outData.emissiveStrength = properties[EmissiveStrengthOffset] * autoIllumAmount;
			outData.flags |= GPURTMaterialData::IsEmissive;
		}

		/* The face of a light: its emission is the light's own, never re-emitted by the indirect diffuse. */
		if ( this->isLightFace() )
		{
			outData.flags |= GPURTMaterialData::IsLightFace;
		}

		/* Clear coat. */
		const auto clearCoat = properties[ClearCoatFactorOffset];

		if ( clearCoat > 0.0F )
		{
			outData.clearCoatFactor = clearCoat;
			outData.clearCoatRoughness = properties[ClearCoatRoughnessOffset];
			outData.flags |= GPURTMaterialData::HasClearCoat;
		}

		/* Alpha-test: signal the RT trace shaders to sample the opacity at hit time. The
		 * cutoff mirrors the raster threshold (UBO slot). */
		if ( this->isAlphaTest() )
		{
			outData.flags |= GPURTMaterialData::IsAlphaTest;
			outData.alphaCutoff = properties[AlphaThresholdOffset];
		}

		/* ⚠️ A BLEND material must say so too. A ray query cannot blend — it confirms a hit or
		 * it does not — so the trace shaders treat a blended hit as a CUTOUT at
		 * RTBlendedCutoff. Without this flag the instance stays opaque for every ray and each
		 * leaf card reflects, shadows and occludes as a full quad, transparent texels included. */
		if ( this->isFlagEnabled(BlendingEnabled) )
		{
			outData.flags |= GPURTMaterialData::IsBlended;
		}

		/* Normal map intensity for the RT hit shading (same value the raster uses). */
		outData.normalScale = properties[NormalScaleOffset];

		/* NOTE: Texture bindless indices are set by SceneMetaData during material collection.
		 * The textures are accessible via m_components[ComponentType::Albedo], etc. */
	}

	void
	StandardResource::collectRTTextures (std::vector< RTTextureSlot > & outSlots) const noexcept
	{
		static constexpr std::array< std::pair< ComponentType, RTTextureRole >, 6 > mappings{{
			{ComponentType::Albedo, RTTextureRole::Albedo},
			{ComponentType::Normal, RTTextureRole::Normal},
			{ComponentType::Roughness, RTTextureRole::Roughness},
			{ComponentType::Metalness, RTTextureRole::Metalness},
			{ComponentType::AutoIllumination, RTTextureRole::Emission},
			{ComponentType::Opacity, RTTextureRole::Opacity}
		}};

		for ( const auto & [compType, role] : mappings )
		{
			const auto it = m_components.find(compType);

			if ( it != m_components.end() && it->second != nullptr && it->second->type() == Component::Type::Texture )
			{
				const auto tex = it->second->texture();

				if ( tex != nullptr )
				{
					/* Carry the raster component's source channel so the RT hit shading
					 * reads the same texel channel (glTF packed metallic-roughness: G/B). */
					const auto sourceChannel = static_cast< const Texture * >(it->second.get())->sourceChannel();

					outSlots.push_back({role, sourceChannel, tex});
				}
			}
		}
	}

	std::vector< StandardResource::TextureUsage >
	StandardResource::textureUsages () const noexcept
	{
		std::vector< TextureUsage > usages;
		usages.reserve(m_components.size());

		for ( const auto & [componentType, component] : m_components )
		{
			if ( component == nullptr || component->type() != Component::Type::Texture )
			{
				continue;
			}

			const auto * textureComponent = static_cast< const Texture * >(component.get());

			usages.push_back({textureComponent->textureResource(), componentType, textureComponent->binding(), textureComponent->sourceChannel()});
		}

		/* NOTE: Sorted by binding for the report (m_components walks in ComponentType order). */
		std::ranges::sort(usages, std::ranges::less{}, &TextureUsage::binding);

		return usages;
	}

	std::string
	StandardResource::albedoExpression () const noexcept
	{
		/* Vertex colours are folded into a single variable at the top of the fragment shader,
		 * so every consumer reads the SAME post-modulation value (glTF COLOR_0 contract). */
		if ( this->usingVertexColors() )
		{
			return SurfaceAlbedoFinal;
		}

		const auto componentIt = m_components.find(ComponentType::Albedo);

		if ( componentIt != m_components.cend() )
		{
			return std::string{componentIt->second->variableName()};
		}

		return MaterialUB(UniformBlock::Component::AlbedoColor);
	}

	std::string
	StandardResource::roughnessInputExpression () const noexcept
	{
		const auto componentIt = m_components.find(ComponentType::Roughness);

		if ( componentIt != m_components.cend() )
		{
			return std::string{componentIt->second->variableName()};
		}

		return MaterialUB(UniformBlock::Component::Roughness);
	}

	std::string
	StandardResource::transmissionFactorExpression () const noexcept
	{
		const auto componentIt = m_components.find(ComponentType::Transmission);

		if ( componentIt != m_components.cend() )
		{
			return std::string{componentIt->second->variableName()};
		}

		return MaterialUB(UniformBlock::Component::TransmissionFactor);
	}

	void
	StandardResource::enableVertexColor () noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to enable the vertex colour.";

			return;
		}

		this->enableFlag(UseVertexColors);
	}

	void
	StandardResource::enableUnlit () noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to declare the material unlit.";

			return;
		}

		this->enableFlag(UnlitEnabled);
	}

	const Texture *
	StandardResource::alphaSourceTextureComponent () const noexcept
	{
		for ( const auto componentType : {ComponentType::Opacity, ComponentType::Albedo} )
		{
			const auto componentIt = m_components.find(componentType);

			if ( componentIt != m_components.cend() && componentIt->second != nullptr && componentIt->second->type() == Type::Texture )
			{
				return static_cast< const Texture * >(componentIt->second.get());
			}
		}

		return nullptr;
	}

	std::string
	StandardResource::emissionMultiplier () const noexcept
	{
		/* The UNLIT path writes the surface colour verbatim — no light pass ever runs, so nothing
		 * else would apply the material's luminance. A skybox is the canonical case: without this
		 * multiplier its cubemap texel stays in [0,1] and reads near-black once the photometric
		 * exposure is applied. Only a self-illuminating material emits. */
		if ( !this->isComponentPresent(ComponentType::AutoIllumination) )
		{
			return {};
		}

		return (std::stringstream{} << '(' << MaterialUB(UniformBlock::Component::AutoIlluminationAmount) << " * " << MaterialUB(UniformBlock::Component::EmissiveStrength) << ')').str();
	}

	std::string
	StandardResource::lightFaceExpression () const noexcept
	{
		/* Always present in the UBO (a dynamic property): linking a lamp later needs no new program. */
		return MaterialUB(UniformBlock::Component::LightFaceParameters) + ".x";
	}

	void
	StandardResource::onBeforeCreation () noexcept
	{
		/* Every texture is guaranteed loaded and nothing is on the GPU yet, so the alpha channel can
		 * finally be MEASURED — the only moment the engine can tell a mis-declared cutout from a real
		 * blend, and the last moment the material flags can still change. */
		this->promoteBinaryCoverageToCutout();
	}

	void
	StandardResource::promoteBinaryCoverageToCutout () noexcept
	{
		/* Already a cutout: the asset (or a loader) said so explicitly. */
		if ( this->isFlagEnabled(AlphaTestEnabled) )
		{
			return;
		}

		/* Only a material that blends can be a cutout in disguise. */
		if ( !this->isFlagEnabled(BlendingEnabled) || this->blendingMode() != BlendingMode::Normal )
		{
			return;
		}

		/* A grab-pass surface is true refraction — its alpha drives a lens, not a coverage mask. */
		if ( this->requiresGrabPass() )
		{
			return;
		}

		const auto * component = this->alphaSourceTextureComponent();

		if ( component == nullptr )
		{
			return;
		}

		const auto texture = component->textureResource();

		if ( texture == nullptr || !texture->isBinaryAlphaMask() )
		{
			return;
		}

		/* ⚠️ The threshold stays the engine default rather than anything read from the asset: the
		 * mip chain this mask will be sampled through had its coverage preserved against that same
		 * default (AlphaCoverage::DefaultCutoff), and a cutout testing against a different value
		 * would read a chain corrected for another one. */
		this->enableAlphaTest(DefaultAlphaThreshold);

		TraceInfo{ClassId} <<
			"PBR material '" << this->name() << "' declares blending but its alpha source '" <<
			texture->name() << "' is a BINARY coverage mask: promoted to a cutout so it stops "
			"writing depth and G-buffer lanes over its whole geometry.";
	}

	bool
	StandardResource::requiresAlphaTestedShadows () const noexcept
	{
		/* No alpha source, nothing to test against: the whole surface casts, as it should. */
		if ( this->alphaSourceTextureComponent() == nullptr )
		{
			return false;
		}

		/* A binary CUTOUT must cast a CUTOUT shadow — a grate that shadows as a solid
		 * rectangle is worse than no shadow at all. The shadow discard reads the SAME UBO
		 * threshold as the colour pass, so the two agree by construction.
		 *
		 * ⚠️ BlendingMode::Normal COUNTS, and that is not a detail: declaring an "Opacity"
		 * texture in a material manifest routes through setOpacityComponent(), which arms
		 * BlendingMode::Normal and NOT the AlphaTestEnabled flag — there is no JSON key to ask
		 * for a cutout. Gating on the flag alone therefore left every JSON-authored foliage
		 * casting the shadow of its QUAD: the reflexion-debug palm dropped a solid rectangle
		 * where its leaves should have been. The removed BasicResource tested both from the
		 * start and docs/shadow-mapping.md has described both ever since; this material never
		 * did, so the doc has been describing the intent rather than the behaviour.
		 *
		 * Consequence to keep in mind for genuinely TRANSLUCENT surfaces (a window at a
		 * uniform alpha 0.3): a depth-only map cannot store partial occlusion, so the 0.5
		 * cutoff makes them cast NOTHING instead of a solid block. Both are wrong; casting
		 * nothing is far less conspicuous than an opaque shadow under a pane of glass. Real
		 * translucent shadows need a separate mechanism (coloured/stochastic maps), not a
		 * different threshold here. */
		return this->isFlagEnabled(AlphaTestEnabled) || this->blendingMode() == BlendingMode::Normal;
	}

	std::string
	StandardResource::imposterReliefStatement (const std::string & depth, const std::string & coverage, const std::string & tilt) noexcept
	{
		/* The bake is a view: its depth is 1 at the near plane (z) and 0 at the far one (w). */
		static_assert(ViewDepthConvention == DepthConvention::Reversed);

		/* Clamped to the bounding sphere: a texel almost empty divides noise by noise. */
		const std::string range = MaterialUB(UniformBlock::Component::ImposterGrid);

		return "const float " + std::string{SurfaceImposterRelief} + " = clamp(mix(" + range + ".w, " + range + ".z, " + depth + " / max(" + coverage + ", 1.0e-4)) - " + tilt + ", -1.0, 1.0);";
	}

	bool
	StandardResource::enableImposterBillboarding (const Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & vertexShader, bool shadowPass) const noexcept
	{
		/* The material UBO is read by the vertex stage too (its binding is visible there). */
		const uint32_t materialSet = generator.shaderProgram()->setIndex(SetType::PerModelLayer);

		if ( !vertexShader.declare(this->getUniformBlock(materialSet, 0)) )
		{
			TraceError{ClassId} << "Unable to declare the material uniform block in the vertex stage of the imposter '" << this->name() << "' !";

			return false;
		}

		vertexShader.enableImposterBillboarding(MaterialUB(UniformBlock::Component::ImposterBounds), MaterialUB(UniformBlock::Component::ImposterGrid), shadowPass);

		return true;
	}

	bool
	StandardResource::generateShadowVertexCode (const Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & vertexShader) const noexcept
	{
		const auto * component = this->alphaSourceTextureComponent();

		if ( component == nullptr )
		{
			return true;
		}

		/* An imposter: the card faces the light, gives the atlas coordinates itself, and says what its relief does to the depth. */
		if ( this->isFlagEnabled(ImposterAtlasEnabled) )
		{
			if ( !this->enableImposterBillboarding(generator, vertexShader, true) )
			{
				return false;
			}
		}
		else
		{
			/* Request texture coordinates output to the fragment shader. */
			const auto * textureCoordVar = component->isVolumetricTexture()
				? ShaderVariable::Primary3DTextureCoordinates
				: ShaderVariable::Primary2DTextureCoordinates;

			if ( !vertexShader.requestSynthesizeInstruction(textureCoordVar) )
			{
				TraceError{ClassId} << "Unable to synthesize texture coordinates for the shadow vertex shader of PBR material '" << this->name() << "' !";

				return false;
			}
		}

		/* The hashed cutout anchors its threshold on the rest position: the shadow map must drop the SAME
		 * texels the colour pass drops, or a leaf casts the shadow of the pixels it does not show. */
		if ( this->isFlagEnabled(AlphaHashedEnabled) && !vertexShader.requestSynthesizeInstruction(ShaderVariable::RestPositionModelSpace) )
		{
			TraceError{ClassId} << "Unable to synthesize the rest position for the shadow vertex shader of PBR material '" << this->name() << "' !";

			return false;
		}

		return true;
	}

	bool
	StandardResource::generateShadowAlphaTestCode (const Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader) const noexcept
	{
		const auto * component = this->alphaSourceTextureComponent();

		if ( component == nullptr )
		{
			return true;
		}

		const uint32_t materialSet = generator.shaderProgram()->setIndex(SetType::PerModelLayer);

		/* The threshold is a material UBO VALUE (program-cache contract: never a shader
		 * literal), so the block must be declared in the shadow fragment shader too. */
		if ( !fragmentShader.declare(this->getUniformBlock(materialSet, 0)) )
		{
			TraceError{ClassId} << "Unable to declare the material uniform block for the shadow alpha test of PBR material '" << this->name() << "' !";

			return false;
		}

		if ( !fragmentShader.declare(Declaration::Sampler{materialSet, component->binding(), component->textureType(), component->samplerName()}) )
		{
			TraceError{ClassId} << "Unable to declare the texture sampler for the shadow alpha test of PBR material '" << this->name() << "' !";

			return false;
		}

		if ( this->isFlagEnabled(ImposterAtlasEnabled) )
		{
			const auto normalIt = m_components.find(ComponentType::Normal);

			if ( normalIt == m_components.cend() || normalIt->second == nullptr || normalIt->second->type() != Type::Texture )
			{
				TraceError{ClassId} << "The imposter '" << this->name() << "' has no normal atlas !";

				return false;
			}

			const auto * normals = static_cast< const Texture * >(normalIt->second.get());

			if ( !fragmentShader.declare(Declaration::Sampler{materialSet, normals->binding(), normals->textureType(), normals->samplerName()}) )
			{
				TraceError{ClassId} << "Unable to declare the normal atlas for the shadow of the imposter '" << this->name() << "' !";

				return false;
			}

			if ( !StandardResource::declareHashedDraws(fragmentShader) )
			{
				return false;
			}

			/* ONE of the three views around the direction to the light, but every texel of its filter: a shadow is averaged over
			 * many texels anyway, and three reads of each atlas per texel were the cost of the pass (2026-12-25). */
			Code{fragmentShader, Location::Top} <<
				imposterViewDrawStatements(component->samplerName(), "0.0") << Line::End <<
				"const float " << SurfaceOpacityAmount << " = textureLod(" << component->samplerName() << ", imposterCoordinates, imposterLevel).a;" << Line::End <<
				imposterReliefStatement("textureLod(" + std::string{normals->samplerName()} + ", imposterCoordinates, imposterLevel).w", SurfaceOpacityAmount, std::string{ShaderVariable::ImposterViewTilts} + "[imposterView]");
		}
		else
		{
			const auto * texCoordVariable = component->isVolumetricTexture()
				? ShaderVariable::Primary3DTextureCoordinates
				: ShaderVariable::Primary2DTextureCoordinates;

			/* Sample the alpha source: the opacity component reads its source channel, the albedo
			 * fallback reads its alpha channel — the same sources the colour pass tests. */
			const char * channel = this->isComponentPresent(ComponentType::Opacity) ? component->sourceChannelSwizzle() : "a";

			Code{fragmentShader, Location::Top} << "const float " << SurfaceOpacityAmount << " = texture(" << component->samplerName() << ", " << texCoordVariable << ")." << channel << ";";
		}

		/* Discard fragments failing the cutout. */
		const auto cutout = this->alphaCutoutStatement(fragmentShader, SurfaceOpacityAmount);

		if ( cutout.empty() )
		{
			TraceError{ClassId} << "Unable to declare the shadow alpha test of PBR material '" << this->name() << "' !";

			return false;
		}

		Code{fragmentShader, Location::Output} << cutout;

		return true;
	}

	bool
	StandardResource::declareHashedDraws (FragmentShader & fragmentShader) noexcept
	{
		/* Two draws per lattice cell. PCG3D, Jarzynski & Olano, "Hash Functions for GPU Rendering", JCGT 9(3),
		 * 2020 (https://jcgt.org/published/0009/03/02/): an INTEGER hash, so every vendor draws the same
		 * pattern — the sine hash of the paper below depends on the precision of sin() at large arguments. The
		 * int-to-uint constructor keeps the bit pattern of a negative cell. */
		Declaration::Function hashCell{"alphaHashCell", GLSL::FloatVector2};
		hashCell.addInParameter(GLSL::FloatVector3, "cell");
		Code{hashCell, Location::Output} <<
			"uvec3 v = uvec3(ivec3(cell)) * 1664525u + 1013904223u;" << Line::End <<
			"v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;" << Line::End <<
			"v ^= v >> 16u;" << Line::End <<
			"v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;" << Line::End <<
			"return vec2(v.xy >> 8u) * (1.0 / 16777216.0);";

		/* Hashed alpha testing: Chris Wyman & Morgan McGuire, "Hashed Alpha Testing", I3D 2017 (and the JCGT
		 * 2017 extended version, https://jcgt.org/published/0006/02/01/), listing 1 with the anisotropic
		 * refinement left out. The lattice is sized so that one cell covers about one PIXEL, from the screen
		 * derivatives of the anchor; the two power-of-two lattices around that size are blended so the pattern
		 * does not pop when the distance crosses a power of two, and the blend of two uniform values is
		 * remapped back to a UNIFORM distribution (the three cases), without which a blended threshold would
		 * keep more or less than the alpha. Both draws go through the same steps at once: x and y are independent. */
		Declaration::Function draws{"hashedDraws", GLSL::FloatVector2};
		draws.addInParameter(GLSL::FloatVector3, "anchor");
		Code{draws, Location::Output} <<
			"const float maxDerivative = max(max(length(dFdx(anchor)), length(dFdy(anchor))), 1.0e-8);" << Line::End <<
			"const float scaleLevel = log2(1.0 / maxDerivative);" << Line::End <<
			"const vec2 scales = vec2(exp2(floor(scaleLevel)), exp2(ceil(scaleLevel)));" << Line::End <<
			"const float blend = fract(scaleLevel);" << Line::End <<
			"const vec2 x = mix(alphaHashCell(floor(scales.x * anchor)), alphaHashCell(floor(scales.y * anchor)), blend);" << Line::End <<
			"const float a = min(blend, 1.0 - blend);" << Line::End <<
			"const float spread = max(2.0 * a * (1.0 - a), 1.0e-6);" << Line::End <<
			"const vec2 low = x * x / spread;" << Line::End <<
			"const vec2 middle = (x - 0.5 * a) / max(1.0 - a, 1.0e-6);" << Line::End <<
			"const vec2 high = 1.0 - (1.0 - x) * (1.0 - x) / spread;" << Line::End <<
			"const vec2 uniformDraws = mix(mix(middle, low, lessThan(x, vec2(a))), high, greaterThanEqual(x, vec2(1.0 - a)));" << Line::End <<
			"return clamp(uniformDraws, vec2(1.0e-6), vec2(1.0));";

		return fragmentShader.declare(hashCell) && fragmentShader.declare(draws);
	}

	std::string
	StandardResource::imposterViewDrawStatements (const std::string & sampler, const std::string & levelBias) noexcept
	{
		/* The level is computed before the draw, from the coordinates of one view: the derivatives of drawn ones are noise. */
		return (std::stringstream{} <<
			"const vec2 imposterDraws = hashedDraws(" << ShaderVariable::RestPositionModelSpace << ");\n"
			"\tconst vec2 imposterViewEnds = vec2(" << ShaderVariable::ImposterWeights << ".x, " << ShaderVariable::ImposterWeights << ".x + " << ShaderVariable::ImposterWeights << ".y);\n"
			"\tconst int imposterView = imposterDraws.y <= imposterViewEnds.x ? 0 : (imposterDraws.y <= imposterViewEnds.y ? 1 : 2);\n"
			"\tconst vec2 imposterCoordinates = imposterView == 0 ? " << ShaderVariable::ImposterAtlasCoordinates0 << " : (imposterView == 1 ? " << ShaderVariable::ImposterAtlasCoordinates1 << " : " << ShaderVariable::ImposterAtlasCoordinates2 << ");\n"
			"\tconst vec2 imposterAtlasSize = vec2(textureSize(" << sampler << ", 0));\n"
			"\tconst vec2 imposterTexelsX = dFdx(" << ShaderVariable::ImposterAtlasCoordinates0 << ") * imposterAtlasSize;\n"
			"\tconst vec2 imposterTexelsY = dFdy(" << ShaderVariable::ImposterAtlasCoordinates0 << ") * imposterAtlasSize;\n"
			"\tconst float imposterLevel = clamp(0.5 * log2(max(max(dot(imposterTexelsX, imposterTexelsX), dot(imposterTexelsY, imposterTexelsY)), 1.0e-8)) + " << levelBias << ", 0.0, float(textureQueryLevels(" << sampler << ") - 1));"
		).str();
	}

	std::string
	StandardResource::alphaCutoutStatement (FragmentShader & fragmentShader, const std::string & alpha) const noexcept
	{
		if ( !this->isFlagEnabled(AlphaHashedEnabled) )
		{
			return "if ( " + alpha + " < " + MaterialUB(UniformBlock::Component::AlphaThreshold) + " ) { discard; }";
		}

		/* An imposter has already drawn the view it reads (imposterViewDrawStatements()): the same draw serves the cutout. */
		if ( this->isFlagEnabled(ImposterAtlasEnabled) )
		{
			return "if ( " + alpha + " < imposterDraws.x ) { discard; }";
		}

		if ( !StandardResource::declareHashedDraws(fragmentShader) )
		{
			return {};
		}

		return "if ( " + alpha + " < hashedDraws(" + ShaderVariable::RestPositionModelSpace + ").x ) { discard; }";
	}

	bool
	StandardResource::setupLightGenerator (LightGenerator & lightGenerator) const noexcept
	{
		if ( !this->isCreated() )
		{
			TraceError{ClassId} <<
				"The PBR material '" << this->name() << "' is not created !"
				"It can't configure the light generator.";

			return false;
		}

		/* Enable PBR mode in the light generator. */
		
		/* Albedo component.
		 * ⚠️ Always go through albedoExpression(): with vertex colours it names the FOLDED
		 * variable, so the BRDF shades the modulated albedo. The light generator concatenates
		 * swizzles onto this string (".rgb", ".a"), which is why it must be a NAME — never a
		 * compound expression, or the swizzle would land on the last operand and still compile. */
		{
			/* Shore foam folds the albedo, the roughness and the transmission (generateShoreFoamFragmentShader()). */
			const auto albedo = this->isFlagEnabled(ShoreFoamEnabled) ? std::string{SurfaceAlbedoFoamed} : this->albedoExpression();

			lightGenerator.declareSurfaceAlbedo(albedo);

			/* Opacity: use the albedo alpha when blending is enabled (glTF alphaMode: BLEND). */
			if ( this->isFlagEnabled(BlendingEnabled) )
			{
				lightGenerator.declareSurfaceOpacity(albedo + ".a");
			}
		}

		/* Roughness component */
		if ( this->isFlagEnabled(ShoreFoamEnabled) )
		{
			lightGenerator.declareSurfaceRoughness(SurfaceRoughnessFoamed);
		}
		else
		{
			const auto componentIt = m_components.find(ComponentType::Roughness);

			if ( componentIt != m_components.cend() )
			{
				/* NOTE: The variable already carries the FINAL roughness — the component codegen
				 * folds the source channel, the smoothness/gloss inversion and the material
				 * factor into its definition. Never re-apply any of them here. */
				lightGenerator.declareSurfaceRoughness(componentIt->second->variableName());
			}
			else
			{
				/* Use uniform value. */
				lightGenerator.declareSurfaceRoughness(MaterialUB(UniformBlock::Component::Roughness));
			}
		}

		/* Metalness component */
		{
			const auto componentIt = m_components.find(ComponentType::Metalness);

			if ( componentIt != m_components.cend() )
			{
				lightGenerator.declareSurfaceMetalness(componentIt->second->variableName());
			}
			else
			{
				/* Use uniform value. */
				lightGenerator.declareSurfaceMetalness(MaterialUB(UniformBlock::Component::Metalness));
			}
		}

		/* Normal component.
		 * Always declare even in ambient pass: the MRT normals attachment
		 * needs the perturbed normal for post-process effects (RTR, SSR, SSAO, RTAO). */
		{
			const auto componentIt = m_components.find(ComponentType::Normal);

			if ( componentIt != m_components.cend() )
			{
				lightGenerator.declareSurfaceNormal(componentIt->second->variableName());
			}
		}

		/* Reflection/IBL component */
		{
			const auto componentIt = m_components.find(ComponentType::Reflection);

			if ( componentIt != m_components.cend() )
			{
				/* NOTE: The amount is the D2 artistic override, a UBO VALUE (program-cache
				 * contract) whose neutral 1.0 default leaves the mix BRDF-controlled. */
				lightGenerator.declareSurfaceReflection(componentIt->second->variableName(), MaterialUB(UniformBlock::Component::ReflectionAmount));

				if ( m_reflectionIsArtistic )
				{
					lightGenerator.declareReflectionArtistic();
				}

				if ( m_reflectionSourceIsAbsolute )
				{
					lightGenerator.declareReflectionSourceAbsolute(m_reflectionSourceScale);
				}
			}
			else if ( m_isUsingEnvironmentCubemap )
			{
				/* NOTE: When using automatic reflection with bindless textures, the variable is named SurfaceReflectionColor. */
				lightGenerator.declareSurfaceReflection(SurfaceReflectionColor, "1.0");
			}
		}

		/* Refraction component (for glass-like materials) */
		{
			const auto componentIt = m_components.find(ComponentType::Refraction);

			if ( componentIt != m_components.cend() )
			{
				/* NOTE: The amount is the D2 artistic override, a UBO VALUE (program-cache
				 * contract) whose neutral 1.0 default leaves the blend Fresnel-controlled. */
				lightGenerator.declareSurfaceRefraction(componentIt->second->variableName(), MaterialUB(UniformBlock::Component::RefractionAmount), MaterialUB(UniformBlock::Component::RefractionIOR));

				if ( m_refractionSourceIsAbsolute )
				{
					lightGenerator.declareRefractionSourceAbsolute(m_refractionSourceScale);
				}
			}
			else if ( m_isUsingEnvironmentCubemapForRefraction )
			{
				/* NOTE: When using automatic refraction with bindless textures, the variable is named SurfaceRefractionColor. */
				lightGenerator.declareSurfaceRefraction(SurfaceRefractionColor, "1.0", MaterialUB(UniformBlock::Component::RefractionIOR));
			}
		}

		/* Material IOR - affects dielectric F0 computation: F0 = ((ior-1)/(ior+1))^2 (KHR_materials_ior). */
		lightGenerator.declareSurfaceMaterialIOR(MaterialUB(UniformBlock::Component::RefractionIOR));

		/* KHR_materials_specular - scales and tints dielectric F0.
		 * Each half independently comes from its texture when one is declared, otherwise from the
		 * UBO scalar. ⚠️ The component variable ALREADY carries the product with the factor (the
		 * component codegen folds it, same contract as roughness and albedo) — never multiply the
		 * factor in again here. */
		{
			const auto specularIt = m_components.find(ComponentType::Specular);
			const auto specularColorIt = m_components.find(ComponentType::SpecularColor);

			lightGenerator.declareSurfaceKHRSpecular(
				specularIt != m_components.cend() ? specularIt->second->variableName() : MaterialUB(UniformBlock::Component::SpecularFactor),
				specularColorIt != m_components.cend() ? specularColorIt->second->variableName() : MaterialUB(UniformBlock::Component::SpecularColorFactor)
			);
		}

		/* IBL Intensity - controls the contribution of environment cubemaps (reflection/refraction). */
		lightGenerator.declareSurfaceIBLIntensity(MaterialUB(UniformBlock::Component::IBLIntensity));

		/* Auto-Illumination (emissive) component */
		{
			const auto componentIt = m_components.find(ComponentType::AutoIllumination);

			if ( componentIt != m_components.cend() )
			{
				lightGenerator.declareSurfaceAutoIllumination(componentIt->second->variableName(), MaterialUB(UniformBlock::Component::AutoIlluminationAmount));
			}
			else
			{
				/* Use uniform color value with amount. */
				lightGenerator.declareSurfaceAutoIllumination(MaterialUB(UniformBlock::Component::AutoIlluminationColor), MaterialUB(UniformBlock::Component::AutoIlluminationAmount));
			}
		}

		/* Emissive Strength (KHR_materials_emissive_strength). */
		lightGenerator.declareSurfaceEmissiveStrength(MaterialUB(UniformBlock::Component::EmissiveStrength));

		/* Ambient Occlusion component (texture-based only) */
		{
			const auto componentIt = m_components.find(ComponentType::AmbientOcclusion);

			if ( componentIt != m_components.cend() )
			{
				lightGenerator.declareSurfaceAmbientOcclusion(componentIt->second->variableName(), MaterialUB(UniformBlock::Component::AOIntensity));
			}
		}

		/* Opacity component: light passes must respect the surface translucency (rules 1 and
		 * 3 of the opacity contract). Cutout mode (rule 2) needs no declaration — surviving
		 * texels are opaque. */
		if ( this->isFlagEnabled(OpacityEnabled) && !this->isFlagEnabled(AlphaTestEnabled) )
		{
			const auto componentIt = m_components.find(ComponentType::Opacity);

			if ( componentIt != m_components.cend() && componentIt->second->type() == Type::Texture )
			{
				lightGenerator.declareSurfaceOpacity(componentIt->second->variableName());
			}
			else
			{
				lightGenerator.declareSurfaceOpacity(MaterialUB(UniformBlock::Component::Opacity));
			}
		}

		/* Atmospheric response — always present in the UBO, so always declared (unlike aoIntensity,
		 * which exists only when an AO component does). */
		lightGenerator.declareSurfaceFogResponse(MaterialUB(UniformBlock::Component::FogResponse));
		lightGenerator.declareSurfaceDoFMask(MaterialUB(UniformBlock::Component::DoFMask));
		lightGenerator.declareSurfaceLightFace(this->lightFaceExpression());
		lightGenerator.declareSurfaceAOResponse(MaterialUB(UniformBlock::Component::AOResponseParameters) + ".x");

		/* Reflectivity Map component (texture-based only) */
		{
			const auto componentIt = m_components.find(ComponentType::ReflectivityMap);

			if ( componentIt != m_components.cend() )
			{
				lightGenerator.declareSurfaceReflectivityMap(componentIt->second->variableName());
			}
			else if ( this->isFlagEnabled(PostProcessReflectivityEnabled) )
			{
				/* Post-process only reflection (Value type): the scalar comes from the UBO, so the
				 * generated GLSL is identical whatever the amount. */
				lightGenerator.declareSurfaceReflectivityMap(MaterialUB(UniformBlock::Component::ReflectionAmount));
			}
		}

		/* Clear Coat component */
		{
			const auto componentIt = m_components.find(ComponentType::ClearCoat);

			if ( componentIt != m_components.cend() )
			{
				const auto ccRoughnessIt = m_components.find(ComponentType::ClearCoatRoughness);

				lightGenerator.declareSurfaceClearCoat(
					componentIt->second->variableName(),
					ccRoughnessIt != m_components.cend() ? ccRoughnessIt->second->variableName() : MaterialUB(UniformBlock::Component::ClearCoatRoughness)
				);
			}
			else if ( this->property(ClearCoatFactorOffset) > 0.0F )
			{
				lightGenerator.declareSurfaceClearCoat(
					MaterialUB(UniformBlock::Component::ClearCoatFactor),
					MaterialUB(UniformBlock::Component::ClearCoatRoughness)
				);
			}
		}

		/* Clear Coat Normal component */
		{
			const auto componentIt = m_components.find(ComponentType::ClearCoatNormal);

			if ( componentIt != m_components.cend() )
			{
				lightGenerator.declareSurfaceClearCoatNormal(componentIt->second->variableName());
			}
		}

		/* An imposter averages the normals of a whole crown (the variable is emitted with its albedo). */
		if ( this->isFlagEnabled(ImposterAtlasEnabled) )
		{
			lightGenerator.declareSurfaceNormalAgreement(SurfaceImposterNormalAgreement);
			lightGenerator.declareSurfaceRelief((std::stringstream{} << '(' << ShaderVariable::ImposterReliefAxis << " * " << SurfaceImposterRelief << ')').str());
		}

		/* Subsurface Scattering component */
		{
			const auto componentIt = m_components.find(ComponentType::Subsurface);

			if ( componentIt != m_components.cend() )
			{
				lightGenerator.declareSurfaceSubsurface(
					componentIt->second->variableName(),
					MaterialUB(UniformBlock::Component::SubsurfaceColor),
					MaterialUB(UniformBlock::Component::SubsurfaceRadius)
				);

				const auto thicknessIt = m_components.find(ComponentType::SubsurfaceThickness);

				if ( thicknessIt != m_components.cend() )
				{
					lightGenerator.declareSurfaceSubsurfaceThickness(thicknessIt->second->variableName());
				}
			}
			else if ( this->property(SubsurfaceIntensityOffset) > 0.0F )
			{
				lightGenerator.declareSurfaceSubsurface(
					MaterialUB(UniformBlock::Component::SubsurfaceIntensity),
					MaterialUB(UniformBlock::Component::SubsurfaceColor),
					MaterialUB(UniformBlock::Component::SubsurfaceRadius)
				);
			}
		}

		/* Sheen component */
		{
			const auto componentIt = m_components.find(ComponentType::Sheen);

			/* ⚠️ The two maps are INDEPENDENT: a material may declare either, both or neither, so
			 * each half falls back on its own UBO scalar. Same pattern as the two specular maps. */
			const auto sheenRoughnessIt = m_components.find(ComponentType::SheenRoughness);
			const auto sheenRoughness = sheenRoughnessIt != m_components.cend()
				? sheenRoughnessIt->second->variableName()
				: MaterialUB(UniformBlock::Component::SheenRoughness);

			if ( componentIt != m_components.cend() )
			{
				lightGenerator.declareSurfaceSheen(componentIt->second->variableName(), sheenRoughness);
			}
			else if ( sheenRoughnessIt != m_components.cend() || this->property(SheenColorOffset) > 0.0F || this->property(SheenColorOffset + 1) > 0.0F || this->property(SheenColorOffset + 2) > 0.0F )
			{
				lightGenerator.declareSurfaceSheen(MaterialUB(UniformBlock::Component::SheenColor), sheenRoughness);
			}
		}

		/* Anisotropy component */
		{
			const auto componentIt = m_components.find(ComponentType::Anisotropy);

			if ( componentIt != m_components.cend() )
			{
				lightGenerator.declareSurfaceAnisotropy(
					componentIt->second->variableName(),
					MaterialUB(UniformBlock::Component::AnisotropyRotation)
				);

				if ( componentIt->second->type() == Component::Type::Texture )
				{
					lightGenerator.declareSurfaceAnisotropyDirection(
						componentIt->second->variableName() + "_dir"
					);
				}
			}
			else if ( this->property(AnisotropyOffset) != 0.0F )
			{
				lightGenerator.declareSurfaceAnisotropy(
					MaterialUB(UniformBlock::Component::Anisotropy),
					MaterialUB(UniformBlock::Component::AnisotropyRotation)
				);
			}
		}

		/* Transmission component */
		{
			if ( this->declaresTransmission() )
			{
				lightGenerator.declareSurfaceTransmission(
					this->isFlagEnabled(ShoreFoamEnabled) ? std::string{SurfaceTransmissionFoamed} : this->transmissionFactorExpression(),
					std::string{SurfaceTransmissionColor},
					MaterialUB(UniformBlock::Component::AttenuationColor),
					MaterialUB(UniformBlock::Component::AttenuationDistance),
					/* ⚠️ Depth-based opacity OVERRIDES the material thickness with the measured
					 * water column — a different physical quantity, computed from the depth grab,
					 * already in metres. The volume thickness map has no say there, by design.
					 * ⚠️ Otherwise the WORLD thickness: Beer's law divides it by attenuationDistance,
					 * a world distance (KHR_materials_volume). The mesh-space factor used to go in
					 * raw, so a scaled mesh absorbed as if it were its unscaled size — a 40-unit
					 * model shown 5 m tall absorbed over 8× its real thickness (2026-09-24). */
					m_isUsingDepthBasedOpacity ? std::string{"gpWaterColumnThickness"} : this->volumeThicknessWorldExpression(),
					/* The grab pass hands over the rendered scene in nits; the environment cubemap
					 * hands over a normalized [0,1] texel. Only the latter needs to be scaled by
					 * the sky luminance downstream. */
					m_isUsingGrabPassForTransmission
				);

				/* Depth-based opacity makes the surface the INTERFACE of a volume that reaches the scene behind it: seen
				 * from its back face, the eye is inside that volume. */
				if ( m_isUsingDepthBasedOpacity )
				{
					lightGenerator.declareSurfaceVolumeInterface(MaterialUB(UniformBlock::Component::VolumeReflectance) + ".rgb");
				}
			}
		}

		/* Iridescence component */
		{
			const auto componentIt = m_components.find(ComponentType::Iridescence);

			if ( componentIt != m_components.cend() || this->property(IridescenceFactorOffset) > 0.0F )
			{
				/* ⚠️ The thickness MAP is independent of the factor map: a material can declare
				 * either, both or neither. Its absence is not a neutral value but the spec's
				 * fallback — the thickness is then the MAXIMUM — which the light generator
				 * expresses by leaving this name empty. */
				const auto thicknessMapIt = m_components.find(ComponentType::IridescenceThickness);

				lightGenerator.declareSurfaceIridescence(
					componentIt != m_components.cend() ? componentIt->second->variableName() : MaterialUB(UniformBlock::Component::IridescenceFactor),
					MaterialUB(UniformBlock::Component::IridescenceIOR),
					MaterialUB(UniformBlock::Component::IridescenceThicknessMin),
					MaterialUB(UniformBlock::Component::IridescenceThicknessMax),
					thicknessMapIt != m_components.cend() ? thicknessMapIt->second->variableName() : std::string{}
				);
			}
		}

		/* The deferred-lighting bit: the structure is fixed by THIS program, the parameters are read live from the
		 * uniform block — exactly the two halves deferredLightingEligible() tests on the CPU. */
		const bool deferredStructure = this->deferredLightingStructure();

		m_deferredLightingCompiled.store(deferredStructure, std::memory_order_relaxed);

		if ( deferredStructure )
		{
			lightGenerator.declareDeferredLightingCondition(
				"(" + MaterialUB(UniformBlock::Component::RefractionIOR) + " == 1.5 && " +
				MaterialUB(UniformBlock::Component::SpecularFactor) + " == 1.0 && " +
				"all(equal(" + MaterialUB(UniformBlock::Component::SpecularColorFactor) + ".rgb, vec3(1.0))))"
			);
		}

		return true;
	}

	bool
	StandardResource::deferredLightingStructure () const noexcept
	{
		if ( this->isFlagEnabled(UnlitEnabled) || this->isFlagEnabled(BlendingEnabled) || this->isFlagEnabled(ShoreFoamEnabled) )
		{
			return false;
		}

		/* Refraction and transmission: the surface lets light through, the resolve shades an opaque one. */
		if ( this->declaresTransmission() || m_isUsingEnvironmentCubemapForRefraction )
		{
			return false;
		}

		/* Every lobe the resolve does not model, whether a map or a factor switched it on (setupLightGenerator()). */
		constexpr std::array< ComponentType, 13 > UnmodelledComponents{
			ComponentType::Refraction,
			ComponentType::ClearCoat,
			ComponentType::ClearCoatRoughness,
			ComponentType::ClearCoatNormal,
			ComponentType::Subsurface,
			ComponentType::SubsurfaceThickness,
			ComponentType::Sheen,
			ComponentType::SheenRoughness,
			ComponentType::Anisotropy,
			ComponentType::Iridescence,
			ComponentType::IridescenceThickness,
			ComponentType::Specular,
			ComponentType::SpecularColor
		};

		for ( const auto componentType : UnmodelledComponents )
		{
			if ( m_components.contains(componentType) )
			{
				return false;
			}
		}

		const Base::MutexLock lock{m_propertiesAccess};

		return
			m_materialProperties[ClearCoatFactorOffset] <= 0.0F &&
			m_materialProperties[SubsurfaceIntensityOffset] <= 0.0F &&
			m_materialProperties[SheenColorOffset + 0] <= 0.0F &&
			m_materialProperties[SheenColorOffset + 1] <= 0.0F &&
			m_materialProperties[SheenColorOffset + 2] <= 0.0F &&
			m_materialProperties[AnisotropyOffset] == 0.0F &&
			m_materialProperties[IridescenceFactorOffset] <= 0.0F;
	}

	bool
	StandardResource::deferredLightingParameters () const noexcept
	{
		/* F0 = ((ior - 1) / (ior + 1))² · specularFactor · specularColor = 0.04 exactly, the resolve's assumption. The
		 * GPU half is the condition declared in setupLightGenerator(): the same comparisons on the same values. */
		const Base::MutexLock lock{m_propertiesAccess};

		return
			m_materialProperties[IOROffset] == DefaultIOR &&
			m_materialProperties[SpecularFactorOffset] == DefaultSpecularFactor &&
			m_materialProperties[SpecularColorOffset + 0] == 1.0F &&
			m_materialProperties[SpecularColorOffset + 1] == 1.0F &&
			m_materialProperties[SpecularColorOffset + 2] == 1.0F;
	}

	bool
	StandardResource::deferredLightingEligible () const noexcept
	{
		return m_deferredLightingCompiled.load(std::memory_order_relaxed) && this->deferredLightingParameters();
	}

	std::string
	StandardResource::fragmentColor () const noexcept
	{
		/* For PBR, the fragment color is the albedo (base color).
		 * The actual shading is computed by the BRDF in the light generator. */
		auto base = this->albedoExpression();

		/* Blending modes of the opacity contract (rules 1 and 3): the alpha channel carries
		 * the opacity. Cutout mode (rule 2) keeps the base alpha — surviving texels are opaque. */
		if ( this->isFlagEnabled(OpacityEnabled) && !this->isFlagEnabled(AlphaTestEnabled) )
		{
			const auto componentIt = m_components.find(ComponentType::Opacity);

			std::stringstream code;

			if ( componentIt != m_components.cend() && componentIt->second->type() == Type::Texture )
			{
				/* Rule 3: the opacity variable is the amount-scaled texel (see the fragment codegen). */
				code << "vec4((" << base << ").rgb, " << componentIt->second->variableName() << ")";
			}
			else
			{
				/* Rule 1: global opacity from the material UBO. */
				code << "vec4((" << base << ").rgb, " << MaterialUB(UniformBlock::Component::Opacity) << ")";
			}

			return code.str();
		}

		return base;
	}

	std::shared_ptr< DescriptorSetLayout >
	StandardResource::descriptorSetLayout () const noexcept
	{
		return m_descriptorSetLayout;
	}

	uint32_t
	StandardResource::UBOIndex () const noexcept
	{
		return m_sharedUBOIndex;
	}

	uint32_t
	StandardResource::UBOAlignment () const noexcept
	{
		return m_sharedUniformBuffer->blockAlignedSize();
	}

	uint32_t
	StandardResource::UBOOffset () const noexcept
	{
		/* ⚠️ LOCAL offset within the element's bank — see AbstractLightEmitter::UBOOffset(). Nothing
		 * binds this today (a material owns its own descriptor set, written from
		 * getDescriptorInfoForElement(), which already applies the modulo), but the formula was the
		 * broken one and would have failed silently the day a dynamic bind started using it. */
		return static_cast< uint32_t >(m_sharedUniformBuffer->getByteOffsetForElement(m_sharedUBOIndex, 0));
	}

	const DescriptorSet *
	StandardResource::descriptorSet (uint32_t frameIndex) const noexcept
	{
		return frameIndex < m_descriptorSets.size() ? m_descriptorSets[frameIndex].get() : nullptr;
	}

	float
	StandardResource::property (size_t offset) const noexcept
	{
		const Base::MutexLock lock{m_propertiesAccess};

		return this->propertyAt(offset);
	}

	void
	StandardResource::setProperty (size_t offset, float value) noexcept
	{
		const Base::MutexLock lock{m_propertiesAccess};

		this->propertyAt(offset) = value;
	}

	std::array< float, StandardResource::MaterialPropertiesSize >
	StandardResource::propertiesSnapshot () const noexcept
	{
		const Base::MutexLock lock{m_propertiesAccess};

		return m_materialProperties;
	}

	Declaration::UniformBlock
	StandardResource::getUniformBlock (uint32_t set, uint32_t binding) const noexcept
	{
		Declaration::UniformBlock block{set, binding, Declaration::MemoryLayout::Std140, UniformBlock::Type::PBRMaterial, UniformBlock::Material};
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::AlbedoColor);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::Roughness);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::Metalness);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::NormalScale);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::SpecularFactor);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::RefractionIOR);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::IBLIntensity);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::AutoIlluminationAmount);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::AOIntensity);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::AutoIlluminationColor);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::ClearCoatFactor);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::ClearCoatRoughness);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::SubsurfaceIntensity);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::SubsurfaceRadius);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::SubsurfaceColor);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::SheenColor);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::SheenRoughness);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::Anisotropy);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::AnisotropyRotation);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::TransmissionFactor);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::AttenuationColor);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::AttenuationDistance);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::ThicknessFactor);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::HeightScale);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::IridescenceFactor);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::IridescenceIOR);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::IridescenceThicknessMin);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::IridescenceThicknessMax);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::Dispersion);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::SpecularColorFactor);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::EmissiveStrength);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::ClearCoatNormalScale);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::Opacity);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::AlphaThreshold);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::ReflectionAmount);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::RefractionAmount);
		/* Offsets 54-55. These two used to be implicit STD140 padding before the next vec4; making
		 * them explicit costs nothing and keeps the GLSL block matching the C++ offsets exactly. */
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::FogResponse);
		block.addMember(Declaration::VariableType::Float, UniformBlock::Component::DoFMask);
		/* KHR_texture_transform, indexed table: vec4 = (scale.xy, offset.zw), one entry per
		 * DISTINCT transform, plus one index per ComponentType packed four to a vec4.
		 * ⚠️ ARRAYS, not separate members: the index is read from the UBO at run time, so the
		 * lookup has to be a dynamic one. */
		block.addArrayMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::UVWTransform, UVWTransformSlots);
		block.addArrayMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::UVWRotation, UVWTransformSlots);
		block.addArrayMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::UVWIndex, UVWIndexVectors);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::ParallaxParameters);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::ParallaxHandover);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::ImposterBounds);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::ImposterGrid);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::ShoreFoamColor);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::ShoreFoamParameters);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::LightFaceParameters);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::AOResponseParameters);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::VolumeReflectance);

		return block;
	}

	bool
	StandardResource::generateVertexShaderCode (Generator::Abstract & generator, AbstractVertexStage & vertexShader) const noexcept
	{
		if ( !this->isCreated() )
		{
			TraceError{ClassId} <<
				"The PBR material '" << this->name() << "' is not created !"
				"It can't generate a vertex shader source code.";

			return false;
		}

		const auto * geometry = generator.getGeometryInterface();

		/* An imposter is a billboard the vertex stage builds from the bounds and the grid. */
		if ( this->isFlagEnabled(ImposterAtlasEnabled) && !this->enableImposterBillboarding(generator, vertexShader) )
		{
			return false;
		}

		/* The hashed cutout anchors its threshold on the rest position (see alphaCutoutStatement()). On an imposter
		 * that is the quad corner: the hash stays glued to the billboard, one cell per pixel, as the eye turns. */
		if ( this->isFlagEnabled(AlphaTestEnabled) && this->isFlagEnabled(AlphaHashedEnabled) && !vertexShader.requestSynthesizeInstruction(ShaderVariable::RestPositionModelSpace) )
		{
			TraceError{ClassId} << "Unable to synthesize the rest position for the hashed alpha test of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Check texture coordinate attributes. */
		if ( this->usingTexture() )
		{
			if ( this->usingPrimaryTextureCoordinates() && !checkPrimaryTextureCoordinates(generator, vertexShader, *this, *geometry) )
			{
				return false;
			}

			if ( this->usingSecondaryTextureCoordinates() && !checkSecondaryTextureCoordinates(generator, vertexShader, *this, *geometry) )
			{
				return false;
			}

			/* Each texture samples with its own variable (textCoords()): the 3D coordinates for a flipbook or a volume
			 * texture, the 2D ones for any other. The material's primary variable was requested above; the other one is
			 * requested here when a texture reads it, and only then (an animated albedo under a 2D normal map, a 2D albedo
			 * under an animated one). The vertex stage passes the geometry's 3D coordinates through or builds
			 * (UV, frame index) (AbstractVertexStage::synthesizeVertexTextureCoordinates()). */
			const bool primaryIs3D = this->primaryTextureCoordinatesUses3D();

			for (const auto & component : m_components | std::views::values)
			{
				const auto * texture = component->asTexture();

				if ( texture != nullptr && texture->isVolumetricTexture() != primaryIs3D )
				{
					if ( !vertexShader.requestSynthesizeInstruction(primaryIs3D ? ShaderVariable::Primary2DTextureCoordinates : ShaderVariable::Primary3DTextureCoordinates) )
					{
						return false;
					}

					break;
				}
			}
		}

		/* Check if the material needs vertex colors. */
		if ( this->usingVertexColors() )
		{
			if ( !geometry->vertexColorEnabled() )
			{
				TraceError{ClassId} <<
					"The geometry " << geometry->name() << " has no vertex color "
					"for PBR material '" << this->name() << "' !";

				return false;
			}

			vertexShader.requestSynthesizeInstruction(ShaderVariable::PrimaryVertexColor);
		}

		/* Beer's law reads the WORLD thickness (volumeThicknessWorldExpression()), on every transmission
		 * path and both quality tiers, and the grab-pass refraction scales its ray by the model scale
		 * (gpRayScale): the model scale must reach the fragment stage whenever the material transmits.
		 * ⚠️ Even with depth-based opacity: its Beer term reads the water column (already in metres), but
		 * its refraction does not — excluding it (2026-09-24) broke the ocean of `water-world` and
		 * `terrain` ('svModelScale' : undeclared identifier in the ambient pass). */
		if ( this->declaresTransmission() && !vertexShader.requestSynthesizeInstruction(ShaderVariable::ModelScale) )
		{
			TraceError{ClassId} << "Unable to synthesize the model scale for the transmission of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Reflection/IBL component setup.
		 * NOTE: Also setup for automatic reflection using bindless textures.
		 * GrabPass transmission also needs varyings (PositionWorldSpace, NormalWorldSpace, CameraWorldPosition). */
		if ( this->isComponentPresent(ComponentType::Reflection) || this->isComponentPresent(ComponentType::Refraction)
			|| m_isUsingEnvironmentCubemap || m_isUsingEnvironmentCubemapForRefraction
			|| m_isUsingEnvironmentCubemapForTransmission || m_isUsingGrabPassForTransmission )
		{
			[[maybe_unused]] const auto isCubemap = generator.renderTarget()->isCubemap();

			if ( generator.highQualityEnabled() )
			{
				vertexShader.requestSynthesizeInstruction(ShaderVariable::PositionWorldSpace);

				vertexShader.requestSynthesizeInstruction(ShaderVariable::NormalWorldSpace);

				/* NOTE: The grab-pass refraction walks a ray whose LENGTH is KHR_materials_volume's
				 * thicknessFactor, authored in MESH space — the model scale converts it to world
				 * units — and it projects the ray's exit point.
				 *
				 * ⚠️ That projection is done in VIEW space, not world space, and the reason is a
				 * hard constraint: the fragment-stage View UBO carries `projectionMatrix` but NO
				 * view matrix (see Generator::Abstract::declareViewUniformBlock()), and the
				 * matrices push constant is declared VERTEX|GEOMETRY only. View space needs
				 * nothing else — the camera sits at the origin there, so the incident direction is
				 * just normalize(positionViewSpace), and the view transform is rigid so a world
				 * length carries over unchanged.
				 *
				 * Only this path needs the view-space ones — do not hoist them. (The model scale is
				 * requested above for every transmissive material: Beer's law needs it too.) */
				if ( m_isUsingGrabPassForTransmission )
				{
					vertexShader.requestSynthesizeInstruction(ShaderVariable::PositionViewSpace);

					if ( this->isComponentPresent(ComponentType::Normal) )
					{
						vertexShader.requestSynthesizeInstruction(ShaderVariable::ViewTBNMatrix);
					}
					else
					{
						vertexShader.requestSynthesizeInstruction(ShaderVariable::NormalViewSpace);
					}
				}

				/* ⚠️ The CLEAR COAT normal map needs the world tangent frame just as much as the
				 * base one: it is a tangent-space map, and the ambient pass resolves it to world
				 * space to reflect the environment along the COAT's own normal. A material whose
				 * base is smooth and whose coat is not (ClearCoatTest's `Coat normal map` row) has
				 * no `Normal` component at all, so the frame would never be synthesized. */
				if ( this->isComponentPresent(ComponentType::Normal) || this->isComponentPresent(ComponentType::ClearCoatNormal) )
				{
					/* WORLD tangent frame: the environment normal is built and used in world space
					 * (declareEnvironmentFrame()). TangentToWorldMatrix is a VIEW-space frame outside MDI. */
					vertexShader.requestSynthesizeInstruction(ShaderVariable::WorldTBNMatrix);
				}

				if ( !EnvironmentReflection::declareCameraPosition(generator, vertexShader) )
				{
					return false;
				}
			}
			else
			{
				vertexShader.requestSynthesizeInstruction(ShaderVariable::PositionWorldSpace, VariableScope::Local);
				vertexShader.requestSynthesizeInstruction(ShaderVariable::NormalWorldSpace, VariableScope::Local);

				if ( this->isComponentPresent(ComponentType::Reflection) || m_isUsingEnvironmentCubemap )
				{
					if ( !EnvironmentReflection::declareReflectionCoordinates(generator, vertexShader) )
					{
						return false;
					}
				}

				if ( this->isComponentPresent(ComponentType::Refraction) || m_isUsingEnvironmentCubemapForRefraction )
				{
					vertexShader.declare(Declaration::StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector3, ShaderVariable::RefractionTextureCoordinates, GLSL::Smooth});

					/* NOTE: The world is Y-UP: a world direction samples the cubemap as-is (the former Y negation is gone).
					 * For refraction, we use IOR ratio: eta = 1.0 / IOR (air to material).
					 * IMPORTANT: PositionWorldSpace is NOT per-face data, it's shared for the whole cubemap,
					 * so we always use 'false' for isCubemap parameter. */
					Code(vertexShader) <<
						"float eta = 1.0 / " << MaterialUB(UniformBlock::Component::RefractionIOR) << ";" << Line::End <<
						"vec3 refractDir = refract(normalize(" << ShaderVariable::PositionWorldSpace << ".xyz - " << ViewUB(UniformBlock::Component::PositionWorldSpace, false) << ".xyz), " << ShaderVariable::NormalWorldSpace << ", eta);" << Line::End <<
						ShaderVariable::RefractionTextureCoordinates << " = refractDir;";
				}
			}
		}

		/* Parallax Occlusion Mapping vertex requirements.
		 * NOTE: POM needs the WORLD tangent frame, PositionWorldSpace and CameraWorldPosition in the
		 * fragment shader: the view vector is built in world space, so the frame must be too.
		 * ⚠️ Not TangentToWorldMatrix: despite its name it is NormalMatrix · (T, B, N), a VIEW-space
		 * frame outside MDI. The ray march used it on a world vector until 2026-09-22 and marched in
		 * a direction that turned with the camera. If Reflection/Refraction already requested these,
		 * the synthesize calls are no-ops. The layer count is a UBO value, so the code is generated
		 * whenever the material has a height map, whatever the setting says. */
		if ( m_useParallaxOcclusionMapping )
		{
			vertexShader.requestSynthesizeInstruction(ShaderVariable::PositionWorldSpace);
			vertexShader.requestSynthesizeInstruction(ShaderVariable::WorldTBNMatrix);

			/* On a terrain's detail window, the band the surface hands its relief over in: the parallax carries the rest. */
			if ( generator.shaderProgram()->hasMeshShader() && generator.isHeightfieldSurfaceEnabled() )
			{
				if ( !vertexShader.declare(Declaration::StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector2, ReliefBandVariable, GLSL::Flat}) )
				{
					return false;
				}

				Code{vertexShader} << ReliefBandVariable << " = " << MatrixPC(PushConstant::Component::MeshSurfaceRelief) << ".xy;";
			}

			/* CameraWorldPosition stage output (if not already declared by Reflection/Refraction). */
			if ( !this->isComponentPresent(ComponentType::Reflection) && !m_isUsingEnvironmentCubemap
				&& !this->isComponentPresent(ComponentType::Refraction) && !m_isUsingEnvironmentCubemapForRefraction )
			{
				if ( !EnvironmentReflection::declareCameraPosition(generator, vertexShader) )
				{
					return false;
				}
			}
		}

		return true;
	}

	bool
	StandardResource::generateTextureComponentFragmentShader (ComponentType componentType, const std::function< bool (FragmentShader &, const Texture *) > & codeGenerator, FragmentShader & fragmentShader, uint32_t materialSet) const noexcept
	{
		const auto componentIt = m_components.find(componentType);

		/* NOTE: The component must exist and use a texture. */
		if ( componentIt == m_components.cend() || componentIt->second->type() != Type::Texture )
		{
			return true;
		}

		const auto * component = componentIt->second->asTexture();

		if ( component == nullptr )
		{
			return true;
		}

		if ( !fragmentShader.declare(Declaration::Sampler{materialSet, component->binding(), component->textureType(), component->samplerName()}) )
		{
			return false;
		}

		return codeGenerator(fragmentShader, component);
	}

	bool
	StandardResource::generateSurfaceDisplacementCode (const Generator::Abstract & generator, AbstractVertexStage & stage, const SurfaceDisplacementVariables & variables, std::string & code) const noexcept
	{
		const auto componentIt = m_components.find(ComponentType::Displacement);

		if ( !m_useParallaxOcclusionMapping || componentIt == m_components.cend() || componentIt->second->type() != Type::Texture )
		{
			return false;
		}

		const auto * component = static_cast< const Texture * >(componentIt->second.get());

		/* The mesh stage reads the height through the material's own set: its UBO (heightScale, the UV
		 * transforms, the handover) and the height sampler — whose layout names the mesh stage
		 * (createDescriptorSetLayout(), Vulkan::Device::meshShadingStages()). */
		if ( !generator.declareMaterialUniformBlock(*this, stage, 0) )
		{
			return false;
		}

		const uint32_t materialSet = generator.shaderProgram()->setIndex(SetType::PerModelLayer);

		if ( !stage.declare(Declaration::Sampler{materialSet, component->binding(), component->textureType(), component->samplerName()}) )
		{
			return false;
		}

		const auto sampler = std::string{component->samplerName()};
		/* The height map's own repeat (transformedTexCoords()): the vertices are that many times farther apart in it. */
		const auto slot = static_cast< size_t >(ComponentType::Displacement);
		const auto transform = std::string{MaterialUB(UniformBlock::Component::UVWTransform)} + "[int(" + MaterialUB(UniformBlock::Component::UVWIndex) + "[" + std::to_string(slot / 4) + "][" + std::to_string(slot % 4) + "]) & 7]";

		/* ONE relief for the two techniques: the height is the parallax's (same texture, same UV transform,
		 * same heightScale in UV units, converted to metres), with the depth convention of the ray march
		 * (white = the top, depth = 1 − h). The surface says which share of it is geometry; the fragment parallax
		 * carries the rest (generateFragmentShaderCode(), `pomHandover`).
		 * ⚠️ textureLod(): a mesh stage has no derivatives. The level follows the vertex spacing, so a coarse
		 * lattice reads a coarse mip instead of aliasing the fine one. */
		std::stringstream glsl;
		glsl <<
			"const float " << variables.depth << "Lod = max(log2(max(" << variables.uvStep << " * max(abs(" << transform << ".x), abs(" << transform << ".y)) * float(textureSize(" << sampler << ", 0).x), 1.0)), 0.0);" "\n\t"
			"const float " << variables.depth << " = (1.0 - textureLod(" << sampler << ", " << this->transformedTexCoords(ComponentType::Displacement, component, variables.uv) << ", " << variables.depth << "Lod)." << component->sourceChannelSwizzle() << ")"
				" * " << MaterialUB(UniformBlock::Component::HeightScale) << " * " << variables.metresPerUV << " * " << variables.geometryShare << ";";

		code = glsl.str();

		return true;
	}

	void
	StandardResource::declareEnvironmentFrame (FragmentShader & fragmentShader) const noexcept
	{
		EnvironmentReflection::declareFrame(fragmentShader, this->isComponentPresent(ComponentType::Normal) ? SurfaceNormalVector : "");
	}

	const char *
	StandardResource::textCoords (const Texture * component) const noexcept
	{
		if ( component->isVolumetricTexture() )
		{
			return ShaderVariable::Primary3DTextureCoordinates;
		}

		if ( m_pomGenerationActive )
		{
			return ShaderVariable::ParallaxTextureCoordinates;
		}

		return ShaderVariable::Primary2DTextureCoordinates;
	}

	bool
	StandardResource::sharesFetch (uint32_t binding) const noexcept
	{
		const auto * const textureBinding = std::ranges::find_if(m_textureBindings, [binding] (const TextureBinding & entry) {
			return entry.leader->binding() == binding;
		});

		if ( textureBinding == m_textureBindings.end() || textureBinding->leader->isVolumetricTexture() )
		{
			return false;
		}

		/* NOTE: D10, a CANONICAL texture only: its readers share one UV transform by construction (D11). */
		const auto texture = textureBinding->leader->textureResource();

		if ( texture == nullptr || !texture->name().starts_with(PackRecipe::NamePrefix) )
		{
			return false;
		}

		const auto readers = std::ranges::count_if(m_components, [binding] (const auto & entry) {
			return entry.first != ComponentType::Displacement && entry.second != nullptr && entry.second->type() == Type::Texture && static_cast< const Texture * >(entry.second.get())->binding() == binding;
		});

		return readers >= 2;
	}

	std::string
	StandardResource::texelExpression (ComponentType componentType, const Texture * component) const noexcept
	{
		if ( this->sharesFetch(component->binding()) )
		{
			return "materialTexel" + std::to_string(component->binding());
		}

		return "texture(" + std::string{component->samplerName()} + ", " + this->transformedTexCoords(componentType, component) + ")";
	}

	bool
	StandardResource::declareSharedFetches (FragmentShader & fragmentShader, uint32_t materialSet) const noexcept
	{
		for ( const auto & [componentType, component] : m_components )
		{
			if ( component == nullptr || component->type() != Type::Texture )
			{
				continue;
			}

			const auto * texture = static_cast< const Texture * >(component.get());

			/* NOTE: Declared by the binding's leader only (the first component in ComponentType order). */
			const bool isLeader = std::ranges::any_of(m_textureBindings, [texture] (const TextureBinding & entry) { return entry.leader == texture; });

			if ( !isLeader || !this->sharesFetch(texture->binding()) )
			{
				continue;
			}

			if ( !fragmentShader.declare(Declaration::Sampler{materialSet, texture->binding(), texture->textureType(), texture->samplerName()}) )
			{
				return false;
			}

			Code{fragmentShader, Location::Top} << "const vec4 materialTexel" << texture->binding() << " = texture(" << texture->samplerName() << ", " << this->transformedTexCoords(componentType, texture) << ");";
		}

		return true;
	}

	std::string
	StandardResource::transformedTexCoords (ComponentType componentType, const Texture * component, const std::string & coordinates) const noexcept
	{
		/* The UV transform (KHR_texture_transform / JSON "UVW" keys) is applied UNCONDITIONALLY —
		 * the neutral table entry is the identity, and going through the UBO (values, never GLSL
		 * literals) respects the shader program cache contract. 2D coordinates only: volumetric
		 * textures keep the plain lookup.
		 *
		 * ⚠️ Every ComponentType is served since 2026-09-14. It used to be a switch over SIX types
		 * — albedo, roughness, metalness, normal, AO, emissive — with everything else falling
		 * through to plain coordinates: the sheen, clear coat, specular, iridescence, transmission
		 * and volume maps were sampled untransformed, and SheenCloth, which tiles its sheen maps
		 * THIRTY times, read them at 1/30 of the authored frequency. */
		if ( component->isVolumetricTexture() )
		{
			return textCoords(component);
		}

		/* ⚠️ The component type picks the INDEX SLOT, which is the same for every material and so
		 * may be a literal; the VALUE it holds is the per-material table entry and comes from the
		 * UBO. Baking that value instead would hand one material's transform to another the moment
		 * they share a program — the cache keys on the descriptor layout and the flag bits, never
		 * on values. */
		const auto slot = static_cast< size_t >(componentType);
		const auto index =
			std::string{MaterialUB(UniformBlock::Component::UVWIndex)} + "[" + std::to_string(slot / 4) + "][" + std::to_string(slot % 4) + "]";
		/* With the secondary set in use, the entry also carries the map's set in bit 3 (syncComponentUVWTransforms()). */
		const bool secondarySet = this->usingSecondaryTextureCoordinates();
		const auto entry = secondarySet ? "(int(" + index + ") & 7)" : "int(" + index + ")";
		std::string baseCoordinates = coordinates;

		if ( baseCoordinates.empty() )
		{
			baseCoordinates = std::string{textCoords(component)};

			if ( secondarySet )
			{
				baseCoordinates = "((int(" + index + ") & 8) != 0 ? " + std::string{ShaderVariable::Secondary2DTextureCoordinates} + " : " + baseCoordinates + ")";
			}
		}
		const auto transform = std::string{MaterialUB(UniformBlock::Component::UVWTransform)} + "[" + entry + "]";
		const auto rotation = std::string{MaterialUB(UniformBlock::Component::UVWRotation)} + "[" + entry + "]";

		/* KHR_texture_transform composes its matrix as translation * rotation * scale, so the
		 * order below is SCALE, then ROTATE, then OFFSET — swapping rotation and offset rotates
		 * the offset too and lands the texture somewhere else entirely.
		 *
		 * ⚠️ The extension's rotation matrix is [cos, sin ; -sin, cos] — note the sign is on the
		 * BOTTOM-LEFT, which is a clockwise rotation in UV space, the opposite of the usual maths
		 * convention. GLSL's mat2 is COLUMN-major, so that matrix is written mat2(cos, -sin, sin,
		 * cos): first pair is column 0. Getting either of those backwards produces a rotation of
		 * the right magnitude in the wrong direction — which looks like a plausible result.
		 *
		 * A neutral rotation is (1, 0), i.e. mat2(1, 0, 0, 1) — the identity, so a material that
		 * declares no rotation computes `1*x + 0*y` and comes out unchanged. */
		std::stringstream expression;
		expression <<
			"(mat2(" << rotation << ".x, -" << rotation << ".y, " << rotation << ".y, " << rotation << ".x)"
			" * (" << baseCoordinates << " * " << transform << ".xy)"
			" + " << transform << ".zw)";

		return expression.str();
	}

	bool
	StandardResource::generateBindlessReflectionFragmentShader (const Generator::Abstract & generator, FragmentShader & fragmentShader) const noexcept
	{
		/* The roughness is the one of setupLightGenerator(): the component's variable, which already folds the source
		 * channel, the inversion and the factor, else the value of the material block. */
		const auto componentIt = m_components.find(ComponentType::Roughness);

		return EnvironmentReflection::generateReflection(
			generator,
			fragmentShader,
			this->isComponentPresent(ComponentType::Normal) ? SurfaceNormalVector : "",
			componentIt != m_components.cend() ? std::string{componentIt->second->variableName()} : MaterialUB(UniformBlock::Component::Roughness)
		);
	}

	bool
	StandardResource::generateBindlessRefractionFragmentShader (const Generator::Abstract & generator, FragmentShader & fragmentShader) const noexcept
	{
		/* NOTE: For automatic refraction with bindless textures, we use the scene's environment
		 * cubemap from the bindless array. No per-material refraction component is needed. */

		/* Get the bindless set index from the program. */
		const auto bindlessSetIndex = generator.shaderProgram()->setIndex(SetType::PerBindless);

		/* Enable the nonuniform qualifier extension. */
		fragmentShader.setExtensionBehavior(GLSL::Extension::NonUniformQualifier, GLSL::Extension::Require);

		/* The frame's IBL group comes from the view block (ViewIBLCubeIndex()): idempotent. */
		if ( !generator.declareViewUniformBlock(fragmentShader) )
		{
			return false;
		}

		/* Declare the global bindless cubemap array (unbounded). Several features and
		 * subsystems (materials, LightGenerator) declare it on use; a re-declaration is a
		 * silent no-op (see the Saphir declare de-duplication contract). */
		if ( !fragmentShader.declare(Declaration::Sampler{
			bindlessSetIndex,
			BindlessTextureManager::TextureCubeBinding,
			GLSL::SamplerCube,
			Bindless::TexturesCube,
			Declaration::Sampler::UnboundedArray}) )
		{
			TraceError{ClassId} << "Failed to declare bindless cubemap sampler array for refraction !";

			return false;
		}

		/* Generate the refraction sampling code using bindless textures. */
		if ( generator.highQualityEnabled() )
		{
			/* High quality: compute refraction direction in fragment shader.
			 * NOTE: Reuse reflectionNormal and reflectionI if already declared by reflection (explicit component or bindless).
			 * When m_isUsingEnvironmentCubemap is true, bindless reflection is always generated before refraction. */
			const bool reflectionAlreadyDeclared = this->isComponentPresent(ComponentType::Reflection) || m_isUsingEnvironmentCubemap;

			if ( !reflectionAlreadyDeclared )
			{
				/* The environment frame (world-space normal facing the viewer + incident vector): ONE definition. */
				this->declareEnvironmentFrame(fragmentShader);

			}

			/* NOTE: The world is Y-UP: a world direction samples the cubemap as-is (the former Y negation is gone).
			 * For refraction, eta = 1.0 / IOR (air to material).
			 * When chromatic dispersion is enabled, sample R/G/B with separate IORs (Cauchy dispersion). */
			if ( this->property(DispersionOffset) > 0.0F )
			{
				/* Chromatic dispersion: 3 refraction rays with different IORs per channel. */
				Code(fragmentShader, Location::Top) <<
					"const float baseIOR = " << MaterialUB(UniformBlock::Component::RefractionIOR) << ";" << Line::End <<
					"const float dispersionSpread = (baseIOR - 1.0) * " << MaterialUB(UniformBlock::Component::Dispersion) << " / 20.0;" << Line::End <<
					"const float etaR = 1.0 / (baseIOR - dispersionSpread * 0.5);" << Line::End <<
					"const float etaG = 1.0 / baseIOR;" << Line::End <<
					"const float etaB = 1.0 / (baseIOR + dispersionSpread * 0.5);" << Line::End <<
					"const vec3 refractDirR = refract(reflectionI, reflectionNormal, etaR);" << Line::End <<
					"const vec3 refractDirG = refract(reflectionI, reflectionNormal, etaG);" << Line::End <<
					"const vec3 refractDirB = refract(reflectionI, reflectionNormal, etaB);" << Line::End <<
					"float convergR = texture(" << Bindless::TexturesCube << "[" << GLSL::Functions::NonUniformEXT << "(" << ViewIBLCubeIndex(BindlessTextureManager::EnvironmentCubemapSlot) << ")]" << ", refractDirR).r;" << Line::End <<
					"float convergG = texture(" << Bindless::TexturesCube << "[" << GLSL::Functions::NonUniformEXT << "(" << ViewIBLCubeIndex(BindlessTextureManager::EnvironmentCubemapSlot) << ")]" << ", refractDirG).g;" << Line::End <<
					"float convergB = texture(" << Bindless::TexturesCube << "[" << GLSL::Functions::NonUniformEXT << "(" << ViewIBLCubeIndex(BindlessTextureManager::EnvironmentCubemapSlot) << ")]" << ", refractDirB).b;" << Line::End <<
					"const vec4 " << SurfaceRefractionColor << " = vec4(convergR, convergG, convergB, 1.0);";
			}
			else
			{
				Code(fragmentShader, Location::Top) <<
					"const float refractionEta = 1.0 / " << MaterialUB(UniformBlock::Component::RefractionIOR) << ";" << Line::End <<
					"const vec3 refractDir = refract(reflectionI, reflectionNormal, refractionEta);" << Line::End <<
					"const vec3 " << ShaderVariable::RefractionTextureCoordinates << " = refractDir;" << Line::End <<
					"const vec4 " << SurfaceRefractionColor << " = texture(" << Bindless::TexturesCube << "[" << GLSL::Functions::NonUniformEXT << "(" << ViewIBLCubeIndex(BindlessTextureManager::EnvironmentCubemapSlot) << ")]" << ", " << ShaderVariable::RefractionTextureCoordinates << ");";
			}
		}
		else
		{
			/* Low quality: use pre-computed refraction coordinates from vertex shader.
			 * NOTE: Refraction direction was already computed in vertex shader and passed via RefractionTextureCoordinates. */
			Code(fragmentShader, Location::Top) <<
				"const vec4 " << SurfaceRefractionColor << " = texture(" << Bindless::TexturesCube << "[" << GLSL::Functions::NonUniformEXT << "(" << ViewIBLCubeIndex(BindlessTextureManager::EnvironmentCubemapSlot) << ")]" << ", " << ShaderVariable::RefractionTextureCoordinates << ");";
		}

		return true;
	}

	bool
	StandardResource::generateBindlessTransmissionFragmentShader (const Generator::Abstract & generator, FragmentShader & fragmentShader) const noexcept
	{
		/* NOTE: For automatic transmission with bindless textures, we sample the scene's prefiltered
		 * environment cubemap with LOD based on roughness for frosted glass effects. */

		/* Get the bindless set index from the program. */
		const auto bindlessSetIndex = generator.shaderProgram()->setIndex(SetType::PerBindless);

		/* Enable the nonuniform qualifier extension. */
		fragmentShader.setExtensionBehavior(GLSL::Extension::NonUniformQualifier, GLSL::Extension::Require);

		/* The frame's IBL group comes from the view block (ViewIBLCubeIndex()): idempotent. */
		if ( !generator.declareViewUniformBlock(fragmentShader) )
		{
			return false;
		}

		/* Declare the global bindless cubemap array (unbounded). Several features and
		 * subsystems (materials, LightGenerator) declare it on use; a re-declaration is a
		 * silent no-op (see the Saphir declare de-duplication contract). */
		if ( !fragmentShader.declare(Declaration::Sampler{
			bindlessSetIndex,
			BindlessTextureManager::TextureCubeBinding,
			GLSL::SamplerCube,
			Bindless::TexturesCube,
			Declaration::Sampler::UnboundedArray}) )
		{
			TraceError{ClassId} << "Failed to declare bindless cubemap sampler array for transmission !";

			return false;
		}

		/* Generate the transmission sampling code using bindless prefiltered cubemap. */
		if ( generator.highQualityEnabled() )
		{
			/* Ensure reflectionI and reflectionNormal are available.
			 * If reflection or refraction already declared them, reuse; otherwise declare them. */
			const bool reflectionAlreadyDeclared = this->isComponentPresent(ComponentType::Reflection) || m_isUsingEnvironmentCubemap || this->isComponentPresent(ComponentType::Refraction) || m_isUsingEnvironmentCubemapForRefraction;

			if ( !reflectionAlreadyDeclared )
			{
				/* The environment frame (world-space normal facing the viewer + incident vector): ONE definition. */
				this->declareEnvironmentFrame(fragmentShader);

			}

			/* Sample the REAL prefiltered cubemap (reserved slot 2) — the frosted-glass LOD
			 * used to read the raw environment whose mips did not even exist.
			 * NOTE: Transmission goes through the surface (not reflected), so we use the view direction
			 * as-is: the world is Y-UP, the former cubemap Y flip is gone.
			 * The LOD reads the per-pixel roughness variable when a texture component drives it
			 * (the UBO scalar is only the FACTOR in that case), the UBO value otherwise. */
			const auto componentIt = m_components.find(ComponentType::Roughness);
			const auto transmissionRoughness = componentIt != m_components.cend()
				? componentIt->second->variableName()
				: std::string{MaterialUB(UniformBlock::Component::Roughness)};

			Code(fragmentShader, Location::Top) <<
				"const vec3 transmissionDir = reflectionI;" << Line::End <<
				"const float transmissionLod = clamp(" << transmissionRoughness << ", 0.0, 1.0) * " << (IBLTexture::PrefilteredMipLevels - 1) << ".0;" << Line::End <<
				"const vec3 " << SurfaceTransmissionColor << " = textureLod(" << Bindless::TexturesCube << "[" << GLSL::Functions::NonUniformEXT << "(" << ViewIBLCubeIndex(BindlessTextureManager::PrefilteredCubemapSlot) << ")]" << ", transmissionDir, transmissionLod).rgb;";
		}
		else
		{
			/* Low quality: sample at a fixed LOD using the reflection coordinates (view direction approximation). */
			Code(fragmentShader, Location::Top) <<
				"const vec3 transmissionDir = " << ShaderVariable::ReflectionTextureCoordinates << ";" << Line::End <<
				"const vec3 " << SurfaceTransmissionColor << " = textureLod(" << Bindless::TexturesCube << "[" << GLSL::Functions::NonUniformEXT << "(" << ViewIBLCubeIndex(BindlessTextureManager::PrefilteredCubemapSlot) << ")]" << ", transmissionDir, 3.0).rgb;";
		}

		return true;
	}

	bool
	StandardResource::generateGrabPassTransmissionFragmentShader (const Generator::Abstract & generator, FragmentShader & fragmentShader) const noexcept
	{
		/* NOTE: Screen-space transmission using the GrabPass texture (bindless 2D slot 4).
		 * Samples the captured framebuffer with UV distortion based on IOR and surface normal
		 * to simulate real refraction of the actual scene background. */

		/* Get the bindless set index from the program. */
		const auto bindlessSetIndex = generator.shaderProgram()->setIndex(SetType::PerBindless);

		/* Enable the nonuniform qualifier extension. */
		fragmentShader.setExtensionBehavior(GLSL::Extension::NonUniformQualifier, GLSL::Extension::Require);

		/* Declare the bindless 2D texture array. NOTE: Another path may have declared it already: a re-declaration of
		 * the unbounded array is ignored and succeeds, so a failure here is an invalid declaration (already traced). */
		if ( !fragmentShader.declare(Declaration::Sampler{
			bindlessSetIndex,
			BindlessTextureManager::Texture2DBinding,
			GLSL::Sampler2D,
			Bindless::Textures2D,
			Declaration::Sampler::UnboundedArray}) )
		{
			return false;
		}

		/* ⚠️ FROSTED GLASS: a rough transmissive surface must read a BLURRED copy of the scene
		 * behind it, which is a LOD away now that the colour grab pass carries a mip chain
		 * (Graphics/GrabPass.cpp). The mapping is the Khronos reference's, verbatim:
		 *
		 *   applyIorToRoughness(r, ior) = r * clamp(ior * 2 - 2, 0, 1)
		 *   lod                         = log2(framebufferWidth) * applyIorToRoughness(...)
		 *
		 * The IOR term is what keeps an ior of 1 (air) perfectly sharp however rough the
		 * surface claims to be: with no refractive interface there is nothing to scatter.
		 *
		 * ⚠️ The roughness comes from the TEXTURE variable when a map drives it — the UBO
		 * scalar is only the FACTOR in that case — exactly as the cubemap transmission path
		 * resolves it. Reading the UBO unconditionally would blur a rough-mapped surface
		 * uniformly. */
		const auto roughnessComponent = m_components.find(ComponentType::Roughness);
		const auto blurRoughness = roughnessComponent != m_components.cend()
			? roughnessComponent->second->variableName()
			: std::string{MaterialUB(UniformBlock::Component::Roughness)};

		const auto grabPassSampler = std::string{Bindless::Textures2D} + "[" + GLSL::Functions::NonUniformEXT + "(" + std::to_string(BindlessTextureManager::GrabPassSlot) + ")]";

		if ( generator.highQualityEnabled() )
		{
			/* High quality: use reflectionNormal and reflectionI for accurate per-pixel refraction. */
			const bool reflectionAlreadyDeclared = this->isComponentPresent(ComponentType::Reflection) || m_isUsingEnvironmentCubemap
				|| this->isComponentPresent(ComponentType::Refraction) || m_isUsingEnvironmentCubemapForRefraction;

			if ( !reflectionAlreadyDeclared )
			{
				/* The environment frame (world-space normal facing the viewer + incident vector): ONE definition. */
				this->declareEnvironmentFrame(fragmentShader);

			}

			/* ⚠️⚠️ The screen-space displacement is the PROJECTION of the refraction ray's exit
			 * point, never a world direction used as a UV.
			 *
			 * KHR_materials_volume gives the ray its LENGTH: thicknessFactor, authored in mesh
			 * space, hence the model scale. The exit point is projected with the view-projection
			 * and the SCREEN DELTA against the fragment's own projected position is what offsets
			 * the sample. Taking the delta rather than the projected point outright (which is what
			 * the Khronos reference does) makes the result immune to the TAA sub-pixel jitter: the
			 * jitter is a constant NDC translation and cancels exactly in a difference, whereas
			 * gl_FragCoord already carries it.
			 *
			 * ⚠️ This replaced `gpRefractDir.xy * thicknessFactor * 0.05`, wrong twice over: it
			 * used WORLD x/y as if they were SCREEN x/y (only true for a camera looking down -Z
			 * unrotated), and the magic 0.05 was calibrated when thicknessFactor was pinned to the
			 * engine default 1.0. Real assets supply real thicknesses — 0.01 and 0.1 on
			 * IridescentDishWithOlives.glb — which collapsed the displacement to 0.05 % of the
			 * screen and made glass look flat. Do NOT "fix" a flat look by forcing the thickness
			 * back to 1.0: measured A/B, that makes the cover MORE opaque, not less.
			 *
			 * ⚠️ Everything here is in VIEW space: the fragment-stage View UBO carries
			 * `projectionMatrix` but no view matrix, and the matrices push constant is
			 * VERTEX|GEOMETRY only. In view space the camera is the origin, so the incident
			 * direction is normalize(positionViewSpace) and the projection alone closes the
			 * computation. The view transform is rigid, so the ray LENGTH — a world quantity —
			 * carries over untouched.
			 *
			 * ⚠️ Cubemap render targets take the no-displacement path: their View UBO is a
			 * different block, indexed per face by gl_ViewIndex, a VERTEX input. No grab pass is
			 * ever filled for a cubemap target anyway — the blit reads the swap chain — so the
			 * sample would be stale regardless. */
			const auto projectedRayAvailable = !generator.renderTarget()->isCubemap();

			if ( projectedRayAvailable )
			{
				static_cast< void >(generator.declareViewUniformBlock(fragmentShader));

				Declaration::Function grabPassRefractionOffset{"grabPassRefractionOffset", GLSL::FloatVector2};
				grabPassRefractionOffset.addInParameter(GLSL::FloatVector3, "refractDirView");
				grabPassRefractionOffset.addInParameter(GLSL::FloatVector3, "rayScale");
				grabPassRefractionOffset.addInParameter(GLSL::FloatVector4, "clipHere");
				grabPassRefractionOffset.addInParameter(GLSL::Matrix4, "projection");
				Code{grabPassRefractionOffset, Location::Output} <<
					"/* Total internal reflection: refract() returns the zero vector, and normalizing"
					" it is a NaN that would poison the whole sample. No displacement instead. */" << Line::End <<
					"const float lengthSq = dot(refractDirView, refractDirView);" << Line::End <<
					"if ( lengthSq <= 0.0 ) { return vec2(0.0); }" << Line::End <<
					"/* The view transform is rigid, so the ray length is the world one. */" << Line::End <<
					"const vec3 exitOffset = (refractDirView * inversesqrt(lengthSq)) * rayScale;" << Line::End <<
					"const vec4 clipExit = clipHere + projection * vec4(exitOffset, 0.0);" << Line::End <<
					"/* Behind the eye, or on it: the perspective divide is meaningless there. */" << Line::End <<
					"if ( clipExit.w <= 0.0 || clipHere.w <= 0.0 ) { return vec2(0.0); }" << Line::End <<
					"/* NDC delta, halved because the NDC -> UV map is x * 0.5 + 0.5 and the"
					" constant cancels. The TAA jitter cancels here too — it is a constant NDC"
					" translation carried by both terms. */" << Line::End <<
					"return (clipExit.xy / clipExit.w - clipHere.xy / clipHere.w) * 0.5;";

				if ( !fragmentShader.declare(grabPassRefractionOffset) )
				{
					return false;
				}

				/* The perturbed normal in VIEW space. ViewTBNMatrix maps view -> tangent (it is
				 * built as transpose(mat3(viewT, viewB, viewN))), so its transpose brings the
				 * tangent-space normal back to view space — the same expression LightGenerator
				 * uses for its own "N". */
				const auto viewNormal = this->isComponentPresent(ComponentType::Normal)
					? "normalize(transpose(" + std::string{ShaderVariable::ViewTBNMatrix} + ") * " + std::string{SurfaceNormalVector} + ")"
					: "normalize(" + std::string{ShaderVariable::NormalViewSpace} + ")";

				Code(fragmentShader, Location::Top) <<
					"const mat4 gpProjection = " << ViewUB(UniformBlock::Component::ProjectionMatrix, false) << ";" << Line::End <<
					"const vec3 gpPosView = " << ShaderVariable::PositionViewSpace << ".xyz;" << Line::End <<
					"/* The camera IS the origin in view space. */" << Line::End <<
					"const vec3 gpIncidentView = normalize(gpPosView);" << Line::End <<
					/* ⚠️ The interface of a volume (depth-based opacity) seen from INSIDE it: refract() wants the normal
					 * facing the incident ray, and the index ratio the other way round (gpEtaOf() below). */
					"const vec3 gpNormalView = " << (m_isUsingDepthBasedOpacity ? "(gl_FrontFacing ? 1.0 : -1.0) * " : "") << viewNormal << ";" << Line::End <<
					"const vec4 gpClipHere = gpProjection * vec4(gpPosView, 1.0);";
			}

			/* The index ratio of the refraction, incident medium over transmitted one: 1 / n entering the volume. The
			 * interface of a volume (depth-based opacity) seen from INSIDE it (its back face) leaves it: n. Past the
			 * critical angle refract() then answers a null vector — no offset, and the Fresnel split gives that pixel
			 * to the reflection alone (LightGenerator::declareSurfaceVolumeInterface()). */
			const auto gpEtaOf = [this] (const std::string & index) -> std::string {
				if ( m_isUsingDepthBasedOpacity )
				{
					return "(gl_FrontFacing ? 1.0 / " + index + " : " + index + ")";
				}

				return "1.0 / " + index;
			};

			if ( this->property(DispersionOffset) > 0.0F )
			{
				/* Chromatic dispersion: 3 GrabPass samples with different IOR offsets per channel. */
				Code(fragmentShader, Location::Top) <<
					"vec2 gpScreenUV = gl_FragCoord.xy / vec2(textureSize(" << grabPassSampler << ", 0));" << Line::End <<
					"/* Frosted glass: roughness -> mip level of the grab pass. */" << Line::End <<
					"float gpBlurLod = log2(float(textureSize(" << grabPassSampler << ", 0).x)) * clamp(" << blurRoughness << " * clamp(" << MaterialUB(UniformBlock::Component::RefractionIOR) << " * 2.0 - 2.0, 0.0, 1.0), 0.0, 1.0);" << Line::End <<
					"float baseIOR = " << MaterialUB(UniformBlock::Component::RefractionIOR) << ";" << Line::End <<
					"float gpSpread = (baseIOR - 1.0) * " << MaterialUB(UniformBlock::Component::Dispersion) << " / 20.0;" << Line::End <<
					"float gpEtaR = " << gpEtaOf("(baseIOR - gpSpread * 0.5)") << ";" << Line::End <<
					"float gpEtaG = " << gpEtaOf("baseIOR") << ";" << Line::End <<
					"float gpEtaB = " << gpEtaOf("(baseIOR + gpSpread * 0.5)") << ";" << Line::End <<
					(projectedRayAvailable
						? "vec3 gpRefractDirR = refract(gpIncidentView, gpNormalView, gpEtaR);\n"
						  "vec3 gpRefractDirG = refract(gpIncidentView, gpNormalView, gpEtaG);\n"
						  "vec3 gpRefractDirB = refract(gpIncidentView, gpNormalView, gpEtaB);\n"
						  "vec3 gpRayScale = " + this->volumeThicknessExpression() + " * " + std::string{ShaderVariable::ModelScale} + ";\n"
						  "vec2 gpOffsetR = grabPassRefractionOffset(gpRefractDirR, gpRayScale, gpClipHere, gpProjection);\n"
						  "vec2 gpOffsetG = grabPassRefractionOffset(gpRefractDirG, gpRayScale, gpClipHere, gpProjection);\n"
						  "vec2 gpOffsetB = grabPassRefractionOffset(gpRefractDirB, gpRayScale, gpClipHere, gpProjection);\n"
						: std::string{"vec2 gpOffsetR = vec2(0.0);\n"
						  "vec2 gpOffsetG = vec2(0.0);\n"
						  "vec2 gpOffsetB = vec2(0.0);\n"}) <<
					"float convergR = textureLod(" << grabPassSampler << ", clamp(gpScreenUV + gpOffsetR, vec2(0.001), vec2(0.999)), gpBlurLod).r;" << Line::End <<
					"float convergG = textureLod(" << grabPassSampler << ", clamp(gpScreenUV + gpOffsetG, vec2(0.001), vec2(0.999)), gpBlurLod).g;" << Line::End <<
					"float convergB = textureLod(" << grabPassSampler << ", clamp(gpScreenUV + gpOffsetB, vec2(0.001), vec2(0.999)), gpBlurLod).b;" << Line::End <<
					"const vec3 " << SurfaceTransmissionColor << " = vec3(convergR, convergG, convergB);";
			}
			else
			{
				/* Standard GrabPass refraction without dispersion. */
				Code(fragmentShader, Location::Top) <<
					"vec2 gpScreenUV = gl_FragCoord.xy / vec2(textureSize(" << grabPassSampler << ", 0));" << Line::End <<
					"/* Frosted glass: roughness -> mip level of the grab pass. */" << Line::End <<
					"float gpBlurLod = log2(float(textureSize(" << grabPassSampler << ", 0).x)) * clamp(" << blurRoughness << " * clamp(" << MaterialUB(UniformBlock::Component::RefractionIOR) << " * 2.0 - 2.0, 0.0, 1.0), 0.0, 1.0);" << Line::End <<
					"float gpEta = " << gpEtaOf(std::string{MaterialUB(UniformBlock::Component::RefractionIOR)}) << ";" << Line::End <<
					(projectedRayAvailable
						? "vec3 gpRefractDir = refract(gpIncidentView, gpNormalView, gpEta);\n"
						  "vec3 gpRayScale = " + this->volumeThicknessExpression() + " * " + std::string{ShaderVariable::ModelScale} + ";\n"
						  "vec2 gpOffset = grabPassRefractionOffset(gpRefractDir, gpRayScale, gpClipHere, gpProjection);\n"
						: std::string{"vec2 gpOffset = vec2(0.0);\n"}) <<
					"vec2 gpRefractedUV = clamp(gpScreenUV + gpOffset, vec2(0.001), vec2(0.999));" << Line::End <<
					"const vec3 " << SurfaceTransmissionColor << " = textureLod(" << grabPassSampler << ", gpRefractedUV, gpBlurLod).rgb;";
			}
		}
		else
		{
			/* Low quality: a crude offset from the world normal — this tier has no per-pixel
			 * refraction basis. The roughness blur still applies: it costs one textureLod and it
			 * is the cheap tier's best approximation of frosted glass. */
			Code(fragmentShader, Location::Top) <<
				"vec2 gpScreenUV = gl_FragCoord.xy / vec2(textureSize(" << grabPassSampler << ", 0));" << Line::End <<
				"float gpBlurLod = log2(float(textureSize(" << grabPassSampler << ", 0).x)) * clamp(" << blurRoughness << " * clamp(" << MaterialUB(UniformBlock::Component::RefractionIOR) << " * 2.0 - 2.0, 0.0, 1.0), 0.0, 1.0);" << Line::End <<
				"vec2 gpOffset = " << ShaderVariable::NormalWorldSpace << ".xy * " << this->volumeThicknessExpression() << " * 0.03;" << Line::End <<
				"vec2 gpRefractedUV = clamp(gpScreenUV + gpOffset, vec2(0.001), vec2(0.999));" << Line::End <<
				"const vec3 " << SurfaceTransmissionColor << " = textureLod(" << grabPassSampler << ", gpRefractedUV, gpBlurLod).rgb;";
		}

		/* Depth-based opacity: sample the grab pass depth buffer to compute water column thickness. */
		if ( m_isUsingDepthBasedOpacity )
		{
			/* Ensure the view UBO is declared in the fragment shader (needed for near/far planes). */
			static_cast< void >(generator.declareViewUniformBlock(fragmentShader));

			/* The two depths are the ones of a perspective view: 1 at the near plane, 0 at the far one. */
			static_assert(ViewDepthConvention == DepthConvention::Reversed);

			Code(fragmentShader, Location::Top) <<
				Line::End <<
				"/* Depth-based water opacity */" << Line::End <<
				"float gpSceneDepth = texture(" << Bindless::Textures2D << "[" << GLSL::Functions::NonUniformEXT << "(" << BindlessTextureManager::GrabPassDepthSlot << ")]" << ", gpScreenUV).r;" << Line::End <<
				"float gpNear = " << UniformBlock::View << "." << UniformBlock::Component::ViewProperties << ".z;" << Line::End <<
				"float gpFar = " << UniformBlock::View << "." << UniformBlock::Component::ViewProperties << ".w;" << Line::End <<
				"float gpLinearSceneDepth = gpNear * gpFar / (gpNear + gpSceneDepth * (gpFar - gpNear));" << Line::End <<
				"float gpLinearWaterDepth = gpNear * gpFar / (gpNear + gl_FragCoord.z * (gpFar - gpNear));" << Line::End <<
				/* ⚠️ Seen from INSIDE the volume (the back face: a sea seen from under it), what lies behind the surface is
				 * not the volume — it is the air, and the sky behind it reads as kilometres of column, a full absorption.
				 * No column there: the water between the eye and the surface is the underwater view's
				 * (Effects::Atmosphere::WaterVolume, engine item underwater-view). */
				"float gpWaterColumnThickness = gl_FrontFacing ? max(gpLinearSceneDepth - gpLinearWaterDepth, 0.0) : 0.0;";
		}

		return true;
	}

	bool
	StandardResource::generateFragmentShaderCode (Generator::Abstract & generator, LightGenerator & lightGenerator, FragmentShader & fragmentShader) const noexcept
	{
		if ( !this->isCreated() )
		{
			TraceError{ClassId} <<
				"The PBR material '" << this->name() << "' is not created !"
				"It can't generate a fragment shader source code.";

			return false;
		}

		if ( !generator.declareMaterialUniformBlock(*this, fragmentShader, 0) )
		{
			return false;
		}

		const uint32_t materialSet = generator.shaderProgram()->setIndex(SetType::PerModelLayer);

		/* Parallax Occlusion Mapping (Height component).
		 * NOTE: Must be generated FIRST, before any other texture sampling, so that every subsequent
		 * texture() call reads the parallax-displaced UVs (pomTexCoords, returned by textCoords()).
		 * The layer count and the fade distances are UBO values (parallaxParameters): a count of 0
		 * leaves pomTexCoords on the mesh UVs, bit-exact, and a program is shared by every material
		 * with the same layout whatever their counts. */
		m_pomGenerationActive = m_useParallaxOcclusionMapping;

		if ( m_pomGenerationActive )
		{
			if ( !this->generateTextureComponentFragmentShader(ComponentType::Displacement, [this, &generator] (FragmentShader & shader, const Texture * component) {
				/* The height is sampled through the height component's own UV transform, while the
				 * march itself runs in MESH UV space: that is the space the tangent frame describes, and
				 * the one every other component transforms from. transformedTexCoords() is written in
				 * terms of pomTexCoords; it is re-pointed at the march variable. */
				const auto heightCoordinates = [this, component] (const char * variable) {
					return this->transformedTexCoords(ComponentType::Displacement, component, variable);
				};

				const auto parameters = MaterialUB(UniformBlock::Component::ParallaxParameters);

				/* On a MESH-SHADING surface the relief near the camera is real geometry (owner decision 5,
				 * 2026-09-22): the geometric depth is heightScale · (1 − t) and the parallax one heightScale · t,
				 * t = smoothstep(handover start, end, distance), so the sum stays the full relief and nothing is
				 * drawn twice. No handover declared = geometry only (t = 0). A vertex program keeps t = 1. */
				const auto handover = std::string{MaterialUB(UniformBlock::Component::ParallaxHandover)};
				/* On a TERRAIN the three techniques follow each other by the size of the relief ON THE SCREEN
				 * (Graphics::ReliefThresholds): the band comes from the surface (ReliefBandVariable), and the parallax ends
				 * where the depth covers too few pixels (hfSurface.height.zw), resolution and zoom included. */
				const bool onTerrain = generator.isHeightfieldSurfaceEnabled() && !generator.isOceanSurfaceEnabled();
				std::string pomHandover{"1.0"};

				if ( generator.shaderProgram()->hasMeshShader() )
				{
					pomHandover = onTerrain
						? std::string{"("} + ReliefBandVariable + ".y > 0.0 ? smoothstep(" + ReliefBandVariable + ".x, " + ReliefBandVariable + ".y, length(pomToCamera)) : 1.0)"
						: "(" + handover + ".y > " + handover + ".x ? smoothstep(" + handover + ".x, " + handover + ".y, length(pomToCamera)) : 0.0)";
				}

				std::string pomReach = "(1.0 - smoothstep(" + parameters + ".y, " + parameters + ".z, length(pomToCamera)))";

				if ( onTerrain )
				{
					if ( !generator.declareViewUniformBlock(shader) )
					{
						return false;
					}

					pomReach = "smoothstep(hfSurface.height.w, hfSurface.height.z, " + MaterialUB(UniformBlock::Component::HeightScale) + " / hfSurface.textureCoordinates.x * abs(" +
						ViewUB(UniformBlock::Component::ProjectionMatrix, false) + "[1][1]) * " + ViewUB(UniformBlock::Component::ViewProperties, false) + ".y * 0.5 / max(length(pomToCamera), 0.001))";
				}

				/* Steep parallax + linear refinement between the two last layers (Tatarchuk, "Practical
				 * Parallax Occlusion Mapping", GDC 2006; the refinement as in learnopengl.com,
				 * "Parallax Mapping").
				 * ⚠️ The image's +Y is UP and the tangent frame's B is that +Y (Khronos convention,
				 * docs/coordinate-system.md), so B points toward DECREASING v: a tangent-space
				 * direction (x, y) is (x, -y) in UV. The march used +y until 2026-09-22 and drew
				 * the relief inverted along v only.
				 * ⚠️ textureGrad() with the gradients of the UNDISPLACED coordinates, taken before
				 * any branch: the loop exits per pixel, and an implicit-derivative texture() inside
				 * non-uniform control flow reads undefined derivatives. */
				Code{shader, Location::Top} <<
					"vec2 " << ShaderVariable::ParallaxTextureCoordinates << " = " << ShaderVariable::Primary2DTextureCoordinates << ";" << Line::End <<
					"const vec2 pomHeightDx = dFdx(" << heightCoordinates(ShaderVariable::Primary2DTextureCoordinates) << ");" << Line::End <<
					"const vec2 pomHeightDy = dFdy(" << heightCoordinates(ShaderVariable::Primary2DTextureCoordinates) << ");" << Line::End <<
					"const vec3 pomToCamera = CameraWorldPosition - " << ShaderVariable::PositionWorldSpace << ".xyz;" << Line::End <<
					"/* The fade with the distance, down to no march at all, times the share geometry does not draw. */" << Line::End <<
					"const float pomFade = " << pomReach << " * " << pomHandover << ";" << Line::End <<
					"const vec3 pomView = transpose(" << ShaderVariable::WorldTBNMatrix << ") * normalize(pomToCamera);" << Line::End <<
					"if ( pomFade > 0.0 && " << parameters << ".x >= 1.0 && pomView.z > 0.0 ) {" << Line::End <<
					"	/* More layers at grazing angles, where a step covers more texels; fewer as the relief fades. */" << Line::End <<
					"	const float pomLayers = clamp(floor(mix(" << parameters << ".x, " << parameters << ".x * 0.25, pomView.z) * pomFade), 1.0, " << MaxParallaxIterations << ".0);" << Line::End <<
					"	const float pomLayerDepth = 1.0 / pomLayers;" << Line::End <<
					"	/* The /z is the parallax proper; bounded at 0.2 (78 degrees) so a grazing ray shifts by five depths at most. */" << Line::End <<
					"	const vec2 pomDelta = vec2(pomView.x, -pomView.y) / max(pomView.z, 0.2) * (" << MaterialUB(UniformBlock::Component::HeightScale) << " * pomFade) * pomLayerDepth;" << Line::End <<
					"	vec2 pomCurrent = " << ShaderVariable::Primary2DTextureCoordinates << ";" << Line::End <<
					"	float pomCurrentLayer = 0.0;" << Line::End <<
					"	float pomCurrentDepth = 1.0 - textureGrad(" << component->samplerName() << ", " << heightCoordinates("pomCurrent") << ", pomHeightDx, pomHeightDy)." << component->sourceChannelSwizzle() << ";" << Line::End <<
					"	vec2 pomPrevious = pomCurrent;" << Line::End <<
					"	float pomPreviousDepth = pomCurrentDepth;" << Line::End <<
					"	for ( int pomIndex = 0; pomIndex < " << MaxParallaxIterations << "; ++pomIndex ) {" << Line::End <<
					"		if ( float(pomIndex) >= pomLayers || pomCurrentLayer >= pomCurrentDepth ) { break; }" << Line::End <<
					"		pomPrevious = pomCurrent;" << Line::End <<
					"		pomPreviousDepth = pomCurrentDepth;" << Line::End <<
					"		pomCurrent -= pomDelta;" << Line::End <<
					"		pomCurrentLayer += pomLayerDepth;" << Line::End <<
					"		pomCurrentDepth = 1.0 - textureGrad(" << component->samplerName() << ", " << heightCoordinates("pomCurrent") << ", pomHeightDx, pomHeightDy)." << component->sourceChannelSwizzle() << ";" << Line::End <<
					"	}" << Line::End <<
					"	/* The surface crosses the ray between the two last layers. Bisect that interval first (relief" << Line::End <<
					"	 * mapping, Policarpo et al., I3D 2005): one linear step alone leaves the layers visible as" << Line::End <<
					"	 * slices on every slope facing the camera. Then interpolate the crossing in what is left. */" << Line::End <<
					"	float pomPreviousLayer = max(pomCurrentLayer - pomLayerDepth, 0.0);" << Line::End <<
					"	for ( int pomStep = 0; pomStep < " << ParallaxRefinementSteps << "; ++pomStep ) {" << Line::End <<
					"		const vec2 pomMiddle = 0.5 * (pomPrevious + pomCurrent);" << Line::End <<
					"		const float pomMiddleLayer = 0.5 * (pomPreviousLayer + pomCurrentLayer);" << Line::End <<
					"		const float pomMiddleDepth = 1.0 - textureGrad(" << component->samplerName() << ", " << heightCoordinates("pomMiddle") << ", pomHeightDx, pomHeightDy)." << component->sourceChannelSwizzle() << ";" << Line::End <<
					"		if ( pomMiddleLayer >= pomMiddleDepth ) { pomCurrent = pomMiddle; pomCurrentLayer = pomMiddleLayer; pomCurrentDepth = pomMiddleDepth; }" << Line::End <<
					"		else { pomPrevious = pomMiddle; pomPreviousLayer = pomMiddleLayer; pomPreviousDepth = pomMiddleDepth; }" << Line::End <<
					"	}" << Line::End <<
					"	const float pomAfter = pomCurrentDepth - pomCurrentLayer;" << Line::End <<
					"	const float pomBefore = pomPreviousDepth - pomPreviousLayer;" << Line::End <<
					"	const float pomSpan = pomAfter - pomBefore;" << Line::End <<
					"	const float pomWeight = abs(pomSpan) > 0.00001 ? clamp(pomAfter / pomSpan, 0.0, 1.0) : 0.0;" << Line::End <<
					"	" << ShaderVariable::ParallaxTextureCoordinates << " = mix(pomCurrent, pomPrevious, pomWeight);" << Line::End <<
					"}";

				return true;
			}, fragmentShader, materialSet) )
			{
				TraceError{ClassId} << "Unable to generate fragment code for the height/POM component of PBR material '" << this->name() << "' !";

				return false;
			}
		}

		/* D10: the shared fetches of the canonical textures, after the parallax set the coordinates. */
		if ( !this->declareSharedFetches(fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to declare the shared texture fetches of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Normal component.
		 * NOTE: Get a sample from a texture in range [0,1], convert it to a normalized range of [-1, 1].
		 * Always generated (including ambient pass) because the MRT needs the perturbed normal
		 * for post-process effects (RTR, SSR, SSAO, RTAO). */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::Normal, [this] (FragmentShader & shader, const Texture * component) {
			/* An imposter: the light of ONE texel, drawn with the weight the filter gives it (its view, its mip level, its place), where
			 * the filter would light the average of the leaves around it: a crown of bright and dark leaves became a smooth, dull
			 * one, with 0.42 of contrast for 0.69 on the trees it stands for (`terrain`, 2026-12-25). Its normal is in THAT view's
			 * camera space (the bake's own view space): it goes back to object space through the view's frame, then to the
			 * billboard's tangent space, which the standard TBN turns into the world normal. */
			if ( this->isFlagEnabled(ImposterAtlasEnabled) )
			{
				if ( !ImposterGLSL::declareFunctions(shader) || !ImposterGLSL::declareTexelDraw(shader) || !StandardResource::declareHashedDraws(shader) )
				{
					return false;
				}

				const std::string sampler{component->samplerName()};
				const std::string grid = MaterialUB(UniformBlock::Component::ImposterGrid) + ".x";

				Code{shader, Location::Top} <<
					imposterViewDrawStatements(sampler, ImposterLevelBias) << Line::End <<
					/* What is left of the draw inside the share of its view is a draw again. */
					"const float imposterViewStart = imposterView == 0 ? 0.0 : imposterViewEnds[imposterView - 1];" << Line::End <<
					"const float imposterTexelDraw = clamp((imposterDraws.y - imposterViewStart) / max(" << ShaderVariable::ImposterWeights << "[imposterView], 1.0e-6), 0.0, 1.0);" << Line::End <<
					"const ivec3 imposterTexel = imposterDrawnTexel(imposterCoordinates, imposterAtlasSize, imposterLevel, imposterTexelDraw);" << Line::End <<
					"const vec3 imposterViewDirection = imposterCellDirection(imposterView == 0 ? " << ShaderVariable::ImposterCell0 << " : (imposterView == 1 ? " << ShaderVariable::ImposterCell1 << " : " << ShaderVariable::ImposterCell2 << "), " << grid << ");" << Line::End <<
					"const vec4 imposterNormalTexel = texelFetch(" << sampler << ", imposterTexel.xy, imposterTexel.z);" << Line::End <<
					"const vec3 imposterNormalObject = imposterCellFrame(imposterViewDirection) * imposterNormalTexel.xyz;" << Line::End <<
					"const vec3 imposterNormalTangent = vec3(dot(imposterNormalObject, " << ShaderVariable::ImposterFrameRight << "), dot(imposterNormalObject, " << ShaderVariable::ImposterFrameUp << "), dot(imposterNormalObject, " << ShaderVariable::ImposterFrameBack << "));" << Line::End <<
					"const vec3 " << component->variableName() << " = dot(imposterNormalTangent, imposterNormalTangent) > 1.0e-12 ? normalize(imposterNormalTangent) : vec3(0.0, 0.0, 1.0);";

				return true;
			}

			/* NOTE: Z is RECONSTRUCTED from X and Y for every normal map (graphics § 39, D8 — owner decision 2026-10-20):
			 * a BC5 normal map stores X and Y only, and one decode for every format keeps the program independent of it —
			 * a normal map left BC7 or RGBA8 renders the same (its stored Z, unit by construction, is the same value).
			 * The scale applies to X and Y after the reconstruction, as glTF's normalTexture.scale specifies. */
			Code{shader, Location::Top} <<
				"const vec2 " << component->variableName() << "_xy = texture(" << component->samplerName() << ", " << transformedTexCoords(ComponentType::Normal, component) << ").rg * 2.0 - 1.0;" << Line::End <<
				"const vec3 " << component->variableName() << " = normalize(vec3(" << component->variableName() << "_xy * " << MaterialUB(UniformBlock::Component::NormalScale) << ", sqrt(max(1.0 - dot(" << component->variableName() << "_xy, " << component->variableName() << "_xy), 0.0))));";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the normal component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Albedo component.
		 * The sampled texel is multiplied by the albedo colour, which acts as a TINT factor —
		 * this is what glTF baseColorFactor and FBX base_color mean when a texture is also
		 * present, and both specify the PRODUCT. The multiplication is unconditional on
		 * purpose: the shader program cache keys on the descriptor layout, never on values,
		 * so a value-dependent variant could serve one material's program to another.
		 * DefaultAlbedoColor is White precisely so this stays an identity when untouched. */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::Albedo, [this] (FragmentShader & shader, const Texture * component) {
			/* An imposter: the texel drawn with the normal (above). The atlas is PREMULTIPLIED by its coverage (the bake clears to 0,
			 * the mips average the two together): the colour is divided by it, and it stays the alpha the cutout tests. */
			if ( this->isFlagEnabled(ImposterAtlasEnabled) )
			{
				Code{shader, Location::Top} <<
					"const vec4 imposterAlbedoTexel = texelFetch(" << component->samplerName() << ", imposterTexel.xy, imposterTexel.z);" << Line::End <<
					"const vec4 " << component->variableName() << " = vec4(imposterAlbedoTexel.rgb / max(imposterAlbedoTexel.a, 1.0e-4), imposterAlbedoTexel.a) * " << MaterialUB(UniformBlock::Component::AlbedoColor) << ";" << Line::End <<
					/* The normals are premultiplied by the same coverage: what is left of their length says how much they agree. */
					"const float " << SurfaceImposterNormalAgreement << " = clamp(length(imposterNormalObject) / max(imposterAlbedoTexel.a, 1.0e-4), 0.0, 1.0);" << Line::End <<
					/* The rest position of a card is its corner, in radii: how far this point stands in front of the plane of the view. */
					"const float imposterViewTilt = dot(" << ShaderVariable::ImposterFrameRight << " * " << ShaderVariable::RestPositionModelSpace << ".x + " << ShaderVariable::ImposterFrameUp << " * " << ShaderVariable::RestPositionModelSpace << ".y, imposterViewDirection);" << Line::End <<
					imposterReliefStatement("imposterNormalTexel.w", "imposterAlbedoTexel.a", "imposterViewTilt");

				return true;
			}

			Code{shader, Location::Top} << "const vec4 " << component->variableName() << " = " << this->texelExpression(ComponentType::Albedo, component) << " * " << MaterialUB(UniformBlock::Component::AlbedoColor) << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the albedo component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Vertex colours MODULATE the albedo (glTF COLOR_0 contract, owner decision). Folded ONCE
		 * into a single variable, declared before every consumer: the BRDF, the fragment colour
		 * and the alpha test must all see the SAME post-modulation value — testing coverage on
		 * the raw albedo while shading the modulated one is exactly how the two diverge. */
		if ( this->usingVertexColors() )
		{
			const auto albedoIt = m_components.find(ComponentType::Albedo);
			const auto rawAlbedo = albedoIt != m_components.cend()
				? std::string{albedoIt->second->variableName()}
				: MaterialUB(UniformBlock::Component::AlbedoColor);

			Code{fragmentShader, Location::Top} << "const vec4 " << SurfaceAlbedoFinal << " = " << rawAlbedo << " * " << ShaderVariable::PrimaryVertexColor << ";";
		}

		/* Cutout on the albedo alpha channel (glTF alphaMode MASK without a dedicated opacity
		 * map): the albedo sample carries the coverage. The threshold is a UBO VALUE, never a
		 * shader literal (program-cache contract). A dedicated opacity component, when present,
		 * owns the test instead (see the opacity component block below). */
		if ( this->isFlagEnabled(AlphaTestEnabled) && !this->isComponentPresent(ComponentType::Opacity) && ( this->isComponentPresent(ComponentType::Albedo) || this->usingVertexColors() ) )
		{
			const auto cutout = this->alphaCutoutStatement(fragmentShader, this->albedoExpression() + ".a");

			if ( cutout.empty() )
			{
				TraceError{ClassId} << "Unable to declare the albedo alpha test of PBR material '" << this->name() << "' !";

				return false;
			}

			Code{fragmentShader, Location::Top} << cutout;
		}

		/* Roughness component.
		 * The source channel is a component property (glTF packed metallic-roughness: Green;
		 * grayscale maps: Red). The material scalar MULTIPLIES the texel — the glTF
		 * 'roughnessFactor * texel' contract; the neutral factor is 1.0 (DefaultTextureFactor).
		 * Inversion (smoothness/gloss source) applies to the texel BEFORE the factor, so every
		 * consumer (BRDF, IBL LOD, G-buffer) reads the final value from this single variable. */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::Roughness, [this] (FragmentShader & shader, const Texture * component) {
			const std::string texel = this->texelExpression(ComponentType::Roughness, component) + "." + component->sourceChannelSwizzle();

			Code{shader, Location::Top} << "const float " << component->variableName() << " = " << ( m_invertRoughness ? "(1.0 - " + texel + ")" : texel ) << " * " << MaterialUB(UniformBlock::Component::Roughness) << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the roughness component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Metalness component.
		 * Same contracts as roughness: source channel from the component (glTF packed
		 * metallic-roughness: Blue), material scalar as multiplying factor ('metallicFactor * texel'). */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::Metalness, [this] (FragmentShader & shader, const Texture * component) {
			Code{shader, Location::Top} << "const float " << component->variableName() << " = " << this->texelExpression(ComponentType::Metalness, component) << "." << component->sourceChannelSwizzle() << " * " << MaterialUB(UniformBlock::Component::Metalness) << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the metalness component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Specular FACTOR component (KHR_materials_specular specularTexture).
		 * ⚠️ The value lives in the texel's A CHANNEL, not in red — the extension says so, and
		 * that is the only scalar map in this material that does. The source channel is carried
		 * by the component, so the swizzle comes from there rather than being hardcoded here.
		 * The scalar factor MULTIPLIES the texel ('specularFactor * texture.a'), and the neutral
		 * factor is 1.0, so the product is unconditional — same program-cache contract as albedo
		 * and roughness: values go through the UBO, never as GLSL literals. */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::Specular, [this] (FragmentShader & shader, const Texture * component) {
			Code{shader, Location::Top} << "const float " << component->variableName() << " = texture(" << component->samplerName() << ", " << transformedTexCoords(ComponentType::Specular, component) << ")." << component->sourceChannelSwizzle() << " * " << MaterialUB(UniformBlock::Component::SpecularFactor) << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the specular factor component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Specular COLOUR component (KHR_materials_specular specularColorTexture).
		 * A second, independent map: the F0 tint, sRGB-encoded, in RGB. It multiplies
		 * `specularColorFactor` exactly as the albedo texture multiplies its colour factor.
		 * Kept a vec4 because the BRDF reads `.rgb` off this variable. */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::SpecularColor, [this] (FragmentShader & shader, const Texture * component) {
			Code{shader, Location::Top} << "const vec4 " << component->variableName() << " = texture(" << component->samplerName() << ", " << transformedTexCoords(ComponentType::SpecularColor, component) << ") * " << MaterialUB(UniformBlock::Component::SpecularColorFactor) << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the specular colour component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Reflection/IBL component.
		 * NOTE: When automatic reflection is enabled AND bindless textures are supported,
		 * use the bindless texture array instead of per-material sampler. */
		if ( m_isUsingEnvironmentCubemap && generator.bindlessTexturesEnabled() )
		{
			if ( !this->generateBindlessReflectionFragmentShader(generator, fragmentShader) )
			{
				TraceError{ClassId} << "Unable to generate bindless fragment code for the reflection component of PBR material '" << this->name() << "' !";

				return false;
			}
		}
		else if ( !this->generateTextureComponentFragmentShader(ComponentType::Reflection, [&] (FragmentShader & shader, const Texture * component) {
			if ( generator.highQualityEnabled() )
			{
				/* The environment frame (world-space normal facing the viewer + incident vector): ONE definition. */
				this->declareEnvironmentFrame(shader);

				/* NOTE: The world is Y-UP: a world direction samples the cubemap as-is (the former Y negation is gone). */
				Code(shader, Location::Top) <<
					"const vec3 reflectDir = reflect(reflectionI, reflectionNormal);" << Line::End <<
					"const vec3 " << ShaderVariable::ReflectionTextureCoordinates << " = reflectDir;";

				/* A render-target cubemap (dynamic probe) carries a GGX-prefiltered mip
				 * chain (mip 0 = mirror, upper mips convolved per render — see
				 * Compute::ProbeConvolver): drive the LOD by the material roughness, the
				 * exact sampling contract of the bindless environment path above. The LOD
				 * clamps to the image's actual chain. Static texture cubemaps keep the
				 * plain mirror fetch: the explicit texture mode is ARTISTIC by contract. */
				if ( component->textureResource() == nullptr && component->texture() != nullptr && component->texture()->isCubemapTexture() )
				{
					/* NOTE: The component variable already carries the final roughness
					 * (channel + inversion + factor folded in by the component codegen). */
					const auto componentIt = m_components.find(ComponentType::Roughness);
					const auto roughnessExpression = componentIt != m_components.cend()
						? componentIt->second->variableName()
						: std::string{MaterialUB(UniformBlock::Component::Roughness)};

					/* The antialiased roughness, as the bindless path above. */
					Code(shader, Location::Top) <<
						LightGenerator::specularAntialiasedRoughness({.outputVariable = SurfaceReflectionRoughness, .normalExpression = "reflectionNormalRaw", .roughnessExpression = roughnessExpression}) << Line::End <<
						"const vec4 " << component->variableName() << " = textureLod(" << component->samplerName() << ", " << ShaderVariable::ReflectionTextureCoordinates << ", clamp(" << SurfaceReflectionRoughness << ", 0.0, 1.0) * " << (IBLTexture::PrefilteredMipLevels - 1) << ".0);";
				}
				else
				{
					Code(shader, Location::Top) << "const vec4 " << component->variableName() << " = texture(" << component->samplerName() << ", " << ShaderVariable::ReflectionTextureCoordinates << ");";
				}
			}
			else
			{
				Code(shader, Location::Top) << "const vec4 " << component->variableName() << " = texture(" << component->samplerName() << ", " << ShaderVariable::ReflectionTextureCoordinates << ");";
			}

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the reflection component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Refraction component (for glass-like materials).
		 * NOTE: When automatic refraction is enabled AND bindless textures are supported,
		 * use the bindless texture array instead of per-material sampler. */
		if ( m_isUsingEnvironmentCubemapForRefraction && generator.bindlessTexturesEnabled() && !this->isComponentPresent(ComponentType::Refraction) )
		{
			if ( !this->generateBindlessRefractionFragmentShader(generator, fragmentShader) )
			{
				TraceError{ClassId} << "Unable to generate bindless fragment code for the refraction component of PBR material '" << this->name() << "' !";

				return false;
			}
		}
		else
		{
			const bool reflectionVariablesDeclared = this->isComponentPresent(ComponentType::Reflection) || (m_isUsingEnvironmentCubemap && generator.bindlessTexturesEnabled());

			if ( !this->generateTextureComponentFragmentShader(ComponentType::Refraction, [&] (FragmentShader & shader, const Texture * component) {
				if ( generator.highQualityEnabled() )
				{
					/* Reuse the environment frame if reflection (explicit or bindless) already declared it. */
					if ( !reflectionVariablesDeclared )
					{
						this->declareEnvironmentFrame(shader);
					}

					/* NOTE: The world is Y-UP: a world direction samples the cubemap as-is (the former Y negation is gone). */
					Code(shader, Location::Top) <<
						"const float eta = 1.0 / " << MaterialUB(UniformBlock::Component::RefractionIOR) << ";" << Line::End;

					Code(shader, Location::Top) <<
						"const vec3 refractDir = refract(reflectionI, reflectionNormal, eta);" << Line::End <<
						"const vec3 " << ShaderVariable::RefractionTextureCoordinates << " = refractDir;" << Line::End <<
						"const vec4 " << component->variableName() << " = texture(" << component->samplerName() << ", " << ShaderVariable::RefractionTextureCoordinates << ");";
				}
				else
				{
					Code(shader, Location::Top) << "const vec4 " << component->variableName() << " = texture(" << component->samplerName() << ", " << ShaderVariable::RefractionTextureCoordinates << ");";
				}

				return true;
			}, fragmentShader, materialSet) )
			{
				TraceError{ClassId} << "Unable to generate fragment code for the refraction component of PBR material '" << this->name() << "' !";

				return false;
			}
		}

		/* Auto-Illumination (emissive) component. */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::AutoIllumination, [this] (FragmentShader & shader, const Texture * component) {
			/* The texel times the emissive colour, as the albedo's texel times its colour: glTF's emissiveTexture ×
			 * emissiveFactor. The colour is WHITE (the identity) unless a loader tints it (2026-10-03: the factor was
			 * dropped, CarConcept's dashboard glowed in its texture's raw grey instead of orange). */
			Code{shader, Location::Top} << "const vec4 " << component->variableName() << " = texture(" << component->samplerName() << ", " << transformedTexCoords(ComponentType::AutoIllumination, component) << ") * " << MaterialUB(UniformBlock::Component::AutoIlluminationColor) << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the auto-illumination component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Opacity component (owner's 3-rule contract). The variable is the amount-scaled texel;
		 * rule 2 (cutout) adds a discard against the UBO threshold — a VALUE, never a shader
		 * literal (program-cache contract); rule 3 (grayscale) emits no test and the alpha
		 * lands in fragmentColor() for blending. */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::Opacity, [this] (FragmentShader & shader, const Texture * component) {
			Code{shader, Location::Top} << "const float " << component->variableName() << " = " << this->texelExpression(ComponentType::Opacity, component) << "." << component->sourceChannelSwizzle() << " * " << MaterialUB(UniformBlock::Component::Opacity) << ";";

			if ( this->isFlagEnabled(AlphaTestEnabled) )
			{
				const auto cutout = this->alphaCutoutStatement(shader, component->variableName());

				if ( cutout.empty() )
				{
					return false;
				}

				Code{shader, Location::Top} << cutout;
			}

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the opacity component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Ambient Occlusion component (baked texture). */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::AmbientOcclusion, [this] (FragmentShader & shader, const Texture * component) {
			/* NOTE: AO is typically stored in a grayscale texture (red channel). */
			Code{shader, Location::Top} << "const float " << component->variableName() << " = " << this->texelExpression(ComponentType::AmbientOcclusion, component) << "." << component->sourceChannelSwizzle() << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the ambient occlusion component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Reflectivity Map component (texture-based). */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::ReflectivityMap, [this] (FragmentShader & shader, const Texture * component) {
			/* NOTE: Reflectivity is typically stored in a grayscale texture (red channel). */
			Code{shader, Location::Top} << "const float " << component->variableName() << " = texture(" << component->samplerName() << ", " << this->transformedTexCoords(ComponentType::ReflectivityMap, component) << ")." << component->sourceChannelSwizzle() << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the reflectivity map component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Clear Coat factor component (texture-based). */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::ClearCoat, [this] (FragmentShader & shader, const Texture * component) {
			/* ⚠️ KHR_materials_clearcoat: the map MULTIPLIES the factor, and the channel is the
			 * component's own (Red for glTF, but a packed map may say otherwise). */
			Code{shader, Location::Top} << "const float " << component->variableName() << " = texture(" << component->samplerName() << ", " << this->transformedTexCoords(ComponentType::ClearCoat, component) << ")." << component->sourceChannelSwizzle() << " * " << MaterialUB(UniformBlock::Component::ClearCoatFactor) << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the clear coat component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Clear Coat roughness component (texture-based). */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::ClearCoatRoughness, [this] (FragmentShader & shader, const Texture * component) {
			/* ⚠️ glTF packs this one in GREEN, not red: read the component's channel, never a
			 * hard-coded swizzle. It multiplies the scalar roughness, as the extension requires. */
			Code{shader, Location::Top} << "const float " << component->variableName() << " = texture(" << component->samplerName() << ", " << this->transformedTexCoords(ComponentType::ClearCoatRoughness, component) << ")." << component->sourceChannelSwizzle() << " * " << MaterialUB(UniformBlock::Component::ClearCoatRoughness) << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the clear coat roughness component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Clear Coat normal component (texture-based, KHR_materials_clearcoat). */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::ClearCoatNormal, [this] (FragmentShader & shader, const Texture * component) {
			/* NOTE: Z reconstructed from X and Y, as the normal component does (D8). */
			Code{shader, Location::Top} <<
				"const vec2 " << component->variableName() << "_xy = texture(" << component->samplerName() << ", " << this->transformedTexCoords(ComponentType::ClearCoatNormal, component) << ").rg * 2.0 - 1.0;" << Line::End <<
				"const vec3 " << component->variableName() << " = normalize(vec3(" << component->variableName() << "_xy * " << MaterialUB(UniformBlock::Component::ClearCoatNormalScale) << ", sqrt(max(1.0 - dot(" << component->variableName() << "_xy, " << component->variableName() << "_xy), 0.0))));";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the clear coat normal component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* The clear coat's OWN environment reflection.
		 *
		 * ⚠️⚠️ Until 2026-09-14 the ambient pass gave the coat `reflectedColor` — the environment
		 * sampled along the BASE normal, at the BASE roughness — weighted by a Fresnel built from
		 * the BASE normal. The coat's normal map therefore could not appear in the dominant term of
		 * an IBL-lit scene, which is why `ClearCoatTest`'s `Coat normal map` row rendered smooth
		 * while `Shared normal map` (whose BASE carries the same map) corrugated correctly. Proven
		 * by reading the generated GLSL, not inferred.
		 *
		 * ⚠️ Emission order is load-bearing: this consumes `SurfaceClearCoatNormal`, so it MUST
		 * come after that component's own block — both emit at Location::Top, where the order is
		 * the EMISSION order. Generated before it, the shader fails at RUNTIME with
		 * 'undeclared identifier' and the C++ compiles either way.
		 *
		 * ⚠️ Scoped to materials that declare a coat normal map: those without one keep the exact
		 * code they had, so every other row of the test stays bit-exact. A coat WITHOUT a normal
		 * map is still sampled at the base roughness, which is wrong for the same reason and is
		 * recorded as remaining work. */
		if ( m_isUsingEnvironmentCubemap && generator.bindlessTexturesEnabled() && generator.highQualityEnabled()
			&& this->isComponentPresent(ComponentType::ClearCoatNormal) && this->property(ClearCoatFactorOffset) > 0.0F )
		{
			/* The frame's IBL group comes from the view block (ViewIBLCubeIndex()): idempotent. */
			if ( !generator.declareViewUniformBlock(fragmentShader) )
			{
				return false;
			}

			const auto ccRoughnessIt = m_components.find(ComponentType::ClearCoatRoughness);
			const auto ccRoughnessExpression = ccRoughnessIt != m_components.cend()
				? ccRoughnessIt->second->variableName()
				: std::string{MaterialUB(UniformBlock::Component::ClearCoatRoughness)};
			/* The coat's roughness widened by its normal's pixel variance (geometric specular antialiasing, 2026-10-27,
			 * owner decision: the coat yes, the sheen no), differentiated on the UNTURNED coat normal. */
			const auto ccLOD = "clamp(" + std::string{SurfaceClearCoatReflectionRoughness} + ", 0.0, 1.0) * " + std::to_string(IBLTexture::PrefilteredMipLevels - 1) + ".0";

			Code{fragmentShader, Location::Top} <<
				"/* Clear coat environment reflection: the coat's OWN normal and roughness. */" << Line::End <<
				/* World-space, and facing the viewer like the base's environment normal (declareEnvironmentFrame()). */
				"const vec3 clearCoatNormalRaw = normalize(" << ShaderVariable::WorldTBNMatrix << " * " << SurfaceClearCoatNormal << ");" << Line::End <<
				LightGenerator::specularAntialiasedRoughness({.outputVariable = SurfaceClearCoatReflectionRoughness, .normalExpression = "clearCoatNormalRaw", .roughnessExpression = ccRoughnessExpression}) << Line::End <<
				"const vec3 " << SurfaceClearCoatReflectionNormal << " = dot(clearCoatNormalRaw, reflectionI) > 0.0 ? -clearCoatNormalRaw : clearCoatNormalRaw;" << Line::End <<
				"const vec4 " << SurfaceClearCoatReflectionColor << " = textureLod(" << Bindless::TexturesCube << "[" << GLSL::Functions::NonUniformEXT << "(" << ViewIBLCubeIndex(BindlessTextureManager::PrefilteredCubemapSlot) << ")]" << ", reflect(reflectionI, " << SurfaceClearCoatReflectionNormal << "), " << ccLOD << ");";

			/* Declared HERE and not in setupLightGenerator(): the two variables exist only under
			 * the conditions just tested, and the light generator's fragment code is emitted after
			 * this one. Declaring them unconditionally would produce a shader that fails at runtime. */
			lightGenerator.declareSurfaceClearCoatReflection(SurfaceClearCoatReflectionNormal, SurfaceClearCoatReflectionColor);
		}

		/* Subsurface intensity component (texture-based). */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::Subsurface, [this] (FragmentShader & shader, const Texture * component) {
			Code{shader, Location::Top} << "const float " << component->variableName() << " = texture(" << component->samplerName() << ", " << this->transformedTexCoords(ComponentType::Subsurface, component) << ")." << component->sourceChannelSwizzle() << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the subsurface component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Subsurface thickness component (texture-based). */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::SubsurfaceThickness, [this] (FragmentShader & shader, const Texture * component) {
			Code{shader, Location::Top} << "const float " << component->variableName() << " = texture(" << component->samplerName() << ", " << this->transformedTexCoords(ComponentType::SubsurfaceThickness, component) << ")." << component->sourceChannelSwizzle() << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the subsurface thickness component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Sheen color component (texture-based). */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::Sheen, [this] (FragmentShader & shader, const Texture * component) {
			Code{shader, Location::Top} << "const vec4 " << component->variableName() << " = texture(" << component->samplerName() << ", " << this->transformedTexCoords(ComponentType::Sheen, component) << ");";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the sheen component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Sheen roughness component (texture-based, KHR_materials_sheen: the ALPHA channel). */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::SheenRoughness, [this] (FragmentShader & shader, const Texture * component) {
			Code{shader, Location::Top} << "const float " << component->variableName() << " = texture(" << component->samplerName() << ", " << this->transformedTexCoords(ComponentType::SheenRoughness, component) << ")." << component->sourceChannelSwizzle() << " * " << MaterialUB(UniformBlock::Component::SheenRoughness) << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the sheen roughness component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Anisotropy component (texture-based, KHR_materials_anisotropy format: RG = direction, B = strength). */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::Anisotropy, [this] (FragmentShader & shader, const Texture * component) {
			/* NOTE: KHR_materials_anisotropy texture format:
			 * R, G = tangent-space direction vector (encoded [0,1] -> [-1,1])
			 * B = strength factor [0,1], multiplied by UBO anisotropy value. */
			Code{shader, Location::Top} <<
				"const vec3 " << component->variableName() << "_raw = texture(" << component->samplerName() << ", " << this->transformedTexCoords(ComponentType::Anisotropy, component) << ").rgb;" << Line::End <<
				"const vec2 " << component->variableName() << "_dir = " << component->variableName() << "_raw.rg * 2.0 - 1.0;" << Line::End <<
				"const float " << component->variableName() << " = " << MaterialUB(UniformBlock::Component::Anisotropy) << " * " << component->variableName() << "_raw.b;";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the anisotropy component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Volume THICKNESS component (texture-based).
		 * ⚠️ KHR_materials_volume puts the thickness in the **G** channel, and it MULTIPLIES the
		 * factor rather than replacing it.
		 *
		 * ⚠️⚠️ THIS MUST STAY ABOVE THE TRANSMISSION BLOCK. Both emit at Location::Top, where the
		 * order is the EMISSION order, and the grab-pass code below consumes this variable in its
		 * ray length. Generated after, it produced `'SurfaceVolumeThickness' : undeclared
		 * identifier` at runtime — the C++ compiles either way, only the launched engine says so. */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::VolumeThickness, [this] (FragmentShader & shader, const Texture * component) {
			Code{shader, Location::Top} << "const float " << component->variableName() << " = texture(" << component->samplerName() << ", " << this->transformedTexCoords(ComponentType::VolumeThickness, component) << ")." << component->sourceChannelSwizzle() << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the volume thickness component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Transmission component.
		 * GrabPass screen-space transmission takes priority over cubemap-based transmission.
		 * Both require bindless textures and high quality to be enabled (the low-quality
		 * path lacks the required fragment varyings for screen-space refraction). */
		if ( m_isUsingGrabPassForTransmission && generator.bindlessTexturesEnabled() && generator.highQualityEnabled() )
		{
			if ( !this->generateGrabPassTransmissionFragmentShader(generator, fragmentShader) )
			{
				TraceError{ClassId} << "Unable to generate GrabPass fragment code for transmission of PBR material '" << this->name() << "' !";

				return false;
			}
		}
		/* NOTE: A grab-pass transmission material FALLS BACK to the cubemap here when the
		 * grab pass is unavailable (low quality / no bindless) — without this, such a
		 * material would render with NO transmission at all in the fallback tier. */
		else if ( ( m_isUsingEnvironmentCubemapForTransmission || m_isUsingGrabPassForTransmission ) && generator.bindlessTexturesEnabled() )
		{
			if ( !this->generateBindlessTransmissionFragmentShader(generator, fragmentShader) )
			{
				TraceError{ClassId} << "Unable to generate bindless fragment code for the transmission component of PBR material '" << this->name() << "' !";

				return false;
			}

			/* ⚠️ No grab pass here, so no measured water column — yet setupLightGenerator() names gpWaterColumnThickness
			 * as the Beer thickness of every depth-based material, whatever the tier: undeclared, the program did not
			 * compile. One attenuation distance stands in for it: the water keeps its attenuation colour, once. */
			if ( m_isUsingDepthBasedOpacity )
			{
				Code{fragmentShader, Location::Top} <<
					"const float gpWaterColumnThickness = " << MaterialUB(UniformBlock::Component::AttenuationDistance) << ";";
			}
		}

		/* Transmission factor component (texture-based). */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::Transmission, [this] (FragmentShader & shader, const Texture * component) {
			Code{shader, Location::Top} << "const float " << component->variableName() << " = texture(" << component->samplerName() << ", " << this->transformedTexCoords(ComponentType::Transmission, component) << ")." << component->sourceChannelSwizzle() << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the transmission component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Iridescence factor component (texture-based). */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::Iridescence, [this] (FragmentShader & shader, const Texture * component) {
			Code{shader, Location::Top} << "const float " << component->variableName() << " = texture(" << component->samplerName() << ", " << this->transformedTexCoords(ComponentType::Iridescence, component) << ")." << component->sourceChannelSwizzle() << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the iridescence component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Iridescence THICKNESS component (texture-based).
		 * ⚠️ KHR_materials_iridescence puts the thickness in the **G** channel — the R channel of
		 * this very texture is often the factor map packed alongside. Reading .r here would work
		 * on a single-purpose map and silently produce the wrong film on a packed one. */
		if ( !this->generateTextureComponentFragmentShader(ComponentType::IridescenceThickness, [this] (FragmentShader & shader, const Texture * component) {
			Code{shader, Location::Top} << "const float " << component->variableName() << " = texture(" << component->samplerName() << ", " << this->transformedTexCoords(ComponentType::IridescenceThickness, component) << ")." << component->sourceChannelSwizzle() << ";";

			return true;
		}, fragmentShader, materialSet) )
		{
			TraceError{ClassId} << "Unable to generate fragment code for the iridescence thickness component of PBR material '" << this->name() << "' !";

			return false;
		}

		/* Shore foam: LAST, it reads the water column and the component variables above. */
		if ( this->isFlagEnabled(ShoreFoamEnabled) && !this->generateShoreFoamFragmentShader(generator, fragmentShader) )
		{
			TraceError{ClassId} << "Unable to generate the shore foam of PBR material '" << this->name() << "' !";

			return false;
		}

		return true;
	}

	bool
	StandardResource::generateShoreFoamFragmentShader (Generator::Abstract & generator, FragmentShader & fragmentShader) const noexcept
	{
		const auto albedo = this->albedoExpression();
		const auto roughness = this->roughnessInputExpression();
		const auto transmission = this->transmissionFactorExpression();
		const auto foamColor = std::string{MaterialUB(UniformBlock::Component::ShoreFoamColor)};
		const auto foamParameters = std::string{MaterialUB(UniformBlock::Component::ShoreFoamParameters)};

		/* The water column exists only where the grab-pass code measured it (generateGrabPassTransmissionFragmentShader()). */
		const bool columnMeasured = m_isUsingDepthBasedOpacity && m_isUsingGrabPassForTransmission && generator.bindlessTexturesEnabled() && generator.highQualityEnabled();
		const bool oceanGeometry = generator.isOceanSurfaceEnabled();

		/* The foam pattern breaks the shore band's edge and the whitecaps' blocks alike. */
		if ( columnMeasured || oceanGeometry )
		{
			/* Value noise over a PCG hash (M. Jarzynski, M. Olano, "Hash Functions for GPU Rendering", JCGT 2020, pcg2d). */
			{
				Declaration::Function function{"sfHash", GLSL::Float};
				function.addInParameter(GLSL::FloatVector2, "cell");
				Code{function, Location::Output} <<
					"uvec2 v = uvec2(ivec2(cell)) * 1664525u + 1013904223u;" << Line::End <<
					"v.x += v.y * 1664525u; v.y += v.x * 1664525u;" << Line::End <<
					"v ^= v >> 16u;" << Line::End <<
					"v.x += v.y * 1664525u; v.y += v.x * 1664525u;" << Line::End <<
					"v ^= v >> 16u;" << Line::End <<
					"return float(v.x) * (1.0 / 4294967296.0);";

				if ( !fragmentShader.declare(function) )
				{
					return false;
				}
			}

			{
				Declaration::Function function{"sfValueNoise", GLSL::Float};
				function.addInParameter(GLSL::FloatVector2, "p");
				Code{function, Location::Output} <<
					"const vec2 cell = floor(p);" << Line::End <<
					"const vec2 f = p - cell;" << Line::End <<
					"const vec2 u = f * f * (3.0 - 2.0 * f);" << Line::End <<
					"return mix(mix(sfHash(cell), sfHash(cell + vec2(1.0, 0.0)), u.x), mix(sfHash(cell + vec2(0.0, 1.0)), sfHash(cell + vec2(1.0, 1.0)), u.x), u.y);";

				if ( !fragmentShader.declare(function) )
				{
					return false;
				}
			}

			/* Four octaves; an octave whose cell falls under a pixel fades to its mean (0.5) instead of aliasing into
			 * sparkles — `footprint` is the cells of the first octave per pixel. */
			{
				Declaration::Function function{"sfFoamPattern", GLSL::Float};
				function.addInParameter(GLSL::FloatVector2, "p");
				function.addInParameter(GLSL::Float, "footprint");
				Code{function, Location::Output} <<
					"float sum = 0.0;" << Line::End <<
					"float amplitude = 0.5;" << Line::End <<
					"float weights = 0.0;" << Line::End <<
					"for ( int octave = 0; octave < 4; ++octave )" << Line::End <<
					"{" << Line::End <<
					"\t" "sum += amplitude * mix(sfValueNoise(p), 0.5, smoothstep(0.5, 1.0, footprint));" << Line::End <<
					"\t" "weights += amplitude;" << Line::End <<
					"\t" "p = p * 2.03 + vec2(17.1, 5.7);" << Line::End <<
					"\t" "footprint *= 2.03;" << Line::End <<
					"\t" "amplitude *= 0.5;" << Line::End <<
					"}" << Line::End <<
					"return sum / weights;";

				if ( !fragmentShader.declare(function) )
				{
					return false;
				}
			}
		}

		if ( !columnMeasured )
		{
			Code{fragmentShader, Location::Top} <<
				"const float " << SurfaceShoreFoam << " = 0.0;";
		}
		else
		{
			/* ⚠️ The VERTICAL depth, not the column along the view: the scene point behind the pixel lies on the same ray,
			 * at gpLinearSceneDepth / gpLinearWaterDepth times the camera-to-surface vector, so the depth under the surface
			 * is that vector's downward component times (ratio − 1). Along the view the band would widen toward the
			 * horizon. A camera under the surface: no foam (the measure means nothing there).
			 * ⚠️ No sea bed behind — the sky leaves the depth at the far plane — is tested on the raw depth: the ratio alone
			 * does not reject it, since water drawn near the far plane (the horizon) sits right in front of that cleared
			 * depth and read as a thin column (a dotted foam line along the horizon, water-world 2026-09-28).
			 * ⚠️ The depth is the one of the point where the line of sight LANDS, and the foam is painted where it ENTERS
			 * the water: seen from above the two are one point, at a grazing view they stand tens of metres apart — the
			 * sight runs under the surface without going down, and all the water in front of a shore read as shallow: a
			 * thick straight white line along the horizon for an eye near the sea level (owner, water-world 2026-11-23).
			 * The measure is kept only where the sight lands near where it entered: it fades between two and four foam
			 * widths of horizontal run under the surface (owner decision 2026-11-23). A real shoreline keeps its foam at
			 * any angle — the column is thin along every direction there. */
			Code{fragmentShader, Location::Top} <<
				Line::End <<
				"/* Shore foam */" << Line::End <<
				"const vec3 sfToSurface = " << ShaderVariable::PositionWorldSpace << ".xyz - CameraWorldPosition;" << Line::End <<
				"const float sfColumnRatio = max(gpLinearSceneDepth / max(gpLinearWaterDepth, 0.0001) - 1.0, 0.0);" << Line::End <<
				"const float sfWaterDepth = max(-sfToSurface.y, 0.0) * sfColumnRatio;" << Line::End <<
				"const float sfLandingRun = length(sfToSurface.xz) * sfColumnRatio;" << Line::End <<
				"const float sfLandsNear = 1.0 - smoothstep(2.0 * " << foamParameters << ".x, 4.0 * " << foamParameters << ".x, sfLandingRun);" << Line::End <<
				"const float sfBand = (1.0 - smoothstep(0.0, " << foamParameters << ".x, sfWaterDepth)) * sfLandsNear * float(sfToSurface.y < 0.0) * float(gpSceneDepth > 0.0);" << Line::End <<
				"const vec2 sfCell = " << ShaderVariable::PositionWorldSpace << ".xz * " << foamParameters << ".y;" << Line::End <<
				"const float sfPattern = sfFoamPattern(sfCell, length(fwidth(sfCell)));" << Line::End <<
				"/* The band against the pattern: solid at the water line, broken into patches toward its outer edge. */" << Line::End <<
				"const float " << SurfaceShoreFoam << " = smoothstep(sfPattern - 0.06, sfPattern + 0.06, sfBand) * " << foamColor << ".a;";
		}

		/* On an OCEAN geometry the whitecaps join the shore foam (owner decision 2026-09-28: the sea state makes them, the
		 * material dresses them): the geometry's accumulated coverage at the pixel's lattice point. */
		if ( oceanGeometry )
		{
			/* ⚠️ The accumulated coverage is stored at 25 cm per texel on the 64 m cascade and filtered bilinearly: shown
			 * raw, the close whitecaps were soft SQUARES. Compared to the foam pattern — at the lattice point, so the lace
			 * follows the water — it keeps its dense cores and frays at its edges. The pattern runs three times finer than
			 * the shore's (its cells must be smaller than the coverage texels, or the contours stay polygonal: paper-scrap
			 * whitecaps with the shore scale and a narrow smoothstep) and the edge ramps over a quarter of the pattern. */
			const std::string lattice{Geometry::HeightfieldSurface::PixelPositionVarying};

			Code{fragmentShader, Location::Top} <<
				"const vec2 wcCell = " << lattice << " * (3.0 * " << foamParameters << ".y);" << Line::End <<
				"const float wcPattern = sfFoamPattern(wcCell, length(fwidth(wcCell)));" << Line::End <<
				"const float wcCoverage = " << Geometry::OceanSurface::WhitecapFunction << "(" << lattice << ");" << Line::End <<
				/* The shore band is the waves' work on a shore: none where the land calms the water (owner decision
				 * 2026-11-25) — the band follows the shelter map like the waves do, so a real shoreline of the open sea
				 * keeps it (a land cell of the map takes the openness of the water nearest to it). */
				"const float wcShoreFoam = " << SurfaceShoreFoam << " * ocShelterAt(" << lattice << ");" << Line::End <<
				/* The upper side only: from inside the volume the column is zero, the whole underside would be a shore. */
				"const float " << SurfaceFoamCoverage << " = gl_FrontFacing ? max(wcShoreFoam, clamp((wcCoverage - wcPattern) * 4.0, 0.0, 1.0)) : 0.0;";
		}
		else
		{
			Code{fragmentShader, Location::Top} <<
				/* The upper side only: from inside the volume the column is zero, the whole underside would be a shore. */
				"const float " << SurfaceFoamCoverage << " = gl_FrontFacing ? " << SurfaceShoreFoam << " : 0.0;";
		}

		Code{fragmentShader, Location::Top} <<
			"const vec4 " << SurfaceAlbedoFoamed << " = vec4(mix((" << albedo << ").rgb, " << foamColor << ".rgb, " << SurfaceFoamCoverage << "), (" << albedo << ").a);" << Line::End <<
			"const float " << SurfaceRoughnessFoamed << " = mix(" << roughness << ", " << foamParameters << ".z, " << SurfaceFoamCoverage << ");" << Line::End <<
			"const float " << SurfaceTransmissionFoamed << " = " << transmission << " * (1.0 - " << SurfaceFoamCoverage << ");";

		return true;
	}

	/* ==================== Component Setters ==================== */

	bool
	StandardResource::setAlbedoComponent (const PixelFactory::Color< float > & color) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the albedo component.";

			return false;
		}

		const auto uniform = MaterialUB(UniformBlock::Component::AlbedoColor);

		const auto result = m_components.emplace(ComponentType::Albedo, std::make_unique< Color >(uniform, color));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		this->setAlbedoColor(color);

		return true;
	}

	bool
	StandardResource::setAlbedoComponent (const std::shared_ptr< TextureResource::Abstract > & texture, bool enableAlpha) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the albedo component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceAlbedoColor, texture) )
		{
			return false;
		}

		const auto result = m_components.emplace(ComponentType::Albedo, std::make_unique< Texture >(Uniform::AlbedoSampler, SurfaceAlbedoColor, texture));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to material '" << this->name() << "' for albedo component !";

			return false;
		}

		static_cast< Texture * >(result.first->second.get())->enableAlpha(enableAlpha);

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		/* A cubemap albedo needs 3D coordinates; without this the shader compiles against 2D
		 * ones and samples the wrong thing. */
		if ( texture->request3DTextureCoordinates() )
		{
			this->enableFlag(PrimaryTextureCoordinatesUses3D);
		}

		return true;
	}

	bool
	StandardResource::setAlbedoComponentFromRenderTarget (const std::shared_ptr< TextureInterface > & texture, bool enableAlpha) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the albedo component.";

			return false;
		}

		const auto result = m_components.emplace(ComponentType::Albedo, std::make_unique< Texture >(Uniform::AlbedoSampler, SurfaceAlbedoColor, texture));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		/* NOTE: No resource dependency here — a raw GPU texture is not a managed resource. The
		 * caller owns its lifetime and must outlive the material. */
		static_cast< Texture * >(result.first->second.get())->enableAlpha(enableAlpha);

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		if ( texture->request3DTextureCoordinates() )
		{
			this->enableFlag(PrimaryTextureCoordinatesUses3D);
		}

		return true;
	}

	bool
	StandardResource::setRoughnessComponent (float value) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the roughness component.";

			return false;
		}

		const auto uniform = MaterialUB(UniformBlock::Component::Roughness);

		const auto result = m_components.emplace(ComponentType::Roughness, std::make_unique< Value >(uniform));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		this->setRoughness(value);

		return true;
	}

	bool
	StandardResource::setRoughnessComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float value, bool invert, Base::PixelFactory::Channel sourceChannel) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the roughness component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceRoughness, texture) )
		{
			return false;
		}

		auto component = std::make_unique< Texture >(Uniform::RoughnessSampler, SurfaceRoughness, texture);
		component->setSourceChannel(sourceChannel);

		const auto result = m_components.emplace(ComponentType::Roughness, std::move(component));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for roughness component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setRoughness(value);

		m_invertRoughness = invert;

		return true;
	}

	bool
	StandardResource::setMetalnessComponent (float value) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the metalness component.";

			return false;
		}

		const auto uniform = MaterialUB(UniformBlock::Component::Metalness);

		const auto result = m_components.emplace(ComponentType::Metalness, std::make_unique< Value >(uniform));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		this->setMetalness(value);

		return true;
	}

	bool
	StandardResource::setMetalnessComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float value, Base::PixelFactory::Channel sourceChannel) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the metalness component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceMetalness, texture) )
		{
			return false;
		}

		auto component = std::make_unique< Texture >(Uniform::MetalnessSampler, SurfaceMetalness, texture);
		component->setSourceChannel(sourceChannel);

		const auto result = m_components.emplace(ComponentType::Metalness, std::move(component));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for metalness component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setMetalness(value);

		return true;
	}

	bool
	StandardResource::setNormalComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float scale) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the normal component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceNormalVector, texture) )
		{
			return false;
		}

		const auto result = m_components.emplace(ComponentType::Normal, std::make_unique< Texture >(Uniform::NormalSampler, SurfaceNormalVector, texture));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for normal component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setNormalScale(scale);

		return true;
	}

	bool
	StandardResource::setHeightComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float scale, PixelFactory::Channel sourceChannel) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the height component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceHeightValue, texture, sourceChannel) )
		{
			return false;
		}

		auto component = std::make_unique< Texture >(Uniform::HeightSampler, SurfaceHeightValue, texture);
		component->setSourceChannel(sourceChannel);

		const auto result = m_components.emplace(ComponentType::Displacement, std::move(component));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for height component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		m_useParallaxOcclusionMapping = true;

		this->setHeightScale(scale);

		return true;
	}

	void
	StandardResource::setHeightScale (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[HeightScaleOffset] = value;
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setParallaxIterations (int iterations) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[ParallaxParametersOffset] = static_cast< float >(std::clamp(iterations, 0, MaxParallaxIterations));
			m_parallaxIterationsSet = true;
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setParallaxHandover (float start, float end) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			const auto handoverStart = std::max(start, 0.0F);

			m_materialProperties[ParallaxHandoverOffset] = handoverStart;
			m_materialProperties[ParallaxHandoverOffset + 1] = std::max(end, handoverStart);
		}

		this->markVideoMemoryDirty();
	}

	float
	StandardResource::reliefDepth () const noexcept
	{
		return m_useParallaxOcclusionMapping ? this->property(HeightScaleOffset) : 0.0F;
	}

	void
	StandardResource::setParallaxFadeDistances (float start, float end) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			const auto fadeStart = std::max(start, 0.0F);

			m_materialProperties[ParallaxParametersOffset + 1] = fadeStart;
			m_materialProperties[ParallaxParametersOffset + 2] = std::max(end, fadeStart);
		}

		this->markVideoMemoryDirty();
	}

	bool
	StandardResource::setReflectionComponent (const std::shared_ptr< TextureResource::Abstract > & texture) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the reflection component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceReflectionColor, texture) )
		{
			return false;
		}

		const auto result = m_components.emplace(ComponentType::Reflection, std::make_unique< Texture >(Uniform::ReflectionSampler, SurfaceReflectionColor, texture));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for reflection component !";

			return false;
		}

		/* Explicitly authored cubemap: artistic intent, never replaced by SSR/RTR. The
		 * render-target variant below stays overridable — a probe is scene-coherent. */
		m_reflectionIsArtistic = true;

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		return true;
	}

	bool
	StandardResource::setReflectionComponentFromRenderTarget (const std::shared_ptr< Vulkan::TextureInterface > & renderTarget) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the reflection component.";

			return false;
		}

		/* NOTE: Using TextureInterface constructor - no resource dependency tracking. */
		const auto result = m_components.emplace(ComponentType::Reflection, std::make_unique< Texture >(Uniform::ReflectionSampler, SurfaceReflectionColor, renderTarget));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		/* NOTE: No addDependency() for TextureInterface - it's not a loadable resource. */

		/* A render target is the RENDERED SCENE: an absolute luminance — the shader must not
		 * re-apply the environment luminance to it (see LightGenerator::reflectionIntensity()). */
		m_reflectionSourceIsAbsolute = true;
		m_reflectionSourceScale = renderTargetScale(*renderTarget);

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		return true;
	}

	bool
	StandardResource::samplesTexture (const Vulkan::TextureInterface * texture) const noexcept
	{
		if ( texture == nullptr )
		{
			return false;
		}

		for ( const auto & [componentType, component] : m_components )
		{
			if ( component != nullptr && component->texture().get() == texture )
			{
				return true;
			}
		}

		return false;
	}

	bool
	StandardResource::setReflectionComponentFromEnvironmentCubemap (float IBLIntensity) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the reflection component.";

			return false;
		}

		m_isUsingEnvironmentCubemap = true;

		this->setProperty(IBLIntensityOffset, std::clamp(IBLIntensity, 0.0F, 1.0F));

		return true;
	}

	bool
	StandardResource::setPostProcessReflectivity (float amount) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the reflection component.";

			return false;
		}

		/* No cubemap, no sampler, no Reflection component: the value is published into the
		 * material-properties G-buffer for SSR/RTR to read. Mirror of the "Value" filling type
		 * handled in parseReflectionComponent().
		 * ⚠️ The scalar goes in the UBO and the ROUTING in a flag bit, deliberately. It used to
		 * reach the shader as a GLSL literal (`"(" + std::to_string(amount) + ")"`), and the
		 * program caches key on the descriptor layout and on material FLAG BITS, never on plain
		 * values — so two materials differing only in this amount were one edit away from sharing
		 * a program built with the other one's literal. The UBO slot is shared with the artistic
		 * ReflectionAmount, which this path never sets. */
		this->setProperty(ReflectionAmountOffset, std::clamp(amount, 0.0F, 1.0F));

		this->enableFlag(PostProcessReflectivityEnabled);

		this->markVideoMemoryDirty();

		return true;
	}

	bool
	StandardResource::setRefractionComponentFromEnvironmentCubemap (float ior) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the refraction component.";

			return false;
		}

		m_isUsingEnvironmentCubemapForRefraction = true;

		this->setIOR(ior);

		return true;
	}

	bool
	StandardResource::setRefractionComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float ior) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the refraction component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceRefractionColor, texture) )
		{
			return false;
		}

		const auto result = m_components.emplace(ComponentType::Refraction, std::make_unique< Texture >(Uniform::RefractionSampler, SurfaceRefractionColor, texture));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for refraction component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setIOR(ior);

		return true;
	}

	bool
	StandardResource::setRefractionComponentFromRenderTarget (const std::shared_ptr< Vulkan::TextureInterface > & renderTarget, float ior) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the refraction component.";

			return false;
		}

		/* NOTE: Using TextureInterface constructor - no resource dependency tracking. */
		const auto result = m_components.emplace(ComponentType::Refraction, std::make_unique< Texture >(Uniform::RefractionSampler, SurfaceRefractionColor, renderTarget));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		/* NOTE: No addDependency() for TextureInterface - it's not a loadable resource. */

		/* Absolute luminance source — see the reflection variant above. */
		m_refractionSourceIsAbsolute = true;
		m_refractionSourceScale = renderTargetScale(*renderTarget);
		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setIOR(ior);

		return true;
	}

	bool
	StandardResource::setAutoIlluminationComponent (float amount) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the auto-illumination component.";

			return false;
		}

		const auto uniform = MaterialUB(UniformBlock::Component::AutoIlluminationColor);

		m_components[ComponentType::AutoIllumination] = std::make_unique< Value >(uniform);

		/* Value-only semantic: a WHITE emissive driven by the amount alone (PBR's default
		 * emissive color is black — behavioural parity with StandardResource, default white). */
		this->setAutoIlluminationColor(PixelFactory::White);
		this->setAutoIlluminationAmount(amount);

		return true;
	}

	bool
	StandardResource::setAutoIlluminationComponent (const PixelFactory::Color< float > & color, float amount) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the auto-illumination component.";

			return false;
		}

		const auto uniform = MaterialUB(UniformBlock::Component::AutoIlluminationColor);

		const auto result = m_components.emplace(ComponentType::AutoIllumination, std::make_unique< Color >(uniform, color));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		this->setAutoIlluminationColor(color);
		this->setAutoIlluminationAmount(amount);

		return true;
	}

	bool
	StandardResource::setAutoIlluminationComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float amount) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the auto-illumination component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceAutoIlluminationColor, texture) )
		{
			return false;
		}

		const auto result = m_components.emplace(ComponentType::AutoIllumination, std::make_unique< Texture >(Uniform::AutoIlluminationSampler, SurfaceAutoIlluminationColor, texture));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for auto-illumination component !";

			return false;
		}

		/* The texel is multiplied by the emissive colour: white, the identity (its default is black). A loader whose
		 * format tints the texture (glTF's emissiveFactor) sets it afterwards with setAutoIlluminationColor(). */
		this->setAutoIlluminationColor(PixelFactory::White);

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setAutoIlluminationAmount(amount);

		return true;
	}

	bool
	StandardResource::setOpacityComponent (float amount) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the opacity component.";

			return false;
		}

		/* Rule 1: a global opacity value makes the whole surface uniformly translucent. */
		this->enableFlag(OpacityEnabled);
		this->enableBlending(BlendingMode::Normal);

		this->setOpacity(amount);

		return true;
	}

	bool
	StandardResource::setOpacityComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float amount, PixelFactory::Channel sourceChannel) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the opacity component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceOpacityAmount, texture, sourceChannel) )
		{
			return false;
		}

		auto component = std::make_unique< Texture >(Uniform::OpacitySampler, SurfaceOpacityAmount, texture);
		component->setSourceChannel(sourceChannel);

		const auto result = m_components.emplace(ComponentType::Opacity, std::move(component));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for opacity component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);
		this->enableFlag(OpacityEnabled);

		/* Rule 3 (grayscale per-pixel alpha scale) by default: the material blends. Calling
		 * enableAlphaTest() afterwards switches to rule 2 (binary cutout, stays opaque). */
		this->enableBlending(BlendingMode::Normal);

		this->setOpacity(amount);

		return true;
	}

	void
	StandardResource::enableAlphaTest (float threshold) noexcept
	{
		/* Rule 2: binary CUTOUT — the fragment discards below the threshold and the material
		 * STAYS OPAQUE (opaque render list, depth write kept, no back-to-front sorting). */
		this->enableFlag(AlphaTestEnabled);
		this->disableFlag(BlendingEnabled);

		this->setAlphaThresholdToDiscard(threshold);
	}

	bool
	StandardResource::setImposterAtlas (const std::shared_ptr< ImposterAtlas > & atlas, const Vector< 4, float > & bounds) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} << "The resource '" << this->name() << "' is created ! Unable to make it an imposter.";

			return false;
		}

		if ( atlas == nullptr || !atlas->isCreated() )
		{
			TraceError{ClassId} << "The imposter material '" << this->name() << "' needs a created atlas !";

			return false;
		}

		if ( !this->setAlbedoComponentFromRenderTarget(atlas->albedoTexture(), true) )
		{
			return false;
		}

		/* The normal atlas is a raw GPU texture, like the albedo's: no resource dependency, the atlas is held. */
		const auto result = m_components.emplace(ComponentType::Normal, std::make_unique< Texture >(Uniform::NormalSampler, SurfaceNormalVector, atlas->normalTexture()));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		m_imposterAtlas = atlas;

		const auto gridSize = static_cast< float >(atlas->gridSize());

		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[ImposterBoundsOffset] = bounds[X];
			m_materialProperties[ImposterBoundsOffset + 1] = bounds[Y];
			m_materialProperties[ImposterBoundsOffset + 2] = bounds[Z];
			m_materialProperties[ImposterBoundsOffset + 3] = bounds[W] > 0.0F ? bounds[W] : 1.0F;

			m_materialProperties[ImposterGridOffset] = gridSize;
			m_materialProperties[ImposterGridOffset + 1] = 1.0F / gridSize;
			m_materialProperties[ImposterGridOffset + 2] = atlas->depthRange()[X];
			m_materialProperties[ImposterGridOffset + 3] = atlas->depthRange()[Y];
		}

		this->enableFlag(ImposterAtlasEnabled);
		this->enableHashedAlphaTest();

		return true;
	}

	void
	StandardResource::enableHashedAlphaTest () noexcept
	{
		/* The fixed threshold stays stored: the ray-traced alpha test reads it (the ray-query hit shaders have
		 * no screen derivatives to size a lattice with). */
		if ( !this->isFlagEnabled(AlphaTestEnabled) )
		{
			this->enableAlphaTest(DefaultAlphaThreshold);
		}

		this->enableFlag(AlphaHashedEnabled);
	}

	bool
	StandardResource::setAmbientOcclusionComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float intensity, PixelFactory::Channel sourceChannel) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the ambient occlusion component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceAmbientOcclusion, texture, sourceChannel) )
		{
			return false;
		}

		auto component = std::make_unique< Texture >(Uniform::AmbientOcclusionSampler, SurfaceAmbientOcclusion, texture);
		component->setSourceChannel(sourceChannel);

		const auto result = m_components.emplace(ComponentType::AmbientOcclusion, std::move(component));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for ambient occlusion component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setAOIntensity(intensity);

		return true;
	}

	bool
	StandardResource::setReflectivityMapComponent (const std::shared_ptr< TextureResource::Abstract > & texture) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the reflectivity map component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceReflectivityMap, texture) )
		{
			return false;
		}

		const auto result = m_components.emplace(ComponentType::ReflectivityMap, std::make_unique< Texture >(Uniform::ReflectivityMapSampler, SurfaceReflectivityMap, texture));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for reflectivity map component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		return true;
	}

	bool
	StandardResource::setClearCoatComponent (float factor, float roughness) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the clear coat component.";

			return false;
		}

		const auto uniform = MaterialUB(UniformBlock::Component::ClearCoatFactor);

		const auto result = m_components.emplace(ComponentType::ClearCoat, std::make_unique< Value >(uniform));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		this->setClearCoatFactor(factor);
		this->setClearCoatRoughness(roughness);

		return true;
	}

	bool
	StandardResource::setClearCoatComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float roughness, float factor, Base::PixelFactory::Channel sourceChannel) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the clear coat component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceClearCoatFactor, texture) )
		{
			return false;
		}

		auto component = std::make_unique< Texture >(Uniform::ClearCoatSampler, SurfaceClearCoatFactor, texture);
		component->setSourceChannel(sourceChannel);

		const auto result = m_components.emplace(ComponentType::ClearCoat, std::move(component));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for clear coat component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setClearCoatFactor(factor);
		this->setClearCoatRoughness(roughness);

		return true;
	}

	bool
	StandardResource::setClearCoatRoughnessComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float factor, float roughness, Base::PixelFactory::Channel sourceChannel) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the clear coat roughness component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceClearCoatRoughness, texture) )
		{
			return false;
		}

		auto component = std::make_unique< Texture >(Uniform::ClearCoatRoughnessSampler, SurfaceClearCoatRoughness, texture);
		component->setSourceChannel(sourceChannel);

		const auto result = m_components.emplace(ComponentType::ClearCoatRoughness, std::move(component));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for clear coat roughness component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setClearCoatFactor(factor);
		this->setClearCoatRoughness(roughness);

		return true;
	}

	bool
	StandardResource::setClearCoatNormalComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float scale) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the clear coat normal component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceClearCoatNormal, texture) )
		{
			return false;
		}

		const auto result = m_components.emplace(ComponentType::ClearCoatNormal, std::make_unique< Texture >(Uniform::ClearCoatNormalSampler, SurfaceClearCoatNormal, texture));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for clear coat normal component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setClearCoatNormalScale(scale);

		return true;
	}

	void
	StandardResource::setClearCoatNormalScale (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[ClearCoatNormalScaleOffset] = value;
		}

		this->markVideoMemoryDirty();
	}

	bool
	StandardResource::setSubsurfaceComponent (float intensity, float radius, const PixelFactory::Color< float > & color) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the subsurface component.";

			return false;
		}

		const auto uniform = MaterialUB(UniformBlock::Component::SubsurfaceIntensity);

		const auto result = m_components.emplace(ComponentType::Subsurface, std::make_unique< Value >(uniform));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		this->setSubsurfaceIntensity(intensity);
		this->setSubsurfaceRadius(radius);
		this->setSubsurfaceColor(color);

		return true;
	}

	bool
	StandardResource::setSubsurfaceThicknessComponent (const std::shared_ptr< TextureResource::Abstract > & texture) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the subsurface thickness component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceSubsurfaceThickness, texture) )
		{
			return false;
		}

		const auto result = m_components.emplace(ComponentType::SubsurfaceThickness, std::make_unique< Texture >(Uniform::SubsurfaceThicknessSampler, SurfaceSubsurfaceThickness, texture));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for subsurface thickness component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		return true;
	}

	bool
	StandardResource::setSheenComponent (const PixelFactory::Color< float > & color, float roughness) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the sheen component.";

			return false;
		}

		const auto uniform = MaterialUB(UniformBlock::Component::SheenColor);

		const auto result = m_components.emplace(ComponentType::Sheen, std::make_unique< Color >(uniform, color));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		this->setSheenColor(color);
		this->setSheenRoughness(roughness);

		return true;
	}

	bool
	StandardResource::setSheenComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float roughness) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the sheen component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceSheenColor, texture) )
		{
			return false;
		}

		const auto result = m_components.emplace(ComponentType::Sheen, std::make_unique< Texture >(Uniform::SheenSampler, SurfaceSheenColor, texture));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for sheen component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setSheenRoughness(roughness);

		return true;
	}

	bool
	StandardResource::setSheenRoughnessComponent (const std::shared_ptr< TextureResource::Abstract > & texture, const Base::PixelFactory::Color< float > & color, float roughness, Base::PixelFactory::Channel sourceChannel) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the sheen roughness component.";

			return false;
		}

		/* ⚠️ The ALPHA channel, per KHR_materials_sheen — and deliberately a component of its own
		 * rather than the A of the colour map: the two maps may be different images, and they do
		 * not share a colour space (the colour is sRGB, this is linear data). When an asset packs
		 * both into one image, as SheenCloth does, the texture cache hands out its two colour-space
		 * slots for the same index and each component gets the one it needs. */
		if ( !Texture::hasExpectedColorSpace(SurfaceSheenRoughness, texture) )
		{
			return false;
		}

		auto component = std::make_unique< Texture >(Uniform::SheenRoughnessSampler, SurfaceSheenRoughness, texture);
		component->setSourceChannel(sourceChannel);

		const auto result = m_components.emplace(ComponentType::SheenRoughness, std::move(component));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for sheen roughness component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setSheenColor(color);
		this->setSheenRoughness(roughness);

		return true;
	}

	bool
	StandardResource::setAnisotropyComponent (float anisotropy, float rotation) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the anisotropy component.";

			return false;
		}

		const auto uniform = MaterialUB(UniformBlock::Component::Anisotropy);

		const auto result = m_components.emplace(ComponentType::Anisotropy, std::make_unique< Value >(uniform));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		this->setAnisotropy(anisotropy);
		this->setAnisotropyRotation(rotation);

		return true;
	}

	bool
	StandardResource::setAnisotropyComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float anisotropy, float rotation) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the anisotropy component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceAnisotropy, texture) )
		{
			return false;
		}

		const auto result = m_components.emplace(ComponentType::Anisotropy, std::make_unique< Texture >(Uniform::AnisotropySampler, SurfaceAnisotropy, texture));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for anisotropy component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setAnisotropy(anisotropy);
		this->setAnisotropyRotation(rotation);

		return true;
	}

	bool
	StandardResource::isComponentPresent (ComponentType componentType) const noexcept
	{
		return m_components.contains(componentType);
	}

	/* ==================== Dynamic Property Setters ==================== */

	void
	StandardResource::setAlbedoColor (const PixelFactory::Color< float > & color) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[AlbedoColorOffset] = color.red();
			m_materialProperties[AlbedoColorOffset+1] = color.green();
			m_materialProperties[AlbedoColorOffset+2] = color.blue();
			m_materialProperties[AlbedoColorOffset+3] = color.alpha();
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setRoughness (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[RoughnessOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setMetalness (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[MetalnessOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setNormalScale (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[NormalScaleOffset] = value;
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setIOR (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[IOROffset] = std::clamp(value, 1.0F, 3.0F);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setIBLIntensity (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[IBLIntensityOffset] = std::clamp(value, 0.0F, 1.0F);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setAutoIlluminationColor (const PixelFactory::Color< float > & color) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[AutoIlluminationColorOffset] = color.red();
			m_materialProperties[AutoIlluminationColorOffset+1] = color.green();
			m_materialProperties[AutoIlluminationColorOffset+2] = color.blue();
			m_materialProperties[AutoIlluminationColorOffset+3] = color.alpha();
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setAutoIlluminationAmount (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[AutoIlluminationAmountOffset] = std::max(0.0F, value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setOpacity (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[OpacityOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setAlphaThresholdToDiscard (float threshold) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[AlphaThresholdOffset] = clampToUnit(threshold);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setReflectionAmount (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[ReflectionAmountOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setRefractionAmount (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[RefractionAmountOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setAOIntensity (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[AOIntensityOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setFogResponse (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[FogResponseOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setAOResponse (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[AOResponseParametersOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setVolumeReflectance (const Base::Math::Vector< 3, float > & reflectance) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[VolumeReflectanceOffset] = clampToUnit(reflectance[Base::Math::X]);
			m_materialProperties[VolumeReflectanceOffset + 1] = clampToUnit(reflectance[Base::Math::Y]);
			m_materialProperties[VolumeReflectanceOffset + 2] = clampToUnit(reflectance[Base::Math::Z]);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setDoFMask (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[DoFMaskOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setLightFace (bool state) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[LightFaceParametersOffset] = state ? 1.0F : 0.0F;
		}

		this->markVideoMemoryDirty();
	}

	bool
	StandardResource::isLightFace () const noexcept
	{
		return this->property(LightFaceParametersOffset) > 0.5F;
	}

	void
	StandardResource::setClearCoatFactor (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[ClearCoatFactorOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setClearCoatRoughness (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[ClearCoatRoughnessOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setSubsurfaceIntensity (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[SubsurfaceIntensityOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setSubsurfaceRadius (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[SubsurfaceRadiusOffset] = std::max(0.0F, value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setSubsurfaceColor (const PixelFactory::Color< float > & color) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[SubsurfaceColorOffset] = color.red();
			m_materialProperties[SubsurfaceColorOffset+1] = color.green();
			m_materialProperties[SubsurfaceColorOffset+2] = color.blue();
			m_materialProperties[SubsurfaceColorOffset+3] = color.alpha();
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setSheenColor (const PixelFactory::Color< float > & color) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[SheenColorOffset] = color.red();
			m_materialProperties[SheenColorOffset+1] = color.green();
			m_materialProperties[SheenColorOffset+2] = color.blue();
			m_materialProperties[SheenColorOffset+3] = color.alpha();
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setSheenRoughness (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[SheenRoughnessOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setAnisotropy (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[AnisotropyOffset] = std::clamp(value, -1.0F, 1.0F);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setAnisotropyRotation (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[AnisotropyRotationOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	/* ==================== Transmission Component Setters ==================== */

	bool
	StandardResource::setTransmissionComponent (float factor, const PixelFactory::Color< float > & attenuationColor, float attenuationDistance, float thickness) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the transmission component.";

			return false;
		}

		this->setTransmissionFactor(factor);
		this->setAttenuationColor(attenuationColor);
		this->setAttenuationDistance(attenuationDistance);
		this->setThicknessFactor(thickness);

		/* Enable environment cubemap for transmission (prefiltered cubemap sampling). */
		m_isUsingEnvironmentCubemapForTransmission = true;

		return true;
	}

	bool
	StandardResource::setTransmissionComponent (const std::shared_ptr< TextureResource::Abstract > & texture, const PixelFactory::Color< float > & attenuationColor, float attenuationDistance, float thickness) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the transmission component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceTransmissionFactor, texture) )
		{
			return false;
		}

		const auto result = m_components.emplace(ComponentType::Transmission, std::make_unique< Texture >(Uniform::TransmissionSampler, SurfaceTransmissionFactor, texture));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for transmission component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setTransmissionFactor(1.0F);
		this->setAttenuationColor(attenuationColor);
		this->setAttenuationDistance(attenuationDistance);
		this->setThicknessFactor(thickness);

		/* Enable environment cubemap for transmission (prefiltered cubemap sampling). */
		m_isUsingEnvironmentCubemapForTransmission = true;

		return true;
	}

	bool
	StandardResource::setTransmissionComponentFromGrabPass (float factor, const PixelFactory::Color< float > & attenuationColor, float attenuationDistance, float thickness) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the transmission component.";

			return false;
		}

		this->setTransmissionFactor(factor);
		this->setAttenuationColor(attenuationColor);
		this->setAttenuationDistance(attenuationDistance);
		this->setThicknessFactor(thickness);

		/* Enable GrabPass screen-space transmission (mutually exclusive with cubemap). */
		m_isUsingGrabPassForTransmission = true;
		m_isUsingEnvironmentCubemapForTransmission = false;

		return true;
	}

	bool
	StandardResource::setWaterVolume (const Scenes::WaterMedium & water, float thickness) noexcept
	{
		if ( !water.isEnabled() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' was given a water without extinction: "
				"it declares no water.";

			return false;
		}

		/* The statement is part of the material's definition: a sea reads it without a lock once the material is
		 * loaded (Interface::waterVolume()), so it is never written after that. */
		if ( this->isLoaded() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is loaded ! "
				"Unable to declare its water.";

			return false;
		}

		/* NOTE: Refuses a created material, and leaves it untouched. */
		if ( !this->setTransmissionComponentFromGrabPass(1.0F, water.attenuationColor(), water.attenuationDistance(), thickness) )
		{
			return false;
		}

		this->enableDepthBasedOpacity(true);
		this->setIOR(Scenes::WaterMedium::RefractiveIndex);
		this->setVolumeReflectance(water.diffuseReflectance());

		m_waterVolume = water;

		return true;
	}

	void
	StandardResource::enableDepthBasedOpacity (bool state) noexcept
	{
		m_isUsingDepthBasedOpacity = state;

		if ( state )
		{
			this->enableFlag(DepthBasedOpacityEnabled);
		}
		else
		{
			this->disableFlag(DepthBasedOpacityEnabled);
		}
	}

	void
	StandardResource::enableShoreFoam (const PixelFactory::Color< float > & color, float width, float coverage, float patternScale, float roughness) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to enable the shore foam.";

			return;
		}

		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[ShoreFoamColorOffset] = color.red();
			m_materialProperties[ShoreFoamColorOffset + 1] = color.green();
			m_materialProperties[ShoreFoamColorOffset + 2] = color.blue();
			m_materialProperties[ShoreFoamColorOffset + 3] = clampToUnit(coverage);
			m_materialProperties[ShoreFoamParametersOffset] = std::max(width, 0.001F);
			m_materialProperties[ShoreFoamParametersOffset + 1] = std::max(patternScale, 0.0F);
			m_materialProperties[ShoreFoamParametersOffset + 2] = clampToUnit(roughness);
		}

		this->enableFlag(ShoreFoamEnabled);
	}

	/* ==================== Transmission Dynamic Property Setters ==================== */

	void
	StandardResource::setTransmissionFactor (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[TransmissionFactorOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setAttenuationColor (const PixelFactory::Color< float > & color) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[AttenuationColorOffset] = color.red();
			m_materialProperties[AttenuationColorOffset+1] = color.green();
			m_materialProperties[AttenuationColorOffset+2] = color.blue();
			m_materialProperties[AttenuationColorOffset+3] = color.alpha();
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setAttenuationDistance (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[AttenuationDistanceOffset] = std::max(0.0001F, value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setThicknessFactor (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[ThicknessFactorOffset] = std::max(0.0F, value);
		}

		this->markVideoMemoryDirty();
	}

	/* ==================== Iridescence Component Setters ==================== */

	bool
	StandardResource::setIridescenceComponent (float factor, float ior, float thicknessMin, float thicknessMax) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the iridescence component.";

			return false;
		}

		this->setIridescenceFactor(factor);
		this->setIridescenceIOR(ior);
		this->setIridescenceThicknessMin(thicknessMin);
		this->setIridescenceThicknessMax(thicknessMax);

		return true;
	}

	bool
	StandardResource::setIridescenceComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float ior, float thicknessMin, float thicknessMax) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the iridescence component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceIridescenceFactor, texture) )
		{
			return false;
		}

		const auto result = m_components.emplace(ComponentType::Iridescence, std::make_unique< Texture >(Uniform::IridescenceSampler, SurfaceIridescenceFactor, texture));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for iridescence component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setIridescenceFactor(1.0F);
		this->setIridescenceIOR(ior);
		this->setIridescenceThicknessMin(thicknessMin);
		this->setIridescenceThicknessMax(thicknessMax);

		return true;
	}

	std::string
	StandardResource::volumeThicknessWorldExpression () const noexcept
	{
		return "(" + this->volumeThicknessExpression() + " * dot(" + std::string{ShaderVariable::ModelScale} + ", vec3(1.0 / 3.0)))";
	}

	bool
	StandardResource::declaresTransmission () const noexcept
	{
		return m_components.contains(ComponentType::Transmission) || this->property(TransmissionFactorOffset) > 0.0F;
	}

	std::string
	StandardResource::volumeThicknessExpression () const noexcept
	{
		const auto componentIt = m_components.find(ComponentType::VolumeThickness);

		if ( componentIt == m_components.cend() )
		{
			return MaterialUB(UniformBlock::Component::ThicknessFactor);
		}

		return "(" + componentIt->second->variableName() + " * " + std::string{MaterialUB(UniformBlock::Component::ThicknessFactor)} + ")";
	}

	bool
	StandardResource::setVolumeThicknessComponent (const std::shared_ptr< TextureResource::Abstract > & texture) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the volume thickness component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceVolumeThickness, texture) )
		{
			return false;
		}

		auto component = std::make_unique< Texture >(Uniform::VolumeThicknessSampler, SurfaceVolumeThickness, texture);
		component->setSourceChannel(defaultSourceChannel(ComponentType::VolumeThickness));

		const auto result = m_components.emplace(ComponentType::VolumeThickness, std::move(component));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for volume thickness component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		return true;
	}

	bool
	StandardResource::setIridescenceThicknessComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float thicknessMin, float thicknessMax) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the iridescence thickness component.";

			return false;
		}

		if ( !Texture::hasExpectedColorSpace(SurfaceIridescenceThickness, texture) )
		{
			return false;
		}

		auto component = std::make_unique< Texture >(Uniform::IridescenceThicknessSampler, SurfaceIridescenceThickness, texture);
		component->setSourceChannel(defaultSourceChannel(ComponentType::IridescenceThickness));

		const auto result = m_components.emplace(ComponentType::IridescenceThickness, std::move(component));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for iridescence thickness component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setIridescenceThicknessMin(thicknessMin);
		this->setIridescenceThicknessMax(thicknessMax);

		return true;
	}

	/* ==================== Iridescence Dynamic Property Setters ==================== */

	void
	StandardResource::setIridescenceFactor (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[IridescenceFactorOffset] = clampToUnit(value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setIridescenceIOR (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[IridescenceIOROffset] = std::clamp(value, 1.0F, 2.333F);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setIridescenceThicknessMin (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[IridescenceThicknessMinOffset] = std::max(0.0F, value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setIridescenceThicknessMax (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[IridescenceThicknessMaxOffset] = std::max(0.0F, value);
		}

		this->markVideoMemoryDirty();
	}

	/* ==================== Dispersion Component Setters ==================== */

	bool
	StandardResource::setDispersionComponent (float dispersion) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the dispersion component.";

			return false;
		}

		this->setProperty(DispersionOffset, std::max(dispersion, 0.0F));

		return true;
	}

	/* ==================== Dispersion Dynamic Property Setters ==================== */

	void
	StandardResource::setDispersion (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[DispersionOffset] = std::max(value, 0.0F);
		}

		this->markVideoMemoryDirty();
	}

	/* ==================== Specular Component Setters (KHR_materials_specular) ==================== */

	bool
	StandardResource::setSpecularComponent (float factor, const Base::PixelFactory::Color< float > & color) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the specular component.";

			return false;
		}

		this->setSpecularFactor(factor);
		this->setSpecularColor(color);

		return true;
	}

	bool
	StandardResource::setSpecularComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float factor) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the specular component.";

			return false;
		}

		/* ⚠️ The A CHANNEL, per KHR_materials_specular — not red like every other scalar map in
		 * this engine. `enableAlpha` is passed so the intent is recorded on the component; it is
		 * inert plumbing today (nothing reads it, and the material's opacity is decided by the
		 * blending flag, never by a component), so it cannot make the material translucent. */
		if ( !Texture::hasExpectedColorSpace(SurfaceSpecularFactor, texture) )
		{
			return false;
		}

		auto component = std::make_unique< Texture >(Uniform::SpecularSampler, SurfaceSpecularFactor, texture, 0, Base::Math::Vector< 3, float >{1.0F, 1.0F, 1.0F}, true);
		component->setSourceChannel(Base::PixelFactory::Channel::Alpha);

		const auto result = m_components.emplace(ComponentType::Specular, std::move(component));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for specular component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setSpecularFactor(factor);

		return true;
	}

	bool
	StandardResource::setSpecularColorComponent (const std::shared_ptr< TextureResource::Abstract > & texture, const PixelFactory::Color< float > & color) noexcept
	{
		/* A Color is already clamped to [0, 1] by its own constructor, so this conversion loses
		 * nothing — it just routes both overloads through one body. */
		return this->setSpecularColorComponent(texture, Base::Math::Vector< 3, float >{color.red(), color.green(), color.blue()});
	}

	bool
	StandardResource::setSpecularColorComponent (const std::shared_ptr< TextureResource::Abstract > & texture, const Base::Math::Vector< 3, float > & factor) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to create or change the specular colour component.";

			return false;
		}

		/* ⚠️ The variable name ends with "Color", so the texture must be sRGB (checked above) — and that is
		 * exactly right here: KHR_materials_specular declares `specularColorTexture` as sRGB-encoded. The factor
		 * map above must NOT be sRGB, and its `SurfaceSpecularFactor` name requires it linear by the same rule. */
		if ( !Texture::hasExpectedColorSpace(SurfaceSpecularColor, texture) )
		{
			return false;
		}

		auto component = std::make_unique< Texture >(Uniform::SpecularColorSampler, SurfaceSpecularColor, texture);

		const auto result = m_components.emplace(ComponentType::SpecularColor, std::move(component));

		if ( !result.second || result.first->second == nullptr )
		{
			return false;
		}

		if ( !this->addDependency(texture) )
		{
			TraceError{ClassId} << "Unable to link the texture '" << texture->name() << "' dependency to PBR material '" << this->name() << "' for specular colour component !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		this->setSpecularColor(factor);

		return true;
	}

	/* ==================== Specular Dynamic Property Setters ==================== */

	void
	StandardResource::setSpecularFactor (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[SpecularFactorOffset] = std::max(0.0F, value);
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setSpecularColor (const Base::PixelFactory::Color< float > & color) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[SpecularColorOffset] = color.red();
			m_materialProperties[SpecularColorOffset + 1] = color.green();
			m_materialProperties[SpecularColorOffset + 2] = color.blue();
			m_materialProperties[SpecularColorOffset + 3] = color.alpha();
		}

		this->markVideoMemoryDirty();
	}

	void
	StandardResource::setSpecularColor (const Base::Math::Vector< 3, float > & factor) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			/* ⚠️ Written VERBATIM, no clampToUnit: KHR_materials_specular allows this factor above 1
			 * and the shader clamps the resulting F0, not its inputs. Passing through a
			 * PixelFactory::Color here would silently cap it at 1 — which is the defect this overload
			 * exists to undo. */
			m_materialProperties[SpecularColorOffset] = factor[Base::Math::X];
			m_materialProperties[SpecularColorOffset + 1] = factor[Base::Math::Y];
			m_materialProperties[SpecularColorOffset + 2] = factor[Base::Math::Z];
			m_materialProperties[SpecularColorOffset + 3] = 1.0F;
		}

		this->markVideoMemoryDirty();
	}

	/* ==================== Specular JSON Parsing ==================== */

	bool
	StandardResource::parseTextureMapComponent (const Json::Value & data, const char * componentName, ComponentType componentType, const char * samplerName, const char * variableName, Resources::AbstractServiceProvider & serviceProvider) noexcept
	{
		FillingType fillingType{};
		Json::Value componentData{};

		/* Absent is not an error: parseComponentBase() returns true with FillingType::None. */
		if ( !parseComponentBase(data, componentName, fillingType, componentData, true) )
		{
			return false;
		}

		if ( fillingType == FillingType::None )
		{
			return true;
		}

		/* NOTE: Without an explicit 'SourceChannel', the map reads its type's channel (glTF: the thickness maps in G). */
		const auto result = m_components.emplace(componentType, std::make_unique< Texture >(samplerName, variableName, componentData, fillingType, serviceProvider, defaultSourceChannel(componentType), componentType == ComponentType::ClearCoatNormal));

		if ( !result.second || result.first->second == nullptr )
		{
			TraceError{ClassId} << "Unable to create the '" << componentName << "' texture map of material '" << this->name() << "' !";

			return false;
		}

		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);

		return true;
	}

	bool
	StandardResource::parseSpecularComponent (const Json::Value & data) noexcept
	{
		/* NOTE: A trust boundary (a material file). The component reads like every other one (docs/material-json-format.md):
		 * { "Type": "Value", "Data": <factor>, "Color": [r, g, b(, a)] }. An absent component keeps the defaults (factor 1,
		 * white); anything present of the wrong shape refuses the material. parseComponentBase() checks the objects first:
		 * jsoncpp's isMember() aborts on another type. */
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

		const auto factor = FastJSON::asValue< float >(componentData);

		if ( !factor )
		{
			TraceError{ClassId} << "The '" << SpecularKHRString << "' factor must be a finite number !";

			return false;
		}

		this->setSpecularFactor(*factor);

		const auto & specularData = data[SpecularKHRString];

		if ( specularData.isMember(JKColor) )
		{
			const auto & colorData = specularData[JKColor];

			if ( !colorData.isArray() )
			{
				TraceError{ClassId} << "The '" << SpecularKHRString << "' color must be a JSON array !";

				return false;
			}

			this->setSpecularColor(parseColorComponent(colorData));
		}

		return true;
	}

	/* ==================== Iridescence JSON Parsing ==================== */

	bool
	StandardResource::parseIridescenceComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept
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
			{
				const auto factor = parseValueComponent(componentData);
				const auto ior = FastJSON::getValue< float >(data[IridescenceString], "IOR").value_or(DefaultIridescenceIOR);
				const auto thicknessMin = FastJSON::getValue< float >(data[IridescenceString], "ThicknessMin").value_or(DefaultIridescenceThicknessMin);
				const auto thicknessMax = FastJSON::getValue< float >(data[IridescenceString], "ThicknessMax").value_or(DefaultIridescenceThicknessMax);

				return this->setIridescenceComponent(factor, ior, thicknessMin, thicknessMax);
			}

			case FillingType::Gradient :
			case FillingType::Texture :
			case FillingType::VolumeTexture :
			case FillingType::Cubemap :
			case FillingType::AnimatedTexture :
			{
				const auto result = m_components.emplace(ComponentType::Iridescence, std::make_unique< Texture >(Uniform::IridescenceSampler, SurfaceIridescenceFactor, componentData, fillingType, serviceProvider));

				if ( !result.second || result.first->second == nullptr )
				{
					return false;
				}

				this->enableFlag(TextureEnabled);
				this->enableFlag(UsePrimaryTextureCoordinates);

				const auto ior = FastJSON::getValue< float >(data[IridescenceString], "IOR").value_or(DefaultIridescenceIOR);
				const auto thicknessMin = FastJSON::getValue< float >(data[IridescenceString], "ThicknessMin").value_or(DefaultIridescenceThicknessMin);
				const auto thicknessMax = FastJSON::getValue< float >(data[IridescenceString], "ThicknessMax").value_or(DefaultIridescenceThicknessMax);

				this->setIridescenceFactor(FastJSON::getValue< float >(data[IridescenceString], JKValue).value_or(1.0F));
				this->setIridescenceIOR(ior);
				this->setIridescenceThicknessMin(thicknessMin);
				this->setIridescenceThicknessMax(thicknessMax);
			}
				return true;

			case FillingType::None :
				/* Iridescence is optional. */
				return true;

			default:
				TraceError{ClassId} << "Invalid filling type for PBR material '" << this->name() << "' resource iridescence component !";

				return false;
		}
	}

	/* ==================== Emissive Strength Component (KHR_materials_emissive_strength) ==================== */

	bool
	StandardResource::setEmissiveStrength (float strength) noexcept
	{
		if ( this->isCreated() )
		{
			TraceWarning{ClassId} <<
				"The resource '" << this->name() << "' is created ! "
				"Unable to change the emissive strength.";

			return false;
		}

		this->setProperty(EmissiveStrengthOffset, std::max(0.0F, strength));

		return true;
	}

	void
	StandardResource::setEmissiveStrengthValue (float value) noexcept
	{
		{
			const Base::MutexLock lock{m_propertiesAccess};

			m_materialProperties[EmissiveStrengthOffset] = std::max(0.0F, value);
		}

		this->markVideoMemoryDirty();
	}
}
