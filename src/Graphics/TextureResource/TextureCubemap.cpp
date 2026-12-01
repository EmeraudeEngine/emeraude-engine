/*
 * src/Graphics/TextureResource/TextureCubemap.cpp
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

#include "TextureCubemap.hpp"

/* STL inclusions. */
#include <functional>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/CubemapResource.hpp"
#include "Graphics/Photometry.hpp"
#include "Graphics/Types.hpp"
#include "Logging/Severity.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "Resources/Container.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "Tracer.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/Sampler.hpp"

/* Local inclusions. */
#include "Graphics/Renderer.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/ImageView.hpp"

namespace EmEn::Graphics::TextureResource
{
	using namespace Base;
	using namespace Vulkan;

	bool
	TextureCubemap::isCreated () const noexcept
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
	TextureCubemap::createTexture (Renderer & renderer, const std::stop_token & /*stopToken*/) noexcept
	{
		/* NOTE: The upload reads the faces: they stay resident until it ends, a released copy
		 * is reloaded first (docs/subsystems/resources/03 § CPU Copies). */
		const auto localDataLease = m_localData->acquireLocalData();

		if ( !localDataLease.isValid() )
		{
			TraceError{ClassId} << "The faces of texture '" << this->name() << "' could not come back (their released CPU copy failed to reload) !";

			return false;
		}

		/* NOTE: HDR faces are raw RGBA16F texels, the LDR pixmap validation does not apply. */
		if ( !m_localData->isHDR() )
		{
			for ( const auto & pixmap: m_localData->faces() )
			{
				if ( !this->validateTexture(pixmap) )
				{
					return false;
				}
			}
		}

		/* NOTE: Environment cubemaps always get their full mip chain, regardless of the global
		 * texture mip setting: the IBL prefiltering samples the source chain by solid-angle
		 * ratio (filtered importance sampling), and roughness-driven textureLod() reads need
		 * real mip content. The memory cost is +33% on a handful of cubemaps. */
		const auto mipLevels = Image::getMIPLevels(m_localData->cubeSize(), m_localData->cubeSize());

		/* NOTE: An HDR cubemap is RGBA16F — the guaranteed-filterable HDR format, half the
		 * memory of RGBA32F — and is inherently linear (no sRGB variant exists or is needed). */
		const auto format = m_localData->isHDR()
			? VK_FORMAT_R16G16B16A16_SFLOAT
			: Image::getFormat< uint8_t >(m_localData->data(0).colorCount(), this->isSRGB());

		/* Create a Vulkan image. */
		m_image = std::make_shared< Vulkan::Image >(
			renderer.device(),
			VK_IMAGE_TYPE_2D,
			format,
			VkExtent3D{m_localData->cubeSize(), m_localData->cubeSize(), 1U},
			VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
			VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT,
			mipLevels,
			static_cast< uint32_t >(CubemapFaceCount) /* 6 */
		);
		m_image->setIdentifier(ClassId, this->name(), "Image");
		m_image->setMemoryFamily(Vulkan::MemoryFamily::Texture, ClassId);

		if ( !m_image->create(renderer.transferManager(), m_localData) )
		{
			Tracer::error(ClassId, "Unable to create an image !");

			m_image.reset();

			return false;
		}

		/* Create a Vulkan image view. */
		m_imageView = std::make_shared< ImageView >(
			m_image,
			VK_IMAGE_VIEW_TYPE_CUBE,
			VkImageSubresourceRange{
				.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
				.baseMipLevel = 0,
				.levelCount = m_image->createInfo().mipLevels,
				.baseArrayLayer = 0,
				.layerCount = m_image->createInfo().arrayLayers
			}
		);
		m_imageView->setIdentifier(ClassId, this->name(), "ImageView");

		if ( !m_imageView->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create an image view !");

			return false;
		}

		/* Get a Vulkan sampler. */
		m_sampler = renderer.getSampler("Cubemap", [] (Settings & settings, VkSamplerCreateInfo & createInfo) {
			const auto magFilter = settings.getOrSetDefault< std::string >(GraphicsTextureMagFilteringKey, DefaultGraphicsTextureFiltering);
			const auto minFilter = settings.getOrSetDefault< std::string >(GraphicsTextureMinFilteringKey, DefaultGraphicsTextureFiltering);
			const auto mipmapMode = settings.getOrSetDefault< std::string >(GraphicsTextureMipFilteringKey, DefaultGraphicsTextureFiltering);
			const auto anisotropyLevels = settings.getOrSetDefault< float >(GraphicsTextureAnisotropyLevelsKey, DefaultGraphicsTextureAnisotropy);

			// FIXME: Check to enable "VK_EXT_non_seamless_cube_map" extension
			//createInfo.flags = VK_SAMPLER_CREATE_NON_SEAMLESS_CUBE_MAP_BIT_EXT;
			createInfo.magFilter = magFilter == "linear" ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
			createInfo.minFilter = minFilter == "linear" ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
			createInfo.mipmapMode = mipmapMode == "linear" ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
			//createInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
			//createInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
			//createInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
			//createInfo.mipLodBias = 0.0F;
			createInfo.anisotropyEnable = anisotropyLevels > 1.0F ? VK_TRUE : VK_FALSE;
			createInfo.maxAnisotropy = anisotropyLevels;
			//createInfo.compareEnable = VK_FALSE;
			//createInfo.compareOp = VK_COMPARE_OP_ALWAYS;
			//createInfo.minLod = 0.0F;
			/* NOTE: Cubemaps carry their full mip chain (see above) — never clamp the LOD
			 * here, the old clamp to the global mip setting silenced every mip of the chain. */
			createInfo.maxLod = VK_LOD_CLAMP_NONE;
			//createInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
			//createInfo.unnormalizedCoordinates = VK_FALSE;
		});

		if ( m_sampler == nullptr )
		{
			Tracer::error(ClassId, "Unable to get a sampler !");

			return false;
		}

		/* The upload consumed the faces: their CPU copy may be released. */
		m_localData->markLocalDataReleasable();

		return true;
	}

