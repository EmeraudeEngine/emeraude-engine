/*
 * src/Graphics/Material/EnvironmentReflection.hpp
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
#include <string>
#include <string_view>

/* Forward declarations. */
namespace EmEn::Saphir
{
	namespace Generator
	{
		class Abstract;
	}

	class AbstractVertexStage;
	class FragmentShader;
}

namespace EmEn::Graphics::Material::EnvironmentReflection
{
	/** @brief The variable generateReflection() declares: the environment the surface reflects (vec4). */
	constexpr auto SurfaceReflectionColor{"SurfaceReflectionColor"};

	/** @brief The roughness widened by the normal's variance in the pixel, the one the reflection reads (float). */
	constexpr auto SurfaceReflectionRoughness{"SurfaceReflectionRoughness"};

	/** @brief The position of the camera in the fragment stage (vec3, world space). */
	constexpr auto CameraWorldPosition{"CameraWorldPosition"};

	/**
	 * @brief Hands the position of the camera to the fragment stage.
	 * @note Once per vertex stage.
	 * @param generator A reference to the generator.
	 * @param vertexShader A reference to the vertex stage.
	 * @return bool
	 */
	[[nodiscard]]
	bool declareCameraPosition (Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & vertexShader) noexcept;

	/**
	 * @brief Hands the reflected direction to the fragment stage, as ShaderVariable::ReflectionTextureCoordinates: the low
	 * quality, without a normal per pixel.
	 * @note Once per vertex stage. Needs the world position and normal in the vertex stage.
	 * @param generator A reference to the generator.
	 * @param vertexShader A reference to the vertex stage.
	 * @return bool
	 */
	[[nodiscard]]
	bool declareReflectionCoordinates (Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & vertexShader) noexcept;

	/**
	 * @brief Declares the frame every environment consumer reads: `reflectionI`, `reflectionNormalRaw`, `reflectionNormal`.
	 * @note Once per fragment shader. Needs the world position and normal, declareCameraPosition(), and the world tangent
	 * frame with a normal.
	 * @param fragmentShader A reference to the fragment shader.
	 * @param normalVariable The variable of the tangent-space normal, empty for the geometric normal.
	 */
	void declareFrame (Saphir::FragmentShader & fragmentShader, std::string_view normalVariable) noexcept;

	/**
	 * @brief Declares SurfaceReflectionColor, read in the prefiltered environment of the frame (bindless).
	 * @note In high quality it declares the frame (declareFrame()). Below, it reads ShaderVariable::ReflectionTextureCoordinates,
	 * computed by the vertex stage.
	 * @pre generator.bindlessTexturesEnabled().
	 * @param generator A reference to the generator.
	 * @param fragmentShader A reference to the fragment shader.
	 * @param normalVariable The variable of the tangent-space normal, empty for the geometric normal.
	 * @param roughnessExpression The roughness of the surface.
	 * @return bool
	 */
	[[nodiscard]]
	bool generateReflection (const Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader, std::string_view normalVariable, const std::string & roughnessExpression) noexcept;
}
