/*
 * src/Graphics/Geometry/HeightfieldMasks.hpp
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
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

/* Local inclusions for usages. */
#include "Math/Vector.hpp"
#include "PixelFactory/Pixmap.hpp"

/* Forward declarations. */
namespace EmEn::Base::PixelFactory
{
	enum class Channel : uint8_t;
}

namespace EmEn::Graphics::Geometry
{
	/**
	 * @brief Four masks of 8 bits painted over a heightfield surface, with their coarser levels: what a terrain gives to
	 * the material drawn on it, and what the CPU reads at a point.
	 * @details A square lattice of (cells + 1)² points laid over the whole surface, point (0, 0) at its minimum X and Z,
	 * like the points of the heights. Each point holds four values from 0 to 255, one per channel; what a channel means
	 * is the business of whoever writes it (a zone painted by hand, the drainage of the relief, the floor of a forest)
	 * and of the material, whose layers name the channel which paints them (Material::LayeredResource, key 'Mask').
	 * The coarser levels are built by buildPyramid(), each one the 1-2-1 tent of the one before it at half the cells: the
	 * levels of the mask clipmap of Geometry::CDLODTerrainResource.
	 * @note A value class without any GPU object. Written by ONE thread, then given as a pointer to const
	 * (CDLODTerrainResource::setMasks()): it is read from any thread from then on and never written again. A change is
	 * another object.
	 */
	class EMEN_API HeightfieldMasks final
	{
		public:

			/** @brief The channels of a point. */
			static constexpr uint32_t ChannelCount{4};

			/** @brief The largest lattice: 16384 cells a side (1 GiB at its finest level). */
			static constexpr uint32_t MaxCellCount{16384};

			/** @brief The four values of a point. */
			using Texel = std::array< uint8_t, ChannelCount >;

			/** @brief A point of a level by its lattice index along X and Z, 0 at the centre of the surface. */
			struct LatticePoint final
			{
				int64_t x{0};
				int64_t z{0};
			};

			/**
			 * @brief Constructs masks without any point.
			 */
			HeightfieldMasks () noexcept = default;

			/**
			 * @brief Allocates the finest level, every value at 0, and forgets the coarser ones.
			 * @param cellCount The cells along a side: a power of two, from 2 to MaxCellCount.
			 * @return bool False, with nothing allocated, for another count.
			 */
			[[nodiscard]]
			bool initialize (uint32_t cellCount) noexcept;

			/**
			 * @brief Returns whether the finest level is allocated.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isValid () const noexcept
			{
				return m_cellCount != 0;
			}

			/**
			 * @brief Returns the cells along a side of the finest level; 0 before initialize().
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			cellCount () const noexcept
			{
				return m_cellCount;
			}

			/**
			 * @brief Returns the number of levels: 1 once initialized, every level down to one cell after buildPyramid().
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			levelCount () const noexcept
			{
				return static_cast< uint32_t >(m_levels.size());
			}

			/**
			 * @brief Writes one value of the finest level.
			 * @note Nothing is written outside of the lattice, on a channel which does not exist or before initialize().
			 * The coarser levels are not updated: call buildPyramid() when every value is written.
			 * @param pointX The point along X, from 0 to cellCount().
			 * @param pointZ The point along Z, from 0 to cellCount().
			 * @param channel The channel, from 0 to 3.
			 * @param value The value.
			 */
			void
			set (uint32_t pointX, uint32_t pointZ, uint32_t channel, uint8_t value) noexcept
			{
				if ( pointX > m_cellCount || pointZ > m_cellCount || channel >= ChannelCount || m_levels.empty() )
				{
					return;
				}

				m_levels.front()[(((static_cast< size_t >(pointZ) * (static_cast< size_t >(m_cellCount) + 1)) + pointX) * ChannelCount) + channel] = value;
			}

			/**
			 * @brief Returns one value of the finest level.
			 * @param pointX The point along X, from 0 to cellCount().
			 * @param pointZ The point along Z, from 0 to cellCount().
			 * @param channel The channel, from 0 to 3.
			 * @return uint8_t 0 outside of the lattice, for a channel which does not exist or before initialize().
			 */
			[[nodiscard]]
			uint8_t
			value (uint32_t pointX, uint32_t pointZ, uint32_t channel) const noexcept
			{
				if ( pointX > m_cellCount || pointZ > m_cellCount || channel >= ChannelCount || m_levels.empty() )
				{
					return 0;
				}

				return m_levels.front()[(((static_cast< size_t >(pointZ) * (static_cast< size_t >(m_cellCount) + 1)) + pointX) * ChannelCount) + channel];
			}

			/**
			 * @brief Writes a channel of the finest level from a channel of an image stretched over the whole surface,
			 * read between its pixels.
			 * @note The left column of the image lies on the minimum X of the surface and its top row on the minimum Z.
			 * @param channel The channel written, from 0 to 3.
			 * @param image The image, of 8 bits per channel and of any size.
			 * @param source The channel of the image which is read.
			 * @return bool False, with nothing written, before initialize(), for a channel which does not exist, an
			 * image without pixels or one which does not have the channel asked.
			 */
			[[nodiscard]]
			bool setChannel (uint32_t channel, const Base::PixelFactory::Pixmap< uint8_t > & image, Base::PixelFactory::Channel source) noexcept;

			/**
			 * @brief Builds every coarser level from the finest one, down to one cell.
			 * @note To call once every value is written, and before the masks are given to a surface.
			 */
			void buildPyramid () noexcept;

			/**
			 * @brief Returns a point of a level, by its lattice index counted from the centre of the surface: what a
			 * clipmap reads.
			 * @note An index outside of the lattice answers the nearest point of its border; a level which does not
			 * exist answers 0.
			 * @param level The level, 0 being the finest.
			 * @param point The index of the point along X and Z.
			 * @return Texel
			 */
			[[nodiscard]]
			Texel texel (uint32_t level, LatticePoint point) const noexcept;

			/**
			 * @brief Returns the four masks at a place of the surface, from 0 to 1, read between the points of the
			 * finest level: what the fragment program reads close to the camera.
			 * @param shareX The place along X, from 0 (the minimum X of the surface) to 1. Clamped; 0 when not a number.
			 * @param shareZ The place along Z, likewise.
			 * @return Base::Math::Vector< 4, float > Zeros before initialize().
			 */
			[[nodiscard]]
			Base::Math::Vector< 4, float > sample (float shareX, float shareZ) const noexcept;

			/**
			 * @brief Returns the bytes held by every level.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t memoryOccupied () const noexcept;

		private:

			/** @brief The levels, the finest first: four bytes per point, row by row along Z. */
			std::vector< std::vector< uint8_t > > m_levels;
			uint32_t m_cellCount{0};
	};
}
