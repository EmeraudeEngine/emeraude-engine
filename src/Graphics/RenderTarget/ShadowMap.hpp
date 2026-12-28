/*
 * src/Graphics/RenderTarget/ShadowMap.hpp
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
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "Vulkan/TextureInterface.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"

/* Local inclusions for usages. */
#include "BlobTrait.hpp"
#include "Graphics/DepthConvention.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/Types.hpp"
#include "Graphics/ViewMatricesCascadedUBO.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Scenes/AVConsole/Types.hpp"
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
namespace EmEn
{
	class Settings;
}

namespace EmEn::Graphics
{
	class ViewMatrices2DUBO;
	class ViewMatrices3DUBO;
	class ViewMatricesInterface;
}

namespace EmEn::Graphics::RenderTarget
{
	constexpr auto Bias{0.5F};

	/* NOTE: This matrix transforms from clip space to texture coordinates.
	 * For x and y: [-1, 1] → [0, 1] using scale 0.5 and bias 0.5.
	 * For z: identity since Vulkan projection already outputs [0, 1].
	 *
	 * Column-major storage (OpenGL/Vulkan convention):
	 * The matrix performs: x' = 0.5*x + 0.5, y' = 0.5*y + 0.5, z' = z, w' = w
	 * Translation (0.5, 0.5, 0) goes in column 3. */
	constexpr Base::Math::Matrix< 4, float > ScaleBiasMatrix{{
		Bias, 0.0F, 0.0F, 0.0F,  /* Column 0: scale X */
		0.0F, Bias, 0.0F, 0.0F,  /* Column 1: scale Y */
		0.0F, 0.0F, 1.0F, 0.0F,  /* Column 2: Z passthrough */
		Bias, Bias, 0.0F, 1.0F   /* Column 3: translation + w=1 */
	}};

	/* Type trait helpers for view matrix type detection. */
	template< typename T >
	static constexpr bool Is2DViewMatrix = std::is_same_v< T, ViewMatrices2DUBO >;

	template< typename T >
	static constexpr bool IsCubemapViewMatrix = std::is_same_v< T, ViewMatrices3DUBO >;

	template< typename T >
	static constexpr bool IsCascadedViewMatrix = std::is_same_v< T, ViewMatricesCascadedUBO >;

	/**
	 * @brief The shadow map template to handle 2D, cubemap and cascaded render targets.
	 * @tparam view_matrices_t The type of matrix interface (ViewMatrices2DUBO, ViewMatrices3DUBO, or ViewMatricesCascadedUBO).
	 * @extends EmEn::Vulkan::TextureInterface This is a texture.
	 * @extends EmEn::Graphics::RenderTarget::Abstract This is a render target.
	 */
	template< typename view_matrices_t >
	requires (std::is_base_of_v< ViewMatricesInterface, view_matrices_t >)
	class ShadowMap final : public Vulkan::TextureInterface, public Abstract
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ShadowMap"};

			/**
			 * @brief Constructs a 2D shadow map.
			 * @param deviceName A reference to a string.
			 * @param resolution The shadow map resolution.
			 * @param viewDistance The max viewable distance in meters.
			 * @param isOrthographicProjection Set orthographic projection instead of perspective.
			 */
			ShadowMap (const std::string & deviceName, uint32_t resolution, float viewDistance, bool isOrthographicProjection) noexcept
				requires (Is2DViewMatrix< view_matrices_t >)
				: Abstract {
					deviceName,
					{0U, 0U, 0U, 0U, 32U, 0U, 1U},
					{resolution, resolution, 1},
					viewDistance,
					RenderTargetType::ShadowMap,
					Scenes::AVConsole::ConnexionType::Input,
					isOrthographicProjection,
					true
				},
				m_viewMatrices{ShadowMapDepthConvention}
			{
				/* Continuous by default: a light that renders its map only once switches it to on-demand
				 * (AbstractLightEmitter::setShadowMapRenderedOnce()). */
				this->setAutomaticRenderingState(true);
			}

