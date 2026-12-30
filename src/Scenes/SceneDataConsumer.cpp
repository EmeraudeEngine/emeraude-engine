/*
 * src/Scenes/SceneDataConsumer.cpp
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

#include "SceneDataConsumer.hpp"

/* STL inclusions. */
#include <functional>
#include <map>
#include <optional>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Animation/AnimationChannel.hpp"
#include "Animation/AnimationClip.hpp"
#include "Animations/AnimationClipResource.hpp"
#include "BlobTrait.hpp"
#include "Component/NodeAnimation.hpp"
#include "Component/PointLight.hpp" // IWYU pragma: keep (componentBuilder< Component::PointLight > needs the complete type)
#include "Component/SpotLight.hpp" // IWYU pragma: keep (componentBuilder< Component::SpotLight > needs the complete type)
#include "Component/Visual.hpp"
#include "Constraint/FollowScale.hpp"
#include "Graphics/Photometry.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/Renderable/SkeletalDataTrait.hpp"
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "InstanceCluster.hpp"
#include "Loaders/SceneData.hpp"
#include "Math/Matrix.hpp"
#include "Math/TransformUtils.hpp"
#include "Math/Vector.hpp"
#include "Node.hpp"
#include "PixelFactory/Color.hpp"
#include "Scene.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/DirectionalShadowOptions.hpp"
#include "StaticEntity.hpp"
#include "Tracer.hpp"

namespace EmEn::Scenes
{
	using namespace Base::Math;

	namespace
	{
		/**
		 * @brief Returns the name a node of the asset takes among the children of an engine node.
		 * @note ⚠️ A node name is NOT unique in glTF or FBX, and Node::createChild() refuses a name a sibling already
		 * holds: the node — in hierarchy mode its whole subtree — was skipped and the build failed, so the model
		 * viewer refused the file. Only the DUPLICATES are renamed: the first holder of a name keeps it verbatim (what
		 * resolved by name still does), the next ones get their node index, as processNodeAsStatic() does for the
		 * static entities. The test is made against the ENGINE parent, not the asset's: a flattened pivot hands its
		 * children to its own parent, where they meet names they never met in the file.
		 * @note A renamed duplicate can still meet a sibling that carries that very name ("Wheel-7" beside a second
		 * "Wheel" at index 7): createChild() refuses it and the build reports the failure, as before.
		 * @param parent A reference to the engine node which receives the child.
		 * @param name A reference to the name of the node in the asset.
		 * @param nodeIndex The index of the node in the asset: unique, it tells the duplicates apart.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		childNodeName (const Node & parent, const std::string & name, size_t nodeIndex) noexcept
		{
			if ( !parent.children().contains(name) )
			{
				return name;
			}

			return name + '-' + std::to_string(nodeIndex);
		}

		/**
		 * @brief Returns the skeleton a mesh of the asset is skinned with.
		 * @param sceneData A reference to the loaded data.
		 * @param meshIndex The index of the mesh.
		 * @return const Animations::SkeletonResource * Null for a mesh that is not skinned.
		 */
		[[nodiscard]]
		const Animations::SkeletonResource *
		skeletonOfMesh (const Scenes::Loaders::SceneData & sceneData, size_t meshIndex) noexcept
		{
			if ( meshIndex >= sceneData.meshes.size() || sceneData.meshes[meshIndex].renderable == nullptr )
			{
				return nullptr;
			}

			const Graphics::Renderable::Abstract & renderable = *sceneData.meshes[meshIndex].renderable;
			const auto * skeletalData = renderable.skeletalData();

			return skeletalData != nullptr ? skeletalData->skeletonResource().get() : nullptr;
		}

		/**
		 * @brief Returns the skeletons something of the asset is drawn with: the others move nothing.
		 * @param sceneData A reference to the loaded data.
		 * @return std::unordered_set< const Animations::SkeletonResource * >
		 */
		[[nodiscard]]
		std::unordered_set< const Animations::SkeletonResource * >
		skeletonsInUse (const Scenes::Loaders::SceneData & sceneData) noexcept
		{
			std::unordered_set< const Animations::SkeletonResource * > skeletons;

			for ( const auto & descriptor : sceneData.nodes )
			{
				if ( !descriptor.meshIndex.has_value() )
				{
					continue;
				}

				if ( const auto * skeleton = skeletonOfMesh(sceneData, descriptor.meshIndex.value()); skeleton != nullptr )
				{
					skeletons.insert(skeleton);
				}
			}

			return skeletons;
		}

		/**
		 * @brief Returns a frame, its scale included, from a transform.
		 * @param matrix A reference to the matrix.
		 * @return CartesianFrame< float >
		 */
		[[nodiscard]]
		CartesianFrame< float >
		frameOf (const Matrix< 4, float > & matrix) noexcept
		{
			const auto parts = decomposeTRS(matrix);

			return CartesianFrame< float >::fromQuaternion(parts.translation, parts.rotation, parts.scale);
		}
	}

