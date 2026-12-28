/*
 * src/Graphics/Material/SurfaceDefinition.hpp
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
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions for usages. */
#include "Math/Vector.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/Types.hpp"
#include "Graphics/TextureResource/StoreTexture.hpp"
#include "Graphics/Types.hpp"
#include "Physics/PhysicalMaterial.hpp"

namespace EmEn::Graphics::Material
{
	/**
	 * @brief What a material file says of a surface, read once and held as plain data: names, usages, sampling options
	 * and factors. Nothing of the video memory, no texture requested, no resource touched.
	 * @note Owner decisions, 2026-12-28. It is the ONLY reader of the standard material format: the standard material
	 * applies a definition, the layered material reads one per layer. The conversions of the older formats are done here
	 * ('Diffuse' read as the albedo, 'Specular' as an inverted roughness, 'Shininess' as a glossiness), so every reader
	 * gets the same normalised description. It describes the WHOLE format; a reader says what it takes.
	 * @note A value the file does not give is the format's default, held here (the Default* constants): two readers
	 * cannot answer differently to the same silent file. An optional stays only where the ABSENCE decides a behaviour.
	 * @note Layout: one trunk per ComponentType (filling, value, colour, texture declaration, factor), and one small
	 * structure per function for the factors of its own.
	 * @note Equivalent elsewhere: the material attributes a layer of Unreal Engine 5 carries (the whole set), and the
	 * fixed base of a layer of Unity HDRP's LayeredLit (a subset).
	 */
	class EMEN_API SurfaceDefinition final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SurfaceDefinition"};

			/** @brief The number of slots of the component table: one per ComponentType. */
			static constexpr size_t ComponentCount{27};

			/* The format's defaults: what a file that says nothing is worth. */
			static constexpr auto DefaultAlbedoColor{Base::PixelFactory::White};
			static constexpr auto DefaultRoughness{0.5F};
			static constexpr auto DefaultMetalness{0.0F};
			static constexpr auto DefaultTextureFactor{1.0F}; /* The multiplying factor of a texture: neutral. */
			static constexpr auto DefaultNormalScale{1.0F};
			static constexpr auto DefaultSpecularFactor{1.0F}; /* KHR_materials_specular: scales dielectric F0 (1.0 = unchanged). */
			static constexpr auto DefaultIOR{1.5F}; /* Standard IOR for glass. */
			static constexpr auto DefaultIBLIntensity{1.0F}; /* Full IBL contribution by default. */
			static constexpr auto DefaultAutoIlluminationColor{Base::PixelFactory::Black};
			static constexpr auto DefaultAutoIlluminationAmount{0.0F}; /* Disabled by default. */
			static constexpr auto DefaultAOIntensity{1.0F}; /* Full AO contribution by default. */
			static constexpr auto DefaultClearCoatFactor{0.0F}; /* No clear coat by default. */
			static constexpr auto DefaultClearCoatRoughness{0.0F}; /* Mirror-smooth coat by default. */
			static constexpr auto DefaultSubsurfaceIntensity{0.0F}; /* No SSS by default. */
			static constexpr auto DefaultSubsurfaceRadius{1.0F}; /* Default scatter distance. */
			static constexpr Base::PixelFactory::Color< float > DefaultSubsurfaceColor{1.0F, 0.2F, 0.1F, 1.0F}; /* Reddish (skin-like). */
			static constexpr Base::PixelFactory::Color< float > DefaultSheenColor{0.0F, 0.0F, 0.0F, 1.0F}; /* Black = disabled. */
			static constexpr auto DefaultSheenRoughness{0.5F}; /* Mid-roughness (fabric-like). */
			static constexpr auto DefaultAnisotropy{0.0F}; /* No anisotropy by default (isotropic). */
			static constexpr auto DefaultAnisotropyTextureFactor{0.5F}; /* The factor of an anisotropy texture without a 'Value' key. */
			static constexpr auto DefaultAnisotropyRotation{0.0F}; /* No rotation (tangent direction). */
			static constexpr auto DefaultTransmissionFactor{0.0F}; /* No transmission by default (opaque). */
			static constexpr Base::PixelFactory::Color< float > DefaultAttenuationColor{1.0F, 1.0F, 1.0F, 1.0F}; /* White = no absorption. */
			static constexpr auto DefaultAttenuationDistance{1.0F}; /* 1 meter for full attenuation. */
			static constexpr auto DefaultThicknessFactor{1.0F}; /* Default material thickness. */
			static constexpr auto DefaultHeightScale{0.02F}; /* Parallax occlusion mapping depth, in UV units. */
			static constexpr auto DefaultIridescenceFactor{0.0F}; /* No iridescence by default. */
			static constexpr auto DefaultIridescenceIOR{1.3F}; /* Thin film IOR (soap bubble ~1.3). */
			static constexpr auto DefaultIridescenceThicknessMin{100.0F}; /* Min thin film thickness in nm. */
			static constexpr auto DefaultIridescenceThicknessMax{400.0F}; /* Max thin film thickness in nm. */
			static constexpr auto DefaultDispersion{0.0F}; /* No chromatic dispersion (0.0 = off). */
			static constexpr Base::PixelFactory::Color< float > DefaultSpecularColor{1.0F, 1.0F, 1.0F, 1.0F}; /* White = no tint (pass-through). */
			static constexpr auto DefaultEmissiveStrength{1.0F}; /* KHR_materials_emissive_strength: HDR multiplier (1.0 = pass-through). */
			static constexpr auto DefaultOpacity{1.0F}; /* Fully opaque; also the multiplicative identity when a texture drives the component. */
			static constexpr auto DefaultReflectionAmount{1.0F}; /* Neutral: the BRDF controls the mix (artistic override, D2). */
			static constexpr auto DefaultRefractionAmount{1.0F}; /* Neutral: Fresnel controls the mix (artistic override, D2). */
			static constexpr auto DefaultFogResponse{1.0F}; /* Fully affected by the atmospheric fog. */
			static constexpr auto DefaultAOResponse{1.0F}; /* Fully affected by the post-process ambient occlusion. */
			static constexpr auto DefaultDoFMask{1.0F}; /* Fully affected by the depth of field. */

