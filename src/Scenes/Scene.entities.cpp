/*
 * src/Scenes/Scene.entities.cpp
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

/* Project configuration. */
#include "emeraude_config.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <sstream>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "AnyValue.hpp"
#include "Audio/Ambience.hpp"
#include "BlobTrait.hpp"
#include "Graphics/Renderable/AbstractBackground.hpp"
#include "Graphics/TextureResource/TextureCubemap.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Vector.hpp"
#include "Mutex.hpp"
#include "NodeCrawler.hpp"
#include "Physics/CollisionModelInterface.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/AbstractNodeController.hpp"
#include "Scenes/AVConsole/Manager.hpp"
#include "Scenes/BindlessTextureSet.hpp"
#include "Scenes/Component/Abstract.hpp"
#include "Scenes/Component/AbstractModifier.hpp"
#include "Scenes/Component/BlastVolume.hpp" // IWYU pragma: keep (shared_ptr< Component::BlastVolume > converts to its base: the complete type)
#include "Scenes/Component/Camera.hpp" // IWYU pragma: keep (shared_ptr< Component::Camera > converts to its AVConsole base: the complete type)
#include "Scenes/Component/CelestialClock.hpp"
#include "Scenes/Component/CloudVolume.hpp" // IWYU pragma: keep (shared_ptr< Component::CloudVolume > converts to its base: the complete type)
#include "Scenes/Component/DirectionalLight.hpp" // IWYU pragma: keep (shared_ptr< Component::DirectionalLight > converts to its base: the complete type)
#include "Scenes/Component/FlameVolume.hpp" // IWYU pragma: keep (shared_ptr< Component::FlameVolume > converts to its base: the complete type)
#include "Scenes/Component/Microphone.hpp" // IWYU pragma: keep (shared_ptr< Component::Microphone > converts to its AVConsole base: the complete type)
#include "Scenes/Component/ParticlesEmitter.hpp" // IWYU pragma: keep (shared_ptr< Component::ParticlesEmitter > converts to its base: the complete type)
#include "Scenes/LeftPlaces.hpp"
#include "Scenes/LightSet.hpp"
#include "Scenes/MediumVolumeSet.hpp"
#include "Scenes/Node.hpp"
#include "Scenes/OctreeSector.hpp"
#include "Scenes/Ragdoll.hpp"
#include "Scenes/SkyState.hpp"
#include "Scenes/StaticEntity.hpp"
#include "Tracer.hpp"

/* Forward declarations. */
namespace EmEn::Base
{
	class Any;
}

namespace EmEn::Scenes::Component
{
	class LineLight;
	class PointLight;
	class SpotLight;
}

namespace EmEn::Scenes
{
	using namespace Base;
	using namespace Base::Math;

	namespace
	{
		/**
		 * @brief Returns a modifier's key in the scene's modifier list (ModifierKey).
		 * @pre The modifier is linked to its entity: AbstractEntity::linkComponent() gave it its link ordinal before the
		 * ModifierCreated notification.
		 * @param modifier A reference to a modifier.
		 * @return ModifierKey
		 */
		[[nodiscard]]
		ModifierKey
		modifierKey (const Component::AbstractModifier & modifier) noexcept
		{
			return {.entityCreationNumber = modifier.parentEntity().creationNumber(), .linkOrdinal = modifier.linkOrdinal()};
		}
	}

	std::shared_ptr< Node >
	Scene::findNode (const std::string & nodeName) const noexcept
	{
		NodeCrawler< Node > crawler{m_rootNode};

		while ( crawler.fetchNextNode() )
		{
			const auto & currentNode = crawler.currentNode();

			if ( currentNode->name() == nodeName )
			{
				return currentNode;
			}
		}

		return nullptr;
	}

	void
	Scene::resetNodeTree () const noexcept
	{
		const Base::MutexLock lock{m_sceneNodesAccess};

		m_rootNode->destroyTree();
	}

