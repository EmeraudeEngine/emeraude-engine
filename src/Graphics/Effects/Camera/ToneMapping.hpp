/*
 * src/Graphics/Effects/Camera/ToneMapping.hpp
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
#include <array>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

/* Local inclusions for inheritances. */
#include "Graphics/IndirectPostProcessEffect.hpp"

/* Local inclusions for usages. */
#include "Graphics/EffectSlot.hpp"
#include "Graphics/Effects/Camera/LuminanceHistogram.hpp"
#include "Graphics/IntermediateRenderTarget.hpp"
#include "Graphics/Photometry.hpp"
#include "Vulkan/Buffer.hpp"
#include "Vulkan/DescriptorSet.hpp"

/* Forward declarations. */
namespace EmEn::Graphics
{
	class Renderer;
}

namespace EmEn::Scenes::Component
{
	class Camera;
}

namespace EmEn::Vulkan
{
	class DescriptorSetLayout;
	class GraphicsPipeline;
	class PipelineLayout;
}

namespace EmEn::Graphics::Effects::Camera
{
	class VeilingGlare;

	/**
	 * @brief Tone mapping post-processing effect that converts HDR to LDR.
	 * @note Supports multiple tone mapping operators: ACES Filmic, Reinhard, and Uncharted 2.
	 * Includes optional auto-exposure (eye adaptation) via luminance measurement and
	 * temporal exponential moving average.
	 * @extends EmEn::Graphics::IndirectPostProcessEffect This is a multi-pass post-process effect.
	 */
	class EMEN_API ToneMapping final : public IndirectPostProcessEffect
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ToneMappingEffect"};

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::slot()
			 * @note Camera slot: the sensor response, HDR to display-referred — it closes the chain. */
			[[nodiscard]]
			EffectSlot
			slot () const noexcept override
			{
				return EffectSlot::ToneMapping;
			}

			/** @copydoc EmEn::Graphics::PostProcessEffect::label() */
			[[nodiscard]]
			const char *
			label () const noexcept override
			{
				return ClassId;
			}

			/**
			 * @brief Available tone mapping operators.
			 */
			enum class EMEN_API Operator : std::uint8_t
			{
				ACESFilmic = 0,
				Reinhard = 1,
				Uncharted2 = 2
			};

			/**
			 * @brief User-facing tone mapping parameters.
			 */
			struct EMEN_API Parameters
			{
				Operator tonemapOperator{Operator::ACESFilmic};
				float exposure{1.0F};
				float gamma{2.2F};
				/* NOTE: Defaults calibrated for sRGB-correct textures (lower linear values
				 * need a higher exposure target) — the values validated in the demo benches.
				 * These are the values used by the camera-materialized instance (enableHDR()). */
				/* MIDDLE GREY. The auto-exposure maps the scene's log-average luminance onto this
				 * value (`autoExposure = keyValue / avgLuminance`), so it IS the photographic key.
				 * It keys on `Photometry::MeteredMiddleGrey` (K=12.5 / (1.2 · 100) ≈ 0.104) — the
				 * value the MANUAL APEX triad lands a correctly metered scene on — so the auto and
				 * manual paths agree and the ISO bounds keep their meaning. History: 0.5 placed the
				 * average ~1.5 stops hot (washed out once photometric); the next value, Reinhard's
				 * 0.18, is a DISPLAY-side grey-card convention, NOT what a K=12.5 reflected-light
				 * meter produces through this engine's own exposure function — it kept the auto
				 * mode 0.79 EV hotter than the same scene shot manually. */
				float keyValue{Photometry::MeteredMiddleGrey};
				float adaptSpeedUp{1.5F};
				float adaptSpeedDown{2.0F};
				/* PHOTOMETRIC RANGE. These clamp the auto-exposure multiplier that maps scene
				 * luminance to the display range, so they must span the physical range of the
				 * content: a sunlit white surface is ~30000 nits and needs ~1e-5, while a moonlit
				 * interior is a fraction of a nit and needs to be lifted. The previous 0.1 floor
				 * was calibrated for arbitrary light units, and it made every photometric scene
				 * saturate against it — the metering asked for 0.001 and got 0.1, i.e. 100x too
				 * bright, with 44% of the frame blown to white. */
				float minExposure{1.0e-5F};
				float maxExposure{100.0F};
				/* The metering reads the lit texels between these two percentiles of their luminance, without a camera
				 * (Scenes::Component::Camera::setMeteringPercentiles() otherwise). */
				float meteringLowPercentile{Photometry::MeteringLowPercentile};
				float meteringHighPercentile{Photometry::MeteringHighPercentile};
				bool autoExposureEnabled{true};
			};

