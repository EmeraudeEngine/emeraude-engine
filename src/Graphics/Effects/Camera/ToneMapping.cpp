/*
 * src/Graphics/Effects/Camera/ToneMapping.cpp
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

#include "ToneMapping.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Effects/Camera/LuminanceHistogram.hpp"
#include "Graphics/Effects/Camera/VeilingGlare.hpp"
#include "Graphics/Photometry.hpp"
#include "Graphics/Renderer.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/Types.hpp"
#include "Scenes/Component/Camera.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/Sync/BufferMemoryBarrier.hpp"
#include "Vulkan/Sync/ImageMemoryBarrier.hpp"

namespace
{
	using namespace EmEn;

	/* ---- Internal push constant structures ---- */

	struct AdaptationPushConstants
	{
		float deltaTime;
		float adaptSpeedUp;
		float adaptSpeedDown;
		/* 1 on the first execution after (re)creation: the 1x1 history was never written and
		 * must not leak into the EMA (a recycled NaN would survive it forever). */
		uint32_t resetHistory;
		/* The share of the lit texels left out at each end of the histogram: metered between low and high, in [0, 1]. */
		float lowShare;
		float highShare;
		/* What the histogram must add up to (LuminanceHistogram::texelCount()). */
		uint32_t texelCount;
		float padding1;
	};

	static_assert(sizeof(AdaptationPushConstants) == 32, "The push constants of the adaptation must stay 32 bytes (GLSL mirror).");

	struct AutoExposurePushConstants
	{
		float exposure;
		float gamma;
		uint32_t tonemapOperator;
		float keyValue;
		float minExposure;
		float maxExposure;
		float bloomIntensity;
		float padding1;
	};

	/**
	 * @brief Returns a shader source with the EM_BLOOM define inserted after the #version line.
	 * @note The bloom variant of the tonemap shaders adds a glare sampler and the additive
	 * term the retired VeilingGlare composite pass used to apply.
	 */
	std::string
	withGlareDefine (const char * source) noexcept
	{
		std::string result{source};

		/* Insert after the #version LINE — the raw string literals begin with a newline,
		 * so "first line" is not it, and a define before #version is invalid GLSL. */
		const auto versionPos = result.find("#version");
		const auto endOfVersionLine = versionPos != std::string::npos ? result.find('\n', versionPos) : std::string::npos;

		if ( endOfVersionLine != std::string::npos )
		{
			result.insert(endOfVersionLine + 1, "#define EM_BLOOM\n");
		}

		return result;
	}

	/* ---- GLSL Shader Sources ---- */

	/* The metering: the average of the logarithm of the luminance between two shares of the lit texels, then its temporal
	 * adaptation. After the #version line and the storage block of the histogram (LuminanceHistogram::blockGLSL()).
	 *
	 * The darkest and the brightest texels are left out because the exposure is set for the picture, not for its extremes: a
	 * small sun or a black corner moves an average of the whole frame, never this one. Same principle as the default metering
	 * of Unreal Engine 5 (histogram, Low / High Percent) and the Automatic Histogram of Unity HDRP.
	 * ⚠️ The shares are those of the LIT texels: the black ones, often half of a picture without a sky, are in no bin.
	 *
	 * The adaptation is an asymmetric exponential moving average of the logarithm.
	 * Reference: Lagarde & de Rousiers, "Moving Frostbite to PBR", SIGGRAPH 2014. */
	constexpr auto AdaptationFragmentShader = R"GLSL(
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D prevAdaptedTex;

layout(push_constant) uniform PushConstants
{
	float deltaTime;
	float adaptSpeedUp;
	float adaptSpeedDown;
	uint resetHistory;
	float lowShare;
	float highShare;
	uint texelCount;
	float padding1;
};

/* What the history holds until a first texel is lit: outside the window below, so the first measurement replaces it at once
 * instead of being approached, and the CPU reads "no measurement yet". */
const float Unmeasured = -100.0;

/* ⚠️ The validity of the history is a RANGE TEST, never isnan() / isinf(): Metal is compiled with fast math, under which
 * those may be folded away. Every comparison against a NaN is false, so a range rejects it, with the finite but absurd
 * values a corrupt memory gives. The margin absorbs the rounding of the two edges. */
bool
isPlausible (float logLuminance)
{
	return logLuminance >= MinLogLuminance - 0.1 && logLuminance <= MaxLogLuminance + 0.1;
}

