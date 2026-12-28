/*
 * src/Graphics/Renderer.hpp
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
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"
#include "volk.h"

/* Local inclusions for inheritances. */
#include "ServiceInterface.hpp"
#include "ObserverTrait.hpp"
#include "ObservableTrait.hpp"
#include "Console/ControllableTrait.hpp"

/* Local inclusions for usages. */
#include "BindlessTextureManager.hpp"
#include "Constants.hpp"
#include "AirGrid.hpp"
#include "DeferredLightResolve.hpp"
#include "ExactKey.hpp"
#include "ExternalInput.hpp"
#include "FrameCapture.hpp"
#include "FrameDiagnostics.hpp"
#include "Graphics/DepthConvention.hpp"
#include "Graphics/DirectPostProcessEffect.hpp"
#include "Graphics/Material/ShaderReloader.hpp"
#include "Hash/FNV1a.hpp"
#include "Math/Base.hpp"
#include "Mutex.hpp"
#include "PathDebugOverlay.hpp"
#include "PixelFactory/Color.hpp"
#include "PostProcessor.hpp"
#include "RayTracing.hpp"
#include "Recorder.hpp"
#include "RendererFrameScope.hpp"
#include "Saphir/Generator/ProgramKey.hpp"
#include "Saphir/ShaderManager.hpp"
#include "SelectionOutline.hpp"
#include "SharedUBOManager.hpp"
#include "SkyStarField.hpp" // IWYU pragma: keep (m_skyStarFieldsInFlight is a std::array of SkyStarField: a complete type)
#include "StaticVector.hpp"
#include "TextureCache.hpp"
#include "TextureCompressor.hpp"
#include "Thread.hpp"
#include "ThreadSafety.hpp"
#include "Time/Statistics/RealTime.hpp"
#include "VertexBufferFormatManager.hpp"
#include "PerceptualQualityFactor.hpp"
#include "Vulkan/DeferredDestructor.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/TransferManager.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Vulkan
	{
		class DescriptorPool;
		class CommandBuffer;
		class Framebuffer;
		class GraphicsPipeline;
		class Image;
		class GPUProfiler;
		class Instance;
		class Queue;
		class Sampler;
		class SwapChain;

		namespace Sync
		{
			class Semaphore;
		}
	}

	namespace Scenes
	{
	}

	namespace Graphics
	{
		class DummyColorProjectionTexture;
		class DummyShadowTexture;
		class FrameView;
		class IBLTexture;
		class LTCTexture;
		class GrabPass;
		struct RayTracingFrame;
		class SceneRenderTarget;
		class SkyAtmosphere;

		namespace Compute
		{
			class IBLBaker;
		}

		namespace Material
		{
			class Interface;
		}

		namespace Geometry
		{
			class Interface;
		}

		namespace MDI
		{
			class BatchBuilder;
		}

		namespace RenderTarget
		{
			class Abstract;
		}

		namespace TextureResource
		{
			class TextureCubemap;
		}
	}

	namespace Resources
	{
		class Manager;
	}

	namespace Saphir
	{
		class Program;
	}

	namespace Scenes
	{
		class Scene;

		namespace Editor
		{
			class Manager;
		}
	}

	namespace Overlay
	{
		class Manager;
	}

	class PrimaryServices;
	class Settings;
	class Window;
}

namespace EmEn::Graphics
{
	/**
	 * @brief The graphics renderer service class.
	 * @note [OBS][STATIC-OBSERVER][STATIC-OBSERVABLE]
	 * @extends EmEn::ServiceInterface The renderer is a service.
	 * @extends EmEn::Base::ObserverTrait The renderer needs to observe handle changes, for instance.
	 * @extends EmEn::Base::ObservableTrait The renderer can notify surface changes.
	 * @extends EmEn::Console::ControllableTrait The console can control the renderer.
	 * 
	 * # Performance Optimizations (Cache Lookups)
	 *
	 * The Renderer uses std::unordered_map for cache structures to achieve O(1) average
	 * lookup performance instead of O(log n) with std::map.
	 *
	 * **Optimized caches:**
	 * - `m_samplers`: Sampler cache (O(log S) → O(1)), keyed by the EXACT Base::ExactKey of the create-info content
	 *   (a bare size_t hash of it until 2026-11-01)
	 * - `m_pipelines`: GraphicsPipeline cache (O(log G) → O(1)), keyed by the EXACT Base::ExactKey of
	 *   GraphicsPipeline::getKey() (a bare size_t until 2026-10-31)
	 * - `m_programs`: Saphir Program cache (O(log P) → O(1)), keyed by the EXACT Saphir::Generator::ProgramKey
	 *   (a bare size_t hash until 2026-10-31 served one pass's program for another on a collision)
	 *
	 * **Expected performance impact:** 10-20% improvement on Graphics hot paths.
	 *
	 * **Validation:** Run `ctest -R RendererPerformance` to benchmark improvements.
	 *
	 * # Thread Safety
	 *
	 * - `m_samplers` is read AND grown at run time by several threads (a texture finishing its load on the resource
	 *   pool, an effect created by the rendering thread): getSampler() does its whole lookup-or-create under
	 *   `m_samplersAccess` (ThreadSanitizer, 2026-11-14). It runs when a resource or an effect is created, never per frame.
	 * - `m_programs`, `m_failedPrograms` and `m_graphicsPipelines` are reached through the Saphir generators. The
	 *   rendering thread runs most of them (an instance's first use, the final post-processing pass at every frame),
	 *   but not all: a thread that builds a scene, and the main thread, create debug displays whose generator comes
	 *   here while a frame is recorded (2026-11-28). Every access is under `m_programCachesAccess`, which is NOT
	 *   held while a pipeline is compiled: two threads asking for the same new pipeline may both compile it, and the
	 *   second adopts the one already cached (finalizeGraphicsPipeline()).
	 */
	class EMEN_API Renderer final : public ServiceInterface, public Base::ObserverTrait, public Base::ObservableTrait, public Console::ControllableTrait
	{
		public:

			/**
			 * @brief Registers a material whose dynamic properties changed, for the next frame's flush.
			 * @note Thread-safe: called from the logic or loading threads (Material::Abstract::markVideoMemoryDirty()),
			 * drained by flushMaterialVideoMemoryUpdates() on the render thread before the scene's own uploads. A material
			 * registers once per flush, through its Material::DirtyFrameRegions, and again from its own flush while
			 * regions of other frames in flight remain to rewrite.
			 * @param material A weak pointer to the material.
			 */
			void requestMaterialVideoMemoryUpdate (std::weak_ptr< Material::Interface > material) noexcept;

			/**
			 * @brief Registers a geometry that STAGED new vertex data, for the next frame's flush.
			 * @note Thread-safe: a worker thread builds and parks the new buffer (Geometry::CDLODTerrainResource::updateRayTracingProxy()),
			 * the render thread publishes it through Geometry::Interface::updateVideoMemory() from
			 * flushGeometryVideoMemoryUpdates(), behind the frame fence and before the scene's own uploads —
			 * the ONE place a buffer that draw calls read may be swapped. The same shape as the materials'.
			 * @param geometry A weak pointer to the geometry.
			 */
			void requestGeometryVideoMemoryUpdate (std::weak_ptr< Geometry::Interface > geometry) noexcept;

			/**
			 * @brief Registers a geometry whose synthesized surface must be updated EVERY frame (a
			 * heightfield's clipmap follows the camera).
			 * @note Thread-safe (the geometry registers itself when it is created, on a loading thread).
			 * The registration lasts as long as the geometry does: an expired entry is dropped at the
			 * next frame. The render thread calls Geometry::Interface::updateSurfaceVideoMemory() on each
			 * one from updateSurfaceGeometries(), before the shadow maps.
			 * @param geometry A weak pointer to the geometry.
			 */
			void registerSurfaceGeometry (std::weak_ptr< Geometry::Interface > geometry) noexcept;

			/** @brief Class identifier. */
			static constexpr auto ClassId{"RendererService"};

			/** @brief What the display and lens effects read beside the image. */
			struct FinalPassRequirements
			{
				bool depth{false};
				bool normals{false};

				[[nodiscard]]
				bool operator== (const FinalPassRequirements & operand) const noexcept = default;
			};

			/** @brief The launch switch which creates the depth images of the shadow maps readable back (isDepthReadbackEnabled()). */
			static constexpr auto DepthReadbackArgument{"--enable-depth-readback"};

			/** @brief Consecutive failed swap-chain recreations before the renderer gives up (owner decision 2026-10-13:
			 * degraded with a retry limit, then a stop). With RetryInterval, about 3 s of attempts. */
			static constexpr uint32_t MaxSwapChainRecreationFailures{30};
			/** @brief The minimum interval between two attempts after a failed swap-chain recreation. */
			static constexpr std::chrono::milliseconds SwapChainRecreationRetryInterval{100};
			/** @brief How far back an allocation refused for lack of video memory names the cause of a failed swap-chain
			 * recreation (production, 2026-11-10: 0 to 6 s between the last refused allocation and the first failure). */
			static constexpr std::chrono::seconds SwapChainVideoMemoryDelay{30};
			/** @brief The frames a temporal discontinuity marks, the raising frame included (owner decision 2026-11-03,
			 * graphics doc 13-12 § 43). The GI histories converge per FRAME: with 8, the RTGI's tail after a
			 * city sunset jump was slower than the per-frame tests' (17.1 against 15.6 at 1 s, 25 FPS); with 25 it is the
			 * same (16.0 / 15.6 / 15.5 at 100 / 500 / 1000 ms, against 16.3 / 15.8 / 15.6). */
			static constexpr uint32_t TemporalDiscontinuityFrames{25};

			/** @brief Observable notification codes. */
			enum NotificationCode : std::uint8_t
			{
				WindowContentRefreshed,
				/* Enumeration boundary. */
				MaxEnum
			};

			/**
			 * @brief Constructs the graphics renderer.
			 * @param primaryServices A reference to primary services.
			 * @param resourcesManager A reference to the resource manager.
			 * @param instance A reference to the Vulkan instance.
			 * @param window A reference to a handle.
			 */
			Renderer (PrimaryServices & primaryServices, Resources::Manager & resourcesManager, Vulkan::Instance & instance, Window & window) noexcept;

