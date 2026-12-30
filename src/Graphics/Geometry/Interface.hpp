/*
 * src/Graphics/Geometry/Interface.hpp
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

/* Local inclusions for inheritances. */
#include "Resources/ResourceTrait.hpp"

/* STL inclusions. */
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

/* Local inclusions for usages. */
#include "Graphics/Geometry/SubGeometry.hpp" // IWYU pragma: export (every geometry holds its sub-geometries through this interface)
#include "Graphics/Geometry/Types.hpp"
#include "Graphics/Types.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "Math/Vector.hpp"
#include "MeshShadingSurface.hpp"
#include "VertexFactory/Grid.hpp"
#include "VertexFactory/Shape.hpp"
#include "VertexFactory/Types.hpp"
#include "Vulkan/AccelerationStructure.hpp" // IWYU pragma: export (the derived geometries own their GPU buffers by unique_ptr)
#include "Vulkan/IndexBufferObject.hpp" // IWYU pragma: export (idem)
#include "Vulkan/VertexBufferObject.hpp" // IWYU pragma: export (idem)

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class TransferManager;
}

namespace EmEn::Vulkan
{
	class DescriptorSet;
	class TextureInterface;
}

namespace EmEn::Graphics
{
	class Frustum;
}

namespace EmEn::Graphics::Geometry
{
	struct LODView;
}

namespace EmEn::Graphics::Geometry
{
	/**
	 * @brief This is the base of all geometry compatible with the graphic engine.
	 * @extends EmEn::Resources::ResourceTrait Every material is a resource.
	 */
	class EMEN_API Interface : public Resources::ResourceTrait
	{
		public:

			/**
			 * @brief Destructs the geometry interface.
			 * @note The BLAS is routed through the renderer's deferred destructor: a
			 * geometry resource can be unloaded at runtime while command buffers
			 * (ray queries) referencing its acceleration structure are still in flight.
			 */
			~Interface () override;

