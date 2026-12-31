/*
 * src/Animations/SkeletalAnimator.cpp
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

#include "SkeletalAnimator.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Animation/AnimationClip.hpp"
#include "Animation/ClipCrossFader.hpp"
#include "Animation/FootPlacer.hpp"
#include "Animation/GaitBlend.hpp"
#include "Animation/GazeTurner.hpp"
#include "Animation/HandPlacer.hpp"
#include "Animation/Joint.hpp"
#include "Animation/JointMask.hpp"
#include "Animation/JointPose.hpp"
#include "Animation/LayeredClipPlayer.hpp"
#include "Animation/LimbReach.hpp"
#include "Animation/RagdollRig.hpp"
#include "Animation/Skeleton.hpp"
#include "Animation/SkeletonRig.hpp"
#include "AnimationClipResource.hpp"
#include "Animations/PlaybackWrap.hpp"
#include "BlobTrait.hpp"
#include "GroundFinderInterface.hpp"
#include "Math/Quaternion.hpp"
#include "Math/TransformUtils.hpp"
#include "SkeletonResource.hpp"
#include "Tracer.hpp"

namespace EmEn::Animations
{
	using namespace Base::Animation;
	using namespace Base::Math;

	namespace
	{
		/**
		 * @brief Returns whether a value is a time something can take.
		 * @param seconds The value.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isDuration (float seconds) noexcept
		{
			return std::isfinite(seconds) && seconds > 0.0F;
		}
	}

	/* ---- Setup ---- */

	void
	SkeletalAnimator::setSkeleton (const std::shared_ptr< SkeletonResource > & skeleton) noexcept
	{
		/* NOTE: computeWorldMatrices() is ONE forward pass: a parent after its child would read a matrix not computed
		 * yet, a parent out of range would read out of bounds. */
		if ( skeleton != nullptr && !skeleton->skeleton().isValid() )
		{
			TraceError{ClassId} << "The skeleton '" << skeleton->name() << "' has an invalid hierarchy (a parent out of range or after its child), refused !";

			m_skeleton = nullptr;
		}
		else
		{
			m_skeleton = skeleton;
		}

		if ( m_skeleton != nullptr )
		{
			const auto jointCount = m_skeleton->skeleton().jointCount();

			m_localPoses.resize(jointCount);
			m_buffers.resize(jointCount);
			m_worldMatrices.resize(jointCount);
		}
		else
		{
			m_worldMatrices.clear();
		}

		/* So were those of the rig. */
		m_rig.reset();
		this->resetCorrections();

		/* The joints of the overlays were those of the former skeleton. */
		LayeredClipPlayer< float > player;
		player.body() = m_player.body();
		m_player = std::move(player);

		if ( !m_skin.empty() && !this->isSkinCompatible() )
		{
			TraceError{ClassId} << "The skin does not match the skeleton, dropped !";

			m_skin = {};
			m_skinningMatrices.clear();
		}

		this->placeJointsAtBindPose();
	}

	void
	SkeletalAnimator::setSkin (Skin< float > skin) noexcept
	{
		m_skin = std::move(skin);

		if ( !this->isSkinCompatible() )
		{
			TraceError{ClassId} << "The skin does not match the skeleton (a joint index outside it, or an inverse bind matrix count different from its joint count), refused !";

			m_skin = {};
		}

		m_skinningMatrices.resize(m_skin.jointCount());

		/* The skin brings the space of the joints: Skin::rootTransform(). */
		this->placeJointsAtBindPose();
	}

	bool
	SkeletalAnimator::isSkinCompatible () const noexcept
	{
		if ( m_skin.inverseBindMatrices().size() != m_skin.jointCount() )
		{
			return false;
		}

		/* Without a skeleton yet, only the skin's own consistency; setSkeleton() checks the rest. */
		if ( m_skeleton == nullptr )
		{
			return true;
		}

		const auto jointCount = m_skeleton->skeleton().jointCount();

		return std::ranges::all_of(m_skin.jointIndices(), [jointCount] (int32_t index) {
			return index >= 0 && std::cmp_less(index, jointCount);
		});
	}

	void
	SkeletalAnimator::addClip (const std::shared_ptr< AnimationClipResource > & clip) noexcept
	{
		if ( clip != nullptr )
		{
			m_clips[clip->clip().name()] = clip;
		}
	}

	void
	SkeletalAnimator::addGaitBlend (const std::shared_ptr< const Base::Animation::GaitBlend< float > > & blend) noexcept
	{
		if ( blend == nullptr )
		{
			return;
		}

		const auto it = std::ranges::find_if(m_gaitBlends, [&blend] (const auto & known) {
			return known->name() == blend->name();
		});

		if ( it != m_gaitBlends.end() )
		{
			*it = blend;
		}
		else
		{
			m_gaitBlends.push_back(blend);
		}
	}

	void
	SkeletalAnimator::setSkeletonRig (std::shared_ptr< const SkeletonRig< float > > rig) noexcept
	{
		this->resetCorrections();

		/* NOTE: The joints of a rig are indices: one of another skeleton would read out of the pose. */
		if ( rig != nullptr && (m_skeleton == nullptr || rig->jointCount() != m_skeleton->skeleton().jointCount()) )
		{
			TraceError{ClassId} << "The rig was made for a skeleton of " << rig->jointCount() << " joint(s), not for this one, refused !";

			m_rig.reset();

			return;
		}

		m_rig = std::move(rig);

		/* NOTE: Never full: a rig has no more than MaxArms. */
		while ( m_handTargets.size() < this->arms().size() )
		{
			m_handTargets.push_back({});
		}
	}


	std::string
	SkeletalAnimator::activeClipName () const noexcept
	{
		const auto layers = m_player.body().layers();

		if ( layers.empty() )
		{
			return {};
		}

		const auto & active = layers.back();

		return active.blend != nullptr ? active.blend->name() : active.clip->name();
	}

	/* ---- Direct mode ---- */

	bool
	SkeletalAnimator::play (const std::string & clipName, PlaybackWrap wrap, float fadeSeconds, ClipStart start) noexcept
	{
		const auto it = m_clips.find(clipName);

		if ( it == m_clips.end() )
		{
			return false;
		}

		/* NOTE: An aliasing pointer: it points at the clip and owns its RESOURCE. */
		if ( !m_player.body().play(std::shared_ptr< const AnimationClip< float > >{it->second, &it->second->clip()}, wrap, fadeSeconds, start) )
		{
			TraceError{ClassId} << "The clip '" << clipName << "' cannot start with a fade of " << fadeSeconds << " s, refused !";

			return false;
		}

		m_paused = false;

		return true;
	}

	bool
	SkeletalAnimator::playGaitBlend (const std::string & blendName, float fadeSeconds) noexcept
	{
		const auto it = std::ranges::find_if(m_gaitBlends, [&blendName] (const auto & blend) {
			return blend->name() == blendName;
		});

		if ( it == m_gaitBlends.end() )
		{
			return false;
		}

		if ( !m_player.body().playBlend(*it, fadeSeconds) )
		{
			TraceError{ClassId} << "The gait blend '" << blendName << "' cannot start with a fade of " << fadeSeconds << " s, refused !";

			return false;
		}

		m_paused = false;

		return true;
	}

	void
	SkeletalAnimator::setGaitVelocity (const Vector< 3, float > & velocity) noexcept
	{
		if ( !m_player.body().setGaitVelocity(velocity) )
		{
			TraceError{ClassId} << "The velocity of the body must be finite, refused !";
		}
	}

	bool
	SkeletalAnimator::setOverlay (size_t overlay, const std::string & jointName, size_t transitionJoints, OverlayRotation rotation, OverlayMode mode) noexcept
	{
		if ( m_skeleton == nullptr )
		{
			TraceError{ClassId} << "An overlay needs a skeleton, refused !";

			return false;
		}

		auto mask = JointMask< float >::fromBranch(m_skeleton->skeleton(), jointName, transitionJoints);

		if ( !mask.has_value() )
		{
			TraceError{ClassId} << "No overlay from the joint '" << jointName << "' over " << transitionJoints << " joint(s): the skeleton '" << m_skeleton->name() << "' has no such joint, or the transition is 0 !";

			return false;
		}

		if ( !m_player.setOverlay(overlay, std::make_shared< const JointMask< float > >(*std::move(mask)), rotation, mode) )
		{
			TraceError{ClassId} << "There is no overlay " << overlay << ": at most " << MaxOverlays << " !";

			return false;
		}

		return true;
	}

	bool
	SkeletalAnimator::playOverlay (size_t overlay, const std::string & clipName, PlaybackWrap wrap, const OverlayOptions & options) noexcept
	{
		const auto it = m_clips.find(clipName);

		if ( it == m_clips.end() )
		{
			return false;
		}

		Base::Animation::ClipInstant< float > reference{.clip = nullptr, .time = options.reference.time};

		if ( !options.reference.clipName.empty() )
		{
			const auto referenceIt = m_clips.find(options.reference.clipName);

			if ( referenceIt == m_clips.end() )
			{
				return false;
			}

			reference.clip = {referenceIt->second, &referenceIt->second->clip()};
		}

		/* NOTE: An aliasing pointer, as in play(). */
		if ( !m_player.playOverlay(overlay, std::shared_ptr< const AnimationClip< float > >{it->second, &it->second->clip()}, wrap, {.fadeSeconds = options.fadeSeconds, .returnSeconds = options.returnSeconds, .amount = options.amount, .reference = std::move(reference)}) )
		{
			TraceError{ClassId} << "The clip '" << clipName << "' cannot start on the overlay " << overlay << " (no joints, or a wrong number: a fade of " << options.fadeSeconds << " s, a return of " << options.returnSeconds << " s, an amount of " << options.amount << ", a reference at " << options.reference.time << " s), refused !";

			return false;
		}

		m_paused = false;

		return true;
	}

	bool
	SkeletalAnimator::releaseOverlay (size_t overlay, float fadeSeconds) noexcept
	{
		return m_player.releaseOverlay(overlay, fadeSeconds);
	}

	std::optional< size_t >
	SkeletalAnimator::findJoint (const std::string & jointName) const noexcept
	{
		if ( m_skeleton == nullptr )
		{
			return std::nullopt;
		}

		const auto jointIndex = m_skeleton->skeleton().findJoint(jointName);

		if ( jointIndex == NoParent )
		{
			return std::nullopt;
		}

		return static_cast< size_t >(jointIndex);
	}

	std::vector< std::string >
	SkeletalAnimator::jointNames () const noexcept
	{
		std::vector< std::string > names;

		if ( m_skeleton != nullptr )
		{
			names.reserve(m_skeleton->skeleton().jointCount());

			for ( const auto & joint : m_skeleton->skeleton().joints() )
			{
				names.push_back(joint.name);
			}
		}

		return names;
	}

	void
	SkeletalAnimator::setSpeed (float speed) noexcept
	{
		if ( !m_player.body().setSpeed(speed) )
		{
			TraceError{ClassId} << "The playback speed must be finite, refused !";
		}
	}

	void
	SkeletalAnimator::stop () noexcept
	{
		m_player.clear();
		m_paused = false;

		/* ⚠️ EVALUATE the bind pose rather than dropping the matrices: the consumer only stages
		 * a pose when hasPose() is true, and the render side keeps uploading whatever it staged
		 * last. Clearing froze the model on its last animated frame. */
		if ( m_skeleton == nullptr )
		{
			m_skinningMatrices.clear();

			return;
		}

		sampleBindPose(m_skeleton->skeleton(), std::span{m_localPoses});

		this->computePose();
	}

	void
	SkeletalAnimator::pause () noexcept
	{
		m_paused = true;
	}

	void
	SkeletalAnimator::resume () noexcept
	{
		m_paused = false;
	}

	/* ---- Evaluation ---- */

	void
	SkeletalAnimator::update (float deltaTimeSeconds) noexcept
	{
		if ( this->advancePose(deltaTimeSeconds) )
		{
			this->computePose();
		}
	}

	void
	SkeletalAnimator::update (float deltaTimeSeconds, const GroundedBody & body, const GroundFinderInterface & ground) noexcept
	{
		if ( !this->advancePose(deltaTimeSeconds) )
		{
			return;
		}

		if ( m_rig != nullptr )
		{
			this->correctPose(deltaTimeSeconds, body, ground);
		}

		this->computePose();
	}

	bool
	SkeletalAnimator::advancePose (float deltaTimeSeconds) noexcept
	{
		if ( m_paused || m_skeleton == nullptr || !m_player.isActive() )
		{
			return false;
		}

		m_player.advance(deltaTimeSeconds);
		m_player.evaluate(m_skeleton->skeleton(), m_localPoses, m_buffers);

		return true;
	}

	bool
	SkeletalAnimator::setFootPlacement (float amount) noexcept
	{
		/* NOTE: False for a value that is no number as well. */
		const auto isShare = amount >= 0.0F && amount <= 1.0F;

		if ( !isShare )
		{
			TraceError{ClassId} << "The feet take 0 to 1 of the ground, not " << amount << ", refused !";

			return false;
		}

		m_footPlacement = amount;

		return true;
	}

	bool
	SkeletalAnimator::lookAt (const Vector< 3, float > & place, float fadeSeconds) noexcept
	{
		if ( !this->hasGaze() )
		{
			return false;
		}

		const auto isFinite = std::isfinite(place[X]) && std::isfinite(place[Y]) && std::isfinite(place[Z]);

		if ( !isFinite || !isDuration(fadeSeconds) )
		{
			TraceError{ClassId} << "A character looks at a finite place, in a time above 0, not at " << place << " in " << fadeSeconds << " s, refused !";

			return false;
		}

		m_gazeTarget = {.place = place, .fade = fadeSeconds};

		return true;
	}

	bool
	SkeletalAnimator::lookAhead (float fadeSeconds) noexcept
	{
		if ( !isDuration(fadeSeconds) )
		{
			TraceError{ClassId} << "A head goes back to its clips in a time above 0, not in " << fadeSeconds << " s, refused !";

			return false;
		}

		m_gazeTarget = {.place = std::nullopt, .fade = fadeSeconds};

		return true;
	}

	bool
	SkeletalAnimator::hold (BodySide side, const HandGrip & grip, float fadeSeconds) noexcept
	{
		const auto arm = this->armOn(side);

		if ( !arm.has_value() )
		{
			return false;
		}

		const auto & position = grip.place.position();
		const auto rotation = grip.place.toQuaternion().normalized();
		const auto isFinite = std::isfinite(grip.depth) && std::isfinite(position.lengthSquared()) && std::isfinite(rotation.real()) && std::isfinite(rotation.complex().lengthSquared());

		if ( !isFinite || !isDuration(fadeSeconds) )
		{
			TraceError{ClassId} << "A hand holds a finite place, in a time above 0, not " << position << " in " << fadeSeconds << " s, refused !";

			return false;
		}

		std::optional< size_t > joint;

		if ( !grip.jointName.empty() )
		{
			const auto & skeleton = m_skeleton->skeleton();
			const auto index = skeleton.findJoint(grip.jointName);

			if ( index == NoParent )
			{
				TraceError{ClassId} << "The skeleton '" << m_skeleton->name() << "' has no joint named '" << grip.jointName << "' for a hand to hold something on, refused !";

				return false;
			}

			joint = static_cast< size_t >(index);

			/* NOTE: A hand that would go where it is, or two that would each go where the other one is, have no place. */
			const auto isOnArm = [&skeleton] (const std::optional< size_t > & held, const RigArm< float > & carrier) {
				return held.has_value() && isUnder(skeleton, {.joint = *held, .ancestor = carrier.limb.upper});
			};

			const auto rigArms = this->arms();
			auto isCircular = isOnArm(joint, rigArms[*arm]);

			for ( size_t other = 0; other < rigArms.size(); ++other )
			{
				const auto & otherGrip = m_handTargets[other].grip;

				isCircular = isCircular || (other != *arm && otherGrip.has_value() && isOnArm(joint, rigArms[other]) && isOnArm(otherGrip->joint, rigArms[*arm]));
			}

			if ( isCircular )
			{
				TraceError{ClassId} << "A hand cannot hold something on the joint '" << grip.jointName << "', which it carries itself, refused !";

				return false;
			}
		}

		m_handTargets[*arm] = {.grip = HandPlacer< float >::Grip{.joint = joint, .position = position, .rotation = rotation, .depth = grip.depth, .isRound = grip.isRound}, .fade = fadeSeconds};

		return true;
	}

	bool
	SkeletalAnimator::letGo (BodySide side, float fadeSeconds) noexcept
	{
		const auto arm = this->armOn(side);

		if ( !arm.has_value() )
		{
			return false;
		}

		if ( !isDuration(fadeSeconds) )
		{
			TraceError{ClassId} << "A hand goes back to its clips in a time above 0, not in " << fadeSeconds << " s, refused !";

			return false;
		}

		m_handTargets[*arm] = {.grip = std::nullopt, .fade = fadeSeconds};

		return true;
	}

	std::optional< size_t >
	SkeletalAnimator::armOn (BodySide side) const noexcept
	{
		const auto rigArms = this->arms();

		for ( size_t index = 0; index < rigArms.size(); ++index )
		{
			if ( rigArms[index].side == side )
			{
				return index;
			}
		}

		return std::nullopt;
	}

	bool
	SkeletalAnimator::hasHands () const noexcept
	{
		for ( size_t index = 0; index < m_handTargets.size(); ++index )
		{
			if ( m_handTargets[index].grip.has_value() || m_handPlacer.weight(index) > 0.0F )
			{
				return true;
			}
		}

		return false;
	}

	void
	SkeletalAnimator::resetCorrections () noexcept
	{
		m_footPlacer.reset();
		m_gazeTurner.reset();
		m_handPlacer.reset();
		m_handTargets.clear();
	}

	std::optional< JointPose< float > >
	SkeletalAnimator::placeOfJoints (const Matrix< 4, float > & body) const noexcept
	{
		/* The joints go through the root transform of the skin before the place of the mesh: computeWorldMatrices(). */
		const auto parts = decomposeTRS(body * m_skin.rootTransform());
		const auto smallest = std::min({parts.scale[X], parts.scale[Y], parts.scale[Z]});
		const auto largest = std::max({parts.scale[X], parts.scale[Y], parts.scale[Z]});

		/* NOTE: False for a scale that is not finite as well. */
		const auto isUniform = smallest > 0.0F && largest - smallest <= largest * 0.01F;

		if ( !isUniform )
		{
			return std::nullopt;
		}

		return JointPose< float >{.translation = parts.translation, .rotation = parts.rotation.normalized(), .scale = parts.scale};
	}

	std::optional< float >
	SkeletalAnimator::partPlaces (const RagdollRig< float > & rig, const Matrix< 4, float > & body, std::span< PartPlace< float > > places) const noexcept
	{
		if ( m_skeleton == nullptr || rig.jointCount() != m_skeleton->skeleton().jointCount() || places.size() != rig.parts().size() )
		{
			return std::nullopt;
		}

		const auto space = this->placeOfJoints(body);

		if ( !space.has_value() )
		{
			return std::nullopt;
		}

		const auto metresPerUnit = space->scale[X];

		for ( size_t index = 0; index < places.size(); ++index )
		{
			const auto place = rig.placeOf(m_skeleton->skeleton(), std::span< const JointPose< float > >{m_localPoses}, index);

			places[index] = {
				.position = space->translation + space->rotation.rotatedVector(place.position * metresPerUnit),
				.rotation = (space->rotation * place.rotation).normalized()
			};
		}

		return metresPerUnit;
	}

	bool
	SkeletalAnimator::setPartPlaces (const RagdollRig< float > & rig, const Matrix< 4, float > & body, std::span< const PartPlace< float > > places) noexcept
	{
		if ( m_skeleton == nullptr || rig.jointCount() != m_skeleton->skeleton().jointCount() || places.size() != rig.parts().size() )
		{
			return false;
		}

		const auto space = this->placeOfJoints(body);

		if ( !space.has_value() )
		{
			return false;
		}

		const auto back = space->rotation.conjugated();
		const auto unitsPerMetre = 1.0F / space->scale[X];

		Base::StaticVector< PartPlace< float >, Base::Animation::RagdollRig< float >::MaxParts > inCharacter;

		for ( const auto & place : places )
		{
			inCharacter.push_back({
				.position = back.rotatedVector(place.position - space->translation) * unitsPerMetre,
				.rotation = (back * place.rotation).normalized()
			});
		}

		if ( !rig.pose(m_skeleton->skeleton(), std::span< const PartPlace< float > >{inCharacter.data(), inCharacter.size()}, std::span{m_localPoses}) )
		{
			return false;
		}

		this->computePose();

		return true;
	}

	void
	SkeletalAnimator::correctPose (float deltaTimeSeconds, const GroundedBody & body, const GroundFinderInterface & ground) noexcept
	{
		/* Nothing is left to correct, nor to take back: no ray is cast for a character in the air or a corpse. */
		const auto feetAmount = body.isStanding ? m_footPlacement : 0.0F;
		const auto hasFeet = feetAmount > 0.0F || m_footPlacer.weight() > 0.0F;
		const auto hasGaze = this->hasGaze() && (m_gazeTarget.place.has_value() || m_gazeTurner.weight() > 0.0F);

		const auto hasHands = this->hasHands();

		if ( !(deltaTimeSeconds > 0.0F) || (!hasFeet && !hasGaze && !hasHands) )
		{
			return;
		}

		const auto place = this->placeOfJoints(body.place);

		if ( !place.has_value() )
		{
			return;
		}

		if ( hasFeet )
		{
			this->placeFeet(deltaTimeSeconds, *place, feetAmount, ground);
		}

		/* NOTE: After the feet, which lower the body: the eyes are where they will be drawn. */
		if ( hasGaze )
		{
			m_gazeTurner.turn(m_skeleton->skeleton(), *m_rig, std::span{m_localPoses}, *place, m_gazeTarget, deltaTimeSeconds);
		}

		/* NOTE: Last: the feet and the gaze move the shoulders. */
		if ( hasHands )
		{
			m_handPlacer.place(m_skeleton->skeleton(), *m_rig, std::span{m_localPoses}, *place, std::span< const HandPlacer< float >::Target >{m_handTargets.data(), m_handTargets.size()}, deltaTimeSeconds);
		}
	}

	void
	SkeletalAnimator::placeFeet (float deltaTimeSeconds, const JointPose< float > & place, float amount, const GroundFinderInterface & ground) noexcept
	{
		const auto & skeleton = m_skeleton->skeleton();
		const auto & places = m_footPlacer.look(skeleton, *m_rig, std::span< const JointPose< float > >{m_localPoses}, place);

		std::array< std::optional< GroundPoint >, FootPlacer< float >::MaxPoints > grounds{};
		const auto found = std::span{grounds}.first(places.size());

		ground.findGround({places.data(), places.size()}, m_footPlacer.searchReach(), found);

		m_footPlacer.place(skeleton, *m_rig, std::span{m_localPoses}, found, deltaTimeSeconds, amount);
	}

	void
	SkeletalAnimator::evaluate (float timeSeconds) noexcept
	{
		const auto layers = m_player.body().layers();

		if ( layers.empty() || m_skeleton == nullptr )
		{
			return;
		}

		const auto & active = layers.back();

		if ( active.blend != nullptr )
		{
			const auto & velocity = m_player.body().gaitVelocity();

			Base::Animation::GaitState< float > state{.velocity = velocity};
			active.blend->advance(state, std::isfinite(timeSeconds) ? std::max(timeSeconds, 0.0F) : 0.0F, velocity);
			active.blend->evaluate(state, m_skeleton->skeleton(), std::span{m_localPoses}, std::span{m_buffers.blend});
		}
		else
		{
			sampleClipPose(*active.clip, m_skeleton->skeleton(), timeSeconds, std::span{m_localPoses});
		}

		this->computePose();
	}

	/* ---- Internal pipeline ---- */

	void
	SkeletalAnimator::computePose () noexcept
	{
		this->computeWorldMatrices();
		this->computeJointsBoundingBox();
		this->computeSkinningMatrices();
	}

	void
	SkeletalAnimator::computeWorldMatrices () noexcept
	{
		const auto & skeleton = m_skeleton->skeleton();
		const auto jointCount = skeleton.jointCount();

		/* Forward pass: parents always have lower indices (topological order). */
		for ( size_t i = 0; i < jointCount; ++i )
		{
			const auto & pose = m_localPoses[i];

			auto localMatrix = composeTRS(pose.translation, pose.rotation, pose.scale);

			const auto parentIndex = skeleton.joint(i).parentIndex;

			if ( parentIndex == NoParent )
			{
				/* NOTE: The skin's root transform (the identity unless the loader set one) brings the joints into the
				 * space of the node that holds the mesh: glTF skins with the joints' WORLD matrices and ignores the
				 * mesh node's transform, which the scene graph applies here (GLTFLoader::loadSkins()). */
				m_worldMatrices[i] = m_skin.rootTransform() * localMatrix;
			}
			else
			{
				m_worldMatrices[i] = m_worldMatrices[static_cast< size_t >(parentIndex)] * localMatrix;
			}
		}
	}

	void
	SkeletalAnimator::placeJointsAtBindPose () noexcept
	{
		if ( m_skeleton == nullptr )
		{
			return;
		}

		sampleBindPose(m_skeleton->skeleton(), std::span{m_localPoses});

		this->computeWorldMatrices();
	}

	void
	SkeletalAnimator::computeJointsBoundingBox () noexcept
	{
		/* Animated joints bounding box (model space): the culling volume of a skinned mesh
		 * must FOLLOW the animation — a bind-pose volume culls the parts the pose moved
		 * outside of it (wings vanishing at the screen edge, measured on the dragon). */
		m_jointsBoundingBox.reset();

		for ( const auto & jointMatrix : m_worldMatrices )
		{
			m_jointsBoundingBox.merge(jointMatrix.column(3));
		}
	}

	void
	SkeletalAnimator::computeSkinningMatrices () noexcept
	{
		/* NOTE: setSkin() / setSkeleton() guarantee every skin joint index is inside the skeleton. */
		const auto skinJointCount = m_skin.jointCount();

		m_skinningMatrices.resize(skinJointCount);

		for ( size_t i = 0; i < skinJointCount; ++i )
		{
			const auto skeletonIndex = static_cast< size_t >(m_skin.skeletonJointIndex(i));

			m_skinningMatrices[i] = m_worldMatrices[skeletonIndex] * m_skin.inverseBindMatrix(i);
		}
	}
}
