/*
 * src/Scenes/Constraint/Solver.hpp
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
#include <cstddef>
#include <memory>
#include <vector>

/* Forward declarations. */
namespace EmEn::Scenes
{
	class Node;
}

namespace EmEn::Scenes::Constraint
{
	/**
	 * @brief Puts the constrained nodes of a scene in their place, once all the poses of a logic cycle are evaluated.
	 *
	 * In the right order: the lamp on the helmet of a rider goes after the helmet, itself after the rider on the saddle. What a node refers to and
	 * what it hangs from go before it. There is always such an order: Node::constrain() refuses what would close a loop.
	 *
	 * @note LOGIC thread. The storage is reused from a cycle to the next.
	 */
	class EMEN_API Solver final
	{
		public:

			/**
			 * @brief Takes nodes that were just constrained.
			 * @param nodes The nodes. Emptied, its storage kept.
			 */
			void take (std::vector< std::weak_ptr< Node > > & nodes) noexcept;

			/**
			 * @brief Puts every constrained node in its place, and forgets those that left the scene.
			 * @param cycle The logic cycle.
			 */
			void solve (size_t cycle) noexcept;

			/**
			 * @brief Returns how many nodes of the scene are, or were, constrained.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			count () const noexcept
			{
				return m_nodes.size();
			}

		private:

			/**
			 * @brief Puts a node in its place, after whatever it depends on.
			 * @param node The node.
			 * @param cycle The logic cycle.
			 */
			void place (const std::shared_ptr< Node > & node, size_t cycle) noexcept;

			/** @brief In the order they were constrained. */
			std::vector< std::weak_ptr< Node > > m_nodes;
			/** @brief The nodes waiting for one that goes before them, the next one last. */
			std::vector< std::shared_ptr< Node > > m_pending;
	};
}
