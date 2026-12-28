/*
 * src/Vulkan/DescriptorSetLayout.cpp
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

#include "DescriptorSetLayout.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <sstream>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Device.hpp"
#include "PhysicalDevice.hpp"
#include "Tracer.hpp"
#include "Utility.hpp"

namespace EmEn::Vulkan
{
	using namespace Base;

	namespace
	{
		/** @brief The descriptor types a device limit counts, one bit per type (the eleven core types, 0 to 10). */
		using TypeSet = uint32_t;

		static_assert(VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT == 10, "The type sets below hold the eleven core descriptor types.");

		/**
		 * @brief Returns the bit of a descriptor type in a type set.
		 * @param type The descriptor type.
		 * @return TypeSet 0 for a type the limits below do not count (an inline uniform block, an acceleration structure).
		 */
		[[nodiscard]]
		constexpr
		TypeSet
		typeBit (VkDescriptorType type) noexcept
		{
			const auto index = static_cast< uint32_t >(type);

			return index <= static_cast< uint32_t >(VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT) ? TypeSet{1} << index : TypeSet{0};
		}

		constexpr TypeSet SamplerTypes{typeBit(VK_DESCRIPTOR_TYPE_SAMPLER) | typeBit(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER)};
		constexpr TypeSet UniformBufferTypes{typeBit(VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER) | typeBit(VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC)};
		constexpr TypeSet StorageBufferTypes{typeBit(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER) | typeBit(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC)};
		constexpr TypeSet SampledImageTypes{typeBit(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER) | typeBit(VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) | typeBit(VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER)};
		constexpr TypeSet StorageImageTypes{typeBit(VK_DESCRIPTOR_TYPE_STORAGE_IMAGE) | typeBit(VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER)};
		constexpr TypeSet InputAttachmentTypes{typeBit(VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT)};
		/* Every core type but the lone sampler (the Vulkan specification, maxPerStageResources). */
		constexpr TypeSet ResourceTypes{UniformBufferTypes | StorageBufferTypes | SampledImageTypes | StorageImageTypes | InputAttachmentTypes};

		/** @brief One limit of a device: its name, its value, the descriptor types it counts. */
		struct DeviceLimit
		{
			const char * name;
			uint32_t accepted;
			TypeSet types;
		};

		/** @brief The bits of VK_SHADER_STAGE_ALL. */
		constexpr uint32_t ShaderStageBitCount{31};

		static_assert(VK_SHADER_STAGE_ALL == 0x7FFFFFFF, "The stages are walked bit by bit over VK_SHADER_STAGE_ALL.");

		/** @brief One family of limits: those counted for one stage, those counted whatever the stage. */
		struct LimitTables
		{
			std::array< DeviceLimit, 7 > perStage;
			std::array< DeviceLimit, 8 > whole;
		};

		/**
		 * @brief Returns the limits of the descriptors which are not update-after-bind.
		 * @note With the "maintenance7" feature the two "…Dynamic" limits give way to the "maxDescriptorSetTotal…Dynamic"
		 * ones of that extension: the engine does not enable it.
		 * @param limits A reference to the limits of the device.
		 * @return LimitTables
		 */
		[[nodiscard]]
		LimitTables
		regularLimits (const VkPhysicalDeviceLimits & limits) noexcept
		{
			return {
				.perStage = {{
					{.name = "maxPerStageDescriptorSamplers", .accepted = limits.maxPerStageDescriptorSamplers, .types = SamplerTypes},
					{.name = "maxPerStageDescriptorUniformBuffers", .accepted = limits.maxPerStageDescriptorUniformBuffers, .types = UniformBufferTypes},
					{.name = "maxPerStageDescriptorStorageBuffers", .accepted = limits.maxPerStageDescriptorStorageBuffers, .types = StorageBufferTypes},
					{.name = "maxPerStageDescriptorSampledImages", .accepted = limits.maxPerStageDescriptorSampledImages, .types = SampledImageTypes},
					{.name = "maxPerStageDescriptorStorageImages", .accepted = limits.maxPerStageDescriptorStorageImages, .types = StorageImageTypes},
					{.name = "maxPerStageDescriptorInputAttachments", .accepted = limits.maxPerStageDescriptorInputAttachments, .types = InputAttachmentTypes},
					{.name = "maxPerStageResources", .accepted = limits.maxPerStageResources, .types = ResourceTypes}
				}},
				.whole = {{
					{.name = "maxDescriptorSetSamplers", .accepted = limits.maxDescriptorSetSamplers, .types = SamplerTypes},
					{.name = "maxDescriptorSetUniformBuffers", .accepted = limits.maxDescriptorSetUniformBuffers, .types = UniformBufferTypes},
					{.name = "maxDescriptorSetUniformBuffersDynamic", .accepted = limits.maxDescriptorSetUniformBuffersDynamic, .types = typeBit(VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC)},
					{.name = "maxDescriptorSetStorageBuffers", .accepted = limits.maxDescriptorSetStorageBuffers, .types = StorageBufferTypes},
					{.name = "maxDescriptorSetStorageBuffersDynamic", .accepted = limits.maxDescriptorSetStorageBuffersDynamic, .types = typeBit(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC)},
					{.name = "maxDescriptorSetSampledImages", .accepted = limits.maxDescriptorSetSampledImages, .types = SampledImageTypes},
					{.name = "maxDescriptorSetStorageImages", .accepted = limits.maxDescriptorSetStorageImages, .types = StorageImageTypes},
					{.name = "maxDescriptorSetInputAttachments", .accepted = limits.maxDescriptorSetInputAttachments, .types = InputAttachmentTypes}
				}}
			};
		}

		/**
		 * @brief Returns the limits which count EVERY descriptor of a pipeline layout once one of its sets is
		 * update-after-bind: the same types as the regular ones, set after set.
		 * @param properties A reference to the Vulkan 1.2 properties of the device.
		 * @return LimitTables
		 */
		[[nodiscard]]
		LimitTables
		updateAfterBindLimits (const VkPhysicalDeviceVulkan12Properties & properties) noexcept
		{
			return {
				.perStage = {{
					{.name = "maxPerStageDescriptorUpdateAfterBindSamplers", .accepted = properties.maxPerStageDescriptorUpdateAfterBindSamplers, .types = SamplerTypes},
					{.name = "maxPerStageDescriptorUpdateAfterBindUniformBuffers", .accepted = properties.maxPerStageDescriptorUpdateAfterBindUniformBuffers, .types = UniformBufferTypes},
					{.name = "maxPerStageDescriptorUpdateAfterBindStorageBuffers", .accepted = properties.maxPerStageDescriptorUpdateAfterBindStorageBuffers, .types = StorageBufferTypes},
					{.name = "maxPerStageDescriptorUpdateAfterBindSampledImages", .accepted = properties.maxPerStageDescriptorUpdateAfterBindSampledImages, .types = SampledImageTypes},
					{.name = "maxPerStageDescriptorUpdateAfterBindStorageImages", .accepted = properties.maxPerStageDescriptorUpdateAfterBindStorageImages, .types = StorageImageTypes},
					{.name = "maxPerStageDescriptorUpdateAfterBindInputAttachments", .accepted = properties.maxPerStageDescriptorUpdateAfterBindInputAttachments, .types = InputAttachmentTypes},
					{.name = "maxPerStageUpdateAfterBindResources", .accepted = properties.maxPerStageUpdateAfterBindResources, .types = ResourceTypes}
				}},
				.whole = {{
					{.name = "maxDescriptorSetUpdateAfterBindSamplers", .accepted = properties.maxDescriptorSetUpdateAfterBindSamplers, .types = SamplerTypes},
					{.name = "maxDescriptorSetUpdateAfterBindUniformBuffers", .accepted = properties.maxDescriptorSetUpdateAfterBindUniformBuffers, .types = UniformBufferTypes},
					{.name = "maxDescriptorSetUpdateAfterBindUniformBuffersDynamic", .accepted = properties.maxDescriptorSetUpdateAfterBindUniformBuffersDynamic, .types = typeBit(VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC)},
					{.name = "maxDescriptorSetUpdateAfterBindStorageBuffers", .accepted = properties.maxDescriptorSetUpdateAfterBindStorageBuffers, .types = StorageBufferTypes},
					{.name = "maxDescriptorSetUpdateAfterBindStorageBuffersDynamic", .accepted = properties.maxDescriptorSetUpdateAfterBindStorageBuffersDynamic, .types = typeBit(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC)},
					{.name = "maxDescriptorSetUpdateAfterBindSampledImages", .accepted = properties.maxDescriptorSetUpdateAfterBindSampledImages, .types = SampledImageTypes},
					{.name = "maxDescriptorSetUpdateAfterBindStorageImages", .accepted = properties.maxDescriptorSetUpdateAfterBindStorageImages, .types = StorageImageTypes},
					{.name = "maxDescriptorSetUpdateAfterBindInputAttachments", .accepted = properties.maxDescriptorSetUpdateAfterBindInputAttachments, .types = InputAttachmentTypes}
				}}
			};
		}

		/**
		 * @brief Returns the first limit of a family which a list of bindings exceeds.
		 * @note A descriptor is accessible to a stage when the stage flags of its binding hold the bit of that stage (the
		 * Vulkan specification, "Limits"); an array binding counts its descriptor count.
		 * @tparam visitor_t A callable which takes a function and calls it once with every binding to count.
		 * @param tables A reference to the family of limits.
		 * @param forEachBinding The bindings to count.
		 * @return std::optional< DescriptorSetLayout::ExceededLimit >
		 */
		template< typename visitor_t >
		[[nodiscard]]
		std::optional< DescriptorSetLayout::ExceededLimit >
		firstExceededLimit (const LimitTables & tables, const visitor_t & forEachBinding) noexcept
		{
			VkShaderStageFlags declaredStages = 0;

			forEachBinding([&declaredStages] (const VkDescriptorSetLayoutBinding & binding) noexcept {
				declaredStages |= binding.stageFlags;
			});

			for ( uint32_t stageIndex = 0; stageIndex < ShaderStageBitCount; ++stageIndex )
			{
				const auto stage = VkShaderStageFlags{1} << stageIndex;

				if ( (declaredStages & stage) == 0 )
				{
					continue;
				}

				for ( const auto & limit : tables.perStage )
				{
					/* NOTE: 64-bit sums: a binding declares up to 2^32 - 1 descriptors, and several are added. */
					uint64_t declared = 0;

					forEachBinding([&declared, &limit, stage] (const VkDescriptorSetLayoutBinding & binding) noexcept {
						if ( (typeBit(binding.descriptorType) & limit.types) != 0 && (binding.stageFlags & stage) != 0 )
						{
							declared += binding.descriptorCount;
						}
					});

					if ( declared > limit.accepted )
					{
						return DescriptorSetLayout::ExceededLimit{.name = limit.name, .declared = declared, .accepted = limit.accepted};
					}
				}
			}

			for ( const auto & limit : tables.whole )
			{
				/* NOTE: Whatever the stage: a binding no stage reads still holds its descriptors in the set. */
				uint64_t declared = 0;

				forEachBinding([&declared, &limit] (const VkDescriptorSetLayoutBinding & binding) noexcept {
					if ( (typeBit(binding.descriptorType) & limit.types) != 0 )
					{
						declared += binding.descriptorCount;
					}
				});

				if ( declared > limit.accepted )
				{
					return DescriptorSetLayout::ExceededLimit{.name = limit.name, .declared = declared, .accepted = limit.accepted};
				}
			}

			return std::nullopt;
		}

		/**
		 * @brief Calls a function with every binding of several layouts.
		 * @tparam function_t The type of the function, taking a binding.
		 * @param layouts The layouts. A null pointer is skipped.
		 * @param withUpdateAfterBind Whether the bindings of the update-after-bind layouts are visited too.
		 * @param count The function.
		 */
		template< typename function_t >
		void
		forEachBindingOf (std::span< const std::shared_ptr< DescriptorSetLayout > > layouts, bool withUpdateAfterBind, const function_t & count) noexcept
		{
			for ( const auto & layout : layouts )
			{
				if ( layout == nullptr || (!withUpdateAfterBind && layout->isUpdateAfterBind()) )
				{
					continue;
				}

				for ( const auto & binding : layout->bindings() )
				{
					count(binding);
				}
			}
		}
	}

	bool
	DescriptorSetLayout::createOnHardware () noexcept
	{
		if ( !this->hasDevice() )
		{
			Tracer::error(ClassId, "No device to create this descriptor set layout !");

			return false;
		}

		if ( m_setLayoutBindings.empty() )
		{
			Tracer::error(ClassId, "No binding to create this descriptor set layout !");

			return false;
		}

		m_createInfo.bindingCount = static_cast< uint32_t >(m_setLayoutBindings.size());
		m_createInfo.pBindings = m_setLayoutBindings.data();

		/* Check if we have any non-zero binding flags to use the extension. */
		VkDescriptorSetLayoutBindingFlagsCreateInfo bindingFlagsCreateInfo{};
		bool hasBindingFlags = false;

		for ( const auto flag : m_bindingFlags )
		{
			if ( flag != 0 )
			{
				hasBindingFlags = true;

				break;
			}
		}

		if ( hasBindingFlags )
		{
			bindingFlagsCreateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
			bindingFlagsCreateInfo.pNext = m_createInfo.pNext;
			bindingFlagsCreateInfo.bindingCount = static_cast< uint32_t >(m_bindingFlags.size());
			bindingFlagsCreateInfo.pBindingFlags = m_bindingFlags.data();

			m_createInfo.pNext = &bindingFlagsCreateInfo;
		}

		const auto result = vkCreateDescriptorSetLayout(this->device()->handle(), &m_createInfo, nullptr, &m_handle);

		/* Reset pNext to avoid dangling pointer after this function returns. */
		if ( hasBindingFlags )
		{
			m_createInfo.pNext = bindingFlagsCreateInfo.pNext;
		}

		if ( result != VK_SUCCESS )
		{
			TraceError{ClassId} << "Unable to create descriptor set layout : " << vkResultToCString(result) << " !";

			return false;
		}

		this->setVulkanObjectName(this->device()->handle(), VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, reinterpret_cast< uint64_t >(m_handle));

		m_hash = DescriptorSetLayout::computeHash(m_setLayoutBindings, m_createInfo.flags);

		this->setCreated();

		return true;
	}

	bool
	DescriptorSetLayout::destroyFromHardware () noexcept
	{
		if ( !this->hasDevice() )
		{
			TraceError{ClassId} << "No device to destroy the descriptor set layout " << m_handle << " (" << this->identifier() << ") !";

			return false;
		}

		if ( m_handle != VK_NULL_HANDLE )
		{
			vkDestroyDescriptorSetLayout(this->device()->handle(), m_handle, nullptr);

			m_handle = VK_NULL_HANDLE;
		}

		/* NOTE: A layout may be instanced (bindings declared) but never created on hardware
		 * (e.g. LayoutManager dedup: another thread won the race). That case is already safe —
		 * the leak check (~AbstractObject) only fires on "created && !destroyed", so an uncreated
		 * object never warns. We only mark it destroyed; forcing setCreated() here would defeat
		 * leak detection for genuinely-created layouts. */
		this->setDestroyed();

		return true;
	}

	bool
	DescriptorSetLayout::declare (VkDescriptorSetLayoutBinding setLayoutBinding, VkDescriptorBindingFlags bindingFlags) noexcept
	{
		if ( this->isCreated() )
		{
			Tracer::error(ClassId, "Cannot declares binding when the descriptor set layout is created !");

			return false;
		}

		if ( setLayoutBinding.descriptorType >= VK_DESCRIPTOR_TYPE_MAX_ENUM )
		{
			Tracer::error(ClassId, "Invalid descriptor type !");

			return false;
		}

		auto bindingExists = std::ranges::any_of(m_setLayoutBindings, [setLayoutBinding] (const auto & current) {
			return current.binding == setLayoutBinding.binding;
		});

		if ( bindingExists )
		{
			TraceError{ClassId} << "Binding #" << setLayoutBinding.binding << " already declared in this descriptor set layout !";

			return false;
		}

		/* NOTE: The two lists grow together: one test covers both pushes (an overflow of a StaticVector ends the
		 * application). */
		if ( m_setLayoutBindings.full() )
		{
			TraceError{ClassId} << "The descriptor set layout '" << m_UUID << "' already holds " << MaxBindings << " bindings: binding #" << setLayoutBinding.binding << " is refused !";

			return false;
		}

		m_setLayoutBindings.emplace_back(setLayoutBinding);
		m_bindingFlags.emplace_back(bindingFlags);

		return true;
	}

	std::optional< DescriptorSetLayout::ExceededLimit >
	DescriptorSetLayout::exceededDeviceLimit () const noexcept
	{
		/* NOTE: Update-after-bind descriptors answer to the "…UpdateAfterBind…" limits, which count every set of a pipeline
		 * layout: the form over several layouts judges them. */
		if ( !this->hasDevice() || this->isUpdateAfterBind() )
		{
			return std::nullopt;
		}

		return firstExceededLimit(regularLimits(this->device()->physicalDevice()->propertiesVK10().limits), [this] (const auto & count) noexcept {
			for ( const auto & binding : m_setLayoutBindings )
			{
				count(binding);
			}
		});
	}

	std::optional< DescriptorSetLayout::ExceededLimit >
	DescriptorSetLayout::exceededDeviceLimit (std::span< const std::shared_ptr< DescriptorSetLayout > > layouts) noexcept
	{
		/* NOTE: The sets of one pipeline layout belong to one device: the first layout which has one gives the limits. */
		const DescriptorSetLayout * reference = nullptr;
		auto holdsUpdateAfterBind = false;

		for ( const auto & layout : layouts )
		{
			if ( layout == nullptr )
			{
				continue;
			}

			if ( reference == nullptr && layout->hasDevice() )
			{
				reference = layout.get();
			}

			holdsUpdateAfterBind = holdsUpdateAfterBind || layout->isUpdateAfterBind();
		}

		if ( reference == nullptr )
		{
			return std::nullopt;
		}

		const auto physicalDevice = reference->device()->physicalDevice();

		/* The sets which are not update-after-bind, together, against the regular limits
		 * (VUID-VkPipelineLayoutCreateInfo-descriptorType-03016 and following). */
		if ( const auto exceeded = firstExceededLimit(regularLimits(physicalDevice->propertiesVK10().limits), [layouts] (const auto & count) noexcept {
			forEachBindingOf(layouts, false, count);
		}); exceeded.has_value() )
		{
			return exceeded;
		}

		/* NOTE: Without an update-after-bind set the regular limits above are the stricter ones (a device gives
		 * "…UpdateAfterBind…" limits at least as large), and a device without descriptor indexing gives none to read. */
		if ( !holdsUpdateAfterBind )
		{
			return std::nullopt;
		}

		/* EVERY set together against the update-after-bind limits, which count the descriptors of a pipeline layout
		 * whether their set is update-after-bind or not (VUID-VkPipelineLayoutCreateInfo-descriptorType-03022 and
		 * following, -pSetLayouts-03036 and following). */
		return firstExceededLimit(updateAfterBindLimits(physicalDevice->propertiesVK12()), [layouts] (const auto & count) noexcept {
			forEachBindingOf(layouts, true, count);
		});
	}

	size_t
	DescriptorSetLayout::computeHash (const Bindings & bindings, VkDescriptorSetLayoutCreateFlags flags) noexcept
	{
		const auto hashCombine = [] (size_t & seed, size_t value) noexcept {
			seed ^= value + 0x9e3779b9 + (seed << 6) + (seed >> 2);
		};

		size_t hashValue = 0;
		hashCombine(hashValue, bindings.size());
		hashCombine(hashValue, flags);

		for ( const auto & binding : bindings )
		{
			hashCombine(hashValue, binding.binding);
			hashCombine(hashValue, binding.descriptorType);
			hashCombine(hashValue, binding.descriptorCount);
			hashCombine(hashValue, binding.stageFlags);
		}

		return hashValue;
	}

	std::ostream &
	operator<< (std::ostream & out, const DescriptorSetLayout & obj)
	{
		out << "Descriptor set layout @" << obj.m_handle << " (" << obj.identifier() << ") :\n";

		for ( const auto & setLayoutBinding : obj.m_setLayoutBindings )
		{
			out <<
				"Set layout binding : " << setLayoutBinding.binding << "\n"
				"\t" "Descriptor type: " << setLayoutBinding.descriptorType << "\n"
				"\t" "Descriptor count: " << setLayoutBinding.descriptorCount << "\n"
				"\t" "Stage flags: " << setLayoutBinding.stageFlags << "\n"
				"\t" "Immutable Samplers: " << static_cast< const void * >(setLayoutBinding.pImmutableSamplers) << "\n\n";
		}

		return out;
	}

	std::string
	to_string (const DescriptorSetLayout & obj) noexcept
	{
		std::stringstream output;

		output << obj;

		return output.str();
	}
}
