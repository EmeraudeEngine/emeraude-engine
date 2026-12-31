/*
 * src/Graphics/Material/Interface.hpp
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
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stop_token>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions for inheritances. */
#include "Resources/ResourceTrait.hpp"

/* Local inclusions for usages. */
#include "Graphics/Types.hpp" // BlendingMode
#include "Vulkan/DescriptorSetLayout.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class DescriptorSet;
	class TextureInterface;
}

namespace EmEn::Graphics::Material
{
	class LayeredResource;
	struct GPURTMaterialData;
	struct RTTextureSlot;
}

namespace EmEn
{
	namespace Vulkan
	{
	}

	namespace Physics
	{
		class PhysicalMaterial;
	}

	namespace Saphir
	{
		namespace Declaration
		{
			class UniformBlock;
		}

		namespace Generator
		{
			class Abstract;
		}

		class LightGenerator;
		class AbstractShader;
		class AbstractVertexStage;
		class FragmentShader;
	}

	namespace Scenes
	{
		class WaterMedium;
	}

	namespace Graphics
	{
		class Renderer;
	}
}

namespace EmEn::Graphics::Material
{
	/** @brief Material interface flag bits. */
	// NOLINTNEXTLINE(performance-enum-size): designed for growth — uint32_t reserves bit headroom for future flag additions.
	enum EMEN_API MaterialFlagBits : uint32_t
	{
		None = 0U,
		IsCreated = 1U << 0,
		TextureEnabled = 1U << 1,
		UsePrimaryTextureCoordinates = 1U << 2,
		ComputePrimaryTextureCoordinates = 1U << 3,
		PrimaryTextureCoordinatesUses3D = 1U << 4,
		UseSecondaryTextureCoordinates = 1U << 5,
		/* NOTE: Bits 6 and 7 are free: no material computed its secondary coordinates nor read 3D ones (removed 2026-12-28). */
		BlendingEnabled = 1U << 8,
		OpacityEnabled = 1U << 9,
		AutoIlluminationEnabled = 1U << 10,
		/* NOTE: Bit 11 is free. */
		/**
		 * @brief A material written in a file requires the tangent space (ShaderResource, "TangentSpace" in its
		 * requirements): the generated code differs, and that requirement is no part of codegenIdentity(). A flag, so two
		 * materials which differ by it alone never share a cache entry. Read with the whole flags only (flags(), by the
		 * keys of the programs): no accessor names it.
		 */
		UseTangentSpace = 1U << 12,
		UseVertexColors = 1U << 13,
		DynamicColorEnabled = 1U << 14,
		IsAnimated = 1U << 15,
		/**
		 * @brief Binary CUTOUT: the fragment shader discards texels below a cutoff and the
		 * material stays OPAQUE — opaque render list, depth write kept, no back-to-front
		 * sorting, state-sorted batching preserved.
		 * @note This is NOT blending. It is the correct mode for a mask authored as COVERAGE
		 * rather than as a gradient: cutout foliage, fences, and a Doom two-sided middle
		 * texture (vanilla writes the texel straight to the framebuffer and never reads the
		 * destination, so its transparency is strictly binary). Setting BlendingEnabled
		 * instead would push the layer out of the opaque list and buy sorting nobody needs.
		 */
		AlphaTestEnabled = 1U << 16,
		/**
		 * @brief The material declares it must NOT be lit — its colour IS its emitted radiance
		 * (glTF KHR_materials_unlit semantics).
		 * @note Skyboxes, sprites, debug helpers and content carrying its own BAKED lighting all
		 * need this: running a light pass over them double-counts light that is already in the
		 * texel. On the unlit path the fragment output is `fragmentColor().rgb *
		 * emissionMultiplier()`, so the material's luminance still applies — without it a
		 * skybox writes its raw [0,1] texel and reads black under photometric exposure.
		 */
		UnlitEnabled = 1U << 17,
		/** @brief The material publishes a post-process-only reflectivity (no cubemap, no sampler):
		 * the SCALAR lives in the material UBO at ReflectionAmount, this bit only says the codegen
		 * must route it to the reflectivity ladder. Splitting it this way is deliberate — the
		 * program caches key on the descriptor layout and on these FLAG BITS, never on plain
		 * values, so a value baked as a GLSL literal is not part of the key. */
		PostProcessReflectivityEnabled = 1U << 18,
		/**
		 * @brief The cutout (AlphaTestEnabled) compares the alpha against a STOCHASTIC threshold instead of the
		 * material's fixed one: Wyman & McGuire's hashed alpha testing (I3D 2017). Ignored without AlphaTestEnabled.
		 * @note A fixed threshold reads the COVERAGE of a mip, and a box-filtered mip of a sparse mask keeps the
		 * alpha MEAN: a needle card whose mask covers 23 % averages to 0.23 a few levels down, below 0.5, and the
		 * whole card vanishes — distant pines reduced to their trunks. A hashed threshold keeps a fraction of the
		 * pixels EQUAL to the alpha at every distance, so it wants the mean, and a coverage-preserving mip chain
		 * (AlphaCoverage) is no help to it. The hash is anchored on the vertex REST position in model space, one
		 * cell per pixel, so the pattern is stable over time and does not crawl under the wind.
		 */
		AlphaHashedEnabled = 1U << 19,
		/**
		 * @brief The material draws an octahedral IMPOSTER: its albedo and normal come from an ImposterAtlas, blended
		 * from the three views around the direction to the eye, on a billboard the vertex stage builds
		 * (StandardResource::setImposterAtlas()). A flag, so the imposter programs never share a cache entry with
		 * the mesh ones.
		 */
		ImposterAtlasEnabled = 1U << 20,
		/**
		 * @brief The grab-pass transmission measures the WATER COLUMN behind the surface (the grab pass depth) and uses it as
		 * Beer's law thickness (StandardResource::enableDepthBasedOpacity()). A flag, so a depth-based program never shares a
		 * cache entry with a plain grab-pass one (same descriptor layout, different GLSL).
		 */
		DepthBasedOpacityEnabled = 1U << 21,
		/**
		 * @brief A foam band along the shore line, where the measured water column thins to nothing
		 * (StandardResource::enableShoreFoam()). Needs DepthBasedOpacityEnabled; its parameters are material UBO values.
		 */
		ShoreFoamEnabled = 1U << 22

