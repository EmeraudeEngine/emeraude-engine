/*
 * src/Graphics/TextureResource/Texture1D.cpp
 * This file is part of Emeraude-Engine
 *
 * Copyright (C) 2010-2026 - SÃ©bastien LÃ©on Claude Christian BÃ©melmans "LondNoir" <londnoir@gmail.com>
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

#include "Texture1D.hpp"

/* STL inclusions. */
#include <algorithm>
#include <functional>
#include <optional>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/ImageResource.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/TextureCompressor.hpp"
#include "Graphics/TextureResource/Texture2D.hpp"
#include "Logging/Severity.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "PixelFactory/Processor.hpp"
#include "PrimaryServices.hpp"
#include "Resources/Container.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "Tracer.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/ImageView.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/Sampler.hpp"

namespace EmEn::Graphics::TextureResource
{
	using namespace Base;
	using namespace Vulkan;

	bool
	Texture1D::isCreated () const noexcept
	{
		if ( m_image == nullptr || !m_image->isCreated() )
		{
			return false;
		}

		if ( m_imageView == nullptr || !m_imageView->isCreated() )
		{
			return false;
		}

		if ( m_sampler == nullptr || !m_sampler->isCreated() )
		{
			return false;
		}

		return true;
	}

	bool
	Texture1D::createTexture (Renderer & renderer, const std::stop_token & /*stopToken*/) noexcept
	{
		/* NOTE: The upload reads the pixels: they stay resident until it ends, a released copy
		 * is reloaded first (docs/subsystems/resources/03 § CPU Copies). */
		const auto localDataLease = m_localData->acquireLocalData();

		if ( !localDataLease.isValid() )
		{
			TraceError{ClassId} << "The pixels of texture '" << this->name() << "' could not come back (their released CPU copy failed to reload) !";

			return false;
		}

		if ( !this->validateTexture(m_localData->data()) )
		{
			return false;
		}

		auto & settings = renderer.primaryServices().settings();

		const auto mipLevels = std::min(
			Image::getMIPLevels(m_localData->width(), 1),
			settings.getOrSetDefault< uint32_t >(GraphicsTextureMipMappingLevelsKey, DefaultGraphicsTextureMipMappingLevels)
		);

		/* NOTE: A one-channel colour (a grey-scale sRGB gradient) needs R8_SRGB, optional in Vulkan: without it, its RGBA
		 * expansion is uploaded (graphics § 39, D8 step 2). */
		std::optional< PixelFactory::Pixmap< uint8_t > > expanded;

		if ( this->isSRGB() && m_localData->data().colorCount() == 1 && !Texture2D::supportsGreyScaleColour(renderer) )
		{
			expanded.emplace(PixelFactory::Processor< uint8_t >::toRGBA(m_localData->data()));
		}

		const auto & uploaded = expanded.has_value() ? *expanded : m_localData->data();

		/* Create a Vulkan image. */
		m_image = std::make_shared< Vulkan::Image >(
			renderer.device(),
			VK_IMAGE_TYPE_1D,
			Image::getFormat< uint8_t >(uploaded.colorCount(), this->isSRGB()),
			VkExtent3D{m_localData->width(), 1U, 1U},
			VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
			0,
			mipLevels
		);
		m_image->setIdentifier(ClassId, this->name(), "Image");
		m_image->setMemoryFamily(Vulkan::MemoryFamily::Texture, ClassId);

		if ( !(expanded.has_value() ? m_image->create(renderer.transferManager(), *expanded) : m_image->create(renderer.transferManager(), m_localData)) )
		{
			Tracer::error(ClassId, "Unable to create an image !");

			m_image.reset();

			return false;
		}

		/* Create a Vulkan image view. */
		m_imageView = std::make_shared< ImageView >(
			m_image,
			VK_IMAGE_VIEW_TYPE_1D,
			VkImageSubresourceRange{
				.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
				.baseMipLevel = 0,
				.levelCount = m_image->createInfo().mipLevels,
				.baseArrayLayer = 0,
				.layerCount = m_image->createInfo().arrayLayers
			},
			/* NOTE: A one-channel (grey-scale) image broadcasts its R, as Texture2D does (graphics § 39, D8). */
			TextureCompressor::componentMapping(m_image->createInfo().format)
		);
		m_imageView->setIdentifier(ClassId, this->name(), "ImageView");

		if ( !m_imageView->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create an image view !");

			return false;
		}

		/* Get a Vulkan sampler. */
		m_sampler = renderer.getSampler("Texture1D", [] (Settings & samplerSettings, VkSamplerCreateInfo & createInfo) {
			const auto magFilter = samplerSettings.getOrSetDefault< std::string >(GraphicsTextureMagFilteringKey, DefaultGraphicsTextureFiltering);
			const auto minFilter = samplerSettings.getOrSetDefault< std::string >(GraphicsTextureMinFilteringKey, DefaultGraphicsTextureFiltering);
			const auto mipmapMode = samplerSettings.getOrSetDefault< std::string >(GraphicsTextureMipFilteringKey, DefaultGraphicsTextureFiltering);
			const auto maxLodLevels = samplerSettings.getOrSetDefault< float >(GraphicsTextureMipMappingLevelsKey, DefaultGraphicsTextureMipMappingLevels);

			//createInfo.flags = 0;
			createInfo.magFilter = magFilter == "linear" ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
			createInfo.minFilter = minFilter == "linear" ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
			createInfo.mipmapMode = mipmapMode == "linear" ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
			//createInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
			//createInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
			//createInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
			//createInfo.mipLodBias = 0.0F;
			createInfo.anisotropyEnable = VK_FALSE; /* NOTE: Anisotropy is not supported for 1D textures. */
			createInfo.maxAnisotropy = 1.0F;
			//createInfo.compareEnable = VK_FALSE;
			//createInfo.compareOp = VK_COMPARE_OP_ALWAYS;
			//createInfo.minLod = 0.0F;
			createInfo.maxLod = maxLodLevels > 0.0F ? maxLodLevels : VK_LOD_CLAMP_NONE;
			//createInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
			//createInfo.unnormalizedCoordinates = VK_FALSE;
		});

		if ( m_sampler == nullptr )
		{
			Tracer::error(ClassId, "Unable to get a sampler !");

			return false;
		}

		/* The upload consumed the pixels: their CPU copy may be released. */
		m_localData->markLocalDataReleasable();

		return true;
	}

