/*
 * src/Scenes/Component/AbstractLightEmitter.hpp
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
#include "Constants.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <memory>
#include <string>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"
#include "Scenes/AVConsole/AbstractVirtualDevice.hpp"
#include "ObserverTrait.hpp"

/* Local inclusions for usages. */
#include "Math/CartesianFrame.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/Color.hpp"
#include "Scenes/AVConsole/Types.hpp"
#include "ScopedRegistration.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Vulkan
	{
		class DescriptorSet;
		class TextureInterface;
	}

	namespace Graphics
	{
		class SharedUniformBuffer;

		namespace Material
		{
			class StandardResource;
		}

		namespace RenderTarget
		{
			class Abstract;
		}
	}

	namespace Scenes
	{
		class AbstractEntity;
		class BindlessTextureSet;
		class Scene;
	}

	namespace Saphir::Declaration
	{
		class UniformBlock;
	}
}

namespace EmEn::Scenes::Component
{
	/**
	 * @brief Base class of light emitters.
	 * @extends EmEn::Scenes::Component::Abstract The base class for each entity component.
	 * @extends EmEn::Scenes::AVConsole::AbstractVirtualDevice This can act as a virtual video device.
	 * @extends EmEn::Base::ObserverTrait Observes color projection textures for async loading completion.
	 */
	class EMEN_API AbstractLightEmitter : public Abstract, public AVConsole::AbstractVirtualDevice, public Base::ObserverTrait
	{
		public:

			static constexpr auto TracerTag{"LightEmitter"};

			/** @brief Sentinel value indicating no bindless color projection texture is registered. */
			static constexpr uint32_t NoColorProjectionTexture{UINT32_MAX};

			/** @brief Animatable Interface key. */
			enum AnimationID : uint8_t
			{
				EmittingState,
				Color,
				Intensity,
				Radius,
				InnerAngle,
				OuterAngle
			};

