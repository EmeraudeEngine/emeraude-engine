/*
 * src/Scenes/Component/Abstract.hpp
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
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <type_traits>

/* Local inclusions for inheritances. */
#include "NameableTrait.hpp"
#include "FlagArrayTrait.hpp"
#include "ObservableTrait.hpp"
#include "Animations/AnimatableInterface.hpp"

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"
#include "json/json.h"
#include "Math/CartesianFrame.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "Math/Vector.hpp"
#include "Physics/BodyPhysicalProperties.hpp"
#include "PixelFactory/Color.hpp"

/* Forward declarations. */
namespace EmEn
{
	struct EngineContext;

	namespace Graphics
	{
		namespace Renderable
		{
			class Abstract;
		}

		namespace RenderableInstance
		{
			class Abstract;
		}
	}

	namespace Scenes
	{
		class Scene;
		class AbstractEntity;
	}
}

namespace EmEn::Scenes::Component
{
	/**
	 * @brief Class that hold the base of every component that can be attached to an entity.
	 * @note [OBS][SHARED-OBSERVABLE]
	 * @extends EmEn::Base::NameableTrait Each component is named.
	 * @extends EmEn::Base::FlagArrayTrait Each component has 16 flags, ALL free for the derived
	 * classes (this base uses none; `UnusedFlag` = 0 is the first index). ⚠️ The trait silently
	 * no-ops out-of-bound indices, so a derived class exceeding the capacity gets a flag that
	 * compiles and never works — Camera already uses 8 of the 16.
	 * @extends EmEn::Base::ObservableTrait To transfer physical properties changes. FIXME: Observable is kept for future features.
	 * @extends Animations::AnimatableInterface Component are animatable.
	 */
	class EMEN_LEAN_API Abstract : public Base::NameableTrait, public Base::FlagArrayTrait< 16 >, public Base::ObservableTrait, public Animations::AnimatableInterface
	{
		public:

			/** @brief Observable notification codes. */
			enum NotificationCode : std::uint8_t
			{
				ComponentContentModified,
				/** @brief Only the component's bounding volume changed (a skeletal animation pose
				 * update, a beam or a path whose points moved). The entity refreshes its collision
				 * model SHAPE and its RENDER BOX — what a frame culls it on — without paying the
				 * full physical properties re-derivation: this fires every logic tick on animated
				 * skinned meshes. */
				ComponentBoundariesModified,
				MaxEnum
			};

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
			 * @brief Destructs the abstract entity component.
			 */
			~Abstract () override = default;

			/**
			 * @brief Returns the unique identifier for this class [Thread-safe].
			 * @return size_t
			 */
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a("Component");
			}

			/**
			 * @brief Returns the unique identifier of the component's own class: FNV1a(ClassId) of the leaf.
			 * @note getClassUID() above is the id of the FAMILY (every component answers is() to it); this one names
			 * the exact class, the type witness of isComponent() and as() (the cascade builds without RTTI).
			 * @return size_t
			 */
			[[nodiscard]]
			size_t classUID () const noexcept override = 0;

			/**
			 * @brief Returns whether the component is of the family (getClassUID()) or of the exact class (classUID()).
			 * @param uid A number to identify a kind of class.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			is (size_t uid) const noexcept final
			{
				return uid == getClassUID() || uid == this->classUID();
			}

			/**
			 * @brief Returns the entity where this entity is attached.
			 * @return const AbstractEntity &
			 */
			[[nodiscard]]
			const AbstractEntity &
			parentEntity () const noexcept
			{
				return m_parentEntity;
			}

