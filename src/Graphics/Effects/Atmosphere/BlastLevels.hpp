/*
 * src/Graphics/Effects/Atmosphere/BlastLevels.hpp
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
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

/* Forward declarations. */
namespace EmEn::Scenes::Component
{
	class BlastVolume;
}

namespace EmEn::Graphics::Effects::Atmosphere
{
	/**
	 * @brief Chooses which explosions are marched as volumes and which ones their film stands for (BlastFilms).
	 * @note The rule (owner decision, 2026-12-27): the ones which take the most room on screen stay volumes, up to a number; a very small one
	 * is always its film. The choice is made when an explosion starts. One the eye comes nearer to becomes a volume, and one a larger one takes
	 * the place of becomes its film: both by a short fade, never at once.
	 * @note Its film missing, an explosion stays a volume.
	 * @note [RENDER THREAD]
	 */
	class EMEN_API BlastLevels final
	{
		public:

			/** @brief The radius under which an explosion is always its film, in pixels: a texel of the film then spans two of them at most. */
			static constexpr float LeastRadius{38.0F};

			/** @brief How much larger one explosion must be than another to take its place, and than itself when it was given to its film to become
			 * a volume again: two of the same size never change places back and forth. */
			static constexpr float Margin{1.25F};

			/** @brief What the size of an explosion out of view counts for: the camera may turn to it. */
			static constexpr float OutOfViewShare{0.5F};

			/** @brief How long the fade between the two lasts. */
			static constexpr std::chrono::duration< float > FadeDuration{0.2F};

			/** @brief An explosion of the frame. */
			struct EMEN_API Candidate
			{
				/** @brief To tell it from the others: ⚠️ never read through. */
				const Scenes::Component::BlastVolume * blast{nullptr};
				/** @brief When it started, and its seed: the same component may burst again. */
				std::chrono::nanoseconds start{0};
				float seed{0.0F};
				/** @brief How large it is on screen: its radius, in pixels. */
				float radius{0.0F};
				/** @brief Whether it is in view: the reflections alone show the others. */
				bool isInView{true};
				/** @brief The place of its film, once it is whole. */
				std::optional< uint32_t > film;
			};

			/** @brief What an explosion is drawn with. */
			struct EMEN_API Choice
			{
				/** @brief The place of its film. Read when share is above 0. */
				uint32_t film{0};
				/** @brief The share its film draws, in [0, 1]; the rest is marched. */
				float share{0.0F};
			};

			/**
			 * @brief Chooses for every explosion of a frame.
			 * @param candidates The explosions, each one once.
			 * @param volumeCount How many may stay volumes.
			 * @param now The time of the frame.
			 */
			void update (std::span< const Candidate > candidates, uint32_t volumeCount, std::chrono::steady_clock::time_point now) noexcept;

			/**
			 * @brief Returns what an explosion of the last update() is drawn with.
			 * @param blast A pointer to the explosion.
			 * @return Choice A volume for an unknown one.
			 */
			[[nodiscard]]
			Choice choiceOf (const Scenes::Component::BlastVolume * blast) const noexcept;

			/** @brief Forgets everything. */
			void
			clear () noexcept
			{
				m_entries.clear();
				m_order.clear();
			}

		private:

			/** @brief An explosion which was given a choice. */
			struct Entry
			{
				/**
				 * @brief Returns its size for the choice: its radius on screen, less out of view.
				 * @return float
				 */
				[[nodiscard]]
				float size () const noexcept;

				/**
				 * @brief Gives it the look of its choice: at once when it is new or when it has no film, faded otherwise.
				 * @param step How much of a fade the frame lasts, in [0, 1].
				 */
				void fade (float step) noexcept;

				Candidate candidate;
				/** @brief The size it had for the choice when it was given to its film: its radius on screen, less out of view. */
				float filmedSize{0.0F};
				float share{0.0F};
				bool isVolume{true};
				bool isNew{true};
				bool isSeen{true};
			};

			/**
			 * @brief Keeps the entries of the explosions which are there, adds the new ones, forgets the others.
			 * @param candidates The explosions, each one once.
			 */
			void track (std::span< const Candidate > candidates) noexcept;

			std::vector< Entry > m_entries;
			/* The entries, the largest ones first. Kept for its storage alone. */
			std::vector< uint32_t > m_order;
			std::chrono::steady_clock::time_point m_lastUpdate;
	};
}
