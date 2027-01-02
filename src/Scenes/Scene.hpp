/*
 * src/Scenes/Scene.hpp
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
#include <chrono>
#include <cmath>
#include <compare> // IWYU pragma: keep (the defaulted operator<=> of ModifierKey)
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <ratio>
#include <set>
#include <span>
#include <string>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "NameableTrait.hpp"
#include "Time/EventTrait.hpp"
#include "ObserverTrait.hpp"

/* Local inclusions for usages. */
#include "Algorithms/KeyOrder.hpp"
#include "Animation/GroundPoint.hpp"
#include "AtmosphericMedium.hpp"
#include "Audio/ListenerMedium.hpp"
#include "Audio/Source.hpp"
#include "BaseUtility.hpp"
#include "BindlessTextureSet.hpp"
#include "MediumVolumeSet.hpp"
#include "Component/Visual.hpp"
#include "Constants.hpp"
#include "Constraint/Solver.hpp"
#include "Debug/Compass.hpp"
#include "DirectionalShadowOptions.hpp"
#include "DrawTable.hpp"
#include "Graphics/Compute/IBLBaker.hpp"
#include "Graphics/Geometry/Types.hpp"
#include "Graphics/PostProcessStack.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/RenderTarget/ImposterBake.hpp"
#include "Graphics/RenderTarget/ShadowMap.hpp"
#include "Graphics/RenderTarget/Texture.hpp"
#include "Graphics/Air.hpp"
#include "Graphics/SmokeShadow.hpp"
#include "Graphics/TextureResource/TextureCubemap.hpp"
#include "Graphics/Types.hpp"
#include "Graphics/ViewMatrices2DUBO.hpp"
#include "Graphics/ViewMatrices3DUBO.hpp"
#include "Graphics/ViewMatricesCascadedUBO.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "GroundLevelInterface.hpp"
#include "LightSet.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Space3D/Contacts/ManifoldMerge.hpp"
#include "Math/Vector.hpp"
#include "Mutex.hpp"
#include "Node.hpp"
#include "NodeController.hpp"
#include "OrbitController.hpp"
#include "Physics/BoxColumns.hpp"
#include "Physics/EnvironmentPhysicalProperties.hpp"
#include "Physics/PhysicalMaterial.hpp"
#include "Physics/SoftStepSolver.hpp"
#include "PhysicsDigest.hpp"
#include "LeftPlaces.hpp"
#include "PhysicsJointStep.hpp"
#include "RagdollKeeper.hpp"
#include "PhysicsRecorder.hpp"
#include "Randomizer.hpp"
#include "RenderBatch.hpp"
#include "SceneInstanceTransforms.hpp"
#include "SceneMetaData.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/AVConsole/Manager.hpp"
#include "ScopedRegistration.hpp"
#include "SeaLevelInterface.hpp"
#include "SeaLight.hpp"
#include "SettingKeys.hpp"
#include "SkippedLights.hpp" // IWYU pragma: keep (the default arguments of renderOpaque() and its siblings build one: the complete type is needed)
#include "SkyState.hpp"
#include "StaticEntity.hpp"
#include "StaticVector.hpp"
#include "ThreadSafety.hpp"
#include "Tracer.hpp"

/* Forward Declarations */
namespace EmEn
{
	class Settings;
	struct EngineContext;

	namespace Audio
	{
		class Ambience;
		class Manager;
		class SoundResource;
	}

	namespace Base
	{
		class Any;
	}

	namespace Input
	{
		class Manager;
	}

	namespace Graphics
	{
		class BindlessTextureManager;
		class IBLTexture;
		class Renderer;
		class SkinnedGeometryProcessor;
	}

	namespace Graphics::Renderable
	{
		class Abstract;
		class AbstractBackground;
	}

	namespace Graphics::RenderableInstance
	{
		class Abstract;
	}

	namespace Physics
	{
		class CollisionModelInterface;
		struct Blast;
	}

	namespace Resources
	{
		class Manager;
	}

	namespace Vulkan
	{
		class CommandBuffer;
		class DescriptorSet;
		class TextureInterface;
	}

	namespace Scenes::Component
	{
		class AbstractModifier;
		class Camera;
		class CharacterController;
		class Vehicle;
	}
}

namespace EmEn::Scenes::Component
{
	class CelestialClock;
	class ParticlesEmitter;
}

namespace EmEn::Scenes
{
	class AbstractNodeController;
	class BlastPresetResource;
	class LocatableInterface;

	enum class WaterSide : uint8_t;

	template< typename element_t, bool enable_volume >
	requires (std::is_base_of_v< Base::NameableTrait, element_t > && std::is_base_of_v< LocatableInterface, element_t >)
	class OctreeSector;
}

namespace EmEn::Scenes
{
	/**
	 * @brief Configuration options for scene octree initialization.
	 *
	 * The scene keeps one octree, for the broad phase of the collision detection. What a render list draws is selected
	 * in a table, not in an octree (DrawTable).
	 *
	 * The default values are tuned for typical game scenes: small sectors (32 entities), for a precise detection.
	 *
	 * @see Scene::Scene() Constructor accepts these options.
	 * @see OctreeSector For the underlying spatial structure.
	 * @version 0.8.35
	 */
	struct EMEN_API SceneOctreeOptions
	{
		/**
		 * @brief Maximum entities per physics octree sector before subdivision.
		 *
		 * Physics collision detection is O(n²) per sector, so smaller sectors
		 * dramatically improve performance. Keep this value low.
		 * Default: 32.
		 */
		size_t physicsOctreeAutoExpandAt{32};

		/**
		 * @brief Pre-allocate subdivision levels for physics octree.
		 *
		 * Pre-creating physics octree levels improves collision detection
		 * consistency by avoiding runtime rebalancing.
		 * Default: 3 (creates 8³ = 512 potential sectors).
		 */
		size_t physicsOctreeReserve{3};
	};

	/**
	 * @brief Options for Scene::applyBackgroundLighting().
	 *
	 * The photometric data (illuminances, colors, directions) comes from the background
	 * manifest; these options only cover what is NOT photometric — which stages to apply
	 * and the shadow mapping technique, which is a runtime budget decision.
	 *
	 * @see Scene::applyBackgroundLighting()
	 * @see DirectionalShadowOptions
	 */
	struct EMEN_API BackgroundLightingOptions
	{
		/**
		 * @brief Shadow policy of the directional lights derived from the celestial bodies.
		 * @note The SAME type SceneDataConsumer takes for an asset's directional lights — one
		 * notion, one struct, one dispatch: see DirectionalShadowOptions. Default: no shadow mapping.
		 */
		DirectionalShadowOptions shadows;

		/** @brief Applies the ambient stage (average color + ambient illuminance). */
		bool applyAmbient{true};

		/** @brief Applies the celestial bodies stage (one directional light per star). */
		bool applyStars{true};
	};

	/**
	 * @brief Unique non-owner list of render targets for faster access.
	 *
	 * Uses weak_ptr to avoid circular references with render targets.
	 * The owner_less comparator ensures proper ordering for weak_ptr in a set.
	 * Dead weak_ptr entries are cleaned lazily during iteration.
	 *
	 * @see forEachRenderToShadowMap() Iterates shadow map targets.
	 * @see forEachRenderToTexture() Iterates texture render targets.
	 * @see forEachRenderToView() Iterates view render targets.
	 */
	using RenderTargetAccessList = std::set< std::weak_ptr< Graphics::RenderTarget::Abstract >, std::owner_less<> >;

	/**
	 * @brief A scene modifier's place in the stable component order (Component::LinkOrder): its entity's creation number,
	 * then its link ordinal in that entity. The same on every run and OS, where an address is not; it never changes while
	 * the modifier is linked.
	 */
	struct ModifierKey final
	{
		/** @brief AbstractEntity::creationNumber() of the modifier's entity. */
		uint64_t entityCreationNumber{0};
		/** @brief Component::Abstract::linkOrdinal() of the modifier. */
		uint32_t linkOrdinal{0};

		[[nodiscard]]
		auto operator<=> (const ModifierKey &) const noexcept = default;
	};

	/**
	 * @brief Unique non-owner list of scene modifiers for faster access.
	 *
	 * Modifiers are components that apply forces or effects to entities
	 * (gravity wells, wind zones, etc.). This list provides O(log n) access
	 * for applying modifiers during physics simulation.
	 *
	 * @note Keyed by ModifierKey, never by address: forEachModifiers() sums the modifiers' forces in this order, and a
	 * float sum in heap order gave a body pushed by two modifiers other bits from one run to the next (owner decision
	 * 2026-12-20, item results-that-depend-on-a-tie-order). A weak_ptr cannot be the key itself: an expired one has no
	 * entity to compare.
	 * @see forEachModifiers() Iterates all active modifiers.
	 * @see Component::AbstractModifier For the modifier interface.
	 */
	using ModifierAccessList = std::map< ModifierKey, std::weak_ptr< Component::AbstractModifier > >;

	/**
	 * @brief Main container class that manages a complete 3D scene with entities, rendering, physics and audio.
	 *
	 * The Scene class is the central hub that orchestrates all aspects of a 3D environment:
	 *
	 * **Entity Management:**
	 * - Hierarchical Node tree for dynamic objects (parent-child relationships, physics simulation)
	 * - Flat StaticEntity map for optimized static geometry (no physics overhead)
	 * - Both entity types support Components (Visual, Light, Camera, SoundEmitter, etc.)
	 *
	 * **Spatial Optimization:**
	 * - A table of what the entities draw, where every render list selects (DrawTable)
	 * - An octree for physics (collision broad-phase), its subdivision configurable via SceneOctreeOptions
	 * - Automatic entity placement and updates in both
	 *
	 * **Rendering Pipeline:**
	 * - Multiple render targets: Views (final output), Textures (RTT), ShadowMaps
	 * - Render batching with Z-sorting for correct transparency
	 * - Separate lists for opaque/translucent and lighted/unlighted objects
	 * - Double-buffered state for thread-safe rendering (logic and render threads)
	 *
	 * **Physics Integration:**
	 * - Collision detection via physics octree broad-phase
	 * - A soft-step contact solver (SoftStepSolver, Box2D v3 style) for the rigid bodies
	 * - Scene boundary clipping (world cube limits)
	 * - Integration with ground interface for ground collision
	 *
	 * **Audio-Visual Console (AVConsole):**
	 * - Manages Camera-to-VideoDevice and Microphone-to-AudioDevice connections
	 * - Automatic primary device assignment
	 *
	 * **Thread Safety:**
	 * - Mutex protection for the physics octree, entity lists, and render targets
	 * - Atomic render state index for lock-free state publishing
	 *
	 * @note Uses the Observer pattern to react to Node/StaticEntity/Component changes.
	 * @note [OBS][SHARED-OBSERVER] - Scene observes AVConsoleManager and root Node.
	 *
	 * @extends EmEn::Base::NameableTrait A scene is a named object in the engine.
	 * @extends EmEn::Base::Time::EventTrait A scene can have timed events.
	 * @extends EmEn::Base::ObserverTrait The scene will observe the scene node tree and static entity list.
	 *
	 * @see Node For dynamic hierarchical entities with physics.
	 * @see StaticEntity For optimized static geometry.
	 * @see AVConsole::Manager For audio-video device routing.
	 * @see OctreeSector For spatial partitioning.
	 * @version 0.8.35
	 */
	class EMEN_LEAN_API Scene final : public Base::NameableTrait, public Base::Time::EventTrait< uint32_t, std::milli >, public Base::ObserverTrait
	{
		public:

			/* ============================================================
			 * [CONCEPT: CORE/LIFECYCLE]
			 * Construction, destruction, enable/disable, main loop.
			 * ============================================================ */

			/**
			 * @brief Class identifier for logging and RTTI.
			 */
			static constexpr auto ClassId{"Scene"};

			/**
			 * @brief Constructs a scene with full configuration.
			 *
			 * Creates the scene infrastructure including:
			 * - Root node for the hierarchical entity tree
			 * - AVConsole manager for camera/microphone-to-device routing
			 * - Physics octree based on boundary
			 * - Optional background, terrain (Ground), and water (SeaLevel)
			 *
			 * The scene starts in a non-initialized state and must be enabled
			 * via enable() before use. This allows deferred setup of cameras,
			 * microphones, and render targets.
			 *
			 * @param graphicsRenderer Reference to the graphics renderer for GPU resources.
			 * @param audioManager Reference to the audio manager for spatial audio.
			 * @param name Unique scene name (used for AVConsole identification).
			 * @param boundary Half-size of the cubic scene volume in meters.
			 *				 Scene spans from (-boundary, -boundary, -boundary) to
			 *				 (+boundary, +boundary, +boundary).
			 * @param background Optional skybox or procedural background. Default: nullptr.
			 * @param ground Optional terrain/ground for ground collision. Default: nullptr.
			 * @param seaLevel Optional water surface. Default: nullptr.
			 * @param octreeOptions Octree tuning parameters. Default: SceneOctreeOptions{}.
			 *
			 * @note The scene observes the root node and AVConsoleManager for changes.
			 *
			 * @see enable() To activate the scene for rendering.
			 * @see SceneOctreeOptions For octree configuration.
			 */
			Scene (Graphics::Renderer & graphicsRenderer, Audio::Manager & audioManager, const std::string & name, float boundary, const std::shared_ptr< Graphics::Renderable::AbstractBackground > & background = nullptr, const std::shared_ptr< GroundLevelInterface > & ground = nullptr, const std::shared_ptr< SeaLevelInterface > & seaLevel = nullptr, const SceneOctreeOptions & octreeOptions = {}) noexcept;

			/**
			 * @brief Copy constructor (deleted).
			 *
			 * Scenes contain non-copyable resources (octrees, render targets, mutexes).
			 *
			 * @param copy Unused.
			 */
			Scene (const Scene & copy) noexcept = delete;

			/**
			 * @brief Move constructor (deleted).
			 *
			 * Scenes are observed by their children and cannot be safely moved.
			 *
			 * @param copy Unused.
			 */
			Scene (Scene && copy) noexcept = delete;

			/**
			 * @brief Copy assignment (deleted).
			 * @param copy Unused.
			 * @return Scene &
			 */
			Scene & operator= (const Scene & copy) noexcept = delete;

			/**
			 * @brief Move assignment (deleted).
			 * @param copy Unused.
			 * @return Scene &
			 */
			Scene & operator= (Scene && copy) noexcept = delete;

			/**
			 * @brief Destructs the scene and releases all resources.
			 *
			 * Cleanup order:
			 * 1. Scene setup data (effects, physics solver)
			 * 2. Physics octree and fast-access structures
			 * 3. Managers (AVConsole, LightSet)
			 * 4. Content (background, ground, seaLevel)
			 * 5. Entities (static entities, node tree)
			 *
			 * @warning All references to scene entities become invalid after destruction.
			 */
			~Scene () override;

			/**
			 * @brief Enables the scene and prepares it for rendering.
			 *
			 * Performs first-time initialization if not already done:
			 * 1. Registers visual components (background, ground, seaLevel)
			 * 2. Creates default camera/microphone if missing
			 * 3. Connects SwapChain as primary video output
			 * 4. Auto-connects primary camera to video device
			 * 5. Initializes LightSet for shadow mapping
			 * 6. Sets up audio output (speaker) if audio is available
			 *
			 * Also registers the NodeController with the input manager for
			 * debug camera controls.
			 *
			 * @param inputManager Reference to register keyboard listeners.
			 * @param settings Core settings (currently unused, reserved for future).
			 * @return True if initialization succeeded, false on critical failure.
			 *
			 * @warning Returns false if camera or microphone creation fails.
			 *
			 * @see disable() To deactivate the scene.
			 */
			[[nodiscard]]
			bool enable (Input::Manager & inputManager, Settings & settings) noexcept;

			/**
			 * @brief Disables the scene and disconnects input handlers.
			 *
			 * Releases the NodeController from input management and stops
			 * any active debug controls. The scene remains initialized and
			 * can be re-enabled later. The controllers' input registrations end here (Ave Robustus II P4: tokens).
			 *
			 * @see enable() To reactivate the scene.
			 */
			void disable () noexcept;

			/**
			 * @brief Main logic update called every frame by the Core engine.
			 *
			 * Performs the complete scene simulation step:
			 * 1. Updates scene lifetime counters (microseconds and milliseconds)
			 * 2. Updates the node controllers: they apply what the input devices recorded since the last cycle — this
			 *    thread is the only writer of a controlled node (AbstractNodeController)
			 * 3. Processes StaticEntity logic (components, animations)
			 * 4. Processes Node tree logic via NodeCrawler traversal
			 * 5. Updates entity positions in the physics octree
			 * 6. Run physics collision detection via octree broad-phase
			 * 7. Handles scene boundary clipping
			 * 8. Runs the physics step (SoftStepSolver): integrates the collidable bodies, resolves the contacts
			 * 9. Cleans dead nodes from the tree
			 *
			 * @note This method is thread-safe and uses mutex protection for entity lists.
			 * @note Call evaluatePoses(), then publishStateForRendering() after this to make changes visible to the render thread.
			 *
			 * @param engineCycle The cycle number of the engine (for time-based logic).
			 * @param enablePhysicalSimulation Enables the physical simulation.
			 */
			void processLogics (size_t engineCycle, bool enablePhysicalSimulation) noexcept;

			/**
			 * @brief Evaluates the poses of the characters processLogics() met, at the end of the logic cycle: after the physics
			 * step, which gives the bodies their final place, and after the application's own logic, which starts the clips.
			 *
			 * The constrained nodes (Node::constrain(), Node::attachToJoint()) are then put in their place.
			 *
			 * What the application decides in a cycle is drawn in the same one. Until 2026-12-30 the poses were evaluated at the
			 * start of the cycle, and a clip started by the application was drawn 16.7 ms late.
			 *
			 * @note LOGIC thread, once per cycle: between the application's logic and publishStateForRendering(). Never while the
			 * engine is paused: every call advances the clips by one cycle.
			 * @note The application's logic reads the joints of the PREVIOUS cycle.
			 */
			void evaluatePoses () noexcept;

			/**
			 * @brief Makes every entity act on the loads its components recorded, for a scene that has no logic cycle yet.
			 *
			 * A resource that finishes loading only RECORDS it in the components that draw it (a loading thread writes
			 * nothing of a scene); the logic thread acts on the record at its next cycle — of the ACTIVE scene. A scene
			 * still being built has no cycle: whoever builds it and needs the entities' extents before enabling it (a
			 * viewer framing its subject) calls this once the resources are loaded.
			 *
			 * @note A scene that is not enabled yet belongs to the thread that builds it: it plays the logic thread's
			 * role here (the rule of AbstractNodeController::controlNode()).
			 * @pre The thread that builds the scene, the scene NOT enabled. On a running scene the logic thread does this
			 * by itself at every cycle.
			 * @return size_t The number of entities that had a load to act on.
			 */
			size_t settleLoadedContent () noexcept;

			/**
			 * @brief Publishes the current simulation state for the render thread.
			 *
			 * Implements the logic → render triple buffer (see RenderStateSlotCount):
			 * - Copies StaticEntity states into the logic thread's write slot
			 * - Copies Node tree states via NodeCrawler traversal
			 * - Copies render target view matrices
			 * - Exchanges the write slot with the published (middle) slot — never touching the slot the
			 *   render thread latched, however many ticks one frame lasts
			 *
			 * This allows the logic thread to continue simulation while the render
			 * thread reads a consistent, stable snapshot of the scene.
			 *
			 * @note Must be called at the end of each logic frame, after processLogics().
			 * @note Uses atomic operations for the state index swap (lock-free).
			 */
			void publishStateForRendering () noexcept;

			/**
			 * @brief Sets the scene boundary and rebuilds the physics octree.
			 *
			 * Changes the half-size of the cubic scene volume. The physics octree
			 * is rebuilt to accommodate the new size, preserving all existing entities.
			 *
			 * @param boundary New half-size in meters (absolute value used).
			 *
			 * @note This is an expensive operation - avoid calling frequently.
			 *
			 * @see boundary() To query current value.
			 * @see size() To get full scene width.
			 */
			void
			setBoundary (float boundary) noexcept
			{
				m_boundary = std::abs(boundary);

				this->rebuildPhysicsOctree(true);

				/* The sea reads the ground over the scene's square: a new square, a new reading. */
				this->presentGroundToSea();
			}

			/**
			 * @brief Returns the boundary (half-size) of the scene in one direction.
			 *
			 * The scene spans from -boundary to +boundary on each axis.
			 *
			 * @return Half-size of the scene cube in meters.
			 *
			 * @note To get the total size, multiply by 2 or use size().
			 *
			 * @see size() For full scene width.
			 * @see setBoundary() To modify.
			 */
			[[nodiscard]]
			float
			boundary () const noexcept
			{
				return m_boundary;
			}

			/**
			 * @brief Returns the full width of the scene cube.
			 *
			 * Equivalent to boundary() * 2.
			 *
			 * @return Total scene width in meters (same on all axes).
			 *
			 * @see boundary() For half-size.
			 */
			[[nodiscard]]
			float
			size () const noexcept
			{
				return m_boundary * 2;
			}

			/**
			 * @brief Checks if a world position is inside the scene boundary.
			 *
			 * Tests against the cubic boundary defined by setBoundary().
			 *
			 * @param worldPosition Position to test in world coordinates.
			 * @return True if position is within bounds, false otherwise.
			 *
			 * @see boundary() For boundary value.
			 */
			[[nodiscard]]
			bool contains (const Base::Math::Vector< 3, float > & worldPosition) const noexcept;

			/**
			 * @brief Generates a random position within the scene boundary.
			 *
			 * Uses quickRandom() for fast pseudo-random distribution.
			 * Position is uniformly distributed within the cubic boundary.
			 *
			 * @return Random 3D position within [-boundary, +boundary] on all axes.
			 *
			 * @see boundary() For scene extent.
			 * @see floatRandomizer() For the scene's own Mersenne Twister (this one goes through the process-global std::rand()).
			 */
			Base::Math::Vector< 3, float >
			getRandomPosition () const noexcept
			{
				return {
					Base::Utility::quickRandom(-m_boundary, m_boundary),
					Base::Utility::quickRandom(-m_boundary, m_boundary),
					Base::Utility::quickRandom(-m_boundary, m_boundary)
				};
			}

			/**
			 * @brief Returns the scene's random number generator for floats.
			 *
			 * ⚠️ NOT deterministic: the generator is seeded from std::random_device when the scene is built, so every launch
			 * and every scene load draws a different sequence (these comments said "deterministic" until 2026-09-25 — e.g.
			 * basic-scenery's palms move at every launch). For reproducible content, use a local Base::Randomizer< T >{seed}.
			 * Use for procedural generation, particle systems, etc.
			 *
			 * @return Reference to the scene's float randomizer.
			 */
			[[nodiscard]]
			Base::Randomizer< float > &
			floatRandomizer () noexcept
			{
				return m_floatRandomizer;
			}

			/**
			 * @brief Returns the scene's random number generator for integers.
			 *
			 * ⚠️ NOT deterministic: the generator is seeded from std::random_device when the scene is built, so every launch
			 * and every scene load draws a different sequence (these comments said "deterministic" until 2026-09-25 — e.g.
			 * basic-scenery's palms move at every launch). For reproducible content, use a local Base::Randomizer< T >{seed}.
			 * Use for procedural generation, particle systems, etc.
			 *
			 * @return Reference to the scene's integer randomizer.
			 */
			[[nodiscard]]
			Base::Randomizer< int > &
			integerRandomizer () noexcept
			{
				return m_integerRandomizer;
			}