	bool
	SceneDataConsumer::build (const Scenes::Loaders::SceneData & sceneData, Scene & scene, const std::shared_ptr< Node > & parentNode) noexcept
	{
		/* NOTE: The import is now the IDENTITY. glTF, USD and FBX are all Y-up with -Z forward, and
		 * so is the engine since Aug 2026, so nothing has to be reoriented on the way in. This used
		 * to be a 180° rotation around X converting Y-up to the old Y-down world -- and, being a
		 * rotation, it could never fix the chirality difference that made every imported asset
		 * render mirrored. That defect is gone with the convention, and so is the per-asset flag
		 * that used to cancel it. */
		const CartesianFrame< float > importFrame;

		/* ⚠️ An asset can be made ENTIRELY of instances and hold no drawable node at all — every
		 * `PI_*.usd` element of Jungle Ruins is exactly that. Returning here on an empty node
		 * table would drop its whole content while reporting success. */
		if ( sceneData.rootNodeIndices.empty() )
		{
			if ( sceneData.instanceSets.empty() )
			{
				Tracer::warning(ClassId, "SceneData has no root node and no instance set, nothing to build.");

				return true;
			}

			this->buildInstanceSets(sceneData, scene, importFrame);

			return true;
		}

		this->collectAnimatedNodeIndices(sceneData);
		this->collectJointLinks(sceneData);

		m_buildFailed = false;

		const bool useStaticEntities = parentNode == nullptr;

		if ( useStaticEntities )
		{
			/* Static mode: create StaticEntity for each mesh node with world coordinates. */
			for ( const auto nodeIndex : sceneData.rootNodeIndices )
			{
				this->processNodeAsStatic(sceneData, nodeIndex, scene, importFrame);
			}

			if ( !m_jointLinks.empty() )
			{
				/* NOTE: In the order of the file: the table is not. */
				std::string names;

				for ( size_t nodeIndex = 0; nodeIndex < sceneData.nodes.size(); ++nodeIndex )
				{
					if ( m_jointLinks.contains(nodeIndex) )
					{
						names += (names.empty() ? "'" : ", '") + sceneData.nodes[nodeIndex].name + '\'';
					}
				}

				TraceWarning{ClassId} << "The asset holds " << m_jointLinks.size() << " object(s) under the joints of a skeleton: " << names << ". A static entity does not move: they stay at the rest pose. Pass a parent node to make them follow.";
			}
		}
		else
		{
			/* NOTE: Node mode. No coordinate conversion either -- see the identity import frame
			 * above; this branch used to apply the same 180° X rotation. */

			if ( m_flattenHierarchy )
			{
				/* Flatten mode: skip all intermediate nodes, attach meshes directly. */
				bool firstMesh = true;

				for ( size_t nodeIndex = 0; nodeIndex < sceneData.nodes.size(); ++nodeIndex )
				{
					const auto & nodeDesc = sceneData.nodes[nodeIndex];

					if ( !nodeDesc.meshIndex.has_value() )
					{
						continue;
					}

					const auto meshIndex = nodeDesc.meshIndex.value();

					if ( meshIndex >= sceneData.meshes.size() || sceneData.meshes[meshIndex].renderable == nullptr )
					{
						continue;
					}

					/* What a joint holds follows it, once the skinned mesh is there. */
					if ( const auto link = m_jointLinks.find(nodeIndex); link != m_jointLinks.end() )
					{
						m_jointObjects.push_back({.nodeIndex = nodeIndex, .parent = parentNode, .between = {}, .link = link->second});

						continue;
					}

					if ( firstMesh )
					{
						this->attachMesh(sceneData, meshIndex, nodeDesc.name + "/Visual", parentNode);

						firstMesh = false;
					}
					else
					{
						const auto childName = childNodeName(*parentNode, nodeDesc.name, nodeIndex);
						auto childNode = parentNode->createChild(childName);

						/* NOTE: createChild() refuses a node beyond Node::MaxDepth, or a renamed duplicate which still
						 * meets a sibling of that name (it says why). */
						if ( childNode == nullptr )
						{
							m_buildFailed = true;

							continue;
						}

						this->attachMesh(sceneData, meshIndex, childName + "/Visual", childNode);
					}
				}

				for ( const auto & object : m_jointObjects )
				{
					if ( this->buildJointObject(sceneData, object) == nullptr )
					{
						m_buildFailed = true;
					}
				}
			}
			else
			{
				/* Default mode: build hierarchy with automatic identity flattening. */
				m_visitedNodes.assign(sceneData.nodes.size(), 0);

				this->processNodesAsNodes(sceneData, sceneData.rootNodeIndices, parentNode);

				/* Then what the joints hold, now that the skinned meshes are there. NOTE: The list grows while it is walked: an
				 * object may hold the joints of another skeleton. Each node is visited once: it ends. */
				size_t index = 0;

				while ( index < m_jointObjects.size() )
				{
					const auto object = m_jointObjects[index++];
					const auto objectNode = this->buildJointObject(sceneData, object);

					if ( objectNode == nullptr )
					{
						m_buildFailed = true;

						continue;
					}

					/* NOTE: A joint hands over its own mesh or light, never its children: they hang from it on their own. */
					if ( !sceneData.jointNodes.contains(object.nodeIndex) )
					{
						this->processNodesAsNodes(sceneData, sceneData.nodes[object.nodeIndex].childIndices, objectNode);
					}
				}
			}
		}

		if ( !useStaticEntities )
		{
			this->attachNodeAnimations(sceneData, parentNode);
		}
		else if ( !sceneData.nodeAnimationClips.empty() )
		{
			Tracer::warning(ClassId, "The asset carries node animations, which STATIC mode cannot play: a static entity bakes its world frame at build time. Pass a parent node to keep them.");
		}

		/* NOTE: Nothing of the scene is kept alive by a consumer that outlives its build. */
		m_skinnedNodes.clear();
		m_jointObjects.clear();

		this->buildInstanceSets(sceneData, scene, importFrame);

		if ( m_buildFailed )
		{
			Tracer::error(ClassId, "Some nodes of the asset could not be created (see above: a hierarchy deeper than Node::MaxDepth, or a name which still collides once renamed): the build failed.");

			return false;
		}

		return true;
	}