			/**
			 * @brief Push constants sent to the tone mapping shader (no auto-exposure).
			 */
			struct EMEN_API ToneMappingPushConstants
			{
				float exposure;
				float gamma;
				uint32_t tonemapOperator;
				float bloomIntensity;
			};

			/**
			 * @brief Constructs a tone mapping effect.
			 * @param renderer A reference to the graphics renderer.
			 */
			explicit
			ToneMapping (Renderer & renderer) noexcept
				: IndirectPostProcessEffect{renderer}
			{

			}

			/**
			 * @brief Constructs a tone mapping effect.
			 * @param renderer A reference to the graphics renderer.
			 * @param parameters The initial parameters.
			 */
			ToneMapping (Renderer & renderer, const Parameters & parameters) noexcept
				: IndirectPostProcessEffect{renderer},
				m_parameters{parameters}
			{

			}

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::create() */
			[[nodiscard]]
			bool create (uint32_t width, uint32_t height) noexcept override;

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::destroy() */
			void destroy () noexcept override;

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::execute() */
			[[nodiscard]]
			const Vulkan::TextureInterface & execute (const Vulkan::CommandBuffer & commandBuffer, const Vulkan::TextureInterface & inputColor, const FrameContext & context) noexcept override;

			/**
			 * @brief Returns whether this effect needs a high dynamic range input. It does, by
			 * definition: converting linear HDR radiance into a display-referred image IS what
			 * this effect is for.
			 * @note This MUST be declared. The scene render target's colour format is chosen from
			 * the stack's aggregate requirement (`Renderer::recreateSceneTarget()` via
			 * `PostProcessor::cachedRequiresHDR()`), and the requirement is re-evaluated whenever
			 * the camera materializes or retires an effect. While this returned the inherited
			 * `false`, the HDR buffer was only held up by whichever OTHER effect happened to be
			 * enabled (bloom, motion blur, TAA, SSR...). Turning the last of them off dropped the
			 * scene target to the 8-bit swap-chain format underneath a still-active tone mapper,
			 * so photometric radiance of a few thousand nits clamped to 1.0 everywhere — a
			 * uniformly grey/white frame, which is exactly the failure the on-demand chain in
			 * `Renderer::render()` was written to prevent.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			requiresHDR () const noexcept override
			{
				return true;
			}

			/**
			 * @brief Sets the tone mapping parameters.
			 * @param parameters The new parameters.
			 */
			void
			setParameters (const Parameters & parameters) noexcept
			{
				m_parameters = parameters;
			}

			/**
			 * @brief Wires a VeilingGlare effect whose glare this tone mapping applies itself.
			 * @note MUST be set BEFORE create(): the pipeline variant (extra bloom sampler,
			 * additive term before exposure) is baked at creation. The stack's
			 * syncCameraEffects() pairs the camera VeilingGlare and ToneMapping this way and
			 * rebuilds the tone mapping whenever the bloom (de)materializes — this is what
			 * removed the bloom's own full-resolution composite pass.
			 * @param bloom A shared pointer to the bloom effect, or nullptr.
			 */
			void
			setGlareSource (std::shared_ptr< VeilingGlare > bloom) noexcept
			{
				m_glareSource = std::move(bloom);
			}

			/**
			 * @brief Returns the current tone mapping parameters.
			 * @return const Parameters &
			 */
			[[nodiscard]]
			const Parameters &
			parameters () const noexcept
			{
				return m_parameters;
			}

			/**
			 * @brief Returns the sensitivity (ISO) the auto-exposure metering landed on.
			 * @note Read back from the GPU adaptation history with `framesInFlight` frames of
			 * latency (one tiny host-visible slot per frame in flight, zero stall — the slot is
			 * only read once its fence has passed). 0 until a measurement completed, and reset
			 * when the auto-exposure is off (there is no metering to report then).
			 * @warning RENDER THREAD contract: written by execute(), intended for the overlay
			 * panel which draws inside the same frame scope.
			 * @return float
			 */
			[[nodiscard]]
			float
			meteredSensitivity () const noexcept
			{
				return m_meteredSensitivity;
			}

