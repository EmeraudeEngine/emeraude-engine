/*
 * src/Graphics/RenderableInstance/Abstract.hpp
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
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <memory>
#include <source_location>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "FlagTrait.hpp"

/* Local inclusions for usages. */
#include "Constants.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/Renderable/ProgramCacheKey.hpp"
#include "Graphics/SkinnedGeometryProcessor.hpp"
#include "Graphics/Types.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"
#include "Graphics/RenderableInstance/RenderContext.hpp" // IWYU pragma: export (the RenderPassContext / PushConstantContext of the virtual interface every instance type implements)
#include "Graphics/RenderableInstance/RenderStateTracker.hpp" // IWYU pragma: export (render()'s tracker, for every instance type and caller)
#include "StaticVector.hpp"
#include "Vulkan/AccelerationStructureBuilder.hpp" // IWYU pragma: keep (members: std::vector< BLASGeometryInput >, std::unique_ptr< AccelerationStructure / Buffer > need the complete types)
#include "Vulkan/DescriptorSet.hpp" // IWYU pragma: keep (member: std::vector< std::unique_ptr< DescriptorSet > > needs the complete type)
#include "Vulkan/ShaderStorageBufferObject.hpp" // IWYU pragma: keep (member: std::unique_ptr< ShaderStorageBufferObject > needs the complete type)

namespace EmEn
{
	namespace Graphics
	{
		namespace Geometry
		{
			struct LODView;
		}

		namespace RenderTarget
		{
			class Abstract;
		}

		namespace Renderable
		{
			class SkeletalDataTrait;
		}

		class BindlessTextureManager;
		class Renderer;
	}

	namespace Vulkan
	{
		class Buffer;
		class CommandBuffer;
		class DeferredDestructor;
		class DescriptorPool;
		class DescriptorSetLayout;
		class Device;
		class PipelineLayout;
	}

	namespace Saphir
	{
		class Program;
		class SetIndexes;
	}

	namespace Scenes
	{
		namespace Component
		{
			class AbstractLightEmitter;
		}

		class Scene;
		class SceneInstanceTransforms;
	}
}

namespace EmEn::Graphics::RenderableInstance
{
	class PathPoints;

	constexpr uint32_t MatrixBytes{Matrix4Alignment * sizeof(float)};
	constexpr bool MergePushConstants{true};

	/**
	 * @brief Whether a visual component's instance is LIT: the ambient pass and one pass per light, shadows received.
	 * @note ⚠️⚠️ A REQUIRED constructor argument of Scenes::Component::Visual and MultipleVisuals (owner decision
	 * 2026-09-25): the instance used to start with no flag, i.e. UNLIT, and an unlit mesh writes its raw albedo as
	 * radiance — near black. It struck three times (BasicScenery, USD InstanceCluster, then EVERY tree of `terrain`
	 * and `forest`, which only SSGI/RTGI were lighting). Unlit is for content that carries its own light (a sky, a
	 * baked-lighting asset, sprites, particles, debug helpers). setLightingState() still changes it at runtime.
	 */
	enum class Lighting : uint8_t
	{
		/** @brief Drawn once with its own colour: no light, no shadow received. */
		Unlit,
		/** @brief Lit by the scene: ambient/IBL, every light, shadows received. */
		Lit
	};

	/** @brief Renderable instance flag bits. */
	enum EMEN_API RenderableInstanceFlagBits : uint32_t // NOLINT(performance-enum-size): designed for growth — uint32_t reserves bit headroom for future flag additions.
	{
		None = 0U,
		/* NOTE: This word holds CONFIGURATION only (2026-11-16). Three bits were STATE that one thread writes while
		 * the other reads the word, and left it, each to its owner's protocol: bit 0 "the instanced positions are
		 * uploaded" is a member of Multiple under its local-data mutex; bit 1 "broken" and bit 11 "an extra
		 * transformation matrix applies" are atomics of Abstract (isBroken(), publishTransformationMatrix()).
		 * Bits 0, 1 and 11 are unused. A new bit that changes while the scene runs does NOT belong here either.
		 * ⚠️ WHEN the configuration is written — this word, and the draw range, the shadow distance and the shadow
		 * level-of-detail bias beside it: BEFORE the component that owns the instance is linked to its entity (the
		 * setup() of the entity's component builder: no rendering frame can reach the instance yet), or under the
		 * EXCLUSIVE access of the scene (Scenes::Manager::withExclusiveActiveScene(): the console's commands). Never
		 * else: a write on a linked instance races with the frame that reads it, and every bit but the tangent-space
		 * display is read when the instance's programs are generated — changed later, it changes nothing. */
		/** @brief This flag is set when the renderable instance needs to generate a shader with lighting code. */
		EnableLighting = 1U << 2,
		/** @brief This flag disables shadow casting (the instance won't be rendered in shadow maps). */
		DisableShadowCasting = 1U << 3,
		/** @brief This flag disables shadow receiving (the instance won't sample shadow maps during rendering). */
		DisableShadowReceiving = 1U << 4,
		/** @brief This flag is set to update the renderable instance model matrix with rotations only. Useful for sky rendering. */
		UseInfinityView = 1U << 5,
		/**
		 * @brief This flag tells the renderer to not read the depth buffer when drawing this renderable instance.
		 * @todo Convert to Vulkan 1.3 dynamic state (VK_DYNAMIC_STATE_DEPTH_TEST_ENABLE) to avoid pipeline duplication.
		 */
		DisableDepthTest = 1U << 6,
		/**
		 * @brief This flag tells the renderer to not write in the depth buffer when drawing this renderable instance.
		 * @todo Convert to Vulkan 1.3 dynamic state (VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE) to avoid pipeline duplication.
		 */
		DisableDepthWrite = 1U << 7,
		/**
		 * @brief This flag tells the renderer to not read the stencil buffer when drawing this renderable instance.
		 * @todo Convert to Vulkan 1.3 dynamic state (VK_DYNAMIC_STATE_STENCIL_TEST_ENABLE) to avoid pipeline duplication.
		 * @note Currently unused.
		 */
		DisableStencilTest = 1U << 8,
		/**
		 * @brief This flag tells the renderer to not write in the stencil buffer when drawing this renderable instance.
		 * @todo Convert to Vulkan 1.3 dynamic state (VK_DYNAMIC_STATE_STENCIL_OP) to avoid pipeline duplication.
		 * @note Currently unused.
		 */
		DisableStencilWrite = 1U << 9,
		/** @brief [DEBUG] This flag tells the renderer to display tangent space vectors on the render instance. */
		DisplayTBNSpaceEnabled = 1U << 10,
		/** @brief This flag tells disabling the light distance check. */
		DisableLightDistanceCheck = 1U << 12,
		/**
		 * @brief This flag extends the instanced (Multiple) mesh VBO with the previous model
		 * matrix per instance (+4 vec4), for motion vectors on DYNAMIC instanced renderables.
		 * @note Must be set at construction (it fixes the VBO stride). updateLocalData() copies
		 * the current model matrix into the previous slot before overwriting it (one history
		 * step per logic update). Meaningless on Unique and on sprites.
		 */
		EnableInstanceMotionHistory = 1U << 13,
		/**
		 * @brief The instance exists only to be BAKED: it renders into the target whose bake subject it is
		 * (RenderTarget::Abstract::setBakeSubject()) and nowhere else — no view, no probe, no ray tracing.
		 * @note The 64 rotated copies of a tree an imposter atlas is baked from (Scenes::Toolkit::bakeTreeImposter()).
		 */
		BakeOnly = 1U << 14,
		/** @brief The instance never enters the ray-tracing lists (TLAS): an imposter's quad would trace as a frozen,
		 * wrongly facing card. */
		DisableRayTracing = 1U << 15,
		/**
		 * @brief The instance gets no forward pass of a point, spot or line light: lit by the directional lights, the
		 * ambient and the sky only (setPunctualLightingEnabled(false)).
		 * @note A large surface lit forward is redrawn once per light: an island city's ocean under 1708 traffic signals
		 * (owner, 2026-11-01: "the ocean is discarded from the city's lighting").
		 */
		DisablePunctualLighting = 1U << 16
	};

	/**
	 * @brief Returns the construction flags for a lighting state.
	 * @param lighting The lighting state.
	 * @return uint32_t
	 */
	[[nodiscard]]
	constexpr
	uint32_t
	lightingFlags (Lighting lighting) noexcept
	{
		return lighting == Lighting::Lit ? static_cast< uint32_t >(EnableLighting) : static_cast< uint32_t >(None);
	}

	/**
	 * @brief Defines the base of a renderable instance to draw any object in a scene.
	 *
	 * A renderable instance represents a specific instantiation of a Renderable::Interface
	 * ready for drawing in the scene. It holds render state, transformation matrices, and
	 * per-render-target shader program configurations.
	 *
	 * Key responsibilities:
	 * - Manages shader program generation for shadow casting and scene rendering
	 * - Handles push constant configuration for different rendering modes
	 * - Supports GPU instancing, skeletal animation, and multi-layer materials
	 * - Provides TBN space visualization for debugging
	 *
	 * @extends std::enable_shared_from_this Allows safe shared_ptr creation from this pointer.
	 * @extends EmEn::Base::FlagTrait Provides flag-based state management (see RenderableInstanceFlagBits).
	 *
	 * @note Thread safety: This class uses internal mutex locking for GPU memory access.
	 * @note Clarification needed: The necessity of mutex locks (m_GPUMemoryAccess) is unclear
	 *	   and marked with [VULKAN-CPU-SYNC] in the implementation.
	 *
	 * @todo Check for renderable interface already in video memory to reduce preparation time.
	 *
	 * @see Renderable::Interface The underlying renderable data (geometry, materials).
	 * @see RenderTarget::Abstract The destination for rendering operations.
	 * @see Unique For single-instance rendering.
	 * @see Multiple For GPU-instanced rendering with multiple instances.
	 * @version 0.8.35
	 */
	class EMEN_LEAN_API Abstract : public std::enable_shared_from_this< Abstract >, public Base::FlagTrait< uint32_t >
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
			 * @brief Destructs the renderable instance.
			 * @note GPU-visible skinning/RT resources are routed through the renderer's
			 * deferred destructor: an instance can die at runtime (actor death) while
			 * command buffers referencing them are still in flight.
			 */
			~Abstract () override;

			/**
			 * @brief Returns whether this instance is ready to cast shadows.
			 * @param renderTarget A reference to a render target smart pointer.
			 * @param renderer A reference to the graphics renderer (the generation of the material files).
			 * @return bool
			 */
			[[nodiscard]]
			bool isReadyToCastShadows (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Renderer & renderer) const noexcept;

			/**
			 * @brief Returns whether this instance is ready for rendering into a target: ITS OWN programs were made ready
			 * for that target and its current render pass (getReadyForRender() succeeded), not merely "the renderable has
			 * a program".
			 * @note ⚠️ The program cache lives on the RENDERABLE, shared by every instance of it, and an instance's
			 * program keys depend on its own state (depth write, lighting…). Until 2026-10-24 any cached program of the
			 * renderable for the pass made an instance "ready": a missile's smoke trail (depth write off) on the sprite a
			 * smoke grenade had already used was declared ready with no program of its own, and its draws were skipped
			 * ("There is no suitable render program …", ~30 frames per missile).
			 * @note Render thread (the render lists, as getReadyForRender()).
			 * @param renderTarget A reference to a render target smart pointer.
			 * @param renderer A reference to the graphics renderer (the generation of the material files).
			 * @param shadowMapsEnabled Whether the programs of the shadowed lights are needed.
			 * @return bool
			 */
			[[nodiscard]]
			bool isReadyToRender (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Renderer & renderer, bool shadowMapsEnabled) const noexcept;