			/**
			 * @brief Returns the component's link ordinal in its entity: 1 for the first component the entity linked,
			 * then 2, 3, … in link order.
			 * @note Set ONCE by AbstractEntity::linkComponent() under the entity's component lock, before the component is
			 * published (ComponentCreated and the typed notifications); never reused, never renumbered: unlinking an
			 * earlier component leaves it as it is. 0 before the link (a ComponentBuilder setup function runs before it).
			 * Immutable once published: read without a lock from any thread that received the component.
			 * @note With the parent's AbstractEntity::creationNumber(), it names a component in its scene the same way on
			 * every run and OS, where an address does not: LinkOrder.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			linkOrdinal () const noexcept
			{
				return m_linkOrdinal;
			}

			/**
			 * @brief Whether a component comes before another in the stable component order: the parent entity's
			 * creation number (AbstractEntity::creationNumber()), then the link ordinal (linkOrdinal()).
			 * @pre Both components are linked to entities of the same scene (creation numbers are per scene).
			 * @param left A reference to a component.
			 * @param right A reference to a component.
			 * @return bool
			 */
			[[nodiscard]]
			static bool isOrderedBefore (const Abstract & left, const Abstract & right) noexcept;

			/**
			 * @brief Returns the engine context from the parent entity's scene.
			 * @return const EngineContext &
			 */
			[[nodiscard]]
			const EngineContext & engineContext () const noexcept;

			/**
			 * @brief Returns whether the parent entity has the movable trait.
			 * @return bool
			 */
			[[nodiscard]]
			bool isParentEntityMovable () const noexcept;

			/**
			 * @brief Returns true if the component is renderable.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isRenderable () const noexcept
			{
				return this->getRenderableInstance() != nullptr;
			}

			/**
			 * @brief Returns the renderable if the component is visual.
			 * @warning Can be a null pointer!
			 * @return const Graphics::Renderable::Interface *
			 */
			[[nodiscard]]
			const Graphics::Renderable::Abstract * getRenderable () const noexcept;

			/**
			 * @brief Returns physical properties of the component.
			 * @return const Physics::PhysicalObjectProperties &
			 */
			[[nodiscard]]
			const Physics::BodyPhysicalProperties &
			bodyPhysicalProperties () const noexcept
			{
				return m_bodyPhysicalProperties;
			}

			/**
			 * @brief Returns physical properties of the component.
			 * @return Physics::PhysicalObjectProperties &
			 */
			[[nodiscard]]
			Physics::BodyPhysicalProperties &
			bodyPhysicalProperties () noexcept
			{
				return m_bodyPhysicalProperties;
			}

			/**
			 * @brief Returns the absolute coordinates of this component using the parent node.
			 * @return Base::Math::Coordinates< float >
			 */
			[[nodiscard]]
			Base::Math::CartesianFrame< float > getWorldCoordinates () const noexcept;

			/**
			 * @brief Returns the absolute velocity of this component using the parent node.
			 * @return Base::Math::Vector< 3, float >
			 */
			[[nodiscard]]
			Base::Math::Vector< 3, float > getWorldVelocity () const noexcept;

			/**
			 * @brief Initializes that entity from JSON rules.
			 * @param jsonData A native json value from project JsonCpp.
			 * @return bool
			 */
			virtual bool initialize (const Json::Value & jsonData) noexcept;

			/**
			 * @brief Returns the renderable if the component is visual.
			 * @warning Can be a null pointer!
			 * @return std::shared_ptr< Graphics::RenderableInstance::Abstract >
			 */
			[[nodiscard]]
			virtual
			std::shared_ptr< Graphics::RenderableInstance::Abstract >
			getRenderableInstance () const noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns the local COLLISION bounding box of this component.
			 * @note Can be invalid. On a non-overridden method, this will return a null bounding box.
			 * @note ⚠️ This is the PHYSICAL extent, and it is what the collision model is built
			 * from. By DEFAULT it follows the render extent — the natural datum is what the
			 * component looks like, and collision inherits it unless stated otherwise. A
			 * component whose physical shape differs from its silhouette overrides this: an
			 * instanced component covering a whole forest cell must not become one solid
			 * collider, so it reports a SINGLE instance here while its render extent is the union.
			 * @return const Base::Math::Space3D::AACuboid< float > &
			 */
			[[nodiscard]]
			virtual
			const Base::Math::Space3D::AACuboid< float > &
			localBoundingBox () const noexcept
			{
				return this->renderBoundingBox();
			}

