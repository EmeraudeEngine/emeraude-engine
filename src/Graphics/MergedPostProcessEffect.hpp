/*
 * src/Graphics/MergedPostProcessEffect.hpp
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
#include <cstdint>
#include <span>
#include <string>

/* Local inclusions for inheritances. */
#include "DirectPostProcessEffect.hpp"

/* Local inclusions for usages. */
#include "Vulkan/CacheIdentity.hpp"

/* Forward declarations. */
namespace EmEn::Saphir
{
	namespace Generator
	{
		class Abstract;
	}

	class FragmentShader;
}

namespace EmEn::Graphics
{
	/**
	 * @brief What a merged effect is at one frame: the choices its code depends on, and the values this code reads.
	 * @note Captured ONCE per frame by the render thread: the program's key, its code and its values come from the same capture,
	 * whatever another thread sets meanwhile.
	 */
	class MergedEffectState final
	{
		public:

			/** @brief The most values one effect can have. */
			static constexpr uint32_t MaxValues{16};

			/**
			 * @brief Sets the choices that change the generated CODE (a mode, an optional part).
			 * @warning Each different value is another program, compiled when it is first drawn. Never put a continuous value here.
			 * @param structure The choices, packed by the effect.
			 */
			void
			setStructure (uint32_t structure) noexcept
			{
				m_structure = structure;
			}

			/**
			 * @brief Returns the choices that change the generated code.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			structure () const noexcept
			{
				return m_structure;
			}

			/**
			 * @brief Sets a value the generated code reads.
			 * @tparam parameter_v The parameter, an enumerator of the effect's own enumeration.
			 * @param value The value.
			 */
			template< auto parameter_v >
			void
			set (float value) noexcept
			{
				constexpr auto Index = static_cast< uint32_t >(parameter_v);

				static_assert(Index < MaxValues, "A merged effect has at most MaxValues values.");

				std::get< Index >(m_values) = value;

				m_count = std::max(m_count, Index + 1);
			}

			/**
			 * @brief Returns the values, up to the highest parameter set.
			 * @return std::span< const float >
			 */
			[[nodiscard]]
			std::span< const float >
			values () const noexcept
			{
				return std::span{m_values}.first(m_count);
			}

		private:

			std::array< float, MaxValues > m_values{};
			uint32_t m_count{0};
			uint32_t m_structure{0};
	};

	/**
	 * @brief What a merged effect reads while it generates its code: its choices, and the GLSL names of its values.
	 * @note An effect NEVER writes a value of its own in the code: the program would keep it for good.
	 */
	class EMEN_API MergedEffectParameters final
	{
		public:

			/**
			 * @brief Constructs the parameters of one effect.
			 * @param state The state captured for this frame.
			 * @param firstValue The place of the effect's first value in the pass's block.
			 */
			MergedEffectParameters (const MergedEffectState & state, uint32_t firstValue) noexcept
				: m_structure{state.structure()},
				m_firstValue{firstValue}
			{

			}

			/**
			 * @brief Returns the choices the code depends on, as the effect packed them.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			structure () const noexcept
			{
				return m_structure;
			}

			/**
			 * @brief Returns the GLSL expression of a value, a float.
			 * @tparam parameter_v The parameter, an enumerator of the effect's own enumeration.
			 * @return std::string
			 */
			template< auto parameter_v >
			[[nodiscard]]
			std::string
			get () const noexcept
			{
				constexpr auto Index = static_cast< uint32_t >(parameter_v);

				static_assert(Index < MergedEffectState::MaxValues, "A merged effect has at most MaxValues values.");

				return valueName(m_firstValue + Index);
			}

		private:

			/**
			 * @brief Returns the GLSL expression of a value of the pass's block.
			 * @param index The place of the value.
			 * @return std::string
			 */
			[[nodiscard]]
			static std::string valueName (uint32_t index) noexcept;

			uint32_t m_structure{0};
			uint32_t m_firstValue{0};
	};

	/**
	 * @brief A C++ effect whose generated code is merged with the others' in the shader of the final pass: no pass, no image of its own.
	 * @note Its values are LIVE: captured at each frame into the pass's uniform block, a change never compiles anything. Only
	 * what changes the code itself (MergedEffectState::setStructure()) gives another program.
	 * @note Its setters can be called from another thread than the render thread: its members are LiveValue.
	 * @extends EmEn::Graphics::DirectPostProcessEffect This is an effect of the final image.
	 */
	class EMEN_API MergedPostProcessEffect : public DirectPostProcessEffect
	{
		public:

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			MergedPostProcessEffect (const MergedPostProcessEffect & copy) noexcept = default;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			MergedPostProcessEffect (MergedPostProcessEffect && copy) noexcept = default;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return MergedPostProcessEffect &
			 */
			MergedPostProcessEffect & operator= (const MergedPostProcessEffect & copy) noexcept = default;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return MergedPostProcessEffect &
			 */
			MergedPostProcessEffect & operator= (MergedPostProcessEffect && copy) noexcept = default;

			/**
			 * @brief Destructs the merged post-process effect.
			 */
			~MergedPostProcessEffect () override = default;

			/** @copydoc EmEn::Graphics::DirectPostProcessEffect::asMerged() */
			[[nodiscard]]
			const MergedPostProcessEffect *
			asMerged () const noexcept final
			{
				return this;
			}

			/**
			 * @brief Returns the identity of this effect for the key of the final pass's program, which outlives it.
			 * @note A copied or assigned effect takes a new one.
			 * @return uint64_t
			 */
			[[nodiscard]]
			uint64_t
			cacheIdentity () const noexcept
			{
				return m_cacheIdentity.value();
			}

			/**
			 * @brief Returns whether this effect replaces the working fragment by its own reading of the image.
			 * @note Such an effect starts a new full-screen pass when others come before it, and reads their result
			 * (PostProcessor::prepareDirectPostProcessEffects()): merged with them, it would erase it. ⚠️ Return true as soon as
			 * the code writes the fragment without having read it.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			overrideFragmentFetching () const noexcept
			{
				return false;
			}

			/**
			 * @brief Captures what the effect is now: its choices and its values.
			 * @note Called by the render thread, once per frame.
			 * @param state A reference to the state to fill, empty at the call.
			 */
			virtual void captureState (MergedEffectState & state) const noexcept = 0;

			/**
			 * @brief Generates the code responsible for the fragment shader.
			 * @warning The code depends on 'parameters' ONLY, never on the effect's members: they belong to another thread, and
			 * the program is kept under the captured choices.
			 * @param generator A reference to the graphics shader generator.
			 * @param fragmentShader A reference to the fragment shader.
			 * @param parameters A reference to the captured choices and to the names of the values.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool generateFragmentShaderCode (Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader, const MergedEffectParameters & parameters) const noexcept = 0;

		protected:

			/**
			 * @brief Constructs a merged post-process effect.
			 */
			MergedPostProcessEffect () noexcept = default;

		private:

			Vulkan::CacheIdentity m_cacheIdentity;
	};

	/**
	 * @brief A merged effect and its state of the frame, what the generator of the final pass receives.
	 * @note Does not own the effect: the list of the frame keeps it alive.
	 */
	struct MergedEffectEntry final
	{
		const MergedPostProcessEffect * effect{nullptr};
		MergedEffectState state{};
	};
}
