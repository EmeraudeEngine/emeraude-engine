/*
 * src/Graphics/PostProcessStack.hpp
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
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/* Local inclusions for inheritance. */
#include "Console/ControllableTrait.hpp"

/* Local inclusions for usages. */
#include "DirectPostProcessEffect.hpp"
#include "EffectSlot.hpp"
#include "FrameDiagnostics.hpp"
#include "Mutex.hpp"
#include "ThreadSafety.hpp"

namespace EmEn::Graphics
{
	struct AirDescription;
	struct AirFrame;
	class FrameView;
	class IndirectPostProcessEffect;
	class Renderer;
	struct SmokeShadowSource;
}

namespace EmEn::Vulkan
{
	class CommandBuffer;
}

namespace EmEn::Scenes
{
	class AtmosphericMedium;
	class MediumVolumeSet;
	class LightSet;
}

namespace EmEn::Scenes::Component
{
	class Camera;
}

namespace EmEn::Graphics::Effects::Camera
{
	class DepthOfField;
	class ToneMapping;
}

namespace EmEn::Graphics
{
	/**
	 * @brief The two implementation LANES of the lighting concepts.
	 * @note A lane is not a new taxonomy: an effect belongs to the ray-traced lane if and only if
	 * `IndirectPostProcessEffect::requiresRayTracing()` is true, and to the screen-space lane
	 * otherwise. Nothing else distinguishes them, and nothing else may — a second way of asking
	 * the same question is a second way of getting a different answer.
	 */
	enum class LightingLane : uint8_t
	{
		ScreenSpace,
		RayTracing
	};

	/**
	 * @brief Returns the name of a lighting lane, for the console and the traces.
	 * @param lane The lane.
	 * @return const char *
	 */
	[[nodiscard]]
	constexpr
	const char *
	to_cstring (LightingLane lane) noexcept
	{
		switch ( lane )
		{
			case LightingLane::ScreenSpace : return "ScreenSpace";
			case LightingLane::RayTracing : return "RayTracing";
		}

		return "Unknown";
	}

