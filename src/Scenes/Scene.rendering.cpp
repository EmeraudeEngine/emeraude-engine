/*
 * src/Scenes/Scene.rendering.cpp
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
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <ratio>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "AnyValue.hpp"
#include "BlobTrait.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/Frustum.hpp"
#include "Graphics/Geometry/Types.hpp"
#include "Graphics/Material/ShaderReloader.hpp"
#include "Graphics/MDI/BatchBuilder.hpp"
#include "Graphics/PerceptualQualityFactor.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/Renderable/AbstractBackground.hpp"
#include "Graphics/Renderable/Types.hpp"
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/RenderTarget/ImposterBake.hpp"
#include "Graphics/RenderTarget/ShadowMap.hpp"
#include "Graphics/RenderTarget/Texture.hpp"
#include "Graphics/TextureResource/TextureCubemap.hpp"
#include "Graphics/Types.hpp"
#include "Graphics/ViewMatrices2DUBO.hpp"
#include "Graphics/ViewMatrices3DUBO.hpp"
#include "Graphics/ViewMatricesCascadedUBO.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Plane.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Space3D/Collisions/SphereCuboid.hpp"
#include "Math/Space3D/Point.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "Math/Vector.hpp"
#include "Mutex.hpp"
#include "NodeCrawler.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/AVConsole/AbstractVirtualDevice.hpp"
#include "Scenes/AVConsole/Manager.hpp"
#include "Scenes/BindlessTextureSet.hpp"
#include "Scenes/Component/Abstract.hpp"
#include "Scenes/Component/DirectionalLight.hpp"
#include "Scenes/Component/LineLight.hpp"
#include "Scenes/Component/ParticlesEmitter.hpp"
#include "Scenes/Component/PointLight.hpp"
#include "Scenes/Component/SpotLight.hpp"
#include "Scenes/Component/Visual.hpp"
#include "Scenes/GroundLevelInterface.hpp"
#include "Scenes/LightSet.hpp"
#include "Scenes/Node.hpp"
#include "Scenes/RenderBatch.hpp"
#include "Scenes/SceneInstanceTransforms.hpp"
#include "Scenes/SceneMetaData.hpp"
#include "Scenes/StaticDrawTable.hpp"
#include "Scenes/StaticEntity.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/Framebuffer.hpp"
#include "Vulkan/RenderPass.hpp"

/* Forward declarations. */
namespace EmEn::Base
{
	class Any;
}

namespace EmEn::Graphics
{
}

namespace EmEn::Scenes::Component
{
	class AbstractLightEmitter;
}

namespace EmEn::Vulkan
{
	class CommandBuffer;
	class DescriptorSet;
}