			/**
			 * @brief Returns whether a rendering program of this instance could not be generated for this render target:
			 * the instance is not prepared for it again — it stays in the other targets, nothing is removed — until the
			 * target's render pass is recreated, Renderer::retryFailedPrograms() is asked, or a new version of a material's file
			 * is drawn (Material::ShaderReloader::generation()).
			 * @note A failed program is not a broken instance (isBroken(): a structural failure, the component is removed).
			 * @note Render thread (the render lists, as getReadyForRender()).
			 * @param renderTarget A reference to a render target smart pointer.
			 * @param renderer A reference to the graphics renderer (its retry count, the generation of the material files).
			 * @return bool
			 */
			[[nodiscard]]
			bool isRefusedForRendering (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Renderer & renderer) const noexcept;

			/**
			 * @brief Returns whether a shadow-casting program of this instance could not be generated for this render
			 * target: the instance casts no shadow there, and is not prepared for it again until the target's render pass
			 * is recreated, Renderer::retryFailedPrograms() is asked, or a new version of a material's file is drawn
			 * (Material::ShaderReloader::generation()). Its rendering is untouched.
			 * @note Render thread (the shadow lists, as getReadyForShadowCasting()).
			 * @param renderTarget A reference to a render target smart pointer.
			 * @param renderer A reference to the graphics renderer (its retry count, the generation of the material files).
			 * @return bool
			 */
			[[nodiscard]]
			bool isRefusedForShadowCasting (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Renderer & renderer) const noexcept;

			/**
			 * @brief Returns whether this renderable instance is unable to get ready for rendering.
			 * @note Any thread: set by the thread that meets the failure (the rendering thread for a program, the logic
			 * thread for instance data), read by both. An atomic of its own, a switch that stands alone.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isBroken () const noexcept
			{
				return m_broken.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Enables the lighting code generation in shaders.
			 * @return Abstract *
			 */
			Abstract *
			enableLighting () noexcept
			{
				this->enableFlag(EnableLighting);

				return this;
			}

			/**
			 * @brief Sets the lighting code generation state in shaders.
			 * @note The symmetric form of enableLighting(), for callers that materialize
			 * meshes of both kinds and carry the choice as data — a mesh whose lighting is
			 * already baked into its vertex colors on unlit materials must stay OFF, or the
			 * ambient/IBL pass (scaled by the background luminance) multiplies it by the sky.
			 * @param state The lighting state.
			 * @return Abstract *
			 */
			Abstract *
			setLightingState (bool state) noexcept
			{
				if ( state )
				{
					this->enableFlag(EnableLighting);
				}
				else
				{
					this->disableFlag(EnableLighting);
				}

				return this;
			}

			/**
			 * @brief Returns whether the lighting code generation is enabled in shaders.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isLightingEnabled () const noexcept
			{
				return this->isFlagEnabled(EnableLighting);
			}

			/**
			 * @brief Disables shadow casting for this instance (won't be rendered in shadow maps).
			 * @return Abstract *
			 */
			Abstract *
			disableShadowCasting () noexcept
			{
				this->enableFlag(DisableShadowCasting);
				this->markSelectionChanged();

				return this;
			}

			/**
			 * @brief Returns whether shadow casting is disabled for this instance.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isShadowCastingDisabled () const noexcept
			{
				return this->isFlagEnabled(DisableShadowCasting);
			}

			/**
			 * @brief Marks the instance as bake-only (see RenderableInstanceFlagBits::BakeOnly).
			 * @return Abstract *
			 */
			Abstract *
			setBakeOnly () noexcept
			{
				this->enableFlag(BakeOnly);
				this->markSelectionChanged();

				return this;
			}

			/**
			 * @brief Returns whether the instance is bake-only.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isBakeOnly () const noexcept
			{
				return this->isFlagEnabled(BakeOnly);
			}

			/**
			 * @brief Keeps the instance out of the ray-tracing lists.
			 * @return Abstract *
			 */
			Abstract *
			disableRayTracing () noexcept
			{
				this->enableFlag(DisableRayTracing);
				this->markSelectionChanged();

				return this;
			}

			/**
			 * @brief Returns whether the instance is kept out of the ray-tracing lists.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isRayTracingDisabled () const noexcept
			{
				return this->isFlagEnabled(DisableRayTracing);
			}

			/**
			 * @brief Restricts where the instance is drawn to a range of distances from the camera of the target, in
			 * metres. Far = 0 means no far limit. Default [0, 0]: drawn at every distance.
			 * @note The switch between a mesh and its imposter (owner decision 2026-09-23): the mesh visual says
			 * [0, d], its imposter sibling [d, 0]. The ray-tracing lists honour the far limit too — what is no longer
			 * drawn as a mesh no longer shows in reflections either. Distance to the instance's ENTITY position.
			 * @param nearDistance The distance under which the instance is not drawn.
			 * @param farDistance The distance beyond which the instance is not drawn, 0 for none.
			 * @return Abstract *
			 */
			Abstract *
			setDrawDistanceRange (float nearDistance, float farDistance) noexcept
			{
				m_drawNearDistance = nearDistance > 0.0F ? nearDistance : 0.0F;
				m_drawFarDistance = farDistance > 0.0F ? farDistance : 0.0F;
				this->markSelectionChanged();

				return this;
			}

			/**
			 * @brief Returns whether a distance falls outside the draw range.
			 * @param distance The distance from the target's camera.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isOutsideDrawDistanceRange (float distance) const noexcept
			{
				return distance < m_drawNearDistance || ( m_drawFarDistance > 0.0F && distance > m_drawFarDistance );
			}

			/**
			 * @brief Returns whether a distance lies beyond the far draw limit.
			 * @param distance The distance from the target's camera.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isBeyondDrawDistance (float distance) const noexcept
			{
				return m_drawFarDistance > 0.0F && distance > m_drawFarDistance;
			}

			/**
			 * @brief Returns the distance from the target's camera under which the instance is not drawn, in metres.
			 * @return float
			 */
			[[nodiscard]]
			float
			drawNearDistance () const noexcept
			{
				return m_drawNearDistance;
			}

			/**
			 * @brief Returns the distance from the target's camera beyond which the instance is not drawn, in metres, 0 for none.
			 * @return float
			 */
			[[nodiscard]]
			float
			drawFarDistance () const noexcept
			{
				return m_drawFarDistance;
			}

			/**
			 * @brief Limits shadow casting to a distance from the VIEWER (the main camera): beyond it, the instance is
			 * left out of every shadow map. 0 means no limit (the default).
			 * @note The shadow map of a sun can cover kilometres; a forest there puts every tree into it, at a cost
			 * that can exceed the whole view (measured on `terrain`, 2026-09-23: 3.24 billion shadow triangles for
			 * 1.09 billion in view). Far trees cast shadows a metre-per-texel map cannot resolve anyway. The
			 * distance is measured to the instance's ENTITY position, so for a cell of instances it is the cell's.
			 * @param distance The distance in metres, 0 for no limit.
			 * @return Abstract *
			 */
			Abstract *
			setShadowCastingDistance (float distance) noexcept
			{
				m_shadowCastingDistance = distance > 0.0F ? distance : 0.0F;
				this->markSelectionChanged();

				return this;
			}

			/**
			 * @brief Returns the distance from the viewer beyond which the instance casts no shadow, 0 for no limit.
			 * @return float
			 */
			[[nodiscard]]
			float
			shadowCastingDistance () const noexcept
			{
				return m_shadowCastingDistance;
			}

			/**
			 * @brief Returns how many times a setting the render lists SELECT the instance on was written: its draw and shadow
			 * distances, its shadow casting, its ray tracing, its bake-only mark.
			 * @note The scene keeps a copy of them (Scenes::DrawTable). ⚠️ The instance does not know its entity: whoever
			 * changes one of them on an instance already in a scene calls requestLogics() on the entity, else a static entity at rest
			 * only shows the change once the scene's patrol noticed it, about a second later. A node shows it at the next cycle.
			 * @note Like the settings it counts: written before the component is linked, or under the exclusive access of the
			 * scene (Scenes::Manager::withExclusiveActiveScene()).
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			selectionVersion () const noexcept
			{
				return m_selectionVersion;
			}

			/**
			 * @brief Draws the instance's SHADOW this many levels of detail coarser than the level the shadow pass
			 * selects, down to the coarsest level the renderable holds (Renderable::Abstract::levelOfDetailCount()).
			 * 0 means the selected level (the default).
			 * @note The shadow cascades are GEOMETRY-bound, not fill-bound (measured on `terrain`, 2026-09-24:
			 * halving the resolution saved 15 %), so fewer caster triangles is the lever. A renderable can keep its
			 * coarsest levels for its shadow: setShadowOnlyLevelOfDetailCount().
			 * @param bias The number of extra levels.
			 * @return Abstract *
			 */
			Abstract *
			setShadowLevelOfDetailBias (uint32_t bias) noexcept
			{
				m_shadowLevelOfDetailBias = bias;

				return this;
			}

			/**
			 * @brief Returns how many levels of detail coarser than the selected one the shadow is drawn with.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			shadowLevelOfDetailBias () const noexcept
			{
				return m_shadowLevelOfDetailBias;
			}

			/**
			 * @brief Keeps the last levels of detail of the renderable for the SHADOW: the view never selects them.
			 * 0 means that the view goes through every level (the default).
			 * @note For a level whose silhouette is good enough for a shadow but not for the eye: the coarsest trees of
			 * `terrain` lost 20 % of their light, seen from above (2026-12-25).
			 * @param count The number of levels, from the coarsest. The view always keeps the finest one.
			 * @return Abstract *
			 */
			Abstract *
			setShadowOnlyLevelOfDetailCount (uint32_t count) noexcept
			{
				m_shadowOnlyLevelOfDetailCount = count;

				return this;
			}

			/**
			 * @brief Returns how many levels of detail, from the coarsest, only the shadow is drawn with.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			shadowOnlyLevelOfDetailCount () const noexcept
			{
				return m_shadowOnlyLevelOfDetailCount;
			}

			/** @brief One layer of the renderable, and how many levels of detail coarser than the others the view draws it. */
			struct LayerLevelOfDetailBias final
			{
				/** @brief The layer. */
				uint32_t layerIndex{0};
				/** @brief The number of extra levels, 0 for the level of the other layers. */
				uint32_t levels{0};
			};

			/**
			 * @brief Draws ONE layer of the renderable coarser than the others in the view, down to the coarsest level it holds.
			 * @note The picture of a far tree takes its leaves from one level and its branches from a coarser one
			 * (Scenes::Toolkit::bakeTreeImposter()): no geometry of its own.
			 * @note To set before the instance is drawn. The shadow passes and ray tracing do not read it.
			 * @param bias The layer and its extra levels. The default draws every layer with the selected level.
			 * @return Abstract *
			 */
			Abstract *
			setLayerLevelOfDetailBias (LayerLevelOfDetailBias bias) noexcept
			{
				m_layerLevelOfDetailBias = bias;

				return this;
			}

			/**
			 * @brief Returns the layer drawn coarser than the others in the view (setLayerLevelOfDetailBias()).
			 * @return LayerLevelOfDetailBias
			 */
			[[nodiscard]]
			LayerLevelOfDetailBias
			layerLevelOfDetailBias () const noexcept
			{
				return m_layerLevelOfDetailBias;
			}

