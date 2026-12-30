/*
 * src/Scenes/Constraint/Target.hpp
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

/* Local inclusions for usages. */
#include "Animation/Follower.hpp"
#include "Animation/JointPose.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"

/* Forward declarations. */
namespace EmEn::Scenes
{
	class AbstractEntity;

	namespace Component
	{
		class Visual;
	}

	namespace Constraint
	{
		class Space;
	}
}

namespace EmEn::Scenes::Constraint
{
	/**
	 * @brief What a constraint refers to: an entity of the scene, or a joint of a skinned one, and how much it counts among others.
	 * @note It does not keep the entity alive. LOGIC thread, or the thread that builds the scene.
	 */
	class EMEN_API Target final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ConstraintTarget"};

			/**
			 * @brief What the search of the joint answers.
			 */
			enum class Search : uint8_t
			{
				/** @brief The joint is there, or none is asked. */
				Found,
				/** @brief The entity has no skeleton yet: its mesh is still loading. */
				NoSkeleton,
				/** @brief The entity has a skeleton, without this joint. */
				NoJoint
			};

			/**
			 * @brief Constructs a target from an entity.
			 * @param entity The entity, a node or a static one.
			 * @param offset The place that is meant, in the axes of the entity, in metres. Default its origin.
			 */
			explicit Target (const std::shared_ptr< AbstractEntity > & entity, const Base::Math::CartesianFrame< float > & offset = {}) noexcept;

			/**
			 * @brief Constructs a target from a joint known by its name.
			 * @param entity The entity whose visual is skinned.
			 * @param jointName The name of the joint: Animations::SkeletalAnimator::jointNames().
			 * @param offset The place that is meant, in the axes of the joint, in metres. Default its origin.
			 */
			Target (const std::shared_ptr< AbstractEntity > & entity, std::string jointName, const Base::Math::CartesianFrame< float > & offset = {}) noexcept;

			/**
			 * @brief Constructs a target from a joint known by its index in the skeleton: the names of a file may be missing, or used twice.
			 * @param entity The entity whose visual is skinned.
			 * @param jointIndex The index of the joint.
			 * @param offset The place that is meant, in the axes of the joint, in metres. Default its origin.
			 */
			Target (const std::shared_ptr< AbstractEntity > & entity, size_t jointIndex, const Base::Math::CartesianFrame< float > & offset = {}) noexcept;

			/**
			 * @brief Returns the entity.
			 * @return std::shared_ptr< AbstractEntity > Null once it is gone.
			 */
			[[nodiscard]]
			std::shared_ptr< AbstractEntity >
			entity () const noexcept
			{
				return m_entity.lock();
			}

			/**
			 * @brief Returns whether the entity is gone, or left the scene.
			 * @return bool
			 */
			[[nodiscard]]
			bool isGone () const noexcept;

			/**
			 * @brief Returns whether a joint of the entity is meant.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isJoint () const noexcept
			{
				return m_jointIndex.has_value() || !m_jointName.empty();
			}

			/**
			 * @brief Returns whether the offset can place something.
			 * @return bool
			 */
			[[nodiscard]]
			bool isOffsetFinite () const noexcept;

			/**
			 * @brief Returns what to call it in a message: the entity, and the joint by its name or its index.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string label () const noexcept;

			/**
			 * @brief Returns the place that is meant, in the axes of the entity or of the joint.
			 * @return const Base::Math::CartesianFrame< float > &
			 */
			[[nodiscard]]
			const Base::Math::CartesianFrame< float > &
			offset () const noexcept
			{
				return m_offset;
			}

			/**
			 * @brief Changes the place that is meant.
			 * @param offset The place. One that is not finite is refused, with an error.
			 * @return bool
			 */
			bool setOffset (const Base::Math::CartesianFrame< float > & offset) noexcept;

			/**
			 * @brief Returns how much it counts among the other targets of its constraint.
			 * @return Base::Animation::EasedWeight< float > &
			 */
			[[nodiscard]]
			Base::Animation::EasedWeight< float > &
			weight () noexcept
			{
				return m_weight;
			}

			/**
			 * @brief Returns how much it counts among the other targets of its constraint (const version).
			 * @return const Base::Animation::EasedWeight< float > &
			 */
			[[nodiscard]]
			const Base::Animation::EasedWeight< float > &
			weight () const noexcept
			{
				return m_weight;
			}

			/**
			 * @brief Looks for the joint among the skinned visuals of the entity, unless it is known already.
			 * @return Search
			 */
			[[nodiscard]]
			Search search () noexcept;

			/**
			 * @brief Returns the matrix of the entity, or of the joint, as they are now. The offset is left out.
			 * @note A joint the skeleton turns out not to have is reported once.
			 * @param space The space it is asked in.
			 * @return std::optional< Base::Math::Matrix< 4, float > > Nothing while it cannot be known: a mesh still loading, no such joint.
			 */
			[[nodiscard]]
			std::optional< Base::Math::Matrix< 4, float > > matrixIn (const Space & space) noexcept;

			/**
			 * @brief Returns the place that is meant, as it is now: the offset in metres along the axes, whatever the scale of the entity.
			 * @param space The space it is asked in.
			 * @return std::optional< Base::Animation::JointPose< float > > Nothing while it cannot be known. Its scale is 1.
			 */
			[[nodiscard]]
			std::optional< Base::Animation::JointPose< float > > placeIn (const Space & space) noexcept;

			/**
			 * @brief Returns how the entity is turned in what it hangs from, or the joint in its entity.
			 * @return std::optional< Base::Math::Quaternion< float > > Nothing while it cannot be known.
			 */
			[[nodiscard]]
			std::optional< Base::Math::Quaternion< float > > ownRotation () noexcept;

		private:

			/**
			 * @brief Returns the matrix of the joint in its entity.
			 * @return std::optional< Base::Math::Matrix< 4, float > > Nothing while there is no such joint.
			 */
			[[nodiscard]]
			std::optional< Base::Math::Matrix< 4, float > > jointInEntity () noexcept;

			std::weak_ptr< AbstractEntity > m_entity;
			/** @brief The visual whose skeleton has the joint, once found. */
			std::weak_ptr< Component::Visual > m_visual;
			/** @brief Empty when no joint is meant, or when it was given by its index. */
			std::string m_jointName;
			/** @brief Nothing when no joint is meant, or while its name was not found. */
			std::optional< size_t > m_jointIndex;
			Base::Math::CartesianFrame< float > m_offset;
			Base::Animation::EasedWeight< float > m_weight;
			bool m_missingJointReported{false};
	};
}
