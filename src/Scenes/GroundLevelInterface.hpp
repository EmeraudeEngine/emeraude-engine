/*
 * src/Scenes/GroundLevelInterface.hpp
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
#include <cstddef> // IWYU pragma: keep (std::size_t: <cstdint> provides it with libstdc++ only)
#include <cstdint>
#include <memory>
#include <optional>

/* Local inclusions for usages. */
#include "Graphics/Geometry/MaskStroke.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Space3D/Triangle.hpp"
#include "Math/Vector.hpp"

/* Forward declarations. */
namespace EmEn::Graphics::Geometry
{
	class HeightfieldMasks;
	struct LODView;
}

namespace EmEn::Graphics::Renderable
{
	class Abstract;
}

namespace EmEn::Physics
{
	class TriangleSurroundingsInterface;
}

namespace EmEn::Scenes
{
	/**
	 * @brief Receives the ground triangles of a region (GroundLevelInterface::visitTriangles()).
	 */
	class EMEN_API GroundTriangleVisitor
	{
		public:

			/**
			 * @brief Destructs the visitor.
			 */
			virtual ~GroundTriangleVisitor () = default;

			/**
			 * @brief Receives one triangle.
			 * @param triangle A reference to the triangle in world space, its winding normal pointing UP.
			 * @param featureId An identifier of the triangle, stable while the ground does not change (its cell and half),
			 * for the contact manifolds' feature ids.
			 * @param surroundings A reference to what surrounds that triangle on the ground (its active edges, its
			 * neighbours): what the judgement of a contact normal reads (NarrowPhase::generateGround()). Valid during
			 * the call only.
			 */
			virtual void onTriangle (const Base::Math::Space3D::Triangle< float > & triangle, uint32_t featureId, const Physics::TriangleSurroundingsInterface & surroundings) noexcept = 0;

		protected:

			/**
			 * @brief Constructs a visitor.
			 */
			GroundTriangleVisitor () noexcept = default;

			GroundTriangleVisitor (const GroundTriangleVisitor & copy) noexcept = default;
			GroundTriangleVisitor (GroundTriangleVisitor && copy) noexcept = default;
			GroundTriangleVisitor & operator= (const GroundTriangleVisitor & copy) noexcept = default;
			GroundTriangleVisitor & operator= (GroundTriangleVisitor && copy) noexcept = default;
	};

	/**
	 * @brief Interface to define a physical and visible floor in a scene.
	 */
	class EMEN_API GroundLevelInterface
	{
		public:

			/**
			 * @brief Destructs the ground interface.
			 */
			virtual ~GroundLevelInterface () = default;

			/**
			 * @brief Returns this ground as a renderable, if it is drawn.
			 * @note Replaces the cross-cast to Graphics::Renderable::Abstract (the cascade builds without RTTI): a ground
			 * that is a renderable overrides both forms and returns itself. To share the ground's ownership, build the
			 * renderable's std::shared_ptr with the aliasing constructor on the ground's own pointer.
			 * @return Graphics::Renderable::Abstract * nullptr when the ground is not drawn.
			 */
			[[nodiscard]]
			virtual
			Graphics::Renderable::Abstract *
			asRenderable () noexcept
			{
				return nullptr;
			}

			/**
			 * @copydoc asRenderable()
			 * @return const Graphics::Renderable::Abstract * nullptr when the ground is not drawn.
			 */
			[[nodiscard]]
			virtual
			const Graphics::Renderable::Abstract *
			asRenderable () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Copy constructor (deleted: a polymorphic interface, copying would slice).
			 * @param copy A reference to the copied instance.
			 */
			GroundLevelInterface (const GroundLevelInterface & copy) noexcept = delete;

			/**
			 * @brief Move constructor (deleted: a polymorphic interface).
			 * @param copy A reference to the copied instance.
			 */
			GroundLevelInterface (GroundLevelInterface && copy) noexcept = delete;

