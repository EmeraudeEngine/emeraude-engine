/*
 * src/Graphics/Effects/Atmosphere/VolumetricLight.cpp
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

#include "VolumetricLight.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <string>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Effects/Shared/ViewReconstructionGLSL.hpp"
#include "Graphics/FrameView.hpp"
#include "Graphics/GrabPass.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/SeaImmersion.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"
#include "PrimaryServices.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/Types.hpp"
#include "Scenes/LightSet.hpp"
#include "Scenes/WaterMedium.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/LayoutManager.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class DescriptorSetLayout;
}

static constexpr auto TracerTag{"VolumetricLightEffect"};

namespace
{
	using namespace EmEn;

	/* ---- GLSL Shader Sources ---- */

	/** @brief The view reconstruction's binding in the occlusion pass (after its four samplers: getInputLayout(4, 1)). */
	constexpr uint32_t OcclusionViewBinding{4};

	constexpr auto OcclusionHeader = R"GLSL(
#version 450

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D depthTex;
layout(set = 0, binding = 1) uniform sampler2D previousMaskTex;
/* The clouds' view transmittance (VolumetricMedia, R), meaningful when mediaTransmittanceEnabled. */
layout(set = 0, binding = 2) uniform sampler2D mediaTransmittanceTex;
/* The depth from BEFORE the translucent pass (the material grab pass), meaningful when seaWindowEnabled. */
layout(set = 0, binding = 3) uniform sampler2D opaqueDepthTex;
)GLSL";

	constexpr auto OcclusionFragmentShader = R"GLSL(
layout(push_constant) uniform PushConstants
{
	float lightScreenX;
	float lightScreenY;
	float texelSizeX;
	float texelSizeY;
	float lightColorR;
	float lightColorG;
	float lightColorB;
	float lightIntensity;
	float density;
	float decay;
	float exposure;
	uint numSamples;
	float lightOnScreen;
	float jitterUVX;
	float jitterUVY;
	float temporalAlpha;
	float mediaTransmittanceEnabled;
	float seaWindowEnabled;
	float historyClip;
};

/* How much of the sky a pixel of the depth buffer sees, and what stands the nearest there. */
float
litSky (vec2 uv, out float nearest)
{
	/* Sky pixels emit light, geometry blocks it. FRACTIONAL mask: average the binary
	 * test over the 2x2 depth quad (one gather) instead of thresholding a single tap —
	 * anti-aliases the half-res mask edge. (Thresholding an AVERAGED depth would be
	 * wrong — the mean of a doorway depth and the far plane is meaningless; average the
	 * TEST results.) ⚠️ The sky is the clear value, exactly: a threshold beside it is a distance,
	 * and every mountain past it emits shafts. */
	vec4 quad = textureGather(depthTex, uv, 0);
	nearest = emNearestDepth(emNearestDepth(quad.x, quad.y), emNearestDepth(quad.z, quad.w));
	float isLit = dot(vec4(lessThanEqual(quad, vec4(EmFarPlaneDepth))), vec4(0.25));

	/* THE SEA SEEN FROM UNDER IT (2026-11-23). The sea's underside is drawn and writes its depth: read alone, the
	 * test above takes it for a wall and the shafts vanish the instant the eye goes under (owner, water-world). A
	 * surface that lets the sky through does not block the sun: where the depth from BEFORE the translucent pass is
	 * the sky, the pixel is lit for what the surface transmits from below — Schlick at the transmitted angle, nothing
	 * past the critical angle (Snell's window), the surface taken at rest. */
	if ( seaWindowEnabled > 0.5 )
	{
		vec4 opaqueQuad = textureGather(opaqueDepthTex, uv, 0);
		float skyBehind = dot(vec4(lessThanEqual(opaqueQuad, vec4(EmFarPlaneDepth))), vec4(0.25));
		float cosIncidence = max(normalize(emRelativePosition(uv, EmFarPlaneDepth)).y, 0.0);
		float sin2Transmitted = WATER_IOR * WATER_IOR * (1.0 - (cosIncidence * cosIncidence));
		float through = 0.0;

		if ( sin2Transmitted < 1.0 )
		{
			through = 1.0 - (WATER_F0 + ((1.0 - WATER_F0) * pow(1.0 - sqrt(1.0 - sin2Transmitted), 5.0)));
		}

		isLit = max(isLit, skyBehind * through);
	}

	/* The sky behind a cloud is worth what the cloud lets through: the clouds write no depth, so the
	 * test above alone let the shafts shine straight through them (2026-09-24). */
	if ( mediaTransmittanceEnabled > 0.5 )
	{
		isLit *= texture(mediaTransmittanceTex, uv).r;
	}

	return isLit;
}

