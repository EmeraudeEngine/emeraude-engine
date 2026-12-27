/*
 * src/Scenes/RenderBatch.hpp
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
#include "emeraude_config.hpp"
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <bit>
#include <cassert>
#include <cstddef> // IWYU pragma: keep (size_t: <cstdint> provides it with libstdc++ only)
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <vector>

/* Local inclusions for usages. */
#include "Algorithms/KeyOrder.hpp"
#include "BlobTrait.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "Math/CartesianFrame.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"

namespace EmEn::Scenes
{
	/**
	 * @brief The RenderBatch class.
	 * @note A render list is drawn in ascending key order. Its distance keys come from distanceKey() (front to
	 * back) or backToFrontKey() (back to front), which never convert a value out of the key's range.
	 * @warning It OWNS nothing: neither the instance nor its coordinates. Both are held for the frame by what the batch was made
	 * from (the draw table and its slot, Scene::m_heldInstances, Scene::keepRemovedEntity()).
	 */
	class EMEN_API RenderBatch final
	{
		public :

			/** @brief Class identifier. */
			static constexpr auto ClassId{"RenderBatch"};

			/** @brief What is drawn of the renderable. */
			struct Part final
			{
				uint32_t subGeometryIndex{0}; /**< The layer. */
				uint32_t LODLevel{0}; /**< The level of detail of the geometry. */
			};

			/**
			 * @brief A render list: the batches of a frame, drawn by ascending key. Equal keys keep the order they were added in.
			 * @note RENDER thread. Filled by the create functions, ordered once by sort(), then read. The memory is kept from one frame to the
			 * next: nothing is allocated once it has reached the size of the scene.
			 */
			class List final
			{
				public:

					/**
					 * @brief Empties the list, and keeps its memory.
					 */
					void
					clear () noexcept
					{
						m_order.clear();
						m_added.clear();
						m_batches.clear();
					}

					/**
					 * @brief Adds a batch. It is read only after the next sort().
					 * @param key Its place: the smaller, the earlier.
					 * @param batch The batch.
					 */
					void
					add (uint64_t key, const RenderBatch & batch) noexcept
					{
						m_order.add(key);
						m_added.push_back(batch);
					}

					/**
					 * @brief Puts the batches in the order of their keys. To be called once the list is filled, before it is read.
					 */
					void
					sort () noexcept
					{
						m_batches.clear();
						m_batches.reserve(m_added.size());

						for ( const auto & entry : m_order.sort() )
						{
							m_batches.push_back(m_added[entry.index]);
						}
					}

					/**
					 * @brief Returns the number of batches added.
					 * @return size_t
					 */
					[[nodiscard]]
					size_t
					size () const noexcept
					{
						return m_added.size();
					}

					/**
					 * @brief Returns whether no batch was added.
					 * @return bool
					 */
					[[nodiscard]]
					bool
					empty () const noexcept
					{
						return m_added.empty();
					}

					/**
					 * @brief Returns the batches, in the order of their keys.
					 * @pre sort() was called since the last batch was added (checked in Debug).
					 * @return std::span< const RenderBatch > Valid until the list changes.
					 */
					[[nodiscard]]
					std::span< const RenderBatch >
					batches () const noexcept
					{
						assert(m_batches.size() == m_added.size());

						return m_batches;
					}

				private:

					Base::Algorithms::KeyOrder m_order;
					std::vector< RenderBatch > m_added; /**< In the order they were added. */
					std::vector< RenderBatch > m_batches; /**< In the order of their keys. */
			};

			/** @brief The distance resolution of the keys: one unit per millimetre. */
			static constexpr auto DistanceMultiplier{1000.0F};

			/** @brief The first distance, in metres, that gets the farthest key (10^15 m: far past any scene). */
			static constexpr auto MaxDistance{1.0e15F};

			/** @brief The key of the farthest distance: NaN, infinity and every distance from MaxDistance get it. */
			static constexpr uint64_t FarthestDistanceKey{uint64_t{1} << 63};

			/** @brief The logarithmic key of the farthest distance: the one of an infinity, on 16 bits. */
			static constexpr uint64_t FarthestLogarithmicDistanceKey{0xFF00};

