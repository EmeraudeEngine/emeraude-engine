/*
 * src/Physics/PhysicalMaterial.hpp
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
#include <algorithm>
#include <cmath>
#include <iosfwd>
#include <optional>
#include <string>

/* Forward declarations. */
namespace Json
{
	class Value;
}

namespace EmEn::Physics
{
	/**
	 * @brief What a surface gives a body touching it: the feel of a contact.
	 * @note Every value is finite: friction >= 0 (a Coulomb coefficient, may exceed 1), restitution in [0, 1],
	 * rollingResistance >= 0 (the rolling resistance coefficient: the torque that resists a roll is at most
	 * rollingResistance × the normal load × the rolling radius), tyreGrip >= 0 (the share of a tyre's own grip this
	 * surface gives). PhysicalMaterial::setContact() refuses anything else.
	 */
	struct ContactProperties final
	{
		/** The Coulomb friction coefficient (the engine's former "stickiness"). */
		float friction{0.5F};
		/** The restitution, the share of the approach speed given back (the engine's former "bounciness"). */
		float restitution{0.5F};
		/** The rolling resistance coefficient (0: a roll is never resisted). */
		float rollingResistance{0.0F};
		/** The grip a vehicle's TYRE finds on this surface, relative to the dry asphalt its friction curves describe:
		 * the curves are scaled by it (1: dry asphalt, the curves as they are; ice about 0.1). Separate from the Coulomb
		 * friction of the bodies, which models another pairing (owner decision 2026-12-17; PhysX gives its tyres a
		 * friction per material too). Read by the wheels only: never combined between two bodies. */
		float tyreGrip{1.0F};

		/**
		 * @brief Returns whether every value is in its range.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isValid () const noexcept
		{
			return std::isfinite(friction) && friction >= 0.0F &&
				std::isfinite(restitution) && restitution >= 0.0F && restitution <= 1.0F &&
				std::isfinite(rollingResistance) && rollingResistance >= 0.0F &&
				std::isfinite(tyreGrip) && tyreGrip >= 0.0F;
		}

		/**
		 * @brief Combines the surfaces of the two sides of a contact (owner decisions: physics overhaul P2 for the
		 * friction and the restitution, Box2D's mixing; 2026-12-17 for the rolling resistance).
		 * @note The friction is the geometric mean (a frictionless side makes the contact frictionless), the
		 * restitution and the rolling resistance the larger of the two (a bouncy ball bounces on a dull floor; a rubber
		 * ball keeps its rolling resistance on a floor that declares none). The tyre grip is no property of a pair (a
		 * wheel reads the surface it touches, alone): the combination keeps the neutral 1.
		 * @param sideA A reference to the contact properties of one side.
		 * @param sideB A reference to the contact properties of the other side.
		 * @return ContactProperties
		 */
		[[nodiscard]]
		static
		ContactProperties
		combine (const ContactProperties & sideA, const ContactProperties & sideB) noexcept
		{
			return {
				.friction = std::sqrt(sideA.friction * sideB.friction),
				.restitution = std::max(sideA.restitution, sideB.restitution),
				.rollingResistance = std::max(sideA.rollingResistance, sideB.rollingResistance),
				.tyreGrip = 1.0F
			};
		}

		/** @brief Exact comparison (a stored value against itself, never a computed one). */
		[[nodiscard]]
		bool operator== (const ContactProperties & other) const noexcept = default;
	};

	/** @brief The contact of a body whose material declares none: today's neutral feel (owner decision 2026-12-17). */
	inline constexpr ContactProperties DefaultBodyContact{.friction = 0.5F, .restitution = 0.5F, .rollingResistance = 0.0F, .tyreGrip = 1.0F};

	/** @brief The contact of the static world (the ground, the world box's walls) when its material declares none: the
	 * body's own feel dominates (the former GroundFriction 1.0 / GroundRestitution 0). */
	inline constexpr ContactProperties DefaultStaticWorldContact{.friction = 1.0F, .restitution = 0.0F, .rollingResistance = 0.0F, .tyreGrip = 1.0F};

