/*
 * src/Scenes/RagdollKeeper.hpp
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
namespace EmEn
{
	namespace Physics
	{
		struct Blast;
	}

	namespace Scenes
	{
		class AbstractEntity;
		class Node;
	}
}

namespace EmEn::Scenes
{
	/**
	 * @brief The characters of a scene that were left to fall: moves them on around the evaluation of the poses, and bounds how many still have bodies.
	 * @note Owned by the scene. LOGIC thread only.
	 */
	class EMEN_API RagdollKeeper final
	{
		public:

			/**
			 * @brief Sets how many characters keep their bodies at most: the ones that have been lying the longest are frozen beyond that.
			 * @note One that still falls is never frozen: there may be more of them for a while.
			 * @param count The number.
			 */
			void
			setMaxCount (size_t count) noexcept
			{
				m_maxCount = count;
			}

			/**
			 * @brief Takes the characters that were just left to fall.
			 * @param nodes Their nodes. Emptied, its storage kept.
			 */
			void take (std::vector< std::weak_ptr< Node > > & nodes) noexcept;

			/**
			 * @brief Reads where the bodies are. Before the poses are evaluated.
			 */
			void follow () noexcept;

			/**
			 * @brief Makes the bodies of those that start to fall, and freezes the ones there are too many of. Once the poses are evaluated.
			 */
			void start () noexcept;

			/**
			 * @brief Throws the characters around an explosion, each one as a whole. One its clips still lead is thrown at the end of the cycle.
			 * @param blast The explosion. Its fault() is empty.
			 * @param bodies Receives the bodies of ALL the characters, sorted by their address: they are not to be thrown one by one.
			 * @return size_t How many bodies were thrown. None for one its clips still lead.
			 */
			size_t feelBlast (const Physics::Blast & blast, std::vector< const AbstractEntity * > & bodies) const noexcept;

			/**
			 * @brief Returns how many characters have bodies, or are about to.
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
			 * @brief Forgets the characters that left the scene, and those that are frozen.
			 */
			void forgetGone () noexcept;

			/** @brief In the order they were left to fall. */
			std::vector< std::weak_ptr< Node > > m_nodes;
			size_t m_maxCount{0};
	};
}
