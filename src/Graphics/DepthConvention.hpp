/*
 * src/Graphics/DepthConvention.hpp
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
#include <cstdint>

/* Third-party inclusions. */
#include "volk.h"

namespace EmEn::Graphics
{
	/**
	 * @brief Which end of a depth buffer is the near plane.
	 *
	 * The engine holds TWO conventions (owner decision, 2026-12-27), and the view matrices of a target say which one is its own
	 * (ViewMatricesInterface::depthConvention()): the projection, the culling, the depth test, the depth bias and the clear
	 * value follow it. A shader is written for one of them.
	 *
	 * - A VIEW (the swap chain, the scene target, a render to texture, a probe, the bake of an imposter, the depth of the selection)
	 * is Reversed. Its perspective stores 1 / distance: a float keeps its precision near 0, so the far plane goes there. Under a
	 * near plane at 0.1 m and a view of 25 km, one step of a 32-bit float is 0.15 mm at 2 km and 0.5 mm at 10 km; it was 2.4 m and 59 m.
	 * Unreal Engine 5 and Unity do the same (TReversedZPerspectiveMatrix, UNITY_REVERSED_Z).
	 * - A SHADOW MAP is Conventional. The sun's is orthographic, its precision is even over its whole length, and a lamp reaches a
	 * short distance: a reversed range would bring them nothing.
	 *
	 * References: N. Reed, "Depth Precision Visualized", 2015; P. Upchurch, M. Desbrun, "Tightening the Precision of Perspective
	 * Rendering", Journal of Graphics Tools 16(1), 2012.
	 */
	enum class DepthConvention : uint8_t
	{
		/** @brief 0 at the near plane, 1 at the far one: a shadow map. */
		Conventional,
		/** @brief 1 at the near plane, 0 at the far one: a view. */
		Reversed
	};

	/** @brief The convention of every view. ⚠️ EMEN_VIEW_DEPTH_GLSL (Effects/Shared/ViewDepthGLSL.hpp) is written for it. */
	constexpr auto ViewDepthConvention{DepthConvention::Reversed};

	/** @brief The convention of every shadow map. ⚠️ Its samplers and its readers are written for it (LESS_OR_EQUAL, 1 = nothing occludes). */
	constexpr auto ShadowMapDepthConvention{DepthConvention::Conventional};

	/**
	 * @brief Returns the depth of the near plane.
	 * @param convention The convention of the buffer.
	 * @return float
	 */
	[[nodiscard]]
	constexpr
	float
	nearPlaneDepth (DepthConvention convention) noexcept
	{
		return convention == DepthConvention::Reversed ? 1.0F : 0.0F;
	}

	/**
	 * @brief Returns the depth of the far plane: what a buffer is cleared to, and what it holds where nothing was drawn.
	 * @param convention The convention of the buffer.
	 * @return float
	 */
	[[nodiscard]]
	constexpr
	float
	farPlaneDepth (DepthConvention convention) noexcept
	{
		return convention == DepthConvention::Reversed ? 0.0F : 1.0F;
	}

	/**
	 * @brief Returns the depth test which keeps a fragment as near as the one drawn, or nearer.
	 * @param convention The convention of the buffer.
	 * @return VkCompareOp
	 */
	[[nodiscard]]
	constexpr
	VkCompareOp
	nearestDepthCompareOp (DepthConvention convention) noexcept
	{
		return convention == DepthConvention::Reversed ? VK_COMPARE_OP_GREATER_OR_EQUAL : VK_COMPARE_OP_LESS_OR_EQUAL;
	}

	/**
	 * @brief Returns what a depth bias is multiplied by, for a positive one to push a surface AWAY from the viewer (RasterizationOptions::setDepthBias()).
	 * @param convention The convention of the buffer.
	 * @return float 1 or -1.
	 */
	[[nodiscard]]
	constexpr
	float
	depthBiasSign (DepthConvention convention) noexcept
	{
		return convention == DepthConvention::Reversed ? -1.0F : 1.0F;
	}

	/** @brief The two distances a projection matrix is built from: the one stored as the depth 0, and the one stored as 1. */
	struct DepthRange
	{
		/** @brief The distance which gives the depth 0: the near plane of Base::Math::Matrix's projections. */
		float atZero{0.0F};
		/** @brief The distance which gives the depth 1: their far plane. */
		float atOne{1.0F};
	};

	/**
	 * @brief Returns the distances to give to a projection matrix (Matrix::perspectiveProjection(), orthographicProjection()).
	 * @param convention The convention of the buffer.
	 * @param nearPlane The distance of the near plane, in metres.
	 * @param farPlane The distance of the far plane, in metres.
	 * @return DepthRange
	 */
	[[nodiscard]]
	constexpr
	DepthRange
	depthRange (DepthConvention convention, float nearPlane, float farPlane) noexcept
	{
		return convention == DepthConvention::Reversed ? DepthRange{.atZero = farPlane, .atOne = nearPlane} : DepthRange{.atZero = nearPlane, .atOne = farPlane};
	}
}
