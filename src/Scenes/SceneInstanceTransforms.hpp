/*
 * src/Scenes/SceneInstanceTransforms.hpp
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
#include <cstdint>
#include <span>
#include <memory>
#include <type_traits>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for usages. */
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics
	{
		class Renderer;
	}

	namespace Vulkan
	{
		class DeferredDestructor;
		class DescriptorPool;
		class DescriptorSet;
		class DescriptorSetLayout;
		class Device;
		class LayoutManager;
		class ShaderStorageBufferObject;
	}
}

namespace EmEn::Scenes
{
	/**
	 * @brief Manages the per-scene "InstanceTransforms" SSBO holding per-instance model matrices
	 * for the non-instanced rendering path, plus a view header for temporal effects (motion vectors).
	 * @note One buffer per frame-in-flight (double-buffering contract, same as SceneMetaData).
	 * Slots are frame-linear: the staging cursor is reset once per rendered frame by
	 * Scene::beginRenderFrame() (called by the Renderer before any Scene::prepareRender()),
	 * then every Scene::prepareRender() of the frame (render-to-textures first, main target last)
	 * appends the entries of its visible set and uploads the staged range. Each entry slot is
	 * consumed by the draws recorded between its staging and the next prepareRender(), so the
	 * same renderable instance may hold a different slot per render target within one frame
	 * (required for sprites, whose model matrix depends on the camera position).
	 * @note The header {viewProjection, previousViewProjection} is written by the primary view
	 * target only (RenderTargetType::View) and is reserved for the velocity/motion-vector pass;
	 * the regular matrix path pushes the view-projection matrix through push constants and only
	 * reads the entries (a multi-draw indirect batch selects one per command, through its firstInstance).
	 */
	class EMEN_API SceneInstanceTransforms final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SceneInstanceTransforms"};

			/** @brief Initial per-frame buffer capacity, in entries. Buffers grow on demand (power of two). */
			static constexpr uint32_t InitialEntryCapacity{1024};

			/**
			 * @brief GPU layout of the buffer header (std430).
			 * @note Reserved for the motion-vector pass: the previous view-projection matrices of
			 * the primary view target, in both view forms (regular and infinity). Matrices are
			 * column-major, matching GLSL mat4. The CURRENT view-projection used to sit here and was
			 * read 0 times by the generated GLSL (every path gets it from push constants or from the
			 * view UBO) — that dead slot now carries the infinity variant, at no size cost.
			 * @note Both matrices are UNJITTERED: the TAA sub-pixel jitter never travels through a
			 * matrix, it is a per-draw push constant applied to gl_Position only. This is what keeps
			 * the velocity outputs jitter-free without any subtraction in the vertex shader.
			 */
			struct Header
			{
				Base::Math::Matrix< 4, float > previousViewProjectionMatrix;
				/** @brief Previous view-projection built with the translation-free INFINITY view, for
				 * the renderables rendered with it (the sky background). Mixing the two forms is a
				 * STRUCTURAL mismatch that does not cancel on a static camera. */
				Base::Math::Matrix< 4, float > previousViewProjectionInfinityMatrix;
				/** @brief Vegetation wind: xyz the direction, w the strength as the tip displacement in
				 * metres. It rides HERE rather than in a block of its own because the wind is per-frame
				 * exactly like the matrices above, and because the motion-vector pass needs its PREVIOUS
				 * value from the same place it already reads the previous view-projection. */
				Base::Math::Vector< 4, float > windDirectionStrength;
				/** @brief x the wind time of this frame, y the wind time of the PREVIOUS one, z the gust
				 * envelope, w unused.
				 * @note ⚠️ y is what keeps a swaying tree from smearing under TAA: the vertex stage
				 * displaces the previous position with the previous time, so the velocity it reports is
				 * the real one. Feeding the same time to both silently reports zero velocity for a
				 * moving vertex. */
				Base::Math::Vector< 4, float > windTimes;
			};

			/**
			 * @brief GPU layout of one per-instance entry (std430).
			 * @note Indexed in shaders by gl_BaseInstance (the slot is encoded in the
			 * firstInstance parameter of the draw command).
			 */
			struct Entry
			{
				Base::Math::Matrix< 4, float > modelMatrix;
				Base::Math::Matrix< 4, float > previousModelMatrix;
			};

