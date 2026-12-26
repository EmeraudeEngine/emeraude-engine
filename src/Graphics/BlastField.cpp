/*
 * src/Graphics/BlastField.cpp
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

#include "BlastField.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <span>
#include <vector>

/* Local inclusions. */
#include "Graphics/CombustionGrid.hpp"
#include "Graphics/FlameField.hpp"
#include "Math/Base.hpp"
#include "PixelFactory/EmissionRamp.hpp"

namespace EmEn::Graphics
{
	using namespace Base;
	using namespace Base::Math;

	namespace
	{
		/** @brief The radius the natural time is 1 second for, in metres. */
		constexpr auto ReferenceRadius{4.0F};

		/** @brief What the lobes reach at the most, over the radius of the ball. ⚠️ Mirrored. */
		constexpr auto LobeReach{1.5F};
		/** @brief What the jets add at the most, over their length. ⚠️ Mirrored. */
		constexpr auto JetReach{1.05F};
		/** @brief The dust below which there is none. */
		constexpr auto LeastDust{0.004F};

		/** @brief The ages of the smoke, in natural times, for a duration of 1. */
		constexpr auto SmokeEnd{2.6F};

		/** @brief The points an explosion is measured on. */
		constexpr CombustionGrid::Size Grid{.width = 20, .height = 20, .depth = 20};
		/** @brief The seeds it is measured with: the mean of them stands for every seed. */
		constexpr std::array< float, 2 > MeasuredSeeds{1.7F, 5.3F};

		/** @brief GLSL's smoothstep(). */
		[[nodiscard]]
		float
		smoothStep (float low, float high, float value) noexcept
		{
			const auto t = std::clamp((value - low) / (high - low), 0.0F, 1.0F);

			return t * t * (3.0F - (2.0F * t));
		}

		/** @brief Returns how far a value which starts at 0 has come toward 1, after a time counted in its own delays. */
		[[nodiscard]]
		float
		approach (float delays) noexcept
		{
			return 1.0F - exponential(-delays);
		}

		/** @brief Returns the luminance of a light, in linear sRGB (Rec. 709). */
		[[nodiscard]]
		float
		luminanceOf (const Vector< 3, float > & light) noexcept
		{
			return (light[X] * 0.2126F) + (light[Y] * 0.7152F) + (light[Z] * 0.0722F);
		}

		/**
		 * @brief Returns the way the heat carries the ball: up, along the surface where it hangs over (a ceiling keeps the ball under it).
		 * @param shape A reference to the shape.
		 * @return Vector< 3, float > A unit vector, or shorter under a surface.
		 */
		[[nodiscard]]
		Vector< 3, float >
		climbOf (const BlastField::Shape & shape) noexcept
		{
			const Vector< 3, float > upward{0.0F, 1.0F, 0.0F};

			return upward - (shape.normal * (std::min(shape.normal[Y], 0.0F) * shape.groundContact));
		}

		/** @brief Returns the middle of a step, in [-1, 1]. */
		[[nodiscard]]
		float
		middleOf (size_t step, size_t count) noexcept
		{
			return (((static_cast< float >(step) + 0.5F) / static_cast< float >(count)) * 2.0F) - 1.0F;
		}

