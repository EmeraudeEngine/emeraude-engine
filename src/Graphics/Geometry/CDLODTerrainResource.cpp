/*
 * src/Graphics/Geometry/CDLODTerrainResource.cpp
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

#include "CDLODTerrainResource.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
#include <numbers>
#include <span>
#include <stop_token>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Effects/Lighting/RTAO.hpp"
#include "Graphics/Effects/Lighting/RTContactShadows.hpp"
#include "Graphics/Frustum.hpp"
#include "Graphics/Geometry/HeightfieldMasks.hpp"
#include "Graphics/Geometry/HeightfieldSurface.hpp"
#include "Graphics/Geometry/Interface.hpp"
#include "Graphics/Geometry/LODView.hpp"
#include "Graphics/Geometry/MaskStroke.hpp"
#include "Graphics/ImageViewTexture.hpp"
#include "Graphics/Renderer.hpp"
#include "Math/Base.hpp"
#include "PrimaryServices.hpp"
#include "Saphir/Generator/HeightfieldSurfaceHelper.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/Types.hpp"
#include "Scenes/RayTableLayout.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "VertexFactory/NestedLattice.hpp"
#include "Vulkan/Buffer.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/CommandPool.hpp"
#include "Vulkan/ComputePipeline.hpp"
#include "Vulkan/DeferredDestructor.hpp"
#include "Vulkan/DescriptorPool.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/ImageView.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/MemoryRegion.hpp"
#include "Vulkan/PhysicalDevice.hpp"
#include "Vulkan/PipelineLayout.hpp"
#include "Vulkan/Queue.hpp"
#include "Vulkan/Sampler.hpp"
#include "Vulkan/ShaderModule.hpp"
#include "Vulkan/TextureInterface.hpp"
#include "Vulkan/TransferManager.hpp"
#include "Vulkan/UniformBufferObject.hpp"

namespace
{
	/* The normal of every texel of a clip level, from the heights of that level (central differences,
	 * toroidal neighbours). The heights are a tent-filtered pyramid, and the gradient is linear: the
	 * gradient of the filtered heights IS the filtered gradient, so a coarse level stores the mean slope
	 * of its footprint, not an aliased one. Stored as the X and Z of the unit normal. */
	constexpr auto NormalBakeComputeShader = R"GLSL(#version 450

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(set = 0, binding = 0) uniform sampler2DArray heights;
layout(set = 0, binding = 1, rg16f) uniform writeonly image2DArray normals;

layout(push_constant) uniform Bake
{
	ivec2 origin;
	ivec2 size;
	int layer;
	float texelSize;
	float heightRange;
	int texelCount;
} pc;

float heightAt (ivec2 texel)
{
	const int n = pc.texelCount;

	return texelFetch(heights, ivec3((texel.x + n) % n, (texel.y + n) % n, pc.layer), 0).r;
}

void main ()
{
	const ivec2 local = ivec2(gl_GlobalInvocationID.xy);

	if ( local.x >= pc.size.x || local.y >= pc.size.y )
	{
		return;
	}

	const ivec2 texel = pc.origin + local;

	/* Row index = +Z, column index = +X: n = normalize(-dh/dx, 1, -dh/dz). */
	const float scale = pc.heightRange / (2.0 * pc.texelSize);
	const float slopeX = (heightAt(texel + ivec2(1, 0)) - heightAt(texel - ivec2(1, 0))) * scale;
	const float slopeZ = (heightAt(texel + ivec2(0, 1)) - heightAt(texel - ivec2(0, 1))) * scale;
	const vec3 normal = normalize(vec3(-slopeX, 1.0, -slopeZ));

	imageStore(normals, ivec3(texel, pc.layer), vec4(normal.x, normal.z, 0.0, 0.0));
}
)GLSL";

	/** @brief Push constants of the normal bake (mirror of the GLSL block). */
	struct NormalBakeConstants
	{
		std::array< int32_t, 2 > origin{};
		std::array< int32_t, 2 > size{};
		int32_t layer{0};
		float texelSize{1.0F};
		float heightRange{1.0F};
		int32_t texelCount{1};
	};

	static_assert(sizeof(NormalBakeConstants) == 32);

	/** @brief The widest detail window, in level-0 quarters: its tiles are launched whole for every view. */
	constexpr uint32_t DetailWindowMaxQuarters{4};

	/** @brief The thresholds of the relief: the one place they come from. */
	constexpr EmEn::Graphics::ReliefThresholds ReliefLimits{};

	/** @brief Floor division for signed lattice indices. */
	[[nodiscard]]
	int64_t
	floorDivide (int64_t value, int64_t divisor) noexcept
	{
		const auto quotient = value / divisor;

		return (value % divisor != 0 && (value < 0) != (divisor < 0)) ? quotient - 1 : quotient;
	}

	/** @brief A level of a clipmap, as its window follows the camera. */
	struct ClipWindow final
	{
		float texel{1.0F}; ///< The size of a texel of the level, in metres.
		int64_t snap{1}; ///< The strip: the level re-centres by this many texels at a time.
		int64_t half{1}; ///< Half of the texels of the window along a side.
		int64_t gridHalf{1}; ///< Half of the cells of the grid along a side, at this level.
	};

	/**
	 * @brief Returns the lattice index the window of a clipmap level is centred on for a camera: the camera, by whole
	 * strips, the window held inside the grid; a level which holds the whole grid never moves.
	 * @param position The camera, world XZ.
	 * @param window The level: its texel, its strip, its window and its grid.
	 */
	[[nodiscard]]
	std::array< int64_t, 2 >
	windowCenterFor (const EmEn::Base::Math::Vector< 3, float > & position, const ClipWindow & window) noexcept
	{
		/* A level that holds the whole grid never moves. */
		if ( (2 * window.gridHalf) + 1 + (2 * (window.snap + 2)) <= 2 * window.half )
		{
			return {0, 0};
		}

		const auto along = [&window] (float coordinate) noexcept {
			const auto lattice = static_cast< int64_t >(std::floor(coordinate / window.texel));
			const auto snapped = floorDivide(lattice + (window.snap / 2), window.snap) * window.snap;

			/* The window [c - half, c + half) stays inside the grid: against its border the level stops
			 * following the camera, which is still inside it. */
			return std::clamp(snapped, -window.gridHalf + window.half, window.gridHalf + 1 - window.half);
		};

		return {along(position[EmEn::Base::Math::X]), along(position[EmEn::Base::Math::Z])};
	}

	/** @brief Positive modulo for signed lattice indices. */
	[[nodiscard]]
	int64_t
	positiveModulo (int64_t value, int64_t divisor) noexcept
	{
		const auto remainder = value % divisor;

		return remainder < 0 ? remainder + divisor : remainder;
	}

	/** @brief One piece of a lattice range once wrapped on the texture: {texel start, length, lattice start}. */
	struct ToroidalSegment
	{
		int64_t texel{0};
		int64_t length{0};
		int64_t lattice{0};
	};

	/** @brief Cuts the lattice range [begin, end) at the texture's wrap points (at most two pieces when end - begin <= texels). */
	[[nodiscard]]
	std::vector< ToroidalSegment >
	toroidalSegments (int64_t begin, int64_t end, int64_t texels) noexcept
	{
		std::vector< ToroidalSegment > segments;

		for ( auto lattice = begin; lattice < end; )
		{
			const auto texel = positiveModulo(lattice, texels);
			const auto length = std::min(end - lattice, texels - texel);

			segments.push_back({texel, length, lattice});

			lattice += length;
		}

		return segments;
	}

	/** @brief The windows of a ray-tracing proxy, finest first (Base::VertexFactory::buildNestedLattice()). */
	using ProxyWindows = EmEn::Base::StaticVector< EmEn::Base::VertexFactory::NestedLatticeWindow, EmEn::Base::VertexFactory::MaxNestedLatticeLevels >;

	/** @brief A cell of a proxy window: its column and its row, in terrain cells from the window's first point. */
	struct ProxyCell final
	{
		uint32_t x{0};
		uint32_t z{0};
	};

	/**
	 * @brief Returns the cell of a proxy window a point falls in, kept inside the window.
	 * @param offset Where the point stands from the window's first point, in terrain cells on X and on Z (a value that
	 * is no number gives the first cell).
	 * @param cells The side of the window, in terrain cells.
	 * @return ProxyCell Each coordinate in [0, cells].
	 */
	[[nodiscard]]
	ProxyCell
	proxyCellOf (const EmEn::Base::Math::Vector< 2, float > & offset, uint32_t cells) noexcept
	{
		const auto clamped = [cells] (float value) noexcept -> uint32_t {
			/* Written so that a NaN takes the first branch. */
			if ( !(value > 0.0F) )
			{
				return 0;
			}

			return value >= static_cast< float >(cells) ? cells : static_cast< uint32_t >(value);
		};

		return {.x = clamped(offset[EmEn::Base::Math::X]), .z = clamped(offset[EmEn::Base::Math::Y])};
	}

	/**
	 * @brief Lays the windows of a ray-tracing proxy around a camera cell, finest first, in the cells of its finest level.
	 * @note Without a detail window (`detailLevels` 0) the proxy is ONE window, in cells of `step` terrain cells. With
	 * one, the unit is the terrain cell: window k is `detailCells << k` cells wide, centred on the multiple of
	 * 2^(k + 1) cells nearest to the camera and kept inside the proxy window, and the last window is the proxy window
	 * itself. Every window is then made of whole cells of the level around it, lies inside the next one (they are
	 * centred within 3 × 2^k cells of one another and each is twice as wide), and a window pushed against the proxy
	 * window's border has every wider one pushed against it too — what buildNestedLattice() requires.
	 * @pre CDLODTerrainResource::planRayTracingProxy()'s plan: `cells` a multiple of `step`, `step` = 2^`detailLevels`
	 * below 2^16 when there is a detail window, `detailCells` a multiple of 4, at least 8, and
	 * `detailCells << (detailLevels - 1)` at most half of `cells`.
	 * @param plan The plan.
	 * @param camera The camera's cell in the proxy window, each coordinate in [0, plan.cells].
	 * @return ProxyWindows
	 */
	[[nodiscard]]
	ProxyWindows
	layProxyWindows (const EmEn::Graphics::Geometry::CDLODRayTracingProxyPlan & plan, const ProxyCell & camera) noexcept
	{
		ProxyWindows windows;

		if ( plan.detailLevels == 0 )
		{
			windows.push_back({.firstX = 0, .firstY = 0, .cells = plan.cells / plan.step});

			return windows;
		}

		/* The capacity holds every step a 16-bit cell count allows; the loop still leaves room for the last window. */
		for ( uint32_t level = 0; level < plan.detailLevels && windows.size() + 1 < windows.capacity(); ++level )
		{
			const auto side = plan.detailCells << level;
			const auto half = side / 2U;
			const auto snap = 2U << level;
			const auto firstCell = [half, snap, cells = plan.cells] (uint32_t cameraCell) noexcept {
				const auto snapped = ((cameraCell + (snap / 2U)) / snap) * snap;

				return std::clamp(snapped, half, cells - half) - half;
			};

			windows.push_back({.firstX = firstCell(camera.x), .firstY = firstCell(camera.z), .cells = side});
		}

		windows.push_back({.firstX = 0, .firstY = 0, .cells = plan.cells});

		return windows;
	}
}