	size_t
	SceneDataConsumer::buildInstanceSets (const Scenes::Loaders::SceneData & sceneData, Scene & scene, const CartesianFrame< float > & rootFrame) const noexcept
	{
		if ( sceneData.instanceSets.empty() )
		{
			return 0;
		}

		auto options = m_instanceClusterOptions;

		size_t cellCount = 0;
		size_t instanceCount = 0;

		const auto & rootMatrix = rootFrame.getModelMatrix();

		for ( const auto & instanceSet : sceneData.instanceSets )
		{
			if ( instanceSet.instances.empty() || instanceSet.meshIndex >= sceneData.meshes.size() )
			{
				continue;
			}

			const auto & renderable = sceneData.meshes[instanceSet.meshIndex].renderable;

			if ( renderable == nullptr )
			{
				continue;
			}

			/* The asset's root frame multiplies every instance, exactly as it multiplies a mesh
			 * node in processNodeAsStatic(). Doing it here rather than in the loader keeps the
			 * loader's output in ONE space — the asset's — whatever the consumer then decides.
			 *
			 * The scale is read back from the column lengths before CartesianFrame normalises the
			 * direction vectors, which is where a naive copy silently loses it. */
			std::vector< CartesianFrame< float > > worldInstances;
			worldInstances.reserve(instanceSet.instances.size());

			for ( const auto & instance : instanceSet.instances )
			{
				const auto worldMatrix = rootMatrix * instance.getModelMatrix();

				const Vector< 3, float > worldScale{
					Vector< 3, float >{worldMatrix[M4x4Col0Row0], worldMatrix[M4x4Col0Row1], worldMatrix[M4x4Col0Row2]}.length(),
					Vector< 3, float >{worldMatrix[M4x4Col1Row0], worldMatrix[M4x4Col1Row1], worldMatrix[M4x4Col1Row2]}.length(),
					Vector< 3, float >{worldMatrix[M4x4Col2Row0], worldMatrix[M4x4Col2Row1], worldMatrix[M4x4Col2Row2]}.length()
				};

				worldInstances.emplace_back(worldMatrix, worldScale);
			}

			/* The mesh decides, exactly as it does for a Visual: an instanced mesh whose lighting is
			 * already baked must not be lit twice. */
			options.lightingEnabled = sceneData.meshes[instanceSet.meshIndex].lightingEnabled;

			const auto cells = buildInstanceClusters(scene, instanceSet.name, renderable, worldInstances, options);

			if ( cells == 0 )
			{
				TraceWarning{ClassId} << "Instance set '" << instanceSet.name << "' produced no cell out of " << worldInstances.size() << " instances.";

				continue;
			}

			cellCount += cells;
			instanceCount += worldInstances.size();
		}

		TraceInfo{ClassId} <<
			sceneData.instanceSets.size() << " instance sets built: " <<
			instanceCount << " instances over " << cellCount << " cells, targeting " << options.targetInstancesPerCell << " instances each, drawn to " <<
			options.drawDistance << ", shadows to " << options.shadowCastingDistance << ".";

		return cellCount;
	}

