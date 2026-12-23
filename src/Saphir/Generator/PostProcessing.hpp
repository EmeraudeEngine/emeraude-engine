/*
 * src/Saphir/Generator/PostProcessing.hpp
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
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "Abstract.hpp"

/* Local inclusions for usages. */
#include "Graphics/Geometry/Interface.hpp"
#include "Saphir/Generator/ProgramKey.hpp"
#include "Saphir/SetIndexes.hpp"
#include "Saphir/ShaderSource.hpp"

/* Forward declarations. */
namespace EmEn::Graphics
{
	struct MergedEffectEntry;
	class ShaderEffectResource;
}

namespace EmEn::Graphics::RenderTarget
{
	class Abstract;
}

namespace EmEn::Saphir
{
	class FragmentShader;
	class Program;
}

namespace EmEn::Saphir::Generator
{
	/**
	 * @brief This generator builds the graphics pipeline for fullscreen post-processing.
	 * @extends EmEn::Saphir::Generator::Abstract This is a generator.
	 */
	class PostProcessing final : public Abstract
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"PostProcessing"};

			/**
			 * @brief Constructs a post-processing shader generator.
			 * @param renderTarget A reference to a render target.
			 * @param geometry A reference to the geometry interface smart pointer.
			 */
			PostProcessing (const std::shared_ptr< const Graphics::RenderTarget::Abstract > & renderTarget, const std::shared_ptr< const Graphics::Geometry::Interface > & geometry) noexcept
				: Abstract{ClassId, renderTarget, geometry->topology(), geometry->flags()}
			{

			}

			/** @copydoc EmEn::Saphir::Generator::Abstract::computeProgramCacheKey() */
			[[nodiscard]]
			ProgramKey computeProgramCacheKey () const noexcept override;

			/** @copydoc EmEn::Saphir::Generator::Abstract::generatorClassId() */
			[[nodiscard]]
			const char *
			generatorClassId () const noexcept override
			{
				return ClassId;
			}

			/**
			 * @brief Sets the effects merged in the shader, in order, with their state of this frame.
			 * @param effects The effects. The caller keeps them until the program is generated.
			 */
			void
			setEffects (std::span< const Graphics::MergedEffectEntry > effects) noexcept
			{
				m_effects = effects;
			}

			/**
			 * @brief Sets the effect written in a file the shader is made of, alone: setEffects() is then not used.
			 * @param resource The effect file, loaded.
			 * @param content The version of its GLSL source.
			 */
			void
			setShaderEffect (std::shared_ptr< const Graphics::ShaderEffectResource > resource, std::shared_ptr< const ShaderSource::Content > content) noexcept
			{
				m_shaderEffect = std::move(resource);
				m_shaderEffectSource = std::move(content);
			}

			/**
			 * @brief Declares that the target encodes sRGB on write (an `_SRGB` swap chain).
			 * @note The pass composes DISPLAY codes (the tone curve's output, then the display and lens effects): on
			 * such a target it writes them decoded by the inverse sRGB curve, so the hardware encodes them back to the
			 * same codes. Part of the program's cache key.
			 * @param state The state, Graphics::Renderer::swapChainEncodesSRGB().
			 */
			void
			setSRGBTarget (bool state) noexcept
			{
				m_sRGBTarget = state;
			}

		private:

			/** @copydoc EmEn::Saphir::Generator::Abstract::verifiesCachedPrograms()
			 * @note The final pass asks for its program at every frame. */
			[[nodiscard]]
			bool
			verifiesCachedPrograms () const noexcept override
			{
				return false;
			}

			/** @copydoc EmEn::Saphir::Generator::Abstract::prepareUniformSets() */
			void
			prepareUniformSets (SetIndexes & setIndexes) noexcept override
			{
				setIndexes.enableSet(SetType::PerModel);
			}

			/** @copydoc EmEn::Saphir::Generator::Abstract::onGenerateShadersCode() */
			[[nodiscard]]
			bool onGenerateShadersCode (Program & program) noexcept override;

			/** @copydoc EmEn::Saphir::Generator::Abstract::onCreateDataLayouts() */
			[[nodiscard]]
			bool onCreateDataLayouts (Graphics::Renderer & renderer, const SetIndexes & setIndexes, Base::StaticVector< std::shared_ptr< Vulkan::DescriptorSetLayout >, 6 > & descriptorSetLayouts, Base::StaticVector< VkPushConstantRange, 4 > & pushConstantRanges) noexcept override;

			/** @copydoc EmEn::Saphir::Generator::Abstract::onGraphicsPipelineConfiguration() */
			[[nodiscard]]
			bool onGraphicsPipelineConfiguration (const Program & program, Vulkan::GraphicsPipeline & graphicsPipeline) noexcept override;

			/**
			 * @brief Generates the vertex shader stage.
			 * @param program A reference to the program being constructed.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateVertexShader (Program & program) noexcept;

			/**
			 * @brief Generates the fragment shader stage.
			 * @param program A reference to the program being constructed.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateFragmentShader (Program & program) noexcept;

			/**
			 * @brief Generates the code of the effect written in a file, in the fragment shader.
			 * @param fragmentShader The fragment shader, its image and its push constants declared.
			 * @param set The index of the set of the pass.
			 */
			void generateShaderEffectCode (FragmentShader & fragmentShader, uint32_t set) const noexcept;

			std::span< const Graphics::MergedEffectEntry > m_effects;
			std::shared_ptr< const Graphics::ShaderEffectResource > m_shaderEffect;
			std::shared_ptr< const ShaderSource::Content > m_shaderEffectSource;
			bool m_sRGBTarget{false};
	};
}
