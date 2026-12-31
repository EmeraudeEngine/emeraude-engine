/*
 * src/Graphics/Renderable/SkeletalDataTrait.hpp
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
#include <algorithm> // IWYU pragma: keep (std::ranges::find_if is <algorithm>'s by the standard; libstdc++ defines it in a header <ranges> re-exports)
#include <iterator>
#include <memory>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions for usages. */
#include "Animation/GaitBlend.hpp"
#include "Animation/SkeletonRig.hpp"
#include "Animation/Skin.hpp"

namespace EmEn::Animations
{
	class SkeletonResource;
	class AnimationClipResource;
	class RagdollResource;
}

namespace EmEn::Graphics::Renderable
{
	/**
	 * @brief Trait carrying shared skeletal animation data on a renderable.
	 *
	 * The skeleton and animation clips are shared resources (multiple meshes can
	 * reference the same skeleton and clips from a single asset).
	 * The skin is per-mesh (it maps this mesh's vertex bone indices to skeleton joints).
	 *
	 * Inherited by MeshResource and SimpleMeshResource.
	 */
	class EMEN_API SkeletalDataTrait
	{
		public:

			/**
			 * @brief Returns whether this renderable has skeletal data.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasSkeletalData () const noexcept
			{
				return m_skeleton != nullptr;
			}

			/**
			 * @brief Returns the skeleton resource.
			 * @return const std::shared_ptr< Animations::SkeletonResource > &
			 */
			[[nodiscard]]
			const std::shared_ptr< Animations::SkeletonResource > &
			skeletonResource () const noexcept
			{
				return m_skeleton;
			}

			/**
			 * @brief Returns the skin binding (per-mesh).
			 * @return const Base::Animation::Skin< float > &
			 */
			[[nodiscard]]
			const Base::Animation::Skin< float > &
			skin () const noexcept
			{
				return m_skin;
			}

			/**
			 * @brief Returns the animation clip resources.
			 * @return const std::vector< std::shared_ptr< Animations::AnimationClipResource > > &
			 */
			[[nodiscard]]
			const std::vector< std::shared_ptr< Animations::AnimationClipResource > > &
			animationClips () const noexcept
			{
				return m_animationClips;
			}

			/**
			 * @brief Sets all skeletal data at once.
			 * @param skeleton The skeleton resource.
			 * @param skin The per-mesh skin binding.
			 * @param clips The animation clip resources.
			 */
			void
			setSkeletalData (
				std::shared_ptr< Animations::SkeletonResource > skeleton,
				Base::Animation::Skin< float > skin,
				std::vector< std::shared_ptr< Animations::AnimationClipResource > > clips
			) noexcept
			{
				m_skeleton = std::move(skeleton);
				m_skin = std::move(skin);
				m_animationClips = std::move(clips);
			}

			/**
			 * @brief Sets skeletal data without animation clips.
			 * @note Use addAnimationClips() to attach clips separately.
			 * @param skeleton The skeleton resource.
			 * @param skin The per-mesh skin binding.
			 */
			void
			setSkeletalData (
				std::shared_ptr< Animations::SkeletonResource > skeleton,
				Base::Animation::Skin< float > skin
			) noexcept
			{
				m_skeleton = std::move(skeleton);
				m_skin = std::move(skin);
			}

			/**
			 * @brief Appends animation clips to the existing skeletal data.
			 * @param clips The animation clip resources to add.
			 */
			void
			addAnimationClips (std::vector< std::shared_ptr< Animations::AnimationClipResource > > clips) noexcept
			{
				m_animationClips.insert(m_animationClips.end(),
					std::make_move_iterator(clips.begin()),
					std::make_move_iterator(clips.end()));
			}

			/**
			 * @brief Replaces the animation clip list (drops any previously attached clips).
			 * @note Skeleton and skin bindings are preserved.
			 * @param clips The new clip list.
			 */
			void
			setAnimationClips (std::vector< std::shared_ptr< Animations::AnimationClipResource > > clips) noexcept
			{
				m_animationClips = std::move(clips);
			}

			/**
			 * @brief Returns the gait blends: the clips of the character at rest, walking and running, mixed by its velocity.
			 * @return const std::vector< std::shared_ptr< const Base::Animation::GaitBlend< float > > > &
			 */
			[[nodiscard]]
			const std::vector< std::shared_ptr< const Base::Animation::GaitBlend< float > > > &
			gaitBlends () const noexcept
			{
				return m_gaitBlends;
			}

