/*
 * src/Graphics/Material/LayerRules.cpp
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

#include "LayerRules.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <optional>
#include <utility>

/* Local inclusions. */
#include "FastJSON.hpp"
#include "Math/Base.hpp"

namespace EmEn::Graphics::Material
{
	using namespace Base;

	/* NOTE: Every function below which has a twin is written under its GLSL, in the same order of operations: a
	 * change of one is a change of the other, proven again by the comparison of graphics doc 63. */

	namespace
	{
		/* 1 from term.x to term.y, falling to 0 over the feathers; how much a layer covers what lies under it. */
		constexpr std::string_view BlendFunctions{
			"/* 1 from term.x to term.y, falling to 0 over term.z below and over term.w above. */" "\n"
			"float emBand (float value, vec4 term)" "\n"
			"{" "\n"
			"\t" "float low = clamp((value - term.x) / max(term.z, 1.0e-6) + 1.0, 0.0, 1.0);" "\n"
			"\t" "float high = clamp((term.y - value) / max(term.w, 1.0e-6) + 1.0, 0.0, 1.0);" "\n"
			"\t" "return low * low * (3.0 - 2.0 * low) * high * high * (3.0 - 2.0 * high);" "\n"
			"}" "\n\n"
			"/* How much a layer covers what lies under it: its mask is a threshold the difference of the heights is" "\n"
			" * compared with, over 'depth'. 0 where the mask is 0, 1 where it is 1, whatever the heights. */" "\n"
			"float emCover (float mask, float height, float below, float depth)" "\n"
			"{" "\n"
			"\t" "float relative = clamp(0.5 + 0.5 * (height - below), 0.0, 1.0);" "\n"
			"\t" "return clamp((relative - (1.0 - mask) * (1.0 + depth) + depth) / depth, 0.0, 1.0);" "\n"
			"}" "\n\n"
		};

