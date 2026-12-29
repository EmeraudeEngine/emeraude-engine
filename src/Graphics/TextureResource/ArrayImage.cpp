/*
 * src/Graphics/TextureResource/ArrayImage.cpp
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

#include "ArrayImage.hpp"

/* STL inclusions. */
#include <algorithm>
#include <atomic>
#include <optional>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/MipChain.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/TextureCache.hpp"
#include "Graphics/TextureCompressor.hpp"
#include "Graphics/TextureResource/Texture2D.hpp"
#include "PixelFactory/Processor.hpp"
#include "PixelFactory/Types.hpp"
#include "PrimaryServices.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "ThreadPool.hpp"
#include "Tracer.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/ImageView.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/PhysicalDevice.hpp"

namespace EmEn::Graphics::TextureResource::ArrayImage
{
	using namespace Base;
	using namespace Vulkan;

	namespace
	{
		/** @brief What the block-compressed path did. */
		enum class CompressionOutcome : uint8_t
		{
			/** @brief The block-compressed image is created. */
			Created,
			/** @brief A slice failed to compress, or the upload failed: the caller falls back to the uncompressed path. */
			Failed,
			/** @brief The load's stop was requested: nothing is created, the caller gives up (no fallback). */
			Stopped
		};

		/**
		 * @brief Checks the rules of a description (Description::slices).
		 * @param description The description.
		 * @return bool False, with an error, on the first broken rule.
		 */
		[[nodiscard]]
		bool
		checkDescription (const Description & description) noexcept
		{
			if ( description.classId == nullptr )
			{
				Tracer::error("ArrayImage", "An array image without the class identifier of its texture !");

				return false;
			}

			if ( description.slices.empty() )
			{
				TraceError{description.classId} << "The array texture '" << description.name << "' has no slice !";

				return false;
			}

			if ( !std::in_range< uint32_t >(description.slices.size()) )
			{
				TraceError{description.classId} << "The array texture '" << description.name << "' has too many slices (" << description.slices.size() << ") !";

				return false;
			}

			const auto * first = description.slices.front();

			for ( size_t index = 0; index < description.slices.size(); ++index )
			{
				const auto * slice = description.slices[index];

				if ( slice == nullptr || !slice->isValid() )
				{
					TraceError{description.classId} << "The slice " << index << " of the array texture '" << description.name << "' is empty !";

					return false;
				}

				/* NOTE: What the two upload paths take (TextureCompressor::compress(), MipChain::build()). */
				if ( slice->colorCount() != 4 && slice->colorCount() != 1 )
				{
					TraceError{description.classId} <<
						"The slice " << index << " of the array texture '" << description.name << "' has " << slice->colorCount() <<
						" channel(s), an array texture takes 4 (RGBA) or 1 (grey-scale) !";

					return false;
				}

				/* NOTE: The image takes its extent and its format from the slice 0, and every chain is uploaded as that. */
				if ( slice->width() != first->width() || slice->height() != first->height() || slice->colorCount() != first->colorCount() )
				{
					TraceError{description.classId} <<
						"The slice " << index << " of the array texture '" << description.name << "' is " << slice->width() << 'x' << slice->height() <<
						" with " << slice->colorCount() << " channel(s) but the slice 0 is " << first->width() << 'x' << first->height() <<
						" with " << first->colorCount() << " !";

					return false;
				}
			}

			return true;
		}

