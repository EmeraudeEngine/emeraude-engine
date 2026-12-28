/*
 * src/Vulkan/GraphicsPipeline.hpp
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
#include <string>
#include <utility>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "AbstractDeviceDependentObject.hpp"

/* Local inclusions for usages. */
#include "ExactKey.hpp"
#include "PixelFactory/Color.hpp"
#include "StaticVector.hpp"
#include "ShaderModule.hpp"

/* Forward declarations */
namespace EmEn::Graphics
{
	enum class DepthConvention : uint8_t;
	enum class RenderPassType : uint8_t;
}

namespace EmEn::Vulkan
{
	class Device;
	class PipelineLayout;
	class RenderPass;
}

namespace EmEn::Graphics
{
	namespace Material
	{
		class Interface;
	}

	namespace RenderTarget
	{
		class Abstract;
	}

	namespace RenderableInstance
	{
		class Abstract;
	}

	class RasterizationOptions;
	class VertexBufferFormat;
}

namespace EmEn::Vulkan
{
	/**
	 * @brief The graphics pipeline class.
	 * @extends EmEn::Vulkan::AbstractDeviceDependentObject This Vulkan Object needs a device.
	 */
	class EMEN_LEAN_API GraphicsPipeline final : public AbstractDeviceDependentObject
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"VulkanGraphicsPipeline"};

			/**
			 * @brief Constructs a graphics pipeline.
			 * @param device A reference to a device smart pointer.
			 * @param createFlags The createInfo flags. Default none.
			 */
			explicit
			GraphicsPipeline (const std::shared_ptr< Device > & device, VkPipelineCreateFlags createFlags = 0) noexcept
				: AbstractDeviceDependentObject{device}
			{
				m_createInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
				m_createInfo.pNext = nullptr;
				m_createInfo.flags = createFlags;
				m_createInfo.stageCount = 0;
				m_createInfo.pStages = nullptr;
				m_createInfo.pVertexInputState = nullptr;
				m_createInfo.pInputAssemblyState = nullptr;
				m_createInfo.pTessellationState = nullptr;
				m_createInfo.pViewportState = nullptr;
				m_createInfo.pRasterizationState = nullptr;
				m_createInfo.pMultisampleState = nullptr;
				m_createInfo.pDepthStencilState = nullptr;
				m_createInfo.pColorBlendState = nullptr;
				m_createInfo.pDynamicState = nullptr;
				m_createInfo.layout = VK_NULL_HANDLE;
				m_createInfo.renderPass = VK_NULL_HANDLE;
				m_createInfo.subpass = 0;
				m_createInfo.basePipelineHandle = VK_NULL_HANDLE;
				m_createInfo.basePipelineIndex = -1;
			}

			/**
			 * @brief Constructs a graphics pipeline with a createInfo.
			 * @param device A reference to a device smart pointer.
			 * @param createInfo A reference to a createInfo.
			 */
			GraphicsPipeline (const std::shared_ptr< Device > & device, const VkGraphicsPipelineCreateInfo & createInfo) noexcept
				: AbstractDeviceDependentObject{device},
				m_createInfo{createInfo}
			{

			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			GraphicsPipeline (const GraphicsPipeline & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			GraphicsPipeline (GraphicsPipeline && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return GraphicsPipeline &
			 */
			GraphicsPipeline & operator= (const GraphicsPipeline & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return GraphicsPipeline &
			 */
			GraphicsPipeline & operator= (GraphicsPipeline && copy) noexcept = delete;

			/**
			 * @brief Destructs the graphics pipeline.
			 */
			~GraphicsPipeline () override
			{
				this->destroyFromHardware();
			}

			/** @copydoc EmEn::Vulkan::AbstractDeviceDependentObject::createOnHardware() */
			bool createOnHardware () noexcept override;

			/** @copydoc EmEn::Vulkan::AbstractDeviceDependentObject::destroyFromHardware() */
			bool destroyFromHardware () noexcept override;

			/**
			 * @brief Configures the shader stages of the pipeline.
			 * @param shaderModules A reference to a shader module smart pointer list.
			 * @return bool
			 */
			[[nodiscard]]
			bool configureShaderStages (const Base::StaticVector< std::shared_ptr< ShaderModule >, 5 > & shaderModules) noexcept;

			/**
			 * @brief Generates vertex input state into the graphics pipeline createInfo.
			 * @param vertexBufferFormat A reference to a vertex buffer format.
			 * @param flags Flags value for this stage. Default 0.
			 * @return bool
			 */
			[[nodiscard]]
			bool configureVertexInputState (const Graphics::VertexBufferFormat & vertexBufferFormat, VkPipelineVertexInputStateCreateFlags flags = 0) noexcept;

			/**
			 * @brief Configures an empty vertex input state for pipelines that generate vertices in the shader.
			 * @note This enables the fullscreen triangle pattern where gl_VertexIndex is used to compute positions.
			 * @param flags Flags value for this stage. Default 0.
			 * @return bool
			 */
			[[nodiscard]]
			bool configureEmptyVertexInputState (VkPipelineVertexInputStateCreateFlags flags = 0) noexcept;

			/**
			 * @brief Generates input assembly state into the graphics pipeline createInfo.
			 * @param vertexBufferFormat A reference to a vertex buffer format.
			 * @param flags Flags value for this stage. Default 0.
			 * @return bool
			 */
			[[nodiscard]]
			bool configureInputAssemblyState (const Graphics::VertexBufferFormat & vertexBufferFormat, VkPipelineInputAssemblyStateCreateFlags flags = 0) noexcept;

			/**
			 * @brief Generates input assembly state into the graphics pipeline createInfo with a direct topology.
			 * @param topology The primitive topology.
			 * @param primitiveRestartEnable Whether primitive restart is enabled. Default false.
			 * @param flags Flags value for this stage. Default 0.
			 * @return bool
			 */
			[[nodiscard]]
			bool configureInputAssemblyState (VkPrimitiveTopology topology, bool primitiveRestartEnable = false, VkPipelineInputAssemblyStateCreateFlags flags = 0) noexcept;

			/**
			 * @brief Generates tesselation state into the graphics pipeline createInfo.
			 * @param flags Flags value for this stage. Default 0.
			 * @param patchControlPoints The number of control points per patch.
			 * @return bool
			 */
			[[nodiscard]]
			bool configureTessellationState (uint32_t patchControlPoints, VkPipelineTessellationStateCreateFlags flags = 0) noexcept;

			/**
			 * @brief Generates viewport state into the graphics pipeline createInfo.
			 * @param width The width of the viewport.
			 * @param height The height of the viewport.
			 * @param flags Flags value for this stage. Default 0.
			 * @return bool
			 */
			[[nodiscard]]
			bool configureViewportState (uint32_t width, uint32_t height, VkPipelineViewportStateCreateFlags flags = 0) noexcept;

			/**
			 * @brief Generates rasterization state into the graphics pipeline createInfo.
			 * @note No pass gets a depth margin of its own: only the renderable's options give one, the same in every pass. A light
			 * pass adds its light, so a margin over the ambient pass would add the surfaces hidden within it too.
			 * @param depthConvention The convention of the target's depth (RenderTarget's ViewMatricesInterface::depthConvention()): the
			 * depth bias of the options means the same thing under both.
			 * @param options A pointer to rasterization options. Default none.
			 * @param flags Flags value for this stage. Default 0.
			 * @param mirroredViewport The pass renders through a MIRRORED projection, so the
			 * on-screen triangle winding is reversed and the front face must be inverted to keep
			 * back-face culling meaning the same thing. Cubemap render targets need it: their face
			 * convention is left-handed while a camera is right-handed. Default false.
			 * @return bool
			 */
			[[nodiscard]]
			bool configureRasterizationState (Graphics::DepthConvention depthConvention, const Graphics::RasterizationOptions * options = nullptr, VkPipelineRasterizationStateCreateFlags flags = 0, bool mirroredViewport = false) noexcept;

			/**
			 * @brief Generates rasterization state into the graphics pipeline createInfo.
			 * @param createInfo A reference to a VkPipelineRasterizationStateCreateInfo
			 * @return bool
			 */
			[[nodiscard]]
			bool configureRasterizationState (const VkPipelineRasterizationStateCreateInfo & createInfo) noexcept;

			/**
			 * @brief Generates multisample state into the graphics pipeline createInfo.
			 * @param renderTarget A reference to the render target.
			 * @param flags Flags value for this stage. Default 0.
			 * @return bool
			 */
			[[nodiscard]]
			bool configureMultisampleState (const Graphics::RenderTarget::Abstract & renderTarget, VkPipelineMultisampleStateCreateFlags flags = 0) noexcept;

			/**
			 * @brief Generates multisample state into the graphics pipeline createInfo with a direct sample count.
			 * @param sampleCount The number of samples (1 for single-sample, 2/4/8/16/32/64 for MSAA).
			 * @param flags Flags value for this stage. Default 0.
			 * @return bool
			 */
			[[nodiscard]]
			bool configureMultisampleState (uint32_t sampleCount, VkPipelineMultisampleStateCreateFlags flags = 0) noexcept;

			/**
			 * @brief Generates depth stencil state into the graphics pipeline createInfo.
			 * @param depthConvention The convention of the target's depth (RenderTarget's ViewMatricesInterface::depthConvention()).
			 * @param renderPassType The render pass type.
			 * @param renderableInstance A reference to the renderable instance.
			 * @param flags Flags value for this stage. Default 0.
			 * @return bool
			 */
			[[nodiscard]]
			bool configureDepthStencilState (Graphics::DepthConvention depthConvention, Graphics::RenderPassType renderPassType, const Graphics::RenderableInstance::Abstract & renderableInstance, VkPipelineDepthStencilStateCreateFlags flags = 0) noexcept;

			/**
			 * @brief Sets a custom depth/stencil state;
			 * @param createInfo A reference to a VkPipelineDepthStencilStateCreateInfo
			 * @return bool
			 */
			[[nodiscard]]
			bool configureDepthStencilState (const VkPipelineDepthStencilStateCreateInfo & createInfo) noexcept;

			/**
			 * @brief Generates color blend state into the graphics pipeline createInfo for simple alpha blending.
			 * @param premultipliedAlpha Set to true if the source uses premultiplied alpha (RGB already multiplied by A).
			 * When true, uses the formula: Cout = Csrc + Cdst × (1 - Asrc).
			 * When false (default), uses standard formula: Cout = Csrc × Asrc + Cdst × (1 - Asrc).
			 * @return bool
			 */
			[[nodiscard]]
			bool configureColorBlendStateForAlphaBlending (bool premultipliedAlpha = false) noexcept;

			/**
			 * @brief Generates color blend state into the graphics pipeline createInfo.
			 * @param renderPassType The render pass type.
			 * @param material A pointer to the material, nullptr for a renderable without one (drawn opaque, like the
			 * neutral output Saphir generates for it).
			 * @param blendColor A reference to a color for the blend operation. Default Black.
			 * @param flags Flags value for this stage. Default 0.
			 * @return bool
			 */
			[[nodiscard]]
			bool configureColorBlendState (Graphics::RenderPassType renderPassType, const Graphics::Material::Interface * material, const Base::PixelFactory::Color< float > & blendColor = Base::PixelFactory::Black, VkPipelineColorBlendStateCreateFlags flags = 0) noexcept;

			/**
			 * @brief Sets a custom color blend state;
			 * @param attachments A reference to an attachment blend operation list.
			 * @param createInfo A reference to a VkPipelineDepthStencilStateCreateInfo
			 * @return bool
			 */
			[[nodiscard]]
			bool configureColorBlendState (const Base::StaticVector< VkPipelineColorBlendAttachmentState, 8 > & attachments, const VkPipelineColorBlendStateCreateInfo & createInfo) noexcept;

			/**
			 * @brief Generates dynamic state into the graphics pipeline createInfo.
			 * @param dynamicStates A vector of dynamic states desired.
			 * @param flags Flags value for this stage. Default 0.
			 * @return bool
			 */
			[[nodiscard]]
			bool configureDynamicStates (const Base::StaticVector< VkDynamicState, 16 > & dynamicStates, VkPipelineDynamicStateCreateFlags flags = 0) noexcept;

			/**
			 * @brief Finalizes the configuration of the graphics pipeline.
			 * @note This should be done by the renderer.
			 * @param renderPass A reference to a render pass smart pointer.
			 * @param pipelineLayout A reference to a pipeline layout smart pointer.
			 * @param useTesselation Declares tesselation was enabled.
			 * @param isDynamicStateEnabled Declares dynamic states were enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool finalize (const std::shared_ptr< const RenderPass > & renderPass, const std::shared_ptr< PipelineLayout > & pipelineLayout, bool useTesselation, bool isDynamicStateEnabled) noexcept;

			/**
			 * @brief Recreates the graphics pipeline.
			 * @todo Check a better version here !
			 * @param renderTarget A reference to a render target to query the viewport.
			 * @param width The width of the viewport.
			 * @param height The height of the viewport.
			 * @return bool
			 */
			[[nodiscard]]
			bool recreateOnHardware (const Graphics::RenderTarget::Abstract & renderTarget, uint32_t width, uint32_t height) noexcept;

			/**
			 * @brief Recreates the graphics pipeline.
			 * @param renderTarget A reference to a render target to query the viewport.
			 * @return bool
			 */
			[[nodiscard]]
			bool recreateOnHardware (const Graphics::RenderTarget::Abstract & renderTarget) noexcept;

			/**
			 * @brief Returns the pipeline vulkan handle.
			 * @return VkPipeline
			 */
			[[nodiscard]]
			VkPipeline
			handle () const noexcept
			{
				return m_handle;
			}

			/**
			 * @brief Returns the list of color blend attachments.
			 * @return const Base::StaticVector< VkPipelineColorBlendAttachmentState, 8 > &
			 */
			[[nodiscard]]
			const Base::StaticVector< VkPipelineColorBlendAttachmentState, 8 > &
			colorBlendAttachments () const noexcept
			{
				return m_colorBlendAttachments;
			}

			/**
			 * @brief Appends an additional color blend attachment state.
			 * @note Used for MRT (Multiple Render Targets) when the render pass has
			 * more than one color attachment (e.g. normals buffer).
			 * @param state The blend attachment state to append.
			 */
			void
			appendColorBlendAttachment (const VkPipelineColorBlendAttachmentState & state) noexcept
			{
				m_colorBlendAttachments.emplace_back(state);
				m_colorBlendState.attachmentCount = static_cast< uint32_t >(m_colorBlendAttachments.size());
				m_colorBlendState.pAttachments = m_colorBlendAttachments.data();
			}

			/**
			 * @brief Returns the EXACT key of this graphics pipeline according to configured states, for the renderer's
			 * pipeline cache (Graphics::Renderer::finalizeGraphicsPipeline()).
			 * @note This should be called after all configure*() methods but before finalize().
			 * @note ⚠️ Every state that changes the pipeline belongs in the key, VALUES included (the depth-bias factors:
			 * docs/pipeline-caching-system.md). The key compares exactly (Base::ExactKey); until 2026-10-31 it was a bare
			 * size_t hash, so two pipelines whose hashes met shared one cache entry.
			 * @param renderPass The render pass that will be used with this pipeline.
			 * @return Base::ExactKey
			 */
			[[nodiscard]]
			Base::ExactKey getKey (const RenderPass & renderPass) const noexcept;

			/**
			 * @brief Names the pipeline for the slow-creation report (reportPipelineCreation()): kept in Release, where the
			 * Vulkan object identifier is compiled out.
			 * @param label The label (the generating program's name).
			 */
			void
			setLabel (std::string label) noexcept
			{
				m_label = std::move(label);
			}

		private:

			/**
			 * @brief Returns whether a dynamic state has been enabled.
			 * @param state The dynamic state to check.
			 * @return bool
			 */
			[[nodiscard]]
			bool hasDynamicState (VkDynamicState state) const noexcept;

			/**
			 * @brief Configures a default color blend state.
			 */
			void defaultColorBlendState () noexcept;

			VkPipeline m_handle{VK_NULL_HANDLE};
			VkGraphicsPipelineCreateInfo m_createInfo{};
			Base::StaticVector< VkPipelineShaderStageCreateInfo, 5 > m_shaderStages;
			VkPipelineVertexInputStateCreateInfo m_vertexInputState{};
			VkPipelineInputAssemblyStateCreateInfo m_inputAssemblyState{};
			VkPipelineTessellationStateCreateInfo m_tessellationState{};
			Base::StaticVector< VkViewport, 4 > m_viewports;
			Base::StaticVector< VkRect2D, 4 > m_scissors;
			VkPipelineViewportStateCreateInfo m_viewportState{};
			VkPipelineRasterizationStateCreateInfo m_rasterizationState{};
			VkPipelineMultisampleStateCreateInfo m_multisampleState{};
			VkPipelineDepthStencilStateCreateInfo m_depthStencilState{};
			Base::StaticVector< VkPipelineColorBlendAttachmentState, 8 > m_colorBlendAttachments;
			VkPipelineColorBlendStateCreateInfo m_colorBlendState{};
			Base::StaticVector< VkDynamicState, 16 > m_dynamicStates;
			VkPipelineDynamicStateCreateInfo m_dynamicState{};
			std::string m_label;
	};
}