			/**
			 * @brief Returns the exposure multiplier this tone mapper applies to the scene luminance for @a camera: what
			 * turns a nit into a display value (a correctly exposed middle grey lands near 0.1).
			 * @note Manual exposure: the APEX triad, exact. Auto exposure: the metered multiplier, from the readback
			 * (`framesInFlight` frames of latency, clamped to the sensor range like the shader does); before the first
			 * measurement, the middle of that range. The TAA weights its blend with it (Karis' `1/(1+L)` expects a
			 * DISPLAY luminance: fed nits it becomes a harmonic mean of the samples).
			 * @warning RENDER THREAD, same contract as meteredSensitivity().
			 * @param camera The active camera, or null (the effect's own parameters then).
			 * @return float
			 */
			[[nodiscard]]
			float displayExposure (const Scenes::Component::Camera * camera) const noexcept;

			/**
			 * @brief Returns the shutter speed the auto-exposure landed on, in seconds, 0 until a measurement completed.
			 * @note Aperture priority (resolveExposure()): equal to the camera's authored speed while the ISO has room,
			 * shorter once the ISO sits at its floor. Same latency and RENDER THREAD contract as meteredSensitivity().
			 * @return float
			 */
			[[nodiscard]]
			float
			meteredShutterSpeed () const noexcept
			{
				return m_meteredShutterSpeed;
			}

			/**
			 * @brief Returns the exposure time the frame is taken with, in seconds: what the motion blur must use.
			 * @note The metered speed under auto-exposure once a measurement exists, the camera's authored speed
			 * otherwise (manual exposure, first frames). 0 without a camera.
			 * @warning RENDER THREAD, same contract as meteredSensitivity().
			 * @param camera The active camera, or null.
			 * @return float
			 */
			[[nodiscard]]
			float effectiveShutterSpeed (const Scenes::Component::Camera * camera) const noexcept;

			/**
			 * @brief Returns whether this tone mapper METERS the frame for @a camera: auto exposure with its histogram.
			 * @note The same condition as the branch of execute() that records the histogram, so the console's
			 * "Metering: auto" can never disagree with what runs. Manual exposure (the APEX triad) meters nothing.
			 * @warning RENDER THREAD, same contract as meteredSensitivity().
			 * @param camera The active camera, or null (the effect's own parameters then).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			meteringActive (const Scenes::Component::Camera * camera) const noexcept
			{
				return this->resolveExposure(camera).autoExposureEnabled && m_histogram.isCreated();
			}

			/**
			 * @brief Returns the metered scene average luminance, in nits (cd/m²).
			 * @note The average of the logarithm, over the whole picture at its own resolution, of the texels between the two
			 * metering percentiles of the camera; the black ones are not counted (LuminanceHistogram). A picture wholly black
			 * keeps the last measurement.
			 * @note Same readback and thread contract as meteredSensitivity(); 0 until valid.
			 * @return float
			 */
			[[nodiscard]]
			float
			meteredLuminance () const noexcept
			{
				return m_meteredLuminance;
			}

			/**
			 * @brief Returns how many metered frames held something the metering had to refuse.
			 * @note Either texels whose colour is not a number, left out of the histogram, or a whole histogram that does not
			 * add up to the texels read: the adaptation pass then holds the previous value instead of feeding it to the moving
			 * average. That filter is infinite-impulse: a single non-finite sample used to poison it permanently and pin the
			 * auto-exposure against the ISO ceiling (frame blown white until the effect was recreated).
			 * @note A count that keeps GROWING is a diagnostic, not a cosmetic detail: the scene colour holds unusable data
			 * every frame. On macOS that was the fingerprint of the video-memory corruption that also manifested as green
			 * blocks; this counter is the cheapest detector for it short of a GPU capture. Same readback latency and RENDER
			 * THREAD contract as meteredSensitivity(). Reset on (re)creation.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			meteredRejectedCount () const noexcept
			{
				return m_meteredRejectedCount;
			}

		private:

			/**
			 * @brief The exposure terms of a frame, as execute() hands them to the shader.
			 */
			struct ExposureTerms
			{
				float exposure{1.0F};
				float keyValue{0.0F};
				float minExposure{0.0F};
				float maxExposure{0.0F};
				/* The lit texels metered, between these two shares in [0, 1]. */
				float meteringLowShare{0.0F};
				float meteringHighShare{1.0F};
				bool autoExposureEnabled{false};
			};

