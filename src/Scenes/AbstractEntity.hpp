/*
 * src/Scenes/AbstractEntity.hpp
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
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>

/* Local inclusions for inheritances. */
#include "FlagArrayTrait.hpp"
#include "NameableTrait.hpp"
#include "LocatableInterface.hpp"
#include "ObserverTrait.hpp"
#include "ObservableTrait.hpp"

/* Local inclusions for usages. */
#include "Component/Abstract.hpp"
#include "ConditionVariable.hpp"
#include "Constants.hpp"
#include "Graphics/Material/StandardResource.hpp"
#include "Graphics/Renderable/MeshResource.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/HeldAxis.hpp"
#include "Math/OrientedCuboid.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Vector.hpp"
#include "Mutex.hpp"
#include "Physics/BodyPhysicalProperties.hpp"
#include "Physics/CollisionModelInterface.hpp"
#include "Physics/PhysicalMaterial.hpp"
#include "StaticVector.hpp"
#include "ThreadSafety.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Base
	{
		class Any;
		class Variant;
	}

	namespace Graphics::RenderableInstance
	{
		class Abstract;
	}

	namespace Physics
	{
		class MovableTrait;
	}

	namespace Resources
	{
		class Manager;
	}

	namespace Scenes
	{
		class AbstractEntity;
		class Scene;
		struct EntityDrawing;

		namespace Component
		{
			class CharacterController;
			class Vehicle;
		}
	}
}

namespace EmEn::Scenes
{
	/** @brief Types of visual debug overlays that can be enabled on entities. */
	enum class EMEN_API VisualDebugType : std::uint8_t
	{
		Axis,				///< Local coordinate system axes (RGB = XYZ).
		Velocity,			///< Velocity vector visualization for moving entities.
		CollisionShape,		///< PHYSICS extent: the collision model wireframe (adapts to model type). Vertex-coloured.
		RenderBoundingBox,	///< RENDER extent: the box that drives frustum culling. Solid cyan.
		Camera,				///< Camera frustum visualization.
	};

	/* ⚠️ An entity carries TWO extents and they are NOT the same object: the RENDER one
	 * (Component::renderBoundingBox() -> AbstractEntity::m_renderBoundingBox, culling) and the
	 * PHYSICS one (Component::localBoundingBox() -> m_collisionModel, collision). The physics one
	 * INHERITS the render one by default, which is why the two are so easily confused. Enable both
	 * helpers at once to see them apart — that comparison is the fastest way to catch a component
	 * leaking a visual extent into the collider. @see Component::Abstract::setContributesToPhysicalExtent() */

	/**
	 * @brief Builder for creating components with a fluent API.
	 *
	 * Provides a type-safe, chainable interface for constructing and configuring
	 * components before adding them to an entity. Supports setup callbacks and
	 * marking primary audiovisual devices.
	 *
	 * @tparam component_t The type of component to build. Must inherit from Component::Abstract.
	 *
	 * @see AbstractEntity::componentBuilder()
	 * @version 0.8.39
	 */
	template< typename component_t >
	class ComponentBuilder final
	{
		public:

			/**
			 * @brief Constructs a component builder.
			 *
			 * @param entity A reference to the entity that will own the component.
			 * @param componentName The name of the component (used for lookup and debugging).
			 */
			ComponentBuilder (AbstractEntity & entity, std::string componentName) noexcept
				: m_entity{entity},
				m_componentName{std::move(componentName)}
			{

			}

			/**
			 * @brief Sets up the component with a custom function.
			 *
			 * The setup function is called after component construction but before
			 * linking to the entity. Use this to configure component properties.
			 *
			 * @tparam function_t The type of setup function. Signature: void (component_t &)
			 * @param setupFunction The function to execute after component construction.
			 * @return ComponentBuilder & Reference to this builder for chaining.
			 */
			template< typename function_t >
			ComponentBuilder &
			setup (function_t && setupFunction) noexcept requires (std::is_invocable_v< function_t, component_t & >)
			{
				m_setupFunction = std::forward< function_t >(setupFunction);

				return *this;
			}

			/**
			 * @brief Marks the component as a primary device (for cameras and microphones).
			 *
			 * Primary devices receive special notification codes (PrimaryCameraCreated,
			 * PrimaryMicrophoneCreated) and may be registered as default AV devices.
			 *
			 * @return ComponentBuilder & Reference to this builder for chaining.
			 *
			 * @note Only applies to Component::Camera and Component::Microphone.
			 */
			ComponentBuilder &
			asPrimary () noexcept
			{
				m_isPrimaryDevice = true;

				return *this;
			}

			/**
			 * @brief Builds and adds the component to the entity.
			 *
			 * Creates the component with provided constructor arguments, executes the
			 * setup function if defined, and links the component to the entity. Triggers
			 * appropriate notification codes based on component type.
			 *
			 * @tparam ctor_args The types of constructor arguments.
			 * @param args Constructor arguments for the component (forwarded after componentName and entity).
			 * @return std::shared_ptr< component_t > Shared pointer to the created component, or nullptr if entity is full (MaxComponentCount reached).
			 *
			 * @note This method handles notification dispatch in the .cpp file to ensure a single notification site (it was a requirement of std::any's typeinfo identity across the shared library; Base::Any compares a type-name hash, which does not need it).
			 */
			template< typename... ctor_args >
			std::shared_ptr< component_t >
			build (ctor_args &&... args) noexcept requires (std::is_base_of_v< Component::Abstract, component_t >);

		private:

			AbstractEntity & m_entity;
			std::string m_componentName;
			std::function< void(component_t &) > m_setupFunction{nullptr};
			bool m_isPrimaryDevice{false};
	};

	/**
	 * @brief Defines the base of an entity in the 3D world composed with components.
	 *
	 * AbstractEntity is the foundational class for all entities in Emeraude Engine's scene graph
	 * (Node, StaticEntity). It provides component management, physical properties, bounding primitives,
	 * observer pattern integration, and double-buffering for thread-safe rendering.
	 *
	 * Entities follow a composition-over-inheritance pattern: behaviors are added via Components
	 * (Visual, Camera, Light, SoundEmitter, etc.) rather than subclassing.
	 *
	 * @note [THREAD-SAFETY] Component access (m_components) is thread-safe (protected by m_componentsMutex).
	 *	   Other members are read-safe, write-unsafe: multiple threads can safely read simultaneously,
	 *	   but writes must be externally synchronized. The caller is responsible for ensuring thread-safety
	 *	   if entities are modified concurrently.
	 *
	 * @note [DOUBLE-BUFFERING] publishStateForRendering() and getWorldCoordinatesStateForRendering()
	 *	   provide thread-safe separation between logic thread (writes) and render thread (reads).
	 *	   Logic thread updates entity state, then publishes to render buffer. Render thread reads
	 *	   from stable buffer without blocking logic thread.
	 *
	 * @note [OBSERVER PATTERN] Entities observe their components (ObserverTrait) and notify observers
	 *	   of content changes (ObservableTrait). This enables automatic registration with Scene subsystems
	 *	   (Graphics, Audio, Physics) when components are added/removed.
	 *
	 * @extends EmEn::Base::FlagArrayTrait< 8 > Provides 8 boolean flags, with 7 used by this base class.
	 * @extends EmEn::Base::NameableTrait An entity has a unique name for identification and debugging.
	 * @extends EmEn::Scenes::LocatableInterface An entity is insertable to octree spatial partitioning systems.
	 * @extends EmEn::Base::ObserverTrait An entity observes its components for ComponentContentModified notifications.
	 * @extends EmEn::Base::ObservableTrait An entity notifies observers (Scene) of component creation/destruction and content changes.
	 *
	 * @see Node, StaticEntity, ComponentBuilder
	 * @see @docs/scene-graph-architecture.md
	 * @version 0.8.39
	 */
	class EMEN_LEAN_API AbstractEntity : public Base::FlagArrayTrait< 8 >, public Base::NameableTrait, public LocatableInterface, public Base::ObserverTrait, public Base::ObservableTrait
	{
		public:

			/**
			 * @brief Observable notification codes emitted by AbstractEntity.
			 *
			 * These codes are sent via ObservableTrait::notify() when components are
			 * created or destroyed. Scene observes these notifications to register
			 * components with appropriate subsystems (Graphics, Audio, Physics).
			 *
			 * @note Component-specific codes (CameraCreated, VisualCreated, etc.) carry
			 *	   std::shared_ptr< component_t > in the notification data (a Base::Any).
			 * @note Generic codes (ComponentCreated, ComponentDestroyed) carry
			 *	   std::shared_ptr< Component::Abstract >.
			 */
			enum NotificationCode : std::uint8_t
			{
				/* Main notifications */
				EntityContentModified,		///< Entity's content has changed (bounding primitives, properties).
				ComponentCreated,			 ///< Generic: any component added (carries std::shared_ptr< Component::Abstract >).
				ComponentDestroyed,		   ///< Generic: any component removed.
				ModifierCreated,			  ///< Generic: any AbstractModifier added.
				ModifierDestroyed,			///< Generic: any AbstractModifier removed.
				/* Specific component notifications */
				CameraCreated,				///< Component::Camera added (non-primary).
				PrimaryCameraCreated,		 ///< Component::Camera added (marked as primary via asPrimary()).
				CameraDestroyed,			  ///< Component::Camera removed.
				MicrophoneCreated,			///< Component::Microphone added (non-primary).
				PrimaryMicrophoneCreated,	 ///< Component::Microphone added (marked as primary via asPrimary()).
				MicrophoneDestroyed,		  ///< Component::Microphone removed.
				DirectionalLightCreated,	  ///< Component::DirectionalLight added.
				DirectionalLightDestroyed,	///< Component::DirectionalLight removed.
				PointLightCreated,			///< Component::PointLight added.
				PointLightDestroyed,		  ///< Component::PointLight removed.
				SpotLightCreated,			 ///< Component::SpotLight added.
				SpotLightDestroyed,		   ///< Component::SpotLight removed.
				LineLightCreated,			 ///< Component::LineLight added.
				LineLightDestroyed,		   ///< Component::LineLight removed.
				SoundEmitterCreated,		  ///< Component::SoundEmitter added.
				SoundEmitterDestroyed,		///< Component::SoundEmitter removed.
				VisualCreated,				///< Component::Visual added.
				VisualComponentDestroyed,	 ///< Component::Visual removed.
				MultipleVisualsCreated,	   ///< Component::MultipleVisuals added.
				MultipleVisualsComponentDestroyed, ///< Component::MultipleVisuals removed.
				ParticlesEmitterCreated,	  ///< Component::ParticlesEmitter added.
				ParticlesEmitterDestroyed,	///< Component::ParticlesEmitter removed.
				DirectionalPushModifierCreated,   ///< Component::DirectionalPushModifier added.
				DirectionalPushModifierDestroyed, ///< Component::DirectionalPushModifier removed.
				SphericalPushModifierCreated,	 ///< Component::SphericalPushModifier added.
				SphericalPushModifierDestroyed,   ///< Component::SphericalPushModifier removed.
				WeightCreated,				///< Component::Weight added.
				WeightDestroyed,			  ///< Component::Weight removed.
				CloudVolumeCreated,		   ///< Component::CloudVolume added.
				CloudVolumeDestroyed,		 ///< Component::CloudVolume removed.
				FlameVolumeCreated,		   ///< Component::FlameVolume added.
				FlameVolumeDestroyed,		 ///< Component::FlameVolume removed.
				BlastVolumeCreated,		   ///< Component::BlastVolume added.
				BlastVolumeDestroyed,		 ///< Component::BlastVolume removed.
				CelestialClockCreated,		 ///< Component::CelestialClock added.
				CelestialClockDestroyed,	 ///< Component::CelestialClock removed.
				/* Enumeration boundary. */
				MaxEnum					   ///< Total count of notification codes.
			};