		/* Integer arithmetic up to the last line of the hash, so that the same field is computed by hash() below. */
		constexpr std::string_view NoiseFunctions{
			"/* A number from 0 to 1 for a cell of the grid (pcg2d: M. Jarzynski, M. Olano, \"Hash Functions for GPU" "\n"
			" * Rendering\", Journal of Computer Graphics Techniques 9(3), 2020). */" "\n"
			"float emHash (ivec2 cell, uint seed)" "\n"
			"{" "\n"
			"\t" "uvec2 v = (uvec2(cell) + seed * uvec2(0x9E3779B1u, 0x85EBCA6Bu)) * 1664525u + 1013904223u;" "\n\n"
			"\t" "v.x += v.y * 1664525u;" "\n"
			"\t" "v.y += v.x * 1664525u;" "\n"
			"\t" "v ^= v >> 16u;" "\n"
			"\t" "v.x += v.y * 1664525u;" "\n"
			"\t" "v.y += v.x * 1664525u;" "\n"
			"\t" "v ^= v >> 16u;" "\n\n"
			"\t" "return float(v.x >> 8u) * (1.0 / 16777216.0);" "\n"
			"}" "\n\n"
			"float emValueNoise (vec2 p, uint seed)" "\n"
			"{" "\n"
			"\t" "const vec2 base = floor(p);" "\n"
			"\t" "const vec2 f = p - base;" "\n"
			"\t" "const vec2 u = f * f * (3.0 - 2.0 * f);" "\n"
			"\t" "const ivec2 cell = ivec2(base);" "\n\n"
			"\t" "return mix(" "\n"
			"\t\t" "mix(emHash(cell, seed), emHash(cell + ivec2(1, 0), seed), u.x)," "\n"
			"\t\t" "mix(emHash(cell + ivec2(0, 1), seed), emHash(cell + ivec2(1, 1), seed), u.x)," "\n"
			"\t\t" "u.y);" "\n"
			"}" "\n\n"
			"/* A field from 0 to 1, 0.5 on average. field: (1 / scale in metres, octaves, seed, -); 'metres' is the" "\n"
			" * ground a pixel covers: an octave whose cell falls under a pixel fades to its mean instead of sparkling." "\n"
			" * The sum is stretched by 2 around its mean: a sum of octaves seldom leaves the middle half. */" "\n"
			"float emField (vec2 position, float metres, vec4 field)" "\n"
			"{" "\n"
			"\t" "const uint seed = uint(field.z);" "\n"
			"\t" "const int octaves = int(field.y);" "\n"
			"\t" "vec2 p = position * field.x;" "\n"
			"\t" "float cells = metres * field.x;" "\n"
			"\t" "float sum = 0.0;" "\n"
			"\t" "float amplitude = 0.5;" "\n"
			"\t" "float weights = 0.0;" "\n\n"
			"\t" "for ( int octave = 0; octave < 4; ++octave )" "\n"
			"\t" "{" "\n"
			"\t\t" "if ( octave >= octaves )" "\n"
			"\t\t" "{" "\n"
			"\t\t\t" "break;" "\n"
			"\t\t" "}" "\n\n"
			"\t\t" "sum += amplitude * mix(emValueNoise(p, seed), 0.5, smoothstep(0.5, 1.0, cells));" "\n"
			"\t\t" "weights += amplitude;" "\n"
			"\t\t" "p = p * 2.03 + vec2(17.1, 5.7);" "\n"
			"\t\t" "cells *= 2.03;" "\n"
			"\t\t" "amplitude *= 0.5;" "\n"
			"\t" "}" "\n\n"
			"\t" "return clamp(0.5 + (sum / max(weights, 1.0e-6) - 0.5) * 2.0, 0.0, 1.0);" "\n"
			"}" "\n\n"
		};
		/* The same in three dimensions, for a noise which is a volume. Integer arithmetic up to the last line of the
		 * hash, as above: LayerRules::volumeHash() computes the same field. */
		constexpr std::string_view VolumeNoiseFunctions{
			"/* A number from 0 to 1 for a cell of a grid in three dimensions (pcg3d, the same paper). */" "\n"
			"float emVolumeHash (ivec3 cell, uint seed)" "\n"
			"{" "\n"
			"\t" "uvec3 v = (uvec3(cell) + seed * uvec3(0x9E3779B1u, 0x85EBCA6Bu, 0xC2B2AE35u)) * 1664525u + 1013904223u;" "\n\n"
			"\t" "v.x += v.y * v.z;" "\n"
			"\t" "v.y += v.z * v.x;" "\n"
			"\t" "v.z += v.x * v.y;" "\n"
			"\t" "v ^= v >> 16u;" "\n"
			"\t" "v.x += v.y * v.z;" "\n"
			"\t" "v.y += v.z * v.x;" "\n"
			"\t" "v.z += v.x * v.y;" "\n\n"
			"\t" "return float(v.x >> 8u) * (1.0 / 16777216.0);" "\n"
			"}" "\n\n"
			"float emVolumeNoise (vec3 p, uint seed)" "\n"
			"{" "\n"
			"\t" "const vec3 base = floor(p);" "\n"
			"\t" "const vec3 f = p - base;" "\n"
			"\t" "const vec3 u = f * f * (3.0 - 2.0 * f);" "\n"
			"\t" "const ivec3 cell = ivec3(base);" "\n\n"
			"\t" "return mix(" "\n"
			"\t\t" "mix(" "\n"
			"\t\t\t" "mix(emVolumeHash(cell, seed), emVolumeHash(cell + ivec3(1, 0, 0), seed), u.x)," "\n"
			"\t\t\t" "mix(emVolumeHash(cell + ivec3(0, 1, 0), seed), emVolumeHash(cell + ivec3(1, 1, 0), seed), u.x)," "\n"
			"\t\t\t" "u.y)," "\n"
			"\t\t" "mix(" "\n"
			"\t\t\t" "mix(emVolumeHash(cell + ivec3(0, 0, 1), seed), emVolumeHash(cell + ivec3(1, 0, 1), seed), u.x)," "\n"
			"\t\t\t" "mix(emVolumeHash(cell + ivec3(0, 1, 1), seed), emVolumeHash(cell + ivec3(1, 1, 1), seed), u.x)," "\n"
			"\t\t\t" "u.y)," "\n"
			"\t\t" "u.z);" "\n"
			"}" "\n\n"
			"/* emField() over the three coordinates of the world: 'metres' is what a pixel covers of the surface. */" "\n"
			"float emVolumeField (vec3 position, float metres, vec4 field)" "\n"
			"{" "\n"
			"\t" "const uint seed = uint(field.z);" "\n"
			"\t" "const int octaves = int(field.y);" "\n"
			"\t" "vec3 p = position * field.x;" "\n"
			"\t" "float cells = metres * field.x;" "\n"
			"\t" "float sum = 0.0;" "\n"
			"\t" "float amplitude = 0.5;" "\n"
			"\t" "float weights = 0.0;" "\n\n"
			"\t" "for ( int octave = 0; octave < 4; ++octave )" "\n"
			"\t" "{" "\n"
			"\t\t" "if ( octave >= octaves )" "\n"
			"\t\t" "{" "\n"
			"\t\t\t" "break;" "\n"
			"\t\t" "}" "\n\n"
			"\t\t" "sum += amplitude * mix(emVolumeNoise(p, seed), 0.5, smoothstep(0.5, 1.0, cells));" "\n"
			"\t\t" "weights += amplitude;" "\n"
			"\t\t" "p = p * 2.03 + vec3(17.1, 11.3, 5.7);" "\n"
			"\t\t" "cells *= 2.03;" "\n"
			"\t\t" "amplitude *= 0.5;" "\n"
			"\t" "}" "\n\n"
			"\t" "return clamp(0.5 + (sum / max(weights, 1.0e-6) - 0.5) * 2.0, 0.0, 1.0);" "\n"
			"}" "\n\n"
		};
		static_assert(LayerRules::MaxOctaves == 4, "The loops of emField() and of emVolumeField() are written for four octaves.");

		constexpr std::string_view MeasuresGLSL{
			"\t" "const float emSlope = degrees(acos(clamp(i.worldNormal.y, -1.0, 1.0)));" "\n"
			"\t" "const float emAltitude = i.worldPosition.y;" "\n"
		};

		/* How a noise is computed, after its name and before its word of the block. */
		constexpr std::string_view PlaneFieldCall{" = emField(i.worldPosition.xz, emMetres, "};
		constexpr std::string_view VolumeFieldCall{" = emVolumeField(i.worldPosition, emVolumeMetres, "};

		/* What a term "HeightAboveWater" measures: written when one of them reads it (i.sea is then asked for). */
		constexpr std::string_view WaterMeasureGLSL{
			"\t" "const float emWaterHeight = i.worldPosition.y - i.sea.x;" "\n"
		};

