/*
 * src/Animations/Sequence.cpp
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

#include "Sequence.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <sstream>
#include <tuple>
#include <utility>

/* Local inclusions. */
#include "Animations/KeyFrame.hpp"
#include "BaseUtility.hpp"
#include "BlobTrait.hpp"
#include "Constants.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/Color.hpp"
#include "Tracer.hpp"

namespace EmEn::Animations
{
	using namespace Base;
	using namespace Base::Math;

	namespace
	{
		/**
		 * @brief Returns the orientation between two others, turning the shortest way at a constant speed.
		 * @note Less than half a turn between two keys, then: beyond, the shortest way is the other one. A full turn is an angle
		 * (LocalZAngle), or several keys.
		 * @param start The first orientation.
		 * @param end The second one.
		 * @param factor Where between the two, from 0 to 1.
		 * @return Variant
		 */
		[[nodiscard]]
		Variant
		interpolateOrientation (const Variant & start, const Variant & end, float factor) noexcept
		{
			/* NOTE: Straight between two orientations less than 1.7 degrees apart: the arc would divide by its own sine. */
			constexpr auto StraightUnder{0.0001F};

			auto orientation = Quaternion< float >::slerp(start.asQuaternionFloat(), end.asQuaternionFloat(), factor, StraightUnder);
			orientation.normalize();

			return Variant{orientation};
		}
	}

	Variant
	Sequence::getLinearInterpolation (const KeyFrames::const_iterator & itStart, const KeyFrames::const_iterator & itEnd, float factor) noexcept
	{
		if ( factor <= 0.0F )
		{
			return itStart->second.value();
		}

		if ( factor >= 1.0F )
		{
			return itEnd->second.value();
		}

		switch ( itStart->second.value().type() )
		{
			case Variant::Type::Integer8 :
				return Variant{static_cast< int8_t >(linearInterpolation< float >(
					itStart->second.value().asInteger8(),
					itEnd->second.value().asInteger8(),
					factor
				))};

			case Variant::Type::UnsignedInteger8 :
				return Variant{static_cast< uint8_t >(linearInterpolation< float >(
					itStart->second.value().asUnsignedInteger8(),
					itEnd->second.value().asUnsignedInteger8(),
					factor
				))};

			case Variant::Type::Integer16 :
				return Variant{static_cast< int16_t >(linearInterpolation< float >(
					itStart->second.value().asInteger16(),
					itEnd->second.value().asInteger16(),
					factor
				))};

			case Variant::Type::UnsignedInteger16 :
				return Variant{static_cast< uint16_t >(linearInterpolation< float >(
					itStart->second.value().asUnsignedInteger16(),
					itEnd->second.value().asUnsignedInteger16(),
					factor
				))};

			case Variant::Type::Integer32 :
				return Variant{static_cast< int32_t >(linearInterpolation< double >(
					itStart->second.value().asInteger32(),
					itEnd->second.value().asInteger32(),
					static_cast< double >(factor)
				))};

			case Variant::Type::UnsignedInteger32 :
				return Variant{static_cast< uint32_t >(linearInterpolation< double >(
					itStart->second.value().asUnsignedInteger32(),
					itEnd->second.value().asUnsignedInteger32(),
					static_cast< double >(factor)
				))};

			case Variant::Type::Integer64 :
				return Variant{static_cast< int64_t >(linearInterpolation< long double >(
					static_cast< long double >(itStart->second.value().asInteger64()),
					static_cast< long double >(itEnd->second.value().asInteger64()),
					static_cast< long double >(factor)
				))};

			case Variant::Type::UnsignedInteger64 :
				return Variant{static_cast< uint64_t >(linearInterpolation< long double >(
					static_cast< long double >(itStart->second.value().asUnsignedInteger64()),
					static_cast< long double >(itEnd->second.value().asUnsignedInteger64()),
					static_cast< long double >(factor)
				))};

			case Variant::Type::Float :
				return Variant{linearInterpolation(
					itStart->second.value().asFloat(),
					itEnd->second.value().asFloat(),
					factor
				)};

			case Variant::Type::Double :
				return Variant{linearInterpolation(
					itStart->second.value().asDouble(),
					itEnd->second.value().asDouble(),
					static_cast< double >(factor)
				)};

			case Variant::Type::LongDouble :
				return Variant{linearInterpolation(
					itStart->second.value().asLongDouble(),
					itEnd->second.value().asLongDouble(),
					static_cast< long double >(factor)
				)};

			case Variant::Type::Boolean :
			{
				const auto operandA = static_cast< float >(itStart->second.value().asBool());
				const auto operandB = static_cast< float >(itEnd->second.value().asBool());

				if ( linearInterpolation(operandA, operandB, factor) > 0.5F )
				{
					return Variant{true};
				}
			}
				return Variant{false};

			case Variant::Type::Vector2Float :
				return Variant{linearInterpolation(
					itStart->second.value().asVector2Float(),
					itEnd->second.value().asVector2Float(),
					factor
				)};

			case Variant::Type::Vector3Float :
				return Variant{linearInterpolation(
					itStart->second.value().asVector3Float(),
					itEnd->second.value().asVector3Float(),
					factor
				)};

			case Variant::Type::Vector4Float :
				return Variant{linearInterpolation(
					itStart->second.value().asVector4Float(),
					itEnd->second.value().asVector4Float(),
					factor
				)};

			case Variant::Type::Matrix2Float :
				return Variant{linearInterpolation(
					itStart->second.value().asMatrix2Float(),
					itEnd->second.value().asMatrix2Float(),
					factor
				)};

			case Variant::Type::Matrix3Float :
				return Variant{linearInterpolation(
					itStart->second.value().asMatrix3Float(),
					itEnd->second.value().asMatrix3Float(),
					factor
				)};

			case Variant::Type::Matrix4Float :
				return Variant{linearInterpolation(
					itStart->second.value().asMatrix4Float(),
					itEnd->second.value().asMatrix4Float(),
					factor
				)};

			case Variant::Type::CartesianFrameFloat :
				return Variant{CartesianFrame< float >::linearInterpolation(
					itStart->second.value().asCartesianFrameFloat(),
					itEnd->second.value().asCartesianFrameFloat(),
					factor
				)};

			case Variant::Type::Color :
				return Variant{PixelFactory::Color< float >::linearInterpolation(
					itStart->second.value().asColor(),
					itEnd->second.value().asColor(),
					factor
				)};

			case Variant::Type::QuaternionFloat :
				return interpolateOrientation(itStart->second.value(), itEnd->second.value(), factor);

			case Variant::Type::Null :
				return {};
		}

		return {};
	}

