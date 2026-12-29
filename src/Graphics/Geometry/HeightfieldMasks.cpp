/*
 * src/Graphics/Geometry/HeightfieldMasks.cpp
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

#include "HeightfieldMasks.hpp"

/* STL inclusions. */
#include <algorithm>
#include <bit>
#include <cmath>

namespace EmEn::Graphics::Geometry
{
	using namespace Base;

	namespace
	{
		/** @brief Returns a place from 0 to 1 as a position between the points of a lattice of 'cells' cells. */
		[[nodiscard]]
		float
		latticePosition (float share, uint32_t cells) noexcept
		{
			/* NOTE: Written as what is accepted: a value which is not a number fails the comparison. */
			if ( share > 0.0F )
			{
				return std::min(share, 1.0F) * static_cast< float >(cells);
			}

			return 0.0F;
		}
	}

	namespace
	{
		/** @brief One point of the level above and its weight in the tent. */
		struct Tap final
		{
			size_t point{0};
			uint32_t weight{0};
		};

		/**
		 * @brief Returns the level under a level: half of its cells, each point the 1-2-1 tent of the points around it
		 * along both axes, rounded to the nearest.
		 * @param source The points of the level above, (cells + 1)² of them, four values each.
		 * @param cells The cells of the level above along a side. @pre Even, and matching the size of source.
		 */
		[[nodiscard]]
		std::vector< uint8_t >
		halvedLevel (const std::vector< uint8_t > & source, uint32_t cells) noexcept
		{
			const auto sourceLast = static_cast< size_t >(cells);
			const auto sourcePoints = sourceLast + 1;
			const auto targetPoints = (sourceLast / 2) + 1;
			std::vector< uint8_t > target;
			target.reserve(targetPoints * targetPoints * HeightfieldMasks::ChannelCount);

			/* The three points of the level above around a point of this one, along one axis, with the 1-2-1 weights of
			 * the tent. On a border the missing neighbour is the border point itself. */
			const auto tentTaps = [sourceLast] (size_t point) noexcept -> std::array< Tap, 3 > {
				const auto centre = point * 2;

				return {{
					{.point = centre > 0 ? centre - 1 : 0, .weight = 1U},
					{.point = centre, .weight = 2U},
					{.point = std::min(centre + 1, sourceLast), .weight = 1U}
				}};
			};

			for ( size_t pointZ = 0; pointZ < targetPoints; ++pointZ )
			{
				const auto rows = tentTaps(pointZ);

				for ( size_t pointX = 0; pointX < targetPoints; ++pointX )
				{
					const auto columns = tentTaps(pointX);

					for ( size_t channel = 0; channel < HeightfieldMasks::ChannelCount; ++channel )
					{
						/* The weights sum to 16. */
						uint32_t sum = 8U;

						for ( const auto & row : rows )
						{
							for ( const auto & column : columns )
							{
								sum += row.weight * column.weight * source[(((row.point * sourcePoints) + column.point) * HeightfieldMasks::ChannelCount) + channel];
							}
						}

						target.push_back(static_cast< uint8_t >(sum / 16U));
					}
				}
			}

			return target;
		}
	}

	bool
	HeightfieldMasks::initialize (uint32_t cellCount) noexcept
	{
		if ( cellCount < 2 || cellCount > MaxCellCount || !std::has_single_bit(cellCount) )
		{
			return false;
		}

		const auto points = static_cast< size_t >(cellCount) + 1;

		m_levels.clear();
		m_levels.emplace_back(points * points * ChannelCount, uint8_t{0});
		m_cellCount = cellCount;

		return true;
	}

