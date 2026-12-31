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
#include <optional>
#include <span>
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
	 * masks of a terrain which other threads read: paint() on a copy, then the copy given in place of the masks
	 * (Geometry::CDLODTerrainResource::paintMasks()).
	 *
	 * FINE LEVELS (owner, 2026-12-31: "Tuiles fines où l'on peint"). initialize() can ask for levels FINER than the one
	 * the values are written at, each of twice the cells of the next: the lattice of set(), value(), setChannel() and
	 * channelImage() is then the BASE level (a mask computed over the whole surface stays written there), and the
	 * brush paints the finest one. A tile of a fine level exists only where a stroke passed. Where it does not exist
	 * the level reads the coarser one between its points, up to the base level, whose missing tiles are zeros as
	 * before: a path painted at a quarter of the base spacing costs one tile per square of TilePoints points, the rest
	 * of the surface nothing. A stroke creates the fine tiles it touches from what was read there before it, paints
	 * them, then carries the mask it painted to every coarser level by the same 1-2-1 tent: the other masks, and what
	 * the stroke did not reach, keep their values at every level.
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

			/** @brief The most levels finer than the base one: the finest then has a sixteenth of its spacing. */
			static constexpr uint32_t MaxFineLevels{4};

			/** @brief The points of a tile along a side: 16 KiB a tile. */
			static constexpr uint32_t TilePoints{64};

			/** @brief The bytes of a tile: its points row by row along Z, four masks each. */
			static constexpr size_t TileBytes{static_cast< size_t >(TilePoints) * TilePoints * ChannelCount};

			/** @brief The tiles a row of the picture of the fine tiles holds (fineTilesImage()). */
			static constexpr uint32_t FineTilesPerRow{16};

			/** @brief The four values of a point. */
			using Texel = std::array< uint8_t, ChannelCount >;

			/** @brief A point of a level by its lattice index along X and Z, 0 at the centre of the surface. */
			struct LatticePoint final
			{
				int64_t x{0};
				int64_t z{0};
			};

			/** @brief A point of a level by its index along X and Z, 0 at the corner of the surface at its minimum X and Z. */
			struct PointIndex final
			{
				uint32_t x{0};
				uint32_t z{0};
			};

			/** @brief What a stroke changed. */
			struct PaintResult final
			{
				MaskPointRect changed; ///< The points of the finest level whose value changed lie inside; empty when nothing did.
				size_t pointCount{0}; ///< How many points of the finest level changed.
			};

			/** @brief A tile of a level: the level, 0 being the finest, then the tile along X and Z. */
			struct TileAddress final
			{
				uint32_t level{0};
				uint32_t tileX{0};
				uint32_t tileZ{0};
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
			 * @brief Sets the base level and the fine ones, every value at 0 and no tile, and forgets the coarser ones.
			 * @param cellCount The cells along a side of the BASE level, the one the values are written at: a power of
			 * two, from 2 to MaxCellCount.
			 * @param fineLevels The levels finer than the base one, from 0 to MaxFineLevels: the finest has
			 * cellCount << fineLevels cells, MaxCellCount at most.
			 * @return bool False, with nothing changed, for other counts.
			 */
			[[nodiscard]]
			bool initialize (uint32_t cellCount, uint32_t fineLevels = 0) noexcept;

			/**
			 * @brief Returns whether the base level is set.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isValid () const noexcept
			{
				return m_cellCount != 0;
			}

			/**
			 * @brief Returns the cells along a side of the BASE level; 0 before initialize().
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			cellCount () const noexcept
			{
				return m_cellCount;
			}

			/**
			 * @brief Returns the levels finer than the base one.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			fineLevels () const noexcept
			{
				return m_fineLevels;
			}

			/**
			 * @brief Returns the cells along a side of the FINEST level, the one a stroke is painted in; 0 before
			 * initialize().
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			finestCellCount () const noexcept
			{
				return m_cellCount << m_fineLevels;
			}

			/**
			 * @brief Returns the number of levels, the fine ones included: fineLevels() + 1 once initialized, every
			 * level down to one cell after buildPyramid().
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			levelCount () const noexcept
			{
				return static_cast< uint32_t >(m_levels.size());
			}

			/**
			 * @brief Writes one value of the base level.
			 * @note Nothing is written outside of the lattice, on a channel which does not exist or before initialize().
			 * The coarser levels are not updated: call buildPyramid() when every value is written. A fine tile a stroke
			 * left over the place keeps being what is read there: the values are written before anything is painted.
			 * @param pointX The point along X, from 0 to cellCount().
			 * @param pointZ The point along Z, from 0 to cellCount().
			 * @param channel The channel, from 0 to 3.
			 * @param value The value.
			 */
			void set (uint32_t pointX, uint32_t pointZ, uint32_t channel, uint8_t value) noexcept;

			/**
			 * @brief Returns one value of the base level.
			 * @param pointX The point along X, from 0 to cellCount().
			 * @param pointZ The point along Z, from 0 to cellCount().
			 * @param channel The channel, from 0 to 3.
			 * @return uint8_t 0 outside of the lattice, for a channel which does not exist or before initialize().
			 */
			[[nodiscard]]
			uint8_t value (uint32_t pointX, uint32_t pointZ, uint32_t channel) const noexcept;

			/**
			 * @brief Writes a channel of the base level from a channel of an image stretched over the whole surface,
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
			 * @brief Returns a channel of the base level as a grey image of cellCount() + 1 pixels a side: its left
			 * column on the minimum X of the surface, its top row on the minimum Z. What setChannel() reads back.
			 * @note What the strokes painted finer is in the fine tiles (fineTiles()), and here as its 1-2-1 tent.
			 * @param channel The channel, from 0 to 3.
			 * @return Base::PixelFactory::Pixmap< uint8_t > An image without pixels before initialize(), for a channel
			 * which does not exist or when the image cannot be allocated.
			 */
			[[nodiscard]]
			Base::PixelFactory::Pixmap< uint8_t > channelImage (uint32_t channel) const noexcept;

			/**
			 * @brief Builds every level coarser than the base one from it, down to one cell.
			 * @note To call once every value is written, and before the masks are given to a surface. The fine tiles
			 * are left as they are.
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
			 * @brief Paints a dab or a stroke of a round brush in a channel of the finest level, and carries it to
			 * every coarser level which exists.
			 * @note With fine levels, the tiles of the finest one the stroke touches are created first, from what was
			 * read there (the coarser level between its points); then the mask painted, and that one alone, is carried
			 * up to the base level by the 1-2-1 tent of the points which changed. From the base level up, the tiles
			 * which depend on what changed are built again whole, as buildPyramid() builds them.
			 * @param stroke The stroke, in points of the finest level counted from the corner of the surface at its
			 * minimum X and Z (a place between two points is a fraction).
			 * @return PaintResult Nothing changed before initialize(), for a mask which does not exist, a radius
			 * which is not above 0 or a number which is not finite.
			 */
			[[nodiscard]]
			PaintResult paint (const MaskStroke & stroke) noexcept;

			/**
			 * @brief Returns the points of a level which depend on a rectangle of the finest one: what a clipmap must
			 * read again after paint().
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
			 * exist answers 0. In a fine level, a point whose tile does not exist answers what the coarser level holds
			 * there, read between its points.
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
			 * @brief Returns the tiles of the fine levels which exist, the finest level first, then row by row along
			 * Z: what a stroke left, and what a save must keep beside the image of each channel (channelImage()).
			 * @return std::vector< TileAddress > Empty without fine levels, and before the first stroke.
			 */
			[[nodiscard]]
			std::vector< TileAddress > fineTiles () const noexcept;

			/**
			 * @brief Copies the points of a tile of a fine level which exists.
			 * @param address The tile.
			 * @param values Where its TileBytes bytes are written: row by row along Z, four masks a point.
			 * @return bool False, with nothing written, for a level which is not a fine one, a tile outside of the
			 * level or one which does not exist.
			 */
			[[nodiscard]]
			bool fineTile (const TileAddress & address, std::span< uint8_t, TileBytes > values) const noexcept;

			/**
			 * @brief Gives a tile of a fine level its points: what fineTile() answered, read back.
			 * @note The coarser levels are not updated: the base level is restored by setChannel() and
			 * buildPyramid(), and the fine tiles of every level are given back as they were saved.
			 * @param address The tile.
			 * @param values Its TileBytes bytes: row by row along Z, four masks a point.
			 * @return bool False, with nothing written, for a level which is not a fine one or a tile outside of the
			 * level.
			 */
			[[nodiscard]]
			bool setFineTile (const TileAddress & address, std::span< const uint8_t, TileBytes > values) noexcept;

			/**
			 * @brief Returns every tile of the fine levels as ONE grey picture, with their list: what an application
			 * saves beside the channel images of the base level (channelImage()) to read the masks back whole.
			 * @note A tile is a block of TilePoints x ChannelCount pixels by TilePoints: its points row by row along Z,
			 * the four masks of a point side by side. The blocks follow the list, FineTilesPerRow a row. Grey, and
			 * not four channels: no picture format then touches a mask through another (an alpha of 0).
			 * @param addresses Receives the tiles, in the order of the picture; emptied first.
			 * @return Base::PixelFactory::Pixmap< uint8_t > An image without pixels, the list empty, when no fine tile
			 * exists or when the picture cannot be allocated.
			 */
			[[nodiscard]]
			Base::PixelFactory::Pixmap< uint8_t > fineTilesImage (std::vector< TileAddress > & addresses) const noexcept;

			/**
			 * @brief Gives the fine levels the tiles of a picture: what fineTilesImage() answered, read back.
			 * @note As setFineTile(): the coarser levels are not updated. Nothing is written when a tile is refused.
			 * @param image The picture: one channel, or the first of several.
			 * @param addresses The tiles, in the order of the picture.
			 * @return bool False, with nothing written, when the picture does not have the size of that many tiles,
			 * or when a tile names a level which is not a fine one or lies outside of its level.
			 */
			[[nodiscard]]
			bool setFineTiles (const Base::PixelFactory::Pixmap< uint8_t > & image, std::span< const TileAddress > addresses) noexcept;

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
			using Tile = std::array< uint8_t, TileBytes >;

			/** @brief A level: its tiles, row by row along Z. */
			struct Level final
			{
				std::vector< std::shared_ptr< Tile > > tiles; ///< Null where nothing was written: zeros, or in a fine level what the coarser one holds.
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
			 * @param level The level. @pre The base level or a coarser one: a missing tile of a fine level is not zeros.
			 * @param changed The rectangle, in points of the level; empty does nothing.
			 */
			static void dropErasedTiles (Level & level, const MaskPointRect & changed) noexcept;

			/**
			 * @brief Returns one value of the 1-2-1 tent of a level at a point of the coarser one, rounded to the
			 * nearest: what halveTile() builds, for one point.
			 * @param source The level read, of twice the cells; a point outside of it is its border point.
			 * @param point The point of the coarser level. @pre Neither index above half of the cells of the source.
			 * @param channel The channel. @pre Below ChannelCount.
			 * @return uint8_t
			 */
			[[nodiscard]]
			static uint8_t tentOf (const Level & source, PointIndex point, uint32_t channel) noexcept;

			/**
			 * @brief Returns the four values a level holds at a point.
			 * @param level The level. @pre Below the count of levels.
			 * @param point The point. @pre Neither index above the cells of the level.
			 * @return std::optional< Texel > The values of its tile; where the tile does not exist, zeros for the base
			 * level and the coarser ones, nothing for a fine level.
			 */
			[[nodiscard]]
			std::optional< Texel > stored (uint32_t level, PointIndex point) const noexcept;

			/**
			 * @brief Returns the four values of a point of a level as they are read: the tile's when it exists, else
			 * what the coarser level reads there between its points, rounded to the nearest at each level, up to the
			 * base level and its zeros.
			 * @param level The level. @pre Below the count of levels.
			 * @param point The point. @pre Neither index above the cells of the level.
			 * @return Texel
			 */
			[[nodiscard]]
			Texel resolved (uint32_t level, PointIndex point) const noexcept;

			/**
			 * @brief Creates a tile of a fine level which does not exist, from what is read at its points.
			 * @note Nothing is done for the base level, a coarser one, or a tile which exists.
			 * @param level The level. @pre Below the count of levels.
			 * @param tileX The tile along X. @pre Below the tiles of the level along a side.
			 * @param tileZ The tile along Z. @pre Below the tiles of the level along a side.
			 */
			void ensureTile (uint32_t level, uint32_t tileX, uint32_t tileZ) noexcept;

			/**
			 * @brief Creates the tiles of a fine level which hold a point and the points two steps around it: every
			 * point the tent of the coarser level reads together with this one.
			 * @param level The level. @pre Below the count of levels.
			 * @param point The point. @pre Neither index above the cells of the level.
			 */
			void ensureAround (uint32_t level, PointIndex point) noexcept;

			/**
			 * @brief Builds again the tiles of every level coarser than the base one which depend on a rectangle of it.
			 * @note Nothing is done before buildPyramid() or for an empty rectangle.
			 * @param changed The rectangle of the base level whose values changed.
			 */
			void rebuildAbove (const MaskPointRect & changed) noexcept;

			/** @brief The levels, the finest first: the fine ones, the base one, then the coarser ones. */
			std::vector< Level > m_levels;
			uint32_t m_cellCount{0}; ///< The cells of the base level.
			uint32_t m_fineLevels{0};
	};
}
