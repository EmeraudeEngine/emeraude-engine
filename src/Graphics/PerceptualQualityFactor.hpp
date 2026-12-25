/*
 * src/Graphics/PerceptualQualityFactor.hpp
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

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

/* Local inclusions for usages. */
#include "Math/Base.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"

namespace EmEn::Graphics
{
	/**
	 * @brief When the motion of the picture hides its details, and how softly the perceptual quality factor follows.
	 * @note Chosen with the owner on the screen (2026-12-25: a forest, a beach, Sponza), not derived.
	 */
	struct PerceptualQualityThresholds
	{
		/** @brief Up to this speed of the picture, in screen heights per second, the eye sees everything: full detail. */
		float slowSpeed{0.25F};
		/** @brief From this speed on, the least detail. Above slowSpeed. */
		float fastSpeed{1.5F};
		/** @brief Seconds to go from full detail to the least. */
		float fallDuration{0.15F};
		/** @brief Seconds to come back from the least detail to full. */
		float riseDuration{0.4F};
	};

	/** @brief What an effect which counts samples, rays or steps may take (detailCount()). */
	struct DetailCountRange
	{
		/** @brief What the player's setting asks for: never exceeded. */
		uint32_t setting{0};
		/** @brief The share of it that is left at the perceptual quality factor 0, from 0 to 1. */
		float leastShare{1.0F};
	};

	/**
	 * @brief Returns how many samples, rays or steps an effect takes at a perceptual quality factor: all of its setting at 1, a share of it
	 * at 0.
	 * @param range The setting and the least share of it.
	 * @param level The perceptual quality factor (FrameView::perceptualQualityFactor()).
	 * @return uint32_t At least 1, unless the setting is 0.
	 */
	[[nodiscard]]
	inline
	uint32_t
	detailCount (const DetailCountRange & range, float level) noexcept
	{
		if ( range.setting == 0 )
		{
			return 0;
		}

		const auto share = std::lerp(std::clamp(range.leastShare, 0.0F, 1.0F), 1.0F, std::clamp(level, 0.0F, 1.0F));

		return std::clamp(static_cast< uint32_t >(std::ceil(static_cast< float >(range.setting) * share)), 1U, range.setting);
	}

	/** @brief How many levels of detail more a motion takes away at each doubling of the distance past the foreground, at the
	 * perceptual quality factor 0 (a level = a side twice as long). */
	constexpr auto MovingHardening{1.0F};

	/** @brief Up to this distance, in metres, a surface without a size of its own (a ground) is the foreground. */
	constexpr auto ForegroundDistance{10.0F};

	/**
	 * @brief Returns the exponent of the distance curve at a perceptual quality factor.
	 * @param level The perceptual quality factor (FrameView::perceptualQualityFactor()).
	 * @return float 0 when the picture rests.
	 */
	[[nodiscard]]
	inline
	float
	distanceHardening (float level) noexcept
	{
		return level < 1.0F ? MovingHardening * (1.0F - std::max(level, 0.0F)) : 0.0F;
	}

	/** @brief A place on the distance curve (distanceDetailShare()). */
	struct DistanceDetail
	{
		/** @brief The distance where the foreground ends over the distance of the thing: 1 and above, the foreground. */
		float nearness{1.0F};
		/** @brief The perceptual quality factor (FrameView::perceptualQualityFactor()). */
		float level{1.0F};
	};

	/**
	 * @brief Returns the share of its detail a thing keeps at its distance while the picture moves: the ONE curve of every
	 * algorithm which thins out with the distance.
	 * @note Owner decision 2026-12-25: nothing changes in the foreground (the eye keeps it through a motion and catches it
	 * changing when the camera stops), then the reduction hardens with the distance, never the same everywhere. No jump at
	 * the limit of the foreground: the curve leaves from 1 there.
	 * @param detail How near the thing is, and the perceptual quality factor.
	 * @return float Above 0, 1 at most.
	 */
	[[nodiscard]]
	inline
	float
	distanceDetailShare (const DistanceDetail & detail) noexcept
	{
		const auto exponent = distanceHardening(detail.level);

		return detail.nearness > 0.0F && detail.nearness < 1.0F && exponent > 0.0F ? Base::Math::power(detail.nearness, exponent) : 1.0F;
	}

	/**
	 * @brief How much detail the eye can see in the frame, from the motion of the camera: 1, the picture rests, every
	 * algorithm goes as far as the player's settings allow; 0, it moves too fast for the details to be seen.
	 * @note Owner decision 2026-12-25: one level for the whole renderer, any algorithm may read it, and none goes beyond the
	 * settings. The speed is in screen heights per second: the same at every resolution and frame rate.
	 * @note RENDER THREAD, once per rendered frame.
	 */
	class PerceptualQualityFactor final
	{
		public:

			/** @brief The matrices of two views that follow each other, the projections without jitter (pictureMotion()). */
			struct ViewPair
			{
				Base::Math::Matrix< 4, float > previousView;
				Base::Math::Matrix< 4, float > previousProjection;
				Base::Math::Matrix< 4, float > view;
				Base::Math::Matrix< 4, float > projection;
			};

