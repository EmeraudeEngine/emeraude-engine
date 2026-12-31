/*
 * src/Graphics/Renderable/Abstract.hpp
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
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>

/* Local inclusions for inheritances. */
#include "Resources/ResourceTrait.hpp"

/* Local inclusions for usages. */
#include "Graphics/Geometry/Interface.hpp" // IWYU pragma: export (geometry(): the renderable interface hands its geometry to every consumer)
#include "Graphics/Material/Interface.hpp" // IWYU pragma: export (material(): the renderable interface hands its materials to every consumer)
#include "Graphics/RasterizationOptions.hpp" // IWYU pragma: export (layerRasterizationOptions(), and every renderable stores one by value)
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "Math/Vector.hpp"
#include "ProgramCacheKey.hpp"
#include "SharedMutex.hpp"
#include "ThreadSafety.hpp"
#include "Vulkan/CacheIdentity.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics
	{
		namespace RenderTarget
		{
			class Abstract;
		}
	}

	namespace Saphir
	{
		class Program;
	}
}

namespace EmEn::Graphics::Renderable
{
	class SkeletalDataTrait;

	/** @brief Renderable interface flag bits. */
	// NOLINTNEXTLINE(performance-enum-size): designed for growth — uint32_t reserves bit headroom for future flag additions.
	enum EMEN_API RenderableFlagBits : uint32_t
	{
		None = 0U,
		/* NOTE: This word is the resource's own (Resources::ResourceTrait): a renderable's bits say what its TYPE is,
		 * are given to the CONSTRUCTOR and never written afterwards — a component built on a renderable still loading
		 * reads them (isSprite() decides the layout of its instance buffer). What a load or a creation function
		 * declares is NOT a bit here: it is a member of its own, written before the renderable is published and read
		 * after (isUprightSprite(), hasVegetationWind()); "ready for instantiation" is an atomic
		 * (isReadyForInstantiation()). The bits 0, 1, 3 and 4 held such states: free. */
		/** @brief This flag tells the system this renderable uses a single quad which should always face the camera. */
		IsSprite = 1U << 2
	};

	/**
	 * @brief Defines a contract to render an object in the 3D world.
	 * @note This holds only what to draw.
	 * @extends EmEn::Resources::ResourceTrait Every renderable is a resource.
	 */
	class EMEN_API Abstract : public Resources::ResourceTrait
	{
		public:

			static constexpr Base::Math::Space3D::AACuboid< float > NullBoundingBox{};
			static constexpr Base::Math::Space3D::Sphere< float > NullBoundingSphere{};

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
			 * @return Interface &
			 */
			Abstract & operator= (const Abstract & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return Interface &
			 */
			Abstract & operator= (Abstract && copy) noexcept = delete;

			/**
			 * @brief Destructs the renderable object.
			 * @note Defined out of line on purpose: it is the class's key function, so its vtable and typeinfo live in
			 * the engine only (one typeinfo for the dynamic casts to Renderable::Abstract, docs/caution-points.md).
			 */
			~Abstract () override;

			/**
			 * @brief Returns the identity of this renderable for the key of a cache that outlives it (the renderer's
			 * programs): two renderables can carry the same name, at once or one after the other.
			 * @note It stands for everything fixed by the load: the geometry, the materials, the rasterization options.
			 * @return uint64_t
			 */
			[[nodiscard]]
			uint64_t
			cacheIdentity () const noexcept
			{
				return m_cacheIdentity.value();
			}

			/**
			 * @brief Sets the uniform scale of the renderable.
			 * @param value The uniform scale factor.
			 */
			void
			setUniformScale (float value) noexcept
			{
				m_uniformScale = std::abs(value);
			}

			/**
			 * @brief Returns the size scale factor for the renderable.
			 * @note By default, returns 1.0F (no scaling). Derived classes can override.
			 * @return float
			 */
			[[nodiscard]]
			float
			uniformScale () const noexcept
			{
				return m_uniformScale;
			}

			/**
			 * @brief Returns whether the renderable is ready to prepare an instance on GPU for rendering.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isReadyForInstantiation () const noexcept
			{
				/* NOTE: Any thread. Acquire: whoever reads true sees everything the loading thread built before it. */
				return m_readyForInstantiation.load(std::memory_order_acquire);
			}

