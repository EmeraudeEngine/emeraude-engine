/*
 * src/Graphics/Renderable/SpriteResource.hpp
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
#include <mutex>
#include <string>
#include <utility>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "Resources/ResourceTrait.hpp"
#include "Resources/Types.hpp"
#include "Tracer.hpp"

/* Forward declarations. */
namespace EmEn::Resources
{
	template< typename resource_t >
	class Container;
}

namespace EmEn::Graphics::Renderable
{
	/**
	 * @brief This class provides a high-level object to describe a sprite (2D) in the 3D world.
	 * @note An animated sprite is ONE quad on 2D texture coordinates: its frame is a layer of its material's texture
	 * array, selected by the frame index of the matrix push constants like every animated material. The animation
	 * has as many frames as that texture (the former limit of 120 was the number of quads baked, one per frame).
	 * @extends EmEn::Graphics::Renderable::Abstract Adds the ability to be rendered in the 3D world.
	 */
	class EMEN_API SpriteResource final : public Abstract
	{
		friend class Resources::Container< SpriteResource >;

		using ResourceTrait::load;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SpriteResource"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::Complex};

			/**
			 * @brief Construct a Sprite resource.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource [std::move].
			 * @param resourceFlags The resource flag bits. Default none.
			 */
			SpriteResource (Resources::AbstractServiceProvider & serviceProvider, std::string name, uint32_t resourceFlags = 0) noexcept
				: Abstract{serviceProvider, std::move(name), IsSprite | resourceFlags}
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
				return nullptr;
			}

			/**
			 * @copydoc EmEn::Graphics::Renderable::Abstract::boundingBox(uint32_t) const
			 * @note ⚠️⚠️ NOT the geometry's box. A billboard is re-oriented toward the camera in the
			 * VERTEX SHADER, so the quad's own bounds — a flat rectangle at Z=0 — describe a shape
			 * that never exists on screen. Culling against it made every sprite vanish at once when
			 * the camera rose above the scene: seen from high up, that flat vertical slab fails the
			 * frustum test while the billboard it stands for is plainly in view.
			 * The volume returned here is the SWEPT one: a cube enclosing the sphere the quad can
			 * occupy under any rotation, which is rotation-invariant and therefore correct for every
			 * camera. It is what lets the render lists cull sprites like anything else instead of
			 * carrying an exemption that only ONE of the two entity paths ever had.
			 */
			[[nodiscard]]
			const Base::Math::Space3D::AACuboid< float > &
			boundingBox () const noexcept override
			{
				return m_geometry != nullptr ?
					m_billboardBoundingBox :
					NullBoundingBox;
			}

			/**
			 * @copydoc EmEn::Graphics::Renderable::Abstract::boundingSphere(uint32_t) const
			 * @note The swept sphere — see boundingBox().
			 */
			[[nodiscard]]
			const Base::Math::Space3D::Sphere< float > &
			boundingSphere () const noexcept override
			{
				return m_geometry != nullptr ?
					m_billboardBoundingSphere :
					NullBoundingSphere;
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

			/** @copydoc EmEn::Resources::ResourceTrait::load(const Json::Value &) */
			bool load (const Json::Value & data) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::memoryOccupied() const noexcept */
			[[nodiscard]]
			size_t
			memoryOccupied () const noexcept override
			{
				return sizeof(*this);
			}

			/**
			 * @brief Loads a sprite resource from a material.
			 * @param material A reference to a material resource smart pointer.
			 * @param centerAtBottom Set the sprite center to the bottom of the quad. Default false.
			 * @param flip Flip the sprite picture. Default false.
			 * @param rasterizationOptions A reference to rasterization options. Defaults.
			 * @return bool
			 */
			bool load (const std::shared_ptr< Material::Interface > & material, bool centerAtBottom = false, bool flip = false, const RasterizationOptions & rasterizationOptions = {}) noexcept;

			/**
			 * @brief Returns the number of frames from the material.
			 * @note Will return 1 if no material is associated.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			frameCount () const noexcept
			{
				if ( m_material == nullptr )
				{
					Tracer::warning(ClassId, "Material is not yet loaded ! Unable to get the Sprite frame count.");

					return 1;
				}

				return m_material->frameCount();
			}

			/**
			 * @brief Returns the duration in milliseconds from the material.
			 * @note Will return 0 if no material is associated.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			duration () const noexcept
			{
				if ( m_material == nullptr )
				{
					Tracer::warning(ClassId, "Material is not yet loaded ! Unable to get the Sprite duration.");

					return 0;
				}

				return m_material->duration();
			}

		private:

			/**
			 * @brief Builds the rotation-invariant culling volumes (m_billboardBoundingSphere / Box) from the loaded
			 * geometry. Called by onDependenciesLoaded(): before it the geometry's box is empty.
			 */
			void computeBillboardVolumes () noexcept;

			/** @copydoc EmEn::Resources::ResourceTrait::onDependenciesLoaded() */
			[[nodiscard]]
			bool onDependenciesLoaded (const std::stop_token & stopToken) noexcept override;

			/**
			 * @brief Prepares the geometry resource for the sprite: ONE quad on 2D texture coordinates.
			 * @note This geometry resource is shared between all sprites of the same anchor and flip, animated or not:
			 * the frame of an animated sprite is the frame index of the matrix push constants, never a property of
			 * the geometry (the ray-traced lane holds every sub-geometry of a renderable in its acceleration structure).
			 * @param centerAtBottom Set the geometry center at the bottom for specific sprites.
			 * @param flip Flip the UV on X axis.
			 * @return bool
			 */
			[[nodiscard]]
			bool prepareGeometry (bool centerAtBottom, bool flip) noexcept;

			/**
			 * @brief Attaches the material resource.
			 * @param materialResource A reference to a material resource smart pointer.
			 * @return bool
			 */
			bool setMaterial (const std::shared_ptr< Material::Interface > & materialResource) noexcept;

			static inline std::mutex s_lockGeometryLoading;

			/** @brief Rotation-invariant volumes covering every orientation the billboard can take. */
			Base::Math::Space3D::AACuboid< float > m_billboardBoundingBox;
			Base::Math::Space3D::Sphere< float > m_billboardBoundingSphere;

			std::shared_ptr< Geometry::Interface > m_geometry;
			std::shared_ptr< Material::Interface > m_material;
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using Sprites = Container< Graphics::Renderable::SpriteResource >;
}
