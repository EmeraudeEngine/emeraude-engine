/*
 * src/Graphics/Material/LayerRules.hpp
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
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions for usages. */
#include "Math/Vector.hpp"
#include "StaticVector.hpp"

namespace EmEn::Graphics::Material
{
	/**
	 * @brief The values of a uniform block made of vec4 words, while they are written: each word added answers the
	 * way the GLSL names it.
	 */
	class BlockWords final
	{
		public:

			/**
			 * @brief Constructs the writer.
			 * @param arrayName The name of the array of vec4 in the GLSL. Its storage must outlive the writer.
			 */
			explicit
			BlockWords (std::string_view arrayName) noexcept
				: m_arrayName{arrayName}
			{

			}

			/**
			 * @brief Adds a word.
			 * @param word Its four values.
			 * @return std::string How the GLSL names it: the array and its index.
			 */
			[[nodiscard]]
			std::string push (const std::array< float, 4 > & word) noexcept;

			/** @brief Returns the values written so far, 4 a word. */
			[[nodiscard]]
			std::vector< float > &
			values () noexcept
			{
				return m_values;
			}

		private:

			std::vector< float > m_values;
			std::string_view m_arrayName;
	};

	/**
	 * @brief Where the layers of a stack lie: the rule of each layer, the noises they read, and how a layer covers
	 * what is under it. Each piece exists twice, side by side in LayerRules.cpp: the GLSL the fragment program runs
	 * per pixel, and the C++ which answers the same question for a point (planting, physics, sounds, a tool).
	 *
	 * @note A value class: no GPU object, no resource. Material::LayeredResource owns one, fills it from its file
	 * and writes its program with it.
	 * @note Owner decisions: 2026-12-28 ("the rule runs in the shader, with a C++ twin"; a rule is a list of typed
	 * terms, each one written once in GLSL and once in C++), 2026-12-29 (the noise), 2026-12-29 (what the C++ side
	 * answers: the masks, the shares computed without a texture, the layer which shows most; a class of its own),
	 * 2026-12-29 (the painted masks: a layer names the mask of the surface which paints it, and where a mask is
	 * painted its layer replaces what the rules drew: share = rule × (1 − authority) + painted).
	 * @note What the C++ side does NOT read is the height of the layers' textures: its shares are the ones of the
	 * picture inside a layer, and differ from it across the border between two layers, over the width of the blend.
	 * @note Unreal Engine 5: the CPU only knows PAINTED landscape weights (GetLayerWeightAtLocation); a layer placed
	 * by the material graph is read back from a GPU render (the landscape's physical material output). Unity: the
	 * painted alpha maps of a TerrainData. Here a rule is data, evaluated directly.
	 * @note Thread: built by one thread (the load of its owner); every const method may then be called from any
	 * thread, concurrently, as long as nobody writes.
	 */
	class EMEN_API LayerRules final
	{
		public:

			/* JSON keys of a rule. */
			static constexpr auto JKType{"Type"};
			static constexpr auto JKMin{"Min"};
			static constexpr auto JKMax{"Max"};
			static constexpr auto JKFeatherMin{"FeatherMin"};
			static constexpr auto JKFeatherMax{"FeatherMax"};
			static constexpr auto JKNoise{"Noise"};
			static constexpr auto JKAmplitude{"Amplitude"};
			static constexpr auto JKScale{"Scale"};
			static constexpr auto JKOctaves{"Octaves"};
			static constexpr auto JKSeed{"Seed"};

			/** @brief The most layers one stack can hold (owner, 2026-12-27). */
			static constexpr size_t MaxLayers{16};

			/** @brief The most terms the rule of one layer can hold. */
			static constexpr size_t MaxTerms{8};

			/** @brief The most different noises one stack can hold: each one is computed for every pixel. */
			static constexpr size_t MaxFields{8};

			/** @brief The most octaves of a noise, and the count when the file does not give "Octaves". */
			static constexpr uint32_t MaxOctaves{4};
			static constexpr uint8_t DefaultOctaves{3};

			/** @brief The field index of a term which reads no noise. */
			static constexpr uint8_t NoField{255};

			/** @brief The masks a surface gives to its material (Geometry::HeightfieldMasks): what can paint a layer. */
			static constexpr size_t MaskCount{4};

			/** @brief The mask of a layer no mask paints. */
			static constexpr uint8_t NoMask{255};

			/** @brief The share of the height range over which two layers mix, unless set. */
			static constexpr float DefaultBlendDepth{0.2F};

