/*
 * src/Graphics/IndirectPostProcessEffect.hpp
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
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "PostProcessEffect.hpp"

/* Local inclusions for usages. */
#include "EffectSlot.hpp"

/* Local inclusions for usages. */
#include "Math/Vector.hpp"
#include "PostProcessor.hpp"
#include "SeaImmersion.hpp"
#include "SmokeShadow.hpp"
#include "StaticVector.hpp"
#include "Vulkan/DescriptorSet.hpp"

namespace EmEn
{
	namespace Vulkan
	{
		class CommandBuffer;
		class DescriptorSetLayout;
		class Framebuffer;
		class GraphicsPipeline;
		class PipelineLayout;
		class RenderPass;
		class ShaderModule;
		class TextureInterface;
		class UniformBufferObject;
	}

	namespace Scenes
	{
		class AtmosphericMedium;
		class MediumVolumeSet;
		class LightSet;
		class SeaLevelInterface;

		namespace Component
		{
			class Camera;
		}
	}

	namespace Graphics
	{
		struct AirDescription;
		struct AirFrame;
		class FrameView;
		class IntermediateRenderTarget;
		struct RayTracingFrame;
		class Renderer;
		class SkyAtmosphere;
		struct SkyStarField;
	}
}

namespace EmEn::Graphics
{
	/**
	 * @brief Abstract interface for multi-pass post-processing effects.
	 * @note Each effect manages its own intermediate render targets, render passes, and pipelines.
	 * Effects receive an input texture and produce an output texture, forming a chain.
	 * Provides shared infrastructure for fullscreen pass rendering (pipeline creation,
	 * pass recording, vertex shader, descriptor set layouts) to eliminate duplication.
	 * @extends EmEn::Graphics::PostProcessEffect This is a post-process effect.
	 */
	class PostProcessStack;

