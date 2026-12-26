/*
 * src/Graphics/FlameField.hpp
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
#include <chrono>
#include <cstdint>
#include <span>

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
	 * @brief The procedural flame: how much soot glows at a point of its box, and how hot it is.
	 * @details A flame is one field, read twice: by the march which draws it (its GLSL twin, `emFlameField()` of
	 * Effects/Shared/FlameFieldGLSL.hpp) and here, by whoever needs its LIGHT — the emission a luminous power asks for, and the
	 * power the companion light gives off at this very moment, so that it flickers with the picture and not beside it.
	 * @note ⚠️ The two twins hold the same formulas and the same constants: one never changes without the other.
	 * @note The model, from the foot to the tip, every length in widths of the flame: curls displace the point, more and more with
	 * the height; a slow noise gives each column its own height, the tongues; an envelope narrows as the air is drawn in; folds
	 * stretched by the rise tear it; and the soot glows in thin sheets around an almost empty middle. After the profile and the
	 * displaced noise of A. R. Fuller, H. Krishnan, K. Mahrous, B. Hamann, K. I. Joy, *Real-time Procedural Volumetric Fire*,
	 * I3D 2007; the empty middle is the unburnt fuel of D. Q. Nguyen, R. Fedkiw, H. W. Jensen, *Physically Based Modeling and
	 * Animation of Fire*, SIGGRAPH 2002.
	 */
	class EMEN_API FlameField final
	{
		public:

			/** @brief The edge of the tiling noise, in voxels. ⚠️ Mirrored in the GLSL twin. */
			static constexpr uint32_t NoiseSize{64};
			/** @brief The cells of the noise over its edge: its period. ⚠️ Mirrored in the GLSL twin. */
			static constexpr uint32_t NoiseCells{4};
			/** @brief The channels of the noise: two fields which know nothing of each other. */
			static constexpr uint32_t NoiseChannels{2};

			/** @brief The height of the box over the height of the flame: the longest tongues pass its mean height. ⚠️ Mirrored. */
			static constexpr float HeightMargin{1.2F};

			/** @brief The two channels of the noise at a point, in [0, 1]. */
			using Noise = std::array< float, NoiseChannels >;

			/** @brief What the flame looks like. Every quantity is a ratio: a scale never changes it. */
			struct Shape
			{
				/** @brief The height of the flame over its width. */
				float aspect{1.6F};
				/** @brief How far the curls carry the tip, in widths. */
				float turbulence{0.3F};
				/** @brief How many tongues cross the width. */
				float tongues{2.3F};
				/** @brief How many folds cross the width. */
				float folds{2.6F};
				/** @brief How deep the folds tear the flame. */
				float tearing{1.15F};
				/** @brief How empty the middle is, in [0, 1]. */
				float hollowness{0.8F};
			};

			/** @brief How far the noises have risen, in cells, each one folded on the period of the noise. */
			struct Phases
			{
				/** @brief The tongues' phase; the curls ride twice as fast. */
				float rise{0.0F};
				/** @brief The folds' phase; the fine ones ride twice as fast. */
				float folds{0.0F};
			};

			/** @brief What makes a flame rise. */
			struct Rise
			{
				/** @brief The speed, in widths of the flame per second. ⚠️ A constant: it multiplies the whole time, so a speed which
				 * slides makes the flame race. */
				float widthsPerSecond{0.0F};
				/** @brief Shape::folds. */
				float folds{0.0F};
				/** @brief What tells two flames of the same shape apart. */
				float seed{0.0F};
			};

			/** @brief The field at a point. */
			struct Sample
			{
				/** @brief How much soot, in [0, 1]. */
				float density{0.0F};
				/** @brief How hot, in [0, 1]: from the coldest to the hottest the flame shows. */
				float heat{0.0F};
			};

			/** @brief How the flame glows. */
			struct Glow
			{
				/** @brief The contrast of the ramp's luminance. */
				float contrast{1.0F};
				/** @brief The ramp's heat of the coldest soot. */
				float coldest{0.0F};
				/** @brief The ramp's heat of the hottest soot. */
				float hottest{1.0F};
				/** @brief The optical depth of one width of soot at full density: what the flame hides of its own light. */
				float opticalThickness{0.0F};
			};

			/**
			 * @brief Returns the noise the flame is made of, as the volume texture holds it: NoiseSize³ voxels of NoiseChannels bytes.
			 * @note Grown once, on the first call, by the calling thread; never changed after [THREAD-SAFE].
			 * @return std::span< const uint8_t >
			 */
			[[nodiscard]]
			static std::span< const uint8_t > noiseVoxels () noexcept;

			/**
			 * @brief Returns the noise at a point, as the trilinear, repeating sampler of the shaders reads its finest level [THREAD-SAFE].
			 * @param cells A reference to the point, in cells.
			 * @return Noise
			 */
			[[nodiscard]]
			static Noise noiseAt (const Base::Math::Vector< 3, float > & cells) noexcept;

			/**
			 * @brief Returns the apparent speed of the flames of a fire, in metres per second.
			 * @note It follows the square root of the size, as the pulsation of real fires does: a bonfire is slower than a candle for
			 * its size (A. Hamins, J. C. Yang, T. Kashiwagi, *An Experimental Investigation of the Pulsation Frequency of Flames*,
			 * 24th Symposium on Combustion, 1992).
			 * @param height The height of the flame, in metres.
			 * @return float
			 */
			[[nodiscard]]
			static float naturalSpeed (float height) noexcept;

			/**
			 * @brief Returns how far the noises have risen at a time.
			 * @note A PRODUCT of the time, never an accumulation: it keeps its precision for hours.
			 * @param time The time.
			 * @param flame A reference to what makes the flame rise.
			 * @return Phases
			 */
			[[nodiscard]]
			static Phases phasesAt (std::chrono::nanoseconds time, const Rise & flame) noexcept;

			/**
			 * @brief Returns the field at a point of the box.
			 * @param box A reference to the point, in [-1, 1] on every axis: Y up, the foot of the flame on the bottom face.
			 * @param shape A reference to the shape.
			 * @param phases A reference to the phases.
			 * @return Sample
			 */
			[[nodiscard]]
			static Sample sample (const Base::Math::Vector< 3, float > & box, const Shape & shape, const Phases & phases) noexcept;

			/**
			 * @brief Returns the mean light a point of the box sends out of the flame, for an emission of 1.
			 * @details The mean over the box of density × ramp, less what the flame hides of its own light (the mean of the six axes).
			 * Multiplied by the volume of the box, by 4π and by the emission, it is the luminous power of the flame.
			 * @note 16 × 20 × 16 points, about 0.2 ms. Against 48 × 64 × 48 points over 4 s of a wood fire: the same mean within 1 %,
			 * 10 % off at a given moment. Half the points on each axis cost 6 times less and flicker on their own, a power 3 times
			 * higher from one tick to the next: never thinner to go faster, but less often (FlameVolume, 10 times a second).
			 * @param shape A reference to the shape.
			 * @param phases A reference to the phases.
			 * @param glow A reference to how the flame glows.
			 * @param ramp A reference to the emission ramp.
			 * @return Base::Math::Vector< 3, float > In linear sRGB: its luminance is the mean, its hue the flame's as a whole.
			 */
			[[nodiscard]]
			static Base::Math::Vector< 3, float > meanLight (const Shape & shape, const Phases & phases, const Glow & glow, const Base::PixelFactory::EmissionRamp & ramp) noexcept;
	};
}
