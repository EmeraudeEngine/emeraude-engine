/*
 * src/Scenes/SceneDataConsumer.hpp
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
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

/* Local inclusions for usages. */
#include "Math/CartesianFrame.hpp"
#include "DirectionalShadowOptions.hpp"
#include "InstanceCluster.hpp"
#include "Loaders/SceneData.hpp"
#include "Math/Matrix.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Animations
	{
		class SkeletonResource;
	}

	namespace Scenes
	{
		class Node;
		class Scene;
	}
}

namespace EmEn::Scenes
{
	/**
	 * @brief Consumes an SceneData to build Scene node hierarchies or static entities.
	 * @note This is the Scene-level counterpart of Scenes::Loaders::Interface.
	 * It takes format-agnostic SceneData and creates engine Scene objects.
	 */
	class EMEN_API SceneDataConsumer final
	{
		public:

			static constexpr auto ClassId{"SceneDataConsumer"};

			/**
			 * @brief Enables or disables hierarchy flattening.
			 * @note When enabled, all mesh visuals are attached directly to the
			 * caller's node, skipping all intermediate structural nodes.
			 * @param flatten True to flatten, false to preserve hierarchy (default).
			 */
			void
			setFlattenHierarchy (bool flatten) noexcept
			{
				m_flattenHierarchy = flatten;
			}

			/**
			 * @brief Enables or disables the creation of the lights declared by the asset.
			 * @note Disabled by default, and deliberately so (owner decision, 2026-08-08): a
			 * demo that lights its own scene must not have an asset's lights appear behind its
			 * back — a photometric calibration is a whole, and adding uninvited emitters to it
			 * silently changes the exposure the scene was balanced for. Turn it on when the
			 * asset IS the lighting authority.
			 * @warning Ask the loader's capabilities() before relying on this: an empty light
			 * table means "the loader does not read lights" just as much as it means "this asset
			 * declares none".
			 * @param create True to instantiate the asset's lights, false to ignore them (default).
			 */
			void
			setCreateLights (bool create) noexcept
			{
				m_createLights = create;
			}

			/**
			 * @brief Sets the shadow-mapping policy of the directional lights an asset declares.
			 * @note A shadow map is a RUNTIME BUDGET decision the asset cannot make (no format
			 * carries one), so the caller declares it — the same struct Scene::applyBackgroundLighting()
			 * takes for the celestial bodies of a sky. Default: no shadow mapping. Point and spot
			 * lights are not concerned. Meaningless while setCreateLights() is false.
			 * @param options The shadow policy applied to every directional light built.
			 */
			void
			setDirectionalLightShadows (const DirectionalShadowOptions & options) noexcept
			{
				m_directionalLightShadows = options;
			}

			/**
			 * @brief Sets how many instances a spatial cell should hold, on average.
			 * @note An instance set is never built as one entity: it is split into spatial cells
			 * so the scene can cull them like any other entity. The cells' edge length
			 * is DERIVED from this count and the set's own extent — see
			 * Scenes::InstanceClusterOptions for why a length would be the wrong knob.
			 * @param count The target population of a cell. Ignored when zero.
			 */
			void
			setInstanceTargetPerCell (size_t count) noexcept
			{
				if ( count > 0 )
				{
					m_instanceClusterOptions.targetInstancesPerCell = count;
				}
			}

			/**
			 * @brief Sets how the instance sets become cells: count per cell, draw and shadow distances, shadow LOD bias.
			 * @note The CALLER's policy (owner, 2026-10-04): a loader does not know what is vegetation. The defaults of
			 * InstanceClusterOptions are finite on purpose. `lightingEnabled` is ignored: each mesh decides it.
			 * @param options The options.
			 */
			void
			setInstanceClusterOptions (const InstanceClusterOptions & options) noexcept
			{
				m_instanceClusterOptions = options;

				if ( m_instanceClusterOptions.targetInstancesPerCell == 0 )
				{
					m_instanceClusterOptions.targetInstancesPerCell = InstanceClusterOptions{}.targetInstancesPerCell;
				}
			}

			/**
			 * @brief Builds Scene objects from an SceneData.
			 * @param sceneData The loaded asset data (resources + node descriptors).
			 * @param scene Reference to the scene.
			 * @param parentNode If nullptr, mesh nodes become StaticEntity (world coordinates).
			 *				   Otherwise, the hierarchy is built under the given node.
			 * @note What the asset holds under a joint of a skeleton (a sword under the hand) is a node that follows the joint, under
			 * the node that draws the skinned mesh: the application finds it there by its name, and may let it go
			 * (Node::detachFromJoint()). An empty node there is not built, unless something is under it. A static entity never
			 * moves: those objects then stay at the rest pose, and a warning names them.
			 * @return bool
			 */
			[[nodiscard]]
			bool build (const Scenes::Loaders::SceneData & sceneData, Scene & scene, const std::shared_ptr< Node > & parentNode = nullptr) noexcept;