void main()
{
	float prevAdapted = texture(prevAdaptedTex, vec2(0.5)).r;

	/* 1. The texels filed. */
	uint lit = 0u;

	for ( uint bin = 0u; bin < BinCount; ++bin )
	{
		lit += histogram.texels[bin];
	}

	/* Every texel read is in one place and one only. A histogram that does not add up was read from a corrupt memory. */
	bool sound = lit + histogram.blackTexels + histogram.invalidTexels == texelCount;

	/* 2. The average between the two shares. A bin across one of them counts for the part inside. */
	float skip = float(lit) * lowShare;
	float wanted = float(lit) * (highShare - lowShare);
	float weight = 0.0;
	float sum = 0.0;

	for ( uint bin = 0u; bin < BinCount; ++bin )
	{
		float texels = float(histogram.texels[bin]);
		float skipped = min(texels, skip);
		float taken = clamp(wanted - weight, 0.0, texels - skipped);

		skip -= skipped;

		if ( taken > 0.0 )
		{
			/* Where the texels of this bin stand on average, each in the middle of its step. */
			float position = float(bin) + ((float(histogram.steps[bin]) / texels) + 0.5) / float(StepsPerBin);

			sum += position * taken;
			weight += taken;
		}
	}

	/* Nothing to meter: an unsound histogram, or a picture wholly black, which no exposure would light. */
	bool measured = sound && weight > 0.0;
	float currentLogLum = measured ? MinLogLuminance + (sum / weight) / BinsPerUnit : Unmeasured;

	/* REPORTED, never silent: the CPU counts the frames where something had to be refused, a texel that is not a number or the
	 * whole histogram (ToneMapping::meteredRejectedCount()). A black picture is not one of them. */
	float refused = ( !sound || histogram.invalidTexels != 0u ) ? 1.0 : 0.0;

	/* 3. No usable history: just created (its content is undefined), or nothing was lit yet. The measurement as it is. */
	if ( resetHistory != 0u || !isPlausible(prevAdapted) )
	{
		outColor = vec4(currentLogLum, refused, 0.0, 1.0);

		return;
	}

	/* No measurement: HOLD the history, like a light meter. The average is an infinite-impulse filter: one absurd value fed to
	 * it would move the exposure for seconds, a NaN for ever. */
	if ( !measured )
	{
		outColor = vec4(prevAdapted, refused, 0.0, 1.0);

		return;
	}

	/* Asymmetric speed: adapt faster when the scene brightens (pupil constricts),
	 * slower when it darkens (pupil dilates) — matching human eye behavior. */
	float speed = (currentLogLum > prevAdapted) ? adaptSpeedDown : adaptSpeedUp;
	float adapted = prevAdapted + (currentLogLum - prevAdapted) * (1.0 - exp(-deltaTime * speed));

	outColor = vec4(adapted, refused, 0.0, 1.0);
}
)GLSL";

	/* Standard tone mapping without auto-exposure (unchanged from original). */
	constexpr auto ToneMappingFragmentShader = R"GLSL(
#version 450

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D inputTex;
#ifdef EM_BLOOM
layout(set = 0, binding = 1) uniform sampler2D bloomTex;
#endif

layout(push_constant) uniform PushConstants
{
	float exposure;
	float gamma;
	uint tonemapOperator;
	float bloomIntensity;
};

/* ACES Filmic approximation (K. Narkowicz, "ACES Filmic Tone Mapping Curve", 2016: a rational fit of the RRT + ODT, no
 * colour matrices; S. Hill's fit is the one with the matrices). */
vec3 acesFilmic (vec3 x)
{
	const float a = 2.51;
	const float b = 0.03;
	const float c = 2.43;
	const float d = 0.59;
	const float e = 0.14;
	return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

/* Reinhard tone mapping. */
vec3 reinhard (vec3 x)
{
	return x / (1.0 + x);
}

/* Uncharted 2 tone mapping (John Hable). */
vec3 uncharted2Tonemap (vec3 x)
{
	const float A = 0.15;
	const float B = 0.50;
	const float C = 0.10;
	const float D = 0.20;
	const float E = 0.02;
	const float F = 0.30;
	return ((x * (A * x + C * B) + D * E) / (x * (A * x + B) + D * F)) - E / F;
}

vec3 uncharted2 (vec3 color)
{
	const float W = 11.2;
	vec3 curr = uncharted2Tonemap(color);
	vec3 whiteScale = vec3(1.0) / uncharted2Tonemap(vec3(W));
	return curr * whiteScale;
}

void main()
{
	vec3 hdrColor = texture(inputTex, vUV).rgb;

#ifdef EM_BLOOM
	/* Additive glare, exactly what the retired VeilingGlare composite pass applied
	 * (original + bloom * intensity) — before the exposure, like the composite
	 * that used to run before this pass. */
	hdrColor += texture(bloomTex, vUV).rgb * bloomIntensity;
#endif

	/* Apply exposure. */
	hdrColor *= exposure;

	/* Apply selected tone mapping operator. */
	vec3 mapped;
	if (tonemapOperator == 0u)
	{
		mapped = acesFilmic(hdrColor);
	}
	else if (tonemapOperator == 1u)
	{
		mapped = reinhard(hdrColor);
	}
	else
	{
		mapped = uncharted2(hdrColor);
	}

	/* Gamma correction. */
	mapped = pow(mapped, vec3(1.0 / gamma));

	outColor = vec4(mapped, 1.0);
}
)GLSL";

	/* Tone mapping with auto-exposure: reads adapted luminance from a 1x1 texture. */
	constexpr auto AutoExposureToneMappingFragmentShader = R"GLSL(
#version 450

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D inputTex;
layout(set = 0, binding = 1) uniform sampler2D adaptedLumTex;
#ifdef EM_BLOOM
layout(set = 0, binding = 2) uniform sampler2D bloomTex;
#endif

layout(push_constant) uniform PushConstants
{
	float exposure;
	float gamma;
	uint tonemapOperator;
	float keyValue;
	float minExposure;
	float maxExposure;
	float bloomIntensity;
	float padding1;
};

/* ACES Filmic approximation (K. Narkowicz, "ACES Filmic Tone Mapping Curve", 2016: a rational fit of the RRT + ODT, no
 * colour matrices; S. Hill's fit is the one with the matrices). */
