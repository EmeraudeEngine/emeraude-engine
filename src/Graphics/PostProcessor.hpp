/*
 * src/Graphics/PostProcessor.hpp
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
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <vector>

/* Local inclusions for inheritances. */
#include "ServiceInterface.hpp"

/* Local inclusions for usages. */
#include "DirectPostProcessEffect.hpp"
#include "Graphics/ShaderParameter.hpp"
#include "MergedPostProcessEffect.hpp"
#include "ShaderEffectResource.hpp"
#include "StaticVector.hpp"

namespace EmEn
{
	class PrimaryServices;

	namespace Base
	{
		class TaskGroup;
	}

	namespace Vulkan
	{
		class CommandBuffer;
		class DescriptorSet;
		class Framebuffer;
		class UniformBufferObject;
		class DescriptorSetLayout;
		class LayoutManager;
	}

	namespace Scenes
	{
		class AtmosphericMedium;
		class MediumVolumeSet;
		class LightSet;
		class SeaLevelInterface;

		namespace Component
		{
			class Camera;
		}
	}

	namespace Graphics
	{
		class CombinePass;
		class DenoisePass;
		class FrameView;
		class GrabPass;
		class IntermediateRenderTarget;
		class OverflowCensus;
		class PostProcessStack;
		class Renderer;
		class SceneRenderTarget;
		class ShaderEffect;

		namespace Geometry
		{
			class IndexedVertexResource;
		}

		namespace RenderTarget
		{
			class Abstract;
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
}

namespace EmEn::Vulkan
{
	class TextureInterface;
}

namespace EmEn::Graphics
{
	/**
	 * @brief Which part of the indirect effect chain a call executes.
	 * @note ⚠️ The frame is cut in two around the TranslucentGB pass when it contains grab-pass
	 * objects AND the stack holds an enabled pre-translucency effect (EffectSlot::
	 * isPreTranslucencySlot). The pre-translucency half composites its result back INTO the scene
	 * colour, so the material grab pass carries the indirect diffuse and a glass transmits it; the
	 * post-translucency half is the chain as it always ran. A frame with nothing to cut runs
	 * `Whole`, exactly as before.
	 */
	enum class ChainPhase : uint8_t
	{
		/** @brief Every effect, one pass, the output feeds the final composite. */
		Whole,
		/** @brief Only the pre-translucency slots; the output is written back into the scene colour. */
		PreTranslucency,
		/** @brief Every other slot; the output feeds the final composite. */
		PostTranslucency
	};
	/**
	 * @brief The post-processor service — a pure GPU executor for fullscreen effects.
	 * @note Effects are owned by Scene (PostProcessStack for multi-pass) and Camera
	 * (lensEffects for single-pass). The PostProcessor only executes them.
	 * @extends EmEn::ServiceInterface The post-processor is a renderer sub-service.
	 */
	class EMEN_API PostProcessor final : public ServiceInterface
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"PostProcessorService"};

			/* GLSL variables. */
			static constexpr auto Fragment{"em_Fragment"};

			/** @brief The binding of the merged effects' values in the final pass's descriptor set. */
			static constexpr uint32_t EffectValuesBinding{4};

			/** @brief The bindings an effect written in a file can read: the depth, the normals, the view (ViewReconstructionGLSL). */
			static constexpr uint32_t DepthBinding{1};
			static constexpr uint32_t NormalsBinding{2};
			static constexpr uint32_t ViewBinding{5};

			/** @brief The most display and lens effects drawn in one image. */
			static constexpr uint32_t MaxMergedEffects{32};

			/**
			 * @brief Push constants matching the GLSL pcPostProcessing layout.
			 */
			struct EMEN_API PushConstants
			{
				float frameWidth;
				float frameHeight;
				float time;
				/** @brief Duration of the previous RENDERED frame, in seconds. Single source of
				 * truth for the whole chain: the velocity G-buffer holds a PER-FRAME delta, so any
				 * effect converting it to a physical duration (the motion blur shutter angle) needs
				 * the same number. Clamped to a sane range, so a hitch or the first frame cannot
				 * produce an absurd exposure. Zero on the direct (lens) chain, which has no
				 * temporal consumer. */
				float deltaTime;
			};

