/*
 * src/Graphics/Material/Abstract.cpp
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

/* STL inclusions. */
#include <optional>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Material/DirtyFrameRegions.hpp"
#include "Graphics/Material/Interface.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/SharedUBOManager.hpp"
#include "Graphics/SharedUniformBuffer.hpp"
#include "Saphir/Declaration/UniformBlock.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/LayoutManager.hpp"

namespace EmEn::Graphics::Material
{
	using namespace Base;
	using namespace Vulkan;

	Abstract::Abstract (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags) noexcept
		: Interface{serviceProvider, name, resourceFlags}
	{

	}

	Abstract::~Abstract ()
	{
		this->releaseVideoMemory();
	}

	bool
	Abstract::create (Renderer & renderer, const std::stop_token & stopToken) noexcept
	{
		/* The renderer flushes the values changed after the creation. */
		m_renderer = &renderer;

		if ( !this->prepareCreation(renderer, stopToken) )
		{
			return false;
		}

		/* NOTE: A creation which stops at one of the level's own steps gives back what the previous ones took (the seat
		 * in the shared buffer, the layout, the sets): a refused material holds nothing until its destruction. */
		const auto stopCreation = [this] () noexcept {
			this->releaseVideoMemory();

			return false;
		};

		const auto identifier = this->getSharedUniformBufferIdentifier();

		if ( !this->createElementInSharedBuffer(renderer, identifier) )
		{
			TraceError{this->classLabel()} << "Unable to create the data inside the shared uniform buffer '" << identifier << "' for the material '" << this->name() << "' !";

			return stopCreation();
		}

		if ( !this->createDescriptorSetLayout(renderer.layoutManager(), identifier) )
		{
			TraceError{this->classLabel()} << "Unable to create the descriptor set layout for the material '" << this->name() << "' !";

			return stopCreation();
		}

		if ( !this->createDescriptorSet(renderer) )
		{
			TraceError{this->classLabel()} << "Unable to create the descriptor sets for the material '" << this->name() << "' !";

			return stopCreation();
		}

		if ( !this->writeEveryRegion() )
		{
			TraceError{this->classLabel()} << "Unable to upload the initial data of the material '" << this->name() << "' !";

			return stopCreation();
		}

		return this->finishCreation(renderer);
	}

	void
	Abstract::destroy () noexcept
	{
		/* First: the material's own objects and registrations (a reload must not reach a material being destroyed). */
		this->releaseCreation();

		this->releaseVideoMemory();
	}

	void
	Abstract::releaseVideoMemory () noexcept
	{
		/* First: no change registers the material any more. */
		m_dirtyRegions.disarm();

		m_sharedUBOSeat.reset();

		m_descriptorSets.clear();
		m_descriptorSetLayout.reset();
		m_sharedUniformBuffer.reset();
		m_sharedUBOIndex = 0;
		m_renderer = nullptr;
	}

	bool
	Abstract::createElementInSharedBuffer (Renderer & renderer, const std::string & identifier) noexcept
	{
		m_sharedUniformBuffer = this->getSharedUniformBuffer(renderer, identifier);

		if ( m_sharedUniformBuffer == nullptr )
		{
			Tracer::error(this->classLabel(), "Unable to get the shared uniform buffer !");

			return false;
		}

		m_sharedUBOSeat = m_sharedUniformBuffer->addElement(this, m_sharedUBOIndex);

		if ( !m_sharedUBOSeat.active() )
		{
			Tracer::error(this->classLabel(), "Unable to add the material to the shared uniform buffer !");

			return false;
		}

		return true;
	}

	bool
	Abstract::createDescriptorSetLayout (LayoutManager & layoutManager, const std::string & identifier) noexcept
	{
		const auto layoutIdentifier = this->descriptorSetLayoutIdentifier(layoutManager, identifier);

		m_descriptorSetLayout = layoutManager.getDescriptorSetLayout(layoutIdentifier);

		if ( m_descriptorSetLayout != nullptr )
		{
			return true;
		}

		auto newLayout = layoutManager.prepareNewDescriptorSetLayout(layoutIdentifier);
		newLayout->setIdentifier(this->classLabel(), layoutIdentifier, "DescriptorSetLayout");

		if ( !this->declareDescriptorSetLayout(*newLayout, layoutManager.device()->meshShadingStages()) )
		{
			return false;
		}

		/* A set the device cannot bind is refused here, with the name of the limit, rather than by the driver at the
		 * first pipeline which holds it. Necessary, not sufficient: the limits count every set of a pipeline
		 * (Vulkan::DescriptorSetLayout::exceededDeviceLimit()). */
		if ( const auto exceeded = newLayout->exceededDeviceLimit(); exceeded.has_value() )
		{
			TraceError{this->classLabel()} << "The material '" << this->name() << "' declares " << exceeded->declared << " descriptors where this device accepts " << exceeded->accepted << " (" << exceeded->name << "): it cannot be bound !";

			return false;
		}

		if ( !layoutManager.createDescriptorSetLayout(newLayout) )
		{
			return false;
		}

		/* NOTE: Another thread may have registered the same layout first: hold the canonical one. */
		m_descriptorSetLayout = layoutManager.getDescriptorSetLayout(layoutIdentifier);

		return m_descriptorSetLayout != nullptr;
	}

