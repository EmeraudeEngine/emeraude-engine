/*
 * src/Graphics/TextureResource/Texture2DArray.hpp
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

/* Project configuration. */
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "Resources/ResourceTrait.hpp"
#include "Resources/Types.hpp"
#include "Vulkan/TextureInterface.hpp"

/* Forward declarations. */
namespace EmEn::Resources
{
	template< typename resource_t >
	class Container;
}

namespace EmEn::Vulkan
{
	class Image;
	class ImageView;
	class Sampler;
}

namespace EmEn::Graphics::TextureResource
{
	/**
	 * @brief A 2D array texture built from slices: N images of one size, one per array layer, read by a shader which
	 * picks the layer itself (`sampler2DArray`).
	 * @extends EmEn::Graphics::TextureResource::Abstract This is a loadable texture resource.
	 * @note Nothing in it moves with the time: AnimatedTexture2D is the 2D array whose layer the scene time picks. Both
	 * make their image with the same functions (ArrayImage). Unreal Engine 5: `UTexture2DArray`; Unity: `Texture2DArray`.
	 * @note The slices are GIVEN (load(std::vector< Pixmap > &&)): this resource has no store and reads no file. It is
	 * made by the code which composes it, through its container (Container::getOrCreateResourceSync()), the usage
	 * (enableSRGB(), enableNormalMap(), enableDataAlpha()) stated before the load.
	 * @note The slices stay in memory after the upload, as every generated image does (docs/subsystems/resources/03
	 * § CPU Copies): nothing can give them back. memoryOccupied() counts them.
	 * @note Thread: loaded and created on a resource pool thread, read afterwards. Not in the ray tracing's bindless
	 * table: its view is a 2D array, which a `sampler2D[]` does not take.
	 */
	class EMEN_API Texture2DArray final : public Abstract
	{
		friend class Resources::Container< Texture2DArray >;

		using ResourceTrait::load;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"Texture2DArrayResource"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::None};

