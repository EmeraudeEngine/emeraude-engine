/*
 * src/Graphics/Renderable/TerrainResource.cpp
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

#include "TerrainResource.hpp"

/* Project configuration. */
#include "emeraude_config.hpp"

/* Local inclusions. */
#include "BaseUtility.hpp"
#include "Graphics/Geometry/HeightfieldDetailSurfaceResource.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/Renderable/MeshResource.hpp"
#include "Math/Base.hpp"
#include "Resources/ResourceTrait.hpp"
#include "Scenes/GroundTriangles.hpp"
#include "VertexFactory/Types.hpp"

/* Third-party inclusions. */
#include "json/json.h"
#include "magic_enum/magic_enum.hpp"

/* Local inclusions. */
#include "Resources/Container.hpp"
#include "FastJSON.hpp"
#include "Graphics/ImageResource.hpp"
#include "Graphics/Material/StandardResource.hpp"
#include "Graphics/Material/StoreMaterial.hpp"
#include "Graphics/Renderer.hpp"
#include "Scenes/DefinitionResource.hpp"
#include "Types.hpp"
#include "Vulkan/Device.hpp"

namespace EmEn::Graphics::Renderable
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Base::VertexFactory;
	using namespace Scenes;

	bool
	TerrainResource::setMaterial (const std::shared_ptr< Material::Interface > & materialResource) noexcept
	{
		if ( materialResource == nullptr )
		{
			TraceError{ClassId} << "Material smart pointer attached to Renderable '" << this->name() << "' " << this << " is null !";

			return false;
		}

		this->setReadyForInstantiation(false);

		/* Change the material. */
		m_material = materialResource;

		/* The detail window draws the terrain's own material, with the terrain's rasterization. */
		if ( m_detailRenderable != nullptr && !m_detailRenderable->load(m_detailGeometry, m_material, m_rasterizationOptions) )
		{
			TraceWarning{ClassId} << "Terrain '" << this->name() << "': unable to load its detail window, the CDLOD draws the whole ground.";

			m_geometry->enableDetailWindow(false);
			m_detailRenderable.reset();
			m_detailGeometry.reset();
		}

		/* Checks if all is loaded */
		return this->addDependency(m_material);
	}

	size_t
	TerrainResource::visitTriangles (const Base::Math::Space3D::AACuboid< float > & worldRegion, Scenes::GroundTriangleVisitor & visitor) const noexcept
	{
		/* The physics collides with the FULL-resolution grid: the CDLOD levels only change what is drawn far away. */
		if ( m_localData == nullptr )
		{
			return 0;
		}

		return Scenes::visitGridTriangles(*m_localData, worldRegion, visitor);
	}

	bool
	TerrainResource::createGeometryFromLocalData () noexcept
	{
		/* The grid is shared, not copied: the geometry builds its pyramid from it and keeps it for the
		 * clip level updates and the ray-tracing proxy, the physics reads it through getLevelAt(). */
		if ( !m_geometry->load(m_localData, m_parameters) )
		{
			TraceError{ClassId} << "Unable to build the CDLOD geometry of terrain '" << this->name() << "' !";

			return false;
		}

		this->prepareDetailWindow();

		return true;
	}

	void
	TerrainResource::prepareDetailWindow () noexcept
	{
		/* A reload starts from a whole terrain. */
		m_detailRenderable.reset();
		m_detailGeometry.reset();
		m_geometry->enableDetailWindow(false);

		const auto & device = this->serviceProvider().graphicsRenderer().device();

		/* Without VK_EXT_mesh_shader the detail surface would draw its placeholder grid, flat: the CDLOD and its
		 * parallax draw the whole ground. */
		if ( device == nullptr || !device->meshShadersEnabled() )
		{
			TraceInfo{ClassId} << "Terrain '" << this->name() << "': no detail window, the device has no mesh shader. The CDLOD draws the whole ground, its relief is the parallax of the material.";

			return;
		}

		if ( !m_geometry->enableDetailWindow(true) )
		{
			return;
		}

		m_detailGeometry = std::make_shared< Geometry::HeightfieldDetailSurfaceResource >(this->serviceProvider(), this->name() + "DetailWindow", m_geometry);

		if ( !m_detailGeometry->loadFromTerrain() )
		{
			m_detailGeometry.reset();
			m_geometry->enableDetailWindow(false);

			return;
		}

		m_detailRenderable = std::make_shared< MeshResource >(this->serviceProvider(), this->name() + "DetailWindow");
	}

	std::shared_ptr< Abstract >
	TerrainResource::detailRenderable () const noexcept
	{
		return m_detailRenderable;
	}

	float
	TerrainResource::nearestDrawnDistance (const Geometry::LODView & view) const noexcept
	{
		/* The CDLOD leaves the detail window to the companion renderable: its own first quad is at the window's edge. */
		return m_geometry != nullptr ? m_geometry->detailWindowEdgeDistance(view) : 0.0F;
	}

	void
	TerrainResource::updateVisibility (const Vector< 3, float > & worldPosition) noexcept
	{
		/* Logic thread, once per cycle. The clipmap follows the camera on the render thread, every
		 * frame (Geometry::CDLODTerrainResource::updateSurfaceVideoMemory()); only the ray-tracing proxy,
		 * a CPU-built surface, is re-centred from here. */
		m_geometry->updateRayTracingProxy(worldPosition);
	}

	bool
	TerrainResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		/* Create the local data. */
		if ( !m_localData->initializeByGridSize(DefaultGridSize, DefaultGridDivision) )
		{
			Tracer::error(ClassId, "Unable to initialize local data !");

			return this->setLoadSuccess(false);
		}

		/* Create the CDLOD geometry. */
		if ( !this->createGeometryFromLocalData() )
		{
			m_localData->clear();

			return this->setLoadSuccess(false);
		}

		if ( !this->setMaterial(this->serviceProvider().container< Material::StandardResource >()->getDefaultResource()) )
		{
			m_localData->clear();

			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(true);
	}

	bool
	TerrainResource::load (const std::filesystem::path & filepath) noexcept
	{
		const auto rootCheck = FastJSON::getRootFromFile(filepath);

		if ( !rootCheck )
		{
			TraceError{ClassId} << "Unable to parse the resource file " << filepath << " !" "\n";

			static_cast< void >(this->failLoading());

			return false;
		}

		const auto & root = *rootCheck;

		/* NOTE: jsoncpp's member access aborts on anything but an object (or null). */
		if ( !root.isObject() )
		{
			TraceError{ClassId} << "The resource file " << filepath << " does not hold a JSON object !";

			static_cast< void >(this->failLoading());

			return false;
		}

		/* Checks if additional stores before loading (optional) */
		this->serviceProvider().update(root);

		if ( !root.isMember(DefinitionResource::GroundKey) || !root[DefinitionResource::GroundKey].isObject() )
		{
			TraceError{ClassId} << "The key '" << DefinitionResource::GroundKey << "' is not present or not an object !";

			static_cast< void >(this->failLoading());

			return false;
		}

		const auto & groundObject = root[DefinitionResource::GroundKey];
		const auto type = FastJSON::getValue< std::string >(groundObject, FastJSON::TypeKey);

		if ( !type.has_value() )
		{
			TraceError{ClassId} << "The key '" << FastJSON::TypeKey << "' is not present or not a string !";

			static_cast< void >(this->failLoading());

			return false;
		}

		if ( *type != ClassId || !groundObject.isMember(FastJSON::DataKey) )
		{
			Tracer::error(ClassId, "This file doesn't contains a Terrain definition !");

			static_cast< void >(this->failLoading());

			return false;
		}

		return this->load(groundObject[FastJSON::DataKey]);
	}

	bool
	TerrainResource::load (const Json::Value & data) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		/* First, we check every key from JSON data. */

		/* Checks size and division options... */
		const auto gridSize = FastJSON::getValue< float >(data, JKGridSize).value_or(DefaultGridSize);
		const auto gridDivision = FastJSON::getValue< uint32_t >(data, JKGridDivision).value_or(DefaultGridDivision);
		m_parameters.detailDistance = FastJSON::getValue< float >(data, JKGridDetailDistance).value_or(m_parameters.detailDistance);
		m_parameters.patchQuads = FastJSON::getValue< uint32_t >(data, JKGridPatchQuads).value_or(m_parameters.patchQuads);
		m_parameters.clipTexels = FastJSON::getValue< uint32_t >(data, JKGridClipTexels).value_or(m_parameters.clipTexels);

		if ( gridDivision > MaxGridDivision || m_parameters.clipTexels > MaxClipTexels )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "': a division of " << gridDivision << " (at most " << MaxGridDivision << ") or a clip level of " << m_parameters.clipTexels << " texels (at most " << MaxClipTexels << ") is refused !";

			return this->setLoadSuccess(false);
		}

		/* Checks material type. */
		const auto materialType = FastJSON::getValue< std::string >(data, JKMaterialType);

		if ( !materialType || !Material::isStoreMaterial(*materialType) )
		{
			TraceError{ClassId} << "Material resource type '" << materialType.value_or("<missing>") << "' for terrain '" << this->name() << "' is not handled !";

			return this->setLoadSuccess(false);
		}

		/* Then, we actually load the data. */

		/* Create the local data. */
		if ( !m_localData->initializeByGridSize(gridSize, gridDivision) )
		{
			Tracer::error(ClassId, "Unable to initialize local data !");

			return this->setLoadSuccess(false);
		}

		/* The material. */
		const auto materialName = FastJSON::getValue< std::string >(data, JKMaterialName);

		if ( !materialName )
		{
			TraceWarning{ClassId} << "The key '" << JKMaterialName << "' is not present or not a string, using the default material !";
		}

		const auto materialResource = Material::getStoreMaterial(this->serviceProvider(), *materialType, materialName.value_or(Resources::Default));

		if ( !this->setMaterial(materialResource) )
		{
			TraceError{ClassId} << "Unable to use material for Terrain '" << this->name() << "' !";

			return this->setLoadSuccess(false);
		}

		/* After we check after optional parameters. */

		/* Checks for geometry relief generation options. */
		if ( data.isMember(JKHeightMap) )
		{
			if ( auto heightMapping = data[JKHeightMap]; heightMapping.isArray() )
			{
				auto * images = this->serviceProvider().container< ImageResource >();

				for ( const auto & iteration : heightMapping )
				{
					auto imageName = FastJSON::getValue< std::string >(iteration, JKImageName);

					if ( !imageName )
					{
						TraceWarning{ClassId} << "The key '" << JKImageName << "' is not present or not a string !";

						continue;
					}

					auto imageResource = images->getResource(imageName.value(), true);

					if ( imageResource == nullptr )
					{
						TraceWarning{ClassId} << "Image '" << imageName.value() << "' is not available in data stores !";

						continue;
					}

					/* Color inversion if requested. */
					const auto inverse = FastJSON::getValue< bool >(iteration, JKInverse).value_or(false);

					/* Checks for scaling. */
					const auto scale = FastJSON::getValue< float >(iteration, FastJSON::ScaleKey).value_or(1.0F);

					/* Checks the mode for leveling the vertices. */
					const auto modeString = FastJSON::getValidatedStringValue(iteration, FastJSON::ModeKey, PointTransformationModes).value_or("Replace");
					const auto mode = magic_enum::enum_cast< PointTransformationMode >(modeString).value_or(PointTransformationMode::Replace);

					/* Applies the height map on the geometry; the image's pixels are leased for the reading
					 * (docs/subsystems/resources/03 § CPU Copies). */
					if ( const auto lease = imageResource->acquireLocalData(); lease.isValid() )
					{
						m_localData->applyDisplacementMapping(imageResource->data(), inverse ? -scale : scale, mode);
					}
					else
					{
						TraceWarning{ClassId} << "A height map image could not come back (its released CPU copy failed to reload): no displacement !";
					}
				}
			}
			else
			{
				TraceWarning{ClassId} << "The key '" << JKHeightMap << "' is not an array !";
			}
		}

		/* Perlin noise filtering application. */
		if ( data.isMember(JKPerlinNoise) )
		{
			if ( auto noiseFiltering = data[JKPerlinNoise]; noiseFiltering.isArray() )
			{
				for ( const auto & iteration : noiseFiltering )
				{
					/* Size parameter for perlin noise. */
					const auto perlinSize = FastJSON::getValue< float >(iteration, FastJSON::SizeKey).value_or(8.0F);

					/* Height scaling parameter. */
					const auto perlinScale = FastJSON::getValue< float >(iteration, FastJSON::ScaleKey).value_or(1.0F);

					/* Checks the mode for leveling the vertices. */
					const auto modeString = FastJSON::getValidatedStringValue(iteration, FastJSON::ModeKey, PointTransformationModes).value_or("Replace");
					const auto perlinMode = magic_enum::enum_cast< EmEn::Base::VertexFactory::PointTransformationMode >(modeString).value_or(EmEn::Base::VertexFactory::PointTransformationMode::Replace);

					m_localData->applyPerlinNoise(perlinSize, perlinScale, perlinMode);
				}
			}
			else
			{
				TraceWarning{ClassId} << "The key '" << JKPerlinNoise << "' is not an array !";
			}
		}

		/* Checks if the UV multiplier parameter. */
		const auto value = FastJSON::getValue< float >(data, FastJSON::UVMultiplierKey).value_or(1.0F);

		m_localData->setUVMultiplier(value);

		// TODO: Check to enable vertex color from JSON.
		//if ( vertexColorMap != nullptr )
		//	m_geometry->enableVertexColor(vertexColorMap);

		/* Create the CDLOD geometry. */
		if ( !this->createGeometryFromLocalData() )
		{
			m_localData->clear();

			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(true);
	}

	bool
	TerrainResource::load (float gridSize, uint32_t gridDivision, const std::shared_ptr< Material::Interface > & materialResource, const RasterizationOptions & rasterizationOptions, float UVMultiplier) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		/* Create the local data. */
		m_localData->setUVMultiplier(UVMultiplier);

		if ( !m_localData->initializeByGridSize(gridSize, gridDivision) )
		{
			Tracer::error(ClassId, "Unable to initialize local data !");

			return this->setLoadSuccess(false);
		}

		/* Create the CDLOD geometry. */
		if ( !this->createGeometryFromLocalData() )
		{
			m_localData->clear();

			return this->setLoadSuccess(false);
		}

		/* Set rasterization options. */
		m_rasterizationOptions = rasterizationOptions;

		if ( !this->setMaterial(materialResource) )
		{
			TraceError{ClassId} << "Unable to use material for Terrain '" << this->name() << "' !";

			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(true);
	}

	bool
	TerrainResource::loadDiamondSquare (float gridSize, uint32_t gridDivision, const std::shared_ptr< Material::Interface > & materialResource, const DiamondSquareParams< float > & noise, const RasterizationOptions & rasterizationOptions, float UVMultiplier, float shiftHeight) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		/* Diamond-square displaces the grid by recursive halving, so the division must be a power
		 * of two. Rather than failing on a non-power-of-two value, snap UP to the next power of two
		 * so the relief is still generated (zero-failure: the terrain is always produced). */
		const auto division = nextPowerOfTwo(gridDivision);

		if ( division != gridDivision )
		{
			TraceInfo{ClassId} << "The grid division (" << gridDivision << ") is not a power of two; snapped to " << division << " for diamond-square.";
		}

		/* Initialize local data. */
		if ( !m_localData->initializeByGridSize(gridSize, division) )
		{
			Tracer::error(ClassId, "Unable to initialize local data !");

			return this->setLoadSuccess(false);
		}

		/* Apply diamond square algorithm. */
		m_localData->setUVMultiplier(UVMultiplier);
		m_localData->applyDiamondSquare(noise);

		if ( !Utility::isZero(shiftHeight) )
		{
			m_localData->shiftHeight(shiftHeight);
		}

		/* Create the CDLOD geometry. */
		if ( !this->createGeometryFromLocalData() )
		{
			m_localData->clear();

			return this->setLoadSuccess(false);
		}

		/* Set rasterization options. */
		m_rasterizationOptions = rasterizationOptions;

		/* Set material. */
		if ( !this->setMaterial(materialResource) )
		{
			TraceError{ClassId} << "Unable to use material for Terrain '" << this->name() << "' !";

			m_localData->clear();

			return this->setLoadSuccess(false);
		}

		TraceSuccess{ClassId} << "Terrain '" << this->name() << "' loaded!";

		return this->setLoadSuccess(true);
	}

	bool
	TerrainResource::loadPerlinNoise (float gridSize, uint32_t gridDivision, const std::shared_ptr< Material::Interface > & materialResource, const PerlinNoiseParams< float > & noise, const RasterizationOptions & rasterizationOptions, float UVMultiplier, float shiftHeight) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		/* Initialize local data. */
		if ( !m_localData->initializeByGridSize(gridSize, gridDivision) )
		{
			Tracer::error(ClassId, "Unable to initialize local data !");

			return this->setLoadSuccess(false);
		}

		/* Apply perlin noise. */
		m_localData->setUVMultiplier(UVMultiplier);
		m_localData->applyPerlinNoise(noise.size, noise.factor);

		if ( !Utility::isZero(shiftHeight) )
		{
			m_localData->shiftHeight(shiftHeight);
		}

		/* Create the CDLOD geometry. */
		if ( !this->createGeometryFromLocalData() )
		{
			m_localData->clear();

			return this->setLoadSuccess(false);
		}

		/* Set rasterization options. */
		m_rasterizationOptions = rasterizationOptions;

		/* Set material. */
		if ( !this->setMaterial(materialResource) )
		{
			TraceError{ClassId} << "Unable to use material for Terrain '" << this->name() << "' !";

			m_localData->clear();

			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(true);
	}

	bool
	TerrainResource::loadFractalNoise (float gridSize, uint32_t gridDivision, const std::shared_ptr< Material::Interface > & materialResource, const FractalNoiseParams< float > & noise, const std::optional< EdgeFalloffParams< float > > & edgeFalloff, const RasterizationOptions & rasterizationOptions, float UVMultiplier) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( !m_localData->initializeByGridSize(gridSize, gridDivision) )
		{
			Tracer::error(ClassId, "Unable to initialize local data !");

			return this->setLoadSuccess(false);
		}

		m_localData->setUVMultiplier(UVMultiplier);

		if ( !m_localData->applyFractalNoise(noise) )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "': invalid fractal noise (wavelength " << noise.wavelength << ", lacunarity " << noise.lacunarity << ", gain " << noise.gain << ", " << noise.octaves << " octaves) !";

			m_localData->clear();

			return this->setLoadSuccess(false);
		}

		if ( edgeFalloff.has_value() && !m_localData->applyEdgeFalloff(edgeFalloff.value()) )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "': invalid edge falloff (start " << edgeFalloff->start << ", edge height " << edgeFalloff->edgeHeight << ") !";

			m_localData->clear();

			return this->setLoadSuccess(false);
		}

		/* Create the CDLOD geometry. */
		if ( !this->createGeometryFromLocalData() )
		{
			m_localData->clear();

			return this->setLoadSuccess(false);
		}

		/* Set rasterization options. */
		m_rasterizationOptions = rasterizationOptions;

		/* Set material. */
		if ( !this->setMaterial(materialResource) )
		{
			TraceError{ClassId} << "Unable to use material for Terrain '" << this->name() << "' !";

			m_localData->clear();

			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(true);
	}

	bool
	TerrainResource::onDependenciesLoaded (const std::stop_token & /*stopToken*/) noexcept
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

		/* The detail window draws the material's relief: without one it is cancelled, the CDLOD is whole again and the detail
		 * surface draws nothing (detailWindowFor()). How far the relief is geometry follows each view, and always ends
		 * inside the window, whose border is flat and meets the CDLOD. */
		if ( m_detailRenderable != nullptr )
		{
			const auto depth = m_geometry->textureUPerMetre() > 0.0F ? m_material->reliefDepth(1.0F / m_geometry->textureUPerMetre()) : 0.0F;

			if ( depth <= 0.0F )
			{
				TraceInfo{ClassId} << "Terrain '" << this->name() << "': no detail window, the material has no relief. The CDLOD draws the whole ground.";

				m_geometry->enableDetailWindow(false);
			}
			else
			{
				m_geometry->setReliefDepth(depth);

				TraceInfo{ClassId} << "Terrain '" << this->name() << "': mesh-shading detail window enabled, a relief of " << depth * 1000.0F << " mm as geometry up to " << m_geometry->detailWindowSafeRadius(m_geometry->detailWindowMaxQuarters()) << " m at most, by its size on the screen.";
			}
		}

		this->setReadyForInstantiation(true);

		return true;
	}
}