void main()
{
	/* JITTER COMPENSATION: the depth buffer is rasterized with the TAA sub-pixel offset,
	 * so its content belongs at (pixel - jitter) — sampling at vUV + jitterUV reads the
	 * value belonging AT vUV, keeping the mask silhouette position phase-stable. */
	vec2 sampleUV = vUV + vec2(jitterUVX, jitterUVY);
	float nearest;
	float isLit = litSky(sampleUV, nearest);

	/* UNITLESS (scene-colour pre-exposure D5, 2026-10-24): the mask holds the visibility only. The light's colour,
	 * intensity and the frame's pre-exposure are applied by the radial pass, so this EMA history never holds a
	 * radiance at a stale scale and needs no rescale when the pre-exposure steps. */
	vec4 current = vec4(vec3(isLit), isLit);

	/* TEMPORAL EMA of the mask: a source narrower than a pixel (a door slit) RASTERIZES
	 * differently at every TAA jitter offset — its flux in the depth buffer genuinely
	 * oscillates with the Halton phase, and the radial march integrates that into a
	 * streak vibration. Stable sampling cannot fix a source that really changes
	 * (fractional mask and jitter compensation both measured neutral); averaging over
	 * the jitter cycle can.
	 * THE HISTORY FOLLOWS THE CAMERA (2026-12-28): read at the same place of the screen, the mask lagged eight frames
	 * behind a turning camera, and the shafts with it. What blocks the light moves as its surface, the sky as a direction.
	 * Outside the previous picture there is no history. */
	vec4 seen = emNothingDrawn(nearest) ? vec4(normalize(emRelativePosition(sampleUV, EmFarPlaneDepth)), 0.0) : vec4(emRelativePosition(sampleUV, nearest), 1.0);
	vec2 previousUV;
	bool known = emPreviousUV(seen, previousUV) && all(greaterThanEqual(previousUV, vec2(0.0))) && all(lessThanEqual(previousUV, vec2(1.0)));
	vec4 previous = texture(previousMaskTex, previousUV);

	/* A camera that TRAVELS uncovers sky behind what it passes: the history there is of the thing which stood before it, and
	 * nothing in it says so. It is kept to what the frame sees around the pixel. */
	if ( historyClip > 0.0 )
	{
		vec2 texel = vec2(texelSizeX, texelSizeY);
		float least = isLit;
		float most = isLit;

		for ( int corner = 0; corner < 4; ++corner )
		{
			vec2 offset = vec2((corner & 1) == 0 ? -1.0 : 1.0, (corner & 2) == 0 ? -1.0 : 1.0) * texel;
			float ignored;
			float lit = litSky(sampleUV + offset, ignored);
			least = min(least, lit);
			most = max(most, lit);
		}

		previous = mix(previous, clamp(previous, vec4(least), vec4(most)), historyClip);
	}

	outColor = known && temporalAlpha < 1.0 ? mix(previous, current, temporalAlpha) : current;
}
)GLSL";

	constexpr auto RadialBlurFragmentShader = R"GLSL(
#version 450

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D occlusionTex;

layout(push_constant) uniform PushConstants
{
	float lightScreenX;
	float lightScreenY;
	float texelSizeX;
	float texelSizeY;
	float lightColorR;
	float lightColorG;
	float lightColorB;
	float lightIntensity;
	float density;
	float decay;
	float exposure;
	uint numSamples;
	float lightOnScreen;
	float jitterUVX;
	float jitterUVY;
	float temporalAlpha;
	float mediaTransmittanceEnabled;
	float seaWindowEnabled;
	float historyClip;
};

