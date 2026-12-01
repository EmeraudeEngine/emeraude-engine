/*
 * src/Vulkan/IndexBufferObject.cpp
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

#include "IndexBufferObject.hpp"

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "Device.hpp"
#include "Vulkan/Buffer.hpp"
#include "Vulkan/MemoryFamily.hpp"

namespace EmEn::Vulkan
{
	IndexBufferObject::IndexBufferObject (const std::shared_ptr< Device > & device, uint32_t indexCount) noexcept
		: Buffer{
			device,
			0,
			indexCount * sizeof(uint32_t),
			/* NOTE: TRANSFER_SRC: a released CPU copy is rebuilt from this buffer (Resources § CPU Copies, readback). */
			VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | (device->rayTracingEnabled() ? (VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR) : 0U),
			false
		},
		m_indexCount{indexCount}
	{
		this->setMemoryFamily(MemoryFamily::Geometry, ClassId);

	}
}