			/**
			 * @brief Returns whether shadow casting is enabled for this instance.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isShadowCastingEnabled () const noexcept
			{
				return this->isFlagDisabled(DisableShadowCasting);
			}

			/**
			 * @brief Disables shadow receiving for this instance (won't sample shadow maps during rendering).
			 * @return Abstract *
			 */
			Abstract *
			disableShadowReceiving () noexcept
			{
				this->enableFlag(DisableShadowReceiving);

				return this;
			}

			/**
			 * @brief Returns whether shadow receiving is disabled for this instance.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isShadowReceivingDisabled () const noexcept
			{
				return this->isFlagEnabled(DisableShadowReceiving);
			}

			/**
			 * @brief Returns whether shadow receiving is enabled for this instance.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isShadowReceivingEnabled () const noexcept
			{
				return this->isFlagDisabled(DisableShadowReceiving);
			}

			/**
			 * @brief Defines whether the instance should be rendered with the infinite view matrix.
			 * @param state The state.
			 * @return Abstract *
			 */
			Abstract *
			setUseInfinityView (bool state) noexcept
			{
				if ( state )
				{
					this->enableFlag(UseInfinityView);
				}
				else
				{
					this->disableFlag(UseInfinityView);
				}

				return this;
			}

			/**
			 * @brief Returns whether the instance should be rendered with the infinite view matrix.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isUsingInfinityView () const noexcept
			{
				return this->isFlagEnabled(UseInfinityView);
			}

			/**
			 * @brief Disables the depth test with this instance.
			 * @param state The state.
			 * @return Abstract *
			 */
			Abstract *
			disableDepthTest (bool state) noexcept
			{
				if ( state )
				{
					this->enableFlag(DisableDepthTest);
				}
				else
				{
					this->disableFlag(DisableDepthTest);
				}

				return this;
			}

			/**
			 * @brief Returns whether the depth test is disabled with this instance.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDepthTestDisabled () const noexcept
			{
				return this->isFlagEnabled(DisableDepthTest);
			}

			/**
			 * @brief Disables the depth writing with this instance.
			 * @param state The state.
			 * @return Abstract *
			 */
			Abstract *
			disableDepthWrite (bool state) noexcept
			{
				if ( state )
				{
					this->enableFlag(DisableDepthWrite);
				}
				else
				{
					this->disableFlag(DisableDepthWrite);
				}

				return this;
			}

			/**
			 * @brief Returns whether the depth writes is disabled with this instance.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDepthWriteDisabled () const noexcept
			{
				return this->isFlagEnabled(DisableDepthWrite);
			}

			/**
			 * @brief Returns whether a layer floats before the surfaces and is none: the G-buffer keeps the surface behind it, and it takes the air in front
			 * of it when it is drawn (AirGrid).
			 * @note An emissive overlay (Material::Interface::writesGeometryBuffer() false, a beam), or a BLENDED sprite which writes no depth (a smoke, a
			 * flame, a spark). A sprite which writes the depth is a surface (a figure standing in the scene): what reads the G-buffer finds the two together.
			 * @param layerIndex The layer of the renderable.
			 * @return bool
			 */
			[[nodiscard]]
			bool isFloatingOverlay (uint32_t layerIndex) const noexcept;

			/**
			 * @brief Enables the display of TBN space.
			 * @note Enabling re-arms an instance whose TBN space program was refused (a geometry without a vertex tangent
			 * space, a failed generation): the next frame tries once more.
			 * @warning Configuration: in the component builder's setup (before the link), or under the scene's exclusive
			 * access — the console's enableTBN command (the note of RenderableInstanceFlagBits).
			 * @see geometryLacksTangentSpace()
			 * @param state The state.
			 * @return Abstract *
			 */
			Abstract *
			enableDisplayTBNSpace (bool state) noexcept
			{
				if ( state )
				{
					m_TBNSpaceRefused.store(false);

					this->enableFlag(DisplayTBNSpaceEnabled);
				}
				else
				{
					this->disableFlag(DisplayTBNSpaceEnabled);
				}

				return this;
			}

			/**
			 * @brief Returns whether the display of TBN space is enabled.
			 * @note False once its program was refused (see enableDisplayTBNSpace()): a refused instance is never retried
			 * frame after frame.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDisplayTBNSpaceEnabled () const noexcept
			{
				return this->isFlagEnabled(DisplayTBNSpaceEnabled) && !m_TBNSpaceRefused.load();
			}

			/**
			 * @brief Returns whether the renderable is loaded and its geometry has NO tangent space in its vertex buffer,
			 * which the TBN space display needs.
			 * @note False while the renderable is still loading (unknown yet): getReadyForTBNSpace() decides then.
			 * @return bool
			 */
			[[nodiscard]]
			bool geometryLacksTangentSpace () const noexcept;

			/**
			 * @brief Disables the light distance check.
			 * @return Abstract *
			 */
			Abstract *
			disableLightDistanceCheck () noexcept
			{
				this->enableFlag(DisableLightDistanceCheck);

				return this;
			}

			/**
			 * @brief Returns the light distance check is disabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isLightDistanceCheckDisabled () const noexcept
			{
				return this->isFlagEnabled(DisableLightDistanceCheck);
			}

			/**
			 * @brief Returns the light distance check is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isLightDistanceCheckEnabled () const noexcept
			{
				return this->isFlagDisabled(DisableLightDistanceCheck);
			}

			/**
			 * @brief Keeps the instance out of the point, spot and line lights (false), or lets them light it (true, the
			 * default). Out of them, its forward light passes are the directional lights' only
			 * (Scenes::Scene::renderLightedSelection()), the ambient and the sky unchanged.
			 * @note The FORWARD passes only: an opaque instance whose material the deferred resolve shades
			 * (Material::Interface::deferredLightingEligible()) still receives the resolved lights. Meant for the
			 * translucent surfaces lit forward, an ocean first (a scene's sea: Scenes::Scene::setSeaLevelPunctualLighting()).
			 * @note Set it before the instance is drawn (build time): the render thread reads it every frame.
			 * @param state The state.
			 * @return Abstract *
			 */
			Abstract *
			setPunctualLightingEnabled (bool state) noexcept
			{
				if ( state )
				{
					this->disableFlag(DisablePunctualLighting);
				}
				else
				{
					this->enableFlag(DisablePunctualLighting);
				}

				return this;
			}

			/**
			 * @brief Returns whether the instance is kept out of the point, spot and line lights (setPunctualLightingEnabled()).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isPunctualLightingDisabled () const noexcept
			{
				return this->isFlagEnabled(DisablePunctualLighting);
			}

			/**
			 * @brief Returns the renderable pointer.
			 * @return const Renderable::Interface *
			 */
			[[nodiscard]]
			const Renderable::Abstract *
			renderable () const noexcept
			{
				return m_renderable.get();
			}

			/**
			 * @brief Returns how many instances one draw of this renderable instance submits.
			 * @note The public face of the protected instanceCount(), for the render statistics
			 * (Scene::viewRenderStatistics()).
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			drawnInstanceCount () const noexcept
			{
				return this->instanceCount();
			}

			/**
			 * @brief Creates GPU resources for skeletal skinning (SSBO, descriptor pool, descriptor sets).
			 * @note The SSBO is split into @a sectionCount sections (one per frame in flight), each
			 * with its own descriptor set on a fixed offset/range. The pose is uploaded ONCE per
			 * rendered frame into the section of the frame being recorded, so the shadow pass and
			 * the scene pass of a same frame always skin with the SAME pose — a single-copy SSBO
			 * written from the logic thread used to desynchronize them (whole-body self-shadowing
			 * flicker on fast animations).
			 * @param device A reference to the Vulkan device.
			 * @param descriptorSetLayout The descriptor set layout (must match the pipeline layout).
			 * @param boneCount The number of bone matrices.
			 * @param sectionCount The number of buffer sections, i.e. Renderer::framesInFlight().
			 * @return bool
			 */
			bool createSkinningResources (const std::shared_ptr< Vulkan::Device > & device, const std::shared_ptr< Vulkan::DescriptorSetLayout > & descriptorSetLayout, uint32_t boneCount, uint32_t sectionCount) noexcept;

			/**
			 * @brief Publishes the pose of one logic cycle into a render state slot, for the render thread (CPU side only).
			 * @note ⚠️ LOGIC thread only, from a component's publishStateForRendering(): the slot is the one the logic writes,
			 * never the one a frame reads (Scene::publishStateForRendering(), the render state triple buffer). A frame then
			 * draws a body and its pose of the SAME cycle. Until 2026-12-30 the pose had one staging of its own, taken when
			 * the frame recorded its first draw: the pose could be one cycle ahead of the body.
			 * @param writeStateIndex The render state slot to write.
			 * @param matrices The skinning matrices of the pose. The previous pose is the business of flushSkinningMatrices().
			 */
			void publishSkinningMatrices (uint32_t writeStateIndex, const std::vector< Base::Math::Matrix< 4, float > > & matrices) noexcept;