void main()
{
	vec2 lightPos = vec2(lightScreenX, lightScreenY);
	vec2 deltaUV = (vUV - lightPos);
	deltaUV *= (1.0 / float(numSamples)) * density;

	/* Dither the march start by a per-pixel fraction of ONE step (interleaved gradient
	 * noise — J. Jimenez, "Next Generation Post Processing in Call of Duty: Advanced
	 * Warfare", SIGGRAPH 2014). Without it, a small bright source (a door slit, a sky
	 * gap) falls BETWEEN the uniform taps and each surviving tap paints a discrete ghost
	 * copy of the source — a banded "dash train" along the radial direction, which then
	 * flickers with the TAA jitter phase (the occlusion mask is cut from the jittered
	 * depth buffer, and every sub-pixel wiggle of the silhouette replicates onto all
	 * copies). The dither dissolves the banding into unstructured sub-step noise that
	 * the radial accumulation and TAA smooth out. Deliberately STATIC per pixel: TAA
	 * integrates over its own jitter; a frame-varying dither would fight the history
	 * (measured on the RTGI animated-noise bench, engine caution-points). */
	float dither = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));

	vec2 sampleUV = vUV - deltaUV * dither;
	vec3 color = vec3(0.0);
	float illuminationDecay = 1.0;

	for (uint i = 0u; i < numSamples; ++i)
	{
		sampleUV -= deltaUV;
		vec3 sampleColor = texture(occlusionTex, sampleUV).rgb;
		sampleColor *= illuminationDecay;
		color += sampleColor;
		illuminationDecay *= decay;
	}

	/* The light's radiance (× the frame's pre-exposure, folded into lightIntensity on the CPU) on the unitless
	 * mask. */
	color *= vec3(lightColorR, lightColorG, lightColorB) * lightIntensity * (exposure / float(numSamples));
	color *= lightOnScreen;

	outColor = vec4(color, 1.0);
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
	VolumetricLight::create (uint32_t width, uint32_t height) noexcept
	{
		auto & renderer = this->renderer();

		/* Runtime OVERRIDES, absent by default. This effect had no settings key at all while EIGHT
		 * demos instantiated it with hand-tuned constants, so nothing about it could be A/B-ed at
		 * runtime — including against the world-space single-scattering pass meant to replace it.
		 *
		 * ⚠️ get(), NOT getOrSetDefault(), and the CURRENT parameter as the default. The TAA and
		 * MotionBlur contract (settings override the constructor, and register themselves in the
		 * file) is wrong here: five demos pass deliberately tuned values — Citadel 1.2/0.97/0.12/96,
		 * Liminal 0.6/0.98/0.12/96, LightAndShadowDebug and BasicScenery 0.8/0.98/0.12/64 — and an
		 * engine-wide default would silently double their god rays (exposure 0.12 vs 0.25). Worse,
		 * getOrSetDefault would let the FIRST demo run write its own values into a key the other
		 * seven then inherit. An absent key must change nothing; only a key the owner deliberately
		 * created takes over.
		 *
		 * ⚠️ None of these describes a participating medium: 'density' is a screen-space step
		 * multiplier and 'exposure' an arbitrary gain turning the light's LUX into the nits buffer.
		 * They all become meaningless the day the medium is real. */
		const auto & settings = renderer.primaryServices().settings();
		m_parameters.density = settings.get< float >(GraphicsPPVolumetricLightDensityKey, m_parameters.density);
		m_parameters.decay = settings.get< float >(GraphicsPPVolumetricLightDecayKey, m_parameters.decay);
		m_parameters.exposure = settings.get< float >(GraphicsPPVolumetricLightExposureKey, m_parameters.exposure);
		m_parameters.numSamples = settings.getInRange< uint32_t >(GraphicsPPVolumetricLightSampleCountKey, m_parameters.numSamples, MinGraphicsPPVolumetricLightSampleCount, MaxGraphicsPPVolumetricLightSampleCount);
		m_parameters.temporalAlpha = settings.get< float >(GraphicsPPVolumetricLightTemporalAlphaKey, m_parameters.temporalAlpha);

		constexpr auto format = VK_FORMAT_R16G16B16A16_SFLOAT;

		const auto halfW = (width > 1) ? width / 2 : 1U;
		const auto halfH = (height > 1) ? height / 2 : 1U;

		m_historyValid = false;
		m_occlusionWriteIndex = 0;

		/* Create occlusion targets (half-res, ping-pong: the pass blends the current
		 * binary test with the previous frame's mask — see the shader note). */
		for ( size_t index = 0; index < 2; ++index )
		{
			if ( !m_occlusionTargets[index].create(renderer, halfW, halfH, format, "VL_Occlusion" + std::to_string(index)) )
			{
				TraceError{TracerTag} << "Failed to create occlusion target #" << index << " !";

				return false;
			}
		}

		/* Create radial blur target (half-res). */
		if ( !m_radialTarget.create(renderer, halfW, halfH, format, "VL_Radial") )
		{
			TraceError{TracerTag} << "Failed to create radial blur target !";

			return false;
		}

		/* ---- Descriptor set layouts ---- */
		auto & layoutManager = renderer.layoutManager();

		/* Occlusion: depth + previous mask + the clouds' transmittance + the depth from before the translucent pass,
		 * then the view reconstruction. Radial: occlusion mask. */
		auto occlusionInputLayout = this->getInputLayout(OcclusionViewBinding, 1);
		auto singleInputLayout = this->getInputLayout(1);

		if ( occlusionInputLayout == nullptr || singleInputLayout == nullptr )
		{
			return false;
		}

		/* ---- Pipeline layouts ---- */
		{
			StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
			sets.emplace_back(occlusionInputLayout);

			m_occlusionLayout = layoutManager.getPipelineLayout(sets, {
				VkPushConstantRange{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(ScatterPushConstants)}
			});
		}

		{
			StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
			sets.emplace_back(singleInputLayout);

			m_radialLayout = layoutManager.getPipelineLayout(sets, {
				VkPushConstantRange{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(ScatterPushConstants)}
			});
		}

		if ( m_occlusionLayout == nullptr || m_radialLayout == nullptr )
		{
			return false;
		}

		/* ---- Compile shaders ---- */
		auto vertexModule = this->getFullscreenVertexShader();

		if ( vertexModule == nullptr )
		{
			TraceError{TracerTag} << "Failed to compile vertex shader !";

			return false;
		}

		auto & shaderManager = renderer.shaderManager();
		const auto & device = renderer.device();

		const auto occlusionFragment = shaderManager.getShaderModuleFromSourceCode(device, "VL_Occlusion_FS", ShaderType::FragmentShader,
			std::string{OcclusionHeader} +
			"\n#define WATER_IOR " + std::to_string(Scenes::WaterMedium::RefractiveIndex) +
			"\n#define WATER_F0 " + std::to_string(Scenes::WaterMedium::NormalReflectance) + "\n" +
			ViewReconstructionGLSL::sourceGLSL(0, OcclusionViewBinding) +
			OcclusionFragmentShader);

		if ( occlusionFragment == nullptr )
		{
			TraceError{TracerTag} << "Failed to compile occlusion shader !";

			return false;
		}

		const auto radialFragment = shaderManager.getShaderModuleFromSourceCode(device, "VL_Radial_FS", ShaderType::FragmentShader, RadialBlurFragmentShader);

		if ( radialFragment == nullptr )
		{
			TraceError{TracerTag} << "Failed to compile radial blur shader !";

			return false;
		}

		/* ---- Create pipelines ---- */
		/* NOTE: The occlusion pipeline is created against the [0] target; recording into
		 * [1] relies on Vulkan render pass compatibility (identical format/ops), exactly
		 * like the GIDenoiser history ping-pong. */
		m_occlusionPipeline = this->createFullscreenPipeline(ClassId, "VL_Occlusion", vertexModule, occlusionFragment, m_occlusionLayout, m_occlusionTargets[0]);
		m_radialPipeline = this->createFullscreenPipeline(ClassId, "VL_Radial", vertexModule, radialFragment, m_radialLayout, m_radialTarget);

		if ( m_occlusionPipeline == nullptr || m_radialPipeline == nullptr )
		{
			return false;
		}

		/* ---- Create descriptor sets (all per-frame: the ping-pong bindings rotate) ---- */

		m_occlusionPerFrame = this->createPerFrameDescriptorSets(occlusionInputLayout, ClassId, "VL_Occlusion_DescSet");
		m_radialPerFrame = this->createPerFrameDescriptorSets(singleInputLayout, ClassId, "VL_Radial_DescSet");

		return !(m_occlusionPerFrame.empty() || m_radialPerFrame.empty());
	}

	void
	VolumetricLight::destroy () noexcept
	{
		m_radialPerFrame.clear();
		m_occlusionPerFrame.clear();

		m_radialPipeline.reset();
		m_occlusionPipeline.reset();
		m_radialLayout.reset();
		m_occlusionLayout.reset();

		m_radialTarget.destroy();

		for ( auto & target : m_occlusionTargets )
		{
			target.destroy();
		}

		m_historyValid = false;
		m_occlusionWriteIndex = 0;
	}

	void
	VolumetricLight::recordOverlayPasses (const CommandBuffer & commandBuffer, const TextureInterface & /*inputColor*/, const FrameContext & context) noexcept
	{
		const auto * inputDepth = context.depth;
		const auto * lightSet = context.lightSet;

		const auto frameIndex = this->renderer().currentFrameIndex();

		/* 1. Project light direction to screen space.
		 * The frame's view: the matrices that produced the depth buffer. */
		const auto & frameView = *context.frameView;

		/* A view that is not the previous frame's (a camera cut, another scene): the previous mask is another picture. */
		if ( !frameView.frameHistoryContinues() )
		{
			m_historyValid = false;
		}
		const auto & viewMat = frameView.viewMatrix();
		/* UNJITTERED: the light screen position is the origin of every radial sampling
		 * line. Projected through the jittered matrix it wobbles with the Halton phase,
		 * and the whole line of taps shifts sub-pixel across an occlusion source that can
		 * be 1-2 half-res texels wide (a door slit) — the streaks vibrate. The position
		 * is a GEOMETRIC anchor, not a depth-buffer lookup: it must be phase-stable. */
		const auto & projMat = frameView.unjitteredProjectionMatrix();
		const auto & camPos = frameView.position();

		/* Light source direction (opposite of emission direction). */
		/* NOTE: The frame's sun (Scenes::LightSet::publishedMainLight()), never the live light. The chain admits this
		 * effect on the same record (PostProcessStack::FrameCapabilities::mainLight). */
		const auto & sun = lightSet->publishedMainLight(frameView.readStateIndex());
		const auto lightSource = (-sun.direction).normalized();
		/* The emitted chromaticity (unit luminance): the override is normalised the same way. */
		const auto lightColor = m_lightColorOverride.has_value() ? m_lightColorOverride->unitLuminanceChromaticity() : sun.chromaticity;
		/* A DISABLED light casts no shaft (the convention of VolumetricScattering, VolumetricMedia and LensFlare). A
		 * celestial clock switches its sun off at sunset and leaves its last intensity and its red chromaticity on it:
		 * read as is, every sky pixel kept radiating that red all night, amplified by the auto exposure to a saturated
		 * veil (measured 2026-10-26, WaterWorld's physical sky: the sun 20° down, the frame at 255 / 248 / 214 with the
		 * shafts, 0.1 without). The passes still run: the radial target is composited every frame and must be zero. */
		const auto lightIntensity = sun.enabled ? m_lightIntensityOverride.value_or(sun.intensity) : 0.0F;

		/* Project a far point along the light source direction. */
		const auto farPointX = camPos[0] + (lightSource.x() * 10000.0F);
		const auto farPointY = camPos[1] + (lightSource.y() * 10000.0F);
		const auto farPointZ = camPos[2] + (lightSource.z() * 10000.0F);

		/* Transform to view space (Matrix<4> * Vector<4>). */
		const Math::Vector< 4, float > worldPos{farPointX, farPointY, farPointZ, 1.0F};
		const auto viewPos = viewMat * worldPos;
		const auto clipPos = projMat * viewPos;

		auto lightOnScreen = (clipPos[3] > 0.0F) ? 1.0F : 0.0F;
		auto screenX = 0.5F;
		auto screenY = 0.5F;

		if ( clipPos[3] > 0.001F )
		{
			screenX = ((clipPos[0] / clipPos[3]) * 0.5F) + 0.5F;
			screenY = ((clipPos[1] / clipPos[3]) * 0.5F) + 0.5F;
		}

		/* Fade based on distance from screen center. */
		const auto dx = screenX - 0.5F;
		const auto dy = screenY - 0.5F;
		const auto distFromCenter = std::sqrt((dx * dx) + (dy * dy));
		lightOnScreen *= std::max(0.0F, std::min(1.0F, 1.0F - (distFromCenter * 0.5F)));

		/* 2. Update per-frame descriptors: depth + previous mask (ping-pong) for the
		 * occlusion pass, this frame's mask for the radial pass. */
		const uint32_t writeIdx = m_occlusionWriteIndex;
		const uint32_t readIdx = 1U - writeIdx;

		if ( inputDepth != nullptr )
		{
			static_cast< void >(m_occlusionPerFrame[frameIndex]->writeCombinedImageSampler(0, *inputDepth));
		}

		static_cast< void >(m_occlusionPerFrame[frameIndex]->writeCombinedImageSampler(1, m_occlusionTargets[readIdx]));

		/* Binding 2: the clouds' transmittance when the stack paired one this frame; otherwise the
		 * depth stands in (a valid descriptor), and the flag below tells the shader to ignore it. */
		const auto * mediaTransmittance = m_mediaTransmittance != nullptr ? m_mediaTransmittance : inputDepth;

		if ( mediaTransmittance != nullptr )
		{
			static_cast< void >(m_occlusionPerFrame[frameIndex]->writeCombinedImageSampler(2, *mediaTransmittance));
		}

		/* Binding 3: the depth from before the translucent pass (the material grab pass) when the frame's view is
		 * not clear of a sea that declares its water (FrameContext::seaImmersion, the one decision of the frame);
		 * otherwise the depth stands in, and the flag below tells the shader to ignore it. Binding 4: the view
		 * reconstruction (the pixel's ray, for what the surface lets through).
		 * NOTE: On an Astride frame the eye may be in the air: the term then changes nothing where the sky or an
		 * opaque surface is seen, and nothing on the sea seen from above (a ray that goes down is let through by
		 * no amount). What it wrongly lights is a translucent surface OTHER than the sea, seen more than 41 degrees
		 * above the horizon in front of the sky (engine item underwater-light-shafts). */
		const auto * grabPass = this->renderer().grabPass();
		const bool seaWindow =
			context.seaImmersion != SeaImmersion::Clear && context.view != nullptr && inputDepth != nullptr &&
			grabPass != nullptr && grabPass->hasDepth() && grabPass->depthImageView() != nullptr && grabPass->depthSampler() != nullptr;

		if ( seaWindow )
		{
			static_cast< void >(m_occlusionPerFrame[frameIndex]->writeCombinedImageSampler(3, *grabPass->depthImageView(), *grabPass->depthSampler(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
		}
		else if ( inputDepth != nullptr )
		{
			static_cast< void >(m_occlusionPerFrame[frameIndex]->writeCombinedImageSampler(3, *inputDepth));
		}

		if ( context.view != nullptr )
		{
			static_cast< void >(m_occlusionPerFrame[frameIndex]->writeUniformBufferObject(OcclusionViewBinding, *context.view));
		}
		static_cast< void >(m_radialPerFrame[frameIndex]->writeCombinedImageSampler(0, m_occlusionTargets[writeIdx]));

		/* The way the camera made since the previous picture: its position in that picture's view is what its translation was. Nothing under a
		 * millimetre (a held pose which breathes), everything from a centimetre. */
		const auto travelled = frameView.previousViewMatrix() * Math::Vector< 4, float >{camPos[0], camPos[1], camPos[2], 1.0F};
		const auto historyClip = std::clamp((std::hypot(travelled[0], travelled[1], travelled[2]) - 0.001F) / 0.009F, 0.0F, 1.0F);

		/* Build scatter push constants (shared by occlusion and radial passes). */
		const ScatterPushConstants scatterPC{
			.lightScreenX = screenX,
			.lightScreenY = screenY,
			.texelSizeX = 1.0F / static_cast< float >(m_occlusionTargets[0].width()),
			.texelSizeY = 1.0F / static_cast< float >(m_occlusionTargets[0].height()),
			.lightColorR = lightColor[Base::Math::X],
			.lightColorG = lightColor[Base::Math::Y],
			.lightColorB = lightColor[Base::Math::Z],
			/* PRE-EXPOSURE (step 6, D8): the shafts are added to a scene colour that holds nits × E_pre. Read by
			 * the radial pass only: the occlusion mask is unitless. */
			.lightIntensity = lightIntensity * context.preExposure,
			.density = m_parameters.density,
			.decay = m_parameters.decay,
			.exposure = m_parameters.exposure,
			.numSamples = m_parameters.numSamples,
			.lightOnScreen = lightOnScreen,
			/* NDC jitter -> UV units (frame-history contract, same as the TAA resolve). */
			.jitterUVX = context.projectionJitter.x() * 0.5F,
			.jitterUVY = context.projectionJitter.y() * 0.5F,
			/* First frame after (re)creation: the previous-mask image is uninitialised. */
			.temporalAlpha = m_historyValid ? m_parameters.temporalAlpha : 1.0F,
			.mediaTransmittanceEnabled = m_mediaTransmittance != nullptr ? 1.0F : 0.0F,
			.seaWindowEnabled = seaWindow ? 1.0F : 0.0F,
			.historyClip = historyClip
		};

		/* 4. Pass 1: Occlusion extraction + temporal EMA. */
		IndirectPostProcessEffect::recordFullscreenPass(
			commandBuffer,
			m_occlusionTargets[writeIdx],
			*m_occlusionPipeline,
			*m_occlusionLayout,
			*m_occlusionPerFrame[frameIndex],
			&scatterPC,
			sizeof(ScatterPushConstants)
		);

		/* 5. Pass 2: Radial blur. */
		IndirectPostProcessEffect::recordFullscreenPass(
			commandBuffer,
			m_radialTarget,
			*m_radialPipeline,
			*m_radialLayout,
			*m_radialPerFrame[frameIndex],
			&scatterPC,
			sizeof(ScatterPushConstants)
		);

		/* Flip the mask ping-pong for the next frame. */
		m_occlusionWriteIndex = readIdx;
		m_historyValid = true;
	}

	IndirectPostProcessEffect::CombineContribution
	VolumetricLight::combineContribution (const FrameContext & context) const noexcept
	{
		CombineContribution contribution;
		contribution.prefix = "vlight";
		contribution.samplers.emplace_back(CombineSamplerInput{.nameSuffix = "Tex", .texture = &m_radialTarget});

		/* What stands in front of the shafts and was laid before the temporal resolve (EffectSlot::VolumetricLight). They are asked NOW, once
		 * recorded. One medium missing, the shafts' own texture stands in, with an extinction of zero: one variant of the shader, never one more
		 * compiled the frame the eye goes under the sea. */
		const auto fog = m_fog != nullptr ? m_fog->laidMedium() : LaidMedium{};
		const auto water = m_water != nullptr ? m_water->laidMedium() : LaidMedium{};

		contribution.samplers.emplace_back(CombineSamplerInput{.nameSuffix = "FogTex", .texture = fog.thickness != nullptr ? fog.thickness : &m_radialTarget});
		contribution.samplers.emplace_back(CombineSamplerInput{.nameSuffix = "WaterTex", .texture = water.thickness != nullptr ? water.thickness : &m_radialTarget});
		contribution.dynamics.emplace_back(fog.extinction[0], fog.extinction[1], fog.extinction[2], context.projectionJitter.x() * 0.5F);
		contribution.dynamics.emplace_back(water.extinction[0], water.extinction[1], water.extinction[2], context.projectionJitter.y() * 0.5F);

		/* A pure addition of the shafts (the lightOnScreen fade is already in them). The media in front were rasterized with the jitter of the frame,
		 * which nothing resolves after this point: they are read where they stand without it. */
		contribution.code =
			"\tvec2 vlightUV = vUV + vec2(emDyn.vlightDynamics0.w, emDyn.vlightDynamics1.w);\n"
			"\tvec3 vlightThickness = emDyn.vlightDynamics0.rgb * texture(vlightFogTex, vlightUV).a + emDyn.vlightDynamics1.rgb * texture(vlightWaterTex, vlightUV).a;\n"
			"\tem_Color.rgb += texture(vlightTex, vUV).rgb * exp(-vlightThickness);\n"
			"\tem_Color.a = 1.0;\n";

		return contribution;
	}
}