			/* Default variables. */
			static constexpr auto DefaultColor{Base::PixelFactory::White};
			static constexpr auto DefaultIntensity{1.0F};
			/* ⚠️ A NULL RADIUS MEANS UNBOUNDED REACH, on the CPU as on the GPU: the shader gates
			 * its distance attenuation on `if ( lightRadius > 0.0 )`, and `touch()` answers true
			 * without testing. The two MUST keep saying the same thing — while `touch()` still
			 * built a sphere from it, a zero radius made an invalid sphere, `isColliding()`
			 * refused it outright, and the light was culled from every draw in the scene while
			 * the shader stood ready to light it. See `SpotLight::touch()`. */
			static constexpr auto DefaultRadius{0.0F};
			static constexpr auto DefaultInnerAngle{30.0F};
			static constexpr auto DefaultOuterAngle{45.0F};

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			AbstractLightEmitter (const AbstractLightEmitter & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			AbstractLightEmitter (AbstractLightEmitter && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return AbstractLightEmitter &
			 */
			AbstractLightEmitter & operator= (const AbstractLightEmitter & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return AbstractLightEmitter &
			 */
			AbstractLightEmitter & operator= (AbstractLightEmitter && copy) noexcept = delete;

			/**
			 * @brief Destructs the abstract light emitter.
			 */
			~AbstractLightEmitter () override = default;

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::videoType() */
			[[nodiscard]]
			AVConsole::VideoType
			videoType () const noexcept override
			{
				return AVConsole::VideoType::Light;
			}

			/**
			 * @brief Sets the state of the light.
			 * @param state The state.
			 */
			void enable (bool state) noexcept;

			/**
			 * @brief Toggles the state of the light.
			 * @return bool
			 */
			bool toggle () noexcept;

			/**
			 * @brief Returns whether the light is emitting.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isEnabled () const noexcept
			{
				return this->isFlagEnabled(Enabled);
			}

			/**
			 * @brief Sets the light colour: a CHROMATICITY, the intensity stays the photometric quantity.
			 * @note ⚠️⚠️ Owner decision (2026-09-25): what reaches the GPU is the colour scaled to UNIT Rec.709
			 * luminance (Color::unitLuminanceChromaticity(), components RAW, no sRGB decode — like every colour
			 * constant of the engine), so intensity × chromaticity delivers exactly the lux or candela set with
			 * setIntensity(), whatever the hue. Until then the colour multiplied the intensity as is, and a tinted light
			 * emitted Y(colour) of its number (an orange (255, 140, 40) 38 % less than white). A colour no longer DIMS a
			 * light: dim through setIntensity(). Only black (zero luminance) keeps meaning "emits nothing".
			 * @param color A reference to a color.
			 */
			void setColor (const Base::PixelFactory::Color< float > & color) noexcept;

			/**
			 * @brief Sets the PHOTOMETRIC intensity of the light, in the unit its type is measured in.
			 * @note This is the GPU-facing quantity: ILLUMINANCE in lux for a directional light
			 * (the distance is constant, so an illuminance is the natural description), LUMINOUS
			 * INTENSITY in candela for a point or spot light. Prefer the per-type helpers, which
			 * take the unit content is actually authored in — `DirectionalLight::setIlluminance()`
			 * (lux) and `PointLight`/`SpotLight::setLuminousPower()` (lumens, as a bulb is sold) —
			 * and convert through `Graphics::Photometry`.
			 * @note A point or spot light falls off as a windowed inverse square (one helper for every lane,
			 * `Graphics/Effects/Shared/LightFalloffGLSL.hpp`), so a candela is absolute: `I / d²` lux at `d`.
			 * @param intensity The photometric intensity (lux for directional, candela otherwise).
			 */
			void setIntensity (float intensity) noexcept;

			/**
			 * @brief Links a material whose EMISSION follows this light: the visible panel, bulb or tube of a lamp.
			 * @note From now on its emissive strength is `emissiveStrength × intensity() / I₀` (I₀ = the intensity at this
			 * call) after every intensity change — an Intensity animation (Animations::LampFlicker), the console,
			 * setLuminousPower() — and 0 while the light is disabled. ONE driver for both, so they never desynchronise
			 * (two animations would: AnimatableInterface advances them independently). Owner decision 2026-10-06.
			 * Written through StandardResource::setEmissiveStrengthValue(), the material's dynamic path (flushed to the
			 * GPU on the next frame). One material per light: a material shared by several lights follows the last one.
			 * It also declares the material the visible FACE of this light (StandardResource::setLightFace()): its
			 * emission is this light's, so the indirect diffuse never re-emits it (graphics doc 13-12 § 42).
			 * @pre The material is LOADED (its factory has run: getOrCreateResourceSync()), so no loading thread writes
			 * its properties concurrently.
			 * @param material A reference to the material smart pointer.
			 * @param emissiveStrength The emissive strength (nits) the material shows at the CURRENT intensity, finite, >= 0.
			 * @return bool False (traced) on a null material, a refused strength, or a current intensity <= 0 (no ratio).
			 */
			[[nodiscard]]
			bool linkEmissiveMaterial (const std::shared_ptr< Graphics::Material::StandardResource > & material, float emissiveStrength) noexcept;

			/**
			 * @brief Stops driving the linked material (it keeps its last emissive strength and stays a light face —
			 * StandardResource::setLightFace(false) makes it a free emitter).
			 */
			void unlinkEmissiveMaterial () noexcept;

			/**
			 * @brief Returns the colour as it was authored (setColor()).
			 * @note ⚠️ NOT GPU-facing: traces, serialisation, UI. Every photometric consumer reads
			 * emissionChromaticity(). The former `color()` was removed on purpose so the compiler lists them all.
			 * @return const Base::PixelFactory::Color< float > &
			 */
			[[nodiscard]]
			const Base::PixelFactory::Color< float > &
			authoredColor () const noexcept
			{
				return m_color;
			}

			/**
			 * @brief Returns the emitted chromaticity: the colour scaled to unit Rec.709 luminance.
			 * @note Multiply by intensity() for the emitted photometric quantity. A channel may exceed 1 (pure blue:
			 * 13.85): carry it as floats, never through a clamping Color< float >.
			 * @return const Base::Math::Vector< 3, float > &
			 */
			[[nodiscard]]
			const Base::Math::Vector< 3, float > &
			emissionChromaticity () const noexcept
			{
				return m_emissionChromaticity;
			}

			/**
			 * @brief Returns the light photometric intensity.
			 * @note Lux for a directional light, candela for a point or spot light. See
			 * setIntensity() for the unit contract and its current limit.
			 * @return float
			 */
			[[nodiscard]]
			float
			intensity () const noexcept
			{
				return m_intensity;
			}

			/**
			 * @brief Element count of the LARGEST light uniform block (the directional one).
			 * @note Equal to DirectionalLight::BufferSize (a static_assert there), and to the block the shaders declare
			 * (LightSet::initialize() checks it).
			 */
			static constexpr auto MaxUniformBlockElementCount{148UL};

			/**
			 * @brief Upper bound on frame-in-flight regions a light UBO can be split into.
			 * @note The real count is the swap-chain image count; this only sizes the per-region
			 * bookkeeping.
			 */
			static constexpr auto MaxFrameRegionCount{8UL};

			/**
			 * @brief Uploads the PUBLISHED uniform block to the shared UBO.
			 * @note ⚠️ Reads the render state slot, never the logic-side block. Before Aug 2026 this
			 * uploaded the live logic block straight from the render thread, so a light that moves
			 * (a carried torch, a lamp on a vehicle, an animated sun, or any CSM light — refit to the
			 * camera every tick by construction) had its SAMPLING matrix one tick ahead of the map it
			 * addresses. On screen: a straight-edged bite out of a spot's lit pool, moving frame to
			 * frame. See docs/shadow-mapping.md § Temporal coherence.
			 * @param readStateIndex The render state-valid index to read data.
			 * @param frameIndex The frame-in-flight region of the shared UBO to write.
			 * @return bool
			 */
			bool updateVideoMemory (uint32_t readStateIndex, uint32_t frameIndex) noexcept;

			/** @copydoc EmEn::Scenes::Component::Abstract::publishStateForRendering(uint32_t) */
			void publishStateForRendering (uint32_t writeStateIndex) noexcept override;

			/**
			 * @brief The logic cycle of EVERY light, final: a colour projection texture that finished loading is registered
			 * (a light that is off registers it too), then an ENABLED light runs its animations and its own step
			 * (onProcessLightLogics()).
			 * @note LOGIC thread. What the light family has in common lives here: a light type does not override it, it
			 * implements onProcessLightLogics() when it has a step of its own.
			 * @param scene A reference to the scene.
			 */
			void processLogics (const Scene & scene) noexcept final;

			/** @brief The factor of an emission step that is a temporal discontinuity (owner decision 2026-11-02). */
			static constexpr float TemporalDiscontinuityRatio{2.0F};

			/** @brief The share of the brighter emission below which a channel's step does not count (its noise). */
			static constexpr float TemporalDiscontinuityFloor{0.01F};

			/**
			 * @brief Returns whether two RGB emissions (lux or candela per channel) differ by a temporal discontinuity:
			 * a channel above TemporalDiscontinuityFloor of the brighter of both steps by at least
			 * TemporalDiscontinuityRatio, either way. Per channel, so a colour switched at the same luminance (a traffic
			 * signal) counts; switching on or off counts; a non-finite value never does.
			 * @param before The emission at the previous check.
			 * @param now The emission now.
			 * @return bool
			 */
			[[nodiscard]]
			static bool emissionStepped (const Base::Math::Vector< 3, float > & before, const Base::Math::Vector< 3, float > & now) noexcept;

			/**
			 * @brief Returns whether the light's emission (its chromaticity × intensity, 0 while disabled) stepped since the
			 * previous call (emissionStepped()), and remembers the emission for the next one. The first call only
			 * remembers it (the light's addition is the scene's discontinuity already).
			 * @note LOGIC THREAD, once per publication: LightSet::takeEmissionSteps() (graphics doc
			 * 13-12 § 43).
			 * @return bool
			 */
			[[nodiscard]]
			bool takeEmissionStep () noexcept;

			/**
			 * @brief Fills EVERY render state slot and uploads one, at creation time.
			 * @note ⚠️ Creation happens outside the publish/render cadence, so without this the
			 * shared UBO would hold uninitialised bytes until the first logic tick published and the
			 * first frame uploaded — a window the engine has already paid for once, as a CSM light
			 * whose only upload ever performed was the one from createOnHardware() with an all-zero
			 * buffer (black colour, zero intensity, null matrices).
			 * @return bool
			 */
			bool primeVideoMemory () noexcept;

			/**
			 * @brief Enables the shadow casting (Unreal Engine: `Cast Shadows`, Unity: `Light.shadows`).
			 * @note The shadow map must have been requested at light creation. Switched off, the light is drawn without any shadow, the
			 * contact shadows of a main light included, and its map is drawn once more, empty, then left alone (RenderTarget::Abstract::setKeptEmpty()).
			 * Logic thread: the render reads the published state (publishedShadowCasting()).
			 * @param state The state.
			 * @return bool False when the light was built without a shadow map.
			 */
			[[nodiscard]]
			bool enableShadowCasting (bool state) noexcept;

			/**
			 * @brief Renders the shadow map ONCE instead of every frame. Off by default.
			 * @note For a light that never moves, among casters that never move (owner, 2026-10-05: basic-scenery's
			 * Bulb). ⚠️ The map is not followed any more: an animated caster keeps the shadow of the pose it had when
			 * the map was rendered, and a moved light keeps its first map — refreshShadowMap() renders it again.
			 * Refused for a map that follows the view (a cascaded directional map), which a single render cannot
			 * cover. The state is kept when set before the light is created on the GPU.
			 * @param state True to render the map once.
			 * @return bool False when refused.
			 */
			bool setShadowMapRenderedOnce (bool state) noexcept;

			/**
			 * @brief Returns whether the shadow map is rendered once instead of every frame.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isShadowMapRenderedOnce () const noexcept
			{
				return this->isFlagEnabled(ShadowMapRenderedOnce);
			}

			/**
			 * @brief Renders a shadow map rendered once again, on the next frame (a no-op on a continuous one).
			 */
			void refreshShadowMap () const noexcept;

			/**
			 * @brief Returns whether the shadow casting is enabled.
			 * @note The shadow map must have been requested at light creation. The LIVE state, for the logic thread: a frame reads
			 * publishedShadowCasting().
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isShadowCastingEnabled () const noexcept
			{
				if ( this->shadowMapResolution() == 0 )
				{
					return false;
				}

				return this->isFlagEnabled(ShadowMapEnabled);
			}

			/**
			 * @brief Returns the shadow map resolution.
			 * @note If 0 is returned, there is no shadow map for this light.
			 * @return size_t
			 */
			[[nodiscard]]
			uint32_t
			shadowMapResolution () const noexcept
			{
				return m_shadowMapResolution;
			}

			/**
			 * @brief Returns whether the light is created on the GPU.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isCreated () const noexcept
			{
				return m_sharedUniformBuffer != nullptr;
			}

			/**
			 * @brief Returns the light position in the UBO.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			UBOIndex () const noexcept
			{
				return m_sharedUBOIndex;
			}

			/**
			 * @brief Returns the light alignment in the UBO.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t UBOAlignment () const noexcept;

			/**
			 * @brief Returns the light offset in bytes in the UBO.
			 * @note This is the same as UBOIndex() * UBOAlignment().
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t UBOOffset () const noexcept;

			/**
			 * @brief Returns the light descriptor set.
			 * @param useShadowMap Whether to return the shadow-enabled descriptor set.
			 * @return const Vulkan::DescriptorSet *
			 */
			[[nodiscard]]
			virtual const Vulkan::DescriptorSet * descriptorSet (bool useShadowMap) const noexcept;

			/**
			 * @brief Returns whether this light has a shadow-enabled descriptor set.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			hasShadowDescriptorSet () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether an absolute position is within the light radius.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool touch (const Base::Math::Vector< 3, float > & position) const noexcept = 0;

			/**
			 * @brief Returns whether the light reaches a world bounding sphere, read from the PUBLISHED state.
			 * @note ⚠️ This is the RENDER-THREAD overload, used for the per-instance light culling.
			 * It reads the light position from the published uniform block of the slot the frame
			 * latched — never from the parent entity. The render thread iterates a SNAPSHOT of the
			 * light set, and a light can outlive its entity there: LightSet::remove() retires a
			 * light instead of destroying it, so the frames that snapshotted it stay valid, while
			 * the entity that carried it may already be gone. Reading the parent from here was a
			 * pure-virtual call on a destroyed node, measured on game-logic the moment a barrel
			 * exploded.
			 * @param target A reference to the target world bounding sphere.
			 * @param readStateIndex The render state slot latched by the frame.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool touch (const Base::Math::Space3D::Sphere< float > & target, uint32_t readStateIndex) const noexcept = 0;

			/**
			 * @brief Creates the light on the GPU with the shadow map if requested.
			 * @param scene A reference to the scene.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool createOnHardware (Scene & scene) noexcept = 0;

			/**
			 * @brief Removes the light from the GPU.
			 * @param scene A reference to the scene.
			 */
			virtual void destroyFromHardware (Scene & scene) noexcept = 0;

			/**
			 * @brief Gives access to the light shadow map.
			 * @return std::shared_ptr< Graphics::RenderTarget::Abstract >
			 */
			[[nodiscard]]
			virtual std::shared_ptr< Graphics::RenderTarget::Abstract > shadowMap () const noexcept = 0;

			/**
			 * @brief Returns the uniform block explaining how the light works.
			 * @param set The set index.
			 * @param binding The binding point in the set.
			 * @param useShadow States the use of a shadow map.
			 * @param useColorProjection States the use of a color projection texture.
			 * @return Saphir::Declaration::UniformBlock
			 */
			[[nodiscard]]
			virtual Saphir::Declaration::UniformBlock getUniformBlock (uint32_t set, uint32_t binding, bool useShadow, bool useColorProjection) const noexcept = 0;

			/**
			 * @brief Sets the PCF (Percentage-Closer Filtering) radius for soft shadow edges.
			 * @param radius The filter radius in normalized texture coordinates.
			 */
			virtual void setPCFRadius (float radius) noexcept = 0;

			/**
			 * @brief Returns the PCF radius.
			 * @return float
			 */
			[[nodiscard]]
			virtual float PCFRadius () const noexcept = 0;

			/**
			 * @brief Sets the shadow bias to prevent shadow acne.
			 * @param bias The shadow bias value.
			 */
			virtual void setShadowBias (float bias) noexcept = 0;

			/**
			 * @brief Returns the shadow bias.
			 * @return float
			 */
			[[nodiscard]]
			virtual float shadowBias () const noexcept = 0;

			/**
			 * @brief Sets a color projection texture for this light, or takes it away.
			 * @note At any moment of its life: the texture it replaces gives its bindless slot back, and the render follows at the
			 * next published state.
			 * @param texture A shared pointer to the texture interface (2D for spot/directional, cubemap for point); nullptr for a
			 * light which projects nothing.
			 */
			void setColorProjectionTexture (const std::shared_ptr< Vulkan::TextureInterface > & texture) noexcept;

			/**
			 * @brief Returns the color projection texture.
			 * @return std::shared_ptr< Vulkan::TextureInterface >
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::TextureInterface >
			colorProjectionTexture () const noexcept
			{
				return m_colorProjectionTexture;
			}

			/**
			 * @brief Returns whether this light has a color projection texture assigned. Logic thread; the render reads
			 * publishedColorProjection().
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasColorProjectionTexture () const noexcept
			{
				return m_colorProjectionTexture != nullptr;
			}

			/**
			 * @brief Returns whether the light projected a texture in a render state slot (setColorProjectionTexture()).
			 * @note Render-thread read, like publishedEnabled(): the selection of a pass reads THIS, never
			 * hasColorProjectionTexture(), whose pointer the logic thread writes.
			 * @pre readStateIndex < RenderStateSlotCount.
			 * @param readStateIndex The render state slot latched by the frame.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			publishedColorProjection (uint32_t readStateIndex) const noexcept
			{
				return *std::next(m_publishedColorProjection.begin(), readStateIndex);
			}

			/**
			 * @brief Returns whether the light casted its shadow in a render state slot.
			 * @note Render-thread read, like publishedEnabled(): the choice of a pass reads THIS, never isShadowCastingEnabled().
			 * @pre readStateIndex < RenderStateSlotCount.
			 * @param readStateIndex The render state slot latched by the frame.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			publishedShadowCasting (uint32_t readStateIndex) const noexcept
			{
				return *std::next(m_publishedShadowCasting.begin(), readStateIndex);
			}

			/**
			 * @brief Returns the bindless index for the color projection texture.
			 * @return uint32_t The bindless index, or NoColorProjectionTexture if none.
			 */
			[[nodiscard]]
			uint32_t
			colorProjectionBindlessIndex () const noexcept
			{
				return m_colorProjectionBindlessIndex;
			}

			/**
			 * @brief Returns the frame index for animated color projection textures.
			 * @return uint32_t The frame index, or NoColorProjectionTexture if static or none.
			 */
			[[nodiscard]]
			uint32_t
			colorProjectionFrameIndex () const noexcept
			{
				return m_colorProjectionFrameIndex;
			}

			/**
			 * @brief Sets the color projection boost factor.
			 * @note When boost > 0, the projection formula becomes (1.0 + projectionColor * boost),
			 *	   making bright areas of the texture amplify light intensity. When boost == 0 (default),
			 *	   the original multiplicative behavior is preserved.
			 * @param boost The boost factor.
			 */
			void
			setColorProjectionBoost (float boost) noexcept
			{
				if ( !this->acceptsFinite("setColorProjectionBoost", boost) )
				{
					return;
				}

				m_colorProjectionBoost = std::max(0.0F, boost);
			}

			/**
			 * @brief Returns the color projection boost factor.
			 * @return float
			 */
			[[nodiscard]]
			float
			colorProjectionBoost () const noexcept
			{
				return m_colorProjectionBoost;
			}

			/** @brief Where a light is drawn, as a distance from the camera (setDrawDistance()). */
			struct DrawDistance
			{
				/** @brief Beyond this distance from the camera, in metres, the light is not drawn; 0 for no limit. */
				float distance{0.0F};
				/** @brief Over the last fadeRange metres before it, the light fades out (0: a hard cut). */
				float fadeRange{0.0F};
			};

			/**
			 * @brief Limits where the light is drawn to a distance from the camera of the main target, with a fade before
			 * it (an Unreal Engine light's "Max Draw Distance" and "Max Distance Fade Range").
			 * @note A city at night holds thousands of lamps; one a kilometre away lights a few pixels at most, but costs
			 * a light like any other (owner, 2026-10-28: 5800 street lamps). The distance is measured from the camera to
			 * the light's position, every frame, by the frame's light selection (Graphics::DeferredLightResolve::prepare()):
			 * beyond it the light is skipped by every opaque batch of that target (its invisible set), whatever the
			 * material. The FADE scales the light the deferred resolve shades; the forward passes (a material the resolve
			 * does not shade, a shadowed or projected light) cut it at the distance. Honoured only while the deferred
			 * punctual lights are on (the default); the translucent lists, the cubemaps and the render-to-textures draw
			 * the light at every distance. Logic thread; published with the light's frame state.
			 * @param distance The distance in metres, > 0, or 0 for no limit (the default). A negative or non-finite value
			 * is refused (logged), the previous setting kept.
			 * @param fadeRange The fade's length in metres, from 0 (a hard cut, the default) to the distance. Outside it,
			 * the call is refused (logged).
			 */
			void setDrawDistance (float distance, float fadeRange = 0.0F) noexcept;

			/**
			 * @brief Returns where the light is drawn (setDrawDistance()). Logic thread.
			 * @return DrawDistance
			 */
			[[nodiscard]]
			DrawDistance
			drawDistance () const noexcept
			{
				return m_drawDistance;
			}

			/**
			 * @brief Returns the published draw distance of a render state slot (setDrawDistance()).
			 * @note Render-thread read, the slot latched by the frame: published with publishedBlock().
			 * @pre readStateIndex < RenderStateSlotCount.
			 * @param readStateIndex The render state slot latched by the frame.
			 * @return const DrawDistance &
			 */
			[[nodiscard]]
			const DrawDistance &
			publishedDrawDistance (uint32_t readStateIndex) const noexcept
			{
				return *std::next(m_publishedDrawDistances.begin(), readStateIndex);
			}

			/**
			 * @brief Declares the light's VISIBLE SOURCE — a lamp's lens, a bulb — so that the camera sees it as a point of
			 * light at any distance, without aliasing (Graphics::Effects::Lighting::LightGlints, graphics doc 43).
			 * @note A source smaller than a pixel is drawn by a rasteriser on one frame and missed on the next: a street of
			 * lamp lenses flickers as the camera moves (owner, 2026-10-28). The glint is a footprint of at least 0.7 px
			 * that carries the source's light toward the camera, E = I / d² — the stars' photometry. A SPOT's source is a
			 * flat face looking along the spot's direction (a luminaire's lens): it shows I × cos α, α the angle between
			 * that direction and the camera, nothing from behind; a POINT light's is a sphere of that surface (a bulb),
			 * its full intensity in every direction. The footprint takes the source's projected size when it is larger
			 * than a pixel. Honoured for point and spot lights, while the light is enabled; logic thread, published with
			 * the light's frame state. The light's draw distance (setDrawDistance()) does not apply to its glint.
			 * @param area The source's area in square metres, > 0, or 0 for none (the default). A negative or non-finite
			 * value is refused (logged), the previous one kept.
			 */
			void setVisibleSourceArea (float area) noexcept;

			/**
			 * @brief Returns the area of the light's visible source (setVisibleSourceArea()), 0 for none. Logic thread.
			 * @return float
			 */
			[[nodiscard]]
			float
			visibleSourceArea () const noexcept
			{
				return m_visibleSourceArea;
			}

			/**
			 * @brief Returns the published area of the light's visible source of a render state slot.
			 * @note Render-thread read, the slot latched by the frame: published with publishedBlock().
			 * @pre readStateIndex < RenderStateSlotCount.
			 * @param readStateIndex The render state slot latched by the frame.
			 * @return float
			 */
			[[nodiscard]]
			float
			publishedVisibleSourceArea (uint32_t readStateIndex) const noexcept
			{
				return *std::next(m_publishedVisibleSourceAreas.begin(), readStateIndex);
			}

			/**
			 * @brief Returns whether the light was enabled in a render state slot (enable(), toggle()).
			 * @note Render-thread read, the slot latched by the frame: published with publishedBlock(). Every render-side
			 * selection reads THIS, never isEnabled(): the live flag changes on the logic or main thread (a time-of-day
			 * jump, CelestialClock::apply()) a frame before the sky and the rest of the frame's state follow, and that
			 * frame carries no temporal-discontinuity mark (graphics doc 13-12 § 43).
			 * @pre readStateIndex < RenderStateSlotCount.
			 * @param readStateIndex The render state slot latched by the frame.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			publishedEnabled (uint32_t readStateIndex) const noexcept
			{
				return *std::next(m_publishedEnabled.begin(), readStateIndex);
			}

			/**
			 * @brief Returns whether this light type uses a cubemap for color projection.
			 * @note Override in PointLight to return true.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			usesCubemapColorProjection () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns the published uniform block of a render state slot.
			 * @note Render-thread read; the slot must be the one latched by the frame. This is the
			 * ONLY light state the render thread may read for a geometric decision — the logic-side
			 * members (`m_buffer`, the parent entity) belong to the logic thread.
			 * @param readStateIndex The render state slot latched by the frame.
			 * @return const std::array< float, MaxUniformBlockElementCount > &
			 */
			[[nodiscard]]
			const std::array< float, MaxUniformBlockElementCount > &
			publishedBlock (uint32_t readStateIndex) const noexcept
			{
				return m_publishedBlocks[readStateIndex];
			}

		protected:

			/**
			 * @brief Constructs an abstract light emitter.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 * @param shadowMapResolution The shadow map resolution. 0 means no shadow casting.
			 */
			AbstractLightEmitter (const std::string & componentName, const AbstractEntity & parentEntity, uint32_t shadowMapResolution) noexcept
				: Abstract{componentName, parentEntity},
				AbstractVirtualDevice{componentName, AVConsole::DeviceType::Video, AVConsole::ConnexionType::Output},
				m_shadowMapResolution{shadowMapResolution}
			{
				this->enableFlag(Enabled);
			}

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::getWorldCoordinates() */
			[[nodiscard]]
			Base::Math::CartesianFrame< float >
			getWorldCoordinates () const noexcept override
			{
				/* FIXME: function name shadowing here !
				 * Maybe there is a simpler inheritance to do. */
				return Abstract::getWorldCoordinates();
			}

			/**
			 * @brief The step of the logic cycle that belongs to ONE light type; nothing by default.
			 * @note LOGIC thread, called by processLogics() for an enabled light, after its animations.
			 * @param scene A reference to the scene.
			 */
			virtual
			void
			onProcessLightLogics ([[maybe_unused]] const Scene & scene) noexcept
			{

			}

			/**
			 * @brief What ONE light type does when its colour projection texture changes; nothing by default.
			 * @note LOGIC thread, called by setColorProjectionTexture(), before the state is published.
			 */
			virtual
			void
			onColorProjectionChanged () noexcept
			{

			}

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::updateDeviceFromCoordinates() */
			void updateDeviceFromCoordinates (const Base::Math::CartesianFrame< float > & worldCoordinates, const Base::Math::Vector< 3, float > & worldVelocity) noexcept final;

			/**
			 * @brief Adds the light to the shared uniform buffer.
			 * @param sharedBufferUniform A reference to the shared uniform buffer smart pointer.
			 * @return bool
			 */
			[[nodiscard]]
			bool addToSharedUniformBuffer (const std::shared_ptr< Graphics::SharedUniformBuffer > & sharedBufferUniform) noexcept;

			/**
			 * @brief Removes the light from the shared uniform buffer.
			 */
			void removeFromSharedUniformBuffer () noexcept;

			/**
			 * @brief Writes the linked material's emissive strength from the current intensity and enabled state.
			 */
			void syncLinkedEmissiveMaterial () const noexcept;

			/**
			 * @brief Declares to update light on the GPU.
			 */
			void requestVideoMemoryUpdate () noexcept;

			/**
			 * @brief Registers the color projection texture in the bindless texture manager.
			 */
			void registerColorProjectionInBindless () noexcept;

			/**
			 * @brief Unregisters the color projection texture from the bindless texture manager and stops observing.
			 * @param useCubemap True for cubemap textures (PointLight), false for 2D textures (Directional/Spot).
			 */
			void unregisterColorProjectionFromBindless (bool useCubemap) noexcept;

			static constexpr auto ShadowMapName{"ShadowMapSampler"};

			BindlessTextureSet * m_bindlessTextureSet{nullptr};
			uint32_t m_colorProjectionFrameIndex{NoColorProjectionTexture};
			bool m_colorProjectionIsCubeArray{false};

		private:

			/** @copydoc EmEn::Scenes::Component::Abstract::onResourceLoaded() */
			void onResourceLoaded () noexcept override;

			/** @copydoc EmEn::Base::ObserverTrait::onNotification() */
			[[nodiscard]]
			bool onNotification (const Base::ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept override;

			/** @copydoc EmEn::Scenes::Component::Abstract::onSuspend() */
			void
			onSuspend () noexcept override
			{

			}

			/** @copydoc EmEn::Scenes::Component::Abstract::onWakeup() */
			void
			onWakeup () noexcept override
			{

			}

			/** @copydoc EmEn::Scenes::AVConsole::AbstractVirtualDevice::onOutputDeviceConnected() */
			void onOutputDeviceConnected (EngineContext & engineContext, AbstractVirtualDevice & targetDevice) noexcept final;

			/**
			 * @brief Creates the shadow descriptor set with the shadow map bound to binding 1.
			 * @param scene A reference to the scene.
			 * @return bool
			 */
			virtual bool createShadowDescriptorSet (Scene & scene) noexcept = 0;

			/**
			 * @brief Returns the field of view or the near value to update projection matrix.
			 * @return float
			 */
			[[nodiscard]]
			virtual float getFovOrNear () const noexcept = 0;

			/**
			 * @brief Returns the distance or the far value to update projection matrix.
			 * @return float
			 */
			[[nodiscard]]
			virtual float getDistanceOrFar () const noexcept = 0;

			/**
			 * @brief Returns the type of projection matrix.
			 * @return float
			 */
			[[nodiscard]]
			virtual bool isOrthographicProjection () const noexcept = 0;

			/**
			 * @brief Writes this light's uniform block into a destination buffer.
			 * @note ⚠️ Runs on the LOGIC thread, during publishStateForRendering() — it must not
			 * touch anything the render thread owns. It replaced onVideoMemoryUpdate(), which wrote
			 * straight into the GPU buffer from the render thread and was the reason a light's data
			 * never went through the two-state contract.
			 * @warning The destination holds MaxUniformBlockElementCount floats; the shared UBO's
			 * block is sized on the LARGEST light layout, so a shorter block simply leaves the tail
			 * untouched.
			 * @param destination Where to write the block.
			 */
			virtual void writeUniformBlock (float * destination) noexcept = 0;

			/**
			 * @brief Event when the light colour changes.
			 * @param chromaticity The emitted chromaticity (unit luminance, see setColor()).
			 */
			virtual void onColorChange (const Base::Math::Vector< 3, float > & chromaticity) noexcept = 0;

			/**
			 * @brief Event when the color intensity changes.
			 * @param intensity The amount.
			 */
			virtual void onIntensityChange (float intensity) noexcept = 0;

			/**
			 * @brief Returns whether the shadow map follows the view (a cascaded directional map): it cannot be rendered once.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			shadowMapFollowsTheView () const noexcept
			{
				return false;
			}

			/**
			 * @brief Hands the light's state to its shadow map: suspended while the light is off,
			 * on demand when rendered once, drawn once without a caster when the light casts no shadow. The setters call it on
			 * every change, enableShadowCasting(true) included, which every light calls once its map exists.
			 */
			void syncShadowMapRendering () const noexcept;

			/* Flag names */
			static constexpr auto Enabled{UnusedFlag + 0UL};
			/* NOTE: VideoMemoryUpdateRequested was retired in Aug 2026 — a single dirty flag cannot
			 * drive N render state slots without leaving one of them stale. See m_logicGeneration. */
			static constexpr auto ShadowMapEnabled{UnusedFlag + 2UL};
			static constexpr auto ShadowMapRenderedOnce{UnusedFlag + 3UL};

			Base::PixelFactory::Color< float > m_color{DefaultColor};
			/** @brief m_color scaled to unit luminance (setColor()); DefaultColor is white, hence (1, 1, 1). */
			Base::Math::Vector< 3, float > m_emissionChromaticity{1.0F, 1.0F, 1.0F};
			float m_intensity{DefaultIntensity};
			uint32_t m_shadowMapResolution{0};
			std::shared_ptr< Graphics::SharedUniformBuffer > m_sharedUniformBuffer;
			/* The seat in m_sharedUniformBuffer: its end frees it (a light destroyed without destroyFromHardware(), e.g.
			 * LightSet::removeAllLights(), no longer leaks it). Declared after the buffer. */
			Base::ScopedRegistration m_sharedUBOSeat;
			/** @brief Published copies of the uniform block, one per render state slot. */
			std::array< std::array< float, MaxUniformBlockElementCount >, RenderStateSlotCount > m_publishedBlocks{};
			/** @brief Published copies of the draw distance, one per render state slot (filled with the blocks). */
			std::array< DrawDistance, RenderStateSlotCount > m_publishedDrawDistances{};
			/** @brief Published copies of the visible source's area, one per render state slot (filled with the blocks). */
			std::array< float, RenderStateSlotCount > m_publishedVisibleSourceAreas{};
			/** @brief Where the light is drawn (setDrawDistance()). Logic thread. */
			DrawDistance m_drawDistance{};
			/** @brief The visible source's area, square metres, 0 for none (setVisibleSourceArea()). Logic thread. */
			float m_visibleSourceArea{0.0F};
			/** @brief The emission at the last takeEmissionStep() (logic thread); m_emissionChecked false before the first. */
			Base::Math::Vector< 3, float > m_checkedEmission{0.0F, 0.0F, 0.0F};
			/** @brief Logic generation each published slot was filled from. */
			std::array< uint32_t, RenderStateSlotCount > m_publishedGeneration{};
			/**
			 * @brief Bumped by requestVideoMemoryUpdate() on the logic thread.
			 * @note ⚠️ A GENERATION, not a boolean. A single dirty flag consumed by the first
			 * publish would leave the OTHER slot holding the previous value for ever — the classic
			 * 1-in-N staleness a naive double-buffering fix manufactures. Each slot compares against
			 * this counter, so each one refreshes the first time it is published after a change.
			 * Starts at 1 so slot generation 0 forces the initial fill.
			 */
			uint32_t m_logicGeneration{1};
			/**
			 * @brief Published generation last uploaded, PER frame-in-flight region.
			 * @note ⚠️ Per region, not global: each region is a distinct piece of GPU memory and
			 * needs its own copy of a change. One shared counter would upload the first region and
			 * leave the others on the previous value.
			 */
			std::array< uint32_t, MaxFrameRegionCount > m_uploadedGeneration{};
			/**
			 * @brief Frame region this light's dynamic offset currently addresses.
			 * @note Set by updateVideoMemory() at frame begin, so UBOOffset() cannot address a
			 * region other than the one this frame actually wrote. Render thread only.
			 */
			uint32_t m_currentFrameRegion{0};
			uint32_t m_sharedUBOIndex{0};
			std::shared_ptr< Vulkan::TextureInterface > m_colorProjectionTexture;
			/** @brief The material whose emission follows this light (linkEmissiveMaterial()), or none. Logic thread. */
			std::shared_ptr< Graphics::Material::StandardResource > m_linkedEmissiveMaterial;
			/** @brief The linked material's emissive strength at m_linkedIntensity. */
			float m_linkedEmissiveStrength{0.0F};
			/** @brief The intensity at the link, > 0. */
			float m_linkedIntensity{0.0F};
			uint32_t m_colorProjectionBindlessIndex{NoColorProjectionTexture};
			float m_colorProjectionBoost{0.0F};
			/** @brief Published copies of the enabled flag, one per render state slot (filled with the blocks). */
			std::array< bool, RenderStateSlotCount > m_publishedEnabled{};
			/** @brief Whether the light projects a texture, one per render state slot (filled with the blocks). */
			std::array< bool, RenderStateSlotCount > m_publishedColorProjection{};
			/** @brief Published copies of the shadow casting flag, one per render state slot (publishedShadowCasting()). */
			std::array< bool, RenderStateSlotCount > m_publishedShadowCasting{};
			/** @brief Whether takeEmissionStep() ran once (m_checkedEmission holds an emission). Logic thread. */
			bool m_emissionChecked{false};
	};
}
