/*
 * src/Scenes/Scene.cpp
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
#include <cmath>
#include <iterator>
#include <ranges>
#include <sstream>

/* Local inclusions. */
#include "AnyValue.hpp"
#include "Audio/Ambience.hpp"
#include "Audio/HardwareOutput.hpp"
#include "Audio/ListenerMedium.hpp"
#include "Audio/Manager.hpp"
#include "Audio/SoundResource.hpp"
#include "Audio/Types.hpp"
#include "BlobTrait.hpp"
#include "Component/CharacterController.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/RayTracing.hpp"
#include "Graphics/Renderable/AbstractBackground.hpp"
#include "Graphics/Renderer.hpp"
#include "Input/Manager.hpp"
#include "Math/Base.hpp"
#include "ObservableTrait.hpp"
#include "Physics/MovableTrait.hpp"
#include "Physics/Physics.hpp"
#include "PrimaryServices.hpp"
#include "Scenes/AbstractNodeController.hpp"
#include "Scenes/AVConsole/AbstractVirtualDevice.hpp"
#include "Scenes/BindlessTextureSet.hpp"
#include "Scenes/Component/Abstract.hpp"
#include "Scenes/Component/Camera.hpp"
#include "Scenes/Component/Microphone.hpp"
#include "Scenes/Component/Visual.hpp"
#include "Scenes/GroundLevelInterface.hpp"
#include "Scenes/LightSet.hpp"
#include "Scenes/Node.hpp"
#include "Scenes/NodeController.hpp"
#include "Scenes/NodeCrawler.hpp"
#include "Scenes/OctreeSector.hpp"
#include "Scenes/OrbitController.hpp"
#include "Scenes/PhysicsDigest.hpp"
#include "Scenes/PhysicsRecorder.hpp"
#include "Scenes/SceneInstanceTransforms.hpp"
#include "Scenes/SceneMetaData.hpp"
#include "Scenes/SeaLevelInterface.hpp"
#include "Scenes/StaticDrawTable.hpp"
#include "Scenes/StaticEntity.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"

/* Forward declarations. */
namespace EmEn::Resources
{
	class Manager;
}