		/**
		 * @brief Creates the image block-compressed.
		 * @pre checkDescription(description).
		 * @param renderer A reference to the renderer.
		 * @param description What the image is made from.
		 * @param name The name of the texture resource, as a string.
		 * @param mipLevels The count of levels of each slice.
		 * @param stopToken The stop of the load.
		 * @param image The image, written when Created is answered.
		 * @return CompressionOutcome
		 */
		[[nodiscard]]
		CompressionOutcome
		createCompressed (Renderer & renderer, const Description & description, const std::string & name, uint32_t mipLevels, const std::stop_token & stopToken, std::shared_ptr< Image > & image) noexcept
		{
			const auto slices = description.slices;
			const auto layerCount = static_cast< uint32_t >(slices.size());

			/* NOTE: One format for every layer of the array (graphics § 39, D8): BC5 for a normal map; BC4 only when EVERY
			 * slice is an opaque grey map; BC7 otherwise. */
			auto blockFormat = TextureCompressor::selectFormat(*slices.front(), description.sRGB, description.normalMap);

			if ( blockFormat == BlockFormat::BC4 && !std::ranges::all_of(slices, [] (const auto * slice) { return TextureCompressor::isOpaqueGrey(*slice); }) )
			{
				blockFormat = BlockFormat::BC7;
			}

			/* NOTE: Each slice through the texture cache (its pixels are its key): compressed once, read back afterwards. The
			 * slices are independent: encoded in parallel, each one into its own slot; a worker checks the stop before each
			 * slice it takes. The lambda runs only inside parallelFor(), which returns when every slice is done: the
			 * references it captures outlive it. */
			std::vector< std::vector< CompressedMipLevel > > chains(slices.size());
			std::atomic_bool stopped{false};

			const auto encodeSlice = [&] (size_t index) noexcept {
				if ( stopped.load(std::memory_order_relaxed) )
				{
					return;
				}

				if ( stopToken.stop_requested() )
				{
					stopped.store(true, std::memory_order_relaxed);

					return;
				}

				/* NOTE: index < slices.size() == chains.size() (parallelFor()'s range). */
				chains[index] = renderer.textureCache().getOrCompress(name + "#layer" + std::to_string(index), *slices[index], mipLevels, blockFormat, description.sRGB, description.dataAlpha, stopToken);
			};

			if ( const auto threadPool = renderer.primaryServices().threadPool(); threadPool != nullptr )
			{
				threadPool->parallelFor(size_t{0}, slices.size(), encodeSlice);
			}
			else
			{
				for ( size_t index = 0; index < slices.size(); ++index )
				{
					encodeSlice(index);
				}
			}

			/* NOTE: The stop wins over a failure: nothing is published, and no fallback runs. A stop that came during a slice's
			 * compression emptied that slice (TextureCompressor::compress()): checked again here. */
			if ( stopped.load(std::memory_order_relaxed) || stopToken.stop_requested() )
			{
				return CompressionOutcome::Stopped;
			}

			for ( size_t index = 0; index < chains.size(); ++index )
			{
				if ( chains[index].empty() || chains[index].size() != chains.front().size() )
				{
					TraceWarning{description.classId} << to_cstring(blockFormat) << " compression failed for the slice " << index << " of '" << name << "', falling back to uncompressed.";

					return CompressionOutcome::Failed;
				}
			}

			/* NOTE: Layer-major: the chain of the slice 0, then the slice 1's… (Vulkan::Image::createFromMipChain()). */
			std::vector< Image::MipLevelData > mipDescs;
			mipDescs.reserve(chains.size() * chains.front().size());

			for ( const auto & chain : chains )
			{
				for ( const auto & mip : chain )
				{
					mipDescs.push_back({.data = mip.data.data(), .size = static_cast< uint32_t >(mip.data.size()), .width = mip.width, .height = mip.height});
				}
			}

			auto created = std::make_shared< Image >(
				renderer.device(),
				VK_IMAGE_TYPE_2D,
				TextureCompressor::vulkanFormat(blockFormat, description.sRGB),
				VkExtent3D{slices.front()->width(), slices.front()->height(), 1U},
				VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
				0,
				static_cast< uint32_t >(chains.front().size()),
				layerCount
			);
			created->setIdentifier(description.classId, name, "Image");
			created->setMemoryFamily(MemoryFamily::Texture, description.classId);

			if ( !created->createFromMipChain(renderer.transferManager(), mipDescs, layerCount) )
			{
				TraceWarning{description.classId} << to_cstring(blockFormat) << " upload failed for '" << name << "', falling back to uncompressed.";

				return CompressionOutcome::Failed;
			}

			image = std::move(created);

			return CompressionOutcome::Created;
		}