			/**
			 * @brief GPU layout of one PATH directory entry (std430 uvec4, binding 1), indexed by the same slot as the
			 * instance's Entry: where its points start in the point buffer and how many there are.
			 * @note Written for the instances that pull their vertices (Graphics::RenderableInstance::Path) only; any
			 * other slot holds zeros.
			 */
			struct PathSpan
			{
				uint32_t firstPoint;
				uint32_t pointCount;
				uint32_t reserved0;
				uint32_t reserved1;
			};

			/**
			 * @brief GPU layout of one path point (std430, binding 2), in the entity's space.
			 * @note current.w: the arc length from the first point (metres). previous: the same point one published
			 * tick earlier (the velocity of a moving path), w unused.
			 */
			struct PathPoint
			{
				Base::Math::Vector< 4, float > current;
				Base::Math::Vector< 4, float > previous;
			};

			/** @brief A region whose temporal history is invalid this frame: a world-space box and its margin. */
			struct TemporalHistoryInvalidation
			{
				Base::Math::Vector< 3, float > minimum;
				Base::Math::Vector< 3, float > maximum;
				/** @brief The extent around the box, in world units (the model matrix's largest scale applied). */
				float worldMargin{0.0F};
				/** @brief The extent around its screen footprint, in pixels. */
				float pixelMargin{0.0F};
			};

			/** @brief The regions a frame keeps apart; beyond, the last one grows into the union of the rest. */
			static constexpr size_t MaxTemporalHistoryInvalidations{32};

			/**
			 * @brief A path the DEBUG overlay draws this frame (Graphics::PathDebugOverlay): its range in debugPathPoints()
			 * and its look. CPU side only: the overlay uploads it into its own buffer.
			 */
			struct DebugPath
			{
				uint32_t firstPoint{0};
				uint32_t pointCount{0};
				/** @brief The colour as displayed (sRGB) and the opacity. */
				Base::Math::Vector< 4, float > color;
				/** @brief (half width, 1 if in pixels, 1 if round, miter limit). */
				Base::Math::Vector< 4, float > style;
			};

			/** @brief Initial per-frame path point capacity. Grows on demand (power of two), like the entries. */
			static constexpr uint32_t InitialPathPointCapacity{256};

			static_assert(sizeof(Header) == 160, "InstanceTransforms header must match the GPU layout (2 x mat4 + 2 x vec4).");
			static_assert(sizeof(PathSpan) == 16, "A path directory entry must match the GPU layout (uvec4).");
			static_assert(sizeof(PathPoint) == 32, "A path point must match the GPU layout (2 x vec4).");

			static_assert(sizeof(Entry) == 128, "InstanceTransforms entry must match the GPU layout (2 x mat4).");
			static_assert(std::is_trivially_copyable_v< Header > && std::is_trivially_copyable_v< Entry >, "InstanceTransforms structures must be trivially copyable (raw memcpy upload).");

			/**
			 * @brief Constructs the instance transforms manager.
			 * @param device A reference to the Vulkan device smart pointer.
			 * @param deferredDestructor The renderer deferred-destruction queue.
			 */
			SceneInstanceTransforms (const std::shared_ptr< Vulkan::Device > & device, Vulkan::DeferredDestructor * deferredDestructor) noexcept;

			SceneInstanceTransforms (const SceneInstanceTransforms & copy) noexcept = delete;

			SceneInstanceTransforms (SceneInstanceTransforms && copy) noexcept = delete;

			SceneInstanceTransforms & operator= (const SceneInstanceTransforms & copy) noexcept = delete;

			SceneInstanceTransforms & operator= (SceneInstanceTransforms && copy) noexcept = delete;

			/**
			 * @brief Destructs the instance transforms manager.
			 * @note Retires the SSBOs through the deferred destructor (frames may still be in flight).
			 */
			~SceneInstanceTransforms ();

			/**
			 * @brief Returns the cached descriptor set layout for the InstanceTransforms SSBO.
			 * @note Shared between the descriptor set allocation here and the pipeline layout
			 * creation in the Saphir generators (SetType::PerSceneTransforms).
			 * @param layoutManager A reference to the layout manager.
			 * @return std::shared_ptr< Vulkan::DescriptorSetLayout >
			 */
			[[nodiscard]]
			static std::shared_ptr< Vulkan::DescriptorSetLayout > getDescriptorSetLayout (Vulkan::LayoutManager & layoutManager) noexcept;

			/**
			 * @brief Initializes per-frame SSBO storage and descriptor sets for frames-in-flight synchronization.
			 * @param renderer A reference to the graphics renderer (frames-in-flight count, layout manager, descriptor pool).
			 * @return bool
			 */
			[[nodiscard]]
			bool initializePerFrameBuffers (Graphics::Renderer & renderer) noexcept;