			/**
			 * @brief Quantizes a distance from the camera into an ascending key: the nearer, the smaller.
			 * @note A float converted to an integer it cannot represent is undefined behaviour ([conv.fpint]; x86-64
			 * wraps a negative value through a signed conversion, arm64 saturates it to 0). This function never does
			 * it: a NaN, an infinity or a distance from MaxDistance gives FarthestDistanceKey, a distance of zero or
			 * below gives 0; below MaxDistance, distance × DistanceMultiplier stays under 10^18 < 2^63. Hot path: no
			 * trace here, the create functions report a bad distance in Debug.
			 * @param distance The distance from the camera, in metres.
			 * @return uint64_t A key in [0, FarthestDistanceKey].
			 */
			[[nodiscard]]
			static
			constexpr
			uint64_t
			distanceKey (float distance) noexcept
			{
				/* NOTE: A NaN fails every comparison: this negated test sends it, like an infinity and any distance
				 * from MaxDistance, to the farthest key. Do not rewrite it as ">=", which lets a NaN through. It runs
				 * BEFORE any arithmetic: no NaN is ever computed (clang refuses that in a constant evaluation). */
				/* NOTE: The NaN is ALSO caught by its bits: MSVC 19.44's constant evaluator answers true to an ordered
				 * comparison with a NaN (runtime is right), so the test above alone fails the NaN static_asserts. */
				if ( !(distance < MaxDistance) || (std::bit_cast< uint32_t >(distance) & 0x7FFFFFFFU) > 0x7F800000U )
				{
					return FarthestDistanceKey;
				}

				if ( distance <= 0.0F )
				{
					return 0;
				}

				return static_cast< uint64_t >(distance * DistanceMultiplier);
			}

			/**
			 * @brief Quantizes a distance from the camera on 16 bits, with the same RELATIVE precision at every distance: the 8 bits
			 * of the exponent of the number, then the 8 high bits of its mantissa. Its 9 high bits alone are a band, two per doubling.
			 * @note Same input handling as distanceKey(): a NaN or an infinity is the farthest, a distance below zero the nearest.
			 * @param distance The distance from the camera, in metres.
			 * @return uint64_t A key in [0, FarthestLogarithmicDistanceKey], never smaller for a longer distance.
			 */
			[[nodiscard]]
			static
			constexpr
			uint64_t
			logarithmicDistanceKey (float distance) noexcept
			{
				/* NOTE: The two tests, their order and their form: see distanceKey(). */
				if ( !(distance < MaxDistance) || (std::bit_cast< uint32_t >(distance) & 0x7FFFFFFFU) > 0x7F800000U )
				{
					return FarthestLogarithmicDistanceKey;
				}

				if ( distance <= 0.0F )
				{
					return 0;
				}

				return static_cast< uint64_t >(std::bit_cast< uint32_t >(distance) >> 15);
			}

			/**
			 * @brief Quantizes a distance from the camera into a key that orders a list back to front: the farther,
			 * the smaller.
			 * @note Same input handling as distanceKey(): a NaN or an infinity is the farthest, drawn first.
			 * @param distance The distance from the camera, in metres.
			 * @return uint64_t A key in [max - FarthestDistanceKey, max].
			 */
			[[nodiscard]]
			static
			constexpr
			uint64_t
			backToFrontKey (float distance) noexcept
			{
				return std::numeric_limits< uint64_t >::max() - distanceKey(distance);
			}

			/**
			 * @brief Constructs a render batch.
			 * @pre The instance and the coordinates outlive the frame's use of the list the batch goes in.
			 * @param renderableInstance A reference to the renderable instance.
			 * @param worldCoordinates A pointer to the cartesian frame. Null: at the origin.
			 * @param part The layer of the renderable, and its level of detail.
			 */
			RenderBatch (const Graphics::RenderableInstance::Abstract & renderableInstance, const Base::Math::CartesianFrame< float > * worldCoordinates, Part part) noexcept
				: m_renderableInstance{&renderableInstance},
				m_worldCoordinates{worldCoordinates},
				m_part{part}
			{

			}

			/**
			 * @brief Returns the renderable instance.
			 * @warning Do not keep it past the frame: shared_from_this() for that.
			 * @return const Graphics::RenderableInstance::Abstract &
			 */
			[[nodiscard]]
			const Graphics::RenderableInstance::Abstract &
			renderableInstance () const noexcept
			{
				return *m_renderableInstance;
			}

			/**
			 * @brief Returns the world coordinates of the renderable instance.
			 * @note If nullptr, this means at the origin.
			 * @warning Do not store this pointer!
			 * @return const Base::Math::CartesianFrame< float > *
			 */
			[[nodiscard]]
			const Base::Math::CartesianFrame< float > *
			worldCoordinates () const noexcept
			{
				return m_worldCoordinates;
			}

