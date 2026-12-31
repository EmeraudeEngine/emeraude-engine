/*
 * src/Animations/SkeletalAnimator.hpp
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
#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

/* Local inclusions for usages. */
#include "Animation/ClipCrossFader.hpp"
#include "Animation/FootPlacer.hpp"
#include "Animation/GaitBlend.hpp"
#include "Animation/GazeTurner.hpp"
#include "Animation/HandPlacer.hpp"
#include "Animation/JointPose.hpp"
#include "Animation/LayeredClipPlayer.hpp"
#include "Animation/RagdollRig.hpp"
#include "Animation/SkeletonRig.hpp"
#include "Animation/Skin.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Vector.hpp"
#include "PlaybackWrap.hpp"
#include "StaticVector.hpp"

/* Forward declarations. */
namespace EmEn::Animations
{
	class SkeletonResource;
	class AnimationClipResource;
	class GroundFinderInterface;
	struct GroundedBody;
}

namespace EmEn::Animations
{
	/** @brief Where a clip starts when it takes over from another one. */
	using Base::Animation::ClipStart;

	/** @brief What the rotations of an overlay are relative to. */
	using Base::Animation::OverlayRotation;

	/** @brief Whether an overlay replaces what its joints were doing, or adds to it. */
	using Base::Animation::OverlayMode;

	/**
	 * @brief The pose a clip that is added is a difference from: an instant of a clip.
	 */
	struct PoseReference final
	{
		/** @brief The clip the pose is taken from. Empty: the clip that is played. */
		std::string clipName;
		/** @brief The time of the pose inside that clip, in seconds. */
		float time{0.0F};
	};

	/**
	 * @brief How a clip is played on an overlay.
	 */
	struct OverlayOptions final
	{
		/** @brief How long the clip takes to come over what the joints were doing, in seconds. 0 is a cut. */
		float fadeSeconds{0.0F};
		/** @brief How long the return of a PlaybackWrap::Once clip takes, in seconds: it ends with the clip. */
		float returnSeconds{0.0F};
		/** @brief How much of the clip is seen, over 0 and up to 1: a blow half absorbed shakes half as much. */
		float amount{1.0F};
		/** @brief For an overlay that adds, the pose the clip is a difference from. Default the first frame of the clip. */
		PoseReference reference{.clipName = {}, .time = 0.0F};
	};

	/** @brief The side of the body a hand is on. */
	using Base::Animation::BodySide;

	/**
	 * @brief What a hand holds: what the centre of its palm is put on, and how the palm is turned there.
	 */
	struct HandGrip final
	{
		/** @brief The joint the grip is on, for what the character carries. Empty: the grip is in the world. */
		std::string jointName;
		/** @brief The place that is held, in the frame of the joint or in the world, in metres: +Z along the fingers, +Y to the thumb side. The same offset
		 * as the one an object is attached to a joint with (Scenes::Node::attachToJoint(), Constraint::FollowScale::Own). */
		Base::Math::CartesianFrame< float > place;
		/** @brief How far in front of the bones of the palm that place is, in metres: the flesh, and the radius of a handle whose axis is held. */
		float depth{0.0F};
		/** @brief Whether the hand may be anywhere around the thumb axis, as on a round handle: it stays the nearest to the clip. */
		bool isRound{false};
	};

	/**
	 * @brief Per-instance skeletal animation evaluator.
	 *
	 * The SkeletalAnimator is agnostic about who controls time:
	 * - **Direct mode**: Call update(deltaTime) each frame — the animator advances its own clock.
	 * - **Timeline mode**: Call evaluate(time) — an external timeline drives the time.
	 *
	 * Both modes produce the same output: an array of skinning matrices ready for GPU upload.
	 *
	 * In direct mode, a clip can take over from the one playing over a fade: both keep playing and their local poses are
	 * mixed (Base::Animation::ClipCrossFader). Over what the whole body plays, up to MaxOverlays clips can each drive a part
	 * of it: the legs run, the torso strikes; or add to it: the torso shakes under a blow while it walks
	 * (Base::Animation::LayeredClipPlayer).
	 *
	 * Where a clip can play, a GAIT BLEND can: the clips of the character at rest, walking and running, mixed by its velocity
	 * (Base::Animation::GaitBlend, made by makeGaitBlend()).
	 *
	 * The pose of the clips is then corrected for the world, when the joints of the skeleton are known (setSkeletonRig()): its feet stand
	 * on the real ground (Base::Animation::FootPlacer), its head turns to what it looks at (lookAt(), Base::Animation::GazeTurner), and its hands are on what they hold (hold(),
	 * Base::Animation::HandPlacer).
	 *
	 * Pipeline: Sample keyframes → Local poses (mixed during a fade, then covered by the overlays) → Corrections → Forward kinematics →
	 * Skinning matrices.
	 */
	class EMEN_API SkeletalAnimator final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SkeletalAnimator"};

