/*
 * src/Graphics/TextureResource/AnimatedTexture2D.cpp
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

#include "AnimatedTexture2D.hpp"

/* STL inclusions. */
#include <algorithm>
#include <atomic>
#include <functional>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/MipChain.hpp"
#include "Graphics/MovieResource.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/TextureCache.hpp"
#include "Graphics/TextureCompressor.hpp"
#include "Graphics/TextureResource/Texture2D.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "PixelFactory/Processor.hpp"
#include "PixelFactory/Types.hpp"
#include "PrimaryServices.hpp"
#include "Resources/Container.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "ThreadPool.hpp"
#include "Tracer.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/ImageView.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/PhysicalDevice.hpp"
#include "Vulkan/Sampler.hpp"

namespace EmEn::Graphics::TextureResource
{
	using namespace Base;
	using namespace Vulkan;

	bool
	AnimatedTexture2D::isCreated () const noexcept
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

	AnimatedTexture2D::CompressionOutcome
	AnimatedTexture2D::createCompressedImage (Renderer & renderer, uint32_t mipLevels, const std::stop_token & stopToken) noexcept
	{
		const auto frameCount = m_localData->frameCount();

		/* NOTE: One format for every layer of the array (graphics § 39, D8): BC5 for a normal map; BC4 only when EVERY
		 * frame is an opaque grey map; BC7 otherwise. */
		auto blockFormat = BlockFormat::BC7;

		if ( !m_localData->frames().empty() )
		{
			blockFormat = TextureCompressor::selectFormat(m_localData->frames().front().pixmap(), this->isSRGB(), this->isNormalMap());

			if ( blockFormat == BlockFormat::BC4 && !std::ranges::all_of(m_localData->frames(), [] (const auto & frame) { return TextureCompressor::isOpaqueGrey(frame.pixmap()); }) )
			{
				blockFormat = BlockFormat::BC7;
			}
		}

		const auto & sourceFrames = m_localData->frames();

		if ( sourceFrames.empty() )
		{
			return CompressionOutcome::Failed;
		}

		/* NOTE: Each frame through the texture cache (its pixels are its key): compressed once, read back afterwards. The
		 * frames are independent: encoded in parallel, each one into its own slot; a worker checks the stop before each
		 * frame it takes. The lambda runs only inside parallelFor(), which returns when every frame is done: the
		 * references it captures outlive it. */
		std::vector< std::vector< CompressedMipLevel > > frames(sourceFrames.size());
		std::atomic_bool stopped{false};

		const auto encodeFrame = [&] (size_t index) noexcept {
			if ( stopped.load(std::memory_order_relaxed) )
			{
				return;
			}

			if ( stopToken.stop_requested() )
			{
				stopped.store(true, std::memory_order_relaxed);

				return;
			}

			/* NOTE: index < sourceFrames.size() == frames.size() (parallelFor()'s range). */
			frames[index] = renderer.textureCache().getOrCompress(this->name() + "#layer" + std::to_string(index), sourceFrames[index].pixmap(), mipLevels, blockFormat, this->isSRGB(), this->isDataAlpha(), stopToken);
		};

		if ( const auto threadPool = renderer.primaryServices().threadPool(); threadPool != nullptr )
		{
			threadPool->parallelFor(size_t{0}, sourceFrames.size(), encodeFrame);
		}
		else
		{
			for ( size_t index = 0; index < sourceFrames.size(); ++index )
			{
				encodeFrame(index);
			}
		}

		/* NOTE: The stop wins over a failure: nothing is published, and no fallback runs. A stop that came during a frame's
		 * compression emptied that frame (TextureCompressor::compress()): checked again here. */
		if ( stopped.load(std::memory_order_relaxed) || stopToken.stop_requested() )
		{
			return CompressionOutcome::Stopped;
		}

		for ( size_t index = 0; index < frames.size(); ++index )
		{
			if ( frames[index].empty() || frames[index].size() != frames.front().size() )
			{
				TraceWarning{ClassId} << to_cstring(blockFormat) << " compression failed for frame " << index << " of '" << this->name() << "', falling back to uncompressed.";

				return CompressionOutcome::Failed;
			}
		}

		/* NOTE: Layer-major: the chain of frame 0, then frame 1's… (Vulkan::Image::createFromMipChain()). */
		std::vector< Vulkan::Image::MipLevelData > mipDescs;
		mipDescs.reserve(frames.size() * frames.front().size());

		for ( const auto & frameMips : frames )
		{
			for ( const auto & mip : frameMips )
			{
				mipDescs.push_back({mip.data.data(), static_cast< uint32_t >(mip.data.size()), mip.width, mip.height});
			}
		}

		m_image = std::make_shared< Vulkan::Image >(
			renderer.device(),
			VK_IMAGE_TYPE_2D,
			TextureCompressor::vulkanFormat(blockFormat, this->isSRGB()),
			VkExtent3D{m_localData->width(), m_localData->height(), 1U},
			VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
			0,
			static_cast< uint32_t >(frames.front().size()),
			frameCount
		);
		m_image->setIdentifier(ClassId, this->name(), "Image");
		m_image->setMemoryFamily(Vulkan::MemoryFamily::Texture, ClassId);

		if ( !m_image->createFromMipChain(renderer.transferManager(), mipDescs, frameCount) )
		{
			TraceWarning{ClassId} << to_cstring(blockFormat) << " upload failed for '" << this->name() << "', falling back to uncompressed.";

			m_image.reset();

			return CompressionOutcome::Failed;
		}

		return CompressionOutcome::Created;
	}