	std::array< size_t, 2 >
	Scene::getNodeStatistics () const noexcept
	{
		std::array< size_t, 2 > stats{0UL, 0UL};

		NodeCrawler< const Node > crawler{m_rootNode};

		const auto accountFor = [&stats] (const std::shared_ptr< const Node > & node) {
			stats[0] += node->children().size();

			stats[1] = std::max(stats[1], node->getDepth());
		};

		/* ⚠️ The crawler sits on the BASE node before the first fetch and never yields it, so
		 * the root is accounted for HERE and the loop walks its descendants only. Folding this
		 * into the loop would silently drop the root from the statistics. */
		accountFor(crawler.currentNode());

		while ( crawler.fetchNextNode() )
		{
			accountFor(crawler.currentNode());
		}

		return stats;
	}

	std::string
	Scene::getNodeSystemStatistics (bool showTree) const noexcept
	{
		std::stringstream output;

		output << "Node system: " "\n";

		if ( m_rootNode != nullptr )
		{
			const auto stats = this->getNodeStatistics();

			output <<
				"Node count: " << stats[0] << "\n"
				"Node depth: " << stats[1] << '\n';

			if ( showTree )
			{
				NodeCrawler< const Node > crawler{m_rootNode};

				const auto dumpNode = [&output] (const std::shared_ptr< const Node > & node) {
					const std::string pad(node->getDepth() * 2, ' ');

					const auto wCoords = node->getWorldCoordinates();

					output << pad <<
						"[Node:" << node->name() << "]"
						"[Location: " << wCoords.position() << ", direction: " << wCoords.forwardVector() << "] ";

					if ( node->hasComponent() )
					{
						output << '\n';

						node->forEachComponent([&output] (const Component::Abstract & component) {
							output << "   {" << component.getComponentType() << ":" << component.name() << "}" "\n";
						});
					}
					else
					{
						output << "(Empty node)" "\n";
					}
				};

				/* ⚠️ Same contract as getNodeStatistics(): the base node is never yielded by the
				 * iteration, so the root line is emitted HERE, before walking its descendants. */
				dumpNode(crawler.currentNode());

				while ( crawler.fetchNextNode() )
				{
					dumpNode(crawler.currentNode());
				}
			}
		}
		else
		{
			output << "No root node !" "\n";
		}

		return output.str();
	}

	std::shared_ptr< StaticEntity >
	Scene::createStaticEntity (const std::string & name, const CartesianFrame< float > & coordinates) noexcept
	{
		auto staticEntity = std::make_shared< StaticEntity >(*this, name, this->lifetimeMS(), coordinates);

		/* ⚠️⚠️ `emplace` on an EXISTING key is a no-op that DISCARDS its argument, and this used to
		 * return the orphan anyway: the caller then built its components onto an entity that is not
		 * in the scene, and the geometry silently never rendered. Measured on the Khronos
		 * `TransmissionTest`, whose 22 mesh-bearing nodes carry only 16 distinct names — three of
		 * them are called `BlueTransWithMask` — so the scene received 16 entities and two of the
		 * three blue spheres were absent from the grid, with nothing logged anywhere.
		 * Neither glTF nor FBX makes node names unique; the caller must expect a collision. */
		bool inserted = false;

		{
			const Base::MutexLock lock{m_staticEntitiesAccess};

			inserted = m_staticEntities.emplace(name, staticEntity).second;
		}

		if ( !inserted )
		{
			TraceError{ClassId} <<
				"A static entity named '" << name << "' is already in the scene '" << this->name() << "' ! "
				"The new one is DISCARDED — name it differently.";

			return nullptr;
		}

		this->observe(staticEntity.get());

		/* Its first logic cycle and its first publications. */
		staticEntity->requestLogics();

		return staticEntity;
	}

	void
	Scene::requestStaticEntityLogics (std::weak_ptr< const StaticEntity > staticEntity) const noexcept
	{
		const Base::MutexLock lock{m_requestedStaticEntitiesAccess};

		m_requestedStaticEntities.push_back(std::move(staticEntity));
	}

	void
	Scene::requestConstraintSolving (std::weak_ptr< Node > node) const noexcept
	{
		const Base::MutexLock lock{m_requestedConstrainedNodesAccess};

		m_requestedConstrainedNodes.push_back(std::move(node));
	}

