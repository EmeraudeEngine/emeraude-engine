/*
 * src/Graphics/ShaderEffectResource.cpp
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

#include "ShaderEffectResource.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "FastJSON.hpp"
#include "Graphics/ShaderEffectParameter.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/Color.hpp"
#include "Resources/Container.hpp"
#include "Saphir/ShaderSourceResource.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics
{
	using namespace Base;

	namespace
	{
		/**
		 * @brief Returns whether a name can be a parameter's: PascalCase, letters and digits only.
		 * @note The GLSL reads it with a 'u' before: 'int' would give 'uint', 'vec2' 'uvec2', both reserved. The upper case
		 * first letter excludes them all.
		 */
		[[nodiscard]]
		bool
		isValidParameterName (const std::string & name) noexcept
		{
			const auto isUpper = [] (char character) {
				return character >= 'A' && character <= 'Z';
			};

			return !name.empty() && name.size() <= ShaderEffectResource::MaxNameLength && isUpper(name.front()) && std::ranges::all_of(name, [isUpper] (char character) {
				return isUpper(character) || ( character >= 'a' && character <= 'z' ) || ( character >= '0' && character <= '9' );
			});
		}

		/** @brief Reads an array of exactly count_v finite floats. */
		template< size_t count_v >
		[[nodiscard]]
		std::optional< std::array< float, count_v > >
		readFloats (const Json::Value & node) noexcept
		{
			if ( !node.isArray() || node.size() != count_v )
			{
				return std::nullopt;
			}

			std::array< float, count_v > values{};
			Json::ArrayIndex index = 0;

			for ( auto & value : values )
			{
				const auto read = FastJSON::asValue< float >(node[index++]);

				if ( !read.has_value() )
				{
					return std::nullopt;
				}

				value = *read;
			}

			return values;
		}

		/** @brief Reads the value of a parameter of a given type. */
		[[nodiscard]]
		std::optional< ShaderEffectValue >
		readValue (const Json::Value & node, ShaderEffectParameterType type) noexcept
		{
			switch ( type )
			{
				case ShaderEffectParameterType::Float :
					if ( const auto value = FastJSON::asValue< float >(node) )
					{
						return ShaderEffectValue{*value};
					}

					break;

				case ShaderEffectParameterType::Integer :
					/* NOTE: A fractional number is refused, asValue() would truncate it. */
					if ( const auto value = FastJSON::asValue< int32_t >(node); value.has_value() && node.isIntegral() )
					{
						return ShaderEffectValue{*value};
					}

					break;

				case ShaderEffectParameterType::Boolean :
					if ( const auto value = FastJSON::asValue< bool >(node) )
					{
						return ShaderEffectValue{*value};
					}

					break;

				case ShaderEffectParameterType::Vector2 :
					if ( const auto values = readFloats< 2 >(node) )
					{
						return ShaderEffectValue{Math::Vector< 2, float >{std::get< 0 >(*values), std::get< 1 >(*values)}};
					}

					break;

				case ShaderEffectParameterType::Vector3 :
					if ( const auto values = readFloats< 3 >(node) )
					{
						return ShaderEffectValue{Math::Vector< 3, float >{std::get< 0 >(*values), std::get< 1 >(*values), std::get< 2 >(*values)}};
					}

					break;

				case ShaderEffectParameterType::Vector4 :
					if ( const auto values = readFloats< 4 >(node) )
					{
						return ShaderEffectValue{Math::Vector< 4, float >{std::get< 0 >(*values), std::get< 1 >(*values), std::get< 2 >(*values), std::get< 3 >(*values)}};
					}

					break;

				case ShaderEffectParameterType::Color :
					if ( const auto values = readFloats< 4 >(node) )
					{
						return ShaderEffectValue{PixelFactory::Color< float >{std::get< 0 >(*values), std::get< 1 >(*values), std::get< 2 >(*values), std::get< 3 >(*values)}};
					}

					break;
			}

			return std::nullopt;
		}

		/** @brief Returns the std140 alignment of a type, in 32-bit words. */
		[[nodiscard]]
		uint32_t
		wordAlignment (ShaderEffectParameterType type) noexcept
		{
			const auto count = wordCount(type);

			return count == 3 ? 4 : count;
		}
	}

	ShaderEffectResource::ShaderEffectResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags) noexcept
		: ResourceTrait{serviceProvider, name, resourceFlags}
	{

	}

	ShaderEffectResource::~ShaderEffectResource () = default;

	bool
	ShaderEffectResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		return this->setLoadSuccess(true);
	}

	bool
	ShaderEffectResource::load (const Json::Value & data) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( !data.isObject() )
		{
			TraceError{ClassId} << "The shader effect '" << this->name() << "' is not a JSON object !";

			return this->setLoadSuccess(false);
		}

		const auto sourceName = FastJSON::getValue< std::string >(data, JKSource);

		if ( !sourceName.has_value() || sourceName->empty() )
		{
			TraceError{ClassId} << "The shader effect '" << this->name() << "' has no '" << JKSource << "', the name of its GLSL file !";

			return this->setLoadSuccess(false);
		}

		if ( !this->parseRequirements(data) || !this->parseParameters(data) )
		{
			return this->setLoadSuccess(false);
		}

		auto * sources = this->serviceProvider().container< Saphir::ShaderSourceResource >();

		/* NOTE: An unknown name would give the neutral source, without a word about this effect. */
		if ( sources == nullptr || !sources->isResourceExists(*sourceName) )
		{
			TraceError{ClassId} << "The shader effect '" << this->name() << "' asks for the shader source '" << *sourceName << "', which does not exist !";

			return this->setLoadSuccess(false);
		}

		m_source = sources->getResource(*sourceName);

		return this->setLoadSuccess(this->addDependency(m_source));
	}

	bool
	ShaderEffectResource::parseRequirements (const Json::Value & data) noexcept
	{
		if ( !data.isMember(JKRequires) )
		{
			return true;
		}

		const auto & list = data[JKRequires];

		if ( !list.isArray() )
		{
			TraceError{ClassId} << "The '" << JKRequires << "' of the shader effect '" << this->name() << "' is not an array !";

			return false;
		}

		return std::ranges::all_of(list, [this] (const Json::Value & node) {
			const auto requirement = FastJSON::asValue< std::string >(node);

			if ( requirement == RequireDepth )
			{
				m_requiresDepth = true;
			}
			else if ( requirement == RequireNormals )
			{
				m_requiresNormals = true;
			}
			else
			{
				TraceError{ClassId} << "The shader effect '" << this->name() << "' requires '" << requirement.value_or("?") << "': only '" << RequireDepth << "' and '" << RequireNormals << "' exist !";

				return false;
			}

			return true;
		});
	}

	bool
	ShaderEffectResource::parseParameters (const Json::Value & data) noexcept
	{
		if ( !data.isMember(JKParameters) )
		{
			return true;
		}

		const auto & list = data[JKParameters];

		if ( !list.isObject() || list.size() > MaxParameters )
		{
			TraceError{ClassId} << "The '" << JKParameters << "' of the shader effect '" << this->name() << "' must be an object of at most " << MaxParameters << " parameters !";

			return false;
		}

		m_parameters.reserve(list.size());

		uint32_t offset = 0;

		/* NOTE: jsoncpp sorts the names: the same file always gives the same block. */
		for ( const auto & name : list.getMemberNames() )
		{
			ShaderEffectParameter parameter;

			if ( !this->parseParameter(name, list[name], parameter) )
			{
				return false;
			}

			const auto type = parameter.defaultValue.type();
			const auto alignment = wordAlignment(type);

			offset = (offset + alignment - 1) / alignment * alignment;
			parameter.offset = offset;
			offset += wordCount(type);

			m_parametersGLSL += '\t';
			m_parametersGLSL += to_GLSLType(type);
			m_parametersGLSL += " u";
			m_parametersGLSL += name;
			m_parametersGLSL += ";\n";

			m_parameters.emplace_back(std::move(parameter));
		}

		return true;
	}

	bool
	ShaderEffectResource::parseParameter (const std::string & name, const Json::Value & node, ShaderEffectParameter & parameter) const noexcept
	{
		const auto refuse = [this, &name] (const char * reason) {
			TraceError{ClassId} << "The parameter '" << name << "' of the shader effect '" << this->name() << "' is refused: " << reason << " !";

			return false;
		};

		if ( !isValidParameterName(name) )
		{
			return refuse("a name begins with an upper case letter, followed by letters and digits");
		}

		if ( !node.isObject() )
		{
			return refuse("it is not an object");
		}

		const auto typeName = FastJSON::getValue< std::string >(node, JKType);
		const auto type = typeName.has_value() ? to_ShaderEffectParameterType(*typeName) : std::nullopt;

		if ( !type.has_value() )
		{
			return refuse("its type is not Float, Integer, Boolean, Vector2, Vector3, Vector4 or Color");
		}

		const auto value = node.isMember(JKValue) ? readValue(node[JKValue], *type) : std::nullopt;

		if ( !value.has_value() )
		{
			return refuse("its default value is missing or is not of its type");
		}

		parameter.name = name;
		parameter.defaultValue = *value;

		for ( const auto & [key, limit] : {std::pair{JKMin, &parameter.minimum}, std::pair{JKMax, &parameter.maximum}} )
		{
			if ( !node.isMember(key) )
			{
				continue;
			}

			*limit = FastJSON::asValue< float >(node[key]);

			if ( !limit->has_value() || *type == ShaderEffectParameterType::Boolean )
			{
				return refuse("a limit is a number, and a boolean has none");
			}

			/* NOTE: A float holds these two exactly; 2^31 is the first one out. */
			constexpr auto IntegerLimit{-static_cast< float >(std::numeric_limits< int32_t >::min())};

			if ( *type == ShaderEffectParameterType::Integer && ( std::trunc(**limit) != **limit || **limit < -IntegerLimit || **limit >= IntegerLimit ) )
			{
				return refuse("the limit of an integer is an integer");
			}
		}

		if ( parameter.minimum.has_value() && parameter.maximum.has_value() && *parameter.minimum > *parameter.maximum )
		{
			return refuse("its minimum is above its maximum");
		}

		auto limited = parameter.defaultValue;

		if ( limited.clamp(parameter.minimum, parameter.maximum) )
		{
			return refuse("its default value is out of its limits");
		}

		return true;
	}

	size_t
	ShaderEffectResource::memoryOccupied () const noexcept
	{
		return sizeof(*this) + m_parametersGLSL.capacity() + (m_parameters.capacity() * sizeof(ShaderEffectParameter));
	}

	bool
	ShaderEffectResource::onDependenciesLoaded (const std::stop_token & /*stopToken*/) noexcept
	{
		return true;
	}

	std::shared_ptr< const ShaderEffectResource::Content >
	ShaderEffectResource::runningSource () const noexcept
	{
		const MutexLock lock{m_buildAccess};

		return m_runningSource;
	}

	std::shared_ptr< const ShaderEffectResource::Content >
	ShaderEffectResource::claimBuild () noexcept
	{
		const auto & source = m_source != nullptr ? m_source->source() : nullptr;
		auto content = source != nullptr ? source->content() : nullptr;

		if ( content == nullptr )
		{
			return nullptr;
		}

		const MutexLock lock{m_buildAccess};

		if ( m_building || content == m_runningSource || content == m_refusedSource )
		{
			return nullptr;
		}

		m_building = true;

		return content;
	}

	void
	ShaderEffectResource::finishBuild (const std::shared_ptr< const Content > & content, BuildResult result) noexcept
	{
		const MutexLock lock{m_buildAccess};

		m_building = false;

		switch ( result )
		{
			case BuildResult::Compiled :
				m_runningSource = content;
				m_refusedSource.reset();
				break;

			case BuildResult::Refused :
				m_refusedSource = content;
				break;

			case BuildResult::Abandoned :
				break;
		}
	}
}