	bool
	AnimatedTexture2D::createUncompressedImage (Renderer & renderer, uint32_t mipLevels, const std::stop_token & stopToken) noexcept
	{
		/* NOTE: The compressed path's chain, built on the CPU for every frame (MipChain::build(), like Texture2D) and
		 * uploaded layer by layer, nothing blitted. One-channel colour frames (grey-scale sRGB images) need R8_SRGB,
		 * whose sampling is optional in Vulkan: without it every level is uploaded as its RGBA expansion. */
		const auto greyColourSupported = !this->isSRGB() || Texture2D::supportsGreyScaleColour(renderer);
		/* NOTE: Frames grey and opaque by their CONTENT but stored in RGB(A) go up as one channel when EVERY frame is
		 * (the BC path's BC4 rule, Texture2D's uncompressed path; owner, 2026-10-21). */
		const auto reduceToGrey = m_localData->data(0).colorCount() == 4 && !this->isNormalMap() && greyColourSupported &&
			std::ranges::all_of(m_localData->frames(), [] (const auto & frame) { return TextureCompressor::isOpaqueGrey(frame.pixmap()); });
		const auto expandGreyColour = m_localData->data(0).colorCount() == 1 && !greyColourSupported;
		const MipChain::Treatment treatment{
			.sRGB = this->isSRGB(),
			.normalMap = this->isNormalMap(),
			.alpha = !this->isNormalMap() && !this->isDataAlpha()
		};

		/* NOTE: Layer-major: the chain of frame 0, then frame 1's… (Vulkan::Image::createFromMipChain()). */
		std::vector< Base::PixelFactory::Pixmap< uint8_t > > levels;
		levels.reserve(static_cast< size_t >(m_localData->frameCount()) * mipLevels);

		for ( const auto & frame : m_localData->frames() )
		{
			/* NOTE: The load's stop, checked before each frame's chain. */
			if ( stopToken.stop_requested() )
			{
				return false;
			}

			std::optional< Base::PixelFactory::Pixmap< uint8_t > > grey;

			if ( reduceToGrey )
			{
				grey.emplace(Base::PixelFactory::Processor< uint8_t >::extractChannel(frame.pixmap(), Base::PixelFactory::Channel::Red));
			}

			const auto chainBuilt = MipChain::build(grey.has_value() ? *grey : frame.pixmap(), mipLevels, treatment, [&levels, expandGreyColour] (uint32_t /*level*/, const Base::PixelFactory::Pixmap< uint8_t > & pixmap) {
				levels.emplace_back(expandGreyColour ? Base::PixelFactory::Processor< uint8_t >::toRGBA(pixmap) : pixmap);

				return true;
			});

			if ( !chainBuilt )
			{
				TraceError{ClassId} << "Unable to build the mip chain of a frame of the animated texture '" << this->name() << "' !";

				return false;
			}
		}

		std::vector< Vulkan::Image::MipLevelData > mipDescs;
		mipDescs.reserve(levels.size());

		for ( const auto & level : levels )
		{
			/* NOTE: A level of 4 GiB or more does not fit the upload descriptor. */
			if ( !std::in_range< uint32_t >(level.data().size()) )
			{
				TraceError{ClassId} << "The animated texture '" << this->name() << "' is too large to upload (" << level.width() << "x" << level.height() << ") !";

				return false;
			}

			mipDescs.push_back({level.data().data(), static_cast< uint32_t >(level.data().size()), level.width(), level.height()});
		}

		/* Create a Vulkan image. */
		m_image = std::make_shared< Vulkan::Image >(
			renderer.device(),
			VK_IMAGE_TYPE_2D,
			Image::getFormat< uint8_t >(levels.front().colorCount(), this->isSRGB()),
			VkExtent3D{m_localData->width(), m_localData->height(), 1},
			VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
			0,
			mipLevels,
			m_localData->frameCount()
		);
		m_image->setIdentifier(ClassId, this->name(), "Image");
		m_image->setMemoryFamily(Vulkan::MemoryFamily::Texture, ClassId);

		if ( !m_image->createFromMipChain(renderer.transferManager(), mipDescs, m_localData->frameCount()) )
		{
			Tracer::error(ClassId, "Unable to create an image !");

			m_image.reset();

			return false;
		}

		return true;
	}

