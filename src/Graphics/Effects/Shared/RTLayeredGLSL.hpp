/*
 * src/Graphics/Effects/Shared/RTLayeredGLSL.hpp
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

/* STL inclusions. */
#include <cstddef>

/* Local inclusions for usages. */
#include "Graphics/Effects/Shared/SeaWavesGLSL.hpp"
#include "Graphics/Material/GPURTMaterialData.hpp"
#include "Graphics/Material/LayeredRayTable.hpp"
#include "Graphics/Material/LayerRulesGLSL.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "Scenes/GPUMeshMetaData.hpp"
#include "Scenes/RayTableLayout.hpp"

/* The numbers the text below holds: a change of a table fails here, beside the program which reads it. */
static_assert(EmEn::Scenes::RayTableLayout::SeaWord == 0 && EmEn::Scenes::RayTableLayout::WavesWord == 1 && EmEn::Scenes::RayTableLayout::WaveWords == 5, "RtSeaWord, RtWavesWord and the five words of the waves of EMEN_RT_LAYERED_READ_GLSL.");
static_assert(EmEn::Scenes::RayTableLayout::SurfaceMasksWords == 14 && EmEn::Scenes::RayTableLayout::MaxMaskLevels == 12, "rtSurfaceMasks() of EMEN_RT_LAYERED_READ_GLSL: two words, then the levels.");
static_assert(
	EmEn::Graphics::Material::LayeredRayTable::SlotsWord == 0 && EmEn::Graphics::Material::LayeredRayTable::StackWord == 1 &&
	EmEn::Graphics::Material::LayeredRayTable::ScalesWord == 2 && EmEn::Graphics::Material::LayeredRayTable::WetModelWord == 3 &&
	EmEn::Graphics::Material::LayeredRayTable::WetFilmWord == 4 && EmEn::Graphics::Material::LayeredRayTable::PlanesWord == 5 &&
	EmEn::Graphics::Material::LayeredRayTable::FieldsWord == 6 && EmEn::Graphics::Material::LayeredRayTable::MaxFields == 8 &&
	EmEn::Graphics::Material::LayeredRayTable::WetnessWord == 14 && EmEn::Graphics::Material::LayeredRayTable::MaxTerms == 8 &&
	EmEn::Graphics::Material::LayeredRayTable::TermWords == 2 && EmEn::Graphics::Material::LayeredRayTable::LayersWord == 30 &&
	EmEn::Graphics::Material::LayeredRayTable::LayerHeaderWords == 4 && EmEn::Graphics::Material::LayeredRayTable::LayerWords == 20,
	"The Rt…Word constants of EMEN_RT_LAYERED_READ_GLSL."
);
static_assert(EmEn::Graphics::Material::LayeredRayTable::Triplanar == 1U && EmEn::Graphics::Material::LayeredRayTable::PaintedAlone == 2U, "RtLayerTriplanar and RtLayerPaintedAlone of EMEN_RT_LAYERED_READ_GLSL.");
static_assert(EmEn::Graphics::Material::GPURTMaterialData::IsLayered == (1U << 12U), "IsLayered of EMEN_RT_LAYERED_READ_GLSL.");
static_assert(offsetof(EmEn::Graphics::Material::GPURTMaterialData, tableOffset) == 7 * (4 * sizeof(float)), "rtMaterialTable() of EMEN_RT_LAYERED_READ_GLSL reads the first float of the eighth word.");
static_assert(offsetof(EmEn::Scenes::GPUMeshMetaData, surfaceMasksOffset) == (2 * (4 * sizeof(float))) + sizeof(float), "rtInstanceMasks() of EMEN_RT_LAYERED_READ_GLSL reads .y of the third word.");
static_assert(EmEn::Graphics::ViewSea::NoTexture == 0xFFFFFFFFU, "RtNoSlot of EMEN_RT_LAYERED_READ_GLSL.");

