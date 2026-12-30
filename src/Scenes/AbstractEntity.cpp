/*
 * src/Scenes/AbstractEntity.cpp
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

#include "AbstractEntity.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Any.hpp"
#include "BlobTrait.hpp"
#include "Component/BlastVolume.hpp"
#include "Component/Camera.hpp"
#include "Component/CelestialClock.hpp"
#include "Component/CharacterController.hpp"
#include "Component/CloudVolume.hpp"
#include "Component/DirectionalLight.hpp"
#include "Component/DirectionalPushModifier.hpp"
#include "Component/FlameVolume.hpp"
#include "Component/LineLight.hpp"
#include "Component/Microphone.hpp"
#include "Component/MultipleVisuals.hpp"
#include "Component/ParticlesEmitter.hpp"
#include "Component/PointLight.hpp"
#include "Component/SoundEmitter.hpp"
#include "Component/SphericalPushModifier.hpp"
#include "Component/SpotLight.hpp"
#include "Component/Vehicle.hpp"
#include "Component/Visual.hpp"
#include "Component/Weight.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Physics/BoxCollisionModel.hpp"
#include "Physics/CapsuleCollisionModel.hpp"
#include "Physics/CharacterController.hpp"
#include "Physics/CollisionModelInterface.hpp"
#include "Scene.hpp"
#include "Scenes/Component/Abstract.hpp"
#include "Scenes/Component/AbstractModifier.hpp"
#include "Scenes/EntityDrawing.hpp"
#include "Tracer.hpp"
#include "Variant.hpp"

namespace EmEn::Scenes
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Graphics;
	using namespace Physics;

	constexpr auto TracerTag{"AbstractEntity"};

	bool
	AbstractEntity::onNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept
	{
		bool identifiedObservable = false;

		if ( observable->is(Component::Abstract::getClassUID()) )
		{
			identifiedObservable = true;

			switch ( notificationCode )
			{
				/* NOTE: This signal is used for late object creation.
				 * DEFERRED during a component dispatch — a component's processLogics() consuming the end of its
				 * resource's load, or a setter called by another thread meanwhile: the properties are derived once,
				 * by processLogics(), right after the components ran (the rule of onContainerMove()). */
				case Component::Abstract::ComponentContentModified :
					if ( !this->deferContentRefreshDuringDispatch() )
					{
						this->updateEntityProperties();
					}
					break;

				/* NOTE: Per-tick signal from animated skinned visuals, and from a beam or a path whose points
				 * moved — the collision shape and the render box only, no physical properties re-derivation.
				 * DEFERRED: this notification fires from component->processLogics() (the logic
				 * thread, during the component dispatch); the flag is consumed at the end of
				 * AbstractEntity::processLogics(), which deduplicates multiple components notifying in
				 * the same tick. */
				case Component::Abstract::ComponentBoundariesModified :
					m_boundariesDirty = true;
					this->requestLogics();
					break;

				default:
					break;
			}
		}

		if ( observable->is(BodyPhysicalProperties::getClassUID()) )
		{
			identifiedObservable = true;

			if ( notificationCode == BodyPhysicalProperties::PropertiesChanged )
			{
				this->updateEntityProperties();
			}
		}

		/* Let child class look after the notification. */
		if ( this->onUnhandledNotification(observable, notificationCode, data) )
		{
			return true;
		}

		return identifiedObservable;
	}

	bool
	AbstractEntity::settleLoadedContent () noexcept
	{
		/* NOTE: On a copy of the list, WITHOUT the lock, as processLogics() does: a component notifies its entity
		 * (ComponentContentModified), which derives its properties at once — no dispatch is running. */
		Base::StaticVector< std::shared_ptr< Component::Abstract >, MaxComponentCount > components;

		{
			const Base::MutexLock lock{m_componentsMutex};

			components = m_components;
		}

		bool settled = false;

		for ( const auto & component : components )
		{
			if ( component->settleLoadedResource() )
			{
				settled = true;
			}
		}

		return settled;
	}

	uint64_t
	AbstractEntity::allocateCreationNumber (const Scene & scene) noexcept
	{
		return scene.allocateEntityNumber();
	}

	namespace
	{
		/**
		 * @brief Returns the material a component draws its surface with: the first layer of its renderable.
		 * @param component A reference to the component.
		 * @return const Graphics::Material::Interface * nullptr when the component draws nothing (yet): no renderable,
		 * or one still loading.
		 */
		[[nodiscard]]
		const Material::Interface *
		surfaceMaterialOf (const Component::Abstract & component) noexcept
		{
			const auto instance = component.getRenderableInstance();

			if ( instance == nullptr )
			{
				return nullptr;
			}

			const auto * renderable = instance->renderable();

			/* NOTE: Nothing of a renderable is read before its publication: a pool worker may still be adding its layers.
			 * Nothing is lost: the end of the load makes the component notify its entity (ComponentContentModified),
			 * which derives its properties again. */
			if ( renderable == nullptr || !renderable->isReadyForInstantiation() || renderable->layerCount() == 0 )
			{
				return nullptr;
			}

			return renderable->material(0);
		}

		/**
		 * @brief Computes the mass of a component again when it follows the matter it is drawn with
		 * (Physics::BodyPhysicalProperties::setMassFromVolume()).
		 * @note Nothing until the renderable is published: the mass stays provisional, and the end of the load derives
		 * the entity again. Silent: the entity is deriving its properties.
		 * @param component A reference to the component.
		 */
		void
		settleMassFromMaterial (Component::Abstract & component) noexcept
		{
			auto & properties = component.bodyPhysicalProperties();

			if ( !properties.solidVolume().has_value() )
			{
				return;
			}

			if ( const auto * material = surfaceMaterialOf(component); material != nullptr )
			{
				properties.updateMassFromDensity(material->physicalMaterial().density());
			}
		}
	}

	bool
	AbstractEntity::setContactProperties (const ContactProperties & contact) noexcept
	{
		if ( !contact.isValid() )
		{
			TraceWarning{TracerTag} << "Entity '" << this->name() << "' : a contact needs a finite friction >= 0, a restitution in [0, 1] and a finite rolling resistance >= 0 (refused) !";

			return false;
		}

		m_contactOverride = contact;
		this->resolveContact();

		return true;
	}

	void
	AbstractEntity::clearContactProperties () noexcept
	{
		m_contactOverride.reset();
		this->resolveContact();
	}

	void
	AbstractEntity::updateEntityProperties () noexcept
	{
		auto physicalEntityCount = 0;

		auto frontalArea = 0.0F;
		auto mass = 0.0F;
		auto dragCoefficient = 0.0F;
		auto angularDragCoefficient = 0.0F;
		std::optional< Matrix< 3, float > > inertiaTensor;
		std::optional< Vector< 3, float > > centerOfMass;

		/* The physical material of the first component that shapes the collider and draws one (resolveContact()). */
		std::optional< ContactProperties > materialContact;
		auto materialFound = false;

		/* What the entity draws is read again at its next publication. */
		m_componentsDrawingChanged.store(true, std::memory_order_release);

		this->setRenderingAbilityState(false);

		/* NOTE: If bounding primitives are overridden, we don't recompute them. */
		if ( m_collisionModel != nullptr && !m_collisionModel->areShapeParametersOverridden() )
		{
			m_collisionModel->resetShapeParameters();
		}

		m_renderBoundingBox.reset();
		/* The render box is rebuilt: the extent published from it is computed again (publishRenderExtent()). */
		++m_renderBoxGeneration;

		/* NOTE: Reset flags. The collision state is derived at the end, unless the author decided it. */
		this->setRenderingAbilityState(false);

		std::shared_ptr< Component::CharacterController > characterController;
		std::shared_ptr< Component::Vehicle > vehicle;

		{
			const Base::MutexLock lock{m_componentsMutex};

			for ( const auto & component : m_components )
			{
				/* A kinematic character controller (P4): found here, applied after the loop. */
				if ( characterController == nullptr && component->isComponent< Component::CharacterController >() )
				{
					characterController = std::static_pointer_cast< Component::CharacterController >(component);
				}

				/* A wheeled vehicle: this entity is its chassis. */
				if ( vehicle == nullptr && component->isComponent< Component::Vehicle >() )
				{
					vehicle = std::static_pointer_cast< Component::Vehicle >(component);
				}

				/* Checks render ability, and accumulates the VISUAL extent that the rendering
				 * octree places this entity with. Kept separate from the collision model on
				 * purpose: culling asks "is any of this visible", collision asks "against what".
				 * ⚠️ A debug overlay still SETS the rendering ability — it does draw — but it must
				 * not enlarge the extent. @see Component::Abstract::setContributesToEntityExtents() */
				if ( component->isRenderable() )
				{
					this->setRenderingAbilityState(true);

					if ( component->contributesToEntityExtents() )
					{
						m_renderBoundingBox.merge(this->withWorldThickness(component->renderBoundingBox()));
					}
				}

				/* Gets physical properties of a component, its mass first brought up to its material's density. */
				settleMassFromMaterial(*component);

				if ( const auto & physicalProperties = component->bodyPhysicalProperties(); !physicalProperties.isMassNull() )
				{
					frontalArea += physicalProperties.frontalArea();
					mass += physicalProperties.mass();

					dragCoefficient += physicalProperties.dragCoefficient();
					angularDragCoefficient += physicalProperties.angularDragCoefficient();
					/* An explicit tensor is kept for a single physical component; several components leave it to the
					 * physics, derived from the entity's collision shape and its total mass (P3, decision 8c). */
					inertiaTensor = physicalEntityCount == 0 ? physicalProperties.inertiaTensor() : std::nullopt;
					/* The explicit centre of mass the same way: a single physical component's, else the shape's. */
					centerOfMass = physicalEntityCount == 0 ? physicalProperties.centerOfMass() : std::nullopt;

					physicalEntityCount++;
				}

				/* ⚠️ Same gate on the COLLISION side. Without it the axis gizmo (generated at
				 * extent 1.0) merged into the collider of whatever it was attached to, so a 1 m cube
				 * got its collider nearly doubled by the mere act of looking at it — and since the
				 * gizmo is itself SCALED BY that collider's radius, the arrows then overshot the
				 * object, which is how the defect was spotted. */
				if ( !component->contributesToEntityExtents() )
				{
					continue;
				}

				/* The surface of the entity: the physical material of the FIRST component that shapes the collider
				 * and draws a material (its first layer). Only those components speak for the surface the others
				 * touch (owner decision 2026-12-17). */
				if ( !materialFound )
				{
					if ( const auto * material = surfaceMaterialOf(*component); material != nullptr )
					{
						materialContact = material->physicalMaterial().contact();
						materialFound = true;
					}
				}

				/* NOTE: If no collision model we create a default AABB — unless the model was withdrawn
				 * (setCollisionModel(nullptr)): a component update must not stand a corpse up again. */
				if ( m_collisionModel == nullptr )
				{
					if ( !this->isFlagEnabled(IsCollisionModelWithdrawn) )
					{
						m_collisionModel = std::make_unique< BoxCollisionModel >(this->withWorldThickness(component->localBoundingBox()));
					}
				}
				else if ( !m_collisionModel->areShapeParametersOverridden() )
				{
					switch ( m_collisionModel->modelType() )
					{
						case CollisionModelType::Point :
							/* Nothing to do ... */
							break;

						case CollisionModelType::Sphere :
							m_collisionModel->mergeShapeParameters(component->localBoundingSphere());
							break;

						case CollisionModelType::Box :
						case CollisionModelType::Capsule :
							m_collisionModel->mergeShapeParameters(this->withWorldThickness(component->localBoundingBox()));
							break;

						case CollisionModelType::TriangleMesh :
							/* Its triangles are its shape (never fitted to the visuals). */
							break;
					}
				}
			}
		}

		if ( physicalEntityCount > 0 )
		{
			const auto div = static_cast< float >(physicalEntityCount);

			m_bodyPhysicalProperties.setProperties(
				mass,
				frontalArea,
				dragCoefficient / div,
				angularDragCoefficient / div,
				inertiaTensor
			);

			if ( centerOfMass.has_value() )
			{
				m_bodyPhysicalProperties.setCenterOfMass(centerOfMass.value(), false);
			}
			else
			{
				m_bodyPhysicalProperties.resetCenterOfMass(false);
			}
		}
		else
		{
			m_bodyPhysicalProperties.reset();
		}

		/* The entity's surface, massive or not: a static solid has no mass to declare, but its contacts still have a
		 * feel. */
		m_materialContact = materialContact;
		this->resolveContact();

		/* A kinematic character: a capsule standing on the origin, and a solid whatever its mass (unless the author
		 * decided otherwise). */
		{
			const Base::MutexLock lock{m_componentsMutex};

			m_characterController = characterController;
			m_vehicle = vehicle;
			m_hasCharacterController.store(characterController != nullptr, std::memory_order_relaxed);
			m_hasVehicle.store(vehicle != nullptr, std::memory_order_relaxed);
		}

		if ( characterController != nullptr && !this->isFlagEnabled(IsCollisionModelWithdrawn) )
		{
			m_collisionModel = std::make_unique< CapsuleCollisionModel >(characterController->controller().localCapsule(), true);
		}

		/* The DERIVED collision state: a component with a mass makes the entity collidable. It never
		 * overrides the author's setCollidable() — that used to be reset here on every component
		 * update, both ways: a cloud made non-solid became solid again the moment a component with a
		 * mass joined it, and a static wall could only be solid by declaring a fictitious mass. */
		if ( !this->isFlagEnabled(IsCollisionAuthored) )
		{
			this->setFlag(IsCollisionDisabled, physicalEntityCount == 0 && characterController == nullptr);
		}

		/* NOTE: Update bounding primitive visual representations. */
		this->updateVisualDebug();

		this->onContentModified();
	}

	bool
	AbstractEntity::deferContentRefreshDuringDispatch () noexcept
	{
		const Base::MutexLock lock{m_componentsMutex};

		if ( !m_dispatchingComponentLogics )
		{
			return false;
		}

		m_contentRefreshDeferred = true;

		return true;
	}

	const std::shared_ptr< const EntityDrawing > &
	AbstractEntity::drawing () noexcept
	{
		/* ⚠️ Lowered before the components are read: a change made from here on raises it again, for the next publication. */
		const auto componentsChanged = m_componentsDrawingChanged.load(std::memory_order_relaxed) && m_componentsDrawingChanged.exchange(false, std::memory_order_acq_rel);

		if ( m_drawing != nullptr && !componentsChanged && !this->isDrawingOutdated() )
		{
			return m_drawing;
		}

		auto drawing = std::make_shared< EntityDrawing >();

		drawing->creationNumber = this->creationNumber();

		this->forEachComponent([&drawing] (const Component::Abstract & component) {
			if ( auto instance = component.getRenderableInstance(); instance != nullptr )
			{
				drawing->selections.push_back(InstanceSelection::of(*instance, component.isComponent< Component::ParticlesEmitter >()));
				drawing->instances.push_back(std::move(instance));
			}
		});

		drawing->selectionVersion = drawing->instancesSelectionVersion();

		m_drawing = std::move(drawing);

		return m_drawing;
	}

	bool
	AbstractEntity::isDrawingOutdated () const noexcept
	{
		return m_drawing != nullptr && m_drawing->selectionVersion != m_drawing->instancesSelectionVersion();
	}

	Space3D::AACuboid< float >
	AbstractEntity::withWorldThickness (const Space3D::AACuboid< float > & box) const noexcept
	{
		/* Nothing measured: nothing to thicken, and no coordinates to read. */
		if ( !box.isBounded() )
		{
			return box;
		}

		const auto worldCoordinates = this->getWorldCoordinates();
		const auto & scaling = worldCoordinates.scalingFactor();
		const Vector< 3, float > scale{std::abs(scaling[X]), std::abs(scaling[Y]), std::abs(scaling[Z])};

		/* In metres of the world. A small thing gets less: the box of a 1 mm sphere stays the box of a sphere. */
		const auto largestSide = std::max({box.width() * scale[X], box.height() * scale[Y], box.depth() * scale[Z]});
		const auto worldThickness = std::min(LeastWorldThickness, largestSide * LeastThicknessRatio);

		/* The box is local. An axis scaled to nothing is left as it is: no thickness reaches the world through it. */
		const auto localThickness = [worldThickness, &scale] (size_t axis) noexcept {
			return scale[axis] > std::numeric_limits< float >::epsilon() ? worldThickness / scale[axis] : 0.0F;
		};

		return box.withLeastThickness({localThickness(X), localThickness(Y), localThickness(Z)});
	}

	void
	AbstractEntity::publishRenderExtent (uint32_t writeStateIndex) noexcept
	{
		if ( writeStateIndex >= m_publishedRenderExtents.size() ) [[unlikely]]
		{
			return;
		}

		auto & extent = *std::next(m_publishedRenderExtents.begin(), static_cast< std::ptrdiff_t >(writeStateIndex));
		const auto previousSlot = m_lastExtentSlot;

		m_lastExtentSlot = writeStateIndex;

		/* An entity that draws nothing says so in the slot: the rendering thread leaves it before any visibility test
		 * (isPublishedRenderable()), and reads the answer of ITS render state, never the flag — read here, on the thread
		 * that owns it, once updateEntityProperties() is done with it. */
		if ( !this->isRenderable() )
		{
			extent.box.reset();
			extent.kind = RenderExtentKind::None;

			return;
		}

		/* NOTE: The coordinates this very publication wrote into the slot (onPublishStateForRendering()): the
		 * extent and the coordinates of a render state always agree. */
		const auto & worldCoordinates = this->getWorldCoordinatesStateForRendering(writeStateIndex);

		/* ⚠️ THE VISUAL EXTENT DECIDES VISIBILITY — the union of what the components draw, never the origin alone:
		 * an entity culled on its centroid vanishes while it still fills part of the screen (instanced vegetation). */
		if ( m_renderBoundingBox.isValid() )
		{
			/* The same render box at the same coordinates as the previous publication: the same extent. That slot is
			 * the logic thread's until it writes it again, and it is not this one (a slot written twice in a row
			 * would compare the coordinates with themselves). */
			if ( previousSlot < m_publishedRenderExtents.size() && previousSlot != writeStateIndex && m_extentRenderBoxGeneration == m_renderBoxGeneration )
			{
				const auto & previousExtent = *std::next(m_publishedRenderExtents.cbegin(), static_cast< std::ptrdiff_t >(previousSlot));
				const auto & previousCoordinates = this->getWorldCoordinatesStateForRendering(previousSlot);

				if ( previousExtent.kind == RenderExtentKind::RenderBox &&
					worldCoordinates.position() == previousCoordinates.position() &&
					worldCoordinates.downwardVector() == previousCoordinates.downwardVector() &&
					worldCoordinates.backwardVector() == previousCoordinates.backwardVector() &&
					worldCoordinates.scalingFactor() == previousCoordinates.scalingFactor() )
				{
					extent = previousExtent;

					return;
				}
			}

			extent.box = Base::Math::OrientedCuboid< float >{m_renderBoundingBox, worldCoordinates}.getAxisAlignedBox();
			extent.kind = RenderExtentKind::RenderBox;

			m_extentRenderBoxGeneration = m_renderBoxGeneration;

			return;
		}

		/* A drawn entity without a measurable render box: its collision model's box, computed at every publication
		 * (the model's shape may change without notice; the case is rare). ⚠️ A model with no shape yet has no box: its world
		 * one would be a point at the origin of the WORLD, wherever the entity stands. */
		if ( m_collisionModel != nullptr && m_collisionModel->getAABB().isBounded() )
		{
			extent.box = m_collisionModel->getAABB(worldCoordinates);
			extent.kind = RenderExtentKind::CollisionBox;

			return;
		}

		/* Draws nothing measurable and has no collision model: the position is all there is to test. */
		extent.box.reset();
		extent.kind = RenderExtentKind::Point;
	}

	void
	AbstractEntity::refreshCollisionBoundaries () noexcept
	{
		if ( m_collisionModel == nullptr || m_collisionModel->areShapeParametersOverridden() )
		{
			return;
		}

		m_collisionModel->resetShapeParameters();

		const Base::MutexLock lock{m_componentsMutex};

		for ( const auto & component : m_components )
		{
			switch ( m_collisionModel->modelType() )
			{
				case CollisionModelType::Point :
					/* Nothing to do ... */
					break;

				case CollisionModelType::Sphere :
					m_collisionModel->mergeShapeParameters(component->localBoundingSphere());
					break;

				case CollisionModelType::Box :
				case CollisionModelType::Capsule :
					m_collisionModel->mergeShapeParameters(this->withWorldThickness(component->localBoundingBox()));
					break;

				case CollisionModelType::TriangleMesh :
					/* Its triangles are its shape (never fitted to the visuals). */
					break;
			}
		}
	}

	void
	AbstractEntity::refreshRenderBoundaries () noexcept
	{
		Space3D::AACuboid< float > rebuilt;

		{
			const Base::MutexLock lock{m_componentsMutex};

			for ( const auto & component : m_components )
			{
				/* The rule of updateEntityProperties(): what draws and is not a debug overlay. */
				if ( component->isRenderable() && component->contributesToEntityExtents() )
				{
					rebuilt.merge(this->withWorldThickness(component->renderBoundingBox()));
				}
			}
		}

		/* The same box (a component notified a volume that does not reach the union): nothing to publish. */
		if ( rebuilt.isValid() == m_renderBoundingBox.isValid() &&
			(!rebuilt.isValid() || (rebuilt.minimum() == m_renderBoundingBox.minimum() && rebuilt.maximum() == m_renderBoundingBox.maximum())) )
		{
			return;
		}

		m_renderBoundingBox = rebuilt;
		/* The render box is rebuilt: the extent published from it is computed again (publishRenderExtent()). */
		++m_renderBoxGeneration;
	}

	void
	AbstractEntity::setCollisionModel (std::unique_ptr< CollisionModelInterface > model) noexcept
	{
		/* Removing a model WITHDRAWS it (no body until a model is set again, isCollisionModelWithdrawn()); the scene
		 * takes the entity out of its physics octree on the notification below. */
		if ( model != nullptr )
		{
			this->setFlag(IsCollisionModelWithdrawn, false);
		}
		else if ( m_collisionModel != nullptr )
		{
			this->setFlag(IsCollisionModelWithdrawn, true);
		}

		m_collisionModel = std::move(model);

		/* The scene files the entity in its physics octree NOW: until a content notification it is not in the physics
		 * step, and a body alone with its material was notified only when its visual finished loading (asynchronous:
		 * BenchSpinner started turning 20-30 cycles late on Windows, 2026-10-02). */
		this->onContentModified();
	}

	void
	AbstractEntity::onContainerMove (const CartesianFrame< float > & worldCoordinates) noexcept
	{
		/* NOTE: During a component dispatch (from a component's processLogics(), or from another thread meanwhile),
		 * moving now would move the siblings in the MIDDLE of their own cycle: the coordinates are kept and
		 * processLogics() dispatches them right after the components ran. The last request of a cycle wins, which is the
		 * final frame. */
		Base::StaticVector< std::shared_ptr< Component::Abstract >, MaxComponentCount > components;

		{
			const Base::MutexLock lock{m_componentsMutex};

			if ( m_dispatchingComponentLogics )
			{
				m_deferredMoveCoordinates = worldCoordinates;
				m_containerMoveDeferred = true;

				return;
			}

			components = m_components;
		}

		/* NOTE: Dispatch the move to every component, without the lock (a component may call back its entity). */
		for ( const auto & component : components )
		{
			component->move(worldCoordinates);
		}
	}

	bool
	AbstractEntity::linkComponent (const std::shared_ptr< Component::Abstract > & component, bool isPrimaryDevice) noexcept
	{
		/* ⚠️ The component dispatch of processLogics() runs on a copy of m_components: a component linking a sibling
		 * from its processLogics() is refused with a diagnostic (the list must not change during the dispatch). */
		{
			Base::MutexLock lock{m_componentsMutex};

			/* NOTE: From the dispatching thread itself (a component's processLogics()): refused; from ANOTHER thread (a
			 * scene timer spawning an actor): waits for the dispatch to end (triad 2026-09-30: a refusal there lost a
			 * lighten-marbles marble its light). */
			if ( this->awaitComponentDispatch(lock) ) [[unlikely]]
			{
				TraceError{TracerTag} << "Refusing to link the component '" << component->name() << "' to entity '" << this->name() << "' from a component's processLogics() !";

				return false;
			}

			if ( m_components.full() ) [[unlikely]]
			{
				TraceError{TracerTag} << "Unable to add a new component !";

				return false;
			}

			/* NOTE: A link ordinal is handed out once: a component linked twice would carry two identities. */
			if ( component->m_linkOrdinal != 0 ) [[unlikely]]
			{
				TraceError{TracerTag} << "Refusing to link the component '" << component->name() << "' to entity '" << this->name() << "' : it is already linked !";

				return false;
			}

			if ( m_nextLinkOrdinal == std::numeric_limits< uint32_t >::max() ) [[unlikely]]
			{
				TraceError{TracerTag} << "Refusing to link the component '" << component->name() << "' to entity '" << this->name() << "' : no link ordinal left !";

				return false;
			}

			/* NOTE: Written before the component is published (the notifications below), never again: the stable
			 * order of the components (Component::LinkOrder) reads it without a lock. */
			component->m_linkOrdinal = m_nextLinkOrdinal++;

			m_components.push_back(component);
		}

		/* NOTE: First update properties before sending any signals. */
		this->updateEntityProperties();

		this->observe(component.get());
		this->observe(&component->bodyPhysicalProperties()); // NOTE: Don't know if observing non-physical object is useful.

		this->notify(ComponentCreated, component);

		/* NOTE: Send specific component type notifications.
		 * This must be done here (in the .cpp) rather than in the template ComponentBuilder::build()
		 * for a single notification site (it was a requirement of std::any's typeinfo identity in a shared library; Base::Any compares a type-name hash, which does not need it).
		 * The exact type is the component's classUID() (FNV1a of its ClassId): no RTTI. */
		const auto uid = component->classUID();

		if ( uid == Component::Camera::getClassUID() )
		{
			this->notify(isPrimaryDevice ? PrimaryCameraCreated : CameraCreated, std::static_pointer_cast< Component::Camera >(component));
		}
		else if ( uid == Component::Microphone::getClassUID() )
		{
			this->notify(isPrimaryDevice ? PrimaryMicrophoneCreated : MicrophoneCreated, std::static_pointer_cast< Component::Microphone >(component));
		}
		else if ( uid == Component::SphericalPushModifier::getClassUID() )
		{
			this->notify(ModifierCreated, std::static_pointer_cast< Component::AbstractModifier >(component));
			this->notify(SphericalPushModifierCreated, std::static_pointer_cast< Component::SphericalPushModifier >(component));
		}
		else if ( uid == Component::DirectionalPushModifier::getClassUID() )
		{
			this->notify(ModifierCreated, std::static_pointer_cast< Component::AbstractModifier >(component));
			this->notify(DirectionalPushModifierCreated, std::static_pointer_cast< Component::DirectionalPushModifier >(component));
		}
		else if ( uid == Component::DirectionalLight::getClassUID() )
		{
			this->notify(DirectionalLightCreated, std::static_pointer_cast< Component::DirectionalLight >(component));
		}
		else if ( uid == Component::PointLight::getClassUID() )
		{
			this->notify(PointLightCreated, std::static_pointer_cast< Component::PointLight >(component));
		}
		else if ( uid == Component::SpotLight::getClassUID() )
		{
			this->notify(SpotLightCreated, std::static_pointer_cast< Component::SpotLight >(component));
		}
		else if ( uid == Component::LineLight::getClassUID() )
		{
			this->notify(LineLightCreated, std::static_pointer_cast< Component::LineLight >(component));
		}
		else if ( uid == Component::SoundEmitter::getClassUID() )
		{
			this->notify(SoundEmitterCreated, std::static_pointer_cast< Component::SoundEmitter >(component));
		}
		else if ( uid == Component::Visual::getClassUID() )
		{
			this->notify(VisualCreated, std::static_pointer_cast< Component::Visual >(component));
		}
		else if ( uid == Component::MultipleVisuals::getClassUID() )
		{
			this->notify(MultipleVisualsCreated, std::static_pointer_cast< Component::MultipleVisuals >(component));
		}
		else if ( uid == Component::ParticlesEmitter::getClassUID() )
		{
			this->notify(ParticlesEmitterCreated, std::static_pointer_cast< Component::ParticlesEmitter >(component));
		}
		else if ( uid == Component::Weight::getClassUID() )
		{
			this->notify(WeightCreated, std::static_pointer_cast< Component::Weight >(component));
		}
		else if ( uid == Component::CloudVolume::getClassUID() )
		{
			this->notify(CloudVolumeCreated, std::static_pointer_cast< Component::CloudVolume >(component));
		}
		else if ( uid == Component::FlameVolume::getClassUID() )
		{
			this->notify(FlameVolumeCreated, std::static_pointer_cast< Component::FlameVolume >(component));
		}
		else if ( uid == Component::BlastVolume::getClassUID() )
		{
			this->notify(BlastVolumeCreated, std::static_pointer_cast< Component::BlastVolume >(component));
		}
		else if ( uid == Component::CelestialClock::getClassUID() )
		{
			this->notify(CelestialClockCreated, std::static_pointer_cast< Component::CelestialClock >(component));
		}

		return true;
	}

	void
	AbstractEntity::unlinkComponent (const std::shared_ptr< Component::Abstract > & component) noexcept
	{
		auto * pointer = component.get();

		this->forget(pointer);
		this->forget(&pointer->bodyPhysicalProperties());

		/* NOTE: The exact type is the component's classUID() (FNV1a of its ClassId): no RTTI. */
		const auto uid = pointer->classUID();

		if ( uid == Component::Camera::getClassUID() )
		{
			this->notify(CameraDestroyed, std::static_pointer_cast< Component::Camera >(component));
		}
		else if ( uid == Component::Microphone::getClassUID() )
		{
			this->notify(MicrophoneDestroyed, std::static_pointer_cast< Component::Microphone >(component));
		}
		else if ( uid == Component::SphericalPushModifier::getClassUID() || uid == Component::DirectionalPushModifier::getClassUID() )
		{
			this->notify(ModifierDestroyed, std::static_pointer_cast< Component::AbstractModifier >(component));
		}
		else if ( uid == Component::DirectionalLight::getClassUID() )
		{
			this->notify(DirectionalLightDestroyed, std::static_pointer_cast< Component::DirectionalLight >(component));
		}
		else if ( uid == Component::PointLight::getClassUID() )
		{
			this->notify(PointLightDestroyed, std::static_pointer_cast< Component::PointLight >(component));
		}
		else if ( uid == Component::SpotLight::getClassUID() )
		{
			this->notify(SpotLightDestroyed, std::static_pointer_cast< Component::SpotLight >(component));
		}
		else if ( uid == Component::LineLight::getClassUID() )
		{
			this->notify(LineLightDestroyed, std::static_pointer_cast< Component::LineLight >(component));
		}
		else if ( uid == Component::CloudVolume::getClassUID() )
		{
			this->notify(CloudVolumeDestroyed, std::static_pointer_cast< Component::CloudVolume >(component));
		}
		else if ( uid == Component::FlameVolume::getClassUID() )
		{
			this->notify(FlameVolumeDestroyed, std::static_pointer_cast< Component::FlameVolume >(component));
		}
		else if ( uid == Component::BlastVolume::getClassUID() )
		{
			this->notify(BlastVolumeDestroyed, std::static_pointer_cast< Component::BlastVolume >(component));
		}
		else if ( uid == Component::CelestialClock::getClassUID() )
		{
			this->notify(CelestialClockDestroyed, std::static_pointer_cast< Component::CelestialClock >(component));
		}
		else if ( uid == Component::ParticlesEmitter::getClassUID() )
		{
			/* NOTE: Declared, never sent until 2026-10-24: the scene now keeps a list of the emitters (their own culling). */
			this->notify(ParticlesEmitterDestroyed, std::static_pointer_cast< Component::ParticlesEmitter >(component));
		}

		this->notify(ComponentDestroyed);
	}

	bool
	AbstractEntity::containsComponent (std::string_view name) const noexcept
	{
		const Base::MutexLock lock{m_componentsMutex};

		return std::ranges::any_of(m_components, [&name] (const auto & component) {
			return component->name() == name;
		});
	}

	std::shared_ptr< Component::Abstract >
	AbstractEntity::getComponent (std::string_view name) noexcept
	{
		const Base::MutexLock lock{m_componentsMutex};

		auto * const it = std::ranges::find_if(m_components, [&name] (const auto & component)
											   { return component->name() == name; });

		return (it != m_components.end()) ? *it : nullptr;
	}

	bool
	AbstractEntity::removeComponent (std::string_view name) noexcept
	{
		/* ⚠️ See linkComponent(): the component loop is iterating m_components. A component asking
		 * for its own removal from processLogics() returns true from shouldBeRemoved() instead. */
		std::shared_ptr< Component::Abstract > componentToUnlink;

		{
			Base::MutexLock lock{m_componentsMutex};

			/* NOTE: The dispatching thread is refused, another one waits for the dispatch to end — see linkComponent(). */
			if ( this->awaitComponentDispatch(lock) ) [[unlikely]]
			{
				TraceError{TracerTag} << "Refusing to remove a component of entity '" << this->name() << "' from a component's processLogics() !";

				return false;
			}

			auto * const it = std::ranges::find_if(m_components, [&name] (const auto & component)
												   { return component->name() == name; });

			if ( it == m_components.end() ) [[unlikely]]
			{
				return false;
			}

			componentToUnlink = *it;
			m_components.erase(it);
		}

		/* Unlink outside mutex to avoid deadlock if unlinkComponent triggers notifications. */
		this->unlinkComponent(componentToUnlink);
		this->updateEntityProperties();

		return true;
	}

	bool
	AbstractEntity::awaitComponentDispatch (Base::MutexLock & lock) noexcept EMEN_REQUIRES(m_componentsMutex)
	{
		if ( !m_dispatchingComponentLogics )
		{
			return false;
		}

		if ( m_componentDispatchThread == std::this_thread::get_id() )
		{
			return true;
		}

		++m_componentDispatchWaiters;

		m_componentDispatchEnded.wait(lock, [this] () EMEN_REQUIRES(m_componentsMutex) {
			return !m_dispatchingComponentLogics;
		});

		--m_componentDispatchWaiters;

		return false;
	}

	void
	AbstractEntity::clearComponents () noexcept
	{
		/* ⚠️ See linkComponent(): the component loop is iterating m_components. A component asking
		 * for its own removal from processLogics() returns true from shouldBeRemoved() instead. */
		Base::StaticVector< std::shared_ptr< Component::Abstract >, MaxComponentCount > components;

		{
			Base::MutexLock lock{m_componentsMutex};

			/* NOTE: The dispatching thread is refused, another one waits for the dispatch to end — see linkComponent(). */
			if ( this->awaitComponentDispatch(lock) ) [[unlikely]]
			{
				TraceError{TracerTag} << "Refusing to remove a component of entity '" << this->name() << "' from a component's processLogics() !";

				return;
			}

			components = m_components;
			m_components.clear();
		}

		/* NOTE: Unlinked outside the lock: unlinkComponent() notifies, and an observer may call back this entity. */
		for ( const auto & component : components )
		{
			this->unlinkComponent(component);
		}

		this->updateEntityProperties();
	}

	void
	AbstractEntity::suspend () noexcept
	{
		/* Call entity-specific suspend logic. */
		this->onSuspend();

		/* Suspend all components. */
		Base::StaticVector< std::shared_ptr< Component::Abstract >, MaxComponentCount > components;

		{
			const Base::MutexLock lock{m_componentsMutex};

			components = m_components;
		}

		/* NOTE: Without the lock: a component may call back its entity. */
		for ( const auto & component : components )
		{
			component->onSuspend();
		}
	}

	void
	AbstractEntity::wakeup () noexcept
	{
		/* Call entity-specific wakeup logic. */
		this->onWakeup();

		/* Wakeup all components. */
		Base::StaticVector< std::shared_ptr< Component::Abstract >, MaxComponentCount > components;

		{
			const Base::MutexLock lock{m_componentsMutex};

			components = m_components;
		}

		/* NOTE: Without the lock: a component may call back its entity. */
		for ( const auto & component : components )
		{
			component->onWakeup();
		}
	}

	Base::StaticVector< std::shared_ptr< Component::Abstract >, AbstractEntity::MaxComponentCount >
	AbstractEntity::beginComponentDispatch () noexcept
	{
		/* NOTE: The mutex was recursive until 2026-10-17, for the components calling back their entity. A StaticVector on the
		 * stack: no allocation. */
		const Base::MutexLock lock{m_componentsMutex};

		m_dispatchingComponentLogics = true;
		m_componentDispatchThread = std::this_thread::get_id();

		return m_components;
	}

	bool
	AbstractEntity::endComponentDispatch (const Base::StaticVector< std::shared_ptr< Component::Abstract >, MaxComponentCount > & removedComponents) noexcept
	{
		bool moveDeferred = false;
		bool contentRefreshDeferred = false;
		bool waitersToWake = false;
		Base::Math::CartesianFrame< float > deferredMoveCoordinates;

		{
			const Base::MutexLock lock{m_componentsMutex};

			for ( const auto & component : removedComponents )
			{
				if ( auto * const it = std::ranges::find(m_components, component); it != m_components.end() )
				{
					m_components.erase(it);
				}
			}

			m_dispatchingComponentLogics = false;
			m_componentDispatchThread = {};
			waitersToWake = m_componentDispatchWaiters > 0;

			moveDeferred = std::exchange(m_containerMoveDeferred, false);
			deferredMoveCoordinates = m_deferredMoveCoordinates;
			contentRefreshDeferred = std::exchange(m_contentRefreshDeferred, false);
		}

		/* NOTE: Notified after the guard's scope (CP.31/32), and only when a thread waits (every entity ends a dispatch
		 * every cycle): the threads waiting to link or remove a component go on. */
		if ( waitersToWake )
		{
			m_componentDispatchEnded.notifyAll();
		}

		/* NOTE: Unlinked outside the lock: unlinkComponent() notifies, and an observer may call back this entity. */
		for ( const auto & component : removedComponents )
		{
			/* Nominal: a particle emitter ran dry, an explosion is over. */
			TraceDebug{TracerTag} << "The component '" << component->name() << "' of the entity '" << this->name() << "' is over: it is removed.";

			this->unlinkComponent(component);
		}

		/* Deferred move (a component moved its entity during the dispatch): dispatched here, so the siblings see the new
		 * frame in the same cycle. */
		/* cppcheck-suppress knownConditionTrueFalse ; m_containerMoveDeferred is set by onContainerMove() during the dispatch. */
		if ( moveDeferred )
		{
			this->onContainerMove(deferredMoveCoordinates);
		}

		/* Deferred content refresh (ComponentContentModified, raised during the dispatch): the whole derivation, once per
		 * dispatch whatever the number of components that asked. It rebuilds the collision shape and the render box too: the
		 * cheaper refresh of the callers is then already done. */
		/* cppcheck-suppress knownConditionTrueFalse ; m_contentRefreshDeferred is set by deferContentRefreshDuringDispatch() during the dispatch. */
		if ( contentRefreshDeferred )
		{
			m_boundariesDirty = false;

			this->updateEntityProperties();
		}

		return contentRefreshDeferred;
	}

	bool
	AbstractEntity::processLogics (const Scene & scene, size_t engineCycle) noexcept
	{
		const auto components = this->beginComponentDispatch();
		Base::StaticVector< std::shared_ptr< Component::Abstract >, MaxComponentCount > removedComponents;
		bool needsPoseEvaluation = false;

		for ( const auto & component : components )
		{
			if ( component->shouldBeRemoved() ) [[unlikely]]
			{
				removedComponents.push_back(component);
			}
			else
			{
				component->processLogics(scene);

				needsPoseEvaluation = needsPoseEvaluation || component->needsPoseEvaluation();
			}
		}

		m_needsPoseEvaluation = needsPoseEvaluation;

		const auto contentRefreshed = this->endComponentDispatch(removedComponents);

		/* Deferred boundaries refresh (ComponentBoundariesModified, raised during the dispatch, by the last evaluatePoses()
		 * or by a setter since the last cycle): the collision shape and the render box, consumed here, once per cycle. */
		/* cppcheck-suppress knownConditionTrueFalse ; a component asks for the refresh during the dispatch. */
		if ( !contentRefreshed && m_boundariesDirty )
		{
			m_boundariesDirty = false;

			this->refreshCollisionBoundaries();
			this->refreshRenderBoundaries();
		}

		/* NOTE: If the entity has move, we save the cycle number. */
		if ( this->onProcessLogics(scene) )
		{
			m_lastUpdatedMoveCycle = engineCycle;

			return true;
		}

		return false;
	}

	std::optional< Quaternion< float > >
	AbstractEntity::animatedOrientation (const Variant & value) noexcept
	{
		if ( value.type() != Variant::Type::QuaternionFloat )
		{
			return std::nullopt;
		}

		auto orientation = value.asQuaternionFloat();
		const auto squaredLength = orientation.squaredLength();

		/* NOTE: Also refuses what is not a number. */
		if ( !(squaredLength > 1.0e-6F) || !std::isfinite(squaredLength) )
		{
			return std::nullopt;
		}

		orientation.normalize();

		return orientation;
	}

	std::optional< Quaternion< float > >
	AbstractEntity::animatedAngle (const Quaternion< float > & orientation, size_t axis, const Variant & value) noexcept
	{
		if ( value.type() != Variant::Type::Float || !std::isfinite(value.asFloat()) )
		{
			return std::nullopt;
		}

		if ( m_heldAxis == nullptr )
		{
			m_heldAxis = std::make_unique< HeldAxis< float > >();
		}

		return m_heldAxis->turnedTo(orientation, axis, value.asFloat());
	}

	void
	AbstractEntity::angleWasSet (const Quaternion< float > & orientation) noexcept
	{
		if ( m_heldAxis != nullptr )
		{
			m_heldAxis->leftAs(orientation);
		}
	}

	void
	AbstractEntity::suspendCollision () noexcept
	{
		m_wasCollidable = this->isCollidable();
		m_wasCollisionAuthored = this->isFlagEnabled(IsCollisionAuthored);

		this->setCollidable(false);
	}

	void
	AbstractEntity::resumeCollision () noexcept
	{
		/* The application made it solid while it was carried: its decision stays. */
		if ( this->isCollidable() )
		{
			return;
		}

		if ( m_wasCollisionAuthored )
		{
			this->setCollidable(m_wasCollidable);

			return;
		}

		/* Derived from the components again: one may have come meanwhile. */
		this->setFlag(IsCollisionAuthored, false);

		this->updateEntityProperties();
	}

	void
	AbstractEntity::addJointFollower (const std::shared_ptr< Node > & follower) noexcept
	{
		m_jointFollowers.emplace_back(follower);
	}

	void
	AbstractEntity::removeJointFollower (const Node & follower) noexcept
	{
		std::erase_if(m_jointFollowers, [&follower] (const auto & candidate) {
			const auto node = candidate.lock();

			return node == nullptr || node.get() == &follower;
		});
	}

	void
	AbstractEntity::collectJointFollowers (std::vector< std::shared_ptr< Node > > & followers) noexcept
	{
		std::erase_if(m_jointFollowers, [&followers] (const auto & candidate) {
			auto node = candidate.lock();

			if ( node == nullptr )
			{
				return true;
			}

			followers.push_back(std::move(node));

			return false;
		});
	}

	void
	AbstractEntity::evaluatePoses () noexcept
	{
		const auto components = this->beginComponentDispatch();

		for ( const auto & component : components )
		{
			component->evaluatePose();
		}

		/* The render box is published with the pose, in a moment. The flag stays raised: the collision shape follows at the
		 * next processLogics(), before the physics step reads it, once. */
		/* cppcheck-suppress knownConditionTrueFalse ; a component asks for the refresh during the dispatch. */
		if ( !this->endComponentDispatch({}) && m_boundariesDirty )
		{
			this->refreshRenderBoundaries();
		}
	}
}