			/**
			 * @brief Returns whether the per-frame buffers were successfully created.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isInitialized () const noexcept
			{
				return !m_buffers.empty();
			}

			/**
			 * @brief Resets the frame-linear staging cursor and targets the frame-in-flight buffer.
			 * @note Must be called once per rendered frame, before any Scene::prepareRender().
			 * The Renderer drives this through Scene::beginRenderFrame().
			 * @param frameIndex The current frame-in-flight index.
			 */
			void
			beginFrame (uint32_t frameIndex) noexcept
			{
				++m_frameSerial;
				m_stagedFrameIndex = frameIndex;
				m_stagedEntries.clear();
				m_stagedPathDirectory.clear();
				m_stagedPathPoints.clear();
				m_stagedDebugPaths.clear();
				m_stagedDebugPoints.clear();
				m_temporalHistoryInvalidations.clear();
			}

			/**
			 * @brief Stages the previous view-projection matrices for the primary view target.
			 * @note Reserved for the velocity/motion-vector pass. Only the primary view target
			 * (RenderTargetType::View) writes it; render-to-texture targets must not.
			 * @warning Both matrices MUST be unjittered (see the Header note): the TAA jitter is a
			 * per-draw push constant, it must never be baked in a matrix a velocity consumer reads.
			 * @param previousViewProjectionMatrix The previous frame view-projection matrix.
			 * @param previousViewProjectionInfinityMatrix The previous frame view-projection matrix
			 * built with the infinity (translation-free) view, for the sky background.
			 */
			void
			setPreviousViewProjectionMatrices (const Base::Math::Matrix< 4, float > & previousViewProjectionMatrix, const Base::Math::Matrix< 4, float > & previousViewProjectionInfinityMatrix) noexcept
			{
				m_stagedHeader.previousViewProjectionMatrix = previousViewProjectionMatrix;
				m_stagedHeader.previousViewProjectionInfinityMatrix = previousViewProjectionInfinityMatrix;
			}

			/**
			 * @brief Stages the vegetation wind state of this frame.
			 * @warning ⚠️ @a previousTime must be the time the PREVIOUS frame displaced with, not
			 * this one. The vertex stage builds the previous position from it, and that is the only
			 * thing that makes a swaying tree report a real velocity instead of zero.
			 * @param direction The wind direction, normalized.
			 * @param strength The tip displacement, in metres.
			 * @param time The wind time of this frame, in seconds.
			 * @param previousTime The wind time of the previous frame, in seconds.
			 * @param gust The gust envelope, in [0, 1].
			 */
			void
			setWindState (const Base::Math::Vector< 3, float > & direction, float strength, float time, float previousTime, float gust) noexcept
			{
				m_stagedHeader.windDirectionStrength = {direction[Base::Math::X], direction[Base::Math::Y], direction[Base::Math::Z], strength};
				m_stagedHeader.windTimes = {time, previousTime, gust, 0.0F};
			}

			/**
			 * @brief Returns the serial number of the frame being staged (incremented by beginFrame(), never 0 once staging began).
			 * @note An instance records it with its slot: a slot from an older frame names ANOTHER instance's entry now.
			 * @return uint64_t
			 */
			[[nodiscard]]
			uint64_t
			frameSerial () const noexcept
			{
				return m_frameSerial;
			}

			/**
			 * @brief Stages one per-instance entry and returns its frame-linear slot.
			 * @param modelMatrix The instance world model matrix.
			 * @param previousModelMatrix The instance world model matrix of the previous frame.
			 * @return uint32_t The slot to encode in the firstInstance draw parameter.
			 */
			[[nodiscard]]
			uint32_t
			stageEntry (const Base::Math::Matrix< 4, float > & modelMatrix, const Base::Math::Matrix< 4, float > & previousModelMatrix) noexcept
			{
				const auto slot = static_cast< uint32_t >(m_stagedEntries.size());

				m_stagedEntries.emplace_back(modelMatrix, previousModelMatrix);

				return slot;
			}

			/**
			 * @brief Stages the points of a path drawn through the entry `slot` (the one stageEntry() just returned).
			 * @note Render thread, inside prepareRender(), like stageEntry(). The vertex stage finds them through
			 * pathDirectory[gl_InstanceIndex] (Saphir, the path ribbon).
			 * @param slot The instance's entry slot.
			 * @note A path with no point is still staged (an empty entry): its vertex stage reads the entry whatever.
			 * @param current The points of the frame (xyz in the entity's space, w the arc length); may be empty.
			 * @param previous The same points at the previous rendered frame, or an empty span for none (previous =
			 * current: no velocity). Otherwise as many as `current`.
			 */
			void stagePath (uint32_t slot, std::span< const Base::Math::Vector< 4, float > > current, std::span< const Base::Math::Vector< 4, float > > previous) noexcept;