		/* What emField() multiplies and adds from one octave to the next: (X, Y) there are the world's X and Z. */
		constexpr float Lacunarity{2.03F};
		constexpr float OctaveOffsetX{17.1F};
		constexpr float OctaveOffsetY{5.7F};
		/* What emVolumeField() adds along the world's Y; its X and Z take the two offsets above, as a plane does. */
		constexpr float OctaveOffsetHeight{11.3F};

		/* The cells of a noise beyond which nothing is read: far outside of any world, and of what an int holds. */
		constexpr float CellLimit{1.0e9F};

		/** @brief GLSL's clamp() between 0 and 1. A value which is not a number stays one. */
		[[nodiscard]]
		constexpr float
		saturate (float value) noexcept
		{
			return std::clamp(value, 0.0F, 1.0F);
		}

		/** @brief GLSL's mix(). */
		[[nodiscard]]
		constexpr float
		mix (float first, float second, float share) noexcept
		{
			return (first * (1.0F - share)) + (second * share);
		}

		/** @brief t * t * (3 - 2 * t). */
		[[nodiscard]]
		constexpr float
		smooth (float value) noexcept
		{
			return value * value * (3.0F - (2.0F * value));
		}

		/** @brief GLSL's smoothstep(). @pre low < high. */
		[[nodiscard]]
		constexpr float
		smoothStep (float low, float high, float value) noexcept
		{
			return smooth(saturate((value - low) / (high - low)));
		}

		/** @brief The cell a coordinate falls in, as ivec2(floor(p)) gives it; 0 outside of what a cell can be. */
		[[nodiscard]]
		int32_t
		cellOf (float floored) noexcept
		{
			/* NOTE: Written as what is accepted: a value which is not a number fails both comparisons, and its conversion
			 * would be undefined. */
			if ( floored > -CellLimit && floored < CellLimit )
			{
				return static_cast< int32_t >(floored);
			}

			return 0;
		}

		/** @brief The twin of emValueNoise(): the four corners of the cell, smoothed. */
		[[nodiscard]]
		float
		valueNoise (const Math::Vector< 2, float > & point, uint32_t seed) noexcept
		{
			const auto baseX = std::floor(point[Math::X]);
			const auto baseY = std::floor(point[Math::Y]);
			const auto shareX = smooth(point[Math::X] - baseX);
			const auto shareY = smooth(point[Math::Y] - baseY);
			const auto cellX = cellOf(baseX);
			const auto cellY = cellOf(baseY);

			return mix(
				mix(LayerRules::hash(cellX, cellY, seed), LayerRules::hash(cellX + 1, cellY, seed), shareX),
				mix(LayerRules::hash(cellX, cellY + 1, seed), LayerRules::hash(cellX + 1, cellY + 1, seed), shareX),
				shareY
			);
		}

		/** @brief The twin of emVolumeNoise(): the eight corners of the cell, smoothed. */
		[[nodiscard]]
		float
		volumeNoise (const Math::Vector< 3, float > & point, uint32_t seed) noexcept
		{
			const auto baseX = std::floor(point[Math::X]);
			const auto baseY = std::floor(point[Math::Y]);
			const auto baseZ = std::floor(point[Math::Z]);
			const auto shareX = smooth(point[Math::X] - baseX);
			const auto shareY = smooth(point[Math::Y] - baseY);
			const auto shareZ = smooth(point[Math::Z] - baseZ);
			const auto cellX = cellOf(baseX);
			const auto cellY = cellOf(baseY);
			const auto cellZ = cellOf(baseZ);

			/* One face of the cell, at a Z of the grid: its four corners over X then Y. */
			const auto face = [&] (int32_t atZ) noexcept {
				return mix(
					mix(LayerRules::volumeHash({cellX, cellY, atZ}, seed), LayerRules::volumeHash({cellX + 1, cellY, atZ}, seed), shareX),
					mix(LayerRules::volumeHash({cellX, cellY + 1, atZ}, seed), LayerRules::volumeHash({cellX + 1, cellY + 1, atZ}, seed), shareX),
					shareY
				);
			};

			return mix(face(cellZ), face(cellZ + 1), shareZ);
		}
	}

	namespace
	{
		/** @brief Returns how the GLSL names one of the masks of the surface. @pre mask is below LayerRules::MaskCount. */
		[[nodiscard]]
		std::string
		maskName (uint8_t mask) noexcept
		{
			constexpr std::string_view Components{"rgba"};

			std::string name{"i.masks."};
			name += Components.substr(mask, 1);

			return name;
		}
	}

	std::string
	BlockWords::push (const std::array< float, 4 > & word) noexcept
	{
		const auto index = m_values.size() / 4;

		m_values.insert(m_values.end(), word.cbegin(), word.cend());

		std::string name{m_arrayName};
		name += '[';
		name += std::to_string(index);
		name += ']';

		return name;
	}

	void
	LayerRules::clear () noexcept
	{
		m_rules.clear();
		m_paints.clear();
		m_fields.clear();
		m_fieldsReadOutside = 0;
		m_wetness.reset();
		m_blendDepth = DefaultBlendDepth;
	}

	const char *
	LayerRules::readField (const Json::Value & node, uint8_t & index) noexcept
	{
		if ( const auto * reason = this->findField(node, index); reason != nullptr )
		{
			return reason;
		}

		/* In range: findField() answers an index of m_fields, below MaxFields. */
		m_fieldsReadOutside = static_cast< uint8_t >(m_fieldsReadOutside | ( 1U << index ));

		return nullptr;
	}