			/**
			 * @brief Copy assignment (deleted: a polymorphic interface).
			 * @param copy A reference to the copied instance.
			 * @return GroundLevelInterface &
			 */
			GroundLevelInterface & operator= (const GroundLevelInterface & copy) noexcept = delete;

			/**
			 * @brief Move assignment (deleted: a polymorphic interface).
			 * @param copy A reference to the copied instance.
			 * @return GroundLevelInterface &
			 */
			GroundLevelInterface & operator= (GroundLevelInterface && copy) noexcept = delete;

			/**
			 * @brief Returns the ground level under the given position.
			 * @param worldPosition An absolute position.
			 * @return float
			 */
			[[nodiscard]]
			virtual float getLevelAt (const Base::Math::Vector< 3, float > & worldPosition) const noexcept = 0;

			/**
			 * @brief Visits the ground triangles under a world region — the RENDERED surface, what the physics collides
			 * with (physics overhaul P2, docs/physics-overhaul.md § 1.6).
			 * @note Only the region's X and Z extents select the cells; nothing is visited outside the ground.
			 * @note ⚠️ Not the surface getLevelAt() answers: that one interpolates a cell bilinearly, the triangles split it
			 * along its rendered diagonal.
			 * @param worldRegion A reference to the region (a body's world AABB).
			 * @param visitor A reference to the visitor, called once per triangle.
			 * @return size_t The number of triangles visited.
			 */
			[[nodiscard]]
			virtual size_t visitTriangles (const Base::Math::Space3D::AACuboid< float > & worldRegion, GroundTriangleVisitor & visitor) const noexcept = 0;

			/**
			 * @brief Returns a position where Y is completed by the level at X,Z position.
			 * @param positionX The X coordinates.
			 * @param positionZ The Z coordinates.
			 * @param deltaY A difference value to add to the Y component. Default 0.0F.
			 * @return Vector< 3, float >
			 */
			[[nodiscard]]
			virtual Base::Math::Vector< 3, float > getLevelAt (float positionX, float positionZ, float deltaY) const noexcept = 0;

			/**
			 * @brief Returns the normal vector under the given position.
			 * @param worldPosition An absolute position.
			 * @return Vector< 3, float >
			 */
			[[nodiscard]]
			virtual Base::Math::Vector< 3, float > getNormalAt (const Base::Math::Vector< 3, float > & worldPosition) const noexcept = 0;

			/**
			 * @brief Updates the ground visibility from the camera position.
			 * @note This is not frustum-culling, but help the ground to know where the point of view is located.
			 */
			virtual void updateVisibility (const Base::Math::Vector< 3, float > & worldPosition) noexcept = 0;

			/**
			 * @brief Returns a renderable the scene draws BESIDE the ground, or null.
			 * @note A terrain's DETAIL WINDOW (Renderable::TerrainResource): a mesh-shading surface around the camera
			 * where the CDLOD leaves a hole (engine item mesh-shading-surface-on-heightfield). The scene registers it
			 * as a scene visual next to the ground, lit, out of the ray-tracing lists.
			 * @return std::shared_ptr< Graphics::Renderable::Abstract >
			 */
			[[nodiscard]]
			virtual
			std::shared_ptr< Graphics::Renderable::Abstract >
			detailRenderable () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns how far from a view the ground's own renderable starts being drawn, in metres.
			 * @note RENDER thread. 0 for a ground drawn right under the camera, the default. A terrain whose detail window
			 * is drawn by its companion (detailRenderable()) starts at the edge of that window: the scene sorts the ground
			 * at this distance, so that the window, which is nearer, is always drawn before the ground it hides. A lower
			 * bound, never above the true distance.
			 * @param view The view of the pass.
			 * @return float Never negative.
			 */
			[[nodiscard]]
			virtual
			float
			nearestDrawnDistance ([[maybe_unused]] const Graphics::Geometry::LODView & view) const noexcept
			{
				return 0.0F;
			}

