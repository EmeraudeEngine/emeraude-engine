/*
 * src/Scenes/Component/Visual.hpp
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
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"
#include "ObserverTrait.hpp"

/* Local inclusions for usages. */
#include "Animations/SkeletalAnimator.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "Graphics/RenderableInstance/Unique.hpp"
#include "Hash/FNV1a.hpp"
#include "Math/Matrix.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "Math/Vector.hpp"

/* Forward declarations. */
namespace EmEn::Scenes
{
	class AbstractEntity;
}

namespace EmEn::Scenes::Component
{
	/**
	 * @brief Defines a component for the visual part of an entity.
	 * @note [OBS][SHARED-OBSERVER]
	 * @extends EmEn::Scenes::Component::Abstract The base class for each entity component.
	 * @extends EmEn::Base::ObserverTrait This class must dispatch modifications from a renderable instance to the entity.
	 */
	class EMEN_LEAN_API Visual final : public Abstract, public Base::ObserverTrait
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"Visual"};

			/**
			 * @brief Constructs a visual component.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 * @param renderable A reference to a renderable smart pointer.
			 * @param lighting Whether the instance is LIT. ⚠️ Required on purpose: see Graphics::RenderableInstance::Lighting.
			 */
			Visual (const std::string & componentName, const AbstractEntity & parentEntity, const std::shared_ptr< Graphics::Renderable::Abstract > & renderable, Graphics::RenderableInstance::Lighting lighting) noexcept
				: Abstract{componentName, parentEntity},
				m_renderableInterface{renderable},
				m_renderableInstance{std::make_shared< Graphics::RenderableInstance::Unique >(renderable, Graphics::RenderableInstance::lightingFlags(lighting))}
			{
				/* Computed FIRST, subscribed LAST: the renderable notifies its load on a pool worker, and a
				 * notification must never reach an object whose constructor has not returned. A renderable already
				 * published never sends LoadFinished to this new observer: its bounds are final here. */
				const auto publishedBefore = renderable != nullptr && renderable->isReadyForInstantiation();

				this->refreshScaledBounds();

				this->observe(renderable.get());

				/* Until onResourceLoaded(): the end of the load is recorded by its own thread, which cannot ask the entity for
				 * a visit (the entity may be going away meanwhile). */
				m_awaitingRenderable = !publishedBefore && renderable != nullptr;

				/* Check-then-act: published between the two lines above, its notification may have reached nobody. The
				 * logic thread refreshes (processLogics()); recording twice is harmless. */
				if ( !publishedBefore && renderable != nullptr && renderable->isReadyForInstantiation() )
				{
					this->recordResourceLoaded();
				}
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::getRenderableInstance() const */
			[[nodiscard]]
			std::shared_ptr< Graphics::RenderableInstance::Abstract >
			getRenderableInstance () const noexcept override
			{
				return m_renderableInstance;
			}

			/**
			 * @brief Returns the skeletal animator, or nullptr if this visual has no skeletal data.
			 * @return Animations::SkeletalAnimator *
			 */
			[[nodiscard]]
			Animations::SkeletalAnimator *
			skeletalAnimator () noexcept
			{
				return m_skeletalAnimator.get();
			}

			/**
			 * @brief Returns the skeletal animator, to read it.
			 * @return const Animations::SkeletalAnimator * Null as long as there is none.
			 */
			[[nodiscard]]
			const Animations::SkeletalAnimator *
			skeletalAnimator () const noexcept
			{
				return m_skeletalAnimator.get();
			}

			/**
			 * @brief Returns where a joint of the skeleton is, in the frame of the entity: as the mesh is drawn, its scale and the
			 * local transformation of its instance included.
			 * @note LOGIC thread. The pose of the previous logic cycle, until Scene::evaluatePoses() has run.
			 * @param jointIndex The index of the joint in the skeleton: Animations::SkeletalAnimator::findJoint().
			 * @return std::optional< Base::Math::Matrix< 4, float > > Nothing without a skeleton (the mesh may still be loading) or
			 * such a joint.
			 */
			[[nodiscard]]
			std::optional< Base::Math::Matrix< 4, float > > jointPlace (size_t jointIndex) const noexcept;

			/**
			 * @brief Returns where the mesh is: from its own space to the world, its scale and the local transformation of its instance included.
			 * @note LOGIC thread.
			 * @return Base::Math::Matrix< 4, float >
			 */
			[[nodiscard]]
			Base::Math::Matrix< 4, float > meshPlace () const noexcept;

			/** @copydoc EmEn::Scenes::Component::Abstract::getComponentType() */
			[[nodiscard]]
			const char *
			getComponentType () const noexcept override
			{
				return ClassId;
			}

			/**
			 * @brief Returns the unique identifier for this class [Thread-safe].
			 * @return size_t
			 */
			[[nodiscard]]
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(ClassId);
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/**
			 * @copydoc EmEn::Scenes::Component::Abstract::renderBoundingBox() const
			 * @note What is drawn: a material that moves the vertices grows it by its declared maximum.
			 */
			[[nodiscard]]
			const Base::Math::Space3D::AACuboid< float > &
			renderBoundingBox () const noexcept override
			{
				/* Skinned mesh with a live pose: the ANIMATED box (joints + flesh margin,
				 * see updateAnimatedBoundingBox), because the bind-pose box culls whatever
				 * the animation moves outside of it. */
				if ( m_visibleAnimatedBoundingBox.isValid() )
				{
					return m_visibleAnimatedBoundingBox;
				}

				/* A mesh drawn at its uniform scale is bounded at it too (refreshScaledBounds()). */
				if ( m_visibleScaledBoundingBox.isBounded() )
				{
					return m_visibleScaledBoundingBox;
				}

				const auto * renderable = this->publishedRenderable();

				return renderable != nullptr ? renderable->visibleBoundingBox() : NullBoundingBox;
			}

			/**
			 * @copydoc EmEn::Scenes::Component::Abstract::renderBoundingSphere() const
			 * @note What is drawn: a material that moves the vertices grows it by its declared maximum.
			 */
			[[nodiscard]]
			const Base::Math::Space3D::Sphere< float > &
			renderBoundingSphere () const noexcept override
			{
				if ( m_visibleScaledBoundingBox.isBounded() )
				{
					return m_visibleScaledBoundingSphere;
				}

				const auto * renderable = this->publishedRenderable();

				return renderable != nullptr ? renderable->visibleBoundingSphere() : NullBoundingSphere;
			}

			/**
			 * @copydoc EmEn::Scenes::Component::Abstract::localBoundingBox() const
			 * @note The physics is fitted to the geometry: it does not see the displacement of a material (owner, 2026-12-24).
			 */
			[[nodiscard]]
			const Base::Math::Space3D::AACuboid< float > &
			localBoundingBox () const noexcept override
			{
				/* Skinned mesh with a live pose: the ANIMATED box (joints + flesh margin,
				 * see updateAnimatedBoundingBox), because the bind-pose box culls whatever
				 * the animation moves outside of it. */
				if ( m_animatedBoundingBox.isValid() )
				{
					return m_animatedBoundingBox;
				}

				/* A mesh drawn at its uniform scale is bounded at it too (refreshScaledBounds()). */
				if ( m_scaledBoundingBox.isBounded() )
				{
					return m_scaledBoundingBox;
				}

				const auto * renderable = this->publishedRenderable();

				return renderable != nullptr ? renderable->boundingBox() : NullBoundingBox;
			}

			/**
			 * @copydoc EmEn::Scenes::Component::Abstract::localBoundingSphere() const
			 * @note The physics is fitted to the geometry: it does not see the displacement of a material (owner, 2026-12-24).
			 */
			[[nodiscard]]
			const Base::Math::Space3D::Sphere< float > &
			localBoundingSphere () const noexcept override
			{
				if ( m_scaledBoundingBox.isBounded() )
				{
					return m_scaledBoundingSphere;
				}

				const auto * renderable = this->publishedRenderable();

				return renderable != nullptr ? renderable->boundingSphere() : NullBoundingSphere;
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::move() */
			void
			move (const Base::Math::CartesianFrame< float > & /*worldCoordinates*/) noexcept override
			{

			}

			/** @copydoc EmEn::Scenes::Component::Abstract::processLogics() */
			void processLogics (const Scene & scene) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::Component::Abstract::needsPoseEvaluation() const
			 * @note True for a skinned mesh, once its animator exists.
			 */
			[[nodiscard]]
			bool
			needsPoseEvaluation () const noexcept override
			{
				return m_skeletalAnimator != nullptr;
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::evaluatePose()
			 * @note Advances the animator by one logic cycle. */
			void evaluatePose () noexcept override;

			/**
			 * @copydoc EmEn::Scenes::Component::Abstract::needsLogics() const
			 * @note False for a loaded, still visual: a fence, a tree, a wall.
			 */
			[[nodiscard]]
			bool needsLogics () const noexcept override;

			/** @copydoc EmEn::Scenes::Component::Abstract::publishStateForRendering(uint32_t)
			 * @note Publishes the animation time of an animated instance and the pose of a skinned one: the frames draw the
			 * flipbook frame and the pose of the render state they latched. */
			void publishStateForRendering (uint32_t writeStateIndex) noexcept override;

			/** @copydoc EmEn::Scenes::Component::Abstract::shouldBeRemoved() */
			[[nodiscard]]
			bool
			shouldBeRemoved () const noexcept override
			{
				return m_renderableInstance->isBroken();
			}

		private:

			/** @copydoc EmEn::Scenes::Component::Abstract::onSuspend() */
			void onSuspend () noexcept override { }

			/** @copydoc EmEn::Scenes::Component::Abstract::onWakeup() */
			void onWakeup () noexcept override { }

			/** @copydoc EmEn::Animations::AnimatableInterface::playAnimation() */
			bool playAnimation (uint8_t animationID, const Base::Variant & value, size_t cycle) noexcept override;

			/** @copydoc EmEn::Scenes::Component::Abstract::onResourceLoaded() */
			void onResourceLoaded () noexcept override;

			/** @copydoc EmEn::Base::ObserverTrait::onNotification() */
			[[nodiscard]]
			bool onNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept override;

			std::weak_ptr< Graphics::Renderable::Abstract > m_renderableInterface;
			/**
			 * @brief Takes the pose of the bodies of the character, once it was left to fall.
			 * @return bool False when its clips still give its pose.
			 */
			[[nodiscard]]
			bool followRagdoll () noexcept;

			/**
			 * @brief Advances the animation, its feet placed on the ground of the scene.
			 * @pre The animator knows the joints of its skeleton.
			 */
			void updateOnTheGround () noexcept;

			/**
			 * @brief Refreshes the animated bounding box from the animator's joints box and
			 * notifies the entity (ComponentBoundariesModified) so its collision model and its
			 * render box — hence the frustum culling — follow the pose.
			 */
			void updateAnimatedBoundingBox () noexcept;

			/**
			 * @brief Scales the renderable's bounds by the MESH's uniform scale (the unit of its definition, drawn by
			 * RenderableInstance::Abstract::applyLocalTransformation()), so the collision model and the culling
			 * follow what is drawn. Leaves them invalid for a unit scale, a sprite, or a renderable not published yet
			 * (publishedRenderable()).
			 */
			void refreshScaledBounds () noexcept;

			/**
			 * @brief Returns the mesh's uniform scale, 1 for a sprite (whose scale is not drawn, see
			 * RenderableInstance::Abstract::applyLocalTransformation()).
			 * @return float
			 */
			[[nodiscard]]
			float meshScale () const noexcept;

			/**
			 * @brief Returns the renderable once it is PUBLISHED (ready for instantiation), a null pointer before.
			 * @note Its bounding volumes, its scale and its flags are written by the loading thread until then (the
			 * geometry caches its volumes at the end of its own load): reading them earlier is a data race. The
			 * publication is an atomic stored last (Renderable::Abstract::isReadyForInstantiation()).
			 * @return const Graphics::Renderable::Abstract *
			 */
			[[nodiscard]]
			const Graphics::Renderable::Abstract *
			publishedRenderable () const noexcept
			{
				const auto * renderable = m_renderableInstance->renderable();

				return renderable != nullptr && renderable->isReadyForInstantiation() ? renderable : nullptr;
			}

			std::shared_ptr< Graphics::RenderableInstance::Unique > m_renderableInstance;
			std::unique_ptr< Animations::SkeletalAnimator > m_skeletalAnimator;
			/** @brief Bounding box following the animated pose (invalid until the first pose). */
			Base::Math::Space3D::AACuboid< float > m_animatedBoundingBox;
			/** @brief The renderable's bounds at the mesh's uniform scale (invalid at a unit scale). */
			Base::Math::Space3D::AACuboid< float > m_scaledBoundingBox;
			Base::Math::Space3D::Sphere< float > m_scaledBoundingSphere;
			/* The same volumes, grown by the displacement of the materials (Renderable::Abstract::visibleBoundingBox()). */
			Base::Math::Space3D::AACuboid< float > m_visibleAnimatedBoundingBox;
			Base::Math::Space3D::AACuboid< float > m_visibleScaledBoundingBox;
			Base::Math::Space3D::Sphere< float > m_visibleScaledBoundingSphere;
			/** @brief Per-axis flesh margin beyond the joints, measured once on the asset. */
			Base::Math::Vector< 3, float > m_fleshMargin;
			bool m_fleshMarginComputed{false};
			/** @brief The renderable was still loading at the construction and onResourceLoaded() has not run yet. */
			bool m_awaitingRenderable{false};
	};
}
