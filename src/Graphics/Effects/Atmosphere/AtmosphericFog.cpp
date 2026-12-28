/*
 * src/Graphics/Effects/Atmosphere/AtmosphericFog.cpp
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

#include "AtmosphericFog.hpp"

/* STL inclusions. */
#include <array>
#include <string>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Air.hpp"
#include "Graphics/Effects/Shared/AirGridGLSL.hpp"
#include "Graphics/Effects/Shared/MediaLayerGLSL.hpp"
#include "Graphics/Effects/Shared/ViewReconstructionGLSL.hpp"
#include "Graphics/FrameView.hpp"
#include "Graphics/Renderer.hpp"
#include "Math/Vector.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/Types.hpp"
#include "Scenes/AtmosphericMedium.hpp"
#include "Scenes/LightSet.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/LayoutManager.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class DescriptorSetLayout;
}

static constexpr auto TracerTag{"AtmosphericFogEffect"};

/* Compile-time size check. */
static_assert(sizeof(EmEn::Graphics::Effects::Atmosphere::AtmosphericFog::FogPushConstants) == 72, "FogPushConstants must be exactly 72 bytes !");

namespace
{
	using namespace EmEn;

	/* ---- GLSL Shader Sources ---- */

	/** @brief The layer of the media, after the scene colour, the depth and the material properties. */
	constexpr uint32_t MediaBinding{3};
	/** @brief The light and the coverage of the sprites. */
	constexpr uint32_t SpriteBinding{MediaBinding + Graphics::MediaLayerGLSL::SamplerCount};
	/** @brief The view reconstruction's binding, after the samplers. */
	constexpr uint32_t ViewBinding{SpriteBinding + Graphics::AirGridGLSL::SamplerCount};

	constexpr auto FogHeader = R"GLSL(
#version 450

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D sceneTex;
layout(set = 0, binding = 1) uniform sampler2D depthTex;
layout(set = 0, binding = 2) uniform sampler2D materialPropsTex;
)GLSL";

	constexpr auto FogFragmentShader = R"GLSL(
layout(push_constant) uniform PushConstants
{
	/* Fog parameters. */
	float fogDensity;
	float fogHeightFalloff;
	float fogBaseHeight;
	float fogMaxDistance;
	float fogColorR, fogColorG, fogColorB;
	/* Directional inscattering. */
	float lightDirX, lightDirY, lightDirZ;
	float inscatterExponent;
	float inscatterColorR, inscatterColorG, inscatterColorB;
	float inscatterIntensity;
	/* Sky fog option. */
	float skyFogEnabled;
	/* 1 when this frame holds media to lay. */
	float mediaEnabled;
	/* 1 when this frame keeps the light of the sprites apart. */
	float spritesApart;
};

/* Exponential height fog: the share of the light it takes over a length of the ray. fogHeightFalloff is a POSITIVE decay rate, so the exponent it
 * feeds must be NEGATED: density falls off going UP (+Y) in this Y-up world.
 * The analytic integral below stays valid for either sign of k, which is exactly what made
 * this defect silent: until Aug 2026 k was used unnegated, correct while +Y meant DOWN, and
 * the Y-up flip turned it into fog that grew DENSER WITH ALTITUDE. */
float
fogAmountOver (vec3 cameraPosition, vec3 rayDir, float rayLength)
{
	vec3 effectiveEnd = cameraPosition + rayDir * rayLength;
	float heightDiff = effectiveEnd.y - cameraPosition.y;

	float k = -fogHeightFalloff;
	float cameraOffset = cameraPosition.y - fogBaseHeight;

	float fogOpticalDepth;

	if ( abs(k * heightDiff) > 0.001 )
	{
		fogOpticalDepth = fogDensity * exp(k * cameraOffset) * (exp(k * heightDiff) - 1.0) / (k * rayDir.y);
	}
	else
	{
		fogOpticalDepth = fogDensity * exp(k * cameraOffset) * rayLength;
	}

	return 1.0 - exp(-max(fogOpticalDepth, 0.0));
}

