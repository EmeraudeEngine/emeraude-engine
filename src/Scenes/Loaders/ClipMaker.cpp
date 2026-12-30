/*
 * src/Scenes/Loaders/ClipMaker.cpp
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

#include "ClipMaker.hpp"

/* STL inclusions. */
#include <unordered_set>
#include <utility>

/* Local inclusions. */
#include "Animation/LoopClosing.hpp"
#include "BlobTrait.hpp"
#include "LoaderOptions.hpp"
#include "Math/Base.hpp"
#include "Tracer.hpp"

namespace EmEn::Scenes::Loaders
{
	namespace
	{
		constexpr auto TracerTag{"ClipMaker"};

		/** @brief How far from its start a clip may end and still be a loop, in degrees: beyond, it turns something on purpose, or the wrong clip was named. */
		constexpr auto WidestGap{45.0F};

		/** @brief Under which gap nothing is worth telling, in degrees: it is not seen. */
		constexpr auto SeenGap{1.0F};
	}

	Base::Animation::AnimationClip< float >
	makeClip (const LoaderOptions & options, std::string name, std::vector< Base::Animation::AnimationChannel< float > > channels) noexcept
	{
		const auto isLooping = options.loopingClipNames.contains(name);

		Base::Animation::AnimationClip< float > clip{std::move(name), std::move(channels)};

		if ( !isLooping )
		{
			return clip;
		}

		const auto gap = Base::Animation::loopGapOf(clip);
		const auto degrees = Base::Math::Degree(gap.angle);

		if ( degrees > WidestGap )
		{
			TraceWarning{TracerTag} << "The clip '" << clip.name() << "' is asked for as a loop, and ends " << degrees << " degrees away from its start (target #" << gap.targetIndex << "): left as it is, it will jump at every turn !";

			return clip;
		}

		if ( degrees > SeenGap )
		{
			TraceInfo{TracerTag} << "The clip '" << clip.name() << "' ended " << degrees << " degrees away from its start (target #" << gap.targetIndex << "): spread over its " << clip.duration() << " s.";
		}

		return Base::Animation::closeLoop(clip);
	}
}