			/**
			 * @brief Returns whether the tangent space is present in local data.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			tangentSpaceEnabled () const noexcept
			{
				return this->isFlagEnabled(EnableTangentSpace);
			}

			/**
			 * @brief Returns whether normals are present in local data.
			 * @note If the tangent space is present, normals are available.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			normalEnabled () const noexcept
			{
				if ( this->isFlagEnabled(EnableTangentSpace) )
				{
					return true;
				}

				return this->isFlagEnabled(EnableNormal);
			}

			/**
			 * @brief Returns whether the primary texture coordinates are present in local data.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			primaryTextureCoordinatesEnabled () const noexcept
			{
				return this->isFlagEnabled(EnablePrimaryTextureCoordinates);
			}

			/**
			 * @brief Returns whether alternate texture coordinates are present in local data.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			secondaryTextureCoordinatesEnabled () const noexcept
			{
				return this->isFlagEnabled(EnableSecondaryTextureCoordinates);
			}

			/**
			 * @brief Returns whether vertex colors are present in local data.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			vertexColorEnabled () const noexcept
			{
				return this->isFlagEnabled(EnableVertexColor);
			}

			/**
			 * @brief Returns whether influences are present in local data.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			influenceEnabled () const noexcept
			{
				return this->isFlagEnabled(EnableInfluence);
			}

			/**
			 * @brief Returns whether weights are present in local data.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			weightEnabled () const noexcept
			{
				return this->isFlagEnabled(EnableWeight);
			}

			/**
			 * @brief Returns whether primary texture coordinates are 3D.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			primaryTextureCoordinates3DEnabled () const noexcept
			{
				if ( !this->isFlagEnabled(EnablePrimaryTextureCoordinates) )
				{
					return false;
				}

				return this->isFlagEnabled(Enable3DPrimaryTextureCoordinates);
			}

			/**
			 * @brief Returns whether secondary texture coordinates are 3D.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			secondaryTextureCoordinates3DEnabled () const noexcept
			{
				if ( !this->isFlagEnabled(EnableSecondaryTextureCoordinates) )
				{
					return false;
				}

				return this->isFlagEnabled(Enable3DSecondaryTextureCoordinates);
			}

			/**
			 * @brief Returns whether the geometry needs dynamic VBO.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			useDynamicVertexBuffer () const noexcept
			{
				return this->isFlagEnabled(EnableDynamicVertexBuffer);
			}

			/**
			 * @brief Returns whether the geometry defines absolute positions.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			useAbsolutePosition () const noexcept
			{
				return this->isFlagEnabled(EnableAbsolutePosition);
			}

			/**
			 * @brief Returns whether the geometry use primitive restart index.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			usePrimitiveRestart () const noexcept
			{
				return this->isFlagEnabled(EnablePrimitiveRestart);
			}

			/**
			 * @brief Returns whether the vertex stage builds this geometry's surface from a height field.
			 * @note Such a geometry's vertex buffer holds the flat positions of a shared patch only. The
			 * height, the tangent frame and the primary texture coordinates come from its surface
			 * descriptor set (surfaceDescriptorSet()), so its attribute flags are all OFF — ask
			 * surfaceProvidesTangentSpace() and surfaceProvidesPrimaryTextureCoordinates() what it can
			 * give a material, never tangentSpaceEnabled(), which describes the VERTEX BUFFER.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			heightfieldSurfaceEnabled () const noexcept
			{
				return this->isFlagEnabled(EnableHeightfieldSurface);
			}

			/**
			 * @brief Returns whether this geometry is a mesh-shading surface (Geometry::MeshShadingSurface).
			 * @note The flag alone: whether the device can draw it that way is the generator's question
			 * (Vulkan::Device::meshShadersEnabled()); without mesh shaders the geometry draws as its buffer.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			meshShadingSurfaceEnabled () const noexcept
			{
				return this->isFlagEnabled(EnableMeshShadingSurface);
			}

			/**
			 * @brief Returns whether this heightfield-style surface is an OCEAN (FFT waves on LOD rings) rather than a
			 * CDLOD terrain.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			oceanSurfaceEnabled () const noexcept
			{
				return this->isFlagEnabled(EnableOceanSurface);
			}

			/**
			 * @brief Returns the tiling a mesh-shading surface is drawn with.
			 * @return const MeshShadingSurface * Null for every other geometry.
			 */
			[[nodiscard]]
			virtual
			const MeshShadingSurface *
			meshShadingSurface () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns the tiling a mesh-shading surface is drawn with, for the camera of one pass.
			 * @note A fixed surface answers meshShadingSurface(). A surface that FOLLOWS the camera — a terrain's detail
			 * window (HeightfieldDetailSurfaceResource) — moves its tiling with the pass's camera, the one the draw
			 * pushes (the main camera in a shadow pass).
			 * @param view The view its details are picked for: the camera of the pass, the MAIN one in a shadow pass.
			 * @return std::optional< MeshShadingSurface > Nothing for every other geometry.
			 */
			[[nodiscard]]
			virtual
			std::optional< MeshShadingSurface >
			meshShadingSurfaceFor ([[maybe_unused]] const LODView & view) const noexcept
			{
				if ( const auto * surface = this->meshShadingSurface(); surface != nullptr )
				{
					return *surface;
				}

				return std::nullopt;
			}

			/**
			 * @brief Returns whether a material can get a full tangent frame on this geometry, from the
			 * vertex buffer or synthesized by the vertex stage.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			surfaceProvidesTangentSpace () const noexcept
			{
				return this->tangentSpaceEnabled() || this->heightfieldSurfaceEnabled();
			}

			/**
			 * @brief Returns whether a material can get a normal on this geometry, from the vertex buffer
			 * or synthesized by the vertex stage.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			surfaceProvidesNormal () const noexcept
			{
				return this->normalEnabled() || this->heightfieldSurfaceEnabled();
			}

			/**
			 * @brief Returns whether a material can get 2D primary texture coordinates on this geometry,
			 * from the vertex buffer or synthesized by the vertex stage.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			surfaceProvidesPrimaryTextureCoordinates () const noexcept
			{
				return this->primaryTextureCoordinatesEnabled() || this->heightfieldSurfaceEnabled();
			}

			/**
			 * @brief Returns the descriptor set the vertex and fragment stages read the synthesized
			 * surface from, for the frame being recorded.
			 * @note Only a geometry with EnableHeightfieldSurface has one; it takes the PerModel set
			 * index of the program (a heightfield is never skinned). Its layout is the one returned by
			 * Saphir::Generator::getHeightfieldSurfaceDescriptorSetLayout().
			 * @return const Vulkan::DescriptorSet * Null when the geometry has no surface set yet.
			 */
			[[nodiscard]]
			virtual
			const Vulkan::DescriptorSet *
			surfaceDescriptorSet () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Updates what the synthesized surface of this frame needs on the GPU, before the first
			 * pass of the frame records anything.
			 * @note Render thread, once per frame, behind the in-flight fence of `frameIndex` and BEFORE
			 * the shadow maps (Renderer::updateSurfaceGeometries()). A geometry that must copy into its
			 * surface images submits its own work to the graphics queue here: queue order puts it ahead
			 * of every pass of the frame, and the frame fence covers it (a fence signal includes every
			 * command submitted earlier to the queue).
			 * @param lodViewPosition World-space position of the MAIN camera for this frame.
			 * @param frameIndex The frame-in-flight index being prepared.
			 * @return bool
			 */
			virtual
			bool
			updateSurfaceVideoMemory ([[maybe_unused]] const Base::Math::Vector< 3, float > & lodViewPosition, [[maybe_unused]] uint32_t frameIndex) noexcept
			{
				return true;
			}