	bool
	Abstract::createDescriptorSet (Renderer & renderer) noexcept
	{
		/* One descriptor set per frame in flight, each on its own region of the block (Interface::updateVideoMemory()).
		 * Everything else they bind is the same in every set. */
		const auto regionCount = m_sharedUniformBuffer->frameCount();

		if ( regionCount > m_descriptorSets.capacity() )
		{
			TraceError{this->classLabel()} << "The shared uniform buffer has " << regionCount << " frame regions, beyond " << m_descriptorSets.capacity() << " for the material '" << this->name() << "' !";

			return false;
		}

		m_descriptorSets.clear();

		for ( uint32_t region = 0; region < regionCount; ++region )
		{
			auto descriptorSet = std::make_unique< DescriptorSet >(renderer.descriptorPool(), m_descriptorSetLayout);
			descriptorSet->setIdentifier(this->classLabel(), this->name(), "DescriptorSet");

			if ( !descriptorSet->create() )
			{
				TraceError{this->classLabel()} << "Unable to create the descriptor set #" << region << " for the material '" << this->name() << "' !";

				return false;
			}

			if ( !descriptorSet->writeUniformBuffer(BlockBinding, m_sharedUniformBuffer->getDescriptorInfoForElement(m_sharedUBOIndex, region)) )
			{
				TraceError{this->classLabel()} << "Unable to write the uniform buffer to the descriptor set #" << region << " of the material '" << this->name() << "' !";

				return false;
			}

			if ( !this->writeDescriptorSet(*descriptorSet, region) )
			{
				return false;
			}

			m_descriptorSets.emplace_back(std::move(descriptorSet));
		}

		return true;
	}

	bool
	Abstract::writeEveryRegion () noexcept
	{
		const MutexLock lock{m_propertiesAccess};

		/* Armed BEFORE the write, under the lock: a change written after this section raises every region and
		 * registers; a change written before it is in this write. */
		m_dirtyRegions.arm(m_sharedUniformBuffer->frameCount());

		for ( uint32_t region = 0; region < m_sharedUniformBuffer->frameCount(); ++region )
		{
			if ( !m_sharedUniformBuffer->writeElementData(m_sharedUBOIndex, region, this->blockData()) )
			{
				return false;
			}
		}

		return true;
	}

	bool
	Abstract::updateVideoMemory (uint32_t frameIndex) noexcept
	{
		bool success = true;

		/* Lowered BEFORE the values are read: a change written during the copy raises the region again. */
		if ( m_dirtyRegions.lower(frameIndex) )
		{
			const MutexLock lock{m_propertiesAccess};

			success = m_sharedUniformBuffer != nullptr && m_sharedUniformBuffer->writeElementData(m_sharedUBOIndex, frameIndex, this->blockData());
		}

		/* The regions of the other frames in flight still hold the older copy: the next flushes rewrite them. */
		if ( m_dirtyRegions.needsAnotherFlush() )
		{
			this->requestFlush();
		}

		return success;
	}

	void
	Abstract::markVideoMemoryDirty () noexcept
	{
		/* Before the creation armed the regions, it writes every region itself. */
		if ( m_dirtyRegions.raiseAll() )
		{
			this->requestFlush();
		}
	}

	void
	Abstract::requestFlush () noexcept
	{
		if ( m_renderer != nullptr )
		{
			m_renderer->requestMaterialVideoMemoryUpdate(std::static_pointer_cast< Interface >(this->weak_from_this().lock()));
		}
	}

	std::shared_ptr< SharedUniformBuffer >
	Abstract::getSharedUniformBuffer (Renderer & renderer, const std::string & identifier) const noexcept
	{
		/* NOTE: The identifier only encodes the material kind and its texture count, so distinct
		 * materials share it by design. As they are loaded concurrently from the resource thread pool,
		 * the buffer MUST be reached through a single atomic get-or-create: a get() then create()
		 * sequence loses the race for every material but one, and a material that cannot reach its
		 * shared uniform buffer fails to load entirely, removing its sub-meshes from the scene. */
		/* One region per frame in flight, each bound by its own descriptor set: before the renderer has its frames, a
		 * material would get one region and no set for the other frames (never drawn, silently). */
		const auto frameCount = renderer.framesInFlight();

		if ( frameCount == 0 )
		{
			TraceError{this->classLabel()} << "The material '" << this->name() << "' is created before the renderer has its frames in flight !";

			return nullptr;
		}

		return renderer.sharedUBOManager().getOrCreateSharedUniformBuffer(identifier, this->getUniformBlock(0, 0).bytes(), frameCount);
	}
}
