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
#include <span>
#include <utility>

/* Local inclusions. */
#include "Graphics/Geometry/MaskStroke.hpp"
#include "PixelFactory/Types.hpp"

namespace EmEn::Graphics::Geometry
{
	using namespace Base;

	namespace
	{
		/** @brief The bytes of a row of a tile. */
		constexpr size_t TileRowBytes{static_cast< size_t >(HeightfieldMasks::TilePoints) * HeightfieldMasks::ChannelCount};

		/** @brief The points of the working window of a halved tile along a side: twice a tile, and one point around. */
		constexpr size_t HalvingWindowPoints{(static_cast< size_t >(HeightfieldMasks::TilePoints) * 2) + 2};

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

		/** @brief Returns the byte of a point in its tile. */
		[[nodiscard]]
		constexpr
		size_t
		byteInTile (uint32_t pointX, uint32_t pointZ, uint32_t channel) noexcept
		{
			return (static_cast< size_t >(pointZ % HeightfieldMasks::TilePoints) * TileRowBytes) + (static_cast< size_t >(pointX % HeightfieldMasks::TilePoints) * HeightfieldMasks::ChannelCount) + channel;
		}

		/** @brief Returns a number brought between 0 and 1. @pre A finite number. */
		[[nodiscard]]
		float
		unit (float value) noexcept
		{
			return std::clamp(value, 0.0F, 1.0F);
		}

		/** @brief Returns the first point of the level above a halved tile reads, one before its own first one. */
		[[nodiscard]]
		constexpr
		int64_t
		windowStart (uint32_t tile) noexcept
		{
			return (static_cast< int64_t >(tile) * HeightfieldMasks::TilePoints * 2) - 1;
		}

		/** @brief The bytes of a point of the working window of a halved tile. */
		constexpr size_t HalvingPointBytes{HeightfieldMasks::ChannelCount};

		/** @brief The bytes of a row of the working window of a halved tile. */
		constexpr size_t HalvingRowBytes{HalvingWindowPoints * HalvingPointBytes};

		/**
		 * @brief Returns one value of a halved tile: the 1-2-1 tent, along both axes, of nine points of the window,
		 * rounded to the nearest.
		 * @param window The points of the level above, HalvingWindowPoints a side, four bytes each.
		 * @param first The byte of the first of the nine points, in the channel asked. @pre Two rows and two points
		 * before the end of the window.
		 */
		[[nodiscard]]
		uint8_t
		tentAt (std::span< const uint8_t > window, size_t first) noexcept
		{
			/* The weights of a row sum to 4. */
			const auto row = [window] (size_t start) noexcept {
				return static_cast< uint32_t >(window[start]) + (2U * window[start + HalvingPointBytes]) + window[start + (2 * HalvingPointBytes)];
			};

			/* The weights of the nine points sum to 16. */
			return static_cast< uint8_t >((row(first) + (2U * row(first + HalvingRowBytes)) + row(first + (2 * HalvingRowBytes)) + 8U) / 16U);
		}

		/** @brief Returns whether a stroke can be painted: finite numbers, a radius above 0. */
		[[nodiscard]]
		bool
		isPaintable (const MaskStroke & stroke) noexcept
		{
			/* NOTE: Written as what is accepted: a number which is not finite fails. */
			return
				std::isfinite(stroke.fromX) && std::isfinite(stroke.fromZ) && std::isfinite(stroke.toX) && std::isfinite(stroke.toZ) &&
				std::isfinite(stroke.radius) && std::isfinite(stroke.value) && std::isfinite(stroke.hardness) && std::isfinite(stroke.opacity) &&
				stroke.radius > 0.0F;
		}

