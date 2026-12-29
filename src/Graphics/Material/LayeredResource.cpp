/*
 * src/Graphics/Material/LayeredResource.cpp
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

#include "LayeredResource.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <optional>
#include <string_view>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "FastJSON.hpp"
#include "Graphics/ImageResource.hpp"
#include "Graphics/Material/AbstractSurface.hpp"
#include "Graphics/Material/Interface.hpp"
#include "Graphics/Material/SurfaceProgram.hpp"
#include "Graphics/TextureResource/Texture2DArray.hpp"
#include "Graphics/Types.hpp"
#include "Mutex.hpp"
#include "Physics/PhysicalMaterial.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "PixelFactory/Processor.hpp"
#include "Resources/Container.hpp"
#include "Saphir/Declaration/Types.hpp"
#include "Saphir/Declaration/UniformBlock.hpp"
#include "Saphir/FragmentShader.hpp"
#include "Saphir/Generator/Abstract.hpp"
#include "Saphir/Keys.hpp"
#include "Saphir/Program.hpp"
#include "Saphir/SetIndexes.hpp"
#include "SurfaceDefinition.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"

namespace EmEn::Graphics::Material
{
	using namespace Base;
	using namespace Saphir;
	using namespace Saphir::Keys;
	using namespace Vulkan;

	namespace
	{
		using Pixmap8 = PixelFactory::Pixmap< uint8_t >;
		using Processor8 = PixelFactory::Processor< uint8_t >;
		using Channel = PixelFactory::Channel;
		using Filling = SurfaceDefinition::Filling;

		/* The height of a layer whose material has no height map: the middle, so that no layer wins by default. */
		constexpr uint8_t NeutralHeight{128};

		/* The block must hold every layer with a full rule, and fit one frame's region of a shared buffer. */
		constexpr size_t MaxWords{2 + LayeredResource::MaxFields + (LayeredResource::MaxLayers * (1 + (2 * LayeredResource::MaxTerms)))};
		static_assert(MaxWords * 4 * sizeof(float) <= 16384, "The block of a layered material must stay far below a frame's region of a shared uniform buffer.");

		/* What the generated surface() calls. Written once, whatever the layers. */
		constexpr std::string_view Helpers{
			"/* 1 from term.x to term.y, falling to 0 over term.z below and over term.w above. */" "\n"
			"float emBand (float value, vec4 term)" "\n"
			"{" "\n"
			"\t" "float low = clamp((value - term.x) / max(term.z, 1.0e-6) + 1.0, 0.0, 1.0);" "\n"
			"\t" "float high = clamp((term.y - value) / max(term.w, 1.0e-6) + 1.0, 0.0, 1.0);" "\n"
			"\t" "return low * low * (3.0 - 2.0 * low) * high * high * (3.0 - 2.0 * high);" "\n"
			"}" "\n\n"
			"/* How much a layer covers what lies under it: its mask is a threshold the difference of the heights is" "\n"
			" * compared with, over 'depth'. 0 where the mask is 0, 1 where it is 1, whatever the heights. */" "\n"
			"float emCover (float mask, float height, float below, float depth)" "\n"
			"{" "\n"
			"\t" "float relative = clamp(0.5 + 0.5 * (height - below), 0.0, 1.0);" "\n"
			"\t" "return clamp((relative - (1.0 - mask) * (1.0 + depth) + depth) / depth, 0.0, 1.0);" "\n"
			"}" "\n\n"
			"/* Reads one slice at the scale of a layer, and at its far scale for the share 'farShare' asks." "\n"
			" * word: (repeat X, repeat Y, -, far scale over the near one). */" "\n"
			"vec4 emRead (sampler2DArray map, vec2 uv, vec2 dx, vec2 dy, float slice, vec4 word, float farShare)" "\n"
			"{" "\n"
			"\t" "vec4 texel = vec4(0.0);" "\n\n"
			"\t" "if ( farShare < 1.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "texel = textureGrad(map, vec3(uv * word.xy, slice), dx * word.xy, dy * word.xy) * (1.0 - farShare);" "\n"
			"\t" "}" "\n\n"
			"\t" "if ( farShare > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "const vec2 wide = word.xy * word.w;" "\n\n"
			"\t\t" "texel += textureGrad(map, vec3(uv * wide, slice), dx * wide, dy * wide) * farShare;" "\n"
			"\t" "}" "\n\n"
			"\t" "return texel;" "\n"
			"}" "\n\n"
			"/* How much of its far scale a layer shows: 1 where one of its tiles is narrower than blend.x of the" "\n"
			" * height of the view, 0 where it is wider than blend.y. */" "\n"
			"float emFarWeight (float tilesPerView, vec2 blend)" "\n"
			"{" "\n"
			"\t" "return 1.0 - smoothstep(blend.x, blend.y, 1.0 / max(tilesPerView, 1.0e-6));" "\n"
			"}" "\n\n"
		};

		/* What the generated surface() calls when the material holds a noise. Integer arithmetic up to the last line of
		 * the hash, so that the same field can be computed outside of a shader. */
		constexpr std::string_view NoiseHelpers{
			"/* A number from 0 to 1 for a cell of the grid (pcg2d: M. Jarzynski, M. Olano, \"Hash Functions for GPU" "\n"
			" * Rendering\", Journal of Computer Graphics Techniques 9(3), 2020). */" "\n"
			"float emHash (ivec2 cell, uint seed)" "\n"
			"{" "\n"
			"\t" "uvec2 v = (uvec2(cell) + seed * uvec2(0x9E3779B1u, 0x85EBCA6Bu)) * 1664525u + 1013904223u;" "\n\n"
			"\t" "v.x += v.y * 1664525u;" "\n"
			"\t" "v.y += v.x * 1664525u;" "\n"
			"\t" "v ^= v >> 16u;" "\n"
			"\t" "v.x += v.y * 1664525u;" "\n"
			"\t" "v.y += v.x * 1664525u;" "\n"
			"\t" "v ^= v >> 16u;" "\n\n"
			"\t" "return float(v.x >> 8u) * (1.0 / 16777216.0);" "\n"
			"}" "\n\n"
			"float emValueNoise (vec2 p, uint seed)" "\n"
			"{" "\n"
			"\t" "const vec2 base = floor(p);" "\n"
			"\t" "const vec2 f = p - base;" "\n"
			"\t" "const vec2 u = f * f * (3.0 - 2.0 * f);" "\n"
			"\t" "const ivec2 cell = ivec2(base);" "\n\n"
			"\t" "return mix(" "\n"
			"\t\t" "mix(emHash(cell, seed), emHash(cell + ivec2(1, 0), seed), u.x)," "\n"
			"\t\t" "mix(emHash(cell + ivec2(0, 1), seed), emHash(cell + ivec2(1, 1), seed), u.x)," "\n"
			"\t\t" "u.y);" "\n"
			"}" "\n\n"
			"/* A field from 0 to 1, 0.5 on average. field: (1 / scale in metres, octaves, seed, -); 'metres' is the" "\n"
			" * ground a pixel covers: an octave whose cell falls under a pixel fades to its mean instead of sparkling." "\n"
			" * The sum is stretched by 2 around its mean: a sum of octaves seldom leaves the middle half. */" "\n"
			"float emField (vec2 position, float metres, vec4 field)" "\n"
			"{" "\n"
			"\t" "const uint seed = uint(field.z);" "\n"
			"\t" "const int octaves = int(field.y);" "\n"
			"\t" "vec2 p = position * field.x;" "\n"
			"\t" "float cells = metres * field.x;" "\n"
			"\t" "float sum = 0.0;" "\n"
			"\t" "float amplitude = 0.5;" "\n"
			"\t" "float weights = 0.0;" "\n\n"
			"\t" "for ( int octave = 0; octave < 4; ++octave )" "\n"
			"\t" "{" "\n"
			"\t\t" "if ( octave >= octaves )" "\n"
			"\t\t" "{" "\n"
			"\t\t\t" "break;" "\n"
			"\t\t" "}" "\n\n"
			"\t\t" "sum += amplitude * mix(emValueNoise(p, seed), 0.5, smoothstep(0.5, 1.0, cells));" "\n"
			"\t\t" "weights += amplitude;" "\n"
			"\t\t" "p = p * 2.03 + vec2(17.1, 5.7);" "\n"
			"\t\t" "cells *= 2.03;" "\n"
			"\t\t" "amplitude *= 0.5;" "\n"
			"\t" "}" "\n\n"
			"\t" "return clamp(0.5 + (sum / max(weights, 1.0e-6) - 0.5) * 2.0, 0.0, 1.0);" "\n"
			"}" "\n\n"
		};
		static_assert(LayeredResource::MaxOctaves == 4, "The loop of emField() is written for four octaves.");

		/** @brief Returns a value from 0 to 1 as a byte, rounded. A value which is not a number gives 0. */
		[[nodiscard]]
		uint8_t
		toByte (float value) noexcept
		{
			if ( !( value > 0.0F ) )
			{
				return 0;
			}

			if ( value >= 1.0F )
			{
				return 255;
			}

			return static_cast< uint8_t >(std::lround(value * 255.0F));
		}

		/** @brief Says whether a component of a definition is a 2D image of the store. */
		[[nodiscard]]
		bool
		isImage (const SurfaceDefinition::Component & component) noexcept
		{
			return component.filling == Filling::Texture && component.texture.kind == FillingType::Texture;
		}

		/**
		 * @brief Brings an image to the side of a slice: enlarged as a repeating texture (Catmull-Rom), reduced by the
		 * mip filter (Kaiser), in linear light for a colour.
		 * @param source The image.
		 * @param side The side of a slice.
		 * @param sRGB The image is a colour.
		 * @param storage Where the resized copy is written when one is needed.
		 * @return const Pixmap8 * The source itself when it already has the size, the storage otherwise, nullptr on a failure.
		 */
		[[nodiscard]]
		const Pixmap8 *
		atSliceSize (const Pixmap8 & source, uint32_t side, bool sRGB, Pixmap8 & storage) noexcept
		{
			if ( source.width() == side && source.height() == side )
			{
				return &source;
			}

			const auto enlargedWidth = std::max(source.width(), side);
			const auto enlargedHeight = std::max(source.height(), side);
			const bool isEnlarged = enlargedWidth != source.width() || enlargedHeight != source.height();
			const bool isReduced = enlargedWidth != side || enlargedHeight != side;

			if ( !isReduced )
			{
				return Processor8::resampleTexture(source, side, side, storage, true) ? &storage : nullptr;
			}

			if ( !isEnlarged )
			{
				return Processor8::downsample(source, side, side, storage, PixelFactory::ReductionFilter::Kaiser, sRGB) ? &storage : nullptr;
			}

			Pixmap8 enlarged;

			if ( !Processor8::resampleTexture(source, enlargedWidth, enlargedHeight, enlarged, true) )
			{
				return nullptr;
			}

			return Processor8::downsample(enlarged, side, side, storage, PixelFactory::ReductionFilter::Kaiser, sRGB) ? &storage : nullptr;
		}

		/**
		 * @brief Returns the channel a layer reads in an image: a grey image has one, read whatever is asked; an image
		 * without an alpha gives its blue for it.
		 */
		[[nodiscard]]
		Channel
		readableChannel (const Pixmap8 & pixmap, Channel asked) noexcept
		{
			const auto count = pixmap.colorCount< size_t >();

			if ( count < 3 )
			{
				return Channel::Red;
			}

			if ( asked == Channel::Alpha && count < 4 )
			{
				return Channel::Blue;
			}

			return asked;
		}

		/** @brief What is done to a value read in an image before it is written to a slice. */
		struct Shaping final
		{
			float factor{1.0F};
			bool inverted{false};
		};

		/**
		 * @brief Writes one channel of an RGBA slice from one channel of an image of the same size.
		 * @param slice The slice.
		 * @param output The channel of the slice.
		 * @param source The image, at the size of the slice.
		 * @param sourceChannel The channel asked of the image.
		 * @param shaping The factor and the inversion applied to the value.
		 * @return bool False when the image has not the size of the slice.
		 */
		[[nodiscard]]
		bool
		writeChannel (Pixmap8 & slice, Channel output, const Pixmap8 & source, Channel sourceChannel, const Shaping & shaping) noexcept
		{
			if ( !slice.copyChannel(output, source, readableChannel(source, sourceChannel)) )
			{
				return false;
			}

			/* An exact compare: the default factor, never a computed one. */
			if ( !shaping.inverted && shaping.factor == 1.0F )
			{
				return true;
			}

			auto & texels = slice.data();
			const auto stride = slice.colorCount< size_t >();

			for ( auto index = static_cast< size_t >(output); index < texels.size(); index += stride )
			{
				const auto value = static_cast< float >(texels[index]) / 255.0F;

				texels[index] = toByte(( shaping.inverted ? 1.0F - value : value ) * shaping.factor);
			}

			return true;
		}

		/** @brief The images of one layer brought to the size of a slice, each one once. */
		class SliceSources final
		{
			public:

				explicit
				SliceSources (uint32_t side) noexcept
					: m_side{side}
				{
					/* In capacity: the albedo, the normal and four data channels. Never grown: the pointers stay valid. */
					m_entries.reserve(MaxEntries);
				}

				/**
				 * @brief Returns the pixels of an image at the size of a slice, its local data leased until this object ends.
				 * @param image The image.
				 * @param sRGB The image is a colour: it is reduced in linear light.
				 * @return const Pixmap8 * nullptr, traced, when the image has no pixels or cannot be resized.
				 */
				[[nodiscard]]
				const Pixmap8 *
				get (const std::shared_ptr< ImageResource > & image, bool sRGB) noexcept
				{
					for ( const auto & entry : m_entries )
					{
						if ( entry.image == image.get() && entry.sRGB == sRGB )
						{
							return entry.pixels;
						}
					}

					if ( m_entries.size() >= MaxEntries )
					{
						return nullptr;
					}

					auto lease = image->acquireLocalData();

					if ( !lease.isValid() || !image->data().isValid() )
					{
						TraceError{LayeredResource::ClassId} << "The image '" << image->name() << "' of a layer has no pixels !";

						return nullptr;
					}

					auto & entry = m_entries.emplace_back();
					entry.image = image.get();
					entry.sRGB = sRGB;
					entry.lease = std::move(lease);
					entry.pixels = atSliceSize(image->data(), m_side, sRGB, entry.storage);

					if ( entry.pixels == nullptr )
					{
						TraceError{LayeredResource::ClassId} << "The image '" << image->name() << "' of a layer cannot be brought to " << m_side << " texels a side !";
					}

					return entry.pixels;
				}

				/** @brief Says that the images may give their pixels back: the slices hold what they gave. */
				void
				release () const noexcept
				{
					for ( const auto & entry : m_entries )
					{
						entry.image->markLocalDataReleasable();
					}
				}

			private:

				static constexpr size_t MaxEntries{6};

				struct Entry final
				{
					const ImageResource * image{nullptr};
					const Pixmap8 * pixels{nullptr};
					Pixmap8 storage;
					Resources::ResourceTrait::LocalDataLease lease;
					bool sRGB{false};
				};

				std::vector< Entry > m_entries;
				uint32_t m_side;
		};

		/** @brief The values of the block while they are written, 4 floats a word. */
		class WordWriter final
		{
			public:

				/** @brief Adds a word and returns how the GLSL names it. */
				std::string
				push (const std::array< float, 4 > & word) noexcept
				{
					const auto index = m_values.size() / 4;

					m_values.insert(m_values.end(), word.cbegin(), word.cend());

					return "emLayered[" + std::to_string(index) + "]";
				}

				[[nodiscard]]
				std::vector< float > &
				values () noexcept
				{
					return m_values;
				}

			private:

				std::vector< float > m_values;
		};

		/** @brief What the GLSL of a layer is written from. */
		struct LayerText final
		{
			/* The word of the block which holds the layer's scales. */
			std::string word;
			/* The expression of the layer's mask. */
			std::string mask;
			size_t index{0};
			/* The layer has a far scale. */
			bool twoScales{false};
		};

		/** @brief Returns the expression of the share of its far scale a layer shows, the layer's word being 'word'. */
		[[nodiscard]]
		std::string
		farShareGLSL (const LayerText & text, const char * word) noexcept
		{
			if ( !text.twoScales )
			{
				return "0.0";
			}

			const std::string name{word};

			return "emFarWeight(emLateral * max(" + name + ".x, " + name + ".y) * emViewHeight, emLayered[0].zw)";
		}

		/** @brief Returns the GLSL which reads the ground, layer 0. */
		[[nodiscard]]
		std::string
		groundGLSL (const LayerText & text) noexcept
		{
			return
				"\t" "/* Layer 0, the ground. */" "\n"
				"\t" "const vec4 emGround = " + text.word + ";" "\n"
				"\t" "const float emGroundFar = " + farShareGLSL(text, "emGround") + ";" "\n"
				"\t" "vec4 emAlbedo = emRead(emLayeredAlbedo, i.uv, emDX, emDY, 0.0, emGround, emGroundFar);" "\n"
				"\t" "vec4 emData = emRead(emLayeredData, i.uv, emDX, emDY, 0.0, emGround, emGroundFar);" "\n"
				"\t" "vec2 emNormal = (emRead(emLayeredNormal, i.uv, emDX, emDY, 0.0, emGround, emGroundFar).rg * 2.0 - 1.0) * emGround.z;" "\n";
		}

		/** @brief Returns the GLSL which lays one layer over what lies under it. */
		[[nodiscard]]
		std::string
		coverGLSL (const LayerText & text) noexcept
		{
			const auto rank = std::to_string(text.index);
			const auto read = [&rank] (const char * map) {
				return std::string{"emRead("} + map + ", i.uv, emDX, emDY, " + rank + ".0, emWord, emWordFar)";
			};

			return
				"\n"
				"\t" "/* Layer " + rank + ". */" "\n"
				"\t" "{" "\n"
				"\t\t" "const float emMask = " + text.mask + ";" "\n\n"
				"\t\t" "if ( emMask > 0.0 )" "\n"
				"\t\t" "{" "\n"
				"\t\t\t" "const vec4 emWord = " + text.word + ";" "\n"
				"\t\t\t" "const float emWordFar = " + farShareGLSL(text, "emWord") + ";" "\n"
				"\t\t\t" "const vec4 emLayerData = " + read("emLayeredData") + ";" "\n"
				"\t\t\t" "const float emShare = emCover(emMask, emLayerData.a, emData.a, emDepth);" "\n\n"
				"\t\t\t" "if ( emShare > 0.0 )" "\n"
				"\t\t\t" "{" "\n"
				"\t\t\t\t" "emAlbedo = mix(emAlbedo, " + read("emLayeredAlbedo") + ", emShare);" "\n"
				"\t\t\t\t" "emNormal = mix(emNormal, (" + read("emLayeredNormal") + ".rg * 2.0 - 1.0) * emWord.z, emShare);" "\n"
				"\t\t\t\t" "emData = mix(emData, emLayerData, emShare);" "\n"
				"\t\t\t" "}" "\n"
				"\t\t" "}" "\n"
				"\t" "}" "\n";
		}

		/** @brief Returns how the GLSL names the value of a noise of the material. */
		[[nodiscard]]
		std::string
		fieldName (size_t index) noexcept
		{
			return "emField" + std::to_string(index);
		}

		/** @brief Returns the expression of one term of a rule, its values added to the block. */
		[[nodiscard]]
		std::string
		termGLSL (const LayeredResource::Term & term, WordWriter & words) noexcept
		{
			const auto band = words.push({term.minimum, term.maximum, term.featherMinimum, term.featherMaximum});

			if ( term.type == LayeredResource::TermType::Noise )
			{
				return "emBand(" + fieldName(term.field) + ", " + band + ")";
			}

			std::string measure{term.type == LayeredResource::TermType::Slope ? "emSlope" : "emAltitude"};

			if ( term.field != LayeredResource::NoField )
			{
				measure += " + " + words.push({term.amplitude, 0.0F, 0.0F, 0.0F}) + ".x * (2.0 * " + fieldName(term.field) + " - 1.0)";
			}

			return "emBand(" + measure + ", " + band + ")";
		}
	}

	/** @brief What the reading of one layer's material carries from one component to the next. */
	struct LayeredResource::Intake final
	{
		/* The first texture of the layer gives the scale of its coordinates: a slice has one. */
		std::optional< Math::Vector< 3, float > > textureScale;
		/* What the layer does not take from its material, for one trace. */
		std::string ignored;
		size_t index{0};

		/** @brief Notes something the layer does not take from its material. */
		void
		ignore (const char * what) noexcept
		{
			if ( !ignored.empty() )
			{
				ignored += ", ";
			}

			ignored += what;
		}

		/**
		 * @brief Asks for the image of a component, when the component is a 2D texture.
		 * @param material The layered material, which the image becomes a dependency of.
		 * @param definition The definition of the layer's material.
		 * @param type The component.
		 * @param target Where the image goes. Left empty when the component is not a 2D texture.
		 * @return bool False, traced, when the image is unknown or cannot be a dependency.
		 */
		[[nodiscard]]
		bool
		takeImage (LayeredResource & material, const SurfaceDefinition & definition, ComponentType type, std::shared_ptr< ImageResource > & target) noexcept
		{
			const auto & component = definition.component(type);

			if ( component.filling == Filling::Texture && component.texture.kind != FillingType::Texture )
			{
				this->ignore(to_cstring(type));

				return true;
			}

			if ( !isImage(component) )
			{
				return true;
			}

			if ( !textureScale.has_value() )
			{
				textureScale = component.texture.UVWScale;
			}
			else if ( *textureScale != component.texture.UVWScale )
			{
				this->ignore("a second scale of the coordinates");
			}

			target = material.requestImage(index, component.texture.resourceName);

			return target != nullptr;
		}

		/**
		 * @brief Takes what fills one channel of the data slice: the texture channel of a component, or its value.
		 * @param material The layered material.
		 * @param definition The definition of the layer's material.
		 * @param type The component.
		 * @param target The source of the channel, its constant already set to the neutral value.
		 * @return bool False, traced, when the image is unknown or cannot be a dependency.
		 */
		[[nodiscard]]
		bool
		takeChannel (LayeredResource & material, const SurfaceDefinition & definition, ComponentType type, ChannelSource & target) noexcept
		{
			const auto & component = definition.component(type);

			if ( component.filling == Filling::Value )
			{
				target.constant = toByte(component.value);
			}

			if ( !this->takeImage(material, definition, type, target.image) )
			{
				return false;
			}

			if ( target.image != nullptr )
			{
				target.channel = component.texture.sourceChannel;
				target.factor = component.factor;
			}

			return true;
		}
	};

	/** @brief The slices of the three arrays while they are composed, one per layer in each. */
	struct LayeredResource::SliceSet final
	{
		std::vector< Pixmap8 > albedo;
		std::vector< Pixmap8 > normal;
		std::vector< Pixmap8 > data;

		/** @brief Returns the slices of one array. */
		[[nodiscard]]
		std::vector< Pixmap8 > &
		of (ArrayUsage usage) noexcept
		{
			switch ( usage )
			{
				case ArrayUsage::Albedo :
					return albedo;

				case ArrayUsage::Normal :
					return normal;

				case ArrayUsage::Data :
					break;
			}

			return data;
		}

		/** @brief Returns the last word of the name of an array texture. */
		[[nodiscard]]
		static
		const char *
		roleName (ArrayUsage usage) noexcept
		{
			switch ( usage )
			{
				case ArrayUsage::Albedo :
					return "Albedo";

				case ArrayUsage::Normal :
					return "Normal";

				case ArrayUsage::Data :
					break;
			}

			return "Data";
		}

		/** @brief States what an array texture holds, before its slices are loaded: it decides its format. */
		[[nodiscard]]
		static
		bool
		stateUsage (TextureResource::Texture2DArray & array, ArrayUsage usage) noexcept
		{
			switch ( usage )
			{
				case ArrayUsage::Albedo :
					return array.enableSRGB(true);

				case ArrayUsage::Normal :
					return array.enableNormalMap(true);

				case ArrayUsage::Data :
					break;
			}

			return array.enableDataAlpha(true);
		}

		/**
		 * @brief Adds the three slices of one more layer, RGBA.
		 * @param side The side of a slice, in texels.
		 * @return bool False when a slice cannot be allocated.
		 */
		[[nodiscard]]
		bool
		addLayer (uint32_t side) noexcept
		{
			return
				albedo.emplace_back().initialize(side, side, PixelFactory::ChannelMode::RGBA) &&
				normal.emplace_back().initialize(side, side, PixelFactory::ChannelMode::RGBA) &&
				data.emplace_back().initialize(side, side, PixelFactory::ChannelMode::RGBA);
		}

		/** @brief Writes the last albedo slice: the colour of the image or of the file, an opaque alpha. */
		[[nodiscard]]
		bool
		composeAlbedo (const Layer & layer, SliceSources & sources) noexcept
		{
			auto & slice = albedo.back();

			if ( layer.albedo == nullptr )
			{
				return
					slice.fillChannel(Channel::Red, layer.albedoRed) &&
					slice.fillChannel(Channel::Green, layer.albedoGreen) &&
					slice.fillChannel(Channel::Blue, layer.albedoBlue) &&
					slice.fillChannel(Channel::Alpha, uint8_t{255});
			}

			const auto * pixels = sources.get(layer.albedo, true);

			return pixels != nullptr &&
				writeChannel(slice, Channel::Red, *pixels, Channel::Red, {}) &&
				writeChannel(slice, Channel::Green, *pixels, Channel::Green, {}) &&
				writeChannel(slice, Channel::Blue, *pixels, Channel::Blue, {}) &&
				slice.fillChannel(Channel::Alpha, uint8_t{255});
		}

		/** @brief Writes the last normal slice: X and Y, the only ones a normal map texture keeps; flat without an image. */
		[[nodiscard]]
		bool
		composeNormal (const Layer & layer, SliceSources & sources) noexcept
		{
			auto & slice = normal.back();

			if ( !slice.fillChannel(Channel::Blue, uint8_t{255}) || !slice.fillChannel(Channel::Alpha, uint8_t{255}) )
			{
				return false;
			}

			if ( layer.normal == nullptr )
			{
				return slice.fillChannel(Channel::Red, uint8_t{128}) && slice.fillChannel(Channel::Green, uint8_t{128});
			}

			const auto * pixels = sources.get(layer.normal, false);

			if ( pixels == nullptr )
			{
				return false;
			}

			/* A grey image is no normal map. */
			if ( pixels->colorCount< size_t >() < 3 )
			{
				return slice.fillChannel(Channel::Red, uint8_t{128}) && slice.fillChannel(Channel::Green, uint8_t{128});
			}

			return
				writeChannel(slice, Channel::Red, *pixels, Channel::Red, {}) &&
				writeChannel(slice, Channel::Green, *pixels, Channel::Green, {});
		}

		/** @brief Writes one channel of a data slice from its source: a channel of an image, or a constant. */
		[[nodiscard]]
		static
		bool
		writeSource (Pixmap8 & slice, Channel output, const ChannelSource & source, SliceSources & sources) noexcept
		{
			if ( source.image == nullptr )
			{
				return slice.fillChannel(output, source.constant);
			}

			const auto * pixels = sources.get(source.image, false);

			return pixels != nullptr && writeChannel(slice, output, *pixels, source.channel, {.factor = source.factor, .inverted = source.inverted});
		}

		/** @brief Writes the last data slice: occlusion, roughness, metalness, height. */
		[[nodiscard]]
		bool
		composeData (const Layer & layer, SliceSources & sources) noexcept
		{
			auto & slice = data.back();

			return
				writeSource(slice, Channel::Red, layer.occlusion, sources) &&
				writeSource(slice, Channel::Green, layer.roughness, sources) &&
				writeSource(slice, Channel::Blue, layer.metalness, sources) &&
				writeSource(slice, Channel::Alpha, layer.height, sources);
		}
	};

	LayeredResource::LayeredResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags) noexcept
		: AbstractSurface{serviceProvider, name, resourceFlags}
	{

	}

	LayeredResource::~LayeredResource ()
	{
		/* The sets first, before the array textures they point to (members of this class, destroyed before the level's). */
		this->destroy();
	}

	bool
	LayeredResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		/* One grey layer made of constants: nothing to read, nothing to resize. */
		m_sliceSize = 4;
		m_layers.clear();

		auto & layer = m_layers.emplace_back();
		layer.materialName = "(neutral)";
		layer.albedoRed = 128;
		layer.albedoGreen = 128;
		layer.albedoBlue = 128;
		layer.roughness.constant = toByte(SurfaceDefinition::DefaultRoughness);
		layer.metalness.constant = toByte(SurfaceDefinition::DefaultMetalness);
		layer.height.constant = NeutralHeight;

		this->finalize();

		return this->setLoadSuccess(true);
	}

	bool
	LayeredResource::load (const Json::Value & data) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( !data.isObject() )
		{
			TraceError{ClassId} << "The layered material '" << this->name() << "' is not a JSON object !";

			return this->setLoadSuccess(false);
		}

		if ( !this->parse(data) )
		{
			return this->setLoadSuccess(false);
		}

		this->finalize();

		return this->setLoadSuccess(true);
	}

	bool
	LayeredResource::parse (const Json::Value & data) noexcept
	{
		const auto refuse = [this] (const char * reason) {
			TraceError{ClassId} << "The layered material '" << this->name() << "' is refused: " << reason << " !";

			return false;
		};

		if ( data.isMember(JKSliceSize) )
		{
			const auto sliceSize = FastJSON::getValue< uint32_t >(data, JKSliceSize);

			if ( !sliceSize.has_value() || ( *sliceSize != 512U && *sliceSize != 1024U && *sliceSize != 2048U ) )
			{
				return refuse("its 'SliceSize' is 512, 1024 or 2048");
			}

			m_sliceSize = *sliceSize;
		}

		if ( data.isMember(JKBlendDepth) )
		{
			const auto blendDepth = FastJSON::getValue< float >(data, JKBlendDepth);

			if ( !blendDepth.has_value() || *blendDepth < 0.01F || *blendDepth > 1.0F )
			{
				return refuse("its 'BlendDepth' is a number from 0.01 to 1");
			}

			m_blendDepth = *blendDepth;
		}

		m_fields.clear();
		m_variationField = NoField;
		m_variationAmplitude = 0.0F;

		if ( const auto * reason = this->readStackOptions(data); reason != nullptr )
		{
			return refuse(reason);
		}

		if ( !data.isMember(JKLayers) || !data[JKLayers].isArray() || data[JKLayers].empty() )
		{
			return refuse("its 'Layers' is an array of one layer at least");
		}

		const auto & layers = data[JKLayers];

		if ( layers.size() > MaxLayers )
		{
			return refuse("it stacks more than 16 layers");
		}

		m_layers.clear();
		m_layers.reserve(layers.size());

		for ( Json::ArrayIndex index = 0; index < layers.size(); ++index )
		{
			if ( !this->parseLayer(index, layers[index]) )
			{
				return false;
			}
		}

		return true;
	}

	bool
	LayeredResource::parseLayer (size_t index, const Json::Value & node) noexcept
	{
		const auto refuse = [this, index] (const char * reason) {
			TraceError{ClassId} << "Layer " << index << " of the layered material '" << this->name() << "' is refused: " << reason << " !";

			return false;
		};

		if ( !node.isObject() )
		{
			return refuse("it is not a JSON object");
		}

		const auto materialName = FastJSON::getValue< std::string >(node, JKMaterial);

		if ( !materialName.has_value() || materialName->empty() )
		{
			return refuse("its 'Material' is not the name of a material");
		}

		/* The materials share one store: this class's container finds the file of a standard one. */
		const auto * container = this->serviceProvider().container< LayeredResource >();
		const auto filepath = container != nullptr ? container->localFilepath(*materialName) : std::nullopt;

		if ( !filepath.has_value() )
		{
			return refuse("its 'Material' is not a material of the store");
		}

		const auto root = FastJSON::getRootFromFile(*filepath);

		if ( !root.has_value() || !root->isObject() )
		{
			return refuse("the file of its material cannot be read");
		}

		/* NOTE: The keys of the two other kinds of the store: a material written in GLSL, another layered one. */
		if ( root->isMember("Source") || root->isMember("Parent") || root->isMember(JKLayers) )
		{
			return refuse("its 'Material' is not a standard material (a layer has no surface function and no layers of its own)");
		}

		SurfaceDefinition definition;

		if ( !definition.read(*root, *materialName) )
		{
			return refuse("the definition of its material is refused");
		}

		auto & layer = m_layers.emplace_back();
		layer.materialName = *materialName;

		if ( node.isMember(JKRepeat) )
		{
			const auto repeat = FastJSON::getValue< float >(node, JKRepeat);

			if ( !repeat.has_value() || *repeat <= 0.0F || *repeat > 4096.0F )
			{
				return refuse("its 'Repeat' is a number above 0, up to 4096");
			}

			layer.scale = {*repeat, *repeat};
		}

		if ( node.isMember(JKFarRepeat) )
		{
			/* NOTE: Read before the scale of the material's own textures is folded in: the ratio does not depend on it. */
			const auto farRepeat = FastJSON::getValue< float >(node, JKFarRepeat);
			const auto repeat = layer.scale.x();

			if ( !farRepeat.has_value() || *farRepeat <= 0.0F || *farRepeat >= repeat )
			{
				return refuse("its 'FarRepeat' is a number above 0 and under its 'Repeat'");
			}

			layer.farRatio = *farRepeat / repeat;
		}

		if ( !this->takeDefinition(index, definition, layer) )
		{
			return false;
		}

		if ( index == 0 )
		{
			/* What the physics and the sounds read: the ground's (one contact material per surface). */
			this->physicalMaterial() = definition.physicalMaterial();
		}

		if ( !node.isMember(JKRule) )
		{
			return true;
		}

		if ( index == 0 )
		{
			TraceWarning{ClassId} << "Layer 0 of the layered material '" << this->name() << "' is the ground, drawn everywhere: its 'Rule' is ignored.";

			return true;
		}

		return this->parseRule(index, node[JKRule], layer);
	}

	const char *
	LayeredResource::readStackOptions (const Json::Value & data) noexcept
	{
		if ( data.isMember(JKFarTileSize) )
		{
			const auto farTileSize = FastJSON::getValue< float >(data, JKFarTileSize);

			if ( !farTileSize.has_value() || *farTileSize < 0.005F || *farTileSize > 1.0F )
			{
				return "its 'FarTileSize' is a share of the height of the view, from 0.005 to 1";
			}

			m_farTileSize = *farTileSize;
		}

		if ( !data.isMember(JKVariation) )
		{
			return nullptr;
		}

		const auto & variation = data[JKVariation];

		if ( !variation.isObject() )
		{
			return "its 'Variation' is not a JSON object";
		}

		const auto amplitude = FastJSON::getValue< float >(variation, JKAmplitude);

		if ( !amplitude.has_value() || *amplitude < 0.0F || *amplitude > 1.0F )
		{
			return "its 'Variation' has an 'Amplitude' from 0 to 1";
		}

		m_variationAmplitude = *amplitude;

		return this->readField(variation, m_variationField);
	}

	const char *
	LayeredResource::readField (const Json::Value & node, uint8_t & index) noexcept
	{
		if ( !node.isObject() )
		{
			return "its noise is not a JSON object";
		}

		const auto scale = FastJSON::getValue< float >(node, JKScale);

		if ( !scale.has_value() || *scale <= 0.0F || *scale > 1.0e6F )
		{
			return "its noise has a 'Scale' in metres, above 0";
		}

		Field field;
		field.scale = *scale;

		if ( node.isMember(JKOctaves) )
		{
			const auto octaves = FastJSON::getValue< uint32_t >(node, JKOctaves);

			if ( !octaves.has_value() || *octaves < 1U || *octaves > MaxOctaves )
			{
				return "its noise has 'Octaves' from 1 to 4";
			}

			field.octaves = static_cast< uint8_t >(*octaves);
		}

		if ( node.isMember(JKSeed) )
		{
			const auto seed = FastJSON::getValue< uint32_t >(node, JKSeed);

			if ( !seed.has_value() || *seed > 65535U )
			{
				return "its noise has a 'Seed' from 0 to 65535";
			}

			field.seed = static_cast< uint16_t >(*seed);
		}

		for ( size_t known = 0; known < m_fields.size(); ++known )
		{
			if ( m_fields[known] == field )
			{
				index = static_cast< uint8_t >(known);

				return nullptr;
			}
		}

		if ( m_fields.full() )
		{
			return "the material already holds 8 different noises (a 'Scale', an 'Octaves' and a 'Seed' make one)";
		}

		index = static_cast< uint8_t >(m_fields.size());
		m_fields.push_back(field);

		return nullptr;
	}

	const char *
	LayeredResource::readTerm (const Json::Value & node, Term & term) noexcept
	{
		if ( !node.isObject() )
		{
			return "it is not a JSON object";
		}

		const auto typeName = FastJSON::getValue< std::string >(node, JKType).value_or("");

		if ( typeName == "Slope" )
		{
			term.type = TermType::Slope;
		}
		else if ( typeName == "Altitude" )
		{
			term.type = TermType::Altitude;
		}
		else if ( typeName == "Noise" )
		{
			term.type = TermType::Noise;
		}
		else
		{
			return "its 'Type' is 'Slope' (degrees), 'Altitude' (metres) or 'Noise' (from 0 to 1)";
		}

		const auto minimum = FastJSON::getValue< float >(node, JKMin);
		const auto maximum = FastJSON::getValue< float >(node, JKMax);

		if ( !minimum.has_value() || !maximum.has_value() || *minimum > *maximum )
		{
			return "its 'Min' and 'Max' are two numbers, the first not above the second";
		}

		term.minimum = *minimum;
		term.maximum = *maximum;

		for ( const auto & [key, feather] : {std::pair{JKFeatherMin, &term.featherMinimum}, std::pair{JKFeatherMax, &term.featherMaximum}} )
		{
			if ( !node.isMember(key) )
			{
				continue;
			}

			const auto value = FastJSON::getValue< float >(node, key);

			if ( !value.has_value() || *value < 0.0F )
			{
				return "its 'FeatherMin' and 'FeatherMax' are numbers, 0 or more";
			}

			*feather = *value;
		}

		if ( term.type == TermType::Noise )
		{
			/* The noise of such a term is written in the term itself. */
			return node.isMember(JKNoise) ? "a 'Noise' term is not moved by a 'Noise' of its own" : this->readField(node, term.field);
		}

		if ( !node.isMember(JKNoise) )
		{
			return nullptr;
		}

		const auto & noise = node[JKNoise];

		if ( !noise.isObject() )
		{
			return "its 'Noise' is not a JSON object";
		}

		const auto amplitude = FastJSON::getValue< float >(noise, JKAmplitude);

		if ( !amplitude.has_value() || *amplitude < 0.0F )
		{
			return "its 'Noise' has an 'Amplitude' of 0 or more, in the unit of the term";
		}

		term.amplitude = *amplitude;

		return this->readField(noise, term.field);
	}

	bool
	LayeredResource::parseRule (size_t index, const Json::Value & node, Layer & layer) noexcept
	{
		if ( !node.isArray() || node.size() > MaxTerms )
		{
			TraceError{ClassId} << "The 'Rule' of layer " << index << " of the layered material '" << this->name() << "' is an array of 8 terms at most !";

			return false;
		}

		for ( Json::ArrayIndex termIndex = 0; termIndex < node.size(); ++termIndex )
		{
			Term term;

			if ( const auto * reason = this->readTerm(node[termIndex], term); reason != nullptr )
			{
				TraceError{ClassId} << "Term " << termIndex << " of the rule of layer " << index << " of the layered material '" << this->name() << "' is refused: " << reason << " !";

				return false;
			}

			/* In capacity: the size of the array is checked above. */
			layer.rule.push_back(term);
		}

		return true;
	}

	std::shared_ptr< ImageResource >
	LayeredResource::requestImage (size_t index, const std::string & imageName) noexcept
	{
		auto * container = this->serviceProvider().container< ImageResource >();

		/* NOTE: An unknown name would give the default image, silently on the screen. */
		if ( container == nullptr || !container->isResourceExists(imageName) )
		{
			TraceError{ClassId} << "Layer " << index << " of the layered material '" << this->name() << "' is refused: '" << imageName << "' is not an image of the store !";

			return nullptr;
		}

		auto image = container->getResource(imageName);

		if ( image == nullptr || !this->addDependency(image) )
		{
			TraceError{ClassId} << "Layer " << index << " of the layered material '" << this->name() << "' is refused: the image '" << imageName << "' cannot be loaded !";

			return nullptr;
		}

		return image;
	}

	bool
	LayeredResource::takeDefinition (size_t index, const SurfaceDefinition & definition, Layer & layer) noexcept
	{
		Intake intake;
		intake.index = index;

		if ( !intake.takeImage(*this, definition, ComponentType::Albedo, layer.albedo) || !intake.takeImage(*this, definition, ComponentType::Normal, layer.normal) )
		{
			return false;
		}

		if ( const auto & albedo = definition.component(ComponentType::Albedo); albedo.filling == Filling::Color )
		{
			/* The colour of a file is written as is: the slice is read as sRGB, like a colour texture. */
			layer.albedoRed = toByte(albedo.color.red());
			layer.albedoGreen = toByte(albedo.color.green());
			layer.albedoBlue = toByte(albedo.color.blue());
		}

		layer.normalScale = layer.normal != nullptr ? definition.component(ComponentType::Normal).factor : 1.0F;

		/* The neutral values: what a channel holds when the material says nothing of it. */
		layer.occlusion.constant = 255;
		layer.roughness.constant = toByte(SurfaceDefinition::DefaultRoughness);
		layer.metalness.constant = toByte(SurfaceDefinition::DefaultMetalness);
		layer.height.constant = NeutralHeight;

		/* The height only says which layer wins at a border: its scale is the relief's, which a layer does not draw. */
		if ( !intake.takeChannel(*this, definition, ComponentType::AmbientOcclusion, layer.occlusion) ||
			!intake.takeChannel(*this, definition, ComponentType::Roughness, layer.roughness) ||
			!intake.takeChannel(*this, definition, ComponentType::Metalness, layer.metalness) ||
			!intake.takeImage(*this, definition, ComponentType::Displacement, layer.height.image) )
		{
			return false;
		}

		layer.roughness.inverted = layer.roughness.image != nullptr && definition.roughness().inverted;

		if ( layer.height.image != nullptr )
		{
			layer.height.channel = definition.component(ComponentType::Displacement).texture.sourceChannel;
		}

		if ( intake.textureScale.has_value() )
		{
			layer.scale = {layer.scale.x() * intake.textureScale->x(), layer.scale.y() * intake.textureScale->y()};
		}

		for ( const auto type : {ComponentType::AutoIllumination, ComponentType::Opacity, ComponentType::Reflection, ComponentType::Refraction, ComponentType::ClearCoat, ComponentType::Subsurface, ComponentType::Sheen, ComponentType::Anisotropy, ComponentType::Transmission, ComponentType::Iridescence} )
		{
			if ( definition.component(type).filling != Filling::None )
			{
				intake.ignore(to_cstring(type));
			}
		}

		if ( !intake.ignored.empty() )
		{
			TraceInfo{ClassId} << "Layer " << index << " ('" << layer.materialName << "') of the layered material '" << this->name() << "' does not take from its material: " << intake.ignored << ".";
		}

		return true;
	}

	void
	LayeredResource::finalize () noexcept
	{
		WordWriter words;
		words.values().reserve(4 * (2 + m_fields.size() + (m_layers.size() * (1 + (2 * MaxTerms)))));

		const bool twoScales = std::ranges::any_of(m_layers, [] (const Layer & layer) {
			return layer.farRatio > 0.0F;
		});

		static_cast< void >(words.push({m_blendDepth, static_cast< float >(m_layers.size()), m_farTileSize, m_farTileSize * 2.0F}));

		std::string code{Helpers};

		if ( !m_fields.empty() )
		{
			code += NoiseHelpers;
		}

		code +=
			"void surface (in SurfaceInput i, inout Surface s)" "\n"
			"{" "\n"
			"\t" "/* The derivatives are taken once, outside of every branch: a layer is only read where its mask is not 0. */" "\n"
			"\t" "const vec2 emDX = dFdx(i.uv);" "\n"
			"\t" "const vec2 emDY = dFdy(i.uv);" "\n"
			"\t" "const float emSlope = degrees(acos(clamp(i.worldNormal.y, -1.0, 1.0)));" "\n"
			"\t" "const float emAltitude = i.worldPosition.y;" "\n"
			"\t" "const float emDepth = emLayered[0].x;" "\n";

		if ( twoScales )
		{
			code +=
				"\t" "/* The narrow side of a pixel in the coordinates: across the view, where the repetition is counted. */" "\n"
				"\t" "const float emLateral = max(min(length(emDX), length(emDY)), 1.0e-12);" "\n"
				"\t" "const float emViewHeight = max(i.viewSize.y, 1.0);" "\n";
		}

		if ( !m_fields.empty() )
		{
			code += "\t" "const float emMetres = max(length(dFdx(i.worldPosition.xz)), length(dFdy(i.worldPosition.xz)));" "\n";
		}

		for ( size_t index = 0; index < m_fields.size(); ++index )
		{
			const auto & field = m_fields[index];

			code += "\t" "const float ";
			code += fieldName(index);
			code += " = emField(i.worldPosition.xz, emMetres, ";
			code += words.push({1.0F / field.scale, static_cast< float >(field.octaves), static_cast< float >(field.seed), 0.0F});
			code += ");" "\n";
		}

		const auto variation = m_variationField != NoField ? words.push({m_variationAmplitude, 0.0F, 0.0F, 0.0F}) : std::string{};

		code += '\n';

		for ( size_t index = 0; index < m_layers.size(); ++index )
		{
			const auto & layer = m_layers[index];

			LayerText text;
			text.index = index;
			text.twoScales = layer.farRatio > 0.0F;
			text.word = words.push({layer.scale.x(), layer.scale.y(), layer.normalScale, layer.farRatio});

			if ( index == 0 )
			{
				code += groundGLSL(text);

				continue;
			}

			for ( const auto & term : layer.rule )
			{
				if ( !text.mask.empty() )
				{
					text.mask += " * ";
				}

				text.mask += termGLSL(term, words);
			}

			if ( text.mask.empty() )
			{
				text.mask = "1.0";
			}

			code += coverGLSL(text);
		}

		code += "\n" "\t" "s.albedo = emAlbedo.rgb";

		if ( !variation.empty() )
		{
			code += " * (1.0 + " + variation + ".x * (2.0 * " + fieldName(m_variationField) + " - 1.0))";
		}

		code +=
			";" "\n"
			"\t" "s.normal = normalize(vec3(emNormal, sqrt(max(1.0 - dot(emNormal, emNormal), 0.0)) + 1.0e-4));" "\n"
			"\t" "s.ambientOcclusion = emData.r;" "\n"
			"\t" "s.roughness = emData.g;" "\n"
			"\t" "s.metalness = emData.b;" "\n"
			"}" "\n";

		m_surfaceGLSL = std::move(code);
		m_wordCount = static_cast< uint32_t >(words.values().size() / 4);
		m_codegenIdentity = std::hash< std::string >{}(m_surfaceGLSL);
		m_requirements = twoScales ? static_cast< uint16_t >(BaseRequirements | static_cast< uint16_t >(SurfaceProgram::Requirement::ViewSize)) : BaseRequirements;

		{
			const MutexLock lock{this->propertiesAccess()};

			m_values = std::move(words.values());
		}

		/* NOTE: The coordinates are only looked at with TextureEnabled (AbstractSurface::usingPrimaryTextureCoordinates());
		 * the keys of the programs read these flags with the others. */
		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);
		this->enableFlag(UseTangentSpace);
	}

	size_t
	LayeredResource::memoryOccupied () const noexcept
	{
		/* NOTE: The slices are counted by the array textures, which own them. */
		return sizeof(*this) + (m_layers.capacity() * sizeof(Layer)) + (static_cast< size_t >(m_wordCount) * 4 * sizeof(float)) + m_surfaceGLSL.capacity();
	}

	bool
	LayeredResource::samplesTexture (const TextureInterface * texture) const noexcept
	{
		const auto isIt = [texture] (const std::shared_ptr< TextureResource::Texture2DArray > & array) {
			return static_cast< const TextureInterface * >(array.get()) == texture;
		};

		return texture != nullptr && ( isIt(m_albedoArray) || isIt(m_normalArray) || isIt(m_dataArray) );
	}

	bool
	LayeredResource::composeLayer (size_t index, const Layer & layer, SliceSet & slices) const noexcept
	{
		if ( !slices.addLayer(m_sliceSize) )
		{
			TraceError{ClassId} << "Unable to allocate the slices of layer " << index << " of the layered material '" << this->name() << "' !";

			return false;
		}

		SliceSources sources{m_sliceSize};

		if ( !slices.composeAlbedo(layer, sources) || !slices.composeNormal(layer, sources) || !slices.composeData(layer, sources) )
		{
			TraceError{ClassId} << "Unable to compose the slices of layer " << index << " ('" << layer.materialName << "') of the layered material '" << this->name() << "' !";

			return false;
		}

		sources.release();

		return true;
	}

	std::shared_ptr< TextureResource::Texture2DArray >
	LayeredResource::createArray (Renderer & renderer, const std::stop_token & stopToken, ArrayUsage usage, SliceSet & slices) noexcept
	{
		auto * container = this->serviceProvider().container< TextureResource::Texture2DArray >();

		if ( container == nullptr )
		{
			TraceError{ClassId} << "No container of 2D array textures for the layered material '" << this->name() << "' !";

			return nullptr;
		}

		const auto arrayName = "Layered/" + this->name() + '/' + SliceSet::roleName(usage);

		auto array = container->getOrCreateResourceSync(arrayName, [&list = slices.of(usage), usage] (TextureResource::Texture2DArray & texture) {
			return SliceSet::stateUsage(texture, usage) && texture.load(std::move(list));
		});

		if ( array == nullptr || array->sliceCount() != m_layers.size() )
		{
			TraceError{ClassId} << "Unable to make the array texture '" << arrayName << "' of the layered material '" << this->name() << "' !";

			return nullptr;
		}

		if ( !array->isCreated() && !array->createTexture(renderer, stopToken) )
		{
			TraceError{ClassId} << "Unable to create the array texture '" << arrayName << "' of the layered material '" << this->name() << "' !";

			return nullptr;
		}

		return array;
	}

	bool
	LayeredResource::prepareCreation (Renderer & renderer, const std::stop_token & stopToken) noexcept
	{
		SliceSet slices;
		slices.albedo.reserve(m_layers.size());
		slices.normal.reserve(m_layers.size());
		slices.data.reserve(m_layers.size());

		for ( size_t index = 0; index < m_layers.size(); ++index )
		{
			if ( stopToken.stop_requested() || !this->composeLayer(index, m_layers[index], slices) )
			{
				return false;
			}
		}

		m_albedoArray = this->createArray(renderer, stopToken, ArrayUsage::Albedo, slices);
		m_normalArray = this->createArray(renderer, stopToken, ArrayUsage::Normal, slices);
		m_dataArray = this->createArray(renderer, stopToken, ArrayUsage::Data, slices);

		if ( m_albedoArray == nullptr || m_normalArray == nullptr || m_dataArray == nullptr )
		{
			return false;
		}

		TraceInfo{ClassId} << "The layered material '" << this->name() << "' holds " << m_layers.size() << " layer(s) in three array textures of " << m_sliceSize << " texels a side.";

		return true;
	}

	std::string
	LayeredResource::getSharedUniformBufferIdentifier () const noexcept
	{
		/* The size of the block: all the shared buffer and the layout depend on (three samplers, always). */
		return ClassId + std::to_string(m_wordCount) + "Words";
	}

	bool
	LayeredResource::declareDescriptorSetLayout (DescriptorSetLayout & layout, VkShaderStageFlags /*meshStages*/) const noexcept
	{
		if ( !layout.declareUniformBuffer(BlockBinding, VK_SHADER_STAGE_FRAGMENT_BIT) )
		{
			return false;
		}

		return
			layout.declareCombinedImageSampler(AlbedoBinding, VK_SHADER_STAGE_FRAGMENT_BIT) &&
			layout.declareCombinedImageSampler(NormalBinding, VK_SHADER_STAGE_FRAGMENT_BIT) &&
			layout.declareCombinedImageSampler(DataBinding, VK_SHADER_STAGE_FRAGMENT_BIT);
	}

	bool
	LayeredResource::writeDescriptorSet (DescriptorSet & descriptorSet, uint32_t region) const noexcept
	{
		const auto write = [this, &descriptorSet, region] (uint32_t binding, const TextureResource::Texture2DArray * array) {
			if ( array != nullptr && descriptorSet.writeCombinedImageSampler(binding, *array) )
			{
				return true;
			}

			TraceError{ClassId} << "Unable to write the array texture of binding " << binding << " to the descriptor set #" << region << " of layered material '" << this->name() << "' !";

			return false;
		};

		return write(AlbedoBinding, m_albedoArray.get()) && write(NormalBinding, m_normalArray.get()) && write(DataBinding, m_dataArray.get());
	}

	void
	LayeredResource::enableBlending (BlendingMode /*mode*/) noexcept
	{
		TraceWarning{ClassId} << "The layered material '" << this->name() << "' is opaque, the request of a blending is ignored !";
	}

	std::string
	LayeredResource::fragmentColor () const noexcept
	{
		return SurfaceProgram::SurfaceAlbedo;
	}

	Declaration::UniformBlock
	LayeredResource::getUniformBlock (uint32_t set, uint32_t binding) const noexcept
	{
		/* NOTE: For its size only: the GLSL of the block is written by declarationsGLSL(). */
		Declaration::UniformBlock block{set, binding, Declaration::MemoryLayout::Std140, UniformBlock::Type::ShaderMaterial, UniformBlock::Material};
		static_cast< void >(block.addArrayMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::EffectValues, m_wordCount));

		return block;
	}

	bool
	LayeredResource::setupLightGenerator (LightGenerator & lightGenerator) const noexcept
	{
		if ( !this->isCreated() )
		{
			TraceError{ClassId} << "The layered material '" << this->name() << "' is not created ! It can't configure the light generator.";

			return false;
		}

		SurfaceProgram::declareToLightGenerator(lightGenerator, this->surfaceDescription());

		return true;
	}

	bool
	LayeredResource::generateVertexShaderCode (Generator::Abstract & generator, AbstractVertexStage & vertexShader) const noexcept
	{
		if ( !this->isCreated() )
		{
			TraceError{ClassId} << "The layered material '" << this->name() << "' is not created ! It can't generate a vertex shader source code.";

			return false;
		}

		return SurfaceProgram::requestVertexInputs(generator, vertexShader, *this, this->surfaceDescription());
	}

	std::string
	LayeredResource::declarationsGLSL (uint32_t materialSet) const noexcept
	{
		const auto set = "layout(set = " + std::to_string(materialSet) + ", binding = ";

		std::string code =
			set + std::to_string(BlockBinding) + ", std140) uniform EmLayeredValues" "\n"
			"{" "\n"
			"\t" "vec4 emLayered[" + std::to_string(m_wordCount) + "];" "\n"
			"};" "\n" +
			set + std::to_string(AlbedoBinding) + ") uniform sampler2DArray emLayeredAlbedo;" "\n" +
			set + std::to_string(NormalBinding) + ") uniform sampler2DArray emLayeredNormal;" "\n" +
			set + std::to_string(DataBinding) + ") uniform sampler2DArray emLayeredData;" "\n";

		code += SurfaceProgram::structuresGLSL(this->surfaceDescription());
		code += m_surfaceGLSL;

		return code;
	}

	bool
	LayeredResource::generateFragmentShaderCode (Generator::Abstract & generator, LightGenerator & /*lightGenerator*/, FragmentShader & fragmentShader) const noexcept
	{
		if ( !this->isCreated() )
		{
			TraceError{ClassId} << "The layered material '" << this->name() << "' is not created ! It can't generate a fragment shader source code.";

			return false;
		}

		fragmentShader.setSuppliedCode(this->declarationsGLSL(generator.shaderProgram()->setIndex(SetType::PerModelLayer)));

		const auto description = this->surfaceDescription();

		return SurfaceProgram::writeSurfaceCall(generator, fragmentShader, description) && SurfaceProgram::writeSurfaceResults(generator, fragmentShader, description);
	}
}