	const char *
	LayerRules::findField (const Json::Value & node, uint8_t & index) noexcept
	{
		if ( !node.isObject() )
		{
			return "its noise is not a JSON object";
		}

		const auto scale = FastJSON::getValue< float >(node, JKScale);

		if ( !scale.has_value() || *scale <= 0.0F || *scale > 1.0e6F )
		{
			return "its noise has a 'Scale' in metres, above 0";
		}

		Field field;
		field.scale = *scale;

		if ( node.isMember(JKOctaves) )
		{
			const auto octaves = FastJSON::getValue< uint32_t >(node, JKOctaves);

			if ( !octaves.has_value() || *octaves < 1U || *octaves > MaxOctaves )
			{
				return "its noise has 'Octaves' from 1 to 4";
			}

			field.octaves = static_cast< uint8_t >(*octaves);
		}

		if ( node.isMember(JKSeed) )
		{
			const auto seed = FastJSON::getValue< uint32_t >(node, JKSeed);

			if ( !seed.has_value() || *seed > 65535U )
			{
				return "its noise has a 'Seed' from 0 to 65535";
			}

			field.seed = static_cast< uint16_t >(*seed);
		}

		if ( node.isMember(JKVolume) )
		{
			const auto volume = FastJSON::getValue< bool >(node, JKVolume);

			if ( !volume.has_value() )
			{
				return "its noise has a 'Volume' which is true or false";
			}

			field.volume = *volume;
		}

		for ( size_t known = 0; known < m_fields.size(); ++known )
		{
			if ( m_fields[known] == field )
			{
				index = static_cast< uint8_t >(known);

				return nullptr;
			}
		}

		if ( m_fields.full() )
		{
			return "the material already holds 8 different noises (a 'Scale', an 'Octaves' and a 'Seed' make one)";
		}

		index = static_cast< uint8_t >(m_fields.size());
		m_fields.push_back(field);

		return nullptr;
	}

	const char *
	LayerRules::readWaves (const Json::Value & node, Term & term, bool ofWetness) noexcept
	{
		if ( !node.isMember(JKWaves) )
		{
			return nullptr;
		}

		if ( term.type != TermType::HeightAboveWater || !ofWetness )
		{
			return "'Waves' is read by a 'HeightAboveWater' term of a 'Wetness' only";
		}

		const auto waves = FastJSON::getValue< float >(node, JKWaves);

		if ( !waves.has_value() || *waves < 0.0F || *waves > MaxWaves )
		{
			return "its 'Waves' is a number from 0 to 16, in root-mean-square heights of the waves";
		}

		term.waves = *waves;

		return nullptr;
	}

	const char *
	LayerRules::readTerm (const Json::Value & node, Term & term, bool ofWetness) noexcept
	{
		if ( !node.isObject() )
		{
			return "it is not a JSON object";
		}

		const auto typeName = FastJSON::getValue< std::string >(node, JKType).value_or("");

		if ( typeName == "Slope" )
		{
			term.type = TermType::Slope;
		}
		else if ( typeName == "Altitude" )
		{
			term.type = TermType::Altitude;
		}
		else if ( typeName == "Noise" )
		{
			term.type = TermType::Noise;
		}
		else if ( typeName == "HeightAboveWater" )
		{
			term.type = TermType::HeightAboveWater;
		}
		else
		{
			return "its 'Type' is 'Slope' (degrees), 'Altitude' (metres), 'Noise' (from 0 to 1) or 'HeightAboveWater' (metres)";
		}

		const auto minimum = FastJSON::getValue< float >(node, JKMin);
		const auto maximum = FastJSON::getValue< float >(node, JKMax);

		if ( !minimum.has_value() || !maximum.has_value() || *minimum > *maximum )
		{
			return "its 'Min' and 'Max' are two numbers, the first not above the second";
		}

		term.minimum = *minimum;
		term.maximum = *maximum;

		for ( const auto & [key, feather] : {std::pair{JKFeatherMin, &term.featherMinimum}, std::pair{JKFeatherMax, &term.featherMaximum}} )
		{
			if ( !node.isMember(key) )
			{
				continue;
			}

			const auto value = FastJSON::getValue< float >(node, key);

			if ( !value.has_value() || *value < 0.0F )
			{
				return "its 'FeatherMin' and 'FeatherMax' are numbers, 0 or more";
			}

			*feather = *value;
		}

		if ( const auto * reason = readWaves(node, term, ofWetness); reason != nullptr )
		{
			return reason;
		}

		if ( term.type == TermType::Noise )
		{
			/* The noise of such a term is written in the term itself. */
			return node.isMember(JKNoise) ? "a 'Noise' term is not moved by a 'Noise' of its own" : this->findField(node, term.field);
		}

		if ( !node.isMember(JKNoise) )
		{
			return nullptr;
		}

		const auto & noise = node[JKNoise];

		if ( !noise.isObject() )
		{
			return "its 'Noise' is not a JSON object";
		}

		const auto amplitude = FastJSON::getValue< float >(noise, JKAmplitude);

		if ( !amplitude.has_value() || *amplitude < 0.0F )
		{
			return "its 'Noise' has an 'Amplitude' of 0 or more, in the unit of the term";
		}

		term.amplitude = *amplitude;

		return this->findField(noise, term.field);
	}