namespace EmEn::Graphics::Geometry
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Base::VertexFactory;
	using namespace Vulkan;

	CDLODTerrainResource::CDLODTerrainResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name) noexcept
		: Interface{serviceProvider, name, EnableHeightfieldSurface}
	{

	}

	CDLODTerrainResource::~CDLODTerrainResource ()
	{
		this->destroyFromHardware(true);
	}

	bool
	CDLODTerrainResource::isCreated () const noexcept
	{
		if ( m_vertexBufferObject == nullptr || !m_vertexBufferObject->isCreated() )
		{
			return false;
		}

		if ( m_indexBufferObject == nullptr || !m_indexBufferObject->isCreated() )
		{
			return false;
		}

		return !m_descriptorSets.empty();
	}

	bool
	CDLODTerrainResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		Tracer::warning(ClassId, "This resource is not intended to be loaded by default!");

		return this->setLoadSuccess(false);
	}

	bool
	CDLODTerrainResource::load (const Json::Value & /*data*/) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		Tracer::warning(ClassId, "This resource is not intended to be loaded by a JSON file!");

		return this->setLoadSuccess(false);
	}

	size_t
	CDLODTerrainResource::memoryOccupied () const noexcept
	{
		size_t bytes = 0;

		for ( const auto & level : m_pyramid )
		{
			bytes += level.size() * sizeof(uint16_t);
		}

		for ( const auto & ranges : m_nodeHeightRanges )
		{
			bytes += ranges.size() * sizeof(std::array< float, 2 >);
		}

		if ( const auto masks = this->masks(); masks != nullptr )
		{
			bytes += masks->memoryOccupied();
		}

		if ( m_vertexBufferObject != nullptr )
		{
			bytes += m_vertexBufferObject->bytes();
		}

		if ( m_indexBufferObject != nullptr )
		{
			bytes += m_indexBufferObject->bytes();
		}

		return bytes;
	}

	bool
	CDLODTerrainResource::load (const std::shared_ptr< const Grid< float > > & source, const CDLODTerrainParameters & parameters) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		const auto start = std::chrono::steady_clock::now();

		if ( source == nullptr || !source->isValid() )
		{
			Tracer::error(ClassId, "The height grid is invalid !");

			return this->setLoadSuccess(false);
		}

		const auto cellCount = source->squaredQuadCount();
		const auto patchQuads = parameters.patchQuads;

		if ( patchQuads < 2 || patchQuads % 2 != 0 || !isPowerOfTwo(cellCount) || cellCount % patchQuads != 0 || !isPowerOfTwo(cellCount / patchQuads) )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "': the grid's " << cellCount << " cells must be a power of two, and a power-of-two multiple of the patch (" << patchQuads << " quads, even).";

			return this->setLoadSuccess(false);
		}

		if ( !isPowerOfTwo(parameters.clipTexels) || parameters.clipTexels < 256 || parameters.clipUpdateTexels == 0 || parameters.clipUpdateTexels * 8 > parameters.clipTexels )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "': a clip level of " << parameters.clipTexels << " texels (a power of two, at least 256) cannot move by " << parameters.clipUpdateTexels << " texels (at most an eighth of it).";

			return this->setLoadSuccess(false);
		}

		m_source = source;
		m_parameters = parameters;
		m_cellCount = cellCount;
		m_cellSize = source->quadSize();
		m_boundingBox = source->boundingBox();
		m_boundingSphere = source->boundingSphere();
		m_heightMinimum = m_boundingBox.minimum(Y);
		m_heightRange = std::max(m_boundingBox.maximum(Y) - m_heightMinimum, 0.001F);

		/* The quadtree: a leaf covers one patch, the root the whole grid. */
		m_levelOfDetailCount = static_cast< uint32_t >(std::log2(cellCount / patchQuads)) + 1;

		if ( m_levelOfDetailCount > HeightfieldSurface::MaxLevelsOfDetail )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "': " << m_levelOfDetailCount << " levels of detail, " << HeightfieldSurface::MaxLevelsOfDetail << " at most — use a larger patch.";

			return this->setLoadSuccess(false);
		}

		/* A clip level smaller than the whole grid is wasted memory: a small terrain gets a smaller texture. */
		const auto margin = 2U * (m_parameters.clipUpdateTexels + 2U);

		while ( m_parameters.clipTexels / 2U >= cellCount + margin && m_parameters.clipTexels > 256U )
		{
			m_parameters.clipTexels /= 2U;
		}

		/* The clip levels: as many as it takes for the last one to hold the WHOLE grid with its margin —
		 * then no LOD can ever read outside a level. A vertex-centred grid of N cells has N + 1 points,
		 * so a level of exactly N texels would wrap its first row onto its last. */
		m_clipLevelCount = 1;

		/* NOTE: The same test as levelCenterFor()'s "holds the whole grid", so the last level never moves. */
		while ( (cellCount >> (m_clipLevelCount - 1)) + 1U + margin > m_parameters.clipTexels )
		{
			++m_clipLevelCount;
		}

		if ( m_clipLevelCount > HeightfieldSurface::MaxClipLevels || (cellCount >> m_clipLevelCount) == 0 )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "': " << m_clipLevelCount << " clip levels of " << m_parameters.clipTexels << " texels would be needed for " << cellCount << " cells, " << HeightfieldSurface::MaxClipLevels << " at most.";

			return this->setLoadSuccess(false);
		}

		/* The masks are a clipmap of their own: clipTexels / maskCells texels a side at every level, one level per level
		 * of the heights (the same ground, a coarser texel) and maskFineLevels finer ones. A level re-centres by
		 * clipUpdateTexels / maskCells of its texels: two at least, so that the two points around a place a level is
		 * valid at (its margin is that strip, plus 2 texels) are inside its window. Their coarsest level must still
		 * have a cell. */
		if ( const auto maskCells = m_parameters.maskCells; maskCells != 0 && ( !isPowerOfTwo(maskCells) || maskCells * 2 > m_parameters.clipUpdateTexels || ((cellCount / maskCells) >> (m_clipLevelCount - 1)) == 0 ) )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "': masks of " << maskCells << " cells a texel are refused: a power of two, at most half of the strip (" << m_parameters.clipUpdateTexels << " texels), which leaves a cell to each of the " << m_clipLevelCount << " clip levels.";

			return this->setLoadSuccess(false);
		}

		/* The fine levels: never finer than a cell of the terrain, and a finest lattice the masks can hold. */
		if ( const auto fineLevels = m_parameters.maskFineLevels; fineLevels != 0 && ( m_parameters.maskCells == 0 || fineLevels > HeightfieldSurface::MaxMaskFineLevels || (m_parameters.maskCells >> fineLevels) == 0 || cellCount / (m_parameters.maskCells >> fineLevels) > HeightfieldMasks::MaxCellCount ) )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "': " << fineLevels << " level(s) of masks finer than " << m_parameters.maskCells << " cells a texel are refused: " << HeightfieldSurface::MaxMaskFineLevels << " at most, never finer than a cell of the terrain, and " << HeightfieldMasks::MaxCellCount << " mask texels a side at most at the finest.";

			return this->setLoadSuccess(false);
		}

		/* The pyramid: level l = tent-filtered level l-1, stored at 16 bits over the height range. */
		m_pyramid.clear();
		m_pyramid.reserve(m_clipLevelCount - 1);

		{
			const auto quantize = [this] (const Grid< float > & grid) {
				std::vector< uint16_t > level(grid.pointCount());
				const auto scale = 65535.0F / m_heightRange;
				const auto points = grid.squaredPointCount();

				for ( uint32_t z = 0; z < points; ++z )
				{
					for ( uint32_t x = 0; x < points; ++x )
					{
						const auto value = std::round((grid.getHeightAt(x, z) - m_heightMinimum) * scale);

						level[grid.index(x, z)] = static_cast< uint16_t >(std::clamp(value, 0.0F, 65535.0F));
					}
				}

				return level;
			};

			Grid< float > current;

			for ( uint32_t level = 1; level < m_clipLevelCount; ++level )
			{
				current = level == 1 ? source->halvedTent() : current.halvedTent();

				if ( !current.isValid() )
				{
					TraceError{ClassId} << "Terrain '" << this->name() << "': unable to build clip level " << level << " of the height pyramid !";

					return this->setLoadSuccess(false);
				}

				m_pyramid.emplace_back(quantize(current));
			}
		}

		this->buildNodeHeightRanges();

		if ( !this->buildLevelOfDetailTables() )
		{
			return this->setLoadSuccess(false);
		}

		this->planRayTracingProxy();

		/* The grid's UVs are linear in the point index: u = u(0) + index / N · U. In world metres, with
		 * the grid centred on the origin, that is u(x) = x · U / size + (u(0) + U / 2). */
		{
			const auto size = static_cast< float >(cellCount) * m_cellSize;
			const auto origin = source->textureCoordinates2D(0U, 0U);

			m_textureCoordinates = {
				source->UMultiplier() / size,
				source->VMultiplier() / size,
				origin[0] + (source->UMultiplier() * 0.5F),
				origin[1] + (source->VMultiplier() * 0.5F)
			};
		}

		size_t pyramidBytes = 0;

		for ( const auto & level : m_pyramid )
		{
			pyramidBytes += level.size() * sizeof(uint16_t);
		}

		TraceInfo{ClassId} <<
			"Terrain '" << this->name() << "': " << cellCount << " cells of " << m_cellSize << " m, " <<
			m_levelOfDetailCount << " levels of detail (patch " << patchQuads << " quads, detail distance " << m_parameters.detailDistance << " m), " <<
			m_clipLevelCount << " clip levels of " << m_parameters.clipTexels << " texels, heights " << m_heightMinimum << " m + [0, " << m_heightRange << "] m, height pyramid " << (pyramidBytes / 1048576) << " MiB, built in " <<
			std::chrono::duration_cast< std::chrono::milliseconds >(std::chrono::steady_clock::now() - start).count() << " ms.";

		return this->setLoadSuccess(true);
	}

	void
	CDLODTerrainResource::buildNodeHeightRanges () noexcept
	{
		const auto patchQuads = m_parameters.patchQuads;
		const auto leavesPerAxis = m_cellCount / patchQuads;

		m_nodeHeightRanges.assign(m_levelOfDetailCount, {});

		/* Leaves: every point of the patch, borders included (a neighbour shares them). */
		auto & leaves = m_nodeHeightRanges[0];
		leaves.resize(static_cast< size_t >(leavesPerAxis) * leavesPerAxis);

		for ( uint32_t leafZ = 0; leafZ < leavesPerAxis; ++leafZ )
		{
			for ( uint32_t leafX = 0; leafX < leavesPerAxis; ++leafX )
			{
				auto minimum = std::numeric_limits< float >::max();
				auto maximum = std::numeric_limits< float >::lowest();

				for ( uint32_t z = leafZ * patchQuads; z <= (leafZ + 1) * patchQuads; ++z )
				{
					for ( uint32_t x = leafX * patchQuads; x <= (leafX + 1) * patchQuads; ++x )
					{
						const auto height = m_source->getHeightAt(x, z);

						minimum = std::min(minimum, height);
						maximum = std::max(maximum, height);
					}
				}

				leaves[(static_cast< size_t >(leafZ) * leavesPerAxis) + leafX] = {minimum, maximum};
			}
		}

		/* Parents: the union of their four children. A clip level holds MEAN heights, and a mean lies
		 * between the extremes it averages, so these boxes bound every level's surface too. */
		for ( uint32_t level = 1; level < m_levelOfDetailCount; ++level )
		{
			const auto childrenPerAxis = leavesPerAxis >> (level - 1);
			const auto nodesPerAxis = leavesPerAxis >> level;
			const auto & children = m_nodeHeightRanges[level - 1];
			auto & nodes = m_nodeHeightRanges[level];

			nodes.resize(static_cast< size_t >(nodesPerAxis) * nodesPerAxis);

			for ( uint32_t nodeZ = 0; nodeZ < nodesPerAxis; ++nodeZ )
			{
				for ( uint32_t nodeX = 0; nodeX < nodesPerAxis; ++nodeX )
				{
					auto range = children[(static_cast< size_t >(nodeZ) * 2 * childrenPerAxis) + (static_cast< size_t >(nodeX) * 2)];

					for ( uint32_t child = 1; child < 4; ++child )
					{
						const auto & childRange = children[(((static_cast< size_t >(nodeZ) * 2) + (child / 2)) * childrenPerAxis) + (static_cast< size_t >(nodeX) * 2) + (child % 2)];

						range[0] = std::min(range[0], childRange[0]);
						range[1] = std::max(range[1], childRange[1]);
					}

					nodes[(static_cast< size_t >(nodeZ) * nodesPerAxis) + nodeX] = range;
				}
			}
		}
	}

	bool
	CDLODTerrainResource::buildLevelOfDetailTables () noexcept
	{
		const auto patchQuads = static_cast< float >(m_parameters.patchQuads);
		const auto halfTexels = static_cast< float >(m_parameters.clipTexels / 2U);
		const auto slackTexels = static_cast< float >(m_parameters.clipUpdateTexels + 2U);

		/* A node of level k reads clip level k: its farthest vertex (range + node diagonal) must stay
		 * inside that level's valid extent even when the level lags the camera by a strip. Divided by
		 * 2^k, the condition no longer depends on k. */
		const auto coverageLimit = (halfTexels - slackTexels - (patchQuads * std::numbers::sqrt2_v< float >)) * m_cellSize;

		/* No positive distance fits: the clip levels are too small for the patches (clipTexels against patchQuads and
		 * clipUpdateTexels). Clamping would leave every level range at or below zero. */
		if ( !(coverageLimit > 0.0F) )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "': clip levels of " << m_parameters.clipTexels << " texels cannot hold patches of " << m_parameters.patchQuads << " quads (" << m_parameters.clipUpdateTexels << " update texels) — no detail distance fits.";

			return false;
		}

		if ( m_parameters.detailDistance > coverageLimit )
		{
			TraceWarning{ClassId} << "Terrain '" << this->name() << "': a detail distance of " << m_parameters.detailDistance << " m would outrun the clip levels, clamped to " << coverageLimit << " m.";

			m_parameters.detailDistance = coverageLimit;
		}

		/* Strugar's rule of thumb: a level's ring must be wide enough for the nodes of that level, or two
		 * levels meet across one node and the morph cannot hide it. */
		if ( m_parameters.detailDistance < 2.0F * std::numbers::sqrt2_v< float > * patchQuads * m_cellSize )
		{
			TraceWarning{ClassId} << "Terrain '" << this->name() << "': a detail distance of " << m_parameters.detailDistance << " m is short for patches of " << (patchQuads * m_cellSize) << " m — levels may meet two by two.";
		}

		const auto ratio = std::clamp(m_parameters.morphStartRatio, 0.0F, 0.95F);

		for ( uint32_t level = 0; level < HeightfieldSurface::MaxLevelsOfDetail; ++level )
		{
			m_lodRanges[level] = m_parameters.detailDistance * static_cast< float >(1U << std::min(level, 30U));
		}

		/* The root is drawn from anywhere: nothing lies beyond it. */
		m_lodRanges[m_levelOfDetailCount - 1] = std::numeric_limits< float >::max();

		for ( uint32_t level = 0; level < HeightfieldSurface::MaxLevelsOfDetail; ++level )
		{
			if ( level + 1 >= m_levelOfDetailCount )
			{
				/* The coarsest level never morphs: nothing is coarser. (A finite start and a zero slope
				 * keep the shader's product a zero, never an infinity times zero.) */
				m_morphTable[level] = {1.0e30F, 0.0F};

				continue;
			}

			const auto previous = level == 0 ? 0.0F : m_lodRanges[level - 1];
			const auto morphStart = previous + ((m_lodRanges[level] - previous) * ratio);
			/* Fully morphed a hair BEFORE the boundary, so the last vertex of the ring is exactly the next level's. */
			const auto morphEnd = m_lodRanges[level] - ((m_lodRanges[level] - morphStart) * 0.01F);

			m_morphTable[level] = {morphStart, 1.0F / (morphEnd - morphStart)};
		}

		return true;
	}

	uint16_t
	CDLODTerrainResource::levelHeight (uint32_t level, int64_t latticeX, int64_t latticeZ) const noexcept
	{
		/* World lattice index 0 is the world origin, the grid's first point is -N / 2^(l+1). */
		const auto offset = static_cast< int64_t >(m_cellCount >> (level + 1));
		const auto last = static_cast< int64_t >(m_cellCount >> level);
		const auto indexX = static_cast< uint32_t >(std::clamp< int64_t >(latticeX + offset, 0, last));
		const auto indexZ = static_cast< uint32_t >(std::clamp< int64_t >(latticeZ + offset, 0, last));

		if ( level == 0 )
		{
			const auto value = std::round((m_source->getHeightAt(indexX, indexZ) - m_heightMinimum) * (65535.0F / m_heightRange));

			return static_cast< uint16_t >(std::clamp(value, 0.0F, 65535.0F));
		}

		return m_pyramid[level - 1][(static_cast< size_t >(indexZ) * static_cast< size_t >(last + 1)) + indexX];
	}

	std::array< int64_t, 2 >
	CDLODTerrainResource::levelCenterFor (uint32_t level, const Vector< 3, float > & position) const noexcept
	{
		return windowCenterFor(position, {
			.texel = m_cellSize * static_cast< float >(1U << level),
			.snap = static_cast< int64_t >(m_parameters.clipUpdateTexels),
			.half = static_cast< int64_t >(m_parameters.clipTexels / 2U),
			.gridHalf = static_cast< int64_t >(m_cellCount >> (level + 1))
		});
	}

	Space3D::AACuboid< float >
	CDLODTerrainResource::nodeBox (uint32_t levelOfDetail, uint32_t nodeX, uint32_t nodeZ) const noexcept
	{
		const auto size = static_cast< float >(m_parameters.patchQuads << levelOfDetail) * m_cellSize;
		const auto halfGrid = static_cast< float >(m_cellCount) * m_cellSize * 0.5F;
		const auto nodesPerAxis = (m_cellCount / m_parameters.patchQuads) >> levelOfDetail;
		const auto & range = m_nodeHeightRanges[levelOfDetail][(static_cast< size_t >(nodeZ) * nodesPerAxis) + nodeX];
		const auto x0 = -halfGrid + (static_cast< float >(nodeX) * size);
		const auto z0 = -halfGrid + (static_cast< float >(nodeZ) * size);

		return {{x0 + size, range[1], z0 + size}, {x0, range[0], z0}};
	}

	bool
	CDLODTerrainResource::selectNode (uint32_t levelOfDetail, uint32_t nodeX, uint32_t nodeZ, const Vector< 3, float > & eye, const Frustum * frustum) const noexcept
	{
		const auto box = this->nodeBox(levelOfDetail, nodeX, nodeZ);
		const auto distance = box.distanceTo(eye);

		/* Beyond this level's range: the parent draws this area, coarser. */
		if ( distance > m_lodRanges[levelOfDetail] )
		{
			return false;
		}

		/* Culled: handled, nothing to draw. */
		if ( frustum != nullptr && !frustum->isSeeing(box) )
		{
			return true;
		}

		const auto size = static_cast< float >(m_parameters.patchQuads << levelOfDetail) * m_cellSize;
		const std::array< float, 4 > node{box.minimum(X), box.minimum(Z), size, static_cast< float >(levelOfDetail)};

		/* The finest level, or entirely beyond the next finer level's range: the whole node, at this level. */
		if ( levelOfDetail == 0 || distance > m_lodRanges[levelOfDetail - 1] )
		{
			/* The detail window is cut out at level 0, quarter by quarter: the patch index buffer is sorted by quarter,
			 * and the window is made of whole quarters. The window always lies within the level-0 range
			 * (enableDetailWindow()), so no coarser node ever overlaps it. */
			if ( levelOfDetail == 0 && m_passWindow.has_value() )
			{
				const auto & window = m_passWindow.value();
				const auto quarterIndexCount = m_patchIndexCount / 4U;

				for ( uint32_t quarter = 0; quarter < 4; ++quarter )
				{
					const auto quarterX = (nodeX * 2U) + (quarter % 2U);
					const auto quarterZ = (nodeZ * 2U) + (quarter / 2U);
					const bool insideWindow =
						quarterX >= window.firstQuarterX && quarterX < window.firstQuarterX + window.quarters &&
						quarterZ >= window.firstQuarterZ && quarterZ < window.firstQuarterZ + window.quarters;

					if ( !insideWindow )
					{
						m_selection.push_back({{quarter * quarterIndexCount, quarterIndexCount}, node});
					}
				}

				return true;
			}

			m_selection.push_back({{0, m_patchIndexCount}, node});

			return true;
		}

		/* Some part is close enough for the finer level: let the children decide, and draw at THIS level
		 * the quarters none of them took. The patch index buffer is sorted by quarter. */
		const auto quarterIndexCount = m_patchIndexCount / 4U;

		for ( uint32_t quarter = 0; quarter < 4; ++quarter )
		{
			const auto childX = (nodeX * 2U) + (quarter % 2U);
			const auto childZ = (nodeZ * 2U) + (quarter / 2U);

			if ( !this->selectNode(levelOfDetail - 1, childX, childZ, eye, frustum) )
			{
				m_selection.push_back({{quarter * quarterIndexCount, quarterIndexCount}, node});
			}
		}

		return true;
	}

	bool
	CDLODTerrainResource::enableDetailWindow (bool state) noexcept
	{
		if ( !state )
		{
			m_detailWindowEnabled = false;

			return true;
		}

		const auto quarterCells = m_parameters.patchQuads / 2U;

		if ( quarterCells == 0 || m_cellCount / quarterCells < 2U || m_levelOfDetailCount == 0 )
		{
			TraceWarning{ClassId} << "Terrain '" << this->name() << "': too small for a detail window (load() it first; two level-0 quarters per side at least) !";

			return false;
		}

		/* The camera is never more than half a quarter from the window's centre per axis, so the farthest corner is
		 * 1.5 quarters away per axis. The level-0 geomorph must start beyond it: an unmorphed window edge against a
		 * morphing neighbour would crack by the height difference between the levels. A single-level terrain never
		 * morphs (its start is infinite). */
		const auto quarterSize = static_cast< float >(quarterCells) * m_cellSize;
		const auto farthestCorner = std::numbers::sqrt2_v< float > * 1.5F * quarterSize;

		if ( m_morphTable[0][0] < farthestCorner || m_lodRanges[0] < farthestCorner )
		{
			TraceWarning{ClassId} << "Terrain '" << this->name() << "': no detail window — the level-0 geomorph starts at " << m_morphTable[0][0] << " m, closer than the window's farthest corner (" << farthestCorner << " m). Raise the detail distance or lower the patch size.";

			return false;
		}

		/* The widest window that still lies whole before the geomorph, and on the grid. */
		m_detailWindowMaxQuarters = 2U;

		while ( m_detailWindowMaxQuarters + 2U <= std::min(DetailWindowMaxQuarters, m_cellCount / quarterCells) )
		{
			const auto corner = std::numbers::sqrt2_v< float > * (static_cast< float >(m_detailWindowMaxQuarters + 3U) * 0.5F) * quarterSize;

			if ( m_morphTable[0][0] < corner || m_lodRanges[0] < corner )
			{
				break;
			}

			m_detailWindowMaxQuarters += 2U;
		}

		m_detailWindowEnabled = true;

		return true;
	}

	std::optional< CDLODDetailWindow >
	CDLODTerrainResource::detailWindowFor (const LODView & view) const noexcept
	{
		if ( !m_detailWindowEnabled )
		{
			return std::nullopt;
		}

		const auto quarterCells = m_parameters.patchQuads / 2U;
		const auto quarterSize = static_cast< float >(quarterCells) * m_cellSize;
		const auto & eye = view.position;

		/* How far the relief is geometry for this view, shortened to the widest window; then the smallest window that holds
		 * it. A window's edge shows nothing: a flat tile is a level-0 quad of the CDLOD. */
		CDLODDetailWindow window;
		window.relief = reliefBand(ReliefLimits, view, {.depth = m_reliefDepth, .reach = this->detailWindowSafeRadius(m_detailWindowMaxQuarters)});

		while ( window.quarters < m_detailWindowMaxQuarters && this->detailWindowSafeRadius(window.quarters) < window.relief.end )
		{
			window.quarters += 2U;
		}

		const auto lastFirstQuarter = static_cast< int64_t >(m_cellCount / quarterCells) - static_cast< int64_t >(window.quarters);
		const auto halfWindow = static_cast< int64_t >(window.quarters / 2U);
		const auto halfGrid = static_cast< float >(m_cellCount) * m_cellSize * 0.5F;

		/* The quarter corner nearest to the camera is the window's centre; against the grid's border the window stops
		 * following the camera, like the clip levels. */
		const auto firstQuarter = [quarterSize, lastFirstQuarter, halfWindow, halfGrid] (float coordinate) {
			const auto nearestCorner = static_cast< int64_t >(std::lround((coordinate + halfGrid) / quarterSize));

			return static_cast< uint32_t >(std::clamp< int64_t >(nearestCorner - halfWindow, 0, lastFirstQuarter));
		};

		window.firstQuarterX = firstQuarter(eye[X]);
		window.firstQuarterZ = firstQuarter(eye[Z]);
		window.originX = -halfGrid + (static_cast< float >(window.firstQuarterX) * quarterSize);
		window.originZ = -halfGrid + (static_cast< float >(window.firstQuarterZ) * quarterSize);
		window.size = static_cast< float >(window.quarters) * quarterSize;

		return window;
	}

	float
	CDLODTerrainResource::detailWindowEdgeDistance (const LODView & view) const noexcept
	{
		const auto window = this->detailWindowFor(view);

		if ( !window.has_value() )
		{
			return 0.0F;
		}

		const auto alongX = std::min(view.position[X] - window->originX, (window->originX + window->size) - view.position[X]);
		const auto alongZ = std::min(view.position[Z] - window->originZ, (window->originZ + window->size) - view.position[Z]);
		const auto inside = std::min(alongX, alongZ);

		/* NOTE: Written this way, a NaN of the position gives 0 like a camera outside its window. */
		return inside > 0.0F ? inside : 0.0F;
	}

	void
	CDLODTerrainResource::prepareAdaptiveRendering (const LODView & lodView, const Frustum * cullingFrustum, const CartesianFrame< float > * /*worldCoordinates*/) const noexcept
	{
		m_selection.clear();
		/* The window of THIS pass's view: the detail surface is drawn for the same one. */
		m_passWindow = this->detailWindowFor(lodView);

		if ( m_nodeHeightRanges.empty() || m_patchIndexCount == 0 )
		{
			return;
		}

		/* Object space IS the world (see the class note): the camera and the frustum are used as given. */
		const auto top = m_levelOfDetailCount - 1;
		const auto rootsPerAxis = (m_cellCount / m_parameters.patchQuads) >> top;

		for ( uint32_t rootZ = 0; rootZ < rootsPerAxis; ++rootZ )
		{
			for ( uint32_t rootX = 0; rootX < rootsPerAxis; ++rootX )
			{
				this->selectNode(top, rootX, rootZ, lodView.position, cullingFrustum);
			}
		}

	}

	bool
	CDLODTerrainResource::createOnHardware (TransferManager & transferManager) noexcept
	{
		if ( this->isCreated() )
		{
			Tracer::warning(ClassId, "The terrain is already in video memory !");

			return true;
		}

		if ( m_source == nullptr )
		{
			Tracer::error(ClassId, "The terrain has no height grid, load() it first !");

			return false;
		}

		const auto & device = transferManager.device();
		const auto patchQuads = m_parameters.patchQuads;
		const auto patchPoints = patchQuads + 1;

		/* The shared patch: integer grid coordinates in X and Z, the vertex stage does the rest. */
		{
			std::vector< float > positions;
			positions.reserve(static_cast< size_t >(patchPoints) * patchPoints * 3);

			for ( uint32_t z = 0; z < patchPoints; ++z )
			{
				for ( uint32_t x = 0; x < patchPoints; ++x )
				{
					positions.push_back(static_cast< float >(x));
					positions.push_back(0.0F);
					positions.push_back(static_cast< float >(z));
				}
			}

			m_vertexBufferObject = std::make_unique< VertexBufferObject >(device, patchPoints * patchPoints, getElementCountFromFlags(this->flags()), false);
			m_vertexBufferObject->setIdentifier(ClassId, this->name(), "PatchVertexBufferObject");

			if ( !m_vertexBufferObject->createOnHardware() || !m_vertexBufferObject->transferData(transferManager, positions) )
			{
				Tracer::error(ClassId, "Unable to create the patch vertex buffer object (VBO) !");

				m_vertexBufferObject.reset();

				return false;
			}
		}

		/* The patch triangles, sorted by QUARTER so a node can draw one quarter of itself (Strugar
		 * § 2.3), all split along the same diagonal: collapsing the odd vertices onto the even ones
		 * (the geomorph at 1) then yields exactly the next level's patch, the other triangles
		 * degenerating. The winding is the grid's (Grid proxies and the former adaptive grid). */
		{
			std::vector< uint32_t > indices;
			indices.reserve(static_cast< size_t >(patchQuads) * patchQuads * 6);

			const auto half = patchQuads / 2;
			const auto index = [patchPoints] (uint32_t x, uint32_t z) {
				return (z * patchPoints) + x;
			};

			for ( uint32_t quarter = 0; quarter < 4; ++quarter )
			{
				const auto startX = (quarter % 2) * half;
				const auto startZ = (quarter / 2) * half;

				for ( uint32_t z = startZ; z < startZ + half; ++z )
				{
					for ( uint32_t x = startX; x < startX + half; ++x )
					{
						indices.push_back(index(x, z));
						indices.push_back(index(x, z + 1));
						indices.push_back(index(x + 1, z + 1));

						indices.push_back(index(x, z));
						indices.push_back(index(x + 1, z + 1));
						indices.push_back(index(x + 1, z));
					}
				}
			}

			m_patchIndexCount = static_cast< uint32_t >(indices.size());

			m_indexBufferObject = std::make_unique< IndexBufferObject >(device, m_patchIndexCount);
			m_indexBufferObject->setIdentifier(ClassId, this->name(), "PatchIndexBufferObject");

			if ( !m_indexBufferObject->createOnHardware() || !m_indexBufferObject->transferData(transferManager, indices) )
			{
				Tracer::error(ClassId, "Unable to create the patch index buffer object (IBO) !");

				m_vertexBufferObject.reset();
				m_indexBufferObject.reset();

				return false;
			}
		}

		if ( !this->createSurfaceResources() )
		{
			this->destroyFromHardware(false);

			return false;
		}

		/* The first ray-tracing proxy, around the origin, before the BLAS is built from it
		 * (Interface::onDependenciesLoaded() builds it right after this). */
		{
			const Vector< 2, float > origin{0.0F, 0.0F};
			const RayTracingProxyPlace place{.center = m_source->subGridCenter(origin, m_rtProxyPlan.cells), .camera = origin};
			PendingRayTracingProxy proxy;

			if ( this->generateRayTracingProxy(place, proxy) )
			{
				m_rtVertexBufferObject = std::move(proxy.vertexBufferObject);
				m_rtIndexBufferObjectProxy = std::move(proxy.indexBufferObject);
				m_rtProxyCenter = place.center;
				m_rtProxyDetailCenter = this->rayTracingProxyDetailCenter(place);
			}
		}

		/* The renderer updates the clipmap every frame from now on. */
		this->serviceProvider().graphicsRenderer().registerSurfaceGeometry(std::static_pointer_cast< Interface >(this->shared_from_this()));

		return true;
	}

	bool
	CDLODTerrainResource::createSurfaceResources () noexcept
	{
		auto & renderer = this->serviceProvider().graphicsRenderer();
		const auto & device = renderer.device();
		const auto framesInFlight = std::max(1U, renderer.framesInFlight());
		const auto texels = m_parameters.clipTexels;
		const auto levels = m_clipLevelCount;

		/* The formats must be filterable (bilinear heights between lattice points) and the normals writable. */
		{
			VkFormatProperties heightProperties{};
			VkFormatProperties normalProperties{};

			vkGetPhysicalDeviceFormatProperties(device->physicalDevice()->handle(), HeightfieldSurface::HeightFormat, &heightProperties);
			vkGetPhysicalDeviceFormatProperties(device->physicalDevice()->handle(), HeightfieldSurface::NormalFormat, &normalProperties);

			const auto heightNeeds = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
			const auto normalNeeds = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT | VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT;

			if ( (heightProperties.optimalTilingFeatures & heightNeeds) != heightNeeds || (normalProperties.optimalTilingFeatures & normalNeeds) != normalNeeds || device->physicalDevice()->featuresVK10().shaderStorageImageExtendedFormats == VK_FALSE )
			{
				TraceError{ClassId} << "Terrain '" << this->name() << "': the device cannot filter R16_UNORM heights, or cannot write R16G16_SFLOAT normals from a compute shader (shaderStorageImageExtendedFormats).";

				return false;
			}
		}

		constexpr VkImageSubresourceRange allLevels{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, VK_REMAINING_ARRAY_LAYERS};

		m_heightImage = std::make_shared< Image >(device, VK_IMAGE_TYPE_2D, HeightfieldSurface::HeightFormat, VkExtent3D{texels, texels, 1}, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, 0, 1, levels);
		m_heightImage->setIdentifier(ClassId, this->name(), "HeightClipmap");
		m_heightImage->setMemoryFamily(Vulkan::MemoryFamily::Geometry, ClassId);
		m_normalImage = std::make_shared< Image >(device, VK_IMAGE_TYPE_2D, HeightfieldSurface::NormalFormat, VkExtent3D{texels, texels, 1}, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT, 0, 1, levels);
		m_normalImage->setIdentifier(ClassId, this->name(), "NormalClipmap");
		m_normalImage->setMemoryFamily(Vulkan::MemoryFamily::Geometry, ClassId);

		if ( !m_heightImage->createOnHardware() || !m_normalImage->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create the clipmap images !");

			return false;
		}

		m_heightView = std::make_shared< ImageView >(m_heightImage, VK_IMAGE_VIEW_TYPE_2D_ARRAY, allLevels);
		m_heightView->setIdentifier(ClassId, this->name(), "HeightClipmapView");
		m_normalView = std::make_shared< ImageView >(m_normalImage, VK_IMAGE_VIEW_TYPE_2D_ARRAY, allLevels);
		m_normalView->setIdentifier(ClassId, this->name(), "NormalClipmapView");

		if ( !m_heightView->createOnHardware() || !m_normalView->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create the clipmap image views !");

			return false;
		}

		/* The masks: a clipmap of its own levels, or one neutral texel for a terrain without masks. */
		{
			const auto maskTexels = this->maskTexelCount();

			m_maskImage = std::make_shared< Image >(device, VK_IMAGE_TYPE_2D, HeightfieldSurface::MaskFormat, VkExtent3D{maskTexels, maskTexels, 1}, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, 0, 1, this->maskLevelCount());
			m_maskImage->setIdentifier(ClassId, this->name(), "MaskClipmap");
			m_maskImage->setMemoryFamily(Vulkan::MemoryFamily::Geometry, ClassId);

			if ( !m_maskImage->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create the mask clipmap image !");

				return false;
			}

			m_maskView = std::make_shared< ImageView >(m_maskImage, VK_IMAGE_VIEW_TYPE_2D_ARRAY, allLevels);
			m_maskView->setIdentifier(ClassId, this->name(), "MaskClipmapView");

			if ( !m_maskView->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create the mask clipmap image view !");

				return false;
			}
		}

		/* REPEAT is the toroidal addressing: a world lattice point i lives in texel i mod N. */
		{
			VkSamplerCreateInfo createInfo{};
			createInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
			createInfo.magFilter = VK_FILTER_LINEAR;
			createInfo.minFilter = VK_FILTER_LINEAR;
			createInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
			createInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
			createInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
			createInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			createInfo.anisotropyEnable = VK_FALSE;
			createInfo.maxAnisotropy = 1.0F;
			createInfo.compareEnable = VK_FALSE;
			createInfo.minLod = 0.0F;
			createInfo.maxLod = 0.0F;
			createInfo.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
			createInfo.unnormalizedCoordinates = VK_FALSE;

			m_sampler = std::make_shared< Sampler >(device, createInfo);
			m_sampler->setIdentifier(ClassId, this->name(), "ClipmapSampler");

			if ( !m_sampler->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create the clipmap sampler !");

				return false;
			}
		}

		/* The masks as a texture of a table: what a ray reads at a hit on the terrain (exportRTSurfaceMasks()). */
		m_maskTexture = std::make_shared< ImageViewTexture >(m_maskImage, m_maskView, m_sampler, Vulkan::TextureType::Texture2DArray);

		/* One uniform section per frame in flight: the level centres change with the camera. */
		{
			const auto alignment = std::max< VkDeviceSize >(1, device->physicalDevice()->propertiesVK10().limits.minUniformBufferOffsetAlignment);

			m_uniformSectionSize = ((sizeof(HeightfieldSurface::Uniforms) + alignment - 1) / alignment) * alignment;
			m_uniformBuffer = std::make_unique< UniformBufferObject >(device, m_uniformSectionSize * framesInFlight);
			m_uniformBuffer->setIdentifier(ClassId, this->name(), "SurfaceUniforms");

			if ( !m_uniformBuffer->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create the surface uniform buffer !");

				return false;
			}
		}

		m_descriptorPool = std::make_shared< DescriptorPool >(
			device,
			std::vector< VkDescriptorPoolSize >{
				{.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = (3U * framesInFlight) + 1U},
				{.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = framesInFlight},
				{.type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .descriptorCount = 1U}
			},
			framesInFlight + 1U,
			VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT
		);
		m_descriptorPool->setIdentifier(ClassId, this->name(), "DescriptorPool");

		if ( !m_descriptorPool->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create the surface descriptor pool !");

			return false;
		}

		const auto surfaceLayout = Saphir::Generator::getHeightfieldSurfaceDescriptorSetLayout(renderer.layoutManager());

		if ( surfaceLayout == nullptr )
		{
			Tracer::error(ClassId, "Unable to get the heightfield surface descriptor set layout !");

			return false;
		}

		m_descriptorSets.clear();

		for ( uint32_t frame = 0; frame < framesInFlight; ++frame )
		{
			auto descriptorSet = std::make_unique< DescriptorSet >(m_descriptorPool, surfaceLayout);

			const VkDescriptorBufferInfo uniforms{
				.buffer = m_uniformBuffer->handle(),
				.offset = m_uniformSectionSize * frame,
				.range = sizeof(HeightfieldSurface::Uniforms)
			};

			if (
				!descriptorSet->create() ||
				!descriptorSet->writeCombinedImageSampler(HeightfieldSurface::HeightsBinding, *m_heightView, *m_sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) ||
				!descriptorSet->writeCombinedImageSampler(HeightfieldSurface::NormalsBinding, *m_normalView, *m_sampler, VK_IMAGE_LAYOUT_GENERAL) ||
				!descriptorSet->writeUniformBuffer(HeightfieldSurface::UniformsBinding, uniforms) ||
				!descriptorSet->writeCombinedImageSampler(HeightfieldSurface::MasksBinding, *m_maskView, *m_sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
			)
			{
				Tracer::error(ClassId, "Unable to create a surface descriptor set !");

				m_descriptorSets.clear();

				return false;
			}

			m_descriptorSets.emplace_back(std::move(descriptorSet));
		}

		/* The normal bake: heights sampled, normals written. */
		{
			m_bakeSetLayout = std::make_shared< DescriptorSetLayout >(device, "HeightfieldNormalBakeDSLayout");
			m_bakeSetLayout->declare(VkDescriptorSetLayoutBinding{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr});
			m_bakeSetLayout->declare(VkDescriptorSetLayoutBinding{1, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr});

			if ( !m_bakeSetLayout->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create the normal bake descriptor set layout !");

				return false;
			}

			m_bakePipelineLayout = std::make_shared< PipelineLayout >(
				device, "HeightfieldNormalBakePipelineLayout",
				StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 >{m_bakeSetLayout},
				StaticVector< VkPushConstantRange, 4 >{VkPushConstantRange{VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NormalBakeConstants)}}
			);

			if ( !m_bakePipelineLayout->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create the normal bake pipeline layout !");

				return false;
			}

			const auto shaderModule = renderer.shaderManager().getShaderModuleFromSourceCode(device, "HeightfieldNormalBake_CS", Saphir::ShaderType::ComputeShader, NormalBakeComputeShader);

			if ( shaderModule == nullptr )
			{
				Tracer::error(ClassId, "Unable to compile the normal bake compute shader !");

				return false;
			}

			m_bakePipeline = std::make_shared< ComputePipeline >(m_bakePipelineLayout);
			m_bakePipeline->setShaderModule(shaderModule->handle());

			if ( !m_bakePipeline->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create the normal bake compute pipeline !");

				return false;
			}

			m_bakeDescriptorSet = std::make_unique< DescriptorSet >(m_descriptorPool, m_bakeSetLayout);

			if (
				!m_bakeDescriptorSet->create() ||
				!m_bakeDescriptorSet->writeCombinedImageSampler(0, *m_heightView, *m_sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) ||
				!m_bakeDescriptorSet->writeStorageImage(1, *m_normalView, VK_IMAGE_LAYOUT_GENERAL)
			)
			{
				Tracer::error(ClassId, "Unable to create the normal bake descriptor set !");

				return false;
			}
		}

		/* The per-frame command buffers: graphics queue, so queue order puts the clipmap update ahead of
		 * every pass of the frame. */
		m_commandPool = std::make_shared< CommandPool >(device, device->getGraphicsFamilyIndex(), false, true, false);
		m_commandPool->setIdentifier(ClassId, this->name(), "CommandPool");

		if ( !m_commandPool->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create the clipmap command pool !");

			return false;
		}

		m_commandBuffers.clear();
		m_stagingBuffers.clear();
		m_maskCommandBuffers.clear();
		m_maskStagingBuffers.clear();

		for ( uint32_t frame = 0; frame < framesInFlight; ++frame )
		{
			auto commandBuffer = std::make_shared< CommandBuffer >(m_commandPool, true);
			auto maskCommandBuffer = std::make_shared< CommandBuffer >(m_commandPool, true);

			if ( !commandBuffer->isCreated() || !maskCommandBuffer->isCreated() )
			{
				Tracer::error(ClassId, "Unable to create a clipmap command buffer !");

				return false;
			}

			commandBuffer->setIdentifier(ClassId, this->name(), "ClipmapCommandBuffer");
			maskCommandBuffer->setIdentifier(ClassId, this->name(), "MaskClipmapCommandBuffer");

			m_commandBuffers.emplace_back(std::move(commandBuffer));
			m_stagingBuffers.emplace_back(nullptr);
			m_maskCommandBuffers.emplace_back(std::move(maskCommandBuffer));
			m_maskStagingBuffers.emplace_back(nullptr);
		}

		m_surfaceUploaded = false;

		return true;
	}

	void
	CDLODTerrainResource::stageLevelRects (uint32_t level, const std::vector< LatticeRect > & rects, std::vector< uint16_t > & stagingData, std::vector< VkBufferImageCopy > & copies, std::vector< std::array< int32_t, 5 > > & bakes) const noexcept
	{
		const auto texels = static_cast< int64_t >(m_parameters.clipTexels);

		for ( const auto & rect : rects )
		{
			for ( const auto & segmentZ : toroidalSegments(rect.z0, rect.z1, texels) )
			{
				for ( const auto & segmentX : toroidalSegments(rect.x0, rect.x1, texels) )
				{
					/* A copy's buffer offset must be a multiple of 4. */
					if ( stagingData.size() % 2 != 0 )
					{
						stagingData.push_back(0);
					}

					VkBufferImageCopy copy{};
					copy.bufferOffset = stagingData.size() * sizeof(uint16_t);
					copy.bufferRowLength = 0;
					copy.bufferImageHeight = 0;
					copy.imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0, .baseArrayLayer = level, .layerCount = 1};
					copy.imageOffset = {.x = static_cast< int32_t >(segmentX.texel), .y = static_cast< int32_t >(segmentZ.texel), .z = 0};
					copy.imageExtent = {.width = static_cast< uint32_t >(segmentX.length), .height = static_cast< uint32_t >(segmentZ.length), .depth = 1};

					for ( int64_t z = 0; z < segmentZ.length; ++z )
					{
						for ( int64_t x = 0; x < segmentX.length; ++x )
						{
							stagingData.push_back(this->levelHeight(level, segmentX.lattice + x, segmentZ.lattice + z));
						}
					}

					copies.push_back(copy);
				}
			}

			/* The bake reads the four neighbours: the normals one texel around the rewritten heights change
			 * too. A rectangle already as wide as the level stays so (growing it would wrap onto itself). */
			auto x0 = rect.x0;
			auto x1 = rect.x1;
			auto z0 = rect.z0;
			auto z1 = rect.z1;

			if ( x1 - x0 + 2 <= texels )
			{
				--x0;
				++x1;
			}

			if ( z1 - z0 + 2 <= texels )
			{
				--z0;
				++z1;
			}

			for ( const auto & segmentZ : toroidalSegments(z0, z1, texels) )
			{
				for ( const auto & segmentX : toroidalSegments(x0, x1, texels) )
				{
					bakes.push_back({static_cast< int32_t >(segmentX.texel), static_cast< int32_t >(segmentZ.texel), static_cast< int32_t >(segmentX.length), static_cast< int32_t >(segmentZ.length), static_cast< int32_t >(level)});
				}
			}
		}
	}

	std::optional< uint64_t >
	CDLODTerrainResource::setMasks (std::shared_ptr< const HeightfieldMasks > masks) noexcept
	{
		if ( m_cellCount == 0 || m_parameters.maskCells == 0 )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "' takes no masks: it is not loaded, or it was loaded without any (CDLODTerrainParameters::maskCells is 0) !";

			return std::nullopt;
		}

		if ( masks != nullptr && ( masks->cellCount() != m_cellCount / m_parameters.maskCells || masks->fineLevels() != m_parameters.maskFineLevels || masks->levelCount() < this->maskLevelCount() ) )
		{
			TraceError{ClassId} <<
				"Terrain '" << this->name() << "' refuses masks of " << masks->cellCount() << " cells a side with " << masks->fineLevels() << " fine level(s) and " << masks->levelCount() << " level(s) in all: " <<
				(m_cellCount / m_parameters.maskCells) << " cells, " << m_parameters.maskFineLevels << " fine level(s) and " << this->maskLevelCount() << " levels at least are expected (HeightfieldMasks::initialize(), buildPyramid()) !";

			return std::nullopt;
		}

		/* A stroke being painted ends first: it would otherwise give back the masks it started from. */
		const Base::MutexLock edit{m_masksEditAccess};
		const Base::MutexLock lock{m_masksAccess};

		m_masks = std::move(masks);
		/* Everything is uploaded again: what the strokes changed with it. */
		m_paintedRects.clear();
		++m_masksGeneration;

		return ++m_masksRevision;
	}

	std::optional< MaskPaint >
	CDLODTerrainResource::paintMasks (const MaskStroke & stroke) noexcept
	{
		MaskPaint painted;

		if ( !this->paintMasks(std::span< const MaskStroke >{&stroke, 1}, std::span< MaskPaint >{&painted, 1}) )
		{
			return std::nullopt;
		}

		return painted;
	}

	bool
	CDLODTerrainResource::paintMasks (std::span< const MaskStroke > strokes, std::span< MaskPaint > painted) noexcept
	{
		if ( !this->takesMasks() )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "' has no masks to paint: it is not loaded, or it was loaded without any (CDLODTerrainParameters::maskCells is 0) !";

			return false;
		}

		if ( painted.size() < strokes.size() )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "' is asked for " << strokes.size() << " strokes and given room for what " << painted.size() << " of them changed !";

			return false;
		}

		const Base::MutexLock edit{m_masksEditAccess};

		/* The masks painted share every tile of the ones the terrain holds, which nobody writes. */
		HeightfieldMasks edited;

		if ( const auto current = this->masks(); current != nullptr )
		{
			edited = current->editableCopy();
		}
		else
		{
			if ( !edited.initialize(m_cellCount / m_parameters.maskCells, m_parameters.maskFineLevels) )
			{
				TraceError{ClassId} << "Terrain '" << this->name() << "' cannot hold masks of " << (m_cellCount / m_parameters.maskCells) << " cells a side !";

				return false;
			}

			edited.buildPyramid();
		}

		/* From metres around the centre of the terrain to points of the finest level of the masks, from its corner at the
		 * minimum X and Z. */
		const auto spacing = m_cellSize * static_cast< float >(this->finestMaskCells());
		const auto halfSize = static_cast< float >(m_cellCount) * m_cellSize * 0.5F;
		/* Everything the strokes changed, in points of the finest level; empty as long as nothing did. */
		MaskPointRect changed;
		auto results = painted.begin();

		for ( const auto & stroke : strokes )
		{
			auto inPoints = stroke;
			inPoints.fromX = (stroke.fromX + halfSize) / spacing;
			inPoints.fromZ = (stroke.fromZ + halfSize) / spacing;
			inPoints.toX = (stroke.toX + halfSize) / spacing;
			inPoints.toZ = (stroke.toZ + halfSize) / spacing;
			inPoints.radius = stroke.radius / spacing;

			const auto result = edited.paint(inPoints);

			if ( result.pointCount == 0 )
			{
				*results = MaskPaint{};
			}
			else
			{
				*results = MaskPaint{
					.pointCount = result.pointCount,
					.lowX = (static_cast< float >(result.changed.x0) * spacing) - halfSize,
					.lowZ = (static_cast< float >(result.changed.z0) * spacing) - halfSize,
					.highX = (static_cast< float >(result.changed.x1) * spacing) - halfSize,
					.highZ = (static_cast< float >(result.changed.z1) * spacing) - halfSize
				};

				changed.enclose(result.changed);
			}

			++results;
		}

		/* Nothing changed: the terrain keeps its masks. */
		if ( changed.isEmpty() )
		{
			return true;
		}

		uint64_t revision = 0;

		{
			const Base::MutexLock lock{m_masksAccess};

			m_masks = std::make_shared< const HeightfieldMasks >(std::move(edited));
			revision = ++m_masksRevision;

			if ( m_paintedRects.full() )
			{
				/* The render thread did not come for them (a window which is not drawn): one rectangle around all. */
				auto around = changed;

				for ( const auto & rect : m_paintedRects )
				{
					around.enclose(rect);
				}

				m_paintedRects.clear();
				m_paintedRects.push_back(around);
			}
			else
			{
				m_paintedRects.push_back(changed);
			}
		}

		/* One change, one revision: every stroke which changed something carries it. */
		for ( auto & result : painted.first(strokes.size()) )
		{
			if ( result.pointCount > 0 )
			{
				result.revision = revision;
			}
		}

		return true;
	}

	std::shared_ptr< const HeightfieldMasks >
	CDLODTerrainResource::masks () const noexcept
	{
		const Base::MutexLock lock{m_masksAccess};

		return m_masks;
	}

	Vector< 4, float >
	CDLODTerrainResource::masksAt (float positionX, float positionZ) const noexcept
	{
		const auto masks = this->masks();

		if ( masks == nullptr )
		{
			return {};
		}

		const auto size = static_cast< float >(m_cellCount) * m_cellSize;

		return masks->sample((positionX / size) + 0.5F, (positionZ / size) + 0.5F);
	}

	std::vector< CDLODTerrainResource::LatticeRect >
	CDLODTerrainResource::enteredRects (const WindowMove & move, int64_t size, bool whole) noexcept
	{
		std::vector< LatticeRect > rects;
		const auto lowX = move.to[0];
		const auto lowZ = move.to[1];
		const auto deltaX = lowX - move.from[0];
		const auto deltaZ = lowZ - move.from[1];

		if ( whole || std::abs(deltaX) >= size || std::abs(deltaZ) >= size )
		{
			rects.push_back({.x0 = lowX, .z0 = lowZ, .x1 = lowX + size, .z1 = lowZ + size});

			return rects;
		}

		if ( deltaX > 0 )
		{
			rects.push_back({.x0 = move.from[0] + size, .z0 = lowZ, .x1 = lowX + size, .z1 = lowZ + size});
		}
		else if ( deltaX < 0 )
		{
			rects.push_back({.x0 = lowX, .z0 = lowZ, .x1 = move.from[0], .z1 = lowZ + size});
		}

		if ( deltaZ > 0 )
		{
			rects.push_back({.x0 = lowX, .z0 = move.from[1] + size, .x1 = lowX + size, .z1 = lowZ + size});
		}
		else if ( deltaZ < 0 )
		{
			rects.push_back({.x0 = lowX, .z0 = lowZ, .x1 = lowX + size, .z1 = move.from[1]});
		}

		return rects;
	}

	std::vector< CDLODTerrainResource::LatticeRect >
	CDLODTerrainResource::repaintedRects (const HeightfieldMasks & masks, const Base::StaticVector< MaskPointRect, MaxPaintedRects > & painted, uint32_t level, const WindowMove & move, int64_t size) noexcept
	{
		std::vector< LatticeRect > rects;

		/* What the window held before this frame and still holds. */
		const LatticeRect kept{
			.x0 = std::max(move.from[0], move.to[0]),
			.z0 = std::max(move.from[1], move.to[1]),
			.x1 = std::min(move.from[0], move.to[0]) + size,
			.z1 = std::min(move.from[1], move.to[1]) + size
		};

		if ( kept.x1 <= kept.x0 || kept.z1 <= kept.z0 )
		{
			return rects;
		}

		/* Lattice index 0 is the centre of the surface (HeightfieldMasks::texel()). */
		const auto last = static_cast< int64_t >(masks.finestCellCount() >> level);
		const auto offset = last / 2;

		for ( const auto & rect : painted )
		{
			const auto points = masks.levelRect(rect, level);

			if ( points.isEmpty() )
			{
				continue;
			}

			/* NOTE: A point of the border is what every texel beyond it reads: a stroke which changed one changes
			 * the window up to its edge. */
			const LatticeRect changed{
				.x0 = std::max(points.x0 == 0 ? kept.x0 : static_cast< int64_t >(points.x0) - offset, kept.x0),
				.z0 = std::max(points.z0 == 0 ? kept.z0 : static_cast< int64_t >(points.z0) - offset, kept.z0),
				.x1 = std::min(std::cmp_greater_equal(points.x1, last) ? kept.x1 : static_cast< int64_t >(points.x1) + 1 - offset, kept.x1),
				.z1 = std::min(std::cmp_greater_equal(points.z1, last) ? kept.z1 : static_cast< int64_t >(points.z1) + 1 - offset, kept.z1)
			};

			if ( changed.x1 > changed.x0 && changed.z1 > changed.z0 )
			{
				rects.push_back(changed);
			}
		}

		return rects;
	}

	uint32_t
	CDLODTerrainResource::maskTexelCount () const noexcept
	{
		return m_parameters.maskCells != 0 ? m_parameters.clipTexels / m_parameters.maskCells : 1U;
	}

	uint32_t
	CDLODTerrainResource::maskLevelCount () const noexcept
	{
		return m_parameters.maskCells != 0 ? m_parameters.maskFineLevels + m_clipLevelCount : 1U;
	}

	std::array< int64_t, 2 >
	CDLODTerrainResource::maskLevelCenterFor (uint32_t level, const Vector< 3, float > & position) const noexcept
	{
		const auto texelCells = this->finestMaskCells() << level;

		return windowCenterFor(position, {
			.texel = m_cellSize * static_cast< float >(texelCells),
			.snap = static_cast< int64_t >(m_parameters.clipUpdateTexels / m_parameters.maskCells),
			.half = static_cast< int64_t >(this->maskTexelCount() / 2U),
			.gridHalf = static_cast< int64_t >((m_cellCount / texelCells) / 2U)
		});
	}

	std::array< float, 4 >
	CDLODTerrainResource::maskLevelWord (uint32_t level) const noexcept
	{
		/* A level is valid over the ground a level of the heights with the same window is (clipLevelWord()): half of
		 * the window, minus the strip and two texels of the heights. In texels of the masks that leaves the two points
		 * around any place inside their window (maskCells is at most half of the strip). */
		const auto validHalfHeights = (m_parameters.clipTexels >> 1U) - m_parameters.clipUpdateTexels - 2U;
		const auto validHalfTexels = static_cast< float >(validHalfHeights) / static_cast< float >(m_parameters.maskCells);
		const auto texel = m_cellSize * static_cast< float >(this->finestMaskCells() << level);
		const auto & centre = *std::next(m_maskCenters.cbegin(), level);

		return {
			static_cast< float >(centre[0]) * texel,
			static_cast< float >(centre[1]) * texel,
			validHalfTexels * texel,
			texel
		};
	}

	void
	CDLODTerrainResource::stageMaskRects (uint32_t level, const std::vector< LatticeRect > & rects, const HeightfieldMasks * masks, std::vector< uint8_t > & stagingData, std::vector< VkBufferImageCopy > & copies) const noexcept
	{
		const auto texels = static_cast< int64_t >(this->maskTexelCount());

		for ( const auto & rect : rects )
		{
			for ( const auto & segmentZ : toroidalSegments(rect.z0, rect.z1, texels) )
			{
				for ( const auto & segmentX : toroidalSegments(rect.x0, rect.x1, texels) )
				{
					/* NOTE: Four bytes a texel: the offset of a copy is always a multiple of 4. */
					VkBufferImageCopy copy{};
					copy.bufferOffset = stagingData.size();
					copy.bufferRowLength = 0;
					copy.bufferImageHeight = 0;
					copy.imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0, .baseArrayLayer = level, .layerCount = 1};
					copy.imageOffset = {.x = static_cast< int32_t >(segmentX.texel), .y = static_cast< int32_t >(segmentZ.texel), .z = 0};
					copy.imageExtent = {.width = static_cast< uint32_t >(segmentX.length), .height = static_cast< uint32_t >(segmentZ.length), .depth = 1};

					for ( int64_t z = 0; z < segmentZ.length; ++z )
					{
						for ( int64_t x = 0; x < segmentX.length; ++x )
						{
							const auto texel = masks != nullptr ? masks->texel(level, {.x = segmentX.lattice + x, .z = segmentZ.lattice + z}) : HeightfieldMasks::Texel{};

							stagingData.insert(stagingData.end(), texel.begin(), texel.end());
						}
					}

					copies.push_back(copy);
				}
			}
		}
	}

	bool
	CDLODTerrainResource::updateMaskClipmap (const Vector< 3, float > & lodViewPosition, uint32_t frameIndex, bool full) noexcept
	{
		std::shared_ptr< const HeightfieldMasks > masks;
		Base::StaticVector< MaskPointRect, MaxPaintedRects > painted;
		uint32_t generation = 0;

		{
			const Base::MutexLock lock{m_masksAccess};

			masks = m_masks;
			generation = m_masksGeneration;
			painted = m_paintedRects;
			m_paintedRects.clear();
		}

		/* Other masks were given, or strokes were taken by an update which failed: every level is written again. */
		const bool whole = full || generation != m_uploadedMasksGeneration || m_maskClipmapStale;

		/* What was taken is owed until this update is submitted. */
		m_maskClipmapStale = whole || !painted.empty();

		std::vector< uint8_t > stagingData;
		std::vector< VkBufferImageCopy > copies;

		if ( m_parameters.maskCells == 0 )
		{
			/* The neutral texel, once: its content is never read (hfSurface.masks.z is 0), its layout is. */
			if ( full )
			{
				this->stageMaskRects(0, {{.x0 = 0, .z0 = 0, .x1 = 1, .z1 = 1}}, nullptr, stagingData, copies);
			}
		}
		else
		{
			const auto texels = static_cast< int64_t >(this->maskTexelCount());
			const auto half = texels / 2;
			const auto levelCount = this->maskLevelCount();

			/* Each level follows the camera by whole strips of its own texels: the fine ones move often and by
			 * little, the ones which cover the ground of a level of the heights move when that one does. */
			for ( uint32_t level = 0; level < levelCount; ++level )
			{
				auto & centre = *std::next(m_maskCenters.begin(), static_cast< std::ptrdiff_t >(level));
				const auto next = this->maskLevelCenterFor(level, lodViewPosition);
				const WindowMove move{.from = {centre[0] - half, centre[1] - half}, .to = {next[0] - half, next[1] - half}};

				this->stageMaskRects(level, enteredRects(move, texels, whole), masks.get(), stagingData, copies);

				/* What the strokes changed where the window did not move. */
				if ( !whole && masks != nullptr && !painted.empty() )
				{
					this->stageMaskRects(level, repaintedRects(*masks, painted, level, move, texels), masks.get(), stagingData, copies);
				}

				/* NOTE: Moved even when the submission below fails: the next update is then whole (m_maskClipmapStale). */
				centre = next;
			}
		}

		if ( copies.empty() )
		{
			/* The strokes changed nothing any window holds. */
			m_maskClipmapStale = false;
			m_uploadedMasksGeneration = generation;

			return true;
		}

		auto & renderer = this->serviceProvider().graphicsRenderer();
		auto & staging = m_maskStagingBuffers[frameIndex];

		/* This frame's staging buffer was last read by this frame index's previous cycle, which the in-flight fence
		 * already waited for. */
		if ( staging == nullptr || staging->bytes() < stagingData.size() )
		{
			staging = std::make_unique< Buffer >(renderer.device(), 0, stagingData.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true);
			staging->setIdentifier(ClassId, this->name(), "MaskClipmapStaging");
			staging->setMemoryFamily(Vulkan::MemoryFamily::Staging, ClassId);

			if ( !staging->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create the mask clipmap staging buffer !");

				staging.reset();

				return false;
			}
		}

		if ( !staging->writeData(MemoryRegion{stagingData.data(), stagingData.size()}) )
		{
			Tracer::error(ClassId, "Unable to write the mask clipmap staging buffer !");

			return false;
		}

		const auto & commandBuffer = m_maskCommandBuffers[frameIndex];

		if ( !commandBuffer->begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT) )
		{
			Tracer::error(ClassId, "Unable to begin the mask clipmap command buffer !");

			return false;
		}

		auto * const handle = commandBuffer->handle();

		VkImageMemoryBarrier barrier{};
		barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
		barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		barrier.image = m_maskImage->handle();
		barrier.subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = VK_REMAINING_ARRAY_LAYERS};

		/* 1. Masks to transfer. The first scope is every earlier command of the graphics queue: the frames still in
		 * flight have finished reading the texels this frame rewrites. A surface never uploaded has nothing to keep. */
		barrier.srcAccessMask = full ? 0 : VK_ACCESS_SHADER_READ_BIT;
		barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		barrier.oldLayout = full ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;

		vkCmdPipelineBarrier(handle, full ? static_cast< VkPipelineStageFlags >(VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT) : static_cast< VkPipelineStageFlags >(VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT), VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

		/* 2. The texels. */
		vkCmdCopyBufferToImage(handle, staging->handle(), m_maskImage->handle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, static_cast< uint32_t >(copies.size()), copies.data());

		/* 3. Masks readable by the frame. */
		barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
		barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
		barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

		vkCmdPipelineBarrier(handle, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

		if ( !commandBuffer->end() )
		{
			Tracer::error(ClassId, "Unable to end the mask clipmap command buffer !");

			return false;
		}

		/* No semaphore, no fence: queue order runs this before every pass of the frame, and the frame's own fence signal
		 * covers every command submitted to the queue before it. */
		if ( !renderer.graphicsQueue()->submit(*commandBuffer) )
		{
			Tracer::error(ClassId, "Unable to submit the mask clipmap update !");

			return false;
		}

		m_maskImage->setCurrentImageLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
		m_uploadedMasksGeneration = generation;
		m_maskClipmapStale = false;
		m_maskUploadedBytes.fetch_add(stagingData.size(), std::memory_order_relaxed);

		if ( whole )
		{
			if ( m_parameters.maskCells != 0 )
			{
				TraceInfo{ClassId} << "Terrain '" << this->name() << "': mask clipmap uploaded (" << this->maskLevelCount() << " levels, " << m_parameters.maskFineLevels << " of them fine, " << (stagingData.size() / 1024) << " KiB, " << copies.size() << " copies" << (masks == nullptr ? ", no masks given: zeros" : "") << ").";
			}

			/* The whole upload's staging buffer is megabytes: retired, the next strips allocate a small one. */
			renderer.deferredDestructor().retireObject(std::move(staging));
		}

		return true;
	}

	std::array< float, 4 >
	CDLODTerrainResource::clipLevelWord (uint32_t level) const noexcept
	{
		/* A level is valid over its window minus the strip it may lag by and the bake's border. Half a window is a
		 * whole count of texels. */
		const uint32_t halfWindowTexels = m_parameters.clipTexels / 2U;
		const auto validHalfTexels = static_cast< float >(halfWindowTexels - m_parameters.clipUpdateTexels - 2U);
		const auto texel = m_cellSize * static_cast< float >(1U << level);
		const auto & centre = *std::next(m_levelCenters.cbegin(), level);

		return {
			static_cast< float >(centre[0]) * texel,
			static_cast< float >(centre[1]) * texel,
			validHalfTexels * texel,
			texel
		};
	}

	std::shared_ptr< Vulkan::TextureInterface >
	CDLODTerrainResource::exportRTSurfaceMasks (std::vector< float > & words) const noexcept
	{
		static_assert(Scenes::RayTableLayout::MaxMaskLevels == HeightfieldSurface::MaxMaskLevels, "The record of a surface holds every level of its mask clipmap.");

		/* NOTE: A terrain without masks reads nothing on the raster side either (uniforms.masks.z), and a clipmap which
		 * was never uploaded has no layout a descriptor could name. */
		if ( m_parameters.maskCells == 0 || m_maskTexture == nullptr || m_maskImage == nullptr || m_maskImage->currentImageLayout() != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL )
		{
			return nullptr;
		}

		const auto levelCount = this->maskLevelCount();

		/* (slot: the scene's, texel of the finest mask level, count of mask levels, 1: the surface has masks). */
		words.insert(words.end(), {0.0F, m_cellSize * static_cast< float >(this->finestMaskCells()), static_cast< float >(levelCount), 1.0F});
		/* (1: the levels below hold the texels of the masks themselves, texels of a mask level a side, -, -). */
		words.insert(words.end(), {1.0F, static_cast< float >(this->maskTexelCount()), 0.0F, 0.0F});

		for ( uint32_t level = 0; level < HeightfieldSurface::MaxMaskLevels; ++level )
		{
			const auto word = level < levelCount ? this->maskLevelWord(level) : std::array< float, 4 >{};

			words.insert(words.end(), word.cbegin(), word.cend());
		}

		return m_maskTexture;
	}

	void
	CDLODTerrainResource::writeUniforms (uint32_t frameIndex) const noexcept
	{
		HeightfieldSurface::Uniforms uniforms{};

		uniforms.grid = {m_cellSize, static_cast< float >(m_parameters.clipTexels), static_cast< float >(m_clipLevelCount), static_cast< float >(m_parameters.patchQuads)};
		uniforms.height = {m_heightRange, m_heightMinimum, ReliefLimits.geometryMinimum, ReliefLimits.parallaxMinimum};
		uniforms.textureCoordinates = m_textureCoordinates;
		for ( uint32_t level = 0; level < m_clipLevelCount; ++level )
		{
			*std::next(uniforms.levels.begin(), level) = this->clipLevelWord(level);
		}

		if ( m_parameters.maskCells != 0 )
		{
			const auto maskLevels = this->maskLevelCount();

			uniforms.masks = {m_cellSize * static_cast< float >(this->finestMaskCells()), static_cast< float >(this->maskTexelCount()), 1.0F, static_cast< float >(maskLevels)};

			for ( uint32_t level = 0; level < maskLevels; ++level )
			{
				*std::next(uniforms.maskLevels.begin(), level) = this->maskLevelWord(level);
			}
		}
		else
		{
			/* Nothing is read (z): a texel and a count which divide nothing by zero. */
			uniforms.masks = {1.0F, 1.0F, 0.0F, 1.0F};
		}

		for ( uint32_t level = 0; level < HeightfieldSurface::MaxLevelsOfDetail; ++level )
		{
			uniforms.levelsOfDetail[level] = {m_morphTable[level][0], m_morphTable[level][1], m_lodRanges[level], 0.0F};
		}

		if ( !m_uniformBuffer->writeData(MemoryRegion{&uniforms, sizeof(uniforms), static_cast< size_t >(m_uniformSectionSize * frameIndex)}) )
		{
			TraceError{ClassId} << "Unable to write the surface uniforms of '" << this->name() << "' !";
		}
	}

	bool
	CDLODTerrainResource::updateSurfaceVideoMemory (const Vector< 3, float > & lodViewPosition, uint32_t frameIndex) noexcept
	{
		if ( m_descriptorSets.empty() )
		{
			return false;
		}

		const auto start = std::chrono::steady_clock::now();

		frameIndex %= static_cast< uint32_t >(m_descriptorSets.size());
		m_currentFrameIndex = frameIndex;

		const auto half = static_cast< int64_t >(m_parameters.clipTexels / 2U);
		const auto texels = static_cast< int64_t >(m_parameters.clipTexels);
		const bool full = !m_surfaceUploaded;

		/* The masks first: their levels have centres of their own, which the uniforms written below read. */
		if ( !this->updateMaskClipmap(lodViewPosition, frameIndex, full) )
		{
			return false;
		}

		std::vector< uint16_t > stagingData;
		std::vector< VkBufferImageCopy > copies;
		std::vector< std::array< int32_t, 5 > > bakes;

		/* Each level follows the camera by whole strips: what entered its window is rewritten, the rest
		 * stays where it is (a lattice point never moves in the texture). */
		for ( uint32_t level = 0; level < m_clipLevelCount; ++level )
		{
			const auto center = this->levelCenterFor(level, lodViewPosition);
			const auto previous = m_levelCenters[level];

			if ( !full && center == previous )
			{
				continue;
			}

			std::vector< LatticeRect > rects;
			const auto deltaX = center[0] - previous[0];
			const auto deltaZ = center[1] - previous[1];

			if ( full || std::abs(deltaX) >= texels || std::abs(deltaZ) >= texels )
			{
				rects.push_back({.x0 = center[0] - half, .z0 = center[1] - half, .x1 = center[0] + half, .z1 = center[1] + half});
			}
			else
			{
				if ( deltaX > 0 )
				{
					rects.push_back({.x0 = previous[0] + half, .z0 = center[1] - half, .x1 = center[0] + half, .z1 = center[1] + half});
				}
				else if ( deltaX < 0 )
				{
					rects.push_back({.x0 = center[0] - half, .z0 = center[1] - half, .x1 = previous[0] - half, .z1 = center[1] + half});
				}

				if ( deltaZ > 0 )
				{
					rects.push_back({.x0 = center[0] - half, .z0 = previous[1] + half, .x1 = center[0] + half, .z1 = center[1] + half});
				}
				else if ( deltaZ < 0 )
				{
					rects.push_back({.x0 = center[0] - half, .z0 = center[1] - half, .x1 = center[0] + half, .z1 = previous[1] - half});
				}
			}

			this->stageLevelRects(level, rects, stagingData, copies, bakes);

			m_levelCenters[level] = center;
		}

		this->writeUniforms(frameIndex);

		if ( copies.empty() )
		{
			return true;
		}

		auto & renderer = this->serviceProvider().graphicsRenderer();
		const auto & device = renderer.device();
		const auto bytes = stagingData.size() * sizeof(uint16_t);
		auto & staging = m_stagingBuffers[frameIndex];

		/* This frame's staging buffer was last read by this frame index's previous cycle, which the
		 * in-flight fence already waited for. */
		if ( staging == nullptr || staging->bytes() < bytes )
		{
			staging = std::make_unique< Buffer >(device, 0, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true);
			staging->setIdentifier(ClassId, this->name(), "ClipmapStaging");
			staging->setMemoryFamily(Vulkan::MemoryFamily::Staging, ClassId);

			if ( !staging->createOnHardware() )
			{
				Tracer::error(ClassId, "Unable to create the clipmap staging buffer !");

				staging.reset();

				return false;
			}
		}

		if ( !staging->writeData(MemoryRegion{stagingData.data(), bytes}) )
		{
			Tracer::error(ClassId, "Unable to write the clipmap staging buffer !");

			return false;
		}

		const auto & commandBuffer = m_commandBuffers[frameIndex];

		if ( !commandBuffer->begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT) )
		{
			Tracer::error(ClassId, "Unable to begin the clipmap command buffer !");

			return false;
		}

		const auto handle = commandBuffer->handle();
		constexpr VkImageSubresourceRange allLevels{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, VK_REMAINING_ARRAY_LAYERS};
		constexpr VkPipelineStageFlags readers = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;

		/* 1. Heights to transfer. The barrier's first scope is EVERY earlier command of the graphics
		 * queue: the frames still in flight have finished reading the texels this frame rewrites. */
		{
			std::array< VkImageMemoryBarrier, 2 > barriers{};

			barriers[0].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
			barriers[0].srcAccessMask = full ? 0 : VK_ACCESS_SHADER_READ_BIT;
			barriers[0].dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
			barriers[0].oldLayout = full ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			barriers[0].newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
			barriers[0].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			barriers[0].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			barriers[0].image = m_heightImage->handle();
			barriers[0].subresourceRange = allLevels;

			/* The normals live in GENERAL: the bake writes them, the stages sample them. */
			barriers[1].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
			barriers[1].srcAccessMask = full ? 0 : VK_ACCESS_SHADER_READ_BIT;
			barriers[1].dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
			barriers[1].oldLayout = full ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_GENERAL;
			barriers[1].newLayout = VK_IMAGE_LAYOUT_GENERAL;
			barriers[1].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			barriers[1].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			barriers[1].image = m_normalImage->handle();
			barriers[1].subresourceRange = allLevels;

			vkCmdPipelineBarrier(handle, full ? static_cast< VkPipelineStageFlags >(VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT) : readers, VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, static_cast< uint32_t >(barriers.size()), barriers.data());
		}

		/* 2. The strips. */
		vkCmdCopyBufferToImage(handle, staging->handle(), m_heightImage->handle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, static_cast< uint32_t >(copies.size()), copies.data());

		/* 3. Heights readable by the bake and by the frame. */
		{
			VkImageMemoryBarrier barrier{};
			barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
			barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
			barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
			barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
			barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			barrier.image = m_heightImage->handle();
			barrier.subresourceRange = allLevels;

			vkCmdPipelineBarrier(handle, VK_PIPELINE_STAGE_TRANSFER_BIT, readers, 0, 0, nullptr, 0, nullptr, 1, &barrier);
		}

		/* 4. The normals of what changed. */
		{
			const auto descriptorSet = m_bakeDescriptorSet->handle();

			vkCmdBindPipeline(handle, VK_PIPELINE_BIND_POINT_COMPUTE, m_bakePipeline->handle());
			vkCmdBindDescriptorSets(handle, VK_PIPELINE_BIND_POINT_COMPUTE, m_bakePipelineLayout->handle(), 0, 1, &descriptorSet, 0, nullptr);

			for ( const auto & bake : bakes )
			{
				NormalBakeConstants constants{};
				constants.origin = {bake[0], bake[1]};
				constants.size = {bake[2], bake[3]};
				constants.layer = bake[4];
				constants.texelSize = m_cellSize * static_cast< float >(1U << static_cast< uint32_t >(bake[4]));
				constants.heightRange = m_heightRange;
				constants.texelCount = static_cast< int32_t >(texels);

				vkCmdPushConstants(handle, m_bakePipelineLayout->handle(), VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(constants), &constants);
				vkCmdDispatch(handle, (static_cast< uint32_t >(bake[2]) + 7U) / 8U, (static_cast< uint32_t >(bake[3]) + 7U) / 8U, 1);
			}
		}

		/* 5. Normals readable by the frame. */
		{
			VkImageMemoryBarrier barrier{};
			barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
			barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
			barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
			barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
			barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
			barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			barrier.image = m_normalImage->handle();
			barrier.subresourceRange = allLevels;

			vkCmdPipelineBarrier(handle, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, readers, 0, 0, nullptr, 0, nullptr, 1, &barrier);
		}

		if ( !commandBuffer->end() )
		{
			Tracer::error(ClassId, "Unable to end the clipmap command buffer !");

			return false;
		}

		/* No semaphore, no fence: queue order runs this before every pass of the frame, and the frame's
		 * own fence signal covers every command submitted to the queue before it. */
		if ( !renderer.graphicsQueue()->submit(*commandBuffer) )
		{
			Tracer::error(ClassId, "Unable to submit the clipmap update !");

			return false;
		}

		m_heightImage->setCurrentImageLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
		m_normalImage->setCurrentImageLayout(VK_IMAGE_LAYOUT_GENERAL);

		if ( full )
		{
			m_surfaceUploaded = true;

			TraceInfo{ClassId} <<
				"Terrain '" << this->name() << "': clipmap uploaded (" << (bytes / 1048576) << " MiB, " << copies.size() << " copies, " << bakes.size() << " bakes) in " <<
				std::chrono::duration_cast< std::chrono::microseconds >(std::chrono::steady_clock::now() - start).count() << " us.";

			/* The full upload's staging buffer is tens of megabytes: retired, the next strips allocate a small one. */
			renderer.deferredDestructor().retireObject(std::move(staging));
		}

		return true;
	}

	const DescriptorSet *
	CDLODTerrainResource::surfaceDescriptorSet () const noexcept
	{
		/* Nothing is sampled before the first upload: the draw skips the frame (the upload happens at the
		 * start of the first frame after creation). */
		if ( !m_surfaceUploaded || m_descriptorSets.empty() )
		{
			return nullptr;
		}

		return m_descriptorSets[m_currentFrameIndex].get();
	}

	void
	CDLODTerrainResource::planRayTracingProxy () noexcept
	{
		/* A BLAS has no level of detail of its own: the proxy is one fixed surface around the camera, at the finest step
		 * whose regular grid fits the budget (the full resolution of a 4 km window is 33.5 M triangles, and +2.5 GiB of
		 * VRAM, measured on the former adaptive grid). */
		auto & settings = this->serviceProvider().primaryServices().settings();
		const auto triangleBudget = std::max(2U, settings.getOrSetDefault< uint32_t >(GraphicsRayTracingTerrainBLASMaxTrianglesKey, DefaultGraphicsRayTracingTerrainBLASMaxTriangles));
		const auto proxyCells = std::min(m_cellCount, static_cast< uint32_t >(std::lround(m_parameters.rayTracingProxySize / m_cellSize)));

		uint32_t step = 1;

		while ( step < proxyCells && 2ULL * (proxyCells / step) * (proxyCells / step) > triangleBudget )
		{
			step *= 2;
		}

		m_rtProxyPlan = {};
		m_rtProxyPlan.cells = std::max(step, (proxyCells / step) * step);
		m_rtProxyPlan.step = step;
		m_rtProxyPlan.triangleBudget = triangleBudget;

		/* ⚠️ At a step above 1 the proxy is NOT the drawn surface: in a hollow its chord passes above the ground, and a
		 * short traced ray (contact shadows, ambient occlusion) born on the drawn ground starts INSIDE the proxy — dark
		 * patches in every hollow near the camera (docs/caution-points.md § CDLOD terrain, 2026-11-23). Hence a window
		 * of the terrain's own cells around the camera, reached through levels that halve the cells one at a time. */
		const auto radius = m_parameters.rayTracingProxyDetailRadius;

		if ( step == 1 || radius == 0.0F )
		{
			return;
		}

		if ( !std::isfinite(radius) || radius < 0.0F )
		{
			TraceWarning{ClassId} << "Terrain '" << this->name() << "': a ray-tracing proxy detail radius of " << radius << " m is no distance, the proxy keeps one step of " << step << " cells everywhere.";

			return;
		}

		/* The window's side: whole cells of the two levels around it (a multiple of 4), and narrow enough for the widest
		 * nested window, half the step times as wide, to take at most half of the proxy window. */
		const auto levels = static_cast< uint32_t >(std::countr_zero(step));
		const auto widest = ((m_rtProxyPlan.cells / step) / 4U) * 4U;
		const auto wantedCells = std::ceil((2.0F * radius) / m_cellSize);
		const auto detailCells = wantedCells >= static_cast< float >(widest) ? widest : std::min(widest, ((static_cast< uint32_t >(wantedCells) + 3U) / 4U) * 4U);

		if ( detailCells < 8U )
		{
			TraceWarning{ClassId} << "Terrain '" << this->name() << "': the ray-tracing proxy window (" << m_rtProxyPlan.cells << " cells at a step of " << step << ") is too small for a window of the terrain's own cells, the proxy keeps one step everywhere.";

			return;
		}

		if ( static_cast< float >(detailCells) < wantedCells )
		{
			TraceWarning{ClassId} << "Terrain '" << this->name() << "': a ray-tracing proxy detail radius of " << radius << " m does not fit the proxy window at a step of " << step << ", clamped to " << (static_cast< float >(detailCells) * m_cellSize * 0.5F) << " m.";
		}

		/* The count with the windows in the middle of the proxy window: against its border they take fewer triangles. */
		auto candidate = m_rtProxyPlan;

		candidate.detailCells = detailCells;
		candidate.detailLevels = levels;

		const auto middle = candidate.cells / 2U;
		const auto windows = layProxyWindows(candidate, {.x = middle, .z = middle});
		const auto counts = countNestedLattice(std::span< const NestedLatticeWindow >{windows.data(), windows.size()});

		if ( !counts.has_value() )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "': the windows of the ray-tracing proxy are refused, the proxy keeps one step of " << step << " cells everywhere !";

			return;
		}

		/* The step of the rest of the proxy is the budget's alone: the window never coarsens it. */
		if ( counts->triangleCount > triangleBudget )
		{
			TraceWarning{ClassId} <<
				"Terrain '" << this->name() << "': with a window of the terrain's own cells the ray-tracing proxy takes " << counts->triangleCount << " triangles, above the budget of " << triangleBudget <<
				" ('" << GraphicsRayTracingTerrainBLASMaxTrianglesKey << "'): the window is left out, the short traced rays see cells of " << (static_cast< float >(step) * m_cellSize) << " m.";

			return;
		}

		m_rtProxyPlan = candidate;

		/* The slack: the camera keeps the terrain's own cells around it over the window's half-side, less what it
		 * travels before a rebuild, less the two cells the window's centre is snapped by. */
		const auto halfSide = static_cast< float >(detailCells) * m_cellSize * 0.5F;
		const auto snapped = 2.0F * m_cellSize;
		const auto slack = m_parameters.rayTracingProxyDetailSlack;
		const auto longestSlack = std::max(snapped, (halfSide * 0.75F) - snapped);

		if ( !std::isfinite(slack) || slack < snapped || slack > longestSlack )
		{
			m_parameters.rayTracingProxyDetailSlack = std::isfinite(slack) ? std::clamp(slack, snapped, longestSlack) : std::clamp(halfSide * 0.5F, snapped, longestSlack);

			TraceWarning{ClassId} << "Terrain '" << this->name() << "': a ray-tracing proxy detail slack of " << slack << " m does not suit a window of " << halfSide << " m of half-side, set to " << m_parameters.rayTracingProxyDetailSlack << " m.";
		}

		/* What the short traced rays need of it, with the settings of this run (read, never written, here). */
		const auto exactRadius = halfSide - m_parameters.rayTracingProxyDetailSlack - snapped;
		const auto contactShadowsReach = settings.get< float >(GraphicsPPContactShadowsMaxDistanceKey, DefaultGraphicsPPContactShadowsMaxDistance) * Effects::Lighting::RTContactShadows::FadeRangeFactor;
		const auto ambientOcclusionReach = settings.get< float >(GraphicsPPAmbientOcclusionRTMaxDistanceKey, DefaultGraphicsPPAmbientOcclusionRTMaxDistance) * Effects::Lighting::RTAO::FadeRangeFactor;
		const auto reach = std::max(contactShadowsReach, ambientOcclusionReach);

		if ( !std::isfinite(reach) || reach > exactRadius )
		{
			TraceWarning{ClassId} <<
				"Terrain '" << this->name() << "': the traced contact shadows act up to " << contactShadowsReach << " m from the camera and the traced ambient occlusion up to " << ambientOcclusionReach <<
				" m, but the ray-tracing proxy only keeps the drawn surface within " << exactRadius << " m: beyond, hollows may darken. Raise CDLODTerrainParameters::rayTracingProxyDetailRadius.";
		}
	}

	Vector< 2, float >
	CDLODTerrainResource::rayTracingProxyDetailCenter (const RayTracingProxyPlace & place) const noexcept
	{
		const auto & plan = m_rtProxyPlan;

		if ( plan.detailLevels == 0 )
		{
			return place.center;
		}

		/* The proxy window's first point: Grid::subGrid() centres the window on a cell corner, half its cells before. */
		const auto halfCells = plan.cells / 2U;
		const auto halfWindow = static_cast< float >(halfCells) * m_cellSize;
		const Vector< 2, float > origin{place.center[X] - halfWindow, place.center[Y] - halfWindow};
		const Vector< 2, float > offset{(place.camera[X] - origin[X]) / m_cellSize, (place.camera[Y] - origin[Y]) / m_cellSize};
		const auto windows = layProxyWindows(plan, proxyCellOf(offset, plan.cells));
		const auto & finest = *windows.cbegin();
		const auto halfSide = finest.cells / 2U;

		return {
			origin[X] + (static_cast< float >(finest.firstX + halfSide) * m_cellSize),
			origin[Y] + (static_cast< float >(finest.firstY + halfSide) * m_cellSize)
		};
	}

	bool
	CDLODTerrainResource::generateRayTracingProxy (const RayTracingProxyPlace & place, PendingRayTracingProxy & proxy) const noexcept
	{
		const auto start = std::chrono::steady_clock::now();
		const auto & plan = m_rtProxyPlan;

		/* The proxy window at the terrain's own cells: every level of the proxy takes its points from it. */
		const auto window = m_source->subGrid(place.center, plan.cells);

		if ( !window.isValid() )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "': unable to cut the ray-tracing proxy window !";

			return false;
		}

		/* The windows, in the cells of the proxy's finest level, around where the camera stands in the window. */
		const auto origin = window.position(0U);
		const Vector< 2, float > offset{(place.camera[X] - origin[X]) / m_cellSize, (place.camera[Y] - origin[Z]) / m_cellSize};
		const auto windows = layProxyWindows(plan, proxyCellOf(offset, plan.cells));

		NestedLatticeMesh lattice;

		if ( !buildNestedLattice(std::span< const NestedLatticeWindow >{windows.data(), windows.size()}, lattice) )
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "': unable to lay the ray-tracing proxy out !";

			return false;
		}

		/* One grid per level: the window's points, one out of `finestStep << level` per axis — point samples, so a
		 * node keeps its position, its height and its texture coordinates whatever the level (Grid::coarsened()). The
		 * level at the terrain's own cells is the window itself. */
		const auto finestStep = plan.detailLevels > 0 ? 1U : plan.step;
		std::vector< Grid< float > > coarsenedWindows;

		coarsenedWindows.reserve(windows.size());

		for ( uint32_t level = finestStep > 1 ? 0U : 1U; level < windows.size(); ++level )
		{
			if ( !coarsenedWindows.emplace_back(window.coarsened(finestStep << level)).isValid() )
			{
				TraceError{ClassId} << "Terrain '" << this->name() << "': unable to cut the ray-tracing proxy window at a step of " << (finestStep << level) << " !";

				return false;
			}
		}

		/* Position, tangent, binormal, normal, UV: the layout of RayTracingProxyFlags, read by the hit shaders. */
		const auto elementCount = getElementCountFromFlags(RayTracingProxyFlags);
		std::vector< float > attributes;

		attributes.reserve(lattice.vertices.size() * elementCount);

		for ( const auto & vertex : lattice.vertices )
		{
			const auto & grid = (finestStep == 1 && vertex.level == 0) ? window : coarsenedWindows[vertex.level - (finestStep == 1 ? 1U : 0U)];
			const auto & levelWindow = windows[vertex.level];
			const auto index = grid.index((levelWindow.firstX >> vertex.level) + vertex.x, (levelWindow.firstY >> vertex.level) + vertex.y);
			const auto position = grid.position(index);
			const auto normal = grid.normal(index, position);
			const auto tangent = grid.tangent(index, position, grid.textureCoordinates3D(index));
			const auto binormal = Vector< 3, float >::crossProduct(normal, tangent);
			const auto uv = grid.textureCoordinates2D(index);
			/* Under the deepest hollow the detail window draws, along the same normal: a ray never starts below. */
			const auto traced = position - (normal * place.reliefDepth);

			attributes.insert(attributes.end(), {
				traced[X], traced[Y], traced[Z],
				tangent[X], tangent[Y], tangent[Z],
				binormal[X], binormal[Y], binormal[Z],
				normal[X], normal[Y], normal[Z],
				uv[X], uv[Y]
			});
		}

		/* ⚠️ The lattice cuts every plain cell along the DRAWN patch's diagonal, (x, z)-(x + 1, z + 1) (see the patch
		 * index buffer): the traced surface must be the rasterized one. Split along the other diagonal, the two
		 * surfaces part by |(h00 + h11) - (h10 + h01)| / 2 at every cell centre — metres on a rough relief — and the RT
		 * effects, whose rays then start BELOW the proxy, blacken the triangles where the drawn surface sinks under it
		 * (docs/caution-points.md § CDLOD terrain, 2026-09-27). Same winding as before. */
		const auto pointCount = static_cast< uint32_t >(lattice.vertices.size());
		auto & transferManager = this->serviceProvider().graphicsRenderer().transferManager();

		proxy.vertexBufferObject = std::make_unique< VertexBufferObject >(transferManager.device(), pointCount, elementCount, false);
		proxy.vertexBufferObject->setIdentifier(ClassId, this->name(), "RT_ProxyVertexBufferObject");
		proxy.indexBufferObject = std::make_unique< IndexBufferObject >(transferManager.device(), static_cast< uint32_t >(lattice.indices.size()));
		proxy.indexBufferObject->setIdentifier(ClassId, this->name(), "RT_ProxyIndexBufferObject");

		if (
			!proxy.vertexBufferObject->createOnHardware() || !proxy.vertexBufferObject->transferData(transferManager, attributes) ||
			!proxy.indexBufferObject->createOnHardware() || !proxy.indexBufferObject->transferData(transferManager, lattice.indices)
		)
		{
			TraceError{ClassId} << "Terrain '" << this->name() << "': unable to upload the ray-tracing proxy !";

			proxy.vertexBufferObject.reset();
			proxy.indexBufferObject.reset();

			return false;
		}

		TraceInfo trace{ClassId};

		trace <<
			"Terrain '" << this->name() << "': ray-tracing proxy of " << (window.squaredSize()) << " m around (" << place.center[X] << ", " << place.center[Y] << "), step " << plan.step <<
			" (" << (lattice.indices.size() / 3) << " triangles, budget " << plan.triangleBudget << ")";

		if ( plan.detailLevels > 0 )
		{
			const auto & finest = *windows.cbegin();
			const auto halfSide = finest.cells / 2U;

			trace <<
				", the terrain's own cells within " << (static_cast< float >(halfSide) * m_cellSize) << " m of (" <<
				(origin[X] + (static_cast< float >(finest.firstX + halfSide) * m_cellSize)) << ", " <<
				(origin[Z] + (static_cast< float >(finest.firstY + halfSide) * m_cellSize)) << ") through " << plan.detailLevels << " nested window(s)";
		}

		if ( place.reliefDepth > 0.0F )
		{
			trace << ", " << (place.reliefDepth * 1000.0F) << " mm under the terrain for its relief";
		}

		trace << ", built in " << std::chrono::duration_cast< std::chrono::milliseconds >(std::chrono::steady_clock::now() - start).count() << " ms.";

		return true;
	}

	void
	CDLODTerrainResource::updateRayTracingProxy (const Vector< 3, float > & worldPosition) noexcept
	{
		/* Logic thread. One proxy in flight at a time. */
		if ( m_source == nullptr || !this->isCreated() || m_rtProxyUpdating.load(std::memory_order_acquire) )
		{
			return;
		}

		const Vector< 2, float > camera{worldPosition[X], worldPosition[Z]};

		/* A position that is no place moves nothing. */
		if ( !std::isfinite(camera[X]) || !std::isfinite(camera[Y]) )
		{
			return;
		}

		const auto half = m_parameters.rayTracingProxySize * 0.5F;
		const auto margin = std::min(m_parameters.rayTracingProxyMargin, half * 0.75F);
		auto wanted = m_rtProxyCenter;
		/* The first proxy is built before the material, and its relief, are known. */
		auto moves = m_rtProxyReliefDepth != m_reliefDepth;

		if ( Vector< 2, float >::distance(m_rtProxyCenter, camera) > half - margin )
		{
			/* Where the proxy CAN go (snapped and clamped like the extraction): against the grid border the
			 * camera stays past the threshold for ever, and only a real move is worth a rebuild. */
			const auto candidate = m_source->subGridCenter(camera, m_rtProxyPlan.cells);

			if ( Vector< 2, float >::distance(candidate, m_rtProxyCenter) > half - margin )
			{
				wanted = candidate;
				moves = true;
			}
		}

		/* The window of the terrain's own cells follows the camera INSIDE the proxy window, by the same rule: the
		 * window it would get against the one it has, never the camera against a threshold — against the proxy
		 * window's border the wanted window stops moving, and so do the rebuilds. */
		const RayTracingProxyPlace place{.center = wanted, .camera = camera, .reliefDepth = m_reliefDepth};
		auto wantedDetail = m_rtProxyDetailCenter;

		if ( m_rtProxyPlan.detailLevels > 0 )
		{
			wantedDetail = this->rayTracingProxyDetailCenter(place);

			if ( Vector< 2, float >::distance(wantedDetail, m_rtProxyDetailCenter) > m_parameters.rayTracingProxyDetailSlack )
			{
				moves = true;
			}
		}

		if ( !moves )
		{
			return;
		}

		m_rtProxyUpdating.store(true, std::memory_order_release);
		m_rtProxyCenter = wanted;
		m_rtProxyDetailCenter = wantedDetail;
		m_rtProxyReliefDepth = place.reliefDepth;

		/* NOTE: The job holds the terrain (`self`) and hands it to the renderer; the resource provider OWNS it (Ave
		 * Robustus II): its stop waits for it before the renderer goes (Core::terminate()). A job stopped before it
		 * starts never runs. */
		const auto enqueued = this->serviceProvider().submitResourceJob([self = std::static_pointer_cast< CDLODTerrainResource >(this->shared_from_this()), place] (const std::stop_token & stopToken) {
			if ( stopToken.stop_requested() )
			{
				self->m_rtProxyUpdating.store(false, std::memory_order_release);

				return;
			}

			PendingRayTracingProxy proxy;

			if ( !self->generateRayTracingProxy(place, proxy) )
			{
				self->m_rtProxyUpdating.store(false, std::memory_order_release);

				return;
			}

			{
				const Base::MutexLock lock{self->m_pendingAccess};

				self->m_pendingProxy = std::move(proxy);
				self->m_hasPendingProxy = true;
			}

			self->serviceProvider().graphicsRenderer().requestGeometryVideoMemoryUpdate(std::static_pointer_cast< Interface >(self));
		});

		if ( !enqueued )
		{
			TraceError{ClassId} << "Unable to hand the ray-tracing proxy of '" << this->name() << "' to the thread pool !";

			m_rtProxyUpdating.store(false, std::memory_order_release);
		}
	}

	bool
	CDLODTerrainResource::updateVideoMemory () noexcept
	{
		/* Render thread, behind the frame fence: the ONE place the traced buffers may change. */
		PendingRayTracingProxy proxy;

		{
			const Base::MutexLock lock{m_pendingAccess};

			if ( !m_hasPendingProxy )
			{
				return true;
			}

			proxy = std::move(m_pendingProxy);
			m_hasPendingProxy = false;
		}

		/* The previous proxy may still be read by a frame in flight (BLAS, hit shading): retired. */
		auto & deferredDestructor = this->serviceProvider().graphicsRenderer().deferredDestructor();

		deferredDestructor.retireObject(std::move(m_rtVertexBufferObject));
		deferredDestructor.retireObject(std::move(m_rtIndexBufferObjectProxy));

		m_rtVertexBufferObject = std::move(proxy.vertexBufferObject);
		m_rtIndexBufferObjectProxy = std::move(proxy.indexBufferObject);

		m_rtProxyUpdating.store(false, std::memory_order_release);

		/* ⚠️ LAST: the flag is what hands the new proxy to the frame path that rebuilds the BLAS
		 * (Scenes::SceneMetaData::rebuild()). */
		this->markAccelerationStructureStale();

		return true;
	}

	void
	CDLODTerrainResource::destroyFromHardware (bool clearLocalData) noexcept
	{
		{
			const Base::MutexLock lock{m_pendingAccess};

			m_pendingProxy = {};
			m_hasPendingProxy = false;
		}

		m_rtProxyUpdating.store(false, std::memory_order_release);

		/* NOTE: The clipmap update is submitted every frame (Renderer::updateSurfaceGeometries()) and the surface is drawn
		 * and ray traced by the frames in flight, with no fence of its own: its GPU objects are RETIRED, destroyed once
		 * those frames are done, never freed here (the same defect as the ocean's, item
		 * scene-destroyed-outside-manager-without-gpu-drain). FIFO order: children before the pools they come from. */
		auto & deferredDestructor = this->serviceProvider().graphicsRenderer().deferredDestructor();

		const auto retireAll = [&deferredDestructor] (auto & objects) {
			for ( auto & object : objects )
			{
				deferredDestructor.retireObject(std::move(object));
			}

			objects.clear();
		};

		retireAll(m_stagingBuffers);
		retireAll(m_commandBuffers);
		retireAll(m_maskStagingBuffers);
		retireAll(m_maskCommandBuffers);
		deferredDestructor.retireObject(std::move(m_commandPool));
		deferredDestructor.retireObject(std::move(m_bakeDescriptorSet));
		deferredDestructor.retireObject(std::move(m_bakePipeline));
		deferredDestructor.retireObject(std::move(m_bakePipelineLayout));
		deferredDestructor.retireObject(std::move(m_bakeSetLayout));
		retireAll(m_descriptorSets);
		deferredDestructor.retireObject(std::move(m_descriptorPool));
		deferredDestructor.retireObject(std::move(m_uniformBuffer));
		/* NOTE: A table of textures may still hold the adapter: it shares the three objects retired below, which live
		 * until both are gone. */
		m_maskTexture.reset();
		deferredDestructor.retireObject(std::move(m_sampler));
		deferredDestructor.retireObject(std::move(m_maskView));
		deferredDestructor.retireObject(std::move(m_maskImage));
		deferredDestructor.retireObject(std::move(m_normalView));
		deferredDestructor.retireObject(std::move(m_normalImage));
		deferredDestructor.retireObject(std::move(m_heightView));
		deferredDestructor.retireObject(std::move(m_heightImage));
		deferredDestructor.retireObject(std::move(m_rtVertexBufferObject));
		deferredDestructor.retireObject(std::move(m_rtIndexBufferObjectProxy));
		deferredDestructor.retireObject(std::move(m_indexBufferObject));
		deferredDestructor.retireObject(std::move(m_vertexBufferObject));
		m_selection.clear();
		m_surfaceUploaded = false;
		m_patchIndexCount = 0;

		if ( clearLocalData )
		{
			m_source.reset();
			m_pyramid.clear();
			m_nodeHeightRanges.clear();
		}
	}
}
