/*
 * src/Graphics/ViewMatricesInterface.cpp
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

#include "ViewMatricesInterface.hpp"

/* STL inclusions. */
#include <cmath>

/* Local inclusions. */
#include "Graphics/DepthConvention.hpp"
#include "Math/Base.hpp"

namespace EmEn::Graphics
{
	using namespace Base::Math;

	float
	ViewMatricesInterface::computeNearPlane (float nearestObjectDistance, float fov, float aspectRatio) noexcept
	{
		/* nearPlane = nearestObjectDistance / sqrt(1 + tan(fov/2)² · (aspectRatio² + 1))
		 *
		 * ⚠️ An aspectRatio of 1 reduces the bracket to 2, which is exactly what the cube-face and
		 * spot-light call sites used to write by hand — so passing 1 reproduces them bit for bit.
		 * This function replaced four copies of this expression; do not inline it again. */
		const auto tanHalfFov = std::tan(Radian(fov) * 0.5F);
		const auto tanSquared = tanHalfFov * tanHalfFov;
		const auto aspectTerm = (aspectRatio * aspectRatio) + 1.0F;

		return nearestObjectDistance / std::sqrt(1.0F + (tanSquared * aspectTerm));
	}

	std::array< Vector< 3, float >, 8 >
	ViewMatricesInterface::computeFrustumCornersWorld (const Matrix< 4, float > & inverseViewProjection, DepthConvention depthConvention) noexcept
	{
		/* NDC cube corners (Vulkan clip space: x,y in [-1,1], z in [0,1]).
		 * Order: near-bottom-left, near-bottom-right, near-top-right, near-top-left,
		 *		far-bottom-left, far-bottom-right, far-top-right, far-top-left */
		const auto nearDepth = nearPlaneDepth(depthConvention);
		const auto farDepth = farPlaneDepth(depthConvention);

		const std::array< Vector< 4, float >, 8 > ndcCorners{{
			/* Near plane */
			Vector< 4, float >{-1.0F, -1.0F, nearDepth, 1.0F}, /* near-bottom-left */
			Vector< 4, float >{ 1.0F, -1.0F, nearDepth, 1.0F}, /* near-bottom-right */
			Vector< 4, float >{ 1.0F,  1.0F, nearDepth, 1.0F}, /* near-top-right */
			Vector< 4, float >{-1.0F,  1.0F, nearDepth, 1.0F}, /* near-top-left */
			/* Far plane */
			Vector< 4, float >{-1.0F, -1.0F, farDepth, 1.0F}, /* far-bottom-left */
			Vector< 4, float >{ 1.0F, -1.0F, farDepth, 1.0F}, /* far-bottom-right */
			Vector< 4, float >{ 1.0F,  1.0F, farDepth, 1.0F}, /* far-top-right */
			Vector< 4, float >{-1.0F,  1.0F, farDepth, 1.0F}  /* far-top-left */
		}};

		std::array< Vector< 3, float >, 8 > worldCorners;

		for ( size_t i = 0; i < 8; ++i )
		{
			/* Transform from NDC to world space. */
			Vector< 4, float > worldPos = inverseViewProjection * ndcCorners[i];

			/* Perspective divide. */
			if ( worldPos.w() != 0.0F )
			{
				worldPos /= worldPos.w();
			}

			worldCorners[i] = Vector< 3, float >{worldPos.x(), worldPos.y(), worldPos.z()};
		}

		return worldCorners;
	}
}
