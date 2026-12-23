/*
 * src/Physics/BodyPhysicalProperties.hpp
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
#include <iosfwd>
#include <optional>
#include <string>

/* Third-party inclusions. */
#ifndef JSON_USE_EXCEPTION
#define JSON_USE_EXCEPTION 0
#endif
#include "json/json.h"

/* Local inclusions for inheritances. */
#include "ObservableTrait.hpp"

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"
#include "Physics.hpp"

namespace EmEn::Physics
{
	/**
	 * @brief Class defining the physical properties of a BODY: its mass, its inertia, its centre of mass and how the
	 * air drags it.
	 * @note What its surface gives a contact (friction, restitution, rolling resistance) is not the body's: it is the
	 * physical material's (Physics::PhysicalMaterial, Physics::ContactProperties), read by
	 * AbstractEntity::contactProperties() (owner decision 2026-12-17).
	 * @note [OBS][SHARED-OBSERVABLE]
	 * @extends EmEn::Base::ObservableTrait This notifies each physical property changes.
	 */
	class EMEN_API BodyPhysicalProperties final : public Base::ObservableTrait
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"BodyPhysicalProperties"};

			/* JSON keys */
			static constexpr auto MassKey{"Mass"};
			static constexpr auto FrontalAreaKey{"FrontalArea"};
			static constexpr auto DragCoefficientKey{"DragCoefficient"};
			static constexpr auto AngularDragCoefficientKey{"AngularDragCoefficient"};
			static constexpr auto InertiaKey{"Inertia"};

			/* Variables defaults. */
			static constexpr auto DefaultMass{0.0F};
			static constexpr auto DefaultFrontalArea{0.0F};
			static constexpr auto DefaultDragCoefficient{DragCoefficient::Sphere< float >};
			static constexpr auto DefaultAngularDragCoefficient{0.1F};

			/** @brief Observable notification codes. */
			enum NotificationCode : std::uint8_t
			{
				MassChanged,
				FrontalAreaChanged,
				DragCoefficientChanged,
				AngularDragCoefficientChanged,
				InertiaTensorChanged,
				CenterOfMassChanged,
				PropertiesChanged,
				/* Enumeration boundary. */
				MaxEnum
			};

			/**
			 * @brief Constructs a default body physical properties.
			 */
			BodyPhysicalProperties () noexcept = default;

			/**
			 * @brief Constructs a body physical properties.
			 * @param mass The mass in kilograms.
			 * @param frontalArea The area the body presents to the air, in square metres (the drag's reference area).
			 * @param dragCoefficient The drag coefficient.
			 * @param angularDragCoefficient The angular drag coefficient.
			 * @param inertiaTensor An explicit inertia tensor, or nothing (`{}`, the default) to derive it from the
			 * collision shape and the mass (physics overhaul P3, decision 8c).
			 */
			explicit
			BodyPhysicalProperties (float mass, float frontalArea, float dragCoefficient, float angularDragCoefficient, const std::optional< Base::Math::Matrix< 3, float > > & inertiaTensor = std::nullopt) noexcept
				: m_mass{mass},
				m_inverseMass{mass > 0.0F ? 1.0F / mass : 0.0F},
				m_frontalArea{frontalArea},
				m_dragCoefficient{dragCoefficient},
				m_angularDragCoefficient{angularDragCoefficient},
				m_inertiaTensor{inertiaTensor}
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

			/**
			 * @brief Sets the mass of the body.
			 * @note An authored mass wins: the body no longer follows the density of its material (setMassFromVolume()),
			 * even when the value is the one it already had.
			 * @param value The mass in kilograms, finite and non-negative (else refused with a warning).
			 * @param fireEvents Controls whether event are fired or not when setting the property. Default true.
			 * @return bool
			 */
			bool setMass (float value, bool fireEvents = true) noexcept;

			/**
			 * @brief Makes the mass FOLLOW the matter: solid volume × density, now and each time the density is told
			 * again (updateMassFromDensity()).
			 * @note For a body built while its material may still be loading: the density given here is provisional, the
			 * entity tells the material's own once it is published (AbstractEntity::updateEntityProperties()). An authored
			 * mass (setMass(), setProperties() with a mass) ends it.
			 * @param volume The volume of matter in cubic metres, finite and non-negative (else refused with a warning).
			 * @param density The density in kg/m³, finite and positive (else refused with a warning).
			 * @param fireEvents Controls whether event are fired or not when setting the property. Default true.
			 * @return bool Whether the mass changed.
			 */
			bool setMassFromVolume (float volume, float density, bool fireEvents = true) noexcept;

			/**
			 * @brief Computes the mass again from the solid volume, when the mass follows the matter.
			 * @note Does nothing on an authored mass. Never notifies: the caller is the entity deriving its own properties.
			 * @param density The density in kg/m³, finite and positive (else refused with a warning).
			 * @return bool Whether the mass changed.
			 */
			bool updateMassFromDensity (float density) noexcept;

			/**
			 * @brief Returns the volume of matter the mass follows, or nothing when the mass is authored.
			 * @return const std::optional< float > & Cubic metres.
			 */
			[[nodiscard]]
			const std::optional< float > &
			solidVolume () const noexcept
			{
				return m_solidVolume;
			}

			/**
			 * @brief Returns the mass of the body in kilograms.
			 * @return float
			 */
			[[nodiscard]]
			float
			mass () const noexcept
			{
				return m_mass;
			}

			/**
			 * @brief Returns the inverse of the mass of the body.
			 * @note This value is precomputed from mass.
			 * @return float
			 */
			[[nodiscard]]
			float
			inverseMass () const noexcept
			{
				return m_inverseMass;
			}

			/**
			 * @brief Returns whether the mass is null.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isMassNull () const noexcept
			{
				return m_mass <= 0.0F;
			}

			/**
			 * @brief Sets the frontal area of the body in square metres: the area it presents to the air, the drag's
			 * reference area.
			 * @param value The area in square metres, finite and non-negative (else refused with a warning).
			 * @param fireEvents Controls whether event are fired or not when setting the property. Default true.
			 * @return bool
			 */
			bool setFrontalArea (float value, bool fireEvents = true) noexcept;

			/**
			 * @brief Returns the frontal area of the body in square metres.
			 * @return float
			 */
			[[nodiscard]]
			float
			frontalArea () const noexcept
			{
				return m_frontalArea;
			}

			/**
			 * @brief Sets the drag coefficient of the body.
			 * @note Use constants from EmEn::Physics::DragCoefficient namespace.
			 * @param value The coefficient, finite and non-negative (else refused with a warning).
			 * @param fireEvents Controls whether event are fired or not when setting the property. Default true.
			 * @return bool
			 */
			bool setDragCoefficient (float value, bool fireEvents = true) noexcept;

			/**
			 * @brief Returns the drag coefficient of the body.
			 * @return float
			 */
			[[nodiscard]]
			float
			dragCoefficient () const noexcept
			{
				return m_dragCoefficient;
			}

			/**
			 * @brief Sets the angular drag coefficient of the body.
			 * @note This is a damping factor applied to angular velocity. Higher values = more damping.
			 * @param value The coefficient (0.0 = no drag, 1.0 = full stop; NaN or out of range: refused with a warning).
			 * @param fireEvents Controls whether event are fired or not when setting the property. Default true.
			 * @return bool
			 */
			bool setAngularDragCoefficient (float value, bool fireEvents = true) noexcept;

			/**
			 * @brief Returns the angular drag coefficient.
			 * @return float
			 */
			[[nodiscard]]
			float
			angularDragCoefficient () const noexcept
			{
				return m_angularDragCoefficient;
			}

			/**
			 * @brief Sets an EXPLICIT moment of inertia tensor (about the centre of mass, in the body's axes).
			 * @note Without one, the physics derives it from the collision shape and the mass
			 * (`Physics::localInverseInertia()`); set one only for a body whose mass is not spread like its shape.
			 * @param inertiaTensor A 3x3 inertia tensor matrix (diagonal for symmetric bodies), finite, with a
			 * non-negative diagonal (else refused with a warning).
			 * @param fireEvents Controls whether event are fired or not when setting the property. Default true.
			 * @return bool
			 */
			bool setInertiaTensor (const Base::Math::Matrix< 3, float > & inertiaTensor, bool fireEvents = true) noexcept;

			/**
			 * @brief Removes the explicit inertia tensor: the physics derives it from the collision shape again.
			 * @param fireEvents Controls whether event are fired or not when setting the property. Default true.
			 * @return bool Whether there was an explicit tensor.
			 */
			bool resetInertiaTensor (bool fireEvents = true) noexcept;

			/**
			 * @brief Returns the explicit moment of inertia tensor, or nothing when it is derived from the shape.
			 * @return const std::optional< Base::Math::Matrix< 3, float > > &
			 */
			[[nodiscard]]
			const std::optional< Base::Math::Matrix< 3, float > > &
			inertiaTensor () const noexcept
			{
				return m_inertiaTensor;
			}

			/**
			 * @brief Sets an EXPLICIT centre of mass, in the body's frame (metres, the entity's local axes, scaled with
			 * its frame like the collision shape).
			 * @note Without one, the centre of mass is the collision shape's centroid
			 * (CollisionModelInterface::centerOfMassOffset()). Set one for a body whose mass is not spread like its shape
			 * (a car: low, and behind or ahead of its box's middle): the body turns about it, and gravity, the contacts and
			 * a vehicle's wheels act about it (`Physics::localCenterOfMass()`). The derived inertia tensor stays the
			 * shape's, taken about this point: set an explicit one (setInertiaTensor()) for an exact tensor.
			 * @param centerOfMass The centre of mass, finite (else refused with a warning).
			 * @param fireEvents Controls whether event are fired or not when setting the property. Default true.
			 * @return bool Whether it changed.
			 */
			bool setCenterOfMass (const Base::Math::Vector< 3, float > & centerOfMass, bool fireEvents = true) noexcept;

			/**
			 * @brief Removes the explicit centre of mass: the collision shape's centroid again.
			 * @param fireEvents Controls whether event are fired or not when setting the property. Default true.
			 * @return bool Whether there was an explicit centre of mass.
			 */
			bool resetCenterOfMass (bool fireEvents = true) noexcept;

			/**
			 * @brief Returns the explicit centre of mass (the body's frame, unscaled), or nothing when it is the
			 * collision shape's centroid.
			 * @return const std::optional< Base::Math::Vector< 3, float > > &
			 */
			[[nodiscard]]
			const std::optional< Base::Math::Vector< 3, float > > &
			centerOfMass () const noexcept
			{
				return m_centerOfMass;
			}

			/**
			 * @brief Sets physical properties at once.
			 * @param mass The mass in kilograms.
			 * @param frontalArea The frontal area in square metres.
			 * @param dragCoefficient The drag coefficient.
			 * @param angularDragCoefficient The angular drag coefficient.
			 * @param inertiaTensor An explicit inertia tensor, or nothing (`{}`) to derive it from the collision shape.
			 * @return bool
			 */
			bool setProperties (float mass, float frontalArea, float dragCoefficient, float angularDragCoefficient, const std::optional< Base::Math::Matrix< 3, float > > & inertiaTensor) noexcept;

			/**
			 * @brief Sets physical properties at once from JSON data.
			 * @note Reads the keys Mass, FrontalArea, DragCoefficient and AngularDragCoefficient (finite numbers, each checked by its setter; an absent key keeps its value). The inertia tensor is set from
			 * code only (setInertiaTensor()): InertiaKey is not read.
			 * @param data A reference to a JSON value (an object).
			 * @return bool
			 */
			bool setProperties (const Json::Value & data) noexcept;

			/**
			 * @brief Sets physical properties at once from another one, its explicit centre of mass and the solid volume
			 * its mass follows included.
			 * @param other A reference to another properties.
			 * @return bool
			 */
			bool
			setProperties (const BodyPhysicalProperties & other) noexcept
			{
				/* NOTE: Read first (other may be this object) and written last: an authored mass forgets the volume. */
				const auto solidVolume = other.m_solidVolume;

				auto changes = this->setProperties(other.m_mass, other.m_frontalArea, other.m_dragCoefficient, other.m_angularDragCoefficient, other.m_inertiaTensor);

				m_solidVolume = solidVolume;

				if ( other.m_centerOfMass.has_value() ? this->setCenterOfMass(other.m_centerOfMass.value()) : this->resetCenterOfMass() )
				{
					changes = true;
				}

				return changes;
			}

			/**
			 * @brief Merges physical properties. Mass will be summed, the bigger frontal area will be kept and the drag coefficients will be averaged.
			 * @note Two explicit inertia tensors are summed (exact for a common centre of mass); one explicit tensor
			 * is kept; none stays derived. Two explicit centres of mass are averaged by mass; one is kept; none stays the
			 * shape's. The summed mass is authored: it follows no material any more.
			 * @warning  This is an approximation method.
			 * @note This method do not trigger any notification.
			 * @param other A reference to PhysicalProperties.
			 */
			void merge (const BodyPhysicalProperties & other) noexcept;

			/** @brief Resets properties to zero. */
			void
			reset () noexcept
			{
				m_mass = DefaultMass;
				m_inverseMass = 0.0F;
				m_frontalArea = DefaultFrontalArea;
				m_dragCoefficient = DefaultDragCoefficient;
				m_angularDragCoefficient = DefaultAngularDragCoefficient;
				m_inertiaTensor.reset();
				m_centerOfMass.reset();
				m_solidVolume.reset();
			}

		private:

			/**
			 * @brief Writes the mass and its inverse, without touching the solid volume.
			 * @param value The mass in kilograms (checked: finite, non-negative).
			 * @return bool Whether the mass changed. False (and a warning) when refused.
			 */
			bool writeMass (float value) noexcept;

			/**
			 * @brief STL streams printable object.
			 * @param out A reference to the stream output.
			 * @param obj A reference to the object to print.
			 * @return std::ostream &
			 */
			friend EMEN_API std::ostream & operator<< (std::ostream & out, const BodyPhysicalProperties & obj);

			float m_mass{DefaultMass};
			float m_inverseMass{0.0F};
			float m_frontalArea{DefaultFrontalArea};
			float m_dragCoefficient{DefaultDragCoefficient};
			float m_angularDragCoefficient{DefaultAngularDragCoefficient};
			/** Nothing = derived from the collision shape and the mass (P3). */
			std::optional< Base::Math::Matrix< 3, float > > m_inertiaTensor;
			/** Nothing = the collision shape's centroid. */
			std::optional< Base::Math::Vector< 3, float > > m_centerOfMass;
			/** Nothing = the mass is authored; else the volume (m³) it is computed from (setMassFromVolume()). */
			std::optional< float > m_solidVolume;
	};

	/**
	 * @brief Stringifies the object.
	 * @param obj A reference to the object to print.
	 * @return std::string
	 */
	EMEN_API std::string to_string (const BodyPhysicalProperties & obj) noexcept;
}
