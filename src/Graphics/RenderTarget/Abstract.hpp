/*
 * src/Graphics/RenderTarget/Abstract.hpp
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
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "Scenes/AVConsole/AbstractVirtualDevice.hpp"

/* Local inclusions for usages. */
#include "Graphics/FramebufferPrecisions.hpp"
#include "Graphics/Geometry/LODView.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "Scenes/AVConsole/Types.hpp"

namespace EmEn
{
	namespace Graphics
	{
		class ViewMatricesInterface;
		class Renderer;
		enum class RenderTargetType : uint8_t;

		namespace RenderableInstance
		{
			class Abstract;
		}
	}

	namespace Vulkan
	{
		namespace Sync
		{
			class Semaphore;
		}

		class Device;
		class TextureInterface;
		class Framebuffer;
		class RenderPass;
		class Image;
		class ImageView;
		class CommandBuffer;
		class TransferManager;
		class LayoutManager;
		class DescriptorSet;
		class DescriptorSetLayout;
	}
}

namespace EmEn::Graphics::RenderTarget
{
	/** @brief Cubemap render strategy enumeration. */
	enum class EMEN_API CubemapRenderStrategy : uint8_t
	{
		/** @brief Render each face of the cubemap in a separate render pass. (6 passes total). */
		Sequential,
		/** @brief Renders all 6 faces in a single pass using a Geometry Shader. (1 pass only). */
		GeometryShader
	};