		/** @brief Extends a rectangle of points to hold one more. */
		void
		extend (MaskPointRect & rect, uint32_t pointX, uint32_t pointZ) noexcept
		{
			if ( rect.isEmpty() )
			{
				rect = {.x0 = pointX, .z0 = pointZ, .x1 = pointX, .z1 = pointZ};

				return;
			}

			rect.x0 = std::min(rect.x0, pointX);
			rect.z0 = std::min(rect.z0, pointZ);
			rect.x1 = std::max(rect.x1, pointX);
			rect.z1 = std::max(rect.z1, pointZ);
		}

		/** @brief The shape of a stroke: how strongly it paints each place. */
		class Brush final
		{
			public:

				/**
				 * @brief Constructs the brush of a stroke.
				 * @param stroke The stroke. @pre isPaintable().
				 */
				explicit
				Brush (const MaskStroke & stroke) noexcept
					: m_fromX{stroke.fromX},
					m_fromZ{stroke.fromZ},
					m_alongX{stroke.toX - stroke.fromX},
					m_alongZ{stroke.toZ - stroke.fromZ},
					m_radius{stroke.radius},
					m_core{unit(stroke.hardness) * stroke.radius}
				{

				}

				/**
				 * @brief Returns how strongly the stroke paints a place: 1 inside its core, then a smooth step down to
				 * nothing at its radius.
				 */
				[[nodiscard]]
				float
				weightAt (float placeX, float placeZ) const noexcept
				{
					const auto distance = this->distanceTo(placeX, placeZ);

					if ( distance >= m_radius )
					{
						return 0.0F;
					}

					if ( distance <= m_core )
					{
						return 1.0F;
					}

					/* NOTE: Past the core the fringe is above 0: the distance is below the radius. */
					const auto step = (m_radius - distance) / (m_radius - m_core);

					return step * step * (3.0F - (2.0F * step));
				}

			private:

				/** @brief Returns the distance from a place to the line of the stroke. */
				[[nodiscard]]
				float
				distanceTo (float placeX, float placeZ) const noexcept
				{
					const auto offsetX = placeX - m_fromX;
					const auto offsetZ = placeZ - m_fromZ;
					const auto squaredLength = (m_alongX * m_alongX) + (m_alongZ * m_alongZ);
					/* A dab has no length: the distance to its only place. */
					const auto along = squaredLength > 0.0F ? std::clamp(((offsetX * m_alongX) + (offsetZ * m_alongZ)) / squaredLength, 0.0F, 1.0F) : 0.0F;
					const auto deltaX = offsetX - (m_alongX * along);
					const auto deltaZ = offsetZ - (m_alongZ * along);

					return std::sqrt((deltaX * deltaX) + (deltaZ * deltaZ));
				}

				float m_fromX;
				float m_fromZ;
				float m_alongX;
				float m_alongZ;
				float m_radius;
				float m_core;
		};
	}

	HeightfieldMasks::HeightfieldMasks (HeightfieldMasks && copy) noexcept
		: m_levels{std::exchange(copy.m_levels, {})},
		m_cellCount{std::exchange(copy.m_cellCount, 0U)}
	{

	}

	HeightfieldMasks &
	HeightfieldMasks::operator= (HeightfieldMasks && copy) noexcept
	{
		if ( this != &copy )
		{
			m_levels = std::exchange(copy.m_levels, {});
			m_cellCount = std::exchange(copy.m_cellCount, 0U);
		}

		return *this;
	}

	HeightfieldMasks::Level
	HeightfieldMasks::emptyLevel (uint32_t cells) noexcept
	{
		Level level;
		level.cells = cells;
		/* The points of a side are one more than its cells. */
		level.tilesPerSide = (cells / TilePoints) + 1;

		const auto tileCount = static_cast< size_t >(level.tilesPerSide) * level.tilesPerSide;

		level.tiles.resize(tileCount);
		level.own.resize(tileCount, uint8_t{0});

		return level;
	}

