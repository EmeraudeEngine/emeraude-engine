/*
 * src/Graphics/TextureResource/ArrayImage.hpp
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

#pragma once

/* STL inclusions. */
#include <cstdint>
#include <memory>
#include <span>
#include <stop_token>
#include <string_view>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for usages. */
#include "PixelFactory/Pixmap.hpp"

/* Forward declarations. */
namespace EmEn
{
	class Settings;

	namespace Graphics
	{
		class Renderer;
	}

	namespace Vulkan
	{
		class Image;
		class ImageView;
	}
}

/**
 * @brief What makes the image of a 2D array texture from its slices, for every texture resource which is one.
 * @note One place for it (owner, 2026-12-29): TextureResource::AnimatedTexture2D (the frames of a movie) and
 * TextureResource::Texture2DArray (the slices it is given) call the same functions, so a slice is filtered, compressed
 * and uploaded the same way whatever the array means.
 */
namespace EmEn::Graphics::TextureResource::ArrayImage
{
	/**
	 * @brief What an array image is made from.
	 * @note Nothing here is owned: the slices and the name outlive the call.
	 */
	struct Description final
	{
		/** @brief The class identifier of the texture resource: the tag of the traces and of the Vulkan objects' names. */
		const char * classId{nullptr};
		/** @brief The name of the texture resource: the names of the Vulkan objects, the label of the cache entries. */
		std::string_view name;
		/** @brief The slices, one per array layer, in the order of the layers. Every one valid, of the same width,
		 * height and channel count, four (RGBA) or one (grey-scale). */
		std::span< const Base::PixelFactory::Pixmap< uint8_t > * const > slices;
		/** @brief Whether the colour channels are sRGB-encoded (Abstract::isSRGB()). */
		bool sRGB{false};
		/** @brief Whether the slices are tangent-space normal maps (Abstract::isNormalMap()). */
		bool normalMap{false};
		/** @brief Whether the alpha is a fourth data channel and no opacity (Abstract::isDataAlpha()). */
		bool dataAlpha{false};
	};

	/**
	 * @brief Creates the image of a 2D array texture and uploads every slice with its own mip chain.
	 * @note Block-compressed on a BC-capable device unless Core/Graphics/Texture/BlockCompression is off: one format for
	 * every layer (BC5 for normal maps, BC4 only when EVERY slice is an opaque grey map, BC7 otherwise), each slice
	 * through the texture cache, the slices encoded in parallel. Uncompressed otherwise, or when a slice fails to
	 * compress: the same chain built on the CPU (MipChain::build()), nothing blitted. The count of levels is the full
	 * chain of the slices' size, capped by Core/Graphics/Texture/MipMappingLevels.
	 * @note A description which breaks its own rules (no slice, a null or invalid one, two sizes, a channel count other
	 * than 4 or 1) is refused with an error, always: this runs once per texture, on a resource pool thread.
	 * @param renderer A reference to the renderer.
	 * @param description What the image is made from.
	 * @param stopToken The stop of the load: checked before each slice and inside its compression. A stop creates
	 * nothing and falls back to nothing.
	 * @return std::shared_ptr< Vulkan::Image > Null on a refusal, a failure (logged) or a stop.
	 */
	[[nodiscard]]
	std::shared_ptr< Vulkan::Image > create (Renderer & renderer, const Description & description, const std::stop_token & stopToken) noexcept;

	/**
	 * @brief Creates the view of the whole array (VK_IMAGE_VIEW_TYPE_2D_ARRAY, every level, every layer).
	 * @note A one-channel image (BC4, R8) broadcasts its red: the shaders read RGBA as from the source.
	 * @param image The image create() answered.
	 * @param classId The class identifier of the texture resource.
	 * @param name The name of the texture resource.
	 * @return std::shared_ptr< Vulkan::ImageView > Null on a null image or a failed creation (logged).
	 */
	[[nodiscard]]
	std::shared_ptr< Vulkan::ImageView > createView (const std::shared_ptr< Vulkan::Image > & image, const char * classId, std::string_view name) noexcept;

	/**
	 * @brief Fills the sampler of a 2D array texture from the texture settings (filtering, anisotropy, level cap);
	 * the addressing stays the default one, repeat. Given to Renderer::getSampler().
	 * @param settings A reference to the settings.
	 * @param createInfo The sampler creation, written.
	 */
	void configureSampler (Settings & settings, VkSamplerCreateInfo & createInfo) noexcept;
}