		private:

			void processNodeAsStatic (const Scenes::Loaders::SceneData & sceneData, size_t rootNodeIndex, Scene & scene, const Base::Math::CartesianFrame< float > & rootParentWorldFrame) noexcept;

			/**
			 * @brief Where a node of the asset hangs from a joint.
			 */
			struct JointLink final
			{
				/** @brief The joint: the nearest one above the node, the node itself when it is one. */
				Scenes::Loaders::SkeletonJoint joint;
				/** @brief The nodes of the asset between the joint and this one, at rest: neither of the two is in it. */
				Base::Math::Matrix< 4, float > between;
			};

			/**
			 * @brief A step of the walk that builds nodes: a node of the asset, and where it goes.
			 */
			struct NodeStep final
			{
				size_t nodeIndex{0};
				/** @brief The engine node it goes under. */
				std::shared_ptr< Node > parent;
				/** @brief The joints between that parent and the node, at rest: they are not built. */
				Base::Math::Matrix< 4, float > jointsAbove;
				bool isUnderJoint{false};
			};

			/**
			 * @brief Builds a node of the asset and everything under it, as nodes of the scene.
			 * @note The joints are not built: the skeleton moves them. What they hold is set aside in m_jointObjects.
			 * @param sceneData The loaded asset data.
			 * @param rootNodeIndices The nodes to start from.
			 * @param rootEngineParent The engine node they go under.
			 */
			void processNodesAsNodes (const Scenes::Loaders::SceneData & sceneData, const std::vector< size_t > & rootNodeIndices, const std::shared_ptr< Node > & rootEngineParent) noexcept;

			/**
			 * @brief Returns whether a node of the asset exists and was not built yet, and remembers it.
			 * @param sceneData The loaded asset data.
			 * @param nodeIndex The index of the node.
			 * @return bool
			 */
			[[nodiscard]]
			bool visitNode (const Scenes::Loaders::SceneData & sceneData, size_t nodeIndex) noexcept;

			/**
			 * @brief Builds one node of the asset, or gives it to its parent when a node of its own would be useless.
			 * @param sceneData The loaded asset data.
			 * @param step The node, and where it goes.
			 * @return std::shared_ptr< Node > The node its children go under, null when it could not be created.
			 */
			[[nodiscard]]
			std::shared_ptr< Node > buildNode (const Scenes::Loaders::SceneData & sceneData, const NodeStep & step) noexcept;

			/**
			 * @brief An object of the asset met under a joint, built once the skinned mesh is.
			 */
			struct JointObject final
			{
				size_t nodeIndex{0};
				/** @brief Where it is built when the skinned mesh is missing. */
				std::shared_ptr< Node > parent;
				/** @brief The joints between that parent and the object, at rest: the object is not in it. */
				Base::Math::Matrix< 4, float > between;
				/** @brief The joint it follows. */
				JointLink link;
			};

			/**
			 * @brief A step of the walk that finds what the joints hold.
			 */
			struct JointStep final
			{
				/**
				 * @brief The top node of an object, and the joint above it.
				 */
				struct Object final
				{
					size_t nodeIndex{0};
					JointLink link;
				};

				size_t nodeIndex{0};
				/** @brief The joint above the node. */
				std::optional< JointLink > link;
				/** @brief The object the node is a part of: it follows the joint, its parts follow it. */
				std::optional< Object > object;
			};

			/**
			 * @brief Finds what the asset holds under the joints of a skeleton that a mesh of the asset uses.
			 * @note Nothing to do, and nothing done, for an asset without joints.
			 * @param sceneData The loaded asset data.
			 */
			void collectJointLinks (const Scenes::Loaders::SceneData & sceneData) noexcept;

			/**
			 * @brief Finds what one node of the asset hangs from, and turns the step into the one of its children.
			 * @param sceneData The loaded asset data.
			 * @param usedSkeletons The skeletons something is drawn with: the others move nothing.
			 * @param step The node, and what is above it.
			 */
			void linkToJoint (const Scenes::Loaders::SceneData & sceneData, const std::unordered_set< const Animations::SkeletonResource * > & usedSkeletons, JointStep & step) noexcept;