	/**
	 * @brief The physical material of a surface: the matter it is made of (its density) and the contact it gives.
	 * @note Every graphics material carries one (Graphics::Material::Interface::physicalMaterial()). The contact is
	 * OPTIONAL: a material that declares none leaves the decision to its user (DefaultBodyContact for a body,
	 * DefaultStaticWorldContact for the ground). ⚠️ A graphics material is a SHARED resource: a contact declared on it
	 * applies to every body drawn with it; a per-body feel is the entity's override
	 * (AbstractEntity::setContactProperties()).
	 * @see The state of the art: Box2D v3 b2SurfaceMaterial, PhysX PxMaterial, Jolt PhysicsMaterial.
	 */
	class EMEN_API PhysicalMaterial final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"PhysicalMaterial"};

			/* JSON keys (a material's "PhysicalMaterial" object). */
			static constexpr auto JKPhysicalMaterial{"PhysicalMaterial"};
			static constexpr auto JKDensity{"Density"};
			static constexpr auto JKFriction{"Friction"};
			static constexpr auto JKRestitution{"Restitution"};
			static constexpr auto JKRollingResistance{"RollingResistance"};
			static constexpr auto JKTyreGrip{"TyreGrip"};

			/** @brief The density of a material that declares none (kg/m³, water). */
			static constexpr auto DefaultDensity{1000.0F};

			/**
			 * @brief Constructs a physical material.
			 * @param density The density in kg/m³ (finite, > 0; else DefaultDensity).
			 */
			explicit
			PhysicalMaterial (float density = DefaultDensity) noexcept
				: m_density{std::isfinite(density) && density > 0.0F ? density : DefaultDensity}
			{

			}

			/**
			 * @brief Sets the density of the matter.
			 * @param density The density in kg/m³ (finite, > 0).
			 * @return bool False (and a warning) when refused.
			 */
			bool setDensity (float density) noexcept;

			/**
			 * @brief Returns the density of the matter in kg/m³.
			 * @return float
			 */
			[[nodiscard]]
			float
			density () const noexcept
			{
				return m_density;
			}

			/**
			 * @brief Declares the contact this surface gives.
			 * @param contact A reference to the contact properties (ContactProperties::isValid()).
			 * @return bool False (and a warning) when refused: the previous contact is kept.
			 */
			bool setContact (const ContactProperties & contact) noexcept;

			/**
			 * @brief Withdraws the declared contact: the user's default applies again.
			 */
			void
			clearContact () noexcept
			{
				m_contact.reset();
			}

			/**
			 * @brief Returns the declared contact, if any.
			 * @return const std::optional< ContactProperties > &
			 */
			[[nodiscard]]
			const std::optional< ContactProperties > &
			contact () const noexcept
			{
				return m_contact;
			}

			/**
			 * @brief Returns the declared contact, or a fallback when the material declares none.
			 * @param fallback A reference to the contact of the user's default.
			 * @return ContactProperties
			 */
			[[nodiscard]]
			ContactProperties
			contactOr (const ContactProperties & fallback) const noexcept
			{
				return m_contact.value_or(fallback);
			}

			/**
			 * @brief Reads the material's "PhysicalMaterial" object (trust boundary: a material file).
			 * @note Every key is optional ("Density", "Friction", "Restitution", "RollingResistance", "TyreGrip"). The
			 * contact is declared when one of its four keys is present, the others taking DefaultBodyContact's values. A value of
			 * the wrong type or out of its range refuses the whole object (an error, nothing changed). No object: true,
			 * nothing changed.
			 * @param data A reference to the material's JSON object (its "PhysicalMaterial" member is read).
			 * @return bool False when the object is present and refused.
			 */
			[[nodiscard]]
			bool load (const Json::Value & data) noexcept;

			/**
			 * @brief Resets the density and withdraws the contact.
			 */
			void
			reset () noexcept
			{
				m_density = DefaultDensity;
				m_contact.reset();
			}

		private:

			/**
			 * @brief STL streams printable object.
			 * @param out A reference to the stream output.
			 * @param obj A reference to the object to print.
			 * @return std::ostream &
			 */
			friend EMEN_API std::ostream & operator<< (std::ostream & out, const PhysicalMaterial & obj);

			float m_density{DefaultDensity};
			std::optional< ContactProperties > m_contact;
	};

	/**
	 * @brief Stringifies the object.
	 * @param obj A reference to the object to print.
	 * @return std::string
	 */
	EMEN_API std::string to_string (const PhysicalMaterial & obj) noexcept;
}
