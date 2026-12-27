/*
 * src/Graphics/SceneRenderTarget.cpp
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

#include "SceneRenderTarget.hpp"

/* STL inclusions. */
#include <array>
#include <initializer_list>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/FramebufferPrecisions.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/Types.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "PixelFactory/Processor.hpp"
#include "Scenes/AVConsole/Types.hpp"
#include "Tracer.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/Framebuffer.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/ImageView.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/RenderPass.hpp"
#include "Vulkan/RenderSubPass.hpp"
#include "Vulkan/Sync/ImageMemoryBarrier.hpp"
#include "Vulkan/TransferManager.hpp"

namespace EmEn::Graphics
{
	SceneRenderTarget::SceneRenderTarget (const std::string & name, uint32_t width, uint32_t height, VkFormat colorFormat, VkFormat normalsFormat, VkFormat materialPropertiesFormat, VkFormat albedoFormat, VkFormat velocityFormat, VkFormat reactiveFormat, VkFormat spriteLightFormat, VkFormat depthFormat, float viewDistance) noexcept
		: Abstract{
			name,
			FramebufferPrecisions{8, 8, 8, 8, 24, 0, 1},
			{width, height, 1U},
			viewDistance,
			RenderTargetType::View,
			Scenes::AVConsole::ConnexionType::Both,
			false,
			true
		},
		m_colorFormat{colorFormat},
		m_normalsFormat{normalsFormat},
		m_materialPropertiesFormat{materialPropertiesFormat},
		m_albedoFormat{albedoFormat},
		m_velocityFormat{velocityFormat},
		m_reactiveFormat{reactiveFormat},
		m_spriteLightFormat{spriteLightFormat},
		m_depthFormat{depthFormat}
	{

	}

	Base::StaticVector< VkClearValue, 8 >
	SceneRenderTarget::clearValues (const ClearPalette & palette) const noexcept
	{
		Base::StaticVector< VkClearValue, 8 > values;

		values.emplace_back(palette.color);

		if ( m_normalsFormat != VK_FORMAT_UNDEFINED )
		{
			values.emplace_back(palette.normals);
		}

		if ( m_materialPropertiesFormat != VK_FORMAT_UNDEFINED )
		{
			values.emplace_back(palette.materialProperties);
		}

		if ( m_albedoFormat != VK_FORMAT_UNDEFINED )
		{
			values.emplace_back(palette.albedo);
		}

		if ( m_velocityFormat != VK_FORMAT_UNDEFINED )
		{
			values.emplace_back(palette.velocity);
		}

		if ( m_reactiveFormat != VK_FORMAT_UNDEFINED )
		{
			values.emplace_back(palette.reactive);
		}

		if ( m_spriteLightFormat != VK_FORMAT_UNDEFINED )
		{
			values.emplace_back(palette.spriteLight);
		}

		if ( m_depthFormat != VK_FORMAT_UNDEFINED )
		{
			values.emplace_back(palette.depthStencil);
		}

		return values;
	}

	std::optional< uint32_t >
	SceneRenderTarget::reactiveColorAttachmentIndex () const noexcept
	{
		if ( m_reactiveFormat == VK_FORMAT_UNDEFINED )
		{
			return std::nullopt;
		}

		uint32_t index = 1;

		for ( const auto format : {m_normalsFormat, m_materialPropertiesFormat, m_albedoFormat, m_velocityFormat} )
		{
			if ( format != VK_FORMAT_UNDEFINED )
			{
				++index;
			}
		}

		return index;
	}

	void
	SceneRenderTarget::setViewDistance (float meters) noexcept
	{
		const auto & ext = this->extent();
		const auto width = static_cast< float >(ext.width);
		const auto height = static_cast< float >(ext.height);

		if ( this->isOrthographicProjection() )
		{
			m_viewMatrices.updateOrthographicViewProperties(width, height, m_viewMatrices.nearPlane(), meters);
		}
		else
		{
			m_viewMatrices.updatePerspectiveViewProperties(width, height, m_viewMatrices.fieldOfView(), meters);
		}
	}

	void
	SceneRenderTarget::updateViewRangesProperties (float fovOrNear, float distanceOrFar) noexcept
	{
		const auto & ext = this->extent();
		const auto width = static_cast< float >(ext.width);
		const auto height = static_cast< float >(ext.height);

		if ( this->isOrthographicProjection() )
		{
			m_viewMatrices.updateOrthographicViewProperties(width, height, fovOrNear, distanceOrFar);
		}
		else
		{
			m_viewMatrices.updatePerspectiveViewProperties(width, height, fovOrNear, distanceOrFar);
		}
	}

