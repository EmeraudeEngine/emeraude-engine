/*
 * src/Animations/SkeletonDescriptionResource.hpp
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
#include <span>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions for inheritances. */
#include "Resources/ResourceTrait.hpp"

/* Local inclusions for usages. */
#include "Animation/LimbReach.hpp"
#include "Animation/SkeletonRig.hpp"
#include "Hash/FNV1a.hpp"
#include "Math/Vector.hpp"
#include "Resources/Types.hpp"

namespace EmEn::Resources
{
	template< typename resource_t >
	class Container;
}

namespace EmEn::Animations
{
	class SkeletonResource;

	/** @brief The joints of a skeleton found from its description: what corrects a pose needs. */
	using SkeletonRig = Base::Animation::SkeletonRig< float >;

	/**
	 * @brief What the joints of a skeleton are, written in a file: shared by every character of that skeleton (owner decision, 2026-12-30).
	 * @extends EmEn::Resources::ResourceTrait The base resource class.
	 * @note The document (data store `Skeletons`):
	 * @code{.json}
	 * {
	 *   "Pelvis": "Hips",
	 *   "Legs": [
	 *     { "Side": "Left", "Upper": "LeftThigh", "Middle": "LeftShin", "End": "LeftFoot", "Toe": "LeftToeBase", "Fold": [0, 150] },
	 *     { "Side": "Right", "Upper": "RightThigh", "Middle": "RightShin", "End": "RightFoot", "Toe": "RightToeBase", "Fold": [0, 150] }
	 *   ],
	 *   "Gaze": [
	 *     { "Joint": "Chest", "Turn": 10, "Tilt": 8 },
	 *     { "Joint": "Neck", "Turn": 25, "Tilt": 15 },
	 *     { "Joint": "Head", "Turn": 45, "Tilt": 25 }
	 *   ],
	 *   "Arms": [
	 *     { "Side": "Left", "Upper": "LeftArm", "Middle": "LeftForeArm", "End": "LeftHand", "Fingers": "LeftHandMiddle2", "ThumbSide": [0, 0, 1], "Fold": [0, 145], "Wrist": 75 },
	 *     { "Side": "Right", "Upper": "RightArm", "Middle": "RightForeArm", "End": "RightHand", "Fingers": "RightHandMiddle2", "ThumbSide": [0, 0, 1], "Fold": [0, 145], "Wrist": 75 }
	 *   ],
	 *   "Body": [
	 *     { "Joint": "Hips", "Mass": 11.2 },
	 *     { "Joint": "Chest", "Mass": 32.3, "Swing": 25, "Twist": 20 },
	 *     { "Joint": "LeftArm", "Mass": 2.7, "Swing": 80, "Twist": 60, "Middle": [1, -0.6, 0.4] },
	 *     { "Joint": "LeftForeArm", "Mass": 1.6, "Thickness": 0.9, "Length": 1 },
	 *     { "Joint": "Sword", "Mass": 1.5, "Swing": 5, "Twist": 5, "Held": true }
	 *   ]
	 * }
	 * @endcode
	 * `Toe` is what the leg stands on when its heel lifts; a leg without one ends at its foot. `Fold` is the least and the most its knee
	 * folds, in degrees, 0 being the straight leg; from 0 to 180 when absent. It bounds what is corrected, never what a clip does.
	 * As many legs as the character has, eight at most. The gaits are read on the first one of each side.
	 * `Gaze`, optional, is what turns to look at something, from the back to the head, eight joints at most: the last one is the one that
	 * looks. `Turn` is the most a joint turns to a side, `Tilt` the most it tilts, up as down, in degrees. Each one takes a share of the
	 * whole in proportion. A joint that carries a leg is refused by rigFor(): the front legs of an animal hang from its back.
	 * `Arms`, optional, are those whose hands hold something, one a side. The centre of the palm is half-way from the hand to the joint
	 * `Fingers`. `ThumbSide` is where the thumb side of the hand is in the bind pose, in the character, the way a handle goes through it; ahead
	 * when absent, as for arms that are spread, the palms down. `Fold` is that of the elbow, `Wrist` the
	 * most the wrist bends, in degrees, 180 when absent.
	 * `Body`, optional, are the parts the physics moves once the character is left to fall (Scenes::Node::letFall()), the pelvis among them. `Mass` is
	 * the weight of a part beside the others, in any unit. `Swing` is how far it leans to any side from the middle of its range, `Twist` how far it turns about its
	 * own length to each side, in degrees; a knee or an elbow has none, it folds as its limb says. `Middle` is where the part points in the middle
	 * of its range, in the character in its bind pose: where it points there when absent. Its size is measured on the meshes: `Thickness` and `Length` multiply it, when
	 * the clothes make it wrong. `Held` is for what a character may be without, a sword: no part of it when its meshes have none.
	 * An unknown key, a missing name, a side or a fold that is none refuses the whole document (traced). A joint the skeleton does not
	 * have is refused by rigFor() and RagdollResource: the file does not know the skeleton.
	 * @note The same service as an IK Rig of Unreal Engine 5 and as an Avatar of Unity.
	 * @note Immutable once loaded: read by any thread after the resource is loaded (its status publishes it).
	 */
	class EMEN_API SkeletonDescriptionResource final : public Resources::ResourceTrait
	{
		friend class Resources::Container< SkeletonDescriptionResource >;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SkeletonDescriptionResource"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::None};

