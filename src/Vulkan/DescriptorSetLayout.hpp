/*
 * src/Vulkan/DescriptorSetLayout.hpp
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
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <utility>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "AbstractDeviceDependentObject.hpp"

/* Local inclusions for usages. */
#include "StaticVector.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class Device;
}

namespace EmEn::Vulkan
{
	/**
	 * @brief The DescriptorSetLayout class
	 * @extends EmEn::Vulkan::AbstractDeviceDependentObject This is a device dependant vulkan object.
	 */
	class EMEN_LEAN_API DescriptorSetLayout final : public AbstractDeviceDependentObject
	{
		public:

			enum Flag : uint8_t
			{
				UseLocationVBO = 1
			};

			/** @brief Class identifier. */
			static constexpr auto ClassId{"VulkanDescriptorSetLayout"};

			/**
			 * @brief The most bindings one layout holds.
			 * @note Sized on the fullest set of the engine: a standard material with one texture per component type beside
			 * its block (27 + 1; Graphics::Material::StandardResource asserts it fits). A set which needs more raises this
			 * constant; declare() refuses the binding beyond it.
			 */
			static constexpr size_t MaxBindings{28};

			/** @brief The bindings of a layout. */
			using Bindings = Base::StaticVector< VkDescriptorSetLayoutBinding, MaxBindings >;

			/**
			 * @brief A limit of the device which the descriptors of a layout, or of several together, exceed
			 * (exceededDeviceLimit()).
			 */
			struct ExceededLimit
			{
				/** @brief The name of the limit in VkPhysicalDeviceLimits, or in VkPhysicalDeviceVulkan12Properties for an
				 * "…UpdateAfterBind…" one. */
				const char * name{nullptr};
				/** @brief The descriptors declared against that limit. */
				uint64_t declared{0};
				/** @brief What the device accepts. */
				uint32_t accepted{0};
			};

			/**
			 * @brief Constructs a descriptor set layout.
			 * @param device A reference to a smart pointer of a device.
			 * @param UUID A reference to a string [std::move].
			 * @param createFlags The createInfo flags. Default none.
			 */
			explicit
			DescriptorSetLayout (const std::shared_ptr< Device > & device, std::string UUID, VkDescriptorSetLayoutCreateFlags createFlags = 0) noexcept
				: AbstractDeviceDependentObject{device},
				m_UUID{std::move(UUID)}
			{
				m_createInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
				m_createInfo.pNext = nullptr;
				m_createInfo.flags = createFlags;
				m_createInfo.bindingCount = 0;
				m_createInfo.pBindings = nullptr;
			}