			/**
			 * @brief Declares whether this component contributes to its entity's extents.
			 *
			 * @details Clear it on anything that DRAWS without being part of the object: every
			 * visual debug helper. Such an overlay is DEBUG LOGIC — it must never move an
			 * engine-level measurement of the content it only describes. It gates BOTH extents:
			 * the RENDER one (culling) and the PHYSICS one (collision model).
			 *
			 * @note ⚠️ A cleared component can therefore be culled slightly before its entity's
			 * content would be. That is deliberate and harmless: an overlay is co-located with the
			 * entity it annotates, and being exact about a debug gizmo is not worth falsifying the
			 * extent of the content.
			 *
			 * @note ⚠️⚠️ Set it from the builder's setup() callback, never after build(): build()
			 * links the component, and linking runs updateEntityProperties() immediately. Setting it
			 * afterwards leaves the entity carrying an extent it should never have had until the
			 * next component add or remove recomputes it.
			 *
			 * @param state The state.
			 * @see contributesToEntityExtents()
			 */
			void
			setContributesToEntityExtents (bool state) noexcept
			{
				m_contributesToEntityExtents = state;
			}

			/**
			 * @brief Returns whether this component contributes to its entity's PHYSICAL extent.
			 * @return bool
			 * @see setContributesToEntityExtents()
			 */
			[[nodiscard]]
			bool
			contributesToEntityExtents () const noexcept
			{
				return m_contributesToEntityExtents;
			}

			/**
			 * @brief Returns the local COLLISION bounding sphere of this component.
			 * @note Can be invalid. On non-overridden method, this will return a null bounding sphere.
			 * @return const Base::Math::Space3D::Sphere< float > &
			 */
			[[nodiscard]]
			virtual
			const Base::Math::Space3D::Sphere< float > &
			localBoundingSphere () const noexcept
			{
				return this->renderBoundingSphere();
			}

			/**
			 * @brief Returns the local RENDER bounding box of this component.
			 *
			 * @note This is the VISUAL extent — everything this component actually draws — and it
			 * is what frustum culling must use. It is the PRIMARY of the
			 * two: the collision extent follows it by default, not the other way round. A
			 * component that draws nothing leaves it null and overrides the collision side only.
			 *
			 * @note ⚠️ Rendering used to be placed by the COLLISION model, which meant a renderable
			 * with no collider was a POINT, and was culled as such. Any component
			 * that draws must answer this honestly, or it will disappear from the screen while
			 * being perfectly inside the frustum.
			 *
			 * @return const Base::Math::Space3D::AACuboid< float > &
			 */
			[[nodiscard]]
			virtual
			const Base::Math::Space3D::AACuboid< float > &
			renderBoundingBox () const noexcept
			{
				return NullBoundingBox;
			}

			/**
			 * @brief Returns the local RENDER bounding sphere of this component.
			 * @note See renderBoundingBox() — same contract, spherical.
			 * @return const Base::Math::Space3D::Sphere< float > &
			 */
			[[nodiscard]]
			virtual
			const Base::Math::Space3D::Sphere< float > &
			renderBoundingSphere () const noexcept
			{
				return NullBoundingSphere;
			}

			/**
			 * @brief Returns the type of component.
			 * @return const char *
			 */
			[[nodiscard]]
			virtual const char * getComponentType () const noexcept = 0;

			/**
			 * @brief Checks the exact type of the component.
			 * @note No RTTI: the per-leaf classUID() is compared. The type must be a final class (owner decision
			 * 2026-12-15): asking for an abstract class does not compile, it never silently changes meaning.
			 * @tparam component_t A final component class.
			 * @return bool
			 */
			template< typename component_t >
			[[nodiscard]]
			bool
			isComponent () const noexcept requires (std::is_final_v< component_t > && std::is_base_of_v< Abstract, component_t >)
			{
				return this->classUID() == component_t::getClassUID();
			}

