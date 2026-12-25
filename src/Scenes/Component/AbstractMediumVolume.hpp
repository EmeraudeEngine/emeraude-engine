/*
 * src/Scenes/Component/AbstractMediumVolume.hpp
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
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Vector.hpp"

/* Forward declarations. */
namespace EmEn::Scenes
{
	class AbstractEntity;
	class Scene;
}

namespace EmEn::Scenes::Component
{
	/**
	 * @brief The common level of every participating medium placed in the world by its entity, in an oriented box.
	 * @note Owner decision (2026-12-24): one registry (Scenes::MediumVolumeSet) and one march
	 * (Graphics::Effects::Atmosphere::VolumetricMedia) for all of them, so that two media crossing each other are one.
	 * @note The entity IS the volume's frame: its position is the centre of the box, its orientation turns it and its scale
	 * stretches it. The renderer reads that frame from the PUBLISHED entity state.
	 * @note What a volume is made of is its exact class: `volume.as< CloudVolume >()`.
	 * @note ⚠️ A medium is NOT SOLID. Its render box drives the culling and, by default, the collision model too
	 * (@ref localBoundingBox() follows @ref renderBoundingBox()): the entity carrying it must be made non-collidable
	 * (`AbstractEntity::setCollidable(false)`), which keeps the bounding primitives the editor picks on.
	 * @extends EmEn::Scenes::Component::Abstract The base class for each entity component.
	 */
	class EMEN_API AbstractMediumVolume : public Abstract
	{
		public:

			/** @brief The families of media: each one has its quota, its settings and its place in the march. */
			enum class Family : uint8_t
			{
				/** @brief It scatters the light of the sun and of the sky, and shadows the ground. */
				Cloud,
				/** @brief It burns: it emits (AbstractCombustionVolume). */
				Combustion
			};

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			AbstractMediumVolume (const AbstractMediumVolume & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			AbstractMediumVolume (AbstractMediumVolume && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return AbstractMediumVolume &
			 */
			AbstractMediumVolume & operator= (const AbstractMediumVolume & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return AbstractMediumVolume &
			 */
			AbstractMediumVolume & operator= (AbstractMediumVolume && copy) noexcept = delete;

			/**
			 * @brief Destructs the medium volume.
			 * @note A concrete class which registers something in the scene releases it in ITS destructor.
			 */
			~AbstractMediumVolume () override;

			/** @copydoc EmEn::Scenes::Component::Abstract::renderBoundingBox() const */
			[[nodiscard]]
			const Base::Math::Space3D::AACuboid< float > &
			renderBoundingBox () const noexcept override
			{
				return m_boundingBox;
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::move() */
			void
			move (const Base::Math::CartesianFrame< float > & /*worldCoordinates*/) noexcept override
			{
				/* NOTE: Nothing to follow here: the renderer reads the entity's published frame. */
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::shouldBeRemoved() */
			[[nodiscard]]
			bool
			shouldBeRemoved () const noexcept override
			{
				return false;
			}

			/**
			 * @brief Returns the family of the medium [THREAD-SAFE: never changes].
			 * @return Family
			 */
			[[nodiscard]]
			virtual Family family () const noexcept = 0;

			/**
			 * @brief Returns the half extents of the unscaled box, in metres [THREAD-SAFE: never changes].
			 * @return const Base::Math::Vector< 3, float > &
			 */
			[[nodiscard]]
			const Base::Math::Vector< 3, float > &
			halfExtents () const noexcept
			{
				return m_halfExtents;
			}

			/**
			 * @brief Joins a scene: registers what the march reads (a texture in the bindless set), if anything.
			 * @note Called by Scenes::MediumVolumeSet::add().
			 * @param scene A reference to the scene.
			 */
			virtual void createOnHardware (Scene & scene) noexcept = 0;

			/**
			 * @brief Leaves the scene: frees what createOnHardware() registered. Idempotent.
			 * @note Called by Scenes::MediumVolumeSet::remove().
			 */
			virtual void destroyFromHardware () noexcept = 0;

		protected:

			/**
			 * @brief Constructs the common part of a medium volume.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 * @param halfExtents The half extents of the unscaled box, in metres.
			 */
			AbstractMediumVolume (const std::string & componentName, const AbstractEntity & parentEntity, const Base::Math::Vector< 3, float > & halfExtents) noexcept;

		private:

			/** @copydoc EmEn::Scenes::Component::Abstract::onSuspend() */
			void onSuspend () noexcept override { }

			/** @copydoc EmEn::Scenes::Component::Abstract::onWakeup() */
			void onWakeup () noexcept override { }

			Base::Math::Vector< 3, float > m_halfExtents;
			Base::Math::Space3D::AACuboid< float > m_boundingBox;
	};
}
