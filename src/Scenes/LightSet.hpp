/*
 * src/Scenes/LightSet.hpp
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
#include <array>
#include <cstdint>
#include <iosfwd>
#include <iterator> // IWYU pragma: keep (std::pair: IWYU adds then removes it across the TUs, libstdc++ mapping)
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions for inheritances. */
#include "ObservableTrait.hpp"

/* Local inclusions for usages. */
#include "Constants.hpp"
#include "Hash/FNV1a.hpp"
#include "Math/Base.hpp"
#include "Math/Vector.hpp"
#include "Mutex.hpp"
#include "PixelFactory/Color.hpp"
#include "Scenes/Component/Abstract.hpp"
#include "Scenes/Component/AbstractLightEmitter.hpp"
#include "ThreadSafety.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/ShaderStorageBufferObject.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics
	{
		class Renderer;
		class SharedUniformBuffer;
	}

	namespace Vulkan
	{
		class LayoutManager;
		class DescriptorSetLayout;
		class UniformBufferObject;
	}

	namespace Scenes
	{
		class Scene;
	}

	namespace Scenes::Component
	{
		class DirectionalLight;
		class LineLight;
		class PointLight;
		class SpotLight;
	}
}

namespace EmEn::Scenes
{
	/**
	 * @brief This class hold lights from a whole scene.
	 * @note [OBS][STATIC-OBSERVABLE]
	 * @extends EmEn::Base::ObservableTrait The light set can be observed for light addition or removal.
	 */
	class EMEN_API LightSet final : public Base::ObservableTrait
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"LightSet"};

			/**
			 * @brief Maximum number of lights in the RT SSBO.
			 * @note The directional lights take their entries first; the point, spot and line-segment lights then compete
			 * for the rest, the closest to the camera first (updateVideoMemory(), 2026-10-06).
			 */
			static constexpr uint32_t MaxRTLights{128};

			/**
			 * @brief GPU-side light data for RT shaders (flat, type-unified).
			 * @note Layout matches std430: nine vec4, 144 bytes per light. ⚠️ The traced shaders read it through
			 * `EmTracedLightStride` and `emTracedLightProjection()` (Graphics/Effects/Shared/TracedLightGLSL.hpp): the two
			 * stay in lockstep.
			 * @note The projection fields carry a light's colour projection (a gobo) as the raster light pass applies it,
			 * so that a traced hit point is lit through the same pattern (2026-11-22). Not carried: a directional light's
			 * projection and a point light's animated cubemap.
			 */
			struct GPULightData
			{
				float colorR, colorG, colorB, intensity;
				float posX, posY, posZ, radius;
				float dirX, dirY, dirZ, type;
				/** castsShadow: 1 when the light casts a shadow in the raster passes. projectionKind: a ProjectionKind. */
				float innerCosAngle, outerCosAngle, castsShadow, projectionKind;
				/** projectionIndex: the bindless index of the projected texture, as uint bits. throughSea: 1 when the light
				 * goes through the scene's sea to reach what lies under its level (a directional light, the four floats
				 * that end the entry). */
				float projectionIndex, projectionBoost, throughSea, unused1;
				/** The light's matrix, world → projection coordinates, column by column (a 2D projection only). */
				std::array< float, 16 > projectionMatrix;
				/** What the sea's water takes from the light per metre of its path, per channel (1/m), and the sea level
				 * (m): the absorption along the light's own path, as the raster light pass applies it (Scenes::SeaLight).
				 * The caustics are not carried: a traced hit takes their mean, 1. */
				float seaAttenuationR, seaAttenuationG, seaAttenuationB, seaLevel;
			};

			static_assert(sizeof(GPULightData) == 160, "GPULightData is ten vec4 (160 bytes): EmTracedLightStride in TracedLightGLSL.hpp.");

			/** @brief What GPULightData::projectionKind holds: how the traced shaders sample a light's colour projection. */
			static constexpr float NoProjection{0.0F};
			static constexpr float PictureProjection{1.0F}; /**< A 2D picture through the light's matrix (a spot light). */
			static constexpr float CubemapProjection{2.0F}; /**< A cubemap along the light → point direction (a point light). */

			/* Default variables. */
			static constexpr auto DefaultLightPercentToAmbient{0.1F};
			static constexpr auto DefaultAmbientLightIntensity{0.1F};

			/** @brief Observable notification codes. */
			enum NotificationCode : std::uint8_t
			{
				DirectionalLightAdded,
				PointLightAdded,
				SpotLightAdded,
				DirectionalLightRemoved,
				PointLightRemoved,
				SpotLightRemoved,
				AmbientLightChanged,
				LineLightAdded,
				LineLightRemoved,
				/* Enumeration boundary. */
				MaxEnum
			};

			/**
			 * @brief Constructs a light set.
			 */
			LightSet () noexcept = default;

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			LightSet (const LightSet & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			LightSet (LightSet && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return LightSet &
			 */
			LightSet & operator= (const LightSet & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return LightSet &
			 */
			LightSet & operator= (LightSet && copy) noexcept = delete;

			/**
			 * @brief Destructs the light set.
			 */
			~LightSet () override = default;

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

			/** @copydoc EmEn::Base::ObservableTrait::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/** @copydoc EmEn::Base::ObservableTrait::is() const */
			[[nodiscard]]
			bool
			is (size_t classUID) const noexcept override
			{
				return classUID == getClassUID();
			}

			/**
			 * @brief Returns the light set mutex.
			 * @return Base::Mutex &
			 */
			[[nodiscard]]
			Base::Mutex &
			mutex () const noexcept EMEN_RETURN_CAPABILITY(m_lightsAccess)
			{
				return m_lightsAccess;
			}

			/**
			 * @brief Enables the lighting for the scene.
			 */
			void
			enable () noexcept
			{
				m_enabled.store(true, std::memory_order_relaxed);
			}

			/**
			 * @brief Returns whether the lighting has been enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isEnabled () const noexcept
			{
				return m_enabled.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Initializes the light set GPU resources.
			 * @note A light added before it that cannot be created on the hardware (its shared uniform buffer full) is
			 * refused alone, like a light added after it: reported, taken out of the set (its removal notified), and the
			 * scene goes on without it (owner, 2026-10-28). Only a buffer that cannot be created fails the initialization.
			 * @param scene A reference to a scene.
			 * @return bool
			 */
			[[nodiscard]]
			bool initialize (Scene & scene) noexcept;

			/**
			 * @brief Releases the GPU resources.
			 * @param scene A reference to a scene.
			 * @return bool
			 */
			bool terminate (Scene & scene) noexcept;

			/**
			 * @brief Returns the shared buffer uniform for directional light buffer.
			 * @return std::shared_ptr< Graphics::SharedUniformBuffer >
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::SharedUniformBuffer >
			directionalLightBuffer () const noexcept
			{
				return m_directionalLightUBO;
			}

			/**
			 * @brief Returns the shared buffer uniform for point light buffer.
			 * @return std::shared_ptr< Graphics::SharedUniformBuffer >
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::SharedUniformBuffer >
			pointLightBuffer () const noexcept
			{
				return m_pointLightUBO;
			}

			/**
			 * @brief Returns the shared buffer uniform for spotlight buffer.
			 * @return std::shared_ptr< Graphics::SharedUniformBuffer >
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::SharedUniformBuffer >
			spotLightBuffer () const noexcept
			{
				return m_spotLightUBO;
			}

			/**
			 * @brief Returns the shared buffer uniform for line light buffer (its descriptor sets bind the LTC tables).
			 * @return std::shared_ptr< Graphics::SharedUniformBuffer >
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::SharedUniformBuffer >
			lineLightBuffer () const noexcept
			{
				return m_lineLightUBO;
			}

			/**
			 * @brief Sets the ambient light colour: a CHROMATICITY, the intensity (lux) stays the photometric quantity.
			 * @note This will have an effect even if no light is in the scene.
			 * @note ⚠️⚠️ Same contract as AbstractLightEmitter::setColor() (owner decision, 2026-09-25): the GPU gets
			 * the colour scaled to unit Rec.709 luminance (raw components), so setAmbientLightIntensity() is the
			 * delivered illuminance whatever the hue. A colour no longer DIMS the ambient — the hand-lit demos that
			 * used a DarkBlue at 5000 lx as a ~120 lx ambient were migrated to the intensity they really delivered.
			 * @param color The color of the global basis ambient light.
			 */
			void
			setAmbientLightColor (const Base::PixelFactory::Color< float > & color) noexcept
			{
				const auto before = this->ambientEmission();

				m_ambientLightColor = color;
				m_ambientEmissionChromaticity = color.unitLuminanceChromaticity();

				this->noteAmbientStep(before);
				this->notify(AmbientLightChanged);
			}

			/**
			 * @brief Sets the ambient ILLUMINANCE, in lux.
			 * @note Stands in for the sky and the bounce light reaching a surface, so it is an
			 * illuminance like a directional light's: the shader turns it into an outgoing
			 * luminance with the Lambertian `albedo * E / pi`. Reference values: a shadowed
			 * surface under a clear sky receives 10-20% of the direct sun, i.e. 10000-20000 lx;
			 * an overcast day gives ~5000; a lit interior ~100; a moonlit night ~1.
			 * @param intensity The ambient illuminance, in lux.
			 */
			void
			setAmbientLightIntensity (float intensity) noexcept
			{
				const auto before = this->ambientEmission();

				m_ambientLightIntensity = intensity;

				this->noteAmbientStep(before);
				this->notify(AmbientLightChanged);
			}

			/**
			 * @brief Returns the count of the light set's temporal discontinuities so far: a light added or removed, the
			 * ambient stepped (AbstractLightEmitter::emissionStepped()), and the lights' emission steps collected by
			 * takeEmissionSteps(). Monotonic: the scene publishes it with each render state slot (graphics
			 * doc 13-12 § 43).
			 * @note Any thread.
			 * @return uint64_t
			 */
			[[nodiscard]]
			uint64_t
			temporalDiscontinuityEvents () const noexcept
			{
				return m_temporalDiscontinuityEvents.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Asks every light whether its emission stepped since the previous call
			 * (AbstractLightEmitter::takeEmissionStep()), and counts one temporal discontinuity if any did.
			 * @note LOGIC THREAD, once per publication (Scene::publishStateForRendering()).
			 */
			void takeEmissionSteps () noexcept;

			/**
			 * @brief Returns the ambient colour as it was authored (setAmbientLightColor()).
			 * @note ⚠️ NOT GPU-facing (traces, UI): the photometric consumers read ambientEmissionChromaticity().
			 * @return const Base::PixelFactory::Color< float > &
			 */
			[[nodiscard]]
			const Base::PixelFactory::Color< float > &
			ambientLightAuthoredColor () const noexcept
			{
				return m_ambientLightColor;
			}

			/**
			 * @brief Returns the ambient chromaticity: the colour scaled to unit Rec.709 luminance.
			 * @note Multiply by the (effective) ambient illuminance. A channel may exceed 1: floats only.
			 * @return const Base::Math::Vector< 3, float > &
			 */
			[[nodiscard]]
			const Base::Math::Vector< 3, float > &
			ambientEmissionChromaticity () const noexcept
			{
				return m_ambientEmissionChromaticity;
			}

			/**
			 * @brief Returns the ambient light intensity.
			 * @return float
			 */
			[[nodiscard]]
			float
			ambientLightIntensity () const noexcept
			{
				return m_ambientLightIntensity;
			}

			/**
			 * @brief When computing the final ambient lighting, use a fraction of
			 * light color instead of the ambient component of each light source.
			 * FIXME: Re-enable this features !
			 * @param state Enable or disable the computation.
			 * @param factor The percentage of each color light. Default 10%.
			 */
			void
			enableAmbientGenerationFromLights (bool state, float factor = DefaultLightPercentToAmbient) noexcept
			{
				m_createAmbientFromLights = state;
				m_lightPercentToAmbient = Base::Math::clampToUnit(factor);
			}

			/**
			 * @brief Enables the light distance for ambient generation.
			 * @param state The state.
			 */
			void
			enableLightDistanceForAmbientGeneration (bool state) noexcept
			{
				m_useLightDistance = state;
			}

			/**
			 * @brief Adds a directional light to the light set for the scene.
			 * @param scene A reference to a scene.
			 * @param light A smart pointer to the scene directional light.
			 */
			void add (Scene & scene, const std::shared_ptr< Component::DirectionalLight > & light) noexcept;

			/**
			 * @brief Adds a point light to the light set for the scene.
			 * @param scene A reference to a scene.
			 * @param light A smart pointer to the scene point light.
			 */
			void add (Scene & scene, const std::shared_ptr< Component::PointLight > & light) noexcept;

			/**
			 * @brief Adds a spotlight to the light set for the scene.
			 * @param scene A reference to a scene.
			 * @param light A smart pointer to the scene spotlight.
			 */
			void add (Scene & scene, const std::shared_ptr< Component::SpotLight > & light) noexcept;

			/**
			 * @brief Adds a line light to the light set for the scene.
			 * @param scene A reference to a scene.
			 * @param light A smart pointer to the scene line light.
			 */
			void add (Scene & scene, const std::shared_ptr< Component::LineLight > & light) noexcept;

			/**
			 * @brief Removes a directional light from the light set of the scene.
			 * @note ⚠️ The light is RETIRED, not destroyed: the render thread iterates a snapshot of the
			 * set, so its hardware is released by destroyRetiredLights() behind the in-flight fence.
			 * @param scene A reference to a scene.
			 * @param light A smart pointer to the scene directional light.
			 */
			void remove (Scene & scene, const std::shared_ptr< Component::DirectionalLight > & light) noexcept;

			/**
			 * @brief Removes a point light from the light set of the scene.
			 * @note ⚠️ The light is RETIRED, not destroyed: the render thread iterates a snapshot of the
			 * set, so its hardware is released by destroyRetiredLights() behind the in-flight fence.
			 * @param scene A reference to a scene.
			 * @param light A smart pointer to the scene point light.
			 */
			void remove (Scene & scene, const std::shared_ptr< Component::PointLight > & light) noexcept;

			/**
			 * @brief Removes a spotlight from the light set of the scene.
			 * @note ⚠️ The light is RETIRED, not destroyed: the render thread iterates a snapshot of the
			 * set, so its hardware is released by destroyRetiredLights() behind the in-flight fence.
			 * @param scene A reference to a scene.
			 * @param light A smart pointer to the scene spotlight.
			 */
			void remove (Scene & scene, const std::shared_ptr< Component::SpotLight > & light) noexcept;

			/**
			 * @brief Removes a line light from the light set of the scene.
			 * @note ⚠️ Retired, not destroyed (see remove(PointLight)).
			 * @param scene A reference to a scene.
			 * @param light A smart pointer to the scene line light.
			 */
			void remove (Scene & scene, const std::shared_ptr< Component::LineLight > & light) noexcept;

			/**
			 * @brief Returns the light emitter list.
			 * @return const std::set< std::shared_ptr< Component::AbstractLightEmitter >, Component::LinkOrder > &
			 */
			[[nodiscard]]
			const std::set< std::shared_ptr< Component::AbstractLightEmitter >, Component::LinkOrder > &
			lights () const noexcept EMEN_REQUIRES(m_lightsAccess)
			{
				return m_lights;
			}

			/**
			 * @brief Returns the directional light list.
			 * @return const std::set< std::shared_ptr< Component::DirectionalLight >, Component::LinkOrder > &
			 */
			[[nodiscard]]
			const std::set< std::shared_ptr< Component::DirectionalLight >, Component::LinkOrder > &
			directionalLights () const noexcept EMEN_REQUIRES(m_lightsAccess)
			{
				return m_directionalLights;
			}

			/**
			 * @brief Executes a function on every directional light, under the light-set mutex.
			 * @note ⚠️ This is the ONLY safe way to walk the directional lights from a thread other
			 * than the one calling add()/remove(). directionalLights() hands out a reference to a
			 * std::set that LightSet::add()/remove() mutate under m_lightsAccess; iterating it
			 * without the guard is an unsynchronised traversal of a container someone else's mutex
			 * protects. Modelled on Scene::forEachRenderToShadowMap().
			 * @warning The callback runs UNDER m_lightsAccess: it must not add or remove a light, and
			 * must not call anything that would.
			 * @tparam function_t Callable with signature: void(const std::shared_ptr< Component::DirectionalLight > &)
			 * @param process Callback receiving each directional light.
			 */
			template< typename function_t >
			void
			forEachDirectionalLight (function_t && process) const noexcept
				requires (std::is_invocable_v< function_t, const std::shared_ptr< Component::DirectionalLight > & >)
			{
				const Base::MutexLock lock{m_lightsAccess};

				for ( const auto & light : m_directionalLights )
				{
					/* NOTE: called once per light: never forwarded. */
					process(light);
				}
			}

			/**
			 * @brief Returns the spotlight list.
			 * @return const std::set< std::shared_ptr< Component::PointLight >, Component::LinkOrder > &
			 */
			[[nodiscard]]
			const std::set< std::shared_ptr< Component::PointLight >, Component::LinkOrder > &
			pointLights () const noexcept EMEN_REQUIRES(m_lightsAccess)
			{
				return m_pointLights;
			}

			/**
			 * @brief Returns the point light list.
			 * @return const std::set< std::shared_ptr< Component::SpotLight >, Component::LinkOrder > &
			 */
			[[nodiscard]]
			const std::set< std::shared_ptr< Component::SpotLight >, Component::LinkOrder > &
			spotLights () const noexcept EMEN_REQUIRES(m_lightsAccess)
			{
				return m_spotLights;
			}

			/**
			 * @brief Returns whether a point or spot light is shaded by the deferred light resolve
			 * (Graphics::DeferredLightResolve) instead of by forward light passes.
			 * @note THE predicate of the deferred punctual lights: enabled IN THE FRAME'S SLOT (publishedEnabled()), a colour
			 * projection only when the resolve can sample it, and no ACTIVE shadow (the global switch, the light's own
			 * casting flag and its shadow descriptor set — the same three the forward pass selection reads). A shadowed
			 * light keeps its forward passes for every instance, receiving or not. The renderer evaluates it ONCE per frame
			 * into a snapshot that both the forward skip and the resolve read.
			 * @pre readStateIndex < RenderStateSlotCount.
			 * @param light A reference to the light (point or spot).
			 * @param readStateIndex The render state slot latched by the frame.
			 * @param shadowMapsEnabled The renderer's global shadow switch.
			 * @param projectionResolved Whether the resolve samples THIS light's colour projection this frame (a spot's
			 * picture, a point light's still cubemap, the bindless table bound): a projected light is refused otherwise.
			 * @return bool
			 */
			[[nodiscard]]
			static
			bool
			isDeferredPunctualLight (const Component::AbstractLightEmitter & light, uint32_t readStateIndex, bool shadowMapsEnabled, bool projectionResolved) noexcept
			{
				if ( !light.publishedEnabled(readStateIndex) || (light.publishedColorProjection(readStateIndex) && !projectionResolved) )
				{
					return false;
				}

				return !(shadowMapsEnabled && light.publishedShadowCasting(readStateIndex) && light.hasShadowDescriptorSet());
			}

			/** @brief The scene's main directional light as one render state slot published it. */
			struct PublishedMainLight final
			{
				/** @brief The light, nullptr when the scene had no main directional light: for what does not change
				 * with the frame (its shadow map, its cascade count). Held, so a frame outlives its removal. */
				std::shared_ptr< const Component::DirectionalLight > light;
				/** @brief The emitted chromaticity (unit luminance). */
				Base::Math::Vector< 3, float > chromaticity;
				/** @brief The direction the light rays travel, as the light carries it (not normalized here). */
				Base::Math::Vector< 3, float > direction;
				/** @brief The intensity: the illuminance of a directional light, in lux. */
				float intensity{0.0F};
				/** @brief Whether the light was enabled. A disabled main light lights nothing (it keeps its last
				 * intensity and colour: a celestial clock switches its sun off at sunset). */
				bool enabled{false};
				/** @brief Whether the light holds a shadow map and its shadows were switched off
				 * (AbstractLightEmitter::enableShadowCasting()). False for a light built without a map: its contact shadows are drawn. */
				bool shadowsOff{false};
			};

			/**
			 * @brief Publishes the main directional light into a render state slot [LOGIC THREAD].
			 * @note Called by Scene::publishStateForRendering() AFTER the entities published theirs: the record is the
			 * light's own published emission and enabled state of that slot. Takes the set's lock.
			 * @param writeStateIndex The slot the logic thread writes.
			 */
			void publishStateForRendering (uint32_t writeStateIndex) noexcept;

			/**
			 * @brief Returns the main directional light the frame was published with [RENDER THREAD].
			 * @note THE source of every effect that needs "the sun": which light it is, whether it is on, its
			 * direction, colour and intensity all belong to the frame's slot, like the rest of the frame.
			 * @pre readStateIndex < RenderStateSlotCount.
			 * @param readStateIndex The render state slot latched by the frame.
			 * @return const PublishedMainLight &
			 */
			[[nodiscard]]
			const PublishedMainLight &
			publishedMainLight (uint32_t readStateIndex) const noexcept
			{
				return *std::next(m_publishedMainLights.begin(), readStateIndex);
			}

			/**
			 * @brief Returns whether a point or spot light of the set declares a visible source
			 * (AbstractLightEmitter::setVisibleSourceArea()): the scene then needs the light glints
			 * (Graphics::Effects::Lighting::LightGlints, filed by PostProcessStack::syncSceneEffects()).
			 * @note ⚠️ RENDER THREAD: it reads the PUBLISHED areas of a render state slot. Takes the set's lock.
			 * @param readStateIndex The render state slot latched by the frame.
			 * @return bool
			 */
			[[nodiscard]]
			bool hasVisibleSource (uint32_t readStateIndex) const noexcept;

			/**
			 * @brief Returns the line light list.
			 * @return const std::set< std::shared_ptr< Component::LineLight >, Component::LinkOrder > &
			 */
			[[nodiscard]]
			const std::set< std::shared_ptr< Component::LineLight >, Component::LinkOrder > &
			lineLights () const noexcept EMEN_REQUIRES(m_lightsAccess)
			{
				return m_lineLights;
			}

			/**
			 * @brief Returns the main directional light of the scene, as it is NOW [LOGIC THREAD].
			 * @warning Can be nullptr.
			 * @warning ⚠️ Never from the render thread: which light is the main one, and everything it answers, is the
			 * live state the logic thread is changing. A frame reads publishedMainLight().
			 * @return std::shared_ptr< Component::DirectionalLight >
			 */
			[[nodiscard]]
			std::shared_ptr< Component::DirectionalLight >
			mainDirectionalLight () const noexcept
			{
				const Base::MutexLock lock{m_lightsAccess};

				return m_mainDirectionalLight.lock();
			}

			/**
			 * @brief Returns the percentage of each light color to use for ambient light calculation.
			 * @return float
			 */
			[[nodiscard]]
			float
			lightPercentToAmbient () const noexcept
			{
				return m_lightPercentToAmbient;
			}

			/**
			 * @brief Returns whether we check the distance between the light radius and the camera to add or not the ambient component.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			useLightDistance () const noexcept
			{
				return m_useLightDistance;
			}

			/**
			 * @brief Removes all lights.
			 */
			void removeAllLights () noexcept;

			/**
			 * @brief Destroys the hardware of the lights retired long enough ago, and advances the render frame counter.
			 *
			 * remove() does not destroy a light: it RETIRES it, stamped with the current render frame,
			 * because the render thread iterates a snapshot of the light set and the frames that took
			 * that snapshot may still be recorded or executing on the GPU. This method runs on the
			 * RENDER thread, behind the in-flight fence (Scene::beginRenderFrame()), and destroys the
			 * lights whose stamp is more than @p framesInFlight frames old — the fence just waited
			 * proves every command buffer that could reference them has completed.
			 *
			 * ⚠️ It also closes a defect older than the snapshot: destroyFromHardware() used to run
			 * synchronously on the LOGIC thread from remove(), resetting a shadow descriptor set and
			 * freeing a shared UBO element that frames in flight were still reading.
			 *
			 * @param scene A reference to the scene, for the hardware teardown.
			 * @param framesInFlight The renderer's frames-in-flight count.
			 */
			void destroyRetiredLights (Scene & scene, uint32_t framesInFlight) noexcept;

			/**
			 * @brief Uploads every light's PUBLISHED uniform block to the GPU, and fills the RT light SSBO of @p frameIndex
			 * from the same published state (the frames still in flight read their own SSBO).
			 * @note Beyond MaxRTLights, the RT SSBO keeps the directional lights and the punctual and line-segment lights
			 * CLOSEST to the view position, by max(0, distance - reach) (an unbounded light ranks by its distance). No
			 * frustum test: the rays leave the screen. A stopgap for many lights — light sampling (light BVH, ReSTIR) is
			 * the real answer (engine docs/todo/rt-many-lights-sampling.md).
			 * @param readStateIndex The render state-valid index to read data.
			 * @param frameIndex The frame-in-flight region to write.
			 * @param viewPosition The main camera's world position, or nothing (no ranking: the sets' order, as before).
			 * @return bool
			 */
			[[nodiscard]]
			bool updateVideoMemory (uint32_t readStateIndex, uint32_t frameIndex, const std::optional< Base::Math::Vector< 3, float > > & viewPosition) const noexcept;

			/**
			 * @brief Returns the RT light SSBO of a frame in flight, for its RT descriptor set.
			 * @note One SSBO per frame in flight: updateVideoMemory() writes the recorded frame's while the submitted
			 * frames still read theirs. Returns nullptr when it was not created (lighting disabled or not initialized) or
			 * when @p frameIndex is beyond the frames in flight.
			 * @param frameIndex The frame-in-flight index (Renderer::currentFrameIndex()).
			 * @return Vulkan::ShaderStorageBufferObject *
			 */
			[[nodiscard]]
			Vulkan::ShaderStorageBufferObject *
			RTLightBuffer (uint32_t frameIndex) const noexcept
			{
				if ( frameIndex >= m_RTLightSSBOs.size() )
				{
					return nullptr;
				}

				return m_RTLightSSBOs[frameIndex].get();
			}

			/**
			 * @brief Returns the number of lights the last updateVideoMemory() wrote, in the SSBO of the frame it recorded.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			RTLightCount () const noexcept
			{
				return m_RTLightCount;
			}

			/**
			 * @brief Returns the descriptor set layout for a light (UBO only, no shadow map).
			 * @param layoutManager A reference to the layout manager.
			 * @return std::shared_ptr< Vulkan::DescriptorSetLayout >
			 */
			[[nodiscard]]
			static std::shared_ptr< Vulkan::DescriptorSetLayout > getDescriptorSetLayout (Vulkan::LayoutManager & layoutManager) noexcept;

			/**
			 * @brief Returns the descriptor set layout for a light with shadow map (UBO + shadow sampler).
			 * @param layoutManager A reference to the layout manager.
			 * @return std::shared_ptr< Vulkan::DescriptorSetLayout >
			 */
			[[nodiscard]]
			static std::shared_ptr< Vulkan::DescriptorSetLayout > getDescriptorSetLayoutWithShadow (Vulkan::LayoutManager & layoutManager) noexcept;

		private:

			/**
			 * @brief Returns the ambient's emission: its chromaticity × its illuminance, per channel.
			 * @return Base::Math::Vector< 3, float >
			 */
			[[nodiscard]]
			Base::Math::Vector< 3, float >
			ambientEmission () const noexcept
			{
				return m_ambientEmissionChromaticity * m_ambientLightIntensity;
			}

			/**
			 * @brief Counts a temporal discontinuity when the ambient's emission stepped from before
			 * (AbstractLightEmitter::emissionStepped()).
			 * @param before The ambient's emission before the change.
			 */
			void noteAmbientStep (const Base::Math::Vector< 3, float > & before) noexcept;

			/** @brief Counts one temporal discontinuity (a light added or removed, the ambient stepped). Any thread. */
			void
			raiseTemporalDiscontinuity () noexcept
			{
				m_temporalDiscontinuityEvents.fetch_add(1, std::memory_order_relaxed);
			}

			/** @brief A punctual or line-segment entry competing for the RT SSBO. */
			struct RTLightCandidate
			{
				/** @brief The entry, written as it will be uploaded. */
				GPULightData data{};
				/** @brief max(0, distance to the view position - reach), the distance for an unbounded light, 0 without a view position. */
				float rank{0.0F};
				/** @brief The position in the sets' walk: the tie-break and the upload order. */
				uint32_t order{0};
			};

			/**
			 * @brief Creates the descriptor set for a light within the shared uniform buffer object.
			 * @param renderer A reference to the graphics renderer.
			 * @param uniformBufferObject A reference to the uniform buffer object.
			 * @return std::unique_ptr< Vulkan::DescriptorSet >
			 */
			[[nodiscard]]
			static std::unique_ptr< Vulkan::DescriptorSet > createDescriptorSet (Graphics::Renderer & renderer, const Vulkan::UniformBufferObject & uniformBufferObject) noexcept;

			/**
			 * @brief Creates the descriptor set of a LINE light within the shared uniform buffer object: the same unified
			 * layout, the LTC tables (Graphics::LTCTexture) at binding 1 instead of the dummy shadow map.
			 * @param renderer A reference to the graphics renderer.
			 * @param uniformBufferObject A reference to the uniform buffer object.
			 * @return std::unique_ptr< Vulkan::DescriptorSet >
			 */
			[[nodiscard]]
			static std::unique_ptr< Vulkan::DescriptorSet > createLineLightDescriptorSet (Graphics::Renderer & renderer, const Vulkan::UniformBufferObject & uniformBufferObject) noexcept;

			/**
			 * @brief STL streams printable object.
			 * @param out A reference to the stream output.
			 * @param obj A reference to the object to print.
			 * @return std::ostream &
			 */
			friend EMEN_API std::ostream & operator<< (std::ostream & out, const LightSet & obj);

			/** @brief The lights initialize() refused (no hardware for them): taken out of the sets under the lock, their
			 * removal notified after it. */
			struct RefusedLights
			{
				std::vector< std::shared_ptr< Component::DirectionalLight > > directional;
				std::vector< std::shared_ptr< Component::PointLight > > point;
				std::vector< std::shared_ptr< Component::SpotLight > > spot;
				std::vector< std::shared_ptr< Component::LineLight > > line;
			};

			/**
			 * @brief The locked part of initialize(): creates the light buffers, then every light already added on the
			 * hardware. A light that cannot be created (its shared uniform buffer full) is REFUSED ALONE — taken out of the
			 * sets, reported, the scene goes on without it — exactly what add() does with a light added after the
			 * initialization.
			 * @param scene A reference to the scene.
			 * @param refused A reference to the refused lights (out), notified by initialize() after the lock.
			 * @return bool False when a buffer itself cannot be created.
			 */
			[[nodiscard]]
			bool createOnHardware (Scene & scene, RefusedLights & refused) noexcept;

			/**
			 * @brief Retires a light removed from the sets until destroyRetiredLights() proves it unreferenced.
			 * @param light A smart pointer to the light.
			 */
			void retireLight (const std::shared_ptr< Component::AbstractLightEmitter > & light) noexcept;

			/* NOTE: Ordered by the emitter (Component::LinkOrder: the entity's creation number, then the component's link
			 * ordinal), never by address: every walk of these sets (the light buffers, the MaxLights / MaxRTLights selection at an
			 * equal rank, the main directional light) is the same on every run and OS (owner decision 2026-12-20). */
			std::set< std::shared_ptr< Component::AbstractLightEmitter >, Component::LinkOrder > m_lights EMEN_GUARDED_BY(m_lightsAccess);
			std::set< std::shared_ptr< Component::DirectionalLight >, Component::LinkOrder > m_directionalLights EMEN_GUARDED_BY(m_lightsAccess);
			std::set< std::shared_ptr< Component::PointLight >, Component::LinkOrder > m_pointLights EMEN_GUARDED_BY(m_lightsAccess);
			std::set< std::shared_ptr< Component::SpotLight >, Component::LinkOrder > m_spotLights EMEN_GUARDED_BY(m_lightsAccess);
			std::set< std::shared_ptr< Component::LineLight >, Component::LinkOrder > m_lineLights EMEN_GUARDED_BY(m_lightsAccess);
			std::weak_ptr< Component::DirectionalLight > m_mainDirectionalLight EMEN_GUARDED_BY(m_lightsAccess);
			/** @brief The main directional light per render state slot: written by publishStateForRendering() (logic
			 * thread, the slot it owns), read by publishedMainLight() (render thread, the slot the frame latched). */
			std::array< PublishedMainLight, RenderStateSlotCount > m_publishedMainLights{};
			std::shared_ptr< Graphics::SharedUniformBuffer > m_directionalLightUBO;
			std::shared_ptr< Graphics::SharedUniformBuffer > m_pointLightUBO;
			std::shared_ptr< Graphics::SharedUniformBuffer > m_spotLightUBO;
			std::shared_ptr< Graphics::SharedUniformBuffer > m_lineLightUBO;
			/** @brief The RT light SSBOs, one per frame in flight (created by initialize(), written by updateVideoMemory()
			 * on the render thread for the frame it records). */
			std::vector< std::unique_ptr< Vulkan::ShaderStorageBufferObject > > m_RTLightSSBOs;
			mutable uint32_t m_RTLightCount{0};
			/** @brief The punctual and line-segment entries competing for the RT SSBO (updateVideoMemory(), render thread,
			 * guarded by m_lightsAccess, capacity kept across frames). */
			mutable std::vector< RTLightCandidate > m_RTLightCandidates;
			mutable Base::Mutex m_lightsAccess;
			/** @brief Lights removed from the sets, each stamped with the render frame counter at removal. Guarded by m_lightsAccess. */
			std::vector< std::pair< std::shared_ptr< Component::AbstractLightEmitter >, uint64_t > > m_retiredLights;
			/** @brief Render frames drained so far (destroyRetiredLights() calls). Guarded by m_lightsAccess. */
			uint64_t m_renderFrameCounter{0};
			Base::PixelFactory::Color< float > m_ambientLightColor{Base::PixelFactory::Black};
			/** @brief m_ambientLightColor scaled to unit luminance; black gives zero. */
			Base::Math::Vector< 3, float > m_ambientEmissionChromaticity{0.0F, 0.0F, 0.0F};
			float m_ambientLightIntensity{DefaultAmbientLightIntensity};
			float m_lightPercentToAmbient{DefaultLightPercentToAmbient};
			/** @brief temporalDiscontinuityEvents(): bumped from any thread (additions, removals, the ambient). */
			std::atomic_uint64_t m_temporalDiscontinuityEvents{0};
			/** @brief enable() / isEnabled(): set by the logic thread (the background's lighting) or the main thread (the
			 * console), read by the rendering thread at every frame and in the shader generation: atomic, relaxed (a
			 * switch on its own). */
			std::atomic< bool > m_enabled{false};
			bool m_initialized{false};
			bool m_createAmbientFromLights{false};
			bool m_useLightDistance{false};
	};

	/**
	 * @brief Stringifies the object.
	 * @param obj A reference to the object to print.
	 * @return std::string
	 */
	EMEN_API std::string to_string (const LightSet & obj) noexcept;
}