	template< typename entity_t >
	void
	SceneDataConsumer::attachLight (const Scenes::Loaders::SceneData & sceneData, const Scenes::Loaders::NodeDescriptor & nodeDescriptor, entity_t & entity) const noexcept
	{
		if ( !m_createLights || !nodeDescriptor.lightIndex.has_value() )
		{
			return;
		}

		const auto lightIndex = nodeDescriptor.lightIndex.value();

		if ( lightIndex >= sceneData.lights.size() )
		{
			return;
		}

		const auto & light = sceneData.lights[lightIndex];
		const auto componentName = nodeDescriptor.name + "/Light";

		/* ⚠️⚠️ A light without energy is NOT instantiated, and exporters do ship them: every one of
		 * the 24 `KHR_lights_punctual` lights of Intel's Sponza left 3ds Max with `intensity: 0`
		 * (the exporter never converted the photometric values), and a dome light degrades to a
		 * null point light on the way out. Built anyway, a 0 cd point light gets a culling radius
		 * of 0 — UNBOUNDED reach (see AbstractLightEmitter::DefaultRadius) — and is bound to every
		 * draw of the scene for nothing. The environment type never reaches this switch as a
		 * punctual light, so the guard costs it nothing. */
		if ( light.intensity <= 0.0F )
		{
			TraceWarning{ClassId} << "The asset light '" << nodeDescriptor.name << "' declares no intensity (0): not instantiated.";

			return;
		}

		/* The descriptor already carries the engine's own photometric units — lux for a
		 * directional light, candela for a point or a spot — so each setter takes the value
		 * as-is. Converting here would mean converting twice. */
		switch ( light.type )
		{
			case Scenes::Loaders::LightType::Directional :
				/* ⚠️ A directional light AIMS along its node's local -Z (KHR_lights_punctual and
				 * UsdLux alike), and the entity frame already carries that orientation — so the
				 * component must read the frame's FORWARD vector, not its default "from my
				 * position toward the origin": that default was 7° off on Sponza's sun and is a
				 * zero vector for a node placed at the origin. The shadow policy is the caller's
				 * (setDirectionalLightShadows()): a runtime budget, never asset data. */
				if ( const auto directionalLight = m_directionalLightShadows.build(entity, componentName, [&light] (auto & component) {
					component.useDirectionVector(true);
					/* ⚠️ KHR_lights_punctual (and UsdLux): the intensity is what the light would emit if it were
					 * WHITE, and the colour multiplies it (a grey light is dimmer — PointLightIntensityTest). The
					 * engine's colour is a unit-luminance chromaticity since 2026-09-25, so the colour's luminance
					 * is folded into the intensity here: the asset renders exactly as the Khronos viewer does. */
					component.setColor(light.color);
					component.setIlluminance(light.intensity * light.color.luminance());
				}); directionalLight == nullptr )
				{
					TraceError{ClassId} << "Unable to create the directional light '" << componentName << "' (entity full) !";
				}
				else
				{
					/* The inventory line a bench reads back: the direction the light actually took
					 * (the frame's forward, i.e. the node's -Z) and its energy. */
					const auto forward = entity.getWorldCoordinates().forwardVector();

					TraceInfo{ClassId} <<
						"Asset directional light '" << componentName << "': " << light.intensity << " lux, travelling (" <<
						forward.x() << ", " << forward.y() << ", " << forward.z() << ")" <<
						( m_directionalLightShadows.shadowMapResolution > 0 ? ", shadow-mapped." : ", no shadow map." );
				}
				break;

			case Scenes::Loaders::LightType::Point :
				entity.template componentBuilder< Component::PointLight >(componentName)
					.setup([&light] (auto & component) {
						/* The colour's luminance folded into the intensity: see the directional case. The radius
						 * below keeps deriving from the asset's white-equivalent intensity, as before. */
						component.setColor(light.color);
						component.setIntensity(light.intensity * light.color.luminance());

						/* The range is a CULLING BOUND, not a dimmer. An asset that declares
						 * none gets one DERIVED FROM ITS PHOTOMETRY — the distance at which it
						 * stops contributing — rather than the engine default. See the spot
						 * case below for why leaving the default alone is not an option. */
						if ( light.range > 0.0F )
						{
							component.setRadius(light.range);
						}
						else
						{
							component.setRadius(Graphics::Photometry::cullingRadiusFromIntensity(light.intensity));
						}
					})
					.build();
				break;

			case Scenes::Loaders::LightType::Spot :
				entity.template componentBuilder< Component::SpotLight >(componentName)
					.setup([&light] (auto & component) {
						/* The colour's luminance folded into the intensity: see the directional case. */
						component.setColor(light.color);
						component.setIntensity(light.intensity * light.color.luminance());

						/* ⚠️ setRadius() is derived from the OUTER cone angle, so the angles
						 * MUST be set first — reversing these two lines silently yields a
						 * wrong culling radius. */
						component.setConeAngles(light.innerConeAngle, light.outerConeAngle);

						/* ⚠️⚠️ AN ASSET LIGHT WITHOUT A RANGE STILL NEEDS A CULLING BOUND.
						 * `AbstractLightEmitter::DefaultRadius` is 0, and a null radius now means
						 * UNBOUNDED reach (see `SpotLight::touch()`): every such light would be
						 * bound to every draw of the scene, one light pass each. Deriving the
						 * distance at which the fixture stops contributing keeps the culling
						 * able to reject anything at all.
						 *
						 * USD declares no range on any of its light types, so this is the branch
						 * every USD fixture takes — 3751 cd gives about 61 m, against a lobby
						 * some 20 m across. */
						if ( light.range > 0.0F )
						{
							component.setRadius(light.range);
						}
						else
						{
							component.setRadius(Graphics::Photometry::cullingRadiusFromIntensity(light.intensity));
						}
					})
					.build();
				break;

			/* ⚠️ An environment dome is a WHOLE-SKY emitter carrying an image, not a punctual
			 * light: it has no position, and instantiating it here would add an uninvited emitter
			 * to a scene whose exposure was balanced without it. The caller turns it into a
			 * background and derives the ambient and the IBL from its texels — see
			 * `Scenes::Loaders::LightType::Environment` and `JungleRuins::installEnvironment()`.
			 *
			 * Listed explicitly rather than left to a `default:` so that adding a light type to
			 * the contract keeps breaking this switch at COMPILE TIME. */
			case Scenes::Loaders::LightType::Environment :
				break;
		}
	}

