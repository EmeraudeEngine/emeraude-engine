/*
 * src/Scenes/StaticDrawTable.hpp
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
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

/* Local inclusions for usages. */
#include "Math/CartesianFrame.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Vector.hpp"
#include "Mutex.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "ThreadSafety.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics
	{
		namespace RenderableInstance
		{
			class Abstract;
		}

		namespace RenderTarget
		{
			class Abstract;
		}
	}

	namespace Scenes
	{
		class StaticEntity;
	}
}

namespace EmEn::Scenes
{
	/**
	 * @brief What the static entities of a scene draw, kept from one frame to the next.
	 * @note The render lists of a frame (the view, the ray-traced range, each shadow cascade) used to visit every static
	 * entity, copy its instances and read each one, to leave nearly all of them. Here a small row per entity and per
	 * instance answers "is it for this list?" without touching the entity, in blocks of neighbours that one box test leaves
	 * at once. Only what is kept is read.
	 * @note An entity is in one of two states. SETTLED: its three render state slots hold the same state and nothing it draws
	 * changes by itself; the table holds a copy of what it draws, the entity is not read any more. LIVE: anything else; the
	 * frame reads the entity itself, in the slot it latched, as it always did.
	 * @note Threads. The LOGIC thread announces each change of state while it publishes (follow(), settle()), any thread
	 * announces a removal (forget()): these only fill a mailbox. The RENDER thread takes the mailbox once per frame, after it
	 * latched its slot (applyChanges()), and is the only one to read or write everything else. ⚠️ The announcement precedes
	 * the publication of the slot that needs it, so a frame never latches a state the table is not told about. Applied
	 * earlier than needed, it is harmless: the slot of the frame still holds the previous state.
	 */
	class EMEN_API StaticDrawTable final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"StaticDrawTable"};

			/** @brief The entities tested together: one box for them all, first. */
			static constexpr size_t BlockSize{64};

			/**
			 * @brief One instance of a settled entity, and what a list selects it on.
			 */
			struct InstanceRow final
			{
				float drawNearDistance{0.0F}; /**< RenderableInstance::Abstract::drawNearDistance(). */
				float drawFarDistance{0.0F}; /**< RenderableInstance::Abstract::drawFarDistance(), 0 for no limit. */
				float shadowCastingDistance{0.0F}; /**< RenderableInstance::Abstract::shadowCastingDistance(), 0 for no limit. */
				bool castsShadows{true}; /**< Neither shadow casting disabled nor bake-only. */
				bool isRayTraced{true}; /**< Neither ray tracing disabled nor bake-only. */

				/**
				 * @brief Reads what an instance is selected on, as it is now.
				 * @param instance The instance.
				 * @return InstanceRow
				 */
				[[nodiscard]]
				static InstanceRow of (const Graphics::RenderableInstance::Abstract & instance) noexcept;

				/** @copydoc EmEn::Graphics::RenderableInstance::Abstract::isOutsideDrawDistanceRange() */
				[[nodiscard]]
				bool
				isOutsideDrawDistanceRange (float distance) const noexcept
				{
					return distance < drawNearDistance || this->isBeyondDrawDistance(distance);
				}

				/** @copydoc EmEn::Graphics::RenderableInstance::Abstract::isBeyondDrawDistance() */
				[[nodiscard]]
				bool
				isBeyondDrawDistance (float distance) const noexcept
				{
					return drawFarDistance > 0.0F && distance > drawFarDistance;
				}

				/**
				 * @brief Returns whether the instance is too far from the viewer to cast a shadow.
				 * @param viewerDistance The distance from the viewer.
				 * @return bool
				 */
				[[nodiscard]]
				bool
				isBeyondShadowCastingDistance (float viewerDistance) const noexcept
				{
					return shadowCastingDistance > 0.0F && viewerDistance > shadowCastingDistance;
				}
			};

			/**
			 * @brief What a settled entity draws: a copy, made by the logic thread, that no thread writes afterwards.
			 */
			struct SettledEntity final
			{
				Base::Math::CartesianFrame< float > worldCoordinates; /**< Its world frame, the one of the three slots. */
				AbstractEntity::PublishedRenderExtent extent; /**< Its culling extent, the one of the three slots. */
				std::vector< std::shared_ptr< Graphics::RenderableInstance::Abstract > > instances; /**< In the order of its components. */
				std::vector< InstanceRow > instanceRows; /**< One per instance. */
				uint64_t creationNumber{0}; /**< AbstractEntity::creationNumber(). */
			};

			/**
			 * @brief A settled entity in the table: what its visibility is tested on.
			 */
			struct EntityRow final
			{
				Base::Math::Space3D::AACuboid< float > box; /**< The world box, meaningless when the kind is Point. */
				Base::Math::Vector< 3, float > position; /**< The world position, what the distances are measured from. */
				uint32_t firstInstance{0}; /**< The index of its first instance row. */
				uint32_t instanceCount{0}; /**< 0 once the entity has left the table. */
				AbstractEntity::RenderExtentKind kind{AbstractEntity::RenderExtentKind::None}; /**< RenderBox or Point. */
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

					friend class StaticDrawTable;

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
				size_t liveEntities{0};
				size_t blocks{0};
				uint64_t sorts{0};
			};

			/** @brief Constructs an empty table. */
			StaticDrawTable () noexcept = default;

			/**
			 * @brief Destructor.
			 * @note Out of line: the instances are an incomplete type here.
			 */
			~StaticDrawTable ();

			StaticDrawTable (const StaticDrawTable & copy) noexcept = delete;
			StaticDrawTable (StaticDrawTable && copy) noexcept = delete;
			StaticDrawTable & operator= (const StaticDrawTable & copy) noexcept = delete;
			StaticDrawTable & operator= (StaticDrawTable && copy) noexcept = delete;

			/**
			 * @brief Announces that the frames must read an entity itself: a new one, or one that changes.
			 * @note LOGIC thread, BEFORE the slot that holds the change is published (Scene::publishStateForRendering()).
			 * @param entity The entity.
			 * @param creationNumber Its creation number.
			 * @param isNew Whether this is the first announcement for this entity.
			 */
			void follow (std::weak_ptr< const StaticEntity > entity, uint64_t creationNumber, bool isNew) noexcept;

			/**
			 * @brief Hands over what an entity draws: the frames do not read the entity any more.
			 * @note LOGIC thread, once every render state slot holds that state.
			 * @param settled What it draws. Without any instance, the entity is only left out of the frames.
			 */
			void settle (std::unique_ptr< SettledEntity > settled) noexcept;

			/**
			 * @brief Announces that an entity left the scene.
			 * @note ANY thread, once the logic thread cannot reach the entity any more: no other announcement may follow.
			 * @param entity The entity. Kept until no frame holds it, then left to releaseForgotten(): the render thread never
			 * destroys one.
			 */
			void forget (std::shared_ptr< const StaticEntity > entity) noexcept;

			/**
			 * @brief Lets go of the entities that left the scene and that no frame holds any more.
			 * @note LOGIC thread, once per cycle.
			 */
			void releaseForgotten () noexcept;

			/**
			 * @brief Empties the table and the mailbox at once.
			 * @warning No frame may be in progress, no logic cycle either: the end of the scene.
			 */
			void clear () noexcept;

			/**
			 * @brief Applies what was announced since the previous frame, and takes hold of the live entities for this one.
			 * @note RENDER thread, once per frame, after the frame latched its render state slot and before its first list.
			 */
			void applyChanges () noexcept;

			/**
			 * @brief Returns the live entities of the frame: to be read in the slot the frame latched. Held until the next frame.
			 * @note RENDER thread.
			 * @return std::span< const std::shared_ptr< const StaticEntity > >
			 */
			[[nodiscard]]
			std::span< const std::shared_ptr< const StaticEntity > >
			liveEntities () const noexcept
			{
				return m_frameLiveEntities;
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
				for ( size_t blockIndex = 0; blockIndex < m_blocks.size(); ++blockIndex )
				{
					const auto & block = m_blocks[blockIndex];

					if ( block.entityCount == 0 || !acceptsBox(block.box) )
					{
						continue;
					}

					const auto end = std::min((blockIndex + 1) * BlockSize, m_rows.size());

					for ( auto rowIndex = blockIndex * BlockSize; rowIndex < end; ++rowIndex )
					{
						if ( m_rows[rowIndex].instanceCount > 0 )
						{
							visit(m_rows[rowIndex], *m_settledEntities[rowIndex]);
						}
					}
				}
			}

			/**
			 * @brief Returns instance rows.
			 * @note RENDER thread.
			 * @pre A range given by a row of this frame (forEachSettledEntity()).
			 * @param firstInstance The index of the first one.
			 * @param instanceCount How many.
			 * @return std::span< const InstanceRow >
			 */
			[[nodiscard]]
			std::span< const InstanceRow >
			instanceRows (uint32_t firstInstance, size_t instanceCount) const noexcept
			{
				return std::span{m_instanceRows}.subspan(firstInstance, instanceCount);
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
				std::weak_ptr< const StaticEntity > followed; /**< The entity to read, when it is live. */
				std::unique_ptr< SettledEntity > settled; /**< What it draws, when it is settled. */
				std::shared_ptr< const StaticEntity > forgotten; /**< The entity, when it left the scene. */
				bool isUnknownToFrames{false}; /**< No frame was told about this entity yet. */
			};

			/** @brief BlockSize consecutive rows. */
			struct Block final
			{
				Base::Math::Space3D::AACuboid< float > box;
				uint32_t entityCount{0};
			};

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
			 */
			void removeRow (uint64_t creationNumber) noexcept;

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
			std::vector< std::shared_ptr< const StaticEntity > > m_forgottenEntities EMEN_GUARDED_BY(m_changesAccess); ///< Out of every frame, to be released by the logic thread.
			Statistics m_statistics EMEN_GUARDED_BY(m_changesAccess){};
			/* Render thread only, from here. */
			std::unordered_map< uint64_t, Change > m_appliedChanges; ///< The mailbox being applied, kept for its buckets.
			std::map< uint64_t, std::weak_ptr< const StaticEntity > > m_liveEntities; ///< By creation number.
			std::vector< std::shared_ptr< const StaticEntity > > m_frameLiveEntities; ///< Held for the frame: its lists point into them.
			std::vector< EntityRow > m_rows;
			std::vector< std::unique_ptr< SettledEntity > > m_settledEntities; ///< One per row, null once the entity has left. Their address never changes: the lists of a frame point into them.
			std::vector< InstanceRow > m_instanceRows;
			std::vector< Block > m_blocks;
			std::unordered_map< uint64_t, uint32_t > m_rowIndices; ///< The row of each settled entity, by creation number.
			std::vector< PreparedInstances > m_preparedInstances;
			size_t m_removedRows{0};
			size_t m_unsortedRows{0};
			uint64_t m_frame{0};
			uint64_t m_sorts{0};
	};

	/**
	 * @brief An entity a render list may draw, before the list is put in the creation order. For one list of one frame.
	 */
	struct DrawCandidate final
	{
		uint64_t creationNumber{0}; /**< AbstractEntity::creationNumber(). */
		const AbstractEntity * entity{nullptr}; /**< The entity to read, nullptr for a settled one. */
		const StaticDrawTable::SettledEntity * settled{nullptr}; /**< What a settled entity draws. */
		const Base::Math::CartesianFrame< float > * worldCoordinates{nullptr}; /**< For the frame. */
		const AbstractEntity::PublishedRenderExtent * extent{nullptr}; /**< For the frame. */
		uint32_t firstInstance{0}; /**< The first instance row of a settled entity. */
		float distance{0.0F}; /**< From the render target, a camera or a light. */
		float viewerDistance{0.0F}; /**< From the main view. */
	};
}
