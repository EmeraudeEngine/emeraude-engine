/*
 * src/Graphics/Renderable/TerrainResource.hpp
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

#pragma once

/* Project configuration. */
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"
#include "Scenes/GroundLevelInterface.hpp"

/* Local inclusions for usages. */
#include "Any.hpp"
#include "BlobTrait.hpp"
#include "Graphics/Geometry/CDLODTerrainResource.hpp"
#include "Graphics/Geometry/MaskStroke.hpp"
#include "Hash/FNV1a.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "Resources/ResourceTrait.hpp"
#include "Resources/Types.hpp"
#include "Tracer.hpp"
#include "VertexFactory/Grid.hpp"

/* Forward declarations. */
namespace EmEn::Graphics::Geometry
{
	class HeightfieldDetailSurfaceResource;
}

namespace EmEn::Graphics::Renderable
{
	class MeshResource;
}

namespace EmEn::Resources
{
	template< typename resource_t >
	class Container;
}

namespace EmEn::Graphics::Renderable
{
	/**
	 * @brief The terrain resource class.
	 * @extends EmEn::Graphics::Renderable::Abstract This class is a renderable object in the 3D world.
	 * @extends EmEn::Scenes::GroundLevelInterface This is the scene ground.
	 */
	class EMEN_API TerrainResource final : public Abstract, public Scenes::GroundLevelInterface
	{
		friend class Resources::Container< TerrainResource >;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"TerrainResource"};

