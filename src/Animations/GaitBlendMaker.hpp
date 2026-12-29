/*
 * src/Animations/GaitBlendMaker.hpp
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
#include <optional>
#include <span>
#include <string>
#include <vector>

/* Local inclusions for usages. */
#include "Animation/GaitAnalysis.hpp"
#include "Animation/GaitBlend.hpp"
#include "Animation/LimbReach.hpp" // IWYU pragma: keep (LimbNames is given again under this namespace: who names it here needs it whole)

/* Forward declarations. */
namespace EmEn::Animations
{
	class SkeletonResource;
	class AnimationClipResource;
}

namespace EmEn::Animations
{
	/** @brief The clips of a character at rest, walking and running, mixed by its velocity. */
	using GaitBlend = Base::Animation::GaitBlend< float >;

	/** @brief The two joints a character stands on, by name. */
	using Base::Animation::FootJoints;

	/** @brief The joints of its two legs, by name. */
	using Base::Animation::LegJoints;

	/** @brief The three joints of a leg, by name: the thigh, the shin, the foot. */
	using Base::Animation::LimbNames;

	/**
	 * @brief A walk or a run, as makeGaitBlend() takes it.
	 */
	struct GaitSource
	{
		/** @brief The clip's own name. */
		std::string clipName;
		/** @brief When its feet land and how fast it goes, in the units of the model. Default nothing: found by looking at its
		 * feet. To give by hand for a clip the analysis reads wrong. */
		std::optional< Base::Animation::GaitCycle< float > > cycle;
	};

	/**
	 * @brief What makeGaitBlend() makes a blend from.
	 */
	struct GaitBlendSources
	{
		/** @brief The name the blend is played by. */
		std::string name;
		/** @brief The clip at rest, by its own name. */
		std::string restClipName;
		/** @brief The paces, from the slowest to the fastest: the walk, then the run. Each one is either ONE clip, played whatever
		 * the direction, or one clip per direction, three or more all around the character, in any order: the way each one goes
		 * is found like its speed. All of the same kind. Made in place. */
		std::vector< std::vector< GaitSource > > paces;
		/** @brief The joints it stands on, read to know when its feet land and which way they go. */
		FootJoints feet;
		/** @brief The legs, whose feet are put back in place after a mix. Default none: enough for gaits whose hips are turned
		 * alike. Needed by those whose steps to the side turn them, or the feet slide between two directions. */
		std::optional< LegJoints > legs;
		/** @brief How long a unit of the model is, in metres, as the character is drawn: the blend is then driven in m/s. */
		float metresPerUnit{1.0F};
	};

	/**
	 * @brief Makes the blend of the gaits of a character: finds when the feet of each clip land, how fast and which way it goes,
	 * and tells it in the log.
	 * @pre The character faces +Z in the space of its joints, as a model made for this engine does.
	 * @note Once per kind of character, at load: the blend is shared (Graphics::Renderable::SkeletalDataTrait).
	 * @param sources What to make it from.
	 * @param skeleton The skeleton.
	 * @param clips The clips of the character. The blend keeps the ones it takes.
	 * @return std::shared_ptr< const GaitBlend > nullptr, with an error that says why, when a clip or a joint is missing,
	 * when a clip does not walk, or when they cannot be mixed.
	 */
	[[nodiscard]]
	EMEN_API std::shared_ptr< const GaitBlend > makeGaitBlend (const GaitBlendSources & sources, const SkeletonResource & skeleton, std::span< const std::shared_ptr< AnimationClipResource > > clips) noexcept;
}
