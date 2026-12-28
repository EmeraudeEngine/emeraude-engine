/*
 * src/Graphics/Material/PathResource.cpp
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

#include "PathResource.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "FastJSON.hpp"
#include "Graphics/Material/Abstract.hpp"
#include "Graphics/Material/Interface.hpp"
#include "Saphir/AbstractVertexStage.hpp"
#include "Saphir/Code.hpp"
#include "Saphir/Declaration/Types.hpp"
#include "Saphir/Declaration/UniformBlock.hpp"
#include "Saphir/FragmentShader.hpp"
#include "Saphir/Generator/Abstract.hpp"
#include "Saphir/Keys.hpp"
#include "Saphir/PathGLSL.hpp"
#include "Saphir/Program.hpp"
#include "Saphir/SetIndexes.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"

namespace EmEn::Graphics::Material
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Base::PixelFactory;
	using namespace Saphir;
	using namespace Saphir::Keys;
	using namespace Vulkan;

	PathResource::PathResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags) noexcept
		: Abstract{serviceProvider, name, resourceFlags}
	{
		/* A path emits its colour: nothing lights it. */
		this->enableFlag(UnlitEnabled);

		this->updateRadiance();
	}

	bool
	PathResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		/* The defaults: a white 10 cm line at 250 nits, mitered. */
		return this->setLoadSuccess(true);
	}

	bool
	PathResource::load (const Json::Value & data) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( const auto color = FastJSON::getValue< Color< float > >(data, JKColor) )
		{
			this->setColor(color.value());
		}

		this->setLuminance(FastJSON::getValue< float >(data, JKLuminance).value_or(DefaultLuminance));
		this->setWidth(FastJSON::getValue< float >(data, JKHalfWidth).value_or(DefaultHalfWidth), FastJSON::getValue< bool >(data, JKWidthInPixels).value_or(false));
		this->setJoins(FastJSON::getValue< bool >(data, JKRoundJoins).value_or(false), FastJSON::getValue< float >(data, JKMiterLimit).value_or(DefaultMiterLimit));

		return this->setLoadSuccess(true);
	}

	bool
	PathResource::declareDescriptorSetLayout (DescriptorSetLayout & layout, VkShaderStageFlags /*meshStages*/) const noexcept
	{
		/* The vertex stage reads the style (the ribbon), the fragment stage the radiance and the style (round caps). */
		return layout.declareUniformBuffer(BlockBinding, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT);
	}

	Declaration::UniformBlock
	PathResource::getUniformBlock (uint32_t set, uint32_t binding) const noexcept
	{
		Declaration::UniformBlock block{set, binding, Declaration::MemoryLayout::Std140, UniformBlock::Type::PathMaterial, UniformBlock::Material};
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::PathRadiance);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::PathStyle);
		block.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::PathPlacement);

		return block;
	}

	bool
	PathResource::prepareVertexStage (Generator::Abstract & /*generator*/, AbstractVertexStage & vertexShader) const noexcept
	{
		vertexShader.enablePathRibbon(MaterialUB(UniformBlock::Component::PathStyle), MaterialUB(UniformBlock::Component::PathPlacement));

		return true;
	}

	bool
	PathResource::generateVertexShaderCode (Generator::Abstract & generator, AbstractVertexStage & vertexShader) const noexcept
	{
		if ( !this->isCreated() )
		{
			TraceError{ClassId} << "The path material '" << this->name() << "' is not created ! It can't generate a vertex shader source code.";

			return false;
		}

		/* The ribbon reads the style (AbstractVertexStage::preparePathRibbon()). */
		const uint32_t materialSet = generator.shaderProgram()->setIndex(SetType::PerModelLayer);

		if ( !vertexShader.declare(this->getUniformBlock(materialSet, 0)) )
		{
			TraceError{ClassId} << "Unable to declare the material uniform block in the vertex stage of the path '" << this->name() << "' !";

			return false;
		}

		return true;
	}

	bool
	PathResource::generateFragmentShaderCode (Generator::Abstract & generator, LightGenerator & /*lightGenerator*/, FragmentShader & fragmentShader) const noexcept
	{
		if ( !this->isCreated() )
		{
			TraceError{ClassId} << "The path material '" << this->name() << "' is not created ! It can't generate a fragment shader source code.";

			return false;
		}

		if ( !generator.declareMaterialUniformBlock(*this, fragmentShader, 0) )
		{
			return false;
		}

		const auto style = MaterialUB(UniformBlock::Component::PathStyle);

		/* Round joins and caps: the capsule around the segment — the distance to the segment beyond the half width is
		 * discarded (the quad was extended by the half width at both ends). */
		Code{fragmentShader, Location::Top} << PathGLSL::roundDiscard(ShaderVariable::PathCoordinates, style);

		return true;
	}

	bool
	PathResource::generateShadowVertexCode (const Generator::Abstract & generator, AbstractVertexStage & vertexShader) const noexcept
	{
		/* The same ribbon as the scene pass (the generator switched the stage to the instance-transforms path and
		 * declared the view block, Generator::ShadowCasting::isPulledVertexGeometry()). */
		vertexShader.enablePathRibbon(MaterialUB(UniformBlock::Component::PathStyle), MaterialUB(UniformBlock::Component::PathPlacement));

		if ( !vertexShader.declare(this->getUniformBlock(generator.shaderProgram()->setIndex(SetType::PerModelLayer), 0)) )
		{
			TraceError{ClassId} << "Unable to declare the material uniform block in the depth-only vertex stage of the path '" << this->name() << "' !";

			return false;
		}

		return true;
	}

	bool
	PathResource::generateShadowAlphaTestCode (const Generator::Abstract & generator, FragmentShader & fragmentShader) const noexcept
	{
		if ( !fragmentShader.declare(this->getUniformBlock(generator.shaderProgram()->setIndex(SetType::PerModelLayer), 0)) )
		{
			TraceError{ClassId} << "Unable to declare the material uniform block in the depth-only fragment stage of the path '" << this->name() << "' !";

			return false;
		}

		/* The silhouette of a round path is its capsule, like its colour. */
		Code{fragmentShader, Location::Top} << PathGLSL::roundDiscard(ShaderVariable::PathCoordinates, MaterialUB(UniformBlock::Component::PathStyle));

		return true;
	}

	std::string
	PathResource::fragmentColor () const noexcept
	{
		/* Radiance in nits: the unlit path writes it as it is (SceneRendering's unlit branch), opaque. */
		return std::string{"vec4("} + MaterialUB(UniformBlock::Component::PathRadiance) + ".rgb, 1.0)";
	}

	void
	PathResource::enableBlending (BlendingMode mode) noexcept
	{
		TraceWarning{ClassId} << "A world path is opaque: blending '" << to_cstring(mode) << "' is ignored (the path's debug mode is the translucent one) !";
	}

	void
	PathResource::updateRadiance () noexcept
	{
		m_properties[RadianceOffset] = m_color.red() * m_luminance;
		m_properties[RadianceOffset + 1] = m_color.green() * m_luminance;
		m_properties[RadianceOffset + 2] = m_color.blue() * m_luminance;
	}

	void
	PathResource::setColor (const Color< float > & color) noexcept
	{
		{
			const Base::MutexLock lock{this->propertiesAccess()};

			m_color = color;

			this->updateRadiance();
		}

		this->markVideoMemoryDirty();
	}

	void
	PathResource::setLuminance (float nits) noexcept
	{
		{
			const Base::MutexLock lock{this->propertiesAccess()};

			m_luminance = std::max(0.0F, nits);

			this->updateRadiance();
		}

		this->markVideoMemoryDirty();
	}

	void
	PathResource::setWidth (float halfWidth, bool inPixels) noexcept
	{
		{
			const Base::MutexLock lock{this->propertiesAccess()};

			m_properties[StyleOffset] = std::max(0.0F, halfWidth);
			m_properties[StyleOffset + 1] = inPixels ? 1.0F : 0.0F;
		}

		this->markVideoMemoryDirty();
	}

	void
	PathResource::setJoins (bool round, float miterLimit) noexcept
	{
		{
			const Base::MutexLock lock{this->propertiesAccess()};

			m_properties[StyleOffset + 2] = round ? 1.0F : 0.0F;
			m_properties[StyleOffset + 3] = std::max(1.0F, miterLimit);
		}

		this->markVideoMemoryDirty();
	}

	void
	PathResource::setFlat (bool state, const Vector< 3, float > & up) noexcept
	{
		{
			const Base::MutexLock lock{this->propertiesAccess()};

			const auto length = up.length();

			/* A zero or non-finite up cannot orient anything: the ribbon faces the eye. */
			const bool flat = state && std::isfinite(length) && length > 1.0e-6F;

			m_properties[PlacementOffset + 1] = flat ? up[X] / length : 0.0F;
			m_properties[PlacementOffset + 2] = flat ? up[Y] / length : 0.0F;
			m_properties[PlacementOffset + 3] = flat ? up[Z] / length : 0.0F;
		}

		this->markVideoMemoryDirty();
	}

	void
	PathResource::setDepthOffset (float offset) noexcept
	{
		{
			const Base::MutexLock lock{this->propertiesAccess()};

			m_properties[PlacementOffset] = std::isfinite(offset) ? std::max(0.0F, offset) : 0.0F;
		}

		this->markVideoMemoryDirty();
	}
}
