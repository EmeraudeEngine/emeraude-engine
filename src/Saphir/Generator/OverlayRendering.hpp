/*
 * src/Saphir/Generator/OverlayRendering.hpp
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
#include <string>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "Abstract.hpp"

/* Local inclusions for usages. */
#include "Graphics/Geometry/Interface.hpp"
#include "Saphir/Generator/ProgramKey.hpp"
#include "Saphir/SetIndexes.hpp"

/* Forward declarations. */
namespace EmEn::Graphics::RenderTarget
{
	class Abstract;
}

namespace EmEn::Saphir
{
	class Program;
}

namespace EmEn::Saphir::Generator
{
	/**
	 * @brief This generator builds the graphics pipeline for the overlay rendering.
	 * @extends EmEn::Saphir::Generator::Abstract This a generator.
	 */
	class OverlayRendering final : public Abstract
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"OverlayRendering"};

			/**
			 * @brief Constructs a graphics shader generator for a geometry.
			 * @param renderTarget A reference to a render target.
			 * @param geometry A reference to the geometry interface smart pointer.
			 * @param premultipliedAlpha Enable pre-multiplied alpha. Default false.
			 * @param isBGRASurface True if source pixels are in BGRA format (CEF), false for RGBA. Default false.
			 */
			OverlayRendering (const std::shared_ptr< const Graphics::RenderTarget::Abstract > & renderTarget, const std::shared_ptr< const Graphics::Geometry::Interface > & geometry, bool premultipliedAlpha = false, bool isBGRASurface = false) noexcept
				: Abstract{ClassId, renderTarget, geometry->topology(), geometry->flags()},
				m_premultipliedAlpha{premultipliedAlpha},
				m_isBGRASurface{isBGRASurface}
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
			 * @brief Declares that the target encodes sRGB on write (an `_SRGB` swap chain).
			 * @note An overlay surface holds DISPLAY codes (CEF's and ImGui's pixels): on such a target they are written
			 * decoded by the inverse sRGB curve (un-premultiplied first when the alpha is premultiplied), so the
			 * hardware encodes them back to the same codes. The blending then happens on linear values: a translucent
			 * edge differs slightly from the UNORM target's. Part of the program's cache key.
			 * @param state The state, Graphics::Renderer::swapChainEncodesSRGB().
			 */
			void
			setSRGBTarget (bool state) noexcept
			{
				m_sRGBTarget = state;
			}

		private:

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
			 * @brief Generates the vertex shader stage of the graphics pipeline.
			 * @param program A reference to the program being constructed.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateVertexShader (Program & program) noexcept;

			/**
			 * @brief Generates the fragment shader stage of the graphics pipeline.
			 * @param program A reference to the program being constructed.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateFragmentShader (Program & program) noexcept;

			bool m_premultipliedAlpha{false};
			bool m_isBGRASurface{false};
			bool m_sRGBTarget{false};
	};
}
