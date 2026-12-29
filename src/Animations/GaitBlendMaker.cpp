/*
 * src/Animations/GaitBlendMaker.cpp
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

#include "GaitBlendMaker.hpp"

/* STL inclusions. */
#include <algorithm> // IWYU pragma: keep (std::ranges::find_if is <algorithm>'s by the standard; libstdc++ defines it in a header <ranges> re-exports)
#include <cmath>
#include <ranges>
#include <utility>

/* Local inclusions. */
#include "Animation/AnimationClip.hpp"
#include "AnimationClipResource.hpp"
#include "BlobTrait.hpp"
#include "Math/Vector.hpp"
#include "SkeletonResource.hpp"
#include "Tracer.hpp"

namespace EmEn::Animations
{
	namespace
	{
		constexpr auto TracerTag{"GaitBlendMaker"};

		using Clip = Base::Animation::AnimationClip< float >;

		/**
		 * @brief Finds a clip by its own name.
		 * @param clips The clips.
		 * @param name The name.
		 * @return std::shared_ptr< const Clip > nullptr when there is none. It owns the RESOURCE of the clip.
		 */
		[[nodiscard]]
		std::shared_ptr< const Clip >
		findClip (std::span< const std::shared_ptr< AnimationClipResource > > clips, const std::string & name) noexcept
		{
			const auto it = std::ranges::find_if(clips, [&name] (const auto & clip) {
				return clip != nullptr && clip->clip().name() == name;
			});

			return it != clips.end() ? std::shared_ptr< const Clip >{*it, &(*it)->clip()} : nullptr;
		}
	}

	std::shared_ptr< const GaitBlend >
	makeGaitBlend (const GaitBlendSources & sources, const SkeletonResource & skeleton, std::span< const std::shared_ptr< AnimationClipResource > > clips) noexcept
	{
		if ( !std::isfinite(sources.metresPerUnit) || sources.metresPerUnit <= 0.0F )
		{
			TraceError{TracerTag} << "The gait blend '" << sources.name << "' has a unit of " << sources.metresPerUnit << " m, refused !";

			return nullptr;
		}

		auto rest = findClip(clips, sources.restClipName);

		if ( rest == nullptr )
		{
			TraceError{TracerTag} << "The gait blend '" << sources.name << "' has no clip at rest: none is named '" << sources.restClipName << "' !";

			return nullptr;
		}

		std::vector< Base::Animation::Gait< float > > gaits;
		gaits.reserve(sources.gaits.size());

		for ( const auto & source : sources.gaits )
		{
			auto clip = findClip(clips, source.clipName);

			if ( clip == nullptr )
			{
				TraceError{TracerTag} << "The gait blend '" << sources.name << "' has no clip named '" << source.clipName << "' !";

				return nullptr;
			}

			const auto cycle = source.cycle.has_value() ? source.cycle : Base::Animation::analyzeGait(*clip, skeleton.skeleton(), sources.feet);

			if ( !cycle.has_value() )
			{
				TraceError{TracerTag} << "The clip '" << source.clipName << "' of the gait blend '" << sources.name << "' does not walk on the joints '" << sources.feet.left << "' and '" << sources.feet.right << "' !";

				return nullptr;
			}

			const auto speed = cycle->velocity.length() * sources.metresPerUnit;

			TraceInfo{TracerTag} << "The gait blend '" << sources.name << "': '" << source.clipName << "' goes at " << speed << " m/s, its left foot lands at " << cycle->leftContact << " of its cycle, its right one at " << cycle->rightContact << (source.cycle.has_value() ? " (given)." : ".");

			gaits.push_back({.clip = std::move(clip), .leftContact = cycle->leftContact, .rightContact = cycle->rightContact, .speed = speed});
		}

		auto blend = GaitBlend::build(sources.name, std::move(rest), gaits);

		if ( !blend.has_value() )
		{
			TraceError{TracerTag} << "The gait blend '" << sources.name << "' cannot be made from " << gaits.size() << " gait(s): 1 to " << GaitBlend::MaxGaits << ", each one faster than the one before, whose feet land one after the other !";

			return nullptr;
		}

		return std::make_shared< const GaitBlend >(*std::move(blend));
	}
}
