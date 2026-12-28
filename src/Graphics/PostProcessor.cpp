/*
 * src/Graphics/PostProcessor.cpp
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

#include "PostProcessor.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstddef> // IWYU pragma: keep (std::size_t: <cstdint> provides it with libstdc++ only)
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <span>
#include <stop_token>
#include <string>
#include <utility>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "CombinePass.hpp"
#include "DenoisePass.hpp"
#include "Effects/Camera/ToneMapping.hpp"
#include "Effects/Shared/ViewReconstructionGLSL.hpp"
#include "FrameView.hpp"
#include "Geometry/IndexedVertexResource.hpp"
#include "GrabPass.hpp"
#include "Graphics/DepthConvention.hpp"
#include "Graphics/DirectPostProcessEffect.hpp"
#include "Graphics/EffectSlot.hpp"
#include "Graphics/Geometry/Types.hpp"
#include "Graphics/IntermediateRenderTarget.hpp"
#include "Graphics/MergedPostProcessEffect.hpp"
#include "Graphics/RayTracing.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/SeaSurfaceWaves.hpp"
#include "IndirectPostProcessEffect.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"
#include "OverflowCensus.hpp"
#include "PostProcessStack.hpp"
#include "PrimaryServices.hpp"
#include "Renderer.hpp"
#include "Resources/Manager.hpp"
#include "Saphir/Generator/PostProcessing.hpp"
#include "Saphir/Program.hpp"
#include "SceneRenderTarget.hpp"
#include "Scenes/Component/Camera.hpp"
#include "Scenes/LightSet.hpp"
#include "Scenes/SeaLevelInterface.hpp"
#include "SeaImmersion.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "ShaderEffect.hpp"
#include "ShaderEffectResource.hpp"
#include "StaticVector.hpp"
#include "ThreadPool.hpp"
#include "Tracer.hpp"
#include "VertexFactory/ShapeGenerator.hpp"
#include "ViewMatricesInterface.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/DeferredDestructor.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/GPUProfiler.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/MemoryRegion.hpp"
#include "Vulkan/PipelineLayout.hpp"
#include "Vulkan/Sync/ImageMemoryBarrier.hpp"
#include "Vulkan/TextureInterface.hpp"
#include "Vulkan/UniformBufferObject.hpp"

namespace
{
	/**
	 * @brief Lightweight adapter exposing a GrabPass's depth resources as a TextureInterface.
	 * @note Stack-allocated in executeIndirectPostProcessEffects(); lives for the duration of the chain.
	 */
	class GrabPassDepthAdapter final : public EmEn::Vulkan::TextureInterface
	{
		public:

			explicit
			GrabPassDepthAdapter (const EmEn::Graphics::GrabPass & grabPass) noexcept
				: m_grabPass{grabPass}
			{

			}

			[[nodiscard]]
			bool
			isCreated () const noexcept override
			{
				return m_grabPass.hasDepth();
			}

			[[nodiscard]]
			EmEn::Vulkan::TextureType
			type () const noexcept override
			{
				return EmEn::Vulkan::TextureType::Texture2D;
			}

			[[nodiscard]]
			uint32_t
			dimensions () const noexcept override
			{
				return 2;
			}

			[[nodiscard]]
			bool
			isCubemapTexture () const noexcept override
			{
				return false;
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::Image >
			image () const noexcept override
			{
				return m_grabPass.depthImage();
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::ImageView >
			imageView () const noexcept override
			{
				return m_grabPass.depthImageView();
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::Sampler >
			sampler () const noexcept override
			{
				return m_grabPass.depthSampler();
			}

			[[nodiscard]]
			bool
			request3DTextureCoordinates () const noexcept override
			{
				return false;
			}

		private:

			const EmEn::Graphics::GrabPass & m_grabPass;
	};

	/**
	 * @brief Lightweight adapter exposing a GrabPass's normals resources as a TextureInterface.
	 * @note Stack-allocated in executeIndirectPostProcessEffects(); lives for the duration of the chain.
	 */
	class GrabPassNormalsAdapter final : public EmEn::Vulkan::TextureInterface
	{
		public:

			explicit
			GrabPassNormalsAdapter (const EmEn::Graphics::GrabPass & grabPass) noexcept
				: m_grabPass{grabPass}
			{

			}

			[[nodiscard]]
			bool
			isCreated () const noexcept override
			{
				return m_grabPass.hasNormals();
			}

			[[nodiscard]]
			EmEn::Vulkan::TextureType
			type () const noexcept override
			{
				return EmEn::Vulkan::TextureType::Texture2D;
			}

			[[nodiscard]]
			uint32_t
			dimensions () const noexcept override
			{
				return 2;
			}

			[[nodiscard]]
			bool
			isCubemapTexture () const noexcept override
			{
				return false;
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::Image >
			image () const noexcept override
			{
				return m_grabPass.normalsImage();
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::ImageView >
			imageView () const noexcept override
			{
				return m_grabPass.normalsImageView();
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::Sampler >
			sampler () const noexcept override
			{
				return m_grabPass.normalsSampler();
			}

			[[nodiscard]]
			bool
			request3DTextureCoordinates () const noexcept override
			{
				return false;
			}

		private:

			const EmEn::Graphics::GrabPass & m_grabPass;
	};

	/**
	 * @brief Lightweight adapter exposing a GrabPass's material properties resources as a TextureInterface.
	 * @note Stack-allocated in executeIndirectPostProcessEffects(); lives for the duration of the chain.
	 */
	class GrabPassMaterialPropertiesAdapter final : public EmEn::Vulkan::TextureInterface
	{
		public:

			explicit
			GrabPassMaterialPropertiesAdapter (const EmEn::Graphics::GrabPass & grabPass) noexcept
				: m_grabPass{grabPass}
			{

			}

			[[nodiscard]]
			bool
			isCreated () const noexcept override
			{
				return m_grabPass.hasMaterialProperties();
			}

			[[nodiscard]]
			EmEn::Vulkan::TextureType
			type () const noexcept override
			{
				return EmEn::Vulkan::TextureType::Texture2D;
			}

			[[nodiscard]]
			uint32_t
			dimensions () const noexcept override
			{
				return 2;
			}

			[[nodiscard]]
			bool
			isCubemapTexture () const noexcept override
			{
				return false;
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::Image >
			image () const noexcept override
			{
				return m_grabPass.materialPropertiesImage();
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::ImageView >
			imageView () const noexcept override
			{
				return m_grabPass.materialPropertiesImageView();
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::Sampler >
			sampler () const noexcept override
			{
				return m_grabPass.materialPropertiesSampler();
			}

			[[nodiscard]]
			bool
			request3DTextureCoordinates () const noexcept override
			{
				return false;
			}

		private:

			const EmEn::Graphics::GrabPass & m_grabPass;
	};

	/**
	 * @brief Adapter exposing the grab pass albedo texture as a TextureInterface.
	 * @note Stack-allocated in executeIndirectPostProcessEffects(); lives for the duration of the chain.
	 */
	class GrabPassAlbedoAdapter final : public EmEn::Vulkan::TextureInterface
	{
		public:

			explicit
			GrabPassAlbedoAdapter (const EmEn::Graphics::GrabPass & grabPass) noexcept
				: m_grabPass{grabPass}
			{

			}

			[[nodiscard]]
			bool
			isCreated () const noexcept override
			{
				return m_grabPass.hasAlbedo();
			}

			[[nodiscard]]
			EmEn::Vulkan::TextureType
			type () const noexcept override
			{
				return EmEn::Vulkan::TextureType::Texture2D;
			}

			[[nodiscard]]
			uint32_t
			dimensions () const noexcept override
			{
				return 2;
			}

			[[nodiscard]]
			bool
			isCubemapTexture () const noexcept override
			{
				return false;
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::Image >
			image () const noexcept override
			{
				return m_grabPass.albedoImage();
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::ImageView >
			imageView () const noexcept override
			{
				return m_grabPass.albedoImageView();
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::Sampler >
			sampler () const noexcept override
			{
				return m_grabPass.albedoSampler();
			}

			[[nodiscard]]
			bool
			request3DTextureCoordinates () const noexcept override
			{
				return false;
			}

		private:

			const EmEn::Graphics::GrabPass & m_grabPass;
	};

	/**
	 * @brief Adapter exposing the grab pass velocity texture as a TextureInterface.
	 * @note Stack-allocated in executeIndirectPostProcessEffects(); lives for the duration of the chain.
	 */
	class GrabPassVelocityAdapter final : public EmEn::Vulkan::TextureInterface
	{
		public:

			explicit
			GrabPassVelocityAdapter (const EmEn::Graphics::GrabPass & grabPass) noexcept
				: m_grabPass{grabPass}
			{

			}

			[[nodiscard]]
			bool
			isCreated () const noexcept override
			{
				return m_grabPass.hasVelocity();
			}

			[[nodiscard]]
			EmEn::Vulkan::TextureType
			type () const noexcept override
			{
				return EmEn::Vulkan::TextureType::Texture2D;
			}

			[[nodiscard]]
			uint32_t
			dimensions () const noexcept override
			{
				return 2;
			}

			[[nodiscard]]
			bool
			isCubemapTexture () const noexcept override
			{
				return false;
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::Image >
			image () const noexcept override
			{
				return m_grabPass.velocityImage();
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::ImageView >
			imageView () const noexcept override
			{
				return m_grabPass.velocityImageView();
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::Sampler >
			sampler () const noexcept override
			{
				return m_grabPass.velocitySampler();
			}

			[[nodiscard]]
			bool
			request3DTextureCoordinates () const noexcept override
			{
				return false;
			}

		private:

			const EmEn::Graphics::GrabPass & m_grabPass;
	};

	/**
	 * @brief Adapter exposing the grab pass reactive mask texture as a TextureInterface.
	 * @note Stack-allocated in executeIndirectPostProcessEffects(); lives for the duration of the chain.
	 */
	class GrabPassReactiveAdapter final : public EmEn::Vulkan::TextureInterface
	{
		public:

			explicit
			GrabPassReactiveAdapter (const EmEn::Graphics::GrabPass & grabPass) noexcept
				: m_grabPass{grabPass}
			{

			}

			[[nodiscard]]
			bool
			isCreated () const noexcept override
			{
				return m_grabPass.hasReactive();
			}

			[[nodiscard]]
			EmEn::Vulkan::TextureType
			type () const noexcept override
			{
				return EmEn::Vulkan::TextureType::Texture2D;
			}

			[[nodiscard]]
			uint32_t
			dimensions () const noexcept override
			{
				return 2;
			}

			[[nodiscard]]
			bool
			isCubemapTexture () const noexcept override
			{
				return false;
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::Image >
			image () const noexcept override
			{
				return m_grabPass.reactiveImage();
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::ImageView >
			imageView () const noexcept override
			{
				return m_grabPass.reactiveImageView();
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::Sampler >
			sampler () const noexcept override
			{
				return m_grabPass.reactiveSampler();
			}

			[[nodiscard]]
			bool
			request3DTextureCoordinates () const noexcept override
			{
				return false;
			}

		private:

			const EmEn::Graphics::GrabPass & m_grabPass;
	};

	/**
	 * @brief Adapter exposing the light of the blended sprites (SceneRenderTarget::spriteLightImage()) as a TextureInterface, read where it stands.
	 * @note Stack-allocated in executeIndirectPostProcessEffects(); lives for the duration of the chain.
	 */
	class SpriteLightAdapter final : public EmEn::Vulkan::TextureInterface
	{
		public:

			SpriteLightAdapter (const EmEn::Graphics::SceneRenderTarget * sceneTarget, const EmEn::Graphics::GrabPass & grabPass) noexcept
				: m_sceneTarget{sceneTarget},
				m_grabPass{grabPass}
			{

			}

			[[nodiscard]]
			bool
			isCreated () const noexcept override
			{
				return m_sceneTarget != nullptr && m_sceneTarget->spriteLightImageView() != nullptr;
			}

			[[nodiscard]]
			EmEn::Vulkan::TextureType
			type () const noexcept override
			{
				return EmEn::Vulkan::TextureType::Texture2D;
			}

			[[nodiscard]]
			uint32_t
			dimensions () const noexcept override
			{
				return 2;
			}

			[[nodiscard]]
			bool
			isCubemapTexture () const noexcept override
			{
				return false;
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::Image >
			image () const noexcept override
			{
				return m_sceneTarget != nullptr ? m_sceneTarget->spriteLightImage() : nullptr;
			}

			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::ImageView >
			imageView () const noexcept override
			{
				return m_sceneTarget != nullptr ? m_sceneTarget->spriteLightImageView() : nullptr;
			}

			/* NOTE: Read texel by texel: the sampler of the reactive mask, which goes with it, serves. */
			[[nodiscard]]
			std::shared_ptr< EmEn::Vulkan::Sampler >
			sampler () const noexcept override
			{
				return m_grabPass.reactiveSampler();
			}

			[[nodiscard]]
			bool
			request3DTextureCoordinates () const noexcept override
			{
				return false;
			}

		private:

			const EmEn::Graphics::SceneRenderTarget * m_sceneTarget;
			const EmEn::Graphics::GrabPass & m_grabPass;
	};

	/**
	 * @brief The G-buffer of the frame as the effect chain reads it: one adapter per attachment of the grab pass, and a
	 * pointer per attachment that is null when the grab pass does not hold it.
	 * @note Stack-allocated in executeIndirectPostProcessEffects(); lives for the duration of the chain. The pointers it
	 * hands out name its OWN adapters: neither copied nor moved.
	 */
	class GBufferInputs final
	{
		public:

			/**
			 * @brief Wraps the attachments of a grab pass.
			 * @param grabPass A reference to the created grab pass of the frame.
			 */
			explicit
			GBufferInputs (const EmEn::Graphics::GrabPass & grabPass) noexcept
				: m_depthAdapter{grabPass},
				m_normalsAdapter{grabPass},
				m_materialPropertiesAdapter{grabPass},
				m_albedoAdapter{grabPass},
				m_velocityAdapter{grabPass},
				m_reactiveAdapter{grabPass},
				m_hasDepth{grabPass.hasDepth()},
				m_hasNormals{grabPass.hasNormals()},
				m_hasMaterialProperties{grabPass.hasMaterialProperties()},
				m_hasAlbedo{grabPass.hasAlbedo()},
				m_hasVelocity{grabPass.hasVelocity()},
				m_hasReactive{grabPass.hasReactive()}
			{

			}

			/**
			 * @brief Copy constructor (deleted).
			 * @param copy A reference to the copied instance.
			 */
			GBufferInputs (const GBufferInputs & copy) noexcept = delete;

			/**
			 * @brief Move constructor (deleted).
			 * @param copy A reference to the copied instance.
			 */
			GBufferInputs (GBufferInputs && copy) noexcept = delete;

			/**
			 * @brief Copy assignment (deleted).
			 * @param copy A reference to the copied instance.
			 * @return GBufferInputs &
			 */
			GBufferInputs & operator= (const GBufferInputs & copy) noexcept = delete;

			/**
			 * @brief Move assignment (deleted).
			 * @param copy A reference to the copied instance.
			 * @return GBufferInputs &
			 */
			GBufferInputs & operator= (GBufferInputs && copy) noexcept = delete;

			/**
			 * @brief Destructs the inputs.
			 */
			~GBufferInputs () = default;

			/** @brief Returns the depth, or null when the grab pass holds none. */
			[[nodiscard]]
			const EmEn::Vulkan::TextureInterface *
			depth () const noexcept
			{
				return m_hasDepth ? &m_depthAdapter : nullptr;
			}

			/** @brief Returns the normals, or null when the grab pass holds none. */
			[[nodiscard]]
			const EmEn::Vulkan::TextureInterface *
			normals () const noexcept
			{
				return m_hasNormals ? &m_normalsAdapter : nullptr;
			}

			/** @brief Returns the material properties, or null when the grab pass holds none. */
			[[nodiscard]]
			const EmEn::Vulkan::TextureInterface *
			materialProperties () const noexcept
			{
				return m_hasMaterialProperties ? &m_materialPropertiesAdapter : nullptr;
			}

			/** @brief Returns the albedo, or null when the grab pass holds none. */
			[[nodiscard]]
			const EmEn::Vulkan::TextureInterface *
			albedo () const noexcept
			{
				return m_hasAlbedo ? &m_albedoAdapter : nullptr;
			}

			/** @brief Returns the velocity, or null when the grab pass holds none. */
			[[nodiscard]]
			const EmEn::Vulkan::TextureInterface *
			velocity () const noexcept
			{
				return m_hasVelocity ? &m_velocityAdapter : nullptr;
			}

			/** @brief Returns the reactive mask, or null when the grab pass holds none. */
			[[nodiscard]]
			const EmEn::Vulkan::TextureInterface *
			reactive () const noexcept
			{
				return m_hasReactive ? &m_reactiveAdapter : nullptr;
			}

		private:

			GrabPassDepthAdapter m_depthAdapter;
			GrabPassNormalsAdapter m_normalsAdapter;
			GrabPassMaterialPropertiesAdapter m_materialPropertiesAdapter;
			GrabPassAlbedoAdapter m_albedoAdapter;
			GrabPassVelocityAdapter m_velocityAdapter;
			GrabPassReactiveAdapter m_reactiveAdapter;
			bool m_hasDepth;
			bool m_hasNormals;
			bool m_hasMaterialProperties;
			bool m_hasAlbedo;
			bool m_hasVelocity;
			bool m_hasReactive;
	};

	/**
	 * @brief Returns where the near plane of a frame's view stands against a sea (Graphics/SeaImmersion.hpp).
	 * @note The near plane's lowest and highest points are among its four corners, taken through the read state's
	 * matrices — the ones of the chain's view reconstruction block, hence the points a shader finds with
	 * emRelativePosition(uv, 0). They are compared with the sea level and how far the surface can stand from it: the
	 * reach of a moving surface once it has been drawn, zero before and for a surface at rest.
	 * @param frameView A reference to the frame's view.
	 * @param sea A reference to the scene's sea.
	 * @return EmEn::Graphics::SeaImmersion Astride when the projection cannot be inverted or a height is not a
	 * number: the per-pixel test then decides.
	 */
	[[nodiscard]]
	EmEn::Graphics::SeaImmersion
	seaImmersionOf (const EmEn::Graphics::FrameView & frameView, const EmEn::Scenes::SeaLevelInterface & sea) noexcept
	{
		using namespace EmEn::Base::Math;
		using EmEn::Graphics::SeaImmersion;

		const auto inverseRelativeViewProjection = (frameView.projectionMatrix() * frameView.infinityViewMatrix()).inverse();
		constexpr auto NearDepth = EmEn::Graphics::nearPlaneDepth(EmEn::Graphics::ViewDepthConvention);

		auto lowest = std::numeric_limits< float >::max();
		auto highest = std::numeric_limits< float >::lowest();

		for ( const auto & corner : {Vector< 4, float >{-1.0F, -1.0F, NearDepth, 1.0F}, Vector< 4, float >{1.0F, -1.0F, NearDepth, 1.0F}, Vector< 4, float >{-1.0F, 1.0F, NearDepth, 1.0F}, Vector< 4, float >{1.0F, 1.0F, NearDepth, 1.0F}} )
		{
			const auto point = inverseRelativeViewProjection * corner;

			if ( std::abs(point[W]) <= std::numeric_limits< float >::min() )
			{
				return SeaImmersion::Astride;
			}

			lowest = std::min(lowest, point[Y] / point[W]);
			highest = std::max(highest, point[Y] / point[W]);
		}

		const auto * waves = sea.surfaceWaves();
		const auto reach = waves != nullptr ? waves->reach : 0.0F;
		const auto eyeHeight = frameView.position()[Y];
		const auto level = sea.getLevel();

		if ( eyeHeight + lowest > level + reach )
		{
			return SeaImmersion::Clear;
		}

		if ( eyeHeight + highest < level - reach )
		{
			return SeaImmersion::Submerged;
		}

		return SeaImmersion::Astride;
	}
}

namespace EmEn::Graphics
{
	using namespace Base::VertexFactory;

	/* Construction & lifecycle. */

	PostProcessor::PostProcessor (PrimaryServices & primaryServices, Resources::Manager & resourcesManager) noexcept
		: ServiceInterface{ClassId},
		m_primaryServices{primaryServices},
		m_resourcesManager{resourcesManager},
		m_renderer{resourcesManager.graphicsRenderer()}
	{

	}

	/* NOTE: Out-of-line so the std::unique_ptr< GrabPass > deleter sees the complete type
	 * (included above). Cannot be implicit in the EMEN_API-exported header — see the destructor
	 * declaration in PostProcessor.hpp. */
	PostProcessor::~PostProcessor () = default;

	bool
	PostProcessor::onInitialize () noexcept
	{
		/* Create the fullscreen quad geometry. */
		m_quadGeometry = std::make_shared< Geometry::IndexedVertexResource >(m_resourcesManager, "PostProcessQuad", Geometry::EnablePrimaryTextureCoordinates);

		if ( !m_quadGeometry->load(ShapeGenerator::generateScreenQuad()) )
		{
			TraceError{ClassId} << "Unable to generate the fullscreen quad geometry !";

			m_quadGeometry.reset();

			return false;
		}

		/* Upload vertex/index data to GPU memory. */
		if ( !m_quadGeometry->createOnHardware(m_renderer.transferManager()) )
		{
			TraceError{ClassId} << "Unable to upload the fullscreen quad geometry to GPU !";

			m_quadGeometry.reset();

			return false;
		}

		m_shaderEffectBuilds = std::make_unique< Base::TaskGroup >();

		return true;
	}

	bool
	PostProcessor::onTerminate () noexcept
	{
		if ( m_overflowCensus != nullptr )
		{
			m_overflowCensus->destroy();
			m_overflowCensus.reset();
		}

		/* The compilations use the services that stop after this one. */
		m_shaderEffectBuilds.reset();

		m_finalDescriptorSet = nullptr;
		m_framePasses.clear();
		m_frameShaderEffects.clear();
		m_frameEffects.clear();
		m_workingDescriptorSets.clear();
		m_descriptorSets.clear();
		m_viewUBOs.clear();
		m_effectValuesUBOs.clear();

		for ( auto & image : m_workingImages )
		{
			if ( image != nullptr )
			{
				image->destroy();
				image.reset();
			}
		}

		m_quadGeometry.reset();

		if ( m_denoisePass != nullptr )
		{
			m_denoisePass->destroy();
			m_denoisePass.reset();
		}

		if ( m_combinePass != nullptr )
		{
			m_combinePass->destroy();
			m_combinePass.reset();
		}

		if ( m_grabPass != nullptr )
		{
			m_grabPass->destroy();
			m_grabPass.reset();
		}

		return true;
	}

	/* Configuration. */

	bool
	PostProcessor::servesRequirements (const PostProcessStack & stack) const noexcept
	{
		return
			(m_cachedRequiresHDR || !stack.requiresHDR()) &&
			(m_cachedRequiresDepth || !stack.requiresDepth()) &&
			(m_cachedRequiresNormals || !stack.requiresNormals()) &&
			(m_cachedRequiresMaterialProperties || !stack.requiresMaterialProperties()) &&
			(m_cachedRequiresAlbedo || !stack.requiresAlbedo()) &&
			(m_cachedRequiresVelocity || !stack.requiresVelocity()) &&
			(m_cachedRequiresSpriteLight || !stack.requiresSpriteLight());
	}

	bool
	PostProcessor::configure (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, bool requiresHDR, bool requiresDepth, bool requiresNormals, bool requiresMaterialProperties, bool requiresAlbedo, bool requiresVelocity, bool requiresSpriteLight) noexcept
	{
		/* The overflow census, created ONCE and kept for the session. ⚠️ HERE and not in onInitialize(): this
		 * service is initialized with the renderer's sub-services, BEFORE the frame scopes exist, so the census
		 * would size its per-frame ring on zero frames in flight. The first configure() runs once they exist. */
		if ( m_overflowCensus == nullptr && !m_overflowCensusCreationFailed )
		{
			auto census = std::make_unique< OverflowCensus >();

			/* Armed BEFORE create(), so its ready trace states the launch state. */
			census->setArmed(m_primaryServices.settings().getOrSetDefault< bool >(GraphicsPPOverflowCensusEnabledKey, DefaultGraphicsPPOverflowCensusEnabled));

			if ( census->create(m_renderer) )
			{
				m_overflowCensus = std::move(census);
			}
			else
			{
				m_overflowCensusCreationFailed = true;
			}
		}

		/* Cache the requirements for later use (recordBlit, recreateSceneTarget). */
		m_cachedRequiresHDR = requiresHDR;
		m_cachedRequiresDepth = requiresDepth;
		m_cachedRequiresNormals = requiresNormals;
		m_cachedRequiresMaterialProperties = requiresMaterialProperties;
		m_cachedRequiresAlbedo = requiresAlbedo;
		m_cachedRequiresVelocity = requiresVelocity;
		m_cachedRequiresSpriteLight = requiresSpriteLight;

		const auto & extent = renderTarget->extent();
		const auto swapChainColorFormat = m_renderer.swapChainColorFormat();

		if ( swapChainColorFormat == VK_FORMAT_UNDEFINED )
		{
			TraceError{ClassId} << "Unable to determine the swap chain color format !";

			return false;
		}

		/* When HDR is enabled, the grab pass uses a 16-bit float format for higher precision.
		 * Otherwise, it matches the swap chain format. */
		const auto grabPassColorFormat = m_cachedRequiresHDR ? VK_FORMAT_R16G16B16A16_SFLOAT : swapChainColorFormat;

		const auto depthFormat = m_renderer.swapChainDepthStencilFormat();

		/* Normals format: matches the scene render target's normals MRT attachment. */
		const auto normalsFormat = m_renderer.sceneTarget() != nullptr
			? m_renderer.sceneTarget()->normalsFormat()
			: VK_FORMAT_UNDEFINED;

		/* Material properties format: matches the scene render target's material properties MRT attachment. */
		const auto materialPropertiesFormat = m_renderer.sceneTarget() != nullptr
			? m_renderer.sceneTarget()->materialPropertiesFormat()
			: VK_FORMAT_UNDEFINED;

		/* Albedo format: matches the scene render target's albedo MRT attachment. */
		const auto albedoFormat = m_renderer.sceneTarget() != nullptr
			? m_renderer.sceneTarget()->albedoFormat()
			: VK_FORMAT_UNDEFINED;

		/* Velocity format: matches the scene render target's velocity MRT attachment. */
		const auto velocityFormat = m_renderer.sceneTarget() != nullptr
			? m_renderer.sceneTarget()->velocityFormat()
			: VK_FORMAT_UNDEFINED;

		/* Reactive mask format: matches the scene render target's reactive MRT attachment. */
		const auto reactiveFormat = m_renderer.sceneTarget() != nullptr
			? m_renderer.sceneTarget()->reactiveFormat()
			: VK_FORMAT_UNDEFINED;

		/* Retire the previous grab pass: in-flight command buffers may still reference
		 * its images; the deferred destructor destroys it once every frame in flight
		 * has completed — no device stall, no use-after-free. */
		if ( m_grabPass != nullptr )
		{
			m_renderer.deferredDestructor().retireObject(std::move(m_grabPass));
		}

		/* ⚠️ Level 0 ONLY: recordBlit() writes that level and nothing else, and the chain's first
		 * effect samples this image directly whenever no scene effect ran before it. A mip chain here
		 * was a set of levels nobody wrote: the depth of field's half-resolution setup read level 1
		 * through its implicit LOD, NaN on MoltenVK, and the whole frame went to 00FF00 (2026-09-26). */
		m_grabPass = std::make_unique< GrabPass >(false);

		if ( !m_grabPass->create(m_renderer, extent.width, extent.height, grabPassColorFormat, depthFormat, normalsFormat, materialPropertiesFormat, albedoFormat, velocityFormat, reactiveFormat) )
		{
			TraceError{ClassId} << "Unable to create the post-processor grab pass !";

			m_grabPass.reset();

			return false;
		}

		/* (Re)create the shared combine pass with the same frames-in-flight safety.
		 * NOTE: shared_ptr capture — retireAction() stores a std::function, which
		 * requires a copyable callable. */
		if ( m_combinePass != nullptr )
		{
			m_renderer.deferredDestructor().retireAction([pass = std::shared_ptr< CombinePass >{std::move(m_combinePass)}] () {
				pass->destroy();
			});
		}

		m_combinePass = std::make_unique< CombinePass >(m_renderer);

		if ( !m_combinePass->create(extent.width, extent.height) )
		{
			TraceError{ClassId} << "Unable to create the post-processor combine pass !";

			m_combinePass.reset();

			return false;
		}

		/* (Re)create the shared denoise pass (per-signature resources, created lazily). */
		if ( m_denoisePass != nullptr )
		{
			m_renderer.deferredDestructor().retireAction([pass = std::shared_ptr< DenoisePass >{std::move(m_denoisePass)}] () {
				pass->destroy();
			});
		}

		m_denoisePass = std::make_unique< DenoisePass >(m_renderer);

		if ( !m_denoisePass->create(extent.width, extent.height) )
		{
			TraceError{ClassId} << "Unable to create the post-processor denoise pass !";

			m_denoisePass.reset();

			return false;
		}

		/* The merged effects' values, one buffer per frame in flight, one region per pass (at most one pass per effect): their
		 * size never changes, made once. */
		if ( const auto frameCount = m_renderer.framesInFlight(); m_effectValuesUBOs.size() != frameCount )
		{
			m_effectValuesUBOs.clear();
			m_effectValuesUBOs.reserve(frameCount);

			for ( uint32_t frameIndex = 0; frameIndex < frameCount; ++frameIndex )
			{
				auto uniformBufferObject = std::make_unique< Vulkan::UniformBufferObject >(m_renderer.device(), VkDeviceSize{MaxMergedEffects} * sizeof(MergedEffectValues), static_cast< uint32_t >(sizeof(MergedEffectValues)));
				uniformBufferObject->setIdentifier(ClassId, "EffectValues-F" + std::to_string(frameIndex), "UniformBufferObject");

				if ( !uniformBufferObject->createOnHardware() )
				{
					TraceError{ClassId} << "Unable to create the effect values buffer of frame #" << frameIndex << " !";

					m_effectValuesUBOs.clear();

					return false;
				}

				m_effectValuesUBOs.emplace_back(std::move(uniformBufferObject));
			}
		}

		/* Create one descriptor set per frame-in-flight so that each frame can safely
		 * update its own descriptor without conflicting with pending command buffers. */
		{
			const auto descriptorSetLayout = getDescriptorSetLayout(m_renderer.layoutManager());

			if ( descriptorSetLayout == nullptr )
			{
				TraceError{ClassId} << "Unable to get the post-processing descriptor set layout !";

				return false;
			}

			const auto frameCount = m_renderer.framesInFlight();

			/* Retire the previous per-frame descriptor sets for the same reason. */
			m_finalDescriptorSet = nullptr;

			for ( auto & descriptorSet : m_descriptorSets )
			{
				m_renderer.deferredDestructor().retireObject(std::move(descriptorSet));
			}

			/* ⚠️ The sets of the next passes too: one that drew an effect file keeps the depth and the normals of the previous
			 * grab pass, even bound for an effect that reads neither. They are made again when a pass needs them. */
			for ( auto & descriptorSets : m_workingDescriptorSets )
			{
				for ( auto & descriptorSet : descriptorSets )
				{
					m_renderer.deferredDestructor().retireObject(std::move(descriptorSet));
				}

				descriptorSets.clear();
			}

			m_descriptorSets.clear();
			m_descriptorSets.reserve(frameCount);

			for ( uint32_t frameIndex = 0; frameIndex < frameCount; ++frameIndex )
			{
				auto descriptorSet = std::make_unique< Vulkan::DescriptorSet >(m_renderer.descriptorPool(), descriptorSetLayout);
				descriptorSet->setIdentifier(ClassId, "PostProcessorDescriptor-F" + std::to_string(frameIndex), "DescriptorSet");

				if ( !descriptorSet->create() )
				{
					TraceError{ClassId} << "Unable to create the post-processor descriptor set for frame #" << frameIndex << " !";

					m_descriptorSets.clear();

					return false;
				}

				if ( !descriptorSet->writeCombinedImageSampler(0, *m_grabPass->image(), *m_grabPass->imageView(), *m_grabPass->sampler()) )
				{
					TraceError{ClassId} << "Unable to write the grab pass color texture to the post-processor descriptor set !";

					m_descriptorSets.clear();

					return false;
				}

				if ( !descriptorSet->writeUniformBufferObject(EffectValuesBinding, *m_effectValuesUBOs[frameIndex]) )
				{
					TraceError{ClassId} << "Unable to write the effect values buffer to the post-processor descriptor set !";

					m_descriptorSets.clear();

					return false;
				}

				if ( m_grabPass->hasDepth() )
				{
					if ( !descriptorSet->writeCombinedImageSampler(1, *m_grabPass->depthImage(), *m_grabPass->depthImageView(), *m_grabPass->depthSampler()) )
					{
						TraceError{ClassId} << "Unable to write the grab pass depth texture to the post-processor descriptor set !";

						m_descriptorSets.clear();

						return false;
					}
				}

				if ( m_grabPass->hasNormals() )
				{
					if ( !descriptorSet->writeCombinedImageSampler(2, *m_grabPass->normalsImage(), *m_grabPass->normalsImageView(), *m_grabPass->normalsSampler()) )
					{
						TraceError{ClassId} << "Unable to write the grab pass normals texture to the post-processor descriptor set !";

						m_descriptorSets.clear();

						return false;
					}
				}

				if ( m_grabPass->hasMaterialProperties() )
				{
					if ( !descriptorSet->writeCombinedImageSampler(3, *m_grabPass->materialPropertiesImage(), *m_grabPass->materialPropertiesImageView(), *m_grabPass->materialPropertiesSampler()) )
					{
						TraceError{ClassId} << "Unable to write the grab pass material properties texture to the post-processor descriptor set !";

						m_descriptorSets.clear();

						return false;
					}
				}

				m_descriptorSets.emplace_back(std::move(descriptorSet));
			}
		}

		/* The view reconstruction's per-frame buffers (FrameContext::view): their size never changes, made once. */
		if ( const auto frameCount = m_renderer.framesInFlight(); m_viewUBOs.size() != frameCount )
		{
			m_viewUBOs.clear();
			m_viewUBOs.reserve(frameCount);

			for ( uint32_t frameIndex = 0; frameIndex < frameCount; ++frameIndex )
			{
				auto uniformBufferObject = std::make_unique< Vulkan::UniformBufferObject >(m_renderer.device(), sizeof(ViewReconstructionGLSL::Data));
				uniformBufferObject->setIdentifier(ClassId, "ViewReconstruction-F" + std::to_string(frameIndex), "UniformBufferObject");

				if ( !uniformBufferObject->createOnHardware() )
				{
					TraceError{ClassId} << "Unable to create the view reconstruction buffer of frame #" << frameIndex << " !";

					m_viewUBOs.clear();

					return false;
				}

				m_viewUBOs.emplace_back(std::move(uniformBufferObject));
			}
		}

		return true;
	}

	void
	PostProcessor::onFrameSlotRetired (uint32_t frameIndex) noexcept
	{
		if ( m_overflowCensus != nullptr )
		{
			m_overflowCensus->harvest(frameIndex);
		}
	}

	/* GPU execution — multi-pass scene effects. */

	void
	PostProcessor::recordWriteBack (const Vulkan::CommandBuffer & commandBuffer, const Vulkan::TextureInterface & chainOutput) const noexcept
	{
		const auto dstColorImage = m_renderer.currentSceneColorImage();
		const auto srcImage = chainOutput.image();

		if ( dstColorImage == nullptr || srcImage == nullptr )
		{
			return;
		}

		/* ⚠️ Internal scene target ONLY: the swap-chain path never hosts a pre-translucency effect
		 * (the indirect diffuse needs the G-buffer, which forces the internal target), and its
		 * colour image would sit in PRESENT_SRC_KHR, not in COLOR_ATTACHMENT_OPTIMAL. */
		if ( m_renderer.sceneTarget() == nullptr )
		{
			TraceError{ClassId} << "The pre-translucency write-back needs the internal scene target !";

			return;
		}

		/* Same two-barrier discipline as recordBlit(): the chain output (an intermediate target,
		 * left in SHADER_READ_ONLY by its render pass) becomes a transfer source, the scene colour
		 * (COLOR_ATTACHMENT_OPTIMAL, as recordBlit restored it) a transfer destination. */
		std::array< VkImageMemoryBarrier, 2 > barriers{
			Vulkan::Sync::ImageMemoryBarrier{
				*srcImage,
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
				VK_ACCESS_TRANSFER_READ_BIT,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
			}.get(),
			Vulkan::Sync::ImageMemoryBarrier{
				*dstColorImage,
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
				VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL
			}.get()
		};

		commandBuffer.pipelineBarrier({}, {}, barriers, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);

		/* A blit rather than a copy: it tolerates a format difference between the chain target
		 * and the scene colour (both are the HDR format today, so it is an exact 1:1 transfer). */
		commandBuffer.blitImage(
			*srcImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
			*dstColorImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
			VK_FILTER_NEAREST
		);

		/* Restore: the chain target back to sample-able (the closing half may reuse it), the
		 * scene colour back to attachment layout for the grab pass and the TranslucentGB pass. */
		barriers = {
			Vulkan::Sync::ImageMemoryBarrier{
				*srcImage,
				VK_ACCESS_TRANSFER_READ_BIT,
				VK_ACCESS_SHADER_READ_BIT,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
			}.get(),
			Vulkan::Sync::ImageMemoryBarrier{
				*dstColorImage,
				VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			}.get()
		};

		commandBuffer.pipelineBarrier({}, {}, barriers, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT);
	}

	void
	PostProcessor::recordBlit (const Vulkan::CommandBuffer & commandBuffer) const noexcept
	{
		if ( m_grabPass == nullptr || !m_grabPass->isCreated() )
		{
			return;
		}

		const auto srcColorImage = m_renderer.currentSceneColorImage();

		if ( srcColorImage == nullptr )
		{
			return;
		}

		const auto dstColorImage = m_grabPass->image();

		/* Scene color source layout: the internal scene target image stays in
		 * COLOR_ATTACHMENT_OPTIMAL; the swap-chain image is in its final layout after RP2 end
		 * (PRESENT_SRC_KHR, or COLOR_ATTACHMENT_OPTIMAL in a window-less run). */
		const auto srcColorLayout = m_renderer.sceneTarget() != nullptr
			? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			: m_renderer.swapChainFinalColorLayout();

		/* Optional G-buffer copies enabled this frame. */
		const auto srcDepthImage = m_renderer.currentSceneDepthImage();
		const auto srcNormalsImage = m_renderer.currentSceneNormalsImage();
		const auto srcMaterialPropertiesImage = m_renderer.currentSceneMaterialPropertiesImage();
		const auto srcAlbedoImage = m_renderer.currentSceneAlbedoImage();
		const auto srcVelocityImage = m_renderer.currentSceneVelocityImage();
		const auto srcReactiveImage = m_renderer.currentSceneReactiveImage();

		const bool copyDepth = srcDepthImage != nullptr && m_grabPass->hasDepth();
		const bool copyNormals = srcNormalsImage != nullptr && m_grabPass->hasNormals();
		const bool copyMaterialProperties = srcMaterialPropertiesImage != nullptr && m_grabPass->hasMaterialProperties();
		const bool copyAlbedo = srcAlbedoImage != nullptr && m_grabPass->hasAlbedo();
		const bool copyVelocity = srcVelocityImage != nullptr && m_grabPass->hasVelocity();
		const bool copyReactive = srcReactiveImage != nullptr && m_grabPass->hasReactive();

		/* The whole G-buffer grab is expressed as TWO batched barriers around the copies
		 * instead of one pipelineBarrier() per transition (which serialized the GPU up to
		 * ~30 times): every source goes to TRANSFER_SRC and every destination to TRANSFER_DST
		 * in a single call, then the copies run back-to-back, then a single call restores
		 * everything. The stage masks are the union of the per-image stages — per-image
		 * precision is preserved by the access masks carried by each VkImageMemoryBarrier. */
		std::vector< VkImageMemoryBarrier > barriers;
		barriers.reserve(14);

		/* === Pre-copy batch: sources -> TRANSFER_SRC, destinations -> TRANSFER_DST. === */

		barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
			*srcColorImage,
			VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
			VK_ACCESS_TRANSFER_READ_BIT,
			srcColorLayout,
			VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
		}.get());

		barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
			*dstColorImage,
			VK_ACCESS_SHADER_READ_BIT,
			VK_ACCESS_TRANSFER_WRITE_BIT,
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL
		}.get());

		if ( copyDepth )
		{
			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*srcDepthImage,
				VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
				VK_ACCESS_TRANSFER_READ_BIT,
				VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				VK_IMAGE_ASPECT_DEPTH_BIT
			}.get());

			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*m_grabPass->depthImage(),
				VK_ACCESS_SHADER_READ_BIT,
				VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_ASPECT_DEPTH_BIT
			}.get());
		}

		if ( copyNormals )
		{
			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*srcNormalsImage,
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
				VK_ACCESS_TRANSFER_READ_BIT,
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
			}.get());

			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*m_grabPass->normalsImage(),
				VK_ACCESS_SHADER_READ_BIT,
				VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL
			}.get());
		}

		if ( copyMaterialProperties )
		{
			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*srcMaterialPropertiesImage,
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
				VK_ACCESS_TRANSFER_READ_BIT,
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
			}.get());

			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*m_grabPass->materialPropertiesImage(),
				VK_ACCESS_SHADER_READ_BIT,
				VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL
			}.get());
		}

		if ( copyAlbedo )
		{
			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*srcAlbedoImage,
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
				VK_ACCESS_TRANSFER_READ_BIT,
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
			}.get());

			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*m_grabPass->albedoImage(),
				VK_ACCESS_SHADER_READ_BIT,
				VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL
			}.get());
		}

		if ( copyVelocity )
		{
			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*srcVelocityImage,
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
				VK_ACCESS_TRANSFER_READ_BIT,
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
			}.get());

			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*m_grabPass->velocityImage(),
				VK_ACCESS_SHADER_READ_BIT,
				VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL
			}.get());
		}

		if ( copyReactive )
		{
			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*srcReactiveImage,
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
				VK_ACCESS_TRANSFER_READ_BIT,
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
			}.get());

			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*m_grabPass->reactiveImage(),
				VK_ACCESS_SHADER_READ_BIT,
				VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL
			}.get());
		}

		{
			/* Destinations were last sampled by fragment shaders; color sources were last
			 * written as color attachments; the depth source by the late fragment tests. */
			VkPipelineStageFlags preSrcStages = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;

			if ( copyDepth )
			{
				preSrcStages |= VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
			}

			commandBuffer.pipelineBarrier(barriers, preSrcStages, VK_PIPELINE_STAGE_TRANSFER_BIT);
		}

		/* === Copies, back-to-back (no barrier needed between independent transfers). === */

		/* When HDR is enabled, formats may differ (e.g. R16G16B16A16_SFLOAT source),
		 * so vkCmdBlitImage is used for format conversion. Otherwise, exact pixel copy. */
		if ( m_cachedRequiresHDR )
		{
			commandBuffer.blitImage(
				*srcColorImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				*dstColorImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_FILTER_LINEAR
			);
		}
		else
		{
			commandBuffer.copyImage(
				*srcColorImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				*dstColorImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_ASPECT_COLOR_BIT
			);
		}

		if ( copyDepth )
		{
			commandBuffer.copyImage(
				*srcDepthImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				*m_grabPass->depthImage(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_ASPECT_DEPTH_BIT
			);
		}

		if ( copyNormals )
		{
			commandBuffer.copyImage(
				*srcNormalsImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				*m_grabPass->normalsImage(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_ASPECT_COLOR_BIT
			);
		}

		if ( copyMaterialProperties )
		{
			commandBuffer.copyImage(
				*srcMaterialPropertiesImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				*m_grabPass->materialPropertiesImage(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_ASPECT_COLOR_BIT
			);
		}

		if ( copyAlbedo )
		{
			commandBuffer.copyImage(
				*srcAlbedoImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				*m_grabPass->albedoImage(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_ASPECT_COLOR_BIT
			);
		}

		if ( copyVelocity )
		{
			commandBuffer.copyImage(
				*srcVelocityImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				*m_grabPass->velocityImage(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_ASPECT_COLOR_BIT
			);
		}

		if ( copyReactive )
		{
			commandBuffer.copyImage(
				*srcReactiveImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				*m_grabPass->reactiveImage(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_ASPECT_COLOR_BIT
			);
		}

		/* === Post-copy batch: destinations -> SHADER_READ, sources restored for RP2
		 * restart or for the internal target to remain in attachment layout. === */

		barriers.clear();

		barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
			*dstColorImage,
			VK_ACCESS_TRANSFER_WRITE_BIT,
			VK_ACCESS_SHADER_READ_BIT,
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
		}.get());

		barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
			*srcColorImage,
			VK_ACCESS_TRANSFER_READ_BIT,
			VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
			VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
			VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
		}.get());

		if ( copyDepth )
		{
			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*m_grabPass->depthImage(),
				VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_ACCESS_SHADER_READ_BIT,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
				VK_IMAGE_ASPECT_DEPTH_BIT
			}.get());

			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*srcDepthImage,
				VK_ACCESS_TRANSFER_READ_BIT,
				VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
				VK_IMAGE_ASPECT_DEPTH_BIT
			}.get());
		}

		if ( copyNormals )
		{
			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*m_grabPass->normalsImage(),
				VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_ACCESS_SHADER_READ_BIT,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
			}.get());

			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*srcNormalsImage,
				VK_ACCESS_TRANSFER_READ_BIT,
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			}.get());
		}

		if ( copyMaterialProperties )
		{
			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*m_grabPass->materialPropertiesImage(),
				VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_ACCESS_SHADER_READ_BIT,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
			}.get());

			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*srcMaterialPropertiesImage,
				VK_ACCESS_TRANSFER_READ_BIT,
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			}.get());
		}

		if ( copyAlbedo )
		{
			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*m_grabPass->albedoImage(),
				VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_ACCESS_SHADER_READ_BIT,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
			}.get());

			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*srcAlbedoImage,
				VK_ACCESS_TRANSFER_READ_BIT,
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			}.get());
		}

		if ( copyVelocity )
		{
			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*m_grabPass->velocityImage(),
				VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_ACCESS_SHADER_READ_BIT,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
			}.get());

			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*srcVelocityImage,
				VK_ACCESS_TRANSFER_READ_BIT,
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			}.get());
		}

		if ( copyReactive )
		{
			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*m_grabPass->reactiveImage(),
				VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_ACCESS_SHADER_READ_BIT,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
			}.get());

			barriers.push_back(Vulkan::Sync::ImageMemoryBarrier{
				*srcReactiveImage,
				VK_ACCESS_TRANSFER_READ_BIT,
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
			}.get());
		}

		{
			/* Destinations are sampled by fragment shaders; color sources resume as color
			 * attachments; the depth source resumes at the early fragment tests. */
			/* ⚠️ COMPUTE too, not only fragment: the grab copies are consumed by compute shaders as
			 * well — SSR builds its Hi-Z pyramid from the grabbed depth and its colour pyramid from
			 * the grabbed colour in 8x8 workgroups (RTR's pyramid reads its own targets). Without
			 * this stage the transfer -> compute hazard was unsynchronised: a workgroup could read a
			 * tile the copy had not written yet, and a pyramid mip-2 texel of that tile came out
			 * BLACK — intermittent 7x7 black squares on every glossy surface of the screen-space
			 * lane (owner-captured on light-and-shadow-debug, 2026-09-13; disabling SSR alone
			 * removed them, the RTR/denoiser A/B did not). */
			VkPipelineStageFlags postDstStages = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;

			if ( copyDepth )
			{
				postDstStages |= VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
			}

			commandBuffer.pipelineBarrier(barriers, VK_PIPELINE_STAGE_TRANSFER_BIT, postDstStages);
		}
	}

	/**
	 * @brief ONE execution of the effect chain: the state the effects hand to each other — the chain colour, the overlay
	 * group waiting for its combine pass, the frame's overflow census — and the steps that record them.
	 * @note Stack-allocated in executeIndirectPostProcessEffects(); lives for the duration of the chain. It POINTS to what
	 * that function owns (the command buffer, the frame context, the capabilities): neither copied nor moved, never kept.
	 */
	class PostProcessor::ChainRun final
	{
		public:

			/**
			 * @brief Opens a run of the chain on the grab pass colour.
			 * @param owner The post-processor executing the chain.
			 * @param commandBuffer The frame's command buffer, outside any render pass.
			 * @param context The frame context every effect receives.
			 * @param capabilities What this frame offers the occupants of a slot.
			 * @param census The overflow census prepared for this frame, or null (disabled, or an 8-bit chain).
			 * @param phase Which half of the chain runs.
			 */
			ChainRun (const PostProcessor & owner, const Vulkan::CommandBuffer & commandBuffer, const IndirectPostProcessEffect::FrameContext & context, const PostProcessStack::FrameCapabilities & capabilities, OverflowCensus * census, ChainPhase phase) noexcept
				: m_owner{&owner},
				m_commandBuffer{&commandBuffer},
				m_context{&context},
				m_capabilities{&capabilities},
				m_census{census},
				m_profiler{owner.m_renderer.gpuProfiler()},
				m_currentTexture{owner.m_grabPass.get()},
				m_phase{phase},
				m_closesFrame{phase != ChainPhase::PreTranslucency},
				m_censusArmed{census != nullptr && census->frameArmed()}
			{

			}

			/**
			 * @brief Copy constructor (deleted).
			 * @param copy A reference to the copied instance.
			 */
			ChainRun (const ChainRun & copy) noexcept = delete;

			/**
			 * @brief Move constructor (deleted).
			 * @param copy A reference to the copied instance.
			 */
			ChainRun (ChainRun && copy) noexcept = delete;

			/**
			 * @brief Copy assignment (deleted).
			 * @param copy A reference to the copied instance.
			 * @return ChainRun &
			 */
			ChainRun & operator= (const ChainRun & copy) noexcept = delete;

			/**
			 * @brief Move assignment (deleted).
			 * @param copy A reference to the copied instance.
			 * @return ChainRun &
			 */
			ChainRun & operator= (ChainRun && copy) noexcept = delete;

			/**
			 * @brief Destructs the run. Nothing to release: it owns nothing.
			 */
			~ChainRun () = default;

			/**
			 * @brief Returns whether an effect of the stack is recorded by this run: enabled, in this half of the chain,
			 * holding its GPU resources, with the G-buffer inputs it requires, and allowed by the occupant gate.
			 * @param effect A pointer to the effect, or null (an empty entry of the stack).
			 * @return bool
			 */
			[[nodiscard]]
			bool accepts (const IndirectPostProcessEffect * effect) const noexcept;

			/**
			 * @brief Records an accepted effect: an overlay joins the group its combine pass applies later, any other effect
			 * flushes that group and executes on the chain colour.
			 * @pre accepts() answered true for this effect.
			 * @param effect A reference to the effect.
			 */
			void record (IndirectPostProcessEffect & effect) noexcept;

			/**
			 * @brief Closes the run: flushes the pending group, records the census batch no tone mapper triggered, then hands
			 * the chain colour over — back into the scene colour for the pre-translucency half, to the frame's final
			 * descriptor otherwise.
			 * @return bool
			 */
			[[nodiscard]]
			bool close () noexcept;

		private:

			/**
			 * @brief Returns whether the frame holds every G-buffer input the effect requires.
			 * @param effect A reference to the effect.
			 * @return bool
			 */
			[[nodiscard]]
			bool inputsAvailable (const IndirectPostProcessEffect & effect) const noexcept;

			/**
			 * @brief Records the pending overlay group, if any: the members' internal passes, the shared denoise, the temporal
			 * passes, then ONE combine pass onto the chain colour.
			 */
			void flushCombineGroup () noexcept;

			/** @brief Step 1 of a flush: the internal passes of every member (the traces only for a shared-denoise member). */
			void recordGroupInternalPasses () const noexcept;

			/** @brief Step 2 of a flush: the shared separable blur, one H + one V multi-target pass per working resolution. */
			void recordSharedDenoise () const noexcept;

			/** @brief Step 3 of a flush: the post-denoise passes (temporal resolves, history copies). */
			void recordGroupTemporalPasses () const noexcept;

			/** @brief Step 4 of a flush: the combine pass applies the whole group onto the chain colour. */
			void recordCombine () noexcept;

			/**
			 * @brief Records the frame's overflow census batch on the current chain colour.
			 * @pre The census is armed.
			 * @param toneMapped Whether the tone mapper executes right after the batch.
			 */
			void recordCensusBatch (bool toneMapped) const noexcept;

			/**
			 * @brief Takes out of a denoise group the entries sharing the working resolution of its first one.
			 * @note An entry without a target is dropped (and traced): it must not starve the caller's loop.
			 * @param denoiseGroup A reference to the remaining entries; the partition and the dropped entries leave it.
			 * @return std::vector< DenoisePass::GroupEntry >
			 */
			[[nodiscard]]
			static std::vector< DenoisePass::GroupEntry > takeDenoisePartition (std::vector< DenoisePass::GroupEntry > & denoiseGroup) noexcept;

			const PostProcessor * m_owner;
			const Vulkan::CommandBuffer * m_commandBuffer;
			const IndirectPostProcessEffect::FrameContext * m_context;
			const PostProcessStack::FrameCapabilities * m_capabilities;
			OverflowCensus * m_census;
			/* GPU profiler contract: the per-pass scopes mirror the REAL command stream. A shared-denoise effect has no
			 * contiguous per-effect cost — its trace, its share of the group blur and its temporal resolve are interleaved with
			 * the other group members — so the attribution is per PASS ("RTGIEffect/trace", "SharedDenoise",
			 * "RTGIEffect/temporal", "Combine"), never per effect total. */
			Vulkan::GPUProfiler * m_profiler;
			/* The chain colour: each effect receives the output of the previous one. The GrabPass implements TextureInterface
			 * for its COLOR resources. */
			const Vulkan::TextureInterface * m_currentTexture;
			/* Combine grouping (phase A of the pass-merging plan): contiguous OVERLAY effects accumulate and are applied by ONE
			 * generated full-res pass. The group flushes before any effect that needs the up-to-date chain color — a
			 * non-overlay effect, or an overlay whose upstream passes sample the chain color (readsChainColorUpstream) —
			 * preserving exact sequential semantics. Recording is DEFERRED to the flush so the shared denoise (phase E) can
			 * batch the whole group: every member's pre-denoise passes (traces) first, then ONE H + ONE V multi-target blur,
			 * then the post-denoise passes (temporal), then the combine. */
			std::vector< IndirectPostProcessEffect * > m_combineGroup;
			const Vulkan::TextureInterface * m_combineGroupInput{nullptr};
			uint32_t m_combineGroupIndex{0};
			ChainPhase m_phase;
			/* The phase that CLOSES the frame owns the final descriptor and the census batch. */
			bool m_closesFrame;
			bool m_censusArmed;
			bool m_censusRecorded{false};
	};

	bool
	PostProcessor::ChainRun::inputsAvailable (const IndirectPostProcessEffect & effect) const noexcept
	{
		/* Skip depth-requiring effects if no depth is available. */
		if ( effect.requiresDepth() && m_context->depth == nullptr )
		{
			return false;
		}

		/* Skip HDR-requiring effects if HDR is not enabled. */
		if ( effect.requiresHDR() && !m_owner->m_cachedRequiresHDR )
		{
			return false;
		}

		/* Skip normals-requiring effects if no normals are available. */
		if ( effect.requiresNormals() && m_context->normals == nullptr )
		{
			return false;
		}

		/* Skip material-properties-requiring effects if no material properties are available. */
		if ( effect.requiresMaterialProperties() && m_context->materialProperties == nullptr )
		{
			return false;
		}

		/* Skip albedo-requiring effects if no albedo is available. */
		if ( effect.requiresAlbedo() && m_context->albedo == nullptr )
		{
			return false;
		}

		/* Skip velocity-requiring effects if no velocity is available. */
		if ( effect.requiresVelocity() && m_context->velocity == nullptr )
		{
			return false;
		}

		return true;
	}

	bool
	PostProcessor::ChainRun::accepts (const IndirectPostProcessEffect * effect) const noexcept
	{
		if ( effect == nullptr || !effect->isEnabled() )
		{
			return false;
		}

		/* The phase filter: a cut frame runs the pre-translucency slots first, everything
		 * else after the TranslucentGB pass. An uncut frame runs them all. */
		if ( m_phase != ChainPhase::Whole && isPreTranslucencySlot(effect->slot()) != (m_phase == ChainPhase::PreTranslucency) )
		{
			return false;
		}

		/* ⚠️⚠️ An effect that does not hold its GPU resources is NOT recordable, and this gate
		 * is what turns a lifecycle mistake into a missing effect instead of a segfault: the
		 * recording code indexes per-frame containers that a failed or absent creation leaves
		 * EMPTY (RTGI's m_tracePerFrame[frameIndex] — an out-of-bounds read, not a null a test
		 * would catch). Silent on purpose: the failure is already traced loudly where it
		 * happens, by PostProcessStack::createAll()/resizeAll(); repeating it here would spam
		 * one line per effect per frame. */
		if ( !effect->isCreated() )
		{
			return false;
		}

		/* What it draws with is still being built on the thread pool: the frame goes on without it. */
		if ( !effect->isReady() )
		{
			return false;
		}

		if ( !this->inputsAvailable(*effect) )
		{
			return false;
		}

		/* The gates that discriminate between the siblings of a slot — ray tracing, the main directional light,
		 * the clouds — are ONE function, the one the selection applied at the start of this frame
		 * (PostProcessStack::canOccupantRun()). Here it reads what the frame actually bound: a traced effect is
		 * recorded only with the frame's ray-tracing set (FrameContext::rayTracing: the TLAS is built during the
		 * first frames of a scene, and a scene may hold no ray-traced geometry), which it then binds untested. */
		return PostProcessStack::canOccupantRun(*effect, *m_capabilities);
	}

	void
	PostProcessor::ChainRun::record (IndirectPostProcessEffect & effect) noexcept
	{
		/* Every gate is passed: the effect WILL be recorded this frame, so its radiance targets hold this
		 * frame's values by the time the census batch reads them. */
		if ( m_censusArmed )
		{
			const auto targets = effect.radianceTargets();

			m_census->noteRadianceTargets(std::span< const IndirectPostProcessEffect::RadianceTarget >{targets.data(), targets.size()});
		}

		/* ⚠️ The ToneMapping occupant must never join the overlay group below: the census batch is recorded
		 * right before the tone mapper executes, and an overlay is executed later, by the combine pass. Checked
		 * here, before the overlay branch, so the case it guards is actually reachable. */
		assert(effect.slot() != EffectSlot::ToneMapping || !effect.producesOverlay());

		if ( m_owner->m_combinePass != nullptr && effect.producesOverlay() )
		{
			if ( !m_combineGroup.empty() && effect.readsChainColorUpstream(*m_context) )
			{
				this->flushCombineGroup();
			}

			if ( m_combineGroup.empty() )
			{
				m_combineGroupInput = m_currentTexture;
			}

			m_combineGroup.emplace_back(&effect);

			return;
		}

		this->flushCombineGroup();

		/* The census batch, before the first display-referred effect: the tone mapper, or the reserved
		 * PostToneMapping slot if the tone mapper does not run. Every counted image is final here, the
		 * overlay group above included. */
		if ( m_censusArmed && m_closesFrame && !m_censusRecorded && static_cast< size_t >(effect.slot()) >= static_cast< size_t >(EffectSlot::ToneMapping) )
		{
			this->recordCensusBatch(effect.slot() == EffectSlot::ToneMapping);

			m_censusRecorded = true;
		}

		const Vulkan::GPUProfiler::ScopedZone profilingZone{m_profiler, *m_commandBuffer, effect.label()};

		m_currentTexture = &effect.execute(*m_commandBuffer, *m_currentTexture, *m_context);
	}

	void
	PostProcessor::ChainRun::flushCombineGroup () noexcept
	{
		if ( m_combineGroup.empty() )
		{
			return;
		}

		this->recordGroupInternalPasses();
		this->recordSharedDenoise();
		this->recordGroupTemporalPasses();
		this->recordCombine();

		m_combineGroup.clear();
	}

	void
	PostProcessor::ChainRun::recordGroupInternalPasses () const noexcept
	{
		/* 1. Internal passes. Shared-denoise members record their traces only; the
		 * others record their full internal chain. Order across members is free: the
		 * upstream passes read the G-buffer and the FIXED group input color only. */
		for ( auto * effect : m_combineGroup )
		{
			if ( effect->usesSharedDenoise() )
			{
				const Vulkan::GPUProfiler::ScopedZone profilingZone{m_profiler, *m_commandBuffer, effect->label(), "trace"};

				effect->recordPreDenoisePasses(*m_commandBuffer, *m_combineGroupInput, *m_context);
			}
			else
			{
				const Vulkan::GPUProfiler::ScopedZone profilingZone{m_profiler, *m_commandBuffer, effect->label(), "internal"};

				effect->recordOverlayPasses(*m_commandBuffer, *m_combineGroupInput, *m_context);
			}
		}
	}

	std::vector< DenoisePass::GroupEntry >
	PostProcessor::ChainRun::takeDenoisePartition (std::vector< DenoisePass::GroupEntry > & denoiseGroup) noexcept
	{
		std::vector< DenoisePass::GroupEntry > partition;
		partition.reserve(denoiseGroup.size());

		const auto width = denoiseGroup.front().targetH != nullptr ? denoiseGroup.front().targetH->width() : 0;
		const auto height = denoiseGroup.front().targetH != nullptr ? denoiseGroup.front().targetH->height() : 0;

		for ( auto it = denoiseGroup.begin(); it != denoiseGroup.end(); )
		{
			if ( it->targetH == nullptr )
			{
				/* Dropped (and traced) — it must not starve the partition loop. */
				TraceError{ClassId} << "A denoise contribution ('" << (it->prefix != nullptr ? it->prefix : "?") << "') has no target !";

				it = denoiseGroup.erase(it);
			}
			else if ( it->targetH->width() == width && it->targetH->height() == height )
			{
				partition.emplace_back(std::move(*it));

				it = denoiseGroup.erase(it);
			}
			else
			{
				++it;
			}
		}

		return partition;
	}

	void
	PostProcessor::ChainRun::recordSharedDenoise () const noexcept
	{
		/* 2. The shared separable blur (one H + one V multi-target pass per RESOLUTION):
		 * effects keep their natural working resolution (some are pixel-doubling gated,
		 * some are unconditionally half-res), so the group is partitioned by extent and
		 * each partition gets its own H+V pair. */
		const Vulkan::GPUProfiler::ScopedZone profilingZone{m_profiler, *m_commandBuffer, "SharedDenoise"};

		std::vector< DenoisePass::GroupEntry > denoiseGroup;
		denoiseGroup.reserve(m_combineGroup.size());

		for ( auto * effect : m_combineGroup )
		{
			if ( effect->usesSharedDenoise() )
			{
				denoiseGroup.emplace_back(effect->denoiseContribution(*m_context));
			}
		}

		while ( !denoiseGroup.empty() )
		{
			const auto partition = takeDenoisePartition(denoiseGroup);

			if ( !m_owner->m_denoisePass->record(*m_commandBuffer, partition, *m_context) )
			{
				TraceError{ClassId} << "The shared denoise pass failed — the group's blur targets are stale !";
			}
		}
	}

	void
	PostProcessor::ChainRun::recordGroupTemporalPasses () const noexcept
	{
		/* 3. Post-denoise passes (temporal resolves, history copies). */
		for ( auto * effect : m_combineGroup )
		{
			if ( effect->usesSharedDenoise() )
			{
				const Vulkan::GPUProfiler::ScopedZone profilingZone{m_profiler, *m_commandBuffer, effect->label(), "temporal"};

				effect->recordPostDenoisePasses(*m_commandBuffer, *m_context);
			}
		}
	}

	void
	PostProcessor::ChainRun::recordCombine () noexcept
	{
		/* 4. The combine pass applies the whole group onto the chain color. */
		const Vulkan::GPUProfiler::ScopedZone profilingZone{m_profiler, *m_commandBuffer, "Combine"};

		std::vector< CombinePass::GroupEntry > contributions;
		contributions.reserve(m_combineGroup.size());

		for ( const auto * effect : m_combineGroup )
		{
			contributions.emplace_back(effect->combineContribution(*m_context));
		}

		m_currentTexture = &m_owner->m_combinePass->record(*m_commandBuffer, *m_combineGroupInput, contributions, *m_context, m_combineGroupIndex++);
	}

	void
	PostProcessor::ChainRun::recordCensusBatch (bool toneMapped) const noexcept
	{
		m_census->recordBatch(*m_commandBuffer, m_owner->m_renderer.currentFrameIndex(), *m_owner->m_grabPass, *m_currentTexture, toneMapped, m_owner->m_renderer.rayTracing().irradianceProbeVolume(), m_profiler);
	}

	bool
	PostProcessor::ChainRun::close () noexcept
	{
		this->flushCombineGroup();

		/* No tone mapper ran in the closing phase: the census counts the chain output as it is. */
		if ( m_censusArmed && m_closesFrame && !m_censusRecorded )
		{
			this->recordCensusBatch(false);
		}

		const auto * const grabPass = m_owner->m_grabPass.get();
		const bool chainProducedOutput = m_currentTexture != grabPass && m_currentTexture != nullptr;

		/* Pre-translucency half: the composited result goes BACK INTO THE SCENE COLOUR, so the
		 * material grab pass that follows captures a scene lit by its indirect diffuse, and the
		 * TranslucentGB pass draws over it. Nothing else of this call leaves a trace: the final
		 * descriptor keeps pointing wherever the previous frame left it until the closing half
		 * sets it. */
		if ( m_phase == ChainPhase::PreTranslucency )
		{
			if ( chainProducedOutput )
			{
				m_owner->recordWriteBack(*m_commandBuffer, *m_currentTexture);
			}

			return true;
		}

		/* Update only the current frame's descriptor set to point to the effect chain output
		 * instead of the raw grab pass, so the single-pass render uses the processed texture.
		 * Each frame-in-flight has its own descriptor set, avoiding conflicts with pending frames. */
		const auto frameIndex = m_owner->m_renderer.currentFrameIndex();
		const auto & descriptorSet = m_owner->m_descriptorSets[frameIndex];

		if ( chainProducedOutput )
		{
			return descriptorSet->writeCombinedImageSampler(
				0,
				*m_currentTexture->image(),
				*m_currentTexture->imageView(),
				*m_currentTexture->sampler()
			);
		}

		/* No effects ran, restore descriptor to grab pass. */
		return descriptorSet->writeCombinedImageSampler(
			0,
			*grabPass->image(),
			*grabPass->imageView(),
			*grabPass->sampler()
		);
	}

	OverflowCensus *
	PostProcessor::prepareFrameCensus () const noexcept
	{
		/* The overflow census (see OverflowCensus): ONE batch per frame, in the closing phase, right before the
		 * tone mapper (or after the last effect when none runs). Only on the HDR chain: the grab pass of an 8-bit
		 * chain cannot overflow. Both halves of a cut frame share the rendered-frame serial, so the traces the
		 * pre-translucency half notes are still there for the closing batch. Disarmed: one branch. */
		auto * const census = ( m_overflowCensus != nullptr && m_cachedRequiresHDR ) ? m_overflowCensus.get() : nullptr;

		if ( census != nullptr )
		{
			census->prepareFrame(m_renderer.renderedFrameSerial());
		}

		return census;
	}

	PostProcessor::ChainClock
	PostProcessor::chainFrameClock (bool closesFrame) const noexcept
	{
		/* Build push constants for the effect chain. */
		static const auto startTime = std::chrono::steady_clock::now();
		const auto now = std::chrono::steady_clock::now();
		const auto elapsedTime = std::chrono::duration< float >(now - startTime).count();

		/* Duration of the previous RENDERED frame: the chain's single source of truth for
		 * anything converting the per-frame velocity G-buffer into a physical duration (the
		 * motion blur shutter angle). Clamped so the first frame and any hitch (a stall, a
		 * breakpoint, a scene load) cannot produce an absurd exposure. */
		constexpr float MinDeltaTime{1.0F / 1000.0F};
		constexpr float MaxDeltaTime{1.0F / 15.0F};

		const auto deltaTime = m_lastChainFrameTime.time_since_epoch().count() == 0 ?
			MinDeltaTime :
			std::clamp(std::chrono::duration< float >(now - m_lastChainFrameTime).count(), MinDeltaTime, MaxDeltaTime);

		/* ⚠️ Once per FRAME, not per call: the two halves of a cut frame run milliseconds apart,
		 * and a motion blur reading that gap as the frame duration would smear nothing. */
		if ( closesFrame )
		{
			m_lastChainFrameTime = now;
		}

		return {.elapsedTime = elapsedTime, .deltaTime = deltaTime};
	}

	PostProcessor::ViewReconstructionBlock
	PostProcessor::writeViewReconstruction (const FrameView & frameView) const noexcept
	{
		/* The view reconstruction of the frame (ViewReconstructionGLSL): the matrices of the READ state, the ones that
		 * rendered the depth buffer, in this frame's buffer. The two halves of a cut frame write the same values; the
		 * frame's fence was waited before its slot is reused. */
		ViewReconstructionBlock block{};

		const auto frameIndex = m_renderer.currentFrameIndex();

		if ( frameIndex >= m_viewUBOs.size() )
		{
			return block;
		}

		const auto & projection = frameView.projectionMatrix();
		const auto inverseProjection = projection.inverse();
		const auto inverseRelativeViewProjection = (projection * frameView.infinityViewMatrix()).inverse();
		const auto & position = frameView.position();
		const auto previousClipFromRelative = frameView.previousProjectionMatrix() * frameView.previousViewMatrix() * Base::Math::Matrix< 4, float >::translation(position);

		ViewReconstructionGLSL::Data data{};

		std::copy_n(projection.data(), data.projection.size(), data.projection.begin());
		std::copy_n(inverseProjection.data(), data.inverseProjection.size(), data.inverseProjection.begin());
		std::copy_n(inverseRelativeViewProjection.data(), data.inverseRelativeViewProjection.size(), data.inverseRelativeViewProjection.begin());
		std::copy_n(previousClipFromRelative.data(), data.previousClipFromRelative.size(), data.previousClipFromRelative.begin());
		/* The FAST coefficients (ViewReconstructionGLSL, owner decision 2026-11-02): a marching effect records its
		 * Sparse variant when the projection has that layout, its Matrix variant otherwise. */
		block.sparse = ViewReconstructionGLSL::isSparseProjection(data.projection);

		if ( block.sparse )
		{
			ViewReconstructionGLSL::fillFastCoefficients(data);
		}

		data.cameraPosition = {position[Base::Math::X], position[Base::Math::Y], position[Base::Math::Z], 0.0F};

		if ( m_viewUBOs[frameIndex]->writeData(Vulkan::MemoryRegion{&data, sizeof(data)}) )
		{
			block.data = m_viewUBOs[frameIndex].get();
		}

		return block;
	}

	bool
	PostProcessor::executeIndirectPostProcessEffects (const Vulkan::CommandBuffer & commandBuffer, const PostProcessStack & stack, const FrameView & frameView, const Scenes::LightSet * lightSet, const Scenes::Component::Camera * activeCamera, float skyLuminance, const Scenes::AtmosphericMedium * medium, const Scenes::MediumVolumeSet * clouds, const Scenes::SeaLevelInterface * sea, ChainPhase phase) const noexcept
	{
		if ( !stack.hasEffects() || m_grabPass == nullptr || !m_grabPass->isCreated() )
		{
			return false;
		}

		/* The phase that CLOSES the frame: it owns the frame timing and the final descriptor.
		 * The pre-translucency half is an intermediate step whose output goes back into the
		 * scene colour, so it must touch neither. */
		const bool closesFrame = phase != ChainPhase::PreTranslucency;

		auto * const census = this->prepareFrameCensus();
		const auto clock = this->chainFrameClock(closesFrame);
		const auto mainRT = m_renderer.mainRenderTarget();
		const auto & extent = mainRT->extent();
		const auto viewBlock = this->writeViewReconstruction(frameView);

		/* The G-buffer of the frame: the GrabPass implements TextureInterface for its COLOR resources, a lightweight
		 * adapter exposes each other attachment. */
		const GBufferInputs inputs{*m_grabPass};

		/* The light of the sprites, for the passes which lay the air and for the reflections: they stand in the closing half alone. */
		const auto * const spriteLightTarget = closesFrame && inputs.reactive() != nullptr ? m_spriteLightTarget : nullptr;
		const SpriteLightAdapter spriteLight{spriteLightTarget, *m_grabPass};
		const auto * const spriteLightReadFrom = spriteLight.isCreated() ? spriteLightTarget : nullptr;

		/* Per-frame chain context: G-buffers, scene lighting, the active camera (single
		 * source of truth for the photographic options) and the frame push constants. */
		const IndirectPostProcessEffect::FrameContext context{
			.depth = inputs.depth(),
			.normals = inputs.normals(),
			.materialProperties = inputs.materialProperties(),
			.albedo = inputs.albedo(),
			.velocity = inputs.velocity(),
			.reactive = inputs.reactive(),
			.spriteLight = spriteLightReadFrom != nullptr && m_spritesHoldTheirAir ? &spriteLight : nullptr,
			.spritesInPicture = spriteLightReadFrom != nullptr ? &spriteLight : nullptr,
			.lightSet = lightSet,
			.camera = activeCamera,
			.skyLuminance = skyLuminance,
			.skyStarMask = m_skyStarMask,
			.ambientIlluminance = frameView.ambientIlluminance(),
			.medium = medium,
			.clouds = clouds,
			.sea = sea,
			/* The renderer's own frame state, not the scene's: the atmosphere THIS frame submitted. */
			.atmosphere = m_renderer.frameSkyAtmosphere(),
			.stars = m_renderer.frameStarField(),
			/* What THIS frame bound to trace, null when it does not. */
			.rayTracing = m_renderer.frameRayTracing(),
			/* The view of THIS frame, as the renderer made it from the scene's latch. */
			.frameView = &frameView,
			.view = viewBlock.data,
			.projectionJitter = mainRT->viewMatrices().projectionJitter(),
			.residualExposure = [this, &stack, activeCamera] {
				const auto toneMapping = stack.cameraToneMapping();

				return toneMapping != nullptr ? toneMapping->displayExposure(activeCamera) / m_framePreExposure : 0.0F;
			}(),
			.preExposure = m_framePreExposure,
			.shutterSpeed = [&stack, activeCamera] {
				if ( activeCamera == nullptr )
				{
					return 0.0F;
				}

				const auto toneMapping = stack.cameraToneMapping();

				return toneMapping != nullptr ? toneMapping->effectiveShutterSpeed(activeCamera) : activeCamera->shutterSpeed();
			}(),
			.constants = PushConstants{
				.frameWidth = static_cast< float >(extent.width),
				.frameHeight = static_cast< float >(extent.height),
				.time = clock.elapsedTime,
				.deltaTime = clock.deltaTime
			},
			.seaImmersion = sea != nullptr ? seaImmersionOf(frameView, *sea) : SeaImmersion::Clear,
			.viewProjectionSparse = viewBlock.sparse,
			.temporalDiscontinuity = m_frameTemporalDiscontinuity
		};

		/* What this frame offers the occupants of a slot, as it was recorded (the selection decided on the scene's
		 * state at the start of the frame). */
		const PostProcessStack::FrameCapabilities capabilities{
			.lightSet = lightSet,
			.clouds = clouds,
			.rayTracing = context.rayTracing != nullptr,
			.mainLight = lightSet != nullptr && lightSet->publishedMainLight(frameView.readStateIndex()).light != nullptr,
			.mainLightShadows = lightSet != nullptr && !lightSet->publishedMainLight(frameView.readStateIndex()).shadowsOff
		};

		if ( spriteLightReadFrom != nullptr )
		{
			spriteLightReadFrom->recordSpriteLightAccess(commandBuffer, true);
		}

		/* Execute each enabled effect in the chain: each one receives the output of the previous one (ChainRun). */
		ChainRun run{*this, commandBuffer, context, capabilities, census, phase};

		for ( const auto & effect : stack.effects() )
		{
			if ( run.accepts(effect.get()) )
			{
				run.record(*effect);
			}
		}

		const auto isClosed = run.close();

		if ( spriteLightReadFrom != nullptr )
		{
			spriteLightReadFrom->recordSpriteLightAccess(commandBuffer, false);
		}

		return isClosed;
	}

	/* GPU execution — single-pass camera lens effects. */

	void
	PostProcessor::captureDirectEffects (const DirectEffectList & effects) noexcept
	{
		bool overflow = false;

		m_frameEffects.clear();
		m_frameShaderEffects.clear();
		m_framePasses.clear();

		/* What the effects are at THIS frame: a program's key, its code and its values come from this one capture. */
		for ( const auto & effect : effects )
		{
			if ( effect == nullptr || !effect->isEnabled() )
			{
				continue;
			}

			/* NOTE: One limit for both families: there is never more passes than effects, nor than regions of values. */
			if ( m_frameEffects.size() + m_frameShaderEffects.size() >= MaxMergedEffects )
			{
				overflow = true;

				break;
			}

			if ( const auto * shaderEffect = effect->asShaderEffect(); shaderEffect != nullptr )
			{
				if ( this->captureShaderEffect(*shaderEffect) )
				{
					m_framePasses.emplace_back(DirectPass{.firstEffect = static_cast< uint32_t >(m_frameShaderEffects.size()) - 1, .effectCount = 1, .isShaderEffect = true});
				}

				continue;
			}

			const auto * merged = effect->asMerged();

			if ( merged == nullptr )
			{
				continue;
			}

			/* ⚠️ Every effect of a pass reads the SAME image. One that replaces the pixel by its own reading erased what the ones
			 * before it had done, without an error: the lens styles lost the anti-aliasing and the sharpening (2026-12-23). */
			if ( m_framePasses.empty() || m_framePasses.back().isShaderEffect || merged->overrideFragmentFetching() )
			{
				m_framePasses.emplace_back(DirectPass{.firstEffect = static_cast< uint32_t >(m_frameEffects.size())});
			}

			++m_framePasses.back().effectCount;

			merged->captureState(m_frameEffects.emplace_back(MergedEffectEntry{.effect = merged}).state);
		}

		if ( overflow && !m_mergedEffectsOverflowTraced )
		{
			TraceError{ClassId} << "The final image takes at most " << MaxMergedEffects << " display and lens effects: the next ones are not drawn !";
		}

		m_mergedEffectsOverflowTraced = overflow;
	}

	bool
	PostProcessor::captureShaderEffect (const ShaderEffect & effect) noexcept
	{
		const auto & resource = effect.resource();

		if ( resource == nullptr || !resource->isLoaded() || m_grabPass == nullptr )
		{
			return false;
		}

		this->buildShaderEffect(resource);

		auto source = resource->runningSource();

		/* NOTE: The images it requires come with the next scene target (Renderer): the effect waits for them. */
		if ( source == nullptr || ( resource->requiresDepth() && !m_grabPass->hasDepth() ) || ( resource->requiresNormals() && !m_grabPass->hasNormals() ) )
		{
			return false;
		}

		auto & entry = m_frameShaderEffects.emplace_back(ShaderEffectEntry{.resource = resource, .source = std::move(source)});

		effect.captureValues(entry.values);

		return true;
	}

	void
	PostProcessor::buildShaderEffect (const std::shared_ptr< ShaderEffectResource > & resource) noexcept
	{
		using BuildResult = ShaderEffectResource::BuildResult;

		const auto threadPool = m_primaryServices.threadPool();

		if ( m_shaderEffectBuilds == nullptr || threadPool == nullptr )
		{
			return;
		}

		auto content = resource->claimBuild();

		if ( content == nullptr )
		{
			return;
		}

		/* NOTE: Only the GLSL to SPIR-V half, by far the longest: it needs no render pass, which the render thread may retire
		 * meanwhile. The modules stay in the shader manager, where directPassProgram() finds them. The renderer outlives the
		 * job: onTerminate() waits for it. */
		auto build = [&renderer = m_renderer, resource, content, geometry = m_quadGeometry, sRGBTarget = m_renderer.swapChainEncodesSRGB()] (const std::stop_token & stopToken) {
			auto result = BuildResult::Compiled;

			/* The working images take the codes as they are; the final target may encode them. */
			for ( const auto encoded : {false, true} )
			{
				if ( encoded && !sRGBTarget )
				{
					continue;
				}

				if ( stopToken.stop_requested() )
				{
					result = BuildResult::Abandoned;

					break;
				}

				/* NOTE: No render target: only the pipeline reads it, and holding it here could destroy it away from the render
				 * thread. */
				Saphir::Generator::PostProcessing generator{nullptr, geometry};
				generator.setShaderEffect(resource, content);
				generator.setSRGBTarget(encoded);

				if ( !generator.compileShaders(renderer) )
				{
					result = BuildResult::Refused;

					break;
				}
			}

			if ( result == BuildResult::Refused )
			{
				TraceError{ClassId} << "The shader effect '" << resource->name() << "' does not compile: " << (resource->runningSource() != nullptr ? "its last valid version stays" : "it is not drawn") << " !";
			}

			resource->finishBuild(content, result);
		};

		if ( !threadPool->submit(*m_shaderEffectBuilds, std::move(build)) )
		{
			resource->finishBuild(content, BuildResult::Abandoned);
		}
	}

	bool
	PostProcessor::writeShaderEffectInputs (const DirectPass & pass, const Vulkan::DescriptorSet & descriptorSet) const noexcept
	{
		if ( !pass.isShaderEffect )
		{
			return true;
		}

		const auto & resource = *m_frameShaderEffects[pass.firstEffect].resource;

		if ( resource.requiresDepth() )
		{
			const auto frameIndex = m_renderer.currentFrameIndex();

			if (
				frameIndex >= m_viewUBOs.size() ||
				!descriptorSet.writeCombinedImageSampler(DepthBinding, *m_grabPass->depthImage(), *m_grabPass->depthImageView(), *m_grabPass->depthSampler()) ||
				!descriptorSet.writeUniformBufferObject(ViewBinding, *m_viewUBOs[frameIndex])
			)
			{
				return false;
			}
		}

		return !resource.requiresNormals() || descriptorSet.writeCombinedImageSampler(NormalsBinding, *m_grabPass->normalsImage(), *m_grabPass->normalsImageView(), *m_grabPass->normalsSampler());
	}

	bool
	PostProcessor::writeEffectValues (const DirectPass & pass, uint32_t passIndex, uint32_t frameIndex) const noexcept
	{
		if ( frameIndex >= m_effectValuesUBOs.size() || passIndex >= MaxMergedEffects )
		{
			return false;
		}

		if ( pass.isShaderEffect )
		{
			const auto & words = m_frameShaderEffects[pass.firstEffect].values;

			return m_effectValuesUBOs[frameIndex]->writeData(Vulkan::MemoryRegion{words.data(), sizeof(words), passIndex * sizeof(MergedEffectValues)});
		}

		MergedEffectValues values{};
		std::ptrdiff_t offset = 0;

		/* One effect after the other, without a gap: the order the generator numbers them in. */
		for ( const auto & entry : std::span{m_frameEffects}.subspan(pass.firstEffect, pass.effectCount) )
		{
			std::ranges::copy(entry.state.values(), std::next(values.begin(), offset));

			offset += static_cast< std::ptrdiff_t >(entry.state.values().size());
		}

		return m_effectValuesUBOs[frameIndex]->writeData(Vulkan::MemoryRegion{values.data(), sizeof(values), passIndex * sizeof(values)});
	}

	void
	PostProcessor::retireWorkingImages () noexcept
	{
		for ( auto & image : m_workingImages )
		{
			if ( image != nullptr )
			{
				/* NOTE: shared_ptr capture: retireAction() stores a std::function, which requires a copyable callable. */
				m_renderer.deferredDestructor().retireAction([retired = std::shared_ptr< IntermediateRenderTarget >{std::move(image)}] () {
					retired->destroy();
				});
			}
		}
	}

	bool
	PostProcessor::prepareWorkingPasses (size_t passCount) noexcept
	{
		const auto frameIndex = m_renderer.currentFrameIndex();

		/* NOTE: Display codes. 10 bits per channel cost what 8 cost, and leave room for an effect that stretches them. */
		constexpr auto WorkingFormat{VK_FORMAT_A2B10G10R10_UNORM_PACK32};

		const auto & extent = m_renderer.mainRenderTarget()->extent();

		if ( const auto & first = m_workingImages.front(); first != nullptr && ( first->width() != extent.width || first->height() != extent.height ) )
		{
			this->retireWorkingImages();
		}

		for ( size_t index = 0; index < std::min(passCount - 1, WorkingImageCount); ++index )
		{
			auto & image = *std::next(m_workingImages.begin(), static_cast< std::ptrdiff_t >(index));

			if ( image != nullptr )
			{
				continue;
			}

			auto newImage = std::make_unique< IntermediateRenderTarget >();
			newImage->setMemoryFamily(Vulkan::MemoryFamily::FrameTarget, ClassId);

			if ( !newImage->create(m_renderer, extent.width, extent.height, WorkingFormat, "DirectEffects" + std::to_string(index)) )
			{
				return false;
			}

			image = std::move(newImage);
		}

		/* The first pass binds the frame's own set (m_descriptorSets): one less than the passes. */
		if ( m_workingDescriptorSets.size() <= frameIndex )
		{
			m_workingDescriptorSets.resize(frameIndex + 1);
		}

		auto & descriptorSets = m_workingDescriptorSets[frameIndex];

		while ( descriptorSets.size() < passCount - 1 )
		{
			const auto passIndex = descriptorSets.size() + 1;
			const auto descriptorSetLayout = getDescriptorSetLayout(m_renderer.layoutManager());

			if ( descriptorSetLayout == nullptr )
			{
				return false;
			}

			auto descriptorSet = std::make_unique< Vulkan::DescriptorSet >(m_renderer.descriptorPool(), descriptorSetLayout);
			descriptorSet->setIdentifier(ClassId, "DirectEffects-F" + std::to_string(frameIndex) + "-P" + std::to_string(passIndex), "DescriptorSet");

			if ( !descriptorSet->create() || !descriptorSet->writeUniformBufferObject(EffectValuesBinding, *m_effectValuesUBOs[frameIndex], static_cast< uint32_t >(passIndex)) )
			{
				return false;
			}

			descriptorSets.emplace_back(std::move(descriptorSet));
		}

		/* The images may have been made again since this frame slot was last used, whose fence was waited. */
		for ( size_t passIndex = 1; passIndex < passCount; ++passIndex )
		{
			if (
				!descriptorSets[passIndex - 1]->writeCombinedImageSampler(0, **std::next(m_workingImages.cbegin(), static_cast< std::ptrdiff_t >((passIndex - 1) % WorkingImageCount))) ||
				!this->writeShaderEffectInputs(m_framePasses[passIndex], *descriptorSets[passIndex - 1])
			)
			{
				return false;
			}
		}

		return true;
	}

	void
	PostProcessor::prepareDirectPostProcessEffects (const Vulkan::CommandBuffer & commandBuffer, const DirectEffectList & effects, const FrameView * frameView) noexcept
	{
		const auto frameIndex = m_renderer.currentFrameIndex();

		m_finalPass = {};
		m_finalDescriptorSet = frameIndex < m_descriptorSets.size() ? m_descriptorSets[frameIndex].get() : nullptr;

		this->captureDirectEffects(effects);

		const auto & passes = m_framePasses;

		const auto workingPasses = passes.size() > 1;

		if ( workingPasses )
		{
			m_workingImagesIdleFrames = 0;
		}
		else if ( m_workingImages.front() != nullptr && ++m_workingImagesIdleFrames > WorkingImagesIdleLimit )
		{
			this->retireWorkingImages();
		}

		if ( passes.empty() || m_finalDescriptorSet == nullptr )
		{
			return;
		}

		for ( uint32_t passIndex = 0; passIndex < passes.size(); ++passIndex )
		{
			if ( !this->writeEffectValues(passes[passIndex], passIndex, frameIndex) )
			{
				TraceError{ClassId} << "Unable to write the values of the merged effects: the image is drawn without them !";

				return;
			}
		}

		/* The view the depth is read through. The chain wrote the same one, if it ran. */
		if ( frameView != nullptr && std::ranges::any_of(m_frameShaderEffects, [] (const auto & entry) {return entry.resource->requiresDepth();}) )
		{
			static_cast< void >(this->writeViewReconstruction(*frameView));
		}

		if ( !this->writeShaderEffectInputs(passes.front(), *m_finalDescriptorSet) )
		{
			TraceError{ClassId} << "Unable to give its inputs to an effect written in a file: the image is drawn without the effects !";

			return;
		}

		/* What is drawn if the working passes cannot be: the first pass alone, in the final one. */
		m_finalPass = passes.front();

		if ( !workingPasses )
		{
			m_workingPassFailureTraced = false;

			return;
		}

		const auto fail = [this, &passes] () noexcept {
			if ( !std::exchange(m_workingPassFailureTraced, true) )
			{
				TraceError{ClassId} << "Unable to prepare the working passes of the effects: only " << passes.front().effectCount << " of the " << (m_frameEffects.size() + m_frameShaderEffects.size()) << " effects are drawn !";
			}
		};

		if ( !this->prepareWorkingPasses(passes.size()) )
		{
			fail();

			return;
		}

		const Vulkan::GPUProfiler::ScopedZone profilingZone{m_renderer.gpuProfiler(), commandBuffer, "DirectEffects"};
		const auto & workingSets = m_workingDescriptorSets[frameIndex];
		/* NOTE: A program is keyed by its render pass: every working pass takes the one of the first image, which is compatible
		 * with the other's, or each effect would be compiled for both. */
		const auto * programFramebuffer = &m_workingImages.front()->framebuffer();
		const auto * descriptorSet = m_finalDescriptorSet;

		for ( size_t passIndex = 0; passIndex + 1 < passes.size(); ++passIndex )
		{
			const auto & target = **std::next(m_workingImages.cbegin(), static_cast< std::ptrdiff_t >(passIndex % WorkingImageCount));
			const auto program = this->directPassProgram(passes[passIndex], programFramebuffer, false);

			if ( program == nullptr )
			{
				fail();

				return;
			}

			target.beginRenderPass(commandBuffer);

			this->drawDirectPass(commandBuffer, *program, *descriptorSet);

			target.endRenderPass(commandBuffer);

			/* NOTE: The render pass declares this dependency already; MoltenVK needs it said between two of its encoders
			 * (IndirectPostProcessEffect::recordFullscreenPass()). */
			commandBuffer.pipelineBarrier(
				Vulkan::Sync::ImageMemoryBarrier{*target.image(), VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
				VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
				VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
			);

			descriptorSet = workingSets[passIndex].get();
		}

		m_finalPass = passes.back();
		m_finalDescriptorSet = descriptorSet;
		m_workingPassFailureTraced = false;
	}

	std::shared_ptr< Saphir::Program >
	PostProcessor::directPassProgram (const DirectPass & pass, const Vulkan::Framebuffer * framebuffer, bool sRGBTarget) const noexcept
	{
		const auto effects = pass.isShaderEffect ? std::span< const MergedEffectEntry >{} : std::span< const MergedEffectEntry >{m_frameEffects}.subspan(pass.firstEffect, pass.effectCount);
		const auto renderTarget = m_renderer.mainRenderTarget();

		/* The Renderer::m_programs cache deduplicates: same render pass + same effects = cache hit. */
		Saphir::Generator::PostProcessing generator{renderTarget, m_quadGeometry};
		generator.setEffects(effects);

		if ( pass.isShaderEffect )
		{
			const auto & entry = m_frameShaderEffects[pass.firstEffect];

			generator.setShaderEffect(entry.resource, entry.source);
		}

		generator.setSRGBTarget(sRGBTarget);

		if ( framebuffer != nullptr )
		{
			generator.setPipelineFramebuffer(framebuffer);
		}

		if ( generator.generateShaderProgram(m_renderer) )
		{
			return generator.shaderProgram();
		}

		/* NOTE: Asked at every frame: a failure the renderer remembers was reported when it happened. */
		const auto reported = generator.isKnownFailure();

		if ( !reported )
		{
			TraceError{ClassId} << "Unable to generate the post-processing shader program !";
		}

		/* The program WITHOUT effects is the one that failed: nothing to fall back to. */
		if ( pass.effectCount == 0 )
		{
			return nullptr;
		}

		/* The picture is not lost with its effects: the pass falls back to the program WITHOUT effects (the image shown
		 * unchanged), which no effect can break. Without it, nothing reaches the screen. */
		Saphir::Generator::PostProcessing fallbackGenerator{renderTarget, m_quadGeometry};
		fallbackGenerator.setSRGBTarget(sRGBTarget);

		if ( framebuffer != nullptr )
		{
			fallbackGenerator.setPipelineFramebuffer(framebuffer);
		}

		if ( !fallbackGenerator.generateShaderProgram(m_renderer) )
		{
			if ( !fallbackGenerator.isKnownFailure() )
			{
				TraceError{ClassId} << "Unable to generate the post-processing shader program without effects either: the final image cannot be drawn !";
			}

			return nullptr;
		}

		if ( !reported )
		{
			TraceWarning{ClassId} << "The final image is drawn WITHOUT " << pass.effectCount << " of its display and lens effect(s): their program could not be generated (Core.RendererService.retryFailedPrograms() tries again).";
		}

		return fallbackGenerator.shaderProgram();
	}

	void
	PostProcessor::drawDirectPass (const Vulkan::CommandBuffer & commandBuffer, const Saphir::Program & program, const Vulkan::DescriptorSet & descriptorSet) const noexcept
	{
		commandBuffer.bind(*program.graphicsPipeline());

		/* Set dynamic viewport and scissor based on current render target extent. */
		const auto & extent = m_renderer.mainRenderTarget()->extent();

		const VkViewport viewport{
			.x = 0.0F,
			.y = 0.0F,
			.width = static_cast< float >(extent.width),
			.height = static_cast< float >(extent.height),
			.minDepth = 0.0F,
			.maxDepth = 1.0F
		};
		vkCmdSetViewport(commandBuffer.handle(), 0, 1, &viewport);

		const VkRect2D scissor{
			.offset = {
				.x = 0,
				.y = 0
			},
			.extent = {
				.width = extent.width,
				.height = extent.height
			}
		};
		vkCmdSetScissor(commandBuffer.handle(), 0, 1, &scissor);

		const PushConstants pc{
			.frameWidth = static_cast< float >(extent.width),
			.frameHeight = static_cast< float >(extent.height),
			/* The grain, the flicker, the tape noise: they stand still with the picture of a pause. */
			.time = std::chrono::duration< float >(m_renderer.animationTime()).count(),
			/* Direct (lens) chain: no temporal consumer, no frame delta needed. */
			.deltaTime = 0.0F
		};

		vkCmdPushConstants(
			commandBuffer.handle(),
			program.pipelineLayout()->handle(),
			VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
			0,
			sizeof(PushConstants),
			&pc
		);

		commandBuffer.bind(descriptorSet, *program.pipelineLayout(), VK_PIPELINE_BIND_POINT_GRAPHICS, 0);

		/* Bind and draw the fullscreen quad. */
		commandBuffer.bind(*m_quadGeometry, 0);
		commandBuffer.draw(*m_quadGeometry, 0, 1);
	}

	bool
	PostProcessor::executeDirectPostProcessEffects (const Vulkan::CommandBuffer & commandBuffer) const noexcept
	{
		if ( m_finalDescriptorSet == nullptr )
		{
			return false;
		}

		/* The post-process framebuffer (single-sample). */
		const auto program = this->directPassProgram(m_finalPass, m_renderer.overlayFramebuffer(), m_renderer.swapChainEncodesSRGB());

		if ( program == nullptr )
		{
			return false;
		}

		this->drawDirectPass(commandBuffer, *program, *m_finalDescriptorSet);

		return true;
	}

	/* Static. */

	std::shared_ptr< Vulkan::DescriptorSetLayout >
	PostProcessor::getDescriptorSetLayout (Vulkan::LayoutManager & layoutManager) noexcept
	{
		auto descriptorSetLayout = layoutManager.getDescriptorSetLayout(ClassId);

		if ( descriptorSetLayout == nullptr )
		{
			descriptorSetLayout = layoutManager.prepareNewDescriptorSetLayout(ClassId);
			descriptorSetLayout->setIdentifier(ClassId, ClassId, "DescriptorSetLayout");

			descriptorSetLayout->declareCombinedImageSampler(0, VK_SHADER_STAGE_FRAGMENT_BIT);
			descriptorSetLayout->declareCombinedImageSampler(1, VK_SHADER_STAGE_FRAGMENT_BIT);
			descriptorSetLayout->declareCombinedImageSampler(2, VK_SHADER_STAGE_FRAGMENT_BIT);
			descriptorSetLayout->declareCombinedImageSampler(3, VK_SHADER_STAGE_FRAGMENT_BIT);
			descriptorSetLayout->declareUniformBuffer(EffectValuesBinding, VK_SHADER_STAGE_FRAGMENT_BIT);
			descriptorSetLayout->declareUniformBuffer(ViewBinding, VK_SHADER_STAGE_FRAGMENT_BIT);

			if ( !layoutManager.createDescriptorSetLayout(descriptorSetLayout) )
			{
				return nullptr;
			}
		}

		return descriptorSetLayout;
	}
}