	uint8_t
	HeightfieldMasks::read (const Level & level, uint32_t pointX, uint32_t pointZ, uint32_t channel) noexcept
	{
		const auto & tile = level.tiles[(static_cast< size_t >(pointZ / TilePoints) * level.tilesPerSide) + (pointX / TilePoints)];

		return tile != nullptr ? std::span< const uint8_t >{*tile}[byteInTile(pointX, pointZ, channel)] : uint8_t{0};
	}

	HeightfieldMasks::Tile &
	HeightfieldMasks::writableTile (Level & level, size_t tileIndex) noexcept
	{
		auto & tile = level.tiles[tileIndex];

		if ( tile == nullptr )
		{
			/* Value-initialized: zeros. */
			tile = std::make_shared< Tile >();
			level.own[tileIndex] = 1;
		}
		else if ( level.own[tileIndex] == 0 )
		{
			/* Shared with the masks these were copied from, which keep reading theirs. */
			tile = std::make_shared< Tile >(*tile);
			level.own[tileIndex] = 1;
		}

		return *tile;
	}

	bool
	HeightfieldMasks::write (Level & level, uint32_t pointX, uint32_t pointZ, uint32_t channel, uint8_t value) noexcept
	{
		if ( read(level, pointX, pointZ, channel) == value )
		{
			return false;
		}

		std::span< uint8_t >{writableTile(level, (static_cast< size_t >(pointZ / TilePoints) * level.tilesPerSide) + (pointX / TilePoints))}[byteInTile(pointX, pointZ, channel)] = value;

		return true;
	}

	uint32_t
	HeightfieldMasks::pointAbove (const Level & source, int64_t point) noexcept
	{
		return static_cast< uint32_t >(std::clamp< int64_t >(point, 0, static_cast< int64_t >(source.cells)));
	}

	bool
	HeightfieldMasks::holdsNothingAbove (const Level & source, uint32_t tileX, uint32_t tileZ) noexcept
	{
		const auto windowLast = static_cast< int64_t >(HalvingWindowPoints) - 1;
		const auto firstTileX = pointAbove(source, windowStart(tileX)) / TilePoints;
		const auto lastTileX = pointAbove(source, windowStart(tileX) + windowLast) / TilePoints;
		const auto firstTileZ = pointAbove(source, windowStart(tileZ)) / TilePoints;
		const auto lastTileZ = pointAbove(source, windowStart(tileZ) + windowLast) / TilePoints;

		for ( auto sourceTileZ = firstTileZ; sourceTileZ <= lastTileZ; ++sourceTileZ )
		{
			const auto row = static_cast< size_t >(sourceTileZ) * source.tilesPerSide;

			for ( auto sourceTileX = firstTileX; sourceTileX <= lastTileX; ++sourceTileX )
			{
				if ( source.tiles[row + sourceTileX] != nullptr )
				{
					return false;
				}
			}
		}

		return true;
	}

	void
	HeightfieldMasks::readWindow (const Level & source, uint32_t tileX, uint32_t tileZ, std::vector< uint8_t > & window) noexcept
	{
		window.resize(HalvingWindowPoints * HalvingWindowPoints * ChannelCount);

		const std::span< uint8_t > values{window};

		for ( size_t row = 0; row < HalvingWindowPoints; ++row )
		{
			const auto pointZ = pointAbove(source, windowStart(tileZ) + static_cast< int64_t >(row));

			for ( size_t column = 0; column < HalvingWindowPoints; ++column )
			{
				const auto pointX = pointAbove(source, windowStart(tileX) + static_cast< int64_t >(column));
				const auto & tile = source.tiles[(static_cast< size_t >(pointZ / TilePoints) * source.tilesPerSide) + (pointX / TilePoints)];
				const auto point = values.subspan(((row * HalvingWindowPoints) + column) * ChannelCount, ChannelCount);

				if ( tile == nullptr )
				{
					std::ranges::fill(point, uint8_t{0});

					continue;
				}

				std::ranges::copy(std::span< const uint8_t >{*tile}.subspan(byteInTile(pointX, pointZ, 0), ChannelCount), point.begin());
			}
		}
	}

