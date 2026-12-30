/*
 * src/Scenes/Constraint/CopyAngle.hpp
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
#include <optional>
#include <string>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"

/* Local inclusions for usages. */
#include "Animation/AngleCopier.hpp"
#include "Hash/FNV1a.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"

/* Forward declarations. */
namespace EmEn::Scenes::Constraint
{
	class Target;
}

namespace EmEn::Scenes::Constraint
{
	/**
	 * @brief Turns a node about one of its axes as something else turns about one of its own, times a ratio: a gear and the next one, a steering
	 * wheel and its wheels, the hands of a clock.
	 *
	 * The angle of the source is the one it makes in what it hangs from, since the constraint was set. Its turns are counted. A source that is
	 * turned already, by a constraint of its own for instance, starts at 0: its offset is not handed on.
	 *
	 * @note Unity: the Rotation Constraint copies the orientation alone, without ratio nor count; Follow does that here, `alongX`, `alongY` and
	 * `alongZ` left out. Unreal Engine 5: a driven bone, on skeletons.
	 */
	class EMEN_API CopyAngle final : public Abstract
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"CopyAngleConstraint"};

			/**
			 * @brief Constructs the constraint.
			 * @param name Its name, unique on its node.
			 * @param source What turns. Its offset is not read.
			 * @param axis The own axis the node turns about: Base::Math::X, Y or Z.
			 * @param settings What is read of the source, and how it is copied.
			 */
			CopyAngle (std::string name, const Target & source, size_t axis, const Base::Animation::AngleCopySettings< float > & settings = {}) noexcept;

			/**
			 * @brief Returns the unique identifier of this class.
			 * @return size_t
			 */
			[[nodiscard]]
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(ClassId);
			}

			/** @copydoc EmEn::Scenes::Constraint::Abstract::kind() const */
			[[nodiscard]]
			const char *
			kind () const noexcept override
			{
				return ClassId;
			}

			/** @copydoc EmEn::Scenes::Constraint::Abstract::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

		private:

			/** @copydoc EmEn::Scenes::Constraint::Abstract::ownFault() const */
			[[nodiscard]]
			std::string ownFault () const noexcept override;

			/** @copydoc EmEn::Scenes::Constraint::Abstract::solve() */
			void solve (const Space & space, Place & place) noexcept override;

			/** @copydoc EmEn::Scenes::Constraint::Abstract::describeOwn() const */
			void describeOwn (Json::Value & object) const noexcept override;

			Base::Animation::AngleCopier< float > m_copier;
			/** @brief The orientation of the source when the constraint was set. */
			std::optional< Base::Math::Quaternion< float > > m_sourceRest;
			size_t m_axis{Base::Math::Z};
			float m_angle{0.0F};
	};
}