void main()
{
	vec3 sceneColor = texture(sceneTex, vUV).rgb;
	float depth = texture(depthTex, vUV).r;

	/* The surface's offset from the camera, through the frame's inverse view-projection (ViewReconstructionGLSL): a sky
	 * pixel (the clear depth) reconstructs the far plane in its direction, which is all a sky pixel needs. Until 2026-10-25 the
	 * distance came from clip planes frozen at 0.1 / 1000 (up to 2.1x too far with a wide lens) and the ray from a
	 * signed tanHalfFovY, right for a perspective camera only. */
	vec3 relative = emRelativePosition(vUV, depth);
	vec3 rayDir = normalize(relative);
	vec3 cameraPosition = emView.cameraPosition.xyz;

	/* ⚠️ The sky is the clear value, exactly: a threshold beside it is a distance, and reads every mountain past it as sky. */
	bool isSky = emNothingDrawn(depth);

	EmMediaLayer media = EmMediaLayer(vec3(0.0), 1.0, 0.0);

	if ( mediaEnabled > 0.5 )
	{
		media = emMediaLayer(ivec2(gl_FragCoord.xy));
	}

	bool holdsMedia = emHoldsMedia(media);

	if ( isSky && skyFogEnabled < 0.5 && !holdsMedia )
	{
		/* Sky skip: no fog on sky pixels when sky fog is disabled. */
		outColor = vec4(sceneColor, 0.0);
		return;
	}

	/* The Euclidean distance to the surface. A sky pixel takes the reach of the medium as its fictive length, or nothing without sky fog: a medium
	 * in front of that sky still stands in the air. */
	float effectiveLength = isSky ? (skyFogEnabled < 0.5 ? 0.0 : fogMaxDistance) : min(length(relative), fogMaxDistance);

	float fogAmount = fogAmountOver(cameraPosition, rayDir, effectiveLength);

	/* Modulate fog amount by per-pixel material fog response (A channel high nibble).
	 * fogResponse = 1.0 → full fog (default), fogResponse = 0.0 → immune to fog
	 * (e.g. HUD overlays, in-world icons, decals that must remain crisp). */
	vec4 mp = texture(materialPropsTex, vUV);
	uint aPacked = uint(mp.a * 255.0);
	float fogResponse = float(aPacked >> 4u) / 15.0;
	fogAmount *= fogResponse;

	/* Directional inscattering (simplified Henyey-Greenstein).
	 * lightDir is the emission direction (sun → scene), negate it
	 * to get the source direction so inscattering peaks when
	 * looking toward the sun. */
	vec3 lightDir = vec3(lightDirX, lightDirY, lightDirZ);
	float cosAngle = dot(rayDir, -lightDir);
	float inscatter = pow(clamp((cosAngle + 1.0) * 0.5, 0.0, 1.0), inscatterExponent);
	vec3 fogColor = vec3(fogColorR, fogColorG, fogColorB);
	vec3 inscatterColor = vec3(inscatterColorR, inscatterColorG, inscatterColorB);
	vec3 finalFogColor = mix(fogColor, inscatterColor * inscatterIntensity, inscatter);

	/* Composite: the sprites took their air when they were drawn (AirGridGLSL.hpp). */
	vec3 color = emLayAir(sceneColor, finalFogColor * fogAmount, vec3(1.0 - fogAmount), spritesApart > 0.5);

	/* What a light laid after the temporal resolve crosses of it (IndirectPostProcessEffect::laidMedium()): the fog, then the media. */
	float through = (1.0 - fogAmount) * media.transmittance;

	if ( holdsMedia )
	{
		float amountInFront = fogAmountOver(cameraPosition, rayDir, min(media.distance, fogMaxDistance));

		color = emLayMedia(media, color, finalFogColor * amountInFront, 1.0 - amountInFront);
	}

	outColor = vec4(color, -log(max(through, 1.0e-6)));
}
)GLSL";
}