			/**
			 * @brief Declares a region whose temporal history is invalid this frame (render thread, the primary view).
			 * @details The renderer marks its screen footprint reactive in the scene pass, so the temporal effects replace
			 * their history there for one frame. A path whose point count changed declares its OLD shape (the pixels it
			 * left keep a ghost otherwise). Beyond MaxTemporalHistoryInvalidations a frame keeps one union box.
			 * @param modelMatrix The entity's model matrix.
			 * @param minimum The box minimum, in the entity's space.
			 * @param maximum The box maximum, in the entity's space.
			 * @param margin The extent around the box: entity units, or pixels.
			 * @param marginInPixels Whether the margin is in pixels.
			 */
			void invalidateTemporalHistory (const Base::Math::Matrix< 4, float > & modelMatrix, const Base::Math::Vector< 3, float > & minimum, const Base::Math::Vector< 3, float > & maximum, float margin, bool marginInPixels) noexcept;

			/**
			 * @brief Returns the regions whose temporal history is invalid this frame.
			 * @return std::span< const TemporalHistoryInvalidation >
			 */
			[[nodiscard]]
			std::span< const TemporalHistoryInvalidation >
			temporalHistoryInvalidations () const noexcept
			{
				return m_temporalHistoryInvalidations;
			}

			/**
			 * @brief Stages a path for the DEBUG overlay, in world space.
			 * @note Render thread, from the primary view's prepareRender().
			 * @param modelMatrix The path instance's model matrix.
			 * @param points Its points in its entity's space (w the arc length).
			 * @param color The colour as displayed (sRGB) and the opacity.
			 * @param style (half width, 1 if in pixels, 1 if round, miter limit).
			 */
			void stageDebugPath (const Base::Math::Matrix< 4, float > & modelMatrix, std::span< const Base::Math::Vector< 4, float > > points, const Base::Math::Vector< 4, float > & color, const Base::Math::Vector< 4, float > & style) noexcept;

			/**
			 * @brief Returns the paths the debug overlay draws this frame.
			 * @return const std::vector< DebugPath > &
			 */
			[[nodiscard]]
			const std::vector< DebugPath > &
			debugPaths () const noexcept
			{
				return m_stagedDebugPaths;
			}

			/**
			 * @brief Returns their points: world xyz, w the arc length.
			 * @return const std::vector< Base::Math::Vector< 4, float > > &
			 */
			[[nodiscard]]
			const std::vector< Base::Math::Vector< 4, float > > &
			debugPathPoints () const noexcept
			{
				return m_stagedDebugPoints;
			}

			/**
			 * @brief Uploads the staged header and entries to the current frame-in-flight SSBO.
			 * @note Called at the end of every Scene::prepareRender(). The upload always covers
			 * the whole staged range from the frame start, so successive calls within one frame
			 * are cumulative and idempotent. Grows the buffer when the staged range exceeds its
			 * capacity, retiring the previous buffer through the deferred destructor.
			 * @warning A growth gives the frame a NEW descriptor set (the old one and the old buffers are retired, never
			 * rewritten): the passes recorded earlier in the frame (shadow maps, render-to-textures) keep the set they
			 * bound, whose buffer holds the entries they read. Re-read descriptorSet() after this call.
			 * @return bool
			 */
			[[nodiscard]]
			bool updateVideoMemory () noexcept;

			/**
			 * @brief Returns the instance transforms SSBO for the given frame index.
			 * @param frameIndex The current frame-in-flight index.
			 * @return const Vulkan::ShaderStorageBufferObject *
			 */
			[[nodiscard]]
			const Vulkan::ShaderStorageBufferObject *
			buffer (uint32_t frameIndex) const noexcept
			{
				if ( frameIndex >= m_buffers.size() )
				{
					return nullptr;
				}

				return m_buffers[frameIndex].get();
			}