			/** @brief How long the head takes to come to what it looks at, and to go back to its clips, in seconds. */
			static constexpr auto GazeFade{0.25F};

			/** @brief How long a hand takes to come to what it holds, and to go back to the clips, in seconds. */
			static constexpr auto HandFade{0.25F};

			/** @brief The most overlays over the whole body. */
			static constexpr auto MaxOverlays{Base::Animation::LayeredClipPlayer< float >::MaxOverlays};

			/**
			 * @brief Constructs an empty animator.
			 */
			SkeletalAnimator () noexcept = default;

			/* ---- Setup ---- */

			/**
			 * @brief Sets the skeleton (shared, from resource system).
			 * @note A skeleton whose hierarchy is invalid (Skeleton::isValid(): a parent out of range or after its
			 * child) is refused with an error: the forward kinematics pass needs the parents first. A skin set earlier
			 * that does not match the new skeleton is dropped (see setSkin()). The overlays are dropped: their joints were
			 * those of the former skeleton.
			 * @param skeleton The skeleton resource.
			 */
			void setSkeleton (const std::shared_ptr< SkeletonResource > & skeleton) noexcept;

			/**
			 * @brief Sets the skin binding (per-mesh, value).
			 * @note A skin that does not match the skeleton (a joint index outside it, or an inverse bind matrix count
			 * different from the joint count) is refused with an error: no skinning matrices. Without a skeleton yet,
			 * the check happens in setSkeleton().
			 * @param skin The mesh-to-skeleton binding.
			 */
			void setSkin (Base::Animation::Skin< float > skin) noexcept;

			/**
			 * @brief Adds an animation clip (shared, from resource system).
			 * @param clip The animation clip resource.
			 */
			void addClip (const std::shared_ptr< AnimationClipResource > & clip) noexcept;

			/**
			 * @brief Adds a gait blend, shared by every character of a kind. It replaces the one of the same name.
			 * @note One already playing goes on.
			 * @param blend The blend. A null one is ignored.
			 */
			void addGaitBlend (const std::shared_ptr< const Base::Animation::GaitBlend< float > > & blend) noexcept;

			/**
			 * @brief Says what the joints of the skeleton are, shared by every character of a kind: its feet can then be placed on the
			 * ground (update()).
			 * @param rig The rig, made from the skeleton given to setSkeleton(), before this call. One of another size is refused with an
			 * error. Null for none.
			 */
			void setSkeletonRig (std::shared_ptr< const Base::Animation::SkeletonRig< float > > rig) noexcept;

			/* ---- Direct mode (gameplay-driven) ---- */

			/**
			 * @brief Starts playing a clip by name.
			 * @note With a fade, the clip playing until now keeps playing while the new one takes over. Interrupting a fade
			 * is allowed at any time and never makes the pose jump.
			 * @note Several animators of one character (a rig split into several skinned meshes) stay in lockstep when they
			 * receive the same calls in the same cycle.
			 * @param clipName The name of the clip to play.
			 * @param wrap The wrap mode. Default Loop.
			 * @param fadeSeconds How long the clip takes to replace what is playing, in seconds. Default 0, a cut.
			 * @param start Where the clip starts. Default its first frame; ClipStart::InPhase for two gaits of one character.
			 * @return bool True if the clip was found and started. False, and nothing changes, for an unknown clip or a
			 * fade that is negative or not finite.
			 */
			bool play (const std::string & clipName, PlaybackWrap wrap = PlaybackWrap::Loop, float fadeSeconds = 0.0F, ClipStart start = ClipStart::FromBeginning) noexcept;

			/**
			 * @brief Starts playing a gait blend by name, on the whole body: it loops, and follows the velocity of the body.
			 * @note Everything said of play() about the fades holds. A blend started again while it is still leaving goes on from
			 * where it is: the character comes back to its walk in step.
			 * @param blendName The name of the blend.
			 * @param fadeSeconds How long it takes to replace what is playing, in seconds. Default 0, a cut.
			 * @return bool True if the blend was found and started. False, and nothing changes, for an unknown one or a fade
			 * that is negative or not finite.
			 */
			bool playGaitBlend (const std::string & blendName, float fadeSeconds = 0.0F) noexcept;

