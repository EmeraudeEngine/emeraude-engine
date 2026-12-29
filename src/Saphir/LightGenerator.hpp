/*
 * src/Saphir/LightGenerator.hpp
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
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

/* Local inclusions for usages. */
#include "Declaration/Function.hpp"
#include "Declaration/UniformBlock.hpp"
#include "ExactKey.hpp"
#include "Graphics/Types.hpp"
#include "Saphir/Keys.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"

/* Forward declarations. */
namespace EmEn::Saphir
{
	namespace Generator
	{
		class Abstract;
	}

	class AbstractShader;
	class AbstractVertexStage;
	class FragmentShader;
}

namespace EmEn::Saphir
{
	/** @brief The shadow map a deferred directional light pass reads (LightGenerator::deferredDirectionalFragmentShader()). */
	enum class DeferredDirectionalShadow : std::uint8_t
	{
		/** @brief None: the light casts no shadow, or the shadow maps are off. */
		None,
		/** @brief One map around the scene (a light with a coverage). */
		Classic,
		/** @brief The cascades around the camera. */
		Cascades
	};

	/**
	 * @brief PCF (Percentage-Closer Filtering) method for shadow mapping.
	 */
	enum class PCFMethod : std::uint8_t
	{
		/** @brief Uniform grid sampling (legacy method, can produce banding artifacts). */
		Grid = 0,
		/** @brief Vogel spiral with per-fragment rotation (recommended, best quality/performance ratio). */
		VogelDisk = 1,
		/** @brief Pre-computed Poisson disk distribution (good quality, fixed pattern). */
		PoissonDisk = 2,
		/** @brief Optimized textureGather usage (4x fewer texture fetches, good for high sample counts). */
		OptimizedGather = 3
	};

	/**
	 * @brief Converts a string to a PCFMethod enum value.
	 * @param method The string representation ("Performance", "Balanced", "Quality", "Ultra").
	 * @return PCFMethod The corresponding enum value. Defaults to VogelDisk if unknown.
	 */
	[[nodiscard]]
	inline
	PCFMethod
	stringToPCFMethod (const std::string & method) noexcept
	{
		if ( method == "Performance" )
		{
			return PCFMethod::Grid;
		}

		if ( method == "Quality" )
		{
			return PCFMethod::PoissonDisk;
		}

		if ( method == "Ultra" )
		{
			return PCFMethod::OptimizedGather;
		}

		/* Balanced or unknown -> VogelDisk (recommended) */
		return PCFMethod::VogelDisk;
	}

	/** @brief The most points a line light's polyline carries (8 segments): its UBO block is sized for them. */
	constexpr uint32_t LineLightMaxPoints{9};