	Variant
	Sequence::getCosineInterpolation (const KeyFrames::const_iterator & itStart, const KeyFrames::const_iterator & itEnd, float factor) noexcept
	{
		if ( factor <= 0.0F )
		{
			return itStart->second.value();
		}

		if ( factor >= 1.0F )
		{
			return itEnd->second.value();
		}

		switch ( itStart->second.value().type() )
		{
			case Variant::Type::Integer8 :
				return Variant{static_cast< int8_t >(cosineInterpolation< float >(
					itStart->second.value().asInteger8(),
					itEnd->second.value().asInteger8(),
					factor
				))};

			case Variant::Type::UnsignedInteger8 :
				return Variant{static_cast< uint8_t >(cosineInterpolation< float >(
					itStart->second.value().asUnsignedInteger8(),
					itEnd->second.value().asUnsignedInteger8(),
					factor
				))};

			case Variant::Type::Integer16 :
				return Variant{static_cast< int16_t >(cosineInterpolation< float >(
					itStart->second.value().asInteger16(),
					itEnd->second.value().asInteger16(),
					factor
				))};

			case Variant::Type::UnsignedInteger16 :
				return Variant{static_cast< uint16_t >(cosineInterpolation< float >(
					itStart->second.value().asUnsignedInteger16(),
					itEnd->second.value().asUnsignedInteger16(),
					factor
				))};

			case Variant::Type::Integer32 :
				return Variant{static_cast< int32_t >(cosineInterpolation< double > (
					itStart->second.value().asInteger32(),
					itEnd->second.value().asInteger32(),
					static_cast< double >(factor)
				))};

			case Variant::Type::UnsignedInteger32 :
				return Variant{static_cast< uint32_t >(cosineInterpolation< double >(
					itStart->second.value().asUnsignedInteger32(),
					itEnd->second.value().asUnsignedInteger32(),
					static_cast< double >(factor)
				))};

			case Variant::Type::Integer64 :
				return Variant{static_cast< int64_t >(cosineInterpolation< long double >(
					static_cast< long double >(itStart->second.value().asInteger64()),
					static_cast< long double >(itEnd->second.value().asInteger64()),
					static_cast< long double >(factor)
				))};

			case Variant::Type::UnsignedInteger64 :
				return Variant{static_cast< uint64_t >(cosineInterpolation< long double >(
					static_cast< long double >(itStart->second.value().asUnsignedInteger64()),
					static_cast< long double >(itEnd->second.value().asUnsignedInteger64()),
					static_cast< long double >(factor)
				))};

			case Variant::Type::Float :
				return Variant{cosineInterpolation(
					itStart->second.value().asFloat(),
					itEnd->second.value().asFloat(),
					factor
				)};

			case Variant::Type::Double :
				return Variant{cosineInterpolation(
					itStart->second.value().asDouble(),
					itEnd->second.value().asDouble(),
					  static_cast< double >(factor)
				  )};

			case Variant::Type::LongDouble :
				return Variant{cosineInterpolation(
					itStart->second.value().asLongDouble(),
					itEnd->second.value().asLongDouble(),
					static_cast< long double >(factor)
				)};

			case Variant::Type::Boolean :
			{
				const auto operandA = static_cast< float >(itStart->second.value().asBool());
				const auto operandB = static_cast< float >(itEnd->second.value().asBool());

				if ( cosineInterpolation(operandA, operandB, factor) > 0.5F)
				{
					return Variant{true};
				}
			}
				return Variant{false};

			case Variant::Type::Vector2Float :
				return Variant{cosineInterpolation(
					itStart->second.value().asVector2Float(),
					itEnd->second.value().asVector2Float(),
					factor
				)};

			case Variant::Type::Vector3Float :
				return Variant{cosineInterpolation(
					itStart->second.value().asVector3Float(),
					itEnd->second.value().asVector3Float(),
					factor
				)};

			case Variant::Type::Vector4Float :
				return Variant{cosineInterpolation(
					itStart->second.value().asVector4Float(),
					itEnd->second.value().asVector4Float(),
					factor
				)};

			case Variant::Type::Matrix2Float :
				return Variant{cosineInterpolation(
					itStart->second.value().asMatrix2Float(),
					itEnd->second.value().asMatrix2Float(),
					factor
				)};

			case Variant::Type::Matrix3Float :
				return Variant{cosineInterpolation(
					itStart->second.value().asMatrix3Float(),
					itEnd->second.value().asMatrix3Float(),
					factor
				)};

			case Variant::Type::Matrix4Float :
				return Variant{cosineInterpolation(
					itStart->second.value().asMatrix4Float(),
					itEnd->second.value().asMatrix4Float(),
					factor
				)};

			case Variant::Type::CartesianFrameFloat :
				return Variant{CartesianFrame< float >::cosineInterpolation(
					itStart->second.value().asCartesianFrameFloat(),
					itEnd->second.value().asCartesianFrameFloat(),
					factor
				)};

			case Variant::Type::Color :
				return Variant{PixelFactory::Color< float >::cosineInterpolation(
					itStart->second.value().asColor(),
					itEnd->second.value().asColor(),
					factor
				)};

			case Variant::Type::QuaternionFloat :
				return interpolateOrientation(itStart->second.value(), itEnd->second.value(), cosineInterpolation(0.0F, 1.0F, factor));

			case Variant::Type::Null :
				return {};
		}

		return {};
	}

