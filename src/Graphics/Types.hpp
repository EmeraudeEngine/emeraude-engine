/*
 * src/Graphics/Types.hpp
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
#include <cstddef> // IWYU pragma: keep (std::size_t: <cstdint> provides it with libstdc++ only)
#include <cstdint>
#include <array>
#include <limits>
#include <string>

/* Local inclusions for usages. */
#include "PixelFactory/Pixmap.hpp"

namespace EmEn::Graphics
{
	constexpr auto DefaultTextureCubemapName{"+DefaultTextureCubemap"};

	/* Common expressions. */
	constexpr auto NoneString{"None"};
	constexpr auto InvalidString{"Invalid"};

	/** @brief The type of rendering to sort a graphics pipeline. */
	enum class EMEN_API RenderTargetType : uint8_t
	{
		View,
		ShadowMap,
		ShadowCubemap,
		Texture,
		Cubemap,
		/** @brief The depth of the SELECTED instances alone, through the main camera (Graphics::SelectionDepthTarget):
		 * the source of the selection outline. Drawn with the depth-only shadow-casting programs, without their bias. */
		SelectionDepth
	};

	constexpr auto ViewString{"View"};
	constexpr auto ShadowMapString{"ShadowMap"};
	constexpr auto ShadowCubemapString{"ShadowCubemap"};
	constexpr auto TextureString{"Texture"};
	constexpr auto CubemapString{"Cubemap"};
	constexpr auto SelectionDepthString{"SelectionDepth"};

	/**
	 * @brief Converts a render target type enumeration value to the corresponding string.
	 * @param value The enumeration value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (RenderTargetType value) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param value The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (RenderTargetType value)
	{
		return {to_cstring(value)};
	}

	/** @brief Defines the render type to sort out what involves the rendering. */
	enum class EMEN_API RenderPassType : uint8_t
	{
		/* No light code. */
		SimplePass = 0,
		/* Split light pass code. */
		AmbientPass = 1,
		DirectionalLightPass = 2, /* Direct lighting. */
		DirectionalLightPassShadowMap = 3, /* Direct lighting + Shadow mapping (2d). */
		DirectionalLightPassCSM = 4, /* Direct lighting + Cascaded shadow mapping (2d). */
		DirectionalLightPassColorMap = 5, /* Direct lighting + Color projection mapping (2d). */
		DirectionalLightPassFull = 6, /* Direct lighting + Shadow mapping (2d) + Color projection mapping (2d). */
		DirectionalLightPassFullCSM = 7, /* Direct lighting + Cascaded shadow mapping (2d) + Color projection mapping (2d). */
		PointLightPass = 8, /* Direct lighting. */
		PointLightPassShadowMap = 9, /* Direct lighting + Shadow mapping (cube). */
		PointLightPassColorMap = 10, /* Direct lighting + Color projection mapping (cube). */
		PointLightPassFull = 11, /* Direct lighting + Shadow mapping (cube) + Color projection mapping (cube). */
		SpotLightPass = 12, /* Direct lighting. */
		SpotLightPassShadowMap = 14, /* Direct lighting + Shadow mapping (2d). */
		SpotLightPassColorMap = 13, /* Direct lighting + Color projection mapping (2d). */
		SpotLightPassFull = 15, /* Direct lighting + Shadow mapping (2d) + Color projection mapping (2d). */
		LineLightPass = 16, /* Direct lighting from a line (a polyline tube) integrated by LTC; no shadow. */
		/* Enum value for invalid type. */
		None = 17
	};

	constexpr auto MaxPassCount = static_cast< size_t >(RenderPassType::None);

	constexpr auto SimplePassString{"SimplePass"};
	constexpr auto AmbientPassString{"AmbientPass"};
	constexpr auto DirectionalLightPassString{"DirectionalLightPass"};
	constexpr auto DirectionalLightPassShadowMapString{"DirectionalLightPassShadowMap"};
	constexpr auto DirectionalLightPassCSMString{"DirectionalLightPassCSM"};
	constexpr auto DirectionalLightPassColorMapString{"DirectionalLightPassColorMap"};
	constexpr auto DirectionalLightPassFullString{"DirectionalLightPassFull"};
	constexpr auto DirectionalLightPassFullCSMString{"DirectionalLightPassFullCSM"};
	constexpr auto PointLightPassString{"PointLightPass"};
	constexpr auto PointLightPassShadowMapString{"PointLightPassShadowMap"};
	constexpr auto PointLightPassColorMapString{"PointLightPassColorMap"};
	constexpr auto PointLightPassFullString{"PointLightPassFull"};
	constexpr auto SpotLightPassString{"SpotLightPass"};
	constexpr auto SpotLightPassShadowMapString{"SpotLightPassShadowMap"};
	constexpr auto SpotLightPassColorMapString{"SpotLightPassColorMap"};
	constexpr auto SpotLightPassFullString{"SpotLightPassFull"};
	constexpr auto LineLightPassString{"LineLightPass"};