/**
 * @file
 * @brief What a ray reads of a LAYERED material at a hit: the same stack a pixel of the raster lays
 * (Material::LayeredResource), driven by the table of the material in place of code written for it.
 *
 * The functions the two sides share are the SAME texts (Graphics/Material/LayerRulesGLSL.hpp: the bands, the cover,
 * the noises, the porosity, the far weight, the planes; Graphics/Effects/Shared/SeaWavesGLSL.hpp: the waves): a hit
 * and a pixel cannot drift apart on them. What differs is what a ray has not got: screen derivatives. Every
 * footprint is the ray's (its cone at the hit), given by the caller.
 *
 * Two readings (owner, 2026-12-30: "detail to the reflections, means to the diffuse rays"):
 * - DETAIL (reflections): the slices of the layers are read through the bindless table of 2D array textures, at the
 *   level of detail of the footprint, their heights deciding the cover as on the raster;
 * - MEANS (the diffuse bounce, the probes): no slice is read, a layer is the mean of its slices and every height is
 *   the neutral one. That is LayerRules::weights(), the C++ twin, to the letter.
 *
 * The normal maps of the layers are read with the detail, when the caller gives the tangent frame of the geometry at
 * the hit (a mesh with its tangents): blended like the rest, a triplanar layer by the same bend as the raster
 * (emBendBy()), flattened by the sheet of water a wave leaves. Without the frame, without the detail or without the
 * array in the table of textures, the normal of a hit stays the geometry's.
 *
 * Splice EMEN_RT_LAYERED_GLSL(bindlessSet) AFTER the declarations of `meshSSBO`, `materialSSBO` and `textures2D`
 * (EMEN_RT_SCENE_DATA_GLSL, or the program's own), in a program which enables GL_EXT_nonuniform_qualifier.
 */

/** @brief GLSL: the ray tables of the scene (set 0, binding 5) and the head of the bindless table of 2D array textures. */
#define EMEN_RT_LAYERED_TABLES_GLSL R"GLSL(
/* The ray tables of the scene (set 0, binding 5; Scenes::RayTableLayout): the sea, the masks of the surfaces, the
 * tables of the layered materials (Material::LayeredRayTable). */
layout(set = 0, binding = 5) readonly buffer RayTables { vec4 words[]; } rayTables;

/* Bindless 2D array textures (BindlessTextureManager::Texture2DArrayBinding). */
layout(set = )GLSL"

/** @brief GLSL: the rest of the declaration of the bindless table of 2D array textures. */
#define EMEN_RT_LAYERED_ARRAYS_GLSL R"GLSL(, binding = 5) uniform sampler2DArray textures2DArray[];

)GLSL"

/**
 * @brief GLSL: the two functions of the waves of the sea, around the bindless table of 2D textures of the programs of
 * the rays (`textures2D`). Plain literals: the bodies are those a generated program takes (SeaWavesGLSL).
 */
#define EMEN_RT_LAYERED_SEA_GLSL \
	"vec3 emSeaCascadeWeights (vec2 position, vec4 shelter, vec4 shares, uint shelterSlot)\n{\n" \
	EMEN_SEA_CASCADE_WEIGHTS_BEFORE_GLSL "textures2D" EMEN_SEA_CASCADE_WEIGHTS_AFTER_GLSL \
	"}\n\n" \
	"float emSeaRise (vec2 position, vec3 weights, vec4 surface, vec4 cascades, float cell)\n{\n" \
	EMEN_SEA_RISE_BEFORE_GLSL "textures2D" EMEN_SEA_RISE_AFTER_GLSL \
	"}\n\n"

/**
 * @brief GLSL: what the stack of a layered material reads at a hit: the tables, the masks of a surface, a rule, the
 * slices of the layers.
 * @note ⚠️ Two macros for one text (this one, then EMEN_RT_LAYERED_SURFACE_GLSL): MSVC refuses one string literal
 * over 16380 bytes (C2026, docs/caution-points.md). Keep each one well under it.
 */
