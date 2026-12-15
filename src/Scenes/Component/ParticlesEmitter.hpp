/*
 * src/Scenes/Component/ParticlesEmitter.hpp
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
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"
#include "Constants.hpp"
#include "ObserverTrait.hpp"

/* Local inclusions for usages. */
#include "BaseUtility.hpp"
#include "CoreTypes.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/RenderableInstance/Multiple.hpp"
#include "Hash/FNV1a.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Physics/BodyPhysicalProperties.hpp"
#include "Physics/Particle.hpp"

/* Forward declarations. */
namespace EmEn::Physics
{
	class EnvironmentPhysicalProperties;
}

namespace EmEn::Scenes
{
	class AbstractEntity;
}

namespace EmEn::Scenes::Component
{
	/**
	 * @brief A class that build a particle generator with a mesh or sprite instance.
	 * @note [OBS][SHARED-OBSERVER]
	 * @extends EmEn::Scenes::Component::Abstract The base class for each entity component.
	 * @extends EmEn::Base::ObserverTrait This class must dispatch modifications from a renderable instance to the entity.
	 */
	class EMEN_API ParticlesEmitter final : public Abstract, public Base::ObserverTrait
	{
		public:

			/** @brief Animatable Interface key. */
			enum AnimationID : uint8_t
			{
				EmittingState,
				ParticlesGeneratePerCycle,
				ParticlesGenerateRate,
				ParticleLifetime,
				ParticleSize,
				ParticleSizeDeltaPerCycle,
				SpreadingRadius,
				ChaosMagnitude
			};

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ParticlesEmitter"};