	/**
	 * @brief Converts a light pass type enumeration value to the corresponding string.
	 * @param value The enumeration value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (RenderPassType value) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param value The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (RenderPassType value)
	{
		return {to_cstring(value)};
	}

	/**
	 * @brief Converts a string to a light pass type enumeration value.
	 * @param value A reference to a string.
	 * @return RenderPassType
	 */
	[[nodiscard]]
	EMEN_API RenderPassType to_RenderPassType (const std::string & value) noexcept;

	/**
	 * @brief Returns whether a render pass type uses shadow mapping.
	 * @param value The render pass type.
	 * @return bool
	 */
	[[nodiscard]]
	constexpr bool
	renderPassUsesShadowMap (RenderPassType value) noexcept
	{
		switch ( value )
		{
			case RenderPassType::DirectionalLightPassShadowMap :
			case RenderPassType::DirectionalLightPassCSM :
			case RenderPassType::DirectionalLightPassFull :
			case RenderPassType::DirectionalLightPassFullCSM :
			case RenderPassType::PointLightPassShadowMap :
			case RenderPassType::PointLightPassFull :
			case RenderPassType::SpotLightPassShadowMap :
			case RenderPassType::SpotLightPassFull :
				return true;

			default:
				return false;
		}
	}

	/**
	 * @brief Returns whether a render pass type uses cascaded shadow mapping.
	 * @param value The render pass type.
	 * @return bool
	 */
	[[nodiscard]]
	constexpr bool
	renderPassUsesCSM (RenderPassType value) noexcept
	{
		return value == RenderPassType::DirectionalLightPassCSM || value == RenderPassType::DirectionalLightPassFullCSM;
	}

	/**
	 * @brief Returns whether a render pass type uses color projection mapping.
	 * @param value The render pass type.
	 * @return bool
	 */
	[[nodiscard]]
	constexpr bool
	renderPassUsesColorProjection (RenderPassType value) noexcept
	{
		switch ( value )
		{
			case RenderPassType::DirectionalLightPassColorMap :
			case RenderPassType::DirectionalLightPassFull :
			case RenderPassType::DirectionalLightPassFullCSM :
			case RenderPassType::PointLightPassColorMap :
			case RenderPassType::PointLightPassFull :
			case RenderPassType::SpotLightPassColorMap :
			case RenderPassType::SpotLightPassFull :
				return true;

			default:
				return false;
		}
	}

	/**
	 * @brief Returns whether the render pass type is an additive direct-lighting pass.
	 * @param value The enumeration value.
	 * @return bool
	 */
	[[nodiscard]]
	constexpr
	bool
	renderPassIsLightPass (RenderPassType value) noexcept
	{
		switch ( value )
		{
			case RenderPassType::DirectionalLightPass :
			case RenderPassType::DirectionalLightPassShadowMap :
			case RenderPassType::DirectionalLightPassCSM :
			case RenderPassType::DirectionalLightPassColorMap :
			case RenderPassType::DirectionalLightPassFull :
			case RenderPassType::DirectionalLightPassFullCSM :
			case RenderPassType::PointLightPass :
			case RenderPassType::PointLightPassShadowMap :
			case RenderPassType::PointLightPassColorMap :
			case RenderPassType::PointLightPassFull :
			case RenderPassType::SpotLightPass :
			case RenderPassType::SpotLightPassShadowMap :
			case RenderPassType::SpotLightPassColorMap :
			case RenderPassType::SpotLightPassFull :
			case RenderPassType::LineLightPass :
				return true;

			default:
				return false;
		}
	}

	/**
	 * @brief Returns whether the render pass type is the additive pass of a DIRECTIONAL light.
	 * @note Such a pass writes the reactive mask (a sun that carries a sea tells the temporal passes where its
	 * caustics move the light): its shaders and its pipelines both read this, so they agree by construction.
	 * @param value The enumeration value.
	 * @return bool
	 */
	[[nodiscard]]
	constexpr
	bool
	renderPassIsDirectionalLightPass (RenderPassType value) noexcept
	{
		return
			value == RenderPassType::DirectionalLightPass ||
			value == RenderPassType::DirectionalLightPassShadowMap ||
			value == RenderPassType::DirectionalLightPassCSM ||
			value == RenderPassType::DirectionalLightPassColorMap ||
			value == RenderPassType::DirectionalLightPassFull ||
			value == RenderPassType::DirectionalLightPassFullCSM;
	}

	/** @brief Defines the model matrices buffer type in video memory. */
	enum class EMEN_API ModelMatrixType : uint32_t
	{
		UniformBufferObject = 1,
		VertexBufferObject = 2,
		Invalid = std::numeric_limits< uint32_t >::max()
	};

	constexpr auto UniformBufferObjectString{"UniformBufferObject"};
	constexpr auto VertexBufferObjectString{"VertexBufferObject"};

	/**
	 * @brief Converts a model matrices type enumeration value to the corresponding string.
	 * @param value The enumeration value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (ModelMatrixType value) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param value The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (ModelMatrixType value)
	{
		return {to_cstring(value)};
	}

	/**
	 * @brief Converts a string to a model matrix type enumeration value.
	 * @param value A reference to a string.
	 * @return ModelMatrixType
	 */
	[[nodiscard]]
	EMEN_API ModelMatrixType to_ModelMatrixType (const std::string & value) noexcept;

