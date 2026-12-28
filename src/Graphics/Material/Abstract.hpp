/*
 * src/Graphics/Material/Abstract.hpp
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
#include <memory>
#include <stop_token>
#include <string>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "Interface.hpp"

/* Local inclusions for usages. */
#include "Constants.hpp"
#include "DirtyFrameRegions.hpp"
#include "Mutex.hpp"
#include "ScopedRegistration.hpp"
#include "StaticVector.hpp"
#include "ThreadSafety.hpp"

/* Forward declarations. */
namespace EmEn::Graphics
{
	class Renderer;
	class SharedUniformBuffer;
}

namespace EmEn::Resources
{
	class AbstractServiceProvider;
}

namespace EmEn::Vulkan
{
	class DescriptorSet;
	class DescriptorSetLayout;
	class LayoutManager;
}

namespace EmEn::Graphics::Material
{
	/**
	 * @brief The family level of the materials: how a material sits in the video memory.
	 * @extends EmEn::Graphics::Material::Interface This is a material: Interface is what the renderer asks of one, this
	 * level is how one answers it.
	 * @note A material is ONE block of values in a shared uniform buffer (the buffer of the materials of its kind), with one
	 * region of that block and one descriptor set per frame in flight: a change of a value raises every region, and the
	 * renderer's flush of frame f rewrites region f only, never a region a submitted frame still reads
	 * (DirtyFrameRegions, Renderer::flushMaterialVideoMemoryUpdates()). The level owns that mechanism and its state — the
	 * seat in the buffer, the layout, the sets, the regions to rewrite, the lock of the values — and makes it final; a
	 * material answers the points of extension below and nothing else.
	 * @note The creation runs in this order, each step stopping it when it fails: prepareCreation(), the seat in the
	 * shared buffer named by getSharedUniformBufferIdentifier(), the layout (descriptorSetLayoutIdentifier(),
	 * declareDescriptorSetLayout()), one set per frame in flight (the block at BlockBinding, then writeDescriptorSet()),
	 * the first upload of every region (blockData()), finishCreation(). A creation stopped at one of the level's own
	 * steps (the seat, the layout, the sets, the first upload) gives back what the previous ones took.
	 * @note Thread: created on a resource pool thread (the dependencies loaded), its values changed from any thread under
	 * propertiesAccess(), flushed on the render thread. The destruction is single-threaded by construction: nothing else
	 * holds the material by then.
	 */
	class EMEN_LEAN_API Abstract : public Interface
	{
		public:

			/** @brief The binding of the material's block in its descriptor set, for every material. */
			static constexpr uint32_t BlockBinding{0};

			/** @brief Deleted copy and move. */
			Abstract (const Abstract & copy) noexcept = delete;
			Abstract (Abstract && copy) noexcept = delete;
			Abstract & operator= (const Abstract & copy) noexcept = delete;
			Abstract & operator= (Abstract && copy) noexcept = delete;

			/**
			 * @brief Destructs the family level: whatever the creation left is released (the seat before its buffer, the
			 * sets before their layout).
			 * @note Here the material is gone already: its own members are destroyed and releaseCreation() is out of reach,
			 * only the level's own state is released. A material calls destroy() in ITS destructor when it overrides
			 * releaseCreation(), and also when it holds what its descriptor sets point to (textures, tables): the sets are
			 * then released before them. Only a material with neither leaves it all to this destructor.
			 */
			~Abstract () override;

			/** @copydoc EmEn::Graphics::Material::Interface::updateVideoMemory() */
			[[nodiscard]]
			bool updateVideoMemory (uint32_t frameIndex) noexcept final EMEN_EXCLUDES(m_propertiesAccess);

