/*
 * src/Graphics/DeferredLightResolve.hpp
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
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

/* Local inclusions for usages. */
#include "Graphics/Effects/Shared/DeferredGeometryGLSL.hpp"
#include "Mutex.hpp"
#include "Scenes/SkippedLights.hpp"
#include "StaticVector.hpp"
#include "ThreadSafety.hpp"

namespace EmEn
{
	namespace Saphir
	{
		enum class DeferredDirectionalShadow : std::uint8_t;
	}

	namespace Vulkan
	{
		class CommandBuffer;
		class ComputePipeline;
		class DescriptorSet;
		class DescriptorSetLayout;
		class Framebuffer;
		class GraphicsPipeline;
		class ImageView;
		class PipelineLayout;
		class RenderPass;
		class Sampler;
		class ShaderModule;
		class ShaderStorageBufferObject;
	}

	namespace Scenes
	{
		class LightSet;

		namespace Component
		{
			class AbstractLightEmitter;
			class DirectionalLight;
		}
	}

	namespace Graphics
	{
		class Renderer;
		class SceneRenderTarget;
		struct SmokeShadow;
		class ViewMatricesInterface;
	}
}

namespace EmEn::Graphics
{
	/**
	 * @brief The deferred resolve of the lights: ONE fullscreen pass that shades them from the G-buffer, where the forward
	 * path re-draws the geometry once per light. The unshadowed, unprojected point and spot lights, all in one draw; the
	 * directional lights, WITH their shadow maps, one draw each (below).
	 * @note Owner decision 2026-10-04 (engine docs/todo/mrt-single-pass-deferred.md). Measured on Sponza: 22 lamps cost
	 * 36 ms of forward light passes on an RTX 3070 Ti, ≈ 87 % of it GEOMETRY re-submission.
	 *
	 * The contract, three parties that must agree at every frame:
	 *  - Scenes::LightSet::isDeferredPunctualLight() picks the lights, ONCE per frame, into the snapshot prepare() builds;
	 *  - Scenes::Scene::renderOpaque() skips the forward passes of exactly those lights, for the materials whose
	 *    Material::Interface::deferredLightingEligible() answers true;
	 *  - those materials' ambient programs publish the deferred-lighting bit (DeferredLightingBit) in the material
	 *    properties G-buffer, and this resolve shades only the pixels carrying it.
	 *
	 * The BRDF is the forward light pass's (Saphir/LightGenerator.PBR.cpp, Cook-Torrance: GGX, Smith-Schlick k = (r+1)²/8,
	 * Fresnel-Schlick, kD = (1 - F)(1 - m)) with F0 = mix(0.04, albedo, m) — the eligible materials have IOR 1.5 and a
	 * neutral KHR specular. Inputs: the view-space normal (normals.rgb), the SAA-widened roughness (normals.a, owner
	 * decision: the value the reflections read), the base colour (albedo.rgb), the metalness (1 - albedo.a: the diffuse
	 * weight of a non-transmissive surface) and the position rebuilt from the depth with the frame's JITTERED projection.
	 *
	 * Placement: between the opaque and the translucent halves of the scene pass, which the renderer splits only when the
	 * snapshot is not empty (Renderer: an empty snapshot keeps the single pass, nothing changes). The G-buffer colour
	 * attachments go to SHADER_READ_ONLY and the depth to DEPTH_STENCIL_READ_ONLY around the resolve, then back.
	 *
	 * References: M. Deering et al., "The Triangle Processor and Normal Vector Shader", SIGGRAPH 1988; T. Saito &
	 * T. Takahashi, "Comprehensible Rendering of 3-D Shapes", SIGGRAPH 1990 (the G-buffer); A. Lauritzen, "Deferred
	 * Rendering for Current and Future Rendering Pipelines", SIGGRAPH 2010 course. A per-pixel loop over the snapshot,
	 * rejected by distance first (owner decision); tiled culling (J. Andersson, "DirectX 11 Rendering in Battlefield 3",
	 * GDC 2011) only if it is measured to be needed.
	 *
	 * The frame's selection (2026-10-06, owner decision; DISTANT and DROPPED 2026-10-28): prepare() sorts every eligible
	 * light into ONE of these sets.
	 *  - DISTANT: beyond its draw distance from the camera (Scenes::Component::AbstractLightEmitter::setDrawDistance()).
	 *    Skipped like an invisible one. A light the resolve cannot shade (shadowed, projected) is tested too: its forward
	 *    passes stop at the same distance.
	 *  - INVISIBLE: its reach (a sphere, radius > 0) misses the main camera's frustum. It cannot light a pixel of this
	 *    target — the G-buffer holds only what the frustum sees — so neither the resolve nor the forward path draws it
	 *    (invisibleLights(), skipped by Scene::renderOpaque() for every opaque batch). The light-volume culling of
	 *    deferred shading: S. Hargreaves, "Deferred Shading", GDC 2004; O. Shishkovtsov, "Deferred Shading in
	 *    S.T.A.L.K.E.R.", GPU Gems 2, ch. 9, 2005. An unbounded light (radius 0) is never invisible.
	 *  - RESOLVED: the MaxLights visible lights CLOSEST to the camera, by max(0, distance - radius) (an unbounded light
	 *    ranks by its distance). The first MaxLights in the set's order used to be taken, wherever they were.
	 *    A light within the fade range before its draw distance is scaled down linearly to 0 at the distance.
	 *  - DROPPED: the visible lights beyond MaxLights, the farthest: skipped like the invisible ones, and said once in
	 *    the log each time the budget starts overflowing. They used to go to the forward passes, which re-draw the
	 *    geometry once per light (owner, 2026-10-28: a city's 4640 overflowing lamps cost 461 ms of its scene pass).
	 *
	 * TILED culling (2026-10-06, owner decision, asked by 'labyrinth': 370 lamps occluded by walls went forward): a
	 * compute pass splits the frame into TileSize × TileSize tiles, reduces each tile's view-space depth range over the
	 * pixels carrying the deferred-lighting bit, and tests every resolved light's sphere against the tile's four side
	 * planes and that range. The result is ONE BIT per light per tile (LightWordCount words: no per-tile cap, no
	 * overflow); the resolve loops over its tile's bits only, in light order. A lamp behind a wall falls beyond the
	 * tile's depth range and costs nothing there. References: J. Andersson, "DirectX 11 Rendering in Battlefield 3",
	 * GDC 2011; A. Lauritzen, "Deferred Rendering for Current and Future Rendering Pipelines", SIGGRAPH 2010.
	 *
	 * The DIRECTIONAL lights (2026-12-27, owner decision; measured on an RTX 3070 Ti at 1280×720: the sun's forward pass took
	 * 1.0 to 6.2 ms of the scene pass, docs/rundb/2026-12-27-rtx-3070-ti-cost-of-the-sun-pass.md). What Unreal Engine 5 and
	 * Unity's HDRP do: the sun is shaded once per pixel, however many surfaces were drawn over one another.
	 *  - Each one is a fullscreen triangle ADDED to the scene colour, by the shader of its shadow map (none, classic,
	 *    cascades: Saphir::LightGenerator::deferredDirectionalFragmentShader()), which states the forward pass's terms with
	 *    the forward pass's functions: shadow filter, clouds, sea, smoke, base lobe. It reads the light's OWN descriptor set.
	 *  - It shades the pixels carrying DeferredDirectionalLightingBit, the materials whose
	 *    Material::Interface::deferredDirectionalLightingEligible() answers true. Every other surface (a clear coat, a foliage
	 *    lit through its leaves) keeps its forward pass.
	 *  - An instance which receives no shadow says so (RefusedShadowsBit).
	 *  - A surface which stands for many (an imposter) publishes how much its normals agree (G low nibble of the material
	 *    properties, LightGenerator::packedNormalAgreement()) and its own depth, in front of its card or behind it.
	 *  - The reactive mask is a second attachment when the scene target has one: the caustics of the sea write it, as the
	 *    forward pass does (a maximum).
	 *  - A light which projects a colour, or a projection of the camera the shader cannot take back to a position
	 *    (DeferredGeometryGLSL::constants()), keeps the forward passes.
	 */
	class EMEN_API DeferredLightResolve final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"DeferredLightResolve"};

			/** @brief The most lights one frame resolves (the size of the per-frame light buffer): 128 until the tiled
			 * culling (2026-10-06). */
			static constexpr uint32_t MaxLights{1024};

			/** @brief The side of a culling tile, in pixels (the compute workgroup is TileSize × TileSize). */
			static constexpr uint32_t TileSize{16};

			/** @brief The 32-bit words of one tile's light mask: one bit per light. */
			static constexpr uint32_t LightWordCount{MaxLights / 32};

			static_assert(MaxLights % 32 == 0, "The tile mask packs the lights by 32.");
			static_assert(TileSize * TileSize >= LightWordCount, "One invocation clears / writes each mask word.");

			/** @brief The bit an eligible surface sets in the LOW nibble of the material-properties R channel. */
			static constexpr uint32_t DeferredLightingBit{1U};

			/** @brief The bit a surface whose directional lights are resolved too sets beside it (bit 1 is the light-face bit). */
			static constexpr uint32_t DeferredDirectionalLightingBit{4U};

			/** @brief The bit a surface which receives no shadow sets beside them (bit 3, the last of the nibble). */
			static constexpr uint32_t RefusedShadowsBit{8U};

			/** @brief The most directional lights one frame resolves: the others keep their forward passes. */
			static constexpr uint32_t MaxDirectionalLights{8};

			/** @brief What the renderer asks of one frame. */
			struct Request
			{
				/** @brief Resolve the point and spot lights, and sort out those which light nothing visible. */
				bool punctualLights{true};
				/** @brief Resolve the directional lights. */
				bool directionalLights{true};
				/** @brief The renderer's global shadow switch. */
				bool shadowMaps{true};
			};

			/**
			 * @brief Constructs the resolve.
			 * @param renderer A reference to the renderer.
			 */
			explicit DeferredLightResolve (Renderer & renderer) noexcept;

			DeferredLightResolve (const DeferredLightResolve & copy) noexcept = delete;
			DeferredLightResolve (DeferredLightResolve && copy) noexcept = delete;
			DeferredLightResolve & operator= (const DeferredLightResolve & copy) noexcept = delete;
			DeferredLightResolve & operator= (DeferredLightResolve && copy) noexcept = delete;

			/**
			 * @brief Destructs the resolve.
			 */
			~DeferredLightResolve ();

			/**
			 * @brief Takes the frame's snapshot of the deferred lights and uploads the point and spot ones, in view space, to the
			 * buffer of the current frame in flight.
			 * @note Call once per frame, before Scenes::Scene::renderOpaque(), which receives skippedLights(). Makes every GPU
			 * resource the frame's record() needs: when it answers false, no light is resolved and record() is not called.
			 * @param sceneTarget A reference to the scene render target.
			 * @param lightSet A reference to the scene's light set.
			 * @param readStateIndex The render state slot the frame draws.
			 * @param viewMatrices A reference to the main camera's view matrices.
			 * @param request A reference to what the renderer asks of this frame.
			 * @return bool True when at least one light is resolved this frame.
			 */
			[[nodiscard]]
			bool prepare (const SceneRenderTarget & sceneTarget, const Scenes::LightSet & lightSet, uint32_t readStateIndex, const ViewMatricesInterface & viewMatrices, const Request & request) noexcept;

			/**
			 * @brief Returns the lights the drawing of the OPAQUE half leaves out: those record() shades, and those which light
			 * nothing the main camera sees.
			 * @note Valid for the target prepare() was given, whatever prepare() answered, until the next prepare().
			 * @return Scenes::SkippedLights
			 */
			[[nodiscard]]
			Scenes::SkippedLights
			skippedLights () const noexcept
			{
				return {
					.deferredPunctual = {m_lights.data(), m_lights.size()},
					.deferredDirectional = {m_directionalLights.data(), m_directionalLights.size()},
					.invisible = {m_invisibleLights.data(), m_invisibleLights.size()}
				};
			}

			/**
			 * @brief Returns the lights the drawing of the TRANSLUCENT halves leaves out: those which light nothing the main
			 * camera sees. The resolve shades opaque surfaces only.
			 * @note Valid like skippedLights().
			 * @return Scenes::SkippedLights
			 */
			[[nodiscard]]
			Scenes::SkippedLights
			skippedTranslucentLights () const noexcept
			{
				return {.deferredPunctual = {}, .deferredDirectional = {}, .invisible = {m_invisibleLights.data(), m_invisibleLights.size()}};
			}

			/** @brief What the last prepare() did with the eligible lights (a console snapshot; the counts are read apart). */
			struct Statistics
			{
				/** @brief The eligible lights (unshadowed, unprojected, enabled point and spot lights). */
				uint32_t eligible{0};
				/** @brief Those whose reach missed the frustum: drawn by nobody. */
				uint32_t invisible{0};
				/** @brief Those beyond their draw distance (AbstractLightEmitter::setDrawDistance()): drawn by nobody. A
				 * shadowed or projected light beyond its own counts here too, though not among the eligible ones. */
				uint32_t distant{0};
				/** @brief Those the resolve shades. */
				uint32_t resolved{0};
				/** @brief The visible ones beyond MaxLights, the farthest: drawn by nobody. */
				uint32_t dropped{0};
				/** @brief The directional lights the resolve shades, apart from every count above. */
				uint32_t directional{0};
			};

			/** @brief One light of a published selection (requestSelection()). */
			struct SelectedLight
			{
				/** @brief The name of the light's entity. */
				std::string entityName;
				/** @brief The name of the light component. */
				std::string componentName;
				/** @brief The entity's creation number in its scene (Scenes::AbstractEntity::creationNumber()). */
				uint64_t entityCreationNumber{0};
				/** @brief The component's link ordinal in its entity (Scenes::Component::Abstract::linkOrdinal()). */
				uint32_t linkOrdinal{0};
				/** @brief True for a spot light, false for a point light. */
				bool isSpot{false};
			};

			/** @brief The lights one prepare() resolved, in light-buffer order (requestSelection()). */
			struct Selection
			{
				/** @brief The resolved lights, in the order of the light buffer the shader reads. */
				std::vector< SelectedLight > lights;
				/** @brief Renderer::renderedFrameSerial() of the frame whose prepare() copied it; 0 = none copied yet. */
				uint64_t frameSerial{0};
				/** @brief The eligible and visible lights that competed for the MaxLights places, that frame. */
				uint32_t visible{0};
			};

			/**
			 * @brief Returns the last selection a prepare() copied, then asks the NEXT prepare() to copy a new one.
			 * @note Thread-safe (the console thread). The render thread copies the selection only when asked (an atomic
			 * request flag, then the copy under m_selectionAccess), so a frame nobody asks about pays nothing. The answer
			 * is therefore one request late: the first call after a start answers frameSerial 0 — call again once a
			 * frame has been rendered. Its frameSerial says which frame it is.
			 * @return Selection
			 */
			[[nodiscard]]
			Selection requestSelection () noexcept;

			/**
			 * @brief Switches the tile culling on or off (the exactness A/B: off, every tile holds every resolved light,
			 * which is the per-pixel loop of before; the two frames must be bit-identical).
			 * @note Thread-safe, read when the next frame is recorded.
			 * @param state The state.
			 */
			void
			enableTileCulling (bool state) noexcept
			{
				m_tileCullingEnabled.store(state, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns whether the tile culling is on.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isTileCullingEnabled () const noexcept
			{
				return m_tileCullingEnabled.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Returns what the last prepare() did with the eligible lights.
			 * @note Thread-safe (written by the render thread, read by the console). Zeros before the first prepare(),
			 * and the last values stay while the renderer does not call prepare() (resolve switched off, no scene).
			 * @return Statistics
			 */
			[[nodiscard]]
			Statistics
			statistics () const noexcept
			{
				return {
					.eligible = m_statisticEligible.load(std::memory_order_relaxed),
					.invisible = m_statisticInvisible.load(std::memory_order_relaxed),
					.distant = m_statisticDistant.load(std::memory_order_relaxed),
					.resolved = m_statisticResolved.load(std::memory_order_relaxed),
					.dropped = m_statisticDropped.load(std::memory_order_relaxed),
					.directional = m_statisticDirectional.load(std::memory_order_relaxed)
				};
			}

			/**
			 * @brief Records the resolve, OUTSIDE any render pass, after the opaque half of the scene pass.
			 * @note Leaves every G-buffer attachment back in its attachment layout, ready for the translucent half.
			 * @param commandBuffer A reference to the command buffer.
			 * @param sceneTarget A reference to the scene render target, the one prepare() was given this frame.
			 * @param readStateIndex The render state slot the frame draws.
			 * @param viewMatrices A reference to the main camera's view matrices.
			 * @param smokeShadow A reference to the smoke which stands between the surfaces and the lights on this frame.
			 * @return bool False when nothing was recorded (no light this frame).
			 */
			[[nodiscard]]
			bool record (const Vulkan::CommandBuffer & commandBuffer, const SceneRenderTarget & sceneTarget, uint32_t readStateIndex, const ViewMatricesInterface & viewMatrices, const SmokeShadow & smokeShadow) noexcept;

			/**
			 * @brief Returns whether a scene target carries every attachment the resolve reads.
			 * @param sceneTarget A reference to the scene render target.
			 * @return bool
			 */
			[[nodiscard]]
			static bool hasGeometryBuffer (const SceneRenderTarget & sceneTarget) noexcept;

			/**
			 * @brief Releases every GPU resource (renderer termination, scene target recreation).
			 */
			void destroy () noexcept;

		private:

			/** @brief A visible eligible light competing for the resolve. */
			struct Candidate
			{
				/** @brief The light (its published block carries everything the buffer needs). */
				const Scenes::Component::AbstractLightEmitter * light{nullptr};
				/** @brief max(0, distance to the camera - radius), the distance for an unbounded light. */
				float rank{0.0F};
				/** @brief The intensity factor of the fade before the draw distance, in ]0, 1] (1 outside the fade). */
				float fade{1.0F};
				/** @brief The position in the light set's walk (points, then spots): the tie-break and the buffer order. */
				uint32_t order{0};
				/** @brief True for a spot light, false for a point light. */
				bool isSpot{false};
			};

			/** @brief What the sorting of the lamps reads of the frame, and what it counts (DeferredLightResolve.cpp). */
			struct PunctualSorting;

			/** @brief Where a lamp stands, read from its published block (DeferredLightResolve.cpp). */
			struct PunctualPlacement;

			/** @brief A directional light the frame resolves. */
			struct DirectionalCandidate
			{
				/** @brief The light, HELD until record() has read its descriptor set: the scene may remove it meanwhile. */
				std::shared_ptr< const Scenes::Component::DirectionalLight > light;
				/** @brief The shadow map it reads, which chooses its pipeline. */
				Saphir::DeferredDirectionalShadow shadow{};
			};

			/** @brief The kinds of shadow map a directional light can read (Saphir::DeferredDirectionalShadow). */
			static constexpr size_t DirectionalShadowCount{3};

			/**
			 * @brief Creates the sampler, the descriptor set layout, the per-frame buffers and the pipeline layout.
			 * @return bool
			 */
			[[nodiscard]]
			bool createSharedResources () noexcept;

			/**
			 * @brief Creates the descriptor set of each frame in flight, with its light and projection buffers bound.
			 * @note One generation per scene target: the sets name the tile masks, which belong to the target.
			 * @pre createSharedResources() succeeded, and the sets of the previous target were retired.
			 * @return bool
			 */
			[[nodiscard]]
			bool createDescriptorSets () noexcept;

			/**
			 * @brief (Re)creates the descriptor sets, the render pass and the framebuffer for the scene target's images. The
			 * pipelines and the tile masks made for the previous target are retired with them.
			 * @param sceneTarget A reference to the scene render target.
			 * @return bool
			 */
			[[nodiscard]]
			bool createTargetResources (const SceneRenderTarget & sceneTarget) noexcept;

			/**
			 * @brief Creates what the point and spot lights alone need of the target: the tile masks and their pipeline. A scene
			 * without lamp never pays them.
			 * @param sceneTarget A reference to the scene render target.
			 * @return bool
			 */
			[[nodiscard]]
			bool createPunctualTargetResources (const SceneRenderTarget & sceneTarget) noexcept;

			/**
			 * @brief Creates a pipeline of the resolve: a fullscreen triangle added to the scene colour.
			 * @pre createTargetResources() succeeded.
			 * @param name The name of the pipeline.
			 * @param fragmentModule A reference to the fragment shader smart pointer.
			 * @param pipelineLayout A reference to the pipeline layout smart pointer.
			 * @param writesReactive Whether the fragment shader writes the reactive mask, when the target has one.
			 * @return std::shared_ptr< Vulkan::GraphicsPipeline > A null pointer on failure.
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::GraphicsPipeline > createResolvePipeline (const char * name, const std::shared_ptr< Vulkan::ShaderModule > & fragmentModule, const std::shared_ptr< Vulkan::PipelineLayout > & pipelineLayout, bool writesReactive) const noexcept;

			/**
			 * @brief Sorts the frame's point and spot lights and uploads those it resolves.
			 * @param lightSet A reference to the scene's light set.
			 * @param readStateIndex The render state slot the frame draws.
			 * @param viewMatrices A reference to the main camera's view matrices.
			 * @param shadowMapsEnabled The renderer's global shadow switch.
			 * @return bool False when a buffer could not be written: no light is resolved.
			 */
			[[nodiscard]]
			bool selectPunctualLights (const Scenes::LightSet & lightSet, uint32_t readStateIndex, const ViewMatricesInterface & viewMatrices, bool shadowMapsEnabled) noexcept;

			/**
			 * @brief Sorts a lamp the resolve can shade: DISTANT beyond its draw distance (AbstractLightEmitter::setDrawDistance()),
			 * INVISIBLE when its reach misses the frustum (an unbounded light never does), else a candidate ranked by its distance to
			 * the camera, minus its reach, and faded over the last metres before its draw distance. Distant and invisible lights are
			 * skipped alike.
			 * @param light A reference to the lamp.
			 * @param placement A reference to where it stands.
			 * @param sorting A reference to the frame's sorting.
			 */
			void sortResolvableLight (const Scenes::Component::AbstractLightEmitter & light, const PunctualPlacement & placement, PunctualSorting & sorting) noexcept;

			/**
			 * @brief Stops at its draw distance a lamp the resolve cannot shade (shadowed, projected): its forward passes are skipped
			 * beyond it, for every opaque batch, by the same set.
			 * @param light A reference to the lamp.
			 * @param placement A reference to where it stands.
			 * @param sorting A reference to the frame's sorting.
			 */
			void sortForwardLight (const Scenes::Component::AbstractLightEmitter & light, const PunctualPlacement & placement, PunctualSorting & sorting) noexcept;

			/**
			 * @brief Keeps the MaxLights closest candidates, in the order of the light set's walk. The others are skipped like the
			 * invisible lights.
			 */
			void keepClosestCandidates () noexcept;

			/**
			 * @brief Copies the kept candidates for the console when it asked for them (requestSelection()).
			 * @pre The light set's mutex is held: the candidates point to its lights.
			 * @param visibleCount The number of candidates before the budget.
			 */
			void answerSelectionRequest (size_t visibleCount) noexcept;

			/**
			 * @brief Chooses the directional lights the frame resolves.
			 * @param lightSet A reference to the scene's light set.
			 * @param readStateIndex The render state slot the frame draws.
			 * @param viewMatrices A reference to the main camera's view matrices.
			 * @param shadowMapsEnabled The renderer's global shadow switch.
			 */
			void selectDirectionalLights (const Scenes::LightSet & lightSet, uint32_t readStateIndex, const ViewMatricesInterface & viewMatrices, bool shadowMapsEnabled) noexcept;

			/**
			 * @brief Makes the pipelines the chosen directional lights need, and publishes the lights which have theirs to the
			 * forward skip. A light whose pipeline cannot be made keeps its forward passes.
			 */
			void prepareDirectionalPipelines () noexcept;

			/**
			 * @brief Returns the pipeline of a kind of directional light, made on the first call.
			 * @param shadow The shadow map the light reads.
			 * @return const Vulkan::GraphicsPipeline * A null pointer when it could not be made.
			 */
			[[nodiscard]]
			const Vulkan::GraphicsPipeline * directionalPipeline (Saphir::DeferredDirectionalShadow shadow) noexcept;

			/**
			 * @brief Records the draws of the directional lights, inside the resolve's render pass.
			 * @param commandBuffer A reference to the command buffer.
			 * @param geometrySet A reference to the frame's G-buffer descriptor set.
			 * @param bindlessSet A reference to the bindless textures' one.
			 * @param sceneTarget A reference to the scene render target.
			 * @param viewMatrices A reference to the main camera's view matrices.
			 * @param smokeShadow A reference to the smoke of the frame.
			 */
			void recordDirectionalLights (const Vulkan::CommandBuffer & commandBuffer, const Vulkan::DescriptorSet & geometrySet, const Vulkan::DescriptorSet & bindlessSet, const SceneRenderTarget & sceneTarget, const ViewMatricesInterface & viewMatrices, const SmokeShadow & smokeShadow) noexcept;

			Renderer & m_renderer;
			std::shared_ptr< Vulkan::Sampler > m_sampler;
			std::shared_ptr< Vulkan::DescriptorSetLayout > m_descriptorSetLayout;
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_descriptorSets;
			std::vector< std::unique_ptr< Vulkan::ShaderStorageBufferObject > > m_lightBuffers;
			/* The colour projections of the lights, one entry per light slot of m_lightBuffers, one buffer per frame in
			 * flight (written only for the lights that project). */
			std::vector< std::unique_ptr< Vulkan::ShaderStorageBufferObject > > m_projectionBuffers;
			std::shared_ptr< Vulkan::PipelineLayout > m_pipelineLayout;
			std::shared_ptr< Vulkan::RenderPass > m_renderPass;
			std::shared_ptr< Vulkan::Framebuffer > m_framebuffer;
			std::shared_ptr< Vulkan::GraphicsPipeline > m_pipeline;
			/** @brief The layout of the directional pipelines: the G-buffer, the light's own set, the bindless textures. */
			std::shared_ptr< Vulkan::PipelineLayout > m_directionalPipelineLayout;
			/** @brief One pipeline per kind of shadow map, made for the first light which needs it. */
			std::array< std::shared_ptr< Vulkan::GraphicsPipeline >, DirectionalShadowCount > m_directionalPipelines;
			/** @brief The kinds whose pipeline could not be made: not tried again before the next target. */
			std::array< bool, DirectionalShadowCount > m_directionalPipelineFailures{};
			/** @brief The tile culling pass (target independent). */
			std::unique_ptr< Vulkan::ComputePipeline > m_cullPipeline;
			/** @brief One tile-mask buffer per frame in flight, sized for the scene target (device local). */
			std::vector< std::unique_ptr< Vulkan::ShaderStorageBufferObject > > m_tileMaskBuffers;
			/** @brief The frame's resolved lights, sorted by address (render thread, MaxLights reserved once: 8 KiB, over
			 * the StaticVector bound of Allocatus Reduxus). */
			std::vector< const Scenes::Component::AbstractLightEmitter * > m_lights;
			/** @brief The frame's invisible lights, sorted by address (render thread only, capacity kept across frames). */
			std::vector< const Scenes::Component::AbstractLightEmitter * > m_invisibleLights;
			/** @brief The frame's visible eligible lights before the selection (render thread only, capacity kept). */
			std::vector< Candidate > m_candidates;
			/** @brief The frame's directional lights, from prepare() to the end of record() (render thread only). */
			Base::StaticVector< DirectionalCandidate, MaxDirectionalLights > m_directionalCandidates;
			/** @brief The same lights, sorted by address, for the forward skip (render thread only). */
			Base::StaticVector< const Scenes::Component::AbstractLightEmitter *, MaxDirectionalLights > m_directionalLights;
			/** @brief What takes the frame's depth back to positions, for the directional lights (render thread only). */
			std::optional< DeferredGeometryGLSL::Constants > m_directionalGeometry;
			/** @brief The scene colour view the framebuffer was made for: a recreated scene target brings a new one (a weak
			 * reference: an expired one can never compare equal to its successor, whatever address it reuses). */
			std::weak_ptr< Vulkan::ImageView > m_targetColorView;
			std::atomic< uint32_t > m_statisticEligible{0};
			std::atomic< uint32_t > m_statisticInvisible{0};
			std::atomic< uint32_t > m_statisticDistant{0};
			std::atomic< uint32_t > m_statisticResolved{0};
			std::atomic< uint32_t > m_statisticDropped{0};
			std::atomic< uint32_t > m_statisticDirectional{0};
			Base::Mutex m_selectionAccess; ///< Protects m_selection.
			/** @brief The selection the console asked for (requestSelection()): written by the render thread in prepare(),
			 * read by the console thread. */
			Selection m_selection EMEN_GUARDED_BY(m_selectionAccess);
			std::atomic< bool > m_tileCullingEnabled{true};
			/** @brief The console asked for a selection: the next prepare() copies it (exchange acq_rel on both sides). */
			std::atomic< bool > m_selectionRequested{false};
			/** @brief The size of the target the render pass was made for. */
			uint32_t m_targetWidth{0};
			uint32_t m_targetHeight{0};
			uint32_t m_tileCountX{0};
			uint32_t m_tileCountY{0};
			bool m_sharedResourcesCreated{false};
			/** @brief The render pass has the reactive mask as its second attachment. */
			bool m_hasReactiveAttachment{false};
			/** @brief The last prepare() dropped lights: the warning is not repeated until a frame fits the budget again
			 * (render thread only). */
			bool m_overflowReported{false};
	};
}