			/**
			 * @brief Copy constructor.
			 * @note A service cannot be duplicated.
			 * @param copy A reference to the copied instance.
			 */
			Renderer (const Renderer & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @note A service cannot be duplicated.
			 * @param copy A reference to the copied instance.
			 */
			Renderer (Renderer && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @note A service cannot be duplicated.
			 * @param copy A reference to the copied instance.
			 * @return Renderer &
			 */
			Renderer & operator= (const Renderer & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @note A service cannot be duplicated.
			 * @param copy A reference to the copied instance.
			 * @return Renderer &
			 */
			Renderer & operator= (Renderer && copy) noexcept = delete;

			/**
			 * @brief Destructs the graphics renderer.
			 * @note Defined out-of-line in the .cpp (not '= default' here): the class is exported
			 * (EMEN_API), which forces MSVC to instantiate the destructor at the class definition
			 * point in every TU. It destroys std::unique_ptr members held by pointer to forward-declared
			 * (incomplete) types, so their deleters need the complete types — only visible in
			 * Renderer.cpp. See docs/windows-export-api.md § "exported pimpl".
			 */
			~Renderer () override;

			/**
			 * @brief Returns the unique identifier for this class [Thread-safe].
			 * @return size_t
			 */
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(ClassId);
			}

			/** @copydoc EmEn::Base::ObservableTrait::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/** @copydoc EmEn::Base::ObservableTrait::is() const */
			[[nodiscard]]
			bool
			is (size_t classUID) const noexcept override
			{
				return classUID == getClassUID();
			}

			/**
			 * @brief Returns the windows.
			 * @return const Window &
			 */
			const Window &
			window () const noexcept
			{
				return m_window;
			}

			/**
			 * @brief Returns the windows.
			 * @return Window &
			 */
			Window &
			window () noexcept
			{
				return m_window;
			}

			/**
			 * @brief Returns the reference to the primary services.
			 * @return PrimaryServices &
			 */
			[[nodiscard]]
			PrimaryServices &
			primaryServices () const noexcept
			{
				return m_primaryServices;
			}

			/**
			 * @brief Return the vulkan instance reference.
			 * @return const Vulkan::Instance &
			 */
			[[nodiscard]]
			const Vulkan::Instance &
			vulkanInstance () const noexcept
			{
				return m_vulkanInstance;
			}

			/**
			 * @brief Returns the reference to the transfer manager.
			 * @return Vulkan::TransferManager &
			 */
			[[nodiscard]]
			Vulkan::TransferManager &
			transferManager () noexcept
			{
				return m_transferManager;
			}

			/**
			 * @brief Returns the reference to the transfer manager.
			 * @return const Vulkan::TransferManager &
			 */
			[[nodiscard]]
			const Vulkan::TransferManager &
			transferManager () const noexcept
			{
				return m_transferManager;
			}

			/**
			 * @brief Returns the single graphics queue used by the renderer for every frame submission.
			 * @note External one-shot GPU work that must be ordered against in-flight frame command buffers
			 * (e.g. the overlay accelerated-frame copy) MUST be submitted on this queue: a single VkQueue
			 * executes submissions in FIFO order, so intra-queue barriers are sufficient — no cross-queue
			 * semaphores needed. May be nullptr before the renderer is initialized.
			 * @return Vulkan::Queue *
			 */
			[[nodiscard]]
			Vulkan::Queue *
			graphicsQueue () const noexcept
			{
				return m_graphicsQueue;
			}

			/**
			 * @brief Returns the reference to the layout manager.
			 * @return Vulkan::LayoutManager &
			 */
			[[nodiscard]]
			Vulkan::LayoutManager &
			layoutManager () noexcept
			{
				return m_layoutManager;
			}

			/**
			 * @brief Returns the reference to the layout manager.
			 * @return const Vulkan::LayoutManager &
			 */
			[[nodiscard]]
			const Vulkan::LayoutManager &
			layoutManager () const noexcept
			{
				return m_layoutManager;
			}

			/**
			 * @brief Returns the reference to the shader manager service.
			 * @return Saphir::ShaderManager &
			 */
			[[nodiscard]]
			Saphir::ShaderManager &
			shaderManager () noexcept
			{
				return m_shaderManager;
			}

			/**
			 * @brief Returns the reference to the shader manager service.
			 * @return const Saphir::ShaderManager &
			 */
			[[nodiscard]]
			const Saphir::ShaderManager &
			shaderManager () const noexcept
			{
				return m_shaderManager;
			}

			/**
			 * @brief Returns the reference to what gives the materials written in a file their new versions.
			 * @return Material::ShaderReloader &
			 */
			[[nodiscard]]
			Material::ShaderReloader &
			shaderMaterialReloader () noexcept
			{
				return m_shaderMaterialReloader;
			}

			/**
			 * @brief Returns the reference to what gives the materials written in a file their new versions.
			 * @return const Material::ShaderReloader &
			 */
			[[nodiscard]]
			const Material::ShaderReloader &
			shaderMaterialReloader () const noexcept
			{
				return m_shaderMaterialReloader;
			}

			/**
			 * @brief Returns the reference to the texture compressor service.
			 * @return const TextureCompressor &
			 */
			[[nodiscard]]
			const TextureCompressor &
			textureCompressor () const noexcept
			{
				return m_textureCompressor;
			}

			/**
			 * @brief Returns the reference to the texture disk cache service.
			 * @note This is the entry point for the whole BC7 path: TextureCache::getOrCompress()
			 * looks the entry up and only compresses on a miss.
			 * @return const TextureCache &
			 */
			[[nodiscard]]
			const TextureCache &
			textureCache () const noexcept
			{
				return m_textureCache;
			}

			/**
			 * @brief Returns the reference to the shared UBO manager.
			 * @return SharedUBOManager &
			 */
			[[nodiscard]]
			SharedUBOManager &
			sharedUBOManager () noexcept
			{
				return m_sharedUBOManager;
			}

			/**
			 * @brief Returns the reference to the shared UBO manager.
			 * @return const SharedUBOManager &
			 */
			[[nodiscard]]
			const SharedUBOManager &
			sharedUBOManager () const noexcept
			{
				return m_sharedUBOManager;
			}

			/**
			 * @brief Returns the reference to the bindless texture manager.
			 * @return BindlessTextureManager &
			 */
			[[nodiscard]]
			BindlessTextureManager &
			bindlessTextureManager () noexcept
			{
				return m_bindlessTextureManager;
			}

			/**
			 * @brief Returns the reference to the bindless texture manager.
			 * @return const BindlessTextureManager &
			 */
			[[nodiscard]]
			const BindlessTextureManager &
			bindlessTextureManager () const noexcept
			{
				return m_bindlessTextureManager;
			}

			/**
			 * @brief Returns the ray-tracing sub-service: the acceleration structure builder, the ray-tracing set layout
			 * and the per-frame sets, the skinned geometry processor and the irradiance probe volume.
			 * @note Its usable() is THE session-constant answer to "can anything be traced": false on a device that does
			 * not trace, or when the lighting lane asked for no tracing — its accessors then answer null. Geometries
			 * (BLAS), scenes (TLAS), the traced effects and the post-process stack all ask here.
			 * @return RayTracing &
			 */
			[[nodiscard]]
			RayTracing &
			rayTracing () noexcept
			{
				return m_rayTracing;
			}

			/**
			 * @brief Returns the ray-tracing sub-service.
			 * @return const RayTracing &
			 */
			[[nodiscard]]
			const RayTracing &
			rayTracing () const noexcept
			{
				return m_rayTracing;
			}

			/**
			 * @brief Returns the reference to the vertex buffer format manager.
			 * @return VertexBufferFormatManager &
			 */
			[[nodiscard]]
			VertexBufferFormatManager &
			vertexBufferFormatManager () noexcept
			{
				return m_vertexBufferFormatManager;
			}

			/**
			 * @brief Returns the reference to the vertex buffer format manager.
			 * @return const VertexBufferFormatManager &
			 */
			[[nodiscard]]
			const VertexBufferFormatManager &
			vertexBufferFormatManager () const noexcept
			{
				return m_vertexBufferFormatManager;
			}

			/**
			 * @brief Returns the reference to the video external input service.
			 * @return ExternalInput &
			 */
			[[nodiscard]]
			ExternalInput &
			externalInput () noexcept
			{
				return m_externalInput;
			}

			/**
			 * @brief Returns the reference to the video external input service.
			 * @return const ExternalInput &
			 */
			[[nodiscard]]
			const ExternalInput &
			externalInput () const noexcept
			{
				return m_externalInput;
			}

			/**
			 * @brief Returns the reference to the video recorder.
			 * @return Recorder &
			 */
			[[nodiscard]]
			Recorder &
			recorder () noexcept
			{
				return m_recorder;
			}

			/**
			 * @brief Returns the reference to the video recorder.
			 * @return const Recorder &
			 */
			[[nodiscard]]
			const Recorder &
			recorder () const noexcept
			{
				return m_recorder;
			}

			/**
			 * @brief Returns the reference to the post-processor service.
			 * @return PostProcessor &
			 */
			[[nodiscard]]
			PostProcessor &
			postProcessor () noexcept
			{
				return m_postProcessor;
			}

			/**
			 * @brief Returns the selection outline (its look: colour, width, hidden opacity).
			 * @note What it outlines is the SCENE's highlighted set (Scenes::Scene::setHighlightedEntities()).
			 * @return SelectionOutline &
			 */
			[[nodiscard]]
			SelectionOutline &
			selectionOutline () noexcept
			{
				return m_selectionOutline;
			}

			/**
			 * @brief Switches the deferred resolve of the unshadowed punctual lights on or off (the forward passes come back).
			 * @note Takes effect on the next recorded frame: the snapshot is taken per frame.
			 * @param state The state.
			 */
			void
			enableDeferredPunctualLights (bool state) noexcept
			{
				m_deferredPunctualLightsEnabled.store(state, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns whether the unshadowed punctual lights are resolved deferred.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDeferredPunctualLightsEnabled () const noexcept
			{
				return m_deferredPunctualLightsEnabled.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Switches the deferred resolve of the directional lights on or off (the forward passes come back).
			 * @note Takes effect on the next recorded frame: the snapshot is taken per frame.
			 * @param state The state.
			 */
			void
			enableDeferredDirectionalLights (bool state) noexcept
			{
				m_deferredDirectionalLightsEnabled.store(state, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns whether the directional lights are resolved deferred.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDeferredDirectionalLightsEnabled () const noexcept
			{
				return m_deferredDirectionalLightsEnabled.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Returns the reference to the post-processor service.
			 * @return const PostProcessor &
			 */
			[[nodiscard]]
			const PostProcessor &
			postProcessor () const noexcept
			{
				return m_postProcessor;
			}

			/**
			 * @brief Returns whether the debug mode is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDebugModeEnabled () const noexcept
			{
				return m_debugMode;
			}

			/**
			 * @brief Returns whether the window-less mode is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isWindowLess () const noexcept
			{
				return m_windowLess;
			}

			/**
			 * @brief Returns whether the depth images of the shadow maps are created readable back (the launch switch
			 * --enable-depth-readback).
			 * @note A diagnostic choice made at launch, for the run: the usage it adds (VK_IMAGE_USAGE_TRANSFER_SRC_BIT) is
			 * the one that can cost a depth image its compression on some architectures, so it is never granted by
			 * default (owner decision 2026-11-14). Without it the dump of a shadow map is refused, and says so.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDepthReadbackEnabled () const noexcept
			{
				return m_depthReadbackEnabled;
			}

			/**
			 * @brief Controls the state of shadow maps rendering.
			 * @note Any thread: an atomic switch the rendering thread reads (m_shadowMapsEnabled). For this run only: the
			 * setting (GraphicsShadowMappingEnabledKey) is its value at launch, never written. Console: setShadowMapsEnabled().
			 * @param state The state.
			 */
			void
			enableShadowMaps (bool state) noexcept
			{
				m_shadowMapsEnabled.store(state, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns whether the shadow maps rendering is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isShadowMapsEnabled () const noexcept
			{
				return m_shadowMapsEnabled.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Returns whether Multi-Draw Indirect rendering is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isMDIEnabled () const noexcept
			{
				return m_MDIEnabled;
			}

			/**
			 * @brief Returns the MDI batch builder.
			 * @return MDI::BatchBuilder *
			 */
			[[nodiscard]]
			MDI::BatchBuilder *
			MDIBatchBuilder () const noexcept
			{
				return m_MDIBatchBuilder.get();
			}

			/**
			 * @brief Returns whether the user ALLOWS the camera's depth of field.
			 * @note ⚠️ Not to be confused with Camera::isDepthOfFieldEnabled(), which is the
			 * scene's REQUEST. This is the user's answer to it, and it wins:
			 * PostProcessStack::syncCameraEffects() will not materialize the effect when this is
			 * false, so a demo enabling it for style is simply ignored.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDepthOfFieldAllowed () const noexcept
			{
				return m_depthOfFieldAllowed;
			}

			/**
			 * @brief Returns whether the user ALLOWS the camera's motion blur.
			 * @note Same contract as @ref isDepthOfFieldAllowed().
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isMotionBlurAllowed () const noexcept
			{
				return m_motionBlurAllowed;
			}

			/**
			 * @brief Returns the GPU profiler service.
			 * @note Null when the profiler is disabled (settings) or unsupported by the
			 * device — every call site must null-check, which keeps the disabled path free.
			 * @return Vulkan::GPUProfiler *
			 */
			[[nodiscard]]
			Vulkan::GPUProfiler *
			gpuProfiler () const noexcept
			{
				return m_GPUProfiler.get();
			}

			/**
			 * @brief Controls the state of rendering to textures.
			 * @note Any thread: an atomic switch the rendering thread reads (m_renderToTexturesEnabled). Console:
			 * setRenderToTexturesEnabled().
			 * @param state The state.
			 */
			void
			enableRenderToTextures (bool state) noexcept
			{
				m_renderToTexturesEnabled.store(state, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns whether the rendering to textures is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isRenderToTexturesEnabled () const noexcept
			{
				return m_renderToTexturesEnabled.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Controls the state of the TBN space rendering.
			 * @note Visual debug functionality, this needs a geometry shader stage support from the GPU: on a device
			 * without it (MoltenVK), enabling is refused with a warning and the state stays disabled.
			 * @note Any thread (a scene being built, the console): the switch is an atomic the rendering thread reads at
			 * every frame. The bit of each instance is another matter (RenderableInstance::Abstract::enableDisplayTBNSpace()).
			 * @see isTBNSpaceRenderingAvailable()
			 * @param state The state.
			 */
			void enableTBNSpaceRendering (bool state) noexcept;

			/**
			 * @brief Returns whether the TBN space rendering can run: the device enabled the geometry stage it needs.
			 * @note THE gate of the TBN space display: no TBN space program is generated when this is false.
			 * @return bool
			 */
			[[nodiscard]]
			bool isTBNSpaceRenderingAvailable () const noexcept;

			/**
			 * @brief Returns whether the TBN space rendering is enabled.
			 * @note Visual debug functionality, this needs a geometry shader stage support from the GPU.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isTBNSpaceRenderingEnabled () const noexcept
			{
				return m_TBNSpaceRenderingEnabled.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Controls the state of the grab pass.
			 * @note Any thread (a scene being built forces it on): an atomic switch the rendering thread reads.
			 * @param state The state.
			 */
			void
			enableGrabPass (bool state) noexcept
			{
				m_grabPassEnabled.store(state, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns whether the grab pass is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isGrabPassEnabled () const noexcept
			{
				return m_grabPassEnabled.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Returns the grab pass texture.
			 * @return GrabPass *
			 */
			[[nodiscard]]
			GrabPass *
			grabPass () const noexcept
			{
				return m_grabPass.get();
			}

			/**
			 * @brief Sets the clear value for the color buffer for the next rendering.
			 * @param red A scalar value.
			 * @param green A scalar value.
			 * @param blue A scalar value.
			 * @param alpha A scalar value. Default 1.
			 */
			template< typename data_t = float >
			void
			setClearColor (data_t red, data_t green, data_t blue, data_t alpha = 1) noexcept requires (std::is_floating_point_v< data_t >)
			{
				m_clearColors[0].color.float32[0] = Base::Math::clampToUnit(static_cast< float >(red));
				m_clearColors[0].color.float32[1] = Base::Math::clampToUnit(static_cast< float >(green));
				m_clearColors[0].color.float32[2] = Base::Math::clampToUnit(static_cast< float >(blue));
				m_clearColors[0].color.float32[3] = Base::Math::clampToUnit(static_cast< float >(alpha));
				m_swapChainClearColors[0] = m_clearColors[0];
			}

			/**
			 * @brief Sets the clear value for the color buffer for the next rendering.
			 * @param clearColor A reference to a color.
			 */
			void
			setClearColor (const Base::PixelFactory::Color< float > & clearColor) noexcept
			{
				m_clearColors[0].color.float32[0] = clearColor.red();
				m_clearColors[0].color.float32[1] = clearColor.green();
				m_clearColors[0].color.float32[2] = clearColor.blue();
				m_clearColors[0].color.float32[3] = clearColor.alpha();
				m_swapChainClearColors[0] = m_clearColors[0];
			}

			/**
			 * @brief Sets the clear values for the depth/stencil buffers for the next rendering.
			 * @param depth The depth value.
			 * @param stencil The stencil value.
			 */
			void
			setClearDepthStencilValues (float depth, uint32_t stencil) noexcept
			{
				m_clearColors[5].depthStencil.depth = depth;
				m_clearColors[5].depthStencil.stencil = stencil;
				m_swapChainClearColors[1].depthStencil.depth = depth;
				m_swapChainClearColors[1].depthStencil.stencil = stencil;
			}

			/**
			 * @brief Returns the clear color.
			 * @return Libraries::PixelFactory::Color< float >
			 */
			[[nodiscard]]
			Base::PixelFactory::Color< float >
			getClearColor () const noexcept
			{
				return {
					m_clearColors[0].color.float32[0],
					m_clearColors[0].color.float32[1],
					m_clearColors[0].color.float32[2],
					m_clearColors[0].color.float32[3]
				};
			}

			/**
			 * @brief Returns the depth clear value.
			 * @return float
			 */
			[[nodiscard]]
			float
			getClearDepthValue () const noexcept
			{
				return m_clearColors[5].depthStencil.depth;
			}

			/**
			 * @brief Returns the stencil clear value.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			getClearStencilValue () const noexcept
			{
				return m_clearColors[5].depthStencil.stencil;
			}

			/**
			 * @brief Returns the selected logical device used for graphics.
			 * @return std::shared_ptr< Vulkan::Device >
			 */
			[[nodiscard]]
			const std::shared_ptr< Vulkan::Device > &
			device () const noexcept
			{
				return m_device;
			}

			/**
			 * @brief Returns the current swap chain color image (for async GPU readback).
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image > currentSwapChainColorImage () const noexcept;

			/**
			 * @brief Returns the swap chain color format.
			 * @return VkFormat
			 */
			[[nodiscard]]
			VkFormat swapChainColorFormat () const noexcept;

			/**
			 * @brief Returns whether the swap-chain colour image encodes sRGB on write (an `_SRGB` format,
			 * `Core/Video/EnableSRGB`).
			 * @note Every writer of the swap chain composes DISPLAY codes (the tone curve's output, the overlay's
			 * pixels, the gizmos' colours): on such a target it writes them decoded by the inverse sRGB curve, so the
			 * hardware encodes them back to the same codes. Constant for a session (the format is chosen at launch).
			 * @return bool False without a swap chain.
			 */
			[[nodiscard]]
			bool swapChainEncodesSRGB () const noexcept;

			/**
			 * @brief Returns the layout a finished frame's color image is left in (SwapChain::finalColorLayout()):
			 * PRESENT_SRC_KHR when presented, COLOR_ATTACHMENT_OPTIMAL in a window-less run.
			 * @return VkImageLayout
			 */
			[[nodiscard]]
			VkImageLayout swapChainFinalColorLayout () const noexcept;

			/**
			 * @brief Returns the swap chain depth/stencil format.
			 * @return VkFormat
			 */
			[[nodiscard]]
			VkFormat swapChainDepthStencilFormat () const noexcept;

			/**
			 * @brief Returns the current swap chain depth/stencil image.
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image > currentSwapChainDepthStencilImage () const noexcept;

			/**
			 * @brief Returns whether the internal scene render target is needed.
			 * @note The internal target is required when the post-processor is active, or MSAA is enabled.
			 * A window-less run no longer forces it: it renders the same frame as a window
			 * (SwapChain::isHeadless()).
			 * @note "Active" is not the master switch: it is the switch AND actual work to do
			 * (see m_postProcessingActive). The value is the one decided by the last recorded
			 * frame, which is what the resize/recreate paths need.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			needsInternalTarget () const noexcept
			{
				return m_postProcessingActive;
			}

			/**
			 * @brief RENDER THREAD. Returns the pre-exposure of the frame being recorded: the factor the scene
			 * radiance is stored with in the fp16 scene colour (scene colour = nits × E_pre).
			 * @note Latched once per frame (latchPreExposure()), before the rendering strategy runs. 1 whenever no
			 * tone mapper runs.
			 * @return float
			 */
			[[nodiscard]]
			float
			preExposure () const noexcept
			{
				return m_preExposure;
			}

			/**
			 * @brief Forces the pre-exposure, or gives it back to the camera.
			 * @note Thread-safe: latched by the render thread at its next frame. The settings key
			 * Core/Graphics/PostProcessing/PreExposure/Override sets it at launch.
			 * @param value The forced E_pre, > 0; 0 (or any non-positive or non-finite value) = automatic.
			 */
			void
			setPreExposureOverride (float value) noexcept
			{
				m_preExposureOverride.store(std::isfinite(value) && value > 0.0F ? value : 0.0F, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns the forced pre-exposure, 0 when it is automatic.
			 * @return float
			 */
			[[nodiscard]]
			float
			preExposureOverride () const noexcept
			{
				return m_preExposureOverride.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Forces the perceptual quality factor of the main view, or gives it back to the motion of the camera.
			 * @note Thread-safe: latched by the render thread at its next frame. Forced, the captures and the recordings are
			 * drawn with it too: two pictures can be compared.
			 * @param value The forced factor, from 0 to 1 (clamped); below 0 or not finite = the motion decides.
			 */
			void
			setPerceptualQualityFactorOverride (float value) noexcept
			{
				m_perceptualQualityFactorOverride.store(std::isfinite(value) && value >= 0.0F ? std::min(value, 1.0F) : -1.0F, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns the forced perceptual quality factor, below 0 when the motion of the camera decides.
			 * @return float
			 */
			[[nodiscard]]
			float
			perceptualQualityFactorOverride () const noexcept
			{
				return m_perceptualQualityFactorOverride.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Returns the current scene color image for post-processing blit.
			 * @note Returns the internal target's color image when active, otherwise the swap chain color.
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image > currentSceneColorImage () const noexcept;

			/**
			 * @brief Returns the current scene depth image for post-processing blit.
			 * @note Returns the internal target's depth image when active, otherwise the swap chain depth.
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image > currentSceneDepthImage () const noexcept;

			/**
			 * @brief Returns the current scene normals image for post-processing.
			 * @note Returns the internal target's normals image when active, otherwise nullptr.
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image > currentSceneNormalsImage () const noexcept;

			/**
			 * @brief Returns the current scene material properties image for post-processing.
			 * @note Returns the internal target's material properties image when active, otherwise nullptr.
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image > currentSceneMaterialPropertiesImage () const noexcept;

			/**
			 * @brief Returns the current scene albedo image for post-processing.
			 * @note Returns the internal target's albedo image when active, otherwise nullptr.
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image > currentSceneAlbedoImage () const noexcept;

			/**
			 * @brief Returns the scene render target velocity image (motion vectors), or nullptr.
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image > currentSceneVelocityImage () const noexcept;

			/**
			 * @brief Returns the scene render target reactive mask image, or nullptr.
			 * @return std::shared_ptr< Vulkan::Image >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Image > currentSceneReactiveImage () const noexcept;

			/**
			 * @brief Returns the current frame-in-flight index.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			currentFrameIndex () const noexcept
			{
				return m_currentFrameIndex;
			}

			/**
			 * @brief Returns the serial of the frame being rendered: 1 for the first one, +1 per frame renderFrame() records.
			 * @note RENDER THREAD. Both halves of a frame cut around the translucent pass share it, which is what
			 * lets a per-frame consumer (the overflow census) tell a new frame from the second half of the same one.
			 * @return uint64_t
			 */
			[[nodiscard]]
			uint64_t
			renderedFrameSerial () const noexcept
			{
				return m_renderedFrameSerial;
			}

			/**
			 * @brief Returns the physical sky's atmosphere whose frame (sky-view, aerial perspective volume) THIS frame
			 * submitted, or nullptr: the chain's AerialPerspective effect samples nothing else.
			 * @note RENDER THREAD, after renderSkyAtmosphere() (the chain, the scene-effects sync). The slot keeps the
			 * atmosphere alive for the frame.
			 * @return const SkyAtmosphere *
			 */
			[[nodiscard]]
			const SkyAtmosphere * frameSkyAtmosphere () const noexcept;

			/**
			 * @brief Returns the star field THIS frame recorded with its physical sky (the sky's star catalogue and the
			 * clock's equatorial frame), or nullptr: no submitted sky, no catalogue in its manifest, or no celestial clock.
			 * @note RENDER THREAD, after renderSkyAtmosphere(). The slot keeps the catalogue alive for the frame.
			 * @return const SkyStarField *
			 */
			[[nodiscard]]
			const SkyStarField * frameStarField () const noexcept;

			/**
			 * @brief Returns the number of frames in flight.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			framesInFlight () const noexcept
			{
				return static_cast< uint32_t >(m_rendererFrameScope.size());
			}

			/**
			 * @brief Returns whether the renderer owes frames that no redraw request will ask for: an armed frame
			 * capture (FrameCapture::needsFrames()), a video recording, or a degraded swap-chain still to recreate
			 * (owesSwapChainRecreation()). The on-demand gate keeps rendering while it is true. Atomic loads, no lock.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			owesFrames () const noexcept
			{
				return m_frameCapture.needsFrames() || m_recorder.isRecording() || this->owesSwapChainRecreation();
			}

			/**
			 * @brief Returns whether the swap-chain is degraded and not given up: its recreation attempts run only in
			 * frames (retryDegradedSwapChain(), from renderFrame()), so an application rendering on demand must keep
			 * rendering until it is recreated or given up (owner decision 2026-11-11).
			 * @note Defined out-of-line, see setSwapChainDegraded(). Atomic loads, no lock.
			 * @return bool
			 */
			[[nodiscard]]
			bool owesSwapChainRecreation () const noexcept;

			/**
			 * @brief Returns the deferred-destruction queue for Vulkan-backed objects.
			 * @note This is the engine contract for destroying GPU-visible objects at
			 * runtime: any object potentially referenced by an in-flight command buffer
			 * MUST be retired through this queue instead of being destroyed in place.
			 * @return Vulkan::DeferredDestructor &
			 */
			[[nodiscard]]
			Vulkan::DeferredDestructor &
			deferredDestructor () noexcept
			{
				return m_deferredDestructor;
			}

			/**
			 * @brief Returns the grid of the air in front of the blended sprites [RENDER THREAD].
			 * @return AirGrid &
			 */
			[[nodiscard]]
			AirGrid &
			airGrid () noexcept
			{
				return m_airGrid;
			}

			/**
			 * @brief Returns the internal scene render target.
			 * @return std::shared_ptr< SceneRenderTarget >
			 */
			[[nodiscard]]
			const std::shared_ptr< SceneRenderTarget > &
			sceneTarget () const noexcept
			{
				return m_sceneTarget;
			}

			/**
			 * @brief Returns what THIS frame traces — the descriptor set it wrote for the acceleration structure it
			 * built, and its light count — or nullptr: the session cannot trace, the scene being rendered has no
			 * structure yet (or no ray-traced geometry), or the frame has not reached that step.
			 * @note RENDER THREAD, from the frame's bind (right after its acceleration structure build is recorded) to
			 * the end of the frame: the post-processor hands it to the chain
			 * (IndirectPostProcessEffect::FrameContext::rayTracing). Nothing survives a frame: the next one starts
			 * unbound, whatever its scene (RayTracing::FrameGuard).
			 * @return const RayTracingFrame *
			 */
			[[nodiscard]]
			const RayTracingFrame *
			frameRayTracing () const noexcept
			{
				return m_rayTracing.frame();
			}

			/**
			 * @brief Records this frame's refresh of the irradiance probe volume (the radiance cache).
			 * @note Called right after the frame's ray-tracing bind on both frame paths: the trace needs
			 * the frame's TLAS and RT set, and every traced effect of the frame reads the result.
			 * No-op without a usable volume or when the frame does not trace (frameRayTracing()).
			 * @param commandBuffer The frame's command buffer.
			 * @param scene The active scene (its camera, light set and sky feed the update).
			 */
			void recordIrradianceProbeUpdate (const std::shared_ptr< Vulkan::CommandBuffer > & commandBuffer, Scenes::Scene * scene) const noexcept;

			/**
			 * @brief Returns the descriptor pool.
			 * @return std::shared_ptr< Vulkan::DescriptorPool >
			 */
			[[nodiscard]]
			const std::shared_ptr< Vulkan::DescriptorPool > &
			descriptorPool () const noexcept
			{
				return m_descriptorPool;
			}

			/**
			 * @brief Returns the main render target. The swap chain or an offscreen view.
			 * @return std::shared_ptr< RenderTarget::Abstract >
			 */
			[[nodiscard]]
			std::shared_ptr< RenderTarget::Abstract > mainRenderTarget () const noexcept;

			/**
			 * @brief Returns rendering statistics.
			 * @return const Libraries::Time::Statistics::RealTime< std::chrono::high_resolution_clock > &
			 */
			[[nodiscard]]
			const Base::Time::Statistics::RealTime< std::chrono::high_resolution_clock > &
			statistics () const noexcept
			{
				return m_statistics;
			}

			/**
			 * @brief Creates graphics resources for default or fall-back behavior.
			 * @param resources A reference to the resource manager.
			 */
			void createDefaultResources (Resources::Manager & resources) noexcept;

			/**
			 * @brief Clears default graphics resources before shutdown.
			 * @note This must be called before Vulkan resources are destroyed
			 * because these textures have VMA allocations.
			 */
			void clearDefaultResources () noexcept;

			/**
			 * @brief Returns the default texture cubemap.
			 * @return std::shared_ptr< TextureResource::TextureCubemap >
			 */
			[[nodiscard]]
			const std::shared_ptr< TextureResource::TextureCubemap > &
			getDefaultTextureCubemap () const noexcept
			{
				return m_defaultTextureCubemap;
			}

			/**
			 * @brief Returns the split-sum BRDF LUT (IBL), baked once at boot.
			 * @note The LUT lives in the bindless 2D table at BindlessTextureManager::BRDFLutSlot;
			 * this accessor exists for effects binding it through their own descriptor sets.
			 * @return const std::shared_ptr< IBLTexture > &
			 */
			[[nodiscard]]
			const std::shared_ptr< IBLTexture > &
			brdfLUT () const noexcept
			{
				return m_brdfLUT;
			}

			/**
			 * @brief Returns the IBL baker (persistent — cached environment pipelines).
			 * @warning Only valid after createDefaultResources(); the scene environment IBL
			 * update relies on it at every sky change.
			 * @return Compute::IBLBaker &
			 */
			[[nodiscard]]
			Compute::IBLBaker &
			IBLBaker () noexcept
			{
				return *m_iblBaker;
			}

			/**
			 * @brief Returns the dummy 2D shadow texture.
			 * @note This texture is used for lights without shadow mapping to maintain unified descriptor set layouts.
			 * @return std::shared_ptr< DummyShadowTexture >
			 */
			[[nodiscard]]
			const std::shared_ptr< DummyShadowTexture > &
			getDummyShadowTexture2D () const noexcept
			{
				return m_dummyShadowTexture2D;
			}

			/**
			 * @brief Returns the dummy cubemap shadow texture.
			 * @note This texture is used for point lights without shadow mapping to maintain unified descriptor set layouts.
			 * @return std::shared_ptr< DummyShadowTexture >
			 */
			[[nodiscard]]
			const std::shared_ptr< DummyShadowTexture > &
			getDummyShadowTextureCube () const noexcept
			{
				return m_dummyShadowTextureCube;
			}

			/**
			 * @brief Returns the LTC tables of the GGX BRDF (Graphics::LTCTexture), bound by every line light.
			 * @return const std::shared_ptr< LTCTexture > & Null when their creation failed.
			 */
			[[nodiscard]]
			const std::shared_ptr< LTCTexture > &
			LTCTables () const noexcept
			{
				return m_LTCTables;
			}

			/**
			 * @brief Returns the dummy 2D color projection texture.
			 * @note This texture is used for lights without color projection to maintain unified descriptor set layouts.
			 * @return std::shared_ptr< DummyColorProjectionTexture >
			 */
			[[nodiscard]]
			const std::shared_ptr< DummyColorProjectionTexture > &
			getDummyColorProjectionTexture2D () const noexcept
			{
				return m_dummyColorProjectionTexture2D;
			}

			/**
			 * @brief Returns the dummy cubemap color projection texture.
			 * @note This texture is used for point lights without color projection to maintain unified descriptor set layouts.
			 * @return std::shared_ptr< DummyColorProjectionTexture >
			 */
			[[nodiscard]]
			const std::shared_ptr< DummyColorProjectionTexture > &
			getDummyColorProjectionTextureCube () const noexcept
			{
				return m_dummyColorProjectionTextureCube;
			}

			/**
			 * @brief Finalizes the graphics pipeline creation by replacing it with a similar or create and cache this new one.
			 * @param renderTarget A reference to a render target.
			 * @param program A reference to the program.
			 * @param graphicsPipeline A reference to the graphics pipeline smart pointer.
			 * @return bool
			 */
			[[nodiscard]]
			bool finalizeGraphicsPipeline (const RenderTarget::Abstract & renderTarget, const Saphir::Program & program, std::shared_ptr< Vulkan::GraphicsPipeline > & graphicsPipeline) noexcept;

			/**
			 * @brief Finalizes the graphics pipeline creation using a specific framebuffer (and its render pass)
			 * [Thread-safe].
			 * @note The pipeline cache is locked for the lookup and for the insertion, not while the pipeline is compiled:
			 * when another thread cached the same pipeline meanwhile, the one just compiled is dropped and the cached
			 * one is returned.
			 * @param framebuffer A reference to the framebuffer to use for pipeline finalization.
			 * @param program A reference to the program.
			 * @param graphicsPipeline A reference to the graphics pipeline smart pointer.
			 * @return bool
			 */
			[[nodiscard]]
			bool finalizeGraphicsPipeline (const Vulkan::Framebuffer & framebuffer, const Saphir::Program & program, std::shared_ptr< Vulkan::GraphicsPipeline > & graphicsPipeline) noexcept;

			/**
			 * @brief Returns the post-process framebuffer used for overlay rendering.
			 * @note In windowed mode, returns the swap-chain's post-process framebuffer (single-sample).
			 * In windowless mode, returns the main framebuffer.
			 * @return const Vulkan::Framebuffer *
			 */
			[[nodiscard]]
			const Vulkan::Framebuffer * overlayFramebuffer () const noexcept;

			/**
			 * @brief Finds a cached shader program by its unique key [Thread-safe].
			 * @note This allows early lookup before shader generation to avoid redundant work.
			 * @param programKey The unique key identifying the program configuration.
			 * @return std::shared_ptr< Saphir::Program > The cached program or nullptr if not found.
			 */
			[[nodiscard]]
			std::shared_ptr< Saphir::Program > findCachedProgram (const Saphir::Generator::ProgramKey & programKey) const noexcept;

			/**
			 * @brief Caches a shader program for future reuse [Thread-safe].
			 * @note Two threads may generate the same program: the first one cached stays, the second caller keeps its
			 * own (equivalent) program and gets false.
			 * @param programKey The unique key identifying the program configuration.
			 * @param program The program to cache.
			 * @return bool True if the program was successfully cached.
			 */
			bool cacheProgram (const Saphir::Generator::ProgramKey & programKey, const std::shared_ptr< Saphir::Program > & program) noexcept;

			/**
			 * @brief Returns whether the generation of this program failed before (rememberFailedProgram()): the generator
			 * then refuses it at once, without generating, compiling or tracing again [Thread-safe].
			 * @note A retry asked since the last call (retryFailedPrograms(), any thread) is served here first: the memory
			 * is then empty.
			 * @param programKey The key identifying the program configuration.
			 * @return bool
			 */
			[[nodiscard]]
			bool hasProgramFailed (const Saphir::Generator::ProgramKey & programKey) noexcept;

			/**
			 * @brief Remembers that the generation of this program failed. The program cache only holds the successes: a
			 * failing program was generated, compiled and traced again at every request — at every frame for the final
			 * post-processing pass.
			 * @note [Thread-safe]. The memory lasts as long as the cache (the renderer's life); retryFailedPrograms()
			 * empties it.
			 * @param programKey The key identifying the program configuration.
			 */
			void rememberFailedProgram (const Saphir::Generator::ProgramKey & programKey) noexcept;

			/**
			 * @brief Asks for the failed programs to be forgotten: each one is generated again at its next request
			 * [Thread-safe].
			 * @note The memory is emptied at the next hasProgramFailed(), under the caches' lock. A renderable instance
			 * refused for a render target (RenderableInstance::Abstract::isRefusedForRendering()) compares
			 * failedProgramsRetryCount() and tries again; one marked broken (a structural failure) stays so.
			 * @return size_t The number of failed programs remembered when asked.
			 */
			size_t retryFailedPrograms () noexcept;

			/**
			 * @brief Returns how many times retryFailedPrograms() was asked [Thread-safe].
			 * @note What remembers a failure of its own stores this count with it: a different count later means "try
			 * again".
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			failedProgramsRetryCount () const noexcept
			{
				return m_failedProgramsRetryCount.load(std::memory_order_acquire);
			}

			/**
			 * @brief Notifies that a cached program was reused.
			 * @note This increments the reuse counter for statistics.
			 */
			void
			notifyProgramReused () noexcept
			{
				m_programReusedCount++;
			}

			/**
			 * @brief Returns or creates a sampler.
			 * @note Callable from any thread (the loading threads and the rendering thread do): the cache lookup and
			 * the creation are one critical section. @p setupCreateInfo runs BEFORE that section, outside any lock.
			 * @param identifier A string.
			 * @param setupCreateInfo A function to configure the creation info structure.
			 * @return std::shared_ptr< Vulkan::Sampler >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Sampler > getSampler (std::string_view identifier, const std::function< void (Settings & settings, VkSamplerCreateInfo &) > & setupCreateInfo) noexcept;

			/**
			 * @brief RENDER THREAD. Records the frame capture's copy of the acquired swap-chain image, with the frame's
			 * metadata (Graphics::FrameCapture).
			 * @param scene The scene of the frame, or null.
			 * @param commandBuffer The frame's command buffer, outside any render pass.
			 * @param imageIndex The acquired swap-chain image.
			 * @return bool True when a copy was recorded: the submit must then be confirmed to the capture.
			 */
			bool recordFrameCapture (const Scenes::Scene * scene, const Vulkan::CommandBuffer & commandBuffer, uint32_t imageIndex) noexcept;

			/**
			 * @brief Advances and applies the sub-pixel projection jitter for the frame about to be rendered (TAA).
			 * @note MUST be called on the render thread BEFORE the scene's video memory update (the view
			 * UBO upload must carry the jittered projection) and before any frame recording. Applies a
			 * Halton (2,3) NDC offset to the main view when the active scene's post-process stack
			 * requires jitter; disables it otherwise. No-op without a main render target.
			 * @param scene A pointer to the active scene, or nullptr.
			 */
			void prepareFrameJitter (const Scenes::Scene * scene) noexcept;

			/**
			 * @brief Every 2 seconds, compares each device-local heap's usage with its budget (VK_EXT_memory_budget):
			 * a warning (with the largest allocation groups) when a heap reaches 98 % of it, an info when it comes back
			 * under 90 %.
			 * @note Over budget, the driver pages allocations to system memory: a frame can stall for seconds and an
			 * NVIDIA GPU loses the device (Xid 109, CTX SWITCH TIMEOUT) — JungleRuins, 28.7 GB on 8 GB, 2026-10-04.
			 * Before this check, such a run looked like a GPU hang with nothing in the log.
			 */
			void checkMemoryBudget () noexcept;

			/**
			 * @brief Groups the GPU allocations by heap, kind (buffer / image) and usage flags, largest first.
			 * @note Builds VMA's detailed statistics (every allocation): a few milliseconds on a large scene. On demand
			 * only — the console, and once when a heap first goes over budget.
			 * @param top How many groups to keep.
			 * @return Json::Value An array of {heap, kind, usage, count, MiB, largestMiB}.
			 */
			[[nodiscard]]
			Json::Value gpuAllocationGroups (size_t top) const noexcept;

			/**
			 * @brief Reports the device memory of every loaded texture resource and, per loaded material, its texture
			 * components, distinct textures, bindings and the memory of its distinct images (graphics § 39, the
			 * reference before the texture packing).
			 * @note [MAIN THREAD] (console). Reads only loaded resources: their image and their material components are
			 * published by the loaded status and no longer change. A material's memory counts each distinct image once;
			 * the total counts each image once over the whole report.
			 * @param top How many textures and materials to list, largest first (the totals cover everything).
			 * @return Json::Value An object {textureCount, textureMiB, textures[], materialCount, texturedMaterialCount,
			 * textureComponentCount, bindingCount, materials[]}.
			 */
			[[nodiscard]]
			Json::Value textureMemoryReport (size_t top) const noexcept;

			/**
			 * @brief Moves the animation time to the frame about to be drawn [RENDER THREAD], once per frame.
			 * @param running False when the engine is paused: the time stands still, and the pause never enters it.
			 * @see animationTime()
			 */
			void advanceAnimationTime (bool running) noexcept;

			/**
			 * @brief Returns the time of what moves on the drawing side without any logic: the ocean's waves, the clouds'
			 * boiling, the grain and the flicker of the lens effects [Thread-safe].
			 * @details The wall clock of a RUNNING engine: it stands still during a pause, so a frame drawn meanwhile (a menu
			 * opened, a window restored) shows the scene as it was. One value for a whole frame.
			 * @note ⚠️ It falls behind the wall clock after a stall: one frame adds MaxAnimationAdvance at most.
			 * @note Unreal Engine: the material Time node, unless "Ignore Pause" is set; Unity: _Time when timeScale is 0.
			 * @warning Never for what a camera adapts (the exposure, the focus): it settles during a pause too, on the
			 * frames' own duration (PostProcessor::PushConstants).
			 * @return std::chrono::nanoseconds
			 */
			[[nodiscard]]
			std::chrono::nanoseconds
			animationTime () const noexcept
			{
				return std::chrono::nanoseconds{m_animationTimeNS.load(std::memory_order_relaxed)};
			}

			/**
			 * @brief The most one frame adds to animationTime() (owner decision, 2026-12-27): what moves goes on after a stall from
			 * where it stood, instead of jumping over it. An explosion fired while shaders were built was over before its first picture.
			 * @note Unity: Time.maximumDeltaTime, a third of a second too; Unreal Engine: AWorldSettings::MaxUndilatedFrameTime.
			 */
			static constexpr std::chrono::nanoseconds MaxAnimationAdvance{std::chrono::nanoseconds{std::chrono::seconds{1}} / 3};

			/** @brief The period shaderTime() is folded on. */
			static constexpr std::chrono::hours ShaderTimePeriod{1};

			/**
			 * @brief Returns animationTime() as the seconds a shader reads: the view blocks' 'animationTime', the 'i.time' of
			 * a material written in a file [Thread-safe].
			 * @details Folded on ShaderTimePeriod, with integers: a 32-bit float tells a quarter of a millisecond at 3600 s,
			 * and would lose the frame after a few days of an unfolded clock. What a shader animates with it jumps once an
			 * hour, unless its period divides the hour.
			 * @note The last 122 microseconds of the period round up to the period itself in a float: they answer the last
			 * float below it, so the bound stays open.
			 * @note Unreal Engine: the material Time node with a Period; Unity: _Time, which is not folded and degrades.
			 * @return float In [0, 3600).
			 */
			[[nodiscard]]
			float
			shaderTime () const noexcept
			{
				/* The float just below the period: the one before it in the order of the bits (a positive, finite float). */
				constexpr float Period{std::chrono::duration< float >(ShaderTimePeriod).count()};
				constexpr float LastShaderTime{std::bit_cast< float >(std::bit_cast< uint32_t >(Period) - 1U)};

				static_assert(LastShaderTime < Period, "The last shader time is below the period.");

				return std::min(static_cast< float >(std::chrono::duration< double >(this->animationTime() % ShaderTimePeriod).count()), LastShaderTime);
			}

			/**
			 * @brief Waits for the next frame slot and acquires the swap-chain image it will render to [RENDER THREAD].
			 * @note ⚠️⚠️ Called OUTSIDE the active scene lock (Core::renderingTask()), and that is the point of it:
			 * vkAcquireNextImageKHR waits on the PRESENTATION ENGINE, without any bound but its 60 s timeout. Done
			 * inside the lock (until 2026-09-25) it deadlocked `terrain`: the render thread waited for the compositor
			 * to release an image while holding the scene lock, the main thread — the one pumping the window's
			 * events — waited for that lock in Scenes::Manager::enableScene(), and the logic thread behind the
			 * announced writer; the GPU sat idle (35 W) until the acquisition timed out, 60 s later.
			 * @return bool True when an image is acquired: renderFrame() records it, or abandonFrame() gives it back.
			 * False when the frame drops (the swap-chain is degraded: renderFrame() recreates it, or the acquisition
			 * timed out).
			 */
			bool beginFrame () noexcept;

			/**
			 * @brief Gives back the image beginFrame() acquired when no frame will record it (shutdown requested).
			 */
			void abandonFrame () noexcept;

			/**
			 * @brief Render a new frame for the active scene, into the image beginFrame() acquired.
			 * @note Inside the active scene lock. Without an acquired image it only recreates a degraded swap-chain.
			 * @param scene A reference to the scene smart pointer.
			 * @param overlayManager A reference to the overlay manager.
			 * @param editorManager A pointer to the editor manager, or nullptr when no editor is active. Default nullptr.
			 */
			void renderFrame (const std::shared_ptr< Scenes::Scene > & scene, const Overlay::Manager & overlayManager, const Scenes::Editor::Manager * editorManager = nullptr) noexcept;

			/**
			 * @brief Captures the next presented frames into the captures directory and waits for the files (Graphics::FrameCapture).
			 * @note The copy happens INSIDE each frame, on the acquired swap-chain image, UI overlay included: a
			 * screenshot is exactly what is presented. A screenshot is `<unix seconds>.png`; a temporal capture of N
			 * consecutive frames is `<unix seconds>-<n>.png` plus `<unix seconds>.json` (per-frame metadata).
			 * @warning Never call it from the render thread: it waits for frames the render thread has to produce.
			 * @param frameCount The number of consecutive frames, 1 for a screenshot.
			 * @param temporal True for a temporal capture (numbered files and a JSON), false for a screenshot.
			 * @param timeout The longest wait for the files.
			 * @param triggerFrame With a trigger: the number of frames submitted before it runs (FrameCapture::waitForCompletion()).
			 * @param trigger Optional: run once on the calling thread after triggerFrame frames of the capture.
			 * @return FrameCapture::Result
			 */
			[[nodiscard]]
			FrameCapture::Result captureFrames (uint32_t frameCount, bool temporal, std::chrono::milliseconds timeout, uint32_t triggerFrame = 0, const std::function< void () > & trigger = {}) noexcept;

			/**
			 * @brief Returns a copy of the diagnostics the render thread published for the last rendered frame.
			 * @note ANY THREAD. Composed once per rendered frame (overflow census, tone mapper metering) and copied
			 * out of a mutex: a reader never touches render-thread state. See Graphics/FrameDiagnostics.hpp.
			 * @return FrameDiagnostics
			 */
			[[nodiscard]]
			FrameDiagnostics frameDiagnostics () const noexcept;

			/**
			 * @brief Sets the swap-chain to status degraded in order to force a refresh.
			 * @note Defined out-of-line to keep 'Vulkan/SwapChain.hpp' (and the whole
			 * Window/Framebuffer/CommandBuffer/ViewMatrices chain it drags in) out of this header.
			 */
			void setSwapChainDegraded () const noexcept;

			/**
			 * @brief Makes the main submission of the next rendered frame fail as a refused vkQueueSubmit() (fault
			 * injection, FaultInjection::FrameSubmitFailureArgument): nothing reaches the queue.
			 * @note Main thread (Core::injectRuntimeFailure()); consumed once by the rendering thread (renderFrame()).
			 * Inert in a build without EMERAUDE_FAULT_INJECTION.
			 */
			void
			injectFrameSubmitFailure () noexcept
			{
				m_frameSubmitFailureInjected.store(true, std::memory_order_release);
			}

			/**
			 * @brief Tells the Core that the swap-chain must be recreated.
			 * @note This allows the main thread to be in charge of recreating the swap-chain.
			 * @note Defined out-of-line, see setSwapChainDegraded().
			 * @return bool
			 */
			[[nodiscard]]
			bool isSwapChainDegraded () const noexcept;

			/**
			 * @brief Returns whether a present blocks until a vertical blank (FIFO, FIFO_RELAXED): the present itself
			 * paces the rendering loop at the display rate.
			 * @note Rendering thread (the swap-chain is (re)created there). False without a swap-chain or for a headless
			 * one (nothing is presented).
			 * @return bool
			 */
			[[nodiscard]]
			bool isPresentBlocking () const noexcept;

			/**
			 * @brief Returns whether the renderer gave up recreating the swap-chain (MaxSwapChainRecreationFailures
			 * consecutive failures): nothing can be presented any more, and Core stops the engine (Core::stopOnDeviceLoss()).
			 * @note Thread-safe.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isSwapChainGivenUp () const noexcept
			{
				return m_swapChainGivenUp.load();
			}

			/**
			 * @brief Returns whether the renderer gave up its swap-chain for lack of video memory: an allocation was refused
			 * for it (Vulkan::Device::outOfDeviceMemoryWithin()) within SwapChainVideoMemoryDelay of a failed recreation of
			 * that episode. Core then stops with OutOfVideoMemoryExitCode and tells the user (Core::stopOnVideoMemoryExhaustion()).
			 * @note Thread-safe. Implies isSwapChainGivenUp().
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isSwapChainGivenUpForVideoMemory () const noexcept
			{
				return m_swapChainGivenUpForVideoMemory.load();
			}

			/**
			 * @brief Returns whether the graphics device was lost (Vulkan::Device::isLost()): no frame is rendered any more,
			 * and Core stops the engine (Core::stopOnDeviceLoss()).
			 * @note Thread-safe.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDeviceLost () const noexcept
			{
				return m_device != nullptr && m_device->isLost();
			}

			/**
			 * @brief Requests a graceful shutdown of the renderer.
			 * @note This will signal the renderer to stop producing new frames
			 * and allow any frames in-flight to complete before destruction.
			 */
			void requestShutdown () noexcept;

			/**
			 * @brief Returns whether a shutdown has been requested.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isShutdownRequested () const noexcept
			{
				return m_shutdownRequested;
			}

			/**
			 * @brief Returns whether the software frame rate limiter is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isSoftwareFrameLimiterEnabled () const noexcept
			{
				return m_frameDuration.count() > 0;
			}

			/**
			 * @brief Returns the period of the software frame rate limiter (Core/Video/FrameRateLimit, read once at
			 * initialization).
			 * @return std::chrono::nanoseconds Zero when the limiter is disabled.
			 */
			[[nodiscard]]
			std::chrono::nanoseconds
			frameRateLimitPeriod () const noexcept
			{
				return m_frameDuration;
			}

			[[nodiscard]]
			uint32_t
			pipelineBuiltCount () const noexcept
			{
				return m_pipelineBuiltCount.load(std::memory_order_relaxed);
			}

			[[nodiscard]]
			uint32_t
			pipelineReusedCount () const noexcept
			{
				return m_pipelineReusedCount.load(std::memory_order_relaxed);
			}

			[[nodiscard]]
			uint32_t
			programBuiltCount () const noexcept
			{
				return m_programBuiltCount.load(std::memory_order_relaxed);
			}

			[[nodiscard]]
			uint32_t
			programsReusedCount () const noexcept
			{
				return m_programReusedCount;
			}

		private:

			/** @copydoc EmEn::ServiceInterface::onInitialize() */
			bool onInitialize () noexcept override;

			/**
			 * @brief The initialisation steps of onInitialize().
			 * @note On failure, onInitialize() releases everything created so far (onTerminate()) before returning:
			 * a service whose initialisation failed is never terminated by Core, and its Vulkan objects would
			 * otherwise outlive the device (Ave Robustus II, every initialisation step exits cleanly).
			 * @return bool
			 */
			[[nodiscard]]
			bool initializeRenderingStack () noexcept;

			/**
			 * @brief Loads the driver pipeline cache from disk into the device.
			 * @note The blob is wrapped in an application header (magic, format version, size,
			 * content hash, vendor ID, device ID, driver version, pointer ABI and the device's
			 * pipelineCacheUUID) and every field is checked before a single byte reaches
			 * vkCreatePipelineCache. ⚠️ The specification's "incompatible data is ignored" promise
			 * is gated by valid-usage rules that make corrupt or foreign bytes UNDEFINED
			 * BEHAVIOUR; drivers are known to crash inside vkCreatePipelineCache on such input,
			 * and one such corruption originated INSIDE vkGetPipelineCacheData, which is why a
			 * load marker guards against a blob that killed the previous run.
			 * @note MAIN thread, at initialization: creates the live (empty) cache at once, then hands a
			 * valid blob to m_pipelineCacheRestore (Vulkan::Device::restorePipelineCache()), so the main
			 * thread never waits for the driver to compile the blob. A refused thread start restores it
			 * synchronously.
			 */
			void loadPipelineCache () noexcept;

			/**
			 * @brief Writes the driver pipeline cache to disk.
			 * @note Written to a temporary file then renamed, so a hard kill cannot leave a
			 * truncated blob behind to poison the next launch.
			 */
			void savePipelineCache () const noexcept;

			/** @copydoc EmEn::ServiceInterface::onTerminate() */
			bool onTerminate () noexcept override;

			/** @copydoc EmEn::Base::ObserverTrait::onNotification() */
			[[nodiscard]]
			bool onNotification (const Base::ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept override;

			/** @copydoc EmEn::Console::ControllableTrait::onRegisterToConsole. */
			void onRegisterToConsole () noexcept override;

			/**
			 * @brief Initialize all sub services of the renderer.
			 * @return bool
			 */
			[[nodiscard]]
			bool initializeSubServices () noexcept;

			/**
			 * @brief Refreshes the sky-view table of the scene's physical sky (Renderable::DynamicSkyResource) for this
			 * frame's star and camera, in a submission of its own, AHEAD of every pass that draws the sky.
			 * @note No semaphore: every pass that reads the table is submitted later on the same queue, and the
			 * atmosphere's barriers order them (SkyAtmosphere::recordFrame()). An IMMEDIATE IBL cycle recorded here is
			 * adopted into the scene's bindless set at once (BindlessTextureSet::adoptSkyEnvironment()): the frame whose sky
			 * jumped is lit by the matching IBL.
			 * @param currentFrameScope A writable reference to the current frame scope, the one being rendered.
			 * @param scene A writable reference to the scene (its bindless set).
			 * @param queue A pointer to the graphics queue to use for submissions.
			 */
			void renderSkyAtmosphere (RendererFrameScope & currentFrameScope, Scenes::Scene & scene, const Vulkan::Queue * queue) noexcept;

			/**
			 * @brief Updates every shadow map from the scene.
			 * @param currentFrameScope A writable reference to the current frame scope, the one being rendered.
			 * @param scene A reference to the scene.
			 * @param queue A pointer to the graphics queue to use for submissions.
			 */
			void renderShadowMaps (RendererFrameScope & currentFrameScope, Scenes::Scene & scene, const Vulkan::Queue * queue) const noexcept;

			/**
			 * @brief Updates every dynamic texture2Ds from the scene.
			 * @param currentFrameScope A writable reference to the current frame scope, the one being rendered.
			 * @param scene A reference to the scene.
			 * @param queue A pointer to the graphics queue to use for submissions.
			 */
			void renderRenderToTextures (RendererFrameScope & currentFrameScope, Scenes::Scene & scene, const Vulkan::Queue * queue) const noexcept;

			/**
			 * @brief Renders a frame directly to the swap-chain (no internal target).
			 * @note Used when no post-processing and no MSAA is active.
			 * @param scene A reference to the scene smart pointer.
			 * @param overlayManager A reference to the overlay manager.
			 * @param editorManager A pointer to the editor manager, or nullptr when no editor is active.
			 * @param currentFrameScope A reference to the current frame scope.
			 * @param commandBuffer A reference to the command buffer smart pointer.
			 */
			void renderFrameDirect (const std::shared_ptr< Scenes::Scene > & scene, const Overlay::Manager & overlayManager, const Scenes::Editor::Manager * editorManager, RendererFrameScope & currentFrameScope, const std::shared_ptr< Vulkan::CommandBuffer > & commandBuffer) noexcept;

			/**
			 * @brief Renders a frame through the internal scene render target.
			 * @note Used when post-processing is active (HDR pipeline).
			 * Renders scene to internal target, blits to grab pass, runs effects,
			 * then draws final quad + overlay to swap-chain.
			 * @param scene A reference to the scene smart pointer.
			 * @param overlayManager A reference to the overlay manager.
			 * @param editorManager A pointer to the editor manager, or nullptr when no editor is active.
			 * @param currentFrameScope A reference to the current frame scope.
			 * @param commandBuffer A reference to the command buffer smart pointer.
			 */
			void renderFrameWithInternal (const std::shared_ptr< Scenes::Scene > & scene, const Overlay::Manager & overlayManager, const Scenes::Editor::Manager * editorManager, RendererFrameScope & currentFrameScope, const std::shared_ptr< Vulkan::CommandBuffer > & commandBuffer) noexcept;

			/**
			 * @brief Applies software frame rate limiting if enabled: waits for the frame's ABSOLUTE deadline.
			 * @note The deadline of frame N is recomputed from an origin (origin + N / limit seconds, exact in
			 * nanoseconds), never accumulated, so a late wake-up shortens the next wait instead of adding to every frame.
			 * A frame that ends past its deadline does not wait; a debt above MaximumFrameLimiterDebt periods re-anchors
			 * the origin instead of a burst. Sleeps until one millisecond before the deadline, then yields until it.
			 * On macOS the render thread also runs under the time-constraint policy while the limiter is on
			 * (Core::renderingTask()): every other wait there is coalesced by 4 to 10 ms.
			 * @note Render thread only.
			 */
			void applyFrameRateLimit () noexcept;

			/**
			 * @brief Recreates the internal scene render target on resize.
			 * @return bool
			 */
			[[nodiscard]]
			bool recreateSceneTarget () noexcept;

			/**
			 * @brief Creates or recreates the grab pass so that it matches the image it copies.
			 * @note The grab source is the scene render target when post-processing is active, the
			 * swap chain otherwise. Its FORMAT is what matters: an 8-bit grab clamps an HDR scene
			 * to [0,1] during the blit, and every material sampling the grab then refracts a
			 * saturated image. Call this whenever the scene target or the swap chain changes.
			 * @return bool
			 */
			[[nodiscard]]
			bool refreshGrabPass () noexcept;

			/**
			 * @brief Creates command pools and buffers according to the swap chain image count.
			 * @param imageCount The number of frames for the rendering system.
			 * @return bool
			 */
			bool createRenderingSystem (uint32_t imageCount) noexcept;

			/**
			 * @brief Abandons the swap-chain image acquired by the current frame.
			 * @note Every semaphore already signaled for this frame (the acquisition, plus the
			 * shadow map and render-to-texture submissions that ran before the failure) must be
			 * consumed exactly once, otherwise the next frame reusing them hits
			 * VUID-vkQueueSubmit-pSignalSemaphores-00067. An empty synchronization batch drains
			 * them, then the swap-chain is declared degraded: its recreation destroys the image
			 * this frame acquired but will never present, which no other mechanism can release.
			 * @param currentFrameScope A reference to the frame scope being abandoned.
			 * @param signalFence Set to true when the in-flight fence was reset and therefore
			 * needs the empty batch to signal it back.
			 */
			void discardAcquiredImage (RendererFrameScope & currentFrameScope, bool signalFence) const noexcept;

			/**
			 * @brief Destroys command pools and buffers.
			 */
			void destroyRenderingSystem () noexcept;

			/**
			 * @brief Recreates the base of the rendering system.
			 * @param withSurface Set this parameter to true to recreate the swap-chain and the surface.
			 * @return bool
			 */
			[[nodiscard]]
			bool recreateRenderingSubSystem (bool withSurface) noexcept;

			/**
			 * @brief Retries the recreation of a degraded swap-chain, at most every SwapChainRecreationRetryInterval after
			 * a failure, and gives up after MaxSwapChainRecreationFailures consecutive failures (isSwapChainGivenUp()).
			 * @details A failed recreation used to leave the status UnderConstruction, which nothing retried: the display
			 * froze until the next window event. Now it goes back to Degraded (retried) with a rate-limited log; a
			 * recreation SKIPPED for a 0-px window (minimised) is neither a failure nor a success.
			 * @note Render thread only.
			 */
			void retryDegradedSwapChain () noexcept;

			/**
			 * @brief Opens the scene pass of the internal target again, everything already drawn kept: what is drawn after a copy of the
			 * picture [RENDER THREAD].
			 * @note Makes what was written to the attachments since visible to the draws which follow: the pass itself carries no
			 * dependency (SceneRenderTarget::resumeFramebuffer()).
			 * @pre Outside any render pass, every attachment in its attachment layout.
			 * @param commandBuffer A reference to the command buffer.
			 * @param clearValues One value per attachment. Not read, but owed.
			 */
			void resumeScenePass (const Vulkan::CommandBuffer & commandBuffer, std::span< const VkClearValue > clearValues) const noexcept;

			/**
			 * @brief Marks the frame's temporal-history invalidations reactive in the scene pass (Scenes::
			 * SceneInstanceTransforms::invalidateTemporalHistory()): each world box, projected with the current view, its
			 * screen rectangle cleared to 1 in the reactive mask, so the TAA replaces its history there for one frame.
			 * @note Render thread, inside the scene render pass, after the last draw. A box partly behind the eye marks the
			 * whole target.
			 * @param scene A reference to the scene.
			 * @param commandBuffer A reference to the command buffer recording the scene pass.
			 */
			void markInvalidTemporalHistory (const Scenes::Scene & scene, const Vulkan::CommandBuffer & commandBuffer) const noexcept;

			/**
			 * @brief Records the air in front of the blended sprites of the frame, outside any render pass, before the scene pass [RENDER THREAD].
			 * @pre The render lists of the scene are the ones of the frame.
			 * @param scene A reference to the scene.
			 * @param commandBuffer A reference to the command buffer.
			 * @return bool Whether the sprites take their own air on this frame: the chain must then lay the one of the surfaces on the surfaces alone.
			 */
			[[nodiscard]]
			bool recordAirGrid (const Scenes::Scene & scene, const Vulkan::CommandBuffer & commandBuffer) noexcept;

			PrimaryServices & m_primaryServices;
			Resources::Manager & m_resourcesManager;
			Vulkan::Instance & m_vulkanInstance;
			Window & m_window;
			std::shared_ptr< Vulkan::Device > m_device;
			/* NOTE: Fixed graphics queue used for ALL frame rendering.
			 * Shadow map semaphores are binary and shared across frame scopes (they belong
			 * to render targets, not frames). With triple buffering, up to 3 frames can be
			 * in-flight simultaneously. If each frame used a different queue (round-robin),
			 * concurrent signal/wait operations on the same binary semaphore across independent
			 * queues would cause undefined behavior (double-signal on an already-signaled semaphore).
			 * A single queue serializes all submissions in FIFO order, ensuring binary semaphore
			 * state transitions are always correct. This has no meaningful performance impact since
			 * queues from the same family share the same GPU execution units. */
			Vulkan::Queue * m_graphicsQueue{nullptr};
			Vulkan::TransferManager m_transferManager;
			Vulkan::LayoutManager m_layoutManager;
			Saphir::ShaderManager m_shaderManager;
			SharedUBOManager m_sharedUBOManager;
			BindlessTextureManager m_bindlessTextureManager;
			VertexBufferFormatManager m_vertexBufferFormatManager;
			TextureCompressor m_textureCompressor;
			/* NOTE: Declared AFTER the compressor: it binds a reference to it. */
			TextureCache m_textureCache{m_primaryServices, m_textureCompressor};
			PostProcessor m_postProcessor{m_primaryServices, m_resourcesManager};
			/** @brief The files of the materials written in GLSL, read again while they are drawn. */
			Material::ShaderReloader m_shaderMaterialReloader{m_shaderManager};
			/** @brief The session's ray tracing (the structure builder, the set layout and per-frame sets, the skinned
			 * geometry processor, the irradiance probe volume): a sub-service started only when the device traces and
			 * the lighting lane may need it. */
			RayTracing m_rayTracing{*this};
			/** @brief The outline of the scene's highlighted entities (internal-target frames). */
			SelectionOutline m_selectionOutline{*this};
			/** @brief The deferred resolve of the unshadowed punctual lights (internal-target frames with a G-buffer). */
			DeferredLightResolve m_deferredLightResolve{*this};
			/** @brief The air in front of the blended sprites (internal-target frames). */
			AirGrid m_airGrid{*this};
			/** @brief The paths in debug mode, always on top after the tone mapping (internal-target frames). */
			PathDebugOverlay m_pathDebugOverlay{*this};
			ExternalInput m_externalInput{m_primaryServices};
			Recorder m_recorder{m_primaryServices, *this};
			std::vector< ServiceInterface * > m_subServicesEnabled;
			std::shared_ptr< Vulkan::DescriptorPool > m_descriptorPool;
			std::shared_ptr< Vulkan::SwapChain > m_swapChain;
			std::shared_ptr< SceneRenderTarget > m_sceneTarget;
			Vulkan::DeferredDestructor m_deferredDestructor;
			Base::StaticVector< RendererFrameScope, MaxFramesInFlight > m_rendererFrameScope;
			/* The sky-view submission of each frame in flight (renderSkyAtmosphere()), from that frame's command pool. */
			std::array< std::shared_ptr< Vulkan::CommandBuffer >, 5 > m_skyCommandBuffers;
			/* The atmosphere each frame in flight recorded: kept alive until that frame's slot is reused (its fence
			 * waited), so a background swapped meanwhile never frees tables the GPU still writes or reads. */
			std::array< std::shared_ptr< SkyAtmosphere >, 5 > m_skyAtmospheresInFlight;
			/* The star field each frame in flight recorded with its atmosphere (an empty catalogue: none), its catalogue
			 * kept alive the same way. */
			std::array< SkyStarField, 5 > m_skyStarFieldsInFlight;
			/** @brief Semaphores signaled by the frame submission and waited on by
			 * vkQueuePresentKHR(), indexed by ACQUIRED SWAP-CHAIN IMAGE INDEX — never by frame
			 * index. A binary semaphore cannot be re-signaled while an operation still waits on
			 * it, and no fence ever observes the completion of a present: the only proof that a
			 * present released its semaphore is the re-acquisition of the image it presented.
			 * vkAcquireNextImageKHR() returns indices in an arbitrary order (MAILBOX notably),
			 * so a per-frame-index semaphore is re-signaled while the present of another image
			 * still waits on it — VUID-vkQueueSubmit-pSignalSemaphores-00067.
			 * These live with the rendering system and NOT with the swap-chain frames on purpose:
			 * they must survive swap-chain recreation, because vkDeviceWaitIdle() does not retire
			 * pending present operations, so destroying them on resize would be a
			 * destruction-while-in-use. Sized by swap-chain image count in
			 * createRenderingSystem(). */
			Base::StaticVector< std::unique_ptr< Vulkan::Sync::Semaphore >, 5 > m_presentSemaphores;
			/** @brief Lens-effect snapshots retained per frame in flight (renderer side of the
			 * camera's copy-on-write publication contract): the snapshot recorded into frame slot
			 * N stays referenced until slot N is reused — its fence has passed by then — so a
			 * lens effect removed from the camera can never be destroyed while an in-flight
			 * command buffer still references its pipeline. Indexed by currentFrameIndex(). */
			std::array< std::shared_ptr< const DirectEffectList >, 5 > m_lensEffectsSnapshots{};
			/** @brief Guards the three caches the Saphir generators reach, and the retry count served: the rendering
			 * thread, the main thread and a scene-building thread run generators (see the class documentation). */
			mutable Base::Mutex m_programCachesAccess;
			std::unordered_map< Saphir::Generator::ProgramKey, std::shared_ptr< Saphir::Program > > m_programs EMEN_GUARDED_BY(m_programCachesAccess);
			/** @brief The keys of the programs whose generation failed (rememberFailedProgram()), emptied with
			 * 'm_programs' and by a served retryFailedPrograms(). */
			std::unordered_set< Saphir::Generator::ProgramKey > m_failedPrograms EMEN_GUARDED_BY(m_programCachesAccess);
			std::unordered_map< Base::ExactKey, std::shared_ptr< Vulkan::GraphicsPipeline > > m_graphicsPipelines EMEN_GUARDED_BY(m_programCachesAccess);
			/* NOTE: Keyed by the EXACT CREATE-INFO CONTENT (every field, Base::ExactKey), not by the identifier passed
			 * to getSampler() — see the ⚠️ block there. The identifier is a debug label only. */
			Base::Mutex m_samplersAccess; ///< Guards m_samplers (the loading threads and the rendering thread look up and create).
			std::unordered_map< Base::ExactKey, std::shared_ptr< Vulkan::Sampler > > m_samplers EMEN_GUARDED_BY(m_samplersAccess);
			Base::Time::Statistics::RealTime< std::chrono::high_resolution_clock > m_statistics{30};
			/* Layout: [0]=color, [1]=normals, [2]=materialProperties, [3]=albedo, [4]=velocity, [5]=depth, [6]=reactive
			 * (appended last so the depth keeps its index). The scene target picks its own subset, in attachment order
			 * (SceneRenderTarget::clearValues()). */
			std::array< VkClearValue, 7 > m_clearColors{
				VkClearValue{},
				VkClearValue{},
				VkClearValue{.color = {.float32 = {0.0F, 1.0F, 240.0F / 255.0F, 1.0F}}},
				VkClearValue{},
				VkClearValue{},
				VkClearValue{},
				VkClearValue{}
			};
			/* Clear values for render targets without the MRT attachments (swap chain).
			 * Layout: [0]=color, [1]=depth/stencil (vs m_clearColors above). */
			std::array< VkClearValue, 2 > m_swapChainClearColors{};
			/* NOTE: Shadow maps only have a depth attachment at index 0, so they need
			 * separate clear values at index 0 (not index 1 like main render), and their own depth convention. */
			std::array< VkClearValue, 1 > m_shadowMapClearValues{
				VkClearValue{
					.depthStencil = {
						.depth = farPlaneDepth(ShadowMapDepthConvention),
						.stencil = 0
					}
				}
			};
			uint32_t m_currentFrameIndex{0};
			/** @brief The swap-chain image beginFrame() acquired, for renderFrame() (render thread only). */
			std::optional< uint32_t > m_acquiredImageIndex;
			/** @brief Position in the Halton (2,3) projection jitter sequence (TAA), advanced once per rendered frame. */
			uint32_t m_temporalJitterIndex{0};
			const uint64_t m_timeout{std::chrono::duration_cast< std::chrono::nanoseconds >(std::chrono::milliseconds(60'000)).count()};
			/** @brief animationTime(): an integer sum, which never drifts. Written by the render thread (advanceAnimationTime()). */
			std::atomic< std::chrono::nanoseconds::rep > m_animationTimeNS{0};
			/** @brief When the previous frame of a running engine began, none after a pause (render thread only). */
			std::optional< std::chrono::steady_clock::time_point > m_previousRunningFrame;
			/** @brief The frame rate limiter's origin: deadline N = origin + N periods (render thread only). */
			std::chrono::steady_clock::time_point m_frameLimiterOrigin;
			std::chrono::steady_clock::time_point m_lastMemoryBudgetCheck;
			/** @brief One bit per heap reported over budget, so each crossing is traced once. */
			uint64_t m_overBudgetHeaps{0};
			std::chrono::nanoseconds m_frameDuration{0}; // 0 = frame limiter disabled
			uint32_t m_frameRateLimit{0}; // 0 = disabled, otherwise FPS target
			/** @brief The frames limited since m_frameLimiterOrigin (render thread only). */
			uint64_t m_framesSinceLimiterOrigin{0};
			/** @brief Monotonic rendered-frame counter feeding the skinning frame cursor (render thread only). */
			uint64_t m_skinningFrameCursor{0};
			std::atomic< uint32_t > m_pipelineBuiltCount{0};
			std::atomic< uint32_t > m_pipelineReusedCount{0};
			std::atomic< uint32_t > m_programBuiltCount{0};
			uint32_t m_programReusedCount{0};
			std::shared_ptr< TextureResource::TextureCubemap > m_defaultTextureCubemap;
			std::shared_ptr< DummyShadowTexture > m_dummyShadowTexture2D;
			std::shared_ptr< DummyShadowTexture > m_dummyShadowTextureCube;
			std::shared_ptr< LTCTexture > m_LTCTables;
			std::shared_ptr< DummyColorProjectionTexture > m_dummyColorProjectionTexture2D;
			std::shared_ptr< DummyColorProjectionTexture > m_dummyColorProjectionTextureCube;
			std::shared_ptr< IBLTexture > m_brdfLUT;
			std::unique_ptr< Compute::IBLBaker > m_iblBaker;
			std::unique_ptr< GrabPass > m_grabPass;
			/** @brief MDI batch builder for GPU-driven opaque rendering. */
			std::unique_ptr< MDI::BatchBuilder > m_MDIBatchBuilder;
			/** @brief Per-pass GPU timing service (timestamp queries). Null when disabled. */
			std::unique_ptr< Vulkan::GPUProfiler > m_GPUProfiler;
			FrameCapture m_frameCapture;
			/** @brief Guards m_frameDiagnostics (the render thread publishes once per frame, the console reads). */
			mutable Base::Mutex m_frameDiagnosticsAccess;
			/** @brief The diagnostics of the last rendered frame (see publishFrameDiagnostics()). */
			FrameDiagnostics m_frameDiagnostics EMEN_GUARDED_BY(m_frameDiagnosticsAccess);
			/** @brief Frames recorded by renderFrame() since the start: the frame serial of a capture's metadata. */
			uint64_t m_renderedFrameSerial{0};
			/** @brief The asynchronous restore of the stored pipeline cache (loadPipelineCache()). Its job captures
			 * values only (the device, the blob, the marker path): no member of this renderer is read by it. Joined
			 * by onTerminate() before the save, and by its own destructor (an initialization that failed after the
			 * start). Not interruptible: vkCreatePipelineCache has no cancellation, a shutdown waits for it. */
			Base::Thread m_pipelineCacheRestore;
			bool m_debugMode{false};
			bool m_windowLess{false};
			bool m_depthReadbackEnabled{false};
			/** @brief Settings: cut the frame around the translucent pass so a glass transmits the indirect diffuse (see EffectSlot::isPreTranslucencySlot). An A/B switch, default true. */
			bool m_cutFrameAroundTranslucency{true};
			/** @brief Settings: resolve the unshadowed punctual lights deferred (DeferredLightResolve). An A/B switch, default true. */
			std::atomic< bool > m_deferredPunctualLightsEnabled{true};
			/** @brief Settings: resolve the directional lights deferred, with their shadows (DeferredLightResolve). An A/B switch, default true. */
			std::atomic< bool > m_deferredDirectionalLightsEnabled{true};
			/** @brief Settings: the forced pre-exposure, 0 = automatic (setPreExposureOverride()). */
			std::atomic< float > m_preExposureOverride{0.0F};
			/** @brief The forced perceptual quality factor, below 0 = the motion decides (setPerceptualQualityFactorOverride()). */
			std::atomic< float > m_perceptualQualityFactorOverride{-1.0F};
			/* The pre-exposure (latchPreExposure()), render thread only: the frame's value and the quantised metered
			 * value the hysteresis holds (0 = none yet). A history rescales by the ratio of the frame's value to the one
			 * it was written at, which it stores itself (TAA, GIDenoiser). */
			float m_preExposure{1.0F};
			float m_quantisedPreExposure{0.0F};
			/* The temporal discontinuity (latchTemporalDiscontinuity()), render thread only: the scene and the epoch of the
			 * previous frame, the frames the mark still holds, and the sky's immediate cycle of this frame
			 * (renderSkyAtmosphere()). */
			std::weak_ptr< Scenes::Scene > m_temporalDiscontinuityScene;
			uint64_t m_temporalDiscontinuityEpoch{0};
			uint32_t m_temporalDiscontinuityFramesLeft{0};
			PerceptualQualityFactor m_perceptualQualityFactor; ///< Render thread only.
			bool m_frameServesCapture{false}; ///< Whether a capture was armed when the frame began (renderFrame()). Render thread only.
			std::chrono::steady_clock::time_point m_perceptualQualityFactorTime; ///< When m_perceptualQualityFactor was last moved on. Render thread only.
			bool m_frameSkyImmediateCycle{false};
			/* The swap-chain recreation retries (retryDegradedSwapChain()): render thread only, except the given-up flag
			 * read by the main loop. */
			std::chrono::steady_clock::time_point m_lastSwapChainRecreationFailure;
			uint32_t m_swapChainRecreationFailures{0};
			std::atomic_bool m_swapChainGivenUpForVideoMemory{false};
			std::atomic_bool m_swapChainGivenUp{false};
			/* injectFrameSubmitFailure(): set by the main thread, consumed by the rendering thread. */
			std::atomic_bool m_frameSubmitFailureInjected{false};
			/** @brief The size of 'm_failedPrograms', readable from any thread (retryFailedPrograms()). */
			std::atomic< size_t > m_failedProgramCount{0};
			/** @brief How many times retryFailedPrograms() was asked, from any thread. */
			std::atomic< uint32_t > m_failedProgramsRetryCount{0};
			/** @brief The retry count 'm_failedPrograms' was last emptied for (hasProgramFailed()). */
			uint32_t m_failedProgramsRetryServed EMEN_GUARDED_BY(m_programCachesAccess) {0};
			/** @brief Whether the failure of the final post-processing pass was traced already (render thread; a success
			 * re-arms it): the pass is asked at every frame. */
			bool m_directPostProcessFailureTraced{false};
			/* What the display and lens effects read beside the image, as the scene target was made for. */
			FinalPassRequirements m_finalPassRequirements;
			/* A failed recreation of the current episode followed an allocation refused for lack of video memory. */
			bool m_swapChainFailingForVideoMemory{false};
			/** @brief Settings: may the ACTIVE CAMERA materialize its depth of field / motion blur?
			 * @note A user-level refusal of two expensive, intrusive photographic effects. It
			 * OVERRIDES the camera, which only ever requests them. */
			bool m_depthOfFieldAllowed{true};
			/**
			 * @brief Uploads every material registered by requestMaterialVideoMemoryUpdate() since the last frame, into the
			 * uniform block region of the current frame in flight (Material::Interface::updateVideoMemory()).
			 * @note Render thread, once per frame, after the fence of m_currentFrameIndex, right before the scene uploads its
			 * own buffers.
			 */
			void flushMaterialVideoMemoryUpdates () noexcept;

			/**
			 * @brief Publishes the vertex data every geometry registered by requestGeometryVideoMemoryUpdate() has staged since the last frame.
			 * @note Render thread, same region as flushMaterialVideoMemoryUpdates().
			 */
			void flushGeometryVideoMemoryUpdates () noexcept;

			/**
			 * @brief Updates the surface of every geometry registered by registerSurfaceGeometry() for the
			 * frame being prepared, from the MAIN camera of that frame.
			 * @note Render thread, right after flushGeometryVideoMemoryUpdates() and before the scene's
			 * uploads and the shadow maps — every pass of the frame then reads the updated surface.
			 * @param readStateIndex The render state index the frame latched (Scenes::Scene::frameReadStateIndex()).
			 */
			void updateSurfaceGeometries (uint32_t readStateIndex) noexcept;

			/**
			 * @brief RENDER THREAD. Returns the view of the frame being rendered for a scene: the main render target's view
			 * matrices at the render state that scene latched for this frame (Scenes::Scene::beginRenderFrame()).
			 * @note The truth is the scene's latch, and this reads it: whoever needs the frame's view makes one here, at any
			 * point of the frame, and gets the same one. The renderer keeps NO copy of the state index — it kept one
			 * (m_currentReadStateIndex), written in the middle of the frame: what ran before that line read the previous
			 * frame's (the cloud shadow map), and the direct path without post-processing never wrote it.
			 * @pre A frame is being rendered (renderFrame(), past the acquired image): the swap-chain exists.
			 * @param scene A reference to the scene the frame renders.
			 * @return FrameView
			 */
			[[nodiscard]]
			FrameView frameView (const Scenes::Scene & scene) const noexcept;

			/**
			 * @brief RENDER THREAD. Composes the frame's diagnostics and publishes them to the renderer's board and to
			 * the scene's post-process stack (Core.SceneManagerService.PostProcess.getStatus() prints them).
			 * @note Once per rendered frame, after the frame's recording and inside the frame scope: the tone mapper's
			 * metering is render-thread state (Effects::Camera::ToneMapping, meteredLuminance()).
			 * @param scene The scene of the frame, or null.
			 */
			void publishFrameDiagnostics (Scenes::Scene * scene) noexcept;

			/**
			 * @brief RENDER THREAD. Latches the frame's pre-exposure E_pre.
			 * @note Once per frame, after the camera sync and the scene-target block, before the rendering strategy:
			 * every input is final there. Manual exposure: E_pre is the camera's APEX exposure, exact. Auto exposure:
			 * the metered exposure quantised to a whole stop, moved only when it drifts more than one stop away
			 * (hysteresis), so a ratio is an exact power of two and a step is rare. The override wins over both;
			 * 1 whenever no tone mapper runs.
			 * ⚠️ Recomputed every frame from the metered value: E_pre is never accumulated (`E *= r`).
			 * @param scene The scene of the frame, or null.
			 */
			void latchPreExposure (const Scenes::Scene * scene) noexcept;

			/**
			 * @brief RENDER THREAD. Decides whether a temporal discontinuity marks the frame (owner decision 2026-11-03,
			 * graphics doc 13-12 § 43) and hands it to the post-processor (FrameContext::temporalDiscontinuity):
			 * the scene's epoch of the latched slot differs from the previous frame's (Scenes::Scene::temporalDiscontinuityEpoch()),
			 * the scene changed, or the sky recorded an immediate cycle this frame (renderSkyAtmosphere()). The mark holds
			 * TemporalDiscontinuityFrames frames from the last raise. After renderSkyAtmosphere(), before the chain.
			 * @param scene The scene of the frame, or null (nothing marked).
			 */
			void latchTemporalDiscontinuity (const std::shared_ptr< Scenes::Scene > & scene) noexcept;

			/**
			 * @brief RENDER THREAD. Returns whether a scene is the one of the previous frame, until latchTemporalDiscontinuity()
			 * takes this frame's.
			 * @param scene The scene of the frame.
			 * @return bool
			 */
			[[nodiscard]]
			bool isPreviousFrameScene (const std::shared_ptr< Scenes::Scene > & scene) const noexcept;

			/**
			 * @brief RENDER THREAD, once per frame, after Scenes::Scene::beginRenderFrame() and before the FIRST pass, shadow maps
			 * and probes included: moves the perceptual quality factor of the main view on by one frame (PerceptualQualityFactor) and hands it to that
			 * view, where every algorithm reads it. One number for the whole image.
			 * @note Full detail at once at a camera cut or in another scene, and for the frames someone keeps: a capture, a
			 * recording.
			 * @note It first latches the VIEW's continuity for the frame (ViewMatricesInterface::latchFrameHistory(),
			 * 2026-11-22): a camera cut or another scene makes the previous matrices the frame's own and tells the
			 * temporal integrators, through FrameView::frameHistoryContinues(), to drop their history.
			 * @param scene The scene of the frame.
			 */
			void latchPerceptualQualityFactor (const std::shared_ptr< Scenes::Scene > & scene) noexcept;

			Base::Mutex m_materialUpdatesAccess; ///< Guards m_pendingMaterialUpdates (logic/loading threads register, the render thread flushes).
			std::vector< std::weak_ptr< Material::Interface > > m_pendingMaterialUpdates EMEN_GUARDED_BY(m_materialUpdatesAccess); ///< Materials that changed a dynamic property since the last flush.
			Base::Mutex m_geometryUpdatesAccess; ///< Guards m_pendingGeometryUpdates (worker threads register, the render thread flushes).
			std::vector< std::weak_ptr< Geometry::Interface > > m_pendingGeometryUpdates EMEN_GUARDED_BY(m_geometryUpdatesAccess); ///< Geometries that staged new vertex data since the last flush.
			Base::Mutex m_surfaceGeometriesAccess; ///< Guards m_surfaceGeometries (loading threads register, the render thread updates).
			std::vector< std::weak_ptr< Geometry::Interface > > m_surfaceGeometries EMEN_GUARDED_BY(m_surfaceGeometriesAccess); ///< Geometries whose surface follows the camera every frame.
			bool m_motionBlurAllowed{false};
			/* The four switches below are written by another thread than the one that reads them at every frame — the main
			 * thread (the console), a scene being built (the tangent-space display, the grab
			 * pass forced on) against the rendering thread: atomics, relaxed (each a switch on its own). */
			std::atomic< bool > m_shadowMapsEnabled{true};
			std::atomic< bool > m_renderToTexturesEnabled{true};
			std::atomic< bool > m_TBNSpaceRenderingEnabled{false};
			std::atomic< bool > m_grabPassEnabled{false};
			bool m_shutdownRequested{false};
			bool m_MDIEnabled{false};
			/* Decided once per recorded frame: the post-processor master switch AND actual work
			 * to run (a non-empty scene chain or a camera carrying lens effects). Keeping the two
			 * apart is what lets the switch default to ON without putting an effect-less scene
			 * on the scene-target path — the composite it would run is a pure copy. */
			bool m_postProcessingActive{false};
	};
}
