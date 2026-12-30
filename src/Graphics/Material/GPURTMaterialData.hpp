/*
 * src/Graphics/Material/GPURTMaterialData.hpp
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
#include <cstdint>
#include <memory>

/* Local inclusions for usages. */
#include "PixelFactory/Types.hpp"

namespace EmEn::Vulkan
{
	class TextureInterface;
}

namespace EmEn::Graphics::Material
{
	/** @brief Texture roles relevant for ray tracing reflections. */
	enum class EMEN_API RTTextureRole : uint8_t
	{
		Albedo = 0,
		Normal,
		Roughness,
		Metalness,
		Emission,
		Opacity
	};

	/**
	 * @brief Describes a texture to be registered for RT bindless access.
	 * @note The texture pointer is non-owning; the material owns the texture lifetime.
	 */
	struct EMEN_API RTTextureSlot
	{
		RTTextureRole role{RTTextureRole::Albedo};
		/** @brief Texel color channel a scalar role (roughness/metalness) reads — mirrors
		 * the raster component's source channel (glTF packed metallic-roughness: G/B). */
		Base::PixelFactory::Channel channel{Base::PixelFactory::Channel::Red};
		std::shared_ptr< Vulkan::TextureInterface > texture;
	};
	/**
	 * @brief GPU-side material data for ray tracing shaders (std430 layout).
	 * @note This is NOT a renderable material. It is a flat data struct used exclusively
	 *	   as an element in the RT Material SSBO. A material converts to this normalized PBR
	 *	   representation via Material::Interface::exportRTMaterialData().
	 *	   Only properties visible/useful in reflections are included.
	 */
	struct EMEN_API GPURTMaterialData
	{
		/* Base PBR properties. */
		std::array< float, 4 > albedo{0.5F, 0.5F, 0.5F, 1.0F};
		float roughness{0.5F};
		float metalness{0.0F};
		float ior{1.5F};
		float specularFactor{1.0F};

		/* Specular color tint (KHR_materials_specular). */
		std::array< float, 4 > specularColor{1.0F, 1.0F, 1.0F, 1.0F};

		/* Emission. */
		std::array< float, 4 > emissionColor{0.0F, 0.0F, 0.0F, 0.0F};
		float emissiveStrength{1.0F};

		/* Clear coat. */
		float clearCoatFactor{0.0F};
		float clearCoatRoughness{0.0F};

		/* Feature flags bitmask. */
		uint32_t flags{0};

		/* Bindless texture indices (-1 = no texture, use scalar value). */
		int32_t albedoTextureIndex{-1};
		int32_t normalTextureIndex{-1};
		int32_t roughnessTextureIndex{-1};
		int32_t metalnessTextureIndex{-1};
		int32_t emissionTextureIndex{-1};
		int32_t opacityTextureIndex{-1};

		/* Alpha-test threshold (0..1). When IsAlphaTest is set, hits where the sampled
		 * opacity (or albedo alpha if no opacity texture) is below this threshold are
		 * rejected by the RT trace shader (the ray continues past the hit). */
		float alphaCutoff{0.5F};

		/* Normal map intensity (matches the raster's NormalScale uniform): the decoded
		 * tangent-space normal's XY is scaled by this before renormalization. 1 = as
		 * authored. Occupies the former std430 padding slot (matBase+6.w in shaders). */
		float normalScale{1.0F};

		/* Where the table of the material begins in the scene's ray tables, in vec4 (Scenes::SceneMetaData): read only
		 * with a flag which says what the table holds (IsLayered). Written by the scene, never by the material. */
		uint32_t tableOffset{0};
		std::array< uint32_t, 3 > reserved{};

		/** @brief How many vec4 a record takes: RTMaterialStride of the ray programs (Effects/Shared/RTAlphaTestGLSL.hpp). */
		static constexpr uint32_t WordCount{8};

		/* Flag bits for the 'flags' field. */
		static constexpr uint32_t HasAlbedoTexture	   = 1U << 0;
		static constexpr uint32_t HasNormalTexture		= 1U << 1;
		static constexpr uint32_t HasRoughnessTexture	 = 1U << 2;
		static constexpr uint32_t HasMetalnessTexture	 = 1U << 3;
		static constexpr uint32_t HasEmissionTexture	  = 1U << 4;
		static constexpr uint32_t HasClearCoat			= 1U << 5;
		static constexpr uint32_t IsEmissive			  = 1U << 6;
		static constexpr uint32_t HasOpacityTexture	   = 1U << 7;
		static constexpr uint32_t IsAlphaTest			 = 1U << 8;
		/** @brief glTF `alphaMode = BLEND`. ⚠️ Rays treat it as a CUTOUT at
		 * RTBlendedCutoff, they cannot blend: a ray query confirms a hit or it does not.
		 * Without this flag a blended instance is an OPAQUE triangle for every ray — every
		 * transparent texel of a leaf card reflects, and a canopy becomes a solid sheet.
		 * Measured on Sponza's tree: the Reflections slot supplied 60 % of the foliage's
		 * luminance against 4.5 % of the stone's, and the leaves lost their greens. */
		static constexpr uint32_t IsBlended			   = 1U << 10;
		/** @brief The cutoff rays apply to a BLEND material, which declares none of its own.
		 * 0.5 is the industry default for turning a blend into a cutout. */
		static constexpr float RTBlendedCutoff{0.5F};
		/** @brief The roughness texture is a smoothness/gloss map: the sampled texel is
		 * inverted (1 - texel) before the factor applies — raster parity (m_invertRoughness). */
		static constexpr uint32_t RoughnessTexInverted	= 1U << 9;
		/** @brief The material is the visible FACE of light sources (StandardResource::setLightFace()): its emission
		 * is already counted by those lights, so no indirect-diffuse estimator re-emits it (RTGI, the irradiance probe
		 * volume). A reflection still shows it (RTR). Graphics doc 13-12 § 42. */
		static constexpr uint32_t IsLightFace			 = 1U << 11;
		/** @brief The material is a stack of layers (LayeredResource): its colour, roughness and metalness at a hit
		 * are what its table gives there (the rules of its layers, their means, their slices), never the scalars of
		 * the record, which hold the means of its ground for a program which does not read tables. */
		static constexpr uint32_t IsLayered				 = 1U << 12;

		/* Source color channel of the roughness/metalness texel, packed in the 'flags'
		 * field as 2-bit indices (0:R, 1:G, 2:B, 3:A) — mirrors the raster components'
		 * source channels so RT reflections shade a hit exactly like the raster does
		 * (glTF packed metallic-roughness: roughness = G, metalness = B).
		 * ⚠️ The GLSL side of this contract lives in the RTR effect shader — keep the
		 * shifts in sync (see Graphics/Effects/Framebuffer/RTR.cpp). */
		static constexpr uint32_t RoughnessChannelShift  = 16U;
		static constexpr uint32_t MetalnessChannelShift  = 18U;
		/** @brief The opacity texel's source channel (texture packing, graphics § 39: the opacity read from a packed
		 * albedo's A). ⚠️ Its GLSL side lives in the shared alpha test (Effects/Shared/RTAlphaTestGLSL.hpp). */
		static constexpr uint32_t OpacityChannelShift	= 20U;
		static constexpr uint32_t ChannelMask			 = 0x3U;
	};

	/* Verify struct size is a multiple of 16 bytes for std430 alignment. */
	static_assert(sizeof(GPURTMaterialData) == GPURTMaterialData::WordCount * (4 * sizeof(float)), "GPURTMaterialData is WordCount vec4, without padding (std430).");
}