	void
	Scene::requestPhysicsJoints (std::weak_ptr< Node > node) const noexcept
	{
		const Base::MutexLock lock{m_requestedJointedNodesAccess};

		m_requestedJointedNodes.push_back(std::move(node));
	}

	void
	Scene::requestRagdoll (std::weak_ptr< Node > node) const noexcept
	{
		const Base::MutexLock lock{m_requestedRagdollsAccess};

		m_requestedRagdolls.push_back(std::move(node));
	}

	void
	Scene::collectRequestedStaticEntities () noexcept
	{
		std::vector< std::weak_ptr< const StaticEntity > > requests;

		{
			const Base::MutexLock lock{m_requestedStaticEntitiesAccess};

			if ( m_requestedStaticEntities.empty() )
			{
				return;
			}

			requests.swap(m_requestedStaticEntities);
		}

		for ( const auto & request : requests )
		{
			const auto requested = request.lock();

			if ( requested == nullptr )
			{
				continue;
			}

			/* NOTE: By identity: the scene may have removed the entity since, and given its name to another one. */
			if ( const auto staticEntityIt = m_staticEntities.find(requested->name()); staticEntityIt != m_staticEntities.end() && staticEntityIt->second == requested )
			{
				m_activeStaticEntities.push_back(staticEntityIt->second);
			}
		}

		/* The order of the walk is the one of the whole map, whatever the order of the requests: a scene runs the same way
		 * with or without entities at rest. */
		std::ranges::sort(m_activeStaticEntities, {}, [] (const std::shared_ptr< StaticEntity > & staticEntity) -> const std::string & {
			return staticEntity->name();
		});
	}

	void
	Scene::patrolStaticEntities () noexcept
	{
		if ( m_staticEntities.empty() )
		{
			return;
		}

		const auto count = (m_staticEntities.size() + StaticEntityPatrolCycles - 1) / StaticEntityPatrolCycles;

		auto staticEntityIt = m_staticEntities.upper_bound(m_patrolledStaticEntity);

		for ( size_t index = 0; index < count; ++index )
		{
			if ( staticEntityIt == m_staticEntities.end() )
			{
				staticEntityIt = m_staticEntities.begin();
			}

			const auto & staticEntity = staticEntityIt->second;

			/* Active or not: a lamp stays active for its light, and its drawing is settled all the same. */
			if ( staticEntity->isSettledDrawingOutdated() )
			{
				staticEntity->requestLogics();
			}

			if ( !staticEntity->isActive() )
			{
				if ( staticEntity->needsLogics() )
				{
					staticEntity->requestLogics();
				}
				else if constexpr ( IsDebug )
				{
					/* Read again after the comparison: a change made by another thread meanwhile is no fault. */
					if ( !staticEntity->isPublicationCurrent() && !staticEntity->isActive() )
					{
						TraceError{ClassId} << "The static entity '" << staticEntity->name() << "' changed without asking for its publication (StaticEntity::requestLogics()) !";

						staticEntity->requestLogics();
					}
				}
			}

			m_patrolledStaticEntity = staticEntityIt->first;

			++staticEntityIt;
		}
	}