			/**
			 * @brief Constructs a skeleton description resource.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource.
			 * @param resourceFlags The resource flag bits. Default none. (Unused yet)
			 */
			SkeletonDescriptionResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags = 0) noexcept
				: ResourceTrait{serviceProvider, name, resourceFlags}
			{

			}

			/**
			 * @brief Returns the unique identifier for this class [Thread-safe].
			 * @return size_t
			 */
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(ClassId);
			}

			/** @copydoc EmEn::Base::ObservableTrait::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/** @copydoc EmEn::Base::ObservableTrait::is() const */
			[[nodiscard]]
			bool
			is (size_t classUID) const noexcept override
			{
				return classUID == getClassUID();
			}

			/** @copydoc EmEn::Resources::ResourceTrait::classLabel() const */
			[[nodiscard]]
			const char *
			classLabel () const noexcept override
			{
				return ClassId;
			}

			/** @copydoc EmEn::Resources::ResourceTrait::load()
			 * @note The neutral resource: it describes nothing, and gives no rig. */
			bool load () noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const std::filesystem::path &) */
			bool load (const std::filesystem::path & filepath) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const Json::Value &) */
			bool load (const Json::Value & data) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::memoryOccupied() const noexcept */
			[[nodiscard]]
			size_t
			memoryOccupied () const noexcept override
			{
				return sizeof(*this) + (m_description.legs.capacity() * sizeof(Base::Animation::LegDescription)) + (m_description.gaze.capacity() * sizeof(Base::Animation::GazeDescription)) + (m_description.arms.capacity() * sizeof(Base::Animation::ArmDescription)) + (m_description.parts.capacity() * sizeof(Base::Animation::BodyPartDescription));
			}

			/**
			 * @brief Returns the description: the names of the joints.
			 * @return const Base::Animation::SkeletonDescription &
			 */
			[[nodiscard]]
			const Base::Animation::SkeletonDescription &
			description () const noexcept
			{
				return m_description;
			}

			/**
			 * @brief Finds the described joints in a skeleton.
			 * @note Once per kind of character, at load: the rig is shared (Graphics::Renderable::SkeletalDataTrait).
			 * @param skeleton The skeleton. Its bind pose stands on the ground and faces +Z.
			 * @return std::shared_ptr< const SkeletonRig > Null, with an error that names the joint, when the skeleton is not the one the
			 * file describes.
			 */
			[[nodiscard]]
			std::shared_ptr< const SkeletonRig > rigFor (const SkeletonResource & skeleton) const noexcept;

		private:

			/** @brief What a leg and an arm have in common. */
			struct LimbFields final
			{
				/** @brief What to call it in a message. */
				const char * kind{""};
				Base::Animation::LimbNames joints{};
				Base::Animation::BodySide side{Base::Animation::BodySide::Left};
				float leastFold{0.0F};
				float mostFold{0.0F};
			};

			/**
			 * @brief Parses a document.
			 * @param data A reference to the document's root.
			 * @return bool False (traced, with the key at fault) when the document describes no skeleton.
			 */
			[[nodiscard]]
			bool parse (const Json::Value & data) noexcept;

			/**
			 * @brief Parses a leg of a document.
			 * @param data A reference to the node of the leg.
			 * @param leg Receives the leg.
			 * @return bool False (traced) when the node describes no leg.
			 */
			[[nodiscard]]
			bool parseLeg (const Json::Value & data, Base::Animation::LegDescription & leg) const noexcept;

			/**
			 * @brief Parses an arm of a document.
			 * @param data A reference to the node of the arm.
			 * @param arm Receives the arm.
			 * @return bool False (traced) when the node describes no arm.
			 */
			[[nodiscard]]
			bool parseArm (const Json::Value & data, Base::Animation::ArmDescription & arm) const noexcept;

			/**
			 * @brief Parses what a leg and an arm have in common: the three joints, the side, the fold.
			 * @param data A reference to the node of the limb.
			 * @param ownKeys The keys this kind of limb has besides.
			 * @param limb What the limb is without a word of the node: how to call it, its fold.
			 * @return std::optional< LimbFields > Nothing (traced) when the node describes no limb, or has a key that is unknown.
			 */
			[[nodiscard]]
			std::optional< LimbFields > parseLimb (const Json::Value & data, std::span< const char * const > ownKeys, LimbFields limb) const noexcept;

			/**
			 * @brief Parses the name of a joint of a limb.
			 * @param data A reference to the node of the limb.
			 * @param key The key.
			 * @param kind What to call the limb in a message.
			 * @return std::optional< std::string > Nothing (traced) when there is none.
			 */
			[[nodiscard]]
			std::optional< std::string > parseJoint (const Json::Value & data, const char * key, const char * kind) const noexcept;

			/**
			 * @brief Parses the joints that turn to look at something.
			 * @param data A reference to the node of the key.
			 * @param gaze Receives the joints.
			 * @return bool False (traced) when the node describes none.
			 */
			[[nodiscard]]
			bool parseGaze (const Json::Value & data, std::vector< Base::Animation::GazeDescription > & gaze) const noexcept;

			/**
			 * @brief Parses the parts of the body the physics moves.
			 * @param data A reference to the node of the key.
			 * @param parts Receives the parts.
			 * @return bool False (traced) when the node describes none.
			 */
			[[nodiscard]]
			bool parseBody (const Json::Value & data, std::vector< Base::Animation::BodyPartDescription > & parts) const noexcept;

			/**
			 * @brief Parses a part of the body.
			 * @param data A reference to the node of the part.
			 * @param part Receives the part.
			 * @return bool False (traced) when the node describes none.
			 */
			[[nodiscard]]
			bool parsePart (const Json::Value & data, Base::Animation::BodyPartDescription & part) const noexcept;

			/**
			 * @brief Parses a direction.
			 * @param data A reference to the node of the direction.
			 * @return std::optional< Base::Math::Vector< 3, float > > Nothing when the node is not three numbers.
			 */
			[[nodiscard]]
			static std::optional< Base::Math::Vector< 3, float > > parseDirection (const Json::Value & data) noexcept;

			Base::Animation::SkeletonDescription m_description;
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using SkeletonDescriptions = Container< Animations::SkeletonDescriptionResource >;
}
