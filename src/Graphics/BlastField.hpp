/*
 * src/Graphics/BlastField.hpp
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
#include <array>
#include <cstddef>

/* Local inclusions. */
#include "Math/Vector.hpp"

/* Forward declarations. */
namespace EmEn::Base::PixelFactory
{
	class EmissionRamp;
}

namespace EmEn::Graphics
{
	/**
	 * @brief The procedural explosion: how much soot stands at a point, how hot it is, and how the whole ages.
	 * @details A closed form of the time: nothing is simulated and nothing is remembered, so a blast can be drawn at any age, at any
	 * frame rate, and replayed. Two steps: @ref momentAt() gives the state of the whole at an age, @ref sample() the field at a
	 * point in that state. Every length is a share of the RADIUS of the ball at its fullest, every time a share of the natural time
	 * of its size (@ref naturalTime()), so a grenade and a missile share one formula.
	 * @note ⚠️ The march draws the GLSL twin (`emBlastField()`, Effects/Shared/BlastFieldGLSL.hpp): the same formulas and the same
	 * constants, one never changes without the other. This side gives the LIGHT the blast sends to the scene.
	 * @note The model. The ball bursts at once, then grows slowly and rises; a noise read in the direction of a point throws some
	 * parts farther, the jets; billows (the absolute value of a noise, K. Perlin, *An Image Synthesizer*, SIGGRAPH 1985) make its
	 * lobes; the turn of a vortex ring is undone before they are read, which rolls them inside out and draws the mushroom; a
	 * threshold which rises with the age tears the smoke apart.
	 * @note The unit of time follows the square root of the radius: the buoyant fireballs keep one Froude number (J. K. Hardee,
	 * D. O. Lee, W. B. Benedick, *Thermal Hazard from LNG Fireballs*, Combustion Science and Technology 17, 1978).
	 */
	class EMEN_API BlastField final
	{
		public:

			/** @brief How far the entity of a blast stands from the surface it bursts against, in radii: where the ball is once it has burst.
			 * ⚠️ Mirrored in the GLSL twin by the values it receives. */
			static constexpr float CentreHeight{0.58F};

			/** @brief The depth of a blast in the air: past everything it shows. */
			static constexpr float NoSurface{1.0e6F};

			/** @brief What the explosion looks like. Every quantity is a ratio: a scale never changes it. */
			struct EMEN_API Shape
			{
				/** @brief How fast the ball bursts: 1 fills it in about a tenth of a second for a radius of 4 m. */
				float violence{1.0F};
				/** @brief How many jets there are, over the usual number. */
				float jetCount{1.0F};
				/** @brief How far the jets go: 0 is a round ball. */
				float jetLength{1.0F};
				/** @brief How long the fire burns, over the usual time. */
				float fireDuration{1.0F};
				/** @brief How much brighter than the fire the first instant is. */
				float flash{45.0F};
				/** @brief The optical depth of one radius of smoke, once the ball has burst. */
				float opticalThickness{10.0F};
				/** @brief How long the smoke stays, over the usual time. */
				float smokeDuration{1.0F};
				/** @brief How much the smoke rolls and rises: 0 stays in place, 1 makes a mushroom. */
				float mushroom{1.0F};
				/** @brief How much dust is blown along the surface. */
				float dust{1.0F};
				/** @brief 1 against a surface: the jets leave it, a foot of smoke follows the ball, the dust flies along it. 0 in the air: a whole
				 * ball. */
				float groundContact{1.0F};
				/** @brief How far behind the surface it may still show, in radii: a hollow of the ground is filled, a wall hides what is behind it. */
				float depth{0.5F};
				/** @brief The unit normal of the surface, in world axes: up on a flat ground, and in the air. */
				Base::Math::Vector< 3, float > normal{0.0F, 1.0F, 0.0F};
				/** @brief What tells two explosions of the same shape apart. */
				float seed{0.0F};
			};

			/** @brief The state of the whole at an age. Lengths in radii, points from the one of the surface it bursts against. */
			struct EMEN_API Moment
			{
				/** @brief The radius of the ball; 0 when there is nothing left. */
				float radius{0.0F};
				/** @brief Its centre: thrown off the surface by the burst, then upward by its heat, whatever the surface. */
				Base::Math::Vector< 3, float > centre;
				/** @brief The turn of the vortex ring, in radians. */
				float roll{0.0F};
				/** @brief How hot the fire still is, in [0, 1]. */
				float heat{0.0F};
				/** @brief The brightness over the one of the fire: the flash of the first instant. */
				float flash{1.0F};
				/** @brief The optical depth of one radius at full density. */
				float opticalThickness{0.0F};
				/** @brief How much of the smoke is torn away. */
				float erosion{0.0F};
				/** @brief How much of the foot of smoke there is, in [0, 1]. */
				float stem{0.0F};
				/** @brief How far the billows have boiled, in cells. */
				float drift{0.0F};
				/** @brief How far the jets go. */
				float jets{0.0F};
				/** @brief How much the soot is still stretched by the burst, in [0, 1]. */
				float streaks{0.0F};
				/** @brief The radius of the ring of dust. */
				float ringRadius{0.0F};
				/** @brief How thick it is. */
				float ringWidth{0.0F};
				/** @brief How much dust it holds. */
				float dust{0.0F};
			};