			/**
			 * @brief Construct a ParticlesEmitter resource.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 * @param renderable The rendered object by this particle emitter.
			 * @param instanceCount A fixed instance count.
			 */
			ParticlesEmitter (const std::string & componentName, const AbstractEntity & parentEntity, const std::shared_ptr< Graphics::Renderable::Abstract > & renderable, uint32_t instanceCount) noexcept
				: Abstract{componentName, parentEntity},
				m_renderableInterface{renderable},
				m_renderableInstance{std::make_shared< Graphics::RenderableInstance::Multiple >(this->engineContext().graphicsRenderer, renderable, instanceCount)},
				m_particleLimit{instanceCount}
			{
				/* NOTE: Prepare local data at the fixed size. */
				m_particles.resize(m_particleLimit);

				this->observe(renderable.get());
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::getRenderableInstance() const */
			[[nodiscard]]
			std::shared_ptr< Graphics::RenderableInstance::Abstract >
			getRenderableInstance () const noexcept override
			{
				return m_renderableInstance;
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::getComponentType() */
			[[nodiscard]]
			const char *
			getComponentType () const noexcept override
			{
				return ClassId;
			}

			/**
			 * @brief Returns the unique identifier for this class [Thread-safe].
			 * @return size_t
			 */
			[[nodiscard]]
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(ClassId);
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::move() */
			void
			move (const Base::Math::CartesianFrame< float > & /*worldCoordinates*/) noexcept override
			{
				// FIXME: Check the particle coordinates
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::processLogics()
			 * @note Also measures the WORLD box of the live particles (worldBoundsStateForRendering()). */
			void processLogics (const Scene & scene) noexcept override;

			/** @copydoc EmEn::Scenes::Component::Abstract::publishStateForRendering(uint32_t)
			 * @note Publishes the live particles' world box. */
			void publishStateForRendering (uint32_t writeStateIndex) noexcept override;

			/**
			 * @brief Returns how many particles the instance draws now (the logic's live count).
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			activeParticleCount () const noexcept
			{
				return m_renderableInstance->activeInstanceCount();
			}

			/**
			 * @brief Returns the world box of the live particles, as published for a render state.
			 * @note What the scene culls an emitter on (Scene::populateRenderLists(), its own pass): the particles live
			 * in the WORLD (unless ConstrainedToEmitterSpace) and drift away from the node — a smoke trail left behind a
			 * moving missile — so the node's extent cannot tell whether they are seen. Invalid when no particle lives
			 * (nothing to draw). The model of UE5 Niagara's and Unity's dynamic particle bounds.
			 * @note Render thread (the logic → render triple buffer, RenderStateSlotCount).
			 * @param readStateIndex The render state index being read.
			 * @return const Base::Math::Space3D::AACuboid< float > &
			 */
			[[nodiscard]]
			const Base::Math::Space3D::AACuboid< float > &
			worldBoundsStateForRendering (uint32_t readStateIndex) const noexcept
			{
				return *std::next(m_renderWorldBounds.cbegin(), static_cast< std::ptrdiff_t >(readStateIndex % RenderStateSlotCount));
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::shouldBeRemoved() */
			[[nodiscard]]
			bool
			shouldBeRemoved () const noexcept override
			{
				return m_renderableInstance->isBroken();
			}

			/**
			 * @brief Returns the particle limit.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			particleLimit () const noexcept
			{
				return m_particleLimit;
			}

			/**
			 * @brief Sets the physical properties basis for each particle.
			 * @note This is different from the physical properties of the component.
			 * @param mass The mass in kilograms.
			 * @param surface The average surface in square meters.
			 * @param dragCoefficient The drag coefficient.
			 * @param angularDrag The angular drag coefficient.
			 * @param bounciness A bounciness scalar of the object when hitting something. Default 50%.
			 * @param stickiness A stickiness scalar of the object when hitting something. Default 50%.
			 */
			void
			setParticlePhysicalProperties (float mass, float surface, float dragCoefficient, float angularDrag, float bounciness = 0.5F, float stickiness = 0.5F) noexcept
			{
				if ( !this->acceptsFinite("setParticlePhysicalProperties", mass, surface, dragCoefficient, angularDrag, bounciness, stickiness) )
				{
					return;
				}

				m_particlePhysicalProperties.setProperties(mass, surface, dragCoefficient, angularDrag, bounciness, stickiness, {});
			}

			/**
			 * @brief Returns the particle physical properties.
			 * @return const Physics::PhysicalObjectProperties &
			 */
			[[nodiscard]]
			const Physics::BodyPhysicalProperties &
			particlePhysicalProperties () const noexcept
			{
				return m_particlePhysicalProperties;
			}

			/**
			 * @brief Sets how many particles will be generated par logics cycle.
			 * @param count The particles count if the limit is not reached.
			 */
			void
			setParticleGeneratedPerCycle (uint32_t count) noexcept
			{
				m_particleGeneratedPerCycle = std::min< uint32_t >(count, m_particleLimit);
			}

			/**
			 * @brief Sets the particle rate generation per engine logics update.
			 * @note This is the ratio of the max particles. 1 means the whole limit at once.
			 * @param rate A value between 0 and 1.
			 */
			void
			setParticleGenerationRate (float rate) noexcept
			{
				if ( !this->acceptsFinite("setParticleGenerationRate", rate) )
				{
					return;
				}

				m_particleGeneratedPerCycle = static_cast< uint32_t >(std::round(static_cast< float >(m_particleLimit) * std::abs(rate)));
			}

			/**
			 * @brief Returns the particle rate generation per engine logics update.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			particleGeneratedPerCycle () const noexcept
			{
				return m_particleGeneratedPerCycle;
			}

			/**
			 * @brief Sets the initial particle lifetime in engine cycles.
			 * @param lifetime The initial lifetime of a new particle.
			 */
			void setParticleLifetime (uint32_t lifetime) noexcept;

			/**
			 * @brief Sets the initial particle randomized lifetime in engine cycles.
			 * @param minimumLifetime The initial minimum lifetime of a new particle.
			 * @param maximumLifetime The initial maximum lifetime of a new particle.
			 */
			void setParticleLifetime (uint32_t minimumLifetime, uint32_t maximumLifetime) noexcept;

			/**
			 * @brief Returns the initial particle minimum lifetime in engine cycles.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			minimumParticleLifetime () const noexcept
			{
				return m_minimumParticleLifetime;
			}

			/**
			 * @brief Returns the initial particle maximum lifetime in engine cycles.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			maximumParticleLifetime () const noexcept
			{
				return m_maximumParticleLifetime;
			}

			/**
			 * @brief Sets the initial particle size.
			 * @param size The initial size of a new particle.
			 */
			void
			setParticleSize (float size) noexcept
			{
				if ( !this->acceptsFinite("setParticleSize", size) )
				{
					return;
				}

				m_minimumParticleSize = size;
				m_maximumParticleSize = size;
			}

			/**
			 * @brief Sets the initial particle randomized lifetime in engine cycles.
			 * @param minimumSize The initial minimum size of a new particle.
			 * @param maximumSize The initial maximum size of a new particle.
			 */
			void
			setParticleSize (float minimumSize, float maximumSize) noexcept
			{
				if ( !this->acceptsFinite("setParticleSize", minimumSize, maximumSize) )
				{
					return;
				}

				if ( minimumSize < maximumSize )
				{
					m_minimumParticleSize = minimumSize;
					m_maximumParticleSize = maximumSize;
				}
				else
				{
					m_minimumParticleSize = maximumSize;
					m_maximumParticleSize = minimumSize;
				}
			}

			/**
			 * @brief Returns the initial particle minimum size.
			 * @return float
			 */
			[[nodiscard]]
			float
			minimumParticlesSize () const noexcept
			{
				return m_minimumParticleSize;
			}

			/**
			 * @brief Returns the initial particle maximum size.
			 * @return float
			 */
			[[nodiscard]]
			float
			maximumParticlesSize () const noexcept
			{
				return m_maximumParticleSize;
			}

			/**
			 * @brief Updates the particle size per cycle update.
			 * @param delta A positive or negative value to vary the size.
			 */
			void
			setParticleSizeDeltaPerCycle (float delta) noexcept
			{
				if ( !this->acceptsFinite("setParticleSizeDeltaPerCycle", delta) )
				{
					return;
				}

				m_particleSizeDeltaPerCycle = delta;
			}

			/**
			 * @brief Returns the particle size processLogics factor.
			 * @return float
			 */
			[[nodiscard]]
			float
			particleSizeUpdateFactor () const noexcept
			{
				return m_particleSizeDeltaPerCycle;
			}

			/**
			 * @brief Sets a spreading radius for particle generation.
			 * @param radius The size of the radius.
			 */
			void
			setSpreadingRadius (float radius) noexcept
			{
				if ( !this->acceptsFinite("setSpreadingRadius", radius) )
				{
					return;
				}

				m_spreadingRadius = std::abs(radius);
			}

			/**
			 * @brief Returns the spreading radius of the particle generation.
			 * @return float
			 */
			[[nodiscard]]
			float
			spreadingRadius () const noexcept
			{
				return m_spreadingRadius;
			}

			/**
			 * @brief Sets a chaos parameter.
			 * @param magnitude The chaos magnitude.
			 */
			void
			setChaos (float magnitude) noexcept
			{
				if ( !this->acceptsFinite("setChaos", magnitude) )
				{
					return;
				}

				m_chaosMagnitude = magnitude;
			}

			/**
			 * @brief Returns the chaos magnitude.
			 * @return float
			 */
			[[nodiscard]]
			float
			chaos () const noexcept
			{
				return m_chaosMagnitude;
			}

			/**
			 * @brief Enables particles to move with the emitter.
			 */
			void
			constraintParticlesToEmitterSpace () noexcept
			{
				this->enableFlag(ConstrainedToEmitterSpace);
			}

			/**
			 * @brief Overrides the default physics behavior for particles.
			 * @param function A reference to a function.
			 */
			void
			setCustomPhysicsSimulationFunction (const std::function< bool (Physics::Particle &) > & function) noexcept
			{
				m_customPhysicsSimulationSimpleFunction = function;

				m_physicsSimulationFunction = PhysicsSimulationFunction::Simple;
			}

			/**
			 * @brief Overrides the default physics behavior for particles.
			 * @param function A reference to a function.
			 */
			void
			setCustomPhysicsSimulationFunction (const std::function< bool (const Physics::EnvironmentPhysicalProperties &, const Physics::BodyPhysicalProperties &, const Base::Math::CartesianFrame< float > &, Physics::Particle &) > & function) noexcept
			{
				m_customPhysicsSimulationFullFunction = function;

				m_physicsSimulationFunction = PhysicsSimulationFunction::Full;
			}

			/**
			 * @brief Starts the particle emission.
			 * @note The duration is counted in LOGIC CYCLES (processLogics(), 60 per second), rounded up: exact and
			 * deterministic, no timer thread (owner decision 2026-10-12). A new start() replaces a running countdown.
			 * @param duration A timeout in milliseconds to stop the emission automatically. Default 0, none.
			 */
			void start (uint32_t duration = 0) noexcept;

			/** @brief Stops the particle emission (and its countdown, if any). */
			void
			stop () noexcept
			{
				m_emissionCyclesLeft.store(0);

				this->disableFlag(IsEmitting);
			}

			/**
			 * @brief Returns how many logic cycles the timed emission still lasts, 0 when it is not timed.
			 * @return uint64_t
			 */
			[[nodiscard]]
			uint64_t
			emissionCyclesLeft () const noexcept
			{
				return m_emissionCyclesLeft.load();
			}

			/**
			 * @brief Returns the state of particle emission.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isEmitting () const noexcept
			{
				return this->isFlagEnabled(IsEmitting);
			}

		private:

			/** @copydoc EmEn::Scenes::Component::Abstract::onSuspend() */
			void onSuspend () noexcept override { }

			/** @copydoc EmEn::Scenes::Component::Abstract::onWakeup() */
			void onWakeup () noexcept override { }

			/** @copydoc EmEn::Animations::AnimatableInterface::playAnimation() */
			bool playAnimation (uint8_t animationID, const Base::Variant & value, size_t cycle) noexcept override;

			/** @copydoc EmEn::Scenes::Component::Abstract::onResourceLoaded() */
			void onResourceLoaded () noexcept override;

			/** @copydoc EmEn::Base::ObserverTrait::onNotification() */
			[[nodiscard]]
			bool onNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept override;

			/**
			 * @brief Returns the lifetime for a new particle.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			getParticleLifetime () const noexcept
			{
				if ( m_minimumParticleLifetime >= m_maximumParticleLifetime )
				{
					return m_minimumParticleLifetime;
				}

				return Base::Utility::quickRandom(m_minimumParticleLifetime, m_maximumParticleLifetime);
			}

			/**
			 * @brief Returns the size for a new particle.
			 * @return float
			 */
			[[nodiscard]]
			float
			getParticleSize () const noexcept
			{
				if ( m_minimumParticleSize >= m_maximumParticleSize )
				{
					return m_minimumParticleSize;
				}

				return Base::Utility::quickRandom(m_minimumParticleSize, m_maximumParticleSize);
			}

			/**
			 * @brief STL streams printable object.
			 * @param out A reference to the stream output.
			 * @param obj A reference to the object to print.
			 * @return std::ostream &
			 */
			friend std::ostream & operator<< (std::ostream & out, const ParticlesEmitter & obj);

			/* Flag names */
			static constexpr auto IsEmitting{UnusedFlag + 0UL};
			static constexpr auto GravityEnabled{UnusedFlag + 1UL};
			static constexpr auto SphereCollisionEnabled{UnusedFlag + 2UL};
			static constexpr auto IsSimulationPaused{UnusedFlag + 3UL};
			static constexpr auto IsCollisionDisabled{UnusedFlag + 4UL};
			static constexpr auto ConstrainedToEmitterSpace{UnusedFlag + 5UL};

			enum class PhysicsSimulationFunction : uint8_t
			{
				Default,
				Simple,
				Full
			};

			std::weak_ptr< Graphics::Renderable::Abstract > m_renderableInterface;
			std::shared_ptr< Graphics::RenderableInstance::Multiple > m_renderableInstance;
			Physics::BodyPhysicalProperties m_particlePhysicalProperties;
			std::vector< Physics::Particle > m_particles;
			/* The live particles' world box: measured by processLogics(), published per render state slot (logic thread
			 * writes, the render thread reads the published slot). */
			Base::Math::Space3D::AACuboid< float > m_worldBounds;
			std::array< Base::Math::Space3D::AACuboid< float >, RenderStateSlotCount > m_renderWorldBounds{};
			std::function< bool (Physics::Particle &) > m_customPhysicsSimulationSimpleFunction;
			std::function< bool (const Physics::EnvironmentPhysicalProperties &, const Physics::BodyPhysicalProperties &, const Base::Math::CartesianFrame< float > &, Physics::Particle & particle) > m_customPhysicsSimulationFullFunction;
			uint32_t m_particleLimit;
			uint32_t m_particleGeneratedPerCycle{1};
			uint32_t m_minimumParticleLifetime{1};
			uint32_t m_maximumParticleLifetime{1};
			float m_minimumParticleSize{1.0F};
			float m_maximumParticleSize{1.0F};
			float m_particleSizeDeltaPerCycle{0.0F};
			float m_spreadingRadius{1.0F};
			float m_chaosMagnitude{0.0F};
			/** @brief Logic cycles the timed emission still lasts (0: not timed). Written by start()/stop() (any thread), counted
			 * down by processLogics() (the logic thread) with a compare-exchange, so a concurrent start() is never lost. */
			std::atomic< uint64_t > m_emissionCyclesLeft{0};
			PhysicsSimulationFunction m_physicsSimulationFunction{PhysicsSimulationFunction::Default};
	};

	inline
	std::ostream &
	operator<< (std::ostream & out, const ParticlesEmitter & obj)
	{
		return out <<
			"Particles Generator data :\n"
			"Enabled : " << ( obj.isEmitting() ? "yes" : "no" ) << "\n"
			"Particles generated per cycle : " << obj.m_particleGeneratedPerCycle << "\n"
			"Particles limit : " << obj.m_particleLimit << "\n"
			"Particles min life : " << obj.m_minimumParticleLifetime << "\n"
			"Particles max life : " << obj.m_maximumParticleLifetime << "\n"
			"Particles min size : " << obj.m_minimumParticleSize << "\n"
			"Particles max size : " << obj.m_maximumParticleSize << "\n"
			"Particles size processLogics factor : " << obj.m_particleSizeDeltaPerCycle << "\n"
			"Spreading : " << obj.m_spreadingRadius << "\n"
			"Chaos magnitude : " << obj.m_chaosMagnitude << "\n"
			"Living particles : " << obj.m_particles.size() << '\n';
	}

	/**
	 * @brief Stringifies the object.
	 * @param obj A reference to the object to print.
	 * @return std::string
	 */
	inline
	std::string
	to_string (const ParticlesEmitter & obj) noexcept
	{
		std::stringstream output;

		output << obj;

		return output.str();
	}
}
