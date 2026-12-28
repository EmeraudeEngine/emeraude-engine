/*
 * src/Graphics/PostProcessStack.cpp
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

#include "PostProcessStack.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <ranges>
#include <string>
#include <type_traits>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Effects/Atmosphere/AerialPerspective.hpp"
#include "Effects/Atmosphere/StarField.hpp"
#include "Effects/Atmosphere/VolumetricMedia.hpp"
#include "Effects/Atmosphere/WaterVolume.hpp"
#include "Effects/Camera/DepthOfField.hpp"
#include "Effects/Camera/MotionBlur.hpp"
#include "Effects/Camera/ToneMapping.hpp"
#include "Effects/Camera/VeilingGlare.hpp"
#include "Effects/Lighting/LightGlints.hpp"
#include "Effects/Lighting/RTAO.hpp"
#include "Effects/Lighting/RTContactShadows.hpp"
#include "Effects/Lighting/RTGI.hpp"
#include "Effects/Lighting/RTR.hpp"
#include "Effects/Lighting/SSAO.hpp"
#include "Effects/Lighting/SSContactShadows.hpp"
#include "Effects/Lighting/SSGI.hpp"
#include "Effects/Lighting/SSR.hpp"
#include "Graphics/Air.hpp"
#include "Graphics/EffectSlot.hpp"
#include "Graphics/FrameDiagnostics.hpp"
#include "Graphics/FrameView.hpp"
#include "Graphics/RayTracing.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/SmokeShadow.hpp"
#include "IndirectPostProcessEffect.hpp"
#include "Math/Vector.hpp"
#include "PrimaryServices.hpp"
#include "Renderer.hpp"
#include "Scenes/AtmosphericMedium.hpp"
#include "Scenes/Component/Camera.hpp"
#include "Scenes/MediumVolumeSet.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "Tracer.hpp"
#include "Vulkan/DeferredDestructor.hpp"
#include "Vulkan/Device.hpp"

namespace EmEn::Graphics
{
	PostProcessStack::~PostProcessStack () noexcept
	{
		this->destroyAll();

		/* ⚠️ The effects may outlive this stack — an application keeps shared_ptr copies to
		 * toggle them — so their back-pointer must die WITH the stack, not after it. */
		for ( auto & slot : m_slots )
		{
			for ( const auto & effect : slot )
			{
				if ( effect != nullptr )
				{
					effect->setOwnerStack(nullptr);
				}
			}
		}
	}

	void
	PostProcessStack::addEffect (const std::shared_ptr< IndirectPostProcessEffect > & effect) noexcept
	{
		if ( effect == nullptr )
		{
			return;
		}

		const auto slot = effect->slot();

		/* The photographic chain belongs to the camera: syncCameraEffects() materializes those
		 * four effects from the camera's own switches and owns their lifetime. An application
		 * adding one by hand would have it destroyed under its feet at the next camera change. */
		if ( !isChainSlot(slot) )
		{
			TraceError{ClassId} <<
				"The effect '" << effect->label() << "' declares EffectSlot::Internal: it is a "
				"component owned by an effect, it does not belong to a chain !";

			return;
		}

		if ( isCameraEffectSlot(slot) )
		{
			TraceError{ClassId} <<
				"The '" << to_cstring(slot) << "' slot belongs to the active camera: "
				"declare it on the camera (enableDepthOfField(), enableHDR(), ...), never on the stack !";

			return;
		}

		auto & occupants = m_slots[static_cast< size_t >(slot)];

		if ( std::ranges::find(occupants, effect) != occupants.end() )
		{
			return;
		}

		effect->setOwnerStack(this);

		occupants.emplace_back(effect);

		/* Several occupants are LEGAL and are how a runtime A/B works — but only one of a
		 * concept may run. Every effect is enabled at construction, so the newcomer selects
		 * itself, exactly as a later enable() would. */
		if ( effect->isEnabled() && !isMultiOccupantSlot(slot) )
		{
			this->disableSlotSiblings(*effect);

			/* The SELECTION follows, and it must: it is what syncSlotSelection() reads every
			 * frame on the render thread. Left behind, the very next sync would revert this
			 * effect to whatever was selected before it existed. */
			m_selectedOccupant[static_cast< size_t >(slot)].store(static_cast< int8_t >(occupants.size() - 1), std::memory_order_relaxed);

			/* Adding an effect is an explicit authoring act: the concept is wanted. Without this,
			 * an effect a scene adds to a concept the settings switched off would run until the
			 * first lane switch and vanish there — installLightingFamily() overwrites the four
			 * lighting concepts from their settings right after filing its own occupants. */
			m_conceptEnabled[static_cast< size_t >(slot)] = true;
		}

		this->rebuildOrderedEffects();
	}

	void
	PostProcessStack::removeEffect (const std::shared_ptr< IndirectPostProcessEffect > & effect) noexcept
	{
		if ( effect == nullptr )
		{
			return;
		}

		const auto slot = effect->slot();

		auto & occupants = m_slots[static_cast< size_t >(slot)];

		const auto removedIt = std::ranges::find(occupants, effect);

		if ( removedIt == occupants.end() )
		{
			return;
		}

		const auto removedIndex = static_cast< int8_t >(std::distance(occupants.begin(), removedIt));

		occupants.erase(removedIt);

		effect->setOwnerStack(nullptr);

		/* ⚠️ The selection is an INDEX into this very vector, so an erase invalidates it: the
		 * indices past the hole all shift down by one, and removing the selected occupant leaves
		 * the slot selecting a stranger. This is the one place that has to repair it. */
		auto & selected = m_selectedOccupant[static_cast< size_t >(slot)];

		const auto current = selected.load(std::memory_order_relaxed);

		if ( current == removedIndex )
		{
			selected.store(NoOccupant, std::memory_order_relaxed);
		}
		else if ( current > removedIndex )
		{
			selected.store(static_cast< int8_t >(current - 1), std::memory_order_relaxed);
		}

		this->rebuildOrderedEffects();
	}

	void
	PostProcessStack::clearEffects () noexcept
	{
		for ( auto & slot : m_slots )
		{
			for ( const auto & effect : slot )
			{
				if ( effect != nullptr )
				{
					effect->setOwnerStack(nullptr);
				}
			}

			slot.clear();
		}

		m_displayEffects.clear();

		for ( auto & selected : m_selectedOccupant )
		{
			selected.store(NoOccupant, std::memory_order_relaxed);
		}

		m_conceptEnabled.fill(true);
		m_lightingLane = std::nullopt;

		this->rebuildOrderedEffects();
	}

	void
	PostProcessStack::disableSlotSiblings (const IndirectPostProcessEffect & effect) const noexcept
	{
		const auto slot = effect.slot();

		if ( isMultiOccupantSlot(slot) )
		{
			return;
		}

		for ( const auto & occupant : m_slots[static_cast< size_t >(slot)] )
		{
			if ( occupant != nullptr && occupant.get() != &effect )
			{
				/* ⚠️ The FLAG, not enable(): going through enable() would ask this very method
				 * to disable the siblings of the effect being disabled — infinite recursion. */
				occupant->setEnabledFlag(false);
			}
		}
	}

	std::shared_ptr< IndirectPostProcessEffect >
	PostProcessStack::enabledEffect (EffectSlot slot) const noexcept
	{
		for ( const auto & occupant : m_slots[static_cast< size_t >(slot)] )
		{
			if ( occupant != nullptr && occupant->isEnabled() )
			{
				return occupant;
			}
		}

		return nullptr;
	}

	std::shared_ptr< IndirectPostProcessEffect >
	PostProcessStack::selectedOccupant (EffectSlot slot) const noexcept
	{
		const auto index = m_selectedOccupant[static_cast< size_t >(slot)].load(std::memory_order_relaxed);

		if ( index < 0 )
		{
			return nullptr;
		}

		const auto & occupants = m_slots[static_cast< size_t >(slot)];

		if ( static_cast< size_t >(index) >= occupants.size() )
		{
			return nullptr;
		}

		return occupants[static_cast< size_t >(index)];
	}

	std::shared_ptr< IndirectPostProcessEffect >
	PostProcessStack::effectiveOccupant (EffectSlot slot) const noexcept
	{
		const auto index = m_effectiveOccupant[static_cast< size_t >(slot)].load(std::memory_order_relaxed);

		if ( index < 0 )
		{
			return nullptr;
		}

		const auto & occupants = m_slots[static_cast< size_t >(slot)];

		if ( static_cast< size_t >(index) >= occupants.size() )
		{
			return nullptr;
		}

		return occupants[static_cast< size_t >(index)];
	}

	bool
	PostProcessStack::selectOccupant (EffectSlot slot, std::string_view label) noexcept
	{
		if ( !isChainSlot(slot) )
		{
			return false;
		}

		const auto & occupants = m_slots[static_cast< size_t >(slot)];

		for ( size_t index = 0; index < occupants.size(); ++index )
		{
			if ( occupants[index] == nullptr || label != occupants[index]->label() )
			{
				continue;
			}

			m_selectedOccupant[static_cast< size_t >(slot)].store(static_cast< int8_t >(index), std::memory_order_relaxed);

			/* An explicit selection switches the CONCEPT on: from here the concept follows the lane
			 * switches, whatever its setting said at launch — the console owns the session for what
			 * it names explicitly. */
			m_conceptEnabled[static_cast< size_t >(slot)] = true;

			return true;
		}

		return false;
	}

	void
	PostProcessStack::selectNoOccupant (EffectSlot slot) noexcept
	{
		if ( !isChainSlot(slot) )
		{
			return;
		}

		m_selectedOccupant[static_cast< size_t >(slot)].store(NoOccupant, std::memory_order_relaxed);

		/* The concept is off for the session: a lane switch leaves it off. Switching the whole
		 * family off while keeping the concepts is selectNoLightingLane(). */
		m_conceptEnabled[static_cast< size_t >(slot)] = false;
	}

	bool
	PostProcessStack::selectLightingLane (LightingLane lane) noexcept
	{
		const auto wantRayTracing = lane == LightingLane::RayTracing;

		/* ⚠️ Resolve EVERYTHING before writing anything. A lane that is nowhere resident must
		 * leave the selection untouched: applying it slot by slot would switch the whole family
		 * off on the way to discovering there was nothing to select. */
		std::array< int8_t, EffectSlotCount > resolved{};

		resolved.fill(NoOccupant);

		auto found = false;

		for ( size_t index = 0; index < EffectSlotCount; ++index )
		{
			const auto slot = static_cast< EffectSlot >(index);

			if ( !isLightingSlot(slot) )
			{
				continue;
			}

			const auto & occupants = m_slots[index];

			/* ⚠️ A lighting slot with no occupant in the requested lane is left EMPTY, never
			 * kept on the other one. Asking for the screen-space lane and silently getting a
			 * ray-traced contact shadow would turn an A/B measurement into a comparison of two
			 * things that are not what they say they are. */
			auto selected = NoOccupant;

			for ( size_t occupantIndex = 0; occupantIndex < occupants.size(); ++occupantIndex )
			{
				if ( occupants[occupantIndex] == nullptr || occupants[occupantIndex]->requiresRayTracing() != wantRayTracing )
				{
					continue;
				}

				selected = static_cast< int8_t >(occupantIndex);

				break;
			}

			/* The refusal below is about RESIDENCY — is this lane filed anywhere ? — so the
			 * occupant found counts before the gate is applied. */
			if ( selected != NoOccupant )
			{
				found = true;
			}

			/* ⚠️⚠️ The per-concept gate. A concept switched off — by its setting at install, or by
			 * selectNoOccupant() since — is NOT brought back by a lane switch: the switch decides
			 * HOW the concepts that are on are computed, never WHICH ones are on. Until 2026-09-13
			 * this loop selected the lane's occupant for every concept, so
			 * `Reflections/Enabled = false` held exactly until the first switch. */
			resolved[index] = m_conceptEnabled[index] ? selected : NoOccupant;
		}

		if ( !found )
		{
			return false;
		}

		for ( size_t index = 0; index < EffectSlotCount; ++index )
		{
			if ( isLightingSlot(static_cast< EffectSlot >(index)) )
			{
				m_selectedOccupant[index].store(resolved[index], std::memory_order_relaxed);
			}
		}

		m_lightingLane = lane;

		return true;
	}

	void
	PostProcessStack::selectNoLightingLane () noexcept
	{
		/* The FAMILY goes off, the concept gates stay: the next selectLightingLane() brings back
		 * exactly the concepts that were on. */
		for ( size_t index = 0; index < EffectSlotCount; ++index )
		{
			if ( isLightingSlot(static_cast< EffectSlot >(index)) )
			{
				m_selectedOccupant[index].store(NoOccupant, std::memory_order_relaxed);
			}
		}

		m_lightingLane = std::nullopt;
	}

	bool
	PostProcessStack::isLightingLaneResident (LightingLane lane) const noexcept
	{
		const auto wantRayTracing = lane == LightingLane::RayTracing;

		for ( size_t index = 0; index < EffectSlotCount; ++index )
		{
			if ( !isLightingSlot(static_cast< EffectSlot >(index)) )
			{
				continue;
			}

			for ( const auto & occupant : m_slots[index] )
			{
				if ( occupant != nullptr && occupant->requiresRayTracing() == wantRayTracing )
				{
					return true;
				}
			}
		}

		return false;
	}

	void
	PostProcessStack::installLightingFamily (Renderer & renderer) noexcept
	{
		auto & settings = renderer.primaryServices().settings();

		/* The screen-space lane is unconditional: it is what every device can run, and what the
		 * ray-traced lane falls back to. */
		this->addEffect(std::make_shared< Effects::Lighting::SSGI >(renderer));
		this->addEffect(std::make_shared< Effects::Lighting::SSR >(renderer));
		this->addEffect(std::make_shared< Effects::Lighting::SSAO >(renderer));
		this->addEffect(std::make_shared< Effects::Lighting::SSContactShadows >(renderer));

		/* ⚠️ The SESSION-CONSTANT condition, and only it. Whether a FRAME can trace
		 * (FrameCapabilities::rayTracing) has no business here: it answers a question about THIS FRAME (the TLAS is built
		 * asynchronously, and a scene may hold no ray traced geometry), so consulting it at
		 * install time would refuse a lane that becomes runnable three frames later — and it is
		 * already consulted, every frame, by canOccupantRun().
		 * ⚠️⚠️ The question asked is "is the ray-tracing sub-service USABLE", not "does the
		 * device support ray tracing". They differ: the Renderer only starts it when the
		 * requested lane may need it ("Auto" or "RayTracing"), and without it no geometry ever
		 * built a BLAS — so on a perfectly capable device with the lane set to "ScreenSpace" there
		 * is nothing to trace against, for the whole session. Filing the traced lane anyway would
		 * offer a `setLightingMode("RayTracing")` that quietly renders nothing. One service, one
		 * truth (Graphics::RayTracing::usable()). */
		const auto rayTracingLaneAvailable = renderer.rayTracing().usable();

		if ( rayTracingLaneAvailable )
		{
			this->addEffect(std::make_shared< Effects::Lighting::RTGI >(renderer));
			this->addEffect(std::make_shared< Effects::Lighting::RTR >(renderer));
			this->addEffect(std::make_shared< Effects::Lighting::RTAO >(renderer));
			this->addEffect(std::make_shared< Effects::Lighting::RTContactShadows >(renderer));
		}

		/* ⚠️ EXPLICIT, although the call order above would already leave the ray-traced lane
		 * selected (addEffect() selects the newcomer). "Correct because of the order the calls
		 * happen to be in" is exactly the property the EffectSlot table was built to destroy for
		 * the chain order; it has no more business deciding the default lane. */
		const auto requestedLane = settings.getOrSetDefault< std::string >(GraphicsPPLightingLaneKey, DefaultGraphicsPPLightingLane);

		auto lane = LightingLane::RayTracing;
		auto wantsNoLane = false;

		/* "Auto" resolves to the ray-traced lane and lets the availability check below quietly
		 * downgrade it — it is a policy, not a request, so an unavailable lane is not a problem
		 * worth a warning. Naming a lane explicitly IS a request. */
		if ( requestedLane == to_cstring(LightingLane::ScreenSpace) )
		{
			lane = LightingLane::ScreenSpace;
		}
		else if ( requestedLane == GraphicsPPLightingLaneNone )
		{
			wantsNoLane = true;
		}
		else if ( requestedLane != to_cstring(LightingLane::RayTracing) && requestedLane != GraphicsPPLightingLaneAuto )
		{
			TraceWarning{ClassId} <<
				"'" << GraphicsPPLightingLaneKey << "' holds '" << requestedLane << "', which is not a lighting lane. "
				"Expected 'Auto', 'RayTracing', 'ScreenSpace' or 'None' — behaving as 'Auto'.";
		}

		/* ⚠️⚠️ An unavailable lane must SAY SO. This used to fall back to screen space in silence,
		 * and the owner hit it on the first settings reset (2026-09-10): a second key,
		 * `Core/Graphics/RayTracing/Enabled`, defaulted to FALSE and silently dominated this one,
		 * so the file read "RayTracing" and the frame was screen space with nothing to explain it.
		 * That key is GONE; the only remaining reason is that the device cannot ray trace.
		 * A silent fallback on an EXPLICIT request is a lie by omission; a fallback on a request
		 * nobody made ("Auto") is not — which is why this only fires when the file actually names
		 * the traced lane. */
		if ( lane == LightingLane::RayTracing && !rayTracingLaneAvailable )
		{
			if ( requestedLane == to_cstring(LightingLane::RayTracing) )
			{
				TraceWarning{ClassId} <<
					"'" << GraphicsPPLightingLaneKey << "' asks for the ray-traced lighting lane, but the ray-tracing service is not usable: " <<
					( renderer.device()->rayTracingEnabled()
						? "it failed at renderer initialization (see the RayTracingService lines of the log)"
						: "this device has no ray tracing support (no VK_KHR_acceleration_structure / VK_KHR_ray_query)" ) <<
					". The lighting family starts on the SCREEN-SPACE lane. Set the key to 'Auto' to follow what this machine can actually do.";
			}

			lane = LightingLane::ScreenSpace;
		}

		/* The per-CONCEPT gates, read BEFORE the lane is selected: they say WHICH concepts run,
		 * the lane says HOW, and selectLightingLane() honours them on every switch — at launch
		 * here, from the console and from a key later. ⚠️ Until 2026-09-13 they were applied
		 * AFTER the lane as a plain selectNoOccupant(), on the doctrine that "the settings decide
		 * how the scene starts, the console owns the session": the first setLightingMode() or
		 * KeyPad9 brought a disabled concept back, and the owner read it as the key being ignored
		 * — which it was. addEffect() above switched the four concepts on; this is the overwrite. */
		const std::array< std::pair< EffectSlot, bool >, 4 > conceptSwitches{{
			{EffectSlot::ContactShadows, settings.getOrSetDefault< bool >(GraphicsPPContactShadowsEnabledKey, DefaultGraphicsPPContactShadowsEnabled)},
			{EffectSlot::IndirectDiffuse, settings.getOrSetDefault< bool >(GraphicsPPIndirectDiffuseEnabledKey, DefaultGraphicsPPIndirectDiffuseEnabled)},
			{EffectSlot::Reflections, settings.getOrSetDefault< bool >(GraphicsPPReflectionsEnabledKey, DefaultGraphicsPPReflectionsEnabled)},
			{EffectSlot::AmbientOcclusion, settings.getOrSetDefault< bool >(GraphicsPPAmbientOcclusionEnabledKey, DefaultGraphicsPPAmbientOcclusionEnabled)}
		}};

		for ( const auto & [slot, enabled] : conceptSwitches )
		{
			m_conceptEnabled[static_cast< size_t >(slot)] = enabled;
		}

		if ( wantsNoLane )
		{
			this->selectNoLightingLane();

			return;
		}

		static_cast< void >(this->selectLightingLane(lane));
	}

	bool
	PostProcessStack::canOccupantRun (const IndirectPostProcessEffect & effect, const FrameCapabilities & capabilities) noexcept
	{
		/* An effect whose creation failed will not start working on its own — and the slot has an
		 * alternative that might. */
		if ( effect.hasCreationFailed() )
		{
			return false;
		}

		/* NOTE: The executor records with THIS function (PostProcessor::executeIndirectPostProcessEffects()): a
		 * fallback cannot disagree with the recorder — a slot left dark while claiming otherwise, or two occupants of
		 * one concept — because there is one gate. What the effect declares, against what the frame offers. */
		if ( effect.requiresRayTracing() && !capabilities.rayTracing )
		{
			return false;
		}

		if ( effect.requiresLightSet() && (capabilities.lightSet == nullptr || !capabilities.mainLight) )
		{
			return false;
		}

		if ( effect.drawsMainLightShadows() && !capabilities.mainLightShadows )
		{
			return false;
		}

		/* The cloud pass has nothing to draw without a cloud — and, not running, it is never
		 * materialized: a scene that never holds a cloud never allocates it. */
		if ( effect.requiresMediumVolumes() && (capabilities.clouds == nullptr || capabilities.clouds->empty()) )
		{
			return false;
		}

		return true;
	}

	bool
	PostProcessStack::materializeOccupant (IndirectPostProcessEffect & effect, Renderer & renderer) noexcept
	{
		if ( effect.isCreated() )
		{
			return true;
		}

		const auto renderTarget = renderer.mainRenderTarget();

		if ( renderTarget == nullptr )
		{
			return false;
		}

		const auto & extent = renderTarget->extent();

		const auto created = effect.create(extent.width, extent.height);

		effect.setCreatedFlag(created);

		if ( !created )
		{
			/* ⚠️ LATCHED. Without it this runs again on the very next frame, and every frame
			 * after that: an allocation storm plus one trace line per frame, for a failure that
			 * will not resolve itself. Cleared only by a resize, where the extent — a plausible
			 * cause of the failure — has actually changed. */
			effect.setCreationFailedFlag();

			TraceError{ClassId} << "Failed to materialize the '" << effect.label() << "' effect selected for the '" << to_cstring(effect.slot()) << "' slot !";

			return false;
		}

		/* This very frame must know whether it can be recorded. */
		syncReadiness(effect);

		return effect.isCreated();
	}

	std::optional< std::shared_ptr< IndirectPostProcessEffect > >
	PostProcessStack::resolveEffectiveOccupant (EffectSlot slot, const FrameCapabilities & capabilities) noexcept
	{
		const auto index = static_cast< size_t >(slot);
		const auto & occupants = m_slots[index];

		const auto selected = this->selectedOccupant(slot);

		/* The effective occupant: what the owner asked for when it can run, otherwise the
		 * first sibling that can — the automatic lane fallback. */
		std::shared_ptr< IndirectPostProcessEffect > effective;

		if ( selected != nullptr && canOccupantRun(*selected, capabilities) )
		{
			effective = selected;

			m_selectionStallFrames[index] = 0;
		}
		else if ( selected != nullptr )
		{
			/* ⚠️ THE GRACE PERIOD, and it is what keeps the fallback from eating the lazy
			 * residency alive. The selected occupant being unable to run is the NORMAL state
			 * for the first frames of a ray-traced scene (the TLAS is built asynchronously),
			 * so falling back on the first frame materialized the entire screen-space lane on
			 * every launch — the exact allocation the residency exists to avoid. Below the
			 * threshold the slot keeps whatever it had, which for a fresh scene is the
			 * selected occupant sitting enabled-but-skipped: a couple of dark frames, the
			 * behaviour that predates this whole mechanism. */
			if ( m_selectionStallFrames[index] < FallbackGraceFrames )
			{
				++m_selectionStallFrames[index];

				return std::nullopt;
			}

			for ( const auto & occupant : occupants )
			{
				if ( occupant != nullptr && occupant != selected && canOccupantRun(*occupant, capabilities) )
				{
					effective = occupant;

					break;
				}
			}
		}
		else
		{
			m_selectionStallFrames[index] = 0;
		}

		return effective;
	}

	void
	PostProcessStack::applyEffectiveOccupant (EffectSlot slot, const std::shared_ptr< IndirectPostProcessEffect > & effective, Renderer & renderer) noexcept
	{
		const auto index = static_cast< size_t >(slot);
		const auto & occupants = m_slots[index];

		/* What the console will report as "running". ⚠️ It is stored on the UNCHANGED path
		 * too, not only when the selection moves: recorded after the early-out below, a slot
		 * whose selection was already correct on the very first frame — TAA, and every slot
		 * of a scene that never switches lane — reached the store never once and reported
		 * "nothing runs here" for the whole session while running perfectly. Measured on
		 * Sponza: listEffects() marked TAA as selected and not running. */
		const auto recordEffective = [this, index, &occupants] (const std::shared_ptr< IndirectPostProcessEffect > & occupant) {
			m_effectiveOccupant[index].store(
				occupant == nullptr ? NoOccupant : static_cast< int8_t >(std::distance(occupants.begin(), std::ranges::find(occupants, occupant))),
				std::memory_order_relaxed
			);
		};

		/* Nothing changes: the common case, every frame, once the scene has settled.
		 * ⚠️⚠️ "Already enabled" is NOT "already running": addEffect() files an occupant ENABLED
		 * (every effect is enabled at construction) and creates nothing, which createAll() covers
		 * for a stack built before the scene starts — and nothing covers for an occupant filed
		 * AFTER it (the scene-driven cloud pass, a runtime addEffect()). Such an occupant used to
		 * take this early-out forever: selected, enabled, never created, and skipped in silence by
		 * the executor's isCreated() gate — the cloud pass was listed as running and drew nothing. */
		if ( effective == this->enabledEffect(slot) && (effective == nullptr || effective->isCreated()) )
		{
			recordEffective(effective);

			return;
		}

		if ( effective == nullptr )
		{
			this->disableSlotOccupants(slot);

			recordEffective(nullptr);

			return;
		}

		/* ⚠️ Materialize BEFORE enabling. Enabled and un-created is the one combination the
		 * executor cannot record — it gates on both, so the slot would simply go dark, and
		 * the sibling that could have run stays disabled.
		 * ⚠️ And nothing is recorded on failure: the report must keep saying what the LAST
		 * good frame ran, not name an occupant that just failed to allocate. The latch
		 * materializeOccupant() sets makes the next frame fall back to the sibling. */
		if ( !materializeOccupant(*effective, renderer) )
		{
			return;
		}

		/* The single site where a chain effect is enabled. enable() disables the siblings on
		 * its own, so the exclusivity of the concept holds by construction. */
		effective->enable(true);

		recordEffective(effective);
	}

	void
	PostProcessStack::syncSlotSelection (Renderer & renderer, const FrameCapabilities & capabilities) noexcept
	{
		/* Read ONCE per frame: every slot of this frame sees the same answer. */
		const bool sceneEffectsBypassed = m_sceneEffectsBypassed.load(std::memory_order_relaxed);

		/* What an effect builds in the background, asked whether it runs in this frame or not: a failure is known, and told, when it
		 * happens — not at the first explosion. */
		for ( const auto & effect : m_orderedEffects )
		{
			if ( effect != nullptr && effect->isCreated() )
			{
				syncReadiness(*effect);
			}
		}

		for ( size_t index = 0; index < EffectSlotCount; ++index )
		{
			const auto slot = static_cast< EffectSlot >(index);

			/* The Custom slot holds several effects at once, all of them running: there is no
			 * selection to resolve, and no sibling to fall back to. The bypass is the one thing it
			 * answers to. */
			if ( isMultiOccupantSlot(slot) )
			{
				this->syncMultiOccupantBypass(slot, sceneEffectsBypassed);

				continue;
			}

			if ( !isChainSlot(slot) || isCameraEffectSlot(slot) )
			{
				continue;
			}

			const auto & occupants = m_slots[index];

			if ( occupants.empty() )
			{
				continue;
			}

			/* THE SCENE-EFFECTS BYPASS: no effective occupant, whatever is selected. The selection,
			 * the concept gate and the lane are not touched, so lifting it resolves the slot exactly
			 * as before — the occupant is still created, it is simply enabled again. */
			if ( sceneEffectsBypassed && isSceneEffectSlot(slot) )
			{
				if ( this->enabledEffect(slot) != nullptr )
				{
					this->disableSlotOccupants(slot);
				}

				m_selectionStallFrames[index] = 0;
				m_effectiveOccupant[index].store(NoOccupant, std::memory_order_relaxed);

				continue;
			}

			/* The effective occupant: what the owner asked for when it can run, otherwise the first sibling that can — the
			 * automatic lane fallback — or nothing yet, while the selected one is given its grace period. */
			const auto effective = this->resolveEffectiveOccupant(slot, capabilities);

			if ( !effective.has_value() )
			{
				continue;
			}

			this->applyEffectiveOccupant(slot, *effective, renderer);
		}
	}

	void
	PostProcessStack::syncReadiness (IndirectPostProcessEffect & effect) noexcept
	{
		const auto readiness = effect.updateReadiness();

		effect.setReadyFlag(readiness == IndirectPostProcessEffect::Readiness::Ready);

		if ( readiness == IndirectPostProcessEffect::Readiness::Failed )
		{
			/* As a creation which fails (materializeOccupant()), and latched like it. ⚠️ Destroyed at once: an effect is Failed instead of
			 * ever being Ready, so no frame in flight reads what it holds. */
			effect.destroy();
			effect.setCreatedFlag(false);
			effect.setCreationFailedFlag();

			TraceError{ClassId} << "The '" << effect.label() << "' effect could not build what it draws with in the background: it does not run !";
		}
	}

	bool
	PostProcessStack::syncSceneEffects (const Scenes::MediumVolumeSet * clouds, bool physicalSky, bool starField, bool lightGlints, bool declaredWater, Renderer & renderer) noexcept
	{
		bool changed = false;

		/* Decided once per family, the first frame the scene holds a cloud, or something which burns — or announces it. */
		if ( clouds != nullptr )
		{
			const auto holdsClouds = clouds->cloudCount() > 0;
			const auto holdsCombustion = clouds->needsCombustion();

			if ( (holdsClouds && !m_cloudsResolved) || (holdsCombustion && !m_combustionResolved) )
			{
				m_cloudsResolved = m_cloudsResolved || holdsClouds;
				m_combustionResolved = m_combustionResolved || holdsCombustion;

				changed = this->fileLocalMediaEffect(renderer, holdsClouds, holdsCombustion);
			}
		}

		/* Decided once, the first frame the scene's physical sky is submitted. */
		if ( !m_aerialPerspectiveResolved && physicalSky )
		{
			m_aerialPerspectiveResolved = true;

			changed = this->fileAerialPerspectiveEffect(renderer) || changed;
		}

		/* Decided once, the first frame that sky draws a star catalogue. */
		if ( !m_starFieldResolved && starField )
		{
			m_starFieldResolved = true;

			changed = this->fileStarFieldEffect(renderer) || changed;
		}

		/* Decided once, the first frame a light of the scene publishes a visible source. */
		if ( !m_lightGlintsResolved && lightGlints )
		{
			m_lightGlintsResolved = true;

			changed = this->fileLightGlintsEffect(renderer) || changed;
		}

		/* Decided once, the first frame the scene's sea declares its water. */
		if ( !m_waterVolumeResolved && declaredWater )
		{
			m_waterVolumeResolved = true;

			changed = this->fileWaterVolumeEffect(renderer) || changed;
		}

		return changed;
	}

	bool
	PostProcessStack::fileLocalMediaEffect (Renderer & renderer, bool holdsClouds, bool holdsCombustion) noexcept
	{
		auto & settings = renderer.primaryServices().settings();

		const auto drawClouds = settings.getOrSetDefault< bool >(GraphicsPPCloudsEnabledKey, DefaultGraphicsPPCloudsEnabled);
		const auto drawCombustion = settings.getOrSetDefault< bool >(GraphicsPPCombustionEnabledKey, DefaultGraphicsPPCombustionEnabled);

		if ( holdsClouds && !drawClouds )
		{
			TraceInfo{ClassId} << "The scene holds volumetric clouds, but '" << GraphicsPPCloudsEnabledKey << "' is false: they are not drawn.";
		}

		if ( holdsCombustion && !drawCombustion )
		{
			TraceInfo{ClassId} << "The scene holds volumetric fires, but '" << GraphicsPPCombustionEnabledKey << "' is false: they are not drawn.";
		}

		if ( !(holdsClouds && drawClouds) && !(holdsCombustion && drawCombustion) )
		{
			return false;
		}

		/* Filed already, for the other family: one pass draws both. And an application that filed its own occupant of the
		 * concept keeps it. */
		if ( !m_slots[static_cast< size_t >(EffectSlot::LocalMedia)].empty() )
		{
			return false;
		}

		const Effects::Atmosphere::VolumetricMedia::Parameters parameters{
			.stepCount = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPCloudsStepCountKey, DefaultGraphicsPPCloudsStepCount, MinGraphicsPPCloudsStepCount, MaxGraphicsPPCloudsStepCount),
			.lightStepCount = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPCloudsLightStepCountKey, DefaultGraphicsPPCloudsLightStepCount, MinGraphicsPPCloudsLightStepCount, MaxGraphicsPPCloudsLightStepCount),
			.groundAlbedo = settings.getOrSetDefault< float >(GraphicsPPCloudsGroundAlbedoKey, DefaultGraphicsPPCloudsGroundAlbedo),
			.combustionStepCount = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPCombustionStepCountKey, DefaultGraphicsPPCombustionStepCount, MinGraphicsPPCombustionStepCount, MaxGraphicsPPCombustionStepCount),
			.combustionVolumeCount = settings.getOrSetDefaultInRange< uint32_t >(GraphicsPPCombustionVolumeCountKey, DefaultGraphicsPPCombustionVolumeCount, MinGraphicsPPCombustionVolumeCount, MaxGraphicsPPCombustionVolumeCount),
			.drawClouds = drawClouds,
			.drawCombustion = drawCombustion,
			.castSmokeShadows = settings.getOrSetDefault< bool >(GraphicsPPCombustionShadowsEnabledKey, DefaultGraphicsPPCombustionShadowsEnabled),
			.drawInReflections = settings.getOrSetDefault< bool >(GraphicsPPCombustionReflectionsEnabledKey, DefaultGraphicsPPCombustionReflectionsEnabled)
		};

		const auto effect = std::make_shared< Effects::Atmosphere::VolumetricMedia >(renderer, parameters);

		/* Filed and SELECTED (addEffect() selects the newcomer). ⚠️ Materialized HERE: syncSlotSelection() only does it for an occupant
		 * which can run, and one whose fire is only announced cannot yet — it waited for the first explosion (until 2026-12-26). */
		this->addEffect(effect);

		TraceInfo{ClassId} << "The scene holds volumetric media (clouds or fires), or announces some: their pass joins the chain.";

		static_cast< void >(materializeOccupant(*effect, renderer));

		return true;
	}

	bool
	PostProcessStack::fileAerialPerspectiveEffect (Renderer & renderer) noexcept
	{
		/* An application that filed its own occupant of the concept keeps it. */
		if ( !m_slots[static_cast< size_t >(EffectSlot::AerialPerspective)].empty() )
		{
			return false;
		}

		if ( !renderer.primaryServices().settings().getOrSetDefault< bool >(GraphicsPPAerialPerspectiveEnabledKey, DefaultGraphicsPPAerialPerspectiveEnabled) )
		{
			TraceInfo{ClassId} << "The scene is under a physical sky, but '" << GraphicsPPAerialPerspectiveEnabledKey << "' is false: no aerial perspective.";

			return false;
		}

		this->addEffect(std::make_shared< Effects::Atmosphere::AerialPerspective >(renderer));

		TraceInfo{ClassId} << "The scene is under a physical sky: its aerial perspective joins the chain.";

		return true;
	}

	bool
	PostProcessStack::fileWaterVolumeEffect (Renderer & renderer) noexcept
	{
		/* An application that filed its own occupant of the concept keeps it. */
		if ( !m_slots[static_cast< size_t >(EffectSlot::WaterVolume)].empty() )
		{
			return false;
		}

		if ( !renderer.primaryServices().settings().getOrSetDefault< bool >(GraphicsPPWaterVolumeEnabledKey, DefaultGraphicsPPWaterVolumeEnabled) )
		{
			TraceInfo{ClassId} << "The scene's sea declares its water, but '" << GraphicsPPWaterVolumeEnabledKey << "' is false: no underwater view.";

			return false;
		}

		this->addEffect(std::make_shared< Effects::Atmosphere::WaterVolume >(renderer));

		TraceInfo{ClassId} << "The scene's sea declares its water: the water volume of its underwater view joins the chain.";

		return true;
	}

	bool
	PostProcessStack::fileStarFieldEffect (Renderer & renderer) noexcept
	{
		/* An application that filed its own occupant of the concept keeps it. */
		if ( !m_slots[static_cast< size_t >(EffectSlot::Stars)].empty() )
		{
			return false;
		}

		if ( !renderer.primaryServices().settings().getOrSetDefault< bool >(GraphicsPPStarsEnabledKey, DefaultGraphicsPPStarsEnabled) )
		{
			TraceInfo{ClassId} << "The physical sky draws a star catalogue, but '" << GraphicsPPStarsEnabledKey << "' is false: no stars.";

			return false;
		}

		this->addEffect(std::make_shared< Effects::Atmosphere::StarField >(renderer));

		TraceInfo{ClassId} << "The physical sky draws a star catalogue: its star field joins the chain.";

		return true;
	}

	bool
	PostProcessStack::fileLightGlintsEffect (Renderer & renderer) noexcept
	{
		/* An application that filed its own occupant of the concept keeps it. */
		if ( !m_slots[static_cast< size_t >(EffectSlot::LightGlints)].empty() )
		{
			return false;
		}

		if ( !renderer.primaryServices().settings().getOrSetDefault< bool >(GraphicsPPLightGlintsEnabledKey, DefaultGraphicsPPLightGlintsEnabled) )
		{
			TraceInfo{ClassId} << "A light of the scene has a visible source, but '" << GraphicsPPLightGlintsEnabledKey << "' is false: no light glints.";

			return false;
		}

		this->addEffect(std::make_shared< Effects::Lighting::LightGlints >(renderer));

		TraceInfo{ClassId} << "A light of the scene has a visible source: the light glints join the chain.";

		return true;
	}

	void
	PostProcessStack::disableSlotOccupants (EffectSlot slot) const noexcept
	{
		for ( const auto & occupant : m_slots[static_cast< size_t >(slot)] )
		{
			if ( occupant != nullptr )
			{
				/* ⚠️ The FLAG, not enable(false): the same recursion guard disableSlotSiblings()
				 * documents. */
				occupant->setEnabledFlag(false);
			}
		}
	}

	void
	PostProcessStack::syncMultiOccupantBypass (EffectSlot slot, bool bypassed) noexcept
	{
		const auto & occupants = m_slots[static_cast< size_t >(slot)];

		if ( bypassed )
		{
			for ( const auto & occupant : occupants )
			{
				if ( occupant != nullptr && occupant->isEnabled() )
				{
					/* The FLAG: a multi-occupant slot has no sibling to disable anyway. */
					occupant->setEnabledFlag(false);

					m_bypassedMultiOccupants.emplace_back(occupant);
				}
			}

			return;
		}

		if ( m_bypassedMultiOccupants.empty() )
		{
			return;
		}

		/* Only a member still filed in the slot comes back: removeEffect() may have taken one out
		 * while the bypass held. */
		for ( const auto & occupant : m_bypassedMultiOccupants )
		{
			if ( std::ranges::find(occupants, occupant) != occupants.end() )
			{
				occupant->setEnabledFlag(true);
			}
		}

		m_bypassedMultiOccupants.clear();
	}

	void
	PostProcessStack::rebuildOrderedEffects () noexcept
	{
		m_orderedEffects.clear();

		/* THE chain order: the slot table flattened in EffectSlot declaration order. */
		for ( const auto & slot : m_slots )
		{
			for ( const auto & effect : slot )
			{
				if ( effect != nullptr )
				{
					m_orderedEffects.emplace_back(effect);
				}
			}
		}
	}

	bool
	PostProcessStack::hasEnabledReflectionProvider () const noexcept
	{
		return std::ranges::any_of(m_orderedEffects, [] (const auto & effect) {
			return effect != nullptr && effect->isEnabled() && effect->providesReflections();
		});
	}

	bool
	PostProcessStack::hasEnabledPreTranslucencyEffect () const noexcept
	{
		return std::ranges::any_of(m_orderedEffects, [] (const auto & effect) {
			return effect != nullptr && effect->isEnabled() && isPreTranslucencySlot(effect->slot());
		});
	}

	bool
	PostProcessStack::hasEnabledIndirectDiffuseProvider (const FrameCapabilities & capabilities) const noexcept
	{
		return std::ranges::any_of(m_orderedEffects, [&capabilities] (const auto & effect) {
			return effect != nullptr && effect->isEnabled() && effect->providesIndirectDiffuse() && canOccupantRun(*effect, capabilities);
		});
	}

	float
	PostProcessStack::airReach (const FrameView & frameView, const Scenes::AtmosphericMedium * medium) const noexcept
	{
		const auto laysAir = [this] (EffectSlot slot) {
			const auto effect = this->enabledEffect(slot);

			return effect != nullptr && effect->isCreated() && effect->requiresSpriteLight();
		};

		const auto hasHaze = laysAir(EffectSlot::AerialPerspective);
		const auto hasFog = medium != nullptr && laysAir(EffectSlot::Fog);

		if ( !hasHaze && !hasFog )
		{
			return 0.0F;
		}

		auto reach = frameView.farPlane();

		if ( hasFog )
		{
			/* Past six times the length over which the fog stops two thirds of the light, nothing is left to see: the slices go where the air
			 * changes. The same limit as the march of VolumetricScattering. */
			if ( const auto density = medium->densityAt(frameView.position()[Base::Math::Y]); density > 1.0e-6F )
			{
				reach = std::min(reach, 6.0F / density);
			}

			if ( !hasHaze )
			{
				reach = std::min(reach, medium->maxDistance());
			}
		}

		return std::isfinite(reach) && reach > 0.0F ? reach : 0.0F;
	}

	AirDescription
	PostProcessStack::describeAir (const AirFrame & frame) const noexcept
	{
		AirDescription air;

		for ( const auto & effect : m_orderedEffects )
		{
			if ( effect != nullptr && effect->isEnabled() && effect->isCreated() && effect->requiresSpriteLight() )
			{
				effect->describeAir(frame, air);
			}
		}

		return air;
	}

	SmokeShadowSource
	PostProcessStack::prepareSmokeShadow (const Scenes::MediumVolumeSet & volumes, const FrameView & frameView) const noexcept
	{
		const auto effect = this->enabledEffect(EffectSlot::LocalMedia);

		return effect != nullptr && effect->isCreated() ? effect->prepareSmokeShadow(volumes, frameView) : SmokeShadowSource{};
	}

	void
	PostProcessStack::recordSmokeShadow (const Vulkan::CommandBuffer & commandBuffer) const noexcept
	{
		if ( const auto effect = this->enabledEffect(EffectSlot::LocalMedia); effect != nullptr && effect->isCreated() )
		{
			effect->recordSmokeShadow(commandBuffer);
		}
	}

	void
	PostProcessStack::recordMediaAhead (const Vulkan::CommandBuffer & commandBuffer, const Scenes::MediumVolumeSet & volumes) const noexcept
	{
		/* NOTE: The selected one: while nothing burns, none is enabled. */
		if ( const auto effect = this->selectedOccupant(EffectSlot::LocalMedia); effect != nullptr && effect->isCreated() )
		{
			effect->recordAhead(commandBuffer, volumes);
		}
	}

	void
	PostProcessStack::syncSlotPairings (const Scenes::MediumVolumeSet * clouds) const noexcept
	{
		/* ---- The cloud transmittance ----
		 * The producer is the enabled Clouds occupant; the consumers are the enabled light shafts,
		 * temporal anti-aliasing (what the flames ask of its history, the second channel), stars and
		 * lens flare, which run AFTER it in the chain. ⚠️ Paired only while the scene holds
		 * clouds: that is the executor's condition to run the producer (canOccupantRun(),
		 * PostProcessor::execute()), so the texture handed out is always this frame's. Refreshed
		 * every frame, and cleared otherwise, like the occlusion lane below. */
		{
			const auto producer = this->enabledEffect(EffectSlot::LocalMedia);
			const bool producing = clouds != nullptr && !clouds->empty() && producer != nullptr && producer->isReady();
			const auto * transmittance = producing ? producer->mediaTransmittanceTexture() : nullptr;
			const auto * standing = producing ? producer->mediaStandingTexture() : nullptr;

			for ( const auto slot : {EffectSlot::VolumetricLight, EffectSlot::TemporalAA, EffectSlot::Stars, EffectSlot::LensFlare} )
			{
				if ( const auto consumer = this->enabledEffect(slot); consumer != nullptr && consumer->consumesMediaTransmittance() )
				{
					consumer->setMediaTransmittanceSource(consumer->isCreated() ? transmittance : nullptr);
					consumer->setMediaStandingSource(consumer->isCreated() ? standing : nullptr);
				}
			}

			/* ---- What the fog and the water let through ----
			 * Both run before the shafts, which are added after the temporal resolve and asked nothing until then. */
			if ( const auto shafts = this->enabledEffect(EffectSlot::VolumetricLight); shafts != nullptr )
			{
				shafts->setLaidMediaSources({.fog = this->enabledEffect(EffectSlot::Fog).get(), .water = this->enabledEffect(EffectSlot::WaterVolume).get()});
			}

			/* ---- What burns, in the reflections ----
			 * The other way round: the consumer runs FIRST, and asks the producer to follow its rays. */
			if ( const auto consumer = this->enabledEffect(EffectSlot::Reflections); consumer != nullptr && consumer->consumesReflectedMedia() )
			{
				consumer->setReflectedMediaSource(producing && producer->isCreated() && clouds->combustionCount() > 0 ? producer.get() : nullptr);
			}

			/* ---- The media apart, laid by the fog ----
			 * The layer of the frame before is taken back first: the producer hands this frame's once it is written. */
			const auto fog = this->enabledEffect(EffectSlot::Fog);

			if ( fog != nullptr )
			{
				fog->setMediaLayer({});
			}

			if ( producer != nullptr )
			{
				producer->setMediaLayerConsumer(producing && fog != nullptr && fog->isCreated() && fog->isReady() ? fog.get() : nullptr);
			}
		}

		/* ---- The ambient-occlusion lane ----
		 * The producer is the enabled indirect-diffuse occupant, IF it can publish a lane; the
		 * consumer is the enabled ambient-occlusion occupant, IF it can read one. Both must hold
		 * their GPU resources: an un-created producer has no lane texture, and an un-created
		 * consumer is not recorded at all. */
		const auto producer = this->enabledEffect(EffectSlot::IndirectDiffuse);
		const auto consumer = this->enabledEffect(EffectSlot::AmbientOcclusion);

		const bool pairable =
			producer != nullptr && producer->isCreated() && producer->providesOcclusionLane() &&
			consumer != nullptr && consumer->isCreated() && consumer->consumesOcclusionLane();

		if ( pairable )
		{
			/* Bidirectional: the producer cannot reduce an occlusion without the consumer's
			 * range, and the consumer cannot read a lane it has not been handed. */
			producer->setOcclusionLaneEnabled(true, consumer->occlusionMaxDistance());

			/* ⚠️ Asked AFTER arming: an implementation may only expose its lane once armed. */
			consumer->setOcclusionLaneSource(producer->occlusionLaneTexture());

			return;
		}

		/* Not pairable: disarm BOTH sides every frame. The producer stops paying for a lane
		 * nobody reads, and — the load-bearing half — the consumer drops a pointer that would
		 * otherwise survive the removal of the producer that owns the texture. */
		if ( producer != nullptr && producer->providesOcclusionLane() )
		{
			producer->setOcclusionLaneEnabled(false, 0.0F);
		}

		if ( consumer != nullptr && consumer->consumesOcclusionLane() )
		{
			consumer->setOcclusionLaneSource(nullptr);
		}
	}

	bool
	PostProcessStack::syncCameraEffects (const Scenes::Component::Camera * camera, Renderer & renderer) noexcept
	{
		/* ⚠️ The camera REQUESTS, the user DISPOSES. These two effects are expensive (7 and 4
		 * passes) and intrusive, so a settings refusal wins over what the scene asked for and the
		 * effect is never materialized — `Core/Graphics/PostProcessing/{DepthOfField,MotionBlur}/Enabled`.
		 * Enforced HERE because this is the only place either effect comes into existence: the
		 * motion-blur refusal used to live in projet-alpha's Player at spawn time, so any demo
		 * calling Camera::enableMotionBlur() straight on the camera bypassed it entirely. */
		const bool wantDepthOfField = camera != nullptr && camera->isDepthOfFieldEnabled() && renderer.isDepthOfFieldAllowed();
		const bool wantMotionBlur = camera != nullptr && camera->isMotionBlurEnabled() && renderer.isMotionBlurAllowed();
		const bool wantBloom = camera != nullptr && camera->isBloomEnabled();
		const bool wantHDR = camera != nullptr && camera->isHDREnabled();

		const bool hasDepthOfField = m_cameraDepthOfField != nullptr;
		const bool hasMotionBlur = m_cameraMotionBlur != nullptr;
		const bool hasBloom = m_cameraGlare != nullptr;
		const bool hasHDR = m_cameraToneMapping != nullptr;

		if ( wantDepthOfField == hasDepthOfField && wantMotionBlur == hasMotionBlur && wantBloom == hasBloom && wantHDR == hasHDR )
		{
			return false;
		}

		const auto mainRenderTarget = renderer.mainRenderTarget();

		if ( mainRenderTarget == nullptr )
		{
			return false;
		}

		const auto & extent = mainRenderTarget->extent();

		/* NOTE: nothing to detach any more. The four photographic effects OWN their slots
		 * (DepthOfField, MotionBlur, Glare, ToneMapping, in that order by construction — optics,
		 * then exposure duration, then the glare scattered in the lens, then the sensor
		 * response), and the assignment at the end of this method is the whole placement. The
		 * erase-then-find_if-then-insert dance this replaced existed only because the chain was
		 * a flat vector in which their position had to be recomputed from the neighbours. */

		/* Depth of field materialization. */
		if ( wantDepthOfField && m_cameraDepthOfField == nullptr )
		{
			auto effect = std::make_shared< Effects::Camera::DepthOfField >(renderer);

			const auto created = effect->create(extent.width, extent.height);

			/* ⚠️ The photographic effects are created HERE, never by createAll(): their flag has
			 * to be raised on this path too, or the executor's "is it created" gate would skip
			 * the tone mapping and leave the frame in linear HDR. */
			effect->setCreatedFlag(created);

			if ( created )
			{
				m_cameraDepthOfField = std::move(effect);
			}
			else
			{
				TraceError{ClassId} << "Failed to materialize the camera depth of field effect !";
			}
		}
		else if ( !wantDepthOfField && m_cameraDepthOfField != nullptr )
		{
			/* Retire GPU resources once every in-flight frame is done with them. */
			renderer.deferredDestructor().retireAction([effect = std::move(m_cameraDepthOfField)] {
				effect->destroy();
			});

			m_cameraDepthOfField.reset();
		}

		/* Motion blur materialization. The smear happens DURING the exposure, on the image the
		 * optics have already formed — hence after the defocus — and before the glare scatters it
		 * and the sensor responds. Its length comes from the camera's shutter speed, so there is
		 * nothing photographic to pass here; the quality knobs are read from the settings by the
		 * effect itself. */
		if ( wantMotionBlur && m_cameraMotionBlur == nullptr )
		{
			auto effect = std::make_shared< Effects::Camera::MotionBlur >(renderer);

			const auto created = effect->create(extent.width, extent.height);

			/* ⚠️ The photographic effects are created HERE, never by createAll(): their flag has
			 * to be raised on this path too, or the executor's "is it created" gate would skip
			 * the tone mapping and leave the frame in linear HDR. */
			effect->setCreatedFlag(created);

			if ( created )
			{
				m_cameraMotionBlur = std::move(effect);
			}
			else
			{
				TraceError{ClassId} << "Failed to materialize the camera motion blur effect !";
			}
		}
		else if ( !wantMotionBlur && m_cameraMotionBlur != nullptr )
		{
			renderer.deferredDestructor().retireAction([effect = std::move(m_cameraMotionBlur)] {
				effect->destroy();
			});

			m_cameraMotionBlur.reset();
		}

		/* Lens glare materialization. Veiling glare is scattering INSIDE the lens, so it applies
		 * to the image the optics have already formed — after the defocus, before the sensor. */
		if ( wantBloom && m_cameraGlare == nullptr )
		{
			auto effect = std::make_shared< Effects::Camera::VeilingGlare >(renderer, Effects::Camera::VeilingGlare::Parameters{
				.threshold = camera->bloomThreshold(),
				.intensity = camera->bloomIntensity()
			});

			const auto created = effect->create(extent.width, extent.height);

			/* ⚠️ The photographic effects are created HERE, never by createAll(): their flag has
			 * to be raised on this path too, or the executor's "is it created" gate would skip
			 * the tone mapping and leave the frame in linear HDR. */
			effect->setCreatedFlag(created);

			if ( created )
			{
				m_cameraGlare = std::move(effect);
			}
			else
			{
				TraceError{ClassId} << "Failed to materialize the camera bloom effect !";
			}
		}
		else if ( !wantBloom && m_cameraGlare != nullptr )
		{
			renderer.deferredDestructor().retireAction([effect = std::move(m_cameraGlare)] {
				effect->destroy();
			});

			m_cameraGlare.reset();
		}

		/* HDR (tone mapping) materialization. The tone mapping OWNS the bloom application
		 * (folded composite): its pipeline variant is baked at create() time, so a bloom
		 * (de)materialization above forces the tone mapping to rebuild with/without the
		 * glare sampler. Rare event (a camera toggling its glare), and the auto-exposure
		 * re-adapts within a second. */
		const bool bloomPresenceChanged = wantBloom != hasBloom;

		if ( m_cameraToneMapping != nullptr && ( !wantHDR || bloomPresenceChanged ) )
		{
			renderer.deferredDestructor().retireAction([effect = std::move(m_cameraToneMapping)] {
				effect->destroy();
			});

			m_cameraToneMapping.reset();

			/* The glare loses its consumer: restore the bloom's own composite pass. */
			if ( !wantHDR && m_cameraGlare != nullptr )
			{
				std::static_pointer_cast< Effects::Camera::VeilingGlare >(m_cameraGlare)->setCompositeBypassed(false);
			}
		}

		if ( wantHDR && m_cameraToneMapping == nullptr )
		{
			auto effect = std::make_shared< Effects::Camera::ToneMapping >(renderer);

			/* Pair the camera glare with its consumer: the tone mapping samples the bloom
			 * chain directly and the bloom skips its own full-res composite pass. */
			if ( m_cameraGlare != nullptr )
			{
				auto bloom = std::static_pointer_cast< Effects::Camera::VeilingGlare >(m_cameraGlare);

				effect->setGlareSource(bloom);
				bloom->setCompositeBypassed(true);
			}

			const auto created = effect->create(extent.width, extent.height);

			/* ⚠️ The photographic effects are created HERE, never by createAll(): their flag has
			 * to be raised on this path too, or the executor's "is it created" gate would skip
			 * the tone mapping and leave the frame in linear HDR. */
			effect->setCreatedFlag(created);

			if ( created )
			{
				m_cameraToneMapping = std::move(effect);
			}
			else
			{
				TraceError{ClassId} << "Failed to materialize the camera tone mapping effect !";
			}
		}

		/* Publish the surviving photographic effects into their own slots. Their place in the
		 * chain — after every scene effect, before anything display-referred — is the slot
		 * order itself, so there is no position left to compute. */
		const auto publish = [this] (EffectSlot slot, const std::shared_ptr< IndirectPostProcessEffect > & effect) {
			auto & occupants = m_slots[static_cast< size_t >(slot)];

			for ( const auto & previous : occupants )
			{
				if ( previous != nullptr && previous != effect )
				{
					previous->setOwnerStack(nullptr);
				}
			}

			occupants.clear();

			if ( effect != nullptr )
			{
				effect->setOwnerStack(this);

				occupants.emplace_back(effect);
			}
		};

		publish(EffectSlot::DepthOfField, m_cameraDepthOfField);
		publish(EffectSlot::MotionBlur, m_cameraMotionBlur);
		publish(EffectSlot::Glare, m_cameraGlare);
		publish(EffectSlot::ToneMapping, m_cameraToneMapping);

		this->rebuildOrderedEffects();

		return true;
	}

	std::shared_ptr< Effects::Camera::ToneMapping >
	PostProcessStack::cameraToneMapping () const noexcept
	{
		/* NOTE: m_cameraToneMapping is only ever assigned a ToneMapping (materialized above). */
		return std::static_pointer_cast< Effects::Camera::ToneMapping >(m_cameraToneMapping);
	}

	std::shared_ptr< Effects::Camera::DepthOfField >
	PostProcessStack::cameraDepthOfField () const noexcept
	{
		/* NOTE: m_cameraDepthOfField is only ever assigned a DepthOfField (materialized above). */
		return std::static_pointer_cast< Effects::Camera::DepthOfField >(m_cameraDepthOfField);
	}

	bool
	PostProcessStack::createAll (uint32_t width, uint32_t height) const noexcept
	{
		auto success = true;

		/* ⚠️ SELECTED occupants only, and this is the whole of the lazy residency: a slot holds
		 * both lanes of its concept, and the one nobody asked for must not allocate a render
		 * target, a pipeline or a descriptor set. Creating everything here — which this method
		 * did until Sep 2026 — defeated the residency at scene load, before a single frame had
		 * run. The alternative is materialized by syncSlotSelection() the frame it is selected. */
		for ( size_t index = 0; index < EffectSlotCount; ++index )
		{
			const auto slot = static_cast< EffectSlot >(index);

			if ( !isChainSlot(slot) )
			{
				continue;
			}

			for ( const auto & effect : m_slots[index] )
			{
				if ( effect == nullptr )
				{
					continue;
				}

				/* The Custom slot is the only multi-occupant one: everything filed there runs,
				 * so everything filed there is created. */
				if ( !isMultiOccupantSlot(slot) && effect != this->selectedOccupant(slot) )
				{
					continue;
				}

				const auto created = effect->create(width, height);

				/* ⚠️ The flag is what keeps a failed effect OUT of the recording. The loop no
				 * longer returns on the first failure either: stopping there left the untouched
				 * effects un-created too, and they were recorded exactly like the one that
				 * failed. */
				effect->setCreatedFlag(created);

				if ( !created )
				{
					/* Latched, so the per-frame sync does not retry it forever, and so the slot
					 * falls back to the sibling lane instead of going dark. */
					effect->setCreationFailedFlag();

					TraceError{ClassId} << "Failed to create the '" << effect->label() << "' effect of the post-process stack !";

					success = false;
				}
			}
		}

		return success;
	}

	void
	PostProcessStack::destroyAll () const noexcept
	{
		for ( const auto & effect : m_orderedEffects )
		{
			/* ⚠️ isCreated() is not a micro-optimisation here: since the lazy residency a stack
			 * routinely holds occupants that were NEVER created, and an effect's destroy()
			 * releases members it only ever assigned in create(). */
			if ( effect != nullptr && effect->isCreated() )
			{
				effect->destroy();
				effect->setCreatedFlag(false);
			}
		}
	}

	bool
	PostProcessStack::resizeAll (uint32_t width, uint32_t height) const noexcept
	{
		auto success = true;

		for ( const auto & effect : m_orderedEffects )
		{
			if ( effect == nullptr )
			{
				continue;
			}

			/* A new extent is new information: a creation that failed at the previous size gets
			 * a fresh chance, on this occupant and on the alternative nobody has selected yet. */
			effect->clearCreationFailure();

			/* ⚠️⚠️ An occupant that was never created must NOT be resized, and this is the
			 * sharpest trap of the lazy residency: resize() DESTROYS then CREATES, and the line
			 * below raises the created flag on its result — so a resident alternative nobody
			 * ever selected would quietly MATERIALIZE ITSELF at the first window resize, and the
			 * whole laziness would evaporate on a gesture that has nothing to do with it. */
			if ( !effect->isCreated() )
			{
				continue;
			}

			/* ⚠️ resize() DESTROYS then creates: a failure here leaves the effect in the chain
			 * with its resources already gone, which is the second way an un-created effect used
			 * to reach the recording. */
			const auto resized = effect->resize(width, height);

			effect->setCreatedFlag(resized);

			if ( !resized )
			{
				/* Latched like a failed creation: the effect has no resources any more, and
				 * retrying the same size every frame would only repeat the failure. */
				effect->setCreationFailedFlag();

				TraceError{ClassId} << "Failed to resize the '" << effect->label() << "' effect of the post-process stack !";

				success = false;
			}
		}

		return success;
	}

	bool
	PostProcessStack::requiresHDR () const noexcept
	{
		return std::ranges::any_of(m_orderedEffects, [] (const auto & effect) {
			return effect != nullptr && effect->requiresHDR();
		});
	}

	bool
	PostProcessStack::requiresDepth () const noexcept
	{
		return std::ranges::any_of(m_orderedEffects, [] (const auto & effect) {
			return effect != nullptr && effect->requiresDepth();
		});
	}

	bool
	PostProcessStack::requiresNormals () const noexcept
	{
		return std::ranges::any_of(m_orderedEffects, [] (const auto & effect) {
			return effect != nullptr && effect->requiresNormals();
		});
	}

	bool
	PostProcessStack::requiresMaterialProperties () const noexcept
	{
		return std::ranges::any_of(m_orderedEffects, [] (const auto & effect) {
			return effect != nullptr && effect->requiresMaterialProperties();
		});
	}

	bool
	PostProcessStack::requiresAlbedo () const noexcept
	{
		return std::ranges::any_of(m_orderedEffects, [] (const auto & effect) {
			return effect != nullptr && effect->requiresAlbedo();
		});
	}

	bool
	PostProcessStack::requiresVelocity () const noexcept
	{
		return std::ranges::any_of(m_orderedEffects, [] (const auto & effect) {
			return effect != nullptr && effect->requiresVelocity();
		});
	}

	bool
	PostProcessStack::requiresSpriteLight () const noexcept
	{
		return std::ranges::any_of(m_orderedEffects, [] (const auto & effect) {
			return effect != nullptr && effect->requiresSpriteLight();
		});
	}

	bool
	PostProcessStack::requiresLightSet () const noexcept
	{
		return std::ranges::any_of(m_orderedEffects, [] (const auto & effect) {
			return effect != nullptr && effect->requiresLightSet();
		});
	}

	bool
	PostProcessStack::requiresJitter () const noexcept
	{
		/* ⚠️ ENABLED occupants only. m_orderedEffects holds every RESIDENT occupant, selected or
		 * not, so a TAA switched off by selection kept the projection jittering with nothing left
		 * to resolve it: the whole frame shimmered on a static camera (measured 2026-09-13, the
		 * brick cube of light-and-shadow-debug moving on 64 % of its pixels). Fixed the same day. */
		return std::ranges::any_of(m_orderedEffects, [] (const auto & effect) {
			return effect != nullptr && effect->isEnabled() && effect->requiresJitter();
		});
	}

	void
	PostProcessStack::publishFrameDiagnostics (const FrameDiagnostics & diagnostics) noexcept
	{
		const Base::MutexLock lock{m_frameDiagnosticsAccess};

		m_frameDiagnostics = diagnostics;
	}

	FrameDiagnostics
	PostProcessStack::frameDiagnostics () const noexcept
	{
		const Base::MutexLock lock{m_frameDiagnosticsAccess};

		return m_frameDiagnostics;
	}
}