			/**
			 * @brief Says how fast and which way the body goes, which the gait blends follow. To call every cycle: the legs take a
			 * fifth of a second to follow a sudden change (GaitBlend::ResponseTime), the cadence follows at once.
			 * @note Not the speed of a clip: setSpeed() is.
			 * @param velocity The velocity of the body in the frame of the character: +Z the way it faces, +X its left. In m/s for
			 * a blend made with the size the character is drawn at. Its vertical part is left out. A non-finite one is refused
			 * with an error.
			 */
			void setGaitVelocity (const Base::Math::Vector< 3, float > & velocity) noexcept;

			/**
			 * @brief Says which joints an overlay drives: a joint and everything under it.
			 * @note What the overlay was playing is dropped at once.
			 * @param overlay The overlay, under MaxOverlays. One covers those before it.
			 * @param jointName The joint the part of the body starts at.
			 * @param transitionJoints Over how many joints down the branch the overlay takes over: 3 gives a third of it to the
			 * named joint, two thirds to its children, all of it below. Default 1, a sharp border.
			 * @param rotation Default OverlayRotation::Model: the clip keeps the orientation it was made with (a blow lands where
			 * it was animated). OverlayRotation::Parent: it leans and turns with the hips under it.
			 * @param mode Default OverlayMode::Replace: its clips replace what the joints were doing. OverlayMode::Add: what they do
			 * since a pose of reference is added to it. An overlay that adds goes AFTER those that replace: they would cover it.
			 * @return bool False, with an error traced, when there is no such overlay or joint, no skeleton, or the transition
			 * is 0.
			 */
			bool setOverlay (size_t overlay, const std::string & jointName, size_t transitionJoints = 1, OverlayRotation rotation = OverlayRotation::Model, OverlayMode mode = OverlayMode::Replace) noexcept;

			/**
			 * @brief Starts a clip on an overlay, over what the whole body plays.
			 * @note A PlaybackWrap::Once clip gives the joints back by itself: its return ends with the clip. Any other one stays
			 * until releaseOverlay(). Interrupting a clip is allowed at any time and never makes the pose jump.
			 * @note The speed set by setSpeed() is the body's: an overlay plays its clips at their own.
			 * @param overlay The overlay, given its joints by setOverlay().
			 * @param clipName The name of the clip to play.
			 * @param wrap The wrap mode.
			 * @param options How long it takes to come and to leave, how much of it is seen, the pose it is a difference from.
			 * @return bool True if the clip started. False, and nothing changes, for an unknown clip (the one of the reference
			 * included), an overlay without joints, a duration that is negative or not finite, an amount that is not over 0 and up
			 * to 1.
			 */
			bool playOverlay (size_t overlay, const std::string & clipName, PlaybackWrap wrap, const OverlayOptions & options) noexcept;

			/**
			 * @brief Makes an overlay give its joints back to what is under it. One that plays nothing is left alone.
			 * @param overlay The overlay.
			 * @param fadeSeconds How long it takes, in seconds. 0 is a cut.
			 * @return bool False, and nothing changes, when there is no such overlay, or the fade is negative or not finite.
			 */
			bool releaseOverlay (size_t overlay, float fadeSeconds) noexcept;

			/**
			 * @brief Returns whether an overlay is busy with its clip: false as soon as it gives its joints back.
			 * @param overlay The overlay.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isOverlayPlaying (size_t overlay) const noexcept
			{
				return m_player.isOverlayPlaying(overlay);
			}

			/**
			 * @brief Stops playback, the overlays included, and resets to bind pose.
			 * @note ⚠️ The bind pose is EVALUATED, never merely dropped: the consumer stages the
			 * matrices toward the GPU and nothing rewrites that staging on its own. Clearing the
			 * pose here left the last animated frame frozen on screen — "no animation" has to be
			 * an actual pose to be a reachable state.
			 */
			void stop () noexcept;

			/**
			 * @brief Pauses playback at the current time, a fade included.
			 */
			void pause () noexcept;

			/**
			 * @brief Resumes playback after a pause.
			 */
			void resume () noexcept;

