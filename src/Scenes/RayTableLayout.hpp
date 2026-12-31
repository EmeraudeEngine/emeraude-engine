/*
 * src/Scenes/RayTableLayout.hpp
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

/**
 * @brief The tables of a scene the rays read beside its fixed records (Scenes::SceneMetaData, binding 5 of the
 * ray-tracing set), in WORDS of four floats: what the scene itself writes there, and where. The programs of the rays
 * read it by these numbers (Graphics/Effects/Shared/RTLayeredGLSL.hpp, which asserts them beside its text).
 * @note After the header come, in no fixed order, the records of the surfaces which give masks (a mesh names its own
 * by GPUMeshMetaData::surfaceMasksOffset) and the tables of the materials (GPURTMaterialData::tableOffset). No record
 * and no table begins at word 0: an offset of 0 says "none".
 */
namespace EmEn::Scenes::RayTableLayout
{
	/** @brief (the level of the sea at rest, the world Y in metres; 1 with a sea, 0 without; -; -). */
	constexpr size_t SeaWord{0};
	/** @brief The waves of the sea, as a view block holds them (Graphics::ViewSea::waveWords()): WaveWords words. */
	constexpr size_t WavesWord{1};
	/** @brief Graphics::ViewSea::WaveWordCount. */
	constexpr size_t WaveWords{5};
	/** @brief What the scene writes before any record. */
	constexpr size_t HeaderWords{WavesWord + WaveWords};

	/** @brief How many levels the mask clipmap of a surface holds at most (Graphics::Geometry::HeightfieldSurface::MaxMaskLevels). */
	constexpr size_t MaxMaskLevels{12};
	/**
	 * @brief The record of a surface which gives masks: (the bindless slot of its mask clipmap, a 2D array texture,
	 * as the bits of an int; -1 when the table refused it, the size of a texel of the finest mask level in metres, the
	 * count of mask levels, 1 when the surface has masks), (1: the scale of the texels below, texels of a mask level a
	 * side, -, -), then per level of the MASK clipmap (the centre on X, on Z, the half extent the level is valid over,
	 * the size of its texel), all in the space of the surface.
	 */
	constexpr size_t SurfaceMasksWords{2 + MaxMaskLevels};

	/** @brief How many words the tables of a scene hold: its header, eight surfaces, and the stacks of about ten layered materials of sixteen layers. */
	constexpr size_t MaxWords{4096};
}