	bool
	AnimatedTexture2D::createTexture (Renderer & renderer, const std::stop_token & stopToken) noexcept
	{
		/* NOTE: The upload reads the images the movie's frames show: they stay resident until it ends, a released copy
		 * is reloaded first (docs/subsystems/resources/03 § CPU Copies). */
		std::vector< Resources::ResourceTrait::LocalDataLease > localDataLeases;

		if ( !m_localData->leaseFrameImages(localDataLeases) )
		{
			TraceError{ClassId} << "The images of animated texture '" << this->name() << "' are not resident (their CPU copy was released) !";

			return false;
		}

		for ( const auto & frame : m_localData->frames() )
		{
			if ( !this->validateTexture(frame.pixmap()) )
			{
				return false;
			}
		}

		/* ⚠️⚠️ A FULL mip chain, as Texture2D builds (2026-09-25): created with a single level, the animated water
		 * normal map of `water-world`/`terrain` was sampled at full resolution at every distance — the sea shimmered
		 * as noise past a few dozen metres, worse once the owner tiled it once per metre. EVERY layer carries its
		 * own chain, filtered on the CPU (MipChain::build(), graphics § 39 § The mip filter). */
		auto & settings = renderer.primaryServices().settings();

		const auto mipLevels = std::min(
			Image::getMIPLevels(m_localData->width(), m_localData->height()),
			settings.getOrSetDefault< uint32_t >(GraphicsTextureMipMappingLevelsKey, DefaultGraphicsTextureMipMappingLevels)
		);

		/* NOTE: Block-compressed on every BC-capable GPU, like Texture2D (graphics § 39), unless Core/Graphics/Texture/BlockCompression
		 * is off; RGBA8 otherwise, or when a frame fails. */
		const auto useBlockCompression = renderer.device()->physicalDevice()->featuresVK10().textureCompressionBC == VK_TRUE && settings.getOrSetDefault< bool >(GraphicsTextureBlockCompressionKey, DefaultGraphicsTextureBlockCompression);

		auto compressed = false;

		if ( useBlockCompression )
		{
			const auto outcome = this->createCompressedImage(renderer, mipLevels, stopToken);

			/* NOTE: The load's stop: no fallback, nothing published (the load ends abandoned). */
			if ( outcome == CompressionOutcome::Stopped )
			{
				return false;
			}

			compressed = outcome == CompressionOutcome::Created;
		}

		if ( !compressed && !this->createUncompressedImage(renderer, mipLevels, stopToken) )
		{
			return false;
		}

		/* Create a Vulkan image view. */
		m_imageView = std::make_shared< ImageView >(
			m_image,
			VK_IMAGE_VIEW_TYPE_2D_ARRAY,
			VkImageSubresourceRange{
				.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
				.baseMipLevel = 0,
				.levelCount = m_image->createInfo().mipLevels,
				.baseArrayLayer = 0,
				.layerCount = m_image->createInfo().arrayLayers
			},
			/* NOTE: A one-channel image (BC4) broadcasts its R: the shaders read RGBA as from the source (D8). */
			TextureCompressor::componentMapping(m_image->createInfo().format)
		);
		m_imageView->setIdentifier(ClassId, this->name(), "ImageView");

		if ( !m_imageView->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create an image view !");

			return false;
		}

		/* Pre-create one VK_IMAGE_VIEW_TYPE_2D view per layer so the RT bindless
		 * `sampler2D[]` descriptor can sample a single frame at a time. The main
		 * imageView (above) is a 2D_ARRAY view used by the rasterization path. */
		const auto layerCount = m_image->createInfo().arrayLayers;
		m_frame2DViews.reserve(layerCount);

		for ( uint32_t layer = 0; layer < layerCount; ++layer )
		{
			auto frameView = std::make_shared< ImageView >(
				m_image,
				VK_IMAGE_VIEW_TYPE_2D,
				VkImageSubresourceRange{
					.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
					.baseMipLevel = 0,
					.levelCount = m_image->createInfo().mipLevels,
					.baseArrayLayer = layer,
					.layerCount = 1
				},
				TextureCompressor::componentMapping(m_image->createInfo().format)
			);
			frameView->setIdentifier(ClassId, this->name() + "_Frame" + std::to_string(layer), "ImageView");

			if ( !frameView->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create per-frame 2D image view (layer " << layer << ") for '" << this->name() << "' !";

				return false;
			}

			m_frame2DViews.emplace_back(std::move(frameView));
		}

		/* Get a Vulkan sampler. */
		m_sampler = renderer.getSampler("AnimatedTexture2D", [] (Settings & samplerSettings, VkSamplerCreateInfo & createInfo) {
			const auto magFilter = samplerSettings.getOrSetDefault< std::string >(GraphicsTextureMagFilteringKey, DefaultGraphicsTextureFiltering);
			const auto minFilter = samplerSettings.getOrSetDefault< std::string >(GraphicsTextureMinFilteringKey, DefaultGraphicsTextureFiltering);
			const auto mipmapMode = samplerSettings.getOrSetDefault< std::string >(GraphicsTextureMipFilteringKey, DefaultGraphicsTextureFiltering);
			const auto maxLodLevels = samplerSettings.getOrSetDefault< float >(GraphicsTextureMipMappingLevelsKey, DefaultGraphicsTextureMipMappingLevels);
			const auto anisotropyLevels = samplerSettings.getOrSetDefault< float >(GraphicsTextureAnisotropyLevelsKey, DefaultGraphicsTextureAnisotropy);

			//createInfo.flags = 0;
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
			createInfo.maxLod = maxLodLevels > 0.0F ? maxLodLevels : VK_LOD_CLAMP_NONE;
			//createInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
			//createInfo.unnormalizedCoordinates = VK_FALSE;
		});

		if ( m_sampler == nullptr )
		{
			Tracer::error(ClassId, "Unable to get a sampler !");

			return false;
		}

		/* The upload consumed the images: their CPU copy may be released. */
		m_localData->markFrameImagesReleasable();

		return true;
	}