namespace EmEn::Scenes
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Graphics;

	namespace
	{
		/** @brief The size (radius / distance) from which an object is the foreground: the eye keeps it through a motion and
		 * catches its model changing when the camera stops, so a motion changes nothing for it (owner, 2026-12-25). */
		constexpr auto ForegroundScreenSize{0.28F};

		/**
		 * @brief Returns the distance from a point to the nearest point of what an entity draws.
		 * @param extent The entity's published extent.
		 * @param position The point.
		 * @param fallback The answer for an extent without a box.
		 * @return float 0 inside the box.
		 */
		[[nodiscard]]
		float
		nearestDistance (const AbstractEntity::PublishedRenderExtent & extent, const Vector< 3, float > & position, float fallback) noexcept
		{
			if ( !extent.box.isValid() )
			{
				return fallback;
			}

			const auto & minimum = extent.box.minimum();
			const auto & maximum = extent.box.maximum();
			const auto outside = [&] (size_t axis) noexcept {
				return std::max({minimum[axis] - position[axis], position[axis] - maximum[axis], 0.0F});
			};

			return std::hypot(outside(X), outside(Y), outside(Z));
		}

		/**
		 * @brief Returns the distance the level of detail of an instance is chosen for.
		 * @param renderableInstance The instance.
		 * @param extent The published extent of its entity.
		 * @param position The viewer.
		 * @param distance The distance from the viewer to the entity.
		 * @return float For an instanced set (a cell of a forest), that of its nearest object, never of the middle of the set.
		 */
		[[nodiscard]]
		float
		LODDistance (const RenderableInstance::Abstract & renderableInstance, const AbstractEntity::PublishedRenderExtent & extent, const Vector< 3, float > & position, float distance) noexcept
		{
			return renderableInstance.useModelVertexBufferObject() ? nearestDistance(extent, position, distance) : distance;
		}

		/**
		 * @brief The WORLD radius of a renderable instance, what the level-of-detail selection weighs: the
		 * renderable's bounding radius, times the mesh's uniform scale the instance draws
		 * (RenderableInstance::Abstract::applyLocalTransformation(), not for a sprite), times the largest
		 * component of the world frame's scale.
		 * @note Until 2026-09-28 the frame's scale was ignored here, which is why callers used to set the SAME
		 * scale on the renderable AND on the entity: the renderable one fed this radius, the frame one the
		 * drawing. Now that the instance DRAWS the renderable's scale, that doubled it.
		 * @param renderable A reference to the renderable.
		 * @param worldCoordinates The world frame of the instance, or nullptr at the origin.
		 * @return float
		 */
		[[nodiscard]]
		float
		worldRadius (const Renderable::Abstract & renderable, const CartesianFrame< float > * worldCoordinates) noexcept
		{
			auto radius = renderable.boundingSphere().radius();

			if ( !renderable.isSprite() )
			{
				radius *= renderable.uniformScale();
			}

			if ( worldCoordinates != nullptr )
			{
				const auto & scaling = worldCoordinates->scalingFactor();

				radius *= std::max({std::abs(scaling[X]), std::abs(scaling[Y]), std::abs(scaling[Z])});
			}

			return radius;
		}

		/**
		 * @brief Returns whether a volume (a view frustum, a shadow caster volume) sees an entity, for a frame.
		 * @note RENDER thread. The test reads what the entity PUBLISHED for the frame's render state — its world extent
		 * (AbstractEntity::publishedRenderExtent()), else the position of its published coordinates —, never its logic
		 * state: the logic thread moves the entity while the frame's lists are built (scenes doc 12).
		 * @param volume The frustum to test.
		 * @param kind What the box is.
		 * @param box The world box of the entity.
		 * @param position Its world position.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isSeenBy (const Frustum & volume, AbstractEntity::RenderExtentKind kind, const Space3D::AACuboid< float > & box, const Vector< 3, float > & position) noexcept
		{
			switch ( kind )
			{
				/* Nothing to draw in this render state (the callers leave such an entity before this test). */
				case AbstractEntity::RenderExtentKind::None :
					return false;

				case AbstractEntity::RenderExtentKind::Point :
					return volume.isSeeing(position);

				case AbstractEntity::RenderExtentKind::RenderBox :
				case AbstractEntity::RenderExtentKind::CollisionBox :
					return volume.isSeeing(box);
			}

			return false;
		}

		/**
		 * @brief Returns whether a box holds a point closer than a distance.
		 * @note Unlike Space3D::isColliding(), a flat box answers too: a block of flat neighbours (StaticDrawTable) has one.
		 * @param box The box.
		 * @param centre The point the distance is measured from.
		 * @param reach The distance.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isWithinReach (const Space3D::AACuboid< float > & box, const Vector< 3, float > & centre, float reach) noexcept
		{
			const auto & minimum = box.minimum();
			const auto & maximum = box.maximum();
			const auto outside = [&] (size_t axis) noexcept {
				return std::max({minimum[axis] - centre[axis], centre[axis] - maximum[axis], 0.0F});
			};

			return Vector< 3, float >{outside(X), outside(Y), outside(Z)}.lengthSquared() <= reach * reach;
		}

		/** @brief What a render list does of an instance. */
		enum class Interest : uint8_t
		{
			None, ///< Never of this list.
			Prepare, ///< Not drawn at this distance: its programs are only made ready, for when it will be.
			Draw
		};

		/**
		 * @brief Returns what identifies the programs the instances are made ready with, for a target.
		 * @param renderTarget The render target.
		 * @param renderer The renderer.
		 * @return StaticDrawTable::TargetState
		 */
		[[nodiscard]]
		StaticDrawTable::TargetState
		targetState (const RenderTarget::Abstract & renderTarget, const Renderer & renderer) noexcept
		{
			const auto * framebuffer = renderTarget.framebuffer();

			return {
				.renderTarget = &renderTarget,
				.renderPassIdentity = framebuffer != nullptr ? framebuffer->renderPass()->cacheIdentity() : 0,
				.materialFileGeneration = renderer.shaderMaterialReloader().generation(),
				.shadowMapsEnabled = renderer.isShadowMapsEnabled()
			};
		}

		/**
		 * @brief Adds an entity read from the render state of the frame to the candidates of a list.
		 * @tparam accept_t (DrawCandidate &, RenderExtentKind, const AACuboid< float > &, const Vector< 3, float > &) -> bool.
		 * Measures the distances of the candidate and tests its box and its position.
		 * @param entity A node, or a static entity the table does not hold (StaticDrawTable::liveEntities()).
		 * @param readStateIndex The render state slot of the frame.
		 * @param accepts Whether the list may draw it.
		 * @param candidates The output.
		 */
		template< typename accept_t >
		void
		selectEntity (const AbstractEntity & entity, uint32_t readStateIndex, const accept_t & accepts, std::vector< DrawCandidate > & candidates) noexcept
		{
			const auto & extent = entity.publishedRenderExtent(readStateIndex);

			/* The entity draws nothing. */
			if ( extent.kind == AbstractEntity::RenderExtentKind::None )
			{
				return;
			}

			const auto & worldCoordinates = entity.getWorldCoordinatesStateForRendering(readStateIndex);

			DrawCandidate candidate{
				.creationNumber = entity.creationNumber(),
				.entity = &entity,
				.worldCoordinates = &worldCoordinates,
				.extent = &extent
			};

			if ( accepts(candidate, extent.kind, extent.box, worldCoordinates.position()) )
			{
				candidates.push_back(candidate);
			}
		}

		/**
		 * @brief Adds the settled entities to the candidates of a list: those with an instance to draw, or to make ready.
		 * @tparam accept_box_t (const AACuboid< float > &) -> bool. For a whole block.
		 * @tparam accept_t See selectEntity().
		 * @tparam interest_t (const StaticDrawTable::InstanceRow &, const DrawCandidate &) -> Interest.
		 * @param table The table.
		 * @param prepared The instances found ready for the target of the list.
		 * @param acceptsBox Whether the list may draw something in a box.
		 * @param accepts Whether the list may draw an entity.
		 * @param interestIn What the list does of an instance.
		 * @param candidates The output.
		 */
		template< typename accept_box_t, typename accept_t, typename interest_t >
		void
		selectSettledEntities (const StaticDrawTable & table, const StaticDrawTable::PreparedInstances & prepared, const accept_box_t & acceptsBox, const accept_t & accepts, const interest_t & interestIn, std::vector< DrawCandidate > & candidates) noexcept
		{
			table.forEachSettledEntity(acceptsBox, [&] (const StaticDrawTable::EntityRow & row, const StaticDrawTable::SettledEntity & settled) {
				DrawCandidate candidate{.settled = &settled, .firstInstance = row.firstInstance};

				if ( !accepts(candidate, row.kind, row.box, row.position) )
				{
					return;
				}

				auto instanceIndex = row.firstInstance;

				for ( const auto & instanceRow : table.instanceRows(row.firstInstance, row.instanceCount) )
				{
					const auto interest = interestIn(instanceRow, candidate);

					if ( interest == Interest::Draw || ( interest == Interest::Prepare && !prepared.contains(instanceIndex) ) )
					{
						/* NOTE: The record of the entity is read from here only. */
						candidate.creationNumber = settled.creationNumber;
						candidate.worldCoordinates = &settled.worldCoordinates;
						candidate.extent = &settled.extent;

						candidates.push_back(candidate);

						return;
					}

					++instanceIndex;
				}
			});
		}

		/**
		 * @brief Gives a list the instances of a settled entity to draw, and makes ready those it does not draw yet.
		 * @tparam interest_t See selectSettledEntities().
		 * @tparam refuse_t See drawCandidates().
		 * @tparam draw_t See drawCandidates().
		 * @param candidate The candidate, with its record in the table.
		 * @param table The table.
		 * @param prepared The instances found ready for the target of the list, updated.
		 * @param interestIn What the list does of an instance.
		 * @param isRefused Whether the target cannot draw an instance.
		 * @param draw Called for each instance to draw.
		 */
		template< typename interest_t, typename refuse_t, typename draw_t >
		void
		drawSettledEntity (const DrawCandidate & candidate, const StaticDrawTable & table, StaticDrawTable::PreparedInstances & prepared, const interest_t & interestIn, const refuse_t & isRefused, const draw_t & draw) noexcept
		{
			const auto & instances = candidate.settled->instances;
			const auto instanceRows = table.instanceRows(candidate.firstInstance, instances.size());

			for ( size_t index = 0; index < instances.size(); ++index )
			{
				const auto instanceIndex = candidate.firstInstance + static_cast< uint32_t >(index);
				const auto interest = interestIn(instanceRows[index], candidate);

				if ( interest == Interest::None || ( interest == Interest::Prepare && prepared.contains(instanceIndex) ) || isRefused(instances[index]) )
				{
					continue;
				}

				prepared.insert(instanceIndex);

				if ( interest == Interest::Draw )
				{
					draw(instances[index], candidate);
				}
			}
		}

		/**
		 * @brief Puts the candidates of a list in the creation order of their entities, and gives it the instances to draw.
		 * @note The order of the entities is the scene's own, the same on every run and OS: a list keeps the insertion order
		 * between equal keys (scenes doc 15 § Tie order).
		 * @tparam interest_t See selectSettledEntities().
		 * @tparam refuse_t (const std::shared_ptr< RenderableInstance::Abstract > &) -> bool. Makes an instance ready for the
		 * target, true when it cannot be drawn there.
		 * @tparam draw_t (const std::shared_ptr< RenderableInstance::Abstract > &, const DrawCandidate &) -> void.
		 * @param candidates The candidates, emptied.
		 * @param table The table.
		 * @param prepared The instances found ready for the target of the list, updated.
		 * @param withParticles Whether the emitters of the entities belong to the list.
		 * @param interestIn What the list does of an instance.
		 * @param isRefused Whether the target cannot draw an instance.
		 * @param draw Called for each instance to draw.
		 */
		template< typename interest_t, typename refuse_t, typename draw_t >
		void
		drawCandidates (std::vector< DrawCandidate > & candidates, const StaticDrawTable & table, StaticDrawTable::PreparedInstances & prepared, bool withParticles, const interest_t & interestIn, const refuse_t & isRefused, const draw_t & draw) noexcept
		{
			std::ranges::sort(candidates, {}, &DrawCandidate::creationNumber);

			/* One buffer, reused for every live entity. */
			std::vector< std::shared_ptr< RenderableInstance::Abstract > > entityInstances;

			for ( const auto & candidate : candidates )
			{
				if ( candidate.settled != nullptr )
				{
					drawSettledEntity(candidate, table, prepared, interestIn, isRefused, draw);

					continue;
				}

				/* ⚠️ An entity's components lock is held only to COPY its renderable instances, never across their
				 * preparation: that may generate a program and create its pipelines (hundreds of ms each under MoltenVK on a
				 * cold Metal cache), and the logic thread takes the same lock in AbstractEntity::processLogics(). Held across
				 * it, the logic stalled 2-11 s per entity on macOS (2026-10-03, the peer's samples). The shared_ptr copies
				 * keep an instance alive even if its component is removed meanwhile. */
				entityInstances.clear();

				candidate.entity->forEachComponent([&entityInstances, withParticles] (const Component::Abstract & component) {
					if ( !withParticles && component.isComponent< Component::ParticlesEmitter >() )
					{
						return;
					}

					if ( auto renderableInstance = component.getRenderableInstance(); renderableInstance != nullptr )
					{
						entityInstances.emplace_back(std::move(renderableInstance));
					}
				});

				for ( const auto & renderableInstance : entityInstances )
				{
					if ( !isRefused(renderableInstance) && interestIn(StaticDrawTable::InstanceRow::of(*renderableInstance), candidate) == Interest::Draw )
					{
						draw(renderableInstance, candidate);
					}
				}
			}

			candidates.clear();
		}

		/**
		 * @brief The RECEIVERS of one shadow cascade: the slice of the main camera frustum whose fragments sample it.
		 * @note A cascade is fitted with a bounding SPHERE (stable edges, ViewMatricesCascadedUBO), so its light
		 * volume overlaps the others massively: tested against it, a tree 50 m from the camera belonged to all four
		 * cascades (measured on `terrain`, 2026-09-24: 3.9 cascades per caster). What matters is whether the
		 * caster's shadow can LAND on a receiver of the cascade — a fragment whose view depth falls in the
		 * cascade's split range, the cross-fade band of the previous cascade included, exactly as
		 * Saphir::LightGenerator selects it. The caster box is swept along the light over the length its own shadow
		 * can reach, and the swept volume is tested against the slice's planes (conservative per-plane test).
		 * ⚠️ The sweep is BOUNDED: down to ReceiverDropAllowance caster heights below the caster's base. A caster on
		 * a ridge throwing a longer shadow into a deep valley drops out of the far cascades that would receive it.
		 * The scene visual components (the terrain floor) are never culled here, so relief shadows stay whole.
		 */
		class CascadeReceiverSlice final
		{
			public:

				/** @brief How far below its own base a caster's shadow is followed, in caster heights. */
				static constexpr auto ReceiverDropAllowance{1.0F};
				/** @brief The sine of the lowest sun the sweep accounts for (about 3 degrees): a grazing sun would otherwise sweep to infinity. */
				static constexpr auto MinimumSunElevationSine{0.05F};

				/**
				 * @brief Constructs the slice.
				 * @param cameraFrustum The main camera frustum (its four side planes bound the slice).
				 * @param cameraPosition The main camera position.
				 * @param cameraForward The main camera forward direction (normalized).
				 * @param sliceNear The view depth where the slice's receivers start.
				 * @param sliceFar The view depth where they end. Ignored for the last cascade.
				 * @param isLastCascade The last cascade also serves every fragment beyond its split.
				 * @param lightDirection The direction the light travels (normalized).
				 */
				CascadeReceiverSlice (const Frustum & cameraFrustum, const Vector< 3, float > & cameraPosition, const Vector< 3, float > & cameraForward, float sliceNear, float sliceFar, bool isLastCascade, const Vector< 3, float > & lightDirection) noexcept
					: m_lightDirection{lightDirection},
					m_sweepPerHeight{(1.0F + ReceiverDropAllowance) / std::max(-lightDirection[Y], MinimumSunElevationSine)}
				{
					m_planes[0] = cameraFrustum.plane(Frustum::Right);
					m_planes[1] = cameraFrustum.plane(Frustum::Left);
					m_planes[2] = cameraFrustum.plane(Frustum::Bottom);
					m_planes[3] = cameraFrustum.plane(Frustum::Top);
					m_planes[4] = Plane< float >{cameraForward, cameraPosition + (cameraForward * sliceNear)};

					if ( isLastCascade )
					{
						m_planeCount = 5;
					}
					else
					{
						m_planes[5] = Plane< float >{-cameraForward, cameraPosition + (cameraForward * sliceFar)};
						m_planeCount = 6;
					}
				}

				/**
				 * @brief Returns whether a caster's shadow can reach a receiver of the slice.
				 * @param casterBox The caster's world bounding box.
				 * @return bool
				 */
				[[nodiscard]]
				bool
				isReachedBy (const Space3D::AACuboid< float > & casterBox) const noexcept
				{
					const auto sweepLength = (casterBox.maximum()[Y] - casterBox.minimum()[Y]) * m_sweepPerHeight;

					for ( size_t index = 0; index < m_planeCount; ++index )
					{
						const auto & plane = m_planes[index];
						const auto & normal = plane.normal();

						/* The box corner furthest inside the plane, then the sweep's gain along the plane normal. */
						const Vector< 3, float > pVertex{
							normal[X] >= 0.0F ? casterBox.maximum()[X] : casterBox.minimum()[X],
							normal[Y] >= 0.0F ? casterBox.maximum()[Y] : casterBox.minimum()[Y],
							normal[Z] >= 0.0F ? casterBox.maximum()[Z] : casterBox.minimum()[Z]
						};

						const auto sweepGain = std::max(0.0F, sweepLength * Vector< 3, float >::dotProduct(normal, m_lightDirection));

						if ( plane.getSignedDistanceTo(pVertex) + sweepGain < 0.0F )
						{
							return false;
						}
					}

					return true;
				}

			private:

				std::array< Plane< float >, 6 > m_planes{};
				Vector< 3, float > m_lightDirection;
				float m_sweepPerHeight;
				size_t m_planeCount{0};
		};
	}

	std::shared_ptr< RenderTarget::ShadowMap< ViewMatrices2DUBO > >
	Scene::createRenderToShadowMap (const std::string & name, uint32_t resolution, float viewDistance, bool isOrthographicProjection) noexcept
	{
		const Base::MutexLock lock{m_renderToShadowMapAccess};

		if ( m_AVConsoleManager.isVideoDeviceExists(name) )
		{
			TraceError{ClassId} <<
				"A virtual video device named '" << name << "' already exists ! "
				"Render to shadow map creation canceled ...";

			return {};
		}

		/* Create the render target. */
		auto renderTarget = std::make_shared< RenderTarget::ShadowMap< ViewMatrices2DUBO > >(name, resolution, viewDistance, isOrthographicProjection);

		if ( !renderTarget->createRenderTarget(m_AVConsoleManager.graphicsRenderer()) )
		{
			TraceError{ClassId} << "Unable to create the render to shadow map '" << name << "' !";

			return {};
		}

		if ( !m_AVConsoleManager.addVideoDevice(renderTarget, false) )
		{
			TraceError{ClassId} << "Unable to add the render to shadow map '" << name << "' as a virtual video device !";

			return {};
		}

		m_renderToShadowMaps.emplace(renderTarget);

		return renderTarget;
	}

	std::shared_ptr< RenderTarget::ShadowMap< ViewMatrices3DUBO > >
	Scene::createRenderToCubicShadowMap (const std::string & name, uint32_t resolution, float viewDistance) noexcept
	{
		const Base::MutexLock lock{m_renderToShadowMapAccess};

		if ( m_AVConsoleManager.isVideoDeviceExists(name) )
		{
			TraceError{ClassId} <<
				"A virtual video device named '" << name << "' already exists ! "
				"Render to cubic shadow map creation canceled ...";

			return {};
		}

		/* Create the render target. */
		auto renderTarget = std::make_shared< RenderTarget::ShadowMap< ViewMatrices3DUBO > >(name, resolution, viewDistance);

		if ( !renderTarget->createRenderTarget(m_AVConsoleManager.graphicsRenderer()) )
		{
			TraceError{ClassId} << "Unable to create the render to cubic shadow map '" << name << "' !";

			return {};
		}

		if ( !m_AVConsoleManager.addVideoDevice(renderTarget, false) )
		{
			TraceError{ClassId} << "Unable to add the render to cubic shadow map '" << name << "' as a virtual video device !";

			return {};
		}

		m_renderToShadowMaps.emplace(renderTarget);

		return renderTarget;
	}

	std::shared_ptr< RenderTarget::ShadowMap< ViewMatricesCascadedUBO > >
	Scene::createRenderToCascadedShadowMap (const std::string & name, uint32_t resolution, float viewDistance, uint32_t cascadeCount, float lambda) noexcept
	{
		const Base::MutexLock lock{m_renderToShadowMapAccess};

		if ( m_AVConsoleManager.isVideoDeviceExists(name) )
		{
			TraceError{ClassId} <<
				"A virtual video device named '" << name << "' already exists ! "
				"Render to cascaded shadow map creation canceled ...";

			return {};
		}

		/* Create the cascaded shadow map render target. */
		auto renderTarget = std::make_shared< RenderTarget::ShadowMap< ViewMatricesCascadedUBO > >(name, resolution, viewDistance, cascadeCount, lambda);

		if ( !renderTarget->createRenderTarget(m_AVConsoleManager.graphicsRenderer()) )
		{
			TraceError{ClassId} << "Unable to create the render to cascaded shadow map '" << name << "' !";

			return {};
		}

		if ( !m_AVConsoleManager.addVideoDevice(renderTarget, false) )
		{
			TraceError{ClassId} << "Unable to add the render to cascaded shadow map '" << name << "' as a virtual video device !";

			return {};
		}

		m_renderToShadowMaps.emplace(renderTarget);

		TraceSuccess{ClassId} << "Cascaded shadow map '" << name << "' (" << cascadeCount << " cascades, " << resolution << "px²) created successfully.";

		return renderTarget;
	}

	std::shared_ptr< RenderTarget::Texture< ViewMatrices2DUBO > >
	Scene::createRenderToTexture2D (const std::string & name, uint32_t width, uint32_t height, uint32_t colorCount, float viewDistance, bool isOrthographicProjection) noexcept
	{
		const Base::MutexLock lock{m_renderToTextureAccess};

		if ( m_AVConsoleManager.isVideoDeviceExists(name) )
		{
			TraceError{ClassId} <<
				"A virtual video device named '" << name << "' already exists ! "
				"Render to texture 2D creation canceled ...";

			return {};
		}

		/* Create the render target. */
		auto renderTarget = std::make_shared< RenderTarget::Texture< ViewMatrices2DUBO > >(name, width, height, colorCount, viewDistance, isOrthographicProjection);

		/* Historical behavior: re-rendered every frame. Callers wanting a one-shot or
		 * on-demand target flip it via setAutomaticRenderingState(false) + setRenderOutOfDate(). */
		renderTarget->setAutomaticRenderingState(true);

		if ( !renderTarget->createRenderTarget(m_AVConsoleManager.graphicsRenderer()) )
		{
			TraceError{ClassId} << "Unable to create the render to texture 2D '" << name << "' !";

			return {};
		}

		if ( !m_AVConsoleManager.addVideoDevice(renderTarget, false) )
		{
			TraceError{ClassId} << "Unable to add the render to texture 2D '" << name << "' as a virtual video device !";

			return {};
		}

		m_renderToTextures.emplace(renderTarget);

		return renderTarget;
	}

	std::shared_ptr< RenderTarget::ImposterBake >
	Scene::imposterBakeTarget (uint32_t size) noexcept
	{
		const Base::MutexLock lock{m_renderToTextureAccess};

		if ( m_imposterBake != nullptr )
		{
			if ( m_imposterBake->extent().width != size )
			{
				TraceError{ClassId} << "The imposter bake target of the scene is " << m_imposterBake->extent().width << " px, not " << size << " !";

				return nullptr;
			}

			return m_imposterBake;
		}

		auto renderTarget = std::make_shared< RenderTarget::ImposterBake >(this->name() + "/ImposterBake", size);

		if ( !renderTarget->createRenderTarget(m_AVConsoleManager.graphicsRenderer()) )
		{
			TraceError{ClassId} << "Unable to create the imposter bake target !";

			return nullptr;
		}

		m_renderToTextures.emplace(renderTarget);

		m_imposterBake = std::move(renderTarget);

		return m_imposterBake;
	}

	std::shared_ptr< RenderTarget::Texture< ViewMatrices3DUBO > >
	Scene::createRenderToCubemap (const std::string & name, uint32_t size, uint32_t colorCount, float viewDistance, bool isOrthographicProjection, uint32_t colorBits) noexcept
	{
		const Base::MutexLock lock{m_renderToTextureAccess};

		if ( m_AVConsoleManager.isVideoDeviceExists(name) )
		{
			TraceError{ClassId} <<
				"A virtual video device named '" << name << "' already exists ! "
				"Render to cubemap creation canceled ...";

			return {};
		}

		/* Create the render target. */
		auto renderTarget = std::make_shared< RenderTarget::Texture< ViewMatrices3DUBO > >(name, size, colorCount, viewDistance, isOrthographicProjection, colorBits);

		/* An environment probe: continuous by default (callers flip to "once" via
		 * setAutomaticRenderingState(false) + setRenderOutOfDate()), and SUSPENDED while an
		 * enabled scene-reflection provider (SSR/RTR) covers the same job — see the
		 * reflection cost ladder in docs/reflection-pipeline.md. */
		renderTarget->setAutomaticRenderingState(true);
		renderTarget->setSuspendableByPostProcessReflections(true);

		/* GGX-prefiltered mip chain: mip 0 = native mirror render, upper mips convolved
		 * after every render so rough materials get a physically blurred reflection
		 * (textureLod by roughness — the sky IBL chain semantics). */
		renderTarget->enableGGXConvolution();

		if ( !renderTarget->createRenderTarget(m_AVConsoleManager.graphicsRenderer()) )
		{
			TraceError{ClassId} << "Unable to create the render to cubemap '" << name << "' !";

			return {};
		}

		if ( !m_AVConsoleManager.addVideoDevice(renderTarget, false) )
		{
			TraceError{ClassId} << "Unable to add the render to cubemap '" << name << "' as a virtual video device !";

			return {};
		}

		m_renderToTextures.emplace(renderTarget);

		return renderTarget;
	}

	void
	Scene::signalOnDemandRenderTargets () const noexcept
	{
		/* ⚠️ DEFERRED: this fires from getRenderableInstanceReadyForRendering(), i.e. INSIDE
		 * the Renderer's render-to-textures loop which already holds the render target list
		 * mutex — walking the lists here re-locks it on the render thread (self-deadlock,
		 * black screen, lived). The flag is consumed by beginRenderFrame(), outside any lock. */
		m_onDemandRefreshPending.store(true, std::memory_order_release);
	}

	void
	Scene::updateVideoMemory (bool shadowMapEnabled, bool renderToTextureEnabled) noexcept
	{
		const uint32_t readStateIndex = m_frameReadStateIndex;
		const auto frameIndex = m_AVConsoleManager.graphicsRenderer().currentFrameIndex();
		/* Read once: every view of the frame, its shadow maps included, animates with the same time. */
		const auto shaderTime = m_AVConsoleManager.graphicsRenderer().shaderTime();
		/* NOTE: The clock goes backwards when it is folded (once an hour): no motion is reported for that frame. The previous
		 * time stays in the range the author of a displace() is told, never below zero. */
		const auto previousShaderTime = std::min(m_previousShaderTime.value_or(shaderTime), shaderTime);

		m_previousShaderTime = shaderTime;

		const auto mainView = m_AVConsoleManager.graphicsRenderer().mainRenderTarget();

		const Graphics::ViewUploadContext upload{
			.readStateIndex = readStateIndex,
			.frameIndex = frameIndex,
			.animationTime = shaderTime,
			.previousAnimationTime = previousShaderTime,
			.perceptualQualityFactor = mainView != nullptr ? mainView->viewMatrices().perceptualQualityFactor() : 1.0F
		};

		/* NOTE: The iteration helpers lock the lists; an empty list costs one lock and no call. */
		if ( shadowMapEnabled )
		{
			this->forEachRenderToShadowMap([upload] (const auto & renderTarget) {
				if ( !renderTarget->viewMatrices().updateVideoMemory(upload) )
				{
					TraceError{ClassId} << "Failed to update the video memory of the render target (Shadow map) from readStateIndex #" << upload.readStateIndex << " !";
				}
			});
		}

		if ( renderToTextureEnabled )
		{
			/* ⚠️ What outlives the image (a reflection probe, a baked texture) is drawn at full quality: it would keep the
			 * one of a passing motion. */
			auto lastingUpload = upload;
			lastingUpload.perceptualQualityFactor = 1.0F;

			this->forEachRenderToTexture([lastingUpload] (const auto & renderTarget) {
				if ( !renderTarget->viewMatrices().updateVideoMemory(lastingUpload) )
				{
					TraceError{ClassId} << "Failed to update the video memory of the render target (Texture) from readStateIndex #" << lastingUpload.readStateIndex << " !";
				}
			});
		}

		/* NOTE: There should be at least the swap chain! */
		this->forEachRenderToView([upload] (const auto & renderTarget) {
			if ( !renderTarget->viewMatrices().updateVideoMemory(upload) )
			{
				TraceError{ClassId} << "Failed to update the video memory of the render target (View) from readStateIndex #" << upload.readStateIndex << " !";
			}
		});

		/* The RT light SSBO keeps the lights closest to the MAIN camera when there are more than it holds
		 * (LightSet::MaxRTLights). Published render state, like everything this frame reads. */
		std::optional< Vector< 3, float > > viewPosition;

		if ( const auto mainRenderTarget = m_AVConsoleManager.graphicsRenderer().mainRenderTarget(); mainRenderTarget != nullptr )
		{
			viewPosition = mainRenderTarget->viewMatrices().position(readStateIndex);
		}

		if ( !m_lightSet.updateVideoMemory(readStateIndex, frameIndex, viewPosition) )
		{
			Tracer::error(ClassId, "Unable to update the light set data to the video memory !");
		}

		/* ⚠⚠ [ONE FRAME, ONE TRUTH] The vegetation wind is staged and uploaded HERE, not in
		 * prepareRender(). This function runs immediately before Renderer::renderShadowMaps(), and
		 * EVERY prepareRender() of the frame runs after it — so a wind staged there reaches the
		 * shadow pass only on the NEXT frame. It used to: Scene::castShadows() bound
		 * m_preparedInstanceTransformsDS, a member written during prepareRender(), which at shadow
		 * time still held the descriptor set captured on the PREVIOUS frame — a slot that is not
		 * this frame's, so not covered by this frame's in-flight fence, and carrying the previous
		 * frame's wind. A tree and its shadow swayed one frame apart, and on the very first frame
		 * the member was still null and every vegetation shadow draw was skipped outright.
		 * The wind is a SCENE property and needs no render target, unlike the previous
		 * view-projection half of the same header, which stays in prepareRender() behind its
		 * primary-view guard. The upload is cumulative, so the one there still carries both. */
		{
			const auto windTime = static_cast< float >(this->lifetimeUS()) * 0.000001F;
			const auto windGust = m_windGustiness * std::sin(windTime * 0.23F);

			m_instanceTransforms.setWindState(m_windDirection, m_windStrength, windTime, m_previousWindTime, windGust);

			m_previousWindTime = windTime;

			if ( !m_instanceTransforms.updateVideoMemory() )
			{
				Tracer::error(ClassId, "Unable to update the instance transforms SSBO to the video memory !");
			}
		}
	}

	void
	Scene::castShadows (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer, uint32_t cascadeIndex) noexcept
	{
		const uint32_t readStateIndex = m_frameReadStateIndex;

		if ( !m_lightSet.isEnabled() )
		{
			return;
		}

		/* Sort the scene according to the point of view. */
		if ( !this->populateShadowCastingRenderList(renderTarget, readStateIndex, cascadeIndex) )
		{
			/* There is nothing to shadow to cast ... */
			return;
		}

		Scene::accumulateRenderStatistics(m_renderLists[Shadows], m_pendingShadowRenderStatistics);
		++m_pendingShadowRenderStatistics.targets;

		/*TraceDebug{ClassId} <<
			"Shadow map content :" "\n"
			" - Plain objects : " << m_renderLists[Shadows].size() << "\n";*/

		/* ⚠⚠ The CURRENT frame's descriptor set, fetched here rather than read from
		 * m_preparedInstanceTransformsDS. That member is written by prepareRender(), and every
		 * prepareRender() of the frame runs AFTER this pass is recorded: it held the set captured on
		 * the previous frame, i.e. another frame-in-flight slot, outside this pass's fence and
		 * carrying the previous frame's wind. On the first frame it was still null and every
		 * vegetation shadow draw was skipped, which is what logged the descriptor-set contract
		 * violations. The wind is staged and uploaded in updateVideoMemory(), which runs just before
		 * this pass, so the slot read here is written and is this frame's. */
		const auto frameIndex = m_AVConsoleManager.graphicsRenderer().currentFrameIndex();
		const auto * sceneTransformsDS = m_instanceTransforms.descriptorSet(frameIndex);

		/* ⚠️ An adaptive geometry (a terrain) picks its level of detail from the MAIN camera — the
		 * receiver's — never from the light: the caster must be the very mesh the shadowed surface is
		 * drawn with, or the shadow swims at every level boundary. The light's frustum still decides
		 * what the map contains. Published render state, like everything this pass reads. */
		const auto mainRenderTarget = m_AVConsoleManager.graphicsRenderer().mainRenderTarget();
		const auto lodView = mainRenderTarget != nullptr ? mainRenderTarget->lodView(readStateIndex) : renderTarget->lodView(readStateIndex);

		for ( const auto & renderBatch : m_renderLists[Shadows] | std::views::values )
		{
			renderBatch.renderableInstance()->castShadows(readStateIndex, renderTarget, frameIndex, lodView, renderBatch.subGeometryIndex(), renderBatch.worldCoordinates(), renderBatch.LODLevel(), commandBuffer, cascadeIndex, sceneTransformsDS);
		}
	}

	void
	Scene::setHighlightedEntity (const std::shared_ptr< AbstractEntity > & entity) noexcept
	{
		const Base::MutexLock lock{m_highlightedEntityAccess};

		m_highlightedEntities.clear();

		if ( entity != nullptr )
		{
			m_highlightedEntities.emplace_back(entity);
		}
	}

	void
	Scene::setHighlightedEntities (const std::vector< std::shared_ptr< AbstractEntity > > & entities) noexcept
	{
		std::vector< std::weak_ptr< AbstractEntity > > set;
		set.reserve(entities.size());

		for ( const auto & entity : entities )
		{
			if ( entity == nullptr )
			{
				continue;
			}

			if ( std::ranges::none_of(set, [&entity] (const auto & held) { return held.lock() == entity; }) )
			{
				set.emplace_back(entity);
			}
		}

		const Base::MutexLock lock{m_highlightedEntityAccess};

		m_highlightedEntities = std::move(set);
	}

	bool
	Scene::addHighlightedEntity (const std::shared_ptr< AbstractEntity > & entity) noexcept
	{
		if ( entity == nullptr )
		{
			return false;
		}

		const Base::MutexLock lock{m_highlightedEntityAccess};

		/* The dead are dropped on the way. */
		std::erase_if(m_highlightedEntities, [] (const auto & held) { return held.expired(); });

		if ( std::ranges::any_of(m_highlightedEntities, [&entity] (const auto & held) { return held.lock() == entity; }) )
		{
			return false;
		}

		m_highlightedEntities.emplace_back(entity);

		return true;
	}

	bool
	Scene::removeHighlightedEntity (const std::shared_ptr< AbstractEntity > & entity) noexcept
	{
		if ( entity == nullptr )
		{
			return false;
		}

		const Base::MutexLock lock{m_highlightedEntityAccess};

		const bool found = std::ranges::any_of(m_highlightedEntities, [&entity] (const auto & held) { return held.lock() == entity; });

		/* The dead are dropped on the way. */
		std::erase_if(m_highlightedEntities, [&entity] (const auto & held) {
			const auto live = held.lock();

			return live == nullptr || live == entity;
		});

		return found;
	}

	void
	Scene::clearHighlightedEntities () noexcept
	{
		const Base::MutexLock lock{m_highlightedEntityAccess};

		m_highlightedEntities.clear();
	}

	std::vector< std::shared_ptr< AbstractEntity > >
	Scene::highlightedEntities () const noexcept
	{
		const Base::MutexLock lock{m_highlightedEntityAccess};

		std::vector< std::shared_ptr< AbstractEntity > > entities;
		entities.reserve(m_highlightedEntities.size());

		for ( const auto & held : m_highlightedEntities )
		{
			if ( auto entity = held.lock(); entity != nullptr )
			{
				entities.emplace_back(std::move(entity));
			}
		}

		return entities;
	}

	std::vector< Base::Math::Space3D::AACuboid< float > >
	Scene::highlightedWorldBoundingBoxes () const noexcept
	{
		const auto entities = this->highlightedEntities();
		const auto & published = m_publishedHighlights[m_frameReadStateIndex];

		std::vector< Base::Math::Space3D::AACuboid< float > > boxes;
		boxes.reserve(entities.size());

		for ( const auto & entity : entities )
		{
			/* The slot may predate this entity's selection: no box for it then (invalid = unknown). */
			const auto found = std::ranges::find_if(published, [&entity] (const PublishedHighlight & highlight) {
				return highlight.entity.lock() == entity;
			});

			boxes.emplace_back(found != published.end() ? found->worldBoundingBox : Base::Math::Space3D::AACuboid< float >{});
		}

		return boxes;
	}

	bool
	Scene::renderSelectionDepth (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer) noexcept
	{
		const auto entities = this->highlightedEntities();

		if ( entities.empty() )
		{
			return false;
		}

		auto & renderer = m_AVConsoleManager.graphicsRenderer();
		const uint32_t readStateIndex = m_frameReadStateIndex;
		/* The CURRENT frame's set (see castShadows()): the wind of a vegetation program. */
		const auto frameIndex = renderer.currentFrameIndex();
		const auto * sceneTransformsDS = m_instanceTransforms.descriptorSet(frameIndex);
		/* The target borrows the main camera: an adaptive geometry picks the level the scene pass drew. */
		const auto lodView = renderTarget->lodView(readStateIndex);

		/* One depth for the whole set: touching entities share one silhouette (one style, owner decision). */
		std::vector< std::shared_ptr< RenderableInstance::Abstract > > instances;
		bool drawn = false;

		for ( const auto & entity : entities )
		{
			/* Collected under the entity's component lock, drawn outside it. */
			instances.clear();

			entity->forEachComponent([&instances] (const Component::Abstract & component) {
				auto instance = component.getRenderableInstance();

				if ( instance != nullptr && !instance->isBroken() )
				{
					instances.emplace_back(std::move(instance));
				}
			});

			/* Published render state, like everything a frame draws: the entity where the scene pass drew it. */
			const auto & worldCoordinates = entity->getWorldCoordinatesStateForRendering(readStateIndex);

			for ( const auto & instance : instances )
			{
				const auto * renderable = instance->renderable();

				if ( renderable == nullptr || !renderable->isReadyForInstantiation() )
				{
					continue;
				}

				/* A pulled-vertex geometry (a path): its depth-only program reads the instance's entry in the instance-transforms
				 * SSBO (Saphir::Generator::ShadowCasting). Drawn only when the scene pass drew it — staged THIS frame (a culled
				 * path's slot names another instance's entry now), neither hidden, empty nor left to the debug overlay. */
				if ( const auto * geometry = renderable->geometry(0); geometry != nullptr && geometry->vertexBufferObject() == nullptr )
				{
					if ( !instance->isInstanceTransformsSlotStaged(m_instanceTransforms.frameSerial()) || !instance->isDrawnInScene(readStateIndex) )
					{
						continue;
					}
				}

				/* The depth-only programs of THIS target are generated on first use, here, on the render thread. */
				if ( !instance->isReadyToCastShadows(renderTarget, renderer) && (!instance->getReadyForShadowCasting(renderTarget, renderer) || !instance->isReadyToCastShadows(renderTarget, renderer)) )
				{
					continue;
				}

				for ( uint32_t layerIndex = 0; layerIndex < renderable->layerCount(); ++layerIndex )
				{
					/* An emissive overlay (a beam) is no surface, and these programs cannot build its ribbon. */
					if ( const auto * material = renderable->material(layerIndex); material != nullptr && !material->writesGeometryBuffer() )
					{
						continue;
					}

					instance->castShadows(readStateIndex, renderTarget, frameIndex, lodView, layerIndex, &worldCoordinates, 0, commandBuffer, 0, sceneTransformsDS);

					drawn = true;
				}
			}
		}

		return drawn;
	}

	void
	Scene::beginRenderFrame () noexcept
	{
		/* Deferred on-demand refresh (owner contract): consumed here, before any render
		 * target loop holds its lock. A no-op on automatic (continuous) targets. */
		if ( m_onDemandRefreshPending.exchange(false, std::memory_order_acq_rel) )
		{
			const auto flagTarget = [] (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget) {
				if ( renderTarget->isRefreshedWhenContentArrives() )
				{
					renderTarget->setRenderOutOfDate();
				}
			};

			this->forEachRenderToTexture(flagTarget);
			this->forEachRenderToView(flagTarget);
		}

		m_instanceTransforms.beginFrame(m_AVConsoleManager.graphicsRenderer().currentFrameIndex());

		/* Lights removed by the logic thread are RETIRED, not destroyed: the frames that snapshotted
		 * them (renderLightedSelection()) may still be recorded or in flight. This runs behind the
		 * in-flight fence, so it is the one place where a retired light's hardware can go. */
		m_lightSet.destroyRetiredLights(*this, m_AVConsoleManager.graphicsRenderer().framesInFlight());

		/* ⚠️⚠️ [ONE FRAME, ONE TRUTH] The frame latches the published state ONCE, here, and every
		 * consumer below reads the latch. It used to be loaded independently at four sites spread
		 * across the frame — the UBO upload, the shadow pass, the main pass and the TBN debug pass —
		 * separated by the fence wait and by acquireNextImage(). The logic thread publishes at its
		 * own 60 Hz cadence, so a frame straddling a publish rasterised the scene into the shadow
		 * map with tick N and into the colour buffer with tick N+1: a one-tick shadow/geometry
		 * desync that re-rolled every frame, exactly zero on a static camera and random in motion.
		 * This is only EXPRESSIBLE because updateVideoMemory() now runs after beginRenderFrame();
		 * it used to be called from Core before this function, so a latch set here would have been
		 * read before it was written. */
		/* ⚠️⚠️ [TRIPLE BUFFER] Take the latest publication ONLY by exchanging slots: the frame hands its old slot
		 * back as the new middle, and from now on the logic thread can reach neither. A plain load of the published
		 * index (the former two-slot design) left the latched slot writable — the logic's second publication inside
		 * one frame landed on it, so every frame longer than a 60 Hz tick mixed two ticks (41-66 % of the frames on
		 * `terrain`, measured 2026-09-24). With no fresh publication the frame keeps its slot: same state, still
		 * consistent. */
		if ( ( m_publishedSlot.load(std::memory_order_relaxed) & FreshPublication ) != 0 )
		{
			m_frameReadStateIndex = m_publishedSlot.exchange(m_frameReadStateIndex, std::memory_order_acq_rel) & PublishedSlotMask;
		}

		/* ⚠️ Before the first octree query of the frame: a node removed from now on is kept until its end. */
		this->setFrameInProgress(true);

		/* What the static entities announced up to the state just latched, once for the whole frame. ⚠️ AFTER the latch: the
		 * announcements precede the publication they go with. */
		m_staticDrawTable.applyChanges();

		/* State synchronisation measurement, closed by endRenderFrame(). */
		m_frameSlotWriteGeneration = m_slotWriteGenerations[m_frameReadStateIndex].load(std::memory_order_seq_cst);
		m_framePublicationCount = m_publicationCount.load(std::memory_order_seq_cst);
		m_frameLatchTime = std::chrono::steady_clock::now();
	}

	void
	Scene::keepRemovedNode (std::shared_ptr< const Node > node) noexcept
	{
		const Base::MutexLock lock{m_removedNodesAccess};

		/* NOTE: Without a frame in progress nothing points into it. A scene that lives without being drawn piles up nothing. */
		auto & nodes = m_isFrameInProgress ? m_removedNodes : m_releasedNodes;

		nodes.emplace_back(std::move(node));
	}

	void
	Scene::setFrameInProgress (bool state) noexcept
	{
		const Base::MutexLock lock{m_removedNodesAccess};

		m_isFrameInProgress = state;

		std::ranges::move(m_removedNodes, std::back_inserter(m_releasedNodes));

		m_removedNodes.clear();
	}

	void
	Scene::releaseRemovedNodes () noexcept
	{
		/* NOTE: Destroyed after the lock. */
		std::vector< std::shared_ptr< const Node > > released;

		const Base::MutexLock lock{m_removedNodesAccess};

		released.swap(m_releasedNodes);
	}

	void
	Scene::endRenderFrame () noexcept
	{
		this->setFrameInProgress(false);

		const auto slotWriteGeneration = m_slotWriteGenerations[m_frameReadStateIndex].load(std::memory_order_seq_cst);
		const auto publications = m_publicationCount.load(std::memory_order_seq_cst) - m_framePublicationCount;
		const auto latchToEndMS = std::chrono::duration< double, std::milli >(std::chrono::steady_clock::now() - m_frameLatchTime).count();

		const Base::MutexLock lock{m_renderStatisticsAccess};

		m_stateSyncStatistics.frames++;

		if ( slotWriteGeneration != m_frameSlotWriteGeneration )
		{
			m_stateSyncStatistics.overwrittenFrames++;
		}

		m_stateSyncStatistics.publicationsDuringFrames += publications;
		m_stateSyncStatistics.maxPublicationsDuringFrame = std::max(m_stateSyncStatistics.maxPublicationsDuringFrame, publications);
		m_stateSyncStatistics.latchToEndMSSum += latchToEndMS;
		m_stateSyncStatistics.latchToEndMSMax = std::max(m_stateSyncStatistics.latchToEndMSMax, latchToEndMS);
	}

	Scene::StateSyncStatistics
	Scene::stateSyncStatistics (bool reset) noexcept
	{
		const Base::MutexLock lock{m_renderStatisticsAccess};

		const auto statistics = m_stateSyncStatistics;

		if ( reset )
		{
			m_stateSyncStatistics = {};
		}

		return statistics;
	}

	bool
	Scene::prepareRender (const std::shared_ptr< RenderTarget::Abstract > & renderTarget) noexcept
	{
		m_preparedReadStateIndex = m_frameReadStateIndex;

		const auto & bindlessManager = m_AVConsoleManager.graphicsRenderer().bindlessTextureManager();

		m_preparedBindlessManager = bindlessManager.usable() ? &bindlessManager : nullptr;

		const bool renderListsPopulated = this->populateRenderLists(renderTarget, m_preparedReadStateIndex);

		/* The frame's statistics: the shadow maps were cast BEFORE this (Renderer::renderFrame), so the
		 * pending shadow record is complete when the primary view closes the frame. */
		if ( renderTarget->renderType() == RenderTargetType::View )
		{
			RenderListStatistics viewStatistics{};

			for ( const auto listIndex : {Opaque, Translucent, OpaqueLighted, TranslucentLighted, TranslucentGB, TranslucentGBLighted} )
			{
				Scene::accumulateRenderStatistics(m_renderLists[listIndex], viewStatistics);
			}

			const Base::MutexLock lock{m_renderStatisticsAccess};

			m_viewRenderStatistics = viewStatistics;
			m_shadowRenderStatistics = m_pendingShadowRenderStatistics;
			m_pendingShadowRenderStatistics = {};
		}

		/* Instance transforms header: current and previous view-projection matrices of the
		 * primary view target (motion vectors). Render-to-texture/cubemap targets must not
		 * write it — they are prepared BEFORE the main view, but the gate keeps the header
		 * semantics independent from the renderer's target ordering. */
		/* cppcheck-suppress duplicateCondition ; the frame statistics, then the instance transforms header: two concerns, on purpose. */
		if ( renderTarget->renderType() == RenderTargetType::View )
		{
			const auto & viewMatrices = renderTarget->viewMatrices();

			/* NOTE: UNJITTERED matrices — the velocity clip positions are built from this header
			 * and must stay jitter-free (the TAA sub-pixel offset is a per-draw push constant
			 * applied to gl_Position only).
			 * NOTE: The infinity variant serves the renderables rendered with the translation-free
			 * view (the sky background): their current clip position comes from the pushed INFINITY
			 * view, so their previous one must too, otherwise the velocity is off by the whole
			 * camera translation even on a static camera. */
			const auto & previousProjection = viewMatrices.previousProjectionMatrix();

			m_instanceTransforms.setPreviousViewProjectionMatrices(
				previousProjection * viewMatrices.previousViewMatrix(),
				previousProjection * viewMatrices.previousInfinityViewMatrix()
			);

			/* ⚠️ The vegetation wind used to ride here, under the same guard. It does NOT any more:
			 * the shadow pass is recorded before any prepareRender() of the frame, so a wind staged
			 * here reached it one frame late. It is staged in updateVideoMemory() now — see the note
			 * there. This block keeps what genuinely belongs to the primary view. */
		}

		/* Upload the staged instance transforms (header + frame-linear entries) to the
		 * current frame-in-flight SSBO. Cumulative across the prepareRender() calls of the
		 * frame, so entries staged for earlier targets (render-to-textures) stay valid. */
		if ( !m_instanceTransforms.updateVideoMemory() )
		{
			Tracer::error(ClassId, "Unable to update the instance transforms SSBO to the video memory !");
		}

		/* Cache the instance transforms descriptor set for the current frame-in-flight, consumed by the render(step)
		 * calls recorded until the next prepareRender(). ⚠️ AFTER the upload: a growth there gives the frame a NEW set
		 * (SceneInstanceTransforms::updateVideoMemory()), and the old one only holds the entries staged before it. */
		const auto frameIndex = m_AVConsoleManager.graphicsRenderer().currentFrameIndex();

		m_preparedInstanceTransformsDS = m_instanceTransforms.descriptorSet(frameIndex);

		if ( !renderListsPopulated )
		{
			return false;
		}

		/* Rebuild the TLAS and RT metadata from RT-specific render lists (no frustum culling).
		 * RT effects cast rays in world space and need ALL scene geometry, not just what's on screen. */
		/* ⚠️ Not from a BAKE: its lists hold one subject, and a TLAS rebuilt from them would carry that subject
		 * alone for the rest of the frame's earlier passes. */
		if ( renderTarget->bakeSubject() == nullptr )
		{
			auto * mutableBindlessSet = bindlessManager.usable() ? &m_bindlessTextureSet : nullptr;
			m_sceneMetaData.rebuild(m_RTOpaqueList, m_RTOpaqueLightedList, mutableBindlessSet, frameIndex, m_frameReadStateIndex, renderTarget->viewMatrices().position(m_frameReadStateIndex));
		}

		return true;
	}

	void
	Scene::renderOpaque (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer, std::span< const Component::AbstractLightEmitter * const > deferredLights, std::span< const Component::AbstractLightEmitter * const > invisibleLights) noexcept
	{
		if ( !m_renderLists[Opaque].empty() )
		{
			auto * mdiBatchBuilder = m_AVConsoleManager.graphicsRenderer().MDIBatchBuilder();
			const auto frameIndex = m_AVConsoleManager.graphicsRenderer().currentFrameIndex();

			/* NOTE: Multi-draw indirect batches what shares everything but the model matrix and draws every other
			 * entry exactly as the loop below, in the list's order (Graphics::MDI::BatchBuilder). */
			if ( mdiBatchBuilder != nullptr && mdiBatchBuilder->isReady() && m_renderLists[Opaque].size() > 1 )
			{
				mdiBatchBuilder->render(m_renderLists[Opaque], renderTarget, commandBuffer, frameIndex, m_preparedReadStateIndex, m_preparedBindlessManager, m_preparedInstanceTransformsDS);
			}
			else
			{
				/* No MDI: Phase 1A tracked render for all objects. */
				RenderableInstance::RenderStateTracker tracker{};

				for ( const auto & renderBatch : m_renderLists[Opaque] | std::views::values )
				{
					renderBatch.renderableInstance()->render(m_preparedReadStateIndex, renderTarget, frameIndex, nullptr, RenderPassType::SimplePass, renderBatch.subGeometryIndex(), renderBatch.worldCoordinates(), commandBuffer, tracker, renderBatch.LODLevel(), m_preparedBindlessManager, m_preparedInstanceTransformsDS);
				}
			}
		}

		if ( m_lightSet.isEnabled() && !m_renderLists[OpaqueLighted].empty() )
		{
			this->renderLightedSelection(renderTarget, m_preparedReadStateIndex, commandBuffer, m_renderLists[OpaqueLighted], m_preparedBindlessManager, m_preparedInstanceTransformsDS, deferredLights, invisibleLights);
		}
	}

	void
	Scene::renderTranslucent (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer, std::span< const Component::AbstractLightEmitter * const > invisibleLights) noexcept
	{
		if ( !m_renderLists[Translucent].empty() )
		{
			const auto frameIndex = m_AVConsoleManager.graphicsRenderer().currentFrameIndex();

			for ( const auto & renderBatch : m_renderLists[Translucent] | std::views::values )
			{
				renderBatch.renderableInstance()->render(m_preparedReadStateIndex, renderTarget, frameIndex, nullptr, RenderPassType::SimplePass, renderBatch.subGeometryIndex(), renderBatch.worldCoordinates(), commandBuffer, renderBatch.LODLevel(), m_preparedBindlessManager, m_preparedInstanceTransformsDS);
			}
		}

		if ( m_lightSet.isEnabled() && !m_renderLists[TranslucentLighted].empty() )
		{
			this->renderLightedSelection(renderTarget, m_preparedReadStateIndex, commandBuffer, m_renderLists[TranslucentLighted], m_preparedBindlessManager, m_preparedInstanceTransformsDS, {}, invisibleLights);
		}
	}

	void
	Scene::renderTranslucentGB (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer, std::span< const Component::AbstractLightEmitter * const > invisibleLights) noexcept
	{
		if ( !m_renderLists[TranslucentGB].empty() )
		{
			const auto frameIndex = m_AVConsoleManager.graphicsRenderer().currentFrameIndex();

			for ( const auto & renderBatch : m_renderLists[TranslucentGB] | std::views::values )
			{
				renderBatch.renderableInstance()->render(m_preparedReadStateIndex, renderTarget, frameIndex, nullptr, RenderPassType::SimplePass, renderBatch.subGeometryIndex(), renderBatch.worldCoordinates(), commandBuffer, renderBatch.LODLevel(), m_preparedBindlessManager, m_preparedInstanceTransformsDS);
			}
		}

		if ( m_lightSet.isEnabled() && !m_renderLists[TranslucentGBLighted].empty() )
		{
			this->renderLightedSelection(renderTarget, m_preparedReadStateIndex, commandBuffer, m_renderLists[TranslucentGBLighted], m_preparedBindlessManager, m_preparedInstanceTransformsDS, {}, invisibleLights);
		}
	}

	bool
	Scene::hasTranslucentGBObjects () const noexcept
	{
		return !m_renderLists[TranslucentGB].empty() || !m_renderLists[TranslucentGBLighted].empty();
	}

	void
	Scene::renderTBNSpace (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer) noexcept
	{
		const uint32_t readStateIndex = m_frameReadStateIndex;

		auto & renderer = m_AVConsoleManager.graphicsRenderer();

		/* Scene visual components (background, ground, sea). */
		for ( const auto & component : m_sceneVisualComponents )
		{
			if ( component == nullptr )
			{
				continue;
			}

			const auto renderableInstance = component->getRenderableInstance();

			if ( renderableInstance == nullptr || !renderableInstance->isDisplayTBNSpaceEnabled() )
			{
				continue;
			}

			/* Ensure TBN programs are generated (may not exist if flag was enabled after initial setup). */
			if ( !renderableInstance->getReadyForTBNSpace(renderTarget, renderer) )
			{
				continue;
			}

			const auto layerCount = renderableInstance->renderable()->layerCount();

			for ( uint32_t layerIndex = 0; layerIndex < layerCount; layerIndex++ )
			{
				renderableInstance->renderTBNSpace(readStateIndex, renderTarget, layerIndex, nullptr, commandBuffer);
			}
		}

		/* Static entities. */
		{
			const Base::MutexLock lock{m_staticEntitiesAccess};

			for ( const auto & staticEntity : std::ranges::views::values(m_staticEntities) )
			{
				if ( !staticEntity->isPublishedRenderable(readStateIndex) )
				{
					continue;
				}

				const auto & worldCoordinates = staticEntity->getWorldCoordinatesStateForRendering(readStateIndex);

				staticEntity->forEachComponent([&] (const Component::Abstract & component) {
					const auto renderableInstance = component.getRenderableInstance();

					if ( renderableInstance == nullptr || !renderableInstance->isDisplayTBNSpaceEnabled() )
					{
						return;
					}

					/* Ensure TBN programs are generated. */
					if ( !renderableInstance->getReadyForTBNSpace(renderTarget, renderer) )
					{
						return;
					}

					const auto layerCount = renderableInstance->renderable()->layerCount();

					for ( uint32_t layerIndex = 0; layerIndex < layerCount; layerIndex++ )
					{
						renderableInstance->renderTBNSpace(readStateIndex, renderTarget, layerIndex, &worldCoordinates, commandBuffer);
					}
				});
			}
		}

		/* Scene node tree. */
		{
			const Base::MutexLock lock{m_sceneNodesAccess};

			NodeCrawler< const Node > crawler{m_rootNode};

			while ( crawler.fetchNextNode() )
			{
				const auto & currentNode = crawler.currentNode();

				if ( !currentNode->isPublishedRenderable(readStateIndex) )
				{
					continue;
				}

				const auto & worldCoordinates = currentNode->getWorldCoordinatesStateForRendering(readStateIndex);

				currentNode->forEachComponent([&] (const Component::Abstract & component) {
					const auto renderableInstance = component.getRenderableInstance();

					if ( renderableInstance == nullptr || !renderableInstance->isDisplayTBNSpaceEnabled() )
					{
						return;
					}

					/* Ensure TBN programs are generated. */
					if ( !renderableInstance->getReadyForTBNSpace(renderTarget, renderer) )
					{
						return;
					}

					const auto layerCount = renderableInstance->renderable()->layerCount();

					for ( uint32_t layerIndex = 0; layerIndex < layerCount; layerIndex++ )
					{
						renderableInstance->renderTBNSpace(readStateIndex, renderTarget, layerIndex, &worldCoordinates, commandBuffer);
					}
				});
			}
		}
	}

	void
	Scene::publishStateForRendering () noexcept
	{
		/* NOTE: The logic thread's own slot: never the one the render thread latched, never the middle one. */
		const uint32_t nextTarget = m_writeSlot;

		/* State synchronisation measurement: announced BEFORE the first byte of the slot is written. */
		m_slotWriteGenerations[nextTarget].fetch_add(1, std::memory_order_seq_cst);

		/* Synchronize static entities: only those that changed since they were last in the three slots, or change at every
		 * cycle. An entity leaves the list once each slot holds its state (StaticEntity::publishAndRest()): the slots do not
		 * come round in turn, a slot the renderer keeps may miss several publications.
		 * NOTE: Collected again: what the application changed since processLogics() is published in this same slot.
		 * NOTE: Lock order: the static entity list, then each entity's component list (as the render loops). */
		{
			const Base::MutexLock lock{m_staticEntitiesAccess};

			this->collectRequestedStaticEntities();

			std::erase_if(m_activeStaticEntities, [this, nextTarget] (const std::shared_ptr< StaticEntity > & staticEntity) {
				return staticEntity->publishAndRest(nextTarget, m_staticDrawTable);
			});
		}

		/* The removed ones no frame holds any more, outside the lock of the entities. */
		m_staticDrawTable.releaseForgotten();
		this->releaseRemovedNodes();

		/* Synchronize scene nodes. */
		{
			NodeCrawler< Node > crawler{m_rootNode};

			while ( crawler.fetchNextNode() )
			{
				crawler.currentNode()->publishStateForRendering(nextTarget);
			}
		}

		/* The background, the ground and the sea belong to no entity: nothing above reached them. Without it, their flipbooks
		 * (the waves of a sea) stay on their first frame. */
		for ( const auto & component : m_sceneVisualComponents )
		{
			if ( component != nullptr )
			{
				component->publishStateForRendering(nextTarget);
			}
		}

		/* The main directional light of the slot, AFTER the entities: the record is that light's own publication. */
		m_lightSet.publishStateForRendering(nextTarget);

		/* Synchronize render targets. */
		{
			this->forEachRenderToShadowMap([&nextTarget] (const auto & renderTarget){
			   renderTarget->viewMatrices().publishStateForRendering(nextTarget);
			});

			this->forEachRenderToTexture([&nextTarget] (const auto & renderTarget){
				renderTarget->viewMatrices().publishStateForRendering(nextTarget);
			});

			this->forEachRenderToView([&nextTarget] (const auto & renderTarget){
				renderTarget->viewMatrices().publishStateForRendering(nextTarget);
			});
		}

		/* The highlighted entities' extents (the selection outline's scissor), taken on this thread with each entity.
		 * clear() keeps the slot's capacity; nothing is allocated while the set is empty. */
		{
			auto & highlights = m_publishedHighlights[nextTarget];

			highlights.clear();

			for ( const auto & entity : this->highlightedEntities() )
			{
				highlights.push_back({entity, entity->getWorldRenderBoundingBox()});
			}
		}

		/* The temporal discontinuities so far (graphics doc 13-12 § 43): the lights' emission steps are
		 * collected here, on this thread, once per publication; the scene's own and the light set's counters are
		 * monotonic, so is their sum, and the renderer compares the slot's value with its previous frame's. */
		m_lightSet.takeEmissionSteps();

		*std::next(m_publishedTemporalDiscontinuityEpochs.begin(), static_cast< std::ptrdiff_t >(nextTarget)) = m_temporalDiscontinuityEpoch.load(std::memory_order_relaxed) + m_lightSet.temporalDiscontinuityEvents();

		/* NOTE: Publish the written slot as the middle one and take back the previous middle to write the next tick.
		 * The release half orders every write above before the render thread's acquiring exchange. */
		m_writeSlot = m_publishedSlot.exchange(nextTarget | FreshPublication, std::memory_order_acq_rel) & PublishedSlotMask;

		m_publicationCount.fetch_add(1, std::memory_order_seq_cst);
	}

	void
	Scene::registerSceneVisualComponents () noexcept
	{
		if ( m_backgroundResource != nullptr )
		{
			m_sceneVisualComponents[0] = std::make_unique< Component::Visual >("Background", *m_rootNode, m_backgroundResource, Graphics::RenderableInstance::Lighting::Unlit);

			/* NOTE: Disables lighting model and shadows on the background.
			 * The skybox should not cast or receive shadows. */
			const auto renderableInstance = m_sceneVisualComponents[0]->getRenderableInstance();
			renderableInstance->setUseInfinityView(true);
			renderableInstance->disableDepthTest(true);
			renderableInstance->disableDepthWrite(true);
			renderableInstance->disableShadowCasting();
			renderableInstance->disableShadowReceiving();
		}

		if ( m_groundLevelRenderable != nullptr )
		{
			m_sceneVisualComponents[1] = std::make_unique< Component::Visual >("SceneGround", *m_rootNode, m_groundLevelRenderable, Graphics::RenderableInstance::Lighting::Lit);

			const auto renderableInstance = m_sceneVisualComponents[1]->getRenderableInstance();
			renderableInstance->disableLightDistanceCheck();
			renderableInstance->enableDisplayTBNSpace(false);

			/* The ground's detail window (a terrain on a mesh-shading device): drawn where the CDLOD leaves its hole.
			 * Out of the ray-tracing lists — the terrain's own ray-tracing proxy already covers that ground. */
			if ( const auto detail = m_groundLevel != nullptr ? m_groundLevel->detailRenderable() : nullptr; detail != nullptr )
			{
				m_sceneVisualComponents[GroundDetailVisualIndex] = std::make_unique< Component::Visual >("SceneGroundDetail", *m_rootNode, detail, Graphics::RenderableInstance::Lighting::Lit);

				const auto detailInstance = m_sceneVisualComponents[GroundDetailVisualIndex]->getRenderableInstance();
				detailInstance->disableLightDistanceCheck();
				detailInstance->enableDisplayTBNSpace(false);
				detailInstance->disableRayTracing();
			}
		}

		if ( m_seaLevelRenderable != nullptr )
		{
			m_sceneVisualComponents[2] = std::make_unique< Component::Visual >("SeaLevel", *m_rootNode, m_seaLevelRenderable, Graphics::RenderableInstance::Lighting::Lit);

			const auto renderableInstance = m_sceneVisualComponents[2]->getRenderableInstance();
			renderableInstance->disableLightDistanceCheck();
			renderableInstance->enableDisplayTBNSpace(false);

			/* ⚠️ A water surface does not block the sun: the light goes through it and lights the seabed, which the
			 * grab-pass transmission then shows. Casting shadows, the sea left the whole seabed in its own shadow —
			 * ambient only, so dark that no water colour could make a shallow lagoon look clear (water-world,
			 * 2026-09-28). The sea only ever shadows what lies under it, so nothing above the water loses a shadow. */
			renderableInstance->disableShadowCasting();

			/* The scene's setting, applied every time the sea's instance is (re)created (setSeaLevelPunctualLighting()). */
			renderableInstance->setPunctualLightingEnabled(m_seaLevelPunctualLighting.load(std::memory_order_acquire));
		}
	}

	[[nodiscard]]
	uint32_t
	Scene::selectLODLevel (float distance, float objectRadius) const noexcept
	{
		if ( m_currentViewDistance <= 0.0F || distance <= 0.0F || objectRadius <= 0.0F )
		{
			return 0U;
		}

		/* Screen-space coverage: how large the object appears relative to the viewport.
		 * screenSize ∝ objectRadius / distance. When screenSize is large, use LOD 0.
		 * As screenSize shrinks, increase LOD level.
		 *
		 * LODLevel = clamp(MaxLODLevels - screenSize / threshold, 0, MaxLODLevels-1)
		 * where threshold defines the coverage at which LOD 0 transitions to LOD 1. */
		const auto screenSize = objectRadius / distance;
		const auto LODf = static_cast< float >(Renderable::MaxLODLevels) * (static_cast< float >(1) - (screenSize / m_LODScreenCoverageThreshold));

		if ( LODf <= 0.0F )
		{
			return 0U;
		}

		return std::min(static_cast< uint32_t >(LODf), Renderable::MaxLODLevels - 1);
	}

	uint32_t
	Scene::selectViewLODLevel (const ViewLODRequest & request) const noexcept
	{
		if ( request.distance <= 0.0F || request.objectRadius <= 0.0F || request.levelCount <= 1 )
		{
			return 0U;
		}

		const auto screenSize = request.objectRadius / request.distance;

		/* Past the foreground, the size counts for less and less as it shrinks. */
		const auto countedSize = screenSize * Graphics::distanceDetailShare({.nearness = screenSize / ForegroundScreenSize, .level = request.perceptualQualityFactor});

		/* The first change stays where selectLODLevel() has it: three quarters of the setting. */
		const auto ratio = (m_LODScreenCoverageThreshold * 0.75F) / countedSize;

		if ( !std::isfinite(ratio) || ratio <= 1.0F )
		{
			return 0U;
		}

		/* One more level each time the object is half as large: 1 from a ratio of 1, 2 from 2, 3 from 4... */
		return std::min(static_cast< uint32_t >(std::ilogb(ratio)) + 1U, request.levelCount - 1U);
	}

	uint32_t
	Scene::viewLODLevel (const RenderableInstance::Abstract & renderableInstance, float objectRadius, float distance, float LODDistance) const noexcept
	{
		const auto levelCount = renderableInstance.renderable()->levelOfDetailCount();
		const auto shadowOnlyCount = renderableInstance.shadowOnlyLevelOfDetailCount();
		const auto viewLevelCount = levelCount > shadowOnlyCount ? levelCount - shadowOnlyCount : 1U;

		/* The ladder of the setting near the camera, then one more level at each doubling of the distance: that ladder ends at
		 * its last level a few tens of metres away, for a tree. */
		const auto level = std::max(this->selectLODLevel(distance, objectRadius), this->selectViewLODLevel({
			.distance = LODDistance,
			.objectRadius = objectRadius,
			.levelCount = viewLevelCount,
			.perceptualQualityFactor = m_currentPerceptualQualityFactor
		}));

		/* The levels the instance keeps for its shadow are never seen. */
		return shadowOnlyCount > 0 ? std::min(level, viewLevelCount - 1U) : level;
	}

	void
	Scene::accumulateRenderStatistics (const RenderBatch::List & renderList, RenderListStatistics & statistics) noexcept
	{
		for ( const auto & batch : std::ranges::views::values(renderList) )
		{
			const auto & renderableInstance = batch.renderableInstance();

			if ( renderableInstance == nullptr )
			{
				continue;
			}

			const auto level = std::min(batch.LODLevel(), Geometry::MaxLODLevels - 1);
			const auto instances = static_cast< uint64_t >(renderableInstance->drawnInstanceCount());

			statistics.batches[level] += 1;
			statistics.instances[level] += instances;

			const auto * renderable = renderableInstance->renderable();

			if ( renderable == nullptr )
			{
				continue;
			}

			const auto * geometry = renderable->geometry(batch.LODLevel());

			if ( geometry == nullptr )
			{
				continue;
			}

			statistics.triangles[level] += static_cast< uint64_t >(geometry->subGeometryRange(batch.subGeometryIndex())[1] / 3) * instances;
		}
	}

	Scene::RenderListStatistics
	Scene::viewRenderStatistics () const noexcept
	{
		const Base::MutexLock lock{m_renderStatisticsAccess};

		return m_viewRenderStatistics;
	}

	Scene::RenderListStatistics
	Scene::shadowRenderStatistics () const noexcept
	{
		const Base::MutexLock lock{m_renderStatisticsAccess};

		return m_shadowRenderStatistics;
	}

	bool
	Scene::checkRenderableInstanceForShadowCasting (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const std::shared_ptr< RenderableInstance::Abstract > & renderableInstance) const noexcept
	{
		/* NOTE: Skip instances that have shadow casting disabled, and the bake-only ones (never in a shadow map). */
		if ( renderableInstance->isShadowCastingDisabled() || renderableInstance->isBakeOnly() )
		{
			return true; // Continue (skip this instance)
		}

		/* Check whether the renderable instance is ready for shadow casting. */
		if ( renderableInstance->isReadyToCastShadows(renderTarget, m_AVConsoleManager.graphicsRenderer()) )
		{
			return false; // Render
		}

		/* If it still unloaded. */
		if ( !renderableInstance->renderable()->isReadyForInstantiation() )
		{
			return true; // Continue
		}

		const auto & renderer = m_AVConsoleManager.graphicsRenderer();

		/* A shadow-casting program of this instance could not be generated for this target: it casts no shadow there and
		 * is not prepared again (what lifts it: isRefusedForShadowCasting()). */
		if ( renderableInstance->isRefusedForShadowCasting(renderTarget, renderer) )
		{
			return true; // Continue
		}

		if ( this->getRenderableInstanceReadyForShadowCasting(renderableInstance, renderTarget) )
		{
			return false; // Render
		}

		/* NOTE: A program that could not be generated refused the instance for this target, and no more: it keeps being
		 * rendered, its component is not removed. Anything else that keeps it from getting ready (a structural failure:
		 * no renderable, GPU resources that cannot be created) marks it as broken. */
		/* cppcheck-suppress knownConditionTrueFalse ; getRenderableInstanceReadyForShadowCasting() above may refuse it for this target. */
		if ( !renderableInstance->isRefusedForShadowCasting(renderTarget, renderer) )
		{
			std::stringstream ss;
			ss << "Unable to get ready the renderable instance (Renderable:" << renderableInstance->renderable()->name() << "') for shadow casting with render-target '" << renderTarget->id() << "'";

			renderableInstance->setBroken(ss.str());
		}

		return true; // Continue
	}

	bool
	Scene::populateShadowCastingRenderList (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t readStateIndex, uint32_t cascadeIndex) noexcept
	{
		/* NOTE: Clean the render list before. */
		m_renderLists[Shadows].clear();

		/* ⚠️ [DOUBLE-BUFFERING] Published render state, like the main render list. Harmless today for
		 * a static light (a classic shadow target's own frame is written only when the light moves,
		 * and a CSM target short-circuits both tests below), but the no-argument overloads are the
		 * LIVE logic state and have no business being read from the render thread. */
		const auto & cameraPosition = renderTarget->viewMatrices().position(readStateIndex);
		/* NOTE: The far plane of the FRAME's render state: the logic thread rewrites the live one (a cascaded shadow map: at every cycle). */
		const auto viewDistance = renderTarget->viewMatrices().farPlane(readStateIndex);
		const auto isCascaded = renderTarget->isCascadedShadowMap();

		/* ⚠️⚠️ The CASTER VOLUME, never the frustum: the cast pass clamps depth, so a caster between the light
		 * and the near plane still occludes and must stay in the list (Graphics::Frustum::shadowCasterVolume()).
		 * A cascaded map culls each pass to ITS cascade: it used to take every caster of the scene into one
		 * multiview pass that rasterised each of them into all the cascades (57.8 ms of GPU on `terrain`). */
		const auto casterVolume = renderTarget->viewMatrices().frustum(readStateIndex, isCascaded ? cascadeIndex : 0).shadowCasterVolume();

		/* ⚠️⚠️ A CSM shadow map has NO meaningful camera position, so the distance test below must
		 * not be applied to it — it emptied the map completely and was the third independent reason
		 * a CSM light produced no shadow at all.
		 * For every other target the "camera" is the light itself and the test is sound. A CSM
		 * target inherits its coordinates from the light ENTITY (DirectionalLight::move() only
		 * re-anchors the classic map), while its cascades are fitted to the MAIN CAMERA's frustum:
		 * the two have nothing to do with each other. Measured on reflexion-debug: the sun entity
		 * sits at (457, 762, 457), i.e. 999 m from the scene, against a viewDistance of 500 m
		 * derived from the camera — so EVERY caster failed `distance > viewDistance` and the map
		 * was rendered empty, frame after frame.
		 * The volume test, on the other hand, IS applied to a CSM target — to the caster volume of
		 * the cascade this pass renders (2026-09-24). */

		/* The VIEWER, for the per-instance shadow casting distance (RenderableInstance::setShadowCastingDistance()):
		 * a caster far from the camera is dropped whatever the light's own frame. Published render state. */
		const auto mainRenderTarget = m_AVConsoleManager.graphicsRenderer().mainRenderTarget();
		const auto & viewerPosition = mainRenderTarget != nullptr ?
			mainRenderTarget->viewMatrices().position(readStateIndex) :
			cameraPosition;

		/* How much detail the viewer can see: the frame's own level, latched before its first pass. */
		const auto perceptualQualityFactor = mainRenderTarget != nullptr ? mainRenderTarget->viewMatrices().perceptualQualityFactor() : 1.0F;

		/* A cascaded map keeps, for each cascade, only the casters whose shadow can land on ITS receivers (see
		 * CascadeReceiverSlice): the cascade volumes overlap, the receiver slices do not. */
		std::optional< CascadeReceiverSlice > receiverSlice;

		if ( isCascaded && mainRenderTarget != nullptr )
		{
			const auto & cascadedViewMatrices = static_cast< const ViewMatricesCascadedUBO & >(renderTarget->viewMatrices());
			const auto & mainViewMatrices = mainRenderTarget->viewMatrices();

			/* The receivers of cascade c: view depth in [split(c - 1) - band(c - 1), split(c)], the band being the
			 * cross-fade the shader applies at the end of cascade c - 1 (Saphir::LightGenerator). */
			float sliceNear = 0.0F;

			if ( cascadeIndex > 0 )
			{
				const auto previousEnd = cascadedViewMatrices.splitDistance(readStateIndex, cascadeIndex - 1);
				const auto previousStart = cascadeIndex > 1 ? cascadedViewMatrices.splitDistance(readStateIndex, cascadeIndex - 2) : 0.0F;

				sliceNear = previousEnd - ((previousEnd - previousStart) * m_cascadeBlendRatio);
			}

			/* The camera's forward axis: -Z of its frame, i.e. minus the third column of the inverse view matrix. */
			const auto cameraFrame = mainViewMatrices.viewMatrix(readStateIndex, false, 0).inverse();
			const auto cameraForward = -Vector< 3, float >{cameraFrame[8], cameraFrame[9], cameraFrame[10]}.normalized();

			receiverSlice.emplace(
				mainViewMatrices.frustum(readStateIndex, 0),
				viewerPosition,
				cameraForward,
				sliceNear,
				cascadedViewMatrices.splitDistance(readStateIndex, cascadeIndex),
				cascadeIndex + 1 >= cascadedViewMatrices.cascadeCount(),
				cascadedViewMatrices.lightDirection(readStateIndex)
			);
		}

		for ( const auto & component : m_sceneVisualComponents )
		{
			if ( component == nullptr )
			{
				continue;
			}

			const auto renderableInstance = component->getRenderableInstance();

			if ( renderableInstance == nullptr )
			{
				continue;
			}

			if ( this->checkRenderableInstanceForShadowCasting(renderTarget, renderableInstance) )
			{
				continue;
			}

			this->insertIntoShadowCastingRenderList(renderableInstance, nullptr, 0.0F, 0.0F, perceptualQualityFactor);
		}

		/* One entity: the tests that depend on it alone come first, before any of its instances.
		 * NOTE: A cubemap skips the volume test (its 6 faces cover all directions); a CSM skips the distance test
		 * (see the note at the top) but culls to the cascade of this pass. */
		const auto isCubemap = renderTarget->isCubemap();

		const auto castsFrom = [&] (DrawCandidate & candidate, AbstractEntity::RenderExtentKind kind, const Space3D::AACuboid< float > & box, const Vector< 3, float > & position) noexcept {
			candidate.distance = Vector< 3, float >::distance(cameraPosition, position);

			if ( ( !isCascaded && candidate.distance > viewDistance ) || ( !isCubemap && !isSeenBy(casterVolume, kind, box, position) ) )
			{
				return false;
			}

			/* NOTE: An entity without a measurable render box is kept (conservative), as the volume test does. */
			if ( receiverSlice.has_value() && kind == AbstractEntity::RenderExtentKind::RenderBox && !receiverSlice->isReachedBy(box) )
			{
				return false;
			}

			candidate.viewerDistance = Vector< 3, float >::distance(viewerPosition, position);

			return true;
		};

		/* The boxes of the octree's sectors and of the table's blocks: the caster volume, the light's range for a cubemap. */
		const auto castsFromBox = [&] (const Space3D::AACuboid< float > & box) noexcept {
			return isCubemap ? isWithinReach(box, cameraPosition, viewDistance) : casterVolume.isSeeing(box);
		};

		/* An instance the VIEWER does not draw at its distance casts no shadow either: whatever replaces it there
		 * (an imposter, an HLOD proxy) casts its own. Until 2026-10-29 only the view lists honoured the draw
		 * distance range, and a city's buildings cast twice — the detailed meshes AND their proxies, at every
		 * distance (Windows-PA: 3773 shadow batches from an aerial pose). */
		const auto castingOf = [] (const StaticDrawTable::InstanceRow & instance, const DrawCandidate & candidate) noexcept {
			if ( !instance.castsShadows )
			{
				return Interest::None;
			}

			return instance.isBeyondShadowCastingDistance(candidate.viewerDistance) || instance.isOutsideDrawDistanceRange(candidate.viewerDistance) ? Interest::Prepare : Interest::Draw;
		};

		auto & preparedCasters = m_staticDrawTable.preparedInstances(targetState(*renderTarget, m_AVConsoleManager.graphicsRenderer()));

		this->gatherRenderingCandidates(castsFromBox, m_renderingCandidates);

		for ( const auto & node : m_renderingCandidates )
		{
			selectEntity(*node, readStateIndex, castsFrom, m_drawCandidates);
		}

		for ( const auto & staticEntity : m_staticDrawTable.liveEntities() )
		{
			selectEntity(*staticEntity, readStateIndex, castsFrom, m_drawCandidates);
		}

		selectSettledEntities(m_staticDrawTable, preparedCasters, castsFromBox, castsFrom, castingOf, m_drawCandidates);

		/* NOTE: The particles emitters are left out: they cast from their own world box, in their own pass below. */
		drawCandidates(m_drawCandidates, m_staticDrawTable, preparedCasters, false, castingOf, [&] (const std::shared_ptr< RenderableInstance::Abstract > & renderableInstance) {
			return this->checkRenderableInstanceForShadowCasting(renderTarget, renderableInstance);
		}, [&] (const std::shared_ptr< RenderableInstance::Abstract > & renderableInstance, const DrawCandidate & candidate) {
			this->insertIntoShadowCastingRenderList(renderableInstance, candidate.worldCoordinates, candidate.distance, LODDistance(*renderableInstance, *candidate.extent, viewerPosition, candidate.viewerDistance), perceptualQualityFactor);
		});

		m_renderingCandidates.clear();

		/* The particles emitters cast from their live particles' WORLD box, as they are seen (populateRenderLists()):
		 * culled on the node, a smoke column lost its shadow with its node out of the caster volume, and an emitter with
		 * no live particle was drawn with 0 instances (the Debug "No instance count", ~200 per smoke grenade). */
		{
			this->snapshotParticlesEmitters();

			const Space3D::Sphere< float > lightRange{viewDistance, cameraPosition};

			for ( const auto & emitter : m_particlesEmittersSnapshot )
			{
				const auto & entity = emitter->parentEntity();

				if ( !entity.isPublishedRenderable(readStateIndex) )
				{
					continue;
				}

				const auto renderableInstance = emitter->getRenderableInstance();

				if ( renderableInstance == nullptr || this->checkRenderableInstanceForShadowCasting(renderTarget, renderableInstance) )
				{
					continue;
				}

				const auto & bounds = emitter->worldBoundsStateForRendering(readStateIndex);

				if ( !bounds.isValid() || emitter->activeParticleCount() == 0 )
				{
					continue;
				}

				const auto centre = bounds.centroid();
				const auto distance = Vector< 3, float >::distance(cameraPosition, centre);

				if ( !isCascaded && distance > viewDistance )
				{
					continue;
				}

				if ( renderTarget->isCubemap() ? !Space3D::isColliding(bounds, lightRange) : !casterVolume.isSeeing(bounds) )
				{
					continue;
				}

				if ( receiverSlice.has_value() && !receiverSlice->isReachedBy(bounds) )
				{
					continue;
				}

				if ( StaticDrawTable::InstanceRow::of(*renderableInstance).isBeyondShadowCastingDistance(Vector< 3, float >::distance(viewerPosition, centre)) )
				{
					continue;
				}

				const auto & worldCoordinates = entity.getWorldCoordinatesStateForRendering(readStateIndex);

				this->insertIntoShadowCastingRenderList(renderableInstance, &worldCoordinates, distance, Vector< 3, float >::distance(viewerPosition, centre), perceptualQualityFactor);
			}

			/* NOTE: The references go now: the emitters belong to their entities. */
			m_particlesEmittersSnapshot.clear();
		}

		/* Return true if something can be rendered. */
		return !m_renderLists[Shadows].empty();
	}

	void
	Scene::gatherEveryNode (std::vector< std::shared_ptr< AbstractEntity > > & candidates) const noexcept
	{
		/* NOTE: The logic thread adds and removes nodes. */
		const Base::MutexLock lock{m_sceneNodesAccess};

		NodeCrawler< Node > crawler{m_rootNode};

		while ( crawler.fetchNextNode() )
		{
			candidates.emplace_back(crawler.currentNode());
		}
	}

	void
	Scene::snapshotParticlesEmitters () noexcept
	{
		m_particlesEmittersSnapshot.clear();

		const Base::MutexLock lock{m_particlesEmittersAccess};

		std::erase_if(m_particlesEmitters, [] (const auto & emitter) {
			return emitter.expired();
		});

		for ( const auto & weakEmitter : m_particlesEmitters )
		{
			if ( auto emitter = weakEmitter.lock() )
			{
				m_particlesEmittersSnapshot.emplace_back(std::move(emitter));
			}
		}
	}

	void
	Scene::insertIntoShadowCastingRenderList (const std::shared_ptr< RenderableInstance::Abstract > & renderableInstance, const CartesianFrame< float > * worldCoordinates, float distance, float viewerDistance, float perceptualQualityFactor) noexcept
	{
		/* This is a raw pointer to the renderable interface. */
		const auto * renderable = renderableInstance->renderable();

		if constexpr ( IsDebug )
		{
			if ( renderable == nullptr )
			{
				Tracer::error(ClassId, "The renderable interface pointer is a null !");

				return;
			}

			/* NOTE: Check whether the renderable is ready to draw.
			 * Only done in debug mode because a renderable instance ready to
			 * render implies the renderable is ready to draw. */
			if ( !renderable->isReadyForInstantiation() )
			{
				Tracer::error(ClassId, "The renderable interface is not ready !");

				return;
			}
		}

		/* ⚠️ The LOD here is chosen from the distance to the LIGHT, not to the camera: `distance` is
		 * measured against the SHADOW TARGET's position by the caller (see populateShadowCastingRenderList).
		 * Shadow LOD and colour LOD are therefore selected from different distances BY CONSTRUCTION —
		 * this comment used to claim the opposite ("same as main rendering"), which it never was.
		 * ⚠️ selectLODLevel() also reads m_currentViewDistance, which populateRenderLists() writes and
		 * which the shadow pass reads BEFORE it on the first frame of a scene (Renderer::renderFrame
		 * runs renderShadowMaps() before prepareRender()): the very first shadow list of a scene is
		 * built against the previous scene's leftover. It only guards a `> 0` test today. */
		const auto objectRadius = worldRadius(*renderable, worldCoordinates);
		/* Then the ladder of the VIEWER, as the model itself (insertIntoRenderLists()): a shadow far from the eye is as coarse as
		 * what casts it, and the one at its feet never changes with the motion of the camera. */
		auto LODLevel = std::max(this->selectLODLevel(distance, objectRadius), this->selectViewLODLevel({
			.distance = viewerDistance,
			.objectRadius = objectRadius,
			.levelCount = renderable->levelOfDetailCount(),
			.perceptualQualityFactor = perceptualQualityFactor
		}));

		/* A coarser shadow on request (RenderableInstance::Abstract::setShadowLevelOfDetailBias()), down to the
		 * coarsest level the renderable HOLDS — which can be past the view ladder (Renderable::MaxLODLevels). */
		if ( const auto bias = renderableInstance->shadowLevelOfDetailBias(); bias > 0 )
		{
			const auto coarsestLevel = std::max(renderable->levelOfDetailCount(), 1U) - 1U;

			LODLevel = std::max(LODLevel, std::min(LODLevel + bias, coarsestLevel));
		}

		const auto layerCount = renderable->layerCount();

		for ( uint32_t layerIndex = 0; layerIndex < layerCount; layerIndex++ )
		{
			RenderBatch::create(m_renderLists[Shadows], distance, renderableInstance, worldCoordinates, layerIndex, LODLevel);
		}
	}

	bool
	Scene::checkRenderableInstanceForRendering (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const std::shared_ptr< RenderableInstance::Abstract > & renderableInstance) noexcept
	{
		/* Excluded from THIS target (probe self-inclusion fix): a reflective subject must not
		 * be rendered into its own probe — inception feedback otherwise. */
		if ( renderTarget->isExcludedFromRendering(renderableInstance.get()) )
		{
			return true; // Continue
		}

		/* A BAKE target draws ONE subject and nothing else: an imposter atlas, an asset thumbnail,
		 * an icon. The offscreen pass renders the whole scene, so without this the atlas of a tree
		 * would carry the ground, the sky and the neighbours. Filtered HERE, while the render lists
		 * are populated, rather than at each draw site: the MDI batches and the lighted selections
		 * are built from these lists and inherit the restriction for free. */
		if ( renderTarget->isRejectedByBakeSubject(renderableInstance.get()) )
		{
			return true; // Continue
		}

		/* And the other way round: a bake-only instance (an imposter's rotated copies) shows in its own bake and
		 * nowhere else — the view, the probes and the TLAS never see it. */
		if ( renderableInstance->isBakeOnly() && renderTarget->bakeSubject() != renderableInstance.get() )
		{
			return true; // Continue
		}

		/* AUTO-exclusion (probe self-sampling): an instance whose material SAMPLES the render
		 * target being populated must never be rendered into it, whether or not the caller
		 * registered it in the manual exclusion list above. Sampling an image that is
		 * simultaneously the pass's color attachment is undefined behavior everywhere and a
		 * hard GPU fault on Apple Silicon: measured on basic-scenery, the feedback draw
		 * triggered a GPU recovery that discarded every in-flight command buffer
		 * (kIOGPUCommandBufferCallbackErrorInnocentVictim) and lost the device. Only texture
		 * render targets can be sampled: the renderType() test keeps the cost off the main
		 * view/shadow hot paths, asTexture() resolves the TextureInterface subobject. */
		if ( const auto renderTargetType = renderTarget->renderType(); renderTargetType == RenderTargetType::Texture || renderTargetType == RenderTargetType::Cubemap )
		{
			const auto & renderable = *renderableInstance->renderable();

			/* NOTE: Nothing of a renderable is read before its publication: a pool worker may still be adding its layers.
			 * It is not drawn before it either. */
			if ( !renderable.isReadyForInstantiation() )
			{
				return true; // Continue
			}

			if ( const auto * targetTexture = std::as_const(*renderTarget).asTexture() )
			{
				const auto layerCount = renderable.layerCount();

				for ( uint32_t layerIndex = 0; layerIndex < layerCount; ++layerIndex )
				{
					const auto * material = renderable.material(layerIndex);

					if ( material != nullptr && material->samplesTexture(targetTexture) )
					{
						return true; // Continue
					}
				}
			}
		}

		/* ⚠️ A pulled-vertex instance (a path, a beam) is built from its entry in the instance-transforms SSBO, which a
		 * cubemap target does not read: it is ABSENT from it. Skipped here, before any program generation — refused by
		 * the vertex stage, the instance was marked broken and removed from the scene. */
		if ( renderTarget->isCubemap() && renderableInstance->isPulledVertexInstance() )
		{
			return true; // Continue
		}

		/* Check whether the renderable instance is ready for shadow casting. */
		if ( renderableInstance->isReadyToRender(renderTarget, m_AVConsoleManager.graphicsRenderer(), m_AVConsoleManager.graphicsRenderer().isShadowMapsEnabled()) )
		{
			return false; // Render
		}

		/* If it still unloaded. */
		if ( !renderableInstance->renderable()->isReadyForInstantiation() )
		{
			return true; // Continue
		}

		const auto & renderer = m_AVConsoleManager.graphicsRenderer();

		/* A rendering program of this instance could not be generated for this target: it is not drawn there and is not
		 * prepared again (what lifts it: isRefusedForRendering()). The other targets keep it. */
		if ( renderableInstance->isRefusedForRendering(renderTarget, renderer) )
		{
			return true; // Continue
		}

		if ( this->getRenderableInstanceReadyForRendering(renderableInstance, renderTarget) )
		{
			return false; // Render
		}

		/* NOTE: A program that could not be generated refused the instance for this target, and no more (see the shadow
		 * list). Anything else that keeps it from getting ready marks it as broken: its component is removed. */
		if ( !renderableInstance->isRefusedForRendering(renderTarget, renderer) )
		{
			std::stringstream ss;
			ss << "Unable to get ready the renderable instance (Renderable:" << renderableInstance->renderable()->name() << "') for rendering with render-target '" << renderTarget->id() << "'";

			renderableInstance->setBroken(ss.str());
		}

		return true; // Continue
	}

	bool
	Scene::populateRenderLists (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t readStateIndex) noexcept
	{
		/* NOTE: Clean render lists before. */
		m_renderLists[Opaque].clear();
		m_renderLists[Translucent].clear();
		m_renderLists[OpaqueLighted].clear();
		m_renderLists[TranslucentLighted].clear();
		m_renderLists[TranslucentGB].clear();
		m_renderLists[TranslucentGBLighted].clear();

		/* RT render lists: all opaque geometry without frustum culling, distance-only.
		 * Only populated when ray tracing is active on the device. */
		const auto RTEnabled = m_sceneMetaData.isRayTracingEnabled();

		if ( RTEnabled )
		{
			m_RTOpaqueList.clear();
			m_RTOpaqueLightedList.clear();
		}

		/* ⚠️ [DOUBLE-BUFFERING] These MUST come from the published render state, never from the
		 * no-argument overloads: those serve the LIVE logic state, which the logic thread rewrites
		 * every tick (ViewMatrices2DUBO::updateViewCoordinates() → m_logicState.frustum.update()).
		 * Reading them here culled entities in and out of the frame on a torn frustum — visible ONLY
		 * while the camera moved, because a parked camera rewrites byte-identical data. That is the
		 * very artefact the two-state system exists to remove, reintroduced at the culling site.
		 * The comment this replaced ("the camera position doesn't move during calculation") was true
		 * of the render thread and false across the thread boundary. */
		const auto & cameraPosition = renderTarget->viewMatrices().position(readStateIndex);
		const auto & frustum = renderTarget->viewMatrices().frustum(readStateIndex, 0);
		/* NOTE: The far plane of the FRAME's render state: the logic thread rewrites the live one (a cascaded shadow map: at every cycle). */
		const auto viewDistance = renderTarget->viewMatrices().farPlane(readStateIndex);

		/* NOTE: Only the primary view target advances the per-instance model matrix history
		 * (motion vectors) — once per rendered frame, render-to-textures excluded. */
		const bool advanceModelHistory = renderTarget->renderType() == RenderTargetType::View;

		/* Store view distance for LOD computation in insertIntoRenderLists(). */
		m_currentViewDistance = viewDistance;
		/* The primary view alone moves with the eye: a probe or a screen keeps its models. */
		m_currentPerceptualQualityFactor = advanceModelHistory ? renderTarget->viewMatrices().perceptualQualityFactor() : 1.0F;

		for ( const auto & component : m_sceneVisualComponents )
		{
			if ( component == nullptr )
			{
				continue;
			}

			const auto renderableInstance = component->getRenderableInstance();

			if ( renderableInstance == nullptr )
			{
				continue;
			}

			if ( this->checkRenderableInstanceForRendering(renderTarget, renderableInstance) )
			{
				continue;
			}

			/* NOTE: Scene visual is the skybox or the ground, frustum culling step is not relevant here. */

			/* RT list: scene visuals (ground) are always included (distance 0).
			 * ONE batch per renderable — per-sub-geometry materials are resolved in the
			 * RT trace shader via materialIndices[geometryIndex] (multi-geometry BLAS).
			 * The renderable is included if ANY of its layers is opaque or alpha-test.
			 *
			 * ⚠️ EXCEPT THE BACKGROUND. The sky is a backdrop, not geometry: it is drawn as a
			 * huge mesh enclosing the scene, so putting it in the TLAS walls the world in and
			 * NO ray can ever escape. Every ray-traced effect reads a miss as "the sky is
			 * visible in that direction" — the GI turns it into sky light, the reflections into
			 * an environment sample — and an enclosing shell silently turns that into "blocked"
			 * everywhere. Measured before this exclusion (Sponza, gallery): the ray-outcome
			 * visualization was ENTIRELY red, i.e. every single ray hit the skybox shell beyond
			 * the bounce range and contributed nothing, which is why shadows were pitch black. */
			if ( RTEnabled && component != m_sceneVisualComponents[BackgroundVisualIndex] && !renderableInstance->isRayTracingDisabled() )
			{
				const auto * renderable = renderableInstance->renderable();

				if ( renderable != nullptr )
				{
					const auto layerCount = renderable->layerCount();
					bool rtVisible = false;

					for ( uint32_t layer = 0; layer < layerCount; ++layer )
					{
						const auto * layerMaterial = renderable->material(layer);

						if ( layerMaterial != nullptr && (layerMaterial->isOpaque() || layerMaterial->isAlphaTest()) )
						{
							rtVisible = true;
							break;
						}
					}

					if ( rtVisible )
					{
						const auto isLighted = m_lightSet.isEnabled() && renderableInstance->isLightingEnabled();

						RenderBatch::create(
							isLighted ? m_RTOpaqueLightedList : m_RTOpaqueList,
							0.0F,
							renderableInstance,
							nullptr,
							0
						);
					}
				}
			}

			this->insertIntoRenderLists(renderableInstance, nullptr, 0.0F, 0.0F, cameraPosition, advanceModelHistory);
		}

		const auto isCubemap = renderTarget->isCubemap();

		auto & preparedInstances = m_staticDrawTable.preparedInstances(targetState(*renderTarget, m_AVConsoleManager.graphicsRenderer()));

		const auto isRefused = [&] (const std::shared_ptr< RenderableInstance::Abstract > & renderableInstance) {
			return this->checkRenderableInstanceForRendering(renderTarget, renderableInstance);
		};

		/* The raster lists: distance and frustum culling of the ENTITY before any of its instances is visited, then
		 * the instance's own draw range (mesh vs imposter).
		 * ⚠️ Sprites are culled like everything else since Aug 2026. They used to be exempt on the node branch only,
		 * because their volume was the flat quad at Z=0, which ignores the billboard rotation done in the vertex
		 * shader. SpriteResource now returns the SWEPT volume instead, which is rotation-invariant. */
		{
			const auto draws = [&] (DrawCandidate & candidate, AbstractEntity::RenderExtentKind kind, const Space3D::AACuboid< float > & box, const Vector< 3, float > & position) noexcept {
				candidate.distance = Vector< 3, float >::distance(cameraPosition, position);

				return candidate.distance <= viewDistance && ( isCubemap || isSeenBy(frustum, kind, box, position) );
			};

			const auto drawsBox = [&] (const Space3D::AACuboid< float > & box) noexcept {
				return isCubemap ? isWithinReach(box, cameraPosition, viewDistance) : frustum.isSeeing(box);
			};

			const auto drawingOf = [] (const StaticDrawTable::InstanceRow & instance, const DrawCandidate & candidate) noexcept {
				return instance.isOutsideDrawDistanceRange(candidate.distance) ? Interest::Prepare : Interest::Draw;
			};

			this->gatherRenderingCandidates(drawsBox, m_renderingCandidates);

			for ( const auto & node : m_renderingCandidates )
			{
				selectEntity(*node, readStateIndex, draws, m_drawCandidates);
			}

			for ( const auto & staticEntity : m_staticDrawTable.liveEntities() )
			{
				selectEntity(*staticEntity, readStateIndex, draws, m_drawCandidates);
			}

			selectSettledEntities(m_staticDrawTable, preparedInstances, drawsBox, draws, drawingOf, m_drawCandidates);

			/* NOTE: The particles emitters are left out: they are culled on their own world box, in their own pass below. */
			drawCandidates(m_drawCandidates, m_staticDrawTable, preparedInstances, false, drawingOf, isRefused, [&] (const std::shared_ptr< RenderableInstance::Abstract > & renderableInstance, const DrawCandidate & candidate) {
				this->insertIntoRenderLists(renderableInstance, candidate.worldCoordinates, candidate.distance, LODDistance(*renderableInstance, *candidate.extent, cameraPosition, candidate.distance), cameraPosition, advanceModelHistory);
			});
		}

		/* The RT list: ONE batch per renderable. Per-sub-geometry materials are looked up by the RT trace shader via
		 * materialIndices[geometryIndex] (multi-geometry BLAS). Distance-only culling, no frustum: a reflection or a
		 * bounce reaches what the camera does not see. */
		if ( RTEnabled )
		{
			const auto traces = [&] (DrawCandidate & candidate, AbstractEntity::RenderExtentKind /*kind*/, const Space3D::AACuboid< float > & /*box*/, const Vector< 3, float > & position) noexcept {
				candidate.distance = Vector< 3, float >::distance(cameraPosition, position);

				return candidate.distance <= m_TLASDistance;
			};

			const auto tracesBox = [&] (const Space3D::AACuboid< float > & box) noexcept {
				return isWithinReach(box, cameraPosition, m_TLASDistance);
			};

			const auto tracingOf = [] (const StaticDrawTable::InstanceRow & instance, const DrawCandidate & candidate) noexcept {
				return instance.isRayTraced && !instance.isBeyondDrawDistance(candidate.distance) ? Interest::Draw : Interest::Prepare;
			};

			this->gatherRenderingCandidates(tracesBox, m_renderingCandidates);

			for ( const auto & node : m_renderingCandidates )
			{
				selectEntity(*node, readStateIndex, traces, m_drawCandidates);
			}

			for ( const auto & staticEntity : m_staticDrawTable.liveEntities() )
			{
				selectEntity(*staticEntity, readStateIndex, traces, m_drawCandidates);
			}

			selectSettledEntities(m_staticDrawTable, preparedInstances, tracesBox, traces, tracingOf, m_drawCandidates);

			drawCandidates(m_drawCandidates, m_staticDrawTable, preparedInstances, true, tracingOf, isRefused, [&] (const std::shared_ptr< RenderableInstance::Abstract > & renderableInstance, const DrawCandidate & candidate) {
				const auto * renderable = renderableInstance->renderable();

				if ( renderable == nullptr )
				{
					return;
				}

				const auto layerCount = renderable->layerCount();

				for ( uint32_t layer = 0; layer < layerCount; ++layer )
				{
					const auto * layerMaterial = renderable->material(layer);

					if ( layerMaterial != nullptr && (layerMaterial->isOpaque() || layerMaterial->isAlphaTest()) )
					{
						const auto isLighted = m_lightSet.isEnabled() && renderableInstance->isLightingEnabled();

						RenderBatch::create(isLighted ? m_RTOpaqueLightedList : m_RTOpaqueList, candidate.distance, renderableInstance, candidate.worldCoordinates, 0);

						return;
					}
				}
			});
		}

		m_renderingCandidates.clear();

		/* The particles emitters: culled on their live particles' WORLD box, never on their node's extent. The particles
		 * drift away from the node (a smoke trail left behind a moving missile): culled on the node, an emitter vanished
		 * with the node out of view while its particles filled the screen (owner, 2026-10-24: "the display disappears
		 * with the camera angle"). No live particle, no box: not drawn (the Debug "No instance count" of a draw of 0). */
		{
			this->snapshotParticlesEmitters();

			const Space3D::Sphere< float > viewRange{viewDistance, cameraPosition};

			for ( const auto & emitter : m_particlesEmittersSnapshot )
			{
				const auto & entity = emitter->parentEntity();

				if ( !entity.isPublishedRenderable(readStateIndex) )
				{
					continue;
				}

				const auto renderableInstance = emitter->getRenderableInstance();

				if ( renderableInstance == nullptr || this->checkRenderableInstanceForRendering(renderTarget, renderableInstance) )
				{
					continue;
				}

				const auto & bounds = emitter->worldBoundsStateForRendering(readStateIndex);

				/* NOTE: The live count is the logic's own (not published per render state): a box published a cycle
				 * earlier may outlive the last particle. */
				if ( !bounds.isValid() || emitter->activeParticleCount() == 0 )
				{
					continue;
				}

				if ( renderTarget->isCubemap() ? !Space3D::isColliding(bounds, viewRange) : !frustum.isSeeing(bounds) )
				{
					continue;
				}

				const auto distance = Vector< 3, float >::distance(cameraPosition, bounds.centroid());

				if ( renderableInstance->isOutsideDrawDistanceRange(distance) )
				{
					continue;
				}

				const auto & worldCoordinates = entity.getWorldCoordinatesStateForRendering(readStateIndex);

				this->insertIntoRenderLists(renderableInstance, &worldCoordinates, distance, distance, cameraPosition, advanceModelHistory);
			}

			/* NOTE: The references go now: the emitters belong to their entities. */
			m_particlesEmittersSnapshot.clear();
		}

		/* Return true if something can be rendered. */
		constexpr std::array< uint32_t, 6 > objectTypes{Opaque, Translucent, OpaqueLighted, TranslucentLighted, TranslucentGB, TranslucentGBLighted};

		return std::ranges::any_of(objectTypes, [&] (uint32_t objectType) {
			return !m_renderLists[objectType].empty();
		});
	}

	void
	Scene::insertIntoRenderLists (const std::shared_ptr< RenderableInstance::Abstract > & renderableInstance, const CartesianFrame< float > * worldCoordinates, float distance, float LODDistance, const Vector< 3, float > & cameraPosition, bool advanceModelHistory) noexcept
	{
		/* This is a raw pointer to the renderable interface. */
		const auto * renderable = renderableInstance->renderable();

		if constexpr ( IsDebug )
		{
			if ( renderable == nullptr )
			{
				Tracer::error(ClassId, "The renderable interface pointer is a null !");

				return;
			}

			/* NOTE: Check whether the renderable is ready to draw.
			 * Only done in debug mode because a renderable instance ready to
			 * render implies the renderable is ready to draw. */
			if ( !renderable->isReadyForInstantiation() )
			{
				Tracer::error(ClassId, "The renderable interface is not ready !");

				return;
			}
		}

		/* Stage the instance transforms SSBO entry (non-instanced path only; instanced
		 * renderables carry their model matrices in a VBO). The instance retains its
		 * frame-linear slot for the draws recorded until the next prepareRender(). */
		if ( !renderableInstance->useModelVertexBufferObject() )
		{
			renderableInstance->stageInstanceTransforms(m_instanceTransforms, worldCoordinates, cameraPosition, m_frameReadStateIndex, advanceModelHistory);
		}

		/* A hidden, empty or debug-drawn path: staged (the debug overlay reads that copy), but no draw of collapsed vertices. */
		if ( !renderableInstance->isDrawnInScene(m_frameReadStateIndex) )
		{
			return;
		}

		/* Compute LOD level from screen-space coverage (distance + object size).
		 * LOD 0 = full detail (large on screen), MaxLODLevels-1 = minimum detail (small on screen). */
		const auto LODLevel = this->viewLODLevel(*renderableInstance, worldRadius(*renderable, worldCoordinates), distance, LODDistance);
		const auto isLighted = m_lightSet.isEnabled() && renderableInstance->isLightingEnabled();
		auto & opaqueList = isLighted ? m_renderLists[OpaqueLighted] : m_renderLists[Opaque];
		auto & grabPassList = isLighted ? m_renderLists[TranslucentGBLighted] : m_renderLists[TranslucentGB];
		auto & translucentList = isLighted ? m_renderLists[TranslucentLighted] : m_renderLists[Translucent];
		const auto layerCount = renderable->layerCount();

		/* One layer may be drawn coarser than the others, down to the coarsest level the renderable holds. */
		const auto layerBias = renderableInstance->layerLevelOfDetailBias();
		const auto biasedLODLevel = layerBias.levels == 0 ? LODLevel : std::max(LODLevel, std::min(LODLevel + layerBias.levels, std::max(renderable->levelOfDetailCount(), 1U) - 1U));

		for ( uint32_t layerIndex = 0; layerIndex < layerCount; layerIndex++ )
		{
			const auto isOpaque = renderable->isOpaque(layerIndex);
			const auto needsGrabPass = renderable->requiresGrabPass(layerIndex);
			const auto layerLODLevel = layerIndex == layerBias.layerIndex ? biasedLODLevel : LODLevel;

			if ( isOpaque )
			{
				/* Objects with special rendering flags are order-dependent and must keep distance sorting.
				 * State-sorted key only for standard opaques without special depth/display flags. */
				const bool isSpecial = renderable->isSprite()
					|| renderableInstance->isDepthTestDisabled()
					|| renderableInstance->isDepthWriteDisabled()
					|| renderableInstance->isUsingInfinityView();

				if ( isSpecial )
				{
					RenderBatch::create(opaqueList, distance, renderableInstance, worldCoordinates, layerIndex, layerLODLevel);
				}
				else
				{
					RenderBatch::createStateSorted(opaqueList, distance, renderableInstance, worldCoordinates, layerIndex, layerLODLevel);
				}
			}
			else if ( needsGrabPass )
			{
				RenderBatch::createBackToFront(grabPassList, distance, renderableInstance, worldCoordinates, layerIndex, layerLODLevel);
			}
			else
			{
				RenderBatch::createBackToFront(translucentList, distance, renderableInstance, worldCoordinates, layerIndex, layerLODLevel);
			}
		}
	}

	void
	Scene::renderLightedSelection (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t readStateIndex, const Vulkan::CommandBuffer & commandBuffer, const RenderBatch::List & renderBatches, const BindlessTextureManager * bindlessTexturesManager, const Vulkan::DescriptorSet * sceneTransformsDS, std::span< const Component::AbstractLightEmitter * const > deferredLights, std::span< const Component::AbstractLightEmitter * const > invisibleLights) const noexcept
	{
		/* State tracker for redundant bind elimination (lighted list is state-sorted). */
		RenderableInstance::RenderStateTracker tracker{};

		/* NOTE: Check global shadow mapping setting from the renderer. */
		const bool shadowMapsEnabled = m_AVConsoleManager.graphicsRenderer().isShadowMapsEnabled();
		/* The frame in flight being recorded: selects each material's descriptor set. */
		const auto frameIndex = m_AVConsoleManager.graphicsRenderer().currentFrameIndex();

		/* Snapshot the light lists ONCE per call. The light-set mutex guards the CONTAINERS
		 * (LightSet::add()/remove() from another thread), not the lights: a light's frame state
		 * arrives through the two-state contract, and a shared_ptr copy keeps it alive for the
		 * whole recording. ⚠️ This used to lock PER RENDER BATCH around the ambient and every
		 * light pass, i.e. the mutex was held while command buffers were recorded (with the
		 * validation layers on, most of the frame) — and the logic thread, which takes the same
		 * mutex every tick, waited behind it. Never hold a shared mutex while recording. */
		std::vector< std::shared_ptr< Component::DirectionalLight > > directionalLights;
		std::vector< std::shared_ptr< Component::PointLight > > pointLights;
		std::vector< std::shared_ptr< Component::SpotLight > > spotLights;
		std::vector< std::shared_ptr< Component::LineLight > > lineLights;

		/* Only the ENABLED lights are copied: a switched-off light draws nothing, and the batches below no longer walk
		 * it (owner, 2026-10-28: 5800 street lamps, out by day, were walked by every batch — 14 million tests a frame,
		 * the render thread at 100 %). */
		const auto copyEnabled = [readStateIndex] (const auto & source, auto & destination) {
			destination.reserve(source.size());

			for ( const auto & light : source )
			{
				/* The frame's state, not the live flag (AbstractLightEmitter::publishedEnabled()). */
				if ( light->publishedEnabled(readStateIndex) )
				{
					destination.emplace_back(light);
				}
			}
		};

		{
			const Base::MutexLock lock{m_lightSet.mutex()};

			copyEnabled(m_lightSet.directionalLights(), directionalLights);
			copyEnabled(m_lightSet.pointLights(), pointLights);
			copyEnabled(m_lightSet.spotLights(), spotLights);
			copyEnabled(m_lightSet.lineLights(), lineLights);
		}

		/* The skips decided ONCE per call, outside the lock, instead of two binary searches per light per batch: a light
		 * whose reach misses the target's frustum lights no visible pixel, whatever the material
		 * (Graphics::DeferredLightResolve::invisibleLights()), and the resolve's lights are skipped by the batches whose
		 * material publishes the deferred-lighting bit (Material::Interface::deferredLightingEligible()). Each kind ends
		 * as two lists: every light left, and the part of it the resolve does not shade. */
		const auto partition = [deferredLights, invisibleLights] (auto & lights, auto & forwardOnly) {
			std::erase_if(lights, [invisibleLights] (const auto & light) {
				return std::ranges::binary_search(invisibleLights, static_cast< const Component::AbstractLightEmitter * >(light.get()));
			});

			/* No resolve this call (a translucent list, a frame without one): no batch reads the second list. */
			if ( deferredLights.empty() )
			{
				return;
			}

			forwardOnly.reserve(lights.size());

			for ( const auto & light : lights )
			{
				if ( !std::ranges::binary_search(deferredLights, static_cast< const Component::AbstractLightEmitter * >(light.get())) )
				{
					forwardOnly.emplace_back(light);
				}
			}
		};

		std::vector< std::shared_ptr< Component::PointLight > > forwardPointLights;
		std::vector< std::shared_ptr< Component::SpotLight > > forwardSpotLights;

		partition(pointLights, forwardPointLights);
		partition(spotLights, forwardSpotLights);

		/* For all objects. */
		for ( const auto & renderBatch : renderBatches | std::views::values )
		{
			/* Ambient pass. */
			renderBatch.renderableInstance()->render(readStateIndex, renderTarget, frameIndex, nullptr, RenderPassType::AmbientPass, renderBatch.subGeometryIndex(), renderBatch.worldCoordinates(), commandBuffer, tracker, renderBatch.LODLevel(), bindlessTexturesManager, sceneTransformsDS);

			/* Instance world bounding sphere, computed once for the per-light culling
			 * below. Lights are tested against the whole instance VOLUME, not just its
			 * center point: a large instance (e.g. a ground) must be lit by any light
			 * whose range overlaps it, not only by lights reaching its exact center. */
			const auto * batchCoordinates = renderBatch.worldCoordinates();

			Space3D::Sphere< float > instanceWorldSphere;

			if ( batchCoordinates != nullptr )
			{
				const auto & localSphere = renderBatch.renderableInstance()->renderable()->visibleBoundingSphere();
				const auto & scale = batchCoordinates->scalingFactor();
				const auto worldRadius = localSphere.radius() * std::max({scale[0], scale[1], scale[2]});

				instanceWorldSphere = Base::Math::Space3D::Sphere< float >{worldRadius, batchCoordinates->position()};
			}

			/* The deferred resolve shades this batch's unshadowed point and spot lights when its material publishes the
			 * deferred-lighting bit (Material::Interface::deferredLightingEligible()): their forward passes are skipped. */
			bool batchLightsDeferred = false;

			if ( !deferredLights.empty() )
			{
				const auto * batchMaterial = renderBatch.renderableInstance()->renderable()->material(renderBatch.subGeometryIndex());

				batchLightsDeferred = batchMaterial != nullptr && batchMaterial->deferredLightingEligible();
			}

			/* Loop through all directional lights. */
			for ( const auto & light : directionalLights )
			{
				const auto & instance = renderBatch.renderableInstance();

				/* NOTE: Use shadow pass type if the light has shadow casting enabled and the instance supports shadows.
				 * CSM uses a specialized pass type for cascaded shadow map sampling.
				 * Also check the global shadow mapping setting from the renderer. */
				const bool useShadow = shadowMapsEnabled && light->isShadowCastingEnabled() && light->hasShadowDescriptorSet() && instance->isShadowReceivingEnabled();
				/* NOTE: A cascaded light never projects its colour, its shadow drawn or not. The two are mutually exclusive
				 * by contract (docs/shadow-mapping.md): the projection is addressed by the one light-space matrix of the
				 * classic shadow map, and a cascaded light has none (no coverage), so the pass with the shadow and the pass
				 * without it must agree. */
				const bool useColorProjection = light->publishedColorProjection(readStateIndex) && !light->usesCSM();

				auto passType = RenderPassType::None;

				if ( useShadow && useColorProjection )
				{
					passType = RenderPassType::DirectionalLightPassFull;
				}
				else if ( useShadow )
				{
					passType = light->usesCSM() ? RenderPassType::DirectionalLightPassCSM : RenderPassType::DirectionalLightPassShadowMap;
				}
				else if ( useColorProjection )
				{
					passType = RenderPassType::DirectionalLightPassColorMap;
				}
				else
				{
					passType = RenderPassType::DirectionalLightPass;
				}

				instance->render(readStateIndex, renderTarget, frameIndex, light.get(), passType, renderBatch.subGeometryIndex(), renderBatch.worldCoordinates(), commandBuffer, tracker, renderBatch.LODLevel(), bindlessTexturesManager, sceneTransformsDS);
			}

			/* An instance kept out of the punctual lights (RenderableInstance::Abstract::setPunctualLightingEnabled()): the
			 * directional lights above are its only light passes. */
			if ( renderBatch.renderableInstance()->isPunctualLightingDisabled() )
			{
				continue;
			}

			/* Loop through all point lights. */
			for ( const auto & light : batchLightsDeferred ? forwardPointLights : pointLights )
			{
				const auto & instance = renderBatch.renderableInstance();

				/* NOTE: If a light distance check is needed. Test against the instance
				 * world bounding sphere (sphere-vs-sphere), not just its center point. */
				if ( instance->isLightDistanceCheckEnabled() && batchCoordinates != nullptr && !light->touch(instanceWorldSphere, readStateIndex) )
				{
					continue;
				}

				/* NOTE: Select the render pass type based on shadow and color projection state. */
				const bool useShadow = shadowMapsEnabled && light->isShadowCastingEnabled() && light->hasShadowDescriptorSet() && instance->isShadowReceivingEnabled();
				const bool useColorProjection = light->publishedColorProjection(readStateIndex);

				auto passType = RenderPassType::None;

				if ( useShadow && useColorProjection )
				{
					passType = RenderPassType::PointLightPassFull;
				}
				else if ( useShadow )
				{
					passType = RenderPassType::PointLightPassShadowMap;
				}
				else if ( useColorProjection )
				{
					passType = RenderPassType::PointLightPassColorMap;
				}
				else
				{
					passType = RenderPassType::PointLightPass;
				}

				instance->render(readStateIndex, renderTarget, frameIndex, light.get(), passType, renderBatch.subGeometryIndex(), renderBatch.worldCoordinates(), commandBuffer, tracker, renderBatch.LODLevel(), bindlessTexturesManager, sceneTransformsDS);
			}

			/* Loop through all spotlights. */
			for ( const auto & light : batchLightsDeferred ? forwardSpotLights : spotLights )
			{
				const auto & instance = renderBatch.renderableInstance();

				/* NOTE: If a light distance check is needed. Test against the instance
				 * world bounding sphere (sphere-vs-sphere), not just its center point. */
				if ( instance->isLightDistanceCheckEnabled() && batchCoordinates != nullptr && !light->touch(instanceWorldSphere, readStateIndex) )
				{
					continue;
				}

				/* NOTE: Select the render pass type based on shadow and color projection state. */
				const bool useShadow = shadowMapsEnabled && light->isShadowCastingEnabled() && light->hasShadowDescriptorSet() && instance->isShadowReceivingEnabled();
				const bool useColorProjection = light->publishedColorProjection(readStateIndex);

				auto passType = RenderPassType::None;

				if ( useShadow && useColorProjection )
				{
					passType = RenderPassType::SpotLightPassFull;
				}
				else if ( useShadow )
				{
					passType = RenderPassType::SpotLightPassShadowMap;
				}
				else if ( useColorProjection )
				{
					passType = RenderPassType::SpotLightPassColorMap;
				}
				else
				{
					passType = RenderPassType::SpotLightPass;
				}

				renderBatch.renderableInstance()->render(readStateIndex, renderTarget, frameIndex, light.get(), passType, renderBatch.subGeometryIndex(), renderBatch.worldCoordinates(), commandBuffer, tracker, renderBatch.LODLevel(), bindlessTexturesManager, sceneTransformsDS);
			}

			/* Loop through all line lights: one pass, no shadow nor colour projection (first pass, owner 2026-09-30). */
			for ( const auto & light : lineLights )
			{
				/* No descriptor set: the LTC tables could not be created (Renderer::LTCTables()) — nothing to bind. */
				if ( light->descriptorSet(false) == nullptr )
				{
					continue;
				}

				const auto & instance = renderBatch.renderableInstance();

				/* The reach, tested against the instance's bounding sphere (distance to the polyline). */
				if ( instance->isLightDistanceCheckEnabled() && batchCoordinates != nullptr && !light->touch(instanceWorldSphere, readStateIndex) )
				{
					continue;
				}

				instance->render(readStateIndex, renderTarget, frameIndex, light.get(), RenderPassType::LineLightPass, renderBatch.subGeometryIndex(), renderBatch.worldCoordinates(), commandBuffer, tracker, renderBatch.LODLevel(), bindlessTexturesManager, sceneTransformsDS);
			}
		}

/*#ifdef DEBUG
		if ( tracker.totalDrawCalls > 1 )
		{
			TraceInfo{ClassId} << "[MDI-1A] Lighted: " << tracker.totalDrawCalls << " draws, saved "
				<< tracker.savedPipelineBinds << " pipeline, "
				<< tracker.savedGeometryBinds << " geometry, "
				<< tracker.savedMaterialBinds << " material binds";
		}
#endif*/
	}

	void
	Scene::forEachRenderableInstance (const std::function< void (const std::shared_ptr< RenderableInstance::Abstract > & renderableInstance) > & function) const noexcept
	{
		/* ⚠️ The instances are GATHERED under the locks and handed to the function with no lock held: the function may
		 * generate programs and create pipelines (initializeRenderTarget()), and holding the scene's static-entity and
		 * node locks, or an entity's components lock, across that stalled the logic thread (2026-10-03, macOS). */
		std::vector< std::shared_ptr< RenderableInstance::Abstract > > instances;

		for ( const auto & visualComponent : m_sceneVisualComponents )
		{
			if ( visualComponent == nullptr )
			{
				continue;
			}

			const auto renderableInstance = visualComponent->getRenderableInstance();

			if ( renderableInstance == nullptr )
			{
				Tracer::error(ClassId, "The scene visual renderable instance pointer is null !");

				continue;
			}

			instances.emplace_back(renderableInstance);
		}

		/* Check renderable objects from scene static entities. */
		{
			const Base::MutexLock lock{m_staticEntitiesAccess};

			for ( const auto & staticEntity : std::ranges::views::values(m_staticEntities) )
			{
				/* Go through each entity component to update visuals.
				 * NOTE: Every entity is visited: AbstractEntity::isRenderable() belongs to the thread that changes the
				 * entity's components, this walk runs on its caller's thread with no frame's render state, and an entity
				 * that draws nothing gives no instance. */
				staticEntity->forEachComponent([&instances] (const Component::Abstract & component) {
					if ( auto renderableInstance = component.getRenderableInstance(); renderableInstance != nullptr )
					{
						instances.emplace_back(std::move(renderableInstance));
					}
				});
			}
		}

		/* Check renderable objects from the scene node tree. */
		{
			/* NOTE: Prevent scene node deletion from the logic update thread to crash the rendering. */
			const Base::MutexLock lock{m_sceneNodesAccess};

			NodeCrawler< const Node > crawler{m_rootNode};

			while ( crawler.fetchNextNode() )
			{
				const auto & currentNode = crawler.currentNode();

				/* Go through each entity component to update visuals (every node: see the static entities above). */
				currentNode->forEachComponent([&instances] (const Component::Abstract & component) {
					if ( auto renderableInstance = component.getRenderableInstance(); renderableInstance != nullptr )
					{
						instances.emplace_back(std::move(renderableInstance));
					}
				});
			}
		}

		for ( const auto & renderableInstance : instances )
		{
			function(renderableInstance);
		}
	}

	void
	Scene::initializeRenderTarget (const std::shared_ptr< RenderTarget::Abstract > & renderTarget) noexcept
	{
		if ( renderTarget->renderType() == RenderTargetType::ShadowMap || renderTarget->renderType() == RenderTargetType::ShadowCubemap )
		{
			TraceDebug{ClassId} << "A new shadow map is available " << to_cstring(renderTarget->renderType()) << " ! Updating renderable instances from the scene ...";

			this->forEachRenderableInstance([this, renderTarget] (const std::shared_ptr< RenderableInstance::Abstract > & renderableInstance) {
				/* NOTE: Skip instances that have shadow casting disabled. */
				if ( renderableInstance->isShadowCastingDisabled() )
				{
					return true;
				}

				if ( !this->getRenderableInstanceReadyForShadowCasting(renderableInstance, renderTarget) )
				{
					TraceError{ClassId} << "The initialization of renderable instance '" << renderableInstance->renderable()->name() << "' from shadow map '" << renderTarget->id() << "' has failed !";
				}

				return true;
			});
		}
		else
		{
			TraceDebug{ClassId} << "A new render target is available " << to_cstring(renderTarget->renderType()) << " ! Updating renderable instances from the scene ...";

			this->forEachRenderableInstance([this, renderTarget] (const std::shared_ptr< RenderableInstance::Abstract > & renderableInstance) {
				/* A pulled-vertex instance is absent from a cubemap (see checkRenderableInstanceForRendering()). */
				if ( renderTarget->isCubemap() && renderableInstance->isPulledVertexInstance() )
				{
					return true;
				}

				if ( !this->getRenderableInstanceReadyForRendering(renderableInstance, renderTarget) )
				{
					TraceError{ClassId} << "The initialization of renderable instance '" << renderableInstance->renderable()->name() << "' from render target '" << renderTarget->id() << "' has failed !";
				}

				return true;
			});
		}
	}

	StaticVector< RenderPassType, MaxPassCount >
	Scene::prepareRenderPassTypes (const RenderableInstance::Abstract & renderableInstance, bool shadowMapsEnabled) const noexcept
	{
		const Base::MutexLock lock{m_lightSet.mutex()};

		StaticVector< RenderPassType, MaxPassCount > renderPassTypes;

		if ( !m_lightSet.isEnabled() || !renderableInstance.isLightingEnabled() )
		{
			renderPassTypes.emplace_back(RenderPassType::SimplePass);
		}
		else
		{
			renderPassTypes.emplace_back(RenderPassType::AmbientPass);

			renderPassTypes.emplace_back(RenderPassType::DirectionalLightPass);
			renderPassTypes.emplace_back(RenderPassType::PointLightPass);
			renderPassTypes.emplace_back(RenderPassType::SpotLightPass);
			renderPassTypes.emplace_back(RenderPassType::LineLightPass);

			/* Color projection pass types. */
			renderPassTypes.emplace_back(RenderPassType::DirectionalLightPassColorMap);
			renderPassTypes.emplace_back(RenderPassType::PointLightPassColorMap);
			renderPassTypes.emplace_back(RenderPassType::SpotLightPassColorMap);

			if ( shadowMapsEnabled )
			{
				renderPassTypes.emplace_back(RenderPassType::DirectionalLightPassShadowMap);
				renderPassTypes.emplace_back(RenderPassType::PointLightPassShadowMap);
				renderPassTypes.emplace_back(RenderPassType::SpotLightPassShadowMap);

				/* Cascaded variant: renderLightedSelection() picks it the moment a directional
				 * light was built with the CSM constructor, so the program must exist even
				 * though no light declares CSM at this point — the light set is not what this
				 * list is keyed on.
				 * NOTE: DirectionalLightPassFullCSM is deliberately absent. CSM and colour
				 * projection are mutually exclusive by contract (a per-cascade light-space
				 * position cannot address one projection texture, cf. docs/shadow-mapping.md):
				 * renderLightedSelection() never asks for it. */
				renderPassTypes.emplace_back(RenderPassType::DirectionalLightPassCSM);

				/* Full pass types (shadow + color projection). */
				renderPassTypes.emplace_back(RenderPassType::DirectionalLightPassFull);
				renderPassTypes.emplace_back(RenderPassType::PointLightPassFull);
				renderPassTypes.emplace_back(RenderPassType::SpotLightPassFull);
			}
		}

		return renderPassTypes;
	}

	bool
	Scene::getRenderableInstanceReadyForShadowCasting (const std::shared_ptr< RenderableInstance::Abstract > & renderableInstance, const std::shared_ptr< RenderTarget::Abstract > & renderTarget) const noexcept
	{
		/* If the object is ready to shadow cast, there is nothing more to do! */
		if ( renderableInstance->isReadyToCastShadows(renderTarget, m_AVConsoleManager.graphicsRenderer()) )
		{
			return true;
		}

		/* A previous try to set up the renderable instance for rendering has failed ... */
		if ( renderableInstance->isBroken() )
		{
			return false;
		}

		return renderableInstance->getReadyForShadowCasting(renderTarget, m_AVConsoleManager.graphicsRenderer());
	}

	bool
	Scene::getRenderableInstanceReadyForRendering (const std::shared_ptr< RenderableInstance::Abstract > & renderableInstance, const std::shared_ptr< RenderTarget::Abstract > & renderTarget) noexcept
	{
		/* The environment cubemap can now be fetched from the visual component.
		 * ⚠️ A background may have none (AbstractBackground::environmentCubemap() answers nullptr: a physical sky,
		 * Renderable::DynamicSkyResource): the scene then keeps the one it has, as setBackground() does. Taken
		 * unchecked, the null was dereferenced on the first frame (2026-10-24).
		 * NOTE: Only once the background published itself: this function is also reached for every instance when a
		 * render target appears, the background still loading or not (see Scene::setBackground()). */
		if ( m_environmentCubemap != nullptr && m_backgroundResource != nullptr && m_backgroundResource->isReadyForInstantiation()
			&& m_sceneVisualComponents[0] != nullptr && renderableInstance == m_sceneVisualComponents[0]->getRenderableInstance() )
		{
			if ( auto cubemap = m_backgroundResource->environmentCubemap(); cubemap != nullptr )
			{
				m_environmentCubemap = std::move(cubemap);

				/* Describe the scene's environment cubemap in the bindless set; the manager writes
				 * it to the reserved slot when it syncs the active scene's set. */
				m_bindlessTextureSet.setEnvironmentCubemap(m_environmentCubemap);

				TraceSuccess{ClassId} << "Scene will use environment cubemap '" << m_environmentCubemap->name() << "' !";
			}
		}

		/* NOTE: Read once: another thread switches it. */
		const auto shadowMapsEnabled = m_AVConsoleManager.graphicsRenderer().isShadowMapsEnabled();

		/* If the object is ready to render, there is nothing more to do! */
		if ( renderableInstance->isReadyToRender(renderTarget, m_AVConsoleManager.graphicsRenderer(), shadowMapsEnabled) )
		{
			return true;
		}

		/* A previous try to set up the renderable instance for rendering has failed ... */
		if ( renderableInstance->isBroken() )
		{
			return false;
		}

		/* NOTE: Check how many render passes this renderable instance needs. */
		const auto renderPassTypes = this->prepareRenderPassTypes(*renderableInstance, shadowMapsEnabled);

		if ( renderPassTypes.empty() )
		{
			renderableInstance->setBroken();

			return false;
		}

		if ( !renderableInstance->getReadyForRender(*this, renderTarget, renderPassTypes, m_AVConsoleManager.graphicsRenderer(), shadowMapsEnabled) )
		{
			return false;
		}

		/* CONTENT APPEARED (owner contract for on-demand render targets): this instance just
		 * became renderable — an async load materialized, the scene visibly changed. Every
		 * on-demand target (a "once" probe) is flagged for a re-bake; the app signals its own
		 * specific changes (movements) through setRenderOutOfDate() itself. */
		this->signalOnDemandRenderTargets();

		return true;
	}

	void
	Scene::checkAVConsoleNotification (int notificationCode, const Base::Any & data) noexcept
	{
		switch ( notificationCode )
		{
			case AVConsole::Manager::VideoDeviceAdded :
				TraceDebug{ClassId} << "A new video device is available for the scene.";
				break;

			case AVConsole::Manager::VideoDeviceRemoved :
			{
				const auto * const devicePayload = Base::anyValue< const std::shared_ptr< AVConsole::AbstractVirtualDevice > >(data, ClassId);

				if ( devicePayload == nullptr )
				{
					return;
				}

				const auto & device = *devicePayload;

				if ( auto * const renderTargetPointer = device->asRenderTarget(); renderTargetPointer != nullptr )
				{
					/* NOTE: The aliasing constructor shares the device's ownership: the keys of the three lists are the
					 * same objects they were registered with. */
					const std::shared_ptr< RenderTarget::Abstract > renderTarget{device, renderTargetPointer};

					/* NOTE: If the conversion is successful, renderTarget is not null. Three independent lists: one lock
					 * at a time (never two held together, so no order between them). */
					{
						const Base::MutexLock lock{m_renderToViewAccess};

						m_renderToViews.erase(renderTarget);
					}

					{
						const Base::MutexLock lock{m_renderToTextureAccess};

						m_renderToTextures.erase(renderTarget);
					}

					{
						const Base::MutexLock lock{m_renderToShadowMapAccess};

						m_renderToShadowMaps.erase(renderTarget);
					}
				}

				TraceDebug{ClassId} << "A video device has been removed from the scene.";
			}
				break;

			case AVConsole::Manager::AudioDeviceAdded :
				TraceDebug{ClassId} << "A new audio device is available for the scene.";
				break;

			case AVConsole::Manager::AudioDeviceRemoved :
				TraceDebug{ClassId} << "An audio device has been removed from the scene.";
				break;

			case AVConsole::Manager::RenderToShadowMapAdded :
			case AVConsole::Manager::RenderToTextureAdded :
			case AVConsole::Manager::RenderToViewAdded :
				if ( const auto * const payload = Base::anyValue< std::shared_ptr< RenderTarget::Abstract > >(data, ClassId) )
				{
					this->initializeRenderTarget(*payload);
				}
				break;

			default :
				if constexpr ( ObserverDebugEnabled )
				{
					TraceDebug{ClassId} << "Event #" << notificationCode << " from a master control console ignored.";
				}
				break;
		}
	}
}