#define EMEN_RT_LAYERED_READ_GLSL R"GLSL(
/* Where things are in the ray tables (Scenes::RayTableLayout, Material::LayeredRayTable; asserted beside this text). */
const uint RtSeaWord = 0u;
const uint RtWavesWord = 1u;
const uint RtStackWord = 1u;
const uint RtScalesWord = 2u;
const uint RtWetModelWord = 3u;
const uint RtWetFilmWord = 4u;
const uint RtPlanesWord = 5u;
const uint RtFieldsWord = 6u;
const uint RtWetnessWord = 14u;
const uint RtLayersWord = 30u;
const uint RtLayerHeaderWords = 4u;
const uint RtLayerWords = 20u;
const int RtMaxTerms = 8;
const int RtMaxFields = 8;
const int RtMaxLayers = 16;
const uint RtLayerTriplanar = 1u;
const uint RtLayerPaintedAlone = 2u;
/* The types of the terms of a rule (Material::LayerRules::TermType). */
const int RtTermNoise = 2;
const int RtTermHeightAboveWater = 3;
/* A texture the bindless table has not got. */
const uint RtNoSlot = 0xFFFFFFFFu;
/* The height of a layer whose slices are not read (Material::LayerRules::NeutralHeight). */
const float RtNeutralHeight = 0.5;
/* The material is a stack of layers and has a table (Material::GPURTMaterialData::IsLayered). */
const uint IsLayered = 1u << 12;

/* What a hit on a layered material is, once its stack is laid and its wetness applied. */
struct RtLayeredSurface
{
	vec3 albedo;
	float occlusion;
	float roughness;
	float metalness;
	/* The normal in the tangent space of the geometry, of length 1: (0, 0, 1) is the geometry's. */
	vec3 normal;
};

/* Where the table of a material begins in the ray tables, its record beginning at matBase in materialSSBO. */
uint rtMaterialTable (uint matBase)
{
	return floatBitsToUint(materialSSBO.materials[matBase + 7u].x);
}

/* Where the record of the masks of an instance's surface begins in the ray tables; 0 for none. */
uint rtInstanceMasks (uint instanceIndex)
{
	return meshSSBO.meshEntries[instanceIndex * 3u + 2u].y;
}

/* The four masks of a surface at a place of its own space: hfMasksAt() of the raster, the footprint of the ray (in
 * metres) in place of the pixel's. The level is the one of the MASK clipmap whose texel matches the footprint, never
 * finer than the finest level which holds the place, sliding to the next one over the outer tenth. The record holds
 * the levels of the masks themselves (Scenes::RayTableLayout::SurfaceMasksWords). */
vec4 rtSurfaceMasks (uint masksBase, vec2 xz, float footprint)
{
	if ( masksBase == 0u )
	{
		return vec4(0.0);
	}

	const vec4 head = rayTables.words[masksBase];
	const uint slot = floatBitsToUint(head.x);

	if ( slot == RtNoSlot || head.w < 0.5 )
	{
		return vec4(0.0);
	}

	const vec4 ratio = rayTables.words[masksBase + 1u];
	const int levelCount = clamp(int(head.z), 1, 12);
	const float wanted = log2(max(footprint / (head.y * ratio.x), 1.0));

	float finest = float(levelCount - 1);

	for ( int level = 0; level < levelCount; ++level )
	{
		const vec4 extent = rayTables.words[masksBase + 2u + uint(level)];
		const vec2 offset = abs(xz - extent.xy);
		const float reach = max(offset.x, offset.y);

		if ( reach < extent.z )
		{
			finest = float(level) + clamp((reach - (extent.z * 0.9)) / (extent.z * 0.1), 0.0, 1.0);

			break;
		}
	}

	const float level = min(max(wanted, finest), float(levelCount - 1));
	const int lower = int(floor(level));
	const int upper = min(lower + 1, levelCount - 1);
	const vec2 lowerUV = ((xz / (rayTables.words[masksBase + 2u + uint(lower)].w * ratio.x)) + 0.5) / ratio.y;
	const vec2 upperUV = ((xz / (rayTables.words[masksBase + 2u + uint(upper)].w * ratio.x)) + 0.5) / ratio.y;

	return mix(
		textureLod(textures2DArray[nonuniformEXT(slot)], vec3(lowerUV, float(lower)), 0.0),
		textureLod(textures2DArray[nonuniformEXT(slot)], vec3(upperUV, float(upper)), 0.0),
		level - float(lower)
	);
}

/* What a rule gives at the hit: the product of its terms, as Material::LayerRules writes it for a pixel. A term is
 * two words: (min, max, feather below, feather above), (amplitude of its noise, heights of the waves, type, noise). */
