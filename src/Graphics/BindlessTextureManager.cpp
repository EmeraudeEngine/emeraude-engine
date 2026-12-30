/*
 * src/Graphics/BindlessTextureManager.cpp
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

#include "BindlessTextureManager.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/DummyColorProjectionTexture.hpp"
#include "Graphics/TextureResource/AnimatedTexture2D.hpp"
#include "Graphics/TextureResource/TextureCubemap.hpp"
#include "Renderer.hpp"
#include "Resources/ResourceTrait.hpp"
#include "Scenes/BindlessTextureSet.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorPool.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/ImageView.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/PhysicalDevice.hpp"
#include "Vulkan/Sampler.hpp"
#include "Vulkan/TextureInterface.hpp"

namespace EmEn::Graphics
{
	using namespace Base;

	namespace
	{
		/**
		 * @brief Returns the update-after-bind budget of a device, and the NAME of the limit that
		 * sets it.
		 * @note A COMBINED_IMAGE_SAMPLER descriptor is charged to the sampler AND the sampled-image
		 * update-after-bind limits, and both have a per-set and a per-stage variant. The binding
		 * constraint is whichever is smallest — on MoltenVK with Metal argument buffers the sampler
		 * pair (1024), on desktop none of them in practice, on a virtualised GPU any of them. The
		 * name travels with the value because "the budget is 96" does not say what to fix, and the
		 * five limits differ by three orders of magnitude between drivers.
		 * @param properties A reference to the device Vulkan 1.2 properties.
		 * @return std::pair< uint32_t, const char * >
		 */
		[[nodiscard]]
		std::pair< uint32_t, const char * >
		updateAfterBindBudget (const VkPhysicalDeviceVulkan12Properties & properties) noexcept
		{
			const std::array< std::pair< uint32_t, const char * >, 5 > limits{{
				{properties.maxPerStageDescriptorUpdateAfterBindSamplers, "maxPerStageDescriptorUpdateAfterBindSamplers"},
				{properties.maxDescriptorSetUpdateAfterBindSamplers, "maxDescriptorSetUpdateAfterBindSamplers"},
				{properties.maxPerStageDescriptorUpdateAfterBindSampledImages, "maxPerStageDescriptorUpdateAfterBindSampledImages"},
				{properties.maxDescriptorSetUpdateAfterBindSampledImages, "maxDescriptorSetUpdateAfterBindSampledImages"},
				{properties.maxPerStageUpdateAfterBindResources, "maxPerStageUpdateAfterBindResources"}
			}};

			return *std::ranges::min_element(limits, [] (const auto & lhs, const auto & rhs) {
				return lhs.first < rhs.first;
			});
		}
	}

	BindlessTextureManager::BindlessTextureManager (Renderer & renderer) noexcept
		: ServiceInterface{ClassId},
		m_renderer{renderer}
	{

	}

	/* NOTE: Out-of-line so the std::unique_ptr< Vulkan::DescriptorSet > deleter sees the complete
	 * type (included above). Cannot be implicit in the EMEN_API-exported header — see the
	 * destructor declaration in BindlessTextureManager.hpp. */
	BindlessTextureManager::~BindlessTextureManager () = default;

	void
	BindlessTextureManager::setDevice (const std::shared_ptr< Vulkan::Device > & device) noexcept
	{
		m_device = device;
	}

	bool
	BindlessTextureManager::onInitialize () noexcept
	{
		if ( m_device == nullptr )
		{
			Tracer::error(ClassId, "No device set for the bindless textures manager !");

			return false;
		}

		if ( !this->computeCapacities() )
		{
			Tracer::error(ClassId, "The device cannot host the bindless descriptor table !");

			return false;
		}

		/* NOTE: A failed step releases what the previous ones created (onTerminate()): a sub-service whose
		 * initialisation failed is never terminated by its owner. */
		if ( !this->createDescriptorSetLayout() )
		{
			Tracer::error(ClassId, "Failed to create the bindless descriptor set layout !");

			[[maybe_unused]] const auto terminated = this->onTerminate();

			return false;
		}

		if ( !this->createDescriptorPool() )
		{
			Tracer::error(ClassId, "Failed to create the bindless descriptor pool !");

			[[maybe_unused]] const auto terminated = this->onTerminate();

			return false;
		}

		if ( !this->createDescriptorSet() )
		{
			Tracer::error(ClassId, "Failed to create the bindless descriptor set !");

			[[maybe_unused]] const auto terminated = this->onTerminate();

			return false;
		}

		TraceSuccess{ClassId} <<
			"Bindless textures manager initialized successfully with: "
			"1D[" << m_maxTextures1D << "], "
			"2D[" << m_maxTextures2D << "], "
			"3D[" << m_maxTextures3D << "], "
			"Cube[" << m_maxTexturesCube << "], "
			"CubeArray[" << m_maxTexturesCubeArray << "], "
			"2DArray[" << m_maxTextures2DArray << "] textures.";

		return true;
	}

	bool
	BindlessTextureManager::computeCapacities () noexcept
	{
		const auto & properties = m_device->physicalDevice()->propertiesVK12();

		const auto [deviceBudget, limitName] = updateAfterBindBudget(properties);

		/* Traced on EVERY device, not only on failure: the five limits are what decides which
		 * profile below is taken, and a log that only prints the minimum cannot tell a tight
		 * driver from a tight GPU. */
		TraceInfo{ClassId} <<
			"Device update-after-bind budget: " << deviceBudget << " descriptors, set by '" << limitName << "'. "
			"Limits: perStageSamplers[" << properties.maxPerStageDescriptorUpdateAfterBindSamplers << "], "
			"setSamplers[" << properties.maxDescriptorSetUpdateAfterBindSamplers << "], "
			"perStageSampledImages[" << properties.maxPerStageDescriptorUpdateAfterBindSampledImages << "], "
			"setSampledImages[" << properties.maxDescriptorSetUpdateAfterBindSampledImages << "], "
			"perStageResources[" << properties.maxPerStageUpdateAfterBindResources << "].";

		if ( !this->applyBudget(deviceBudget, limitName) )
		{
			return false;
		}

		if ( this->isLayoutSupported() )
		{
			return true;
		}

		/* NOTE: The update-after-bind limits allow the table, but the device refuses the layout as a whole: a set of more
		 * than maxPerSetDescriptors descriptors is only guaranteed when vkGetDescriptorSetLayoutSupport agrees. The
		 * profile is chosen again with that limit as the budget. */
		const auto perSetLimit = m_device->physicalDevice()->propertiesVK11().maxPerSetDescriptors;

		/* NOTE: applyBudget() traces the profile it picks and the limit that set it. */
		m_firstDynamicSlot = FirstDynamicSlot;

		if ( !this->applyBudget(std::min(deviceBudget, perSetLimit), "maxPerSetDescriptors") )
		{
			return false;
		}

		if ( !this->isLayoutSupported() )
		{
			TraceError{ClassId} << "The device refuses the bindless layout even within maxPerSetDescriptors (" << perSetLimit << ") !";

			return false;
		}

		return true;
	}

	bool
	BindlessTextureManager::applyBudget (uint32_t deviceBudget, const char * limitName) noexcept
	{
		/* The table can never claim the whole device budget — see OtherSetsSamplerHeadroom. */
		constexpr uint32_t minimalTotal =
			MinimalMaxTextures1D + MinimalMaxTextures3D + (2 * MinimalTexturesPerDynamicArray) + MinimalMaxTexturesCube + MinimalMaxTextures2DArray;

		if ( deviceBudget < OtherSetsSamplerHeadroom + minimalTotal )
		{
			TraceError{ClassId} <<
				"The device descriptor budget (" << deviceBudget << " descriptors, set by '" << limitName << "') "
				"cannot host the minimal bindless descriptor table (" << minimalTotal << " minimum, plus "
				<< OtherSetsSamplerHeadroom << " reserved for other sets) !";

			return false;
		}

		const auto budget = deviceBudget - OtherSetsSamplerHeadroom;

		constexpr uint32_t desiredTotal =
			DesiredMaxTextures1D + DesiredMaxTextures2D + DesiredMaxTextures3D +
			DesiredMaxTexturesCube + DesiredMaxTexturesCubeArray + DesiredMaxTextures2DArray;

		if ( desiredTotal <= budget )
		{
			m_maxTextures1D = DesiredMaxTextures1D;
			m_maxTextures2D = DesiredMaxTextures2D;
			m_maxTextures3D = DesiredMaxTextures3D;
			m_maxTexturesCube = DesiredMaxTexturesCube;
			m_maxTexturesCubeArray = DesiredMaxTexturesCubeArray;
			m_maxTextures2DArray = DesiredMaxTextures2DArray;

			return true;
		}

		/* Reduced profile: fixed floors for the secondary arrays, the remainder to the 2D array.
		 * The reserved region is untouched here — only the capacities shrink. */
		constexpr uint32_t reducedSecondaryTotal =
			ReducedMaxTextures1D + ReducedMaxTextures3D + ReducedMaxTexturesCube + ReducedMaxTexturesCubeArray + ReducedMaxTextures2DArray;

		if ( budget >= reducedSecondaryTotal + MinTexturesPerArray )
		{
			m_maxTextures1D = ReducedMaxTextures1D;
			m_maxTextures3D = ReducedMaxTextures3D;
			m_maxTexturesCube = ReducedMaxTexturesCube;
			m_maxTexturesCubeArray = ReducedMaxTexturesCubeArray;
			m_maxTextures2DArray = ReducedMaxTextures2DArray;
			m_maxTextures2D = std::min(budget - reducedSecondaryTotal, DesiredMaxTextures2D);

			TraceWarning{ClassId} <<
				"The device descriptor budget (" << deviceBudget << " descriptors, set by '" << limitName << "') "
				"cannot host the desired bindless table (" << desiredTotal << " descriptors). Reduced to "
				"1D[" << m_maxTextures1D << "], "
				"2D[" << m_maxTextures2D << "], "
				"3D[" << m_maxTextures3D << "], "
				"Cube[" << m_maxTexturesCube << "], "
				"CubeArray[" << m_maxTexturesCubeArray << "], "
				"2DArray[" << m_maxTextures2DArray << "]. "
				"A scene needing more textures of one type will fail to register them.";

			return true;
		}

		/* Minimal profile — virtualised GPUs land here (Apple Paravirtual: 96 descriptors, two
		 * orders of magnitude below the Vulkan 1.2 spec minimum of 500 for these limits).
		 *
		 * The reduced profile cannot be squeezed further by capacity alone: three arrays allocate
		 * dynamic slots from FirstDynamicSlot, so they cost 16 descriptors each BEFORE holding a
		 * single texture — 48 of a 64-descriptor budget spent on reserved headroom. What gives way
		 * here is that headroom, not a named slot: the reserved region shrinks to the 0-5 range the
		 * named slots actually span, and every reserved-slot write keeps its meaning.
		 *
		 * ⚠️ m_firstDynamicSlot is what Scenes::BindlessTextureSet seeds its cursors from
		 * (Scenes::Scene passes it through setCapacities). A slot cursor seeded from the CONSTANT
		 * FirstDynamicSlot would start past the end of a 14-entry array and register nothing. */
		m_firstDynamicSlot = MinimalFirstDynamicSlot;
		m_maxTextures1D = MinimalMaxTextures1D;
		m_maxTextures3D = MinimalMaxTextures3D;
		/* The cube array keeps every frame's IBL group below its dynamic slots (firstDynamicCubeSlot()). */
		m_maxTexturesCube = MinimalMaxTexturesCube;
		m_maxTexturesCubeArray = MinimalTexturesPerDynamicArray;
		m_maxTextures2DArray = MinimalMaxTextures2DArray;
		m_maxTextures2D = std::min(budget - (minimalTotal - MinimalTexturesPerDynamicArray), DesiredMaxTextures2D);

		TraceWarning{ClassId} <<
			"The device descriptor budget (" << deviceBudget << " descriptors, set by '" << limitName << "') "
			"cannot host the reduced bindless table. Minimal profile: "
			"1D[" << m_maxTextures1D << "], "
			"2D[" << m_maxTextures2D << "], "
			"3D[" << m_maxTextures3D << "], "
			"Cube[" << m_maxTexturesCube << "], "
			"CubeArray[" << m_maxTexturesCubeArray << "], "
			"2DArray[" << m_maxTextures2DArray << "], "
			"first dynamic slot lowered from " << FirstDynamicSlot << " to " << m_firstDynamicSlot << ". "
			"This is a virtualised or non-conformant device: the engine runs, but a scene of any "
			"size will fail to register textures.";

		return true;
	}

	bool
	BindlessTextureManager::isLayoutSupported () const noexcept
	{
		/* NOTE: The same bindings and flags as createDescriptorSetLayout(). */
		constexpr VkDescriptorBindingFlags bindingFlags =
			VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT |
			VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT;
		constexpr VkShaderStageFlags stages = VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;

		const std::array< VkDescriptorSetLayoutBinding, 6 > bindings{{
			{.binding = Texture1DBinding, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = m_maxTextures1D, .stageFlags = stages, .pImmutableSamplers = nullptr},
			{.binding = Texture2DBinding, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = m_maxTextures2D, .stageFlags = stages, .pImmutableSamplers = nullptr},
			{.binding = Texture3DBinding, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = m_maxTextures3D, .stageFlags = stages, .pImmutableSamplers = nullptr},
			{.binding = TextureCubeBinding, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = m_maxTexturesCube, .stageFlags = stages, .pImmutableSamplers = nullptr},
			{.binding = TextureCubeArrayBinding, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = m_maxTexturesCubeArray, .stageFlags = stages, .pImmutableSamplers = nullptr},
			{.binding = Texture2DArrayBinding, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = m_maxTextures2DArray, .stageFlags = stages, .pImmutableSamplers = nullptr}
		}};

		const std::array< VkDescriptorBindingFlags, 6 > flags{bindingFlags, bindingFlags, bindingFlags, bindingFlags, bindingFlags, bindingFlags};

		VkDescriptorSetLayoutBindingFlagsCreateInfo flagsCreateInfo{};
		flagsCreateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
		flagsCreateInfo.pNext = nullptr;
		flagsCreateInfo.bindingCount = static_cast< uint32_t >(flags.size());
		flagsCreateInfo.pBindingFlags = flags.data();

		VkDescriptorSetLayoutCreateInfo createInfo{};
		createInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
		createInfo.pNext = &flagsCreateInfo;
		createInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
		createInfo.bindingCount = static_cast< uint32_t >(bindings.size());
		createInfo.pBindings = bindings.data();

		VkDescriptorSetLayoutSupport support{};
		support.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_SUPPORT;
		support.pNext = nullptr;
		support.supported = VK_FALSE;

		vkGetDescriptorSetLayoutSupport(m_device->handle(), &createInfo, &support);

		return support.supported == VK_TRUE;
	}

	bool
	BindlessTextureManager::onTerminate () noexcept
	{
		m_descriptorSet.reset();
		m_descriptorPool = nullptr;
		m_descriptorSetLayout.reset();
		m_device.reset();

		return true;
	}

	bool
	BindlessTextureManager::createDescriptorSetLayout () noexcept
	{
		/* Binding flags for UPDATE_AFTER_BIND and PARTIALLY_BOUND. */
		constexpr VkDescriptorBindingFlags bindingFlags =
			VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT |
			VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT;

		/* Use the LayoutManager to create the descriptor set layout. */
		auto & layoutManager = m_renderer.layoutManager();

		m_descriptorSetLayout = layoutManager.prepareNewDescriptorSetLayout("BindlessTexturesLayout", VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT);

		if ( m_descriptorSetLayout == nullptr )
		{
			Tracer::error(ClassId, "Failed to prepare bindless descriptor set layout !");

			return false;
		}

		/* Declare each texture array binding with the appropriate flags. */
		/* Binding 0: sampler1D array */
		if ( !m_descriptorSetLayout->declare(VkDescriptorSetLayoutBinding{Texture1DBinding, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, m_maxTextures1D, VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT, nullptr}, bindingFlags) )
		{
			Tracer::error(ClassId, "Failed to declare 1D texture binding !");

			return false;
		}

		/* Binding 1: sampler2D array */
		if ( !m_descriptorSetLayout->declare(VkDescriptorSetLayoutBinding{Texture2DBinding, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, m_maxTextures2D, VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT, nullptr}, bindingFlags) )
		{
			Tracer::error(ClassId, "Failed to declare 2D texture binding !");

			return false;
		}

		/* Binding 2: sampler3D array */
		if ( !m_descriptorSetLayout->declare(VkDescriptorSetLayoutBinding{Texture3DBinding, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, m_maxTextures3D, VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT, nullptr}, bindingFlags) )
		{
			Tracer::error(ClassId, "Failed to declare 3D texture binding !");

			return false;
		}

		/* Binding 3: samplerCube array */
		if ( !m_descriptorSetLayout->declare(VkDescriptorSetLayoutBinding{TextureCubeBinding, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, m_maxTexturesCube, VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT, nullptr}, bindingFlags) )
		{
			Tracer::error(ClassId, "Failed to declare cubemap texture binding !");

			return false;
		}

		/* Binding 4: samplerCubeArray array */
		if ( !m_descriptorSetLayout->declare(VkDescriptorSetLayoutBinding{TextureCubeArrayBinding, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, m_maxTexturesCubeArray, VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT, nullptr}, bindingFlags) )
		{
			Tracer::error(ClassId, "Failed to declare cube array texture binding !");

			return false;
		}

		/* Binding 5: sampler2DArray array */
		if ( !m_descriptorSetLayout->declare(VkDescriptorSetLayoutBinding{Texture2DArrayBinding, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, m_maxTextures2DArray, VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT, nullptr}, bindingFlags) )
		{
			Tracer::error(ClassId, "Failed to declare 2D array texture binding !");

			return false;
		}

		/* Create the layout on hardware via the LayoutManager. */
		if ( !layoutManager.createDescriptorSetLayout(m_descriptorSetLayout) )
		{
			Tracer::error(ClassId, "Failed to create bindless descriptor set layout on hardware !");

			return false;
		}

		return true;
	}

	bool
	BindlessTextureManager::createDescriptorPool () noexcept
	{
		/* Pool sizes for each texture type. */
		const std::vector< VkDescriptorPoolSize > poolSizes{
			VkDescriptorPoolSize{.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = m_maxTextures1D + m_maxTextures2D + m_maxTextures3D + m_maxTexturesCube + m_maxTexturesCubeArray + m_maxTextures2DArray}
		};

		/* Create pool with UPDATE_AFTER_BIND flag and FREE_DESCRIPTOR_SET_BIT
		 * to allow individual descriptor set deallocation on shutdown. */
		m_descriptorPool = std::make_shared< Vulkan::DescriptorPool >(
			m_device,
			poolSizes,
			1, /* maxSets - we only need one global descriptor set */
			VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT | VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT
		);

		if ( !m_descriptorPool->createOnHardware() )
		{
			Tracer::error(ClassId, "Failed to create the bindless descriptor pool on hardware !");

			return false;
		}

		return true;
	}

	bool
	BindlessTextureManager::createDescriptorSet () noexcept
	{
		m_descriptorSet = std::make_unique< Vulkan::DescriptorSet >(m_descriptorPool, m_descriptorSetLayout);

		if ( !m_descriptorSet->create() )
		{
			Tracer::error(ClassId, "Failed to create the bindless descriptor set !");

			return false;
		}

		return true;
	}

	bool
	BindlessTextureManager::writeTextureToDescriptorSet (uint32_t binding, uint32_t arrayIndex, const Vulkan::TextureInterface & texture) const noexcept
	{
		if ( m_descriptorSet == nullptr || !m_descriptorSet->isCreated() )
		{
			Tracer::error(ClassId, "Descriptor set is not created !");

			return false;
		}

		if ( !texture.isCreated() )
		{
			Tracer::error(ClassId, "Texture is not created !");

			return false;
		}

		const auto descriptorInfo = texture.getDescriptorInfo();

		if ( descriptorInfo.sampler == VK_NULL_HANDLE || descriptorInfo.imageView == VK_NULL_HANDLE )
		{
			TraceError{ClassId} << "Invalid texture descriptor info (binding:" << binding << ", arrayIndex:" << arrayIndex << ", texture image: " << texture.image()->identifier() << ") !";

			return false;
		}

		VkWriteDescriptorSet writeDescriptorSet{};
		writeDescriptorSet.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		writeDescriptorSet.pNext = nullptr;
		writeDescriptorSet.dstSet = m_descriptorSet->handle();
		writeDescriptorSet.dstBinding = binding;
		writeDescriptorSet.dstArrayElement = arrayIndex;
		writeDescriptorSet.descriptorCount = 1;
		writeDescriptorSet.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
		writeDescriptorSet.pImageInfo = &descriptorInfo;
		writeDescriptorSet.pBufferInfo = nullptr;
		writeDescriptorSet.pTexelBufferView = nullptr;

		vkUpdateDescriptorSets(
			m_device->handle(),
			1, &writeDescriptorSet,
			0, nullptr
		);

		return true;
	}

	void
	BindlessTextureManager::syncTextureSet (uint32_t frameIndex, const Scenes::BindlessTextureSet & set, uint32_t sceneTimeMS) const noexcept
	{
		if ( frameIndex >= MaxFramesInFlight )
		{
			TraceError{ClassId} << "syncTextureSet(): the frame index " << frameIndex << " has no IBL group (" << MaxFramesInFlight << " frames at most) !";

			return;
		}

		if ( m_descriptorSet == nullptr || !m_descriptorSet->isCreated() )
		{
			return;
		}

		const auto snapshot = set.snapshot();

		const Base::MutexLock lock{m_indexMutex};

		/* Environment cubemap and its baked IBL derivatives occupy THIS frame's IBL group; the engine default stands in
		 * when the active scene has none, so a scene switch never leaves the previous scene's cubemaps bound. */
		this->writeIBLGroup(frameIndex, {snapshot.environmentCubemap, snapshot.irradianceCubemap, snapshot.prefilteredCubemap});

		/* 2D textures. An animated texture holds one slot per frame in flight (texture2DSlotCount()): THIS frame's slot
		 * receives the current animation frame's 2D view, the slots other pending frames read are left alone. */
		for ( const auto & entry : snapshot.textures2D )
		{
			const auto * texture = entry.texture.get();

			if ( texture == nullptr || !texture->isCreated() )
			{
				continue;
			}

			if ( entry.slotCount > 1 )
			{
				if ( frameIndex < entry.slotCount )
				{
					static_cast< void >(this->writeAnimatedTexture2D(entry.globalIndex + frameIndex, *texture, sceneTimeMS));
				}

				continue;
			}

			static_cast< void >(this->writeTextureToDescriptorSet(Texture2DBinding, entry.globalIndex, *texture));
		}

		/* Cube textures. */
		for ( const auto & entry : snapshot.texturesCube )
		{
			if ( const auto * texture = entry.texture.get(); texture != nullptr && texture->isCreated() )
			{
				static_cast< void >(this->writeTextureToDescriptorSet(TextureCubeBinding, entry.globalIndex, *texture));
			}
		}

		/* Cube array textures. */
		for ( const auto & entry : snapshot.texturesCubeArray )
		{
			if ( const auto * texture = entry.texture.get(); texture != nullptr && texture->isCreated() )
			{
				static_cast< void >(this->writeTextureToDescriptorSet(TextureCubeArrayBinding, entry.globalIndex, *texture));
			}
		}

		/* 3D textures (volumetric cloud shapes). */
		for ( const auto & entry : snapshot.textures3D )
		{
			if ( const auto * texture = entry.texture.get(); texture != nullptr && texture->isCreated() )
			{
				static_cast< void >(this->writeTextureToDescriptorSet(Texture3DBinding, entry.globalIndex, *texture));
			}
		}

		/* 2D array textures (the layers of a layered material, the masks of a surface: what a ray reads at a hit). */
		for ( const auto & entry : snapshot.textures2DArray )
		{
			if ( const auto * texture = entry.texture.get(); texture != nullptr && texture->isCreated() )
			{
				static_cast< void >(this->writeTextureToDescriptorSet(Texture2DArrayBinding, entry.globalIndex, *texture));
			}
		}
	}

	void
	BindlessTextureManager::writeIBLGroup (uint32_t frameIndex, const std::array< std::shared_ptr< Vulkan::TextureInterface >, IBLSlotsPerFrame > & group) const noexcept
	{
		const auto & defaultCubemap = m_renderer.getDefaultTextureCubemap();
		const bool defaultUsable = defaultCubemap != nullptr && defaultCubemap->isCreated();

		/* THIS frame's group only: the frame that read it last has completed (its fence was waited), while the other
		 * groups may still be read by frames pending on the GPU. */
		const auto base = iblSlotBase(frameIndex);

		for ( uint32_t offset = 0; offset < IBLSlotsPerFrame; ++offset )
		{
			/* offset < IBLSlotsPerFrame == group.size(). */
			const auto & texture = *std::next(group.cbegin(), static_cast< std::ptrdiff_t >(offset));

			if ( texture != nullptr && texture->isCreated() )
			{
				static_cast< void >(this->writeTextureToDescriptorSet(TextureCubeBinding, base + offset, *texture));
			}
			else if ( defaultUsable )
			{
				static_cast< void >(this->writeTextureToDescriptorSet(TextureCubeBinding, base + offset, *defaultCubemap));
			}
		}
	}

	uint32_t
	BindlessTextureManager::texture2DSlotCount (const Vulkan::TextureInterface & texture) noexcept
	{
		const auto * resource = texture.asResource();

		return resource != nullptr && resource->as< TextureResource::AnimatedTexture2D >() != nullptr ? static_cast< uint32_t >(MaxFramesInFlight) : 1U;
	}

	bool
	BindlessTextureManager::writeAnimatedTexture2D (uint32_t arrayIndex, const Vulkan::TextureInterface & texture, uint32_t sceneTimeMS) const noexcept
	{
		const auto * resource = texture.asResource();
		const auto * animated = resource != nullptr ? resource->as< TextureResource::AnimatedTexture2D >() : nullptr;

		if ( animated == nullptr )
		{
			return false;
		}

		const auto frameView = animated->imageViewForFrame(animated->frameIndexAt(sceneTimeMS));

		/* Not ready this frame: nothing written, never as a plain texture (its main view is a 2D array, invalid for
		 * sampler2D[]). */
		if ( frameView == nullptr || animated->sampler() == nullptr )
		{
			return false;
		}

		VkDescriptorImageInfo descriptorInfo{};
		descriptorInfo.sampler = animated->sampler()->handle();
		descriptorInfo.imageView = frameView->handle();
		descriptorInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

		static_cast< void >(this->writeRawToDescriptorSet(Texture2DBinding, arrayIndex, descriptorInfo));

		return true;
	}

	void
	BindlessTextureManager::clearTextureSet (const Scenes::BindlessTextureSet & set) const noexcept
	{
		if ( m_descriptorSet == nullptr || !m_descriptorSet->isCreated() )
		{
			return;
		}

		const auto snapshot = set.snapshot();

		/* Nothing to clear (and avoid a needless GPU stall). */
		if ( snapshot.textures2D.empty() && snapshot.texturesCube.empty() )
		{
			return;
		}

		/* NOTE: No device waitIdle here — this runs on every scene disable/switch and must stay
		 * hitch-free; the leaving scene's textures stay alive (the scene goes dormant). ⚠️ A frame
		 * still pending on the GPU reads the slots rewritten here: accepted at a scene switch (graphics doc 06-6
		 * § Slots rewritten while frames are in flight). The drain that protects actual destruction lives at the
		 * destruction site — Scenes::Manager::deleteScene waits idle before erasing the scene. */
		const Base::MutexLock lock{m_indexMutex};

		/* Park each freed 2D slot on an engine-owned dummy so the descriptor never dangles. */
		if ( const auto & dummy2D = m_renderer.getDummyColorProjectionTexture2D(); dummy2D != nullptr && dummy2D->isCreated() )
		{
			for ( const auto & entry : snapshot.textures2D )
			{
				/* Every slot of an animated texture's block. */
				for ( uint32_t offset = 0; offset < entry.slotCount; ++offset )
				{
					static_cast< void >(this->writeTextureToDescriptorSet(Texture2DBinding, entry.globalIndex + offset, *dummy2D));
				}
			}
		}

		/* Park each freed cube slot (and reset the reserved env/IBL slots) on the default cubemap. */
		if ( const auto & defaultCubemap = m_renderer.getDefaultTextureCubemap(); defaultCubemap != nullptr && defaultCubemap->isCreated() )
		{
			for ( const auto & entry : snapshot.texturesCube )
			{
				static_cast< void >(this->writeTextureToDescriptorSet(TextureCubeBinding, entry.globalIndex, *defaultCubemap));
			}

			/* Every frame's IBL group. */
			for ( uint32_t slot = 0; slot < IBLReservedCubeSlots; ++slot )
			{
				static_cast< void >(this->writeTextureToDescriptorSet(TextureCubeBinding, slot, *defaultCubemap));
			}
		}

		/* NOTE: cube-array slots (animated cubemap gobos) have no engine dummy; they are rare and
		 * left untouched. If such a scene is destroyed, drop a dummy cube-array texture here. */
	}

	bool
	BindlessTextureManager::updateTexture1D (uint32_t index, const Vulkan::TextureInterface & texture) const noexcept
	{
		if ( index >= m_maxTextures1D )
		{
			TraceError{ClassId} << "Invalid 1D texture index: " << index;

			return false;
		}

		/* NOTE: Protect the descriptor set writing. */
		const Base::MutexLock lock{m_indexMutex};

		return this->writeTextureToDescriptorSet(Texture1DBinding, index, texture);
	}

	bool
	BindlessTextureManager::updateTexture2D (uint32_t index, const Vulkan::TextureInterface & texture) const noexcept
	{
		if ( index >= m_maxTextures2D )
		{
			TraceError{ClassId} << "Invalid 2D texture index: " << index;

			return false;
		}

		/* NOTE: Protect the descriptor set writing. */
		const Base::MutexLock lock{m_indexMutex};

		return this->writeTextureToDescriptorSet(Texture2DBinding, index, texture);
	}

	bool
	BindlessTextureManager::updateTexture3D (uint32_t index, const Vulkan::TextureInterface & texture) const noexcept
	{
		if ( index >= m_maxTextures3D )
		{
			TraceError{ClassId} << "Invalid 3D texture index: " << index;

			return false;
		}

		/* NOTE: Protect the descriptor set writing. */
		const Base::MutexLock lock{m_indexMutex};

		return this->writeTextureToDescriptorSet(Texture3DBinding, index, texture);
	}

	bool
	BindlessTextureManager::updateTextureCube (uint32_t index, const Vulkan::TextureInterface & texture) const noexcept
	{
		if ( index >= m_maxTexturesCube )
		{
			TraceError{ClassId} << "Invalid cubemap texture index: " << index;

			return false;
		}

		/* NOTE: Protect the descriptor set writing. */
		const Base::MutexLock lock{m_indexMutex};

		return this->writeTextureToDescriptorSet(TextureCubeBinding, index, texture);
	}

	bool
	BindlessTextureManager::updateTextureCubeArray (uint32_t index, const Vulkan::TextureInterface & texture) const noexcept
	{
		if ( index >= m_maxTexturesCubeArray )
		{
			TraceError{ClassId} << "Invalid cube array texture index: " << index;

			return false;
		}

		/* NOTE: Protect the descriptor set writing. */
		const Base::MutexLock lock{m_indexMutex};

		return this->writeTextureToDescriptorSet(TextureCubeArrayBinding, index, texture);
	}

	bool
	BindlessTextureManager::writeRawToDescriptorSet (uint32_t binding, uint32_t arrayIndex, const VkDescriptorImageInfo & descriptorInfo) const noexcept
	{
		if ( m_descriptorSet == nullptr || !m_descriptorSet->isCreated() )
		{
			Tracer::error(ClassId, "Descriptor set is not created !");

			return false;
		}

		if ( descriptorInfo.sampler == VK_NULL_HANDLE || descriptorInfo.imageView == VK_NULL_HANDLE )
		{
			TraceError{ClassId} << "Invalid raw descriptor info (binding:" << binding << ", arrayIndex:" << arrayIndex << ") !";

			return false;
		}

		VkWriteDescriptorSet writeDescriptorSet{};
		writeDescriptorSet.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		writeDescriptorSet.pNext = nullptr;
		writeDescriptorSet.dstSet = m_descriptorSet->handle();
		writeDescriptorSet.dstBinding = binding;
		writeDescriptorSet.dstArrayElement = arrayIndex;
		writeDescriptorSet.descriptorCount = 1;
		writeDescriptorSet.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
		writeDescriptorSet.pImageInfo = &descriptorInfo;
		writeDescriptorSet.pBufferInfo = nullptr;
		writeDescriptorSet.pTexelBufferView = nullptr;

		vkUpdateDescriptorSets(
			m_device->handle(),
			1, &writeDescriptorSet,
			0, nullptr
		);

		return true;
	}

	bool
	BindlessTextureManager::updateTexture2DFromDescriptorInfo (uint32_t index, const VkDescriptorImageInfo & descriptorInfo) const noexcept
	{
		if ( index >= m_maxTextures2D )
		{
			TraceError{ClassId} << "Invalid 2D texture index for raw descriptor: " << index;

			return false;
		}

		/* NOTE: Protect the descriptor set writing. */
		const Base::MutexLock lock{m_indexMutex};

		return this->writeRawToDescriptorSet(Texture2DBinding, index, descriptorInfo);
	}

	const Vulkan::DescriptorSet *
	BindlessTextureManager::descriptorSet () const noexcept
	{
		return m_descriptorSet.get();
	}

	std::shared_ptr< Vulkan::DescriptorSetLayout >
	BindlessTextureManager::descriptorSetLayout () const noexcept
	{
		return m_descriptorSetLayout;
	}
}