		/**
		 * @brief Returns the light which leaves the explosion in one state, without its flash, in Σ × (radius)³.
		 * @param points The points, reused from one state to the next.
		 * @param shape A reference to the shape.
		 * @param moment A reference to the state.
		 * @param glow A reference to how the soot glows.
		 * @param ramp A reference to the emission ramp.
		 * @return Vector< 3, float >
		 */
		[[nodiscard]]
		Vector< 3, float >
		leavingLight (std::vector< CombustionGrid::Point > & points, const BlastField::Shape & shape, const BlastField::Moment & moment, const BlastField::Glow & glow, const PixelFactory::EmissionRamp & ramp) noexcept
		{
			std::ranges::fill(points, CombustionGrid::Point{});

			/* The longest jets hold little of the light: the box cuts them, and keeps its points for the ball. */
			const auto half = moment.radius * 1.35F * (1.0F + (0.5F * std::min(moment.jets, 1.0F)));

			auto point = points.begin();

			for ( size_t z = 0; z < Grid.depth; ++z )
			{
				for ( size_t y = 0; y < Grid.height; ++y )
				{
					for ( size_t x = 0; x < Grid.width; ++x, ++point )
					{
						const auto place = moment.centre + (Vector< 3, float >{middleOf(x, Grid.width), middleOf(y, Grid.height), middleOf(z, Grid.depth)} * half);

						/* The surface hides what is behind it. */
						if ( shape.groundContact > 0.5F && Vector< 3, float >::dotProduct(place, shape.normal) < 0.0F )
						{
							continue;
						}

						const auto field = BlastField::sample(place, shape, moment);

						if ( field.density > 0.0F )
						{
							point->density = field.density;
							point->light = ramp.at(glow.coldest + ((glow.hottest - glow.coldest) * field.heat)).radiance(glow.contrast) * (field.density * smoothStep(0.0F, 0.1F, field.heat));
						}
					}
				}
			}

			const auto step = moment.opticalThickness * 2.0F * half / static_cast< float >(Grid.width);

			return CombustionGrid::leavingLight(points, Grid, {.x = step, .y = step, .z = step}) * (moment.opticalThickness * 8.0F * half * half * half);
		}
	}

	BlastField::LightCurve::LightCurve (const Shape & shape, const Glow & glow, const PixelFactory::EmissionRamp & ramp) noexcept
		: m_end{1.5F * shape.fireDuration}
	{
		std::vector< CombustionGrid::Point > points(Grid.width * Grid.height * Grid.depth);

		size_t index = 0;

		for ( auto & key : m_keys )
		{
			const auto share = static_cast< float >(index++) / static_cast< float >(KeyCount - 1);

			/* The last key stays dark: the fire is out. */
			if ( index == KeyCount )
			{
				break;
			}

			for ( const auto seed : MeasuredSeeds )
			{
				auto measured = shape;
				measured.seed = seed;

				key += leavingLight(points, measured, momentAt(measured, m_end * share * share), glow, ramp) / static_cast< float >(MeasuredSeeds.size());
			}

			m_brightest = std::max(m_brightest, luminanceOf(key));
		}
	}

	Vector< 3, float >
	BlastField::LightCurve::at (float age) const noexcept
	{
		if ( !(age >= 0.0F) || age >= m_end || m_brightest <= 0.0F )
		{
			return {};
		}

		const auto position = std::sqrt(age / m_end) * static_cast< float >(KeyCount - 1);
		const auto key = std::min(static_cast< size_t >(position), KeyCount - 2);
		const auto & before = *std::next(m_keys.begin(), static_cast< std::ptrdiff_t >(key));
		const auto & after = *std::next(m_keys.begin(), static_cast< std::ptrdiff_t >(key + 1));

		return (before + ((after - before) * (position - static_cast< float >(key)))) / m_brightest;
	}

	float
	BlastField::naturalTime (float radius) noexcept
	{
		return std::sqrt(std::max(radius, 0.0F) / ReferenceRadius);
	}

	float
	BlastField::duration (const Shape & shape) noexcept
	{
		/* Never shorter than the fire. */
		return std::max(SmokeEnd * shape.smokeDuration, shape.fireDuration);
	}

