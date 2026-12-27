/*
 * src/Graphics/SceneRenderTarget.hpp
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
#include <optional>
#include <string>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "Graphics/RenderTarget/Abstract.hpp"

/* Local inclusions for usages. */
#include "Graphics/ViewMatrices2DUBO.hpp"
#include "Math/CartesianFrame.hpp"
#include "StaticVector.hpp"

namespace EmEn::Vulkan
{
	class CommandBuffer;
	class Image;
	class ImageView;
	class Framebuffer;
	class RenderPass;
}

/* Forward declarations. */
namespace EmEn::Graphics
{
	class Renderer;
	class ViewMatricesInterface;
}

namespace EmEn::Graphics
{
	/**
	 * @brief Internal scene render target for HDR and MSAA rendering.
	 * @note This provides a framebuffer with configurable color format (8-bit or float16)
	 * and sample count, used when the post-processor is active, MSAA is enabled,
	 * or the engine runs in windowless mode.
	 * The resolved color and depth images are sampleable, allowing the post-processor
	 * to read them via blit or direct sampling.
	 * @extends EmEn::Graphics::RenderTarget::Abstract This is a render target.
	 */
	class EMEN_API SceneRenderTarget final : public RenderTarget::Abstract
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SceneRenderTarget"};

			/** @brief The colour attachments of a target which has them all: the colour, the five of the G-buffer and its masks, the light of the sprites. */
			static constexpr uint32_t MaxColorAttachments{7};

			/**
			 * @brief Constructs a scene render target.
			 * @param name A reference to a string for the name of the video device.
			 * @param width The width of the render target.
			 * @param height The height of the render target.
			 * @param colorFormat The Vulkan color format (e.g. VK_FORMAT_R16G16B16A16_SFLOAT for HDR).
			 * @param normalsFormat The Vulkan format for the normals MRT attachment. VK_FORMAT_UNDEFINED to skip.
			 * @param materialPropertiesFormat The Vulkan format for the material properties MRT attachment. VK_FORMAT_UNDEFINED to skip.
			 * @param albedoFormat The Vulkan format for the albedo MRT attachment. VK_FORMAT_UNDEFINED to skip.
			 * @param velocityFormat The Vulkan format for the velocity MRT attachment (motion vectors). VK_FORMAT_UNDEFINED to skip.
			 * @param reactiveFormat The Vulkan format for the REACTIVE MASK MRT attachment (how far the temporal
			 * passes must distrust their history at a pixel: an emissive overlay the velocity cannot explain, a beam's
			 * arc). VK_FORMAT_UNDEFINED to skip.
			 * @param spriteLightFormat The Vulkan format for the MRT attachment which takes the light of the blended sprites
			 * apart (spriteLightImage()). VK_FORMAT_UNDEFINED to skip.
			 * @param depthFormat The Vulkan depth format (e.g. VK_FORMAT_D24_UNORM_S8_UINT).
			 * @param viewDistance The max viewable distance in meters.
			 */
			SceneRenderTarget (const std::string & name, uint32_t width, uint32_t height, VkFormat colorFormat, VkFormat normalsFormat, VkFormat materialPropertiesFormat, VkFormat albedoFormat, VkFormat velocityFormat, VkFormat reactiveFormat, VkFormat spriteLightFormat, VkFormat depthFormat, float viewDistance) noexcept;

			/**
			 * @brief The clear values of every attachment, one per slot, whether the target has it or not: the palette
			 * clearValues() picks from.
			 */
			struct ClearPalette final
			{
				VkClearValue color{};
				VkClearValue normals{};
				VkClearValue materialProperties{};
				VkClearValue albedo{};
				VkClearValue velocity{};
				VkClearValue reactive{};
				VkClearValue spriteLight{};
				VkClearValue depthStencil{};
			};

			/**
			 * @brief Returns the clear values of THIS target's attachments, in attachment order (the one the render passes
			 * are built in: colour, normals, material properties, albedo, velocity, reactive, light of the sprites, depth).
			 * @note The single place that knows which attachments exist: the callers used to rebuild the subset by hand,
			 * one branch per combination, twice.
			 * @param palette A reference to the clear values of every possible attachment.
			 * @return Base::StaticVector< VkClearValue, 8 >
			 */
			[[nodiscard]]
			Base::StaticVector< VkClearValue, 8 > clearValues (const ClearPalette & palette) const noexcept;