	void
	HeightfieldMasks::halveTile (const Level & source, Level & target, uint32_t tileX, uint32_t tileZ, std::vector< uint8_t > & window) noexcept
	{
		const auto tileIndex = (static_cast< size_t >(tileZ) * target.tilesPerSide) + tileX;

		/* 1. Nothing above: nothing here. */
		if ( holdsNothingAbove(source, tileX, tileZ) )
		{
			target.tiles[tileIndex].reset();
			target.own[tileIndex] = 0;

			return;
		}

		/* 2. The points of the level above this tile reads, laid flat. NOTE: A point outside of the level above is
		 * its border point: the missing neighbour of the tent. */
		readWindow(source, tileX, tileZ, window);

		/* 3. The tent. A point after the last one of the level stays at 0: nothing reads it. */
		auto built = std::make_shared< Tile >();
		const std::span< uint8_t > bytes{*built};
		const auto lastX = std::min(TilePoints - 1, target.cells - (tileX * TilePoints));
		const auto lastZ = std::min(TilePoints - 1, target.cells - (tileZ * TilePoints));
		bool written = false;

		for ( uint32_t pointZ = 0; pointZ <= lastZ; ++pointZ )
		{
			for ( uint32_t pointX = 0; pointX <= lastX; ++pointX )
			{
				for ( uint32_t channel = 0; channel < ChannelCount; ++channel )
				{
					const auto value = tentAt(window, (((static_cast< size_t >(pointZ) * 2 * HalvingWindowPoints) + (static_cast< size_t >(pointX) * 2)) * HalvingPointBytes) + channel);

					bytes[byteInTile(pointX, pointZ, channel)] = value;
					written = written || value != 0;
				}
			}
		}

		if ( written )
		{
			target.tiles[tileIndex] = std::move(built);
			target.own[tileIndex] = 1;
		}
		else
		{
			target.tiles[tileIndex].reset();
			target.own[tileIndex] = 0;
		}
	}

	bool
	HeightfieldMasks::initialize (uint32_t cellCount) noexcept
	{
		if ( cellCount < 2 || cellCount > MaxCellCount || !std::has_single_bit(cellCount) )
		{
			return false;
		}

		m_levels.clear();
		m_levels.emplace_back(emptyLevel(cellCount));
		m_cellCount = cellCount;

		return true;
	}

	void
	HeightfieldMasks::set (uint32_t pointX, uint32_t pointZ, uint32_t channel, uint8_t value) noexcept
	{
		if ( pointX > m_cellCount || pointZ > m_cellCount || channel >= ChannelCount || m_levels.empty() )
		{
			return;
		}

		static_cast< void >(write(m_levels.front(), pointX, pointZ, channel, value));
	}

	uint8_t
	HeightfieldMasks::value (uint32_t pointX, uint32_t pointZ, uint32_t channel) const noexcept
	{
		if ( pointX > m_cellCount || pointZ > m_cellCount || channel >= ChannelCount || m_levels.empty() )
		{
			return 0;
		}

		return read(m_levels.front(), pointX, pointZ, channel);
	}