			/**
			 * @brief Constructs a 2D array texture resource.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource [std::move].
			 * @param resourceFlags The resource flag bits. Default none. (Unused yet)
			 */
			Texture2DArray (Resources::AbstractServiceProvider & serviceProvider, std::string name, uint32_t resourceFlags = 0) noexcept
				: Abstract{serviceProvider, std::move(name), resourceFlags}
			{

			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			Texture2DArray (const Texture2DArray & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			Texture2DArray (Texture2DArray && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return Texture2DArray &
			 */
			Texture2DArray & operator= (const Texture2DArray & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return Texture2DArray &
			 */
			Texture2DArray & operator= (Texture2DArray && copy) noexcept = delete;

			/**
			 * @brief Destructs the 2D array texture resource.
			 */
			~Texture2DArray () override
			{
				this->destroyTexture();
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::isCreated() const noexcept */
			[[nodiscard]]
			bool isCreated () const noexcept override;

			/** @copydoc EmEn::Vulkan::TextureInterface::type() const noexcept */
			[[nodiscard]]
			Vulkan::TextureType
			type () const noexcept override
			{
				return Vulkan::TextureType::Texture2DArray;
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::dimensions() const noexcept */
			[[nodiscard]]
			uint32_t
			dimensions () const noexcept override
			{
				return 2;
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::isCubemapTexture() const noexcept */
			[[nodiscard]]
			bool
			isCubemapTexture () const noexcept override
			{
				return false;
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::image() const noexcept */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image >
			image () const noexcept override
			{
				return m_image;
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::imageView() const noexcept */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ImageView >
			imageView () const noexcept override
			{
				return m_imageView;
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::sampler() const noexcept */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Sampler >
			sampler () const noexcept override
			{
				return m_sampler;
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::request3DTextureCoordinates() const noexcept */
			[[nodiscard]]
			bool
			request3DTextureCoordinates () const noexcept override
			{
				/* NOTE: The layer is the W coordinate. */
				return true;
			}

			/**
			 * @brief Returns the unique identifier for this class [Thread-safe].
			 * @return size_t
			 */
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(ClassId);
			}

			/** @copydoc EmEn::Base::ObservableTrait::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/** @copydoc EmEn::Base::ObservableTrait::is() const */
			[[nodiscard]]
			bool
			is (size_t classUID) const noexcept override
			{
				return classUID == getClassUID();
			}

			/** @copydoc EmEn::Graphics::TextureResource::Abstract::createTexture() */
			bool createTexture (Renderer & renderer, const std::stop_token & stopToken) noexcept override;

			/** @copydoc EmEn::Graphics::TextureResource::Abstract::destroyTexture() */
			bool destroyTexture () noexcept override;

			/**
			 * @copydoc EmEn::Graphics::TextureResource::Abstract::isGrayScale()
			 * @note True when EVERY slice is a one-channel image.
			 */
			[[nodiscard]]
			bool
			isGrayScale () const noexcept override
			{
				return m_grayScale;
			}

			/**
			 * @copydoc EmEn::Graphics::TextureResource::Abstract::averageColor()
			 * @note The mean of the slices' averages, taken at the load.
			 */
			[[nodiscard]]
			Base::PixelFactory::Color< float >
			averageColor () const noexcept override
			{
				return m_averageColor;
			}

			/** @copydoc EmEn::Resources::ResourceTrait::classLabel() const */
			[[nodiscard]]
			const char *
			classLabel () const noexcept override
			{
				return ClassId;
			}

			/**
			 * @copydoc EmEn::Resources::ResourceTrait::load()
			 * @note The default resource: one grey slice of 4 x 4 pixels.
			 */
			bool load () noexcept override;

			/**
			 * @copydoc EmEn::Resources::ResourceTrait::load(const std::filesystem::path &)
			 * @note Refused: this resource has no store.
			 */
			bool load (const std::filesystem::path & filepath) noexcept override;

			/**
			 * @copydoc EmEn::Resources::ResourceTrait::load(const Json::Value &)
			 * @note Refused: this resource has no store.
			 */
			bool load (const Json::Value & data) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::memoryOccupied() const noexcept */
			[[nodiscard]]
			size_t memoryOccupied () const noexcept override;

			/**
			 * @brief Loads the texture from its slices, one per array layer, in the order of the layers.
			 * @note Refused, with the reason in the log: no slice, an invalid one, slices of two sizes or two channel
			 * counts, a channel count other than 4 (RGBA) or 1 (grey-scale). Nothing is resized here: who composes the
			 * array brings its slices to one size.
			 * @param slices The slices. Moved from.
			 * @return bool
			 */
			bool load (std::vector< Base::PixelFactory::Pixmap< uint8_t > > && slices) noexcept;

			/**
			 * @brief Returns the count of slices, the array layers.
			 * @return uint32_t 0 before a successful load.
			 */
			[[nodiscard]]
			uint32_t
			sliceCount () const noexcept
			{
				return static_cast< uint32_t >(m_slices.size());
			}

			/**
			 * @brief Returns the width of a slice in pixels.
			 * @return uint32_t 0 before a successful load.
			 */
			[[nodiscard]]
			uint32_t
			width () const noexcept
			{
				return m_slices.empty() ? 0U : m_slices.front().width();
			}

			/**
			 * @brief Returns the height of a slice in pixels.
			 * @return uint32_t 0 before a successful load.
			 */
			[[nodiscard]]
			uint32_t
			height () const noexcept
			{
				return m_slices.empty() ? 0U : m_slices.front().height();
			}

		private:

			/**
			 * @brief Checks that the slices can make one array (load(std::vector< Pixmap > &&)).
			 * @param slices The slices.
			 * @return bool False, with an error, on the first one which cannot.
			 */
			[[nodiscard]]
			bool checkSlices (const std::vector< Base::PixelFactory::Pixmap< uint8_t > > & slices) const noexcept;

			/* NOTE: Written by the load, before the resource is published as loaded; read-only afterwards. */
			std::vector< Base::PixelFactory::Pixmap< uint8_t > > m_slices;
			Base::PixelFactory::Color< float > m_averageColor;
			std::shared_ptr< Vulkan::Image > m_image;
			std::shared_ptr< Vulkan::ImageView > m_imageView;
			std::shared_ptr< Vulkan::Sampler > m_sampler;
			bool m_grayScale{false};
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using Texture2DArrays = Container< Graphics::TextureResource::Texture2DArray >;
}
