/*
 * src/Vulkan/PipelineLayout.hpp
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
#include <memory>
#include <string>

/* Local inclusions for inheritances. */
#include "AbstractDeviceDependentObject.hpp"

/* Local inclusions for usages. */
#include "StaticVector.hpp"

namespace EmEn::Vulkan
{
	class Device;
	class DescriptorSetLayout;
}

namespace EmEn::Vulkan
{
	/**
	 * @brief The PipelineLayout class. This class describes all external resources used by shaders, UBO, samples, push_constant, except the VBO.
	 * @extends EmEn::Vulkan::AbstractDeviceDependentObject This Vulkan object needs a device.
	 */
	class EMEN_LEAN_API PipelineLayout final : public AbstractDeviceDependentObject
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"VulkanPipelineLayout"};

			/**
			 * @brief Constructs a pipeline layout.
			 * @param device A reference to a smart pointer of a device.
			 * @param UUID A reference to a string [std::move].
			 * @param descriptorSetLayouts A reference to a list of descriptor set layouts. Default empty.
			 * @param pushConstantRanges A reference to a list of push constant ranges. Default empty.
			 * @param createFlags The createInfo flags. Default none.
			 */
			explicit
			PipelineLayout (const std::shared_ptr< Device > & device, std::string UUID, const Base::StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > & descriptorSetLayouts = {}, const Base::StaticVector< VkPushConstantRange, 4 > & pushConstantRanges = {}, VkPipelineLayoutCreateFlags createFlags = 0) noexcept
				: AbstractDeviceDependentObject{device},
				m_UUID{std::move(UUID)},
				m_descriptorSetLayouts{descriptorSetLayouts},
				m_pushConstantRanges{pushConstantRanges}
			{
				m_createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
				m_createInfo.pNext = nullptr;
				m_createInfo.flags = createFlags;
				m_createInfo.setLayoutCount = 0;
				m_createInfo.pSetLayouts = nullptr;
				m_createInfo.pushConstantRangeCount = 0;
				m_createInfo.pPushConstantRanges = nullptr;
			}

			/**
			 * @brief Constructs a pipeline layout with createInfo.
			 * @param device A reference to a smart pointer of a device.
			 * @param UUID A reference to a string [std::move].
			 * @param createInfo A reference to a createInfo.
			 * @param descriptorSetLayouts A reference to a list of descriptor set layouts. Default empty.
			 * @param pushConstantRanges A reference to a list of push constant ranges. Default empty.
			 */
			PipelineLayout (const std::shared_ptr< Device > & device, std::string UUID, const VkPipelineLayoutCreateInfo & createInfo, const Base::StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > & descriptorSetLayouts = {}, const Base::StaticVector< VkPushConstantRange, 4 > & pushConstantRanges = {}) noexcept
				: AbstractDeviceDependentObject{device},
				m_createInfo{createInfo},
				m_UUID{std::move(UUID)},
				m_descriptorSetLayouts{descriptorSetLayouts},
				m_pushConstantRanges{pushConstantRanges}
			{

			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			PipelineLayout (const PipelineLayout & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			PipelineLayout (PipelineLayout && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 */
			PipelineLayout & operator= (const PipelineLayout & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 */
			PipelineLayout & operator= (PipelineLayout && copy) noexcept = delete;

			/**
			 * @brief Destructs the pipeline layout.
			 */
			~PipelineLayout () override
			{
				this->destroyFromHardware();
			}

			/**
			 * @brief Performs an equality comparison between pipeline layouts.
			 * @param operand A reference to another pipeline layout.
			 * @return bool
			 */
			[[nodiscard]]
			bool operator== (const PipelineLayout & operand) const noexcept;

			/**
			 * @brief Performs an inequality comparison between pipeline layouts.
			 * @param operand A reference to another pipeline layout.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			operator!= (const PipelineLayout & operand) const noexcept
			{
				return !this->operator==(operand);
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
			 * @brief Returns the pipeline layout vulkan handle.
			 * @return VkPipelineLayout
			 */
			[[nodiscard]]
			VkPipelineLayout
			handle () const noexcept
			{
				return m_handle;
			}

			/**
			 * @brief Returns the pipeline layout createInfo.
			 * @return const VkPipelineLayoutCreateInfo &
			 */
			[[nodiscard]]
			const VkPipelineLayoutCreateInfo &
			createInfo () const noexcept
			{
				return m_createInfo;
			}

			/**
			 * @brief Returns the list of descriptor set layouts associated with this pipeline layout.
			 * @return const Base::StaticVector< shared_ptr< DescriptorSetLayout >, 4 > &
			 */
			[[nodiscard]]
			const Base::StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > &
			descriptorSetLayouts () const noexcept
			{
				return m_descriptorSetLayouts;
			}

			/**
			 * @brief Returns the push constant range list.
			 * @return const Base::StaticVector< VkPushConstantRange, 4 > &
			 */
			[[nodiscard]]
			const Base::StaticVector< VkPushConstantRange, 4 > &
			pushConstantRanges () const noexcept
			{
				return m_pushConstantRanges;
			}

			/**
			 * @brief Returns the pipeline layout hash.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			getHash () const noexcept
			{
				return PipelineLayout::computeHash(m_descriptorSetLayouts, m_pushConstantRanges, m_createInfo.flags);
			}

			/**
			 * @brief Returns a hash for a pipeline layout according to constructor params.
			 * @param descriptorSetLayouts A reference to a list of descriptor set layouts.
			 * @param pushConstantRanges A reference to a list of push constant ranges.
			 * @param flags Flags for the createInfo.
			 * @return size_t
			 */
			[[nodiscard]]
			static size_t computeHash (const Base::StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > & descriptorSetLayouts, const Base::StaticVector< VkPushConstantRange, 4 > & pushConstantRanges, VkPipelineLayoutCreateFlags flags) noexcept;

		private:

			/**
			 * @brief STL streams printable object.
			 * @param out A reference to the stream output.
			 * @param obj A reference to the object to print.
			 * @return std::ostream &
			 */
			friend EMEN_API std::ostream & operator<< (std::ostream & out, const PipelineLayout & obj);

			VkPipelineLayout m_handle{VK_NULL_HANDLE};
			VkPipelineLayoutCreateInfo m_createInfo{};
			std::string m_UUID;
			Base::StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > m_descriptorSetLayouts;
			Base::StaticVector< VkPushConstantRange, 4 > m_pushConstantRanges;
	};

	/**
	 * @brief Stringifies the object.
	 * @param obj A reference to the object to print.
	 * @return std::string
	 */
	EMEN_API std::string to_string (const PipelineLayout & obj) noexcept;
}
