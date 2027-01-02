/*
 * src/Scenes/Scene.lighting.cpp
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

#include "Scene.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "BaseUtility.hpp"
#include "BlobTrait.hpp"
#include "Graphics/Air.hpp"
#include "Graphics/AirGrid.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/CelestialBody.hpp"
#include "Graphics/Compute/IBLBaker.hpp"
#include "Graphics/Effects/Shared/MediumVolumeGLSL.hpp"
#include "Graphics/FrameView.hpp"
#include "Graphics/IBLTexture.hpp"
#include "Graphics/PostProcessStack.hpp"
#include "Graphics/Renderable/AbstractBackground.hpp"
#include "Graphics/Renderable/DynamicSkyResource.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/SeaCaustics.hpp"
#include "Graphics/SkyAtmosphere.hpp"
#include "Graphics/SkyEnvironment.hpp"
#include "Graphics/SmokeShadow.hpp"
#include "Graphics/StorageTexture3D.hpp"
#include "Graphics/TextureResource/TextureCubemap.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "Math/Base.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Vector.hpp"
#include "Mutex.hpp"
#include "Scenes/AtmosphericMedium.hpp"
#include "Scenes/AVConsole/AbstractVirtualDevice.hpp"
#include "Scenes/AVConsole/Manager.hpp"
#include "Scenes/BindlessTextureSet.hpp"
#include "Scenes/Component/DirectionalLight.hpp"
#include "Scenes/DirectionalShadowOptions.hpp"
#include "Scenes/LightSet.hpp"
#include "Scenes/MediumVolumeSet.hpp"
#include "Scenes/RenderBatch.hpp"
#include "Scenes/SeaLevelInterface.hpp"
#include "Scenes/SeaLight.hpp"
#include "Scenes/StaticEntity.hpp"
#include "Scenes/WaterMedium.hpp"
#include "Tracer.hpp"
#include "Vulkan/TextureInterface.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class CommandBuffer;
}

namespace EmEn::Scenes
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Graphics;

	bool
	Scene::applyBackgroundLighting (const BackgroundLightingOptions & options) noexcept
	{
		if ( m_backgroundResource == nullptr )
		{
			Tracer::warning(ClassId, "There is no background to derive the lighting from !");

			return false;
		}

		/* ⚠️ Enable the light set NOW, not at application time: LightSet::initialize() runs
		 * once at scene enabling and skips a disabled set — a deferred enable would leave the
		 * whole scene without light buffers, hence without a single lighted render program. */
		m_lightSet.enable();

		/* ⚠️ NEVER apply from here: this entry point runs on the CALLER's thread (a console
		 * TCP thread, an input event callback, a demo constructor...) while the application
		 * creates entities and lights — logic-thread work. The request is polled and honored
		 * by Scene::processLogics() as soon as the background resource is loaded. */
		m_backgroundLightingOptions = options;
		m_backgroundLightingRequested = true;

		return true;
	}

	void
	Scene::applyBackgroundLightingNow () noexcept
	{
		/* The entity holding a derived directional light sits toward the celestial body: the
		 * component default behavior shines along -normalize(position), i.e. from the body to
		 * the scene. The magnitude itself is irrelevant to the light. */
		constexpr auto StarEntityDistance{1000.0F};

		const auto & background = *m_backgroundResource;
		const auto & options = m_backgroundLightingOptions;

		m_backgroundLightingRequested = false;

		m_lightSet.enable();

		/* RE-APPLICATION (background switch): the stars of the previous sky must go away,
		 * or every switch would stack directional lights. */
		for ( const auto & entityName : m_backgroundStarEntities )
		{
			this->removeStaticEntity(entityName);
		}

		m_backgroundStarEntities.clear();

		/* The applyAmbient contract gates the IBL diffuse: when the sky drives the ambient,
		 * the baked irradiance cubemap replaces the flat scalar term in the ambient pass
		 * (refreshAmbientLightProperties pushes a ZERO intensity to the view UBOs — a
		 * directional E(n) and a flat scalar would double-count the same sky). The LightSet
		 * still records the photometric values: post-process effects read them dynamically. */
		m_IBLAmbientEnabled = options.applyAmbient;

		if ( options.applyAmbient )
		{
			m_lightSet.setAmbientLightColor(background.averageColor());
			m_lightSet.setAmbientLightIntensity(background.ambientIlluminance());
		}

		if ( options.applyStars )
		{
			uint32_t starIndex = 0;

			for ( const auto & star : background.stars() )
			{
				const auto entityName = background.name() + CelestialBody::typeName(star.type()) + std::to_string(starIndex++);

				CartesianFrame< float > coordinates;
				coordinates.setPosition(star.direction() * StarEntityDistance);

				const auto entity = this->createStaticEntity(entityName, coordinates);

				if ( entity == nullptr )
				{
					TraceError{ClassId} << "Unable to create the static entity '" << entityName << "' for a background star !";

					continue;
				}

				const auto setup = [&star] (auto & light) {
					light.setColor(star.color());
					/* The celestial body illuminance is in lux, the directional light unit. */
					light.setIlluminance(star.illuminance());
				};

				/* ONE shadow policy type for every derived directional light — a background star
				 * here, an asset light in SceneDataConsumer — so the dispatch lives with the options. */
				const auto component = options.shadows.build(*entity, entityName, setup);

				if ( component == nullptr )
				{
					TraceError{ClassId} << "Unable to create the directional light '" << entityName << "' from a background star !";
				}
				else
				{
					m_backgroundStarEntities.emplace_back(entityName);
				}
			}
		}

		this->refreshAmbientLightProperties();

		/* The lighting derivation IS scene content for a probe: the sun and the ambient
		 * just arrived (possibly SECONDS after scene build — this waits on the async
		 * background resource load), so everything a once-probe baked before this point
		 * was captured UNLIT (measured: pitch-black floor in the reflexion-debug once-probe
		 * when the bake won the race against the BlueSky load). Same contract as
		 * setBackground(): re-bake the on-demand targets (deferred flag, thread-safe). */
		this->signalOnDemandRenderTargets();
	}

	void
	Scene::refreshAmbientLightProperties () const noexcept
	{
		const auto & color = m_lightSet.ambientEmissionChromaticity();
		/* ⚠️ THE single site of the rule — see effectiveAmbientIlluminance(). */
		const auto intensity = this->effectiveAmbientIlluminance();

		/* NOTE: 1.0 is the neutral IBL scale when no background declares a luminance. */
		const auto environmentLuminance = m_backgroundResource != nullptr ? m_backgroundResource->luminance() : 1.0F;

		/* The diffuse IBL leg belongs to whoever computes it — see updateIBLDiffuseOwnership(). */
		const auto IBLDiffuseWeight = m_IBLDiffuseWeight;

		if ( const auto renderTarget = m_AVConsoleManager.graphicsRenderer().mainRenderTarget(); renderTarget != nullptr )
		{
			renderTarget->viewMatrices().updateAmbientLightProperties(color, intensity, environmentLuminance, IBLDiffuseWeight);
		}

		const auto updateTarget = [&color, intensity, environmentLuminance, IBLDiffuseWeight] (const std::shared_ptr< RenderTarget::Abstract > & renderTarget) {
			renderTarget->viewMatrices().updateAmbientLightProperties(color, intensity, environmentLuminance, IBLDiffuseWeight);
		};

		this->forEachRenderToView(updateTarget);
		this->forEachRenderToTexture(updateTarget);
	}

	void
	Scene::updateCSMCascades (const std::shared_ptr< RenderTarget::Abstract > & mainRenderTarget) const noexcept
	{
		/* ⚠️ The guarded emptiness test that used to stand here was a check-then-act: the lock was
		 * released before anything was done with what it protected, so it decided nothing it could
		 * enforce. It is not replaced — an empty shadow-map list simply means every light below fails
		 * its own usesCSM() / isShadowCastingEnabled() test, at no measurable cost. */
		if ( mainRenderTarget == nullptr )
		{
			return;
		}

		/* Get frustum corners from the View's matrices (which come from the connected camera). */
		const auto & viewMatrices = mainRenderTarget->viewMatrices();
		const std::array< Vector< 3, float >, 8 > frustumCorners = viewMatrices.getFrustumCornersWorld();

		/* Get near and far planes from the view matrices. */
		const float nearPlane = viewMatrices.nearPlane();
		const float farPlane = viewMatrices.farPlane();

		/* Update all CSM-enabled directional lights with the camera frustum.
		 * NOTE: We iterate through lights because they know their direction.
		 * ⚠️ The light-set mutex guards the CONTAINER, so it is held for the copy only — never for
		 * updateCascades(). This runs on the LOGIC thread every tick while the render thread takes
		 * the same mutex to snapshot the light lists (renderLightedSelection()); refitting the
		 * cascades under it made the logic cycle wait behind the render thread, measured as one
		 * futex block per tick on game-logic. The cascade matrices themselves reach the render
		 * thread through the two-state contract (publishStateForRendering()), not through this lock. */
		std::vector< std::shared_ptr< Component::DirectionalLight > > cascadedLights;

		m_lightSet.forEachDirectionalLight([&cascadedLights] (const auto & light) {
			if ( light->usesCSM() && light->isShadowCastingEnabled() )
			{
				cascadedLights.push_back(light);
			}
		});

		for ( const auto & light : cascadedLights )
		{
			light->updateCascades(frustumCorners, nearPlane, farPlane);
		}
	}

	void
	Scene::updateCloudShadows () const noexcept
	{
		const auto sun = m_lightSet.mainDirectionalLight();
		const auto shadowMapIndex = m_mediumVolumeSet.shadowMapBindlessIndex();
		const auto camera = m_AVConsoleManager.getPrimaryVideoDevice();

		const auto casting = sun != nullptr && camera != nullptr && m_mediumVolumeSet.cloudCount() > 0 && shadowMapIndex != MediumVolumeSet::NoShadowMap;

		/* ⚠️ The light-set mutex guards the CONTAINER: copy, then work outside it (updateCSMCascades()). */
		std::vector< std::shared_ptr< Component::DirectionalLight > > directionalLights;

		m_lightSet.forEachDirectionalLight([&directionalLights] (const auto & light) {
			directionalLights.push_back(light);
		});

		for ( const auto & light : directionalLights )
		{
			if ( casting && light == sun )
			{
				light->updateCloudShadow(shadowMapIndex, camera->getWorldCoordinates().position(), m_mediumVolumeSet.shadowMapCoverage(), m_mediumVolumeSet.shadowMapResolution());
			}
			else
			{
				light->disableCloudShadow();
			}
		}
	}

	void
	Scene::recordCloudShadowMap (const Vulkan::CommandBuffer & commandBuffer, Graphics::Renderer & renderer, const Base::Math::Vector< 3, float > & viewPosition) noexcept
	{
		if ( m_mediumVolumeSet.cloudCount() == 0 )
		{
			return;
		}

		/* The state THIS frame latched (beginRenderFrame()): the scene's own, never a copy kept by the renderer — the
		 * sun included (which light it is, whether it is on). */
		const auto & sun = m_lightSet.publishedMainLight(m_frameReadStateIndex);

		if ( sun.light == nullptr || !sun.enabled )
		{
			return;
		}

		m_mediumVolumeSet.recordShadowMap(commandBuffer, renderer, m_bindlessTextureSet, *sun.light, m_frameReadStateIndex, viewPosition);
	}

	void
	Scene::prepareSmokeShadow (const Graphics::Renderer & renderer, const Graphics::ViewMatricesInterface & viewMatrices) noexcept
	{
		m_smokeShadow.casters = 0;

		/* Without the chain nothing draws the smoke. ⚠️ What the frame before decided: this one has not yet. The textures stay filed. */
		if ( m_postProcessStack == nullptr || !renderer.needsInternalTarget() )
		{
			return;
		}

		const auto source = m_postProcessStack->prepareSmokeShadow(m_mediumVolumeSet, Graphics::FrameView{viewMatrices, m_frameReadStateIndex});

		if ( source.density != m_smokeShadowSource.density || source.boxes != m_smokeShadowSource.boxes )
		{
			for ( const auto * const texture : {m_smokeShadowSource.density.get(), m_smokeShadowSource.boxes.get()} )
			{
				if ( texture != nullptr )
				{
					m_bindlessTextureSet.unregisterTexture3D(texture);
				}
			}

			m_smokeShadowSource = source;

			if ( source.density != nullptr && source.boxes != nullptr )
			{
				/* The clouds of a full scene must never take the place of these two, nor the reverse. */
				static_assert(Graphics::BindlessTextureManager::ReducedMaxTextures3D >= Graphics::MaxCloudVolumes + 2, "The reduced bindless 3D array must hold every cloud and the shadow of the smoke.");

				m_smokeShadow.densitySlot = m_bindlessTextureSet.registerTexture3D(source.density);
				m_smokeShadow.boxesSlot = m_bindlessTextureSet.registerTexture3D(source.boxes);

				if ( m_smokeShadow.densitySlot == UINT32_MAX || m_smokeShadow.boxesSlot == UINT32_MAX )
				{
					TraceError{ClassId} << "The smoke of the explosions cannot be filed in the bindless table: it shades nothing.";
				}
			}
		}

		if ( m_smokeShadow.densitySlot != UINT32_MAX && m_smokeShadow.boxesSlot != UINT32_MAX )
		{
			m_smokeShadow.casters = source.casters;
		}
	}

	void
	Scene::prepareAirGrid (Graphics::Renderer & renderer, const Graphics::ViewMatricesInterface & viewMatrices) noexcept
	{
		m_airGridAccess = {};

		/* ⚠️ What the frame before decided, as for the smoke: what lays the air on this one may still change. The sprites then find a clear air in the
		 * grid, or take the one of the surface behind them, for one frame. */
		if ( m_postProcessStack == nullptr || !renderer.needsInternalTarget() )
		{
			return;
		}

		const auto reach = m_postProcessStack->airReach(Graphics::FrameView{viewMatrices, m_frameReadStateIndex}, m_atmosphericMedium.isEnabled() ? &m_atmosphericMedium : nullptr);

		if ( reach <= 0.0F )
		{
			return;
		}

		auto grid = renderer.airGrid().request();

		if ( grid == nullptr )
		{
			return;
		}

		if ( grid != m_airGrid )
		{
			if ( m_airGrid != nullptr )
			{
				m_bindlessTextureSet.unregisterTexture3D(m_airGrid.get());
			}

			/* The clouds of a full scene must never take its place, nor the reverse. */
			static_assert(Graphics::BindlessTextureManager::ReducedMaxTextures3D >= Graphics::MaxCloudVolumes + 3, "The reduced bindless 3D array must hold every cloud, the shadow of the smoke and the air.");

			m_airGrid = std::move(grid);
			m_airGridSlot = m_bindlessTextureSet.registerTexture3D(m_airGrid);

			if ( m_airGridSlot == UINT32_MAX )
			{
				TraceError{ClassId} << "The grid of the air cannot be filed in the bindless table: the sprites take the air of what stands behind them.";
			}
		}

		if ( m_airGridSlot != UINT32_MAX )
		{
			m_airGridAccess = {.slotPlusOne = m_airGridSlot + 1U, .reach = reach};
		}
	}

	bool
	Scene::hasFloatingSprites () const noexcept
	{
		const auto holdsOne = [] (const RenderBatch::List & list) {
			return std::ranges::any_of(list.batches(), [] (const auto & batch) {
				return batch.renderableInstance().isFloatingOverlay(batch.subGeometryIndex());
			});
		};

		return holdsOne(m_renderLists[Translucent]) || holdsOne(m_renderLists[TranslucentLighted]) || holdsOne(m_renderLists[TranslucentInFront]) || holdsOne(m_renderLists[TranslucentInFrontLighted]);
	}

	void
	Scene::recordSmokeShadow (const Vulkan::CommandBuffer & commandBuffer) const noexcept
	{
		if ( m_smokeShadow.casters != 0 && m_postProcessStack != nullptr )
		{
			m_postProcessStack->recordSmokeShadow(commandBuffer);
		}
	}

	void
	Scene::recordMediaAhead (const Vulkan::CommandBuffer & commandBuffer) const noexcept
	{
		if ( m_postProcessStack != nullptr && m_mediumVolumeSet.needsCombustion() )
		{
			m_postProcessStack->recordMediaAhead(commandBuffer, m_mediumVolumeSet);
		}
	}

	void
	Scene::syncSeaLight () noexcept
	{
		SeaLight seaLight{};

		/* NOTE: The sea as the render thread reads it everywhere (Graphics::Renderer, the frame's sea). */
		const auto * sea = m_seaLevel.get();
		const auto * water = sea != nullptr ? sea->waterMedium() : nullptr;
		const Graphics::SeaCaustics * caustics = nullptr;

		if ( water != nullptr && this->isSeaLightEnabled() )
		{
			/* What a metre of the light's own path takes: the absorption and the backscattering (the forward
			 * scattering keeps the light going down). The lit shader divides the depth by the refracted cosine. */
			const auto attenuation = water->diffuseAttenuation(1.0F);

			seaLight.attenuation = {attenuation[Base::Math::X], attenuation[Base::Math::Y], attenuation[Base::Math::Z]};
			seaLight.level = sea->getLevel();
			seaLight.enabled = true;

			caustics = sea->caustics();
		}

		/* The textures the caustics read, in the bindless table: the ones of this frame replace the ones filed before
		 * (another sea, a sea gone, or a sea whose GPU resources were created anew). */
		SeaLightTextures wanted{};

		if ( caustics != nullptr )
		{
			wanted = {caustics->curvature[0], caustics->curvature[1], caustics->curvature[2], caustics->shelter, caustics->displacement[0], caustics->displacement[1], caustics->displacement[2]};
		}

		const auto sameTextures = std::equal(wanted.cbegin(), wanted.cend(), m_seaLightTextures.cbegin(), [] (const auto & texture, const auto & filed) {
			return texture == filed.texture;
		});

		if ( !sameTextures )
		{
			this->withdrawSeaLightTextures();

			/* NOTE: Kept even when the filing below fails: it is tried once for a set of textures, not every frame. */
			std::ranges::transform(wanted, m_seaLightTextures.begin(), [] (const auto & texture) {
				return FiledSeaLightTexture{.texture = texture, .slot = SeaLight::NoTexture};
			});

			if ( caustics != nullptr && !this->fileSeaLightTextures() )
			{
				TraceError{ClassId} << "The textures of the sea's caustics cannot be filed in the bindless table: the sea draws no caustics.";

				this->withdrawSeaLightTextures();
			}
		}

		if ( caustics != nullptr && m_seaLightTextures[6].slot != SeaLight::NoTexture )
		{
			seaLight.cascadeSizes = caustics->cascadeSizes;
			seaLight.strength = caustics->strength;
			seaLight.shelterRectangle = caustics->shelterRectangle;
			seaLight.shelteredShares = caustics->shelteredShares;
			seaLight.softening = caustics->softening;
			seaLight.curvatureSlots = {m_seaLightTextures[0].slot, m_seaLightTextures[1].slot, m_seaLightTextures[2].slot};
			seaLight.shelterSlot = m_seaLightTextures[3].slot;
			seaLight.fadeDepth = caustics->fadeDepth;
			seaLight.temporalResponse = caustics->temporalResponse;
			seaLight.displacementSlots = {m_seaLightTextures[4].slot, m_seaLightTextures[5].slot, m_seaLightTextures[6].slot};
			seaLight.finestCell = caustics->finestCell;
			seaLight.reach = caustics->reach;
			seaLight.rootMeanSquareHeights = caustics->rootMeanSquareHeights;
		}

		const Base::MutexLock lock{m_seaLightAccess};

		m_seaLight = seaLight;
	}

	Graphics::ViewSea
	Scene::viewSea () const noexcept
	{
		Graphics::ViewSea sea{};

		if ( m_seaLevel == nullptr )
		{
			return sea;
		}

		sea.level = m_seaLevel->getLevel();
		sea.present = true;

		/* NOTE: A sea at rest, or one whose textures the table refused, left the defaults there: no texture, no height. */
		const Base::MutexLock lock{m_seaLightAccess};

		sea.displacementSlots = m_seaLight.displacementSlots;
		sea.finestCell = m_seaLight.finestCell;
		sea.reach = m_seaLight.reach;
		sea.cascadeSizes = m_seaLight.cascadeSizes;
		sea.shelterSlot = m_seaLight.shelterSlot;
		sea.shelterRectangle = m_seaLight.shelterRectangle;
		sea.shelteredShares = m_seaLight.shelteredShares;
		sea.rootMeanSquareHeights = m_seaLight.rootMeanSquareHeights;

		return sea;
	}

	void
	Scene::withdrawSeaLightTextures () noexcept
	{
		for ( auto & filed : m_seaLightTextures )
		{
			if ( filed.slot != SeaLight::NoTexture )
			{
				m_bindlessTextureSet.unregisterTexture2D(filed.texture.get());

				filed.slot = SeaLight::NoTexture;
			}
		}
	}

	bool
	Scene::fileSeaLightTextures () noexcept
	{
		for ( auto & filed : m_seaLightTextures )
		{
			if ( filed.texture == nullptr || !filed.texture->isCreated() )
			{
				return false;
			}

			filed.slot = m_bindlessTextureSet.registerTexture2D(filed.texture);

			if ( filed.slot == SeaLight::NoTexture )
			{
				return false;
			}
		}

		return true;
	}

	void
	Scene::updateSeaLight () const noexcept
	{
		SeaLight seaLight{};

		{
			const Base::MutexLock lock{m_seaLightAccess};

			seaLight = m_seaLight;
		}

		/* ⚠️ The light-set mutex guards the CONTAINER: copy, then work outside it (updateCSMCascades()). */
		std::vector< std::shared_ptr< Component::DirectionalLight > > directionalLights;

		m_lightSet.forEachDirectionalLight([&directionalLights] (const auto & light) {
			directionalLights.push_back(light);
		});

		/* Every directional light goes through the same water: the moon's light is absorbed and focused like the sun's. */
		for ( const auto & light : directionalLights )
		{
			light->updateSeaLight(seaLight);
		}
	}

	float
	Scene::effectiveAmbientIlluminance () const noexcept
	{
		/* When the sky drives the ambient (applyAmbient), the ambient pass reads the baked
		 * irradiance cubemap instead, so the scalar term must be ZERO or the same sky is counted
		 * twice. The LightSet keeps the manifest value for whoever reads the sky's photometry. */
		return m_IBLAmbientEnabled ? 0.0F : m_lightSet.ambientLightIntensity();
	}

	void
	Scene::updateIBLDiffuseOwnership () noexcept
	{
		/* NOTE: The rendering thread's answer for its last frame, never the chain itself: that thread rebuilds the
		 * ordered effect list, enables and disables its effects and stores the frame's acceleration structure, so
		 * walking the chain from here raced all three (ThreadSanitizer). The worst case is one frame of the previous
		 * weight. */
		const auto owned = m_indirectDiffuseProvided.load(std::memory_order_relaxed);
		const auto wanted = owned ? 0.0F : 1.0F;

		if ( Base::Utility::isZero(wanted - m_IBLDiffuseWeight) )
		{
			return;
		}

		m_IBLDiffuseWeight = wanted;

		this->refreshAmbientLightProperties();

		TraceDebug{ClassId} << "The indirect diffuse is now owned by " << (owned ? "the post-process provider (RTGI): the ambient pass' diffuse IBL leg is OFF." : "the raster: the ambient pass' diffuse IBL leg is ON.");
	}

	bool
	Scene::updateDynamicSkyIBL () noexcept
	{
		const auto background = m_backgroundResource;
		const auto * dynamicSky = (background != nullptr ? std::as_const(*background).as< Graphics::Renderable::DynamicSkyResource >() : nullptr);

		if ( dynamicSky == nullptr )
		{
			return false;
		}

		const auto atmosphere = dynamicSky->atmosphere();

		if ( atmosphere == nullptr )
		{
			return true;
		}

		auto publication = atmosphere->environment().takePublication();

		if ( !publication.has_value() )
		{
			return true;
		}

		/* The three slots of one complete set (the irradiance below, under the applyAmbient contract). The set stays
		 * untouched until RingSize − 1 newer ones replaced it: no frame in flight reads it while it is rewritten. */
		m_bindlessTextureSet.setEnvironmentCubemap(publication->environment);
		m_bindlessTextureSet.setPrefilteredCubemap(publication->prefiltered);
		m_IBLBakedIrradiance = publication->irradiance;

		/* A set an IMMEDIATE cycle completed (a time-of-day jump) steps the ambient and the reflections now: a temporal
		 * discontinuity, published with the next slot (graphics doc 13-12 § 43). */
		if ( publication->immediate )
		{
			this->raiseTemporalDiscontinuity();
		}

		/* A picture sky adopted later is baked afresh, even the one baked before this sky. */
		m_IBLBakedSource = nullptr;

		/* The once-probes captured a sky: re-rendered when the sun moved enough (deferred flag, thread-safe). */
		const auto cosResignal = std::cos(ProbeResignalAngle * (std::numbers::pi_v< float > / 180.0F));

		if ( !m_IBLProbeSignalled || Math::Vector< 3, float >::dotProduct(publication->sunDirection, m_IBLProbeSunDirection) < cosResignal )
		{
			this->signalOnDemandRenderTargets();

			m_IBLProbeSunDirection = publication->sunDirection;
			m_IBLProbeSignalled = true;
		}

		return true;
	}

	void
	Scene::updateEnvironmentIBL () noexcept
	{
		/* A dynamic sky bakes its own IBL, amortised over frames (Graphics::SkyEnvironment). */
		if ( this->updateDynamicSkyIBL() )
		{
			this->publishBakedIrradiance();

			return;
		}

		/* The bindless set is the mutex-protected source of truth for the adopted
		 * environment cubemap (setBackground can run on any thread and the late adoption
		 * of an async-loaded cubemap happens on the render thread). The engine default
		 * black cubemap is never baked: the reserved IBL slots already park on it. */
		const auto source = m_bindlessTextureSet.environmentCubemap();

		/* The in-texture celestial body to keep OUT of the bake is part of the bake identity: the
		 * same cubemap under a manifest declaring a different body is a different bake. */
		const auto starMask = this->environmentStarMask();

		if ( source != nullptr && source->isCreated() && ( source.get() != m_IBLBakedSource || starMask != m_IBLBakedStarMask )
			&& source.get() != static_cast< const Vulkan::TextureInterface * >(m_graphicsRenderer.getDefaultTextureCubemap().get()) )
		{
			auto & irradiance = m_IBLIrradiance[m_IBLWriteIndex];
			auto & prefiltered = m_IBLPrefiltered[m_IBLWriteIndex];

			if ( irradiance == nullptr )
			{
				irradiance = std::make_shared< IBLTexture >(IBLTexture::Role::IrradianceCubemap);
			}

			if ( prefiltered == nullptr )
			{
				prefiltered = std::make_shared< IBLTexture >(IBLTexture::Role::PrefilteredCubemap);
			}

			/* NOTE: Whatever happens below, do not retry every logic tick on the same source. */
			m_IBLBakedSource = source.get();
			m_IBLBakedStarMask = starMask;

			if ( irradiance->create(m_graphicsRenderer) && prefiltered->create(m_graphicsRenderer) )
			{
				if ( m_graphicsRenderer.IBLBaker().bakeEnvironment(*source, *irradiance, *prefiltered, starMask) )
				{
					/* Publish the prefiltered environment (UPDATE_AFTER_BIND hot-swap at
					 * the manager's next sync) and advance the ring: frames in flight keep
					 * sampling the previous bakes untouched. The irradiance publication is
					 * decided below, by the applyAmbient contract. */
					m_bindlessTextureSet.setPrefilteredCubemap(prefiltered);
					m_IBLBakedIrradiance = irradiance;
					m_IBLWriteIndex = (m_IBLWriteIndex + 1) % IBLRingSize;

					/* A new picture sky's IBL replaces the previous one at once: a temporal discontinuity. */
					this->raiseTemporalDiscontinuity();

					/* The environment IBL is scene LIGHT for every material (ambient-pass
					 * irradiance, prefiltered reflections): a once-probe baked before this
					 * point captured a darker world — re-bake it (deferred flag, thread-safe). */
					this->signalOnDemandRenderTargets();
				}
				else
				{
					TraceError{ClassId} << "Unable to bake the environment IBL from '" << m_environmentCubemap->name() << "' !";
				}
			}
			else
			{
				TraceError{ClassId} << "Unable to create the environment IBL textures !";
			}
		}

		this->publishBakedIrradiance();
	}

	void
	Scene::publishBakedIrradiance () noexcept
	{
		/* The irradiance SLOT publication follows the applyAmbient contract, even between
		 * bakes (a scene can derive its lighting from the sky after the bake happened).
		 * Unpublished, the slot parks on the default black cubemap: the ambient-pass IBL
		 * diffuse term contributes nothing and the scalar ambient stands alone — that is
		 * the anti-double-count contract of the manually-lit scenes (RTGI demos). */
		const std::shared_ptr< Vulkan::TextureInterface > desiredIrradiance = m_IBLAmbientEnabled ? m_IBLBakedIrradiance : nullptr;

		if ( desiredIrradiance != m_IBLPublishedIrradiance )
		{
			m_bindlessTextureSet.setIrradianceCubemap(desiredIrradiance);

			m_IBLPublishedIrradiance = desiredIrradiance;
		}
	}

	Graphics::Compute::IBLBaker::StarMask
	Scene::environmentStarMask () const noexcept
	{
		Graphics::Compute::IBLBaker::StarMask mask;

		/* NOTE: A background still loading has no star to read: its loading thread is filling the list (a vector
		 * which reallocates) while the logic thread, each cycle, and the rendering thread, each frame, come here.
		 * The list is complete and never written again once the resource reports itself loaded; the bake made
		 * without a mask in between is redone, the mask being part of its identity (updateEnvironmentIBL()). */
		if ( m_backgroundResource == nullptr || !m_backgroundResource->isLoaded() )
		{
			return mask;
		}

		/* The body with the most energy is the one worth a mask: what a mask costs is the sky it
		 * hides, and a faint moon is not worth a hole in the irradiance. */
		const CelestialBody * brightest = nullptr;

		for ( const auto & star : m_backgroundResource->stars() )
		{
			if ( star.isInTexture() && ( brightest == nullptr || star.illuminance() > brightest->illuminance() ) )
			{
				brightest = &star;
			}
		}

		if ( brightest == nullptr || brightest->illuminance() <= 0.0F )
		{
			return mask;
		}

		/* CUBEMAP space IS world space since the Y-up flip (the old `(D.x, -D.y, D.z)` compensation
		 * is gone — docs/caution-points.md), so the manifest direction is taken as-is. The masked
		 * cone is ONE angular diameter around the centre, i.e. twice the disc radius: measured on
		 * Kloppenheim 05 (Poly Haven, the Sponza sky), a veiled sun holds 110 % of its excess energy
		 * within 0.5° and the halo beyond adds 2 % out to 12° — the disc is where the energy is. The
		 * bake widens the cone by the footprint of the source mip it reads (IBLBaker::maskStar). */
		const auto & direction = brightest->direction();
		mask.direction = {direction.x(), direction.y(), direction.z()};
		mask.halfAngleRadians = Radian(brightest->angularDiameter());

		return mask;
	}
}