			/** @brief The height of a layer when no texture is read: the middle, no layer wins. */
			static constexpr float NeutralHeight{0.5F};

			/** @brief What a term of a rule measures. */
			enum class TermType : uint8_t
			{
				/** @brief The angle between the normal of the geometry and the vertical, in degrees: 0 on flat ground. */
				Slope,
				/** @brief The world height (+Y), in metres. */
				Altitude,
				/** @brief A noise of the stack, from 0 to 1. */
				Noise
			};

			/** @brief A noise: a field of values from 0 to 1 over the world's X and Z. */
			struct Field final
			{
				/** @brief The size of its largest features, in metres. */
				float scale{1.0F};
				uint16_t seed{0};
				uint8_t octaves{DefaultOctaves};

				/** @brief Two noises of the same numbers, as the file wrote them, are one field. */
				[[nodiscard]]
				bool operator== (const Field & other) const noexcept = default;
			};

			/**
			 * @brief One term of a rule: 1 between Min and Max, falling to 0 over FeatherMin below Min and over
			 * FeatherMax above Max.
			 */
			struct Term final
			{
				float minimum{0.0F};
				float maximum{0.0F};
				float featherMinimum{0.0F};
				float featherMaximum{0.0F};
				/** @brief How far the noise moves what a Slope or Altitude term measures, in its unit. */
				float amplitude{0.0F};
				TermType type{TermType::Slope};
				/** @brief The noise the term reads (Noise), or is moved by (the others); NoField for none. */
				uint8_t field{NoField};
			};

			/** @brief The rule of one layer: the product of its terms; none is "everywhere". */
			using Rule = Base::StaticVector< Term, MaxTerms >;

			/** @brief Why a rule is refused. */
			struct Refusal final
			{
				/** @brief nullptr when the rule is accepted. */
				const char * reason{nullptr};
				/** @brief The rank of the refused term; -1 when the rule itself is refused. */
				int32_t term{-1};
			};

			/** @brief A point of a surface, as the fragment program receives it. */
			struct SurfacePoint final
			{
				/** @brief The world position, in metres. */
				Base::Math::Vector< 3, float > position;
				/** @brief The world normal of the surface, of any length. */
				Base::Math::Vector< 3, float > normal{0.0F, 1.0F, 0.0F};
				/**
				 * @brief The masks the surface gives at this point, from 0 to 1 (Geometry::CDLODTerrainResource::masksAt());
				 * zeros for a surface without masks. A value outside is brought back, one which is not a number reads 0.
				 */
				Base::Math::Vector< 4, float > masks{0.0F, 0.0F, 0.0F, 0.0F};
			};

			/** @brief The heights of a layer and of what lies under it, from 0 to 1; neutral unless set. */
			struct Heights final
			{
				float layer{NeutralHeight};
				float below{NeutralHeight};
			};

			/** @brief What the C++ side answers for a point. */
			struct Weights final
			{
				/**
				 * @brief Per layer, what its rule gives from 0 to 1; 1 for layer 0, the ground; 0 for a layer which lies
				 * only where it is painted.
				 */
				Base::StaticVector< float, MaxLayers > masks;
				/** @brief Per layer, the mask of the surface which paints it at this point, from 0 to 1; 0 for a layer no mask paints. */
				Base::StaticVector< float, MaxLayers > painted;
				/**
				 * @brief Per layer, the share of the surface it shows once the layers above it are laid, then the
				 * painted ones over the whole, the heights of the textures taken as neutral. They sum to 1.
				 */
				Base::StaticVector< float, MaxLayers > shares;
				/** @brief The layer with the largest share; the upper one of two equal shares. */
				size_t dominant{0};
				/** @brief The slope the rules read, in degrees. */
				float slope{0.0F};
				/** @brief How much of what the rules drew the painted layers cover here, from 0 to 1. */
				float authority{0.0F};
			};

			/** @brief Constructs rules with no layer. */
			LayerRules () noexcept = default;

			/** @brief Removes every layer and every noise; the blend depth returns to its default. */
			void clear () noexcept;

			/**
			 * @brief Sets the share of the height range over which two layers mix.
			 * @param depth Above 0, up to 1. @pre Checked by the reader of the file.
			 */
			void
			setBlendDepth (float depth) noexcept
			{
				m_blendDepth = depth;
			}

			/** @brief Returns the share of the height range over which two layers mix. */
			[[nodiscard]]
			float
			blendDepth () const noexcept
			{
				return m_blendDepth;
			}