	float
	SceneRenderTarget::aspectRatio () const noexcept
	{
		if ( this->extent().height == 0 )
		{
			return 0.0F;
		}

		return static_cast< float >(this->extent().width) / static_cast< float >(this->extent().height);
	}

	bool
	SceneRenderTarget::isCubemap () const noexcept
	{
		return false;
	}

	const Vulkan::Framebuffer *
	SceneRenderTarget::framebuffer () const noexcept
	{
		return m_framebuffer.get();
	}

	const Vulkan::Framebuffer *
	SceneRenderTarget::postProcessFramebuffer () const noexcept
	{
		return m_postProcessFramebuffer.get();
	}

	const ViewMatricesInterface &
	SceneRenderTarget::viewMatrices () const noexcept
	{
		if ( m_sourceViewMatrices != nullptr )
		{
			return *m_sourceViewMatrices;
		}

		return m_viewMatrices;
	}

	ViewMatricesInterface &
	SceneRenderTarget::viewMatrices () noexcept
	{
		if ( m_sourceViewMatrices != nullptr )
		{
			return *m_sourceViewMatrices;
		}

		return m_viewMatrices;
	}

	bool
	SceneRenderTarget::isReadyForRendering () const noexcept
	{
		return m_isReadyForRendering;
	}

	Scenes::AVConsole::VideoType
	SceneRenderTarget::videoType () const noexcept
	{
		return Scenes::AVConsole::VideoType::View;
	}

	bool
	SceneRenderTarget::capture (Vulkan::TransferManager & transferManager, uint32_t layerIndex, bool keepAlpha, bool withDepthBuffer, bool /*withStencilBuffer*/, std::array< Base::PixelFactory::Pixmap< uint8_t >, 3 > & result) const noexcept
	{
		if ( layerIndex > 0 )
		{
			TraceWarning{ClassId} << "SceneRenderTarget does not support layered images. Layer " << layerIndex << " requested, using layer 0 instead for '" << this->id() << "'.";
		}

		if ( m_colorImage != nullptr && m_colorImage->isCreated() )
		{
			if ( !transferManager.downloadImage(*m_colorImage, 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, result[0]) )
			{
				TraceError{ClassId} << "Failed to capture color buffer for '" << this->id() << "' !";
				return false;
			}

			if ( !keepAlpha )
			{
				result[0] = Base::PixelFactory::Processor< uint8_t >::toRGB(result[0]);
			}
		}

		if ( withDepthBuffer && m_depthStencilImage != nullptr && m_depthStencilImage->isCreated() )
		{
			if ( !transferManager.downloadImage(*m_depthStencilImage, 0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_ASPECT_DEPTH_BIT, result[1]) )
			{
				TraceWarning{ClassId} << "Failed to capture depth buffer for '" << this->id() << "' !";
			}
		}

		return true;
	}

	void
	SceneRenderTarget::updateVideoDeviceProperties (float fovOrNear, float distanceOrFar, bool isOrthographicProjection) noexcept
	{
		this->setOrthographicProjection(isOrthographicProjection);
		this->updateViewRangesProperties(fovOrNear, distanceOrFar);
	}

	void
	SceneRenderTarget::updateNearestObjectDistance (float distance) noexcept
	{
		m_viewMatrices.setNearestObjectDistance(distance);

		/* The near plane is derived on every projection update, so the new distance only takes
		 * effect once one happens — force it now rather than leave the view a frame behind, and
		 * only for a perspective projection, the orthographic one carrying an explicit near. */
		if ( !this->isOrthographicProjection() )
		{
			this->setViewDistance(m_viewMatrices.farPlane());
		}
	}

	Base::Math::CartesianFrame< float >
	SceneRenderTarget::getWorldCoordinates () const noexcept
	{
		return m_worldCoordinates;
	}

	void
	SceneRenderTarget::updateDeviceFromCoordinates (const Base::Math::CartesianFrame< float > & worldCoordinates, const Base::Math::Vector< 3, float > & worldVelocity) noexcept
	{
		m_worldCoordinates = worldCoordinates;
		m_viewMatrices.updateViewCoordinates(worldCoordinates, worldVelocity);
	}