float rtLayerRule (uint ruleBase, int count, float slope, float altitude, float waterHeight, float seaPresent, float seaWaves, float fields[8])
{
	float mask = 1.0;

	for ( int index = 0; index < min(count, RtMaxTerms); ++index )
	{
		const vec4 band = rayTables.words[ruleBase + uint(index) * 2u];
		const vec4 more = rayTables.words[ruleBase + uint(index) * 2u + 1u];
		const int type = int(more.z);
		const int field = int(more.w);

		if ( type == RtTermNoise )
		{
			mask *= emBand(fields[clamp(field, 0, RtMaxFields - 1)], band);

			continue;
		}

		float value = type == 0 ? slope : ( type == 1 ? altitude : waterHeight - more.y * seaWaves );

		if ( field >= 0 )
		{
			value += more.x * (2.0 * fields[min(field, RtMaxFields - 1)] - 1.0);
		}

		/* Nothing by the height above a water which does not exist. */
		mask *= ( type == RtTermHeightAboveWater ? seaPresent : 1.0 ) * emBand(value, band);
	}

	return mask;
}

/* The level of detail of a slice read with a footprint of 'repeats' repeats of the texture. */
float rtArrayLod (uint slot, float repeats)
{
	const ivec3 size = textureSize(textures2DArray[nonuniformEXT(slot)], 0);

	return log2(max(repeats, 1.0e-12)) + 0.5 * log2(float(size.x * size.y));
}

/* emRead() of the raster with the footprint of the ray: one slice at the scale of a layer, and at its far scale for
 * the share 'farShare' asks. footprint: in the unit of 'uv'. word: (repeat X, repeat Y, -, far scale over the near one). */
vec4 rtReadSlice (uint slot, vec2 uv, float footprint, float slice, vec4 word, float farShare)
{
	vec4 texel = vec4(0.0);
	const float repeats = footprint * max(word.x, word.y);

	if ( farShare < 1.0 )
	{
		texel = textureLod(textures2DArray[nonuniformEXT(slot)], vec3(uv * word.xy, slice), rtArrayLod(slot, repeats)) * (1.0 - farShare);
	}

	if ( farShare > 0.0 )
	{
		const vec2 wide = word.xy * word.w;

		texel += textureLod(textures2DArray[nonuniformEXT(slot)], vec3(uv * wide, slice), rtArrayLod(slot, repeats * word.w)) * farShare;
	}

	return texel;
}

/* emReadPlanes() of the raster with the footprint of the ray, in metres: a triplanar layer on the planes which
 * weigh. The frames of the planes are the raster's (T where u grows, B where v decreases). */
vec4 rtReadPlanes (uint slot, vec3 p, float footprint, vec3 side, vec3 planes, float slice, vec4 word, float farShare)
{
	vec4 texel = vec4(0.0);

	if ( planes.x > 0.0 )
	{
		texel += planes.x * rtReadSlice(slot, vec2(-side.x * p.z, -p.y), footprint, slice, word, farShare);
	}

	if ( planes.y > 0.0 )
	{
		texel += planes.y * rtReadSlice(slot, vec2(side.y * p.x, p.z), footprint, slice, word, farShare);
	}

	if ( planes.z > 0.0 )
	{
		texel += planes.z * rtReadSlice(slot, vec2(side.z * p.x, -p.y), footprint, slice, word, farShare);
	}

	return texel;
}

/* What the reading of the slices of a hit needs. */
struct RtLayerReader
{
	uint albedoSlot;
	uint dataSlot;
	uint normalSlot;
	vec3 position;
	vec2 uv;
	/* The wide and the narrow sides of the footprint of the ray, in the coordinates of the surface and in metres. */
	float wideUV;
	float narrowUV;
	float wideMetres;
	float narrowMetres;
	float viewHeight;
	vec3 side;
	vec3 planes;
	vec2 farBlend;
	/* The slices are read; else a layer is the mean of its slices. */
	bool detail;
	/* The normal maps are read: the tangent frame of the geometry at the hit (columns T, B, N, in the world, of
	 * length 1) and its normal. */
	bool bend;
	mat3 frame;
	vec3 normal;
};