			/**
			 * @brief Returns the colour attachment index of the reactive mask in the scene pass, if the target has one.
			 * @note The order of clearValues(): colour, normals, material properties, albedo, velocity, reactive.
			 * @return std::optional< uint32_t >
			 */
			[[nodiscard]]
			std::optional< uint32_t > reactiveColorAttachmentIndex () const noexcept;

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::setViewDistance() */
			void setViewDistance (float meters) noexcept override;

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::updateViewRangesProperties() */
			void updateViewRangesProperties (float fovOrNear, float distanceOrFar) noexcept override;

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::aspectRatio() */
			[[nodiscard]]
			float aspectRatio () const noexcept override;

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::isCubemap() */
			[[nodiscard]]
			bool isCubemap () const noexcept override;

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::framebuffer() */
			[[nodiscard]]
			const Vulkan::Framebuffer * framebuffer () const noexcept override;

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::postProcessFramebuffer() */
			[[nodiscard]]
			const Vulkan::Framebuffer * postProcessFramebuffer () const noexcept override;

			/**
			 * @brief Returns the framebuffer of the RESUME variant of the scene pass: every attachment LOADED, render-pass
			 * compatible with the pipelines of the CLEAR pass. The translucent half after the deferred light resolve.
			 * @return const Vulkan::Framebuffer *
			 */
			[[nodiscard]]
			const Vulkan::Framebuffer *
			resumeFramebuffer () const noexcept
			{
				return m_resumeFramebuffer.get();
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::viewMatrices() const */
			[[nodiscard]]
			const ViewMatricesInterface & viewMatrices () const noexcept override;

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::viewMatrices() */
			[[nodiscard]]
			ViewMatricesInterface & viewMatrices () noexcept override;

			/**
			 * @brief Sets the source view matrices to delegate to.
			 * @note The SceneRenderTarget shares the camera view of the main render target
			 * (swapchain or windowless view). This avoids creating a separate UBO.
			 * @param source A reference to the source view matrices interface.
			 */
			void
			setSourceViewMatrices (ViewMatricesInterface & source) noexcept
			{
				m_sourceViewMatrices = &source;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::isReadyForRendering() */
			[[nodiscard]]
			bool isReadyForRendering () const noexcept override;

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::videoType() */
			[[nodiscard]]
			Scenes::AVConsole::VideoType videoType () const noexcept override;

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::capture() */
			bool capture (Vulkan::TransferManager & transferManager, uint32_t layerIndex, bool keepAlpha, bool withDepthBuffer, bool withStencilBuffer, std::array< Base::PixelFactory::Pixmap< uint8_t >, 3 > & result) const noexcept override;

			/**
			 * @brief Returns the resolved color image for blit/sampling operations.
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image >
			colorImage () const noexcept
			{
				return m_colorImage;
			}

			/**
			 * @brief Returns the depth/stencil image for blit/sampling operations.
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image >
			depthStencilImage () const noexcept
			{
				return m_depthStencilImage;
			}

			/**
			 * @brief Returns the color format used by this render target.
			 * @return VkFormat
			 */
			[[nodiscard]]
			VkFormat
			colorFormat () const noexcept
			{
				return m_colorFormat;
			}

			/**
			 * @brief Returns the depth format used by this render target.
			 * @return VkFormat
			 */
			[[nodiscard]]
			VkFormat
			depthFormat () const noexcept
			{
				return m_depthFormat;
			}

			/**
			 * @brief Returns the normals format used by this render target.
			 * @return VkFormat
			 */
			[[nodiscard]]
			VkFormat
			normalsFormat () const noexcept
			{
				return m_normalsFormat;
			}

			/**
			 * @brief Returns the normals image for blit/sampling operations.
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image >
			normalsImage () const noexcept
			{
				return m_normalsImage;
			}

			/**
			 * @brief Returns the material properties format used by this render target.
			 * @return VkFormat
			 */
			[[nodiscard]]
			VkFormat
			materialPropertiesFormat () const noexcept
			{
				return m_materialPropertiesFormat;
			}

			/**
			 * @brief Returns the material properties image for blit/sampling operations.
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image >
			materialPropertiesImage () const noexcept
			{
				return m_materialPropertiesImage;
			}

			/**
			 * @brief Returns the albedo format used by this render target.
			 * @return VkFormat
			 */
			[[nodiscard]]
			VkFormat
			albedoFormat () const noexcept
			{
				return m_albedoFormat;
			}

			/**
			 * @brief Returns the albedo image for blit/sampling operations.
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image >
			albedoImage () const noexcept
			{
				return m_albedoImage;
			}

			/**
			 * @brief Returns the velocity format used by this render target.
			 * @return VkFormat
			 */
			[[nodiscard]]
			VkFormat
			velocityFormat () const noexcept
			{
				return m_velocityFormat;
			}

			/**
			 * @brief Returns the velocity image for sampling operations (motion vectors).
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image >
			velocityImage () const noexcept
			{
				return m_velocityImage;
			}

			/**
			 * @brief Returns the color (HDR scene colour) image view.
			 * @return std::shared_ptr< Vulkan::ImageView >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ImageView >
			colorImageView () const noexcept
			{
				return m_colorImageView;
			}

			/**
			 * @brief Returns the normals image view, for sampling between the opaque and the translucent halves of the scene pass.
			 * @return std::shared_ptr< Vulkan::ImageView >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ImageView >
			normalsImageView () const noexcept
			{
				return m_normalsImageView;
			}

			/**
			 * @brief Returns the material properties image view, for sampling between the two halves of the scene pass.
			 * @return std::shared_ptr< Vulkan::ImageView >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ImageView >
			materialPropertiesImageView () const noexcept
			{
				return m_materialPropertiesImageView;
			}

			/**
			 * @brief Returns the albedo image view, for sampling between the two halves of the scene pass.
			 * @return std::shared_ptr< Vulkan::ImageView >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ImageView >
			albedoImageView () const noexcept
			{
				return m_albedoImageView;
			}

			/**
			 * @brief Returns the depth image view (depth aspect). The image carries the SAMPLED usage: the deferred light
			 * resolve reads it in DEPTH_STENCIL_READ_ONLY_OPTIMAL between the two halves of the scene pass.
			 * @return std::shared_ptr< Vulkan::ImageView >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ImageView >
			depthImageView () const noexcept
			{
				return m_depthImageView;
			}

			/**
			 * @brief Returns the velocity image view for sampling operations (motion vectors).
			 * @return std::shared_ptr< Vulkan::ImageView >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ImageView >
			velocityImageView () const noexcept
			{
				return m_velocityImageView;
			}

			/**
			 * @brief Returns the reactive mask format used by this render target.
			 * @return VkFormat
			 */
			[[nodiscard]]
			VkFormat
			reactiveFormat () const noexcept
			{
				return m_reactiveFormat;
			}

			/**
			 * @brief Returns the reactive mask image (0 = trust the history, 1 = ignore it).
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image >
			reactiveImage () const noexcept
			{
				return m_reactiveImage;
			}

			/**
			 * @brief Returns the reactive mask image view for sampling operations.
			 * @return std::shared_ptr< Vulkan::ImageView >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ImageView >
			reactiveImageView () const noexcept
			{
				return m_reactiveImageView;
			}

			/**
			 * @brief Returns the light of the blended sprites alone (a smoke, a flame, a spark, a beam), at the scale of the colour image: what the
			 * colour of the pixel holds of them, without the surface behind.
			 * @note The passes which lay the air of the scene need it (IndirectPostProcessEffect::FrameContext::spriteLight). Read where it stands,
			 * never copied to the grab pass: recordSpriteLightAccess().
			 * @return std::shared_ptr< Vulkan::Image > Null when the target keeps none.
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image >
			spriteLightImage () const noexcept
			{
				return m_spriteLightImage;
			}

			/**
			 * @brief Returns the view of the light of the blended sprites, for sampling operations.
			 * @return std::shared_ptr< Vulkan::ImageView >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ImageView >
			spriteLightImageView () const noexcept
			{
				return m_spriteLightImageView;
			}

			/**
			 * @brief Records what lets the fragment shaders of the effect chain read the light of the sprites, or gives it back to the scene pass.
			 * @note Outside any render pass, by pairs: opened after the last pass of the scene, closed after the chain. Nothing without the image.
			 * @param commandBuffer A reference to the command buffer.
			 * @param readable Whether the chain is about to read it.
			 */
			void recordSpriteLightAccess (const Vulkan::CommandBuffer & commandBuffer, bool readable) const noexcept;

		protected:

			/**
			 * @copydoc EmEn::Graphics::RenderTarget::Abstract::ownViewMatrices()
			 * @note Always returns the local instance: viewMatrices() delegates to the
			 * shared swap-chain camera UBO (setSourceViewMatrices()), which this target
			 * must never create or destroy.
			 */
			[[nodiscard]]
			ViewMatricesInterface &
			ownViewMatrices () noexcept override
			{
				return m_viewMatrices;
			}

		private:

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::updateVideoDeviceProperties() */
			void updateVideoDeviceProperties (float fovOrNear, float distanceOrFar, bool isOrthographicProjection) noexcept override;

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::updateNearestObjectDistance() */
			void updateNearestObjectDistance (float distance) noexcept override;

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::getWorldCoordinates() */
			[[nodiscard]]
			Base::Math::CartesianFrame< float > getWorldCoordinates () const noexcept override;

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::updateDeviceFromCoordinates() */
			void updateDeviceFromCoordinates (const Base::Math::CartesianFrame< float > & worldCoordinates, const Base::Math::Vector< 3, float > & worldVelocity) noexcept override;

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::writeCombinedImageSampler() */
			[[nodiscard]]
			bool writeCombinedImageSampler (const Vulkan::DescriptorSet & descriptorSet, uint32_t bindingIndex) const noexcept override;

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::createRenderPass() */
			[[nodiscard]]
			std::shared_ptr< Vulkan::RenderPass > createRenderPass (Renderer & renderer) const noexcept override;

			/**
			 * @brief Creates a post-process render pass with LOAD_OP_LOAD for TranslucentGB rendering.
			 * @param renderer A reference to the graphics renderer.
			 * @return std::shared_ptr< Vulkan::RenderPass >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::RenderPass > createPostProcessRenderPass (Renderer & renderer) const noexcept;

			/**
			 * @brief Creates the post-process framebuffer from the render pass and image views.
			 * @param renderPass A reference to the render pass smart pointer.
			 * @return bool
			 */
			[[nodiscard]]
			bool createPostProcessFramebuffer (const std::shared_ptr< Vulkan::RenderPass > & renderPass) noexcept;

			/**
			 * @brief Creates the framebuffer of the RESUME variant of the scene pass (buildScenePass(renderer, true)).
			 * @param renderPass A reference to the resume render pass smart pointer.
			 * @return bool
			 */
			[[nodiscard]]
			bool createResumeFramebuffer (const std::shared_ptr< Vulkan::RenderPass > & renderPass) noexcept;

			/**
			 * @brief Builds the scene pass: CLEAR (createRenderPass()) or its RESUME variant (every attachment LOADED in its
			 * attachment layout, otherwise identical — render-pass-compatible with the CLEAR pass's pipelines).
			 * @param renderer A reference to the renderer.
			 * @param resume True for the resume variant.
			 * @return std::shared_ptr< Vulkan::RenderPass >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::RenderPass > buildScenePass (Renderer & renderer, bool resume) const noexcept;

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::onCreate() */
			[[nodiscard]]
			bool onCreate (Renderer & renderer) noexcept override;

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::onDestroy() */
			void onDestroy () noexcept override;

			/**
			 * @brief Creates the GPU images and image views.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool
			 */
			[[nodiscard]]
			bool createImages (const Renderer & renderer) noexcept;

			/**
			 * @brief Creates the framebuffer from the render pass and image views.
			 * @param renderPass A reference to the render pass smart pointer.
			 * @return bool
			 */
			[[nodiscard]]
			bool createFramebuffer (const std::shared_ptr< Vulkan::RenderPass > & renderPass) noexcept;

			VkFormat m_colorFormat;
			VkFormat m_normalsFormat;
			VkFormat m_materialPropertiesFormat;
			VkFormat m_albedoFormat;
			VkFormat m_velocityFormat;
			VkFormat m_reactiveFormat;
			VkFormat m_spriteLightFormat;
			VkFormat m_depthFormat;
			std::shared_ptr< Vulkan::Image > m_colorImage;
			std::shared_ptr< Vulkan::ImageView > m_colorImageView;
			std::shared_ptr< Vulkan::Image > m_normalsImage;
			std::shared_ptr< Vulkan::ImageView > m_normalsImageView;
			std::shared_ptr< Vulkan::Image > m_materialPropertiesImage;
			std::shared_ptr< Vulkan::ImageView > m_materialPropertiesImageView;
			std::shared_ptr< Vulkan::Image > m_albedoImage;
			std::shared_ptr< Vulkan::ImageView > m_albedoImageView;
			std::shared_ptr< Vulkan::Image > m_velocityImage;
			std::shared_ptr< Vulkan::ImageView > m_velocityImageView;
			std::shared_ptr< Vulkan::Image > m_reactiveImage;
			std::shared_ptr< Vulkan::ImageView > m_reactiveImageView;
			std::shared_ptr< Vulkan::Image > m_spriteLightImage;
			std::shared_ptr< Vulkan::ImageView > m_spriteLightImageView;
			std::shared_ptr< Vulkan::Image > m_depthStencilImage;
			std::shared_ptr< Vulkan::ImageView > m_depthImageView;
			std::shared_ptr< Vulkan::Framebuffer > m_framebuffer;
			std::shared_ptr< Vulkan::Framebuffer > m_postProcessFramebuffer;
			std::shared_ptr< Vulkan::Framebuffer > m_resumeFramebuffer;
			ViewMatricesInterface * m_sourceViewMatrices{nullptr};
			ViewMatrices2DUBO m_viewMatrices;
			Base::Math::CartesianFrame< float > m_worldCoordinates;
			bool m_isReadyForRendering{false};
	};
}