	/** @brief Defines a filling type for a material surface. */
	enum class EMEN_API FillingType : uint32_t
	{
		Value = 0,
		Color = 1,
		Gradient = 2,
		Texture = 3,
		VolumeTexture = 4,
		Cubemap = 5,
		AnimatedTexture = 6,
		AlphaChannelAsValue = 7,
		Automatic = 8,
		None = std::numeric_limits< uint32_t >::max()
	};

	constexpr auto ValueString{"Value"};
	constexpr auto ColorString{"Color"};
	constexpr auto GradientString{"Gradient"};
	//constexpr auto TextureString{"Texture"}; // Already exists
	constexpr auto VolumeTextureString{"VolumeTexture"};
	//constexpr auto CubemapString{"Cubemap"}; // Already exists
	constexpr auto AnimatedTextureString{"AnimatedTexture"};
	constexpr auto AlphaChannelAsValueString{"AlphaChannelAsValue"};
	constexpr auto AutomaticTypeString{"Automatic"};

	/**
	 * @brief Converts a filling type enumeration value to the corresponding string.
	 * @param value The enumeration value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (FillingType value) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param value The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (FillingType value)
	{
		return {to_cstring(value)};
	}

	/**
	 * @brief Converts a string to a filling type enumeration value.
	 * @param value A reference to a string.
	 * @return FillingType
	 */
	[[nodiscard]]
	EMEN_API FillingType to_FillingType (const std::string & value) noexcept;

	/**
	 * @brief The fixed scale the WORLD caches store their radiance with: the high-precision render-to-texture probes
	 * and the irradiance probe volume (scene-colour pre-exposure, D7; owner decision 2026-10-24, k = 4).
	 * @note The main view stores nits × the frame's pre-exposure E_pre, which follows the camera; a world cache is
	 * read by every view and outlives any exposure, so it takes ONE scale instead. 2^-4 keeps an fp16 texel finite
	 * up to ~1.05e6 nits and normal down to ~1e-3 nits (UE's 4 EV default). A reader divides by it.
	 */
	constexpr auto WorldCacheScale{0.0625F};

	/**
	 * @brief Defines a blending operation mode.
	 * @note There is deliberately NO 'Screen' mode. The screen operator '1 - (1 - src)(1 - dst)'
	 * is only defined for source values inside [0,1]; the scene colour attachment is an
	 * unclamped VK_FORMAT_R16G16B16A16_SFLOAT holding LUMINANCE IN NITS × THE VIEW'S PRE-EXPOSURE
	 * (ViewMatricesInterface::setPreExposure()), so a self-illuminated surface feeds it values far
	 * above one. Expressed with fixed-function
	 * blending that operator needs dstColorBlendFactor = ONE_MINUS_SRC_COLOR, which Vulkan does
	 * not clamp on a floating-point attachment: an emissive sprite at 320 nits turned the factor
	 * into -319 and SUBTRACTED the background instead of screening it. Emissive surfaces
	 * composite with 'Add' — light adds. See ScreenBlendingString for the migration path.
	 */
	enum class EMEN_API BlendingMode : uint32_t
	{
		Normal = 0,
		Add = 1,
		Multiply = 2,
		None = std::numeric_limits< uint32_t >::max()
	};

	constexpr auto NormalBlendingString{"Normal"};
	constexpr auto AddBlendingString{"Add"};
	constexpr auto MultiplyBlendingString{"Multiply"};
	/** @brief LEGACY authoring value, kept ONLY so existing manifests keep loading: it maps to
	 * BlendingMode::Add with a warning. Never reintroduce it as a mode. */
	constexpr auto ScreenBlendingString{"Screen"};

	/**
	 * @brief Converts a blending mode enumeration value to the corresponding string.
	 * @param value The enumeration value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (BlendingMode value) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param value The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (BlendingMode value)
	{
		return {to_cstring(value)};
	}

	/**
	 * @brief Converts a string to a blending mode enumeration value.
	 * @param value A reference to a string.
	 * @return BlendingMode
	 */
	[[nodiscard]]
	EMEN_API BlendingMode to_BlendingMode (const std::string & value) noexcept;

