/*
 * src/Scenes/Replay.cpp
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

#include "Replay.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cstddef>
#include <sstream>
#include <string_view>
#include <system_error>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "FastJSON.hpp"
#include "IO/IO.hpp"
#include "String.hpp"

namespace EmEn::Scenes::Replay
{
	namespace
	{
		/** @brief The number of hexadecimal digits of a digest. */
		constexpr size_t DigestDigits{16};

		/** @brief A digest as 16 lowercase hexadecimal digits, the most significant first. */
		[[nodiscard]]
		std::string
		digestText (uint64_t digest) noexcept
		{
			constexpr std::string_view Digits{"0123456789abcdef"};

			std::string text(DigestDigits, '0');

			for ( size_t index = 0; index < DigestDigits; ++index )
			{
				const auto shift = 4U * static_cast< uint32_t >(DigestDigits - 1 - index);

				text[index] = Digits[static_cast< size_t >((digest >> shift) & 0xFU)];
			}

			return text;
		}

		/** @brief A digest read back from exactly 16 hexadecimal digits (lowercase or uppercase). */
		[[nodiscard]]
		std::optional< uint64_t >
		parseDigest (std::string_view text) noexcept
		{
			if ( text.size() != DigestDigits )
			{
				return std::nullopt;
			}

			uint64_t value = 0;

			for ( const auto character : text )
			{
				uint64_t nibble = 0;

				if ( character >= '0' && character <= '9' )
				{
					nibble = static_cast< uint64_t >(character - '0');
				}
				else if ( character >= 'a' && character <= 'f' )
				{
					nibble = static_cast< uint64_t >(character - 'a') + 10U;
				}
				else if ( character >= 'A' && character <= 'F' )
				{
					nibble = static_cast< uint64_t >(character - 'A') + 10U;
				}
				else
				{
					return std::nullopt;
				}

				value = (value << 4U) | nibble;
			}

			return value;
		}

		/** @brief A JSON string, escaped (the metadata are free text). */
		[[nodiscard]]
		std::string
		jsonString (std::string_view text) noexcept
		{
			std::string output{'"'};

			for ( const auto character : text )
			{
				switch ( character )
				{
					case '"' :
						output += "\\\"";
						break;

					case '\\' :
						output += "\\\\";
						break;

					case '\n' :
						output += "\\n";
						break;

					default :
						if ( static_cast< unsigned char >(character) < 0x20U )
						{
							output += ' ';
						}
						else
						{
							output += character;
						}
						break;
				}
			}

			output += '"';

			return output;
		}

		/** @brief A float of the file: a string holding its shortest round-trip decimal. */
		[[nodiscard]]
		std::optional< float >
		readFloat (const Json::Value & node) noexcept
		{
			if ( !node.isString() )
			{
				return std::nullopt;
			}

			return Base::String::parseFloat(node.asString());
		}

		/** @brief Reads the inputs object. */
		[[nodiscard]]
		bool
		readInputs (const Json::Value & node, Component::Vehicle::InputRecording & inputs, std::string & error) noexcept
		{
			if ( !node.isObject() )
			{
				error = "'inputs' is not an object";

				return false;
			}

			const auto firstCycle = Base::FastJSON::getValue< uint64_t >(node, "firstCycle");
			const auto endCycle = Base::FastJSON::getValue< uint64_t >(node, "endCycle");
			const auto truncated = Base::FastJSON::getValue< bool >(node, "truncated");

			if ( !firstCycle.has_value() || !endCycle.has_value() || !truncated.has_value() || *endCycle < *firstCycle )
			{
				error = "'inputs' needs firstCycle <= endCycle and truncated";

				return false;
			}

			const auto & entries = node["entries"];

			if ( !entries.isArray() || entries.size() > Component::Vehicle::MaxRecordedInputs )
			{
				error = "'inputs.entries' is not an array of at most " + std::to_string(Component::Vehicle::MaxRecordedInputs) + " entries";

				return false;
			}

			inputs.entries.clear();
			inputs.entries.reserve(entries.size());

			for ( Json::ArrayIndex index = 0; index < entries.size(); ++index )
			{
				const auto & entry = entries[index];

				if ( !entry.isArray() || entry.size() != 5 )
				{
					error = "'inputs.entries[" + std::to_string(index) + "]' is not [cycle, forward, right, brake, handBrake]";

					return false;
				}

				const auto cycle = Base::FastJSON::asValue< uint64_t >(entry[0]);
				const auto forward = readFloat(entry[1]);
				const auto right = readFloat(entry[2]);
				const auto brake = readFloat(entry[3]);
				const auto handBrake = readFloat(entry[4]);

				if ( !cycle.has_value() || !forward.has_value() || !right.has_value() || !brake.has_value() || !handBrake.has_value() )
				{
					error = "'inputs.entries[" + std::to_string(index) + "]' holds a value that is not a cycle or a finite float string";

					return false;
				}

				if ( (!inputs.entries.empty() && *cycle <= inputs.entries.back().fromCycle) || *cycle < *firstCycle || *cycle >= *endCycle )
				{
					error = "'inputs.entries[" + std::to_string(index) + "]' is out of order or outside [firstCycle, endCycle)";

					return false;
				}

				inputs.entries.push_back({.fromCycle = *cycle, .forward = *forward, .right = *right, .brake = *brake, .handBrake = *handBrake});
			}

			inputs.firstCycle = *firstCycle;
			inputs.endCycle = *endCycle;
			inputs.truncated = *truncated;

			return true;
		}

		/** @brief Reads the digests object. */
		[[nodiscard]]
		bool
		readDigests (const Json::Value & node, PhysicsDigest::Recording & digests, std::string & error) noexcept
		{
			if ( !node.isObject() )
			{
				error = "'digests' is not an object";

				return false;
			}

			const auto firstCycle = Base::FastJSON::getValue< uint64_t >(node, "firstCycle");
			const auto truncated = Base::FastJSON::getValue< bool >(node, "truncated");
			const auto & values = node["values"];

			if ( !firstCycle.has_value() || !truncated.has_value() || !values.isArray() || values.size() > PhysicsDigest::MaxCycles )
			{
				error = "'digests' needs firstCycle, truncated and at most " + std::to_string(PhysicsDigest::MaxCycles) + " values";

				return false;
			}

			digests.digests.clear();
			digests.digests.reserve(values.size());

			for ( Json::ArrayIndex index = 0; index < values.size(); ++index )
			{
				const auto & value = values[index];
				const auto digest = value.isString() ? parseDigest(value.asString()) : std::nullopt;

				if ( !digest.has_value() )
				{
					error = "'digests.values[" + std::to_string(index) + "]' is not 16 hexadecimal digits";

					return false;
				}

				digests.digests.push_back(*digest);
			}

			digests.firstCycle = *firstCycle;
			digests.truncated = *truncated;

			return true;
		}
	}

	bool
	write (const Record & record, const std::filesystem::path & filepath, std::string & error) noexcept
	{
		std::stringstream output;

		output << "{\n\t\"format\": " << jsonString(FormatName) << ",\n\t\"version\": " << FormatVersion <<
			",\n\t\"application\": " << jsonString(record.application) << ",\n\t\"scene\": " << jsonString(record.scene) << ",\n\t\"options\": [";

		for ( size_t index = 0; index < record.options.size(); ++index )
		{
			output << (index > 0 ? ", " : "") << jsonString(record.options[index]);
		}

		output << "],\n\t\"vehicle\": " << jsonString(record.vehicle) <<
			",\n\t\"inputs\": {\n\t\t\"firstCycle\": " << record.inputs.firstCycle << ",\n\t\t\"endCycle\": " << record.inputs.endCycle <<
			",\n\t\t\"truncated\": " << (record.inputs.truncated ? "true" : "false") << ",\n\t\t\"entries\": [";

		for ( size_t index = 0; index < record.inputs.entries.size(); ++index )
		{
			const auto & entry = record.inputs.entries[index];

			output << (index > 0 ? "," : "") << "\n\t\t\t[" << entry.fromCycle << ", " << jsonString(Base::String::floatToShortestString(entry.forward)) << ", " <<
				jsonString(Base::String::floatToShortestString(entry.right)) << ", " << jsonString(Base::String::floatToShortestString(entry.brake)) << ", " <<
				jsonString(Base::String::floatToShortestString(entry.handBrake)) << ']';
		}

		output << "\n\t\t]\n\t},\n\t\"digests\": {\n\t\t\"firstCycle\": " << record.digests.firstCycle << ",\n\t\t\"truncated\": " <<
			(record.digests.truncated ? "true" : "false") << ",\n\t\t\"values\": [";

		for ( size_t index = 0; index < record.digests.digests.size(); ++index )
		{
			/* Eight per line: a cycle's digest is easy to find by its index. */
			output << (index > 0 ? "," : "") << ((index % 8) == 0 ? "\n\t\t\t" : " ") << '"' << digestText(record.digests.digests[index]) << '"';
		}

		output << "\n\t\t]\n\t}\n}\n";

		if ( !Base::IO::filePutContents(filepath, output.str()) )
		{
			error = "unable to write '" + Base::IO::toU8String(filepath) + "'";

			return false;
		}

		return true;
	}

	std::optional< Record >
	read (const std::filesystem::path & filepath, std::string & error) noexcept
	{
		std::error_code code;
		const auto size = std::filesystem::file_size(filepath, code);

		if ( code )
		{
			error = "unable to read the size of '" + Base::IO::toU8String(filepath) + "': " + code.message();

			return std::nullopt;
		}

		if ( size > MaxFileBytes )
		{
			error = "'" + Base::IO::toU8String(filepath) + "' is larger than " + std::to_string(MaxFileBytes) + " bytes";

			return std::nullopt;
		}

		const auto root = Base::FastJSON::getRootFromFile(filepath, 16, true);

		if ( !root.has_value() || !root->isObject() )
		{
			error = "'" + Base::IO::toU8String(filepath) + "' is not a JSON object";

			return std::nullopt;
		}

		const auto format = Base::FastJSON::getValue< std::string >(*root, "format");
		const auto version = Base::FastJSON::getValue< uint32_t >(*root, "version");

		if ( format != FormatName || version != FormatVersion )
		{
			error = "not an '" + std::string{FormatName} + "' file of version " + std::to_string(FormatVersion);

			return std::nullopt;
		}

		Record record;

		const auto application = Base::FastJSON::getValue< std::string >(*root, "application");
		const auto scene = Base::FastJSON::getValue< std::string >(*root, "scene");
		const auto vehicle = Base::FastJSON::getValue< std::string >(*root, "vehicle");
		const auto & options = (*root)["options"];

		if ( !application.has_value() || !scene.has_value() || !vehicle.has_value() || !options.isArray() )
		{
			error = "the file needs 'application', 'scene', 'vehicle' (strings) and 'options' (an array)";

			return std::nullopt;
		}

		record.application = *application;
		record.scene = *scene;
		record.vehicle = *vehicle;

		for ( Json::ArrayIndex index = 0; index < options.size(); ++index )
		{
			const auto option = Base::FastJSON::asValue< std::string >(options[index]);

			if ( !option.has_value() )
			{
				error = "'options[" + std::to_string(index) + "]' is not a string";

				return std::nullopt;
			}

			record.options.push_back(*option);
		}

		if ( !readInputs((*root)["inputs"], record.inputs, error) || !readDigests((*root)["digests"], record.digests, error) )
		{
			return std::nullopt;
		}

		return record;
	}

	Comparison
	compare (const PhysicsDigest::Recording & reference, const PhysicsDigest::Recording & other) noexcept
	{
		Comparison comparison;

		const auto referenceEnd = reference.firstCycle + reference.digests.size();
		const auto otherEnd = other.firstCycle + other.digests.size();
		const auto first = std::max(reference.firstCycle, other.firstCycle);
		const auto end = std::min(referenceEnd, otherEnd);

		if ( end <= first )
		{
			return comparison;
		}

		comparison.commonCycles = end - first;

		for ( auto cycle = first; cycle < end; ++cycle )
		{
			if ( reference.digests[cycle - reference.firstCycle] != other.digests[cycle - other.firstCycle] )
			{
				comparison.firstDifferingCycle = cycle;

				break;
			}
		}

		return comparison;
	}
}
