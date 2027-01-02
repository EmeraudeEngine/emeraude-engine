/*
 * src/Graphics/Material/SurfaceProgram.hpp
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
#include <string>
#include <string_view>

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics::Material
	{
		class AbstractSurface;
	}

	namespace Saphir
	{
		class AbstractVertexStage;
		class FragmentShader;
		class LightGenerator;

		namespace Generator
		{
			class Abstract;
		}
	}
}

/**
 * @brief What takes the result of a material's surface function to the lighting, for every material which has one.
 * @note A surface function is `void surface (in SurfaceInput i, inout Surface s)`: it reads what it asked of the
 * geometry (SurfaceInput) and answers what the surface is at that pixel (Surface). Who writes it differs: the author
 * of a file for Material::ShaderResource, the engine for Material::LayeredResource. What surrounds it does not, and
 * lives here once (owner, 2026-12-29, "Fonctions partagées"): the two structures, what is asked of the vertex stage,
 * the call, the bounds of the answer, its hand-over to the light generator and the environment reflection.
 * @note Unreal Engine 5: the material attributes every material graph ends in, compiled by one translator. Unity HDRP:
 * the SurfaceData Lit and LayeredLit both fill, lit by the same includes.
 * @note Everything here runs while a program is generated (a resource pool thread or the render thread, never per
 * frame) and writes GLSL text only.
 */
namespace EmEn::Graphics::Material::SurfaceProgram
{
	/* The variables the light generator reads: names, never expressions (it appends swizzles to them). */
	constexpr auto SurfaceAlbedo{"SurfaceAlbedoColor"};
	constexpr auto SurfaceRoughness{"SurfaceRoughness"};
	constexpr auto SurfaceMetalness{"SurfaceMetalness"};
	constexpr auto SurfaceNormal{"SurfaceNormalVector"};
	constexpr auto SurfaceAmbientOcclusion{"SurfaceAmbientOcclusion"};
	constexpr auto SurfaceEmissive{"SurfaceEmissiveColor"};
	constexpr auto SurfaceEmissiveAmount{"SurfaceEmissiveAmount"};
	constexpr auto SurfaceOpacity{"SurfaceOpacityAmount"};

	/** @brief The call of surface() once 'emInput' is filled, and what it finds in 's': the defaults of a Surface. */
	constexpr auto SurfaceCall{"Surface emSurface = Surface(vec3(0.5), 1.0, vec3(0.0, 0.0, 1.0), 0.5, 0.0, 1.0, vec3(0.0), EmDefaultReactive); surface(emInput, emSurface);"};

	/** @brief The member of the surface the reactive mask of the temporal anti-aliasing reads. */
	constexpr auto SurfaceReactive{"emSurface.reactive"};

	/**
	 * @brief What 's.reactive' holds when surface() does not write it: how much the temporal anti-aliasing distrusts its
	 * history on a material that animates with the time.
	 * @note 0.49 (owner, 2026-12-24, on a measurement: graphics doc 46): the largest GRADED request — less history, no
	 * mark for the next frame (the mark starts above 0.5, Effects/Resolve/TAA.cpp) — the value a directional light writes
	 * over the caustics of a sea. At 0 a scrolling pattern lost its contrast (90 against 147); at 1 the still parts of the
	 * material lost their anti-aliasing. An author writes 0 where nothing moves. GLSL text: a number through
	 * std::to_string() follows the locale.
	 */
	constexpr std::string_view DefaultReactive{"0.49"};

