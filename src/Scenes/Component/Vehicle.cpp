/*
 * src/Scenes/Component/Vehicle.cpp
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

#include "Vehicle.hpp"

/* STL inclusions. */
#include <bit>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Math/CartesianFrame.hpp"
#include "Math/Vector.hpp"
#include "Scenes/Node.hpp"

namespace EmEn::Scenes::Component
{
	using namespace Base::Math;

	Vehicle::~Vehicle () = default;

	bool
	Vehicle::attachWheelNode (size_t wheelIndex, const std::shared_ptr< Node > & node) noexcept
	{
		if ( wheelIndex >= m_controller.settings().wheels.size() )
		{
			return false;
		}

		while ( m_wheelNodes.size() <= wheelIndex )
		{
			m_wheelNodes.emplace_back();
		}

		m_wheelNodes[wheelIndex] = node;

		return true;
	}

	bool
	Vehicle::setInputScript (std::vector< ScriptedInput > script) noexcept
	{
		for ( size_t index = 0; index < script.size(); ++index )
		{
			const auto & entry = script[index];

			if ( !std::isfinite(entry.forward) || !std::isfinite(entry.right) || !std::isfinite(entry.brake) || !std::isfinite(entry.handBrake) ||
				(index > 0 && entry.fromCycle < script[index - 1].fromCycle) )
			{
				return false;
			}
		}

		const Base::MutexLock lock{m_inputsAccess};

		m_script = std::move(script);

		return true;
	}

	void
	Vehicle::startInputRecording () noexcept
	{
		const Base::MutexLock lock{m_inputsAccess};

		m_recording = InputRecording{};
		/* Every entry is reserved here: stepInputs() never allocates on the logic thread. */
		m_recording.entries.reserve(MaxRecordedInputs);
		m_recordingInputs = true;
	}

	Vehicle::InputRecording
	Vehicle::takeInputRecording () noexcept
	{
		const Base::MutexLock lock{m_inputsAccess};

		m_recordingInputs = false;

		return std::exchange(m_recording, InputRecording{});
	}

	void
	Vehicle::stepInputs (uint64_t cycle) noexcept
	{
		const Base::MutexLock lock{m_inputsAccess};

		/* The script's entry for this cycle (the last one started): it wins over any setInput() of this cycle. */
		if ( !m_script.empty() )
		{
			const ScriptedInput * current = nullptr;

			for ( const auto & entry : m_script )
			{
				if ( entry.fromCycle > cycle )
				{
					break;
				}

				current = &entry;
			}

			if ( current != nullptr )
			{
				static_cast< void >(m_controller.setInput(current->forward, current->right, current->brake, current->handBrake));
			}
		}

		if ( !m_recordingInputs )
		{
			return;
		}

		const ScriptedInput now{
			.fromCycle = cycle,
			.forward = m_controller.forwardInput(),
			.right = m_controller.rightInput(),
			.brake = m_controller.brakeInput(),
			.handBrake = m_controller.handBrakeInput()
		};

		/* Compared to the BIT: a replay must give the drive train the same bits (−0 and +0 included). */
		const auto sameBits = [] (const ScriptedInput & lhs, const ScriptedInput & rhs) noexcept {
			return std::bit_cast< uint32_t >(lhs.forward) == std::bit_cast< uint32_t >(rhs.forward) &&
				std::bit_cast< uint32_t >(lhs.right) == std::bit_cast< uint32_t >(rhs.right) &&
				std::bit_cast< uint32_t >(lhs.brake) == std::bit_cast< uint32_t >(rhs.brake) &&
				std::bit_cast< uint32_t >(lhs.handBrake) == std::bit_cast< uint32_t >(rhs.handBrake);
		};

		auto & entries = m_recording.entries;

		if ( entries.empty() )
		{
			m_recording.firstCycle = cycle;
		}

		if ( entries.empty() || !sameBits(entries.back(), now) )
		{
			/* Within the capacity reserved by startInputRecording(): the recording stops when it is full. */
			if ( entries.size() >= MaxRecordedInputs )
			{
				m_recording.truncated = true;
				m_recordingInputs = false;

				return;
			}

			entries.push_back(now);
		}

		m_recording.endCycle = cycle + 1;
	}

	void
	Vehicle::processLogics (const Scene & /*scene*/) noexcept
	{
		/* The wheel nodes: on the suspension, steered about it, spinning about their axle. */
		const auto & settings = m_controller.settings();
		const auto & wheels = m_controller.wheels();

		for ( size_t index = 0; index < m_wheelNodes.size() && index < wheels.size(); ++index )
		{
			const auto node = m_wheelNodes[index].lock();

			if ( node == nullptr )
			{
				continue;
			}

			const auto & wheel = settings.wheels[index];
			const auto & state = wheels[index];
			const Vector< 3, float > up = -wheel.suspensionDirection;
			const auto axle = Vector< 3, float >::crossProduct(wheel.forward, up).normalized();

			CartesianFrame< float > frame;

			/* Steered about the suspension, then rolling: forward turns the top of the wheel forward, negative about the
			 * axle (right-handed). */
			frame.rotate(state.steerAngle, up, false);
			/* The axle in the wheel's own frame: the frame turned with the steering, the axle with it. */
			frame.rotate(-state.rotationAngle, axle, true);
			/* ⚠️ Placed AFTER the rotations: a parent-space rotate() also turns the position about the parent's origin
			 * (the chassis centre), which swung a steered wheel 0.7 m sideways. */
			frame.setPosition(wheel.attachment + (wheel.suspensionDirection * state.suspensionLength));

			node->setLocalCoordinates(frame);
		}
	}
}
