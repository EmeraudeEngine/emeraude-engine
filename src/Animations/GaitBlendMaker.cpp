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
#include "Animation/LimbReach.hpp"
#include "AnimationClipResource.hpp"
#include "BlobTrait.hpp"
#include "Math/Base.hpp"
#include "Math/Vector.hpp"
#include "SkeletonResource.hpp"
#include "Tracer.hpp"

namespace EmEn::Animations
{
	using namespace Base::Math;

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

		/**
		 * @brief Makes a gait from its source, and tells in the log what was found in its clip.
		 * @param source The source of the gait.
		 * @param sources Those of the blend.
		 * @param skeleton The skeleton.
		 * @param clips The clips.
		 * @return std::optional< Base::Animation::Gait< float > > Nothing, with an error, when the clip is missing or does not walk.
		 */
		[[nodiscard]]
		std::optional< Base::Animation::Gait< float > >
		makeGait (const GaitSource & source, const GaitBlendSources & sources, const SkeletonResource & skeleton, std::span< const std::shared_ptr< AnimationClipResource > > clips) noexcept
		{
			auto clip = findClip(clips, source.clipName);

			if ( clip == nullptr )
			{
				TraceError{TracerTag} << "The gait blend '" << sources.name << "' has no clip named '" << source.clipName << "' !";

				return std::nullopt;
			}

			const auto cycle = source.cycle.has_value() ? source.cycle : Base::Animation::analyzeGait(*clip, skeleton.skeleton(), sources.feet);

			if ( !cycle.has_value() )
			{
				TraceError{TracerTag} << "The clip '" << source.clipName << "' of the gait blend '" << sources.name << "' does not walk on the joints '" << sources.feet.left << "' and '" << sources.feet.right << "' !";

				return std::nullopt;
			}

			const Vector< 3, float > velocity{cycle->velocity[X] * sources.metresPerUnit, 0.0F, cycle->velocity[Z] * sources.metresPerUnit};

			TraceInfo{TracerTag} <<
				"The gait blend '" << sources.name << "': '" << source.clipName << "' goes at " << velocity.length() << " m/s, " <<
				Degree(arcTangent2(velocity[X], velocity[Z])) << " degrees to the left, its left foot lands at " << cycle->leftContact <<
				" of its cycle, its right one at " << cycle->rightContact << (source.cycle.has_value() ? " (given)." : ".");

			return Base::Animation::Gait< float >{.clip = std::move(clip), .leftContact = cycle->leftContact, .rightContact = cycle->rightContact, .velocity = velocity};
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

		std::optional< Base::Animation::GaitLegs< float > > legs;

		if ( sources.legs.has_value() )
		{
			legs = Base::Animation::GaitLegs< float >::find(skeleton.skeleton(), *sources.legs);

			if ( !legs.has_value() )
			{
				const auto & [left, right] = *sources.legs;

				TraceError{TracerTag} << "The gait blend '" << sources.name << "' has no legs: '" << left.upper << "', '" << left.middle << "', '" << left.end << "' or '" << right.upper << "', '" << right.middle << "', '" << right.end << "' do not hang from one another in the skeleton '" << skeleton.name() << "' !";

				return nullptr;
			}
		}

		std::vector< Base::Animation::Pace< float > > paces;
		paces.reserve(sources.paces.size());

		for ( const auto & sourcePace : sources.paces )
		{
			auto & pace = paces.emplace_back();
			pace.gaits.reserve(sourcePace.size());

			for ( const auto & source : sourcePace )
			{
				auto gait = makeGait(source, sources, skeleton, clips);

				if ( !gait.has_value() )
				{
					return nullptr;
				}

				pace.gaits.push_back(*std::move(gait));
			}
		}

		auto blend = GaitBlend::build(sources.name, std::move(rest), std::span< const Base::Animation::Pace< float > >{paces}, legs);

		if ( !blend.has_value() )
		{
			TraceError{TracerTag} << "The gait blend '" << sources.name << "' cannot be made from " << paces.size() << " pace(s): 1 to " << GaitBlend::MaxPaces << ", each one faster than the one before in every direction, whose feet land one after the other; all of them with one gait, or all of them with 3 to " << GaitBlend::MaxDirections << " of them, all around !";

			return nullptr;
		}

		return std::make_shared< const GaitBlend >(*std::move(blend));
	}
}
