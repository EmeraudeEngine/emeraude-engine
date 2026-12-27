/*
 * src/Graphics/EffectSlot.hpp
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

namespace EmEn::Graphics
{
	/**
	 * @brief The ordered CONCEPTS a framebuffer post-process effect can occupy.
	 * @note ⚠️⚠️ THE DECLARATION ORDER OF THIS ENUM IS THE RENDER ORDER OF THE CHAIN, and it is
	 * the ONLY thing that decides it. `PostProcessStack` stores its effects per slot and walks
	 * the slots in this order, so the order in which an application ADDS its effects has no
	 * effect whatsoever. This replaces an insertion-ordered vector where the chain order was a
	 * property of the call sequence — twelve scenes each restating it by hand, three of them
	 * differently, and no way to be wrong loudly.
	 * @note A slot is a CONCEPT, not a class: `RTR` and `SSR` are two implementations of
	 * `Reflections` and can never both be live, which the stack now enforces instead of
	 * documenting.
	 */
	enum class EffectSlot : uint8_t
	{
		/**
		 * @brief NOT a chain member: a reusable COMPONENT owned by an effect.
		 * @note `GIDenoiser`, `DenoisePass` and `CombinePass` inherit the effect base for its
		 * pipeline helpers (descriptor layouts, per-frame sets, fullscreen pipelines) while
		 * being owned BY an effect, never filed into a stack. They answer this so the base can
		 * keep `slot()` pure virtual — an effect that forgets to state where it belongs must not
		 * compile — and `PostProcessStack::addEffect()` refuses this slot loudly.
		 */
		Internal,

		/* ---- Scene effects (linear HDR), declared by the application ---- */

		/**
		 * @brief Fine-detail depth-derived shadowing (ContactShadows).
		 * @note FIRST of the scene phase (moved here Sep 2026), for the mirror of the reason the
		 * ambient occlusion is last: a combine group applies its members onto ONE running
		 * `em_Color` in slot order, so the position decides WHICH light term a multiply reaches.
		 * A contact shadow is an occlusion of the DIRECT light — its ray is cast toward the light
		 * source — so it must land while `em_Color` still holds the raster output alone.
		 * ⚠️ This paragraph claimed until Sep 2026 that the ray "marches the depth buffer". It does
		 * not: `ContactShadows` is a `rayQueryEXT` against the TLAS, hence its
		 * `requiresRayTracing()`. The conclusion above survives the correction — it holds for any
		 * occlusion of the direct light, however the ray is cast — but the mechanism stated was
		 * false, and a false premise in a justification is what the next reader builds on. The
		 * genuinely depth-marching sibling is `SSContactShadows` (Sep 2026), a separate effect
		 * filling the same slot in the screen-space lane. Sitting after the three indirect terms, its snippet (`em_Color.rgb *= shadow`)
		 * also darkened the indirect diffuse and the reflections, which no light transport
		 * justifies: a surface in contact shadow still receives bounced light.
		 * @note It is a PRE-TRANSLUCENCY slot for the same reason (@ref isPreTranslucencySlot):
		 * on a cut frame the indirect diffuse runs BEFORE the TranslucentGB pass, so anything that
		 * must precede it has to run in that half too — declared earlier in this enum but left out
		 * of the pre-translucency set, it would still have run after it on every scene with glass.
		 */
		ContactShadows,

		/**
		 * @brief Indirect diffuse light: RTGI or SSGI.
		 * @note FIRST, and this is a correctness requirement rather than a preference: the
		 * reflection slot below SAMPLES THE CHAIN COLOUR to fetch what a reflected ray sees
		 * (`readsChainColorUpstream()`), so the indirect diffuse must already be composited or
		 * every screen-space reflection shows an unlit world. Since the indirect-diffuse
		 * OWNERSHIP contract (Aug 2026) an enabled RTGI also switches the raster's own ambient
		 * IBL leg off, so a reflection sampled before it would carry no sky light at all.
		 */
		IndirectDiffuse,

		/**
		 * @brief Scene reflections: RTR or SSR.
		 * @note Reads the chain colour — everything that lights the surfaces it reflects must
		 * come before it.
		 */
		Reflections,

		/**
		 * @brief Ambient occlusion: RTAO or SSAO.
		 * @note LAST of the three indirect terms, and the position is load-bearing in BOTH
		 * directions. The members of a combine group emit their snippets into ONE generated pass
		 * in slot order, and this one is a global multiply (`em_Color.rgb *= ao`): everything
		 * BEFORE it is attenuated, everything after is not.
		 * ⚠️ Placed before the indirect diffuse it occluded the DIRECT light and left the GI it
		 * exists to occlude untouched. Placed before the reflections it stopped attenuating them,
		 * and traced reflections came out at full strength inside creases and occluded corners —
		 * big bright patches, owner-reported on Sponza the day the slots landed. Here it catches
		 * the direct light, the indirect diffuse AND the reflections, which is what a global
		 * occlusion multiplier is for (same choice as UE4).
		 */
		AmbientOcclusion,

		/**
		 * @brief The AERIAL PERSPECTIVE of a physical sky (AerialPerspective, Oct 2026): the distance haze of the same
		 * atmosphere the sky is drawn from, `scene · T + L` per pixel from the sky's froxel volume (Hillaire 2020).
		 * @note A SCENE-DRIVEN slot, like the clouds: filed by `PostProcessStack::syncSceneEffects()` the frame the
		 * scene's background is a `Renderable::DynamicSkyResource`; a pass-through without one (owner decisions
		 * 2026-10-25: it owns the distance haze under a dynamic sky, the Fog slot keeps the LOCAL medium).
		 * @note AFTER the geometry (translucents included, at the depth they wrote: the fog's rule) and BEFORE the
		 * clouds and the fog: a cloud and a local medium composite over an aerial-perspective scene.
		 */
		AerialPerspective,

		/**
		 * @brief The participating media placed in the world as entities: the volumetric clouds (VolumetricMedia, Sep 2026).
		 * @note A SCENE-DRIVEN slot: its occupant is filed and materialized by
		 * `PostProcessStack::syncSceneEffects()` the frame the scene holds its first
		 * `Component::CloudVolume` — an application never adds it, and a scene without clouds pays
		 * nothing (owner decision, 2026-09-24: "placing a cloud is enough").
		 * @note It composites `scene · T + L` inside its own pass, like VolumetricScattering, so it
		 * emits no combine snippet, and it PUBLISHES that T (a second render target) for the light
		 * shafts and the lens flare, which run after it.
		 * @note ⚠️ BEFORE the fog, yet the fog of a medium is the one of ITS distance (owner decision 2026-12-27): while the Fog
		 * occupant runs, L and T are handed to it apart, with where they stand, and it is the fog which lays them
		 * (IndirectPostProcessEffect::MediaLayer). Until then a smoke was fogged as the wall behind it. Not placed AFTER the
		 * fog: the light shafts need T before them, and the fog after them.
		 */
		LocalMedia,

		/**
		 * @brief Light shafts (VolumetricLight).
		 * @note BEFORE the fog (moved Sep 2026). Its combine snippet is a pure add and its passes
		 * never sample the chain, so it is order-insensitive against the other OVERLAY effects —
		 * but not against the fog, which is a `mix()` toward the medium colour, i.e. an extinction.
		 * Added after it, a shaft escaped the very medium it is scattered by and came out at full
		 * intensity over a fogged background. Added before it, the fog attenuates it like anything
		 * else at that depth.
		 * @note ⚠️ AFTER the clouds (owner decision, 2026-09-24): its occlusion mask multiplies the
		 * sky it finds in the depth buffer by the clouds' view transmittance, which the cloud pass
		 * writes this frame (the cloud transmittance pairing, PostProcessStack::syncSlotPairings()).
		 * Before that, the clouds wrote no depth and the shafts shone straight through them. The
		 * price: it no longer shares the combine group of the indirect terms — one more generated
		 * full-res pass. A shaft is no longer attenuated by a cloud in front of it; it can no
		 * longer START behind one, which is what shows.
		 */
		VolumetricLight,

		/**
		 * @brief Participating medium (AtmosphericFog, VolumetricScattering).
		 * @note It also lays the media of the LocalMedia slot, each pixel at its own distance.
		 */
		Fog,

		/**
		 * @brief The WATER between the eye and what it sees, when the eye is under the sea (WaterVolume, Nov 2026):
		 * `scene · T + L` over the path in the water, T and L from the water the scene's sea declares
		 * (Scenes::WaterMedium, engine item underwater-view).
		 * @note A SCENE-DRIVEN slot, like the clouds: filed by `PostProcessStack::syncSceneEffects()` the first frame
		 * the scene's sea declares its water (owner decision 2026-11-23: a sea that declares its water is enough); a
		 * pass-through on every frame whose near plane stands clear of the water.
		 * @note LAST of the media: the water is the medium nearest to the eye, and everything behind it — the surface
		 * seen from below, the air's own effects beyond it — reaches the eye through it. AFTER the translucent pass,
		 * like the fog: the sea surface wrote its depth, which is where the path in the water ends when the eye looks
		 * up.
		 */
		WaterVolume,

		/**
		 * @brief Application-defined effects with no engine concept.
		 * @note The ONLY slot that holds several effects at once, in their order of addition. An
		 * effect landing here is an extension point, not a mistake — but a concept the engine
		 * knows must NEVER be filed here, or the guarantees above stop applying to it.
		 */
		Custom,

		/**
		 * @brief Temporal anti-aliasing (TAA).
		 * @note Closes the scene phase: it resolves the fully composited HDR image against the
		 * previous frame, so anything that adds light must already have run.
		 */
		TemporalAA,

		/**
		 * @brief The stars of a physical sky (StarField, Oct 2026): the catalogue's points, each a footprint carrying
		 * its illuminance, seen through the atmosphere, on the sky pixels only (graphics doc 42 § "The stars").
		 * @note A SCENE-DRIVEN slot, like the aerial perspective: filed by `PostProcessStack::syncSceneEffects()` the
		 * frame the physical sky draws a star catalogue.
		 * @note ⚠️ AFTER the temporal anti-aliasing (owner decision 2026-10-25), drawn with the UNJITTERED projection:
		 * a star is smaller than a pixel, and a temporal resolve smears a sub-pixel point that the jitter moves every
		 * frame into a dim blur — or rejects it as an outlier. BEFORE the camera's optics: the defocus, the motion blur
		 * and the glare spread a star like any other point of light.
		 */
		Stars,

		/**
		 * @brief The visible SOURCES of the point and spot lights (LightGlints, Oct 2026): each a footprint of at least
		 * 0.7 px carrying the source's light toward the camera, so that a lamp's lens smaller than a pixel neither
		 * flickers nor vanishes (graphics doc 43).
		 * @note A SCENE-DRIVEN slot: filed by `PostProcessStack::syncSceneEffects()` the first frame a light of the scene
		 * declares a visible source (Scenes::Component::AbstractLightEmitter::setVisibleSourceArea()).
		 * @note AFTER the temporal anti-aliasing, drawn with the UNJITTERED projection, BEFORE the camera's optics —
		 * the stars' reasons: a temporal resolve rejects a sub-pixel highlight, the glare spreads a glint like any
		 * point of light.
		 */
		LightGlints,

		/* ---- Photographic effects (HDR resolve), materialized by the ACTIVE CAMERA ---- */

		/**
		 * @brief Optical defocus (DepthOfField).
		 * @warning ⚠️ The four slots below belong to `PostProcessStack::syncCameraEffects()`,
		 * which mirrors the camera's own switches. An application NEVER adds them by hand: the
		 * stack owns their lifetime and rebuilds them when the camera changes.
		 */
		DepthOfField,

		/** @brief The smear of the exposure duration (MotionBlur), on the image the optics formed. */
		MotionBlur,

		/**
		 * @brief Ghosts reflected BETWEEN the lens elements (LensFlare). Reads the chain colour.
		 * @note Moved out of the scene phase (Sep 2026). A flare is formed in the OPTICS, not in
		 * the scene, and it is locked to the SCREEN, not to the world: sitting before the temporal
		 * anti-aliasing it was reprojected along the scene's motion vectors like scene content and
		 * smeared as soon as the camera moved. Here it is produced after the resolve, so nothing
		 * accumulates it, and it feeds the glare below — a bright ghost veils the lens like any
		 * other bright thing.
		 * @warning It is NOT a camera-owned slot (@ref isCameraEffectSlot): the application still
		 * adds it with `addEffect()`. That predicate is an explicit set for exactly this reason.
		 */
		LensFlare,

		/** @brief Veiling glare scattered INSIDE the lens (VeilingGlare), before the sensor responds. */
		Glare,

		/** @brief The sensor response, HDR to display-referred (ToneMapping). Closes the chain. */
		ToneMapping,

		/* ---- Post-tone-mapping framebuffer effects (LDR, display-referred) ---- */

		/**
		 * @brief Framebuffer effects that MUST see display-referred values.
		 * @note Reserved: the LDR effects in service today (FXAA, Sharpen, FXAASharpen) are
		 * DIRECT effects and live in the stack's separate display list. A framebuffer effect
		 * that needs LDR input belongs here — running antialiasing or sharpening on linear HDR
		 * produces severe posterization and halo streaks (observed live on Sponza, Jul 2026).
		 */
		PostToneMapping
	};

	/** @brief The number of slots, hence the size of the stack's slot table. */
	constexpr auto EffectSlotCount{static_cast< size_t >(EffectSlot::PostToneMapping) + 1UL};

	/**
	 * @brief Returns whether a slot runs BEFORE the translucent grab-pass objects are drawn.
	 * @note ⚠️ THE FRAME IS CUT IN TWO around the TranslucentGB pass when the frame contains such
	 * objects (Renderer::renderFrameWithInternal). The indirect DIFFUSE must be composited into
	 * the scene colour BEFORE the material grab pass copies it, or nothing seen THROUGH a glass
	 * ever receives it — and since the indirect-diffuse ownership contract switched the raster's
	 * own IBL leg off under RTGI, "nothing" meant nothing at all (measured on the watch dial,
	 * Aug 2026). ONLY the indirect diffuse moves forward: the ambient occlusion must stay after
	 * the reflections (its snippet is a global multiply — placed before them it stopped
	 * attenuating them, the owner-reported bright patches), and the reflections stay after the
	 * translucent pass so a water surface keeps its SSR/RTR through its G-buffer footprint.
	 * @note ContactShadows joined the set in Sep 2026, not because a glass needs them, but
	 * because the SLOT ORDER alone does not survive the cut: declared before the indirect
	 * diffuse yet left out of this set, it would still have been recorded AFTER it on every
	 * scene holding a grab-pass material — the two halves are two separate walks of the
	 * table, and this predicate is what assigns a slot to a half.
	 * @param slot The slot.
	 * @return bool
	 */
	[[nodiscard]]
	constexpr
	bool
	isPreTranslucencySlot (EffectSlot slot) noexcept
	{
		return slot == EffectSlot::ContactShadows || slot == EffectSlot::IndirectDiffuse;
	}

	/**
	 * @brief Returns whether a slot may be filed into a stack at all.
	 * @param slot The slot.
	 * @return bool
	 */
	[[nodiscard]]
	constexpr
	bool
	isChainSlot (EffectSlot slot) noexcept
	{
		return slot != EffectSlot::Internal;
	}

	/**
	 * @brief Returns whether a slot belongs to the camera's photographic chain.
	 * @note Those slots are filled by PostProcessStack::syncCameraEffects() alone.
	 * @param slot The slot.
	 * @return bool
	 */
	[[nodiscard]]
	constexpr
	bool
	isCameraEffectSlot (EffectSlot slot) noexcept
	{
		/* ⚠️ An explicit SET, never a range. The four photographic slots are no longer
		 * contiguous — LensFlare sits between MotionBlur and Glare and is added by the
		 * APPLICATION — and the range form silently turned any slot declared between them into
		 * a camera-owned one, which `PostProcessStack::addEffect()` refuses outright. The
		 * predicate must state the four, so that moving a slot can never capture it. */
		switch ( slot )
		{
			case EffectSlot::DepthOfField :
			case EffectSlot::MotionBlur :
			case EffectSlot::Glare :
			case EffectSlot::ToneMapping :
				return true;

			default :
				return false;
		}
	}

	/**
	 * @brief Returns whether a slot belongs to the LIGHTING family.
	 * @note The four concepts that exist in two implementation lanes — a screen-space one and a
	 * ray-traced one — and that `PostProcessStack::selectLightingLane()` switches together.
	 * ⚠️ An explicit SET, never a range, for the reason @ref isCameraEffectSlot() states: these
	 * four happen to be contiguous today, and a range would silently capture the next slot
	 * declared among them.
	 * @param slot The slot.
	 * @return bool
	 */
	[[nodiscard]]
	constexpr
	bool
	isLightingSlot (EffectSlot slot) noexcept
	{
		switch ( slot )
		{
			case EffectSlot::ContactShadows :
			case EffectSlot::IndirectDiffuse :
			case EffectSlot::Reflections :
			case EffectSlot::AmbientOcclusion :
				return true;

			default :
				return false;
		}
	}

	/**
	 * @brief Returns whether a slot belongs to the SCENE phase of the chain.
	 * @note The effects that add, remove or resolve LIGHT in the scene — the lighting family, the
	 * clouds, the light shafts, the fog, the application's own effects, the TAA that closes the
	 * phase and the stars and light glints drawn over its resolve — as opposed to the camera's photographic chain after it (DepthOfField, MotionBlur,
	 * LensFlare, Glare, ToneMapping) and the display-referred effects. It is the set
	 * `PostProcessStack::bypassSceneEffects()` switches off while the SENSOR keeps running: in a
	 * photometric pipeline the exposure and the tone mapping are not effects, they are what turns
	 * a luminance into a picture.
	 * ⚠️ An explicit SET, never a range, for the reason @ref isCameraEffectSlot() states.
	 * @param slot The slot.
	 * @return bool
	 */
	[[nodiscard]]
	constexpr
	bool
	isSceneEffectSlot (EffectSlot slot) noexcept
	{
		switch ( slot )
		{
			case EffectSlot::ContactShadows :
			case EffectSlot::IndirectDiffuse :
			case EffectSlot::Reflections :
			case EffectSlot::AmbientOcclusion :
			case EffectSlot::AerialPerspective :
			case EffectSlot::LocalMedia :
			case EffectSlot::VolumetricLight :
			case EffectSlot::Fog :
			case EffectSlot::WaterVolume :
			case EffectSlot::Custom :
			case EffectSlot::TemporalAA :
			case EffectSlot::Stars :
			case EffectSlot::LightGlints :
				return true;

			default :
				return false;
		}
	}

	/**
	 * @brief Returns whether a slot may hold SEVERAL effects at once.
	 * @note Every other slot holds alternatives of ONE concept, of which the stack keeps at most
	 * one enabled.
	 * @param slot The slot.
	 * @return bool
	 */
	[[nodiscard]]
	constexpr
	bool
	isMultiOccupantSlot (EffectSlot slot) noexcept
	{
		return slot == EffectSlot::Custom;
	}

	/**
	 * @brief Returns the name of a slot, for traces and profiling scopes.
	 * @param slot The slot.
	 * @return const char *
	 */
	[[nodiscard]]
	constexpr
	const char *
	to_cstring (EffectSlot slot) noexcept
	{
		switch ( slot )
		{
			case EffectSlot::Internal : return "Internal";
			case EffectSlot::IndirectDiffuse : return "IndirectDiffuse";
			case EffectSlot::AmbientOcclusion : return "AmbientOcclusion";
			case EffectSlot::Reflections : return "Reflections";
			case EffectSlot::ContactShadows : return "ContactShadows";
			case EffectSlot::AerialPerspective : return "AerialPerspective";
			case EffectSlot::LocalMedia : return "LocalMedia";
			case EffectSlot::Fog : return "Fog";
			case EffectSlot::WaterVolume : return "WaterVolume";
			case EffectSlot::VolumetricLight : return "VolumetricLight";
			case EffectSlot::LensFlare : return "LensFlare";
			case EffectSlot::Custom : return "Custom";
			case EffectSlot::TemporalAA : return "TemporalAA";
			case EffectSlot::Stars : return "Stars";
			case EffectSlot::LightGlints : return "LightGlints";
			case EffectSlot::DepthOfField : return "DepthOfField";
			case EffectSlot::MotionBlur : return "MotionBlur";
			case EffectSlot::Glare : return "Glare";
			case EffectSlot::ToneMapping : return "ToneMapping";
			case EffectSlot::PostToneMapping : return "PostToneMapping";
		}

		return "Unknown";
	}
}
