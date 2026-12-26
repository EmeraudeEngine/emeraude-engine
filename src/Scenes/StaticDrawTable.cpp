/*
 * src/Scenes/StaticDrawTable.cpp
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

#include "StaticDrawTable.hpp"

/* STL inclusions. */
#include <algorithm>
#include <iterator>
#include <numeric>
#include <ranges>
#include <utility>

/* Local inclusions. */
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "Scenes/StaticEntity.hpp"

namespace EmEn::Scenes
{
	using namespace Base;
	using namespace Base::Math;

	namespace
	{
		/** @brief The cells of the sorting grid, along each axis. */
		constexpr uint32_t SortingCells{1024};

		/**
		 * @brief Spreads the 10 low bits of a number, two zeros between them.
		 * @param value The number.
		 * @return uint32_t
		 */
		[[nodiscard]]
		constexpr
		uint32_t
		spreadBits (uint32_t value) noexcept
		{
			value &= SortingCells - 1U;
			value = (value | (value << 16U)) & 0x030000FFU;
			value = (value | (value << 8U)) & 0x0300F00FU;
			value = (value | (value << 4U)) & 0x030C30C3U;
			value = (value | (value << 2U)) & 0x09249249U;

			return value;
		}

		static_assert(spreadBits(0b11U) == 0b1001U && spreadBits(SortingCells - 1U) == 0x09249249U);

		/**
		 * @brief Returns the cell of a coordinate on the sorting grid.
		 * @param value The coordinate. Anything not finite goes to the first cell.
		 * @param minimum The start of the grid.
		 * @param extent The length of the grid.
		 * @return uint32_t
		 */
		[[nodiscard]]
		uint32_t
		sortingCell (float value, float minimum, float extent) noexcept
		{
			const auto ratio = (value - minimum) / extent;

			/* NOTE: A NaN fails the comparison, and so does a grid without any length. */
			return ratio > 0.0F ? static_cast< uint32_t >(std::min(ratio, 1.0F) * static_cast< float >(SortingCells - 1U)) : 0U;
		}
	}

	StaticDrawTable::~StaticDrawTable () = default;

	StaticDrawTable::InstanceRow
	StaticDrawTable::InstanceRow::of (const Graphics::RenderableInstance::Abstract & instance) noexcept
	{
		const auto isBakeOnly = instance.isBakeOnly();

		return {
			.drawNearDistance = instance.drawNearDistance(),
			.drawFarDistance = instance.drawFarDistance(),
			.shadowCastingDistance = instance.shadowCastingDistance(),
			.castsShadows = !isBakeOnly && !instance.isShadowCastingDisabled(),
			.isRayTraced = !isBakeOnly && !instance.isRayTracingDisabled()
		};
	}

	void
	StaticDrawTable::PreparedInstances::insert (uint32_t instanceIndex) noexcept
	{
		const auto word = static_cast< size_t >(instanceIndex / BitsPerWord);

		if ( word >= m_words.size() )
		{
			m_words.resize(word + 1, 0);
		}

		m_words[word] |= uint64_t{1} << (instanceIndex % BitsPerWord);
	}

	void
	StaticDrawTable::follow (std::weak_ptr< const StaticEntity > entity, uint64_t creationNumber, bool isNew) noexcept
	{
		this->announce(creationNumber, {.followed = std::move(entity), .settled = nullptr, .forgotten = nullptr, .isUnknownToFrames = isNew});
	}

	void
	StaticDrawTable::settle (std::unique_ptr< SettledEntity > settled) noexcept
	{
		if ( settled == nullptr )
		{
			return;
		}

		const auto creationNumber = settled->creationNumber;

		this->announce(creationNumber, {.followed = {}, .settled = std::move(settled), .forgotten = nullptr, .isUnknownToFrames = false});
	}

	void
	StaticDrawTable::forget (std::shared_ptr< const StaticEntity > entity) noexcept
	{
		if ( entity == nullptr )
		{
			return;
		}

		const auto creationNumber = entity->creationNumber();

		this->announce(creationNumber, {.followed = {}, .settled = nullptr, .forgotten = std::move(entity), .isUnknownToFrames = false});
	}

	void
	StaticDrawTable::announce (uint64_t creationNumber, Change change) noexcept
	{
		const MutexLock lock{m_changesAccess};

		const auto pendingIt = m_changes.try_emplace(creationNumber).first;
		auto & pending = pendingIt->second;

		/* Created and removed between two frames: nobody was told. Without it, a scene that lives without being drawn would
		 * pile up its removals. */
		if ( pending.isUnknownToFrames && change.forgotten != nullptr )
		{
			change.settled = std::move(pending.settled);

			m_changes.erase(pendingIt);

			return;
		}

		change.isUnknownToFrames = change.isUnknownToFrames || pending.isUnknownToFrames;

		/* ⚠️ Swapped, here as above: what the announcement replaces goes with the parameter, destroyed once the lock is released. It
		 * may hold the last reference of an instance. */
		std::swap(pending, change);
	}