	bool
	HeightfieldMasks::setChannel (uint32_t channel, const PixelFactory::Pixmap< uint8_t > & image, PixelFactory::Channel source) noexcept
	{
		const auto sourceIndex = static_cast< size_t >(source);

		if ( !this->isValid() || channel >= ChannelCount || image.width() == 0 || image.height() == 0 || sourceIndex >= image.colorCount< size_t >() )
		{
			return false;
		}

		const auto colorCount = image.colorCount< size_t >();
		const auto width = static_cast< size_t >(image.width());
		const auto lastColumn = width - 1;
		const auto lastRow = static_cast< size_t >(image.height()) - 1;
		const auto & pixels = image.data();
		auto & level = m_levels.front();

		const auto pixel = [&pixels, width, colorCount, sourceIndex] (size_t pixelX, size_t pixelY) {
			return static_cast< float >(pixels[(((pixelY * width) + pixelX) * colorCount) + sourceIndex]);
		};

		for ( uint32_t pointZ = 0; pointZ <= m_cellCount; ++pointZ )
		{
			const auto row = (static_cast< float >(pointZ) / static_cast< float >(m_cellCount)) * static_cast< float >(lastRow);
			const auto row0 = std::min(static_cast< size_t >(row), lastRow);
			const auto row1 = std::min(row0 + 1, lastRow);
			const auto shareZ = row - static_cast< float >(row0);

			for ( uint32_t pointX = 0; pointX <= m_cellCount; ++pointX )
			{
				const auto column = (static_cast< float >(pointX) / static_cast< float >(m_cellCount)) * static_cast< float >(lastColumn);
				const auto column0 = std::min(static_cast< size_t >(column), lastColumn);
				const auto column1 = std::min(column0 + 1, lastColumn);
				const auto shareX = column - static_cast< float >(column0);
				const auto top = pixel(column0, row0) + ((pixel(column1, row0) - pixel(column0, row0)) * shareX);
				const auto bottom = pixel(column0, row1) + ((pixel(column1, row1) - pixel(column0, row1)) * shareX);

				/* NOTE: A black part of the image creates no tile. */
				static_cast< void >(write(level, pointX, pointZ, channel, static_cast< uint8_t >(std::clamp(std::round(top + ((bottom - top) * shareZ)), 0.0F, 255.0F))));
			}
		}

		return true;
	}

	PixelFactory::Pixmap< uint8_t >
	HeightfieldMasks::channelImage (uint32_t channel) const noexcept
	{
		PixelFactory::Pixmap< uint8_t > image;

		if ( !this->isValid() || channel >= ChannelCount )
		{
			return image;
		}

		const auto points = static_cast< size_t >(m_cellCount) + 1;

		if ( !image.initialize(m_cellCount + 1, m_cellCount + 1, PixelFactory::ChannelMode::Grayscale) || image.data().size() != points * points )
		{
			return {};
		}

		auto & pixels = image.data();
		const auto & level = m_levels.front();

		for ( uint32_t pointZ = 0; pointZ <= m_cellCount; ++pointZ )
		{
			for ( uint32_t pointX = 0; pointX <= m_cellCount; ++pointX )
			{
				pixels[(static_cast< size_t >(pointZ) * points) + pointX] = read(level, pointX, pointZ, channel);
			}
		}

		return image;
	}

	void
	HeightfieldMasks::buildPyramid () noexcept
	{
		if ( !this->isValid() )
		{
			return;
		}

		m_levels.resize(1);

		std::vector< uint8_t > window;

		for ( auto cells = m_cellCount / 2; cells >= 1; cells /= 2 )
		{
			auto target = emptyLevel(cells);
			const auto & source = m_levels.back();

			for ( uint32_t tileZ = 0; tileZ < target.tilesPerSide; ++tileZ )
			{
				for ( uint32_t tileX = 0; tileX < target.tilesPerSide; ++tileX )
				{
					halveTile(source, target, tileX, tileZ, window);
				}
			}

			m_levels.emplace_back(std::move(target));
		}
	}

	HeightfieldMasks
	HeightfieldMasks::editableCopy () const noexcept
	{
		HeightfieldMasks copy;
		copy.m_cellCount = m_cellCount;
		copy.m_levels.reserve(m_levels.size());

		for ( const auto & level : m_levels )
		{
			auto & shared = copy.m_levels.emplace_back();
			shared.tiles = level.tiles;
			/* None of them is the copy's own: its first write in a tile copies it. */
			shared.own.assign(level.tiles.size(), uint8_t{0});
			shared.cells = level.cells;
			shared.tilesPerSide = level.tilesPerSide;
		}

		return copy;
	}