	/**
	 * @brief The light model generator is responsible for generating GLSL lighting code independently of a light processor.
	 * @note Usage contract: the render pass type (ambient, or one directional/point/spot variant,
	 * possibly with shadow map / color projection / CSM) is fixed at construction and drives every
	 * subsequent call. Between construction and generateVertexShaderCode()/generateFragmentShaderCode(),
	 * the material must call the relevant declareSurfaceXxx() setters to advertise which GLSL
	 * variables carry each surface property; a property never declared falls back to a neutral
	 * default baked into the corresponding *ShaderExpression()/materialPropertiesExpression() helper.
	 * There is a single lighting model (Cook-Torrance, evaluated per fragment); the former
	 * Blinn-Phong/Gouraud machinery and the shader-quality setting are gone — the only remaining
	 * quality switch is Generator::Abstract::highQualityEnabled(), a per-program rendering-distance
	 * decision, not a user setting.
	 */
	class LightGenerator final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"LightGenerator"};

			/** @brief Default GLSL variable name for the fragment color produced by this generator. */
			static constexpr auto FragmentColor{"fragmentColor"};

			/**
			 * @brief Low quality base reflectivity (F0) factor for dielectric materials.
			 * @note In low quality mode, Fresnel effect is not computed per-fragment.
			 * This boosted value (0.5 vs physically correct 0.04) compensates for the
			 * missing view-dependent Fresnel, providing more visible reflections.
			 */
			static constexpr auto LowQualityDielectricF0{0.5F};

			/**
			 * @brief Construct the light model generator.
			 * @param settings A reference to the settings.
			 * @param renderPassType The render pass type to know which kind of render is implied.
			 * @param fragmentColor The fragment color name produced at the end of the light application. Default "fragmentColor".
			 */
			LightGenerator (Settings & settings, Graphics::RenderPassType renderPassType, const char * fragmentColor = FragmentColor) noexcept
				: m_renderPassType{renderPassType},
				m_PCFSample{settings.getOrSetDefault< uint32_t >(GraphicsShadowMappingPCFSamplesKey, DefaultGraphicsShadowMappingPCFSamples)},
				/* NOTE: the initialiser order must follow the declaration order (-Wreorder, an
				 * error in the Debug configuration): m_cascadeBlendRatio and m_normalOffsetTexels
				 * are declared before m_PCFMethod and m_fragmentColor. */
				m_cascadeBlendRatio{std::clamp(settings.getOrSetDefault< float >(GraphicsShadowMappingCascadeBlendRatioKey, DefaultGraphicsShadowMappingCascadeBlendRatio), 0.0F, 0.5F)},
				m_normalOffsetTexels{LightGenerator::cascadeNormalOffset(settings)},
				m_PCFMethod{stringToPCFMethod(settings.getOrSetDefault< std::string >(GraphicsShadowMappingPCFMethodKey, DefaultGraphicsShadowMappingPCFMethod))},
				m_fragmentColor{fragmentColor},
				m_PCFEnabled{settings.getOrSetDefault< bool >(GraphicsShadowMappingEnablePCFKey, DefaultGraphicsShadowMappingEnablePCF)}
			{

			}

			/**
			 * @brief Adds to a program key the settings this generator writes in the GLSL (the shadow filtering).
			 * @warning A new setting read by the constructor and written in the source is added here.
			 * @param key A reference to the key.
			 */
			void
			addCodegenInputs (Base::ExactKey & key) const noexcept
			{
				key.add(m_PCFEnabled);
				key.add(m_PCFMethod);
				key.add(m_PCFSample);
				key.add(m_normalOffsetTexels);
				key.add(m_cascadeBlendRatio);
				key.add(m_receivesShadows);
			}

			/** @brief The GLSL float the sea term leaves for the reactive mask: how far a temporal pass should give up its
			 * history at this fragment, where the sea's caustics move the light (0 to 0.49: a GRADED value, under the mark
			 * that throws a history away). Declared only by a pass that generates the sea term (declaresSeaReactive()). */
			static constexpr auto SeaReactiveVariable{"seaReactive"};

			/**
			 * @brief Returns the GLSL of the fullscreen pass which shades ONE directional light from the G-buffer
			 * (Graphics::DeferredLightResolve): every pixel which carries the deferred directional lighting bit, once, where the
			 * forward passes shade every surface drawn.
			 * @note The same terms as the forward pass, from the same functions: the shadow map and its filter, the clouds, the sea, the
			 * smoke, the base lobe. Set 0 is the G-buffer (Graphics::DeferredGeometryGLSL), set 1 the light's own (Scenes::LightSet:
			 * the block, the shadow map), set 2 the bindless textures. The colour output is ADDED to the scene, the second one,
			 * the reactive mask, is a maximum.
			 * @param settings A reference to the settings: the filter of the shadow maps.
			 * @param shadow The shadow map the light reads.
			 * @param writesReactive Whether the pass has the reactive mask as its second attachment.
			 * @return std::string
			 */
			[[nodiscard]]
			static std::string deferredDirectionalFragmentShader (Settings & settings, DeferredDirectionalShadow shadow, bool writesReactive) noexcept;

			/**
			 * @brief Returns whether the fragment code of this pass declares SeaReactiveVariable: the pass of a
			 * directional light, over a surface that is not a volume's interface, with the bindless textures the sea term
			 * reads — the conditions generatePBRFragmentShader() generates the sea term under.
			 * @note For the shader being generated, once the material declared its surface and when the lighting is
			 * generated. A pipeline is configured from the pass type (Graphics::renderPassIsDirectionalLightPass()).
			 * @param generator A reference to the generator.
			 * @return bool
			 */
			[[nodiscard]]
			bool declaresSeaReactive (const Generator::Abstract & generator) const noexcept;

			/**
			 * @brief Returns whether this is generating the ambient pass.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isAmbientPass () const noexcept
			{
				return m_renderPassType == Graphics::RenderPassType::AmbientPass;
			}

			/**
			 * @brief Declares the variable used by the fragment shader to get the surface ambient color.
			 * @param colorVariableName A reference to a string for GLSL variable holding the surface ambient color.
			 */
			void
			declareSurfaceAmbient (const std::string & colorVariableName) noexcept
			{
				m_surfaceAmbientColor = colorVariableName;
			}

			/**
			 * @brief Declares the variable used by the fragment shader to get the surface diffuse color.
			 * @param colorVariableName A reference to a string for GLSL variable holding the surface diffuse color.
			 */
			void
			declareSurfaceDiffuse (const std::string & colorVariableName) noexcept
			{
				m_surfaceDiffuseColor = colorVariableName;
			}

			/**
			 * @brief Declares the variable used by the fragment shader to get the surface specular color and option.
			 * @warning colorVariableName is stored but currently read by no generator: the Blinn-Phong
			 * specular codegen that used to consume it was deleted with the rest of that machinery. Only
			 * shininessAmountVariableName still has an effect, through roughnessShaderExpression()'s
			 * Beckmann-style shininess-to-roughness fallback for a material that never declares roughness.
			 * @param colorVariableName A reference to a string for GLSL variable holding the surface specular color.
			 * @param shininessAmountVariableName A reference to a string for GLSL variable holding the surface shininess factor. Default, 200.0.
			 */
			void
			declareSurfaceSpecular (const std::string & colorVariableName, const std::string & shininessAmountVariableName = {}) noexcept
			{
				m_surfaceSpecularColor = colorVariableName;

				if ( shininessAmountVariableName.empty() )
				{
					m_surfaceShininessAmount = "(200.0)";
				}
				else
				{
					m_surfaceShininessAmount = shininessAmountVariableName;
				}
			}

			/**
			 * @brief Declares the variable used by the fragment shader to get the surface opacity.
			 * @param amountVariableName A reference to a string for the GLSL variable holding the surface opacity amount.
			 */
			void
			declareSurfaceOpacity (const std::string & amountVariableName) noexcept
			{
				m_surfaceOpacityAmount = amountVariableName;

				m_useOpacity = true;
			}

			/**
			 * @brief Declares the surface auto-illumination as a single scalar amount, tinted by the
			 * surface diffuse/albedo color rather than by its own color.
			 * @note Unlike the two-argument overload below, this does not set m_useAutoIllumination, so
			 * materialPropertiesExpression() will not publish an emissive mask for it. No current caller
			 * uses this overload (StandardResource always goes through the two-argument, PBR-tinted one).
			 * @param amountVariableName A reference to a string for GLSL variable holding the surface auto-illumination amount.
			 */
			void
			declareSurfaceAutoIllumination (const std::string & amountVariableName) noexcept
			{
				m_surfaceAutoIlluminationAmount = amountVariableName;
			}

			/**
			 * @brief Declares the variable used by the fragment shader to get the surface auto-illumination (PBR mode).
			 * @param colorVariableName A reference to a string for GLSL variable holding the surface auto-illumination color.
			 * @param amountVariableName A reference to a string for GLSL variable holding the surface auto-illumination amount.
			 */
			void
			declareSurfaceAutoIllumination (const std::string & colorVariableName, const std::string & amountVariableName) noexcept
			{
				m_surfaceAutoIlluminationColor = colorVariableName;
				m_surfaceAutoIlluminationAmount = amountVariableName;
				m_useAutoIllumination = true;
			}

			/**
			 * @brief Declares the variable used by the fragment shader to get the baked ambient occlusion.
			 * @param valueVariableName A reference to a string for GLSL variable holding the AO value (0.0-1.0).
			 * @param intensityVariableName A reference to a string for GLSL variable holding the AO intensity multiplier.
			 */
			void
			declareSurfaceAmbientOcclusion (const std::string & valueVariableName, const std::string & intensityVariableName) noexcept
			{
				m_surfaceAmbientOcclusion = valueVariableName;
				m_surfaceAOIntensity = intensityVariableName;
				m_useAmbientOcclusion = true;
			}

			/**
			 * @brief Declares the interstage vertex color whose ALPHA channel carries the occlusion a
			 * vegetation generator baked per vertex.
			 * @note It composes with whatever the material declared rather than replacing it: a bark
			 * material with its own AO texture keeps it, and the canopy density multiplies on top.
			 * @note ⚠️ A density estimate, not ray-traced occlusion — a shading hint, never a
			 * photometric quantity. See emeraude-base `src/VertexFactory/AGENTS.md` § Vegetation.
			 * @param vertexColorVariableName A reference to a string for the GLSL variable holding the
			 * interstage vertex color. The NAME, never an expression.
			 */
			void
			declareVegetationBakedOcclusion (const std::string & vertexColorVariableName) noexcept
			{
				m_vegetationVertexColor = vertexColorVariableName;
			}

			/**
			 * @brief Returns whether the lighting reads the vegetation's baked occlusion, i.e. needs the interstage vertex color.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasVegetationBakedOcclusion () const noexcept
			{
				return !m_vegetationVertexColor.empty();
			}

			/**
			 * @brief Declares the variable holding the surface's atmospheric-fog response.
			 * @note Packed into the material-properties G-buffer A channel, high nibble, and read
			 * by AtmosphericFog. Undeclared means 1.0 — fully fogged.
			 * @param valueVariableName A reference to a string for the GLSL variable.
			 */
			void
			declareSurfaceFogResponse (const std::string & valueVariableName) noexcept
			{
				m_surfaceFogResponse = valueVariableName;
			}

			/**
			 * @brief Returns the expression of the share of the air of the scene the surface takes, empty when the material declares none (all of it).
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			surfaceFogResponse () const noexcept
			{
				return m_surfaceFogResponse;
			}

			/**
			 * @brief Declares the variable holding the surface's post-process ambient occlusion response.
			 * @note Packed into the material-properties G-buffer G channel, high nibble (times the AO texture's intensity
			 * when there is one), and read by SSAO and RTAO. Undeclared means 1.0 — fully occluded.
			 * @param valueVariableName A reference to a string for the GLSL variable.
			 */
			void
			declareSurfaceAOResponse (const std::string & valueVariableName) noexcept
			{
				m_surfaceAOResponse = valueVariableName;
			}

			/**
			 * @brief Declares the variable holding the surface's depth-of-field response.
			 * @note Packed into the material-properties G-buffer A channel, low nibble, and read
			 * by DepthOfField. Undeclared means 1.0 — fully defocused.
			 * @param valueVariableName A reference to a string for the GLSL variable.
			 */
			void
			declareSurfaceDoFMask (const std::string & valueVariableName) noexcept
			{
				m_surfaceDoFMask = valueVariableName;
			}

			/**
			 * @brief Declares the GLSL value (1 or 0) saying whether this surface is the visible face of light sources.
			 * @note Packed into the material-properties G-buffer R channel, low nibble, bit 1
			 * (Material::Interface::lightFaceExpression(), graphics doc 13-12 § 42). Undeclared = not a light face.
			 * @param valueVariableName The GLSL expression, or an empty string.
			 */
			void
			declareSurfaceLightFace (const std::string & valueVariableName) noexcept
			{
				m_surfaceLightFace = valueVariableName;
			}

			/**
			 * @brief Declares the GLSL condition under which this surface publishes the DEFERRED-LIGHTING bit.
			 * @note Packed into the material-properties G-buffer R channel, low nibble (bit 0,
			 * Graphics::DeferredLighting::MaterialPropertiesBit). A pixel carrying it is lit by the deferred
			 * light resolve for the unshadowed, unprojected point and spot lights, whose forward passes the
			 * scene then skips for this material. The condition MUST be the GPU half of the material's
			 * Material::Interface::deferredLightingEligible(): the two disagreeing means a lamp counted twice
			 * or not at all. Undeclared means never.
			 * @param condition A GLSL boolean expression (material uniform reads, no varying).
			 */
			void
			declareDeferredLightingCondition (const std::string & condition) noexcept
			{
				m_deferredLightingCondition = condition;
			}

			/**
			 * @brief Declares whether the instance drawn receives the shadows (RenderableInstance::Abstract::isShadowReceivingEnabled()).
			 * @note One bit of the material-properties G-buffer (Graphics::DeferredLightResolve::RefusedShadowsBit): the contact shadows
			 * and the deferred directional lights read it, where a forward light pass is chosen without its shadow map. Default true.
			 * @param state The state.
			 */
			void
			declareShadowReceiving (bool state) noexcept
			{
				m_receivesShadows = state;
			}

			/**
			 * @brief Declares a per-pixel reflectivity map for the G-buffer material properties output.
			 * @param valueVariableName The GLSL variable name of the sampled reflectivity map (luminance).
			 */
			void
			declareSurfaceReflectivityMap (const std::string & valueVariableName) noexcept
			{
				m_surfaceReflectivityMap = valueVariableName;
				m_useReflectivityMap = true;
			}

			/**
			 * @brief Returns whether normal mapping is active for this light generator.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			usesNormalMapping () const noexcept
			{
				return m_useNormalMapping;
			}

			/**
			 * @brief Declares the variable used by the fragment shader to get the current sample from the normal map.
			 * @param vectorVariableName A reference to string for GLSL variable holding the surface normal.
			 */
			void
			declareSurfaceNormal (const std::string & vectorVariableName) noexcept
			{
				m_surfaceNormalVector = vectorVariableName;

				m_useNormalMapping = true;
			}

			/**
			 * @brief Declares the variable used by the fragment shader to get the surface normal map sampler.
			 * @param normalMap A reference to string for GLSL variable holding the surface normal map.
			 * @param textureCoordinates A reference to the used texture coordinates. Default, the first one.
			 * @param scale A reference to string for the GLSL variable holding the normal map scale. Default 1.0.
			 */
			void
			declareSurfaceNormalMapSampler (const std::string & normalMap, const std::string & textureCoordinates = {}, const std::string & scale = {}) noexcept
			{
				m_normalMap = normalMap;
				m_normalMapTextureCoordinates = textureCoordinates;

				if ( scale.empty() )
				{
					m_normalMapScale = "1.0";
				}
				else
				{
					m_normalMapScale = scale;
				}

				m_useNormalMapping = true;
			}

			/**
			 * @brief Declares the variable used by the fragment shader to get the surface reflection map sampler and amount.
			 * @param colorVariableName A reference to string for the GLSL variable holding the surface reflection sample.
			 * @param amountVariableName A reference to string for the GLSL variable holding the reflection amount. Default 0.5.
			 */
			void
			declareSurfaceReflection (const std::string & colorVariableName, const std::string & amountVariableName = {}) noexcept
			{
				m_surfaceReflectionColor = colorVariableName;

				if ( amountVariableName.empty() )
				{
					m_surfaceReflectionAmount = "(0.5)";
				}
				else
				{
					m_surfaceReflectionAmount = amountVariableName;
				}

				m_useReflection = true;
			}

			/**
			 * @brief Declares the surface reflection as ARTISTIC: an explicitly authored
			 * cubemap texture the post-processing must never replace.
			 * @note The material then publishes a ZERO reflectivity to the G-buffer nibble,
			 * keeping SSR/RTR off this surface. The scene-coherent modes (environment "auto",
			 * render-target probe) stay overridable — see docs/reflection-pipeline.md
			 * ("reflection cost ladder"). An explicit ReflectivityMap keeps priority over
			 * this flag: an artist asking for per-pixel post-process control is obeyed.
			 */
			void
			declareReflectionArtistic () noexcept
			{
				m_reflectionArtistic = true;
			}

			/**
			 * @brief Declares the surface reflection source as an ABSOLUTE luminance — a
			 * render target (probe/mirror), i.e. the RENDERED SCENE re-read.
			 * @note The environment luminance scale then NEVER applies to the reflected
			 * color: only what comes out of the normalized SKY cubemap gets it. Measured
			 * before this: a probe reflection burned to 8000 nits under a clear-sky manifest.
			 */
			void
			declareReflectionSourceAbsolute (float sourceScale = 1.0F) noexcept
			{
				m_reflectionSourceAbsolute = true;
				m_reflectionSourceScale = sourceScale;
			}

			/**
			 * @brief Declares the surface refraction source as an ABSOLUTE luminance (render target).
			 * @copydetails declareReflectionSourceAbsolute()
			 */
			void
			declareRefractionSourceAbsolute (float sourceScale = 1.0F) noexcept
			{
				m_refractionSourceAbsolute = true;
				m_refractionSourceScale = sourceScale;
			}

			/**
			 * @brief Declares the variable used by the fragment shader to get the surface refraction map sampler and amount.
			 * @param colorVariableName A reference to string for the GLSL variable holding the surface refraction sample.
			 * @param amountVariableName A reference to string for the GLSL variable holding the refraction amount. Default 0.5.
			 * @param iorVariableName A reference to string for the GLSL variable holding the refraction IOR. Default 1.0.
			 */
			void
			declareSurfaceRefraction (const std::string & colorVariableName, const std::string & amountVariableName = {}, const std::string & iorVariableName = {}) noexcept
			{
				m_surfaceRefractionColor = colorVariableName;

				if ( amountVariableName.empty() )
				{
					m_surfaceRefractionAmount = "(0.0)";
				}
				else
				{
					m_surfaceRefractionAmount = amountVariableName;
				}

				if ( iorVariableName.empty() )
				{
					m_surfaceRefractionIOR = "(1.0)";
				}
				else
				{
					m_surfaceRefractionIOR = iorVariableName;
				}

				m_useRefraction = true;
			}

			/**
			 * @brief Declares the variable used by the fragment shader to get the surface albedo (base color).
			 * @param colorVariableName A reference to a string for GLSL variable holding the surface albedo.
			 */
			void
			declareSurfaceAlbedo (const std::string & colorVariableName) noexcept
			{
				m_surfaceAlbedo = colorVariableName;
			}

			/**
			 * @brief Declares the variable used by the fragment shader to get the surface roughness.
			 * @param valueVariableName A reference to a string for GLSL variable holding the surface roughness (0.0 = mirror, 1.0 = diffuse).
			 */
			void
			declareSurfaceRoughness (const std::string & valueVariableName) noexcept
			{
				m_surfaceRoughness = valueVariableName;
			}

			/**
			 * @brief Declares the variable used by the fragment shader to get the surface metalness.
			 * @param valueVariableName A reference to a string for GLSL variable holding the surface metalness (0.0 = dielectric, 1.0 = metal).
			 */
			void
			declareSurfaceMetalness (const std::string & valueVariableName) noexcept
			{
				m_surfaceMetalness = valueVariableName;
			}

			/**
			 * @brief Declares the variable used by the fragment shader to get the IBL (Image-Based Lighting) intensity.
			 * @note This controls the contribution of environment cubemaps (reflection/refraction) in PBR mode.
			 * @param valueVariableName A reference to a string for GLSL variable holding the IBL intensity (0.0 = none, 1.0 = full).
			 */
			void
			declareSurfaceIBLIntensity (const std::string & valueVariableName) noexcept
			{
				m_surfaceIBLIntensity = valueVariableName;
			}

			/**
			 * @brief Declares the variables used by the fragment shader for the clear coat layer.
			 * @param factorVariableName A reference to a string for GLSL variable holding the clear coat factor (0.0 = none, 1.0 = full coat).
			 * @param roughnessVariableName A reference to a string for GLSL variable holding the clear coat roughness (0.0 = mirror, 1.0 = diffuse).
			 */
			void
			declareSurfaceClearCoat (const std::string & factorVariableName, const std::string & roughnessVariableName) noexcept
			{
				m_surfaceClearCoatFactor = factorVariableName;
				m_surfaceClearCoatRoughness = roughnessVariableName;
				m_useClearCoat = true;
			}

			/**
			 * @brief Declares the variable used by the fragment shader for the clear coat normal map.
			 * @param normalVariableName A reference to a string for GLSL variable holding the clear coat normal (tangent space).
			 */
			void
			declareSurfaceClearCoatNormal (const std::string & normalVariableName) noexcept
			{
				m_surfaceClearCoatNormal = normalVariableName;
			}

			/**
			 * @brief Declares how much the normals averaged in the surface normal agree: the length of their mean, 1 for one and
			 * the same normal, 0.5 for leaves turned every way and all facing the viewer.
			 * @note For a surface which stands for many (an imposter): the mean direction alone lights it as one smooth sheet, up
			 * to twice too much with the sun behind the viewer, and not at all with the sun on the side. The diffuse term
			 * of the direct light then takes the mean of the clamped cosines of its normals instead of the cosine of their mean, and its
			 * specular lobe is widened by the spread of these normals. The G-buffer holds it on 4 bits (packedNormalAgreement()).
			 * The clear coat, the subsurface and the line lights ignore it.
			 * @param variableName A reference to a string for the GLSL variable, a float in [0, 1].
			 */
			void
			declareSurfaceNormalAgreement (const std::string & variableName) noexcept
			{
				m_surfaceNormalAgreement = variableName;
			}

			/**
			 * @brief Declares how far the surface stands from the geometry drawn, for the look-up in the shadow maps, for the depth, and
			 * for the distance and the direction of the lights which stand in the scene (point, spot, line).
			 * @note For a flat geometry which shows a volume (an imposter): looked up where the card stands, the shadow of the
			 * object on itself is the straight line where its card crosses the one that faces the light. Where there is a G-buffer the
			 * surface writes its own depth (Generator::SceneRendering): what is rebuilt from it then stands on the volume.
			 * @param expression A GLSL vec3 expression in world space, from the geometry to the surface. Read several times.
			 */
			void
			declareSurfaceRelief (const std::string & expression) noexcept
			{
				m_surfaceRelief = expression;
			}

			/**
			 * @brief Returns how far the surface stands from the geometry drawn (declareSurfaceRelief()), empty when it is the geometry.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			surfaceRelief () const noexcept
			{
				return m_surfaceRelief;
			}

			/**
			 * @brief Declares the clear coat's OWN environment reflection for the ambient pass.
			 * @warning ⚠️ Declared from the MATERIAL's fragment generation, never from
			 * setupLightGenerator(): the two variables only exist when the material actually emits
			 * them (bindless environment cubemap, high quality, a coat normal map present), and
			 * those conditions are not knowable at setup time. Declaring them otherwise produces a
			 * shader that fails at RUNTIME with 'undeclared identifier' — the C++ compiles either
			 * way. The material's fragment code is generated BEFORE this generator's, which is what
			 * makes declaring there both possible and correct.
			 * @param normalVariableName The coat normal in WORLD space.
			 * @param colorVariableName The prefiltered environment sampled along it, at the COAT's roughness.
			 */
			void
			declareSurfaceClearCoatReflection (const std::string & normalVariableName, const std::string & colorVariableName) noexcept
			{
				m_surfaceClearCoatReflectionNormal = normalVariableName;
				m_surfaceClearCoatReflectionColor = colorVariableName;
			}

			/**
			 * @brief Declares the variables used by the fragment shader for subsurface scattering.
			 * @param intensityVariableName A reference to a string for GLSL variable holding the SSS intensity.
			 * @param colorVariableName A reference to a string for GLSL variable holding the SSS color.
			 * @param radiusVariableName A reference to a string for GLSL variable holding the SSS scatter radius.
			 */
			void
			declareSurfaceSubsurface (const std::string & intensityVariableName, const std::string & colorVariableName, const std::string & radiusVariableName) noexcept
			{
				m_surfaceSubsurfaceIntensity = intensityVariableName;
				m_surfaceSubsurfaceColor = colorVariableName;
				m_surfaceSubsurfaceRadius = radiusVariableName;
				m_useSubsurface = true;
			}

			/**
			 * @brief Declares the variable used by the fragment shader for the subsurface thickness map.
			 * @param thicknessVariableName A reference to a string for GLSL variable holding per-pixel thickness.
			 */
			void
			declareSurfaceSubsurfaceThickness (const std::string & thicknessVariableName) noexcept
			{
				m_surfaceSubsurfaceThickness = thicknessVariableName;
				m_useSubsurfaceThicknessMap = true;
			}

			/**
			 * @brief Declares the variables used by the fragment shader for the sheen layer.
			 * @param colorVariableName A reference to a string for GLSL variable holding the sheen color.
			 * @param roughnessVariableName A reference to a string for GLSL variable holding the sheen roughness.
			 */
			void
			declareSurfaceSheen (const std::string & colorVariableName, const std::string & roughnessVariableName) noexcept
			{
				m_surfaceSheenColor = colorVariableName;
				m_surfaceSheenRoughness = roughnessVariableName;
				m_useSheen = true;
			}

			/**
			 * @brief Declares surface anisotropy for anisotropic specular highlights.
			 * @param anisotropyVariableName A reference to a string for GLSL variable holding the anisotropy value (-1..1).
			 * @param rotationVariableName A reference to a string for GLSL variable holding the anisotropy rotation (0..1).
			 */
			void
			declareSurfaceAnisotropy (const std::string & anisotropyVariableName, const std::string & rotationVariableName) noexcept
			{
				m_surfaceAnisotropy = anisotropyVariableName;
				m_surfaceAnisotropyRotation = rotationVariableName;
				m_useAnisotropy = true;
			}

			/**
			 * @brief Declares per-pixel anisotropy direction from a texture (KHR_materials_anisotropy).
			 * @param directionVariableName A reference to a string for GLSL vec2 variable holding the tangent-space direction.
			 */
			void
			declareSurfaceAnisotropyDirection (const std::string & directionVariableName) noexcept
			{
				m_surfaceAnisotropyDirection = directionVariableName;
			}

			/**
			 * @brief Declares the variables used by the fragment shader for PBR transmission.
			 * @param factorVariableName A reference to a string for GLSL variable holding the transmission factor (0.0 = opaque, 1.0 = fully transmissive).
			 * @param attenuationColorVariableName A reference to a string for GLSL variable holding the Beer's law attenuation color.
			 * @param transmissionColorVariableName A reference to a string for GLSL variable holding the sampled transmission color (from cubemap).
			 * @param attenuationDistanceVariableName A reference to a string for GLSL variable holding the Beer's law attenuation distance.
			 * @param thicknessVariableName A reference to a string for GLSL variable holding the material thickness.
			 * @param transmissionIsSceneRadiance Set when the transmission color was sampled from the
			 * GRAB PASS rather than from the environment cubemap. It changes the UNIT of the source and
			 * therefore whether it must be scaled by the environment luminance — see
			 * transmissionIsSceneRadiance(). Default false (cubemap).
			 */
			void
			declareSurfaceTransmission (const std::string & factorVariableName, const std::string & transmissionColorVariableName, const std::string & attenuationColorVariableName, const std::string & attenuationDistanceVariableName, const std::string & thicknessVariableName, bool transmissionIsSceneRadiance = false) noexcept
			{
				m_surfaceTransmissionFactor = factorVariableName;
				m_surfaceTransmissionColor = transmissionColorVariableName;
				m_surfaceAttenuationColor = attenuationColorVariableName;
				m_surfaceAttenuationDistance = attenuationDistanceVariableName;
				m_surfaceThicknessFactor = thicknessVariableName;
				m_useTransmission = true;
				m_transmissionIsSceneRadiance = transmissionIsSceneRadiance;
			}

			/**
			 * @brief Declares the transmissive surface as the INTERFACE of a volume: the volume lies behind its front
			 * face, and a fragment of its back face is seen from INSIDE that volume (a sea seen from under it).
			 * @note On a back face the index is inverted — Schlick's term takes the cosine of the TRANSMITTED angle and
			 * the reflection is total past the critical angle (Snell's window) — and what that mirror shows is the
			 * volume itself, never the environment above it: the volume's diffuse reflectance, lit from the OTHER side
			 * of the surface (its outward normal) by the sky in the ambient pass and by each direct light in its pass.
			 * @note To call after declareSurfaceTransmission(). A material that does not call it generates the code it
			 * always did.
			 * @param volumeReflectanceVariableName A reference to a string for the GLSL vec3 holding the diffuse
			 * reflectance of the volume, per channel.
			 */
			void
			declareSurfaceVolumeInterface (const std::string & volumeReflectanceVariableName) noexcept
			{
				m_surfaceVolumeReflectance = volumeReflectanceVariableName;
				m_surfaceIsVolumeInterface = true;
			}

			/**
			 * @brief Returns the GLSL expression of the cosine of the TRANSMITTED angle of a volume's interface seen
			 * from INSIDE the volume: cos²θt = 1 − n² sin²θi, zero from the critical angle on.
			 * @note ONE expression for the ambient pass and the light passes: Schlick's term at this cosine is the
			 * interface's reflectance from inside, exactly 1 where the reflection is total.
			 * @param NdotVExpression The GLSL expression giving the cosine of the view's incidence on the interface.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			interfaceCosineExpression (const std::string & NdotVExpression) const noexcept
			{
				const std::string index{m_useMaterialIOR ? m_surfaceMaterialIOR : std::string{"1.5"}};

				return "sqrt(max(1.0 - " + index + " * " + index + " * (1.0 - " + NdotVExpression + " * " + NdotVExpression + "), 0.0))";
			}

			/**
			 * @brief Returns the GLSL statements declaring `interfaceFresnel` (float): the reflectance of a volume's
			 * interface seen from INSIDE the volume (Schlick at interfaceCosineExpression()).
			 * @param NdotVExpression The GLSL expression giving the cosine of the view's incidence on the interface.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			interfaceFresnelDeclaration (const std::string & NdotVExpression) const noexcept
			{
				return
					"const float interfaceCosine = " + this->interfaceCosineExpression(NdotVExpression) + ";\n"
					"const float interfaceF0 = " + this->dielectricF0Expression() + ";\n"
					"const float interfaceFresnel = interfaceF0 + (1.0 - interfaceF0) * pow(1.0 - interfaceCosine, 5.0);\n";
			}

			/**
			 * @brief Returns whether the transmitted color is already an absolute scene luminance.
			 *
			 * The environment cubemap is a NORMALIZED [0,1] source, so a reflection or a transmission
			 * sampled from it must be multiplied by the sky luminance to become a luminance. The GRAB
			 * PASS is not: it is a copy of the rendered scene, in nits, so scaling it again multiplies
			 * the whole scene by the sky luminance a second time.
			 *
			 * @return bool
			 */
			[[nodiscard]]
			bool
			transmissionIsSceneRadiance () const noexcept
			{
				return m_transmissionIsSceneRadiance;
			}

			/**
			 * @brief Keeps the indirect diffuse light of the scene in the ambient program, whatever provider the post-processing runs.
			 * @note For what no provider can reach, because the G-buffer does not hold it: a blended sprite (a smoke).
			 */
			void
			keepIndirectDiffuse () noexcept
			{
				m_keepsIndirectDiffuse = true;
			}

			/**
			 * @brief Declares the variables used by the fragment shader for PBR iridescence (thin-film interference).
			 * @param factorVariableName A reference to a string for GLSL variable holding the iridescence factor (0.0-1.0).
			 * @param iorVariableName A reference to a string for GLSL variable holding the thin film IOR.
			 * @param thicknessMinVariableName A reference to a string for GLSL variable holding the minimum film thickness (nm).
			 * @param thicknessMaxVariableName A reference to a string for GLSL variable holding the maximum film thickness (nm).
			 * @param thicknessMapVariableName A reference to a string for the GLSL variable holding the
			 * thickness map's G channel, already resolved to [0,1]. Leave EMPTY when the material
			 * declares no thickness map: the spec's fallback is then the MAXIMUM thickness, which is
			 * what iridescenceThicknessExpression() returns.
			 */
			void
			declareSurfaceIridescence (const std::string & factorVariableName, const std::string & iorVariableName, const std::string & thicknessMinVariableName, const std::string & thicknessMaxVariableName, const std::string & thicknessMapVariableName = {}) noexcept
			{
				m_surfaceIridescenceFactor = factorVariableName;
				m_surfaceIridescenceIOR = iorVariableName;
				m_surfaceIridescenceThicknessMin = thicknessMinVariableName;
				m_surfaceIridescenceThicknessMax = thicknessMaxVariableName;
				m_surfaceIridescenceThicknessMap = thicknessMapVariableName;
				m_useIridescence = true;
			}

			/**
			 * @brief Returns the GLSL expression for the DIELECTRIC F0, as a scalar.
			 * @note Derived from KHR_materials_ior when the material carries one, and further
			 * weighted by KHR_materials_specular's factor when present. Falls back to the 0.04 of
			 * a common dielectric.
			 * @warning ⚠️ Three ambient branches used to hardcode 0.04 and ignore the material IOR
			 * outright — a glass authored at ior 1.7 reflected like ior 1.5. Use this, never a
			 * literal.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			dielectricF0Expression () const noexcept
			{
				if ( !m_useMaterialIOR )
				{
					return "0.04";
				}

				/* NOTE: not const, so the return below moves it. */
				std::string base = "pow((" + m_surfaceMaterialIOR + " - 1.0) / (" + m_surfaceMaterialIOR + " + 1.0), 2.0)";

				if ( m_useKHRSpecular )
				{
					return "min(" + base + " * " + m_surfaceKHRSpecularFactor + ", 1.0)";
				}

				return base;
			}

			/**
			 * @brief Emits the GLSL declaring an ambient-pass Fresnel term as a vec3.
			 * @note ⚠️⚠️ THE single place where iridescence enters an ambient Fresnel. Four ambient
			 * branches compute a Fresnel split — refraction, reflection+transmission, reflection
			 * only, thin-surface transmission — and only ONE of them used to know about
			 * iridescence, so a surface that was both iridescent and transmissive rendered
			 * iridescent in the light passes and plainly dielectric in the ambient one. Route every
			 * split through here; never write a Schlick term inline again.
			 * @note KHR_materials_iridescence REPLACES the Fresnel term, it is not layered on top:
			 * the thin film IS the reflectance of the interface.
			 * @param variableName The name of the vec3 to declare.
			 * @param F0Expression The GLSL expression giving F0, as a vec3.
			 * @param NdotVExpression The GLSL expression giving the cosine of the view angle.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			ambientFresnelDeclaration (const std::string & variableName, const std::string & F0Expression, const std::string & NdotVExpression) const noexcept
			{
				const auto F0 = variableName + "F0";

				const std::string code{"const vec3 " + F0 + " = " + F0Expression + ";\n"};

				const auto schlick = F0 + " + (vec3(1.0) - " + F0 + ") * pow(1.0 - " + NdotVExpression + ", 5.0)";

				if ( !m_useIridescence )
				{
					return code + "const vec3 " + variableName + " = " + schlick + ";\n";
				}

				return code +
					"const vec3 " + variableName + " = mix(" + schlick + ", emEvalIridescence(1.0, " +
					m_surfaceIridescenceIOR + ", " + NdotVExpression + ", " + this->iridescenceThicknessExpression() + ", " + F0 + "), " +
					m_surfaceIridescenceFactor + ");\n";
			}

			/**
			 * @brief Returns the GLSL expression giving the thin film thickness in nanometres.
			 * @note ⚠️ Both the ambient pass and the light passes MUST use this — they used to
			 * disagree, `mix(min, max, 0.5)` in the ambient against `mix(min, max, 1.0)` in the
			 * light passes, which gave the same surface two different films depending on the pass.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			iridescenceThicknessExpression () const noexcept
			{
				/* ⚠️ SPEC, not a placeholder: without a thickness map KHR_materials_iridescence
				 * says the film thickness is the MAXIMUM, never the midpoint. */
				const auto weight = m_surfaceIridescenceThicknessMap.empty() ? std::string{"1.0"} : m_surfaceIridescenceThicknessMap;

				return "mix(" + m_surfaceIridescenceThicknessMin + ", " + m_surfaceIridescenceThicknessMax + ", " + weight + ")";
			}

			/**
			 * @brief Declares the material IOR for physically-correct dielectric F0 computation.
			 * @note When set, F0 = ((ior-1)/(ior+1))^2 replaces the default 0.04 for dielectrics (KHR_materials_ior).
			 * @param iorVariableName The GLSL expression for the material IOR.
			 */
			void
			declareSurfaceMaterialIOR (const std::string & iorVariableName) noexcept
			{
				m_surfaceMaterialIOR = iorVariableName;
				m_useMaterialIOR = true;
			}

			/**
			 * @brief Declares the variables used for KHR_materials_specular (factor + color tint for dielectric F0).
			 * @param factorVariableName The GLSL expression for the specular factor.
			 * @param colorVariableName The GLSL expression for the specular color factor (vec4).
			 */
			void
			declareSurfaceKHRSpecular (const std::string & factorVariableName, const std::string & colorVariableName) noexcept
			{
				m_surfaceKHRSpecularFactor = factorVariableName;
				m_surfaceKHRSpecularColor = colorVariableName;
				m_useKHRSpecular = true;
			}

			/**
			 * @brief Declares the emissive strength HDR multiplier (KHR_materials_emissive_strength).
			 * @param variableName The GLSL expression for the emissive strength value.
			 */
			void
			declareSurfaceEmissiveStrength (const std::string & variableName) noexcept
			{
				m_surfaceEmissiveStrength = variableName;
			}

			/**
			 * @brief Returns a GLSL expression for the surface roughness.
			 * @note For PBR materials, returns the roughness variable directly.
			 * For Phong materials, converts shininess to roughness using the Beckmann approximation.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string roughnessShaderExpression () const noexcept;

			/** @brief GLSL variable name for the ambient pass's base perceptual roughness after the geometric specular antialiasing: the split-sum lookup and the G-buffer write read it (SceneRendering, hence public). */
			static constexpr auto AmbientFilteredRoughness{"ambientFilteredRoughness"};

			/** @brief The inputs of specularAntialiasedRoughness(), named so that a caller cannot swap two GLSL expressions. */
			struct SpecularAntialiasingInput final
			{
				/** @brief The name of the `const float` declared, the filtered perceptual roughness. Also the prefix of the temporaries. */
				std::string_view outputVariable;
				/** @brief A GLSL expression of the unit shading normal, the normal-mapped one when there is a normal map (the detail the filter exists for). */
				std::string_view normalExpression;
				/** @brief A GLSL expression of the perceptual roughness. */
				std::string_view roughnessExpression;
			};

			/**
			 * @brief Returns the GLSL statements of the geometric specular antialiasing (Tokuyoshi & Kaplanyan,
			 * "Improved Geometric Specular Antialiasing", I3D 2019; the Filament constants): the perceptual roughness
			 * widened by the screen-space variance of the shading normal, so a normal varying WITHIN the pixel is rough
			 * at pixel scale whatever the material says.
			 * @note The single implementation: the roughness written to the G-buffer (RTR, SSR) and the roughness of
			 * the direct lights' BRDF both come from it.
			 * @pre Emitted in uniform control flow: it takes screen-space derivatives.
			 * @param input The output name and the two GLSL expressions (views read during the call only).
			 * @return std::string
			 */
			[[nodiscard]]
			static std::string specularAntialiasedRoughness (const SpecularAntialiasingInput & input) noexcept;

			/**
			 * @brief Returns a GLSL expression for the surface metalness.
			 * @note For PBR materials, returns the metalness variable directly.
			 * For non-PBR materials, returns "0.0" (dielectric).
			 * @return std::string
			 */
			[[nodiscard]]
			std::string metalnessShaderExpression () const noexcept;

			/**
			 * @brief Returns a GLSL expression for the final view-space normal.
			 * @note When normal mapping is active, returns "N" (the perturbed normal
			 * computed by the PBR lighting code). Otherwise, returns the interpolated
			 * geometric normal (svNormalViewSpace).
			 * @return std::string
			 */
			[[nodiscard]]
			std::string finalNormalViewSpaceExpression () const noexcept;

			/**
			 * @brief Returns a GLSL vec4 expression for the surface albedo (base color).
			 * @note For PBR materials, returns the albedo variable (texture sample or uniform).
			 * For Standard/Basic materials, returns the diffuse color variable.
			 * Falls back to white (neutral for indirect-light modulation).
			 * @return std::string
			 */
			[[nodiscard]]
			std::string albedoShaderExpression () const noexcept;

			/**
			 * @brief Returns a GLSL float expression for the surface DIFFUSE WEIGHT: the share of the
			 * incoming irradiance the diffuse lobe actually receives, `(1 - metalness) * (1 - transmission)`.
			 * @note ⚠️ This is the ALPHA lane of the albedo G-buffer attachment, whose RGB lanes carry
			 * the BASE colour. The attachment has two kinds of reader and the two lanes serve them
			 * apart: the indirect-diffuse combines (SSGI, RTGI) re-modulate their demodulated
			 * irradiance by `rgb * a` — multiplying by the base colour alone lights a metal, which has
			 * no diffuse lobe, and a transmissive surface, whose penetrating light leaves through the
			 * other side — while the reflections (RTR, SSR) read `rgb` as the Fresnel F0 of a metal.
			 * Folding the weight INTO the rgb lanes (Aug 2026, for one day) zeroed that F0 and killed
			 * every metal's reflection in both effects. Same demodulation convention as NVIDIA NRD
			 * (`baseColor * saturate(1 - metalness)`) and as the glTF dielectric BRDF, which mixes the
			 * diffuse lobe INTO the transmission by the transmission factor rather than adding to it.
			 * @note Measured: a `KHR_materials_transmission` glass, whose default base color is
			 * WHITE and which overwrites the G-buffer of everything behind it, turned into an
			 * opaque milky plate under RTGI — it was receiving the full sky irradiance as if it
			 * were a Lambertian sheet of paper.
			 * @note A material declaring neither metalness nor transmission yields the literal "1.0".
			 * @return std::string
			 */
			[[nodiscard]]
			std::string diffuseWeightShaderExpression () const noexcept;

			/**
			 * @brief Returns a GLSL vec4 expression for the material properties G-buffer output.
			 * @note Encodes reflectivity, AO response, emissive mask and other properties
			 * as nibble-packed values based on the declared surface properties.
			 * Falls back to neutral defaults for undeclared properties.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string materialPropertiesExpression () const noexcept;

			/**
			 * @brief Returns whether the surface carries an opacity (a BLENDED material): its fragment
			 * colour alpha is the opacity, and the albedo G-buffer write weighs the diffuse lane by it.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			useOpacity () const noexcept
			{
				return m_useOpacity;
			}

			/**
			 * @brief Returns the variable name of the produced fragment color.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			fragmentColor () const noexcept
			{
				return m_fragmentColor;
			}

			/**
			 * @brief Generates the vertex shader light code.
			 * @param generator A reference to the shader generator.
			 * @param vertexShader A reference to the vertex shader.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateVertexShaderCode (Generator::Abstract & generator, AbstractVertexStage & vertexShader) const noexcept;

			/**
			 * @brief Generates the fragment shader light code.
			 * @param generator A reference to the shader generator.
			 * @param fragmentShader A reference to the fragment shader.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateFragmentShaderCode (Generator::Abstract & generator, FragmentShader & fragmentShader) const noexcept;

			/**
			 * @brief Returns a uniform block for a light type.
			 * @note A directional light has ONE layout, whatever the pass: neither useShadowMap nor useColorProjection changes it.
			 * @param set The set index.
			 * @param binding The binding point in the set.
			 * @param lightType The type of light.
			 * @param useShadowMap States the use of a shadow map.
			 * @param useColorProjection States the use of a color projection texture.
			 * @return Declaration::UniformBlock
			 * @todo The switch on lightType has no case for a light type outside
			 * {Directional, Point, Spot}; the default branch silently returns an invalid,
			 * zero-initialized block (set 0, binding 0, no type/usage) instead of asserting
			 * or reporting an error ("TODO: Fix this!" in the implementation).
			 */
			[[nodiscard]]
			static Declaration::UniformBlock getUniformBlock (uint32_t set, uint32_t binding, Graphics::LightType lightType, bool useShadowMap, bool useColorProjection) noexcept;

			/**
			 * @brief Returns the functions of a surface which stands for many (declareSurfaceNormalAgreement()): emSpreadRoughness, the
			 * roughness widened by the spread of its normals, and emSpreadDiffuseCosine, the mean of their clamped cosines.
			 * @return std::array< Declaration::Function, 2 >
			 */
			[[nodiscard]]
			static std::array< Declaration::Function, 2 > normalSpreadFunctions () noexcept;

			/**
			 * @brief Returns the agreement of the normals read back from the G-buffer, exactly 1 for the top of the nibble.
			 * @param materialProperties The GLSL vec4 read from the material-properties attachment.
			 * @return std::string A GLSL float expression.
			 */
			[[nodiscard]]
			static std::string unpackedNormalAgreement (const std::string & materialProperties) noexcept;

		private:

			/**
			 * @brief Declares the thin-film iridescence functions (Belcour & Barla 2017, the Khronos Sample Viewer's
			 * formulation): `emEvalIridescence(outsideIOR, filmIOR, cosTheta1, thicknessNm, baseF0)` and its spectral
			 * helper. ONE definition for the direct light and the ambient pass.
			 * @param fragmentShader A reference to the fragment shader.
			 */
			static void declareIridescenceFunctions (FragmentShader & fragmentShader) noexcept;

			/** @brief The GLSL expressions the shadow of the smoke is made of (smokeShadowCode()). */
			struct SmokeShadowTerms
			{
				/** @brief A uvec3 or more: the bits of the explosions, then the slots of the density and of the boxes. */
				std::string smoke;
				/** @brief The view's pre-exposure. */
				std::string preExposure;
				/** @brief The float variable which is dimmed. */
				std::string lightFactor;
				/** @brief The intensity of the light. */
				std::string intensity;
				/** @brief The surface, a vec3 in world space. */
				std::string position;
				/** @brief From the surface to the light, a vec3 in world space. */
				std::string toLight;
			};

			/**
			 * @brief Returns the functions of the base lobe (emFresnelSchlick, emDistributionGGX, emGeometrySchlickGGX,
			 * emGeometrySmith), in the order they call each other.
			 * @return std::array< Declaration::Function, 4 >
			 */
			[[nodiscard]]
			static std::array< Declaration::Function, 4 > baseLobeFunctions () noexcept;

			/**
			 * @brief Returns the agreement of the normals on 4 bits, for the low nibble of the material-properties G channel.
			 * @note 16 steps of 0.04 from 0.4 to 1: leaves turned every way and all facing the viewer have 0.5, and an agreement
			 * under 0.4 is lit like 0.4. The top of the nibble is one normal: every ordinary surface.
			 * @param agreement A GLSL float expression.
			 * @return std::string A GLSL uint expression.
			 */
			[[nodiscard]]
			static std::string packedNormalAgreement (const std::string & agreement) noexcept;

			/**
			 * @brief Returns the statements which dim the float `cloudShadow` by the clouds between the surface and a directional light.
			 * @param position The surface, a GLSL vec3 expression in world space, read several times.
			 * @return std::string
			 */
			[[nodiscard]]
			static std::string cloudShadowCode (const std::string & position) noexcept;

			/**
			 * @brief Returns the functions seaLightCode() calls (Graphics::SeaCausticsGLSL).
			 * @return std::array< Declaration::Function, 2 >
			 */
			[[nodiscard]]
			static std::array< Declaration::Function, 2 > seaCausticsFunctions () noexcept;

			/**
			 * @brief Returns the two functions which read where the moving surface of a sea stands, through the
			 * bindless table (Graphics::SeaWavesGLSL): emSeaCascadeWeights() and emSeaRise(). seaLightCode() calls
			 * them, and so does a material whose surface asks for the waves.
			 * @note They read Keys::Bindless::Textures2D: the shader declares that array.
			 * @return std::array< Declaration::Function, 2 >
			 */
			[[nodiscard]]
			static std::array< Declaration::Function, 2 > seaWavesFunctions () noexcept;

		public:

			/**
			 * @brief Declares seaWavesFunctions() in a shader, each one once: two parts of one program ask for them
			 * (the light of the sun under a sea, a material's surface: Material::SurfaceProgram).
			 * @param shader The shader.
			 * @return bool False when a declaration is refused.
			 */
			[[nodiscard]]
			static bool declareSeaWavesFunctions (AbstractShader & shader) noexcept;

		private:

			/**
			 * @brief Returns the statements which set the vec3 `seaLight` to what the sea lets through of a directional light, and the
			 * float SeaReactiveVariable to the weight of its caustics.
			 * @param position The surface, a GLSL vec3 expression in world space, read several times.
			 * @param footprint How far the next pixels stand on the surface, along x and z: a GLSL vec2 expression, read once.
			 * @return std::string
			 */
			[[nodiscard]]
			static std::string seaLightCode (const std::string & position, const std::string & footprint) noexcept;

			/**
			 * @brief Returns the function smokeShadowCode() calls (Graphics/Effects/Shared/SmokeShadowGLSL.hpp).
			 * @return Declaration::Function
			 */
			[[nodiscard]]
			static Declaration::Function smokeShadowFunction () noexcept;

			/**
			 * @brief Returns the statements which dim a light by the smoke of the explosions.
			 * @param terms A reference to the GLSL expressions it is made of.
			 * @return std::string
			 */
			[[nodiscard]]
			static std::string smokeShadowCode (const SmokeShadowTerms & terms) noexcept;

			/**
			 * @brief Returns how far a cascade is looked up from the surface, along its normal: what the filter's width needs over the bias of
			 * the caster, and what the settings add to it.
			 * @param settings A reference to the settings.
			 * @return float The distance, in texels of the cascade.
			 */
			[[nodiscard]]
			static float cascadeNormalOffset (Settings & settings) noexcept;

			/**
			 * @brief Returns the function generateCSMShadowMapCode() calls (emCSMSampleCascade): the filtered look-up in ONE cascade.
			 * @return Declaration::Function
			 */
			[[nodiscard]]
			Declaration::Function cascadeSampleFunction () const noexcept;

			/**
			 * @brief Generate the vertex shader code to fetch data from a shadow map.
			 * @param generator A reference to the shader generator.
			 * @param vertexShader A reference to the vertex shader.
			 * @param shadowCubemap State the shadow map is a cubemap.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateVertexShaderShadowMapCode (Generator::Abstract & generator, AbstractVertexStage & vertexShader, bool shadowCubemap) const noexcept;

			/**
			 * @brief Generates the ambient component light which is the same for every light.
			 * @note When the program carries the bindless set, this is where the IBL lands:
			 * diffuse irradiance (reserved cube slot 1) and split-sum specular (BRDF LUT,
			 * reserved 2D slot 3) with the Fdez-Agüera multi-scatter compensation.
			 * @param generator A reference to the shader generator (bindless set access).
			 * @param fragmentShader A reference to the fragment shader.
			 */
			void generateAmbientFragmentShader (Generator::Abstract & generator, FragmentShader & fragmentShader) const noexcept;

			/**
			 * @brief Common code to assemble light component results into the final fragment color.
			 * @param fragmentShader A reference to the fragment shader.
			 * @param diffuseFactor A reference to a string.
			 * @param specularFactor A reference to a string.
			 * @return bool
			 * @warning Vestigial declaration: this method has no implementation left in any
			 * LightGenerator*.cpp file and no caller anywhere in the codebase. It carried the
			 * Blinn-Phong (!m_usePBRMode) diffuse/specular assembly path, deleted along with the
			 * Gouraud/Phong generators (see src/Saphir/AGENTS.md). Kept here only because
			 * documentation may not remove declarations; do not implement it expecting the old
			 * Blinn-Phong contract to still apply — that decision belongs to the project owner.
			 */
			[[nodiscard]]
			bool generateFinalFragmentOutput (FragmentShader & fragmentShader, const std::string & diffuseFactor, const std::string & specularFactor) const noexcept;

			/**
			 * @brief Generates the vertex shader for a light using PBR Cook-Torrance BRDF.
			 * @param generator A reference to the shader generator.
			 * @param vertexShader A reference to the vertex shader.
			 * @param lightType The light type.
			 * @param enableShadowMap Enables the shadow mapping code generation.
			 * @param enableColorProjection Enables the color projection code generation.
			 * @return bool
			 */
			[[nodiscard]]
			bool generatePBRVertexShader (Generator::Abstract & generator, AbstractVertexStage & vertexShader, Graphics::LightType lightType, bool enableShadowMap, bool enableColorProjection) const noexcept;

			/**
			 * @brief Generates the fragment shader for a light using PBR Cook-Torrance BRDF.
			 * @param generator A reference to the shader generator.
			 * @param fragmentShader A reference to the fragment shader.
			 * @param lightType The light type.
			 * @param enableShadowMap Enables the shadow mapping code generation.
			 * @param enableColorProjection Enables the color projection code generation.
			 * @return bool
			 */
			[[nodiscard]]
			bool generatePBRFragmentShader (const Generator::Abstract & generator, FragmentShader & fragmentShader, Graphics::LightType lightType, bool enableShadowMap, bool enableColorProjection) const noexcept;

			/**
			 * @brief Generates the PBR BRDF helper functions (Fresnel, NDF, Geometry).
			 * @param fragmentShader A reference to the fragment shader.
			 */
			void generatePBRBRDFFunctions (FragmentShader & fragmentShader) const noexcept;

			/**
			 * @brief Declares the line light's integrals: ltcLineDiffuse(p1, p2), the closed-form integral of a clamped
			 * cosine over a segment in the shading frame, and ltcLineIntegral(M⁻¹, cof, p1, p2), the same through an LTC
			 * (Heitz & Hill, "Real-Time Line- and Disk-Light Shading with Linearly Transformed Cosines", SIGGRAPH 2017).
			 * @param fragmentShader A reference to the fragment shader.
			 * @return bool
			 */
			[[nodiscard]]
			static bool generateLineLightFunctions (FragmentShader & fragmentShader) noexcept;

			/**
			 * @brief Generates the single-sample (no PCF) shadow test for a 2D shadow map (directional or spot light).
			 * @note Skips the test (shadowFactor = 1.0, fully lit) when the projected fragment position
			 * falls outside the shadow map's clip-space depth range [0, w]. When m_discardUnlitFragment
			 * is set, a fully-shadowed fragment (shadowFactor <= 0.0) is discarded rather than shaded black.
			 * @param shadowMap The GLSL expression naming the sampler2DShadow uniform.
			 * @param fragmentPosition The GLSL expression for the fragment position in light clip space (vec4), sampled with textureProj().
			 * @return std::string The generated GLSL code declaring and computing `shadowFactor`.
			 */
			[[nodiscard]]
			std::string generate2DShadowMapCode (const std::string & shadowMap, const std::string & fragmentPosition) const noexcept;

			/**
			 * @brief Generates the Percentage-Closer Filtered shadow test for a 2D shadow map (directional or spot light).
			 * @note Same clip-space depth-range skip and m_discardUnlitFragment behavior as
			 * generate2DShadowMapCode(). The sampling pattern depends on m_PCFMethod (Grid/VogelDisk/
			 * PoissonDisk/OptimizedGather) and the sample count/radius on m_PCFSample and the light's
			 * PCFRadius uniform.
			 * @param shadowMap The GLSL expression naming the sampler2DShadow uniform.
			 * @param fragmentPosition The GLSL expression for the fragment position in light clip space (vec4).
			 * @return std::string The generated GLSL code declaring and computing `shadowFactor`.
			 */
			[[nodiscard]]
			std::string generate2DShadowMapPCFCode (const std::string & shadowMap, const std::string & fragmentPosition, const std::string & fragmentPositionWorldSpace) const noexcept;

			/**
			 * @brief Generates the single-sample (no PCF) shadow test for a 3D (cubemap) shadow map, used by point lights.
			 * @note Skips filtering: compares the cubemap-sampled linear depth (scaled by nearFar.y, the
			 * light's far plane) against the fragment's distance from the light, with a minimum bias of
			 * 0.005. When m_discardUnlitFragment is set, a fully-shadowed fragment is discarded.
			 * @param shadowMap The GLSL expression naming the samplerCubeShadow (depth) cubemap uniform.
			 * @param directionWorldSpace The GLSL expression for the world-space vector from the fragment to the light.
			 * @param nearFar The GLSL expression for a vec2(near, far) of the shadow-casting light's projection.
			 * @return std::string The generated GLSL code declaring and computing `shadowFactor`.
			 */
			[[nodiscard]]
			std::string generate3DShadowMapCode (const std::string & shadowMap, const std::string & directionWorldSpace, const std::string & nearFar) const noexcept;

			/**
			 * @brief Generates the Percentage-Closer Filtered shadow test for a 3D (cubemap) shadow map, used by point lights.
			 * @note Same shadowFactor/m_discardUnlitFragment behavior as generate3DShadowMapCode(). The
			 * sampling pattern depends on m_PCFMethod: Grid and VogelDisk build a genuine 3D sample set
			 * around the lookup direction; PoissonDisk uses a fixed 20-point sphere; OptimizedGather has
			 * no cubemap equivalent of textureGather and falls back to the PoissonDisk sphere. The filter
			 * radius is the light-to-fragment distance scaled by the light's PCFRadius uniform.
			 * @param shadowMap The GLSL expression naming the samplerCubeShadow (depth) cubemap uniform.
			 * @param directionWorldSpace The GLSL expression for the world-space vector from the fragment to the light.
			 * @param nearFar The GLSL expression for a vec2(near, far) of the shadow-casting light's projection.
			 * @return std::string The generated GLSL code declaring and computing `shadowFactor`.
			 */
			[[nodiscard]]
			std::string generate3DShadowMapPCFCode (const std::string & shadowMap, const std::string & directionWorldSpace, const std::string & nearFar, const std::string & fragmentPositionWorldSpace) const noexcept;

			/**
			 * @brief Generates the Cascaded Shadow Map sampling code for directional lights.
			 * @note Cascade selection walks the cascades in order and picks the first whose split
			 * distance exceeds the fragment's view-space depth, falling through to the last cascade
			 * otherwise. PCF (m_PCFSample × m_PCFSample grid) is used only when m_PCFEnabled is set;
			 * otherwise a single sampler2DArrayShadow tap is taken. As with the other shadow-map
			 * generators, a fully-shadowed fragment is discarded when m_discardUnlitFragment is set.
			 * @param shadowMapArray The GLSL expression naming the sampler2DArrayShadow uniform.
			 * @param fragmentPositionWorldSpace The GLSL expression for the fragment position in world space (vec3).
			 * @param fragmentPositionViewSpace The GLSL expression for the fragment position in view space (vec3 or vec4), used to derive the depth for cascade selection. This is the interpolated fragment position, not a matrix — re-deriving it from world space would require the view matrix, unavailable to the main render target's fragment shader.
			 * @param cascadeMatrices The GLSL expression naming the array of cascade view-projection matrices.
			 * @param splitDistances The GLSL expression naming the array of cascade split distances (view-space depths).
			 * @param cascadeCount The GLSL expression for the number of active cascades.
			 * @param shadowBias The GLSL expression of the light's shadow bias, in metres.
			 * @param normalWorldSpace The GLSL expression of the surface's normal in world space (vec3), read when the normal offset is on.
			 * @param lightDirectionWorldSpace The GLSL expression of the direction the light travels in world space (vec3), read with it.
			 * @return std::string The generated GLSL code declaring and computing `shadowFactor`. The shader must declare
			 * cascadeSampleFunction().
			 */
			[[nodiscard]]
			std::string generateCSMShadowMapCode (const std::string & shadowMapArray, const std::string & fragmentPositionWorldSpace, const std::string & fragmentPositionViewSpace, const std::string & cascadeMatrices, const std::string & splitDistances, const std::string & cascadeCount, const std::string & shadowBias, const std::string & normalWorldSpace, const std::string & lightDirectionWorldSpace) const noexcept;

			/**
			 * @brief Returns the variable responsible for the light position in world space.
			 * @note Useful with point and spotlights.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string lightPositionWorldSpace () const noexcept;

			/**
			 * @brief Returns the variable responsible for the light direction in world space.
			 * @note Useful with directional and spotlights.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string lightDirectionWorldSpace () const noexcept;

			/**
			 * @brief Returns the variable responsible for the ambient light color.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string ambientLightColor () const noexcept;

			/**
			 * @brief Returns the variable responsible for the light ambient level.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string ambientLightIntensity () const noexcept;

			/**
			 * @brief Returns the variable responsible for the light level.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string lightIntensity () const noexcept;

			/**
			 * @brief Returns the variable responsible for the light radius.
			 * @note Useful with point and spotlights.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string lightRadius () const noexcept;

			/**
			 * @brief Returns the variable responsible for the cosine of the spot cone inner angle.
			 * @note Useful with spotlights.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string lightInnerCosAngle () const noexcept;

			/**
			 * @brief Returns the variable responsible for the cosine of the spot cone outer angle.
			 * @note Useful with spotlights.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string lightOuterCosAngle () const noexcept;

			/**
			 * @brief Returns the variable responsible for the light color.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string lightColor () const noexcept;

			/**
			 * @brief Gets the right component for a light interstage variable.
			 * @param componentName The component name of the light.
			 * @return std::string
			 */
			[[nodiscard]]
			static std::string variable (const char * componentName) noexcept;

			/* Light shader block-specific keys. */
			/** @brief Name of the per-light vertex-to-fragment interstage output block (see variable()). */
			static constexpr auto LightBlock{"LightBlock"};
			/** @brief GLSL variable name for the combined light visibility factor (radius falloff × spot cone × shadow), applied before the BRDF. */
			static constexpr auto LightFactor{"lightFactor"};
			/** @brief GLSL variable name for the base layer's perceptual roughness after the geometric specular antialiasing (specularAntialiasedRoughness()), read by every direct lobe. */
			static constexpr auto PBRFilteredRoughness{"pbrFilteredRoughness"};
			/** @brief GLSL variable name for the clear coat's perceptual roughness after the geometric specular antialiasing, along the coat's own normal (owner decision 2026-10-27: the coat yes, the sheen no). */
			static constexpr auto PBRClearCoatFilteredRoughness{"pbrClearCoatFilteredRoughness"};
			/**
			 * @warning Unused: no LightGenerator*.cpp file references this constant. It named the
			 * Lambertian diffuse weight in the removed Blinn-Phong path (see AGENTS.md,
			 * generateFinalFragmentOutput()) and has no role in the current Cook-Torrance model.
			 */
			static constexpr auto DiffuseFactor{"diffuseFactor"};
			/**
			 * @warning Unused: no LightGenerator*.cpp file references this constant. It named the
			 * specular weight in the removed Blinn-Phong path (see AGENTS.md,
			 * generateFinalFragmentOutput()) and has no role in the current Cook-Torrance model.
			 */
			static constexpr auto SpecularFactor{"specularFactor"};
			/** @brief GLSL variable name for the light position transformed to view space (point/spot lights). */
			static constexpr auto LightPositionViewSpace{"lightPositionViewSpace"};
			/** @brief Interstage member name for the spotlight cone axis direction, in view space. */
			static constexpr auto SpotLightDirectionViewSpace{"spotLightDirectionViewSpace"};
			/** @brief GLSL variable/interstage member name for the normalized view-space direction from the fragment to the light. */
			static constexpr auto RayDirectionViewSpace{"rayDirectionViewSpace"};
			/**
			 * @warning Unused: no LightGenerator*.cpp file references this constant. Dead alongside
			 * DiffuseFactor/SpecularFactor.
			 */
			static constexpr auto RayDirectionTextureSpace{"rayDirectionTextureSpace"};
			/** @brief Interstage member name for the un-normalized view-space vector from the fragment to the light (its length is the light distance). */
			static constexpr auto Distance{"distance"};
			/** @brief Interstage member name (flat) for the view matrix a line light's polyline is brought to view space with. */
			static constexpr auto LineViewMatrix{"lineViewMatrix"};
			/** @brief Interstage member name (flat) for the rotation which brings the relief of a surface to view space (declareSurfaceRelief()). */
			static constexpr auto ReliefViewMatrix{"reliefViewMatrix"};
			/** @brief The line light's sampler: the LTC tables as a 2D array (Graphics::LTCTexture), binding 1 of its set. */
			static constexpr auto LTCTablesSampler{"ltcTables"};

			Graphics::RenderPassType m_renderPassType;
			uint32_t m_PCFSample{0};
			/** @brief Cascade cross-fade band, as a fraction of the cascade depth range. 0 = no blend. */
			float m_cascadeBlendRatio{0.0F};
			/** @brief Normal-offset distance in shadow TEXELS (cascadeNormalOffset()). 0 = disabled, and the varying is not even requested. */
			float m_normalOffsetTexels{0.0F};
			PCFMethod m_PCFMethod{PCFMethod::Grid};
			std::string m_fragmentColor;
			std::string m_surfaceAmbientColor;
			std::string m_surfaceDiffuseColor;
			std::string m_surfaceSpecularColor;
			std::string m_surfaceShininessAmount;
			std::string m_surfaceOpacityAmount;
			std::string m_surfaceAutoIlluminationAmount;
			std::string m_normalMap;
			std::string m_normalMapScale;
			std::string m_normalMapTextureCoordinates;
			std::string m_surfaceNormalVector;
			std::string m_surfaceReflectionColor;
			std::string m_surfaceReflectionAmount;
			std::string m_surfaceRefractionColor;
			std::string m_surfaceRefractionAmount;
			std::string m_surfaceRefractionIOR;
			/* PBR-specific variables. */
			std::string m_surfaceAlbedo;
			std::string m_surfaceRoughness;
			std::string m_surfaceMetalness;
			std::string m_surfaceIBLIntensity;
			std::string m_surfaceAutoIlluminationColor;
			std::string m_surfaceAmbientOcclusion;
			/* NOTE: The interstage vertex color of a vegetation renderable; only its ALPHA is read. */
			std::string m_vegetationVertexColor;
			std::string m_surfaceAOIntensity;
			std::string m_surfaceFogResponse;
			std::string m_surfaceAOResponse;
			std::string m_surfaceDoFMask;
			std::string m_surfaceLightFace;
			std::string m_deferredLightingCondition;
			std::string m_surfaceClearCoatFactor;
			std::string m_surfaceClearCoatRoughness;
			std::string m_surfaceClearCoatNormal;
			std::string m_surfaceNormalAgreement;
			std::string m_surfaceRelief;
			std::string m_surfaceClearCoatReflectionNormal;
			std::string m_surfaceClearCoatReflectionColor;
			/* SSS-specific variables. */
			std::string m_surfaceSubsurfaceIntensity;
			std::string m_surfaceSubsurfaceColor;
			std::string m_surfaceSubsurfaceRadius;
			std::string m_surfaceSubsurfaceThickness;
			std::string m_surfaceSheenColor;
			std::string m_surfaceSheenRoughness;
			std::string m_surfaceAnisotropy;
			std::string m_surfaceAnisotropyRotation;
			std::string m_surfaceAnisotropyDirection;
			/* Transmission-specific variables. */
			std::string m_surfaceTransmissionFactor;
			std::string m_surfaceTransmissionColor;
			std::string m_surfaceAttenuationColor;
			std::string m_surfaceAttenuationDistance;
			std::string m_surfaceThicknessFactor;
			/* Material IOR variable (KHR_materials_ior). */
			std::string m_surfaceMaterialIOR;
			/* Iridescence-specific variables. */
			std::string m_surfaceIridescenceFactor;
			std::string m_surfaceIridescenceIOR;
			std::string m_surfaceIridescenceThicknessMin;
			std::string m_surfaceIridescenceThicknessMax;
			std::string m_surfaceIridescenceThicknessMap; /* ⚠️ EMPTY = no map = the film thickness is the MAXIMUM (spec fallback), not a neutral value. */
			/* KHR_materials_specular variables. */
			std::string m_surfaceKHRSpecularFactor;
			std::string m_surfaceKHRSpecularColor;
			/* KHR_materials_emissive_strength variable. */
			std::string m_surfaceEmissiveStrength;
			/* Reflectivity map variable (per-pixel reflectivity for G-buffer). */
			std::string m_surfaceReflectivityMap;
			/**
			 * @note Whether the five shadow-map code generators discard a fully-shadowed fragment themselves. True for every
			 * pass which draws the objects; deferredDirectionalFragmentShader() turns it off, it discards after the surface's
			 * shadow response.
			 */
			bool m_discardUnlitFragment{true};
			/** @brief Whether the instance drawn receives the shadows (declareShadowReceiving()). */
			bool m_receivesShadows{true};
			bool m_useNormalMapping{false};
			bool m_useOpacity{false};
			bool m_useReflection{false};
			/** @brief Explicitly authored cubemap reflection: never replaced by SSR/RTR (zero nibble). */
			bool m_reflectionArtistic{false};
			/** @brief Reflection source is a render target: absolute luminance, no environment luminance scale. */
			bool m_reflectionSourceAbsolute{false};
			/* The scale the absolute reflection source stores its luminance with (the source target's pre-exposure:
			 * WorldCacheScale for a high-precision probe), divided out where it is read. */
			float m_reflectionSourceScale{1.0F};
			/** @brief Refraction source is a render target: absolute luminance, no environment luminance scale. */
			bool m_refractionSourceAbsolute{false};
			/* The scale of the absolute refraction source, see m_reflectionSourceScale. */
			float m_refractionSourceScale{1.0F};
			bool m_useRefraction{false};
			/**
			 * @note No declareXxx() setter currently exposes this flag: it is always its default
			 * (false) for every LightGenerator instance. When true, it would multiply the ambient
			 * light intensity by a screen-space hash (per-pixel dithering) in generateAmbientFragmentShader().
			 */
			bool m_enableAmbientNoise{false};
			bool m_useAutoIllumination{false};
			bool m_useAmbientOcclusion{false};
			bool m_useClearCoat{false};
			bool m_useSubsurface{false};
			bool m_useSubsurfaceThicknessMap{false};
			bool m_useSheen{false};
			bool m_useAnisotropy{false};
			bool m_useTransmission{false};
			bool m_transmissionIsSceneRadiance{false};
			bool m_keepsIndirectDiffuse{false};
			bool m_surfaceIsVolumeInterface{false};
			std::string m_surfaceVolumeReflectance;
			bool m_useIridescence{false};
			bool m_useKHRSpecular{false};
			bool m_useMaterialIOR{false};
			bool m_useReflectivityMap{false};
			bool m_PCFEnabled{false};
			/**
			 * @brief Returns the IBL weight expression, scaled by the environment luminance.
			 * @note The environment cubemap is a normalized [0,1] source (the image pipeline has no
			 * HDR format), so everything reflecting it would contribute a fraction of a nit in a
			 * scene lit in thousands — i.e. no visible reflections at all. The luminance, in nits,
			 * is read from the view uniform block (fed by the scene background), so it can change
			 * at runtime without regenerating any program.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			scaledIBLIntensity () const noexcept
			{
				const auto weight = m_surfaceIBLIntensity.empty() ? std::string{"1.0"} : m_surfaceIBLIntensity;

				return '(' + weight + " * " + ViewUB(Keys::UniformBlock::Component::EnvironmentLuminance, false) + ')';
			}

			/**
			 * @brief Returns the GLSL factor that turns a value re-read from THIS frame's scene colour (the grab pass)
			 * back into nits: it holds nits × E_pre (scene-colour pre-exposure), and the program's output multiplies
			 * by E_pre again (SceneRendering::generateFragmentShader()).
			 * @return std::string A GLSL operand with its operator, " / <view pre-exposure>".
			 */
			[[nodiscard]]
			static
			std::string
			sceneRadianceToNits () noexcept
			{
				return " / " + ViewUB(Keys::UniformBlock::Component::PreExposure, false);
			}

			/**
			 * @brief Returns the GLSL intensity factor of an ABSOLUTE source (a render target): the artistic weight,
			 * divided by the scale the source stores its luminance with.
			 * @param sourceScale The source's scale (its pre-exposure), 1 for a source stored in nits.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			absoluteSourceIntensity (float sourceScale) const noexcept
			{
				const auto weight = m_surfaceIBLIntensity.empty() ? std::string{"1.0"} : m_surfaceIBLIntensity;

				if ( sourceScale == 1.0F || sourceScale <= 0.0F )
				{
					return '(' + weight + ')';
				}

				return '(' + weight + " / " + std::to_string(sourceScale) + ')';
			}

			/**
			 * @brief Returns the GLSL intensity factor for the REFLECTED color leg.
			 * @note A render-target source (probe/mirror) is the rendered scene — already an
			 * absolute luminance: only the artistic weight applies. A cubemap source is a
			 * normalized [0,1] texture: the environment luminance turns it into nits.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			reflectionIntensity () const noexcept
			{
				if ( m_reflectionSourceAbsolute )
				{
					return absoluteSourceIntensity(m_reflectionSourceScale);
				}

				return this->scaledIBLIntensity();
			}

			/**
			 * @brief Returns the GLSL intensity factor for the REFRACTED color leg.
			 * @copydetails reflectionIntensity()
			 * @return std::string
			 */
			[[nodiscard]]
			std::string
			refractionIntensity () const noexcept
			{
				if ( m_refractionSourceAbsolute )
				{
					return absoluteSourceIntensity(m_refractionSourceScale);
				}

				return this->scaledIBLIntensity();
			}
	};
}
