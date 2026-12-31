/*
 * src/Animations/SkeletonDescriptionResource.cpp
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

#include "SkeletonDescriptionResource.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <fstream>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Animation/LimbReach.hpp"
#include "Animation/RagdollRig.hpp"
#include "BlobTrait.hpp"
#include "FastJSON.hpp"
#include "IO/IO.hpp"
#include "Math/Vector.hpp"
#include "SkeletonResource.hpp"
#include "Tracer.hpp"

namespace EmEn::Animations
{
	using Base::Animation::ArmDescription;
	using Base::Animation::BodyPartDescription;
	using Base::Animation::BodySide;
	using Base::Animation::GazeDescription;
	using Base::Animation::LegDescription;

	using RagdollRig = Base::Animation::RagdollRig< float >;
	using RigGaze = Base::Animation::RigGaze< float >;

	namespace
	{
		constexpr auto JKPelvis{"Pelvis"};
		constexpr auto JKLegs{"Legs"};
		constexpr auto JKArms{"Arms"};
		constexpr auto JKSide{"Side"};
		constexpr auto JKUpper{"Upper"};
		constexpr auto JKMiddle{"Middle"};
		constexpr auto JKEnd{"End"};
		constexpr auto JKFold{"Fold"};
		constexpr auto JKToe{"Toe"};
		constexpr auto JKFingers{"Fingers"};
		constexpr auto JKThumbSide{"ThumbSide"};
		constexpr auto JKWrist{"Wrist"};
		constexpr auto JKGaze{"Gaze"};
		constexpr auto JKJoint{"Joint"};
		constexpr auto JKTurn{"Turn"};
		constexpr auto JKTilt{"Tilt"};
		constexpr auto JKBody{"Body"};
		constexpr auto JKMass{"Mass"};
		constexpr auto JKSwing{"Swing"};
		constexpr auto JKTwist{"Twist"};
		constexpr auto JKThickness{"Thickness"};
		constexpr auto JKLength{"Length"};
		constexpr auto JKHeld{"Held"};
		constexpr auto SideLeft{"Left"};
		constexpr auto SideRight{"Right"};

		/** @brief The keys every limb has. */
		constexpr std::array< const char *, 5 > LimbKeys{JKSide, JKFold, JKUpper, JKMiddle, JKEnd};
	}

	bool
	SkeletonDescriptionResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		return this->setLoadSuccess(true);
	}

	bool
	SkeletonDescriptionResource::load (const std::filesystem::path & filepath) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		std::ifstream file;

		if ( !Base::IO::openInputFile(filepath, file, std::ios::in) )
		{
			TraceError{ClassId} << "Unable to open the skeleton description '" << filepath << "' !";

			return this->setLoadSuccess(false);
		}

		Json::Value root;
		const Json::CharReaderBuilder readerBuilder;
		std::string errors;

		if ( !Json::parseFromStream(readerBuilder, file, &root, &errors) )
		{
			TraceError{ClassId} << "Failed to parse the skeleton description '" << filepath << "': " << errors;

			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(this->parse(root));
	}

	bool
	SkeletonDescriptionResource::load (const Json::Value & data) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		return this->setLoadSuccess(this->parse(data));
	}

	bool
	SkeletonDescriptionResource::parse (const Json::Value & data) noexcept
	{
		if ( !data.isObject() )
		{
			TraceError{ClassId} << "The skeleton description '" << this->name() << "' is not an object !";

			return false;
		}

		for ( const auto & key : data.getMemberNames() )
		{
			if ( key != JKPelvis && key != JKLegs && key != JKGaze && key != JKArms && key != JKBody )
			{
				TraceError{ClassId} << "The key '" << key << "' of the skeleton description '" << this->name() << "' is unknown !";

				return false;
			}
		}

		auto pelvis = Base::FastJSON::getValue< std::string >(data, JKPelvis);

		if ( !pelvis.has_value() || pelvis->empty() )
		{
			TraceError{ClassId} << "The key '" << JKPelvis << "' of the skeleton description '" << this->name() << "' needs the name of a joint !";

			return false;
		}

		const auto & legs = data[JKLegs];

		if ( !legs.isArray() || legs.empty() || legs.size() > SkeletonRig::MaxLegs )
		{
			TraceError{ClassId} << "The key '" << JKLegs << "' of the skeleton description '" << this->name() << "' needs 1 to " << SkeletonRig::MaxLegs << " legs !";

			return false;
		}

		Base::Animation::SkeletonDescription description;
		description.pelvis = *std::move(pelvis);
		description.legs.reserve(legs.size());

		for ( const auto & node : legs )
		{
			if ( !this->parseLeg(node, description.legs.emplace_back()) )
			{
				return false;
			}
		}

		if ( data.isMember(JKGaze) && !this->parseGaze(data[JKGaze], description.gaze) )
		{
			return false;
		}

		if ( data.isMember(JKArms) )
		{
			const auto & arms = data[JKArms];

			if ( !arms.isArray() || arms.empty() || arms.size() > SkeletonRig::MaxArms )
			{
				TraceError{ClassId} << "The key '" << JKArms << "' of the skeleton description '" << this->name() << "' needs 1 to " << SkeletonRig::MaxArms << " arms !";

				return false;
			}

			description.arms.reserve(arms.size());

			for ( const auto & node : arms )
			{
				if ( !this->parseArm(node, description.arms.emplace_back()) )
				{
					return false;
				}
			}
		}

		if ( data.isMember(JKBody) && !this->parseBody(data[JKBody], description.parts) )
		{
			return false;
		}

		m_description = std::move(description);

		return true;
	}

	bool
	SkeletonDescriptionResource::parseBody (const Json::Value & data, std::vector< BodyPartDescription > & parts) const noexcept
	{
		if ( !data.isArray() || data.empty() || data.size() > RagdollRig::MaxParts )
		{
			TraceError{ClassId} << "The key '" << JKBody << "' of the skeleton description '" << this->name() << "' needs 1 to " << RagdollRig::MaxParts << " parts !";

			return false;
		}

		parts.reserve(data.size());

		/* NOTE: A loop: the iterators of a JSON node are no std::ranges ones. */
		for ( const auto & node : data )
		{
			if ( !this->parsePart(node, parts.emplace_back()) )
			{
				return false;
			}
		}

		return true;
	}

	bool
	SkeletonDescriptionResource::parsePart (const Json::Value & data, BodyPartDescription & part) const noexcept
	{
		static constexpr auto Kind{"a part of the body"};

		if ( !data.isObject() )
		{
			TraceError{ClassId} << "The node of " << Kind << " of the skeleton description '" << this->name() << "' is not an object !";

			return false;
		}

		auto joint = this->parseJoint(data, JKJoint, Kind);

		if ( !joint.has_value() )
		{
			return false;
		}

		part.joint = *std::move(joint);

		/* NOTE: The range of the numbers is checked with the skeleton (RagdollResource), which names the joint as well. */
		const std::array< std::pair< const char *, float * >, 5 > numbers{{
			{JKMass, &part.mass}, {JKSwing, &part.swing}, {JKTwist, &part.twist}, {JKThickness, &part.thickness}, {JKLength, &part.length}
		}};

		for ( const auto & key : data.getMemberNames() )
		{
			/* NOTE: A pointer from a loop: the iterator of a std::array is a raw pointer for some standard libraries, a class for others. */
			const std::pair< const char *, float * > * number = nullptr;

			for ( const auto & candidate : numbers )
			{
				if ( key == candidate.first )
				{
					number = &candidate;

					break;
				}
			}

			auto isRead = key == JKJoint;

			if ( number != nullptr )
			{
				const auto value = Base::FastJSON::getValue< float >(data, number->first);

				isRead = value.has_value();
				*number->second = value.value_or(0.0F);
			}
			else if ( key == JKMiddle )
			{
				part.middle = parseDirection(data[JKMiddle]);
				isRead = part.middle.has_value();
			}
			else if ( key == JKHeld )
			{
				const auto value = Base::FastJSON::getValue< bool >(data, JKHeld);

				isRead = value.has_value();
				part.isHeld = value.value_or(false);
			}

			if ( !isRead )
			{
				TraceError{ClassId} << "The key '" << key << "' of " << Kind << " ('" << part.joint << "') of the skeleton description '" << this->name() << "' is unknown, or its value is not of its kind !";

				return false;
			}
		}

		if ( !data.isMember(JKMass) )
		{
			TraceError{ClassId} << "The key '" << JKMass << "' of " << Kind << " ('" << part.joint << "') of the skeleton description '" << this->name() << "' is missing !";

			return false;
		}

		return true;
	}

	std::optional< Base::Math::Vector< 3, float > >
	SkeletonDescriptionResource::parseDirection (const Json::Value & data) noexcept
	{
		if ( !data.isArray() || data.size() != 3 )
		{
			return std::nullopt;
		}

		const auto x = Base::FastJSON::asValue< float >(data[0]);
		const auto y = Base::FastJSON::asValue< float >(data[1]);
		const auto z = Base::FastJSON::asValue< float >(data[2]);

		if ( !x.has_value() || !y.has_value() || !z.has_value() )
		{
			return std::nullopt;
		}

		return Base::Math::Vector< 3, float >{*x, *y, *z};
	}

	bool
	SkeletonDescriptionResource::parseGaze (const Json::Value & data, std::vector< GazeDescription > & gaze) const noexcept
	{
		if ( !data.isArray() || data.empty() || data.size() > RigGaze::MaxJoints )
		{
			TraceError{ClassId} << "The key '" << JKGaze << "' of the skeleton description '" << this->name() << "' needs 1 to " << RigGaze::MaxJoints << " joints, from the back to the head !";

			return false;
		}

		gaze.reserve(data.size());

		for ( const auto & node : data )
		{
			if ( !node.isObject() )
			{
				TraceError{ClassId} << "A joint of the key '" << JKGaze << "' of the skeleton description '" << this->name() << "' is not an object !";

				return false;
			}

			for ( const auto & key : node.getMemberNames() )
			{
				if ( key != JKJoint && key != JKTurn && key != JKTilt )
				{
					TraceError{ClassId} << "The key '" << key << "' of a joint of the key '" << JKGaze << "' of the skeleton description '" << this->name() << "' is unknown !";

					return false;
				}
			}

			auto joint = Base::FastJSON::getValue< std::string >(node, JKJoint);
			const auto turn = Base::FastJSON::getValue< float >(node, JKTurn);
			const auto tilt = Base::FastJSON::getValue< float >(node, JKTilt);

			/* NOTE: The range of the angles is checked with the skeleton (rigFor()), which names the joint as well. */
			if ( !joint.has_value() || joint->empty() || !turn.has_value() || !tilt.has_value() )
			{
				TraceError{ClassId} << "A joint of the key '" << JKGaze << "' of the skeleton description '" << this->name() << "' needs '" << JKJoint << "', a name, '" << JKTurn << "' and '" << JKTilt << "', two angles in degrees !";

				return false;
			}

			gaze.push_back({.joint = *std::move(joint), .turn = *turn, .tilt = *tilt});
		}

		return true;
	}

	std::optional< std::string >
	SkeletonDescriptionResource::parseJoint (const Json::Value & data, const char * key, const char * kind) const noexcept
	{
		auto joint = Base::FastJSON::getValue< std::string >(data, key);

		if ( !joint.has_value() || joint->empty() )
		{
			TraceError{ClassId} << "The key '" << key << "' of " << kind << " of the skeleton description '" << this->name() << "' needs the name of a joint !";

			return std::nullopt;
		}

		return joint;
	}

	std::optional< SkeletonDescriptionResource::LimbFields >
	SkeletonDescriptionResource::parseLimb (const Json::Value & data, std::span< const char * const > ownKeys, LimbFields limb) const noexcept
	{
		if ( !data.isObject() )
		{
			TraceError{ClassId} << "The node of " << limb.kind << " of the skeleton description '" << this->name() << "' is not an object !";

			return std::nullopt;
		}

		for ( const auto & key : data.getMemberNames() )
		{
			const auto isKey = [&key] (const char * known) {
				return key == known;
			};

			if ( std::ranges::none_of(LimbKeys, isKey) && std::ranges::none_of(ownKeys, isKey) )
			{
				TraceError{ClassId} << "The key '" << key << "' of " << limb.kind << " of the skeleton description '" << this->name() << "' is unknown !";

				return std::nullopt;
			}
		}

		auto upper = this->parseJoint(data, JKUpper, limb.kind);
		auto middle = upper.has_value() ? this->parseJoint(data, JKMiddle, limb.kind) : std::nullopt;
		auto end = middle.has_value() ? this->parseJoint(data, JKEnd, limb.kind) : std::nullopt;

		if ( !upper.has_value() || !middle.has_value() || !end.has_value() )
		{
			return std::nullopt;
		}

		limb.joints = {.upper = *std::move(upper), .middle = *std::move(middle), .end = *std::move(end)};

		const auto side = Base::FastJSON::getValue< std::string >(data, JKSide);

		if ( side != SideLeft && side != SideRight )
		{
			TraceError{ClassId} << "The key '" << JKSide << "' of " << limb.kind << " ('" << limb.joints.upper << "') of the skeleton description '" << this->name() << "' needs '" << SideLeft << "' or '" << SideRight << "' !";

			return std::nullopt;
		}

		limb.side = side == SideLeft ? BodySide::Left : BodySide::Right;

		if ( data.isMember(JKFold) )
		{
			const auto & fold = data[JKFold];
			const auto isRange = fold.isArray() && fold.size() == 2;
			const auto least = isRange ? Base::FastJSON::asValue< float >(fold[0]) : std::nullopt;
			const auto most = isRange ? Base::FastJSON::asValue< float >(fold[1]) : std::nullopt;

			if ( !least.has_value() || !most.has_value() || !Base::Animation::LimbFoldF::fromDegrees(*least, *most).has_value() )
			{
				TraceError{ClassId} << "The key '" << JKFold << "' of " << limb.kind << " ('" << limb.joints.upper << "') of the skeleton description '" << this->name() << "' needs two angles in degrees, the least then the most, from 0 to 180 !";

				return std::nullopt;
			}

			limb.leastFold = *least;
			limb.mostFold = *most;
		}

		return limb;
	}

	bool
	SkeletonDescriptionResource::parseLeg (const Json::Value & data, LegDescription & leg) const noexcept
	{
		static constexpr std::array< const char *, 1 > OwnKeys{JKToe};
		static constexpr auto Kind{"a leg"};

		auto limb = this->parseLimb(data, OwnKeys, {.kind = Kind, .leastFold = leg.leastFold, .mostFold = leg.mostFold});

		if ( !limb.has_value() )
		{
			return false;
		}

		leg.joints = std::move(limb->joints);
		leg.side = limb->side;
		leg.leastFold = limb->leastFold;
		leg.mostFold = limb->mostFold;

		/* NOTE: A leg may end at its foot. */
		if ( data.isMember(JKToe) )
		{
			auto toe = this->parseJoint(data, JKToe, Kind);

			if ( !toe.has_value() )
			{
				return false;
			}

			leg.toe = *std::move(toe);
		}

		return true;
	}

	bool
	SkeletonDescriptionResource::parseArm (const Json::Value & data, ArmDescription & arm) const noexcept
	{
		static constexpr std::array< const char *, 3 > OwnKeys{JKFingers, JKThumbSide, JKWrist};
		static constexpr auto Kind{"an arm"};

		auto limb = this->parseLimb(data, OwnKeys, {.kind = Kind, .leastFold = arm.leastFold, .mostFold = arm.mostFold});

		if ( !limb.has_value() )
		{
			return false;
		}

		arm.joints = std::move(limb->joints);
		arm.side = limb->side;
		arm.leastFold = limb->leastFold;
		arm.mostFold = limb->mostFold;

		auto fingers = this->parseJoint(data, JKFingers, Kind);

		if ( !fingers.has_value() )
		{
			return false;
		}

		arm.fingers = *std::move(fingers);

		if ( data.isMember(JKThumbSide) )
		{
			const auto side = parseDirection(data[JKThumbSide]);

			/* NOTE: Whether it is a direction is checked with the skeleton (rigFor()), which names the joint as well. */
			if ( !side.has_value() )
			{
				TraceError{ClassId} << "The key '" << JKThumbSide << "' of " << Kind << " ('" << arm.joints.upper << "') of the skeleton description '" << this->name() << "' needs a direction, three numbers !";

				return false;
			}

			arm.thumbSide = *side;
		}

		if ( data.isMember(JKWrist) )
		{
			const auto wrist = Base::FastJSON::getValue< float >(data, JKWrist);

			/* NOTE: The range of the angle is checked with the skeleton (rigFor()), which names the joint as well. */
			if ( !wrist.has_value() )
			{
				TraceError{ClassId} << "The key '" << JKWrist << "' of " << Kind << " ('" << arm.joints.upper << "') of the skeleton description '" << this->name() << "' needs an angle in degrees !";

				return false;
			}

			arm.wrist = *wrist;
		}

		return true;
	}

	std::shared_ptr< const SkeletonRig >
	SkeletonDescriptionResource::rigFor (const SkeletonResource & skeleton) const noexcept
	{
		std::string fault;
		auto rig = SkeletonRig::build(skeleton.skeleton(), m_description, fault);

		if ( !rig.has_value() )
		{
			TraceError{ClassId} << "The skeleton '" << skeleton.name() << "' is not the one of the description '" << this->name() << "': " << fault << " !";

			return nullptr;
		}

		return std::make_shared< const SkeletonRig >(*std::move(rig));
	}
}
