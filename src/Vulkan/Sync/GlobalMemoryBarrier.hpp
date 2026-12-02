/*
 * src/Vulkan/Sync/GlobalMemoryBarrier.hpp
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

/* Local inclusions for inheritances. */
#include "Vulkan/AbstractObject.hpp"

namespace EmEn::Vulkan::Sync
{
	/**
	 * @brief The global memory barrier class (VkMemoryBarrier). This is used for synchronize command buffers.
	 * @note Named after the specification's "global memory barrier", and NOT "MemoryBarrier": winnt.h defines a macro
	 * of that name (`#define MemoryBarrier __faststorefence`), so a consumer whose translation unit includes
	 * windows.h first saw another class name than the engine library and could not link. See docs/caution-points.md.
	 * @extends EmEn::Vulkan::AbstractObject This is a sample Vulkan structure.
	 */
	class EMEN_API GlobalMemoryBarrier final : public AbstractObject
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"VulkanGlobalMemoryBarrier"};

			/**
			 * @brief Constructs a memory barrier.
			 * @param srcAccessMask A bitmask of VkAccessFlagBits specifying a source access mask.
			 * @param dstAccessMask A bitmask of VkAccessFlagBits specifying a destination access mask.
			 */
			GlobalMemoryBarrier (VkAccessFlags srcAccessMask, VkAccessFlags dstAccessMask) noexcept
			{
				m_barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
				m_barrier.pNext = nullptr;
				m_barrier.srcAccessMask = srcAccessMask;
				m_barrier.dstAccessMask = dstAccessMask;

				this->setCreated();
			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			GlobalMemoryBarrier (const GlobalMemoryBarrier & copy) noexcept = default;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			GlobalMemoryBarrier (GlobalMemoryBarrier && copy) noexcept = default;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 */
			GlobalMemoryBarrier & operator= (const GlobalMemoryBarrier & copy) noexcept = default;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 */
			GlobalMemoryBarrier & operator= (GlobalMemoryBarrier && copy) noexcept = default;

			/**
			 * @brief Destructs the memory barrier.
			 */
			~GlobalMemoryBarrier () override
			{
				this->setDestroyed();
			}

			/**
			 * @brief Returns a reference to the memory barrier vulkan structure.
			 * @return const VkMemoryBarrier &
			 */
			[[nodiscard]]
			const VkMemoryBarrier &
			get () const noexcept
			{
				return m_barrier;
			}

		private:

			VkMemoryBarrier m_barrier{};
	};
}
