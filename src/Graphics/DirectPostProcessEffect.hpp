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
#include <memory>
#include <vector>

/* Local inclusions for inheritances. */
#include "PostProcessEffect.hpp"

namespace EmEn::Graphics
{
	class MergedPostProcessEffect;
	class ShaderEffect;

	/**
	 * @brief An effect of the FINAL image, after the tone mapping: what a camera (lens effects) or a scene's stack (display effects)
	 * lists, in order.
	 * @note Two families: MergedPostProcessEffect, C++ effects merged in the shader of the final pass, and ShaderEffect, an effect
	 * written in a GLSL file, drawn in a pass of its own.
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
			 * @brief Returns the merged effect this is, nullptr for an effect drawn in a pass of its own.
			 * @return const MergedPostProcessEffect *
			 */
			[[nodiscard]]
			virtual
			const MergedPostProcessEffect *
			asMerged () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns the effect written in a GLSL file this is, nullptr for a C++ one.
			 * @return const ShaderEffect *
			 */
			[[nodiscard]]
			virtual
			const ShaderEffect *
			asShaderEffect () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns whether this effect reads the depth of the scene.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requiresDepth () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether this effect reads the normals of the scene.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requiresNormals () const noexcept
			{
				return false;
			}

		protected:

			/**
			 * @brief Constructs a direct post-process effect.
			 */
			DirectPostProcessEffect () noexcept = default;
	};

	/**
	 * @brief An ordered list of direct (lens) post-process effects.
	 * @note This is the unit of PUBLICATION between the camera and the renderer: the camera
	 * swaps in a fresh immutable list on every mutation (copy-on-write) and the render thread
	 * iterates its own snapshot, so the list content is never modified under an iteration.
	 */
	using DirectEffectList = std::vector< std::shared_ptr< DirectPostProcessEffect > >;
}