	void
	StaticDrawTable::releaseForgotten () noexcept
	{
		/* NOTE: Destroyed after the lock. */
		std::vector< std::shared_ptr< const StaticEntity > > released;

		const MutexLock lock{m_changesAccess};

		released.swap(m_forgottenEntities);
	}

	void
	StaticDrawTable::clear () noexcept
	{
		this->releaseForgotten();

		{
			const MutexLock lock{m_changesAccess};

			m_changes.swap(m_appliedChanges);
			m_statistics = {};
		}

		m_appliedChanges.clear();
		m_liveEntities.clear();
		m_frameLiveEntities.clear();
		m_rows.clear();
		m_settledEntities.clear();
		m_instanceRows.clear();
		m_blocks.clear();
		m_rowIndices.clear();
		m_preparedInstances.clear();
		m_removedRows = 0;
		m_unsortedRows = 0;
	}

	void
	StaticDrawTable::applyChanges () noexcept
	{
		++m_frame;

		m_frameLiveEntities.clear();

		{
			const MutexLock lock{m_changesAccess};

			m_changes.swap(m_appliedChanges);
		}

		std::vector< std::shared_ptr< const StaticEntity > > forgottenEntities;

		for ( auto & [creationNumber, change] : m_appliedChanges )
		{
			this->removeRow(creationNumber);

			if ( change.forgotten != nullptr )
			{
				m_liveEntities.erase(creationNumber);

				forgottenEntities.emplace_back(std::move(change.forgotten));
			}
			else if ( change.settled != nullptr )
			{
				m_liveEntities.erase(creationNumber);

				if ( !change.settled->instances.empty() )
				{
					this->appendRow(std::move(change.settled));
				}
			}
			else
			{
				m_liveEntities.insert_or_assign(creationNumber, std::move(change.followed));
			}
		}

		const auto changed = !m_appliedChanges.empty();

		m_appliedChanges.clear();

		/* A few entities that come and go wait at the end of the table, or leave a hole. Past an eighth of it, or four
		 * blocks for a small one, the blocks have lost their meaning. */
		if ( m_removedRows + m_unsortedRows > std::max(BlockSize * 4, m_rows.size() / 8) )
		{
			this->sortRows();
		}

		for ( const auto & entity : m_liveEntities | std::views::values )
		{
			if ( auto held = entity.lock(); held != nullptr )
			{
				m_frameLiveEntities.emplace_back(std::move(held));
			}
		}

		if ( changed )
		{
			const MutexLock lock{m_changesAccess};

			/* NOTE: No frame holds them any more: they left the list this frame has just taken, and the previous one let go
			 * of its own first. */
			std::ranges::move(forgottenEntities, std::back_inserter(m_forgottenEntities));

			m_statistics = {
				.settledEntities = m_rowIndices.size(),
				.settledInstances = std::accumulate(m_rows.cbegin(), m_rows.cend(), size_t{0}, [] (size_t sum, const EntityRow & row) {
					return sum + row.instanceCount;
				}),
				.liveEntities = m_liveEntities.size(),
				.blocks = m_blocks.size(),
				.sorts = m_sorts
			};
		}
	}

	void
	StaticDrawTable::removeRow (uint64_t creationNumber) noexcept
	{
		const auto rowIndexIt = m_rowIndices.find(creationNumber);

		if ( rowIndexIt == m_rowIndices.end() )
		{
			return;
		}

		const auto rowIndex = rowIndexIt->second;

		m_rows[rowIndex].instanceCount = 0;
		m_settledEntities[rowIndex].reset();
		--m_blocks[rowIndex / BlockSize].entityCount;
		m_rowIndices.erase(rowIndexIt);

		++m_removedRows;
	}