	/** @brief What a surface function can ask for, one bit each. */
	enum class Requirement : uint16_t
	{
		UV = 1U << 0U,
		UV1 = 1U << 1U,
		TangentSpace = 1U << 2U,
		WorldPosition = 1U << 3U,
		WorldNormal = 1U << 4U,
		VertexColor = 1U << 5U,
		ViewDirection = 1U << 6U,
		Time = 1U << 7U,
		PerceptualQualityFactor = 1U << 8U,
		ViewSize = 1U << 9U,
		/**
		 * @brief The four masks the surface under the material gives at the pixel (Geometry::HeightfieldMasks), from 0
		 * to 1: 'i.masks'. Zeros on a geometry which gives none (a mesh, an ocean, a terrain loaded without masks) and
		 * in a shadow map.
		 */
		SurfaceMasks = 1U << 10U,
		/**
		 * @brief The tangent frame of the geometry at the pixel, in the world: 'i.tangentFrame', a mat3 whose columns are
		 * the tangent, the bitangent and the normal, each of length 1 (on a heightfield, the frame rebuilt per pixel).
		 * 'i.tangentFrame * v' takes a tangent-space vector to the world, 'transpose(i.tangentFrame) * v' a world vector
		 * to the tangent space 'Surface.normal' is written in: what a normal computed in the world needs (a triplanar
		 * projection). The geometry must give a tangent space. Owner decision, 2026-12-29.
		 */
		TangentFrame = 1U << 11U,
		/**
		 * @brief The sea of the scene: 'i.sea', a vec2 whose x is the level of the sea at rest (the world Y, in metres) and
		 * whose y is 1 with a sea, 0 without (x is then 0 and means nothing). 'i.worldPosition.y - i.sea.x' is the height
		 * above the water, what the term "HeightAboveWater" of a layered material measures. The same in every view of a
		 * frame, a shadow map and a probe included. Owner decision, 2026-12-29 ("niveau donné par la scène").
		 */
		SeaLevel = 1U << 12U,
		/**
		 * @brief The waves of that sea, as four functions the surface function may call (owner decision, 2026-12-29:
		 * "Une fonction moteur partagée" — what they read is what the caustics' light path reads,
		 * Graphics::SeaWavesGLSL):
		 *  - 'vec3 emSeaWeightsAt(vec2 xz)': what the water keeps of each wave cascade over a world XZ, 1 in the open
		 *    sea and its sheltered share where the land shelters it (ONE texture read); zeros for a sea at rest or none;
		 *  - 'float emSeaWaveHeight(vec3 weights)': the root-mean-square height of the waves there, in metres (no
		 *    read): 3 times it bounds what the surface reaches above its level, 99.7 % of the time;
		 *  - 'float emSeaOpenWaveHeight()': the same in the open sea, the most emSeaWaveHeight() answers (no read):
		 *    what bounds a branch before the weights are read;
		 *  - 'float emSeaRiseAt(vec2 xz, vec3 weights)': how far the surface stands above its level at rest over that
		 *    XZ at this instant, in metres (THREE texture reads for each cascade the sea's mesh draws, six by default: call it inside a
		 *    branch which needs it).
		 * @note They read the bindless table: in a program without it (an unlit instance) the sea is at rest for them.
		 */
		SeaWaves = 1U << 13U,
		/**
		 * @brief How far the relief of a mesh-shading surface moved the pixel: 'i.reliefOffset', a vec3 in the world, in
		 * metres; 'i.worldPosition + i.reliefOffset' is the place on the surface BEFORE its relief, where the mesh
		 * stage read that relief (Interface::generateSurfaceDisplacementCode()). Zero on any other geometry, in a
		 * program without mesh stage, and for a material whose mesh stage hands nothing
		 * (Interface::pixelsReadSurfaceReliefOffset()). What a triplanar layer of a layered material is read at.
		 */
		ReliefOffset = 1U << 14U,
		/**
		 * @brief What a surface function needs to draw a relief by a parallax where the geometry does not: two members.
		 *  - 'i.relief', a vec4: x, the share of a relief the GEOMETRY does not draw at the pixel, from 0 to 1 (1 on a
		 *    surface without displaced geometry; on a terrain's detail window, what the band of the view leaves,
		 *    Graphics::reliefBand(); 0 on any other mesh-shading surface, whose geometry draws the whole relief);
		 *    y, how many pixels of the view one metre covers at the pixel (a depth in metres times it is its size on the
		 *    screen, resolution and zoom included); z and w, the sizes in pixels at which a parallax is whole and at
		 *    which it ends (Graphics::ReliefThresholds: the terrain's own on a terrain);
		 *  - 'i.metresPerUV', a float: the metres one unit of 'i.uv' covers on the surface (exact on a terrain; elsewhere
		 *    measured from the pixel, which supposes coordinates of the same scale along both axes; 1 without 'UV').
		 * It asks the camera of the view, as ViewDirection does: never in a shadow map.
		 * @note The sixteenth and last bit of the word: the next requirement widens it.
		 */
		ReliefView = 1U << 15U
	};

	/** @brief The name of the function 'vec3 emSeaWeightsAt (vec2 position)' (Requirement::SeaWaves). */
	constexpr auto SeaWeightsFunction{"emSeaWeightsAt"};
	/** @brief The name of the function 'float emSeaWaveHeight (vec3 weights)' (Requirement::SeaWaves). */
	constexpr auto SeaWaveHeightFunction{"emSeaWaveHeight"};
	/** @brief The name of the function 'float emSeaOpenWaveHeight ()' (Requirement::SeaWaves). */
	constexpr auto SeaOpenWaveHeightFunction{"emSeaOpenWaveHeight"};
	/** @brief The name of the function 'float emSeaRiseAt (vec2 position, vec3 weights)' (Requirement::SeaWaves). */
	constexpr auto SeaRiseFunction{"emSeaRiseAt"};

