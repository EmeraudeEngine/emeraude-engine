/*
 * src/Scenes/LightSet.cpp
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

#include "LightSet.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <functional>
#include <sstream>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "Any.hpp"
#include "BlobTrait.hpp"
#include "Constants.hpp"
#include "Graphics/DummyShadowTexture.hpp"
#include "Graphics/LTCTexture.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/SharedUBOManager.hpp"
#include "Graphics/Types.hpp"
#include "Saphir/Declaration/UniformBlock.hpp"
#include "Saphir/LightGenerator.hpp"
#include "Scene.hpp"
#include "Scenes/AVConsole/Manager.hpp"
#include "Scenes/Component/DirectionalLight.hpp"
#include "Scenes/Component/LineLight.hpp"
#include "Scenes/Component/PointLight.hpp"
#include "Scenes/Component/SpotLight.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/ShaderStorageBufferObject.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class UniformBufferObject;
}

namespace EmEn::Scenes
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Base::PixelFactory;
	using namespace Graphics;
	using namespace Saphir;
	using namespace Vulkan;

	namespace
	{
		/**
		 * @brief Creates every light of a set on the hardware; one that cannot be created is reported, taken out of its
		 * set and of the set of all lights, and kept in the refused list (its removal is notified by the caller, after
		 * the lock).
		 * @tparam light_t The light type.
		 * @param scene A reference to the scene.
		 * @param lights A reference to the lights of that type (m_lightsAccess held).
		 * @param allLights A reference to the set of all lights (m_lightsAccess held).
		 * @param refused A reference to the refused lights (out).
		 * @param label The light type for the messages.
		 */
		template< typename light_t >
		void
		refuseUncreatedLights (Scene & scene, std::set< std::shared_ptr< light_t >, Component::LinkOrder > & lights, std::set< std::shared_ptr< Component::AbstractLightEmitter >, Component::LinkOrder > & allLights, std::vector< std::shared_ptr< light_t > > & refused, const char * label) noexcept
		{
			for ( auto lightIt = lights.begin(); lightIt != lights.end(); )
			{
				if ( (*lightIt)->createOnHardware(scene) )
				{
					++lightIt;

					continue;
				}

				TraceError{LightSet::ClassId} << "Unable to create the " << label << " '" << (*lightIt)->name() << "' : it is refused, the scene goes on without it !";

				allLights.erase(*lightIt);
				refused.emplace_back(*lightIt);
				lightIt = lights.erase(lightIt);
			}

			if ( !refused.empty() )
			{
				TraceWarning{LightSet::ClassId} << refused.size() << " " << label << "(s) refused by the light set of scene '" << scene.name() << "' : they light nothing.";
			}
		}
	}

	std::unique_ptr< DescriptorSet >
	LightSet::createDescriptorSet (Renderer & renderer, const UniformBufferObject & uniformBufferObject) noexcept
	{
		auto descriptorSet = std::make_unique< DescriptorSet >(renderer.descriptorPool(), getDescriptorSetLayout(renderer.layoutManager()));

		if ( !descriptorSet->create() )
		{
			Tracer::error(ClassId, "Unable to create the light descriptor set !");

			return nullptr;
		}

		/* Binding 0: Light UBO with dynamic offset. */
		if ( !descriptorSet->writeUniformBufferObjectDynamic(0, uniformBufferObject) )
		{
			Tracer::error(ClassId, "Unable to write the uniform buffer object to the descriptor set !");

			return nullptr;
		}

		/* Binding 1: Default dummy shadow texture.
		 * This will be overwritten with a real shadow map if the light uses shadow mapping. */
		const auto dummyShadowTexture = renderer.getDummyShadowTexture2D();

		if ( dummyShadowTexture != nullptr )
		{
			if ( !descriptorSet->writeCombinedImageSampler(1, *dummyShadowTexture) )
			{
				Tracer::error(ClassId, "Unable to write the dummy shadow texture to the descriptor set !");

				return nullptr;
			}
		}
		else
		{
			Tracer::warning(ClassId, "No dummy shadow texture available, binding 1 will be uninitialized !");
		}

		return descriptorSet;
	}

	std::unique_ptr< DescriptorSet >
	LightSet::createLineLightDescriptorSet (Renderer & renderer, const UniformBufferObject & uniformBufferObject) noexcept
	{
		auto descriptorSet = std::make_unique< DescriptorSet >(renderer.descriptorPool(), getDescriptorSetLayout(renderer.layoutManager()));

		if ( !descriptorSet->create() )
		{
			Tracer::error(ClassId, "Unable to create the line light descriptor set !");

			return nullptr;
		}

		/* Binding 0: Light UBO with dynamic offset. */
		if ( !descriptorSet->writeUniformBufferObjectDynamic(0, uniformBufferObject) )
		{
			Tracer::error(ClassId, "Unable to write the uniform buffer object to the line light descriptor set !");

			return nullptr;
		}

		/* Binding 1: the LTC tables, where a shadowed light has its map (the unified layout binds one sampler there). */
		const auto & tables = renderer.LTCTables();

		if ( tables == nullptr || !descriptorSet->writeCombinedImageSampler(1, *tables) )
		{
			Tracer::error(ClassId, "Unable to bind the LTC tables to the line light descriptor set !");

			return nullptr;
		}

		return descriptorSet;
	}

	bool
	LightSet::initialize (Scene & scene) noexcept
	{
		if ( !this->isEnabled() )
		{
			/* ⚠️⚠️ A disabled light set creates NO light on the hardware, and the scene files every instance in the
			 * unlit lists (isLighted = lightSet().isEnabled() && instance->isLightingEnabled()): a light added to it
			 * lights NOTHING, whatever its instances ask for. `sprite` built three fire point lights and never enabled
			 * its set — they shaded nothing, and only this Info line said so (2026-09-25). Say it LOUDLY. */
			size_t lightCount = 0;

			{
				const Base::MutexLock lock{m_lightsAccess};

				lightCount = m_lights.size();
			}

			if ( lightCount > 0 )
			{
				TraceWarning{ClassId} << "Lighting is not enabled for scene '" << scene.name() << "', yet " << lightCount << " light(s) were added to it: they will light nothing ! Enable the light set (LightSet::enable()) before the scene is enabled.";
			}
			else
			{
				TraceInfo{ClassId} << "Lighting is not enabled for scene '" << scene.name() << "'.";
			}

			return true;
		}

		RefusedLights refused;

		const auto created = this->createOnHardware(scene, refused);

		/* NOTE: The refused lights' removal is notified AFTER the lock, like remove() does. */
		for ( const auto & light : refused.directional )
		{
			this->raiseTemporalDiscontinuity();
			this->notify(DirectionalLightRemoved, light);
		}

		for ( const auto & light : refused.point )
		{
			this->raiseTemporalDiscontinuity();
			this->notify(PointLightRemoved, light);
		}

		for ( const auto & light : refused.spot )
		{
			this->raiseTemporalDiscontinuity();
			this->notify(SpotLightRemoved, light);
		}

		for ( const auto & light : refused.line )
		{
			this->raiseTemporalDiscontinuity();
			this->notify(LineLightRemoved, light);
		}

		return created;
	}

	bool
	LightSet::createOnHardware (Scene & scene, RefusedLights & refused) noexcept
	{
		/* ⚠️⚠️ [LOCK ORDERING] This setup path calls light->createOnHardware(scene) further down, WHILE
		 * HOLDING m_lightsAccess, and that reaches Scene::createRenderToShadowMap() /
		 * createRenderToCascadedShadowMap(), which take m_renderToShadowMapAccess. The engine's lock
		 * order is therefore established here as:
		 *
		 *     m_lightsAccess  →  m_renderToShadowMapAccess
		 *
		 * Never acquire them the other way round. It is written down because it is NOT obvious from
		 * either call site, and because the logic thread already takes m_renderToShadowMapAccess every
		 * tick (Scene::publishStateForRendering → forEachRenderToShadowMap). */
		const Base::MutexLock lock{m_lightsAccess};

		auto & renderer = scene.AVConsoleManager().graphicsRenderer();
		auto & sharedUBOManager = renderer.sharedUBOManager();

		/* ⚠️⚠️ A LIGHT UBO IS FRAME-VARYING BY NATURE and must therefore carry one region per
		 * frame-in-flight: a light that moves rebuilds its whole block — light-space matrix
		 * included — on every logic tick, and the host was overwriting the bytes that up to
		 * framesInFlight() - 1 submitted frames were still reading. On screen that is a straight
		 * chord bitten out of a spot's lit pool, moving frame to frame, and it SURVIVES publishing
		 * the block correctly, because the race is on the GPU side of the contract.
		 * ⚠️ framesInFlight() is the swap-chain image count and is ZERO until
		 * Renderer::createRenderingSystem() has run. It has, by the time a scene initialises its
		 * light set — but the guard stays, because a zero here would silently produce a
		 * single-region buffer and put the defect straight back. */
		const auto frameCount = std::max(1U, renderer.framesInFlight());

		if ( renderer.framesInFlight() == 0 )
		{
			Tracer::error(ClassId, "The renderer reports ZERO frames in flight while initializing the light set ! Light UBOs fall back to a single region — the frame race is NOT closed.");
		}

		/* Generate directional light shared uniform buffer.
		 * NOTE: Always allocate with maximum layout (shadow=true, colorProjection=true) to ensure
		 * the UBO size matches DirectionalLight::m_buffer which always includes all fields.
		 * ⚠️ The CSM layout is the LARGER of the two (four cascade matrices instead of one
		 * view-projection matrix) and any directional light may turn out to be a CSM one — the
		 * buffer is shared by all of them and its element stride is fixed here, before a single
		 * light has declared its shadow mode. Sizing on the classic block alone truncated every
		 * CSM upload mid-buffer: the cascade splits, the cascade count, the shadow bias and the
		 * light's own colour / direction / intensity never reached the GPU. */
		{
			const auto uniformBlock = LightGenerator::getUniformBlock(0, 0, LightType::Directional, true, true);
			const auto uniformBlockCSM = LightGenerator::getUniformBlockCSM(0, 0);
			const auto elementSize = std::max(uniformBlock.bytes(), uniformBlockCSM.bytes());

			m_directionalLightUBO = sharedUBOManager.createSharedUniformBuffer(scene.name() + "DirectionalLights", createDescriptorSet, elementSize, 0, frameCount);

			if ( m_directionalLightUBO == nullptr )
			{
				Tracer::error(ClassId, "Unable to create the directional light shared uniform buffer !");

				return false;
			}

			/* NOTE: Register existing lights; one that cannot be created is refused alone. */
			refuseUncreatedLights(scene, m_directionalLights, m_lights, refused.directional, "directional light");

			if ( const auto main = m_mainDirectionalLight.lock(); main != nullptr && !m_directionalLights.contains(main) )
			{
				m_mainDirectionalLight = m_directionalLights.empty() ? std::weak_ptr< Component::DirectionalLight >{} : *m_directionalLights.begin();
			}
		}

		/* Generate point light shared uniform buffer.
		 * NOTE: Always allocate with maximum layout (shadow=true) to ensure
		 * the UBO size matches PointLight::m_buffer which always includes all fields. */
		{
			const auto uniformBlock = LightGenerator::getUniformBlock(0, 0, LightType::Point, true, true);

			m_pointLightUBO = sharedUBOManager.createSharedUniformBuffer(scene.name() + "PointLights", createDescriptorSet, uniformBlock.bytes(), 0, frameCount);

			if ( m_pointLightUBO == nullptr )
			{
				Tracer::error(ClassId, "Unable to create the point light shared uniform buffer !");

				return false;
			}

			/* NOTE: Register existing lights; one that cannot be created is refused alone. */
			refuseUncreatedLights(scene, m_pointLights, m_lights, refused.point, "point light");
		}

		/* Generate spotlight shared uniform buffer.
		 * NOTE: Always allocate with maximum layout (shadow=true, colorProjection=true) to ensure
		 * the UBO size matches SpotLight::m_buffer which always includes all fields. */
		{
			const auto uniformBlock = LightGenerator::getUniformBlock(0, 0, LightType::Spot, true, true);

			m_spotLightUBO = sharedUBOManager.createSharedUniformBuffer(scene.name() + "SpotLights", createDescriptorSet, uniformBlock.bytes(), 0, frameCount);

			if ( m_spotLightUBO == nullptr )
			{
				Tracer::error(ClassId, "Unable to create the spotlight shared uniform buffer !");

				return false;
			}

			/* NOTE: Register existing lights; one that cannot be created is refused alone. */
			refuseUncreatedLights(scene, m_spotLights, m_lights, refused.spot, "spot light");
		}

		/* Generate line light shared uniform buffer: its descriptor sets bind the LTC tables at binding 1. */
		{
			const auto uniformBlock = LightGenerator::getUniformBlock(0, 0, LightType::Line, false, false);

			m_lineLightUBO = sharedUBOManager.createSharedUniformBuffer(scene.name() + "LineLights", createLineLightDescriptorSet, uniformBlock.bytes(), 0, frameCount);

			if ( m_lineLightUBO == nullptr )
			{
				Tracer::error(ClassId, "Unable to create the line light shared uniform buffer !");

				return false;
			}

			/* NOTE: Register existing lights; one that cannot be created is refused alone. */
			refuseUncreatedLights(scene, m_lineLights, m_lights, refused.line, "line light");
		}

		/* Push the ambient properties and the environment luminance to every render target. */
		scene.refreshAmbientLightProperties();

		/* Create the RT light SSBOs for ray query shaders: one flat array of every light type, ONE PER FRAME IN FLIGHT.
		 * ⚠️ A single host-mapped buffer was rewritten every frame while the submitted frames still traced it (RTGI,
		 * RTR, the probes): the same race the light UBOs' frame regions close above (frameCount, same guard). */
		{
			constexpr auto bufferSize = static_cast< VkDeviceSize >(MaxRTLights * sizeof(GPULightData));

			m_RTLightSSBOs.clear();
			m_RTLightSSBOs.reserve(frameCount);

			for ( uint32_t frameIndex = 0; frameIndex < frameCount; ++frameIndex )
			{
				auto & buffer = m_RTLightSSBOs.emplace_back(std::make_unique< ShaderStorageBufferObject >(renderer.device(), bufferSize));

				if ( !buffer->createOnHardware() )
				{
					TraceError{ClassId} << "Unable to create the RT light SSBO of frame " << frameIndex << " !";

					m_RTLightSSBOs.clear();

					return false;
				}
			}

			TraceDebug{ClassId} << "RT light SSBOs created (" << frameCount << " × " << bufferSize << " bytes, max " << MaxRTLights << " lights).";
		}

		m_initialized = true;

		return true;
	}

	bool
	LightSet::terminate (Scene & scene) noexcept
	{
		if ( !this->isEnabled() )
		{
			return true;
		}

		size_t error = 0;

		auto & renderer = scene.AVConsoleManager().graphicsRenderer();
		auto & sharedUBOManager = renderer.sharedUBOManager();

		m_initialized = false;

		/* Release the RT light SSBOs. */
		for ( const auto & buffer : m_RTLightSSBOs )
		{
			if ( buffer != nullptr )
			{
				buffer->destroyFromHardware();
			}
		}

		m_RTLightSSBOs.clear();
		m_RTLightCount = 0;

		/* Release the directional light SharedUniformBuffer. */
		{
			const auto pointer = m_directionalLightUBO;

			m_directionalLightUBO.reset();

			if ( !sharedUBOManager.destroySharedUniformBuffer(pointer) )
			{
				error++;
			}
		}

		/* Release the point light SharedUniformBuffer. */
		{
			const auto pointer = m_pointLightUBO;

			m_pointLightUBO.reset();

			if ( !sharedUBOManager.destroySharedUniformBuffer(pointer) )
			{
				error++;
			}
		}

		/* Release the spotlight SharedUniformBuffer. */
		{
			const auto pointer = m_spotLightUBO;

			m_spotLightUBO.reset();

			if ( !sharedUBOManager.destroySharedUniformBuffer(pointer) )
			{
				error++;
			}
		}

		/* Release the line light SharedUniformBuffer. */
		if ( m_lineLightUBO != nullptr )
		{
			const auto pointer = m_lineLightUBO;

			m_lineLightUBO.reset();

			if ( !sharedUBOManager.destroySharedUniformBuffer(pointer) )
			{
				error++;
			}
		}

		return error == 0;
	}

	void
	LightSet::add (Scene & scene, const std::shared_ptr< Component::DirectionalLight > & light) noexcept
	{
		/* NOTE: If the light set is uninitialized, the light creation will be postponed. */
		if ( m_initialized && !light->createOnHardware(scene) )
		{
			TraceError{ClassId} << "Unable to create the directional light '" << light->name() << "' !";

			return;
		}

		/* ⚠️ [LOCKING] The guard covers the container mutation and NOTHING else: the engine rule is
		 * that no notification is ever emitted, and no hardware call ever made, while a mutex a
		 * handler could take is held. Emitting under m_lightsAccess is inert only for as long as
		 * nothing observes the light set — which is not a property anyone can rely on. */
		{
			const Base::MutexLock lock{m_lightsAccess};

			m_lights.emplace(light);
			m_directionalLights.emplace(light);

			if ( m_mainDirectionalLight.expired() )
			{
				m_mainDirectionalLight = light;
			}
		}

		this->raiseTemporalDiscontinuity();
		this->notify(DirectionalLightAdded, light);
	}

	void
	LightSet::add (Scene & scene, const std::shared_ptr< Component::PointLight > & light) noexcept
	{
		/* NOTE: If the light set is uninitialized, the light creation will be postponed. */
		if ( m_initialized && !light->createOnHardware(scene) )
		{
			TraceError{ClassId} << "Unable to create the point light '" << light->name() << "' !";

			return;
		}

		/* ⚠️ [LOCKING] Container mutation only — see add(DirectionalLight). */
		{
			const Base::MutexLock lock{m_lightsAccess};

			m_lights.emplace(light);
			m_pointLights.emplace(light);
		}

		this->raiseTemporalDiscontinuity();
		this->notify(PointLightAdded, light);
	}

	void
	LightSet::add (Scene & scene, const std::shared_ptr< Component::SpotLight > & light) noexcept
	{
		/* NOTE: If the light set is uninitialized, the light creation will be postponed. */
		if ( m_initialized && !light->createOnHardware(scene) )
		{
			TraceError{ClassId} << "Unable to create the spot light '" << light->name() << "' !";

			return;
		}

		/* ⚠️ [LOCKING] Container mutation only — see add(DirectionalLight). */
		{
			const Base::MutexLock lock{m_lightsAccess};

			m_lights.emplace(light);
			m_spotLights.emplace(light);
		}

		this->raiseTemporalDiscontinuity();
		this->notify(SpotLightAdded, light);
	}

	void
	LightSet::remove (Scene & /* scene: the add() overloads need it, the removal does not */, const std::shared_ptr< Component::DirectionalLight > & light) noexcept
	{
		/* ⚠️ [LOCKING] The notification belongs outside the guard — see the add() overloads above.
		 * ⚠️ [LIFETIME] No destroyFromHardware() here: the render thread iterates a SNAPSHOT of these
		 * sets, so the frame being recorded — and up to framesInFlight() submitted ones — may still
		 * reference this light. It is retired, and destroyed by destroyRetiredLights() on the render
		 * thread once the in-flight fence proves nothing references it any more. */
		{
			const Base::MutexLock lock{m_lightsAccess};

			m_lights.erase(light);
			m_directionalLights.erase(light);
		}

		this->raiseTemporalDiscontinuity();
		this->notify(DirectionalLightRemoved, light);

		this->retireLight(light);
	}

	void
	LightSet::remove (Scene & /* scene: the add() overloads need it, the removal does not */, const std::shared_ptr< Component::PointLight > & light) noexcept
	{
		/* ⚠️ [LOCKING] Container mutation only — see remove(DirectionalLight). */
		{
			const Base::MutexLock lock{m_lightsAccess};

			m_lights.erase(light);
			m_pointLights.erase(light);
		}

		this->raiseTemporalDiscontinuity();
		this->notify(PointLightRemoved, light);

		this->retireLight(light);
	}

	void
	LightSet::remove (Scene & /* scene: the add() overloads need it, the removal does not */, const std::shared_ptr< Component::SpotLight > & light) noexcept
	{
		/* ⚠️ [LOCKING] Container mutation only — see remove(DirectionalLight). */
		{
			const Base::MutexLock lock{m_lightsAccess};

			m_lights.erase(light);
			m_spotLights.erase(light);
		}

		this->raiseTemporalDiscontinuity();
		this->notify(SpotLightRemoved, light);

		this->retireLight(light);
	}

	void
	LightSet::add (Scene & scene, const std::shared_ptr< Component::LineLight > & light) noexcept
	{
		/* NOTE: If the light set is uninitialized, the light creation will be postponed. */
		if ( m_initialized && !light->createOnHardware(scene) )
		{
			TraceError{ClassId} << "Unable to create the line light '" << light->name() << "' !";

			return;
		}

		/* ⚠️ [LOCKING] Container mutation only — see add(DirectionalLight). */
		{
			const Base::MutexLock lock{m_lightsAccess};

			m_lights.emplace(light);
			m_lineLights.emplace(light);
		}

		this->raiseTemporalDiscontinuity();
		this->notify(LineLightAdded, light);
	}

	void
	LightSet::remove (Scene & /* scene: the add() overloads need it, the removal does not */, const std::shared_ptr< Component::LineLight > & light) noexcept
	{
		/* ⚠️ [LOCKING] Container mutation only — see remove(DirectionalLight). */
		{
			const Base::MutexLock lock{m_lightsAccess};

			m_lights.erase(light);
			m_lineLights.erase(light);
		}

		this->raiseTemporalDiscontinuity();
		this->notify(LineLightRemoved, light);

		this->retireLight(light);
	}

	void
	LightSet::retireLight (const std::shared_ptr< Component::AbstractLightEmitter > & light) noexcept
	{
		const Base::MutexLock lock{m_lightsAccess};

		m_retiredLights.emplace_back(light, m_renderFrameCounter);
	}

	void
	LightSet::destroyRetiredLights (Scene & scene, uint32_t framesInFlight) noexcept
	{
		std::vector< std::shared_ptr< Component::AbstractLightEmitter > > expiredLights;

		{
			const Base::MutexLock lock{m_lightsAccess};

			m_renderFrameCounter++;

			/* A light retired while frame N was current (stamp N) may be referenced by frame N and by
			 * frame N-1, whichever was being recorded. Frame N is proven complete by the fence waited
			 * before the drain of frame N + framesInFlight; strictly greater buys one frame of margin. */
			std::erase_if(m_retiredLights, [this, framesInFlight, &expiredLights] (auto & entry) {
				if ( m_renderFrameCounter - entry.second > framesInFlight )
				{
					expiredLights.emplace_back(std::move(entry.first));

					return true;
				}

				return false;
			});
		}

		/* ⚠️ [LOCKING] destroyFromHardware() is a full Vulkan teardown, outside the guard. */
		for ( const auto & light : expiredLights )
		{
			light->destroyFromHardware(scene);
		}
	}

	void
	LightSet::noteAmbientStep (const Vector< 3, float > & before) noexcept
	{
		if ( Component::AbstractLightEmitter::emissionStepped(before, this->ambientEmission()) )
		{
			this->raiseTemporalDiscontinuity();
		}
	}

	void
	LightSet::takeEmissionSteps () noexcept
	{
		bool stepped = false;

		{
			const Base::MutexLock lock{m_lightsAccess};

			/* Every light is asked (no short-circuit): each one remembers its emission for the next publication. */
			for ( const auto & light : m_lights )
			{
				stepped = light->takeEmissionStep() || stepped;
			}
		}

		if ( stepped )
		{
			this->raiseTemporalDiscontinuity();
		}
	}

	void
	LightSet::removeAllLights () noexcept
	{
		this->raiseTemporalDiscontinuity();

		const Base::MutexLock lock{m_lightsAccess};

		m_lights.clear();
		m_directionalLights.clear();
		m_pointLights.clear();
		m_spotLights.clear();
		m_lineLights.clear();
		/* Scene teardown: nothing renders any more, the retired lights follow the others. */
		m_retiredLights.clear();
		m_ambientLightColor = Black;
		m_ambientEmissionChromaticity = {0.0F, 0.0F, 0.0F};
		m_lightPercentToAmbient = DefaultLightPercentToAmbient;
	}

	void
	LightSet::publishStateForRendering (uint32_t writeStateIndex) noexcept
	{
		if ( writeStateIndex >= m_publishedMainLights.size() )
		{
			Tracer::error(ClassId, "Render state slot overflow !");

			return;
		}

		std::shared_ptr< const Component::DirectionalLight > main;

		{
			const Base::MutexLock lock{m_lightsAccess};

			main = m_mainDirectionalLight.lock();
		}

		auto & published = *std::next(m_publishedMainLights.begin(), writeStateIndex);

		if ( main == nullptr )
		{
			published = PublishedMainLight{};

			return;
		}

		/* NOTE: The light's OWN publication of this slot (its entity published before the set). */
		const auto & emission = main->publishedEmission(writeStateIndex);

		published.chromaticity = emission.chromaticity;
		published.direction = emission.direction;
		published.intensity = emission.intensity;
		published.enabled = main->publishedEnabled(writeStateIndex);
		published.light = std::move(main);
	}

	bool
	LightSet::hasVisibleSource (uint32_t readStateIndex) const noexcept
	{
		if ( readStateIndex >= RenderStateSlotCount )
		{
			return false;
		}

		const Base::MutexLock lock{m_lightsAccess};

		const auto declares = [readStateIndex] (const auto & light) noexcept {
			return light->publishedVisibleSourceArea(readStateIndex) > 0.0F;
		};

		return std::ranges::any_of(m_pointLights, declares) || std::ranges::any_of(m_spotLights, declares);
	}

	std::shared_ptr< DescriptorSetLayout >
	LightSet::getDescriptorSetLayout (LayoutManager & layoutManager) noexcept
	{
		/* NOTE: Unified descriptor set layout with 2 bindings.
		 * Binding 0: Light UBO (dynamic offset for shared buffer)
		 * Binding 1: Shadow map sampler (real shadow map or dummy texture)
		 *
		 * The specialization constant scUseShadow controls whether the
		 * shadow sampling code is executed in the shader. When false,
		 * the Vulkan driver eliminates the dead code. */
		return getDescriptorSetLayoutWithShadow(layoutManager);
	}

	std::shared_ptr< DescriptorSetLayout >
	LightSet::getDescriptorSetLayoutWithShadow (LayoutManager & layoutManager) noexcept
	{
		/* NOTE: Create a unique identifier for the unified descriptor set layout.
		 * This layout is used for ALL light passes (shadow and no-shadow).
		 * Lights without shadow maps bind the dummy shadow texture. */
		const std::string UUID{ClassId};

		auto descriptorSetLayout = layoutManager.getDescriptorSetLayout(UUID);

		if ( descriptorSetLayout == nullptr )
		{
			descriptorSetLayout = layoutManager.prepareNewDescriptorSetLayout(UUID);
			descriptorSetLayout->setIdentifier(ClassId, "LightProperties", "DescriptorSetLayout");

			/* Binding 0: Light UBO (dynamic offset for shared buffer). */
			descriptorSetLayout->declareUniformBufferDynamic(0, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | layoutManager.device()->meshShadingStages());

			/* Binding 1: Shadow map sampler (real shadow map or dummy 1x1 depth texture). */
			descriptorSetLayout->declareCombinedImageSampler(1, VK_SHADER_STAGE_FRAGMENT_BIT);

			if ( !layoutManager.createDescriptorSetLayout(descriptorSetLayout) )
			{
				return nullptr;
			}
		}

		return descriptorSetLayout;
	}

	bool
	LightSet::updateVideoMemory (uint32_t readStateIndex, uint32_t frameIndex, const std::optional< Vector< 3, float > > & viewPosition) const noexcept
	{
		if ( !this->isEnabled() )
		{
			return true;
		}

		const Base::MutexLock lock{m_lightsAccess};

		size_t errors = 0;

		for ( const auto & light : m_directionalLights )
		{
			if ( !light->updateVideoMemory(readStateIndex, frameIndex) )
			{
				errors++;
			}
		}

		for ( const auto & light : m_pointLights )
		{
			if ( !light->updateVideoMemory(readStateIndex, frameIndex) )
			{
				errors++;
			}
		}

		for ( const auto & light : m_spotLights )
		{
			if ( !light->updateVideoMemory(readStateIndex, frameIndex) )
			{
				errors++;
			}
		}

		for ( const auto & light : m_lineLights )
		{
			if ( !light->updateVideoMemory(readStateIndex, frameIndex) )
			{
				errors++;
			}
		}

		/* Fill the RT light SSBO of the recorded frame with every light enabled in the frame's slot, from the PUBLISHED
		 * state only — the raster and the deferred resolve read the same (DeferredLightResolve::prepare()): the live
		 * coordinates, colour and intensity belong to the logic thread, and a moving light was placed differently by
		 * the traced lanes and by the raster in the same frame. */
		auto * lightBuffer = this->RTLightBuffer(frameIndex);

		if ( lightBuffer == nullptr && !m_RTLightSSBOs.empty() )
		{
			TraceError{ClassId} << "No RT light SSBO for frame " << frameIndex << " (" << m_RTLightSSBOs.size() << " frames in flight) !";

			errors++;
		}

		if ( lightBuffer != nullptr && lightBuffer->isCreated() )
		{
			auto * gpuData = lightBuffer->mapMemoryAs< GPULightData >();

			if ( gpuData != nullptr )
			{
				uint32_t lightIndex = 0;

				/* Directional lights (type = 0). */
				for ( const auto & light : m_directionalLights )
				{
					if ( lightIndex >= MaxRTLights || !light->publishedEnabled(readStateIndex) )
					{
						continue;
					}

					/* The published emission, whatever the block layout (a CSM block carries it only while its cascades are
					 * refitted); its direction is DirectionalLight::resolveDirection()'s. */
					const auto & emission = light->publishedEmission(readStateIndex);
					const auto & direction = emission.direction;

					auto & entry = gpuData[lightIndex];
					entry.colorR = emission.chromaticity[Math::X];
					entry.colorG = emission.chromaticity[Math::Y];
					entry.colorB = emission.chromaticity[Math::Z];
					entry.intensity = emission.intensity;
					entry.posX = 0.0F;
					entry.posY = 0.0F;
					entry.posZ = 0.0F;
					entry.radius = 0.0F;
					entry.dirX = direction.x();
					entry.dirY = direction.y();
					entry.dirZ = direction.z();
					entry.type = 0.0F;
					entry.innerCosAngle = 0.0F;
					entry.outerCosAngle = 0.0F;
					/* Raster shadow-casting flag: RT effects only trace shadow rays for lights that
					 * cast shadows in the raster passes, so reflections/GI match the rendered scene. */
					entry.castsShadow = light->isShadowCastingEnabled() ? 1.0F : 0.0F;
					/* NOTE: A directional light's colour projection is not carried to the traced lanes (its matrix depends
					 * on the block layout, and a cascaded light does not project in the raster either). The entry lives in
					 * mapped memory: every field is written. */
					entry.projectionKind = NoProjection;
					entry.projectionIndex = 0.0F;
					entry.projectionBoost = 0.0F;
					entry.throughSea = 0.0F;
					entry.seaAttenuationR = 0.0F;
					entry.seaAttenuationG = 0.0F;
					entry.seaAttenuationB = 0.0F;
					entry.seaLevel = 0.0F;
					entry.unused1 = 0.0F;
					entry.projectionMatrix.fill(0.0F);

					/* What the sea does to this light under its level, as the light's published block carries it: the
					 * traced lanes shade their hits with the light the raster shades the same points with. */
					if ( const auto seaWater = light->publishedSeaWater(readStateIndex); seaWater.has_value() )
					{
						entry.throughSea = 1.0F;
						entry.seaAttenuationR = (*seaWater)[0];
						entry.seaAttenuationG = (*seaWater)[1];
						entry.seaAttenuationB = (*seaWater)[2];
						entry.seaLevel = (*seaWater)[3];
					}

					lightIndex++;
				}

				/* The punctual and line-segment lights COMPETE for the entries the directional lights left: gathered with
				 * their rank, the closest to the view position kept. */
				m_RTLightCandidates.clear();

				uint32_t order = 0;

				const auto rankOf = [&viewPosition] (const Vector< 3, float > & nearestPoint, float reach) noexcept {
					if ( !viewPosition.has_value() )
					{
						return 0.0F;
					}

					const auto distance = (nearestPoint - *viewPosition).length();

					return reach > 0.0F ? std::max(0.0F, distance - reach) : distance;
				};

				/* Point lights (type = 1). */
				for ( const auto & light : m_pointLights )
				{
					if ( !light->publishedEnabled(readStateIndex) )
					{
						continue;
					}

					using Component::PointLight;

					const auto & block = light->publishedBlock(readStateIndex);
					const Vector< 3, float > position{block[PointLight::PositionOffset + 0], block[PointLight::PositionOffset + 1], block[PointLight::PositionOffset + 2]};
					const auto radius = block[PointLight::RadiusOffset];

					auto & candidate = m_RTLightCandidates.emplace_back();
					candidate.rank = rankOf(position, radius);
					candidate.order = order++;

					auto & entry = candidate.data;
					entry.colorR = block[PointLight::ColorOffset + 0];
					entry.colorG = block[PointLight::ColorOffset + 1];
					entry.colorB = block[PointLight::ColorOffset + 2];
					entry.intensity = block[PointLight::IntensityOffset];
					entry.posX = position.x();
					entry.posY = position.y();
					entry.posZ = position.z();
					entry.radius = radius;
					entry.dirX = 0.0F;
					entry.dirY = 0.0F;
					entry.dirZ = 0.0F;
					entry.type = 1.0F;
					entry.innerCosAngle = 0.0F;
					entry.outerCosAngle = 0.0F;
					/* Raster shadow-casting flag: RT effects only trace shadow rays for lights that
					 * cast shadows in the raster passes, so reflections/GI match the rendered scene. */
					entry.castsShadow = light->isShadowCastingEnabled() ? 1.0F : 0.0F;

					/* The colour projection, a cubemap sampled along the light → point direction. An ANIMATED one (a frame
					 * of a cubemap array) is not carried: the traced lanes do not bind that table. */
					if ( std::bit_cast< uint32_t >(block[PointLight::ColorProjectionIndexOffset]) != Component::AbstractLightEmitter::NoColorProjectionTexture &&
						std::bit_cast< uint32_t >(block[PointLight::ColorProjectionFrameIndexOffset]) == Component::AbstractLightEmitter::NoColorProjectionTexture )
					{
						entry.projectionKind = CubemapProjection;
						entry.projectionIndex = block[PointLight::ColorProjectionIndexOffset];
						entry.projectionBoost = block[PointLight::ColorProjectionBoostOffset];
					}
				}

				/* Spotlights (type = 2). */
				for ( const auto & light : m_spotLights )
				{
					if ( !light->publishedEnabled(readStateIndex) )
					{
						continue;
					}

					using Component::SpotLight;

					const auto & block = light->publishedBlock(readStateIndex);
					const Vector< 3, float > position{block[SpotLight::PositionOffset + 0], block[SpotLight::PositionOffset + 1], block[SpotLight::PositionOffset + 2]};
					const auto radius = block[SpotLight::RadiusOffset];

					auto & candidate = m_RTLightCandidates.emplace_back();
					candidate.rank = rankOf(position, radius);
					candidate.order = order++;

					auto & entry = candidate.data;
					entry.colorR = block[SpotLight::ColorOffset + 0];
					entry.colorG = block[SpotLight::ColorOffset + 1];
					entry.colorB = block[SpotLight::ColorOffset + 2];
					entry.intensity = block[SpotLight::IntensityOffset];
					entry.posX = position.x();
					entry.posY = position.y();
					entry.posZ = position.z();
					entry.radius = radius;
					/* The forward axis of the light's frame (SpotLight::move()). */
					entry.dirX = block[SpotLight::DirectionOffset + 0];
					entry.dirY = block[SpotLight::DirectionOffset + 1];
					entry.dirZ = block[SpotLight::DirectionOffset + 2];
					entry.type = 2.0F;
					/* Already cosines in the block (SpotLight::setConeAngles()). */
					entry.innerCosAngle = block[SpotLight::InnerCosAngleOffset];
					entry.outerCosAngle = block[SpotLight::OuterCosAngleOffset];
					/* Raster shadow-casting flag: RT effects only trace shadow rays for lights that
					 * cast shadows in the raster passes, so reflections/GI match the rendered scene. */
					entry.castsShadow = light->isShadowCastingEnabled() ? 1.0F : 0.0F;

					/* The colour projection, a picture through the light's matrix: the very matrix, index and boost the
					 * raster light pass reads in this published block. */
					if ( std::bit_cast< uint32_t >(block[SpotLight::ColorProjectionIndexOffset]) != Component::AbstractLightEmitter::NoColorProjectionTexture )
					{
						entry.projectionKind = PictureProjection;
						entry.projectionIndex = block[SpotLight::ColorProjectionIndexOffset];
						entry.projectionBoost = block[SpotLight::ColorProjectionBoostOffset];

						std::copy_n(std::next(block.cbegin(), SpotLight::LightMatrixOffset), entry.projectionMatrix.size(), entry.projectionMatrix.begin());
					}
				}

				/* Line lights (type = 3): ONE entry per segment of the published polyline — pos = its start, dir = start →
				 * end (not normalized), radius = the reach, innerCosAngle = the tube radius; the colour carries the
				 * luminance (nits). No shadow flag: a line light casts no shadow yet. */
				for ( const auto & light : m_lineLights )
				{
					if ( !light->publishedEnabled(readStateIndex) )
					{
						continue;
					}

					const auto line = light->publishedLine(readStateIndex);

					for ( uint32_t segment = 0; segment + 1 < line.pointCount; ++segment )
					{
						const auto & start = line.points[segment];
						const auto direction = line.points[segment + 1] - start;

						/* The segment's point nearest to the view position (a degenerate segment is its start). */
						auto nearestPoint = start;

						if ( viewPosition.has_value() )
						{
							const auto lengthSquared = Vector< 3, float >::dotProduct(direction, direction);

							if ( lengthSquared > 0.0F )
							{
								const auto t = std::clamp(Vector< 3, float >::dotProduct(*viewPosition - start, direction) / lengthSquared, 0.0F, 1.0F);

								nearestPoint = start + (direction * t);
							}
						}

						auto & candidate = m_RTLightCandidates.emplace_back();
						candidate.rank = rankOf(nearestPoint, line.reach);
						candidate.order = order++;

						auto & entry = candidate.data;
						entry.colorR = line.color[Math::X];
						entry.colorG = line.color[Math::Y];
						entry.colorB = line.color[Math::Z];
						entry.intensity = line.luminance;
						entry.posX = start.x();
						entry.posY = start.y();
						entry.posZ = start.z();
						entry.radius = line.reach;
						entry.dirX = direction.x();
						entry.dirY = direction.y();
						entry.dirZ = direction.z();
						entry.type = 3.0F;
						entry.innerCosAngle = line.tubeRadius;
						entry.outerCosAngle = 0.0F;
						entry.castsShadow = 0.0F;
						entry.projectionKind = NoProjection;
					}
				}

				/* Keep the closest (ties by walk order: the same frame state always selects the same lights), then upload
				 * them in walk order, so a scene under the limit fills the SSBO exactly as before. */
				const auto freeEntries = static_cast< size_t >(MaxRTLights - lightIndex);

				if ( m_RTLightCandidates.size() > freeEntries )
				{
					const auto closerFirst = [] (const RTLightCandidate & lhs, const RTLightCandidate & rhs) noexcept {
						return lhs.rank < rhs.rank || (!(rhs.rank < lhs.rank) && lhs.order < rhs.order);
					};

					const auto keptEnd = m_RTLightCandidates.begin() + static_cast< std::ptrdiff_t >(freeEntries);

					std::ranges::nth_element(m_RTLightCandidates, keptEnd, closerFirst);

					m_RTLightCandidates.erase(keptEnd, m_RTLightCandidates.end());

					std::ranges::sort(m_RTLightCandidates, {}, &RTLightCandidate::order);
				}

				for ( const auto & candidate : m_RTLightCandidates )
				{
					gpuData[lightIndex] = candidate.data;

					lightIndex++;
				}

				lightBuffer->unmapMemory();
				lightBuffer->noteHostWritten(static_cast< VkDeviceSize >(lightIndex) * sizeof(GPULightData));
				m_RTLightCount = lightIndex;
			}
			else
			{
				errors++;
			}
		}

		return errors == 0;
	}

	std::ostream &
	operator<< (std::ostream & out, const LightSet & obj)
	{
		const Base::MutexLock lock{obj.m_lightsAccess};

		out <<
			"Ambient light color : " << obj.m_ambientLightColor << " (emitted " << obj.m_ambientEmissionChromaticity << ")" "\n"
			"Ambient light intensity : " << obj.m_ambientLightIntensity << "\n";

		if ( obj.m_directionalLights.empty() )
		{
			out << "No directional light." << "\n";
		}
		else
		{
			out << "Directional lights : " << obj.m_directionalLights.size() << "\n";

			for ( const auto & light : obj.m_directionalLights )
			{
				out << " - light #" << light->UBOIndex() << " color : " << light->authoredColor() << " (emitted " << light->emissionChromaticity() << "), intensity : " << light->intensity() << "\n";
			}
		}

		if ( obj.m_pointLights.empty() )
		{
			out << "No point light." << "\n";
		}
		else
		{
			out << "Point lights : " << obj.m_pointLights.size() << "\n";

			for ( const auto & light : obj.m_pointLights )
			{
				out << " - light #" << light->UBOIndex() << " color : " << light->authoredColor() << " (emitted " << light->emissionChromaticity() << "), intensity : " << light->intensity() << "\n";
			}
		}

		if ( obj.m_spotLights.empty() )
		{
			out << "No spotlight." << "\n";
		}
		else
		{
			out << "Spot lights : " << obj.m_spotLights.size() << "\n";

			for ( const auto & light : obj.m_spotLights )
			{
				out << " - light #" << light->UBOIndex() << " color : " << light->authoredColor() << " (emitted " << light->emissionChromaticity() << "), intensity : " << light->intensity() << "\n";
			}
		}

		return out;
	}

	std::string
	to_string (const LightSet & obj) noexcept
	{
		std::stringstream output;

		output << obj;

		return output.str();
	}
}
