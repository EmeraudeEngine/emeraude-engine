/*
 * src/Graphics/Material/LayeredRayTable.hpp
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
#include <cstdint>

/**
 * @brief The table a layered material gives the rays (Interface::exportRTTable()), in WORDS of four floats: where
 * each thing is. The programs of the rays read it by these numbers (Graphics/Effects/Shared/RTLayeredGLSL.hpp,
 * which asserts them beside its text); LayeredResource and LayerRules write it.
 * @note A table has one size per count of layers: LayersWord + layers * LayerWords. A rule always takes
 * MaxTerms * TermWords words, the terms it has not being left at zero.
 */
namespace EmEn::Graphics::Material::LayeredRayTable
{
	/** @brief The bindless slots of the array textures a ray reads, as the bits of an unsigned int (albedo, data, normal, -); 0xFFFFFFFF for one the table of textures of the scene has not got. Written by the scene. */
	constexpr size_t SlotsWord{0};
	/** @brief (blend depth, count of layers, count of noises, count of terms of the wetness; -1 for a stack without one). */
	constexpr size_t StackWord{1};
	/** @brief (the share of the view's height under which a tile shows its far scale, the one above which it does not, the noise of the variation; -1 for none, its amplitude). */
	constexpr size_t ScalesWord{2};
	/** @brief The model of the wetness: (darkest factor, roughness share, the roughness where the porosity begins, the one where it is whole). */
	constexpr size_t WetModelWord{3};
	/** @brief The film and the sheet of the wetness: (how far under the surface of the sea the film ends, the depth of the sheet, its roughness, how many heights of the waves bound their surface). */
	constexpr size_t WetFilmWord{4};
	/** @brief (what a plane of a triplanar layer must face the surface by to weigh, how far under the sea the sheet ends, -, -). */
	constexpr size_t PlanesWord{5};
	/** @brief The noises, MaxFields words: (1 / scale in metres, octaves, seed, 1 for a volume). */
	constexpr size_t FieldsWord{6};
	/** @brief How many noises a table holds (LayerRules::MaxFields). */
	constexpr size_t MaxFields{8};
	/** @brief How many terms a rule holds (LayerRules::MaxTerms). */
	constexpr size_t MaxTerms{8};
	/** @brief A term: (min, max, feather below, feather above) then (amplitude of its noise, heights of the waves, type, its noise; -1 for none). */
	constexpr size_t TermWords{2};
	/** @brief The rule of the wetness. */
	constexpr size_t WetnessWord{FieldsWord + MaxFields};
	/** @brief The first layer. */
	constexpr size_t LayersWord{WetnessWord + (MaxTerms * TermWords)};
	/**
	 * @brief What a layer begins with: (repeat X, repeat Y, normal scale, far scale over the near one), (its flags,
	 * the mask which paints it; -1 for none, count of terms of its rule, porosity), the means of its albedo slice
	 * in linear light (r, g, b, -), the means of its data slice (occlusion, roughness, metalness, height).
	 */
	constexpr size_t LayerHeaderWords{4};
	/** @brief One layer: its header, then its rule. */
	constexpr size_t LayerWords{LayerHeaderWords + (MaxTerms * TermWords)};

	/** @brief A flag of a layer (their sum is a float which holds an integer): read at the position in the world, on three planes. */
	constexpr uint32_t Triplanar{1U << 0U};
	/** @brief A flag of a layer: it has no rule, it lies only where its mask paints it. */
	constexpr uint32_t PaintedAlone{1U << 1U};

	/** @brief How many words the table of a stack of that many layers takes. */
	[[nodiscard]]
	constexpr
	size_t
	wordCount (size_t layers) noexcept
	{
		return LayersWord + (layers * LayerWords);
	}
}