			/**
			 * @brief Returns whether skinning GPU resources are available.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasSkinningResources () const noexcept
			{
				/* NOTE: Any thread. The rendering thread creates the buffer and its descriptor sets, THEN publishes them
				 * (createSkinningResources()). */
				return m_skinningResourcesPublished.load(std::memory_order_acquire);
			}

			/**
			 * @brief Sets the frame cursor used to select the skinning SSBO section of the frame
			 * being recorded and to deduplicate the per-frame pose upload.
			 * @note Called ONCE per frame by the Renderer, on the render thread, before any
			 * command recording. Read on the same thread by flushSkinningMatrices().
			 * @param frameCursor A monotonic rendered-frame counter (NOT the cyclic in-flight index).
			 */
			static
			void
			setSkinningFrameCursor (uint64_t frameCursor) noexcept
			{
				s_skinningFrameCursor = frameCursor;
			}

			/**
			 * @brief Creates the per-instance ray-tracing resources for skinned geometry:
			 * the skinned-mirror vertex buffer, the refit-able BLAS and its update scratch.
			 * @details The BLAS is initially built from the SOURCE VBO (bind pose — valid
			 * data; the mirror holds garbage until the first compute dispatch), then refit
			 * every frame from the mirror buffer. Idempotent: returns true when already created.
			 * @note Requires skinning resources (bone matrices SSBO) and an indexed or
			 * non-indexed TriangleList geometry. Two instances sharing the same geometry
			 * each get their own mirror and BLAS (different poses).
			 * @param builder A reference to the renderer's acceleration structure builder.
			 * @param geometry A reference to the instance's geometry.
			 * @return bool
			 */
			[[nodiscard]]
			bool createRTSkinnedGeometryResources (Vulkan::AccelerationStructureBuilder & builder, const Geometry::Interface & geometry) noexcept;

			/**
			 * @brief Returns whether the per-instance RT skinned geometry resources exist.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasRTSkinnedGeometry () const noexcept
			{
				return m_rtSkinnedBLAS != nullptr;
			}

			/**
			 * @brief Returns the per-instance refit-able BLAS (skinned geometry), or nullptr.
			 * @return const Vulkan::AccelerationStructure *
			 */
			[[nodiscard]]
			const Vulkan::AccelerationStructure *
			rtSkinnedBLAS () const noexcept
			{
				return m_rtSkinnedBLAS.get();
			}

			/**
			 * @brief Returns the BLAS refit geometry inputs (vertex data = mirror buffer).
			 * @return const std::vector< Vulkan::BLASGeometryInput > &
			 */
			[[nodiscard]]
			const std::vector< Vulkan::BLASGeometryInput > &
			rtRefitInputs () const noexcept
			{
				return m_rtRefitInputs;
			}

			/**
			 * @brief Returns the aligned device address of the BLAS update scratch buffer.
			 * @return VkDeviceAddress
			 */
			[[nodiscard]]
			VkDeviceAddress
			rtRefitScratchAddress () const noexcept
			{
				return m_rtRefitScratchAddress;
			}

			/**
			 * @brief Returns the device address of the skinned-mirror vertex buffer.
			 * @note This is what GPUMeshMetaData.vertexBufferAddress must point to for
			 * skinned instances (RT hit shading reads the CURRENT pose, not the bind pose).
			 * @return VkDeviceAddress
			 */
			[[nodiscard]]
			VkDeviceAddress
			rtMirrorBufferAddress () const noexcept
			{
				return m_rtSkinningPushConstants.dstAddress;
			}

			/**
			 * @brief Returns the ready-made push constants for the skinning mirror dispatch.
			 * @return const SkinnedGeometryProcessor::PushConstants &
			 */
			[[nodiscard]]
			const SkinnedGeometryProcessor::PushConstants &
			rtSkinningPushConstants () const noexcept
			{
				return m_rtSkinningPushConstants;
			}

			/**
			 * @brief Uploads the pose of a render state slot into the SSBO section of the frame being recorded,
			 * once per frame (deduplicated on the frame cursor), and selects the descriptor set
			 * to bind. Render thread only, called by the bind sites (scene, shadow, TBN passes)
			 * and by the RT skinned-mirror recording (SceneMetaData::recordTLASBuild) — the
			 * dedup guarantees RT and raster skin with the exact same pose.
			 * @note Uploading once per frame is the WHOLE fix: every pass of a frame then reads
			 * the same section, whatever the logic thread publishes meanwhile.
			 * @note It also fills the previous-pose half of the staging with the pose the previous
			 * rendered frame skinned with (zero pose velocity when the instance was not uploaded on
			 * the immediately previous frame): motion vectors per RENDERED frame, never per logic tick.
			 * @param readStateIndex The render state slot the frame latched. The same one for every call of a frame: the first
			 * one decides.
			 * @return const Vulkan::DescriptorSet *
			 */
			[[nodiscard]]
			const Vulkan::DescriptorSet * flushSkinningMatrices (uint32_t readStateIndex) const noexcept;

			/**
			 * @brief Prepares the renderable instance for shadow casting.
			 *
			 * Generates shadow casting shader programs for each material layer.
			 * Programs are cached per render target.
			 *
			 * @param renderTarget A reference to the shadow map render target.
			 * @param renderer A writable reference to the graphics renderer for shader generation.
			 * @return true if preparation succeeded or is pending (renderable not ready yet).
			 * @return false if an error occurred (instance marked as broken).
			 *
			 * @note Returns true immediately if renderable is not ready for instantiation.
			 *	   A loading event will trigger another call when ready.
			 *
			 * @see castShadows() To render after preparation.
			 * @version 0.8.35
			 */
			[[nodiscard]]
			bool getReadyForShadowCasting (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, Renderer & renderer) noexcept;

			/**
			 * @brief Prepares the renderable instance for scene rendering.
			 *
			 * Generates shader programs for each requested render pass type and material layer.
			 * Programs are cached per render target.
			 *
			 * @param scene A reference to the scene (for lighting and environment info).
			 * @param renderTarget A reference to the render target.
			 * @param renderPassTypes A list of render pass types to prepare (e.g., Opaque, Transparent).
			 * @param renderer A writable reference to the graphics renderer for shader generation.
			 * @param shadowMapsEnabled Whether renderPassTypes holds the passes of the shadowed lights (isReadyToRender()).
			 * @return true if preparation succeeded or is pending (renderable not ready yet).
			 * @return false if an error occurred (instance marked as broken).
			 *
			 * @note Returns true immediately if renderable is not ready for instantiation.
			 *	   A loading event will trigger another call when ready.
			 * @note Also generates TBN space visualization program if DisplayTBNSpaceEnabled flag is set.
			 *
			 * @see render() To render after preparation.
			 * @see getReadyForShadowCasting() For shadow map preparation.
			 * @version 0.8.35
			 */
			[[nodiscard]]
			bool getReadyForRender (const Scenes::Scene & scene, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Base::StaticVector< RenderPassType, MaxPassCount > & renderPassTypes, Renderer & renderer, bool shadowMapsEnabled) noexcept;

			/**
			 * @brief Ensures TBN space debug programs are generated and cached for this instance.
			 * @note Called on-demand when TBN rendering is requested, since the flag may be
			 * enabled after the initial getReadyForRender() call.
			 * @param renderTarget The render target to prepare for.
			 * @param renderer The renderer for shader compilation.
			 * @return True if TBN programs are ready, false on failure.
			 */
			[[nodiscard]]
			bool getReadyForTBNSpace (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, Renderer & renderer) noexcept;

			/**
			 * @brief Sets the renderable instance broken from a child class.
			 * @note This is the release version.
			 */
			void
			setBroken () noexcept
			{
				m_broken.store(true, std::memory_order_relaxed);
			}

			/**
			 * @brief Sets the renderable instance broken from a child class.
			 * @note This is the debug version. The message is traced when the instance BECOMES broken: a call for an
			 * instance already broken traces nothing (the scene's per-frame checks call it again at every frame).
			 * @param errorMessage Trace an error message.
			 * @param location If a message has to be traced, this passes the location. Default auto-generated by the
			 * mighty C++ STL.
			 */
			void setBroken (const std::string & errorMessage, const std::source_location & location = std::source_location::current()) noexcept;

			/**
			 * @brief Sets a CONSTANT local transformation matrix to apply just before render, in every render state slot.
			 * @note For a transform set once while the scene is built (a debug helper's scale, a definition's scale). A
			 * transform that changes while the scene runs goes through publishTransformationMatrix(): this one writes the
			 * slot the render thread may be reading.
			 * @param transformationMatrix A reference to a matrix 4x4.
			 */
			void
			setTransformationMatrix (const Base::Math::Matrix< 4, float > & transformationMatrix) noexcept
			{
				m_transformationMatrices.fill(transformationMatrix);

				m_transformationMatrixApplies.store(true, std::memory_order_release);
			}

			/**
			 * @brief Publishes the local transformation matrix of one logic tick, for the render thread.
			 * @note ⚠️ LOGIC thread only, from a component's publishStateForRendering(): the slot is the one the logic
			 * writes, never the one a frame reads (Scene::publishStateForRendering(), the render state triple buffer).
			 * This is what lets a transform change every tick without racing the frame and, through the
			 * instance-transforms SSBO, report a real previous model matrix (Scenes::Component::Beam places its unit
			 * segment this way).
			 * @param writeStateIndex The render state slot to write.
			 * @param transformationMatrix A reference to a matrix 4x4.
			 */
			void
			publishTransformationMatrix (uint32_t writeStateIndex, const Base::Math::Matrix< 4, float > & transformationMatrix) noexcept
			{
				if ( writeStateIndex >= m_transformationMatrices.size() ) [[unlikely]]
				{
					return;
				}

				m_transformationMatrices[writeStateIndex] = transformationMatrix;

				/* NOTE: Stored AFTER the slot (release): a frame that sees it (acquire, applyLocalTransformation()) reads
				 * a slot the logic thread is not writing — its own latched one. */
				m_transformationMatrixApplies.store(true, std::memory_order_release);
			}

			/**
			 * @brief Returns the local transformation matrix of a render state slot.
			 * @param readStateIndex The render state slot the frame reads.
			 * @return const Base::Math::Matrix< 4, float > &
			 */
			[[nodiscard]]
			const Base::Math::Matrix< 4, float > &
			transformationMatrix (uint32_t readStateIndex) const noexcept
			{
				return m_transformationMatrices[readStateIndex % m_transformationMatrices.size()];
			}

			/**
			 * @brief Multiplies a model matrix by this instance's LOCAL transform: the author's transformation matrix
			 * (when one was set), then the unit of the MESH it draws — its renderable's uniform scale, the
			 * `UniformScale` of a mesh definition.
			 * @note THE single site of that composition: the push-constant paths, the instance-transforms SSBO and
			 * the ray-tracing TLAS all go through it, so the rasterized and the traced geometry cannot disagree.
			 * Before 2026-09-28 a mesh's uniform scale was applied by Toolkit::generateRenderableInstance() alone, on
			 * the ENTITY (lost by every Visual built through a component builder, and mixed with the author's scale).
			 * @note ⚠️ A SPRITE's uniform scale is NOT applied: the store's sprite definitions carry values (×64) that
			 * were never drawn — only the culling radius used them. Engine item `sprite-uniform-scale`.
			 * @param modelMatrix The world model matrix of the instance, multiplied in place.
			 * @param readStateIndex The render state slot the frame reads (the author's transformation matrix is
			 * published per slot, publishTransformationMatrix()).
			 */
			void applyLocalTransformation (Base::Math::Matrix< 4, float > & modelMatrix, uint32_t readStateIndex) const noexcept;

			/**
			 * @brief Returns the WORLD model matrix of this instance at a world frame: the frame's own matrix, or for a
			 * sprite a billboard facing the camera — fully, or around +Y only for an upright sprite
			 * (Renderable::Abstract::isUprightSprite()). THE single choice of the push-constant paths and the
			 * instance-transforms SSBO.
			 * @param worldCoordinates The world frame of the instance.
			 * @param cameraPosition The camera world position (the billboard's target).
			 * @return Base::Math::Matrix< 4, float >
			 */
			[[nodiscard]]
			Base::Math::Matrix< 4, float > worldModelMatrix (const Base::Math::CartesianFrame< float > & worldCoordinates, const Base::Math::Vector< 3, float > & cameraPosition) const noexcept;

			/**
			 * @brief Stages this instance's transforms into the scene instance transforms SSBO and retains the slot.
			 * @note Non-instanced path only (instanced renderables carry their model matrices in a VBO).
			 * Called by Scene::prepareRender() during render list population; the retained slot is
			 * consumed by the draws recorded until the next prepareRender(). The model matrix
			 * computation mirrors Unique::pushMatricesForRendering().
			 * @param instanceTransforms A reference to the scene instance transforms manager.
			 * @param worldCoordinates A pointer to the world coordinates of the instance. nullptr means origin.
			 * @param cameraPosition A reference to the camera world position (sprite billboard orientation).
			 * @param readStateIndex The render state slot the frame reads (the published local transformation).
			 * @param advanceHistory Whether this staging advances the model matrix history
			 * (motion vectors). Only the PRIMARY view target staging advances it — one advance
			 * per rendered frame, so previousModel is the matrix of the previous rendered frame.
			 * Render-to-texture stagings must pass false.
			 */
			void stageInstanceTransforms (Scenes::SceneInstanceTransforms & instanceTransforms, const Base::Math::CartesianFrame< float > * worldCoordinates, const Base::Math::Vector< 3, float > & cameraPosition, uint32_t readStateIndex, bool advanceHistory) noexcept;

			/**
			 * @brief Attaches the points this instance's vertex stage pulls (a Scenes::Component::Path), staged right after
			 * its instance-transforms entry. nullptr (the default) for every instance with vertices of its own.
			 * @note Call it before the instance is linked to a scene: the render thread reads it without a lock.
			 * @param pathPoints A reference to the points holder smart pointer.
			 */
			void
			setPathPoints (const std::shared_ptr< PathPoints > & pathPoints) noexcept
			{
				m_pathPoints = pathPoints;
			}

			/**
			 * @brief Returns whether the scene pass has something to draw for this instance in a render state slot: always,
			 * except a pulled-vertex instance (a path) that is hidden, empty or drawn by the debug overlay.
			 * @note Render thread. Its instance-transforms staging still happens (the debug overlay's copy comes from it).
			 * @param readStateIndex The frame's read slot.
			 * @return bool
			 */
			[[nodiscard]]
			bool isDrawnInScene (uint32_t readStateIndex) const noexcept;

			/**
			 * @brief Returns whether the instance's vertices are PULLED from its points (a path, a beam: setPathPoints()).
			 * @note Such an instance is built from its entry in the instance-transforms SSBO: a target that does not read it
			 * (a cubemap) cannot draw it.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isPulledVertexInstance () const noexcept
			{
				return m_pathPoints != nullptr;
			}

			/**
			 * @brief Returns the instance transforms SSBO slot staged for the current render pass.
			 * @note Only meaningful on the non-instanced path, between two Scene::prepareRender() calls.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			instanceTransformsSlot () const noexcept
			{
				return m_instanceTransformsSlot;
			}

			/**
			 * @brief Returns whether instanceTransformsSlot() was staged in the frame being rendered.
			 * @note False for an instance culled this frame: its slot, from an older frame, names another entry now.
			 * @param frameSerial The frame's serial number (Scenes::SceneInstanceTransforms::frameSerial()).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isInstanceTransformsSlotStaged (uint64_t frameSerial) const noexcept
			{
				return m_instanceTransformsFrameSerial == frameSerial;
			}

			/**
			 * @brief Draws the instance into a shadow map.
			 *
			 * Renders the instance for shadow casting using a simplified pipeline:
			 * 1. Binds the shadow casting graphics pipeline
			 * 2. Optionally binds view UBO for GPU instancing
			 * 3. Configures push constants via pushMatricesForShadowCasting()
			 * 4. Issues the draw command
			 *
			 * @param readStateIndex The render state-valid index to read data (for double/triple buffering).
			 * @param renderTarget A reference to the shadow map render target.
			 * @param frameIndex The frame in flight being recorded (Renderer::currentFrameIndex()): selects the material's descriptor set.
			 * @param lodView The view of the MAIN camera — the receiver's — from
			 * which an adaptive geometry (a terrain) picks its level of detail, so that the caster is the
			 * very mesh the surface it shadows is drawn with. The shadow target's own frustum still
			 * decides what the map contains. See Geometry::Interface::prepareAdaptiveRendering().
			 * @param layerIndex The renderable layer index (for multi-layer materials).
			 * @param worldCoordinates A pointer to the world coordinates of the instance. nullptr means origin.
			 * @param LODLevel The desired LOD level.
			 * @param commandBuffer A reference to the command buffer recording draw commands.
			 * @param cascadeIndex The cascade this pass renders, on a cascaded shadow map (one pass per
			 * cascade, see RenderTarget::Abstract::layerPassCount()); ignored by every other target.
			 * @param sceneTransformsDS The scene instance transforms set of this frame (the wind of a vegetation program).
			 *
			 * @note Shadow maps use depth-only rendering without material/lighting bindings.
			 * @note ⚠️ An adaptive geometry is drawn by its selected ranges here as in render(), never
			 * whole: its index buffer holds every level of every part, and a plain draw stacks them all.
			 *
			 * @see render() For full scene rendering with materials.
			 * @see pushMatricesForShadowCasting() For push constant strategy.
			 * @version 0.8.35
			 */
			void castShadows (uint32_t readStateIndex, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t frameIndex, const Geometry::LODView & lodView, uint32_t layerIndex, const Base::Math::CartesianFrame< float > * worldCoordinates, uint32_t LODLevel, const Vulkan::CommandBuffer & commandBuffer, uint32_t cascadeIndex, const Vulkan::DescriptorSet * sceneTransformsDS = nullptr) const noexcept;

			/**
			 * @brief Draws the instance in a render target.
			 *
			 * Performs the full render pipeline for this instance:
			 * 1. Binds the graphics pipeline and instance resources
			 * 2. Configures push constants via pushMatricesForRendering()
			 * 3. Binds view, light, and material descriptor sets
			 * 4. Issues the draw command
			 *
			 * @param readStateIndex The render state-valid index to read data (for double/triple buffering).
			 * @param renderTarget A reference to the render target smart pointer.
			 * @param frameIndex The frame in flight being recorded (Renderer::currentFrameIndex()): selects the material's descriptor set.
			 * @param lightEmitter A pointer to an optional light emitter. Can be nullptr for unlit rendering.
			 * @param renderPassType The render pass type into the render target.
			 * @param layerIndex The renderable layer index (for multi-layer materials).
			 * @param worldCoordinates A pointer to the world coordinates of the instance. nullptr means origin.
			 * @param commandBuffer A reference to the command buffer recording draw commands.
			 * @param LODLevel The desired LOD level. Default 0.
			 * @param bindlessTexturesManager A pointer to the bindless textures manager for materials using automatic reflection. Can be nullptr.
			 *
			 * @todo The lightEmitter parameter should be refactored to use a smart pointer for safety.
			 *
			 * @see castShadows() For shadow map rendering.
			 * @see renderTBNSpace() For debug visualization.
			 * @version 0.8.35
			 */
			void render (uint32_t readStateIndex, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t frameIndex, const Scenes::Component::AbstractLightEmitter * lightEmitter, RenderPassType renderPassType, uint32_t layerIndex, const Base::Math::CartesianFrame< float > * worldCoordinates, const Vulkan::CommandBuffer & commandBuffer, uint32_t LODLevel = 0, const BindlessTextureManager * bindlessTexturesManager = nullptr, const Vulkan::DescriptorSet * sceneTransformsDS = nullptr) const noexcept;

			/**
			 * @brief Draws the instance in a render target with state tracking to skip redundant binds.
			 *
			 * Same as render() but checks a RenderStateTracker before each Vulkan bind command,
			 * skipping redundant pipeline, geometry, and descriptor set binds when the state
			 * matches the previous draw call.
			 *
			 * When pipeline changes, all descriptor set tracking is invalidated (Vulkan
			 * descriptor set binding validity depends on pipeline layout compatibility).
			 *
			 * @param readStateIndex The render state-valid index to read data (for double/triple buffering).
			 * @param renderTarget A reference to the render target smart pointer.
			 * @param frameIndex The frame in flight being recorded (Renderer::currentFrameIndex()): selects the material's descriptor set.
			 * @param lightEmitter A pointer to an optional light emitter. Can be nullptr for unlit rendering.
			 * @param renderPassType The render pass type into the render target.
			 * @param layerIndex The renderable layer index (for multi-layer materials).
			 * @param worldCoordinates A pointer to the world coordinates of the instance. nullptr means origin.
			 * @param commandBuffer A reference to the command buffer recording draw commands.
			 * @param tracker A reference to the state tracker for redundant bind elimination.
			 * @param LODLevel The geometry LOD level to render.
			 * @param bindlessTexturesManager A pointer to the bindless texture manager. Can be nullptr.
			 *
			 * @see render() For the non-tracked version.
			 */
			void render (uint32_t readStateIndex, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t frameIndex, const Scenes::Component::AbstractLightEmitter * lightEmitter, RenderPassType renderPassType, uint32_t layerIndex, const Base::Math::CartesianFrame< float > * worldCoordinates, const Vulkan::CommandBuffer & commandBuffer, RenderStateTracker & tracker, uint32_t LODLevel = 0, const BindlessTextureManager * bindlessTexturesManager = nullptr, const Vulkan::DescriptorSet * sceneTransformsDS = nullptr) const noexcept;

			/**
			 * @brief Renders the Tangent-Bitangent-Normal space vectors for debugging.
			 *
			 * Draws colored lines representing the TBN vectors at each vertex:
			 * - Red: Tangent vector
			 * - Green: Bitangent vector
			 * - Blue: Normal vector
			 *
			 * @param readStateIndex The render state-valid index to read data (for double/triple buffering).
			 * @param renderTarget A reference to the render target smart pointer.
			 * @param layerIndex The renderable layer index.
			 * @param worldCoordinates A pointer to the world coordinates of the instance. nullptr means origin.
			 * @param commandBuffer A reference to the command buffer recording draw commands.
			 *
			 * @note Only available when DisplayTBNSpaceEnabled flag is set.
			 * @note Useful for debugging normal mapping and lighting issues.
			 *
			 * @see enableDisplayTBNSpace() To enable this visualization.
			 * @version 0.8.35
			 */
			void renderTBNSpace (uint32_t readStateIndex, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t layerIndex, const Base::Math::CartesianFrame< float > * worldCoordinates, const Vulkan::CommandBuffer & commandBuffer) const noexcept;

			/**
			 * @brief Returns the program a layer of this instance is drawn with in a render target's simple pass, when
			 * that draw can join a multi-draw indirect batch (Graphics::MDI::BatchBuilder).
			 * @note An indirect batch binds ONE pipeline, one geometry, one set of push constants and one set of
			 * descriptor sets for all its draws: only the model matrix may change between them, and it does through the
			 * InstanceTransforms slot each indirect command carries (firstInstance). A draw qualifies when nothing else
			 * of it is per instance: a unique instance (no instance VBO, one instance), no sprite, no InfinityView, depth
			 * test and write on, an indexed geometry that is not adaptive, a resolved program on the
			 * InstanceTransforms SSBO without a mesh shader, billboarding or PerModel set (skinning, heightfield). The
			 * program pointer identifies the pipeline of a batch; it is never dereferenced by the caller.
			 * @note RENDER thread, after this frame's Scenes::Scene::prepareRender() staged the instance transforms.
			 * @param renderTarget A reference to the render target.
			 * @param layerIndex The renderable layer index.
			 * @param LODLevel The geometry LOD level the render list selected.
			 * @return const Saphir::Program * The program, or nullptr when the draw must go through render().
			 */
			[[nodiscard]]
			const Saphir::Program * indirectDrawProgram (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t layerIndex, uint32_t LODLevel) const noexcept;

			/**
			 * @brief Returns the indirect command that draws a layer of this instance exactly as render() would.
			 * @note Mirrors the indexed branches of drawRenderedGeometry(): the whole index buffer for a single-layer
			 * renderable, the layer's sub-geometry range otherwise, one instance whose firstInstance is this frame's
			 * InstanceTransforms slot.
			 * @pre indirectDrawProgram() returned a program for the same layer and LOD in this frame.
			 * @param layerIndex The renderable layer index.
			 * @param LODLevel The geometry LOD level.
			 * @return VkDrawIndexedIndirectCommand
			 */
			[[nodiscard]]
			VkDrawIndexedIndirectCommand indirectCommand (uint32_t layerIndex, uint32_t LODLevel) const noexcept;

			/**
			 * @brief Draws a batch of indirect commands with this instance's state: pipeline, geometry, push constants
			 * and descriptor sets, exactly as the tracked render() binds them, then one vkCmdDrawIndexedIndirect.
			 * @note RENDER thread. Every command of the range must draw an instance that indirectDrawProgram() gave the
			 * same program, geometry, layer, material and animation frame as this one (Graphics::MDI::BatchBuilder).
			 * @param readStateIndex The render state-valid index to read data.
			 * @param renderTarget A reference to the render target smart pointer.
			 * @param frameIndex The frame in flight being recorded: selects the material's descriptor set.
			 * @param layerIndex The renderable layer index.
			 * @param LODLevel The geometry LOD level.
			 * @param commandBuffer A reference to the command buffer recording draw commands.
			 * @param tracker A reference to the state tracker for redundant bind elimination.
			 * @param bindlessTexturesManager A pointer to the bindless texture manager. Can be nullptr.
			 * @param sceneTransformsDS The scene's InstanceTransforms descriptor set of this frame.
			 * @param indirectBuffer The buffer holding the indirect commands.
			 * @param offset The byte offset of the first command.
			 * @param drawCount The number of commands, above 0 and within the device's maxDrawIndirectCount.
			 * @return bool False when the batch was not drawn (no program, a set missing): the caller draws its
			 * instances one by one.
			 */
			[[nodiscard]]
			bool renderIndirect (uint32_t readStateIndex, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t frameIndex, uint32_t layerIndex, uint32_t LODLevel, const Vulkan::CommandBuffer & commandBuffer, RenderStateTracker & tracker, const BindlessTextureManager * bindlessTexturesManager, const Vulkan::DescriptorSet * sceneTransformsDS, VkBuffer indirectBuffer, VkDeviceSize offset, uint32_t drawCount) const noexcept;

			/**
			 * @brief Returns whether this instance is animated with frames.
			 * @note Scans EVERY layer, not just layer 0: a multi-layer mesh may animate any subset
			 * of its layers, and keying on layer 0 alone left the whole instance un-ticked whenever
			 * the first material happened to be static — which is the common case for a mesh whose
			 * layers are ordered by texture name.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isAnimated () const noexcept
			{
				const auto * const renderable = this->renderable();

				if ( !renderable->isReadyForInstantiation() )
				{
					return false;
				}

				const auto layerCount = renderable->layerCount();

				for ( uint32_t layerIndex = 0; layerIndex < layerCount; ++layerIndex )
				{
					if ( const auto * material = renderable->material(layerIndex); material != nullptr && material->isAnimated() )
					{
						return true;
					}
				}

				return false;
			}

			/**
			 * @brief Stores the animation time of the logic tick; the frame index itself is resolved PER LAYER at draw.
			 * @note ⚠️ The instance keeps the TIME, not a resolved index. Each layer's flipbook has
			 * its own frame count — a Doom map mixes 2, 3 and 4-frame animations in one mesh — so a
			 * single shared index would sample out of range on the shorter ones. Resolution happens
			 * in frameIndexFor(), called once per layer while the push constants are written.
			 * @note LOGIC thread only (a component's processLogics()). A frame never reads this value: it reads the
			 * time published into the render state it latched (publishAnimationTime()).
			 * @param sceneTimeMS The current scene time.
			 */
			void
			updateFrameIndex (uint32_t sceneTimeMS) noexcept
			{
				m_animationTimeMS = sceneTimeMS;
			}

			/**
			 * @brief Publishes the animation time of one logic tick into a render state slot, for the render thread.
			 * @note ⚠️ LOGIC thread only, from a component's publishStateForRendering(): the slot is the one the logic
			 * writes, never the one a frame reads (Scene::publishStateForRendering(), the render state triple buffer).
			 * Every pass of a frame — the shadow maps, the colour passes — then draws the SAME flipbook frame.
			 * @param writeStateIndex The render state slot to write.
			 */
			void
			publishAnimationTime (uint32_t writeStateIndex) noexcept
			{
				if ( writeStateIndex >= m_publishedAnimationTimesMS.size() ) [[unlikely]]
				{
					return;
				}

				*std::next(m_publishedAnimationTimesMS.begin(), static_cast< std::ptrdiff_t >(writeStateIndex)) = m_animationTimeMS;
			}

			/**
			 * @brief Returns the frame index of the layer a draw is about to render, at the animation time of the
			 * render state its frame latched.
			 * @note RENDER thread, while the push constants of a pass are written (a draw never takes a frame).
			 * @param passContext The pass being recorded: its render state slot (RenderPassContext::readStateIndex).
			 * @param pushContext The draw being recorded: its material layer (PushConstantContext::layerIndex).
			 * @return uint32_t Zero for a static layer, which is also its only valid index.
			 */
			[[nodiscard]]
			uint32_t
			frameIndexFor (const RenderPassContext & passContext, const PushConstantContext & pushContext) const noexcept
			{
				return this->animationFrameIndex(passContext.readStateIndex, pushContext.layerIndex);
			}

			/**
			 * @brief Returns the frame index of a layer at the animation time of a render state slot.
			 * @note RENDER thread. The value frameIndexFor() pushes for that slot and layer: a multi-draw indirect batch
			 * groups only the draws that push the same one.
			 * @param readStateIndex The render state slot a frame latched.
			 * @param layerIndex The material layer.
			 * @return uint32_t Zero for a static layer, which is also its only valid index.
			 */
			[[nodiscard]]
			uint32_t
			animationFrameIndex (uint32_t readStateIndex, uint32_t layerIndex) const noexcept
			{
				const auto * material = this->renderable()->material(layerIndex);

				if ( material == nullptr || !material->isAnimated() )
				{
					return 0;
				}

				const auto slot = static_cast< std::ptrdiff_t >(readStateIndex % m_publishedAnimationTimesMS.size());

				return material->frameIndexAt(*std::next(m_publishedAnimationTimesMS.cbegin(), slot));
			}

			/**
			 * @brief Returns whether the instance uses a uniform buffer object for the model matrices.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool useModelUniformBufferObject () const noexcept = 0;

			/**
			 * @brief Returns whether the instance uses a vertex buffer object for the model matrices.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool useModelVertexBufferObject () const noexcept = 0;

		protected:

			/**
			 * @brief Returns the renderer's deferred destructor: given at construction by an instance that owns GPU
			 * objects of its own (setDeferredDestructor(), Multiple), else known once the instance was made ready for a
			 * render (prepareSkinningResources()).
			 * @note For a derived instance's DESTRUCTOR: a GPU object it owns (Multiple's per-instance VBO) is retired
			 * through it, never destroyed in place — the instance can die at runtime (an actor's end) while frames that
			 * draw it are in flight (docs/subsystems/vulkan/12-critical-deferred-destruction-contract.md).
			 * @return Vulkan::DeferredDestructor *
			 */
			[[nodiscard]]
			Vulkan::DeferredDestructor *
			deferredDestructor () const noexcept
			{
				return m_deferredDestructor;
			}

			/**
			 * @brief Gives the instance the renderer's deferred destructor at construction.
			 * @note ⚠️ An instance that OWNS GPU objects must call it in its constructor: the render-readiness path
			 * (prepareSkinningResources()) does not reach every drawn instance — measured 2026-10-24, 1 615 of 1 647
			 * destroyed Multiple instances never had it, and their VBO was destroyed under in-flight frames.
			 * @param deferredDestructor A reference to the renderer's deferred destructor.
			 */
			void
			setDeferredDestructor (Vulkan::DeferredDestructor & deferredDestructor) noexcept
			{
				m_deferredDestructor = &deferredDestructor;
			}

			/**
			 * @brief Constructs a renderable instance.
			 * @param renderable A reference to a renderable interface smart pointer.
			 * @param flagBits The renderable instance level flags.
			 */
			Abstract (const std::shared_ptr< Renderable::Abstract > & renderable, uint32_t flagBits) noexcept
				: FlagTrait{flagBits},
				m_renderable{renderable},
				m_skeletalData{skeletalSide(renderable.get())}
			{

			}

			/**
			 * @brief Configures push constants for shadow casting.
			 *
			 * Each subclass implements a different strategy based on how it stores Model matrices:
			 * - **Unique**: Computes M from worldCoordinates, pushes M (cubemap) or MVP (classic)
			 * - **Multiple**: M is in VBO, pushes VP (classic) or the frame index alone (cubemap)
			 *
			 * @param passContext The render pass context (command buffer, view matrices, cubemap flag).
			 * @param pushContext The push constant context (pipeline layout, stage flags, shader options).
			 * @param worldCoordinates World coordinates of the instance. nullptr means origin.
			 *
			 * @see RenderPassContext::isCubemap For cubemap vs classic rendering detection.
			 */
			virtual void pushMatricesForShadowCasting (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Base::Math::CartesianFrame< float > * worldCoordinates) const noexcept = 0;

			/**
			 * @brief Configures push constants for scene rendering.
			 *
			 * Each subclass implements a different strategy based on how it stores Model matrices:
			 * - **Unique**: Computes M from worldCoordinates, pushes M/V+M/MVP depending on mode
			 * - **Multiple**: M is in VBO, pushes V/VP or the frame index alone (cubemap)
			 *
			 * @param passContext The render pass context (command buffer, view matrices, cubemap flag).
			 * @param pushContext The push constant context (pipeline layout, stage flags, shader options).
			 * @param worldCoordinates World coordinates of the instance. nullptr means origin.
			 *
			 * @see PushConstantContext::useAdvancedMatrices For lighting mode.
			 * @see PushConstantContext::useBillboarding For sprite mode.
			 */
			virtual void pushMatricesForRendering (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Base::Math::CartesianFrame< float > * worldCoordinates) const noexcept = 0;

			/**
			 * @brief Returns the number of instances to draw.
			 * @note This is a more convenient named method than get the vertex count from the VBO.
			 * @return uint32_t
			 */
			[[nodiscard]]
			virtual uint32_t instanceCount () const noexcept = 0;

			/**
			 * @brief Returns whether model matrices are created in video memory.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool isModelMatricesCreated () const noexcept = 0;

			/**
			 * @brief Binds the renderable instance resources to a command buffer.
			 * @param commandBuffer A reference to a command buffer.
			 * @param layerIndex The current layer to bind.
			 * @param LODLevel The desired LOD level.
			 */
			virtual void bindInstanceModelLayer (const Vulkan::CommandBuffer & commandBuffer, uint32_t layerIndex, uint32_t LODLevel) const noexcept = 0;

		/**
		 * @brief Returns the per-instance model matrix buffer this instance binds, if any.
		 * @note Two things ride on ONE bind call in bindInstanceModelLayer(): the geometry, shared by
		 * every instance of a renderable, and this buffer, which is NOT. The state tracker needs
		 * both to decide whether a bind is redundant — on the geometry alone, two instanced
		 * components of one renderable draw with the first one's matrices.
		 * @return VkBuffer VK_NULL_HANDLE when the instance binds no model buffer (the non-instanced
		 * case, whose model matrix travels in the transforms SSBO or a push constant).
		 */
		[[nodiscard]]
		virtual
		VkBuffer
		instanceModelBufferHandle () const noexcept
		{
			return VK_NULL_HANDLE;
		}

		private:

			/**
			 * @brief Refuses the TBN space display of this instance until it is enabled again, with ONE error.
			 * @note Render thread (getReadyForRender(), getReadyForTBNSpace()). The refusal is its own atomic, never a bit
			 * of the flags, which the main thread writes.
			 * @param reason Why the program cannot exist.
			 * @param isFailure True for a failed generation (an error), false for a geometry without a tangent space (a
			 * warning).
			 */
			void refuseTBNSpace (const char * reason, bool isFailure) noexcept;

			/**
			 * @brief Reports ONCE that the sealed pipeline layout declares a descriptor set the
			 * instance cannot provide, which means the generation-time condition and the
			 * binding-time condition of that set have diverged.
			 * @note Render thread only. The draw call is skipped by the caller: binding the
			 * following sets one slot lower would corrupt every set after the missing one.
			 * @param setName The name of the missing descriptor set.
			 * @param renderTarget A reference to the render target being recorded.
			 */
			void traceMissingDescriptorSet (const char * setName, const RenderTarget::Abstract & renderTarget) const noexcept;

			/**
			 * @brief Binds the PerModel set of a program: the skinning SSBO of a skeletal mesh, or the
			 * surface (clipmaps + per-frame uniforms) of a heightfield geometry.
			 * @param passContext A reference to the pass being recorded: its command buffer, and the render state slot the frame
			 * latched, where the pose of a skeletal mesh is read.
			 * @param pipelineLayout A reference to the pipeline layout.
			 * @param setIndex The PerModel set index of the program.
			 * @param renderTarget A reference to the render target (for the error trace).
			 * @param LODLevel The level of detail being drawn.
			 * @pre The pass has a command buffer.
			 * @return bool False if the set is missing: the draw must be skipped.
			 */
			[[nodiscard]]
			bool bindPerModelSet (const RenderPassContext & passContext, const Vulkan::PipelineLayout & pipelineLayout, uint32_t setIndex, const RenderTarget::Abstract & renderTarget, uint32_t LODLevel) const noexcept;

			/**
			 * @brief Binds the PerView set (the render target's view UBO) when the program's sealed layout declares it.
			 * @param passContext The pass context (command buffer, view matrices).
			 * @param pushContext The program's push-constant context (its pipeline layout).
			 * @param setIndexes The program's sealed set indexes.
			 * @param tracker The redundancy tracker of a state-sorted list, or nullptr to always bind.
			 */
			static void bindViewSet (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Saphir::SetIndexes & setIndexes, RenderStateTracker * tracker) noexcept;

			/**
			 * @brief Binds the PerSceneTransforms set (the scene instance transforms SSBO of this frame) when the
			 * program's sealed layout declares it.
			 * @param passContext The pass context (command buffer).
			 * @param pushContext The program's push-constant context (its pipeline layout).
			 * @param setIndexes The program's sealed set indexes.
			 * @param renderTarget A reference to the render target (for the error trace).
			 * @param sceneTransformsDS The scene instance transforms set of this frame, or nullptr.
			 * @param tracker The redundancy tracker of a state-sorted list, or nullptr to always bind.
			 * @return bool False if the layout declares the set and it is missing: the draw must be skipped.
			 */
			[[nodiscard]]
			bool bindSceneTransformsSet (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Saphir::SetIndexes & setIndexes, const RenderTarget::Abstract & renderTarget, const Vulkan::DescriptorSet * sceneTransformsDS, RenderStateTracker * tracker) const noexcept;

			/**
			 * @brief Binds the PerLight set (the light UBO at its dynamic offset, and the shadow map of a shadowed pass)
			 * when the program's sealed layout declares it.
			 * @param passContext The pass context (command buffer).
			 * @param pushContext The program's push-constant context (its pipeline layout).
			 * @param setIndexes The program's sealed set indexes.
			 * @param renderTarget A reference to the render target (for the error trace).
			 * @param lightEmitter A pointer to the light of the pass, or nullptr.
			 * @param renderPassType The pass type (whether it samples the shadow map).
			 * @param tracker The redundancy tracker of a state-sorted list, or nullptr to always bind.
			 * @return bool False if the layout declares the set and the light cannot provide it: the draw must be skipped.
			 */
			[[nodiscard]]
			bool bindLightSet (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Saphir::SetIndexes & setIndexes, const RenderTarget::Abstract & renderTarget, const Scenes::Component::AbstractLightEmitter * lightEmitter, RenderPassType renderPassType, RenderStateTracker * tracker) const noexcept;

			/**
			 * @brief Binds the PerModelLayer set (the material of the layer, its set of the frame being recorded) when the
			 * program's sealed layout declares it.
			 * @param passContext The pass context (command buffer, frame in flight).
			 * @param pushContext The program's push-constant context (its pipeline layout, the layer).
			 * @param setIndexes The program's sealed set indexes.
			 * @param renderTarget A reference to the render target (for the error trace).
			 * @param tracker The redundancy tracker of a state-sorted list, or nullptr to always bind.
			 * @return bool False if the layout declares the set and the material has none for this frame: the draw must
			 * be skipped.
			 */
			[[nodiscard]]
			bool bindMaterialSet (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Saphir::SetIndexes & setIndexes, const RenderTarget::Abstract & renderTarget, RenderStateTracker * tracker) const noexcept;

			/**
			 * @brief Binds the PerBindless set (the bindless textures) when the program's sealed layout declares it.
			 * @param passContext The pass context (command buffer).
			 * @param pushContext The program's push-constant context (its pipeline layout).
			 * @param setIndexes The program's sealed set indexes.
			 * @param renderTarget A reference to the render target (for the error trace).
			 * @param bindlessTexturesManager A pointer to the bindless textures manager, or nullptr.
			 * @param tracker The redundancy tracker of a state-sorted list, or nullptr to always bind.
			 * @return bool False if the layout declares the set and it is missing: the draw must be skipped.
			 */
			[[nodiscard]]
			bool bindBindlessSet (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Saphir::SetIndexes & setIndexes, const RenderTarget::Abstract & renderTarget, const BindlessTextureManager * bindlessTexturesManager, RenderStateTracker * tracker) const noexcept;

			/**
			 * @brief Issues the draw of a rendered layer: a mesh-shading surface, an adaptive geometry by its selected
			 * ranges, or the layer's sub-geometry.
			 * @param geometry A reference to the geometry of the drawn level.
			 * @param program A reference to the program bound for the draw.
			 * @param renderTarget A reference to the render target.
			 * @param passContext The pass context (command buffer, read state).
			 * @param pushContext The program's push-constant context (the layer, the instance-transforms path).
			 * @param drawnInstances The number of instances drawn, above 0.
			 * @param worldCoordinates A pointer to the world coordinates of the instance. nullptr means origin.
			 */
			void drawRenderedGeometry (const Geometry::Interface & geometry, const Saphir::Program & program, const RenderTarget::Abstract & renderTarget, const RenderPassContext & passContext, const PushConstantContext & pushContext, uint32_t drawnInstances, const Base::Math::CartesianFrame< float > * worldCoordinates) const noexcept;

			/**
			 * @brief Issues the draw of a shadow caster: a mesh-shading surface, an adaptive geometry culled to the
			 * pass's caster volume, a pulled-vertex path, or the layer's sub-geometry.
			 * @param geometry A pointer to the geometry of the drawn level (the branches after the first two expect it).
			 * @param program A reference to the shadow program bound for the draw.
			 * @param renderTarget A reference to the shadow map render target.
			 * @param passContext The pass context (command buffer, read state).
			 * @param pushContext The program's push-constant context (the layer, the instance-transforms path).
			 * @param drawnInstances The number of instances drawn, above 0.
			 * @param lodView The view of the MAIN camera (an adaptive geometry's level of detail).
			 * @param worldCoordinates A pointer to the world coordinates of the instance. nullptr means origin.
			 * @param cascadeIndex The cascade this pass renders, on a cascaded shadow map.
			 */
			void drawShadowCaster (const Geometry::Interface * geometry, const Saphir::Program & program, const RenderTarget::Abstract & renderTarget, const RenderPassContext & passContext, const PushConstantContext & pushContext, uint32_t drawnInstances, const Geometry::LODView & lodView, const Base::Math::CartesianFrame< float > * worldCoordinates, uint32_t cascadeIndex) const noexcept;

			/**
			 * @brief Returns whether the renderable declares skeletal data but the instance does
			 * not own its skinning descriptor sets yet.
			 * @note The program cache lives on the RENDERABLE (shared by every instance of the
			 * same mesh), the skinning descriptor sets on the INSTANCE: this is what keeps a
			 * second instance from being declared ready on the first one's cached program.
			 * @return bool
			 */
			[[nodiscard]]
			bool isMissingSkinningResources () const noexcept;

			/**
			 * @brief Creates the skeletal skinning GPU resources if the renderable declares
			 * skeletal data and the instance does not own them yet.
			 * @note MUST be called before any program generation: the pipeline layout seals the
			 * PerModel set on the RENDERABLE (SkeletalDataTrait::hasSkeletalData()), while the
			 * command recording binds it on the INSTANCE (hasSkinningResources()). Creating the
			 * resources here — render thread, renderable ready — makes both the same instant.
			 * The animator itself stays with the Scenes::Component::Visual component; until it
			 * uploads a first pose, the SSBO sections hold identity matrices (bind pose).
			 * @param renderer A reference to the graphics renderer.
			 * @return bool
			 */
			bool prepareSkinningResources (Renderer & renderer) noexcept;

			/**
			 * @brief Makes sure the renderable holds the program of a render pass type for a layer: found, or generated.
			 * @note Render thread (getReadyForRender()). A failed generation refuses the render target (isRefusedForRendering()).
			 * @pre The renderable is ready for instantiation, the render target is created.
			 * @param scene A reference to the scene.
			 * @param renderTarget A reference to the render target smart pointer.
			 * @param renderPassType The render pass type.
			 * @param layerIndex The material layer index.
			 * @param renderer A writable reference to the graphics renderer.
			 * @return bool False when the program cannot be generated.
			 */
			[[nodiscard]]
			bool prepareRenderingProgram (const Scenes::Scene & scene, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, RenderPassType renderPassType, uint32_t layerIndex, Renderer & renderer) noexcept;

			/**
			 * @brief Builds a program cache key for this instance's current configuration.
			 * @param programType The type of program.
			 * @param renderPassType The render pass type.
			 * @param renderPassIdentity The render pass identity (Vulkan::RenderPass::cacheIdentity()) for pipeline compatibility.
			 * @param layerIndex The material layer index.
			 * @return Renderable::ProgramCacheKey
			 */
			[[nodiscard]]
			Renderable::ProgramCacheKey buildProgramCacheKey (Renderable::ProgramType programType, RenderPassType renderPassType, uint64_t renderPassIdentity, uint32_t layerIndex) const noexcept;

			/**
			 * @brief Returns the skeletal side of a renderable (its SkeletalDataTrait), or nullptr.
			 * @param renderable A pointer to the renderable, or nullptr.
			 * @return const Renderable::SkeletalDataTrait *
			 */
			[[nodiscard]]
			static const Renderable::SkeletalDataTrait * skeletalSide (const Renderable::Abstract * renderable) noexcept;

			/**
			 * @brief Resolves a program from the fast instance-local cache or falls back to the Renderable cache.
			 * @param renderTarget A reference to the render target.
			 * @param cacheKey The program cache key.
			 * @return std::shared_ptr< Saphir::Program > The resolved program, or nullptr if not found.
			 */
			[[nodiscard]]
			std::shared_ptr< Saphir::Program > resolveProgram (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Renderable::ProgramCacheKey & cacheKey) const noexcept;

			/**
			 * @brief Resolves the rendering program of a layer in a render target's pass: the post-process render pass
			 * of a grab-pass layer, the target's own otherwise.
			 * @param renderTarget A reference to the render target.
			 * @param renderPassType The render pass type.
			 * @param layerIndex The renderable layer index.
			 * @param traceMissing Whether a missing program is traced (a draw), or silent (a query).
			 * @return std::shared_ptr< Saphir::Program > The program, or nullptr.
			 */
			[[nodiscard]]
			std::shared_ptr< Saphir::Program > resolveRenderingProgram (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, RenderPassType renderPassType, uint32_t layerIndex, bool traceMissing) const noexcept;

			/**
			 * @brief Binds everything a tracked draw needs, skipping what the tracker says is bound: the pipeline, the
			 * viewport, the geometry, the push constants, the view, scene transforms, light, PerModel, material and
			 * bindless sets.
			 * @param passContext The pass being recorded.
			 * @param program The resolved program.
			 * @param geometry The geometry of the LOD drawn.
			 * @param renderTarget A reference to the render target.
			 * @param lightEmitter A pointer to an optional light emitter.
			 * @param renderPassType The render pass type.
			 * @param layerIndex The renderable layer index.
			 * @param LODLevel The geometry LOD level.
			 * @param worldCoordinates A pointer to the world coordinates (unused on the InstanceTransforms path).
			 * @param tracker A reference to the state tracker.
			 * @param bindlessTexturesManager A pointer to the bindless texture manager. Can be nullptr.
			 * @param sceneTransformsDS The scene's InstanceTransforms descriptor set. Can be nullptr.
			 * @param pushContext The push-constant context, filled for the draw that follows.
			 * @return bool False when a set the sealed layout declares is missing: no draw then.
			 */
			[[nodiscard]]
			bool bindTrackedDrawState (const RenderPassContext & passContext, const Saphir::Program & program, const Geometry::Interface * geometry, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Scenes::Component::AbstractLightEmitter * lightEmitter, RenderPassType renderPassType, uint32_t layerIndex, uint32_t LODLevel, const Base::Math::CartesianFrame< float > * worldCoordinates, RenderStateTracker & tracker, const BindlessTextureManager * bindlessTexturesManager, const Vulkan::DescriptorSet * sceneTransformsDS, PushConstantContext & pushContext) const noexcept;

			/** @brief Entry in the instance-local resolved program cache. */
			struct ResolvedProgram final
			{
				uint64_t renderTargetId{0};
				uint64_t renderPassIdentity{0};
				Renderable::ProgramType programType{Renderable::ProgramType::Rendering};
				RenderPassType renderPassType{RenderPassType::SimplePass};
				uint32_t layerIndex{0};
				/** @brief A material written in a file changes it when the file is edited: the program is another one. */
				size_t materialCodegenIdentity{0};
				std::shared_ptr< Saphir::Program > program;
			};

			/** @brief Maximum number of resolved program entries per instance. */
			static constexpr size_t MaxResolvedPrograms{16};

			const std::shared_ptr< Renderable::Abstract > m_renderable;
			/** @brief m_renderable's skeletal side, or nullptr: resolved once (the renderable never changes), it was a
			 * dynamic_cast for every draw and every readiness check. */
			const Renderable::SkeletalDataTrait * const m_skeletalData;
			/** @brief The author's local transformation, one per render state slot (publishTransformationMatrix()). */
			std::array< Base::Math::Matrix< 4, float >, RenderStateSlotCount > m_transformationMatrices{};
			/** @brief Model matrix staged at the previous rendered frame (primary view), for motion vectors. */
			Base::Math::Matrix< 4, float > m_lastModelMatrix;
			/** @brief The points a pulled-vertex instance draws (setPathPoints()), nullptr for any other instance. */
			std::shared_ptr< PathPoints > m_pathPoints;
			/** @brief The frame serial m_instanceTransformsSlot was staged in (isInstanceTransformsSlotStaged()). */
			uint64_t m_instanceTransformsFrameSerial{0};
			/** @brief Instance-local resolved program cache (typically 2-5 entries, linear scan). */
			mutable Base::StaticVector< ResolvedProgram, MaxResolvedPrograms > m_resolvedPrograms;
			/** @brief A render target this instance's own rendering programs were made ready for, and the render pass they
			 * were made for (a resize recreates it: not ready any more). The pointer is compared, never dereferenced. */
			struct ReadyTarget final
			{
				const RenderTarget::Abstract * renderTarget{nullptr};
				uint64_t renderPassIdentity{0};
				/** @brief The renderable's program cache generation read BEFORE the programs were made ready
				 * (Renderable::Abstract::programCacheGeneration()): a removal since makes the instance prepare again. */
				uint32_t programCacheGeneration{0};
				/** @brief The generation of the material files then (Material::ShaderReloader::generation()): an edited file
				 * makes the instance prepare again. */
				uint32_t materialFileGeneration{0};
				/** @brief Whether the programs of the shadowed lights are among them: switched on later, the shadow maps make
				 * the instance prepare again. */
				bool shadowMapsEnabled{false};
			};
			/** @brief A render target for which a program of this instance could not be generated, the render pass it was
			 * tried for, the renderer's retry count then (Renderer::failedProgramsRetryCount()) and the generation of the
			 * material files (Material::ShaderReloader::generation()): another one of them lifts the refusal. The pointer is compared, never dereferenced. */
			struct RefusedTarget final
			{
				const RenderTarget::Abstract * renderTarget{nullptr};
				uint64_t renderPassIdentity{0};
				uint32_t retryCount{0};
				uint32_t materialFileGeneration{0};
			};

			/**
			 * @brief Returns whether a refusal holds for this target, its current render pass and this retry count.
			 * @param refusals The refusals of one purpose.
			 * @param renderTarget A reference to a render target smart pointer.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool
			 */
			[[nodiscard]]
			static bool isRefused (const std::vector< RefusedTarget > & refusals, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Renderer & renderer) noexcept;

			/**
			 * @brief Records a refusal for this target (its entry is replaced: one per target).
			 * @param refusals The refusals of one purpose.
			 * @param renderTarget A reference to a render target smart pointer.
			 * @param renderer A reference to the graphics renderer.
			 */
			static void refuse (std::vector< RefusedTarget > & refusals, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Renderer & renderer) noexcept;

			/** @brief Records that a setting the render lists select on was written (selectionVersion()). */
			void
			markSelectionChanged () noexcept
			{
				++m_selectionVersion;
			}

			/** @brief The targets getReadyForRender() succeeded for (isReadyToRender()); render thread only. */
			std::vector< ReadyTarget > m_readyTargets;
			/** @brief The targets getReadyForRender() could not generate a program for (isRefusedForRendering()); render
			 * thread only. */
			std::vector< RefusedTarget > m_refusedTargets;
			/** @brief The shadow targets getReadyForShadowCasting() could not generate a program for
			 * (isRefusedForShadowCasting()); render thread only. */
			std::vector< RefusedTarget > m_shadowRefusedTargets;
			/** @brief The shadow targets isReadyToCastShadows() found every shadow program for: its next calls skip the
			 * per-layer key and cache lookups. Render thread only (the shadow lists are built there). */
			mutable std::vector< ReadyTarget > m_shadowReadyTargets;
			uint32_t m_animationTimeMS{0}; /**< Animation time in ms of the logic tick (LOGIC thread only); the per-layer frame index is derived from its published copy. */
			std::array< uint32_t, RenderStateSlotCount > m_publishedAnimationTimesMS{}; /**< The animation time published per render state slot: what a frame reads. */
			std::atomic< bool > m_broken{false}; /**< The instance cannot get ready for rendering and must be removed (any thread). */
			std::atomic< bool > m_transformationMatrixApplies{false}; /**< A transformation matrix was set or published: stored last (release), loaded with acquire. Never cleared. */
			/** @brief Instance transforms SSBO slot staged for the current render pass (non-instanced path). */
			uint32_t m_instanceTransformsSlot{0};
			/** @brief Distance from the viewer beyond which the instance casts no shadow, 0 for no limit. */
			float m_shadowCastingDistance{0.0F};
			/** @brief Levels of detail coarser than the selected one the shadow is drawn with, 0 for the selected one. */
			uint32_t m_shadowLevelOfDetailBias{0};
			/** @brief Levels of detail, from the coarsest, that only the shadow is drawn with, 0 for none. */
			uint32_t m_shadowOnlyLevelOfDetailCount{0};
			/** @brief The layer drawn coarser than the others in the view (setLayerLevelOfDetailBias()). */
			LayerLevelOfDetailBias m_layerLevelOfDetailBias{};
			/** @brief Distance from the camera under which the instance is not drawn. */
			float m_drawNearDistance{0.0F};
			/** @brief Distance from the camera beyond which the instance is not drawn, 0 for no limit. */
			float m_drawFarDistance{0.0F};
			/** @brief How many times a setting the render lists select on was written (selectionVersion()). */
			uint32_t m_selectionVersion{0};
			/* Skeletal skinning GPU resources (per-instance).
			 * The SSBO holds one section per frame in flight; each descriptor set targets its
			 * section (fixed offset/range, same layout). See createSkinningResources(). */
			std::unique_ptr< Vulkan::ShaderStorageBufferObject > m_skinningSSBO;
			/** @brief Bone matrices the previous rendered frame skinned with (motion vectors double skinning; render thread only). */
			mutable std::vector< Base::Math::Matrix< 4, float > > m_previousRenderedSkinningMatrices;
			/** @brief The pose published per render state slot (publishSkinningMatrices()): what a frame skins with. Empty
			 * until the first pose. */
			std::array< std::vector< Base::Math::Matrix< 4, float > >, RenderStateSlotCount > m_publishedSkinningMatrices;
			/** @brief Interleaved {current, previous} matrices on their way to the SSBO, reused across uploads (render thread only). */
			mutable std::vector< Base::Math::Matrix< 4, float > > m_skinningStaging;
			std::shared_ptr< Vulkan::DescriptorPool > m_skinningDescriptorPool;
			/** @brief One descriptor set per SSBO section (frame in flight). */
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_skinningDescriptorSets;
			/** @brief Set once m_skinningSSBO, its pool and its descriptor sets are all built (createSkinningResources(),
			 * the rendering thread); never cleared before the destructor. What another thread tests (hasSkinningResources()). */
			std::atomic< bool > m_skinningResourcesPublished{false};
			/* Ray-tracing skinned geometry resources (per-instance).
			 * The mirror buffer receives the compute-skinned vertices (same layout as the
			 * source VBO) and feeds both the per-frame BLAS refit and the RT hit shading. */
			std::unique_ptr< Vulkan::Buffer > m_rtSkinnedMirrorBuffer;
			std::unique_ptr< Vulkan::Buffer > m_rtRefitScratchBuffer;
			std::unique_ptr< Vulkan::AccelerationStructure > m_rtSkinnedBLAS;
			/** @brief Refit geometry inputs (vertex data = mirror buffer), fixed at creation. */
			std::vector< Vulkan::BLASGeometryInput > m_rtRefitInputs;
			/** @brief Ready-made dispatch description for the skinning mirror compute pass. */
			SkinnedGeometryProcessor::PushConstants m_rtSkinningPushConstants;
			VkDeviceAddress m_rtRefitScratchAddress{0};
			/** @brief Frame cursor of the last pose upload (render thread only). */
			mutable uint64_t m_skinningUploadedFrame{std::numeric_limits< uint64_t >::max()};
			/** @brief Aligned byte size of one SSBO section. */
			VkDeviceSize m_skinningSectionSize{0};
			/** @brief Byte size of one pose (boneCount x 2 matrices). */
			VkDeviceSize m_skinningPoseSize{0};
			/** @brief SSBO section bound for the frame being recorded (render thread only). */
			mutable uint32_t m_skinningBoundSection{0};
			/** @brief Rendered-frame cursor, set once per frame by the Renderer (render thread only). */
			static uint64_t s_skinningFrameCursor;
			/** @brief The renderer's deferred destructor (set with the skinning resources):
			 * the destructor retires the GPU-visible resources through it, because an
			 * instance can die at runtime while frames referencing them are in flight. */
			Vulkan::DeferredDestructor * m_deferredDestructor{nullptr};
			/** @brief Whether m_lastModelMatrix holds a valid previous-frame matrix (false until the first primary staging). */
			bool m_hasModelHistory{false};
			/** @brief Whether the descriptor set contract violation was already reported (render thread only, anti-spam). */
			mutable bool m_missingDescriptorSetReported{false};
			/** @brief Whether the TBN space program was refused: written by the render thread (refuseTBNSpace()), cleared
			 * by enableDisplayTBNSpace(true) on the main thread. */
			std::atomic_bool m_TBNSpaceRefused{false};
	};
}