	bool
	Scene::removeStaticEntity (const std::string & name) noexcept
	{
		/* First, check the presence of the entity in the list. The lock is held around the map
		 * operations only: the unlinking below notifies observers and takes the octree locks. */
		std::shared_ptr< StaticEntity > staticEntity;

		{
			const Base::MutexLock lock{m_staticEntitiesAccess};

			const auto staticEntityIt = m_staticEntities.find(name);

			if ( staticEntityIt == m_staticEntities.end() )
			{
				return false;
			}

			staticEntity = staticEntityIt->second;
		}

		/* ⚠️ Unlink the components while the scene still OBSERVES the entity: the destruction
		 * notifications (DirectionalLightDestroyed, ...) are what unregister lights from the
		 * LightSet. Forgetting first sent them into the void — the render thread then hit a
		 * destroyed light component through the still-registered pointer (pure virtual call,
		 * found via core dump on the geometry-loader background switch, Jul 2026). */
		staticEntity->declareRemovedFromScene();
		staticEntity->clearComponents();

		this->forget(staticEntity.get());

		/* An entity is in the physics octree only if checkEntityLocationInPhysicsOctree() put it there — collidable WITH a
		 * collision model and a valid AABB — and those predicates may have changed since. So: erase unconditionally
		 * (a stale membership would keep the entity alive through the octree's shared_ptr), and
		 * WITHOUT the "not part of the octree" warning, which is only meaningful for a caller that
		 * asserts membership. ⚠️ The unconditional physics erase used to warn on every entity that
		 * never had a collision model — every explosion and fire of game-logic. */
		{
			const Base::MutexLock lock{m_physicsOctreeAccess};

			this->leavePlace(*staticEntity);

			if ( m_physicsOctree != nullptr )
			{
				m_physicsOctree->erase(staticEntity, false);
				m_physicsOctreeOverflow.erase(staticEntity->creationNumber());
			}
		}

		staticEntity->clearComponents();

		/* NOTE: Erase by identity: another thread may have removed this name and created a new
		 * entity under it while the lock was not held. */
		{
			const Base::MutexLock lock{m_staticEntitiesAccess};

			const auto staticEntityIt = m_staticEntities.find(name);

			if ( staticEntityIt != m_staticEntities.end() && staticEntityIt->second == staticEntity )
			{
				m_staticEntities.erase(staticEntityIt);
			}

			std::erase(m_activeStaticEntities, staticEntity);

			/* Once out of the lists: the logic thread announces nothing more about it. */
			staticEntity->leaveDrawTable(m_drawTable);
		}

		/* ⚠️ Once the logic thread and the particles emitters' list let it go: the frame in progress may have met it before. */
		this->keepRemovedEntity(staticEntity);

		return true;
	}

	void
	Scene::setBackground (const std::shared_ptr< Graphics::Renderable::AbstractBackground > & background) noexcept
	{
		m_backgroundResource = background;

		/* Another sky, another light: a temporal discontinuity (graphics doc 13-12 § 43). */
		this->raiseTemporalDiscontinuity();

		/* The sky IS scene content for a probe: on-demand render targets are re-baked. */
		this->signalOnDemandRenderTargets();

		/* Extract environment cubemap from background if available.
		 * NOTE: Only from a background which published itself (isReadyForInstantiation(), stored LAST by its load):
		 * until then a pool thread is assigning the background's cubemap and creating its texture, and reading
		 * either from here raced it (ThreadSanitizer, 2026-11-27). A background still loading is adopted later by
		 * getRenderableInstanceReadyForRendering(), as before. */
		if ( background != nullptr && background->isReadyForInstantiation() )
		{
			if ( const auto cubemap = background->environmentCubemap(); cubemap != nullptr )
			{
				m_environmentCubemap = cubemap;
			}
		}

		/* Describe the new environment cubemap in the bindless SET — the per-frame
		 * syncTextureSet mirrors it to the reserved slot, and updateEnvironmentIBL
		 * (logic thread) re-bakes the IBL when the identity changes. A cubemap still
		 * loading is adopted later by getRenderableInstanceReadyForRendering. */
		if ( m_environmentCubemap != nullptr && m_environmentCubemap->isCreated() )
		{
			m_bindlessTextureSet.setEnvironmentCubemap(m_environmentCubemap);

			TraceSuccess{ClassId} << "Scene will use environment cubemap '" << m_environmentCubemap->name() << "' !";
		}

		/* The IBL scale (environment luminance) follows the background — applied on the
		 * logic thread once the resource is loaded (this can be called from any thread). */
		m_backgroundPhotometryDirty = true;

		this->registerSceneVisualComponents();
	}