	void
	SceneDataConsumer::processNodeAsStatic (const Scenes::Loaders::SceneData & sceneData, size_t rootNodeIndex, Scene & scene, const CartesianFrame< float > & rootParentWorldFrame) noexcept
	{
		/* NOTE: an ITERATIVE walk (explicit stack, children pushed in reverse: the former recursion's order): the
		 * hierarchy comes from a FILE — a 200 000-node chain overflowed the stack here (triad 2026-09-30). A node
		 * reached twice (a cycle, a shared child) is skipped: SceneData comes from every loader. */
		std::vector< std::pair< size_t, CartesianFrame< float > > > pending{{rootNodeIndex, rootParentWorldFrame}};
		std::vector< uint8_t > visited(sceneData.nodes.size(), 0);

		while ( !pending.empty() )
		{
			const auto [nodeIndex, parentWorldFrame] = std::move(pending.back());
			pending.pop_back();

			if ( nodeIndex >= sceneData.nodes.size() )
			{
				continue;
			}

			if ( visited[nodeIndex] != 0 )
			{
				TraceWarning{ClassId} << "The scene node #" << nodeIndex << " is reached twice (a cycle or a shared child): skipped.";

				continue;
			}

			visited[nodeIndex] = 1;

			const auto & nodeDesc = sceneData.nodes[nodeIndex];

			/* Compute this node's world frame by accumulating transforms.
			 * NOTE: Extract scale from the combined matrix column lengths before
			 * CartesianFrame normalizes the direction vectors (which would lose scale). */
			const auto worldMatrix = parentWorldFrame.getModelMatrix() * nodeDesc.localFrame.getModelMatrix();
			const Vector< 3, float > worldScale{
				Vector< 3, float >{worldMatrix[M4x4Col0Row0], worldMatrix[M4x4Col0Row1], worldMatrix[M4x4Col0Row2]}.length(),
				Vector< 3, float >{worldMatrix[M4x4Col1Row0], worldMatrix[M4x4Col1Row1], worldMatrix[M4x4Col1Row2]}.length(),
				Vector< 3, float >{worldMatrix[M4x4Col2Row0], worldMatrix[M4x4Col2Row1], worldMatrix[M4x4Col2Row2]}.length()
			};
			const CartesianFrame< float > worldFrame{worldMatrix, worldScale};

			/* Create a StaticEntity when this node carries anything the scene must own. A light-only
			 * node has no mesh but still needs an entity to hold its emitter. */
			const bool hasMesh =
				nodeDesc.meshIndex.has_value() &&
				nodeDesc.meshIndex.value() < sceneData.meshes.size() &&
				sceneData.meshes[nodeDesc.meshIndex.value()].renderable != nullptr;
			const bool hasLight = m_createLights && nodeDesc.lightIndex.has_value();

			if ( hasMesh || hasLight )
			{
				/* ⚠️ A node name is NOT unique in glTF or FBX, and the scene's entity registry is keyed
				 * by name: a collision used to cost the whole node, silently. Only the DUPLICATES are
				 * renamed — the first holder of a name keeps it verbatim, so every entity that already
				 * resolved by name still does. Same remedy as `buildResourceKey()`, one level up. */
				auto entityName = nodeDesc.name;

				if ( scene.findStaticEntity(entityName) != nullptr )
				{
					entityName += '-' + std::to_string(nodeIndex);
				}

				auto staticEntity = scene.createStaticEntity(entityName, worldFrame);

				if ( staticEntity != nullptr )
				{
					if ( hasMesh )
					{
						const auto meshIndex = nodeDesc.meshIndex.value();

						staticEntity->componentBuilder< Component::Visual >(entityName + "/Visual")
							.build(sceneData.meshes[meshIndex].renderable, sceneData.meshes[meshIndex].lightingEnabled ? Graphics::RenderableInstance::Lighting::Lit : Graphics::RenderableInstance::Lighting::Unlit);
					}

					this->attachLight(sceneData, nodeDesc, *staticEntity);
				}
			}

			/* Children with the accumulated world transform. */
			for ( const auto & child : std::views::reverse(nodeDesc.childIndices) )
			{
				pending.emplace_back(child, worldFrame);
			}
		}
	}