			/**
			 * @brief Declares the renderable as vegetation swaying in the wind.
			 * @warning ⚠️ The geometry must carry VERTEX COLOURS, and they must mean what the tree
			 * skinner writes: R trunk bending weight, G branch bending weight (cumulative from the trunk,
			 * continuous across junctions), B limb phase (shared by a first-order branch and all it carries),
			 * A baked occlusion. Setting this on a mesh whose colours mean anything else displaces it
			 * by nonsense.
			 * @note A property of the OBJECT, not of its materials — the same bark material stays still on a palm asset
			 * and sways on a generated tree.
			 * @pre Called by whoever CREATES the renderable, before it is published: inside its creation function (the one
			 * given to Resources::Container::getOrCreateResource()), before its load. Never on a renderable a scene may
			 * already draw: the rendering thread reads it when it generates the programs.
			 * @param state The state.
			 */
			void
			enableVegetationWind (bool state) noexcept
			{
				m_vegetationWind = state;
			}

			/**
			 * @brief Returns whether the renderable sways in the wind.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasVegetationWind () const noexcept
			{
				return m_vegetationWind;
			}

			/**
			 * @brief Declares which layer holds the leaf cards: that layer's programs add the flutter (weighted by the
			 * card V). A tree's is Base::VertexFactory::TreeMesh::LeafGroup.
			 * @pre As enableVegetationWind(): by the creator, before the renderable is published.
			 * @param layerIndex The layer index, or NoFoliageLayer.
			 */
			void
			setVegetationFoliageLayer (uint32_t layerIndex) noexcept
			{
				m_vegetationFoliageLayer = layerIndex;
			}

			/**
			 * @brief Returns whether a layer holds the leaf cards of a swaying renderable.
			 * @param layerIndex The layer index.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isVegetationFoliageLayer (uint32_t layerIndex) const noexcept
			{
				return this->hasVegetationWind() && m_vegetationFoliageLayer == layerIndex;
			}

			/** @brief The value of setVegetationFoliageLayer() for "no foliage layer". */
			static constexpr uint32_t NoFoliageLayer{0xFFFFFFFFU};

			/**
			 * @brief Returns whether the renderable is a sprite to differentiate it from a regular 3D mesh.
			 * @note This mainly means the renderable should always face the camera by providing a model matrix without initial rotation.
			 * @note A property of the TYPE, given to the constructor: true from the construction on, whatever the state of
			 * the load.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isSprite () const noexcept
			{
				return this->isFlagEnabled(IsSprite);
			}

			/**
			 * @brief Returns whether this sprite is an UPRIGHT billboard: it faces the camera around the world's vertical
			 * (+Y) ONLY, for what stands on the ground (a flame, a figure). Otherwise a sprite faces the camera fully and,
			 * anchored at its foot, leans back as the camera rises.
			 * @note Declared by the sprite's manifest ("Billboard": "Upright"), so known once it is loaded: meaningful on a
			 * renderable ready for instantiation only.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isUprightSprite () const noexcept
			{
				return m_uprightBillboard;
			}

			/**
			 * @brief Finds a cached program for the given render target and configuration.
			 * @param renderTarget A reference to the render target.
			 * @param key The program cache key.
			 * @return std::shared_ptr< Saphir::Program > The cached program, or nullptr if not found.
			 */
			[[nodiscard]]
			std::shared_ptr< Saphir::Program > findCachedProgram (const std::shared_ptr< const RenderTarget::Abstract > & renderTarget, const ProgramCacheKey & key) const noexcept;

			/**
			 * @brief Caches a program for the given render target and configuration.
			 * @param renderTarget A reference to the render target.
			 * @param key The program cache key.
			 * @param program The program to cache.
			 */
			void cacheProgram (const std::shared_ptr< const RenderTarget::Abstract > & renderTarget, const ProgramCacheKey & key, const std::shared_ptr< Saphir::Program > & program) const noexcept;

			/**
			 * @brief Clears all cached programs for a specific render target.
			 * @param renderTarget A reference to the render target.
			 */
			void clearProgramCache (const std::shared_ptr< const RenderTarget::Abstract > & renderTarget) const noexcept;

