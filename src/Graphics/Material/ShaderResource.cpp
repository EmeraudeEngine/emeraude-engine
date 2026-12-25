/*
 * src/Graphics/Material/ShaderResource.cpp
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

#include "ShaderResource.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <filesystem>
#include <initializer_list>
#include <iterator>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "EnvironmentReflection.hpp"
#include "FastJSON.hpp"
#include "Graphics/Geometry/HeightfieldSurface.hpp"
#include "Graphics/Geometry/Interface.hpp"
#include "Graphics/Geometry/OceanSurface.hpp"
#include "Graphics/Material/Component/Texture.hpp"
#include "Graphics/Material/DirtyFrameRegions.hpp"
#include "Graphics/Material/GPURTMaterialData.hpp"
#include "Graphics/Material/Interface.hpp"
#include "Graphics/Material/ShaderReloader.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/SharedUniformBuffer.hpp"
#include "Graphics/TextureResource/Abstract.hpp"
#include "Graphics/TextureResource/StoreTexture.hpp"
#include "Graphics/TextureResource/Texture2D.hpp"
#include "Helpers.hpp"
#include "Resources/Container.hpp"
#include "Saphir/AbstractVertexStage.hpp"
#include "Saphir/Code.hpp"
#include "Saphir/Declaration/Types.hpp"
#include "Saphir/Declaration/UniformBlock.hpp"
#include "Saphir/FragmentShader.hpp"
#include "Saphir/Generator/Abstract.hpp"
#include "Saphir/Keys.hpp"
#include "Saphir/LightGenerator.hpp"
#include "Saphir/Program.hpp"
#include "Saphir/SetIndexes.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/ShaderSource.hpp"
#include "Saphir/ShaderSourceResource.hpp"
#include "Saphir/Types.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/LayoutManager.hpp"

/* Forward declarations. */
namespace EmEn::Base::PixelFactory
{
	enum class Channel : uint8_t;
}

namespace EmEn::Graphics::Material
{
	using namespace Base;
	using namespace Saphir;
	using namespace Saphir::Keys;
	using namespace Vulkan;

	namespace
	{
		/* The variables the light generator reads: names, never expressions (it appends swizzles to them). */
		constexpr auto SurfaceAlbedo{"SurfaceAlbedoColor"};
		constexpr auto SurfaceRoughness{"SurfaceRoughness"};
		constexpr auto SurfaceMetalness{"SurfaceMetalness"};
		constexpr auto SurfaceNormal{"SurfaceNormalVector"};
		constexpr auto SurfaceAmbientOcclusion{"SurfaceAmbientOcclusion"};
		constexpr auto SurfaceEmissive{"SurfaceEmissiveColor"};
		constexpr auto SurfaceEmissiveAmount{"SurfaceEmissiveAmount"};
		constexpr auto SurfaceOpacity{"SurfaceOpacityAmount"};

		/* The places of the roles in the per-role arrays. */
		constexpr auto AlbedoRole{static_cast< size_t >(RTTextureRole::Albedo)};
		constexpr auto RoughnessRole{static_cast< size_t >(RTTextureRole::Roughness)};
		constexpr auto MetalnessRole{static_cast< size_t >(RTTextureRole::Metalness)};
		constexpr auto EmissionRole{static_cast< size_t >(RTTextureRole::Emission)};
		constexpr auto OpacityRole{static_cast< size_t >(RTTextureRole::Opacity)};

		/** @brief Whether a role of the "RayTracing" block is a colour. */
		[[nodiscard]]
		constexpr
		bool
		isColorRole (RTTextureRole role) noexcept
		{
			return role == RTTextureRole::Albedo || role == RTTextureRole::Emission;
		}

		/** @brief Whether a role of the "RayTracing" block is one number from 0 to 1. */
		[[nodiscard]]
		constexpr
		bool
		isScalarRole (RTTextureRole role) noexcept
		{
			return role == RTTextureRole::Roughness || role == RTTextureRole::Metalness || role == RTTextureRole::Opacity;
		}

		/* The types of parameter that are textures. */
		constexpr std::string_view Texture2DType{"Texture2D"};
		constexpr std::string_view NormalMapType{"NormalMap"};

		/* The call of surface(), and what it finds in 's'. */
		constexpr auto SurfaceCall{"Surface emSurface = Surface(vec3(0.5), 1.0, vec3(0.0, 0.0, 1.0), 0.5, 0.0, 1.0, vec3(0.0), EmDefaultReactive); surface(emInput, emSurface);"};

		/* What 's.reactive' holds when surface() does not write it: how much the temporal anti-aliasing distrusts its history
		 * on a material that animates with the time. 0.49 (owner, 2026-12-24, on a measurement: graphics doc 46): the largest
		 * GRADED request — less history, no mark for the next frame (the mark starts above 0.5, Effects/Resolve/TAA.cpp) — the
		 * value a directional light writes over the caustics of a sea. At 0 a scrolling pattern lost its contrast (90 against
		 * 147); at 1 the still parts of the material lost their anti-aliasing. An author writes 0 where nothing moves.
		 * GLSL text: a number through std::to_string() follows the locale. */
		constexpr std::string_view DefaultReactive{"0.49"};

		/* The member of the surface the reactive mask reads. */
		constexpr auto SurfaceReactive{"emSurface.reactive"};

		/* What the engine declares beside the author's text in one program or another, and that no prefix of the engine marks:
		 * the probe refuses an author's declaration of the same name, as the program that has it would. */
		constexpr auto EngineNames = std::to_array< std::string_view >({
			UniformBlock::Type::View, UniformBlock::Type::CubemapView, UniformBlock::Type::CSMView,
			UniformBlock::Type::DirectionalLight, UniformBlock::Type::PointLight,
			UniformBlock::Type::SpotLight, UniformBlock::Type::LineLight,
			"LightBlock", "DirectionWorldSpace", ShaderVariable::PositionLightSpace, EnvironmentReflection::CameraWorldPosition,
			Uniform::ShadowMapSampler, Uniform::ShadowMapArraySampler, Uniform::ColorProjectionSampler,
			Bindless::Textures2D, Bindless::TexturesCube, Bindless::TexturesCubeArray,
			Struct::CubemapFace,
			/* The surface of a terrain. */
			Geometry::HeightfieldSurface::HeightsSamplerName, Geometry::HeightfieldSurface::NormalsSamplerName,
			Geometry::HeightfieldSurface::UniformBlockName, Geometry::HeightfieldSurface::UniformBlockInstance,
			Geometry::HeightfieldSurface::PixelPositionVarying, Geometry::HeightfieldSurface::PixelToWorldVarying, Geometry::HeightfieldSurface::PixelToViewVarying,
			"hfHeight", "hfNormalAt", "hfPixelNormalAt",
			/* The surface of an ocean. */
			Geometry::OceanSurface::DisplacementSamplerName, Geometry::OceanSurface::SlopesSamplerName, Geometry::OceanSurface::PreviousDisplacementSamplerName,
			Geometry::OceanSurface::PreviousPositionVariable, Geometry::OceanSurface::FoamSamplerName, Geometry::OceanSurface::ShelterSamplerName,
			Geometry::OceanSurface::SurfaceRiseFunction, Geometry::OceanSurface::WhitecapFunction,
			Geometry::OceanSurface::UniformBlockName, Geometry::OceanSurface::UniformBlockInstance, Geometry::OceanSurface::LatticePositionVariable,
			"ocShelterAt", "ocCascadeWeight", "ocDisplacementAt", "ocPreviousDisplacementAt", "ocNormalAt", "ocFoamBSpline"
		});

		constexpr std::string_view NeutralSurface{"void surface (in SurfaceInput i, inout Surface s) { }\n"};

		/* What a material whose "Displace" file does not compile draws with: the vertices stay. */
		constexpr std::string_view NeutralDisplace{"void displace (in DisplaceInput i, inout Displacement d) { }\n"};

		/* What the vertex stages declare beside the author's displace(), on top of EngineNames (the attributes have the
		 * 'va' prefix, the pushed block's instance the 'pc' one). */
		constexpr auto VertexEngineNames = std::to_array< std::string_view >({
			"InstanceTransforms", "ubInstanceTransforms", "SkinningMatrices", "ubSkinningMatrices", PushConstant::Type::Matrices
		});

		/* The test of a cutout: the threshold is the parameter the key "AlphaThreshold" declares, a value of the block
		 * (never a literal: changing it compiles nothing). */
		constexpr auto CutoutTest{"if ( emSurface.opacity < uAlphaThreshold ) { discard; }"};

		/* The shadow of a blended surface: a depth map holds no partial occlusion, and the rays cut it at the same 0.5. */
		constexpr auto BlendedShadowTest{"if ( emSurface.opacity < 0.5 ) { discard; }"};

		static_assert(GPURTMaterialData::RTBlendedCutoff == 0.5F, "BlendedShadowTest writes the rays' cutoff of a blended surface.");
	}