	void
	StaticDrawTable::appendRow (std::unique_ptr< SettledEntity > settled) noexcept
	{
		const auto rowIndex = m_rows.size();
		const auto & position = settled->worldCoordinates.position();

		m_rows.push_back({
			.box = settled->extent.box,
			.position = position,
			.firstInstance = static_cast< uint32_t >(m_instanceRows.size()),
			.instanceCount = static_cast< uint32_t >(settled->instances.size()),
			.kind = settled->extent.kind
		});

		m_instanceRows.insert(m_instanceRows.end(), settled->instanceRows.cbegin(), settled->instanceRows.cend());

		if ( rowIndex / BlockSize >= m_blocks.size() )
		{
			auto & block = m_blocks.emplace_back();

			block.box.reset();
		}

		auto & block = m_blocks.back();

		/* The position too: the distances are measured from it, and it can lie outside of the box.
		 * ⚠️ Corner by corner: merging a whole box skips a flat one, and starts again from a box that is still flat. */
		block.box.merge(position);

		if ( settled->extent.kind != AbstractEntity::RenderExtentKind::Point )
		{
			block.box.merge(settled->extent.box.minimum());
			block.box.merge(settled->extent.box.maximum());
		}

		++block.entityCount;

		m_rowIndices.insert_or_assign(settled->creationNumber, static_cast< uint32_t >(rowIndex));
		m_settledEntities.push_back(std::move(settled));

		++m_unsortedRows;
	}

	void
	StaticDrawTable::sortRows () noexcept
	{
		/** @brief An entity and its place along the curve that visits the cells of the grid neighbour after neighbour. */
		struct Place final
		{
			uint32_t code{0};
			uint32_t firstInstance{0};
			uint64_t creationNumber{0};
			std::unique_ptr< SettledEntity > settled;
		};

		Space3D::AACuboid< float > bounds;

		bounds.reset();

		for ( const auto & settled : m_settledEntities )
		{
			if ( settled != nullptr )
			{
				bounds.merge(settled->worldCoordinates.position());
			}
		}

		const auto & minimum = bounds.minimum();
		const auto extent = bounds.maximum() - minimum;

		std::vector< Place > places;

		places.reserve(m_rowIndices.size());

		for ( size_t rowIndex = 0; rowIndex < m_settledEntities.size(); ++rowIndex )
		{
			auto & settled = m_settledEntities[rowIndex];

			if ( settled == nullptr )
			{
				continue;
			}

			const auto & position = settled->worldCoordinates.position();
			const auto code =
				spreadBits(sortingCell(position[X], minimum[X], extent[X])) |
				(spreadBits(sortingCell(position[Y], minimum[Y], extent[Y])) << 1U) |
				(spreadBits(sortingCell(position[Z], minimum[Z], extent[Z])) << 2U);
			const auto creationNumber = settled->creationNumber;

			places.push_back({.code = code, .firstInstance = m_rows[rowIndex].firstInstance, .creationNumber = creationNumber, .settled = std::move(settled)});
		}

		std::ranges::sort(places, [] (const Place & left, const Place & right) {
			return left.code != right.code ? left.code < right.code : left.creationNumber < right.creationNumber;
		});

		m_rows.clear();
		m_settledEntities.clear();
		m_instanceRows.clear();
		m_blocks.clear();
		m_rowIndices.clear();

		/* What the targets know follows the rows to their new places: shown again, every instance of a large scene would be
		 * checked in the same frame. */
		const auto preparedBefore = std::exchange(m_preparedInstances, {});

		for ( const auto & prepared : preparedBefore )
		{
			auto & moved = m_preparedInstances.emplace_back();

			moved.m_state = prepared.m_state;
			moved.m_lastFrame = prepared.m_lastFrame;
		}

		for ( auto & place : places )
		{
			const auto firstInstance = static_cast< uint32_t >(m_instanceRows.size());

			this->appendRow(std::move(place.settled));

			for ( uint32_t index = 0; index < m_rows.back().instanceCount; ++index )
			{
				for ( size_t target = 0; target < preparedBefore.size(); ++target )
				{
					if ( preparedBefore[target].contains(place.firstInstance + index) )
					{
						m_preparedInstances[target].insert(firstInstance + index);
					}
				}
			}
		}

		m_removedRows = 0;
		m_unsortedRows = 0;

		++m_sorts;
	}

	StaticDrawTable::PreparedInstances &
	StaticDrawTable::preparedInstances (const TargetState & state) noexcept
	{
		std::erase_if(m_preparedInstances, [this] (const PreparedInstances & prepared) {
			return m_frame - prepared.m_lastFrame > UnusedTargetFrames;
		});

		auto preparedIt = std::ranges::find_if(m_preparedInstances, [&state] (const PreparedInstances & prepared) {
			return prepared.m_state.renderTarget == state.renderTarget;
		});

		if ( preparedIt == m_preparedInstances.end() )
		{
			preparedIt = m_preparedInstances.emplace(m_preparedInstances.end());
			preparedIt->m_state = state;
		}
		else if ( preparedIt->m_state != state )
		{
			preparedIt->m_words.clear();
			preparedIt->m_state = state;
		}

		preparedIt->m_lastFrame = m_frame;

		return *preparedIt;
	}

	StaticDrawTable::Statistics
	StaticDrawTable::statistics () const noexcept
	{
		const MutexLock lock{m_changesAccess};

		return m_statistics;
	}
}
