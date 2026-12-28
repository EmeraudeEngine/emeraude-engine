/*
 * src/Graphics/TextureResource/Abstract.cpp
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

#include "Abstract.hpp"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "PixelFactory/Processor.hpp"
#include "Resources/Types.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics::TextureResource
{
	using namespace Base;
	using namespace Base::PixelFactory;
	using namespace Vulkan;

	constexpr auto TracerTag{"AbstractTextureResource"};

	bool
	Abstract::onDependenciesLoaded (const std::stop_token & stopToken) noexcept
	{
		/* NOTE: Ensure the texture is on the video memory. */
		if ( !this->isCreated() && !this->createTexture(this->serviceProvider().graphicsRenderer(), stopToken) )
		{
			/* NOTE: A creation the load's stop cut short is no error (the load ends abandoned, silently). */
			if ( !stopToken.stop_requested() )
			{
				TraceError{TracerTag} << "Unable to load texture resource (" << this->classLabel() << ") '" << this->name() << "' !";
			}

			return false;
		}

		return true;
	}

	bool
	Abstract::validatePixmap (const char * classId, const std::string & resourceName, Pixmap< uint8_t > & pixmap) noexcept
	{
		if ( !pixmap.isValid() )
		{
			TraceError{classId} << "The pixmap for resource '" << resourceName << "' is invalid !";

			return false;
		}

		/* TODO: Sometimes gray scale GPU resources is useful ! */
		if ( pixmap.colorCount() != 4 )
		{
			if ( !s_quietConversion )
			{
				TraceWarning{classId} << "The pixmap for resource '" << resourceName << "' color channel mismatch the system ! Converting to RGBA ...";
			}

			pixmap = Processor< uint8_t >::toRGBA(pixmap);
		}

		if ( !pixmap.isValid() )
		{
			TraceError{classId} << "The pixmap for resource '" << resourceName << "' became invalid after validation !";

			return false;
		}

		return true;
	}

	bool
	Abstract::isIdentityStillOpen (const char * what) const noexcept
	{
		/* NOTE: Unloaded (a resource created by hand, not yet loading) or ManualEnqueuing (inside the creation
		 * function of Container::getOrCreateResource*(), before load() runs): the creator alone holds it. Any
		 * other state means the upload may already have read the value, on a pool worker. */
		if ( const auto status = this->status(); status == Resources::Status::Unloaded || status == Resources::Status::ManualEnqueuing )
		{
			return true;
		}

		TraceError{TracerTag} <<
			"The " << what << " of texture '" << this->name() << "' is part of its identity and its loading has already started ! "
			"Set it in the creation function, or request the variant through TextureResource::getStoreTexture().";

		return false;
	}

	bool
	Abstract::enableSRGB (bool enable) noexcept
	{
		if ( !this->isIdentityStillOpen("colour space") )
		{
			return false;
		}

		m_sRGB = enable;

		return true;
	}

	bool
	Abstract::enableFlipNormalMapY (bool enable) noexcept
	{
		if ( !this->isIdentityStillOpen("normal map Y flip") )
		{
			return false;
		}

		m_flipNormalMapY = enable;

		return true;
	}

	bool
	Abstract::enableNormalMap (bool enable) noexcept
	{
		if ( !this->isIdentityStillOpen("normal map kind") )
		{
			return false;
		}

		m_normalMap = enable;

		return true;
	}

	bool
	Abstract::enableFullResolution (bool enable) noexcept
	{
		if ( !this->isIdentityStillOpen("full resolution") )
		{
			return false;
		}

		m_fullResolution = enable;

		return true;
	}

	bool
	Abstract::enableDataAlpha (bool enable) noexcept
	{
		if ( !this->isIdentityStillOpen("alpha meaning") )
		{
			return false;
		}

		m_dataAlpha = enable;

		return true;
	}

	void
	Abstract::applyFlipNormalMapY (Pixmap< uint8_t > & pixmap) const noexcept
	{
		if ( m_flipNormalMapY )
		{
			pixmap.flipNormalMapY();
		}
	}

	bool
	Abstract::validateTexture (const Pixmap< uint8_t > & pixmap) const noexcept
	{
		if ( !pixmap.isValid() )
		{
			TraceError{TracerTag} << "The pixmap for resource '" << this->name() << "' is invalid !";

			return false;
		}

		return true;
	}
}