			/**
			 * @brief Returns the descriptor set exposing the InstanceTransforms SSBO for the given frame index.
			 * @note Bound at the SetType::PerSceneTransforms index by programs consuming the SSBO.
			 * @param frameIndex The current frame-in-flight index.
			 * @return const Vulkan::DescriptorSet *
			 */
			[[nodiscard]]
			const Vulkan::DescriptorSet *
			descriptorSet (uint32_t frameIndex) const noexcept
			{
				if ( frameIndex >= m_descriptorSets.size() )
				{
					return nullptr;
				}

				return m_descriptorSets[frameIndex].get();
			}

			/**
			 * @brief Returns the number of entries staged for the current frame.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			entryCount () const noexcept
			{
				return static_cast< uint32_t >(m_stagedEntries.size());
			}

		private:

			/**
			 * @brief Points the frame's descriptor set (binding 0) at the frame's SSBO.
			 * @param frameIndex The frame-in-flight index.
			 * @return bool
			 */
			[[nodiscard]]
			bool writeBufferToDescriptorSet (uint32_t frameIndex) noexcept;

			/**
			 * @brief Gives a frame a new descriptor set pointing at its current buffers, retiring the previous set.
			 * @note A set bound by a command buffer already recorded must never be updated (VUID-vkUpdateDescriptorSets-
			 * None-03047): a growth inside a frame happens after its shadow maps and render-to-textures were recorded.
			 * @param frameIndex The frame-in-flight index.
			 * @return bool False when the new set could not be made (the old one is kept).
			 */
			[[nodiscard]]
			bool replaceDescriptorSet (uint32_t frameIndex) noexcept;

			/**
			 * @brief Makes a frame buffer hold at least `requiredBytes`, retiring the old one (power-of-two growth).
			 * @param buffer The frame's buffer.
			 * @param requiredBytes The size needed.
			 * @param initialBytes The size of a first buffer.
			 * @param grown Set true when the buffer was replaced (its descriptor must be rewritten).
			 * @return bool
			 */
			[[nodiscard]]
			bool ensureCapacity (std::unique_ptr< Vulkan::ShaderStorageBufferObject > & buffer, VkDeviceSize requiredBytes, VkDeviceSize initialBytes, bool & grown) noexcept;

			/** @brief Reference to the Vulkan device for SSBO creation. */
			std::shared_ptr< Vulkan::Device > m_device;
			/** @brief Deferred-destruction queue for in-flight-safe buffer retirement. */
			Vulkan::DeferredDestructor * m_deferredDestructor{nullptr};
			/** @brief The pool and the layout the per-frame descriptor sets come from (a growth makes a new set). */
			std::shared_ptr< Vulkan::DescriptorPool > m_descriptorPool;
			std::shared_ptr< Vulkan::DescriptorSetLayout > m_descriptorSetLayout;
			/** @brief Per-frame instance transforms SSBOs (one per frame-in-flight). */
			std::vector< std::unique_ptr< Vulkan::ShaderStorageBufferObject > > m_buffers;
			/** @brief Per-frame descriptor sets (binding 0 = the frame's SSBO, 1 = the path directory, 2 = the path points); replaced on buffer growth. */
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_descriptorSets;
			/** @brief Per-frame path directory SSBOs (binding 1: a PathSpan per entry slot). */
			std::vector< std::unique_ptr< Vulkan::ShaderStorageBufferObject > > m_pathDirectoryBuffers;
			/** @brief Per-frame path point SSBOs (binding 2). */
			std::vector< std::unique_ptr< Vulkan::ShaderStorageBufferObject > > m_pathPointBuffers;
			/** @brief Staged entries for the current frame (persistent capacity, cleared by beginFrame()). */
			std::vector< Entry > m_stagedEntries;
			/** @brief Staged path directory (indexed by entry slot) and points for the current frame. */
			std::vector< PathSpan > m_stagedPathDirectory;
			std::vector< PathPoint > m_stagedPathPoints;
			/** @brief The debug overlay's paths of the current frame (CPU side only). */
			std::vector< DebugPath > m_stagedDebugPaths;
			std::vector< Base::Math::Vector< 4, float > > m_stagedDebugPoints;
			/** @brief The regions whose temporal history is invalid this frame (persistent capacity, cleared by beginFrame()). */
			std::vector< TemporalHistoryInvalidation > m_temporalHistoryInvalidations;
			/** @brief Staged header for the current frame (primary view target matrices). */
			Header m_stagedHeader{};
			/** @brief Serial number of the frame being staged, incremented by beginFrame(). */
			uint64_t m_frameSerial{0};
			/** @brief Frame-in-flight index targeted by the staging, set by beginFrame(). */
			uint32_t m_stagedFrameIndex{0};
	};
}
