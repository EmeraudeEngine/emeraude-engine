/*
 * src/Scenes/Constraint/Space.hpp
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
#include <optional>

/* Local inclusions for usages. */
#include "Animation/JointPose.hpp"
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"

/* Forward declarations. */
namespace EmEn::Scenes
{
	class AbstractEntity;
	class Node;
}

namespace EmEn::Scenes::Constraint
{
	/**
	 * @brief The space of the parent of a constrained node, where its constraints are solved, at one moment of a logic cycle.
	 * @note Solved there and not in the world: what hangs from the same parent as its target loses no digit far from the origin.
	 * @note Short-lived: it refers to the parent. LOGIC thread, or the thread that builds the scene.
	 */
	class EMEN_API Space final
	{
		public:

			/**
			 * @brief Returns the space of the parent of a node.
			 * @param node The node.
			 * @param seconds The time elapsed since its constraints were solved last. Not negative.
			 * @return std::optional< Space > Nothing for the root, and under a parent of null size: nothing there can be placed, nor seen.
			 */
			[[nodiscard]]
			static std::optional< Space > around (const Node & node, float seconds) noexcept;

			/**
			 * @brief Returns the matrix of an entity in this space.
			 * @param entity The entity.
			 * @return Base::Math::Matrix< 4, float >
			 */
			[[nodiscard]]
			Base::Math::Matrix< 4, float > matrixOf (const AbstractEntity & entity) const noexcept;

			/**
			 * @brief Returns the same place, in the world.
			 * @param place A place in this space.
			 * @return Base::Animation::JointPose< float > Its scale is left as it is.
			 */
			[[nodiscard]]
			Base::Animation::JointPose< float > toWorld (const Base::Animation::JointPose< float > & place) const noexcept;

			/**
			 * @brief Returns the same place, in this space.
			 * @param place A place in the world.
			 * @return Base::Animation::JointPose< float > Its scale is left as it is.
			 */
			[[nodiscard]]
			Base::Animation::JointPose< float > fromWorld (const Base::Animation::JointPose< float > & place) const noexcept;

			/**
			 * @brief Returns the vertical of the world, seen from here.
			 * @return const Base::Math::Vector< 3, float > & Of unit length.
			 */
			[[nodiscard]]
			const Base::Math::Vector< 3, float > &
			up () const noexcept
			{
				return m_up;
			}

			/**
			 * @brief Returns how long a metre is here, along each axis.
			 * @return const Base::Math::Vector< 3, float > &
			 */
			[[nodiscard]]
			const Base::Math::Vector< 3, float > &
			perMetre () const noexcept
			{
				return m_perMetre;
			}

			/**
			 * @brief Returns the time elapsed since the constraints were solved last.
			 * @return float In seconds, not negative.
			 */
			[[nodiscard]]
			float
			seconds () const noexcept
			{
				return m_seconds;
			}

		private:

			Space () noexcept = default;

			/** @brief Null when the parent is the root: this space is the world. */
			const AbstractEntity * m_parent{nullptr};
			Base::Math::Matrix< 4, float > m_parentInWorld;
			Base::Math::Matrix< 4, float > m_worldInParent;
			Base::Math::Quaternion< float > m_parentRotation;
			Base::Math::Vector< 3, float > m_up{0.0F, 1.0F, 0.0F};
			Base::Math::Vector< 3, float > m_perMetre{1.0F, 1.0F, 1.0F};
			float m_seconds{0.0F};
	};
}