	LayerRules::Refusal
	LayerRules::addLayer (const Json::Value * rule, uint8_t paintedBy) noexcept
	{
		if ( m_rules.full() )
		{
			return {.reason = "the stack already holds 16 layers", .term = -1};
		}

		if ( paintedBy != NoMask && ( paintedBy >= MaskCount || this->paintedLayer(paintedBy) != m_paints.size() ) )
		{
			return {.reason = "the mask which paints it is not one of the four of a surface, or already paints a layer", .term = -1};
		}

		Rule terms;

		if ( rule != nullptr )
		{
			if ( const auto refusal = this->readRule(*rule, terms); refusal.reason != nullptr )
			{
				return refusal;
			}
		}

		/* In capacity: full() is checked above, and the two vectors grow together. */
		m_rules.push_back(terms);
		m_paints.push_back({.mask = paintedBy, .alone = paintedBy != NoMask && rule == nullptr});

		return {};
	}

	LayerRules::Refusal
	LayerRules::readRule (const Json::Value & rule, Rule & terms, bool ofWetness) noexcept
	{
		if ( !rule.isArray() || rule.size() > MaxTerms )
		{
			return {.reason = "it is an array of 8 terms at most", .term = -1};
		}

		const auto fieldCountBefore = m_fields.size();

		for ( Json::ArrayIndex termIndex = 0; termIndex < rule.size(); ++termIndex )
		{
			Term term;

			if ( const auto * reason = this->readTerm(rule[termIndex], term, ofWetness); reason != nullptr )
			{
				/* Nothing of a refused rule is left: the noises its first terms added leave with it. */
				while ( m_fields.size() > fieldCountBefore )
				{
					m_fields.pop_back();
				}

				return {.reason = reason, .term = static_cast< int32_t >(termIndex)};
			}

			/* In capacity: the size of the array is checked above. */
			terms.push_back(term);
		}

		return {};
	}

	LayerRules::Refusal
	LayerRules::setWetness (const Json::Value & rule) noexcept
	{
		if ( m_wetness.has_value() )
		{
			return {.reason = "the stack already has a wetness", .term = -1};
		}

		/* A wetness without a term would wet everything, everywhere: never what a file means. */
		if ( !rule.isArray() || rule.empty() )
		{
			return {.reason = "it is an array of 1 to 8 terms", .term = -1};
		}

		Rule terms;

		if ( const auto refusal = this->readRule(rule, terms, true); refusal.reason != nullptr )
		{
			return refusal;
		}

		m_wetness = terms;

		return {};
	}

	bool
	LayerRules::wavesReadByWetness () const noexcept
	{
		return m_wetness.has_value() && std::ranges::any_of(*m_wetness, [] (const Term & term) noexcept {
			return term.waves > 0.0F;
		});
	}

	bool
	LayerRules::readsWater () const noexcept
	{
		const auto reads = [] (const Rule & rule) {
			return std::ranges::any_of(rule, [] (const Term & term) {
				return term.type == TermType::HeightAboveWater;
			});
		};

		return std::ranges::any_of(m_rules, reads) || ( m_wetness.has_value() && reads(*m_wetness) );
	}

	size_t
	LayerRules::paintedLayer (uint8_t mask) const noexcept
	{
		size_t layer = 0;

		while ( layer < m_paints.size() && ( mask == NoMask || m_paints[layer].mask != mask ) )
		{
			++layer;
		}

		return layer;
	}

	float
	LayerRules::hash (int32_t cellX, int32_t cellY, uint32_t seed) noexcept
	{
		/* uvec2 v = (uvec2(cell) + seed * uvec2(0x9E3779B1u, 0x85EBCA6Bu)) * 1664525u + 1013904223u; */
		auto valueX = ((static_cast< uint32_t >(cellX) + (seed * 0x9E3779B1U)) * 1664525U) + 1013904223U;
		auto valueY = ((static_cast< uint32_t >(cellY) + (seed * 0x85EBCA6BU)) * 1664525U) + 1013904223U;

		/* Twice: v.x += v.y * 1664525u; v.y += v.x * 1664525u; v ^= v >> 16u; */
		for ( int round = 0; round < 2; ++round )
		{
			valueX += valueY * 1664525U;
			valueY += valueX * 1664525U;
			valueX ^= valueX >> 16U;
			valueY ^= valueY >> 16U;
		}

		/* return float(v.x >> 8u) * (1.0 / 16777216.0); 24 bits: exact in a float. */
		return static_cast< float >(valueX >> 8U) * (1.0F / 16777216.0F);
	}

	float
	LayerRules::volumeHash (const std::array< int32_t, 3 > & cell, uint32_t seed) noexcept
	{
		/* uvec3 v = (uvec3(cell) + seed * uvec3(0x9E3779B1u, 0x85EBCA6Bu, 0xC2B2AE35u)) * 1664525u + 1013904223u; */
		auto valueX = ((static_cast< uint32_t >(cell[0]) + (seed * 0x9E3779B1U)) * 1664525U) + 1013904223U;
		auto valueY = ((static_cast< uint32_t >(cell[1]) + (seed * 0x85EBCA6BU)) * 1664525U) + 1013904223U;
		auto valueZ = ((static_cast< uint32_t >(cell[2]) + (seed * 0xC2B2AE35U)) * 1664525U) + 1013904223U;

		/* v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y; v ^= v >> 16u; then the three sums again. */
		valueX += valueY * valueZ;
		valueY += valueZ * valueX;
		valueZ += valueX * valueY;
		valueX ^= valueX >> 16U;
		valueY ^= valueY >> 16U;
		valueZ ^= valueZ >> 16U;
		valueX += valueY * valueZ;

		/* return float(v.x >> 8u) * (1.0 / 16777216.0); 24 bits: exact in a float. The last two sums of the GLSL
		 * do not reach v.x. */
		return static_cast< float >(valueX >> 8U) * (1.0F / 16777216.0F);
	}

