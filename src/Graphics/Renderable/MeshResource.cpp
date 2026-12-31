/*
 * src/Graphics/Renderable/SimpleMeshResource.cpp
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

#include "MeshResource.hpp"

/* Project configuration. */
#include "emeraude_config.hpp"

/* STL inclusions. */
#include <algorithm>
#include <filesystem>
#include <optional>
#include <type_traits>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "Animation/Skin.hpp"
#include "BlobTrait.hpp"
#include "FastJSON.hpp"
#include "Graphics/Geometry/Geometries.hpp"
#include "Graphics/Geometry/IndexedVertexResource.hpp"
#include "Graphics/Geometry/VertexResource.hpp"
#include "Graphics/Material/StandardResource.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/Renderable/SkeletalDataTrait.hpp"
#include "Graphics/Renderable/Types.hpp"
#include "IO/IO.hpp"
#include "MultiLayerMeshResource.hpp"
#include "PrimaryServices.hpp"
#include "Resources/Manager.hpp"
#include "Scenes/Loaders/GLTFLoader.hpp"
#include "Scenes/Loaders/SceneData.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "Tracer.hpp"
#include "VertexFactory/Shape.hpp"
#include "VertexFactory/ShapeDecimator.hpp"

namespace EmEn::Graphics::Renderable
{
	using namespace Base;
	using namespace Graphics::Geometry;
	using namespace Graphics::Material;

	/** @copydoc EmEn::Graphics::Renderable::Abstract::geometry() const */
	[[nodiscard]]
	const Geometry::Interface *
	MeshResource::geometry (uint32_t LODIndex) const noexcept
	{
		/* Lock-free: see m_geometry. */
		const auto levelCount = m_publishedLevelCount.load(std::memory_order_acquire);

		if ( levelCount == 0 )
		{
			return nullptr;
		}

		return m_geometry[std::min(LODIndex, levelCount - 1)].get();
	}

	std::shared_ptr< Geometry::Interface >
	MeshResource::sharedGeometry (uint32_t LODIndex) const noexcept
	{
		/* Lock-free: see m_geometry. */
		const auto levelCount = m_publishedLevelCount.load(std::memory_order_acquire);

		if ( levelCount == 0 )
		{
			return nullptr;
		}

		return m_geometry[std::min(LODIndex, levelCount - 1)];
	}

	void
	MeshResource::publishLevel (std::shared_ptr< Geometry::Interface > geometryResource) noexcept
	{
		m_geometry.emplace_back(std::move(geometryResource));

		/* The slot is written: publish it (pairs with the acquire loads of the readers). */
		m_publishedLevelCount.store(static_cast< uint32_t >(m_geometry.size()), std::memory_order_release);
	}

	uint32_t
	MeshResource::levelOfDetailCount () const noexcept
	{
		return m_publishedLevelCount.load(std::memory_order_acquire);
	}

	bool
	MeshResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( !this->setGeometry(this->serviceProvider().container< VertexResource >()->getDefaultResource()) )
		{
			return this->setLoadSuccess(false);
		}

		if ( !this->setMaterial(this->serviceProvider().container< StandardResource >()->getDefaultResource()) )
		{
			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(true);
	}