	bool
	SceneRenderTarget::writeCombinedImageSampler (const Vulkan::DescriptorSet & /*descriptorSet*/, uint32_t /*bindingIndex*/) const noexcept
	{
		return false;
	}

	std::shared_ptr< Vulkan::RenderPass >
	SceneRenderTarget::createRenderPass (Renderer & renderer) const noexcept
	{
		return this->buildScenePass(renderer, false);
	}

	std::shared_ptr< Vulkan::RenderPass >
	SceneRenderTarget::buildScenePass (Renderer & renderer, bool resume) const noexcept
	{
		auto renderPass = std::make_shared< Vulkan::RenderPass >(renderer.device(), 0);
		renderPass->setIdentifier(ClassId, this->id(), resume ? "ResumeRenderPass" : "RenderPass");

		/* The RESUME variant LOADS every attachment in its attachment layout and is otherwise IDENTICAL — no subpass
		 * dependency either: Vulkan render pass compatibility ignores only the load/store operations and the layouts, so
		 * the pipelines sealed against the CLEAR pass draw in it (the post-process LOAD variant, which carries two
		 * dependencies, is not compatible). Its synchronisation is the caller's (DeferredLightResolve's barriers). */
		const auto loadOp = resume ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
		const auto colorInitialLayout = resume ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
		const auto depthInitialLayout = resume ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;

		Vulkan::RenderSubPass subPass{VK_PIPELINE_BIND_POINT_GRAPHICS, 0};

		/* Attachment 0: Color buffer.
		 * The finalLayout is COLOR_ATTACHMENT_OPTIMAL because this is an internal render target,
		 * not a swapchain image. The post-processor will transition it to TRANSFER_SRC when needed. */
		renderPass->addAttachmentDescription(VkAttachmentDescription{
			.flags = 0,
			.format = m_colorFormat,
			.samples = VK_SAMPLE_COUNT_1_BIT,
			.loadOp = loadOp,
			.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
			.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
			.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
			.initialLayout = colorInitialLayout,
			.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
		});

		subPass.addColorAttachment(0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

		uint32_t nextAttachment = 1;

		/* Attachment 1: Normals buffer (MRT). */
		if ( m_normalsFormat != VK_FORMAT_UNDEFINED )
		{
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = m_normalsFormat,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = loadOp,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = colorInitialLayout,
				.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			});

			subPass.addColorAttachment(nextAttachment, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			++nextAttachment;
		}

		/* Attachment N: Material properties buffer (MRT). */
		if ( m_materialPropertiesFormat != VK_FORMAT_UNDEFINED )
		{
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = m_materialPropertiesFormat,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = loadOp,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = colorInitialLayout,
				.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			});

			subPass.addColorAttachment(nextAttachment, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			++nextAttachment;
		}