	BlastField::Moment
	BlastField::momentAt (const Shape & shape, float age) noexcept
	{
		/* NOTE: A NaN is out too. */
		if ( !(age >= 0.0F) || age >= duration(shape) )
		{
			return {};
		}

		const auto burst = approach(age * shape.violence / 0.040F);
		const auto smokeAge = age / shape.smokeDuration;
		const auto rise = shape.mushroom * 1.05F * age * age / (1.0F + (1.7F * age));
		const auto contact = shape.groundContact;

		Moment moment;
		moment.radius = 0.12F + (0.80F * burst) + (0.34F * approach(age / 0.55F));
		moment.centre = (shape.normal * ((CentreHeight * (1.0F - contact)) + ((0.34F + (0.24F * burst)) * contact))) + (climbOf(shape) * rise);
		moment.roll = 1.25F * shape.mushroom * approach(1.3F * age * age);
		moment.heat = exponential(-power(age / (0.60F * shape.fireDuration), 1.2F));
		moment.flash = 1.0F + (shape.flash * exponential(-age * shape.violence / 0.022F));
		moment.opticalThickness = shape.opticalThickness / power(moment.radius, 1.5F) * (1.0F - smoothStep(0.7F, SmokeEnd, smokeAge));
		moment.erosion = 0.95F * smoothStep(0.35F, 2.5F, smokeAge);
		moment.stem = smoothStep(0.05F, 0.5F, age) * contact * std::min(shape.mushroom, 1.0F);
		moment.drift = 0.16F * age;
		moment.jets = shape.jetLength * burst;
		moment.streaks = 1.0F - smoothStep(0.06F, 0.32F, age * shape.violence);
		moment.ringRadius = 2.75F * approach(age * shape.violence / 0.13F);
		moment.ringWidth = 0.09F + (0.30F * approach(age / 0.4F));

		if ( const auto dust = shape.dust * contact * exponential(-smokeAge / 0.42F) * smoothStep(0.0F, 0.03F, age); dust > LeastDust )
		{
			moment.dust = dust;
		}

		return moment;
	}

	float
	BlastField::reachOf (const Moment & moment) noexcept
	{
		return moment.radius * LobeReach * (1.0F + (JetReach * moment.jets));
	}

	float
	BlastField::dustReachOf (const Moment & moment) noexcept
	{
		return moment.dust > 0.0F ? (1.23F * moment.ringRadius) + (1.14F * moment.ringWidth) : 0.0F;
	}