	/** @brief Defines component type for material. */
	enum class EMEN_API ComponentType : uint32_t
	{
		Ambient = 0,
		Diffuse = 1,
		Specular = 2,
		Albedo = 3,
		AutoIllumination = 4,
		Opacity = 5,
		Normal = 6,
		Displacement = 7,
		Reflection = 8,
		Refraction = 9,
		Roughness = 10,
		Metalness = 11,
		AmbientOcclusion = 12,
		ClearCoat = 13,
		ClearCoatRoughness = 14,
		Subsurface = 15,
		SubsurfaceThickness = 16,
		Sheen = 17,
		Anisotropy = 18,
		Transmission = 19,
		Iridescence = 20,
		ClearCoatNormal = 21,
		ReflectivityMap = 22,
		/** @brief KHR_materials_specular's specularColorTexture — the RGB tint of the dielectric
		 * F0, a SEPARATE map from `Specular` (which carries the scalar factor in its A channel).
		 * glTF declares two textures for that one extension, so the material needs two slots. */
		SpecularColor = 23,
		/** @brief KHR_materials_iridescence's iridescenceThicknessTexture — the film thickness in
		 * its **G** channel, placing each texel between thicknessMinimum and thicknessMaximum.
		 * A SEPARATE map from `Iridescence` (which carries the factor in its R channel): glTF
		 * declares two textures for that one extension, so the material needs two slots. */
		IridescenceThickness = 24,
		/** @brief KHR_materials_volume's thicknessTexture — the volume thickness in its **G**
		 * channel, MULTIPLYING thicknessFactor. It is what makes a moulded glass refract unevenly:
		 * thick at the base, thin at the rim. */
		VolumeThickness = 25,
		/** @brief KHR_materials_sheen's sheenRoughnessTexture — the sheen roughness in its **A**
		 * channel. A SEPARATE map from `Sheen` (which carries the sheen colour in RGB): glTF
		 * declares two textures for that one extension, so the material needs two slots — even
		 * though an asset may, and SheenCloth does, pack both into the same image. */
		SheenRoughness = 26,
		Invalid = std::numeric_limits< uint32_t >::max()
	};

	constexpr auto AmbientString{"Ambient"};
	constexpr auto DiffuseString{"Diffuse"};
	constexpr auto SpecularString{"Specular"};
	constexpr auto AlbedoString{"Albedo"};
	constexpr auto AutoIlluminationString{"AutoIlluminationColor"};
	constexpr auto OpacityString{"Opacity"};
	constexpr auto NormalString{"Normal"};
	constexpr auto DisplacementString{"Displacement"};
	constexpr auto HeightString{"Height"};
	constexpr auto ReflectionString{"Reflection"};
	constexpr auto RefractionString{"Refraction"};
	constexpr auto RoughnessString{"Roughness"};
	constexpr auto MetalnessString{"Metalness"};
	constexpr auto AmbientOcclusionString{"AmbientOcclusion"};
	constexpr auto ClearCoatString{"ClearCoat"};
	constexpr auto ClearCoatRoughnessString{"ClearCoatRoughness"};
	constexpr auto SubsurfaceString{"Subsurface"};
	constexpr auto SubsurfaceThicknessString{"SubsurfaceThickness"};
	constexpr auto SheenString{"Sheen"};
	constexpr auto SheenRoughnessString{"SheenRoughness"};
	constexpr auto AnisotropyString{"Anisotropy"};
	constexpr auto TransmissionString{"Transmission"};
	constexpr auto IridescenceString{"Iridescence"};
	constexpr auto ClearCoatNormalString{"ClearCoatNormal"};
	constexpr auto ReflectivityMapString{"ReflectivityMap"};
	constexpr auto DispersionString{"Dispersion"};
	constexpr auto EmissiveStrengthString{"EmissiveStrength"};
	/** @brief Root-level material keys for the atmospheric response packed into the
	 * material-properties G-buffer A channel. Both default to 1.0 (fully affected). */
	constexpr auto FogResponseString{"FogResponse"};
	constexpr auto DoFMaskString{"DoFMask"};
	constexpr auto LightFaceString{"LightFace"};
	/** @brief Root-level material key: the post-process ambient occlusion response (1.0 = full, the default). */
	constexpr auto AOResponseString{"AOResponse"};
	constexpr auto SpecularKHRString{"Specular"};
	constexpr auto SpecularColorString{"SpecularColor"};
	constexpr auto IridescenceThicknessString{"IridescenceThickness"};
	constexpr auto VolumeThicknessString{"VolumeThickness"};

	/**
	 * @brief Converts a component type enumeration value to the corresponding string.
	 * @param value The enumeration value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (ComponentType value) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param value The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (ComponentType value)
	{
		return {to_cstring(value)};
	}

	/**
	 * @brief Converts a string to a component type enumeration value.
	 * @param value A reference to a string.
	 * @return ComponentType
	 */
	[[nodiscard]]
	EMEN_API ComponentType to_ComponentType (const std::string & value) noexcept;

	/** @brief Defines the way the data are structured inside the VBO/IBO. */
	enum class EMEN_API Topology : uint32_t
	{
		PointList = 0,
		LineLine = 1,
		LineStrip = 2,
		TriangleList = 3,
		TriangleStrip = 4,
		TriangleFan = 5,
		LineListWithAdjacency = 6,
		LineStripWithAdjacency = 7,
		TriangleListWithAdjacency = 8,
		TriangleStripWithAdjacency = 9,
		PatchList = 10,
		CustomData = 11,
		Invalid = std::numeric_limits< uint32_t >::max()
	};

