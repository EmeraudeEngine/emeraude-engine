/*
 * src/Animations/RagdollResource.hpp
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

#include "RagdollResource.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>

/* Local inclusions. */
#include "Animation/RagdollRig.hpp"
#include "Animation/Skeleton.hpp"
#include "BlobTrait.hpp"
#include "Graphics/Geometry/IndexedVertexResource.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/Renderable/SkeletalDataTrait.hpp"
#include "SkeletonDescriptionResource.hpp"
#include "SkeletonResource.hpp"
#include "Tracer.hpp"

namespace EmEn::Animations
{
	namespace
	{
		/**
		 * @brief Returns whether two skeletons have the same joints: a file gives each of its meshes a skeleton of its own.
		 * @param first A skeleton.
		 * @param second Another one.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		haveSameJoints (const SkeletonResource & first, const SkeletonResource & second) noexcept
		{
			return &first == &second || std::ranges::equal(first.skeleton().joints(), second.skeleton().joints(), [] (const auto & one, const auto & other) {
				return one.name == other.name && one.parentIndex == other.parentIndex;
			});
		}
	}

	bool
	RagdollResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		return this->setLoadSuccess(true);
	}

	bool
	RagdollResource::load (const std::filesystem::path & /*filepath*/) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		Tracer::error(ClassId, "The bodies of a character are measured on its meshes, not read from a file !");

		return this->setLoadSuccess(false);
	}

	bool
	RagdollResource::load (const Json::Value & /*data*/) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		Tracer::error(ClassId, "The bodies of a character are measured on its meshes, not read from a document !");

		return this->setLoadSuccess(false);
	}

	bool
	RagdollResource::load (const std::shared_ptr< SkeletonDescriptionResource > & description, std::span< const std::shared_ptr< Graphics::Renderable::Abstract > > renderables) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( !this->addDependency(description) )
		{
			return this->setLoadSuccess(false);
		}

		m_description = description;
		m_renderables.reserve(renderables.size());

		for ( const auto & renderable : renderables )
		{
			if ( renderable == nullptr || renderable->skeletalData() == nullptr || !renderable->skeletalData()->hasSkeletalData() )
			{
				continue;
			}

			if ( !this->addDependency(renderable) )
			{
				return this->setLoadSuccess(false);
			}

			m_renderables.emplace_back(renderable);
		}

		if ( m_renderables.empty() )
		{
			TraceError{ClassId} << "No mesh has a skeleton: there is nothing to make '" << this->name() << "' with !";

			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(true);
	}

	std::shared_ptr< const SkeletonResource >
	RagdollResource::readMeshes (Vertices & vertices) const noexcept
	{
		std::shared_ptr< const SkeletonResource > skeleton;

		for ( const auto & known : m_renderables )
		{
			const auto renderable = known.lock();
			const auto * skeletalData = renderable != nullptr ? renderable->skeletalData() : nullptr;

			if ( skeletalData == nullptr || skeletalData->skeletonResource() == nullptr )
			{
				TraceError{ClassId} << "A mesh of '" << this->name() << "' is gone before its vertices were read !";

				return nullptr;
			}

			if ( skeleton == nullptr )
			{
				skeleton = skeletalData->skeletonResource();
			}
			else if ( !haveSameJoints(*skeleton, *skeletalData->skeletonResource()) )
			{
				TraceError{ClassId} << "The meshes of '" << this->name() << "' have two skeletons with different joints, '" << skeleton->name() << "' and '" << skeletalData->skeletonResource()->name() << "' ('" << renderable->name() << "') !";

				return nullptr;
			}

			const auto geometry = renderable->sharedGeometry(0);
			/* NOTE: Skinned meshes are indexed ones: the loaders make no other. */
			const auto * indexed = geometry != nullptr ? geometry->as< Graphics::Geometry::IndexedVertexResource >() : nullptr;
			const auto lease = indexed != nullptr ? geometry->acquireLocalData() : LocalDataLease{};

			if ( !lease.isValid() )
			{
				TraceError{ClassId} << "The vertices of the mesh '" << renderable->name() << "' cannot be read, '" << this->name() << "' has no size !";

				return nullptr;
			}

			Base::Animation::appendBoundVertices(indexed->localData(), skeletalData->skin(), vertices);
		}

		return skeleton;
	}

	bool
	RagdollResource::onDependenciesLoaded (const std::stop_token & /*stopToken*/) noexcept
	{
		const auto description = m_description.lock();

		/* The neutral resource. */
		if ( description == nullptr )
		{
			return true;
		}

		Vertices vertices;
		const auto skeleton = this->readMeshes(vertices);

		m_renderables.clear();
		m_renderables.shrink_to_fit();

		if ( skeleton == nullptr )
		{
			return false;
		}

		std::string fault;
		auto rig = RagdollRig::build(skeleton->skeleton(), description->description(), vertices, fault);

		if ( !rig.has_value() )
		{
			TraceError{ClassId} << "The bodies of '" << this->name() << "' cannot be made from the description '" << description->name() << "': " << fault << " !";

			return false;
		}

		m_rig = std::make_shared< const RagdollRig >(*std::move(rig));

		return true;
	}

	size_t
	RagdollResource::memoryOccupied () const noexcept
	{
		return sizeof(*this) + (m_rig != nullptr ? sizeof(*m_rig) + m_rig->parts().size_bytes() : 0);
	}
}