	BlastField::Sample
	BlastField::sample (const Vector< 3, float > & point, const Shape & shape, const Moment & moment) noexcept
	{
		if ( moment.radius <= 0.0F )
		{
			return {};
		}

		if ( Vector< 3, float >::dotProduct(point, shape.normal) < -depthOf(shape) )
		{
			return {};
		}

		/* From the centre: upright for what the heat does, along the normal for what the surface does. The side which faces the surface is
		 * flattened. */
		const auto fromCentre = point - moment.centre;
		const auto across = std::sqrt((fromCentre[X] * fromCentre[X]) + (fromCentre[Z] * fromCentre[Z]));
		const auto above = fromCentre[Y];
		const auto pressed = std::min(Vector< 3, float >::dotProduct(fromCentre, shape.normal), 0.0F);
		const auto distance = std::sqrt((across * across) + (1.05F * above * above) + (0.30F * shape.groundContact * pressed * pressed)) / moment.radius;

		if ( distance > LobeReach * (1.0F + (JetReach * moment.jets)) )
		{
			return {};
		}

		/* 1. The jets: the direction from the charge decides how far the fire is thrown. */
		const auto fromCharge = point - chargeOf(shape, moment);
		const auto direction = fromCharge / std::max(fromCharge.length(), 1.0e-4F);
		const Vector< 3, float > turn{shape.seed * 1.7F, shape.seed * 0.9F, shape.seed * 2.3F};
		const auto wideJets = FlameField::noiseAt((direction * (0.62F * shape.jetCount)) + turn)[0];
		const auto fineJets = FlameField::noiseAt((direction * (1.55F * shape.jetCount)) + turn)[1];
		const auto thrown = (power(std::clamp((wideJets - 0.48F) / 0.36F, 0.0F, 1.0F), 1.4F) * 0.75F) + (power(std::clamp((fineJets - 0.56F) / 0.32F, 0.0F, 1.0F), 1.6F) * 0.85F);
		const auto upward = 1.0F - (shape.groundContact * (1.0F - smoothStep(-0.35F, 0.15F, Vector< 3, float >::dotProduct(direction, shape.normal))));
		const auto ball = distance / (1.0F + (moment.jets * std::min(JetReach, 1.25F * approach(thrown)) * upward));

		/* 2. The foot of smoke, from the surface to the ball, joined to it. */
		auto foot = 9.0F;

		const auto stemLength = moment.centre.length();
		const auto stemAxis = moment.centre / std::max(stemLength, 1.0e-4F);

		if ( const auto along = Vector< 3, float >::dotProduct(point, stemAxis); along < stemLength )
		{
			const auto width = ((0.30F + (0.12F * sine((along * 2.1F) + 1.0F))) * (0.55F + (0.45F * moment.radius))) + (0.12F * (1.0F - smoothStep(0.0F, 0.5F, along)));

			foot = ((point - (stemAxis * along)).length() / std::max(width, 0.05F) * 0.8F) + ((1.0F - moment.stem) * 2.0F) + (3.0F * (1.0F - smoothStep(-0.5F, -0.1F, along)));
		}

		constexpr auto Blend{0.25F};

		const auto share = std::clamp(0.5F + (0.5F * (foot - ball) / Blend), 0.0F, 1.0F);
		const auto base = foot + ((ball - foot) * share) - (Blend * share * (1.0F - share));

		if ( base > LobeReach )
		{
			return {};
		}

		/* 3. The roll: the turn of a vortex ring, undone. */
		const auto core = 0.58F * moment.radius;
		const auto fromCore = across - core;
		const auto aboveCore = above + (0.05F * moment.radius);
		const auto angle = moment.roll * exponential(-((fromCore * fromCore) + (aboveCore * aboveCore)) / (moment.radius * moment.radius * 0.30F));
		const auto cosAngle = cosine(angle);
		const auto sinAngle = sine(angle);
		const auto rolledAcross = core + (fromCore * cosAngle) - (aboveCore * sinAngle);
		const auto rolledAbove = (fromCore * sinAngle) + (aboveCore * cosAngle);
		const auto scale = rolledAcross / (std::max(across, 1.0e-4F) * moment.radius);
		const Vector< 3, float > rolled{
			(fromCentre[X] * scale) + (shape.seed * 1.31F),
			(rolledAbove / moment.radius) + (shape.seed * 2.17F) - moment.drift,
			(fromCentre[Z] * scale) + (shape.seed * 0.73F)
		};

		/* 4. The billows. */
		const auto bend = FlameField::noiseAt(rolled * 0.75F);
		const auto bent = rolled + Vector< 3, float >{(bend[0] - 0.5F) * 0.45F, (bend[1] - 0.5F) * 0.45F, (bend[0] - bend[1]) * 0.32F};
		const auto large = FlameField::noiseAt(bent * 1.35F);
		const auto medium = FlameField::noiseAt((bent * 3.1F) + Vector< 3, float >{0.3F, 0.7F, 0.1F});
		const auto finest = FlameField::noiseAt((bent * 6.7F) + Vector< 3, float >{0.1F, 0.2F, 0.9F});
		const auto largeBillow = std::abs((2.0F * large[0]) - 1.0F);
		const auto mediumBillow = std::abs((2.0F * medium[0]) - 1.0F);
		const auto smallBillow = std::abs((2.0F * finest[1]) - 1.0F);
		auto lobes = 0.62F + (0.62F * largeBillow) + (0.30F * mediumBillow) + (0.13F * smallBillow);

		/* 5. Stretched by the burst, at first. */
		if ( moment.streaks > 0.0F )
		{
			const auto wide = FlameField::noiseAt((direction * 2.1F) + (turn * 1.3F) + Vector< 3, float >{distance * 0.35F, 0.0F, distance * 0.2F})[0];
			const auto fine = FlameField::noiseAt((direction * 5.2F) + (turn * 0.7F) + Vector< 3, float >{0.0F, distance * 0.7F, 0.0F})[1];

			lobes += (0.55F + (0.85F * wide) + (0.35F * fine) - lobes) * moment.streaks;
		}

		const auto depth = lobes - base - (moment.erosion * (0.35F + (0.9F * medium[1])));

		if ( depth <= 0.0F )
		{
			return {};
		}

		/* 6. Hot inside and in the folds, soot on the faces of the lobes. */
		const auto heat = (moment.heat * (0.62F + (0.75F * std::min(depth, 0.8F)) + (0.55F * (large[1] - 0.5F)) + (0.35F * (0.35F - mediumBillow)))) - (0.10F * (1.0F - moment.heat)) + (0.25F * moment.streaks);

		return {
			.density = smoothStep(0.0F, 0.16F, depth) * (0.55F + (0.45F * large[1])),
			.heat = std::clamp(heat, 0.0F, 1.0F)
		};
	}
}