			/**
			 * @brief Returns the cells a side of the masks the ground carries: four values from 0 to 1 at every point
			 * of that lattice, which the material drawn on it reads (a layered material's painted layers).
			 * @note Any thread. What setMasks() asks of the masks it is given.
			 * @return uint32_t 0 for a ground without masks (the default); a terrain loaded with masks answers theirs
			 * (Graphics::Geometry::CDLODTerrainParameters::maskCells).
			 */
			[[nodiscard]]
			virtual
			uint32_t
			maskCellCount () const noexcept
			{
				return 0;
			}

			/**
			 * @brief Returns the levels finer than maskCellCount() the masks of the ground have: the brush paints the
			 * finest one, whose spacing is that of maskCellCount() halved as many times
			 * (Graphics::Geometry::HeightfieldMasks::fineLevels()).
			 * @note Any thread. What setMasks() asks of the masks it is given, with maskCellCount().
			 * @return uint32_t 0 for a ground without masks, or whose masks have one spacing (the default); a terrain
			 * answers Graphics::Geometry::CDLODTerrainParameters::maskFineLevels.
			 */
			[[nodiscard]]
			virtual
			uint32_t
			maskFineLevels () const noexcept
			{
				return 0;
			}

			/**
			 * @brief Returns whether the ground carries painted masks (maskCellCount() above 0).
			 * @note Any thread.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			takesMasks () const noexcept
			{
				return this->maskCellCount() != 0;
			}

			/**
			 * @brief Returns the masks of the ground as they are now.
			 * @note Any thread. They are never written: a stroke (paintMasks()) gives the ground others, and whoever
			 * holds these keeps reading them as they were.
			 * @return std::shared_ptr< const Graphics::Geometry::HeightfieldMasks > Null for a ground without masks, and
			 * for one which was given none yet.
			 */
			[[nodiscard]]
			virtual
			std::shared_ptr< const Graphics::Geometry::HeightfieldMasks >
			masks () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Gives the ground its masks, or other ones.
			 * @note Any thread.
			 * @param masks The masks, their pyramid built; null takes them away.
			 * @return bool False for a ground without masks (the default), and when the ground refuses these.
			 */
			[[nodiscard]]
			virtual
			bool
			setMasks ([[maybe_unused]] const std::shared_ptr< const Graphics::Geometry::HeightfieldMasks > & masks) noexcept
			{
				return false;
			}

			/**
			 * @brief Paints a dab or a stroke of a round brush in a mask of the ground, in place.
			 * @note Any thread; two strokes follow each other.
			 * @param stroke The stroke, in metres of the world.
			 * @return std::optional< Graphics::Geometry::MaskPaint > What changed; nothing for a ground without masks
			 * (the default).
			 */
			[[nodiscard]]
			virtual
			std::optional< Graphics::Geometry::MaskPaint >
			paintMasks ([[maybe_unused]] const Graphics::Geometry::MaskStroke & stroke) noexcept
			{
				return std::nullopt;
			}

			/**
			 * @brief Returns the four masks of the ground at a place, from 0 to 1.
			 * @note Any thread.
			 * @param positionX The world X of the place, in metres.
			 * @param positionZ The world Z of the place.
			 * @return Base::Math::Vector< 4, float > Zeros for a ground without masks (the default).
			 */
			[[nodiscard]]
			virtual
			Base::Math::Vector< 4, float >
			masksAt ([[maybe_unused]] float positionX, [[maybe_unused]] float positionZ) const noexcept
			{
				return {};
			}

			/**
			 * @brief Returns the bytes of masks sent to the graphics card since the ground was loaded: a statistic,
			 * which tells what a stroke cost.
			 * @note Any thread.
			 * @return uint64_t 0 for a ground without masks (the default).
			 */
			[[nodiscard]]
			virtual
			uint64_t
			maskUploadedBytes () const noexcept
			{
				return 0;
			}

		protected:

			/**
			 * @brief Constructs a ground interface.
			 */
			GroundLevelInterface () noexcept = default;
	};
}