			/**
			 * @brief Resolves the exposure terms from the active camera (physical camera model) or the parameters.
			 * @param camera The active camera, or null.
			 * @return ExposureTerms
			 */
			[[nodiscard]]
			ExposureTerms resolveExposure (const Scenes::Component::Camera * camera) const noexcept;

			/** @brief One host-visible readback slot per frame in flight (metered exposure). */
			struct MeteredReadbackSlot
			{
				std::unique_ptr< Vulkan::Buffer > buffer;
				const uint8_t * mappedPtr{nullptr};
				bool pending{false};
			};

			/**
			 * @brief Creates all graphics pipelines.
			 * @return bool
			 */
			[[nodiscard]]
			bool createPipelines () noexcept;

			/**
			 * @brief Returns the input layout of the adaptation pass: the previous adapted value, then the histogram.
			 * @return std::shared_ptr< Vulkan::DescriptorSetLayout > Null when it cannot be created.
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::DescriptorSetLayout > adaptationInputLayout () noexcept;

			/**
			 * @brief Creates all descriptor sets.
			 * @return bool
			 */
			[[nodiscard]]
			bool createDescriptorSets () noexcept;

			Parameters m_parameters;
			/* Standard tone mapping output (LDR). */
			IntermediateRenderTarget m_outputTarget;
			/* Standard tone mapping pipeline (no auto-exposure). */
			std::shared_ptr< Vulkan::GraphicsPipeline > m_pipeline;
			/* Auto-exposure: the luminance of the whole picture, filed by a compute pass. */
			LuminanceHistogram m_histogram;
			/* Auto-exposure: adaptation ping-pong (two 1x1 R32G32_SFLOAT targets: a half float froze the EMA). */
			std::array< IntermediateRenderTarget, 2 > m_adaptTargets;
			uint32_t m_currentAdaptIndex{0};
			/* Auto-exposure: pipelines. */
			std::shared_ptr< Vulkan::GraphicsPipeline > m_adaptPipeline;
			std::shared_ptr< Vulkan::GraphicsPipeline > m_autoExposurePipeline;
			/* Auto-exposure: pipeline layouts. */
			std::shared_ptr< Vulkan::PipelineLayout > m_adaptPipelineLayout;
			std::shared_ptr< Vulkan::PipelineLayout > m_autoExpPipelineLayout;
			/* Auto-exposure: per-frame descriptor sets, updated each frame to handle external input and ping-pong. */
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_adaptPerFrame;
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_autoExpDescPerFrame;
			/* Metered-exposure readback ring (auto-ISO display): slot N is written by the GPU
			 * during frame N and read back when slot N comes around again — framesInFlight
			 * frames of latency, zero stall. Persistently mapped. RENDER THREAD ONLY. */
			std::vector< MeteredReadbackSlot > m_meteredReadback;
			float m_meteredSensitivity{0.0F};
			/* The shutter speed the aperture-priority metering landed on, in seconds; 0 = no measurement. */
			float m_meteredShutterSpeed{0.0F};
			float m_meteredLuminance{0.0F};
			/* Number of metered frames where something had to be refused — a growing value means the
			 * scene colour holds unusable data (see meteredRejectedCount()). */
			uint32_t m_meteredRejectedCount{0};
			/* Auto-exposure: true until the first adaptation pass ran — drives the shader-side
			 * history reset (the frame delta itself comes from PushConstants::deltaTime). */
			bool m_firstFrame{true};
			/* Optional bloom whose glare THIS pass applies (additive term before exposure),
			 * sparing the bloom's own full-res composite. Set before create() — the pipeline
			 * variant is baked at creation (extra sampler binding). */
			std::shared_ptr< VeilingGlare > m_glareSource;
			/* Tonemap-pass descriptor sets (single input, or dual with the bloom variant). */
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_tonemapDescPerFrame;
			/* Tonemap-pass pipeline layout (single or dual input, 16-byte push constants). */
			std::shared_ptr< Vulkan::PipelineLayout > m_tonemapPipelineLayout;
	};
}