			/**
			 * @brief Returns the scene execution time in microseconds.
			 *
			 * Accumulated time since scene initialization, updated each
			 * processLogics() call.
			 *
			 * @return Scene lifetime in microseconds (10⁻⁶ seconds).
			 *
			 * @see lifetimeMS() For milliseconds.
			 * @see cycle() For frame count.
			 */
			[[nodiscard]]
			uint64_t
			lifetimeUS () const noexcept
			{
				/* NOTE: Derived from the one atomic clock: the logic thread counts, the rendering thread reads too (wind,
				 * animated textures). Two plain words written by one thread and read by the other were a data race. */
				return logicCyclesToMicroseconds(m_lifetimeCycles.load(std::memory_order_relaxed));
			}

			/**
			 * @brief Returns the scene execution time in milliseconds.
			 *
			 * Accumulated time since scene initialization, updated each
			 * processLogics() call.
			 *
			 * @return Scene lifetime in milliseconds (10⁻³ seconds).
			 *
			 * @see lifetimeUS() For higher precision.
			 * @see cycle() For frame count.
			 */
			[[nodiscard]]
			uint32_t
			lifetimeMS () const noexcept
			{
				return static_cast< uint32_t >(this->lifetimeUS() / 1000ULL);
			}

			/**
			 * @brief Returns the number of logic cycles executed.
			 *
			 * Incremented each processLogics() call. Useful for frame-based
			 * animations and time-dependent logic.
			 *
			 * @return Number of completed logic frames.
			 *
			 * @see lifetimeMS() For time-based queries.
			 */
			[[nodiscard]]
			size_t
			cycle () const noexcept
			{
				return m_cycle;
			}

			/**
			 * @brief Sets the wind every vegetation renderable of this scene sways with.
			 * @note A strength of 0 — the DEFAULT — means no wind at all, so no existing scene starts
			 * moving because the feature appeared.
			 * @warning ⚠️ The direction is a WORLD direction, applied to the OBJECT-space position of
			 * the vertex. It is exact for a tree standing unrotated, which is how the tree toolkit
			 * plants them; a tree rotated around Y would bend along a direction rotated with it.
			 * @param direction The wind direction, normalized here if it is not.
			 * @param strength The tip displacement in metres. 0 disables the wind.
			 * @param gustiness How much the strength breathes, in [0, 1].
			 */
			void
			setVegetationWind (const Base::Math::Vector< 3, float > & direction, float strength, float gustiness = 0.35F) noexcept
			{
				const auto length = direction.length();

				m_windDirection = length > 0.0F ? direction / length : Base::Math::Vector< 3, float >{1.0F, 0.0F, 0.0F};
				m_windStrength = std::max(0.0F, strength);
				m_windGustiness = std::clamp(gustiness, 0.0F, 1.0F);
			}

			/**
			 * @brief Returns the wind direction.
			 * @return const Base::Math::Vector< 3, float > &
			 */
			[[nodiscard]]
			const Base::Math::Vector< 3, float > &
			vegetationWindDirection () const noexcept
			{
				return m_windDirection;
			}

			/**
			 * @brief Returns the wind strength, the tip displacement in metres.
			 * @return float
			 */
			[[nodiscard]]
			float
			vegetationWindStrength () const noexcept
			{
				return m_windStrength;
			}

			/* ============================================================
			 * [CONCEPT: MANAGERS/ACCESSORS]
			 * Access to scene subsystems and properties.
			 * ============================================================ */

			/**
			 * @brief Returns the audio-video console manager (const).
			 *
			 * The AVConsole routes cameras to video devices and microphones
			 * to audio devices.
			 *
			 * @return Const reference to the AVConsole manager.
			 *
			 * @see AVConsole::Manager For device routing API.
			 */
			[[nodiscard]]
			const AVConsole::Manager &
			AVConsoleManager () const noexcept
			{
				return m_AVConsoleManager;
			}

			/**
			 * @brief Returns the audio-video console manager (mutable).
			 *
			 * Use to add/remove video/audio devices and configure routing.
			 *
			 * @return Mutable reference to the AVConsole manager.
			 *
			 * @see AVConsole::Manager For device routing API.
			 */
			[[nodiscard]]
			AVConsole::Manager &
			AVConsoleManager () noexcept
			{
				return m_AVConsoleManager;
			}

			/**
			 * @brief Returns the engine context (const).
			 *
			 * Provides access to core engine services: Graphics::Renderer
			 * and Audio::Manager.
			 *
			 * @return Const reference to the engine context.
			 */
			[[nodiscard]]
			const EngineContext &
			engineContext () const noexcept
			{
				return m_AVConsoleManager.engineContext();
			}

			/**
			 * @brief Returns the engine context (mutable).
			 *
			 * Provides access to core engine services for resource creation
			 * and configuration.
			 *
			 * @return Mutable reference to the engine context.
			 */
			[[nodiscard]]
			EngineContext &
			engineContext () noexcept
			{
				return m_AVConsoleManager.engineContext();
			}

			/**
			 * @brief Returns the scene's light management system (const).
			 *
			 * LightSet manages all lights in the scene, including ambient light,
			 * shadow-casting lights, and their GPU resources.
			 *
			 * @return Const reference to the light set.
			 *
			 * @see LightSet For light management API.
			 */
			[[nodiscard]]
			const LightSet &
			lightSet () const noexcept
			{
				return m_lightSet;
			}

			/**
			 * @brief Returns the scene's light management system (mutable).
			 *
			 * Use to add/remove lights, configure ambient lighting, and
			 * enable/disable shadow casting.
			 *
			 * @return Mutable reference to the light set.
			 *
			 * @see LightSet For light management API.
			 */
			[[nodiscard]]
			LightSet &
			lightSet () noexcept
			{
				return m_lightSet;
			}

			/**
			 * @brief RENDER THREAD. Returns the state of the sky's bodies for the frame: the one the scene's
			 * Component::CelestialClock published in the frame's read state slot, or an INVALID state without a clock.
			 * @note The dynamic sky reads its sun here (owner decision 2026-10-24): the sky resource is shared and
			 * stateless, the time belongs to the scene.
			 * @param readStateIndex The frame's read state index.
			 * @return SkyState A copy.
			 */
			[[nodiscard]]
			SkyState skyStateForRendering (uint32_t readStateIndex) const noexcept;

			/**
			 * @brief Returns the media of the scene: its clouds, its flames, its explosions.
			 * @note Filled from the entities' components; walked by the pass which draws them on the
			 * render thread (see MediumVolumeSet for the locking).
			 * @return const MediumVolumeSet &
			 */
			[[nodiscard]]
			const MediumVolumeSet &
			mediumVolumeSet () const noexcept
			{
				return m_mediumVolumeSet;
			}

			/**
			 * @brief Announces that something will burn in the scene, a flame or an explosion [THREAD-SAFE]: what draws it is built
			 * in the background from the next frame on, and is there for the first explosion (MediumVolumeSet::expectCombustion()).
			 */
			void
			expectCombustion () noexcept
			{
				m_mediumVolumeSet.expectCombustion();
			}

			/**
			 * @brief Announces the explosions of a preset [THREAD-SAFE]: expectCombustion(), and their film on the ground is taken ahead (MediumVolumeSet::expectBlast()).
			 * @param preset A reference to the preset resource smart pointer, loaded or not.
			 */
			void
			expectBlast (const std::shared_ptr< const BlastPresetResource > & preset) noexcept
			{
				m_mediumVolumeSet.expectBlast(preset);
			}

			/**
			 * @brief Records this frame's clouds' shadow map for the main sun [RENDER THREAD].
			 * @note Called by the Renderer BEFORE the scene pass, outside any render pass: the lit
			 * materials sample the map in the same frame. A scene without clouds pays one test.
			 * @param commandBuffer A reference to the frame's command buffer.
			 * @param renderer A reference to the graphics renderer.
			 * @param viewPosition A reference to the position of the frame's view.
			 */
			void recordCloudShadowMap (const Vulkan::CommandBuffer & commandBuffer, Graphics::Renderer & renderer, const Base::Math::Vector< 3, float > & viewPosition) noexcept;

			/**
			 * @brief Records what writes the smoke of the explosions for the lit surfaces of this frame, which it shades [RENDER THREAD].
			 * @pre After updateVideoMemory(), and before the post-process stack changes its effects for this frame.
			 * @param commandBuffer A reference to the frame's command buffer, outside any render pass.
			 */
			void recordSmokeShadow (const Vulkan::CommandBuffer & commandBuffer) const noexcept;

			/**
			 * @brief Records what the pass of the media prepares ahead, before anything burns too [RENDER THREAD].
			 * @pre Before the post-process stack changes its effects for this frame.
			 * @param commandBuffer A reference to the frame's command buffer, outside any render pass.
			 */
			void recordMediaAhead (const Vulkan::CommandBuffer & commandBuffer) const noexcept;

			/**
			 * @brief Returns the smoke which stands between the surfaces and the lights on this frame [RENDER THREAD].
			 * @return const Graphics::SmokeShadow &
			 */
			[[nodiscard]]
			const Graphics::SmokeShadow &
			smokeShadow () const noexcept
			{
				return m_smokeShadow;
			}

			/**
			 * @brief Returns where the sprites of this frame read the air in front of them [RENDER THREAD].
			 * @note Whoever is told a slot reads it: the grid is then written before the scene is drawn (Graphics::Renderer).
			 * @return const Graphics::AirGridAccess &
			 */
			[[nodiscard]]
			const Graphics::AirGridAccess &
			airGridAccess () const noexcept
			{
				return m_airGridAccess;
			}

			/**
			 * @brief Returns whether the translucent render lists hold anything which floats before the surfaces
			 * (Graphics::RenderableInstance::Abstract::isFloatingOverlay()) [RENDER THREAD].
			 * @return bool
			 */
			[[nodiscard]]
			bool hasFloatingSprites () const noexcept;

			/**
			 * @brief Notes how the scene's sea lets a directional light through, for the lights to carry, and files the
			 * textures of its caustics in the scene's bindless table [RENDER THREAD].
			 * @note Called by the Renderer every frame, BEFORE the bindless table is synchronized: a texture filed here
			 * is in the table of this frame, and the lights carry its slot from the next tick on (updateSeaLight()).
			 * A scene without a sea that declares its water pays one test; a sea at rest gives the absorption alone.
			 */
			void syncSeaLight () noexcept EMEN_EXCLUDES(m_seaLightAccess);

			/**
			 * @brief Returns the scene's bindless texture set (const).
			 * @note Describes every bindless texture the scene uses (RT material textures,
			 * light color projections, environment cubemap). The global
			 * Graphics::BindlessTextureManager reads this to populate its descriptor table for
			 * the active scene — the scene never writes the manager directly.
			 * @return const BindlessTextureSet &
			 */
			[[nodiscard]]
			const BindlessTextureSet &
			bindlessTextureSet () const noexcept
			{
				return m_bindlessTextureSet;
			}

			/**
			 * @brief Returns the scene's bindless texture set (mutable).
			 * @return BindlessTextureSet &
			 */
			[[nodiscard]]
			BindlessTextureSet &
			bindlessTextureSet () noexcept
			{
				return m_bindlessTextureSet;
			}

			/* Post-processing. */

			/**
			 * @brief Sets the per-scene multi-pass post-processing stack.
			 * @param stack The post-process stack to own (moved).
			 */
			void setPostProcessStack (std::unique_ptr< Graphics::PostProcessStack > stack) noexcept;

			/**
			 * @brief Returns the post-process stack, creating an empty one if the scene has none.
			 * @note The camera contract's entry point: a camera that declares a photographic
			 * effect must get it, even in a scene whose author never built a chain. The renderer
			 * calls this once per frame when Component::Camera::requiresPostProcessing() says so,
			 * then lets PostProcessStack::syncCameraEffects() populate it.
			 * @warning RENDER THREAD, or the scene-building thread BEFORE the scene is activated —
			 * same contract as setPostProcessStack(). A scene is built by the logic thread and
			 * only rendered once activated (Manager::newScene() does not activate), so the two
			 * writers never overlap; do not call this on a scene that is being rendered by
			 * another thread.
			 * @return Graphics::PostProcessStack &
			 */
			Graphics::PostProcessStack & requirePostProcessStack () noexcept;