	bool
	TextureCubemap::destroyTexture () noexcept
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
	TextureCubemap::isGrayScale () const noexcept
	{
		if ( !this->isLoaded() )
		{
			return false;
		}

		return m_localData->isGrayScale();
	}

	PixelFactory::Color< float >
	TextureCubemap::averageColor () const noexcept
	{
		if ( !this->isLoaded() )
		{
			return PixelFactory::Black;
		}

		return m_localData->averageColor();
	}

	float
	TextureCubemap::hemisphereIlluminanceFactor () const noexcept
	{
		if ( !this->isLoaded() || m_localData == nullptr )
		{
			return Photometry::UniformDomeIlluminanceFactor;
		}

		return m_localData->hemisphereIlluminanceFactor();
	}

	bool
	TextureCubemap::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		m_localData = this->serviceProvider().container< CubemapResource >()->getDefaultResource();

		if ( !this->addDependency(m_localData) )
		{
			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(true);
	}

	bool
	TextureCubemap::load (const std::filesystem::path & filepath) noexcept
	{
		return this->load(this->serviceProvider().container< CubemapResource >()->getResource(
			ResourceTrait::getResourceNameFromFilepath(filepath, "Cubemaps"),
			true)
		);
	}

	bool
	TextureCubemap::load (const Json::Value & /*data*/) noexcept
	{
		/* NOTE: This resource has no local store,
		 * so this method won't be called from a resource container! */
		Tracer::error(ClassId, "This type of resource is not intended to be loaded this way !");

		return false;
	}

	bool
	TextureCubemap::load (const std::shared_ptr< CubemapResource > & cubemapResource) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( cubemapResource == nullptr )
		{
			Tracer::error(ClassId, "The cubemap resource is an empty smart pointer !");

			return this->setLoadSuccess(false);
		}

		m_localData = cubemapResource;

		if ( !this->addDependency(m_localData) )
		{
			TraceError{ClassId} << "Unable to add the cubemap '" << cubemapResource->name() << "' as dependency !";

			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(true);
	}

	bool
	TextureCubemap::onDependencyFailed (const ResourceTrait & dependency) noexcept
	{
		return this->takeDefaultData(m_localData, dependency);
	}
}