	std::string
	Scene::getStaticEntitySystemStatistics (bool showTree) const noexcept
	{
		std::stringstream output;

		output << "Static entity system: " "\n";

		const Base::MutexLock lock{m_staticEntitiesAccess};

		if ( m_staticEntities.empty() )
		{
			output << "No static entity !" "\n";
		}
		else
		{
			output << "Static entity count: " << m_staticEntities.size() << " (in the logic cycle: " << m_activeStaticEntities.size() << ")" "\n";

			if ( showTree )
			{
				for ( auto staticEntityIt = m_staticEntities.cbegin(); staticEntityIt != m_staticEntities.cend(); ++staticEntityIt )
				{
					const auto & staticEntity = staticEntityIt->second;

					const auto wCoords = staticEntity->getWorldCoordinates();

					output <<
						"[Static entity #" << std::distance(m_staticEntities.cbegin(), staticEntityIt) << ":" << staticEntityIt->first << "]"
						"[Location: " << wCoords.position() << ", direction: " << wCoords.forwardVector() << "] ";

					if ( staticEntity->hasComponent() )
					{
						output << '\n';

						staticEntity->forEachComponent([&output] (const Component::Abstract & component) {
							output << "   {" << component.getComponentType() << ":" << component.name() << "}" "\n";
						});
					}
					else
					{
						output << "(Empty static entity)" "\n";
					}
				}
			}
		}

		return output.str();
	}

	void
	Scene::suspendAllEntities () noexcept
	{
		/* Suspend ambience (release audio sources back to pool). */
		if ( m_ambience != nullptr )
		{
			m_ambience->suspend();
		}

		/* The world sounds are events of the moment: released, never resumed. */
		this->releaseWorldSounds(false);

		/* The listener goes back to the open air: the next active scene states its own medium. */
		this->releaseSeaSound();

		/* Suspend all static entities. */
		{
			const Base::MutexLock lock{m_staticEntitiesAccess};

			for ( const auto & entity : m_staticEntities | std::views::values )
			{
				entity->suspend();
			}
		}

		/* Suspend all nodes in the tree. */
		{
			const Base::MutexLock lock{m_sceneNodesAccess};

			NodeCrawler< Node > crawler{m_rootNode};

			while ( crawler.fetchNextNode() )
			{
				crawler.currentNode()->suspend();
			}
		}
	}

	void
	Scene::wakeupAllEntities () noexcept
	{
		/* Wakeup ambience (reacquire audio sources from pool). */
		if ( m_ambience != nullptr )
		{
			m_ambience->wakeup();
		}

		/* Wakeup all static entities. */
		{
			const Base::MutexLock lock{m_staticEntitiesAccess};

			for ( const auto & entity : m_staticEntities | std::views::values )
			{
				entity->wakeup();
			}
		}

		/* Wakeup all nodes in the tree. */
		{
			const Base::MutexLock lock{m_sceneNodesAccess};

			NodeCrawler< Node > crawler{m_rootNode};

			while ( crawler.fetchNextNode() )
			{
				crawler.currentNode()->wakeup();
			}
		}
	}

	void
	Scene::checkEntityLocationInPhysicsOctree (const std::shared_ptr< AbstractEntity > & entity) const noexcept
	{
		/* Check the entity in the physics octree. */
		if ( entity->isCollidable() )
		{
			/* NOTE: If there is no collision model, no physics simulation is possible. */
			const auto * collisionModel = entity->collisionModel();

			if ( collisionModel == nullptr )
			{
				return;
			}

			/* NOTE: Skip entities with uninitialized collision models (invalid AABBs).
			 * They will be added later when their collision geometry is loaded. */
			if ( !collisionModel->getAABB(entity->getWorldCoordinates()).isValid() )
			{
				return;
			}

			/* An entity entirely outside the boundary (a teleport) is not filed: the overflow keeps it in the physics
			 * step, which brings a moving body back inside (the boundary walls); a character is clamped by its own
			 * step. Before 2026-12-18 it was in no sector, silently never stepped again. */
			bool leftTheBounds = false;

			{
				const Base::MutexLock lock{m_physicsOctreeAccess};

				/* ⚠️ An entity the scene took down is never filed again: clearing its components announces its content once more, after it
				 * was erased, and a shape of its own (setCollisionModel()) survives them — it stayed an invisible solid until 2026-12-31.
				 * Read under the lock the removal erases it with: filed before, it is erased after; filed after, it is seen gone. */
				if ( m_physicsOctree != nullptr && !entity->isRemovedFromScene() )
				{
					this->changePlace(entity);

					if ( m_physicsOctree->updateOrInsert(entity) )
					{
						m_physicsOctreeOverflow.erase(entity->creationNumber());
					}
					else
					{
						leftTheBounds = m_physicsOctreeOverflow.emplace(entity->creationNumber(), entity).second;
					}
				}
			}

			/* Traced once, when it leaves the bounds — never silent — and after the lock is released (CP.22). */
			if ( leftTheBounds )
			{
				TraceWarning{ClassId} << "The entity '" << entity->name() << "' is entirely outside the scene boundary (" << entity->getWorldCoordinates().position() << ", boundary " << m_boundary << " m): the physics step keeps it and brings a moving body back inside.";
			}
		}
	}

