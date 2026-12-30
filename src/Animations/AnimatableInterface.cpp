/*
 * src/Animations/AnimatableInterface.cpp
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

#include "AnimatableInterface.hpp"

/* STL inclusions. */
#include <ranges>

/* Local inclusions. */
#include "Animations/AnimationInterface.hpp"
#include "BlobTrait.hpp"
#include "Tracer.hpp"
#include "Variant.hpp"

namespace EmEn::Animations
{
	using namespace Base;

	constexpr auto TracerTag{"AnimatableInterface"};

	void
	AnimatableInterface::updateAnimations (size_t cycle) noexcept
	{
		for ( const auto & [animationID, animation] : m_animations )
		{
			if ( animation->isPaused() || animation->isFinished() )
			{
				continue;
			}

			const auto value = animation->getNextValue();

			if ( value.isNull() )
			{
				continue;
			}

			if ( !this->playAnimation(animationID, value, cycle) )
			{
				/* NOTE: A number: streamed as is, an 8-bit identifier was a character. */
				TraceError{TracerTag} << "Unable to play the animation #" << static_cast< uint32_t >(animationID) << " with a value of type " << Variant::to_cstring(value.type()) << " !";
			}
		}
	}

	void
	AnimatableInterface::clearAnimations () noexcept
	{
		for ( const auto & animation : m_animations | std::views::values )
		{
			animation->pause();
		}

		m_animations.clear();
	}
}
