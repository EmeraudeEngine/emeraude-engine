/*
 * src/Scenes/Replay.hpp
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
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

/* Local inclusions for usages. */
#include "Scenes/Component/Vehicle.hpp"
#include "Scenes/PhysicsDigest.hpp"

/**
 * @brief A replay: the inputs a vehicle's drive train used on every physics cycle, and the physics digest of every cycle
 * (Component::Vehicle::startInputRecording(), PhysicsDigest). Played back through Component::Vehicle::setInputScript()
 * on the same scene, it must give the same digests — on any OS, with EMERAUDE_PORTABLE_FLOATING_POINT.
 * @note The file is JSON. Every float is written as its shortest round-trip decimal (std::to_chars) in a STRING and read
 * back with std::from_chars: the same bits, whatever the locale or the JSON library's number parsing. Every digest is a
 * 16-digit hexadecimal string (a JSON number does not hold 64 bits).
 */
namespace EmEn::Scenes::Replay
{
	/** @brief The file's format name. */
	static constexpr auto FormatName{"emeraude-replay"};

	/** @brief The file's format version. */
	static constexpr uint32_t FormatVersion{1};

	/** @brief The largest file read: an hour of inputs changing every cycle, and of digests, with room. */
	static constexpr std::uintmax_t MaxFileBytes{64ULL * 1024ULL * 1024ULL};

	/** @brief What a replay file holds. */
	struct Record final
	{
		/** @brief The application that recorded it (metadata, free text). */
		std::string application;
		/** @brief The scene it was recorded in (the application's name for it). */
		std::string scene;
		/** @brief The scene's options as the application gives them, `name=value` (what rebuilds the same scene). */
		std::vector< std::string > options;
		/** @brief The name of the vehicle's entity. */
		std::string vehicle;
		/** @brief The vehicle's inputs. */
		Component::Vehicle::InputRecording inputs;
		/** @brief The physics digests. */
		PhysicsDigest::Recording digests;
	};

	/** @brief Two digest recordings compared at their common cycles (compare()). */
	struct Comparison final
	{
		/** @brief The number of cycles both hold. */
		uint64_t commonCycles{0};
		/** @brief The first common cycle whose digests differ; nullopt when every common cycle matches. */
		std::optional< uint64_t > firstDifferingCycle;
	};

	/**
	 * @brief Writes a replay file.
	 * @param record A reference to the replay.
	 * @param filepath A reference to the file path.
	 * @param error A reference to a string receiving the reason of a failure.
	 * @return bool
	 */
	[[nodiscard]]
	EMEN_API bool write (const Record & record, const std::filesystem::path & filepath, std::string & error) noexcept;

	/**
	 * @brief Reads a replay file: a TRUST BOUNDARY — the size, the format, every field, every value is checked, and the
	 * file is refused whole on the first fault.
	 * @param filepath A reference to the file path.
	 * @param error A reference to a string receiving the reason of a refusal.
	 * @return std::optional< Record >
	 */
	[[nodiscard]]
	EMEN_API std::optional< Record > read (const std::filesystem::path & filepath, std::string & error) noexcept;

	/**
	 * @brief Compares two digest recordings at their common cycles.
	 * @param reference A reference to the first recording.
	 * @param other A reference to the second recording.
	 * @return Comparison
	 */
	[[nodiscard]]
	EMEN_API Comparison compare (const PhysicsDigest::Recording & reference, const PhysicsDigest::Recording & other) noexcept;
}