	void
	HeightfieldMasks::dropErasedTiles (Level & level, const MaskPointRect & changed) noexcept
	{
		if ( changed.isEmpty() )
		{
			return;
		}

		for ( auto tileZ = changed.z0 / TilePoints; tileZ <= changed.z1 / TilePoints; ++tileZ )
		{
			for ( auto tileX = changed.x0 / TilePoints; tileX <= changed.x1 / TilePoints; ++tileX )
			{
				const auto tileIndex = (static_cast< size_t >(tileZ) * level.tilesPerSide) + tileX;
				auto & tile = level.tiles[tileIndex];

				if ( tile != nullptr && std::ranges::all_of(*tile, [] (uint8_t value) { return value == 0; }) )
				{
					tile.reset();
					level.own[tileIndex] = 0;
				}
			}
		}
	}

	HeightfieldMasks::PaintResult
	HeightfieldMasks::paint (const MaskStroke & stroke) noexcept
	{
		PaintResult result;

		if ( !this->isValid() || stroke.mask >= ChannelCount || !isPaintable(stroke) )
		{
			return result;
		}

		const auto last = static_cast< float >(m_cellCount);
		const auto lowX = std::min(stroke.fromX, stroke.toX) - stroke.radius;
		const auto highX = std::max(stroke.fromX, stroke.toX) + stroke.radius;
		const auto lowZ = std::min(stroke.fromZ, stroke.toZ) - stroke.radius;
		const auto highZ = std::max(stroke.fromZ, stroke.toZ) + stroke.radius;

		/* The stroke does not reach the lattice. */
		if ( highX < 0.0F || highZ < 0.0F || lowX > last || lowZ > last )
		{
			return result;
		}

		const auto firstX = static_cast< uint32_t >(std::clamp(std::floor(lowX), 0.0F, last));
		const auto lastX = static_cast< uint32_t >(std::clamp(std::ceil(highX), 0.0F, last));
		const auto firstZ = static_cast< uint32_t >(std::clamp(std::floor(lowZ), 0.0F, last));
		const auto lastZ = static_cast< uint32_t >(std::clamp(std::ceil(highZ), 0.0F, last));
		const Brush brush{stroke};
		const auto target = unit(stroke.value) * 255.0F;
		const auto opacity = unit(stroke.opacity);
		auto & level = m_levels.front();

		for ( auto pointZ = firstZ; pointZ <= lastZ; ++pointZ )
		{
			for ( auto pointX = firstX; pointX <= lastX; ++pointX )
			{
				const auto weight = brush.weightAt(static_cast< float >(pointX), static_cast< float >(pointZ));

				if ( weight <= 0.0F )
				{
					continue;
				}

				const auto before = static_cast< float >(read(level, pointX, pointZ, stroke.mask));
				const auto after = static_cast< uint8_t >(std::clamp(std::round(before + ((target - before) * opacity * weight)), 0.0F, 255.0F));

				if ( write(level, pointX, pointZ, stroke.mask, after) )
				{
					extend(result.changed, pointX, pointZ);

					++result.pointCount;
				}
			}
		}

		/* A tile the stroke erased whole does not exist any more. */
		dropErasedTiles(level, result.changed);

		return result;
	}

	MaskPointRect
	HeightfieldMasks::levelRect (const MaskPointRect & changed, uint32_t level) const noexcept
	{
		if ( changed.isEmpty() || level >= m_levels.size() )
		{
			return {};
		}

		auto rect = changed;
		rect.x1 = std::min(rect.x1, m_cellCount);
		rect.z1 = std::min(rect.z1, m_cellCount);

		if ( rect.isEmpty() )
		{
			return {};
		}

		/* The point p of a level reads the points 2p - 1 to 2p + 1 of the level above. */
		for ( uint32_t current = 1; current <= level; ++current )
		{
			const auto levelLast = m_levels[current].cells;

			rect.x0 /= 2;
			rect.z0 /= 2;
			rect.x1 = std::min((rect.x1 + 1) / 2, levelLast);
			rect.z1 = std::min((rect.z1 + 1) / 2, levelLast);
		}

		return rect;
	}