			/**
			 * @brief Returns this component as its exact type, or nullptr when it is another.
			 * @copydetails isComponent()
			 * @tparam component_t A final component class.
			 * @return component_t *
			 */
			template< typename component_t >
			[[nodiscard]]
			component_t *
			as () noexcept requires (std::is_final_v< component_t > && std::is_base_of_v< Abstract, component_t >)
			{
				return this->isComponent< component_t >() ? static_cast< component_t * >(this) : nullptr;
			}

			/**
			 * @brief Returns this component as its exact type, or nullptr when it is another (const version).
			 * @tparam component_t A final component class.
			 * @return const component_t *
			 */
			template< typename component_t >
			[[nodiscard]]
			const component_t *
			as () const noexcept requires (std::is_final_v< component_t > && std::is_base_of_v< Abstract, component_t >)
			{
				return this->isComponent< component_t >() ? static_cast< const component_t * >(this) : nullptr;
			}

			/**
			 * @brief This method is called when the entity is updated by the core logic every cycle.
			 * @param scene A reference to the scene.
			 */
			virtual void processLogics (const Scene & scene) noexcept = 0;

			/**
			 * @brief Returns whether the component has a pose to evaluate at the end of the logic cycle: evaluatePose().
			 * @note LOGIC thread, asked right after processLogics().
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			needsPoseEvaluation () const noexcept
			{
				return false;
			}

			/**
			 * @brief Evaluates the pose of the component (a skinned character), AFTER the physics step and the application's own
			 * logic of the cycle, before the publication: a clip the application starts is drawn in the same cycle.
			 * @note LOGIC thread, from Scene::evaluatePoses(). Called only when needsPoseEvaluation() answered true.
			 */
			virtual
			void
			evaluatePose () noexcept
			{

			}

			/**
			 * @brief Returns whether the component has something to do, or to publish, at EVERY logic cycle.
			 * @details A static entity none of whose components needs it is left out of the logic cycle and of the
			 * publication until something changes (StaticEntity::requestLogics()).
			 * @note ⚠️ True by default, the safe answer: the component is visited at every cycle. A class answers false only
			 * when each change of its state, outside of processLogics(), reaches its entity: a notification
			 * (ComponentContentModified, ComponentBoundariesModified), an animation added, or requestLogics() itself.
			 * @note LOGIC thread, under the entity's component lock: never call the entity's component API here.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			needsLogics () const noexcept
			{
				return true;
			}

			/**
			 * @brief Acts, once, on the end of a load recorded by recordResourceLoaded(): onResourceLoaded().
			 * @note The thread that OWNS the component: the logic thread for a running scene (every component calls it
			 * from its processLogics()), the thread that builds the scene while it is not enabled yet
			 * (Scene::settleLoadedContent()). Never a loading thread.
			 * @return bool True when a load was recorded and acted on.
			 */
			bool
			settleLoadedResource () noexcept
			{
				if ( !this->consumeResourceLoaded() )
				{
					return false;
				}

				this->onResourceLoaded();

				return true;
			}

			/**
			 * @brief This method is called from the entity holding this component.
			 * @note This can be called by the Abstract::processLogics() method.
			 * @param worldCoordinates A reference to the world coordinates.
			 */
			virtual void move (const Base::Math::CartesianFrame< float > & worldCoordinates) noexcept = 0;

