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
#include <memory>
#include <vector>

/* Local inclusions for usages. */
#include "MaskStroke.hpp"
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
	 *
	 * The points of a level are held in TILES of TilePoints points a side. A tile nothing was written in does not
	 * exist: it reads as zeros and takes no memory (a sparse store: a terrain painted in a few places holds a few
	 * tiles). editableCopy() gives other masks which SHARE every tile of these; what is written in the copy replaces
	 * only the tiles it touches (copy on write), these masks keep reading their own. That is how a brush edits the
	 * masks of a terrain which other threads read: paint() and refreshPyramid() on a copy, then the copy given in place
	 * of the masks (Geometry::CDLODTerrainResource::paintMasks()).
	 * @note A value class without any GPU object. Written by ONE thread, then given as a pointer to const
	 * (CDLODTerrainResource::setMasks()): it is read from any thread from then on and never written again, and neither
	 * are the masks an editableCopy() was taken from. A change is another object.
	 * @note Unreal Engine 5 stores the painted weights of a landscape by component, loaded on demand; Unity holds one
	 * whole alpha map per four layers and edits a region of it in place (TerrainData.SetAlphamaps()).
	 */
	class EMEN_API HeightfieldMasks final
	{
		public:

			/** @brief The channels of a point. */
			static constexpr uint32_t ChannelCount{4};

			/** @brief The largest lattice: 16384 cells a side (1 GiB at its finest level, were every tile written). */
			static constexpr uint32_t MaxCellCount{16384};

			/** @brief The points of a tile along a side: 16 KiB a tile. */
			static constexpr uint32_t TilePoints{64};

			/** @brief The four values of a point. */
			using Texel = std::array< uint8_t, ChannelCount >;

			/** @brief A point of a level by its lattice index along X and Z, 0 at the centre of the surface. */
			struct LatticePoint final
			{
				int64_t x{0};
				int64_t z{0};
			};

			/** @brief What a stroke changed. */
			struct PaintResult final
			{
				MaskPointRect changed; ///< The points whose value changed lie inside; empty when nothing did.
				size_t pointCount{0}; ///< How many points changed.
			};

			/**
			 * @brief Constructs masks without any point.
			 */
			HeightfieldMasks () noexcept = default;

			/**
			 * @brief Deleted: masks are shared on purpose only, through editableCopy().
			 */
			HeightfieldMasks (const HeightfieldMasks & copy) = delete;

			/**
			 * @brief Move constructor.
			 * @param copy The masks moved from, left without any point.
			 */
			HeightfieldMasks (HeightfieldMasks && copy) noexcept;

			/**
			 * @brief Deleted: masks are shared on purpose only, through editableCopy().
			 */
			HeightfieldMasks & operator= (const HeightfieldMasks & copy) = delete;

			/**
			 * @brief Move assignment.
			 * @param copy The masks moved from, left without any point.
			 * @return HeightfieldMasks &
			 */
			HeightfieldMasks & operator= (HeightfieldMasks && copy) noexcept;

			/**
			 * @brief Destructs the masks: a tile shared with other masks lives on with them.
			 */
			~HeightfieldMasks () = default;

			/**
			 * @brief Sets the finest level, every value at 0 and no tile, and forgets the coarser ones.
			 * @param cellCount The cells along a side: a power of two, from 2 to MaxCellCount.
			 * @return bool False, with nothing changed, for another count.
			 */
			[[nodiscard]]
			bool initialize (uint32_t cellCount) noexcept;

			/**
			 * @brief Returns whether the finest level is set.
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
			void set (uint32_t pointX, uint32_t pointZ, uint32_t channel, uint8_t value) noexcept;

			/**
			 * @brief Returns one value of the finest level.
			 * @param pointX The point along X, from 0 to cellCount().
			 * @param pointZ The point along Z, from 0 to cellCount().
			 * @param channel The channel, from 0 to 3.
			 * @return uint8_t 0 outside of the lattice, for a channel which does not exist or before initialize().
			 */
			[[nodiscard]]
			uint8_t value (uint32_t pointX, uint32_t pointZ, uint32_t channel) const noexcept;

			/**
			 * @brief Writes a channel of the finest level from a channel of an image stretched over the whole surface,
			 * read between its pixels.
			 * @note The left column of the image lies on the minimum X of the surface and its top row on the minimum Z.
			 * An image of cellCount() + 1 pixels a side is copied point for point: what channelImage() gives is read
			 * back as it was.
			 * @param channel The channel written, from 0 to 3.
			 * @param image The image, of 8 bits per channel and of any size.
			 * @param source The channel of the image which is read.
			 * @return bool False, with nothing written, before initialize(), for a channel which does not exist, an
			 * image without pixels or one which does not have the channel asked.
			 */
			[[nodiscard]]
			bool setChannel (uint32_t channel, const Base::PixelFactory::Pixmap< uint8_t > & image, Base::PixelFactory::Channel source) noexcept;

			/**
			 * @brief Returns a channel of the finest level as a grey image of cellCount() + 1 pixels a side: its left
			 * column on the minimum X of the surface, its top row on the minimum Z. What setChannel() reads back.
			 * @param channel The channel, from 0 to 3.
			 * @return Base::PixelFactory::Pixmap< uint8_t > An image without pixels before initialize(), for a channel
			 * which does not exist or when the image cannot be allocated.
			 */
			[[nodiscard]]
			Base::PixelFactory::Pixmap< uint8_t > channelImage (uint32_t channel) const noexcept;

			/**
			 * @brief Builds every coarser level from the finest one, down to one cell.
			 * @note To call once every value is written, and before the masks are given to a surface.
			 */
			void buildPyramid () noexcept;

			/**
			 * @brief Returns other masks with the same content, which share every tile of these.
			 * @note What is then written in the copy replaces only the tiles it touches. These masks must never be
			 * written again: the copy reads their tiles. Called through a pointer to const, from any thread.
			 * @return HeightfieldMasks
			 */
			[[nodiscard]]
			HeightfieldMasks editableCopy () const noexcept;

			/**
			 * @brief Paints a dab or a stroke of a round brush in a channel of the finest level.
			 * @note The coarser levels are not updated: call refreshPyramid() with the rectangle answered.
			 * @param stroke The stroke, in points of the finest level counted from the corner of the surface at its
			 * minimum X and Z (a place between two points is a fraction).
			 * @return PaintResult Nothing changed before initialize(), for a mask which does not exist, a radius
			 * which is not above 0 or a number which is not finite.
			 */
			[[nodiscard]]
			PaintResult paint (const MaskStroke & stroke) noexcept;

			/**
			 * @brief Builds again the points of every coarser level which depend on a rectangle of the finest one.
			 * @note Nothing is done before buildPyramid() or for an empty rectangle.
			 * @param changed The rectangle of the finest level whose values changed (PaintResult::changed).
			 */
			void refreshPyramid (const MaskPointRect & changed) noexcept;

			/**
			 * @brief Returns the points of a level which depend on a rectangle of the finest one: what a clipmap must
			 * read again after refreshPyramid().
			 * @param changed The rectangle of the finest level.
			 * @param level The level, 0 being the finest.
			 * @return MaskPointRect Empty for an empty rectangle or a level which does not exist.
			 */
			[[nodiscard]]
			MaskPointRect levelRect (const MaskPointRect & changed, uint32_t level) const noexcept;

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
			 * @brief Returns how many tiles exist, every level together.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t tileCount () const noexcept;

			/**
			 * @brief Returns the bytes held by every level: its tiles, shared or not, and its table of tiles.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t memoryOccupied () const noexcept;

		private:

			/** @brief The points of a tile, four bytes each, row by row along Z. */
			using Tile = std::array< uint8_t, static_cast< size_t >(TilePoints) * TilePoints * ChannelCount >;

			/** @brief A level: its tiles, row by row along Z. */
			struct Level final
			{
				std::vector< std::shared_ptr< Tile > > tiles; ///< Null where nothing was written: zeros.
				std::vector< uint8_t > own; ///< 1 where the tile was created by these masks and is shared with none.
				uint32_t cells{0}; ///< The cells of the level along a side.
				uint32_t tilesPerSide{0};
			};

			/**
			 * @brief Returns a level without any tile.
			 * @param cells The cells of the level along a side.
			 * @return Level
			 */
			[[nodiscard]]
			static Level emptyLevel (uint32_t cells) noexcept;

			/**
			 * @brief Returns one value of a level, 0 where no tile exists.
			 * @param level The level. @pre Its tables are sized by emptyLevel().
			 * @param pointX The point along X. @pre Not above the cells of the level.
			 * @param pointZ The point along Z. @pre Not above the cells of the level.
			 * @param channel The channel. @pre Below ChannelCount.
			 * @return uint8_t
			 */
			[[nodiscard]]
			static uint8_t read (const Level & level, uint32_t pointX, uint32_t pointZ, uint32_t channel) noexcept;

			/**
			 * @brief Returns the tile of a level to write in: created when it does not exist, copied when it is
			 * shared with other masks.
			 * @param level The level.
			 * @param tileIndex The tile. @pre Below the count of tiles of the level.
			 * @return Tile & Owned by these masks alone.
			 */
			[[nodiscard]]
			static Tile & writableTile (Level & level, size_t tileIndex) noexcept;

			/**
			 * @brief Writes one value of a level, creating or copying its tile only when the value changes.
			 * @param level The level.
			 * @param pointX The point along X. @pre Not above the cells of the level.
			 * @param pointZ The point along Z. @pre Not above the cells of the level.
			 * @param channel The channel. @pre Below ChannelCount.
			 * @param value The value.
			 * @return bool Whether the value changed.
			 */
			static bool write (Level & level, uint32_t pointX, uint32_t pointZ, uint32_t channel, uint8_t value) noexcept;

			/**
			 * @brief Builds a tile of a level from the level above it: each point the 1-2-1 tent of the points around
			 * it along both axes, rounded to the nearest. The tile is left out when every value is 0.
			 * @param source The level above, of twice the cells.
			 * @param target The level built.
			 * @param tileX The tile along X. @pre Below the tiles of the target along a side.
			 * @param tileZ The tile along Z. @pre Below the tiles of the target along a side.
			 * @param window A working buffer, kept between the calls.
			 */
			static void halveTile (const Level & source, Level & target, uint32_t tileX, uint32_t tileZ, std::vector< uint8_t > & window) noexcept;

			/**
			 * @brief Returns a point of the level above a halved one, brought inside it: a point outside is its border
			 * point.
			 * @param source The level above.
			 * @param point The point, which may stand before the first one or after the last.
			 * @return uint32_t
			 */
			[[nodiscard]]
			static uint32_t pointAbove (const Level & source, int64_t point) noexcept;

			/**
			 * @brief Returns whether the level above holds no tile where a halved tile reads.
			 * @param source The level above.
			 * @param tileX The halved tile along X.
			 * @param tileZ The halved tile along Z.
			 * @return bool
			 */
			[[nodiscard]]
			static bool holdsNothingAbove (const Level & source, uint32_t tileX, uint32_t tileZ) noexcept;

			/**
			 * @brief Lays flat the points of the level above a halved tile reads: twice a tile a side, and one point
			 * around.
			 * @param source The level above.
			 * @param tileX The halved tile along X.
			 * @param tileZ The halved tile along Z.
			 * @param window The points, row by row along Z, four bytes each; resized.
			 */
			static void readWindow (const Level & source, uint32_t tileX, uint32_t tileZ, std::vector< uint8_t > & window) noexcept;

			/**
			 * @brief Takes away the tiles of a level which hold only zeros, among those a rectangle of points touches.
			 * @param level The level.
			 * @param changed The rectangle, in points of the level; empty does nothing.
			 */
			static void dropErasedTiles (Level & level, const MaskPointRect & changed) noexcept;

			/** @brief The levels, the finest first. */
			std::vector< Level > m_levels;
			uint32_t m_cellCount{0};
	};
}
