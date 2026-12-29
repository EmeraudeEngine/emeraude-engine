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
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

/* Local inclusions for usages. */
#include "Animation/ClipCrossFader.hpp"
#include "Animation/JointPose.hpp"
#include "Animation/Skin.hpp"
#include "Math/Matrix.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "PlaybackWrap.hpp"

/* Forward declarations. */
namespace EmEn::Animations
{
	class SkeletonResource;
	class AnimationClipResource;
}

namespace EmEn::Animations
{
	/** @brief Where a clip starts when it takes over from another one. */
	using Base::Animation::ClipStart;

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
	 * mixed (Base::Animation::ClipCrossFader).
	 *
	 * Pipeline: Sample keyframes → Local poses (mixed during a fade) → Forward kinematics → Skinning matrices.
	 */
	class EMEN_API SkeletalAnimator final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SkeletalAnimator"};

			/**
			 * @brief Constructs an empty animator.
			 */
			SkeletalAnimator () noexcept = default;

			/* ---- Setup ---- */

			/**
			 * @brief Sets the skeleton (shared, from resource system).
			 * @note A skeleton whose hierarchy is invalid (Skeleton::isValid(): a parent out of range or after its
			 * child) is refused with an error: the forward kinematics pass needs the parents first. A skin set earlier
			 * that does not match the new skeleton is dropped (see setSkin()).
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
			 * @brief Stops playback and resets to bind pose.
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
			 * @brief Returns whether the active clip is still running: false once a PlaybackWrap::Once clip reached its end,
			 * even if its fade is not over (isFading()).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isPlaying () const noexcept
			{
				return m_crossFader.isPlaying();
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
			 * @brief Returns whether several clips are being mixed.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isFading () const noexcept
			{
				return m_crossFader.isFading();
			}

			/**
			 * @brief Returns the clips being played and mixed, with their times and weights.
			 * @return const Base::Animation::ClipCrossFader< float > &
			 */
			[[nodiscard]]
			const Base::Animation::ClipCrossFader< float > &
			crossFader () const noexcept
			{
				return m_crossFader;
			}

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
			 * @brief Returns the name of the currently active clip, the newest one during a fade.
			 * @return std::string Empty string if no clip is active.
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
			 * @brief Evaluates the pose of the active clip at an absolute time.
			 * @note This is for timeline mode — an external clock drives the time.
			 * The internal clock is NOT modified, and a fade is ignored: the active clip alone gives the pose.
			 * @param timeSeconds The absolute time in seconds.
			 */
			void evaluate (float timeSeconds) noexcept;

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
			 * @brief Computes the skinning matrices from the local poses.
			 */
			void computePose () noexcept;

			/**
			 * @brief Computes world-space matrices from local poses via forward kinematics.
			 */
			void computeWorldMatrices () noexcept;

			/**
			 * @brief Computes skinning matrices from world matrices and inverse bind matrices.
			 */
			void computeSkinningMatrices () noexcept;

			/* ---- Shared data (from resources) ---- */
			std::shared_ptr< SkeletonResource > m_skeleton;
			Base::Animation::Skin< float > m_skin;
			std::unordered_map< std::string, std::shared_ptr< AnimationClipResource > > m_clips;

			/* ---- Per-instance playback state ---- */
			/* NOTE: Each clip it plays keeps its resource alive (see play()). */
			Base::Animation::ClipCrossFader< float > m_crossFader;
			bool m_paused{false};

			/* ---- Evaluated pose buffers ---- */
			std::vector< Base::Animation::JointPose< float > > m_localPoses;
			/** @brief The pose of one clip on its way into m_localPoses during a fade. */
			std::vector< Base::Animation::JointPose< float > > m_mixedPoses;
			std::vector< Base::Math::Matrix< 4, float > > m_worldMatrices;
			/** @brief Model-space AABB of the animated joints, recomputed at every pose update. */
			Base::Math::Space3D::AACuboid< float > m_jointsBoundingBox;
			std::vector< Base::Math::Matrix< 4, float > > m_skinningMatrices;
	};
}