	bool
	SceneDataConsumer::hasContent (const Scenes::Loaders::SceneData & sceneData, size_t nodeIndex) const noexcept
	{
		const auto & descriptor = sceneData.nodes[nodeIndex];

		return
			descriptor.meshIndex.has_value() ||
			(m_createLights && descriptor.lightIndex.has_value()) ||
			(m_animatedNodeIndices.contains(nodeIndex) && !sceneData.jointNodes.contains(nodeIndex));
	}

	void
	SceneDataConsumer::collectJointLinks (const Scenes::Loaders::SceneData & sceneData) noexcept
	{
		m_jointLinks.clear();
		m_skinnedNodes.clear();
		m_jointObjects.clear();

		if ( sceneData.jointNodes.empty() )
		{
			return;
		}

		const auto usedSkeletons = skeletonsInUse(sceneData);

		std::vector< JointStep > pending;
		pending.reserve(sceneData.rootNodeIndices.size());

		std::vector< uint8_t > visited(sceneData.nodes.size(), 0);

		for ( const auto rootNodeIndex : sceneData.rootNodeIndices )
		{
			pending.push_back({.nodeIndex = rootNodeIndex, .link = std::nullopt, .object = std::nullopt});
		}

		while ( !pending.empty() )
		{
			auto step = pending.back();
			pending.pop_back();

			if ( step.nodeIndex >= sceneData.nodes.size() || visited[step.nodeIndex] != 0 )
			{
				continue;
			}

			visited[step.nodeIndex] = 1;

			const auto & childIndices = sceneData.nodes[step.nodeIndex].childIndices;

			this->linkToJoint(sceneData, usedSkeletons, step);

			for ( const auto childIndex : childIndices )
			{
				step.nodeIndex = childIndex;

				pending.push_back(step);
			}
		}
	}

	void
	SceneDataConsumer::linkToJoint (const Scenes::Loaders::SceneData & sceneData, const std::unordered_set< const Animations::SkeletonResource * > & usedSkeletons, JointStep & step) noexcept
	{
		const auto & descriptor = sceneData.nodes[step.nodeIndex];
		/* NOTE: A skinned mesh is placed by its own skeleton, wherever the file puts it: it is no object, what it carries is. */
		const bool isSkinned = descriptor.meshIndex.has_value() && skeletonOfMesh(sceneData, descriptor.meshIndex.value()) != nullptr;
		const bool isHeld = !isSkinned && this->hasContent(sceneData, step.nodeIndex);

		if ( const auto joint = sceneData.jointNodes.find(step.nodeIndex); joint != sceneData.jointNodes.end() )
		{
			const auto skeletonIndex = joint->second.skeletonIndex;

			step.link.reset();
			step.object.reset();

			if ( skeletonIndex < sceneData.skeletons.size() && usedSkeletons.contains(sceneData.skeletons[skeletonIndex].get()) )
			{
				const JointLink link{.joint = joint->second, .between = {}};

				step.link = link;

				if ( isHeld )
				{
					m_jointLinks.emplace(step.nodeIndex, link);
				}
			}

			return;
		}

		if ( !step.link.has_value() )
		{
			return;
		}

		/* NOTE: Flattened, every mesh is an object of its own. */
		if ( !isSkinned && (m_flattenHierarchy || !step.object.has_value()) )
		{
			step.object = JointStep::Object{.nodeIndex = step.nodeIndex, .link = step.link.value()};
		}

		/* Something is there: the object it is a part of is worth a node. */
		if ( isHeld && step.object.has_value() )
		{
			m_jointLinks.emplace(step.object->nodeIndex, step.object->link);
		}

		step.link->between *= descriptor.localFrame.getModelMatrix();
	}

	void
	SceneDataConsumer::attachMesh (const Scenes::Loaders::SceneData & sceneData, size_t meshIndex, const std::string & componentName, const std::shared_ptr< Node > & node) noexcept
	{
		if ( meshIndex >= sceneData.meshes.size() || sceneData.meshes[meshIndex].renderable == nullptr )
		{
			return;
		}

		node->componentBuilder< Component::Visual >(componentName)
			.build(sceneData.meshes[meshIndex].renderable, sceneData.meshes[meshIndex].lightingEnabled ? Graphics::RenderableInstance::Lighting::Lit : Graphics::RenderableInstance::Lighting::Unlit);

		if ( const auto * skeleton = skeletonOfMesh(sceneData, meshIndex); skeleton != nullptr )
		{
			m_skinnedNodes.try_emplace(skeleton, node);
		}
	}

