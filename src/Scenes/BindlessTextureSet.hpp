/*
 * src/Scenes/BindlessTextureSet.hpp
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
#include <cstdint>
#include <memory>
#include <queue>
#include <unordered_map>
#include <vector>

/* Local inclusions for usages. */
#include "Graphics/BindlessTextureManager.hpp"
#include "Mutex.hpp"
#include "ThreadSafety.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class TextureInterface;
}

namespace EmEn::Scenes
{
	/**
	 * @brief Per-scene description of the bindless textures used by a scene.
	 * @note This is the bindless equivalent of LightSet: a passive state structure owned and
	 * maintained by the scene (its RT materials, its lights, its environment cubemap register
	 * here). The global Graphics::BindlessTextureManager READS this structure to populate its
	 * descriptor table for the active scene — the scene NEVER writes the manager directly.
	 *
	 * Slots are allocated per-scene from Graphics::BindlessTextureManager::FirstDynamicSlot.
	 * Because only one scene is active at a time and the manager mirrors only the active scene's
	 * set, two scenes may legitimately reuse the same indices: table capacity is the largest
	 * scene, not the sum of all scenes.
	 */
	class EMEN_API BindlessTextureSet final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"BindlessTextureSet"};

			/**
			 * @brief A single registered texture: the texture kept alive, its global bindless index and how many
			 * consecutive slots it holds from that index.
			 * @note An animated 2D texture holds one slot per frame in flight (Graphics::BindlessTextureManager::texture2DSlotCount()):
			 * frame f writes and reads globalIndex + f only.
			 */
			struct EMEN_API Entry
			{
				std::shared_ptr< Vulkan::TextureInterface > texture;
				uint32_t globalIndex{0};
				uint32_t slotCount{1};
			};

			/**
			 * @brief Where a registered texture lives, and how many registrations hold it there.
			 */
			struct EMEN_API Registration
			{
				uint32_t globalIndex{0};
				uint32_t userCount{1};
			};

			/**
			 * @brief An immutable copy of the set used by the manager to upload descriptors
			 * without holding the set's lock during Vulkan calls.
			 */
			struct EMEN_API Snapshot
			{
				std::vector< Entry > textures2D;
				std::vector< Entry > texturesCube;
				std::vector< Entry > texturesCubeArray;
				std::vector< Entry > textures3D;
				std::vector< Entry > textures2DArray;
				std::shared_ptr< Vulkan::TextureInterface > environmentCubemap;
				std::shared_ptr< Vulkan::TextureInterface > irradianceCubemap;
				std::shared_ptr< Vulkan::TextureInterface > prefilteredCubemap;
			};

			/**
			 * @brief Constructs an empty bindless texture set.
			 */
			BindlessTextureSet () noexcept = default;

			/**
			 * @brief The slot capacities a set allocates from (setCapacities()).
			 */
			struct Capacities
			{
				/** @brief The capacity of the 2D array. */
				uint32_t maxTextures2D{0};
				/** @brief The capacity of the cubemap array. */
				uint32_t maxTexturesCube{0};
				/** @brief The capacity of the cube array array. */
				uint32_t maxTexturesCubeArray{0};
				/** @brief The capacity of the 3D array. */
				uint32_t maxTextures3D{0};
				/** @brief The capacity of the array of 2D array textures. Its cursor starts at 0, like the 3D one. */
				uint32_t maxTextures2DArray{0};
				/** @brief The first slot available for dynamic textures in the 2D and cube array arrays. ⚠️ Not in the 3D
				 * one: it carries no reserved slot, so its cursor starts at 0 (Graphics::BindlessTextureManager::MinimalMaxTextures3D). */
				uint32_t firstDynamicSlot{0};
				/** @brief The first slot available for dynamic textures in the cube array, past every frame's IBL group
				 * (Graphics::BindlessTextureManager::firstDynamicCubeSlot()). */
				uint32_t firstDynamicCubeSlot{0};
			};

			/**
			 * @brief Sets the slot capacities the set is allowed to allocate from.
			 * @note MUST mirror the effective capacities of the GPU descriptor table
			 * (Graphics::BindlessTextureManager::maxTextures2D() and friends), which are resolved at
			 * renderer initialization from the device's update-after-bind budget and are NOT the
			 * compile-time desired values on every device (MoltenVK caps them). Handing out a slot
			 * beyond the table size would make the manager silently reject the descriptor write and
			 * the texture would never appear. Called by the owning scene at construction.
			 * @warning The first dynamic slots MUST come from the manager too
			 * (Graphics::BindlessTextureManager::firstDynamicSlot() / firstDynamicCubeSlot()): on a device that took the
			 * minimal profile the reserved region shrinks, and a cursor seeded from the compile-time
			 * constant would start past the end of the array and register nothing.
			 * @param capacities The capacities and first dynamic slots.
			 */
			void setCapacities (const Capacities & capacities) noexcept;

			/**
			 * @brief Registers a 2D texture (deduplicated by texture instance).
			 * @note Every registration counts: a texture shared by several users keeps its slot until each of them has unregistered
			 * it. Register once, unregister once. The same goes for the other kinds.
			 * @note An animated texture gets Graphics::BindlessTextureManager::texture2DSlotCount() consecutive slots,
			 * taken from the cursor (never from the freed singles): the returned index is the first one, the slot of
			 * frame f is index + f.
			 * @param texture A reference to the texture smart pointer.
			 * @return The global bindless index, or UINT32_MAX if the table is full.
			 */
			uint32_t registerTexture2D (const std::shared_ptr< Vulkan::TextureInterface > & texture) noexcept;

			/**
			 * @brief Registers a cube texture (deduplicated by texture instance).
			 * @param texture A reference to the texture smart pointer.
			 * @return The global bindless index, or UINT32_MAX if the table is full.
			 */
			uint32_t registerTextureCube (const std::shared_ptr< Vulkan::TextureInterface > & texture) noexcept;

			/**
			 * @brief Registers a cube array texture (deduplicated by texture instance).
			 * @param texture A reference to the texture smart pointer.
			 * @return The global bindless index, or UINT32_MAX if the table is full.
			 */
			uint32_t registerTextureCubeArray (const std::shared_ptr< Vulkan::TextureInterface > & texture) noexcept;

			/**
			 * @brief Registers a 3D texture (deduplicated by texture instance).
			 * @note The 3D array has no reserved region: the first registration gets slot 0. A volumetric
			 * cloud shape (Graphics::CloudShapeResource) is the first client of this array.
			 * @param texture A reference to the texture smart pointer.
			 * @return The global bindless index, or UINT32_MAX if the table is full.
			 */
			uint32_t registerTexture3D (const std::shared_ptr< Vulkan::TextureInterface > & texture) noexcept;

			/**
			 * @brief Registers a 2D array texture (deduplicated by texture instance).
			 * @note This array has no reserved region: the first registration gets slot 0. Its clients are what a ray
			 * reads at a hit: the three arrays of a layered material, the mask clipmap of a surface.
			 * @param texture A reference to the texture smart pointer.
			 * @return The global bindless index, or UINT32_MAX if the table is full.
			 */
			uint32_t registerTexture2DArray (const std::shared_ptr< Vulkan::TextureInterface > & texture) noexcept;

			/**
			 * @brief Gives back ONE registration of a 2D texture, by instance: the last one frees the slot.
			 * @param texture A raw pointer to the texture instance.
			 */
			void unregisterTexture2D (const Vulkan::TextureInterface * texture) noexcept;

			/**
			 * @brief Gives back ONE registration of a cube texture, by instance: the last one frees the slot.
			 * @param texture A raw pointer to the texture instance.
			 */
			void unregisterTextureCube (const Vulkan::TextureInterface * texture) noexcept;

			/**
			 * @brief Gives back ONE registration of a cube array texture, by instance: the last one frees the slot.
			 * @param texture A raw pointer to the texture instance.
			 */
			void unregisterTextureCubeArray (const Vulkan::TextureInterface * texture) noexcept;

			/**
			 * @brief Gives back ONE registration of a 3D texture, by instance: the last one frees the slot.
			 * @param texture A raw pointer to the texture instance.
			 */
			void unregisterTexture3D (const Vulkan::TextureInterface * texture) noexcept;

			/**
			 * @brief Gives back ONE registration of a 2D array texture, by instance: the last one frees the slot.
			 * @param texture A raw pointer to the texture instance.
			 */
			void unregisterTexture2DArray (const Vulkan::TextureInterface * texture) noexcept;

			/**
			 * @brief Sets the scene environment cubemap (written to the reserved env slot by the manager).
			 * @param cubemap A reference to the cubemap smart pointer (may be null to clear).
			 */
			void setEnvironmentCubemap (const std::shared_ptr< Vulkan::TextureInterface > & cubemap) noexcept;

			/**
			 * @brief Returns the scene environment cubemap (thread-safe copy).
			 * @return std::shared_ptr< Vulkan::TextureInterface >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::TextureInterface > environmentCubemap () const noexcept;

			/**
			 * @brief Sets the baked IBL irradiance cubemap (reserved slot 1, written by the manager).
			 * @param cubemap A reference to the cubemap smart pointer (may be null to clear).
			 */
			void setIrradianceCubemap (const std::shared_ptr< Vulkan::TextureInterface > & cubemap) noexcept;

			/**
			 * @brief Sets the baked IBL prefiltered cubemap (reserved slot 2, written by the manager).
			 * @param cubemap A reference to the cubemap smart pointer (may be null to clear).
			 */
			void setPrefilteredCubemap (const std::shared_ptr< Vulkan::TextureInterface > & cubemap) noexcept;

			/**
			 * @brief Adopts a sky-baked IBL set at once — the environment and the prefiltered cubemaps, and the irradiance
			 * while one is published — unless the environment changed since the caller read it.
			 * @note Any thread, under the set's lock: it never interleaves with the scene's own writes (setBackground(),
			 * the logic thread's IBL adoption). Whether the ambient reads the sky's irradiance stays the scene's decision
			 * (the applyAmbient contract): an unpublished irradiance stays unpublished.
			 * @param expectedEnvironment The environment cubemap the caller read before choosing the set.
			 * @param environment The set's captured sky.
			 * @param irradiance The set's irradiance.
			 * @param prefiltered The set's prefiltered chain.
			 * @return bool False when another environment came in between (the scene then adopts the set on its next
			 * logic cycle, as for every other set).
			 */
			[[nodiscard]]
			bool adoptSkyEnvironment (const std::shared_ptr< Vulkan::TextureInterface > & expectedEnvironment, const std::shared_ptr< Vulkan::TextureInterface > & environment, const std::shared_ptr< Vulkan::TextureInterface > & irradiance, const std::shared_ptr< Vulkan::TextureInterface > & prefiltered) noexcept;

			/**
			 * @brief Produces a thread-safe copy of the set for descriptor upload.
			 * @return Snapshot
			 */
			[[nodiscard]]
			Snapshot snapshot () const noexcept;

			/**
			 * @brief Removes every registration from the set.
			 */
			void clear () noexcept;

		private:

			/**
			 * @brief Registers a texture in one binding bucket (deduplicated), or counts one more user of its slot.
			 * @param slotCount How many consecutive slots the texture holds (1, or a block for an animated 2D texture).
			 */
			static uint32_t registerInBucket (std::vector< Entry > & entries, std::unordered_map< const Vulkan::TextureInterface *, Registration > & lookup, std::queue< uint32_t > & freeIndices, uint32_t & nextIndex, uint32_t maxIndex, const std::shared_ptr< Vulkan::TextureInterface > & texture, uint32_t slotCount) noexcept;

			/**
			 * @brief Gives back one registration of a texture in one binding bucket; the last one frees its slot.
			 */
			static void unregisterFromBucket (std::vector< Entry > & entries, std::unordered_map< const Vulkan::TextureInterface *, Registration > & lookup, std::queue< uint32_t > & freeIndices, const Vulkan::TextureInterface * texture) noexcept;

			mutable Base::Mutex m_access;

			std::vector< Entry > m_textures2D EMEN_GUARDED_BY(m_access);
			std::vector< Entry > m_texturesCube EMEN_GUARDED_BY(m_access);
			std::vector< Entry > m_texturesCubeArray EMEN_GUARDED_BY(m_access);
			std::vector< Entry > m_textures3D EMEN_GUARDED_BY(m_access);
			std::vector< Entry > m_textures2DArray EMEN_GUARDED_BY(m_access);

			std::unordered_map< const Vulkan::TextureInterface *, Registration > m_lookup2D EMEN_GUARDED_BY(m_access);
			std::unordered_map< const Vulkan::TextureInterface *, Registration > m_lookupCube EMEN_GUARDED_BY(m_access);
			std::unordered_map< const Vulkan::TextureInterface *, Registration > m_lookupCubeArray EMEN_GUARDED_BY(m_access);
			std::unordered_map< const Vulkan::TextureInterface *, Registration > m_lookup3D EMEN_GUARDED_BY(m_access);
			std::unordered_map< const Vulkan::TextureInterface *, Registration > m_lookup2DArray EMEN_GUARDED_BY(m_access);

			std::queue< uint32_t > m_free2D EMEN_GUARDED_BY(m_access);
			std::queue< uint32_t > m_freeCube EMEN_GUARDED_BY(m_access);
			std::queue< uint32_t > m_freeCubeArray EMEN_GUARDED_BY(m_access);
			std::queue< uint32_t > m_free3D EMEN_GUARDED_BY(m_access);
			std::queue< uint32_t > m_free2DArray EMEN_GUARDED_BY(m_access);

			/* First dynamic slot of every array, pushed by the owning scene — see setCapacities().
			 * The compile-time default is only a fallback for a set used before the scene wires it. */
			uint32_t m_firstDynamicSlot{Graphics::BindlessTextureManager::FirstDynamicSlot};
			/* The cube array's first dynamic slot, past every frame's IBL group — see setCapacities(). */
			uint32_t m_firstDynamicCubeSlot{Graphics::BindlessTextureManager::FirstDynamicSlot};

			uint32_t m_next2D{Graphics::BindlessTextureManager::FirstDynamicSlot};
			uint32_t m_nextCube{Graphics::BindlessTextureManager::FirstDynamicSlot};
			uint32_t m_nextCubeArray{Graphics::BindlessTextureManager::FirstDynamicSlot};
			/* The 3D array has no reserved slot: its cursor starts at 0, and a clear() returns it there. */
			uint32_t m_next3D{0};
			/* Neither has the array of 2D array textures. */
			uint32_t m_next2DArray{0};

			/* Effective table capacities, pushed by the owning scene — see setCapacities(). The
			 * desired values are only a fallback for a set used before the scene wires them. */
			uint32_t m_maxTextures2D{Graphics::BindlessTextureManager::DesiredMaxTextures2D};
			uint32_t m_maxTexturesCube{Graphics::BindlessTextureManager::DesiredMaxTexturesCube};
			uint32_t m_maxTexturesCubeArray{Graphics::BindlessTextureManager::DesiredMaxTexturesCubeArray};
			uint32_t m_maxTextures3D{Graphics::BindlessTextureManager::DesiredMaxTextures3D};
			uint32_t m_maxTextures2DArray{Graphics::BindlessTextureManager::DesiredMaxTextures2DArray};

			std::shared_ptr< Vulkan::TextureInterface > m_environmentCubemap;
			std::shared_ptr< Vulkan::TextureInterface > m_irradianceCubemap;
			std::shared_ptr< Vulkan::TextureInterface > m_prefilteredCubemap;
	};
}