/* The share of its far scale a layer shows: farShareGLSL() of the raster. */
float rtLayerFarShare (RtLayerReader reader, vec4 word, bool triplanar)
{
	if ( !reader.detail || word.w <= 0.0 )
	{
		return 0.0;
	}

	return emFarWeight(( triplanar ? reader.narrowMetres : reader.narrowUV ) * max(word.x, word.y) * reader.viewHeight, reader.farBlend);
}

/* The data of a layer at the hit (occlusion, roughness, metalness, height): its slice, or its means under the
 * neutral height. */
vec4 rtLayerData (RtLayerReader reader, uint layerBase, float slice, vec4 word, bool triplanar, float farShare)
{
	if ( !reader.detail )
	{
		return vec4(rayTables.words[layerBase + 3u].rgb, RtNeutralHeight);
	}

	return triplanar
		? rtReadPlanes(reader.dataSlot, reader.position, reader.wideMetres, reader.side, reader.planes, slice, word, farShare)
		: rtReadSlice(reader.dataSlot, reader.uv, reader.wideUV, slice, word, farShare);
}

/* The albedo of a layer at the hit, in linear light: its slice, or its mean. */
vec3 rtLayerAlbedo (RtLayerReader reader, uint layerBase, float slice, vec4 word, bool triplanar, float farShare)
{
	if ( !reader.detail )
	{
		return rayTables.words[layerBase + 2u].rgb;
	}

	return ( triplanar
		? rtReadPlanes(reader.albedoSlot, reader.position, reader.wideMetres, reader.side, reader.planes, slice, word, farShare)
		: rtReadSlice(reader.albedoSlot, reader.uv, reader.wideUV, slice, word, farShare) ).rgb;
}

/* The X and Y of a texel of the normal array, scaled by the layer (word.z): the decoding of the raster. */
vec2 rtBump (vec4 texel, vec4 word)
{
	return (texel.rg * 2.0 - 1.0) * word.z;
}

/* The X and Y of the normal of a layer at the hit, in the tangent space of the geometry: normalGLSL() of the raster.
 * A triplanar layer bends the normal of the geometry on each plane which weighs (emReadPlanesNormal() of the raster,
 * the same frames as rtReadPlanes()). */
vec2 rtLayerNormal (RtLayerReader reader, float slice, vec4 word, bool triplanar, float farShare)
{
	if ( !reader.bend )
	{
		return vec2(0.0);
	}

	if ( !triplanar )
	{
		return rtBump(rtReadSlice(reader.normalSlot, reader.uv, reader.wideUV, slice, word, farShare), word);
	}

	const vec3 p = reader.position;
	const vec3 side = reader.side;
	/* Never null: a sum which cancels out leaves the normal of the geometry. */
	vec3 world = reader.normal * 1.0e-6;

	if ( reader.planes.x > 0.0 )
	{
		world += reader.planes.x * emBendBy(rtBump(rtReadSlice(reader.normalSlot, vec2(-side.x * p.z, -p.y), reader.wideMetres, slice, word, farShare), word), vec3(0.0, 0.0, -side.x), vec3(0.0, 1.0, 0.0), vec3(side.x, 0.0, 0.0), reader.normal);
	}

	if ( reader.planes.y > 0.0 )
	{
		world += reader.planes.y * emBendBy(rtBump(rtReadSlice(reader.normalSlot, vec2(side.y * p.x, p.z), reader.wideMetres, slice, word, farShare), word), vec3(side.y, 0.0, 0.0), vec3(0.0, 0.0, -1.0), vec3(0.0, side.y, 0.0), reader.normal);
	}

	if ( reader.planes.z > 0.0 )
	{
		world += reader.planes.z * emBendBy(rtBump(rtReadSlice(reader.normalSlot, vec2(side.z * p.x, -p.y), reader.wideMetres, slice, word, farShare), word), vec3(side.z, 0.0, 0.0), vec3(0.0, 1.0, 0.0), vec3(0.0, 0.0, side.z), reader.normal);
	}

	return (transpose(reader.frame) * normalize(world)).xy;
}

)GLSL"

