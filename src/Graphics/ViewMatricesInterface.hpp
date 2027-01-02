/*
 * src/Graphics/ViewMatricesInterface.hpp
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
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

/* Local inclusions for usages. */
#include "Graphics/Air.hpp"
#include "Graphics/SmokeShadow.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Vulkan
	{
		class DescriptorSet;
	}

	namespace Graphics
	{
		class Frustum;
		class Renderer;
		class ViewMatricesCascadedUBO;
		enum class DepthConvention : uint8_t;
	}
}

namespace EmEn::Graphics
{
	/**
	 * @brief The sea of the scene, as the surface of a material reads it: the members 'seaLevel' and 'seaWaves' of
	 * every view block (Material::SurfaceProgram::Requirement::SeaLevel and SeaWaves, the term "HeightAboveWater" of
	 * Material::LayerRules).
	 * @note The level at REST: a sea whose surface moves gives its mean level, and its waves beside it.
	 */
	struct ViewSea final
	{
		/** @brief The bindless slot of a texture the sea has not got: a sea at rest has none of them. */
		static constexpr uint32_t NoTexture{0xFFFFFFFFU};
		/** @brief How many vec4 the waves take in a view block ('seaWaves'). */
		static constexpr size_t WaveWordCount{5};

		float level{0.0F}; ///< The level of the sea at rest, the world Y in metres. Read only with 'present'.
		std::array< uint32_t, 3 > displacementSlots{NoTexture, NoTexture, NoTexture}; ///< The bindless 2D slot of each wave cascade's displacement.
		float finestCell{0.0F}; ///< The side of the finest cell of the surface's mesh, in metres: the cascades too fine for it are not drawn.
		float reach{0.0F}; ///< The bound of the surface's reach above and below the level, in metres.
		std::array< float, 3 > cascadeSizes{1.0F, 1.0F, 1.0F}; ///< The tile side of each wave cascade, in metres.
		uint32_t shelterSlot{NoTexture}; ///< The bindless 2D slot of the shelter map.
		std::array< float, 4 > shelterRectangle{}; ///< The shelter map's rectangle: its first corner's world X and Z, 1 / its side on X, 1 / its side on Z.
		std::array< float, 3 > shelteredShares{}; ///< What a sheltered water keeps of each cascade's waves, 0 to 1.
		std::array< float, 3 > rootMeanSquareHeights{}; ///< The root-mean-square height of each cascade's waves in the open sea, in metres.
		bool present{false}; ///< Whether the scene has a sea.

		/**
		 * @brief Returns the waves as a view block holds them (Saphir::Keys::UniformBlock::Component::SeaWaves).
		 * @return std::array< float, WaveWordCount * 4 >
		 */
		[[nodiscard]]
		std::array< float, WaveWordCount * 4 >
		waveWords () const noexcept
		{
			return {
				std::bit_cast< float >(displacementSlots[0]), std::bit_cast< float >(displacementSlots[1]), std::bit_cast< float >(displacementSlots[2]), reach,
				cascadeSizes[0], cascadeSizes[1], cascadeSizes[2], std::bit_cast< float >(shelterSlot),
				shelterRectangle[0], shelterRectangle[1], shelterRectangle[2], shelterRectangle[3],
				shelteredShares[0], shelteredShares[1], shelteredShares[2], finestCell,
				rootMeanSquareHeights[0], rootMeanSquareHeights[1], rootMeanSquareHeights[2], 0.0F
			};
		}

		/**
		 * @brief Returns whether the surface of the sea moves: a sea at rest, and one not drawn yet, have no height.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		hasWaves () const noexcept
		{
			return rootMeanSquareHeights[0] > 0.0F || rootMeanSquareHeights[1] > 0.0F || rootMeanSquareHeights[2] > 0.0F;
		}

		/**
		 * @brief Returns the root-mean-square height of the waves of the open sea, in metres: the cascades are
		 * independent, their heights add in squares. What the generated 'emSeaOpenWaveHeight()' answers.
		 * @return float
		 */
		[[nodiscard]]
		float
		openWaveHeight () const noexcept
		{
			return std::sqrt(
				(rootMeanSquareHeights[0] * rootMeanSquareHeights[0]) +
				(rootMeanSquareHeights[1] * rootMeanSquareHeights[1]) +
				(rootMeanSquareHeights[2] * rootMeanSquareHeights[2])
			);
		}