			/**
			 * @brief Sets the playback speed multiplier of the active clip, and of the clips started later.
			 * @note A clip on its way out of a fade keeps the speed it had. The fades themselves run in real time.
			 * @param speed The speed (1.0 = normal, 0.5 = half, 2.0 = double). A non-finite one is refused with an error.
			 */
			void setSpeed (float speed) noexcept;

			/**
			 * @brief Returns whether the active clip of the whole body is still running: false once a PlaybackWrap::Once clip
			 * reached its end, even if its fade is not over (isFading()). The overlays have their own: isOverlayPlaying().
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isPlaying () const noexcept
			{
				return m_player.body().isPlaying();
			}

			/**
			 * @brief Returns whether the playback is paused.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isPaused () const noexcept
			{
				return m_paused;
			}

			/**
			 * @brief Returns whether several clips of the whole body are being mixed.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isFading () const noexcept
			{
				return m_player.body().isFading();
			}

			/**
			 * @brief Returns the clips being played, on the whole body and on the overlays, with their times and weights.
			 * @return const Base::Animation::LayeredClipPlayer< float > &
			 */
			[[nodiscard]]
			const Base::Animation::LayeredClipPlayer< float > &
			player () const noexcept
			{
				return m_player;
			}

			/**
			 * @brief Returns the names of the joints of the skeleton, the parents before their children.
			 * @return std::vector< std::string > Empty without a skeleton.
			 */
			[[nodiscard]]
			std::vector< std::string > jointNames () const noexcept;

			/**
			 * @brief Returns the index of a joint in the skeleton.
			 * @param jointName The name of the joint. The last one of that name, when the file gives it to several.
			 * @return std::optional< size_t > Nothing without a skeleton or such a joint.
			 */
			[[nodiscard]]
			std::optional< size_t > findJoint (const std::string & jointName) const noexcept;

			/**
			 * @brief Returns the names of all registered animation clips.
			 * @return std::vector< std::string >
			 */
			[[nodiscard]]
			std::vector< std::string >
			clipNames () const noexcept
			{
				std::vector< std::string > names;
				names.reserve(m_clips.size());

				for ( const auto & [name, clip] : m_clips )
				{
					names.push_back(name);
				}

				std::ranges::sort(names);

				return names;
			}

			/**
			 * @brief Returns the gait blends of the character.
			 * @return const std::vector< std::shared_ptr< const Base::Animation::GaitBlend< float > > > &
			 */
			[[nodiscard]]
			const std::vector< std::shared_ptr< const Base::Animation::GaitBlend< float > > > &
			gaitBlends () const noexcept
			{
				return m_gaitBlends;
			}

			/**
			 * @brief Returns the name of the currently active clip or gait blend, the newest one during a fade.
			 * @return std::string Empty string if nothing is active.
			 */
			[[nodiscard]]
			std::string activeClipName () const noexcept;

			/* ---- Evaluation ---- */

			/**
			 * @brief Advances the internal clock and evaluates the pose.
			 * @note This is for direct/gameplay mode — the animator owns the time.
			 * @param deltaTimeSeconds Time elapsed since last frame, in seconds.
			 */
			void update (float deltaTimeSeconds) noexcept;

			/**
			 * @brief Advances the internal clock, evaluates the pose, places its feet on the ground of the world, and turns its head to what it
			 * looks at.
			 * @note The same as update() without a rig, or for a body whose scale is not the same along its three axes.
			 * @param deltaTimeSeconds Time elapsed since last frame, in seconds.
			 * @param body Where the character is, and whether it stands.
			 * @param ground What finds the ground under it.
			 */
			void update (float deltaTimeSeconds, const GroundedBody & body, const GroundFinderInterface & ground) noexcept;

			/**
			 * @brief Says how much of the ground the feet take.
			 * @note It takes a moment to appear and to vanish (FootPlacementSettings::fade). For a character that no longer stands on its
			 * feet: a corpse, a swimmer.
			 * @param amount 0 for the feet of the clips, 1 (the default) for feet on the ground.
			 * @return bool False, with an error traced, when it is not within 0 and 1.
			 */
			bool setFootPlacement (float amount) noexcept;

