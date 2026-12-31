/*
 * src/Graphics/Geometry/CDLODTerrainResource.hpp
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
#include <span>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "Interface.hpp"

/* Local inclusions for usages. */
#include "Graphics/Geometry/Types.hpp"
#include "Graphics/Types.hpp"
#include "Hash/FNV1a.hpp"
#include "HeightfieldSurface.hpp"
#include "MaskStroke.hpp"
#include "Graphics/ReliefThresholds.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "Math/Vector.hpp"
#include "Mutex.hpp"
#include "Resources/ResourceTrait.hpp"
#include "Resources/Types.hpp"
#include "StaticVector.hpp"
#include "ThreadSafety.hpp"
#include "VertexFactory/Grid.hpp"

/* Forward declarations. */
namespace EmEn::Graphics
{
	class Frustum;
	class ImageViewTexture;
}

namespace EmEn::Graphics::Geometry
{
	class HeightfieldMasks;
	struct LODView;
}

namespace EmEn
{
	namespace Resources
	{
		template< typename resource_t >
		class Container;
	}

	namespace Vulkan
	{
		class Buffer;
		class CommandBuffer;
		class CommandPool;
		class ComputePipeline;
		class DescriptorPool;
		class DescriptorSet;
		class DescriptorSetLayout;
		class Image;
		class ImageView;
		class PipelineLayout;
		class Sampler;
		class UniformBufferObject;
	}
}

namespace EmEn::Graphics::Geometry
{
	/**
	 * @brief The knobs of a CDLOD terrain. The defaults are the measured ones of the `terrain` demo.
	 */
	struct CDLODTerrainParameters
	{
		/** @brief Quads per side of the shared patch (G): a leaf node covers G cells. Even. */
		uint32_t patchQuads{64};
		/** @brief Texels per side of a clip level (T). A power of two, at least 256. */
		uint32_t clipTexels{2048};
		/** @brief A clip level re-centres by this many of its texels at a time (the strip width). */
		uint32_t clipUpdateTexels{32};
		/**
		 * @brief Cells of the terrain per texel of its masks, at their BASE level, the one a mask computed over the
		 * whole terrain is written at (Geometry::HeightfieldMasks): a power of two, at most half of clipUpdateTexels.
		 * 0: the terrain has no mask, and binds one neutral texel.
		 * @note The masks are a clipmap of their own, every level with clipTexels / maskCells texels a side: one level
		 * per level of the heights, which covers the same ground, and maskFineLevels finer ones around the camera. At
		 * 4 cells of 1 m, five levels of 512² texels of four 8-bit masks take 5 MiB of video memory, whatever the size
		 * of the terrain.
		 */
		uint32_t maskCells{0};
		/**
		 * @brief Levels of the masks FINER than maskCells, around the camera: each one halves the texel of the next,
		 * the finest being maskCells >> maskFineLevels cells of the terrain. From 0 to the count which reaches one cell
		 * (never finer than the heights), HeightfieldSurface::MaxMaskFineLevels at most.
		 * @note Each one is a layer more in the mask clipmap, 1 MiB at 512² texels, and a window half as wide as the
		 * next: at 4 cells of 1 m and 2 fine levels, masks of 1 m over 512 m then of 2 m over 1 km (owner, 2026-12-31:
		 * "Niveaux propres près caméra"). On the CPU a fine level holds only what was painted fine
		 * (Geometry::HeightfieldMasks).
		 * @note Unreal Engine 5 holds the weight maps of a landscape at the resolution of its heights and streams
		 * their mips by component; Unity holds one alpha map for the whole terrain (4096 a side at most).
		 */
		uint32_t maskFineLevels{0};
		/** @brief Distance (m) up to which the finest level of detail is drawn; every next level doubles it. */
		float detailDistance{384.0F};
		/** @brief Where, in a level's distance ring, the geomorph toward the next level starts (Strugar: 0.66). */
		float morphStartRatio{0.66F};
		/** @brief Side (m) of the ray-tracing proxy, centred on the camera. */
		float rayTracingProxySize{4096.0F};
		/** @brief The proxy is rebuilt when less than this (m) is left to its edge. */
		float rayTracingProxyMargin{1500.0F};
		/**
		 * @brief Half-side (m) of the window, centred on the camera, where the ray-tracing proxy keeps the terrain's OWN
		 * cells — the drawn surface — whatever step the triangle budget imposes on the rest; each next level of the
		 * proxy doubles its cells and its half-side, up to that step. 0: no such window (one step everywhere).
		 * @note With the slack below taken off, it must cover the camera distance up to which a SHORT traced ray acts
		 * (Effects::Lighting::RTContactShadows::FadeRangeFactor, RTAO::FadeRangeFactor times their reach): closer
		 * than that, a ray born on a drawn surface lying under a coarser proxy starts inside it. A warning says so at
		 * load.
		 */
		float rayTracingProxyDetailRadius{128.0F};
		/**
		 * @brief The proxy is rebuilt when the window above would stand farther than this (m) from where it is: how far
		 * the camera travels between two rebuilds.
		 */
		float rayTracingProxyDetailSlack{64.0F};
	};

	/**
	 * @brief How the ray-tracing proxy of a CDLOD terrain is laid out under its triangle budget
	 * (CDLODTerrainResource::planRayTracingProxy()).
	 * @note Without a detail window the proxy is one regular grid of cells of `step` terrain cells. With one,
	 * `detailLevels` windows are nested around the camera, the first `detailCells` terrain cells wide at the terrain's
	 * own cells, each next one twice as wide at cells twice as large, up to `step` = 2^detailLevels for the rest of the
	 * proxy window (Base::VertexFactory::buildNestedLattice()).
	 */
	struct CDLODRayTracingProxyPlan
	{
		uint32_t cells{0}; ///< Side of the proxy window, in terrain cells: a multiple of the step.
		uint32_t step{1}; ///< Terrain cells per proxy cell, away from the camera: a power of two.
		uint32_t detailCells{0}; ///< Side of the window of the terrain's own cells: a multiple of 4, 0 without one.
		uint32_t detailLevels{0}; ///< Windows nested around the camera: log2(step), 0 without a detail window.
		uint32_t triangleBudget{0}; ///< The budget the plan was made under.
	};