	constexpr auto PointListString{"PointList"};
	constexpr auto LineLineString{"LineLine"};
	constexpr auto LineStripString{"LineStrip"};
	constexpr auto TriangleListString{"TriangleList"};
	constexpr auto TriangleStripString{"TriangleStrip"};
	constexpr auto TriangleFanString{"TriangleFan"};
	constexpr auto LineListWithAdjacencyString{"LineListWithAdjacency"};
	constexpr auto LineStripWithAdjacencyString{"LineStripWithAdjacency"};
	constexpr auto TriangleListWithAdjacencyString{"TriangleListWithAdjacency"};
	constexpr auto TriangleStripWithAdjacencyString{"TriangleStripWithAdjacency"};
	constexpr auto PatchListString{"PatchList"};
	constexpr auto CustomDataString{"CustomData"};

	/**
	 * @brief Converts a topology type enumeration value to the corresponding string.
	 * @param value The enumeration value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (Topology value) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param value The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (Topology value)
	{
		return {to_cstring(value)};
	}

	/**
	 * @brief Converts a string to a topology type enumeration value.
	 * @param value A reference to a string.
	 * @return Topology
	 */
	[[nodiscard]]
	EMEN_API Topology to_TopologyType (const std::string & value) noexcept;

	/** @brief Defines the way the geometry will be displayed on screen. */
	enum class EMEN_API PolygonMode : uint32_t
	{
		Fill = 0,
		Line = 1,
		Point = 2,
		FillRectangle = 3,
		Invalid = std::numeric_limits< uint32_t >::max()
	};

	constexpr auto FillString{"Fill"};
	constexpr auto LineString{"Line"};
	constexpr auto PointString{"Point"};
	constexpr auto FillRectangleString{"FillRectangle"};

	/**
	 * @brief Converts a polygon mode enumeration value to the corresponding string.
	 * @param value The enumeration value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (PolygonMode value) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param value The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (PolygonMode value)
	{
		return {to_cstring(value)};
	}

	/**
	 * @brief Converts a string to a polygon mode enumeration value.
	 * @param value A reference to a string.
	 * @return PolygonMode
	 */
	[[nodiscard]]
	EMEN_API PolygonMode to_PolygonMode (const std::string & value) noexcept;

	/** @brief Defines the culling face method. */
	enum class EMEN_API CullingMode : uint32_t
	{
		None = 0U,
		Back = 1U,
		Front = 2U,
		Both = 3U,
		Invalid = std::numeric_limits< uint32_t >::max()
	};

	//constexpr auto NoneString{"None"}; // Already exists
	constexpr auto BackString{"Back"};
	constexpr auto FrontString{"Front"};
	constexpr auto BothString{"Both"};
	//constexpr auto InvalidString{"Invalid"}; // Already exists

	/**
	 * @brief Converts a culling mode enumeration value to the corresponding string.
	 * @param value The enumeration value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (CullingMode value) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param value The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (CullingMode value)
	{
		return {to_cstring(value)};
	}

	/**
	 * @brief Converts a string to a culling mode enumeration value.
	 * @param value A reference to a string.
	 * @return CullingMode
	 */
	[[nodiscard]]
	EMEN_API CullingMode to_CullingMode (const std::string & value) noexcept;

	/** @brief Defines a buffer type in a framebuffer. */
	enum class EMEN_API BufferType : uint32_t
	{
		ColorBuffer = 0,
		DepthBuffer = 1,
		StencilBuffer = 2,
		Invalid = std::numeric_limits< uint32_t >::max()
	};

	constexpr auto ColorBufferString{"ColorBuffer"};
	constexpr auto DepthBufferString{"DepthBuffer"};
	constexpr auto StencilBufferString{"StencilBuffer"};

	/**
	 * @brief Converts a buffer type enumeration value to the corresponding string.
	 * @param value The enumeration value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (BufferType value) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param value The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (BufferType value)
	{
		return {to_cstring(value)};
	}

	/**
	 * @brief Converts a string to a buffer type enumeration value.
	 * @param value A reference to a string.
	 * @return BufferType
	 */
	[[nodiscard]]
	EMEN_API BufferType to_BufferType (const std::string & value) noexcept;

	/** @brief UBO alignment for matrix. */
	constexpr auto Matrix4Alignment{16UL};
	/** @brief UBO alignment for vector. */
	constexpr auto VectorAlignment{4UL};

	/** @brief Defines vertex attribute types. */
	enum class EMEN_API VertexAttributeType : std::uint8_t
	{
		Position = 0U,
		Tangent = 1U,
		Binormal = 2U,
		Normal = 3U,
		Primary2DTextureCoordinates = 4U,
		Primary3DTextureCoordinates = 5U,
		Secondary2DTextureCoordinates = 6U,
		Secondary3DTextureCoordinates = 7U,
		VertexColor = 8U,
		ModelMatrixR0 = 9U,
		ModelMatrixR1 = 10U,
		ModelMatrixR2 = 11U,
		ModelMatrixR3 = 12U,
		NormalModelMatrixR0 = 13U,
		NormalModelMatrixR1 = 14U,
		NormalModelMatrixR2 = 15U,
		ModelPosition = 16U,
		ModelScaling = 17U,
		BoneInfluence = 18U,
		BoneWeight = 19U,
		PreviousModelMatrixR0 = 20U,
		PreviousModelMatrixR1 = 21U,
		PreviousModelMatrixR2 = 22U,
		PreviousModelMatrixR3 = 23U
	};

