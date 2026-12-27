/*
 * src/Graphics/StorageTexture3D.cpp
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

#include "StorageTexture3D.hpp"

/* STL inclusions. */
#include <functional>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Renderer.hpp"
#include "Tracer.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/ImageView.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/Sampler.hpp"

/* Forward declarations. */
namespace EmEn
{
	class Settings;
}

namespace EmEn::Graphics
{
	using namespace Vulkan;

	StorageTexture3D::StorageTexture3D (std::string name, VkExtent3D extent, VkFormat format, VkImageUsageFlags moreUsage) noexcept
		: m_name{std::move(name)},
		m_extent{extent},
		m_format{format},
		m_moreUsage{moreUsage}
	{

	}

	bool
	StorageTexture3D::create (Renderer & renderer) noexcept
	{
		if ( this->isCreated() )
		{
			return true;
		}

		m_image = std::make_shared< Image >(
			renderer.device(),
			VK_IMAGE_TYPE_3D,
			m_format,
			m_extent,
			VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | m_moreUsage,
			0,
			1,
			1
		);
		m_image->setIdentifier(ClassId, m_name, "Image");
		m_image->setMemoryFamily(Vulkan::MemoryFamily::EffectTarget, ClassId);

		if ( !m_image->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create the image of '" << m_name << "' !";

			return false;
		}

		const VkImageSubresourceRange range{
			.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
			.baseMipLevel = 0,
			.levelCount = 1,
			.baseArrayLayer = 0,
			.layerCount = 1
		};

		/* The same subresource, viewed twice: the sampled view and the storage view never alias a different range. */
		m_imageView = std::make_shared< ImageView >(m_image, VK_IMAGE_VIEW_TYPE_3D, range);
		m_imageView->setIdentifier(ClassId, m_name, "ImageView");

		m_storageView = std::make_shared< ImageView >(m_image, VK_IMAGE_VIEW_TYPE_3D, range);
		m_storageView->setIdentifier(ClassId, m_name, "StorageView");

		if ( !m_imageView->createOnHardware() || !m_storageView->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create the views of '" << m_name << "' !";

			return false;
		}

		/* A lookup table: linear between texels, clamped at its edges (its parametrisations never wrap). */
		m_sampler = renderer.getSampler("StorageTexture3DLinearClamp", [] (Settings &, VkSamplerCreateInfo & createInfo) {
			createInfo.magFilter = VK_FILTER_LINEAR;
			createInfo.minFilter = VK_FILTER_LINEAR;
			createInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
			createInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			createInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			createInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			createInfo.maxLod = 0.0F;
		});

		if ( m_sampler == nullptr )
		{
			TraceError{ClassId} << "Unable to get the sampler of '" << m_name << "' !";

			return false;
		}

		return true;
	}

	bool
	StorageTexture3D::setFormat (VkFormat format) noexcept
	{
		if ( this->isCreated() )
		{
			TraceError{ClassId} << "The format of '" << m_name << "' cannot change once it is created !";

			return false;
		}

		m_format = format;

		return true;
	}

	void
	StorageTexture3D::destroy () noexcept
	{
		/* NOTE: The sampler comes from the renderer's shared cache; only release our reference. */
		m_sampler.reset();
		m_storageView.reset();
		m_imageView.reset();
		m_image.reset();
	}

	bool
	StorageTexture3D::isCreated () const noexcept
	{
		return m_image != nullptr && m_image->isCreated() &&
			m_imageView != nullptr && m_imageView->isCreated() &&
			m_storageView != nullptr && m_storageView->isCreated() &&
			m_sampler != nullptr && m_sampler->isCreated();
	}
}