			/**
			 * @brief Clears all cached programs for all render targets.
			 */
			void clearAllProgramCaches () const noexcept;

			/**
			 * @brief Checks if a render target has any cached programs.
			 * @param renderTarget A reference to the render target.
			 * @return bool
			 */
			[[nodiscard]]
			bool hasAnyCachedPrograms (const std::shared_ptr< const RenderTarget::Abstract > & renderTarget) const noexcept;

			/**
			 * @brief Checks if a render target has any cached programs for a specific render pass.
			 * @note This is used to validate that cached programs are still valid after a render pass recreation (e.g., window resize).
			 * @param renderTarget A reference to the render target.
			 * @param renderPassIdentity The identity of the current render pass (Vulkan::RenderPass::cacheIdentity()).
			 * @return bool
			 */
			[[nodiscard]]
			bool hasAnyCachedProgramsForRenderPass (const std::shared_ptr< const RenderTarget::Abstract > & renderTarget, uint64_t renderPassIdentity) const noexcept;

			/**
			 * @brief Returns the generation of the program cache: bumped by every removal (clearProgramCache(),
			 * clearAllProgramCaches()), never by an addition.
			 * @note An instance that made its programs ready records the generation it read BEFORE preparing them; a
			 * removal since makes it prepare again (RenderableInstance::Abstract::isReadyToRender()). A lock-free read,
			 * the per-frame check of every instance (it used to look the cache up under its lock).
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			programCacheGeneration () const noexcept
			{
				return m_programCacheGeneration.load(std::memory_order_acquire);
			}

			/**
			 * @brief Returns the number of cached programs for a render target.
			 * @param renderTarget A reference to the render target.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t cachedProgramCount (const std::shared_ptr< const RenderTarget::Abstract > & renderTarget) const noexcept;

			/**
			 * @brief Returns the number of sub-geometry to render the whole object.
			 * @return uint32_t
			 */
			[[nodiscard]]
			virtual uint32_t subGeometryCount () const noexcept = 0;

			/**
			 * @brief Returns the number of layouts to render the whole object.
			 * @pre The renderable is published (isReadyForInstantiation()), or the caller is its own load: until then a pool
			 * worker may be adding layers, which moves them in memory. This holds for every accessor by layer: isOpaque(),
			 * requiresGrabPass(), material(), layerRasterizationOptions().
			 * @return uint32_t
			 */
			[[nodiscard]]
			virtual uint32_t layerCount () const noexcept = 0;

			/**
			 * @brief Returns the skeletal data this renderable carries, if its type mixes SkeletalDataTrait in.
			 * @note Replaces the cross-cast to SkeletalDataTrait (the cascade builds without RTTI): a renderable type
			 * that mixes the trait in overrides both forms and returns itself. A non-null answer does not mean a
			 * skeleton is set: read SkeletalDataTrait::hasSkeletalData().
			 * @return SkeletalDataTrait * nullptr when the renderable type carries no skeletal data.
			 */
			[[nodiscard]]
			virtual
			SkeletalDataTrait *
			skeletalData () noexcept
			{
				return nullptr;
			}

			/**
			 * @copydoc skeletalData()
			 * @return const SkeletalDataTrait * nullptr when the renderable type carries no skeletal data.
			 */
			[[nodiscard]]
			virtual
			const SkeletalDataTrait *
			skeletalData () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns whether the renderable is opaque to get the way to order it with the render lists.
			 * @param layerIndex The index of the layer.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool isOpaque (uint32_t layerIndex) const noexcept = 0;

			/**
			 * @brief Returns whether the renderable requires a grab pass for rendering.
			 * @param layerIndex The index of the layer.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool requiresGrabPass (uint32_t layerIndex) const noexcept = 0;

			/**
			 * @brief Returns the geometry of the renderable.
			 * @param LODIndex The LOD level.
			 * @return const Geometry::Interface *
			 */
			[[nodiscard]]
			virtual const Geometry::Interface * geometry (uint32_t LODIndex) const noexcept = 0;