	class EMEN_API IndirectPostProcessEffect : public PostProcessEffect
	{
		public:

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			IndirectPostProcessEffect (const IndirectPostProcessEffect & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			IndirectPostProcessEffect (IndirectPostProcessEffect && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return IndirectPostProcessEffect &
			 */
			IndirectPostProcessEffect & operator= (const IndirectPostProcessEffect & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return IndirectPostProcessEffect &
			 */
			IndirectPostProcessEffect & operator= (IndirectPostProcessEffect && copy) noexcept = delete;

			/**
			 * @brief Destructs the indirect post-process effect.
			 */
			~IndirectPostProcessEffect () override = default;

			/**
			 * @brief Returns whether this effect requires a depth buffer input.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requiresDepth () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether this effect requires HDR input data.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requiresHDR () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether this effect requires a normals buffer input.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requiresNormals () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether this effect requires a material properties buffer input.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requiresMaterialProperties () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether this effect requires an albedo buffer input.
			 * @note Requiring albedo implies normals AND material properties: the shader generator
			 * infers the MRT layout from the color attachment count with a fixed order
			 * (color, normals, material properties, albedo).
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requiresAlbedo () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether this effect requires a velocity buffer input.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requiresVelocity () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether this effect lays the air of the scene over the picture, and then needs the light of the blended sprites
			 * apart from the surface behind them (FrameContext::spriteLight).
			 * @note The scene target then carries one more attachment, and the whole G-buffer chain before it (fixed MRT order).
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requiresSpriteLight () const noexcept
			{
				return false;
			}

			/**
			 * @brief Tells the air this effect lays over the surfaces on a frame, for the sprites to take the same (AirGrid) [RENDER THREAD].
			 * @note Asked to the enabled effects which answer requiresSpriteLight(), before the scene is drawn. One which lays none on this frame
			 * leaves the description as it is.
			 * @param frame A reference to what the frame offers.
			 * @param air A reference to the description to complete.
			 */
			virtual
			void
			describeAir ([[maybe_unused]] const AirFrame & frame, [[maybe_unused]] AirDescription & air) const noexcept
			{

			}

			/**
			 * @brief Returns whether this effect requires the sub-pixel projection jitter (temporal anti-aliasing).
			 * @note When any effect in the active stack returns true, the Renderer advances a Halton (2,3)
			 * jitter sequence once per rendered frame and applies it to the main view projection
			 * (ViewMatricesInterface::setProjectionJitter()). Implies requiresVelocity() in practice —
			 * a temporal effect without motion vectors would smear.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requiresJitter () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether this effect requires ray tracing (TLAS) to function.
			 * @note Effects returning true are skipped when RT is not available on the device.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requiresRayTracing () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether this effect requires the scene light set to function.
			 * @note Effects returning true are skipped when no main directional light is available.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requiresLightSet () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether this effect draws shadows of the main directional light, hence nothing once that light's shadows were
			 * switched off (Scenes::Component::AbstractLightEmitter::enableShadowCasting()).
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			drawsMainLightShadows () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether this effect draws the scene's volumetric clouds, hence needs some.
			 * @note Effects returning true are skipped — and never MATERIALIZED — while the scene holds no
			 * Component::CloudVolume: the same gate as requiresLightSet(), applied by both the executor
			 * and PostProcessStack::canOccupantRun(), which must agree.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			requiresMediumVolumes () const noexcept
			{
				return false;
			}

			/**
			 * @brief Creates GPU resources for this effect.
			 * @param width The framebuffer width.
			 * @param height The framebuffer height.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool create (uint32_t width, uint32_t height) noexcept = 0;

			/**
			 * @brief Destroys GPU resources for this effect.
			 */
			virtual void destroy () noexcept = 0;

			/**
			 * @brief Recreates GPU resources after a resize.
			 * @note Default implementation calls destroy() then create(). Override only if
			 * the effect needs partial recreation (e.g., keeping adaptation state).
			 * @param width The new framebuffer width.
			 * @param height The new framebuffer height.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool resize (uint32_t width, uint32_t height) noexcept;

			/**
			 * @brief Returns whether this effect must execute AFTER the tone mapping (HDR resolve).
			 * @note Phase contract for the chain ordering: LDR effects (antialiasing, sharpening)
			 * operate on display-referred values and misbehave on linear HDR input (posterization,
			 * halo streaks). The camera-driven photographic effects (DepthOfField, ToneMapping)
			 * are inserted BEFORE the first effect returning true. Default: false (scene/HDR effect).
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			runsAfterToneMapping () const noexcept
			{
				return this->slot() == EffectSlot::PostToneMapping;
			}

			/**
			 * @brief Returns the CONCEPT this effect implements, hence its place in the chain.
			 * @note ⚠️ PURE VIRTUAL on purpose: an effect that does not state where it belongs
			 * has no defensible place in a chain whose order is a correctness property (an
			 * ambient occlusion applied before the indirect diffuse occludes the wrong term, a
			 * reflection sampled before it reflects an unlit world). An application effect the
			 * engine has no concept for answers EffectSlot::Custom.
			 * @return EffectSlot
			 */
			[[nodiscard]]
			virtual EffectSlot slot () const noexcept = 0;

			/** @copydoc EmEn::Graphics::PostProcessEffect::enable() */
			void enable (bool state) noexcept override;

			/**
			 * @brief Returns whether this effect holds the GPU resources it needs to record.
			 * @note ⚠️ AN EFFECT THAT IS NOT CREATED MUST NEVER BE RECORDED. Its render targets,
			 * pipelines and per-frame descriptor sets are empty containers, and the recording code
			 * indexes them without checking — RTGI's `m_tracePerFrame[frameIndex]` on an EMPTY
			 * vector is an out-of-bounds read, not a null dereference a test would have caught, and
			 * it segfaults on the first rendered frame. It happened twice for two different reasons:
			 * a stack installed without `createAll()` (a demo wiring mistake), and a `resize()`
			 * whose `create()` half failed after the `destroy()` half had already run.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isCreated () const noexcept
			{
				return m_created;
			}

			/**
			 * @brief Records whether the last create/resize attempt succeeded.
			 * @warning ⚠️ INTERNAL — PostProcessStack is the only caller, because it is the only
			 * object that drives the whole lifecycle (createAll, resizeAll, destroyAll, and the
			 * photographic effects it materializes itself).
			 * @param state The new state.
			 */
			void
			setCreatedFlag (bool state) noexcept
			{
				m_created = state;
			}

			/**
			 * @brief Returns whether a creation attempt has already FAILED on this effect.
			 * @note ⚠️ This is a LATCH, and it exists because the lazy residency turned creation
			 * into a per-frame decision. PostProcessStack::syncSlotSelection() materializes the
			 * occupant it selects on the render thread; without this latch an effect whose
			 * create() fails would be retried on EVERY frame — an allocation storm and one trace
			 * line per frame, for something that will not start working on its own.
			 * @note It also feeds the sibling fallback: an effect that cannot be created is an
			 * effect that cannot run, so the slot moves on to its alternative (a failing RTGI
			 * hands the indirect diffuse to SSGI) instead of going dark.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasCreationFailed () const noexcept
			{
				return m_creationFailed;
			}

			/** @brief Whether an effect which holds its resources can draw (updateReadiness()). */
			enum class Readiness : uint8_t
			{
				Ready,
				/** @brief A job of the thread pool still builds what it draws with. */
				Preparing,
				/** @brief That job failed: the effect will never draw. */
				Failed
			};

			/**
			 * @brief Asks the effect whether what it builds in the background is there [RENDER THREAD].
			 * @note An effect a scene may need in the middle of the action builds its pipelines on the thread pool, and create() returns
			 * before they exist: compiled in the frame, those of the volumetric media froze it for 0.6 to 1 s with empty shader caches
			 * (2026-12-26). Asked ONCE per frame by PostProcessStack::syncSlotSelection(), so the whole frame agrees on the answer
			 * (isReady()).
			 * @return Readiness Ready by default: create() built everything.
			 */
			[[nodiscard]]
			virtual
			Readiness
			updateReadiness () noexcept
			{
				return Readiness::Ready;
			}

			/**
			 * @brief Returns whether this effect can be recorded in this frame: it holds its resources, and what it builds in the background
			 * is there.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isReady () const noexcept
			{
				return m_created && m_ready.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Records the answer of updateReadiness() for the frame.
			 * @warning ⚠️ INTERNAL — PostProcessStack only, like setCreatedFlag().
			 * @param state The new state.
			 */
			void
			setReadyFlag (bool state) noexcept
			{
				m_ready.store(state, std::memory_order_relaxed);
			}

			/**
			 * @brief Latches the fact that a creation attempt failed.
			 * @warning ⚠️ INTERNAL — PostProcessStack only, like setCreatedFlag().
			 * @note Cleared by clearCreationFailure() alone: a resize must give a failed effect a
			 * fresh chance, since the failure may have been about the size it was asked for.
			 */
			void
			setCreationFailedFlag () noexcept
			{
				m_creationFailed = true;
			}

			/**
			 * @brief Clears the creation-failure latch.
			 * @warning ⚠️ INTERNAL — PostProcessStack only.
			 */
			void
			clearCreationFailure () noexcept
			{
				m_creationFailed = false;
			}

			/**
			 * @brief Called by PostProcessStack when the effect enters or leaves a stack.
			 * @warning ⚠️ INTERNAL — the stack is the only caller. A RAW pointer, cleared by the
			 * stack on removal and in its destructor while it still holds the effect alive: an
			 * effect may outlive its stack (a demo keeps shared_ptr copies to toggle it), so it
			 * must never be left pointing at a dead one.
			 * @param stack A pointer to the owning stack, nullptr on removal.
			 */
			void setOwnerStack (PostProcessStack * stack) noexcept;

			/**
			 * @brief Per-frame context shared by the whole effect chain.
			 * @note Groups the G-buffer inputs, the scene lighting, the ACTIVE CAMERA (single
			 * source of truth for the photographic options — physical camera model) and the
			 * frame push constants. Texture/scene pointers may be null when unavailable.
			 */
			struct EMEN_API FrameContext
			{
				const Vulkan::TextureInterface * depth{nullptr};
				const Vulkan::TextureInterface * normals{nullptr};
				const Vulkan::TextureInterface * materialProperties{nullptr};
				const Vulkan::TextureInterface * albedo{nullptr};
				const Vulkan::TextureInterface * velocity{nullptr};
				/* The REACTIVE MASK (R8G8, 0-1). Red: how far a temporal pass must distrust its history at a pixel — an
				 * emissive overlay whose light the velocity cannot explain (a beam re-striking its arc). nullptr
				 * without a velocity buffer: the two live together. Green: how much of the pixel is covered by blended
				 * sprites (a smoke), which the G-buffer does not hold: it describes the surface behind them. */
				const Vulkan::TextureInterface * reactive{nullptr};
				/* The LIGHT OF THE BLENDED SPRITES alone (a smoke, a flame, a spark, a beam), at the scale of the chain's colour:
				 * what the pixel holds of them, the air in front of each one already laid on it (AirGrid). The pass which lays
				 * the air over the surface behind takes it out first, with the green of the reactive mask: they would be laid
				 * the air of the surface on top of their own. Null when the frame keeps none, or when nothing laid that
				 * air: every sprite then takes the air of the surface behind it. */
				const Vulkan::TextureInterface * spriteLight{nullptr};
				/* The same image, whether or not an air was laid on it: for the pass which only takes the sprites OUT of the picture
				 * (the screen-space reflections, a smoke their rays read). Null when the frame keeps none. */
				const Vulkan::TextureInterface * spritesInPicture{nullptr};
				const Scenes::LightSet * lightSet{nullptr};
				const Scenes::Component::Camera * camera{nullptr};
				/* Luminance of the scene background, in nits (cd/m²), or 0 when the scene has no
				 * background. THE SKY IS A LIGHT SOURCE: the ray-traced GI turns an escaping ray
				 * into this radiance, which is what fills shadows in daylight (bounces alone
				 * light a scene like the Moon). The cubemap itself needs no plumbing — the
				 * BindlessTextureManager keeps the active scene's environment cubemap in a
				 * reserved slot — so this scalar also acts as the "there is a sky" flag, since
				 * that slot falls back to the engine default cubemap. */
				float skyLuminance{0.0F};
				/* The celestial body declared IN the environment texture (the sun of a photo sky): direction toward it,
				 * cone half-angle in radians (w = 0: none). Its light reaches the scene through the analytic directional
				 * light, WITH shadows: a traced sky lookup must not read it a second time (StarMaskGLSL.hpp). */
				std::array< float, 4 > skyStarMask{0.0F, 0.0F, 0.0F, 0.0F};
				/* The ambient illuminance the SHADING uses, in lux — Scene::effectiveAmbientIlluminance().
				 * ⚠️ NOT LightSet::ambientLightIntensity(): when the sky drives the ambient the
				 * raster reads the irradiance cubemap and pushes a ZERO scalar, while the LightSet
				 * keeps the manifest value (17 000 lx for a daylight sky). An effect that shades its
				 * own hit points (RTR) must add what the raster adds, or the reflected world
				 * carries an ambient the world it reflects never received.
				 * Filled from the frame's view (FrameView::ambientIlluminance()): the value the raster of this frame reads in
				 * the view block, never the scene's or the light set's live value (the logic thread writes those). */
				float ambientIlluminance{0.0F};
				/* The scene's participating medium — the ONE atmosphere every volumetric consumer
				 * integrates. A POINTER, not a value: this header forward-declares its Scenes
				 * neighbours and includes no Scenes header, and a value would drag one in through
				 * the whole post-process chain.
				 * ⚠️ Null is the "this scene declares no medium" flag, exactly the role skyLuminance
				 * plays for the sky — and it is also what every existing scene gets, since the Scene
				 * default is a vacuum. An effect must behave as it did before when it reads null.
				 * ⚠️ The medium had no owner before Aug 2026: it lived inside AtmosphericFog's
				 * private Parameters while AtmosphericFog was used by ONE demo and VolumetricLight by
				 * EIGHT, so nothing could share it. */
				const Scenes::AtmosphericMedium * medium{nullptr};
				/* The scene's volumetric clouds, or null when it holds none — the same "null means
				 * absent" contract as the medium. Walked under its own mutex (Scenes::MediumVolumeSet). */
				const Scenes::MediumVolumeSet * clouds{nullptr};
				/* The scene's sea WHEN IT DECLARES ITS WATER (Scenes::SeaLevelInterface::waterMedium() is then not null),
				 * or null — no sea, or a sea without declared water: the same "null means absent" contract. What the
				 * underwater view reads: the level, the water. Where the frame's view stands against it is seaImmersion,
				 * below: an effect never works that out from the sea itself. */
				const Scenes::SeaLevelInterface * sea{nullptr};
				/* The physical sky's atmosphere whose frame THIS frame submitted (Renderer::frameSkyAtmosphere()): its
				 * aerial perspective volume is recorded and in SHADER_READ_ONLY_OPTIMAL. Null otherwise — no physical
				 * sky, or its submission failed —, the same "null means absent" contract. Kept alive by the renderer
				 * for the frame. */
				const SkyAtmosphere * atmosphere{nullptr};
				/* The star field THIS frame recorded with that atmosphere (Renderer::frameStarField()): the sky's catalogue
				 * and the clock's equatorial frame. Null without one — no submitted sky, no catalogue, no celestial clock. */
				const SkyStarField * stars{nullptr};
				/* What THIS frame traces (Renderer::frameRayTracing()): the descriptor set it wrote for the acceleration
				 * structure it built — the traced passes' set 0 — and its light count. Null when the frame does not
				 * trace (a session without ray tracing, a scene with no structure yet, no ray-traced geometry): the
				 * same "null means absent" contract.
				 * ⚠️ An effect whose requiresRayTracing() is true is recorded ONLY when this is set — the executor's
				 * gate, PostProcessStack::canOccupantRun() — so it dereferences it without a test. */
				const RayTracingFrame * rayTracing{nullptr};
				/* The VIEW of this frame (Graphics/FrameView.hpp): the main target's view, infinity view, projections and
				 * position at the render state the scene latched — the matrices that rasterized the depth above — and that
				 * state's index, for what the logic thread publishes per state beside the view (a light's block, a cloud).
				 * NEVER null in the chain: it runs only for the frame of a scene, and the renderer hands its view to
				 * PostProcessor::executeIndirectPostProcessEffects() by reference — an effect dereferences it without a test.
				 * ⚠️ THE way an effect reads the camera on the CPU side: never a render target of the renderer with a state
				 * index of its own (scenes doc 12 § View Matrix State Index — Critical Trap). */
				const FrameView * frameView{nullptr};
				/* The frame's VIEW RECONSTRUCTION (Effects/Shared/ViewReconstructionGLSL.hpp): the projection, its inverse
				 * and the camera-relative inverse view-projection of the read state, in this frame's buffer. THE way an
				 * effect turns a depth into a position (owner decision 2026-10-25: never a scalar linearisation; the
				 * clip planes the chain used were frozen at 0.1 / 1000). Null only if its creation failed. */
				const Vulkan::UniformBufferObject * view{nullptr};
				/* Sub-pixel projection jitter of the frame being rendered, in NDC units. Zero when
				 * no effect requires jitter. Needed by the TAA resolve to sample the source at pixel
				 * centers; no history counterpart is exposed because nothing in the chain has to
				 * undo a previous-frame offset (the jitter never travels through a matrix). */
				Base::Math::Vector< 2, float > projectionJitter;
				/* The RESIDUAL exposure: what the tone mapper multiplies a CHAIN value by (ToneMapping::displayExposure()
				 * / preExposure), chain value -> display value, or 0 when the chain has no tone mapper. An effect that
				 * weights by luminance BEFORE the tone mapping (the TAA's Karis weights) needs a DISPLAY luminance: fed
				 * chain values, `1 / (1 + L)` is `1 / L`.
				 * ⚠️ A chain value is nits × preExposure. A radiance built from NITS (a CPU constant: a light's
				 * illuminance, a sky luminance) reaches the display through residualExposure × preExposure, the
				 * absolute exposure — never through this alone. Named displayExposure until scene-colour
				 * pre-exposure step 6 (2026-10-24), when it was the absolute one. */
				float residualExposure{0.0F};
				/* The frame's PRE-EXPOSURE (Renderer::preExposure()): the scene colour holds nits × preExposure, so
				 * the fp16 targets never store an absolute luminance past 65 504. 1 whenever no tone mapper runs. An
				 * effect reading the scene colour reads PRE-EXPOSED values; one synthesising a radiance from nits
				 * multiplies it by this. A temporal history stores the pre-exposure it was written at and rescales by
				 * the ratio of the two (D5: TAA, GIDenoiser). */
				float preExposure{1.0F};
				/* The exposure time the frame is taken with, in seconds (ToneMapping::effectiveShutterSpeed()): the
				 * METERED speed under aperture-priority auto-exposure, the camera's authored one otherwise. What the
				 * motion blur must scale by — the authored speed overstates the smear once the metering shortened it.
				 * 0 without a camera. */
				float shutterSpeed{0.0F};
				PostProcessor::PushConstants constants{};
				/* Where the NEAR plane of the frame's view stands against the sea above (Graphics/SeaImmersion.hpp):
				 * clear of it, astride its surface, or submerged. THE answer to "is the eye under water?", decided once
				 * a frame when this context is built (owner decision 2026-11-24): the water volume records nothing on a
				 * Clear frame and decides per pixel on an Astride one; the sun's shafts count the sky seen through the
				 * surface on every frame that is not Clear. Clear whenever sea is null. */
				SeaImmersion seaImmersion{SeaImmersion::Clear};
				/* Whether the frame's projection has the sparse layout (ViewReconstructionGLSL::isSparseProjection()): a
				 * marching effect then records the pipeline built with ProjectionForm::Sparse, else its Matrix variant
				 * (owner decision 2026-11-02: two pipeline variants, never a runtime branch in the shader). */
				bool viewProjectionSparse{false};
				/* A TEMPORAL DISCONTINUITY marks this frame (owner decision 2026-11-03, graphics doc 13-12 § 43):
				 * the lighting stepped (a light added, removed, switched or stepped by x2, the ambient, the background,
				 * the sky's immediate IBL cycle) within the last Renderer::TemporalDiscontinuityFrames frames. Chosen by
				 * the renderer when it records the frame, never read back from the GPU. A temporal integrator then
				 * records the pipeline variant carrying its own large-change test (TAA, the GI denoiser's anti-lag);
				 * the other frames skip that test's cost. */
				bool temporalDiscontinuity{false};
			};

			/**
			 * @brief Executes the effect for the current frame.
			 * @note Called outside any active render pass. The effect manages its own render passes.
			 * OVERLAY effects (producesOverlay() == true) are never executed through this method:
			 * the PostProcessor drives them via recordOverlayPasses() and folds their application
			 * into a shared combine pass. The default implementation exists only for them and is
			 * a traced passthrough.
			 * @param commandBuffer A reference to the active command buffer.
			 * @param inputColor The input color texture to process.
			 * @param context The per-frame chain context (G-buffers, light set, active camera, constants).
			 * @return const Vulkan::TextureInterface & The output texture to pass to the next effect.
			 */
			[[nodiscard]]
			virtual const Vulkan::TextureInterface & execute (const Vulkan::CommandBuffer & commandBuffer, const Vulkan::TextureInterface & inputColor, const FrameContext & context) noexcept;

			/* ---- Overlay protocol (combine pass) ----
			 * An OVERLAY effect computes its result in its own working targets (trace, blur)
			 * but does NOT apply it to the chain color itself: the PostProcessor gathers the
			 * contiguous overlay effects of the chain and applies them all in ONE generated
			 * full-resolution combine pass, reproducing the exact sequential math while paying
			 * a single full-res read/write instead of one per effect. */

			/**
			 * @brief Returns whether this effect participates in the shared combine pass.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			producesOverlay () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether the effect's UPSTREAM passes sample the chain color.
			 * @note The combine group is FLUSHED before such an effect runs, so it reads the
			 * up-to-date color (exact sequential semantics): SSGI gathers radiance from the
			 * chain color, LensFlare thresholds it, SSR builds its pyramid from it. RTGI only
			 * falls back to it when the albedo G-buffer is missing — hence the context.
			 * @param context The per-frame chain context.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			readsChainColorUpstream ([[maybe_unused]] const FrameContext & context) const noexcept
			{
				return false;
			}

			/**
			 * @brief Records the effect's internal passes (trace, blur...) WITHOUT the apply.
			 * @note Only meaningful for overlay effects. The input color is the color of the
			 * CURRENT COMBINE GROUP (flushed beforehand when readsChainColorUpstream()).
			 * @param commandBuffer A reference to the active command buffer.
			 * @param inputColor The group input color texture.
			 * @param context The per-frame chain context.
			 */
			virtual
			void
			recordOverlayPasses ([[maybe_unused]] const Vulkan::CommandBuffer & commandBuffer, [[maybe_unused]] const Vulkan::TextureInterface & inputColor, [[maybe_unused]] const FrameContext & context) noexcept
			{

			}

			/** @brief One texture consumed by an effect's combine snippet. */
			struct EMEN_API CombineSamplerInput
			{
				/** @brief Sampler name suffix: declared in GLSL as sampler2D <prefix><NameSuffix>. */
				const char * nameSuffix{nullptr};
				const Vulkan::TextureInterface * texture{nullptr};
			};

			/**
			 * @brief What an overlay effect contributes to the generated combine shader.
			 * @note The snippet operates on the running color variable `em_Color` (vec4) and
			 * reads `vUV`. Its samplers are declared as `<prefix><NameSuffix>`; the shared
			 * context samplers are `emDepth`, `emNormals`, `emMaterialProps`, `emAlbedo`.
			 * Per-frame scalars land in the combine UBO as `<prefix>Dynamics0/1` (vec4 each).
			 * Every identifier the snippet declares must be prefixed to avoid collisions.
			 */
			struct EMEN_API CombineContribution
			{
				/** @brief Lowercase GLSL identifier prefix, unique per effect type (e.g. "rtao"). */
				const char * prefix{nullptr};
				/** @brief The effect's own textures (blur output, pyramid...). */
				Base::StaticVector< CombineSamplerInput, 4 > samplers;
				/** @brief Shared context samplers required by the snippet. */
				bool needsDepth{false};
				bool needsNormals{false};
				bool needsMaterialProperties{false};
				bool needsAlbedo{false};
				/** @brief Whether the snippet lights or shades the surface of the G-buffer: a smoke before that surface hides its share of it. */
				bool appliesToSurface{false};
				/** @brief Per-frame scalar slots, exposed as vec4 UBO members. */
				Base::StaticVector< Base::Math::Vector< 4, float >, 2 > dynamics;
				/** @brief The GLSL application snippet (main() body fragment). */
				std::string code;
			};

			/**
			 * @brief Returns this frame's combine contribution (textures, dynamics, GLSL snippet).
			 * @note Only meaningful for overlay effects, and only after recordOverlayPasses().
			 * @param context The per-frame chain context.
			 * @return CombineContribution
			 */
			[[nodiscard]]
			virtual
			CombineContribution
			combineContribution ([[maybe_unused]] const FrameContext & context) const noexcept
			{
				return {};
			}

			/* ---- Ambient-occlusion LANE protocol (Sep 2026) ----
			 * A PRODUCER/CONSUMER pairing between two slots, wired once per frame by
			 * `PostProcessStack::syncSlotPairings()` — the same shape as the VeilingGlare → ToneMapping
			 * pairing, and for the same reason: two concepts that stay separate effects while
			 * one feeds the other.
			 *
			 * ⚠️⚠️ WHY IT EXISTS: measured on `sponza` (2026-09-09, 2880×1620), the RTGI trace
			 * costs 43.5 ms and the RTAO trace 7.2 ms — and the second one re-casts rays the
			 * first has ALREADY cast. Both sample a cosine-weighted hemisphere at the same half
			 * resolution with the same sample count, and the GI ray already computes its hit
			 * distance. The occlusion is therefore free: the producer reduces it in the same
			 * loop, into the ALPHA lane of its trace target, which nothing else reads (the
			 * GIDenoiser samples `.rgb` only — verified, not assumed).
			 *
			 * ⚠️ The producer needs the CONSUMER's maxDistance to do the reduction, so the
			 * pairing is bidirectional: the stack reads it off the consumer and pushes it into
			 * the producer. A producer with `occlusionMaxDistance == 0` writes 1.0 (no
			 * occlusion) and costs nothing.
			 *
			 * ⚠️ The consumer MUST keep a working standalone path: the producer may be absent
			 * (no chain), disabled, or replaced by a sibling that provides no lane (SSGI). The
			 * pairing runs every frame and clears the source, so a stale pointer cannot survive
			 * a frame boundary. */

			/**
			 * @brief Returns whether this effect can publish an ambient-occlusion lane.
			 * @note The producer side. It publishes only when the stack has asked for it with
			 * setOcclusionLaneEnabled(): answering true here is a capability, not a state.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			providesOcclusionLane () const noexcept
			{
				return false;
			}

			/**
			 * @brief Arms or disarms the occlusion lane, and sets the distance of its reduction.
			 * @param enabled Whether the lane must be written at all.
			 * @param maxDistance The consumer's occlusion range, in world units.
			 */
			virtual
			void
			setOcclusionLaneEnabled ([[maybe_unused]] bool enabled, [[maybe_unused]] float maxDistance) noexcept
			{

			}

			/**
			 * @brief Returns the texture whose ALPHA lane carries the occlusion, or nullptr.
			 * @return const Vulkan::TextureInterface *
			 */
			[[nodiscard]]
			virtual
			const Vulkan::TextureInterface *
			occlusionLaneTexture () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns whether this effect can read its occlusion from a producer's lane.
			 * @note The consumer side.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			consumesOcclusionLane () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns the occlusion range the producer must reduce against, in world units.
			 * @return float
			 */
			[[nodiscard]]
			virtual
			float
			occlusionMaxDistance () const noexcept
			{
				return 0.0F;
			}

			/**
			 * @brief Hands the consumer the producer's lane texture, or nullptr to fall back to its own trace.
			 * @param laneTexture The producer's lane texture, valid for this frame only.
			 */
			virtual
			void
			setOcclusionLaneSource ([[maybe_unused]] const Vulkan::TextureInterface * laneTexture) noexcept
			{

			}

			/* ---- Shadow of the smoke (Dec 2026) ----
			 * What draws the smoke of the explosions also gives it to the lit surfaces, which it shades: before the scene is
			 * drawn, long before the chain. Two steps on the render thread, in the same frame: prepareSmokeShadow() while
			 * the view blocks are written, recordSmokeShadow() at the head of the frame's command buffer. */

			/**
			 * @brief Gathers the smoke which casts a shadow on a frame [RENDER THREAD].
			 * @note Once it answered a caster, recordSmokeShadow() must follow in the same frame.
			 * @param volumes A reference to the media of the scene.
			 * @param frameView A reference to the main view of the frame.
			 * @return SmokeShadowSource
			 */
			[[nodiscard]]
			virtual
			SmokeShadowSource
			prepareSmokeShadow ([[maybe_unused]] const Scenes::MediumVolumeSet & volumes, [[maybe_unused]] const FrameView & frameView) noexcept
			{
				return {};
			}

			/**
			 * @brief Records what writes the smoke prepared on this frame, outside any render pass [RENDER THREAD].
			 * @param commandBuffer A reference to the command buffer.
			 */
			virtual
			void
			recordSmokeShadow ([[maybe_unused]] const Vulkan::CommandBuffer & commandBuffer) noexcept
			{

			}

			/**
			 * @brief Records what is prepared ahead of the media to come, outside any render pass, at the head of every frame, whether the effect
			 * takes part in it or not: before anything burns, then while it does [RENDER THREAD].
			 * @param commandBuffer A reference to the command buffer.
			 * @param volumes A reference to the media of the scene, with those which were announced.
			 */
			virtual
			void
			recordAhead ([[maybe_unused]] const Vulkan::CommandBuffer & commandBuffer, [[maybe_unused]] const Scenes::MediumVolumeSet & volumes) noexcept
			{

			}

			/* ---- Cloud transmittance protocol (Sep 2026) ----
			 * A PRODUCER/CONSUMER pairing between slots, wired once per frame by
			 * `PostProcessStack::syncSlotPairings()`, the shape of the occlusion lane above.
			 *
			 * ⚠️⚠️ WHY IT EXISTS: the light shafts and the lens flare find their occluders in the
			 * DEPTH buffer, and the volumetric clouds write none — both shone straight through a
			 * cloud in front of the sun (owner report, 2026-09-24). The cloud pass already computes,
			 * per pixel, the transmittance T of the view ray through the clouds; it now writes it
			 * to a second render target (R of RG16F, full resolution: 1 = clear, 0 = opaque cloud), and
			 * the consumers multiply what they read in the depth by it at the same place.
			 * G is for the temporal anti-aliasing: how far, from 0 to 1, the flames ask it to distrust its
			 * history at this pixel, since they move with no depth and no motion vector (2026-12-25).
			 *
			 * ⚠️ The producer writes T on EVERY frame it executes (0 clouds drawn = T of 1), and the
			 * pairing exists only while the scene holds clouds — the condition under which the
			 * executor runs the producer at all. A consumer handed nullptr keeps its depth-only
			 * behaviour, exactly as before. */

			/**
			 * @brief Returns the texture holding the clouds' view transmittance (R), or nullptr.
			 * @note The producer side: valid for the frame it was written in. Consumers run AFTER
			 * the producer in the chain (EffectSlot order).
			 * @return const Vulkan::TextureInterface *
			 */
			[[nodiscard]]
			virtual
			const Vulkan::TextureInterface *
			mediaTransmittanceTexture () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns whether this effect can weight its occluders by the clouds' transmittance.
			 * @note The consumer side.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			consumesMediaTransmittance () const noexcept
			{
				return false;
			}

			/**
			 * @brief Hands the consumer the clouds' transmittance, or nullptr when there is none.
			 * @param texture The producer's texture, valid for this frame only.
			 */
			virtual
			void
			setMediaTransmittanceSource ([[maybe_unused]] const Vulkan::TextureInterface * texture) noexcept
			{

			}

			/**
			 * @brief Returns the texture whose ALPHA says where the media of a pixel stand, in metres along its ray, or nullptr.
			 * @note The producer side, written with the transmittance and valid as long: meaningful where that one is below 1. It is what gives a
			 * medium a motion of its own, since it writes neither depth nor velocity.
			 * @return const Vulkan::TextureInterface *
			 */
			[[nodiscard]]
			virtual
			const Vulkan::TextureInterface *
			mediaStandingTexture () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Hands the consumer of the transmittance where the media stand, or nullptr when there is none.
			 * @param texture The producer's texture, valid for this frame only.
			 */
			virtual
			void
			setMediaStandingSource ([[maybe_unused]] const Vulkan::TextureInterface * texture) noexcept
			{

			}

			/* ---- What burns, in the reflections (Dec 2026) ----
			 * The reflections run long before the media, and trace a scene which holds none: a fire was missing from every
			 * window. The producer (the LocalMedia occupant) follows the reflected rays of the consumer (the Reflections
			 * occupant) and marches its volumes along them, from the very description the picture is drawn with. Paired once
			 * per frame by `PostProcessStack::syncSlotPairings()`; the consumer asks once its rays are traced. */

			/** @brief The reflected rays of a frame, as a reflection effect traced them. */
			struct ReflectedRays
			{
				/** @brief The result of the trace, one texel per ray. */
				const Vulkan::TextureInterface * hits{nullptr};
				/** @brief The channel holding how far a ray goes before it meets a surface, in metres; 0 = nothing is reflected. */
				uint32_t distanceChannel{0};
				/** @brief A ray which goes this far met nothing. */
				float farDistance{0.0F};
				/** @brief The roughness from which the reflection of a fire fades, then the one where nothing is left of it: past it the
				 * light of the fire already draws the wide glow its image would be, and a march would pay for a blur. */
				float fadeStart{0.3F};
				float fadeEnd{0.5F};
			};

			/**
			 * @brief Marches the media along the reflected rays, outside any render pass [RENDER THREAD].
			 * @note The producer side.
			 * @param commandBuffer A reference to the command buffer.
			 * @param rays A reference to the rays.
			 * @param context A reference to the frame.
			 * @return const Vulkan::TextureInterface * What Effects::Shared::applyReflectionGLSL() lays: rgb = the light, a = how much of the reflection the
			 * smoke replaces, both weighted by the surface and blurred by it. nullptr when nothing burns.
			 */
			[[nodiscard]]
			virtual
			const Vulkan::TextureInterface *
			recordReflectedMedia ([[maybe_unused]] const Vulkan::CommandBuffer & commandBuffer, [[maybe_unused]] const ReflectedRays & rays, [[maybe_unused]] const FrameContext & context) noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns whether this effect lays the media over what it reflects.
			 * @note The consumer side.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			consumesReflectedMedia () const noexcept
			{
				return false;
			}

			/**
			 * @brief Hands the consumer the effect which draws the media, or nullptr when the scene holds none.
			 * @param producer The producer, valid for this frame only.
			 */
			virtual
			void
			setReflectedMediaSource ([[maybe_unused]] IndirectPostProcessEffect * producer) noexcept
			{

			}

			/* ---- What a medium let through (Dec 2026) ----
			 * The light shafts are added after the temporal resolve, yet the fog and the water stand in front of them. Each of these passes writes how
			 * much of it stands over a pixel in the ALPHA of its colour target, which nothing else reads: no target more. */

			/** @brief What a medium laid over the chain this frame: a light behind it keeps exp(-extinction x thickness). */
			struct EMEN_API LaidMedium
			{
				/** @brief The texture whose ALPHA is the thickness at each pixel of the frame, rasterized with its jitter; null when nothing was laid. */
				const Vulkan::TextureInterface * thickness{nullptr};
				/** @brief The extinction per unit of that thickness, per channel. */
				std::array< float, 3 > extinction{0.0F, 0.0F, 0.0F};
			};

			/**
			 * @brief Returns what this effect laid over the chain in the frame being recorded: nothing before its pass, or when it recorded none.
			 * @return LaidMedium
			 */
			[[nodiscard]]
			LaidMedium laidMedium () const noexcept;

			/** @brief The effects which lay a medium over the scene, valid for the frame being recorded only. */
			struct LaidMediaSources final
			{
				/** @brief The occupant of the Fog slot, or nullptr. */
				const IndirectPostProcessEffect * fog{nullptr};
				/** @brief The occupant of the WaterVolume slot, or nullptr. */
				const IndirectPostProcessEffect * water{nullptr};
			};

			/**
			 * @brief Hands the effect the ones which lay a medium, whose laidMedium() it asks once they were recorded.
			 * @param sources The effects, by slot.
			 */
			virtual
			void
			setLaidMediaSources ([[maybe_unused]] const LaidMediaSources & sources) noexcept
			{

			}

			/* ---- The media apart, laid by the fog (Dec 2026) ----
			 * A medium writes no depth. Composited before a fog which reads the depth buffer, its light took the fog of the
			 * surface behind it (owner decision 2026-12-27, graphics doc 54). The LocalMedia occupant asks the Fog occupant,
			 * once its own frame is known, whether it lays media THIS frame. If it does, the media are written apart and
			 * the chain colour goes on without them: the light shafts add to the scene behind, then the fog puts the media
			 * where they stand. If it does not, they are composited at once, as in a scene without fog.
			 * Paired once per frame by `PostProcessStack::syncSlotPairings()`, which also takes back the layer of the
			 * frame before. */

			/** @brief The media of a frame, apart from the scene colour, at full resolution. */
			struct MediaLayer
			{
				/** @brief rgb = the light sent toward the eye, in the unit of the scene colour, a = where it comes from, in metres. nullptr = no layer. */
				const Vulkan::TextureInterface * light{nullptr};
				/** @brief R = what goes through the media. */
				const Vulkan::TextureInterface * transmittance{nullptr};
			};

			/**
			 * @brief Returns whether this effect will lay a layer of media in this frame [RENDER THREAD].
			 * @note The consumer side. ⚠️ A promise: the media are not composited anywhere else once it is given. It answers false whenever
			 * execute() would give the chain colour back untouched.
			 * @param context A reference to the frame.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			laysMedia ([[maybe_unused]] const FrameContext & context) const noexcept
			{
				return false;
			}

			/**
			 * @brief Hands the consumer the media of this frame, or an empty layer when there is none.
			 * @param layer The images, valid for this frame only.
			 */
			virtual
			void
			setMediaLayer ([[maybe_unused]] const MediaLayer & layer) noexcept
			{

			}

			/**
			 * @brief Hands the producer the effect which may lay its media, or nullptr when the chain holds none.
			 * @param consumer The consumer, valid for this frame only.
			 */
			virtual
			void
			setMediaLayerConsumer ([[maybe_unused]] IndirectPostProcessEffect * consumer) noexcept
			{

			}

			/* ---- Radiance targets (the overflow census, Sep 2026) ----
			 * A PASSIVE hook: the executor asks every effect it is about to record which of its own
			 * images hold SCENE RADIANCE (the units the chain carries before the tone mapping), and the
			 * overflow census counts their NaN / Inf / fp16-ceiling texels at the end of the frame. The
			 * effect is never named by the executor, so no class test is involved. */

			/**
			 * @brief One image an effect writes in scene-radiance units.
			 */
			struct RadianceTarget
			{
				/** @brief The census channel name: a STRING LITERAL (it is copied, but must outlive the call). */
				const char * name{nullptr};
				/** @brief The image, valid for the frame the effect is recorded in. */
				const Vulkan::TextureInterface * texture{nullptr};
			};

			/**
			 * @brief Returns the images this effect WRITES in scene-radiance units, valid for the frame it is recorded in.
			 * @note Read by the overflow census (Graphics::OverflowCensus), and only when it is armed: the
			 * executor collects them once an effect has passed every gate, so an effect that does not run
			 * in a frame is not counted in it. Every image listed must be RGBA float, sampled in the
			 * layout its own TextureInterface reports, and must not be rewritten later in the same frame.
			 * The chain colour itself is counted anyway (the grabbed scene colour and the tone mapper's
			 * input): list only what the chain colour would not show, typically a raw trace.
			 * @return Base::StaticVector< RadianceTarget, 2 >
			 */
			[[nodiscard]]
			virtual
			Base::StaticVector< RadianceTarget, 2 >
			radianceTargets () const noexcept
			{
				return {};
			}

			/* ---- Shared denoise protocol (phase E) ----
			 * An overlay effect whose working chain is "trace → separable blur H → blur V"
			 * can delegate the blur pair to the PostProcessor's shared DenoisePass: the
			 * group's blurs run as TWO multi-render-target passes (one H, one V) instead of
			 * two per effect. Each effect keeps its EXACT kernel through a GLSL snippet. */

			/**
			 * @brief Returns whether this effect delegates its separable blur to the shared denoise pass.
			 * @note When true, the PostProcessor drives the effect through
			 * recordPreDenoisePasses() / denoiseContribution() / recordPostDenoisePasses()
			 * instead of recordOverlayPasses().
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			usesSharedDenoise () const noexcept
			{
				return false;
			}

			/**
			 * @brief Records the passes PRECEDING the shared blur (trace, pyramid...).
			 * @param commandBuffer A reference to the active command buffer.
			 * @param inputColor The group input color texture.
			 * @param context The per-frame chain context.
			 */
			virtual
			void
			recordPreDenoisePasses ([[maybe_unused]] const Vulkan::CommandBuffer & commandBuffer, [[maybe_unused]] const Vulkan::TextureInterface & inputColor, [[maybe_unused]] const FrameContext & context) noexcept
			{

			}

			/**
			 * @brief What an effect contributes to the shared denoise pass.
			 * @note The snippet computes `vec4 <prefix>Result` from its source sampler
			 * `<prefix>Src` (the trace output on the H pass, the H target on the V pass),
			 * the pass direction `emDenoiseDir` (vec2, texel-normalized axis), the shared
			 * guides (`emDepth`, `emNormals`, fetched by the snippet as needed) and its
			 * `emDyn.<prefix>Dynamics0` vec4. All declared identifiers must be prefixed.
			 * The H and V targets are EFFECT-OWNED (same extent across the group; formats
			 * may differ) — the blurV target remains what combineContribution() exposes.
			 */
			struct EMEN_API DenoiseContribution
			{
				/** @brief Lowercase GLSL identifier prefix, unique per effect type. */
				const char * prefix{nullptr};
				/** @brief The blur input (trace/extract output). */
				const Vulkan::TextureInterface * source{nullptr};
				/** @brief Horizontal pass output (effect-owned). */
				IntermediateRenderTarget * targetH{nullptr};
				/** @brief Vertical pass output (effect-owned). */
				IntermediateRenderTarget * targetV{nullptr};
				/** @brief Shared context guides required by the snippet. */
				bool needsDepth{false};
				bool needsNormals{false};
				/** @brief Per-frame scalar slot, exposed as a vec4 UBO member. */
				Base::Math::Vector< 4, float > dynamics;
				/** @brief The GLSL kernel snippet (assigns `vec4 <prefix>Result`). */
				std::string code;
			};

			/**
			 * @brief Returns this frame's denoise contribution.
			 * @note Only meaningful when usesSharedDenoise() is true, after recordPreDenoisePasses().
			 * @note Non-const: the contribution hands the denoise pass this effect's H / V targets to write.
			 * @param context The per-frame chain context.
			 * @return DenoiseContribution
			 */
			[[nodiscard]]
			virtual
			DenoiseContribution
			denoiseContribution ([[maybe_unused]] const FrameContext & context) noexcept
			{
				return {};
			}

			/**
			 * @brief Records the passes FOLLOWING the shared blur (temporal resolve, history copies...).
			 * @param commandBuffer A reference to the active command buffer.
			 * @param context The per-frame chain context.
			 */
			virtual
			void
			recordPostDenoisePasses ([[maybe_unused]] const Vulkan::CommandBuffer & commandBuffer, [[maybe_unused]] const FrameContext & context) noexcept
			{

			}

		protected:

			/**
			 * @brief Returns one side of a trace target: the full size, or half of it (at least 1) under pixel doubling.
			 * @param fullSize The full-resolution size, in pixels.
			 * @param pixelDoubling Whether the effect traces at half resolution.
			 * @return uint32_t
			 */
			[[nodiscard]]
			static
			uint32_t
			traceSize (uint32_t fullSize, bool pixelDoubling) noexcept
			{
				if ( !pixelDoubling )
				{
					return fullSize;
				}

				return fullSize > 1 ? fullSize / 2 : 1U;
			}

			/**
			 * @brief Constructs an indirect post-process effect.
			 * @param renderer A reference to the graphics renderer.
			 */
			explicit
			IndirectPostProcessEffect (Renderer & renderer) noexcept
				: m_renderer{renderer}
			{

			}

			[[nodiscard]]
			Renderer &
			renderer () noexcept
			{
				return m_renderer;
			}

			[[nodiscard]]
			const Renderer &
			renderer () const noexcept
			{
				return m_renderer;
			}

			/* ---- Shared fullscreen pass infrastructure ---- */

			/**
			 * @brief The fullscreen triangle vertex shader source shared by all effects.
			 * @note Uses gl_VertexIndex to generate a full-screen triangle (3 vertices, no VBO).
			 */
			static constexpr auto FullscreenVertexShaderSource = R"GLSL(
#version 450

layout(location = 0) out vec2 vUV;

void main()
{
	vUV = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
	gl_Position = vec4(vUV * 2.0 - 1.0, 0.0, 1.0);
}
)GLSL";

			/**
			 * @brief Returns the compiled fullscreen vertex shader module (cached by ShaderManager).
			 * @return std::shared_ptr< Vulkan::ShaderModule >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ShaderModule > getFullscreenVertexShader () const noexcept;

			/**
			 * @brief Creates a standard fullscreen graphics pipeline.
			 * @note Configures: empty vertex input, triangle list, dynamic viewport/scissor,
			 * no culling, no depth test, no blending, single color attachment, RGBA write mask.
			 * @param tracerTag The tracer tag for debug identification.
			 * @param name The pipeline name for debug identification.
			 * @param vertexModule The vertex shader module.
			 * @param fragmentModule The fragment shader module.
			 * @param pipelineLayout The pipeline layout.
			 * @param target The intermediate render target defining the render pass.
			 * @return std::shared_ptr< Vulkan::GraphicsPipeline >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::GraphicsPipeline > createFullscreenPipeline (const char * tracerTag, const std::string & name, const std::shared_ptr< Vulkan::ShaderModule > & vertexModule, const std::shared_ptr< Vulkan::ShaderModule > & fragmentModule, const std::shared_ptr< Vulkan::PipelineLayout > & pipelineLayout, const IntermediateRenderTarget & target) const noexcept;

			/**
			 * @brief Creates a standard fullscreen graphics pipeline for a render pass of N colour attachments.
			 * @note The same configuration as the single-target overload, with one opaque blend state per
			 * attachment: the multiple-render-target form (VolumetricMedia writes its colour and its
			 * transmittance in one pass).
			 * @param tracerTag The tracer tag for debug identification.
			 * @param name The pipeline name for debug identification.
			 * @param vertexModule The vertex shader module.
			 * @param fragmentModule The fragment shader module.
			 * @param pipelineLayout The pipeline layout.
			 * @param renderPass The render pass the pipeline draws in.
			 * @param width The viewport width.
			 * @param height The viewport height.
			 * @param colorAttachmentCount The colour attachment count of the render pass.
			 * @return std::shared_ptr< Vulkan::GraphicsPipeline >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::GraphicsPipeline > createFullscreenPipeline (const char * tracerTag, const std::string & name, const std::shared_ptr< Vulkan::ShaderModule > & vertexModule, const std::shared_ptr< Vulkan::ShaderModule > & fragmentModule, const std::shared_ptr< Vulkan::PipelineLayout > & pipelineLayout, const std::shared_ptr< const Vulkan::RenderPass > & renderPass, uint32_t width, uint32_t height, uint32_t colorAttachmentCount) const noexcept;

			/** @brief What a pipeline of a post-process pass draws, and how its fragments join the targets. */
			struct DrawState
			{
				VkPrimitiveTopology topology{VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
				/** @brief One state per colour attachment of the render pass. */
				Base::StaticVector< VkPipelineColorBlendAttachmentState, 8 > attachments;
			};

			/**
			 * @brief Creates a graphics pipeline for a post-process pass: no vertex buffer, no depth test, no culling, a dynamic viewport.
			 * @note createFullscreenPipeline() is this one for a triangle which covers the targets. The other shapes blend over them.
			 * @param tracerTag The tracer tag for debug identification.
			 * @param name The pipeline name for debug identification.
			 * @param vertexModule The vertex shader module.
			 * @param fragmentModule The fragment shader module.
			 * @param pipelineLayout The pipeline layout.
			 * @param renderPass The render pass the pipeline draws in.
			 * @param width The viewport width.
			 * @param height The viewport height.
			 * @param drawState A reference to the shape and the blending.
			 * @return std::shared_ptr< Vulkan::GraphicsPipeline >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::GraphicsPipeline > createPassPipeline (const char * tracerTag, const std::string & name, const std::shared_ptr< Vulkan::ShaderModule > & vertexModule, const std::shared_ptr< Vulkan::ShaderModule > & fragmentModule, const std::shared_ptr< Vulkan::PipelineLayout > & pipelineLayout, const std::shared_ptr< const Vulkan::RenderPass > & renderPass, uint32_t width, uint32_t height, const DrawState & drawState) const noexcept;

			/**
			 * @brief Records a fullscreen pass into a command buffer.
			 * @note Performs: beginRenderPass, bind pipeline, set viewport/scissor,
			 * push constants, bind descriptor set, draw(3,1), endRenderPass.
			 * @param commandBuffer A reference to the active command buffer.
			 * @param target The intermediate render target to render into.
			 * @param pipeline The graphics pipeline to use.
			 * @param pipelineLayout The pipeline layout for push constants and descriptor binding.
			 * @param descriptorSet The descriptor set to bind.
			 * @param pushConstants Pointer to the push constants data.
			 * @param pushConstantsSize Size of the push constants data in bytes.
			 * @param bindlessSet The global bindless descriptor set, bound at set 1 when the
			 * pass reads the reserved IBL/environment slots. Default none.
			 */
			static void recordFullscreenPass (const Vulkan::CommandBuffer & commandBuffer, const IntermediateRenderTarget & target, const Vulkan::GraphicsPipeline & pipeline, const Vulkan::PipelineLayout & pipelineLayout, const Vulkan::DescriptorSet & descriptorSet, const void * pushConstants, uint32_t pushConstantsSize, const Vulkan::DescriptorSet * bindlessSet = nullptr) noexcept;

			/**
			 * @brief Records a fullscreen pass into a framebuffer of several targets (multiple render targets).
			 * @note The same recording as the single-target overload; every target gets the write→read
			 * barrier after the pass. All the targets share the extent of the first.
			 * @param commandBuffer A reference to the active command buffer.
			 * @param framebuffer The framebuffer holding the targets, in attachment order.
			 * @param targets The targets written by the pass.
			 * @param pipeline The graphics pipeline to use.
			 * @param pipelineLayout The pipeline layout for push constants and descriptor binding.
			 * @param descriptorSet The descriptor set to bind.
			 * @param pushConstants Pointer to the push constants data.
			 * @param pushConstantsSize Size of the push constants data in bytes.
			 * @param bindlessSet The global bindless descriptor set, bound at set 1 when not null.
			 * @param drawOver What is drawn over the triangle, in the SAME render pass (its viewport and its scissor are set): nothing is stored
			 * nor loaded between the two. Default none.
			 */
			static void recordFullscreenPass (const Vulkan::CommandBuffer & commandBuffer, const Vulkan::Framebuffer & framebuffer, std::span< const IntermediateRenderTarget * const > targets, const Vulkan::GraphicsPipeline & pipeline, const Vulkan::PipelineLayout & pipelineLayout, const Vulkan::DescriptorSet & descriptorSet, const void * pushConstants, uint32_t pushConstantsSize, const Vulkan::DescriptorSet * bindlessSet = nullptr, const std::function< void () > & drawOver = {}) noexcept;

			/* ---- Shared descriptor set layout helpers ---- */

			/**
			 * @brief Returns a shared descriptor set layout with N combined image samplers and M uniform buffers.
			 * @note Bindings are laid out samplers first: samplers at [0 .. samplerCount-1],
			 * then uniform buffers at [samplerCount .. samplerCount+uniformBufferCount-1].
			 * Effects whose per-frame parameters exceed the 128-byte Vulkan push constant
			 * minimum guarantee (maxPushConstantsSize) MUST use a uniform buffer instead.
			 * @param samplerCount The number of combined image samplers (1, 2, 3, etc.).
			 * @param uniformBufferCount The number of uniform buffers. Default 0 (samplers only).
			 * @return std::shared_ptr< Vulkan::DescriptorSetLayout >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::DescriptorSetLayout > getInputLayout (uint32_t samplerCount, uint32_t uniformBufferCount = 0) const noexcept;

			/**
			 * @brief Publishes what the pass just recorded laid over the chain (laidMedium()).
			 * @param thickness The target whose alpha holds the thickness.
			 * @param extinction The extinction per unit of thickness, per channel.
			 */
			void publishLaidMedium (const Vulkan::TextureInterface & thickness, const std::array< float, 3 > & extinction) noexcept;

			/**
			 * @brief Allocates per-frame uniform buffers (one per frame-in-flight).
			 * @note Host-visible buffers intended for parameters rewritten every frame;
			 * pair each buffer with the matching per-frame descriptor set. Returns an
			 * empty vector on failure.
			 * @param size The size of one buffer in bytes.
			 * @param classId The class identifier for debug tracing.
			 * @param baseName The base name for buffer identification.
			 * @return std::vector< std::unique_ptr< Vulkan::UniformBufferObject > >
			 */
			[[nodiscard]]
			std::vector< std::unique_ptr< Vulkan::UniformBufferObject > > createPerFrameUniformBuffers (VkDeviceSize size, const char * classId, const std::string & baseName) const noexcept;

			/**
			 * @brief Writes CPU data into a host-visible uniform buffer.
			 * @param uniformBufferObject A reference to the uniform buffer.
			 * @param data Pointer to the source data.
			 * @param size Size of the data in bytes.
			 * @return bool
			 */
			[[nodiscard]]
			static bool updateUniformBufferData (const Vulkan::UniformBufferObject & uniformBufferObject, const void * data, size_t size) noexcept;

			/**
			 * @brief Allocates per-frame descriptor sets (one per frame-in-flight).
			 * @param layout The descriptor set layout.
			 * @param classId The class identifier for debug tracing.
			 * @param baseName The base name for descriptor set identification.
			 * @return std::vector< std::unique_ptr< Vulkan::DescriptorSet > >
			 */
			[[nodiscard]]
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > createPerFrameDescriptorSets (const std::shared_ptr< Vulkan::DescriptorSetLayout > & layout, const char * classId, const std::string & baseName) const noexcept;

		private:

			Renderer & m_renderer;
			/** @brief The stack holding this effect, nullptr while it belongs to none.
			 * @note ⚠️ RAW, and safe because of who clears it: PostProcessStack clears it on
			 * removal and in its own destructor, at a point where it still owns a shared_ptr to
			 * this effect. An effect outliving its stack (a demo keeping copies to toggle it)
			 * therefore never holds a dangling one. */
			PostProcessStack * m_ownerStack{nullptr};
			/** @brief Whether the last create/resize attempt succeeded — see isCreated(). */
			bool m_created{false};
			/** @brief Whether the last updateReadiness() answered Ready. Written by the render thread, read by the console too. */
			std::atomic_bool m_ready{true};
			/** @brief Whether a creation attempt has already failed — see hasCreationFailed(). */
			bool m_creationFailed{false};
			/** @brief What the last pass laid over the chain, and the frame it did in (laidMedium()). */
			LaidMedium m_laidMedium;
			uint64_t m_laidMediumFrame{0};
	};
}