namespace EmEn::Graphics::Effects::Atmosphere
{
	using namespace Base;
	using namespace Vulkan;
	using namespace Saphir;

	/* ---- Lifecycle ---- */

	bool
	AtmosphericFog::create (uint32_t width, uint32_t height) noexcept
	{
		/* Create output target (full-res). */
		if ( !m_outputTarget.create(this->renderer(), width, height, VK_FORMAT_R16G16B16A16_SFLOAT, "AF_Output") )
		{
			TraceError{TracerTag} << "Failed to create output target !";

			return false;
		}

		/* ---- Descriptor set layout (scene color + depth + material properties + the media + the sprites, the view reconstruction) ---- */
		auto inputLayout = this->getInputLayout(ViewBinding, 1);

		if ( inputLayout == nullptr )
		{
			return false;
		}

		/* ---- Pipeline layout ---- */
		{
			auto & layoutManager = this->renderer().layoutManager();

			const StaticVector< VkPushConstantRange, 4 > ranges{
				VkPushConstantRange{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(FogPushConstants)}
			};

			StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
			sets.emplace_back(inputLayout);
			m_fogLayout = layoutManager.getPipelineLayout(sets, ranges);
		}

		if ( m_fogLayout == nullptr )
		{
			return false;
		}

		/* ---- Compile shaders ---- */
		const auto vertexModule = this->getFullscreenVertexShader();

		if ( vertexModule == nullptr )
		{
			TraceError{TracerTag} << "Failed to compile vertex shader !";

			return false;
		}

		const auto fogFragment = this->renderer().shaderManager().getShaderModuleFromSourceCode(this->renderer().device(), "AF_Fog_MatProps_FS", Saphir::ShaderType::FragmentShader, std::string{FogHeader} + MediaLayerGLSL::sourceGLSL(MediaBinding) + AirGridGLSL::sourceGLSL(SpriteBinding) + ViewReconstructionGLSL::sourceGLSL(0, ViewBinding) + FogFragmentShader);

		if ( fogFragment == nullptr )
		{
			TraceError{TracerTag} << "Failed to compile fog fragment shader !";

			return false;
		}

		/* ---- Create pipeline ---- */
		m_fogPipeline = this->createFullscreenPipeline(ClassId, "AF_Fog", vertexModule, fogFragment, m_fogLayout, m_outputTarget);

		if ( m_fogPipeline == nullptr )
		{
			return false;
		}

		/* ---- Create descriptor sets ---- */
		m_fogPerFrame = this->createPerFrameDescriptorSets(inputLayout, ClassId, "AFDescSet");

		return !m_fogPerFrame.empty();
	}

	void
	AtmosphericFog::destroy () noexcept
	{
		m_fogPerFrame.clear();
		m_fogPipeline.reset();
		m_fogLayout.reset();
		m_outputTarget.destroy();
	}

	/* ---- Execute ---- */

	bool
	AtmosphericFog::laysMedia (const FrameContext & context) const noexcept
	{
		if ( context.view == nullptr || context.depth == nullptr || context.materialProperties == nullptr || context.medium == nullptr || context.lightSet == nullptr || context.frameView == nullptr )
		{
			return false;
		}

		return context.lightSet->publishedMainLight(context.frameView->readStateIndex()).light != nullptr;
	}