			/**
			 * @brief Returns the geometry, shared, for who reads its vertices at load (Resources::ResourceTrait::acquireLocalData()).
			 * @param LODIndex The level of detail, 0 the finest. Beyond the last one: the last one.
			 * @return std::shared_ptr< Geometry::Interface > Null while it is not loaded, and for a renderable whose type does not give it: any but a mesh.
			 */
			[[nodiscard]]
			virtual
			std::shared_ptr< Geometry::Interface >
			sharedGeometry ([[maybe_unused]] uint32_t LODIndex) const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns how many levels of detail the renderable holds (geometry() clamps past the last one).
			 * @note May exceed Renderable::MaxLODLevels. The view goes through every level, but the ones an instance keeps for
			 * its shadow (RenderableInstance::Abstract::setShadowOnlyLevelOfDetailCount()).
			 * @return uint32_t
			 */
			[[nodiscard]]
			virtual
			uint32_t
			levelOfDetailCount () const noexcept
			{
				return 1;
			}

			/**
			 * @brief Returns the material of the renderable.
			 * @note This can be nullptr.
			 * @pre As layerCount(): the renderable is published, or the caller is its own load.
			 * @param layerIndex The index of the layer.
			 * @return const Material::Interface *
			 */
			[[nodiscard]]
			virtual const Material::Interface * material (uint32_t layerIndex) const noexcept = 0;

			/**
			 * @brief Returns the rasterization options for the renderable layer.
			 * @warning Can return nullptr.
			 * @param layerIndex The layer index.
			 * @return const RasterizationOptions *
			 */
			[[nodiscard]]
			virtual const RasterizationOptions * layerRasterizationOptions (uint32_t layerIndex) const noexcept = 0;

			/**
			 * @brief Returns the bounding box surrounding the renderable.
			 * @note The box of the GEOMETRY, what the physics is fitted to. A visibility test reads visibleBoundingBox().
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
			 * @brief Returns the box of everything the renderable may draw: boundingBox(), grown by the farthest its
			 * materials move a vertex. For the visibility tests only, never for the physics.
			 * @return const Base::Math::Space3D::AACuboid< float > &
			 */
			[[nodiscard]]
			const Base::Math::Space3D::AACuboid< float > &
			visibleBoundingBox () const noexcept
			{
				return m_boundsDisplaced.load(std::memory_order_acquire) ? m_displacedBoundingBox : this->boundingBox();
			}

			/**
			 * @brief Returns the sphere of everything the renderable may draw. See visibleBoundingBox().
			 * @return const Base::Math::Space3D::Sphere< float > &
			 */
			[[nodiscard]]
			const Base::Math::Space3D::Sphere< float > &
			visibleBoundingSphere () const noexcept
			{
				return m_boundsDisplaced.load(std::memory_order_acquire) ? m_displacedBoundingSphere : this->boundingSphere();
			}

			/**
			 * @brief Returns by how much visibleBoundingBox() is larger than boundingBox() on each side, in the units of the object.
			 * @return float 0 when nothing displaces.
			 */
			[[nodiscard]]
			float
			visibleBoundsMargin () const noexcept
			{
				return m_boundsDisplaced.load(std::memory_order_acquire) ? m_displacedBoundsMargin : 0.0F;
			}

		protected:

