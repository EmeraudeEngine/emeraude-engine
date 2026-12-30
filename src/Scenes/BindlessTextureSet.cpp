/*
 * src/Scenes/BindlessTextureSet.cpp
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

#include "BindlessTextureSet.hpp"

/* STL inclusions. */
#include <algorithm>
#include <utility>

namespace EmEn::Scenes
{
	using namespace EmEn::Graphics;

	uint32_t
	BindlessTextureSet::registerInBucket (std::vector< Entry > & entries, std::unordered_map< const Vulkan::TextureInterface *, Registration > & lookup, std::queue< uint32_t > & freeIndices, uint32_t & nextIndex, uint32_t maxIndex, const std::shared_ptr< Vulkan::TextureInterface > & texture, uint32_t slotCount) noexcept
	{
		if ( texture == nullptr )
		{
			return UINT32_MAX;
		}

		const auto * texturePtr = texture.get();

		/* Deduplicate: the same texture instance keeps its slot, for one more user. */
		if ( const auto it = lookup.find(texturePtr); it != lookup.end() )
		{
			++it->second.userCount;

			return it->second.globalIndex;
		}

		uint32_t globalIndex = 0;

		if ( slotCount > 1 )
		{
			/* A block of consecutive slots comes from the cursor only: the freed singles are not contiguous. Compared
			 * without an overflow (nextIndex <= maxIndex holds). */
			if ( nextIndex > maxIndex || maxIndex - nextIndex < slotCount )
			{
				return UINT32_MAX;
			}

			globalIndex = nextIndex;
			nextIndex += slotCount;
		}
		else if ( !freeIndices.empty() )
		{
			globalIndex = freeIndices.front();
			freeIndices.pop();
		}
		else
		{
			if ( nextIndex >= maxIndex )
			{
				return UINT32_MAX;
			}

			globalIndex = nextIndex++;
		}

		entries.emplace_back(Entry{.texture = texture, .globalIndex = globalIndex, .slotCount = std::max(slotCount, 1U)});
		lookup.emplace(texturePtr, Registration{.globalIndex = globalIndex, .userCount = 1});

		return globalIndex;
	}

	void
	BindlessTextureSet::unregisterFromBucket (std::vector< Entry > & entries, std::unordered_map< const Vulkan::TextureInterface *, Registration > & lookup, std::queue< uint32_t > & freeIndices, const Vulkan::TextureInterface * texture) noexcept
	{
		const auto it = lookup.find(texture);

		if ( it == lookup.end() )
		{
			return;
		}

		/* ⚠️ Another user still reads the slot (two lights projecting one texture, two clouds of one shape): until 2026-12-25 the
		 * first one gone freed it for all, and the next texture registered took their place. */
		if ( --it->second.userCount > 0 )
		{
			return;
		}

		const auto globalIndex = it->second.globalIndex;

		lookup.erase(it);

		for ( auto entryIt = entries.begin(); entryIt != entries.end(); ++entryIt )
		{
			if ( entryIt->globalIndex == globalIndex )
			{
				/* Every slot of a block goes back as a single: a plain texture can take any of them. */
				for ( uint32_t offset = 0; offset < entryIt->slotCount; ++offset )
				{
					freeIndices.push(globalIndex + offset);
				}

				entries.erase(entryIt);

				break;
			}
		}
	}

	void
	BindlessTextureSet::setCapacities (const Capacities & capacities) noexcept
	{
		const Base::MutexLock lock{m_access};

		m_maxTextures2D = capacities.maxTextures2D;
		m_maxTexturesCube = capacities.maxTexturesCube;
		m_maxTexturesCubeArray = capacities.maxTexturesCubeArray;
		m_maxTextures3D = capacities.maxTextures3D;
		m_maxTextures2DArray = capacities.maxTextures2DArray;

		/* Called by the scene at construction, before any registration: moving the cursors is safe
		 * here and nowhere else — a later call would hand out slots already in use. */
		m_firstDynamicSlot = capacities.firstDynamicSlot;
		m_firstDynamicCubeSlot = capacities.firstDynamicCubeSlot;
		m_next2D = capacities.firstDynamicSlot;
		m_nextCube = capacities.firstDynamicCubeSlot;
		m_nextCubeArray = capacities.firstDynamicSlot;
	}

	uint32_t
	BindlessTextureSet::registerTexture2D (const std::shared_ptr< Vulkan::TextureInterface > & texture) noexcept
	{
		const Base::MutexLock lock{m_access};

		return BindlessTextureSet::registerInBucket(m_textures2D, m_lookup2D, m_free2D, m_next2D, m_maxTextures2D, texture, texture != nullptr ? BindlessTextureManager::texture2DSlotCount(*texture) : 1);
	}

	uint32_t
	BindlessTextureSet::registerTextureCube (const std::shared_ptr< Vulkan::TextureInterface > & texture) noexcept
	{
		const Base::MutexLock lock{m_access};

		return BindlessTextureSet::registerInBucket(m_texturesCube, m_lookupCube, m_freeCube, m_nextCube, m_maxTexturesCube, texture, 1);
	}

	uint32_t
	BindlessTextureSet::registerTextureCubeArray (const std::shared_ptr< Vulkan::TextureInterface > & texture) noexcept
	{
		const Base::MutexLock lock{m_access};

		return BindlessTextureSet::registerInBucket(m_texturesCubeArray, m_lookupCubeArray, m_freeCubeArray, m_nextCubeArray, m_maxTexturesCubeArray, texture, 1);
	}