	constexpr auto PositionString{"Position"};
	constexpr auto TangentString{"Tangent"};
	constexpr auto BinormalString{"Binormal"};
	//constexpr auto NormalString{"Normal"}; // Already exists
	constexpr auto VertexColorString{"VertexColor"};
	constexpr auto Primary2DTextureCoordinatesString{"Primary2DTextureCoordinates"};
	constexpr auto Primary3DTextureCoordinatesString{"Primary3DTextureCoordinates"};
	constexpr auto Secondary2DTextureCoordinatesString{"Secondary2DTextureCoordinates"};
	constexpr auto Secondary3DTextureCoordinatesString{"Secondary3DTextureCoordinates"};
	constexpr auto ModelMatrixString{"ModelMatrix"};
	constexpr auto NormalModelMatrixString{"NormalModelMatrix"};
	constexpr auto PreviousModelMatrixString{"PreviousModelMatrix"};
	constexpr auto ModelPositionString{"ModelPosition"};
	constexpr auto ModelScalingString{"ModelScaling"};
	constexpr auto BoneInfluenceString{"BoneInfluence"};
	constexpr auto BoneWeightString{"BoneWeight"};

	/**
	 * @brief Converts a vertex attribute type enumeration value to the corresponding string.
	 * @param value The enumeration value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (VertexAttributeType value) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param value The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (VertexAttributeType value)
	{
		return {to_cstring(value)};
	}

	/**
	 * @brief Converts a string to a vertex attribute type enumeration value.
	 * @param value A reference to a string.
	 * @return VertexAttributeType
	 */
	[[nodiscard]]
	EMEN_API VertexAttributeType to_VertexAttributeType (const std::string & value) noexcept;

	/**
	 * @brief Returns the attribute type size (number of element).
	 * @param type The type of attribute.
	 * @return uint32_t
	 */
	[[nodiscard]]
	constexpr
	uint32_t
	getAttributeSize (VertexAttributeType type) noexcept
	{
		switch ( type )
		{
			case VertexAttributeType::VertexColor :
			/* NOTE: mat4 is four successive vec4 */
			case VertexAttributeType::ModelMatrixR0 :
			case VertexAttributeType::ModelMatrixR1 :
			case VertexAttributeType::ModelMatrixR2 :
			case VertexAttributeType::ModelMatrixR3 :
			case VertexAttributeType::PreviousModelMatrixR0 :
			case VertexAttributeType::PreviousModelMatrixR1 :
			case VertexAttributeType::PreviousModelMatrixR2 :
			case VertexAttributeType::PreviousModelMatrixR3 :
			case VertexAttributeType::BoneInfluence :
			case VertexAttributeType::BoneWeight :
				return 4;

			case VertexAttributeType::Position :
			case VertexAttributeType::Tangent :
			case VertexAttributeType::Binormal :
			case VertexAttributeType::Normal :
			case VertexAttributeType::Primary3DTextureCoordinates :
			case VertexAttributeType::Secondary3DTextureCoordinates :
			/* NOTE: mat3 is three successive vec3 */
			case VertexAttributeType::NormalModelMatrixR0 :
			case VertexAttributeType::NormalModelMatrixR1 :
			case VertexAttributeType::NormalModelMatrixR2 :
			case VertexAttributeType::ModelPosition :
			case VertexAttributeType::ModelScaling :
				return 3;

			case VertexAttributeType::Primary2DTextureCoordinates :
			case VertexAttributeType::Secondary2DTextureCoordinates :
				return 2;
		}

		return 0;
	}

	/** @brief Defines cubemap faces. */
	enum class EMEN_API CubemapFace : std::uint8_t
	{
		PositiveX = 0,
		NegativeX = 1,
		PositiveY = 2,
		NegativeY = 3,
		PositiveZ = 4,
		NegativeZ = 5
	};

	constexpr auto PositiveXString{"PositiveX"};
	constexpr auto NegativeXString{"NegativeX"};
	constexpr auto PositiveYString{"PositiveY"};
	constexpr auto NegativeYString{"NegativeY"};
	constexpr auto PositiveZString{"PositiveZ"};
	constexpr auto NegativeZString{"NegativeZ"};

	static auto constexpr CubemapFaceCount{6UL};

	static constexpr std::array< const char * const, CubemapFaceCount > CubemapFaceNames{
		PositiveXString, NegativeXString,
		PositiveYString, NegativeYString,
		PositiveZString, NegativeZString
	};

	using CubemapPixmaps = std::array< Base::PixelFactory::Pixmap< uint8_t >, CubemapFaceCount >;

	/**
	 * @brief Converts a cubemap face enumeration value to the corresponding string.
	 * @param value The enumeration value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (CubemapFace value) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param value The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (CubemapFace value)
	{
		return {to_cstring(value)};
	}

	/**
	 * @brief Converts a string to a cubemap face enumeration value.
	 * @param value A reference to a string.
	 * @return CubemapFace
	 */
	[[nodiscard]]
	EMEN_API CubemapFace to_CubemapFace (const std::string & value) noexcept;