			/**
			 * @brief Returns how far the picture moved between two views, in screen heights.
			 * @note That of its stillest part, over nine points on a surface ReferenceDistance away: where one part rests the
			 * eye can hold on to it and see its details. A rotation moves them all; a camera that goes straight ahead, at any
			 * speed, leaves the point it goes to where it is (owner, 2026-12-25).
			 * @warning The distance of what is really looked at is not known: to circle around a point much farther away
			 * counts as a motion, more so under a zoom.
			 * @param views The view of the previous frame and the one of this frame.
			 * @return float 0 without a perspective, or for matrices that are not finite.
			 */
			[[nodiscard]]
			static
			float
			pictureMotion (const ViewPair & views) noexcept
			{
				using namespace Base::Math;

				const auto horizontal = views.projection[M4x4Col0Row0];
				const auto vertical = views.projection[M4x4Col1Row1];

				if ( views.projection[M4x4Col2Row3] == 0.0F || views.previousProjection[M4x4Col2Row3] == 0.0F || horizontal == 0.0F || vertical == 0.0F )
				{
					return 0.0F;
				}

				const auto toPreviousView = views.previousView * views.view.inverse();
				const auto aspectRatio = std::abs(vertical / horizontal);
				auto stillest = 1.0F;

				for ( const auto y : SamplePlaces )
				{
					for ( const auto x : SamplePlaces )
					{
						const auto seen = toPreviousView * Vector< 4, float >{x / horizontal * ReferenceDistance, y / vertical * ReferenceDistance, -ReferenceDistance, 1.0F};

						/* Behind the previous camera: this part went by. */
						if ( seen[Z] >= -ReferenceDistance * 0.01F )
						{
							continue;
						}

						const auto previousX = views.previousProjection[M4x4Col0Row0] * seen[X] / -seen[Z];
						const auto previousY = views.previousProjection[M4x4Col1Row1] * seen[Y] / -seen[Z];

						/* The picture is two units high. */
						const auto moved = 0.5F * std::hypot((x - previousX) * aspectRatio, y - previousY);

						/* std::min() would turn a NaN into a whole screen. */
						if ( !std::isfinite(moved) )
						{
							return 0.0F;
						}

						stillest = std::min(stillest, moved);
					}
				}

				return stillest;
			}

			/**
			 * @brief Moves the level on by one frame.
			 * @param thresholds The speeds and the durations.
			 * @param motion How far the picture moved since the previous frame, in screen heights (pictureMotion()).
			 * @param seconds The time since the previous frame.
			 */
			void
			update (const PerceptualQualityThresholds & thresholds, float motion, float seconds) noexcept
			{
				if ( !std::isfinite(motion) || !std::isfinite(seconds) || seconds <= 0.0F )
				{
					return;
				}

				/* A stall is not a slow motion. */
				const auto elapsed = std::min(seconds, LongestFrame);

				/* The view moves with the logic, not with the frames: a fast renderer draws several frames of one position,
				 * then one jump. Distance and time are averaged over the same past, never the speed of one frame. */
				const auto kept = std::max(0.0F, 1.0F - (elapsed / SpeedMemory));

				m_distance = (m_distance * kept) + std::max(0.0F, motion);
				m_duration = (m_duration * kept) + elapsed;

				const auto range = std::max(thresholds.fastSpeed - thresholds.slowSpeed, 0.001F);
				const auto position = std::clamp((this->speed() - thresholds.slowSpeed) / range, 0.0F, 1.0F);
				/* No corner at either speed. */
				const auto target = 1.0F - (position * position * (3.0F - (2.0F * position)));
				const auto duration = std::max(target < m_level ? thresholds.fallDuration : thresholds.riseDuration, 0.001F);
				const auto step = elapsed / duration;

				m_level = std::clamp(target, m_level - step, m_level + step);
			}

			/**
			 * @brief Goes back to full detail at once: a camera cut, another scene, a capture. None of them is a motion.
			 */
			void
			reset () noexcept
			{
				m_distance = 0.0F;
				m_duration = 0.0F;
				m_level = 1.0F;
			}

			/**
			 * @brief Returns the speed of the picture, in screen heights per second.
			 * @return float
			 */
			[[nodiscard]]
			float
			speed () const noexcept
			{
				return m_duration > 0.0F ? m_distance / m_duration : 0.0F;
			}

			/**
			 * @brief Returns the level.
			 * @return float From 0, the least detail, to 1, all of it.
			 */
			[[nodiscard]]
			float
			level () const noexcept
			{
				return m_level;
			}

		private:

			static constexpr std::array< float, 3 > SamplePlaces{-0.6F, 0.0F, 0.6F};
			/** @brief In metres. */
			static constexpr auto ReferenceDistance{10.0F};
			/** @brief In seconds. */
			static constexpr auto LongestFrame{0.1F};
			/** @brief How long a motion counts in the speed, in seconds. Not shorter than LongestFrame. */
			static constexpr auto SpeedMemory{0.1F};

			float m_distance{0.0F};
			float m_duration{0.0F};
			float m_level{1.0F};
	};
}