vec3 acesFilmic (vec3 x)
{
	const float a = 2.51;
	const float b = 0.03;
	const float c = 2.43;
	const float d = 0.59;
	const float e = 0.14;
	return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

/* Reinhard tone mapping. */
vec3 reinhard (vec3 x)
{
	return x / (1.0 + x);
}

/* Uncharted 2 tone mapping (John Hable). */
vec3 uncharted2Tonemap (vec3 x)
{
	const float A = 0.15;
	const float B = 0.50;
	const float C = 0.10;
	const float D = 0.20;
	const float E = 0.02;
	const float F = 0.30;
	return ((x * (A * x + C * B) + D * E) / (x * (A * x + B) + D * F)) - E / F;
}

vec3 uncharted2 (vec3 color)
{
	const float W = 11.2;
	vec3 curr = uncharted2Tonemap(color);
	vec3 whiteScale = vec3(1.0) / uncharted2Tonemap(vec3(W));
	return curr * whiteScale;
}

void main()
{
	vec3 hdrColor = texture(inputTex, vUV).rgb;

#ifdef EM_BLOOM
	/* Additive glare, exactly what the retired VeilingGlare composite pass applied
	 * (original + bloom * intensity) — before the exposure, like the composite
	 * that used to run before this pass. */
	hdrColor += texture(bloomTex, vUV).rgb * bloomIntensity;
#endif

	/* Compute auto-exposure from adapted log-luminance. */
	float adaptedLogLum = texture(adaptedLumTex, vec2(0.5)).r;
	float avgLuminance = exp(adaptedLogLum);
	float autoExposure = keyValue / max(avgLuminance, 0.001);

	/* NaN-DETERMINISTIC SATURATION. Replaces clamp(), whose behaviour on a NaN is undefined
	 * and hardware-dependent — on this path a NaN used to come out as the ISO CEILING, i.e.
	 * the brightest possible exposure, blowing the whole frame to white. Every comparison
	 * against a NaN is false, so it can only reach the last branch: an unusable measurement
	 * now saturates DARK (the ISO floor) instead of bright. That is the recoverable
	 * direction — highlights are preserved and the anomaly is legible instead of blinding.
	 * The adaptation pass already rejects implausible values, so this is defence in depth. */
	autoExposure = (autoExposure >= minExposure && autoExposure <= maxExposure)
		? autoExposure
		: ((autoExposure > maxExposure) ? maxExposure : minExposure);

	/* Apply combined manual + auto exposure. */
	hdrColor *= exposure * autoExposure;

	/* Apply selected tone mapping operator. */
	vec3 mapped;
	if (tonemapOperator == 0u)
	{
		mapped = acesFilmic(hdrColor);
	}
	else if (tonemapOperator == 1u)
	{
		mapped = reinhard(hdrColor);
	}
	else
	{
		mapped = uncharted2(hdrColor);
	}

	/* Gamma correction. */
	mapped = pow(mapped, vec3(1.0 / gamma));

	outColor = vec4(mapped, 1.0);
}
)GLSL";

}

namespace EmEn::Graphics::Effects::Camera
{
	using namespace Base;
	using namespace Vulkan;
	using namespace Saphir;

	/* ---- Pipeline Creation ---- */

	bool
	ToneMapping::createPipelines () noexcept
	{
		auto & renderer = this->renderer();
		auto & shaderManager = renderer.shaderManager();
		const auto & device = renderer.device();

		/* Get the shared fullscreen vertex shader from the base class. */
		auto vertexModule = this->getFullscreenVertexShader();

		if ( vertexModule == nullptr )
		{
			TraceError{ClassId} << "Failed to compile tone mapping vertex shader !";

			return false;
		}

		/* The bloom variant bakes an extra glare sampler + additive term into the two
		 * tonemap shaders (the retired VeilingGlare composite pass, folded here). */
		const bool withGlare = m_glareSource != nullptr;

		/* Compile fragment shaders. */
		auto tmFragment = withGlare
			? shaderManager.getShaderModuleFromSourceCode(device, "ToneMappingGlareFS", ShaderType::FragmentShader, withGlareDefine(ToneMappingFragmentShader))
			: shaderManager.getShaderModuleFromSourceCode(device, "ToneMappingFS", ShaderType::FragmentShader, ToneMappingFragmentShader);
		auto adaptFragment = shaderManager.getShaderModuleFromSourceCode(device, "AdaptationFS", ShaderType::FragmentShader, "#version 450\n" + LuminanceHistogram::blockGLSL(0, 1, true) + AdaptationFragmentShader);
		auto autoExpFragment = withGlare
			? shaderManager.getShaderModuleFromSourceCode(device, "AutoExpToneMappingGlareFS", ShaderType::FragmentShader, withGlareDefine(AutoExposureToneMappingFragmentShader))
			: shaderManager.getShaderModuleFromSourceCode(device, "AutoExpToneMappingFS", ShaderType::FragmentShader, AutoExposureToneMappingFragmentShader);

		if ( tmFragment == nullptr || adaptFragment == nullptr || autoExpFragment == nullptr )
		{
			TraceError{ClassId} << "Failed to compile tone mapping shaders !";

			return false;
		}

		/* Descriptor set layouts. */
		auto singleInputLayout = this->getInputLayout(1);
		auto dualInputLayout = this->getInputLayout(2);
		/* Tonemap-pass layouts grow by one sampler in the bloom variant. */
		auto tonemapInputLayout = withGlare ? dualInputLayout : singleInputLayout;
		auto autoExpInputLayout = withGlare ? this->getInputLayout(3) : dualInputLayout;

		const auto adaptInputLayout = this->adaptationInputLayout();

		if ( singleInputLayout == nullptr || dualInputLayout == nullptr || autoExpInputLayout == nullptr || adaptInputLayout == nullptr )
		{
			return false;
		}

		/* Push constant ranges. */
		const StaticVector< VkPushConstantRange, 4 > pcRange16{
			VkPushConstantRange{
				.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
				.offset = 0,
				.size = 16  /* sizeof(ToneMappingPushConstants) */
			}
		};

		const StaticVector< VkPushConstantRange, 4 > pcRange32{
			VkPushConstantRange{
				.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
				.offset = 0,
				.size = 32  /* sizeof(AutoExposurePushConstants) / AdaptationPushConstants */
			}
		};

		/* Pipeline layouts. */
		auto & layoutManager = renderer.layoutManager();

		{
			StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
			sets.emplace_back(tonemapInputLayout);

			m_tonemapPipelineLayout = layoutManager.getPipelineLayout(sets, pcRange16);
		}

		{
			StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
			sets.emplace_back(adaptInputLayout);

			m_adaptPipelineLayout = layoutManager.getPipelineLayout(sets, pcRange32);
		}

		{
			StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
			sets.emplace_back(autoExpInputLayout);

			m_autoExpPipelineLayout = layoutManager.getPipelineLayout(sets, pcRange32);
		}

		if ( m_tonemapPipelineLayout == nullptr || m_adaptPipelineLayout == nullptr || m_autoExpPipelineLayout == nullptr )
		{
			return false;
		}

		/* Create pipelines. */
		m_pipeline = this->createFullscreenPipeline(ClassId, "ToneMapping", vertexModule, tmFragment, m_tonemapPipelineLayout, m_outputTarget);
		m_adaptPipeline = this->createFullscreenPipeline(ClassId, "Adaptation", vertexModule, adaptFragment, m_adaptPipelineLayout, m_adaptTargets[0]);
		m_autoExposurePipeline = this->createFullscreenPipeline(ClassId, "AutoExpToneMapping", vertexModule, autoExpFragment, m_autoExpPipelineLayout, m_outputTarget);

		return m_pipeline != nullptr && m_adaptPipeline != nullptr && m_autoExposurePipeline != nullptr;
	}