	/**
	 * @brief What these functions need to know of a material to surround its surface function.
	 * @note Nothing here is owned: the name outlives the call.
	 */
	struct Description final
	{
		/** @brief The class identifier of the material: the tag of the traces. */
		const char * classId{nullptr};
		/** @brief How the traces call the material ("shader material", "layered material"). */
		std::string_view kind;
		/** @brief The name of the material. */
		std::string_view name;
		/** @brief The Requirement bits of the surface function. */
		uint16_t requirements{0};
		/** @brief The surface is blended: its opacity is handed over and the deferred lighting is declined. */
		bool blended{false};
		/** @brief The material is drawn as an error (its surface function was refused): magenta, as an emission. */
		bool drawnAsError{false};

		/** @brief Returns whether the surface function asked for an input. */
		[[nodiscard]]
		constexpr
		bool
		needs (Requirement requirement) const noexcept
		{
			return (requirements & static_cast< uint16_t >(requirement)) != 0U;
		}
	};

	/**
	 * @brief Returns the GLSL which declares EmDefaultReactive, SurfaceInput (the members the description requires) and
	 * Surface. The surface function is written after it.
	 * @param description The material.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string structuresGLSL (const Description & description) noexcept;

	/**
	 * @brief Returns the GLSL of the functions a requirement gives the surface function, as a program without the
	 * scene has them: the four functions of Requirement::SeaWaves answering a sea at rest. For a shader which compiles
	 * the surface function alone (Material::ShaderResource::probeGLSL()); written before the surface function.
	 * @param description The material.
	 * @return std::string Empty when no requirement gives a function.
	 */
	[[nodiscard]]
	std::string standaloneFunctionsGLSL (const Description & description) noexcept;

	/**
	 * @brief Asks the vertex stage of a picture for what the surface function and the lighting read, after checking
	 * that the geometry holds it (texture coordinates, tangent space, normal, vertex colour).
	 * @param generator The generator of the program.
	 * @param vertexShader The vertex stage.
	 * @param material The material, for its texture coordinates needs.
	 * @param description The material.
	 * @return bool False on a geometry without a required attribute (traced, the attribute named) or a refused request.
	 */
	[[nodiscard]]
	bool requestVertexInputs (Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & vertexShader, const AbstractSurface & material, const Description & description) noexcept;

	/**
	 * @brief Asks the vertex stage of a shadow for what the surface function reads there.
	 * @note The tangent space is not among them: surface() gives its normal in it, the stage converts nothing for it.
	 * @param vertexShader The vertex stage.
	 * @param description The material.
	 * @return bool False on a refused request (traced).
	 */
	[[nodiscard]]
	bool requestShadowVertexInputs (Saphir::AbstractVertexStage & vertexShader, const Description & description) noexcept;

	/**
	 * @brief Writes the filling of 'emInput' and the call of surface(): 'emSurface' then holds its answer.
	 * @note Used by the picture and by the shadow of a cutout: one call for both.
	 * @param generator The generator of the program.
	 * @param fragmentShader The fragment stage.
	 * @param description The material.
	 * @return bool False when the view block cannot be declared for the time or the perceptual quality factor (traced).
	 */
	[[nodiscard]]
	bool writeSurfaceCall (const Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader, const Description & description) noexcept;

	/**
	 * @brief Writes what the lighting reads of 'emSurface': the bounded variables (the Surface* names), the magenta of
	 * an error, and the environment reflection.
	 * @pre writeSurfaceCall() wrote into the same stage.
	 * @param generator The generator of the program.
	 * @param fragmentShader The fragment stage.
	 * @param description The material.
	 * @return bool False when a declaration is refused.
	 */
	[[nodiscard]]
	bool writeSurfaceResults (Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader, const Description & description) noexcept;

	/**
	 * @brief Names to the light generator the variables writeSurfaceResults() declares.
	 * @note IOR 1.5 (F0 = 0.04 for a dielectric), the environment always reflected, the deferred lighting accepted
	 * unless the surface is blended.
	 * @param lightGenerator The light generator.
	 * @param description The material.
	 */
	void declareToLightGenerator (Saphir::LightGenerator & lightGenerator, const Description & description) noexcept;
}