	std::shared_ptr< Node >
	SceneDataConsumer::buildJointObject (const Scenes::Loaders::SceneData & sceneData, const JointObject & object) noexcept
	{
		const auto & descriptor = sceneData.nodes[object.nodeIndex];
		const auto & link = object.link;
		const auto skinnedNode = m_skinnedNodes.find(sceneData.skeletons[link.joint.skeletonIndex].get());
		const bool isFollowing = skinnedNode != m_skinnedNodes.end();
		const auto & parent = isFollowing ? skinnedNode->second : object.parent;

		/* A clip that moves the object writes its frame in its parent: a node of its own follows the joint then. */
		const bool isJoint = sceneData.jointNodes.contains(object.nodeIndex);
		const bool isAnimated = !isJoint && m_animatedNodeIndices.contains(object.nodeIndex);
		const auto ownFrame = isAnimated ? Matrix< 4, float >{} : descriptor.localFrame.getModelMatrix();

		const auto follower = parent->createChild(
			childNodeName(*parent, isAnimated ? descriptor.name + "-Joint" : descriptor.name, object.nodeIndex),
			frameOf(object.between * ownFrame)
		);

		if ( follower == nullptr )
		{
			return nullptr;
		}

		if ( !isFollowing )
		{
			TraceWarning{ClassId} << "The object '" << descriptor.name << "' is under a joint, but the mesh of that skeleton was not built: it stays at the rest pose.";
		}
		else if ( !follower->attachToJoint(parent, link.joint.jointIndex, frameOf(isJoint ? link.between : link.between * ownFrame), Constraint::FollowScale::Target) )
		{
			return nullptr;
		}

		auto node = isAnimated ? follower->createChild(childNodeName(*follower, descriptor.name, object.nodeIndex), descriptor.localFrame) : follower;

		if ( node == nullptr )
		{
			return nullptr;
		}

		if ( isAnimated )
		{
			m_animatedNodes[object.nodeIndex] = node;
		}

		if ( descriptor.meshIndex.has_value() )
		{
			this->attachMesh(sceneData, descriptor.meshIndex.value(), node->name() + "/Visual", node);
		}

		this->attachLight(sceneData, descriptor, *node);

		return node;
	}

	void
	SceneDataConsumer::processNodesAsNodes (const Scenes::Loaders::SceneData & sceneData, const std::vector< size_t > & rootNodeIndices, const std::shared_ptr< Node > & rootEngineParent) noexcept
	{
		/* NOTE: an ITERATIVE walk, as processNodeAsStatic() (triad 2026-09-30). */
		std::vector< NodeStep > pending;
		pending.reserve(rootNodeIndices.size());

		for ( const auto nodeIndex : std::views::reverse(rootNodeIndices) )
		{
			pending.push_back({.nodeIndex = nodeIndex, .parent = rootEngineParent, .jointsAbove = {}, .isUnderJoint = false});
		}

		while ( !pending.empty() )
		{
			const auto step = std::move(pending.back());
			pending.pop_back();

			if ( !this->visitNode(sceneData, step.nodeIndex) )
			{
				continue;
			}

			const auto & nodeDesc = sceneData.nodes[step.nodeIndex];
			const bool isJoint = sceneData.jointNodes.contains(step.nodeIndex);
			const auto link = m_jointLinks.find(step.nodeIndex);
			const bool isJointObject = link != m_jointLinks.end();

			/* What a joint holds is a node that follows it, built once the skinned mesh is. */
			if ( isJointObject )
			{
				m_jointObjects.push_back({.nodeIndex = step.nodeIndex, .parent = step.parent, .between = step.jointsAbove, .link = link->second});

				/* NOTE: The children of an object go with it; those of a joint hang from the joint. */
				if ( !isJoint )
				{
					continue;
				}
			}

			NodeStep childStep;

			/* A joint is never built: the skeleton moves it. Neither is what is empty under it. */
			if ( (isJoint || step.isUnderJoint) && (isJointObject || !this->hasContent(sceneData, step.nodeIndex)) )
			{
				childStep.parent = step.parent;
				childStep.jointsAbove = step.jointsAbove * nodeDesc.localFrame.getModelMatrix();
				childStep.isUnderJoint = true;
			}
			else
			{
				childStep.parent = this->buildNode(sceneData, step);

				/* NOTE: refused (deeper than Node::MaxDepth — a hostile file —, or a renamed duplicate which still
				 * meets a sibling of that name): the subtree is skipped and the build reports a failure; it used to
				 * dereference the null node. */
				if ( childStep.parent == nullptr )
				{
					m_buildFailed = true;

					continue;
				}
			}

			for ( const auto & child : std::views::reverse(nodeDesc.childIndices) )
			{
				childStep.nodeIndex = child;

				pending.push_back(childStep);
			}
		}
	}