/** @brief GLSL: the stack of a layered material at a hit, after EMEN_RT_LAYERED_READ_GLSL. */
#define EMEN_RT_LAYERED_SURFACE_GLSL R"GLSL(
/* The stack of a layered material at a hit.
 * tableBase: rtMaterialTable(). masksBase: rtInstanceMasks(). position, normal: of the hit, in the world, the normal
 * of length 1. surfaceXZ: the hit in the space of its instance (where the masks of a surface are). uv: the texture
 * coordinates of the hit, uvPerMetre how much of them one metre of the surface takes. narrow, wide: the two sides of
 * the footprint of the ray on the surface, in metres (across the ray, and stretched by the incidence). viewHeight:
 * how many footprints the height of the view takes (the pixels of the raster). detail: the slices are read.
 * frame: the tangent frame of the geometry at the hit (columns T, B, N, in the world, of length 1), read only when
 * 'framed' says the hit has one: the normal maps of the layers are then read with the detail. */
RtLayeredSurface rtLayeredSurface (uint tableBase, uint masksBase, vec3 position, vec2 surfaceXZ, vec3 normal, vec2 uv, float uvPerMetre, float narrow, float wide, float viewHeight, bool detail, mat3 frame, bool framed)
{
	const vec4 slots = rayTables.words[tableBase];
	const vec4 stack = rayTables.words[tableBase + RtStackWord];
	const vec4 scales = rayTables.words[tableBase + RtScalesWord];
	const vec4 wetModel = rayTables.words[tableBase + RtWetModelWord];
	const vec4 wetFilm = rayTables.words[tableBase + RtWetFilmWord];
	const vec4 planesWord = rayTables.words[tableBase + RtPlanesWord];
	const float depth = stack.x;
	const int layerCount = clamp(int(stack.y), 1, RtMaxLayers);
	const int fieldCount = clamp(int(stack.z), 0, RtMaxFields);
	const int wetCount = min(int(stack.w), RtMaxTerms);
	const bool wetStack = wetCount >= 0;
	const bool sheetStack = wetStack && wetFilm.y > 0.0;

	/* The measures of the rules. */
	const float slope = degrees(acos(clamp(normal.y, -1.0, 1.0)));
	const float altitude = position.y;
	const vec4 sea = rayTables.words[RtSeaWord];
	const float waterHeight = position.y - sea.x;
	const vec4 seaHeights = rayTables.words[RtWavesWord + 4u];
	const float openWaves = length(seaHeights.xyz);

	/* The wetness is known before the layers: where the surface cannot be wet, nothing of it is computed. The same
	 * two bounds as the raster: where the rule may give something, and where the waves cannot change what it gives. */
	bool wetBound = wetStack;
	bool wetSettled = true;
	bool wetByWater = false;

	for ( int index = 0; index < wetCount; ++index )
	{
		const vec4 band = rayTables.words[tableBase + RtWetnessWord + uint(index) * 2u];
		const vec4 more = rayTables.words[tableBase + RtWetnessWord + uint(index) * 2u + 1u];

		if ( int(more.z) != RtTermHeightAboveWater )
		{
			continue;
		}

		const float reach = more.w >= 0.0 ? more.x : 0.0;
		const float lift = more.y * openWaves;

		wetByWater = true;
		wetBound = wetBound && waterHeight >= band.x - max(band.z, 1.0e-6) - reach && waterHeight <= band.y + max(band.w, 1.0e-6) + reach + lift;
		wetSettled = wetSettled && waterHeight >= band.x + reach + lift && waterHeight <= band.y - reach;
	}

	if ( wetByWater )
	{
		wetBound = wetBound && sea.y > 0.5;
	}

	const bool wetEdge = wetByWater && wetBound && !wetSettled;

	/* The waves of the sea over the hit: read where the wetness depends on them, and near the level of the sea. */
	const bool sheetNear = sheetStack && sea.y > 0.5 && openWaves > 0.0 && waterHeight > -(wetFilm.w * openWaves) - wetFilm.x && waterHeight < wetFilm.w * openWaves + wetFilm.y;
	vec3 seaWeights = vec3(0.0);
	float seaWaves = 0.0;

	if ( wetEdge || sheetNear )
	{
		const uint shelterSlot = floatBitsToUint(rayTables.words[RtWavesWord + 1u].w);

		if ( shelterSlot != RtNoSlot )
		{
			seaWeights = emSeaCascadeWeights(position.xz, rayTables.words[RtWavesWord + 2u], rayTables.words[RtWavesWord + 3u], shelterSlot);
		}

		const vec3 kept = seaWeights * seaHeights.xyz;

		seaWaves = sqrt(dot(kept, kept));
	}

	/* The noises of the stack. */
	float fields[8] = float[8](0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0);

	for ( int index = 0; index < fieldCount; ++index )
	{
		const vec4 field = rayTables.words[tableBase + RtFieldsWord + uint(index)];

		fields[index] = field.w > 0.5
			? emVolumeField(position, wide, vec4(field.xyz, 0.0))
			: emField(position.xz, wide, vec4(field.xyz, 0.0));
	}

	const float wet = wetBound ? rtLayerRule(tableBase + RtWetnessWord, wetCount, slope, altitude, waterHeight, sea.y, seaWaves, fields) : 0.0;

	/* Where the surface of the sea stands over the hit, and the sheet of water it leaves just above itself. */
	float seaRise = 0.0;
	float sheet = 0.0;

	if ( sheetNear && wet > 0.0 && waterHeight > -(wetFilm.w * seaWaves) - wetFilm.x && waterHeight < wetFilm.w * seaWaves + wetFilm.y )
	{
		seaRise = emSeaRise(position.xz, seaWeights, rayTables.words[RtWavesWord], rayTables.words[RtWavesWord + 1u], rayTables.words[RtWavesWord + 3u].w);

		const float above = waterHeight - seaRise;

		sheet = wet * smoothstep(-planesWord.y, 0.0, above) * (1.0 - smoothstep(0.0, wetFilm.y, above));
	}

	/* How the slices are read. */
	RtLayerReader reader;
	reader.albedoSlot = floatBitsToUint(slots.x);
	reader.dataSlot = floatBitsToUint(slots.y);
	reader.normalSlot = floatBitsToUint(slots.z);
	reader.detail = detail && reader.albedoSlot != RtNoSlot && reader.dataSlot != RtNoSlot;
	reader.bend = reader.detail && framed && reader.normalSlot != RtNoSlot;
	reader.frame = frame;
	reader.normal = normal;
	reader.position = position;
	reader.uv = uv;
	reader.wideUV = wide * uvPerMetre;
	reader.narrowUV = narrow * uvPerMetre;
	reader.wideMetres = wide;
	reader.narrowMetres = narrow;
	reader.viewHeight = max(viewHeight, 1.0);
	reader.side = mix(vec3(-1.0), vec3(1.0), greaterThanEqual(normal, vec3(0.0)));
	reader.planes = emPlaneWeights(normal, planesWord.x);
	reader.farBlend = scales.xy;

	/* The masks which paint layers, read once and only for a stack which has some. */
	vec4 masks = vec4(0.0);
	bool masksRead = false;

	/* Layer 0, the ground. */
	const uint groundBase = tableBase + RtLayersWord;
	const vec4 groundWord = rayTables.words[groundBase];
	const vec4 groundMore = rayTables.words[groundBase + 1u];
	const bool groundTriplanar = (uint(groundMore.x) & RtLayerTriplanar) != 0u;
	const float groundFar = rtLayerFarShare(reader, groundWord, groundTriplanar);

	vec3 albedo = rtLayerAlbedo(reader, groundBase, 0.0, groundWord, groundTriplanar, groundFar);
	vec4 data = rtLayerData(reader, groundBase, 0.0, groundWord, groundTriplanar, groundFar);
	vec2 bump = rtLayerNormal(reader, 0.0, groundWord, groundTriplanar, groundFar);
	float porosity = wet > 0.0 ? emPorosityOf(groundMore.w, data, wetModel) : 0.0;

	/* The layers by their rules, each over what lies under it; then the layers a mask paints, over the whole stack. */
	for ( int pass = 0; pass < 2; ++pass )
	{
		for ( int layer = ( pass == 0 ? 1 : 0 ); layer < layerCount; ++layer )
		{
			const uint layerBase = tableBase + RtLayersWord + uint(layer) * RtLayerWords;
			const vec4 more = rayTables.words[layerBase + 1u];
			const uint layerFlags = uint(more.x);
			float mask = 0.0;

			if ( pass == 0 )
			{
				if ( (layerFlags & RtLayerPaintedAlone) != 0u )
				{
					continue;
				}

				mask = rtLayerRule(layerBase + RtLayerHeaderWords, int(more.z), slope, altitude, waterHeight, sea.y, seaWaves, fields);
			}
			else
			{
				const int channel = int(more.y);

				if ( channel < 0 )
				{
					continue;
				}

				if ( !masksRead )
				{
					masks = rtSurfaceMasks(masksBase, surfaceXZ, wide);
					masksRead = true;
				}

				mask = masks[min(channel, 3)];
			}

			if ( mask > 0.0 )
			{
				const vec4 word = rayTables.words[layerBase];
				const bool triplanar = (layerFlags & RtLayerTriplanar) != 0u;
				const float farShare = rtLayerFarShare(reader, word, triplanar);
				const vec4 layerData = rtLayerData(reader, layerBase, float(layer), word, triplanar, farShare);
				const float share = emCover(mask, layerData.a, data.a, depth);

				if ( share > 0.0 )
				{
					albedo = mix(albedo, rtLayerAlbedo(reader, layerBase, float(layer), word, triplanar, farShare), share);
					data = mix(data, layerData, share);
					bump = mix(bump, rtLayerNormal(reader, float(layer), word, triplanar, farShare), share);

					if ( wet > 0.0 )
					{
						porosity = mix(porosity, emPorosityOf(more.w, layerData, wetModel), share);
					}
				}
			}
		}
	}

	RtLayeredSurface surface;
	surface.albedo = albedo;
	surface.occlusion = data.r;
	surface.roughness = data.g;
	surface.metalness = data.b;
	surface.normal = normalize(vec3(bump, sqrt(max(1.0 - dot(bump, bump), 0.0)) + 1.0e-4));

	/* The wide variation of the colour. */
	if ( scales.z >= 0.0 )
	{
		surface.albedo *= 1.0 + scales.w * (2.0 * fields[min(int(scales.z), RtMaxFields - 1)] - 1.0);
	}

	/* The wetness: the colour goes down with the porosity, the roughness with it at a share of the wetness. A ground
	 * under the sea is darker, not glossier: it has no film of water in the air. */
	if ( wet > 0.0 )
	{
		const float wetFactor = mix(1.0, wetModel.x, porosity);
		const float film = wet * mix(1.0, smoothstep(-wetFilm.x, 0.0, waterHeight - seaRise), sea.y);

		surface.albedo *= mix(1.0, wetFactor, wet);
		surface.roughness *= mix(1.0, wetFactor, wetModel.y * film);

		/* The sheet of water a wave leaves just above itself: smooth, and flat over the relief of the ground. */
		if ( sheetStack )
		{
			surface.roughness = mix(surface.roughness, wetFilm.z, sheet);
			surface.normal = normalize(mix(surface.normal, vec3(0.0, 0.0, 1.0), sheet));
		}
	}

	return surface;
}
)GLSL"

/**
 * @brief GLSL: everything a program of the rays needs to read a layered material at a hit.
 * @param bindlessSet The descriptor set index the program binds the BindlessTextureManager's set at.
 * @note ⚠️ This macro only CHAINS pieces, each one holding one raw string which closes its macro (cppcheck:
 * Graphics/Effects/Shared/RTAlphaTestGLSL.hpp, EMEN_RT_SCENE_DATA_GLSL).
 */
#define EMEN_RT_LAYERED_GLSL(bindlessSet) \
	EMEN_RT_LAYERED_TABLES_GLSL #bindlessSet EMEN_RT_LAYERED_ARRAYS_GLSL \
	EMEN_LAYER_BLEND_GLSL EMEN_LAYER_NOISE_GLSL EMEN_LAYER_VOLUME_NOISE_GLSL EMEN_LAYER_POROSITY_GLSL \
	EMEN_LAYER_FAR_WEIGHT_GLSL EMEN_LAYER_PLANE_WEIGHTS_GLSL EMEN_LAYER_BEND_GLSL \
	EMEN_RT_LAYERED_SEA_GLSL EMEN_RT_LAYERED_READ_GLSL EMEN_RT_LAYERED_SURFACE_GLSL
