/*
 * src/Audio/Types.hpp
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
#include <cstdint>

namespace EmEn::Audio
{
	/** @brief The playing mode enumeration. */
	enum class EMEN_API PlayMode : uint8_t
	{
		Once,
		Loop
	};

	/** @brief The distance model to use with an audio source for mixing. */
	enum class EMEN_API DistanceModel : uint8_t
	{
		Inverse,
		InverseClamped,
		Linear,
		LinearClamped,
		Exponent,
		ExponentClamped
	};

	/**
	 * @brief What a sound is for the one who listens: each family has its own volume (Manager::setFamilyVolume()).
	 * @note The music is not one of them: it is streamed by the track mixer, which holds its volume
	 * (TrackMixer::setVolume()).
	 */
	enum class EMEN_API SoundFamily : uint8_t
	{
		Effects, /**< What happens: a shot, a step, an engine, a door, an interface's beep. */
		Ambience /**< What is around: the wind, the sea, the sound of being under water. */
	};

	/**
	 * @brief Returns the name of a sound family, as the console says it.
	 * @param family The family.
	 * @return const char *
	 */
	[[nodiscard]]
	constexpr
	const char *
	to_cstring (SoundFamily family) noexcept
	{
		switch ( family )
		{
			case SoundFamily::Effects :
				return "effects";

			case SoundFamily::Ambience :
				return "ambience";
		}

		return "unknown";
	}
}