			/**
			 * @brief Returns whether the scene must own something of this node itself: a mesh, a light, a pivot a clip moves.
			 * @note The motion of a joint belongs to its skeleton: a joint alone is nothing to own.
			 * @param sceneData The loaded asset data.
			 * @param nodeIndex The index of the node.
			 * @return bool
			 */
			[[nodiscard]]
			bool hasContent (const Scenes::Loaders::SceneData & sceneData, size_t nodeIndex) const noexcept;

			/**
			 * @brief Draws the mesh of a node descriptor on an engine node, and remembers the node of each skeleton.
			 * @param sceneData The loaded asset data.
			 * @param meshIndex The index of the mesh. One without a renderable is ignored.
			 * @param componentName The name of the visual.
			 * @param node The engine node.
			 */
			void attachMesh (const Scenes::Loaders::SceneData & sceneData, size_t meshIndex, const std::string & componentName, const std::shared_ptr< Node > & node) noexcept;

			/**
			 * @brief Builds an object the asset holds under a joint: a node that follows the joint (Node::attachToJoint()).
			 * @param sceneData The loaded asset data.
			 * @param object The object.
			 * @return std::shared_ptr< Node > The node its children go under, null when it could not be created.
			 */
			[[nodiscard]]
			std::shared_ptr< Node > buildJointObject (const Scenes::Loaders::SceneData & sceneData, const JointObject & object) noexcept;

			/**
			 * @brief Attaches the light referenced by a node descriptor to an engine entity.
			 * @note No-op when light creation is disabled or the descriptor carries no light.
			 * @tparam entity_t The entity type owning the component (Node or StaticEntity).
			 * @param sceneData The loaded asset data.
			 * @param nodeDescriptor The descriptor possibly referencing a light.
			 * @param entity A reference to the entity that will own the light component.
			 */
			template< typename entity_t >
			void attachLight (const Scenes::Loaders::SceneData & sceneData, const Scenes::Loaders::NodeDescriptor & nodeDescriptor, entity_t & entity) const noexcept;

			/**
			 * @brief Turns every instance set of an asset into spatial cells of scene entities.
			 * @note The root frame is applied to each instance exactly as it is to a mesh node,
			 * so instances and geometry always land in the same space.
			 * @param sceneData The loaded asset data.
			 * @param scene A reference to the scene receiving the cells.
			 * @param rootFrame The frame applied to the whole asset.
			 * @return size_t The number of cells created, all sets together.
			 */
			size_t buildInstanceSets (const Scenes::Loaders::SceneData & sceneData, Scene & scene, const Base::Math::CartesianFrame< float > & rootFrame) const noexcept;

			/**
			 * @brief Installs the node-animation component on the hierarchy root.
			 * @note ⚠️ Node mode ONLY: a static entity bakes its world frame at build time and has
			 * no local frame left to animate. The component is placed on the ROOT because one clip
			 * drives many nodes — see Component::NodeAnimation.
			 * @param sceneData A reference to the loaded data.
			 * @param parentNode A reference to the hierarchy root.
			 */
			void attachNodeAnimations (const Scenes::Loaders::SceneData & sceneData, const std::shared_ptr< Node > & parentNode) noexcept;

			/**
			 * @brief Collects every node index the node-animation clips address.
			 * @param sceneData A reference to the loaded data.
			 */
			void collectAnimatedNodeIndices (const Scenes::Loaders::SceneData & sceneData) noexcept;

			/**
			 * @brief The node indices a node clip drives, and the engine nodes they became.
			 * @note ⚠️ An animated node must NEVER be flattened away: the flattening rule drops a
			 * node that carries no mesh and an identity transform, which is exactly the shape of a
			 * pivot waiting to be rotated — the clip would then drive its PARENT and swing the
			 * whole asset instead of the part.
			 */
			std::unordered_set< size_t > m_animatedNodeIndices;
			std::unordered_map< size_t, std::shared_ptr< Node > > m_animatedNodes;

			/** @brief The nodes under a joint that hold something, and the joints that hold something themselves. */
			std::unordered_map< size_t, JointLink > m_jointLinks;
			/** @brief The engine node that draws a mesh of each skeleton, the first one built. */
			std::unordered_map< const Animations::SkeletonResource *, std::shared_ptr< Node > > m_skinnedNodes;
			std::vector< JointObject > m_jointObjects;
			/** @brief The nodes the current build() went through: none is built twice. */
			std::vector< uint8_t > m_visitedNodes;

			DirectionalShadowOptions m_directionalLightShadows;
			InstanceClusterOptions m_instanceClusterOptions;
			bool m_flattenHierarchy{false};
			bool m_createLights{false};
			/** @brief Set when a node could not be created during the current build(). */
			bool m_buildFailed{false};
	};
}