	ShaderResource::ShaderResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags) noexcept
		: Interface{serviceProvider, name, resourceFlags}
	{

	}

	ShaderResource::~ShaderResource ()
	{
		this->destroy();
	}

	bool
	ShaderResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		return this->setLoadSuccess(true);
	}

	bool
	ShaderResource::load (const Json::Value & data) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( !data.isObject() )
		{
			TraceError{ClassId} << "The shader material '" << this->name() << "' is not a JSON object !";

			return this->setLoadSuccess(false);
		}

		if ( !data.isMember(JKParent) )
		{
			return this->setLoadSuccess(this->parse(data));
		}

		const auto resolved = this->resolveParents(data);

		return this->setLoadSuccess(resolved.has_value() && this->parse(*resolved));
	}

	std::optional< Json::Value >
	ShaderResource::readParent (const Json::Value & variant) const noexcept
	{
		const auto * container = this->serviceProvider().container< ShaderResource >();
		const auto name = FastJSON::getValue< std::string >(variant, JKParent);
		const auto filepath = container != nullptr && name.has_value() ? container->localFilepath(*name) : std::nullopt;

		if ( !filepath.has_value() )
		{
			TraceError{ClassId} << "The shader material '" << this->name() << "' is refused: its parent '" << name.value_or("?") << "' is not a file of the store !";

			return std::nullopt;
		}

		auto parent = FastJSON::getRootFromFile(*filepath);

		if ( !parent.has_value() || !parent->isObject() )
		{
			TraceError{ClassId} << "The shader material '" << this->name() << "' is refused: its parent '" << *name << "' is not readable !";

			return std::nullopt;
		}

		return parent;
	}

	bool
	ShaderResource::overrideValues (Json::Value & ancestor, const Json::Value & values) const noexcept
	{
		for ( const auto & name : values.getMemberNames() )
		{
			if ( !ancestor.isMember(JKParameters) || !ancestor[JKParameters].isMember(name) || !ancestor[JKParameters][name].isObject() )
			{
				TraceError{ClassId} << "The shader material '" << this->name() << "' is refused: its parent has no parameter '" << name << "' !";

				return false;
			}

			ancestor[JKParameters][name][ShaderParameterList::JKValue] = values[name];
		}

		return true;
	}

	std::optional< Json::Value >
	ShaderResource::resolveParents (const Json::Value & data) const noexcept
	{
		const auto refuse = [this] (const char * reason) -> std::optional< Json::Value > {
			TraceError{ClassId} << "The shader material '" << this->name() << "' is refused: " << reason << " !";

			return std::nullopt;
		};

		/* What the variants change, the nearest one winning. */
		Json::Value values{Json::objectValue};
		Json::Value physicalMaterial;
		std::optional< Json::Value > alphaThreshold;
		std::optional< Json::Value > blendingMode;
		std::optional< Json::Value > maxDisplacement;
		Json::Value current{data};

		for ( size_t depth = 0; depth <= MaxParents; ++depth )
		{
			if ( physicalMaterial.isNull() && current.isMember(Physics::PhysicalMaterial::JKPhysicalMaterial) )
			{
				physicalMaterial = current[Physics::PhysicalMaterial::JKPhysicalMaterial];
			}

			/* NOTE: Kept whatever it holds, a null too: parseAlphaThreshold() refuses what is not a number. */
			if ( !alphaThreshold.has_value() && current.isMember(JKAlphaThreshold) )
			{
				alphaThreshold = current[JKAlphaThreshold];
			}

			if ( !blendingMode.has_value() && current.isMember(JKBlendingMode) )
			{
				blendingMode = current[JKBlendingMode];
			}

			/* A variant that raises the amplitude of displace() says how far it now goes. */
			if ( !maxDisplacement.has_value() && current.isMember(JKMaxDisplacement) )
			{
				maxDisplacement = current[JKMaxDisplacement];
			}

			if ( current.isMember(JKParameters) && !current[JKParameters].isObject() )
			{
				return refuse("its 'Parameters', or the ones of a parent, are not an object");
			}

			if ( !current.isMember(JKParent) )
			{
				/* The first ancestor: it declares, the variants gave values. */
				if ( !this->overrideValues(current, values) )
				{
					return std::nullopt;
				}

				if ( !physicalMaterial.isNull() )
				{
					current[Physics::PhysicalMaterial::JKPhysicalMaterial] = physicalMaterial;
				}

				if ( alphaThreshold.has_value() )
				{
					current[JKAlphaThreshold] = *alphaThreshold;
				}

				if ( blendingMode.has_value() )
				{
					current[JKBlendingMode] = *blendingMode;
				}

				/* NOTE: On an ancestor without a "Displace" file, parseDisplacement() refuses it. */
				if ( maxDisplacement.has_value() )
				{
					current[JKMaxDisplacement] = *maxDisplacement;
				}

				return current;
			}

			if ( current.isMember(JKSource) || current.isMember(JKRequires) || current.isMember(JKRayTracing) || current.isMember(JKDisplace) )
			{
				return refuse("a material with a 'Parent' has neither 'Source', 'Requires', 'RayTracing' nor 'Displace'");
			}

			const auto parameters = current.get(JKParameters, Json::Value{Json::objectValue});

			for ( const auto & name : parameters.getMemberNames() )
			{
				if ( !values.isMember(name) )
				{
					values[name] = parameters[name];
				}
			}

			auto parent = this->readParent(current);

			if ( !parent.has_value() )
			{
				return std::nullopt;
			}

			current = std::move(*parent);
		}

		static_assert(MaxParents == 8, "The message below names the limit.");

		return refuse("it has more than 8 parents, or it is its own ancestor");
	}

	bool
	ShaderResource::parse (const Json::Value & data) noexcept
	{
		const auto sourceName = FastJSON::getValue< std::string >(data, JKSource);

		if ( !sourceName.has_value() || sourceName->empty() )
		{
			TraceError{ClassId} << "The shader material '" << this->name() << "' has no '" << JKSource << "', the name of its GLSL file !";

			return false;
		}

		for ( const auto & key : data.getMemberNames() )
		{
			constexpr std::array< std::string_view, 9 > Keys{JKSource, JKRequires, JKParameters, JKAlphaThreshold, JKBlendingMode, JKRayTracing, JKDisplace, JKMaxDisplacement, Physics::PhysicalMaterial::JKPhysicalMaterial};

			if ( std::ranges::find(Keys, key) == Keys.cend() )
			{
				TraceWarning{ClassId} << "The key '" << key << "' of the shader material '" << this->name() << "' is unknown, ignored !";
			}
		}

		if ( !this->parseRequirements(data) || !this->parseParameters(data) || !this->parseAlphaThreshold(data) || !this->parseBlendingMode(data) || !this->parseRayTracing(data) )
		{
			return false;
		}

		/* A refused object is reported and leaves the defaults: the material still draws. */
		static_cast< void >(m_physicalMaterial.load(data));

		auto * sources = this->serviceProvider().container< ShaderSourceResource >();

		/* NOTE: An unknown name would give the neutral source, without a word about this material. */
		if ( sources == nullptr || !sources->isResourceExists(*sourceName) )
		{
			TraceError{ClassId} << "The shader material '" << this->name() << "' asks for the shader source '" << *sourceName << "', which does not exist !";

			return false;
		}

		m_source = sources->getResource(*sourceName);

		return this->addDependency(m_source) && this->parseDisplacement(data);
	}

	bool
	ShaderResource::parseDisplacement (const Json::Value & data) noexcept
	{
		const bool hasFile = data.isMember(JKDisplace);
		const bool hasDistance = data.isMember(JKMaxDisplacement);

		if ( !hasFile && !hasDistance )
		{
			return true;
		}

		/* NOTE: The bounding volumes of what the material draws grow by that distance (owner, 2026-12-24): without it, a
		 * displaced object would vanish at the edge of the screen. */
		if ( hasFile != hasDistance )
		{
			TraceError{ClassId} << "The shader material '" << this->name() << "' gives '" << (hasFile ? JKDisplace : JKMaxDisplacement) << "' without '" << (hasFile ? JKMaxDisplacement : JKDisplace) << "': a file of displace() and the farthest it moves a vertex come together !";

			return false;
		}

		const auto fileName = FastJSON::getValue< std::string >(data, JKDisplace);

		if ( !fileName.has_value() || fileName->empty() )
		{
			TraceError{ClassId} << "The '" << JKDisplace << "' of the shader material '" << this->name() << "' must be the name of a GLSL file !";

			return false;
		}

		const auto distance = FastJSON::getValue< float >(data, JKMaxDisplacement);

		if ( !distance.has_value() || *distance <= 0.0F )
		{
			TraceError{ClassId} << "The '" << JKMaxDisplacement << "' of the shader material '" << this->name() << "' must be a number above 0 !";

			return false;
		}

		auto * sources = this->serviceProvider().container< ShaderSourceResource >();

		if ( sources == nullptr || !sources->isResourceExists(*fileName) )
		{
			TraceError{ClassId} << "The shader material '" << this->name() << "' asks for the shader source '" << *fileName << "' ('" << JKDisplace << "'), which does not exist !";

			return false;
		}

		m_displaceSource = sources->getResource(*fileName);
		m_maxDisplacement = *distance;

		return this->addDependency(m_displaceSource);
	}

	bool
	ShaderResource::parseRequirements (const Json::Value & data) noexcept
	{
		if ( !data.isMember(JKRequires) )
		{
			return true;
		}

		const auto & list = data[JKRequires];

		if ( !list.isArray() )
		{
			TraceError{ClassId} << "The '" << JKRequires << "' of the shader material '" << this->name() << "' is not an array !";

			return false;
		}

		constexpr std::array< std::pair< std::string_view, Requirement >, 9 > Requirements{{
			{"UV", Requirement::UV},
			{"UV1", Requirement::UV1},
			{"TangentSpace", Requirement::TangentSpace},
			{"WorldPosition", Requirement::WorldPosition},
			{"WorldNormal", Requirement::WorldNormal},
			{"VertexColor", Requirement::VertexColor},
			{"ViewDirection", Requirement::ViewDirection},
			{"Time", Requirement::Time},
			{"PerceptualQualityFactor", Requirement::PerceptualQualityFactor}
		}};

		/* NOTE: Through a span: the iterator of an array is a pointer or a class, depending on the standard library. */
		const std::span known{Requirements};

		for ( const auto & node : list )
		{
			const auto name = FastJSON::asValue< std::string >(node).value_or("?");
			const auto requirementIt = std::ranges::find(known, name, &std::pair< std::string_view, Requirement >::first);

			if ( requirementIt == known.end() )
			{
				TraceError{ClassId} << "The shader material '" << this->name() << "' requires '" << name << "', which is not UV, UV1, TangentSpace, WorldPosition, WorldNormal, VertexColor, ViewDirection, Time or PerceptualQualityFactor !";

				return false;
			}

			m_requirements |= static_cast< uint16_t >(requirementIt->second);
		}

		/* NOTE: The coordinates are only looked at with TextureEnabled (Interface::usingPrimaryTextureCoordinates()). */
		if ( this->needs(Requirement::UV) || this->needs(Requirement::UV1) )
		{
			this->enableFlag(TextureEnabled);
		}

		if ( this->needs(Requirement::UV) )
		{
			this->enableFlag(UsePrimaryTextureCoordinates);
		}

		if ( this->needs(Requirement::UV1) )
		{
			this->enableFlag(UseSecondaryTextureCoordinates);
		}

		if ( this->needs(Requirement::TangentSpace) )
		{
			this->enableFlag(UseTangentSpace);
		}

		if ( this->needs(Requirement::VertexColor) )
		{
			this->enableFlag(UseVertexColors);
		}

		return true;
	}

	bool
	ShaderResource::parseParameters (const Json::Value & data) noexcept
	{
		if ( !data.isMember(JKParameters) )
		{
			return true;
		}

		const auto & list = data[JKParameters];

		if ( !list.isObject() || list.size() > ShaderParameterList::MaxParameters + MaxTextures )
		{
			TraceError{ClassId} << "The '" << JKParameters << "' of the shader material '" << this->name() << "' must be an object of at most " << ShaderParameterList::MaxParameters << " values and " << MaxTextures << " textures !";

			return false;
		}

		/* NOTE: jsoncpp sorts the names: the same file always gives the same block and the same bindings. */
		for ( const auto & name : list.getMemberNames() )
		{
			/* NOTE: Even the magenta would not compile with it: the declaration is in every version of the program. */
			if ( std::ranges::find(EngineNames, "u" + name) != EngineNames.end() )
			{
				TraceError{ClassId} << "The parameter '" << name << "' of the shader material '" << this->name() << "' is refused: 'u" << name << "' is a name of the engine !";

				return false;
			}

			const auto & node = list[name];
			const auto type = node.isObject() ? FastJSON::getValue< std::string >(node, ShaderParameterList::JKType) : std::nullopt;

			if ( type == Texture2DType || type == NormalMapType )
			{
				if ( !this->parseTexture(name, node, type == NormalMapType) )
				{
					return false;
				}

				continue;
			}

			if ( const auto * refusal = m_parameters.add(name, node); refusal != nullptr )
			{
				TraceError{ClassId} << "The parameter '" << name << "' of the shader material '" << this->name() << "' is refused: " << refusal << " !";

				return false;
			}
		}

		const MutexLock lock{m_valuesAccess};

		for ( const auto & parameter : m_parameters.items() )
		{
			this->writeValue(parameter, parameter.defaultValue);
		}

		return true;
	}

	bool
	ShaderResource::parseTexture (const std::string & name, const Json::Value & node, bool isNormalMap) noexcept
	{
		const auto refuse = [this, &name] (const char * reason) {
			TraceError{ClassId} << "The texture '" << name << "' of the shader material '" << this->name() << "' is refused: " << reason << " !";

			return false;
		};

		if ( !ShaderParameterList::isValidName(name) )
		{
			return refuse("a name begins with an upper case letter, followed by letters and digits");
		}

		if ( m_textures.size() >= MaxTextures )
		{
			return refuse("there are too many textures");
		}

		const auto storeName = FastJSON::getValue< std::string >(node, ShaderParameterList::JKValue);

		if ( !storeName.has_value() || storeName->empty() )
		{
			return refuse("its value is not the name of a texture");
		}

		TextureResource::Usage usage{};
		usage.normalMap = isNormalMap;

		if ( node.isMember(JKColorSpace) )
		{
			const auto colorSpace = FastJSON::getValue< std::string >(node, JKColorSpace);

			if ( isNormalMap || ( colorSpace != "sRGB" && colorSpace != "Linear" ) )
			{
				return refuse("its color space is 'sRGB' or 'Linear', and a normal map has none");
			}

			usage.sRGB = colorSpace == "sRGB";
		}

		auto * container = this->serviceProvider().container< TextureResource::Texture2D >();

		/* NOTE: An unknown name would give the default texture, silently on the screen. */
		if ( container == nullptr || !container->isResourceExists(*storeName) )
		{
			return refuse("its value is not a texture of the store");
		}

		auto resource = TextureResource::getStoreTexture(*container, *storeName, usage);

		if ( !this->addDependency(resource) )
		{
			return refuse("it cannot be loaded");
		}

		m_textures.emplace_back(name, std::move(resource), isNormalMap);

		return true;
	}

	bool
	ShaderResource::parseAlphaThreshold (const Json::Value & data) noexcept
	{
		if ( !data.isMember(JKAlphaThreshold) )
		{
			return true;
		}

		const auto threshold = FastJSON::getValue< float >(data, JKAlphaThreshold);

		if ( !threshold.has_value() || *threshold < 0.0F || *threshold > 1.0F )
		{
			TraceError{ClassId} << "The '" << JKAlphaThreshold << "' of the shader material '" << this->name() << "' must be a number from 0 to 1 !";

			return false;
		}

		/* The shadow of a cutout is drawn by the same surface(), and a shadow map has no camera (owner, 2026-12-24). */
		if ( this->needs(Requirement::ViewDirection) )
		{
			TraceError{ClassId} << "The shader material '" << this->name() << "' is refused: a cutout ('" << JKAlphaThreshold << "') cannot require 'ViewDirection', its shadow is drawn without a camera !";

			return false;
		}

		/* NOTE: A value or a texture: both are declared 'uAlphaThreshold', beside the engine's own. */
		if ( m_parameters.find(JKAlphaThreshold) != nullptr || std::ranges::find(m_textures, JKAlphaThreshold, &TextureParameter::name) != m_textures.end() )
		{
			TraceError{ClassId} << "The shader material '" << this->name() << "' is refused: with the key '" << JKAlphaThreshold << "', the engine declares the parameter of that name !";

			return false;
		}

		Json::Value node{Json::objectValue};
		node[ShaderParameterList::JKType] = to_cstring(ShaderParameterType::Float);
		node[ShaderParameterList::JKValue] = static_cast< double >(*threshold);
		node[ShaderParameterList::JKMin] = 0.0;
		node[ShaderParameterList::JKMax] = 1.0;

		if ( const auto * refusal = m_parameters.add(JKAlphaThreshold, node); refusal != nullptr )
		{
			TraceError{ClassId} << "The '" << JKAlphaThreshold << "' of the shader material '" << this->name() << "' is refused: " << refusal << " !";

			return false;
		}

		if ( const auto * parameter = m_parameters.find(JKAlphaThreshold); parameter != nullptr )
		{
			const MutexLock lock{m_valuesAccess};

			this->writeValue(*parameter, parameter->defaultValue);
		}

		/* The opaque render list, the depth write and the G-buffer are kept (Material::AlphaTestEnabled). */
		this->enableFlag(AlphaTestEnabled);

		return true;
	}

	bool
	ShaderResource::parseBlendingMode (const Json::Value & data) noexcept
	{
		if ( !data.isMember(JKBlendingMode) )
		{
			return true;
		}

		constexpr std::array< std::pair< std::string_view, BlendingMode >, 3 > Modes{{
			{NoneString, BlendingMode::None},
			{NormalBlendingString, BlendingMode::Normal},
			{AddBlendingString, BlendingMode::Add}
		}};

		const std::span known{Modes};
		const auto name = FastJSON::getValue< std::string >(data, JKBlendingMode);
		const auto modeIt = name.has_value() ? std::ranges::find(known, std::string_view{*name}, &std::pair< std::string_view, BlendingMode >::first) : known.end();

		if ( modeIt == known.end() )
		{
			/* NOTE: No 'Screen': the scene target holds nits, where that operator subtracts (BlendingMode, Graphics/Types.hpp).
			 * No 'Multiply': a lit surface writes a radiance, in nits, and multiplying the picture by it burns it; a filter
			 * no light reaches is the item 'file-material-multiply-filter' (owner, 2026-12-24). */
			TraceError{ClassId} << "The '" << JKBlendingMode << "' of the shader material '" << this->name() << "' must be 'None', 'Normal' or 'Add' !";

			return false;
		}

		if ( modeIt->second == BlendingMode::None )
		{
			return true;
		}

		if ( this->isFlagEnabled(AlphaTestEnabled) )
		{
			TraceError{ClassId} << "The shader material '" << this->name() << "' is refused: a blended surface ('" << JKBlendingMode << "') cannot be a cutout ('" << JKAlphaThreshold << "') too !";

			return false;
		}

		/* The translucent render lists, back to front, lit forward; out of the deferred lights (deferredLightingEligible()). */
		m_blendingMode = modeIt->second;
		this->enableFlag(BlendingEnabled);

		if ( this->castsNoShadow() )
		{
			TraceWarning{ClassId} <<
				"The shader material '" << this->name() << "' is a blended surface that requires 'ViewDirection': it casts no shadow in "
				"the shadow maps, which have no camera.";
		}

		return true;
	}

	bool
	ShaderResource::parseRayTracing (const Json::Value & data) noexcept
	{
		static_assert(static_cast< size_t >(RTTextureRole::Opacity) + 1 == RayTracingRoleCount, "One role of the block per RTTextureRole.");

		if ( data.isMember(JKRayTracing) )
		{
			const auto & block = data[JKRayTracing];

			if ( !block.isObject() )
			{
				TraceError{ClassId} << "The '" << JKRayTracing << "' of the shader material '" << this->name() << "' is not an object !";

				return false;
			}

			constexpr std::array< std::pair< std::string_view, RTTextureRole >, RayTracingRoleCount > Roles{{
				{"Albedo", RTTextureRole::Albedo},
				{"Normal", RTTextureRole::Normal},
				{"Roughness", RTTextureRole::Roughness},
				{"Metalness", RTTextureRole::Metalness},
				{"Emissive", RTTextureRole::Emission},
				{"Opacity", RTTextureRole::Opacity}
			}};

			/* NOTE: Through a span: the iterator of an array is a pointer or a class, depending on the standard library. */
			const std::span known{Roles};

			for ( const auto & key : block.getMemberNames() )
			{
				const auto roleIt = std::ranges::find(known, std::string_view{key}, &std::pair< std::string_view, RTTextureRole >::first);

				if ( roleIt == known.end() )
				{
					TraceError{ClassId} << "The '" << JKRayTracing << "' of the shader material '" << this->name() << "' names '" << key << "', which is not Albedo, Normal, Roughness, Metalness, Emissive or Opacity !";

					return false;
				}

				/* NOTE: In range: one entry per RTTextureRole (the assertion above). */
				auto & target = *std::next(m_rayTracingRoles.begin(), static_cast< std::ptrdiff_t >(roleIt->second));

				if ( !this->parseRayTracingRole(roleIt->second, key, block[key], target) )
				{
					return false;
				}
			}

			/* The one rule of the rays reads the alpha of an albedo texture before the number of the record
			 * (rtCandidateIsSolid()): that number would never be looked at (owner, 2026-12-24). */
			const auto opacitySource = m_rayTracingRoles[OpacityRole].source;

			if ( m_rayTracingRoles[AlbedoRole].source == RayTracingRole::Source::Texture
				&& ( opacitySource == RayTracingRole::Source::Constant || opacitySource == RayTracingRole::Source::Parameter ) )
			{
				this->traceRayTracingRefusal("Opacity", "a number or a 'Float' parameter cannot go with a texture as 'Albedo', whose alpha the rays cut by: name an opacity texture, or leave 'Opacity' out");

				return false;
			}
		}

		/* The rays cut a cutout by an opacity texture, else by the alpha of the albedo texture (RTAlphaTestGLSL.hpp): with
		 * neither, every ray meets the whole triangle. */
		if ( ( this->isFlagEnabled(AlphaTestEnabled) || this->isFlagEnabled(BlendingEnabled) )
			&& m_rayTracingRoles[OpacityRole].source == RayTracingRole::Source::None
			&& m_rayTracingRoles[AlbedoRole].source != RayTracingRole::Source::Texture )
		{
			TraceWarning{ClassId} <<
				"The shader material '" << this->name() << "' is a cutout or a blended surface the rays see whole: its '" << JKRayTracing << "' gives neither an 'Opacity' "
				"nor a texture as 'Albedo'. Its reflection and its traced shadow are the ones of the full geometry.";
		}

		return true;
	}

	struct ShaderResource::RayTracingReference final
	{
		std::string parameter; ///< The name of a value parameter or of a texture of the material.
		std::optional< uint8_t > sourceChannel; ///< "SourceChannel", when the file gives one.
		const Json::Value * factor{nullptr}; ///< "Factor", when the file gives one: a node of the definition being read.
	};

	void
	ShaderResource::traceRayTracingRefusal (std::string_view key, const char * reason) const noexcept
	{
		TraceError{ClassId} << "The '" << key << "' of the '" << JKRayTracing << "' of the shader material '" << this->name() << "' is refused: " << reason << " !";
	}

	bool
	ShaderResource::parseRayTracingRole (RTTextureRole role, std::string_view key, const Json::Value & node, RayTracingRole & target) const noexcept
	{
		target = RayTracingRole{};

		if ( !node.isString() && !node.isObject() )
		{
			return this->parseRayTracingConstant(role, key, node, target);
		}

		RayTracingReference reference;

		if ( !this->parseRayTracingReference(key, node, reference) || !this->bindRayTracingSource(role, key, reference, target) )
		{
			return false;
		}

		return reference.factor == nullptr || this->bindRayTracingFactor(role, key, *reference.factor, target);
	}

	bool
	ShaderResource::parseRayTracingConstant (RTTextureRole role, std::string_view key, const Json::Value & node, RayTracingRole & target) const noexcept
	{
		/* A colour. */
		if ( node.isArray() )
		{
			if ( !isColorRole(role) || node.size() != 3 )
			{
				this->traceRayTracingRefusal(key, "a colour is three numbers, for 'Albedo' and 'Emissive' only");

				return false;
			}

			const auto red = FastJSON::asValue< float >(node[Json::ArrayIndex{0}]);
			const auto green = FastJSON::asValue< float >(node[Json::ArrayIndex{1}]);
			const auto blue = FastJSON::asValue< float >(node[Json::ArrayIndex{2}]);

			if ( !red.has_value() || !green.has_value() || !blue.has_value() || *red < 0.0F || *green < 0.0F || *blue < 0.0F )
			{
				this->traceRayTracingRefusal(key, "a colour is three numbers, none below 0");

				return false;
			}

			target.constant = {*red, *green, *blue, 1.0F};
			target.source = RayTracingRole::Source::Constant;

			return true;
		}

		/* A number. */
		const auto value = FastJSON::asValue< float >(node);

		if ( !isScalarRole(role) || !value.has_value() || *value < 0.0F || *value > 1.0F )
		{
			this->traceRayTracingRefusal(key, "a number from 0 to 1 is for 'Roughness', 'Metalness' and 'Opacity'; the others take a colour or the name of a parameter");

			return false;
		}

		target.constant = {*value, 0.0F, 0.0F, 1.0F};
		target.source = RayTracingRole::Source::Constant;

		return true;
	}

	bool
	ShaderResource::parseRayTracingReference (std::string_view key, const Json::Value & node, RayTracingReference & reference) const noexcept
	{
		/* The name of a parameter, alone. */
		if ( node.isString() )
		{
			reference.parameter = FastJSON::asValue< std::string >(node).value_or(std::string{});
		}
		/* An object which says how it is read. */
		else if ( node.isObject() )
		{
			for ( const auto & member : node.getMemberNames() )
			{
				if ( member != JKParameter && member != Component::Texture::JKSourceChannel && member != JKFactor )
				{
					this->traceRayTracingRefusal(key, "its object holds 'Parameter', and optionally 'SourceChannel' and 'Factor'");

					return false;
				}
			}

			reference.parameter = FastJSON::getValue< std::string >(node, JKParameter).value_or(std::string{});

			if ( node.isMember(Component::Texture::JKSourceChannel) )
			{
				const auto channel = FastJSON::getValue< uint32_t >(node, Component::Texture::JKSourceChannel);

				if ( !channel.has_value() || *channel > 3 )
				{
					this->traceRayTracingRefusal(key, "its 'SourceChannel' is 0 (red), 1 (green), 2 (blue) or 3 (alpha)");

					return false;
				}

				reference.sourceChannel = static_cast< uint8_t >(*channel);
			}

			if ( node.isMember(JKFactor) )
			{
				reference.factor = &node[JKFactor];
			}
		}

		if ( reference.parameter.empty() )
		{
			this->traceRayTracingRefusal(key, "it names no parameter");

			return false;
		}

		return true;
	}

	bool
	ShaderResource::bindRayTracingSource (RTTextureRole role, std::string_view key, const RayTracingReference & reference, RayTracingRole & target) const noexcept
	{
		const bool isScalar = isScalarRole(role);

		/* A value parameter: read at each export, so a live change follows. */
		if ( const auto * parameter = m_parameters.find(reference.parameter); parameter != nullptr )
		{
			const auto type = parameter->defaultValue.type();
			const bool fits = isScalar ?
				type == ShaderParameterType::Float :
				isColorRole(role) && ( type == ShaderParameterType::Color || type == ShaderParameterType::Vector3 || type == ShaderParameterType::Vector4 );

			if ( !fits )
			{
				this->traceRayTracingRefusal(key, "a value parameter is a 'Float' for 'Roughness', 'Metalness' and 'Opacity', a 'Color', 'Vector3' or 'Vector4' for 'Albedo' and 'Emissive'; 'Normal' takes a 'NormalMap'");

				return false;
			}

			if ( reference.sourceChannel.has_value() )
			{
				this->traceRayTracingRefusal(key, "a 'SourceChannel' goes with a texture");

				return false;
			}

			target.valueOffset = parameter->offset;
			target.valueWords = std::min(wordCount(type), 3U);
			target.source = RayTracingRole::Source::Parameter;

			return true;
		}

		/* One of the material's textures. */
		const auto textureIt = std::ranges::find(m_textures, reference.parameter, &TextureParameter::name);

		if ( textureIt == m_textures.end() )
		{
			this->traceRayTracingRefusal(key, "it names no parameter of the material");

			return false;
		}

		/* A ray reads a texture at the primary coordinates of the geometry, and only this requirement makes the engine refuse a
		 * geometry which has none (checkPrimaryTextureCoordinates(); owner, 2026-12-24). */
		if ( !this->needs(Requirement::UV) )
		{
			this->traceRayTracingRefusal(key, "it names a texture, which a ray reads at the primary coordinates of the geometry: the material must require 'UV'");

			return false;
		}

		if ( textureIt->isNormalMap != ( role == RTTextureRole::Normal ) )
		{
			this->traceRayTracingRefusal(key, "'Normal' takes a 'NormalMap' texture, and the other roles a 'Texture2D'");

			return false;
		}

		if ( reference.sourceChannel.has_value() && !isScalar )
		{
			this->traceRayTracingRefusal(key, "a 'SourceChannel' is for 'Roughness', 'Metalness' and 'Opacity'");

			return false;
		}

		target.texture = textureIt->resource;
		target.sourceChannel = reference.sourceChannel.value_or(0);
		target.source = RayTracingRole::Source::Texture;

		return true;
	}

	bool
	ShaderResource::bindRayTracingFactor (RTTextureRole role, std::string_view key, const Json::Value & factorNode, RayTracingRole & target) const noexcept
	{
		/* What multiplies the texel of a roughness or of a metalness, and the colour or the texel of an emission (in nits). */
		const bool takesFactor = role == RTTextureRole::Emission
			|| ( ( role == RTTextureRole::Roughness || role == RTTextureRole::Metalness ) && target.source == RayTracingRole::Source::Texture );

		if ( !takesFactor )
		{
			this->traceRayTracingRefusal(key, "a 'Factor' goes with 'Emissive', or with the texture of a 'Roughness' or of a 'Metalness'");

			return false;
		}

		if ( factorNode.isString() )
		{
			const auto factorName = FastJSON::asValue< std::string >(factorNode);
			const auto * parameter = factorName.has_value() ? m_parameters.find(*factorName) : nullptr;

			if ( parameter == nullptr || parameter->defaultValue.type() != ShaderParameterType::Float )
			{
				this->traceRayTracingRefusal(key, "its 'Factor' names no 'Float' parameter of the material");

				return false;
			}

			target.factorOffset = parameter->offset;

			return true;
		}

		const auto factor = FastJSON::asValue< float >(factorNode);

		if ( !factor.has_value() || *factor < 0.0F )
		{
			this->traceRayTracingRefusal(key, "its 'Factor' is a number, not below 0, or the name of a 'Float' parameter");

			return false;
		}

		/* The record holds the factor of the texel of a roughness or of a metalness, and the picture bounds the product, not
		 * the factor: above 1 the two would differ (owner, 2026-12-24). */
		if ( role != RTTextureRole::Emission && *factor > 1.0F )
		{
			this->traceRayTracingRefusal(key, "the 'Factor' of a 'Roughness' or of a 'Metalness' goes from 0 to 1");

			return false;
		}

		target.factor = *factor;

		return true;
	}

	size_t
	ShaderResource::memoryOccupied () const noexcept
	{
		return sizeof(*this) + m_parameters.memoryOccupied() + (m_textures.capacity() * sizeof(TextureParameter));
	}

	void
	ShaderResource::writeValue (const ShaderParameter & parameter, const ShaderValue & value) noexcept
	{
		/* NOTE: In range: the list places at most MaxWords words. */
		std::ranges::copy(value.words() | std::views::take(wordCount(value.type())), std::span{m_values}.subspan(parameter.offset).begin());
	}

	bool
	ShaderResource::setParameter (std::string_view name, ShaderValue value) noexcept
	{
		if ( !this->isLoaded() )
		{
			TraceWarning{ClassId} << "The shader material '" << this->name() << "' is not loaded, its parameter '" << name << "' cannot be changed !";

			return false;
		}

		const auto * parameter = m_parameters.find(name);

		if ( parameter == nullptr )
		{
			TraceWarning{ClassId} << "The shader material '" << this->name() << "' has no parameter '" << name << "' !";

			return false;
		}

		if ( const auto type = parameter->defaultValue.type(); value.type() != type || !value.isFinite() )
		{
			TraceWarning{ClassId} << "The parameter '" << name << "' of the shader material '" << this->name() << "' takes a finite " << to_cstring(type) << " !";

			return false;
		}

		value.clamp(parameter->minimum, parameter->maximum);

		{
			const MutexLock lock{m_valuesAccess};

			this->writeValue(*parameter, value);
		}

		if ( m_dirtyRegions.raiseAll() )
		{
			this->requestFlush();
		}

		return true;
	}

	std::optional< ShaderValue >
	ShaderResource::parameter (std::string_view name) const noexcept
	{
		if ( !this->isLoaded() )
		{
			return std::nullopt;
		}

		const auto * parameter = m_parameters.find(name);

		if ( parameter == nullptr )
		{
			return std::nullopt;
		}

		std::array< uint32_t, ShaderValue::MaxWords > words{};

		{
			const MutexLock lock{m_valuesAccess};

			std::ranges::copy(std::span{m_values}.subspan(parameter->offset, wordCount(parameter->defaultValue.type())), words.begin());
		}

		return ShaderValue{parameter->defaultValue.type(), words};
	}

	bool
	ShaderResource::samplesTexture (const TextureInterface * texture) const noexcept
	{
		return texture != nullptr && std::ranges::any_of(m_textures, [texture] (const auto & parameter) {
			return parameter.resource.get() == texture;
		});
	}

	uint32_t
	ShaderResource::blockWordCount () const noexcept
	{
		return std::max((m_parameters.wordCount() + 3U) / 4U * 4U, 4U);
	}

	bool
	ShaderResource::create (Renderer & renderer, const std::stop_token & stopToken) noexcept
	{
		m_renderer = &renderer;

		for ( const auto & texture : m_textures )
		{
			if ( !texture.resource->isCreated() && !texture.resource->createTexture(renderer, stopToken) )
			{
				TraceError{ClassId} << "Unable to create the texture '" << texture.name << "' of the shader material '" << this->name() << "' !";

				return false;
			}
		}

		const auto identifier = this->getSharedUniformBufferIdentifier();

		if ( !this->createElementInSharedBuffer(renderer, identifier) || !this->createDescriptorSetLayout(renderer.layoutManager(), identifier) )
		{
			TraceError{ClassId} << "Unable to create the uniform block or the descriptor set layout of the shader material '" << this->name() << "' !";

			return false;
		}

		if ( !this->createDescriptorSet(renderer, *m_sharedUniformBuffer->uniformBufferObject(m_sharedUBOIndex)) || !this->writeEveryRegion() )
		{
			TraceError{ClassId} << "Unable to create the descriptor sets or to upload the values of the shader material '" << this->name() << "' !";

			return false;
		}

		return this->createVersion(renderer);
	}

	bool
	ShaderResource::createVersion (Renderer & renderer) noexcept
	{
		/* The neutral material has no file. */
		if ( m_source == nullptr )
		{
			this->takeVersion(ShaderFile::Surface, nullptr);

			return true;
		}

		/* NOTE: Every version is taken BEFORE the first registration: from there, the render thread may give a new version of
		 * a file at any frame, and takeVersion() is not synchronized. */
		const auto surfaceRevision = this->takeFirstVersion(renderer, ShaderFile::Surface);

		if ( !surfaceRevision.has_value() )
		{
			return false;
		}

		std::optional< uint32_t > displaceRevision;

		if ( m_displaceSource != nullptr )
		{
			displaceRevision = this->takeFirstVersion(renderer, ShaderFile::Displace);

			if ( !displaceRevision.has_value() )
			{
				return false;
			}
		}

		const auto self = std::static_pointer_cast< ShaderResource >(this->shared_from_this());

		m_reloadRegistration = renderer.shaderMaterialReloader().add(self, m_source->source(), *surfaceRevision, ShaderFile::Surface);

		if ( displaceRevision.has_value() )
		{
			m_displaceReloadRegistration = renderer.shaderMaterialReloader().add(self, m_displaceSource->source(), *displaceRevision, ShaderFile::Displace);
		}

		return true;
	}

	std::optional< uint32_t >
	ShaderResource::takeFirstVersion (Renderer & renderer, ShaderFile file) noexcept
	{
		const bool isSurface = file == ShaderFile::Surface;
		const auto & source = (isSurface ? m_source : m_displaceSource)->source();

		if ( source == nullptr )
		{
			return std::nullopt;
		}

		/* NOTE: The number first: a version read in between is given again, never missed. */
		const auto revision = source->revision();
		const auto content = source->content();

		if ( content != nullptr && renderer.shaderManager().compiles(this->probeName(file), isSurface ? ShaderType::FragmentShader : ShaderType::VertexShader, this->probeGLSL(file, content.get())) )
		{
			this->takeVersion(file, content);
		}
		else
		{
			TraceError{ClassId} << "The GLSL file '" << (isSurface ? JKSource : JKDisplace) << "' of the shader material '" << this->name() << "' cannot be used: the material is drawn in magenta until the file is corrected !";

			(isSurface ? m_isSurfaceRefused : m_isDisplaceRefused) = true;

			this->takeVersion(file, nullptr);
		}

		return revision;
	}

	void
	ShaderResource::takeVersion (ShaderFile file, const std::shared_ptr< const ShaderSource::Content > & content) noexcept
	{
		const bool isSurface = file == ShaderFile::Surface;

		(isSurface ? m_sourceContent : m_displaceContent) = content;

		if ( content != nullptr )
		{
			(isSurface ? m_isSurfaceRefused : m_isDisplaceRefused) = false;
		}

		/* NOTE: The declarations hold the author's texts, the parameters, the textures and the inputs. The set is not part of
		 * the material: the key of the program tells it otherwise. */
		auto identity = this->declarationsGLSL(0, m_sourceContent.get());

		if ( this->displacesVertices() )
		{
			identity += this->displaceDeclarationsGLSL(0, m_displaceContent.get());
		}

		m_codegenIdentity = std::hash< std::string >{}(identity + (this->isDrawnAsError() ? "error" : "") + to_cstring(m_blendingMode));
	}

	void
	ShaderResource::destroy () noexcept
	{
		m_reloadRegistration.reset();
		m_displaceReloadRegistration.reset();

		/* First: no change registers the material any more. */
		m_dirtyRegions.disarm();

		m_sharedUBOSeat.reset();

		m_descriptorSets.clear();
		m_descriptorSetLayout.reset();
		m_sharedUniformBuffer.reset();
		m_sharedUBOIndex = 0;
		m_renderer = nullptr;
	}

	std::string
	ShaderResource::getSharedUniformBufferIdentifier () const noexcept
	{
		/* The size of the block and the count of textures: all the shared buffer and the layout depend on. */
		/* And the stages that read them: displace() runs in the vertex one. */
		return ClassId + std::to_string(this->blockWordCount()) + "Words" + std::to_string(m_textures.size()) + "Textures" + (this->displacesVertices() ? "Displaced" : "");
	}

	bool
	ShaderResource::createElementInSharedBuffer (Renderer & renderer, const std::string & identifier) noexcept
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
			Tracer::error(ClassId, "Unable to add the shader material to the shared uniform buffer !");

			return false;
		}

		return true;
	}

	bool
	ShaderResource::createDescriptorSetLayout (LayoutManager & layoutManager, const std::string & identifier) noexcept
	{
		m_descriptorSetLayout = layoutManager.getDescriptorSetLayout(identifier);

		if ( m_descriptorSetLayout != nullptr )
		{
			return true;
		}

		auto newLayout = layoutManager.prepareNewDescriptorSetLayout(identifier);
		newLayout->setIdentifier(ClassId, identifier, "DescriptorSetLayout");
		const VkShaderStageFlags stages = this->displacesVertices() ? VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_VERTEX_BIT : VK_SHADER_STAGE_FRAGMENT_BIT;

		newLayout->declareUniformBuffer(0, stages);

		for ( uint32_t binding = 1; binding <= m_textures.size(); ++binding )
		{
			newLayout->declareCombinedImageSampler(binding, stages);
		}

		if ( !layoutManager.createDescriptorSetLayout(newLayout) )
		{
			return false;
		}

		/* NOTE: Another thread may have registered the same layout first: hold the canonical one. */
		m_descriptorSetLayout = layoutManager.getDescriptorSetLayout(identifier);

		return m_descriptorSetLayout != nullptr;
	}

	bool
	ShaderResource::createDescriptorSet (Renderer & renderer, const UniformBufferObject & /*uniformBufferObject*/) noexcept
	{
		/* One descriptor set per frame in flight, each on its own region of the block (Interface::updateVideoMemory()). */
		const auto regionCount = m_sharedUniformBuffer->frameCount();

		if ( regionCount > m_descriptorSets.capacity() )
		{
			TraceError{ClassId} << "The shared uniform buffer has " << regionCount << " frame regions, beyond " << m_descriptorSets.capacity() << " for shader material '" << this->name() << "' !";

			return false;
		}

		m_descriptorSets.clear();

		for ( uint32_t region = 0; region < regionCount; ++region )
		{
			auto descriptorSet = std::make_unique< DescriptorSet >(renderer.descriptorPool(), m_descriptorSetLayout);
			descriptorSet->setIdentifier(ClassId, this->name(), "DescriptorSet");

			if ( !descriptorSet->create() )
			{
				TraceError{ClassId} << "Unable to create the descriptor set #" << region << " for shader material '" << this->name() << "' !";

				return false;
			}

			if ( !descriptorSet->writeUniformBuffer(0, m_sharedUniformBuffer->getDescriptorInfoForElement(m_sharedUBOIndex, region)) )
			{
				TraceError{ClassId} << "Unable to write the uniform buffer to the descriptor set #" << region << " of shader material '" << this->name() << "' !";

				return false;
			}

			uint32_t binding = 1;

			for ( const auto & texture : m_textures )
			{
				if ( !descriptorSet->writeCombinedImageSampler(binding++, *texture.resource) )
				{
					TraceError{ClassId} << "Unable to write the texture '" << texture.name << "' to the descriptor set #" << region << " of shader material '" << this->name() << "' !";

					return false;
				}
			}

			m_descriptorSets.emplace_back(std::move(descriptorSet));
		}

		return true;
	}

	bool
	ShaderResource::writeEveryRegion () noexcept
	{
		const Base::MutexLock lock{m_valuesAccess};

		/* Armed BEFORE the write, under the lock: a change written after this section raises every region and
		 * registers; a change written before it is in this write. */
		m_dirtyRegions.arm(m_sharedUniformBuffer->frameCount());

		for ( uint32_t region = 0; region < m_sharedUniformBuffer->frameCount(); ++region )
		{
			if ( !m_sharedUniformBuffer->writeElementData(m_sharedUBOIndex, region, m_values.data()) )
			{
				return false;
			}
		}

		return true;
	}

	bool
	ShaderResource::updateVideoMemory (uint32_t frameIndex) noexcept
	{
		bool success = true;

		/* Lowered BEFORE the properties are read: a change written during the copy raises the region again. */
		if ( m_dirtyRegions.lower(frameIndex) )
		{
			const Base::MutexLock lock{m_valuesAccess};

			success = m_sharedUniformBuffer != nullptr && m_sharedUniformBuffer->writeElementData(m_sharedUBOIndex, frameIndex, m_values.data());
		}

		/* The regions of the other frames in flight still hold the older copy: the next flushes rewrite them. */
		if ( m_dirtyRegions.needsAnotherFlush() )
		{
			this->requestFlush();
		}

		return success;
	}

	void
	ShaderResource::requestFlush () noexcept
	{
		if ( m_renderer != nullptr )
		{
			m_renderer->requestMaterialVideoMemoryUpdate(std::static_pointer_cast< Interface >(this->weak_from_this().lock()));
		}
	}

	uint32_t
	ShaderResource::UBOAlignment () const noexcept
	{
		return m_sharedUniformBuffer->blockAlignedSize();
	}

	uint32_t
	ShaderResource::UBOOffset () const noexcept
	{
		/* LOCAL offset within the element's bank (see StandardResource::UBOOffset()). */
		return static_cast< uint32_t >(m_sharedUniformBuffer->getByteOffsetForElement(m_sharedUBOIndex, 0));
	}

	void
	ShaderResource::enableBlending (BlendingMode /*mode*/) noexcept
	{
		TraceWarning{ClassId} << "The blending of the shader material '" << this->name() << "' is the '" << JKBlendingMode << "' of its definition, the request is ignored !";
	}

	std::string
	ShaderResource::fragmentColor () const noexcept
	{
		/* NOTE: Without a lighting, only this colour is drawn: the magenta is an emission. */
		return this->isDrawnAsError() ? SurfaceEmissive : SurfaceAlbedo;
	}

	Declaration::UniformBlock
	ShaderResource::getUniformBlock (uint32_t set, uint32_t binding) const noexcept
	{
		/* NOTE: For its size only: the GLSL of the block is written by declarationsGLSL(), with the author's names. */
		Declaration::UniformBlock block{set, binding, Declaration::MemoryLayout::Std140, UniformBlock::Type::ShaderMaterial, UniformBlock::Material};
		static_cast< void >(block.addArrayMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::EffectValues, this->blockWordCount() / 4U));

		return block;
	}

	bool
	ShaderResource::setupLightGenerator (LightGenerator & lightGenerator) const noexcept
	{
		if ( !this->isCreated() )
		{
			TraceError{ClassId} << "The shader material '" << this->name() << "' is not created ! It can't configure the light generator.";

			return false;
		}

		lightGenerator.declareSurfaceAlbedo(SurfaceAlbedo);
		lightGenerator.declareSurfaceRoughness(SurfaceRoughness);
		lightGenerator.declareSurfaceMetalness(SurfaceMetalness);

		if ( this->needs(Requirement::TangentSpace) )
		{
			lightGenerator.declareSurfaceNormal(SurfaceNormal);
		}

		lightGenerator.declareSurfaceReflection(EnvironmentReflection::SurfaceReflectionColor, "1.0");
		/* The one of glass and of most dielectrics (F0 = 0.04), as StandardResource. */
		lightGenerator.declareSurfaceMaterialIOR("1.5");
		lightGenerator.declareSurfaceIBLIntensity("1.0");
		lightGenerator.declareSurfaceAutoIllumination(SurfaceEmissive, SurfaceEmissiveAmount);
		lightGenerator.declareSurfaceAmbientOcclusion(SurfaceAmbientOcclusion, "1.0");
		/* No lobe the resolve does not model, but it lights opaque pixels: deferredLightingEligible() says the same. */
		if ( this->isFlagEnabled(BlendingEnabled) )
		{
			lightGenerator.declareSurfaceOpacity(SurfaceOpacity);
			lightGenerator.declareDeferredLightingCondition("false");
		}
		else
		{
			lightGenerator.declareDeferredLightingCondition("true");
		}

		return true;
	}

	bool
	ShaderResource::generateVertexShaderCode (Generator::Abstract & generator, AbstractVertexStage & vertexShader) const noexcept
	{
		if ( !this->isCreated() )
		{
			TraceError{ClassId} << "The shader material '" << this->name() << "' is not created ! It can't generate a vertex shader source code.";

			return false;
		}

		const auto * geometry = generator.getGeometryInterface();

		const auto refuse = [this, geometry] (const char * missing) {
			TraceError{ClassId} << "The geometry '" << geometry->name() << "' has no " << missing << ", which the shader material '" << this->name() << "' requires !";

			return false;
		};

		if ( !checkPrimaryTextureCoordinates(generator, vertexShader, *this, *geometry) || !checkSecondaryTextureCoordinates(generator, vertexShader, *this, *geometry) )
		{
			return false;
		}

		if ( this->needs(Requirement::TangentSpace) && !geometry->surfaceProvidesTangentSpace() )
		{
			return refuse("tangent space");
		}

		if ( !geometry->surfaceProvidesNormal() )
		{
			return refuse("normal");
		}

		if ( this->needs(Requirement::VertexColor) )
		{
			if ( !geometry->vertexColorEnabled() )
			{
				return refuse("vertex color");
			}

			if ( !vertexShader.requestSynthesizeInstruction(ShaderVariable::PrimaryVertexColor) )
			{
				return false;
			}
		}

		const auto isHighQuality = generator.highQualityEnabled();
		const auto positionScope = isHighQuality || this->needs(Requirement::WorldPosition) || this->needs(Requirement::ViewDirection) ? VariableScope::Both : VariableScope::Local;
		const auto normalScope = isHighQuality || this->needs(Requirement::WorldNormal) ? VariableScope::Both : VariableScope::Local;

		if ( !vertexShader.requestSynthesizeInstruction(ShaderVariable::PositionWorldSpace, positionScope) || !vertexShader.requestSynthesizeInstruction(ShaderVariable::NormalWorldSpace, normalScope) )
		{
			return false;
		}

		if ( isHighQuality && this->needs(Requirement::TangentSpace) && !vertexShader.requestSynthesizeInstruction(ShaderVariable::WorldTBNMatrix) )
		{
			return false;
		}

		if ( ( isHighQuality || this->needs(Requirement::ViewDirection) ) && !EnvironmentReflection::declareCameraPosition(generator, vertexShader) )
		{
			return false;
		}

		return isHighQuality || EnvironmentReflection::declareReflectionCoordinates(generator, vertexShader);
	}

	bool
	ShaderResource::generateVertexDisplacementCode (const Generator::Abstract & generator, AbstractVertexStage & vertexShader) const noexcept
	{
		if ( !this->displacesVertices() )
		{
			return true;
		}

		const auto * geometry = generator.getGeometryInterface();

		if ( geometry == nullptr )
		{
			TraceError{ClassId} << "No geometry to displace with the shader material '" << this->name() << "' !";

			return false;
		}

		/* NOTE: Checked here for every program: this runs before generateVertexShaderCode() in the scene pass, and a
		 * shadow map draws the same geometry without calling it. The stage reads the ATTRIBUTES of the vertex. */
		const std::initializer_list< std::pair< bool, const char * > > missing{
			{!geometry->surfaceProvidesNormal(), "normal"},
			{this->needs(Requirement::UV) && !geometry->primaryTextureCoordinatesEnabled(), "primary texture coordinates"},
			{this->needs(Requirement::VertexColor) && !geometry->vertexColorEnabled(), "vertex color"}
		};

		for ( const auto & [isMissing, what] : missing )
		{
			if ( isMissing )
			{
				TraceError{ClassId} << "The geometry '" << geometry->name() << "' has no " << what << ", which the displacement of the shader material '" << this->name() << "' requires !";

				return false;
			}
		}

		/* NOTE: The set of the material is not given to a mesh stage (createDescriptorSetLayout()): refused rather than
		 * read from a stage its layout does not name. */
		if ( generator.shaderProgram()->hasMeshShader() )
		{
			TraceError{ClassId} << "The geometry '" << geometry->name() << "' is drawn by a mesh shader: the displacement of the shader material '" << this->name() << "' is not supported there !";

			return false;
		}

		std::string time;
		std::string previousTime;

		if ( this->needs(Requirement::Time) )
		{
			if ( !generator.declareViewUniformBlock(vertexShader) )
			{
				TraceError{ClassId} << "Unable to give the time to the displacement of the shader material '" << this->name() << "' !";

				return false;
			}

			time = ViewUB(UniformBlock::Component::AnimationTime, false);
			previousTime = ViewUB(UniformBlock::Component::PreviousAnimationTime, false);
		}

		vertexShader.setSuppliedCode(this->displaceDeclarationsGLSL(generator.shaderProgram()->setIndex(SetType::PerModelLayer), m_displaceContent.get()));
		vertexShader.enableMaterialDisplacement(std::move(time), std::move(previousTime), this->needs(Requirement::UV), this->needs(Requirement::VertexColor));

		return true;
	}

	std::string
	ShaderResource::resourcesGLSL (uint32_t materialSet) const noexcept
	{
		std::string code;

		const auto declare = [&code, materialSet] (size_t binding, const char * layout, const std::string & declaration) {
			code += "layout(set = " + std::to_string(materialSet) + ", binding = " + std::to_string(binding) + layout + ") uniform " + declaration + "\n";
		};

		if ( const auto & members = m_parameters.membersGLSL(); !members.empty() )
		{
			/* NOTE: Without an instance name, the author reads 'uWetness'. */
			declare(0, ", std140", "EmMaterialParameters\n{\n" + members + "};\n");
		}

		for ( size_t binding = 1; const auto & texture : m_textures )
		{
			declare(binding++, "", "sampler2D u" + texture.name + ";");
		}

		code +=
			"\n"
			"/* The normal of a 'NormalMap' texture: it only stores X and Y. The strength scales them. */" "\n"
			"vec3 emNormalMap (sampler2D normalMap, vec2 uv, float strength)" "\n"
			"{" "\n"
			"\t" "vec2 xy = texture(normalMap, uv).rg * 2.0 - 1.0;" "\n"
			"\t" "return normalize(vec3(xy * strength, sqrt(max(1.0 - dot(xy, xy), 0.0))));" "\n"
			"}" "\n\n"
			"vec3 emNormalMap (sampler2D normalMap, vec2 uv)" "\n"
			"{" "\n"
			"\t" "return emNormalMap(normalMap, uv, 1.0);" "\n"
			"}" "\n\n";

		return code;
	}

	std::string
	ShaderResource::displaceDeclarationsGLSL (uint32_t materialSet, const ShaderSource::Content * content) const noexcept
	{
		auto code = this->resourcesGLSL(materialSet);

		code +=
			"\n" "struct DisplaceInput" "\n"
			"{" "\n"
			"\t" "vec3 position; /* Object space, after the skinning and the wind. */" "\n"
			"\t" "vec3 normal; /* Object space. */" "\n"
			"\t" "vec3 worldPosition; /* Of 'position', in metres: a phase read there is continuous between objects. */" "\n";

		if ( this->needs(Requirement::UV) )
		{
			code += "\t" "vec2 uv;" "\n";
		}

		if ( this->needs(Requirement::VertexColor) )
		{
			code += "\t" "vec4 vertexColor;" "\n";
		}

		if ( this->needs(Requirement::Time) )
		{
			code += "\t" "float time; /* The one of surface(). */" "\n";
		}

		code +=
			"};" "\n\n"
			"struct Displacement" "\n"
			"{" "\n"
			"\t" "vec3 position; /* Object space: where the vertex goes. */" "\n"
			"\t" "vec3 normal; /* Object space: left as it is, the lighting keeps the shape of the geometry. */" "\n"
			"};" "\n\n";

		code += content != nullptr ? std::string_view{content->code} : NeutralDisplace;

		/* What the stage calls (AbstractVertexStage::enableMaterialDisplacement()). */
		code += "\nvoid ";
		code += AbstractVertexStage::DisplaceFunction;
		code +=
			" (in vec3 position, in vec3 normal, in vec2 uv, in vec4 vertexColor, in mat4 modelMatrix, in float time, out vec3 displacedPosition, out vec3 displacedNormal)" "\n"
			"{" "\n"
			"\t" "DisplaceInput emInput;" "\n"
			"\t" "emInput.position = position;" "\n"
			"\t" "emInput.normal = normal;" "\n"
			"\t" "emInput.worldPosition = (modelMatrix * vec4(position, 1.0)).xyz;" "\n";

		if ( this->needs(Requirement::UV) )
		{
			code += "\t" "emInput.uv = uv;" "\n";
		}

		if ( this->needs(Requirement::VertexColor) )
		{
			code += "\t" "emInput.vertexColor = vertexColor;" "\n";
		}

		if ( this->needs(Requirement::Time) )
		{
			code += "\t" "emInput.time = time;" "\n";
		}

		code +=
			"\t" "Displacement emDisplacement = Displacement(position, normal);" "\n"
			"\t" "displace(emInput, emDisplacement);" "\n"
			"\t" "displacedPosition = emDisplacement.position;" "\n"
			"\t" "displacedNormal = emDisplacement.normal;" "\n"
			"}" "\n";

		return code;
	}

	std::string
	ShaderResource::declarationsGLSL (uint32_t materialSet, const ShaderSource::Content * content) const noexcept
	{
		auto code = this->resourcesGLSL(materialSet);

		code += "\nconst float EmDefaultReactive = ";
		code += DefaultReactive;
		code += ";\n";
		code += "\nstruct SurfaceInput\n{\n";

		const std::initializer_list< std::pair< Requirement, const char * > > inputs{
			{Requirement::UV, "vec2 uv;"},
			{Requirement::UV1, "vec2 uv1;"},
			{Requirement::WorldPosition, "vec3 worldPosition; /* In metres. */"},
			{Requirement::WorldNormal, "vec3 worldNormal; /* Of the geometry. */"},
			{Requirement::VertexColor, "vec4 vertexColor;"},
			{Requirement::ViewDirection, "vec3 viewDirection; /* From the surface to the eye, world space. */"},
			{Requirement::Time, "float time; /* In seconds, from 0 to 3600: it stands still during a pause. */"},
			{Requirement::PerceptualQualityFactor, "float perceptualQualityFactor; /* One for the image: 1 at rest, down to 0 while the picture turns fast. */"}
		};

		for ( const auto & [requirement, member] : inputs )
		{
			if ( this->needs(requirement) )
			{
				code += std::string{"\t"} + member + "\n";
			}
		}

		code +=
			"\t" "float emReserved; /* GLSL refuses an empty structure. */" "\n"
			"};" "\n\n"
			"struct Surface" "\n"
			"{" "\n"
			"\t" "vec3 albedo; /* Linear. */" "\n"
			"\t" "float opacity;" "\n"
			"\t" "vec3 normal; /* Tangent space, +Y up. */" "\n"
			"\t" "float roughness;" "\n"
			"\t" "float metalness;" "\n"
			"\t" "float ambientOcclusion;" "\n"
			"\t" "vec3 emissive; /* In nits. */" "\n"
			"\t" "float reactive; /* From 0 to 1: how much the anti-aliasing forgets its history. Read with \"Time\" only. */" "\n"
			"};" "\n\n";

		code += content != nullptr ? std::string_view{content->code} : NeutralSurface;

		return code;
	}

	std::string
	ShaderResource::probeGLSL (ShaderFile file, const ShaderSource::Content * content) const noexcept
	{
		/* NOTE: The headers are the ones of the generated programs, so the same syntax is accepted. */
		std::string code{"#version "};
		code += Generator::Abstract::DefaultGLSLVersion;
		code += ' ';
		code += Generator::Abstract::DefaultGLSLProfile;
		code += "\n#extension ";
		code += GLSL::Extension::NonUniformQualifier;
		code += " : ";
		code += GLSL::Extension::Require;
		code += "\n\n";

		const auto reserve = [&code] (std::string_view engineName) {
			code += "const float ";
			code += engineName;
			code += " = 0.0;\n";
		};

		std::ranges::for_each(EngineNames, reserve);

		if ( file == ShaderFile::Displace )
		{
			std::ranges::for_each(VertexEngineNames, reserve);

			code += this->displaceDeclarationsGLSL(0, content);
			code += "\nvoid main ()\n{\n\tvec3 emPosition;\n\tvec3 emNormal;\n\t";
			code += AbstractVertexStage::DisplaceFunction;
			code += "(vec3(0.0), vec3(0.0, 0.0, 1.0), vec2(0.0), vec4(1.0), mat4(1.0), 0.0, emPosition, emNormal);\n\tgl_Position = vec4(emPosition + emNormal, 1.0);\n}\n";

			return code;
		}

		code += "layout(location = 0) out vec4 emProbeColor;\n\n";
		code += this->declarationsGLSL(0, content);
		code += "\nvoid main ()\n{\n\tSurfaceInput emInput;\n\temInput.emReserved = 0.0;\n\t";
		code += SurfaceCall;
		code += "\n\temProbeColor = vec4(emSurface.albedo, emSurface.opacity);\n}\n";

		return code;
	}

	std::string
	ShaderResource::probeName (ShaderFile file) const noexcept
	{
		const bool isSurface = file == ShaderFile::Surface;

		std::string name{isSurface ? "MaterialSurface " : "MaterialDisplace "};

		if ( const auto & source = isSurface ? m_source : m_displaceSource; source != nullptr )
		{
			name += source->name();
		}

		return name;
	}

	bool
	ShaderResource::generateFragmentShaderCode (Generator::Abstract & generator, LightGenerator & /*lightGenerator*/, FragmentShader & fragmentShader) const noexcept
	{
		if ( !this->isCreated() )
		{
			TraceError{ClassId} << "The shader material '" << this->name() << "' is not created ! It can't generate a fragment shader source code.";

			return false;
		}

		fragmentShader.setSuppliedCode(this->declarationsGLSL(generator.shaderProgram()->setIndex(SetType::PerModelLayer), m_sourceContent.get()));

		if ( !this->writeSurfaceCall(generator, fragmentShader) )
		{
			return false;
		}

		if ( this->isDrawnAsError() )
		{
			if ( !generator.declareViewUniformBlock(fragmentShader) )
			{
				return false;
			}

			/* NOTE: Divided by the pre-exposure the program applies: as visible at night as in the sun. */
			Code{fragmentShader, Location::Top} <<
				"emSurface.albedo = vec3(0.0);" << Line::End <<
				"emSurface.roughness = 1.0;" << Line::End <<
				"emSurface.emissive = vec3(1.0, 0.0, 1.0) / max(" << ViewUB(UniformBlock::Component::PreExposure, false) << ", 1.0e-9);";
		}

		/* NOTE: The results are bounded: a negative albedo or a roughness beyond 1 would spread through the history and the
		 * bloom. */
		Code{fragmentShader, Location::Top} <<
			"const vec4 " << SurfaceAlbedo << " = vec4(max(emSurface.albedo, vec3(0.0)), 1.0);" << Line::End <<
			"const float " << SurfaceRoughness << " = clamp(emSurface.roughness, 0.0, 1.0);" << Line::End <<
			"const float " << SurfaceMetalness << " = clamp(emSurface.metalness, 0.0, 1.0);" << Line::End <<
			"const float " << SurfaceAmbientOcclusion << " = clamp(emSurface.ambientOcclusion, 0.0, 1.0);" << Line::End <<
			"const vec4 " << SurfaceEmissive << " = vec4(max(emSurface.emissive, vec3(0.0)), 1.0);" << Line::End <<
			/* The indirect lighting leaves an emissive pixel alone: 0 where nothing is emitted. */
			"const float " << SurfaceEmissiveAmount << " = dot(" << SurfaceEmissive << ".rgb, vec3(1.0)) > 0.0 ? 1.0 : 0.0;";

		if ( this->isFlagEnabled(BlendingEnabled) )
		{
			Code{fragmentShader, Location::Top} << "const float " << SurfaceOpacity << " = clamp(emSurface.opacity, 0.0, 1.0);";
		}

		if ( this->needs(Requirement::TangentSpace) )
		{
			Code{fragmentShader, Location::Top} << "const vec3 " << SurfaceNormal << " = dot(emSurface.normal, emSurface.normal) > 1.0e-12 ? emSurface.normal : vec3(0.0, 0.0, 1.0);";
		}

		const auto * const normalVariable = this->needs(Requirement::TangentSpace) ? SurfaceNormal : "";

		if ( generator.bindlessTexturesEnabled() )
		{
			return EnvironmentReflection::generateReflection(generator, fragmentShader, normalVariable, SurfaceRoughness);
		}

		/* No environment to read: the light generator still names the variables (setupLightGenerator()). */
		if ( generator.highQualityEnabled() )
		{
			EnvironmentReflection::declareFrame(fragmentShader, normalVariable);
		}

		Code{fragmentShader, Location::Top} << "const vec4 " << EnvironmentReflection::SurfaceReflectionColor << " = vec4(0.0);";

		return true;
	}

	bool
	ShaderResource::writeSurfaceCall (const Generator::Abstract & generator, FragmentShader & fragmentShader) const noexcept
	{
		Code{fragmentShader, Location::Top} << "SurfaceInput emInput;" << Line::End << "emInput.emReserved = 0.0;";

		if ( this->needs(Requirement::UV) )
		{
			Code{fragmentShader, Location::Top} << "emInput.uv = " << ShaderVariable::Primary2DTextureCoordinates << ";";
		}

		if ( this->needs(Requirement::UV1) )
		{
			Code{fragmentShader, Location::Top} << "emInput.uv1 = " << ShaderVariable::Secondary2DTextureCoordinates << ";";
		}

		if ( this->needs(Requirement::WorldPosition) )
		{
			Code{fragmentShader, Location::Top} << "emInput.worldPosition = " << ShaderVariable::PositionWorldSpace << ".xyz;";
		}

		if ( this->needs(Requirement::WorldNormal) )
		{
			Code{fragmentShader, Location::Top} << "emInput.worldNormal = normalize(" << ShaderVariable::NormalWorldSpace << ");";
		}

		if ( this->needs(Requirement::VertexColor) )
		{
			Code{fragmentShader, Location::Top} << "emInput.vertexColor = " << ShaderVariable::PrimaryVertexColor << ";";
		}

		/* NOTE: Never in a shadow map: a cutout cannot require it (parseAlphaThreshold()). */
		if ( this->needs(Requirement::ViewDirection) )
		{
			Code{fragmentShader, Location::Top} << "emInput.viewDirection = normalize(" << EnvironmentReflection::CameraWorldPosition << " - " << ShaderVariable::PositionWorldSpace << ".xyz);";
		}

		if ( this->needs(Requirement::Time) )
		{
			if ( !generator.declareViewUniformBlock(fragmentShader) )
			{
				TraceError{ClassId} << "Unable to give the time to the shader material '" << this->name() << "' !";

				return false;
			}

			Code{fragmentShader, Location::Top} << "emInput.time = " << ViewUB(UniformBlock::Component::AnimationTime, false) << ";";
		}

		if ( this->needs(Requirement::PerceptualQualityFactor) )
		{
			if ( !generator.declareViewUniformBlock(fragmentShader) )
			{
				TraceError{ClassId} << "Unable to give the perceptual quality factor to the shader material '" << this->name() << "' !";

				return false;
			}

			Code{fragmentShader, Location::Top} << "emInput.perceptualQualityFactor = " << ViewUB(UniformBlock::Component::PerceptualQualityFactor, false) << ";";
		}

		Code{fragmentShader, Location::Top} << SurfaceCall;

		if ( this->isFlagEnabled(AlphaTestEnabled) )
		{
			Code{fragmentShader, Location::Top} << CutoutTest;
		}

		return true;
	}

	std::string
	ShaderResource::reactiveMaskExpression () const noexcept
	{
		return this->needs(Requirement::Time) ? std::string{SurfaceReactive} : std::string{};
	}

	bool
	ShaderResource::generateShadowVertexCode (const Generator::Abstract & /*generator*/, AbstractVertexStage & vertexShader) const noexcept
	{
		/* NOTE: The tangent space is not among them: surface() gives its normal in it, the stage converts nothing for it. */
		const std::initializer_list< std::pair< Requirement, const char * > > variables{
			{Requirement::UV, ShaderVariable::Primary2DTextureCoordinates},
			{Requirement::UV1, ShaderVariable::Secondary2DTextureCoordinates},
			{Requirement::VertexColor, ShaderVariable::PrimaryVertexColor},
			{Requirement::WorldPosition, ShaderVariable::PositionWorldSpace},
			{Requirement::WorldNormal, ShaderVariable::NormalWorldSpace}
		};

		/* Nothing is drawn: surface() is not called (generateShadowAlphaTestCode()). */
		if ( this->castsNoShadow() )
		{
			return true;
		}

		for ( const auto & [requirement, variable] : variables )
		{
			if ( this->needs(requirement) && !vertexShader.requestSynthesizeInstruction(variable) )
			{
				TraceError{ClassId} << "Unable to give '" << variable << "' to the shadow of the shader material '" << this->name() << "' !";

				return false;
			}
		}

		return true;
	}

	bool
	ShaderResource::generateShadowAlphaTestCode (const Generator::Abstract & generator, FragmentShader & fragmentShader) const noexcept
	{
		/* A shadow map has no camera for a surface() that reads the view direction (owner, 2026-12-24). */
		if ( this->castsNoShadow() )
		{
			Code{fragmentShader, Location::Top} << "discard;";

			return true;
		}

		fragmentShader.setSuppliedCode(this->declarationsGLSL(generator.shaderProgram()->setIndex(SetType::PerModelLayer), m_sourceContent.get()));

		if ( !this->writeSurfaceCall(generator, fragmentShader) )
		{
			return false;
		}

		if ( this->isFlagEnabled(BlendingEnabled) )
		{
			Code{fragmentShader, Location::Top} << BlendedShadowTest;
		}

		return true;
	}

	void
	ShaderResource::exportRTMaterialData (GPURTMaterialData & outData) const noexcept
	{
		outData = GPURTMaterialData{};

		/* What a role is worth at the moment of the export. */
		struct RoleValue final
		{
			std::array< float, 3 > value{};
			float factor{1.0F};
		};

		/* One consistent copy of the values of the moment: this runs on the render thread, setParameter() on any. */
		std::array< RoleValue, RayTracingRoleCount > values{};
		const auto * thresholdParameter = this->isFlagEnabled(AlphaTestEnabled) ? m_parameters.find(JKAlphaThreshold) : nullptr;

		{
			const MutexLock lock{m_valuesAccess};

			const std::span words{m_values};

			std::ranges::transform(m_rayTracingRoles, values.begin(), [words] (const RayTracingRole & role) {
				RoleValue current;

				if ( role.source == RayTracingRole::Source::Parameter )
				{
					/* NOTE: In range: the place and the size of a parameter of the list, at most three words (bindRayTracingSource()). */
					std::ranges::transform(words.subspan(role.valueOffset, role.valueWords), current.value.begin(), [] (uint32_t word) {
						return std::bit_cast< float >(word);
					});
				}
				else
				{
					std::copy_n(role.constant.begin(), current.value.size(), current.value.begin());
				}

				current.factor = std::max(role.factorOffset.has_value() ? std::bit_cast< float >(words[*role.factorOffset]) : role.factor, 0.0F);

				return current;
			});

			if ( thresholdParameter != nullptr )
			{
				outData.flags |= GPURTMaterialData::IsAlphaTest;
				outData.alphaCutoff = std::bit_cast< float >(words[thresholdParameter->offset]);
			}
		}

		/* A ray cannot blend: it meets a blended surface where its opacity reaches RTBlendedCutoff. */
		if ( this->isFlagEnabled(BlendingEnabled) )
		{
			outData.flags |= GPURTMaterialData::IsBlended;
		}

		const auto isValue = [] (const RayTracingRole & role) {
			return role.source == RayTracingRole::Source::Constant || role.source == RayTracingRole::Source::Parameter;
		};

		/* NOTE: An albedo texture replaces this colour for a ray; the alpha is what cuts a cutout without any texture. */
		if ( isValue(m_rayTracingRoles[AlbedoRole]) )
		{
			std::ranges::transform(values[AlbedoRole].value, outData.albedo.begin(), [] (float component) {
				return std::max(component, 0.0F);
			});
		}

		if ( isValue(m_rayTracingRoles[OpacityRole]) )
		{
			outData.albedo[3] = std::clamp(values[OpacityRole].value[0], 0.0F, 1.0F);
		}

		/* A value, or the factor of the texel (GPURTMaterialData: 'factor * texel'). A number above 1 is refused at the load
		 * (bindRayTracingFactor()); a Float parameter raised above 1 live counts as 1. */
		const auto scalar = [&isValue] (const RayTracingRole & declared, const RoleValue & current, float fallback) {
			if ( isValue(declared) )
			{
				return std::clamp(current.value[0], 0.0F, 1.0F);
			}

			return declared.source == RayTracingRole::Source::Texture ? std::min(current.factor, 1.0F) : fallback;
		};

		outData.roughness = scalar(m_rayTracingRoles[RoughnessRole], values[RoughnessRole], outData.roughness);
		outData.metalness = scalar(m_rayTracingRoles[MetalnessRole], values[MetalnessRole], outData.metalness);

		/* The emission, in nits: the colour times the factor, times the texel when a texture is named. */
		if ( const auto & emission = m_rayTracingRoles[EmissionRole]; emission.source != RayTracingRole::Source::None )
		{
			const auto strength = values[EmissionRole].factor;
			const auto & color = values[EmissionRole].value;
			const bool textured = emission.source == RayTracingRole::Source::Texture;

			outData.emissionColor = textured ?
				std::array< float, 4 >{1.0F, 1.0F, 1.0F, 1.0F} :
				std::array< float, 4 >{std::max(color[0], 0.0F), std::max(color[1], 0.0F), std::max(color[2], 0.0F), 1.0F};
			outData.emissiveStrength = strength;

			if ( strength > 0.0F && ( textured || outData.emissionColor[0] + outData.emissionColor[1] + outData.emissionColor[2] > 0.0F ) )
			{
				outData.flags |= GPURTMaterialData::IsEmissive;
			}
		}
	}

	void
	ShaderResource::collectRTTextures (std::vector< RTTextureSlot > & outSlots) const noexcept
	{
		/* NOTE: m_rayTracingRoles is in the order of RTTextureRole. */
		uint8_t index = 0;

		for ( const auto & role : m_rayTracingRoles )
		{
			if ( role.source == RayTracingRole::Source::Texture && role.texture != nullptr )
			{
				outSlots.push_back({.role = static_cast< RTTextureRole >(index), .channel = static_cast< PixelFactory::Channel >(role.sourceChannel), .texture = role.texture});
			}

			++index;
		}
	}
}