	void
	Scene::onEntityContentModified (const std::shared_ptr< AbstractEntity > & entity) const noexcept
	{
		/* ⚠️ DEFERRED when the physics step raised it: the step holds m_physicsOctreeAccess, which the refiling below
		 * takes again (not recursive). A character whose capsule the step rebuilds (setCollisionModel() notifies since
		 * 2026-10-02) froze the logic thread on itself the first time a paladin died (2026-10-07). Only the stepping
		 * thread compares equal: a notification from any other thread waits for the lock as before. */
		if ( m_physicsStepThread.load(std::memory_order_relaxed) == std::this_thread::get_id() )
		{
			m_physicsDeferredContent.push_back(entity);

			return;
		}

		/* An entity made non-collidable (AbstractEntity::setCollidable(false), or components that no
		 * longer declare a mass) leaves the physics octree: the collision pass does not re-check the
		 * flag per pair, so it would keep colliding. Done HERE, on the rare content notification,
		 * and not in checkEntityLocationInPhysicsOctree(), which runs on every frame for every moving
		 * node: erase() walks the whole tree (an expanded root holds no element to test first).
		 * Only an entity with a collision model can have been inserted — or one that HAD one: a withdrawn
		 * model (setCollisionModel(nullptr), a corpse) leaves too, else it stayed filed with no shape and its
		 * character controller stood it up again. */
		if ( entity->collisionModel() != nullptr ? !entity->isCollidable() : entity->isCollisionModelWithdrawn() )
		{
			const Base::MutexLock lock{m_physicsOctreeAccess};

			this->leavePlace(*entity);

			if ( m_physicsOctree != nullptr )
			{
				m_physicsOctree->erase(entity, false);
				m_physicsOctreeOverflow.erase(entity->creationNumber());
			}
		}
		else
		{
			const Base::MutexLock lock{m_physicsOctreeAccess};

			this->changeShape(*entity);
		}

		this->checkEntityLocationInPhysicsOctree(entity);
	}

	bool
	Scene::checkRootNodeNotification (int notificationCode, const Base::Any & data) noexcept
	{
		switch ( notificationCode )
		{
			/* NOTE: A node is creating a child. The data will be a smart pointer to the parent node. */
			case Node::SubNodeCreating :
			/* NOTE: A node created a child. The data will be a smart pointer to the child node. */
			case Node::SubNodeCreated :
				return true;

				/* NOTE: A node is destroying one of its children. The data will be a smart pointer to the child node. */
			case Node::SubNodeDeleting :
			{
				const auto * const nodePayload = Base::anyValue< std::shared_ptr< Node > >(data, ClassId);

				if ( nodePayload == nullptr )
				{
					return true;
				}

				const auto & node = *nodePayload;

				/* NOTE: A node controller set up with this node lets it go. */
				for ( auto * controller : m_nodeControllers )
				{
					controller->releaseNode(node);
				}

				/* Same contract as removeStaticEntity(): membership is decided by
				 * checkEntityLocationInPhysicsOctree() and may have changed since, so erase anyway,
				 * silently — absence is legitimate (an explosion or a fire never had a collision
				 * model, and was never in the octree). */
				{
					const Base::MutexLock lock{m_physicsOctreeAccess};

					this->leavePlace(*node);

					/* A character that was frozen left no body: what rested on it kept its place until now. */
					if ( const auto * ragdoll = node->ragdoll(); ragdoll != nullptr && ragdoll->frozenBounds().has_value() )
					{
						m_leftPlaces.add({.frame = {}, .bounds = *ragdoll->frozenBounds(), .mover = nullptr});
					}

					if ( m_physicsOctree != nullptr )
					{
						m_physicsOctree->erase(node, false);
						m_physicsOctreeOverflow.erase(node->creationNumber());
					}
				}

				/* ⚠️ The frame in progress may point into its particles emitters. */
				this->keepRemovedEntity(node);
			}
				return true;

			case Node::SubNodeDeleted :
				return true;

			default:
				if constexpr ( ObserverDebugEnabled )
				{
					TraceDebug{ClassId} << "Event #" << notificationCode << " from a Node ignored.";
				}
				return false;
		}
	}