			/**
			 * @brief Publishes whether an enabled effect of the post-process chain provides the indirect diffuse (RTGI)
			 * in the frame being prepared.
			 * @note RENDER THREAD, once per frame, after the frame's effects and their enabled states are final
			 * (Graphics::Renderer). The logic thread reads it at its next cycle (updateIBLDiffuseOwnership()): it never
			 * walks the chain — the rendering thread rebuilds it — nor asks the renderer for its acceleration structure.
			 * @param provided Whether an enabled effect provides the indirect diffuse.
			 */
			void
			publishIndirectDiffuseProvider (bool provided) noexcept
			{
				m_indirectDiffuseProvided.store(provided, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns the per-scene post-process stack (const).
			 * @return const Graphics::PostProcessStack *
			 */
			[[nodiscard]]
			const Graphics::PostProcessStack *
			postProcessStack () const noexcept
			{
				return m_postProcessStack.get();
			}

			/**
			 * @brief Returns the per-scene post-process stack (mutable).
			 * @return Graphics::PostProcessStack *
			 */
			[[nodiscard]]
			Graphics::PostProcessStack *
			postProcessStack () noexcept
			{
				return m_postProcessStack.get();
			}

			/**
			 * @brief Returns whether a post-process stack is set and has effects.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasPostProcessStack () const noexcept
			{
				return m_postProcessStack != nullptr && m_postProcessStack->hasEffects();
			}

			/**
			 * @brief Returns the ACTIVE camera — the photographic authority — or nullptr.
			 * @note SELF-HEALING lifetime contract: the scene holds a WEAK reference guarded by
			 * an internal mutex, so a camera whose entity self-terminated resolves to nullptr —
			 * the photographic effects then dematerialize through the regular per-frame polling
			 * (no-op contract), nothing dangles. The returned shared_ptr keeps the component
			 * alive for the caller's use even if the entity dies mid-frame: hold it for the
			 * duration of the work, do not cache the raw pointer.
			 * @return std::shared_ptr< Component::Camera >
			 */
			[[nodiscard]]
			std::shared_ptr< Component::Camera > activeCamera () const noexcept;

			/**
			 * @brief Performs a camera cut: the camera becomes the rendered point of view
			 * AND the photographic authority (physical camera model).
			 * @note Reroutes the primary video source through the AVConsole, then transfers
			 * the active-camera role. Each camera keeps its own photographic setup
			 * (optics, exposure, DoF/HDR, lens effects): cutting swaps the whole look.
			 * A cut made before the scene is enabled for the first time is honoured at that enable() (the camera is
			 * the one the scene starts on), as a view target set before play starts (AVConsole::Manager::switchPrimaryVideoSource()).
			 * @param camera A reference to the camera smart pointer to cut to.
			 * @return bool Whether the cut succeeded (or is pending until the first enable()).
			 */
			[[nodiscard]]
			bool switchToCamera (const std::shared_ptr< Component::Camera > & camera) noexcept;

			/**
			 * @brief Manually sets the active camera for this scene.
			 * @param camera Pointer to the camera component, or nullptr to clear.
			 */
			void setActiveCamera (const std::shared_ptr< Component::Camera > & camera) noexcept;

			/**
			 * @brief Returns the debug node controller (const).
			 *
			 * NodeController provides keyboard-driven camera control for
			 * debugging and scene exploration.
			 *
			 * @return Const reference to the node controller.
			 *
			 * @note This is a debug utility.
			 *
			 * @see NodeController For control API.
			 */
			[[nodiscard]]
			const NodeController &
			nodeController () const noexcept
			{
				return m_nodeController;
			}

			/**
			 * @brief Returns the debug node controller (mutable).
			 *
			 * Use to attach/detach nodes and configure control parameters.
			 *
			 * @return Mutable reference to the node controller.
			 *
			 * @note This is a debug utility.
			 * @bug Should not be a persistent instance here.
			 *
			 * @see NodeController For control API.
			 */
			[[nodiscard]]
			NodeController & nodeController () noexcept
			{
				return m_nodeController;
			}

			/**
			 * @brief Returns the orbit controller (const).
			 *
			 * OrbitController provides pointer-driven camera orbiting around
			 * a fixed target point (drag to rotate, wheel to dolly).
			 *
			 * @return Const reference to the orbit controller.
			 *
			 * @note Inert until a camera node is attached with OrbitController::controlNode().
			 *
			 * @see OrbitController For control API.
			 */
			[[nodiscard]]
			const OrbitController &
			orbitController () const noexcept
			{
				return m_orbitController;
			}

			/**
			 * @brief Returns the orbit controller (mutable).
			 *
			 * Use to attach/detach the camera node and configure the target,
			 * distance and angles.
			 *
			 * @return Mutable reference to the orbit controller.
			 *
			 * @see OrbitController For control API.
			 */
			[[nodiscard]]
			OrbitController &
			orbitController () noexcept
			{
				return m_orbitController;
			}

			/**
			 * @brief Sets the scene's physical environment properties.
			 *
			 * Configures gravity, air density, and other physical constants
			 * that affect all entities in the scene.
			 *
			 * @param properties New environment properties (e.g., Earth, Moon, custom).
			 *
			 * @see physicalEnvironmentProperties() To query current values.
			 * @see Physics::EnvironmentPhysicalProperties::Earth() For Earth defaults.
			 */
			void
			setEnvironmentPhysicalProperties (const Physics::EnvironmentPhysicalProperties & properties) noexcept
			{
				m_environmentPhysicalProperties = properties;
			}

			/**
			 * @brief Sets what the world box's six walls give a contact (the scene boundary's surface).
			 * @note Same protocol as setEnvironmentPhysicalProperties(): before the scene runs, or from its logic
			 * thread. Default Physics::DefaultStaticWorldContact (the body's own feel dominates).
			 * @param contact A reference to the contact properties (Physics::ContactProperties::isValid()).
			 * @return bool False (and a warning) when refused: nothing changed.
			 */
			bool setBoundaryContactProperties (const Physics::ContactProperties & contact) noexcept;

			/**
			 * @brief Returns what the world box's walls give a contact.
			 * @return const Physics::ContactProperties &
			 */
			[[nodiscard]]
			const Physics::ContactProperties &
			boundaryContactProperties () const noexcept
			{
				return m_boundaryContact;
			}

			/**
			 * @brief Returns what the ground gives a contact: the contact its material (the first layer of the ground's
			 * renderable, once published: Graphics::Renderable::Abstract::isReadyForInstantiation()) declares, else
			 * Physics::DefaultStaticWorldContact.
			 * @note LOGIC thread (the physics step reads it once per step). One surface for the whole ground: a surface
			 * per triangle or per terrain zone is not supported.
			 * @return Physics::ContactProperties
			 */
			[[nodiscard]]
			Physics::ContactProperties groundContactProperties () const noexcept;

			/**
			 * @brief Returns the physical environment properties (const).
			 *
			 * Environment properties include gravity, air density, and other
			 * constants that affect physics simulation.
			 *
			 * @return Const reference to environment properties.
			 *
			 * @see setEnvironmentPhysicalProperties() To modify.
			 * @see Physics::EnvironmentPhysicalProperties For property details.
			 */
			[[nodiscard]]
			const Physics::EnvironmentPhysicalProperties &
			physicalEnvironmentProperties () const noexcept
			{
				return m_environmentPhysicalProperties;
			}

			/**
			 * @brief Returns the physical environment properties (mutable).
			 *
			 * Allows direct modification of individual properties.
			 *
			 * @return Mutable reference to environment properties.
			 *
			 * @see setEnvironmentPhysicalProperties() For bulk assignment.
			 */
			[[nodiscard]]
			Physics::EnvironmentPhysicalProperties &
			physicalEnvironmentProperties () noexcept
			{
				return m_environmentPhysicalProperties;
			}

			/**
			 * @brief Sets the scene's atmospheric medium — the AIR of the scene, the one atmosphere every
			 * volumetric consumer of the air integrates.
			 * @note The water of a sea is declared by the sea level itself (SeaLevelInterface::waterMedium()).
			 *
			 * @note ⚠️ The default is a VACUUM, and it must stay one: a non-zero default would put
			 * fog in every scene of the engine at once.
			 *
			 * @param medium A reference to the medium.
			 *
			 * @see AtmosphericMedium::ClearAir(), AtmosphericMedium::Fog() For presets.
			 */
			void
			setAtmosphericMedium (const AtmosphericMedium & medium) noexcept
			{
				m_atmosphericMedium = medium;
			}

			/**
			 * @brief Returns the scene's atmospheric medium (const).
			 * @return const AtmosphericMedium &
			 */
			[[nodiscard]]
			const AtmosphericMedium &
			atmosphericMedium () const noexcept
			{
				return m_atmosphericMedium;
			}

			/**
			 * @brief Returns the scene's atmospheric medium (mutable).
			 * @return AtmosphericMedium &
			 */
			[[nodiscard]]
			AtmosphericMedium &
			atmosphericMedium () noexcept
			{
				return m_atmosphericMedium;
			}

			/* ============================================================
			 * [CONCEPT: ENTITIES]
			 * Node tree, static entities, modifiers.
			 * ============================================================ */

			/**
			 * @brief Returns the root node of the scene hierarchy.
			 *
			 * All dynamic entities (Nodes) are children of this root.
			 * Use root()->createChild() to add new entities.
			 *
			 * @return Shared pointer to the root node (never null).
			 *
			 * @see Node For entity manipulation.
			 * @see findNode() To search by name.
			 */
			[[nodiscard]]
			std::shared_ptr< Node >
			root () const noexcept
			{
				return m_rootNode;
			}

			/**
			 * @brief Hands out the next entity creation number (0 first, for the root node).
			 * @note Called by AbstractEntity's constructor only.
			 * @return uint64_t
			 */
			[[nodiscard]]
			uint64_t
			allocateEntityNumber () const noexcept
			{
				return m_entityCreationCounter.fetch_add(1, std::memory_order_relaxed);
			}

			/**
			 * @brief Queues a static entity for the next logic cycle and the next publication.
			 * @note Called by StaticEntity::requestLogics() only, once per activation. ANY thread.
			 * @param staticEntity The entity [std::move].
			 */
			void requestStaticEntityLogics (std::weak_ptr< const StaticEntity > staticEntity) const noexcept;

			/**
			 * @brief Asks for a node to be put in its place at the end of every logic cycle, from the next evaluatePoses() on.
			 * @note Called by Node::constrain() only, once per node. ANY thread.
			 * @param node The node [std::move]. It is not kept alive.
			 */
			void requestConstraintSolving (std::weak_ptr< Node > node) const noexcept;

			/**
			 * @brief Asks for the physics joints of a node to be held, from the next physics step on.
			 * @note Called by Node::join() only, once per node. ANY thread.
			 * @param node The node [std::move]. It is not kept alive.
			 */
			void requestPhysicsJoints (std::weak_ptr< Node > node) const noexcept;

			/**
			 * @brief Asks for a character left to fall to be moved on at every logic cycle, from the next evaluatePoses() on.
			 * @note Called by Node::letFall() only, once per node. ANY thread.
			 * @param node The node [std::move]. It is not kept alive.
			 */
			void requestRagdoll (std::weak_ptr< Node > node) const noexcept;

			/**
			 * @brief Throws the bodies around an explosion away from it, awake or asleep: those the physics moves, the characters excepted.
			 * @note It goes through the walls.
			 * @note Thread: as castRay(), the thread that runs the scene's logic, OUTSIDE the physics step.
			 * @param blast The explosion.
			 * @return size_t How many bodies it threw. 0, with an error that tells why, for a blast that means nothing.
			 */
			size_t applyBlast (const Physics::Blast & blast) const noexcept;

			/**
			 * @brief Returns the per-cycle physics recorder of this scene (a measurement tool).
			 * @note Thread-safe: start / stop / status / write from the console thread, sampled by the logic thread.
			 * @return PhysicsRecorder &
			 */
			[[nodiscard]]
			PhysicsRecorder &
			physicsRecorder () noexcept
			{
				return m_physicsRecorder;
			}

			/**
			 * @brief Returns the per-cycle physics digest of this scene (a replay's proof: the same digests, the same bits).
			 * @note Thread-safe: start / stop / take from any thread, sampled by the logic thread after the collisions.
			 * @return PhysicsDigest &
			 */
			[[nodiscard]]
			PhysicsDigest &
			physicsDigest () noexcept
			{
				return m_physicsDigest;
			}

			/**
			 * @brief Searches for a node by name in the hierarchy.
			 *
			 * Performs depth-first search starting from root.
			 * Returns the first match found.
			 *
			 * @param nodeName Name to search for (case-sensitive).
			 * @return Shared pointer to the node, or nullptr if not found.
			 *
			 * @see root() To traverse manually.
			 */
			[[nodiscard]]
			std::shared_ptr< Node > findNode (const std::string & nodeName) const noexcept;

			/**
			 * @brief Removes all child nodes from the root node.
			 *
			 * Destroys the entire node hierarchy except the root.
			 * Static entities are not affected.
			 *
			 * @note Thread-safe via mutex protection.
			 *
			 * @see root() To access the node tree.
			 */
			void resetNodeTree () const noexcept;

			/**
			 * @brief Returns node tree statistics.
			 *
			 * @return Array of [nodeCount, maxDepth].
			 *
			 * @note Debug utility for scene analysis.
			 *
			 * @see getNodeSystemStatistics() For detailed string report.
			 */
			[[nodiscard]]
			std::array< size_t, 2 > getNodeStatistics () const noexcept;

			/**
			 * @brief Returns detailed node system statistics as a formatted string.
			 *
			 * Includes node count, tree depth, and optionally the full hierarchy.
			 *
			 * @param showTree True to include hierarchical tree visualization.
			 * @return Formatted statistics string.
			 *
			 * @note Debug utility for scene analysis.
			 *
			 * @see getNodeStatistics() For raw statistics.
			 */
			[[nodiscard]]
			std::string getNodeSystemStatistics (bool showTree = false) const noexcept;

			/**
			 * @brief Creates a static entity in the scene.
			 *
			 * StaticEntities are optimized for non-moving geometry:
			 * - Stored in a flat map (O(1) lookup by name)
			 * - No parent-child hierarchy overhead
			 * - No physics simulation (can still be collision deflectors)
			 * - World coordinates only (no local transforms)
			 *
			 * Use for buildings, terrain features, static props, etc.
			 * For moving objects, use Node via root()->createChild() instead.
			 *
			 * @note The entity is automatically observed by the Scene for component changes.
			 *
			 * @param name Unique identifier for the entity.
			 * @param coordinates Initial world position and orientation. Default: origin.
			 * @return Shared pointer to the new StaticEntity, or nullptr on failure.
			 *
			 * @see Node For dynamic hierarchical entities.
			 * @see removeStaticEntity() To remove a static entity.
			 */
			[[nodiscard]]
			std::shared_ptr< StaticEntity > createStaticEntity (const std::string & name, const Base::Math::CartesianFrame< float > & coordinates = {}) noexcept;

			/**
			 * @brief Creates a static entity at a specific position with default orientation.
			 *
			 * Convenience overload that creates a CartesianFrame from position only.
			 *
			 * @param name Unique identifier for the entity.
			 * @param position World position for the entity.
			 * @return Shared pointer to the new StaticEntity, or nullptr on failure.
			 *
			 * @see createStaticEntity(const std::string&, const CartesianFrame&) For full transform.
			 */
			[[nodiscard]]
			std::shared_ptr< StaticEntity >
			createStaticEntity (const std::string & name, const Base::Math::Vector< 3, float > & position) noexcept
			{
				return this->createStaticEntity(name, Base::Math::CartesianFrame< float >{position});
			}

			/**
			 * @brief Removes a static entity from the scene by name.
			 *
			 * Performs cleanup:
			 * 1. Stops observing the entity
			 * 2. Removes from physics octree
			 * 3. Clears entity components
			 * 4. Erases from entity map
			 * 5. Removes from the draw table
			 *
			 * @param name Name of the entity to remove.
			 * @return True if entity was found and removed, false if not found.
			 *
			 * @see createStaticEntity() To add entities.
			 * @see findStaticEntity() To check existence.
			 */
			bool removeStaticEntity (const std::string & name) noexcept;

			/**
			 * @brief Finds a static entity by name.
			 *
			 * O(log n) lookup in the entity map.
			 *
			 * @param staticEntityName Name to search for (case-sensitive).
			 * @return Shared pointer to the entity, or nullptr if not found.
			 *
			 * @note Always check for nullptr return!
			 *
			 * @see createStaticEntity() To add new entities.
			 * @see forEachStaticEntities() For iteration.
			 */
			[[nodiscard]]
			std::shared_ptr< StaticEntity >
			findStaticEntity (const std::string & staticEntityName) const noexcept
			{
				const Base::MutexLock lock{m_staticEntitiesAccess};

				const auto staticEntityIt = m_staticEntities.find(staticEntityName);

				if ( staticEntityIt == m_staticEntities.end() )
				{
					return nullptr;
				}

				return staticEntityIt->second;
			}

			/**
			 * @brief Iterates all static entities with thread-safe callback.
			 *
			 * Holds the static entity mutex during iteration.
			 *
			 * @tparam function_t Callable with signature: void(const StaticEntity&)
			 * @param process Callback receiving each entity by reference.
			 *
			 * @see findStaticEntity() For lookup by name.
			 */
			template< typename function_t >
			void
			forEachStaticEntities (function_t && process) const noexcept
				requires (std::is_invocable_v< function_t, const StaticEntity & >)
			{
				const Base::MutexLock lock{m_staticEntitiesAccess};

				for ( const auto & entity : m_staticEntities | std::views::values )
				{
					process(*entity);
				}
			}

			/**
			 * @brief Iterates all static entities with thread-safe callback, for a caller that changes them.
			 * @note Holds the static entity mutex during iteration. Before this overload, three callers
			 * (the editor, ModelViewer, projet-alpha's asset loader) const_cast'ed the entities of the const one.
			 * @tparam function_t Callable with signature: void(StaticEntity&)
			 * @param process Callback receiving each entity by reference.
			 */
			template< typename function_t >
			void
			forEachStaticEntities (function_t && process) noexcept
				requires (std::is_invocable_v< function_t, StaticEntity & >)
			{
				const Base::MutexLock lock{m_staticEntitiesAccess};

				for ( const auto & entity : m_staticEntities | std::views::values )
				{
					process(*entity);
				}
			}

			/**
			 * @brief Returns detailed static entity statistics as a formatted string.
			 *
			 * Includes entity count and optionally the full entity list.
			 *
			 * @param showTree True to include entity list visualization.
			 * @return Formatted statistics string.
			 *
			 * @note Debug utility for scene analysis.
			 */
			[[nodiscard]]
			std::string getStaticEntitySystemStatistics (bool showTree = false) const noexcept;

			/**
			 * @brief Iterates all scene modifiers (force fields, wind zones, etc.).
			 *
			 * Automatically locks weak_ptr and skips expired modifiers. The order is ModifierKey's: the same on every run
			 * and OS, so the forces a body receives are summed in the same order.
			 *
			 * @tparam function_t Callable with signature: void(const AbstractModifier&)
			 * @param process Callback receiving each valid modifier.
			 *
			 * @see Component::AbstractModifier For modifier interface.
			 */
			template< typename function_t >
			void
			forEachModifiers (function_t && process) const noexcept
				requires (std::is_invocable_v< function_t, const Component::AbstractModifier & >)
			{
				for ( const auto & entry : m_modifiers )
				{
					if ( const auto modifier = entry.second.lock() )
					{
						/* NOTE: called once per modifier: never forwarded. */
						process(*modifier);
					}
					else
					{
						Tracer::debug(ClassId, "Dead modifier in the scene modifier list!");
					}
				}
			}

			/* ============================================================
			 * [CONCEPT: RENDERING]
			 * Render targets, scene visuals, rendering pipeline.
			 * ============================================================ */

			/**
			 * @brief Sets the scene background (skybox, procedural sky, etc.).
			 *
			 * The background is rendered behind all other scene content.
			 * Changes take effect immediately after registerSceneVisualComponents().
			 *
			 * @param background Shared pointer to the background, or nullptr to clear.
			 *
			 * @todo Pass the render target as a reference instead of shared_ptr.
			 *
			 * @see background() To query current background.
			 * @see Graphics::Renderable::AbstractBackground For background interface.
			 */
			void setBackground (const std::shared_ptr< Graphics::Renderable::AbstractBackground > & background) noexcept;

			/**
			 * @brief Pushes the ambient light properties and the environment luminance to every
			 * render target view UBO (main view, render-to-view and render-to-texture targets).
			 * @note The environment luminance, in nits, comes from the scene background (1.0,
			 * neutral, without background) and scales every IBL contribution in the shaders.
			 */
			void refreshAmbientLightProperties () const noexcept;

			/**
			 * @brief Derives the scene lighting from the background photometric description
			 * (OPT-IN — nothing is applied without this call, full manual stays the default).
			 * @note The ambient stage feeds the LightSet with the background average color and
			 * ambient illuminance (lux); the stars stage creates one static entity holding a
			 * DirectionalLight per celestial body (color, illuminance in lux, direction), the
			 * first one becoming the scene main directional light. When the background resource
			 * is still loading, the application is deferred until its manifest is parsed.
			 * @param options The non-photometric options (stages, shadow mapping). Default, all
			 * stages, no shadow mapping.
			 * @return bool True if the application was done or scheduled.
			 */
			bool applyBackgroundLighting (const BackgroundLightingOptions & options = {}) noexcept;

			/**
			 * @brief Returns the current scene background.
			 *
			 * @return Shared pointer to the background, or nullptr if none set.
			 *
			 * @see setBackground() To modify.
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::Renderable::AbstractBackground >
			background () const noexcept
			{
				return m_backgroundResource;
			}

			/**
			 * @brief Sets the current environment cubemap for IBL.
			 * @note This replaces any cubemap previously set by setDefaultEnvironmentCubemap or by a background.
			 * @param cubemap Shared pointer to the environment cubemap. Ignored if nullptr.
			 */
			void
			setEnvironmentCubemap (const std::shared_ptr< Graphics::TextureResource::TextureCubemap > & cubemap) noexcept
			{
				m_environmentCubemap = cubemap;
				m_bindlessTextureSet.setEnvironmentCubemap(cubemap);
			}

			/**
			 * @brief Returns the current environment cubemap for IBL.
			 * @note Always returns a valid cubemap (never nullptr) if default was properly set.
			 * @return Shared pointer to the environment cubemap.
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::TextureResource::TextureCubemap >
			environmentCubemap () const noexcept
			{
				return m_environmentCubemap;
			}

			/**
			 * @brief Sets the scene terrain (ground/landscape).
			 *
			 * Ground provides ground collision and height queries for
			 * entities and physics simulation. The renderable is extracted
			 * through asRenderable() (no RTTI) when the interface is also a
			 * Graphics::Renderable::Abstract; it shares the level's ownership.
			 *
			 * @param ground Shared pointer to the terrain, or nullptr to clear.
			 *
			 * @see ground() To query current terrain.
			 * @see GroundLevelInterface For terrain interface.
			 */
			void
			setGroundLevel (const std::shared_ptr< GroundLevelInterface > & ground) noexcept
			{
				m_groundLevel = ground;
				m_groundLevelRenderable = renderableOf(ground);

				this->leaveGround();

				this->presentGroundToSea();

				this->registerSceneVisualComponents();
			}

			/**
			 * @brief Returns the current scene terrain physics interface.
			 *
			 * @return Shared pointer to the terrain physics, or nullptr if none set.
			 *
			 * @see setGround() To modify.
			 */
			[[nodiscard]]
			std::shared_ptr< GroundLevelInterface >
			groundLevel () const noexcept
			{
				return m_groundLevel;
			}

			/** @brief What a ray met first (castRay()). */
			struct RayHit final
			{
				/** @brief The entity met; null for the ground. */
				std::shared_ptr< AbstractEntity > entity;
				/** @brief Where, in world space. */
				Base::Math::Vector< 3, float > point;
				/** @brief The surface's normal there, toward the ray's origin. */
				Base::Math::Vector< 3, float > normal;
				/** @brief How far from the ray's origin, metres. */
				float distance{0.0F};
			};

			/** @brief The longest ray castRay() follows, metres: a longer one is cut there. */
			static constexpr float MaxRayDistance{10000.0F};

			/**
			 * @brief Casts a ray through the PHYSICS world of the scene and returns what it meets first: the ground's
			 * triangles and every collidable entity with a collision model — the static solids, the bodies, the
			 * kinematic characters (2026-11-22; a direct-hit weapon, a line of sight).
			 * @note The same shapes the bodies collide with: what has no collision model is not met (a visual, a
			 * decorative tree). A TRIANGLE — the ground's, a mesh's — is met exactly (segment against triangle), from
			 * its front only as for the bodies (a two-sided mesh from both); a convex shape — a capsule, a box, a
			 * sphere — by a point swept by the solver's narrow phase. A shape the ray STARTS inside is not met (the ray
			 * leaves it).
			 * @note The ray is followed in stretches of 32 m, each with its own small box of triangles to visit: the
			 * first stretch that meets something ends it.
			 * @note Thread: the thread that runs the scene's logic, OUTSIDE the physics step — it takes the physics
			 * octree's lock. Called from inside the step (a contact handler run under it) it is refused, with an
			 * error: the step's own events are emitted after it, where a ray may be cast.
			 * @param origin Where the ray starts, in world space.
			 * @param direction Where it goes, any length.
			 * @param maxDistance How far it is followed, metres (> 0; beyond MaxRayDistance it is cut there).
			 * @param ignored An entity the ray passes through (the one that casts it), or null.
			 * @return std::optional< RayHit > Nothing when the ray meets nothing, or for an origin, a direction or a
			 * distance that is not finite, a zero direction, a distance that is not positive.
			 */
			[[nodiscard]]
			std::optional< RayHit > castRay (const Base::Math::Vector< 3, float > & origin, const Base::Math::Vector< 3, float > & direction, float maxDistance, const AbstractEntity * ignored = nullptr) const noexcept;

			/**
			 * @brief Finds the ground above or under places of the world, all at once: under the feet of a character, its wheels, its shadow.
			 * @note What a body stands on: the ground, and every collidable entity with a collision model, still or moving — a step, a crate, a
			 * lift. A CHARACTER is no ground, and hides none: one looks through it. Nor is what the characters go through
			 * (AbstractEntity::setPassedByCharacters()).
			 * @note The shapes and the rules of castRay(), from above. What may be met is gathered once, in the box of the places alone: they
			 * are meant to be near each other.
			 * @note Thread: as castRay(), the thread that runs the scene's logic, OUTSIDE the physics step.
			 * @param places The places, in world space.
			 * @param reach How far above and under each place the ground counts, metres (> 0; beyond half of MaxRayDistance it is cut there).
			 * @param ignored An entity that is no ground (the one that stands), or null.
			 * @param grounds Receives the ground of each place, in the same order: the first one met from above, or nothing. Nothing as well for a
			 * place or a reach that is not finite, and for a reach that is not positive.
			 */
			void groundUnder (std::span< const Base::Math::Vector< 3, float > > places, float reach, const AbstractEntity * ignored, std::span< std::optional< Base::Animation::GroundPoint< float > > > grounds) const noexcept;

			/** @brief A solid put somewhere, to ask what it meets there (wallDepths()). */
			struct PlacedShape final
			{
				/** @brief Its shape, not a triangle mesh. The caller keeps it alive. */
				const Physics::CollisionModelInterface * shape{nullptr};
				/** @brief Where it is, in world space. */
				Base::Math::CartesianFrame< float > frame;
				/** @brief Where its middle was just before: the wall it went through on the way counts, however thin. Nothing: only where it is. */
				std::optional< Base::Math::Vector< 3, float > > from{std::nullopt};
			};

			/**
			 * @brief Finds how deep solids are in the walls around them, all at once: the parts of a character whose death is played against one.
			 * @note A wall: what does not move (hasMovableAbility()) and the ground, where they are too steep to stand on: more than 45 degrees, a ceiling. What a solid lies
			 * on is none, however deep it is in it.
			 * @note What may be met is gathered once, in the box of the solids alone: they are meant to be near each other.
			 * @note Thread: as castRay(), the thread that runs the scene's logic, OUTSIDE the physics step.
			 * @param shapes The solids.
			 * @param depths Receives the depth of each one, in the same order, in metres: under 0 for one closer than the margin of the contacts (2 cm), nothing for one that is
			 * clear, has no shape, or whose place is not finite. For one whose middle went through a wall, how far its front is from the face it went through.
			 */
			void wallDepths (std::span< const PlacedShape > shapes, std::span< std::optional< float > > depths) const noexcept;

			/** @brief A surface found around a point (surfaceNear()). */
			struct Surface final
			{
				/** @brief The entity which carries it; null for the ground. */
				std::shared_ptr< AbstractEntity > entity;
				/** @brief Its point the nearest to the one asked, in world space. */
				Base::Math::Vector< 3, float > point;
				/** @brief Its unit normal there, toward the point asked: the mean over the width asked. */
				Base::Math::Vector< 3, float > normal;
			};

			/**
			 * @brief Finds the nearest surface around a point among what does not move: the ground, a wall, a slope, a ceiling. What an
			 * explosion bursts against.
			 * @note The shapes and the rules of castRay(). What moves (hasMovableAbility()) is no surface, nor is what is narrower than the width
			 * asked: a pole, a crate. Three of eight points around it must lie on it, so the edge of a wall still counts.
			 * @note Up to a few dozen rays, over candidates gathered once: for an event, not for every cycle of every entity.
			 * @note Thread: as castRay(), the thread that runs the scene's logic, OUTSIDE the physics step.
			 * @param point A reference to the point, in world space.
			 * @param reach How far the surface may be, metres (> 0; beyond MaxRayDistance it is cut there).
			 * @param width How far from its nearest point it must still be there, metres (> 0).
			 * @return std::optional< Surface > Nothing without such a surface, or for a value that is not finite or not positive.
			 */
			[[nodiscard]]
			std::optional< Surface > surfaceNear (const Base::Math::Vector< 3, float > & point, float reach, float width) const noexcept;

			/**
			 * @brief Returns the current scene terrain renderable.
			 *
			 * @return Shared pointer to the terrain renderable, or nullptr if none set.
			 *
			 * @see setGround() To modify.
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::Renderable::Abstract >
			groundLevelRenderable () const noexcept
			{
				return m_groundLevelRenderable;
			}

			/**
			 * @brief Returns the renderable instance backing the scene ground level.
			 *
			 * The ground, the sea and the background are scene VISUAL COMPONENTS, not entities,
			 * so their renderable instances are not reachable through the node tree. This exposes
			 * the ground's so that per-instance switches — the TBN-space debug visualization,
			 * shadow casting/receiving — can be driven from outside the scene.
			 *
			 * @return Shared pointer to the ground renderable instance, or nullptr if no ground
			 * level is set or it has not been registered yet.
			 *
			 * @see seaLevelRenderableInstance()
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::RenderableInstance::Abstract >
			groundLevelRenderableInstance () const noexcept
			{
				if ( m_sceneVisualComponents[GroundVisualIndex] == nullptr )
				{
					return nullptr;
				}

				return m_sceneVisualComponents[GroundVisualIndex]->getRenderableInstance();
			}

			/**
			 * @brief Returns the renderable instance backing the scene sea level.
			 * @return Shared pointer to the sea renderable instance, or nullptr if no sea level
			 * is set or it has not been registered yet.
			 * @see groundLevelRenderableInstance()
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::RenderableInstance::Abstract >
			seaLevelRenderableInstance () const noexcept
			{
				if ( m_sceneVisualComponents[SeaLevelVisualIndex] == nullptr )
				{
					return nullptr;
				}

				return m_sceneVisualComponents[SeaLevelVisualIndex]->getRenderableInstance();
			}

			/**
			 * @brief Keeps the sea level out of the point, spot and line lights (false), or lets them light it (true, the
			 * default): the sun, the ambient and the sky still light it (RenderableInstance::Abstract::
			 * setPunctualLightingEnabled()).
			 * @note Owner, 2026-11-01 (an island city): lit forward, a sea is redrawn once per lamp in reach — 9 ms a frame
			 * at night in `city`. The scene RECORDS it and applies it every time it creates the sea's instance
			 * (registerSceneVisualComponents(): at the first enable(), and again when the background changes). That
			 * instance does not exist before the scene is enabled.
			 * @pre Called while the scene is built (before enable()): a sea instance already created keeps its state until
			 * it is re-created (the render thread reads the flag; changing it live would race).
			 * @param enabled The state.
			 */
			void
			setSeaLevelPunctualLighting (bool enabled) noexcept
			{
				m_seaLevelPunctualLighting.store(enabled, std::memory_order_release);
			}

			/**
			 * @brief Sets the scene water level surface.
			 *
			 * SeaLevel provides water plane rendering with reflections
			 * and refraction effects. The renderable is extracted
			 * through asRenderable() (no RTTI) when the interface is also a
			 * Graphics::Renderable::Abstract; it shares the level's ownership.
			 *
			 * @param seaLevel Shared pointer to the water surface, or nullptr to clear.
			 *
			 * @see seaLevel() To query current water level.
			 * @see SeaLevelInterface For water interface.
			 */
			void
			setSeaLevel (const std::shared_ptr< SeaLevelInterface > & seaLevel) noexcept
			{
				m_seaLevel = seaLevel;
				m_seaLevelRenderable = renderableOf(seaLevel);

				this->presentGroundToSea();

				this->registerSceneVisualComponents();
			}

			/**
			 * @brief Returns the current water level physics interface.
			 *
			 * @return Shared pointer to the water surface physics, or nullptr if none set.
			 *
			 * @see setSeaLevel() To modify.
			 */
			[[nodiscard]]
			std::shared_ptr< SeaLevelInterface >
			seaLevel () const noexcept
			{
				return m_seaLevel;
			}

			/**
			 * @brief Sets whether the scene's sea acts on the light that goes under it: the absorption along the light's
			 * own path and the caustics of the waves, on every directional light (syncSeaLight()) [THREAD-SAFE].
			 * @note On by default. Off, what lies under the sea level is lit as in the air: the comparison the look is
			 * judged with.
			 * @param enabled The state.
			 */
			void
			enableSeaLight (bool enabled) noexcept
			{
				m_seaLightEnabled.store(enabled, std::memory_order_release);
			}

			/**
			 * @brief Returns how far the listener is under the sea for the sound: 0 in the air, 1 fully under the level,
			 * between the two across the sea's transition depth (SeaSoundSettings::transitionDepth).
			 * @note ANY THREAD. The answer of the last logic cycle.
			 * @return float
			 */
			[[nodiscard]]
			float
			listenerImmersion () const noexcept
			{
				return m_listenerImmersion.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Returns what lies between a sound source at a place and the listener, beyond the listener's own
			 * medium: the scene's sea when its surface is between the two.
			 * @note The source's immersion (the same function of the depth as the listener's, 0 in the air to 1 under
			 * the level) against the listener's: fully on opposite sides, the sea's crossing gains
			 * (SeaSoundSettings::crossingGain, crossingGainHF); on the same side, a clear path; between the two, the
			 * gains blended geometrically (in decibels) by the difference of the two immersions — continuous when
			 * either one crosses the surface. A scene without a sea answers a clear path.
			 * @note LOGIC THREAD (the sea level, as updateSeaSound()). The listener's immersion is the last cycle's.
			 * @param worldPosition A reference to the source's position. A non-finite one answers a clear path.
			 * @return Audio::SoundPath
			 */
			[[nodiscard]]
			Audio::SoundPath soundPathAt (const Base::Math::Vector< 3, float > & worldPosition) const noexcept;

			/**
			 * @brief Returns whether the scene's sea acts on the light that goes under it [THREAD-SAFE].
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isSeaLightEnabled () const noexcept
			{
				return m_seaLightEnabled.load(std::memory_order_acquire);
			}

			/**
			 * @brief Returns the sea of the scene as the views carry it to the materials: its level at rest, and its
			 * waves when its surface moves (what syncSeaLight() last noted: the slots of the displacement cascades and
			 * of the shelter map, the sheltered shares, the heights of the waves).
			 * @note The waves are copied under their lock: the render thread reads them for the views of a frame, the
			 * console for getSea(). They are the ones of the last frame which drew the sea.
			 * @return Graphics::ViewSea Without a sea: not present, no texture.
			 */
			[[nodiscard]]
			Graphics::ViewSea viewSea () const noexcept EMEN_EXCLUDES(m_seaLightAccess);

			/**
			 * @brief Returns how the land calms the scene's sea, or nothing without a sea the land calms.
			 * @return std::optional< SeaShelterSettings >
			 */
			[[nodiscard]]
			std::optional< SeaShelterSettings >
			seaShelterSettings () const noexcept
			{
				return m_seaLevel != nullptr ? m_seaLevel->shelterSettings() : std::nullopt;
			}

			/**
			 * @brief Changes how the land calms the scene's sea, and presents the ground to it again when the
			 * passage or the fade changed (the sea builds its shelter map anew: a bounded computation, synchronous).
			 * @note Under the scene's exclusive access, as setGroundLevel().
			 * @param settings The new values.
			 * @return bool False when the scene has no sea the land calms, or when the sea refuses the values.
			 */
			[[nodiscard]]
			bool
			setSeaShelterSettings (const SeaShelterSettings & settings) noexcept
			{
				if ( m_seaLevel == nullptr )
				{
					return false;
				}

				const auto previous = m_seaLevel->shelterSettings();

				if ( !previous.has_value() || !m_seaLevel->setShelterSettings(settings) )
				{
					return false;
				}

				/* NOTE: An exact comparison on purpose: any change of either rebuilds the map. */
				if ( previous->minimumPassage != settings.minimumPassage || previous->fade != settings.fade )
				{
					this->presentGroundToSea();
				}

				return true;
			}

			/**
			 * @brief Returns the current water level renderable.
			 *
			 * @return Shared pointer to the water surface renderable, or nullptr if none set.
			 *
			 * @see setSeaLevel() To modify.
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::Renderable::Abstract >
			seaLevelRenderable () const noexcept
			{
				return m_seaLevelRenderable;
			}

			/**
			 * @brief Creates a 2D shadow map render target for directional/spotlights.
			 *
			 * Shadow maps are depth-only textures rendered from a light's perspective.
			 * Use for directional lights (orthographic) or spotlights (perspective).
			 *
			 * @param name Unique name for the virtual video device (must not exist).
			 * @param resolution Shadow map size in pixels (width = height).
			 * @param viewDistance Maximum shadow casting distance in meters.
			 * @param isOrthographicProjection True for directional lights, false for spotlights.
			 * @return Shared pointer to the shadow map, or nullptr on failure.
			 *
			 * @todo Get the view distance value from settings.
			 *
			 * @see createRenderToCubicShadowMap() For point lights.
			 * @see LightSet For shadow map usage.
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::RenderTarget::ShadowMap< Graphics::ViewMatrices2DUBO > > createRenderToShadowMap (const std::string & name, uint32_t resolution, float viewDistance, bool isOrthographicProjection) noexcept;

			/**
			 * @brief Creates a cubic shadow map render target for point lights.
			 *
			 * Cubic shadow maps capture depth in all 6 directions, enabling
			 * omnidirectional shadow casting from point lights.
			 *
			 * @param name Unique name for the virtual video device (must not exist).
			 * @param resolution Cubemap face size in pixels.
			 * @param viewDistance Maximum shadow casting distance in meters.
			 * @return Shared pointer to the cubic shadow map, or nullptr on failure.
			 *
			 * @todo Get the view distance value from settings.
			 *
			 * @see createRenderToShadowMap() For directional/spotlights.
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::RenderTarget::ShadowMap< Graphics::ViewMatrices3DUBO > > createRenderToCubicShadowMap (const std::string & name, uint32_t resolution, float viewDistance) noexcept;

			/**
			 * @brief Creates a cascaded shadow map render target for directional lights.
			 *
			 * Cascaded Shadow Maps (CSM) divide the view frustum into multiple cascades,
			 * each with its own shadow map. This provides high-quality shadows near the
			 * camera while covering large distances with lower resolution in the distance.
			 *
			 * @param name Unique name for the virtual video device (must not exist).
			 * @param resolution Shadow map resolution (same for all cascades).
			 * @param viewDistance Maximum shadow casting distance in meters.
			 * @param cascadeCount Number of cascades (1-4). Default is 4.
			 * @param lambda Split factor (0 = linear, 1 = logarithmic, 0.5 = balanced). Default is 0.5.
			 * @return Shared pointer to the cascaded shadow map, or nullptr on failure.
			 *
			 * @see createRenderToShadowMap() For classic single shadow map.
			 * @see Graphics::ViewMatricesCascadedUBO For cascade matrix management.
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::RenderTarget::ShadowMap< Graphics::ViewMatricesCascadedUBO > > createRenderToCascadedShadowMap (const std::string & name, uint32_t resolution, float viewDistance, uint32_t cascadeCount = Graphics::MaxCascadeCount, float lambda = Graphics::DefaultCascadeLambda) noexcept;

			/**
			 * @brief Creates a 2D render-to-texture target for off-screen rendering.
			 *
			 * Useful for mirrors, security cameras, portals, minimaps, etc.
			 * The texture can be sampled in shaders after rendering.
			 *
			 * @param name Unique name for the virtual video device (must not exist).
			 * @param width Texture width in pixels.
			 * @param height Texture height in pixels.
			 * @param colorCount Number of color attachments (1-4).
			 * @param viewDistance Maximum render distance in meters.
			 * @param isOrthographicProjection True for 2D/UI, false for 3D perspective.
			 * @return Shared pointer to the texture target, or nullptr on failure.
			 *
			 * @todo Get the view distance value from settings.
			 *
			 * @see createRenderToCubemap() For environment mapping.
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::RenderTarget::Texture< Graphics::ViewMatrices2DUBO > > createRenderToTexture2D (const std::string & name, uint32_t width, uint32_t height, uint32_t colorCount, float viewDistance, bool isOrthographicProjection) noexcept;

			/**
			 * @brief Returns the scene's imposter bake target, created on first use. Thread-safe.
			 * @note ONE per scene: every bake queues on it, one per rendered frame (Graphics::RenderTarget::ImposterBake).
			 * It joins the render-to-texture list only — never the AV console, whose registration would prepare every
			 * renderable instance of the scene for its render pass.
			 * @param size The pixel size of the atlases it bakes (fixed by the first call).
			 * @return std::shared_ptr< Graphics::RenderTarget::ImposterBake > nullptr on failure.
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::RenderTarget::ImposterBake > imposterBakeTarget (uint32_t size) noexcept;

			/**
			 * @brief Returns the scene's imposter bake target if one was created, nullptr otherwise. Thread-safe.
			 * @return std::shared_ptr< Graphics::RenderTarget::ImposterBake >
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::RenderTarget::ImposterBake >
			existingImposterBakeTarget () const noexcept
			{
				const Base::MutexLock lock{m_renderToTextureAccess};

				return m_imposterBake;
			}

			/**
			 * @brief Creates a cubemap render-to-texture target for environment mapping.
			 *
			 * Renders the scene in all 6 directions for dynamic reflections,
			 * skybox generation, or environment probes.
			 *
			 * @param name Unique name for the virtual video device (must not exist).
			 * @param size Cubemap face size in pixels.
			 * @param colorCount Number of color attachments (1-4).
			 * @param viewDistance Maximum render distance in meters.
			 * @param isOrthographicProjection Usually false for cubemaps.
			 * @return Shared pointer to the cubemap target, or nullptr on failure.
			 *
			 * @todo Get the view distance value from settings.
			 *
			 * @see createRenderToTexture2D() For planar reflections.
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::RenderTarget::Texture< Graphics::ViewMatrices3DUBO > > createRenderToCubemap (const std::string & name, uint32_t size, uint32_t colorCount, float viewDistance, bool isOrthographicProjection, uint32_t colorBits = 16U) noexcept;

			/**
			 * @brief Executes a function with thread-safe access to all shadow maps.
			 *
			 * Holds the shadow map mutex while executing the callback.
			 * Use for batch operations on all shadow maps.
			 *
			 * @tparam function_t Callable with signature: void(const RenderTargetAccessList&)
			 * @param process Callback receiving the shadow map list.
			 *
			 * @see forEachRenderToShadowMap() For per-target iteration.
			 */
			template< typename function_t >
			void
			withRenderToShadowMaps (function_t && process) const noexcept
				requires (std::is_invocable_v< function_t, const RenderTargetAccessList & >)
			{
				const Base::MutexLock lock{m_renderToShadowMapAccess};

				std::forward< function_t >(process)(m_renderToShadowMaps);
			}

			/**
			 * @brief Iterates all shadow maps with thread-safe per-target callback.
			 *
			 * Automatically locks the weak_ptr and skips expired targets
			 * (with debug warning).
			 *
			 * @tparam function_t Callable with signature: void(const shared_ptr<RenderTarget::Abstract>&)
			 * @param process Callback receiving each valid shadow map.
			 *
			 * @see withRenderToShadowMaps() For batch access.
			 */
			template< typename function_t >
			void
			forEachRenderToShadowMap (function_t && process) const noexcept
				requires (std::is_invocable_v< function_t, const std::shared_ptr< Graphics::RenderTarget::Abstract > & >)
			{
				/* ⚠️⚠️ The list is SNAPSHOT under its lock and processed WITHOUT it: the callbacks reach deep into the
				 * scene (the render thread prepares a target — Scene::populateRenderLists() takes the node and the
				 * static-entity locks), while the logic thread reaches this list from INSIDE those locks
				 * (SkyFollowsSun → refreshAmbientLightProperties() → here, under the node lock). Held across the
				 * callback, the two orders crossed: a deadlock, the `terrain` forest frozen one second after its
				 * start as soon as its imposter bake target joined this list (2026-09-23). */
				std::vector< std::shared_ptr< Graphics::RenderTarget::Abstract > > renderTargets;

				{
					const Base::MutexLock lock{m_renderToShadowMapAccess};

					renderTargets = Scene::liveRenderTargets(m_renderToShadowMaps, "shadow map");
				}

				for ( const auto & renderTarget : renderTargets )
				{
					process(renderTarget);
				}
			}

			/**
			 * @brief Returns the live targets of a render-target list.
			 * @pre The caller holds the list's mutex (the analysis checks the caller: it passes the guarded list).
			 * @param list A reference to the list.
			 * @param label The kind of target, for the trace of an expired one.
			 * @return std::vector< std::shared_ptr< Graphics::RenderTarget::Abstract > >
			 */
			[[nodiscard]]
			static
			std::vector< std::shared_ptr< Graphics::RenderTarget::Abstract > >
			liveRenderTargets (const RenderTargetAccessList & list, const char * label) noexcept
			{
				std::vector< std::shared_ptr< Graphics::RenderTarget::Abstract > > targets;
				targets.reserve(list.size());

				for ( const auto & renderTargetWeak : list )
				{
					if ( auto renderTarget = renderTargetWeak.lock() )
					{
						targets.emplace_back(std::move(renderTarget));
					}
					else
					{
						TraceDebug{ClassId} << "Dead RenderTarget in the scene " << label << " list!";
					}
				}

				return targets;
			}

			/**
			 * @brief Executes a function with thread-safe access to all texture targets.
			 *
			 * Holds the texture target mutex while executing the callback.
			 * Use for batch operations on all render-to-texture targets.
			 *
			 * @tparam function_t Callable with signature: void(const RenderTargetAccessList&)
			 * @param process Callback receiving the texture target list.
			 *
			 * @see forEachRenderToTexture() For per-target iteration.
			 */
			template< typename function_t >
			void
			withRenderToTextures (function_t && process) const noexcept
				requires (std::is_invocable_v< function_t, const RenderTargetAccessList & >)
			{
				const Base::MutexLock lock{m_renderToTextureAccess};

				std::forward< function_t >(process)(m_renderToTextures);
			}

			/**
			 * @brief Iterates all texture targets with thread-safe per-target callback.
			 *
			 * Automatically locks the weak_ptr and skips expired targets
			 * (with debug warning).
			 *
			 * @tparam function_t Callable with signature: void(const shared_ptr<RenderTarget::Abstract>&)
			 * @param process Callback receiving each valid texture target.
			 *
			 * @todo Pass the render target as a reference instead of shared_ptr.
			 *
			 * @see withRenderToTextures() For batch access.
			 */
			template< typename function_t >
			void
			forEachRenderToTexture (function_t && process) const noexcept
				requires (std::is_invocable_v< function_t, const std::shared_ptr< Graphics::RenderTarget::Abstract > & >)
			{
				/* ⚠️⚠️ The list is SNAPSHOT under its lock and processed WITHOUT it: the callbacks reach deep into the
				 * scene (the render thread prepares a target — Scene::populateRenderLists() takes the node and the
				 * static-entity locks), while the logic thread reaches this list from INSIDE those locks
				 * (SkyFollowsSun → refreshAmbientLightProperties() → here, under the node lock). Held across the
				 * callback, the two orders crossed: a deadlock, the `terrain` forest frozen one second after its
				 * start as soon as its imposter bake target joined this list (2026-09-23). */
				std::vector< std::shared_ptr< Graphics::RenderTarget::Abstract > > renderTargets;

				{
					const Base::MutexLock lock{m_renderToTextureAccess};

					renderTargets = Scene::liveRenderTargets(m_renderToTextures, "texture");
				}

				for ( const auto & renderTarget : renderTargets )
				{
					process(renderTarget);
				}
			}

			/**
			 * @brief Executes a function with thread-safe access to all view targets.
			 *
			 * Holds the view target mutex while executing the callback.
			 * Use for batch operations on all render-to-view targets.
			 *
			 * @tparam function_t Callable with signature: void(const RenderTargetAccessList&)
			 * @param process Callback receiving the view target list.
			 *
			 * @see forEachRenderToView() For per-target iteration.
			 */
			template< typename function_t >
			void
			withRenderToViews (function_t && process) const noexcept
				requires (std::is_invocable_v< function_t, const RenderTargetAccessList & >)
			{
				const Base::MutexLock lock{m_renderToViewAccess};

				std::forward< function_t >(process)(m_renderToViews);
			}

			/**
			 * @brief Iterates all view targets with thread-safe per-target callback.
			 *
			 * Automatically locks the weak_ptr and skips expired targets
			 * (with debug warning).
			 *
			 * @tparam function_t Callable with signature: void(const shared_ptr<RenderTarget::Abstract>&)
			 * @param process Callback receiving each valid view target.
			 *
			 * @todo Pass the render target as a reference instead of shared_ptr.
			 *
			 * @see withRenderToViews() For batch access.
			 */
			template< typename function_t >
			void
			forEachRenderToView (function_t && process) const noexcept
				requires (std::is_invocable_v< function_t, const std::shared_ptr< Graphics::RenderTarget::Abstract > & >)
			{
				/* ⚠️⚠️ The list is SNAPSHOT under its lock and processed WITHOUT it: the callbacks reach deep into the
				 * scene (the render thread prepares a target — Scene::populateRenderLists() takes the node and the
				 * static-entity locks), while the logic thread reaches this list from INSIDE those locks
				 * (SkyFollowsSun → refreshAmbientLightProperties() → here, under the node lock). Held across the
				 * callback, the two orders crossed: a deadlock, the `terrain` forest frozen one second after its
				 * start as soon as its imposter bake target joined this list (2026-09-23). */
				std::vector< std::shared_ptr< Graphics::RenderTarget::Abstract > > renderTargets;

				{
					const Base::MutexLock lock{m_renderToViewAccess};

					renderTargets = Scene::liveRenderTargets(m_renderToViews, "view");
				}

				for ( const auto & renderTarget : renderTargets )
				{
					process(renderTarget);
				}
			}

			/**
			 * @brief Updates GPU resources immediately before rendering.
			 *
			 * Synchronizes CPU-side data with GPU memory for:
			 * - Shadow maps (if enabled)
			 * - Render-to-texture targets (if enabled)
			 * - View matrices and uniforms
			 *
			 * @param shadowMapEnabled True to update shadow map resources.
			 * @param renderToTextureEnabled True to update texture render targets.
			 *
			 * @note Called by the Core engine between processLogics() and render().
			 *
			 * @see processLogics() For simulation updates.
			 * @see publishStateForRendering() For state synchronization.
			 */
			void updateVideoMemory (bool shadowMapEnabled, bool renderToTextureEnabled) noexcept;

			/**
			 * @brief Flags every ON-DEMAND render target (a "once" probe, an on-demand view)
			 * as out-of-date — the scene content visibly changed.
			 *
			 * The on-demand contract (owner decision, Aug 2026): "once" means "not every
			 * frame", not "never again". The ENGINE fires this signal on its own events —
			 * a renderable instance becoming ready (an async load materialized) and a
			 * background switch; the APPLICATION signals its specific changes (a particular
			 * movement) by calling setRenderOutOfDate() on the target itself.
			 *
			 * @note A no-op on automatic (continuous) targets.
			 */
			void signalOnDemandRenderTargets () const noexcept;

			/**
			 * @brief Performs the shadow map rendering pass.
			 *
			 * Renders the scene from a light's point of view to generate shadow maps.
			 * Only processes shadow-casting objects (sorted by distance).
			 *
			 * @note Skipped if LightSet is disabled.
			 * @note Uses the double-buffered render state (read-only access).
			 *
			 * @param renderTarget The shadow map render target (2D, cubemap or cascaded).
			 * @param commandBuffer The Vulkan command buffer for recording draw calls.
			 * @param cascadeIndex The cascade this pass renders — a cascaded shadow map takes one pass per cascade
			 * (RenderTarget::Abstract::layerPassCount()), each with a caster list culled to that cascade. 0 otherwise.
			 */
			void castShadows (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer, uint32_t cascadeIndex) noexcept;

			/**
			 * @brief What one frame's render lists submit, by geometry level of detail.
			 * @note Measured on the lists as built — after the frustum and distance tests, with the LOD each batch
			 * was given — so it answers "which level is drawn, how many instances, how many triangles" without a
			 * GPU capture. Triangles are the drawn index count divided by three, times the instances.
			 */
			struct RenderListStatistics final
			{
				/* NOTE: Sized by the levels a geometry can HOLD, not by the view ladder: a shadow drawn with a coarser
				 * level (RenderableInstance::Abstract::setShadowLevelOfDetailBias()) lands past Renderable::MaxLODLevels. */
				std::array< uint64_t, Graphics::Geometry::MaxLODLevels > batches{};
				std::array< uint64_t, Graphics::Geometry::MaxLODLevels > instances{};
				std::array< uint64_t, Graphics::Geometry::MaxLODLevels > triangles{};
				/** @brief How many shadow PASSES were recorded — one per target, one per CASCADE on a cascaded map (shadow statistics only). */
				uint64_t targets{0};
			};

			/**
			 * @brief Returns the statistics of the last frame's VIEW render lists (every colour list, the primary view
			 * only). Thread-safe.
			 * @return RenderListStatistics
			 */
			[[nodiscard]]
			RenderListStatistics viewRenderStatistics () const noexcept;

			/**
			 * @brief Returns the statistics of the last frame's SHADOW render lists, summed over its shadow targets.
			 * Thread-safe.
			 * @return RenderListStatistics
			 */
			[[nodiscard]]
			RenderListStatistics shadowRenderStatistics () const noexcept;

			/**
			 * @brief How the published logic state held up while the render thread was reading it.
			 * @note Measured between the frame's latch (beginRenderFrame()) and its last state read
			 * (endRenderFrame()). A frame is OVERWRITTEN when the logic thread started writing the very
			 * slot the frame had latched: the frame then mixes two logic ticks (the camera of one draw
			 * and the camera of the next no longer agree). Must be exactly zero at any frame rate.
			 */
			struct StateSyncStatistics final
			{
				/** @brief Rendered frames measured. */
				uint64_t frames{0};
				/** @brief Frames whose latched slot was written by the logic thread before the frame ended. */
				uint64_t overwrittenFrames{0};
				/** @brief Logic publications that happened between a latch and its frame's end, summed. */
				uint64_t publicationsDuringFrames{0};
				/** @brief The largest number of publications seen inside one frame. */
				uint64_t maxPublicationsDuringFrame{0};
				/** @brief Latch-to-end duration, summed (milliseconds). */
				double latchToEndMSSum{0.0};
				/** @brief Latch-to-end duration, largest (milliseconds). */
				double latchToEndMSMax{0.0};
			};

			/**
			 * @brief Returns the state synchronisation statistics accumulated since the last reset. Thread-safe.
			 * @param reset Clears the accumulation after reading it, to measure a window.
			 * @return StateSyncStatistics
			 */
			[[nodiscard]]
			StateSyncStatistics stateSyncStatistics (bool reset) noexcept;

			/** @brief How many static entities the scene holds, and how many of them its logic cycle visits. */
			struct StaticEntityActivity final
			{
				size_t total{0};
				size_t active{0}; ///< Visited and published at every cycle; the others are at rest (StaticEntity::requestLogics()).
			};

			/**
			 * @brief Returns how many static entities are at rest and how many are not.
			 * @note Thread-safe.
			 * @return StaticEntityActivity
			 */
			[[nodiscard]]
			StaticEntityActivity
			staticEntityActivity () const noexcept
			{
				const Base::MutexLock lock{m_staticEntitiesAccess};

				return {.total = m_staticEntities.size(), .active = m_activeStaticEntities.size()};
			}

			/**
			 * @brief Returns what the last frame found in the table of what the entities draw.
			 * @note Thread-safe.
			 * @return DrawTable::Statistics
			 */
			[[nodiscard]]
			DrawTable::Statistics
			drawTableStatistics () const noexcept
			{
				return m_drawTable.statistics();
			}

			/**
			 * @brief Returns whether the logic thread has published the scene's state at least once.
			 * @note ⚠️⚠️ Until then the render thread's slot of the triple buffer (m_frameReadStateIndex, 0) has never
			 * been written: every entity and render target reads its DEFAULT state — the world origin, a default
			 * camera — so the distance culls, the draw ranges and the LOD selection all see a distance of zero. The
			 * first frame of `terrain` drew its whole forest as LOD 0 meshes: 817 745 instances, 55.7 billion
			 * triangles, ~26 s of GPU on a desktop RTX 3070 Ti and a hung GPU (fence timeout, device loss) on an M2
			 * and an RTX 3060 Laptop (2026-09-25). Core does not draw a scene before its first publication.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasPublishedStateForRendering () const noexcept
			{
				return m_publicationCount.load(std::memory_order_acquire) > 0;
			}

			/**
			 * @brief Declares the beginning of a rendered frame on the render thread.
			 *
			 * Resets the frame-linear staging of the instance transforms SSBO. The Renderer
			 * MUST call this once per rendered frame, before any prepareRender() of the frame
			 * (render-to-textures included).
			 */
			void beginRenderFrame () noexcept;

			/**
			 * @brief Declares the end of a rendered frame on the render thread.
			 *
			 * The Renderer MUST call this once per rendered frame, after the LAST read of the frame's
			 * published state (the view-state archive). It closes the state synchronisation measurement
			 * opened by beginRenderFrame() (see stateSyncStatistics()), and lets go of the entities removed during
			 * the frame (keepRemovedEntity()): nothing may read a render list any more.
			 */
			void endRenderFrame () noexcept;

			/**
			 * @brief Returns the render state index latched by beginRenderFrame() for the frame being rendered.
			 * @note Render thread. Every pass of the frame reads this state; a per-frame upload done
			 * before the passes (Graphics::Renderer::updateSurfaceGeometries()) must read the same one.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			frameReadStateIndex () const noexcept
			{
				return m_frameReadStateIndex;
			}

			/**
			 * @brief Returns the temporal-discontinuity epoch published with a render state slot: a monotonic count of the
			 * scene's lighting steps (a light added, removed, switched or stepped by
			 * AbstractLightEmitter::TemporalDiscontinuityRatio, the ambient stepped, a background swapped, a new IBL
			 * replacing the previous one at once). The renderer compares it with its previous frame's: a different value
			 * marks the frame (FrameContext::temporalDiscontinuity; graphics doc 13-12 § 43).
			 * @note Render thread, the slot latched by the frame.
			 * @pre readStateIndex < RenderStateSlotCount.
			 * @param readStateIndex The render state slot latched by the frame.
			 * @return uint64_t
			 */
			[[nodiscard]]
			uint64_t
			temporalDiscontinuityEpoch (uint32_t readStateIndex) const noexcept
			{
				return *std::next(m_publishedTemporalDiscontinuityEpochs.begin(), static_cast< std::ptrdiff_t >(readStateIndex));
			}

			/**
			 * @brief Prepares render lists for a frame without issuing draw calls.
			 *
			 * Populates render lists via frustum culling and Z-sorting, and caches
			 * the double-buffer read index and bindless texture manager pointer.
			 * Must be called once per frame before any render(step) calls.
			 *
			 * @note What the frame TRACES is rebuilt whatever the view holds: the rays leave the field of view.
			 * @param renderTarget The destination (View, Texture, or SwapChain).
			 * @return bool True when the view has something to draw.
			 */
			bool prepareRender (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget) noexcept;

			/**
			 * @brief Returns whether the scene holds a created acceleration structure: something a frame can trace.
			 * @note RENDER THREAD. False without ray tracing, for a scene without ray-traced geometry, and until the
			 * first build of a scene that has some. The structure itself is never handed out: a frame binds it
			 * (Graphics::RayTracingBinding::bindFrame(), from sceneMetaData()), nothing stores it.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasAccelerationStructure () const noexcept
			{
				return m_sceneMetaData.hasAccelerationStructure();
			}

			/**
			 * @brief Records the pending TLAS build into the given command buffer.
			 * @note Must be called after prepareRender() and before render passes that use RT.
			 * Skinned-mirror dispatches and per-instance BLAS refits are recorded first.
			 * @param cmdBuf The Vulkan command buffer (must be in recording state).
			 * @param skinnedGeometryProcessor The renderer's skinned geometry processor, or nullptr.
			 */
			void
			recordTLASBuild (VkCommandBuffer cmdBuf, const Graphics::SkinnedGeometryProcessor * skinnedGeometryProcessor) noexcept
			{
				m_sceneMetaData.recordTLASBuild(cmdBuf, skinnedGeometryProcessor);
			}

			/**
			 * @brief Returns the scene metadata manager (TLAS, mesh/material SSBOs).
			 * @return const SceneMetaData &
			 */
			[[nodiscard]]
			const SceneMetaData &
			sceneMetaData () const noexcept
			{
				return m_sceneMetaData;
			}

			/**
			 * @brief Returns the per-instance transforms manager (InstanceTransforms SSBO).
			 * @return const SceneInstanceTransforms &
			 */
			[[nodiscard]]
			const SceneInstanceTransforms &
			instanceTransforms () const noexcept
			{
				return m_instanceTransforms;
			}

			/**
			 * @brief Returns the read state slot captured at prepareRender() time.
			 * @note Use this to read view matrices consistent with the current frame's depth buffer.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			preparedReadStateIndex () const noexcept
			{
				return m_preparedReadStateIndex;
			}

			/**
			 * @brief Renders all opaque objects (front-to-back for early-Z optimization).
			 * @note Must be called after prepareRender().
			 * @param renderTarget The destination (View, Texture, or SwapChain).
			 * @param commandBuffer The Vulkan command buffer for recording draw calls.
			 * @param skippedLights The lights whose forward passes are left out: those the deferred resolve
			 * (Graphics::DeferredLightResolve) shades after this pass, and those which light nothing THIS target sees. The default
			 * keeps every forward pass.
			 */
			void renderOpaque (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer, const SkippedLights & skippedLights = {}) noexcept;

			/**
			 * @brief Renders the translucent objects (back-to-front for correct blending). In a scene with a water, those seen
			 * through it (Scenes::WaterSide); then renderWater() when the water shows nothing through itself or is merely blended.
			 * @note Must be called after prepareRender().
			 * @param renderTarget The destination (View, Texture, or SwapChain).
			 * @param commandBuffer The Vulkan command buffer for recording draw calls.
			 * @param skippedLights The lights whose forward passes are left out, as renderOpaque() takes them: the invisible ones
			 * only, the resolve shades opaque surfaces. The default keeps every forward pass.
			 */
			void renderTranslucent (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer, const SkippedLights & skippedLights = {}) noexcept;

			/**
			 * @brief Renders the water of the scene, then the translucent objects which stand before it.
			 * @note Must be called after prepareRender(), and after the grab pass blit when the water needs it (hasWaterThroughGrabPass()).
			 * @param renderTarget The destination (View, Texture, or SwapChain).
			 * @param commandBuffer The Vulkan command buffer for recording draw calls.
			 * @param skippedLights The lights whose forward passes are left out (see renderTranslucent()). The default keeps every
			 * forward pass.
			 */
			void renderWater (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer, const SkippedLights & skippedLights = {}) noexcept;

			/**
			 * @brief Renders the translucent objects requiring a grab pass (refraction, etc.), the water apart (renderWater()).
			 * @note Must be called after prepareRender() and after the grab pass blit. ⚠️ Over a water, the picture must be copied
			 * again after renderWater(): a glass would show what the water covers.
			 * @param renderTarget The destination (View, Texture, or SwapChain).
			 * @param commandBuffer The Vulkan command buffer for recording draw calls.
			 * @param skippedLights The lights whose forward passes are left out (see renderTranslucent()). The default keeps every
			 * forward pass.
			 * ⚠️ Without it a large translucent surface (an ocean) is redrawn once per light of the whole scene: the city's
			 * 1708 traffic signals cost 294 ms a frame (2026-11-01).
			 */
			void renderTranslucentGB (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer, const SkippedLights & skippedLights = {}) noexcept;

			/**
			 * @brief Replaces the highlighted SET by one entity: the renderer draws the selection OUTLINE
			 * (Graphics::SelectionOutline) — full where it is visible, dimmed where other geometry hides it.
			 * @note Any thread. Held weakly: an entity that dies simply stops being outlined. The editor's selection drives
			 * the set (Scenes::Editor::Manager), so does the console (`highlightEntity`, `addHighlight`, …).
			 * @param entity A reference to the entity smart pointer, or nullptr to clear the set.
			 */
			void setHighlightedEntity (const std::shared_ptr< AbstractEntity > & entity) noexcept;

			/**
			 * @brief Replaces the highlighted set, in one step (the render thread never sees half of it).
			 * @note Any thread. Null pointers and duplicates are ignored. One style for the whole set (owner decision
			 * 2026-09-29): touching entities share one silhouette.
			 * @param entities A reference to the entities.
			 */
			void setHighlightedEntities (const std::vector< std::shared_ptr< AbstractEntity > > & entities) noexcept;

			/**
			 * @brief Adds an entity to the highlighted set.
			 * @note Any thread.
			 * @param entity A reference to the entity smart pointer.
			 * @return bool False when it was null or already highlighted.
			 */
			bool addHighlightedEntity (const std::shared_ptr< AbstractEntity > & entity) noexcept;

			/**
			 * @brief Removes an entity from the highlighted set.
			 * @note Any thread.
			 * @param entity A reference to the entity smart pointer.
			 * @return bool False when it was not highlighted.
			 */
			bool removeHighlightedEntity (const std::shared_ptr< AbstractEntity > & entity) noexcept;

			/**
			 * @brief Empties the highlighted set.
			 * @note Any thread.
			 */
			void clearHighlightedEntities () noexcept;

			/**
			 * @brief Returns the live highlighted entities (the dead ones are skipped), in the order they were added.
			 * @return std::vector< std::shared_ptr< AbstractEntity > >
			 */
			[[nodiscard]]
			std::vector< std::shared_ptr< AbstractEntity > > highlightedEntities () const noexcept;

			/**
			 * @brief Returns the world render bounding box of each highlighted entity, as published for the frame being drawn.
			 * @note Render thread. publishStateForRendering() (logic thread) copies each box together with the entity it was
			 * taken from, so it matches the pose the scene pass draws. One box per live highlighted entity; an INVALID one
			 * means none is known for that entity (just added, not published since): the caller then covers the whole
			 * screen.
			 * @return std::vector< Base::Math::Space3D::AACuboid< float > >
			 */
			[[nodiscard]]
			std::vector< Base::Math::Space3D::AACuboid< float > > highlightedWorldBoundingBoxes () const noexcept;

			/**
			 * @brief Draws the depth of the highlighted entities alone into the selection depth target ("custom depth").
			 * @note Render thread, INSIDE the target's render pass (the Renderer opens it, depth cleared), after
			 * prepareRender(). Uses the depth-only shadow-casting programs, generated for this target on first use. An emissive overlay (a beam:
			 * Material::Interface::writesGeometryBuffer() false) is skipped: it is no surface. A path builds its ribbon from
			 * its entry in the instance-transforms SSBO, so it is drawn only when the scene pass staged it this frame.
			 * @param renderTarget The selection depth target.
			 * @param commandBuffer The Vulkan command buffer for recording draw calls.
			 * @return bool True when something was drawn (the outline has a source this frame).
			 */
			bool renderSelectionDepth (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer) noexcept;

			/**
			 * @brief Checks whether any translucent grab-pass objects are queued for rendering, the water apart.
			 * @note Only meaningful after prepareRender() has been called.
			 * @return True if TranslucentGB or TranslucentGBLighted render lists are non-empty.
			 */
			[[nodiscard]]
			bool hasTranslucentGBObjects () const noexcept;

			/**
			 * @brief Checks whether a water which shows the picture behind it is queued: renderWater() must then follow a grab pass
			 * blit. Otherwise renderTranslucent() draws it.
			 * @note Only meaningful after prepareRender() has been called.
			 * @return bool
			 */
			[[nodiscard]]
			bool hasWaterThroughGrabPass () const noexcept;

			/**
			 * @brief Debug rendering of TBN (Tangent, Binormal, Normal) space vectors.
			 * @note Requires geometry shader support. Iterates all renderable instances
			 * directly (no render lists) and renders TBN vectors for those with
			 * isDisplayTBNSpaceEnabled() set to true.
			 * @param renderTarget The destination render target.
			 * @param commandBuffer The Vulkan command buffer for recording draw calls.
			 */
			void renderTBNSpace (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer) noexcept;

			/* ============================================================
			 * [CONCEPT: PHYSICS]
			 * Octree and spatial partitioning.
			 * ============================================================ */

			/**
			 * @brief Rebuilds the physics octree with new boundary.
			 *
			 * Creates a new octree with the current boundary size and optionally
			 * transfers all existing entities to the new structure.
			 *
			 * @param keepElements True to preserve entities, false to clear.
			 * @return True on success, false if boundary is invalid (<=0).
			 *
			 * @note Thread-safe via mutex protection.
			 *
			 * @see setBoundary() Triggers automatic rebuild.
			 */
			bool rebuildPhysicsOctree (bool keepElements = true) noexcept;

			/**
			 * @brief Returns detailed physics octree sector statistics as a formatted string.
			 *
			 * Includes the depth and the sector count, and optionally the name of every filed entity.
			 *
			 * @param showTree True to list the filed entities.
			 * @return Formatted statistics string.
			 *
			 * @note Debug utility for scene analysis.
			 */
			[[nodiscard]]
			std::string getSectorSystemStatistics (bool showTree = false) const noexcept;

			/* ============================================================
			 * [CONCEPT: AUDIO]
			 * Ambience and spatial audio.
			 * ============================================================ */

			/**
			 * @brief Returns the audio ambience for this scene.
			 *
			 * Creates the ambience on first access (lazy initialization).
			 * Use this to configure ambience parameters before loading sounds.
			 *
			 * @return Reference to the scene's audio ambience.
			 *
			 * @see hasAmbience() To check if ambience exists without creating it.
			 * @see loadAmbience() To load sounds from a JSON file.
			 * @see Audio::Ambience For ambience configuration API.
			 */
			[[nodiscard]]
			Audio::Ambience & ambience () noexcept;

			/**
			 * @brief Checks if an audio ambience has been created.
			 *
			 * Returns true only if ambience() was called or loadAmbience() succeeded.
			 * Does not create the ambience object.
			 *
			 * @return True if ambience exists, false otherwise.
			 *
			 * @see ambience() To access or create the ambience.
			 */
			[[nodiscard]]
			bool
			hasAmbience () const noexcept
			{
				return m_ambience != nullptr;
			}

			/**
			 * @brief Loads an ambience sound set from a JSON file.
			 *
			 * Creates the ambience if it doesn't exist, then loads sounds
			 * from the specified JSON file. The ambience is not automatically
			 * started after loading.
			 *
			 * @param resourceManager Reference to the resource manager for loading sounds.
			 * @param filepath Path to the JSON ambience definition file.
			 * @return True if loading succeeded, false on failure.
			 *
			 * @see startAmbience() To begin playback after loading.
			 * @see Audio::Ambience::loadSoundSet() For JSON format details.
			 */
			[[nodiscard]]
			bool loadAmbience (Resources::Manager & resourceManager, const std::filesystem::path & filepath) noexcept;

			/**
			 * @brief Starts playing the audio ambience.
			 *
			 * Does nothing if no ambience exists or if already playing.
			 *
			 * @see stopAmbience() To stop playback.
			 * @see loadAmbience() To load sounds first.
			 */
			void startAmbience () const noexcept;

			/**
			 * @brief Stops the audio ambience playback.
			 *
			 * Does nothing if no ambience exists or if not playing.
			 *
			 * @see startAmbience() To resume playback.
			 */
			void stopAmbience () const noexcept;

			/**
			 * @brief Resets the audio ambience to its initial state.
			 *
			 * Stops playback and clears all loaded sounds.
			 * Does nothing if no ambience exists.
			 *
			 * @see loadAmbience() To load new sounds after reset.
			 */
			void resetAmbience () const noexcept;

			/** @brief The number of world sounds the scene plays at once (playSoundAt()). */
			static constexpr size_t MaxWorldSounds{16};

			/**
			 * @brief Plays a sound once at a world position, owned by the SCENE: it outlives the entity that caused it
			 * (an explosion, a projectile's hit) — the model of UE5's UGameplayStatics::PlaySoundAtLocation().
			 * @note At most MaxWorldSounds at once: when all play, the next one in turn is cut for the new sound. A voice
			 * goes back to the audio pool once its sound ended (processLogics()), all of them at a suspension and with the
			 * scene. A sound attached to something that MOVES is a SoundEmitter's (playOneShot()).
			 * @note A sound not loaded yet is refused (an event of now, as SoundEmitter::playOneShot()): preload it.
			 * @note Any thread (a mutex guards the voices); the actors call it from the logic thread.
			 * @param position The world position (metres).
			 * @param sound A reference to a sound resource smart pointer. A null pointer is refused (traced).
			 * @param gain The gain, its absolute value is used. Default 1.
			 * @param pitch The pitch, clamped by the source to [0.5, 2]. Default 1.
			 * @post Nothing plays when the sound is null or not loaded, a value is not finite (all traced), or the audio
			 * pool has no free source (a saturation, traced in Debug).
			 */
			void playSoundAt (const Base::Math::Vector< 3, float > & position, const std::shared_ptr< Audio::SoundResource > & sound, float gain = 1.0F, float pitch = 1.0F) noexcept;

			/**
			 * @brief Returns how many world sounds still play (playSoundAt()).
			 * @return size_t In [0, MaxWorldSounds].
			 */
			[[nodiscard]]
			size_t activeWorldSoundCount () const noexcept;

			/**
			 * @brief Gives the scene a sound heard only while the listener is under its sea: a loop, not placed in the
			 * world, whose gain follows the listener's immersion (0 in the air, the gain given here fully under the
			 * level, continuous across the sea's transition depth).
			 * @note The loop is played by updateSeaSound() on the logic thread, on a source of the audio pool taken
			 * when the listener goes under and given back when it comes out, at a suspension and with the scene. That
			 * source is taken OUT of the listener's medium (Audio::Source::ignoreListenerMedium()): the sound already
			 * is what being under water sounds like, it is neither muffled nor reverberated again (owner decision
			 * 2026-11-26). A sound still loading starts once loaded.
			 * @note Any thread (the world sounds' mutex guards it); heard from the next logic cycle.
			 * @param sound A reference to a sound resource smart pointer. A null pointer removes the sound.
			 * @param gain The gain fully under the level, 0 to 1. A non-finite one is refused (traced), another is
			 * clamped.
			 */
			void setSubmergedSound (const std::shared_ptr< Audio::SoundResource > & sound, float gain = 1.0F) noexcept;

			/**
			 * @brief Returns the gain of the submerged sound fully under the level (setSubmergedSound()).
			 * @return float
			 */
			[[nodiscard]]
			float submergedSoundGain () const noexcept;

			/**
			 * @brief Returns the resource name of the submerged sound, empty without one (setSubmergedSound()).
			 * @return std::string
			 */
			[[nodiscard]]
			std::string submergedSoundName () const noexcept;

			/* ============================================================
			 * [CONCEPT: DEBUG DISPLAY]
			 * Visual debugging helpers.
			 * ============================================================ */

			/**
			 * @brief Displays the orientation compass: six colored spheres marking the world axes.
			 * @note This is a debug utility.
			 * @warning The compass is NOT scene content: it is drawn after the post-process chain
			 * so the camera exposure cannot alter its colors (see Debug::Compass). It therefore
			 * needs renderDebugOverlay() to be called by the renderer to appear at all.
			 * @param resources A reference to the resource manager.
			 * @warning On the ACTIVE scene, call it — and disableCompassDisplay(), toggleCompassDisplay() — under the
			 * exclusive access of the scene (Scenes::Manager::withExclusiveActiveScene()): the frame reads the compass
			 * (renderDebugOverlay()). On a scene still being built, any single thread.
			 * @see disableCompassDisplay() To remove.
			 * @see compassDisplayEnabled() To check state.
			 * @see renderDebugOverlay() For the draw call.
			 */
			void enableCompassDisplay (Resources::Manager & resources) noexcept;

			/**
			 * @brief Removes the orientation compass.
			 * @note This is a debug utility.
			 * @see enableCompassDisplay() To show again.
			 */
			void disableCompassDisplay () noexcept;

			/**
			 * @brief Checks if the compass is currently displayed.
			 * @note This is a debug utility.
			 * @return true
			 */
			[[nodiscard]]
			bool compassDisplayEnabled () const noexcept;

			/**
			 * @brief Toggles compass visibility.
			 * @param resources Resource manager for loading compass mesh.
			 * @return True if compass is now visible, false otherwise
			 * @note This is a debug utility.
			 */
			bool toggleCompassDisplay (Resources::Manager & resources) noexcept;

			/**
			 * @brief Records the draw calls of the debug helpers that must escape the post-process chain.
			 * @warning ⚠️ MUST be called by the renderer AFTER the post-process effects have been
			 * executed, inside the render pass owning the overlay framebuffer. Called any earlier,
			 * the helpers land back in the absolute-luminance buffer and the camera exposure
			 * crushes them — which is the very defect this path exists to fix.
			 * @note Does nothing when no debug helper is enabled.
			 * @param commandBuffer A reference to the command buffer.
			 */
			void renderDebugOverlay (const Vulkan::CommandBuffer & commandBuffer) const noexcept;

			/**
			 * @brief Displays a ground zero reference plane at Y=0.
			 * Creates a visual grid at the origin for debugging.
			 * @param resources Resource manager for loading plane mesh.
			 * @note This is a debug utility.
			 * @see disableGroundZeroDisplay() To remove.
			 */
			void enableGroundZeroDisplay (Resources::Manager & resources) noexcept;

			/**
			 * @brief Removes the ground zero reference plane.
			 * @note This is a debug utility.
			 * @see enableGroundZeroDisplay() To show again.
			 */
			void disableGroundZeroDisplay () noexcept;

			/**
			 * @brief Checks if ground zero plane is displayed.
			 * @return True if visible, false otherwise.
			 * @note This is a debug utility.
			 */
			[[nodiscard]]
			bool groundZeroDisplayEnabled () const noexcept;

			/**
			 * @brief Toggles ground zero plane visibility.
			 * @param resources Resource manager for loading plane mesh.
			 * @note This is a debug utility.
			 */
			void toggleGroundZeroDisplay (Resources::Manager & resources) noexcept;

			/**
			 * @brief Displays scene boundary visualization planes.
			 * Shows translucent planes at the scene boundary limits.
			 * @param resources Resource manager for loading plane meshes.
			 * @note This is a debug utility.
			 * @see boundary() For boundary extent.
			 * @see disableBoundaryPlanesDisplay() To remove.
			 */
			void enableBoundaryPlanesDisplay (Resources::Manager & resources) noexcept;

			/**
			 * @brief Removes the boundary visualization planes.
			 * @note This is a debug utility.
			 * @see enableBoundaryPlanesDisplay() To show again.
			 */
			void disableBoundaryPlanesDisplay () noexcept;

			/**
			 * @brief Checks if boundary planes are displayed.
			 * @return True if visible, false otherwise.
			 * @note This is a debug utility.
			 */
			[[nodiscard]]
			bool boundaryPlanesDisplayEnabled () const noexcept;

			/**
			 * @brief Toggles boundary planes visibility.
			 * @param resourceManager Resource manager for loading plane meshes.
			 * @note This is a debug utility.
			 */
			void toggleBoundaryPlanesDisplay (Resources::Manager & resourceManager) noexcept;

			/**
			 * @brief Loops over each renderable instance of the scene
			 * @param function A reference to a function.
			 */
			void forEachRenderableInstance (const std::function< void (const std::shared_ptr< Graphics::RenderableInstance::Abstract > & renderableInstance) > & function) const noexcept;

			/**
			 * @brief Builds the IBL bake mask from the background's celestial bodies.
			 * @note A body declared IN the texture ("InTexture") is masked out of the irradiance and
			 * prefiltered bakes, because its energy reaches the scene through the analytic directional
			 * light derived from it — WITH shadows. Kept in the bake, the same body would light every
			 * surface a second time, unshadowed, from the texture. The brightest in-texture body wins;
			 * the mask is disabled when the background declares none.
			 * @return Graphics::Compute::IBLBaker::StarMask
			 */
			[[nodiscard]]
			Graphics::Compute::IBLBaker::StarMask environmentStarMask () const noexcept;

			/**
			 * @brief Counts one temporal discontinuity of the scene — its lighting just stepped — published with the next
			 * render state slot (temporalDiscontinuityEpoch()): the renderer marks the 25 frames that follow
			 * (FrameContext::temporalDiscontinuity) and the temporal integrators converge at once instead of over their
			 * history (graphics doc 13-12 § 43).
			 * @note The scene raises it itself for a background swap and an IBL replaced at once, the light set for a light
			 * added, removed, switched or stepped. PUBLIC since 2026-11-22 (owner decision) for the emission the engine cannot
			 * see step: an EMISSIVE MATERIAL switched by the code that owns it (a vehicle's brake lamps, a sign that lights
			 * up), which is no light of the light set. Call it on the logic cycle that writes the step, once per step:
			 * every marked frame runs TAA's large-change test and the GI denoiser's pooled reset over the whole picture.
			 * @note Any thread.
			 */
			void
			raiseTemporalDiscontinuity () noexcept
			{
				m_temporalDiscontinuityEpoch.fetch_add(1, std::memory_order_relaxed);
			}

		private:

			/**
			 * @brief Returns the renderable side of a ground or a sea level, sharing its ownership.
			 * @tparam level_t GroundLevelInterface or SeaLevelInterface.
			 * @param level A reference to the level smart pointer (may be null).
			 * @return std::shared_ptr< Graphics::Renderable::Abstract > The aliasing pointer, or nullptr when the level
			 * is null or not drawn.
			 */
			template< typename level_t >
			[[nodiscard]]
			static
			std::shared_ptr< Graphics::Renderable::Abstract >
			renderableOf (const std::shared_ptr< level_t > & level) noexcept
			{
				if ( level == nullptr )
				{
					return nullptr;
				}

				auto * const renderable = level->asRenderable();

				if ( renderable == nullptr )
				{
					return nullptr;
				}

				return std::shared_ptr< Graphics::Renderable::Abstract >{level, renderable};
			}

			/* ============================================================
			 * [PRIVATE: OBSERVER]
			 * Observer pattern implementation.
			 * ============================================================ */

			/** @copydoc EmEn::Base::ObserverTrait::onNotification() */
			[[nodiscard]]
			bool onNotification (const Base::ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept override;

			/**
			 * @brief Checks a notification from the audio video console manager.
			 * @param notificationCode The notification code from AVConsole::Console::NotificationCode enum.
			 * @param data A reference to the notification payload.
			 */
			void checkAVConsoleNotification (int notificationCode, const Base::Any & data) noexcept;

			/**
			 * @brief Checks a notification from a scene node.
			 * @param notificationCode The notification code from the Node::NotificationCode enum.
			 * @param data A reference to the notification payload.
			 * @return bool
			 */
			[[nodiscard]]
			bool checkRootNodeNotification (int notificationCode, const Base::Any & data) noexcept;

			/**
			 * @brief Checks a notification from a scene entity.
			 * @param notificationCode The notification code from the AbstractEntity::NotificationCode enum.
			 * @param data A reference to the notification payload.
			 * @return bool
			 */
			bool checkEntityNotification (int notificationCode, const Base::Any & data) noexcept;

			/* ============================================================
			 * [PRIVATE: CORE/LIFECYCLE]
			 * Initialization and entity management helpers.
			 * ============================================================ */

			/**
			 * @brief Initializes the base component (camera, microphone) of the scene.
			 * @note This is a subpart of the initialize method.
			 * @return bool
			 */
			[[nodiscard]]
			bool initializeBaseComponents () const noexcept;

			/**
			 * @brief Updates Cascaded Shadow Map (CSM) matrices for all directional lights.
			 * @note Called each frame from processLogics() to update cascade projections based on current camera frustum.
			 * @param mainRenderTarget A reference to the main render target smart-pointer.
			 */
			void updateCSMCascades (const std::shared_ptr< Graphics::RenderTarget::Abstract > & mainRenderTarget) const noexcept;

			/**
			 * @brief Points the main sun at the clouds' shadow map, centred on the camera [LOGIC THREAD].
			 * @note Called every tick right after updateCSMCascades(); the frame reaches the lit shaders
			 * and the map's pass through the sun's published block. Every other directional light reads
			 * no cloud shadow.
			 */
			void updateCloudShadows () const noexcept;

			/**
			 * @brief Makes every directional light carry how the sea lets it through [LOGIC THREAD].
			 * @note What the render thread last noted (syncSeaLight()): the absorption along the light's own path under
			 * the sea level, and the caustics of a sea whose surface moves. An unchanged value publishes nothing.
			 */
			void updateSeaLight () const noexcept EMEN_EXCLUDES(m_seaLightAccess);

			/**
			 * @brief States to the audio manager what the sea does to the sound around the listener [LOGIC THREAD].
			 * @note Each cycle: the depth of the scene's primary audio device under the sea level
			 * (SeaLevelInterface::getDepthAt() — the level at rest until a sea answers its waves, engine item
			 * ocean-fft-surface step 6), turned into an immersion from 0 to 1 over the sea's transition depth, centred
			 * on the level; the sea's sound settings blended with the open air by that immersion (the gains
			 * geometrically, in decibels) make the Audio::ListenerMedium. A scene without a sea states the open air.
			 * @note The world sounds still playing are then given their path to the listener (soundPathAt()): the
			 * listener may have crossed the surface since they started. A sound emitter states its own
			 * (Component::SoundEmitter::processLogics()). The submerged sound (setSubmergedSound()) is started,
			 * given its gain or released.
			 */
			void updateSeaSound () noexcept;

			/**
			 * @brief Gives the listener back to the open air, when this scene put it under its sea.
			 * @note At the scene's suspension and destruction: the next scene states its own medium at its first cycle.
			 */
			void releaseSeaSound () noexcept;

			/** @brief The textures of a sea's caustics: the three curvature cascades, the shelter map, the three
			 * displacement cascades. */
			using SeaLightTextures = std::array< std::shared_ptr< Vulkan::TextureInterface >, 7 >;

			/** @brief One texture of the sea's caustics and the bindless 2D slot it is filed in. */
			struct FiledSeaLightTexture final
			{
				std::shared_ptr< Vulkan::TextureInterface > texture;
				uint32_t slot{SeaLight::NoTexture};
			};

			/**
			 * @brief Gathers the smoke which shades this frame, and files its textures in the bindless set: m_smokeShadow [RENDER THREAD].
			 * @param renderer A reference to the graphics renderer.
			 * @param viewMatrices A reference to the matrices of the main view.
			 */
			void prepareSmokeShadow (const Graphics::Renderer & renderer, const Graphics::ViewMatricesInterface & viewMatrices) noexcept;

			/**
			 * @brief Decides whether the sprites of this frame take the air in front of them, and files its grid in the bindless set: m_airGridAccess
			 * [RENDER THREAD].
			 * @param renderer A reference to the graphics renderer.
			 * @param viewMatrices A reference to the matrices of the main view.
			 */
			void prepareAirGrid (Graphics::Renderer & renderer, const Graphics::ViewMatricesInterface & viewMatrices) noexcept;

			/**
			 * @brief Takes the textures of the sea's caustics out of the bindless set, those that are filed [RENDER THREAD].
			 */
			void withdrawSeaLightTextures () noexcept;

			/**
			 * @brief Files the textures of m_seaLightTextures in the bindless set [RENDER THREAD].
			 * @return bool False when one is missing, not created, or when the set is full: the caller withdraws the
			 * ones that were filed.
			 */
			[[nodiscard]]
			bool fileSeaLightTextures () noexcept;

			/**
			 * @brief Builds the physics octree of the scene.
			 * @param octreeOptions A reference to an octree options struct.
			 * @return bool
			 */
			bool buildPhysicsOctree (const SceneOctreeOptions & octreeOptions) noexcept;

			/**
			 * @brief Suspends all entities and ambience when scene is disabled.
			 *
			 * Releases pooled resources (audio sources, etc.) from all entities.
			 * Called by disable() when the scene manager switches to another scene.
			 *
			 * @see wakeupAllEntities() To restore after suspension.
			 */
			void suspendAllEntities () noexcept;

			/**
			 * @brief Moves the static entities asked for (requestStaticEntityLogics()) into the active list, in the order of
			 * m_staticEntities.
			 * @note LOGIC thread, before each walk of the active list.
			 */
			void collectRequestedStaticEntities () noexcept EMEN_REQUIRES(m_staticEntitiesAccess);

			/**
			 * @brief Checks a few static entities at rest: one that has work again is asked for.
			 * @details The safety net of StaticEntity::requestLogics(). The rendering thread breaks an instance without
			 * knowing its entity, and a change that forgets to ask must not freeze its entity for good. Every static entity is
			 * checked once in StaticEntityPatrolCycles.
			 * @note LOGIC thread.
			 */
			void patrolStaticEntities () noexcept EMEN_REQUIRES(m_staticEntitiesAccess);

			/**
			 * @brief Gives the world sounds' voices back to the audio pool.
			 * @param finishedOnly True: only the voices whose sound ended (each logic cycle); false: all of them (a
			 * suspension, the destruction — a world sound is an event of the moment, never resumed).
			 */
			void releaseWorldSounds (bool finishedOnly) noexcept;

			/**
			 * @brief Copies the live particles emitters into m_particlesEmittersSnapshot (the expired ones are dropped from
			 * the list), so a render-list build walks them without the list's lock.
			 * @note Render thread (populateRenderLists(), populateShadowCastingRenderList()); the caller clears the
			 * snapshot when done.
			 */
			void snapshotParticlesEmitters () noexcept;

			/**
			 * @brief Returns the voice a world sound plays on: a held voice whose sound ended, else a new one from the
			 * pool, else the next playing one in turn (cut).
			 * @return Audio::SourceRequest * nullptr only when the pool has no free source and a slot is still empty.
			 */
			[[nodiscard]]
			Audio::SourceRequest * acquireWorldSoundVoice () noexcept EMEN_REQUIRES(m_worldSoundsAccess);

			/**
			 * @brief Wakes up all entities and ambience when scene is re-enabled.
			 *
			 * Reacquires pooled resources and restores state for all entities.
			 * Called by enable() when the scene manager activates this scene.
			 *
			 * @see suspendAllEntities() To release resources.
			 */
			void wakeupAllEntities () noexcept;

			/* ============================================================
			 * [PRIVATE: ENTITIES]
			 * Entity octree management.
			 * ============================================================ */

			/**
			 * @brief Files the entity in the physics octree where its collision model is now. Does nothing for an entity
			 * that does not collide.
			 * @param entity A reference to an entity smart pointer.
			 */
			void checkEntityLocationInPhysicsOctree (const std::shared_ptr< AbstractEntity > & entity) const noexcept;

			/**
			 * @brief Reacts to an entity's content notification (components, collision state): erases it
			 * from the physics octree when it is no longer collidable or its collision model was withdrawn,
			 * then checks its location.
			 * @note Not on the per-frame path: the erasure walks the whole physics octree.
			 * @note Raised by the physics step itself (it holds the physics octree lock), the notification is
			 * deferred to processLogics(), after the step.
			 * @param entity A reference to an entity smart pointer.
			 */
			void onEntityContentModified (const std::shared_ptr< AbstractEntity > & entity) const noexcept;

			/**
			 * @brief Keeps an entity that leaves the scene until no frame points into it any more.
			 * @note ANY thread, once the entity is out of the scene's lists: a frame that begins later cannot meet it. The draw table
			 * holds copies, but the lists point to the coordinates of the entities that emit particles, for the whole frame.
			 * @param entity The entity.
			 */
			void keepRemovedEntity (std::shared_ptr< const AbstractEntity > entity) noexcept;

			/**
			 * @brief Declares whether a frame is in progress. Either way the previous one is over: the entities it may have pointed
			 * into are left to releaseRemovedEntities().
			 * @note RENDER thread.
			 * @param state Whether a frame begins.
			 */
			void setFrameInProgress (bool state) noexcept;

			/**
			 * @brief Destroys the removed entities no frame points into any more: the render thread never destroys one.
			 * @note LOGIC thread, once per cycle, no lock held.
			 */
			void releaseRemovedEntities () noexcept;

			/* ============================================================
			 * [PRIVATE: RENDERING]
			 * Render list population and GPU pipeline preparation.
			 * ============================================================ */

			/**
			 * @brief Select a suitable LOD level based on screen-space coverage.
			 * @param distance The object distance to the camera.
			 * @param objectRadius The object's world-space bounding radius (boundingSphere * uniformScale).
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t selectLODLevel (float distance, float objectRadius) const noexcept;

			/** @brief What the level of detail of an object of the view is chosen from (selectViewLODLevel()). */
			struct ViewLODRequest
			{
				float distance{0.0F}; ///< From the camera, in metres.
				float objectRadius{0.0F}; ///< The world-space bounding radius of the object, in metres.
				uint32_t levelCount{1}; ///< How many levels it may be drawn with.
				float perceptualQualityFactor{1.0F}; ///< How much detail the eye can see in the view (Graphics::PerceptualQualityFactor).
			};

			/**
			 * @brief Selects the level of detail of an object of the view: one more each time it is half as large on the screen,
			 * through every level it holds.
			 * @note While the picture moves too fast for its details to be seen, each doubling of the
			 * distance takes more levels away; an object of the foreground never changes.
			 * @param request What the level is chosen from.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t selectViewLODLevel (const ViewLODRequest & request) const noexcept;

			/**
			 * @brief Returns the level of detail the main lists draw an instance with: the coarser of selectLODLevel() and
			 * selectViewLODLevel(), never one the instance keeps for its shadow.
			 * @param renderableInstance The instance.
			 * @param objectRadius Its world-space bounding radius.
			 * @param distance Its distance to the camera.
			 * @param LODDistance The distance the level of detail is chosen for: that of the nearest object of an instanced set.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t viewLODLevel (const Graphics::RenderableInstance::Abstract & renderableInstance, float objectRadius, float distance, float LODDistance) const noexcept;

			/**
			 * @brief Adds a render list to a statistics record.
			 * @param renderList A reference to the render list.
			 * @param statistics A reference to the record.
			 */
			static void accumulateRenderStatistics (const RenderBatch::List & renderList, RenderListStatistics & statistics) noexcept;

			/**
			 * @brief Saves scene global visual components.
			 */
			void registerSceneVisualComponents () noexcept;

			/**
			 * @brief Presents the scene's ground to its sea, when it holds both: the sea adapts to it
			 * (SeaLevelInterface::adaptToGround() — an ocean learns where the land shelters its water).
			 * @note Called whenever either is set, and when the scene's boundary changes (the square the sea reads).
			 */
			void
			presentGroundToSea () noexcept
			{
				if ( m_seaLevel != nullptr && m_groundLevel != nullptr )
				{
					m_seaLevel->adaptToGround(*m_groundLevel, m_boundary);
				}
			}

			/**
			 * @brief Applies the background lighting derivation for real — the background
			 * resource MUST be loaded (its manifest parsed) when this runs.
			 * @note See Scene::applyBackgroundLighting() for the deferred entry point.
			 */
			void applyBackgroundLightingNow () noexcept;

			/**
			 * @brief Re-bakes the environment IBL (irradiance + prefiltered cubemaps) when the
			 * scene has adopted a new environment cubemap, then publishes the pair through the
			 * bindless texture set (reserved slots 1 and 2).
			 * @note Runs on the logic thread (processLogics poll); the bake is a blocking GPU
			 * job of a few hundred microseconds, acceptable at the sky-change rate.
			 */
			void updateEnvironmentIBL () noexcept;

			/**
			 * @brief Publishes the IBL a dynamic sky baked itself (Graphics::SkyEnvironment, amortised on the render
			 * thread): the environment, irradiance and prefiltered slots of its last complete set.
			 * @note LOGIC THREAD (updateEnvironmentIBL()). Re-signals the once-probes when the sun moved more than
			 * ProbeResignalAngle since they were last signalled (owner decision 2026-10-25: ~2°).
			 * @return bool True when the background is a dynamic sky (the picture-sky bake is then skipped).
			 */
			bool updateDynamicSkyIBL () noexcept;

			/**
			 * @brief Publishes the last baked irradiance to its slot under the applyAmbient contract (null = the default
			 * black cubemap).
			 * @note LOGIC THREAD.
			 */
			void publishBakedIrradiance () noexcept;

			/** @brief The sun's motion, in degrees, after which a dynamic sky's published IBL re-signals the once-probes. */
			static constexpr float ProbeResignalAngle{2.0F};

			/**
			 * @brief Hands the ambient pass' DIFFUSE IBL leg over to an indirect-diffuse
			 * provider, or takes it back.
			 * @note ⚠️ INDIRECT-DIFFUSE OWNERSHIP. RTGI integrates the very same sky irradiance
			 * the ambient pass adds, with the visibility its rays measure. Adding both counts
			 * the sky TWICE on every diffuse surface. Polled every logic tick rather than
			 * pushed on a signal, because ownership follows the effects' ENABLED state, which
			 * a demo or the console flips at any moment with no notification; the idle cost is
			 * an atomic load and a float compare.
			 * @note LOGIC THREAD. It reads the answer the rendering thread published for its last frame
			 * (publishIndirectDiffuseProvider()): one frame late at most, and never the chain itself.
			 */
			void updateIBLDiffuseOwnership () noexcept;

		public:

			/**
			 * @brief Returns the ambient illuminance the SHADING actually uses, in lux.
			 * @note ⚠️ NOT `LightSet::ambientLightIntensity()`, and the difference is a defect
			 * waiting to happen: when the sky drives the ambient, the ambient pass reads the baked
			 * irradiance cubemap instead and the scalar term is pushed to the view UBOs as ZERO —
			 * the LightSet keeps the manifest value (17 000 lx for a daylight sky) for whoever
			 * wants to read the sky's photometry. Anything that SHADES — the ray-traced
			 * reflections shading their own hit points, for one — must use this, or it adds a flat
			 * ambient the raster does not have. RTR did exactly that until Aug 2026: every
			 * reflection carried 17 000 lx of ambient the reflected world never received.
			 * @return float
			 */
			[[nodiscard]]
			float effectiveAmbientIlluminance () const noexcept;

		private:

			/** @brief A dynamic obstacle of the continuous pass: a collidable body at its END-of-step pose (P5, decision 14). */
			struct ContinuousObstacle final
			{
				Base::Math::CartesianFrame< float > frame;
				Base::Math::Space3D::AACuboid< float > bounds;
				/** @brief Its row (m_physicsBodyRows). */
				uint32_t row{0};
			};

			/** @brief A sector of the physics octree as the step's walk met it (OctreeSector::forEachSector()). */
			struct PhysicsSector final
			{
				/** @brief How many elements its ancestors hold: they come before its own. */
				uint32_t inheritedCount{0};
				uint32_t ownedCount{0};
			};

			/** @brief An entity the step's walk met with a shape, before the bodies are put in order. */
			struct PhysicsBodyCandidate final
			{
				/** @brief The pointer the octree holds, valid as long as its lock is held. */
				const std::shared_ptr< AbstractEntity > * entity{nullptr};
				/** @brief Its place in the walk. */
				uint32_t element{0};
				bool isCharacter{false};
			};

			/**
			 * @brief What the physics step reads of a body's entity, read ONCE per step: 10 000 entities asked by each stage in turn
			 * are as many cache lines fetched again, and evicted from the caches the render thread shares.
			 * @note The pose of the START of the step (a character's after its controller, a lifted body's on the ground).
			 */
			struct PhysicsBodyRow final
			{
				Base::Math::CartesianFrame< float > frame;
				/** @brief The world box of the shape, empty without one. */
				Base::Math::Space3D::AACuboid< float > bounds;
				/** @brief Non-owning, null when the entity has no shape any more. */
				const Physics::CollisionModelInterface * model{nullptr};
				uint64_t creationNumber{0};
				Physics::ContactProperties contact;
				/** @brief Its body for the solver: its own index, or 0 (the static world). */
				uint32_t body{0};
				bool isCollidable{false};
				/** @brief Whether its contacts with the ground are already among the manifolds. */
				bool hasGroundContacts{false};
				bool isCharacter{false};
				/** @brief Whether the characters and it go through each other (AbstractEntity::setPassedByCharacters()). */
				bool isPassedByCharacters{false};

				/**
				 * @brief Returns whether one of the two is a character and the other one lets the characters through.
				 * @param other The other one.
				 * @return bool
				 */
				[[nodiscard]]
				bool
				isPassedWith (const PhysicsBodyRow & other) const noexcept
				{
					return (isCharacter && other.isPassedByCharacters) || (isPassedByCharacters && other.isCharacter);
				}

				/**
				 * @brief Returns the place the step saw it at.
				 * @return LeftPlaces::Place Its mover is null: its box counts, not its shape.
				 */
				[[nodiscard]]
				LeftPlaces::Place
				place () const noexcept
				{
					return {.frame = frame, .bounds = bounds, .mover = nullptr, .creationNumber = creationNumber, .isCharacter = isCharacter, .isPassedByCharacters = isPassedByCharacters};
				}
			};

			/** @brief One impact of a physics step, emitted after it (outside the physics octree lock). */
			struct PhysicsImpact final
			{
				std::shared_ptr< AbstractEntity > entity;
				/** The impact force: mass × approach speed / step (the former NodeCollision value). */
				float impactForce{0.0F};
			};

			/**
			 * @brief Check if a renderable instance is ready for shadow casting.
			 * @param renderTarget A reference to the render target smart-pointer.
			 * @param renderableInstance A reference to the renderable instance smart-pointer.
			 * @return bool. True to ignore this renderable instance.
			 */
			[[nodiscard]]
			bool checkRenderableInstanceForShadowCasting (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget, const std::shared_ptr< Graphics::RenderableInstance::Abstract > & renderableInstance) const noexcept;

			/**
			 * @brief Updates the shadow casting render list from the point of view of a light to prepare only the useful data to make a render with it.
			 * @param renderTarget A reference to the render target smart pointer.
			 * @param readStateIndex The render state valid index to read data.
			 * @param cascadeIndex On a cascaded shadow map, the cascade the list is culled to. Ignored otherwise.
			 * @return bool
			 */
			bool populateShadowCastingRenderList (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget, uint32_t readStateIndex, uint32_t cascadeIndex) noexcept;

			/**
			 * @brief Inserts a renderable instance in the render batch list for shadow casting.
			 * @param renderableInstance A reference to a renderable instance.
			 * @param worldCoordinates A pointer to a cartesian frame. A 'nullptr' means origin.
			 * @param distance The distance from the shadow target (the light).
			 * @param viewerDistance The distance from the main view, the one its level of detail follows.
			 * @param perceptualQualityFactor How much detail the eye can see in the main view (Graphics::PerceptualQualityFactor).
			 */
			void insertIntoShadowCastingRenderList (const std::shared_ptr< Graphics::RenderableInstance::Abstract > & renderableInstance, const Base::Math::CartesianFrame< float > * worldCoordinates, float distance, float viewerDistance, float perceptualQualityFactor) noexcept;

			/**
			 * @brief Check if a renderable instance is ready for rendering.
			 * @param renderTarget A reference to the render target smart-pointer.
			 * @param renderableInstance A reference to the renderable instance smart-pointer.
			 * @return bool. True to ignore this renderable instance.
			 */
			[[nodiscard]]
			bool checkRenderableInstanceForRendering (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget, const std::shared_ptr< Graphics::RenderableInstance::Abstract > & renderableInstance) noexcept;

			/**
			 * @brief Updates the render lists from a point of view of a camera to prepare only the useful data to make a render with it.
			 * @param renderTarget A reference to the render target smart pointer.
			 * @param readStateIndex The render state valid index to read data.
			 * @return bool
			 */
			bool populateRenderLists (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget, uint32_t readStateIndex) noexcept;

			/**
			 * @brief Inserts a renderable instance in render lists.
			 * @note Also stages the instance transforms SSBO entry for the non-instanced path.
			 * @param renderableInstance A reference to a renderable instance.
			 * @param worldCoordinates A pointer to a cartesian frame. A 'nullptr' means origin.
			 * @param distance The distance from the camera.
			 * @param LODDistance The distance the level of detail is chosen for: that of the nearest object of an instanced set.
			 * @param cameraPosition A reference to the camera world position (sprite billboard orientation).
			 * @param waterSide Where it stands against the water, from the eye: what its blended layers are drawn after.
			 * @param advanceModelHistory Whether the previous-frame model matrix advances (a view render target only, for motion vectors).
			 */
			void insertIntoRenderLists (const std::shared_ptr< Graphics::RenderableInstance::Abstract > & renderableInstance, const Base::Math::CartesianFrame< float > * worldCoordinates, float distance, float LODDistance, const Base::Math::Vector< 3, float > & cameraPosition, WaterSide waterSide, bool advanceModelHistory) noexcept;

			/**
			 * @brief Renders two lists of blended objects: without lighting, then with it.
			 * @param renderTarget A reference to the render target smart pointer.
			 * @param commandBuffer A reference to the command buffer.
			 * @param plainList A reference to the list without lighting.
			 * @param lightedList A reference to the list with lighting.
			 * @param skippedLights The lights whose forward passes are left out (see renderTranslucent()).
			 */
			void renderBlendedLists (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer, const RenderBatch::List & plainList, const RenderBatch::List & lightedList, const SkippedLights & skippedLights) const noexcept;

			/**
			 * @brief Returns the list a blended layer is drawn from.
			 * @param renderable A reference to the renderable.
			 * @param layerIndex The layer, not an opaque one.
			 * @param waterSide Where its object stands against the water.
			 * @param isLighted Whether it is lit.
			 * @return RenderBatch::List &
			 */
			[[nodiscard]]
			RenderBatch::List & blendedList (const Graphics::Renderable::Abstract & renderable, uint32_t layerIndex, WaterSide waterSide, bool isLighted) noexcept;

			/**
			 * @brief Renders a list of objects Z-sorted that uses lighting.
			 * @param renderTarget A reference to the render target smart pointer.
			 * @param readStateIndex The render state valid index to read data.
			 * @param commandBuffer A reference to the command buffer.
			 * @param renderBatches A reference to a render batch.
			 * @param bindlessTexturesManager A pointer to the bindless texture manager. Can be nullptr.
			 * @param sceneTransformsDS A pointer to the scene instance transforms descriptor set.
			 * @param skippedLights The lights whose forward passes are left out (see renderOpaque()). ⚠️ The deferred ones must be
			 * empty for a translucent list, which is drawn after the resolve.
			 */
			void renderLightedSelection (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget, uint32_t readStateIndex, const Vulkan::CommandBuffer & commandBuffer, const RenderBatch::List & renderBatches, const Graphics::BindlessTextureManager * bindlessTexturesManager, const Vulkan::DescriptorSet * sceneTransformsDS, const SkippedLights & skippedLights = {}) const noexcept;

			/**
			 * @brief Initializes a render target with all scene renderable instances.
			 *
			 * Prepares GPU pipelines and resources for each renderable instance
			 * that will be rendered to this target.
			 *
			 * @param renderTarget Target to initialize instances for.
			 */
			void initializeRenderTarget (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget) noexcept;

			/**
			 * @brief Determines which render passes apply to a renderable instance.
			 *
			 * Analyzes instance properties (transparency, lighting, etc.) to
			 * select appropriate render passes.
			 *
			 * @param renderableInstance Instance to analyze.
			 * @param shadowMapsEnabled Whether the passes of the shadowed lights are wanted.
			 * @return Vector of applicable render pass types.
			 */
			[[nodiscard]]
			Base::StaticVector< Graphics::RenderPassType, Graphics::MaxPassCount > prepareRenderPassTypes (const Graphics::RenderableInstance::Abstract & renderableInstance, bool shadowMapsEnabled) const noexcept;

			/**
			 * @brief Prepares a renderable instance for shadow map rendering.
			 *
			 * Creates shadow-casting pipelines and descriptors for the instance.
			 *
			 * @param renderableInstance Instance to prepare.
			 * @param renderTarget Shadow map target.
			 * @return True if ready or deferred, false on permanent failure.
			 *
			 * @note Returns true even if preparation is deferred.
			 */
			[[nodiscard]]
			bool getRenderableInstanceReadyForShadowCasting (const std::shared_ptr< Graphics::RenderableInstance::Abstract > & renderableInstance, const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget) const noexcept;

			/**
			 * @brief Prepares a renderable instance for standard rendering.
			 *
			 * Creates rendering pipelines and descriptors for the instance
			 * on the specified render target.
			 *
			 * @param renderableInstance Instance to prepare.
			 * @param renderTarget Destination render target.
			 * @return True if ready or deferred, false on permanent failure.
			 *
			 * @note Returns true even if preparation is deferred.
			 */
			[[nodiscard]]
			bool getRenderableInstanceReadyForRendering (const std::shared_ptr< Graphics::RenderableInstance::Abstract > & renderableInstance, const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget) noexcept;

			/* ============================================================
			 * [PRIVATE: PHYSICS]
			 * Octree building and collision detection.
			 * ============================================================ */

			/**
			 * @brief Runs the physics step on the physics octree (physics overhaul P2, docs/physics-overhaul.md § 1.6).
			 *
			 * ONE pipeline: the bodies in creation order (the static world first), the pairs from
			 * OctreeSector::forEachSector()'s pairing contract (owned × owned, owned × inherited, each pair once,
			 * no dedup set) in canonical order, the ground's rendered triangles under every active body, all of
			 * them as contact manifolds sorted by their persistent keys, solved by the SoftStepSolver (which
			 * integrates the collidable dynamic bodies); then the write-back, the collision events and the
			 * grounded state, and the world boundaries' hard clip and bounce.
			 *
			 * @param movedEntities The entities the step moved (cleared first), for the caller to relocate in the
			 * octree once the physics octree lock is released.
			 * @param impacts The impacts of the step (cleared first), in manifold order, for the caller to emit
			 * (`MovableTrait::onCollision()`) once the lock is released: a handler may create or remove entities.
			 */
			void resolveCollisions (std::vector< std::shared_ptr< AbstractEntity > > & movedEntities, std::vector< PhysicsImpact > & impacts) const noexcept;

			/**
			 * @brief Returns what the last physics step saw of an entity.
			 * @warning Its shape may be gone since: never read it.
			 * @param creationNumber The one of the entity.
			 * @return const PhysicsBodyRow * Null when it was no solid then.
			 */
			[[nodiscard]]
			const PhysicsBodyRow * lastRowOf (uint64_t creationNumber) const noexcept EMEN_REQUIRES(m_physicsOctreeAccess);

			/**
			 * @brief A solid is no longer one, or leaves the scene: what sleeps against it wakes up at the next step.
			 * @param entity The entity.
			 */
			void leavePlace (const AbstractEntity & entity) const noexcept EMEN_REQUIRES(m_physicsOctreeAccess);

			/**
			 * @brief A solid the solver does not move is elsewhere, or turned, or has another size: what sleeps against the place it had wakes up at the next step.
			 * @note One the solver moves needs nothing: what touches it fell asleep with it, and wakes up with it.
			 * @param entity The entity. Nothing happens when it is where the last step saw it.
			 */
			void changePlace (const std::shared_ptr< const AbstractEntity > & entity) const noexcept EMEN_REQUIRES(m_physicsOctreeAccess);

			/**
			 * @brief A solid has another shape: what sleeps against the one it had wakes up at the next step, itself too.
			 * @param entity The entity. Nothing happens when its shape is the one the last step saw.
			 */
			void changeShape (const AbstractEntity & entity) const noexcept EMEN_REQUIRES(m_physicsOctreeAccess);

			/** @brief The ground is another one: everything that sleeps wakes up at the next step. */
			void leaveGround () const noexcept;

			/** @brief Wakes up the bodies that sleep against the places solids left since the last step. */
			void wakeAroundLeftPlaces () const noexcept EMEN_REQUIRES(m_physicsOctreeAccess);

			/**
			 * @brief Accumulates position correction from boundary collisions.
			 *
			 * Detects boundary collisions and accumulates the correction vector, and tracks the deepest one. The solver
			 * meets the world box's walls as contacts (resolveCollisions() step 3b) and a fast body meets them in the
			 * continuous collision (step 4b); this is only the safety net of its step 7, for a body found past them anyway.
			 *
			 * @param entity The entity to test.
			 * @param positionCorrection [out] Accumulated position correction vector.
			 * @param dominantNormal [out] Normal of the deepest penetration collision.
			 * @param maxPenetration [out] Deepest penetration depth found.
			 * @version 0.8.39
			 */
			void accumulateBoundaryCorrection (const std::shared_ptr< AbstractEntity > & entity, Base::Math::Vector< 3, float > & positionCorrection, Base::Math::Vector< 3, float > & dominantNormal, float & maxPenetration) const noexcept;

			/**
			 * @brief Returns where a kinematic character may stand: the position its controller reached, moved back so its
			 * collision model's world box stays inside [-m_boundary, +m_boundary] on every axis.
			 * @note The world boundaries are walls for a character too: its controller steps it (collide and slide), then
			 * this clamps each axis apart, so the motion along a wall is kept. Without it a character walked through the
			 * boundary, left the physics octree once its capsule was entirely outside (`OctreeSector::insert()` refuses
			 * it), and was never stepped again — frozen, even when walking back.
			 * @param entity A reference to the character entity (its collision model sets the box; none: the position as a
			 * point).
			 * @param position A reference to the position the controller reached (the feet).
			 * @return Base::Math::Vector< 3, float >
			 */
			[[nodiscard]]
			Base::Math::Vector< 3, float > insideBoundaries (const AbstractEntity & entity, const Base::Math::Vector< 3, float > & position) const noexcept;

			/* ============================================================
			 * [PRIVATE: CONSTANTS]
			 * ============================================================ */

			/** @brief Render list index for opaque objects (no lighting). */
			static constexpr auto Opaque{0UL};
			/** @brief Render list index for translucent objects (no lighting): those seen through the water, all of them without a water. */
			static constexpr auto Translucent{1UL};
			/** @brief Render list index for opaque objects with lighting. */
			static constexpr auto OpaqueLighted{2UL};
			/** @brief Render list index for translucent objects with lighting, see Translucent. */
			static constexpr auto TranslucentLighted{3UL};
			/** @brief Render list index for translucent objects requiring grab pass (no lighting). */
			static constexpr auto TranslucentGB{4UL};
			/** @brief Render list index for translucent objects requiring grab pass (with lighting). */
			static constexpr auto TranslucentGBLighted{5UL};
			/** @brief Render list index for the water of the scene (no lighting), whatever its material, unless it is opaque. */
			static constexpr auto Water{6UL};
			/** @brief Render list index for the water of the scene (with lighting). */
			static constexpr auto WaterLighted{7UL};
			/** @brief Render list index for translucent objects before the water (no lighting), see WaterSide::InFront. */
			static constexpr auto TranslucentInFront{8UL};
			/** @brief Render list index for translucent objects before the water (with lighting). */
			static constexpr auto TranslucentInFrontLighted{9UL};
			/** @brief Render list index for shadow-casting objects. */
			static constexpr auto Shadows{10UL};
			/** @brief How many lists a view has: all but the last, the shadow casters'. */
			static constexpr auto ViewRenderListCount{Shadows};

			/** @brief Read state index latched ONCE per rendered frame by beginRenderFrame(). Every
			 * consumer of the frame reads this, never m_publishedSlot directly — see the note
			 * there. The render thread OWNS this slot until its next latch: the logic thread never
			 * writes it (triple buffer). Render thread only. */
			uint32_t m_frameReadStateIndex{0};
			/** @brief Cached read state slot set by prepareRender() (always m_frameReadStateIndex). */
			uint32_t m_preparedReadStateIndex{0};
			/** @brief Cached bindless texture manager pointer set by prepareRender(). Null if not usable. */
			const Graphics::BindlessTextureManager * m_preparedBindlessManager{nullptr};
			/** @brief Cached instance transforms descriptor set (current frame-in-flight) set by prepareRender(). */
			const Vulkan::DescriptorSet * m_preparedInstanceTransformsDS{nullptr};

			/* ============================================================
			 * [PRIVATE: SCENE CONTENT]
			 * Core entity storage.
			 * ============================================================ */

			/** @brief The graphics renderer (device, sampler cache, IBL baker). */
			Graphics::Renderer & m_graphicsRenderer;
			/** @brief Root of the dynamic node hierarchy tree. Never null. */
			std::shared_ptr< Node > m_rootNode;
			/** @brief Map of static entities by name. O(log n) lookup. */
			std::map< std::string , std::shared_ptr< StaticEntity > > m_staticEntities EMEN_GUARDED_BY(m_staticEntitiesAccess);
			/** @brief The static entities the logic cycle visits and publishes, in the order of m_staticEntities. The others are at rest (StaticEntity::requestLogics()). */
			std::vector< std::shared_ptr< StaticEntity > > m_activeStaticEntities EMEN_GUARDED_BY(m_staticEntitiesAccess);
			/** @brief The name of the last static entity patrolStaticEntities() checked. */
			std::string m_patrolledStaticEntity EMEN_GUARDED_BY(m_staticEntitiesAccess);
			/** @brief The static entities asked for since the last collection (requestStaticEntityLogics()). */
			mutable std::vector< std::weak_ptr< const StaticEntity > > m_requestedStaticEntities EMEN_GUARDED_BY(m_requestedStaticEntitiesAccess);
			/** @brief Scene background (skybox, procedural sky). May be null. */
			std::shared_ptr< Graphics::Renderable::AbstractBackground > m_backgroundResource;
			/** @brief Options of a requested background lighting derivation. */
			BackgroundLightingOptions m_backgroundLightingOptions;
			/** @brief Names of the star entities created by the last lighting derivation,
			 * removed and rebuilt when the derivation is re-applied (background switch). */
			std::vector< std::string > m_backgroundStarEntities;
			/** @brief Current environment cubemap for IBL. Should never be null after initialization. */
			std::shared_ptr< Graphics::TextureResource::TextureCubemap > m_environmentCubemap;
			/** @brief Baked environment IBL (irradiance + prefiltered), a RING of MaxFramesInFlight + 1 sets, allocated on
			 * first use: a bake rewrites the set published IBLRingSize − 1 bakes ago, which no frame in flight can still
			 * read (a 2-deep ping-pong was shorter than the frames in flight; graphics doc 42 § "The environment"). */
			static constexpr size_t IBLRingSize{MaxFramesInFlight + 1};
			std::array< std::shared_ptr< Graphics::IBLTexture >, IBLRingSize > m_IBLIrradiance{};
			std::array< std::shared_ptr< Graphics::IBLTexture >, IBLRingSize > m_IBLPrefiltered{};
			/** @brief The irradiance of the last successful bake (published under the applyAmbient contract). */
			std::shared_ptr< Graphics::IBLTexture > m_IBLBakedIrradiance;
			/** @brief The irradiance currently published to the bindless set (null = default black). */
			std::shared_ptr< Vulkan::TextureInterface > m_IBLPublishedIrradiance;
			/** @brief Identity of the environment cubemap of the last bake attempt (see updateEnvironmentIBL()). */
			const Vulkan::TextureInterface * m_IBLBakedSource{nullptr};
			/** @brief The in-texture celestial body masked out of the last bake attempt (see updateEnvironmentIBL()). */
			Graphics::Compute::IBLBaker::StarMask m_IBLBakedStarMask;
			/** @brief The sun's direction when a dynamic sky last re-signalled the once-probes (updateDynamicSkyIBL()). */
			Base::Math::Vector< 3, float > m_IBLProbeSunDirection{0.0F, 1.0F, 0.0F};
			/** @brief Write index in the IBL ring. */
			size_t m_IBLWriteIndex{0};
			/** @brief Scene terrain/ground renderable for visual representation. May be null. */
			std::shared_ptr< Graphics::Renderable::Abstract > m_groundLevelRenderable;
			/** @brief Scene terrain/ground physics interface for collision. May be null. */
			std::shared_ptr< GroundLevelInterface > m_groundLevel;
			/** @brief Scene water surface renderable for visual representation. May be null. */
			std::shared_ptr< Graphics::Renderable::Abstract > m_seaLevelRenderable;
			/** @brief Scene water surface physics interface. May be null. */
			std::shared_ptr< SeaLevelInterface > m_seaLevel;

			/* ============================================================
			 * [PRIVATE: MANAGERS]
			 * Core scene subsystems.
			 * ============================================================ */

			/** @brief Audio-video console for camera/microphone routing. */
			AVConsole::Manager m_AVConsoleManager;
			/** @brief Light management system for the scene. */
			LightSet m_lightSet;
			/** @brief Per-scene bindless texture description, read by the BindlessTextureManager. */
			BindlessTextureSet m_bindlessTextureSet;
			/** @brief The volumetric clouds of the scene.
			 * @note ⚠️ Declared AFTER the bindless set on purpose: a cloud frees its shape's bindless slot
			 * when it dies, so the set must outlive every cloud this one may be the last owner of. */
			MediumVolumeSet m_mediumVolumeSet;
			/** @brief The textures of the sea's caustics and the bindless slots they are filed in (the three curvature
			 * cascades, the shelter map, then the three displacement cascades), null for none. RENDER THREAD (syncSeaLight()).
			 * @note Declared AFTER the bindless set, like the clouds: the set holds them too and outlives this. */
			std::array< FiledSeaLightTexture, 7 > m_seaLightTextures;
			/** @brief The textures of the shadow of the smoke and their bindless 3D slots, null for none (prepareSmokeShadow()). RENDER THREAD.
			 * @note Declared AFTER the bindless set, like the clouds: the set holds them too and outlives this. */
			Graphics::SmokeShadowSource m_smokeShadowSource;
			/** @brief What the lit shaders of this frame are told of it. RENDER THREAD. */
			Graphics::SmokeShadow m_smokeShadow;
			/** @brief The grid of the air filed in the bindless set, null for none (prepareAirGrid()). RENDER THREAD.
			 * @note Declared AFTER the bindless set, like the smoke: the set holds it too and outlives this. */
			std::shared_ptr< Vulkan::TextureInterface > m_airGrid;
			/** @brief Its bindless 3D slot, UINT32_MAX when it could not be filed. RENDER THREAD. */
			uint32_t m_airGridSlot{UINT32_MAX};
			/** @brief What the sprites of this frame are told of it. RENDER THREAD. */
			Graphics::AirGridAccess m_airGridAccess;
			/** @brief Guards m_seaLight: noted by the render thread, carried to the lights by the logic thread. */
			mutable Base::Mutex m_seaLightAccess;
			/** @brief How the sea lets a directional light through, as the render thread last found it. */
			SeaLight m_seaLight EMEN_GUARDED_BY(m_seaLightAccess);
			/** @brief Guards m_celestialClock: set from the entities' notifications, read by the render thread. */
			mutable Base::Mutex m_celestialClockAccess;
			/** @brief The scene's sky clock (the last one added), see skyStateForRendering(). */
			std::weak_ptr< Component::CelestialClock > m_celestialClock EMEN_GUARDED_BY(m_celestialClockAccess);
			/** @brief Scene metadata manager (TLAS, mesh/material SSBOs for RT). */
			SceneMetaData m_sceneMetaData;
			/** @brief Per-instance transforms manager (InstanceTransforms SSBO, non-instanced path). */
			SceneInstanceTransforms m_instanceTransforms;
			/** @brief Render lists indexed by render category (Opaque, Translucent, TranslucentGB, etc.). */
			std::array< RenderBatch::List, Shadows + 1UL > m_renderLists{};
			/** @brief RT opaque render list (all scene geometry, no frustum culling). */
			RenderBatch::List m_RTOpaqueList;
			/** @brief RT opaque lighted render list (all scene geometry, no frustum culling). */
			RenderBatch::List m_RTOpaqueLightedList;
			/** @brief The instances of the frame's lists that the draw table does not hold: the scene visuals' and the particles emitters'. A
			 * batch owns nothing, and their component may go during the frame. RENDER THREAD, emptied by beginRenderFrame(). */
			std::vector< std::shared_ptr< const Graphics::RenderableInstance::Abstract > > m_heldInstances;
			/** @brief Cached TLAS distance setting (read once at scene init, not per-frame). */
			float m_TLASDistance{DefaultGraphicsRayTracingTLASDistance};
			/** @brief Current main camera view distance for LOD computation. Updated per prepareRendering(). */
			float m_currentViewDistance{1000.0F};
			float m_currentPerceptualQualityFactor{1.0F}; ///< How much detail the view being listed is drawn with (render thread only).
			float m_LODScreenCoverageThreshold{DefaultGraphicsLODScreenCoverageThreshold};
			/** @brief The CSM cross-fade band, as a fraction of a cascade's depth range (read once, like the shader generator). */
			float m_cascadeBlendRatio{0.0F};
			/** @brief The last frame's view list statistics, published by prepareRender() of the primary view. */
			RenderListStatistics m_viewRenderStatistics{};
			/** @brief The last frame's shadow list statistics, published with the view's. */
			RenderListStatistics m_shadowRenderStatistics{};
			/** @brief The shadow statistics of the frame being built. Render thread only. */
			RenderListStatistics m_pendingShadowRenderStatistics{};
			/** @brief State synchronisation statistics, accumulated by endRenderFrame(). Guarded by m_renderStatisticsAccess. */
			StateSyncStatistics m_stateSyncStatistics EMEN_GUARDED_BY(m_renderStatisticsAccess){};
			/** @brief The write generation of the latched slot, read at the latch. Render thread only. */
			uint64_t m_frameSlotWriteGeneration{0};
			/** @brief The publication count, read at the latch. Render thread only. */
			uint64_t m_framePublicationCount{0};
			/** @brief When the frame latched its state. Render thread only. */
			std::chrono::steady_clock::time_point m_frameLatchTime;
			/** @brief Guards the published statistics records (render thread writes, console reads). */
			mutable Base::Mutex m_renderStatisticsAccess;
			/** @brief Debug camera controller. @bug Should not be persistent. */
			NodeController m_nodeController;
			/** @brief Pointer-driven camera orbit controller. Inert without a controlled node. */
			OrbitController m_orbitController;
			/** @brief The scene's node controllers, as their family (AbstractNodeController): what the scene does to one
			 * — update it at every logic cycle, release its node — it does to all. */
			std::array< AbstractNodeController *, 2 > m_nodeControllers{&m_nodeController, &m_orbitController};
			/** @brief The controllers' registrations with the input manager while the scene is enabled (enable() /
			 * disable()); declared after the controllers: their end unregisters them first. */
			Base::ScopedRegistration m_nodeControllerRegistration;
			Base::ScopedRegistration m_orbitControllerRegistration;

			/* ============================================================
			 * [PRIVATE: FAST ACCESS STRUCTURES]
			 * Spatial partitioning and caches.
			 * ============================================================ */

			/** @brief What the entities draw: the render lists select them there, and read no entity. */
			DrawTable m_drawTable;
			/** @brief The entities removed while a frame is in progress: it may point into them (keepRemovedEntity()). */
			std::vector< std::shared_ptr< const AbstractEntity > > m_removedEntities EMEN_GUARDED_BY(m_removedEntitiesAccess);
			/** @brief The removed entities no frame points into any more, to be destroyed by the logic thread. */
			std::vector< std::shared_ptr< const AbstractEntity > > m_releasedEntities EMEN_GUARDED_BY(m_removedEntitiesAccess);
			/** @brief Scratch of the render lists: what a list may draw, before it is given its instances (render thread only). */
			DrawCandidates m_drawCandidates;
			/** @brief Guards the particles emitters' list (registered from the entities' notifications, any thread; read
			 * by the render thread). */
			mutable Base::Mutex m_particlesEmittersAccess;
			/** @brief The scene's particles emitters, culled on their OWN world box in populateRenderLists(), never on
			 * their node's extent (Component::ParticlesEmitter::worldBoundsStateForRendering()). */
			std::vector< std::weak_ptr< Component::ParticlesEmitter > > m_particlesEmitters EMEN_GUARDED_BY(m_particlesEmittersAccess);
			/** @brief Scratch of the emitters a render-list build walks, outside the lock (render thread only). */
			std::vector< std::shared_ptr< Component::ParticlesEmitter > > m_particlesEmittersSnapshot;
			/** @brief Octree for physics broad-phase collision. @note Uses shared_ptr due to enable_shared_from_this. */
			std::shared_ptr< OctreeSector< AbstractEntity, true > > m_physicsOctree EMEN_GUARDED_BY(m_physicsOctreeAccess);
			/** @brief The collidable entities the physics octree could not file (entirely outside the scene boundary,
			 * a teleport): the physics step still gathers them, so a moving one is brought back inside (2026-12-18).
			 * Keyed by creation number: walked in the same order on every platform. Guarded by m_physicsOctreeAccess. */
			mutable std::map< uint64_t, std::shared_ptr< AbstractEntity > > m_physicsOctreeOverflow EMEN_GUARDED_BY(m_physicsOctreeAccess);
			/** @brief Slots of m_sceneVisualComponents. ⚠️ The BACKGROUND is deliberately kept
			 * OUT of the ray-tracing lists (see prepareRender): it is a backdrop shell, and in
			 * the TLAS it walls the scene in so no ray can ever reach the sky. */
			static constexpr size_t BackgroundVisualIndex{0};
			/** @brief The logic cycles patrolStaticEntities() takes to check every static entity: about one second. */
			static constexpr size_t StaticEntityPatrolCycles{64};
			static constexpr size_t GroundVisualIndex{1};
			static constexpr size_t SeaLevelVisualIndex{2};
			/** @brief The ground's detail window (GroundLevelInterface::detailRenderable()), out of the ray-tracing lists. */
			static constexpr size_t GroundDetailVisualIndex{3};

			/** @brief Visual components for background/terrain/water. @bug Should be refactored. */
			std::array< std::unique_ptr< Component::Visual >, 4 > m_sceneVisualComponents{nullptr, nullptr, nullptr, nullptr};
			/** @brief The orientation compass. Deliberately NOT a scene entity: it is drawn after
			 * the post-process chain so the camera exposure cannot touch its colors. */
			Debug::Compass m_compass;
			/** @brief Weak references to shadow map render targets. */
			RenderTargetAccessList m_renderToShadowMaps EMEN_GUARDED_BY(m_renderToShadowMapAccess);
			/** @brief Weak references to texture render targets. */
			RenderTargetAccessList m_renderToTextures EMEN_GUARDED_BY(m_renderToTextureAccess);
			/** @brief The imposter bake target, created on first use (imposterBakeTarget()). */
			std::shared_ptr< Graphics::RenderTarget::ImposterBake > m_imposterBake;
			/** @brief Weak references to view render targets. */
			RenderTargetAccessList m_renderToViews EMEN_GUARDED_BY(m_renderToViewAccess);
			/** @brief Weak references to scene modifiers (force fields, etc.). */
			ModifierAccessList m_modifiers;

			/* ============================================================
			 * [PRIVATE: SCENE CONFIGURATION]
			 * Physics, effects, timing.
			 * ============================================================ */

			/** @brief Audio ambience for background sounds. Lazy-initialized. */
			std::unique_ptr< Audio::Ambience > m_ambience;
			/** @brief Guards the world sounds (playSoundAt()): any caller thread, the logic thread releases them. */
			mutable Base::Mutex m_worldSoundsAccess;
			/** @brief The sound heard while the listener is under the sea (setSubmergedSound()), or null. */
			std::shared_ptr< Audio::SoundResource > m_submergedSound EMEN_GUARDED_BY(m_worldSoundsAccess);
			/** @brief Its voice: held only while the listener is under the level. */
			Audio::SourceRequest m_submergedVoice EMEN_GUARDED_BY(m_worldSoundsAccess);
			/** @brief Its gain fully under the level. */
			float m_submergedGain EMEN_GUARDED_BY(m_worldSoundsAccess){1.0F};
			/** @brief The world sounds' voices (playSoundAt()), a null slot is free. */
			std::array< Audio::SourceRequest, MaxWorldSounds > m_worldSounds EMEN_GUARDED_BY(m_worldSoundsAccess){};
			/** @brief The voice cut next when every world sound plays. */
			size_t m_nextWorldSound EMEN_GUARDED_BY(m_worldSoundsAccess){0};
			/** @brief Per-scene multi-pass post-processing effect stack. Null if no scene effects. */
			std::unique_ptr< Graphics::PostProcessStack > m_postProcessStack;
			/** @brief Guards the PUBLICATION of the active-camera reference (the pointer swap):
			 * writers come from the logic thread (notifications, console, camera cuts) while the
			 * render thread resolves it every frame. Same publication-guard family as the
			 * camera's lens-effect list. */
			mutable Base::Mutex m_activeCameraAccess;
			/** @brief WEAK reference to the active camera (photographic authority): an entity
			 * that self-terminates leaves a reference that resolves to nullptr instead of a
			 * dangling pointer — the self-healing lifetime contract of activeCamera(). */
			std::weak_ptr< Component::Camera > m_activeCamera EMEN_GUARDED_BY(m_activeCameraAccess);
			/** @brief Physical environment (gravity, air density). Default: Earth. */
			Physics::EnvironmentPhysicalProperties m_environmentPhysicalProperties{Physics::EnvironmentPhysicalProperties::Earth()};
			AtmosphericMedium m_atmosphericMedium{AtmosphericMedium::Vacuum()};
			/** @brief The physics step's contact solver (soft step, persistent impulses). Mutable: the step runs from the const resolveCollisions(). */
			mutable Physics::SoftStepSolver m_softStepSolver;
			/** @brief The step's working sets, reused from one step to the next (no allocation once warm). */
			mutable std::vector< Physics::SoftStepSolver::Body > m_physicsBodies;
			mutable std::vector< std::shared_ptr< AbstractEntity > > m_physicsBodyEntities;
			mutable std::vector< Physics::SoftStepSolver::Manifold > m_physicsManifolds;
			/** @brief One body's contacts with one surface (the ground, a mesh), one per triangle, before they are merged
			 * per direction (Base mergeSurfaceContacts()); emptied for each body and surface. */
			mutable std::vector< Base::Math::Space3D::SurfaceContact< float > > m_physicsSurfaceContacts;
			/** @brief The sectors of the octree in the order of the walk, and the row of each element they own (0: no body). */
			mutable std::vector< PhysicsSector > m_physicsSectors;
			mutable std::vector< uint32_t > m_physicsElementRows;
			/** @brief The entities with a shape in the order of the walk, and that order by creation number. */
			mutable std::vector< PhysicsBodyCandidate > m_physicsBodyCandidates;
			mutable Base::Algorithms::KeyOrder m_physicsBodyOrder;
			/** @brief One row per body, at the places of m_physicsBodyEntities. */
			mutable std::vector< PhysicsBodyRow > m_physicsBodyRows;
			/** @brief The places solids left since the last step. */
			mutable LeftPlaces m_leftPlaces EMEN_GUARDED_BY(m_physicsOctreeAccess);
			/** @brief The rows of the kinematic characters, of the vehicles, and the bodies put back on the ground with how much. */
			mutable std::vector< uint32_t > m_physicsCharacterRows;
			mutable std::vector< uint32_t > m_physicsVehicleRows;
			/** @brief What the characters of the step push. */
			mutable std::vector< Physics::SoftStepSolver::Drive > m_physicsDrives;
			mutable std::vector< std::pair< uint32_t, float > > m_physicsLiftedRows;
			/** @brief What the physics step compares of a body to pair it. */
			struct PhysicsPairSide final
			{
				/** @brief Its world box. */
				Base::Math::Space3D::AACuboid< float > bounds;
				uint64_t creationNumber{0};
				uint32_t row{0};
				/** @brief Whether the solver moves it, awake or asleep. */
				bool isSolved{false};
			};
			/** @brief Per candidate of the octree sector being paired, what its pairs read (reused storage). */
			mutable std::vector< PhysicsPairSide > m_physicsPairSides;
			/** @brief The boxes of m_physicsPairSides, at the same places, laid out to be compared eight at a time. */
			mutable Physics::BoxColumns m_physicsPairBoxes;
			/** @brief The last position of each kinematic body (creation number → position), for its velocity. */
			mutable std::unordered_map< uint64_t, Base::Math::Vector< 3, float > > m_kinematicLastPositions;
			/** @brief The entities that had a pose to evaluate at the last processLogics(), in the order they were visited
			 * (logic thread only, reused storage). Weak: the application's logic may remove one before evaluatePoses(). */
			std::vector< std::weak_ptr< AbstractEntity > > m_posedEntities;
			/** @brief The constrained nodes, for evaluatePoses() (logic thread only). */
			Constraint::Solver m_constraintSolver;
			/** @brief The nodes constrained since the last evaluatePoses() (requestConstraintSolving()). */
			mutable std::vector< std::weak_ptr< Node > > m_requestedConstrainedNodes EMEN_GUARDED_BY(m_requestedConstrainedNodesAccess);
			/** @brief The physics joints of the scene (logic thread only). Mutable: the step runs from the const resolveCollisions(). */
			mutable PhysicsJointStep m_physicsJoints;
			/** @brief The nodes joined for the first time since the last physics step (requestPhysicsJoints()). */
			mutable std::vector< std::weak_ptr< Node > > m_requestedJointedNodes EMEN_GUARDED_BY(m_requestedJointedNodesAccess);
			/** @brief The characters left to fall, for evaluatePoses() (logic thread only). */
			RagdollKeeper m_ragdolls;
			/** @brief The characters left to fall since the last evaluatePoses() (requestRagdoll()). */
			mutable std::vector< std::weak_ptr< Node > > m_requestedRagdolls EMEN_GUARDED_BY(m_requestedRagdollsAccess);
			/** @brief The entities the last physics step moved (relocated in the octree after it). */
			std::vector< std::shared_ptr< AbstractEntity > > m_physicsMovedEntities;
			/** @brief The impacts of the last physics step (emitted after it, outside the physics octree lock). */
			std::vector< PhysicsImpact > m_physicsImpacts;
			/** @brief The kinematic characters the last physics step moved (their events notified after it). */
			mutable std::vector< std::shared_ptr< Component::CharacterController > > m_physicsCharacters;
			/** @brief The thread running the physics step while it holds m_physicsOctreeAccess (a default id otherwise). A
			 * content notification it raises (a character's capsule rebuilt) is DEFERRED: refiling the entity re-locks the
			 * physics octree, and the mutex is not recursive (the logic thread deadlocked on itself, 2026-10-07). */
			mutable std::atomic< std::thread::id > m_physicsStepThread;
			/** @brief The content notifications the physics step raised, handled once its lock is released (logic thread only). */
			mutable std::vector< std::shared_ptr< AbstractEntity > > m_physicsDeferredContent;
			/** @brief The islands of the physics step (P5): the union-find parents, per root whether all its bodies are slow
			 * and its key, and the sleeping islands to wake (reused storage). */
			mutable std::vector< uint32_t > m_physicsIslandParents;
			mutable std::vector< uint8_t > m_physicsIslandSlow;
			mutable std::vector< uint64_t > m_physicsIslandKeys;
			mutable std::vector< uint64_t > m_physicsWakingIslands;
			/** @brief The vehicles' wheels of the physics step, and their vehicle and wheel index (reused storage). */
			mutable std::vector< Physics::SoftStepSolver::Wheel > m_physicsWheels;
			mutable std::vector< std::pair< std::shared_ptr< Component::Vehicle >, uint32_t > > m_physicsWheelOwners;
			/** @brief The bodies the continuous pass sweeps (reused storage, like all of this pass). */
			mutable std::vector< uint32_t > m_continuousFastRows;
			/** @brief The dynamic obstacles, in the order of the bodies. */
			mutable std::vector< ContinuousObstacle > m_continuousObstacles;
			/** @brief The same ones by the minimum X of their box: a one-axis sweep and prune, and their boxes in that order. */
			mutable Base::Algorithms::KeyOrder m_continuousDynamicOrder;
			mutable Physics::BoxColumns m_continuousDynamicBoxes;
			/** @brief Per body, its place in that order (the maximum: none). */
			mutable std::vector< uint32_t > m_continuousObstacleSlots;
			/** @brief The rows of the obstacles that are not dynamic, in the order of the bodies, and their boxes. */
			mutable std::vector< uint32_t > m_continuousFixedRows;
			mutable Physics::BoxColumns m_continuousFixedBoxes;
			/** @brief Per-cycle physics recording of chosen root nodes (a measurement tool, sampled by processLogics()). */
			PhysicsRecorder m_physicsRecorder;
			/** @brief Per-cycle digest of the physics state (a replay's proof, sampled by processLogics()). */
			PhysicsDigest m_physicsDigest;
			/** @brief The next entity creation number (AbstractEntity::creationNumber()). Mutable: an entity is constructed
			 * from a const Scene reference; atomic: entities may be created from several threads. */
			mutable std::atomic< uint64_t > m_entityCreationCounter{0};
			/** @brief Scene-local random float generator. */
			Base::Randomizer< float > m_floatRandomizer;
			/** @brief Scene-local random integer generator. */
			Base::Randomizer< int > m_integerRandomizer;
			/** @brief Half-size of cubic scene boundary in meters. */
			float m_boundary{0};
			Physics::ContactProperties m_boundaryContact{Physics::DefaultStaticWorldContact}; ///< The world box walls' surface (setBoundaryContactProperties()).
			/** @brief Logic cycles processed: THE clock, lifetimeUS() and lifetimeMS() are derived from it when read.
			 * Counted by the logic thread (processLogics()), read by any thread: atomic, relaxed (a clock, no ordering
			 * with another datum). */
			std::atomic< uint64_t > m_lifetimeCycles{0};
			Base::Math::Vector< 3, float > m_windDirection{1.0F, 0.0F, 0.0F};
			float m_windStrength{0.0F};
			float m_windGustiness{0.35F};
			/* NOTE: The wind time the PREVIOUS frame displaced with. The motion-vector pass reads
			 * it to build the previous vertex position; feeding it the current time reports zero
			 * velocity for a moving vertex and the foliage smears under TAA. */
			float m_previousWindTime{0.0F};
			/* NOTE: The animation time the PREVIOUS frame was drawn with (Renderer::shaderTime()), for the same reason: a vertex
			 * a material moves with the time ('displace()') builds its previous position from it. Render thread only
			 * (updateVideoMemory()). Empty before the first frame. */
			std::optional< float > m_previousShaderTime;
			/** @brief Number of logic cycles executed. */
			size_t m_cycle{0};

			/* ============================================================
			 * [PRIVATE: THREAD SYNCHRONIZATION]
			 * Mutexes and atomic state.
			 * ============================================================ */

			/** @brief Flag carried by m_publishedSlot while its slot holds a publication the render thread has not taken yet. */
			static constexpr uint32_t FreshPublication{0x80000000U};
			/** @brief Mask extracting the slot index from m_publishedSlot. */
			static constexpr uint32_t PublishedSlotMask{~FreshPublication};
			/**
			 * @brief The middle slot of the logic → render triple buffer: the latest publication, plus FreshPublication
			 * while the render thread has not taken it. Exchanged by BOTH threads, so the three slots stay disjoint:
			 * m_writeSlot (logic), m_frameReadStateIndex (render), this one (in between). See RenderStateSlotCount.
			 */
			std::atomic_uint32_t m_publishedSlot{2};
			/** @brief The slot the next publication writes. Logic thread only. */
			uint32_t m_writeSlot{1};
			/** @brief Per state slot, bumped by the logic thread BEFORE it writes the slot (state synchronisation measurement). */
			std::array< std::atomic_uint64_t, RenderStateSlotCount > m_slotWriteGenerations{};
			/** @brief Publications since the scene was created (state synchronisation measurement). */
			std::atomic_uint64_t m_publicationCount{0};
			/** @brief Mutex protecting node tree operations. */
			mutable Base::Mutex m_sceneNodesAccess;
			/** @brief Mutex protecting static entity map. */
			mutable Base::Mutex m_staticEntitiesAccess;
			/** @brief Mutex protecting the requests of static entities. Taken last: nothing is called while it is held. */
			mutable Base::Mutex m_requestedStaticEntitiesAccess;
			/** @brief Mutex protecting the requests of constrained nodes. Taken last: nothing is called while it is held. */
			mutable Base::Mutex m_requestedConstrainedNodesAccess;
			/** @brief Mutex protecting the requests of joined nodes. Taken last: nothing is called while it is held. */
			mutable Base::Mutex m_requestedJointedNodesAccess;
			mutable Base::Mutex m_requestedRagdollsAccess;
			/** @brief Mutex protecting the removed entities. Taken last: nothing is called while it is held. */
			mutable Base::Mutex m_removedEntitiesAccess;
			/** @brief Mutex protecting physics octree. */
			mutable Base::Mutex m_physicsOctreeAccess;
			/** @brief Mutex protecting shadow map list. */
			mutable Base::Mutex m_renderToShadowMapAccess;
			/** @brief Mutex protecting texture target list. */
			mutable Base::Mutex m_renderToTextureAccess;
			/** @brief Mutex protecting view target list. */
			mutable Base::Mutex m_renderToViewAccess;
			/** @brief The entities the selection outline shows (setHighlightedEntities()), held weakly, in insertion order. */
			std::vector< std::weak_ptr< AbstractEntity > > m_highlightedEntities EMEN_GUARDED_BY(m_highlightedEntityAccess);
			/** @brief Mutex protecting m_highlightedEntities (set from any thread, read by the logic and render threads). */
			mutable Base::Mutex m_highlightedEntityAccess;

			/** @brief A highlighted entity's world render box in one render state slot, tagged with the entity it belongs to. */
			struct PublishedHighlight final
			{
				std::weak_ptr< AbstractEntity > entity;
				Base::Math::Space3D::AACuboid< float > worldBoundingBox;
			};

			/** @brief Written by publishStateForRendering() into the logic slot, read by highlightedWorldBoundingBoxes(). */
			std::array< std::vector< PublishedHighlight >, RenderStateSlotCount > m_publishedHighlights{};
			/** @brief The scene's own temporal discontinuities (a background swap, an IBL replaced at once). Any thread. */
			std::atomic_uint64_t m_temporalDiscontinuityEpoch{0};
			/** @brief Per render state slot: the scene's and the light set's discontinuities at the publication
			 * (temporalDiscontinuityEpoch()). Written by publishStateForRendering(), read by the render thread. */
			std::array< uint64_t, RenderStateSlotCount > m_publishedTemporalDiscontinuityEpochs{};
			/** @brief Raised from any thread (setBackground), consumed by processLogics()
			 * (logic thread) to push the background photometry to the view UBOs. */
			std::atomic_bool m_backgroundPhotometryDirty{false};
			/** @brief Deferred on-demand render target refresh (set anywhere, consumed by beginRenderFrame() outside any lock). */
			mutable std::atomic_bool m_onDemandRefreshPending{false};
			/** @brief Raised from any thread (applyBackgroundLighting), honored by
			 * processLogics() once the background resource is loaded. */
			std::atomic_bool m_backgroundLightingRequested{false};
			/** @brief Whether the punctual lights light the sea (setSeaLevelPunctualLighting()), applied when the scene
			 * creates the sea's instance; set while building, read by registerSceneVisualComponents() (any thread). */
			std::atomic_bool m_seaLevelPunctualLighting{true};
			/** @brief How far the listener is under the sea for the sound, 0 (the air) to 1: updateSeaSound()'s last
			 * answer, read by the console. */
			std::atomic< float > m_listenerImmersion{0.0F};
			/** @brief Whether the sea acts on the light that goes under it (enableSeaLight()). */
			std::atomic_bool m_seaLightEnabled{true};
			/** @brief True when the sky drives the ambient (applyAmbient): the baked
			 * irradiance is published and the scalar ambient pushed to the view UBOs is
			 * zeroed (see refreshAmbientLightProperties / updateEnvironmentIBL). */
			bool m_IBLAmbientEnabled{false};
			/** @brief Whether a dynamic sky's published IBL has signalled the once-probes yet. */
			bool m_IBLProbeSignalled{false};
			/** @brief Weight of the ambient pass' diffuse IBL leg, pushed to the view UBOs:
			 * 1 while the raster owns the indirect diffuse, 0 while a provider (RTGI) does.
			 * ⚠️ NOT a bool: it is a continuous knob, and a scene may later want a partial
			 * hand-over. See updateIBLDiffuseOwnership(). */
			float m_IBLDiffuseWeight{1.0F};
			/** @brief Whether an enabled effect provides the indirect diffuse, as the rendering thread saw it for its last
			 * frame (publishIndirectDiffuseProvider()); read by the logic thread (updateIBLDiffuseOwnership()). */
			std::atomic< bool > m_indirectDiffuseProvided{false};
			/** @brief Whether a frame is between beginRenderFrame() and endRenderFrame(): a node removed meanwhile is kept. */
			bool m_isFrameInProgress EMEN_GUARDED_BY(m_removedEntitiesAccess){false};
			/** @brief True after first enable() call succeeds. */
			bool m_initialized{false};
	};
}