	uint32_t
	BindlessTextureSet::registerTexture3D (const std::shared_ptr< Vulkan::TextureInterface > & texture) noexcept
	{
		const Base::MutexLock lock{m_access};

		return BindlessTextureSet::registerInBucket(m_textures3D, m_lookup3D, m_free3D, m_next3D, m_maxTextures3D, texture, 1);
	}

	uint32_t
	BindlessTextureSet::registerTexture2DArray (const std::shared_ptr< Vulkan::TextureInterface > & texture) noexcept
	{
		const Base::MutexLock lock{m_access};

		return BindlessTextureSet::registerInBucket(m_textures2DArray, m_lookup2DArray, m_free2DArray, m_next2DArray, m_maxTextures2DArray, texture, 1);
	}

	void
	BindlessTextureSet::unregisterTexture2D (const Vulkan::TextureInterface * texture) noexcept
	{
		const Base::MutexLock lock{m_access};

		BindlessTextureSet::unregisterFromBucket(m_textures2D, m_lookup2D, m_free2D, texture);
	}

	void
	BindlessTextureSet::unregisterTextureCube (const Vulkan::TextureInterface * texture) noexcept
	{
		const Base::MutexLock lock{m_access};

		BindlessTextureSet::unregisterFromBucket(m_texturesCube, m_lookupCube, m_freeCube, texture);
	}

	void
	BindlessTextureSet::unregisterTextureCubeArray (const Vulkan::TextureInterface * texture) noexcept
	{
		const Base::MutexLock lock{m_access};

		BindlessTextureSet::unregisterFromBucket(m_texturesCubeArray, m_lookupCubeArray, m_freeCubeArray, texture);
	}

	void
	BindlessTextureSet::unregisterTexture3D (const Vulkan::TextureInterface * texture) noexcept
	{
		const Base::MutexLock lock{m_access};

		BindlessTextureSet::unregisterFromBucket(m_textures3D, m_lookup3D, m_free3D, texture);
	}

	void
	BindlessTextureSet::unregisterTexture2DArray (const Vulkan::TextureInterface * texture) noexcept
	{
		const Base::MutexLock lock{m_access};

		BindlessTextureSet::unregisterFromBucket(m_textures2DArray, m_lookup2DArray, m_free2DArray, texture);
	}

	void
	BindlessTextureSet::setEnvironmentCubemap (const std::shared_ptr< Vulkan::TextureInterface > & cubemap) noexcept
	{
		const Base::MutexLock lock{m_access};

		m_environmentCubemap = cubemap;
	}

	std::shared_ptr< Vulkan::TextureInterface >
	BindlessTextureSet::environmentCubemap () const noexcept
	{
		const Base::MutexLock lock{m_access};

		return m_environmentCubemap;
	}

	void
	BindlessTextureSet::setIrradianceCubemap (const std::shared_ptr< Vulkan::TextureInterface > & cubemap) noexcept
	{
		const Base::MutexLock lock{m_access};

		m_irradianceCubemap = cubemap;
	}

	void
	BindlessTextureSet::setPrefilteredCubemap (const std::shared_ptr< Vulkan::TextureInterface > & cubemap) noexcept
	{
		const Base::MutexLock lock{m_access};

		m_prefilteredCubemap = cubemap;
	}

	bool
	BindlessTextureSet::adoptSkyEnvironment (const std::shared_ptr< Vulkan::TextureInterface > & expectedEnvironment, const std::shared_ptr< Vulkan::TextureInterface > & environment, const std::shared_ptr< Vulkan::TextureInterface > & irradiance, const std::shared_ptr< Vulkan::TextureInterface > & prefiltered) noexcept
	{
		const Base::MutexLock lock{m_access};

		/* Already adopted (the scene took the set first) is fine; another environment is not ours to replace. */
		if ( m_environmentCubemap != expectedEnvironment && m_environmentCubemap != environment )
		{
			return false;
		}

		m_environmentCubemap = environment;
		m_prefilteredCubemap = prefiltered;

		if ( m_irradianceCubemap != nullptr )
		{
			m_irradianceCubemap = irradiance;
		}

		return true;
	}

	BindlessTextureSet::Snapshot
	BindlessTextureSet::snapshot () const noexcept
	{
		const Base::MutexLock lock{m_access};

		Snapshot snap;
		snap.textures2D = m_textures2D;
		snap.texturesCube = m_texturesCube;
		snap.texturesCubeArray = m_texturesCubeArray;
		snap.textures3D = m_textures3D;
		snap.textures2DArray = m_textures2DArray;
		snap.environmentCubemap = m_environmentCubemap;
		snap.irradianceCubemap = m_irradianceCubemap;
		snap.prefilteredCubemap = m_prefilteredCubemap;

		return snap;
	}

	void
	BindlessTextureSet::clear () noexcept
	{
		const Base::MutexLock lock{m_access};

		m_textures2D.clear();
		m_texturesCube.clear();
		m_texturesCubeArray.clear();
		m_textures3D.clear();
		m_textures2DArray.clear();

		m_lookup2D.clear();
		m_lookupCube.clear();
		m_lookupCubeArray.clear();
		m_lookup3D.clear();
		m_lookup2DArray.clear();

		m_free2D = {};
		m_freeCube = {};
		m_freeCubeArray = {};
		m_free3D = {};
		m_free2DArray = {};

		m_next2D = m_firstDynamicSlot;
		m_nextCube = m_firstDynamicCubeSlot;
		m_nextCubeArray = m_firstDynamicSlot;
		m_next3D = 0;
		m_next2DArray = 0;

		m_environmentCubemap.reset();
	}
}