	/* ---- Descriptor Set Creation ---- */

	std::shared_ptr< DescriptorSetLayout >
	ToneMapping::adaptationInputLayout () noexcept
	{
		constexpr auto LayoutId{"ToneMappingAdaptation"};

		auto & layoutManager = this->renderer().layoutManager();
		auto layout = layoutManager.getDescriptorSetLayout(LayoutId);

		if ( layout == nullptr )
		{
			layout = layoutManager.prepareNewDescriptorSetLayout(LayoutId);
			layout->setIdentifier(ClassId, "Adaptation", "DescriptorSetLayout");

			if ( !layout->declareCombinedImageSampler(0, VK_SHADER_STAGE_FRAGMENT_BIT) ||
				 !layout->declareStorageBuffer(1, VK_SHADER_STAGE_FRAGMENT_BIT) ||
				 !layoutManager.createDescriptorSetLayout(layout) )
			{
				TraceError{ClassId} << "Unable to create the input layout of the adaptation !";

				return nullptr;
			}
		}

		return layout;
	}

	bool
	ToneMapping::createDescriptorSets () noexcept
	{
		const auto singleInputLayout = this->getInputLayout(1);
		const auto dualInputLayout = this->getInputLayout(2);

		if ( singleInputLayout == nullptr || dualInputLayout == nullptr )
		{
			return false;
		}

		/* Per-frame tonemap-pass descriptor sets (manual exposure path): single input,
		 * or dual with the bloom variant (binding 1 = glare). */
		{
			const auto tonemapInputLayout = m_glareSource != nullptr ? dualInputLayout : singleInputLayout;

			m_tonemapDescPerFrame = this->createPerFrameDescriptorSets(tonemapInputLayout, ClassId, "TonemapPassDescSet");

			if ( m_tonemapDescPerFrame.empty() )
			{
				return false;
			}
		}

		/* Per-frame adaptation descriptor sets.
		 * Binding 0 = previous adapted luminance (updated each frame for the ping-pong), binding 1 = the histogram. */
		m_adaptPerFrame = this->createPerFrameDescriptorSets(this->adaptationInputLayout(), ClassId, "AdaptDescSet");

		if ( m_adaptPerFrame.empty() )
		{
			return false;
		}

		for ( const auto & descriptorSet : m_adaptPerFrame )
		{
			if ( !descriptorSet->writeStorageBuffer(1, m_histogram.descriptorInfo()) )
			{
				return false;
			}
		}

		/* Per-frame auto-exposure tone mapping descriptor sets.
		 * Binding 0 = HDR input, binding 1 = adapted luminance, (bloom variant: binding 2 = glare). */
		{
			const auto autoExpInputLayout = m_glareSource != nullptr ? this->getInputLayout(3) : dualInputLayout;

			if ( autoExpInputLayout == nullptr )
			{
				return false;
			}

			m_autoExpDescPerFrame = this->createPerFrameDescriptorSets(autoExpInputLayout, ClassId, "AutoExpDescSet");

			if ( m_autoExpDescPerFrame.empty() )
			{
				return false;
			}
		}

		return true;
	}

	/* ---- Lifecycle ---- */

