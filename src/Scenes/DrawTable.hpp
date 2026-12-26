/*
 * src/Scenes/DrawTable.hpp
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
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

/* Local inclusions for usages. */
#include "Constants.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Vector.hpp"
#include "Mutex.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/EntityDrawing.hpp"
#include "ThreadSafety.hpp"

/* Forward declarations. */
namespace EmEn::Graphics::RenderTarget
{
	class Abstract;
}

namespace EmEn::Scenes
{
	/**
	 * @brief What the entities of a scene draw, in rows: the render lists select there, and read no entity.
	 * @note The render lists of a frame (the view, the ray-traced range, each shadow cascade) used to visit every entity, copy
	 * its instances under the lock of its components and read each one, to leave nearly all of them. Here a small row per entity
	 * answers "is it for this list?", in blocks that one box test leaves at once. Only what is kept is read.
	 * @note The rows are of two kinds.
	 * SETTLED: a static entity whose three render state slots hold the same state and whose drawing does not change by itself. Its
	 * row is written once and stays from one frame to the next, among its neighbours in space.
	 * PUBLISHED: any other entity that draws, every node first. Its row belongs to ONE render state slot, written again at each
	 * publication like the rest of the slot. An entity that moves costs a row, never an announcement.
	 * @note Threads. The LOGIC thread writes the published rows of the slot it owns (beginPublication(), publish(),
	 * endPublication()), and the frame that latched a slot reads them there: the exchange of the slots is the only
	 * synchronisation. The settled rows belong to the RENDER thread: the logic thread announces them in a mailbox (settle(),
	 * forget()), which the render thread takes once per frame (applyChanges()).
	 * @note ⚠️ A slot that holds a published row for an entity hides its settled row (Publication::replacedEntities). The two halves never
	 * have to change at the same time: an announcement taken a frame early or late neither draws an entity twice nor loses it.
	 */
	class EMEN_API DrawTable final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"DrawTable"};

			/** @brief The entities tested together: one box for them all, first. */
			static constexpr size_t BlockSize{64};

			/**
			 * @brief What a settled entity draws: a copy, made by the logic thread, that no thread writes afterwards.
			 */
			struct SettledEntity final
			{
				Base::Math::CartesianFrame< float > worldCoordinates; /**< Its world frame, the one of the three slots. */
				AbstractEntity::PublishedRenderExtent extent; /**< Its culling extent, the one of the three slots. */
				std::shared_ptr< const EntityDrawing > drawing; /**< Its instances, nullptr when it draws nothing. */
				uint64_t creationNumber{0}; /**< AbstractEntity::creationNumber(). */
			};

			/**
			 * @brief An entity in the table: what its visibility is tested on.
			 */
			struct EntityRow final
			{
				Base::Math::Space3D::AACuboid< float > box; /**< The world box, invalid when the kind is Point. */
				Base::Math::Vector< 3, float > position; /**< The world position, what the distances are measured from. */
				uint32_t firstInstance{0}; /**< The index of its first selection (selections()). Settled rows only. */
				uint32_t instanceCount{0}; /**< 0 once a settled entity has left the table. */
				AbstractEntity::RenderExtentKind kind{AbstractEntity::RenderExtentKind::None}; /**< Never None. */
				bool isHidden{false}; /**< The slot of the frame holds a published row for this settled entity. */
			};

			/**
			 * @brief The state of a render target the programs of an instance are prepared for: another one, they are prepared again.
			 */
			struct TargetState final
			{
				const Graphics::RenderTarget::Abstract * renderTarget{nullptr}; /**< An identity, never dereferenced. */
				uint64_t renderPassIdentity{0};
				uint32_t materialFileGeneration{0};
				bool shadowMapsEnabled{false};

				[[nodiscard]]
				bool operator== (const TargetState & other) const noexcept = default;
			};

			/**
			 * @brief The instances found ready for one target. The others are shown to the target even where it would not draw them:
			 * their programs are generated before the camera reaches the distance they appear at.
			 */
			class PreparedInstances final
			{
				public:

					/**
					 * @brief Returns whether an instance was found ready.
					 * @param instanceIndex The index of its row.
					 * @return bool
					 */
					[[nodiscard]]
					bool
					contains (uint32_t instanceIndex) const noexcept
					{
						const auto word = static_cast< size_t >(instanceIndex / BitsPerWord);

						return word < m_words.size() && (m_words[word] & (uint64_t{1} << (instanceIndex % BitsPerWord))) != 0;
					}

					/**
					 * @brief Records an instance as ready.
					 * @param instanceIndex The index of its row.
					 */
					void insert (uint32_t instanceIndex) noexcept;

				private:

					friend class DrawTable;

					static constexpr uint32_t BitsPerWord{64};

					TargetState m_state{};
					std::vector< uint64_t > m_words;
					uint64_t m_lastFrame{0};
			};

			/**
			 * @brief The content of the table, for the console.
			 */
			struct Statistics final
			{
				size_t settledEntities{0};
				size_t settledInstances{0};
				size_t publishedEntities{0};
				size_t blocks{0};
				uint64_t sorts{0};
			};

			/** @brief Constructs an empty table. */
			DrawTable () noexcept = default;

			/** @brief Destructor. */
			~DrawTable () = default;

			DrawTable (const DrawTable & copy) noexcept = delete;
			DrawTable (DrawTable && copy) noexcept = delete;
			DrawTable & operator= (const DrawTable & copy) noexcept = delete;
			DrawTable & operator= (DrawTable && copy) noexcept = delete;

			/**
			 * @brief Hands over what an entity draws, from the publication in progress on.
			 * @note LOGIC thread, once every render state slot holds that state, in a publication that gives the entity no
			 * published row.
			 * @param settled What it draws. Without a drawing, the entity is only left out of the frames.
			 * @param isNew Whether this is the first time for this entity.
			 */
			void settle (std::unique_ptr< SettledEntity > settled, bool isNew) noexcept;

			/**
			 * @brief Announces that a settled entity left the scene.
			 * @note ANY thread, once the logic thread cannot reach the entity any more: no other announcement may follow.
			 * @param creationNumber Its creation number.
			 */
			void forget (uint64_t creationNumber) noexcept;

			/**
			 * @brief Starts to write the published rows of a slot.
			 * @note LOGIC thread.
			 */
			void beginPublication () noexcept;

			/**
			 * @brief Gives an entity its published row, if it draws something in that state.
			 * @note LOGIC thread, between beginPublication() and endPublication(), after the entity published itself into the slot
			 * (AbstractEntity::publishStateForRendering()).
			 * @param entity The entity.
			 * @param writeStateIndex The slot being written.
			 * @param maySettle Whether the entity is of those that settle: the frames of this slot leave its settled row, the one
			 * the table holds or the one it is about to.
			 */
			void publish (AbstractEntity & entity, uint32_t writeStateIndex, bool maySettle) noexcept;

			/**
			 * @brief Writes the published rows into the slot, in the creation order of their entities.
			 * @note LOGIC thread, before the slot is handed over (Scene::publishStateForRendering()).
			 * @param writeStateIndex The slot being written.
			 */
			void endPublication (uint32_t writeStateIndex) noexcept;

			/**
			 * @brief Destroys the settled records no frame reads any more: the render thread never destroys one.
			 * @note LOGIC thread, once per cycle.
			 */
			void releaseRetired () noexcept;

			/**
			 * @brief Empties the table and the mailbox at once.
			 * @warning No frame may be in progress, no logic cycle either: the end of the scene.
			 */
			void clear () noexcept;

			/**
			 * @brief Applies what was announced since the previous frame.
			 * @note RENDER thread, once per frame, after the frame latched its render state slot and before its first list.
			 * @param readStateIndex The slot the frame latched.
			 */
			void applyChanges (uint32_t readStateIndex) noexcept;

			/**
			 * @brief Visits the published entities of the blocks a volume may see, in their creation order.
			 * @note RENDER thread. The block test is conservative only: the caller still tests each entity.
			 * @tparam accept_t See forEachSettledEntity().
			 * @tparam visit_t (const EntityRow &, const Base::Math::CartesianFrame< float > &, const EntityDrawing &) -> void. Their
			 * addresses hold until the frame hands its slot back.
			 * @param readStateIndex The slot the frame latched.
			 * @param acceptsBox Whether the volume touches a box.
			 * @param visit Called for each entity of an accepted block.
			 */
			template< typename accept_t, typename visit_t >
			void
			forEachPublishedEntity (uint32_t readStateIndex, const accept_t & acceptsBox, const visit_t & visit) const noexcept
			{
				const auto & publication = this->publication(readStateIndex);

				DrawTable::forEachRow(publication.rows, publication.blocks, acceptsBox, [&] (size_t rowIndex) {
					visit(publication.rows[rowIndex], publication.worldCoordinates[rowIndex], *publication.drawings[rowIndex]);
				});
			}

			/**
			 * @brief Visits the settled entities of the blocks a volume may see.
			 * @note RENDER thread. The block test is conservative only: the caller still tests each entity.
			 * @note In no meaningful order: the caller sorts what it keeps.
			 * @tparam accept_t (const Base::Math::Space3D::AACuboid< float > &) -> bool. The box holds the boxes AND the positions
			 * of the entities of the block.
			 * @tparam visit_t (const EntityRow &, const SettledEntity &) -> void.
			 * @param acceptsBox Whether the volume touches a box.
			 * @param visit Called for each entity of an accepted block.
			 */
			template< typename accept_t, typename visit_t >
			void
			forEachSettledEntity (const accept_t & acceptsBox, const visit_t & visit) const noexcept
			{
				DrawTable::forEachRow(m_rows, m_blocks, acceptsBox, [&] (size_t rowIndex) {
					if ( const auto & row = m_rows[rowIndex]; row.instanceCount > 0 && !row.isHidden )
					{
						visit(row, *m_settledEntities[rowIndex]);
					}
				});
			}

			/**
			 * @brief Returns what the lists select the instances of a settled entity on.
			 * @note RENDER thread.
			 * @pre A range given by a row of this frame (forEachSettledEntity()).
			 * @param firstInstance The index of the first one.
			 * @param instanceCount How many.
			 * @return std::span< const InstanceSelection >
			 */
			[[nodiscard]]
			std::span< const InstanceSelection >
			selections (uint32_t firstInstance, size_t instanceCount) const noexcept
			{
				return std::span{m_selections}.subspan(firstInstance, instanceCount);
			}

			/**
			 * @brief Returns the instances known to be ready for a target, none when its state changed.
			 * @note RENDER thread. The reference is valid until the next call.
			 * @param state The target and its state.
			 * @return PreparedInstances &
			 */
			[[nodiscard]]
			PreparedInstances & preparedInstances (const TargetState & state) noexcept;

			/**
			 * @brief Returns the content of the table, as the last frame found it.
			 * @note ANY thread.
			 * @return Statistics
			 */
			[[nodiscard]]
			Statistics statistics () const noexcept;

		private:

			/** @brief The last thing announced about an entity: each announcement replaces the previous one whole. */
			struct Change final
			{
				std::unique_ptr< SettledEntity > settled; /**< What it draws, nullptr when it left the scene. */
				bool isUnknownToFrames{false}; /**< No frame was told about this entity yet. */
			};

			/** @brief BlockSize consecutive rows. */
			struct Block final
			{
				Base::Math::Space3D::AACuboid< float > box;
				uint32_t entityCount{0};
			};

			/** @brief The published rows of one render state slot. */
			struct Publication final
			{
				std::vector< EntityRow > rows; /**< In the creation order of the entities. */
				std::vector< Base::Math::CartesianFrame< float > > worldCoordinates; /**< One per row. */
				std::vector< std::shared_ptr< const EntityDrawing > > drawings; /**< One per row. */
				std::vector< Block > blocks;
				std::vector< uint64_t > replacedEntities; /**< The creation numbers of the entities whose settled row is not the state of this slot. */
			};

			/** @brief A row being published, before the rows are put in the creation order. */
			struct PublishedEntity final
			{
				EntityRow row;
				Base::Math::CartesianFrame< float > worldCoordinates;
				std::shared_ptr< const EntityDrawing > drawing;
			};

			/**
			 * @brief Returns the published rows of a slot.
			 * @param stateIndex The slot.
			 * @return const Publication &
			 */
			[[nodiscard]]
			const Publication &
			publication (uint32_t stateIndex) const noexcept
			{
				return *std::next(m_publications.cbegin(), static_cast< std::ptrdiff_t >(stateIndex % m_publications.size()));
			}

			/**
			 * @brief Visits the rows of the blocks a volume may see.
			 * @tparam accept_t See forEachSettledEntity().
			 * @tparam visit_t (size_t) -> void.
			 * @param rows The rows.
			 * @param blocks Their blocks.
			 * @param acceptsBox Whether the volume touches a box.
			 * @param visit Called with the index of each row of an accepted block.
			 */
			template< typename accept_t, typename visit_t >
			static
			void
			forEachRow (const std::vector< EntityRow > & rows, const std::vector< Block > & blocks, const accept_t & acceptsBox, const visit_t & visit) noexcept
			{
				for ( size_t blockIndex = 0; blockIndex < blocks.size(); ++blockIndex )
				{
					const auto & block = blocks[blockIndex];

					if ( block.entityCount == 0 || !acceptsBox(block.box) )
					{
						continue;
					}

					const auto end = std::min((blockIndex + 1) * BlockSize, rows.size());

					for ( auto rowIndex = blockIndex * BlockSize; rowIndex < end; ++rowIndex )
					{
						visit(rowIndex);
					}
				}
			}

			/**
			 * @brief Adds a row to the last block, or to a new one.
			 * @param blocks The blocks.
			 * @param row The row.
			 * @param rowIndex Its index.
			 */
			static void addToBlocks (std::vector< Block > & blocks, const EntityRow & row, size_t rowIndex) noexcept;

			/**
			 * @brief Puts an announcement in the mailbox.
			 * @note ANY thread.
			 * @param creationNumber The creation number of the entity.
			 * @param change The announcement. isUnknownToFrames stays set when the one it replaces had it.
			 */
			void announce (uint64_t creationNumber, Change change) noexcept;

			/**
			 * @brief Takes an entity out of the rows. Its block keeps its box, too large at worst.
			 * @param creationNumber Its creation number.
			 * @return std::unique_ptr< SettledEntity > What it drew, nullptr when it had no row.
			 */
			[[nodiscard]]
			std::unique_ptr< SettledEntity > removeRow (uint64_t creationNumber) noexcept;

			/**
			 * @brief Adds an entity after the last row.
			 * @param settled What it draws, with at least one instance.
			 */
			void appendRow (std::unique_ptr< SettledEntity > settled) noexcept;

			/** @brief Writes every row again, without holes, the neighbours in space side by side. */
			void sortRows () noexcept;

			/** @brief The frames after which a target nobody asked for is dropped. */
			static constexpr uint64_t UnusedTargetFrames{600};

			mutable Base::Mutex m_changesAccess;
			std::unordered_map< uint64_t, Change > m_changes EMEN_GUARDED_BY(m_changesAccess); ///< The mailbox, by creation number.
			std::vector< std::unique_ptr< SettledEntity > > m_retiredEntities EMEN_GUARDED_BY(m_changesAccess); ///< Out of every frame, to be destroyed by the logic thread.
			Statistics m_statistics EMEN_GUARDED_BY(m_changesAccess){};
			/** @brief By render state slot: each one belongs to the thread that holds the slot (Scene::publishStateForRendering(), Scene::beginRenderFrame()). */
			std::array< Publication, RenderStateSlotCount > m_publications;
			/* Logic thread only, from here. */
			std::vector< PublishedEntity > m_publishedEntities; ///< The publication in progress, in the order of the calls to publish().
			std::vector< uint64_t > m_replacedEntities; ///< Publication::replacedEntities of the publication in progress.
			std::vector< uint64_t > m_publishedSequence; ///< The creation numbers of the last publication, in the order of the calls.
			std::vector< uint32_t > m_publishedOrder; ///< The places in m_publishedSequence, in the creation order.
			/* Render thread only, from here. */
			std::unordered_map< uint64_t, Change > m_appliedChanges; ///< The mailbox being applied, kept for its buckets.
			std::vector< EntityRow > m_rows;
			std::vector< std::unique_ptr< SettledEntity > > m_settledEntities; ///< One per row, null once the entity has left. Their address never changes: the lists of a frame point into them.
			std::vector< InstanceSelection > m_selections; ///< Of every settled instance, side by side.
			std::vector< Block > m_blocks;
			std::unordered_map< uint64_t, uint32_t > m_rowIndices; ///< The row of each settled entity, by creation number.
			std::vector< uint32_t > m_hiddenRows; ///< The settled rows the slot of the frame replaces.
			std::vector< PreparedInstances > m_preparedInstances;
			size_t m_removedRows{0};
			size_t m_unsortedRows{0};
			uint64_t m_frame{0};
			uint64_t m_sorts{0};
	};

	/**
	 * @brief An entity a render list may draw. For one list of one frame.
	 */
	struct DrawCandidate final
	{
		uint64_t creationNumber{0}; /**< AbstractEntity::creationNumber(). */
		const EntityDrawing * drawing{nullptr}; /**< Its instances. */
		const Base::Math::CartesianFrame< float > * worldCoordinates{nullptr}; /**< For the frame. */
		const Base::Math::Space3D::AACuboid< float > * box{nullptr}; /**< Its world box, invalid when it has none. For the frame. */
		uint32_t firstInstance{0}; /**< The first selection of a settled entity (DrawTable::selections()). */
		float distance{0.0F}; /**< From the render target, a camera or a light. */
		float viewerDistance{0.0F}; /**< From the main view. */
		bool isSettled{false}; /**< Of the settled rows, not of the published ones. */
	};

	/**
	 * @brief What a render list may draw, by kind of row, each kind in the creation order. Filled again for each list.
	 */
	struct DrawCandidates final
	{
		std::vector< DrawCandidate > published;
		std::vector< DrawCandidate > settled;
	};
}
