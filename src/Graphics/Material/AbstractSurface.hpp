/*
 * src/Graphics/Material/AbstractSurface.hpp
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
#include <string>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"

/* Local inclusions for usages. */
#include "Graphics/Material/Interface.hpp"
#include "Graphics/Types.hpp"
#include "Physics/PhysicalMaterial.hpp"

/* Forward declarations. */
namespace EmEn::Resources
{
	class AbstractServiceProvider;
}

namespace EmEn::Graphics::Material
{
	/**
	 * @brief The family level of the materials which describe a SURFACE: what such a material needs of the vertex stage.
	 * @extends EmEn::Graphics::Material::Abstract This is a material in the video memory; this level adds what the
	 * materials of a surface have in common before they differ (the standard material, the material written as a file,
	 * the layered one to come). A beam, a path and the sky are materials without being surfaces: they stay on
	 * Material::Abstract.
	 * @note The needs are single-valued answers read from the resource flag word (TextureEnabled,
	 * UsePrimaryTextureCoordinates, ComputePrimaryTextureCoordinates, PrimaryTextureCoordinatesUses3D,
	 * UseSecondaryTextureCoordinates, UseVertexColors): the flags stay where the program keys read them, so no key
	 * changes with this level (owner, 2026-12-28). A material raises them; checkPrimaryTextureCoordinates() and
	 * checkSecondaryTextureCoordinates() match them with what a geometry gives.
	 * @note Nothing calls these answers through Material::Interface: they left it for this level (owner, 2026-12-28).
	 * @note The level also holds what the materials of a surface wrote twice (owner, 2026-12-28): the physical material
	 * and the blending mode, with their answers to Material::Interface, final. A material decides WHEN its blending is
	 * declared (a request before the creation, a key of its definition) and calls declareBlending(); the cutout
	 * threshold stays the material's, each one stores it its own way (a word of its block, a declared parameter).
	 * @note Thread: the physical material and the blending mode are written by the load, before the material is
	 * created, and read after; no lock.
	 */
	class EMEN_LEAN_API AbstractSurface : public Abstract
	{
		public:

			/** @brief Deleted copy and move. */
			AbstractSurface (const AbstractSurface & copy) noexcept = delete;
			AbstractSurface (AbstractSurface && copy) noexcept = delete;
			AbstractSurface & operator= (const AbstractSurface & copy) noexcept = delete;
			AbstractSurface & operator= (AbstractSurface && copy) noexcept = delete;

			/**
			 * @brief Destructs the surface level.
			 */
			~AbstractSurface () override;

			/** @copydoc EmEn::Graphics::Material::Interface::physicalMaterial() const */
			[[nodiscard]]
			const Physics::PhysicalMaterial &
			physicalMaterial () const noexcept final
			{
				return m_physicalMaterial;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::physicalMaterial() */
			[[nodiscard]]
			Physics::PhysicalMaterial &
			physicalMaterial () noexcept final
			{
				return m_physicalMaterial;
			}

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::blendingMode()
			 * @note BlendingMode::None until a blending is declared (declareBlending()).
			 */
			[[nodiscard]]
			BlendingMode
			blendingMode () const noexcept final
			{
				return this->isFlagEnabled(BlendingEnabled) ? m_blendingMode : BlendingMode::None;
			}

			/**
			 * @brief Returns whether the material is using textures.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			usingTexture () const noexcept
			{
				return this->isFlagEnabled(TextureEnabled);
			}

			/**
			 * @brief Returns whether the material is using primary texture coordinates vertex attributes.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			usingPrimaryTextureCoordinates () const noexcept
			{
				return this->isFlagEnabled(TextureEnabled) && this->isFlagEnabled(UsePrimaryTextureCoordinates);
			}

			/**
			 * @brief Returns whether the material is computing primary texture coordinates from vertices position.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			computesPrimaryTextureCoordinates () const noexcept
			{
				return this->isFlagEnabled(TextureEnabled) && this->isFlagEnabled(ComputePrimaryTextureCoordinates);
			}

			/**
			 * @brief Returns whether the primary texture coordinates are expressed in 3D.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			primaryTextureCoordinatesUses3D () const noexcept
			{
				return this->isFlagEnabled(TextureEnabled) && this->isFlagEnabled(PrimaryTextureCoordinatesUses3D);
			}

			/**
			 * @brief Returns whether the material is using secondary texture coordinates vertex attributes.
			 * @note They are always the geometry's own 2D ones: no material computes them nor reads 3D ones.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			usingSecondaryTextureCoordinates () const noexcept
			{
				return this->isFlagEnabled(TextureEnabled) && this->isFlagEnabled(UseSecondaryTextureCoordinates);
			}

			/**
			 * @brief Returns whether the material is using vertex color attributes.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			usingVertexColors () const noexcept
			{
				return this->isFlagEnabled(UseVertexColors);
			}

		protected:

			/**
			 * @brief Constructs the surface level of a material.
			 * @param serviceProvider A reference to the service provider.
			 * @param name A reference to the name of the resource.
			 * @param resourceFlags The resource flag bits.
			 */
			AbstractSurface (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags) noexcept;

			/**
			 * @brief Declares the surface as blended: raises BlendingEnabled and keeps the mode.
			 * @pre The material is not created yet: the programs and the render lists read the mode once created.
			 * @param mode The blending mode. BlendingMode::None is not a declaration: do not call it for that.
			 */
			void
			declareBlending (BlendingMode mode) noexcept
			{
				this->enableFlag(BlendingEnabled);

				m_blendingMode = mode;
			}

			/**
			 * @brief Gives the level's own state its defaults back: the physical material and the blending mode.
			 * @note The flag word is the material's to reset (resetFlags()): this touches no flag.
			 */
			void
			resetSurface () noexcept
			{
				m_physicalMaterial.reset();
				m_blendingMode = BlendingMode::None;
			}

		private:

			Physics::PhysicalMaterial m_physicalMaterial;
			BlendingMode m_blendingMode{BlendingMode::None};
	};
}