		/**
		 * @brief Returns the root-mean-square height of the waves of a water the land shelters wholly, in metres:
		 * each cascade kept at its sheltered share. A place between the two has a height between the two.
		 * @return float
		 */
		[[nodiscard]]
		float
		shelteredWaveHeight () const noexcept
		{
			const std::array< float, 3 > kept{
				shelteredShares[0] * rootMeanSquareHeights[0],
				shelteredShares[1] * rootMeanSquareHeights[1],
				shelteredShares[2] * rootMeanSquareHeights[2]
			};

			return std::sqrt((kept[0] * kept[0]) + (kept[1] * kept[1]) + (kept[2] * kept[2]));
		}
	};

	/**
	 * @brief What a view uniform block is written from, for one frame.
	 * @note Built once per frame (Scenes::Scene::updateVideoMemory()): every view of the frame, its shadow maps
	 * included, gets the same one.
	 */
	struct ViewUploadContext final
	{
		uint32_t readStateIndex{0}; ///< The render state-valid index to read data.
		uint32_t frameIndex{0}; ///< The frame-in-flight region to write, and the one descriptorSet() will address until the next call.
		float animationTime{0.0F}; ///< The time the shaders animate with, in seconds (Renderer::shaderTime()): written as it is in the block ('animationTime').
		float previousAnimationTime{0.0F}; ///< The one the previous frame was drawn with ('previousAnimationTime'): what a vertex moved by the time builds its previous position from.
		float perceptualQualityFactor{1.0F}; ///< The perceptual quality factor of the image (Graphics::PerceptualQualityFactor), from 0 to 1: written as it is in the block ('perceptualQualityFactor'). A shader is free to ignore it.
		SmokeShadow smokeShadow; ///< The smoke which stands between the surfaces and the lights ('smokeShadow'): none in a view which outlives the image.
		AirGridAccess airGrid; ///< Where the sprites of the main view find the air in front of them ('airGrid'): a plane view alone has it.
		ViewSea sea; ///< The sea of the scene ('seaLevel', 'seaWaves'): what the surface of a material measures a height above the water from, and where its waves stand.
	};