	void
	AtmosphericFog::describeAir (const AirFrame & frame, AirDescription & air) const noexcept
	{
		if ( frame.frameView == nullptr || frame.lightSet == nullptr || frame.medium == nullptr )
		{
			return;
		}

		const auto sun = frame.lightSet->publishedMainLight(frame.frameView->readStateIndex());

		if ( sun.light == nullptr )
		{
			return;
		}

		const auto direction = sun.direction.normalized();
		const auto & albedo = frame.medium->scatteringAlbedo();
		const auto inscatterColor = m_inscatterColorOverride.has_value() ? m_inscatterColorOverride->unitLuminanceChromaticity() : sun.chromaticity;
		const auto luminance = sun.enabled ? frame.medium->resolveLuminance(sun.intensity) * frame.preExposure : 0.0F;
		const auto inscatter = luminance * m_parameters.inscatterIntensity;

		air.fog = AirDescription::Fog::Open;
		air.lightDirection = {direction.x(), direction.y(), direction.z()};
		air.scattered = {albedo.red() * luminance, albedo.green() * luminance, albedo.blue() * luminance};
		air.scatteredTowardLight = {inscatterColor[Base::Math::X] * inscatter, inscatterColor[Base::Math::Y] * inscatter, inscatterColor[Base::Math::Z] * inscatter};
		air.directionality = m_parameters.inscatterExponent;
		air.density = frame.medium->density();
		air.heightFalloff = frame.medium->heightFalloff();
		air.baseHeight = frame.medium->baseHeight();
		air.maxDistance = frame.medium->maxDistance();
	}