	static constexpr std::array< CubemapFace, 6 > CubemapFaceIndexes = {{
		CubemapFace::PositiveX, CubemapFace::NegativeX,
		CubemapFace::PositiveY, CubemapFace::NegativeY,
		CubemapFace::PositiveZ, CubemapFace::NegativeZ
	}};

	/** @brief Defines sampler filter quality. */
	enum class EMEN_API FilterQuality : uint8_t
	{
		None,
		Custom,
		Linear,
		Bilinear,
		Trilinear
	};

	constexpr auto CustomString{"Custom"};
	constexpr auto LinearString{"Linear"};
	constexpr auto BilinearString{"Bilinear"};
	constexpr auto TrilinearString{"Trilinear"};

	/**
	 * @brief Converts a filter quality enumeration value to the corresponding string.
	 * @param value The enumeration value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (FilterQuality value) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param value The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (FilterQuality value)
	{
		return {to_cstring(value)};
	}

	/**
	 * @brief Converts a string to a filter quality enumeration value.
	 * @param value A reference to a string.
	 * @return FilterQuality
	 */
	[[nodiscard]]
	EMEN_API FilterQuality to_FilterQuality (const std::string & value) noexcept;

	/**
	 * @brief The "point to" enumeration following the Vulkan default world axis.
	 */
	enum class EMEN_API PointTo : uint8_t
	{
		/** @brief Point to following the X+ axis (right) = {1, 0, 0}. */
		PositiveX = 0,
		/** @brief Point to following the X- axis (left) = {-1, 0, 0}. */
		NegativeX = 1,
		/** @brief Point to following the Y+ axis (bottom) = {0, 1, 0}. */
		PositiveY = 2,
		/** @brief Point to following the Y- axis (up) = {0, -1, 0}. */
		NegativeY = 3,
		/** @brief Point to following the Z+ axis (front) = {0, 0, 1}. */
		PositiveZ = 4,
		/** @brief Point to following the Z- axis (back, in screen depth) = {0, 0, -1}. */
		NegativeZ = 5
	};

	/**
	 * @brief The Shape enum.
	 */
	enum class EMEN_API ShapeType : uint8_t
	{
		Custom,
		Triangle,
		Quad,
		Cube,
		Sphere,
		GeodesicSphere,
		Cylinder,
		Cone,
		Disk,
		Torus,
		Tetrahedron,
		Hexahedron,
		Octahedron,
		Dodecahedron,
		Icosahedron,
		Arrow,
		Axis
	};

	//constexpr auto CustomString{"Custom"}; // Already exists
	constexpr auto TriangleString{"ShapeTriangle"};
	constexpr auto QuadString{"Quad"};
	constexpr auto CubeString{"Cube"};
	constexpr auto SphereString{"Sphere"};
	constexpr auto GeodesicSphereString{"GeodesicSphere"};
	constexpr auto CylinderString{"Cylinder"};
	constexpr auto ConeString{"Cone"};
	constexpr auto DiskString{"Disk"};
	constexpr auto TorusString{"Torus"};
	constexpr auto TetrahedronString{"Tetrahedron"};
	constexpr auto HexahedronString{"Hexahedron"};
	constexpr auto OctahedronString{"Octahedron"};
	constexpr auto DodecahedronString{"Dodecahedron"};
	constexpr auto IcosahedronString{"Icosahedron"};
	constexpr auto ArrowString{"Arrow"};
	constexpr auto AxisString{"Axis"};

	/**
	 * @brief Converts a shape type enumeration value to the corresponding string.
	 * @param value The enumeration value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (ShapeType value) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param value The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (ShapeType value)
	{
		return {to_cstring(value)};
	}

	/**
	 * @brief Converts a string to a filter quality enumeration value.
	 * @param value A reference to a string.
	 * @return FilterQuality
	 */
	[[nodiscard]]
	EMEN_API ShapeType to_ShapeType (const std::string & value) noexcept;

	/**
	 * @brief Light type enumeration.
	 */
	enum class EMEN_API LightType : uint8_t
	{
		Directional = 0,
		Point = 1,
		Spot = 2,
		/** @brief A line: a polyline tube of emitting surface (Scenes::Component::LineLight), integrated by LTC. */
		Line = 3
	};

	constexpr auto DirectionalLightString{"DirectionalLight"};
	constexpr auto PointLightString{"PointLight"};
	constexpr auto SpotLightString{"SpotLight"};
	constexpr auto LineLightString{"LineLight"};

	/**
	 * @brief Returns a C-String version of the enum value.
	 * @param type The enum value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (LightType type) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param type The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (LightType type) noexcept
	{
		return {to_cstring(type)};
	}

	/**
	 * @brief Light type enumeration.
	 */
	enum class EMEN_API AntiAliasingType : uint8_t
	{
		/** @brief Multi-Sample Anti-Aliasing.
		 * @note Slow */
		MSAA = 0,
		/** @brief SuperSampling Anti-Aliasing.
		 * @note Slow */
		SSAA = 1,
		/** @brief Temporal Approximate Anti-Aliasing
		 * @note Medium */
		TXAA = 2,
		/** @brief Fast Approximate Anti-Aliasing
		 * @note Fast */
		FXAA = 3,
		/** @brief Subpixel Morphological Anti-Aliasing
		 * @note Fast */
		SMAA = 4,
		/** @brief Temporal Anti-Aliasing
		 * @note Fast */
		TAA = 5
	};