			/**
			 * @brief What a terrain tells its observers, beside the codes of every resource (the first one follows them).
			 * @note Emitted on the thread which paints or gives the masks, once the terrain holds them and its locks are
			 * released: an observer which changes a scene from there defers it to the thread which runs that scene.
			 * Each code carries the revision of the masks after its change: two threads which change the masks tell
			 * their observers in no given order, and the revisions give the order the masks took them in.
			 */
			enum TerrainNotificationCode : std::uint8_t
			{
				/** @brief A stroke changed the masks (paintMasks()). Data: a Geometry::MaskPaintNotice. */
				MasksPainted = ResourceTrait::MaxEnum,
				/** @brief The masks were replaced whole (setMasks()). Data: a Geometry::MasksReplacementNotice. */
				MasksReplaced
			};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::Complex};

			static constexpr auto DefaultGridSize{5000.0F}; /* NOTE: 5 kilometer. */
			static constexpr auto DefaultGridDivision{5000U}; /* NOTE: Cell wil be 1 meter. */
			static constexpr auto DefaultUVMultiplier{5000.0F};
			/** @brief The largest division a JSON description may ask for: 16385² heights, 1 GiB. */
			static constexpr auto MaxGridDivision{16384U};
			/** @brief The largest clip level a JSON description may ask for (default 2048). */
			static constexpr auto MaxClipTexels{4096U};

			/**
			 * @brief Constructs a terrain resource.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource [std::move].
			 * @param resourceFlags The resource flag bits. Default none.
			 */
			TerrainResource (Resources::AbstractServiceProvider & serviceProvider, std::string name, uint32_t resourceFlags = 0) noexcept
				: Abstract{serviceProvider, std::move(name), resourceFlags},
				  m_geometry{std::make_shared< Geometry::CDLODTerrainResource >(serviceProvider, this->name() + "CDLOD")},
				  m_localData{std::make_shared< Base::VertexFactory::Grid< float > >()}
			{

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

			/** @copydoc EmEn::Graphics::Renderable::Abstract::subGeometryCount() const */
			[[nodiscard]]
			uint32_t
			subGeometryCount () const noexcept override
			{
				return 1;
			}

			/** @copydoc EmEn::Graphics::Renderable::Abstract::layerCount() const */
			[[nodiscard]]
			uint32_t
			layerCount () const noexcept override
			{
				return 1;
			}

			/** @copydoc EmEn::Graphics::Renderable::Abstract::isOpaque(uint32_t) const */
			[[nodiscard]]
			bool
			isOpaque (uint32_t /*layerIndex*/) const noexcept override
			{
				return m_material != nullptr ? m_material->isOpaque() : true;
			}

			/** @copydoc EmEn::Graphics::Renderable::Abstract::requiresGrabPass(uint32_t) const */
			[[nodiscard]]
			bool
			requiresGrabPass (uint32_t /*layerIndex*/) const noexcept override
			{
				return m_material != nullptr ? m_material->requiresGrabPass() : false;
			}

			/** @copydoc EmEn::Graphics::Renderable::Abstract::geometry(uint32_t) const */
			[[nodiscard]]
			const Geometry::Interface *
			geometry (uint32_t /*LODIndex*/) const noexcept override
			{
				return m_geometry.get();
			}

			/** @copydoc EmEn::Graphics::Renderable::Abstract::material(uint32_t) const */
			[[nodiscard]]
			const Material::Interface *
			material (uint32_t /*layerIndex*/) const noexcept override
			{
				return m_material.get();
			}

			/** @copydoc EmEn::Graphics::Renderable::Abstract::layerRasterizationOptions(uint32_t) const */
			[[nodiscard]]
			const RasterizationOptions *
			layerRasterizationOptions (uint32_t /*layerIndex*/) const noexcept override
			{
				return &m_rasterizationOptions;
			}

			/** @copydoc EmEn::Graphics::Renderable::Abstract::boundingBox() const */
			[[nodiscard]]
			const Base::Math::Space3D::AACuboid< float > &
			boundingBox () const noexcept override
			{
				return m_localData->boundingBox();
			}

			/** @copydoc EmEn::Graphics::Renderable::Abstract::boundingSphere() const */
			[[nodiscard]]
			const Base::Math::Space3D::Sphere< float > &
			boundingSphere () const noexcept override
			{
				return m_localData->boundingSphere();
			}

			/** @copydoc EmEn::Resources::ResourceTrait::classLabel() const */
			[[nodiscard]]
			const char *
			classLabel () const noexcept override
			{
				return ClassId;
			}

			/** @copydoc EmEn::Resources::ResourceTrait::load() */
			bool load () noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const std::filesystem::path &) */
			bool load (const std::filesystem::path & filepath) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const Json::Value &) */
			bool load (const Json::Value & data) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::memoryOccupied() const noexcept */
			[[nodiscard]]
			size_t
			memoryOccupied () const noexcept override
			{
				/* The whole grid's heights on the CPU, plus the geometry's pyramid, node ranges and patch. */
				return (m_localData->pointCount() * sizeof(float)) + (m_geometry != nullptr ? m_geometry->memoryOccupied() : 0);
			}

			/** @copydoc EmEn::Scenes::GroundLevelInterface::asRenderable() */
			[[nodiscard]]
			Abstract *
			asRenderable () noexcept override
			{
				return this;
			}

			/** @copydoc EmEn::Scenes::GroundLevelInterface::asRenderable() const */
			[[nodiscard]]
			const Abstract *
			asRenderable () const noexcept override
			{
				return this;
			}

			/** @copydoc EmEn::Scenes::GroundLevelInterface::getLevelAt(const Base::Math::Vector< 3, float > &) const */
			[[nodiscard]]
			float
			getLevelAt (const Base::Math::Vector< 3, float > & worldPosition) const noexcept override
			{
				return m_localData->getHeightAt(worldPosition[Base::Math::X], worldPosition[Base::Math::Z]);
			}

			/** @copydoc EmEn::Scenes::GroundLevelInterface::getLevelAt(float, float, float) const */
			[[nodiscard]]
			Base::Math::Vector< 3, float >
			getLevelAt (float positionX, float positionZ, float deltaY) const noexcept override
			{
				return {positionX, m_localData->getHeightAt(positionX, positionZ) + deltaY, positionZ};
			}

			/** @copydoc EmEn::Scenes::GroundLevelInterface::visitTriangles() const */
			[[nodiscard]]
			size_t visitTriangles (const Base::Math::Space3D::AACuboid< float > & worldRegion, Scenes::GroundTriangleVisitor & visitor) const noexcept override;

			/** @copydoc EmEn::Scenes::GroundLevelInterface::getNormalAt() const */
			[[nodiscard]]
			Base::Math::Vector< 3, float >
			getNormalAt (const Base::Math::Vector< 3, float > & worldPosition) const noexcept override
			{
				return m_localData->getNormalAt(worldPosition[Base::Math::X], worldPosition[Base::Math::Z]);
			}

			/** @copydoc EmEn::Scenes::GroundLevelInterface::updateVisibility() */
			void updateVisibility (const Base::Math::Vector< 3, float > & worldPosition) noexcept override;

			/** @copydoc EmEn::Scenes::GroundLevelInterface::detailRenderable() const */
			[[nodiscard]]
			std::shared_ptr< Abstract > detailRenderable () const noexcept override;

			/** @copydoc EmEn::Scenes::GroundLevelInterface::nearestDrawnDistance() const */
			[[nodiscard]]
			float nearestDrawnDistance (const Geometry::LODView & view) const noexcept override;

			/**
			 * @brief Sets the knobs of the CDLOD geometry, before loading.
			 * @param parameters The parameters (patch, clip levels, detail distance, morph, ray-tracing proxy).
			 */
			void
			setCDLODParameters (const Geometry::CDLODTerrainParameters & parameters) noexcept
			{
				m_parameters = parameters;
			}

			/**
			 * @brief Returns the knobs of the CDLOD geometry.
			 * @return const Geometry::CDLODTerrainParameters &
			 */
			[[nodiscard]]
			const Geometry::CDLODTerrainParameters &
			CDLODParameters () const noexcept
			{
				return m_parameters;
			}

			/**
			 * @brief Returns the cells a side of the masks the terrain takes: cells / CDLODTerrainParameters::maskCells.
			 * @note Any thread, once the terrain is loaded.
			 * @return uint32_t 0 for a terrain loaded without masks.
			 */
			[[nodiscard]]
			uint32_t
			maskCellCount () const noexcept override
			{
				return m_geometry->maskCellCount();
			}

			/**
			 * @brief Returns the levels of the masks finer than maskCellCount(): CDLODTerrainParameters::maskFineLevels.
			 * @note Any thread, once the terrain is loaded.
			 * @return uint32_t 0 for a terrain loaded without masks.
			 */
			[[nodiscard]]
			uint32_t
			maskFineLevels () const noexcept override
			{
				return m_geometry->maskFineLevels();
			}

			/**
			 * @brief Returns the masks of the terrain as they are now (Geometry::CDLODTerrainResource::masks()).
			 * @note Any thread.
			 * @return std::shared_ptr< const Geometry::HeightfieldMasks > Null without masks.
			 */
			[[nodiscard]]
			std::shared_ptr< const Geometry::HeightfieldMasks >
			masks () const noexcept override
			{
				return m_geometry->masks();
			}

			/**
			 * @brief Gives the terrain its masks, or other ones: what its material reads as 'masks' (a layered
			 * material's painted layers), and what masksAt() answers.
			 * @note Any thread, once the terrain is loaded with CDLODTerrainParameters::maskCells above 0.
			 * @param masks The masks, their pyramid built, of cells / maskCells cells a side; null takes them away.
			 * @return bool False, traced, when the geometry refuses them (Geometry::CDLODTerrainResource::setMasks()).
			 */
			[[nodiscard]]
			bool
			setMasks (const std::shared_ptr< const Geometry::HeightfieldMasks > & masks) noexcept override
			{
				const auto revision = m_geometry->setMasks(masks);

				if ( !revision.has_value() )
				{
					return false;
				}

				this->notify(MasksReplaced, Geometry::MasksReplacementNotice{.masks = masks, .revision = *revision});

				return true;
			}

			/**
			 * @brief Paints a dab or a stroke of a round brush in a mask of the terrain, in place: only the tiles of
			 * the masks the stroke touches are replaced, only the texels it changed are uploaded
			 * (Geometry::CDLODTerrainResource::paintMasks()).
			 * @note Any thread, once the terrain is loaded; two strokes follow each other.
			 * @param stroke The stroke, in metres of the world (the terrain is centred on its origin).
			 * @return std::optional< Geometry::MaskPaint > What changed; nothing, traced, for a terrain loaded without
			 * masks.
			 */
			[[nodiscard]]
			std::optional< Geometry::MaskPaint >
			paintMasks (const Geometry::MaskStroke & stroke) noexcept override
			{
				const auto painted = m_geometry->paintMasks(stroke);

				if ( painted.has_value() && painted->pointCount > 0 )
				{
					this->notify(MasksPainted, Geometry::MaskPaintNotice{.stroke = stroke, .paint = *painted});
				}

				return painted;
			}

			/**
			 * @brief Paints several strokes as one change (Geometry::CDLODTerrainResource::paintMasks() of several
			 * strokes), and tells the observers each stroke which changed something, in their order (MasksPainted).
			 * @note Any thread, once the terrain is loaded.
			 * @param strokes The strokes, in metres of the world, painted in their order.
			 * @param painted Receives what each stroke changed, in the same order. @pre As many as the strokes, or more.
			 * @return bool False, traced, for a terrain loaded without masks or a 'painted' too short: nothing is painted.
			 */
			[[nodiscard]]
			bool
			paintMasks (std::span< const Geometry::MaskStroke > strokes, std::span< Geometry::MaskPaint > painted) noexcept
			{
				if ( !m_geometry->paintMasks(strokes, painted) )
				{
					return false;
				}

				for ( size_t index = 0; index < strokes.size(); ++index )
				{
					if ( painted[index].pointCount > 0 )
					{
						this->notify(MasksPainted, Geometry::MaskPaintNotice{.stroke = strokes[index], .paint = painted[index]});
					}
				}

				return true;
			}

			/**
			 * @brief Returns the four masks at a place of the terrain, from 0 to 1.
			 * @note Any thread.
			 * @param positionX The X of the place in the terrain's own space, in metres.
			 * @param positionZ The Z of the place.
			 * @return Base::Math::Vector< 4, float > Zeros without masks.
			 */
			[[nodiscard]]
			Base::Math::Vector< 4, float >
			masksAt (float positionX, float positionZ) const noexcept override
			{
				return m_geometry->masksAt(positionX, positionZ);
			}

			/**
			 * @brief Returns the bytes sent to the mask clipmap since the terrain was loaded
			 * (Geometry::CDLODTerrainResource::maskUploadedBytes()).
			 * @note Any thread.
			 * @return uint64_t
			 */
			[[nodiscard]]
			uint64_t
			maskUploadedBytes () const noexcept override
			{
				return m_geometry->maskUploadedBytes();
			}

			/**
			 * @brief Loads a parametric terrain with a material.
			 * @param gridSize The size of the whole size of one dimension of the grid. I.e., If the size is 1024, the grid will be from +512 to -512.
			 * @param gridDivision How many cells in one dimension.
			 * @param materialResource A reference to a material resource smart-pointer.
			 * @param rasterizationOptions Rasterization options. Default none.
			 * @param UVMultiplier Texture coordinates multiplier. Default 1.
			 * @return bool
			 */
			bool load (float gridSize, uint32_t gridDivision, const std::shared_ptr< Material::Interface > & materialResource, const RasterizationOptions & rasterizationOptions = {}, float UVMultiplier = 1.0F) noexcept;

			/**
			 * @brief Loads a terrain by using parameters to generate the ground with a displacement map and a material to paint it.
			 * @tparam pixmapData_t The type used within the pixmap.
			 * @param gridSize The size of the whole size of one dimension of the grid. I.e., If the size is 1024, the grid will be from +512 to -512.
			 * @param gridDivision How many cells in one dimension.
			 * @param displacementMap A pixmap to use as a displacement map.
			 * @param displacementFactor Factor of displacement.
			 * @param materialResource A reference to a material smart pointer.
			 * @param rasterizationOptions Rasterization options. Default none.
			 * @param UVMultiplier Texture coordinates multiplier. Default 1.
			 * @return bool
			 */
			template< typename pixmapData_t >
			bool
			load (float gridSize, uint32_t gridDivision, const Base::PixelFactory::Pixmap< pixmapData_t > & displacementMap, float displacementFactor, const std::shared_ptr< Material::Interface > & materialResource, const RasterizationOptions & rasterizationOptions = {}, float UVMultiplier = 1.0F) noexcept requires (std::is_arithmetic_v< pixmapData_t >)
			{
				if ( !this->beginLoading() )
				{
					return false;
				}

				/* 1. Initialize local data. */
				if ( !m_localData->initializeByGridSize(gridSize, gridDivision) )
				{
					Tracer::error(ClassId, "Unable to initialize local data !");

					return this->setLoadSuccess(false);
				}

				/* 2. Apply displacement mapping. */
				m_localData->setUVMultiplier(UVMultiplier);
				m_localData->applyDisplacementMapping(displacementMap, displacementFactor);

				/* 3. Create the CDLOD geometry from local data. */
				if ( !this->createGeometryFromLocalData() )
				{
					m_localData->clear();

					return this->setLoadSuccess(false);
				}

				/* 4. Set material and rasterization options. */
				m_rasterizationOptions = rasterizationOptions;

				if ( !this->setMaterial(materialResource) )
				{
					TraceError{ClassId} << "Unable to use material for Terrain '" << this->name() << "' !";

					m_localData->clear();

					return this->setLoadSuccess(false);
				}

				return this->setLoadSuccess(true);
			}

			/**
			 * @brief Loads a terrain by using parameters to generate the ground with diamond square and a material to paint it.
			 * @param gridSize The size of the whole size of one dimension of the grid. I.e., If the size is 1024, the grid will be from +512 to -512.
			 * @param gridDivision How many cells in one dimension.
			 * @param materialResource A reference to a material smart pointer.
			 * @param noise A reference to a struct.
			 * @param rasterizationOptions Rasterization options. Default none.
			 * @param UVMultiplier Texture coordinates multiplier. Default 1.
			 * @param shiftHeight Apply a shift on each final height. Default none.
			 * @return bool
			 */
			bool loadDiamondSquare (float gridSize, uint32_t gridDivision, const std::shared_ptr< Material::Interface > & materialResource, const Base::VertexFactory::DiamondSquareParams< float > & noise, const RasterizationOptions & rasterizationOptions = {}, float UVMultiplier = 1.0F, float shiftHeight = 0.0F) noexcept;

			/**
			 * @brief Loads a terrain by using parameters to generate the ground with perlin noise and a material to paint it.
			 * @param gridSize The size of the whole size of one dimension of the grid. I.e., If the size is 1024, the grid will be from +512 to -512.
			 * @param gridDivision How many cells in one dimension.
			 * @param materialResource A reference to a material smart pointer.
			 * @param noise A reference to a struct.
			 * @param rasterizationOptions Rasterization options. Default none.
			 * @param UVMultiplier Texture coordinates multiplier. Default 1.
			 * @param shiftHeight Apply a shift on each final height. Default none.
			 * @return bool
			 */
			bool loadPerlinNoise (float gridSize, uint32_t gridDivision, const std::shared_ptr< Material::Interface > & materialResource, const Base::VertexFactory::PerlinNoiseParams< float > & noise, const RasterizationOptions & rasterizationOptions = {}, float UVMultiplier = 1.0F, float shiftHeight = 0.0F) noexcept;

			/**
			 * @brief Loads a terrain from a fractal Brownian motion of Perlin noise (sampled in world units), optionally
			 * sunk toward a height on its border: an island or an archipelago that never ends in a cliff on the map's edge.
			 * @note Base::VertexFactory::Grid::applyFractalNoise() then applyEdgeFalloff(): their refusals (a non-finite or
			 * out-of-range parameter) fail the load, with a log.
			 * @param gridSize The size of one dimension of the grid (the grid spans ±gridSize / 2).
			 * @param gridDivision How many cells in one dimension.
			 * @param materialResource A reference to a material smart pointer.
			 * @param noise The fractal noise.
			 * @param edgeFalloff The border falloff, none to keep the noise up to the border.
			 * @param rasterizationOptions Rasterization options. Default none.
			 * @param UVMultiplier Texture coordinates multiplier. Default 1.
			 * @return bool
			 */
			bool loadFractalNoise (float gridSize, uint32_t gridDivision, const std::shared_ptr< Material::Interface > & materialResource, const Base::VertexFactory::FractalNoiseParams< float > & noise, const std::optional< Base::VertexFactory::EdgeFalloffParams< float > > & edgeFalloff, const RasterizationOptions & rasterizationOptions = {}, float UVMultiplier = 1.0F) noexcept;

		private:

			/** @copydoc EmEn::Resources::ResourceTrait::onDependenciesLoaded() */
			[[nodiscard]]
			bool onDependenciesLoaded (const std::stop_token & stopToken) noexcept override;

			/**
			 * @brief Sets a material.
			 * @param materialResource A reference to a material smart pointer.
			 * @return bool
			 */
			bool setMaterial (const std::shared_ptr< Material::Interface > & materialResource) noexcept;

			/**
			 * @brief Hands the full grid to the CDLOD geometry, which builds its height pyramid and quadtree.
			 * @note THE single site every load path ends in. The grid is shared, never copied: it is also
			 * what getLevelAt() answers the physics with.
			 * @return bool
			 */
			[[nodiscard]]
			bool createGeometryFromLocalData () noexcept;

			/**
			 * @brief Cuts the DETAIL WINDOW out of the CDLOD and creates its companion renderable, where the device draws
			 * mesh shaders (engine item mesh-shading-surface-on-heightfield, owner decisions 2026-09-28).
			 * @note Created early, before the material is known, so the scene sees the companion when it registers its
			 * visuals; onDependenciesLoaded() cancels the window when the material turns out to have no relief to
			 * displace, or a relief reaching past the window's border.
			 */
			void prepareDetailWindow () noexcept;

			std::shared_ptr< Geometry::CDLODTerrainResource > m_geometry;
			std::shared_ptr< Geometry::HeightfieldDetailSurfaceResource > m_detailGeometry; ///< The detail window, null without mesh shaders.
			std::shared_ptr< MeshResource > m_detailRenderable; ///< Its companion renderable (GroundLevelInterface::detailRenderable()).
			std::shared_ptr< Material::Interface > m_material;
			std::shared_ptr< Base::VertexFactory::Grid< float > > m_localData; ///< The whole grid; read-only once loaded, shared with the geometry.
			RasterizationOptions m_rasterizationOptions;
			Geometry::CDLODTerrainParameters m_parameters;
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using Terrains = Container< Graphics::Renderable::TerrainResource >;
}