	const TextureInterface &
	AtmosphericFog::execute (const CommandBuffer & commandBuffer, const TextureInterface & inputColor, const FrameContext & context) noexcept
	{
		const auto * inputDepth = context.depth;
		const auto * inputMaterialProperties = context.materialProperties;
		const auto * lightSet = context.lightSet;

		/* The view reconstruction is made with the chain (PostProcessor::configure() fails without it). */
		if ( context.view == nullptr )
		{
			return inputColor;
		}

		const auto frameIndex = this->renderer().currentFrameIndex();

		/* Read light direction and inscatter color from LightSet. */
		/* NOTE: The frame's sun (Scenes::LightSet::publishedMainLight()), never the live light. */
		const auto sun = lightSet != nullptr && context.frameView != nullptr ? lightSet->publishedMainLight(context.frameView->readStateIndex()) : Scenes::LightSet::PublishedMainLight{};

		if ( sun.light == nullptr )
		{
			/* No directional light: the fog has nothing lighting it and no direction to scatter
			 * along. Passing the chain colour through untouched is the only honest answer —
			 * compositing the parameters raw is what used to paint the sky black. */
			return inputColor;
		}

		/* ⚠️ No medium, no fog. An atmospheric fog effect without an atmosphere is a pass-through,
		 * not a fog with invented parameters — the whole point of moving the medium to the scene is
		 * that there is exactly ONE place that describes it. A scene that adds this effect and
		 * forgets to declare a medium gets the chain colour untouched, and says so once. */
		const auto * medium = context.medium;

		if ( medium == nullptr )
		{
			if ( !m_missingMediumReported )
			{
				m_missingMediumReported = true;

				TraceWarning{ClassId} << "The scene declares no atmospheric medium: the atmospheric fog is a no-op. Set one with Scene::setAtmosphericMedium().";
			}

			return inputColor;
		}

		const auto lightDir = sun.direction.normalized();
		/* The emitted chromaticity (unit luminance): the override is normalised the same way. */
		const auto inscatterColor = m_inscatterColorOverride.has_value() ? m_inscatterColorOverride->unitLuminanceChromaticity() : sun.chromaticity;

		/* PHOTOMETRIC SCALE. 'fogColor' and the light colour are CHROMATICITIES; the buffer this
		 * effect composites into holds ABSOLUTE LUMINANCE in nits. Multiplying the chromaticity in
		 * raw made the fog ~0.6 nits, which is black once the camera exposure is applied — and for
		 * a sky pixel the fog amount saturates (the fictive ray length is maxDistance), so the sky
		 * was REPLACED by that black. Same separation VolumetricLight already makes between
		 * mainLight->emissionChromaticity() and mainLight->intensity().
		 * Default derivation: L = E · ρ / π, the Lambertian relation used everywhere else in the
		 * engine, with E the illuminance in lux and ρ carried by the chromaticity itself. */
		/* PRE-EXPOSURE (step 6, D8): the composited buffer holds nits × E_pre, so the fog's own radiance is
		 * written at that scale too.
		 * ⚠️ A DISABLED main light lights nothing (graphics doc 13-12 § 03): a celestial clock switches its sun off
		 * at sunset and leaves its last illuminance and colour on it, and read as is the fog kept that inscatter all
		 * night. Its luminance is zero then; the extinction still applies (a sunless fog only attenuates). */
		const auto fogLuminance = sun.enabled ? medium->resolveLuminance(sun.intensity) * context.preExposure : 0.0F;

		/* Update per-frame descriptor with scene color, depth, and material properties. */
		static_cast< void >(m_fogPerFrame[frameIndex]->writeCombinedImageSampler(0, inputColor));

		if ( inputDepth != nullptr )
		{
			static_cast< void >(m_fogPerFrame[frameIndex]->writeCombinedImageSampler(1, *inputDepth));
		}

		if ( inputMaterialProperties != nullptr )
		{
			static_cast< void >(m_fogPerFrame[frameIndex]->writeCombinedImageSampler(2, *inputMaterialProperties));
		}

		/* Without media the two bindings still need an image: the shader does not read it. */
		const auto withMedia = m_media.light != nullptr && m_media.transmittance != nullptr;

		static_cast< void >(m_fogPerFrame[frameIndex]->writeCombinedImageSampler(MediaBinding, withMedia ? *m_media.light : inputColor));
		static_cast< void >(m_fogPerFrame[frameIndex]->writeCombinedImageSampler(MediaBinding + 1U, withMedia ? *m_media.transmittance : inputColor));

		/* So do those of the sprites. */
		const auto withSprites = context.spriteLight != nullptr && context.reactive != nullptr;

		static_cast< void >(m_fogPerFrame[frameIndex]->writeCombinedImageSampler(SpriteBinding, withSprites ? *context.spriteLight : inputColor));
		static_cast< void >(m_fogPerFrame[frameIndex]->writeCombinedImageSampler(SpriteBinding + 1U, withSprites ? *context.reactive : inputColor));
		static_cast< void >(m_fogPerFrame[frameIndex]->writeUniformBufferObject(ViewBinding, *context.view));

		/* Build push constants. */
		const FogPushConstants fogPC{
			.fogDensity = medium->density(),
			.fogHeightFalloff = medium->heightFalloff(),
			.fogBaseHeight = medium->baseHeight(),
			.fogMaxDistance = medium->maxDistance(),
			.fogColorR = medium->scatteringAlbedo().red() * fogLuminance,
			.fogColorG = medium->scatteringAlbedo().green() * fogLuminance,
			.fogColorB = medium->scatteringAlbedo().blue() * fogLuminance,
			.lightDirX = lightDir.x(),
			.lightDirY = lightDir.y(),
			.lightDirZ = lightDir.z(),
			.inscatterExponent = m_parameters.inscatterExponent,
			.inscatterColorR = inscatterColor[Base::Math::X] * fogLuminance,
			.inscatterColorG = inscatterColor[Base::Math::Y] * fogLuminance,
			.inscatterColorB = inscatterColor[Base::Math::Z] * fogLuminance,
			.inscatterIntensity = m_parameters.inscatterIntensity,
			.skyFogEnabled = m_parameters.skyFogEnabled ? 1.0F : 0.0F,
			.mediaEnabled = withMedia ? 1.0F : 0.0F,
			.spritesApart = withSprites ? 1.0F : 0.0F
		};

		/* Record single fullscreen pass. */
		IndirectPostProcessEffect::recordFullscreenPass(
			commandBuffer,
			m_outputTarget,
			*m_fogPipeline,
			*m_fogLayout,
			*m_fogPerFrame[frameIndex],
			&fogPC,
			sizeof(FogPushConstants)
		);

		this->publishLaidMedium(m_outputTarget, {1.0F, 1.0F, 1.0F});

		return m_outputTarget;
	}
}