	bool
	SceneDataConsumer::visitNode (const Scenes::Loaders::SceneData & sceneData, size_t nodeIndex) noexcept
	{
		if ( nodeIndex >= sceneData.nodes.size() )
		{
			return false;
		}

		if ( m_visitedNodes[nodeIndex] != 0 )
		{
			TraceWarning{ClassId} << "The scene node #" << nodeIndex << " is reached twice (a cycle or a shared child): skipped.";

			return false;
		}

		m_visitedNodes[nodeIndex] = 1;

		return true;
	}

	std::shared_ptr< Node >
	SceneDataConsumer::buildNode (const Scenes::Loaders::SceneData & sceneData, const NodeStep & step) noexcept
	{
		const auto & nodeDesc = sceneData.nodes[step.nodeIndex];
		/* NOTE: Under a joint and built here: a skinned mesh, which its own skeleton places, or the object of a skeleton nothing
		 * is drawn with. Both at the rest pose. */
		const auto frame = step.isUnderJoint ? frameOf(step.jointsAbove * nodeDesc.localFrame.getModelMatrix()) : nodeDesc.localFrame;
		const bool hasTransform = (frame.getModelMatrix() != CartesianFrame< float >{}.getModelMatrix());
		const bool hasMesh = nodeDesc.meshIndex.has_value();
		/* A light-only node must survive flattening: dropping it would drop the emitter with it. */
		const bool hasLight = m_createLights && nodeDesc.lightIndex.has_value();
		/* ⚠️ Same reasoning for an ANIMATED node, and it is the easier one to miss: a pivot that a
		 * clip rotates typically carries no mesh and an identity rest transform — precisely what
		 * the flattening rule discards. Flattened, the clip would drive the PARENT and swing the
		 * whole asset instead of the part. */
		const bool isAnimated = m_animatedNodeIndices.contains(step.nodeIndex);

		/* Flatten the hierarchy when possible: at the identity, a node that holds nothing gives its children to its parent, and
		 * the first mesh is drawn by the parent itself. NOTE: No light and no clip there, by the conditions. */
		if ( !hasTransform && !hasLight && !isAnimated )
		{
			if ( !hasMesh )
			{
				return step.parent;
			}

			if ( !step.parent->hasComponent() )
			{
				this->attachMesh(sceneData, nodeDesc.meshIndex.value(), nodeDesc.name + "/Visual", step.parent);

				return step.parent;
			}
		}

		/* Additional mesh or structural node with transform: create a child. */
		const auto childName = childNodeName(*step.parent, nodeDesc.name, step.nodeIndex);

		auto node = step.parent->createChild(childName, frame);

		if ( node == nullptr )
		{
			return nullptr;
		}

		if ( hasMesh )
		{
			this->attachMesh(sceneData, nodeDesc.meshIndex.value(), childName + "/Visual", node);
		}

		this->attachLight(sceneData, nodeDesc, *node);

		if ( isAnimated )
		{
			m_animatedNodes[step.nodeIndex] = node;
		}

		return node;
	}

	void
	SceneDataConsumer::collectAnimatedNodeIndices (const Scenes::Loaders::SceneData & sceneData) noexcept
	{
		m_animatedNodeIndices.clear();
		m_animatedNodes.clear();

		for ( const auto & clipResource : sceneData.nodeAnimationClips )
		{
			if ( clipResource == nullptr )
			{
				continue;
			}

			const auto & clip = clipResource->clip();

			for ( size_t index = 0; index < clip.channelCount(); ++index )
			{
				const auto targetIndex = clip.channel(index).targetIndex;

				if ( targetIndex >= 0 && static_cast< size_t >(targetIndex) < sceneData.nodes.size() )
				{
					m_animatedNodeIndices.insert(static_cast< size_t >(targetIndex));
				}
			}
		}
	}

	void
	SceneDataConsumer::attachNodeAnimations (const Scenes::Loaders::SceneData & sceneData, const std::shared_ptr< Node > & parentNode) noexcept
	{
		if ( sceneData.nodeAnimationClips.empty() || parentNode == nullptr )
		{
			return;
		}

		if ( m_animatedNodes.empty() )
		{
			Tracer::warning(ClassId, "The asset declares node animations but not one of their target nodes was built: nothing to drive.");

			return;
		}

		/* ⚠️ ONE component for the whole hierarchy, on its root: a clip addresses many nodes at
		 * once, so a per-node component could never play one. Bound by weak reference, so a
		 * destroyed child simply stops being driven. */
		const auto component = parentNode->componentBuilder< Component::NodeAnimation >(parentNode->name() + "/NodeAnimation").build();

		if ( component == nullptr )
		{
			Tracer::error(ClassId, "Unable to create the node animation component !");

			return;
		}

		for ( const auto & [nodeIndex, node] : m_animatedNodes )
		{
			component->bindTarget(static_cast< int32_t >(nodeIndex), node);
		}

		for ( const auto & clip : sceneData.nodeAnimationClips )
		{
			component->addClip(clip);
		}

		TraceInfo{ClassId} << sceneData.nodeAnimationClips.size() << " node animation clip(s) attached, driving "
			<< m_animatedNodes.size() << " node(s).";
	}
}