			/** @copydoc EmEn::Graphics::Material::Interface::descriptorSetLayout() */
			[[nodiscard]]
			std::shared_ptr< Vulkan::DescriptorSetLayout >
			descriptorSetLayout () const noexcept final
			{
				return m_descriptorSetLayout;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::descriptorSet() */
			[[nodiscard]]
			const Vulkan::DescriptorSet *
			descriptorSet (uint32_t frameIndex) const noexcept final
			{
				return frameIndex < m_descriptorSets.size() ? m_descriptorSets[frameIndex].get() : nullptr;
			}

		protected:

			/**
			 * @brief Constructs the family level of a material.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource [std::move].
			 * @param resourceFlags The resource flag bits.
			 */
			Abstract (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags) noexcept;

			/**
			 * @brief Destroys the material's objects in the video memory.
			 * @note releaseCreation() first, then the level's own state. A material that overrides releaseCreation(), or that
			 * holds what its descriptor sets point to (textures, tables), calls this in its destructor; the others leave it
			 * to the level's destructor.
			 * @pre Called from a destructor only: releaseCreation() runs before the regions are disarmed, which is sound
			 * only while no setter and no flush can reach the material any more.
			 */
			void destroy () noexcept EMEN_EXCLUDES(m_propertiesAccess);

			/**
			 * @brief Returns the lock of the block's values and of everything they are derived from.
			 * @note Taken by the material's setters and getters (any thread), and by the level around blockData() (the
			 * creation's thread, then the render thread). Through a Base::MutexLock only.
			 * @return Base::Mutex &
			 */
			[[nodiscard]]
			Base::Mutex &
			propertiesAccess () const noexcept EMEN_RETURN_CAPABILITY(m_propertiesAccess)
			{
				return m_propertiesAccess;
			}

			/**
			 * @brief Tells that the block's values changed: every region is raised, and the material is registered for the
			 * renderer's flush when it is not registered yet (DirtyFrameRegions).
			 * @note Call it AFTER the change is written and the lock released. Before the creation it does nothing: the
			 * creation's own upload carries the change.
			 */
			void markVideoMemoryDirty () noexcept EMEN_EXCLUDES(m_propertiesAccess);

			/**
			 * @brief Point of extension: creates what the material itself needs on the GPU, before its block is seated.
			 * @note The first step of the creation, the dependencies loaded. A refusal stops the creation: trace the reason
			 * here (nothing more is said, a stop requested by the load is no error). Called WITHOUT the lock of the values,
			 * like every point of extension but blockData(): a material that needs it takes propertiesAccess() itself.
			 * @param renderer A reference to the graphics renderer.
			 * @param stopToken The stop of the load.
			 * @return bool True by default.
			 */
			[[nodiscard]]
			virtual
			bool
			prepareCreation ([[maybe_unused]] Renderer & renderer, [[maybe_unused]] const std::stop_token & stopToken) noexcept EMEN_EXCLUDES(m_propertiesAccess)
			{
				return true;
			}

			/**
			 * @brief Point of extension: returns the identifier of the shared uniform buffer the material's block sits in.
			 * @note Every material answering the same identifier shares ONE buffer, by design: the identifier names the kind
			 * of the material and whatever changes the size of its block, never the material itself.
			 * @return std::string
			 */
			[[nodiscard]]
			virtual std::string getSharedUniformBufferIdentifier () const noexcept EMEN_EXCLUDES(m_propertiesAccess) = 0;

			/**
			 * @brief Point of extension: returns the identifier of the descriptor set layout.
			 * @note Every material answering the same identifier shares ONE layout: whatever makes the bindings or their
			 * stages differ must be part of it.
			 * @param layoutManager A reference to the layout manager (the device tells the stages of the mesh shading).
			 * @param uniformBufferIdentifier The identifier of the shared uniform buffer (getSharedUniformBufferIdentifier()).
			 * @return std::string The buffer's identifier by default.
			 */
			[[nodiscard]]
			virtual
			std::string
			descriptorSetLayoutIdentifier ([[maybe_unused]] const Vulkan::LayoutManager & layoutManager, const std::string & uniformBufferIdentifier) const noexcept EMEN_EXCLUDES(m_propertiesAccess)
			{
				return uniformBufferIdentifier;
			}

			/**
			 * @brief Point of extension: declares every binding of the descriptor set layout, the block's at BlockBinding
			 * first (the stages that read it are the material's).
			 * @note Called only when no material declared that layout before (descriptorSetLayoutIdentifier()).
			 * @note A layout holds Vulkan::DescriptorSetLayout::MaxBindings bindings: a class which can declare more than a
			 * handful asserts its own maximum against it. What the device itself cannot bind is refused by the level right
			 * after this call, with the name of the limit (Vulkan::DescriptorSetLayout::exceededDeviceLimit()).
			 * @param layout The layout to declare, not created yet.
			 * @param meshStages The stages of the mesh shading on this device, 0 without it (Vulkan::Device::meshShadingStages()).
			 * @return bool False when a declaration was refused: the creation stops.
			 */
			[[nodiscard]]
			virtual bool declareDescriptorSetLayout (Vulkan::DescriptorSetLayout & layout, VkShaderStageFlags meshStages) const noexcept EMEN_EXCLUDES(m_propertiesAccess) = 0;

			/**
			 * @brief Point of extension: writes what the material binds beside its block, in the descriptor set of one frame
			 * in flight. The level wrote the block's region at BlockBinding already.
			 * @note Called once per frame in flight, WITHOUT the lock of the values: a material that reads its values here
			 * takes propertiesAccess() itself.
			 * @param descriptorSet The descriptor set, created.
			 * @param region The frame in flight the set belongs to.
			 * @return bool True by default (a material that binds nothing else). A refusal stops the creation: trace it.
			 */
			[[nodiscard]]
			virtual
			bool
			writeDescriptorSet ([[maybe_unused]] Vulkan::DescriptorSet & descriptorSet, [[maybe_unused]] uint32_t region) const noexcept EMEN_EXCLUDES(m_propertiesAccess)
			{
				return true;
			}

			/**
			 * @brief Point of extension: returns the values of the block, as the shared uniform buffer holds them.
			 * @pre The caller holds propertiesAccess(): the level does, around every call.
			 * @return const void * The block: as many bytes as getUniformBlock() declares, valid while the lock is held.
			 */
			[[nodiscard]]
			virtual const void * blockData () const noexcept EMEN_REQUIRES(m_propertiesAccess) = 0;

			/**
			 * @brief Point of extension: ends the creation, the block seated and every region uploaded.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool True by default. A refusal fails the creation: trace it.
			 */
			[[nodiscard]]
			virtual
			bool
			finishCreation ([[maybe_unused]] Renderer & renderer) noexcept EMEN_EXCLUDES(m_propertiesAccess)
			{
				return true;
			}

			/**
			 * @brief Point of extension: releases what the material itself created, FIRST in destroy() — before the regions
			 * are disarmed and the seat freed.
			 * @note Nothing by default. Not called by the level's destructor (the material is gone by then).
			 */
			virtual
			void
			releaseCreation () noexcept EMEN_EXCLUDES(m_propertiesAccess)
			{

			}

		private:

			/** @copydoc EmEn::Graphics::Material::Interface::create() */
			[[nodiscard]]
			bool create (Renderer & renderer, const std::stop_token & stopToken) noexcept final EMEN_EXCLUDES(m_propertiesAccess);

			/**
			 * @brief Returns the shared uniform buffer of the materials answering an identifier, created on first use.
			 * @note Partitioned into one region per frame in flight (Renderer::framesInFlight()), see updateVideoMemory().
			 * @param renderer A reference to the graphics renderer.
			 * @param identifier The identifier of the shared uniform buffer (getSharedUniformBufferIdentifier()).
			 * @return std::shared_ptr< SharedUniformBuffer > Nullptr before the renderer has its frames in flight.
			 */
			[[nodiscard]]
			std::shared_ptr< SharedUniformBuffer > getSharedUniformBuffer (Renderer & renderer, const std::string & identifier) const noexcept;

			/**
			 * @brief Takes the material's seat in the shared uniform buffer.
			 * @param renderer A reference to the graphics renderer.
			 * @param identifier The identifier of the shared uniform buffer.
			 * @return bool
			 */
			[[nodiscard]]
			bool createElementInSharedBuffer (Renderer & renderer, const std::string & identifier) noexcept;

			/**
			 * @brief Gets the descriptor set layout of the material, declared on first use.
			 * @param layoutManager A reference to the layout manager.
			 * @param identifier The identifier of the shared uniform buffer.
			 * @return bool
			 */
			[[nodiscard]]
			bool createDescriptorSetLayout (Vulkan::LayoutManager & layoutManager, const std::string & identifier) noexcept;

			/**
			 * @brief Creates one descriptor set per frame in flight, each on its own region of the block.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool
			 */
			[[nodiscard]]
			bool createDescriptorSet (Renderer & renderer) noexcept;

			/**
			 * @brief Uploads the block into every frame region, at the creation, and arms the tracking of the regions.
			 * @return bool
			 */
			[[nodiscard]]
			bool writeEveryRegion () noexcept EMEN_EXCLUDES(m_propertiesAccess);

			/**
			 * @brief Registers the material for the renderer's next flush.
			 */
			void requestFlush () noexcept;

			/**
			 * @brief Releases the level's own state, in the order the creation's reverse asks. Idempotent.
			 */
			void releaseVideoMemory () noexcept;

			/* NOTE: Guards the block's values and what they are derived from (the material's members): written by the
			 * setters (logic, console, loading threads), read by the flush (render thread). */
			mutable Base::Mutex m_propertiesAccess;
			std::shared_ptr< SharedUniformBuffer > m_sharedUniformBuffer;
			/* The seat in m_sharedUniformBuffer (Ave Robustus II P4): its end frees it. Declared after the buffer. */
			Base::ScopedRegistration m_sharedUBOSeat;
			std::shared_ptr< Vulkan::DescriptorSetLayout > m_descriptorSetLayout;
			/* One per frame in flight, each on its own region of the block (Interface::updateVideoMemory()). */
			Base::StaticVector< std::unique_ptr< Vulkan::DescriptorSet >, MaxFramesInFlight > m_descriptorSets;
			Renderer * m_renderer{nullptr}; ///< Set by create(): the flusher of the changed values (owned by the engine).
			DirtyFrameRegions m_dirtyRegions; ///< The regions still holding an older block, and the flush registration.
			uint32_t m_sharedUBOIndex{0};
	};
}