			/** @brief The field at a point. */
			struct EMEN_API Sample
			{
				/** @brief How much soot, in [0, 1]. */
				float density{0.0F};
				/** @brief How hot, in [0, 1]. */
				float heat{0.0F};
			};

			/** @brief How the soot glows. */
			struct EMEN_API Glow
			{
				/** @brief The contrast of the ramp's luminance. */
				float contrast{1.0F};
				/** @brief The ramp's heat of the coldest soot. */
				float coldest{0.0F};
				/** @brief The ramp's heat of the hottest soot. */
				float hottest{1.0F};
			};

			/**
			 * @brief The light an explosion sends to the scene over its life, without its flash: measured once, read at every frame.
			 * @note It does not depend on the size, nor on the seed (measured on two of them).
			 */
			class EMEN_API LightCurve final
			{
				public:

					/** @brief How many ages are measured: closer to each other at the start. */
					static constexpr size_t KeyCount{16};

					/**
					 * @brief Constructs a curve which gives no light.
					 */
					LightCurve () noexcept = default;

					/**
					 * @brief Measures a curve.
					 * @note ⚠️ About 25 ms: on a loader's thread, or once at the first tick of a blast which was not prepared.
					 * @param shape A reference to the shape.
					 * @param glow A reference to how the soot glows.
					 * @param ramp A reference to the emission ramp.
					 */
					LightCurve (const Shape & shape, const Glow & glow, const Base::PixelFactory::EmissionRamp & ramp) noexcept;

					/**
					 * @brief Returns the light at an age, over the brightest of the curve.
					 * @param age The age, in natural times.
					 * @return Base::Math::Vector< 3, float > In linear sRGB, its luminance in [0, 1].
					 */
					[[nodiscard]]
					Base::Math::Vector< 3, float > at (float age) const noexcept;

					/**
					 * @brief Returns the greatest light, in a unit of its own: Σ emission × (radius)³, for an emission of 1.
					 * @return float 0 when the explosion shows no fire.
					 */
					[[nodiscard]]
					float
					brightest () const noexcept
					{
						return m_brightest;
					}

				private:

					std::array< Base::Math::Vector< 3, float >, KeyCount > m_keys{};
					float m_end{1.0F};
					float m_brightest{0.0F};
			};

			/**
			 * @brief Returns the unit of time of a size, in seconds: 1 for a radius of 4 m.
			 * @param radius The radius of the ball at its fullest, in metres.
			 * @return float
			 */
			[[nodiscard]]
			static float naturalTime (float radius) noexcept;

			/**
			 * @brief Returns how long there is something to draw, in natural times.
			 * @param shape A reference to the shape.
			 * @return float
			 */
			[[nodiscard]]
			static float duration (const Shape & shape) noexcept;

			/**
			 * @brief Returns the state of the explosion at an age.
			 * @param shape A reference to the shape.
			 * @param age The age, in natural times.
			 * @return Moment Empty (a radius of 0) before the first instant and past the last one.
			 */
			[[nodiscard]]
			static Moment momentAt (const Shape & shape, float age) noexcept;

			/**
			 * @brief Returns how far from its centre the ball and its jets may reach, in radii, whatever the noise does.
			 * @param moment A reference to the state.
			 * @return float
			 */
			[[nodiscard]]
			static float reachOf (const Moment & moment) noexcept;

			/**
			 * @brief Returns where the jets start from: next to the surface, or the centre in the air.
			 * @param shape A reference to the shape.
			 * @param moment A reference to the state.
			 * @return Base::Math::Vector< 3, float >
			 */
			[[nodiscard]]
			static
			Base::Math::Vector< 3, float >
			chargeOf (const Shape & shape, const Moment & moment) noexcept
			{
				return moment.centre * (1.0F - (0.90F * shape.groundContact));
			}

			/**
			 * @brief Returns how far behind the surface there is something, in radii; without a limit in the air.
			 * @param shape A reference to the shape.
			 * @return float
			 */
			[[nodiscard]]
			static
			float
			depthOf (const Shape & shape) noexcept
			{
				return shape.groundContact > 0.5F ? shape.depth : NoSurface;
			}

			/**
			 * @brief Returns how far from the axis the dust may reach, in radii; 0 without dust.
			 * @param moment A reference to the state.
			 * @return float
			 */
			[[nodiscard]]
			static float dustReachOf (const Moment & moment) noexcept;

			/**
			 * @brief Returns the soot at a point. The dust gives no light: only the GLSL twin holds it.
			 * @param point A reference to the point, in radii, from the one of the surface it bursts against, in world axes.
			 * @param shape A reference to the shape.
			 * @param moment A reference to the state.
			 * @return Sample
			 */
			[[nodiscard]]
			static Sample sample (const Base::Math::Vector< 3, float > & point, const Shape & shape, const Moment & moment) noexcept;
	};
}