	bool
	ToneMapping::create (uint32_t width, uint32_t height) noexcept
	{
		auto & renderer = this->renderer();

		/* Output is LDR (8-bit per channel). */
		if ( !m_outputTarget.create(renderer, width, height, VK_FORMAT_R8G8B8A8_UNORM, "ToneMappingOutput") )
		{
			TraceError{ClassId} << "Failed to create tone mapping output target !";

			return false;
		}

		if ( !m_histogram.create(renderer) )
		{
			TraceError{ClassId} << "Failed to create the luminance histogram !";

			return false;
		}

		/* Create adaptation ping-pong targets (2x 1x1). TRANSFER_SRC because the metered
		 * luminance is copied back to a host-visible buffer every frame (see the readback ring
		 * in execute()): without that usage the barrier to TRANSFER_SRC_OPTIMAL is invalid.
		 *
		 * ⚠️ RG32F, never a half float: the EMA's history accumulates here, one small step per
		 * frame. In RGBA16F the step was 2^-7 near ln L = 8.4 (4 400 nits), so any step under
		 * 2^-8 rounded to nothing and the meter froze inside a dead band that widened with the
		 * frame rate (about ±1.8 in ln at 900 FPS): the same scene exposed 0.46 EV apart between
		 * 650 and 390 FPS (docs/caution-points.md, fixed 2026-12-06). A float32 step there is 2^-20.
		 * Red = the adapted ln-luminance, green = the rejection flag; the depth of field's focus history
		 * uses the same 1x1 RG32F ping-pong. An RG32F texel is 8 B, like the RGBA16F one it replaces. */
		constexpr auto adaptFormat = VK_FORMAT_R32G32_SFLOAT;

		uint32_t adaptIndex = 0;

		for ( auto & target : m_adaptTargets )
		{
			if ( !target.create(renderer, 1, 1, adaptFormat, "AdaptLum" + std::to_string(adaptIndex), VK_IMAGE_USAGE_TRANSFER_SRC_BIT) )
			{
				TraceError{ClassId} << "Failed to create adaptation target " << adaptIndex << " !";

				return false;
			}

			++adaptIndex;
		}

		m_currentAdaptIndex = 0;

		/* Metered-exposure readback ring: one tiny (8 B, a single RG32F texel) host-visible
		 * slot per frame in flight, persistently mapped. Slot N receives the adaptation value
		 * written during frame N and is read back when slot N comes around again — its fence
		 * has passed by then, so the read never stalls and costs framesInFlight frames of
		 * latency, the standard readback pattern. */
		{
			m_meteredReadback.clear();
			m_meteredReadback.resize(renderer.framesInFlight());

			for ( auto & slot : m_meteredReadback )
			{
				slot.buffer = std::make_unique< Vulkan::Buffer >(renderer.device(), static_cast< VkBufferCreateFlags >(0), 8, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true);
				slot.buffer->setMemoryFamily(Vulkan::MemoryFamily::Readback, ClassId);
				slot.buffer->setHostReadable(true);

				if ( !slot.buffer->createOnHardware() )
				{
					TraceError{ClassId} << "Failed to create a metered-exposure readback slot !";

					return false;
				}

				slot.mappedPtr = slot.buffer->mapMemoryAs< uint8_t >();

				if ( slot.mappedPtr == nullptr )
				{
					TraceError{ClassId} << "Failed to map a metered-exposure readback slot !";

					return false;
				}

				slot.pending = false;
			}

			m_meteredSensitivity = 0.0F;
			m_meteredShutterSpeed = 0.0F;
			m_meteredLuminance = 0.0F;
			m_meteredRejectedCount = 0;
		}

		/* Create pipelines. */
		if ( !this->createPipelines() )
		{
			TraceError{ClassId} << "Failed to create tone mapping pipelines !";

			return false;
		}

		/* Create descriptor sets. */
		if ( !this->createDescriptorSets() )
		{
			TraceError{ClassId} << "Failed to create tone mapping descriptor sets !";

			return false;
		}

		m_firstFrame = true;

		return true;
	}

	void
	ToneMapping::destroy () noexcept
	{
		/* Auto-exposure descriptor sets. */
		m_autoExpDescPerFrame.clear();
		m_adaptPerFrame.clear();

		/* Standard descriptor sets. */
		m_tonemapDescPerFrame.clear();

		/* Auto-exposure pipelines. */
		m_autoExposurePipeline.reset();
		m_adaptPipeline.reset();

		/* Standard pipeline. */
		m_pipeline.reset();

		/* Auto-exposure pipeline layouts. */
		m_autoExpPipelineLayout.reset();
		m_adaptPipelineLayout.reset();

		/* Standard pipeline layouts. */
		m_tonemapPipelineLayout.reset();

		/* Adaptation targets. */
		for ( auto & target : m_adaptTargets )
		{
			target.destroy();
		}

		/* Luminance histogram: after the descriptor sets that read it. */
		m_histogram.destroy();

		/* Output target. */
		m_outputTarget.destroy();

		/* Metered-exposure readback ring (persistently mapped). */
		for ( auto & slot : m_meteredReadback )
		{
			if ( slot.buffer != nullptr && slot.mappedPtr != nullptr )
			{
				slot.buffer->unmapMemory();
			}
		}

		m_meteredReadback.clear();
		m_meteredSensitivity = 0.0F;
		m_meteredShutterSpeed = 0.0F;
		m_meteredLuminance = 0.0F;
		m_meteredRejectedCount = 0;

		m_firstFrame = true;
		m_currentAdaptIndex = 0;
	}

