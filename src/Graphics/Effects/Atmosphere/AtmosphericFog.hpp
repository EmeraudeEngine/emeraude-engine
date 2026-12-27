/*
 * src/Graphics/Effects/Atmosphere/AtmosphericFog.hpp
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
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

/* Local inclusions for inheritances. */
#include "Graphics/IndirectPostProcessEffect.hpp"

/* Local inclusions for usages. */
#include "Graphics/EffectSlot.hpp"
#include "Graphics/IntermediateRenderTarget.hpp"
#include "PixelFactory/Color.hpp"
#include "Vulkan/DescriptorSet.hpp"

/* Forward declarations. */
namespace EmEn::Graphics
{
	class Renderer;
}

namespace EmEn::Vulkan
{
	class GraphicsPipeline;
	class PipelineLayout;
}

namespace EmEn::Graphics::Effects::Atmosphere
{
	/**
	 * @brief Analytical atmospheric fog post-processing effect.
	 * @note Reads the depth buffer to reconstruct world-space positions and applies
	 * exponential height fog with directional inscattering (closed-form integral,
	 * single fullscreen pass). Style inspired by UE5 exponential height fog.
	 * @extends EmEn::Graphics::IndirectPostProcessEffect This is a single-pass post-process effect.
	 */
	class EMEN_API AtmosphericFog final : public IndirectPostProcessEffect
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"AtmosphericFogEffect"};

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::slot()
			 * @note The participating medium, applied to the fully lit scene. */
			[[nodiscard]]
			EffectSlot
			slot () const noexcept override
			{
				return EffectSlot::Fog;
			}

			/** @copydoc EmEn::Graphics::PostProcessEffect::label() */
			[[nodiscard]]
			const char *
			label () const noexcept override
			{
				return ClassId;
			}

			/**
			 * @brief The TECHNIQUE knobs of the fog effect.
			 * @note ⚠️ The MEDIUM is no longer here. Density, height falloff, base height, max
			 * distance, chromaticity and luminance moved to Scenes::AtmosphericMedium, owned by
			 * the scene and reached through FrameContext — because a medium is a property of the
			 * WORLD, not of whichever effect integrates it, and keeping it private to one effect
			 * instance is what made it unshareable with the volumetric pass. What remains here is
			 * what belongs to this particular technique.
			 */
			struct EMEN_API Parameters
			{
				/* Henyey-Greenstein-ish inscattering lobe of the sun halo: how tight it is. */
				float inscatterExponent{8.0F};
				/* Gain of that halo over the medium's own luminance. */
				float inscatterIntensity{1.0F};
				/* Whether far-plane fragments are fogged too. ⚠️ Their fog amount saturates (the
				 * fictive ray length is the medium's maxDistance), so enabling this REPLACES the
				 * sky with the fog rather than tinting it. */
				bool skyFogEnabled{false};
			};

			/**
			 * @brief Push constants for the atmospheric fog pass (72 bytes). The camera and the depth reconstruction come
			 * from the chain's view reconstruction (FrameContext::view).
			 */
			struct EMEN_API FogPushConstants
			{
				/* Fog parameters. */
				float fogDensity;
				float fogHeightFalloff;
				float fogBaseHeight;
				float fogMaxDistance;
				float fogColorR;
				float fogColorG;
				float fogColorB;
				/* Directional inscattering. */
				float lightDirX;
				float lightDirY;
				float lightDirZ;
				float inscatterExponent;
				float inscatterColorR;
				float inscatterColorG;
				float inscatterColorB;
				float inscatterIntensity;
				/* Sky fog option (0.0 = off, 1.0 = on). */
				float skyFogEnabled;
				/* 1.0 when the frame holds media to lay (MediaLayer). */
				float mediaEnabled;
				/* 1.0 when the frame keeps the light of the sprites apart (AirGridGLSL). */
				float spritesApart;
			};

			/* The Vulkan spec only guarantees 128 bytes for maxPushConstantsSize, and part of the
			 * AMD/Intel fleet exposes exactly that. A block over the floor makes PipelineLayout::create()
			 * FAIL on those devices, so the effect is never created and its contribution silently
			 * disappears -- invisible on NVIDIA, which exposes 256. That is exactly how RTR was dead on
			 * min-spec until ae61e368. Over the floor, move the block to a per-frame UBO (RTR and
			 * ContactShadows are the ported references), never trim it to squeeze back under.
			 * 72 bytes with the media and the sprites (2026-12-27): 56 bytes of headroom left. */
			static_assert(sizeof(FogPushConstants) <= 128, "Push constant block over the 128-byte Vulkan minimum guarantee: move it to a per-frame UBO.");

			/**
			 * @brief Constructs an atmospheric fog effect.
			 * @param renderer A reference to the graphics renderer.
			 */
			explicit
			AtmosphericFog (Renderer & renderer) noexcept
				: IndirectPostProcessEffect{renderer}
			{

			}

			/**
			 * @brief Constructs an atmospheric fog effect.
			 * @param renderer A reference to the graphics renderer.
			 * @param parameters The initial parameters.
			 */
			AtmosphericFog (Renderer & renderer, const Parameters & parameters) noexcept
				: IndirectPostProcessEffect{renderer},
				m_parameters{parameters}
			{

			}

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::create() */
			[[nodiscard]]
			bool create (uint32_t width, uint32_t height) noexcept override;

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::destroy() */
			void destroy () noexcept override;

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::execute() */
			[[nodiscard]]
			const Vulkan::TextureInterface & execute (const Vulkan::CommandBuffer & commandBuffer, const Vulkan::TextureInterface & inputColor, const FrameContext & context) noexcept override;

			/**
			 * @copydoc EmEn::Graphics::IndirectPostProcessEffect::laysMedia()
			 * @note ⚠️ The conditions under which execute() draws: they change together.
			 */
			[[nodiscard]]
			bool laysMedia (const FrameContext & context) const noexcept override;

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::setMediaLayer() */
			void
			setMediaLayer (const MediaLayer & layer) noexcept override
			{
				m_media = layer;
			}

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::requiresDepth() */
			[[nodiscard]]
			bool
			requiresDepth () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::requiresHDR() */
			[[nodiscard]]
			bool
			requiresHDR () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::requiresLightSet() */
			[[nodiscard]]
			bool
			requiresLightSet () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::requiresMaterialProperties() */
			[[nodiscard]]
			bool
			requiresMaterialProperties () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::requiresSpriteLight() */
			[[nodiscard]]
			bool
			requiresSpriteLight () const noexcept override
			{
				return true;
			}

			/**
			 * @copydoc EmEn::Graphics::IndirectPostProcessEffect::describeAir()
			 * @note ⚠️ What execute() lays over the surfaces, under the same conditions: they change together.
			 */
			void describeAir (const AirFrame & frame, AirDescription & air) const noexcept override;

			/**
			 * @brief Overrides the inscattering color (instead of reading from LightSet).
			 * @param color The override color.
			 */
			void
			setInscatterColorOverride (const Base::PixelFactory::Color<> & color) noexcept
			{
				m_inscatterColorOverride = color;
			}

			/**
			 * @brief Clears the inscatter color override (reverts to LightSet value).
			 */
			void
			clearInscatterColorOverride () noexcept
			{
				m_inscatterColorOverride.reset();
			}

			/**
			 * @brief Sets the atmospheric fog parameters.
			 * @param parameters The new parameters.
			 */
			void
			setParameters (const Parameters & parameters) noexcept
			{
				m_parameters = parameters;
			}

			/**
			 * @brief Returns the current atmospheric fog parameters.
			 * @return const Parameters &
			 */
			[[nodiscard]]
			const Parameters &
			parameters () const noexcept
			{
				return m_parameters;
			}

		private:

			Parameters m_parameters;
			IntermediateRenderTarget m_outputTarget;
			std::shared_ptr< Vulkan::GraphicsPipeline > m_fogPipeline;
			std::shared_ptr< Vulkan::PipelineLayout > m_fogLayout;
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_fogPerFrame;
			std::optional< Base::PixelFactory::Color<> > m_inscatterColorOverride;
			/* The media of the frame, empty when there is none. RENDER THREAD. */
			MediaLayer m_media;
			/* One warning per effect instance, not one per frame. */
			bool m_missingMediumReported{false};
	};
}
