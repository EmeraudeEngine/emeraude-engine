/*
 * src/Scenes/Component/Visual.cpp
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

#include "Visual.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <vector>

/* Local inclusions. */
#include "Animation/AnimationClip.hpp"
#include "Animation/Skin.hpp"
#include "Animations/AnimationClipResource.hpp"
#include "Animations/GroundFinderInterface.hpp"
#include "BlobTrait.hpp"
#include "Constants.hpp"
#include "Graphics/Renderable/SkeletalDataTrait.hpp"
#include "Math/CartesianFrame.hpp"
#include "Physics/CharacterController.hpp"
#include "Resources/ResourceTrait.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/Component/CharacterController.hpp"
#include "Scenes/Node.hpp"
#include "Scenes/Ragdoll.hpp"
#include "Scenes/Scene.hpp"
#include "Tracer.hpp"

namespace EmEn::Scenes::Component
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Animations;
	using namespace Physics;
	using namespace Graphics;

	namespace
	{
		/**
		 * @brief The ground of a scene, as the physics knows it, for the feet of a character.
		 */
		class SceneGround final : public GroundFinderInterface
		{
			public:

				/**
				 * @brief Constructs the finder.
				 * @param scene A reference to the scene. It outlives the finder.
				 * @param character The entity that stands on the ground: it is no ground for itself.
				 */
				SceneGround (const Scene & scene, const AbstractEntity * character) noexcept
					: m_scene{&scene},
					m_character{character}
				{

				}

				void
				findGround (std::span< const Vector< 3, float > > places, float reach, std::span< std::optional< GroundPoint > > grounds) const noexcept override
				{
					m_scene->groundUnder(places, reach, m_character, grounds);
				}

			private:

				/* NOTE: Both non-owning: they live for the call that evaluates the pose. */
				const Scene * m_scene;
				const AbstractEntity * m_character;
		};
	}

	void
	Visual::onResourceLoaded () noexcept
	{
		m_awaitingRenderable = false;

		/* The renderable's scale and bounds are final, and the entity derives its own extents from them. */
		this->refreshScaledBounds();

		this->notify(ComponentContentModified);
	}

	void
	Visual::processLogics (const Scene & scene) noexcept
	{
		if ( m_renderableInstance->isBroken() )
		{
			return;
		}

		/* The renderable finished loading (recorded by onNotification(), on the loading thread): onResourceLoaded(). */
		this->settleLoadedResource();

		if ( m_renderableInstance->isAnimated() )
		{
			m_renderableInstance->updateFrameIndex(scene.lifetimeMS() - this->parentEntity().birthTime());
		}

		/* Skeletal animation: the animator is created lazily from the renderable. It advances later in the cycle, in
		 * evaluatePose(). */
		if ( const std::shared_ptr< const Renderable::Abstract > renderable = m_skeletalAnimator == nullptr ? m_renderableInterface.lock() : nullptr; renderable != nullptr )
		{
			/* NOTE: The renderable is held for the whole block: skeletalData() points into it. */
			if ( const auto * skeletalData = renderable->skeletalData() )
			{
				if ( skeletalData->hasSkeletalData() )
				{
					m_skeletalAnimator = std::make_unique< SkeletalAnimator >();
					m_skeletalAnimator->setSkeleton(skeletalData->skeletonResource());
					m_skeletalAnimator->setSkin(skeletalData->skin());

					for ( const auto & clip : skeletalData->animationClips() )
					{
						m_skeletalAnimator->addClip(clip);
					}

					m_skeletalAnimator->setSkeletonRig(skeletalData->skeletonRig());

					for ( const auto & blend : skeletalData->gaitBlends() )
					{
						m_skeletalAnimator->addGaitBlend(blend);
					}

					/* Auto-play the clip the content asked for, or the first available one, unless
					 * it asked for the bind pose. ⚠️ Both opt-outs exist because this runs LAZILY,
					 * long after the scene is built: a consumer cannot play or stop an animator
					 * that does not exist yet, so neither "no animation" nor "start on THIS clip"
					 * was a reachable state without the content saying so. */
					if ( !skeletalData->animationClips().empty() && skeletalData->isAutoPlayingFirstClip() )
					{
						const auto & requestedClipName = skeletalData->autoPlayClipName();

						if ( requestedClipName.empty() )
						{
							m_skeletalAnimator->play(skeletalData->animationClips()[0]->clip().name());
						}
						else if ( !m_skeletalAnimator->play(requestedClipName) )
						{
							TraceWarning{ClassId} << "The content asked to start on the clip '" << requestedClipName << "', which this renderable does not carry.";
						}
					}

					/* NOTE: The skinning GPU resources are NOT created here. They belong to the
					 * render thread, where Graphics::RenderableInstance::Abstract::getReadyForRender()
					 * creates them in the same breath as the program generation that seals the
					 * PerModel set in the pipeline layout. Creating them from the logic thread
					 * let a render happen (a probe cubemap baked at scene build time) between
					 * the sealed layout and the existing descriptor sets, shifting every
					 * following set by one at binding time. Until they exist, the published pose
					 * simply waits in its render state slot. */
				}
			}
		}

		this->updateAnimations(scene.cycle());
	}

	void
	Visual::evaluatePose () noexcept
	{
		if ( m_skeletalAnimator == nullptr || m_renderableInstance->isBroken() )
		{
			return;
		}

		if ( this->followRagdoll() )
		{
			return;
		}

		if ( m_skeletalAnimator->hasSkeletonRig() )
		{
			this->updateOnTheGround();
		}
		else
		{
			m_skeletalAnimator->update(WorldPhysicsUpdateCycleDurationS< float >);
		}

		if ( m_skeletalAnimator->hasPose() )
		{
			/* The culling volume follows the pose (joints box + flesh margin). */
			this->updateAnimatedBoundingBox();
		}
	}

	Matrix< 4, float >
	Visual::meshPlace () const noexcept
	{
		/* NOTE: The local transformation of a visual is set for every slot at once (setTransformationMatrix()): any slot. */
		auto place = this->parentEntity().getWorldCoordinates().getModelMatrix();

		m_renderableInstance->applyLocalTransformation(place, 0);

		return place;
	}

	bool
	Visual::followRagdoll () noexcept
	{
		const auto * node = this->parentEntity().as< Node >();
		std::shared_ptr< const Node > above;

		/* The character is the entity itself, or what it hangs from. */
		while ( node != nullptr && node->ragdoll() == nullptr )
		{
			above = node->parent();
			node = above.get();
		}

		if ( node == nullptr || !node->ragdoll()->isPosing() )
		{
			return false;
		}

		if ( node->ragdoll()->hasMoved() && m_skeletalAnimator->setPartPlaces(node->ragdoll()->rig(), this->meshPlace(), node->ragdoll()->places()) )
		{
			this->updateAnimatedBoundingBox();
		}

		return true;
	}

	void
	Visual::updateOnTheGround () noexcept
	{
		/* The body that stands is the entity itself, or the one it hangs from: a mesh on a node of its own under the character. */
		const auto & entity = this->parentEntity();
		const AbstractEntity * character = &entity;
		std::shared_ptr< const Node > above;

		if ( const auto * node = entity.as< Node >(); node != nullptr && !entity.hasCharacterController() )
		{
			for ( above = node->parent(); above != nullptr; above = above->parent() )
			{
				if ( above->hasCharacterController() )
				{
					character = above.get();

					break;
				}
			}
		}

		const auto controller = character->characterController();
		const SceneGround ground{entity.parentScene(), character};

		m_skeletalAnimator->update(WorldPhysicsUpdateCycleDurationS< float >, {.place = this->meshPlace(), .isStanding = controller == nullptr || controller->controller().isGrounded()}, ground);
	}

	bool
	Visual::needsLogics () const noexcept
	{
		/* NOTE: A broken instance waits for its removal (shouldBeRemoved()). The animator of a skinned mesh is created by
		 * the first processLogics() that finds the renderable loaded. */
		return
			m_awaitingRenderable ||
			m_skeletalAnimator != nullptr ||
			this->hasAnimations() ||
			m_renderableInstance->isBroken() ||
			m_renderableInstance->isAnimated();
	}

	void
	Visual::publishStateForRendering (uint32_t writeStateIndex) noexcept
	{
		/* The animation time of the tick (processLogics()), for the frames that latch this state. */
		if ( m_renderableInstance->isAnimated() )
		{
			m_renderableInstance->publishAnimationTime(writeStateIndex);
		}

		/* The pose, in the slot that receives the world frame of the body: a frame draws both of the same cycle. */
		if ( m_skeletalAnimator != nullptr && m_skeletalAnimator->hasPose() )
		{
			m_renderableInstance->publishSkinningMatrices(writeStateIndex, m_skeletalAnimator->skinningMatrices());
		}
	}

	void
	Visual::updateAnimatedBoundingBox () noexcept
	{
		const auto & jointsBox = m_skeletalAnimator->jointsBoundingBox();

		if ( !jointsBox.isValid() )
		{
			return;
		}

		/* Flesh margin, measured ONCE on the asset itself: how far the bind-pose MESH box
		 * exceeds the first joints box, per axis. The joints are the skeleton — the skinned
		 * vertices (wing membranes, muscles) extend beyond them by roughly this much in any
		 * pose. Computed from the first pose (≈ frame 0), a deliberate approximation. */
		if ( !m_fleshMarginComputed )
		{
			const auto & bindBox = m_renderableInstance->renderable()->boundingBox();

			if ( bindBox.isValid() )
			{
				for ( size_t axis = 0; axis < 3; ++axis )
				{
					const auto bindSize = bindBox.maximum(axis) - bindBox.minimum(axis);
					const auto jointsSize = jointsBox.maximum(axis) - jointsBox.minimum(axis);

					m_fleshMargin[axis] = std::max(0.0F, (bindSize - jointsSize) * 0.5F);
				}
			}

			m_fleshMarginComputed = true;
		}

		/* The joints live in the mesh's own unit: the box is scaled like the drawn mesh. */
		const auto scale = this->meshScale();

		m_animatedBoundingBox.set((jointsBox.maximum() + m_fleshMargin) * scale, (jointsBox.minimum() - m_fleshMargin) * scale);

		/* What a material moves is drawn outside of that box, on every side. */
		const auto margin = m_renderableInstance->renderable()->visibleBoundsMargin();
		const Vector< 3, float > visibleMargin{m_fleshMargin[X] + margin, m_fleshMargin[Y] + margin, m_fleshMargin[Z] + margin};

		m_visibleAnimatedBoundingBox.set((jointsBox.maximum() + visibleMargin) * scale, (jointsBox.minimum() - visibleMargin) * scale);

		/* The entity refreshes its collision model shape and its render box (the frustum culling volume). */
		this->notify(ComponentBoundariesModified);
	}

	std::optional< Matrix< 4, float > >
	Visual::jointPlace (size_t jointIndex) const noexcept
	{
		const auto * jointMatrix = m_skeletalAnimator != nullptr ? m_skeletalAnimator->jointMatrix(jointIndex) : nullptr;

		if ( jointMatrix == nullptr )
		{
			return std::nullopt;
		}

		/* NOTE: The local transformation of a visual is set for every slot at once (setTransformationMatrix()): any slot. */
		Matrix< 4, float > place;

		m_renderableInstance->applyLocalTransformation(place, 0);

		return place * *jointMatrix;
	}

	float
	Visual::meshScale () const noexcept
	{
		const auto * renderable = this->publishedRenderable();

		if ( renderable == nullptr || renderable->isSprite() )
		{
			return 1.0F;
		}

		return renderable->uniformScale();
	}

	void
	Visual::refreshScaledBounds () noexcept
	{
		const auto scale = this->meshScale();
		const auto * renderable = this->publishedRenderable();

		m_scaledBoundingBox.reset();
		m_visibleScaledBoundingBox.reset();

		if ( scale == 1.0F || renderable == nullptr )
		{
			return;
		}

		const auto apply = [scale] (const Space3D::AACuboid< float > & box, const Space3D::Sphere< float > & sphere, Space3D::AACuboid< float > & scaledBox, Space3D::Sphere< float > & scaledSphere) {
			/* NOTE: Not isValid(), which refuses the box of a flat mesh: it would keep its bounds at scale 1. */
			if ( box.isBounded() )
			{
				scaledBox.set(box.maximum() * scale, box.minimum() * scale);
				scaledSphere = Space3D::Sphere< float >{sphere.radius() * scale, sphere.position() * scale};
			}
		};

		apply(renderable->boundingBox(), renderable->boundingSphere(), m_scaledBoundingBox, m_scaledBoundingSphere);
		apply(renderable->visibleBoundingBox(), renderable->visibleBoundingSphere(), m_visibleScaledBoundingBox, m_visibleScaledBoundingSphere);
	}

	bool
	Visual::playAnimation (uint8_t /*animationID*/, const Variant & /*value*/, size_t /*cycle*/) noexcept
	{
		return false;
	}

	bool
	Visual::onNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & /*data*/) noexcept
	{
		if ( observable == m_renderableInterface.lock().get() )
		{
			if ( notificationCode == Resources::ResourceTrait::LoadFinished )
			{
				/* ⚠️ This runs on the thread that finished the load (a pool worker): nothing of the component nor of
				 * its entity is written here. The mesh's uniform scale and its bounds are refreshed, and the entity
				 * notified, by the logic thread (processLogics()). */
				this->recordResourceLoaded();
			}

			return true;
		}

		/* NOTE: Auto-forget */
		return false;
	}
}