	ToneMapping::ExposureTerms
	ToneMapping::resolveExposure (const Scenes::Component::Camera * camera) const noexcept
	{
		/* The exposure compensation is an EV bias: each EV doubles/halves the light gathered. */
		float exposure = m_parameters.exposure;
		float keyValue = m_parameters.keyValue;
		bool autoExposureEnabled = m_parameters.autoExposureEnabled;
		auto minExposure = m_parameters.minExposure;
		auto maxExposure = m_parameters.maxExposure;
		auto lowPercentile = m_parameters.meteringLowPercentile;
		auto highPercentile = m_parameters.meteringHighPercentile;

		if ( camera != nullptr )
		{
			autoExposureEnabled = camera->isAutoExposureEnabled();
			lowPercentile = camera->meteringLowPercentile();
			highPercentile = camera->meteringHighPercentile();

			/* ⚠️ The shader multiplies the two terms (`hdrColor *= exposure * autoExposure`), so
			 * they must never both carry the physical exposure — applying both compounded them
			 * into ~3e-6 and rendered the scene black. In AUTO mode the metering IS the exposure,
			 * so the multiplier here is exactly 1: the EV compensation biases the METERING TARGET
			 * (the key value) INSIDE the sensor clamp, the way a real auto-ISO body works — the
			 * bias shifts what the metering aims for and saturates at the same ISO ceiling, it
			 * does not post-amplify beyond the sensor. In MANUAL mode there is no metering: the
			 * full APEX exposure goes here (EV100 = log2(N^2 / t * 100 / S), exposure =
			 * 1 / (1.2 * 2^EV100), Lagarde & de Rousiers, Frostbite), and the compensation is a
			 * straight EV bias on it. Both only mean something because the scene carries
			 * photometric units. */
			if ( autoExposureEnabled )
			{
				exposure = 1.0F;
				keyValue = m_parameters.keyValue * std::exp2(camera->exposureCompensation());
			}
			else
			{
				const auto exposureValue = Photometry::exposureValue100(camera->aperture(), camera->shutterSpeed(), camera->sensitivity());

				exposure = Photometry::exposureFromValue100(exposureValue) * std::exp2(camera->exposureCompensation());
			}

			/* AUTO-ISO, then APERTURE PRIORITY (owner decision, 2026-09-26). The aperture is never
			 * touched: it drives the depth of field, the look a camera style is chosen for. The
			 * metering moves the SENSITIVITY first, across the sensor's whole range at the authored
			 * shutter; once the ISO sits at its floor it shortens the SHUTTER, down to the body's
			 * fastest speed, instead of overexposing — what a real body does in Av with auto-ISO.
			 * ⚠️ The ISO-only metering this replaces could not close down at all past ISO 100: once
			 * the photometric recalibration made a daylight scene bright enough, every wider-aperture
			 * camera style overexposed by 2.4 to 5.8 EV (f/2.8 at 1/125 s on `forest`, EV100 ≈ 14.3: 4.4 EV),
			 * and the style effects composited over a white frame.
			 * The dark end is unchanged: the metering never slows the shutter, the ISO ceiling is the
			 * bound (a longer exposure would lengthen the motion blur the author set).
			 * A higher ISO or a longer time means a lower EV100, hence a larger exposure, which is
			 * why the bounds cross over. The shutter the metering lands on is reported by
			 * meteredShutterSpeed() and drives the motion blur (FrameContext::shutterSpeed). */
			minExposure = Photometry::exposureFromValue100(Photometry::exposureValue100(camera->aperture(), Scenes::Component::Camera::FastestShutterSpeed, camera->minSensitivity()));
			maxExposure = Photometry::exposureFromValue100(Photometry::exposureValue100(camera->aperture(), camera->shutterSpeed(), camera->maxSensitivity()));
		}

		return {
			.exposure = exposure,
			.keyValue = keyValue,
			.minExposure = minExposure,
			.maxExposure = maxExposure,
			.meteringLowShare = lowPercentile / 100.0F,
			.meteringHighShare = highPercentile / 100.0F,
			.autoExposureEnabled = autoExposureEnabled
		};
	}

	float
	ToneMapping::displayExposure (const Scenes::Component::Camera * camera) const noexcept
	{
		const auto terms = this->resolveExposure(camera);

		if ( !terms.autoExposureEnabled )
		{
			return terms.exposure;
		}

		/* The shader's own clamp (keyValue / average luminance, bounded by the sensor range). */
		if ( m_meteredLuminance > 0.0F )
		{
			return terms.exposure * std::clamp(terms.keyValue / m_meteredLuminance, terms.minExposure, terms.maxExposure);
		}

		return terms.exposure * std::sqrt(terms.minExposure * terms.maxExposure);
	}

	float
	ToneMapping::effectiveShutterSpeed (const Scenes::Component::Camera * camera) const noexcept
	{
		if ( camera == nullptr )
		{
			return 0.0F;
		}

		/* Manual exposure, or no measurement yet: the authored speed, which the metering never exceeds. */
		if ( !camera->isAutoExposureEnabled() || m_meteredShutterSpeed <= 0.0F )
		{
			return camera->shutterSpeed();
		}

		return m_meteredShutterSpeed;
	}

	/* ---- Execute ---- */