			/**
			 * @brief Constructs a descriptor set layout with createInfo.
			 * @param device A reference to a smart pointer to a device where the render pass will be performed.
			 * @param UUID A reference to a string [std::move].
			 * @param createInfo A reference to a createInfo.
			 */
			DescriptorSetLayout (const std::shared_ptr< Device > & device, std::string UUID, const VkDescriptorSetLayoutCreateInfo & createInfo) noexcept
				: AbstractDeviceDependentObject{device},
				m_createInfo{createInfo},
				m_UUID{std::move(UUID)}
			{

			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			DescriptorSetLayout (const DescriptorSetLayout & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			DescriptorSetLayout (DescriptorSetLayout && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 */
			DescriptorSetLayout & operator= (const DescriptorSetLayout & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 */
			DescriptorSetLayout & operator= (DescriptorSetLayout && copy) noexcept = delete;

			/**
			 * @brief Destructs the descriptor set layout.
			 */
			~DescriptorSetLayout () override
			{
				this->destroyFromHardware();
			}

			/** @copydoc EmEn::Vulkan::AbstractDeviceDependentObject::createOnHardware() */
			bool createOnHardware () noexcept override;

			/** @copydoc EmEn::Vulkan::AbstractDeviceDependentObject::destroyFromHardware() */
			bool destroyFromHardware () noexcept override;

			/**
			 * @brief Returns the UUID of the descriptor set layout.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			UUID () const noexcept
			{
				return m_UUID;
			}

			/**
			 * @brief Declares a set layout binding.
			 * @param setLayoutBinding The binding to declare.
			 * @param bindingFlags Optional binding flags (for UPDATE_AFTER_BIND, PARTIALLY_BOUND, etc.). Default 0.
			 * @return bool False, with a trace, when the layout is already created, the descriptor type is invalid, the
			 * binding point is already declared, or the layout already holds MaxBindings bindings.
			 */
			bool declare (VkDescriptorSetLayoutBinding setLayoutBinding, VkDescriptorBindingFlags bindingFlags = 0) noexcept;

			/**
			 * @brief Declares a sampler binding.
			 * @param binding The binding point.
			 * @param stageFlags Define at which stage of the shader the bond appears. Default all.
			 * @param descriptorCount Define the number of descriptors to bind. Default 1.
			 * @param pImmutableSamplers The immutable samplers to bind. Default none.
			 * @return bool
			 */
			bool
			declareSampler (uint32_t binding, VkShaderStageFlags stageFlags = VK_SHADER_STAGE_ALL, uint32_t descriptorCount = 1, const VkSampler * pImmutableSamplers = nullptr) noexcept
			{
				return this->declare(VkDescriptorSetLayoutBinding{
					binding,
					VK_DESCRIPTOR_TYPE_SAMPLER,
					descriptorCount,
					stageFlags,
					pImmutableSamplers
				});
			}

			/**
			 * @brief Declare combined image sampler binding.
			 * @param binding The binding point.
			 * @param stageFlags Define at which stage of the shader the bond appears. Default all.
			 * @param descriptorCount Define the number of descriptors to bind. Default 1.
			 * @param pImmutableSamplers The immutable samplers to bind. Default none.
			 * @return bool
			 */
			bool
			declareCombinedImageSampler (uint32_t binding, VkShaderStageFlags stageFlags = VK_SHADER_STAGE_ALL, uint32_t descriptorCount = 1, const VkSampler * pImmutableSamplers = nullptr) noexcept
			{
				return this->declare(VkDescriptorSetLayoutBinding{
					binding,
					VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
					descriptorCount,
					stageFlags,
					pImmutableSamplers
				});
			}

			/**
			 * @brief Declares sampled image binding.
			 * @param binding The binding point.
			 * @param stageFlags Define at which stage of the shader the bond appears. Default all.
			 * @param descriptorCount Define the number of descriptors to bind. Default 1.
			 * @return bool
			 */
			bool
			declareSampledImage (uint32_t binding, VkShaderStageFlags stageFlags = VK_SHADER_STAGE_ALL, uint32_t descriptorCount = 1) noexcept
			{
				return this->declare(VkDescriptorSetLayoutBinding{
					binding,
					VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
					descriptorCount,
					stageFlags,
					nullptr
				});
			}

			/**
			 * @brief Declares storage image binding.
			 * @param binding The binding point.
			 * @param stageFlags Define at which stage of the shader the bond appears. Default all.
			 * @param descriptorCount Define the number of descriptors to bind. Default 1.
			 * @return bool
			 */
			bool
			declareStorageImage (uint32_t binding, VkShaderStageFlags stageFlags = VK_SHADER_STAGE_ALL, uint32_t descriptorCount = 1) noexcept
			{
				return this->declare(VkDescriptorSetLayoutBinding{
					binding,
					VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
					descriptorCount,
					stageFlags,
					nullptr
				});
			}

			/**
			 * @brief Declares uniform texel buffer binding.
			 * @param binding The binding point.
			 * @param stageFlags Define at which stage of the shader the bond appears. Default all.
			 * @param descriptorCount Define the number of descriptors to bind. Default 1.
			 * @return bool
			 */
			bool
			declareUniformTexelBuffer (uint32_t binding, VkShaderStageFlags stageFlags = VK_SHADER_STAGE_ALL, uint32_t descriptorCount = 1) noexcept
			{
				return this->declare(VkDescriptorSetLayoutBinding{
					binding,
					VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER,
					descriptorCount,
					stageFlags,
					nullptr
				});
			}

			/**
			 * @brief Declares storage texel buffer binding.
			 * @param binding The binding point.
			 * @param stageFlags Define at which stage of the shader the bond appears. Default all.
			 * @param descriptorCount Define the number of descriptors to bind. Default 1.
			 * @return bool
			 */
			bool
			declareStorageTexelBuffer (uint32_t binding, VkShaderStageFlags stageFlags = VK_SHADER_STAGE_ALL, uint32_t descriptorCount = 1) noexcept
			{
				return this->declare(VkDescriptorSetLayoutBinding{
					binding,
					VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER,
					descriptorCount,
					stageFlags,
					nullptr
				});
			}

			/**
			 * @brief Declares uniform buffer binding.
			 * @param binding The binding point.
			 * @param stageFlags Define at which stage of the shader the bond appears. Default all.
			 * @param descriptorCount Define the number of descriptors to bind. Default 1.
			 * @return bool
			 */
			bool
			declareUniformBuffer (uint32_t binding, VkShaderStageFlags stageFlags = VK_SHADER_STAGE_ALL, uint32_t descriptorCount = 1) noexcept
			{
				return this->declare(VkDescriptorSetLayoutBinding{
					binding,
					VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
					descriptorCount,
					stageFlags,
					nullptr
				});
			}

			/**
			 * @brief Declares storage buffer binding.
			 * @param binding The binding point.
			 * @param stageFlags Define at which stage of the shader the bond appears. Default all.
			 * @param descriptorCount Define the number of descriptors to bind. Default 1.
			 * @return bool
			 */
			bool
			declareStorageBuffer (uint32_t binding, VkShaderStageFlags stageFlags = VK_SHADER_STAGE_ALL, uint32_t descriptorCount = 1) noexcept
			{
				return this->declare(VkDescriptorSetLayoutBinding{
					binding,
					VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
					descriptorCount,
					stageFlags,
					nullptr
				});
			}

			/**
			 * @brief Declares uniform buffer dynamic binding.
			 * @param binding The binding point.
			 * @param stageFlags Define at which stage of the shader the bond appears. Default all.
			 * @param descriptorCount Define the number of descriptors to bind. Default 1.
			 * @return bool
			 */
			bool
			declareUniformBufferDynamic (uint32_t binding, VkShaderStageFlags stageFlags = VK_SHADER_STAGE_ALL, uint32_t descriptorCount = 1) noexcept
			{
				return this->declare(VkDescriptorSetLayoutBinding{
					binding,
					VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
					descriptorCount,
					stageFlags,
					nullptr
				});
			}

			/**
			 * @brief Declares storage texel dynamic binding.
			 * @param binding The binding point.
			 * @param stageFlags Define at which stage of the shader the bond appears. Default all.
			 * @param descriptorCount Define the number of descriptors to bind. Default 1.
			 * @return bool
			 */
			bool
			declareStorageTexelDynamic (uint32_t binding, VkShaderStageFlags stageFlags = VK_SHADER_STAGE_ALL, uint32_t descriptorCount = 1) noexcept
			{
				return this->declare(VkDescriptorSetLayoutBinding{
					binding,
					VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC,
					descriptorCount,
					stageFlags,
					nullptr
				});
			}

			/**
			 * @brief Declares input attachment binding.
			 * @param binding The binding point.
			 * @param stageFlags Define at which stage of the shader the bond appears. Default all.
			 * @param descriptorCount Define the number of descriptors to bind. Default 1.
			 * @return bool
			 */
			bool
			declareInputAttachment (uint32_t binding, VkShaderStageFlags stageFlags = VK_SHADER_STAGE_ALL, uint32_t descriptorCount = 1) noexcept
			{
				return this->declare(VkDescriptorSetLayoutBinding{
					binding,
					VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT,
					descriptorCount,
					stageFlags,
					nullptr
				});
			}

			/**
			 * @brief Declares inline uniform block binding.
			 * @param binding The binding point.
			 * @param stageFlags Define at which stage of the shader the bond appears. Default all.
			 * @param descriptorCount Define the number of descriptors to bind. Default 1.
			 * @return bool
			 */
			bool
			declareInlineUniformBlockEXT (uint32_t binding, VkShaderStageFlags stageFlags = VK_SHADER_STAGE_ALL, uint32_t descriptorCount = 1) noexcept
			{
				return this->declare(VkDescriptorSetLayoutBinding{
					binding,
					VK_DESCRIPTOR_TYPE_INLINE_UNIFORM_BLOCK_EXT,
					descriptorCount,
					stageFlags,
					nullptr
				});
			}

			/**
			 * @brief Declares acceleration structure binding.
			 * @param binding The binding point.
			 * @param stageFlags Define at which stage of the shader the bond appears. Default all.
			 * @param descriptorCount Define the number of descriptors to bind. Default 1.
			 * @return bool
			 */
			bool
			declareAccelerationStructureKHR (uint32_t binding, VkShaderStageFlags stageFlags = VK_SHADER_STAGE_ALL, uint32_t descriptorCount = 1) noexcept
			{
				return this->declare(VkDescriptorSetLayoutBinding{
					binding,
					VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
					descriptorCount,
					stageFlags,
					nullptr
				});
			}

			/**
			 * @brief Declares acceleration structure binding.
			 * @param binding The binding point.
			 * @param stageFlags Define at which stage of the shader the bond appears. Default all.
			 * @param descriptorCount Define the number of descriptors to bind. Default 1.
			 * @return bool
			 */
			bool
			declareAccelerationStructureNV (uint32_t binding, VkShaderStageFlags stageFlags = VK_SHADER_STAGE_ALL, uint32_t descriptorCount = 1) noexcept
			{
				return this->declare(VkDescriptorSetLayoutBinding{
					binding,
					VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_NV,
					descriptorCount,
					stageFlags,
					nullptr
				});
			}

			/**
			 * @brief Returns the first limit of the device which the descriptors declared so far exceed, the layout ALONE.
			 * @note A device counts the descriptors of EVERY set of a pipeline layout, for one stage
			 * ("maxPerStageDescriptor…", "maxPerStageResources") and in all ("maxDescriptorSet…"): a layout which exceeds one
			 * alone can be bound by no pipeline. The reverse does not hold: a layout which passes can still be too much beside
			 * the other sets of a pipeline — the form over several layouts judges that, at the creation of a pipeline layout.
			 * @note A layout created for update-after-bind is bounded by other limits and is not judged (std::nullopt), and
			 * neither is a layout without a device. Inline uniform blocks and acceleration structures are not counted.
			 * @return std::optional< ExceededLimit >
			 */
			[[nodiscard]]
			std::optional< ExceededLimit > exceededDeviceLimit () const noexcept;

			/**
			 * @brief Returns the first limit of the device which the descriptors of several layouts exceed TOGETHER: the sets
			 * of one pipeline layout, which is where a device counts them.
			 * @note Two families of limits (VkPipelineLayoutCreateInfo, the valid usages "descriptorType-03016" and following):
			 * the layouts which are NOT update-after-bind are summed against VkPhysicalDeviceLimits, for one stage and in all;
			 * and, once one layout of the list is update-after-bind, EVERY layout is summed against the
			 * "…UpdateAfterBind…" limits of VkPhysicalDeviceVulkan12Properties.
			 * @note Not counted: the colour attachments of the framebuffer ("maxPerStageResources" counts them for the fragment
			 * stage: only a graphics pipeline knows them), inline uniform blocks, acceleration structures.
			 * @param layouts The descriptor set layouts of one pipeline layout. A null pointer is skipped.
			 * @return std::optional< ExceededLimit > std::nullopt when nothing is exceeded, or when no layout has a device.
			 */
			[[nodiscard]]
			static std::optional< ExceededLimit > exceededDeviceLimit (std::span< const std::shared_ptr< DescriptorSetLayout > > layouts) noexcept;

			/**
			 * @brief Returns the bindings declared so far.
			 * @return const Bindings &
			 */
			[[nodiscard]]
			const Bindings &
			bindings () const noexcept
			{
				return m_setLayoutBindings;
			}

			/**
			 * @brief Returns whether the layout was declared for update-after-bind descriptors
			 * (VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT): they answer to other limits of the device.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isUpdateAfterBind () const noexcept
			{
				return (m_createInfo.flags & VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT) != 0;
			}

			/**
			 * @brief Returns the descriptor pool handle.
			 * @return VkDescriptorSetLayout
			 */
			[[nodiscard]]
			VkDescriptorSetLayout
			handle () const noexcept
			{
				return m_handle;
			}

			/**
			 * @brief Returns the descriptor pool createInfo.
			 * @return const VkDescriptorSetLayoutCreateInfo &
			 */
			[[nodiscard]]
			const VkDescriptorSetLayoutCreateInfo &
			createInfo () const noexcept
			{
				return m_createInfo;
			}

			/**
			 * @brief Returns the descriptor set layout hash.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			getHash () const noexcept
			{
				/* Frozen at the creation (the bindings cannot change after it): a program cache key reads it for every
				 * draw of every frame. */
				return this->isCreated() ? m_hash : DescriptorSetLayout::computeHash(m_setLayoutBindings, m_createInfo.flags);
			}

			/**
			 * @brief Returns a hash for a descriptor layout according to constructor params.
			 * @return size_t
			 */
			[[nodiscard]]
			static size_t computeHash (const Bindings & bindings, VkDescriptorSetLayoutCreateFlags flags) noexcept;

		private:

			/**
			 * @brief STL streams printable object.
			 * @param out A reference to the stream output.
			 * @param obj A reference to the object to print.
			 * @return std::ostream &
			 */
			friend EMEN_API std::ostream & operator<< (std::ostream & out, const DescriptorSetLayout & obj);

			VkDescriptorSetLayout m_handle{VK_NULL_HANDLE};
			VkDescriptorSetLayoutCreateInfo m_createInfo{};
			std::string m_UUID;
			Bindings m_setLayoutBindings;
			Base::StaticVector< VkDescriptorBindingFlags, MaxBindings > m_bindingFlags;
			/** @brief The layout's hash, computed once by createOnHardware() (getHash()). */
			size_t m_hash{0};
	};

	/**
	 * @brief Stringifies the object.
	 * @param obj A reference to the object to print.
	 * @return std::string
	 */
	EMEN_API std::string to_string (const DescriptorSetLayout & obj) noexcept;
}
