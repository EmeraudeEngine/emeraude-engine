/*
 * src/Vulkan/MemoryFamily.hpp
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
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <iterator>

namespace EmEn::Vulkan
{
	/**
	 * @brief What a GPU allocation is FOR: the family it is counted and reported under.
	 * @note Set on a Buffer or an Image before its creation (setMemoryFamily()), with the static ClassId of the class
	 * that owns it: the allocator then names the allocation "<Family>/<ClassId>" — in Release too, where the debug
	 * identifier is empty. An allocation nobody tagged stays Unclassified; a demo sweep must find none.
	 * Owner decision, 2026-12-01 (graphics doc 37 § Memory families; the plan docs/schemas/gpu-memory.html).
	 */
	enum class EMEN_API MemoryFamily : uint8_t
	{
		/** @brief Nobody tagged it: a site left to classify. */
		Unclassified,
		/** @brief The images a frame renders into and copies: the scene target, its G-buffer, the chain's copy and targets. */
		FrameTarget,
		/** @brief An offscreen view rendered for the frame: render-to-texture, a reflection probe, an imposter bake. */
		RenderTarget,
		/** @brief A shadow map (classic, cascaded, cubemap). */
		ShadowMap,
		/** @brief An image an effect owns for itself (its history, its intermediate results). */
		EffectTarget,
		/** @brief A texture sampled by materials: loaded, generated or a look-up table. */
		Texture,
		/** @brief Vertices and indices, and the images that displace a surface (terrain, ocean). */
		Geometry,
		/** @brief A uniform buffer. */
		Uniform,
		/** @brief A shader storage buffer. */
		Storage,
		/** @brief An indirect draw or dispatch buffer. */
		Indirect,
		/** @brief An acceleration structure, its scratch and its instance buffers. */
		RayTracing,
		/** @brief The lighting probes: irradiance volumes, convolved environment maps. */
		Probe,
		/** @brief A host-visible buffer that carries data to the GPU (an upload). */
		Staging,
		/** @brief A host-readable buffer or image the GPU writes for the CPU (a capture, a statistic, a readback). */
		Readback,
		/** @brief The frames of a video, decoded or encoded. */
		Video,
		/** @brief The overlay (the application's interface drawn over the frame). */
		Overlay
	};

	/** @brief The number of memory families. */
	inline constexpr size_t MemoryFamilyCount{static_cast< size_t >(MemoryFamily::Overlay) + 1};

	/**
	 * @brief Returns the name of a memory family.
	 * @param family The family.
	 * @return const char * A static string.
	 */
	[[nodiscard]]
	constexpr
	const char *
	to_cstring (MemoryFamily family) noexcept
	{
		switch ( family )
		{
			case MemoryFamily::Unclassified :
				return "Unclassified";

			case MemoryFamily::FrameTarget :
				return "FrameTarget";

			case MemoryFamily::RenderTarget :
				return "RenderTarget";

			case MemoryFamily::ShadowMap :
				return "ShadowMap";

			case MemoryFamily::EffectTarget :
				return "EffectTarget";

			case MemoryFamily::Texture :
				return "Texture";

			case MemoryFamily::Geometry :
				return "Geometry";

			case MemoryFamily::Uniform :
				return "Uniform";

			case MemoryFamily::Storage :
				return "Storage";

			case MemoryFamily::Indirect :
				return "Indirect";

			case MemoryFamily::RayTracing :
				return "RayTracing";

			case MemoryFamily::Probe :
				return "Probe";

			case MemoryFamily::Staging :
				return "Staging";

			case MemoryFamily::Readback :
				return "Readback";

			case MemoryFamily::Video :
				return "Video";

			case MemoryFamily::Overlay :
				return "Overlay";
		}

		return "Unclassified";
	}

	/**
	 * @brief The movement of GPU memory, counted per family since the device was created.
	 * @note Thread-safe: allocations are created and destroyed from the main, rendering, loading and transfer threads
	 * (and from the deferred destructions). Each counter is an independent relaxed atomic: it is a statistic, nothing
	 * is published through it, so a snapshot may pair a creation with a destruction of the next instant — the live
	 * values are clamped at zero for that reason. One update per creation, destruction, upload or direct CPU write (the
	 * last ones run per frame for the uniforms and the per-frame storage).
	 * Owned by the Device, which outlives every Buffer and Image (they hold it through a shared pointer).
	 */
	class EMEN_API MemoryLedger final
	{
		public:

			/** @brief The counters of one family, as read at one instant. */
			struct Counters
			{
				/** @brief Allocations created since start. */
				uint64_t createdCount{0};
				/** @brief Bytes of those allocations. */
				uint64_t createdBytes{0};
				/** @brief Allocations destroyed (really freed) since start. */
				uint64_t destroyedCount{0};
				/** @brief Bytes of those allocations. */
				uint64_t destroyedBytes{0};
				/** @brief Transfers that wrote into an allocation of this family through a staging buffer. */
				uint64_t uploadCount{0};
				/** @brief Bytes of those transfers. */
				uint64_t uploadBytes{0};
				/** @brief Direct CPU writes into a mapped allocation of this family (not through a staging buffer). */
				uint64_t hostWriteCount{0};
				/** @brief Bytes of those writes. */
				uint64_t hostWriteBytes{0};

				/**
				 * @brief Returns the allocations alive at the instant of the snapshot.
				 * @return uint64_t
				 */
				[[nodiscard]]
				uint64_t
				liveCount () const noexcept
				{
					return createdCount >= destroyedCount ? createdCount - destroyedCount : 0;
				}

				/**
				 * @brief Returns the bytes alive at the instant of the snapshot.
				 * @return uint64_t
				 */
				[[nodiscard]]
				uint64_t
				liveBytes () const noexcept
				{
					return createdBytes >= destroyedBytes ? createdBytes - destroyedBytes : 0;
				}
			};

			/**
			 * @brief Counts an allocation created in a family.
			 * @param family The family.
			 * @param bytes The bytes the allocator gave it.
			 */
			void
			noteCreated (MemoryFamily family, uint64_t bytes) noexcept
			{
				auto & slot = this->slotOf(family);

				slot.createdCount.fetch_add(1, std::memory_order_relaxed);
				slot.createdBytes.fetch_add(bytes, std::memory_order_relaxed);
			}

			/**
			 * @brief Counts an allocation destroyed (really freed) in a family.
			 * @param family The family.
			 * @param bytes The bytes noted at its creation.
			 */
			void
			noteDestroyed (MemoryFamily family, uint64_t bytes) noexcept
			{
				auto & slot = this->slotOf(family);

				slot.destroyedCount.fetch_add(1, std::memory_order_relaxed);
				slot.destroyedBytes.fetch_add(bytes, std::memory_order_relaxed);
			}

			/**
			 * @brief Counts a staging transfer into an allocation of a family.
			 * @param family The family of the DESTINATION.
			 * @param bytes The bytes transferred.
			 */
			void
			noteUploaded (MemoryFamily family, uint64_t bytes) noexcept
			{
				auto & slot = this->slotOf(family);

				slot.uploadCount.fetch_add(1, std::memory_order_relaxed);
				slot.uploadBytes.fetch_add(bytes, std::memory_order_relaxed);
			}

			/**
			 * @brief Counts a direct CPU write into a mapped allocation of a family.
			 * @note Per frame for the uniforms and the per-frame storage (owner decision 2026-12-01: the movement is
			 * worth one relaxed atomic update per write).
			 * @param family The family of the written allocation.
			 * @param bytes The bytes written.
			 */
			void
			noteHostWritten (MemoryFamily family, uint64_t bytes) noexcept
			{
				auto & slot = this->slotOf(family);

				slot.hostWriteCount.fetch_add(1, std::memory_order_relaxed);
				slot.hostWriteBytes.fetch_add(bytes, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns the counters of every family, indexed by the family's value.
			 * @return std::array< Counters, MemoryFamilyCount >
			 */
			[[nodiscard]]
			std::array< Counters, MemoryFamilyCount >
			snapshot () const noexcept
			{
				std::array< Counters, MemoryFamilyCount > counters{};

				std::ranges::transform(m_slots, counters.begin(), [] (const Slot & slot) {
					Counters out{};

					/* NOTE: The destructions are read first: a destruction is always counted after its creation,
					 * so reading them first keeps the live values from going negative in the common case. */
					out.destroyedCount = slot.destroyedCount.load(std::memory_order_relaxed);
					out.destroyedBytes = slot.destroyedBytes.load(std::memory_order_relaxed);
					out.createdCount = slot.createdCount.load(std::memory_order_relaxed);
					out.createdBytes = slot.createdBytes.load(std::memory_order_relaxed);
					out.uploadCount = slot.uploadCount.load(std::memory_order_relaxed);
					out.uploadBytes = slot.uploadBytes.load(std::memory_order_relaxed);
					out.hostWriteCount = slot.hostWriteCount.load(std::memory_order_relaxed);
					out.hostWriteBytes = slot.hostWriteBytes.load(std::memory_order_relaxed);

					return out;
				});

				return counters;
			}

		private:

			/** @brief The atomic counters of one family. */
			struct Slot
			{
				std::atomic< uint64_t > createdCount{0};
				std::atomic< uint64_t > createdBytes{0};
				std::atomic< uint64_t > destroyedCount{0};
				std::atomic< uint64_t > destroyedBytes{0};
				std::atomic< uint64_t > uploadCount{0};
				std::atomic< uint64_t > uploadBytes{0};
				std::atomic< uint64_t > hostWriteCount{0};
				std::atomic< uint64_t > hostWriteBytes{0};
			};

			/**
			 * @brief Returns the counters of a family.
			 * @param family The family (an enum class value: always below MemoryFamilyCount; anything else is counted
			 * as Unclassified).
			 * @return Slot &
			 */
			[[nodiscard]]
			Slot &
			slotOf (MemoryFamily family) noexcept
			{
				const auto value = static_cast< size_t >(family);
				const auto index = value < MemoryFamilyCount ? value : static_cast< size_t >(MemoryFamily::Unclassified);

				return *std::next(m_slots.begin(), static_cast< std::ptrdiff_t >(index));
			}

			std::array< Slot, MemoryFamilyCount > m_slots{};
	};
}
