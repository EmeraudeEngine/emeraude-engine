/*
 * src/Graphics/CombinePass.hpp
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
#include <bitset>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

/* Local inclusions for inheritances. */
#include "IndirectPostProcessEffect.hpp"

/* Local inclusions for usages. */
#include "ExactKey.hpp"
#include "Graphics/EffectSlot.hpp"
#include "IntermediateRenderTarget.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/UniformBufferObject.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics
	{
		class Renderer;
	}

	namespace Vulkan
	{
		class CommandBuffer;
		class GraphicsPipeline;
		class PipelineLayout;
		class TextureInterface;
	}
}

namespace EmEn::Graphics
{
	/**
	 * @brief The shared APPLY pass of the overlay effects (phase A of the pass-merging plan).
	 * @note Owned by the PostProcessor. Each contiguous group of overlay effects in the
	 * chain (reflections, AO, GI, contact shadows, volumetrics, flares) runs its internal
	 * passes through recordOverlayPasses(), then this pass applies ALL their results onto
	 * the chain color in ONE generated full-resolution fragment shader — reproducing the
	 * exact sequential math while paying a single full-res read/write instead of one
	 * apply/composite pass per effect.
	 * The generated shader (and its pipeline) is cached per group under the EXACT key of every
	 * input of the generated shader (Base::ExactKey: the ordered prefixes, sampler names, context
	 * needs and GLSL snippets); per-frame scalars travel through a small uniform buffer, textures
	 * are rebound every frame.
	 * @extends EmEn::Graphics::IndirectPostProcessEffect Reuses the shared fullscreen pass
	 * infrastructure (pipeline creation, pass recording, descriptor helpers) — it is never
	 * inserted into a stack itself.
	 */
	class EMEN_API CombinePass final : public IndirectPostProcessEffect
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"CombinePass"};

			/** @brief One overlay effect's contribution, gathered by the PostProcessor. */
			using GroupEntry = CombineContribution;

			/**
			 * @brief Constructs the combine pass.
			 * @param renderer A reference to the graphics renderer.
			 */
			explicit
			CombinePass (Renderer & renderer) noexcept;

			/**
			 * @brief Destructs the combine pass.
			 */
			~CombinePass () override;

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			CombinePass (const CombinePass & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			CombinePass (CombinePass && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return CombinePass &
			 */
			CombinePass & operator= (const CombinePass & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return CombinePass &
			 */
			CombinePass & operator= (CombinePass && copy) noexcept = delete;

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::slot()
			 * @note An INTERNAL component: owned by the effect that uses it (its pipeline helpers come from this base), never filed into a chain — PostProcessStack::addEffect() refuses this slot. */
			[[nodiscard]]
			EffectSlot
			slot () const noexcept override
			{
				return EffectSlot::Internal;
			}

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::create() */
			[[nodiscard]]
			bool create (uint32_t width, uint32_t height) noexcept override;

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::destroy() */
			void destroy () noexcept override;

			/**
			 * @brief Returns whether the pass targets are created.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isCreated () const noexcept
			{
				return m_targets[0].isCreated();
			}

			/**
			 * @brief Records ONE combine pass applying a group of contributions onto the input color.
			 * @note Called outside any active render pass. The output alternates between two
			 * full-resolution targets (groupIndex parity), so consecutive groups chain safely.
			 * @param commandBuffer A reference to the active command buffer.
			 * @param inputColor The group's input color (the chain color when the group started).
			 * @param contributions The ordered contributions of the group's effects.
			 * @param context The per-frame chain context.
			 * @param groupIndex The group ordinal within the frame (selects the output target).
			 * @return const Vulkan::TextureInterface & The combined output, or inputColor on failure.
			 */
			[[nodiscard]]
			const Vulkan::TextureInterface & record (const Vulkan::CommandBuffer & commandBuffer, const Vulkan::TextureInterface & inputColor, const std::vector< GroupEntry > & contributions, const FrameContext & context, uint32_t groupIndex) noexcept;

		private:

			/** @brief The shared samplers a group reads: depth, normals, material properties, albedo, reactive mask. */
			using ContextNeeds = std::bitset< 5 >;

			/** @brief The place of the reactive mask among them: read when a snippet shades a surface that a smoke can hide. */
			static constexpr size_t ReactiveNeed{4};

			/** @brief GPU objects for one group key (every input of the generated shader). */
			struct Variant
			{
				std::shared_ptr< Vulkan::GraphicsPipeline > pipeline;
				std::shared_ptr< Vulkan::PipelineLayout > pipelineLayout;
				std::vector< std::unique_ptr< Vulkan::DescriptorSet > > descriptorSetsPerFrame;
				std::vector< std::unique_ptr< Vulkan::UniformBufferObject > > uniformBuffersPerFrame;
				uint32_t samplerCount{0};
			};

			/**
			 * @brief Returns (creating on first use) the pipeline variant for a group key.
			 * @note A variant is served only once complete (its pipeline is set last): a creation that failed stays in the
			 * map without a pipeline and returns nullptr from then on, never a half-built variant.
			 * @param key The exact key of the group (buildLookupKey()).
			 * @param contributions The ordered contributions (source of the generated GLSL).
			 * @param needs The shared samplers of the group (contextNeeds()).
			 * @return Variant * nullptr on creation failure.
			 */
			[[nodiscard]]
			Variant * getOrCreateVariant (const Base::ExactKey & key, const std::vector< GroupEntry > & contributions, const ContextNeeds & needs) noexcept;

			/**
			 * @brief Returns the shared samplers a group reads this frame.
			 * @param contributions The ordered contributions.
			 * @param context The per-frame chain context.
			 * @return ContextNeeds
			 */
			[[nodiscard]]
			static ContextNeeds contextNeeds (const std::vector< GroupEntry > & contributions, const FrameContext & context) noexcept;

			/**
			 * @brief Builds the combine fragment shader source for a group.
			 * @param contributions The ordered contributions.
			 * @param needs The shared samplers of the group (contextNeeds()).
			 * @return std::string
			 */
			[[nodiscard]]
			static std::string buildFragmentShaderSource (const std::vector< GroupEntry > & contributions, const ContextNeeds & needs) noexcept;

			/**
			 * @brief Rebuilds m_lookupKey for a group: every input of the generated shader — the ordered prefixes, each
			 * sampler's name, the context needs and the GLSL snippets. The textures and the dynamics are bound per frame
			 * and take no part.
			 * @note Once a frame per group: the member key keeps its storage (Base::ExactKey::reset()), so it allocates
			 * only while it grows.
			 * @pre Every contribution's prefix and every sampler's name suffix are non-null.
			 * @param contributions The ordered contributions.
			 * @param needs The shared samplers of the group (contextNeeds()).
			 * @return const Base::ExactKey &
			 */
			[[nodiscard]]
			const Base::ExactKey & buildLookupKey (const std::vector< GroupEntry > & contributions, const ContextNeeds & needs) noexcept;

			/* Two full-res HDR targets: consecutive groups ping-pong between them. */
			std::array< IntermediateRenderTarget, 2 > m_targets;
			/* ⚠️ Keyed EXACTLY: a bare size_t hash of the prefixes and the needs until 2026-11-01 served one group's
			 * shader for another's on a collision, and never saw the snippet itself. */
			std::unordered_map< Base::ExactKey, Variant > m_variants;
			Base::ExactKey m_lookupKey;
	};
}