	/**
	 * @brief The base class for all render targets.
	 * @extends EmEn::Scenes::AVConsole::AbstractVirtualDevice This is a virtual video device.
	 */
	class EMEN_API Abstract : public Scenes::AVConsole::AbstractVirtualDevice
	{
		public:

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			Abstract (const Abstract & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			Abstract (Abstract && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return Abstract &
			 */
			Abstract & operator= (const Abstract & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return Abstract &
			 */
			Abstract & operator= (Abstract && copy) noexcept = delete;

			/**
			 * @brief Destructs an abstract render target.
			 */
			~Abstract () override = default;

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::asRenderTarget() */
			[[nodiscard]]
			Abstract *
			asRenderTarget () noexcept override
			{
				return this;
			}

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::asRenderTarget() const */
			[[nodiscard]]
			const Abstract *
			asRenderTarget () const noexcept override
			{
				return this;
			}

			/**
			 * @brief Returns this render target as a texture, if it can be sampled.
			 * @note Replaces the cross-cast to Vulkan::TextureInterface (the cascade builds without RTTI): the render
			 * targets that are also textures (Texture, ShadowMap) override both forms and return themselves.
			 * @return Vulkan::TextureInterface * nullptr when the render target cannot be sampled (a view, a bake).
			 */
			[[nodiscard]]
			virtual
			Vulkan::TextureInterface *
			asTexture () noexcept
			{
				return nullptr;
			}

			/**
			 * @copydoc asTexture()
			 * @return const Vulkan::TextureInterface * nullptr when the render target cannot be sampled.
			 */
			[[nodiscard]]
			virtual
			const Vulkan::TextureInterface *
			asTexture () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Creates the render target objects in the video memory.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool
			 */
			[[nodiscard]]
			bool createRenderTarget (Renderer & renderer) noexcept;

			/**
			 * @brief Returns how many frame-in-flight regions this target's view UBO must carry.
			 * @note ⚠️ Evaluated INSIDE createRenderTarget(), AFTER onCreate() — never by the caller.
			 * The swap chain builds its images in onCreate(), so its imageCount() is meaningless
			 * before that; and Renderer::framesInFlight() is still ZERO for every target created
			 * before createRenderingSystem(). Asking the target itself, at the one moment both are
			 * settled, removes the whole class of ordering bug rather than one instance of it.
			 * @param renderer A reference to the renderer.
			 * @return uint32_t
			 */
			[[nodiscard]]
			virtual uint32_t frameRegionCount (Renderer & renderer) const noexcept;

			/**
			 * @brief Destroys the render target objects from the video memory.
			 * @return bool
			 */
			bool destroyRenderTarget () noexcept;

			/**
			 * @brief Returns whether the render target is out of date.
			 * @note Always return true with automatic rendering ON.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isRenderOutOfDate () const noexcept
			{
				return m_renderOutOfDate.load(std::memory_order_acquire);
			}

			/**
			 * @brief Returns whether the render target is made every frame.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isAutomaticRendering () const noexcept
			{
				return m_automaticRendering.load(std::memory_order_acquire);
			}

			/**
			 * @brief Sets the automatic rendering state.
			 * @param state The state.
			 */
			void
			setAutomaticRenderingState (bool state) noexcept
			{
				m_automaticRendering.store(state, std::memory_order_release);

				if ( state )
				{
					m_renderOutOfDate.store(true, std::memory_order_release);
				}
			}

			/**
			 * @brief Discard the render.
			 * @note Ineffective with automatic rendering ON.
			 */
			void
			setRenderOutOfDate () noexcept
			{
				if ( this->isAutomaticRendering() )
				{
					return;
				}

				m_renderOutOfDate.store(true, std::memory_order_release);
			}

			/**
			 * @brief Takes the pending request of a render: the caller draws the target now.
			 * @note Render thread, BEFORE it reads what it draws. A request made from here on asks for another render: cleared once the
			 * drawing was submitted (until 2026-12-27), it was lost with a request made in between. A caller which fails to draw gives the
			 * request back, with setRenderOutOfDate().
			 * @return bool False when nothing asks for a render. Always true with automatic rendering ON.
			 */
			[[nodiscard]]
			bool
			takeRenderRequest () noexcept
			{
				if ( this->isAutomaticRendering() )
				{
					return true;
				}

				return m_renderOutOfDate.exchange(false, std::memory_order_acq_rel);
			}

			/**
			 * @brief Keeps a shadow map empty: no caster is drawn in it, every reader finds the light everywhere.
			 * @note Set by a light which casts no shadow any more (Scenes::Component::AbstractLightEmitter), whose map is then drawn once
			 * more. The light passes stop reading it, but the volumetric effects march the sun's map whatever the light says: they
			 * then show an unshadowed sun, as in Unreal Engine, without a case of their own. Logic thread.
			 * @param state True to draw no caster.
			 * @return bool Whether the state changed: the map must then be drawn again.
			 */
			[[nodiscard]]
			bool
			setKeptEmpty (bool state) noexcept
			{
				return m_keptEmpty.exchange(state, std::memory_order_acq_rel) != state;
			}

			/**
			 * @brief Returns whether no caster is drawn in this shadow map.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isKeptEmpty () const noexcept
			{
				return m_keptEmpty.load(std::memory_order_acquire);
			}

			/**
			 * @brief Suspends or resumes the rendering of this target, whatever its update policy.
			 * @note Honoured by the renderer for the shadow maps and for the render-to-textures alike. An imposter
			 * bake suspends itself while its queue is empty (RenderTarget::ImposterBake).
			 * @note A shadow map whose light is switched off is suspended by that light
			 * (Scenes::Component::AbstractLightEmitter): nothing samples it, and it used to cost its full render
			 * every frame (2026-10-05, basic-scenery: about 3 ms per point light cubemap). Set from the logic thread,
			 * read by the render thread. The content of a suspended target is kept as it was.
			 * @param state True to suspend.
			 */
			void
			suspendRendering (bool state) noexcept
			{
				m_renderingSuspended.store(state, std::memory_order_release);
			}

			/**
			 * @brief Returns whether the rendering of this target is suspended.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isRenderingSuspended () const noexcept
			{
				return m_renderingSuspended.load(std::memory_order_acquire);
			}

			/**
			 * @brief Returns whether this target is an environment reflection probe the
			 * Renderer suspends while an enabled scene-reflection provider (SSR, RTR) runs.
			 * @note Reflection cost ladder: the traced reflection does the probe's job
			 * better — keeping the probe re-render would pay the same lobe twice. A "once"
			 * probe (automatic rendering OFF, already baked) is unaffected: its cost is
			 * already paid. Default false; Scene::createRenderToCubemap() enables it.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isSuspendableByPostProcessReflections () const noexcept
			{
				return m_suspendableByPostProcessReflections;
			}

			/**
			 * @brief Sets whether this target is suspended while a scene-reflection
			 * post-process effect is enabled.
			 * @param state The state.
			 */
			void
			setSuspendableByPostProcessReflections (bool state) noexcept
			{
				m_suspendableByPostProcessReflections = state;
			}

			/**
			 * @brief Returns whether this target has been rendered at least once.
			 * @note The suspension rule requires it: a suspendable probe gets ONE guaranteed
			 * render before being suspended, so the materials sampling it hold a stale-but-real
			 * bake instead of an undefined (black) image.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasBeenRendered () const noexcept
			{
				return m_hasBeenRendered.load();
			}

			/**
			 * @brief Marks this target as rendered at least once (Renderer bookkeeping).
			 */
			void
			markRendered () noexcept
			{
				m_hasBeenRendered = true;
			}

			/**
			 * @brief Excludes a renderable instance from this target's rendering.
			 * @note The probe self-inclusion fix: a reflective subject rendered into its OWN
			 * probe re-samples itself across frames (inception feedback). The target keeps a weak
			 * reference (Ave Robustus II P4, owner decision 2026-10-16): a dead instance is never
			 * matched again, even by another one built at its address.
			 * @pre Before this target renders for the first time (owner decision 2026-10-16): the render
			 * thread reads the list without a lock. A later call is refused (traced).
			 * @param renderableInstance The renderable instance.
			 * @return bool False when the instance is null or the target has already rendered.
			 */
			[[nodiscard]]
			bool excludeFromRendering (const std::shared_ptr< const RenderableInstance::Abstract > & renderableInstance) noexcept;

			/**
			 * @brief Returns whether a renderable instance is excluded from this target.
			 * @note Render thread, per instance: no lock, no allocation (an expired exclusion never matches).
			 * @param renderableInstance The renderable instance address.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isExcludedFromRendering (const void * renderableInstance) const noexcept
			{
				return std::ranges::any_of(m_renderingExclusions, [renderableInstance] (const auto & exclusion) {
					return exclusion.address == renderableInstance && !exclusion.instance.expired();
				});
			}

			/**
			 * @brief Restricts this target to a SINGLE renderable instance: it becomes a BAKE.
			 * @note The offscreen pass renders the whole SCENE (Renderer::renderRenderToTextures() calls
			 * Scene::renderOpaque()/renderTranslucent()/renderTranslucentGB()), which is what an
			 * environment probe wants and exactly what a bake does not: an imposter atlas, an asset
			 * thumbnail or an icon must show ONE subject and nothing else. With a subject set, every
			 * other instance is skipped while the render lists are populated, so the MDI batches and the
			 * lighted selections inherit the restriction instead of each having to re-check it.
			 * @warning A bake almost always wants setClearColorOverride() too: the default clear is the
			 * renderer's OPAQUE colour, and a card baked over it shows a rectangle of background.
			 * @warning Same lifetime contract as excludeFromRendering(): the key is opaque (the
			 * RenderableInstance address) to keep the render target free of any scene dependency, and
			 * nothing clears it when the instance dies. Clear it when the bake is done.
			 * @param renderableInstance The renderable instance address, nullptr to render the whole scene.
			 */
			void
			setBakeSubject (const void * renderableInstance) noexcept
			{
				m_bakeSubject = renderableInstance;
			}

			/**
			 * @brief Returns whether the target is flagged out of date when some instance of the scene becomes ready.
			 * @note True by default: a probe or a view re-renders when new content arrives. A BAKE says false — it
			 * renders when a job asks for it, and a forest streaming thousands of instances in would re-render it
			 * every frame of the load for nothing.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			isRefreshedWhenContentArrives () const noexcept
			{
				return true;
			}

			/**
			 * @brief Returns whether the fourth channel of the normals attachment takes the depth of the fragment (gl_FragCoord.z)
			 * instead of the roughness and the metalness.
			 * @note False by default: the post-process effects read their packing there. The bake of an imposter has no effect
			 * and keeps the depth with the normals (Graphics::ImposterAtlas). It changes the generated source: the program cache
			 * key of Saphir::Generator::SceneRendering holds it.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			storesDepthWithNormals () const noexcept
			{
				return false;
			}

			/**
			 * @brief RENDER THREAD. Records whether the render being recorded drew anything (Scene::prepareRender()).
			 * @note Set by the renderer right after the scene prepared this target, read by recordPostRenderCompute():
			 * a bake must not copy an empty render.
			 * @param hasContent True when the render lists were not empty.
			 */
			void
			setLastRenderHasContent (bool hasContent) noexcept
			{
				m_lastRenderHasContent = hasContent;
			}

			/**
			 * @brief Returns the single instance this target bakes, nullptr when it renders the scene.
			 * @return const void *
			 */
			[[nodiscard]]
			const void *
			bakeSubject () const noexcept
			{
				return m_bakeSubject;
			}

			/**
			 * @brief Returns whether a renderable instance is kept out by this target's bake subject.
			 * @note Always false on a target with no subject, which is every target that is not a bake.
			 * @param renderableInstance The renderable instance address.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isRejectedByBakeSubject (const void * renderableInstance) const noexcept
			{
				return m_bakeSubject != nullptr && m_bakeSubject != renderableInstance;
			}

			/**
			 * @brief Gives this target its own colour-attachment clear value.
			 * @note Without it, the offscreen pass clears with the RENDERER's colour, which is opaque.
			 * A bake destined to be composited needs alpha 0 behind its subject.
			 * @param color The clear colour.
			 */
			void
			setClearColorOverride (const VkClearColorValue & color) noexcept
			{
				m_clearColorOverride = color;
				m_hasClearColorOverride = true;
			}

			/**
			 * @brief Drops the clear value override, returning this target to the renderer's colour.
			 */
			void
			clearClearColorOverride () noexcept
			{
				m_hasClearColorOverride = false;
			}

			/**
			 * @brief Returns whether this target carries its own clear value.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasClearColorOverride () const noexcept
			{
				return m_hasClearColorOverride;
			}

			/**
			 * @brief Returns this target's own clear value, meaningless unless hasClearColorOverride().
			 * @return const VkClearColorValue &
			 */
			[[nodiscard]]
			const VkClearColorValue &
			clearColorOverride () const noexcept
			{
				return m_clearColorOverride;
			}

			/**
			 * @brief Returns the precisions of the framebuffer.
			 * @return const FramebufferPrecisions &
			 */
			[[nodiscard]]
			const FramebufferPrecisions &
			precisions () const noexcept
			{
				return m_precisions;
			}

			/**
			 * @brief Returns the dimensions of the framebuffer.
			 * @return const VkExtent3D &
			 */
			[[nodiscard]]
			const VkExtent3D &
			extent () const noexcept
			{
				return m_extent;
			}

			/**
			 * @brief Returns the view an adaptive geometry drawn on this target picks its details for: its camera, and the
			 * size things have on ITS lines (never the window's), zoom included.
			 * @param readStateIndex The render state-valid index to read data.
			 * @return Geometry::LODView
			 */
			[[nodiscard]]
			Geometry::LODView lodView (uint32_t readStateIndex) const noexcept;

			/**
			 * @brief Returns the render area.
			 * @return const VkRect2D &
			 */
			[[nodiscard]]
			const VkRect2D &
			renderArea () const noexcept
			{
				return m_renderArea;
			}

			/**
			 * @brief Returns the render type.
			 * @return RenderTargetType
			 */
			[[nodiscard]]
			RenderTargetType
			renderType () const noexcept
			{
				return m_renderType;
			}

			/**
			 * @brief Returns the semaphore associated with this render target for GPU/GPU synchronization.
			 * @return std::shared_ptr< Vulkan::Sync::Semaphore >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::Sync::Semaphore >
			semaphore () const noexcept
			{
				return m_semaphore;
			}

			/**
			 * @brief Sets the render target maximum viewable distance in meters.
			 * @param meters The distance in meters.
			 */
			virtual void setViewDistance (float meters) noexcept = 0;

			/* NOTE: No viewDistance() here (removed 2026-11-16, owner decision): the view distance of a frame is the far
			 * plane of the render state it latched — viewMatrices().farPlane(readStateIndex) —, one source for every
			 * render target; the accessor without a state answered the view's logic state to the rendering thread. */

			/**
			 * @brief Changes the projection type.
			 * @param state The state.
			 */
			void
			setOrthographicProjection (bool state) noexcept
			{
				m_isOrthographicProjection = state;
			}

			/**
			 * @brief Returns whether the render target uses an orthographic projection.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isOrthographicProjection () const noexcept
			{
				return m_isOrthographicProjection;
			}

			/**
			 * @brief Sets the viewport to a command buffer.
			 * @note This is used when the dynamic viewport is used with graphics pipelines.
			 * @param commandBuffer A reference to the command buffer.
			 */
			void setViewport (const Vulkan::CommandBuffer & commandBuffer) const noexcept;

			/**
			 * @brief Updates the render target view range properties.
			 * @note This version doesn't change the projection type.
			 * @param fovOrNear The field of view if the render target uses a perspective projection or near value for orthographic projection.
			 * @param distanceOrFar The distance if the render target uses a perspective projection or far value for orthographic projection.
			 */
			virtual void updateViewRangesProperties (float fovOrNear, float distanceOrFar) noexcept = 0;

			/**
			 * @brief Returns the aspect ratio of the render target.
			 * @return float
			 */
			[[nodiscard]]
			virtual float aspectRatio () const noexcept = 0;

			/**
			 * @brief Returns whether the render target is a cubemap.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool isCubemap () const noexcept = 0;

			/**
			 * @brief Returns whether the render target is a cascaded shadow map.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool
			isCascadedShadowMap () const noexcept
			{
				return false;
			}

			/**
			 * @brief Gives access to the framebuffer for the rendering process.
			 * @return const Vulkan::Framebuffer *
			 */
			[[nodiscard]]
			virtual const Vulkan::Framebuffer * framebuffer () const noexcept = 0;

			/**
			 * @brief Returns how many render passes one refresh of this target takes, one per layer.
			 * @note 1 for every target but a cascaded shadow map, which renders each cascade in its OWN pass
			 * so that each one draws only the casters that reach it (Scenes::Scene::castShadows()). A
			 * multiview target (a cubemap) renders all its layers in ONE pass and answers 1.
			 * @return uint32_t
			 */
			[[nodiscard]]
			virtual
			uint32_t
			layerPassCount () const noexcept
			{
				return 1;
			}

			/**
			 * @brief Returns the framebuffer of one layer pass (see layerPassCount()).
			 * @note Every layer framebuffer shares the render pass of framebuffer(), so a pipeline built
			 * against the target serves all of them.
			 * @param layerPass The pass index, below layerPassCount().
			 * @return const Vulkan::Framebuffer *
			 */
			[[nodiscard]]
			virtual
			const Vulkan::Framebuffer *
			layerFramebuffer ([[maybe_unused]] uint32_t layerPass) const noexcept
			{
				return this->framebuffer();
			}

			/**
			 * @brief Returns the post-process framebuffer for single-sample rendering after MSAA resolve.
			 * @note Only the swap chain provides a post-process framebuffer. Other render targets return nullptr.
			 * @return const Vulkan::Framebuffer * Pointer to the post-process framebuffer, or nullptr if not available.
			 */
			[[nodiscard]]
			virtual const Vulkan::Framebuffer *
			postProcessFramebuffer () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns the const access to the view matrices interface.
			 * @return const ViewMatricesInterface &
			 */
			[[nodiscard]]
			virtual const ViewMatricesInterface & viewMatrices () const noexcept = 0;

			/**
			 * @brief Returns the access to the view matrices interface.
			 * @return ViewMatricesInterface &
			 */
			[[nodiscard]]
			virtual ViewMatricesInterface & viewMatrices () noexcept = 0;

			/**
			 * @brief Returns whether the render target is ready to render into.
			 * @todo This should be split into isReadyForRendering() and isReadyForSampling().
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool isReadyForRendering () const noexcept = 0;

			/**
			 * @brief Records optional GPU work into the target's command buffer right after
			 * its render pass ended (same submission). Default no-op.
			 * @note Used by GGX-convolved cubemap probes to refresh their prefiltered mip
			 * chain from the fresh mip 0 render (Compute::ProbeConvolver).
			 * @param commandBuffer The target's frame command buffer (recording state).
			 */
			virtual
			void
			recordPostRenderCompute ([[maybe_unused]] const Vulkan::CommandBuffer & commandBuffer) noexcept
			{

			}

			/**
			 * @brief Writes a sampled texture to the descriptor set.
			 * @param descriptorSet A reference to the descriptor set.
			 * @param bindingIndex The binding index of the first texture inside the descriptor set layout.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool writeCombinedImageSampler (const Vulkan::DescriptorSet & descriptorSet, uint32_t bindingIndex) const noexcept = 0;

			/**
			 * @brief Captures the GPU buffer to save into a pixmap.
			 * @note For single-layer textures, if layer > 0, a warning is printed and layer 0 is captured instead.
			 * @note For cubemaps: layer 0=+X, 1=-X, 2=+Y, 3=-Y, 4=+Z, 5=-Z
			 * @param transferManager A reference to the transfer manager.
			 * @param layerIndex The layer index to capture (for cubemaps and texture arrays).
			 * @param keepAlpha Keep the alpha channel from the GPU memory.
			 * @param withDepthBuffer Enable the depth buffer to be captured, if exists.
			 * @param withStencilBuffer Enable the stencil buffer to be captured, if exists.
			 * @param result Array to fill: [0] = color, [1] = depth (optional), [2] = stencil (optional).
			 * @return bool
			 */
			virtual bool capture (Vulkan::TransferManager & transferManager, uint32_t layerIndex, bool keepAlpha, bool withDepthBuffer, bool withStencilBuffer, std::array< Base::PixelFactory::Pixmap< uint8_t >, 3 > & result) const noexcept = 0;

			/**
			 * @brief Returns the descriptor set layout for render-targets.
			 * @param layoutManager A reference to the layout manager.
			 * @return std::shared_ptr< Vulkan::DescriptorSetLayout >
			 */
			[[nodiscard]]
			static std::shared_ptr< Vulkan::DescriptorSetLayout > getDescriptorSetLayout (Vulkan::LayoutManager & layoutManager) noexcept;

		protected:

			/**
			 * @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::onInputDeviceConnected()
			 * @note Another source feeds the target from now on (a camera cut): the frames rendered before are not
			 * this view's past (ViewMatricesInterface::breakFrameHistory()). DATA only, as a connection handler must be.
			 */
			void onInputDeviceConnected (EngineContext & engineContext, Scenes::AVConsole::AbstractVirtualDevice & inputDevice) noexcept override;

			/**
			 * @brief RENDER THREAD. Returns whether the render being recorded drew anything.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			lastRenderHasContent () const noexcept
			{
				return m_lastRenderHasContent;
			}

			/**
			 * @brief Returns the view matrices interface OWNED by this render target.
			 * @note Lifecycle accessor: createRenderTarget()/destroyRenderTarget() operate on
			 * this resource exclusively. Targets that delegate their render-time viewMatrices()
			 * to a shared source (e.g. SceneRenderTarget sharing the swap-chain camera UBO)
			 * MUST override this to return their own instance, otherwise destroyRenderTarget()
			 * would destroy the delegated resource still in use by its real owner.
			 * @return ViewMatricesInterface &
			 */
			[[nodiscard]]
			virtual
			ViewMatricesInterface &
			ownViewMatrices () noexcept
			{
				return this->viewMatrices();
			}

			/**
			 * @brief Constructs an abstract render target.
			 * @param deviceName A reference to a string for the name of the video device.
			 * @param precisions The framebuffer precisions.
			 * @param extent The framebuffer dimensions.
			 * @param viewDistance The max viewable distance in meters. NOTE: currently ignored — the view distance lives in the
			 * derived class's view matrices (far plane) since the base member was removed; it is set through setViewDistance().
			 * @param renderType The type of render.
			 * @param allowedConnexionType The type of connexion this virtual device allows.
			 * @param isOrthographicProjection Set orthographic projection instead of perspective.
			 * @param enableSyncPrimitives Enable the creation of global sync primitive for this render target.
			 */
			Abstract (const std::string & deviceName, const FramebufferPrecisions & precisions, const VkExtent3D & extent, [[maybe_unused]] float viewDistance, RenderTargetType renderType, Scenes::AVConsole::ConnexionType allowedConnexionType, bool isOrthographicProjection, bool enableSyncPrimitives) noexcept
				: AbstractVirtualDevice{deviceName, Scenes::AVConsole::DeviceType::Video, allowedConnexionType},
				m_precisions{precisions},
				m_extent{extent},
				m_renderArea{
					.offset = {.x = 0, .y = 0},
					.extent = {.width = extent.width, .height = extent.height}
				},
				m_renderType{renderType},
				m_isOrthographicProjection{isOrthographicProjection},
				m_enableSyncPrimitive{enableSyncPrimitives}
			{

			}

			/**
			 * @brief Sets extents of the render target.
			 * @param width The width
			 * @param height The height
			 */
			void
			setExtent (uint32_t width, uint32_t height) noexcept
			{
				m_extent.width = width;
				m_extent.height = height;
				m_extent.depth = 1;

				this->resetRenderArea();
			}

			/**
			 * @brief Sets extents of the render target.
			 * @param extent A reference to the extent.
			 */
			void
			setExtent (const VkExtent3D & extent) noexcept
			{
				m_extent = extent;

				this->resetRenderArea();
			}

			/**
			 * @brief Resets the render area on the whole render target.
			 */
			void
			resetRenderArea () noexcept
			{
				m_renderArea.offset.x = 0;
				m_renderArea.offset.y = 0;
				m_renderArea.extent.width = m_extent.width;
				m_renderArea.extent.height = m_extent.height;
			}

			/**
			 * @brief Creates a color buffer.
			 * @param device A reference to a graphics device smart pointer.
			 * @param image A reference to an image smart pointer.
			 * @param imageView A reference to an image view smart pointer.
			 * @param identifier A reference to a string to identify buffers.
			 * @return bool
			 */
			[[nodiscard]]
			bool createColorBuffer (const std::shared_ptr< Vulkan::Device > & device, std::shared_ptr< Vulkan::Image > & image, std::shared_ptr< Vulkan::ImageView > & imageView, const std::string & identifier) const noexcept;

			/**
			 * @brief Creates a depth buffer.
			 * @param device A reference to a graphics device smart pointer.
			 * @param image A reference to an image smart pointer.
			 * @param imageView A reference to an image view smart pointer.
			 * @param identifier A reference to a string to identify buffers.
			 * @return bool
			 */
			[[nodiscard]]
			bool createDepthBuffer (const std::shared_ptr< Vulkan::Device > & device, std::shared_ptr< Vulkan::Image > & image, std::shared_ptr< Vulkan::ImageView > & imageView, const std::string & identifier) const noexcept;

			/**
			 * @brief Creates a depth+stencil buffer.
			 * @param device A reference to a graphics device smart pointer.
			 * @param image A reference to an image smart pointer.
			 * @param depthImageView A reference to an image view smart pointer.
			 * @param stencilImageView A reference to an image view smart pointer.
			 * @param identifier A reference to a string to identify buffers.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool createDepthStencilBuffer (const std::shared_ptr< Vulkan::Device > & device, std::shared_ptr< Vulkan::Image > & image, std::shared_ptr< Vulkan::ImageView > & depthImageView, std::shared_ptr< Vulkan::ImageView > & stencilImageView, const std::string & identifier) noexcept;

			/**
			 * @brief Creates or returns a render pass.
			 * @param renderer A reference to the renderer.
			 * @return std::shared_ptr< Vulkan::RenderPass >
			 */
			[[nodiscard]]
			virtual std::shared_ptr< Vulkan::RenderPass > createRenderPass (Renderer & renderer) const noexcept = 0;

			/**
			 * @brief Methods to create on child class.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool onCreate (Renderer & renderer) noexcept = 0;

			/**
			 * @brief Methods to destroy on child class.
			 */
			virtual void onDestroy () noexcept = 0;

		private:

			FramebufferPrecisions m_precisions;
			VkExtent3D m_extent{};
			VkRect2D m_renderArea{};
			RenderTargetType m_renderType;
			std::shared_ptr< Vulkan::Sync::Semaphore > m_semaphore;
			/** @brief One renderable instance excluded from this target: its weak reference and its address. */
			struct RenderingExclusion final
			{
				std::weak_ptr< const RenderableInstance::Abstract > instance;
				const void * address{nullptr};
			};

			/** @brief Renderable instances excluded from this target (probe self-inclusion fix); filled before the
			 * first render only (excludeFromRendering()). */
			std::vector< RenderingExclusion > m_renderingExclusions;
			/** @brief The single instance this target bakes, nullptr when it renders the whole scene. */
			const void * m_bakeSubject{nullptr};
			/** @brief This target's own colour clear value, used only when m_hasClearColorOverride. */
			VkClearColorValue m_clearColorOverride{};
			bool m_isOrthographicProjection{false};
			bool m_enableSyncPrimitive{false};
			/* NOTE: Set by the logic thread (a light, an on-demand refresh), read by the render thread. */
			std::atomic< bool > m_renderOutOfDate{false};
			std::atomic< bool > m_automaticRendering{false};
			std::atomic< bool > m_renderingSuspended{false};
			std::atomic< bool > m_keptEmpty{false};
			bool m_suspendableByPostProcessReflections{false};
			/* NOTE: Set by the render thread, read by excludeFromRendering() on the caller's thread. */
			std::atomic< bool > m_hasBeenRendered{false};
			bool m_hasClearColorOverride{false};
			bool m_lastRenderHasContent{false};
	};
}
