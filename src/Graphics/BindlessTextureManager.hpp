/*
 * src/Graphics/BindlessTextureManager.hpp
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
#include <array>
#include <cstdint>
#include <memory>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "Constants.hpp"
#include "ServiceInterface.hpp"

/* Local inclusions for usages. */
#include "Mutex.hpp"
#include "ThreadSafety.hpp"

namespace EmEn::Vulkan
{
	class Device;
	class DescriptorPool;
	class DescriptorSet;
	class DescriptorSetLayout;
	class TextureInterface;
}

namespace EmEn::Scenes
{
	class BindlessTextureSet;
}

namespace EmEn::Graphics
{
	class Renderer;

	/**
	 * @brief The bindless texture manager service.
	 * @note This manager provides a global descriptor set with arrays of textures
	 * that can be indexed dynamically in shaders using non-uniform indexing.
	 * @extends EmEn::ServiceInterface This is a service.
	 */
	class EMEN_API BindlessTextureManager final : public ServiceInterface
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"BindlessTextureManagerService"};

			/** @brief Reserved slots for global resources (IBL, environment, etc.).
			 * @warning Each slot is an index into ONE typed array: cube slots index
			 * texturesCube[] (TextureCubeBinding), 2D slots index textures2D[]
			 * (Texture2DBinding). The numbering restarts per array. */

			/* Cube array (texturesCube[]) reserved slots: the scene's IBL, ONE GROUP PER FRAME IN FLIGHT (2026-11-03,
			 * owner decision). Frame f reads slots iblSlotBase(f) + the offsets below, and only frame f's
			 * syncTextureSet() writes them: the frame that last read them has completed (its fence was waited), so a
			 * submitted frame never sees a later frame's IBL — one rewritten group used to be read by frames still
			 * pending on the GPU (graphics doc 13-12 § 43, AMD round 6). Every reader adds the frame's base, carried by
			 * the view block (iblSlotBase) or by the effect's own per-frame block. */
			static constexpr uint32_t EnvironmentCubemapSlot = 0;
			static constexpr uint32_t IrradianceCubemapSlot = 1;
			static constexpr uint32_t PrefilteredCubemapSlot = 2;
			/** @brief The cube slots of one frame's IBL group (the three offsets above). */
			static constexpr uint32_t IBLSlotsPerFrame = 3;
			/** @brief The cube slots the IBL groups span: one group per frame in flight. */
			static constexpr uint32_t IBLReservedCubeSlots = IBLSlotsPerFrame * static_cast< uint32_t >(MaxFramesInFlight);

			/* 2D array (textures2D[]) reserved slots. */
			static constexpr uint32_t BRDFLutSlot = 3;
			static constexpr uint32_t GrabPassSlot = 4;
			static constexpr uint32_t GrabPassDepthSlot = 5;

			/* First slot available for scene-dynamic textures (all arrays).
			 * @warning This is the DEFAULT, not the effective value: a device whose budget cannot
			 * host it falls back to MinimalFirstDynamicSlot. Never use it to seed a slot cursor —
			 * use firstDynamicSlot(), which is what Scenes::BindlessTextureSet is handed. */
			static constexpr uint32_t FirstDynamicSlot = 16;

			static_assert(FirstDynamicSlot >= IBLReservedCubeSlots, "The default reserved region hosts every frame's IBL group.");

			/** @brief Number of slots the named reserved slots above actually span.
			 * @note The numbering is shared across arrays — cube uses 0-2, 2D uses 3-5 — so an array
			 * carrying any named slot must host the whole 0-5 range, and none of them needs more.
			 * The gap between this and FirstDynamicSlot is headroom for future named slots, and it
			 * is the first thing given up on a constrained device. */
			static constexpr uint32_t ReservedSlotCount = 6;

			/** @brief First dynamic slot used when the budget cannot host the default one.
			 * @note Gives up the reserved headroom, not a named slot: every slot below is still
			 * addressable, so no reserved-slot write changes meaning. */
			static constexpr uint32_t MinimalFirstDynamicSlot = ReservedSlotCount;

			/** @brief Dynamic entries any allocating array keeps beyond its reserved region. */
			static constexpr uint32_t MinDynamicSlotsPerArray = 8;

			/** @brief Desired (uncapped) texture counts per type.
			 * @warning These are a TARGET, not the effective capacity. The descriptor table is
			 * sized at initialization from the device's update-after-bind budget — see
			 * computeCapacities() and the maxTextures*() accessors. Never use these constants to
			 * bound a slot index; use the accessors. */
			static constexpr uint32_t DesiredMaxTextures1D = 256;
			static constexpr uint32_t DesiredMaxTextures2D = 4096;
			static constexpr uint32_t DesiredMaxTextures3D = 256;
			static constexpr uint32_t DesiredMaxTexturesCube = 256;
			static constexpr uint32_t DesiredMaxTexturesCubeArray = 64;
			/** @brief The 2D array textures (sampler2DArray): the three arrays a ray reads of every layered material it may
			 * hit (albedo, data, normal), and the mask clipmap of every surface which gives masks to one. */
			static constexpr uint32_t DesiredMaxTextures2DArray = 64;

			/** @brief Capacities used when the device budget cannot host the desired ones.
			 * @note The five secondary arrays take a fixed floor and the 2D array — by far the most
			 * used — absorbs whatever the budget leaves. On an Apple M6 (MoltenVK, 1212 descriptors)
			 * this yields 32/908/64/128/32/16 (1D, 2D, 3D, cube, cube array, 2D array).
			 * @note The 3D array holds every cloud of a scene (Graphics::MaxCloudVolumes), the two textures
			 * of the smoke's shadow, and what the scene brings of its own: Scenes::Scene checks it at compile time. */
			static constexpr uint32_t ReducedMaxTextures1D = 32;
			static constexpr uint32_t ReducedMaxTextures3D = 64;
			static constexpr uint32_t ReducedMaxTexturesCube = 128;
			static constexpr uint32_t ReducedMaxTexturesCubeArray = 32;
			/** @brief Five layered materials (three arrays each) and one surface's masks. */
			static constexpr uint32_t ReducedMaxTextures2DArray = 16;

			/** @brief Floor for an allocating array under the default reserved region. */
			static constexpr uint32_t MinTexturesPerArray = FirstDynamicSlot + MinDynamicSlotsPerArray;

			/** @brief Capacities of the MINIMAL profile, for a virtualised or otherwise tiny device.
			 * @note Only three arrays allocate dynamic slots past a reserved region (2D, cube, cube array — see
			 * Scenes::BindlessTextureSet); the 1D, 3D and 2D array arrays carry no named slot, so they keep a
			 * token capacity rather than a reserved region (the last one: one layered material and one surface's masks). Measured
			 * need on an Apple Paravirtual device (GitHub Actions macOS runner): a 96-descriptor
			 * budget, of which OtherSetsSamplerHeadroom leaves 64.
			 * @warning A device that cannot host even this cannot run the engine's bindless design;
			 * initialization fails loudly rather than rendering garbage. */
			static constexpr uint32_t MinimalMaxTextures1D = 4;
			static constexpr uint32_t MinimalMaxTextures3D = 4;
			static constexpr uint32_t MinimalMaxTextures2DArray = 4;
			static constexpr uint32_t MinimalTexturesPerDynamicArray = MinimalFirstDynamicSlot + MinDynamicSlotsPerArray;
			/** @brief The cube array of the minimal profile: every frame's IBL group, then the dynamic floor (its first
			 * dynamic slot stays past the groups, firstDynamicCubeSlot()). */
			static constexpr uint32_t MinimalMaxTexturesCube = IBLReservedCubeSlots + MinDynamicSlotsPerArray;

			/** @brief Sampler budget left to the OTHER descriptor sets of a pipeline layout.
			 * @note The update-after-bind pipeline-layout VUIDs (03022, 03036) sum the sampler
			 * descriptors of EVERY set in pSetLayouts — including non-UAB ones such as the
			 * post-process input sets — so the bindless table must not claim the whole device
			 * budget. 32 covers the widest input set the engine builds today (SSR/RTGI resolve). */
			static constexpr uint32_t OtherSetsSamplerHeadroom = 32;

			/** @brief Binding points in the descriptor set layout. */
			static constexpr uint32_t Texture1DBinding = 0;
			static constexpr uint32_t Texture2DBinding = 1;
			static constexpr uint32_t Texture3DBinding = 2;
			static constexpr uint32_t TextureCubeBinding = 3;
			static constexpr uint32_t TextureCubeArrayBinding = 4;
			/** @brief `sampler2DArray textures2DArray[]`: no reserved slot, the first one is 0. */
			static constexpr uint32_t Texture2DArrayBinding = 5;

			/**
			 * @brief Constructs a bindless textures manager service.
			 * @param renderer A reference to the graphics renderer.
			 */
			explicit BindlessTextureManager (Renderer & renderer) noexcept;

			/**
			 * @brief Destructs the bindless textures manager service.
			 * @note Declared here and defined out-of-line (not implicit): the class is exported
			 * (EMEN_API), which forces MSVC to instantiate the destructor at the class definition
			 * point in every TU. It destroys a std::unique_ptr< Vulkan::DescriptorSet > held by
			 * pointer to a forward-declared (incomplete) type, so the deleter needs the complete
			 * type — only visible in BindlessTextureManager.cpp. See docs/windows-export-api.md
			 * § "exported pimpl".
			 */
			~BindlessTextureManager () override;

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			BindlessTextureManager (const BindlessTextureManager & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			BindlessTextureManager (BindlessTextureManager && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return BindlessTextureManager &
			 */
			BindlessTextureManager & operator= (const BindlessTextureManager & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return BindlessTextureManager &
			 */
			BindlessTextureManager & operator= (BindlessTextureManager && copy) noexcept = delete;

			/**
			 * @brief Sets the device that will be used with this manager.
			 * @param device A reference to a device smart pointer.
			 */
			void setDevice (const std::shared_ptr< Vulkan::Device > & device) noexcept;

			/**
			 * @brief Returns the first slot available for scene-dynamic textures.
			 * @note Valid after service initialization; before that, the default. Whoever allocates
			 * dynamic slots MUST seed its cursors from here rather than from FirstDynamicSlot: on a
			 * constrained device the reserved headroom is given up to fit the table.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			firstDynamicSlot () const noexcept
			{
				return m_firstDynamicSlot;
			}

			/**
			 * @brief Returns the first slot available for scene-dynamic CUBE textures: past every frame's IBL group, even
			 * when the minimal profile lowered firstDynamicSlot().
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			firstDynamicCubeSlot () const noexcept
			{
				return m_firstDynamicSlot > IBLReservedCubeSlots ? m_firstDynamicSlot : IBLReservedCubeSlots;
			}

			/**
			 * @brief Returns the first cube slot of a frame's IBL group (EnvironmentCubemapSlot and the others are offsets
			 * from it).
			 * @pre frameIndex < MaxFramesInFlight.
			 * @param frameIndex The frame in flight (Renderer::currentFrameIndex()).
			 * @return uint32_t
			 */
			[[nodiscard]]
			static
			constexpr
			uint32_t
			iblSlotBase (uint32_t frameIndex) noexcept
			{
				return IBLSlotsPerFrame * frameIndex;
			}

			/**
			 * @brief Returns the effective capacity of the 1D texture array.
			 * @note Valid after service initialization; before that, the desired capacity.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			maxTextures1D () const noexcept
			{
				return m_maxTextures1D;
			}

			/**
			 * @brief Returns the effective capacity of the 2D texture array.
			 * @note Valid after service initialization; before that, the desired capacity.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			maxTextures2D () const noexcept
			{
				return m_maxTextures2D;
			}

			/**
			 * @brief Returns the effective capacity of the 3D texture array.
			 * @note Valid after service initialization; before that, the desired capacity.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			maxTextures3D () const noexcept
			{
				return m_maxTextures3D;
			}

			/**
			 * @brief Returns the effective capacity of the Cube texture array.
			 * @note Valid after service initialization; before that, the desired capacity.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			maxTexturesCube () const noexcept
			{
				return m_maxTexturesCube;
			}

			/**
			 * @brief Returns the effective capacity of the CubeArray texture array.
			 * @note Valid after service initialization; before that, the desired capacity.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			maxTexturesCubeArray () const noexcept
			{
				return m_maxTexturesCubeArray;
			}

			/**
			 * @brief Returns the effective capacity of the array of 2D array textures.
			 * @note Valid after service initialization; before that, the desired capacity.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			maxTextures2DArray () const noexcept
			{
				return m_maxTextures2DArray;
			}

			/**
			 * @brief Returns how many consecutive 2D slots a texture holds in a scene's bindless set: MaxFramesInFlight
			 * for an animated texture (TextureResource::AnimatedTexture2D), 1 otherwise.
			 * @note An animated texture's slot is rewritten at every frame with the current animation frame's view, and a
			 * SUBMITTED frame reads a slot when the GPU runs it: one slot per frame in flight, each frame writing only
			 * its own (owner decision 2026-12-15; the per-frame IBL groups follow the same rule). Decided by the type,
			 * not the frame count: the count is unknown while the texture loads, and the slots are reserved at
			 * registration.
			 * @param texture A reference to the texture.
			 * @return uint32_t
			 */
			[[nodiscard]]
			static uint32_t texture2DSlotCount (const Vulkan::TextureInterface & texture) noexcept;

			/**
			 * @brief Mirrors the active scene's bindless texture set into the descriptor table.
			 * @note This is the single entry point through which scene textures reach the GPU
			 * descriptor table. The manager READS the per-scene Scenes::BindlessTextureSet — the
			 * scene never writes the manager directly. Called every frame for the active scene
			 * (handles newly added textures and per-frame animated-texture frame swaps) and on
			 * scene activation. Dynamic slots not present in the set are simply left untouched;
			 * they are never sampled because materials/lights only reference occupied slots.
			 * The scene's IBL goes to the group of the frame being recorded only (iblSlotBase()).
			 * @pre frameIndex < MaxFramesInFlight.
			 * @param frameIndex The frame in flight being recorded (Renderer::currentFrameIndex()).
			 * @param set A reference to the active scene's bindless texture set.
			 * @param sceneTimeMS The active scene lifetime in milliseconds (for animated textures).
			 */
			void syncTextureSet (uint32_t frameIndex, const Scenes::BindlessTextureSet & set, uint32_t sceneTimeMS) const noexcept;

			/**
			 * @brief Clears, in the GPU descriptor table, the slots occupied by a scene's set.
			 * @note Called when a scene stops being active (Scenes::Manager::disableActiveScene),
			 * so the global descriptor set no longer references that scene's textures/samplers
			 * before they may be destroyed (otherwise vkDestroySampler/Image fire
			 * "currently in use by VkDescriptorSet"). Each freed dynamic slot is overwritten with
			 * an engine-owned dummy texture; every frame's IBL group is reset to the default
			 * cubemap. Hitch-free: NO device waitIdle here (the leaving scene's textures stay alive
			 * while dormant). ⚠️ A frame still pending on the GPU reads the rewritten slots
			 * (UPDATE_AFTER_BIND does not freeze a submitted frame's descriptors), accepted at a scene switch (graphics
			 * doc 06-6 § Slots rewritten while frames are in flight). The drain that protects destruction is in
			 * Scenes::Manager::deleteScene, before the scene is erased.
			 * @param set A reference to the leaving scene's bindless texture set.
			 */
			void clearTextureSet (const Scenes::BindlessTextureSet & set) const noexcept;

			/**
			 * @brief Updates a specific slot in the 1D texture array.
			 * @note Use this for reserved slots (environment maps, etc.).
			 * @param index The index of the slot to update.
			 * @param texture A reference to the texture interface.
			 * @return bool True if successful.
			 */
			[[nodiscard]]
			bool updateTexture1D (uint32_t index, const Vulkan::TextureInterface & texture) const noexcept;

			/**
			 * @brief Updates a specific slot in the 2D texture array.
			 * @note Use this for reserved slots (environment maps, etc.).
			 * @param index The index of the slot to update.
			 * @param texture A reference to the texture interface.
			 * @return bool True if successful.
			 */
			[[nodiscard]]
			bool updateTexture2D (uint32_t index, const Vulkan::TextureInterface & texture) const noexcept;

			/**
			 * @brief Updates a specific slot in the 3D texture array.
			 * @note Use this for reserved slots (environment maps, etc.).
			 * @param index The index of the slot to update.
			 * @param texture A reference to the texture interface.
			 * @return bool True if successful.
			 */
			[[nodiscard]]
			bool updateTexture3D (uint32_t index, const Vulkan::TextureInterface & texture) const noexcept;

			/**
			 * @brief Updates a specific slot in the cubemap texture array.
			 * @note Use this for reserved slots (environment maps, etc.).
			 * @param index The index of the slot to update.
			 * @param texture A reference to the texture interface.
			 * @return bool True if successful.
			 */
			[[nodiscard]]
			bool updateTextureCube (uint32_t index, const Vulkan::TextureInterface & texture) const noexcept;

			/**
			 * @brief Updates a specific slot in the cube array texture array.
			 * @param index The index of the slot to update.
			 * @param texture A reference to the texture interface.
			 * @return bool True if successful.
			 */
			[[nodiscard]]
			bool updateTextureCubeArray (uint32_t index, const Vulkan::TextureInterface & texture) const noexcept;

			/**
			 * @brief Updates a specific slot in the 2D texture array from a raw descriptor info.
			 * @note Use this when the texture source is not a TextureInterface (e.g., grab pass depth).
			 * @param index The index of the slot to update.
			 * @param descriptorInfo The Vulkan descriptor image info to write.
			 * @return bool True if successful.
			 */
			[[nodiscard]]
			bool updateTexture2DFromDescriptorInfo (uint32_t index, const VkDescriptorImageInfo & descriptorInfo) const noexcept;

			/**
			 * @brief Returns the descriptor set for binding during rendering.
			 * @return const Vulkan::DescriptorSet *
			 */
			[[nodiscard]]
			/**
			 * @brief Returns the descriptor set for binding during rendering.
			 * @return const Vulkan::DescriptorSet *
			 */
			[[nodiscard]]
			const Vulkan::DescriptorSet * descriptorSet () const noexcept;

			/**
			 * @brief Returns the descriptor set layout for pipeline creation.
			 * @return std::shared_ptr< Vulkan::DescriptorSetLayout >
			 */
			[[nodiscard]]
			/**
			 * @brief Returns the descriptor set layout for pipeline creation.
			 * @return std::shared_ptr< Vulkan::DescriptorSetLayout >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::DescriptorSetLayout > descriptorSetLayout () const noexcept;

		private:

			/** @copydoc EmEn::ServiceInterface::onInitialize() */
			bool onInitialize () noexcept override;

			/** @copydoc EmEn::ServiceInterface::onTerminate() */
			bool onTerminate () noexcept override;

			/**
			 * @brief Sizes the five texture arrays against the device's update-after-bind budget.
			 * @note A COMBINED_IMAGE_SAMPLER descriptor is charged to BOTH the sampler and the
			 * sampled-image update-after-bind limits, per set AND per stage. Desktop drivers
			 * advertise budgets in the millions and get the desired capacities; MoltenVK is capped
			 * at 1024 samplers by Metal's argument-buffer limit (sampled images stay at 1M), so it
			 * falls back to the reduced profile. Declaring more than the budget is not a validation
			 * nitpick: it is a hard Metal limit and undefined behaviour on any device.
			 * @return bool False if the device cannot host even the absolute floor.
			 */
			[[nodiscard]]
			bool computeCapacities () noexcept;

			/**
			 * @brief Picks the desired, reduced or minimal profile for a descriptor budget.
			 * @param deviceBudget The budget, in descriptors, before the headroom reserved for other sets.
			 * @param limitName The name of the device limit that sets it (traced).
			 * @return bool False if the budget cannot host even the absolute floor.
			 */
			[[nodiscard]]
			bool applyBudget (uint32_t deviceBudget, const char * limitName) noexcept;

			/**
			 * @brief Asks the device whether the layout of the current capacities can be created
			 * (vkGetDescriptorSetLayoutSupport, with the same bindings, binding flags and layout flags as
			 * createDescriptorSetLayout()).
			 * @note A layout of more than maxPerSetDescriptors descriptors must be confirmed this way
			 * (VUID-vkCreateDescriptorSetLayout-support-09582): MoltenVK on an Apple M6 reports 1212 and
			 * refuses the desired 4928, while it accepts the update-after-bind budget of 500000.
			 * @return bool
			 */
			[[nodiscard]]
			bool isLayoutSupported () const noexcept;

			/**
			 * @brief Creates the descriptor set layout with UPDATE_AFTER_BIND support.
			 * @return bool
			 */
			[[nodiscard]]
			bool createDescriptorSetLayout () noexcept;

			/**
			 * @brief Creates the descriptor pool with UPDATE_AFTER_BIND support.
			 * @return bool
			 */
			[[nodiscard]]
			bool createDescriptorPool () noexcept;

			/**
			 * @brief Creates the descriptor set.
			 * @return bool
			 */
			[[nodiscard]]
			bool createDescriptorSet () noexcept;

			/**
			 * @brief Writes a texture to the descriptor set at a specific binding and array index.
			 * @param binding The binding point.
			 * @param arrayIndex The index in the array.
			 * @param texture A reference to the texture interface.
			 * @return bool
			 */
			[[nodiscard]]
			bool writeTextureToDescriptorSet (uint32_t binding, uint32_t arrayIndex, const Vulkan::TextureInterface & texture) const noexcept EMEN_REQUIRES(m_indexMutex);

			/**
			 * @brief Writes a raw descriptor info to the descriptor set at a specific binding and array index.
			 * @param binding The binding point.
			 * @param arrayIndex The index in the array.
			 * @param descriptorInfo The Vulkan descriptor image info to write.
			 * @return bool
			 */
			[[nodiscard]]
			bool writeRawToDescriptorSet (uint32_t binding, uint32_t arrayIndex, const VkDescriptorImageInfo & descriptorInfo) const noexcept EMEN_REQUIRES(m_indexMutex);

			/**
			 * @brief Writes a frame's IBL group (syncTextureSet()): environment, irradiance and prefiltered, each parked on
			 * the default cubemap when absent or not created.
			 * @pre frameIndex < MaxFramesInFlight.
			 * @param frameIndex The frame in flight being recorded.
			 * @param group The three cubemaps, in the order of the slot offsets (EnvironmentCubemapSlot first).
			 */
			void writeIBLGroup (uint32_t frameIndex, const std::array< std::shared_ptr< Vulkan::TextureInterface >, IBLSlotsPerFrame > & group) const noexcept EMEN_REQUIRES(m_indexMutex);

			/**
			 * @brief Writes the current animation frame's 2D view of an ANIMATED texture (its main view is a 2D array,
			 * invalid for sampler2D[]) into the slot of the frame in flight being recorded.
			 * @note The caller passes THIS frame's slot of the texture's block (texture2DSlotCount()): the frame that read
			 * it last has completed, while the texture's other slots may still be read by frames pending on the GPU.
			 * @param arrayIndex The slot of the frame in flight being recorded, in the 2D array.
			 * @param texture A reference to the texture (an AnimatedTexture2D; anything else is refused).
			 * @param sceneTimeMS The active scene lifetime in milliseconds.
			 * @return bool True when a view was written, false when the texture is not animated or not ready (nothing written).
			 */
			[[nodiscard]]
			bool writeAnimatedTexture2D (uint32_t arrayIndex, const Vulkan::TextureInterface & texture, uint32_t sceneTimeMS) const noexcept EMEN_REQUIRES(m_indexMutex);

			Renderer & m_renderer;
			/* Effective capacities, resolved at initialization from the device budget. They default
			 * to the desired values so a query made before initialization stays benign. */
			uint32_t m_maxTextures1D{DesiredMaxTextures1D};
			uint32_t m_maxTextures2D{DesiredMaxTextures2D};
			uint32_t m_maxTextures3D{DesiredMaxTextures3D};
			uint32_t m_maxTexturesCube{DesiredMaxTexturesCube};
			uint32_t m_maxTexturesCubeArray{DesiredMaxTexturesCubeArray};
			uint32_t m_maxTextures2DArray{DesiredMaxTextures2DArray};
			uint32_t m_firstDynamicSlot{FirstDynamicSlot};
			std::shared_ptr< Vulkan::Device > m_device;
			std::shared_ptr< Vulkan::DescriptorSetLayout > m_descriptorSetLayout;
			std::shared_ptr< Vulkan::DescriptorPool > m_descriptorPool;
			std::unique_ptr< Vulkan::DescriptorSet > m_descriptorSet;

			/* Serializes every write into the bindless descriptor set: the reserved-slot updates and the active-scene
			 * set synchronization (the write helpers require it). */
			mutable Base::Mutex m_indexMutex;
	};
}