	bool
	Scene::checkEntityNotification (int notificationCode, const Base::Any & data) noexcept
	{
		switch ( notificationCode )
		{
			case AbstractEntity::ModifierCreated :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::AbstractModifier > >(data, ClassId); payload != nullptr && *payload != nullptr )
				{
					if ( !m_modifiers.try_emplace(modifierKey(**payload), *payload).second ) [[unlikely]]
					{
						TraceError{ClassId} << "The modifier '" << (*payload)->name() << "' of entity '" << (*payload)->parentEntity().name() << "' has the key of another modifier: not listed !";
					}
				}
				return true;

			case AbstractEntity::ModifierDestroyed :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::AbstractModifier > >(data, ClassId); payload != nullptr && *payload != nullptr )
				{
					/* NOTE: Only this modifier's entry: a key held by another one (the error above) stays. */
					if ( const auto entry = m_modifiers.find(modifierKey(**payload)); entry != m_modifiers.end() && entry->second.lock() == *payload )
					{
						m_modifiers.erase(entry);
					}
				}

				return true;

			case AbstractEntity::CameraCreated :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::Camera > >(data, ClassId) )
				{
					m_AVConsoleManager.addVideoDevice(*payload);
				}

				return true;

			case AbstractEntity::PrimaryCameraCreated :
			{
				const auto * const cameraPayload = Base::anyValue< std::shared_ptr< Component::Camera > >(data, ClassId);

				if ( cameraPayload == nullptr )
				{
					return true;
				}

				const auto & camera = *cameraPayload;
				m_AVConsoleManager.addVideoDevice(camera, true);
				this->setActiveCamera(camera);

				return true;
			}

			case AbstractEntity::CameraDestroyed :
			{
				const auto * const cameraPayload = Base::anyValue< std::shared_ptr< Component::Camera > >(data, ClassId);

				if ( cameraPayload == nullptr )
				{
					return true;
				}

				const auto & camera = *cameraPayload;

				/* NOTE: The weak reference would self-heal anyway (activeCamera() resolves a
				 * dead camera to nullptr); clearing eagerly just keeps the state tidy. */
				if ( this->activeCamera() == camera )
				{
					this->setActiveCamera(nullptr);
				}

				m_AVConsoleManager.removeVideoDevice(camera);

				return true;
			}

			case AbstractEntity::MicrophoneCreated :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::Microphone > >(data, ClassId) )
				{
					m_AVConsoleManager.addAudioDevice(*payload);
				}

				return true;

			case AbstractEntity::PrimaryMicrophoneCreated :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::Microphone > >(data, ClassId) )
				{
					m_AVConsoleManager.addAudioDevice(*payload, true);
				}

				return true;

			case AbstractEntity::MicrophoneDestroyed :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::Microphone > >(data, ClassId) )
				{
					m_AVConsoleManager.removeAudioDevice(*payload);
				}

				return true;

			case AbstractEntity::DirectionalLightCreated :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::DirectionalLight > >(data, ClassId) )
				{
					m_lightSet.add(*this, *payload);
				}

				return true;

			case AbstractEntity::DirectionalLightDestroyed :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::DirectionalLight > >(data, ClassId) )
				{
					m_lightSet.remove(*this, *payload);
				}

				return true;

			case AbstractEntity::PointLightCreated :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::PointLight > >(data, ClassId) )
				{
					m_lightSet.add(*this, *payload);
				}

				return true;

			case AbstractEntity::PointLightDestroyed :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::PointLight > >(data, ClassId) )
				{
					m_lightSet.remove(*this, *payload);
				}

				return true;

			case AbstractEntity::SpotLightCreated :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::SpotLight > >(data, ClassId) )
				{
					m_lightSet.add(*this, *payload);
				}

				return true;

			case AbstractEntity::SpotLightDestroyed :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::SpotLight > >(data, ClassId) )
				{
					m_lightSet.remove(*this, *payload);
				}

				return true;

			case AbstractEntity::LineLightCreated :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::LineLight > >(data, ClassId) )
				{
					m_lightSet.add(*this, *payload);
				}

				return true;

			case AbstractEntity::LineLightDestroyed :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::LineLight > >(data, ClassId) )
				{
					m_lightSet.remove(*this, *payload);
				}

				return true;

			case AbstractEntity::ParticlesEmitterCreated :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::ParticlesEmitter > >(data, ClassId) )
				{
					const Base::MutexLock lock{m_particlesEmittersAccess};

					m_particlesEmitters.emplace_back(*payload);
				}

				return true;

			case AbstractEntity::ParticlesEmitterDestroyed :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::ParticlesEmitter > >(data, ClassId) )
				{
					const Base::MutexLock lock{m_particlesEmittersAccess};

					std::erase_if(m_particlesEmitters, [&payload] (const auto & emitter) {
						const auto locked = emitter.lock();

						return locked == nullptr || locked == *payload;
					});
				}

				return true;

			case AbstractEntity::CloudVolumeCreated :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::CloudVolume > >(data, ClassId) )
				{
					m_mediumVolumeSet.add(*this, *payload);
				}

				return true;

			case AbstractEntity::CloudVolumeDestroyed :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::CloudVolume > >(data, ClassId) )
				{
					m_mediumVolumeSet.remove(*payload);
				}

				return true;

			case AbstractEntity::FlameVolumeCreated :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::FlameVolume > >(data, ClassId) )
				{
					m_mediumVolumeSet.add(*this, *payload);
				}

				return true;

			case AbstractEntity::FlameVolumeDestroyed :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::FlameVolume > >(data, ClassId) )
				{
					m_mediumVolumeSet.remove(*payload);
				}

				return true;

			case AbstractEntity::BlastVolumeCreated :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::BlastVolume > >(data, ClassId) )
				{
					m_mediumVolumeSet.add(*this, *payload);
				}

				return true;

			case AbstractEntity::BlastVolumeDestroyed :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::BlastVolume > >(data, ClassId) )
				{
					m_mediumVolumeSet.remove(*payload);
				}

				return true;

			case AbstractEntity::CelestialClockCreated :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::CelestialClock > >(data, ClassId) )
				{
					/* The last clock added is the scene's sky: one sky per scene. */
					const Base::MutexLock lock{m_celestialClockAccess};

					m_celestialClock = *payload;
				}

				return true;

			case AbstractEntity::CelestialClockDestroyed :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< Component::CelestialClock > >(data, ClassId) )
				{
					const Base::MutexLock lock{m_celestialClockAccess};

					if ( m_celestialClock.lock() == *payload )
					{
						m_celestialClock.reset();
					}
				}

				return true;

			default:
				if constexpr ( ObserverDebugEnabled )
				{
					TraceDebug{ClassId} << "Event #" << notificationCode << " from an entity component ignored.";
				}
				return false;
		}
	}

	SkyState
	Scene::skyStateForRendering (uint32_t readStateIndex) const noexcept
	{
		std::shared_ptr< Component::CelestialClock > clock;

		{
			const Base::MutexLock lock{m_celestialClockAccess};

			clock = m_celestialClock.lock();
		}

		if ( clock == nullptr )
		{
			return {};
		}

		return clock->skyStateForRendering(readStateIndex);
	}
}
