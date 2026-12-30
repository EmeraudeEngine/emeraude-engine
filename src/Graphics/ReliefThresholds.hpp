/*
 * src/Graphics/ReliefThresholds.hpp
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
#include <cmath>

/* Local inclusions for usages. */
#include "Graphics/Geometry/LODView.hpp"
#include "Math/Base.hpp"

namespace EmEn::Graphics
{
	/**
	 * @brief The most layers the march of a parallax reads: the compile-time bound of the generated loop, whichever
	 * material writes it (Material::StandardResource, Material::LayeredResource).
	 */
	constexpr auto ReliefMarchMaxLayers{64};
	/** @brief The bisection steps after the march of the layers: the crossing to 1/32 of a layer. */
	constexpr auto ReliefMarchRefinements{5};

	/**
	 * @brief When a relief is real geometry, parallax, or its normal map alone: sizes ON THE SCREEN, in pixels of the
	 * target drawn. The metres follow from the resolution, the field of view and the depth of the relief (reliefBand()).
	 * @note Chosen with the owner on pictures and on the screen (2026-12-25, a beach of ripples), not derived.
	 */
	struct ReliefThresholds
	{
		/** @brief The relief is all geometry where its depth covers this many pixels. */
		float geometryFull{4.0F};
		/** @brief No geometry left where its depth covers this many: the parallax carries all of it. Below geometryFull. */
		float geometryMinimum{2.0F};
		/** @brief No parallax left where its depth covers this many: the normal map alone. Below geometryMinimum. */
		float parallaxMinimum{1.0F};
		/** @brief The side of a triangle of the relief, seen from the front. */
		float triangleSize{8.0F};
		/** @brief The triangles one view may ask for, estimated: past it, they grow. The owner accepted 6e4 in a blind trial; this
		 * leaves a margin. */
		float triangleBudget{1.25e5F};
	};

	/**
	 * @brief The thresholds, in metres, for one view and one relief.
	 */
	struct ReliefBand
	{
		/** @brief The relief is all geometry closer than this. */
		float start{0.0F};
		/** @brief No geometry beyond this. 0: none at all. */
		float end{0.0F};
		/** @brief Side of a quad per metre of distance. */
		float quadPerMetre{0.0F};
	};

	/** @brief A relief and the surface that holds it, in metres (reliefBand()). */
	struct ReliefExtent
	{
		/** @brief The depth of the relief. */
		float depth{0.0F};
		/** @brief The farthest the surface can hold geometry: the band is shortened to it, never refused. */
		float reach{0.0F};
	};

	/**
	 * @brief Turns the thresholds into metres for one view.
	 * @param thresholds The thresholds, in pixels.
	 * @param view The view the relief is drawn for.
	 * @param extent The relief and the surface that holds it.
	 * @return ReliefBand Empty (no geometry) for a relief without depth or a view without perspective.
	 */
	[[nodiscard]]
	inline
	ReliefBand
	reliefBand (const ReliefThresholds & thresholds, const Geometry::LODView & view, const ReliefExtent & extent) noexcept
	{
		const auto pixels = extent.depth * view.pixelsAtOneMetre;

		if ( !std::isfinite(pixels) || pixels <= 0.0F || extent.reach <= 0.0F )
		{
			return {};
		}

		ReliefBand band;
		band.end = std::min(pixels / thresholds.geometryMinimum, extent.reach);
		band.start = band.end * (thresholds.geometryMinimum / thresholds.geometryFull);
		band.quadPerMetre = thresholds.triangleSize / view.pixelsAtOneMetre;

		/* The triangles of the band in view: the ground at a distance d is 2 d s wide (s = horizontalSlope) and its quads
		 * k d (k = quadPerMetre), so the sum of 2 × 2 d s / (k d)² over d is 4 s / k² × ln(end / nearest). The nearest is
		 * half a metre, an eye close to its ground. */
		constexpr auto Nearest{0.5F};
		const auto triangles = 4.0F * view.horizontalSlope / (band.quadPerMetre * band.quadPerMetre) * std::max(1.0F, Base::Math::logarithm(band.end / Nearest));

		/* The motion of the picture is not counted here: it takes triangles away past the foreground, where they are drawn
		 * (Graphics::distanceHardening()), and leaves the foreground at the size of the rest. */
		if ( triangles > thresholds.triangleBudget )
		{
			band.quadPerMetre *= std::sqrt(triangles / thresholds.triangleBudget);
		}

		return band;
	}
}