	float
	LayerRules::field (size_t index, const Math::Vector< 3, float > & position, float footprint) const noexcept
	{
		const auto & field = m_fields[index];
		/* The block holds 1 / scale: the same number here. */
		const auto frequency = 1.0F / field.scale;
		const auto seed = static_cast< uint32_t >(field.seed);

		auto cells = footprint * frequency;
		auto sum = 0.0F;
		auto amplitude = 0.5F;
		auto weights = 0.0F;

		if ( field.volume )
		{
			/* vec3 p = position * field.x; */
			Math::Vector< 3, float > point{position[Math::X] * frequency, position[Math::Y] * frequency, position[Math::Z] * frequency};

			for ( uint8_t octave = 0; octave < field.octaves; ++octave )
			{
				sum += amplitude * mix(volumeNoise(point, seed), 0.5F, smoothStep(0.5F, 1.0F, cells));
				weights += amplitude;
				point = {
					(point[Math::X] * Lacunarity) + OctaveOffsetX,
					(point[Math::Y] * Lacunarity) + OctaveOffsetHeight,
					(point[Math::Z] * Lacunarity) + OctaveOffsetY
				};
				cells *= Lacunarity;
				amplitude *= 0.5F;
			}
		}
		else
		{
			/* vec2 p = position * field.x; of the world's X and Z. */
			Math::Vector< 2, float > point{position[Math::X] * frequency, position[Math::Z] * frequency};

			for ( uint8_t octave = 0; octave < field.octaves; ++octave )
			{
				sum += amplitude * mix(valueNoise(point, seed), 0.5F, smoothStep(0.5F, 1.0F, cells));
				weights += amplitude;
				point = {(point[Math::X] * Lacunarity) + OctaveOffsetX, (point[Math::Y] * Lacunarity) + OctaveOffsetY};
				cells *= Lacunarity;
				amplitude *= 0.5F;
			}
		}

		return saturate(0.5F + (((sum / std::max(weights, 1.0e-6F)) - 0.5F) * 2.0F));
	}

	float
	LayerRules::band (float value, const Term & term) noexcept
	{
		const auto low = saturate(((value - term.minimum) / std::max(term.featherMinimum, 1.0e-6F)) + 1.0F);
		const auto high = saturate(((term.maximum - value) / std::max(term.featherMaximum, 1.0e-6F)) + 1.0F);

		return smooth(low) * smooth(high);
	}

	float
	LayerRules::cover (float mask, Heights heights, float depth) noexcept
	{
		const auto relative = saturate(0.5F + (0.5F * (heights.layer - heights.below)));

		return saturate(((relative - ((1.0F - mask) * (1.0F + depth))) + depth) / depth);
	}

	float
	LayerRules::mask (const Rule & rule, const Measures & measures) noexcept
	{
		auto product = 1.0F;

		for ( const auto & term : rule )
		{
			/* In range: a term's field was given by readField(), below fieldCount(). */
			const auto noise = term.field != NoField ? measures.fields[term.field] : 0.5F;

			if ( term.type == TermType::Noise )
			{
				product *= band(noise, term);

				continue;
			}

			auto measure = 0.0F;

			switch ( term.type )
			{
				case TermType::Slope :
					measure = measures.slope;
					break;

				case TermType::Altitude :
					measure = measures.altitude;
					break;

				case TermType::HeightAboveWater :
					/* i.sea.y * emBand(emWaterHeight, …): no water, no share. */
					if ( !measures.water )
					{
						return 0.0F;
					}

					/* The height above what the waves reach. */
					measure = measures.waterHeight - (term.waves * measures.waveHeight);
					break;

				case TermType::Noise :
					/* Answered above. */
					break;
			}

			if ( term.field != NoField )
			{
				measure += term.amplitude * ((2.0F * noise) - 1.0F);
			}

			product *= band(measure, term);
		}

		return product;
	}