			/**
			 * @brief Tells the entity to remove this component.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool shouldBeRemoved () const noexcept = 0;

			/**
			 * @brief Publishes the component's logic state into a render state slot (triple buffer, see RenderStateSlotCount).
			 * @note ⚠️ A COMPONENT CAN CARRY RENDER STATE. This hook exists because light emitters
			 * did — their light-space matrix and their whole uniform block are rebuilt on the logic
			 * thread on every move() — and nothing was publishing it: the two-state contract covered
			 * entities and render targets only, so the render thread read a light's matrix live while
			 * the shadow map it addresses had been rasterised from the PUBLISHED state. One tick
			 * apart, and a moving light's shadow lands beside its caster.
			 * Dispatched by AbstractEntity::publishStateForRendering(), on the logic thread, inside
			 * Scene::publishStateForRendering(). The default does nothing.
			 * @param writeStateIndex The render state-free index to write to.
			 */
			virtual
			void
			publishStateForRendering ([[maybe_unused]] uint32_t writeStateIndex) noexcept
			{

			}

		protected:

			/**
			 * @brief Called when the scene is suspended (disabled).
			 *
			 * Components that manage pooled resources (audio sources, etc.)
			 * should release them here and remember their state for onWakeup().
			 *
			 * @note Called by AbstractEntity::suspend().
			 * @see onWakeup() To restore activity.
			 * @version 0.8.35
			 */
			virtual void onSuspend () noexcept = 0;

			/**
			 * @brief Called when the scene wakes up (re-enabled).
			 *
			 * Components should reacquire pooled resources and restore
			 * their state from before onSuspend().
			 *
			 * @note Called by AbstractEntity::wakeup().
			 * @see onSuspend() To release resources.
			 * @version 0.8.35
			 */
			virtual void onWakeup () noexcept = 0;

			/* Flag names */
			static constexpr auto UnusedFlag{0UL};

			/**
			 * @brief Constructs an abstract entity component.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 */
			Abstract (const std::string & componentName, const AbstractEntity & parentEntity) noexcept
				: NameableTrait{componentName},
				m_parentEntity{parentEntity}
			{

			}

			/**
			 * @brief Returns whether a setter may take these values: a non-finite number (NaN, infinity) is REFUSED — the
			 * setter keeps its previous value — with an error naming the component and the setter.
			 * @note Owner ruling 2026-09-30 (plan Ave Robustus): the component setters are public engine API, a trust
			 * boundary. Their sign / range policies stay their own; the console adapters refuse earlier, with a reply.
			 * @tparam values_t Floats, vectors, colours or spans of 3D vectors.
			 * @param setter The name of the setter, for the error.
			 * @param values The values the setter received.
			 * @return bool
			 */
			template< typename... values_t >
			[[nodiscard]]
			bool
			acceptsFinite (const char * setter, const values_t &... values) const noexcept
			{
				if ( (isFiniteValue(values) && ...) )
				{
					return true;
				}

				this->traceNonFiniteValue(setter);

				return false;
			}

			/**
			 * @brief Records that a resource this component draws finished loading.
			 * @note ANY thread. This is what an onNotification() handler does for Resources::ResourceTrait::LoadFinished,
			 * and ALL it does: the resource notifies on the thread that completed its last dependency (a pool worker),
			 * where neither the component's state nor its entity's may be written. The thread that owns the component
			 * acts on it (settleLoadedResource()).
			 */
			void
			recordResourceLoaded () noexcept
			{
				m_resourceLoadedPending.store(true, std::memory_order_release);
			}

			/**
			 * @brief What the component does when a resource it draws finished loading: it refreshes what it derives
			 * from the resource and notifies its entity (ComponentContentModified).
			 * @note Called by settleLoadedResource(), on the thread that owns the component. Nothing by default.
			 */
			virtual
			void
			onResourceLoaded () noexcept
			{

			}

			/**
			 * @brief Returns, once, whether a resource finished loading since the last call.
			 * @note The thread that owns the component, through settleLoadedResource(). A plain load at every cycle, the
			 * exchange only when something was recorded.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			consumeResourceLoaded () noexcept
			{
				return m_resourceLoadedPending.load(std::memory_order_acquire) && m_resourceLoadedPending.exchange(false, std::memory_order_acq_rel);
			}

		private:

			/** @brief Whether a number is finite. */
			[[nodiscard]]
			static
			bool
			isFiniteValue (float value) noexcept
			{
				return std::isfinite(value);
			}