	constexpr auto MSAAString{"MSAA"};
	constexpr auto SSAAString{"SSAA"};
	constexpr auto TXAAString{"TXAA"};
	constexpr auto FXAAString{"FXAA"};
	constexpr auto SMAAString{"SMAA"};
	constexpr auto TAAString{"TAA"};

	/**
	 * @brief Returns a C-String version of the enum value.
	 * @param type The enum value.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (AntiAliasingType type) noexcept;

	/**
	 * @brief Returns a string version of the enum value.
	 * @param type The enum value.
	 * @return std::string
	 */
	[[nodiscard]]
	EMEN_API inline
	std::string
	to_string (AntiAliasingType type) noexcept
	{
		return {to_cstring(type)};
	}

	/**
	 * @brief Vertex color generation mode.
	 */
	enum class EMEN_API VertexColorGenMode : uint8_t
	{
		UseGlobalColor = 0,
		UseColorMap = 1,
		UseRandom = 2,
		GenerateFromCoords = 3
	};

	/**
	 * @brief Custom screen resolution.
	 */
	enum class EMEN_API ScreenResolutionCustom : uint8_t
	{
		/** @brief 352x288 (?:?). */
		CIF,
		/** @brief 480x320 (3:2) */
		HVGA,
		/** @brief 800x480 (5:3) */
		WVGA,
		/** @brief 1024x600 (?:?). */
		WSVGA,
		/** @brief 1280x768 (5:3) */
		WXGA,
		/** @brief 1280x1024 (5:4). */
		SXGA,
		/** @brief 1920x1920 (1:1) */
		SQFHD,
		/** @brief 2560x2048 (5:4). */
		QSXGA,
		/** @brief 3200x2048 (?:?). */
		WQSXGA
	};

	/**
	 * @brief Standard 4:3 screen resolution.
	 */
	enum class EMEN_API ScreenResolution4_3: uint8_t
	{
		/** @brief 320x240. */
		QVGA,
		/** @brief 384x288. */
		SIF,
		/** @brief 640x480. */
		VGA,
		/** @brief 768x576. */
		PAL,
		/** @brief 800x600. */
		SVGA,
		/** @brief 1024x768. */
		XGA,
		/** @brief 1152x864. */
		XGAPlus,
		/** @brief 1280x960. */
		QuadVGA,
		/** @brief 1400x1050. */
		SXGAPlus,
		/** @brief 1600x1200. */
		UXGA,
		/** @brief 2048x1536. */
		QXGA,
		/** @brief 3200x2400. */
		QUXGA
	};

	/**
	 * @brief Standard 16:10 screen resolution.
	 */
	enum class EMEN_API ScreenResolution16_10 : uint8_t
	{
		/** @brief 320x200. */
		CGA,
		/** @brief 1280x800. */
		WXGA,
		/** @brief 1440x900. */
		WXGAPlus,
		/** @brief 1680x1050. */
		WSXGAPlus,
		/** @brief 1920x1200. */
		WUXGA,
		/** @brief 2560x1600. */
		WQXGA,
		/** @brief 3840x2400. */
		WQUXGA
	};

	/**
	 * @brief Standard 16:9 screen resolution.
	 */
	enum class EMEN_API ScreenResolution16_9 : uint8_t
	{
		/** @brief 854x480 (NTSC, 480p) */
		FWVGA,
		/** @brief 720x480 (480p). */
		Standard,
		/** @brief 1024x576 (PAL, 576p) */
		WSVGA,
		/** @brief 1280x720 (HD Ready, 720p). */
		HD,
		/** @brief 1366x768. */
		FWXGA,
		/** @brief 1600x900. */
		WSXGA,
		/** @brief 1920x1080 (FullHD, 1080p). */
		FullHD,
		/** @brief 2560x1440. */
		WQHD,
		/** @brief 3840x2160 (UHD, 4K, 2160p). */
		UHD4K,
		/** @brief 5120x2880 (UHD, 4K, 2880p). */
		UHD5K,
		/** @brief 7680x4320 (UHD, 8K, 4320p). */
		UHD8K
	};

	/**
	 * @brief Standard 17:9 screen resolution.
	 */
	enum class EMEN_API ScreenResolution17_9 : uint8_t
	{
		/** @brief 2048x1080. */
		DCI2K,
		/** @brief 4096x2160. */
		DCI4K,
		/** @brief 8192x4320. */
		FullFormat8K
	};

	/**
	 * @brief Standard 21:9 (7:3) screen resolution.
	 */
	enum class EMEN_API ScreenResolution21_9 : uint8_t
	{
		/** @brief 2560x1080. */
		UWFHD,
		/** @brief 3440x1440. */
		UWQHD,
		/** @brief 5120x2160. */
		Ultrawide5K
	};
}