		/**
		 * @brief Creates the image uncompressed.
		 * @pre checkDescription(description).
		 * @param renderer A reference to the renderer.
		 * @param description What the image is made from.
		 * @param name The name of the texture resource, as a string.
		 * @param mipLevels The count of levels of each slice.
		 * @param stopToken The stop of the load.
		 * @return std::shared_ptr< Image > Null on a stop or a failure (logged).
		 */
		[[nodiscard]]
		std::shared_ptr< Image >
		createUncompressed (Renderer & renderer, const Description & description, const std::string & name, uint32_t mipLevels, const std::stop_token & stopToken) noexcept
		{
			const auto slices = description.slices;
			const auto layerCount = static_cast< uint32_t >(slices.size());

			/* NOTE: The compressed path's chain, built on the CPU for every slice (MipChain::build(), like Texture2D) and
			 * uploaded layer by layer, nothing blitted. One-channel colour slices (grey-scale sRGB images) need R8_SRGB,
			 * whose sampling is optional in Vulkan: without it every level is uploaded as its RGBA expansion. */
			const auto greyColourSupported = !description.sRGB || Texture2D::supportsGreyScaleColour(renderer);
			/* NOTE: Slices grey and opaque by their CONTENT but stored in RGB(A) go up as one channel when EVERY slice is
			 * (the BC path's BC4 rule, Texture2D's uncompressed path; owner, 2026-10-21). */
			const auto reduceToGrey = slices.front()->colorCount() == 4 && !description.normalMap && greyColourSupported &&
				std::ranges::all_of(slices, [] (const auto * slice) { return TextureCompressor::isOpaqueGrey(*slice); });
			const auto expandGreyColour = slices.front()->colorCount() == 1 && !greyColourSupported;
			const MipChain::Treatment treatment{
				.sRGB = description.sRGB,
				.normalMap = description.normalMap,
				.alpha = !description.normalMap && !description.dataAlpha
			};

			/* NOTE: Layer-major: the chain of the slice 0, then the slice 1's… (Vulkan::Image::createFromMipChain()). */
			std::vector< PixelFactory::Pixmap< uint8_t > > levels;
			levels.reserve(slices.size() * mipLevels);

			for ( const auto * slice : slices )
			{
				/* NOTE: The load's stop, checked before each slice's chain. */
				if ( stopToken.stop_requested() )
				{
					return nullptr;
				}

				std::optional< PixelFactory::Pixmap< uint8_t > > grey;

				if ( reduceToGrey )
				{
					grey.emplace(PixelFactory::Processor< uint8_t >::extractChannel(*slice, PixelFactory::Channel::Red));
				}

				const auto chainBuilt = MipChain::build(grey.has_value() ? *grey : *slice, mipLevels, treatment, [&levels, expandGreyColour] (uint32_t /*level*/, const PixelFactory::Pixmap< uint8_t > & pixmap) {
					levels.emplace_back(expandGreyColour ? PixelFactory::Processor< uint8_t >::toRGBA(pixmap) : pixmap);

					return true;
				});

				if ( !chainBuilt )
				{
					TraceError{description.classId} << "Unable to build the mip chain of a slice of the array texture '" << name << "' !";

					return nullptr;
				}
			}

			if ( levels.empty() )
			{
				TraceError{description.classId} << "The array texture '" << name << "' has no level to upload !";

				return nullptr;
			}

			std::vector< Image::MipLevelData > mipDescs;
			mipDescs.reserve(levels.size());

			for ( const auto & level : levels )
			{
				/* NOTE: A level of 4 GiB or more does not fit the upload descriptor. */
				if ( !std::in_range< uint32_t >(level.data().size()) )
				{
					TraceError{description.classId} << "The array texture '" << name << "' is too large to upload (" << level.width() << "x" << level.height() << ") !";

					return nullptr;
				}

				mipDescs.push_back({.data = level.data().data(), .size = static_cast< uint32_t >(level.data().size()), .width = level.width(), .height = level.height()});
			}

			auto created = std::make_shared< Image >(
				renderer.device(),
				VK_IMAGE_TYPE_2D,
				Image::getFormat< uint8_t >(levels.front().colorCount(), description.sRGB),
				VkExtent3D{slices.front()->width(), slices.front()->height(), 1U},
				VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
				0,
				mipLevels,
				layerCount
			);
			created->setIdentifier(description.classId, name, "Image");
			created->setMemoryFamily(MemoryFamily::Texture, description.classId);

			if ( !created->createFromMipChain(renderer.transferManager(), mipDescs, layerCount) )
			{
				TraceError{description.classId} << "Unable to create the image of the array texture '" << name << "' !";

				return nullptr;
			}

			return created;
		}
	}