	Variant
	Sequence::getCubicInterpolation (const KeyFrames::const_iterator & /*itStart*/, const KeyFrames::const_iterator & /*itEnd*/, float /*factor*/) noexcept
	{
		/* FIXME: Create the method. */
		return {};
	}

	void
	Sequence::addKeyFrame (uint32_t timeCode, const Variant & value, InterpolationType interpolation) noexcept
	{
		if ( timeCode > m_durationMS )
		{
			TraceWarning{ClassId} << "The time code at " << timeCode << "ms is out of the timeline (" << m_durationMS << "ms) !";

			return;
		}

		m_keyFrames.emplace(
			std::piecewise_construct,
			std::forward_as_tuple(timeCode),
			std::forward_as_tuple(value, interpolation)
		);
	}

	void
	Sequence::addKeyFrame (float position, const Variant & value, InterpolationType interpolation) noexcept
	{
		/* NOTE: clampToUnit() keeps a NaN, and a NaN converted to uint32_t is undefined behaviour. */
		if ( std::isnan(position) )
		{
			TraceWarning{ClassId} << "A key frame position must be a number from 0.0 to 1.0 !";

			return;
		}

		const auto timePoint = static_cast< float >(m_durationMS) * clampToUnit(position);

		this->addKeyFrame(static_cast< uint32_t >(std::round(timePoint)), value, interpolation);
	}

	void
	Sequence::setCurrentTime (uint32_t timeCode) noexcept
	{
		if ( timeCode > m_durationMS )
		{
			TraceWarning{ClassId} << "The time code at " << timeCode << "ms is out of the timeline (" << m_durationMS << "ms) !";

			return;
		}

		/* NOTE: The first cycle at or past the time code: the clock stays a cycle count. */
		m_elapsedCycles = millisecondsToLogicCycles(timeCode);
		m_elapsedTime = timeCode;
	}