			/**
			 * @brief Returns the batch index of the renderable.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			subGeometryIndex () const noexcept
			{
				return m_part.subGeometryIndex;
			}

			/**
			 * @brief Returns the geometry LOD level for this batch.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			LODLevel () const noexcept
			{
				return m_part.LODLevel;
			}

			/**
			 * @brief Static method to instantiate a render batch and register it to a render list, ordered front to
			 * back by its distance.
			 * @pre distance is finite and not negative (checked in Debug only; otherwise see distanceKey()).
			 * @param renderList A referencer to a render list.
			 * @param distance The distance of the renderable from the camera.
			 * @param renderableInstance A reference to the renderable instance.
			 * @param worldCoordinates A pointer to the cartesian frame.
			 * @param subGeometryIndex The layer index of the renderable.
			 * @param LODLevel The geometry LOD level for this batch.
			 */
			static
			void
			create (List & renderList, float distance, const Graphics::RenderableInstance::Abstract & renderableInstance, const Base::Math::CartesianFrame< float > * worldCoordinates, uint32_t subGeometryIndex, uint32_t LODLevel = 0) noexcept
			{
				if constexpr ( IsDebug )
				{
					checkDistance(distance);
				}

				renderList.add(distanceKey(distance), RenderBatch{renderableInstance, worldCoordinates, {.subGeometryIndex = subGeometryIndex, .LODLevel = LODLevel}});
			}

			/**
			 * @brief Static method to instantiate a render batch and register it to a render list, ordered back to
			 * front by its distance (the translucent lists).
			 * @pre distance is finite and not negative (checked in Debug only; otherwise see distanceKey()).
			 * @param renderList A referencer to a render list.
			 * @param distance The distance of the renderable from the camera.
			 * @param renderableInstance A reference to the renderable instance.
			 * @param worldCoordinates A pointer to the cartesian frame.
			 * @param subGeometryIndex The layer index of the renderable.
			 * @param LODLevel The geometry LOD level for this batch.
			 */
			static
			void
			createBackToFront (List & renderList, float distance, const Graphics::RenderableInstance::Abstract & renderableInstance, const Base::Math::CartesianFrame< float > * worldCoordinates, uint32_t subGeometryIndex, uint32_t LODLevel = 0) noexcept
			{
				if constexpr ( IsDebug )
				{
					checkDistance(distance);
				}

				renderList.add(backToFrontKey(distance), RenderBatch{renderableInstance, worldCoordinates, {.subGeometryIndex = subGeometryIndex, .LODLevel = LODLevel}});
			}

		/**
		 * @brief Creates a render batch with a state-sorted composite key for opaque rendering.
		 *
		 * The 64-bit key is structured as:
		 * - Bits 63-48: Pipeline identity (hash of instance flags affecting shader selection)
		 * - Bits 47-39: Distance band, two per doubling of the distance (front to back: the near hides the far)
		 * - Bits 38-23: Material identity (low bits of material pointer address)
		 * - Bits 22-7 : Geometry identity (low bits of geometry pointer address)
		 * - Bits 6-0  : Place of the distance inside its band (front to back)
		 *
		 * There is no depth pre-pass: a far object drawn before the near one that hides it is shaded for nothing. The distance
		 * comes therefore before the state, in bands wide enough to keep the draws of one material and one geometry together.
		 *
		 * @pre distance is finite and not negative (checked in Debug only; otherwise see distanceKey()).
		 * @param renderList A reference to a render list.
		 * @param distance The distance of the renderable from the camera.
		 * @param renderableInstance A reference to the renderable instance.
		 * @param worldCoordinates A pointer to the cartesian frame.
		 * @param subGeometryIndex The layer index of the renderable.
		 * @param LODLevel The geometry LOD level for this batch.
		 */
		static
		void
		createStateSorted (List & renderList, float distance, const Graphics::RenderableInstance::Abstract & renderableInstance, const Base::Math::CartesianFrame< float > * worldCoordinates, uint32_t subGeometryIndex, uint32_t LODLevel = 0) noexcept
		{
			if constexpr ( IsDebug )
			{
				checkDistance(distance);
			}

			const auto * renderable = renderableInstance.renderable();

			/* Pipeline identity: hash instance flags that affect shader/pipeline selection. */
			uint64_t pipelineHash = 0;
			uint64_t materialId = 0;
			uint64_t geometryId = 0;

			if ( renderable != nullptr )
			{
				/* Combine flags that differentiate pipelines. */
				pipelineHash = static_cast< uint64_t >(renderableInstance.useModelVertexBufferObject()) << 4
					| static_cast< uint64_t >(renderableInstance.isLightingEnabled()) << 3
					| static_cast< uint64_t >(renderableInstance.isDepthTestDisabled()) << 2
					| static_cast< uint64_t >(renderableInstance.isDepthWriteDisabled()) << 1;

				/* Material identity: low 16 bits of material object address. */
				if ( const auto * material = renderable->material(subGeometryIndex); material != nullptr )
				{
					/* Mix in the material layout hash for pipeline layout discrimination. */
					if ( const auto layout = material->descriptorSetLayout(); layout != nullptr )
					{
						pipelineHash ^= static_cast< uint64_t >(layout->getHash() & 0xFFFF);
					}

					materialId = reinterpret_cast< uintptr_t >(material) & 0xFFFF;
				}

				/* Geometry identity: low 16 bits of geometry object address. */
				if ( const auto * geometryAddr = renderable->geometry(LODLevel); geometryAddr != nullptr )
				{
					geometryId = reinterpret_cast< uintptr_t >(geometryAddr) & 0xFFFF;
				}
			}

			/* The distance on 16 bits: its 9 high bits are the band (two per doubling), its 7 low bits the place in the band. */
			const auto distanceOrder = logarithmicDistanceKey(distance);

			/* Compose the 64-bit sort key. */
			const uint64_t sortKey =
				((pipelineHash & 0xFFFF) << 48) |
				((distanceOrder >> 7) << 39) |
				((materialId & 0xFFFF) << 23) |
				((geometryId & 0xFFFF) << 7) |
				(distanceOrder & 0x7F);

			renderList.add(sortKey, RenderBatch{renderableInstance, worldCoordinates, {.subGeometryIndex = subGeometryIndex, .LODLevel = LODLevel}});
		}