	/**
	 * @brief The square a mesh-shading DETAIL surface draws instead of the CDLOD, around one camera.
	 * @note The N × N block of level-0 node QUARTERS nearest to the camera (N even): its centre is the quarter corner
	 * nearest to the camera, never farther than half a quarter per axis, so a disc of (N − 1) / 2 quarters around the
	 * camera always lies inside. N is the smallest that holds the relief drawn as geometry for this view. A pure function
	 * of the view (CDLODTerrainResource::detailWindowFor()): the CDLOD's hole and the detail surface compute it from the
	 * same view, and share no state.
	 */
	struct CDLODDetailWindow
	{
		/** @brief World X of the window's first corner. */
		float originX{0.0F};
		/** @brief World Z of the window's first corner. */
		float originZ{0.0F};
		/** @brief Side of the window, in metres. */
		float size{0.0F};
		/** @brief Index of the window's first level-0 quarter along X (quarter lattice from the grid's corner). */
		uint32_t firstQuarterX{0};
		/** @brief Index of the window's first level-0 quarter along Z. */
		uint32_t firstQuarterZ{0};
		/** @brief Side of the window, in level-0 quarters. */
		uint32_t quarters{2};
		/** @brief How far the relief is geometry for this view: it ends inside the window. */
		ReliefBand relief;
	};

	/**
	 * @brief A heightfield terrain drawn by Continuous Distance-Dependent LOD over a height CLIPMAP.
	 * @details One shared patch of (G+1)² flat vertices (positions only) is drawn once per selected
	 * quadtree node, placed by push constants and displaced in the vertex stage by a clipmap of
	 * tent-filtered heights (HeightfieldSurface): no vertex of the terrain is ever stored, no LOD is
	 * stitched, no window slides. The fragment stage lights each pixel with the normal of the clip level
	 * matching its footprint, baked on the GPU from that level's heights.
	 *
	 * Threads:
	 * - load() (loading thread) builds the CPU side: the height pyramid (16-bit, levels 1..L-1; level 0
	 *   is the source grid itself), the per-node height ranges, the patch.
	 * - updateSurfaceVideoMemory() (render thread, once per frame, before any pass) re-centres the clip
	 *   levels on the camera — strips copied and their normals baked in a command buffer submitted to the
	 *   graphics queue ahead of the frame — and writes the frame's uniform section.
	 * - prepareAdaptiveRendering() (render thread, once per pass) selects the nodes.
	 * - updateRayTracingProxy() (logic thread) re-centres the ray-tracing proxy on a worker; the render
	 *   thread publishes it in updateVideoMemory().
	 *
	 * References: F. Strugar, "Continuous Distance-Dependent Level of Detail for Rendering Heightmaps",
	 * JGT 2009 (https://github.com/fstrugar/CDLOD); F. Losasso, H. Hoppe, "Geometry Clipmaps", SIGGRAPH 2004.
	 * @warning ⚠️ The object space of this geometry IS the world: a terrain answers ground levels in world
	 * coordinates, and the nodes and the camera are pushed in world coordinates.
	 */
	class EMEN_API CDLODTerrainResource final : public Interface
	{
		friend class Resources::Container< CDLODTerrainResource >;

		using ResourceTrait::load;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"CDLODTerrainResource"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::One};