		/* ⚠️ NEXT FREE BIT: 23. Keep this marker up to date and add new bits HERE, at the end.
		 * Nothing checks these values: a duplicate compiles silently and every enableFlag() of one
		 * name then sets the other. That happened — PostProcessReflectivityEnabled was first written
		 * as `1U << 17`, the value UnlitEnabled already had, so declaring a post-process reflectivity
		 * on a material silently made it UNLIT. The symptom surfaced far from the cause: the
		 * material's authored roughness of 0.8 was replaced by the 0.5 default in the normals
		 * G-buffer, because the unlit codegen path does not declare roughness the same way. Reading
		 * "the enum" is not enough — read it to its CLOSING BRACE, or diff the bit values. */
	};

	/** @brief The GLSL names Interface::generateSurfaceDisplacementCode() reads, and the one it defines. */
	struct SurfaceDisplacementVariables
	{
		/** @brief A vec2: the primary texture coordinates of the vertex. */
		std::string uv;
		/** @brief A float: the UV distance to the next vertex (the mip level to read). */
		std::string uvStep;
		/** @brief A float: metres per UV unit. */
		std::string metresPerUV;
		/** @brief A float expression: the share of the relief drawn as geometry at the vertex, 0 to 1. */
		std::string geometryShare;
		/** @brief A vec3: the place of the vertex on the surface BEFORE its relief, in the world, in metres. */
		std::string worldPosition;
		/** @brief A vec3 of length 1: the normal of the surface before its relief, in the world. */
		std::string worldNormal;
		/** @brief A float: the distance to the next vertex, in metres (what a noise or a mask is filtered over). */
		std::string spacing;
		/**
		 * @brief A vec4: what the surface under the material paints at the vertex, from 0 to 1
		 * (Geometry::HeightfieldMasks); zeros on a surface which gives none. Defined only when the code names it.
		 */
		std::string masks;
		/** @brief The float to define: the depth at the vertex, in metres. */
		std::string depth;
	};

	/**
	 * @brief GLSL name of what the mesh stage of a MESH-SHADING surface hands the pixels of a material which asks for it
	 * (Interface::pixelsReadSurfaceReliefOffset()): a smooth vec3, from the pixel back to its place on the surface
	 * BEFORE the relief moved it, in the world, in metres.
	 */
	constexpr auto SurfaceReliefOffsetVarying{"emSurfaceReliefOffset"};

	/**
	 * @brief GLSL name of what the mesh stage of a terrain's detail window hands the pixels of a material whose parallax
	 * takes the relief its geometry leaves: a flat vec2, where the relief starts and ends being handed from the geometry
	 * to the parallax, in metres from the eye (Graphics::reliefBand()); y = 0: no geometry in this view.
	 */
	constexpr auto SurfaceReliefBandVarying{"ReliefBand"};

