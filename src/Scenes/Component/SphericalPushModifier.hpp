/*
 * src/Scenes/Component/SphericalPushModifier.hpp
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
#include "AbstractModifier.hpp"

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"

namespace EmEn::Scenes::Component
{
	/**
	 * @brief Defines a spherical push modifier to make move physical object.
	 * @extends EmEn::Scenes::Component::AbstractModifier The base class for modifier.
	 */
	class EMEN_API SphericalPushModifier final : public AbstractModifier
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SphericalPushModifier"};

			/**
			 * @brief Constructs a spherical push modifier.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 */
			SphericalPushModifier (const std::string & componentName, const AbstractEntity & parentEntity) noexcept
				: AbstractModifier{componentName, parentEntity}
			{

			}

			/** @copydoc EmEn::Scenes::Component::Abstract::getComponentType() */
			[[nodiscard]]
			const char *
			getComponentType () const noexcept override
			{
				return ClassId;
			}

			/**
			 * @brief Returns the unique identifier for this class [Thread-safe].
			 * @return size_t
			 */
			[[nodiscard]]
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(ClassId);
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::processLogics() */
			void processLogics (const Scene & scene) noexcept override;

			/** @copydoc EmEn::Scenes::Component::Abstract::move() */
			void move (const Base::Math::CartesianFrame< float > & worldCoordinates) noexcept override;

			/** @copydoc EmEn::Scenes::Component::Abstract::shouldBeRemoved() */
			[[nodiscard]]
			bool
			shouldBeRemoved () const noexcept override
			{
				return false;
			}

			/** @copydoc EmEn::Scenes::Component::AbstractModifier::getForceAppliedTo(const LocatableInterface &) */
			[[nodiscard]]
			Base::Math::Vector< 3, float > getForceAppliedTo (const LocatableInterface & entity) const noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractModifier::getForceAppliedTo(const Base::Math::CartesianFrame< float > &, float) */
			[[nodiscard]]
			Base::Math::Vector< 3, float > getForceAppliedTo (const Base::Math::CartesianFrame< float > & worldPosition, float radius = 0.0F) const noexcept override;

			/**
			 * @brief Sets the constant push magnitude.
			 * @param magnitude The value
			 */
			void
			setMagnitude (float magnitude) noexcept
			{
				if ( !this->acceptsFinite("setMagnitude", magnitude) )
				{
					return;
				}

				m_magnitude = std::abs(magnitude);
			}

			/**
			 * @brief Returns the constant push magnitude.
			 * @return float
			 */
			[[nodiscard]]
			float
			magnitude () const noexcept
			{
				return m_magnitude;
			}

		private:

			/** @copydoc EmEn::Animations::AnimatableInterface::playAnimation() */
			bool playAnimation (uint8_t animationID, const Base::Variant & value, size_t cycle) noexcept override;

			float m_magnitude{1.0F};
	};
}
