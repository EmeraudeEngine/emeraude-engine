/*
 * src/Graphics/RenderTarget/Abstract.cpp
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

#include <algorithm>
#include <cmath>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/Types.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"
#include "Tracer.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/ImageView.hpp"
#include "Vulkan/Instance.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/Sync/Semaphore.hpp"

namespace EmEn::Graphics::RenderTarget
{
	using namespace Base;
	using namespace Vulkan;

	constexpr auto TracerTag{"RenderTarget"};

	namespace
	{
		/**
		 * @brief Returns the memory family of a render target's attachments, from what the target renders.
		 * @param type The render target type.
		 * @return MemoryFamily
		 */
		[[nodiscard]]
		MemoryFamily
		memoryFamilyOf (RenderTargetType type) noexcept
		{
			switch ( type )
			{
				case RenderTargetType::ShadowMap :
				case RenderTargetType::ShadowCubemap :
					return MemoryFamily::ShadowMap;

				case RenderTargetType::View :
				case RenderTargetType::SelectionDepth :
					return MemoryFamily::FrameTarget;

				case RenderTargetType::Texture :
				case RenderTargetType::Cubemap :
					return MemoryFamily::RenderTarget;
			}

			return MemoryFamily::Unclassified;
		}
	}

	bool
	Abstract::excludeFromRendering (const std::shared_ptr< const RenderableInstance::Abstract > & renderableInstance) noexcept
	{
		if ( renderableInstance == nullptr )
		{
			TraceError{TracerTag} << "The render target '" << this->id() << "' cannot exclude a null renderable instance !";

			return false;
		}

		if ( m_hasBeenRendered.load() )
		{
			TraceError{TracerTag} << "The render target '" << this->id() << "' has already rendered: an exclusion is refused (the render thread reads the list without a lock).";

			return false;
		}

		std::erase_if(m_renderingExclusions, [] (const auto & exclusion) {
			return exclusion.instance.expired();
		});

		m_renderingExclusions.emplace_back(RenderingExclusion{.instance = renderableInstance, .address = renderableInstance.get()});

		return true;
	}

	uint32_t
	Abstract::frameRegionCount (Renderer & renderer) const noexcept
	{
		return renderer.framesInFlight();
	}

	bool
	Abstract::createRenderTarget (Renderer & renderer) noexcept
	{
		if ( m_enableSyncPrimitive )
		{
			m_semaphore = std::make_shared< Sync::Semaphore >(renderer.device());
			m_semaphore->setIdentifier(TracerTag, this->id(), "Semaphore");

			if ( !m_semaphore->createOnHardware() )
			{
				Tracer::error(TracerTag, "Unable to create the render target semaphore!");

				m_semaphore.reset();

				return false;
			}
		}

		if ( !this->onCreate(renderer) )
		{
			Tracer::error(TracerTag, "Unable to create a complete render target! Destroying it...");

			this->destroyRenderTarget();

			return false;
		}

		/* NOTE: The view-matrices GPU resource (UBO + descriptor set) is owned by the
		 * render target, NOT by the input camera. It is created here, with the render
		 * target, and destroyed in destroyRenderTarget(). It MUST NOT be tied to the
		 * AVConsole device connection lifecycle (onInputDeviceConnected/Disconnected):
		 * disconnecting a camera while the render thread is still drawing would free this
		 * descriptor set under the renderer and crash on the next bind. Camera connection
		 * only updates the matrices DATA (see updateDeviceFromCoordinates()).
		 * ownViewMatrices() (not viewMatrices()) keeps the lifecycle on the OWNED resource
		 * even when the render-time accessor delegates to a shared source. */
		/* ⚠️ Asked of the TARGET, and only now: onCreate() above is what builds the swap-chain
		 * images, so imageCount() is meaningless before it, and framesInFlight() is zero for every
		 * target created before createRenderingSystem(). See frameRegionCount().
		 * Getting this wrong is not subtle but it IS silent — "Frame region overflow: asked for
		 * region #1 but only 1 exist", the update refused, the UBO left stale for the whole run. */
		const auto regionCount = std::max(1U, this->frameRegionCount(renderer));

		if ( !this->ownViewMatrices().create(renderer, this->id(), regionCount) )
		{
			Tracer::error(TracerTag, "Unable to create the render target view matrices! Destroying it...");

			this->destroyRenderTarget();

			return false;
		}

		m_renderOutOfDate = true;

		return true;
	}

	void
	Abstract::onInputDeviceConnected (EngineContext & /*engineContext*/, Scenes::AVConsole::AbstractVirtualDevice & /*inputDevice*/) noexcept
	{
		this->viewMatrices().breakFrameHistory();
	}

	bool
	Abstract::destroyRenderTarget () noexcept
	{
		/* NOTE: Symmetric with createRenderTarget(): the view-matrices resource lives and
		 * dies with the render target, independently of camera connect/disconnect.
		 * ownViewMatrices() is MANDATORY here: SceneRenderTarget delegates viewMatrices()
		 * to the swap-chain's camera UBO; destroying the delegated resource freed the
		 * swap-chain's descriptor set/UBO while in use (crash on post-processor toggle). */
		this->ownViewMatrices().destroy();

		this->onDestroy();

		m_semaphore.reset();

		return true;
	}

	void
	Abstract::setViewport (const CommandBuffer & commandBuffer) const noexcept
	{
		/* NOTE: Set dynamic viewport. */
		{
			VkViewport viewport{};
			viewport.x = 0.0F;
			viewport.y = 0.0F;
			viewport.width = static_cast< float >(m_extent.width);
			viewport.height = static_cast< float >(m_extent.height);
			viewport.minDepth = 0.0F;
			viewport.maxDepth = 1.0F;

			vkCmdSetViewport(commandBuffer.handle(), 0, 1, &viewport);
		}

		/* NOTE: Set dynamic scissor. */
		{
			VkRect2D scissor{};
			scissor.offset = {.x = 0, .y = 0};
			scissor.extent = {.width = m_extent.width, .height = m_extent.height};

			vkCmdSetScissor(commandBuffer.handle(), 0, 1, &scissor);
		}
	}

	bool
	Abstract::createColorBuffer (const std::shared_ptr< Device > & device, std::shared_ptr< Image > & image, std::shared_ptr< ImageView > & imageView, const std::string & identifier) const noexcept
	{
		const auto instanceID = identifier + "ColorBuffer";

		image = std::make_shared< Vulkan::Image >(
			device,
			VK_IMAGE_TYPE_2D,
			Instance::findDepthStencilFormat(device, this->precisions()),
			this->extent(),
			VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT
		);
		image->setIdentifier(TracerTag, instanceID, "Image");
		image->setMemoryFamily(memoryFamilyOf(this->renderType()), TracerTag);

		if ( !image->createOnHardware() )
		{
			TraceError{TracerTag} << "Unable to create image '" << instanceID << "' !";

			return false;
		}

		const auto & imageCreateInfo = image->createInfo();

		imageView = std::make_shared< ImageView >(
			image,
			VK_IMAGE_VIEW_TYPE_2D,
			VkImageSubresourceRange{
				.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
				.baseMipLevel = 0,
				.levelCount = imageCreateInfo.mipLevels,
				.baseArrayLayer = 0,
				.layerCount = imageCreateInfo.arrayLayers
			}
		);
		imageView->setIdentifier(TracerTag, instanceID, "ImageView");

		if ( !imageView->createOnHardware() )
		{
			TraceFatal{TracerTag} << "Unable to create image view '" << instanceID << "' !";

			return false;
		}

		return true;
	}

	bool
	Abstract::createDepthBuffer (const std::shared_ptr< Device > & device, std::shared_ptr< Image > & image, std::shared_ptr< ImageView > & imageView, const std::string & identifier) const noexcept
	{
		const auto instanceID = identifier + "DepthBuffer";

		image = std::make_shared< Vulkan::Image >(
			device,
			VK_IMAGE_TYPE_2D,
			Instance::findDepthStencilFormat(device, this->precisions()),
			this->extent(),
			VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT
		);
		image->setIdentifier(TracerTag, instanceID, "Image");
		image->setMemoryFamily(memoryFamilyOf(this->renderType()), TracerTag);

		if ( !image->createOnHardware() )
		{
			TraceError{TracerTag} << "Unable to create image '" << instanceID << "' !";

			return false;
		}

		const auto & imageCreateInfo = image->createInfo();

		imageView = std::make_shared< ImageView >(
			image,
			VK_IMAGE_VIEW_TYPE_2D,
			VkImageSubresourceRange{
				.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
				.baseMipLevel = 0,
				.levelCount = imageCreateInfo.mipLevels,
				.baseArrayLayer = 0,
				.layerCount = imageCreateInfo.arrayLayers
			}
		);
		imageView->setIdentifier(TracerTag, instanceID, "ImageView");

		if ( !imageView->createOnHardware() )
		{
			TraceFatal{TracerTag} << "Unable to create image view '" << instanceID << "' !";

			return false;
		}

		return true;
	}

	bool
	Abstract::createDepthStencilBuffer (const std::shared_ptr< Device > & device, std::shared_ptr< Image > & image, std::shared_ptr< ImageView > & depthImageView, std::shared_ptr< ImageView > & stencilImageView, const std::string & identifier) noexcept
	{
		if ( !this->createDepthBuffer(device, image, depthImageView, identifier) )
		{
			return false;
		}

		const auto instanceID = identifier + "StencilBuffer";

		const auto & imageCreateInfo = image->createInfo();

		stencilImageView = std::make_shared< ImageView >(
			image,
			VK_IMAGE_VIEW_TYPE_2D,
			VkImageSubresourceRange{
				.aspectMask = VK_IMAGE_ASPECT_STENCIL_BIT,
				.baseMipLevel = 0,
				.levelCount = imageCreateInfo.mipLevels,
				.baseArrayLayer = 0,
				.layerCount = imageCreateInfo.arrayLayers
			}
		);
		stencilImageView->setIdentifier(TracerTag, instanceID, "ImageView");

		if ( !stencilImageView->createOnHardware() )
		{
			TraceFatal{TracerTag} << "Unable to create image view '" << instanceID << "' !";

			return false;
		}

		return true;
	}

	std::shared_ptr< DescriptorSetLayout >
	Abstract::getDescriptorSetLayout (LayoutManager & layoutManager) noexcept
	{
		/* NOTE: Create a unique identifier for the descriptor set layout. */
		const std::string UUID{"RenderTargets"};

		auto descriptorSetLayout = layoutManager.getDescriptorSetLayout(UUID);

		if ( descriptorSetLayout == nullptr )
		{
			descriptorSetLayout = layoutManager.prepareNewDescriptorSetLayout(UUID);
			descriptorSetLayout->setIdentifier(TracerTag, UUID, "DescriptorSetLayout");
			descriptorSetLayout->declareUniformBuffer(0, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | layoutManager.device()->meshShadingStages());

			if ( !layoutManager.createDescriptorSetLayout(descriptorSetLayout) )
			{
				return nullptr;
			}
		}

		return descriptorSetLayout;
	}

	Geometry::LODView
	Abstract::lodView (uint32_t readStateIndex) const noexcept
	{
		const auto & matrices = this->viewMatrices();
		const auto & projection = matrices.projectionMatrix(readStateIndex);

		Geometry::LODView view;
		view.position = matrices.position(readStateIndex);
		view.perceptualQualityFactor = matrices.perceptualQualityFactor();

		/* A perspective divides by the distance (its fourth row reads −z), an orthographic projection does not. */
		const auto vertical = std::abs(projection[Math::M4x4Col1Row1]);
		const auto horizontal = std::abs(projection[Math::M4x4Col0Row0]);

		if ( projection[Math::M4x4Col2Row3] != 0.0F && vertical > 0.0F && horizontal > 0.0F )
		{
			view.pixelsAtOneMetre = static_cast< float >(m_extent.height) * 0.5F * vertical;
			view.horizontalSlope = 1.0F / horizontal;
		}

		return view;
	}
}