			/** @brief How a component is filled, once the file's types are normalised. */
			enum class Filling : uint8_t
			{
				/** @brief The file does not declare the component. */
				None,
				/** @brief One number (Component::value). */
				Value,
				/** @brief One colour (Component::color). */
				Color,
				/** @brief A texture of the store (Component::texture), multiplied by Component::factor. */
				Texture,
				/** @brief Taken from the scene at render time (the environment cubemap: reflection, refraction). */
				Automatic
			};

			/** @brief A texture as a file declares it: which one, read how. Nothing is requested from the store. */
			struct TextureDeclaration final
			{
				/** @brief The name of the texture in the store. */
				std::string resourceName;
				/** @brief The scale of the texture coordinates ('UVW'). */
				Base::Math::Vector< 3, float > UVWScale{1.0F, 1.0F, 1.0F};
				/** @brief The offset of the texture coordinates ('UVWOffset'): uv * scale + offset. */
				Base::Math::Vector< 3, float > UVWOffset{0.0F, 0.0F, 0.0F};
				/** @brief The kind of texture: Gradient, Texture, VolumeTexture, Cubemap or AnimatedTexture. */
				FillingType kind{FillingType::Texture};
				/** @brief The set of texture coordinates of the geometry ('Channel'). */
				uint32_t UVWChannel{0};
				/** @brief The colour channel a scalar component reads ('SourceChannel', else the component's own). */
				Base::PixelFactory::Channel sourceChannel{Base::PixelFactory::Channel::Red};
				/** @brief The identity the texture is requested with: colour space, normal map, its flip. */
				TextureResource::Usage usage{};
				/** @brief The alpha channel is requested with the texture ('EnableAlpha'). */
				bool alphaEnabled{false};
			};

			/** @brief The trunk every component of the format shares. */
			struct Component final
			{
				/** @brief The texture, when filling is Filling::Texture. */
				TextureDeclaration texture{};
				/** @brief The colour, when filling is Filling::Color. */
				Base::PixelFactory::Color< float > color;
				/** @brief The number, when filling is Filling::Value. */
				float value{0.0F};
				/** @brief What multiplies the component, from the key of its own block ('Value' beside a texture, 'Scale',
				 * 'Amount'), else the format's default for that component. */
				float factor{DefaultTextureFactor};
				/** @brief How the component is filled. */
				Filling filling{Filling::None};
			};

