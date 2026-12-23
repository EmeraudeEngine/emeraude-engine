/*
 * src/Graphics/DirectPostProcessEffect.hpp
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

/* Project configuration. */
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <cstdint>
#include <memory>
#include <vector>

/* Local inclusions for inheritances. */
#include "PostProcessEffect.hpp"

/* Local inclusions for usages. */
#include "Vulkan/CacheIdentity.hpp"

namespace EmEn::Saphir
{
	namespace Generator
	{
		class Abstract;
	}

	class VertexShader;
	class FragmentShader;
}

namespace EmEn::Graphics
{
	/**
	 * @brief Abstract interface for single-pass fragment shader post-processing effects.
	 * @note These effects are compiled into a single shader program and applied in one draw call.
	 * They generate GLSL code that is injected into the post-processing fragment shader.
	 * @extends EmEn::Graphics::PostProcessEffect This is a post-process effect.
	 */
	class EMEN_API DirectPostProcessEffect : public PostProcessEffect
	{
		public:

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			DirectPostProcessEffect (const DirectPostProcessEffect & copy) noexcept = default;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			DirectPostProcessEffect (DirectPostProcessEffect && copy) noexcept = default;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return DirectPostProcessEffect &
			 */
			DirectPostProcessEffect & operator= (const DirectPostProcessEffect & copy) noexcept = default;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return DirectPostProcessEffect &
			 */
			DirectPostProcessEffect & operator= (DirectPostProcessEffect && copy) noexcept = default;

			/**
			 * @brief Destructs the direct post-process effect.
			 */
			~DirectPostProcessEffect () override = default;

			/**
			 * @brief Returns the identity of this effect for the key of the final pass's program, which outlives it.
			 * @note A copied or assigned effect takes a new one: its parameters are literals of the generated GLSL.
			 * @return uint64_t
			 */
			[[nodiscard]]
			uint64_t
			cacheIdentity () const noexcept
			{
				return m_cacheIdentity.value();
			}

			/**
			 * @brief Says if this effect is overriding the way fragment are fetched from the color buffer.
			 * @note Override this method to return true for the final effect.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			overrideFragmentFetching () const noexcept
			{
				return false;
			}

			/**
			 * @brief Says this shader needs screen coordinates. Geometry texture coordinates attribute will be available.
			 * @note Override this method to return true for the final effect.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requestScreenCoordinates () const noexcept
			{
				return false;
			}

			/**
			 * @brief Says this shader needs screen sizes. em_FrameSize will be available.
			 * @note Override this method to return true for the final effect.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requestScreenSize () const noexcept
			{
				return false;
			}

			/**
			 * @brief Generates the code responsible for the fragment shader.
			 * @param generator A reference to the graphics shader generator.
			 * @param fragmentShader A reference to the fragment shader.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool generateFragmentShaderCode (Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader) const noexcept = 0;

		protected:

			/**
			 * @brief Constructs a direct post-process effect.
			 */
			DirectPostProcessEffect () noexcept = default;

		private:

			Vulkan::CacheIdentity m_cacheIdentity;
	};

	/**
	 * @brief An ordered list of direct (lens) post-process effects.
	 * @note This is the unit of PUBLICATION between the camera and the renderer: the camera
	 * swaps in a fresh immutable list on every mutation (copy-on-write) and the render thread
	 * iterates its own snapshot, so the list content is never modified under an iteration.
	 */
	using DirectEffectList = std::vector< std::shared_ptr< DirectPostProcessEffect > >;
}
