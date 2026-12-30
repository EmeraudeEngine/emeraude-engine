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
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Animation/LimbReach.hpp"
#include "BlobTrait.hpp"
#include "FastJSON.hpp"
#include "IO/IO.hpp"
#include "SkeletonResource.hpp"
#include "Tracer.hpp"

namespace EmEn::Animations
{
	using Base::Animation::BodySide;
	using Base::Animation::GazeDescription;
	using Base::Animation::LegDescription;

	using RigGaze = Base::Animation::RigGaze< float >;

	namespace
	{
		constexpr auto JKPelvis{"Pelvis"};
		constexpr auto JKLegs{"Legs"};
		constexpr auto JKSide{"Side"};
		constexpr auto JKFold{"Fold"};
		constexpr auto JKToe{"Toe"};
		constexpr auto JKGaze{"Gaze"};
		constexpr auto JKJoint{"Joint"};
		constexpr auto JKTurn{"Turn"};
		constexpr auto JKTilt{"Tilt"};
		constexpr auto SideLeft{"Left"};
		constexpr auto SideRight{"Right"};

		/** @brief A key of a leg, and the name of the joint it holds. */
		struct JointKey
		{
			const char * name;
			std::reference_wrapper< std::string > (* joint) (LegDescription & leg);
		};

		constexpr std::array< JointKey, 4 > JointKeys{{
			{.name = "Upper", .joint = [] (LegDescription & leg) { return std::ref(leg.joints.upper); }},
			{.name = "Middle", .joint = [] (LegDescription & leg) { return std::ref(leg.joints.middle); }},
			{.name = "End", .joint = [] (LegDescription & leg) { return std::ref(leg.joints.end); }},
			{.name = JKToe, .joint = [] (LegDescription & leg) { return std::ref(leg.toe); }}
		}};

		/**
		 * @brief Returns whether a key is one of a leg's.
		 * @param key The key.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isLegKey (std::string_view key) noexcept
		{
			return key == JKSide || key == JKFold || std::ranges::any_of(JointKeys, [key] (const auto & jointKey) {
				return key == jointKey.name;
			});
		}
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
			if ( key != JKPelvis && key != JKLegs && key != JKGaze )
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

		m_description = std::move(description);

		return true;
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

	bool
	SkeletonDescriptionResource::parseLeg (const Json::Value & data, LegDescription & leg) const noexcept
	{
		if ( !data.isObject() )
		{
			TraceError{ClassId} << "A leg of the skeleton description '" << this->name() << "' is not an object !";

			return false;
		}

		for ( const auto & key : data.getMemberNames() )
		{
			if ( !isLegKey(key) )
			{
				TraceError{ClassId} << "The key '" << key << "' of a leg of the skeleton description '" << this->name() << "' is unknown !";

				return false;
			}
		}

		for ( const auto & key : JointKeys )
		{
			/* NOTE: A leg may end at its foot. */
			if ( std::string_view{key.name} == JKToe && !data.isMember(JKToe) )
			{
				continue;
			}

			auto joint = Base::FastJSON::getValue< std::string >(data, key.name);

			if ( !joint.has_value() || joint->empty() )
			{
				TraceError{ClassId} << "The key '" << key.name << "' of a leg of the skeleton description '" << this->name() << "' needs the name of a joint !";

				return false;
			}

			key.joint(leg).get() = *std::move(joint);
		}

		const auto side = Base::FastJSON::getValue< std::string >(data, JKSide);

		if ( side != SideLeft && side != SideRight )
		{
			TraceError{ClassId} << "The key '" << JKSide << "' of the leg '" << leg.joints.upper << "' of the skeleton description '" << this->name() << "' needs '" << SideLeft << "' or '" << SideRight << "' !";

			return false;
		}

		leg.side = side == SideLeft ? BodySide::Left : BodySide::Right;

		if ( data.isMember(JKFold) )
		{
			const auto & fold = data[JKFold];
			const auto isRange = fold.isArray() && fold.size() == 2;
			const auto least = isRange ? Base::FastJSON::asValue< float >(fold[0]) : std::nullopt;
			const auto most = isRange ? Base::FastJSON::asValue< float >(fold[1]) : std::nullopt;

			if ( !least.has_value() || !most.has_value() || !Base::Animation::LimbFoldF::fromDegrees(*least, *most).has_value() )
			{
				TraceError{ClassId} << "The key '" << JKFold << "' of the leg '" << leg.joints.upper << "' of the skeleton description '" << this->name() << "' needs two angles in degrees, the least then the most, from 0 to 180 !";

				return false;
			}

			leg.leastFold = *least;
			leg.mostFold = *most;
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