namespace EmEn::Scenes
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Physics;
	using namespace Graphics;

	Scene::Scene (Renderer & graphicsRenderer, Audio::Manager & audioManager, const std::string & name, float boundary, const std::shared_ptr< Renderable::AbstractBackground > & background, const std::shared_ptr< GroundLevelInterface > & ground, const std::shared_ptr< SeaLevelInterface > & seaLevel, const SceneOctreeOptions & octreeOptions) noexcept
		: NameableTrait{name},
		m_graphicsRenderer{graphicsRenderer},
		m_rootNode{std::make_shared< Node >(*this)},
		m_backgroundResource{background},
		m_environmentCubemap{graphicsRenderer.getDefaultTextureCubemap()},
		m_groundLevelRenderable{renderableOf(ground)},
		m_groundLevel{ground},
		m_seaLevelRenderable{renderableOf(seaLevel)},
		m_seaLevel{seaLevel},
		m_AVConsoleManager{name, graphicsRenderer, audioManager},
		m_sceneMetaData{graphicsRenderer.device(), graphicsRenderer.rayTracing().accelerationStructureBuilder(), &graphicsRenderer.deferredDestructor()},
		m_instanceTransforms{graphicsRenderer.device(), &graphicsRenderer.deferredDestructor()},
		m_boundary{boundary},
		m_backgroundPhotometryDirty{m_backgroundResource != nullptr}
	{
		this->observe(&m_AVConsoleManager);
		this->observe(m_rootNode.get());
		this->observe(&graphicsRenderer);

		/* A scene built with its ground and its sea presents one to the other at once. */
		this->presentGroundToSea();

		/* Mirror the GPU descriptor table capacities into the per-scene set: they are resolved from
		 * the device's update-after-bind budget at renderer initialization and are lower than the
		 * desired ones on MoltenVK (Metal caps argument buffers at 1024 samplers). Allocating a slot
		 * the table cannot hold would silently drop the texture. */
		{
			const auto & bindlessTextureManager = graphicsRenderer.bindlessTextureManager();

			m_bindlessTextureSet.setCapacities({
				.maxTextures2D = bindlessTextureManager.maxTextures2D(),
				.maxTexturesCube = bindlessTextureManager.maxTexturesCube(),
				.maxTexturesCubeArray = bindlessTextureManager.maxTexturesCubeArray(),
				.maxTextures3D = bindlessTextureManager.maxTextures3D(),
				.firstDynamicSlot = bindlessTextureManager.firstDynamicSlot(),
				.firstDynamicCubeSlot = bindlessTextureManager.firstDynamicCubeSlot()
			});
		}

		/* An asynchronously loading background pushes its photometry (luminance) once
		 * loaded — see the polling block at the top of processLogics(). */

		auto & settings = graphicsRenderer.primaryServices().settings();

		/* Initialize per-frame RT SSBOs to match the renderer's frames-in-flight count. */
		if ( m_sceneMetaData.isRayTracingEnabled() )
		{
			static_cast< void >(m_sceneMetaData.initializePerFrameBuffers(graphicsRenderer.framesInFlight()));

			m_TLASDistance = settings.getOrSetDefault< float >(GraphicsRayTracingTLASDistanceKey, DefaultGraphicsRayTracingTLASDistance);
		}

		/* Initialize per-frame instance transforms SSBOs and descriptor sets (non-instanced rendering path). */
		static_cast< void >(m_instanceTransforms.initializePerFrameBuffers(graphicsRenderer));

		m_LODScreenCoverageThreshold = settings.getOrSetDefault< float >(GraphicsLODScreenCoverageThresholdKey, DefaultGraphicsLODScreenCoverageThreshold);

		/* ⚠️ The SAME key and clamp as Saphir::LightGenerator: the receiving shader samples cascade c + 1 over this
		 * band at the end of cascade c, so the caster list of c + 1 must cover the band too. */
		m_cascadeBlendRatio = std::clamp(settings.getOrSetDefault< float >(GraphicsShadowMappingCascadeBlendRatioKey, DefaultGraphicsShadowMappingCascadeBlendRatio), 0.0F, 0.5F);

		this->buildOctrees(octreeOptions);
	}

	Scene::~Scene ()
	{
		/* From 'Scene setup data' */
		{
			m_initialized = false;

			/* NOTE: Destroy and release per-scene post-process stack. */
			if ( m_postProcessStack != nullptr )
			{
				m_postProcessStack->destroyAll();
				m_postProcessStack.reset();
			}

			/* NOTE: Stop and release ambience. */
			if ( m_ambience != nullptr )
			{
				m_ambience->stop();
				m_ambience = nullptr;
			}

			/* NOTE: The world sounds go back to the audio pool. */
			this->releaseWorldSounds(false);

			/* NOTE: The listener goes back to the open air if this scene put it under its sea. */
			this->releaseSeaSound();

			/* NOTE: Other data are trivial. */
		}

		/* From 'Structures for faster access to specific data' */
		{
			/* NOTE: Release all shared_ptr on entity components. */
			m_modifiers.clear();

			/* NOTE: Release all shared_ptr on entity components. */
			m_renderToViews.clear();
			m_renderToTextures.clear();
			m_renderToShadowMaps.clear();

			/* NOTE: Release all shared_ptr. */
			for ( auto & visual : m_sceneVisualComponents )
			{
				visual.reset();
			}

			/* NOTE: Releasing octrees provoked by the smart-pointer reset. */
			//this->destroyOctrees();
			m_physicsOctree = nullptr;
			m_physicsOctreeOverflow.clear();
			m_renderingOctree = nullptr;
			m_renderingOctreeOverflow.clear();
		}

		/* From 'Managers deeply linked to the scene content' */
		{
			/* Release the shared_ptr on a scene node. */
			for ( auto * controller : m_nodeControllers )
			{
				controller->releaseNode();
			}

			/* Release all shared_ptr on renderable. */
			for ( auto & renderList : m_renderLists )
			{
				renderList.clear();
			}

			/* Release all shared_ptr on entity components, should remove renderTarget (shadow map). */
			m_lightSet.removeAllLights();
			m_lightSet.terminate(*this);

			/* [OFFSCREEN-CLEANUP] Crash here! */
			m_AVConsoleManager.clear();
		}

		/* From 'Real scene content holder' */
		{
			/* NOTE: Release shared_ptr */
			m_seaLevelRenderable.reset();
			m_seaLevel.reset();
			m_groundLevelRenderable.reset();
			m_groundLevel.reset();
			m_backgroundResource.reset();

			/* NOTE: Release all shared_ptr */
			m_staticDrawTable.clear();
			m_activeStaticEntities.clear();
			m_staticEntities.clear();

			/* NOTE: Destroy the node tree and reset the root node. */
			this->resetNodeTree();
			this->setFrameInProgress(false);
			this->releaseRemovedNodes();
			m_rootNode.reset();
		}
	}

	/* Post-processing. */

	void
	Scene::setPostProcessStack (std::unique_ptr< PostProcessStack > stack) noexcept
	{
		/* Destroy previous stack GPU resources before replacing. */
		if ( m_postProcessStack != nullptr )
		{
			m_postProcessStack->destroyAll();
		}

		m_postProcessStack = std::move(stack);
	}

	PostProcessStack &
	Scene::requirePostProcessStack () noexcept
	{
		if ( m_postProcessStack == nullptr )
		{
			m_postProcessStack = std::make_unique< PostProcessStack >();
		}

		return *m_postProcessStack;
	}

	std::shared_ptr< Component::Camera >
	Scene::activeCamera () const noexcept
	{
		const Base::MutexLock lock{m_activeCameraAccess};

		/* Self-healing: a camera whose entity died resolves to nullptr, and the
		 * photographic effects dematerialize through the regular per-frame polling. */
		return m_activeCamera.lock();
	}

	void
	Scene::setActiveCamera (const std::shared_ptr< Component::Camera > & camera) noexcept
	{
		const Base::MutexLock lock{m_activeCameraAccess};

		m_activeCamera = camera;
	}

	bool
	Scene::switchToCamera (const std::shared_ptr< Component::Camera > & camera) noexcept
	{
		if ( camera == nullptr )
		{
			return false;
		}

		/* Camera cut (physical camera contract): the camera becomes the RENDERED point
		 * of view (primary video source reroute through the AVConsole) AND the
		 * photographic authority (active camera) — its DoF/HDR/lens setup reshapes the
		 * post-process pipeline within a frame. */
		if ( !m_AVConsoleManager.switchPrimaryVideoSource(camera->id()) )
		{
			return false;
		}

		this->setActiveCamera(camera);

		return true;
	}

	bool
	Scene::enable (Input::Manager & inputManager, Settings & /*settings*/) noexcept
	{
		/* NOTE: First initialization. */
		if ( !m_initialized )
		{
			this->registerSceneVisualComponents();

			/* Create a missing camera and/or microphone. */
			if ( !this->initializeBaseComponents() )
			{
				return false;
			}

			/* NOTE: Connecting video devices. */
			{
				if ( !m_AVConsoleManager.hasPrimaryVideoOutput() )
				{
					/* FIXME: Be aware of the offscreen view with window less application. */
					if ( const auto swapChain = m_AVConsoleManager.graphicsRenderer().mainRenderTarget(); swapChain != nullptr )
					{
						m_AVConsoleManager.addVideoDevice(swapChain, true);

						{
							const Base::MutexLock lock{m_renderToViewAccess};

							m_renderToViews.emplace(swapChain);
						}

						TraceDebug{ClassId} << "SwapChain added to AVConsole!";
					}
				}

				if ( !m_AVConsoleManager.autoConnectPrimaryVideoDevices() )
				{
					TraceError{ClassId} << "Unable to auto-connect primary video devices !";

					return false;
				}

				if ( !m_lightSet.initialize(*this) )
				{
					TraceError{ClassId} << "Unable to initialize the light set !";

					return false;
				}
			}

			/* NOTE: Connecting audio devices (optional). */
			if ( m_AVConsoleManager.audioManager().usable() )
			{
				if ( !m_AVConsoleManager.hasPrimaryAudioOutput() )
				{
					const auto defaultSpeaker = std::make_shared< Audio::HardwareOutput >(AVConsole::Manager::DefaultSpeakerName, m_AVConsoleManager.audioManager());

					m_AVConsoleManager.addAudioDevice(defaultSpeaker, true);
				}

				if ( !m_AVConsoleManager.autoConnectPrimaryAudioDevices() )
				{
					TraceError{ClassId} << "Unable to auto-connect primary audio devices !";

					return false;
				}
			}
			else
			{
				TraceWarning{ClassId} << "No audio layer available!";
			}

			TraceSuccess{ClassId} << "Scene " << this->name() << " initialized!" "\n" << m_AVConsoleManager.getConnexionStates();

			m_initialized = true;
		}

		/* Describe the scene's environment cubemap in the bindless set; the manager writes it to
		 * the reserved slot when it syncs the active scene's set. */
		if ( m_environmentCubemap != nullptr )
		{
			m_bindlessTextureSet.setEnvironmentCubemap(m_environmentCubemap);

			TraceSuccess{ClassId} << "Scene will use environment cubemap '" << m_environmentCubemap->name() << "' !";
		}

		m_nodeControllerRegistration = inputManager.addKeyboardListener(&m_nodeController);
		m_orbitControllerRegistration = inputManager.addPointerListener(&m_orbitController);

		this->wakeupAllEntities();

		return true;
	}

	void
	Scene::disable () noexcept
	{
		/* The input manager stops calling the controllers first, then they let their node go. */
		m_nodeControllerRegistration.reset();
		m_orbitControllerRegistration.reset();

		for ( auto * controller : m_nodeControllers )
		{
			controller->releaseNode();
		}

		m_nodeController.disconnectDevice();

		this->suspendAllEntities();
	}

	size_t
	Scene::settleLoadedContent () noexcept
	{
		size_t settledCount = 0;

		{
			const Base::MutexLock lock{m_staticEntitiesAccess};

			for ( const auto & staticEntity : std::ranges::views::values(m_staticEntities) )
			{
				if ( staticEntity->settleLoadedContent() )
				{
					settledCount++;
				}
			}
		}

		{
			const Base::MutexLock lock{m_sceneNodesAccess};

			NodeCrawler< Node > crawler{m_rootNode};

			while ( crawler.fetchNextNode() )
			{
				if ( crawler.currentNode()->settleLoadedContent() )
				{
					settledCount++;
				}
			}
		}

		return settledCount;
	}

	void
	Scene::processLogics (size_t engineCycle, bool enablePhysicalSimulation) noexcept
	{
		/* ⚠️ The clock is a CYCLE COUNT; both times are DERIVED from it, never accumulated.
		 * WorldPhysicsUpdateCycleDurationMS is 1000/60 in INTEGER arithmetic = 16, so accumulating
		 * it gained only 960 ms per real second: every consumer of lifetimeMS ran 4.2% SLOW, which
		 * on a flipbook is an audible-scale error (a 228 ms Doom animation frame drifts a full
		 * frame behind every ~24 cycles). The microsecond step is not exact either (16666 for
		 * 16666.67: 40 µs lost per second), hence the cycle count (Constants.hpp,
		 * logicCyclesToMicroseconds()). Still monotonic, still cheap. */
		m_lifetimeCycles.fetch_add(1, std::memory_order_relaxed);

		/* Deferred background photometry: requests come from ANY thread (console, input
		 * callbacks, resource loading), the application mutates the scene (entities, lights,
		 * view UBOs) and therefore only ever happens here, on the logic thread, once the
		 * background resource is loaded. */
		if ( m_backgroundResource != nullptr && m_backgroundResource->isLoaded() )
		{
			if ( m_backgroundPhotometryDirty.exchange(false) )
			{
				this->refreshAmbientLightProperties();
			}

			if ( m_backgroundLightingRequested )
			{
				this->applyBackgroundLightingNow();
			}
		}

		/* The world sounds whose sound ended go back to the audio pool (playSoundAt()). */
		this->releaseWorldSounds(true);

		/* Environment IBL follows the adopted environment cubemap (any thread may have
		 * changed the description; idle cost is one mutex lock + a pointer compare). */
		this->updateEnvironmentIBL();

		/* ... and the ambient pass' diffuse IBL leg follows whoever owns the indirect diffuse
		 * this frame (an enabled RTGI gathers the same sky itself). */
		this->updateIBLDiffuseOwnership();

		/* The node controllers apply what the input devices recorded since the last cycle: this thread is the only
		 * writer of a controlled node (AbstractNodeController). */
		for ( auto * controller : m_nodeControllers )
		{
			controller->update();
		}

		/* Update scene static entities logics: only those that have something to do, the others are at rest. */
		{
			const Base::MutexLock lock{m_staticEntitiesAccess};

			this->patrolStaticEntities();
			this->collectRequestedStaticEntities();

			for ( const auto & staticEntity : m_activeStaticEntities )
			{
				/* Refiled when it reports a move, and when what it draws changed its box without one (a beam or a path
				 * whose points moved): else it stays in the sector of its first box and is culled with it. */
				const auto moved = staticEntity->runLogicCycle(*this, engineCycle);
				const auto reshaped = staticEntity->takeRenderBoxChange();

				if ( moved || reshaped )
				{
					this->checkEntityLocationInOctrees(staticEntity);
				}
			}
		}

		/* Update scene nodes logics. */
		{
			const Base::MutexLock lock{m_sceneNodesAccess};

			NodeCrawler< Node > crawler{m_rootNode};

			while ( crawler.fetchNextNode() )
			{
				const auto & currentNode = crawler.currentNode();

				/* A node is refiled when it reports its move, but also when its WORLD frame changed without one: a
				 * parent moved it, a component set its frame, an animation, or it does not collide (its processLogics()
				 * never reports) — and when what it draws changed its BOX without moving it: a beam or a path whose
				 * points moved, a skinned pose (takeRenderBoxChange()). Otherwise it stays in its first sector and is
				 * culled with it. */
				const auto moved = currentNode->processLogics(*this, engineCycle);
				const auto reshaped = currentNode->takeRenderBoxChange();

				if ( moved || reshaped || (currentNode->isRenderable() && currentNode->movedSinceFiled(currentNode->getWorldCoordinates())) )
				{
					this->checkEntityLocationInOctrees(currentNode);
					currentNode->recordFiledFrame(currentNode->getWorldCoordinates());
				}
			}

			/* Clean all dead nodes. */
			m_rootNode->trimTree();
		}

		/* Update scene-level visual components (background, ground, sea).
		 * These are not entity components, so they must be updated explicitly. */
		for ( const auto & component : m_sceneVisualComponents )
		{
			if ( component != nullptr )
			{
				component->processLogics(*this);
			}
		}

		/* NOTE: The physics step: it integrates the collidable dynamic bodies and resolves the contacts. */
		if ( enablePhysicalSimulation )
		{
			this->resolveCollisions(m_physicsMovedEntities, m_physicsImpacts);

			/* The content notifications the step raised (onEntityContentModified()), now that its lock is released. The
			 * step no longer marks this thread, so none of them is deferred again while the list is walked. */
			for ( const auto & entity : m_physicsDeferredContent )
			{
				this->onEntityContentModified(entity);
			}

			m_physicsDeferredContent.clear();

			/* Relocated in the octrees once the step released the physics octree lock. */
			for ( const auto & entity : m_physicsMovedEntities )
			{
				this->checkEntityLocationInOctrees(entity);
				entity->recordFiledFrame(entity->getWorldCoordinates());
			}

			/* The characters' events (landed, left the ground, hit a wall), outside the lock too. */
			for ( const auto & character : m_physicsCharacters )
			{
				character->notifyEvents();
			}

			/* The impacts, emitted outside the lock too (NodeCollision): a handler may create or remove entities. */
			for ( const auto & [entity, impactForce] : m_physicsImpacts )
			{
				if ( auto * movable = entity->getMovableTrait(); movable != nullptr )
				{
					movable->onCollision(impactForce);
				}
			}
		}

		/* The end-of-cycle physics state, recorded only while a recording is armed (a measurement tool). */
		m_physicsRecorder.sample(*this);

		/* The end-of-cycle digest of the step's bodies, only while a digest recording is armed (a replay's proof). */
		m_physicsDigest.sample(m_cycle, m_physicsBodyEntities);

		if ( m_groundLevel != nullptr )
		{
			const auto worldCoordinates = m_AVConsoleManager.getPrimaryVideoDevice()->getWorldCoordinates();

			m_groundLevel->updateVisibility(worldCoordinates.position());
		}

		/* Update Cascaded Shadow Maps for directional lights.
		 * CSM needs the camera frustum corners to compute tight-fit cascade projections each frame. */
		this->updateCSMCascades(m_AVConsoleManager.graphicsRenderer().mainRenderTarget());

		/* The clouds' shadow follows the camera too, on the sun that carries it. */
		this->updateCloudShadows();

		/* What the sea does to the light that goes under it, on every directional light. */
		this->updateSeaLight();

		/* What the sea does to the sound around the listener. */
		this->updateSeaSound();

		/* Update audio ambience if active. */
		if ( m_ambience != nullptr && m_ambience->isPlaying() )
		{
			m_ambience->update();
		}

		m_cycle++;
	}

	bool
	Scene::contains (const Vector< 3, float > & worldPosition) const noexcept
	{
		/* Checks on X axis. */
		if ( worldPosition[X] > m_boundary || worldPosition[X] < -m_boundary )
		{
			return false;
		}

		/* Checks on Y axis. */
		if ( worldPosition[Y] > m_boundary || worldPosition[Y] < -m_boundary )
		{
			return false;
		}

		/* Checks on Z axis. */
		if ( worldPosition[Z] > m_boundary || worldPosition[Z] < -m_boundary )
		{
			return false;
		}

		return true;
	}

	bool
	Scene::rebuildRenderingOctree (bool keepElements) noexcept
	{
		const Base::MutexLock lock{m_renderingOctreeAccess};

		if ( m_boundary <= 0.0F )
		{
			Tracer::error(ClassId, "The scene boundary is null ! Unable to rebuild an octree !");

			return false;
		}

		/* Allocate a new octree. */
		const auto newOctree = std::make_shared< OctreeSector< AbstractEntity, false > >(
			Vector< 3, float >{m_boundary, m_boundary, m_boundary},
			Vector< 3, float >{-m_boundary, -m_boundary, -m_boundary},
			m_renderingOctree->maxElementPerSector(),
			m_renderingOctree->autoCollapseEnabled()
		);

		/* Transfer all elements from the previous octree to the new one.
		 * ⚠️ EVERY sector's own elements, not the root's: an element lives in the deepest sector that contains it,
		 * so the root owns only what straddles its first split — this transferred almost nothing, and the render
		 * lists that query the octree would have lost every entity. What the new bounds cannot file joins the
		 * overflow, which the render lists always walk. */
		std::vector< std::shared_ptr< AbstractEntity > > elements;

		if ( keepElements )
		{
			m_renderingOctree->forEachElement([&elements] (const std::shared_ptr< AbstractEntity > & element) {
				elements.emplace_back(element);
			});

			for ( const auto & element : m_renderingOctreeOverflow )
			{
				elements.emplace_back(element);
			}
		}

		m_renderingOctreeOverflow.clear();

		for ( const auto & element : elements )
		{
			if ( element->isRenderable() && !newOctree->insert(element) )
			{
				m_renderingOctreeOverflow.insert(element);
			}
		}

		m_renderingOctree = nullptr;
		m_renderingOctree = newOctree;

		return true;
	}

	bool
	Scene::rebuildPhysicsOctree (bool keepElements) noexcept
	{
		const Base::MutexLock lock{m_physicsOctreeAccess};

		if ( m_boundary <= 0.0F )
		{
			Tracer::error(ClassId, "The scene boundary is null ! Unable to rebuild an octree !");

			return false;
		}

		/* Allocate a new octree. */
		const auto newOctree = std::make_shared< OctreeSector< AbstractEntity, true > >(
			Vector< 3, float >{m_boundary, m_boundary, m_boundary},
			Vector< 3, float >{-m_boundary, -m_boundary, -m_boundary},
			m_physicsOctree->maxElementPerSector(),
			m_physicsOctree->autoCollapseEnabled()
		);

		/* Transfer all elements from the previous octree to the new one: EVERY sector's own elements, not the root's
		 * (an element lives in the deepest sector that contains it; the root owns only what straddles its first split,
		 * and this transferred almost nothing — the same defect the rendering octree's rebuild had). */
		std::vector< std::shared_ptr< AbstractEntity > > elements;

		if ( keepElements )
		{
			m_physicsOctree->forEachElement([&elements] (const std::shared_ptr< AbstractEntity > & element) {
				elements.emplace_back(element);
			});

			for ( const auto & element : m_physicsOctreeOverflow | std::views::values )
			{
				elements.emplace_back(element);
			}
		}

		/* What the new bounds cannot file joins the overflow, which the physics step always gathers. */
		m_physicsOctreeOverflow.clear();

		for ( const auto & element : elements )
		{
			if ( element->isCollidable() && !newOctree->insert(element) )
			{
				m_physicsOctreeOverflow.emplace(element->creationNumber(), element);
			}
		}

		m_physicsOctree = nullptr;
		m_physicsOctree = newOctree;

		return true;
	}

	std::string
	Scene::getSectorSystemStatistics (bool showTree) const noexcept
	{
		std::stringstream output;

		const Base::MutexLock renderingLock{m_renderingOctreeAccess};

		if ( m_renderingOctree == nullptr )
		{
			output << "No rendering octree enabled !" "\n";
		}
		else
		{
			output <<
				"Rendering octree :" "\n"
				"Sector depth: " << m_renderingOctree->getDepth() << "\n"
				"Sector count: " << m_renderingOctree->getSectorCount() << "\n"
				"Root element count: " << m_renderingOctree->elements().size() << '\n';

			if ( showTree )
			{
				m_renderingOctree->forEachElement([&output] (const std::shared_ptr< AbstractEntity > & element) {
					output << "\t" "- " << element->name() << "\n";
				});
			}
		}

		const Base::MutexLock physicsLock{m_physicsOctreeAccess};

		if ( m_physicsOctree == nullptr )
		{
			output << "No physics octree enabled !" "\n";
		}
		else
		{
			output <<
				"Physics octree :" "\n"
				"Sector depth: " << m_physicsOctree->getDepth() << "\n"
				"Sector count: " << m_physicsOctree->getSectorCount() << "\n"
				"Root element count: " << m_physicsOctree->elements().size() << '\n';

			if ( showTree )
			{
				m_physicsOctree->forEachElement([&output] (const std::shared_ptr< AbstractEntity > & element) {
					output << "\t" "- " << element->name() << "\n";
				});
			}
		}

		return output.str();
	}

	Audio::Ambience &
	Scene::ambience () noexcept
	{
		if ( m_ambience == nullptr )
		{
			TraceDebug{ClassId} << "Creating the ambience for the scene '" << this->name() << "' ...";

			m_ambience = std::make_unique< Audio::Ambience >(m_AVConsoleManager.audioManager());
		}

		return *m_ambience;
	}

	bool
	Scene::loadAmbience (Resources::Manager & resourceManager, const std::filesystem::path & filepath) noexcept
	{
		return this->ambience().loadSoundSet(resourceManager, filepath);
	}

	void
	Scene::startAmbience () const noexcept
	{
		if ( m_ambience == nullptr )
		{
			TraceDebug{ClassId} << "The scene '" << this->name() << "' doesn't have an Ambience to start!";

			return;
		}

		m_ambience->start();
	}

	void
	Scene::stopAmbience () const noexcept
	{
		if ( m_ambience == nullptr )
		{
			TraceDebug{ClassId} << "The scene '" << this->name() << "' doesn't have an Ambience to stop!";

			return;
		}

		m_ambience->stop();
	}

	void
	Scene::resetAmbience () const noexcept
	{
		if ( m_ambience == nullptr )
		{
			TraceDebug{ClassId} << "The scene '" << this->name() << "' doesn't have an Ambience to reset!";

			return;
		}

		m_ambience->resetSoundSet();
	}

	void
	Scene::playSoundAt (const Vector< 3, float > & position, const std::shared_ptr< Audio::SoundResource > & sound, float gain, float pitch) noexcept
	{
		if ( sound == nullptr )
		{
			TraceError{ClassId} << "playSoundAt(), no sound given to the scene '" << this->name() << "' !";

			return;
		}

		if ( !std::isfinite(gain) || !std::isfinite(pitch) || !std::isfinite(position[X]) || !std::isfinite(position[Y]) || !std::isfinite(position[Z]) )
		{
			TraceError{ClassId} << "playSoundAt(), a non-finite position, gain or pitch for '" << sound->name() << "' is refused.";

			return;
		}

		/* NOTE: A world sound is an event of now: played once its loading finished, it would sound out of place. */
		if ( !sound->isLoaded() )
		{
			TraceWarning{ClassId} << "playSoundAt(), the sound '" << sound->name() << "' is not loaded yet (preload it): not played.";

			return;
		}

		const Base::MutexLock lock{m_worldSoundsAccess};

		auto * voice = this->acquireWorldSoundVoice();

		if ( voice == nullptr )
		{
			TraceDebug{ClassId} << "playSoundAt(), no free source in the audio pool: '" << sound->name() << "' not played.";

			return;
		}

		auto & source = **voice;

		source.setPosition(position);
		source.setGain(std::abs(gain));
		source.setPitch(pitch);
		source.setSoundPath(this->soundPathAt(position));
		static_cast< void >(source.play(sound, Audio::PlayMode::Once));
	}

	Audio::SourceRequest *
	Scene::acquireWorldSoundVoice () noexcept
	{
		/* A held voice whose sound ended is reused as it is. */
		for ( auto & voice : m_worldSounds )
		{
			if ( voice != nullptr && voice->isFinished() )
			{
				return &voice;
			}
		}

		/* An empty slot asks the pool. */
		for ( auto & voice : m_worldSounds )
		{
			if ( voice == nullptr )
			{
				voice = m_AVConsoleManager.audioManager().requestSource();

				return voice != nullptr ? &voice : nullptr;
			}
		}

		/* Every voice plays: the next one in turn is cut for the new sound (the cursor stays < MaxWorldSounds). */
		auto & voice = *std::next(m_worldSounds.begin(), static_cast< std::ptrdiff_t >(m_nextWorldSound));

		m_nextWorldSound = (m_nextWorldSound + 1) % MaxWorldSounds;

		return &voice;
	}

	size_t
	Scene::activeWorldSoundCount () const noexcept
	{
		const Base::MutexLock lock{m_worldSoundsAccess};

		return static_cast< size_t >(std::ranges::count_if(m_worldSounds, [] (const auto & voice) {
			return voice != nullptr && !voice->isFinished();
		}));
	}

	void
	Scene::releaseWorldSounds (bool finishedOnly) noexcept
	{
		/* NOTE: The pool stops and resets a source given back (Audio::Manager::releaseSource()). */
		const Base::MutexLock lock{m_worldSoundsAccess};

		for ( auto & voice : m_worldSounds )
		{
			if ( voice != nullptr && (!finishedOnly || voice->isFinished()) )
			{
				voice.reset();
			}
		}
	}

	namespace
	{
		/**
		 * @brief Turns a depth under a sea into an immersion for the sound: 0 in the air, 1 under the level, the
		 * change spread over the transition depth and centred on the level.
		 * @note A function of the depth alone: a listener (or a source) bobbing at the surface hears a continuous
		 * change, and the same place always sounds the same (owner decision 2026-11-26).
		 * @param depth The depth under the sea in metres, positive under the level. A non-finite one answers 0.
		 * @param transitionDepth The height of the transition in metres. @pre Above zero (SeaSoundSettings::isValid()).
		 * @return float
		 */
		[[nodiscard]]
		float
		seaImmersion (float depth, float transitionDepth) noexcept
		{
			return std::isfinite(depth) ? std::clamp((depth / transitionDepth) + 0.5F, 0.0F, 1.0F) : 0.0F;
		}
	}

	void
	Scene::updateSeaSound () noexcept
	{
		auto & audioManager = m_AVConsoleManager.audioManager();

		/* The open air of this scene. */
		Audio::ListenerMedium medium{};
		medium.speedOfSound = m_environmentPhysicalProperties.speedOfSound();

		auto immersion = 0.0F;

		if ( m_seaLevel != nullptr )
		{
			if ( const auto listener = m_AVConsoleManager.getPrimaryAudioDevice(); listener != nullptr )
			{
				const auto settings = m_seaLevel->soundSettings();
				const auto depth = m_seaLevel->getDepthAt(listener->getWorldCoordinates().position());

				immersion = seaImmersion(depth, settings.transitionDepth);

				if ( immersion > 0.0F )
				{
					/* NOTE: The gains are blended in decibels (geometrically), with a floor at -60 dB on the way: a
					 * gain of zero would otherwise cut the sound at the first centimetre. Fully under, the sea's
					 * values exactly. */
					const auto blendGain = [immersion] (float underWater) {
						constexpr auto GainFloor{0.001F};

						return immersion >= 1.0F ? underWater : std::pow(std::max(underWater, GainFloor), immersion);
					};

					medium.gain = blendGain(settings.gain);
					medium.gainHF = blendGain(settings.gainHF);
					medium.reverbGain = settings.reverb * immersion;
					medium.speedOfSound = Math::linearInterpolation(medium.speedOfSound, Physics::SpeedOfSound::Water< float >, immersion);
				}
			}
		}

		m_listenerImmersion.store(immersion, std::memory_order_relaxed);

		/* NOTE: The manager skips a medium it already applied. */
		audioManager.setListenerMedium(medium);

		/* NOTE: A world sound still playing follows the listener across the surface (a source skips a path it
		 * already carries). Only when a sea is there: without one every path is clear, and stays so. */
		if ( m_seaLevel != nullptr )
		{
			const Base::MutexLock lock{m_worldSoundsAccess};

			for ( const auto & voice : m_worldSounds )
			{
				if ( voice != nullptr && !voice->isFinished() )
				{
					voice->setSoundPath(this->soundPathAt(voice->position()));
				}
			}
		}

		/* NOTE: The sound of being under the sea: a voice taken when the listener goes under, its gain following
		 * the immersion, given back when the listener comes out or the sound is removed. */
		{
			const Base::MutexLock lock{m_worldSoundsAccess};

			if ( m_submergedSound == nullptr || immersion <= 0.0F )
			{
				m_submergedVoice.reset();
			}
			else if ( m_submergedSound->isLoaded() )
			{
				if ( m_submergedVoice == nullptr )
				{
					m_submergedVoice = audioManager.requestSource();

					if ( m_submergedVoice != nullptr )
					{
						/* NOTE: Not placed in the world: it stays on the listener. And out of the listener's medium:
						 * it already is the sound of being under water (owner decision 2026-11-26). */
						m_submergedVoice->setRelativeState(true);
						m_submergedVoice->ignoreListenerMedium(true);
						m_submergedVoice->setGain(0.0F);
						static_cast< void >(m_submergedVoice->play(m_submergedSound, Audio::PlayMode::Loop));
					}
				}

				if ( m_submergedVoice != nullptr )
				{
					m_submergedVoice->setGain(m_submergedGain * immersion);
				}
			}
		}
	}

	void
	Scene::setSubmergedSound (const std::shared_ptr< Audio::SoundResource > & sound, float gain) noexcept
	{
		if ( !std::isfinite(gain) )
		{
			TraceError{ClassId} << "setSubmergedSound(), a non-finite gain is refused.";

			return;
		}

		const Base::MutexLock lock{m_worldSoundsAccess};

		/* NOTE: Another sound: the voice is given back, updateSeaSound() takes one for the new sound. */
		if ( sound != m_submergedSound )
		{
			m_submergedVoice.reset();
			m_submergedSound = sound;
		}

		m_submergedGain = std::clamp(gain, 0.0F, 1.0F);
	}

	float
	Scene::submergedSoundGain () const noexcept
	{
		const Base::MutexLock lock{m_worldSoundsAccess};

		return m_submergedGain;
	}

	std::string
	Scene::submergedSoundName () const noexcept
	{
		const Base::MutexLock lock{m_worldSoundsAccess};

		return m_submergedSound != nullptr ? m_submergedSound->name() : std::string{};
	}

	Audio::SoundPath
	Scene::soundPathAt (const Vector< 3, float > & worldPosition) const noexcept
	{
		if ( m_seaLevel == nullptr )
		{
			return {};
		}

		const auto settings = m_seaLevel->soundSettings();
		const auto sourceImmersion = seaImmersion(m_seaLevel->getDepthAt(worldPosition), settings.transitionDepth);

		/* NOTE: How much of the surface lies between the two: 0 on the same side, 1 on opposite sides. */
		const auto crossing = std::abs(sourceImmersion - m_listenerImmersion.load(std::memory_order_relaxed));

		if ( crossing <= 0.0F )
		{
			return {};
		}

		/* NOTE: Blended in decibels with a floor at -60 dB on the way, like the listener's medium: fully across,
		 * the sea's values exactly. */
		const auto blendGain = [crossing] (float across) {
			constexpr auto GainFloor{0.001F};

			return crossing >= 1.0F ? across : std::pow(std::max(across, GainFloor), crossing);
		};

		return {.gain = blendGain(settings.crossingGain), .gainHF = blendGain(settings.crossingGainHF)};
	}

	void
	Scene::releaseSeaSound () noexcept
	{
		{
			const Base::MutexLock lock{m_worldSoundsAccess};

			m_submergedVoice.reset();
		}

		if ( m_listenerImmersion.exchange(0.0F, std::memory_order_relaxed) <= 0.0F )
		{
			return;
		}

		Audio::ListenerMedium medium{};
		medium.speedOfSound = m_environmentPhysicalProperties.speedOfSound();

		m_AVConsoleManager.audioManager().setListenerMedium(medium);
	}

	bool
	Scene::onNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept
	{
		/* Handle Renderer resize notifications to resize the post-process stack. */
		if ( observable->is(Renderer::getClassUID()) )
		{
			if ( notificationCode == Renderer::WindowContentRefreshed && m_postProcessStack != nullptr )
			{
				const auto mainRT = m_AVConsoleManager.graphicsRenderer().mainRenderTarget();

				if ( mainRT != nullptr )
				{
					const auto & extent = mainRT->extent();

					if ( !m_postProcessStack->resizeAll(extent.width, extent.height) )
					{
						TraceError{ClassId} << "Failed to resize the post-process stack on window resize !";
					}
				}
			}

			return true;
		}

		if ( observable == &m_AVConsoleManager )
		{
			this->checkAVConsoleNotification(notificationCode, data);

			/* Keep listening. */
			return true;
		}

		if ( observable->is(StaticEntity::getClassUID()) )
		{
			if ( notificationCode == AbstractEntity::EntityContentModified )
			{
				const auto * const staticEntityPayload = Base::anyValue< std::shared_ptr< StaticEntity > >(data, ClassId);

				if ( staticEntityPayload == nullptr )
				{
					return true;
				}

				const auto & staticEntity = *staticEntityPayload;

				this->onEntityContentModified(staticEntity);
			}
			else
			{
				this->checkEntityNotification(notificationCode, data);
			}

			/* Keep listening. */
			return true;
		}

		if ( observable->is(Node::getClassUID()) )
		{
			if ( notificationCode == AbstractEntity::EntityContentModified )
			{
				const auto * const nodePayload = Base::anyValue< std::shared_ptr< Node > >(data, ClassId);

				if ( nodePayload == nullptr )
				{
					return true;
				}

				const auto & node = *nodePayload;

				this->onEntityContentModified(node);
			}
			else if ( !this->checkRootNodeNotification(notificationCode, data) )
			{
				this->checkEntityNotification(notificationCode, data);
			}

			/* Keep listening. */
			return true;
		}

		/* NOTE: Don't know what it is, goodbye! */
		TraceDebug{ClassId} <<
			"Received an unhandled notification (Code:" << notificationCode << ") from observable (UID:" << observable->classUID() << ")  ! "
			"Forgetting it ...";

		return false;
	}

	bool
	Scene::initializeBaseComponents () const noexcept
	{
		auto hasCamera = false;
		auto hasMicrophone = false;

		const auto inspect = [&hasCamera, &hasMicrophone] (const Component::Abstract & component) {
			if ( component.isComponent< Component::Camera >() )
			{
				hasCamera = true;
			}
			else if ( component.isComponent< Component::Microphone >() )
			{
				hasMicrophone = true;
			}
		};

		/* The node tree first ... */
		{
			NodeCrawler< const Node > crawler{m_rootNode};

			while ( !(hasCamera && hasMicrophone) && crawler.fetchNextNode() )
			{
				crawler.currentNode()->forEachComponent(inspect);
			}
		}

		/* ... then the static entities. ⚠️ A camera or a microphone lives on EITHER kind of entity
		 * (a fixed camera is a static entity carrying the primary camera — Toolkit::
		 * generatePerspectiveCamera< StaticEntity >()); until Aug 2026 only the node tree was
		 * inspected, so such a scene got a "DefaultCamera" created on the root node, declared
		 * primary AFTER the real one — and the default camera took the video output: identity
		 * pose at the origin, no HDR, a white-over-black frame. */
		if ( !(hasCamera && hasMicrophone) )
		{
			const Base::MutexLock lock{m_staticEntitiesAccess};

			for ( const auto & staticEntity : m_staticEntities | std::views::values )
			{
				staticEntity->forEachComponent(inspect);

				/* cppcheck-suppress knownConditionTrueFalse ; 'inspect' sets both flags through its by-reference capture. */
				if ( hasCamera && hasMicrophone )
				{
					break;
				}
			}
		}

		if ( !hasCamera )
		{
			Tracer::warning(ClassId, "There is no camera in the scene ! Creating a default camera ...");

			const auto camera = m_rootNode->createChild("DefaultCameraNode", {}, this->lifetimeMS())
				->componentBuilder< Component::Camera >("DefaultCamera").asPrimary().build(true);

			if ( camera == nullptr )
			{
				Tracer::error(ClassId, "Scene initialization error : Unable to create a default camera !");

				return false;
			}
		}

		if ( !hasMicrophone )
		{
			Tracer::warning(ClassId, "There is no microphone in the scene ! Creating a default microphone ...");

			const auto microphone = m_rootNode->createChild("DefaultMicrophoneNode", {}, this->lifetimeMS())
				->componentBuilder< Component::Microphone >("DefaultMicrophone").asPrimary().build();

			if ( microphone == nullptr )
			{
				Tracer::error(ClassId, "Scene initialization error : Unable to create a default microphone !");

				return false;
			}
		}

		/* Set audio properties for this scene.
		 * NOTE: Until Aug 2026 an early `return true` inside the node crawl skipped this call
		 * whenever the scene already had both devices — i.e. in every scene with a player. It
		 * now runs unconditionally, as its comment always said it should. */
		m_AVConsoleManager.audioManager().setEnvironmentSoundProperties(m_environmentPhysicalProperties);

		return true;
	}

	bool
	Scene::buildOctrees (const SceneOctreeOptions & octreeOptions) noexcept
	{
		if ( m_boundary <= 0.0F )
		{
			Tracer::error(ClassId, "The scene boundary is null ! Unable to create an octree root sector !");

			return false;
		}

		{
			const Base::MutexLock lock{m_renderingOctreeAccess};

			if ( m_renderingOctree == nullptr )
			{
				m_renderingOctree = std::make_shared< OctreeSector< AbstractEntity, false > >(
					Vector< 3, float >{m_boundary, m_boundary, m_boundary},
					Vector< 3, float >{-m_boundary, -m_boundary, -m_boundary},
					octreeOptions.renderingOctreeAutoExpandAt,
					false
				);

				if ( octreeOptions.renderingOctreeReserve > 0 )
				{
					m_renderingOctree->reserve(octreeOptions.renderingOctreeReserve);
				}
			}
			else
			{
				TraceWarning{ClassId} << "The rendering octree already exists !";
			}
		}

		{
			const Base::MutexLock lock{m_physicsOctreeAccess};

			if ( m_physicsOctree == nullptr )
			{
				m_physicsOctree = std::make_shared< OctreeSector< AbstractEntity, true > >(
					Vector< 3, float >{m_boundary, m_boundary, m_boundary},
					Vector< 3, float >{-m_boundary, -m_boundary, -m_boundary},
					octreeOptions.physicsOctreeAutoExpandAt,
					false
				);

				if ( octreeOptions.physicsOctreeReserve > 0 )
				{
					m_physicsOctree->reserve(octreeOptions.physicsOctreeReserve);
				}
			}
			else
			{
				TraceWarning{ClassId} << "The physics octree already exists !";
			}
		}

		return true;
	}

	void
	Scene::destroyOctrees () noexcept
	{
		{
			const Base::MutexLock lock{m_renderingOctreeAccess};

			if ( m_renderingOctree != nullptr )
			{
				m_renderingOctree = nullptr;
				m_renderingOctreeOverflow.clear();
			}
		}

		{
			const Base::MutexLock lock{m_physicsOctreeAccess};

			m_physicsOctree = nullptr;
			m_physicsOctreeOverflow.clear();
		}
	}
}