	LayerRules::Weights
	LayerRules::weights (const SurfacePoint & point, float footprint) const noexcept
	{
		Weights result;

		const auto & position = point.position;
		/* i.worldNormal is normalized by the fragment program: the same here, whatever the caller's length. */
		const auto normalLength = point.normal.length();

		if ( m_rules.empty() || !std::isfinite(normalLength) || normalLength <= 0.0F || !std::isfinite(position[Math::X]) || !std::isfinite(position[Math::Y]) || !std::isfinite(position[Math::Z]) )
		{
			return result;
		}

		/* const float emSlope = degrees(acos(clamp(i.worldNormal.y, -1.0, 1.0))); const float emAltitude = i.worldPosition.y; */
		result.slope = Math::Degree(Math::arcCosine(std::clamp(point.normal[Math::Y] / normalLength, -1.0F, 1.0F)));

		Measures measures;
		measures.slope = result.slope;
		measures.altitude = position[Math::Y];

		/* const float emWaterHeight = i.worldPosition.y - i.sea.x; a level which is not a number is no water. */
		if ( point.waterLevel.has_value() && std::isfinite(*point.waterLevel) )
		{
			measures.waterHeight = position[Math::Y] - *point.waterLevel;
			measures.water = true;
			measures.waveHeight = std::isfinite(point.waveHeight) ? std::max(point.waveHeight, 0.0F) : 0.0F;
		}

		/* In capacity: as many values as m_fields holds noises. */
		for ( size_t index = 0; index < m_fields.size(); ++index )
		{
			measures.fields.push_back(this->field(index, position, footprint));
		}

		/* The ground, then every layer over what lies under it, as surface() stacks them; the heights are neutral, and
		 * so is their mix. In capacity: the three vectors hold MaxLayers, as m_rules does. */
		result.masks.push_back(1.0F);
		result.shares.push_back(1.0F);

		for ( size_t layer = 1; layer < m_rules.size(); ++layer )
		{
			/* A layer which has a mask and no rule lies only where it is painted: surface() writes nothing for it here. */
			const auto layerMask = m_paints[layer].alone ? 0.0F : mask(m_rules[layer], measures);
			/* No texture is read: the two heights are the neutral one. */
			const auto share = cover(layerMask, Heights{}, m_blendDepth);

			for ( auto & under : result.shares )
			{
				under *= 1.0F - share;
			}

			result.masks.push_back(layerMask);
			result.shares.push_back(share);
		}

		/* Then the painted layers, the ground included, each one over the whole stack by its mask (i.masks.<c>). */
		auto untouched = 1.0F;

		for ( size_t layer = 0; layer < m_paints.size(); ++layer )
		{
			const auto channel = m_paints[layer].mask;
			auto painted = 0.0F;

			/* NOTE: Written as what is accepted: a value which is not a number fails the comparison and reads 0. */
			if ( channel != NoMask && point.masks[channel] > 0.0F )
			{
				painted = std::min(point.masks[channel], 1.0F);
			}

			result.painted.push_back(painted);

			if ( painted <= 0.0F )
			{
				continue;
			}

			const auto share = cover(painted, Heights{}, m_blendDepth);

			for ( auto & under : result.shares )
			{
				under *= 1.0F - share;
			}

			result.shares[layer] += share;
			untouched *= 1.0F - share;
		}

		result.authority = 1.0F - untouched;

		/* The wetness is laid after the layers, whatever they are: const float emWet = <its rule>; */
		if ( m_wetness.has_value() )
		{
			result.wetness = mask(*m_wetness, measures);
		}

		for ( size_t layer = 1; layer < result.shares.size(); ++layer )
		{
			if ( result.shares[layer] >= result.shares[result.dominant] )
			{
				result.dominant = layer;
			}
		}

		return result;
	}

	std::string_view
	LayerRules::blendFunctionsGLSL () noexcept
	{
		return BlendFunctions;
	}

	std::string
	LayerRules::noiseFunctionsGLSL () const noexcept
	{
		std::string code;

		if ( std::ranges::any_of(m_fields, [] (const Field & field) { return !field.volume; }) )
		{
			code += NoiseFunctions;
		}

		if ( std::ranges::any_of(m_fields, [] (const Field & field) { return field.volume; }) )
		{
			code += VolumeNoiseFunctions;
		}

		return code;
	}

	std::string
	LayerRules::measuresGLSL () const noexcept
	{
		std::string code{MeasuresGLSL};

		if ( this->readsWater() )
		{
			code += WaterMeasureGLSL;
		}

		return code;
	}

	std::string
	LayerRules::fieldName (size_t index) noexcept
	{
		return "emField" + std::to_string(index);
	}

	std::string
	LayerRules::paintedGLSL (size_t layer) const noexcept
	{
		const auto channel = m_paints[layer].mask;

		return channel != NoMask ? maskName(channel) : std::string{};
	}

	std::string
	LayerRules::fieldsGLSL (BlockWords & words) const noexcept
	{
		std::string code;

		if ( m_fields.empty() )
		{
			return code;
		}

		/* What a pixel covers: of the ground for a noise over X and Z, of the surface itself for a volume. */
		if ( std::ranges::any_of(m_fields, [] (const Field & field) { return !field.volume; }) )
		{
			code += "\t" "const float emMetres = max(length(dFdx(i.worldPosition.xz)), length(dFdy(i.worldPosition.xz)));" "\n";
		}

		if ( std::ranges::any_of(m_fields, [] (const Field & field) { return field.volume; }) )
		{
			code += "\t" "const float emVolumeMetres = max(length(dFdx(i.worldPosition)), length(dFdy(i.worldPosition)));" "\n";
		}

		const auto lazy = this->wetnessIsBounded();

		for ( size_t index = 0; index < m_fields.size(); ++index )
		{
			const auto & field = m_fields[index];

			const auto word = words.push({1.0F / field.scale, static_cast< float >(field.octaves), static_cast< float >(field.seed), 0.0F});

			/* A noise of the wetness alone: nothing reads it where the surface cannot be wet; and one which only
			 * moves the height above the water changes nothing where that height is far inside the band. */
			if ( lazy && this->readByWetnessAlone(index) )
			{
				code += "\t" "float ";
				code += fieldName(index);
				code += " = 0.5;" "\n\n"
					"\t" "if ( ";
				code += this->movesWaterTermsAlone(index) ? WetnessEdgeName : WetnessBoundName;
				code += " )" "\n"
					"\t" "{" "\n"
					"\t\t";
				code += fieldName(index);
				code += field.volume ? VolumeFieldCall : PlaneFieldCall;
				code += word;
				code += ");" "\n"
					"\t" "}" "\n\n";

				continue;
			}

			code += "\t" "const float ";
			code += fieldName(index);
			code += field.volume ? VolumeFieldCall : PlaneFieldCall;
			code += word;
			code += ");" "\n";
		}

		return code;
	}