	bool
	MeshResource::load (const std::filesystem::path & filepath) noexcept
	{
		const auto ext = Base::IO::toU8String(filepath.extension());

		/* Only handle glTF/glb. Fall back to base class (JSON) for other formats. */
		if ( ext != ".gltf" && ext != ".glb" )
		{
			return ResourceTrait::load(filepath);
		}

		if ( !this->beginLoading() )
		{
			return false;
		}

		/* Load via Scenes::Loaders. */
		Scenes::Loaders::GLTFLoader loader{static_cast< Resources::Manager & >(this->serviceProvider())};
		Scenes::Loaders::SceneData sceneData;

		if ( !loader.load(filepath, sceneData) )
		{
			TraceError{ClassId} << "Failed to load glTF asset: " << filepath;

			return this->setLoadSuccess(false);
		}

		if ( !sceneData.isSingleMesh() )
		{
			TraceError{ClassId} <<
				"Asset '" << filepath << "' contains multiple mesh nodes. "
				"Use Scene loading for multi-node assets.";

			return this->setLoadSuccess(false);
		}

		const auto nodeIdx = sceneData.singleMeshNodeIndex();
		const auto meshIndex = sceneData.nodes[nodeIdx].meshIndex;

		/* NOTE: isSingleMesh() implies it; checked anyway rather than the throwing optional::value(). */
		if ( !meshIndex.has_value() || *meshIndex >= sceneData.meshes.size() )
		{
			TraceError{ClassId} << "Asset '" << filepath << "' has no usable mesh on its mesh node !";

			return this->setLoadSuccess(false);
		}

		const auto & meshDesc = sceneData.meshes[*meshIndex];

		/* Attach geometry + material (same pattern as load(Json)). */
		if ( !this->setGeometry(meshDesc.geometry) )
		{
			return this->setLoadSuccess(false);
		}

		if ( !meshDesc.materials.empty() )
		{
			if ( !this->setMaterial(meshDesc.materials[0]) )
			{
				return this->setLoadSuccess(false);
			}
		}

		/* Transfer skeletal data if present. */
		if ( const auto * srcSkeletal = meshDesc.renderable->skeletalData() )
		{
			if ( srcSkeletal->hasSkeletalData() )
			{
				this->setSkeletalData(
					srcSkeletal->skeletonResource(),
					srcSkeletal->skin(),
					srcSkeletal->animationClips()
				);

				for ( const auto & blend : srcSkeletal->gaitBlends() )
				{
					this->setGaitBlend(blend);
				}
			}
		}

		return this->setLoadSuccess(true);
	}

	bool
	MeshResource::load (const Json::Value & data) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		/* Parse geometry definition (same as MeshResource). */
		const auto geometryType = FastJSON::getValidatedStringValue(data, JKGeometryType, Geometry::Types).value_or(IndexedVertexResource::ClassId);
		const auto geometryResourceName = FastJSON::getValue< std::string >(data, JKGeometryName);

		std::shared_ptr< Geometry::Interface > geometryResource;

		if ( geometryType == VertexResource::ClassId )
		{
			if ( !geometryResourceName )
			{
				TraceError{ClassId} << "The key '" << JKGeometryName << "' for '" << VertexResource::ClassId << "' is not present or not a string !";

				return this->setLoadSuccess(false);
			}

			geometryResource = this->serviceProvider().container< VertexResource >()->getResource(geometryResourceName.value());
		}
		else if ( geometryType == IndexedVertexResource::ClassId )
		{
			if ( !geometryResourceName )
			{
				TraceError{ClassId} << "The key '" << JKGeometryName << "' for '" << IndexedVertexResource::ClassId << "' is not present or not a string !";

				return this->setLoadSuccess(false);
			}

			geometryResource = this->serviceProvider().container< IndexedVertexResource >()->getResource(geometryResourceName.value());
		}
		else
		{
			TraceWarning{ClassId} << "Geometry resource type '" << geometryType << "' is not handled !";

			return this->setLoadSuccess(false);
		}

		if ( !this->setGeometry(geometryResource) )
		{
			return this->setLoadSuccess(false);
		}

		if ( data.isMember(JKUniformScale) )
		{
			this->setUniformScale(FastJSON::getValue< float >(data, JKUniformScale).value_or(1.0F));
		}

		/* Parse material definition.
		 * Two formats are supported:
		 * 1. Multi-layer format (MeshResource compatible): "Layers": [ { "MaterialType": "...", ... } ]
		 *	-> Only the first layer is used.
		 * 2. Simplified format: "MaterialType": "...", "MaterialName": "..." at root level.
		 */
		const Json::Value * layerData = nullptr;