			/**
			 * @brief Reads the three numbers of a noise ("Scale", "Octaves", "Seed") and finds its field, added when
			 * the stack has not got it.
			 * @param node The JSON value which holds them.
			 * @param index Where the index of the field goes.
			 * @return const char * nullptr, or why the noise is refused.
			 */
			[[nodiscard]]
			const char * readField (const Json::Value & node, uint8_t & index) noexcept;

			/**
			 * @brief Adds a layer on top of the stack.
			 * @param rule The JSON array of its terms, or nullptr for a layer without a rule: it lies everywhere (the
			 * ground), or nowhere but where its mask is painted when it has one.
			 * @param paintedBy The mask of the surface which paints the layer, below MaskCount; NoMask for none. Where it
			 * is painted, the layer covers the whole stack (see weights()).
			 * @return Refusal Its reason is nullptr when the layer was added; otherwise nothing was added, neither the
			 * layer nor a noise of its terms. A mask which does not exist, or which already paints a layer, is refused.
			 */
			[[nodiscard]]
			Refusal addLayer (const Json::Value * rule, uint8_t paintedBy = NoMask) noexcept;

			/** @brief Returns the count of layers. */
			[[nodiscard]]
			size_t
			layerCount () const noexcept
			{
				return m_rules.size();
			}

			/** @brief Returns the count of different noises. */
			[[nodiscard]]
			size_t
			fieldCount () const noexcept
			{
				return m_fields.size();
			}

			/**
			 * @brief Returns the rule of a layer.
			 * @param layer The rank of the layer. @pre Below layerCount().
			 */
			[[nodiscard]]
			const Rule &
			rule (size_t layer) const noexcept
			{
				return m_rules[layer];
			}

			/**
			 * @brief Returns the mask which paints a layer.
			 * @param layer The rank of the layer. @pre Below layerCount().
			 * @return uint8_t NoMask for a layer no mask paints.
			 */
			[[nodiscard]]
			uint8_t
			paintedBy (size_t layer) const noexcept
			{
				return m_paints[layer].mask;
			}

			/**
			 * @brief Returns whether the rules lay a layer: false for a layer which has a mask and no rule, which lies
			 * only where it is painted.
			 * @param layer The rank of the layer. @pre Below layerCount().
			 */
			[[nodiscard]]
			bool
			liesByRule (size_t layer) const noexcept
			{
				return !m_paints[layer].alone;
			}

			/**
			 * @brief Returns the layer a mask paints.
			 * @param mask The mask.
			 * @return size_t layerCount() when the mask paints no layer.
			 */
			[[nodiscard]]
			size_t paintedLayer (uint8_t mask) const noexcept;

			/** @brief Returns whether a mask paints a layer of the stack: its program then asks the surface for its masks. */
			[[nodiscard]]
			bool
			isPainted () const noexcept
			{
				return std::ranges::any_of(m_paints, [] (const Paint & paint) {
					return paint.mask != NoMask;
				});
			}

			/* ---- The C++ side. ---- */

			/**
			 * @brief Returns the value of a noise at a point, from 0 to 1 (0.5 on average). The twin of emField().
			 * @param index The index of the field. @pre Below fieldCount().
			 * @param position The world X and Z, in metres.
			 * @param footprint The ground one sample covers, in metres: an octave finer than it fades to its mean, as
			 * in a pixel seen from afar. 0 reads every octave.
			 * @return float
			 */
			[[nodiscard]]
			float field (size_t index, const Base::Math::Vector< 2, float > & position, float footprint = 0.0F) const noexcept;

			/**
			 * @brief Returns where every layer lies at a point of a surface.
			 * @note With painted masks: the layers are first laid by their rules, as without masks (a painted layer
			 * without a rule lies nowhere yet); then every painted layer, in the order of the stack, covers the WHOLE of
			 * it by its mask, as a layer covers what lies under it. A layer the rules drew keeps its share × (1 −
			 * authority); a painted one adds what its mask covers. Two masks painted at one place: the upper layer of the
			 * stack covers the lower one.
			 * @param point The world position, in metres, the world normal of the surface, of any length (it is
			 * normalized, as the fragment program normalizes its own), and the masks of the surface there.
			 * @param footprint The ground one sample covers, in metres (see field()). Default 0.
			 * @return Weights Without any layer (masks and shares empty) when the stack has none, when the position is
			 * not finite, or when the normal is zero or not finite: check shares.empty() before reading dominant.
			 */
			[[nodiscard]]
			Weights weights (const SurfacePoint & point, float footprint = 0.0F) const noexcept;