	/**
	 * @brief The frame's post-process chain, as a fixed sequence of CONCEPTS rather than a list.
	 * @note ⚠️⚠️ THE CHAIN ORDER IS A PROPERTY OF THIS CLASS, NOT OF THE CALL SEQUENCE. Effects
	 * are filed into the slot they declare (`IndirectPostProcessEffect::slot()`) and the chain is
	 * walked in `EffectSlot` order, so an application may add its effects in any order at all and
	 * still get the canonical one. This replaced an insertion-ordered vector in which twelve
	 * scenes each restated the order by hand — three of them differently, and a wrong order was
	 * silent: an ambient occlusion added before the indirect diffuse occluded the direct light
	 * and left the GI untouched, and a screen-space reflection added first reflected a world
	 * with no indirect light in it at all.
	 * @note A slot holds AS MANY alternatives as the application builds — several RTGI and
	 * several SSGI with different Parameters, all resident so a runtime switch can compare them
	 * on the very same framing — of which the stack keeps AT MOST ONE ENABLED. Enabling one is
	 * selecting it; its siblings are disabled mechanically (see disableSlotSiblings()).
	 * @note Owned by a Scene to provide per-scene post-processing configuration.
	 */
	class EMEN_API PostProcessStack final : public Console::ControllableTrait
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"PostProcessStack"};

			/** @brief The console identifier, i.e. the node name under the scene manager. */
			static constexpr auto ConsoleId{"PostProcess"};

			/** @brief The selection index meaning "this concept is switched off". */
			static constexpr int8_t NoOccupant{-1};

			/**
			 * @brief How many consecutive frames a selected occupant must fail to run before its
			 * slot falls back to the sibling lane.
			 * @note ⚠️ A grace period, not a debounce, and it exists because the fallback and the
			 * lazy residency otherwise defeat each other. `FrameCapabilities::rayTracing` is false
			 * for the first frames of EVERY scene — the TLAS is built asynchronously — and it
			 * cannot say whether it is "not yet" or "never" (it is "the scene holds a created
			 * acceleration structure", nothing more). Falling back immediately therefore materialized the
			 * WHOLE screen-space lane on every launch of a ray-traced scene, seconds before the
			 * traced one took over: measured on Sponza, all three screen-space effects came up
			 * "created" while the traced lane was the one running. Waiting a couple of seconds
			 * lets a warm-up resolve itself for free, and still rescues a scene that genuinely
			 * holds no ray traced geometry.
			 */
			static constexpr uint16_t FallbackGraceFrames{120};

			PostProcessStack () noexcept
				: ControllableTrait{ConsoleId}
			{
				/* ⚠️ NOT a default member initializer: std::atomic value-initializes to 0 in
				 * C++20, and 0 is a valid occupant index. Every slot starts with NO selection. */
				for ( auto & selected : m_selectedOccupant )
				{
					selected.store(NoOccupant, std::memory_order_relaxed);
				}

				m_conceptEnabled.fill(true);

				for ( auto & effective : m_effectiveOccupant )
				{
					effective.store(NoOccupant, std::memory_order_relaxed);
				}
			}

			~PostProcessStack () noexcept override;

			/* ⚠️ Non-copiable AND non-movable. It used to be movable, and both reasons it can no
			 * longer be are structural rather than stylistic: it is a console object, whose
			 * parent holds a RAW back-pointer to it (moving a registered one dangles that entry),
			 * and it holds the per-slot selection as std::atomic. Nothing ever moved one — a
			 * stack lives behind the std::unique_ptr the scene owns. */
			PostProcessStack (const PostProcessStack &) = delete;

			PostProcessStack & operator= (const PostProcessStack &) = delete;

			PostProcessStack (PostProcessStack &&) noexcept = delete;

			PostProcessStack & operator= (PostProcessStack &&) noexcept = delete;

			/**
			 * @brief Files an effect into the slot it declares.
			 * @note ⚠️ The ORDER OF THE CALLS IS IRRELEVANT — the effect's own `slot()` decides
			 * where it runs. Adding several occupants to one slot is legal and is how a runtime
			 * A/B works (all resident, one enabled); the newcomer becomes the enabled one if it
			 * is enabled, which every effect is at construction.
			 * @warning A camera slot (DepthOfField, MotionBlur, Glare, ToneMapping) is REFUSED
			 * with a trace error: those belong to syncCameraEffects(), which owns their lifetime.
			 * @param effect A shared pointer to the effect.
			 */
			void addEffect (const std::shared_ptr< IndirectPostProcessEffect >& effect) noexcept;

			/**
			 * @brief Disables every OTHER occupant of an effect's slot.
			 * @warning ⚠️ INTERNAL — called by IndirectPostProcessEffect::enable() to make the
			 * exclusivity of a concept mechanical. Never call it directly: enable the effect you
			 * want and the siblings follow.
			 * @param effect A reference to the effect being enabled.
			 */
			void disableSlotSiblings (const IndirectPostProcessEffect & effect) const noexcept;

			/**
			 * @brief Returns the occupants of a slot, in their order of addition.
			 * @param slot The slot.
			 * @return const std::vector< std::shared_ptr< IndirectPostProcessEffect > > &
			 */
			[[nodiscard]]
			const std::vector< std::shared_ptr< IndirectPostProcessEffect > > &
			slotEffects (EffectSlot slot) const noexcept
			{
				return m_slots[static_cast< size_t >(slot)];
			}

			/**
			 * @brief Returns the ENABLED occupant of a slot, or nullptr.
			 * @param slot The slot.
			 * @return std::shared_ptr< IndirectPostProcessEffect >
			 */
			[[nodiscard]]
			std::shared_ptr< IndirectPostProcessEffect > enabledEffect (EffectSlot slot) const noexcept;

			/**
			 * @brief Installs the complete LIGHTING family: both lanes, one selected.
			 * @note This is the engine's own policy, and the reason it lives here rather than in
			 * an application: "which effects implement the indirect diffuse, the reflections, the
			 * ambient occlusion and the contact shadows, and which of them can this machine run"
			 * is a question about the engine, not about a game. Every consumer asking it by hand
			 * would answer it differently — which is the mistake the EffectSlot table already
			 * fixed for the chain ORDER.
			 *
			 * The screen-space lane is ALWAYS resident. The ray-traced lane is resident only when
			 * the two SESSION-CONSTANT conditions hold: the device supports ray tracing and the
			 * user setting allows it. ⚠️ Deliberately NOT `FrameCapabilities::rayTracing`, which
			 * is a per-frame answer (the TLAS is built asynchronously, and a scene may hold no ray
			 * traced geometry at all): residency is a lifetime decision, readiness is a frame
			 * decision, and confusing the two would either allocate a lane that can never run or
			 * refuse one that becomes runnable three frames later.
			 * @note Residency is not creation. An occupant that is merely resident holds NO GPU
			 * resources until it is selected — see @ref syncSlotSelection().
			 * @note ⚠️ The two lanes are NOT interchangeable renderings of one result, and that is
			 * why both stay resident instead of one being picked once and for all. Taking the
			 * indirect diffuse as the example: SSGI and RTGI share their whole integration
			 * contract — same G-buffer inputs, same demodulated signal, same denoiser, same
			 * additive combine — but not what they can GATHER. RTGI *owns* the indirect diffuse:
			 * its miss branch integrates the sky cubemap with real visibility, so the raster
			 * ambient pass drops its own diffuse IBL leg. SSGI owns it too since Sep 2026, but
			 * from a screen-space ESTIMATE of the sky's visibility (a GTAO horizon search: the
			 * irradiance cubemap × V along the bent normal), and its bounces stop at the screen's
			 * edge. Switching lanes therefore changes what the frame MEANS, not merely how fast it
			 * was obtained — see `Graphics/AGENTS.md` § "Indirect-diffuse OWNERSHIP". SSGI claims
			 * nothing while it is not created, nor with its sky visibility switched off or without
			 * the bindless table (SSGI::providesIndirectDiffuse()): the raster leg stays whole then.
			 * @param renderer A reference to the graphics renderer.
			 */
			void installLightingFamily (Renderer & renderer) noexcept;

			/**
			 * @brief Selects the occupant of a slot BY NAME, as an intent.
			 * @note ⚠️ MAIN THREAD (console). This does NOT touch the chain: it records what the
			 * owner wants, and @ref syncSlotSelection() applies it on the render thread at the
			 * next frame boundary. Calling `enable()` from here instead is what the console used
			 * to have to do, and it was a data race against the chain walk.
			 * @note An explicit selection also switches the CONCEPT on (see @ref isConceptEnabled()):
			 * a concept the settings had switched off follows the lane switches from then on.
			 * @param slot The slot.
			 * @param label The occupant's label, as reported by IndirectPostProcessEffect::label().
			 * @return bool False when the slot holds no occupant carrying that label.
			 */
			bool selectOccupant (EffectSlot slot, std::string_view label) noexcept;

			/**
			 * @brief Selects NO occupant for a slot — the concept is switched off.
			 * @note ⚠️ MAIN THREAD (console). Same deferred contract as @ref selectOccupant().
			 * @note The concept stays off across lane switches (see @ref isConceptEnabled()): a
			 * later @ref selectLightingLane() leaves it alone, only @ref selectOccupant() brings it
			 * back. To switch the whole FAMILY off while keeping the concepts, call
			 * @ref selectNoLightingLane() instead.
			 * @param slot The slot.
			 */
			void selectNoOccupant (EffectSlot slot) noexcept;

			/**
			 * @brief Selects a whole LANE across every lighting slot.
			 * @note ⚠️ MAIN THREAD (console). Same deferred contract as @ref selectOccupant().
			 * A lighting slot with no occupant in the requested lane is left EMPTY rather than
			 * kept on the other lane: asking for the screen-space lane and silently getting a
			 * ray-traced contact shadow would make an A/B measurement meaningless. Since Sep 2026
			 * every lighting slot has an occupant in both lanes, so this case no longer arises for
			 * the family the engine installs — it still can for a slot an application populates
			 * itself.
			 * @note ⚠️⚠️ Only the concepts switched ON are given the lane's occupant (see
			 * @ref isConceptEnabled()). A lane switch decides HOW the concepts that are on are
			 * computed, never WHICH ones are on: `Core/Graphics/PostProcessing/Reflections/Enabled
			 * = false` — or a console `disable(Reflections)` — holds across every switch. Until
			 * 2026-09-13 this method re-enabled every concept, so a disabled key held only until the
			 * first switch (owner-reported).
			 * @warning ⚠️ REFUSED, atomically, when the lane has no occupant in ANY lighting slot:
			 * nothing is changed and false is returned. Applying it would switch the whole
			 * lighting family OFF while reporting that the lane was selected — which is what it
			 * did until Sep 2026 on a session started with `LightingLane = "ScreenSpace"` (no
			 * acceleration structure is built then, so the traced lane is not resident at all).
			 * A partial lane is still applied: the slots that have an occupant get it, the others
			 * go off, which is the documented behaviour above. The refusal is about RESIDENCY, not
			 * about the concept gates: a lane every concept has switched off is still selected,
			 * and the family stays dark by the owner's own choice.
			 * @param lane The lane.
			 * @return bool
			 */
			bool selectLightingLane (LightingLane lane) noexcept;

			/**
			 * @brief Switches the whole lighting family OFF — no lane selected.
			 * @note ⚠️ MAIN THREAD (console). Same deferred contract as @ref selectOccupant(). The
			 * per-concept gates are left untouched: the FAMILY is off, not the concepts, so the next
			 * @ref selectLightingLane() brings back exactly the concepts that were on. This is what
			 * `LightingLane = "None"` does at launch, what `setLightingMode("None")` does live, and
			 * what a "family off" step of a lane cycle must call — a loop of @ref selectNoOccupant()
			 * would switch every concept off for the rest of the session.
			 */
			void selectNoLightingLane () noexcept;

			/**
			 * @brief Returns the lane the lighting family stands on, std::nullopt when it is off.
			 * @note ⚠️ MAIN THREAD. This is the INTENT recorded by @ref selectLightingLane() and
			 * @ref selectNoLightingLane(). A per-slot @ref selectOccupant() does not move it: a
			 * hand-mixed family still reports the lane it was last switched to as a whole, which is
			 * what a key or a cycle needs to know where it stands.
			 * @return std::optional< LightingLane >
			 */
			[[nodiscard]]
			std::optional< LightingLane >
			selectedLightingLane () const noexcept
			{
				return m_lightingLane;
			}

			/**
			 * @brief Switches the whole SCENE phase of the chain off, or back on — the sensor keeps running.
			 * @note ⚠️ MAIN THREAD (console, key handlers). Same deferred contract as @ref selectOccupant():
			 * it records an intent, and @ref syncSlotSelection() applies it on the render thread at the next
			 * frame boundary.
			 * @note Every slot of @ref isSceneEffectSlot() goes dark — the lighting family, the clouds,
			 * the light shafts, the fog, the application's own effects and the TAA — while the camera's
			 * photographic chain (depth of field, motion blur, lens flare, veiling glare and the tone
			 * mapping with its exposure) keeps running. That is the only "no effect" picture a photometric
			 * pipeline can show: without the sensor the frame is a raw luminance, clipped to white.
			 * @note Nothing the owner chose is written: neither the selected occupants, nor the concept
			 * gates, nor the lighting lane. Lifting the bypass brings back exactly what ran before, and a
			 * selection made meanwhile takes effect then. The effects stay resident — no reallocation.
			 * Everything that reads an ENABLED effect follows by construction: the TAA jitter stops with
			 * the TAA, the raster's diffuse IBL leg returns with the indirect-diffuse owner gone.
			 * @warning This is NOT PostProcessor::enable(false): that master switch forces the DIRECT path,
			 * with no scene target and no camera, and is a renderer diagnostic.
			 * @param state True to bypass the scene effects, false to run them again.
			 */
			void
			bypassSceneEffects (bool state) noexcept
			{
				m_sceneEffectsBypassed.store(state, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns whether the scene phase of the chain is bypassed (see @ref bypassSceneEffects()).
			 * @note The INTENT: the render thread applies it on the next frame.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isSceneEffectsBypassed () const noexcept
			{
				return m_sceneEffectsBypassed.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Returns whether a lane holds at least one occupant in a lighting slot.
			 * @note Residency is a SESSION constant (see @ref installLightingFamily()), so this
			 * answers once and for all whether a lane can be switched to. It says nothing about
			 * readiness (the TLAS of the frame), which is the render thread's question.
			 * @param lane The lane.
			 * @return bool
			 */
			[[nodiscard]]
			bool isLightingLaneResident (LightingLane lane) const noexcept;

			/**
			 * @brief Returns whether a concept is switched ON — the per-concept gate.
			 * @note ⚠️ MAIN THREAD. Every slot starts on; @ref installLightingFamily() overwrites
			 * the four lighting concepts from `Core/Graphics/PostProcessing/<Concept>/Enabled`.
			 * @ref selectOccupant() and @ref addEffect() switch a concept on for the session,
			 * @ref selectNoOccupant() switches it off; @ref selectLightingLane() and
			 * @ref selectNoLightingLane() READ it and never write it. The gate decides WHICH
			 * concepts run, the lane decides HOW.
			 * @param slot The slot.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isConceptEnabled (EffectSlot slot) const noexcept
			{
				return m_conceptEnabled[static_cast< size_t >(slot)];
			}

			/**
			 * @brief Returns the occupant the owner SELECTED for a slot, or nullptr.
			 * @note This is the INTENT, which is not always what runs: read @ref enabledEffect()
			 * for what the chain will actually record, and compare the two to see a fallback.
			 * @param slot The slot.
			 * @return std::shared_ptr< IndirectPostProcessEffect >
			 */
			[[nodiscard]]
			std::shared_ptr< IndirectPostProcessEffect > selectedOccupant (EffectSlot slot) const noexcept;

			/**
			 * @brief Returns the occupant the LAST SYNC actually put in the chain, or nullptr.
			 * @note Recorded by @ref syncSlotSelection() rather than re-derived on the spot, and
			 * that is the point: it reports what the render thread DID, not what the reader's
			 * thread would decide now, on a ray-tracing readiness that may already have moved.
			 * Differing from @ref selectedOccupant() is exactly what a fallback looks like.
			 * @param slot The slot.
			 * @return std::shared_ptr< IndirectPostProcessEffect >
			 */
			[[nodiscard]]
			std::shared_ptr< IndirectPostProcessEffect > effectiveOccupant (EffectSlot slot) const noexcept;

			/**
			 * @brief What a frame offers the occupants of a slot: the facts that DISCRIMINATE BETWEEN SIBLINGS, the
			 * ones canOccupantRun() tests against what an effect declares (requiresRayTracing(), requiresLightSet(),
			 * drawsMainLightShadows(), requiresMediumVolumes()).
			 * @note A VALUE, made where the facts are known, never re-derived by the readers:
			 * - at the START of a frame by the renderer, for the selection (syncSlotSelection()) and the
			 *   indirect-diffuse answer (hasEnabledIndirectDiffuseProvider()) — rayTracing then says "the session can
			 *   trace and the scene being rendered holds an acceleration structure" (its previous build: a scene's
			 *   first frame has none, which is what FallbackGraceFrames waits for);
			 * - by the executor, from the frame it records — rayTracing then says "this frame bound what it traces"
			 *   (IndirectPostProcessEffect::FrameContext::rayTracing), and a traced effect binds it untested.
			 */
			struct FrameCapabilities final
			{
				/** @brief The scene's light set, nullptr when there is none. */
				const Scenes::LightSet * lightSet{nullptr};
				/** @brief The scene's clouds, nullptr when it holds none. */
				const Scenes::MediumVolumeSet * clouds{nullptr};
				/** @brief Whether a ray-traced effect can run. */
				bool rayTracing{false};
				/** @brief Whether the frame's render state slot holds a main directional light
				 * (Scenes::LightSet::publishedMainLight()): the same answer the effects read while recording. */
				bool mainLight{false};
				/** @brief False when the shadows of that light were switched off (Scenes::LightSet::PublishedMainLight::shadowsOff). */
				bool mainLightShadows{true};
			};

			/**
			 * @brief Returns whether an occupant can be recorded with what a frame offers: THE gate, applied by the
			 * selection at the start of the frame and by the executor when it records.
			 * @note The gates that DISCRIMINATE BETWEEN SIBLINGS of one slot, and only those: ray
			 * tracing availability, the light set, the clouds, and the creation-failure latch. The G-buffer
			 * gates the executor also applies (depth, normals, albedo, ...) are deliberately absent
			 * because they cannot discriminate: PostProcessStack aggregates its G-buffer
			 * requirements over EVERY resident effect, selected or not, so the scene target always
			 * carries the union of what both lanes need. That single fact is what makes a lane
			 * switch free — no target recreation, no pipeline reconfiguration.
			 * @param effect A reference to the effect.
			 * @param capabilities What the frame offers.
			 * @return bool
			 */
			[[nodiscard]]
			static bool canOccupantRun (const IndirectPostProcessEffect & effect, const FrameCapabilities & capabilities) noexcept;

			/**
			 * @brief Applies the pending selection, materializing what it needs.
			 * @note ⚠️ RENDER THREAD, once per frame, BEFORE syncSlotPairings() and before any
			 * recording. It is the single place where a chain effect is enabled or disabled, which
			 * is what makes the console switch safe: the console writes an intent from the main
			 * thread, this reads it here.
			 *
			 * For each slot it resolves the EFFECTIVE occupant — the selected one when it can run,
			 * otherwise the first sibling that can — creates it if it is not created yet (lazy
			 * residency: an alternative costs nothing until it is asked for), and enables it, which
			 * disables its siblings mechanically.
			 * @warning ⚠️ Do NOT call PostProcessStack::createAll() to cover this. That call creates
			 * what is selected AT THAT MOMENT; the whole point here is the occupant nobody selected
			 * yet.
			 * @param renderer A reference to the graphics renderer.
			 * @param capabilities What the frame about to be recorded offers the occupants.
			 */
			void syncSlotSelection (Renderer & renderer, const FrameCapabilities & capabilities) noexcept;

			/**
			 * @brief Files the SCENE-DRIVEN effects the scene's content calls for.
			 * @note The scene counterpart of syncCameraEffects(): some effects are not an authoring
			 * choice but a consequence of what the scene holds. Two today:
			 * - the cloud pass: the first frame the scene holds a Component::CloudVolume, a
			 *   Graphics::Effects::Atmosphere::VolumetricMedia is filed into EffectSlot::LocalMedia (owner decision,
			 *   2026-09-24: "placing a cloud is enough");
			 * - the aerial perspective: the first frame the scene's background is a physical sky
			 *   (Renderable::DynamicSkyResource) whose frame was submitted, a
			 *   Graphics::Effects::Atmosphere::AerialPerspective is filed into EffectSlot::AerialPerspective (owner
			 *   decision, 2026-10-25: it owns the distance haze under a dynamic sky);
			 * - the stars: the first frame such a sky draws a star catalogue under a celestial clock
			 *   (Renderer::frameStarField()), a Graphics::Effects::Atmosphere::StarField is filed into EffectSlot::Stars;
			 * - the light glints: the first frame a point or spot light of the scene publishes a visible source
			 *   (Scenes::LightSet::hasVisibleSource()), a Graphics::Effects::Lighting::LightGlints is filed into
			 *   EffectSlot::LightGlints;
			 * - the water volume: the first frame the scene's sea declares its water
			 *   (Scenes::SeaLevelInterface::waterMedium()), a Graphics::Effects::Atmosphere::WaterVolume is filed into
			 *   EffectSlot::WaterVolume (owner decision, 2026-11-23: a sea that declares its water is enough).
			 * syncSlotSelection() materializes the newcomer.
			 * @note Only the ARRIVAL is handled. Once filed an occupant stays resident: the cloud pass's gate
			 * (IndirectPostProcessEffect::requiresMediumVolumes()) keeps it out of the frame while the scene holds
			 * no cloud; the aerial perspective passes the chain colour through on a frame without a submitted
			 * atmosphere, the stars draw nothing on a frame without a star field, the glints nothing without a lit
			 * source, the water volume passes the chain colour through while the near plane stands clear of the water. An
			 * application that filed its own occupant of a slot is left alone.
			 * `Core/Graphics/PostProcessing/Clouds/Enabled = false`,
			 * `Core/Graphics/PostProcessing/AerialPerspective/Enabled = false`,
			 * `Core/Graphics/PostProcessing/Stars/Enabled = false`,
			 * `Core/Graphics/PostProcessing/LightGlints/Enabled = false` and
			 * `Core/Graphics/PostProcessing/WaterVolume/Enabled = false` decline the filings, read once.
			 * @note ⚠️ RENDER THREAD, once per frame, AFTER Renderer::renderSkyAtmosphere() and BEFORE
			 * syncSlotSelection().
			 * @param clouds A pointer to the scene's media, nullptr when it holds none and announced none.
			 * @param physicalSky Whether this frame submitted the scene's physical sky (Renderer::frameSkyAtmosphere()).
			 * @param starField Whether that sky draws a star catalogue this frame (Renderer::frameStarField()).
			 * @param lightGlints Whether a light of the scene publishes a visible source (Scenes::LightSet::hasVisibleSource()).
			 * @param declaredWater Whether the scene's sea declares its water (Scenes::SeaLevelInterface::waterMedium()).
			 * @param renderer A reference to the graphics renderer.
			 * @return bool Whether the effect set changed (the pipeline must be reconfigured: the new
			 * occupant brings its G-buffer requirements).
			 */
			[[nodiscard]]
			bool syncSceneEffects (const Scenes::MediumVolumeSet * clouds, bool physicalSky, bool starField, bool lightGlints, bool declaredWater, Renderer & renderer) noexcept;

			/**
			 * @brief Removes an effect from the chain.
			 * @param effect A shared pointer to the effect.
			 */
			void removeEffect (const std::shared_ptr< IndirectPostProcessEffect > & effect) noexcept;

			/**
			 * @brief Synchronizes the CAMERA-DRIVEN photographic effects with the active camera.
			 * @note Physical camera contract: the camera declares its photographic behaviour
			 * (enableDepthOfField()/enableHDR()); this call (de)materializes the matching effects
			 * at the END of the chain, in canonical order (DepthOfField, then VeilingGlare, then ToneMapping last).
			 * Scene effects (GI, AO, fog...) added by the application are left untouched.
			 * Called by the Renderer once per frame, on the render thread; removed effects are
			 * retired through the deferred destructor (frames-in-flight safety).
			 * @param camera The scene's active camera (nullptr = no photographic effects).
			 * @param renderer A reference to the graphics renderer.
			 * @return bool Whether the effect set changed (the pipeline must be reconfigured).
			 */
			[[nodiscard]]
			bool syncCameraEffects (const Scenes::Component::Camera * camera, Renderer & renderer) noexcept;

			/**
			 * @brief Wires the producer/consumer pairings BETWEEN slots, once per frame.
			 * @note RENDER THREAD, before the chain is recorded. Idempotent and cheap (two slot
			 * lookups): it is called unconditionally rather than on a change, because the state
			 * it mirrors — which occupant of a slot is enabled, and whether it is created —
			 * changes without going through `addEffect()`/`removeEffect()`.
			 *
			 * Today it wires ONE pairing, the ambient-occlusion lane
			 * (@ref IndirectPostProcessEffect::providesOcclusionLane): the enabled
			 * `IndirectDiffuse` occupant reduces the occlusion in its own trace loop, for free,
			 * and the enabled `AmbientOcclusion` occupant reads it instead of re-casting the
			 * same rays. ⚠️ It also DISARMS both sides when the pairing is not possible, which is
			 * what keeps the consumer's standalone path alive and forbids a stale lane pointer
			 * from outliving a frame.
			 *
			 * ⚠️ The VeilingGlare → ToneMapping pairing does NOT live here: those two are camera-owned,
			 * materialized together by syncCameraEffects(), and their pairing is baked into the
			 * tone mapping's pipeline variant at create() time rather than refreshed per frame.
			 * @note The CLOUD TRANSMITTANCE pairing (Sep 2026): the enabled Clouds occupant hands its
			 * view transmittance to the enabled VolumetricLight and LensFlare occupants, while the
			 * scene holds clouds — the very condition under which the executor runs the producer,
			 * so a consumer never reads a transmittance nobody wrote this frame.
			 * @note The MEDIA LAYER pairing (Dec 2026): the enabled LocalMedia occupant learns which Fog occupant
			 * may lay its media at their own distance (IndirectPostProcessEffect::MediaLayer).
			 * @param clouds The scene's clouds, or nullptr.
			 */
			void syncSlotPairings (const Scenes::MediumVolumeSet * clouds) const noexcept;

			/**
			 * @brief Returns how far the grid of the air must go for the sprites of a view (AirGrid) [RENDER THREAD].
			 * @param frameView A reference to the view.
			 * @param medium A pointer to the participating medium of the scene, null when it declares none.
			 * @return float In metres of depth. 0 when no enabled effect lays any air over the picture: the sprites need none.
			 */
			[[nodiscard]]
			float airReach (const FrameView & frameView, const Scenes::AtmosphericMedium * medium) const noexcept;

			/**
			 * @brief Tells the air the enabled effects lay over the surfaces on a frame [RENDER THREAD].
			 * @param frame A reference to what the frame offers.
			 * @return AirDescription Without fog nor haze when none lays any.
			 */
			[[nodiscard]]
			AirDescription describeAir (const AirFrame & frame) const noexcept;

			/**
			 * @brief Gathers the smoke which casts a shadow on a frame [RENDER THREAD].
			 * @note Asked to the occupant of the LocalMedia slot which drew the frame before: this one has not chosen its own yet.
			 * @param volumes A reference to the media of the scene.
			 * @param frameView A reference to the main view of the frame.
			 * @return SmokeShadowSource
			 */
			[[nodiscard]]
			SmokeShadowSource prepareSmokeShadow (const Scenes::MediumVolumeSet & volumes, const FrameView & frameView) const noexcept;

			/**
			 * @brief Records what writes the smoke prepared on this frame [RENDER THREAD].
			 * @pre Called before anything changes the occupants of the slots (syncSceneEffects()).
			 * @param commandBuffer A reference to the frame's command buffer, outside any render pass.
			 */
			void recordSmokeShadow (const Vulkan::CommandBuffer & commandBuffer) const noexcept;

			/**
			 * @brief Records what the occupant of the LocalMedia slot prepares ahead, before anything burns too [RENDER THREAD].
			 * @pre Called before anything changes the occupants of the slots (syncSceneEffects()).
			 * @param commandBuffer A reference to the frame's command buffer, outside any render pass.
			 * @param volumes A reference to the media of the scene.
			 */
			void recordMediaAhead (const Vulkan::CommandBuffer & commandBuffer, const Scenes::MediumVolumeSet & volumes) const noexcept;

			/**
			 * @brief Returns the camera-materialized tone mapping effect, or nullptr.
			 * @note For readers of its metered values (the overlay panel): RENDER THREAD only,
			 * inside the frame scope — the instance is (de)materialized by syncCameraEffects()
			 * on that same thread, once per frame.
			 * @return std::shared_ptr< Effects::Camera::ToneMapping >
			 */
			[[nodiscard]]
			std::shared_ptr< Effects::Camera::ToneMapping > cameraToneMapping () const noexcept;

			/**
			 * @brief Returns the camera-materialized depth of field effect, or nullptr.
			 * @note Same RENDER THREAD / frame scope contract as cameraToneMapping(); the panel
			 * reads its metered focus distance through this.
			 * @return std::shared_ptr< Effects::Camera::DepthOfField >
			 */
			[[nodiscard]]
			std::shared_ptr< Effects::Camera::DepthOfField > cameraDepthOfField () const noexcept;

			/**
			 * @brief Appends a DISPLAY effect, compiled into the final fullscreen pass.
			 * @note Display effects (anti-aliasing, sharpening) are display-referred and
			 * single-pass by nature: instead of paying a render pass + render target each,
			 * they generate GLSL into the final post-process shader, BEFORE the camera's
			 * lens effects (film grain or scanlines must not be sharpened). An effect
			 * that overrides the fragment fetching (FXAA, FXAASharpen) starts a pass of its own when
			 * others come before it (PostProcessor::prepareDirectPostProcessEffects()).
			 * @param effect A shared pointer to the display effect.
			 */
			void
			addDisplayEffect (std::shared_ptr< DirectPostProcessEffect > effect) noexcept
			{
				if ( effect != nullptr )
				{
					m_displayEffects.emplace_back(std::move(effect));
				}
			}

			/**
			 * @brief Returns the display effect list (final-pass compiled effects).
			 * @return const DirectEffectList &
			 */
			[[nodiscard]]
			const DirectEffectList &
			displayEffects () const noexcept
			{
				return m_displayEffects;
			}

			/**
			 * @brief Returns whether the stack has any display effects.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasDisplayEffects () const noexcept
			{
				return !m_displayEffects.empty();
			}

			/**
			 * @brief Returns whether the stack holds ANY effect, indirect or direct.
			 * @note The question an owner asks before creating and installing a stack: an empty
			 * one is not worth a render target, and a stack holding only DISPLAY effects is not
			 * empty — those are folded into the final swap-chain shader and would be dropped by
			 * the narrower @ref hasEffects().
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasAnyEffect () const noexcept
			{
				return this->hasEffects() || this->hasDisplayEffects();
			}

			/**
			 * @brief Clears the entire effect chain.
			 */
			void clearEffects () noexcept;

			/**
			 * @brief Returns the effect chain.
			 * @return const std::vector< std::shared_ptr< IndirectPostProcessEffect > > &
			 */
			[[nodiscard]]
			const std::vector< std::shared_ptr< IndirectPostProcessEffect > > &
			effects () const noexcept
			{
				return m_orderedEffects;
			}

			/**
			 * @brief Returns whether the stack has any effects.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasEffects () const noexcept
			{
				return !m_orderedEffects.empty();
			}

			/**
			 * @brief Returns whether an ENABLED scene-reflection provider (SSR, RTR) is in
			 * the chain.
			 * @note Read by the Renderer to suspend the continuous reflection probes while a
			 * traced reflection covers the same job (reflection cost ladder).
			 * @return bool
			 */
			[[nodiscard]]
			bool hasEnabledReflectionProvider () const noexcept;

			/**
			 * @brief Returns whether an ENABLED indirect-diffuse provider (RTGI) that CAN RUN in this frame is in the
			 * chain.
			 * @note The scene hands the diffuse IBL leg over to that effect — see
			 * PostProcessEffect::providesIndirectDiffuse() for the ownership contract. "Can run" is canOccupantRun(),
			 * the gate the executor records with: claiming the indirect diffuse for an effect that draws nothing would
			 * leave the frame with no diffuse sky at all.
			 * @note RENDER THREAD, as every walk of the ordered chain: this thread rebuilds it and enables its effects.
			 * The renderer publishes the answer to the scene once per frame
			 * (Scenes::Scene::publishIndirectDiffuseProvider()); the logic thread reads that, never this.
			 * @param capabilities What the frame about to be recorded offers the occupants.
			 * @return bool
			 */
			[[nodiscard]]
			bool hasEnabledIndirectDiffuseProvider (const FrameCapabilities & capabilities) const noexcept;

			/**
			 * @brief Returns whether an ENABLED effect sits in a pre-translucency slot.
			 * @note Read by the Renderer to decide whether the frame is cut in two around the
			 * TranslucentGB pass (see EffectSlot::isPreTranslucencySlot()). A frame with no such
			 * effect, or no translucent grab-pass object, runs the whole chain once, as before.
			 * @return bool
			 */
			[[nodiscard]]
			bool hasEnabledPreTranslucencyEffect () const noexcept;

			/**
			 * @brief Creates GPU resources for all effects.
			 * @param width The framebuffer width.
			 * @param height The framebuffer height.
			 * @return bool
			 */
			[[nodiscard]]
			bool createAll (uint32_t width, uint32_t height) const noexcept;

			/**
			 * @brief Destroys GPU resources for all effects.
			 */
			void destroyAll () const noexcept;

			/**
			 * @brief Recreates GPU resources after a resize.
			 * @param width The new framebuffer width.
			 * @param height The new framebuffer height.
			 * @return bool
			 */
			[[nodiscard]]
			bool resizeAll (uint32_t width, uint32_t height) const noexcept;

			/**
			 * @brief Returns whether any effect in the stack requires HDR input.
			 * @return bool
			 */
			[[nodiscard]]
			bool requiresHDR () const noexcept;

			/**
			 * @brief Returns whether any effect in the stack requires depth input.
			 * @return bool
			 */
			[[nodiscard]]
			bool requiresDepth () const noexcept;

			/**
			 * @brief Returns whether any effect in the stack requires normals input.
			 * @return bool
			 */
			[[nodiscard]]
			bool requiresNormals () const noexcept;

			/**
			 * @brief Returns whether any effect in the stack requires material properties input.
			 * @return bool
			 */
			[[nodiscard]]
			bool requiresMaterialProperties () const noexcept;

			/**
			 * @brief Returns whether any effect in the stack requires albedo input.
			 * @note Albedo implies normals and material properties (fixed MRT order).
			 * @return bool
			 */
			[[nodiscard]]
			bool requiresAlbedo () const noexcept;

			/**
			 * @brief Returns whether any effect in the stack requires the velocity buffer (motion vectors).
			 * @note Velocity implies the full MRT chain before it (fixed MRT order).
			 * @return bool
			 */
			[[nodiscard]]
			bool requiresVelocity () const noexcept;

			/**
			 * @brief Returns whether any effect in the stack needs the light of the blended sprites apart from the surface behind them.
			 * @note Implies the full MRT chain before it (fixed MRT order).
			 * @return bool
			 */
			[[nodiscard]]
			bool requiresSpriteLight () const noexcept;

			/**
			 * @brief Returns whether any effect in the stack requires the scene light set.
			 * @return bool
			 */
			[[nodiscard]]
			bool requiresLightSet () const noexcept;

			/**
			 * @brief Returns whether any ENABLED effect in the stack requires the sub-pixel projection jitter (TAA).
			 * @note The Renderer polls this once per rendered frame to drive the Halton jitter sequence.
			 * ⚠️ Enabled, not resident: a TAA switched off by selection must take its jitter with it,
			 * or the frame keeps shimmering with nothing left to resolve it (fixed 2026-09-13).
			 * @return bool
			 */
			[[nodiscard]]
			bool requiresJitter () const noexcept;

			/**
			 * @brief Stores the diagnostics of the frame this stack was rendered in (overflow census, tone mapper metering).
			 * @note RENDER THREAD, once per rendered frame (Renderer::publishFrameDiagnostics()). A copy, behind a mutex:
			 * the console reads it from the main thread without touching any render-thread state.
			 * @param diagnostics The frame's diagnostics.
			 */
			void publishFrameDiagnostics (const FrameDiagnostics & diagnostics) noexcept;

			/**
			 * @brief Returns a copy of the diagnostics of the last frame this stack was rendered in.
			 * @note ANY THREAD. Default-constructed (renderedFrame 0) until the stack was rendered once.
			 * @return FrameDiagnostics
			 */
			[[nodiscard]]
			FrameDiagnostics frameDiagnostics () const noexcept;

		private:

			/** @copydoc EmEn::Console::ControllableTrait::onRegisterToConsole. */
			void onRegisterToConsole () noexcept override;

			/**
			 * @brief Materializes an occupant's GPU resources, latching a failure.
			 * @note ⚠️ RENDER THREAD — syncSlotSelection() and the filing of a scene-driven effect only.
			 * @param effect A reference to the effect.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool Whether it holds its resources; what it builds in the background may not be there yet (syncReadiness()).
			 */
			[[nodiscard]]
			static bool materializeOccupant (IndirectPostProcessEffect & effect, Renderer & renderer) noexcept;

			/**
			 * @brief Asks an effect whether what it builds in the background is there, and records the answer for the frame.
			 * @note ⚠️ RENDER THREAD — syncSlotSelection(), for every effect which holds its resources, and materializeOccupant(). A build which
			 * failed is latched, like a creation which failed.
			 * @param effect A reference to the effect, which holds its resources.
			 */
			static void syncReadiness (IndirectPostProcessEffect & effect) noexcept;

			/**
			 * @brief Files the pass of the local media, unless it is there already or the settings decline what the scene holds.
			 * @note ⚠️ RENDER THREAD — syncSceneEffects() only.
			 * @param renderer A reference to the graphics renderer.
			 * @param holdsClouds Whether the scene holds a cloud.
			 * @param holdsCombustion Whether the scene holds something which burns.
			 * @return bool Whether it was filed.
			 */
			[[nodiscard]]
			bool fileLocalMediaEffect (Renderer & renderer, bool holdsClouds, bool holdsCombustion) noexcept;

			/**
			 * @brief Files the aerial perspective, unless the application filed its own or the settings decline it.
			 * @note ⚠️ RENDER THREAD — syncSceneEffects() only.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool Whether it was filed.
			 */
			[[nodiscard]]
			bool fileAerialPerspectiveEffect (Renderer & renderer) noexcept;

			/**
			 * @brief Files the water volume, unless the application filed its own or the settings decline it.
			 * @note ⚠️ RENDER THREAD — syncSceneEffects() only.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool Whether it was filed.
			 */
			[[nodiscard]]
			bool fileWaterVolumeEffect (Renderer & renderer) noexcept;

			/**
			 * @brief Files the star field, unless the application filed its own or the settings decline it.
			 * @note ⚠️ RENDER THREAD — syncSceneEffects() only.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool Whether it was filed.
			 */
			[[nodiscard]]
			bool fileStarFieldEffect (Renderer & renderer) noexcept;

			/**
			 * @brief Files the light glints, unless the application filed its own or the settings decline it.
			 * @note ⚠️ RENDER THREAD — syncSceneEffects() only.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool Whether it was filed.
			 */
			[[nodiscard]]
			bool fileLightGlintsEffect (Renderer & renderer) noexcept;

			/**
			 * @brief Disables every occupant of a slot — the concept is switched off.
			 * @note ⚠️ RENDER THREAD — syncSlotSelection() only.
			 * @param slot The slot.
			 */
			void disableSlotOccupants (EffectSlot slot) const noexcept;

			/**
			 * @brief Resolves the occupant a slot effectively runs in the frame about to be recorded: the selected one
			 * when it can run, otherwise the first sibling that can (the automatic lane fallback), or none.
			 * @note ⚠️ RENDER THREAD — syncSlotSelection() only. Counts the frames the selected occupant stalls
			 * (FallbackGraceFrames).
			 * @param slot The slot.
			 * @param capabilities What the frame offers the occupants.
			 * @return std::optional< std::shared_ptr< IndirectPostProcessEffect > > No value while the selected occupant
			 * is given its grace period: the slot keeps what it had. A null pointer: nothing can run in the slot.
			 */
			[[nodiscard]]
			std::optional< std::shared_ptr< IndirectPostProcessEffect > > resolveEffectiveOccupant (EffectSlot slot, const FrameCapabilities & capabilities) noexcept;

			/**
			 * @brief Makes an occupant the one a slot runs: materializes it when needed, enables it (which disables its
			 * siblings), or switches the slot off, and records what the console reports as running.
			 * @note ⚠️ RENDER THREAD — syncSlotSelection() only. The single site where a chain effect is enabled.
			 * @param slot The slot.
			 * @param effective The occupant resolved for the frame, a null pointer to switch the slot off.
			 * @param renderer A reference to the graphics renderer.
			 */
			void applyEffectiveOccupant (EffectSlot slot, const std::shared_ptr< IndirectPostProcessEffect > & effective, Renderer & renderer) noexcept;

			/**
			 * @brief Applies the scene-effects bypass to a multi-occupant slot (Custom).
			 * @note ⚠️ RENDER THREAD — syncSlotSelection() only. Such a slot has no selection: its
			 * members all run, each with its own enabled flag. Bypassing switches off the ones that are
			 * on and remembers them; lifting the bypass switches exactly those back on, so a member the
			 * application had switched off itself stays off.
			 * @param slot The slot.
			 * @param bypassed Whether the scene effects are bypassed this frame.
			 */
			void syncMultiOccupantBypass (EffectSlot slot, bool bypassed) noexcept;

			/**
			 * @brief Rebuilds the flat, slot-ordered view the chain executor walks.
			 * @note Rebuilt on every mutation rather than assembled on demand: it is read once
			 * per frame and mutated a handful of times per scene.
			 */
			void rebuildOrderedEffects () noexcept;

			/** @brief The occupants of each concept, indexed by EffectSlot. */
			std::array< std::vector< std::shared_ptr< IndirectPostProcessEffect > >, EffectSlotCount > m_slots;
			/** @brief The occupant the OWNER selected per slot, as an index into m_slots, -1 for none.
			 * @note Atomic because the two ends sit on two threads: the console writes it on the
			 * main thread, syncSlotSelection() reads it on the render thread. An index rather than
			 * a pointer so the write stays a single lock-free store, and removeEffect() is the one
			 * place that has to repair it. */
			std::array< std::atomic< int8_t >, EffectSlotCount > m_selectedOccupant;
			/** @brief The occupant the last sync actually enabled per slot, -1 for none.
			 * @note Written by the render thread, read by the console on the main thread — the
			 * mirror image of m_selectedOccupant, and the only honest way to report a fallback. */
			std::array< std::atomic< int8_t >, EffectSlotCount > m_effectiveOccupant;
			/** @brief Consecutive frames the selected occupant of a slot could not run.
			 * @note RENDER THREAD only — read and written by syncSlotSelection() alone, hence a
			 * plain integer where its two neighbours are atomic. */
			std::array< uint16_t, EffectSlotCount > m_selectionStallFrames{};
			/** @brief The lane the lighting family was last switched to as a whole, std::nullopt = off.
			 * @note MAIN THREAD only (console, key handlers, install) — the render thread reads the
			 * per-slot selection, never this. */
			std::optional< LightingLane > m_lightingLane;
			/** @brief The per-concept gate: is this concept switched ON ? Indexed by EffectSlot.
			 * @note MAIN THREAD only, like m_lightingLane. Filled with true in the constructor so a
			 * slot an application populates by hand behaves as it always did; installLightingFamily()
			 * overwrites the four lighting concepts from their settings. A lane switch reads it and
			 * never writes it — that is the whole point of it. */
			std::array< bool, EffectSlotCount > m_conceptEnabled{};
			/** @brief The slot table flattened in EffectSlot order — THE chain order. */
			std::vector< std::shared_ptr< IndirectPostProcessEffect > > m_orderedEffects;
			/* Display effects (AA, sharpening): no GPU resources of their own, they are
			 * compiled into the final fullscreen pass shader before the camera lens effects. */
			DirectEffectList m_displayEffects;
			/* Camera-driven photographic effects (physical camera contract). Kept aside to
			 * distinguish them from the application/scene effects inside m_effects. */
			std::shared_ptr< IndirectPostProcessEffect > m_cameraDepthOfField;
			std::shared_ptr< IndirectPostProcessEffect > m_cameraMotionBlur;
			std::shared_ptr< IndirectPostProcessEffect > m_cameraGlare;
			std::shared_ptr< IndirectPostProcessEffect > m_cameraToneMapping;
			/* The diagnostics of the last frame this stack was rendered in: written by the render thread, read by the
			 * console (getStatus). Guarded by m_frameDiagnosticsAccess. */
			mutable Base::Mutex m_frameDiagnosticsAccess;
			FrameDiagnostics m_frameDiagnostics EMEN_GUARDED_BY(m_frameDiagnosticsAccess);
			/* The members of the multi-occupant Custom slot the scene-effects bypass switched off, to
			 * switch exactly those back on when it is lifted. RENDER THREAD (syncSlotSelection()). */
			std::vector< std::shared_ptr< IndirectPostProcessEffect > > m_bypassedMultiOccupants;
			/* The scene-driven pass of the local media was considered (filed, or declined by the settings): the decision is
			 * taken once per family, on the first frame the scene holds a cloud, or something which burns. RENDER THREAD. */
			bool m_cloudsResolved{false};
			bool m_combustionResolved{false};
			bool m_aerialPerspectiveResolved{false};
			bool m_starFieldResolved{false};
			bool m_lightGlintsResolved{false};
			bool m_waterVolumeResolved{false};
			/* The scene-effects bypass (bypassSceneEffects()): written on the main thread, read by
			 * syncSlotSelection() on the render thread. */
			std::atomic< bool > m_sceneEffectsBypassed{false};
	};
}
