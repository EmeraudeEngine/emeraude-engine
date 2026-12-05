/*
 * src/Vulkan/SwapChain.cpp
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

#include "SwapChain.hpp"

/* Project configuration. */
#include "emeraude_config.hpp"
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <span>
#include <sstream>
#if !IS_MACOS
#include <format>
#include <ranges>
#endif

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "FaultInjection.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/Types.hpp"
#include "PixelFactory/Types.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "Tracer.hpp"
#include "Vulkan/AbstractDeviceDependentObject.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/Framebuffer.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/ImageView.hpp"
#include "Vulkan/Instance.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/Queue.hpp"
#include "Vulkan/RenderSubPass.hpp"
#include "Vulkan/Surface.hpp"
#include "Vulkan/Sync/Semaphore.hpp"
#include "Vulkan/Utility.hpp"
#include "Window.hpp"

namespace EmEn::Vulkan
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Base::PixelFactory;
	using namespace Graphics;

	SwapChain::SwapChain (Renderer & renderer, Settings & settings, bool showInformation) noexcept
		: AbstractDeviceDependentObject{renderer.device()},
		Abstract{
			ClassId,
			{renderer.device(), settings},
			{},
			settings.getOrSetDefault< float >(GraphicsViewDistanceKey, DefaultGraphicsViewDistance),
			RenderTargetType::View,
			Scenes::AVConsole::ConnexionType::Input,
			false,
			false
		},
		m_renderer{renderer},
		m_showInformation{showInformation},
		m_tripleBufferingEnabled{settings.getOrSetDefault< bool >(VideoEnableTripleBufferingKey, DefaultVideoEnableTripleBuffering)},
		m_VSyncEnabled{settings.getOrSetDefault< bool >(VideoEnableVSyncKey, DefaultVideoEnableVSync)},
		m_sRGBEnabled{settings.getOrSetDefault< bool >(VideoEnableSRGBKey, DefaultEnableSRGB)},
		m_headless{renderer.window().isWindowLessMode()}
	{
		if ( !m_headless )
		{
			m_renderer.window().surface()->update(renderer.device());
		}
	}

	bool
	SwapChain::createBaseSwapChain (const Window & window, VkSwapchainKHR oldSwapChain) noexcept
	{
		/* Headless: no surface to query. The create info is kept filled all the same — it is what the image,
		 * render pass and framebuffer code reads (format, extent, image count, usage). */
		if ( m_headless )
		{
			/* NOTE: The size published by the main thread (the render thread never queries GLFW). */
			const auto framebufferSize = window.publishedFramebufferSize();

			m_createInfo = {};
			m_createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
			m_createInfo.minImageCount = m_tripleBufferingEnabled ? 3 : 2;
			m_createInfo.imageFormat = m_sRGBEnabled ? VK_FORMAT_B8G8R8A8_SRGB : VK_FORMAT_B8G8R8A8_UNORM;
			m_createInfo.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
			m_createInfo.imageExtent = {.width = std::max(framebufferSize[0], 1U), .height = std::max(framebufferSize[1], 1U)};
			m_createInfo.imageArrayLayers = 1;
			m_createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
			m_createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;

			this->setExtent(m_createInfo.imageExtent.width, m_createInfo.imageExtent.height);

			if ( m_showInformation )
			{
				TraceInfo{ClassId} << "Headless swap-chain (window-less run): " << m_createInfo.minImageCount << " engine-owned images of " << m_createInfo.imageExtent.width << 'x' << m_createInfo.imageExtent.height << '.';
			}

			return true;
		}

		const auto * surface = window.surface();
		const auto surfaceFormat = this->chooseSurfaceFormat();

		if ( !surfaceFormat )
		{
			return false;
		}

		const auto & capabilities = surface->capabilities();

		m_createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
		m_createInfo.pNext = nullptr;
		m_createInfo.flags = 0;
		m_createInfo.surface = surface->handle();
		m_createInfo.minImageCount = this->selectImageCount(capabilities);
		m_createInfo.imageFormat = surfaceFormat->format;
		m_createInfo.imageColorSpace = surfaceFormat->colorSpace;
		m_createInfo.imageExtent = this->chooseSwapExtent(capabilities);
		m_createInfo.imageArrayLayers = 1;
		m_createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT; /* USAGE_TRANSFER_SRC enable the screenshot capabilities. FIXME: check for performances. */
		m_createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE; /* NOTE: Graphics and presentation (99.9%) are from the same family. */
		m_createInfo.queueFamilyIndexCount = 0;
		m_createInfo.pQueueFamilyIndices = nullptr;
		m_createInfo.preTransform = capabilities.currentTransform; /* NOTE: No transformation. Check "supportedTransforms" in "capabilities" */
		m_createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
		m_createInfo.presentMode = this->choosePresentMode();
		m_createInfo.clipped = VK_TRUE;
		m_createInfo.oldSwapchain = oldSwapChain;

		VkSwapchainKHR newHandle{VK_NULL_HANDLE};

		const VkResult result = vkCreateSwapchainKHR(this->device()->handle(), &m_createInfo, nullptr, &newHandle);

		/* NOTE: Destroy the previous swap chain if exists. It is retired by the call even when the creation fails
		 * (Vulkan spec, vkCreateSwapchainKHR), so it goes either way. m_handle may hold that very handle (recreate()
		 * passes it): it takes the new handle, or VK_NULL_HANDLE on a failure, never the destroyed one — a failed
		 * creation used to leave it dangling, and every later recreation passed it as oldSwapchain and destroyed it
		 * again (VUID-VkSwapchainCreateInfoKHR-oldSwapchain-parameter, VUID-vkDestroySwapchainKHR-swapchain-parameter). */
		if ( m_createInfo.oldSwapchain != VK_NULL_HANDLE )
		{
			vkDestroySwapchainKHR(this->device()->handle(), m_createInfo.oldSwapchain, nullptr);

			m_createInfo.oldSwapchain = VK_NULL_HANDLE;
		}

		m_handle = newHandle;

		if ( result != VK_SUCCESS )
		{
			/* NOTE: Every failure of this class is an Error: a recreation is retried, and the renderer traces the Fatal
			 * when it gives up or when the first creation fails (a crash reporter classifies a run by its first Fatal). */
			TraceError{ClassId} << "Unable to create the swap-chain : " << vkResultToCString(result) << " !";

			return false;
		}

		this->setExtent(m_createInfo.imageExtent.width, m_createInfo.imageExtent.height);

		return true;
	}

	void
	SwapChain::destroyBaseSwapChain () noexcept
	{
		if ( m_handle != VK_NULL_HANDLE )
		{
			vkDestroySwapchainKHR(this->device()->handle(), m_handle, nullptr);

			m_handle = VK_NULL_HANDLE;
		}
	}

	bool
	SwapChain::onCreate (Renderer & renderer) noexcept
	{
		auto & window = renderer.window();

		if ( !this->hasDevice() || (!m_headless && window.surface() == nullptr) )
		{
			Tracer::error(ClassId, "No device or window surface to create the swap-chain !");

			return false;
		}

		TraceDebug{ClassId} << "Application swap-chain creation." "\n" << this->precisions() << '\n';

		m_status = SwapChainStatus::UnderConstruction;

		if ( !this->createBaseSwapChain(window) )
		{
			Tracer::error(ClassId, "Unable to create the base of the swap-chain !");

			m_status = SwapChainStatus::Failure;

			return false;
		}

		if ( !this->prepareFrameData() )
		{
			Tracer::error(ClassId, "Unable to prepare data to complete the swap-chain !");

			m_status = SwapChainStatus::Failure;

			return false;
		}

		if ( !this->createFramebuffer() )
		{
			Tracer::error(ClassId, "Unable to complete the framebuffer !");

			m_status = SwapChainStatus::Failure;

			return false;
		}

		this->setCreated();

		this->publishReady();

		return true;
	}

	void
	SwapChain::onDestroy () noexcept
	{
		if ( !this->hasDevice() )
		{
			TraceError{ClassId} << "No device to destroy the swap-chain " << m_handle << " (" << this->identifier() << ") !";

			return;
		}

		m_status = SwapChainStatus::Uninitialized;

		this->destroyFramebuffer();

		this->destroyBaseSwapChain();

		this->setDestroyed();
	}

	bool
	SwapChain::recreate () noexcept
	{
		/* The old framebuffer must be throw away. */
		this->resetFramebuffer();

		/* Prepare a new swap-chain. */
		m_status = SwapChainStatus::UnderConstruction;

		/* The base swap-chain needs to re-analyze the system surface. */
		if ( !this->createBaseSwapChain(m_renderer.window(), m_handle) )
		{
			Tracer::error(ClassId, "Unable to recreate the base of the swap-chain !");

			return false;
		}

		/* Now we are fine to rebuild the new framebuffer. */
		if ( !this->createFramebuffer() )
		{
			Tracer::error(ClassId, "Unable to complete the framebuffer !");

			return false;
		}

		/* This will rework the view-related matrices. */
		this->updateViewProperties();

		this->publishReady();

		return true;
	}

	bool
	SwapChain::fullRecreate () noexcept
	{
		/* NOTE: The full recreation exists for the SURFACE; a headless swap-chain has none. */
		if ( m_headless )
		{
			return this->recreate();
		}

		/* Destroy the old framebuffer. */
		this->resetFramebuffer();

		m_status = SwapChainStatus::UnderConstruction;

		/* Destroy the current swap-chain completely. */
		if ( m_handle != VK_NULL_HANDLE )
		{
			vkDestroySwapchainKHR(this->device()->handle(), m_handle, nullptr);

			m_handle = VK_NULL_HANDLE;
		}

		/* Get the window reference. */
		auto & window = m_renderer.window();

		/* Destroy and recreate the Vulkan surface using native Win32 API. */
		if ( !window.recreateSurface() )
		{
			Tracer::error(ClassId, "Unable to recreate the Vulkan surface !");

			return false;
		}

		/* Update surface capabilities with the new surface. */
		if ( !window.surface()->update(this->device()) )
		{
			Tracer::error(ClassId, "Unable to update the new surface properties !");

			return false;
		}

		/* Create a brand new swap-chain (no oldSwapchain). */
		if ( !this->createBaseSwapChain(window, VK_NULL_HANDLE) )
		{
			Tracer::error(ClassId, "Unable to create the new swap-chain !");

			return false;
		}

		/* Rebuild the framebuffer. */
		if ( !this->createFramebuffer() )
		{
			Tracer::error(ClassId, "Unable to complete the framebuffer !");

			return false;
		}

		/* Update view-related matrices. */
		this->updateViewProperties();

		this->publishReady();

		return true;
	}

	void
	SwapChain::resetFramebuffer () noexcept
	{
		m_status = SwapChainStatus::Uninitialized;

		for ( const auto & frame : m_frames )
		{
			/* Clear the offscreen-composite framebuffer. */
			if ( frame.offscreenCompositeFramebuffer != nullptr )
			{
				frame.offscreenCompositeFramebuffer->destroyFromHardware();
			}

			/* Clear the post-process framebuffer. */
			if ( frame.postProcessFramebuffer != nullptr )
			{
				frame.postProcessFramebuffer->destroyFromHardware();
			}

			/* Clear the framebuffer. */
			if ( frame.framebuffer != nullptr )
			{
				frame.framebuffer->destroyFromHardware();
			}

			/* Clear the MSAA specific resources. */
			if ( this->isMultisamplingEnabled() )
			{
				/* Clear MSAA color buffer. */
				if ( frame.MSAAColorImageView != nullptr )
				{
					frame.MSAAColorImageView->destroyFromHardware();
				}

				if ( frame.MSAAColorImage != nullptr )
				{
					frame.MSAAColorImage->destroyFromHardware();
				}

				/* Clear MSAA depth+stencil buffer. */
				if ( frame.MSAADepthImageView != nullptr )
				{
					frame.MSAADepthImageView->destroyFromHardware();
				}

				if ( frame.MSAAStencilImageView != nullptr )
				{
					frame.MSAAStencilImageView->destroyFromHardware();
				}

				if ( frame.MSAADepthStencilImage != nullptr )
				{
					frame.MSAADepthStencilImage->destroyFromHardware();
				}
			}

			/* Clear the color buffer. */
			if ( frame.colorImageView != nullptr )
			{
				frame.colorImageView->destroyFromHardware();
			}

			if ( frame.colorImage != nullptr )
			{
				frame.colorImage->destroyFromHardware();
			}

			/* Clear the depth+stencil buffer. */
			if ( frame.stencilImageView != nullptr )
			{
				frame.stencilImageView->destroyFromHardware();
			}

			if ( frame.depthImageView != nullptr )
			{
				frame.depthImageView->destroyFromHardware();
			}

			if ( frame.depthStencilImage != nullptr )
			{
				frame.depthStencilImage->destroyFromHardware();
			}
		}
	}

	void
	SwapChain::destroyFramebuffer () noexcept
	{
		m_frames.clear();
	}

	uint32_t
	SwapChain::selectImageCount (const VkSurfaceCapabilitiesKHR & capabilities) noexcept
	{
		/* NOTE: Only one image is possible. */
		if ( capabilities.minImageCount == 1 && capabilities.minImageCount == capabilities.maxImageCount )
		{
			Tracer::error(ClassId, "The swap-chain can only use 1 image. Disabling double buffering and V-Sync !");

			m_tripleBufferingEnabled = false;
			m_VSyncEnabled = false;

			return 1;
		}

		/* NOTE: It looks like the system enforces the triple-buffering. */
		if ( capabilities.minImageCount == 3 )
		{
			m_tripleBufferingEnabled = true;
		}

		if ( m_tripleBufferingEnabled && ( capabilities.maxImageCount == 0 || capabilities.maxImageCount >= 3 ) )
		{
			return 3;
		}

		return capabilities.minImageCount;
	}

	void
	SwapChain::publishReady () noexcept
	{
		auto expected = SwapChainStatus::UnderConstruction;

		if ( !m_status.compare_exchange_strong(expected, SwapChainStatus::Ready) )
		{
			TraceInfo{ClassId} << "The window was resized during the swap-chain (re)creation: it stays degraded and is recreated on the next frame.";
		}
	}

	void
	SwapChain::degradeIfExtentIsStale () noexcept
	{
		if ( m_headless || m_status != SwapChainStatus::Ready )
		{
			return;
		}

		const auto framebufferSize = m_renderer.window().publishedFramebufferSize();

		if ( framebufferSize[0] == 0 || framebufferSize[1] == 0 )
		{
			return;
		}

		const auto * surface = m_renderer.window().surface();

		if ( surface == nullptr )
		{
			return;
		}

		const auto extent = this->chooseSwapExtent(surface->capabilities());

		if ( extent.width == m_createInfo.imageExtent.width && extent.height == m_createInfo.imageExtent.height )
		{
			return;
		}

		auto ready = SwapChainStatus::Ready;

		if ( m_status.compare_exchange_strong(ready, SwapChainStatus::Degraded) )
		{
			TraceInfo{ClassId} << "The swap-chain extent " << m_createInfo.imageExtent.width << 'x' << m_createInfo.imageExtent.height << " no longer matches the window framebuffer (" << extent.width << 'x' << extent.height << "): recreated on the next frame.";
		}
	}

	VkExtent2D
	SwapChain::chooseSwapExtent (const VkSurfaceCapabilitiesKHR & capabilities) const noexcept
	{
		/* NOTE: The size published by the main thread (the render thread never queries GLFW). */
		const auto framebufferSize = m_renderer.window().publishedFramebufferSize();

		/*TraceDebug{ClassId} <<
			"Vulkan minimum extent detected : " << capabilities.minImageExtent.width << 'X' << capabilities.minImageExtent.height << "\n"
			"Vulkan maximum extent detected : " << capabilities.maxImageExtent.width << 'X' << capabilities.maxImageExtent.height << "\n"
			"Vulkan current extent detected : " << capabilities.currentExtent.width << 'X' << capabilities.currentExtent.height << "\n"
			"GLFW framebuffer : " << framebufferSize[0] << 'X' << framebufferSize[1];*/

		return {
			std::clamp(framebufferSize[0], capabilities.minImageExtent.width, capabilities.maxImageExtent.width),
			std::clamp(framebufferSize[1], capabilities.minImageExtent.height, capabilities.maxImageExtent.height)
		};
	}

	std::optional< VkSurfaceFormatKHR >
	SwapChain::chooseSurfaceFormat () const noexcept
	{
		const auto & formats = m_renderer.window().surface()->formats();

		/* NOTE: An empty list is a surface the device could not query (VK_ERROR_SURFACE_LOST_KHR — e.g. a GPU that
		 * cannot present to this compositor's surface): there is no format to fall back to. */
		if ( formats.empty() )
		{
			Tracer::error(ClassId, "The surface reports no format (lost or not presentable by this device) ! Unable to create the swap-chain.");

			return std::nullopt;
		}

		/* NOTE: Two modes are available, the same image on screen:
		 * - UNORM (m_sRGBEnabled = false, the default): values are stored as they are written. Every writer composes
		 *   display codes (the tone curve's output, the overlay's pixels, the gizmos' colours).
		 * - SRGB (m_sRGBEnabled = true): the GPU encodes linear→sRGB on write. Every writer then decodes its display
		 *   codes by the inverse sRGB curve first (Graphics::Renderer::swapChainEncodesSRGB()); only the blending of a
		 *   translucent overlay edge happens on linear values.
		 * The fallback below may pick either kind: the writers read the format the swap chain was CREATED with. */
		const VkFormat targetFormat = m_sRGBEnabled ? VK_FORMAT_B8G8R8A8_SRGB : VK_FORMAT_B8G8R8A8_UNORM;
		const char * formatName = m_sRGBEnabled ? "SRGB" : "UNORM";

		const auto formatIt = std::ranges::find_if(formats, [targetFormat] (auto item) {
			return item.format == targetFormat && item.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
		});

		if ( formatIt == formats.cend() )
		{
			const auto & fallback = formats.front();

			TraceWarning{ClassId} <<
				"The " << formatName << " surface format (VK_FORMAT_B8G8R8A8_" << formatName << ") is not available! "
				"Falling back to format " << fallback.format << " with color space " << fallback.colorSpace << ". "
				"This may cause incorrect color rendering.";

			return fallback;
		}

		if ( m_showInformation )
		{
			TraceInfo{ClassId} << "The swap-chain will use " << formatName << " surface format (VK_FORMAT_B8G8R8A8_" << formatName << ").";
		}

		return *formatIt;
	}

	bool
	SwapChain::prepareFrameData () noexcept
	{
		if ( m_headless )
		{
			m_imageCount = m_createInfo.minImageCount;
		}
		else
		{
			/* NOTE: Will set the image count for the swap-chain. */
			if ( const auto result = vkGetSwapchainImagesKHR(this->device()->handle(), m_handle, &m_imageCount, nullptr); result != VK_SUCCESS )
			{
				TraceError{ClassId} << "Unable to get image count from the swap-chain : " << vkResultToCString(result) << " !";

				return false;
			}

			if ( m_showInformation )
			{
				TraceInfo{ClassId} << "The swap-chain will use " << m_imageCount << " images.";
			}
		}

		/* Fault injection: the driver's answer replaced (test builds only). */
		if constexpr ( FaultInjectionEnabled )
		{
			if ( const auto forcedCount = FaultInjection::swapChainImageCountInjected(); forcedCount > 0 )
			{
				TraceWarning{ClassId} << "FAULT INJECTION: the driver's " << m_imageCount << " swap-chain images are reported as " << forcedCount << '.';

				m_imageCount = forcedCount;
			}
		}

		/* NOTE: The driver may create MORE images than requested (the Vulkan specification allows it): beyond the
		 * frame capacity the creation is refused, never an overflow (owner decision 2026-11-11). */
		if ( m_imageCount == 0 || m_imageCount > m_frames.capacity() )
		{
			TraceError{ClassId} << "The driver created a swap-chain of " << m_imageCount << " images; the engine handles 1 to " << m_frames.capacity() << " : the swap-chain is refused !";

			return false;
		}

		m_frames.resize(m_imageCount);

		return true;
	}

	std::vector< VkImage >
	SwapChain::retrieveSwapChainImages () noexcept
	{
		/* Headless: no image to retrieve; createColorBuffer() creates each one (a null handle asks for it). */
		if ( m_headless )
		{
			return std::vector< VkImage >(m_imageCount, VK_NULL_HANDLE);
		}

		std::vector< VkImage > imageHandles{m_imageCount, VK_NULL_HANDLE};

		/* NOTE: Not enumerate(): the count is the swap-chain's own (createImageArray() sizes every frame by it), so a
		 * VK_INCOMPLETE here would mean images are missing — a failure for this caller, unlike a device list.
		 * A LOCAL count: the frames were sized by prepareFrameData(); a different answer here (only an injected count
		 * can cause it, --inject-swap-chain-image-count on a real surface: the driver writes its own) is refused, never a
		 * frame array out of step with the image count (macOS-PA, 2026-11-12). */
		auto imageCount = m_imageCount;

		if ( const auto result = vkGetSwapchainImagesKHR(this->device()->handle(), m_handle, &imageCount, imageHandles.data()); result != VK_SUCCESS )
		{
			TraceError{ClassId} << "Unable to get images from the swap-chain : " << vkResultToCString(result) << " !";

			return {};
		}

		if ( imageCount != m_imageCount )
		{
			TraceError{ClassId} << "The swap-chain gave " << imageCount << " images where " << m_imageCount << " were counted : the swap-chain is refused !";

			return {};
		}

		return imageHandles;
	}

	bool
	SwapChain::createImageArray () noexcept
	{
		const auto swapChainImages = this->retrieveSwapChainImages();

		if ( swapChainImages.empty() )
		{
			return false;
		}

		const bool requestDepthStencilBuffer = this->precisions().depthBits() > 0 || this->precisions().stencilBits() > 0;

		/* Create image and image views to create the render pass. */
		for ( size_t imageIndex = 0; imageIndex < m_imageCount; ++imageIndex )
		{
			auto & frame = m_frames[imageIndex];

#if IS_MACOS
			const auto identifier = (std::stringstream{} << "Frame" << imageIndex).str();
#else
			const auto identifier = std::format("Frame{}", imageIndex);
#endif

			/* Create the frame N color buffer (swap-chain image, used as resolve target when MSAA is enabled). */
			if ( !this->createColorBuffer(swapChainImages[imageIndex], frame.colorImage, frame.colorImageView, identifier) )
			{
				TraceError{ClassId} << "Unable to create the color buffer #" << imageIndex << " !";

				return false;
			}

			/* Create MSAA color buffer if multisampling is enabled. */
			if ( this->isMultisamplingEnabled() )
			{
				const auto msaaIdentifier = identifier + "MSAAColorBuffer";

				/* Create MSAA color image. */
				frame.MSAAColorImage = std::make_shared< Image >(
					this->device(),
					VK_IMAGE_TYPE_2D,
					m_createInfo.imageFormat,
					VkExtent3D{this->extent().width, this->extent().height, 1},
					VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT,
					0,
					1,
					1,
					Device::getSampleCountFlag(this->precisions().samples())
				);
				frame.MSAAColorImage->setIdentifier(ClassId, msaaIdentifier, "Image");
				frame.MSAAColorImage->setMemoryFamily(MemoryFamily::FrameTarget, ClassId);

				if ( !frame.MSAAColorImage->createOnHardware() )
				{
					TraceError{ClassId} << "Unable to create MSAA color image #" << imageIndex << " !";

					return false;
				}

				/* Create MSAA color image view. */
				const auto & imageCreateInfo = frame.MSAAColorImage->createInfo();

				frame.MSAAColorImageView = std::make_shared< ImageView >(
					frame.MSAAColorImage,
					VK_IMAGE_VIEW_TYPE_2D,
					VkImageSubresourceRange{
						.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
						.baseMipLevel = 0,
						.levelCount = imageCreateInfo.mipLevels,
						.baseArrayLayer = 0,
						.layerCount = imageCreateInfo.arrayLayers
					}
				);
				frame.MSAAColorImageView->setIdentifier(ClassId, msaaIdentifier, "ImageView");

				if ( !frame.MSAAColorImageView->createOnHardware() )
				{
					TraceError{ClassId} << "Unable to create MSAA color image view #" << imageIndex << " !";

					return false;
				}
			}

			if ( !requestDepthStencilBuffer )
			{
				continue;
			}

			/* Create the frame N depth/stencil buffer (used as resolve target when MSAA is enabled). */
			if ( !this->createDepthStencilBuffer(this->device(), frame.depthStencilImage, frame.depthImageView, frame.stencilImageView, identifier) )
			{
				TraceError{ClassId} << "Unable to create the depth buffer #" << imageIndex << " !";

				return false;
			}

			/* Create MSAA depth/stencil buffer if multisampling is enabled. */
			if ( this->isMultisamplingEnabled() )
			{
				const auto msaaIdentifier = identifier + "MSAADepthStencilBuffer";

				/* Create MSAA depth/stencil image. */
				frame.MSAADepthStencilImage = std::make_shared< Image >(
					this->device(),
					VK_IMAGE_TYPE_2D,
					Instance::findDepthStencilFormat(this->device(), this->precisions()),
					VkExtent3D{this->extent().width, this->extent().height, 1},
					VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT,
					0,
					1,
					1,
					Device::getSampleCountFlag(this->precisions().samples())
				);
				frame.MSAADepthStencilImage->setIdentifier(ClassId, msaaIdentifier, "Image");
				frame.MSAADepthStencilImage->setMemoryFamily(MemoryFamily::FrameTarget, ClassId);

				if ( !frame.MSAADepthStencilImage->createOnHardware() )
				{
					TraceError{ClassId} << "Unable to create MSAA depth/stencil image #" << imageIndex << " !";

					return false;
				}

				/* Create MSAA depth image view. */
				const auto & imageCreateInfo = frame.MSAADepthStencilImage->createInfo();

				if ( this->precisions().depthBits() > 0 )
				{
					frame.MSAADepthImageView = std::make_shared< ImageView >(
						frame.MSAADepthStencilImage,
						VK_IMAGE_VIEW_TYPE_2D,
						VkImageSubresourceRange{
							.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
							.baseMipLevel = 0,
							.levelCount = imageCreateInfo.mipLevels,
							.baseArrayLayer = 0,
							.layerCount = imageCreateInfo.arrayLayers
						}
					);
					frame.MSAADepthImageView->setIdentifier(ClassId, msaaIdentifier + "Depth", "ImageView");

					if ( !frame.MSAADepthImageView->createOnHardware() )
					{
						TraceError{ClassId} << "Unable to create MSAA depth image view #" << imageIndex << " !";

						return false;
					}
				}

				/* Create MSAA stencil image view if requested. */
				if ( this->precisions().stencilBits() > 0 )
				{
					frame.MSAAStencilImageView = std::make_shared< ImageView >(
						frame.MSAADepthStencilImage,
						VK_IMAGE_VIEW_TYPE_2D,
						VkImageSubresourceRange{
							.aspectMask = VK_IMAGE_ASPECT_STENCIL_BIT,
							.baseMipLevel = 0,
							.levelCount = imageCreateInfo.mipLevels,
							.baseArrayLayer = 0,
							.layerCount = imageCreateInfo.arrayLayers
						}
					);
					frame.MSAAStencilImageView->setIdentifier(ClassId, msaaIdentifier + "Stencil", "ImageView");

					if ( !frame.MSAAStencilImageView->createOnHardware() )
					{
						TraceError{ClassId} << "Unable to create MSAA stencil image view #" << imageIndex << " !";

						return false;
					}
				}
			}
		}

		return true;
	}

	bool
	SwapChain::createFramebufferArray (const std::shared_ptr< RenderPass > & renderPass) noexcept
	{
		/* Create the frame buffer for each set of images using the same render pass. */
		for ( size_t imageIndex = 0; imageIndex < m_imageCount; ++imageIndex )
		{
			auto & frame = m_frames[imageIndex];

			/* Prepare the framebuffer for attachments. */
			frame.framebuffer = std::make_unique< Framebuffer >(renderPass, this->extent());
#if IS_MACOS
			frame.framebuffer->setIdentifier(ClassId, (std::stringstream{} << "Frame" << imageIndex).str(), "Framebuffer");
#else
			frame.framebuffer->setIdentifier(ClassId, std::format("Frame{}", imageIndex), "Framebuffer");
#endif

			if ( this->isMultisamplingEnabled() )
			{
				/* MSAA mode: 4 attachments in order. */

				/* Attachment 0: MSAA Color buffer. */
				frame.framebuffer->addAttachment(frame.MSAAColorImageView->handle());

				/* Attachment 1: MSAA Depth/Stencil buffer. */
				frame.framebuffer->addAttachment(frame.MSAADepthImageView->handle());

				/* Attachment 2: Color Resolve buffer (swap-chain image). */
				frame.framebuffer->addAttachment(frame.colorImageView->handle());

				/* Attachment 3: Depth/Stencil Resolve buffer. */
				frame.framebuffer->addAttachment(frame.depthImageView->handle());
			}
			else
			{
				/* Standard mode: 2 attachments. */

				/* Attachment 0: Color buffer (swap-chain image). */
				frame.framebuffer->addAttachment(frame.colorImageView->handle());

				/* Attachment 1: Depth/Stencil buffer. */
				frame.framebuffer->addAttachment(frame.depthImageView->handle());
			}

			if ( !frame.framebuffer->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create a framebuffer #" << imageIndex << " !";

				return false;
			}
		}

		return true;
	}

	std::shared_ptr< RenderPass >
	SwapChain::createRenderPass (Renderer & renderer) const noexcept
	{
		/* Create a new RenderPass for this swap chain. */
		auto renderPass = std::make_shared< RenderPass >(renderer.device(), 0);
		renderPass->setIdentifier(ClassId, "SwapChain", "RenderPass");

		/* Prepare a subpass for the render pass. */
		RenderSubPass subPass{VK_PIPELINE_BIND_POINT_GRAPHICS, 0};

		if ( this->isMultisamplingEnabled() )
		{
			/* MSAA rendering: render to MSAA attachments, then resolve to swap-chain images. */

			/* Attachment 0: MSAA Color buffer (multisampled). */
			{
				const auto & msaaColorBufferCreateInfo = m_frames.front().MSAAColorImage->createInfo();

				renderPass->addAttachmentDescription(VkAttachmentDescription{
					.flags = 0,
					.format = msaaColorBufferCreateInfo.format,
					.samples = msaaColorBufferCreateInfo.samples,
					.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
					.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, /* MSAA buffer is transient, resolved to single-sample. */
					.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
					.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
					.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
					.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
				});

				subPass.addColorAttachment(0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			}

			/* Attachment 1: MSAA Depth/Stencil buffer (multisampled). */
			{
				const auto & msaaDepthStencilBufferCreateInfo = m_frames.front().MSAADepthStencilImage->createInfo();

				renderPass->addAttachmentDescription(VkAttachmentDescription{
					.flags = 0,
					.format = msaaDepthStencilBufferCreateInfo.format,
					.samples = msaaDepthStencilBufferCreateInfo.samples,
					.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
					.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, /* MSAA buffer is transient, not needed after resolve. */
					.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
					.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
					.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
					.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
				});

				subPass.setDepthStencilAttachment(1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
			}

			/* Attachment 2: Color Resolve buffer (swap-chain image, single sample). */
			{
				const auto & colorBufferCreateInfo = m_frames.front().colorImage->createInfo();

				renderPass->addAttachmentDescription(VkAttachmentDescription{
					.flags = 0,
					.format = colorBufferCreateInfo.format,
					.samples = colorBufferCreateInfo.samples,
					.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, /* We don't care about the previous content. */
					.storeOp = VK_ATTACHMENT_STORE_OP_STORE, /* Store the resolved result. */
					.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
					.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
					.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
					.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL /* Post-process pass or grab pass follows. */
				});

				subPass.addResolveAttachment(2, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			}

			/* Attachment 3: Depth/Stencil Resolve buffer (single sample).
			 * MSAA depth resolve writes the resolved depth here so the post-process
			 * render pass can load valid depth values for TranslucentGB depth testing. */
			{
				const auto & depthStencilBufferCreateInfo = m_frames.front().depthStencilImage->createInfo();

				renderPass->addAttachmentDescription(VkAttachmentDescription{
					.flags = 0,
					.format = depthStencilBufferCreateInfo.format,
					.samples = depthStencilBufferCreateInfo.samples,
					.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
					.storeOp = VK_ATTACHMENT_STORE_OP_STORE, /* Store the resolved depth for the post-process pass. */
					.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
					.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
					.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
					.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
				});

				/* Resolve MSAA depth to single-sample depth buffer (Vulkan 1.2+ depth resolve).
				 * SAMPLE_ZERO picks one sample — sufficient for depth testing in the post-process pass. */
				subPass.setDepthStencilResolveAttachment(3, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_RESOLVE_MODE_SAMPLE_ZERO_BIT);
			}
		}
		else
		{
			/* Standard rendering without MSAA. */

			/* Attachment 0: Color buffer (swap-chain image). */
			{
				const auto & colorBufferCreateInfo = m_frames.front().colorImage->createInfo();

				renderPass->addAttachmentDescription(VkAttachmentDescription{
					.flags = 0,
					.format = colorBufferCreateInfo.format,
					.samples = colorBufferCreateInfo.samples,
					.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
					.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
					.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
					.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
					.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
					.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL /* Post-process pass or grab pass follows. */
				});

				subPass.addColorAttachment(0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			}

			/* Attachment 1: Depth/Stencil buffer. */
			{
				const auto & depthStencilBufferCreateInfo = m_frames.front().depthStencilImage->createInfo();

				renderPass->addAttachmentDescription(VkAttachmentDescription{
					.flags = 0,
					.format = depthStencilBufferCreateInfo.format,
					.samples = depthStencilBufferCreateInfo.samples,
					.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
					.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
					.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
					.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
					.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
					.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
				});

				subPass.setDepthStencilAttachment(1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
			}
		}

		renderPass->addSubPass(subPass);

		/* NOTE: This pass performs the layout transition of the acquired swap-chain image (its colour
		 * attachment declares initialLayout = UNDEFINED), and the submit waits on the
		 * vkAcquireNextImageKHR semaphore at COLOR_ATTACHMENT_OUTPUT (see Renderer::renderFrame).
		 *
		 * Without an EXPLICIT external dependency, the implicit one uses TOP_OF_PIPE as its source
		 * stage, which creates NO execution dependency with that wait: the layout transition is then
		 * free to run before the image is actually available for writing. The Synchronization
		 * Validation layer reports it as
		 * `SYNC-HAZARD-WRITE-AFTER-READ: vkCmdBeginRenderPass writes to resource, which was previously
		 * accessed by vkAcquireNextImageKHR`, and the visible result is frame-to-frame corruption —
		 * garbage that also poisons the metered luminance driving the auto-exposure.
		 *
		 * An execution dependency is sufficient (hence srcAccessMask = 0): what must be guaranteed is
		 * the ORDER between the semaphore wait and the transition, not a cache flush. The stages of
		 * both attachments are covered, because both are transitioned by this pass. */
		renderPass->addSubPassDependency(VkSubpassDependency{
			.srcSubpass = VK_SUBPASS_EXTERNAL,
			.dstSubpass = 0,
			.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
			.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
			.srcAccessMask = 0,
			.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
			.dependencyFlags = 0
		});

		if ( !renderPass->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create a render pass !");

			return nullptr;
		}

		return renderPass;
	}

	std::shared_ptr< RenderPass >
	SwapChain::createPostProcessRenderPass (Renderer & renderer) const noexcept
	{
		/* NOTE: This render pass must be compatible with the main render pass so that
		 * pipelines created for the main pass can also be used here. Compatibility
		 * requires the same number of attachments with the same formats and sample counts. */
		auto renderPass = std::make_shared< RenderPass >(renderer.device(), 0);
		renderPass->setIdentifier(ClassId, "SwapChainPostProcess", "RenderPass");

		RenderSubPass subPass{VK_PIPELINE_BIND_POINT_GRAPHICS, 0};

		/* NOTE: The post-process pass always uses single-sample attachments (2 attachments: color + depth).
		 * In MSAA mode, the scene has already been resolved to single-sample in pass 1.
		 * The overlay is rendered directly in single-sample (no benefit from MSAA for 2D/HUD). */

		/* Attachment 0: Color buffer (swap-chain image, single-sample). */
		{
			const auto & colorBufferCreateInfo = m_frames.front().colorImage->createInfo();

			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = colorBufferCreateInfo.format,
				.samples = colorBufferCreateInfo.samples,
				.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD, /* Load the resolved scene content. */
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE, /* Store for presentation. */
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
				.finalLayout = this->finalColorLayout()
			});

			subPass.addColorAttachment(0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		}

		/* Attachment 1: Depth/Stencil buffer (single-sample).
		 * In MSAA mode, the main render pass resolves depth via VkSubpassDescriptionDepthStencilResolve
		 * so the single-sample depth buffer contains valid values. LOAD preserves them for depth testing. */
		{
			const auto & depthStencilBufferCreateInfo = m_frames.front().depthStencilImage->createInfo();

			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = depthStencilBufferCreateInfo.format,
				.samples = depthStencilBufferCreateInfo.samples,
				.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE, /* Must be STORE: the post-processor may end/restart this render pass. */
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
				.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
			});

			subPass.setDepthStencilAttachment(1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
		}

		renderPass->addSubPass(subPass);

		/* Explicit subpass dependencies for synchronization with external
		 * transfer operations (post-processor blit between end/restart). */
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
			Tracer::error(ClassId, "Unable to create the post-process render pass !");

			return nullptr;
		}

		return renderPass;
	}

	std::shared_ptr< RenderPass >
	SwapChain::createOffscreenCompositeRenderPass (Renderer & renderer) const noexcept
	{
		/* NOTE: This render pass must stay COMPATIBLE with the post-process render pass
		 * (same attachment count, formats and sample counts) so the pipelines created for
		 * that pass (post-process quad, gizmos, overlay) run here unchanged — load/store
		 * ops and layouts are excluded from the Vulkan compatibility rules. */
		auto renderPass = std::make_shared< RenderPass >(renderer.device(), 0);
		renderPass->setIdentifier(ClassId, "SwapChainOffscreenComposite", "RenderPass");

		RenderSubPass subPass{VK_PIPELINE_BIND_POINT_GRAPHICS, 0};

		/* Attachment 0: Color buffer (swap-chain image, single-sample).
		 * The scene was rendered offscreen (internal target): the acquired image content is
		 * irrelevant, so the pass starts from UNDEFINED and clears — no prior pass needed. */
		{
			const auto & colorBufferCreateInfo = m_frames.front().colorImage->createInfo();

			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = colorBufferCreateInfo.format,
				.samples = colorBufferCreateInfo.samples,
				.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE, /* Store for presentation. */
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
				.finalLayout = this->finalColorLayout()
			});

			subPass.addColorAttachment(0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		}

		/* Attachment 1: Depth/Stencil buffer (single-sample).
		 * Cleared for the gizmos/overlay depth testing; nothing reads it after the pass,
		 * so the content is discarded (DONT_CARE store). */
		{
			const auto & depthStencilBufferCreateInfo = m_frames.front().depthStencilImage->createInfo();

			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = depthStencilBufferCreateInfo.format,
				.samples = depthStencilBufferCreateInfo.samples,
				.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
				.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
				.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
			});

			subPass.setDepthStencilAttachment(1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
		}

		renderPass->addSubPass(subPass);

		/* IDENTICAL to the two post-process pass dependencies — render pass COMPATIBILITY
		 * requires it: the Vulkan rules only exempt load/store ops and image layouts, so the
		 * subpass dependencies must match for the shared pipelines to be legal here
		 * (validation: VUID-vkCmdDrawIndexed-renderPass-02684, "dependencyCount 1 != 2").
		 * They also cover this pass's own needs: the EXTERNAL -> 0 dependency source at
		 * COLOR_ATTACHMENT_OUTPUT chains with the vkAcquireNextImageKHR semaphore wait, so
		 * the UNDEFINED -> attachment transitions cannot run before the image is available
		 * (see createRenderPass() for the acquire-hazard rationale). */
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
			Tracer::error(ClassId, "Unable to create the offscreen-composite render pass !");

			return nullptr;
		}

		return renderPass;
	}

	bool
	SwapChain::createOffscreenCompositeFramebufferArray (const std::shared_ptr< RenderPass > & renderPass) noexcept
	{
		if ( renderPass == nullptr )
		{
			return false;
		}

		for ( size_t imageIndex = 0; imageIndex < m_imageCount; ++imageIndex )
		{
			auto & frame = m_frames[imageIndex];

			frame.offscreenCompositeFramebuffer = std::make_unique< Framebuffer >(renderPass, this->extent());
#if IS_MACOS
			frame.offscreenCompositeFramebuffer->setIdentifier(ClassId, (std::stringstream{} << "Frame" << imageIndex << "OffscreenComposite").str(), "Framebuffer");
#else
			frame.offscreenCompositeFramebuffer->setIdentifier(ClassId, std::format("Frame{}OffscreenComposite", imageIndex), "Framebuffer");
#endif

			/* Same single-sample attachments as the post-process framebuffer (compatibility). */

			/* Attachment 0: Color buffer (swap-chain image, single-sample). */
			frame.offscreenCompositeFramebuffer->addAttachment(frame.colorImageView->handle());

			/* Attachment 1: Depth/Stencil buffer (single-sample). */
			frame.offscreenCompositeFramebuffer->addAttachment(frame.depthImageView->handle());

			if ( !frame.offscreenCompositeFramebuffer->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create an offscreen-composite framebuffer #" << imageIndex << " !";

				return false;
			}
		}

		return true;
	}

	bool
	SwapChain::createPostProcessFramebufferArray (const std::shared_ptr< RenderPass > & renderPass) noexcept
	{
		for ( size_t imageIndex = 0; imageIndex < m_imageCount; ++imageIndex )
		{
			auto & frame = m_frames[imageIndex];

			frame.postProcessFramebuffer = std::make_unique< Framebuffer >(renderPass, this->extent());
#if IS_MACOS
			frame.postProcessFramebuffer->setIdentifier(ClassId, (std::stringstream{} << "Frame" << imageIndex << "PostProcess").str(), "Framebuffer");
#else
			frame.postProcessFramebuffer->setIdentifier(ClassId, std::format("Frame{}PostProcess", imageIndex), "Framebuffer");
#endif

			/* NOTE: Post-process pass always uses single-sample attachments (color + depth),
			 * regardless of MSAA mode. The overlay renders in single-sample. */

			/* Attachment 0: Color buffer (swap-chain image, single-sample). */
			frame.postProcessFramebuffer->addAttachment(frame.colorImageView->handle());

			/* Attachment 1: Depth/Stencil buffer (single-sample). */
			frame.postProcessFramebuffer->addAttachment(frame.depthImageView->handle());

			if ( !frame.postProcessFramebuffer->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create a post-process framebuffer #" << imageIndex << " !";

				return false;
			}
		}

		return true;
	}

	bool
	SwapChain::createFramebuffer () noexcept
	{
		if ( m_imageCount == 0 )
		{
			Tracer::error(ClassId, "No image count to create the swap-chain !");

			return false;
		}

		if ( !this->createImageArray() )
		{
			Tracer::error(ClassId, "Unable to create the swap-chain images !");

			return false;
		}

		/* Create the render pass base on the first set of images (this is the swap-chain, all images are technically the same) */
		if ( !this->createFramebufferArray(this->createRenderPass(m_renderer)) )
		{
			Tracer::error(ClassId, "Unable to create the swap-chain framebuffer !");

			return false;
		}

		/* Create the post-process render pass and framebuffer array. */
		if ( !this->createPostProcessFramebufferArray(this->createPostProcessRenderPass(m_renderer)) )
		{
			Tracer::error(ClassId, "Unable to create the post-process framebuffer !");

			return false;
		}

		/* Create the offscreen-composite render pass and framebuffer array. */
		if ( !this->createOffscreenCompositeFramebufferArray(this->createOffscreenCompositeRenderPass(m_renderer)) )
		{
			Tracer::error(ClassId, "Unable to create the offscreen-composite framebuffer !");

			return false;
		}

		return true;
	}

	bool
	SwapChain::createColorBuffer (const VkImage & swapChainImage, std::shared_ptr< Image > & image, std::shared_ptr< ImageView > & imageView, const std::string & identifier) const noexcept
	{
		const auto instanceId = identifier + "ColorBuffer";

		if ( m_headless )
		{
			/* NOTE: Headless, the engine owns the image: same format, extent and usage as a swap-chain image. */
			image = std::make_shared< Image >(
				this->device(),
				VK_IMAGE_TYPE_2D,
				m_createInfo.imageFormat,
				VkExtent3D{m_createInfo.imageExtent.width, m_createInfo.imageExtent.height, 1},
				m_createInfo.imageUsage
			);
			image->setIdentifier(ClassId, instanceId, "Image");
			image->setMemoryFamily(MemoryFamily::FrameTarget, ClassId);

			if ( !image->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the headless image '" << instanceId << "' !";

				return false;
			}
		}
		else
		{
			/* NOTE: Create an image from existing data from the swap-chain. */
			image = Image::createFromSwapChain(this->device(), swapChainImage, m_createInfo);
			image->setIdentifier(ClassId, instanceId, "Image");

			if ( swapChainImage != image->handle() )
			{
				TraceError{ClassId} << "Unable to create image '" << instanceId << "' !";

				return false;
			}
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
		imageView->setIdentifier(ClassId, instanceId, "ImageView");

		if ( !imageView->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create image view '" << instanceId << "' !";

			return false;
		}

		return true;
	}

	bool
	SwapChain::createDepthStencilBuffer (const std::shared_ptr< Device > & device, std::shared_ptr< Image > & image, std::shared_ptr< ImageView > & depthImageView, std::shared_ptr< ImageView > & stencilImageView, const std::string & identifier) noexcept
	{
		/* Create the depth/stencil buffer. */
		image = std::make_shared< Vulkan::Image >(
			device,
			VK_IMAGE_TYPE_2D,
			Instance::findDepthStencilFormat(device, this->precisions()),
			this->extent(),
			VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT
		);
		image->setIdentifier(ClassId, identifier + "DepthStencilBuffer", "Image");
		image->setMemoryFamily(MemoryFamily::FrameTarget, ClassId);

		if ( !image->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create image '" << identifier << "DepthStencilBuffer' !";

			return false;
		}

		const auto & imageCreateInfo = image->createInfo();

		if ( this->precisions().depthBits() > 0 )
		{
			depthImageView = std::make_shared< ImageView >(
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
			depthImageView->setIdentifier(ClassId, identifier + "DepthBuffer", "ImageView");

			if ( !depthImageView->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create image view '" << identifier << "DepthBuffer' !";

				return false;
			}
		}

		if ( this->precisions().stencilBits() > 0 )
		{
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
			stencilImageView->setIdentifier(ClassId, identifier + "StencilBuffer", "ImageView");

			if ( !stencilImageView->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create image view '" << identifier << "StencilBuffer' !";

				return false;
			}
		}

		return true;
	}

	VkFormat
	SwapChain::depthStencilFormat () const noexcept
	{
		if ( m_frames.empty() || m_frames.front().depthStencilImage == nullptr )
		{
			return VK_FORMAT_UNDEFINED;
		}

		return m_frames.front().depthStencilImage->createInfo().format;
	}

	std::optional< uint32_t >
	SwapChain::acquireNextImage (const Sync::Semaphore * imageAvailableSemaphore, uint64_t timeout) noexcept
	{
		if ( m_status != SwapChainStatus::Ready )
		{
			return std::nullopt;
		}

		/* Headless: the next image in turn. The renderer waits on the image-available semaphore as for a real
		 * acquisition, so it is signalled by an empty submit — the frame then runs unchanged. The in-flight
		 * fences already guarantee the image's previous frame is complete (image count >= frames in flight). */
		if ( m_headless )
		{
			m_acquiredImageIndex = (m_acquiredImageIndex + 1) % m_imageCount;

			const VkSemaphore semaphore = imageAvailableSemaphore->handle();

			if ( !m_renderer.graphicsQueue()->submit(SynchInfo{}.signals({&semaphore, 1})) )
			{
				TraceError{ClassId} << "Unable to signal the image-available semaphore of the headless image #" << m_acquiredImageIndex << " !";

				m_status = SwapChainStatus::Failure;

				return std::nullopt;
			}

			return m_acquiredImageIndex;
		}

		const auto result = vkAcquireNextImageKHR(
			this->device()->handle(),
			m_handle,
			timeout,
			imageAvailableSemaphore->handle(),
			VK_NULL_HANDLE,
			&m_acquiredImageIndex
		);

		switch ( result )
		{
			/* NOTE: These codes below are considered as a success. */
			case VK_SUCCESS :
				return m_acquiredImageIndex;

			case VK_NOT_READY :
				Tracer::warning(ClassId, "The swap-chain is not ready!");

				m_status = SwapChainStatus::Uninitialized;

				return std::nullopt;

			case VK_SUBOPTIMAL_KHR :
				Tracer::debug(ClassId, "vkAcquireNextImageKHR() detected the swap-chain is 'sub-optimal'! [SWAP-CHAIN-RECREATION-PLANNED]");

				m_status = SwapChainStatus::Degraded;

				return m_acquiredImageIndex;

			case VK_TIMEOUT :
				TraceWarning{ClassId} << "The acquisition of the next image was canceled by the " << timeout << " ns timeout!";

				return std::nullopt;

			/* NOTE: These codes below are considered as an error. */
			case VK_ERROR_OUT_OF_DATE_KHR :
				Tracer::debug(ClassId, "vkAcquireNextImageKHR() detected the swap-chain is 'out of date'! [SWAP-CHAIN-RECREATION-PLANNED]");

				m_status = SwapChainStatus::Degraded;

				return std::nullopt;

			case VK_ERROR_DEVICE_LOST :
			case VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT :
			case VK_ERROR_OUT_OF_DEVICE_MEMORY :
			case VK_ERROR_OUT_OF_HOST_MEMORY :
			case VK_ERROR_SURFACE_LOST_KHR :
			case VK_ERROR_UNKNOWN :
			case VK_ERROR_VALIDATION_FAILED_EXT :
			default:
				TraceError{ClassId} << "Error from the swap-chain : " << vkResultToCString(result) << " !";

				if ( const auto * hint = vkResultDiagnosticHint(result); hint != nullptr )
				{
					TraceWarning{ClassId} << hint;
				}

				m_status = SwapChainStatus::Failure;

				return std::nullopt;
		}
	}

	void
	SwapChain::present (const uint32_t & imageIndex, const Queue * queue, VkSemaphore presentSemaphore) noexcept
	{
		/* Headless: nothing is shown, but the render-finished semaphore was signalled and must be consumed
		 * before the frame signals it again. */
		if ( m_headless )
		{
			constexpr VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;

			if ( !queue->submit(SynchInfo{}.waits({&presentSemaphore, 1}, {&waitStage, 1})) )
			{
				TraceError{ClassId} << "Unable to consume the render-finished semaphore of the headless image #" << imageIndex << " !";

				m_status = SwapChainStatus::Failure;

				return;
			}

			return;
		}

		VkPresentInfoKHR presentInfo{};
		presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
		presentInfo.pNext = nullptr;
		presentInfo.waitSemaphoreCount = 1;
		presentInfo.pWaitSemaphores = &presentSemaphore;
		presentInfo.swapchainCount = 1;
		presentInfo.pSwapchains = &m_handle;
		presentInfo.pImageIndices = &imageIndex;
		presentInfo.pResults = nullptr;

		queue->present(&presentInfo, m_status);
	}

	VkPresentModeKHR
	SwapChain::choosePresentMode () const noexcept
	{
		/*
		 * Present Mode Selection Strategy (Windows, Linux, macOS)
		 *
		 * Available modes and their characteristics:
		 * ┌─────────────────────┬─────────┬──────────┬─────────┬──────────────────────────────────┐
		 * │ Mode				│ VSync   │ Blocking │ Tearing │ Notes							│
		 * ├─────────────────────┼─────────┼──────────┼─────────┼──────────────────────────────────┤
		 * │ IMMEDIATE		   │ No	  │ No	   │ Yes	 │ Lowest latency, may tear		 │
		 * │ MAILBOX			 │ Yes	 │ No	   │ No	  │ Triple-buffer, best for games	│
		 * │ FIFO				│ Yes	 │ Yes	  │ No	  │ Always available, classic vsync  │
		 * │ FIFO_RELAXED		│ Partial │ Partial  │ If late │ Vsync but allows late present	│
		 * └─────────────────────┴─────────┴──────────┴─────────┴──────────────────────────────────┘
		 *
		 * Selection matrix based on user preferences:
		 * ┌───────────┬────────────────┬────────────────────────────────────────────────────────┐
		 * │ VSync	 │ Triple-Buffer  │ Priority order										 │
		 * ├───────────┼────────────────┼────────────────────────────────────────────────────────┤
		 * │ ON		│ ON			 │ MAILBOX > FIFO_RELAXED > FIFO						  │
		 * │ ON		│ OFF			│ FIFO (standard double-buffered vsync)				  │
		 * │ OFF	   │ ON			 │ IMMEDIATE > MAILBOX > FIFO_RELAXED > FIFO			  │
		 * │ OFF	   │ OFF			│ IMMEDIATE > FIFO_RELAXED > FIFO						│
		 * └───────────┴────────────────┴────────────────────────────────────────────────────────┘
		 *
		 * Platform notes:
		 * - Windows:  MAILBOX widely supported on modern GPUs.
		 * - Linux:	MAILBOX often unavailable (Mesa drivers). FIFO_RELAXED is a good fallback.
		 * - macOS:	Limited mode support through MoltenVK, FIFO typically used.
		 */

		const auto & presentModes = m_renderer.window().surface()->presentModes();

		/* Helper lambda to check mode availability. */
		auto isAvailable = [&presentModes](VkPresentModeKHR mode) -> bool {
			return std::ranges::find(presentModes, mode) != presentModes.cend();
		};

		/* Helper lambda to get mode name for logging. */
		auto getModeName = [](VkPresentModeKHR mode) -> const char * {
			switch ( mode )
			{
				case VK_PRESENT_MODE_IMMEDIATE_KHR :
					return "IMMEDIATE";

				case VK_PRESENT_MODE_MAILBOX_KHR :
					return "MAILBOX";

				case VK_PRESENT_MODE_FIFO_KHR :
					return "FIFO";

				case VK_PRESENT_MODE_FIFO_RELAXED_KHR :
					return "FIFO_RELAXED";

				case VK_PRESENT_MODE_SHARED_DEMAND_REFRESH_KHR :
					return "SHARED_DEMAND_REFRESH";

				case VK_PRESENT_MODE_SHARED_CONTINUOUS_REFRESH_KHR :
					return "SHARED_CONTINUOUS_REFRESH";

				default :
					return "UNKNOWN";
			}
		};

		/* Log available modes. */
		if ( m_showInformation )
		{
			std::stringstream info;
			info << "Present modes available:" "\n";

			for ( const auto presentMode : presentModes )
			{
				info << " - VK_PRESENT_MODE_" << getModeName(presentMode) << "_KHR" "\n";
			}

			TraceInfo{ClassId} << info.str();
		}

		/* Select optimal present mode based on user preferences. */
		VkPresentModeKHR selectedMode = VK_PRESENT_MODE_FIFO_KHR;
		/* NOTE: Every branch below names its reason. */
		const char * selectionReason = nullptr;

		if ( m_VSyncEnabled )
		{
			if ( m_tripleBufferingEnabled )
			{
				/* VSync ON + Triple-buffer ON:
				 * User wants smooth vsync without input lag.
				 * MAILBOX is ideal: presents at vsync but doesn't block if ahead.
				 * FIFO_RELAXED is acceptable: allows tearing only if late, avoiding latency buildup. */
				if ( isAvailable(VK_PRESENT_MODE_MAILBOX_KHR) )
				{
					selectedMode = VK_PRESENT_MODE_MAILBOX_KHR;
					selectionReason = "vsync + triple-buffer (optimal)";
				}
				else if ( isAvailable(VK_PRESENT_MODE_FIFO_RELAXED_KHR) )
				{
					selectedMode = VK_PRESENT_MODE_FIFO_RELAXED_KHR;
					selectionReason = "vsync + triple-buffer (MAILBOX unavailable)";
				}
				else
				{
					selectionReason = "vsync + triple-buffer (only FIFO available)";
				}
			}
			else
			{
				/* VSync ON + Triple-buffer OFF:
				 * User wants classic double-buffered vsync.
				 * FIFO is the standard choice. */
				selectionReason = "vsync without triple-buffer (classic double-buffered)";
			}
		}
		else
		{
			if ( m_tripleBufferingEnabled )
			{
				/* VSync OFF + Triple-buffer ON:
				 * User wants lowest latency but with triple-buffer to smooth frame times.
				 * IMMEDIATE is best for latency.
				 * MAILBOX provides smooth frame pacing with vsync (acceptable compromise).
				 * FIFO_RELAXED allows uncapped presentation when ahead. */
				if ( isAvailable(VK_PRESENT_MODE_IMMEDIATE_KHR) )
				{
					selectedMode = VK_PRESENT_MODE_IMMEDIATE_KHR;
					selectionReason = "no vsync + triple-buffer (lowest latency)";
				}
				else if ( isAvailable(VK_PRESENT_MODE_MAILBOX_KHR) )
				{
					selectedMode = VK_PRESENT_MODE_MAILBOX_KHR;
					selectionReason = "no vsync + triple-buffer (IMMEDIATE unavailable)";
				}
				else if ( isAvailable(VK_PRESENT_MODE_FIFO_RELAXED_KHR) )
				{
					selectedMode = VK_PRESENT_MODE_FIFO_RELAXED_KHR;
					selectionReason = "no vsync + triple-buffer (IMMEDIATE/MAILBOX unavailable)";
				}
				else
				{
					selectionReason = "no vsync + triple-buffer (only FIFO available, forced vsync)";
				}
			}
			else
			{
				/* VSync OFF + Triple-buffer OFF:
				 * User wants absolute minimum latency, accepts tearing.
				 * IMMEDIATE is the only true "no vsync" mode.
				 * FIFO_RELAXED is acceptable as it allows late presentation. */
				if ( isAvailable(VK_PRESENT_MODE_IMMEDIATE_KHR) )
				{
					selectedMode = VK_PRESENT_MODE_IMMEDIATE_KHR;
					selectionReason = "no vsync, no triple-buffer (lowest latency)";
				}
				else if ( isAvailable(VK_PRESENT_MODE_FIFO_RELAXED_KHR) )
				{
					selectedMode = VK_PRESENT_MODE_FIFO_RELAXED_KHR;
					selectionReason = "no vsync, no triple-buffer (IMMEDIATE unavailable)";
				}
				else
				{
					selectionReason = "no vsync, no triple-buffer (only FIFO available, forced vsync)";
				}
			}
		}

		if ( m_showInformation )
		{
			TraceInfo{ClassId} <<
				"Present mode selected: VK_PRESENT_MODE_" << getModeName(selectedMode) << "_KHR "
				"[" << selectionReason << "]";
		}

		return selectedMode;
	}

	void
	SwapChain::updateVideoDeviceProperties (float fovOrNear, float distanceOrFar, bool isOrthographicProjection) noexcept
	{
		m_isPerspectiveProjection = !isOrthographicProjection;

		this->updateViewRangesProperties(fovOrNear, distanceOrFar);
	}

	void
	SwapChain::updateNearestObjectDistance (float distance) noexcept
	{
		/* ⚠️⚠️ THE SWAP CHAIN IS THE TARGET A SCENE CAMERA IS ACTUALLY CONNECTED TO — it is not an
		 * exotic case. Implementing this on SceneRenderTarget alone left the near plane at its
		 * default while the caller believed it was proportional, and the two small conformance
		 * models rendered ENTIRELY EMPTY. The view matrices live in FIVE separate owners
		 * (SwapChain, SceneRenderTarget, View, Texture, ShadowMap) with no common holder, so a
		 * property that belongs to a projection has to be forwarded by each of them. */
		m_viewMatrices.setNearestObjectDistance(distance);

		this->updateViewProperties();
	}

	void
	SwapChain::updateViewRangesProperties (float fovOrNear, float distanceOrFar) noexcept
	{
		m_fovOrNear = fovOrNear;
		m_distanceOrFar = distanceOrFar;

		this->updateViewProperties();
	}

	void
	SwapChain::updateViewProperties () noexcept
	{
		const auto & extent = this->extent();
		const auto width = static_cast< float >(extent.width);
		const auto height = static_cast< float >(extent.height);

		if ( m_isPerspectiveProjection )
		{
			m_viewMatrices.updatePerspectiveViewProperties(width, height, m_fovOrNear, m_distanceOrFar);
		}
		else
		{
			m_viewMatrices.updateOrthographicViewProperties(width, height, m_fovOrNear, m_distanceOrFar);
		}
	}

	void
	SwapChain::updateDeviceFromCoordinates (const CartesianFrame< float > & worldCoordinates, const Vector< 3, float > & worldVelocity) noexcept
	{
		m_worldCoordinates = worldCoordinates;
		m_viewMatrices.updateViewCoordinates(worldCoordinates, worldVelocity);
	}

	bool
	SwapChain::capture (TransferManager & /*transferManager*/, uint32_t /*layerIndex*/, bool /*keepAlpha*/, bool /*withDepthBuffer*/, bool /*withStencilBuffer*/, std::array< Pixmap< uint8_t >, 3 > & /*result*/) const noexcept
	{
		/* ⚠️ A swap-chain image cannot be downloaded from outside its frame: once presented it belongs to the
		 * presentation engine until it is re-acquired (UNASSIGNED-non-acquired-swapchain-image-used, SYNC-HAZARD-
		 * WRITE-AFTER-PRESENT). What is presented is captured INSIDE the frame, while acquired, by
		 * Graphics::FrameCapture (Renderer::captureFrames()) — screenshot and temporal capture alike. */
		Tracer::error(ClassId, "A swap-chain is captured inside its frame: use Renderer::captureFrames() (Graphics::FrameCapture).");

		return false;
	}

}