			/**
			 * @brief Gives a gait blend to every character of this renderable. It replaces the one of the same name.
			 * @note An animator reads them once, when its visual creates it.
			 * @param blend The blend (Animations::makeGaitBlend()). A null one is ignored.
			 */
			void
			setGaitBlend (std::shared_ptr< const Base::Animation::GaitBlend< float > > blend) noexcept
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
					*it = std::move(blend);
				}
				else
				{
					m_gaitBlends.push_back(std::move(blend));
				}
			}

			/**
			 * @brief Returns what the joints of the skeleton are: the pelvis, the legs.
			 * @return const std::shared_ptr< const Base::Animation::SkeletonRig< float > > & Null when nothing described them: its poses are
			 * those of its clips.
			 */
			[[nodiscard]]
			const std::shared_ptr< const Base::Animation::SkeletonRig< float > > &
			skeletonRig () const noexcept
			{
				return m_skeletonRig;
			}

			/**
			 * @brief Says what the joints of the skeleton are, for every character of this renderable: its feet are then placed on the
			 * ground of the world.
			 * @note An animator reads it once, when its visual creates it.
			 * @param rig The rig, made from this skeleton (Animations::SkeletonDescriptionResource::rigFor()). Null for none.
			 */
			void
			setSkeletonRig (std::shared_ptr< const Base::Animation::SkeletonRig< float > > rig) noexcept
			{
				m_skeletonRig = std::move(rig);
			}

			/**
			 * @brief Returns the bodies the physics moves the character with, once it is left to fall.
			 * @return const std::shared_ptr< const Animations::RagdollResource > & Null when nothing described them: it never falls. It may be loading.
			 */
			[[nodiscard]]
			const std::shared_ptr< const Animations::RagdollResource > &
			ragdoll () const noexcept
			{
				return m_ragdoll;
			}

			/**
			 * @brief Says which bodies the physics moves every character of this renderable with (Scenes::Node::letFall()).
			 * @note Where the renderable is loaded, before a character is drawn with it. A character made of several meshes gives the same ones to each of them.
			 * @param ragdoll The bodies. Null for none.
			 */
			void
			setRagdoll (std::shared_ptr< const Animations::RagdollResource > ragdoll) noexcept
			{
				m_ragdoll = std::move(ragdoll);
			}

			/**
			 * @brief Returns whether the first clip must start playing by itself.
			 * @note ⚠️ Default TRUE, which is the historical behaviour: Component::Visual plays
			 * clip 0 when it lazily creates its animator. A consumer that wants the BIND POSE
			 * on screen had no way to say so — the animator does not exist yet when the scene is
			 * built, so calling stop() early is a no-op and the model starts moving regardless.
			 * The asset-loader demo needs "no animation" to be a reachable state.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isAutoPlayingFirstClip () const noexcept
			{
				return m_autoPlayFirstClip;
			}

			/**
			 * @brief Sets whether the first clip starts playing by itself.
			 * @param state The state.
			 */
			void
			enableAutoPlayFirstClip (bool state) noexcept
			{
				m_autoPlayFirstClip = state;
			}

			/**
			 * @brief Returns the clip the animator must start on, when the content named one.
			 * @note Empty means "whichever comes first", the historical behaviour. Only consulted
			 * when isAutoPlayingFirstClip() is true.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			autoPlayClipName () const noexcept
			{
				return m_autoPlayClipName;
			}

			/**
			 * @brief Names the clip the animator must start on, and enables auto-play.
			 * @note ⚠️ This is the ONLY way to have an asset appear playing a CHOSEN clip: the
			 * animator is created lazily, on the component's first logic cycle, so a caller
			 * building the scene has nothing to call play() on yet. Stating the intent on the
			 * content is what survives that gap.
			 * @param clipName The clip's own name — the same key play() takes.
			 */
			void
			setAutoPlayClipName (std::string clipName) noexcept
			{
				m_autoPlayClipName = std::move(clipName);
				m_autoPlayFirstClip = true;
			}

		protected:

			SkeletalDataTrait () noexcept = default;
			~SkeletalDataTrait () = default;

			SkeletalDataTrait (const SkeletalDataTrait &) = default;
			SkeletalDataTrait (SkeletalDataTrait &&) = default;
			SkeletalDataTrait & operator= (const SkeletalDataTrait &) = default;
			SkeletalDataTrait & operator= (SkeletalDataTrait &&) = default;


		private:

			std::shared_ptr< Animations::SkeletonResource > m_skeleton;
			Base::Animation::Skin< float > m_skin;
			std::vector< std::shared_ptr< Animations::AnimationClipResource > > m_animationClips;
			std::vector< std::shared_ptr< const Base::Animation::GaitBlend< float > > > m_gaitBlends;
			std::shared_ptr< const Base::Animation::SkeletonRig< float > > m_skeletonRig;
			std::shared_ptr< const Animations::RagdollResource > m_ragdoll;
			std::string m_autoPlayClipName;
			bool m_autoPlayFirstClip{true};
	};
}
