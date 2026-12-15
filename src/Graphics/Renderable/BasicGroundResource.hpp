/*
 * src/Graphics/Renderable/BasicGroundResource.hpp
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
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"
#include "Scenes/GroundLevelInterface.hpp"

/* Local inclusions for usages. */
#include "Graphics/Geometry/Types.hpp"
#include "Graphics/Geometry/VertexGridResource.hpp"
#include "Hash/FNV1a.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "Resources/Types.hpp"
#include "Tracer.hpp"
#include "VertexFactory/Grid.hpp"

/* Forward declarations. */
namespace EmEn::Resources
{
	class AbstractServiceProvider;
}

namespace EmEn::Resources
{
	template< typename resource_t >
	class Container;
}

namespace EmEn::Graphics::Renderable
{
	/**
	 * @brief The basic ground resource class.
	 * @extends EmEn::Graphics::Renderable::Abstract This class is a renderable object in the 3D world.
	 * @extends EmEn::Scenes::GroundLevelInterface This is the scene ground.
	 */
	class EMEN_LEAN_API BasicGroundResource final : public Abstract, public Scenes::GroundLevelInterface
	{
		friend class Resources::Container< BasicGroundResource >;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"BasicGroundResource"};

			static constexpr auto DefaultSize{1024.0F};
			static constexpr auto DefaultDivision{16};
			static constexpr uint32_t DefaultGeometryFlags{Geometry::EnableTangentSpace | Geometry::EnableVertexColor | Geometry::EnablePrimaryTextureCoordinates | Geometry::EnablePrimitiveRestart};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::Complex};

			/**
			 * @brief Constructs a basic ground resource.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource [std::move].
			 * @param resourceFlags The resource flag bits. Default none.
			 */
			BasicGroundResource (Resources::AbstractServiceProvider & serviceProvider, std::string name, uint32_t resourceFlags = 0) noexcept
				: Abstract{serviceProvider, std::move(name), resourceFlags}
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
				/* NOTE: The geometry is a resource of its own, counted where it is stored. */
				return sizeof(*this);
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
			geometry (uint32_t /*LODLevel*/) const noexcept override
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
				return m_geometry != nullptr ?
					m_geometry->boundingBox() :
					NullBoundingBox;
			}

			/** @copydoc EmEn::Graphics::Renderable::Abstract::boundingSphere() const */
			[[nodiscard]]
			const Base::Math::Space3D::Sphere< float > &
			boundingSphere () const noexcept override
			{
				return m_geometry != nullptr ?
					m_geometry->boundingSphere() :
					NullBoundingSphere;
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
			float getLevelAt (const Base::Math::Vector< 3, float > & worldPosition) const noexcept override;

			/** @copydoc EmEn::Scenes::GroundLevelInterface::getLevelAt(float, float, float) const */
			[[nodiscard]]
			Base::Math::Vector< 3, float > getLevelAt (float positionX, float positionZ, float deltaY) const noexcept override;

			/** @copydoc EmEn::Scenes::GroundLevelInterface::visitTriangles() const */
			[[nodiscard]]
			size_t visitTriangles (const Base::Math::Space3D::AACuboid< float > & worldRegion, Scenes::GroundTriangleVisitor & visitor) const noexcept override;

			/** @copydoc EmEn::Scenes::GroundLevelInterface::getNormalAt() const */
			[[nodiscard]]
			Base::Math::Vector< 3, float > getNormalAt (const Base::Math::Vector< 3, float > & worldPosition) const noexcept override;

			/** @copydoc EmEn::Scenes::GroundLevelInterface::updateVisibility() */
			void
			updateVisibility ([[maybe_unused]] const Base::Math::Vector< 3, float > & worldPosition) noexcept override
			{
				/* NOTE: Nothing to do ... */
			}

			/**
			 * @brief Loads a basic ground by providing a vertex grid geometry for the ground and a material to paint it.
			 * @param vertexGridResource A reference to a vertex grid resource smart-pointer.
			 * @param materialResource A reference to a material resource smart-pointer.
			 * @param rasterizationOptions Rasterization options. Default none.
			 * @return bool
			 */
			bool load (const std::shared_ptr< Geometry::VertexGridResource > & vertexGridResource, const std::shared_ptr< Material::Interface > & materialResource, const RasterizationOptions & rasterizationOptions = {}) noexcept;

			/**
			 * @brief Loads a basic ground by using parameters to generate the ground and a material to paint it.
			 * @param gridSize The size of the whole size of one dimension of the grid. I.e., If the size is 1024, the grid will be from +512 to -512.
			 * @param gridDivision How many cells in one dimension.
			 * @param materialResource A reference to a material smart pointer.
			 * @param rasterizationOptions Rasterization options. Default none.
			 * @param UVMultiplier Texture coordinates multiplier. Default 1.
			 * @return bool
			 */
			bool load (float gridSize, uint32_t gridDivision, const std::shared_ptr< Material::Interface > & materialResource, const RasterizationOptions & rasterizationOptions = {}, float UVMultiplier = 1.0F) noexcept;

			/**
			 * @brief Loads a basic ground by using parameters to generate the ground with a displacement map and a material to paint it.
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
				const auto geometryResource = std::make_shared< Geometry::VertexGridResource >(this->name() + "GridGeometryDisplaced");

				if ( !geometryResource->load(gridSize, gridDivision, UVMultiplier) )
				{
					Tracer::error(ClassId, "Unable to generate a basic ground geometry !");

					return false;
				}

				geometryResource->localData().applyDisplacementMapping(displacementMap, displacementFactor);

				return this->load(geometryResource, materialResource, rasterizationOptions);
			}

			/**
			 * @brief Loads a basic ground by using parameters to generate the ground with diamond square and a material to paint it.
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
			 * @brief Loads a basic ground by using parameters to generate the ground with perlin noise and a material to paint it.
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

		private:

			/** @copydoc EmEn::Resources::ResourceTrait::onDependenciesLoaded() */
			[[nodiscard]]
			bool onDependenciesLoaded (const std::stop_token & stopToken) noexcept override;

			/**
			 * @brief Sets the geometry resource.
			 * @param geometryResource A reference to a geometry resource smart pointer.
			 * @return bool
			 */
			bool setGeometry (const std::shared_ptr< Geometry::VertexGridResource > & geometryResource) noexcept;

			/**
			 * @brief Sets the material resource.
			 * @param materialResource A reference to a material resource smart pointer.
			 * @return bool
			 */
			bool setMaterial (const std::shared_ptr< Material::Interface > & materialResource) noexcept;

			std::shared_ptr< Geometry::VertexGridResource > m_geometry;
			std::shared_ptr< Material::Interface > m_material;
			RasterizationOptions m_rasterizationOptions;
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using BasicGrounds = Container< Graphics::Renderable::BasicGroundResource >;
}
