/*
 * src/Graphics/Renderer.cpp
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

#include "Renderer.hpp"

/* Project configuration. */
#include "emeraude_config.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <numbers>
#include <ranges>
#include <ratio>
#include <span>
#include <string>
#include <thread>
#include <utility>

/* Local inclusions. */
#include "Arguments.hpp"
#include "BlobTrait.hpp"
#include "Compute/IBLBaker.hpp"
#include "DummyColorProjectionTexture.hpp"
#include "DummyShadowTexture.hpp"
#include "Effects/Camera/ToneMapping.hpp"
#include "FastJSON.hpp"
#include "FaultInjection.hpp"
#include "FileSystem.hpp"
#include "FrameView.hpp"
#include "GrabPass.hpp"
#include "Graphics/Air.hpp"
#include "Graphics/AirGrid.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/CubemapResource.hpp"
#include "Graphics/DeferredLightResolve.hpp"
#include "Graphics/DepthConvention.hpp"
#include "Graphics/Effects/Shared/ViewReconstructionGLSL.hpp"
#include "Graphics/ExternalInput.hpp"
#include "Graphics/FrameCapture.hpp"
#include "Graphics/FrameDiagnostics.hpp"
#include "Graphics/Geometry/Interface.hpp"
#include "Graphics/PathDebugOverlay.hpp"
#include "Graphics/PerceptualQualityFactor.hpp"
#include "Graphics/PostProcessor.hpp"
#include "Graphics/RayTracing.hpp"
#include "Graphics/RayTracingFrame.hpp"
#include "Graphics/Recorder.hpp"
#include "Graphics/Renderable/AbstractBackground.hpp"
#include "Graphics/Renderable/DynamicSkyResource.hpp"
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "Graphics/RendererFrameScope.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/SelectionOutline.hpp"
#include "Graphics/SharedUBOManager.hpp"
#include "Graphics/SkyAtmosphere.hpp"
#include "Graphics/SkyEnvironment.hpp"
#include "Graphics/SkyStarField.hpp"
#include "Graphics/StarCatalogueResource.hpp"
#include "Graphics/TextureCache.hpp"
#include "Graphics/TextureCompressor.hpp"
#include "Graphics/Types.hpp"
#include "Graphics/VertexBufferFormatManager.hpp"
#include "Graphics/ViewMatrices2DUBO.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "IBLTexture.hpp"
#include "IO/IO.hpp"
#include "IrradianceProbeVolume.hpp"
#include "LTCTexture.hpp"
#include "Material/Interface.hpp"
#include "Material/SkyAtmosphereResource.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"
#include "MDI/BatchBuilder.hpp"
#include "OverflowCensus.hpp"
#include "Overlay/Manager.hpp"
#include "PostProcessStack.hpp"
#include "PrimaryServices.hpp"
#include "Resources/Manager.hpp"
#include "Saphir/Program.hpp"
#include "SceneRenderTarget.hpp"
#include "Scenes/AtmosphericMedium.hpp"
#include "Scenes/BindlessTextureSet.hpp"
#include "Scenes/Component/Camera.hpp"
#include "Scenes/Editor/Manager.hpp"
#include "Scenes/LightSet.hpp"
#include "Scenes/MediumVolumeSet.hpp"
#include "Scenes/Scene.hpp"
#include "Scenes/SceneInstanceTransforms.hpp"
#include "Scenes/SeaLevelInterface.hpp"
#include "Scenes/SkippedLights.hpp"
#include "Scenes/SkyState.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "TextureResource/TextureCubemap.hpp"
#include "Tracer.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/DescriptorPool.hpp"
#include "Vulkan/Framebuffer.hpp"
#include "Vulkan/GPUProfiler.hpp"
#include "Vulkan/GraphicsPipeline.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/Instance.hpp"
#include "Vulkan/PhysicalDevice.hpp"
#include "Vulkan/PipelineLayout.hpp"
#include "Vulkan/Queue.hpp"
#include "Vulkan/RenderPass.hpp"
#include "Vulkan/Sampler.hpp"
#include "Vulkan/Surface.hpp"
#include "Vulkan/SwapChain.hpp"
#include "Vulkan/Sync/Fence.hpp"
#include "Vulkan/Sync/GlobalMemoryBarrier.hpp"
#include "Vulkan/Sync/Semaphore.hpp"
#include "Vulkan/Types.hpp"
#include "Window.hpp"

/* Forward declarations. */
namespace EmEn::Scenes::Component
{
}

namespace EmEn::Vulkan
{
	class TextureInterface;
}

namespace
{
	/** @brief Empty lens effects list for the passthrough shader case. */
	const std::vector< std::shared_ptr< EmEn::Graphics::DirectPostProcessEffect > > EmptyLensEffects{};

	/**
	 * @brief Returns the luminance of a scene's background in nits, or 0 when it has none.
	 * @note The sky is a LIGHT SOURCE for the ray-traced GI, not merely a backdrop: this scalar
	 * is what the escaping rays turn into radiance. Zero means "no sky", which matters because
	 * the bindless environment slot the shader samples always holds SOMETHING (the engine
	 * default cubemap when a scene declares no background).
	 * @param scene A pointer to the scene, may be nullptr.
	 * @return float
	 */
	float
	sceneSkyLuminance (const EmEn::Scenes::Scene * scene) noexcept
	{
		if ( scene == nullptr )
		{
			return 0.0F;
		}

		const auto background = scene->background();

		return background != nullptr ? background->luminance() : 0.0F;
	}

	/**
	 * @brief Returns the scene's in-texture celestial body mask for the traced sky lookups (direction, cone half-angle;
	 * w = 0 when the scene has none). The SAME mask as its IBL bake: the body's light reaches the scene through the
	 * analytic directional light, with shadows (Graphics/Effects/Shared/StarMaskGLSL.hpp).
	 * @param scene A pointer to the scene, may be nullptr.
	 * @return std::array< float, 4 >
	 */
	std::array< float, 4 >
	sceneStarMask (const EmEn::Scenes::Scene * scene) noexcept
	{
		if ( scene == nullptr )
		{
			return {0.0F, 0.0F, 0.0F, 0.0F};
		}

		const auto mask = scene->environmentStarMask();

		return {mask.direction[0], mask.direction[1], mask.direction[2], mask.halfAngleRadians};
	}

	/**
	 * @brief Returns the scene's participating medium, or nullptr when it declares none.
	 * @note The medium is a property of the SCENE, like its gravity — not of whichever effect
	 * happens to integrate it. Null when the scene is a vacuum, which is the default and therefore
	 * what every existing scene gets: an effect reading null must behave exactly as before.
	 * @param scene A pointer to the scene, may be nullptr.
	 * @return const EmEn::Scenes::AtmosphericMedium *
	 */
	const EmEn::Scenes::AtmosphericMedium *
	sceneAtmosphericMedium (const EmEn::Scenes::Scene * scene) noexcept
	{
		if ( scene == nullptr )
		{
			return nullptr;
		}

		const auto & medium = scene->atmosphericMedium();

		return medium.isEnabled() ? &medium : nullptr;
	}

	/**
	 * @brief Returns the scene's sea when it declares its water, or nullptr.
	 * @note Null is the "no underwater view" flag, the medium's contract: no sea, or a sea that declares no water.
	 * @param scene A pointer to the scene, may be nullptr.
	 * @return const EmEn::Scenes::SeaLevelInterface *
	 */
	const EmEn::Scenes::SeaLevelInterface *
	sceneDeclaredSea (const EmEn::Scenes::Scene * scene) noexcept
	{
		if ( scene == nullptr )
		{
			return nullptr;
		}

		const auto * sea = scene->seaLevel().get();

		return sea != nullptr && sea->waterMedium() != nullptr ? sea : nullptr;
	}

	/**
	 * @brief Returns the scene's local media, its clouds and its flames, or nullptr when it holds none.
	 * @note Null is the "nothing to march" flag, the medium's contract: the pass is skipped on it.
	 * @param scene A pointer to the scene, may be nullptr.
	 * @return const EmEn::Scenes::MediumVolumeSet *
	 */
	const EmEn::Scenes::MediumVolumeSet *
	sceneMediumVolumeSet (const EmEn::Scenes::Scene * scene) noexcept
	{
		if ( scene == nullptr )
		{
			return nullptr;
		}

		const auto & clouds = scene->mediumVolumeSet();

		return clouds.empty() ? nullptr : &clouds;
	}

	/**
	 * @brief Adopts into the scene's bindless set the IBL set an IMMEDIATE sky cycle completed in the command buffer
	 * just submitted, so that it lights THIS frame — the one whose sky and sun jumped. Left to the scene's next logic
	 * cycle, one or two frames rendered the night sky over the day IBL (graphics doc 42 § The environment, point 7).
	 * @note RENDER THREAD, right after SkyEnvironment::onSubmitted(true). The bake precedes the frame's submission on the
	 * same queue and its closing barriers make it readable by every later command.
	 * @param scene A writable reference to the scene (its bindless set).
	 * @param environment A reference to the sky's environment.
	 * @param environmentBefore The scene's environment cubemap read before its background (see
	 * BindlessTextureSet::adoptSkyEnvironment()).
	 */
	void
	adoptImmediateSkyEnvironment (EmEn::Scenes::Scene & scene, const EmEn::Graphics::SkyEnvironment & environment, const std::shared_ptr< EmEn::Vulkan::TextureInterface > & environmentBefore) noexcept
	{
		const auto & immediate = environment.releasedImmediateSet();

		if ( !immediate.has_value() )
		{
			return;
		}

		if ( !scene.bindlessTextureSet().adoptSkyEnvironment(environmentBefore, immediate->environment, immediate->irradiance, immediate->prefiltered) )
		{
			EmEn::TraceDebug{EmEn::Graphics::Renderer::ClassId} << "The sky's immediate IBL set was not adopted by the renderer: the environment changed during the frame (the scene adopts it on its next logic cycle).";
		}
	}

	/**
	 * @brief Composes the effect list of the FINAL fullscreen pass: the scene stack's
	 * display effects (AA, sharpening) followed by the camera's lens effects.
	 * @note Returns the camera list unchanged (no allocation) when the stack declares no
	 * display effect; the returned list feeds the per-frame snapshot slot, which retains
	 * it for the in-flight frame.
	 * @param stack A pointer to the scene post-process stack, may be nullptr.
	 * @param camera A pointer to the active camera, may be nullptr.
	 * @return std::shared_ptr< const EmEn::Graphics::DirectEffectList >
	 */
	std::shared_ptr< const EmEn::Graphics::DirectEffectList >
	composeFinalPassEffects (const EmEn::Graphics::PostProcessStack * stack, const EmEn::Scenes::Component::Camera * camera) noexcept
	{
		std::shared_ptr< const EmEn::Graphics::DirectEffectList > lensEffects;

		if ( camera != nullptr )
		{
			lensEffects = camera->lensEffects();
		}

		if ( stack == nullptr || !stack->hasDisplayEffects() )
		{
			return lensEffects;
		}

		const auto & displayEffects = stack->displayEffects();

		auto combined = std::make_shared< EmEn::Graphics::DirectEffectList >();
		combined->reserve(displayEffects.size() + (lensEffects != nullptr ? lensEffects->size() : 0));
		combined->insert(combined->end(), displayEffects.begin(), displayEffects.end());

		if ( lensEffects != nullptr )
		{
			combined->insert(combined->end(), lensEffects->begin(), lensEffects->end());
		}

		return combined;
	}

	/**
	 * @brief Returns what the display effects of the scene and the lens effects of the camera read beside the image.
	 * @note A disabled effect counts, as in the chain: enabling it must not make the scene target again.
	 * @param stack The post-process stack of the scene. nullptr allowed.
	 * @param camera The active camera. nullptr allowed.
	 * @return EmEn::Graphics::Renderer::FinalPassRequirements
	 */
	EmEn::Graphics::Renderer::FinalPassRequirements
	finalPassRequirements (const EmEn::Graphics::PostProcessStack * stack, const EmEn::Scenes::Component::Camera * camera) noexcept
	{
		EmEn::Graphics::Renderer::FinalPassRequirements requirements;

		const auto collect = [&requirements] (const auto & effects) {
			for ( const auto & effect : effects )
			{
				requirements.depth = requirements.depth || ( effect != nullptr && effect->requiresDepth() );
				requirements.normals = requirements.normals || ( effect != nullptr && effect->requiresNormals() );
			}
		};

		if ( stack != nullptr )
		{
			collect(stack->displayEffects());
		}

		if ( const auto lensEffects = camera != nullptr ? camera->lensEffects() : nullptr; lensEffects != nullptr )
		{
			collect(*lensEffects);
		}

		return requirements;
	}
}