			/** @brief Whether every component of a vector is finite. */
			template< size_t dim_t >
			[[nodiscard]]
			static
			bool
			isFiniteValue (const Base::Math::Vector< dim_t, float > & vector) noexcept
			{
				for ( size_t index = 0; index < dim_t; ++index )
				{
					if ( !std::isfinite(vector[index]) )
					{
						return false;
					}
				}

				return true;
			}

			/** @brief Whether every channel of a colour is finite. */
			[[nodiscard]]
			static
			bool
			isFiniteValue (const Base::PixelFactory::Color< float > & color) noexcept
			{
				return std::isfinite(color.red()) && std::isfinite(color.green()) && std::isfinite(color.blue()) && std::isfinite(color.alpha());
			}

			/** @brief Whether every point of a list is finite. */
			[[nodiscard]]
			static
			bool
			isFiniteValue (std::span< const Base::Math::Vector< 3, float > > points) noexcept
			{
				return std::ranges::all_of(points, [] (const Base::Math::Vector< 3, float > & point) {
					return isFiniteValue(point);
				});
			}

			/**
			 * @brief Logs the refusal of acceptsFinite().
			 * @param setter The name of the setter.
			 */
			void traceNonFiniteValue (const char * setter) const noexcept;

			/**
			 * @copydoc EmEn::Animations::AnimatableInterface::onAnimationAdded()
			 * @note Asks the entity for a visit: it may be at rest.
			 */
			void onAnimationAdded () noexcept final;

			/* Allow AbstractEntity to call onSuspend()/onWakeup() on components. */
			friend class Scenes::AbstractEntity;

			const AbstractEntity & m_parentEntity;
			Physics::BodyPhysicalProperties m_bodyPhysicalProperties;
			uint32_t m_linkOrdinal{0}; ///< Set once by AbstractEntity::linkComponent() before publication (linkOrdinal()).
			/** @brief recordResourceLoaded() (any thread) / consumeResourceLoaded() (the logic thread). */
			std::atomic< bool > m_resourceLoadedPending{false};
			bool m_contributesToEntityExtents{true}; ///< Whether AbstractEntity::updateEntityProperties() feeds this component's extent to the entity's RENDER and COLLISION extents. @see setContributesToEntityExtents()
	};

	/**
	 * @brief The stable component order as a comparator for ordered containers of std::shared_ptr< component_t >:
	 * Abstract::isOrderedBefore() (the parent entity's creation number, then the link ordinal).
	 * @note An ordered container of components keyed by ADDRESS walks in heap order, which changes between runs and OS
	 * (LightSet: which lights win past MaxLights at an equal rank, the light-buffer order). The key of a linked
	 * component never changes, so find() and erase() stay valid for its whole life in the container.
	 * @pre Every element is non-null and linked (linkOrdinal() > 0) to an entity of ONE scene.
	 */
	struct LinkOrder
	{
		template< typename component_t >
		[[nodiscard]]
		bool
		operator() (const std::shared_ptr< component_t > & left, const std::shared_ptr< component_t > & right) const noexcept
		{
			/* NOTE: Checked in the body, never as a requires-clause on the declaration: libc++'s std::set destructor
			 * asks whether the comparator is callable on const keys (its non-const comparator diagnostic), which
			 * evaluates a constraint at the container's declaration, where LightSet.hpp only forward-declares the
			 * light types: std::is_base_of_v on an incomplete type is a hard error (AppleClang, libc++ 2026-12-20).
			 * The body is instantiated where the comparison runs, on complete types. */
			static_assert(std::is_base_of_v< Abstract, component_t >, "LinkOrder orders scene components only.");

			return Abstract::isOrderedBefore(*left, *right);
		}
	};
}