	const TextureInterface &
	ToneMapping::execute (const CommandBuffer & commandBuffer, const TextureInterface & inputColor, const FrameContext & context) noexcept
	{
		const auto & constants = context.constants;

		const auto frameIndex = this->renderer().currentFrameIndex();

		/* Effective exposure: the ACTIVE CAMERA drives the photographic behaviour when
		 * present (physical camera model), see resolveExposure(). */
		const auto terms = this->resolveExposure(context.camera);
		/* The scene colour holds nits × E_pre: the shader's exposure is the RESIDUAL E_display / E_pre (D3), with
		 * the E_pre THIS frame's writers used, so the displayed exposure stays exact and lag-free whatever E_pre is. */
		const auto preExposure = std::isfinite(context.preExposure) && context.preExposure > 0.0F ? context.preExposure : 1.0F;
		const auto exposure = terms.exposure / preExposure;
		const auto keyValue = terms.keyValue;
		const auto autoExposureEnabled = terms.autoExposureEnabled;
		const auto minExposure = terms.minExposure;
		const auto maxExposure = terms.maxExposure;

		/* Glare intensity for the folded bloom application (see setGlareSource()): the
		 * ACTIVE CAMERA owns it — same per-frame re-read the Bloom composite used to do. */
		float bloomIntensity = 0.0F;

		if ( m_glareSource != nullptr )
		{
			bloomIntensity = context.camera != nullptr ? context.camera->bloomIntensity() : m_glareSource->parameters().intensity;
		}

		if ( autoExposureEnabled && m_histogram.record(commandBuffer, frameIndex, inputColor, 1.0F / preExposure, this->renderer().gpuProfiler()) )
		{
			/* Frame delta from the chain's single source of truth (PushConstants::deltaTime —
			 * effects must NOT measure time themselves; subtracting float seconds-since-start
			 * also quantizes to multiple milliseconds after hours of runtime). The first
			 * execution after (re)creation RESETS the adaptation history in the shader instead
			 * of snapping through a huge delta: the 1x1 ping-pong was never written, and
			 * non-finite garbage would survive any EMA weight. */
			const bool resetHistory = m_firstFrame;
			m_firstFrame = false;

			const float deltaTime = constants.deltaTime;

			/* ---- Adaptation Pass (the histogram + 1x1 previous -> 1x1 adapted) ---- */
			{
				const auto & previousTarget = m_currentAdaptIndex == 0 ? m_adaptTargets[1] : m_adaptTargets[0];

				/* Update the adaptation descriptor set with the current ping-pong target. */
				static_cast< void >(m_adaptPerFrame[frameIndex]->writeCombinedImageSampler(0, previousTarget));

				const AdaptationPushConstants pc{
					.deltaTime = deltaTime,
					.adaptSpeedUp = m_parameters.adaptSpeedUp,
					.adaptSpeedDown = m_parameters.adaptSpeedDown,
					.resetHistory = resetHistory ? 1U : 0U,
					.lowShare = terms.meteringLowShare,
					.highShare = terms.meteringHighShare,
					.texelCount = m_histogram.texelCount(),
					.padding1 = 0.0F
				};

				IndirectPostProcessEffect::recordFullscreenPass(
					commandBuffer,
					m_adaptTargets[m_currentAdaptIndex],
					*m_adaptPipeline,
					*m_adaptPipelineLayout,
					*m_adaptPerFrame[frameIndex],
					&pc,
					sizeof(pc)
				);
			}

			/* ---- Metered-exposure readback (record) ---- */
			if ( frameIndex < m_meteredReadback.size() )
			{
				auto & slot = m_meteredReadback[frameIndex];

				/* Consume the value this slot captured framesInFlight frames ago FIRST (its
				 * fence has passed, the memory is host-coherent): the metered ISO becomes
				 * displayable at that latency, with zero stall. */
				if ( slot.pending && context.camera != nullptr )
				{
					/* One RG32F texel: red = the adapted ln-luminance, green = the rejection flag. */
					std::array< float, 2 > texel{};
					std::memcpy(texel.data(), slot.mappedPtr, sizeof(texel));

					/* The adaptation pass reports in the green channel a frame where it had to refuse something: a texel
					 * that is not a number, or a histogram that does not add up (it held the previous value then).
					 * Counting it here is what keeps that guard from being a silent mask: a non-zero, GROWING count
					 * means the scene colour holds unusable data — on macOS this was the fingerprint of the
					 * video-memory corruption that also showed as green blocks. */
					if ( texel[1] > 0.5F )
					{
						++m_meteredRejectedCount;
					}

					const auto adaptedLogLum = texel[0];

					/* Two readings are no measurement, and change nothing: the value the shader holds until a first
					 * texel is lit, far under the floor, and a non-finite one, which means the READBACK itself was
					 * corrupted (the panel keeps showing the last ISO instead of reverting to "no data"). */
					if ( std::isfinite(adaptedLogLum) && adaptedLogLum >= LuminanceHistogram::MinLogLuminance - 0.1F )
					{
						m_meteredLuminance = std::exp(adaptedLogLum);

						/* Reproduce the shader's clamp CPU-side, then split the effective multiplier
						 * into the SENSITIVITY and the SHUTTER that produce it, in the aperture-
						 * priority order resolveExposure() states: the ISO first, at the authored
						 * shutter; once it sits at its floor, the shutter. The exposure scales
						 * linearly with both (EV100 = log2(N²/t · 100/S)). */
						const auto meteredExposure = std::clamp(keyValue / std::max(m_meteredLuminance, 0.001F), minExposure, maxExposure);
						const auto authoredShutter = context.camera->shutterSpeed();
						const auto exposureAtISO100 = Photometry::exposureFromValue100(Photometry::exposureValue100(context.camera->aperture(), authoredShutter, 100.0F));
						const auto sensitivityAtAuthoredShutter = 100.0F * meteredExposure / std::max(exposureAtISO100, 1.0e-12F);

						if ( sensitivityAtAuthoredShutter >= context.camera->minSensitivity() )
						{
							m_meteredSensitivity = sensitivityAtAuthoredShutter;
							m_meteredShutterSpeed = authoredShutter;
						}
						else
						{
							m_meteredSensitivity = context.camera->minSensitivity();
							m_meteredShutterSpeed = std::max(authoredShutter * sensitivityAtAuthoredShutter / m_meteredSensitivity, Scenes::Component::Camera::FastestShutterSpeed);
						}
					}
				}

				/* Then record this frame's capture: the adaptation target just recorded above
				 * is copied into the slot. The copy sits OUTSIDE any render pass; the barriers
				 * take the image from the shader-read layout its render pass left it in, and
				 * hand it back before the auto-exposure pass below samples it. */
				{
					const auto & adaptImage = m_adaptTargets[m_currentAdaptIndex].image();

					const Vulkan::Sync::ImageMemoryBarrier toTransfer{
						*adaptImage,
						VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
						VK_ACCESS_TRANSFER_READ_BIT,
						VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
						VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
						VK_IMAGE_ASPECT_COLOR_BIT
					};

					commandBuffer.pipelineBarrier(toTransfer, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);

					VkBufferImageCopy region{};
					region.bufferOffset = 0;
					region.bufferRowLength = 0;
					region.bufferImageHeight = 0;
					region.imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1};
					region.imageOffset = {.x=0, .y=0, .z=0};
					region.imageExtent = {.width=1, .height=1, .depth=1};

					vkCmdCopyImageToBuffer(
						commandBuffer.handle(),
						adaptImage->handle(),
						VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
						slot.buffer->handle(),
						1,
						&region
					);

					/* A fence wait alone does NOT make device writes visible to the host: the copy's TRANSFER_WRITE has
					 * to be made available to HOST_READ, or the metered exposure read back later may be a stale value
					 * (the FrameCapture and Recorder readbacks do the same). */
					commandBuffer.pipelineBarrier(
						Vulkan::Sync::BufferMemoryBarrier{*slot.buffer, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT},
						VK_PIPELINE_STAGE_TRANSFER_BIT,
						VK_PIPELINE_STAGE_HOST_BIT
					);

					const Vulkan::Sync::ImageMemoryBarrier toShader{
						*adaptImage,
						VK_ACCESS_TRANSFER_READ_BIT,
						VK_ACCESS_SHADER_READ_BIT,
						VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
						VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
						VK_IMAGE_ASPECT_COLOR_BIT
					};

					commandBuffer.pipelineBarrier(toShader, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

					slot.pending = true;
				}
			}

			/* ---- Auto-Exposure Tone Mapping ---- */
			{
				/* Update descriptor set: binding 0 = HDR input, binding 1 = adapted luminance,
				 * (bloom variant: binding 2 = glare, re-written per-frame to survive a resize). */
				static_cast< void >(m_autoExpDescPerFrame[frameIndex]->writeCombinedImageSampler(0, inputColor));
				static_cast< void >(m_autoExpDescPerFrame[frameIndex]->writeCombinedImageSampler(1, m_adaptTargets[m_currentAdaptIndex]));

				if ( m_glareSource != nullptr )
				{
					static_cast< void >(m_autoExpDescPerFrame[frameIndex]->writeCombinedImageSampler(2, m_glareSource->bloomTexture()));
				}

				const AutoExposurePushConstants pc{
					.exposure = exposure,
					.gamma = m_parameters.gamma,
					.tonemapOperator = static_cast< uint32_t >(m_parameters.tonemapOperator),
					.keyValue = keyValue,
					.minExposure = minExposure,
					.maxExposure = maxExposure,
					.bloomIntensity = bloomIntensity,
					.padding1 = 0.0F
				};

				IndirectPostProcessEffect::recordFullscreenPass(
					commandBuffer,
					m_outputTarget,
					*m_autoExposurePipeline,
					*m_autoExpPipelineLayout,
					*m_autoExpDescPerFrame[frameIndex],
					&pc,
					sizeof(pc)
				);
			}

			/* Flip ping-pong for the next frame. */
			m_currentAdaptIndex = 1 - m_currentAdaptIndex;
		}
		else
		{
			/* ---- Standard Tone Mapping (fixed exposure) ---- */

			/* No metering in manual mode: report nothing rather than a stale value. */
			m_meteredSensitivity = 0.0F;
			m_meteredShutterSpeed = 0.0F;
			m_meteredLuminance = 0.0F;

			/* Tonemap-pass descriptor: binding 0 = HDR input, (bloom variant: binding 1 = glare). */
			static_cast< void >(m_tonemapDescPerFrame[frameIndex]->writeCombinedImageSampler(0, inputColor));

			if ( m_glareSource != nullptr )
			{
				static_cast< void >(m_tonemapDescPerFrame[frameIndex]->writeCombinedImageSampler(1, m_glareSource->bloomTexture()));
			}

			const ToneMappingPushConstants pc{
				.exposure = exposure,
				.gamma = m_parameters.gamma,
				.tonemapOperator = static_cast< uint32_t >(m_parameters.tonemapOperator),
				.bloomIntensity = bloomIntensity
			};

			IndirectPostProcessEffect::recordFullscreenPass(
				commandBuffer,
				m_outputTarget,
				*m_pipeline,
				*m_tonemapPipelineLayout,
				*m_tonemapDescPerFrame[frameIndex],
				&pc,
				sizeof(pc)
			);
		}

		return m_outputTarget;
	}
}