		/* Attachment N: Albedo buffer (MRT). */
		if ( m_albedoFormat != VK_FORMAT_UNDEFINED )
		{
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = m_albedoFormat,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = loadOp,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = colorInitialLayout,
				.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			});

			subPass.addColorAttachment(nextAttachment, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			++nextAttachment;
		}

		/* Attachment N: Velocity buffer (MRT, motion vectors). */
		if ( m_velocityFormat != VK_FORMAT_UNDEFINED )
		{
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = m_velocityFormat,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = loadOp,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = colorInitialLayout,
				.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			});

			subPass.addColorAttachment(nextAttachment, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			++nextAttachment;
		}

		/* Attachment N: Reactive mask (MRT). Cleared to 0: every pixel trusts its history until an emissive
		 * overlay (a beam) says otherwise. */
		if ( m_reactiveFormat != VK_FORMAT_UNDEFINED )
		{
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = m_reactiveFormat,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = loadOp,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = colorInitialLayout,
				.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			});

			subPass.addColorAttachment(nextAttachment, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			++nextAttachment;
		}

		/* Attachment N: The light of the blended sprites (MRT). Cleared to 0: no sprite. */
		if ( m_spriteLightFormat != VK_FORMAT_UNDEFINED )
		{
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = m_spriteLightFormat,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = loadOp,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = colorInitialLayout,
				.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			});

			subPass.addColorAttachment(nextAttachment, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			++nextAttachment;
		}

		/* Attachment N: Depth buffer. */
		if ( m_depthFormat != VK_FORMAT_UNDEFINED )
		{
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = m_depthFormat,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = loadOp,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = depthInitialLayout,
				.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
			});

			subPass.setDepthStencilAttachment(nextAttachment, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
		}

		renderPass->addSubPass(subPass);

		if ( !renderPass->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create the render pass for '" << this->id() << "' !";
			return nullptr;
		}

		return renderPass;
	}

	std::shared_ptr< Vulkan::RenderPass >
	SceneRenderTarget::createPostProcessRenderPass (Renderer & renderer) const noexcept
	{
		auto renderPass = std::make_shared< Vulkan::RenderPass >(renderer.device(), 0);
		renderPass->setIdentifier(ClassId, this->id(), "PostProcessRenderPass");

		Vulkan::RenderSubPass subPass{VK_PIPELINE_BIND_POINT_GRAPHICS, 0};

		/* Attachment 0: Color buffer with LOAD_OP_LOAD to preserve scene content.
		 * Used for TranslucentGB rendering after the grab pass blit. */
		renderPass->addAttachmentDescription(VkAttachmentDescription{
			.flags = 0,
			.format = m_colorFormat,
			.samples = VK_SAMPLE_COUNT_1_BIT,
			.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
			.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
			.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
			.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
			.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
			.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
		});

		subPass.addColorAttachment(0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

		uint32_t nextAttachment = 1;

		/* Attachment 1: Normals buffer with LOAD_OP_LOAD to preserve normals. */
		if ( m_normalsFormat != VK_FORMAT_UNDEFINED )
		{
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = m_normalsFormat,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
				.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			});

			subPass.addColorAttachment(nextAttachment, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			++nextAttachment;
		}

		/* Attachment N: Material properties buffer with LOAD_OP_LOAD to preserve properties. */
		if ( m_materialPropertiesFormat != VK_FORMAT_UNDEFINED )
		{
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = m_materialPropertiesFormat,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
				.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			});

			subPass.addColorAttachment(nextAttachment, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			++nextAttachment;
		}

		/* Attachment N: Albedo buffer with LOAD_OP_LOAD to preserve the albedo. */
		if ( m_albedoFormat != VK_FORMAT_UNDEFINED )
		{
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = m_albedoFormat,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
				.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			});

			subPass.addColorAttachment(nextAttachment, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			++nextAttachment;
		}

		/* Attachment N: Velocity buffer with LOAD_OP_LOAD to preserve the motion vectors. */
		if ( m_velocityFormat != VK_FORMAT_UNDEFINED )
		{
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = m_velocityFormat,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
				.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			});

			subPass.addColorAttachment(nextAttachment, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			++nextAttachment;
		}

		/* Attachment N: Reactive mask with LOAD_OP_LOAD to preserve what the opaque pass wrote. */
		if ( m_reactiveFormat != VK_FORMAT_UNDEFINED )
		{
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = m_reactiveFormat,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
				.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			});

			subPass.addColorAttachment(nextAttachment, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			++nextAttachment;
		}

		/* Attachment N: The light of the blended sprites: a glass drawn over them takes it out. */
		if ( m_spriteLightFormat != VK_FORMAT_UNDEFINED )
		{
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = m_spriteLightFormat,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
				.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			});

			subPass.addColorAttachment(nextAttachment, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			++nextAttachment;
		}

		/* Attachment N: Depth buffer with LOAD_OP_LOAD for depth testing. */
		if ( m_depthFormat != VK_FORMAT_UNDEFINED )
		{
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = m_depthFormat,
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
				.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
			});

			subPass.setDepthStencilAttachment(nextAttachment, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
		}

		renderPass->addSubPass(subPass);

		/* Subpass dependencies for synchronization with external
		 * transfer operations (grab pass blit before, post-processor blit after). */
		renderPass->addSubPassDependency(VkSubpassDependency{
			.srcSubpass = VK_SUBPASS_EXTERNAL,
			.dstSubpass = 0,
			.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
			.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
			.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
			.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
			.dependencyFlags = 0
		});

		renderPass->addSubPassDependency(VkSubpassDependency{
			.srcSubpass = 0,
			.dstSubpass = VK_SUBPASS_EXTERNAL,
			.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
			.dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
			.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
			.dependencyFlags = 0
		});

		if ( !renderPass->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create the post-process render pass for '" << this->id() << "' !";
			return nullptr;
		}

		return renderPass;
	}

	bool
	SceneRenderTarget::createPostProcessFramebuffer (const std::shared_ptr< Vulkan::RenderPass > & renderPass) noexcept
	{
		m_postProcessFramebuffer = std::make_shared< Vulkan::Framebuffer >(renderPass, this->extent());
		m_postProcessFramebuffer->setIdentifier(ClassId, this->id(), "PostProcessFramebuffer");

		m_postProcessFramebuffer->addAttachment(m_colorImageView->handle());

		if ( m_normalsImageView != nullptr )
		{
			m_postProcessFramebuffer->addAttachment(m_normalsImageView->handle());
		}

		if ( m_materialPropertiesImageView != nullptr )
		{
			m_postProcessFramebuffer->addAttachment(m_materialPropertiesImageView->handle());
		}

		if ( m_albedoImageView != nullptr )
		{
			m_postProcessFramebuffer->addAttachment(m_albedoImageView->handle());
		}

		if ( m_velocityImageView != nullptr )
		{
			m_postProcessFramebuffer->addAttachment(m_velocityImageView->handle());
		}

		if ( m_reactiveImageView != nullptr )
		{
			m_postProcessFramebuffer->addAttachment(m_reactiveImageView->handle());
		}

		if ( m_spriteLightImageView != nullptr )
		{
			m_postProcessFramebuffer->addAttachment(m_spriteLightImageView->handle());
		}

		if ( m_depthImageView != nullptr )
		{
			m_postProcessFramebuffer->addAttachment(m_depthImageView->handle());
		}

		if ( !m_postProcessFramebuffer->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create the post-process framebuffer for '" << this->id() << "' !";
			return false;
		}

		return true;
	}

	bool
	SceneRenderTarget::createResumeFramebuffer (const std::shared_ptr< Vulkan::RenderPass > & renderPass) noexcept
	{
		/* Same attachments, same order as the CLEAR framebuffer (buildScenePass()). */
		m_resumeFramebuffer = std::make_shared< Vulkan::Framebuffer >(renderPass, this->extent());
		m_resumeFramebuffer->setIdentifier(ClassId, this->id(), "ResumeFramebuffer");

		for ( const auto & imageView : {m_colorImageView, m_normalsImageView, m_materialPropertiesImageView, m_albedoImageView, m_velocityImageView, m_reactiveImageView, m_spriteLightImageView, m_depthImageView} )
		{
			if ( imageView != nullptr )
			{
				m_resumeFramebuffer->addAttachment(imageView->handle());
			}
		}

		if ( !m_resumeFramebuffer->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create the resume framebuffer for '" << this->id() << "' !";

			return false;
		}

		return true;
	}

	bool
	SceneRenderTarget::onCreate (Renderer & renderer) noexcept
	{
		if ( !this->createImages(renderer) )
		{
			return false;
		}

		const auto renderPass = this->createRenderPass(renderer);

		if ( renderPass == nullptr )
		{
			return false;
		}

		if ( !this->createFramebuffer(renderPass) )
		{
			return false;
		}

		const auto postProcessRP = this->createPostProcessRenderPass(renderer);

		if ( postProcessRP == nullptr )
		{
			return false;
		}

		if ( !this->createPostProcessFramebuffer(postProcessRP) )
		{
			return false;
		}

		/* The resume variant of the scene pass: the translucent half after the deferred light resolve. */
		const auto resumeRP = this->buildScenePass(renderer, true);

		if ( resumeRP == nullptr || !this->createResumeFramebuffer(resumeRP) )
		{
			return false;
		}

		m_isReadyForRendering = true;

		return true;
	}

	void
	SceneRenderTarget::onDestroy () noexcept
	{
		m_isReadyForRendering = false;

		m_resumeFramebuffer.reset();
		m_postProcessFramebuffer.reset();
		m_framebuffer.reset();
		m_depthImageView.reset();
		m_depthStencilImage.reset();
		m_spriteLightImageView.reset();
		m_spriteLightImage.reset();
		m_reactiveImageView.reset();
		m_reactiveImage.reset();
		m_velocityImageView.reset();
		m_velocityImage.reset();
		m_albedoImageView.reset();
		m_albedoImage.reset();
		m_materialPropertiesImageView.reset();
		m_materialPropertiesImage.reset();
		m_normalsImageView.reset();
		m_normalsImage.reset();
		m_colorImageView.reset();
		m_colorImage.reset();
	}

	bool
	SceneRenderTarget::createImages (const Renderer & renderer) noexcept
	{
		const auto & device = renderer.device();

		/* Color image: sampleable + color attachment + transfer source (for blit to grab pass). */
		m_colorImage = std::make_shared< Vulkan::Image >(
			device,
			VK_IMAGE_TYPE_2D,
			m_colorFormat,
			this->extent(),
			/* TRANSFER_DST (Aug 2026): the pre-translucency half of a cut frame blits the
			 * indirect-diffuse composite BACK INTO this image before the material grab pass reads
			 * it (PostProcessor::recordWriteBack). A blit destination must declare the flag, or the
			 * barrier to TRANSFER_DST_OPTIMAL is rejected and the blit runs against a stale tracked
			 * layout — four VUIDs a frame pointing at the blit, not at this line. Colour ONLY. */
			VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
		);
		m_colorImage->setIdentifier(ClassId, this->id(), "ColorImage");
		m_colorImage->setMemoryFamily(Vulkan::MemoryFamily::FrameTarget, ClassId);

		if ( !m_colorImage->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create the color image for '" << this->id() << "' !";
			return false;
		}

		m_colorImageView = std::make_shared< Vulkan::ImageView >(
			m_colorImage,
			VK_IMAGE_VIEW_TYPE_2D,
			VkImageSubresourceRange{
				.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
				.baseMipLevel = 0,
				.levelCount = 1,
				.baseArrayLayer = 0,
				.layerCount = 1
			}
		);
		m_colorImageView->setIdentifier(ClassId, this->id(), "ColorImageView");

		if ( !m_colorImageView->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create the color image view for '" << this->id() << "' !";
			return false;
		}

		/* Normals image: color attachment + transfer source + sampleable (for SSR/SSAO). */
		if ( m_normalsFormat != VK_FORMAT_UNDEFINED )
		{
			m_normalsImage = std::make_shared< Vulkan::Image >(
				device,
				VK_IMAGE_TYPE_2D,
				m_normalsFormat,
				this->extent(),
				VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
			);
			m_normalsImage->setIdentifier(ClassId, this->id(), "NormalsImage");
			m_normalsImage->setMemoryFamily(Vulkan::MemoryFamily::FrameTarget, ClassId);

			if ( !m_normalsImage->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the normals image for '" << this->id() << "' !";
				return false;
			}

			m_normalsImageView = std::make_shared< Vulkan::ImageView >(
				m_normalsImage,
				VK_IMAGE_VIEW_TYPE_2D,
				VkImageSubresourceRange{
					.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
					.baseMipLevel = 0,
					.levelCount = 1,
					.baseArrayLayer = 0,
					.layerCount = 1
				}
			);
			m_normalsImageView->setIdentifier(ClassId, this->id(), "NormalsImageView");

			if ( !m_normalsImageView->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the normals image view for '" << this->id() << "' !";
				return false;
			}
		}

		/* Material properties image: color attachment + transfer source + sampleable (for post-process effects). */
		if ( m_materialPropertiesFormat != VK_FORMAT_UNDEFINED )
		{
			m_materialPropertiesImage = std::make_shared< Vulkan::Image >(
				device,
				VK_IMAGE_TYPE_2D,
				m_materialPropertiesFormat,
				this->extent(),
				VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
			);
			m_materialPropertiesImage->setIdentifier(ClassId, this->id(), "MaterialPropertiesImage");
			m_materialPropertiesImage->setMemoryFamily(Vulkan::MemoryFamily::FrameTarget, ClassId);

			if ( !m_materialPropertiesImage->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the material properties image for '" << this->id() << "' !";
				return false;
			}

			m_materialPropertiesImageView = std::make_shared< Vulkan::ImageView >(
				m_materialPropertiesImage,
				VK_IMAGE_VIEW_TYPE_2D,
				VkImageSubresourceRange{
					.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
					.baseMipLevel = 0,
					.levelCount = 1,
					.baseArrayLayer = 0,
					.layerCount = 1
				}
			);
			m_materialPropertiesImageView->setIdentifier(ClassId, this->id(), "MaterialPropertiesImageView");

			if ( !m_materialPropertiesImageView->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the material properties image view for '" << this->id() << "' !";
				return false;
			}
		}

		/* Albedo image: color attachment + transfer source + sampleable (for indirect-light modulation). */
		if ( m_albedoFormat != VK_FORMAT_UNDEFINED )
		{
			m_albedoImage = std::make_shared< Vulkan::Image >(
				device,
				VK_IMAGE_TYPE_2D,
				m_albedoFormat,
				this->extent(),
				VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
			);
			m_albedoImage->setIdentifier(ClassId, this->id(), "AlbedoImage");
			m_albedoImage->setMemoryFamily(Vulkan::MemoryFamily::FrameTarget, ClassId);

			if ( !m_albedoImage->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the albedo image for '" << this->id() << "' !";
				return false;
			}

			m_albedoImageView = std::make_shared< Vulkan::ImageView >(
				m_albedoImage,
				VK_IMAGE_VIEW_TYPE_2D,
				VkImageSubresourceRange{
					.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
					.baseMipLevel = 0,
					.levelCount = 1,
					.baseArrayLayer = 0,
					.layerCount = 1
				}
			);
			m_albedoImageView->setIdentifier(ClassId, this->id(), "AlbedoImageView");

			if ( !m_albedoImageView->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the albedo image view for '" << this->id() << "' !";
				return false;
			}
		}

		/* Velocity image: color attachment + transfer source + sampleable (motion vectors for temporal effects, copied to the grab pass). */
		if ( m_velocityFormat != VK_FORMAT_UNDEFINED )
		{
			m_velocityImage = std::make_shared< Vulkan::Image >(
				device,
				VK_IMAGE_TYPE_2D,
				m_velocityFormat,
				this->extent(),
				VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
			);
			m_velocityImage->setIdentifier(ClassId, this->id(), "VelocityImage");
			m_velocityImage->setMemoryFamily(Vulkan::MemoryFamily::FrameTarget, ClassId);

			if ( !m_velocityImage->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the velocity image for '" << this->id() << "' !";
				return false;
			}

			m_velocityImageView = std::make_shared< Vulkan::ImageView >(
				m_velocityImage,
				VK_IMAGE_VIEW_TYPE_2D,
				VkImageSubresourceRange{
					.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
					.baseMipLevel = 0,
					.levelCount = 1,
					.baseArrayLayer = 0,
					.layerCount = 1
				}
			);
			m_velocityImageView->setIdentifier(ClassId, this->id(), "VelocityImageView");

			if ( !m_velocityImageView->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the velocity image view for '" << this->id() << "' !";
				return false;
			}
		}

		/* Reactive mask image: color attachment + transfer source + sampleable (copied to the grab pass, where the
		 * temporal resolve reads it — the velocity's path). */
		if ( m_reactiveFormat != VK_FORMAT_UNDEFINED )
		{
			m_reactiveImage = std::make_shared< Vulkan::Image >(
				device,
				VK_IMAGE_TYPE_2D,
				m_reactiveFormat,
				this->extent(),
				VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
			);
			m_reactiveImage->setIdentifier(ClassId, this->id(), "ReactiveImage");
			m_reactiveImage->setMemoryFamily(Vulkan::MemoryFamily::FrameTarget, ClassId);

			if ( !m_reactiveImage->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the reactive mask image for '" << this->id() << "' !";
				return false;
			}

			m_reactiveImageView = std::make_shared< Vulkan::ImageView >(
				m_reactiveImage,
				VK_IMAGE_VIEW_TYPE_2D,
				VkImageSubresourceRange{
					.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
					.baseMipLevel = 0,
					.levelCount = 1,
					.baseArrayLayer = 0,
					.layerCount = 1
				}
			);
			m_reactiveImageView->setIdentifier(ClassId, this->id(), "ReactiveImageView");

			if ( !m_reactiveImageView->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the reactive mask image view for '" << this->id() << "' !";
				return false;
			}
		}

		/* The light of the blended sprites: color attachment, sampled where it stands (recordSpriteLightAccess()). */
		if ( m_spriteLightFormat != VK_FORMAT_UNDEFINED )
		{
			m_spriteLightImage = std::make_shared< Vulkan::Image >(
				device,
				VK_IMAGE_TYPE_2D,
				m_spriteLightFormat,
				this->extent(),
				VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
			);
			m_spriteLightImage->setIdentifier(ClassId, this->id(), "SpriteLightImage");
			m_spriteLightImage->setMemoryFamily(Vulkan::MemoryFamily::FrameTarget, ClassId);

			if ( !m_spriteLightImage->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the image of the light of the sprites for '" << this->id() << "' !";

				return false;
			}

			/* The layout the descriptors of the passes which read it are written with: recordSpriteLightAccess() puts it in this one before they do. */
			m_spriteLightImage->setCurrentImageLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

			m_spriteLightImageView = std::make_shared< Vulkan::ImageView >(
				m_spriteLightImage,
				VK_IMAGE_VIEW_TYPE_2D,
				VkImageSubresourceRange{
					.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
					.baseMipLevel = 0,
					.levelCount = 1,
					.baseArrayLayer = 0,
					.layerCount = 1
				}
			);
			m_spriteLightImageView->setIdentifier(ClassId, this->id(), "SpriteLightImageView");

			if ( !m_spriteLightImageView->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the image view of the light of the sprites for '" << this->id() << "' !";

				return false;
			}
		}

		/* Depth image: depth attachment + transfer source (for depth blit to grab pass) + sampled (the deferred light
		 * resolve reconstructs positions from it between the two halves of the scene pass). */
		if ( m_depthFormat != VK_FORMAT_UNDEFINED )
		{
			m_depthStencilImage = std::make_shared< Vulkan::Image >(
				device,
				VK_IMAGE_TYPE_2D,
				m_depthFormat,
				this->extent(),
				VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
			);
			m_depthStencilImage->setIdentifier(ClassId, this->id(), "DepthImage");
			m_depthStencilImage->setMemoryFamily(Vulkan::MemoryFamily::FrameTarget, ClassId);

			if ( !m_depthStencilImage->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the depth image for '" << this->id() << "' !";
				return false;
			}

			m_depthImageView = std::make_shared< Vulkan::ImageView >(
				m_depthStencilImage,
				VK_IMAGE_VIEW_TYPE_2D,
				VkImageSubresourceRange{
					.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
					.baseMipLevel = 0,
					.levelCount = 1,
					.baseArrayLayer = 0,
					.layerCount = 1
				}
			);
			m_depthImageView->setIdentifier(ClassId, this->id(), "DepthImageView");

			if ( !m_depthImageView->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the depth image view for '" << this->id() << "' !";
				return false;
			}
		}

		return true;
	}

	void
	SceneRenderTarget::recordSpriteLightAccess (const Vulkan::CommandBuffer & commandBuffer, bool readable) const noexcept
	{
		if ( m_spriteLightImage == nullptr )
		{
			return;
		}

		if ( readable )
		{
			commandBuffer.pipelineBarrier(Vulkan::Sync::ImageMemoryBarrier{*m_spriteLightImage, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
		}
		else
		{
			/* The next frame clears it: never before the last reading of this one. */
			commandBuffer.pipelineBarrier(Vulkan::Sync::ImageMemoryBarrier{*m_spriteLightImage, VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
		}
	}

	bool
	SceneRenderTarget::createFramebuffer (const std::shared_ptr< Vulkan::RenderPass > & renderPass) noexcept
	{
		m_framebuffer = std::make_shared< Vulkan::Framebuffer >(renderPass, this->extent());
		m_framebuffer->setIdentifier(ClassId, this->id(), "Framebuffer");

		m_framebuffer->addAttachment(m_colorImageView->handle());

		if ( m_normalsImageView != nullptr )
		{
			m_framebuffer->addAttachment(m_normalsImageView->handle());
		}

		if ( m_materialPropertiesImageView != nullptr )
		{
			m_framebuffer->addAttachment(m_materialPropertiesImageView->handle());
		}

		if ( m_albedoImageView != nullptr )
		{
			m_framebuffer->addAttachment(m_albedoImageView->handle());
		}

		if ( m_velocityImageView != nullptr )
		{
			m_framebuffer->addAttachment(m_velocityImageView->handle());
		}

		if ( m_reactiveImageView != nullptr )
		{
			m_framebuffer->addAttachment(m_reactiveImageView->handle());
		}

		if ( m_spriteLightImageView != nullptr )
		{
			m_framebuffer->addAttachment(m_spriteLightImageView->handle());
		}

		if ( m_depthImageView != nullptr )
		{
			m_framebuffer->addAttachment(m_depthImageView->handle());
		}

		if ( !m_framebuffer->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create the framebuffer for '" << this->id() << "' !";
			return false;
		}

		return true;
	}
}