			/**
			 * @brief Makes the character look at a place: its head points at it, its neck and its back taking their share, whatever its clips do.
			 * @note To call again whenever the place moves: every cycle for something alive. Out of reach, the place is watched for a while at
			 * the limit of the joints, then given up until it comes back well within reach.
			 * @param place The place, in world space.
			 * @param fadeSeconds How long the head takes to come to it from its clips, in seconds. Above 0.
			 * @return bool False, and nothing changes, when the skeleton has no joint that turns to look (SkeletonDescriptionResource), for
			 * a place that is not finite, or for a duration that is not finite and above 0. The last two are traced.
			 */
			bool lookAt (const Base::Math::Vector< 3, float > & place, float fadeSeconds = GazeFade) noexcept;

			/**
			 * @brief Gives the head back to the clips.
			 * @param fadeSeconds How long it takes, in seconds. Above 0: shorter for a blow, whose shake must be seen.
			 * @return bool False, with an error traced, for a duration that is not finite and above 0.
			 */
			bool lookAhead (float fadeSeconds = GazeFade) noexcept;

			/**
			 * @brief Returns whether the skeleton has joints that turn to look at something: lookAt().
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasGaze () const noexcept
			{
				return m_rig != nullptr && !m_rig->gaze().joints.empty();
			}

			/**
			 * @brief Returns what turns the head: how much of it is applied, how far, whether the target is watched.
			 * @return const Base::Animation::GazeTurner< float > &
			 */
			[[nodiscard]]
			const Base::Animation::GazeTurner< float > &
			gazeTurner () const noexcept
			{
				return m_gazeTurner;
			}

			/**
			 * @brief Makes a hand hold something: its palm is on the grip, the shoulder, the elbow and the wrist follow, whatever the clips do.
			 * @note Once for a grip on a joint, which goes with the character; at every cycle for one in the world that moves. Out of reach, the hand
			 * lets go smoothly, and comes back once the grip is well within reach.
			 * @note Two hands on one weapon: the one that carries it follows its clips and holds nothing; the other one has its grip on the hand
			 * that carries. On a weapon attached to the chest, both hands have a grip on the chest.
			 * @param side The hand.
			 * @param grip What it holds.
			 * @param fadeSeconds How long the hand takes to come to it, in seconds. Above 0.
			 * @return bool False, and nothing changes, when the skeleton has no such arm (SkeletonDescriptionResource); and, with an error traced,
			 * for a joint it does not have, a joint of the arm of that same hand, two hands that would each hold the other, a frame that is not
			 * finite, or a duration that is not finite and above 0.
			 */
			bool hold (BodySide side, const HandGrip & grip, float fadeSeconds = HandFade) noexcept;

			/**
			 * @brief Gives a hand back to the clips.
			 * @param side The hand.
			 * @param fadeSeconds How long it takes, in seconds. Above 0.
			 * @return bool False when the skeleton has no such arm; and, with an error traced, for a duration that is not finite and above 0.
			 */
			bool letGo (BodySide side, float fadeSeconds = HandFade) noexcept;

			/**
			 * @brief Returns the arms of the skeleton whose hands can hold something: hold().
			 * @return std::span< const Base::Animation::RigArm< float > > Empty when nothing describes them.
			 */
			[[nodiscard]]
			std::span< const Base::Animation::RigArm< float > >
			arms () const noexcept
			{
				return m_rig != nullptr ? m_rig->arms() : std::span< const Base::Animation::RigArm< float > >{};
			}

			/**
			 * @brief Returns what places the hands: how much of it is applied, whether they hold, how far they are from their grip.
			 * @return const Base::Animation::HandPlacer< float > & Its hands are in the order of arms().
			 */
			[[nodiscard]]
			const Base::Animation::HandPlacer< float > &
			handPlacer () const noexcept
			{
				return m_handPlacer;
			}

			/**
			 * @brief Returns whether the joints of the skeleton are known: its feet can be placed on the ground.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasSkeletonRig () const noexcept
			{
				return m_rig != nullptr;
			}

			/**
			 * @brief Returns how many legs the skeleton has.
			 * @return size_t 0 when its joints are not known.
			 */
			[[nodiscard]]
			size_t
			legCount () const noexcept
			{
				return m_rig != nullptr ? m_rig->legs().size() : 0;
			}

			/**
			 * @brief Returns what places the feet: how much of it is applied, which feet are held, how far the body was moved.
			 * @return const Base::Animation::FootPlacer< float > &
			 */
			[[nodiscard]]
			const Base::Animation::FootPlacer< float > &
			footPlacer () const noexcept
			{
				return m_footPlacer;
			}