	private :

		/**
		 * @brief Reports a distance outside the contract of the create functions (Debug only).
		 * @param distance The distance from the camera.
		 */
		static
		void
		checkDistance (float distance) noexcept
		{
			/* NOTE: Written so that a NaN fails it (every comparison with a NaN is false). */
			if ( !(distance >= 0.0F) || !(distance < MaxDistance) ) [[unlikely]]
			{
				TraceError{ClassId} << "Distance " << distance << " is negative, not finite or past the key's range: the batch gets the farthest (or the nearest) key.";
			}
		}

			const Graphics::RenderableInstance::Abstract * m_renderableInstance{nullptr}; /**< Never null. */
			const Base::Math::CartesianFrame< float > * m_worldCoordinates{nullptr};
			Part m_part;
	};

	/* NOTE: The key order, proven at compile time by every compiler. Until 2026-12-15 the translucent lists negated
	 * the distance and converted it to uint64_t: undefined behaviour, back to front on x86-64 only by accident. */
	static_assert(RenderBatch::distanceKey(2.0F) == 2000);
	static_assert(RenderBatch::distanceKey(0.5F) < RenderBatch::distanceKey(2.0F));
	static_assert(RenderBatch::distanceKey(0.0F) == 0);
	static_assert(RenderBatch::distanceKey(-1.0F) == 0);
	static_assert(RenderBatch::distanceKey(RenderBatch::MaxDistance) == RenderBatch::FarthestDistanceKey);
	static_assert(RenderBatch::distanceKey(9.9e14F) < RenderBatch::FarthestDistanceKey);
	static_assert(RenderBatch::distanceKey(std::numeric_limits< float >::infinity()) == RenderBatch::FarthestDistanceKey);
	static_assert(RenderBatch::distanceKey(std::numeric_limits< float >::quiet_NaN()) == RenderBatch::FarthestDistanceKey);
	static_assert(RenderBatch::logarithmicDistanceKey(0.0F) == 0);
	static_assert(RenderBatch::logarithmicDistanceKey(-1.0F) == 0);
	static_assert(RenderBatch::logarithmicDistanceKey(100.0F) < RenderBatch::logarithmicDistanceKey(101.0F));
	static_assert(RenderBatch::logarithmicDistanceKey(10000.0F) < RenderBatch::logarithmicDistanceKey(10100.0F));
	static_assert((RenderBatch::logarithmicDistanceKey(128.0F) >> 7) + 2 == (RenderBatch::logarithmicDistanceKey(256.0F) >> 7));
	static_assert(RenderBatch::logarithmicDistanceKey(9.9e14F) < RenderBatch::FarthestLogarithmicDistanceKey);
	static_assert(RenderBatch::logarithmicDistanceKey(RenderBatch::MaxDistance) == RenderBatch::FarthestLogarithmicDistanceKey);
	static_assert(RenderBatch::logarithmicDistanceKey(std::numeric_limits< float >::infinity()) == RenderBatch::FarthestLogarithmicDistanceKey);
	static_assert(RenderBatch::logarithmicDistanceKey(std::numeric_limits< float >::quiet_NaN()) == RenderBatch::FarthestLogarithmicDistanceKey);
	static_assert((RenderBatch::FarthestLogarithmicDistanceKey >> 7) < (uint64_t{1} << 9));
	static_assert(RenderBatch::backToFrontKey(50.0F) < RenderBatch::backToFrontKey(10.0F));
	static_assert(RenderBatch::backToFrontKey(10.0F) < RenderBatch::backToFrontKey(0.5F));
	static_assert(RenderBatch::backToFrontKey(0.0F) == std::numeric_limits< uint64_t >::max());
	static_assert(RenderBatch::backToFrontKey(std::numeric_limits< float >::quiet_NaN()) < RenderBatch::backToFrontKey(1.0e12F));
}