			/**
			 * @brief Maximum number of components per entity.
			 *
			 * This limit ensures fixed-size storage (StaticVector) for performance and
			 * predictable memory usage. Attempting to add components beyond this limit
			 * will fail (ComponentBuilder::build() returns nullptr).
			 */
			static constexpr size_t MaxComponentCount{8};

			/** @brief The least thickness of what an entity draws or collides with, in metres: 1 mm on each side of a flat mesh. */
			static constexpr float LeastWorldThickness{0.002F};

			/** @brief The same thickness never exceeds this share of the largest side: a model of a centimetre is not swollen by it. */
			static constexpr float LeastThicknessRatio{0.01F};

			/**
			 * @brief Copy constructor (deleted).
			 *
			 * Entities cannot be copied due to their complex internal state (components,
			 * observer relationships, scene references). Use shared_ptr for shared ownership.
			 *
			 * @param copy A reference to the copied instance.
			 */
			AbstractEntity (const AbstractEntity & copy) noexcept = delete;

			/**
			 * @brief Move constructor (deleted).
			 *
			 * Entities cannot be moved due to observer pattern relationships and scene
			 * ownership semantics. Create new entities instead.
			 *
			 * @param copy A reference to the moved instance.
			 */
			AbstractEntity (AbstractEntity && copy) noexcept = delete;

			/**
			 * @brief Copy assignment (deleted).
			 *
			 * @param copy A reference to the copied instance.
			 * @return AbstractEntity &
			 */
			AbstractEntity & operator= (const AbstractEntity & copy) noexcept = delete;

			/**
			 * @brief Move assignment (deleted).
			 *
			 * @param copy A reference to the moved instance.
			 * @return AbstractEntity &
			 */
			AbstractEntity & operator= (AbstractEntity && copy) noexcept = delete;

			/**
			 * @brief Destructs the abstract entity.
			 *
			 * Automatically unlinks all components and detaches observer relationships.
			 * Derived classes (Node, StaticEntity) handle cleanup of their specific resources.
			 */
			~AbstractEntity () override = default;

			/** @copydoc EmEn::Scenes::LocatableInterface::setCollisionModel(std::unique_ptr< Physics::CollisionModelInterface >) */
			void setCollisionModel (std::unique_ptr< Physics::CollisionModelInterface > model) noexcept override;