			/**
			 * @brief Evaluates the pose of the active clip at an absolute time.
			 * @note This is for timeline mode — an external clock drives the time.
			 * The internal clock is NOT modified; a fade and the overlays are ignored: the active clip alone gives the pose. A gait
			 * blend gives the one it has after that time at the velocity of the body.
			 * @param timeSeconds The absolute time in seconds.
			 */
			void evaluate (float timeSeconds) noexcept;

			/* ---- Left to the physics ---- */

			/**
			 * @brief Returns where the bodies of the character are in the world, in the pose it has.
			 * @param rig The bodies, made for the skeleton given to setSkeleton().
			 * @param body From the space of the mesh to the world.
			 * @param places Receives them, one for each part of the rig.
			 * @return std::optional< float > How long a unit of the skeleton is there, in metres. Nothing, the places left alone, for a rig made for another number of joints, when there are not as many
			 * places as parts, and for a scale that is not the same along the three axes.
			 */
			[[nodiscard]]
			std::optional< float > partPlaces (const Base::Animation::RagdollRig< float > & rig, const Base::Math::Matrix< 4, float > & body, std::span< Base::Animation::PartPlace< float > > places) const noexcept;

			/**
			 * @brief Gives the character the pose its bodies have in the world, in place of its clips.
			 * @note The joints without a body keep the pose they had.
			 * @param rig The bodies, made for the skeleton given to setSkeleton().
			 * @param body From the space of the mesh to the world.
			 * @param places Where the bodies are, one for each part of the rig.
			 * @return bool False, nothing changed, as for partPlaces().
			 */
			bool setPartPlaces (const Base::Animation::RagdollRig< float > & rig, const Base::Math::Matrix< 4, float > & body, std::span< const Base::Animation::PartPlace< float > > places) noexcept;

			/* ---- Output ---- */

			/**
			 * @brief Returns the computed skinning matrices (one per skin joint).
			 * @note These matrices are in model space, ready for GPU upload via SSBO.
			 * @return const std::vector< Base::Math::Matrix< 4, float > > &
			 */
			[[nodiscard]]
			const std::vector< Base::Math::Matrix< 4, float > > &
			skinningMatrices () const noexcept
			{
				return m_skinningMatrices;
			}

			/**
			 * @brief Returns where a joint is, in model space: what an object it holds is placed with.
			 * @note In the unit of the mesh, before the scale it is drawn at: Scenes::Component::Visual::jointPlace(). The bind pose
			 * until a clip plays.
			 * @param jointIndex The index of the joint in the skeleton: findJoint().
			 * @return const Base::Math::Matrix< 4, float > * Null without such a joint. Valid until the skeleton changes.
			 */
			[[nodiscard]]
			const Base::Math::Matrix< 4, float > *
			jointMatrix (size_t jointIndex) const noexcept
			{
				return jointIndex < m_worldMatrices.size() ? &m_worldMatrices[jointIndex] : nullptr;
			}

			/**
			 * @brief Returns the model-space bounding box of the animated skeleton joints,
			 * recomputed at every pose update.
			 * @note This is the JOINT box: the flesh (skinned vertices) extends beyond it.
			 * Consumers wanting a culling volume must expand it by a margin — see
			 * Scenes::Component::Visual, which measures that margin on the asset itself.
			 * @return const Base::Math::Space3D::AACuboid< float > &
			 */
			[[nodiscard]]
			const Base::Math::Space3D::AACuboid< float > &
			jointsBoundingBox () const noexcept
			{
				return m_jointsBoundingBox;
			}

			/**
			 * @brief Returns true if skinning matrices have been computed at least once.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasPose () const noexcept
			{
				return !m_skinningMatrices.empty();
			}

		private:

			/**
			 * @brief Returns whether the skin can be evaluated against the current skeleton.
			 * @return bool
			 */
			[[nodiscard]]
			bool isSkinCompatible () const noexcept;

			/**
			 * @brief Advances the internal clock and evaluates the local poses.
			 * @param deltaTimeSeconds Time elapsed since last frame, in seconds.
			 * @return bool False when nothing plays: the pose stays what it is.
			 */
			[[nodiscard]]
			bool advancePose (float deltaTimeSeconds) noexcept;