			/** @brief The cutout on the alpha of the albedo texture. */
			struct AlbedoParameters final
			{
				/** @brief 'AlphaThreshold' of a textured albedo: present = an alpha test, the material stays opaque. */
				std::optional< float > alphaThreshold;
			};

			/** @brief What a roughness read from a gloss map needs. */
			struct RoughnessParameters final
			{
				/** @brief The texture is a specular / gloss map ('Specular' key): the sample is inverted. */
				bool inverted{false};
			};

			/** @brief The relief of a height map. */
			struct HeightParameters final
			{
				/** @brief 'ParallaxIterations': absent = the engine-wide setting. */
				std::optional< int32_t > iterations;
				/** @brief 'ParallaxHandover', [start, end] in metres: absent = no band. */
				std::optional< Base::Math::Vector< 2, float > > handover;
			};

			/** @brief The reflection taken from the scene. */
			struct ReflectionParameters final
			{
				/** @brief 'IBLIntensity' of an automatic reflection. */
				float IBLIntensity{DefaultIBLIntensity};
			};

			/** @brief The refraction. */
			struct RefractionParameters final
			{
				/** @brief 'IOR' of the refraction block. */
				float IOR{DefaultIOR};
			};

			/** @brief The opacity map. */
			struct OpacityParameters final
			{
				/** @brief 'AlphaThreshold' of an opacity map: present = a cutout, absent = blending. */
				std::optional< float > alphaThreshold;
			};

			/** @brief The clear coat. */
			struct ClearCoatParameters final
			{
				float roughness{DefaultClearCoatRoughness};
			};

			/** @brief The subsurface scattering. */
			struct SubsurfaceParameters final
			{
				Base::PixelFactory::Color< float > color{DefaultSubsurfaceColor};
				float radius{DefaultSubsurfaceRadius};
			};

			/** @brief The sheen. */
			struct SheenParameters final
			{
				/** @brief 'Color' of a textured sheen: what multiplies the texture. */
				Base::PixelFactory::Color< float > color{DefaultSheenColor};
				float roughness{DefaultSheenRoughness};
			};

			/** @brief The anisotropy. */
			struct AnisotropyParameters final
			{
				float rotation{DefaultAnisotropyRotation};
			};

			/** @brief The transmission. */
			struct TransmissionParameters final
			{
				Base::PixelFactory::Color< float > attenuationColor{DefaultAttenuationColor};
				float attenuationDistance{DefaultAttenuationDistance};
				float thickness{DefaultThicknessFactor};
				/** @brief 'ScreenSpace': the transmitted light is the rendered scene behind the surface, else the
				 * environment cubemap. */
				bool screenSpace{false};
			};

			/** @brief The iridescence. */
			struct IridescenceParameters final
			{
				float IOR{DefaultIridescenceIOR};
				float thicknessMin{DefaultIridescenceThicknessMin};
				float thicknessMax{DefaultIridescenceThicknessMax};
			};

			/** @brief KHR_materials_specular: the 'Specular' block read as { "Type": "Value", "Data": factor, "Color" }. */
			struct SpecularParameters final
			{
				/** @brief Absent = the block is not declared. */
				std::optional< float > factor;
				/** @brief Absent = no 'Color' in the block. */
				std::optional< Base::PixelFactory::Color< float > > color;
			};

			/** @brief The keys of the top level. Absent = the file does not hold the key. */
			struct TopLevelParameters final
			{
				std::optional< float > dispersion;
				std::optional< float > IOR;
				std::optional< float > emissiveStrength;
				std::optional< float > fogResponse;
				std::optional< float > DoFMask;
				std::optional< float > AOResponse;
				std::optional< bool > lightFace;
			};

			/**
			 * @brief Constructs an empty definition: no component, every factor at the format's default.
			 */
			SurfaceDefinition () noexcept = default;

			/**
			 * @brief Reads a standard material definition.
			 * @note A trust boundary (a file): everything is checked, a refusal is traced with the material's name.
			 * @param data The JSON object of the material.
			 * @param materialName The name of the material, for the traces.
			 * @return bool False when the definition is refused; the content is then unspecified.
			 */
			[[nodiscard]]
			bool read (const Json::Value & data, std::string_view materialName) noexcept;

