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

#pragma once

/* Project configuration. */
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions for inheritances. */
#include "Resources/ResourceTrait.hpp"

/* Local inclusions for usages. */
#include "Animation/RagdollRig.hpp"
#include "Hash/FNV1a.hpp"
#include "Resources/Types.hpp"

/* Forward declarations. */
namespace EmEn::Resources
{
	template< typename resource_t >
	class Container;
}

namespace EmEn::Graphics::Renderable
{
	class Abstract;
}

namespace EmEn::Animations
{
	class SkeletonDescriptionResource;
	class SkeletonResource;
}

namespace EmEn::Animations
{
	/** @brief The bodies the physics moves a character with, once it is left to fall. */
	using RagdollRig = Base::Animation::RagdollRig< float >;

	/**
	 * @brief The bodies of a kind of character: the parts its skeleton file names (SkeletonDescriptionResource), measured on its meshes.
	 * @note It waits for the meshes: their vertices are read once they are loaded, on a thread of the pool. Made once per kind of character and shared by
	 * its meshes (Graphics::Renderable::SkeletalDataTrait::setRagdoll()).
	 * @note A Physics Asset of Unreal Engine 5, which its editor makes from the same data. Unity: the Ragdoll Wizard, by hand on each character.
	 * @extends EmEn::Resources::ResourceTrait
	 */
	class EMEN_API RagdollResource final : public Resources::ResourceTrait
	{
		friend class Resources::Container< RagdollResource >;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"RagdollResource"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::Complex};

			/**
			 * @brief Constructs a ragdoll resource.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource [std::move].
			 * @param resourceFlags The resource flag bits. Default none.
			 */
			RagdollResource (Resources::AbstractServiceProvider & serviceProvider, std::string name, uint32_t resourceFlags = 0) noexcept
				: ResourceTrait{serviceProvider, std::move(name), resourceFlags}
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

			/** @copydoc EmEn::Resources::ResourceTrait::load()
			 * @note The neutral resource: it has no body, nothing falls with it. */
			bool load () noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const std::filesystem::path &)
			 * @note Refused: it is measured on the meshes, not read. */
			bool load (const std::filesystem::path & filepath) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const Json::Value &)
			 * @note Refused: as from a file. */
			bool load (const Json::Value & data) noexcept override;

			/**
			 * @brief Loads the resource from what describes the character.
			 * @note It fails, with an error that says why, when no mesh has a skeleton, when two have different joints, when the vertices of
			 * one cannot be read, or when the parts are refused (Base::Animation::RagdollRig::build()).
			 * @param description What the parts are.
			 * @param renderables The meshes the character is made of, what it holds among them. Those that are null, or without a skeleton, are left out.
			 * @return bool
			 */
			bool load (const std::shared_ptr< SkeletonDescriptionResource > & description, std::span< const std::shared_ptr< Graphics::Renderable::Abstract > > renderables) noexcept;

			/** @copydoc EmEn::Resources::ResourceTrait::memoryOccupied() const noexcept */
			[[nodiscard]]
			size_t memoryOccupied () const noexcept override;

			/**
			 * @brief Returns the bodies.
			 * @note Any thread.
			 * @return std::shared_ptr< const RagdollRig > Null as long as it is not loaded, and for the neutral resource.
			 */
			[[nodiscard]]
			std::shared_ptr< const RagdollRig >
			rig () const noexcept
			{
				return this->isLoaded() ? m_rig : nullptr;
			}

		private:

			using Vertices = std::vector< Base::Animation::BoundVertex< float > >;

			/** @copydoc EmEn::Resources::ResourceTrait::onDependenciesLoaded() */
			[[nodiscard]]
			bool onDependenciesLoaded (const std::stop_token & stopToken) noexcept override;

			/**
			 * @brief Reads the vertices of every mesh.
			 * @param vertices Receives them.
			 * @return std::shared_ptr< const SkeletonResource > The skeleton of the meshes. Null, with an error, when they cannot be read.
			 */
			[[nodiscard]]
			std::shared_ptr< const SkeletonResource > readMeshes (Vertices & vertices) const noexcept;

			/** @brief What it is made from, until it is loaded. NOTE: Not owned: the meshes hold this resource, and its dependencies hold them meanwhile. */
			std::weak_ptr< const SkeletonDescriptionResource > m_description;
			std::vector< std::weak_ptr< const Graphics::Renderable::Abstract > > m_renderables;
			std::shared_ptr< const RagdollRig > m_rig;
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using Ragdolls = Container< Animations::RagdollResource >;
}