			/**
			 * @brief Constructs a shadow cubemap.
			 * @param deviceName A reference to a string.
			 * @param resolution The shadow map resolution.
			 * @param viewDistance The max viewable distance in meters.
			 */
			ShadowMap (const std::string & deviceName, uint32_t resolution, float viewDistance) noexcept
				requires (IsCubemapViewMatrix< view_matrices_t >)
				: Abstract{
					deviceName,
					{0U, 0U, 0U, 0U, 32U, 0U, 1U},
					{resolution, resolution, 1},
					viewDistance,
					RenderTargetType::ShadowCubemap,
					Scenes::AVConsole::ConnexionType::Input,
					false,
					true
				},
				m_viewMatrices{ShadowMapDepthConvention}
			{
				/* Continuous by default: a light that renders its map only once switches it to on-demand
				 * (AbstractLightEmitter::setShadowMapRenderedOnce()). */
				this->setAutomaticRenderingState(true);
			}

			/**
			 * @brief Constructs a cascaded shadow map.
			 * @param deviceName A reference to a string.
			 * @param resolution The shadow map resolution (same for all cascades).
			 * @param viewDistance The max viewable distance in meters.
			 * @param cascadeCount The number of cascades (1-4).
			 * @param lambda The split factor (0 = linear, 1 = logarithmic, 0.5 = balanced).
			 */
			ShadowMap (const std::string & deviceName, uint32_t resolution, float viewDistance, uint32_t cascadeCount = MaxCascadeCount, float lambda = DefaultCascadeLambda) noexcept
				requires (IsCascadedViewMatrix< view_matrices_t >)
				: Abstract{
					deviceName,
					{0U, 0U, 0U, 0U, 32U, 0U, 1U},
					{resolution, resolution, 1},
					viewDistance,
					RenderTargetType::ShadowMap,
					Scenes::AVConsole::ConnexionType::Input,
					true, /* Orthographic projection for directional lights. */
					true
				},
				m_viewMatrices{cascadeCount, lambda},
				m_cascadeCount{std::clamp(cascadeCount, 1U, MaxCascadeCount)}
			{
				/* Continuous by default: a light that renders its map only once switches it to on-demand
				 * (AbstractLightEmitter::setShadowMapRenderedOnce()). */
				this->setAutomaticRenderingState(true);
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
					if ( m_depthImage == nullptr || !m_depthImage->isCreated() )
					{
						return false;
					}

					if ( m_depthImageView == nullptr || !m_depthImageView->isCreated() )
					{
						return false;
					}

					if constexpr ( IsCubemapViewMatrix< view_matrices_t > )
					{
						if ( m_depthCubeImageView == nullptr || !m_depthCubeImageView->isCreated() )
						{
							return false;
						}
					}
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
				if constexpr ( IsCubemapViewMatrix< view_matrices_t > )
				{
					return Vulkan::TextureType::TextureCube;
				}
				else if constexpr ( IsCascadedViewMatrix< view_matrices_t > )
				{
					return Vulkan::TextureType::Texture2DArray;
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
				if constexpr ( IsCubemapViewMatrix< view_matrices_t > )
				{
					return 3;
				}
				else
				{
					return 2; /* 2D and 2D array are still 2D sampling. */
				}
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::isCubemapTexture() const noexcept */
			[[nodiscard]]
			bool
			isCubemapTexture () const noexcept override
			{
				return IsCubemapViewMatrix< view_matrices_t >;
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::image() const noexcept */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image >
			image () const noexcept override
			{
				return m_depthImage;
			}

			/** @copydoc EmEn::Vulkan::TextureInterface::imageView() const noexcept */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ImageView >
			imageView () const noexcept override
			{
				/* NOTE: As a texture request, we give the right image view for sampling.
				 * - 2D: Use m_depthImageView (VK_IMAGE_VIEW_TYPE_2D)
				 * - Cubemap: Use m_depthCubeImageView (VK_IMAGE_VIEW_TYPE_CUBE)
				 * - Cascade: Use m_depthImageView (VK_IMAGE_VIEW_TYPE_2D_ARRAY) */
				if constexpr ( IsCubemapViewMatrix< view_matrices_t > )
				{
					return m_depthCubeImageView;
				}
				else
				{
					return m_depthImageView;
				}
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
				return IsCubemapViewMatrix< view_matrices_t >;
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
				if constexpr ( IsCubemapViewMatrix< view_matrices_t > )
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
				return IsCubemapViewMatrix< view_matrices_t >;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::isCascadedShadowMap() */
			[[nodiscard]]
			bool
			isCascadedShadowMap () const noexcept override
			{
				return IsCascadedViewMatrix< view_matrices_t >;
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
				return Scenes::AVConsole::VideoType::ShadowMap;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::framebuffer() const */
			[[nodiscard]]
			const Vulkan::Framebuffer *
			framebuffer () const noexcept override
			{
				return m_framebuffer.get();
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::layerPassCount() const */
			[[nodiscard]]
			uint32_t
			layerPassCount () const noexcept override
			{
				if constexpr ( IsCascadedViewMatrix< view_matrices_t > )
				{
					return m_cascadeCount;
				}
				else
				{
					return 1;
				}
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::layerFramebuffer(uint32_t) const */
			[[nodiscard]]
			const Vulkan::Framebuffer *
			layerFramebuffer (uint32_t layerPass) const noexcept override
			{
				if constexpr ( IsCascadedViewMatrix< view_matrices_t > )
				{
					if ( layerPass >= m_cascadeCount )
					{
						Tracer::error(ClassId, "Cascade pass index overflow !");

						return nullptr;
					}

					return m_cascadeFramebuffers[layerPass].get();
				}
				else
				{
					return m_framebuffer.get();
				}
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
			capture (Vulkan::TransferManager & transferManager, uint32_t layerIndex, bool /*keepAlpha*/, bool /*withDepthBuffer*/, bool /*withStencilBuffer*/, std::array< Base::PixelFactory::Pixmap< uint8_t >, 3 > & result) const noexcept override
			{
				/* Validate layer index. */
				uint32_t maxLayers = 1;

				if constexpr ( IsCubemapViewMatrix< view_matrices_t > )
				{
					maxLayers = 6;
				}
				else if constexpr ( IsCascadedViewMatrix< view_matrices_t > )
				{
					maxLayers = m_cascadeCount;
				}

				if ( layerIndex >= maxLayers )
				{
					if ( maxLayers == 1 )
					{
						TraceWarning{ClassId} << "Single-layer shadow map does not support layer " << layerIndex << ". Using layer 0 instead for shadow map '" << this->id() << "'.";

						layerIndex = 0;
					}
					else
					{
						TraceError{ClassId} << "Invalid layer index " << layerIndex << " (max: " << maxLayers - 1 << ") for shadow map '" << this->id() << "' !";

						return false;
					}
				}

				/* NOTE: ShadowMaps don't have color buffers - result[0] remains empty. */

				/* NOTE: Shadow maps are depth-only. We always capture depth regardless of withDepthBuffer flag.
				 * The depth data goes into result[1] to maintain consistency with the capture() interface. */
				if ( m_depthImage != nullptr && m_depthImage->isCreated() )
				{
					if ( !transferManager.downloadImage(*m_depthImage, layerIndex, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_DEPTH_BIT, result[1]) )
					{
						TraceWarning{ClassId} << "Failed to capture depth buffer for shadow map '" << this->id() << "' !";
					}
				}

				/* NOTE: Stencil is never used for shadow mapping, ignore withStencilBuffer flag. */

				return true;
			}

			/* Cascade-specific methods (only available for cascaded shadow maps). */

			/**
			 * @brief Returns the number of cascades.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			cascadeCount () const noexcept
				requires (IsCascadedViewMatrix< view_matrices_t >)
			{
				return m_cascadeCount;
			}

			/**
			 * @brief Returns the image view for a specific cascade layer.
			 * @param cascadeIndex The cascade index (0 to cascadeCount-1).
			 * @return std::shared_ptr< Vulkan::ImageView >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ImageView >
			cascadeImageView (size_t cascadeIndex) const noexcept
				requires (IsCascadedViewMatrix< view_matrices_t >)
			{
				if ( cascadeIndex >= m_cascadeCount )
				{
					Tracer::error(ClassId, "Cascade index overflow !");

					cascadeIndex = 0;
				}

				return m_perCascadeImageViews[cascadeIndex];
			}

			/**
			 * @brief Returns the cascaded view matrices.
			 * @return ViewMatricesCascadedUBO &
			 */
			[[nodiscard]]
			ViewMatricesCascadedUBO &
			cascadedViewMatrices () noexcept
				requires (IsCascadedViewMatrix< view_matrices_t >)
			{
				return m_viewMatrices;
			}

			/**
			 * @brief Returns the cascaded view matrices (const).
			 * @return const ViewMatricesCascadedUBO &
			 */
			[[nodiscard]]
			const ViewMatricesCascadedUBO &
			cascadedViewMatrices () const noexcept
				requires (IsCascadedViewMatrix< view_matrices_t >)
			{
				return m_viewMatrices;
			}

		private:

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::updateVideoDeviceProperties() */
			void
			updateVideoDeviceProperties (float fovOrNear, float distanceOrFar, bool isOrthographicProjection) noexcept override
			{
				if constexpr ( IsCascadedViewMatrix< view_matrices_t > )
				{
					if ( !isOrthographicProjection )
					{
						TraceWarning{ClassId} << "CSM '" << this->id() << "' requires orthographic projection !";

						return;
					}
				}
				else
				{
					if ( this->isOrthographicProjection() != isOrthographicProjection )
					{
						TraceWarning{ClassId} << "The shadow map '" << this->id() << "' don't use the correct projection type !";

						return;
					}
				}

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
				if ( !this->createImages(renderer) )
				{
					return false;
				}

				/* Create a sampler for the texture. */
				m_sampler = renderer.getSampler("ShadowMap", [] (Settings &, VkSamplerCreateInfo & createInfo) {
					//createInfo.flags = 0;
					createInfo.magFilter = VK_FILTER_LINEAR;
					createInfo.minFilter = VK_FILTER_LINEAR;
					createInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
					/* NOTE: Use CLAMP_TO_BORDER so that sampling outside the shadow map
					 * returns borderColor (white = no shadow) instead of edge pixels. */
					createInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
					createInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
					createInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
					//createInfo.mipLodBias = 0.0F;
					//createInfo.anisotropyEnable = VK_FALSE;
					//createInfo.maxAnisotropy = 1.0F;
					//createInfo.maxAnisotropy = 1.0F;
					/* NOTE: Cubemap doesn't use compare (manual sampling). */
					if constexpr ( IsCubemapViewMatrix< view_matrices_t > )
					{
						createInfo.compareEnable = VK_FALSE;
						createInfo.compareOp = VK_COMPARE_OP_ALWAYS;
					}
					else
					{
						createInfo.compareEnable = VK_TRUE;
						createInfo.compareOp = nearestDepthCompareOp(ShadowMapDepthConvention);
					}
					createInfo.minLod = 0.0F;
					createInfo.maxLod = 1.0F;
					createInfo.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
					//createInfo.unnormalizedCoordinates = VK_FALSE;
				});

				if ( m_sampler == nullptr )
				{
					TraceError{ClassId} << "Unable to create a sampler for the shadow map '" << this->id() << "' !";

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

				m_isReadyForRendering = true;

				return true;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::onDestroy() */
			void
			onDestroy () noexcept override
			{
				m_isReadyForRendering = false;

				/* The main framebuffer, and the per-cascade ones (cascade only). */
				m_framebuffer.reset();

				if constexpr ( IsCascadedViewMatrix< view_matrices_t > )
				{
					for ( auto & framebuffer : m_cascadeFramebuffers )
					{
						framebuffer.reset();
					}
				}

				/* The texture sampler. */
				m_sampler.reset();

				/* Per-cascade image views (cascade only). */
				if constexpr ( IsCascadedViewMatrix< view_matrices_t > )
				{
					for ( auto & view : m_perCascadeImageViews )
					{
						view.reset();
					}
				}

				/* The depth/stencil buffers. */
				m_depthCubeImageView.reset();
				m_depthImageView.reset();
				m_depthImage.reset();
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

				/* The debug color buffer (optional). */
				if ( this->precisions().colorBits() > 0 )
				{
					TraceWarning{ClassId} << "Color bits requested for shadow map '" << this->id() << "', ignoring ...";
				}

				/* The depth buffer.
				 * NOTE: Stencil buffer is useless here! */
				if ( this->precisions().depthBits() > 0 )
				{
					/* Calculate layer count based on shadow map type. */
					uint32_t layerCount = 1;
					VkImageCreateFlags flags = 0;

					if constexpr ( IsCubemapViewMatrix< view_matrices_t > )
					{
						layerCount = 6;
						flags = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
					}
					else if constexpr ( IsCascadedViewMatrix< view_matrices_t > )
					{
						layerCount = m_cascadeCount;
					}

					/* NOTE: TRANSFER_DST is NOT optional here, it is what the initial
					 * clearDepthImage() below requires. Dropping it makes every barrier and
					 * the clear itself invalid (VUID-VkImageMemoryBarrier-oldLayout-01213,
					 * VUID-vkCmdClearDepthStencilImage-pRanges-02659/02660), the image never
					 * leaves VK_IMAGE_LAYOUT_UNDEFINED, and the shadow pass submit is then
					 * rejected on EVERY frame (VUID-vkCmdDraw-None-09600). Drivers let that
					 * slide silently when the validation layers are off. */
					VkImageUsageFlags usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;

					/* NOTE: TRANSFER_SRC, which makes the depth readable back (the dumpRenderTarget console command), is
					 * granted ONLY to a run launched with --enable-depth-readback: it is the usage that can cost a depth
					 * image its compression on some architectures (owner decision 2026-11-14). */
					if ( renderer.isDepthReadbackEnabled() )
					{
						usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
					}

					m_depthImage = std::make_shared< Vulkan::Image >(
						device,
						VK_IMAGE_TYPE_2D,
						Vulkan::Instance::findDepthStencilFormat(device, this->precisions()), /* Should be VK_FORMAT_D32_SFLOAT or VK_FORMAT_D16_UNORM */
						this->extent(),
						usage,
						flags,
						1,
						layerCount
					);
					m_depthImage->setIdentifier(ClassId, this->id(), "Image");
					m_depthImage->setMemoryFamily(Vulkan::MemoryFamily::ShadowMap, ClassId);

					if ( !m_depthImage->createOnHardware() )
					{
						TraceError{ClassId} << "Unable to create an image (Depth buffer) for shadow map '" << this->id() << "' !";

						return false;
					}

					/* NOTE: Bring the fresh image to DEPTH_STENCIL_READ_ONLY_OPTIMAL so the shadow map
					 * can be used immediately in descriptors/samplers. The RenderPass then flips to
					 * DEPTH_STENCIL_ATTACHMENT_OPTIMAL while rendering and back when done.
					 *
					 * ⚠️ CLEAR IT TO 1.0 ON THE WAY, exactly as DummyShadowTexture does. The
					 * descriptor set is written as soon as the light is created, while the first
					 * shadow pass only runs on the next rendered frame: a light pass in between
					 * samples whatever the allocation happens to hold. Transitioning alone leaves
					 * that content UNDEFINED, and undefined depth below the receiver's reference
					 * reads as SHADOW — a one-frame black flash on scene load, invisible in a
					 * screenshot and impossible to attribute later. 1.0 is the far plane, i.e. the
					 * "nothing occludes" value, and clearDepthImage() covers every array layer, so
					 * cascades and cubemap faces are all initialised. */
					const auto & transferManager = renderer.transferManager();

					if ( !transferManager.transitionImageLayout(*m_depthImage, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) )
					{
						TraceError{ClassId} << "Unable to transition depth image to TRANSFER_DST_OPTIMAL for shadow map '" << this->id() << "' !";

						return false;
					}

					if ( !transferManager.clearDepthImage(*m_depthImage, farPlaneDepth(ShadowMapDepthConvention)) )
					{
						TraceError{ClassId} << "Unable to clear the depth image for shadow map '" << this->id() << "' !";

						return false;
					}

					if ( !transferManager.transitionImageLayout(*m_depthImage, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL) )
					{
						TraceError{ClassId} << "Unable to transition depth image to DEPTH_STENCIL_READ_ONLY_OPTIMAL for shadow map '" << this->id() << "' !";

						return false;
					}

					/* Create the main image view for rendering.
					 * - 2D: VK_IMAGE_VIEW_TYPE_2D
					 * - Cubemap: VK_IMAGE_VIEW_TYPE_2D_ARRAY (for multiview rendering)
					 * - Cascade: VK_IMAGE_VIEW_TYPE_2D_ARRAY (for sampling; each cascade renders through its own 2D view) */
					VkImageViewType viewType = VK_IMAGE_VIEW_TYPE_2D;

					if constexpr ( IsCubemapViewMatrix< view_matrices_t > || IsCascadedViewMatrix< view_matrices_t > )
					{
						viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
					}

					m_depthImageView = std::make_shared< Vulkan::ImageView >(
						m_depthImage,
						viewType,
						VkImageSubresourceRange{
							.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
							.baseMipLevel = 0,
							.levelCount = m_depthImage->createInfo().mipLevels, /* Must be 1 */
							.baseArrayLayer = 0,
							.layerCount = layerCount
						}
					);
					m_depthImageView->setIdentifier(ClassId, this->id(), "ImageView");

					if ( !m_depthImageView->createOnHardware() )
					{
						TraceError{ClassId} << "Unable to create an image view (Depth buffer) for shadow map '" << this->id() << "' !";

						return false;
					}

					/* NOTE: Create a specific view for reading the cubemap in shaders (cubemap only). */
					if constexpr ( IsCubemapViewMatrix< view_matrices_t > )
					{
						m_depthCubeImageView = std::make_shared< Vulkan::ImageView >(
							m_depthImage,
							VK_IMAGE_VIEW_TYPE_CUBE,
							VkImageSubresourceRange{
								.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
								.baseMipLevel = 0,
								.levelCount = m_depthImage->createInfo().mipLevels, /* Must be 1 */
								.baseArrayLayer = 0,
								.layerCount = 6
							}
						);
						m_depthCubeImageView->setIdentifier(ClassId, this->id(), "CubeImageView");

						if ( !m_depthCubeImageView->createOnHardware() )
						{
							TraceError{ClassId} << "Unable to create a cube image view (Depth buffer) for shadow map '" << this->id() << "' !";

							return false;
						}
					}

					/* Create per-cascade image views for rendering to individual layers (cascade only). */
					if constexpr ( IsCascadedViewMatrix< view_matrices_t > )
					{
						for ( uint32_t i = 0; i < m_cascadeCount; ++i )
						{
							m_perCascadeImageViews[i] = std::make_shared< Vulkan::ImageView >(
								m_depthImage,
								VK_IMAGE_VIEW_TYPE_2D,
								VkImageSubresourceRange{
									.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
									.baseMipLevel = 0,
									.levelCount = 1,
									.baseArrayLayer = i,
									.layerCount = 1
								}
							);
							m_perCascadeImageViews[i]->setIdentifier(ClassId, this->id(), ("CascadeImageView" + std::to_string(i)).c_str());

							if ( !m_perCascadeImageViews[i]->createOnHardware() )
							{
								TraceError{ClassId} << "Unable to create the image view for cascade " << i << " of shadow map '" << this->id() << "' !";

								return false;
							}
						}
					}
				}
				else
				{
					TraceError{ClassId} << "No depth bits requested for shadow map '" << this->id() << "' !";

					return false;
				}

				if ( this->precisions().stencilBits() > 0 )
				{
					TraceWarning{ClassId} << "Stencil bits requested for shadow map '" << this->id() << "'. Ignoring ...";
				}

				return true;
			}

			/** @copydoc EmEn::Graphics::RenderTarget::Abstract::createRenderPass() */
			[[nodiscard]]
			std::shared_ptr< Vulkan::RenderPass >
			createRenderPass (Renderer & renderer) const noexcept override
			{
				/* Create a new RenderPass for this shadow map render target. */
				auto renderPass = std::make_shared< Vulkan::RenderPass >(renderer.device(), 0);
				renderPass->setIdentifier(ClassId, this->id(), "RenderPass");

				/* Prepare a subpass for the render pass. */
				Vulkan::RenderSubPass subPass{VK_PIPELINE_BIND_POINT_GRAPHICS, 0};

				/* Depth/Stencil buffer. */
				if ( m_depthImage != nullptr )
				{
					/* The image starts in DEPTH_STENCIL_READ_ONLY_OPTIMAL (transitioned at creation),
					 * transitions to DEPTH_STENCIL_ATTACHMENT_OPTIMAL during rendering,
					 * then back to DEPTH_STENCIL_READ_ONLY_OPTIMAL when done. */
					renderPass->addAttachmentDescription(VkAttachmentDescription{
						.flags = 0,
						.format = m_depthImage->createInfo().format,
						.samples = VK_SAMPLE_COUNT_1_BIT,
						.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
						.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
						.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
						.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
						.initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,
						.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL
					});

					subPass.setDepthStencilAttachment(0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
				}
				else
				{
					TraceError{ClassId} << "The depth image is not created for shadow map '" << this->id() << "' !";

					return nullptr;
				}

				renderPass->addSubPass(subPass);

				renderPass->addSubPassDependency({
					.srcSubpass = VK_SUBPASS_EXTERNAL,
					.dstSubpass = 0,
					/* Compute too: the grid of the air reads the cascades (Graphics::AirGrid). */
					.srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
					.dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
					.srcAccessMask = VK_ACCESS_SHADER_READ_BIT,
					.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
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
					.srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
					.dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
					.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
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

				/* Enable multiview for cubemap rendering (Vulkan 1.1+).
				 * ⚠️⚠️ NOT for the cascades any more (2026-09-24): a multiview pass broadcasts every draw to
				 * every view, so each caster was rasterised into ALL the cascades — measured on `terrain`, the
				 * 74 M caster triangles four times over, 57.8 ms of GPU against 15.1 ms for one classic map.
				 * Each cascade now renders in its own single-view pass into its own layer
				 * (m_cascadeFramebuffers) with a caster list culled to it. */
				if constexpr ( IsCubemapViewMatrix< view_matrices_t > )
				{
					renderPass->enableMultiview();
				}

				if ( !renderPass->createOnHardware() )
				{
					TraceError{ClassId} << "Unable to create the render pass for shadow map '" << this->id() << "' !";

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
				/* One single-layer framebuffer per cascade, all on the same render pass. The first one is also
				 * the target's framebuffer(): what a pipeline is built against. */
				if constexpr ( IsCascadedViewMatrix< view_matrices_t > )
				{
					const VkExtent2D extent2D{this->extent().width, this->extent().height};

					for ( uint32_t cascadeIndex = 0; cascadeIndex < m_cascadeCount; ++cascadeIndex )
					{
						if ( m_perCascadeImageViews[cascadeIndex] == nullptr )
						{
							TraceError{ClassId} << "The image view of cascade " << cascadeIndex << " is not created for shadow map '" << this->id() << "' !";

							return false;
						}

						auto framebuffer = std::make_shared< Vulkan::Framebuffer >(renderPass, extent2D, 1);
						framebuffer->setIdentifier(ClassId, this->id(), ("CascadeFramebuffer" + std::to_string(cascadeIndex)).c_str());
						framebuffer->addAttachment(m_perCascadeImageViews[cascadeIndex]->handle());

						if ( !framebuffer->createOnHardware() )
						{
							TraceError{ClassId} << "Unable to create the framebuffer of cascade " << cascadeIndex << " for shadow map '" << this->id() << "' !";

							return false;
						}

						m_cascadeFramebuffers[cascadeIndex] = std::move(framebuffer);
					}

					m_framebuffer = m_cascadeFramebuffers[0];

					return true;
				}
				else
				{
					/* NOTE: An 'else', not a fall-through after the cascade branch: in a cascaded instantiation the
					 * code below would be unreachable (MSVC C4702). */

					/* Prepare the framebuffer.
					 * NOTE: When using multiview (a cubemap), framebuffer layers = 1.
					 * The render pass multiview extension handles rendering to multiple array layers. */
					if constexpr ( IsCubemapViewMatrix< view_matrices_t > )
					{
						const VkExtent2D extent2D{this->extent().width, this->extent().height};
						m_framebuffer = std::make_shared< Vulkan::Framebuffer >(renderPass, extent2D, 1);
					}
					else
					{
						m_framebuffer = std::make_shared< Vulkan::Framebuffer >(renderPass, this->extent());
					}
					m_framebuffer->setIdentifier(ClassId, this->id(), "Framebuffer");

					/* Attach the depth buffer. */
					if ( m_depthImageView != nullptr )
					{
						m_framebuffer->addAttachment(m_depthImageView->handle());
					}
					else
					{
						TraceError{ClassId} << "The depth image view is not created for shadow map '" << this->id() << "' !";

						return false;
					}

					if ( !m_framebuffer->createOnHardware() )
					{
						TraceError{ClassId} << "Unable to create the framebuffer for shadow map '" << this->id() << "' !";

						return false;
					}

					return true;
				}
			}

			std::shared_ptr< Vulkan::Image > m_depthImage;
			std::shared_ptr< Vulkan::ImageView > m_depthImageView; /* NOTE: In 2D mode, this is used for rendering AND sampling. In cubemap mode, this is used for rendering; in cascade mode, for sampling (each cascade renders through its own view). */
			std::shared_ptr< Vulkan::ImageView > m_depthCubeImageView; /* NOTE: In cubemap mode, this is used for sampling. */
			std::array< std::shared_ptr< Vulkan::ImageView >, MaxCascadeCount > m_perCascadeImageViews{}; /* NOTE: In cascade mode, the attachment of each cascade's framebuffer. */
			std::shared_ptr< Vulkan::Sampler > m_sampler;
			std::shared_ptr< Vulkan::Framebuffer > m_framebuffer; /* NOTE: In cascade mode, the first cascade's (what pipelines are built against). */
			std::array< std::shared_ptr< Vulkan::Framebuffer >, MaxCascadeCount > m_cascadeFramebuffers{}; /* NOTE: In cascade mode, one single-view pass per cascade. */
			view_matrices_t m_viewMatrices;
			Base::Math::CartesianFrame< float > m_worldCoordinates;
			uint32_t m_cascadeCount{MaxCascadeCount};
			bool m_isReadyForRendering{false};
	};
}