			/**
			 * @brief Reads ONE component of a definition, on top of what the definition already holds.
			 * @note For a definition given piece by piece (the components a loader declares by their source). The
			 * definition is not reset.
			 * @param data The JSON object which holds the component's block.
			 * @param type The component: one read() knows, else the read is refused.
			 * @param materialName The name of the material, for the traces.
			 * @return bool False when the block is refused, or the component is not one of the format.
			 */
			[[nodiscard]]
			bool readComponent (const Json::Value & data, ComponentType type, std::string_view materialName) noexcept;

			/**
			 * @brief Returns the trunk of a component.
			 * @param type The component. An out-of-range type gives an empty trunk (Filling::None).
			 * @return const Component &
			 */
			[[nodiscard]]
			const Component &
			component (ComponentType type) const noexcept
			{
				const auto index = static_cast< size_t >(type);

				/* NOTE: The index is checked against the table's size on the same line. */
				return index < ComponentCount ? m_components[index] : EmptyComponent;
			}

			/**
			 * @brief Returns whether at least one component is a texture.
			 * @return bool
			 */
			[[nodiscard]]
			bool usesTexture () const noexcept;

			[[nodiscard]] const AlbedoParameters & albedo () const noexcept { return m_albedo; }
			[[nodiscard]] const RoughnessParameters & roughness () const noexcept { return m_roughness; }
			[[nodiscard]] const HeightParameters & height () const noexcept { return m_height; }
			[[nodiscard]] const ReflectionParameters & reflection () const noexcept { return m_reflection; }
			[[nodiscard]] const RefractionParameters & refraction () const noexcept { return m_refraction; }
			[[nodiscard]] const OpacityParameters & opacity () const noexcept { return m_opacity; }
			[[nodiscard]] const ClearCoatParameters & clearCoat () const noexcept { return m_clearCoat; }
			[[nodiscard]] const SubsurfaceParameters & subsurface () const noexcept { return m_subsurface; }
			[[nodiscard]] const SheenParameters & sheen () const noexcept { return m_sheen; }
			[[nodiscard]] const AnisotropyParameters & anisotropy () const noexcept { return m_anisotropy; }
			[[nodiscard]] const TransmissionParameters & transmission () const noexcept { return m_transmission; }
			[[nodiscard]] const IridescenceParameters & iridescence () const noexcept { return m_iridescence; }
			[[nodiscard]] const SpecularParameters & specular () const noexcept { return m_specular; }
			[[nodiscard]] const TopLevelParameters & topLevel () const noexcept { return m_topLevel; }

			/**
			 * @brief Returns the matter and the contact of the surface (the optional "PhysicalMaterial" object).
			 * @return const Physics::PhysicalMaterial & The defaults when the object is absent or refused.
			 */
			[[nodiscard]]
			const Physics::PhysicalMaterial &
			physicalMaterial () const noexcept
			{
				return m_physicalMaterial;
			}

			/**
			 * @brief Returns whether a component is sampled as a perceptual colour (an sRGB texture).
			 * @param type The component.
			 * @return bool
			 */
			[[nodiscard]]
			static constexpr bool
			isColor (ComponentType type) noexcept
			{
				return type == ComponentType::Albedo || type == ComponentType::AutoIllumination || type == ComponentType::Reflection || type == ComponentType::Refraction || type == ComponentType::Sheen || type == ComponentType::SpecularColor;
			}

			/**
			 * @brief Returns whether a component is a tangent-space normal map.
			 * @param type The component.
			 * @return bool
			 */
			[[nodiscard]]
			static constexpr bool
			isNormalMap (ComponentType type) noexcept
			{
				return type == ComponentType::Normal || type == ComponentType::ClearCoatNormal;
			}

			/**
			 * @brief Returns the colour channel a component reads without an explicit 'SourceChannel'.
			 * @note glTF: the two thickness maps are in the green channel.
			 * @param type The component.
			 * @return Base::PixelFactory::Channel
			 */
			[[nodiscard]]
			static constexpr Base::PixelFactory::Channel
			defaultSourceChannel (ComponentType type) noexcept
			{
				return ( type == ComponentType::VolumeThickness || type == ComponentType::IridescenceThickness ) ? Base::PixelFactory::Channel::Green : Base::PixelFactory::Channel::Red;
			}