		if ( data.isMember(JKLayers) && data[JKLayers].isArray() && !data[JKLayers].empty() )
		{
			/* Multi-layer format: use first layer only. */
			layerData = &data[JKLayers][0U];
		}
		else if ( data.isMember(JKMaterialType) || data.isMember(JKMaterialName) )
		{
			/* Simplified format: material info at root level. */
			layerData = &data;
		}
		else
		{
			TraceError{ClassId} <<
				"No material definition found ! Expected '" << JKLayers << "' array "
				"or '" << JKMaterialType << "'/'" << JKMaterialName << "' keys.";

			return this->setLoadSuccess(false);
		}

		/* Parse material from the layer data. */
		const auto materialResource = MultiLayerMeshResource::parseLayer(this->serviceProvider(), *layerData);

		if ( materialResource == nullptr )
		{
			Tracer::error(ClassId, "No suitable material resource found !");

			return this->setLoadSuccess(false);
		}

		if ( !this->setMaterial(materialResource) )
		{
			return this->setLoadSuccess(false);
		}

		/* Parse rasterization options. */
		m_rasterizationOptions = MultiLayerMeshResource::parseLayerOptions(*layerData);

		return this->setLoadSuccess(true);
	}

	bool
	MeshResource::load (const std::shared_ptr< Geometry::Interface > & geometry, const std::shared_ptr< Material::Interface > & material, const RasterizationOptions & rasterizationOptions) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( !this->setGeometry(geometry) )
		{
			return this->setLoadSuccess(false);
		}

		if ( material != nullptr )
		{
			if ( !this->setMaterial(material) )
			{
				return this->setLoadSuccess(false);
			}
		}

		m_rasterizationOptions = rasterizationOptions;

		return this->setLoadSuccess(true);
	}

	bool
	MeshResource::setGeometry (const std::shared_ptr< Geometry::Interface > & geometryResource) noexcept
	{
		if ( geometryResource == nullptr )
		{
			TraceError{ClassId} <<
				"The geometry resource is null ! "
				"Unable to attach it to the renderable object '" << this->name() << "' " << this << ".";

			return false;
		}

		{
			const Base::MutexLock lock{m_geometryMutex};

			/* ⚠️ m_geometry is a StaticVector of Geometry::MaxLODLevels: its emplace_back() does not grow, it
			 * calls std::abort() when full, this build having no exceptions. Refusing here turns a
			 * process kill into a traced failure. */
			if ( m_geometry.size() >= Geometry::MaxLODLevels )
			{
				TraceError{ClassId} <<
					"The renderable object '" << this->name() << "' already holds " << Geometry::MaxLODLevels <<
					" levels of detail, the geometry is refused.";

				return false;
			}

			this->setReadyForInstantiation(false);

			this->publishLevel(geometryResource);
		}

		return this->addDependency(geometryResource);
	}

	bool
	MeshResource::setMaterial (const std::shared_ptr< Material::Interface > & materialResource) noexcept
	{
		if ( materialResource == nullptr )
		{
			TraceError{ClassId} <<
				"The material resource is null ! "
				"Unable to attach it to the renderable object '" << this->name() << "' " << this << ".";

			return false;
		}

		this->setReadyForInstantiation(false);

		m_material = materialResource;

		return this->addDependency(m_material);
	}

	bool
	MeshResource::onDependenciesLoaded (const std::stop_token & /*stopToken*/) noexcept
	{
		if constexpr ( IsDebug )
		{
			/* NOTE: Check the geometry resource. */
			if ( !this->geometry(0)->isCreated() )
			{
				TraceError{ClassId} << "The geometry for '" << this->name() << "' (" << this->classLabel() << ") is not created!";

				return false;
			}

			/* NOTE: Check material resource. */
			if ( !this->material(0)->isCreated() )
			{
				TraceError{ClassId} << "The material for '" << this->name() << "' (" << this->classLabel() << ") is not created!";

				return false;
			}
		}

		/* A material that moves the vertices: the bounding volumes hold the farthest it may put them. */
		if ( const auto * geometry = this->geometry(0); geometry != nullptr && m_material != nullptr )
		{
			this->publishDisplacedBounds(geometry->boundingBox(), geometry->boundingSphere(), m_material->maxVertexDisplacement());
		}

		/* LOD 0 is ready — mark the renderable as instantiable immediately. */
		this->setReadyForInstantiation(true);

		/* Attempt automatic LOD generation (startAutomaticLOD()). */
		this->startAutomaticLOD();

		return true;
	}

	void
	MeshResource::startAutomaticLOD () noexcept
	{
		/* Automatic LOD generation for IndexedVertexResource with sufficient detail.
		 * Each LOD level reduces the triangle count by the reduction ratio. We only generate
		 * a level if the result would still have at least MinTriangleCount triangles. */
		auto & settings = this->serviceProvider().primaryServices().settings();
		const auto lodEnabled = settings.getOrSetDefault< bool >(GraphicsLODEnableAutomaticGenerationKey, DefaultGraphicsLODEnableAutomaticGeneration);

		/* NOTE: A mesh that carries its own levels is left alone (owner, 2026-10-07): generateLODLevel() appends a level
		 * only at m_geometry.size() == LODLevel, so every automatic level of such a mesh was decimated, uploaded, then
		 * dropped (citadel: the 36 levels of the 12 tree-stock meshes, ~120 k triangles each, for nothing). */
		size_t carriedLevels = 0;

		{
			const Base::MutexLock lock{m_geometryMutex};

			carriedLevels = m_geometry.size();
		}

		if ( lodEnabled && carriedLevels > 1 )
		{
			TraceInfo{ClassId} << "'" << this->name() << "' carries its own " << carriedLevels << " LOD levels: no automatic LOD.";
		}
		else if ( lodEnabled )
		{
			auto sourceGeometry = m_geometry[0] != nullptr && m_geometry[0]->as< IndexedVertexResource >() != nullptr ? std::static_pointer_cast< IndexedVertexResource >(m_geometry[0]) : nullptr;

			/* NOTE: The LOD job reads the whole source shape, possibly long after the geometry's upload: it leases it,
			 * reloading a released one (docs/subsystems/resources/03 § CPU Copies). A shape that cannot come back is not
			 * decimated. */
			auto sourceLease = sourceGeometry != nullptr ? sourceGeometry->acquireLocalData() : Resources::ResourceTrait::LocalDataLease{};

			if ( sourceGeometry != nullptr && !sourceLease.isValid() )
			{
				TraceWarning{ClassId} << "The geometry of '" << this->name() << "' could not come back (its released CPU copy failed to reload): no automatic LOD.";
			}
			else if ( sourceGeometry != nullptr )
			{
				this->submitLODJob(sourceGeometry, std::move(sourceLease));
			}
		}
	}

	void
	MeshResource::submitLODJob (const std::shared_ptr< IndexedVertexResource > & sourceGeometry, Resources::ResourceTrait::LocalDataLease sourceLease) noexcept
	{
		auto & settings = this->serviceProvider().primaryServices().settings();

		const auto triangleCount = sourceGeometry->localData().triangles().size();
		const auto minTriangleCount = static_cast< size_t >(settings.getOrSetDefault< uint32_t >(GraphicsLODMinTriangleCountKey, DefaultGraphicsLODMinTriangleCount));
		const auto reductionRatio = settings.getOrSetDefault< float >(GraphicsLODReductionRatioKey, DefaultGraphicsLODReductionRatio);

		/* Determine how many LOD levels to generate based on available detail. */
		uint32_t levelsToGenerate = 0;
		float ratio = reductionRatio;

		/* NOTE: The VIEW ladder: the automatic levels exist for the view to select (Renderable::MaxLODLevels). */
		while ( levelsToGenerate < Renderable::MaxLODLevels - 1 && static_cast< size_t >(static_cast< float >(triangleCount) * ratio) >= minTriangleCount )
		{
			levelsToGenerate++;

			ratio *= reductionRatio;
		}

		if ( levelsToGenerate > 0 )
		{
			TraceInfo{ClassId} << "Generating " << levelsToGenerate << " LOD level(s) for '" << this->name() << "' (" << triangleCount << " triangles).";

			/* NOTE: The mesh OWNS its LOD job (Ave Robustus II): m_LODJob, declared last, is destroyed first — it stops
			 * the job and waits for it. So the job reads `this` safely and holds NO reference to the mesh: a job
			 * dropping the mesh's last reference would destroy the mesh on its own thread, waiting for itself (a
			 * contract fault, aborted: base decision D2). Before 2026-10-15 the job locked a weak reference and
			 * Core cancelled and drained the pool for it (item lod-job-outlives-its-mesh, 2026-10-07). */
			const auto threadPool = this->serviceProvider().primaryServices().threadPool();

			if ( threadPool != nullptr )
			{
				m_LODJob = threadPool->submit([this, sourceGeometry, jobLease = std::move(sourceLease), levelsToGenerate, reductionRatio] (const std::stop_token & stopToken) {
					float levelRatio = reductionRatio;

					for ( uint32_t level = 1; level <= levelsToGenerate; level++ )
					{
						/* The mesh is going away: the remaining levels are not worth the wait. */
						if ( stopToken.stop_requested() )
						{
							return;
						}

						this->generateLODLevel(sourceGeometry, level, levelRatio, stopToken);

						levelRatio *= reductionRatio;
					}
				});
			}

			if ( !m_LODJob.valid() )
			{
				TraceWarning{ClassId} << "The thread pool refused the LOD job of '" << this->name() << "' (no pool, or it is stopping): no automatic LOD.";
			}
		}
	}

	void
	MeshResource::generateLODLevel (const std::shared_ptr< IndexedVertexResource > & sourceGeometry, uint32_t LODLevel, float ratio, const std::stop_token & stopToken) noexcept
	{
		/* Decimate the source mesh. */
		VertexFactory::ShapeDecimator decimator{sourceGeometry->localData(), ratio};

		/* A decimation of a large mesh lasts seconds: the job's stop interrupts it within milliseconds (an empty shape
		 * comes back; base caution-points § the decimator's stop). */
		decimator.setStopToken(stopToken);

		auto decimatedShape = decimator.decimate();

		if ( decimator.isCancelled() )
		{
			return;
		}

		if ( !decimatedShape.isValid() || decimatedShape.triangles().empty() )
		{
			TraceWarning{ClassId} << "LOD " << LODLevel << " decimation failed for '" << this->name() << "'.";

			return;
		}

		/* Create a standalone geometry resource for this LOD level. */
		const auto LODName = this->name() + "_LOD" + std::to_string(LODLevel);
		auto lodGeometry = std::make_shared< IndexedVertexResource >(this->serviceProvider(), LODName, sourceGeometry->flags());

		/* load(Shape) triggers the full resource lifecycle:
		 * setLoadSuccess(true) → checkDependencies() → onDependenciesLoaded()
		 * → createOnHardware() + buildAccelerationStructure(). */
		if ( !lodGeometry->load(decimatedShape) )
		{
			TraceWarning{ClassId} << "LOD " << LODLevel << " load failed for '" << this->name() << "'.";

			return;
		}

		/* Wait for the geometry to be fully uploaded to GPU. */
		if ( !lodGeometry->isCreated() )
		{
			TraceWarning{ClassId} << "LOD " << LODLevel << " GPU upload failed for '" << this->name() << "'.";

			return;
		}

		/* Thread-safe swap into the geometry array. */
		{
			const Base::MutexLock lock{m_geometryMutex};

			/* Ensure sequential filling: LOD levels must be added in order. */
			if ( m_geometry.size() == LODLevel && LODLevel < Geometry::MaxLODLevels )
			{
				this->publishLevel(std::move(lodGeometry));

				TraceSuccess{ClassId} <<
					"LOD " << LODLevel << " ready for '" << this->name() << "' "
					"(" << decimatedShape.triangles().size() << " triangles, "
					<< static_cast< int >(ratio * 100.0F) << "%).";
			}
		}
	}
}
