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
#include <filesystem>
#include <initializer_list>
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
#include "Graphics/Material/DirtyFrameRegions.hpp"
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

		/* The types of parameter that are textures. */
		constexpr std::string_view Texture2DType{"Texture2D"};
		constexpr std::string_view NormalMapType{"NormalMap"};

		/* The call of surface(), and what it finds in 's'. */
		constexpr auto SurfaceCall{"Surface emSurface = Surface(vec3(0.5), 1.0, vec3(0.0, 0.0, 1.0), 0.5, 0.0, 1.0, vec3(0.0)); surface(emInput, emSurface);"};

		/* What the engine declares beside the author's text in one program or another, and that no prefix of the engine marks:
		 * the probe refuses an author's declaration of the same name, as the program that has it would. */
		constexpr auto EngineNames = std::to_array< std::string_view >({
			UniformBlock::Type::View, UniformBlock::Type::CubemapView, UniformBlock::Type::CSMView,
			UniformBlock::Type::DirectionalLight, UniformBlock::Type::DirectionalLightCSM, UniformBlock::Type::PointLight,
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
		Json::Value current{data};

		for ( size_t depth = 0; depth <= MaxParents; ++depth )
		{
			if ( physicalMaterial.isNull() && current.isMember(Physics::PhysicalMaterial::JKPhysicalMaterial) )
			{
				physicalMaterial = current[Physics::PhysicalMaterial::JKPhysicalMaterial];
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

				return current;
			}

			if ( current.isMember(JKSource) || current.isMember(JKRequires) )
			{
				return refuse("a material with a 'Parent' has neither 'Source' nor 'Requires'");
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
			constexpr std::array< std::string_view, 4 > Keys{JKSource, JKRequires, JKParameters, Physics::PhysicalMaterial::JKPhysicalMaterial};

			if ( std::ranges::find(Keys, key) == Keys.cend() )
			{
				TraceWarning{ClassId} << "The key '" << key << "' of the shader material '" << this->name() << "' is unknown, ignored !";
			}
		}

		if ( !this->parseRequirements(data) || !this->parseParameters(data) )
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

		return this->addDependency(m_source);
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

		constexpr std::array< std::pair< std::string_view, Requirement >, 7 > Requirements{{
			{"UV", Requirement::UV},
			{"UV1", Requirement::UV1},
			{"TangentSpace", Requirement::TangentSpace},
			{"WorldPosition", Requirement::WorldPosition},
			{"WorldNormal", Requirement::WorldNormal},
			{"VertexColor", Requirement::VertexColor},
			{"ViewDirection", Requirement::ViewDirection}
		}};

		/* NOTE: Through a span: the iterator of an array is a pointer or a class, depending on the standard library. */
		const std::span known{Requirements};

		for ( const auto & node : list )
		{
			const auto name = FastJSON::asValue< std::string >(node).value_or("?");
			const auto requirementIt = std::ranges::find(known, name, &std::pair< std::string_view, Requirement >::first);

			if ( requirementIt == known.end() )
			{
				TraceError{ClassId} << "The shader material '" << this->name() << "' requires '" << name << "', which is not UV, UV1, TangentSpace, WorldPosition, WorldNormal, VertexColor or ViewDirection !";

				return false;
			}

			m_requirements |= static_cast< uint8_t >(requirementIt->second);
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

		m_textures.emplace_back(name, std::move(resource));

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
			this->takeVersion(nullptr);

			return true;
		}

		const auto & source = m_source->source();

		if ( source == nullptr )
		{
			return false;
		}

		/* NOTE: The number first: a version read in between is given again, never missed. */
		const auto revision = source->revision();
		const auto content = source->content();

		if ( content != nullptr && renderer.shaderManager().compiles(this->probeName(), ShaderType::FragmentShader, this->probeGLSL(content.get())) )
		{
			this->takeVersion(content);
		}
		else
		{
			TraceError{ClassId} << "The GLSL file of the shader material '" << this->name() << "' cannot be used: the material is drawn in magenta until the file is corrected !";

			m_isDrawnAsError = true;

			this->takeVersion(nullptr);
		}

		m_reloadRegistration = renderer.shaderMaterialReloader().add(std::static_pointer_cast< ShaderResource >(this->shared_from_this()), source, revision);

		return true;
	}

	void
	ShaderResource::takeVersion (const std::shared_ptr< const ShaderSource::Content > & content) noexcept
	{
		m_sourceContent = content;

		if ( content != nullptr )
		{
			m_isDrawnAsError = false;
		}

		/* NOTE: The declarations hold the author's text, the parameters, the textures and the inputs. The set is not part of
		 * the material: the key of the program tells it otherwise. */
		m_codegenIdentity = std::hash< std::string >{}(this->declarationsGLSL(0, content.get()) + (m_isDrawnAsError ? "error" : ""));
	}

	void
	ShaderResource::destroy () noexcept
	{
		m_reloadRegistration.reset();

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
		return ClassId + std::to_string(this->blockWordCount()) + "Words" + std::to_string(m_textures.size()) + "Textures";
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
		newLayout->declareUniformBuffer(0, VK_SHADER_STAGE_FRAGMENT_BIT);

		for ( uint32_t binding = 1; binding <= m_textures.size(); ++binding )
		{
			newLayout->declareCombinedImageSampler(binding, VK_SHADER_STAGE_FRAGMENT_BIT);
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
		TraceWarning{ClassId} << "The shader material '" << this->name() << "' is opaque, the blending is ignored !";
	}

	std::string
	ShaderResource::fragmentColor () const noexcept
	{
		/* NOTE: Without a lighting, only this colour is drawn: the magenta is an emission. */
		return m_isDrawnAsError ? SurfaceEmissive : SurfaceAlbedo;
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
		/* Opaque, and no lobe the resolve does not model: deferredLightingEligible() says the same. */
		lightGenerator.declareDeferredLightingCondition("true");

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

	std::string
	ShaderResource::declarationsGLSL (uint32_t materialSet, const ShaderSource::Content * content) const noexcept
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

		code += "\nstruct SurfaceInput\n{\n";

		const std::initializer_list< std::pair< Requirement, const char * > > inputs{
			{Requirement::UV, "vec2 uv;"},
			{Requirement::UV1, "vec2 uv1;"},
			{Requirement::WorldPosition, "vec3 worldPosition; /* In metres. */"},
			{Requirement::WorldNormal, "vec3 worldNormal; /* Of the geometry. */"},
			{Requirement::VertexColor, "vec4 vertexColor;"},
			{Requirement::ViewDirection, "vec3 viewDirection; /* From the surface to the eye, world space. */"}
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
			"};" "\n\n"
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

		code += content != nullptr ? std::string_view{content->code} : NeutralSurface;

		return code;
	}

	std::string
	ShaderResource::probeGLSL (const ShaderSource::Content * content) const noexcept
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
		code += "\n\nlayout(location = 0) out vec4 emProbeColor;\n\n";

		for ( const auto engineName : EngineNames )
		{
			code += "const float ";
			code += engineName;
			code += " = 0.0;\n";
		}

		code += this->declarationsGLSL(0, content);
		code += "\nvoid main ()\n{\n\tSurfaceInput emInput;\n\temInput.emReserved = 0.0;\n\t";
		code += SurfaceCall;
		code += "\n\temProbeColor = vec4(emSurface.albedo, emSurface.opacity);\n}\n";

		return code;
	}

	std::string
	ShaderResource::probeName () const noexcept
	{
		std::string name{"MaterialSurface "};

		if ( m_source != nullptr )
		{
			name += m_source->name();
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

		if ( this->needs(Requirement::ViewDirection) )
		{
			Code{fragmentShader, Location::Top} << "emInput.viewDirection = normalize(" << EnvironmentReflection::CameraWorldPosition << " - " << ShaderVariable::PositionWorldSpace << ".xyz);";
		}

		Code{fragmentShader, Location::Top} << SurfaceCall;

		if ( m_isDrawnAsError )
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
}