			/** @brief 1 from the term's Min to its Max, falling to 0 over its feathers, each side smoothed. The twin of emBand(). */
			[[nodiscard]]
			static float band (float value, const Term & term) noexcept;

			/**
			 * @brief How much a layer covers what lies under it: its mask is a threshold the difference of the two
			 * heights is compared with. Exactly 0 where the mask is 0 and 1 where it is 1. The twin of emCover().
			 * @param mask What the rule of the layer gives, from 0 to 1.
			 * @param heights The height of the layer and of what lies under it.
			 * @param depth The blend depth. @pre Above 0.
			 */
			[[nodiscard]]
			static float cover (float mask, Heights heights, float depth) noexcept;

			/**
			 * @brief A number from 0 to 1 for a cell of the grid, the same bits as emHash(): pcg2d (M. Jarzynski,
			 * M. Olano, "Hash Functions for GPU Rendering", Journal of Computer Graphics Techniques 9(3), 2020,
			 * https://jcgt.org/published/0009/03/02/).
			 */
			[[nodiscard]]
			static float hash (int32_t cellX, int32_t cellY, uint32_t seed) noexcept;

			/* ---- The GLSL side. ---- */

			/** @brief Returns the GLSL of emBand() and emCover(). */
			[[nodiscard]]
			static std::string_view blendFunctionsGLSL () noexcept;

			/** @brief Returns the GLSL of emHash(), emValueNoise() and emField(); empty when the stack has no noise. */
			[[nodiscard]]
			std::string_view noiseFunctionsGLSL () const noexcept;

			/**
			 * @brief Returns the statements which declare what the terms measure: emSlope and emAltitude, from
			 * i.worldNormal and i.worldPosition.
			 */
			[[nodiscard]]
			static std::string_view measuresGLSL () noexcept;

			/**
			 * @brief Returns the expression of the mask which paints a layer: a component of i.masks.
			 * @param layer The rank of the layer. @pre Below layerCount().
			 * @return std::string Empty for a layer no mask paints.
			 */
			[[nodiscard]]
			std::string paintedGLSL (size_t layer) const noexcept;

			/**
			 * @brief Returns the statements which compute every noise once (emMetres, emField0…), their numbers
			 * added to the block. Empty when the stack has no noise.
			 * @param words The block being written.
			 */
			[[nodiscard]]
			std::string fieldsGLSL (BlockWords & words) const noexcept;

			/**
			 * @brief Returns the expression of the mask of a layer, the numbers of its terms added to the block.
			 * @param layer The rank of the layer. @pre Below layerCount().
			 * @param words The block being written.
			 * @return std::string "1.0" for a layer without a rule. @pre The layer lies by a rule (liesByRule()).
			 */
			[[nodiscard]]
			std::string maskGLSL (size_t layer, BlockWords & words) const noexcept;

			/** @brief Returns how the GLSL names the value of a noise. */
			[[nodiscard]]
			static std::string fieldName (size_t index) noexcept;

		private:

			/**
			 * @brief Reads one term of a rule.
			 * @param node The JSON value of the term.
			 * @param term The term which receives it.
			 * @return const char * nullptr, or why the term is refused.
			 */
			[[nodiscard]]
			const char * readTerm (const Json::Value & node, Term & term) noexcept;

			/** @brief What the terms of a rule read at a point: the slope, the altitude and the value of every noise. */
			struct Measures final
			{
				Base::StaticVector< float, MaxFields > fields;
				float slope{0.0F};
				float altitude{0.0F};
			};

			/** @brief Returns what a rule gives from the measures of a point. */
			[[nodiscard]]
			static float mask (const Rule & rule, const Measures & measures) noexcept;

			/** @brief How a layer is painted. */
			struct Paint final
			{
				/** @brief The mask which paints the layer; NoMask for none. */
				uint8_t mask{NoMask};
				/** @brief The layer has no rule: it lies only where its mask is painted. */
				bool alone{false};
			};

			/* One rule per layer, the ground first; constant once built. */
			Base::StaticVector< Rule, MaxLayers > m_rules;
			/* One per layer, like the rules. */
			Base::StaticVector< Paint, MaxLayers > m_paints;
			/* The noises of the rules and of whoever asked for one (readField()), each one once. */
			Base::StaticVector< Field, MaxFields > m_fields;
			float m_blendDepth{DefaultBlendDepth};
	};
}