namespace EmEn::Graphics
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Base::PixelFactory;
	using namespace Vulkan;
	using namespace Saphir;

	Renderer::Renderer (PrimaryServices & primaryServices, Resources::Manager & resourcesManager, Instance & instance, Window & window) noexcept
		: ServiceInterface{ClassId},
		ControllableTrait{ClassId},
		m_primaryServices{primaryServices},
		m_resourcesManager{resourcesManager},
		m_vulkanInstance{instance},
		m_window{window},
		m_shaderManager{primaryServices},
		m_sharedUBOManager{*this},
		m_bindlessTextureManager{*this},
		m_debugMode{m_vulkanInstance.isDebugModeEnabled()}
	{
		/* Framebuffer clear color value. */
		this->setClearColor(Black);

		/* Framebuffer clear depth/stencil values. */
		this->setClearDepthStencilValues(farPlaneDepth(ViewDepthConvention), 0);

		this->observe(&m_window);
	}

	Renderer::~Renderer ()
	{
		/* NOTE: The device outlives the renderer (the Vulkan instance owns it): never leave it a dangling queue. */
		if ( m_device != nullptr )
		{
			m_device->setDeferredDestructor(nullptr);
		}
	}

	void
	Renderer::enableTBNSpaceRendering (bool state) noexcept
	{
		if ( state && !this->isTBNSpaceRenderingAvailable() )
		{
			Tracer::warning(ClassId, "The TBN space rendering needs the geometry shader stage, which the device does not enable: request refused.");

			return;
		}

		m_TBNSpaceRenderingEnabled.store(state, std::memory_order_relaxed);
	}

	bool
	Renderer::isTBNSpaceRenderingAvailable () const noexcept
	{
		return m_device != nullptr && m_device->geometryShaderEnabled();
	}

	bool
	Renderer::initializeSubServices () noexcept
	{
		/* Initialize the graphics shader manager, compiling for the device's effective Vulkan version. */
		m_shaderManager.setTargetAPIVersion(m_device->apiVersion());

		if ( m_shaderManager.initialize(m_subServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_shaderManager.name() << " service up!";
		}
		else
		{
			TraceFatal{ClassId} <<
				m_shaderManager.name() << " service failed to execute!" "\n"
				"The engine is unable to produce GLSL shaders!";

			return false;
		}

		/* Initialize a transfer manager for graphics. */
		m_transferManager.setDevice(m_device);

		if ( m_transferManager.initialize(m_subServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_transferManager.name() << " service up!";
		}
		else
		{
			TraceFatal{ClassId} << m_transferManager.name() << " service failed to execute!";

			return false;
		}

		/* Initialize the layout manager for graphics. */
		m_layoutManager.setDevice(m_device);

		if ( m_layoutManager.initialize(m_subServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_layoutManager.name() << " service up!";
		}
		else
		{
			TraceFatal{ClassId} << m_layoutManager.name() << " service failed to execute!";

			return false;
		}

		/* Initialize a shared UBO manager for graphics. */
		m_sharedUBOManager.setDevice(m_device);

		if ( m_sharedUBOManager.initialize(m_subServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_sharedUBOManager.name() << " service up!";
		}
		else
		{
			TraceFatal{ClassId} << m_sharedUBOManager.name() << " service failed to execute!";

			return false;
		}

		/* Initialize the bindless textures manager (the scene renderer's: descriptor indexing, Vulkan 1.2). Below the
		 * scene-rendering target the engine draws the overlay only and never starts it (usable() stays false). */
		if ( !m_vulkanInstance.sceneRenderingEnabled() )
		{
			/* NOTE: Not even given the device: only its terminate() releases it, and a service never started is never
			 * terminated (the device would outlive the renderer). */
			TraceInfo{ClassId} << m_bindlessTextureManager.name() << " not started: the targeted Vulkan version draws the overlay only.";
		}
		else if ( m_bindlessTextureManager.setDevice(m_device); m_bindlessTextureManager.initialize(m_subServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_bindlessTextureManager.name() << " service up!";
		}
		else
		{
			TraceFatal{ClassId} << m_bindlessTextureManager.name() << " service failed to execute!";

			return false;
		}

		/* Initialize vertex buffer format manager. */
		if ( m_vertexBufferFormatManager.initialize(m_subServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_vertexBufferFormatManager.name() << " service up!";
		}
		else
		{
			TraceFatal{ClassId} << m_vertexBufferFormatManager.name() << " service failed to execute!";

			return false;
		}

		/* Initialize the BC7 texture compressor. It must come BEFORE the texture cache, which
		 * delegates to it on a miss. */
		if ( m_textureCompressor.initialize(m_subServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_textureCompressor.name() << " service up!";
		}
		else
		{
			TraceWarning{ClassId} << m_textureCompressor.name() << " service failed to execute! Textures will not be BC7 compressed.";
		}

		/* Initialize the texture disk cache. */
		if ( m_textureCache.initialize(m_subServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_textureCache.name() << " service up!";
		}
		else
		{
			TraceWarning{ClassId} << m_textureCache.name() << " service failed to execute! Textures will be compressed at every launch.";
		}

		/* Initialize post-processor. */
		if ( m_postProcessor.initialize(m_subServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_postProcessor.name() << " service up!";
		}
		else
		{
			TraceWarning{ClassId} << m_postProcessor.name() << " service failed or disabled at startup!";
		}

		/* Initialize video input. */
		if ( m_externalInput.initialize(m_subServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_externalInput.name() << " service up!";
		}
		else
		{
			TraceWarning{ClassId} << m_externalInput.name() << " service failed or disabled at startup!";
		}

		/* Initialize video recorder. */
		if ( m_recorder.initialize(m_subServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_recorder.name() << " service up!";
		}
		else
		{
			TraceWarning{ClassId} << m_recorder.name() << " service failed or disabled at startup!";
		}

		return true;
	}

	void
	Renderer::createDefaultResources (Resources::Manager & resources) noexcept
	{
		/* NOTE: As a default resource, we use a synchronous loading here. */
		m_defaultTextureCubemap = resources.container< TextureResource::TextureCubemap >()
			->getOrCreateResourceSync(DefaultTextureCubemapName, [&resources] (TextureResource::TextureCubemap & texture) {
				/* Create a small 16x16 black cubemap. */
				const auto blackCubemap = resources.container< CubemapResource >()
					->getOrCreateResourceSync(DefaultTextureCubemapName, [] (CubemapResource & cubemap) {
						return cubemap.load(Black, 16);
					});

				return texture.load(blackCubemap);
			});

		/* Initialize every frame's IBL group (environment, irradiance, prefiltered) with the default cubemap: no slot is
		 * ever sampled undefined, even before the first scene's sync. */
		if ( m_bindlessTextureManager.usable() && m_defaultTextureCubemap != nullptr )
		{
			bool initialized = true;

			for ( uint32_t slot = 0; slot < BindlessTextureManager::IBLReservedCubeSlots; ++slot )
			{
				initialized = m_bindlessTextureManager.updateTextureCube(slot, *m_defaultTextureCubemap) && initialized;
			}

			if ( initialized )
			{
				TraceSuccess{ClassId} << "Bindless IBL slots (" << BindlessTextureManager::IBLReservedCubeSlots << ") initialized with the default cubemap.";
			}
		}

		/* NOTE: What follows serves the scene renderer only (image-based lighting, the scene's dummy shadow and projection
		 * textures, the LTC tables; every consumer is a scene and checks for null): below its target (overlay only) none
		 * of it exists. */
		if ( !m_vulkanInstance.sceneRenderingEnabled() )
		{
			return;
		}

		/* The IBL baker is persistent: the LUT is baked once here, the per-environment
		 * assets are re-baked at every sky change (Scene::updateEnvironmentIBL). */
		m_iblBaker = std::make_unique< Compute::IBLBaker >(m_device, m_shaderManager);

		/* Bake the split-sum BRDF LUT (IBL) and publish it to the bindless 2D table.
		 * Environment-independent: baked once for the whole application lifetime. */
		m_brdfLUT = std::make_shared< IBLTexture >(IBLTexture::Role::BRDFLut);

		if ( m_brdfLUT->create(*this) )
		{
			if ( m_iblBaker->generateBRDFLut(*m_brdfLUT) )
			{
				if ( m_bindlessTextureManager.usable() && m_bindlessTextureManager.updateTexture2D(BindlessTextureManager::BRDFLutSlot, *m_brdfLUT) )
				{
					TraceSuccess{ClassId} << "Bindless BRDF LUT slot initialized.";
				}
				else
				{
					TraceError{ClassId} << "Unable to publish the BRDF LUT to the bindless table !";
				}
			}
			else
			{
				TraceError{ClassId} << "Unable to bake the BRDF LUT !";

				m_brdfLUT->destroy();
				m_brdfLUT.reset();
			}
		}
		else
		{
			TraceError{ClassId} << "Unable to create the BRDF LUT texture !";

			m_brdfLUT.reset();
		}

		/* Create dummy shadow textures for unified descriptor set layouts. */
		m_dummyShadowTexture2D = std::make_shared< DummyShadowTexture >(false);

		if ( !m_dummyShadowTexture2D->create(*this) )
		{
			TraceError{ClassId} << "Unable to create the dummy 2D shadow texture !";

			m_dummyShadowTexture2D.reset();
		}

		m_dummyShadowTextureCube = std::make_shared< DummyShadowTexture >(true);

		if ( !m_dummyShadowTextureCube->create(*this) )
		{
			TraceError{ClassId} << "Unable to create the dummy cubemap shadow texture !";

			m_dummyShadowTextureCube.reset();
		}

		/* The LTC tables of the line lights (Heitz et al. 2016). */
		m_LTCTables = std::make_shared< LTCTexture >();

		if ( !m_LTCTables->create(*this) )
		{
			TraceError{ClassId} << "Unable to create the LTC tables texture: line lights will not light anything !";

			m_LTCTables.reset();
		}

		/* Create dummy color projection textures for unified descriptor set layouts. */
		m_dummyColorProjectionTexture2D = std::make_shared< DummyColorProjectionTexture >(false);

		if ( !m_dummyColorProjectionTexture2D->create(*this) )
		{
			TraceError{ClassId} << "Unable to create the dummy 2D color projection texture !";

			m_dummyColorProjectionTexture2D.reset();
		}

		m_dummyColorProjectionTextureCube = std::make_shared< DummyColorProjectionTexture >(true);

		if ( !m_dummyColorProjectionTextureCube->create(*this) )
		{
			TraceError{ClassId} << "Unable to create the dummy cubemap color projection texture !";

			m_dummyColorProjectionTextureCube.reset();
		}
	}

	void
	Renderer::clearDefaultResources () noexcept
	{
		if ( m_grabPass != nullptr )
		{
			m_grabPass->destroy();
			m_grabPass.reset();
		}

		if ( m_dummyColorProjectionTextureCube != nullptr )
		{
			m_dummyColorProjectionTextureCube->destroy();
			m_dummyColorProjectionTextureCube.reset();
		}

		if ( m_dummyColorProjectionTexture2D != nullptr )
		{
			m_dummyColorProjectionTexture2D->destroy();
			m_dummyColorProjectionTexture2D.reset();
		}

		if ( m_dummyShadowTextureCube != nullptr )
		{
			m_dummyShadowTextureCube->destroy();
			m_dummyShadowTextureCube.reset();
		}

		if ( m_dummyShadowTexture2D != nullptr )
		{
			m_dummyShadowTexture2D->destroy();
			m_dummyShadowTexture2D.reset();
		}

		if ( m_LTCTables != nullptr )
		{
			m_LTCTables->destroy();
			m_LTCTables.reset();
		}

		if ( m_brdfLUT != nullptr )
		{
			m_brdfLUT->destroy();
			m_brdfLUT.reset();
		}

		/* NOTE: The baker holds cached pipelines/command objects on the device. */
		m_iblBaker.reset();

		m_defaultTextureCubemap.reset();
	}

	bool
	Renderer::onInitialize () noexcept
	{
		if ( this->initializeRenderingStack() )
		{
			return true;
		}

		/* NOTE: Core never terminates a service whose initialisation failed: what was created so far (sub-services,
		 * pools, swap-chain, command buffers) is released here, while the device still exists. Measured on macOS
		 * (2026-10-11): the TransferManager's command buffer, pools and fence outlived the device and aborted in
		 * ~TransferManager(). onTerminate() needs the device; without one, nothing Vulkan was created. */
		if ( m_device != nullptr )
		{
			[[maybe_unused]] const auto terminated = this->onTerminate();
		}

		return false;
	}

	bool
	Renderer::initializeRenderingStack () noexcept
	{
		m_windowLess = m_primaryServices.arguments().isSwitchPresent("-W", "--window-less");
		m_depthReadbackEnabled = m_primaryServices.arguments().isSwitchPresent(DepthReadbackArgument);

		/* NOTE: Reserve capacity for cache maps to avoid rehashing during initialization.
		 * Typical usage patterns: ~30-50 samplers, ~50-100 pipelines/programs. */
		{
			const Base::MutexLock samplersLock{m_samplersAccess};

			m_samplers.reserve(50);
		}

		{
			const Base::MutexLock cachesLock{m_programCachesAccess};

			m_graphicsPipelines.reserve(100);
			m_programs.reserve(100);
		}

		/* NOTE: Initialize the optional frame rate limiter.
		 * 0 = disabled, otherwise the target FPS (e.g., 60, 120, 144). */
		m_frameRateLimit = m_primaryServices.settings().getOrSetDefault< uint32_t >(VideoFrameRateLimitKey, DefaultVideoFrameRateLimit);

		if ( m_frameRateLimit > 0 )
		{
			m_frameDuration = std::chrono::nanoseconds(1'000'000'000 / m_frameRateLimit);

			TraceInfo{ClassId} << "Frame rate limiter enabled: " << m_frameRateLimit << " FPS (frame duration: " << static_cast< double >(m_frameDuration.count()) / 1'000'000.0 << " ms)";
		}

		m_cutFrameAroundTranslucency = m_primaryServices.settings().getOrSetDefault< bool >(GraphicsPPCutFrameAroundTranslucencyKey, DefaultGraphicsPPCutFrameAroundTranslucency);
		m_deferredPunctualLightsEnabled.store(m_primaryServices.settings().getOrSetDefault< bool >(GraphicsDeferredPunctualLightsEnabledKey, DefaultGraphicsDeferredPunctualLightsEnabled), std::memory_order_relaxed);
		m_deferredDirectionalLightsEnabled.store(m_primaryServices.settings().getOrSetDefault< bool >(GraphicsDeferredDirectionalLightsEnabledKey, DefaultGraphicsDeferredDirectionalLightsEnabled), std::memory_order_relaxed);

		/* The debug view of a material-properties lane blackens every light pass (Saphir::Generator::SceneRendering): a light
		 * added after them would bury the lane. */
		if ( m_primaryServices.settings().getOrSetDefault< uint32_t >(GraphicsDebugMaterialPropertiesLaneKey, DefaultGraphicsDebugMaterialPropertiesLane) > 0 )
		{
			m_deferredPunctualLightsEnabled.store(false, std::memory_order_relaxed);
			m_deferredDirectionalLightsEnabled.store(false, std::memory_order_relaxed);

			Tracer::info(ClassId, "A lane of the material properties is shown: the lights keep their forward passes.");
		}

		this->setPreExposureOverride(m_primaryServices.settings().getOrSetDefault< float >(GraphicsPPPreExposureOverrideKey, DefaultGraphicsPPPreExposureOverride));
		m_depthOfFieldAllowed = m_primaryServices.settings().getOrSetDefault< bool >(GraphicsPPDepthOfFieldEnabledKey, DefaultGraphicsPPDepthOfFieldEnabled);
		m_motionBlurAllowed = m_primaryServices.settings().getOrSetDefault< bool >(GraphicsPPMotionBlurEnabledKey, DefaultGraphicsPPMotionBlurEnabled);
		m_shadowMapsEnabled.store(m_primaryServices.settings().getOrSetDefault< bool >(GraphicsShadowMappingEnabledKey, DefaultGraphicsShadowMappingEnabled), std::memory_order_relaxed);
		m_MDIEnabled = m_primaryServices.settings().getOrSetDefault< bool >(GraphicsMDIEnabledKey, DefaultGraphicsMDIEnabled);

		/* NOTE: Graphics device selection from the vulkan instance.
		 * The Vulkan instance doesn't directly create a device on its initialization. */
		if ( m_vulkanInstance.usable() )
		{
			m_device = m_vulkanInstance.getGraphicsDevice(m_windowLess ? nullptr : &m_window);

			if ( m_device == nullptr )
			{
				Tracer::fatal(ClassId, "Unable to find a suitable graphics device!");

				return false;
			}

			/* The driver pipeline cache must exist BEFORE any pipeline is created. */
			this->loadPipelineCache();

			/* NOTE: An object released while an upload still writes it is destroyed through this queue
			 * (Vulkan::Device::destroyAfter()), once the upload's timeline value is reached. */
			m_device->setDeferredDestructor(&m_deferredDestructor);
		}
		else
		{
			Tracer::fatal(ClassId, "The Vulkan instance is not usable to select a graphics device!");

			return false;
		}

		/* NOTE: Acquire a fixed graphics queue for rendering.
		 * Using the same queue for ALL frames ensures that binary semaphores
		 * (shared across frame scopes, e.g. shadow maps) are properly serialized.
		 * With round-robin queue selection, concurrent frame scopes could use
		 * different queues, causing undefined behavior on shared binary semaphores. */
		m_graphicsQueue = m_device->getGraphicsQueue(QueuePriority::High);

		if ( m_graphicsQueue == nullptr )
		{
			Tracer::fatal(ClassId, "Unable to acquire a graphics queue for rendering!");

			return false;
		}

		/* NOTE: A render target is read back on the queue which renders it: this one orders the copy against the
		 * passes, no other does (Vulkan::TransferManager::setReadBackQueue()). */
		m_transferManager.setReadBackQueue(m_graphicsQueue);

		/*
		 * NOTE: Initialize all sub-services:
		 *  - The shader manager (for shader code generation to binary in the GPU)
		 *  - The transfer manager (for memory move from CPU to GPU)
		 *  - The layout manager (for a graphics pipeline)
		 *  - The shared uniform buffer object manager (to re-use the same large UBO between objects)
		 *  - The vertex buffer format manager (to describe each vertex buffer once)
		 *  - The external input manager
		 */
		if ( !this->initializeSubServices() )
		{
			Tracer::fatal(ClassId, "Unable to initialize renderer sub-services properly!");

			return false;
		}

		/* NOTE: Create the main descriptor pool BEFORE any render target.
		 * Render targets now create their view-matrices descriptor set inside
		 * createRenderTarget() (see RenderTarget::Abstract), so the pool must already
		 * exist when the swap-chain / windowless view is created below. */
		{
			/* NOTE: These are the sizes of ONE PAGE of a growable pool (Vulkan::DescriptorPool adds a page when
			 * one is exhausted), not a ceiling. ⚠️ Every descriptor TYPE the engine allocates from this pool must
			 * appear here, or no page can ever serve it: the storage image was missing (RTR's cone image, since
			 * 2026-08-30), NVIDIA tolerated it, the Windows validation layer refused the RTR trace set and the
			 * AMD iGPU crashed (2026-09-22). The combined image samplers were 64 for 4096 sets. */
			auto sizes = std::vector< VkDescriptorPoolSize >{
				/* NOTE: Texture filtering alone. */
				{
					.type = VK_DESCRIPTOR_TYPE_SAMPLER,
					.descriptorCount = 16
				},
				/* NOTE: Texture (that can be sampled). */
				{
					.type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
					.descriptorCount = 64
				},
				/* NOTE: Texture associated with a filter (VK_DESCRIPTOR_TYPE_SAMPLER+VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE). */
				{
					.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
					.descriptorCount = 1024
				},
				/* NOTE: Image written by a shader (RTR cone image, compute outputs of the effects). */
				{
					.type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
					.descriptorCount = 128
				},
				/* NOTE:  */
				//{VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 0},
				/* NOTE:  */
				//{VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 0},
				/* NOTE: UBO (Uniform Buffer Object) */
				{
					.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
					.descriptorCount = 512
				},
				/* NOTE: SSBO (Shader Storage Buffer Object) */
				{
					.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
					.descriptorCount = 64
				},
				/* NOTE: Dynamic UBO (Uniform Buffer Object) */
				{
					.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
					.descriptorCount = 512
				},
				/* NOTE: Dynamic SSBO (Shader Storage Buffer Object) */
				{
					.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC,
					.descriptorCount = 64
				},
				/* NOTE:  */
				{
					.type = VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT,
					.descriptorCount = 32
				},
				/* NOTE: Special UBO (Uniform Buffer Object). */
				// TODO: Check to enable this for re-usable UBO between render calls.
				//{VK_DESCRIPTOR_TYPE_INLINE_UNIFORM_BLOCK, 512},
				/* NOTE:  */
				//{VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_NV, 0},
				/* NOTE:  */
				//{VK_DESCRIPTOR_TYPE_SAMPLE_WEIGHT_IMAGE_QCOM, 0},
				/* NOTE:  */
				//{VK_DESCRIPTOR_TYPE_BLOCK_MATCH_IMAGE_QCOM, 0},
				/* NOTE:  */
				//{VK_DESCRIPTOR_TYPE_MUTABLE_EXT, 0}
			};

			if ( m_device->rayTracingEnabled() )
			{
				sizes.emplace_back(VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 16);
			}

			m_descriptorPool = std::make_shared< DescriptorPool >(m_device, sizes, 4096, VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT);
			m_descriptorPool->setIdentifier(ClassId, "Main", "DescriptorPool");

			if ( !m_descriptorPool->createOnHardware() )
			{
				Tracer::fatal(ClassId, "Unable to create the descriptor pool!");

				return false;
			}
		}

		/* NOTE: Create the swap-chain for presenting images to the screen. In a window-less run it is HEADLESS
		 * (SwapChain::isHeadless()): the same frames into engine-owned images, never presented — so a window-less
		 * run renders exactly what a window shows, post-process included, and can be captured. It used to
		 * create a separate 8-bit 'WindowLessView' drawn by a one-pass forward renderOffscreenFrame(), which
		 * showed neither the HDR target nor the post-process chain, and could not be captured (2026-09-22). */
		m_swapChain = std::make_shared< SwapChain >(*this, m_primaryServices.settings(), m_vulkanInstance.showInformation());
		m_swapChain->setIdentifier(ClassId, "Main", "SwapChain");

		/* NOTE: The swap-chain's requests to the native surface, serialized with the window's own (Window::lockNativeSurface()). */
		const auto surfaceLock = m_window.lockNativeSurface();

		if ( !m_swapChain->createOnHardware() )
		{
			Tracer::fatal(ClassId, "Unable to create the swap-chain!");

			return false;
		}

		/* Create a command pools and command buffers following the swap-chain images. */
		if ( !this->createRenderingSystem(m_swapChain->imageCount()) )
		{
			m_swapChain.reset();

			Tracer::fatal(ClassId, "Unable to create the swap-chain command pools and buffers!");

			return false;
		}

		/* The ray-tracing sub-service (Graphics::RayTracing): the acceleration structure builder, the set layout and
		 * per-frame sets of the traced passes, the skinned geometry processor and the irradiance probe volume. Started
		 * HERE, after the descriptor pool and the frame scopes it needs, and last of the sub-services: it is the first
		 * one terminated.
		 * It is started when the device can trace AND the requested lighting lane may need it — "Auto" or "RayTracing"
		 * (owner decision, 2026-09-10). The settings master switch that used to gate this
		 * (`Core/Graphics/RayTracing/Enabled`) is gone: it said the same thing as the lane key while silently
		 * dominating it.
		 * ⚠️⚠️ THIS DECIDES THE WHOLE SESSION, not the starting frame. A BLAS is built when a geometry loads
		 * (`Geometry::Interface::onDependenciesLoaded()`, which skips when the service gives no builder) and a geometry
		 * cannot gain one afterwards — so with the lane set to "ScreenSpace" or "None" there is nothing to trace
		 * against, and `setLightingMode("RayTracing")` from the console CANNOT bring ray tracing back before a
		 * relaunch. `PostProcessStack::installLightingFamily()` reads this very service's usable() to decide whether
		 * the traced lane is resident at all, so the console reports the truth instead of offering a switch that
		 * would quietly do nothing. */
		const auto requestedLane = m_primaryServices.settings().getOrSetDefault< std::string >(GraphicsPPLightingLaneKey, DefaultGraphicsPPLightingLane);
		const auto laneMayTrace = requestedLane == GraphicsPPLightingLaneAuto || requestedLane == "RayTracing";

		if ( m_device->rayTracingEnabled() && laneMayTrace )
		{
			if ( m_rayTracing.initialize(m_subServicesEnabled) )
			{
				TraceSuccess{ClassId} << m_rayTracing.name() << " service up!";
			}
			else
			{
				TraceWarning{ClassId} << m_rayTracing.name() << " service failed at startup: ray tracing will be unavailable.";
			}
		}

		/* NOTE: Console registration is handled by Core via registerToObject(). */

		/* Create the grab pass texture (initially disabled, but pre-allocated). */
		if ( m_swapChain != nullptr )
		{
			m_grabPass = std::make_unique< GrabPass >();

			if ( !this->refreshGrabPass() )
			{
				m_grabPass.reset();
			}
		}

		/* Configure the post-processor now that the descriptor pool and swap chain are ready.
		 * At this point no scene is loaded yet, so requirements are all false (passthrough). */
		if ( m_swapChain != nullptr && m_postProcessor.usable() )
		{
			if ( !m_postProcessor.configure(m_swapChain, false, false, false, false, false, false, false) )
			{
				TraceError{ClassId} << "Unable to configure the post-processor !";
			}
		}

		/* NOTE: MDI draws scenes: below the scene-rendering target (overlay only) it never starts. */
		if ( m_MDIEnabled && !m_vulkanInstance.sceneRenderingEnabled() )
		{
			TraceInfo{ClassId} << "'" << GraphicsMDIEnabledKey << "' is enabled, but the targeted Vulkan version draws the overlay only: Multi-Draw Indirect is disabled.";

			m_MDIEnabled = false;
		}

		/* Initialize the Multi-Draw Indirect batch builder if enabled. It draws with the regular programs (the model
		 * matrix from the InstanceTransforms slot each command's firstInstance carries): only 'multiDrawIndirect' and
		 * 'drawIndirectFirstInstance', both required by Vulkan::Instance. */
		if ( m_MDIEnabled && m_device != nullptr )
		{
			m_MDIBatchBuilder = std::make_unique< MDI::BatchBuilder >(m_device, m_deferredDestructor, this->framesInFlight());

			if ( !m_MDIBatchBuilder->createResources() )
			{
				TraceWarning{ClassId} << "MDI batch builder initialization failed. Falling back to individual draws.";

				m_MDIBatchBuilder.reset();
				m_MDIEnabled = false;
			}
		}

		/* Initialize the GPU profiler if enabled and the device supports timestamp queries. */
		if ( m_device != nullptr && m_primaryServices.settings().getOrSetDefault< bool >(GraphicsGPUProfilerEnabledKey, DefaultGraphicsGPUProfilerEnabled) )
		{
			m_GPUProfiler = std::make_unique< GPUProfiler >(m_device, this->framesInFlight());

			if ( !m_GPUProfiler->createOnHardware() )
			{
				m_GPUProfiler.reset();
			}
		}

		return true;
	}

	void
	Renderer::requestShutdown () noexcept
	{
		TraceInfo{ClassId} << "Graceful shutdown requested. Waiting for frames in-flight to complete...";

		m_shutdownRequested = true;

		/* Wait for all frames in-flight to complete their GPU work (nothing completes on a lost device: Fence::wait()
		 * returns at once there). */
		for ( auto & frameScope : m_rendererFrameScope )
		{
			if ( frameScope.inFlightFence() != nullptr )
			{
				[[maybe_unused]] const auto result = frameScope.inFlightFence()->wait(m_timeout);
			}
		}

		TraceInfo{ClassId} << "All frames in-flight have completed.";
	}

	bool
	Renderer::onTerminate () noexcept
	{
		/* NOTE: Request shutdown if not already done to ensure graceful termination. */
		if ( !m_shutdownRequested )
		{
			this->requestShutdown();
		}

		/* The compilations use the shader manager, a sub-service stopped below. */
		m_shaderMaterialReloader.stop();

		/* NOTE: From here, a destruction behind a pending upload waits for it in place: the queue is flushed below. */
		m_device->setDeferredDestructor(nullptr);

		/* NOTE: Final device idle to ensure all GPU work is complete. */
		m_device->waitIdle("Renderer::onTerminate()");

		/* NOTE: A capture still being written holds staging buffers: its files are finished while the device exists. */
		m_frameCapture.finish("The renderer is shutting down.");

		/* NOTE: The restore must have returned before its caches are read (or the device destroyed). It cannot
		 * be interrupted inside the driver: a shutdown during it waits for it (owner decision 2026-10-12). */
		if ( m_pipelineCacheRestore.joinable() )
		{
			if ( m_device->pipelineCacheRestoreInFlight() )
			{
				TraceInfo{ClassId} << "Waiting for the pipeline cache restore to finish (the driver cannot be interrupted)...";
			}

			m_pipelineCacheRestore.join();
		}

		/* NOTE: The Vulkan instance owns the device and outlives this service, so the cache is
		 * still alive here — and every pipeline this run compiled is now in it. */
		this->savePipelineCache();

		/* NOTE: The device is idle, pending retirements can be destroyed now — and the later ones at once (the resources
		 * are unloaded after this service, the renderer destroyed after the device: Vulkan::DeferredDestructor::close()). */
		m_deferredDestructor.close();

		/* Release MDI resources before other Vulkan objects are destroyed. */
		m_MDIBatchBuilder.reset();

		/* Release the GPU profiler query pools while the device is still alive: the
		 * unique_ptr member would otherwise destroy them at Renderer destruction,
		 * long after vkDestroyDevice (loader error, undefined behavior). */
		m_GPUProfiler.reset();

		size_t error = 0;

		/* NOTE: Stacked resources on the runtime. */
		{
			{
				const Base::MutexLock samplersLock{m_samplersAccess};

				for ( const auto & sampler: m_samplers | std::views::values )
				{
					sampler->destroyFromHardware();
				}

				m_samplers.clear();
			}

			{
				const Base::MutexLock cachesLock{m_programCachesAccess};

				for ( const auto & pipeline: m_graphicsPipelines | std::views::values )
				{
					pipeline->destroyFromHardware();
				}

				m_graphicsPipelines.clear();

				/* NOTE: Clear the program cache to release shared pointers before Vulkan resources are destroyed. */
				m_programs.clear();
				m_failedPrograms.clear();
				m_failedProgramCount.store(0, std::memory_order_release);
			}
		}

		/* NOTE: Release default resources before Vulkan resources are destroyed.
		 * These textures have VMA allocations that must be freed before the device is destroyed. */
		this->clearDefaultResources();

		/* Its descriptor sets come from the pool released below. */
		m_selectionOutline.destroy();
		m_pathDebugOverlay.destroy();
		m_deferredLightResolve.destroy();
		m_airGrid.destroy();

		/* NOTE: The ray-tracing sub-service still holds descriptor sets of this pool: they keep it alive until the
		 * service is terminated, with the other sub-services below, while the device still exists. */
		m_descriptorPool = nullptr;

		this->destroyRenderingSystem();

		m_swapChain.reset();
		m_sceneTarget.reset();

		/* Terminate sub-services. */
		{
			for ( auto * service : std::ranges::reverse_view(m_subServicesEnabled) )
			{
				if ( service->terminate() )
				{
					TraceSuccess{ClassId} << service->name() << " sub-service terminated gracefully!";
				}
				else
				{
					error++;

					TraceError{ClassId} << service->name() << " sub-service failed to terminate properly!";
				}
			}

			m_subServicesEnabled.clear();
		}

		/* Release the pointer on the device. */
		m_device.reset();

		return error == 0;
	}

	/* NOTE: Out-of-line (was inline in the header) so 'Vulkan/SwapChain.hpp' — and the
	 * Window/Framebuffer/CommandBuffer/ViewMatrices chain it drags in — stays out of
	 * 'Renderer.hpp', which is included by ~77 translation units. */
	void
	Renderer::setSwapChainDegraded () const noexcept
	{
		m_swapChain->setDegraded();
	}

	bool
	Renderer::isSwapChainDegraded () const noexcept
	{
		return m_swapChain->status() == SwapChainStatus::Degraded;
	}

	bool
	Renderer::owesSwapChainRecreation () const noexcept
	{
		return m_swapChain != nullptr && !m_swapChainGivenUp.load(std::memory_order_acquire) && m_swapChain->status() == SwapChainStatus::Degraded;
	}

	bool
	Renderer::isPresentBlocking () const noexcept
	{
		if ( m_swapChain == nullptr || m_swapChain->isHeadless() )
		{
			return false;
		}

		const auto presentMode = m_swapChain->createInfo().presentMode;

		return presentMode == VK_PRESENT_MODE_FIFO_KHR || presentMode == VK_PRESENT_MODE_FIFO_RELAXED_KHR;
	}

	std::shared_ptr< RenderTarget::Abstract >
	Renderer::mainRenderTarget () const noexcept
	{
		return m_swapChain;
	}

	std::shared_ptr< Image >
	Renderer::currentSwapChainColorImage () const noexcept
	{
		if ( m_swapChain != nullptr )
		{
			return m_swapChain->currentColorImage();
		}

		return nullptr;
	}

	VkImageLayout
	Renderer::swapChainFinalColorLayout () const noexcept
	{
		return m_swapChain != nullptr ? m_swapChain->finalColorLayout() : VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
	}

	VkFormat
	Renderer::swapChainColorFormat () const noexcept
	{
		if ( m_swapChain == nullptr )
		{
			return VK_FORMAT_UNDEFINED;
		}

		return m_swapChain->createInfo().imageFormat;
	}

	bool
	Renderer::swapChainEncodesSRGB () const noexcept
	{
		switch ( this->swapChainColorFormat() )
		{
			case VK_FORMAT_B8G8R8A8_SRGB :
			case VK_FORMAT_R8G8B8A8_SRGB :
			case VK_FORMAT_A8B8G8R8_SRGB_PACK32 :
				return true;

			default :
				return false;
		}
	}

	VkFormat
	Renderer::swapChainDepthStencilFormat () const noexcept
	{
		if ( m_swapChain == nullptr )
		{
			return VK_FORMAT_UNDEFINED;
		}

		return m_swapChain->depthStencilFormat();
	}

	std::shared_ptr< Image >
	Renderer::currentSwapChainDepthStencilImage () const noexcept
	{
		if ( m_swapChain != nullptr )
		{
			return m_swapChain->currentDepthStencilImage();
		}

		return nullptr;
	}

	std::shared_ptr< Image >
	Renderer::currentSceneColorImage () const noexcept
	{
		if ( m_sceneTarget != nullptr )
		{
			return m_sceneTarget->colorImage();
		}

		return this->currentSwapChainColorImage();
	}

	std::shared_ptr< Image >
	Renderer::currentSceneDepthImage () const noexcept
	{
		if ( m_sceneTarget != nullptr )
		{
			return m_sceneTarget->depthStencilImage();
		}

		return this->currentSwapChainDepthStencilImage();
	}

	std::shared_ptr< Image >
	Renderer::currentSceneNormalsImage () const noexcept
	{
		if ( m_sceneTarget != nullptr )
		{
			return m_sceneTarget->normalsImage();
		}

		return nullptr;
	}

	std::shared_ptr< Image >
	Renderer::currentSceneMaterialPropertiesImage () const noexcept
	{
		if ( m_sceneTarget != nullptr )
		{
			return m_sceneTarget->materialPropertiesImage();
		}

		return nullptr;
	}

	std::shared_ptr< Image >
	Renderer::currentSceneAlbedoImage () const noexcept
	{
		if ( m_sceneTarget != nullptr )
		{
			return m_sceneTarget->albedoImage();
		}

		return nullptr;
	}

	std::shared_ptr< Image >
	Renderer::currentSceneVelocityImage () const noexcept
	{
		if ( m_sceneTarget != nullptr )
		{
			return m_sceneTarget->velocityImage();
		}

		return nullptr;
	}

	std::shared_ptr< Image >
	Renderer::currentSceneReactiveImage () const noexcept
	{
		if ( m_sceneTarget != nullptr )
		{
			return m_sceneTarget->reactiveImage();
		}

		return nullptr;
	}

	bool
	Renderer::refreshGrabPass () noexcept
	{
		if ( m_grabPass == nullptr || m_swapChain == nullptr )
		{
			return false;
		}

		/* The grab is a copy of whatever image the translucent-grab pass reads back, so it must
		 * carry that image's FORMAT — not the swap chain's.
		 * ⚠️ When post-processing is active the source is the scene target, which is
		 * R16G16B16A16_SFLOAT under HDR. Allocating the grab in the 8-bit swap-chain format made
		 * vkCmdBlitImage clamp the scene radiance to [0,1], so every material sampling the grab
		 * (water, glass — anything with grab-pass transmission) refracted a blown-out white
		 * image, which the shader then scaled by the sky luminance. The PostProcessor's own grab
		 * already honoured HDR; this one now agrees with it. */
		const auto * source = m_sceneTarget != nullptr ? m_sceneTarget->colorImage().get() : m_swapChain->currentColorImage().get();

		if ( source == nullptr )
		{
			return false;
		}

		const auto colorFormat = source->createInfo().format;
		const auto width = source->width();
		const auto height = source->height();
		const auto depthFormat =
			m_sceneTarget != nullptr && m_sceneTarget->depthStencilImage() != nullptr ?
			m_sceneTarget->depthStencilImage()->createInfo().format :
			m_swapChain->depthStencilFormat();

		/* ⚠️ The previous images are RETIRED, never destroyed in place: the last frames' command
		 * buffers may still blit into them and sample them — the grab runs on every frame whose
		 * scene holds a translucent object. Recreating in place was a GPU use-after-free
		 * (VUID-vkDestroyImage-image-01000 on the grab's colour and depth images) at every scene
		 * target recreation, the act teardown included, as soon as a transmissive material was on
		 * screen (2026-09-24). Same rule as recreateSceneTarget(). */
		if ( m_grabPass->isCreated() )
		{
			m_deferredDestructor.retireAction([previous = std::shared_ptr< GrabPass >{std::move(m_grabPass)}] {
				previous->destroy();
			});

			m_grabPass = std::make_unique< GrabPass >();
		}

		if ( !m_grabPass->create(*this, width, height, colorFormat, depthFormat) )
		{
			TraceError{ClassId} << "Unable to create the grab pass texture !";

			return false;
		}

		if ( m_bindlessTextureManager.usable() )
		{
			/* ⚠️ A SUBMITTED frame reads GrabPassSlot / GrabPassDepthSlot when the GPU runs it, not when it was recorded:
			 * UPDATE_AFTER_BIND freezes nothing once a command buffer is submitted. Rewriting the slots while one is
			 * pending made it sample the new images, which it never blitted into. The other frames in flight are waited
			 * for first: a one-time stall on a rare event (a resize, a scene target recreation), instead of a pair of
			 * slots per frame in flight (owner decision 2026-12-15; graphics doc 06-6 § Slots rewritten while frames are in flight).
			 * The current frame's fence is skipped: beginFrame() waited for it and reset it, nothing will signal it
			 * before this frame is submitted. At start-up and after a recreateSystem() the device is idle. */
			for ( size_t frameIndex = 0; frameIndex < m_rendererFrameScope.size(); ++frameIndex )
			{
				if ( frameIndex == m_currentFrameIndex )
				{
					continue;
				}

				if ( const auto & fence = m_rendererFrameScope[frameIndex].inFlightFence(); fence != nullptr && !fence->wait(m_timeout) )
				{
					TraceError{ClassId} << "The frame #" << frameIndex << " in flight did not complete before the grab pass slots were rewritten !";
				}
			}

			static_cast< void >(m_bindlessTextureManager.updateTexture2D(BindlessTextureManager::GrabPassSlot, *m_grabPass));

			if ( m_grabPass->hasDepth() )
			{
				static_cast< void >(m_bindlessTextureManager.updateTexture2DFromDescriptorInfo(
					BindlessTextureManager::GrabPassDepthSlot,
					m_grabPass->depthDescriptorInfo()));
			}
		}

		return true;
	}

	bool
	Renderer::recreateSceneTarget () noexcept
	{
		if ( m_sceneTarget != nullptr )
		{
			/* Retire the previous target: in-flight command buffers still reference
			 * its view-matrices descriptor set (and its UBO) and its attachments —
			 * destroying them in place was a GPU use-after-free (segfault at scene
			 * setup when the target is recreated with the HDR format). */
			m_deferredDestructor.retireAction([target = std::move(m_sceneTarget)] {
				target->destroyRenderTarget();
			});

			m_sceneTarget.reset();
		}

		if ( !m_postProcessingActive )
		{
			/* No scene target: the grab reads the swap chain back, so it must follow ITS format. */
			static_cast< void >(this->refreshGrabPass());

			return true;
		}

		/* Determine color format: float16 for HDR, swap-chain format otherwise. */
		const auto colorFormat = m_postProcessor.cachedRequiresHDR()
			? VK_FORMAT_R16G16B16A16_SFLOAT
			: this->swapChainColorFormat();

		const auto depthFormat = this->swapChainDepthStencilFormat();

		uint32_t width = 0;
		uint32_t height = 0;

		if ( m_swapChain != nullptr )
		{
			const auto & ext = m_swapChain->extent();
			width = ext.width;
			height = ext.height;
		}
		else
		{
			width = m_window.state().windowWidth;
			height = m_window.state().windowHeight;
		}

		/* The shader generator uses colorAttachmentCount to detect the MRT layout with a FIXED
		 * order (color, normals, materialProperties, albedo, velocity, reactive, light of the sprites), so
		 * each attachment forces every attachment before it: materialProperties requires normals, albedo
		 * requires both, velocity requires the full chain, the light of the sprites all of them. */
		const auto needsSpriteLight = m_postProcessor.cachedRequiresSpriteLight() && m_device->physicalDevice()->propertiesVK10().limits.maxColorAttachments >= SceneRenderTarget::MaxColorAttachments;
		const auto needsVelocity = m_postProcessor.cachedRequiresVelocity() || needsSpriteLight;
		const auto needsAlbedo = m_postProcessor.cachedRequiresAlbedo() || needsVelocity;
		const auto needsMaterialProperties = m_postProcessor.cachedRequiresMaterialProperties() || needsAlbedo;
		const auto needsNormals = m_postProcessor.cachedRequiresNormals() || needsMaterialProperties;

		/* Normals buffer format for MRT: view-space normals for SSAO and SSR.
		 * Only allocated when the effect chain actually needs normals. */
		const auto normalsFormat = needsNormals
			? VK_FORMAT_R16G16B16A16_SFLOAT
			: VK_FORMAT_UNDEFINED;

		/* Material properties buffer format for MRT: per-pixel surface properties for post-process modulation.
		 * Only allocated when the effect chain actually needs material properties. */
		const auto materialPropertiesFormat = needsMaterialProperties
			? VK_FORMAT_R8G8B8A8_UNORM
			: VK_FORMAT_UNDEFINED;

		/* Albedo buffer format for MRT. RGB = the surface BASE colour (sRGB: written linear by the
		 * fragment shader, encoded on store, decoded on sample) — the metal F0 the reflections tint
		 * by; A = the DIFFUSE WEIGHT (1 - metalness)(1 - transmission), linear, that the
		 * indirect-diffuse combines apply. Contract: Graphics/AGENTS.md § "The albedo G-buffer:
		 * BASE colour in RGB, DIFFUSE WEIGHT in ALPHA". */
		const auto albedoFormat = needsAlbedo
			? VK_FORMAT_R8G8B8A8_SRGB
			: VK_FORMAT_UNDEFINED;

		/* Velocity buffer format for MRT: screen-space motion vectors (NDC delta) for
		 * temporal effects (TAA, RTGI reprojection, motion blur). */
		const auto velocityFormat = needsVelocity
			? VK_FORMAT_R16G16_SFLOAT
			: VK_FORMAT_UNDEFINED;

		/* Reactive mask for MRT: how far the temporal passes must distrust their history at a pixel (an emissive
		 * overlay whose light the velocity cannot explain — a beam re-striking its arc). Its consumers are the
		 * velocity's, so it lives with it. Red: the mask of FSR 2 / DLSS, for a future upscaler. Green: the share of the
		 * pixel blended sprites cover (a smoke), which hides the surface of the G-buffer as much. Alpha: 1 where the pixel shows
		 * water (owner decision 2027-01-01: the TAA rejects its history where the water came or left). Blue is free: a colour
		 * attachment of three 8-bit channels is no guaranteed format. */
		const auto reactiveFormat = needsVelocity
			? VK_FORMAT_R8G8B8A8_UNORM
			: VK_FORMAT_UNDEFINED;

		/* The light of the blended sprites apart from the surface behind them, for the passes which lay the air of the scene:
		 * a radiance like the colour. Not B10G11R11, half the memory: under a hundred faint particles its five bits of blue stop
		 * rising at three quarters of the light, and the smoke turns yellow in the fog (graphics doc 58). */
		const auto spriteLightFormat = needsSpriteLight
			? VK_FORMAT_R16G16B16A16_SFLOAT
			: VK_FORMAT_UNDEFINED;

		m_sceneTarget = std::make_shared< SceneRenderTarget >(
			"SceneRenderTarget",
			width, height,
			colorFormat, normalsFormat, materialPropertiesFormat, albedoFormat, velocityFormat, reactiveFormat, spriteLightFormat, depthFormat,
			m_primaryServices.settings().getOrSetDefault< float >(GraphicsViewDistanceKey, DefaultGraphicsViewDistance)
		);

		if ( !m_sceneTarget->createRenderTarget(*this) )
		{
			TraceError{ClassId} << "Unable to create the scene render target!";

			m_sceneTarget.reset();

			return false;
		}

		/* Share the main render target's view matrices (camera UBO) with the scene target.
		 * The scene target renders the same camera view, avoiding a separate UBO. */
		const auto mainTarget = this->mainRenderTarget();

		if ( mainTarget != nullptr )
		{
			m_sceneTarget->setSourceViewMatrices(mainTarget->viewMatrices());
		}

		TraceSuccess{ClassId} << "Scene render target created (" << width << "x" << height << ", format: " << ( m_postProcessor.cachedRequiresHDR() ? "R16G16B16A16_SFLOAT" : "swapchain" ) << ").";

		/* The grab now reads this target back: realign its format and extent on it. */
		static_cast< void >(this->refreshGrabPass());

		return true;
	}

	namespace
	{
	/**
	 * @brief Builds the exact key of a sampler creation info.
	 * @note Every field that differentiates two VkSampler objects is added explicitly, the floats by their bits: the
	 * raw bytes would be hostage to the structure padding, and a name would reintroduce the very defect getSampler()
	 * documents. The equality of the key decides (a bare size_t hash of these fields until 2026-11-01).
	 * @param createInfo A reference to the creation info.
	 * @return Base::ExactKey
	 */
	[[nodiscard]]
	ExactKey
	samplerKey (const VkSamplerCreateInfo & createInfo) noexcept
	{
		ExactKey key{Sampler::ClassId};

		/* NOTE: pNext takes part as a POINTER. No caller uses an extension chain today; should one
		 * appear, two distinct chains give two keys (an extra sampler, never a wrong one) while
		 * two identical chains at the same address still share — conservative in the safe direction. */
		key.add(createInfo.pNext);
		key.add(createInfo.flags);
		key.add(createInfo.magFilter);
		key.add(createInfo.minFilter);
		key.add(createInfo.mipmapMode);
		key.add(createInfo.addressModeU);
		key.add(createInfo.addressModeV);
		key.add(createInfo.addressModeW);
		key.add(createInfo.mipLodBias);
		key.add(createInfo.anisotropyEnable);
		key.add(createInfo.maxAnisotropy);
		key.add(createInfo.compareEnable);
		key.add(createInfo.compareOp);
		key.add(createInfo.minLod);
		key.add(createInfo.maxLod);
		key.add(createInfo.borderColor);
		key.add(createInfo.unnormalizedCoordinates);

		return key;
	}
	}

	std::shared_ptr< Sampler >
	Renderer::getSampler (std::string_view identifier, const std::function< void (Settings & settings, VkSamplerCreateInfo &) > & setupCreateInfo) noexcept
	{
		/* ⚠️⚠️ THE CACHE KEY IS THE CREATE-INFO CONTENT, NEVER THE IDENTIFIER. The setup lambda
		 * therefore runs on EVERY call — that is the point, and it is why the identifier is now a
		 * debug label only. Keying on the name meant the FIRST caller of a name imposed its sampler
		 * on every later one, silently, because the lambda was skipped on a cache hit: two call
		 * sites shared the name "ShadowMap" while asking for opposite addressing, so every real
		 * shadow map sampled with DummyShadowTexture's CLAMP_TO_EDGE instead of the
		 * CLAMP_TO_BORDER + opaque-white border it explicitly requested. The visible symptom was a
		 * broad black band past the edge of a directional shadow map's coverage — the border texel
		 * ring smeared over the whole exterior. Do NOT reintroduce a name-keyed lookup, and do not
		 * "optimize" the lambda call away: it is cheap (field assignments plus, for some callers, a
		 * settings read) and only runs when a resource is created, never per frame. */
		VkSamplerCreateInfo createInfo{};
		createInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
		createInfo.pNext = nullptr;
		createInfo.flags = 0;
		createInfo.magFilter = VK_FILTER_NEAREST;
		createInfo.minFilter = VK_FILTER_NEAREST;
		createInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
		createInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
		createInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
		createInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
		createInfo.mipLodBias = 0.0F;
		createInfo.anisotropyEnable = VK_FALSE;
		createInfo.maxAnisotropy = 1.0F;
		createInfo.compareEnable = VK_FALSE;
		createInfo.compareOp = VK_COMPARE_OP_ALWAYS;
		createInfo.minLod = 0.0F;
		createInfo.maxLod = VK_LOD_CLAMP_NONE;
		createInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
		createInfo.unnormalizedCoordinates = VK_FALSE;

		setupCreateInfo(this->primaryServices().settings(), createInfo);

		/* NOTE: Anisotropic filtering only with the samplerAnisotropy feature enabled (not at an overlay-only target:
		 * VUID-VkSamplerCreateInfo-anisotropyEnable-01070, measured 2026-10-15), and never above the device limit (the
		 * level is a settings value: any number, VUID-VkSamplerCreateInfo-anisotropyEnable-01071). */
		if ( createInfo.anisotropyEnable == VK_TRUE )
		{
			if ( m_device == nullptr || !m_device->samplerAnisotropyEnabled() || !std::isfinite(createInfo.maxAnisotropy) )
			{
				createInfo.anisotropyEnable = VK_FALSE;
				createInfo.maxAnisotropy = 1.0F;
			}
			else
			{
				createInfo.maxAnisotropy = std::clamp(createInfo.maxAnisotropy, 1.0F, m_device->physicalDevice()->propertiesVK10().limits.maxSamplerAnisotropy);
			}
		}

		auto key = samplerKey(createInfo);

		/* NOTE: The whole lookup-or-create, so two threads asking for the same content get the same sampler. A texture
		 * finishing its load on the resource pool and an effect created by the rendering thread both come here
		 * (ThreadSanitizer, 2026-11-14: a find() against an emplace()). Taken AFTER the caller's setup function ran. */
		const Base::MutexLock samplersLock{m_samplersAccess};

		if ( const auto samplerIt = m_samplers.find(key); samplerIt != m_samplers.cend() )
		{
			return samplerIt->second;
		}

		auto sampler = std::make_shared< Sampler >(m_device, createInfo);
		sampler->setIdentifier(ClassId, std::string{identifier}, "Sampler");

		if ( !sampler->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create a sampler!");

			return nullptr;
		}

		const auto [samplerPair, success] = m_samplers.emplace(std::move(key), sampler);

		if constexpr ( IsDebug )
		{
			if ( !success )
			{
				Tracer::fatal(ClassId, "Unable to insert the sampler into map!");

				return {};
			}
		}

		return samplerPair->second;
	}

	[[nodiscard]]
	bool
	Renderer::finalizeGraphicsPipeline (const Framebuffer & framebuffer, const Program & program, std::shared_ptr< GraphicsPipeline > & graphicsPipeline) noexcept
	{
		const auto & renderPass = framebuffer.renderPass();
		auto key = graphicsPipeline->getKey(*renderPass);

		/* The program's pipeline layout too, to never share a pipeline across programs with different descriptor set
		 * layouts. */
		if ( const auto & pipelineLayout = program.pipelineLayout(); pipelineLayout != nullptr )
		{
			key.add(static_cast< const void * >(pipelineLayout->handle()));
		}

		{
			const Base::MutexLock cachesLock{m_programCachesAccess};

			if ( const auto pipelineIt = m_graphicsPipelines.find(key); pipelineIt != m_graphicsPipelines.cend() )
			{
				graphicsPipeline = pipelineIt->second;

				m_pipelineReusedCount.fetch_add(1, std::memory_order_relaxed);

				return true;
			}
		}

		/* NOTE: Compiled with the cache UNLOCKED: a compilation lasts from milliseconds to seconds, and the rendering
		 * thread must not wait behind another thread's one. */
		if ( !graphicsPipeline->finalize(renderPass, program.pipelineLayout(), program.useTesselation(), m_vulkanInstance.isDynamicStateExtensionEnabled()) )
		{
			return false;
		}

		const Base::MutexLock cachesLock{m_programCachesAccess};

		const auto [pipelineIt, inserted] = m_graphicsPipelines.try_emplace(std::move(key), graphicsPipeline);

		if ( inserted )
		{
			m_pipelineBuiltCount.fetch_add(1, std::memory_order_relaxed);

			return true;
		}

		/* NOTE: Another thread compiled and cached the same pipeline meanwhile: its one is the shared one. The pipeline
		 * compiled here was handed to nobody: this assignment drops its last reference and destroys it. */
		graphicsPipeline = pipelineIt->second;

		m_pipelineReusedCount.fetch_add(1, std::memory_order_relaxed);

		return true;
	}

	[[nodiscard]]
	bool
	Renderer::finalizeGraphicsPipeline (const RenderTarget::Abstract & renderTarget, const Program & program, std::shared_ptr< GraphicsPipeline > & graphicsPipeline) noexcept
	{
		return this->finalizeGraphicsPipeline(*renderTarget.framebuffer(), program, graphicsPipeline);
	}

	const Framebuffer *
	Renderer::overlayFramebuffer () const noexcept
	{
		return m_swapChain != nullptr ? m_swapChain->postProcessFramebuffer() : nullptr;
	}

	std::shared_ptr< Saphir::Program >
	Renderer::findCachedProgram (const Saphir::Generator::ProgramKey & programKey) const noexcept
	{
		const Base::MutexLock cachesLock{m_programCachesAccess};

		if ( const auto programIt = m_programs.find(programKey); programIt != m_programs.cend() )
		{
			return programIt->second;
		}

		return nullptr;
	}

	bool
	Renderer::cacheProgram (const Saphir::Generator::ProgramKey & programKey, const std::shared_ptr< Program > & program) noexcept
	{
		if ( program == nullptr )
		{
			return false;
		}

		const Base::MutexLock cachesLock{m_programCachesAccess};

		const auto [it, inserted] = m_programs.emplace(programKey, program);

		if ( inserted )
		{
			m_programBuiltCount.fetch_add(1, std::memory_order_relaxed);
		}

		return inserted;
	}

	bool
	Renderer::hasProgramFailed (const Saphir::Generator::ProgramKey & programKey) noexcept
	{
		const Base::MutexLock cachesLock{m_programCachesAccess};

		/* NOTE: A retry asked from another thread (the console) is served here, under the caches' lock. */
		if ( const auto asked = m_failedProgramsRetryCount.load(std::memory_order_acquire); asked != m_failedProgramsRetryServed )
		{
			m_failedPrograms.clear();
			m_failedProgramCount.store(0, std::memory_order_release);
			m_failedProgramsRetryServed = asked;
		}

		return m_failedPrograms.contains(programKey);
	}

	void
	Renderer::rememberFailedProgram (const Saphir::Generator::ProgramKey & programKey) noexcept
	{
		const Base::MutexLock cachesLock{m_programCachesAccess};

		if ( m_failedPrograms.insert(programKey).second )
		{
			m_failedProgramCount.store(m_failedPrograms.size(), std::memory_order_release);
		}
	}

	size_t
	Renderer::retryFailedPrograms () noexcept
	{
		const auto count = m_failedProgramCount.load(std::memory_order_acquire);

		m_failedProgramsRetryCount.fetch_add(1, std::memory_order_acq_rel);

		return count;
	}

	void
	Renderer::applyFrameRateLimit () noexcept
	{
		if ( !this->isSoftwareFrameLimiterEnabled() )
		{
			return;
		}

		/* NOTE: A debt above this many periods (a long load, a pause, a stalled system) is given up instead of a burst of
		 * unlimited frames. */
		constexpr uint64_t MaximumFrameLimiterDebt{4};

		const auto now = std::chrono::steady_clock::now();

		/* NOTE: The first limited frame anchors the origin. */
		if ( m_framesSinceLimiterOrigin == 0 && m_frameLimiterOrigin == std::chrono::steady_clock::time_point{} )
		{
			m_frameLimiterOrigin = now;

			return;
		}

		/* ⚠️ An ABSOLUTE deadline, recomputed from the origin (exact: N × 1e9 / limit ns). The former deadline was RELATIVE
		 * to each frame's start, so every overshoot of the wait was added to every frame: macOS coalesces the waits of a
		 * non-real-time thread by 4 to 10 ms, and a limit of 30 / 48 / 60 gave 25.7 / 39.2 / 48.9 FPS on an Apple M6,
		 * window-less (2026-12-20, docs/caution-points.md).
		 * NOTE: N × 1e9 would wrap 64 bits after 1.8e10 frames (213 days at 1000 FPS): split into whole seconds and the
		 * remainder (remainder < limit ≤ 1e9, so remainder × 1e9 < 1e18), exact and without a wrap for 292 years. The
		 * limit is in [1, 1e9] here (a larger one leaves m_frameDuration zero: the limiter is off). */
		++m_framesSinceLimiterOrigin;

		const uint64_t limit = m_frameRateLimit;
		const auto wholeSeconds = m_framesSinceLimiterOrigin / limit;
		const auto remainderNanoseconds = (m_framesSinceLimiterOrigin % limit) * 1'000'000'000ULL / limit;
		const auto deadline = m_frameLimiterOrigin + std::chrono::seconds{static_cast< std::chrono::seconds::rep >(wholeSeconds)} + std::chrono::nanoseconds{static_cast< std::chrono::nanoseconds::rep >(remainderNanoseconds)};

		if ( now >= deadline )
		{
			if ( now - deadline > m_frameDuration * MaximumFrameLimiterDebt )
			{
				m_frameLimiterOrigin = now;
				m_framesSinceLimiterOrigin = 0;
			}

			return;
		}

		/* Sleep until one millisecond before the deadline, then yield until it (the timer's own resolution). */
		if ( const auto sleepUntil = deadline - std::chrono::milliseconds{1}; now < sleepUntil )
		{
			std::this_thread::sleep_until(sleepUntil);
		}

		while ( std::chrono::steady_clock::now() < deadline )
		{
			std::this_thread::yield();
		}
	}

	void
	Renderer::prepareFrameJitter (const Scenes::Scene * scene) noexcept
	{
		const auto mainTarget = this->mainRenderTarget();

		if ( mainTarget == nullptr )
		{
			return;
		}

		auto & viewMatrices = mainTarget->viewMatrices();

		const auto * stack = scene != nullptr ? scene->postProcessStack() : nullptr;

		if ( !m_postProcessingActive || stack == nullptr || !stack->requiresJitter() )
		{
			viewMatrices.disableProjectionJitter();

			return;
		}

		const auto & extent = mainTarget->extent();

		if ( extent.width == 0 || extent.height == 0 )
		{
			viewMatrices.disableProjectionJitter();

			return;
		}

		/* Halton (2,3) sequence (indices 1..8), centered on zero: the canonical low-discrepancy
		 * sub-pixel offsets for temporal anti-aliasing (even coverage of the pixel footprint
		 * over 8 frames). Expressed in pixels, converted to NDC against the target extent. */
		static constexpr std::array< std::array< float, 2 >, 8 > HaltonJitterSequence{{
			{(1.0F / 2.0F) - 0.5F, (1.0F / 3.0F) - 0.5F},
			{(1.0F / 4.0F) - 0.5F, (2.0F / 3.0F) - 0.5F},
			{(3.0F / 4.0F) - 0.5F, (1.0F / 9.0F) - 0.5F},
			{(1.0F / 8.0F) - 0.5F, (4.0F / 9.0F) - 0.5F},
			{(5.0F / 8.0F) - 0.5F, (7.0F / 9.0F) - 0.5F},
			{(3.0F / 8.0F) - 0.5F, (2.0F / 9.0F) - 0.5F},
			{(7.0F / 8.0F) - 0.5F, (5.0F / 9.0F) - 0.5F},
			{(1.0F / 16.0F) - 0.5F, (8.0F / 9.0F) - 0.5F}
		}};

		const auto & pixelOffset = HaltonJitterSequence[m_temporalJitterIndex % HaltonJitterSequence.size()];

		m_temporalJitterIndex++;

		viewMatrices.setProjectionJitter({
			2.0F * pixelOffset[0] / static_cast< float >(extent.width),
			2.0F * pixelOffset[1] / static_cast< float >(extent.height)
		});
	}

	void
	Renderer::advanceAnimationTime (bool running) noexcept
	{
		if ( !running )
		{
			m_previousRunningFrame.reset();

			return;
		}

		const auto now = std::chrono::steady_clock::now();

		if ( m_previousRunningFrame.has_value() )
		{
			/* A frame which waited for shaders lasts seconds: whatever is shorter would start and end inside it, unseen. */
			const auto advance = std::min(std::chrono::duration_cast< std::chrono::nanoseconds >(now - *m_previousRunningFrame), MaxAnimationAdvance);

			m_animationTimeNS.fetch_add(advance.count(), std::memory_order_relaxed);
		}

		m_previousRunningFrame = now;
	}

	bool
	Renderer::beginFrame () noexcept
	{
		m_acquiredImageIndex.reset();

		/* NOTE: A lost device renders nothing any more: Core stops the engine. */
		if ( this->isDeviceLost() )
		{
			return false;
		}

		/* 1. A degraded swap-chain drops the frame: renderFrame() recreates it, inside the scene lock (the
		 * recreation reconfigures the scene target and the post-processor). A swap-chain whose extent no longer
		 * matches the window is degraded first (a resize lost on the way: Wayland reports no out-of-date). */
		m_swapChain->degradeIfExtentIsStale();

		if ( this->isSwapChainDegraded() )
		{
			return false;
		}

		auto & currentFrameScope = m_rendererFrameScope[m_currentFrameIndex];

		/* 2. Wait for the previous use of this frame's resources to complete. */
		if ( currentFrameScope.inFlightFence()->wait(m_timeout) )
		{
			m_statistics.stop();

			/* The fence guarantees this slot's timestamp queries are available: harvest
			 * the timings of the frame submitted framesInFlight() frames ago, stall-free. */
			if ( m_GPUProfiler != nullptr )
			{
				m_GPUProfiler->harvest(m_currentFrameIndex);
			}

			/* The same fence covers the frame captures and the video copies submitted with this slot. */
			m_frameCapture.onFrameSlotRetired(m_currentFrameIndex);
			m_recorder.onFrameSlotRetired(m_currentFrameIndex);

			/* And the overflow census batch recorded into it: harvested whether or not the chain runs this frame. */
			m_postProcessor.onFrameSlotRetired(m_currentFrameIndex);

			/* And the indirect commands its draws read: rewound for this frame's render lists. */
			if ( m_MDIBatchBuilder != nullptr )
			{
				m_MDIBatchBuilder->beginFrame(m_currentFrameIndex);
			}

			currentFrameScope.prepareForNewFrame();

			this->checkMemoryBudget();

			/* The idle staging buffers go back: the large ones at once, all of them after a short idle delay (never waits on an upload). */
			m_transferManager.releaseIdleStagingBuffers();
		}
		else
		{
			/* NOTE: No abort (caution-points § A lost device stops the engine at once and cleanly): a lost
			 * device was latched by the wait itself; a fence that never signals within m_timeout is treated as a lost
			 * device too — teardown must not wait on it for ever. Core then stops the engine cleanly. */
			if ( !this->isDeviceLost() )
			{
				TraceError{ClassId} << "The fence of the frame #" << m_currentFrameIndex << " did not signal within " << m_timeout / 1000000U << " ms : the device is considered lost.";

				m_device->dumpDeviceLostDiagnostics("Renderer::beginFrame (fence timeout)");
			}

			return false;
		}

		/* 3. Get the new frame to render to.
		 * NOTE: The returned index addresses a SWAP-CHAIN IMAGE, in an arbitrary order that has
		 * nothing to do with m_currentFrameIndex. Everything indexed by it (the present
		 * semaphore, the framebuffer) must use it, and never the frame index. */
		m_acquiredImageIndex = m_swapChain->acquireNextImage(currentFrameScope.imageAvailableSemaphore(), m_timeout);

		return m_acquiredImageIndex.has_value();
	}

	void
	Renderer::checkMemoryBudget () noexcept
	{
		constexpr auto Interval = std::chrono::seconds{2};

		const auto now = std::chrono::steady_clock::now();

		if ( now - m_lastMemoryBudgetCheck < Interval || m_device == nullptr )
		{
			return;
		}

		m_lastMemoryBudgetCheck = now;

		for ( const auto & heap : m_device->memoryBudgets() )
		{
			if ( !heap.deviceLocal || heap.heapIndex >= 64 || heap.budget == 0 )
			{
				continue;
			}

			const auto bit = uint64_t{1} << heap.heapIndex;
			constexpr auto MiB = 1048576.0;

			/* NOTE: AT the budget, not over it: VMA stops a device-local heap at its budget and places the rest in
			 * system memory (JungleRuins: usage 7154 MiB = budget 7154 MiB, 22 GB spilled), so "usage > budget" misses
			 * exactly the case that matters. */
			const auto atBudget = static_cast< double >(heap.usage) >= 0.98 * static_cast< double >(heap.budget);

			if ( atBudget && (m_overBudgetHeaps & bit) == 0 )
			{
				m_overBudgetHeaps |= bit;

				TraceWarning{ClassId} <<
					"GPU memory AT ITS BUDGET on device-local heap " << heap.heapIndex << ": " <<
					( static_cast< double >(heap.usage) / MiB ) << " MiB used for a budget of " << ( static_cast< double >(heap.budget) / MiB ) << " MiB "
					"(heap " << ( static_cast< double >(heap.size) / MiB ) << " MiB, this engine's allocations " << ( static_cast< double >(heap.allocationBytes) / MiB ) << " MiB). "
					"New allocations go to system memory: frames may stall for seconds, a device may be lost. "
					"Breakdown: Core.RendererService.getGPUMemory().";

				/* Once per crossing, the largest groups straight into the log: the run that crosses the budget may
				 * lose its device before anyone can ask (JungleRuins, 2026-10-04). */
				for ( const auto & group : this->gpuAllocationGroups(12) )
				{
					TraceWarning{ClassId} <<
						"  GPU memory group: heap " << FastJSON::getValue< uint32_t >(group, "heap").value_or(0) << ", " <<
						FastJSON::getValue< std::string >(group, "kind").value_or("?") << " " << FastJSON::getValue< std::string >(group, "usage").value_or("?") << ": " <<
						FastJSON::getValue< uint64_t >(group, "count").value_or(0) << " allocations, " << FastJSON::getValue< double >(group, "MiB").value_or(0.0) << " MiB (largest " <<
						FastJSON::getValue< double >(group, "largestMiB").value_or(0.0) << " MiB).";
				}
			}
			else if ( (m_overBudgetHeaps & bit) != 0 && static_cast< double >(heap.usage) < 0.9 * static_cast< double >(heap.budget) )
			{
				m_overBudgetHeaps &= ~bit;

				TraceInfo{ClassId} << "GPU memory back under budget on device-local heap " << heap.heapIndex << ": " << ( static_cast< double >(heap.usage) / MiB ) << " MiB of " << ( static_cast< double >(heap.budget) / MiB ) << " MiB.";
			}
		}
	}

	void
	Renderer::abandonFrame () noexcept
	{
		if ( !m_acquiredImageIndex.has_value() )
		{
			return;
		}

		m_acquiredImageIndex.reset();

		/* The fence was waited, not reset: the draining batch must not signal it again. */
		this->discardAcquiredImage(m_rendererFrameScope[m_currentFrameIndex], false);
	}

	void
	Renderer::renderFrame (const std::shared_ptr< Scenes::Scene > & scene, const Overlay::Manager & overlayManager, const Scenes::Editor::Manager * editorManager) noexcept
	{
		/* What a frame traces is bound BY that frame, FOR that frame (frameRayTracing()): it starts unbound — nothing of
		 * the previous frame, whatever its scene — and nothing outlives it, on every exit path below. */
		const RayTracing::FrameGuard rayTracingFrameGuard{m_rayTracing};

		/* NOTE: A lost device: no recreation, no submit (Core stops the engine). */
		if ( this->isDeviceLost() )
		{
			return;
		}

		/* Without an image, the frame drops: beginFrame() found the swap-chain degraded, or its acquisition timed out. */
		if ( !m_acquiredImageIndex.has_value() )
		{
			/* NOTE: A degraded swap-chain is recreated here, retried after a failure, given up after a limit (Core then
			 * stops the engine). */
			if ( this->isSwapChainDegraded() )
			{
				this->retryDegradedSwapChain();
			}

			return;
		}

		const uint32_t imageIndex = m_acquiredImageIndex.value();

		m_acquiredImageIndex.reset();

		auto & currentFrameScope = m_rendererFrameScope[m_currentFrameIndex];

		/* Destroy retired resources once all in-flight frames have completed.
		 * After framesInFlight() fence waits (beginFrame()), every command buffer that could
		 * reference them has finished execution and been re-recorded.
		 * NOTE: Inside the scene lock, as it always was: a scene deletion retires resources from
		 * the main thread under the exclusive access, never concurrently with this. */
		m_deferredDestructor.tick();

		/* 4. Reset the fence. */
		if ( !currentFrameScope.inFlightFence()->reset() )
		{
			TraceError{ClassId} << "Something wrong happens while reset the fence for image #" << m_currentFrameIndex << '!';

			/* The fence is still signaled, so the empty batch must not signal it again. */
			this->discardAcquiredImage(currentFrameScope, false);

			return;
		}

		/* 5. The new frame rendering is starting now. */
		m_statistics.start();

		m_renderedFrameSerial++;

		/* Before the shadow maps and the render-to-textures: they are submitted ahead of the main command buffer
		 * and may record profiling scopes (host query reset only, see GPUProfiler). */
		if ( m_GPUProfiler != nullptr )
		{
			m_GPUProfiler->openFrame(m_currentFrameIndex);
		}

		/* With or without a scene: an application drawing its interface alone is captured too. */
		m_frameServesCapture = m_frameCapture.needsFrames();

		/* NOTE: Offscreen rendering */
		if ( scene != nullptr )
		{
			/* Frame-begin contract: resets the scene's frame-linear instance transforms
			 * staging BEFORE any prepareRender() of this frame (render-to-textures included).
			 * The skinning frame cursor selects the skinning SSBO section of this frame and
			 * deduplicates the per-frame pose upload (see RenderableInstance::Abstract). */
			RenderableInstance::Abstract::setSkinningFrameCursor(++m_skinningFrameCursor);

			scene->beginRenderFrame();

			/* ⚠️ [ONE FRAME, ONE TRUTH] Both of these used to run in Core::renderingTask(), BEFORE
			 * this function and therefore before the in-flight fence above. They belong here:
			 * after the fence, and after beginRenderFrame() has latched the read state index this
			 * whole frame will use.
			 * Jitter FIRST — the temporal anti-aliasing contract is that every consumer of the
			 * frame (the view UBO projection, the push-constant MVPs, the instance transforms
			 * header) sees the same jittered matrix. */
			this->prepareFrameJitter(scene.get());

			/* The perceptual quality factor of the frame: before its first pass, the shadow maps and the probes included, so that everything
			 * the frame draws reads the same number (owner, 2026-12-25: a constant for the image). */
			this->latchPerceptualQualityFactor(scene);

			/* Materials whose dynamic properties changed: the region of THIS frame in flight, after its fence
			 * (the other regions may still be read by the frames in flight). */
			this->flushMaterialVideoMemoryUpdates();
			/* The edited files of the materials: before the first pass, so that a frame draws one version. */
			m_shaderMaterialReloader.update(m_primaryServices.threadPool().get());
			this->flushGeometryVideoMemoryUpdates();
			this->updateSurfaceGeometries(scene->frameReadStateIndex());

			/* Read ONCE for the frame: the console may switch them meanwhile (setShadowMapsEnabled()), and the
			 * video memory updated for a target must be the one of a target this frame renders. */
			const bool shadowMapsEnabled = this->isShadowMapsEnabled();
			const bool renderToTexturesEnabled = this->isRenderToTexturesEnabled();

			scene->updateVideoMemory(shadowMapsEnabled, renderToTexturesEnabled);

			/* Before every pass that draws the sky: the render-to-textures (probes) draw it too. */
			this->renderSkyAtmosphere(currentFrameScope, *scene, m_graphicsQueue);

			if ( shadowMapsEnabled )
			{
				/* [VULKAN-SHADOW] */
				this->renderShadowMaps(currentFrameScope, *scene, m_graphicsQueue);
			}

			if ( renderToTexturesEnabled )
			{
				this->renderRenderToTextures(currentFrameScope, *scene, m_graphicsQueue);
			}

			/* Forward any unconsumed primary semaphores (shadow maps) to secondary,
			 * so the final submit correctly waits on them. */
			currentFrameScope.promotePrimaryToSecondary();
		}

		/* Then we need the command buffer linked to this image by its index. */
		const auto commandBuffer = currentFrameScope.getCommandBuffer(m_swapChain.get());

		if ( commandBuffer == nullptr || !commandBuffer->begin() )
		{
			this->discardAcquiredImage(currentFrameScope, true);

			return;
		}

		/* GPU checkpoint (VK_NV_device_diagnostic_checkpoints): a lost device names the last region reached. */
		m_device->setCheckpoint(commandBuffer->handle(), "frame:begin");

		/* Query pool reset must be recorded outside a render pass: right here, before
		 * any rendering strategy records its first pass. */
		if ( m_GPUProfiler != nullptr )
		{
			m_GPUProfiler->beginFrame(*commandBuffer, m_currentFrameIndex);
		}

		/* The smoke of the explosions, for every surface it shades on this frame (Scene::updateVideoMemory() told the views). ⚠️ Before the
		 * post-process stack is synchronized below: the effect which prepared it writes it. */
		if ( scene != nullptr )
		{
			scene->recordSmokeShadow(*commandBuffer);
			scene->recordMediaAhead(*commandBuffer);
		}

		/* Lazy creation/destruction of the internal scene target based on post-processor state.
		 * When PP is enabled: create the HDR scene target and reconfigure PP with it.
		 * When PP is disabled: destroy the scene target and return to direct swap-chain rendering.
		 * NOTE: Defer creation until the scene's PostProcessStack is ready. The logic thread
		 * may still be building the scene when the render thread first reaches this point.
		 * Creating the scene target without the stack leads to wrong formats (no HDR/depth/normals). */
		const auto * stack = scene != nullptr ? scene->postProcessStack() : nullptr;

		/* Physical camera contract: the ACTIVE camera declares its photographic effects
		 * (enableDepthOfField()/enableHDR()); the stack (de)materializes them here, once
		 * per frame on the render thread. When the effect set changes, the scene target is
		 * retired so the lazy block below reconfigures the pipeline with the fresh
		 * requirements (HDR may appear or disappear with the tone mapping).
		 * The chain is CREATED ON DEMAND: the camera is the photographic authority, so a scene
		 * whose author never built a stack must still honour it. Without this, enableHDR() on
		 * such a scene was silently ignored and the raw photometric radiance reached an LDR
		 * swap-chain — pure white in daylight, pure black at night. */
		if ( scene != nullptr )
		{
			const auto camera = scene->activeCamera();

			if ( stack == nullptr && camera != nullptr && camera->requiresPostProcessing() )
			{
				stack = &scene->requirePostProcessStack();
			}

			if ( stack != nullptr && scene->postProcessStack()->syncCameraEffects(camera.get(), *this) && m_sceneTarget != nullptr )
			{
				m_deferredDestructor.retireAction([target = std::move(m_sceneTarget)] {
					target->destroyRenderTarget();
				});
			}

			/* The SCENE's contract, the camera's sibling: a scene holding volumetric clouds gets the pass
			 * that draws them, stack or not (PostProcessStack::syncSceneEffects(); owner decision
			 * 2026-09-24, "placing a cloud is enough"); a scene under a physical sky gets its aerial
			 * perspective (owner decision 2026-10-25), and its stars when the sky names a catalogue; a scene whose lights
			 * show their sources gets the light glints; a scene whose sea declares its water gets the water
			 * volume of its underwater view (owner decision 2026-11-23). The new occupant brings its G-buffer
			 * requirements: a scene target which does not serve them is retired, as a camera change does.
			 * ⚠️ AFTER renderSkyAtmosphere(): the physical sky is the one this frame submitted. */
			/* What was only announced counts: its pass is built before anything burns (Scene::expectCombustion()). */
			const auto & mediumVolumes = scene->mediumVolumeSet();
			const auto * clouds = mediumVolumes.empty() && !mediumVolumes.needsCombustion() ? nullptr : &mediumVolumes;
			const bool physicalSky = this->frameSkyAtmosphere() != nullptr;
			const bool starField = this->frameStarField() != nullptr;
			/* A light of the scene shows a visible source: its glints (graphics doc 43). */
			const bool lightGlints = scene->lightSet().hasVisibleSource(scene->frameReadStateIndex());
			/* The scene's sea declares its water: its underwater view (engine item underwater-view). */
			const bool declaredWater = sceneDeclaredSea(scene.get()) != nullptr;

			if ( clouds != nullptr || physicalSky || lightGlints || declaredWater )
			{
				if ( stack == nullptr )
				{
					stack = &scene->requirePostProcessStack();
				}

				if ( scene->requirePostProcessStack().syncSceneEffects(clouds, physicalSky, starField, lightGlints, declaredWater, *this) && m_sceneTarget != nullptr && !m_postProcessor.servesRequirements(*stack) )
				{
					m_deferredDestructor.retireAction([target = std::move(m_sceneTarget)] {
						target->destroyRenderTarget();
					});
				}
			}

			/* The owner's SELECTION, applied here and nowhere else.
			 * ⚠️ This is the single site where a chain effect is enabled or disabled, and that
			 * is what makes the console switch safe: the console records an intent on the MAIN
			 * thread, this thread applies it at a frame boundary. Enabling an effect from the
			 * main thread — a key handler, a console command — races the chain walk below.
			 * ⚠️ AFTER syncCameraEffects() and BEFORE syncSlotPairings(): it may materialize an
			 * occupant and change which one is enabled, which is precisely what the pairings
			 * mirror. */
			/* What this frame offers the occupants (PostProcessStack::FrameCapabilities), decided ONCE, here: the
			 * selection and the indirect-diffuse answer below read the same value.
			 * Ray tracing: the session can trace AND the scene being rendered holds an acceleration structure — its
			 * previous build; the first frame of a scene has none, which the selection's grace period waits for.
			 * Never what the previous frame left: its scene may be gone. */
			const PostProcessStack::FrameCapabilities capabilities{
				.lightSet = &scene->lightSet(),
				.clouds = sceneMediumVolumeSet(scene.get()),
				.rayTracing = m_rayTracing.usable() && scene->hasAccelerationStructure(),
				.mainLight = scene->lightSet().publishedMainLight(scene->frameReadStateIndex()).light != nullptr,
				.mainLightShadows = !scene->lightSet().publishedMainLight(scene->frameReadStateIndex()).shadowsOff
			};

			if ( stack != nullptr )
			{
				scene->postProcessStack()->syncSlotSelection(*this, capabilities);
			}

			/* Producer/consumer pairings BETWEEN slots, refreshed every frame on this thread.
			 * ⚠️ AFTER syncCameraEffects(): that call materializes and destroys effects, so a
			 * pairing wired before it could hand out a pointer into a retired effect. And
			 * BEFORE any recording: the chain reads what this wires.
			 * Unconditional and idempotent by design — the state it mirrors (which occupant of
			 * a slot is enabled, whether it is created) changes without going through
			 * addEffect()/removeEffect(), so there is no change event to hang it on. */
			/* cppcheck-suppress duplicateCondition ; a separate step, ordered AFTER syncCameraEffects() (see the comment above). */
			if ( stack != nullptr )
			{
				scene->postProcessStack()->syncSlotPairings(sceneMediumVolumeSet(scene.get()));
			}

			/* The answer to the logic thread's question "does an enabled effect provide the indirect diffuse ?"
			 * (Scene::updateIBLDiffuseOwnership()), published HERE, once this frame's effects and their enabled states
			 * are final: the chain and the acceleration structure it asks about are this thread's alone. */
			scene->publishIndirectDiffuseProvider(stack != nullptr && scene->postProcessStack()->hasEnabledIndirectDiffuseProvider(capabilities));

			/* The master switch says the user ALLOWS post-processing; this says there is
			 * something to run. A scene with an empty chain and a bare camera stays on the
			 * direct path and pays nothing — which is why the switch can default to ON and
			 * stop being an application responsibility. Computed AFTER the sync above: the
			 * effects a camera just materialized count from this very frame. */
			m_postProcessingActive =
				m_postProcessor.isEnabled() &&
				( ( stack != nullptr && ( stack->hasEffects() || stack->hasDisplayEffects() ) ) || ( camera != nullptr && camera->hasLensEffects() ) );
		}
		else
		{
			m_postProcessingActive = false;
		}

		/* The display and lens effects can read the depth and the normals too. A change of what they need retires the scene
		 * target, which the block below makes again. */
		const auto finalRequirements = finalPassRequirements(stack, scene != nullptr ? scene->activeCamera().get() : nullptr);

		if ( std::exchange(m_finalPassRequirements, finalRequirements) != finalRequirements && m_sceneTarget != nullptr )
		{
			m_deferredDestructor.retireAction([target = std::move(m_sceneTarget)] {
				target->destroyRenderTarget();
			});
		}

		if ( m_postProcessingActive && m_sceneTarget == nullptr && stack != nullptr )
		{
			/* Pre-update cached requirements so recreateSceneTarget() picks up
			 * correct formats (HDR color, normals MRT) before creating the target. */
			m_postProcessor.updateCachedRequirements(
				stack->requiresHDR(),
				stack->requiresDepth() || finalRequirements.depth,
				stack->requiresNormals() || finalRequirements.normals,
				stack->requiresMaterialProperties(),
				stack->requiresAlbedo(),
				stack->requiresVelocity(),
				stack->requiresSpriteLight());

			if ( this->recreateSceneTarget() )
			{
				if ( !m_postProcessor.configure(
					std::static_pointer_cast< RenderTarget::Abstract >(m_sceneTarget),
					stack->requiresHDR(),
					stack->requiresDepth() || finalRequirements.depth,
					stack->requiresNormals() || finalRequirements.normals,
					stack->requiresMaterialProperties(),
					stack->requiresAlbedo(),
					stack->requiresVelocity(),
					stack->requiresSpriteLight()) )
				{
					TraceError{ClassId} << "Unable to reconfigure the post-processor with the scene target!";
				}
			}
		}
		else if ( !m_postProcessingActive && m_sceneTarget != nullptr )
		{
			/* Defer destruction: retire the scene target so that in-flight command
			 * buffers finish referencing its resources (framebuffer, render pass,
			 * images) before they are destroyed. */
			m_deferredDestructor.retireAction([target = std::move(m_sceneTarget)] {
				target->destroyRenderTarget();
			});
		}

		/* The frame's pre-exposure: every input is final here (the camera sync, the post-processing decision, the
		 * scene target), and nothing of this frame has written a radiance yet. */
		this->latchPreExposure(scene.get());

		/* After the sky's environment stage (renderSkyAtmosphere()), before the chain records. */
		this->latchTemporalDiscontinuity(scene);

		/* Dispatch to the appropriate rendering strategy.
		 * NOTE: The post-processing path is only taken when there IS an active scene. The
		 * PostProcessor is a renderer-global service that executes the ACTIVE scene's post-process
		 * stack and holds the final composite descriptor referencing that stack's effect outputs
		 * (e.g. FXAASharpenOutput). With no active scene (just deleted/disabled) the stack is being
		 * torn down, so we must NOT run the composite against its stale, about-to-be-destroyed
		 * descriptors — fall back to direct rendering (black frame), exactly like a plain scene
		 * deletion. Same multi-scene rule as the bindless table: a global service only ever
		 * mirrors the active scene. */
		if ( scene != nullptr && m_sceneTarget != nullptr && m_postProcessingActive )
		{
			this->renderFrameWithInternal(scene, overlayManager, editorManager, currentFrameScope, commandBuffer);
		}
		else
		{
			this->renderFrameDirect(scene, overlayManager, editorManager, currentFrameScope, commandBuffer);
		}

		/* The frame's diagnostics (overflow census, tone mapper metering), for the console: the chain has run. */
		this->publishFrameDiagnostics(scene.get());

		/* Archive the view state consumed by this frame (frame-history contract).
		 * MUST happen after the frame's command buffer is recorded: during the recording of
		 * frame N, temporal effects (RTGI reprojection) read the archive holding frame N-1.
		 * The state the scene latched for this frame: the one every pass of it read. */
		if ( scene != nullptr )
		{
			this->mainRenderTarget()->viewMatrices().archiveStateAfterRendering(scene->frameReadStateIndex());
		}

		/* Frame capture (screenshot, temporal capture): the swap-chain image is complete, UI included, and still
		 * ACQUIRED — the only moment the engine owns what it presents. One atomic load when nothing is armed. */
		bool frameCaptured = false;

		/* NOTE: A capture armed after this frame began takes the next one: this one may be drawn with less detail. */
		if ( m_frameServesCapture && m_frameCapture.wantsFrame() )
		{
			frameCaptured = this->recordFrameCapture(scene.get(), *commandBuffer, imageIndex);
		}

		/* RushMaker: the video copy belongs to the same batch, for the same reason. ⚠️⚠️ It used to be a separate
		 * submit after the present, on another queue of the family (Vulkan::Device::getGraphicsQueue() rotates):
		 * nothing ordered it after this frame, and the video jumped back 3-4 frames whenever the GPU ran behind. */
		bool frameRecorded = false;

		if ( m_recorder.wantsFrame() )
		{
			if ( const auto image = m_swapChain->colorImage(imageIndex); image != nullptr )
			{
				frameRecorded = m_recorder.recordFrameCopy(*commandBuffer, *image, m_swapChain->finalColorLayout(), m_currentFrameIndex);
			}
		}

		/* The frame's last read of the published state is behind us (archive, capture). */
		if ( scene != nullptr )
		{
			scene->endRenderFrame();
		}

		if ( m_GPUProfiler != nullptr )
		{
			m_GPUProfiler->endFrame(*commandBuffer);
		}

		m_device->setCheckpoint(commandBuffer->handle(), "frame:end");

		if ( !commandBuffer->end() )
		{
			if ( frameCaptured )
			{
				m_frameCapture.confirmSubmit(false);
			}

			if ( frameRecorded )
			{
				m_recorder.confirmSubmit(false);
			}

			this->discardAcquiredImage(currentFrameScope, true);

			return;
		}

		/* 6. Submit the work on the GPU and present. */
		{
			/* Build wait stages: FRAGMENT_SHADER for render-to-textures, COMPUTE_SHADER for the shadow maps the grid of the air
			 * reads (AirGrid), COLOR_ATTACHMENT_OUTPUT for swap-chain */
			StaticVector< VkPipelineStageFlags, 16 > waitStages(
				currentFrameScope.secondarySemaphores().size(),
				VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT
			);

			/* Add swap-chain image available semaphore and wait at COLOR_ATTACHMENT_OUTPUT stage */
			currentFrameScope.secondarySemaphores().emplace_back(currentFrameScope.imageAvailableSemaphore()->handle());
			waitStages.emplace_back(VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);

			/* The present semaphore belongs to the ACQUIRED IMAGE, not to the frame slot: only the
			 * re-acquisition of that image proves the previous present released it. */
			VkSemaphore presentSemaphoreHandle = m_presentSemaphores[imageIndex]->handle();

			/* NOTE: Every batch that may read uploaded data waits for the uploads on the GPU (Vulkan::Device::uploadFrontier()):
			 * they run on other queues, or before this batch on this one, and nothing else orders them before this read. Taken
			 * after recording, so a resource found ready while recording is covered. */
			const auto uploads = m_device->uploadFrontier();

			/* Fault injection: this submission is refused before it reaches the queue (test builds only). */
			bool submissionRefused = false;

			if constexpr ( FaultInjectionEnabled )
			{
				submissionRefused = m_frameSubmitFailureInjected.exchange(false, std::memory_order_acq_rel);

				if ( submissionRefused )
				{
					TraceError{ClassId} << "FAULT INJECTION: the main submission of the frame #" << m_currentFrameIndex << " is refused.";
				}
			}

			if ( submissionRefused || !m_graphicsQueue->submit(*commandBuffer, SynchInfo{}
					.waits(currentFrameScope.secondarySemaphores(), waitStages)
					.waitsFor({uploads.data(), uploads.size()})
					.signals({&presentSemaphoreHandle, 1})
					.withFence(currentFrameScope.inFlightFence()->handle())
				) )
			{
				if ( frameCaptured )
				{
					m_frameCapture.confirmSubmit(false);
				}

				if ( frameRecorded )
				{
					m_recorder.confirmSubmit(false);
				}

				this->discardAcquiredImage(currentFrameScope, true);

				return;
			}

			if ( frameCaptured )
			{
				m_frameCapture.confirmSubmit(true);
			}

			if ( frameRecorded )
			{
				m_recorder.confirmSubmit(true);
			}

			{
				/* NOTE: vkQueuePresentKHR() sets the surface's explicit-synchronization points, attaches and commits as separate
				 * requests: no other thread may commit the surface in between (Window::lockNativeSurface(), Wayland). */
				const auto surfaceLock = m_window.lockNativeSurface();

				m_swapChain->present(imageIndex, m_graphicsQueue, presentSemaphoreHandle);
			}
		}

		/* NOTE: The modulo is below the frame scope count (at most 5, a StaticVector). */
		m_currentFrameIndex = static_cast< uint32_t >((m_currentFrameIndex + 1) % m_rendererFrameScope.size());

		this->applyFrameRateLimit();
	}

	void
	Renderer::renderFrameDirect (const std::shared_ptr< Scenes::Scene > & scene, const Overlay::Manager & overlayManager, const Scenes::Editor::Manager * editorManager, RendererFrameScope & /*currentFrameScope*/, const std::shared_ptr< CommandBuffer > & commandBuffer) noexcept
	{
		auto * const scenePtr = scene.get();

		/* Prepare scene render lists once (frustum culling, Z-sorting). */
		const bool sceneHasContent = scenePtr != nullptr && scenePtr->prepareRender(m_swapChain);

		/* Mirror the active scene's bindless texture set into the global descriptor table before
		 * any pass samples it (RT effects), then record the deferred TLAS build (no CPU stall). */
		if ( scenePtr != nullptr )
		{
			/* How the sea lets the light through, and its caustics' textures filed in the scene's set: before the sync. */
			scenePtr->syncSeaLight();

			m_bindlessTextureManager.syncTextureSet(m_currentFrameIndex, scenePtr->bindlessTextureSet(), scenePtr->lifetimeMS());

			scenePtr->recordTLASBuild(commandBuffer->handle(), m_rayTracing.skinnedGeometryProcessor());

			/* The clouds' shadow map, read by the lit materials of THIS frame. */
			scenePtr->recordCloudShadowMap(*commandBuffer, *this, this->frameView(*scenePtr).position());
		}

		m_device->setCheckpoint(commandBuffer->handle(), "frame:scene");

		/* Render pass 1: Scene rendering (clears buffers). */
		commandBuffer->beginRenderPass(*m_swapChain->framebuffer(), m_swapChain->renderArea(), m_swapChainClearColors, VK_SUBPASS_CONTENTS_INLINE);

		/* Render opaque and translucent objects in the MSAA render pass. */
		if ( sceneHasContent )
		{
			scenePtr->renderOpaque(m_swapChain, *commandBuffer);
			scenePtr->renderTranslucent(m_swapChain, *commandBuffer);

			if ( this->isTBNSpaceRenderingEnabled() )
			{
				scenePtr->renderTBNSpace(m_swapChain, *commandBuffer);
			}
		}

		commandBuffer->endRenderPass();

		/* The selection outline's source: the highlighted entities' depth alone, through the main camera ("custom
		 * depth"), outside any render pass — as on the internal-target path, at the swap-chain's size. */
		bool selectionOutlined = false;

		if ( sceneHasContent )
		{
			const auto & extent = m_swapChain->extent();

			selectionOutlined = m_selectionOutline.recordDepth(*commandBuffer, *scenePtr, extent.width, extent.height, m_swapChain->viewMatrices());
		}

		/* Grab pass: capture the resolved scene into a sample-able texture (same frame).
		 * NEED-DRIVEN: armed whenever the frame contains TranslucentGB objects (grab-pass
		 * transmission/refraction materials) — `enableGrabPass(true)` remains a manual
		 * force-on. ⚠️ The flag alone used to gate this blit and NOTHING ever set it: the
		 * machinery was pre-allocated but dead, and every grab-pass material sampled an
		 * unfilled slot (measured on CarConcept: uniform sky-blue glass, no interior). */
		/* The outline needs the SCENE's depth too (full where visible, dimmed where hidden): the only sample-able copy of
		 * it on this path is this grab (the swap-chain depth is an attachment of the pass the outline draws in). */
		const bool drawsWater = sceneHasContent && scenePtr->hasWaterThroughGrabPass();
		const bool drawsGlasses = sceneHasContent && scenePtr->hasTranslucentGBObjects();
		const bool grabbed = ( this->isGrabPassEnabled() || selectionOutlined || drawsWater || drawsGlasses ) && m_grabPass != nullptr && m_grabPass->isCreated();

		if ( grabbed )
		{
			const auto * srcDepth = m_grabPass->hasDepth() ? m_swapChain->currentDepthStencilImage().get() : nullptr;

			m_grabPass->recordBlit(*commandBuffer, *m_swapChain->currentColorImage(), srcDepth);
		}

		/* Render pass 2: Post-processing and overlay (preserves scene content).
		 * TranslucentGB objects render here, after the grab pass blit, so they
		 * can sample the captured scene through the grab pass texture. */
		commandBuffer->beginRenderPass(*m_swapChain->postProcessFramebuffer(), m_swapChain->renderArea(), m_swapChainClearColors, VK_SUBPASS_CONTENTS_INLINE);

		/* Render the water, then the translucent grab-pass objects (refraction, etc.).
		 * NOTE: On this path a glass shows the picture without the water, and what is blended is drawn before the water
		 * (Scene::populateRenderLists()): the second pass of the swap chain takes other pipelines than the first. */
		if ( drawsWater )
		{
			scenePtr->renderWater(m_swapChain, *commandBuffer);
		}

		if ( drawsGlasses )
		{
			scenePtr->renderTranslucentGB(m_swapChain, *commandBuffer);
		}

		/* Post-processing: end RP2, blit the complete scene, restart RP2, draw fullscreen quad.
		 * NOTE: Only run the composite when there IS an active scene. The PostProcessor stays
		 * "enabled" (a user/demo master switch) after a scene is deleted, but with no scene there is
		 * nothing rendered to blit and the composite's primary-sampler descriptor points at a
		 * destroyed/null image (the deleted scene's effect output) → invalid render pass + device
		 * lost. With no scene we fall through as a plain cleared frame (black), like a non-PP scene. */
		if ( scenePtr != nullptr && m_postProcessingActive )
		{
			commandBuffer->endRenderPass();

			m_postProcessor.recordBlit(*commandBuffer);

			/* Bind what THIS frame traces — the structure it just built and the scene's buffers — for the post-process
			 * effects (frameRayTracing(); nothing is bound when the scene has no structure). */
			m_rayTracing.bindFrame(m_currentFrameIndex, scenePtr->sceneMetaData(), scenePtr->lightSet());

			/* The radiance cache is refreshed HERE: after the TLAS build and the RT set of the
			 * frame, before any traced effect reads it. */
			m_postProcessor.setSkyStarMask(sceneStarMask(scenePtr));
			this->recordIrradianceProbeUpdate(commandBuffer, scenePtr);

			m_device->setCheckpoint(commandBuffer->handle(), "frame:post-process");

			/* Process scene effects (multi-pass). */
			if ( scenePtr->hasPostProcessStack() )
			{
				m_postProcessor.executeIndirectPostProcessEffects(*commandBuffer, *scenePtr->postProcessStack(), this->frameView(*scenePtr), &scenePtr->lightSet(), scenePtr->activeCamera().get(), sceneSkyLuminance(scenePtr), sceneAtmosphericMedium(scenePtr), sceneMediumVolumeSet(scenePtr), sceneDeclaredSea(scenePtr));
			}

			/* The display and lens effects: the scene stack's display effects (AA, sharpening) followed by the camera
			 * lens effects. Every pass of them but the last is recorded here, outside the final render pass.
			 * The snapshot is RETAINED in this frame's slot: it only drops when the slot is
			 * reused (fence passed), so effects removed meanwhile survive until the GPU is
			 * done with them. */
			const auto camera = scenePtr->activeCamera();

			auto & lensEffectsSnapshot = m_lensEffectsSnapshots[this->currentFrameIndex()];
			lensEffectsSnapshot = composeFinalPassEffects(scenePtr->postProcessStack(), camera.get());

			const auto finalView = scenePtr != nullptr && m_finalPassRequirements.depth ? std::optional{this->frameView(*scenePtr)} : std::nullopt;

			m_postProcessor.prepareDirectPostProcessEffects(*commandBuffer, lensEffectsSnapshot != nullptr ? *lensEffectsSnapshot : EmptyLensEffects, finalView.has_value() ? &*finalView : nullptr);

			commandBuffer->beginRenderPass(*m_swapChain->postProcessFramebuffer(), m_swapChain->renderArea(), m_swapChainClearColors, VK_SUBPASS_CONTENTS_INLINE);

			if ( !m_postProcessor.executeDirectPostProcessEffects(*commandBuffer) )
			{
				/* TODO: What we need to really do here, when it occurs? */
				/* NOTE: Traced once per failing episode: this pass is asked at every frame. */
				if ( !std::exchange(m_directPostProcessFailureTraced, true) )
				{
					Tracer::warning(ClassId, "Post-processor unable to execute the direct effects!");
				}
			}
			else
			{
				m_directPostProcessFailureTraced = false;
			}
		}

		/* The selection outline over the final image, then the paths in debug mode on top of it — the internal-target
		 * path's order. Their pipelines follow the render pass they are recorded in (this one is the swap-chain's
		 * post-process pass). */
		if ( selectionOutlined )
		{
			const auto & extent = m_swapChain->extent();

			m_selectionOutline.recordComposite(*commandBuffer, *m_swapChain->postProcessFramebuffer(), extent.width, extent.height, grabbed ? m_grabPass.get() : nullptr, this->frameView(*scenePtr), this->swapChainEncodesSRGB());
		}

		if ( scenePtr != nullptr && !scenePtr->instanceTransforms().debugPaths().empty() )
		{
			const auto & extent = m_swapChain->extent();

			m_pathDebugOverlay.record(*commandBuffer, *m_swapChain->postProcessFramebuffer(), extent.width, extent.height, scenePtr->instanceTransforms(), m_swapChain->viewMatrices(), scenePtr->frameReadStateIndex(), this->swapChainEncodesSRGB());
		}

		/* Render the scene debug helpers (compass) over the scene. */
		if ( scenePtr != nullptr )
		{
			scenePtr->renderDebugOverlay(*commandBuffer);
		}

		/* Render the editor gizmos over the scene. */
		if ( editorManager != nullptr && scenePtr != nullptr )
		{
			editorManager->render(*commandBuffer, scenePtr->frameReadStateIndex());
		}

		m_device->setCheckpoint(commandBuffer->handle(), "frame:overlay");

		/* Render the overlay system over the scene. */
		overlayManager.render(m_swapChain, *commandBuffer);

		commandBuffer->endRenderPass();
	}

	void
	Renderer::renderFrameWithInternal (const std::shared_ptr< Scenes::Scene > & scene, const Overlay::Manager & overlayManager, const Scenes::Editor::Manager * editorManager, RendererFrameScope & /*currentFrameScope*/, const std::shared_ptr< CommandBuffer > & commandBuffer) noexcept
	{
		auto * const scenePtr = scene.get();

		/* Prepare scene render lists once (frustum culling, Z-sorting)
		 * against the internal scene target (HDR float16 framebuffer). */
		const bool sceneHasContent = scenePtr != nullptr && scenePtr->prepareRender(m_sceneTarget);

		/* Mirror the active scene's bindless texture set into the global descriptor table before
		 * any pass samples it (RT effects), then record the deferred TLAS build (no CPU stall). */
		if ( scenePtr != nullptr )
		{
			/* How the sea lets the light through, and its caustics' textures filed in the scene's set: before the sync. */
			scenePtr->syncSeaLight();

			m_bindlessTextureManager.syncTextureSet(m_currentFrameIndex, scenePtr->bindlessTextureSet(), scenePtr->lifetimeMS());

			{
				const GPUProfiler::ScopedZone profilingZone{m_GPUProfiler.get(), *commandBuffer, "TLASBuild"};

				scenePtr->recordTLASBuild(commandBuffer->handle(), m_rayTracing.skinnedGeometryProcessor());
			}

			/* The clouds' shadow map, read by the lit materials of THIS frame: before the scene pass,
			 * outside any render pass. */
			if ( scenePtr->mediumVolumeSet().cloudCount() > 0 )
			{
				const GPUProfiler::ScopedZone profilingZone{m_GPUProfiler.get(), *commandBuffer, "CloudShadowMap"};

				scenePtr->recordCloudShadowMap(*commandBuffer, *this, this->frameView(*scenePtr).position());
			}
		}

		/* Their light is kept apart without an air too: the reflections take a smoke out of the picture with it. */
		const bool spritesHoldTheirAir = sceneHasContent && this->recordAirGrid(*scenePtr, *commandBuffer);
		const bool hasSprites = spritesHoldTheirAir || (sceneHasContent && scenePtr->hasFloatingSprites());

		m_postProcessor.setSpriteLight(hasSprites ? m_sceneTarget.get() : nullptr, spritesHoldTheirAir);

		GPUProfiler * profiler = m_GPUProfiler.get();

		if ( profiler != nullptr )
		{
			profiler->beginScope(*commandBuffer, "ScenePass");
		}

		/* RP-scene (internal target, CLEAR): Render opaque and translucent objects.
		 * One clear value per attachment the target actually has, in its attachment order: the target builds the
		 * subset (SceneRenderTarget::clearValues()) — it used to be rebuilt here by hand, one branch per combination. */
		const SceneRenderTarget::ClearPalette clearPalette{
			.color = m_clearColors[0],
			.normals = m_clearColors[1],
			.materialProperties = m_clearColors[2],
			.albedo = m_clearColors[3],
			.velocity = m_clearColors[4],
			.reactive = m_clearColors[6],
			.spriteLight = {},
			.depthStencil = m_clearColors[5]
		};
		const auto sceneClearValues = m_sceneTarget->clearValues(clearPalette);

		/* The deferred lights (DeferredLightResolve): ONE snapshot per frame, read both by the opaque half (which skips their
		 * forward passes) and by the resolve. An empty snapshot keeps the single scene pass. */
		Scenes::SkippedLights skippedLights{};
		Scenes::SkippedLights skippedTranslucentLights{};
		bool deferredLightsResolved = false;

		const DeferredLightResolve::Request deferredRequest{
			.punctualLights = this->isDeferredPunctualLightsEnabled(),
			.directionalLights = this->isDeferredDirectionalLightsEnabled(),
			.shadowMaps = this->isShadowMapsEnabled()
		};

		if ( sceneHasContent && (deferredRequest.punctualLights || deferredRequest.directionalLights) && scenePtr->lightSet().isEnabled() && m_sceneTarget->resumeFramebuffer() != nullptr )
		{
			deferredLightsResolved = m_deferredLightResolve.prepare(*m_sceneTarget, scenePtr->lightSet(), scenePtr->preparedReadStateIndex(), m_sceneTarget->viewMatrices(), deferredRequest);

			/* Nothing to resolve, yet prepare() sorted this frame's lights for this target: those which light nothing visible
			 * still skip their forward passes, translucent batches included (each forward light pass redraws the whole batch). */
			skippedLights = m_deferredLightResolve.skippedLights();
			skippedTranslucentLights = m_deferredLightResolve.skippedTranslucentLights();
		}

		m_device->setCheckpoint(commandBuffer->handle(), "frame:scene");

		commandBuffer->beginRenderPass(*m_sceneTarget->framebuffer(), m_sceneTarget->renderArea(), std::span< const VkClearValue >{sceneClearValues.data(), sceneClearValues.size()}, VK_SUBPASS_CONTENTS_INLINE);

		if ( sceneHasContent )
		{
			scenePtr->renderOpaque(m_sceneTarget, *commandBuffer, skippedLights);

			if ( deferredLightsResolved )
			{
				/* The scene pass is CUT: the resolve samples the opaque G-buffer, then the translucent half LOADS every
				 * attachment back in the RESUME variant of the scene pass — render-pass compatible with the pipelines
				 * sealed against the CLEAR one (the post-process LOAD variant is not: it carries subpass dependencies). */
				commandBuffer->endRenderPass();

				{
					const GPUProfiler::ScopedZone profilingZone{profiler, *commandBuffer, "DeferredLights"};

					static_cast< void >(m_deferredLightResolve.record(*commandBuffer, *m_sceneTarget, scenePtr->preparedReadStateIndex(), m_sceneTarget->viewMatrices(), scenePtr->smokeShadow()));
				}

				commandBuffer->beginRenderPass(*m_sceneTarget->resumeFramebuffer(), m_sceneTarget->renderArea(), std::span< const VkClearValue >{sceneClearValues.data(), sceneClearValues.size()}, VK_SUBPASS_CONTENTS_INLINE);
			}

			scenePtr->renderTranslucent(m_sceneTarget, *commandBuffer, skippedTranslucentLights);

			if ( this->isTBNSpaceRenderingEnabled() )
			{
				scenePtr->renderTBNSpace(m_sceneTarget, *commandBuffer);
			}

			/* NOTE: Last in the scene pass: the regions whose history is invalid this frame become reactive (TAA). */
			this->markInvalidTemporalHistory(*scenePtr, *commandBuffer);
		}

		commandBuffer->endRenderPass();

		if ( profiler != nullptr )
		{
			profiler->endScope(*commandBuffer);
		}

		/* Bind what THIS frame traces — the structure it just built and the scene's buffers — for the post-process
		 * effects (frameRayTracing(); nothing is bound when the scene has no structure, or without a scene).
		 * ⚠️ BEFORE the pre-translucency half below: RTGI traces there. */
		if ( scenePtr != nullptr )
		{
			m_rayTracing.bindFrame(m_currentFrameIndex, scenePtr->sceneMetaData(), scenePtr->lightSet());

			/* The radiance cache is refreshed HERE: after the TLAS build and the RT set of the frame,
			 * before any traced effect reads it. */
			m_postProcessor.setSkyStarMask(sceneStarMask(scenePtr));
			this->recordIrradianceProbeUpdate(commandBuffer, scenePtr);
		}

		/* ⚠️ THE FRAME IS CUT IN TWO around the TranslucentGB pass when it contains grab-pass
		 * objects and the stack holds an enabled pre-translucency effect (the indirect diffuse).
		 * That half runs NOW, on the opaque G-buffer, and writes its result back into the scene
		 * colour — so the material grab pass below captures a scene lit by its indirect diffuse
		 * and a glass TRANSMITS it. Before Aug 2026 the whole chain ran after the translucent
		 * pass: a surface seen through a glass never received any indirect light, and once the
		 * ownership contract switched the raster's own IBL leg off under RTGI it received none at
		 * all (measured on the watch dial). An uncut frame pays nothing new. */
		const bool drawsWater = sceneHasContent && scenePtr->hasWaterThroughGrabPass();
		const bool drawsGlasses = sceneHasContent && scenePtr->hasTranslucentGBObjects();
		const bool cutFrame = m_cutFrameAroundTranslucency && (drawsWater || drawsGlasses) && m_postProcessingActive && scenePtr->hasPostProcessStack() && scenePtr->postProcessStack()->hasEnabledPreTranslucencyEffect();

		if ( cutFrame )
		{
			m_device->setCheckpoint(commandBuffer->handle(), "frame:post-process (pre-translucency)");

			const GPUProfiler::ScopedZone profilingZone{profiler, *commandBuffer, "PostFXChain/PreTranslucency"};

			m_postProcessor.recordBlit(*commandBuffer);
			m_postProcessor.executeIndirectPostProcessEffects(*commandBuffer, *scenePtr->postProcessStack(), this->frameView(*scenePtr), &scenePtr->lightSet(), scenePtr->activeCamera().get(), sceneSkyLuminance(scenePtr), sceneAtmosphericMedium(scenePtr), sceneMediumVolumeSet(scenePtr), sceneDeclaredSea(scenePtr), ChainPhase::PreTranslucency);
		}

		/* Grab pass: capture the scene from the internal target for TranslucentGB refraction.
		 * The internal target's color image is in COLOR_ATTACHMENT_OPTIMAL (matching GrabPass expectations).
		 * NEED-DRIVEN (see the swap-chain path): armed by the frame's TranslucentGB content,
		 * `enableGrabPass(true)` remains a manual force-on. */
		const bool canGrab = m_grabPass != nullptr && m_grabPass->isCreated();

		if ( canGrab && (this->isGrabPassEnabled() || drawsWater || drawsGlasses) )
		{
			const GPUProfiler::ScopedZone profilingZone{profiler, *commandBuffer, "GrabPass"};

			const auto * srcDepth = m_grabPass->hasDepth() ? m_sceneTarget->depthStencilImage().get() : nullptr;

			m_grabPass->recordBlit(*commandBuffer, *m_sceneTarget->colorImage(), srcDepth);
		}

		/* THE WATER, then the blended objects before it (Scenes::WaterSide): a smoke writes no depth, a water drawn after it would
		 * cover it. What stands beyond the surface is in the picture the grab pass just took. */
		if ( drawsWater )
		{
			const GPUProfiler::ScopedZone profilingZone{profiler, *commandBuffer, "WaterPass"};

			this->resumeScenePass(*commandBuffer, sceneClearValues);

			/* The same skipped lights as the translucent pass (prepare() sorted them for this target): an ocean is redrawn once
			 * per light it is lit by. */
			scenePtr->renderWater(m_sceneTarget, *commandBuffer, skippedTranslucentLights);

			commandBuffer->endRenderPass();
		}

		/* THE GLASSES: they show the picture behind them, water included — hence a second copy when there is one. The colour alone: a
		 * reader of the copied depth (the water column, the underwater view) wants the one from before the water. */
		if ( drawsGlasses )
		{
			if ( drawsWater && canGrab )
			{
				const GPUProfiler::ScopedZone profilingZone{profiler, *commandBuffer, "GrabPassOverWater"};

				m_grabPass->recordBlit(*commandBuffer, *m_sceneTarget->colorImage());
			}

			const GPUProfiler::ScopedZone profilingZone{profiler, *commandBuffer, "TranslucentGBPass"};

			this->resumeScenePass(*commandBuffer, sceneClearValues);

			scenePtr->renderTranslucentGB(m_sceneTarget, *commandBuffer, skippedTranslucentLights);

			commandBuffer->endRenderPass();
		}

		/* The selection outline's source: the highlighted entity's depth alone, through the main camera ("custom
		 * depth"). Outside any render pass; composited in the final pass below, after the tone mapping. */
		bool selectionOutlined = false;

		if ( scenePtr != nullptr && sceneHasContent )
		{
			if ( const auto mainTarget = this->mainRenderTarget(); mainTarget != nullptr )
			{
				const auto & sceneExtent = m_sceneTarget->extent();
				const GPUProfiler::ScopedZone profilingZone{profiler, *commandBuffer, "SelectionDepth"};

				selectionOutlined = m_selectionOutline.recordDepth(*commandBuffer, *scenePtr, sceneExtent.width, sceneExtent.height, mainTarget->viewMatrices());
			}
		}

		/* Post-processor: blit the complete scene (with TranslucentGB) into PP's grab pass.
		 * The internal target's color is in COLOR_ATTACHMENT_OPTIMAL. */
		m_postProcessor.recordBlit(*commandBuffer);

		/* Process scene effects (multi-pass). The active camera provides the photographic
		 * context (physical camera model: optics, exposure) to the effect chain. On a cut frame
		 * this is the CLOSING half: every slot the pre-translucency half did not run. */
		if ( scenePtr != nullptr && scenePtr->hasPostProcessStack() )
		{
			m_device->setCheckpoint(commandBuffer->handle(), "frame:post-process");

			const GPUProfiler::ScopedZone profilingZone{profiler, *commandBuffer, "PostFXChain"};

			m_postProcessor.executeIndirectPostProcessEffects(*commandBuffer, *scenePtr->postProcessStack(), this->frameView(*scenePtr), &scenePtr->lightSet(), scenePtr->activeCamera().get(), sceneSkyLuminance(scenePtr), sceneAtmosphericMedium(scenePtr), sceneMediumVolumeSet(scenePtr), sceneDeclaredSea(scenePtr), cutFrame ? ChainPhase::PostTranslucency : ChainPhase::Whole);
		}

		/* The display and lens effects: the scene stack's display effects (AA, sharpening) followed by the camera lens
		 * effects. Every pass of them but the last is recorded here, outside the final render pass.
		 * Same snapshot-retention contract as the direct swap-chain path: the slot keeps the list alive for the
		 * in-flight frame. */
		const auto camera = scenePtr != nullptr ? scenePtr->activeCamera() : nullptr;
		auto & lensEffectsSnapshot = *std::next(m_lensEffectsSnapshots.begin(), static_cast< std::ptrdiff_t >(this->currentFrameIndex()));
		lensEffectsSnapshot = composeFinalPassEffects(scenePtr != nullptr ? scenePtr->postProcessStack() : nullptr, camera.get());

		const auto finalView = scenePtr != nullptr && m_finalPassRequirements.depth ? std::optional{this->frameView(*scenePtr)} : std::nullopt;

		m_postProcessor.prepareDirectPostProcessEffects(*commandBuffer, lensEffectsSnapshot != nullptr ? *lensEffectsSnapshot : EmptyLensEffects, finalView.has_value() ? &*finalView : nullptr);

		/* RP-final (swap-chain offscreen-composite, UNDEFINED + CLEAR): Draw the PP fullscreen
		 * quad + overlay, then transition the swap-chain color to PRESENT_SRC_KHR.
		 * This single pass performs the UNDEFINED -> attachment layout transitions itself,
		 * replacing the former empty layout-establishing pass (a full-screen clear with no
		 * draw call) followed by a LOAD pass. Pipelines are shared with the post-process
		 * pass (compatible render passes). */
		if ( profiler != nullptr )
		{
			profiler->beginScope(*commandBuffer, "FinalComposite");
		}

		m_device->setCheckpoint(commandBuffer->handle(), "frame:composite");

		commandBuffer->beginRenderPass(*m_swapChain->offscreenCompositeFramebuffer(), m_swapChain->renderArea(), m_swapChainClearColors, VK_SUBPASS_CONTENTS_INLINE);

		if ( !m_postProcessor.executeDirectPostProcessEffects(*commandBuffer) )
		{
			/* TODO: What we need to really do here, when it occurs? */
			/* NOTE: Traced once per failing episode: this pass is asked at every frame. */
			if ( !std::exchange(m_directPostProcessFailureTraced, true) )
			{
				Tracer::warning(ClassId, "Post-processor unable to execute the direct effects!");
			}
		}
		else
		{
			m_directPostProcessFailureTraced = false;
		}

		/* The selection outline, over the tone-mapped image: display colours, neither exposed nor blurred by the TAA. */
		if ( selectionOutlined )
		{
			if ( const auto mainTarget = this->mainRenderTarget(); mainTarget != nullptr )
			{
				const auto & compositeExtent = m_swapChain->extent();
				const GPUProfiler::ScopedZone profilingZone{profiler, *commandBuffer, "SelectionOutline"};

				m_selectionOutline.recordComposite(*commandBuffer, *m_swapChain->offscreenCompositeFramebuffer(), compositeExtent.width, compositeExtent.height, m_postProcessor.grabPass(), this->frameView(*scenePtr), this->swapChainEncodesSRGB());
			}
		}

		/* The paths in debug mode: always on top of everything the scene drew, the outline included. */
		if ( scenePtr != nullptr && !scenePtr->instanceTransforms().debugPaths().empty() )
		{
			if ( const auto mainTarget = this->mainRenderTarget(); mainTarget != nullptr )
			{
				const auto & compositeExtent = m_swapChain->extent();
				const GPUProfiler::ScopedZone profilingZone{profiler, *commandBuffer, "PathDebugOverlay"};

				m_pathDebugOverlay.record(*commandBuffer, *m_swapChain->offscreenCompositeFramebuffer(), compositeExtent.width, compositeExtent.height, scenePtr->instanceTransforms(), mainTarget->viewMatrices(), scenePtr->frameReadStateIndex(), this->swapChainEncodesSRGB());
			}
		}

		/* Render the scene debug helpers (compass) over the post-processed scene.
		 * ⚠️ This MUST stay after executeDirectPostProcessEffects(): recorded before it, the
		 * compass would be multiplied by the camera exposure like scene content and go black. */
		if ( scenePtr != nullptr )
		{
			scenePtr->renderDebugOverlay(*commandBuffer);
		}

		/* Render the editor gizmos over the post-processed scene. */
		if ( editorManager != nullptr && scenePtr != nullptr )
		{
			editorManager->render(*commandBuffer, scenePtr->frameReadStateIndex());
		}

		m_device->setCheckpoint(commandBuffer->handle(), "frame:overlay");

		/* Render the overlay system over the post-processed scene. */
		overlayManager.render(m_swapChain, *commandBuffer);

		commandBuffer->endRenderPass();

		if ( profiler != nullptr )
		{
			profiler->endScope(*commandBuffer);
		}
	}

	void
	Renderer::renderSkyAtmosphere (RendererFrameScope & currentFrameScope, Scenes::Scene & scene, const Queue * queue) noexcept
	{
		const auto frameIndex = currentFrameScope.frameIndex();

		if ( frameIndex >= m_skyAtmospheresInFlight.size() || frameIndex >= m_skyCommandBuffers.size() )
		{
			return;
		}

		/* The slot names the atmosphere THIS frame submitted (the chain's aerial perspective samples its volume only
		 * then). Its previous use is over: this frame's fence was waited. */
		auto & atmosphereInFlight = *std::next(m_skyAtmospheresInFlight.begin(), static_cast< std::ptrdiff_t >(frameIndex));
		/* m_skyStarFieldsInFlight has the size of m_skyAtmospheresInFlight. */
		auto & starFieldInFlight = *std::next(m_skyStarFieldsInFlight.begin(), static_cast< std::ptrdiff_t >(frameIndex));

		atmosphereInFlight = nullptr;
		starFieldInFlight = {};
		m_frameSkyImmediateCycle = false;

		/* Read BEFORE the background: an immediate set is adopted below only if no other environment came in between. */
		const auto environmentBefore = scene.bindlessTextureSet().environmentCubemap();

		const auto background = scene.background();

		const auto * dynamicSky = (background != nullptr ? std::as_const(*background).as< Renderable::DynamicSkyResource >() : nullptr);

		if ( dynamicSky == nullptr )
		{
			return;
		}

		const auto atmosphere = dynamicSky->atmosphere();

		if ( atmosphere == nullptr || !atmosphere->isCreated() )
		{
			return;
		}

		const auto readStateIndex = scene.frameReadStateIndex();

		/* The star of the scene's clock, else a default afternoon sun (SkyFrameInputs). The table is per lux of the
		 * star's illuminance above the atmosphere: its colour rides along. */
		SkyFrameInputs inputs{};
		SkyStarField starField{};

		if ( const auto skyState = scene.skyStateForRendering(readStateIndex); skyState.valid )
		{
			/* The sky's catalogue, placed by the clock (its equatorial frame): without a clock the stars have no place. */
			if ( auto catalogue = dynamicSky->starCatalogue(); catalogue != nullptr && catalogue->isLoaded() && !catalogue->stars().empty() )
			{
				starField = {.catalogue = std::move(catalogue), .equatorialFrame = skyState.equatorialFrame};

				/* The planets of a calendar clock, points of the same pass. */
				static_assert(SkyStarField::MaxPlanets == Scenes::SkyState::MaxPlanets, "The star field draws every planet the clock publishes.");

				starField.planetCount = std::min(skyState.planetCount, SkyStarField::MaxPlanets);

				std::ranges::transform(std::span{skyState.planets}.first(starField.planetCount), starField.planets.begin(), [] (const Scenes::SkyBody & planet) {
					return SkyStarField::Point{
						.direction = planet.direction,
						.illuminance = planet.color * planet.illuminance,
						.angularRadius = 0.5F * planet.angularDiameter * (std::numbers::pi_v< float > / 180.0F)
					};
				});
			}

			inputs.sunDirection = skyState.sun.direction;
			inputs.sunIlluminance = skyState.sun.color * skyState.sun.illuminance;
			inputs.sunAngularDiameter = skyState.sun.angularDiameter;

			/* The clock's moons, drawn by the sky material with the lunar reflectance their light is integrated from. */
			static_assert(SkyFrameInputs::MaxMoons == Scenes::SkyState::MaxMoons, "The sky draws every moon the clock publishes.");

			inputs.moonCount = std::min(skyState.moonCount, SkyFrameInputs::MaxMoons);

			/* The clock's planets, their discs drawn by the sky material past ~2 px (graphics doc 42 § "The planets"). */
			static_assert(SkyFrameInputs::MaxPlanets == Scenes::SkyState::MaxPlanets, "The sky draws every planet the clock publishes.");

			inputs.planetCount = std::min(skyState.planetCount, SkyFrameInputs::MaxPlanets);

			std::ranges::transform(std::span{skyState.planets}.first(inputs.planetCount), inputs.planets.begin(), [] (const Scenes::SkyBody & planet) {
				return SkyPlanetInputs{
					.direction = planet.direction,
					.pole = planet.pole,
					.primeMeridian = planet.primeMeridian,
					.color = planet.color,
					.lightDirection = planet.lightDirection,
					.illuminance = planet.illuminance,
					.angularDiameter = planet.angularDiameter,
					/* The illuminated fraction is (1 + cos α) / 2. */
					.phaseAngle = std::acos(std::clamp((2.0F * planet.illuminatedFraction) - 1.0F, -1.0F, 1.0F)),
					.lommelSeeliger = planet.scattering == Scenes::SkyScattering::LommelSeeliger
				};
			});

			std::ranges::transform(std::span{skyState.moons}.first(inputs.moonCount), inputs.moons.begin(), [] (const Scenes::SkyBody & moon) {
				return SkyMoonInputs{
					.direction = moon.direction,
					.pole = moon.pole,
					.color = moon.color,
					.angularDiameter = moon.angularDiameter,
					.fullIlluminance = moon.fullIlluminance,
					.earthshine = moon.earthshine
				};
			});
		}

		/* The world's Y = 0 is the planet's ground. The aerial perspective follows the frame's frustum: the inverse of
		 * projection × view ROTATION, the camera-relative reconstruction the effects use (GIDenoiser, the clouds). */
		if ( const auto mainTarget = this->mainRenderTarget(); mainTarget != nullptr )
		{
			const auto & viewMatrices = mainTarget->viewMatrices();

			inputs.cameraAltitude = viewMatrices.position(readStateIndex)[Y];

			const auto invRelativeViewProj = (viewMatrices.projectionMatrix(readStateIndex) * viewMatrices.viewMatrix(readStateIndex, true, 0)).inverse();

			std::copy_n(invRelativeViewProj.data(), inputs.invRelativeViewProj.size(), inputs.invRelativeViewProj.begin());
		}

		/* The frame index is < the array's size (checked above). */
		auto & commandBuffer = *std::next(m_skyCommandBuffers.begin(), static_cast< std::ptrdiff_t >(frameIndex));

		if ( commandBuffer == nullptr )
		{
			commandBuffer = std::make_shared< CommandBuffer >(currentFrameScope.commandPool(), true);
			commandBuffer->setIdentifier(ClassId, "SkyAtmosphere", "CommandBuffer");

			if ( !commandBuffer->isCreated() )
			{
				TraceError{ClassId} << "Unable to create the sky atmosphere command buffer of frame #" << frameIndex << " !";

				commandBuffer = nullptr;

				return;
			}
		}

		if ( !commandBuffer->begin() )
		{
			TraceError{ClassId} << "Unable to begin the sky atmosphere command buffer !";

			return;
		}

		m_device->setCheckpoint(commandBuffer->handle(), "sky-atmosphere");

		{
			GPUProfiler * profiler = m_GPUProfiler != nullptr && m_GPUProfiler->profilesSideSubmissions() ? m_GPUProfiler.get() : nullptr;
			const GPUProfiler::ScopedZone profilingZone{profiler, *commandBuffer, "SkyAtmosphere", "SkyView"};

			atmosphere->recordFrame(*commandBuffer, inputs);
		}

		/* The sky's artistic grading: what the drawn sky shows, the environment and the haze show too. */
		SkyEnvironment::Grading grading{};

		if ( const auto material = dynamicSky->skyMaterial(); material != nullptr )
		{
			const auto tint = material->tint();

			grading.tint = {tint.red(), tint.green(), tint.blue()};
			grading.intensity = material->intensity();
			grading.saturation = material->saturation();
		}

		/* The aerial perspective volume, for the chain's AerialPerspective effect. */
		{
			GPUProfiler * profiler = m_GPUProfiler != nullptr && m_GPUProfiler->profilesSideSubmissions() ? m_GPUProfiler.get() : nullptr;
			const GPUProfiler::ScopedZone profilingZone{profiler, *commandBuffer, "SkyAtmosphere", "AerialPerspective"};

			static_cast< void >(atmosphere->recordAerialPerspective(*commandBuffer, inputs, grading));
		}

		/* The sky's environment for the IBL, one stage per frame, after the sky-view it captures. */
		{
			GPUProfiler * profiler = m_GPUProfiler != nullptr && m_GPUProfiler->profilesSideSubmissions() ? m_GPUProfiler.get() : nullptr;
			const GPUProfiler::ScopedZone profilingZone{profiler, *commandBuffer, "SkyAtmosphere", "Environment"};

			atmosphere->recordEnvironment(*this, *commandBuffer, inputs, grading);
		}

		if ( !commandBuffer->end() )
		{
			TraceError{ClassId} << "Unable to finish the sky atmosphere command buffer !";

			atmosphere->environment().onSubmitted(false);

			return;
		}

		/* NOTE: Every batch that may read uploaded data waits for the uploads on the GPU (Vulkan::Device::uploadFrontier()):
		 * they run on other queues, or before this batch on this one, and nothing else orders them before this read. Taken
		 * after recording, so a resource found ready while recording is covered. */
		const auto uploads = m_device->uploadFrontier();

		if ( !queue->submit(*commandBuffer, SynchInfo{}.waitsFor({uploads.data(), uploads.size()})) )
		{
			TraceError{ClassId} << "Unable to submit the sky atmosphere command buffer !";

			atmosphere->environment().onSubmitted(false);

			return;
		}

		atmosphere->environment().onSubmitted(true);

		/* A large change of the sky (a time-of-day jump) recorded its whole IBL cycle in this frame: a temporal
		 * discontinuity, the frame its direct light jumps (latchTemporalDiscontinuity()). */
		m_frameSkyImmediateCycle = atmosphere->environment().recordedImmediateCycle();

		adoptImmediateSkyEnvironment(scene, atmosphere->environment(), environmentBefore);

		atmosphereInFlight = atmosphere;
		starFieldInFlight = std::move(starField);
	}

	const SkyAtmosphere *
	Renderer::frameSkyAtmosphere () const noexcept
	{
		if ( m_currentFrameIndex >= m_skyAtmospheresInFlight.size() )
		{
			return nullptr;
		}

		return std::next(m_skyAtmospheresInFlight.begin(), static_cast< std::ptrdiff_t >(m_currentFrameIndex))->get();
	}

	const SkyStarField *
	Renderer::frameStarField () const noexcept
	{
		if ( m_currentFrameIndex >= m_skyStarFieldsInFlight.size() )
		{
			return nullptr;
		}

		const auto & starField = *std::next(m_skyStarFieldsInFlight.begin(), static_cast< std::ptrdiff_t >(m_currentFrameIndex));

		return starField.catalogue != nullptr ? &starField : nullptr;
	}

	void
	Renderer::renderShadowMaps (RendererFrameScope & currentFrameScope, Scenes::Scene & scene, const Queue * queue) const noexcept
	{
		scene.forEachRenderToShadowMap([&] (const std::shared_ptr< RenderTarget::Abstract > & shadowMap) {
			if ( !shadowMap->isReadyForRendering() )
			{
				TraceDebug{ClassId} << "The shadow map " << shadowMap->id() << " is not yet ready for rendering!";

				return;
			}

			/* A switched-off light suspends its map: nothing samples it. Every map used
			 * to render every frame whatever its light did — four switched-off point lights of basic-scenery still
			 * cost about 3 ms of cubemap each (2026-10-05). */
			if ( shadowMap->isRenderingSuspended() )
			{
				return;
			}

			/* The update policy of the render target: a map rendered ONCE (a static light's, on request) renders only
			 * while out of date. A continuous map is automatic (the ShadowMap constructors). */
			if ( !shadowMap->takeRenderRequest() )
			{
				return;
			}

			const auto commandBuffer = currentFrameScope.getCommandBuffer(shadowMap.get());

			if ( !commandBuffer->begin() )
			{
				TraceError{ClassId} << "Unable to begin with render target '" << shadowMap->id() << "' command buffer!";

				shadowMap->setRenderOutOfDate();

				return;
			}

			m_device->setCheckpoint(commandBuffer->handle(), "shadow-map");

			{
				/* One scope per map, outside ScenePass: it is its own submission. */
				GPUProfiler * profiler = m_GPUProfiler != nullptr && m_GPUProfiler->profilesSideSubmissions() ? m_GPUProfiler.get() : nullptr;
				const GPUProfiler::ScopedZone profilingZone{profiler, *commandBuffer, "ShadowMap", shadowMap->id().c_str()};

				/* One pass per layer: a cascaded map renders each cascade in its own single-view pass, with the
				 * casters that reach THAT cascade only (a multiview pass rasterised every caster into every
				 * cascade). Every other target takes exactly one pass. */
				for ( uint32_t layerPass = 0; layerPass < shadowMap->layerPassCount(); ++layerPass )
				{
					const auto * framebuffer = shadowMap->layerFramebuffer(layerPass);

					if ( framebuffer == nullptr )
					{
						TraceError{ClassId} << "The shadow map '" << shadowMap->id() << "' has no framebuffer for its pass #" << layerPass << " !";

						continue;
					}

					/* One nested line per cascade ("ShadowMap/<id>" then "Cascade/<n>"), so the cost of a cascaded map
					 * can be read cascade by cascade. A single-pass target gets no nested line. */
					const auto layerLabel = std::to_string(layerPass);
					const GPUProfiler::ScopedZone layerZone{shadowMap->layerPassCount() > 1 ? profiler : nullptr, *commandBuffer, "Cascade", layerLabel.c_str()};

					commandBuffer->beginRenderPass(*framebuffer, shadowMap->renderArea(), m_shadowMapClearValues, VK_SUBPASS_CONTENTS_INLINE);

					scene.castShadows(shadowMap, *commandBuffer, layerPass);

					commandBuffer->endRenderPass();
				}
			}

			if ( !commandBuffer->end() )
			{
				TraceError{ClassId} << "Unable to finish the command buffer for render target '" << shadowMap->id() << '!';

				shadowMap->setRenderOutOfDate();

				return;
			}

			VkSemaphore semaphoreHandle = shadowMap->semaphore()->handle();

			/* NOTE: The shadow pass draws uploaded geometry: it waits for the uploads (Vulkan::Device::uploadFrontier()). */
			const auto uploads = m_device->uploadFrontier();

			const auto submitted = queue->submit(
				*commandBuffer,
				SynchInfo{}
					.waitsFor({uploads.data(), uploads.size()})
					.signals({&semaphoreHandle, 1})
			);

			if ( !submitted )
			{
				TraceError{ClassId} << "Unable to submit command buffer for render target '" << shadowMap->id() << "' !";

				shadowMap->setRenderOutOfDate();

				return;
			}

			currentFrameScope.declareSemaphore(shadowMap->semaphore(), true);

			/* NOTE: Shadow maps were the only targets never marking themselves, so
			 * hasBeenRendered() answered "never" for a map that renders every single frame — a
			 * false negative that sent a CSM investigation chasing a phantom empty map. */
			shadowMap->markRendered();
		});
	}

	void
	Renderer::renderRenderToTextures (RendererFrameScope & currentFrameScope, Scenes::Scene & scene, const Queue * queue) const noexcept
	{
		bool primaryConsumed = false;

		/* Reflection cost ladder: while an ENABLED scene-reflection provider (SSR, RTR) is in
		 * the scene stack, the continuous environment probes are suspended — the traced
		 * reflection does their job better, re-rendering them would pay the same lobe twice.
		 * NOTE: benign read race on the effects' enabled flags (logic-thread toggles), same
		 * class as the executor's own isEnabled() skip. */
		const auto * postProcessStack = scene.postProcessStack();
		const bool suspendReflectionProbes = postProcessStack != nullptr && postProcessStack->hasEnabledReflectionProvider();

		scene.forEachRenderToTexture([&] (const std::shared_ptr< RenderTarget::Abstract > & renderToTexture)
		{
			/* A suspended target has nothing to render and says so itself (an imposter bake whose queue is empty):
			 * skipped silently, the way a switched-off light's shadow map is. It is not "not yet ready". */
			if ( renderToTexture->isRenderingSuspended() )
			{
				return;
			}

			if ( !renderToTexture->isReadyForRendering() )
			{
				TraceDebug{ClassId} << "The render-to-texture " << renderToTexture->id() << " is not yet ready for rendering!";

				return;
			}

			/* A suspendable probe gets ONE guaranteed render before suspension: the materials
			 * sampling it then hold a stale-but-real bake instead of an undefined (black) image. */
			if ( suspendReflectionProbes && renderToTexture->isSuspendableByPostProcessReflections() && renderToTexture->hasBeenRendered() )
			{
				return;
			}

			/* Honors the update policy: with automatic rendering OFF, the target renders only
			 * while flagged out-of-date ("once" probes, on-demand re-bakes via
			 * setRenderOutOfDate()). Tested last: a target suspended above keeps its request. */
			if ( !renderToTexture->takeRenderRequest() )
			{
				return;
			}

			const auto commandBuffer = currentFrameScope.getCommandBuffer(renderToTexture.get());

			if ( !commandBuffer->begin() )
			{
				TraceError{ClassId} << "Unable to begin with render target '" << renderToTexture->id() << "' command buffer!";

				renderToTexture->setRenderOutOfDate();

				return;
			}

			m_device->setCheckpoint(commandBuffer->handle(), "render-to-texture");

			/* A bake needs alpha 0 behind its subject; the renderer's own clear colour is opaque, and a
			 * card composited over it shows a rectangle of background. Every other target keeps it. */
			auto clearValues = m_swapChainClearColors;

			if ( renderToTexture->hasClearColorOverride() )
			{
				clearValues[0].color = renderToTexture->clearColorOverride();
			}

			/* A G-buffer target (an imposter bake: colour, normals, material properties, albedo) takes one clear
			 * per colour attachment, the depth last. Every colour clears to the target's colour: a bake reads its
			 * coverage from the albedo's alpha, so its zero clear IS the "nothing here". */
			const auto renderPass = renderToTexture->framebuffer() != nullptr ? renderToTexture->framebuffer()->renderPass() : nullptr;
			const bool isGBufferTarget = renderPass != nullptr && renderPass->colorAttachmentCount() == 4;
			const std::array< VkClearValue, 5 > gBufferClearValues{clearValues[0], clearValues[0], clearValues[0], clearValues[0], clearValues[1]};

			{
				/* One scope per target, the post-render compute included: it is its own submission. */
				GPUProfiler * profiler = m_GPUProfiler != nullptr && m_GPUProfiler->profilesSideSubmissions() ? m_GPUProfiler.get() : nullptr;
				const GPUProfiler::ScopedZone profilingZone{profiler, *commandBuffer, "RenderToTexture", renderToTexture->id().c_str()};

				if ( isGBufferTarget )
				{
					commandBuffer->beginRenderPass(*renderToTexture->framebuffer(), renderToTexture->renderArea(), gBufferClearValues, VK_SUBPASS_CONTENTS_INLINE);
				}
				else
				{
					commandBuffer->beginRenderPass(*renderToTexture->framebuffer(), renderToTexture->renderArea(), clearValues, VK_SUBPASS_CONTENTS_INLINE);
				}

				const bool hasContent = scene.prepareRender(renderToTexture);

				renderToTexture->setLastRenderHasContent(hasContent);

				if ( hasContent )
				{
					m_bindlessTextureManager.syncTextureSet(m_currentFrameIndex, scene.bindlessTextureSet(), scene.lifetimeMS());

					scene.renderOpaque(renderToTexture, *commandBuffer);
					scene.renderTranslucent(renderToTexture, *commandBuffer);

					if ( scene.hasWaterThroughGrabPass() )
					{
						scene.renderWater(renderToTexture, *commandBuffer);
					}

					scene.renderTranslucentGB(renderToTexture, *commandBuffer);
				}

				commandBuffer->endRenderPass();

				/* Post-render compute owned by the target itself (e.g. the GGX convolution of a
				 * probe's prefiltered mip chain), recorded in the SAME submission. */
				renderToTexture->recordPostRenderCompute(*commandBuffer);
			}

			if ( !commandBuffer->end() )
			{
				TraceError{ClassId} << "Unable to finish the command buffer for render target '" << renderToTexture->id() << "' !";

				renderToTexture->setRenderOutOfDate();

				return;
			}

			VkSemaphore signalSemaphoreHandle = renderToTexture->semaphore()->handle();

			bool submitted = false;

			/* NOTE: A render-to-texture draws uploaded data: it waits for the uploads (Vulkan::Device::uploadFrontier()). */
			const auto uploads = m_device->uploadFrontier();

			/* Only the first render-to-texture waits on primary (shadow map) semaphores.
			 * Binary semaphores can only be waited on once per signal. */
			if ( !primaryConsumed && !currentFrameScope.primarySemaphores().empty() )
			{
				const auto & waitSemaphores = currentFrameScope.primarySemaphores();
				const StaticVector< VkPipelineStageFlags, 16 > waitStages(waitSemaphores.size(), VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

				submitted = queue->submit(
					*commandBuffer,
					SynchInfo{}
						.waits(waitSemaphores, waitStages)
						.waitsFor({uploads.data(), uploads.size()})
						.signals({&signalSemaphoreHandle, 1})
				);

				primaryConsumed = true;
			}
			else
			{
				submitted = queue->submit(
					*commandBuffer,
					SynchInfo{}
						.waitsFor({uploads.data(), uploads.size()})
						.signals({&signalSemaphoreHandle, 1})
				);
			}

			if ( !submitted )
			{
				TraceError{ClassId} << "Unable to submit command buffer for render target '" << renderToTexture->id() << "' !";

				renderToTexture->setRenderOutOfDate();

				return;
			}

			/* The guaranteed-first-render rule of the suspension is satisfied. */
			renderToTexture->markRendered();

			currentFrameScope.declareSemaphore(renderToTexture->semaphore(), false);
		});

		/* Clear primary after RTTs consumed them. */
		if ( primaryConsumed )
		{
			currentFrameScope.primarySemaphores().clear();
		}
	}

	bool
	Renderer::onNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & /*data*/) noexcept
	{
		if ( observable->is(Window::getClassUID()) )
		{
			switch ( notificationCode )
			{
				/* NOTE: These two notifications invalidate the framebuffer content. */
				case Window::OSNotifiesFramebufferResized :
				case Window::OSRequestsToRescaleContentBy :
					/* NOTE: We declare the swap-chain degraded (a headless one follows the fake window's size). */
					if ( m_swapChain != nullptr )
					{
						m_swapChain->setDegraded();
					}
					break;

				default :
					if constexpr ( ObserverDebugEnabled )
					{
						TraceDebug{ClassId} << "Event #" << notificationCode << " from the window ignored.";
					}
					break;
			}

			return true;
		}

		/* NOTE: Don't know what it is, goodbye! */
		TraceDebug{ClassId} <<
			"Received an unhandled notification (Code:" << notificationCode << ") from observable (UID:" << observable->classUID() << ")! "
			"Forgetting it ...";

		return false;
	}

	bool
	Renderer::createRenderingSystem (uint32_t imageCount) noexcept
	{
		/* NOTE: One frame scope and one present semaphore per swap-chain image: a count beyond their capacity is
		 * refused, never an overflow (the swap-chain refuses it first, SwapChain::prepareFrameData()). */
		if ( imageCount == 0 || imageCount > m_rendererFrameScope.capacity() || imageCount > m_presentSemaphores.capacity() )
		{
			TraceError{ClassId} << "A swap-chain of " << imageCount << " images cannot be rendered: the renderer handles 1 to " << std::min(m_rendererFrameScope.capacity(), m_presentSemaphores.capacity()) << " !";

			return false;
		}

		m_rendererFrameScope.resize(imageCount);

		m_deferredDestructor.setFramesInFlight(imageCount);

		for ( uint32_t imageIndex = 0; imageIndex < imageCount; imageIndex++ )
		{
			if ( !m_rendererFrameScope[imageIndex].initialize(m_device, imageIndex) )
			{
				TraceError{ClassId} << "Unable to create the render frame scope #" << imageIndex << '!';

				return false;
			}
		}

		/* One present semaphore per SWAP-CHAIN IMAGE (see m_presentSemaphores).
		 * The count happens to equal the frame-in-flight count, but the INDEX does not:
		 * these are addressed by the index vkAcquireNextImageKHR() returns. */
		m_presentSemaphores.clear();

		for ( uint32_t imageIndex = 0; imageIndex < imageCount; imageIndex++ )
		{
			auto semaphore = std::make_unique< Sync::Semaphore >(m_device);
			semaphore->setIdentifier(ClassId, "Image" + std::to_string(imageIndex) + "PresentReady", "Semaphore");

			if ( !semaphore->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to create the present semaphore for swap-chain image #" << imageIndex << '!';

				return false;
			}

			m_presentSemaphores.emplace_back(std::move(semaphore));
		}

		return true;
	}

	void
	Renderer::discardAcquiredImage (RendererFrameScope & currentFrameScope, bool signalFence) const noexcept
	{
		/* Primary semaphores (shadow maps) may not have been promoted yet when the frame
		 * failed early, so drain both lists. */
		currentFrameScope.promotePrimaryToSecondary();

		/* Deduplicated: a binary semaphore may be waited on only ONCE per batch, and the caller
		 * may already have appended the acquisition semaphore to the pending list before failing. */
		StaticVector< VkSemaphore, 17 > drainedSemaphores;
		drainedSemaphores.emplace_back(currentFrameScope.imageAvailableSemaphore()->handle());

		for ( VkSemaphore semaphore : currentFrameScope.secondarySemaphores() )
		{
			if ( std::ranges::find(drainedSemaphores, semaphore) == drainedSemaphores.cend() )
			{
				drainedSemaphores.emplace_back(semaphore);
			}
		}

		const StaticVector< VkPipelineStageFlags, 17 > waitStages(drainedSemaphores.size(), VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT);

		auto synchInfo = SynchInfo{}.waits(drainedSemaphores, waitStages);

		if ( signalFence )
		{
			synchInfo.withFence(currentFrameScope.inFlightFence()->handle());
		}

		if ( !m_graphicsQueue->submit(synchInfo) )
		{
			TraceError{ClassId} << "Unable to drain the synchronization of the abandoned frame #" << currentFrameScope.frameIndex() << '!';
		}

		currentFrameScope.secondarySemaphores().clear();

		/* The acquired image is never presented: only the swap-chain recreation gives it back. */
		if ( m_swapChain != nullptr )
		{
			m_swapChain->setDegraded();
		}
	}

	void
	Renderer::destroyRenderingSystem () noexcept
	{
		/* Before their command pools. */
		for ( auto & commandBuffer : m_skyCommandBuffers )
		{
			commandBuffer = nullptr;
		}

		for ( auto & atmosphere : m_skyAtmospheresInFlight )
		{
			atmosphere = nullptr;
		}

		for ( auto & starField : m_skyStarFieldsInFlight )
		{
			starField = {};
		}

		m_rendererFrameScope.clear();
		m_presentSemaphores.clear();
	}

	bool
	Renderer::recordAirGrid (const Scenes::Scene & scene, const CommandBuffer & commandBuffer) noexcept
	{
		const auto & access = scene.airGridAccess();

		/* Nothing told the views of this frame where to read it, or nothing would. */
		if ( access.slotPlusOne == 0 || m_sceneTarget->spriteLightImage() == nullptr || !scene.hasPostProcessStack() || !scene.hasFloatingSprites() )
		{
			return false;
		}

		const GPUProfiler::ScopedZone profilingZone{m_GPUProfiler.get(), commandBuffer, "AirGrid"};

		const auto view = this->frameView(scene);
		const auto air = scene.postProcessStack()->describeAir({
			.frameView = &view,
			.lightSet = &scene.lightSet(),
			.medium = sceneAtmosphericMedium(&scene),
			.atmosphere = this->frameSkyAtmosphere(),
			.preExposure = m_preExposure
		});

		/* ⚠️ Whatever the air is: the sprites of this frame read the grid. */
		m_airGrid.record(commandBuffer, view, air, access.reach);

		return true;
	}

	void
	Renderer::resumeScenePass (const CommandBuffer & commandBuffer, std::span< const VkClearValue > clearValues) const noexcept
	{
		commandBuffer.pipelineBarrier(
			Sync::GlobalMemoryBarrier{
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT
			},
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT
		);

		commandBuffer.beginRenderPass(*m_sceneTarget->resumeFramebuffer(), m_sceneTarget->renderArea(), clearValues, VK_SUBPASS_CONTENTS_INLINE);
	}

	void
	Renderer::markInvalidTemporalHistory (const Scenes::Scene & scene, const CommandBuffer & commandBuffer) const noexcept
	{
		const auto regions = scene.instanceTransforms().temporalHistoryInvalidations();

		if ( regions.empty() )
		{
			return;
		}

		const auto reactiveIndex = m_sceneTarget->reactiveColorAttachmentIndex();

		if ( !reactiveIndex.has_value() )
		{
			return;
		}

		const auto & extent = m_sceneTarget->renderArea().extent;
		const auto width = static_cast< float >(extent.width);
		const auto height = static_cast< float >(extent.height);

		if ( extent.width == 0 || extent.height == 0 )
		{
			return;
		}

		/* NOTE: The current, unjittered view-projection: the old shape's pixels are where it projects NOW (the history
		 * is reprojected by the velocity of what is behind it). */
		const FrameView view{m_sceneTarget->viewMatrices(), scene.frameReadStateIndex()};
		const auto viewProjection = view.unjitteredProjectionMatrix() * view.viewMatrix();

		/* NOTE: A one-pixel guard band: the TAA reads the reactive mask over its 3x3 reconstruction footprint already. */
		constexpr auto GuardPixels{2.0F};

		StaticVector< VkClearRect, Scenes::SceneInstanceTransforms::MaxTemporalHistoryInvalidations > rects;

		for ( const auto & region : regions )
		{
			float minX = std::numeric_limits< float >::max();
			float minY = std::numeric_limits< float >::max();
			float maxX = std::numeric_limits< float >::lowest();
			float maxY = std::numeric_limits< float >::lowest();
			bool behindCamera = false;

			for ( uint32_t corner = 0; corner < 8; ++corner )
			{
				const Vector< 4, float > world{
					(corner & 1U) != 0 ? region.maximum[X] + region.worldMargin : region.minimum[X] - region.worldMargin,
					(corner & 2U) != 0 ? region.maximum[Y] + region.worldMargin : region.minimum[Y] - region.worldMargin,
					(corner & 4U) != 0 ? region.maximum[Z] + region.worldMargin : region.minimum[Z] - region.worldMargin,
					1.0F
				};
				const auto clip = viewProjection * world;

				/* NOTE: A corner behind the eye has no screen position: the whole target, conservatively. */
				if ( clip[W] <= 1.0e-5F )
				{
					behindCamera = true;

					break;
				}

				const auto pixelX = (clip[X] / clip[W] * 0.5F + 0.5F) * width;
				const auto pixelY = (clip[Y] / clip[W] * 0.5F + 0.5F) * height;

				minX = std::min(minX, pixelX);
				minY = std::min(minY, pixelY);
				maxX = std::max(maxX, pixelX);
				maxY = std::max(maxY, pixelY);
			}

			if ( behindCamera )
			{
				minX = 0.0F;
				minY = 0.0F;
				maxX = width;
				maxY = height;
			}
			else
			{
				const auto pad = region.pixelMargin + GuardPixels;

				minX = std::clamp(minX - pad, 0.0F, width);
				minY = std::clamp(minY - pad, 0.0F, height);
				maxX = std::clamp(maxX + pad, 0.0F, width);
				maxY = std::clamp(maxY + pad, 0.0F, height);
			}

			/* NOTE: Written as a negation so a non-finite corner (NaN survives the clamp) is skipped, never converted. */
			if ( !(maxX - minX >= 1.0F) || !(maxY - minY >= 1.0F) )
			{
				continue;
			}

			const auto x0 = static_cast< int32_t >(std::floor(minX));
			const auto y0 = static_cast< int32_t >(std::floor(minY));

			rects.emplace_back(VkClearRect{
				.rect = {
					.offset = {x0, y0},
					.extent = {
						static_cast< uint32_t >(std::ceil(maxX)) - static_cast< uint32_t >(x0),
						static_cast< uint32_t >(std::ceil(maxY)) - static_cast< uint32_t >(y0)
					}
				},
				.baseArrayLayer = 0,
				.layerCount = 1
			});
		}

		if ( rects.empty() )
		{
			return;
		}

		/* NOTE: 1 = ignore the history (the reactive mask's convention). */
		const VkClearAttachment reactive{
			.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
			.colorAttachment = reactiveIndex.value(),
			.clearValue = {.color = {.float32 = {1.0F, 0.0F, 0.0F, 0.0F}}}
		};

		vkCmdClearAttachments(commandBuffer.handle(), 1, &reactive, static_cast< uint32_t >(rects.size()), rects.data());
	}

	void
	Renderer::retryDegradedSwapChain () noexcept
	{
		/* NOTE: Given up means given up: Core stops the engine, and while the application uses its last chance
		 * (Core::onGraphicsFailure()) the frames go on; without this, every one of them retried and traced a Fatal
		 * "after 31, 32… consecutive attempts" (measured on Linux and macOS, 2026-11-11). */
		if ( m_swapChainGivenUp )
		{
			return;
		}

		const auto now = std::chrono::steady_clock::now();

		if ( m_swapChainRecreationFailures > 0 && now - m_lastSwapChainRecreationFailure < SwapChainRecreationRetryInterval )
		{
			return;
		}

		bool recreated = false;

		if ( FaultInjection::swapChainOutOfVideoMemoryInjected() )
		{
			/* NOTE: Test builds only (EMERAUDE_FAULT_INJECTION): the recreation fails as a full video memory makes it fail. */
			m_device->noteAllocationResult(VK_ERROR_OUT_OF_DEVICE_MEMORY);
		}
		else
		{
			recreated = this->recreateRenderingSubSystem(false);
		}

		if ( recreated )
		{
			/* NOTE: A recreation skipped for a 0-px window keeps the swap-chain degraded: neither a failure nor a success. */
			if ( m_swapChain->status() == SwapChainStatus::Ready )
			{
				if ( m_swapChainRecreationFailures > 0 )
				{
					TraceInfo{ClassId} << "The swap-chain was recreated after " << m_swapChainRecreationFailures << " failed attempt(s).";
				}

				m_swapChainRecreationFailures = 0;
				m_swapChainFailingForVideoMemory = false;
			}

			return;
		}

		++m_swapChainRecreationFailures;
		m_lastSwapChainRecreationFailure = now;

		/* NOTE: The recreation fails on the engine's own attachments (VK_ERROR_OUT_OF_DEVICE_MEMORY), or inside
		 * vkCreateSwapchainKHR (VK_ERROR_INITIALIZATION_FAILED) once another process filled the GPU: the refused
		 * allocations that came just before name the cause. Kept for the whole episode (production, 2026-11-10). */
		if ( m_device->outOfDeviceMemoryWithin(SwapChainVideoMemoryDelay) )
		{
			m_swapChainFailingForVideoMemory = true;
		}

		if ( m_swapChainRecreationFailures >= MaxSwapChainRecreationFailures )
		{
			if ( m_swapChainFailingForVideoMemory )
			{
				TraceFatal{ClassId} << "Unable to refresh the swap-chain after " << m_swapChainRecreationFailures << " consecutive attempts: the video memory is exhausted, the renderer gives up, the engine stops.";

				m_swapChainGivenUpForVideoMemory = true;
			}
			else
			{
				TraceFatal{ClassId} << "Unable to refresh the swap-chain after " << m_swapChainRecreationFailures << " consecutive attempts: the renderer gives up, the engine stops.";
			}

			m_swapChainGivenUp = true;

			return;
		}

		/* NOTE: Rate-limited: the first failure, then every tenth. */
		if ( m_swapChainRecreationFailures == 1 || m_swapChainRecreationFailures % 10 == 0 )
		{
			TraceError{ClassId} << "Unable to refresh the swap-chain (attempt " << m_swapChainRecreationFailures << '/' << MaxSwapChainRecreationFailures << "), retrying every " << SwapChainRecreationRetryInterval.count() << " ms.";
		}

		/* NOTE: A failed recreate() leaves the status UnderConstruction, which nothing retries. */
		m_swapChain->setDegraded();
	}

	bool
	Renderer::recreateRenderingSubSystem (bool withSurface) noexcept
	{
		/* NOTE: A minimised window has a 0-px framebuffer and no swap-chain can be made: the frame is skipped, the
		 * swap-chain stays degraded and this is retried on the next frame (owner ruling 2026-10-01). The former
		 * wait for a valid size had no exit and held the scene lock: a quit while minimised hung in join(). */
		if ( const auto framebufferSize = m_window.publishedFramebufferSize(); framebufferSize[0] == 0 || framebufferSize[1] == 0 )
		{
			return true;
		}

		/* NOTE: The mark is taken BEFORE the wait: what was retired up to here is unreachable by the GPU once the device is
		 * idle, and is released right after it. A resize storm recreates at every frame and drops every frame, so tick()
		 * never ran: the retired generations piled up until the video memory ran out (Vulkan doc 12, 2026-11-19). */
		const auto retirementMark = m_deferredDestructor.retirementMark();

		/* NOTE: Wait the device to finish all his work before destroying/recreating the swap-chain. */
		this->device()->waitIdle("Renderer::recreateSystem()");

		m_deferredDestructor.releaseRetiredUpTo(retirementMark);

		/* A capture's frames must share one extent and have no hole. */
		m_frameCapture.abandon("The swap-chain was recreated during the capture.");

		/* The frame slots may come back with another count: the video copies they carried are complete now. */
		m_recorder.onDeviceIdle();

		/* NOTE: A headless swap-chain (window-less run) has no surface: its engine-owned images are recreated from the
		 * published framebuffer size alone (owner decision 2026-11-11). Every surface query below is for a window. */
		if ( !m_swapChain->isHeadless() )
		{
			auto * surface = m_window.surface();

			/* NOTE: Query the surface properties again. */
			if ( surface == nullptr || !surface->update(this->device()->physicalDevice()) )
			{
				Tracer::error(ClassId, "Unable to update the handle surface from a framebuffer resized!");

				return false;
			}

			/* NOTE: The published framebuffer size can lag the surface: on Windows a minimise makes the present report
			 * VK_ERROR_OUT_OF_DATE_KHR before GLFW publishes the 0x0 size, while the surface already reports a 0x0
			 * maximum extent (Intel UHD, 2026-10-13; the Vulkan spec allows it on Win32). No swap-chain can be made then
			 * (VUID-VkSwapchainCreateInfoKHR-imageExtent-01689): same ruling as above, the frame is skipped, the
			 * swap-chain stays degraded and this is retried on the next frame. */
			if ( const auto & capabilities = surface->capabilities(); capabilities.maxImageExtent.width == 0 || capabilities.maxImageExtent.height == 0 )
			{
				return true;
			}
		}

		/* NOTE: Recreate the swap-chain, its requests to the native surface serialized with the window's own; the lock
		 * covers the swap-chain only, not the render targets below (the main thread dispatches meanwhile). */
		{
			const auto surfaceLock = m_window.lockNativeSurface();

			if ( withSurface )
			{
				if ( !m_swapChain->fullRecreate() )
				{
					return false;
				}
			}
			else
			{
				if ( !m_swapChain->recreate() )
				{
					return false;
				}
			}
		}

		/* Recreate the internal scene render target with new dimensions. */
		if ( m_sceneTarget != nullptr )
		{
			if ( !this->recreateSceneTarget() )
			{
				TraceError{ClassId} << "Unable to recreate the scene render target on resize!";
			}
		}

		/* Recreate the post-processor with the new dimensions.
		 * Reuses cached requirements — the PostProcessStack is resized by Scene's observer. */
		if ( m_postProcessor.usable() && m_postProcessingActive )
		{
			const auto renderTarget = m_sceneTarget != nullptr ?
				std::static_pointer_cast< RenderTarget::Abstract >(m_sceneTarget) :
				std::static_pointer_cast< RenderTarget::Abstract >(m_swapChain);

			if ( !m_postProcessor.configure(
				renderTarget,
				m_postProcessor.cachedRequiresHDR(),
				m_postProcessor.cachedRequiresDepth(),
				m_postProcessor.cachedRequiresNormals(),
				m_postProcessor.cachedRequiresMaterialProperties(),
				m_postProcessor.cachedRequiresAlbedo(),
				m_postProcessor.cachedRequiresVelocity(),
				m_postProcessor.cachedRequiresSpriteLight()) )
			{
				TraceError{ClassId} << "Unable to reconfigure the post-processor on resize!";
			}
		}

		/* Recreate the grab pass texture with the new dimensions.
		 * NOTE: recreateSceneTarget() above already refreshed it when a scene target exists;
		 * this covers the no-scene-target case and keeps the extent in step either way. */
		static_cast< void >(this->refreshGrabPass());

		this->notify(WindowContentRefreshed);

		return true;
	}

	bool
	Renderer::recordFrameCapture (const Scenes::Scene * scene, const CommandBuffer & commandBuffer, uint32_t imageIndex) noexcept
	{
		const auto image = m_swapChain->colorImage(imageIndex);

		if ( image == nullptr )
		{
			return false;
		}

		/* The frame as the renderer saw it: the read state it rendered, the jitter it applied, the camera it exposed. */
		FrameCapture::FrameMetadata metadata{};
		metadata.rendererFrame = m_renderedFrameSerial;

		const auto & jitter = m_swapChain->viewMatrices().projectionJitter();

		metadata.jitterNDC = {jitter[X], jitter[Y]};

		if ( scene != nullptr )
		{
			/* The view of the frame: without a scene nothing was viewed, and the metadata keeps its defaults. */
			const auto frameView = this->frameView(*scene);
			const auto & position = frameView.position();
			const auto & view = frameView.viewMatrix();

			metadata.cameraPosition = {position[X], position[Y], position[Z]};

			for ( size_t index = 0; index < 16; ++index )
			{
				metadata.viewMatrix[index] = view[index];
			}

			if ( const auto camera = scene->activeCamera(); camera != nullptr )
			{
				metadata.aperture = camera->aperture();
				metadata.shutterSpeed = camera->shutterSpeed();
				metadata.sensitivity = camera->sensitivity();
				metadata.exposureCompensation = camera->exposureCompensation();
				metadata.autoExposure = camera->isAutoExposureEnabled();
				metadata.hasCamera = true;

				if ( const auto * stack = scene->postProcessStack(); stack != nullptr && m_postProcessingActive )
				{
					if ( const auto toneMapping = stack->cameraToneMapping(); toneMapping != nullptr && toneMapping->isEnabled() && toneMapping->isCreated() )
					{
						metadata.displayExposure = toneMapping->displayExposure(camera.get());
					}
				}
			}
		}

		metadata.preExposure = m_preExposure;
		/* Latched earlier in this frame (latchTemporalDiscontinuity()). */
		metadata.temporalDiscontinuity = m_postProcessor.frameTemporalDiscontinuity();
		metadata.viewDiscontinuity = !this->mainRenderTarget()->viewMatrices().frameHistoryContinues();

		return m_frameCapture.recordCopy(commandBuffer, *image, m_swapChain->finalColorLayout(), m_currentFrameIndex, metadata);
	}

	bool
	Renderer::isPreviousFrameScene (const std::shared_ptr< Scenes::Scene > & scene) const noexcept
	{
		/* The same control block: a weak pointer keeps it, so a new scene at a reused address never compares equal. */
		return !m_temporalDiscontinuityScene.expired() && !m_temporalDiscontinuityScene.owner_before(scene) && !scene.owner_before(m_temporalDiscontinuityScene);
	}

	void
	Renderer::latchTemporalDiscontinuity (const std::shared_ptr< Scenes::Scene > & scene) noexcept
	{
		/* The sky's answer is this frame's only: consumed here. */
		bool raised = std::exchange(m_frameSkyImmediateCycle, false);

		if ( scene == nullptr )
		{
			m_temporalDiscontinuityScene.reset();
			m_temporalDiscontinuityFramesLeft = 0;
			m_postProcessor.setFrameTemporalDiscontinuity(false);

			return;
		}

		const auto readStateIndex = scene->frameReadStateIndex();
		const auto epoch = readStateIndex < RenderStateSlotCount ? scene->temporalDiscontinuityEpoch(readStateIndex) : m_temporalDiscontinuityEpoch;

		if ( !this->isPreviousFrameScene(scene) || epoch != m_temporalDiscontinuityEpoch )
		{
			raised = true;
		}

		m_temporalDiscontinuityScene = scene;
		m_temporalDiscontinuityEpoch = epoch;

		if ( raised )
		{
			m_temporalDiscontinuityFramesLeft = TemporalDiscontinuityFrames;
		}

		const bool marked = m_temporalDiscontinuityFramesLeft > 0;

		if ( marked )
		{
			--m_temporalDiscontinuityFramesLeft;
		}

		m_postProcessor.setFrameTemporalDiscontinuity(marked);
	}

	void
	Renderer::latchPreExposure (const Scenes::Scene * scene) noexcept
	{
		/* Hysteresis of the automatic value: it follows the metered exposure by whole stops, and moves only once the
		 * metering drifted more than one stop away from it. */
		constexpr auto HysteresisStops{1.0F};

		float preExposure = 1.0F;

		const Effects::Camera::ToneMapping * toneMapping = nullptr;

		if ( scene != nullptr && m_postProcessingActive )
		{
			if ( const auto * stack = scene->postProcessStack(); stack != nullptr )
			{
				if ( const auto candidate = stack->cameraToneMapping(); candidate != nullptr && candidate->isEnabled() && candidate->isCreated() )
				{
					toneMapping = candidate.get();
				}
			}
		}

		if ( toneMapping == nullptr )
		{
			/* No tone mapper: the scene colour reaches the screen as it is, so it stays in nits. The hysteresis
			 * restarts from the metering when a tone mapper comes back. */
			m_quantisedPreExposure = 0.0F;
		}
		else if ( const auto forced = m_preExposureOverride.load(std::memory_order_relaxed); forced > 0.0F )
		{
			preExposure = forced;
		}
		else
		{
			const auto camera = scene->activeCamera();
			const auto displayExposure = toneMapping->displayExposure(camera.get());

			if ( std::isfinite(displayExposure) && displayExposure > 0.0F )
			{
				if ( toneMapping->meteringActive(camera.get()) )
				{
					const auto stops = std::log2(displayExposure);

					if ( m_quantisedPreExposure <= 0.0F || std::abs(stops - std::log2(m_quantisedPreExposure)) > HysteresisStops )
					{
						m_quantisedPreExposure = std::exp2(std::round(stops));
					}

					preExposure = m_quantisedPreExposure;
				}
				else
				{
					/* Manual exposure: the camera's APEX triad, exact. */
					m_quantisedPreExposure = 0.0F;

					preExposure = displayExposure;
				}
			}
		}

		m_preExposure = preExposure;

		m_postProcessor.setFramePreExposure(m_preExposure);

		/* The scene programs read it from the main view's UBO: this frame's region is already uploaded (the scene's
		 * updateVideoMemory() ran earlier in this frame), and the setter patches it.
		 * ⚠️ Only with a scene: without one, nothing uploaded a region this frame, and the current one may still
		 * belong to a frame in flight. */
		if ( const auto mainTarget = this->mainRenderTarget(); scene != nullptr && mainTarget != nullptr )
		{
			mainTarget->viewMatrices().setPreExposure(m_preExposure);
		}
	}

	void
	Renderer::latchPerceptualQualityFactor (const std::shared_ptr< Scenes::Scene > & scene) noexcept
	{
		auto & matrices = this->mainRenderTarget()->viewMatrices();

		/* The VIEW's own continuity (the view matrices' frame history, graphics doc 13-12 § 43): the previous frame is
		 * not this one's past at a camera cut (the view matrices know it: another source feeds the target) nor in
		 * another scene (known here). Before anything of the frame reads the previous matrices. */
		matrices.latchFrameHistory(scene->frameReadStateIndex(), !this->isPreviousFrameScene(scene));

		const auto now = std::chrono::steady_clock::now();
		const auto elapsed = std::chrono::duration< float >(now - m_perceptualQualityFactorTime).count();

		m_perceptualQualityFactorTime = now;

		if ( !matrices.frameHistoryContinues() || m_frameServesCapture || m_recorder.isRecording() )
		{
			m_perceptualQualityFactor.reset();
		}
		else
		{
			const auto view = this->frameView(*scene);

			m_perceptualQualityFactor.update({}, PerceptualQualityFactor::pictureMotion({
				.previousView = view.previousViewMatrix(),
				.previousProjection = view.previousProjectionMatrix(),
				.view = view.viewMatrix(),
				.projection = view.unjitteredProjectionMatrix()
			}), elapsed);
		}

		/* Forced: the captures too, or two of them could not be compared. */
		const auto forced = this->perceptualQualityFactorOverride();

		matrices.setPerceptualQualityFactor(forced >= 0.0F ? forced : m_perceptualQualityFactor.level());
	}

	FrameView
	Renderer::frameView (const Scenes::Scene & scene) const noexcept
	{
		return FrameView{m_swapChain->viewMatrices(), scene.frameReadStateIndex()};
	}

	void
	Renderer::publishFrameDiagnostics (Scenes::Scene * scene) noexcept
	{
		FrameDiagnostics diagnostics{};
		diagnostics.renderedFrame = m_renderedFrameSerial;

		/* The layout the chain's view block was built from (PostProcessor: the main target's READ-state projection):
		 * the marching effects recorded their FAST variants when it is sparse (graphics doc 13-12 § 41). */
		if ( scene != nullptr )
		{
			std::array< float, 16 > projection{};
			const auto frameView = this->frameView(*scene);
			const auto & matrix = frameView.projectionMatrix();

			std::copy_n(matrix.data(), projection.size(), projection.begin());

			diagnostics.viewProjectionSparse = ViewReconstructionGLSL::isSparseProjection(projection);
			diagnostics.viewSpeed = m_perceptualQualityFactor.speed();
			diagnostics.perceptualQualityFactor = frameView.perceptualQualityFactor();
			diagnostics.perceptualQualityFactorForced = this->perceptualQualityFactorOverride() >= 0.0F;
		}

		if ( const auto * census = m_postProcessor.overflowCensus(); census != nullptr )
		{
			diagnostics.census = census->snapshot();
		}

		PostProcessStack * stack = scene != nullptr ? scene->postProcessStack() : nullptr;

		if ( stack != nullptr )
		{
			/* ⚠️ RENDER THREAD, inside the frame scope: the tone mapper is (de)materialized by the camera sync on this
			 * thread, and its metered values are written by its execute(), on this thread too. */
			if ( const auto toneMapping = stack->cameraToneMapping(); toneMapping != nullptr && toneMapping->isEnabled() && toneMapping->isCreated() )
			{
				const auto camera = scene->activeCamera();

				diagnostics.metering.toneMapper = true;
				diagnostics.metering.autoExposure = toneMapping->meteringActive(camera.get());
				diagnostics.metering.meteredLuminance = toneMapping->meteredLuminance();
				diagnostics.metering.meteredSensitivity = toneMapping->meteredSensitivity();
				diagnostics.metering.meteredShutterSpeed = toneMapping->meteredShutterSpeed();
				diagnostics.metering.rejectedCount = toneMapping->meteredRejectedCount();
			}

			diagnostics.metering.preExposure = m_preExposure;
			diagnostics.metering.preExposureOverridden = m_preExposureOverride.load(std::memory_order_relaxed) > 0.0F;

			stack->publishFrameDiagnostics(diagnostics);
		}

		const Base::MutexLock lock{m_frameDiagnosticsAccess};

		m_frameDiagnostics = diagnostics;
	}

	FrameDiagnostics
	Renderer::frameDiagnostics () const noexcept
	{
		const Base::MutexLock lock{m_frameDiagnosticsAccess};

		return m_frameDiagnostics;
	}

	FrameCapture::Result
	Renderer::captureFrames (uint32_t frameCount, bool temporal, std::chrono::milliseconds timeout, uint32_t triggerFrame, const std::function< void () > & trigger) noexcept
	{
		if ( m_swapChain == nullptr )
		{
			return {.files = {}, .error = "There is no swap-chain to capture.", .success = false};
		}

		const auto captureDirectory = m_primaryServices.fileSystem().userDataDirectory("captures");

		if ( !IO::writable(captureDirectory) )
		{
			return {.files = {}, .error = "Unable to write in the captures directory " + Base::IO::toU8String(captureDirectory) + ".", .success = false};
		}

		const auto & extent = m_swapChain->extent();
		std::string error;

		if ( !m_frameCapture.arm(m_device, m_primaryServices.threadPool(), extent.width, extent.height, frameCount, captureDirectory, temporal, error) )
		{
			return {.files = {}, .error = std::move(error), .success = false};
		}

		return m_frameCapture.waitForCompletion(timeout, triggerFrame, trigger);
	}

	void
	Renderer::recordIrradianceProbeUpdate (const std::shared_ptr< CommandBuffer > & commandBuffer, Scenes::Scene * scene) const noexcept
	{
		auto * irradianceProbeVolume = m_rayTracing.irradianceProbeVolume();

		if ( irradianceProbeVolume == nullptr || !irradianceProbeVolume->usable() || scene == nullptr )
		{
			return;
		}

		/* NOTE: What this frame traces, or nothing to refresh the cache with. */
		const auto * rayTracing = this->frameRayTracing();
		const auto * bindlessDescriptorSet = m_bindlessTextureManager.descriptorSet();

		if ( rayTracing == nullptr || bindlessDescriptorSet == nullptr )
		{
			return;
		}

		/* The volume is centred on the camera: its position is the inverse view's translation, in
		 * the frame's view — the matrices the traced effects use. */
		const auto frameView = this->frameView(*scene);
		const auto invView = frameView.viewMatrix().inverse();
		const auto * inv = invView.data();

		/* The raster's ambient term, as the traced effects add it at their hits: the EFFECTIVE
		 * illuminance (zero when the sky drives the ambient), never LightSet::ambientLightIntensity().
		 * Both from the frame's view — the view block the raster of this frame reads —, never from the light set or
		 * the scene, which the logic thread writes while the frame is recorded. */
		const auto ambientColor = frameView.ambientChromaticity();
		const auto ambientIlluminance = frameView.ambientIlluminance();

		const IrradianceProbeVolume::FrameInputs inputs{
			.cameraPosition = {inv[12], inv[13], inv[14]},
			.ambient = ambientColor * ambientIlluminance,
			.skyLuminance = sceneSkyLuminance(scene),
			.lightCount = rayTracing->lightCount,
			.skyStarMask = sceneStarMask(scene)
		};

		const GPUProfiler::ScopedZone profilingZone{m_GPUProfiler.get(), *commandBuffer, "IrradianceProbes"};

		irradianceProbeVolume->recordUpdate(*commandBuffer, this->currentFrameIndex(), rayTracing->descriptorSet, *bindlessDescriptorSet, inputs);
	}

	namespace
	{
		/* Application-level wrapper around the driver blob. The Vulkan header only carries
		 * vendorID/deviceID/pipelineCacheUUID, and the specification's promise that incompatible
		 * data is "ignored" is gated by valid-usage rules that make corrupt, truncated or foreign
		 * bytes UNDEFINED BEHAVIOUR. Drivers do crash on such input, so nothing reaches
		 * vkCreatePipelineCache before every field below matches.
		 * Fields follow the shape the Vulkan Guide recommends and Godot ships: some drivers never
		 * bump their UUID on a breaking update, and a 32-bit and a 64-bit driver can share one. */
		struct PipelineCacheFileHeader
		{
			uint32_t magic;
			uint32_t formatVersion;
			uint64_t dataSize;
			uint64_t dataHash;
			uint32_t vendorID;
			uint32_t deviceID;
			uint32_t driverVersion;
			uint32_t pointerABI;
			std::array< uint8_t, VK_UUID_SIZE > cacheUUID;
		};

		constexpr uint32_t PipelineCacheMagic{0x454D504CU}; /* "EMPL" */
		constexpr uint32_t PipelineCacheFormatVersion{1};
		constexpr auto PipelineCacheFileName{"pipeline.cache"};
		constexpr auto PipelineCacheLoadMarkerName{"pipeline.cache.loading"};
		/* The SAVE has its marker too, and what it leaves behind: the device and driver the cache is no longer saved
		 * with (loadPipelineCache(), savePipelineCache()). */
		constexpr auto PipelineCacheSaveMarkerName{"pipeline.cache.saving"};
		constexpr auto PipelineCacheSaveRefusalName{"pipeline.cache.nosave"};
		constexpr uint32_t PipelineCacheSaveRefusalMagic{0x454D4E53U}; /* "EMNS" */

		/** @brief The device and the driver whose pipeline cache is no longer saved: the content of the refusal file. */
		struct PipelineCacheSaveRefusal
		{
			uint32_t magic;
			uint32_t formatVersion;
			uint32_t vendorID;
			uint32_t deviceID;
			uint32_t driverVersion;
			uint32_t pointerABI;
			std::array< uint8_t, VK_UUID_SIZE > cacheUUID;

			[[nodiscard]]
			bool operator== (const PipelineCacheSaveRefusal &) const noexcept = default;
		};

		/**
		 * @brief Returns the refusal which names a device and its driver.
		 * @param properties A reference to the physical device properties.
		 * @return PipelineCacheSaveRefusal
		 */
		[[nodiscard]]
		PipelineCacheSaveRefusal
		saveRefusalOf (const VkPhysicalDeviceProperties & properties) noexcept
		{
			PipelineCacheSaveRefusal refusal{};
			refusal.magic = PipelineCacheSaveRefusalMagic;
			refusal.formatVersion = PipelineCacheFormatVersion;
			refusal.vendorID = properties.vendorID;
			refusal.deviceID = properties.deviceID;
			refusal.driverVersion = properties.driverVersion;
			refusal.pointerABI = static_cast< uint32_t >(sizeof(void *));
			std::memcpy(refusal.cacheUUID.data(), static_cast< const void * >(properties.pipelineCacheUUID), VK_UUID_SIZE);

			return refusal;
		}

		/**
		 * @brief Writes the refusal file for a device and its driver.
		 * @param filepath A reference to the path of the refusal file.
		 * @param properties A reference to the physical device properties.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		writeSaveRefusal (const std::filesystem::path & filepath, const VkPhysicalDeviceProperties & properties) noexcept
		{
			const auto refusal = saveRefusalOf(properties);

			std::vector< uint8_t > content(sizeof(refusal));
			std::memcpy(content.data(), &refusal, sizeof(refusal));

			return IO::filePutContents(filepath, content);
		}

		/**
		 * @brief Tells whether the pipeline cache is no longer saved with this device and this driver.
		 * @note A refusal which names another device or driver — the driver was updated — or which cannot be read is
		 * erased: the save is tried again.
		 * @param filepath A reference to the path of the refusal file.
		 * @param properties A reference to the physical device properties.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isSaveRefused (const std::filesystem::path & filepath, const VkPhysicalDeviceProperties & properties) noexcept
		{
			if ( !IO::exists(filepath) )
			{
				return false;
			}

			PipelineCacheSaveRefusal stored{};

			if ( std::vector< uint8_t > content; IO::fileGetContents(filepath, content) && content.size() == sizeof(stored) )
			{
				std::memcpy(&stored, content.data(), sizeof(stored));

				if ( stored == saveRefusalOf(properties) )
				{
					return true;
				}
			}

			IO::eraseFile(filepath);

			return false;
		}

		/* FNV-1a, 64-bit: an integrity check against truncation and bit rot, not a security
		 * measure — a hostile blob is out of scope for a local user-writable cache. */
		[[nodiscard]]
		uint64_t
		hashBlob (const std::vector< uint8_t > & data) noexcept
		{
			uint64_t hash = 14695981039346656037ULL;

			for ( const auto byte : data )
			{
				hash ^= static_cast< uint64_t >(byte);
				hash *= 1099511628211ULL;
			}

			return hash;
		}
	}

	void
	Renderer::loadPipelineCache () noexcept
	{
		if ( !m_primaryServices.settings().getOrSetDefault< bool >(PipelineCacheEnabledKey, DefaultPipelineCacheEnabled) )
		{
			return;
		}

		const auto directory = m_primaryServices.fileSystem().cacheDirectory("pipeline-cache");

		if ( !IO::createDirectory(directory) )
		{
			TraceWarning{ClassId} << "Unable to create '" << directory << "' ! The pipeline cache will not persist.";

			static_cast< void >(m_device->createPipelineCache());

			return;
		}

		auto filepath = directory;
		filepath.append(PipelineCacheFileName);

		auto markerPath = directory;
		markerPath.append(PipelineCacheLoadMarkerName);

		auto saveMarkerPath = directory;
		saveMarkerPath.append(PipelineCacheSaveMarkerName);

		auto saveRefusalPath = directory;
		saveRefusalPath.append(PipelineCacheSaveRefusalName);

		/* Same switch as the shader caches: one command clears every shader-related cache. */
		if ( m_primaryServices.arguments().isSwitchPresent("--clear-renderer-cache") )
		{
			/* NOTE: Clearing a cache that was never written is a no-op, not a failure: erasing
			 * unconditionally made IO log an error for each absent file. The save marker and the refusal go too:
			 * the save is tried again. */
			for ( const auto & path : {filepath, markerPath, saveMarkerPath, saveRefusalPath} )
			{
				if ( IO::exists(path) )
				{
					IO::eraseFile(path);
				}
			}

			static_cast< void >(m_device->createPipelineCache());

			return;
		}

		/* ⚠️ A SAVE marker left behind means the previous run died while the driver was GIVING its cache data
		 * (vkMergePipelineCaches / vkGetPipelineCacheData, at exit). One driver does, at every exit (production,
		 * 2026-11: an access violation inside the driver, 4 reports from one machine) — the engine cannot catch that,
		 * so it stops asking: the cache is no longer saved with this device and this driver, until one of them
		 * changes. The cache stored before stays good (it is written aside, then renamed) and is still restored.
		 * NOTE: Any death of the process inside the save leaves the marker, a kill included: the price is a cache
		 * which stops growing on that machine. `--clear-renderer-cache` lifts the refusal. */
		if ( IO::exists(saveMarkerPath) )
		{
			TraceWarning{ClassId} << "The previous run crashed while saving the pipeline cache ! It is no longer saved with this driver.";

			if ( !writeSaveRefusal(saveRefusalPath, m_device->physicalDevice()->propertiesVK10()) )
			{
				TraceWarning{ClassId} << "Unable to write '" << saveRefusalPath << "' ! The save will be tried again.";
			}

			IO::eraseFile(saveMarkerPath);
		}

		/* ⚠️ A marker left behind means the PREVIOUS run died while the driver was parsing this
		 * blob. One documented corruption originated inside vkGetPipelineCacheData itself, so the
		 * content hash written at save time validated garbage — only this marker catches that. */
		if ( IO::exists(markerPath) )
		{
			TraceWarning{ClassId} << "The previous run crashed while loading the pipeline cache ! Discarding it.";

			if ( IO::exists(filepath) )
			{
				IO::eraseFile(filepath);
			}

			IO::eraseFile(markerPath);

			static_cast< void >(m_device->createPipelineCache());

			return;
		}

		/* NOTE: No cache file yet is the NOMINAL path of a fresh install, not a failure. Since the
		 * cache is enabled by default, reading the absent file unconditionally made every first
		 * launch print an IO error. Check first, and start with an empty cache silently. */
		if ( !IO::exists(filepath) )
		{
			static_cast< void >(m_device->createPipelineCache());

			return;
		}

		std::vector< uint8_t > fileContent;

		if ( !IO::fileGetContents(filepath, fileContent) || fileContent.size() <= sizeof(PipelineCacheFileHeader) )
		{
			static_cast< void >(m_device->createPipelineCache());

			return;
		}

		PipelineCacheFileHeader header{};
		std::memcpy(&header, fileContent.data(), sizeof(header));

		/* NOTE: Shared, not moved into the job: a refused thread start destroys the job, and the synchronous
		 * fallback below still needs the blob. */
		const auto blob = std::make_shared< const std::vector< uint8_t > >(fileContent.cbegin() + static_cast< std::ptrdiff_t >(sizeof(header)), fileContent.cend());

		fileContent = {};

		const auto & properties = m_device->physicalDevice()->propertiesVK10();

		const auto rejected =
			header.magic != PipelineCacheMagic ||
			header.formatVersion != PipelineCacheFormatVersion ||
			header.dataSize != blob->size() ||
			header.vendorID != properties.vendorID ||
			header.deviceID != properties.deviceID ||
			header.driverVersion != properties.driverVersion ||
			header.pointerABI != static_cast< uint32_t >(sizeof(void *)) ||
			std::memcmp(header.cacheUUID.data(), static_cast< const void * >(properties.pipelineCacheUUID), VK_UUID_SIZE) != 0 ||
			header.dataHash != hashBlob(*blob);

		/* NOTE: The live cache first, empty (no compile): every pipeline has a cache from the first frame on,
		 * whether the stored one is rejected, restored later, or never restored. */
		static_cast< void >(m_device->createPipelineCache());

		if ( rejected )
		{
			TraceInfo{ClassId} << "The stored pipeline cache does not match this device or driver, starting empty.";

			return;
		}

		/* NOTE: The restore runs on a worker (owner decision 2026-10-12, engine docs/todo/
		 * logic-stalls-on-runtime-pipeline-compile.md): the driver may compile the whole blob inside
		 * vkCreatePipelineCache (MoltenVK on a cold Metal cache: 114 s for 40.7 MB, the main thread frozen
		 * before). The job captures values only (no `this`); this renderer owns its thread and joins it in
		 * onTerminate() and its destructor. The load marker spans the worker's call (owner: a crash of the
		 * process during it, related or not, discards the cache on the next launch). */
		IO::filePutContents(markerPath, std::string{"1"});

		auto restore = [device = m_device, blob, markerPath] () noexcept {
			const auto start = std::chrono::steady_clock::now();
			const auto restored = device->restorePipelineCache(*blob);
			const auto elapsed = std::chrono::duration_cast< std::chrono::milliseconds >(std::chrono::steady_clock::now() - start);

			/* NOTE: The driver returned (a refusal is no crash): the marker goes either way. */
			IO::eraseFile(markerPath);

			if ( restored )
			{
				TraceSuccess{ClassId} << "Pipeline cache restored (" << blob->size() << " bytes) in " << elapsed.count() << " ms.";
			}
			else
			{
				TraceWarning{ClassId} << "The pipeline cache restore failed after " << elapsed.count() << " ms: the live cache stays in use.";
			}
		};

		if ( !m_pipelineCacheRestore.start(restore) )
		{
			/* NOTE: The system refused a thread (traced by Base::Thread): restored here, synchronously, as
			 * before the worker existed. */
			TraceWarning{ClassId} << "No thread for the pipeline cache restore: restoring it on this thread.";

			restore();
		}
	}

	void
	Renderer::savePipelineCache () const noexcept
	{
		if ( !m_primaryServices.settings().get< bool >(PipelineCacheEnabledKey, DefaultPipelineCacheEnabled) )
		{
			return;
		}

		const auto directory = m_primaryServices.fileSystem().cacheDirectory("pipeline-cache");
		const auto & properties = m_device->physicalDevice()->propertiesVK10();

		/* ⚠️ A driver which crashed while giving its cache data is not asked again (loadPipelineCache() wrote the
		 * refusal on finding the save marker). A refusal naming another device or driver is erased there. */
		{
			auto saveRefusalPath = directory;
			saveRefusalPath.append(PipelineCacheSaveRefusalName);

			if ( isSaveRefused(saveRefusalPath, properties) )
			{
				TraceInfo{ClassId} << "The pipeline cache is not saved: this driver crashed while giving it (a driver update, or --clear-renderer-cache, lifts this).";

				return;
			}
		}

		/* The marker spans the driver's calls and nothing else: the merge of the two caches and the read. */
		auto saveMarkerPath = directory;
		saveMarkerPath.append(PipelineCacheSaveMarkerName);

		if ( !IO::filePutContents(saveMarkerPath, std::string{"1"}) )
		{
			TraceWarning{ClassId} << "Unable to write '" << saveMarkerPath << "' ! A driver crash during this save would not be remembered.";
		}

		if ( FaultInjection::pipelineCacheSaveCrashInjected() )
		{
			/* NOTE: Test builds only (EMERAUDE_FAULT_INJECTION): the process dies here as it does inside a driver. */
			std::abort();
		}

		std::vector< uint8_t > blob;

		const auto read = m_device->getPipelineCacheData(blob);

		/* NOTE: The driver returned (a refusal is no crash): the marker goes either way. */
		IO::eraseFile(saveMarkerPath);

		if ( !read || blob.empty() )
		{
			return;
		}

		PipelineCacheFileHeader header{};
		header.magic = PipelineCacheMagic;
		header.formatVersion = PipelineCacheFormatVersion;
		header.dataSize = blob.size();
		header.dataHash = hashBlob(blob);
		header.vendorID = properties.vendorID;
		header.deviceID = properties.deviceID;
		header.driverVersion = properties.driverVersion;
		header.pointerABI = static_cast< uint32_t >(sizeof(void *));
		std::memcpy(header.cacheUUID.data(), static_cast< const void * >(properties.pipelineCacheUUID), VK_UUID_SIZE);

		std::vector< uint8_t > fileContent(sizeof(header) + blob.size());
		std::memcpy(fileContent.data(), &header, sizeof(header));
		std::memcpy(fileContent.data() + sizeof(header), blob.data(), blob.size());

		auto filepath = directory;
		filepath.append(PipelineCacheFileName);

		/* ⚠️ Written aside then renamed: a SIGKILL — the documented fallback when Core.shutdown()
		 * is not used — must not be able to leave a truncated blob for the next launch. */
		auto temporaryPath = filepath;
		temporaryPath += ".tmp";

		if ( !IO::filePutContents(temporaryPath, fileContent) )
		{
			TraceWarning{ClassId} << "Unable to write the pipeline cache to '" << temporaryPath << "' !";

			return;
		}

		/* Through IO::renameFile(): a cache path past MAX_PATH works on Windows (the write above already does). */
		if ( !IO::renameFile(temporaryPath, filepath) )
		{
			TraceWarning{ClassId} << "Unable to commit the pipeline cache file !";

			IO::eraseFile(temporaryPath);

			return;
		}

		TraceSuccess{ClassId} << "Pipeline cache saved (" << blob.size() << " bytes).";
	}

	void
	Renderer::requestMaterialVideoMemoryUpdate (std::weak_ptr< Material::Interface > material) noexcept
	{
		if ( material.expired() )
		{
			return;
		}

		const Base::MutexLock lock{m_materialUpdatesAccess};

		m_pendingMaterialUpdates.emplace_back(std::move(material));
	}

	void
	Renderer::requestGeometryVideoMemoryUpdate (std::weak_ptr< Geometry::Interface > geometry) noexcept
	{
		if ( geometry.expired() )
		{
			return;
		}

		const Base::MutexLock lock{m_geometryUpdatesAccess};

		m_pendingGeometryUpdates.emplace_back(std::move(geometry));
	}

	void
	Renderer::flushGeometryVideoMemoryUpdates () noexcept
	{
		std::vector< std::weak_ptr< Geometry::Interface > > pending;

		{
			const Base::MutexLock lock{m_geometryUpdatesAccess};

			if ( m_pendingGeometryUpdates.empty() )
			{
				return;
			}

			pending.swap(m_pendingGeometryUpdates);
		}

		for ( const auto & weakGeometry : pending )
		{
			if ( const auto geometry = weakGeometry.lock(); geometry != nullptr && geometry->isCreated() )
			{
				if ( !geometry->updateVideoMemory() )
				{
					TraceError{ClassId} << "Unable to publish the staged vertex data of geometry '" << geometry->name() << "' !";
				}
			}
		}
	}

	void
	Renderer::registerSurfaceGeometry (std::weak_ptr< Geometry::Interface > geometry) noexcept
	{
		if ( geometry.expired() )
		{
			return;
		}

		const Base::MutexLock lock{m_surfaceGeometriesAccess};

		m_surfaceGeometries.emplace_back(std::move(geometry));
	}

	void
	Renderer::updateSurfaceGeometries (uint32_t readStateIndex) noexcept
	{
		std::vector< std::shared_ptr< Geometry::Interface > > alive;

		{
			const Base::MutexLock lock{m_surfaceGeometriesAccess};

			if ( m_surfaceGeometries.empty() )
			{
				return;
			}

			std::erase_if(m_surfaceGeometries, [] (const auto & weakGeometry) {
				return weakGeometry.expired();
			});

			alive.reserve(m_surfaceGeometries.size());

			for ( const auto & weakGeometry : m_surfaceGeometries )
			{
				if ( auto geometry = weakGeometry.lock(); geometry != nullptr )
				{
					alive.emplace_back(std::move(geometry));
				}
			}
		}

		/* The camera the levels of detail are picked for in every pass of this frame (shadows included,
		 * Scenes::Scene::castShadows()): the surface must be centred where they will be selected. */
		const auto mainRenderTarget = this->mainRenderTarget();

		if ( mainRenderTarget == nullptr )
		{
			return;
		}

		const auto lodViewPosition = mainRenderTarget->viewMatrices().position(readStateIndex);

		for ( const auto & geometry : alive )
		{
			/* NOTE: Only the surfaces the previous frame drew (Geometry::Interface::markSurfaceDrawn()): a loaded but
			 * inactive scene's sea or terrain is not simulated (owner decision 2026-09-30). m_skinningFrameCursor is
			 * this frame's cursor (incremented at the frame begin); a surface drawn for the first time was marked by its
			 * first draw attempt, which skipped (no surface set yet), and is updated from the next frame on. */
			if ( geometry->surfaceDrawnFrame() + 1 < m_skinningFrameCursor )
			{
				continue;
			}

			if ( !geometry->isCreated() )
			{
				continue;
			}

			if ( !geometry->updateSurfaceVideoMemory(lodViewPosition, m_currentFrameIndex) )
			{
				TraceError{ClassId} << "Unable to update the synthesized surface of geometry '" << geometry->name() << "' !";

				continue;
			}

			geometry->markSurfaceUpdated(m_skinningFrameCursor);
		}
	}

	void
	Renderer::flushMaterialVideoMemoryUpdates () noexcept
	{
		std::vector< std::weak_ptr< Material::Interface > > pending;

		{
			const Base::MutexLock lock{m_materialUpdatesAccess};

			if ( m_pendingMaterialUpdates.empty() )
			{
				return;
			}

			pending.swap(m_pendingMaterialUpdates);
		}

		/* NOTE: No isCreated() filter: a material registers only once its regions are armed by its creation
		 * (DirtyFrameRegions), and dropping a registered entry here would leave it registered forever — frozen. */
		for ( const auto & weakMaterial : pending )
		{
			if ( const auto material = weakMaterial.lock(); material != nullptr )
			{
				if ( !material->updateVideoMemory(m_currentFrameIndex) )
				{
					TraceError{ClassId} << "Unable to upload the changed properties of material '" << material->name() << "' !";
				}
			}
		}
	}
}
