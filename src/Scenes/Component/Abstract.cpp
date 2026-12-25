/*
 * src/Scenes/Component/Abstract.cpp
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

#include "Abstract.hpp"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "CoreTypes.hpp"
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "Physics/MovableTrait.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/Scene.hpp"
#include "Tracer.hpp"

namespace EmEn::Scenes::Component
{
	void
	Abstract::traceNonFiniteValue (const char * setter) const noexcept
	{
		TraceError{this->getComponentType()} << "Component '" << this->name() << "': " << setter << "() refused a non-finite value (NaN or infinity), the previous one is kept.";
	}

	using namespace Base;
	using namespace Base::Math;
	using namespace Audio;
	using namespace Graphics;
	using namespace Physics;

	constexpr auto TracerTag{"EntityComponent"};

	bool
	Abstract::initialize (const Json::Value & /*unused*/) noexcept
	{
		Tracer::warning(TracerTag, "This entity didn't reimplement the JSON initialization method !");

		return false;
	}

	bool
	Abstract::isParentEntityMovable () const noexcept
	{
		return m_parentEntity.hasMovableAbility();
	}

	void
	Abstract::onAnimationAdded () noexcept
	{
		m_parentEntity.requestLogics();
	}

	const EngineContext &
	Abstract::engineContext () const noexcept
	{
		return m_parentEntity.parentScene().engineContext();
	}

	const Renderable::Abstract *
	Abstract::getRenderable () const noexcept
	{
		const auto renderableInstance = this->getRenderableInstance();

		if ( renderableInstance == nullptr )
		{
			return nullptr;
		}

		return renderableInstance->renderable();
	}

	CartesianFrame< float >
	Abstract::getWorldCoordinates () const noexcept
	{
		return m_parentEntity.getWorldCoordinates();
	}

	Vector< 3, float >
	Abstract::getWorldVelocity () const noexcept
	{
		const auto * movable = m_parentEntity.getMovableTrait();

		if ( movable == nullptr )
		{
			return {};
		}

		return movable->getWorldVelocity();
	}

	bool
	Abstract::isOrderedBefore (const Abstract & left, const Abstract & right) noexcept
	{
		const auto leftEntity = left.m_parentEntity.creationNumber();
		const auto rightEntity = right.m_parentEntity.creationNumber();

		if ( leftEntity != rightEntity )
		{
			return leftEntity < rightEntity;
		}

		return left.m_linkOrdinal < right.m_linkOrdinal;
	}
}