			/**
			 * @brief Grows the visible bounding volumes by the farthest the materials move a vertex
			 * (Material::Interface::maxVertexDisplacement()), and publishes them: the visibility tests then keep an object
			 * whose displaced surface is still in view.
			 * @note The rays and the physics do not see the displacement: boundingBox() stays the one of the geometry.
			 * @pre Called at most once, by the thread that finishes the load, before setReadyForInstantiation(true).
			 * @param box The bounding box of the geometry. It may be flat (a plane), never empty.
			 * @param sphere The bounding sphere of the geometry.
			 * @param distance The farthest a vertex moves, in the units of the object. Nothing happens at 0 or below.
			 */
			void
			publishDisplacedBounds (const Base::Math::Space3D::AACuboid< float > & box, const Base::Math::Space3D::Sphere< float > & sphere, float distance) noexcept
			{
				if ( !( distance > 0.0F ) || m_boundsDisplaced.load(std::memory_order_acquire) )
				{
					return;
				}

				/* NOTE: Not AACuboid::isValid(), which refuses a box flat on one axis: a plane is displaced too. An empty box
				 * has its minimum above its maximum. */
				for ( size_t axis = 0; axis < 3; ++axis )
				{
					if ( !( box.maximum(axis) >= box.minimum(axis) ) )
					{
						return;
					}
				}

				const Base::Math::Vector< 3, float > margin{distance, distance, distance};

				Base::Math::Space3D::AACuboid< float > grown;
				grown.set(box.maximum() + margin, box.minimum() - margin);

				if ( !grown.isValid() )
				{
					return;
				}

				m_displacedBoundingBox = grown;
				m_displacedBoundingSphere = Base::Math::Space3D::Sphere< float >{sphere.radius() + distance, sphere.position()};
				m_displacedBoundsMargin = distance;

				/* The volumes are written: publish them (pairs with the acquire loads of the readers). */
				m_boundsDisplaced.store(true, std::memory_order_release);
			}

			/**
			 * @brief Constructs a renderable object.
			 * @param serviceProvider A reference to the service provider.
			 * @param name A string for the resource name [std::move].
			 * @param resourceFlags The resource flag bits.
			 */
			Abstract (Resources::AbstractServiceProvider & serviceProvider, std::string name, uint32_t resourceFlags) noexcept
				: ResourceTrait{serviceProvider, std::move(name), resourceFlags}
			{

			}

			/**
			 * @brief Declares a sprite as an upright billboard (isUprightSprite()).
			 * @pre Called by the renderable's own load, before setReadyForInstantiation(true).
			 * @param state The state.
			 */
			void
			setUprightBillboard (bool state) noexcept
			{
				m_uprightBillboard = state;
			}

			/**
			 * @brief Sets the renderable ready to prepare an instance on GPU.
			 * @param state The state.
			 */
			void
			setReadyForInstantiation (bool state) noexcept
			{
				/* NOTE: The publication: called LAST, once everything an instance needs is built. Release, see
				 * isReadyForInstantiation(). */
				m_readyForInstantiation.store(state, std::memory_order_release);
			}

		private:

			/** @brief Type alias for the inner program cache (config key → program). */
			using ProgramCache = std::unordered_map< ProgramCacheKey, std::shared_ptr< Saphir::Program > >;

			/** @brief Type alias for the outer cache (render target → program cache). */
			using RenderTargetProgramCache = std::unordered_map< std::shared_ptr< const RenderTarget::Abstract >, ProgramCache >;

			/** @brief Shared mutex protecting the program cache (read-heavy, write-rare). */
			mutable Base::SharedMutex m_programCacheMutex;
			/** @brief Cache of shader programs per render target and configuration. */
			mutable RenderTargetProgramCache m_programCache EMEN_GUARDED_BY(m_programCacheMutex);
			/** @brief Bumped by every removal from m_programCache (programCacheGeneration()). */
			mutable std::atomic< uint32_t > m_programCacheGeneration{0};
			Vulkan::CacheIdentity m_cacheIdentity;
			float m_uniformScale = 1.0F;
			uint32_t m_vegetationFoliageLayer{NoFoliageLayer};
			/** @brief Whether the geometry is fully usable by the GPU, thus ready to make instances: written by the
			 * thread that finishes the load (a pool worker), read by the logic and the rendering threads. */
			std::atomic< bool > m_readyForInstantiation{false};
			/* The bounding volumes grown by what the materials move the vertices by (publishDisplacedBounds()): written once
			 * by the thread that finishes the load, then published by m_boundsDisplaced. */
			Base::Math::Space3D::AACuboid< float > m_displacedBoundingBox;
			Base::Math::Space3D::Sphere< float > m_displacedBoundingSphere;
			float m_displacedBoundsMargin{0.0F};
			std::atomic< bool > m_boundsDisplaced{false};
			/** @brief enableVegetationWind(): written by the creator before the publication, read after. */
			bool m_vegetationWind{false};
			/** @brief setUprightBillboard(): written by the load before the publication, read after. */
			bool m_uprightBillboard{false};
	};
}
