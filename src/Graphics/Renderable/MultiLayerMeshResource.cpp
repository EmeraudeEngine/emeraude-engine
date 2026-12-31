/*
 * src/Graphics/Renderable/MeshResource.cpp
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

#include "MultiLayerMeshResource.hpp"

/* Project configuration. */
#include "emeraude_config.hpp"

/* STL inclusions. */
#include <algorithm>
#include <filesystem>
#include <optional>
#include <sstream>
#include <type_traits>

/* Local inclusions. */
#include "Animation/Skin.hpp"
#include "BlobTrait.hpp"
#include "FastJSON.hpp"
#include "Graphics/Geometry/Geometries.hpp"
#include "Graphics/Geometry/IndexedVertexResource.hpp"
#include "Graphics/Geometry/VertexResource.hpp"
#include "Graphics/Material/StandardResource.hpp"
#include "Graphics/Material/StoreMaterial.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/Renderable/SkeletalDataTrait.hpp"
#include "Graphics/Renderable/Types.hpp"
#include "Graphics/Types.hpp"
#include "IO/IO.hpp"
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

	bool
	MultiLayerMeshResource::isOpaque (uint32_t layerIndex) const noexcept
	{
		if ( layerIndex >= static_cast< uint32_t >(m_layers.size()) )
		{
			TraceError{ClassId} << "MeshResource::isOpaque(), layer index " << layerIndex << " overflow on '" << this->name() << "' !";

			layerIndex = 0;
		}

		if ( const auto materialResource = m_layers[layerIndex].material(); materialResource != nullptr )
		{
			return materialResource->isOpaque();
		}

		return true;
	}

	bool
	MultiLayerMeshResource::requiresGrabPass (uint32_t layerIndex) const noexcept
	{
		if ( layerIndex >= static_cast< uint32_t >(m_layers.size()) )
		{
			return false;
		}

		if ( const auto materialResource = m_layers[layerIndex].material(); materialResource != nullptr )
		{
			return materialResource->requiresGrabPass();
		}

		return false;
	}

	const Geometry::Interface *
	MultiLayerMeshResource::geometry (uint32_t LODLevel) const noexcept
	{
		/* Lock-free: see m_geometry. */
		const auto levelCount = m_publishedLevelCount.load(std::memory_order_acquire);

		if ( levelCount == 0 )
		{
			return nullptr;
		}

		return m_geometry[std::min(LODLevel, levelCount - 1)].get();
	}

	std::shared_ptr< Geometry::Interface >
	MultiLayerMeshResource::sharedGeometry (uint32_t LODLevel) const noexcept
	{
		/* Lock-free: see m_geometry. */
		const auto levelCount = m_publishedLevelCount.load(std::memory_order_acquire);

		if ( levelCount == 0 )
		{
			return nullptr;
		}

		return m_geometry[std::min(LODLevel, levelCount - 1)];
	}

	void
	MultiLayerMeshResource::publishLevel (std::shared_ptr< Geometry::Interface > geometryResource) noexcept
	{
		m_geometry.emplace_back(std::move(geometryResource));

		/* The slot is written: publish it (pairs with the acquire loads of the readers). */
		m_publishedLevelCount.store(static_cast< uint32_t >(m_geometry.size()), std::memory_order_release);
	}

	uint32_t
	MultiLayerMeshResource::levelOfDetailCount () const noexcept
	{
		return m_publishedLevelCount.load(std::memory_order_acquire);
	}

	const Material::Interface *
	MultiLayerMeshResource::material (uint32_t layerIndex) const noexcept
	{
		if ( layerIndex >= static_cast< uint32_t >(m_layers.size()) )
		{
			TraceError{ClassId} << "MeshResource::material(), layer index " << layerIndex << " overflow on '" << this->name() << "' !";

			layerIndex = 0;
		}

		return m_layers[layerIndex].material().get();
	}

	const RasterizationOptions *
	MultiLayerMeshResource::layerRasterizationOptions (uint32_t layerIndex) const noexcept
	{
		if ( layerIndex >= static_cast< uint32_t >(m_layers.size()) )
		{
			TraceError{ClassId} << "MeshResource::layerRasterizationOptions(), layer index " << layerIndex << " overflow on '" << this->name() << "' !";

			return nullptr;
		}

		return &m_layers[layerIndex].rasterizationOptions();
	}

	bool
	MultiLayerMeshResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( !this->setGeometry(this->serviceProvider().container< VertexResource >()->getDefaultResource()) )
		{
			return this->setLoadSuccess(false);
		}

		if ( !this->setMaterial(this->serviceProvider().container< StandardResource >()->getDefaultResource(), {}, 0) )
		{
			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(true);
	}

	bool
	MultiLayerMeshResource::load (const std::filesystem::path & filepath) noexcept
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

		/* Attach geometry. */
		if ( !this->setGeometry(meshDesc.geometry) )
		{
			return this->setLoadSuccess(false);
		}

		/* Attach materials (multi-layer). */
		for ( const auto & mat : meshDesc.materials )
		{
			if ( !this->addMaterial(mat, {}, 0) )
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

	std::shared_ptr< Geometry::Interface >
	MultiLayerMeshResource::parseGeometry (const Json::Value & data) noexcept
	{
		if ( data.isMember(JKUniformScale) )
		{
			this->setUniformScale(FastJSON::getValue< float >(data, JKUniformScale).value_or(1.0F));
		}

		const auto geometryType = FastJSON::getValidatedStringValue(data, JKGeometryType, Geometry::Types).value_or(IndexedVertexResource::ClassId);
		const auto geometryResourceName = FastJSON::getValue< std::string >(data, JKGeometryName);

		if ( geometryType == VertexResource::ClassId )
		{
			if ( !geometryResourceName )
			{
				TraceError{ClassId} << "The key '" << JKGeometryType << "' for '" << VertexResource::ClassId << "' is not present or not a string !";

				return this->serviceProvider().container< VertexResource >()->getDefaultResource();
			}

			return this->serviceProvider().container< VertexResource >()->getResource(geometryResourceName.value());
		}

		if ( geometryType == IndexedVertexResource::ClassId )
		{
			if ( !geometryResourceName )
			{
				TraceError{ClassId} << "The key '" << JKGeometryType << "' for '" << IndexedVertexResource::ClassId << "' is not present or not a string !";

				return this->serviceProvider().container< IndexedVertexResource >()->getDefaultResource();
			}

			return this->serviceProvider().container< IndexedVertexResource >()->getResource(geometryResourceName.value());
		}

		TraceWarning{ClassId} << "Geometry resource type '" << geometryType << "' is not handled !";

		return this->serviceProvider().container< IndexedVertexResource >()->getDefaultResource();
	}

	std::shared_ptr< Material::Interface >
	MultiLayerMeshResource::parseLayer (Resources::AbstractServiceProvider & serviceProvider, const Json::Value & data) noexcept
	{
		/* NOTE: The legacy "MaterialBasicResource" (written before the two lit materials were merged) and an absent key
		 * mean StandardResource; anything else is a typo, worth a warning. */
		constexpr auto LegacyBasicMaterialClassId{"MaterialBasicResource"};

		auto materialType = FastJSON::getValue< std::string >(data, JKMaterialType).value_or(StandardResource::ClassId);

		if ( !Material::isStoreMaterial(materialType) )
		{
			if ( materialType != LegacyBasicMaterialClassId )
			{
				TraceWarning{ClassId} << "Material resource type '" << materialType << "' is not handled ! Using '" << StandardResource::ClassId << "' instead.";
			}

			materialType = StandardResource::ClassId;
		}

		const auto materialResourceName = FastJSON::getValue< std::string >(data, JKMaterialName);

		if ( !materialResourceName )
		{
			TraceError{ClassId} << "The key '" << JKMaterialName << "' for '" << materialType << "' is not present or not a string !";
		}

		return Material::getStoreMaterial(serviceProvider, materialType, materialResourceName.value_or(Resources::Default));
	}

	RasterizationOptions
	MultiLayerMeshResource::parseLayerOptions (const Json::Value & data) noexcept
	{
		RasterizationOptions layerRasterizationOptions{};

		if ( data.isMember(JKEnableDoubleSidedFace) && data[JKEnableDoubleSidedFace].isBool() )
		{
			if ( data[JKEnableDoubleSidedFace] )
			{
				layerRasterizationOptions.setCullingMode(CullingMode::None);
			}
			else
			{
				layerRasterizationOptions.setCullingMode(CullingMode::Back);
			}
		}

		if ( data.isMember(JKDrawingMode) && data[JKDrawingMode].isString() )
		{
			if ( data[JKDrawingMode] == "Fill" )
			{
				layerRasterizationOptions.setPolygonMode(PolygonMode::Fill);
			}
			else if ( data[JKDrawingMode] == "Line" )
			{
				layerRasterizationOptions.setPolygonMode(PolygonMode::Line);
			}
			else if ( data[JKDrawingMode] == "Point" )
			{
				layerRasterizationOptions.setPolygonMode(PolygonMode::Point);
			}
		}

		return layerRasterizationOptions;
	}

	bool
	MultiLayerMeshResource::load (const Json::Value & data) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		/* FIXME: Physics properties from Mesh definitions. */
		//this->parseOptions(data);

		/* Parse geometry definition. */
		const auto geometryResource = this->parseGeometry(data);

		if ( geometryResource == nullptr )
		{
			Tracer::error(ClassId, "No suitable geometry resource found !");

			return this->setLoadSuccess(false);
		}

		this->setGeometry(geometryResource);

		/* Checks layers array presence and content. */
		if ( !data.isMember(JKLayers) )
		{
			TraceError{ClassId} << "'" << JKLayers << "' key doesn't exist !";

			return this->setLoadSuccess(false);
		}

		const auto & layerRules = data[JKLayers];

		if ( !layerRules.isArray() )
		{
			TraceError{ClassId} << "'" << JKLayers << "' key must be a JSON array !";

			return this->setLoadSuccess(false);
		}

		if ( layerRules.empty() )
		{
			TraceError{ClassId} << "'" << JKLayers << "' array is empty !";

			return this->setLoadSuccess(false);
		}

		m_layers.clear();

		for ( const auto & layerRule : layerRules )
		{
			/* Parse material definition and get default if an error occurs. */
			auto materialResource = MultiLayerMeshResource::parseLayer(this->serviceProvider(), layerRule);

			/* Gets a default material. */
			if ( materialResource == nullptr )
			{
				Tracer::error(ClassId, "No suitable material resource found !");

				return this->setLoadSuccess(false);
			}

			if ( !this->addMaterial(materialResource, MultiLayerMeshResource::parseLayerOptions(layerRule), 0) )
			{
				Tracer::error(ClassId, "Unable to add material layer !");

				return this->setLoadSuccess(false);
			}
		}

		return this->setLoadSuccess(true);
	}

	bool
	MultiLayerMeshResource::load (const std::shared_ptr< Geometry::Interface > & geometry, const std::shared_ptr< Material::Interface > & material, const RasterizationOptions & rasterizationOptions) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		/* 1. Check the geometry. */
		if ( geometry == nullptr )
		{
			TraceError{ClassId} << "Unable to set geometry for mesh '" << this->name() << "' !";

			return this->setLoadSuccess(false);
		}

		this->setGeometry(geometry);

		/* 2. Check the materials. */
		if ( material == nullptr )
		{
			TraceError{ClassId} << "Unable to set material for mesh '" << this->name() << "' !";

			return this->setLoadSuccess(false);
		}

		this->setMaterial(material, rasterizationOptions, 0);

		/* NOTE: How many layers this makes is the geometry's answer, and it is still loading: onDependenciesLoaded(). */
		m_oneMaterialForAll = true;

		return this->setLoadSuccess(true);
	}

	bool
	MultiLayerMeshResource::load (const std::shared_ptr< Geometry::Interface > & geometry, const std::vector< std::shared_ptr< Material::Interface > > & materialList, const std::vector< RasterizationOptions > & rasterizationOptions) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		/* Check the geometry. */
		if ( geometry == nullptr )
		{
			TraceError{ClassId} << "Unable to set geometry for mesh '" << this->name() << "' !";

			return this->setLoadSuccess(false);
		}

		this->setGeometry(geometry);

		/* Check the materials. */
		m_layers.clear();

		for ( size_t index = 0; index < materialList.size(); ++index )
		{
			const auto & material = materialList[index];

			if ( material == nullptr )
			{
				Tracer::error(ClassId, "One material of the list is empty !");

				return this->setLoadSuccess(false);
			}

			/* Apply per-layer rasterization options when the caller provides them (e.g. an asset
			 * loader flagging a double-sided material → CullingMode::None); otherwise defaults. */
			const RasterizationOptions options = index < rasterizationOptions.size() ? rasterizationOptions[index] : RasterizationOptions{};

			this->addMaterial(material, options, 0);
		}

		return this->setLoadSuccess(true);
	}

	bool
	MultiLayerMeshResource::load (const std::vector< std::shared_ptr< Geometry::Interface > > & geometryLODs, const std::vector< std::shared_ptr< Material::Interface > > & materialList, const std::vector< RasterizationOptions > & rasterizationOptions) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( geometryLODs.empty() )
		{
			TraceError{ClassId} << "No geometry at all for mesh '" << this->name() << "' !";

			return this->setLoadSuccess(false);
		}

		if ( geometryLODs.size() > Geometry::MaxLODLevels )
		{
			TraceError{ClassId} <<
				"Mesh '" << this->name() << "' was given " << geometryLODs.size() <<
				" levels of detail, the ceiling is " << Geometry::MaxLODLevels << " !";

			return this->setLoadSuccess(false);
		}

		for ( size_t level = 0; level < geometryLODs.size(); ++level )
		{
			const auto & geometry = geometryLODs[level];

			if ( geometry == nullptr )
			{
				TraceError{ClassId} << "Level of detail " << level << " of mesh '" << this->name() << "' is null !";

				return this->setLoadSuccess(false);
			}

			if ( !this->setGeometry(geometry) )
			{
				return this->setLoadSuccess(false);
			}
		}

		m_layers.clear();

		for ( size_t index = 0; index < materialList.size(); ++index )
		{
			const auto & material = materialList[index];

			if ( material == nullptr )
			{
				Tracer::error(ClassId, "One material of the list is empty !");

				return this->setLoadSuccess(false);
			}

			const RasterizationOptions options = index < rasterizationOptions.size() ? rasterizationOptions[index] : RasterizationOptions{};

			this->addMaterial(material, options, 0);
		}

		return this->setLoadSuccess(true);
	}

	bool
	MultiLayerMeshResource::setGeometry (const std::shared_ptr< Geometry::Interface > & geometry) noexcept
	{
		if ( geometry == nullptr )
		{
			TraceError{ClassId} << "Geometry pointer tried to be attached to renderable object '" << this->name() << "' " << this << " is null !";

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

			this->publishLevel(geometry);
		}

		return this->addDependency(geometry);
	}

	bool
	MultiLayerMeshResource::addMaterial (const std::shared_ptr< Material::Interface > & material, const RasterizationOptions & options, uint32_t flags) noexcept
	{
		if ( material == nullptr )
		{
			TraceError{ClassId} << "Material pointer tried to be attached to renderable object '" << this->name() << "' " << this << " is null !";

			return false;
		}

		this->setReadyForInstantiation(false);

		const auto layerName = (std::stringstream{} << "MeshLayer" << m_layers.size()).str();

		m_layers.emplace_back(layerName, material, options, flags);

		return this->addDependency(material);
	}

	bool
	MultiLayerMeshResource::onDependenciesLoaded (const std::stop_token & /*stopToken*/) noexcept
	{
		/* ⚠️ A layer is addressed by its INDEX whatever the level drawn, so a level exposing a
		 * different number of sub-geometries would silently draw one part with another part's
		 * material — bark shaded as foliage on a tree. This CANNOT be checked in load(): the
		 * geometries are dependencies and are still loading there, so asking one for its
		 * sub-geometry count that early answers 1 for a two-group shape and rejects a valid
		 * chain. Here every dependency is guaranteed loaded. */
		{
			const Base::MutexLock lock{m_geometryMutex};

			for ( size_t level = 1; level < m_geometry.size(); ++level )
			{
				if ( m_geometry[level]->subGeometryCount() != m_geometry[0]->subGeometryCount() )
				{
					TraceError{ClassId} <<
						"Resource '" << this->name() << "' (" << this->classLabel() << ") structure ill-formed! "
						"Level of detail " << level << " exposes " << m_geometry[level]->subGeometryCount() <<
						" sub-geometries where the finest one exposes " << m_geometry[0]->subGeometryCount() << "!";

					return false;
				}
			}
		}

		/* NOTE: ONE material was given for the whole geometry (load(geometry, material)): every sub-geometry is a
		 * layer drawn with it. The count is read HERE, the geometry being loaded — the caller could not know it when it
		 * asked (2026-11-28: Scenes::Toolkit read it from a geometry still loading, a race and a wrong answer). The
		 * material is already a dependency, and loaded. */
		if ( m_oneMaterialForAll && m_layers.size() == 1 )
		{
			const auto groupCount = this->subGeometryCount();

			if ( groupCount > 1 )
			{
				/* NOTE: Copies, the vector grows under them. */
				const auto material = m_layers[0].material();
				/* cppcheck-suppress redundantCopyLocalConst ; a copy on purpose: the vector grows below, a reference would dangle. */
				const auto options = m_layers[0].rasterizationOptions();
				const auto flags = m_layers[0].flags();

				m_layers.reserve(groupCount);

				for ( uint32_t layerIndex = 1; layerIndex < groupCount; ++layerIndex )
				{
					m_layers.emplace_back((std::stringstream{} << "MeshLayer" << layerIndex).str(), material, options, flags);
				}
			}
		}

		/* NOTE: Check for sub-geometries and layer count coherence. */
		if ( this->subGeometryCount() != this->layerCount() )
		{
			TraceError{ClassId} <<
				"Resource '" << this->name() << "' (" << this->classLabel() << ") structure ill-formed! "
				"There is " << this->subGeometryCount() << " sub-geometries and " <<  this->layerCount() << " rendering layers!";

			return false;
		}

		if constexpr ( IsDebug )
		{
			/* NOTE: Check the geometry resource. */
			if ( !this->geometry(0)->isCreated() )
			{
				TraceError{ClassId} <<
					"Resource '" << this->name() << "' (" << this->classLabel() << ") structure ill-formed! "
					"The geometry is not created!";

				return false;
			}

			/* NOTE: Check material resources. */
			const auto lCount = this->layerCount();

			for ( uint32_t layerIndex = 0; layerIndex < lCount; layerIndex++ )
			{
				if ( !this->material(layerIndex)->isCreated() )
				{
					TraceError{ClassId} <<
						"Resource '" << this->name() << "' (" << this->classLabel() << ") structure ill-formed! "
						"The material #" << layerIndex << " is not created!";

					return false;
				}
			}
		}

		/* A material that moves the vertices: the bounding volumes hold the farthest any layer may put them. */
		if ( const auto * geometry = this->geometry(0); geometry != nullptr )
		{
			float distance = 0.0F;

			for ( uint32_t layerIndex = 0; layerIndex < this->layerCount(); ++layerIndex )
			{
				if ( const auto * material = this->material(layerIndex); material != nullptr )
				{
					distance = std::max(distance, material->maxVertexDisplacement());
				}
			}

			this->publishDisplacedBounds(geometry->boundingBox(), geometry->boundingSphere(), distance);
		}

		/* LOD 0 is ready — mark the renderable as instantiable immediately. */
		this->setReadyForInstantiation(true);

		/* Attempt automatic LOD generation (startAutomaticLOD()). */
		this->startAutomaticLOD();

		return true;
	}

	void
	MultiLayerMeshResource::startAutomaticLOD () noexcept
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
	MultiLayerMeshResource::submitLODJob (const std::shared_ptr< IndexedVertexResource > & sourceGeometry, Resources::ResourceTrait::LocalDataLease sourceLease) noexcept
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
	MultiLayerMeshResource::generateLODLevel (const std::shared_ptr< IndexedVertexResource > & sourceGeometry, uint32_t LODLevel, float ratio, const std::stop_token & stopToken) noexcept
	{
		/* Decimate the source mesh (preserves multi-group structure). */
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
					<< decimatedShape.groupCount() << " group(s), "
					<< static_cast< int >(ratio * 100.0F) << "%).";
			}
		}
	}
}