	void
	Sequence::setCurrentTime (float position) noexcept
	{
		/* NOTE: clampToUnit() keeps a NaN, and a NaN converted to uint32_t is undefined behaviour. */
		if ( std::isnan(position) )
		{
			TraceWarning{ClassId} << "A time position must be a number from 0.0 to 1.0 !";

			return;
		}

		const auto timePoint = static_cast< float >(m_durationMS) * clampToUnit(position);

		this->setCurrentTime(static_cast< uint32_t >(std::round(timePoint)));
	}

	bool
	Sequence::play () noexcept
	{
		if ( m_keyFrames.size() < 2 )
		{
			Tracer::warning(ClassId, "Incomplete animation !");

			return false;
		}

		m_isPlaying = true;

		return true;
	}

	bool
	Sequence::pause () noexcept
	{
		if ( m_isPlaying )
		{
			m_isPlaying = false;

			return true;
		}

		return false;
	}

	Variant
	Sequence::getNextValue () noexcept
	{
		if ( !m_isPlaying )
		{
			return {};
		}

		Variant result;
		/* cppcheck-suppress duplicateAssignExpression ; both bounds start at "not found", on purpose. */
		auto itStart = m_keyFrames.cend();
		auto itEnd = m_keyFrames.cend();

		for ( auto frameIt = m_keyFrames.cbegin(); frameIt != m_keyFrames.cend(); ++frameIt )
		{
			if ( m_elapsedTime > frameIt->first )
			{
				itStart = frameIt;
			}

			if ( itEnd == m_keyFrames.cend() && m_elapsedTime <= frameIt->first )
			{
				itEnd = frameIt;

				break;
			}
		}

		if ( itStart != m_keyFrames.cend() && itEnd != m_keyFrames.cend() )
		{
			const auto normalizedStart = m_elapsedTime - itStart->first;
			const auto normalizedEnd = itEnd->first - itStart->first;

			auto factor = clampToUnit(static_cast< float >(normalizedStart) / static_cast< float >(normalizedEnd));

			if ( !Utility::isZero(m_noise) )
			{
				factor += Utility::quickRandom(-m_noise, m_noise);
			}

			/* Interpolate the targeted value. */
			switch ( itStart->second.interpolation() )
			{
				case InterpolationType::Linear :
					result = getLinearInterpolation(itStart, itEnd, factor);
					break;

				case InterpolationType::Cosine :
					result = getCosineInterpolation(itStart, itEnd, factor);
					break;

				case InterpolationType::Cubic :
					result = getCubicInterpolation(itStart, itEnd, factor);
					break;
			}
		}
		else if ( itStart == m_keyFrames.cend() )
		{
			/* Return the first key frame value. */
			result = m_keyFrames.cbegin()->second.value();
		}
		else
		{
			/* Return the last key frame value. */
			result = m_keyFrames.rbegin()->second.value();
		}

		this->advanceTime();

		return result;
	}

	void
	Sequence::advanceTime () noexcept
	{
		/* NOTE: Count the cycle, derive the milliseconds: adding the integer 16 ms per cycle ran every sequence 4.2 % slow
		 * (a Sequence(15000) lasted 15.6 s). Exactly 900 cycles for 15 000 ms now. */
		++m_elapsedCycles;
		m_elapsedTime = static_cast< uint32_t >(std::min< uint64_t >(logicCyclesToMilliseconds(m_elapsedCycles), m_durationMS));

		/* Checks for the end of the cycle. */
		if ( m_elapsedTime < m_durationMS )
		{
			return;
		}

		if ( m_repeat < 0 )
		{
			/* NOTE: A loop animation just restarts the time. */
			m_elapsedCycles = 0;
			m_elapsedTime = 0;
		}
		else
		{
			if ( m_repeat > 0 )
			{
				/* NOTE: Restart the time for a new repetition. */
				m_repeat--;

				m_elapsedCycles = 0;
				m_elapsedTime = 0;
			}
			else
			{
				/* NOTE: The sequence has reached the end. */
				m_isPlaying = false;

				m_elapsedTime = m_durationMS;
			}
		}
	}

	std::ostream &
	operator<< (std::ostream & out, const Sequence & obj)
	{
		for ( auto it = obj.m_keyFrames.cbegin(); it != obj.m_keyFrames.cend(); ++it )
		{
			out <<
				"Frame #" << std::distance(obj.m_keyFrames.cbegin(), it) << " (" << it->first << ")\n"
				"Value : " << it->second.value() << '\n';
		}

		return out;
	}

	std::string
	to_string (const Sequence & obj) noexcept
	{
		std::stringstream output;

		output << obj;

		return output.str();
	}
}