	/** @brief What bounds the relief a material gives a MESH-SHADING surface: Interface::generateSurfaceReliefBoundsCode(). */
	struct SurfaceReliefBounds
	{
		/** @brief A float expression: the deepest the relief digs under the surface, in metres. */
		std::string depth;
		/**
		 * @brief A vector expression whose x and y are the distances, in metres, between which a FLAT grid hands its
		 * relief over from the geometry to the parallax. Empty when the material has no such band: its relief is
		 * geometry at every distance.
		 */
		std::string handover;
	};

	/**
	 * @brief This is the base of all material compatible with the graphic engine.
	 * @extends EmEn::Resources::ResourceTrait Every material is a resource.
	 */
	class EMEN_LEAN_API Interface : public Resources::ResourceTrait
	{
		public:

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			Interface (const Interface & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			Interface (Interface && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return Interface &
			 */
			Interface & operator= (const Interface & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return Interface &
			 */
			Interface & operator= (Interface && copy) noexcept = delete;

			/**
			 * @brief Destructs the material interface.
			 */
			~Interface () override = default;

			/**
			 * @brief Returns whether the material is animated.
			 * @note This function is used to sort the rendering Z order.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isAnimated () const noexcept
			{
				return this->isFlagEnabled(IsAnimated);
			}

			/**
			 * @brief Returns whether the material must be shaded WITHOUT any light pass.
			 * @note The material-level counterpart of the instance's lighting switch: content
			 * that carries its own radiance (skybox, sprite, baked lighting) says so here, and
			 * the generator honours it whatever the scene's light set is doing.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isUnlit () const noexcept
			{
				return this->isFlagEnabled(UnlitEnabled);
			}

			/**
			 * @brief Returns whether the material is opaque and do not use blending.
			 * @note This function is used to sort the rendering Z order.
			 * A material requiring a grab pass is inherently non-opaque.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isOpaque () const noexcept
			{
				if ( this->requiresGrabPass() )
				{
					return false;
				}

				return !this->isFlagEnabled(BlendingEnabled);
			}

			/**
			 * @brief Returns whether the material has per-pixel opacity that the RT pipeline
			 * must alpha-test at hit time (cutout foliage, sprites, glTF alphaMode=MASK/BLEND).
			 * @note The engine expresses opacity in three ways depending on the material type:
			 *  - `AlphaTestEnabled` — a binary cutout that stays in the OPAQUE list; the mode to
			 *	prefer for a coverage mask. Set through `StandardResource::enableAlphaTest(threshold)`
			 *	(configurable, UBO-backed); there is no generic setter on the interface.
			 *  - `OpacityEnabled` — the Opacity component (global value or map, blending or cutout).
			 *  - Blending sources opacity from the albedo texture alpha channel.
			 * Materials needing a grab pass (true refraction/transparency like water) are
			 * excluded — they're handled by a different post-process path, not by RT
			 * alpha-test.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isAlphaTest () const noexcept
			{
				if ( this->requiresGrabPass() )
				{
					return false;
				}

				/* Three conventions express alpha cutouts in this engine:
				 *  - AlphaTestEnabled: an explicit binary cutout (StandardResource::enableAlphaTest()).
				 *  - OpacityEnabled: the Opacity component.
				 *  - BlendingEnabled with the alpha sourced from the albedo texture.
				 * All three must enter the RT alpha-test path so the trace shader samples
				 * the opacity (or albedo .a fallback) at hit time. The earlier tie-dye
				 * artefact with this broader check was caused by multi-instance/same-BLAS
				 * material aliasing — resolved by the multi-geometry BLAS refactor. */
				return this->isFlagEnabled(OpacityEnabled) || this->isFlagEnabled(BlendingEnabled) || this->isFlagEnabled(AlphaTestEnabled);
			}

			/**
			 * @brief Enables the blending mode using json data.
			 * @param data A reference to a JSON value.
			 */
			void enableBlendingFromJson (const Json::Value & data) noexcept;

			/**
			 * @brief Uploads the material properties to the uniform block region of one frame in flight.
			 * @note Called by Renderer::flushMaterialVideoMemoryUpdates() on the render thread, after the fence of
			 * @p frameIndex, for every material registered by a DYNAMIC property change (DirtyFrameRegions). A material
			 * block has one region per frame in flight, each read through its own descriptor set (descriptorSet()): the
			 * write never lands in a region a submitted frame still reads. The region is rewritten only when it is
			 * raised; the material registers itself again while other regions remain raised. The creation writes every
			 * region itself.
			 * @param frameIndex The frame in flight being recorded (Renderer::currentFrameIndex()).
			 * @return bool False when the write failed (traced by the caller).
			 */
			virtual bool updateVideoMemory (uint32_t frameIndex) noexcept = 0;

			/**
			 * @brief Returns whether the material is usable.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isCreated () const noexcept
			{
				return this->isFlagEnabled(IsCreated);
			}

			/**
			 * @brief Returns whether the material needs individual matrices to work.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool isComplex () const noexcept = 0;

			/**
			 * @brief Returns whether the material uses a global scene environment cubemap.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			useEnvironmentCubemap () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether the material requires the GrabPass texture for screen-space effects.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requiresGrabPass () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether one of the material components samples this texture.
			 * @note Consulted by the render-list populate gate (Scene::checkRenderableInstanceForRendering)
			 * to AUTO-EXCLUDE a renderable instance from a render target its own material samples:
			 * a probe self-sampling loop (e.g. a dynamic reflection component pointing at the very
			 * cubemap being rendered) reads an image that is simultaneously the pass's color
			 * attachment — undefined behavior everywhere, and a hard GPU fault (device loss) on
			 * Apple Silicon. Every material holding sampled textures MUST override this.
			 * @param texture A raw pointer to the texture interface to test.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			samplesTexture ([[maybe_unused]] const Vulkan::TextureInterface * texture) const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns what tells the generated GLSL of this material from the one of another with the same descriptor set
			 * layout and the same flags.
			 * @note Constant while a frame is drawn. A material that changes it (an edited file) does it between two frames, and
			 * Material::ShaderReloader::generation() tells it to what was prepared before.
			 * @note Part of the three program keys (Renderable::ProgramCacheKey, Saphir::Generator::SceneRendering and
			 * ShadowCasting). A material whose GLSL is not entirely told by its layout and its flags MUST override it.
			 * @return size_t 0 by default.
			 */
			[[nodiscard]]
			virtual
			size_t
			codegenIdentity () const noexcept
			{
				return 0;
			}

			/**
			 * @brief Exports this material as a normalized PBR representation for ray tracing shaders.
			 * @note Each material type overrides this to convert its properties to the unified
			 *	   GPURTMaterialData format. Only properties visible in reflections are exported.
			 *	   The default implementation fills sensible defaults (grey dielectric).
			 * @param outData A reference to the RT material data to fill.
			 */
			virtual void exportRTMaterialData (GPURTMaterialData & outData) const noexcept;

			/**
			 * @brief Collects the textures relevant for ray tracing reflections.
			 * @note Each material type overrides this to report its 2D textures that should
			 *	   be registered in the bindless texture array for RT shader access.
			 *	   The default implementation returns an empty list (no textures).
			 * @param outSlots A reference to a vector to fill with texture slots.
			 */
			virtual void collectRTTextures (std::vector< RTTextureSlot > & outSlots) const noexcept;

			/**
			 * @brief Appends the table the rays read at a hit of this material beyond its fixed record
			 * (GPURTMaterialData), in words of four floats. The default appends nothing: a material without a table.
			 * @note A material with a table says what it holds by a flag of its record (exportRTMaterialData():
			 * GPURTMaterialData::IsLayered). The FIRST word of a table is the scene's: it writes there the bindless
			 * slots of the array textures collectRTArrayTextures() gives, in that order, as the bits of an int.
			 * @param words Where the table is appended, four floats a word.
			 */
			virtual void exportRTTable (std::vector< float > & words) const noexcept;

			/**
			 * @brief Collects the 2D ARRAY textures the rays read through the table of this material, four at most.
			 * The default collects nothing.
			 * @param textures Where they are appended, in the order the first word of the table names their slots.
			 */
			virtual void collectRTArrayTextures (std::vector< std::shared_ptr< Vulkan::TextureInterface > > & textures) const noexcept;

			/**
			 * @brief Configures the light generator with this material.
			 * @param lightGenerator A reference to the light generator.
			 * @return bool
			 */
			[[nodiscard]]
			/**
			 * @brief Returns a GLSL expression scaling the surface colour into an emitted
			 * radiance, or an empty string when the material does not emit.
			 * @note For the UNLIT path only. A material with no lighting has no illumination to
			 * add emission on top of: its surface colour IS what leaves the surface, so the
			 * emission is a MULTIPLIER there, unlike the lit path where LightGenerator ADDS the
			 * emissive term over the lighting. Returning something here from a material that also
			 * declares its emission to the light generator would double-count it.
			 * @warning Callers must NOT apply this to the albedo G-buffer attachment: albedo is a
			 * reflectance in [0,1], and an emissive luminance in nits would poison every consumer
			 * that reads it (RTGI in particular).
			 * @return std::string
			 */
			[[nodiscard]]
			virtual
			std::string
			emissionMultiplier () const noexcept
			{
				return {};
			}

			/**
			 * @brief Returns a GLSL expression worth 1 when the material is the visible FACE of light sources, 0 when it
			 * is not, or an empty string when the material type has no such notion (then: never a light face).
			 * @note Packed into the material-properties G-buffer (R channel, low nibble, bit 1) by the lit and the unlit
			 * paths: the screen-space indirect diffuse never re-emits such a pixel (graphics doc 13-12 § 42).
			 * @return std::string
			 */
			[[nodiscard]]
			virtual
			std::string
			lightFaceExpression () const noexcept
			{
				return {};
			}

			virtual bool setupLightGenerator (Saphir::LightGenerator & lightGenerator) const noexcept = 0;

			/**
			 * @brief Returns whether the material writes the G-buffer attachments (normals, material properties,
			 * albedo, velocity) beside the colour.
			 * @note An emissive OVERLAY that adds light over the scene (Material::BeamResource: a laser, an electric
			 * arc) is not a surface: stamping its normal, albedo and velocity over the geometry behind it hands the
			 * reflections, the global illumination and the TAA a flat wall where the beam passes. Returning false
			 * masks those attachments (write mask 0, as the light passes do) in Saphir::Generator::SceneRendering;
			 * the colour attachment keeps the material's blending.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			writesGeometryBuffer () const noexcept
			{
				return true;
			}

			/**
			 * @brief Returns whether the unshadowed, unprojected point and spot lights of this material are resolved
			 * DEFERRED (Graphics::DeferredLightResolve) instead of by one forward pass per light.
			 * @note The CPU half of a two-sided contract: the material's ambient program publishes the deferred-lighting
			 * bit of the material-properties G-buffer under the GPU half (Saphir::LightGenerator::declareDeferredLightingCondition()),
			 * and Scenes::Scene skips the matching forward passes when this answers true. The two must agree at every
			 * frame, or a lamp is counted twice or not at all. The default, false, keeps every forward pass.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			deferredLightingEligible () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether the DIRECTIONAL lights of this material are resolved deferred
			 * (Graphics::DeferredLightResolve), with their shadow maps.
			 * @note The CPU half of a two-sided contract, like deferredLightingEligible(): the material's ambient program
			 * publishes the deferred directional lighting bit (Saphir::LightGenerator::materialPropertiesExpression()), and
			 * Scenes::Scene skips the matching forward passes when this answers true. A material which answers true here
			 * answers true to deferredLightingEligible() too. The default, false, keeps every forward pass.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			deferredDirectionalLightingEligible () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns a GLSL float expression in [0, 1] for the REACTIVE MASK at this fragment, or an empty string
			 * when the material leaves it alone (the default: the attachment keeps its clear value, 0).
			 * @note The reactive mask tells the temporal passes how far to distrust their history at a pixel: light the
			 * velocity cannot explain (a beam re-striking its arc). 1 = ignore the history, and the TAA marks the pixel
			 * so the next frame rejects a history that still holds that light (Effects/Resolve/TAA.cpp). FSR 2's
			 * reactive mask, UE's responsive AA. The value has three bands (Effects/Shared/ReactiveMaskGLSL.hpp, graphics
			 * doc 13-12 § 06): up to 0.49 a GRADED request (less history, no mark), what a directional light's pass writes for the
			 * caustics of a sea; 0.6 a clip and the mark, for what is smooth; from 0.7 on, the history is replaced.
			 * @return std::string
			 */
			[[nodiscard]]
			virtual
			std::string
			reactiveMaskExpression () const noexcept
			{
				return {};
			}

			/**
			 * @brief Configures the vertex stage BEFORE any synthesis reads the vertex position.
			 * @note Called by the scene generator before the velocity outputs are synthesized: a material whose vertex
			 * stage BUILDS the position (Material::BeamResource and its beam ribbon) must switch that mode on here,
			 * because the velocity synthesis captures vertexPositionExpression() and
			 * previousVertexPositionExpression() at the moment it runs. generateVertexShaderCode() runs after it.
			 * @param generator A reference to the graphics shader generator.
			 * @param vertexShader A reference to the vertex stage.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			prepareVertexStage ([[maybe_unused]] Saphir::Generator::Abstract & generator, [[maybe_unused]] Saphir::AbstractVertexStage & vertexShader) const noexcept
			{
				return true;
			}

			/**
			 * @brief Generates the code responsible for the vertex shader.
			 * @param generator A reference to the graphics shader generator.
			 * @param vertexShader A reference to the vertex shader.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool generateVertexShaderCode (Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & vertexShader) const noexcept = 0;

			/**
			 * @brief Generates the code responsible for the fragment shader.
			 * @param generator A reference to the graphics shader generator.
			 * @param lightGenerator A reference to the light generator.
			 * @param fragmentShader A reference to the fragment shader.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool generateFragmentShaderCode (Saphir::Generator::Abstract & generator, Saphir::LightGenerator & lightGenerator, Saphir::FragmentShader & fragmentShader) const noexcept = 0;

			/**
			 * @brief Returns the physical surface properties.
			 * @return const Physics::PhysicalMaterial &
			 */
			[[nodiscard]]
			virtual const Physics::PhysicalMaterial & physicalMaterial () const noexcept = 0;

			/**
			 * @brief Returns the physical surface properties.
			 * @return Physics::PhysicalMaterial &
			 */
			[[nodiscard]]
			virtual Physics::PhysicalMaterial & physicalMaterial () noexcept = 0;

			/**
			 * @brief Returns the number of frames.
			 * @note If the underlying texture is not animated, it returns 1.
			 * @return uint32_t
			 */
			[[nodiscard]]
			virtual uint32_t frameCount () const noexcept = 0;

			/**
			 * @brief Returns the duration in milliseconds.
			 * @note If the underlying texture is not animated, it returns 0.
			 * @return uint32_t
			 */
			[[nodiscard]]
			virtual uint32_t duration () const noexcept = 0;

			/**
			 * @brief Returns the frame index for the current time.
			 * @param sceneTime The total time of the scene in milliseconds.
			 * @return size_t
			 */
			[[nodiscard]]
			virtual uint32_t frameIndexAt (uint32_t sceneTime) const noexcept = 0;

			/**
			 * @brief Enables a blending and set the desired mode.
			 * @param mode The blending mode.
			 */
			virtual void enableBlending (BlendingMode mode) noexcept = 0;

			/**
			 * @brief Returns the blending mode.
			 * @return BlendingMode
			 */
			[[nodiscard]]
			virtual BlendingMode blendingMode () const noexcept = 0;

			/**
			 * @brief Returns whether this material requires alpha-tested shadows.
			 * @note Override this in derived classes that use alpha transparency.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool
			requiresAlphaTestedShadows () const noexcept
			{
				return false;
			}

			/**
			 * @brief Generates shadow pass fragment shader code for alpha testing.
			 * @note Override this in derived classes to sample texture and discard transparent pixels.
			 * @param generator The shader generator.
			 * @param fragmentShader The fragment shader to write to.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool
			generateShadowAlphaTestCode ([[maybe_unused]] const Saphir::Generator::Abstract & generator, [[maybe_unused]] Saphir::FragmentShader & fragmentShader) const noexcept
			{
				return true;
			}

			/**
			 * @brief Returns whether the code generateShadowAlphaTestCode() writes reads the view's uniform block.
			 * @note The depth-only program of a classic shadow map has no view set otherwise: the generator enables it for
			 * such a material (Saphir::Generator::ShadowCasting).
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool
			shadowPassReadsView () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether the code generateShadowVertexCode() asks for needs the model matrix: a position or a
			 * vector in world space.
			 * @note The depth-only program of a classic 2D shadow map pushes the model-view-projection matrix already
			 * multiplied: for such a material the generator makes it push the model matrix alone and read the
			 * view-projection in the view's block, as a cubemap and a cascaded shadow map do
			 * (Saphir::Generator::ShadowCasting).
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool
			shadowPassReadsWorldSpace () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns how far in front of the geometry the surface stands in a shadow pass, as a GLSL float expression in
			 * radii of an imposter (ShaderVariable::ImposterReliefAxis is one of them), empty when the geometry is the surface.
			 * @note The variables it reads are the ones generateShadowAlphaTestCode() emitted. The shadow map then holds the depth
			 * of the surface (Saphir::Generator::ShadowCasting).
			 * @return std::string
			 */
			[[nodiscard]]
			virtual std::string
			shadowReliefExpression () const noexcept
			{
				return {};
			}

			/**
			 * @brief Returns the depth of this material's relief on a surface: the deepest its height maps dig under it,
			 * black to white.
			 * @note A terrain turns it into pixels for each view: where the relief is geometry, parallax or its normal map
			 * alone (Graphics::ReliefThresholds, Renderable::TerrainResource).
			 * @param metresPerCoordinate How many metres one unit of the primary texture coordinates covers on that
			 * surface: a height scale is written in those units (Material::StandardResource), a depth in metres is not
			 * (the "ReliefDepth" of a layer of Material::LayeredResource).
			 * @return float In metres; 0 when the material has no relief.
			 */
			[[nodiscard]]
			virtual float
			reliefDepth ([[maybe_unused]] float metresPerCoordinate) const noexcept
			{
				return 0.0F;
			}

			/**
			 * @brief Returns the WATER behind the surface when the material declares one: the surface is then the
			 * interface of that water.
			 * @note The ONE statement of a sea's water (owner decision 2026-11-24, engine item underwater-view): the
			 * surface shades with it, and the sea that wears the material answers it to the scene
			 * (Renderable::AbstractSea::waterMedium(), read by the underwater view) — above and below agree by
			 * construction.
			 * @note Stated while the material loads and never changed after: read without a lock once the resource
			 * is loaded.
			 * @return const Scenes::WaterMedium * Null when the material declares no water (the default).
			 */
			[[nodiscard]]
			virtual const Scenes::WaterMedium *
			waterVolume () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns this material as a layered one, when it is one: its layers and the rules which lay them.
			 * @note Replaces a cast (the cascade builds without RTTI): only Material::LayeredResource overrides it
			 * and returns itself.
			 * @return const LayeredResource * Null for every other material (the default).
			 */
			[[nodiscard]]
			virtual const LayeredResource *
			asLayered () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Generates the displacement of a MESH-SHADING surface's vertex by this material's relief
			 * (Geometry::MeshShadingSurface): the same height map, scale and UV transform the material's parallax
			 * uses, so the two techniques draw ONE relief.
			 * @note Emitted in the per-vertex prologue of the mesh stage. The code may read the GLSL variables named
			 * by `variables` and must define `float <variables.depth>`: the depth at the vertex, in metres,
			 * positive INTO the surface, already scaled by the share of the relief drawn as geometry.
			 * @param generator The shader generator.
			 * @param stage The per-vertex stage (the mesh shader).
			 * @param variables The GLSL names the code reads, and the one it defines.
			 * @param code Receives the GLSL.
			 * @return bool False when the material has no relief to displace by (the caller then emits a zero depth).
			 */
			[[nodiscard]]
			virtual bool
			generateSurfaceDisplacementCode ([[maybe_unused]] const Saphir::Generator::Abstract & generator, [[maybe_unused]] Saphir::AbstractVertexStage & stage, [[maybe_unused]] const SurfaceDisplacementVariables & variables, [[maybe_unused]] std::string & code) const noexcept
			{
				return false;
			}

			/**
			 * @brief Declares in a stage of a MESH-SHADING surface what bounds this material's relief, and gives the
			 * expressions of those bounds: the task stage sizes the box of a tile and the share of the geometry with them,
			 * the mesh stage that share.
			 * @note Called for the task stage, then for the mesh stage, of a material whose
			 * generateSurfaceDisplacementCode() answered true: the mesh stage already holds what that code declared.
			 * @param generator The shader generator.
			 * @param stage The stage which will read the expressions.
			 * @param metresPerUV A GLSL float expression: metres per unit of the primary texture coordinates.
			 * @param bounds Receives the expressions.
			 * @return bool False when the material has no relief, or when a declaration is refused.
			 */
			[[nodiscard]]
			virtual bool
			generateSurfaceReliefBoundsCode ([[maybe_unused]] const Saphir::Generator::Abstract & generator, [[maybe_unused]] Saphir::AbstractShader & stage, [[maybe_unused]] const std::string & metresPerUV, [[maybe_unused]] SurfaceReliefBounds & bounds) const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether the relief this material gives a MESH-SHADING surface is laid by the place of the
			 * surface in the WORLD (its altitude, its slope, a noise over the ground, the sea of the scene), not by its
			 * texture coordinates alone.
			 * @note A shadow program then gives its mesh stage what the lit passes already hold: the transforms of the scene
			 * (the model matrix) and the block of the view (Saphir::Generator::ShadowCasting::prepareUniformSets()).
			 * @return bool False by default.
			 */
			[[nodiscard]]
			virtual bool
			surfaceReliefReadsWorld () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether the pixels of this material read, on a MESH-SHADING surface, how far its relief moved
			 * them (SurfaceReliefOffsetVarying): what is read at the position in the world then stays on the relief
			 * which the mesh stage read at the place before it (a triplanar layer).
			 * @return bool False by default: the mesh stage hands nothing.
			 */
			[[nodiscard]]
			virtual bool
			pixelsReadSurfaceReliefOffset () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns how far, at most, this material moves a vertex from its place in the geometry, in the units of
			 * the object: what the bounding volumes of a renderable drawn with it grow by.
			 * @note 0 for a material that leaves the vertices where they are.
			 * @return float
			 */
			[[nodiscard]]
			virtual float
			maxVertexDisplacement () const noexcept
			{
				return 0.0F;
			}

			/**
			 * @brief Returns whether this material moves the vertices: every program that draws the geometry then calls
			 * generateVertexDisplacementCode() — the scene and the shadow maps.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			displacesVertices () const noexcept
			{
				return this->maxVertexDisplacement() > 0.0F;
			}

			/**
			 * @brief Makes a vertex stage displace its vertices as this material says
			 * (Saphir::AbstractVertexStage::enableMaterialDisplacement()).
			 * @note Called by the generators themselves (Saphir::Generator::SceneRendering, ShadowCasting), BEFORE anything
			 * reads the position of the vertex: the motion vectors are written from the expression of the position at the
			 * moment they are asked for. Never from generateVertexShaderCode(), which comes later.
			 * @pre The program holds the view's set and the material's one, and a model matrix the stage can read.
			 * @param generator The shader generator.
			 * @param vertexShader The vertex shader to write to.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool
			generateVertexDisplacementCode ([[maybe_unused]] const Saphir::Generator::Abstract & generator, [[maybe_unused]] Saphir::AbstractVertexStage & vertexShader) const noexcept
			{
				return true;
			}

			/**
			 * @brief Generates vertex shader code for shadow pass (texture coordinates output).
			 * @note Override this in derived classes that need texture coordinates in shadow pass.
			 * @param generator The shader generator.
			 * @param vertexShader The vertex shader to write to.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool
			generateShadowVertexCode ([[maybe_unused]] const Saphir::Generator::Abstract & generator, [[maybe_unused]] Saphir::AbstractVertexStage & vertexShader) const noexcept
			{
				return true;
			}

			/**
			 * @brief Returns the variables or the code to get the fragment color produced by this material.
			 * @note This is used for the final color without a further effect application such as lighting.
			 * @return std::string
			 */
			[[nodiscard]]
			virtual std::string fragmentColor () const noexcept = 0;

			/**
			 * @brief Returns the descriptor set layout for this material after creation.
			 * @return std::shared_ptr< Vulkan::DescriptorSetLayout >
			 */
			[[nodiscard]]
			virtual std::shared_ptr< Vulkan::DescriptorSetLayout > descriptorSetLayout () const noexcept = 0;

			/**
			 * @brief Returns the descriptor set of this material for one frame in flight.
			 * @note Each frame in flight reads its own region of the material's uniform block through its own descriptor
			 * set (see updateVideoMemory()): bind the one of the frame being recorded.
			 * @param frameIndex The frame in flight being recorded (Renderer::currentFrameIndex()).
			 * @return const Vulkan::DescriptorSet * Nullptr before the creation, or when @p frameIndex is beyond the
			 * renderer's frames in flight.
			 */
			[[nodiscard]]
			virtual const Vulkan::DescriptorSet * descriptorSet (uint32_t frameIndex) const noexcept = 0;

			/**
			 * @brief Returns the uniform block explaining how the material works.
			 * @param set The set index.
			 * @param binding The binding point in the set.
			 */
			[[nodiscard]]
			virtual Saphir::Declaration::UniformBlock getUniformBlock (uint32_t set, uint32_t binding) const noexcept = 0;

		protected:

			/**
			 * @brief Constructs a material interface.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource [std::move].
			 * @param resourceFlags The resource flag bits.
			 */
			Interface (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags) noexcept
				: ResourceTrait{serviceProvider, name, resourceFlags}
			{

			}

			/**
			 * @brief Creates the material objects in the video memory.
			 * @note Called once, by the end of the load (onDependenciesLoaded()), after onBeforeCreation(). How the material
			 * sits in the video memory is its own: the family level Material::Abstract does it for every material of the
			 * engine (a block in a shared uniform buffer, one descriptor set per frame in flight); a material written
			 * directly on this interface does it itself, and its destructor releases what this created.
			 * @param renderer A reference to the graphics renderer.
			 * @param stopToken The stop of the load.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool create (Renderer & renderer, const std::stop_token & stopToken) noexcept = 0;

			/**
			 * @brief Last chance to adjust the material before it is created on the GPU, with every
			 * texture dependency guaranteed loaded.
			 * @note This is the ONLY moment a material may still change its FLAGS: creation bakes them
			 * into the descriptor set layout and the shader program cache key, and the loaders have
			 * long returned by then. It exists because some material properties can only be decided by
			 * MEASURING a dependency — a glTF `alphaMode = BLEND` that actually carries a binary
			 * coverage mask, for instance (StandardResource::promoteBinaryCoverageToCutout()).
			 * @note Derived classes override THIS, never onDependenciesLoaded(): that one is private
			 * because it owns the GPU creation itself, and an override of it that forgot to chain left
			 * every material uncreated and the whole scene black.
			 */
			virtual
			void
			onBeforeCreation () noexcept
			{

			}

		private:

			/** @copydoc EmEn::Resources::ResourceTrait::onDependenciesLoaded() noexcept */
			[[nodiscard]]
			bool onDependenciesLoaded (const std::stop_token & stopToken) noexcept override;
	};
}
