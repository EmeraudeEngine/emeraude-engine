/*
 * src/Graphics/RenderTarget/Texture.hpp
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
#include "emeraude_config.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "Vulkan/TextureInterface.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"

/* Local inclusions for usages. */
#include "BlobTrait.hpp"
#include "Graphics/Compute/ProbeConvolver.hpp"
#include "Graphics/DepthConvention.hpp"
#include "Graphics/IBLTexture.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/Types.hpp"
#include "Math/CartesianFrame.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "PixelFactory/Processor.hpp"
#include "Resources/Types.hpp"
#include "Scenes/AVConsole/Types.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "Tracer.hpp"
#include "Vulkan/Framebuffer.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/ImageView.hpp"
#include "Vulkan/Instance.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/RenderPass.hpp"
#include "Vulkan/RenderSubPass.hpp"
#include "Vulkan/Sampler.hpp"
#include "Vulkan/TransferManager.hpp"

/* Forward declarations. */
namespace EmEn::Graphics
{
	class ViewMatrices2DUBO;
	class ViewMatrices3DUBO;
	class ViewMatricesInterface;
}

namespace EmEn::Graphics::RenderTarget
{
	/**
	 * @brief The render to texture template.
	 * @todo A render-to-texture being part of it's own rendering creates validation layer bugs! Example: Camera filming the TV where it shows the image.
	 * @tparam view_matrices_t The type of matrix interface.
	 * @extends EmEn::Vulkan::TextureInterface This is a texture.
	 * @extends EmEn::Graphics::RenderTarget::Abstract This is a render target.
	 */
	template< typename view_matrices_t >
	requires (std::is_base_of_v< ViewMatricesInterface, view_matrices_t >)
	class Texture final : public Vulkan::TextureInterface, public Abstract
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"Texture"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::None};

			/**
			 * @brief Constructs a render to 2D texture.
			 * @param name The name of the texture for debugging.
			 * @param width The width of the texture.
			 * @param height The height of the texture.
			 * @param colorCount The number of color channels desired.
			 * @param viewDistance The max viewable distance in meters.
			 * @param isOrthographicProjection Set orthographic projection instead of perspective.
			 */
			Texture (const std::string & name, uint32_t width, uint32_t height, uint32_t colorCount, float viewDistance, bool isOrthographicProjection) noexcept requires (std::is_same_v< view_matrices_t, ViewMatrices2DUBO >)
				: Abstract{
					name,
					{colorCount, 8U, 32U, 0U, 1U},
					{width, height, 1U},
					viewDistance,
					RenderTargetType::Texture,
					Scenes::AVConsole::ConnexionType::Both,
					isOrthographicProjection,
					true
				}
			{

			}

			/**
			 * @brief Constructs a render to cubemap.
			 * @param name A reference to a string for the name of the video device.
			 * @param size The size of the cubemap.
			 * @param colorCount The number of color channels desired.
			 * @param viewDistance The max viewable distance in meters.
			 * @param isOrthographicProjection Set orthographic projection instead of perspective.
			 * @param colorBits Per-channel color precision. 16+ requests an HDR float target —
			 * REQUIRED for an environment probe in a photometric scene, an 8-bit target clamps
			 * everything above 1.0 (measured: a sunlit probe baked to a flat white veil). Default 8.
			 */
			Texture (const std::string & name, uint32_t size, uint32_t colorCount, float viewDistance, bool isOrthographicProjection, uint32_t colorBits = 8U) noexcept requires (std::is_same_v< view_matrices_t, ViewMatrices3DUBO >)
				: Abstract{
					name,
					{colorCount, colorBits, 32U, 0U, 1U},
					{size, size, 1U},
					viewDistance,
					RenderTargetType::Cubemap,
					Scenes::AVConsole::ConnexionType::Both,
					isOrthographicProjection,
					true
				}
			{
				/* A high-precision cubemap is a world radiance cache (a reflection probe): it stores WorldCacheScale
				 * whatever the camera's exposure, and its readers divide by it. An 8-bit one holds a display-range
				 * picture and keeps 1. */
				if ( colorBits >= 16U )
				{
					m_viewMatrices.setPreExposure(WorldCacheScale);
				}
			}

			/**
			 * @brief Requests a GGX-prefiltered mip chain on the color cubemap.
			 * @note Must be called BEFORE createRenderTarget(). Mip 0 stays the native mirror
			 * render; the upper mips are GGX-convolved after every render by a
			 * Compute::ProbeConvolver (roughness k/(mips-1), the sky IBL chain semantics).
			 * Materials then sample `textureLod(probe, R, roughness x (mips-1))`.
			 * Ignored for non-cubemap targets.
			 */
			void
			enableGGXConvolution () noexcept
			{
				m_GGXConvolutionRequested = true;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::asRenderTarget() */
			[[nodiscard]]
			Abstract *
			asRenderTarget () noexcept override
			{
				return this;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::asRenderTarget() const */
			[[nodiscard]]
			const Abstract *
			asRenderTarget () const noexcept override
			{
				return this;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::asTexture() */
			[[nodiscard]]
			Vulkan::TextureInterface *
			asTexture () noexcept override
			{
				return this;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::asTexture() const */
			[[nodiscard]]
			const Vulkan::TextureInterface *
			asTexture () const noexcept override
			{
				return this;
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::isCreated() const noexcept */
			[[nodiscard]]
			bool
			isCreated () const noexcept override
			{
				/* NOTE: Extra checks. */
				if constexpr ( IsDebug )
				{
					if ( m_colorImage == nullptr || !m_colorImage->isCreated() )
					{
						return false;
					}

					if ( m_colorImageView == nullptr || !m_colorImageView->isCreated() )
					{
						return false;
					}

					if ( this->isCubemap() )
					{
						if ( m_colorCubeImageView == nullptr || !m_colorCubeImageView->isCreated() )
						{
							return false;
						}
					}

					/*if ( m_depthStencilImage == nullptr || !m_depthStencilImage->isCreated() )
					{
						return false;
					}

					if ( m_depthImageView == nullptr || !m_depthImageView->isCreated() )
					{
						return false;
					}

					if ( m_stencilImageView == nullptr || !m_stencilImageView->isCreated() )
					{
						return false;
					}*/
				}

				if ( m_sampler == nullptr || !m_sampler->isCreated() )
				{
					return false;
				}

				if ( m_framebuffer == nullptr || !m_framebuffer->isCreated() )
				{
					return false;
				}

				return m_isReadyForRendering;
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::type() const noexcept */
			[[nodiscard]]
			Vulkan::TextureType
			type () const noexcept override
			{
				if constexpr ( std::is_same_v< view_matrices_t, ViewMatrices3DUBO > )
				{
					return Vulkan::TextureType::TextureCube;
				}
				else
				{
					return Vulkan::TextureType::Texture2D;
				}
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::dimensions() const noexcept */
			[[nodiscard]]
			uint32_t
			dimensions () const noexcept override
			{
				if constexpr ( std::is_same_v< view_matrices_t, ViewMatrices3DUBO > )
				{
					return 3;
				}
				else
				{
					return 2;
				}
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::isCubemapTexture() const noexcept */
			[[nodiscard]]
			bool
			isCubemapTexture () const noexcept override
			{
				return std::is_same_v< view_matrices_t, ViewMatrices3DUBO >;
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::image() const noexcept */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image >
			image () const noexcept override
			{
				return m_colorImage;
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::imageView() const noexcept */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ImageView >
			imageView () const noexcept override
			{
				/* NOTE: As a texture request, we give the right image view with cubemap. */
				if ( this->isCubemap() && m_colorCubeImageView != nullptr )
				{
					return m_colorCubeImageView;
				}

				return m_colorImageView;
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::sampler() const noexcept */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Sampler >
			sampler () const noexcept override
			{
				return m_sampler;
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::request3DTextureCoordinates() const noexcept */
			[[nodiscard]]
			bool
			request3DTextureCoordinates () const noexcept override
			{
				return std::is_same_v< view_matrices_t, ViewMatrices3DUBO >;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::setViewDistance() */
			void
			setViewDistance (float meters) noexcept override
			{
				const auto & extent = this->extent();
				const auto width = static_cast< float >(extent.width);
				const auto height = static_cast< float >(extent.height);

				if ( this->isOrthographicProjection() )
				{
					m_viewMatrices.updateOrthographicViewProperties(width, height, m_viewMatrices.nearPlane(), meters);
				}
				else
				{
					m_viewMatrices.updatePerspectiveViewProperties(width, height, m_viewMatrices.fieldOfView(), meters);
				}
			}

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::updateNearestObjectDistance() */
			void
			updateNearestObjectDistance (float distance) noexcept override
			{
				m_viewMatrices.setNearestObjectDistance(distance);
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::updateViewRangesProperties() */
			void
			updateViewRangesProperties (float fovOrNear, float distanceOrFar) noexcept override
			{
				const auto & extent = this->extent();
				const auto width = static_cast< float >(extent.width);
				const auto height = static_cast< float >(extent.height);

				if ( this->isOrthographicProjection() )
				{
					m_viewMatrices.updateOrthographicViewProperties(width, height, fovOrNear, distanceOrFar);
				}
				else
				{
					m_viewMatrices.updatePerspectiveViewProperties(width, height, fovOrNear, distanceOrFar);
				}
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::aspectRatio() */
			[[nodiscard]]
			float
			aspectRatio () const noexcept override
			{
				if constexpr ( std::is_same_v< view_matrices_t, ViewMatrices3DUBO >  )
				{
					return 1.0F;
				}
				else
				{
					if ( this->extent().height == 0 )
					{
						return 0.0F;
					}

					return static_cast< float >(this->extent().width) / static_cast< float >(this->extent().height);
				}
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::isCubemap() */
			[[nodiscard]]
			bool
			isCubemap () const noexcept override
			{
				return std::is_same_v< view_matrices_t, ViewMatrices3DUBO >;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::viewMatrices() const */
			[[nodiscard]]
			const ViewMatricesInterface &
			viewMatrices () const noexcept override
			{
				return m_viewMatrices;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::viewMatrices() */
			[[nodiscard]]
			ViewMatricesInterface &
			viewMatrices () noexcept override
			{
				return m_viewMatrices;
			}

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::videoType() */
			[[nodiscard]]
			Scenes::AVConsole::VideoType
			videoType () const noexcept override
			{
				return Scenes::AVConsole::VideoType::Texture;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::framebuffer() const */
			[[nodiscard]]
			const Vulkan::Framebuffer *
			framebuffer () const noexcept override
			{
				return m_framebuffer.get();
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::isReadyForRendering() const */
			[[nodiscard]]
			bool
			isReadyForRendering () const noexcept override
			{
				return m_isReadyForRendering;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::writeCombinedImageSampler(const Vulkan::DescriptorSet &, uint32_t) const */
			[[nodiscard]]
			bool
			writeCombinedImageSampler (const Vulkan::DescriptorSet & descriptorSet, uint32_t bindingIndex) const noexcept override
			{
				if ( !this->isReadyForRendering() )
				{
					TraceError{ClassId} << "The shadow map is not ready for rendering!";

					return false;
				}

				return descriptorSet.writeCombinedImageSampler(bindingIndex, *this->image(), *this->imageView(), *this->sampler());
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::capture() */
			bool
			capture (Vulkan::TransferManager & transferManager, uint32_t layerIndex, bool keepAlpha, bool withDepthBuffer, bool withStencilBuffer, std::array< Base::PixelFactory::Pixmap< uint8_t >, 3 > & result) const noexcept override
			{
				/* NOTE: Validate layer index for cubemaps and single-layer textures. */
				const uint32_t maxLayers = this->isCubemap() ? 6 : 1;

				if ( layerIndex >= maxLayers )
				{
					if ( maxLayers == 1 )
					{
						TraceWarning{ClassId} << "Single-layer texture does not support layer " << layerIndex << ". Using layer 0 instead for texture '" << this->id() << "'.";

						layerIndex = 0;
					}
					else
					{
						TraceError{ClassId} << "Invalid layer index " << layerIndex << " (max: " << maxLayers - 1 << ") for texture '" << this->id() << "' !";

						return false;
					}
				}

				/* Capture color buffer. */
				if ( m_colorImage != nullptr && m_colorImage->isCreated() )
				{
					/* NOTE: The color and the depth / stencil images of a cubemap target carry the same six layers. */
					if ( !transferManager.downloadImage(*m_colorImage, layerIndex, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, result[0]) )
					{
						TraceError{ClassId} << "Failed to capture color buffer for texture '" << this->id() << "' !";
						return false;
					}

					/* Convert to RGB if alpha is not requested. */
					if ( !keepAlpha )
					{
						result[0] = Base::PixelFactory::Processor< uint8_t >::toRGB(result[0]);
					}
				}

				/* Capture depth buffer (optional). */
				if ( withDepthBuffer && m_depthStencilImage != nullptr && m_depthStencilImage->isCreated() && this->precisions().depthBits() > 0 )
				{
					if ( !transferManager.downloadImage(*m_depthStencilImage, layerIndex, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_ASPECT_DEPTH_BIT, result[1]) )
					{
						TraceWarning{ClassId} << "Failed to capture depth buffer for texture '" << this->id() << "' !";
					}
				}

				/* Capture stencil buffer (optional). */
				if ( withStencilBuffer && m_depthStencilImage != nullptr && m_depthStencilImage->isCreated() && this->precisions().stencilBits() > 0 )
				{
					if ( !transferManager.downloadImage(*m_depthStencilImage, layerIndex, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_ASPECT_STENCIL_BIT, result[2]) )
					{
						TraceWarning{ClassId} << "Failed to capture stencil buffer for texture '" << this->id() << "' !";
					}
				}

				return true;
			}

		private:

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::updateVideoDeviceProperties() */
			void
			updateVideoDeviceProperties (float fovOrNear, float distanceOrFar, bool isOrthographicProjection) noexcept override
			{
				this->setOrthographicProjection(isOrthographicProjection);

				this->updateViewRangesProperties(fovOrNear, distanceOrFar);
			}

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::getWorldCoordinates() */
			[[nodiscard]]
			Base::Math::CartesianFrame< float >
			getWorldCoordinates () const noexcept override
			{
				return m_worldCoordinates;
			}

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::updateDeviceFromCoordinates() */
			void
			updateDeviceFromCoordinates (const Base::Math::CartesianFrame< float > & worldCoordinates, const Base::Math::Vector< 3, float > & worldVelocity) noexcept override
			{
				m_worldCoordinates = worldCoordinates;
				m_viewMatrices.updateViewCoordinates(worldCoordinates, worldVelocity);
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::onCreate() */
			[[nodiscard]]
			bool
			onCreate (Renderer & renderer) noexcept override
			{
				/* NOTE: Creation of images and image views and
				 * get them ready for the render-to-texture. */
				if ( !this->createImages(renderer) )
				{
					return false;
				}

				/* NOTE: Create a sampler for the texture to be samplable in fragment shaders.
				 * A GGX-convolved probe needs its own TRILINEAR sampler with an unclamped LOD
				 * range: the shared render-to-texture sampler honors the settings mip level
				 * (default 1), which would clamp the prefiltered chain to its first mip. */
				if ( m_GGXConvolutionRequested && this->isCubemap() )
				{
					m_sampler = renderer.getSampler("RenderToTextureConvolved", [] (Settings & /*settings*/, VkSamplerCreateInfo & createInfo) {
						createInfo.magFilter = VK_FILTER_LINEAR;
						createInfo.minFilter = VK_FILTER_LINEAR;
						createInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
						createInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
						createInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
						createInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
						createInfo.maxLod = VK_LOD_CLAMP_NONE;
					});
				}
				else
				{
					m_sampler = renderer.getSampler("RenderToTexture", [] (Settings & settings, VkSamplerCreateInfo & createInfo) {
					const auto magFilter = settings.getOrSetDefault< std::string >(GraphicsTextureMagFilteringKey, DefaultGraphicsTextureFiltering);
					const auto minFilter = settings.getOrSetDefault< std::string >(GraphicsTextureMinFilteringKey, DefaultGraphicsTextureFiltering);
					const auto mipmapMode = settings.getOrSetDefault< std::string >(GraphicsTextureMipFilteringKey, DefaultGraphicsTextureFiltering);
					const auto mipLevels = settings.getOrSetDefault< float >(GraphicsTextureMipMappingLevelsKey, DefaultGraphicsTextureMipMappingLevels);
					const auto anisotropyLevels = settings.getOrSetDefault< float >(GraphicsTextureAnisotropyLevelsKey, DefaultGraphicsTextureAnisotropy);

					//createInfo.flags = 0;
					createInfo.magFilter = magFilter == "linear" ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
					createInfo.minFilter = minFilter == "linear" ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
					createInfo.mipmapMode = mipmapMode == "linear" ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
					//createInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
					//createInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
					//createInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
					//createInfo.mipLodBias = 0.0F;
					createInfo.anisotropyEnable = anisotropyLevels > 1.0F ? VK_TRUE : VK_FALSE;
					createInfo.maxAnisotropy = anisotropyLevels;
					//createInfo.compareEnable = VK_FALSE;
					//createInfo.compareOp = VK_COMPARE_OP_ALWAYS;
					//createInfo.minLod = 0.0F;
					createInfo.maxLod = mipLevels > 0.0F ? mipLevels : VK_LOD_CLAMP_NONE;
					//createInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
					//createInfo.unnormalizedCoordinates = VK_FALSE;
					});
				}

				if ( m_sampler == nullptr )
				{
					TraceError{ClassId} << "Unable to create a sampler for the render-to-texture '" << this->id() << "' !";

					return false;
				}

				/* NOTE: Create the render pass and the framebuffer to render into the texture. */
				const auto renderPass = this->createRenderPass(renderer);

				if ( renderPass == nullptr )
				{
					return false;
				}

				if ( !this->createFramebuffer(renderPass) )
				{
					return false;
				}

				/* GGX-convolved probe: set up the convolver (scratch cascade + prefilter
				 * dispatches recorded after every render — see recordPostRenderCompute()). */
				if ( m_GGXConvolutionRequested && this->isCubemap() && m_colorImage->createInfo().mipLevels > 1 )
				{
					m_probeConvolver = std::make_unique< Compute::ProbeConvolver >();

					if ( !m_probeConvolver->create(renderer, m_colorImage) )
					{
						TraceError{ClassId} << "Unable to create the GGX probe convolver for '" << this->id() << "' — the probe will stay mirror-sharp.";

						m_probeConvolver.reset();
					}
				}

				m_isReadyForRendering = true;

				return true;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::recordPostRenderCompute() */
			void
			recordPostRenderCompute (const Vulkan::CommandBuffer & commandBuffer) noexcept override
			{
				if ( m_probeConvolver != nullptr )
				{
					m_probeConvolver->record(commandBuffer);
				}
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::onDestroy() */
			void
			onDestroy () noexcept override
			{
				m_isReadyForRendering = false;

				/* The GGX convolver (holds views on the color image — release first). */
				m_probeConvolver.reset();

				/* The main framebuffer. */
				m_framebuffer.reset();

				/* The texture sampler. */
				m_sampler.reset();

				/* The depth/stencil buffers. */
				m_stencilImageView.reset();
				m_depthImageView.reset();
				m_depthStencilImage.reset();

				/* The color buffer. */
				m_colorCubeImageView.reset();
				m_colorImageView.reset();
				m_colorImage.reset();
			}

			/**
			 * @brief Creates the images and the image views for each swap chain frame.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			createImages (const Renderer & renderer) noexcept
			{
				const auto & device = renderer.device();

				/* Color buffer. */
				if ( this->precisions().colorBits() > 0 )
				{
					/* GGX-convolved probe: allocate the prefiltered mip chain (mip 0 = native
					 * mirror render, upper mips rewritten by the convolver after each render)
					 * and the extra usages it needs (blit source for the scratch cascade,
					 * storage for the compute writes). Clamped for tiny probes. */
					const bool convolved = m_GGXConvolutionRequested && this->isCubemap();
					const auto maxMipLevels = static_cast< uint32_t >(std::bit_width(this->extent().width));
					const uint32_t colorMipLevels = convolved ? std::min(IBLTexture::PrefilteredMipLevels, maxMipLevels) : 1U;

					/* NOTE: TRANSFER_SRC is unconditional on the COLOR attachment: it is what makes
					 * the target readable back on the CPU, which both capture() and the
					 * 'dumpRenderTarget' console command need. TransferManager::downloadImage()
					 * refuses an image that does not declare it — no layout transition can stand in
					 * for a missing usage. SceneRenderTarget already carries it on every one of its
					 * color images, so the (negligible, color-only) cost is an accepted engine-wide
					 * trade. It is deliberately NOT granted to the depth image below: nothing reads
					 * that one back today, and TRANSFER_SRC is the flag that actually costs
					 * depth-compression metadata on some architectures. */
					VkImageUsageFlags colorUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;

					if ( convolved )
					{
						colorUsage |= VK_IMAGE_USAGE_STORAGE_BIT;
					}

					/* Create the image for a color buffer in video memory. */
					m_colorImage = std::make_shared< Vulkan::Image >(
						device,
						VK_IMAGE_TYPE_2D,
						Vulkan::Instance::findColorFormat(device, this->precisions()),
						this->extent(),
						colorUsage,
						this->isCubemap() ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0,
						colorMipLevels,
						this->isCubemap() ? 6 : 1
					);
					m_colorImage->setIdentifier(ClassId, this->id(), "Image");
					m_colorImage->setMemoryFamily(Vulkan::MemoryFamily::RenderTarget, ClassId);

					if ( !m_colorImage->createOnHardware() )
					{
						TraceError{ClassId} << "Unable to create an image (Color buffer) for texture '" << this->id() << "' !";

						return false;
					}

					/* Create a view to exploit the image. */
					m_colorImageView = std::make_shared< Vulkan::ImageView >(
						m_colorImage,
						/* NOTE: Here we use VK_IMAGE_VIEW_TYPE_2D_ARRAY instead
						 * of VK_IMAGE_VIEW_TYPE_CUBE when rendering to a cubemap for the multiview feature. */
						this->isCubemap() ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D,
						VkImageSubresourceRange{
							.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
							.baseMipLevel = 0,
							/* NOTE: A framebuffer attachment view must cover exactly ONE mip
							 * level — the render always writes the mirror mip 0. */
							.levelCount = 1,
							.baseArrayLayer = 0,
							.layerCount = m_colorImage->createInfo().arrayLayers
						}
					);
					m_colorImageView->setIdentifier(ClassId, this->id(), "ImageView");

					if ( !m_colorImageView->createOnHardware() )
					{
						TraceError{ClassId} << "Unable to create an image view (Color buffer) for texture '" << this->id() << "' !";

						return false;
					}

					/* NOTE: Perform an initial layout transition from UNDEFINED to SHADER_READ_ONLY_OPTIMAL.
					 * This allows the texture to be used immediately in descriptors/materials.
					 * The RenderPass will transition to COLOR_ATTACHMENT_OPTIMAL when rendering,
					 * then back to SHADER_READ_ONLY_OPTIMAL when done. */
					if ( !renderer.transferManager().transitionImageLayout(*m_colorImage, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) )
					{
						TraceError{ClassId} << "Unable to transition color image to SHADER_READ_ONLY_OPTIMAL for texture '" << this->id() << "' !";

						return false;
					}

					/* NOTE: Create a specific view for reading
					 * the cubemap in shaders according to the multiview feature. */
					if ( this->isCubemap() )
					{
						m_colorCubeImageView = std::make_shared< Vulkan::ImageView >(
							m_colorImage,
							VK_IMAGE_VIEW_TYPE_CUBE,
							VkImageSubresourceRange{
								.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
								.baseMipLevel = 0,
								.levelCount = m_colorImage->createInfo().mipLevels,
								.baseArrayLayer = 0,
								.layerCount = 6
							}
						);
						m_colorCubeImageView->setIdentifier(ClassId, this->id(), "CubeImageView");

						if ( !m_colorCubeImageView->createOnHardware() )
						{
							TraceError{ClassId} << "Unable to create a cube image view (Color buffer) for texture '" << this->id() << "' !";

							return false;
						}
					}
				}
				else
				{
					TraceError{ClassId} << "No color bits requested for texture '" << this->id() << "' !";

					return false;
				}

				/* Depth/stencil buffer (optional). */
				if ( this->precisions().depthBits() > 0 || this->precisions().stencilBits() > 0 )
				{
					/* Create the image for depth/stencil buffer in video memory. */
					m_depthStencilImage = std::make_shared< Vulkan::Image >(
						device,
						VK_IMAGE_TYPE_2D,
						Vulkan::Instance::findDepthStencilFormat(device, this->precisions()),
						this->extent(),
						VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
						0, // No special flags for depth/stencil cubemap arrays
						1, // Single mip level
						this->isCubemap() ? 6 : 1 // 6 layers for cubemap, 1 for regular 2D
					);
					m_depthStencilImage->setIdentifier(ClassId, this->id(), "DepthStencilImage");
					m_depthStencilImage->setMemoryFamily(Vulkan::MemoryFamily::RenderTarget, ClassId);

					if ( !m_depthStencilImage->createOnHardware() )
					{
						TraceError{ClassId} << "Unable to create an image (Depth/stencil buffer) for texture '" << this->id() << "' !";

						return false;
					}

					/* NOTE: Set the final image layout for being usable with a material. */
					m_depthStencilImage->setCurrentImageLayout(VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);

					/* Create a view to exploit the depth part of the image. */
					if ( this->precisions().depthBits() > 0 )
					{
						m_depthImageView = std::make_shared< Vulkan::ImageView >(
							m_depthStencilImage,
							this->isCubemap() ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D,
							VkImageSubresourceRange{
								.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
								.baseMipLevel = 0,
								.levelCount = m_depthStencilImage->createInfo().mipLevels,
								.baseArrayLayer = 0,
								.layerCount = m_depthStencilImage->createInfo().arrayLayers
							}
						);
						m_depthImageView->setIdentifier(ClassId, this->id(), "DepthImageView");

						if ( !m_depthImageView->createOnHardware() )
						{
							TraceError{ClassId} << "Unable to create an image view (Depth buffer) for texture '" << this->id() << "' !";

							return false;
						}
					}

					/* Create a view to exploit the stencil part of the image. */
					if ( this->precisions().stencilBits() > 0 )
					{
						m_stencilImageView = std::make_shared< Vulkan::ImageView >(
							m_depthStencilImage,
							this->isCubemap() ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D,
							VkImageSubresourceRange{
								.aspectMask = VK_IMAGE_ASPECT_STENCIL_BIT,
								.baseMipLevel = 0,
								.levelCount = m_depthStencilImage->createInfo().mipLevels,
								.baseArrayLayer = 0,
								.layerCount = m_depthStencilImage->createInfo().arrayLayers
							}
						);
						m_stencilImageView->setIdentifier(ClassId, this->id(), "StencilImageView");

						if ( !m_stencilImageView->createOnHardware() )
						{
							TraceError{ClassId} << "Unable to create an image view (Stencil buffer) for texture '" << this->id() << "' !";

							return false;
						}
					}
				}

				return true;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::createRenderPass() */
			[[nodiscard]]
			std::shared_ptr< Vulkan::RenderPass >
			createRenderPass (Renderer & renderer) const noexcept override
			{
				/* Create a new RenderPass for this texture render target. */
				auto renderPass = std::make_shared< Vulkan::RenderPass >(renderer.device(), 0);
				renderPass->setIdentifier(ClassId, this->id(), "RenderPass");

				/* Prepare a subPass for the render pass. */
				Vulkan::RenderSubPass subPass{VK_PIPELINE_BIND_POINT_GRAPHICS, 0};

				/* Color buffer. */
				if ( m_colorImage != nullptr )
				{
					renderPass->addAttachmentDescription(VkAttachmentDescription{
						.flags = 0,
						.format = m_colorImage->createInfo().format,
						.samples = VK_SAMPLE_COUNT_1_BIT,
						.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
						.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
						.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
						.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
						/* The image starts in SHADER_READ_ONLY_OPTIMAL (transitioned at creation),
						 * transitions to COLOR_ATTACHMENT_OPTIMAL during rendering,
						 * then back to SHADER_READ_ONLY_OPTIMAL when done. */
						.initialLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
						.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
					});

					subPass.addColorAttachment(0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
				}
				else
				{
					TraceError{ClassId} << "color depth image is not created for texture '" << this->id() << "' !";

					return nullptr;
				}

				/* Depth/Stencil buffer (optional). */
				if ( m_depthStencilImage != nullptr )
				{
					renderPass->addAttachmentDescription(VkAttachmentDescription{
						.flags = 0,
						.format = m_depthStencilImage->createInfo().format,
						.samples = VK_SAMPLE_COUNT_1_BIT,
						.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
						.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
						.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
						.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
						.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
						.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
					});

					subPass.setDepthStencilAttachment(1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
				}

				renderPass->addSubPass(subPass);

				renderPass->addSubPassDependency({
					.srcSubpass = VK_SUBPASS_EXTERNAL,
					.dstSubpass = 0,
					/* Wait for fragment shader reads from previous pass to complete... */
					.srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
					/* ...before the new pass begins to write in color. */
					.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
					/* The access to wait is a shader read. */
					.srcAccessMask = VK_ACCESS_SHADER_READ_BIT,
					/* The new access will be a "write" in an attachment. */
					.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
					/* NOT by-region: this target is sampled NON-LOCALLY by its consumers, so the
					 * whole write must complete before any read (and the whole read before any
					 * overwrite) — not merely the matching framebuffer region. Identical reasoning to
					 * IntermediateRenderTarget::createRenderPass(); see the CRITICAL note there.
					 * Metal is genuinely tile-based, so MoltenVK HONOURS the region restriction where
					 * desktop drivers quietly widen it: the symptom is oblique blocks of stale
					 * frame-N-1 content in the GPU's tile order. */
					.dependencyFlags = 0
				});

				renderPass->addSubPassDependency({
					.srcSubpass = 0,
					.dstSubpass = VK_SUBPASS_EXTERNAL,
					/* Wait until the writing in color is finished... */
					.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
					/* ...before the next pass can read the result into its fragment shader. */
					.dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
					/* The access to make visible is the writing in the attachment. */
					.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
					/* The next access will be a shader read. */
					.dstAccessMask = VK_ACCESS_SHADER_READ_BIT,
					/* NOT by-region: this target is sampled NON-LOCALLY by its consumers, so the
					 * whole write must complete before any read (and the whole read before any
					 * overwrite) — not merely the matching framebuffer region. Identical reasoning to
					 * IntermediateRenderTarget::createRenderPass(); see the CRITICAL note there.
					 * Metal is genuinely tile-based, so MoltenVK HONOURS the region restriction where
					 * desktop drivers quietly widen it: the symptom is oblique blocks of stale
					 * frame-N-1 content in the GPU's tile order. */
					.dependencyFlags = 0
				});

				/* Enable multiview for cubemap rendering (Vulkan 1.1+) */
				if ( this->isCubemap() )
				{
					renderPass->enableMultiview();
				}

				if ( !renderPass->createOnHardware() )
				{
					TraceError{ClassId} << "Unable to create the render pass for texture '" << this->id() << "' !";

					return nullptr;
				}

				return renderPass;
			}

			/**
			 * @brief Creates the framebuffer.
			 * @param renderPass A reference to the render pass smart pointer.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			createFramebuffer (const std::shared_ptr< Vulkan::RenderPass > & renderPass) noexcept
			{
				m_framebuffer = std::make_shared< Vulkan::Framebuffer >(renderPass, this->extent());
				m_framebuffer->setIdentifier(ClassId, this->id(), "Framebuffer");

				/* Attach the color buffer. */
				if ( m_colorImageView != nullptr )
				{
					m_framebuffer->addAttachment(m_colorImageView->handle());
				}
				else
				{
					TraceError{ClassId} << "The color image view is not created for texture '" << this->id() << "' !";

					return false;
				}

				/* Attach the depth buffer, if present. */
				if ( m_depthImageView != nullptr )
				{
					m_framebuffer->addAttachment(m_depthImageView->handle());
				}
				else if constexpr ( IsDebug )
				{
					if ( this->precisions().depthBits() > 0 )
					{
						TraceError{ClassId} << "The depth image view is not created for texture '" << this->id() << "', but was requested !";

						return false;
					}
				}

				/* Attach the stencil buffer, if present. */
				if ( m_stencilImageView != nullptr )
				{
					m_framebuffer->addAttachment(m_stencilImageView->handle());
				}
				else if constexpr ( IsDebug )
				{
					if ( this->precisions().stencilBits() > 0 )
					{
						TraceError{ClassId} << "The stencil image view is not created for texture '" << this->id() << "', but was requested !";

						return false;
					}
				}

				if ( !m_framebuffer->createOnHardware() )
				{
					TraceError{ClassId} << "Unable to create the framebuffer for texture '" << this->id() << "' !";

					return false;
				}

				return true;
			}

			std::shared_ptr< Vulkan::Image > m_colorImage;
			std::shared_ptr< Vulkan::ImageView > m_colorImageView; /* NOTE: In 2D mode, this is used for rendering AND sampling. In cubemap mode, this is used only for rendering. */
			std::shared_ptr< Vulkan::ImageView > m_colorCubeImageView; /* NOTE: In cubemap mode, this is used for sampling. */
			std::shared_ptr< Vulkan::Image > m_depthStencilImage;
			std::shared_ptr< Vulkan::ImageView > m_depthImageView;
			std::shared_ptr< Vulkan::ImageView > m_stencilImageView;
			std::shared_ptr< Vulkan::Sampler > m_sampler;
			std::shared_ptr< Vulkan::Framebuffer > m_framebuffer;
			/** @brief GGX prefilter of the upper mips after every render (cubemap probes). */
			std::unique_ptr< Compute::ProbeConvolver > m_probeConvolver;
			view_matrices_t m_viewMatrices{ViewDepthConvention};
			Base::Math::CartesianFrame< float > m_worldCoordinates;
			bool m_isReadyForRendering{false};
			bool m_GGXConvolutionRequested{false};
	};
}
