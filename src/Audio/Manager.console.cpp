/*
 * src/Audio/Manager.console.cpp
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

#include "Manager.hpp"

/* STL inclusions. */
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "Audio/TrackMixer.hpp"
#include "Audio/Types.hpp"
#include "Console/CommandResult.hpp"
#include "Console/Output.hpp"
#include "Console/Parameter.hpp"
#include "Console/Types.hpp"
#include "CoreTypes.hpp"
#include "FastJSON.hpp"
#include "Logging/Severity.hpp"

namespace EmEn::Audio
{
	using namespace Base;

	void
	Manager::onRegisterToConsole () noexcept
	{
		const auto volumes = [this] () {
			Json::Value state{Json::objectValue};
			state["master"] = static_cast< double >(this->mainLevel());
			state[to_cstring(SoundFamily::Effects)] = static_cast< double >(this->familyVolume(SoundFamily::Effects));
			state[to_cstring(SoundFamily::Ambience)] = static_cast< double >(this->familyVolume(SoundFamily::Ambience));
			state["music"] = static_cast< double >(m_trackMixer.volume());

			return FastJSON::stringify(state);
		};

		this->bindCommand("getVolumes", "Returns the volumes as JSON, from 0 to 1: the master one, then what it covers, the effects, the ambience and the music.", [volumes] () {
			if ( !Manager::isAudioSystemAvailable() )
			{
				return Console::CommandResult::error("The audio system is unavailable.");
			}

			return Console::CommandResult::json(volumes());
		}, Console::CommandHint::ReadOnly);

		this->bindCommand("setVolume", "Sets one of the volumes, heard at once, on a playing sound too. The settings are not written: the next launch starts with theirs.",
			{
				Console::Parameter{"volume", "The volume to set."}.amongChoices({
					{"master", "everything"},
					{"effects", "what happens: shots, steps, engines, doors, interface beeps"},
					{"ambience", "what is around: wind, sea, the sound of being under water"},
					{"music", "the track mixer"}
				}),
				Console::Parameter{"level", "The level, from 0 (silent) to 1 (as recorded)."}.atLeast(0).atMost(1)
			},
			[this, volumes] (const std::string & volume, float level) {
				if ( !Manager::isAudioSystemAvailable() )
				{
					return Console::CommandResult::error("The audio system is unavailable.");
				}

				if ( volume == "master" )
				{
					this->setMainLevel(level);
				}
				else if ( volume == "music" )
				{
					m_trackMixer.setVolume(level);
				}
				else if ( !this->setFamilyVolume(volume == to_cstring(SoundFamily::Ambience) ? SoundFamily::Ambience : SoundFamily::Effects, level) )
				{
					return Console::CommandResult::error("The level was refused.");
				}

				return Console::CommandResult::json(volumes()).add(Console::Output{Severity::Success, "Volume '" + volume + "' set to " + std::to_string(level) + "."});
			}, Console::CommandHint::Idempotent);
	}
}