	bool
	Texture1D::destroyTexture () noexcept
	{
		if ( m_image != nullptr )
		{
			m_image->destroyFromHardware();
			m_image.reset();
		}

		if ( m_imageView != nullptr )
		{
			m_imageView->destroyFromHardware();
			m_imageView.reset();
		}

		/* NOTE: The sampler comes from the renderer's shared sampler cache (Renderer::getSampler) and is
		 * shared by every texture of this kind. Only release our reference here — destroying it from
		 * hardware would kill it for all other textures still using it (dangling bindless descriptors,
		 * "vkDestroySampler ... in use"). The cache owns it and destroys it at renderer shutdown. */
		m_sampler.reset();

		return true;
	}

	bool
	Texture1D::isGrayScale () const noexcept
	{
		if ( !this->isLoaded() )
		{
			return false;
		}

		return m_localData->isGrayScale();
	}

	PixelFactory::Color< float >
	Texture1D::averageColor () const noexcept
	{
		if ( !this->isLoaded() )
		{
			return PixelFactory::Black;
		}

		return m_localData->averageColor();
	}

	bool
	Texture1D::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		m_localData = this->serviceProvider().container< ImageResource >()->getDefaultResource();

		if ( !this->addDependency(m_localData) )
		{
			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(true);
	}

	bool
	Texture1D::load (const std::filesystem::path & filepath) noexcept
	{
		return this->load(this->serviceProvider().container< ImageResource >()->getResource(
			ResourceTrait::getResourceNameFromFilepath(filepath, "Images"),
			true)
		);
	}

	bool
	Texture1D::load (const Json::Value & /*data*/) noexcept
	{
		/* NOTE: This resource has no local store,
		 * so this method won't be called from a resource container! */
		Tracer::error(ClassId, "This type of resource is not intended to be loaded this way !");

		return false;
	}

	bool
	Texture1D::load (const std::shared_ptr< ImageResource > & imageResource) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( imageResource == nullptr )
		{
			Tracer::error(ClassId, "The image resource is an empty smart pointer !");

			return this->setLoadSuccess(false);
		}

		m_localData = imageResource;

		if ( !this->addDependency(m_localData) )
		{
			TraceError{ClassId} << "Unable to add the image '" << imageResource->name() << "' as dependency !";

			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(true);
	}

	bool
	Texture1D::onDependencyFailed (const ResourceTrait & dependency) noexcept
	{
		return this->takeDefaultData(m_localData, dependency);
	}
}