	bool
	HeightfieldMasks::setChannel (uint32_t channel, const PixelFactory::Pixmap< uint8_t > & image, PixelFactory::Channel source) noexcept
	{
		const auto sourceIndex = static_cast< size_t >(source);

		if ( !this->isValid() || channel >= ChannelCount || image.width() == 0 || image.height() == 0 || sourceIndex >= image.colorCount< size_t >() )
		{
			return false;
		}

		const auto points = static_cast< size_t >(m_cellCount) + 1;
		const auto colorCount = image.colorCount< size_t >();
		const auto width = static_cast< size_t >(image.width());
		const auto lastColumn = width - 1;
		const auto lastRow = static_cast< size_t >(image.height()) - 1;
		const auto & pixels = image.data();
		auto & level = m_levels.front();

		const auto read = [&pixels, width, colorCount, sourceIndex] (size_t pixelX, size_t pixelY) {
			return static_cast< float >(pixels[(((pixelY * width) + pixelX) * colorCount) + sourceIndex]);
		};

		for ( size_t pointZ = 0; pointZ < points; ++pointZ )
		{
			const auto row = (static_cast< float >(pointZ) / static_cast< float >(m_cellCount)) * static_cast< float >(lastRow);
			const auto row0 = std::min(static_cast< size_t >(row), lastRow);
			const auto row1 = std::min(row0 + 1, lastRow);
			const auto shareZ = row - static_cast< float >(row0);

			for ( size_t pointX = 0; pointX < points; ++pointX )
			{
				const auto column = (static_cast< float >(pointX) / static_cast< float >(m_cellCount)) * static_cast< float >(lastColumn);
				const auto column0 = std::min(static_cast< size_t >(column), lastColumn);
				const auto column1 = std::min(column0 + 1, lastColumn);
				const auto shareX = column - static_cast< float >(column0);
				const auto top = read(column0, row0) + ((read(column1, row0) - read(column0, row0)) * shareX);
				const auto bottom = read(column0, row1) + ((read(column1, row1) - read(column0, row1)) * shareX);

				level[(((pointZ * points) + pointX) * ChannelCount) + channel] = static_cast< uint8_t >(std::clamp(std::round(top + ((bottom - top) * shareZ)), 0.0F, 255.0F));
			}
		}

		return true;
	}

	void
	HeightfieldMasks::buildPyramid () noexcept
	{
		if ( !this->isValid() )
		{
			return;
		}

		m_levels.resize(1);

		for ( auto cells = m_cellCount; cells > 1; cells /= 2 )
		{
			m_levels.emplace_back(halvedLevel(m_levels.back(), cells));
		}
	}

	HeightfieldMasks::Texel
	HeightfieldMasks::texel (uint32_t level, LatticePoint point) const noexcept
	{
		if ( level >= m_levels.size() )
		{
			return {};
		}

		/* Lattice index 0 is the centre of the surface, the first point of the level is at minus half of its cells. */
		const auto last = static_cast< int64_t >(m_cellCount >> level);
		const auto offset = last / 2;
		const auto pointX = static_cast< size_t >(std::clamp< int64_t >(point.x + offset, 0, last));
		const auto pointZ = static_cast< size_t >(std::clamp< int64_t >(point.z + offset, 0, last));
		const auto first = ((pointZ * (static_cast< size_t >(last) + 1)) + pointX) * ChannelCount;
		const auto & points = m_levels[level];

		return {points[first], points[first + 1], points[first + 2], points[first + 3]};
	}

	Math::Vector< 4, float >
	HeightfieldMasks::sample (float shareX, float shareZ) const noexcept
	{
		if ( !this->isValid() )
		{
			return {};
		}

		const auto last = static_cast< size_t >(m_cellCount);
		const auto points = last + 1;
		const auto positionX = latticePosition(shareX, m_cellCount);
		const auto positionZ = latticePosition(shareZ, m_cellCount);
		const auto pointX = std::min(static_cast< size_t >(positionX), last);
		const auto pointZ = std::min(static_cast< size_t >(positionZ), last);
		const auto nextX = std::min(pointX + 1, last);
		const auto nextZ = std::min(pointZ + 1, last);
		const auto betweenX = positionX - static_cast< float >(pointX);
		const auto betweenZ = positionZ - static_cast< float >(pointZ);
		const auto & level = m_levels.front();

		const auto channel = [&] (size_t index) {
			const auto read = [&level, points, index] (size_t atX, size_t atZ) {
				return static_cast< float >(level[(((atZ * points) + atX) * ChannelCount) + index]);
			};

			const auto firstRow = read(pointX, pointZ) + ((read(nextX, pointZ) - read(pointX, pointZ)) * betweenX);
			const auto secondRow = read(pointX, nextZ) + ((read(nextX, nextZ) - read(pointX, nextZ)) * betweenX);

			return (firstRow + ((secondRow - firstRow) * betweenZ)) / 255.0F;
		};

		return {channel(0), channel(1), channel(2), channel(3)};
	}

	size_t
	HeightfieldMasks::memoryOccupied () const noexcept
	{
		size_t bytes = 0;

		for ( const auto & level : m_levels )
		{
			bytes += level.size();
		}

		return bytes;
	}
}