	bool
	AnimatedTexture2D::destroyTexture () noexcept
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

		for ( auto & frameView : m_frame2DViews )
		{
			if ( frameView != nullptr )
			{
				frameView->destroyFromHardware();
			}
		}
		m_frame2DViews.clear();

		/* NOTE: The sampler comes from the renderer's shared sampler cache (Renderer::getSampler) and is
		 * shared by every texture of this kind. Only release our reference here — destroying it from
		 * hardware would kill it for all other textures still using it (dangling bindless descriptors,
		 * "vkDestroySampler ... in use"). The cache owns it and destroys it at renderer shutdown. */
		m_sampler.reset();

		return true;
	}

	bool
	AnimatedTexture2D::isGrayScale () const noexcept
	{
		if ( !this->isLoaded() )
		{
			return false;
		}

		return m_localData->isGrayScale();
	}

	PixelFactory::Color< float >
	AnimatedTexture2D::averageColor () const noexcept
	{
		if ( !this->isLoaded() )
		{
			return PixelFactory::Black;
		}

		return m_localData->averageColor();
	}

	uint32_t
	AnimatedTexture2D::frameCount () const noexcept
	{
		if ( !this->isLoaded() )
		{
			return 0;
		}

		return m_localData->frameCount();
	}

	uint32_t
	AnimatedTexture2D::duration () const noexcept
	{
		if ( !this->isLoaded() )
		{
			return 0;
		}

		return m_localData->duration();
	}

	uint32_t
	AnimatedTexture2D::frameIndexAt (uint32_t sceneTime) const noexcept
	{
		if ( !this->isLoaded() )
		{
			return 0;
		}

		return m_localData->frameIndexAt(sceneTime);
	}

	bool
	AnimatedTexture2D::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		m_localData = this->serviceProvider().container< MovieResource >()->getDefaultResource();

		if ( !this->addDependency(m_localData) )
		{
			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(true);
	}

	bool
	AnimatedTexture2D::load (const std::filesystem::path & filepath) noexcept
	{
		/* Looking for a movie resource by extracting the resource name from the filepath.
		 * NOTE: The loading process is synchronous here. */
		const auto movieResource = this->serviceProvider().container< MovieResource >()->getResource(
			ResourceTrait::getResourceNameFromFilepath(filepath, "Movies"),
			false
		);

		return this->load(movieResource);
	}

	bool
	AnimatedTexture2D::load (const Json::Value & /*data*/) noexcept
	{
		/* NOTE: This resource has no local store,
		 * so this method won't be called from a resource container! */
		Tracer::warning(ClassId, "This type of resource is not intended to be loaded this way !");

		return false;
	}

	bool
	AnimatedTexture2D::load (const std::shared_ptr< MovieResource > & movieResource) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( movieResource == nullptr )
		{
			Tracer::error(ClassId, "The movie resource is an empty smart pointer !");

			return this->setLoadSuccess(false);
		}

		m_localData = movieResource;

		if ( !this->addDependency(m_localData) )
		{
			TraceError{ClassId} << "Unable to add the movie '" << movieResource->name() << "' as dependency !";

			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(true);
	}

	bool
	AnimatedTexture2D::onDependencyFailed (const ResourceTrait & dependency) noexcept
	{
		return this->takeDefaultData(m_localData, dependency);
	}
}