	bool
	LayerRules::readByWetnessAlone (size_t field) const noexcept
	{
		const auto reads = [field] (const Rule & rule) noexcept {
			return std::ranges::any_of(rule, [field] (const Term & term) noexcept {
				return term.field == field;
			});
		};

		return m_wetness.has_value() && reads(*m_wetness) && ( m_fieldsReadOutside & ( 1U << field ) ) == 0U && std::ranges::none_of(m_rules, reads);
	}

	bool
	LayerRules::movesWaterTermsAlone (size_t field) const noexcept
	{
		if ( !m_wetness.has_value() || !this->readByWetnessAlone(field) )
		{
			return false;
		}

		return std::ranges::none_of(*m_wetness, [field] (const Term & term) noexcept {
			return term.field == field && term.type != TermType::HeightAboveWater;
		});
	}

	bool
	LayerRules::wetnessIsBounded () const noexcept
	{
		return m_wetness.has_value() && std::ranges::any_of(*m_wetness, [] (const Term & term) noexcept {
			return term.type == TermType::HeightAboveWater;
		});
	}

	std::string
	LayerRules::maskGLSL (size_t layer, BlockWords & words) const noexcept
	{
		return ruleGLSL(m_rules[layer], words);
	}

	LayerRules::WetnessText
	LayerRules::wetnessGLSL (BlockWords & words) const noexcept
	{
		WetnessText text;

		if ( !m_wetness.has_value() )
		{
			return text;
		}

		WaterConditions water;

		text.value = ruleGLSL(*m_wetness, words, &water);

		if ( !water.mayBe.empty() )
		{
			/* Nothing is wet by the height above a water which does not exist. */
			text.bound = "i.sea.y > 0.5 && " + water.mayBe;
			text.settled = water.settled;
		}

		return text;
	}

	std::string
	LayerRules::ruleGLSL (const Rule & rule, BlockWords & words, WaterConditions * water) noexcept
	{
		std::string code;

		for ( const auto & term : rule )
		{
			if ( !code.empty() )
			{
				code += " * ";
			}

			const auto band = words.push({term.minimum, term.maximum, term.featherMinimum, term.featherMaximum});
			/* The word of what a term counts of the waves; empty for none. */
			std::string wavesWord;

			if ( term.type == TermType::Noise )
			{
				code += "emBand(";
				code += fieldName(term.field);
				code += ", ";
				code += band;
				code += ')';

				continue;
			}

			switch ( term.type )
			{
				case TermType::Slope :
					code += "emBand(emSlope";
					break;

				case TermType::Altitude :
					code += "emBand(emAltitude";
					break;

				case TermType::HeightAboveWater :
					/* Nothing without a sea, whatever the band. */
					code += "i.sea.y * emBand(emWaterHeight";

					/* The height above what the waves reach. */
					if ( term.waves > 0.0F )
					{
						wavesWord = words.push({term.waves, 0.0F, 0.0F, 0.0F});

						code += " - ";
						code += wavesWord;
						code += ".x * ";
						code += WavesName;
					}
					break;

				case TermType::Noise :
					/* Written above. */
					break;
			}

			/* How far the noise may move what the term measures, either way: a value of emField() is from 0 to 1. */
			std::string reach{"0.0"};

			if ( term.field != NoField )
			{
				const auto amplitude = words.push({term.amplitude, 0.0F, 0.0F, 0.0F});

				code += " + ";
				code += amplitude;
				code += ".x * (2.0 * ";
				code += fieldName(term.field);
				code += " - 1.0)";

				reach = amplitude + ".x";
			}

			code += ", ";
			code += band;
			code += ')';

			/* emBand() is 0 below Min - FeatherMin and above Max + FeatherMax, and 1 from Min to Max. */
			if ( water != nullptr && term.type == TermType::HeightAboveWater )
			{
				if ( !water->mayBe.empty() )
				{
					water->mayBe += " && ";
					water->settled += " && ";
				}

				/* What the waves take from the measure, at most: their height in the open sea, where nothing shelters them. */
				std::string lift;

				if ( !wavesWord.empty() )
				{
					lift.append(" + ").append(wavesWord).append(".x * ").append(OpenWavesName);
				}

				/* The feathers as emBand() takes them: never under a micrometre. */
				water->mayBe.append("emWaterHeight >= ").append(band).append(".x - max(").append(band).append(".z, 1.0e-6) - ").append(reach);
				water->mayBe.append(" && emWaterHeight <= ").append(band).append(".y + max(").append(band).append(".w, 1.0e-6) + ").append(reach).append(lift);
				water->settled.append("emWaterHeight >= ").append(band).append(".x + ").append(reach).append(lift);
				water->settled.append(" && emWaterHeight <= ").append(band).append(".y - ").append(reach);
			}
		}

		if ( code.empty() )
		{
			code = "1.0";
		}

		return code;
	}
}