			/* Construction & configuration. */

			/**
			 * @brief Constructs the post-processor service.
			 * @param primaryServices A reference to the primary services.
			 * @param resourcesManager A reference to the resource manager.
			 */
			PostProcessor (PrimaryServices & primaryServices, Resources::Manager & resourcesManager) noexcept;

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			PostProcessor (const PostProcessor & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			PostProcessor (PostProcessor && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return PostProcessor &
			 */
			PostProcessor & operator= (const PostProcessor & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return PostProcessor &
			 */
			PostProcessor & operator= (PostProcessor && copy) noexcept = delete;

			/**
			 * @brief Destructs the post-processor service.
			 * @note Declared here and defined out-of-line (not implicit): the class is exported
			 * (EMEN_API), which forces MSVC to instantiate the destructor at the class definition
			 * point in every TU. It destroys a std::unique_ptr< GrabPass > held by pointer to a
			 * forward-declared (incomplete) type, so the deleter needs the complete type — only
			 * visible in PostProcessor.cpp. See docs/windows-export-api.md § "exported pimpl".
			 */
			~PostProcessor () override;

			/**
			 * @brief Configures the post-processor over a render-target with explicit requirements.
			 * @param renderTarget A reference to a render-target.
			 * @param requiresHDR Whether the scene effects require HDR.
			 * @param requiresDepth Whether the scene effects require depth.
			 * @param requiresNormals Whether the scene effects require normals.
			 * @param requiresMaterialProperties Whether the scene effects require material properties.
			 * @param requiresAlbedo Whether the scene effects require albedo.
			 * @param requiresVelocity Whether the scene effects require the velocity.
			 * @param requiresSpriteLight Whether the scene effects require the light of the blended sprites apart.
			 * @return bool
			 */
			[[nodiscard]]
			bool configure (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, bool requiresHDR, bool requiresDepth, bool requiresNormals, bool requiresMaterialProperties, bool requiresAlbedo, bool requiresVelocity, bool requiresSpriteLight) noexcept;

			/* Shared state. */

			/**
			 * @brief Enables or disables the post-processor.
			 * @note Renderer-level master switch, enabled by default. Turning it off forces the
			 * direct rendering path whatever the scene and the camera ask for; turning it on
			 * only ALLOWS post-processing — the renderer still skips the whole path when there
			 * is no effect to run.
			 * @warning ⚠️ NOT a user's "no effect" switch: the direct path has no scene target,
			 * hence no exposure and no tone mapping, and shows a photometric frame as a raw
			 * luminance clipped to white. For that A/B use PostProcessStack::bypassSceneEffects(),
			 * which keeps the sensor (projet-alpha's KeyPad4 since 2026-09-26).
			 * @param state The desired enabled state.
			 */
			void
			enable (bool state) noexcept
			{
				/* Any thread (a console command): the render thread reads it at its next frame. */
				m_enabled.store(state, std::memory_order_release);
			}

			/**
			 * @brief Returns whether the post-processor is enabled and ready to render.
			 * @note All cancellation conditions are centralized here for simplicity.
			 * @warning This is the PERMISSION, not the verdict: it says nothing about the active
			 * scene having any effect to run. Inside the renderer, use m_postProcessingActive
			 * (Renderer::needsInternalTarget()) — a scene with an empty chain must stay on the
			 * direct path rather than pay a composite that copies pixels for nothing.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isEnabled () const noexcept
			{
				return m_enabled.load(std::memory_order_acquire) && this->usable();
			}

			/* Cached requirements — stored from configure(). */

			/**
			 * @brief Returns the cached HDR requirement.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			cachedRequiresHDR () const noexcept
			{
				return m_cachedRequiresHDR;
			}

			/**
			 * @brief Returns the cached depth requirement.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			cachedRequiresDepth () const noexcept
			{
				return m_cachedRequiresDepth;
			}

			/**
			 * @brief Returns the cached normals requirement.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			cachedRequiresNormals () const noexcept
			{
				return m_cachedRequiresNormals;
			}

			/**
			 * @brief Returns the cached material properties requirement.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			cachedRequiresMaterialProperties () const noexcept
			{
				return m_cachedRequiresMaterialProperties;
			}

			/**
			 * @brief Returns the cached albedo requirement.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			cachedRequiresAlbedo () const noexcept
			{
				return m_cachedRequiresAlbedo;
			}

			/**
			 * @brief Returns the cached velocity requirement (motion vectors).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			cachedRequiresVelocity () const noexcept
			{
				return m_cachedRequiresVelocity;
			}

			/**
			 * @brief Returns the cached requirement for the light of the blended sprites apart.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			cachedRequiresSpriteLight () const noexcept
			{
				return m_cachedRequiresSpriteLight;
			}

			/**
			 * @brief Returns whether the scene target as it is configured gives a stack everything its effects read.
			 * @note An effect which joins a running chain and reads nothing new needs no new target: making one again also makes the grab,
			 * combine and denoise passes again, 30 ms in the frame of the first explosion of a scene (RTX 3070 Ti, 2026-12-26).
			 * @param stack A reference to the stack.
			 * @return bool
			 */
			[[nodiscard]]
			bool servesRequirements (const PostProcessStack & stack) const noexcept;

			/**
			 * @brief Returns the post-process grab pass: this frame's copies of the scene attachments (colour, depth,
			 * G-buffer), left in SHADER_READ_ONLY_OPTIMAL by recordBlit(). nullptr before configure().
			 * @note Read by Graphics::SelectionOutline for the scene depth it compares the selection's with.
			 * @return const GrabPass *
			 */
			[[nodiscard]]
			const GrabPass *
			grabPass () const noexcept
			{
				return m_grabPass.get();
			}

			/**
			 * @brief Updates the cached requirements without reconfiguring GPU resources.
			 * @note Call this before recreateSceneTarget() so it picks up correct formats.
			 * @param requiresHDR Whether the scene effects require HDR.
			 * @param requiresDepth Whether the scene effects require depth.
			 * @param requiresNormals Whether the scene effects require normals.
			 * @param requiresMaterialProperties Whether the scene effects require material properties.
			 * @param requiresAlbedo Whether the scene effects require albedo.
			 * @param requiresVelocity Whether the scene effects require the velocity.
			 * @param requiresSpriteLight Whether the scene effects require the light of the blended sprites apart.
			 */
			void
			updateCachedRequirements (bool requiresHDR, bool requiresDepth, bool requiresNormals, bool requiresMaterialProperties, bool requiresAlbedo, bool requiresVelocity, bool requiresSpriteLight) noexcept
			{
				m_cachedRequiresHDR = requiresHDR;
				m_cachedRequiresDepth = requiresDepth;
				m_cachedRequiresNormals = requiresNormals;
				m_cachedRequiresMaterialProperties = requiresMaterialProperties;
				m_cachedRequiresAlbedo = requiresAlbedo;
				m_cachedRequiresVelocity = requiresVelocity;
				m_cachedRequiresSpriteLight = requiresSpriteLight;
			}

			/**
			 * @brief Tells which target keeps the light of the blended sprites apart, on the frame being recorded [RENDER THREAD].
			 * @param sceneTarget A pointer to the scene target, or null when no sprite was drawn. It lives until the chain is recorded.
			 * @param withTheirAir Whether each of them took the air in front of it when it was drawn (AirGrid).
			 */
			void
			setSpriteLight (const SceneRenderTarget * sceneTarget, bool withTheirAir) noexcept
			{
				m_spriteLightTarget = sceneTarget;
				m_spritesHoldTheirAir = withTheirAir;
			}

			/* GPU execution. */

			/**
			 * @brief Records the blit from the swap chain color image into the post-processor's own grab pass.
			 * @note Must be called between render pass 1 and render pass 2, outside any active render pass.
			 * @param commandBuffer A reference to the active command buffer.
			 */
			void recordBlit (const Vulkan::CommandBuffer & commandBuffer) const noexcept;

			/**
			 * @brief Sets the frame's in-texture celestial body mask (Scenes::Scene::environmentStarMask()): the traced
			 * sky lookups of the chain (RTGI) read the sky at the rim of that cone, never the body (StarMaskGLSL.hpp).
			 * @param mask Direction toward the body (xyz), cone half-angle in radians (w; 0 = none).
			 */
			void
			setSkyStarMask (const std::array< float, 4 > & mask) noexcept
			{
				m_skyStarMask = mask;
			}

			/**
			 * @brief RENDER THREAD. Sets the frame's pre-exposure (Renderer::latchPreExposure()), handed to every effect
			 * through FrameContext.
			 * @param preExposure E_pre: scene colour = nits × E_pre.
			 */
			void
			setFramePreExposure (float preExposure) noexcept
			{
				m_framePreExposure = preExposure;
			}

			/**
			 * @brief RENDER THREAD. Sets whether a temporal discontinuity marks the frame (Renderer, graphics
			 * doc 13-12 § 43), handed to every effect through FrameContext::temporalDiscontinuity.
			 * @param marked Whether the lighting stepped within the renderer's window.
			 */
			void
			setFrameTemporalDiscontinuity (bool marked) noexcept
			{
				m_frameTemporalDiscontinuity = marked;
			}

			/**
			 * @brief RENDER THREAD. Returns whether a temporal discontinuity marks the frame being recorded (the value
			 * setFrameTemporalDiscontinuity() set; the frame capture's metadata reads it).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			frameTemporalDiscontinuity () const noexcept
			{
				return m_frameTemporalDiscontinuity;
			}

			/**
			 * @brief Executes multi-pass scene effects outside any active render pass.
			 * @note Must be called after recordBlit() and before the RP2 restart.
			 * Each effect in the chain receives the output of the previous one.
			 * After execution, the descriptor set is updated to point to the chain output.
			 * @param commandBuffer A reference to the active command buffer.
			 * @param stack The scene's post-process stack.
			 * @param frameView The view of the frame: the matrices that rasterized its depth buffer (Renderer::frameView()).
			 * The chain's view reconstruction block is built from it, and every effect receives it (FrameContext::frameView).
			 * @param lightSet A reference to the scene light set.
			 * @param activeCamera The scene's active camera (photographic authority).
			 * @param skyLuminance The scene background's luminance in nits, 0 when there is no
			 * background: the sky is a LIGHT SOURCE for the ray-traced GI, not just a backdrop.
			 * @param medium The scene's atmospheric medium, nullptr when it declares none.
			 * @param clouds The scene's volumetric clouds, nullptr when it holds none.
			 * @param sea The scene's sea when it declares its water, nullptr otherwise.
			 * @param phase Which half of the chain runs (ChainPhase). Default: the whole chain.
			 * @return bool
			 */
			bool executeIndirectPostProcessEffects (const Vulkan::CommandBuffer & commandBuffer, const PostProcessStack & stack, const FrameView & frameView, const Scenes::LightSet * lightSet, const Scenes::Component::Camera * activeCamera, float skyLuminance, const Scenes::AtmosphericMedium * medium, const Scenes::MediumVolumeSet * clouds, const Scenes::SeaLevelInterface * sea, ChainPhase phase = ChainPhase::Whole) const noexcept;

			/**
			 * @brief Writes a chain output back into the internal scene colour image.
			 * @note The pre-translucency half of a cut frame ends here: its composited colour
			 * replaces the scene colour so the material grab pass and the TranslucentGB pass see
			 * the indirect diffuse. Barrier discipline mirrors recordBlit(); the scene colour is
			 * left in COLOR_ATTACHMENT_OPTIMAL, the chain target back in SHADER_READ_ONLY.
			 * @param commandBuffer A reference to the active command buffer.
			 * @param chainOutput The texture holding the composited chain colour.
			 */
			void recordWriteBack (const Vulkan::CommandBuffer & commandBuffer, const Vulkan::TextureInterface & chainOutput) const noexcept;

			/**
			 * @brief RENDER THREAD. Captures the display and lens effects of the frame and records every pass of them but the last.
			 * @note Must be called outside any render pass, after the chain, before the final pass. Effects are merged into one
			 * pass as long as they work on the pixel the ones before them left. An effect that reads the image itself in place of
			 * that pixel (MergedPostProcessEffect::overrideFragmentFetching()) starts a new pass, and reads the result of the
			 * previous one: merged, it erased it. Each pass but the last goes to a working image, made when it is first needed and
			 * retired when it no longer is. An effect written in a file (ShaderEffect) always has a pass of its own.
			 * @param commandBuffer A reference to the active command buffer.
			 * @param effects The effects, in order. ⚠️ They must stay alive as long as the GPU uses the frame.
			 * @param frameView The view of the frame, for the effects that read the depth. nullptr without a scene.
			 */
			void prepareDirectPostProcessEffects (const Vulkan::CommandBuffer & commandBuffer, const DirectEffectList & effects, const FrameView * frameView) noexcept;

			/**
			 * @brief RENDER THREAD. Draws the last pass of the display and lens effects as a fullscreen quad, or the image unchanged.
			 * @note Must be called inside the final render pass, after prepareDirectPostProcessEffects(). The effects' values were
			 * captured there: a value never changes the program. A disabled effect is not drawn.
			 * @param commandBuffer A reference to the active command buffer.
			 * @return bool
			 */
			[[nodiscard]]
			bool executeDirectPostProcessEffects (const Vulkan::CommandBuffer & commandBuffer) const noexcept;

			/* Overflow census (scene-colour pre-exposure, step B1a). */

			/**
			 * @brief Harvests what the frame slot recorded, once its fence has passed.
			 * @note RENDER THREAD, from Renderer::beginFrame(), right after the fence wait of @a frameIndex,
			 * whether or not the chain runs in the frame about to start.
			 * @param frameIndex The frame in flight index whose fence was just waited.
			 */
			void onFrameSlotRetired (uint32_t frameIndex) noexcept;

			/**
			 * @brief Returns the overflow census, or nullptr before the first configure().
			 * @note Created once, at the first configure() (the frames in flight exist then), and kept for the
			 * whole session: the frame-counting methods are RENDER THREAD, the arming and the statistics are
			 * thread-safe (see Graphics::OverflowCensus).
			 * @return OverflowCensus *
			 */
			[[nodiscard]]
			OverflowCensus *
			overflowCensus () noexcept
			{
				return m_overflowCensus.get();
			}

			/**
			 * @brief Returns the overflow census, or nullptr before the first configure().
			 * @return const OverflowCensus *
			 */
			[[nodiscard]]
			const OverflowCensus *
			overflowCensus () const noexcept
			{
				return m_overflowCensus.get();
			}

			/* Static. */

			/**
			 * @brief Returns or creates the descriptor set layout for post-processing.
			 * @param layoutManager A reference to the Vulkan layout manager.
			 * @return std::shared_ptr< Vulkan::DescriptorSetLayout >
			 */
			[[nodiscard]]
			static std::shared_ptr< Vulkan::DescriptorSetLayout > getDescriptorSetLayout (Vulkan::LayoutManager & layoutManager) noexcept;

		private:

			/** @brief The values of the merged effects of one pass: four to a vec4, as the shader reads them. */
			using MergedEffectValues = std::array< float, static_cast< size_t >(MaxMergedEffects) * MergedEffectState::MaxValues >;

			/** @brief The effects of one full-screen pass, among those of the frame. */
			struct DirectPass
			{
				uint32_t firstEffect{0};
				uint32_t effectCount{0};
				bool isShaderEffect{false}; ///< firstEffect is then a place in m_frameShaderEffects, and the pass has this one only.
			};

			/** @brief An effect written in a file, as it is at one frame. */
			struct ShaderEffectEntry
			{
				std::shared_ptr< const ShaderEffectResource > resource;
				std::shared_ptr< const ShaderEffectResource::Content > source; ///< The version that compiled.
				std::array< uint32_t, ShaderParameterList::MaxWords > values{};
			};

			static_assert(sizeof(ShaderEffectEntry::values) <= sizeof(MergedEffectValues), "The values of a file effect must fit in the region of a pass.");

			/** @brief The working images: a pass reads one and writes the other. */
			static constexpr size_t WorkingImageCount{2};

			/** @brief Frames without a working pass before the working images are retired. */
			static constexpr uint32_t WorkingImagesIdleLimit{600};

			/**
			 * @brief Captures the enabled effects of the frame, and distributes them in passes (m_framePasses).
			 * @param effects The effects, in order.
			 */
			void captureDirectEffects (const DirectEffectList & effects) noexcept;

			/**
			 * @brief Captures an effect written in a file, when it can be drawn.
			 * @param effect The effect.
			 * @return bool False when it is not drawn at this frame: loading, never compiled yet, or without what it requires.
			 */
			bool captureShaderEffect (const ShaderEffect & effect) noexcept;

			/**
			 * @brief Starts the compilation of a new version of an effect file on the thread pool, if there is one.
			 * @param resource The effect file, loaded.
			 */
			void buildShaderEffect (const std::shared_ptr< ShaderEffectResource > & resource) noexcept;

			/**
			 * @brief Gives the depth, the normals and the view to the descriptor set of a pass that draws an effect file.
			 * @param pass The pass.
			 * @param descriptorSet The set the pass binds.
			 * @return bool
			 */
			[[nodiscard]]
			bool writeShaderEffectInputs (const DirectPass & pass, const Vulkan::DescriptorSet & descriptorSet) const noexcept;

			/**
			 * @brief Writes the values of the effects of a pass in its region of the frame's buffer.
			 * @param pass The pass.
			 * @param passIndex The index of the pass, lower than MaxMergedEffects.
			 * @param frameIndex The frame in flight, whose fence was waited.
			 * @return bool
			 */
			[[nodiscard]]
			bool writeEffectValues (const DirectPass & pass, uint32_t passIndex, uint32_t frameIndex) const noexcept;

			/**
			 * @brief Makes the working images and the descriptor sets of the passes that read them.
			 * @param passCount The number of passes, the final one included. At least 2.
			 * @return bool
			 */
			[[nodiscard]]
			bool prepareWorkingPasses (size_t passCount) noexcept;

			/**
			 * @brief Retires the working images: a frame in flight may still use them.
			 */
			void retireWorkingImages () noexcept;

			/**
			 * @brief Returns the program of a pass, or the one that draws the image unchanged when the effects' cannot be made.
			 * @param pass The pass.
			 * @param framebuffer The framebuffer the pass draws in. nullptr for the main render target's own.
			 * @param sRGBTarget Whether the framebuffer encodes on write.
			 * @return std::shared_ptr< Saphir::Program > nullptr when no program can be made.
			 */
			[[nodiscard]]
			std::shared_ptr< Saphir::Program > directPassProgram (const DirectPass & pass, const Vulkan::Framebuffer * framebuffer, bool sRGBTarget) const noexcept;

			/**
			 * @brief Records the full-screen quad of a pass.
			 * @pre Inside a render pass compatible with the program.
			 * @param commandBuffer A reference to the active command buffer.
			 * @param program The program of the pass.
			 * @param descriptorSet The image the pass reads and its values.
			 */
			void drawDirectPass (const Vulkan::CommandBuffer & commandBuffer, const Saphir::Program & program, const Vulkan::DescriptorSet & descriptorSet) const noexcept;

			/** @copydoc EmEn::ServiceInterface::onInitialize() */
			bool onInitialize () noexcept override;

			/** @copydoc EmEn::ServiceInterface::onTerminate() */
			bool onTerminate () noexcept override;

			/**
			 * @brief ONE execution of the effect chain (defined in PostProcessor.cpp): the chain colour, the overlay group
			 * waiting for its combine pass and the frame's overflow census, with the steps that record the effects.
			 */
			class ChainRun;

			/**
			 * @brief The chain's clock for one call of executeIndirectPostProcessEffects().
			 */
			struct ChainClock
			{
				/** @brief Seconds since the first execution of a chain. */
				float elapsedTime{0.0F};
				/** @brief Duration of the previous RENDERED frame in seconds, clamped to [1/1000, 1/15]. */
				float deltaTime{0.0F};
			};

			/**
			 * @brief The view reconstruction block the chain reads this frame (Effects/Shared/ViewReconstructionGLSL.hpp).
			 */
			struct ViewReconstructionBlock
			{
				/** @brief This frame's buffer, or null when it could not be written. */
				const Vulkan::UniformBufferObject * data{nullptr};
				/** @brief Whether the frame's projection has the sparse layout. */
				bool sparse{false};
			};

			/**
			 * @brief RENDER THREAD. Prepares the overflow census for the frame being recorded.
			 * @return OverflowCensus * The census, or null when it is disabled or the chain is not HDR.
			 */
			[[nodiscard]]
			OverflowCensus * prepareFrameCensus () const noexcept;

			/**
			 * @brief RENDER THREAD. Reads the chain's clock, and closes the frame's duration when this call closes the frame.
			 * @param closesFrame Whether the calling phase closes the frame (not the pre-translucency half of a cut frame).
			 * @return ChainClock
			 */
			[[nodiscard]]
			ChainClock chainFrameClock (bool closesFrame) const noexcept;

			/**
			 * @brief RENDER THREAD. Writes the view reconstruction block of the frame from its view.
			 * @param frameView The view of the frame.
			 * @return ViewReconstructionBlock
			 */
			[[nodiscard]]
			ViewReconstructionBlock writeViewReconstruction (const FrameView & frameView) const noexcept;

			PrimaryServices & m_primaryServices;
			Resources::Manager & m_resourcesManager;
			Renderer & m_renderer;
			std::unique_ptr< GrabPass > m_grabPass;
			/* Shared apply pass of the overlay effects (see CombinePass). Same exported-pimpl
			 * constraint as m_grabPass: the destructor needs the complete type (defined out-of-line). */
			std::unique_ptr< CombinePass > m_combinePass;
			/* Shared separable-blur pass of the overlay effects (see DenoisePass). Same
			 * exported-pimpl constraint. */
			std::unique_ptr< DenoisePass > m_denoisePass;
			/* The overflow census (see OverflowCensus). Same exported-pimpl constraint: the destructor
			 * needs the complete type (defined out-of-line). Mutated from the const chain executor through
			 * the pointer, like the combine pass. */
			std::unique_ptr< OverflowCensus > m_overflowCensus;
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_descriptorSets;
			/** @brief One view reconstruction buffer per frame in flight (FrameContext::view, ViewReconstructionGLSL). */
			std::vector< std::unique_ptr< Vulkan::UniformBufferObject > > m_viewUBOs;
			/* The values of the merged effects, one buffer per frame in flight, one region per pass. */
			std::vector< std::unique_ptr< Vulkan::UniformBufferObject > > m_effectValuesUBOs;
			/* What the passes that read a working image bind, per frame in flight: made when first needed. */
			std::vector< std::vector< std::unique_ptr< Vulkan::DescriptorSet > > > m_workingDescriptorSets;
			/* nullptr as long as no pass needs them. Same exported-pimpl constraint as m_grabPass. */
			std::array< std::unique_ptr< IntermediateRenderTarget >, WorkingImageCount > m_workingImages;
			/* The effects of the frame and their state, captured once by prepareDirectPostProcessEffects(). */
			Base::StaticVector< MergedEffectEntry, MaxMergedEffects > m_frameEffects;
			Base::StaticVector< ShaderEffectEntry, MaxMergedEffects > m_frameShaderEffects;
			Base::StaticVector< DirectPass, MaxMergedEffects > m_framePasses;
			/* What the final pass draws, and what it binds (owned by m_descriptorSets or m_workingDescriptorSets). */
			DirectPass m_finalPass;
			const Vulkan::DescriptorSet * m_finalDescriptorSet{nullptr};
			uint32_t m_workingImagesIdleFrames{0};
			std::shared_ptr< Geometry::IndexedVertexResource > m_quadGeometry;
			/** @brief Timestamp of the previous indirect-chain execution, for PushConstants::deltaTime.
			 * Mutable because the chain executes from a const method (same idiom as
			 * ViewMatrices2DUBO's cached jittered projection). */
			mutable std::chrono::steady_clock::time_point m_lastChainFrameTime;
			/** @brief The in-texture celestial body mask of the frame (setSkyStarMask()). */
			std::array< float, 4 > m_skyStarMask{0.0F, 0.0F, 0.0F, 0.0F};
			/** @brief The frame's pre-exposure (setFramePreExposure()). */
			float m_framePreExposure{1.0F};
			/** @brief The target which keeps the light of the frame's sprites; null for none (setSpriteLight()). */
			const SceneRenderTarget * m_spriteLightTarget{nullptr};
			/* USER master switch, not a capability: it answers "is post-processing allowed",
			 * never "is there anything to post-process" — that second question belongs to the
			 * renderer, which alone knows the active scene's chain (Renderer::needsInternalTarget()).
			 * Default ON, because an application that builds effects or a camera that declares
			 * them must not additionally have to remember to flip a switch (that omission is
			 * exactly what made enableHDR() a silent no-op on every scene without an
			 * application-provided stack). */
			std::atomic< bool > m_enabled{true};
			/* Cached requirements from configure(). */
			bool m_cachedRequiresHDR{false};
			bool m_cachedRequiresDepth{false};
			bool m_cachedRequiresNormals{false};
			bool m_cachedRequiresMaterialProperties{false};
			bool m_cachedRequiresAlbedo{false};
			bool m_cachedRequiresVelocity{false};
			bool m_cachedRequiresSpriteLight{false};
			/** @brief Whether the frame's sprites took the air in front of them (setSpriteLight()). */
			bool m_spritesHoldTheirAir{false};
			/* The census creation failed once: it is never retried (the failure is traced where it happens). */
			bool m_overflowCensusCreationFailed{false};
			/* More merged effects than the pass takes: traced once per episode, the pass runs at every frame. */
			bool m_mergedEffectsOverflowTraced{false};
			/* The effects could not all be drawn: traced once per episode, for the same reason. */
			bool m_workingPassFailureTraced{false};
			/** @brief Whether a temporal discontinuity marks the frame (setFrameTemporalDiscontinuity()). */
			bool m_frameTemporalDiscontinuity{false};
			/* The compilations of the effect files. LAST: destroyed first, it stops and waits for them. Made by onInitialize(),
			 * a group that was stopped admits nothing more. */
			std::unique_ptr< Base::TaskGroup > m_shaderEffectBuilds;
	};
}
