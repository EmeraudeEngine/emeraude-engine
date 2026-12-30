/*
 * src/Scenes/Constraint/Solver.cpp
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

#include "Solver.hpp"

/* STL inclusions. */
#include <cstddef>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Abstract.hpp"
#include "Constants.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/Node.hpp"
#include "Set.hpp"
#include "Target.hpp"

namespace EmEn::Scenes::Constraint
{
	namespace
	{
		/**
		 * @brief Returns the nearest constrained node that was not taken care of yet, from an entity up to the root.
		 * @param entity The entity to start from, itself included. May be null.
		 * @param cycle The logic cycle.
		 * @return std::shared_ptr< Node > Null when there is none.
		 */
		[[nodiscard]]
		std::shared_ptr< Node >
		nearestToPlace (const std::shared_ptr< AbstractEntity > & entity, size_t cycle) noexcept
		{
			auto * start = entity != nullptr ? entity->as< Node >() : nullptr;

			for ( auto node = start != nullptr ? start->shared_from_this() : nullptr; node != nullptr && !node->isRoot(); node = node->parent() )
			{
				if ( const auto * constraints = node->constraints(); constraints != nullptr && !constraints->isTakenAt(cycle) )
				{
					return node;
				}
			}

			return nullptr;
		}

		/**
		 * @brief Returns a node that goes before another one and was not taken care of yet.
		 * @param node The other one, constrained.
		 * @param cycle The logic cycle.
		 * @return std::shared_ptr< Node > Null when there is none: it is its turn.
		 */
		[[nodiscard]]
		std::shared_ptr< Node >
		firstBefore (Node & node, size_t cycle) noexcept
		{
			for ( const auto & held : node.constraints()->list() )
			{
				for ( const auto & target : held.constraint->targets() )
				{
					if ( auto first = nearestToPlace(target.entity(), cycle); first != nullptr )
					{
						return first;
					}
				}
			}

			return nearestToPlace(node.parent(), cycle);
		}
	}

	void
	Solver::take (std::vector< std::weak_ptr< Node > > & nodes) noexcept
	{
		m_nodes.insert(m_nodes.end(), std::make_move_iterator(nodes.begin()), std::make_move_iterator(nodes.end()));

		nodes.clear();
	}

	void
	Solver::place (const std::shared_ptr< Node > & node, size_t cycle) noexcept
	{
		m_pending.push_back(node);

		/* NOTE: Each node is taken once: it ends, however they hang from one another. */
		while ( !m_pending.empty() )
		{
			const auto current = m_pending.back();

			current->constraints()->takeAt(cycle);

			if ( auto first = firstBefore(*current, cycle); first != nullptr )
			{
				m_pending.push_back(std::move(first));

				continue;
			}

			current->solveConstraints(WorldPhysicsUpdateCycleDurationS< float >);

			m_pending.pop_back();
		}
	}

	void
	Solver::solve (size_t cycle) noexcept
	{
		std::erase_if(m_nodes, [] (const std::weak_ptr< Node > & candidate) {
			const auto node = candidate.lock();

			return node == nullptr || node->isRemovedFromScene();
		});

		for ( const auto & constrained : m_nodes )
		{
			const auto node = constrained.lock();

			if ( node == nullptr || node->constraints()->isTakenAt(cycle) )
			{
				continue;
			}

			this->place(node, cycle);
		}
	}
}