			/**
			 * @brief Returns where the joints are in the world: they go through the root transform of the skin before the place of the mesh.
			 * @param body From the space of the mesh to the world.
			 * @return std::optional< Base::Animation::JointPose< float > > Nothing when its scale is not the same along the three axes, or not finite: a limb stretched along one of them has no
			 * length of its own.
			 */
			[[nodiscard]]
			std::optional< Base::Animation::JointPose< float > > placeOfJoints (const Base::Math::Matrix< 4, float > & body) const noexcept;

			/**
			 * @brief Corrects the local poses for the world: the feet, then the head, then the hands.
			 * @pre There is a rig.
			 * @param deltaTimeSeconds Time elapsed since last frame, in seconds.
			 * @param body Where the character is, and whether it stands.
			 * @param ground What finds the ground under it.
			 */
			void correctPose (float deltaTimeSeconds, const GroundedBody & body, const GroundFinderInterface & ground) noexcept;

			/**
			 * @brief Places the feet of the local poses on the ground of the world.
			 * @pre There is a rig.
			 * @param deltaTimeSeconds Time elapsed since last frame, in seconds. Above 0.
			 * @param place Where the character is: its scale is the same along its three axes.
			 * @param amount How much of the ground its feet take, 0 to 1.
			 * @param ground What finds the ground under it.
			 */
			void placeFeet (float deltaTimeSeconds, const Base::Animation::JointPose< float > & place, float amount, const GroundFinderInterface & ground) noexcept;

			/**
			 * @brief Returns which arm of the rig is on a side.
			 * @param side The side.
			 * @return std::optional< size_t > Nothing when there is none.
			 */
			[[nodiscard]]
			std::optional< size_t > armOn (BodySide side) const noexcept;

			/**
			 * @brief Returns whether a hand holds something, or comes back from it.
			 * @return bool
			 */
			[[nodiscard]]
			bool hasHands () const noexcept;

			/**
			 * @brief Forgets every correction, and what was asked of the hands: their grips are on joints of the skeleton.
			 */
			void resetCorrections () noexcept;

			/**
			 * @brief Computes the skinning matrices from the local poses.
			 */
			void computePose () noexcept;

			/**
			 * @brief Computes world-space matrices from local poses via forward kinematics.
			 */
			void computeWorldMatrices () noexcept;

			/**
			 * @brief Puts the joints at the bind pose, for those who ask where they are before a clip plays.
			 * @note The skinning matrices and the box of the joints are left alone: nothing is drawn differently.
			 */
			void placeJointsAtBindPose () noexcept;

			/**
			 * @brief Computes the box of the joints from their world matrices.
			 */
			void computeJointsBoundingBox () noexcept;

			/**
			 * @brief Computes skinning matrices from world matrices and inverse bind matrices.
			 */
			void computeSkinningMatrices () noexcept;

			/* ---- Shared data (from resources) ---- */
			std::shared_ptr< SkeletonResource > m_skeleton;
			Base::Animation::Skin< float > m_skin;
			std::unordered_map< std::string, std::shared_ptr< AnimationClipResource > > m_clips;
			std::vector< std::shared_ptr< const Base::Animation::GaitBlend< float > > > m_gaitBlends;
			std::shared_ptr< const Base::Animation::SkeletonRig< float > > m_rig;

			/* ---- Per-instance playback state ---- */
			/* NOTE: Each clip it plays keeps its resource alive (see play()). */
			Base::Animation::LayeredClipPlayer< float > m_player;
			Base::Animation::FootPlacer< float > m_footPlacer;
			float m_footPlacement{1.0F};
			Base::Animation::GazeTurner< float > m_gazeTurner;
			Base::Animation::GazeTurner< float >::Target m_gazeTarget;
			Base::Animation::HandPlacer< float > m_handPlacer;
			/** @brief What each hand does, in the order of the arms of the rig. */
			Base::StaticVector< Base::Animation::HandPlacer< float >::Target, Base::Animation::SkeletonRig< float >::MaxArms > m_handTargets;
			bool m_paused{false};

			/* ---- Evaluated pose buffers ---- */
			std::vector< Base::Animation::JointPose< float > > m_localPoses;
			/** @brief The poses on their way into m_localPoses. */
			Base::Animation::LayeredPoseBuffers< float > m_buffers;
			std::vector< Base::Math::Matrix< 4, float > > m_worldMatrices;
			/** @brief Model-space AABB of the animated joints, recomputed at every pose update. */
			Base::Math::Space3D::AACuboid< float > m_jointsBoundingBox;
			std::vector< Base::Math::Matrix< 4, float > > m_skinningMatrices;
	};
}