	/** 
	 * @brief Defines an abstract way to describe a view with coordinates and matrices to use with Vulkan.
	 */
	class EMEN_API ViewMatricesInterface
	{
		public:

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			ViewMatricesInterface (const ViewMatricesInterface & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			ViewMatricesInterface (ViewMatricesInterface && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return ViewMatricesInterface &
			 */
			ViewMatricesInterface & operator= (const ViewMatricesInterface & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return ViewMatricesInterface &
			 */
			ViewMatricesInterface & operator= (ViewMatricesInterface && copy) noexcept = delete;
			
			/**
			 * @brief Destructs the view matrices interface.
			 */
			virtual ~ViewMatricesInterface () = default;

			/**
			 * @brief Returns these view matrices as the cascaded shadow ones, if they are.
			 * @note Replaces the down-cast to ViewMatricesCascadedUBO (the cascade builds without RTTI):
			 * ViewMatricesCascadedUBO overrides it and returns itself.
			 * @return const ViewMatricesCascadedUBO * nullptr for the 2D and 3D view matrices.
			 */
			[[nodiscard]]
			virtual
			const ViewMatricesCascadedUBO *
			asCascaded () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns which end of the depth buffer this projection puts the near plane at.
			 * @note ONE truth for a target: its pipelines (depth test, depth bias) and its culling ask it here.
			 * @return DepthConvention
			 */
			[[nodiscard]]
			DepthConvention
			depthConvention () const noexcept
			{
				return m_depthConvention;
			}

			/**
			 * @brief Returns the projection matrix.
			 * @return const Matrix< 4, float > &
			 */
			[[nodiscard]]
			virtual const Base::Math::Matrix< 4, float > & projectionMatrix () const noexcept = 0;

			/**
			 * @brief Returns the projection matrix.
			 * @note When a sub-pixel jitter is active (TAA), this returns the JITTERED matrix, i.e.
			 * the one the frame is actually rasterized with. Anything feeding a velocity clip
			 * position must use unjitteredProjectionMatrix() instead.
			 * @param readStateIndex The render state-valid index to read data.
			 * @return const Matrix< 4, float > &
			 */
			[[nodiscard]]
			virtual const Base::Math::Matrix< 4, float > & projectionMatrix (uint32_t readStateIndex) const noexcept = 0;

			/**
			 * @brief Returns the projection matrix without any sub-pixel jitter (TAA).
			 * @note The TAA jitter is applied to gl_Position through a per-draw push constant, never
			 * through a matrix: any matrix a velocity consumer reads (the InstanceTransforms SSBO
			 * header, the pushed view projection of the paths that jitter in the shader) MUST come
			 * from here. Views that do not support jitter serve the same matrix as projectionMatrix().
			 * @param readStateIndex The render state-valid index to read data.
			 * @return const Matrix< 4, float > &
			 */
			[[nodiscard]]
			virtual
			const Base::Math::Matrix< 4, float > &
			unjitteredProjectionMatrix (uint32_t readStateIndex) const noexcept
			{
				return this->projectionMatrix(readStateIndex);
			}

			/**
			 * @brief Returns the view matrix.
			 * @param infinity Gives the view matrix for infinite view.
			 * @param viewIndex The index of the matrix for the cubemap view.
			 * @return const Matrix< 4, float > &
			 */
			[[nodiscard]]
			virtual const Base::Math::Matrix< 4, float > & viewMatrix (bool infinity, size_t viewIndex) const noexcept = 0;

			/**
			 * @brief Returns the view matrix.
			 * @param readStateIndex The render state-valid index to read data.
			 * @param infinity Gives the view matrix for infinite view.
			 * @param viewIndex The index of the matrix for the cubemap view.
			 * @return const Matrix< 4, float > &
			 */
			[[nodiscard]]
			virtual const Base::Math::Matrix< 4, float > & viewMatrix (uint32_t readStateIndex, bool infinity, size_t viewIndex) const noexcept = 0;

			/**
			 * @brief Returns the view matrix used by the previously rendered frame.
			 * @note Frame-history contract for temporal effects (reprojection, accumulation).
			 * On a frame the history does not continue into — the first one, the first one of another
			 * camera (breakFrameHistory()), of another scene — the previous matrices are THAT frame's
			 * own: nothing computes a camera motion from a view that is not this one's past, and
			 * frameHistoryContinues() tells a temporal integrator to drop what it accumulated
			 * (latchFrameHistory(), 2026-11-22). Views that do not keep a history return an identity matrix.
			 * @return const Matrix< 4, float > &
			 */
			[[nodiscard]]
			virtual
			const Base::Math::Matrix< 4, float > &
			previousViewMatrix () const noexcept
			{
				static const Base::Math::Matrix< 4, float > noHistory{};

				return noHistory;
			}

			/**
			 * @brief Returns the INFINITY view matrix (translation-free) used by the previously
			 * rendered frame.
			 * @note Frame-history contract for temporal effects. See previousViewMatrix().
			 * Renderables drawn with the infinity view (the sky background) build their current
			 * clip position from it, so their previous one MUST come from here: mixing the two
			 * forms is a structural mismatch that does not cancel on a static camera.
			 * Views without an infinity form serve the regular previous view matrix.
			 * @return const Matrix< 4, float > &
			 */
			[[nodiscard]]
			virtual
			const Base::Math::Matrix< 4, float > &
			previousInfinityViewMatrix () const noexcept
			{
				return this->previousViewMatrix();
			}

			/**
			 * @brief Returns the projection matrix used by the previously rendered frame.
			 * @note Frame-history contract for temporal effects. See previousViewMatrix().
			 * @return const Matrix< 4, float > &
			 */
			[[nodiscard]]
			virtual
			const Base::Math::Matrix< 4, float > &
			previousProjectionMatrix () const noexcept
			{
				static const Base::Math::Matrix< 4, float > noHistory{};

				return noHistory;
			}

			/**
			 * @brief Sets the sub-pixel projection jitter for the frame being rendered (temporal anti-aliasing).
			 * @note Called by the Renderer ONCE per rendered frame, on the render thread, BEFORE the
			 * view UBO upload and before any consumer reads projectionMatrix(readStateIndex). The offset
			 * is expressed in NDC units (2 * pixelOffset / viewportSize). Only the main view keeps and
			 * applies a jitter; the default implementation ignores it (shadow maps, cubemaps and
			 * render-to-texture targets must NEVER be jittered).
			 * @param ndcOffset The jitter offset in normalized device coordinates.
			 */
			virtual
			void
			setProjectionJitter ([[maybe_unused]] const Base::Math::Vector< 2, float > & ndcOffset) noexcept
			{
				/* Default: this view does not support projection jitter. */
			}

			/**
			 * @brief Disables the projection jitter (temporal anti-aliasing inactive).
			 * @note Restores the clean projection path at zero per-draw cost. Default implementation is a no-op.
			 */
			virtual
			void
			disableProjectionJitter () noexcept
			{
				/* Default: this view does not support projection jitter. */
			}

			/**
			 * @brief Returns the projection jitter applied to the frame being rendered.
			 * @note Zero when jitter is disabled or unsupported.
			 * @return const Base::Math::Vector< 2, float > &
			 */
			[[nodiscard]]
			virtual
			const Base::Math::Vector< 2, float > &
			projectionJitter () const noexcept
			{
				static const Base::Math::Vector< 2, float > noJitter{};

				return noJitter;
			}

			/**
			 * @brief Returns the position of the point of view.
			 * @return const Base::Math::Vector< 3, float > &
			 */
			[[nodiscard]]
			virtual const Base::Math::Vector< 3, float > & position () const noexcept = 0;

			/**
			 * @brief Returns the position of the point of view.
			 * @param readStateIndex The render state-valid index to read data.
			 * @return const Base::Math::Vector< 3, float > &
			 */
			[[nodiscard]]
			virtual const Base::Math::Vector< 3, float > & position (uint32_t readStateIndex) const noexcept = 0;

			/**
			 * @brief Returns the ambient chromaticity of a render state: what updateAmbientLightProperties() gave the
			 * view before that state was published, i.e. what the shaders of the frame read in the view block.
			 * @note RENDER thread. This is how a frame reads the scene's ambient: the light set's own values belong to
			 * the logic thread, which writes them while the frame is recorded.
			 * @param readStateIndex The render state-valid index to read data.
			 * @return Base::Math::Vector< 3, float > A unit-luminance chromaticity.
			 */
			[[nodiscard]]
			virtual Base::Math::Vector< 3, float > ambientChromaticity (uint32_t readStateIndex) const noexcept = 0;

			/**
			 * @brief Returns the ambient illuminance of a render state, in lux: the EFFECTIVE one the shading uses
			 * (zero when the sky drives the ambient, Scenes::Scene::effectiveAmbientIlluminance()).
			 * @note RENDER thread, like ambientChromaticity().
			 * @param readStateIndex The render state-valid index to read data.
			 * @return float
			 */
			[[nodiscard]]
			virtual float ambientIlluminance (uint32_t readStateIndex) const noexcept = 0;

			/**
			 * @brief Returns the const access to the frustum for object clipping.
			 * @param viewIndex The index of the frustum for the cubemap view.
			 * @return Frustum
			 */
			[[nodiscard]]
			virtual const Frustum & frustum (size_t viewIndex) const noexcept = 0;

			/**
			 * @brief Returns the const access to the frustum for object clipping.
			 * @param readStateIndex The render state-valid index to read data.
			 * @param viewIndex The index of the frustum for the cubemap view.
			 * @return Frustum
			 */
			[[nodiscard]]
			virtual const Frustum & frustum (uint32_t readStateIndex, size_t viewIndex) const noexcept = 0;

			/**
			 * @brief Returns the aspect ratio of the view.
			 * @return float
			 */
			[[nodiscard]]
			virtual float getAspectRatio () const noexcept = 0;

			/**
			 * @brief Returns the field of view of the perspective projection matrix.
			 * @return float
			 */
			[[nodiscard]]
			virtual float fieldOfView () const noexcept = 0;

			/**
			 * @brief Returns the near clipping plane distance.
			 * @return float
			 */
			[[nodiscard]]
			virtual float nearPlane () const noexcept = 0;

			/**
			 * @brief Returns the far clipping plane distance.
			 * @return float
			 */
			[[nodiscard]]
			virtual float farPlane () const noexcept = 0;

			/**
			 * @brief Returns the near plane distance of a render state.
			 * @note RENDER thread: the plane a frame was rasterized with. The accessor without an index answers the
			 * logic state, which the logic thread writes (a cascaded shadow map: at every cycle).
			 * @param readStateIndex The render state-valid index to read data.
			 * @return float
			 */
			[[nodiscard]]
			virtual float nearPlane (uint32_t readStateIndex) const noexcept = 0;

			/**
			 * @brief Returns the far plane distance of a render state: the view distance of a frame.
			 * @note RENDER thread, like nearPlane(uint32_t).
			 * @param readStateIndex The render state-valid index to read data.
			 * @return float
			 */
			[[nodiscard]]
			virtual float farPlane (uint32_t readStateIndex) const noexcept = 0;

			/**
			 * @brief Returns the view descriptor set.
			 * @return const Vulkan::DescriptorSet *
			 */
			[[nodiscard]]
			virtual const Vulkan::DescriptorSet * descriptorSet () const noexcept = 0;

			/**
			 * @brief Updates view properties with a perspective projection.
			 * @note This should be called when the viewport changes.
			 * @param width The width of the viewport.
			 * @param height The height of the viewport.
			 * @param distance The maximal distance of the viewport for perspective calculation.
			 * @param fov The field of view in degrees.
			 */
			virtual void updatePerspectiveViewProperties (float width, float height, float fov, float distance) noexcept = 0;

			/**
			 * @brief Updates view properties with an orthographic projection.
			 * @note This should be called when the viewport changes.
			 * @param width The width of the viewport.
			 * @param height The height of the viewport.
			 * @param nearDistance The minimal distance of the viewport for orthographic calculation.
			 * @param farDistance The maximal distance of the viewport for perspective calculation.
			 */
			virtual void updateOrthographicViewProperties (float width, float height, float nearDistance, float farDistance) noexcept = 0;

			/**
			 * @brief Updates the view coordinates. This should be called everytime the point of view moves.
			 * @param coordinates The absolute coordinates of the camera responsible for this view.
			 * @param velocity A vector representing a velocity applied to the camera for special effect.
			 */
			virtual void updateViewCoordinates (const Base::Math::CartesianFrame< float > & coordinates, const Base::Math::Vector< 3, float > & velocity) noexcept = 0;

			/**
			 * @brief Updates optional ambient color, intensity and environment luminance.
			 * @param chromaticity The ambient chromaticity (unit luminance, LightSet::ambientEmissionChromaticity()).
			 * @param intensity The ambient illuminance, in lux.
			 * @param environmentLuminance The luminance of the environment cubemap (the sky), in
			 * candela per square meter (nits), scaling every IBL contribution. 1.0 is neutral.
			 * @param IBLDiffuseWeight The weight of the ambient pass' DIFFUSE IBL leg, in [0;1].
			 * ⚠️ The INDIRECT-DIFFUSE OWNERSHIP contract: an enabled indirect-diffuse provider
			 * (RTGI) gathers the very same sky irradiance with visibility, so the scene drops
			 * this weight to 0 and the raster stops adding its own — otherwise the sky is
			 * counted twice on every diffuse surface. It scales the DIFFUSE leg alone: the
			 * specular IBL (prefiltered reflections, multi-scatter compensation) and the
			 * scene's scalar ambient are untouched. See Scene::updateIBLDiffuseOwnership().
			 */
			virtual void updateAmbientLightProperties (const Base::Math::Vector< 3, float > & chromaticity, float intensity, float environmentLuminance, float IBLDiffuseWeight) noexcept = 0;

			/**
			 * @brief Creates a buffer in the video memory.
			 * @param renderer A reference to the renderer.
			 * @param instanceID A reference to a string.
			 * @return bool
			 */
			/**
			 * @note ⚠️⚠️ frameCount is PASSED IN, never read from Renderer::framesInFlight(). That
			 * accessor returns the frame-scope count, which is still ZERO here for the two targets
			 * created BEFORE Renderer::createRenderingSystem(): the swap chain (which knows its own
			 * imageCount() at that point) and the windowless view. A view UBO sized from a zero would
			 * allocate no region at all for the MAIN camera, and it never self-heals — SwapChain::recreate()
			 * does not re-run createRenderTarget(). Hence an explicit parameter rather than an ambient
			 * global read at an unspecified time.
			 * @param frameCount Number of frame-in-flight regions the view UBO must carry.
			 */
			virtual bool create (Renderer & renderer, const std::string & instanceID, uint32_t frameCount) noexcept = 0;

			/**
			 * @brief Copies local data for a stable render.
			 * @note This must be done at the end of the logic loop.
			 * @param writeStateIndex The render state-free index to write data.
			 */
			virtual void publishStateForRendering (uint32_t writeStateIndex) noexcept = 0;

			/**
			 * @brief Declares that what feeds this view changed: another camera (a cut). The frames rendered before
			 * are not this view's past.
			 * @note DATA only, on the thread that connects the source: a counter of the logic state, published with
			 * it, so the break lands on the very frame that first renders the new view (latchFrameHistory()).
			 * Default implementation: a view that keeps no frame history has nothing to break.
			 */
			virtual
			void
			breakFrameHistory () noexcept
			{
				/* Default: this view keeps no frame history. */
			}

			/**
			 * @brief RENDER THREAD, once per rendered frame, BEFORE anything of the frame reads the previous matrices:
			 * decides whether the frame history continues into the frame being recorded.
			 * @note It does not at the first frame, at the first frame rendered from a state published after
			 * breakFrameHistory(), and when the caller says so. The previous matrices then become the frame's own, and
			 * frameHistoryContinues() answers false until the next latch. Default implementation keeps no history.
			 * @param readStateIndex The render state-valid index the frame is rendered with.
			 * @param broken Whether the caller knows the previous frame is not this view's past (another scene).
			 */
			virtual
			void
			latchFrameHistory ([[maybe_unused]] uint32_t readStateIndex, [[maybe_unused]] bool broken) noexcept
			{
				/* Default: this view keeps no frame history. */
			}

			/**
			 * @brief RENDER THREAD. Returns whether the previous rendered frame is the past of the frame being recorded
			 * (latchFrameHistory()).
			 * @return bool False: a temporal integrator drops its history for this frame. A view that keeps no
			 * history never has one.
			 */
			[[nodiscard]]
			virtual
			bool
			frameHistoryContinues () const noexcept
			{
				return false;
			}

			/**
			 * @brief Archives the view state consumed by the frame that was just recorded.
			 * @note Frame-history contract for temporal effects. Called by the Renderer ONCE per
			 * rendered frame, on the render thread, AFTER the frame's command buffer is recorded —
			 * so that during the recording of frame N, previousViewMatrix()/previousProjectionMatrix()
			 * still expose the state of frame N-1. This is distinct from the logic/render
			 * triple buffer (publishStateForRendering, RenderStateSlotCount): state indices track logic ticks,
			 * NOT rendered frames. Default implementation keeps no history.
			 * @param readStateIndex The render state-valid index the frame was rendered with.
			 */
			virtual
			void
			archiveStateAfterRendering ([[maybe_unused]] uint32_t readStateIndex) noexcept
			{
				/* Default: this view keeps no frame history. */
			}

			/**
			 * @brief Updates the video memory.
			 * @note This is done just before a rendering.
			 * @param upload The render state to read, the frame-in-flight region to write and the time of the frame.
			 * @note ⚠️ A view UBO whose payload changes every frame MUST honour ViewUploadContext::frameIndex with one
			 * GPU region per frame-in-flight. The host writes this memory at frame begin while up to
			 * framesInFlight() - 1 submitted frames are still reading it, so a single region is a
			 * write-after-read hazard — see the [CAUTION] block in ViewMatrices2DUBO::updateVideoMemory().
			 * The three views honour it (the 2D and 3D ones since 2026-08-26: their world position and
			 * velocity change every frame while the camera moves, and the pre-exposure is a per-frame value).
			 * The time is one value for every view of a frame, so a shadow map and the picture agree.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool updateVideoMemory (const ViewUploadContext & upload) const noexcept = 0;

			/**
			 * @brief RENDER THREAD. Sets the pre-exposure the programs drawing into this view multiply their radiance by
			 * (scene colour = nits × E_pre): the frame's E_pre for the main view, the fixed cache scale for a
			 * render-to-texture probe, 1 elsewhere.
			 * @note Written into every later upload, AND into the region this frame already uploaded: call it after
			 * this frame's updateVideoMemory(), or before the first one — never between a frame's fence and its upload,
			 * where the current region still belongs to a frame in flight.
			 * @param preExposure The factor, > 0.
			 */
			virtual void setPreExposure (float preExposure) noexcept = 0;

			/**
			 * @brief Returns the pre-exposure of this view (setPreExposure()), 1 by default.
			 * @return float
			 */
			[[nodiscard]]
			virtual float preExposure () const noexcept = 0;

			/**
			 * @brief RENDER THREAD, once per rendered frame. Sets how much detail the eye can see in this view's picture
			 * (Graphics::PerceptualQualityFactor).
			 * @param level From 0, the least detail, to 1, all of it.
			 */
			void
			setPerceptualQualityFactor (float level) noexcept
			{
				m_perceptualQualityFactor = level;
			}

			/**
			 * @brief RENDER THREAD. Returns how much detail the eye can see in this view's picture (setPerceptualQualityFactor()).
			 * @return float From 0 to 1. 1 for a view nobody moves the level of.
			 */
			[[nodiscard]]
			float
			perceptualQualityFactor () const noexcept
			{
				return m_perceptualQualityFactor;
			}

			/**
			 * @brief Destroys buffer in the video memory.
			 */
			virtual void destroy () noexcept = 0;

			/**
			 * @brief The nearest-object distance a view assumes until told otherwise, in metres.
			 * @note 0.1 m is what the four near-plane computations hard-coded before 2026-08-28, so
			 * this default keeps every existing view bit-identical.
			 */
			static constexpr auto DefaultNearestObjectDistance{0.1F};

			/**
			 * @brief Derives the near plane from the distance of the nearest object that must not clip.
			 * @note `nearPlane = nearestObjectDistance / sqrt(1 + tan(fov/2)² · (aspectRatio² + 1))`.
			 * The division pulls the plane back so that a frustum CORNER at `nearestObjectDistance`
			 * is not cut: the near plane is a plane, the nearest visible point is not on it.
			 * @warning ⚠️ This existed in FOUR hand-maintained copies (the 2D, 3D and cascaded view
			 * matrices, plus SpotLight, whose comment said "consistently with ViewMatrices2DUBO" —
			 * a coupling kept by hand). Use this function; do not write the formula again.
			 * @param nearestObjectDistance Distance of the nearest object that must stay unclipped, in metres.
			 * @param fov The vertical field of view, in degrees.
			 * @param aspectRatio The view aspect ratio. Pass 1 for a cube face or a spot light.
			 * @return float
			 */
			[[nodiscard]]
			static float computeNearPlane (float nearestObjectDistance, float fov, float aspectRatio) noexcept;

			/**
			 * @brief Sets the distance of the nearest object that must not be clipped, in metres.
			 * @warning ⚠️⚠️ THIS IS A SCENE-SCALE PROPERTY AND IT WAS A CONSTANT. A view that keeps
			 * the 0.1 m default is wrong in BOTH directions on a scene that is not decimetre-scaled:
			 * a millimetric subject sits entirely INSIDE the near plane and renders nothing (measured
			 * on the Khronos `MetalRoughSpheresNoTextures`, radius 0.00035 m — 89 times inside it,
			 * capped at 5.5 % of frame height). A subject smaller than a decimetre must say so.
			 * @note A kilometre-scale scene no longer needs a farther one: the depth of a view is reversed since
			 * 2026-12-27 (DepthConvention), a 0.1 m near plane costs it no precision far away. A shadow map is
			 * conventional: there a near plane closer than needed still spends the precision near the lamp.
			 * @note Takes effect on the next projection update.
			 * @param distance The distance in metres. Values <= 0 are ignored.
			 */
			void
			setNearestObjectDistance (float distance) noexcept
			{
				if ( distance > 0.0F )
				{
					m_nearestObjectDistance = distance;
				}
			}

			/**
			 * @brief Returns the distance of the nearest object that must not be clipped, in metres.
			 * @return float
			 */
			[[nodiscard]]
			float
			nearestObjectDistance () const noexcept
			{
				return m_nearestObjectDistance;
			}

			/**
			 * @brief Computes the 8 corners of a frustum in world space.
			 * @note The corners are computed by transforming NDC cube corners through the inverse view-projection matrix.
			 * @param inverseViewProjection The inverse of the view-projection matrix.
			 * @param depthConvention Which depth the near plane of this matrix has.
			 * @return std::array< Base::Math::Vector< 3, float >, 8 > The frustum corners in world space, the four of the near plane first.
			 */
			[[nodiscard]]
			static std::array< Base::Math::Vector< 3, float >, 8 > computeFrustumCornersWorld (const Base::Math::Matrix< 4, float > & inverseViewProjection, DepthConvention depthConvention) noexcept;

			/**
			 * @brief Computes the 8 corners of this view's frustum in world space.
			 * @note Uses the current projection and view matrices to compute frustum corners.
			 * @return std::array< Base::Math::Vector< 3, float >, 8 > The frustum corners in world space, the four of the near plane first.
			 */
			[[nodiscard]]
			std::array< Base::Math::Vector< 3, float >, 8 >
			getFrustumCornersWorld () const noexcept
			{
				const auto viewProjection = this->projectionMatrix() * this->viewMatrix(false, 0);

				return ViewMatricesInterface::computeFrustumCornersWorld(viewProjection.inverse(), m_depthConvention);
			}

		protected:

			/**
			 * @brief Constructs a view matrices interface.
			 * @param depthConvention Which end of the depth buffer the projections put the near plane at: ViewDepthConvention for a
			 * view, ShadowMapDepthConvention for a shadow map.
			 */
			explicit
			ViewMatricesInterface (DepthConvention depthConvention) noexcept
				: m_depthConvention{depthConvention}
			{

			}

			/* The only state this base carries, and it is shared on purpose: all three
			 * implementations derive their near plane from the same quantity, with the same
			 * meaning. Keeping it here is what stops the formula drifting apart again. */
			float m_nearestObjectDistance{DefaultNearestObjectDistance};

		private:

			float m_perceptualQualityFactor{1.0F}; ///< Render thread only.
			DepthConvention m_depthConvention;
	};
}
