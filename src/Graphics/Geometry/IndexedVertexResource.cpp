/*
 * src/Graphics/Geometry/IndexedVertexResource.cpp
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

#include "IndexedVertexResource.hpp"

/* STL inclusions. */
#include <optional>
#include <span>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Geometry/Interface.hpp"
#include "Graphics/Geometry/Types.hpp"
#include "Graphics/Renderer.hpp"
#include "IO/IO.hpp"
#include "Math/Base.hpp"
#include "PixelFactory/Color.hpp"
#include "Resources/BaseInformation.hpp"
#include "Tracer.hpp"
#include "VertexFactory/FileFormatInterface.hpp"
#include "VertexFactory/FileIO.hpp"
#include "VertexFactory/ShapeBuilderOptions.hpp"
#include "VertexFactory/ShapeGenerator.hpp"
#include "VertexFactory/ShapeLoadResult.hpp"
#include "Vulkan/DeferredDestructor.hpp"
#include "Vulkan/TransferManager.hpp"

namespace EmEn::Graphics::Geometry
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Base::VertexFactory;
	using namespace Base::PixelFactory;
	using namespace Base::VertexFactory;
	using namespace Vulkan;

	bool
	IndexedVertexResource::createOnHardware (TransferManager & transferManager) noexcept
	{
		if ( this->isCreated() )
		{
			Tracer::warning(ClassId, "The buffers are already in video memory ! Use processLogics() instead.");

			return true;
		}

		/* Checking local data ... */
		if ( !m_localData.isValid() )
		{
			TraceError{ClassId} <<
				"Resource '" << this->name() << "' has invalid local data ! "
				"Loading into video memory cancelled.";

			return false;
		}

		/* NOTE: The shape is final at the upload: its bounds are copied again in case it was edited after its load. */
		this->cacheBoundingVolumes();

		if ( !Interface::buildSubGeometries(m_subGeometries, m_localData) )
		{
			TraceError{ClassId} << "Resource '" << this->name() << "' fails to build sub-geometries !";

			return false;
		}

		/* Create the vertex and the index buffers the local data. */
		std::vector< float > vertexAttributes;
		std::vector< uint32_t > indices;

		const auto vertexElementCount = m_localData.createIndexedVertexBuffer(
			vertexAttributes,
			indices,
			this->getNormalsFormat(),
			this->getPrimaryTextureCoordinatesFormat(),
			this->vertexColorEnabled() ? VertexColorType::RGBA : VertexColorType::None,
			this->skeletalAnimationFormat(),
			/* The shape's secondary set (glTF TEXCOORD_1), after the primary one in the vertex format. */
			this->getSecondaryTextureCoordinatesFormat()
		);

		if ( vertexAttributes.empty() || indices.empty() || vertexElementCount == 0 )
		{
			TraceError{ClassId} << "Unable to create the vertex buffer and the index buffer for geometry '" << this->name() << "' !";

			return false;
		}

		/* Create hardware buffers from local data. */
		if ( !this->createVideoMemoryBuffers(transferManager, vertexAttributes, m_localData.vertexCount(), vertexElementCount, indices) )
		{
			return false;
		}

		/* NOTE: The shape is final once in video memory: its construction-time merge indexes only serve a later
		 * edit, which rebuilds them (citadel, 2026-10-03: 360 MiB of 1359 MiB of geometry). */
		m_localData.releaseConstructionIndexes();

		/* The upload consumed the shape: its CPU copy may be released (docs/subsystems/resources/03 § CPU Copies). */
		this->markLocalDataReleasable();

		return true;
	}

	bool
	IndexedVertexResource::createVideoMemoryBuffers (TransferManager & transferManager, const std::vector< float > & vertexAttributes, uint32_t vertexCount, uint32_t vertexElementCount, const std::vector< uint32_t > & indices) noexcept
	{
		m_vertexBufferObject = std::make_unique< VertexBufferObject >(transferManager.device(), vertexCount, vertexElementCount, false);
		m_vertexBufferObject->setIdentifier(ClassId, this->name(), "VertexBufferObject");

		if ( !m_vertexBufferObject->createOnHardware() || !m_vertexBufferObject->transferData(transferManager, vertexAttributes) )
		{
			Tracer::error(ClassId, "Unable to create the vertex buffer object (VBO) !");

			m_vertexBufferObject.reset();

			return false;
		}

		m_indexBufferObject = std::make_unique< IndexBufferObject >(transferManager.device(), static_cast< uint32_t >(indices.size()));
		m_indexBufferObject->setIdentifier(ClassId, this->name(), "IndexBufferObject");

		if ( !m_indexBufferObject->createOnHardware() || !m_indexBufferObject->transferData(transferManager, indices) )
		{
			Tracer::error(ClassId, "Unable to get an index buffer object (IBO) !");

			m_indexBufferObject.reset();

			return false;
		}

		return true;
	}

	bool
	IndexedVertexResource::updateVideoMemory () noexcept
	{
		if ( !this->isCreated() )
		{
			Tracer::warning(ClassId, "No buffer in video memory to update !");

			return false;
		}

		Tracer::error(ClassId, "Updating geometry in video memory is not handled yet !");

		return false;
	}

	void
	IndexedVertexResource::destroyFromHardware (bool clearLocalData) noexcept
	{
		/* NOTE: The frames in flight may still draw this geometry (a ground replaced, a resource unloaded at runtime):
		 * its buffers are RETIRED, destroyed once those frames are done, never freed here (the ocean's and the CDLOD
		 * terrain's rule; VUID-vkDestroyBuffer-buffer-00922 measured on relief's setGround(), 2026-10-24). */
		auto & deferredDestructor = this->serviceProvider().graphicsRenderer().deferredDestructor();

		deferredDestructor.retireObject(std::move(m_vertexBufferObject));
		deferredDestructor.retireObject(std::move(m_indexBufferObject));

		if ( clearLocalData )
		{
			this->resetFlags();
			m_localData.clear();
			m_subGeometries.clear();
		}
	}

	bool
	IndexedVertexResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		this->enableFlag(EnableTangentSpace);
		this->enableFlag(EnablePrimaryTextureCoordinates);
		this->enableFlag(EnableVertexColor);

		ShapeBuilderOptions< float > options{true, true, true, false, false};
		options.enableGlobalVertexColor(Red);

		m_localData = ShapeGenerator::generateCuboid(1.0F, 1.0F, 1.0F, options);

		this->cacheBoundingVolumes();

		return this->setLoadSuccess(true);
	}

	bool
	IndexedVertexResource::load (const std::filesystem::path & filepath) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		/* FIXME: Find a way to declare those flags outside de the loading function. */
		this->enableFlag(EnableTangentSpace);
		this->enableFlag(EnablePrimaryTextureCoordinates);

		if ( !this->readLocalData(filepath) )
		{
			return this->setLoadSuccess(false);
		}

		this->cacheBoundingVolumes();

		return this->setLoadSuccess(true);
	}

	bool
	IndexedVertexResource::load (const Json::Value & /*data*/) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		Tracer::warning(ClassId, "FIXME: This function is not yet available !");

		return this->setLoadSuccess(false);
	}

	bool
	IndexedVertexResource::load (const Shape< float > & shape) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( !shape.isValid() )
		{
			Tracer::error(ClassId, "The base geometry is not usable ! Abort loading ...");

			return this->setLoadSuccess(false);
		}

		m_localData = shape;

		this->cacheBoundingVolumes();

		return this->setLoadSuccess(true);
	}

	bool
	IndexedVertexResource::readLocalData (const std::filesystem::path & filepath) noexcept
	{
		VertexFactory::ReadOptions options{};
		/* NOTE: flipYAxis is gone with the Y-up convention -- it mirrored the geometry to compensate
		 * the renderer's mirror. flipV stays: the texture V flip is a real OBJ convention difference
		 * and has nothing to do with the world axis, which is exactly why the two were separated. */
		options.flipV = true;
		options.requestNormal = this->isFlagEnabled(EnableNormal);
		options.requestTangentSpace = this->isFlagEnabled(EnableTangentSpace);
		options.requestTextureCoordinates = this->isFlagEnabled(EnablePrimaryTextureCoordinates) || this->isFlagEnabled(EnableSecondaryTextureCoordinates);
		options.requestVertexColor = this->isFlagEnabled(EnableVertexColor);

		VertexFactory::ShapeLoadResult< float > loadResult;

		if ( !VertexFactory::FileIO::read(filepath, loadResult, options) )
		{
			TraceError{ClassId} << "Unable to load geometry from '" << filepath << "' !";

			return false;
		}

		m_localData = std::move(loadResult.shape);

		/* NOTE: Skeletal data (loadResult.skeleton, loadResult.skin) is available here
		 * but will be propagated to the Renderable level in a subsequent step. */

		return true;
	}

	bool
	IndexedVertexResource::reloadLocalDataFromSource (const Resources::BaseInformation & source) noexcept
	{
		/* NOTE: Only a file source: a JSON definition is not loadable for this type. */
		if ( source.sourceType() != Resources::SourceType::LocalData )
		{
			return false;
		}

		const auto filepath = source.dataString();

		if ( !filepath.has_value() || !this->readLocalData(IO::u8path(*filepath)) )
		{
			return false;
		}

		/* NOTE: The bounding volumes are NOT re-cached: the file did not change, and the render thread reads them. */
		m_localData.releaseConstructionIndexes();

		return true;
	}

	VertexFactory::SkeletalAnimationType
	IndexedVertexResource::skeletalAnimationFormat () const noexcept
	{
		return (this->isFlagEnabled(EnableInfluence) && this->isFlagEnabled(EnableWeight)) ? VertexFactory::SkeletalAnimationType::Weighted4 : VertexFactory::SkeletalAnimationType::None;
	}

	bool
	IndexedVertexResource::reloadLocalDataFromGPU () noexcept
	{
		if ( m_vertexBufferObject == nullptr || m_indexBufferObject == nullptr )
		{
			return false;
		}

		auto & transferManager = this->serviceProvider().graphicsRenderer().transferManager();

		/* NOTE: The buffers hold exactly the createIndexedVertexBuffer() output of the upload, in the same formats. */
		std::vector< float > vertexAttributes(m_vertexBufferObject->bytes() / sizeof(float));
		std::vector< uint32_t > indices(m_indexBufferObject->bytes() / sizeof(uint32_t));

		if ( !transferManager.downloadBuffer(*m_vertexBufferObject, std::as_writable_bytes(std::span{vertexAttributes})) || !transferManager.downloadBuffer(*m_indexBufferObject, std::as_writable_bytes(std::span{indices})) )
		{
			return false;
		}

		std::vector< std::pair< uint32_t, uint32_t > > groups;
		groups.reserve(m_subGeometries.size());

		for ( const auto & subGeometry : m_subGeometries )
		{
			groups.emplace_back(subGeometry.offset() / 3, subGeometry.length() / 3);
		}

		Shape< float, uint32_t > shape;

		if ( !shape.readIndexedVertexBuffer(vertexAttributes, indices, groups, this->getNormalsFormat(), this->getPrimaryTextureCoordinatesFormat(), this->vertexColorEnabled() ? VertexColorType::RGBA : VertexColorType::None, this->skeletalAnimationFormat(), this->getSecondaryTextureCoordinatesFormat()) )
		{
			TraceError{ClassId} << "The GPU copy of '" << this->name() << "' does not read back as a shape !";

			return false;
		}

		m_localData = std::move(shape);
		m_localData.releaseConstructionIndexes();

		return true;
	}
}
