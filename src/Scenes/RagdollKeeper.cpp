/*
 * src/Scenes/RagdollKeeper.cpp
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

#include "RagdollKeeper.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cstddef>
#include <memory>
#include <span>
#include <vector>

/* Local inclusions. */
#include "Node.hpp"
#include "Ragdoll.hpp"
#include "Scenes/AbstractEntity.hpp"

namespace EmEn::Scenes
{
	void
	RagdollKeeper::take (std::vector< std::weak_ptr< Node > > & nodes) noexcept
	{
		m_nodes.insert(m_nodes.end(), nodes.begin(), nodes.end());

		nodes.clear();
	}

	void
	RagdollKeeper::forgetGone () noexcept
	{
		std::erase_if(m_nodes, [] (const std::weak_ptr< Node > & known) {
			const auto node = known.lock();

			return node == nullptr || node->isRemovedFromScene() || node->ragdoll() == nullptr || node->ragdoll()->state() == Ragdoll::State::Frozen;
		});
	}

	void
	RagdollKeeper::follow () noexcept
	{
		this->forgetGone();

		for ( const auto & known : m_nodes )
		{
			if ( const auto node = known.lock(); node != nullptr )
			{
				node->ragdoll()->follow(*node);
			}
		}
	}

	size_t
	RagdollKeeper::feelBlast (const Physics::Blast & blast, std::vector< const AbstractEntity * > & bodies) const noexcept
	{
		size_t count = 0;

		bodies.clear();

		for ( const auto & known : m_nodes )
		{
			const auto node = known.lock();
			auto * ragdoll = node != nullptr ? node->ragdoll() : nullptr;

			if ( ragdoll == nullptr )
			{
				continue;
			}

			if ( ragdoll->state() == Ragdoll::State::Playing )
			{
				/* Its bodies receive the blast once they are made. */
				ragdoll->interrupt(*node, blast);
				bodies.push_back(node.get());

				continue;
			}

			for ( size_t part = 0; part < ragdoll->rig().parts().size(); ++part )
			{
				if ( const auto body = ragdoll->body(part); body != nullptr )
				{
					bodies.push_back(body.get());
				}
			}

			count += ragdoll->feelBlast(blast);
		}

		std::ranges::sort(bodies);

		return count;
	}

	void
	RagdollKeeper::start () noexcept
	{
		for ( const auto & known : m_nodes )
		{
			if ( const auto node = known.lock(); node != nullptr )
			{
				node->ragdoll()->start(*node);
			}
		}

		if ( m_nodes.size() <= m_maxCount )
		{
			return;
		}

		auto excess = m_nodes.size() - m_maxCount;

		for ( const auto & known : m_nodes )
		{
			const auto node = known.lock();

			if ( node == nullptr || node->ragdoll()->state() != Ragdoll::State::Resting )
			{
				continue;
			}

			node->ragdoll()->freeze();

			if ( --excess == 0 )
			{
				return;
			}
		}
	}
}