			/**
			 * @brief Constructs a CDLOD terrain geometry.
			 * @param serviceProvider A reference to the service provider.
			 * @param name A reference to a string for the resource name.
			 */
			CDLODTerrainResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name) noexcept;

			CDLODTerrainResource (const CDLODTerrainResource & copy) noexcept = delete;

			CDLODTerrainResource (CDLODTerrainResource && copy) noexcept = delete;

			CDLODTerrainResource & operator= (const CDLODTerrainResource & copy) noexcept = delete;

			CDLODTerrainResource & operator= (CDLODTerrainResource && copy) noexcept = delete;

			/**
			 * @brief Destructs the CDLOD terrain geometry.
			 */
			~CDLODTerrainResource () override;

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

			/** @copydoc EmEn::Resources::ResourceTrait::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/** @copydoc EmEn::Resources::ResourceTrait::is() const */
			[[nodiscard]]
			bool
			is (size_t classUID) const noexcept override
			{
				return classUID == getClassUID();
			}

			/** @copydoc EmEn::Graphics::Geometry::Interface::isCreated() const */
			[[nodiscard]]
			bool isCreated () const noexcept override;

			/** @copydoc EmEn::Graphics::Geometry::Interface::topology() const */
			[[nodiscard]]
			Topology
			topology () const noexcept override
			{
				return Topology::TriangleList;
			}

			/** @copydoc EmEn::Graphics::Geometry::Interface::subGeometryCount() const */
			[[nodiscard]]
			uint32_t
			subGeometryCount () const noexcept override
			{
				return 1;
			}

			/** @copydoc EmEn::Graphics::Geometry::Interface::subGeometryRange() const */
			[[nodiscard]]
			std::array< uint32_t, 2 >
			subGeometryRange (uint32_t /*subGeometryIndex*/) const noexcept override
			{
				return {0, m_patchIndexCount};
			}

			/** @copydoc EmEn::Graphics::Geometry::Interface::boundingBox() const */
			[[nodiscard]]
			const Base::Math::Space3D::AACuboid< float > &
			boundingBox () const noexcept override
			{
				return m_boundingBox;
			}

			/** @copydoc EmEn::Graphics::Geometry::Interface::boundingSphere() const */
			[[nodiscard]]
			const Base::Math::Space3D::Sphere< float > &
			boundingSphere () const noexcept override
			{
				return m_boundingSphere;
			}

			/** @copydoc EmEn::Graphics::Geometry::Interface::vertexBufferObject() const */
			[[nodiscard]]
			const Vulkan::VertexBufferObject *
			vertexBufferObject () const noexcept override
			{
				return m_vertexBufferObject.get();
			}

			/** @copydoc EmEn::Graphics::Geometry::Interface::indexBufferObject() const */
			[[nodiscard]]
			const Vulkan::IndexBufferObject *
			indexBufferObject () const noexcept override
			{
				return m_indexBufferObject.get();
			}

			/** @copydoc EmEn::Graphics::Geometry::Interface::useIndexBuffer() const */
			[[nodiscard]]
			bool
			useIndexBuffer () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::Geometry::Interface::createOnHardware() */
			bool createOnHardware (Vulkan::TransferManager & transferManager) noexcept override;

			/** @copydoc EmEn::Graphics::Geometry::Interface::updateVideoMemory() */
			bool updateVideoMemory () noexcept override;

			/** @copydoc EmEn::Graphics::Geometry::Interface::destroyFromHardware() */
			void destroyFromHardware (bool clearLocalData) noexcept override;

			/** @copydoc EmEn::Graphics::Geometry::Interface::surfaceDescriptorSet() const */
			[[nodiscard]]
			const Vulkan::DescriptorSet * surfaceDescriptorSet () const noexcept override;

			/** @copydoc EmEn::Graphics::Geometry::Interface::updateSurfaceVideoMemory() */
			bool updateSurfaceVideoMemory (const Base::Math::Vector< 3, float > & lodViewPosition, uint32_t frameIndex) noexcept override;

			/** @copydoc EmEn::Graphics::Geometry::Interface::dedicatedRTVertexBufferObject() const */
			[[nodiscard]]
			const Vulkan::VertexBufferObject *
			dedicatedRTVertexBufferObject () const noexcept override
			{
				return m_rtVertexBufferObject.get();
			}

			/** @copydoc EmEn::Graphics::Geometry::Interface::dedicatedRTIndexBufferObject() const */
			[[nodiscard]]
			const Vulkan::IndexBufferObject *
			dedicatedRTIndexBufferObject () const noexcept override
			{
				return m_rtIndexBufferObjectProxy.get();
			}

			/** @copydoc EmEn::Graphics::Geometry::Interface::dedicatedRTVertexFlags() const */
			[[nodiscard]]
			uint32_t
			dedicatedRTVertexFlags () const noexcept override
			{
				return RayTracingProxyFlags;
			}

			/**
			 * @copydoc EmEn::Graphics::Geometry::Interface::exportRTSurfaceMasks()
			 * @note The mask clipmap and the levels of this frame, as the uniforms of the surface hold them
			 * (HeightfieldSurface::Uniforms: 'masks', 'maskLevels'). Nothing until the clipmap is uploaded, and nothing for
			 * a terrain without masks.
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::TextureInterface > exportRTSurfaceMasks (std::vector< float > & words) const noexcept override;

			/**
			 * @brief Returns the side of one terrain cell, in metres (the finest lattice step).
			 * @return float
			 */
			[[nodiscard]]
			float
			cellSize () const noexcept
			{
				return m_cellSize;
			}

			/**
			 * @brief Returns the texture U per metre of the terrain (the V scale is its twin on a square grid).
			 * @return float
			 */
			[[nodiscard]]
			float
			textureUPerMetre () const noexcept
			{
				return m_textureCoordinates[0];
			}

			/**
			 * @brief Cuts the DETAIL WINDOW out of the terrain: the level-0 quarters around the camera of each pass are
			 * left to a mesh-shading detail surface (TerrainResource's companion). Call it after load().
			 * @note Refused when the window cannot be drawn at level 0 without a geomorph at its border: the level-0
			 * morph must start beyond the window's farthest corner, or the CDLOD neighbours would slide away from the
			 * window's unmorphed edge (engine item mesh-shading-surface-on-heightfield). Also refused on a grid of
			 * fewer than two quarters per side.
			 * @param state The state.
			 * @return bool False when the window was asked for and refused (it stays disabled).
			 */
			bool enableDetailWindow (bool state) noexcept;

			/**
			 * @brief Returns the radius of the disc around the camera a detail window always contains: the window's centre is
			 * never farther than half a quarter from the camera, per axis.
			 * @param quarters The side of the window, in level-0 quarters (even).
			 * @return float In metres.
			 */
			[[nodiscard]]
			float
			detailWindowSafeRadius (uint32_t quarters) const noexcept
			{
				const auto quarterCells = m_parameters.patchQuads / 2U;

				return static_cast< float >(quarterCells) * m_cellSize * static_cast< float >(quarters - 1U) * 0.5F;
			}

			/**
			 * @brief Returns the side of the largest detail window this terrain can cut out, in level-0 quarters.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			detailWindowMaxQuarters () const noexcept
			{
				return m_detailWindowMaxQuarters;
			}

			/**
			 * @brief Sets the depth of the relief the detail window draws: with a view, it says how far it is geometry.
			 * @note Loading thread, before the terrain is rendered. The ray-tracing proxy goes down by as much, at its next
			 * update: it does not know the relief, and a drawn hollow under it would be in its shadow (owner decision 2026-12-25).
			 * @param depth The depth, in metres.
			 */
			void
			setReliefDepth (float depth) noexcept
			{
				m_reliefDepth = depth;
			}

			/**
			 * @brief Returns whether the detail window is cut out of the terrain.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDetailWindowEnabled () const noexcept
			{
				return m_detailWindowEnabled;
			}

			/**
			 * @brief Returns the detail window for a view, or nothing when the window is disabled.
			 * @param view The view (the terrain's object space is the world).
			 * @return std::optional< CDLODDetailWindow >
			 */
			[[nodiscard]]
			std::optional< CDLODDetailWindow > detailWindowFor (const LODView & view) const noexcept;

			/**
			 * @brief Returns the horizontal distance from a view to the nearest edge of its detail window, in metres: how
			 * far the nearest quad of the CDLOD itself is, at least.
			 * @note 0 without a window, and for a camera on or outside its window (against the grid's border the window
			 * stops following the camera).
			 * @param view The view (the terrain's object space is the world).
			 * @return float Never negative.
			 */
			[[nodiscard]]
			float detailWindowEdgeDistance (const LODView & view) const noexcept;

			/** @copydoc EmEn::Graphics::Geometry::Interface::isAdaptiveLOD() const */
			[[nodiscard]]
			bool
			isAdaptiveLOD () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::Geometry::Interface::prepareAdaptiveRendering() const */
			void prepareAdaptiveRendering (const LODView & lodView, const Frustum * cullingFrustum, const Base::Math::CartesianFrame< float > * worldCoordinates) const noexcept override;

			/** @copydoc EmEn::Graphics::Geometry::Interface::getAdaptiveDrawCallCount() const */
			[[nodiscard]]
			uint32_t
			getAdaptiveDrawCallCount () const noexcept override
			{
				return static_cast< uint32_t >(m_selection.size());
			}

			/** @copydoc EmEn::Graphics::Geometry::Interface::getAdaptiveDrawCallRange() const */
			[[nodiscard]]
			std::array< uint32_t, 2 >
			getAdaptiveDrawCallRange (uint32_t drawCallIndex) const noexcept override
			{
				return m_selection[drawCallIndex].range;
			}

			/** @copydoc EmEn::Graphics::Geometry::Interface::getAdaptiveDrawCallConstants() const */
			[[nodiscard]]
			std::array< float, 4 >
			getAdaptiveDrawCallConstants (uint32_t drawCallIndex) const noexcept override
			{
				return m_selection[drawCallIndex].node;
			}

			/** @copydoc EmEn::Resources::ResourceTrait::classLabel() const */
			[[nodiscard]]
			const char *
			classLabel () const noexcept override
			{
				return ClassId;
			}

			/** @copydoc EmEn::Resources::ResourceTrait::load() */
			bool load () noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const Json::Value &) */
			bool load (const Json::Value & data) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::memoryOccupied() const noexcept */
			[[nodiscard]]
			size_t memoryOccupied () const noexcept override;

			/**
			 * @brief Builds the terrain from a height grid.
			 * @note Loading thread. The grid is SHARED, never copied: it is also what the terrain answers the
			 * physics with, and it must not change after this call. Its cell count must be a power of two, a
			 * multiple of the patch, and its world offset zero (the terrain is centred on the origin).
			 * @param source The height grid (level 0 of the pyramid).
			 * @param parameters The terrain knobs.
			 * @return bool
			 */
			bool load (const std::shared_ptr< const Base::VertexFactory::Grid< float > > & source, const CDLODTerrainParameters & parameters) noexcept;

			/**
			 * @brief Gives the terrain its masks, or other ones: what the material drawn on it reads as 'masks', and what
			 * masksAt() answers.
			 * @note Any thread, once load() has returned. The masks are shared and never written again; the render thread
			 * uploads them whole at its next frame (updateSurfaceVideoMemory()), then by strips as the levels move. It
			 * waits for a stroke being painted (paintMasks()), and replaces what was painted.
			 * @param masks The masks, their pyramid built (HeightfieldMasks::buildPyramid()), of cellCount / maskCells
			 * cells a side at their base level and with maskFineLevels() fine levels. A null pointer takes the masks
			 * away: every mask reads 0.
			 * @return std::optional< uint64_t > The revision of the masks once replaced: the terrain counts every change
			 * of its masks, this one as each paintMasks() which changes something, so that of two changes the higher
			 * revision came last. Nothing, traced, the masks of before kept, when the terrain was loaded without masks
			 * (CDLODTerrainParameters::maskCells), or when these do not have its size or its levels.
			 */
			[[nodiscard]]
			std::optional< uint64_t > setMasks (std::shared_ptr< const HeightfieldMasks > masks) noexcept;

			/**
			 * @brief Returns whether the terrain was loaded with masks (CDLODTerrainParameters::maskCells above 0):
			 * what setMasks() and paintMasks() ask for.
			 * @note Any thread, once load() has returned.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			takesMasks () const noexcept
			{
				return m_cellCount != 0 && m_parameters.maskCells != 0;
			}

			/**
			 * @brief Returns the cells a side of the masks the terrain takes, at their base level: what setMasks()
			 * asks for (HeightfieldMasks::cellCount()).
			 * @note Any thread, once load() has returned.
			 * @return uint32_t 0 when the terrain takes none (takesMasks()).
			 */
			[[nodiscard]]
			uint32_t
			maskCellCount () const noexcept
			{
				return this->takesMasks() ? m_cellCount / m_parameters.maskCells : 0;
			}

			/**
			 * @brief Returns the levels finer than the base one the masks of the terrain have: what setMasks() asks
			 * for (HeightfieldMasks::fineLevels()).
			 * @note Any thread, once load() has returned.
			 * @return uint32_t 0 when the terrain takes no masks (takesMasks()).
			 */
			[[nodiscard]]
			uint32_t
			maskFineLevels () const noexcept
			{
				return this->takesMasks() ? m_parameters.maskFineLevels : 0;
			}

			/**
			 * @brief Paints a dab or a stroke of a round brush in a mask of the terrain, in place.
			 * @note Any thread, once load() has returned; two strokes follow each other. The masks of before are not
			 * written: the terrain takes others, which share every tile the stroke did not touch
			 * (HeightfieldMasks::editableCopy()), so whoever holds the masks of before (masks()) keeps reading them as
			 * they were. The render thread uploads at its next frame the texels the stroke changed, in the levels of the
			 * clipmap which hold them, and nothing else. A terrain given no masks yet is painted from zeros. The stroke
			 * is painted at the finest level of the masks (CDLODTerrainParameters::maskFineLevels), where it creates
			 * the tiles it touches, then carried to the coarser ones (HeightfieldMasks::paint()).
			 * @note Unreal Engine 5 and Unity paint the weights of a landscape live in their editor; neither has a call
			 * which paints at run time from a brush (Unity: TerrainData.SetAlphamaps() over a region computed by the
			 * caller).
			 * @param stroke The stroke, in metres and in the terrain's own space (0 at its centre).
			 * @return std::optional< MaskPaint > What changed, in metres, and the revision of the masks with the stroke
			 * (setMasks()); nothing, traced, when the terrain was loaded without masks. A stroke which changes no point
			 * (outside of the terrain, an opacity of 0, a number which is not finite) answers a count of 0 and no
			 * revision: the masks are the ones of before.
			 */
			[[nodiscard]]
			std::optional< MaskPaint > paintMasks (const MaskStroke & stroke) noexcept;

			/**
			 * @brief Paints several strokes one after the other, as one change: the masks are replaced once, and the
			 * render thread is given one rectangle around everything they changed.
			 * @note As paintMasks() of one stroke; for whoever paints many small dabs at once (a disc under each tree
			 * of a wood).
			 * @param strokes The strokes, in metres and in the terrain's own space, painted in their order.
			 * @param painted Receives what each stroke changed, in the same order; the strokes which changed something
			 * carry the same revision, the one of this change. @pre As many as the strokes, or more.
			 * @return bool False, traced, when the terrain was loaded without masks, or when 'painted' is too short:
			 * nothing is painted then.
			 */
			[[nodiscard]]
			bool paintMasks (std::span< const MaskStroke > strokes, std::span< MaskPaint > painted) noexcept;

			/**
			 * @brief Returns the bytes sent to the mask clipmap since the terrain was loaded: the whole uploads, the
			 * strips which enter with the camera and what the strokes changed.
			 * @note Any thread.
			 * @return uint64_t
			 */
			[[nodiscard]]
			uint64_t
			maskUploadedBytes () const noexcept
			{
				return m_maskUploadedBytes.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Returns the masks of the terrain.
			 * @note Any thread.
			 * @return std::shared_ptr< const HeightfieldMasks > Null without masks.
			 */
			[[nodiscard]]
			std::shared_ptr< const HeightfieldMasks > masks () const noexcept;

			/**
			 * @brief Returns the four masks at a place of the terrain, from 0 to 1, as the fragment program reads them close
			 * to the camera.
			 * @note Any thread.
			 * @param positionX The X of the place in the terrain's own space, in metres (0 at its centre).
			 * @param positionZ The Z of the place.
			 * @return Base::Math::Vector< 4, float > Zeros without masks; the border's values outside of the terrain.
			 */
			[[nodiscard]]
			Base::Math::Vector< 4, float > masksAt (float positionX, float positionZ) const noexcept;

			/**
			 * @brief Rebuilds the ray-tracing proxy around the camera when it gets too close to its edge, or when the
			 * window of the terrain's own cells (CDLODTerrainParameters::rayTracingProxyDetailRadius) has to follow it.
			 * @note Logic thread, once per cycle. The proxy is generated on the thread pool and published by
			 * the render thread (updateVideoMemory()), which then declares the BLAS stale.
			 * @note A position that is not finite moves nothing.
			 * @param worldPosition The camera position in world coordinates.
			 */
			void updateRayTracingProxy (const Base::Math::Vector< 3, float > & worldPosition) noexcept;

			/**
			 * @brief Returns the number of levels of detail (quadtree depth).
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			levelOfDetailCount () const noexcept
			{
				return m_levelOfDetailCount;
			}

			/**
			 * @brief Returns the number of clip levels.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			clipLevelCount () const noexcept
			{
				return m_clipLevelCount;
			}

		private:

			/** @brief The layout of the ray-tracing proxy vertex: position, tangent frame, UV (14 floats). */
			static constexpr uint32_t RayTracingProxyFlags{EnableTangentSpace | EnablePrimaryTextureCoordinates};

			/** @brief One draw of a pass: an index range of the patch (whole or one quarter) and its node. */
			struct Selection
			{
				std::array< uint32_t, 2 > range{};
				std::array< float, 4 > node{};
			};

			/** @brief A rectangle of world lattice indices of one clip level, [x0, x1) × [z0, z1). */
			struct LatticeRect
			{
				int64_t x0{0};
				int64_t z0{0};
				int64_t x1{0};
				int64_t z1{0};
			};

			/** @brief The strokes kept between two frames; one more merges them all into the rectangle around them. */
			static constexpr size_t MaxPaintedRects{16};

			/** @brief The low corner (X, Z) of a square window of lattice indices, before and after a move. */
			struct WindowMove
			{
				std::array< int64_t, 2 > from{};
				std::array< int64_t, 2 > to{};
			};

			/**
			 * @brief Where a ray-tracing proxy is asked: the centre of its window and the camera its window of the
			 * terrain's own cells is laid around, both world XZ.
			 */
			struct RayTracingProxyPlace
			{
				Base::Math::Vector< 2, float > center; ///< The proxy window's centre, snapped (Grid::subGridCenter()).
				Base::Math::Vector< 2, float > camera; ///< The camera, finite.
				float reliefDepth{0.0F}; ///< How far under the terrain the traced surface lies, in metres (setReliefDepth()).
			};

			/** @brief The ray-tracing proxy generated by a worker, waiting for the render thread. */
			struct PendingRayTracingProxy
			{
				std::unique_ptr< Vulkan::VertexBufferObject > vertexBufferObject;
				std::unique_ptr< Vulkan::IndexBufferObject > indexBufferObject;
			};

			/**
			 * @brief Returns the 16-bit height of a world lattice point of a clip level, edge-clamped.
			 * @param level The clip level.
			 * @param latticeX The world lattice index on X (0 at the world origin).
			 * @param latticeZ The world lattice index on Z.
			 * @return uint16_t
			 */
			[[nodiscard]]
			uint16_t levelHeight (uint32_t level, int64_t latticeX, int64_t latticeZ) const noexcept;

			/**
			 * @brief Returns the world lattice index a clip level should be centred on for a camera.
			 * @param level The clip level.
			 * @param position The camera, world XZ.
			 * @return std::array< int64_t, 2 >
			 */
			[[nodiscard]]
			std::array< int64_t, 2 > levelCenterFor (uint32_t level, const Base::Math::Vector< 3, float > & position) const noexcept;

			/**
			 * @brief Builds the per-node height ranges of every level of detail from the source grid.
			 */
			void buildNodeHeightRanges () noexcept;

			/**
			 * @brief Builds the level-of-detail distance and morph tables.
			 * @note A detail distance beyond the clip levels' coverage is clamped to it (a warning).
			 * @return bool False if the parameters cannot keep a node within its clip level at any distance.
			 */
			[[nodiscard]]
			bool buildLevelOfDetailTables () noexcept;

			/**
			 * @brief Creates the clipmap images, the sampler, the uniform buffer, the descriptor sets and the
			 * normal bake pipeline.
			 * @return bool
			 */
			[[nodiscard]]
			bool createSurfaceResources () noexcept;

			/**
			 * @brief Stages lattice rectangles of a clip level: their heights appended to the staging data,
			 * one copy region per toroidal texel rectangle, and the texel rectangles whose normals must be
			 * re-baked (grown by one texel, the bake reads the neighbours).
			 * @param level The clip level.
			 * @param rects The world lattice rectangles to rewrite.
			 * @param stagingData Receives the heights (the byte offset of each copy region points into it).
			 * @param copies Receives the copy regions.
			 * @param bakes Receives the bake regions {texel x, texel z, width, height, layer}.
			 */
			void stageLevelRects (uint32_t level, const std::vector< LatticeRect > & rects, std::vector< uint16_t > & stagingData, std::vector< VkBufferImageCopy > & copies, std::vector< std::array< int32_t, 5 > > & bakes) const noexcept;

			/**
			 * @brief Returns the rectangles which entered a square window of lattice indices when its low corner moved.
			 * @param move The low corner before and after.
			 * @param size The side of the window.
			 * @param whole The whole window is asked, whatever the move.
			 * @return std::vector< LatticeRect > The whole window too when it moved by its side or more; nothing when it
			 * did not move.
			 */
			[[nodiscard]]
			static std::vector< LatticeRect > enteredRects (const WindowMove & move, int64_t size, bool whole) noexcept;

			/**
			 * @brief Returns the texels along a side of a level of the mask clipmap; 1 for a terrain without masks.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t maskTexelCount () const noexcept;

			/**
			 * @brief Returns what a program reads of one clip level: the centre on X and on Z, the half extent the level
			 * is valid over, the size of a texel, in metres and in the space of the terrain.
			 * @note Render thread: the centres move with the camera (updateSurfaceVideoMemory()).
			 * @param level The level. @pre Below the count of levels.
			 * @return std::array< float, 4 >
			 */
			[[nodiscard]]
			std::array< float, 4 > clipLevelWord (uint32_t level) const noexcept;

			/**
			 * @brief Returns the levels of the mask clipmap: the fine ones, then one per clip level; 1 for a terrain
			 * without masks (its neutral texel).
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t maskLevelCount () const noexcept;

			/**
			 * @brief Returns the cells of the terrain per texel of the finest mask level. @pre The terrain has masks.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			finestMaskCells () const noexcept
			{
				return m_parameters.maskCells >> m_parameters.maskFineLevels;
			}

			/**
			 * @brief Returns the lattice index a level of the mask clipmap should be centred on for a camera, in the
			 * lattice of that level (0 at the centre of the terrain): the camera, by whole strips, held inside the
			 * terrain; a level which holds the whole terrain never moves.
			 * @note The strip of a mask level is clipUpdateTexels / maskCells of its texels: a level which follows a
			 * level of the heights moves when that one does.
			 * @param level The level of the mask clipmap. @pre Below maskLevelCount(), on a terrain with masks.
			 * @param position The camera, world XZ.
			 * @return std::array< int64_t, 2 >
			 */
			[[nodiscard]]
			std::array< int64_t, 2 > maskLevelCenterFor (uint32_t level, const Base::Math::Vector< 3, float > & position) const noexcept;

			/**
			 * @brief Returns what a program reads of one level of the mask clipmap: the centre on X and on Z, the half
			 * extent the level is valid over, the size of a texel, in metres and in the space of the terrain.
			 * @note Render thread: the centres move with the camera (updateMaskClipmap()).
			 * @param level The level of the mask clipmap. @pre Below maskLevelCount(), on a terrain with masks.
			 * @return std::array< float, 4 >
			 */
			[[nodiscard]]
			std::array< float, 4 > maskLevelWord (uint32_t level) const noexcept;

			/**
			 * @brief Stages lattice rectangles of a level of the mask clipmap: their texels appended to the staging data,
			 * one copy region per toroidal texel rectangle.
			 * @param level The level of the mask clipmap.
			 * @param rects The rectangles to rewrite, in the lattice of the mask level.
			 * @param masks The masks read; null stages zeros.
			 * @param stagingData Receives the texels, four bytes each.
			 * @param copies Receives the copy regions.
			 */
			void stageMaskRects (uint32_t level, const std::vector< LatticeRect > & rects, const HeightfieldMasks * masks, std::vector< uint8_t > & stagingData, std::vector< VkBufferImageCopy > & copies) const noexcept;

			/**
			 * @brief Returns what the strokes changed in the window of a level of the mask clipmap, where the window did
			 * not move: what entered is read whole anyway (enteredRects()).
			 * @param masks The masks painted.
			 * @param painted The rectangles the strokes changed, in points of the finest level of the masks.
			 * @param level The level of the mask clipmap.
			 * @param move The low corner of the window of the level, before and after this frame.
			 * @param size The texels of the window along a side.
			 * @return std::vector< LatticeRect > In the lattice of the mask level.
			 */
			[[nodiscard]]
			static std::vector< LatticeRect > repaintedRects (const HeightfieldMasks & masks, const Base::StaticVector< MaskPointRect, MaxPaintedRects > & painted, uint32_t level, const WindowMove & move, int64_t size) noexcept;

			/**
			 * @brief Brings the mask clipmap up to date for a camera: everything at the first frame and when the terrain
			 * was given other masks, otherwise what entered each level's window and what the strokes changed in it.
			 * @note Render thread, called by updateSurfaceVideoMemory() before it writes the uniforms: it moves the
			 * centres of the mask levels. Its own command buffer, submitted ahead of every pass of the frame.
			 * @param lodViewPosition The camera.
			 * @param frameIndex The frame-in-flight index.
			 * @param full The surface was never uploaded.
			 * @return bool
			 */
			[[nodiscard]]
			bool updateMaskClipmap (const Base::Math::Vector< 3, float > & lodViewPosition, uint32_t frameIndex, bool full) noexcept;

			/**
			 * @brief Writes the frame's uniform section.
			 * @param frameIndex The frame-in-flight index.
			 */
			void writeUniforms (uint32_t frameIndex) const noexcept;

			/**
			 * @brief Selects the nodes of one quadtree node's subtree (Strugar, § 2.3).
			 * @return bool True when this node's area is handled (drawn or culled), false when it is beyond
			 * the range of its level and the parent must draw it.
			 */
			bool selectNode (uint32_t levelOfDetail, uint32_t nodeX, uint32_t nodeZ, const Base::Math::Vector< 3, float > & eye, const Frustum * frustum) const noexcept;

			/**
			 * @brief Returns the world box of a quadtree node.
			 * @return Base::Math::Space3D::AACuboid< float >
			 */
			[[nodiscard]]
			Base::Math::Space3D::AACuboid< float > nodeBox (uint32_t levelOfDetail, uint32_t nodeX, uint32_t nodeZ) const noexcept;

			/**
			 * @brief Lays the ray-tracing proxy out: the finest step whose regular grid fits the triangle budget — the rule
			 * the proxy always had — then, when that step is above 1, the windows of finer cells nested around the camera,
			 * down to the terrain's own.
			 * @note Loading thread, once: the plan is read-only afterwards (the budget is read here, no longer at each
			 * rebuild). The step of the rest of the proxy never depends on the detail window: a window that does not fit
			 * the budget, or the proxy window, is left out or shrunk with a warning.
			 */
			void planRayTracingProxy () noexcept;

			/**
			 * @brief Returns where the window of the terrain's own cells stands for a place: its centre, world XZ.
			 * @note Snapped to the level around it and kept inside the proxy window: a camera near the border, or outside,
			 * keeps giving the same centre.
			 * @param place The proxy window's centre and the camera.
			 * @return Base::Math::Vector< 2, float > The centre; the proxy's own when the plan has no detail window.
			 */
			[[nodiscard]]
			Base::Math::Vector< 2, float > rayTracingProxyDetailCenter (const RayTracingProxyPlace & place) const noexcept;

			/**
			 * @brief Generates the ray-tracing proxy of a place (worker thread).
			 * @param place The proxy window's centre and the camera the window of the terrain's own cells is laid around.
			 * @param proxy Receives the buffers, created and uploaded.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateRayTracingProxy (const RayTracingProxyPlace & place, PendingRayTracingProxy & proxy) const noexcept;

			/* CPU side (loading thread, read-only afterwards). */
			std::shared_ptr< const Base::VertexFactory::Grid< float > > m_source;
			CDLODTerrainParameters m_parameters;
			CDLODRayTracingProxyPlan m_rtProxyPlan;
			std::vector< std::vector< uint16_t > > m_pyramid; ///< Clip levels 1..L-1, row-major, (N / 2^l + 1)² each.
			std::vector< std::vector< std::array< float, 2 > > > m_nodeHeightRanges; ///< Per level of detail: {min, max} of each node.
			std::array< std::array< float, 2 >, HeightfieldSurface::MaxLevelsOfDetail > m_morphTable{}; ///< Per level of detail: {morph start, 1 / morph length}.
			std::array< float, HeightfieldSurface::MaxLevelsOfDetail > m_lodRanges{}; ///< Per level of detail: the distance it is drawn to.
			std::array< float, 4 > m_textureCoordinates{}; ///< U per metre, V per metre, U and V at the world origin.
			Base::Math::Space3D::AACuboid< float > m_boundingBox;
			Base::Math::Space3D::Sphere< float > m_boundingSphere;
			float m_cellSize{1.0F};
			float m_heightMinimum{0.0F};
			float m_heightRange{1.0F};
			uint32_t m_cellCount{0}; ///< N, cells per side of the source.
			uint32_t m_levelOfDetailCount{0}; ///< K.
			uint32_t m_clipLevelCount{0}; ///< L.
			uint32_t m_patchIndexCount{0};

			/* Patch. */
			std::unique_ptr< Vulkan::VertexBufferObject > m_vertexBufferObject;
			std::unique_ptr< Vulkan::IndexBufferObject > m_indexBufferObject;

			/* Surface (render thread after creation). */
			std::shared_ptr< Vulkan::Image > m_heightImage;
			std::shared_ptr< Vulkan::ImageView > m_heightView;
			std::shared_ptr< Vulkan::Image > m_normalImage;
			std::shared_ptr< Vulkan::ImageView > m_normalView;
			std::shared_ptr< Vulkan::Image > m_maskImage;
			std::shared_ptr< Vulkan::ImageView > m_maskView;
			std::shared_ptr< Vulkan::Sampler > m_sampler;
			/* The mask clipmap as a texture a table of textures takes (the rays read it at a hit); it shares the three
			 * objects above and owns nothing. */
			std::shared_ptr< ImageViewTexture > m_maskTexture;
			std::unique_ptr< Vulkan::UniformBufferObject > m_uniformBuffer;
			std::shared_ptr< Vulkan::DescriptorPool > m_descriptorPool;
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_descriptorSets; ///< One per frame in flight (its uniform section).
			std::shared_ptr< Vulkan::DescriptorSetLayout > m_bakeSetLayout;
			std::shared_ptr< Vulkan::PipelineLayout > m_bakePipelineLayout;
			std::shared_ptr< Vulkan::ComputePipeline > m_bakePipeline;
			std::unique_ptr< Vulkan::DescriptorSet > m_bakeDescriptorSet;
			std::shared_ptr< Vulkan::CommandPool > m_commandPool;
			std::vector< std::shared_ptr< Vulkan::CommandBuffer > > m_commandBuffers; ///< One per frame in flight.
			std::vector< std::unique_ptr< Vulkan::Buffer > > m_stagingBuffers; ///< One per frame in flight.
			std::vector< std::shared_ptr< Vulkan::CommandBuffer > > m_maskCommandBuffers; ///< One per frame in flight.
			std::vector< std::unique_ptr< Vulkan::Buffer > > m_maskStagingBuffers; ///< One per frame in flight.
			std::array< std::array< int64_t, 2 >, HeightfieldSurface::MaxClipLevels > m_levelCenters{}; ///< World lattice index of each level's centre.
			std::array< std::array< int64_t, 2 >, HeightfieldSurface::MaxMaskLevels > m_maskCenters{}; ///< Lattice index of the centre of each level of the mask clipmap, in its own lattice.
			VkDeviceSize m_uniformSectionSize{0};
			uint32_t m_currentFrameIndex{0};
			uint32_t m_uploadedMasksGeneration{0}; ///< The generation of the masks the clipmap holds.
			bool m_maskClipmapStale{false}; ///< Strokes were taken and their upload failed: the next one is whole.

			/* Masks (any thread, under their mutexes). NOTE: m_masksEditAccess is taken first and held for a whole
			 * change (setMasks(), paintMasks()); m_masksAccess only for the time of reading or swapping the pointer,
			 * which is all the render thread ever waits for. */
			Base::Mutex m_masksEditAccess;
			mutable Base::Mutex m_masksAccess;
			std::shared_ptr< const HeightfieldMasks > m_masks EMEN_GUARDED_BY(m_masksAccess);
			Base::StaticVector< MaskPointRect, MaxPaintedRects > m_paintedRects EMEN_GUARDED_BY(m_masksAccess); ///< What the strokes changed since the last upload, in points of the finest level.
			uint32_t m_masksGeneration EMEN_GUARDED_BY(m_masksAccess){0}; ///< Counts the calls of setMasks().
			uint64_t m_masksRevision EMEN_GUARDED_BY(m_masksAccess){0}; ///< Counts every change of the masks: setMasks(), and each paintMasks() which changed something.
			std::atomic< uint64_t > m_maskUploadedBytes{0}; ///< A statistic: the bytes staged for the mask clipmap.

			/* Selection (render thread, one pass at a time). */
			mutable std::vector< Selection > m_selection;
			mutable std::optional< CDLODDetailWindow > m_passWindow; ///< The detail window of the pass being selected.

			/* Ray-tracing proxy. */
			std::unique_ptr< Vulkan::VertexBufferObject > m_rtVertexBufferObject;
			std::unique_ptr< Vulkan::IndexBufferObject > m_rtIndexBufferObjectProxy;
			mutable Base::Mutex m_pendingAccess;
			PendingRayTracingProxy m_pendingProxy EMEN_GUARDED_BY(m_pendingAccess);
			Base::Math::Vector< 2, float > m_rtProxyCenter; ///< Logic thread.
			Base::Math::Vector< 2, float > m_rtProxyDetailCenter; ///< Logic thread: where the window of the terrain's own cells was asked.
			uint32_t m_detailWindowMaxQuarters{2}; ///< Loading thread, before the terrain is rendered.
			float m_reliefDepth{0.0F}; ///< In metres. Loading thread, before the terrain is rendered.
			float m_rtProxyReliefDepth{0.0F}; ///< The relief depth of the last ray-tracing proxy asked, in metres. Logic thread.
			std::atomic< bool > m_rtProxyUpdating{false};
			bool m_hasPendingProxy EMEN_GUARDED_BY(m_pendingAccess){false};
			bool m_surfaceUploaded{false};
			bool m_detailWindowEnabled{false}; ///< Loading thread, before the terrain is rendered.
	};
}
