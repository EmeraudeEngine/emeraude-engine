/*
 * src/Graphics/TextureResource/Texture2DArray.cpp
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

#include "Texture2DArray.hpp"

/* STL inclusions. */
#include <algorithm>
#include <functional>
#include <numeric>
#include <span>

/* Local inclusions. */
#include "ArrayImage.hpp"
#include "BlobTrait.hpp"
#include "Graphics/Renderer.hpp"
#include "PixelFactory/Types.hpp"
#include "Tracer.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/ImageView.hpp"
#include "Vulkan/Sampler.hpp"

namespace EmEn::Graphics::TextureResource
{
	using namespace Base;
	using namespace Vulkan;

	bool
	Texture2DArray::isCreated () const noexcept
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
	Texture2DArray::createTexture (Renderer & renderer, const std::stop_token & stopToken) noexcept
	{
		if ( m_slices.empty() )
		{
			TraceError{ClassId} << "The array texture '" << this->name() << "' has no slice: it is not loaded !";

			return false;
		}

		std::vector< const PixelFactory::Pixmap< uint8_t > * > slices;
		slices.reserve(m_slices.size());

		for ( const auto & slice : m_slices )
		{
			if ( !this->validateTexture(slice) )
			{
				return false;
			}

			slices.push_back(&slice);
		}

		m_image = ArrayImage::create(renderer, ArrayImage::Description{
			.classId = ClassId,
			.name = this->name(),
			.slices = slices,
			.sRGB = this->isSRGB(),
			.normalMap = this->isNormalMap(),
			.dataAlpha = this->isDataAlpha()
		}, stopToken);

		if ( m_image == nullptr )
		{
			return false;
		}

		m_imageView = ArrayImage::createView(m_image, ClassId, this->name());

		if ( m_imageView == nullptr )
		{
			return false;
		}

		m_sampler = renderer.getSampler("Texture2DArray", ArrayImage::configureSampler);

		if ( m_sampler == nullptr )
		{
			Tracer::error(ClassId, "Unable to get a sampler !");

			return false;
		}

		return true;
	}

	bool
	Texture2DArray::destroyTexture () noexcept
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

		/* NOTE: The sampler comes from the renderer's shared sampler cache (Renderer::getSampler()) and is shared by
		 * every texture of this kind: only this reference is released, the cache destroys it at the renderer's end. */
		m_sampler.reset();

		return true;
	}

	bool
	Texture2DArray::load () noexcept
	{
		constexpr uint32_t DefaultSliceSize{4};

		std::vector< PixelFactory::Pixmap< uint8_t > > slices;
		slices.emplace_back(DefaultSliceSize, DefaultSliceSize, PixelFactory::ChannelMode::RGBA, PixelFactory::Color< float >{0.5F, 0.5F, 0.5F, 1.0F});

		return this->load(std::move(slices));
	}

	bool
	Texture2DArray::load (const std::filesystem::path & /*filepath*/) noexcept
	{
		/* NOTE: This resource has no local store, so this method won't be called from a resource container! */
		Tracer::warning(ClassId, "This type of resource is not intended to be loaded this way !");

		return false;
	}

	bool
	Texture2DArray::load (const Json::Value & /*data*/) noexcept
	{
		/* NOTE: This resource has no local store, so this method won't be called from a resource container! */
		Tracer::warning(ClassId, "This type of resource is not intended to be loaded this way !");

		return false;
	}

	bool
	Texture2DArray::load (std::vector< PixelFactory::Pixmap< uint8_t > > && slices) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( !this->checkSlices(slices) )
		{
			return this->setLoadSuccess(false);
		}

		/* NOTE: What a reader asks of the texture afterwards, taken once. */
		const auto ratio = 1.0F / static_cast< float >(slices.size());
		auto red = 0.0F;
		auto green = 0.0F;
		auto blue = 0.0F;

		for ( const auto & slice : slices )
		{
			const auto average = slice.averageColor();

			red += average.red() * ratio;
			green += average.green() * ratio;
			blue += average.blue() * ratio;
		}

		m_averageColor = PixelFactory::Color< float >{red, green, blue, 1.0F};
		m_grayScale = std::ranges::all_of(slices, [] (const auto & slice) { return slice.isGrayScale(); });
		m_slices = std::move(slices);

		return this->setLoadSuccess(true);
	}

	size_t
	Texture2DArray::memoryOccupied () const noexcept
	{
		return std::accumulate(m_slices.cbegin(), m_slices.cend(), sizeof(*this), [] (size_t bytes, const auto & slice) {
			return bytes + slice.data().size();
		});
	}

	bool
	Texture2DArray::checkSlices (const std::vector< PixelFactory::Pixmap< uint8_t > > & slices) const noexcept
	{
		if ( slices.empty() )
		{
			TraceError{ClassId} << "Unable to load the array texture '" << this->name() << "': no slice provided !";

			return false;
		}

		const auto & first = slices.front();

		for ( size_t index = 0; index < slices.size(); ++index )
		{
			const auto & slice = slices[index];

			if ( !slice.isValid() )
			{
				TraceError{ClassId} << "Unable to load the array texture '" << this->name() << "': the slice " << index << " is empty !";

				return false;
			}

			/* NOTE: What the two upload paths take (TextureCompressor::compress(), MipChain::build()). */
			if ( slice.colorCount() != 4 && slice.colorCount() != 1 )
			{
				TraceError{ClassId} <<
					"Unable to load the array texture '" << this->name() << "': the slice " << index << " has " << slice.colorCount() <<
					" channel(s), an array texture takes 4 (RGBA) or 1 (grey-scale) !";

				return false;
			}

			if ( slice.width() != first.width() || slice.height() != first.height() || slice.colorCount() != first.colorCount() )
			{
				TraceError{ClassId} <<
					"Unable to load the array texture '" << this->name() << "': the slice " << index << " is " << slice.width() << 'x' << slice.height() <<
					" with " << slice.colorCount() << " channel(s) but the slice 0 is " << first.width() << 'x' << first.height() <<
					" with " << first.colorCount() << " !";

				return false;
			}
		}

		return true;
	}
}