			/**
			 * @brief Records that a pass of the rendered frame `frameCursor` draws (or tries to draw) this geometry's
			 * synthesized surface.
			 * @note Render thread (RenderableInstance::Abstract::bindPerModelSet(), every pass). The renderer updates only
			 * the surfaces drawn in the previous frame (Renderer::updateSurfaceGeometries()): the sea or the terrain of an
			 * inactive scene costs nothing (owner decision 2026-09-30). A geometry whose surface is another's (a detail
			 * surface on a terrain) forwards the mark to that one.
			 * @param frameCursor The rendered-frame cursor (RenderableInstance::Abstract's skinning frame cursor).
			 */
			virtual
			void
			markSurfaceDrawn (uint64_t frameCursor) const noexcept
			{
				m_surfaceDrawnFrame.store(frameCursor, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns the last rendered frame that drew this geometry's surface (markSurfaceDrawn()), 0 if none.
			 * @return uint64_t
			 */
			[[nodiscard]]
			uint64_t
			surfaceDrawnFrame () const noexcept
			{
				return m_surfaceDrawnFrame.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Records that the renderer updated this geometry's surface for the rendered frame `frameCursor`.
			 * @note Render thread (Renderer::updateSurfaceGeometries()). A draw that finds no surface set in a frame that
			 * did NOT update it is the expected first-frame skip; in a frame that did, a contract violation.
			 * @param frameCursor The rendered-frame cursor.
			 */
			void
			markSurfaceUpdated (uint64_t frameCursor) noexcept
			{
				m_surfaceUpdatedFrame.store(frameCursor, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns the last rendered frame whose surface update ran (markSurfaceUpdated()), 0 if none.
			 * @note A geometry whose surface is another's answers for that one.
			 * @return uint64_t
			 */
			[[nodiscard]]
			virtual
			uint64_t
			surfaceUpdatedFrame () const noexcept
			{
				return m_surfaceUpdatedFrame.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Appends what a ray needs to read the masks of this surface at a hit (the record of
			 * Scenes::RayTableLayout::SurfaceMasksWords words) and returns the texture which holds them.
			 * @note Render thread, per frame and per render target (Scenes::SceneMetaData::rebuild()), after
			 * updateSurfaceVideoMemory() of the frame. The FIRST float of the record is the scene's: it writes there the
			 * bindless slot of the returned texture. The positions of the record are in the space of the geometry: a
			 * program brings its hit there before reading.
			 * @param words Where the record is appended, four floats a word.
			 * @return std::shared_ptr< Vulkan::TextureInterface > A 2D array texture, one layer per level, the SAME
			 * object from one frame to the next; nullptr, and nothing appended, for a geometry which gives no masks.
			 */
			[[nodiscard]]
			virtual
			std::shared_ptr< Vulkan::TextureInterface >
			exportRTSurfaceMasks ([[maybe_unused]] std::vector< float > & words) const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns a vertex buffer dedicated to ray tracing, when the rendering one cannot be traced.
			 * @note A heightfield's rendering buffer is a flat patch the vertex stage displaces: it holds
			 * no surface a BLAS could be built from. Such a geometry keeps a separate proxy — built on the
			 * CPU, with the full float layout of dedicatedRTVertexFlags() — that the BLAS and the hit
			 * shaders read instead. Null for every other geometry: they trace their own buffer.
			 * @return const Vulkan::VertexBufferObject *
			 */
			[[nodiscard]]
			virtual
			const Vulkan::VertexBufferObject *
			dedicatedRTVertexBufferObject () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns the triangle-list index buffer that goes with dedicatedRTVertexBufferObject().
			 * @return const Vulkan::IndexBufferObject *
			 */
			[[nodiscard]]
			virtual
			const Vulkan::IndexBufferObject *
			dedicatedRTIndexBufferObject () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns the geometry flags describing the layout of dedicatedRTVertexBufferObject().
			 * @note The hit shaders find the normal and the UV in a vertex from these flags.
			 * @return uint32_t
			 */
			[[nodiscard]]
			virtual
			uint32_t
			dedicatedRTVertexFlags () const noexcept
			{
				return 0;
			}

			/**
			 * @brief Returns the vertex buffer ray tracing reads: the dedicated one when there is one.
			 * @return const Vulkan::VertexBufferObject *
			 */
			[[nodiscard]]
			const Vulkan::VertexBufferObject *
			rtVertexBufferObject () const noexcept
			{
				if ( const auto * dedicated = this->dedicatedRTVertexBufferObject(); dedicated != nullptr )
				{
					return dedicated;
				}

				return this->vertexBufferObject();
			}

			/**
			 * @brief Returns the geometry flags describing the vertex buffer ray tracing reads.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			rtVertexFlags () const noexcept
			{
				if ( this->dedicatedRTVertexBufferObject() != nullptr )
				{
					return this->dedicatedRTVertexFlags();
				}

				return this->flags();
			}

			/**
			 * @brief Returns whether the geometry is ready.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool isCreated () const noexcept = 0;

			/**
			 * @brief Returns the topology to draw this geometry.
			 * @return Topology
			 */
			[[nodiscard]]
			virtual Topology topology () const noexcept = 0;

			/**
			 * @brief subGeometryCount
			 * @return uint32_t
			 */
			[[nodiscard]]
			virtual uint32_t subGeometryCount () const noexcept = 0;

			/**
			 * @brief Returns the sub-geometry range [offset, length].
			 * @param subGeometryIndex The sub-geometry index.
			 * @return std::array< uint32_t, 2 >
			 */
			[[nodiscard]]
			virtual std::array< uint32_t, 2 > subGeometryRange (uint32_t subGeometryIndex) const noexcept = 0;

			/**
			 * @brief Returns the bounding box surrounding the renderable.
			 * @return const Base::Math::Space3D::AACuboid< float > &
			 */
			[[nodiscard]]
			virtual const Base::Math::Space3D::AACuboid< float > & boundingBox () const noexcept = 0;

			/**
			 * @brief Returns the bounding sphere surrounding the renderable.
			 * @return const Base::Math::Space3D::Sphere< float > &
			 */
			[[nodiscard]]
			virtual const Base::Math::Space3D::Sphere< float > & boundingSphere () const noexcept = 0;

			/**
			 * @brief Returns the vertex buffer object.
			 * @return const Vulkan::VertexBufferObject *
			 */
			[[nodiscard]]
			virtual const Vulkan::VertexBufferObject * vertexBufferObject () const noexcept = 0;

			/**
			 * @brief Returns the index buffer object.
			 * @return const Vulkan::IndexBufferObject *
			 */
			[[nodiscard]]
			virtual const Vulkan::IndexBufferObject * indexBufferObject () const noexcept = 0;

			/**
			 * @brief Returns whether the geometry use an index buffer object for drawing.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool useIndexBuffer () const noexcept = 0;

			/**
			 * @brief Creates the geometry in the video memory from the local data.
			 * @param transferManager A reference to the transfer manager.
			 * @return bool
			 */
			virtual bool createOnHardware (Vulkan::TransferManager & transferManager) noexcept = 0;

			/**
			 * @brief Updates the geometry in the video memory from the local data.
			 * @note The geometry must have been previously created in video memory.
			 * @return bool
			 */
			virtual bool updateVideoMemory () noexcept = 0;

			/**
			 * @brief Destroys resource from the video memory.
			 * @param clearLocalData Erase local data too.
			 */
			virtual void destroyFromHardware (bool clearLocalData) noexcept = 0;

			/**
			 * @brief Returns the bottom-level acceleration structure (BLAS) for ray tracing.
			 * @note Returns nullptr if ray tracing is not available or geometry hasn't been built yet.
			 * @return const Vulkan::AccelerationStructure *
			 */
			[[nodiscard]]
			const Vulkan::AccelerationStructure *
			accelerationStructure () const noexcept
			{
				return m_accelerationStructure.get();
			}

			/**
			 * @brief Returns whether the built BLAS no longer describes the geometry.
			 * @note Set by a geometry that REPLACES its vertex data after the initial upload — today
			 * the adaptive terrain grid, whose sub-grid slides with the camera. The rebuild cannot
			 * happen where the data changes (a worker thread), so the flag is consumed on the frame
			 * path by Scenes::SceneMetaData::rebuild(), next to the on-demand build of a missing BLAS.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isAccelerationStructureStale () const noexcept
			{
				return m_accelerationStructureStale.load(std::memory_order_acquire);
			}

			/**
			 * @brief Returns the first index of every geometry the BLAS was actually built with.
			 * @note One entry per VkAccelerationStructureGeometryKHR, in BLAS order, so a ray
			 * query's geometry index addresses it directly. It is the ONLY description of the
			 * partition outside buildAccelerationStructure(): the decision not to partition
			 * (single sub-geometry, or the TriangleStrip CPU-index fallback whose converted
			 * indices no longer map to the original ranges) lives in ONE place and the RT
			 * metadata reads the result rather than re-deriving the condition. Empty until the
			 * BLAS is built.
			 * @return const std::vector< uint32_t > &
			 */
			[[nodiscard]]
			const std::vector< uint32_t > &
			BLASGeometryFirstIndices () const noexcept
			{
				return m_BLASGeometryFirstIndices;
			}

			/**
			 * @brief Builds the bottom-level acceleration structure (BLAS) for this geometry.
			 * @note Builds for any triangle-based topology (TriangleList, TriangleStrip).
			 * For TriangleStrip, calls generateTriangleListIndicesForRT() to convert indices.
			 * Can be called on-demand when the RT builder becomes available after initial loading.
			 */
			void buildAccelerationStructure () noexcept;

			/**
			 * @brief Returns whether this geometry uses adaptive LOD rendering.
			 * @note When true, the renderer should use getAdaptiveDrawCallCount() and getAdaptiveDrawCallRange().
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			isAdaptiveLOD () const noexcept
			{
				return false;
			}

			/**
			 * @brief Selects what an adaptive geometry draws for ONE render pass: the level of detail of
			 * each of its parts, and which parts the pass sees at all.
			 * @note ⚠️ The two view arguments answer two DIFFERENT questions and may come from two
			 * different cameras. The level of detail is a property of the PICTURE a viewer looks at, so
			 * `lodView` is the camera whose picture this is — for a shadow map that is the MAIN
			 * camera, never the light: a caster tessellated from the light's point of view is not the
			 * mesh the receiver is drawn with, and the mismatch is a shadow that swims at every level
			 * boundary (Strugar, "Continuous Distance-Dependent Level of Detail for Rendering
			 * Heightmaps", 2010, § node selection). The frustum culls the parts, so it IS the pass's
			 * own — the light's for a shadow map.
			 * @note Call it once per pass, on the render thread, before getAdaptiveDrawCallCount(),
			 * getAdaptiveDrawCallRange() and the stitching queries, which read what it selected.
			 * @param lodView The view the levels are picked for.
			 * @param cullingFrustum The pass's frustum, or nullptr to draw every part (a multi-view target: one draw covers every view).
			 * @param worldCoordinates The instance's world frame, or nullptr for the world origin.
			 */
			virtual
			void
			prepareAdaptiveRendering ([[maybe_unused]] const LODView & lodView, [[maybe_unused]] const Frustum * cullingFrustum, [[maybe_unused]] const Base::Math::CartesianFrame< float > * worldCoordinates) const noexcept
			{

			}

			/**
			 * @brief Returns the number of draw calls selected by prepareAdaptiveRendering().
			 * @return uint32_t
			 */
			[[nodiscard]]
			virtual
			uint32_t
			getAdaptiveDrawCallCount () const noexcept
			{
				return 1;
			}

			/**
			 * @brief Returns the index range of a draw call selected by prepareAdaptiveRendering().
			 * @param drawCallIndex The draw call index (0 to getAdaptiveDrawCallCount()-1).
			 * @return std::array< uint32_t, 2 > The [indexOffset, indexCount] for this draw call.
			 */
			[[nodiscard]]
			virtual
			std::array< uint32_t, 2 >
			getAdaptiveDrawCallRange ([[maybe_unused]] uint32_t drawCallIndex) const noexcept
			{
				return this->subGeometryRange(0);
			}

			/**
			 * @brief Returns the per-draw constants of a draw call selected by prepareAdaptiveRendering().
			 * @note Only a heightfield surface has them (the node's placement, pushed right before its draw
			 * at the program's Saphir::Program::heightfieldPushConstantOffset()); every other adaptive
			 * geometry draws index ranges and ignores this.
			 * @param drawCallIndex The draw call index (0 to getAdaptiveDrawCallCount()-1).
			 * @return std::array< float, 4 >
			 */
			[[nodiscard]]
			virtual
			std::array< float, 4 >
			getAdaptiveDrawCallConstants ([[maybe_unused]] uint32_t drawCallIndex) const noexcept
			{
				return {0.0F, 0.0F, 0.0F, 0.0F};
			}

			/**
			 * @brief Returns the number of stitching draw calls after prepareAdaptiveRendering().
			 * @return uint32_t The number of stitching draw calls.
			 */
			[[nodiscard]]
			virtual
			uint32_t
			getStitchingDrawCallCount () const noexcept
			{
				return 0;
			}

			/**
			 * @brief Returns the index range for a specific stitching draw call.
			 * @param drawCallIndex The stitching draw call index.
			 * @return std::array< uint32_t, 2 > The [indexOffset, indexCount] for this draw call.
			 */
			[[nodiscard]]
			virtual
			std::array< uint32_t, 2 >
			getStitchingDrawCallRange ([[maybe_unused]] uint32_t drawCallIndex) const noexcept
			{
				return {0, 0};
			}

		protected:

			/**
			 * @brief Constructs an abstract geometry.
			 * @param serviceProvider A reference to the service provider.
			 * @param name A reference to a string for the resource name.
			 * @param geometryFlagBits The geometry resource flag bits.
			 */
			Interface (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t geometryFlagBits) noexcept
				: ResourceTrait{serviceProvider, name, geometryFlagBits}
			{

			}

			/**
			 * @brief Returns the size of the primary texture coordinates attribute.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			getPrimaryTextureCoordinatesAttribSize () const noexcept
			{
				if ( !this->isFlagEnabled(EnablePrimaryTextureCoordinates) )
				{
					return 0;
				}

				return this->isFlagEnabled(Enable3DPrimaryTextureCoordinates) ? 3 : 2;
			}

			/**
			 * @brief Returns the size of the secondary texture coordinates attribute.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			getSecondaryTextureCoordinatesAttribSize () const noexcept
			{
				if ( !this->isFlagEnabled(EnableSecondaryTextureCoordinates) )
				{
					return 0;
				}

				return this->isFlagEnabled(Enable3DSecondaryTextureCoordinates) ? 3 : 2;
			}

			/**
			 * @brief Returns the normal format.
			 * @return Libraries::VertexFactory::NormalType
			 */
			Base::VertexFactory::NormalType
			getNormalsFormat () const noexcept
			{
				using namespace Base::VertexFactory;

				if ( this->isFlagEnabled(EnableTangentSpace) )
				{
					return NormalType::TBNSpace;
				}

				if ( this->isFlagEnabled(EnableNormal) )
				{
					return NormalType::Normal;
				}

				return NormalType::None;
			}

			/**
			 * @brief Returns the primary texture coordinates format.
			 * @return Libraries::VertexFactory::TextureCoordinatesType
			 */
			Base::VertexFactory::TextureCoordinatesType
			getPrimaryTextureCoordinatesFormat () const noexcept
			{
				using namespace Base::VertexFactory;

				if ( !this->isFlagEnabled(EnablePrimaryTextureCoordinates) )
				{
					return TextureCoordinatesType::None;
				}

				return this->isFlagEnabled(Enable3DPrimaryTextureCoordinates) ? TextureCoordinatesType::UVW : TextureCoordinatesType::UV;
			}

			/**
			 * @brief Returns the secondary texture coordinates format.
			 * @return Libraries::VertexFactory::TextureCoordinatesType
			 */
			Base::VertexFactory::TextureCoordinatesType
			getSecondaryTextureCoordinatesFormat () const noexcept
			{
				using namespace Base::VertexFactory;

				if ( !this->isFlagEnabled(EnableSecondaryTextureCoordinates) )
				{
					return TextureCoordinatesType::None;
				}

				return this->isFlagEnabled(Enable3DSecondaryTextureCoordinates) ? TextureCoordinatesType::UVW : TextureCoordinatesType::UV;
			}

			/**
			 * @brief Builds a simple geometry batch by specifying only the vertex count.
			 * @param length The vertex count.
			 * @param subGeometries A reference to a sub geometry list.
			 * @return bool
			 */
			static bool buildSubGeometries (std::vector< SubGeometry > & subGeometries, uint32_t length) noexcept;

			/**
			 * @brief Builds geometry batches from shape.
			 * @param shape A reference to a shape.
			 * @param subGeometries A reference to a sub geometry list.
			 * @return bool
			 */
			static bool buildSubGeometries (std::vector< SubGeometry > & subGeometries, const Base::VertexFactory::Shape< float > & shape) noexcept;

			/**
			 * @brief Builds geometry batches from grid.
			 * @param grid A reference to a grid.
			 * @param subGeometries A reference to a sub geometry list.
			 * @return bool
			 */
			static bool buildSubGeometries (std::vector< SubGeometry > & subGeometries, const Base::VertexFactory::Grid< float > & grid) noexcept;

			/**
			 * @brief Generates triangle-list indices for BLAS building when the native topology is not TriangleList.
			 * @note Override in subclasses that use TriangleStrip or other non-list topologies.
			 * Default implementation returns an empty vector (no conversion needed).
			 * @return std::vector< uint32_t >
			 */
			[[nodiscard]]
			virtual
			std::vector< uint32_t >
			generateTriangleListIndicesForRT () const noexcept
			{
				return {};
			}

			/**
			 * @brief Declares the built BLAS out of date with the geometry it describes.
			 * @note Call it as the LAST statement of the update that replaced the vertex data: the
			 * flag is what publishes that data to the frame path, so everything it must see has to
			 * be written before. @see isAccelerationStructureStale()
			 */
			void
			markAccelerationStructureStale () noexcept
			{
				m_accelerationStructureStale.store(true, std::memory_order_release);
			}

			/** @brief The BLAS for ray tracing. Null when RT is disabled or not yet built. */
			std::unique_ptr< Vulkan::AccelerationStructure > m_accelerationStructure;

			/** @brief Optional triangle-list IBO for RT when native topology is not TriangleList.
			 * Used by SceneMetaData to provide correct index buffer addresses for shader access. */
			std::unique_ptr< Vulkan::IndexBufferObject > m_rtIndexBufferObject;

			/** @brief First index of every geometry of the BLAS, in BLAS order. @see BLASGeometryFirstIndices() */
			std::vector< uint32_t > m_BLASGeometryFirstIndices;

			/** @brief The BLAS describes vertex data that has since been replaced. @see markAccelerationStructureStale() */
			std::atomic< bool > m_accelerationStructureStale{false};

		public:

			/**
			 * @brief Returns the RT-specific index buffer if available: the dedicated proxy's
			 * (dedicatedRTIndexBufferObject()), else the triangle-list conversion of a strip.
			 * @note Returns nullptr for TriangleList geometries without a proxy (use indexBufferObject() directly).
			 * @return const Vulkan::IndexBufferObject *
			 */
			[[nodiscard]]
			const Vulkan::IndexBufferObject *
			rtIndexBufferObject () const noexcept
			{
				if ( const auto * dedicated = this->dedicatedRTIndexBufferObject(); dedicated != nullptr )
				{
					return dedicated;
				}

				return m_rtIndexBufferObject.get();
			}

		private:

			/** @copydoc EmEn::Resources::ResourceTrait::onDependenciesLoaded() */
			[[nodiscard]]
			bool onDependenciesLoaded (const std::stop_token & stopToken) noexcept override;

			/** @brief The last rendered frame that drew the synthesized surface. @see markSurfaceDrawn() */
			mutable std::atomic< uint64_t > m_surfaceDrawnFrame{0};

			/** @brief The last rendered frame that updated the synthesized surface. @see markSurfaceUpdated() */
			std::atomic< uint64_t > m_surfaceUpdatedFrame{0};
	};
}