	void
	HeightfieldMasks::refreshPyramid (const MaskPointRect & changed) noexcept
	{
		std::vector< uint8_t > window;

		for ( uint32_t level = 1; level < m_levels.size(); ++level )
		{
			const auto rect = this->levelRect(changed, level);

			if ( rect.isEmpty() )
			{
				return;
			}

			const auto & source = m_levels[level - 1];
			auto & target = m_levels[level];

			for ( auto tileZ = rect.z0 / TilePoints; tileZ <= rect.z1 / TilePoints; ++tileZ )
			{
				for ( auto tileX = rect.x0 / TilePoints; tileX <= rect.x1 / TilePoints; ++tileX )
				{
					halveTile(source, target, tileX, tileZ, window);
				}
			}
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
		const auto & points = m_levels[level];
		const auto last = static_cast< int64_t >(points.cells);
		const auto offset = last / 2;
		const auto pointX = static_cast< uint32_t >(std::clamp< int64_t >(point.x + offset, 0, last));
		const auto pointZ = static_cast< uint32_t >(std::clamp< int64_t >(point.z + offset, 0, last));
		const auto & tile = points.tiles[(static_cast< size_t >(pointZ / TilePoints) * points.tilesPerSide) + (pointX / TilePoints)];

		if ( tile == nullptr )
		{
			return {};
		}

		const auto bytes = std::span< const uint8_t >{*tile}.subspan(byteInTile(pointX, pointZ, 0), ChannelCount);

		return {bytes[0], bytes[1], bytes[2], bytes[3]};
	}

	Math::Vector< 4, float >
	HeightfieldMasks::sample (float shareX, float shareZ) const noexcept
	{
		if ( !this->isValid() )
		{
			return {};
		}

		const auto positionX = latticePosition(shareX, m_cellCount);
		const auto positionZ = latticePosition(shareZ, m_cellCount);
		const auto pointX = std::min(static_cast< uint32_t >(positionX), m_cellCount);
		const auto pointZ = std::min(static_cast< uint32_t >(positionZ), m_cellCount);
		const auto nextX = std::min(pointX + 1, m_cellCount);
		const auto nextZ = std::min(pointZ + 1, m_cellCount);
		const auto betweenX = positionX - static_cast< float >(pointX);
		const auto betweenZ = positionZ - static_cast< float >(pointZ);
		const auto & level = m_levels.front();

		const auto channel = [&] (uint32_t index) {
			const auto at = [&level, index] (uint32_t atX, uint32_t atZ) {
				return static_cast< float >(read(level, atX, atZ, index));
			};
			const auto firstRow = at(pointX, pointZ) + ((at(nextX, pointZ) - at(pointX, pointZ)) * betweenX);
			const auto secondRow = at(pointX, nextZ) + ((at(nextX, nextZ) - at(pointX, nextZ)) * betweenX);

			return (firstRow + ((secondRow - firstRow) * betweenZ)) / 255.0F;
		};

		return {channel(0), channel(1), channel(2), channel(3)};
	}

	size_t
	HeightfieldMasks::tileCount () const noexcept
	{
		size_t count = 0;

		for ( const auto & level : m_levels )
		{
			count += static_cast< size_t >(std::ranges::count_if(level.tiles, [] (const std::shared_ptr< Tile > & tile) { return tile != nullptr; }));
		}

		return count;
	}

	size_t
	HeightfieldMasks::memoryOccupied () const noexcept
	{
		size_t bytes = this->tileCount() * sizeof(Tile);

		for ( const auto & level : m_levels )
		{
			bytes += (level.tiles.size() * sizeof(std::shared_ptr< Tile >)) + level.own.size();
		}

		return bytes;
	}
}