	std::shared_ptr< Image >
	create (Renderer & renderer, const Description & description, const std::stop_token & stopToken) noexcept
	{
		if ( !checkDescription(description) )
		{
			return nullptr;
		}

		const std::string name{description.name};

		/* ⚠️⚠️ A FULL mip chain, as Texture2D builds (2026-09-25): created with a single level, the animated water
		 * normal map of `water-world`/`terrain` was sampled at full resolution at every distance — the sea shimmered
		 * as noise past a few dozen metres, worse once the owner tiled it once per metre. EVERY layer carries its
		 * own chain, filtered on the CPU (MipChain::build(), graphics § 39 § The mip filter). */
		auto & settings = renderer.primaryServices().settings();

		const auto mipLevels = std::min(
			Image::getMIPLevels(description.slices.front()->width(), description.slices.front()->height()),
			settings.getOrSetDefault< uint32_t >(GraphicsTextureMipMappingLevelsKey, DefaultGraphicsTextureMipMappingLevels)
		);

		/* NOTE: Block-compressed on every BC-capable GPU, like Texture2D (graphics § 39), unless Core/Graphics/Texture/BlockCompression
		 * is off; RGBA8 otherwise, or when a slice fails. */
		const auto useBlockCompression = renderer.device()->physicalDevice()->featuresVK10().textureCompressionBC == VK_TRUE && settings.getOrSetDefault< bool >(GraphicsTextureBlockCompressionKey, DefaultGraphicsTextureBlockCompression);

		if ( useBlockCompression )
		{
			std::shared_ptr< Image > image;

			switch ( createCompressed(renderer, description, name, mipLevels, stopToken, image) )
			{
				case CompressionOutcome::Created :
					return image;

				/* NOTE: The load's stop: no fallback, nothing published (the load ends abandoned). */
				case CompressionOutcome::Stopped :
					return nullptr;

				case CompressionOutcome::Failed :
					break;
			}
		}

		return createUncompressed(renderer, description, name, mipLevels, stopToken);
	}

	std::shared_ptr< ImageView >
	createView (const std::shared_ptr< Image > & image, const char * classId, std::string_view name) noexcept
	{
		if ( image == nullptr || classId == nullptr )
		{
			Tracer::error("ArrayImage", "No image, or no class identifier, to create the view of an array texture !");

			return nullptr;
		}

		auto imageView = std::make_shared< ImageView >(
			image,
			VK_IMAGE_VIEW_TYPE_2D_ARRAY,
			VkImageSubresourceRange{
				.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
				.baseMipLevel = 0,
				.levelCount = image->createInfo().mipLevels,
				.baseArrayLayer = 0,
				.layerCount = image->createInfo().arrayLayers
			},
			/* NOTE: A one-channel image (BC4) broadcasts its R: the shaders read RGBA as from the source (D8). */
			TextureCompressor::componentMapping(image->createInfo().format)
		);
		imageView->setIdentifier(classId, std::string{name}, "ImageView");

		if ( !imageView->createOnHardware() )
		{
			TraceError{classId} << "Unable to create the image view of the array texture '" << name << "' !";

			return nullptr;
		}

		return imageView;
	}

	void
	configureSampler (Settings & settings, VkSamplerCreateInfo & createInfo) noexcept
	{
		const auto magFilter = settings.getOrSetDefault< std::string >(GraphicsTextureMagFilteringKey, DefaultGraphicsTextureFiltering);
		const auto minFilter = settings.getOrSetDefault< std::string >(GraphicsTextureMinFilteringKey, DefaultGraphicsTextureFiltering);
		const auto mipmapMode = settings.getOrSetDefault< std::string >(GraphicsTextureMipFilteringKey, DefaultGraphicsTextureFiltering);
		const auto maxLodLevels = settings.getOrSetDefault< float >(GraphicsTextureMipMappingLevelsKey, DefaultGraphicsTextureMipMappingLevels);
		const auto anisotropyLevels = settings.getOrSetDefault< float >(GraphicsTextureAnisotropyLevelsKey, DefaultGraphicsTextureAnisotropy);

		/* NOTE: Everything else keeps the default of the creation: repeat on the three axes, no comparison, no bias. */
		createInfo.magFilter = magFilter == "linear" ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
		createInfo.minFilter = minFilter == "linear" ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
		createInfo.mipmapMode = mipmapMode == "linear" ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
		createInfo.anisotropyEnable = anisotropyLevels > 1.0F ? VK_TRUE : VK_FALSE;
		createInfo.maxAnisotropy = anisotropyLevels;
		createInfo.maxLod = maxLodLevels > 0.0F ? maxLodLevels : VK_LOD_CLAMP_NONE;
	}
}