		private:

			/** @brief What reading one block gave. */
			enum class BlockResult : uint8_t
			{
				/** @brief The block is refused: the definition is. */
				Refused,
				/** @brief The block is absent. */
				Absent,
				/** @brief The block is read; its filling says how. */
				Read
			};

			/**
			 * @brief Returns the trunk of a component, to write it.
			 * @pre type is a declared ComponentType (below ComponentCount).
			 */
			[[nodiscard]]
			Component &
			slot (ComponentType type) noexcept
			{
				return m_components[static_cast< size_t >(type)];
			}

			/**
			 * @brief Reads the texture a block declares into a component.
			 * @param type The component.
			 * @param kind The kind of texture the block's 'Type' named.
			 * @param textureData The block's 'Data' object.
			 * @return bool False when the declaration is refused.
			 */
			[[nodiscard]]
			bool readTexture (ComponentType type, FillingType kind, const Json::Value & textureData) noexcept;

			/**
			 * @brief Reads the optional sampling keys of a texture block: 'Channel', 'SourceChannel', 'UVW', 'UVWOffset',
			 * 'EnableAlpha'. A key of the wrong type is traced and leaves the declaration's value.
			 * @param textureData The block's 'Data' object.
			 * @param texture The declaration to complete.
			 */
			static void readSamplingOptions (const Json::Value & textureData, TextureDeclaration & texture) noexcept;

			/**
			 * @brief Reads a component which is only ever a texture (a map).
			 * @param data The JSON object of the material.
			 * @param key The key of the block.
			 * @param type The component.
			 * @return BlockResult
			 */
			[[nodiscard]]
			BlockResult readMap (const Json::Value & data, const char * key, ComponentType type) noexcept;

			[[nodiscard]] bool readAlbedo (const Json::Value & data) noexcept;
			[[nodiscard]] bool readRoughness (const Json::Value & data) noexcept;
			[[nodiscard]] bool readMetalness (const Json::Value & data) noexcept;
			[[nodiscard]] bool readNormal (const Json::Value & data) noexcept;
			[[nodiscard]] bool readHeight (const Json::Value & data) noexcept;
			[[nodiscard]] bool readReflection (const Json::Value & data) noexcept;
			[[nodiscard]] bool readRefraction (const Json::Value & data) noexcept;
			[[nodiscard]] bool readAutoIllumination (const Json::Value & data) noexcept;
			[[nodiscard]] bool readOpacity (const Json::Value & data) noexcept;
			[[nodiscard]] bool readAmbientOcclusion (const Json::Value & data) noexcept;
			[[nodiscard]] bool readClearCoat (const Json::Value & data) noexcept;
			[[nodiscard]] bool readSubsurface (const Json::Value & data) noexcept;
			[[nodiscard]] bool readSheen (const Json::Value & data) noexcept;
			[[nodiscard]] bool readAnisotropy (const Json::Value & data) noexcept;
			[[nodiscard]] bool readTransmission (const Json::Value & data) noexcept;
			[[nodiscard]] bool readIridescence (const Json::Value & data) noexcept;
			[[nodiscard]] bool readSpecular (const Json::Value & data) noexcept;
			void readTopLevel (const Json::Value & data) noexcept;

			static const Component EmptyComponent;

			std::array< Component, ComponentCount > m_components{};
			std::string m_materialName;
			Physics::PhysicalMaterial m_physicalMaterial;
			SubsurfaceParameters m_subsurface{};
			SheenParameters m_sheen{};
			TransmissionParameters m_transmission{};
			SpecularParameters m_specular{};
			TopLevelParameters m_topLevel{};
			HeightParameters m_height{};
			IridescenceParameters m_iridescence{};
			AlbedoParameters m_albedo{};
			OpacityParameters m_opacity{};
			ReflectionParameters m_reflection{};
			RefractionParameters m_refraction{};
			ClearCoatParameters m_clearCoat{};
			AnisotropyParameters m_anisotropy{};
			RoughnessParameters m_roughness{};
	};
}