			/**
			 * @brief Returns the world-space VISUAL extent of this entity.
			 *
			 * @note This is what the entity is culled on, and it is deliberately not the collision model.
			 *
			 * @note ⚠️ Before this existed, an entity was culled as a POINT at its origin: a 250-unit
			 * terrain tile, or a cell holding a thousand instanced trees, vanished while filling half the
			 * screen. Returns an invalid box when the entity draws nothing, and callers must fall
			 * back to the position point in that case.
			 *
			 * @return Base::Math::Space3D::AACuboid< float >
			 */
			[[nodiscard]]
			Base::Math::Space3D::AACuboid< float >
			getWorldRenderBoundingBox () const noexcept
			{
				if ( !m_renderBoundingBox.isValid() )
				{
					return {};
				}

				const Base::Math::OrientedCuboid< float > orientedBox{m_renderBoundingBox, this->getWorldCoordinates()};

				return orientedBox.getAxisAlignedBox();
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::hasCollisionModel() const */
			[[nodiscard]]
			bool
			hasCollisionModel () const noexcept override
			{
				return m_collisionModel != nullptr;
			}

			/**
			 * @brief Returns whether the entity's collision model was withdrawn [PHYSICS].
			 *
			 * setCollisionModel(nullptr) on an entity that had a model withdraws it: the entity is no body
			 * any more (the scene takes it out of the physics octree), and nothing gives it one back —
			 * neither onComponentsUpdated() (default box, character capsule) nor the physics step's character
			 * controller — until setCollisionModel() sets a model again. A corpse that must not stay a
			 * standing wall is the use.
			 *
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isCollisionModelWithdrawn () const noexcept
			{
				return this->isFlagEnabled(IsCollisionModelWithdrawn);
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::collisionModel() const */
			[[nodiscard]]
			const Physics::CollisionModelInterface *
			collisionModel () const noexcept override
			{
				return m_collisionModel.get();
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::collisionModel() */
			[[nodiscard]]
			Physics::CollisionModelInterface *
			collisionModel () noexcept override
			{
				return m_collisionModel.get();
			}

			/**
			 * @brief Returns whether the entity has a character controller, without a lock.
			 * @note Nearly no entity has one, and the physics step asks every body at every cycle.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasCharacterController () const noexcept
			{
				/* NOTE: Relaxed: it announces nothing, the component itself is read under its mutex. */
				return m_hasCharacterController.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Returns whether the entity has a vehicle, without a lock.
			 * @see hasCharacterController()
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasVehicle () const noexcept
			{
				return m_hasVehicle.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Returns the entity's kinematic character controller component, if it has one (physics overhaul P4).
			 * @note An entity with one is moved by it, kinematic for the physics step, with a capsule collision model.
			 * @return std::shared_ptr< Component::CharacterController > nullptr without one.
			 */
			[[nodiscard]]
			std::shared_ptr< Component::CharacterController >
			characterController () const noexcept
			{
				if ( !this->hasCharacterController() )
				{
					return nullptr;
				}

				const Base::MutexLock lock{m_componentsMutex};

				return m_characterController;
			}

			/**
			 * @brief Returns the entity's vehicle component, if it has one (the wheeled vehicle, decisions 15).
			 * @note Its chassis is this entity's dynamic body; the physics step casts and solves its wheels.
			 * @return std::shared_ptr< Component::Vehicle > nullptr without one.
			 */
			[[nodiscard]]
			std::shared_ptr< Component::Vehicle >
			vehicle () const noexcept
			{
				if ( !this->hasVehicle() )
				{
					return nullptr;
				}

				const Base::MutexLock lock{m_componentsMutex};

				return m_vehicle;
			}

			/**
			 * @brief Returns the parent scene where the entity lives.
			 *
			 * @return const Scene & Reference to the scene that owns this entity.
			 *
			 * @note The scene reference is immutable and valid for the entity's lifetime.
			 *	   Entity is destroyed when scene is destroyed.
			 */
			[[nodiscard]]
			const Scene &
			parentScene () const noexcept
			{
				return m_scene;
			}

			/**
			 * @brief Returns the physical properties (read-only) [PHYSICS].
			 *
			 * Physical properties are aggregated from all components with physical
			 * properties enabled (mass, drag, inertia, centre of mass). Properties are
			 * automatically updated when components are added/removed or modified.
			 * What the entity's surface gives a contact is contactProperties().
			 *
			 * @return const Physics::BodyPhysicalProperties & Reference to aggregated properties.
			 *
			 * @note To modify properties, use the non-const overload or modify component properties.
			 * @see hasBodyPhysicalProperties()
			 */
			const Physics::BodyPhysicalProperties &
			bodyPhysicalProperties () const noexcept
			{
				return m_bodyPhysicalProperties;
			}

			/**
			 * @brief Returns the physical properties (writable) [PHYSICS].
			 *
			 * Allows direct modification of aggregated physical properties. Note that
			 * properties are recalculated when components change, so manual modifications
			 * may be overwritten.
			 *
			 * @return Physics::BodyPhysicalProperties & Writable reference to aggregated properties.
			 *
			 * @warning Manual changes to properties are overwritten when components are added/removed.
			 *		  Prefer modifying individual component properties instead.
			 */
			Physics::BodyPhysicalProperties &
			bodyPhysicalProperties () noexcept
			{
				return m_bodyPhysicalProperties;
			}

			/**
			 * @brief Returns whether the entity has any components.
			 *
			 * @return bool True if at least one component is attached, false if empty.
			 *
			 * @note This method is thread-safe (protected by m_componentsMutex).
			 */
			[[nodiscard]]
			bool
			hasComponent () const noexcept
			{
				const Base::MutexLock lock{m_componentsMutex};

				return !m_components.empty();
			}

			/**
			 * @brief Returns whether a named component exists in the entity.
			 *
			 * @param name The name of the component to search for.
			 * @return bool True if a component with this name exists, false otherwise.
			 *
			 * @note This method is thread-safe (protected by m_componentsMutex).
			 * @see getComponent()
			 */
			[[nodiscard]]
			bool containsComponent (std::string_view name) const noexcept;

			/**
			 * @brief Returns a component by name (untyped version).
			 *
			 * Retrieves a component by name without type casting. Prefer the templated
			 * overload for type-safe access.
			 *
			 * @param name The name of the component to retrieve.
			 * @return std::shared_ptr< Component::Abstract > Shared pointer to the component, or nullptr if not found.
			 *
			 * @note This method is thread-safe (protected by m_componentsMutex).
			 * @see getComponent< component_t >()
			 */
			[[nodiscard]]
			std::shared_ptr< Component::Abstract > getComponent (std::string_view name) noexcept;

			/**
			 * @brief Gets a component by name with automatic type casting.
			 *
			 * Type-safe retrieval with automatic downcast to the expected component type.
			 * Returns nullptr if the component doesn't exist or has the wrong type.
			 *
			 * @tparam component_t The exact type of the component: a final class inheriting Component::Abstract (no
			 * RTTI: Component::Abstract::isComponent() compares the per-leaf classUID()).
			 * @param name The name of the component to retrieve.
			 * @return std::shared_ptr< component_t > Shared pointer to the component cast to component_t, or nullptr if not found or wrong type.
			 *
			 * @note This method is thread-safe (protected by m_componentsMutex).
			 * @see containsComponent(), getComponentsOfType()
			 */
			template< typename component_t >
			std::shared_ptr< component_t >
			getComponent (std::string_view name) noexcept requires (std::is_final_v< component_t > && std::is_base_of_v< Component::Abstract, component_t >)
			{
				const Base::MutexLock lock{m_componentsMutex};

				for ( const auto & component : m_components )
				{
					if ( component->name() == name )
					{
						if ( !component->template isComponent< component_t >() )
						{
							return nullptr;
						}

						return std::static_pointer_cast< component_t >(component);
					}
				}

				return nullptr;
			}

			/**
			 * @brief Gets all components of a specific type.
			 *
			 * Retrieves all components of the specified type. Useful for
			 * iterating over all lights, visuals, etc. without knowing their names.
			 *
			 * @tparam component_t The exact type of the components: a final class inheriting Component::Abstract.
			 * @return Base::StaticVector< std::shared_ptr< component_t >, MaxComponentCount > Vector of all components matching the type (may be empty).
			 *
			 * @note This method is thread-safe (protected by m_componentsMutex).
			 * @note Exact type only (no RTTI: the per-leaf classUID() is compared); component_t is final, so nothing
			 * derives from it.
			 */
			template< typename component_t >
			Base::StaticVector< std::shared_ptr< component_t >, MaxComponentCount >
			getComponentsOfType () noexcept requires (std::is_final_v< component_t > && std::is_base_of_v< Component::Abstract, component_t >)
			{
				const Base::MutexLock lock{m_componentsMutex};

				Base::StaticVector< std::shared_ptr< component_t >, MaxComponentCount > result;

				for ( const auto & component : m_components )
				{
					if ( component->template isComponent< component_t >() )
					{
						result.push_back(std::static_pointer_cast< component_t >(component));
					}
				}

				return result;
			}

			/**
			 * @brief Executes a function per component with thread-safe access (non-const version).
			 *
			 * Iterates over all components and applies the provided function. The mutex is held
			 * during the entire iteration, so keep the function fast to avoid blocking other threads.
			 *
			 * @tparam function_t The type of function. Signature: void (Component::Abstract &)
			 * @param processComponent The function to execute for each component.
			 *
			 * @note This method is thread-safe (protected by m_componentsMutex).
			 * @warning The function runs UNDER m_componentsMutex (the render gathers walk every entity every frame: no copy
			 * of the list here), and the mutex is not recursive: the function must not call this entity's component API
			 * (getComponent(), containsComponent(), componentBuilder(), add / remove...) — a deadlock. Collect during the
			 * walk, act after it (projet-alpha's AssetLoader does).
			 */
			template< typename function_t >
			void
			forEachComponent (function_t && processComponent) noexcept requires (std::is_invocable_v< function_t, Component::Abstract & >)
			{
				const Base::MutexLock lock{m_componentsMutex};

				for ( const auto & component : m_components )
				{
					/* NOTE: called once per component: never forwarded (a forwarded rvalue callable would be used after move). */
					processComponent(*component.get());
				}
			}

			/**
			 * @brief Asks for a visit of the entity by the next logic cycle, and for its publication into every render state
			 * slot: something the logic or a frame reads has changed.
			 * @note Nothing by default: a node is visited at every cycle. A static entity is not (StaticEntity::requestLogics()).
			 * @note ANY thread, AFTER the change was written.
			 */
			virtual
			void
			requestLogics () const noexcept
			{

			}

			/**
			 * @brief Executes a function per component with thread-safe access (const version).
			 *
			 * Const overload for read-only iteration over components.
			 *
			 * @tparam function_t The type of function. Signature: void (const Component::Abstract &)
			 * @param processComponent The function to execute for each component.
			 *
			 * @note This method is thread-safe (protected by m_componentsMutex).
			 */
			template< typename function_t >
			void
			forEachComponent (function_t && processComponent) const noexcept requires (std::is_invocable_v< function_t, const Component::Abstract & >)
			{
				const Base::MutexLock lock{m_componentsMutex};

				for ( const auto & component : m_components )
				{
					/* NOTE: called once per component: never forwarded (a forwarded rvalue callable would be used after move). */
					processComponent(*component.get());
				}
			}

			/**
			 * @brief Removes a component by its name from this entity.
			 *
			 * Unlinks the component, triggers destruction notifications, and updates entity properties.
			 *
			 * @param name The name of the component to remove.
			 * @return bool True if the component existed and was removed, false if not found.
			 *
			 * @note This method is thread-safe (protected by m_componentsMutex).
			 * @see clearComponents()
			 */
			bool removeComponent (std::string_view name) noexcept;

			/**
			 * @brief Removes all components from this entity.
			 *
			 * Unlinks all components, triggers destruction notifications for each, and resets
			 * entity properties (bounding primitives, physical properties, flags).
			 *
			 * @note This method is thread-safe (protected by m_componentsMutex).
			 * @see removeComponent()
			 */
			void clearComponents () noexcept;

			/**
			 * @brief Suspends the entity and all its components.
			 *
			 * Called when the scene is disabled. This releases pooled resources
			 * (audio sources, etc.) while preserving state for later restoration.
			 * Calls onSuspend() for entity-specific cleanup, then suspends all components.
			 *
			 * @note This method is thread-safe (protected by m_componentsMutex).
			 * @see wakeup() To restore activity.
			 */
			void suspend () noexcept;

			/**
			 * @brief Wakes up the entity and all its components.
			 *
			 * Called when the scene is re-enabled. This reacquires pooled resources
			 * and restores state from before suspend().
			 * Calls onWakeup() for entity-specific restoration, then wakes up all components.
			 *
			 * @note This method is thread-safe (protected by m_componentsMutex).
			 * @see suspend() To release resources.
			 */
			void wakeup () noexcept;

			/**
			 * @brief Creates a component builder for fluent API construction.
			 *
			 * Entry point for the ComponentBuilder pattern. Use this to construct and configure
			 * components with a chainable interface before adding them to the entity.
			 *
			 * @tparam component_t The type of component to build (must inherit Component::Abstract).
			 * @param componentName The name of the component (must be unique within this entity).
			 * @return ComponentBuilder< component_t > Builder instance for method chaining.
			 *
			 * @see ComponentBuilder
			 */
			template< typename component_t >
			ComponentBuilder< component_t >
			componentBuilder (const std::string & componentName) noexcept
			{
				return ComponentBuilder< component_t >(*this, componentName);
			}

			/**
			 * @brief Enables a visual debug overlay for this entity.
			 *
			 * Creates visual components to display debug information (axes, velocity, bounding
			 * shapes, camera frustum). Debug visuals are rendered like regular components.
			 *
			 * @param resourceManager Reference to the resource manager (used to create debug meshes).
			 * @param type The type of visual debug to enable.
			 *
			 * @note Debug visuals are created as internal components and updated automatically.
			 * @see disableVisualDebug(), toggleVisualDebug(), VisualDebugType
			 */
			void enableVisualDebug (Resources::Manager & resourceManager, VisualDebugType type) noexcept;

			/**
			 * @brief Disables a visual debug overlay for this entity.
			 *
			 * Removes the debug visual component created by enableVisualDebug().
			 *
			 * @param type The type of visual debug to disable.
			 *
			 * @see enableVisualDebug(), toggleVisualDebug()
			 */
			void disableVisualDebug (VisualDebugType type) noexcept;

			/**
			 * @brief Toggles the visibility of a debug overlay and returns the new state.
			 *
			 * Enables the debug visual if currently disabled, disables if currently enabled.
			 *
			 * @param resourceManager Reference to the resource manager (used if enabling).
			 * @param type The type of visual debug to toggle.
			 * @return bool True if debug visual is now enabled, false if now disabled.
			 *
			 * @see enableVisualDebug(), disableVisualDebug()
			 */
			bool toggleVisualDebug (Resources::Manager & resourceManager, VisualDebugType type) noexcept;

			/**
			 * @brief Returns whether a visual debug overlay is currently displayed.
			 *
			 * @param type The type of visual debug to query.
			 * @return bool True if the debug visual is enabled, false otherwise.
			 *
			 * @see enableVisualDebug(), disableVisualDebug()
			 */
			[[nodiscard]]
			bool isVisualDebugEnabled (VisualDebugType type) const noexcept;

			/**
			 * @brief Updates component logics and returns whether the entity has moved in the scene.
			 *
			 * Called once per engine cycle by the Scene. Processes all component logic updates,
			 * removes components marked for deletion (shouldBeRemoved()), and delegates to
			 * derived class via onProcessLogics().
			 *
			 * @param scene Reference to the parent scene.
			 * @param engineCycle The current engine cycle number (used to track movement).
			 * @return bool True if the entity moved during this cycle, false otherwise.
			 *
			 * @note Components marked shouldBeRemoved() are automatically removed during this call.
			 * @note Movement state is tracked via m_lastUpdatedMoveCycle for hasMoved() queries.
			 * @see hasMoved(), onProcessLogics()
			 */
			bool processLogics (const Scene & scene, size_t engineCycle) noexcept;

			/**
			 * @brief Returns whether a component had a pose to evaluate at the last processLogics(): evaluatePoses().
			 * @note LOGIC thread.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			needsPoseEvaluation () const noexcept
			{
				return m_needsPoseEvaluation;
			}

			/**
			 * @brief Evaluates the poses of the components, after the physics step and the application's logic of the cycle.
			 * @note LOGIC thread, from Scene::evaluatePoses(), between processLogics() and publishStateForRendering(). The render
			 * box follows the pose at once: both are published together. The collision shape follows it at the next
			 * processLogics(), before the physics step reads it.
			 */
			void evaluatePoses () noexcept;

			/**
			 * @brief Declares that the scene took this entity down, whoever still holds a pointer to it.
			 * @note Any thread. The nodes whose constraints refer to nothing else are let go at their next logic cycle.
			 */
			void
			declareRemovedFromScene () noexcept
			{
				m_isRemovedFromScene.store(true, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns whether the scene took this entity down.
			 * @note Any thread.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isRemovedFromScene () const noexcept
			{
				return m_isRemovedFromScene.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Makes every component act on the end of a load it recorded (Component::Abstract::settleLoadedResource()):
			 * the entity's extents and properties are then derived from the loaded resources.
			 * @note What processLogics() does at the next cycle of a running scene, for a scene that has no cycle yet.
			 * @pre The thread that BUILDS the scene, the scene not enabled yet (Scene::settleLoadedContent()). On a running
			 * scene this is the logic thread's work: do not call it from another thread.
			 * @return bool True when a component had a load to act on.
			 */
			bool settleLoadedContent () noexcept;

			/**
			 * @brief Returns whether the entity has moved since the last cycle [PHYSICS].
			 *
			 * Used by Scene to determine if entity needs spatial partitioning (octree) updates.
			 *
			 * @param engineCycle The current engine cycle number.
			 * @return bool True if entity moved in the previous cycle (engineCycle - 1), false otherwise.
			 *
			 * @note Movement is tracked by comparing m_lastUpdatedMoveCycle (set in processLogics()).
			 * @see processLogics()
			 */
			[[nodiscard]]
			bool
			hasMoved (size_t engineCycle) const noexcept
			{
				return m_lastUpdatedMoveCycle >= engineCycle - 1;
			}

			/**
			 * @brief Records the world frame the scene has just filed the entity with [LOGIC THREAD].
			 * @param worldCoordinates The entity's world coordinates at that filing.
			 */
			void
			recordFiledFrame (const Base::Math::CartesianFrame< float > & worldCoordinates) noexcept
			{
				m_filedPosition = worldCoordinates.position();
				m_filedUpward = worldCoordinates.upwardVector();
				m_filedBackward = worldCoordinates.backwardVector();
				m_filedScale = worldCoordinates.scalingFactor();
				m_filedFrameRecorded = true;
			}

			/**
			 * @brief Returns whether the scene must refile the entity in its physics octree: never recorded, or its world
			 * frame moved since [LOGIC THREAD].
			 * @note An entity's own processLogics() reports only ITS moves: a child moved by its parent, a frame set by a
			 * component (a wheel's suspension), an animated hierarchy would stay in its first sector.
			 * @param worldCoordinates The entity's current world coordinates.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			movedSinceFiled (const Base::Math::CartesianFrame< float > & worldCoordinates) const noexcept
			{
				return !m_filedFrameRecorded ||
					m_filedPosition != worldCoordinates.position() ||
					m_filedUpward != worldCoordinates.upwardVector() ||
					m_filedBackward != worldCoordinates.backwardVector() ||
					m_filedScale != worldCoordinates.scalingFactor();
			}

			/**
			 * @brief Returns the scene time when the entity was created (in milliseconds).
			 *
			 * @return uint32_t Entity creation timestamp in scene time (milliseconds).
			 *
			 * @note This is scene time, not system time. Value is relative to scene start.
			 */
			[[nodiscard]]
			uint32_t
			birthTime () const noexcept
			{
				return m_birthTime;
			}

			/**
			 * @brief Returns the entity's creation number in its scene: 0 for the root node, then 1, 2, … in creation order.
			 * @note Stable for the entity's lifetime and independent of WHEN its resources finish loading: the physics
			 * sorts its contact pairs and keys its persistent manifolds with it (an order taken from the octree, or from
			 * addresses, changes between launches — docs/physics-overhaul.md § 6).
			 * @return uint64_t
			 */
			[[nodiscard]]
			uint64_t
			creationNumber () const noexcept
			{
				return m_creationNumber;
			}

			/**
			 * @brief Returns whether the entity is renderable.
			 *
			 * An entity is renderable if it has at least one component with rendering capability
			 * (Visual, MultipleVisuals, ParticlesEmitter, debug visuals).
			 *
			 * @return bool True if entity has renderable components, false otherwise.
			 *
			 * @note Automatically set based on component properties (updateEntityProperties()).
			 * @warning The LOGIC side only — the thread that changes the entity's components. updateEntityProperties()
			 * resets the flag before it finds a drawing component: a rendering frame that read it in between left a drawn
			 * entity out. A frame asks isPublishedRenderable(), the answer of its render state.
			 */
			[[nodiscard]]
			bool
			isRenderable () const noexcept
			{
				return this->isFlagEnabled(IsRenderable);
			}

			/**
			 * @brief Returns what the entity's surface gives a contact (friction, restitution, rolling resistance)
			 * [PHYSICS].
			 * @note Resolved, in order: the entity's own override (setContactProperties()), else the contact the
			 * physical material of its first component that shapes the collider declares (the first layer of what it
			 * draws: Graphics::Material::Interface::physicalMaterial()), else Physics::DefaultBodyContact. The contact
			 * solver combines it with the other side's (Physics::ContactProperties::combine()).
			 * @note LOGIC thread (the physics step reads it); a material's contact is read when the components update
			 * (a component that finished loading included): declare it before the entity is built. A component whose
			 * renderable is still loading does not speak yet: the contact is derived again when its load ends.
			 * @return const Physics::ContactProperties &
			 */
			[[nodiscard]]
			const Physics::ContactProperties &
			contactProperties () const noexcept
			{
				return m_contactProperties;
			}

			/**
			 * @brief Overrides the contact of this entity's surface, whatever its material declares [PHYSICS].
			 * @note For a per-body feel on a SHARED material (the toolkit's colours, a store material): a contact
			 * declared on the material would change every body drawn with it. Same thread as contactProperties().
			 * @param contact A reference to the contact properties (Physics::ContactProperties::isValid()).
			 * @return bool False (and a warning) when refused: nothing changed.
			 */
			bool setContactProperties (const Physics::ContactProperties & contact) noexcept;

			/**
			 * @brief Withdraws the override: the material's contact (or the default) applies again [PHYSICS].
			 */
			void clearContactProperties () noexcept;

			/**
			 * @brief Returns whether the entity's contact is its own override [PHYSICS].
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasContactPropertiesOverride () const noexcept
			{
				return m_contactOverride.has_value();
			}

			/**
			 * @brief Decides whether this entity participates in collision detection [PHYSICS].
			 *
			 * This is the AUTHOR's decision and it is final: onComponentsUpdated() no longer derives
			 * the state once it has been called. Disable it for non-solid visuals (clouds, foliage,
			 * triggers); enable it for a solid STATIC entity that declares no mass — the constraint
			 * solver treats every non-movable body as infinitely heavy, so a building, a wall or a
			 * rock needs no mass to be solid, only this call.
			 * A change re-evaluates the entity's place in the physics octree (onContentModified()).
			 *
			 * @param state True to enable collision detection, false to disable.
			 *
			 * @note ⚠️ Call it on an entity already owned by a shared pointer (the notification uses
			 * shared_from_this()), i.e. after the Toolkit or the scene created it.
			 * @see isCollidable()
			 */
			void
			setCollidable (bool state) noexcept
			{
				this->setFlag(IsCollisionAuthored, true);

				if ( this->isCollidable() == state )
				{
					return;
				}

				this->setFlag(IsCollisionDisabled, !state);

				this->onContentModified();
			}

			/**
			 * @brief Returns whether the entity participates in collision detection [PHYSICS].
			 *
			 * Until setCollidable() decides it, the state is DERIVED from the components by
			 * onComponentsUpdated(): collidable when at least one component declares a non-null mass.
			 * A static entity built with the default BodyPhysicalProperties{} is therefore
			 * walk-through unless its author calls setCollidable(true).
			 *
			 * @return bool True if collision is enabled, false if disabled.
			 *
			 * @see setCollidable()
			 */
			[[nodiscard]]
			bool
			isCollidable () const noexcept
			{
				return !this->isFlagEnabled(IsCollisionDisabled);
			}

			/**
			 * @brief Tells whether the characters (Component::CharacterController) and this entity go through each other [PHYSICS].
			 *
			 * It neither stops them, nor is it pushed by them, nor is it a ground for their feet. The rest of the scene still meets it.
			 *
			 * @note LOGIC thread, or the thread that builds the scene.
			 * @note Unreal Engine 5: the collision profile `Ragdoll`, which ignores the pawns.
			 * @param state True for a body on the ground no one should stumble on.
			 */
			void
			setPassedByCharacters (bool state) noexcept
			{
				this->setFlag(IsPassedByCharacters, state);
			}

			/**
			 * @brief Returns whether the characters and this entity go through each other [PHYSICS].
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isPassedByCharacters () const noexcept
			{
				return this->isFlagEnabled(IsPassedByCharacters);
			}

			/**
			 * @brief Tells whether what sleeps against this entity goes on sleeping when it leaves its place: removed, moved, no longer solid [PHYSICS].
			 *
			 * For a solid that something else replaces, or that is still seen there: the bodies of a character that keeps its last pose.
			 *
			 * @note LOGIC thread, or the thread that builds the scene. Before it leaves.
			 * @note PhysX: PxScene::removeActor() with `wakeOnLostTouch` false.
			 * @param state True for one that leaves without waking anything. Default false: what it held falls.
			 */
			void
			setLeavingUnnoticed (bool state) noexcept
			{
				this->setFlag(IsLeavingUnnoticed, state);
			}

			/**
			 * @brief Returns whether what sleeps against this entity goes on sleeping when it leaves its place [PHYSICS].
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isLeavingUnnoticed () const noexcept
			{
				return this->isFlagEnabled(IsLeavingUnnoticed);
			}

			/**
			 * @brief Wakes up a body the physics put to sleep: it takes part in the next step, and what fell asleep with it wakes up there [PHYSICS].
			 * @note LOGIC thread. Nothing happens to one that is awake, but it needs again a moment at rest to fall asleep.
			 */
			void wakeBody () noexcept;

			/**
			 * @brief Pauses physics simulation on this entity [PHYSICS].
			 *
			 * When paused, the entity will not receive automatic forces (gravity, drag).
			 * The simulation automatically resumes when custom forces are applied.
			 *
			 * @param state True to pause simulation, false to resume.
			 *
			 * @note Manual forces (applyForce) automatically resume simulation.
			 * @see isSimulationPaused()
			 */
			void
			pauseSimulation (bool state) noexcept
			{
				this->setFlag(IsSimulationPaused, state);
			}

			/**
			 * @brief Returns whether physics simulation is paused on this entity [PHYSICS].
			 *
			 * @return bool True if simulation is paused (no gravity/drag), false if active.
			 *
			 * @see pauseSimulation()
			 */
			[[nodiscard]]
			bool
			isSimulationPaused () const noexcept
			{
				return this->isFlagEnabled(IsSimulationPaused);
			}

			/**
			 * @brief Returns whether the entity has movement capability [PHYSICS].
			 *
			 * Indicates if this entity type supports physics movement (velocity, forces, etc.).
			 * Node returns true, StaticEntity returns false.
			 *
			 * @return bool True if entity can move (has MovableTrait), false if static.
			 *
			 * @note If true, getMovableTrait() will return a valid pointer.
			 * @see getMovableTrait(), isMoving()
			 */
			[[nodiscard]]
			virtual bool hasMovableAbility () const noexcept = 0;

			/**
			 * @brief Returns the movable trait for physics movement (non-const version) [PHYSICS].
			 *
			 * Provides access to velocity, forces, and other movement properties. Only valid
			 * if hasMovableAbility() returns true.
			 *
			 * @return Physics::MovableTrait * Pointer to movable trait (entity-owned), or nullptr if static.
			 *
			 * @note Caller must not delete this pointer - entity owns it.
			 * @see hasMovableAbility(), isMoving()
			 */
			[[nodiscard]]
			virtual Physics::MovableTrait * getMovableTrait () noexcept = 0;

			/**
			 * @brief Returns the movable trait for physics movement (const version) [PHYSICS].
			 *
			 * @return const Physics::MovableTrait * Pointer to movable trait (entity-owned), or nullptr if static.
			 *
			 * @note Caller must not delete this pointer - entity owns it.
			 * @see hasMovableAbility(), isMoving()
			 */
			[[nodiscard]]
			virtual const Physics::MovableTrait * getMovableTrait () const noexcept = 0;

			/**
			 * @brief Returns whether the entity is currently moving (has non-zero velocity) [PHYSICS].
			 *
			 * Static entities always return false. Nodes with zero velocity return false.
			 *
			 * @return bool True if entity has non-zero velocity, false otherwise.
			 *
			 * @see hasMovableAbility(), getMovableTrait()
			 */
			[[nodiscard]]
			virtual bool isMoving () const noexcept = 0;

			/**
			 * @brief Returns this entity as its exact type (Node, StaticEntity), or nullptr when it is the other.
			 * @note No RTTI: the entity's classUID() is compared. The type must be a final class.
			 * @tparam entity_t A final entity class.
			 * @return entity_t *
			 */
			template< typename entity_t >
			[[nodiscard]]
			entity_t *
			as () noexcept requires (std::is_final_v< entity_t > && std::is_base_of_v< AbstractEntity, entity_t >)
			{
				return this->classUID() == entity_t::getClassUID() ? static_cast< entity_t * >(this) : nullptr;
			}

			/**
			 * @brief Returns this entity as its exact type, or nullptr when it is the other (const version).
			 * @tparam entity_t A final entity class.
			 * @return const entity_t *
			 */
			template< typename entity_t >
			[[nodiscard]]
			const entity_t *
			as () const noexcept requires (std::is_final_v< entity_t > && std::is_base_of_v< AbstractEntity, entity_t >)
			{
				return this->classUID() == entity_t::getClassUID() ? static_cast< const entity_t * >(this) : nullptr;
			}

			/**
			 * @brief Publishes current entity state to a render state slot (triple buffer, see RenderStateSlotCount).
			 *
			 * Called at the end of the logic frame to copy logic state (position, orientation)
			 * to the render-safe buffer. Render thread reads from this buffer without blocking
			 * logic thread.
			 *
			 * @param writeStateIndex The slot to write to (chosen by Scene::publishStateForRendering(), never the one the render thread holds).
			 *
			 * @note This implements the logic → render triple buffer (see RenderStateSlotCount).
			 * @see getWorldCoordinatesStateForRendering()
			 */
			void
			publishStateForRendering (uint32_t writeStateIndex) noexcept
			{
				this->onPublishStateForRendering(writeStateIndex);

				/* What the rendering thread culls this entity on, from the coordinates just published. */
				this->publishRenderExtent(writeStateIndex);

				/* ⚠️ Components publish too. This dispatch is NOT optional: a light emitter rebuilds
				 * its uniform block (light-space matrix included) on the logic thread on every
				 * move(), and without this the render thread read it live while the shadow map was
				 * rasterised from the published state — one tick apart. This method is non-virtual
				 * and the per-class part moved to onPublishStateForRendering() precisely so that no
				 * entity can override it and silently drop the component half again. */
				this->forEachComponent([writeStateIndex] (Component::Abstract & component) {
					component.publishStateForRendering(writeStateIndex);
				});
			}

			/**
			 * @brief Returns what the entity draws: its instances and what the render lists select them on.
			 * @note LOGIC thread, for the scene's draw table (Scenes::DrawTable). Read again from the components when one was added
			 * or removed, or when a setting of an instance changed (RenderableInstance::Abstract::selectionVersion()); the
			 * same object otherwise.
			 * @return const std::shared_ptr< const EntityDrawing > & Never nullptr.
			 */
			[[nodiscard]]
			const std::shared_ptr< const EntityDrawing > & drawing () noexcept;

			/**
			 * @brief Returns whether a setting of an instance changed since drawing() last answered.
			 * @note LOGIC thread.
			 * @return bool
			 */
			[[nodiscard]]
			bool isDrawingOutdated () const noexcept;

			/**
			 * @brief Returns the world coordinates of the entity for rendering (read from stable buffer).
			 *
			 * Called by render thread to retrieve stable position/orientation without blocking
			 * logic thread. Reads from the buffer NOT currently being written to.
			 *
			 * @param readStateIndex The slot the frame latched (Scene::beginRenderFrame()).
			 * @return const Base::Math::CartesianFrame< float > & Reference to stable world coordinates.
			 *
			 * @note This implements the logic → render triple buffer (see RenderStateSlotCount).
			 * @see publishStateForRendering()
			 */
			[[nodiscard]]
			virtual const Base::Math::CartesianFrame< float > & getWorldCoordinatesStateForRendering (uint32_t readStateIndex) const noexcept = 0;

			/**
			 * @brief What a published render extent is made from.
			 */
			enum class RenderExtentKind : uint8_t
			{
				/** @brief The entity drew nothing in that render state (no drawing component then, or a state published
				 * before the entity existed): a frame leaves it before any visibility test. The value of a slot never written. */
				None,
				/** @brief Nothing measurable: the entity is culled on the position of its published coordinates. */
				Point,
				/** @brief The world box of what its components draw (the render bounding box at the published coordinates). */
				RenderBox,
				/** @brief No render box: the world box of its collision model at the published coordinates. */
				CollisionBox
			};

			/**
			 * @brief The world extent an entity publishes for one render state: what the rendering thread culls it on.
			 */
			struct PublishedRenderExtent final
			{
				Base::Math::Space3D::AACuboid< float > box; /**< Invalid when the kind is None or Point. */
				RenderExtentKind kind{RenderExtentKind::None};
			};

			/**
			 * @brief Returns the world extent of the entity for rendering, as published into a render state slot.
			 * @note RENDER thread: the culling of a frame (Scene::populateRenderLists(),
			 * Scene::populateShadowCastingRenderList()) reads THIS, never getWorldRenderBoundingBox(), the collision model
			 * nor the logic coordinates — the logic thread moves the entity and refreshes those while the frame is built.
			 * @param readStateIndex The slot the frame latched (Scene::beginRenderFrame()).
			 * @return const PublishedRenderExtent &
			 */
			[[nodiscard]]
			const PublishedRenderExtent &
			publishedRenderExtent (uint32_t readStateIndex) const noexcept
			{
				return *std::next(m_publishedRenderExtents.cbegin(), static_cast< std::ptrdiff_t >(readStateIndex % m_publishedRenderExtents.size()));
			}

			/**
			 * @brief Returns whether the entity had something to draw in a render state.
			 * @note RENDER thread: what a frame asks before it visits the entity, never isRenderable() — that flag is
			 * rewritten by the logic side each time the components change. The answer is published with the extent and the
			 * coordinates of the same render state, so the three always agree; a state published before the entity drew
			 * anything (or existed) answers false, and its coordinates of that state are not the entity's either.
			 * @param readStateIndex The slot the frame latched (Scene::beginRenderFrame()).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isPublishedRenderable (uint32_t readStateIndex) const noexcept
			{
				return this->publishedRenderExtent(readStateIndex).kind != RenderExtentKind::None;
			}

		protected:

			/**
			 * @brief Returns whether the last published extent came from the collision model.
			 * @note LOGIC thread.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isLastExtentFromCollisionModel () const noexcept
			{
				return m_lastExtentSlot < m_publishedRenderExtents.size() && this->publishedRenderExtent(m_lastExtentSlot).kind == RenderExtentKind::CollisionBox;
			}

			/**
			 * @brief Publishes the entity's own coordinates into a render state slot.
			 * @note The per-class half of publishStateForRendering(), which is non-virtual so the
			 * component dispatch can never be dropped by an override.
			 * @param writeStateIndex The render state-free index to write to.
			 */
			virtual void onPublishStateForRendering (uint32_t writeStateIndex) noexcept = 0;

			/* Friend declarations */
			template< typename component_t >
			friend class ComponentBuilder;

			/**
			 * @brief Flag indices for FlagArrayTrait< 8 >.
			 *
			 * AbstractEntity uses 7 of the 8 available flags. Derived classes can use flags
			 * starting from NextFlag (currently 7).
			 */
			static constexpr auto IsRenderable{0UL};				 ///< Entity has at least one renderable component.
			static constexpr auto IsCollisionDisabled{1UL};		  ///< Collision detection disabled (derived from the mass until IsCollisionAuthored).
			static constexpr auto IsSimulationPaused{2UL};		   ///< Physics simulation paused (no gravity/drag).
			static constexpr auto IsCollisionAuthored{3UL};		  ///< setCollidable() decided the collision state: onComponentsUpdated() no longer derives it.
			static constexpr auto IsCollisionModelWithdrawn{4UL};	///< setCollisionModel(nullptr) removed the model: no body until a model is set again.
			static constexpr auto IsPassedByCharacters{5UL};		 ///< The characters and this entity go through each other.
			static constexpr auto IsLeavingUnnoticed{6UL};		   ///< What sleeps against it goes on sleeping when it leaves its place.
			static constexpr auto NextFlag{7UL};					 ///< First available flag for derived classes (Node, StaticEntity).

			/**
			 * @brief Constructs an abstract entity.
			 *
			 * Protected constructor - only derived classes (Node, StaticEntity) can instantiate.
			 *
			 * @param scene Reference to the scene that owns this entity (stored immutably).
			 * @param entityName Unique name for this entity (moved into NameableTrait).
			 * @param sceneTimepointMS Scene timestamp at creation (stored as birthTime).
			 *
			 * @note Scene reference is immutable and valid for entity's lifetime.
			 */
			AbstractEntity (const Scene & scene, std::string entityName, uint32_t sceneTimepointMS) noexcept
				: NameableTrait{std::move(entityName)},
				m_scene{scene},
				m_birthTime{sceneTimepointMS},
				m_creationNumber{allocateCreationNumber(scene)}
			{

			}

			/**
			 * @brief Draws the next creation number from the scene's counter (defined where Scene is complete).
			 * @param scene A reference to the scene.
			 * @return uint64_t
			 */
			[[nodiscard]]
			static uint64_t allocateCreationNumber (const Scene & scene) noexcept;

			/**
			 * @brief Sets the renderable state flag.
			 *
			 * Called by updateEntityProperties() when components with rendering capability
			 * are detected.
			 *
			 * @param state True if entity has renderable components, false otherwise.
			 *
			 * @note Prefer updateEntityProperties() over manual flag manipulation.
			 */
			void
			setRenderingAbilityState (bool state) noexcept
			{
				this->setFlag(IsRenderable, state);
			}

			/**
			 * @brief Called when the entity is suspended.
			 *
			 * Override in derived classes (Node, StaticEntity) to perform
			 * entity-specific cleanup when the scene is disabled.
			 *
			 * @note Default implementation does nothing.
			 * @see onWakeup()
			 */
			virtual void
			onSuspend () noexcept
			{

			}

			/**
			 * @brief Called when the entity wakes up.
			 *
			 * Override in derived classes (Node, StaticEntity) to perform
			 * entity-specific restoration when the scene is re-enabled.
			 *
			 * @note Default implementation does nothing.
			 * @see onSuspend()
			 */
			virtual void
			onWakeup () noexcept
			{

			}

			/**
			 * @brief Updates components when the entity moves.
			 *
			 * Called by derived classes (Node, StaticEntity) when world coordinates change.
			 * Dispatches move() to all components so they can update world-space data
			 * (lights, sounds, cameras, etc.).
			 *
			 * @param worldCoordinates The new world coordinates (position + orientation).
			 *
			 * @note This is thread-safe (protected by m_componentsMutex).
			 * @note ⚠️ A component MAY move its own entity from processLogics() (Component::CelestialClock
			 * aims its pivot node every cycle). That call arrives UNDER m_componentsMutex, which the
			 * component loop holds: with a plain std::mutex it deadlocked the logic thread — the whole
			 * engine froze on a black frame, console still answering, 2026-09-13. Two layers make it
			 * impossible now: the mutex is RECURSIVE (any same-thread re-entry is legal), and while
			 * the component loop runs the dispatch is DEFERRED — the coordinates are kept and every
			 * component gets its move() at the end of processLogics(), in the same cycle, so the
			 * siblings are never moved in the middle of their own iteration. Same pattern as the
			 * deferred collision-boundaries refresh.
			 */
			void onContainerMove (const Base::Math::CartesianFrame< float > & worldCoordinates) noexcept;

			/**
			 * @brief Opens a component dispatch: until endComponentDispatch(), the list of the components does not change.
			 * @note The components run on the copy this returns, WITHOUT the lock (CP.22: a component may call back its entity,
			 * which takes the lock afresh). Meanwhile the dispatching thread's own link / removal is refused, another
			 * thread waits for the end (awaitComponentDispatch()), and a move or a content refresh is deferred.
			 * @return Base::StaticVector< std::shared_ptr< Component::Abstract >, MaxComponentCount >
			 */
			[[nodiscard]]
			Base::StaticVector< std::shared_ptr< Component::Abstract >, MaxComponentCount > beginComponentDispatch () noexcept;

			/**
			 * @brief Closes a component dispatch, then does what was deferred during it: the removals, the move, the content refresh.
			 * @param removedComponents The components that are over: they are unlinked.
			 * @return bool True when the whole content was refreshed (updateEntityProperties()): the boundaries included.
			 */
			bool endComponentDispatch (const Base::StaticVector< std::shared_ptr< Component::Abstract >, MaxComponentCount > & removedComponents) noexcept;

			/**
			 * @brief Derived class logic update hook.
			 *
			 * Called by processLogics() after component updates. Derived classes implement
			 * their specific logic (physics movement for Node, nothing for StaticEntity).
			 *
			 * @param scene Reference to the parent scene.
			 * @return bool True if entity moved during this logic update, false otherwise.
			 *
			 * @note Node implements physics integration here.
			 * @todo [PHYSICS] Should use dedicated physics update method.
			 */
			virtual bool onProcessLogics (const Scene & scene) noexcept = 0;

			/**
			 * @brief Derived class content modification hook.
			 *
			 * Called by updateEntityProperties() after bounding primitives and physical
			 * properties are recalculated. Derived classes can perform additional updates
			 * (e.g., octree re-insertion).
			 *
			 * @note This is NOT called for every component change, only when properties
			 *	   (bounding shapes, mass, etc.) are recalculated.
			 */
			virtual void onContentModified () noexcept = 0;

			/**
			 * @brief Returns the orientation an animation gives, for the identifiers that SET it.
			 * @param value The value of the animation.
			 * @return std::optional< Base::Math::Quaternion< float > > Unit length. Nothing when the value is not a quaternion, or not a
			 * rotation: the animation is refused.
			 */
			[[nodiscard]]
			static std::optional< Base::Math::Quaternion< float > > animatedOrientation (const Base::Variant & value) noexcept;

			/**
			 * @brief Returns the orientation once turned to the angle an animation gives (Base::Math::withAngleAbout()).
			 * @note Set from the orientation the entity had when the angle began to be animated: its axis does not wander, however long it turns.
			 * What turns the entity meanwhile is followed (Base::Math::HeldAxis). To tell the orientation it has afterwards: angleWasSet().
			 * @param orientation The present orientation.
			 * @param axis The own axis: Base::Math::X, Y or Z.
			 * @param value The value of the animation.
			 * @return std::optional< Base::Math::Quaternion< float > > Nothing when the value is not a finite float: the animation is
			 * refused.
			 */
			[[nodiscard]]
			std::optional< Base::Math::Quaternion< float > > animatedAngle (const Base::Math::Quaternion< float > & orientation, size_t axis, const Base::Variant & value) noexcept;

			/**
			 * @brief Remembers the orientation the entity has once it took the one of animatedAngle().
			 * @param orientation The present orientation, read as it will be at the next cycle.
			 */
			void angleWasSet (const Base::Math::Quaternion< float > & orientation) noexcept;

			/**
			 * @brief Takes the entity out of the collisions while something else carries it: Node::constrain().
			 * @note setCollidable() still decides meanwhile: a sword that must hit is made solid in the hand.
			 */
			void suspendCollision () noexcept;

			/**
			 * @brief Gives the entity back the collisions it had before suspendCollision(), unless it was made solid meanwhile.
			 */
			void resumeCollision () noexcept;

		private:

			/**
			 * @copydoc EmEn::Base::ObserverTrait::onNotification()
			 *
			 * Observes Component::Abstract (ComponentContentModified) and
			 * Physics::BodyPhysicalProperties (PropertiesChanged) to trigger
			 * updateEntityProperties() when components change.
			 *
			 * Delegates unhandled notifications to derived classes via onUnhandledNotification().
			 */
			[[nodiscard]]
			bool onNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept final;

			/**
			 * @brief Recalculates entity properties when components change.
			 *
			 * Aggregates the body's physical properties (mass, drag, inertia) from all components, resolves the
			 * surface's contact (contactProperties()),
			 * updates flags (IsRenderable, IsCollidable, HasBodyPhysicalProperties),
			 * and triggers onContentModified() hook.
			 *
			 * Called automatically when:
			 * - Components are added/removed
			 * - Component properties change (ComponentContentModified notification)
			 * - Physical properties change (PropertiesChanged notification)
			 *
			 * @note This is the central orchestrator for entity state consistency.
			 */
			void updateEntityProperties () noexcept;

			/**
			 * @brief Resolves contactProperties() from the override, the material's contact and the default.
			 */
			void
			resolveContact () noexcept
			{
				m_contactProperties = m_contactOverride.value_or(m_materialContact.value_or(Physics::DefaultBodyContact));
			}

			/**
			 * @brief Refreshes ONLY the collision model shape from the component bounding
			 * volumes — the cheap subset of updateEntityProperties() for per-tick callers.
			 *
			 * Fired by the ComponentBoundariesModified notification, with refreshRenderBoundaries(): an animated
			 * skinned Visual publishes a new bounding box at every pose update, and the collision model is the extent
			 * a frame culls on when the entity has no render box (publishRenderExtent()).
			 *
			 * @note Overridden shape parameters are respected (no-op), like everywhere else.
			 * @note [THREAD-SAFETY] LOGIC thread. The rendering thread does not read the collision model: its culling
			 * reads the extent published per render state (publishedRenderExtent()), so the new shape reaches a frame
			 * with the state that carries it.
			 */
			void refreshCollisionBoundaries () noexcept;

			/**
			 * @brief Rebuilds ONLY the render box — the union of what the components draw, the extent a frame culls the
			 * entity on — from the components' render boxes: the cheap subset of updateEntityProperties().
			 *
			 * Fired by the ComponentBoundariesModified notification, with refreshCollisionBoundaries(): a component
			 * whose drawn shape changes without its content changing — a Beam or a Path whose points move, a skinned
			 * Visual at every pose — must be culled on its NEW box. Until 2026-11-22 the notification refreshed the
			 * collision shape alone: the render box stayed the one of the last updateEntityProperties(), and a beam
			 * moved out of it vanished whenever that first box left the view.
			 *
			 * @note A box that did not change is left as it is: nothing is published again.
			 * @note The rendering ability is not derived again (a component that starts or stops drawing notifies
			 * ComponentContentModified).
			 * @note [THREAD-SAFETY] LOGIC thread, outside the component dispatch (it takes m_componentsMutex). The
			 * rendering thread reads the extent published from the box (publishRenderExtent()), never the box.
			 */
			void refreshRenderBoundaries () noexcept;

			/**
			 * @brief Returns the box of a component with a least thickness of LeastWorldThickness on every axis: a flat mesh is
			 * drawn wherever it stands, and is solid when its entity is.
			 *
			 * A flat box has no volume, AACuboid::isValid() refuses it and merge() skips it: until 2026-12-27 an entity made of
			 * flat meshes alone had no render box, was culled on the origin of the world, and its default collider had no shape
			 * (owner's decision, 2026-12-27: the same thickness for the drawing and the collisions).
			 *
			 * @note Never more than LeastThicknessRatio of the largest side: below 20 cm the thickness follows the size.
			 * @note The thickness is in metres of the WORLD, whatever the scaling of the entity when its boxes are gathered. A
			 * scaling changed later scales the thickness with the rest, until a component changes.
			 * @param box The box of a component, in the local space of the entity.
			 * @return Base::Math::Space3D::AACuboid< float > The same box when no axis is thinner, or when it bounds nothing.
			 */
			[[nodiscard]]
			Base::Math::Space3D::AACuboid< float > withWorldThickness (const Base::Math::Space3D::AACuboid< float > & box) const noexcept;

			/**
			 * @brief Publishes the world extent the rendering thread culls this entity on, into a render state slot.
			 * @note LOGIC thread, from publishStateForRendering(), AFTER the coordinates of the slot: the box of what
			 * the components draw at those coordinates, else the collision model's, else nothing (the position decides).
			 * @note An entity that neither moved nor rebuilt its render box since its last publication copies the extent
			 * of that publication instead of computing it again: a terrain holds thousands of static entities, and the
			 * computation costs about 100 ns each (measured, 2026-11-16).
			 * @param writeStateIndex The render state slot to write.
			 */
			void publishRenderExtent (uint32_t writeStateIndex) noexcept;

			/**
			 * @brief Defers a content refresh (ComponentContentModified) asked while the component dispatch of
			 * processLogics() runs: processLogics() derives the properties once, right after the components.
			 * @note Any thread. During the dispatch the asker is a component consuming the end of its resource's load
			 * (the logic thread), or a setter called by another thread meanwhile; outside a dispatch nothing is deferred
			 * and the caller derives the properties itself, as it always did.
			 * @return bool True when the refresh was deferred.
			 */
			[[nodiscard]]
			bool deferContentRefreshDuringDispatch () noexcept;

			/**
			 * @brief Links a component to the entity (internal).
			 *
			 * Called by ComponentBuilder::build(). Adds component to m_components, registers
			 * observers, updates properties, and triggers notification codes.
			 *
			 * @param component Shared pointer to the component to link.
			 * @param isPrimaryDevice True if this is a primary Camera/Microphone (triggers PrimaryCameraCreated/PrimaryMicrophoneCreated).
			 * @return bool True if component was linked successfully, false if m_components is full (MaxComponentCount reached),
			 * the component was already linked, or the entity ran out of link ordinals (2^32 - 1 links).
			 * @post On success, the component holds its link ordinal (Component::Abstract::linkOrdinal()) BEFORE any notification.
			 *
			 * @note This method must be in .cpp to ensure a single notification site (it was a requirement of std::any's typeinfo identity across the shared library; Base::Any compares a type-name hash, which does not need it).
			 */
			bool linkComponent (const std::shared_ptr< Component::Abstract > & component, bool isPrimaryDevice = false) noexcept;

			/**
			 * @brief Unlinks a component from the entity (internal).
			 *
			 * Detaches observers, triggers destruction notifications (component-specific codes
			 * like CameraDestroyed, VisualComponentDestroyed, etc.).
			 *
			 * @param component Shared pointer to the component to unlink.
			 *
			 * @note Does NOT remove from m_components vector - caller must erase separately.
			 * @note Does NOT call updateEntityProperties() - caller must do this.
			 */
			void unlinkComponent (const std::shared_ptr< Component::Abstract > & component) noexcept;

			/**
			 * @brief Waits while ANOTHER thread dispatches the component logics; reports whether THIS thread does.
			 * @note The dispatch runs the components WITHOUT the lock (they may call back their entity): the list must not
			 * change meanwhile. Another thread waits for its end (as it did on the lock before 2026-10-17); the
			 * dispatching thread itself — a component adding or removing a sibling from its processLogics() — is told so,
			 * and the caller refuses.
			 * @param lock A reference to the guard holding m_componentsMutex.
			 * @return bool True when the calling thread is the one dispatching.
			 */
			[[nodiscard]]
			bool awaitComponentDispatch (Base::MutexLock & lock) noexcept EMEN_REQUIRES(m_componentsMutex);

			/**
			 * @brief Updates enabled visual debug overlays when entity properties change.
			 *
			 * Called by updateEntityProperties() to refresh debug visuals (bounding box,
			 * sphere, velocity arrow) when bounding primitives or physical properties change.
			 *
			 * @note Only updates already-enabled debug visuals, does not create new ones.
			 */
			void updateVisualDebug () noexcept;

			/**
			 * @brief Returns or creates opaque material for debug visuals (axes, velocity).
			 *
			 * @param resources Reference to resource manager (used for material creation).
			 * @return std::shared_ptr< Graphics::Material::StandardResource > Shared pointer to plain debug material.
			 *
			 * @note Cached after first creation - subsequent calls return same material.
			 * @todo This should be moved to a centralized debug utilities class.
			 */
			[[nodiscard]]
			static std::shared_ptr< Graphics::Material::StandardResource > getPlainVisualDebugMaterial (Resources::Manager & resources) noexcept;

			/**
			 * @brief Returns or creates translucent material for debug visuals (bounding shapes).
			 *
			 * @param resources Reference to resource manager (used for material creation).
			 * @return std::shared_ptr< Graphics::Material::StandardResource > Shared pointer to translucent debug material.
			 *
			 * @note Cached after first creation - subsequent calls return same material.
			 * @todo This should be moved to a centralized debug utilities class.
			 */
			[[nodiscard]]
			static std::shared_ptr< Graphics::Material::StandardResource > getTranslucentVisualDebugMaterial (Resources::Manager & resources) noexcept;

			/**
			 * @brief Returns or creates the axis debug mesh (RGB arrows for XYZ).
			 *
			 * @param resources Reference to resource manager (used for mesh creation).
			 * @return std::shared_ptr< Graphics::Renderable::SimpleMeshResource > Shared pointer to axis debug mesh.
			 *
			 * @note Cached after first creation - subsequent calls return same mesh.
			 */
			[[nodiscard]]
			static std::shared_ptr< Graphics::Renderable::MeshResource > getAxisVisualDebug (Resources::Manager & resources) noexcept;

			/**
			 * @brief Returns or creates the velocity debug mesh (directional arrow).
			 *
			 * @param resources Reference to resource manager (used for mesh creation).
			 * @return std::shared_ptr< Graphics::Renderable::SimpleMeshResource > Shared pointer to velocity debug mesh.
			 *
			 * @note Cached after first creation - subsequent calls return same mesh.
			 */
			[[nodiscard]]
			static std::shared_ptr< Graphics::Renderable::MeshResource > getVelocityVisualDebug (Resources::Manager & resources) noexcept;

			/**
			 * @brief Returns or creates the bounding sphere debug mesh (geodesic sphere wireframe).
			 *
			 * @param resources Reference to resource manager (used for mesh creation).
			 * @return std::shared_ptr< Graphics::Renderable::SimpleMeshResource > Shared pointer to bounding sphere debug mesh.
			 *
			 * @note Cached after first creation - subsequent calls return same mesh.
			 */
			[[nodiscard]]
			static std::shared_ptr< Graphics::Renderable::MeshResource > getBoundingSphereVisualDebug (Resources::Manager & resources) noexcept;

			/**
			 * @brief Returns or creates the bounding box debug mesh (cube wireframe).
			 *
			 * @param resources Reference to resource manager (used for mesh creation).
			 * @return std::shared_ptr< Graphics::Renderable::SimpleMeshResource > Shared pointer to bounding box debug mesh.
			 *
			 * @note Cached after first creation - subsequent calls return same mesh.
			 */
			[[nodiscard]]
			static std::shared_ptr< Graphics::Renderable::MeshResource > getBoundingBoxVisualDebug (Resources::Manager & resources) noexcept;

			/**
			 * @brief Returns or creates the RENDER bounding box debug mesh (cube wireframe, solid cyan).
			 *
			 * @note Deliberately a DIFFERENT mesh resource from getBoundingBoxVisualDebug(): both
			 * helpers are usually enabled together to compare the two extents, so they must be
			 * distinguishable at a glance. This one is uniformly cyan, the collision one is
			 * vertex-coloured.
			 *
			 * @param resources Reference to resource manager (used for mesh creation).
			 * @return std::shared_ptr< Graphics::Renderable::MeshResource >
			 *
			 * @note Cached after first creation - subsequent calls return same mesh.
			 */
			[[nodiscard]]
			static std::shared_ptr< Graphics::Renderable::MeshResource > getRenderBoundingBoxVisualDebug (Resources::Manager & resources) noexcept;

			/**
			 * @brief Applies the RENDER bounding box helper transform to a renderable instance.
			 *
			 * @note ⚠️ The render extent is stored in the entity's LOCAL space, unlike the collision
			 * model which answers in WORLD space. No inverse entity matrix here — adding one would
			 * apply the entity transform twice.
			 *
			 * @param renderableInstance A reference to the helper's renderable instance.
			 * @param renderBoundingBox A reference to the entity's local render bounding box.
			 */
			static void applyRenderBoundingBoxTransform (Graphics::RenderableInstance::Abstract & renderableInstance, const Base::Math::Space3D::AACuboid< float > & renderBoundingBox) noexcept;

			/**
			 * @brief Returns or creates the camera debug mesh (frustum wireframe).
			 *
			 * @param resources Reference to resource manager (used for mesh creation).
			 * @return std::shared_ptr< Graphics::Renderable::SimpleMeshResource > Shared pointer to camera debug mesh.
			 *
			 * @note Cached after first creation - subsequent calls return same mesh.
			 */
			[[nodiscard]]
			static std::shared_ptr< Graphics::Renderable::MeshResource > getCameraVisualDebug (Resources::Manager & resources) noexcept;

			/**
			 * @brief Derived class notification fallback hook.
			 *
			 * Called by onNotification() for notifications not handled at AbstractEntity level.
			 * Derived classes (Node, StaticEntity) can handle additional observables here.
			 *
			 * @param observable Pointer to the observable that sent the notification.
			 * @param notificationCode The notification code sent.
			 * @param data Additional data passed with the notification (a Base::Any).
			 * @return bool True if notification was handled, false to auto-detach observer.
			 *
			 * @note If returns false, the observer relationship is automatically broken.
			 * @todo [GENERAL] Should use dedicated method. Rethink the purpose.
			 */
			virtual bool onUnhandledNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept = 0;

			/**
			 * @brief Derived class location update hook.
			 *
			 * Called when entity's world coordinates change. Derived classes can perform
			 * updates (e.g., Node updates octree insertion, StaticEntity may do nothing).
			 *
			 * @note Called by derived classes, not by AbstractEntity directly.
			 * @todo [PHYSICS] Should use dedicated physics method.
			 */
			virtual void onLocationDataUpdate () noexcept = 0;

			const Scene & m_scene;						  ///< Reference to parent scene (immutable, valid for lifetime).
			Base::StaticVector< std::shared_ptr< Component::Abstract >, MaxComponentCount > m_components EMEN_GUARDED_BY(m_componentsMutex); ///< Fixed-size component storage.
			/* NOTE: No longer recursive (Ave Robustus II P-W, owner decision 2026-10-16): the components run on a copy of the
			 * list, WITHOUT this lock, so a component calling back its entity takes it afresh (CP.22). */
			mutable Base::Mutex m_componentsMutex; ///< Protects m_components and the dispatch state.
			Physics::BodyPhysicalProperties m_bodyPhysicalProperties;  ///< Aggregated physical properties (mass, drag, etc.).
			std::optional< Physics::ContactProperties > m_contactOverride; ///< The author's contact (setContactProperties()), if any (LOGIC thread).
			std::optional< Physics::ContactProperties > m_materialContact; ///< The contact the surface material declares, if any (updateEntityProperties(), LOGIC thread).
			Physics::ContactProperties m_contactProperties{Physics::DefaultBodyContact}; ///< The resolved contact (resolveContact(), LOGIC thread).
			std::unique_ptr< Physics::CollisionModelInterface > m_collisionModel; ///< Collision model for narrow-phase detection.
			std::shared_ptr< Component::CharacterController > m_characterController EMEN_GUARDED_BY(m_componentsMutex); ///< The kinematic character controller component, if any (under m_componentsMutex).
			std::shared_ptr< Component::Vehicle > m_vehicle EMEN_GUARDED_BY(m_componentsMutex); ///< The vehicle component, if any (under m_componentsMutex).
			std::atomic_bool m_hasCharacterController{false}; ///< Whether m_characterController is set, readable without the mutex.
			std::atomic_bool m_hasVehicle{false}; ///< Whether m_vehicle is set, readable without the mutex.
			Base::Math::Space3D::AACuboid< float > m_renderBoundingBox; ///< Local VISUAL extent, merged from renderable components. Drives the culling, never collision.
			std::array< PublishedRenderExtent, RenderStateSlotCount > m_publishedRenderExtents{}; ///< The world extent published per render state slot (publishRenderExtent()): what a frame culls the entity on.
			std::shared_ptr< const EntityDrawing > m_drawing; ///< What drawing() last answered (LOGIC thread).
			std::atomic< bool > m_componentsDrawingChanged{true}; ///< A component came, went or changed its content: raised AFTER the change (any thread), lowered by drawing() BEFORE it reads them.
			uint32_t m_renderBoxGeneration{0}; ///< Incremented each time m_renderBoundingBox is rebuilt (LOGIC thread).
			uint32_t m_extentRenderBoxGeneration{0}; ///< m_renderBoxGeneration when the last published extent was computed (LOGIC thread).
			uint32_t m_lastExtentSlot{RenderStateSlotCount}; ///< The slot of the last published extent, RenderStateSlotCount before the first one (LOGIC thread).
			const uint32_t m_birthTime{0};				  ///< Scene timestamp at creation (milliseconds).
			const uint64_t m_creationNumber{0};			 ///< Creation order in the scene (creationNumber()).
			size_t m_lastUpdatedMoveCycle{0};			   ///< Last engine cycle when entity moved (for hasMoved()).
			Base::Math::CartesianFrame< float > m_deferredMoveCoordinates EMEN_GUARDED_BY(m_componentsMutex); ///< World coordinates of a move requested from a component's processLogics(), dispatched after the component loop.
			Base::Math::Vector< 3, float > m_filedPosition; ///< World position at the last logic-thread filing (recordFiledFrame()).
			Base::Math::Vector< 3, float > m_filedUpward; ///< World upward at the last logic-thread filing.
			Base::Math::Vector< 3, float > m_filedBackward; ///< World backward at the last logic-thread filing.
			Base::Math::Vector< 3, float > m_filedScale; ///< Its scale at the last logic-thread filing.
			std::unique_ptr< Base::Math::HeldAxis< float > > m_heldAxis;	///< The axis it turns about, once an animation sets its angle (logic thread only).
			bool m_boundariesDirty{false};		 ///< Deferred request to refresh the collision shape and the render box (ComponentBoundariesModified: set under m_componentsMutex, consumed after it).
			/** @brief Signalled when a component dispatch ends (awaitComponentDispatch()). */
			Base::ConditionVariable m_componentDispatchEnded;
			/** @brief The thread running the component dispatch, while m_dispatchingComponentLogics is set. */
			std::thread::id m_componentDispatchThread EMEN_GUARDED_BY(m_componentsMutex);
			/** @brief The threads waiting in awaitComponentDispatch(): the dispatch end notifies only when there is one. */
			uint32_t m_componentDispatchWaiters EMEN_GUARDED_BY(m_componentsMutex){0};
			uint32_t m_nextLinkOrdinal EMEN_GUARDED_BY(m_componentsMutex){1}; ///< The next Component::Abstract::linkOrdinal() linkComponent() hands out: never reused.
			bool m_dispatchingComponentLogics EMEN_GUARDED_BY(m_componentsMutex){false};	   ///< True while processLogics() or evaluatePoses() runs the components (on a copy of the list, without the lock).
			bool m_containerMoveDeferred EMEN_GUARDED_BY(m_componentsMutex){false};			///< A move arrived during the component loop: dispatch m_deferredMoveCoordinates after it.
			bool m_contentRefreshDeferred EMEN_GUARDED_BY(m_componentsMutex){false};		   ///< A content refresh was asked during the component loop: updateEntityProperties() runs after it (deferContentRefreshDuringDispatch()).
			bool m_filedFrameRecorded{false};				///< recordFiledFrame() ran (logic thread only).
			std::atomic_bool m_isRemovedFromScene{false};	///< declareRemovedFromScene(). Nothing else is published by it.
			bool m_needsPoseEvaluation{false};				///< A component had a pose to evaluate at the last processLogics() (logic thread only).
			bool m_wasCollidable{false};					///< isCollidable() before suspendCollision() (logic thread only).
			bool m_wasCollisionAuthored{false};				///< IsCollisionAuthored before suspendCollision() (logic thread only).
	};

	template< typename component_t >
	template< typename... ctor_args >
	std::shared_ptr< component_t >
	ComponentBuilder< component_t >::build (ctor_args &&... args) noexcept requires (std::is_base_of_v< Component::Abstract, component_t >)
	{
		/* Create the component. */
		auto component = std::make_shared< component_t >(m_componentName, m_entity, std::forward< ctor_args >(args)...);

		/* Execute setup function if provided. */
		if ( m_setupFunction )
		{
			m_setupFunction(*component);
		}

		/* Link component to entity. The linkComponent() method handles all notifications
		 * in the .cpp file to ensure a single notification site (it was a requirement of std::any's typeinfo identity across the shared library; Base::Any compares a type-name hash, which does not need it). */
		if ( !m_entity.linkComponent(component, m_isPrimaryDevice) )
		{
			return nullptr;
		}

		return component;
	}
}
