/*
 * src/Graphics/Material/StandardResource.hpp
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
#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <stop_token>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions for inheritances. */
#include "Interface.hpp"
#include "Component/Interface.hpp"

/* Local inclusions for usages. */
#include "Constants.hpp"
#include "DirtyFrameRegions.hpp"
#include "EnvironmentReflection.hpp"
#include "Graphics/Types.hpp"
#include "Hash/FNV1a.hpp"
#include "Math/Vector.hpp"
#include "Mutex.hpp"
#include "Physics/PhysicalMaterial.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/Types.hpp"
#include "Resources/ResourceTrait.hpp"
#include "Resources/Types.hpp"
#include "Scenes/WaterMedium.hpp"
#include "ScopedRegistration.hpp"
#include "StaticVector.hpp"
#include "ThreadSafety.hpp"
#include "Vulkan/DescriptorSet.hpp"

/* Forward declarations. */
namespace EmEn::Graphics
{
	class Renderer;
}

namespace EmEn::Graphics::TextureResource
{
	class Abstract;
}

namespace EmEn::Saphir
{
	class AbstractVertexStage;
	class FragmentShader;
}

namespace EmEn::Saphir::Generator
{
	class Abstract;
}

namespace EmEn::Vulkan
{
	class DescriptorSetLayout;
}

namespace EmEn::Resources
{
	template< typename resource_t >
	class Container;
}

namespace EmEn
{
	namespace Vulkan
	{
		class TextureInterface;
	}

	namespace Graphics
	{
		namespace Material::Component
		{
			class Texture;
		}

		class ImposterAtlas;
		class SharedUniformBuffer;
	}

	namespace Resources
	{
	}
}

namespace EmEn::Graphics::Material
{
	/**
	 * @brief A material component declared by its SOURCE image instead of a texture already requested (graphics § 40,
	 * L5): the material resolves it when it finishes loading — its GPUTextures set first (T4), then the repack of what
	 * still reads Images (T10) — as a JSON definition is resolved. Nothing is loaded for a source a GPU texture replaces.
	 */
	struct TextureSource final
	{
		/** @brief The image's resource name in the Images store. */
		std::string image;
		/** @brief The image channel a one-channel component reads (a colour or a normal reads RGB). */
		Base::PixelFactory::Channel channel{Base::PixelFactory::Channel::Red};
		/** @brief The UV set. */
		uint32_t uvChannel{0};
		/** @brief The UV scale. */
		Base::Math::Vector< 2, float > uvScale{1.0F, 1.0F};
		/** @brief The UV offset. */
		Base::Math::Vector< 2, float > uvOffset{0.0F, 0.0F};
		/** @brief A Direct3D-style normal map (+Y down), converted to the engine's convention. */
		bool flipNormalY{false};
	};

	/**
	 * @brief PBR (Physically Based Rendering) material resource using the Metallic-Roughness workflow.
	 * @extends EmEn::Graphics::Material::Interface This is a material.
	 *
	 * This material implements the standard PBR metallic-roughness workflow with:
	 * - Albedo (base color)
	 * - Roughness (0.0 = mirror, 1.0 = diffuse)
	 * - Metalness (0.0 = dielectric, 1.0 = metal)
	 * - Normal mapping (optional)
	 * - Reflection/IBL via cubemap (optional)
	 */
	class EMEN_LEAN_API StandardResource final : public Interface
	{
		friend class Resources::Container< StandardResource >;

		using ResourceTrait::load;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"MaterialStandardResource"};

			/** @brief Upper bound of the POM layer count: the compile-time bound of the generated ray-march loop. */
			static constexpr auto MaxParallaxIterations{64};

			/* Shader-specific keys. */
			static constexpr auto SurfaceAlbedoColor{"SurfaceAlbedoColor"};
			static constexpr auto SurfaceRoughness{"SurfaceRoughness"};
			static constexpr auto SurfaceMetalness{"SurfaceMetalness"};
			static constexpr auto SurfaceNormalVector{"SurfaceNormalVector"};
			/** @brief On a terrain's detail window, a flat vec2: where its relief starts and ends being handed from the geometry to the parallax, in metres. */
			static constexpr auto ReliefBandVariable{"ReliefBand"};
			static constexpr auto SurfaceReflectionColor{EnvironmentReflection::SurfaceReflectionColor};
			/** @brief The base roughness after the geometric specular antialiasing, along the world normal: the prefiltered environment's LOD. */
			static constexpr auto SurfaceReflectionRoughness{EnvironmentReflection::SurfaceReflectionRoughness};
			static constexpr auto SurfaceRefractionColor{"SurfaceRefractionColor"};
			static constexpr auto SurfaceAutoIlluminationColor{"SurfaceAutoIlluminationColor"};
			static constexpr auto SurfaceAmbientOcclusion{"SurfaceAmbientOcclusion"};
			static constexpr auto SurfaceClearCoatFactor{"SurfaceClearCoatFactor"};
			static constexpr auto SurfaceClearCoatRoughness{"SurfaceClearCoatRoughness"};
			static constexpr auto SurfaceClearCoatNormal{"SurfaceClearCoatNormal"};
			/* The coat's own environment reflection: its normal in WORLD space, and the
			 * prefiltered cubemap sampled along it at the COAT's roughness. */
			static constexpr auto SurfaceClearCoatReflectionNormal{"SurfaceClearCoatReflectionNormal"};
			static constexpr auto SurfaceClearCoatReflectionColor{"SurfaceClearCoatReflectionColor"};
			/** @brief The coat roughness after the geometric specular antialiasing, along the coat's world normal: its environment LOD. */
			static constexpr auto SurfaceClearCoatReflectionRoughness{"SurfaceClearCoatReflectionRoughness"};
			static constexpr auto SurfaceSubsurfaceIntensity{"SurfaceSubsurfaceIntensity"};
			/** @brief How much the normals an imposter averages agree (LightGenerator::declareSurfaceNormalAgreement()). */
			static constexpr auto SurfaceImposterNormalAgreement{"SurfaceImposterNormalAgreement"};
			/** @brief How far in front of its card an imposter stands, in radii (LightGenerator::declareSurfaceRelief()). */
			static constexpr auto SurfaceImposterRelief{"SurfaceImposterRelief"};
			/** @brief How far behind its relief an imposter casts its shadow, in radii (GLSL literal).
			 * @note The surface which receives it and the one which casts it are each ONE view of three, drawn apart: a leaf in front in one
			 * view darkened the crown it belongs to in another. Set against the real trees with the same shadows (`terrain`,
			 * 2026-12-25): twice what the blend of the three views needed on the receiving side. */
			static constexpr auto ImposterShadowMargin{"0.10"};
			/** @brief The mip level an imposter is lit from, against the one of the size of its texels on the screen (GLSL literal).
			 * @note One level finer: a texel of the finer one is fewer leaves averaged BEFORE the light, and the draw and the temporal
			 * antialiasing do the average after it. Unreal gives its materials a negative mip bias under its temporal
			 * upscaler for the same reason. */
			static constexpr auto ImposterLevelBias{"-1.0"};
			static constexpr auto SurfaceSubsurfaceColor{"SurfaceSubsurfaceColor"};
			static constexpr auto SurfaceSubsurfaceThickness{"SurfaceSubsurfaceThickness"};
			static constexpr auto SurfaceSheenColor{"SurfaceSheenColor"};
			/* ⚠️ Must NOT end with "Color": Component::Texture decides sRGB decoding from that
			 * suffix, and a roughness map is DATA. The colour map above is sRGB for the same reason. */
			static constexpr auto SurfaceSheenRoughness{"SurfaceSheenRoughness"};
			static constexpr auto SurfaceAnisotropy{"SurfaceAnisotropy"};
			static constexpr auto SurfaceTransmissionFactor{"SurfaceTransmissionFactor"};
			static constexpr auto SurfaceTransmissionColor{"SurfaceTransmissionColor"};
			static constexpr auto SurfaceIridescenceFactor{"SurfaceIridescenceFactor"};
			static constexpr auto SurfaceIridescenceThickness{"SurfaceIridescenceThickness"};
			static constexpr auto SurfaceVolumeThickness{"SurfaceVolumeThickness"};
			static constexpr auto SurfaceHeightValue{"SurfaceHeight"};
			static constexpr auto SurfaceSpecularFactor{"SurfaceSpecularFactor"};
			static constexpr auto SurfaceSpecularColor{"SurfaceSpecularColor"};
			static constexpr auto SurfaceReflectivityMap{"SurfaceReflectivityMap"};
			static constexpr auto SurfaceOpacityAmount{"SurfaceOpacityAmount"};
			/** @brief The albedo AFTER the vertex-colour modulation; the single name every consumer reads. */
			static constexpr auto SurfaceAlbedoFinal{"SurfaceAlbedoFinal"};
			/** @brief Shore foam: the coverage (0-1) and the three inputs it folds into the lighting. */
			static constexpr auto SurfaceShoreFoam{"SurfaceShoreFoam"};
			static constexpr auto SurfaceFoamCoverage{"SurfaceFoamCoverage"};
			static constexpr auto SurfaceAlbedoFoamed{"SurfaceAlbedoFoamed"};
			static constexpr auto SurfaceRoughnessFoamed{"SurfaceRoughnessFoamed"};
			static constexpr auto SurfaceTransmissionFoamed{"SurfaceTransmissionFoamed"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::Few};

			/**
			 * @brief Constructs a PBR material.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource [std::move].
			 * @param resourceFlags The resource flag bits. Default none. (Unused yet)
			 */
			StandardResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags = 0) noexcept
				: Interface{serviceProvider, name, resourceFlags}
			{

			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			StandardResource (const StandardResource & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			StandardResource (StandardResource && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return StandardResource &
			 */
			StandardResource & operator= (const StandardResource & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return StandardResource &
			 */
			StandardResource & operator= (StandardResource && copy) noexcept = delete;

			/**
			 * @brief Destructs the material.
			 */
			~StandardResource () override
			{
				this->destroy();
			}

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

			/** @copydoc EmEn::Resources::ResourceTrait::classLabel() const */
			[[nodiscard]]
			const char *
			classLabel () const noexcept override
			{
				return ClassId;
			}

			/** @copydoc EmEn::Resources::ResourceTrait::load() */
			bool load () noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const Json::Value &) */
			bool load (const Json::Value & data) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::memoryOccupied() const noexcept */
			[[nodiscard]]
			size_t
			memoryOccupied () const noexcept override
			{
				return sizeof(*this);
			}

			/** @copydoc EmEn::Graphics::Material::Interface::isComplex() */
			[[nodiscard]]
			bool isComplex () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::exportRTMaterialData() */
			void exportRTMaterialData (GPURTMaterialData & outData) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::collectRTTextures() */
			void collectRTTextures (std::vector< RTTextureSlot > & outSlots) const noexcept override;

			/**
			 * @brief One texture component of the material, as the raster pass binds and samples it.
			 */
			struct TextureUsage
			{
				std::shared_ptr< TextureResource::Abstract > texture;
				ComponentType componentType{ComponentType::Albedo};
				uint32_t binding{0};
				Base::PixelFactory::Channel sourceChannel{Base::PixelFactory::Channel::Red};
			};

			/**
			 * @brief Returns every texture component of the material, ordered by binding.
			 * @note Today each texture component owns one binding and one fetch, even when two components show the same
			 * texture (graphics § 39). Used by the texture memory report (Renderer console `getTextureMemory`).
			 * @pre The material is loaded: its components no longer change (the setters refuse once it is created), so a
			 * thread that observed `isLoaded()` reads them without a lock.
			 * @return std::vector< TextureUsage >
			 */
			[[nodiscard]]
			std::vector< TextureUsage > textureUsages () const noexcept;

			/**
			 * @brief Returns the texel channel a scalar component reads when nothing names one: green for the volume
			 * and iridescence thickness maps (glTF KHR_materials_volume / KHR_materials_iridescence), red otherwise.
			 * @param componentType The component type.
			 * @return Base::PixelFactory::Channel
			 */
			[[nodiscard]]
			static constexpr
			Base::PixelFactory::Channel
			defaultSourceChannel (ComponentType componentType) noexcept
			{
				if ( componentType == ComponentType::VolumeThickness || componentType == ComponentType::IridescenceThickness )
				{
					return Base::PixelFactory::Channel::Green;
				}

				return Base::PixelFactory::Channel::Red;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::lightFaceExpression() */
			[[nodiscard]]
			std::string lightFaceExpression () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::emissionMultiplier() */
			[[nodiscard]]
			std::string emissionMultiplier () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::requiresAlphaTestedShadows() */
			[[nodiscard]]
			bool requiresAlphaTestedShadows () const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::shadowPassReadsWorldSpace()
			 * @note An imposter builds its card from the model matrix and from where the light looks.
			 */
			[[nodiscard]]
			bool
			shadowPassReadsWorldSpace () const noexcept override
			{
				return this->isFlagEnabled(ImposterAtlasEnabled);
			}

			/** @copydoc EmEn::Graphics::Material::Interface::shadowReliefExpression() */
			[[nodiscard]]
			std::string
			shadowReliefExpression () const noexcept override
			{
				return this->isFlagEnabled(ImposterAtlasEnabled) ? '(' + std::string{SurfaceImposterRelief} + " - " + ImposterShadowMargin + ')' : std::string{};
			}

			/** @copydoc EmEn::Graphics::Material::Interface::generateShadowVertexCode() */
			[[nodiscard]]
			bool generateShadowVertexCode (const Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & vertexShader) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::generateShadowAlphaTestCode() */
			[[nodiscard]]
			bool generateShadowAlphaTestCode (const Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::setupLightGenerator() */
			[[nodiscard]]
			bool setupLightGenerator (Saphir::LightGenerator & lightGenerator) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::deferredLightingEligible() */
			[[nodiscard]]
			bool deferredLightingEligible () const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::deferredDirectionalLightingEligible()
			 * @note Every eligible material but an imposter.
			 */
			[[nodiscard]]
			bool
			deferredDirectionalLightingEligible () const noexcept override
			{
				return !this->isFlagEnabled(ImposterAtlasEnabled) && this->deferredLightingEligible();
			}

			/** @copydoc EmEn::Graphics::Material::Interface::generateVertexShaderCode() */
			[[nodiscard]]
			bool generateVertexShaderCode (Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & vertexShader) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::generateSurfaceDisplacementCode() */
			[[nodiscard]]
			bool generateSurfaceDisplacementCode (const Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & stage, const SurfaceDisplacementVariables & variables, std::string & code) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::generateFragmentShaderCode() */
			[[nodiscard]]
			bool generateFragmentShaderCode (Saphir::Generator::Abstract & generator, Saphir::LightGenerator & lightGenerator, Saphir::FragmentShader & fragmentShader) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::physicalMaterial() const */
			[[nodiscard]]
			const Physics::PhysicalMaterial & physicalMaterial () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::physicalMaterial() */
			[[nodiscard]]
			Physics::PhysicalMaterial & physicalMaterial () noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::frameCount() */
			[[nodiscard]]
			uint32_t frameCount () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::duration() */
			[[nodiscard]]
			uint32_t duration () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::frameIndexAt() */
			[[nodiscard]]
			uint32_t frameIndexAt (uint32_t sceneTime) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::enableBlending() */
			void enableBlending (BlendingMode mode) noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::blendingMode() */
			[[nodiscard]]
			BlendingMode blendingMode () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::fragmentColor() */
			[[nodiscard]]
			std::string fragmentColor () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::descriptorSetLayout() */
			[[nodiscard]]
			std::shared_ptr< Vulkan::DescriptorSetLayout > descriptorSetLayout () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::UBOIndex() */
			[[nodiscard]]
			uint32_t UBOIndex () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::UBOAlignment() */
			[[nodiscard]]
			uint32_t UBOAlignment () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::UBOOffset() */
			[[nodiscard]]
			uint32_t UBOOffset () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::descriptorSet() */
			[[nodiscard]]
			const Vulkan::DescriptorSet * descriptorSet (uint32_t frameIndex) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::getUniformBlock() */
			[[nodiscard]]
			Saphir::Declaration::UniformBlock getUniformBlock (uint32_t set, uint32_t binding) const noexcept override;

			/* ==================== Component Setters (Pre-creation) ==================== */

			/**
			 * @brief Sets the albedo (base color) component as a color.
			 * @warning This function is available before creation time.
			 * @param color A reference to a color.
			 * @return bool
			 */
			bool setAlbedoComponent (const Base::PixelFactory::Color< float > & color) noexcept;

			/**
			 * @brief Sets the albedo (base color) component as a texture.
			 * @note A texture requesting 3D coordinates (a cubemap) propagates
			 * PrimaryTextureCoordinatesUses3D, so the generated shader samples it with the right
			 * coordinate type instead of compiling against 2D ones.
			 * @warning This function is available before creation time.
			 * @param texture A reference to a texture smart pointer.
			 * @param enableAlpha Sample the texture's alpha channel (blending, cutout). Default false.
			 * @return bool
			 */
			bool setAlbedoComponent (const std::shared_ptr< TextureResource::Abstract > & texture, bool enableAlpha = false) noexcept;

			/**
			 * @brief Declares a component by its source image (graphics § 40, L5): resolved when the material finishes
			 * loading — the material's GPUTextures set first, then the repack of what still reads Images — exactly as
			 * the same declaration in a JSON definition. One declaration per component; a component already set is
			 * refused.
			 * @note The texture-object setters stay: a texture given explicitly is used as it is (no lookup, no repack).
			 * The roughness has no inversion here, as in JSON.
			 * @warning This function is available before creation time, in the material's creation function.
			 * @param source The source.
			 * @param enableAlpha (albedo) Sample the image's alpha channel (blending, cutout).
			 * @return bool False on an empty image name, a non-finite UV, or a component already set (logged).
			 */
			bool setAlbedoComponent (const TextureSource & source, bool enableAlpha = false) noexcept;

			/**
			 * @brief Names the material's GPUTextures set, when it is not the material's name (graphics § 40, T4): the
			 * "TextureSet" key of a JSON definition. Read with the components declared by their source.
			 * @param setName The set's name.
			 * @return bool False on an empty name.
			 */
			bool setTextureSet (const std::string & setName) noexcept;

			/**
			 * @brief Declares the opacity component by its source image (see setAlbedoComponent(const TextureSource &, bool)).
			 * @param source The source.
			 * @param amount The opacity factor.
			 * @return bool
			 */
			bool setOpacityComponent (const TextureSource & source, float amount = DefaultOpacity) noexcept;

			/**
			 * @brief Declares the normal component by its source image (see setAlbedoComponent(const TextureSource &, bool)).
			 * @param source The source.
			 * @param scale The normal scale.
			 * @return bool
			 */
			bool setNormalComponent (const TextureSource & source, float scale = DefaultNormalScale) noexcept;

			/**
			 * @brief Declares the ambient occlusion component by its source image (see setAlbedoComponent(const TextureSource &, bool)).
			 * @param source The source.
			 * @param intensity The occlusion intensity.
			 * @return bool
			 */
			bool setAmbientOcclusionComponent (const TextureSource & source, float intensity = DefaultAOIntensity) noexcept;

			/**
			 * @brief Declares the roughness component by its source image (see setAlbedoComponent(const TextureSource &, bool)).
			 * @param source The source.
			 * @param value The multiplying factor.
			 * @return bool
			 */
			bool setRoughnessComponent (const TextureSource & source, float value = DefaultTextureFactor) noexcept;

			/**
			 * @brief Declares the metalness component by its source image (see setAlbedoComponent(const TextureSource &, bool)).
			 * @param source The source.
			 * @param value The multiplying factor.
			 * @return bool
			 */
			bool setMetalnessComponent (const TextureSource & source, float value = DefaultTextureFactor) noexcept;

			/**
			 * @brief Declares the height component by its source image (see setAlbedoComponent(const TextureSource &, bool)).
			 * @param source The source.
			 * @param scale The height scale.
			 * @return bool
			 */
			bool setHeightComponent (const TextureSource & source, float scale = DefaultHeightScale) noexcept;

			/**
			 * @brief Declares the emission component by its source image (see setAlbedoComponent(const TextureSource &, bool)).
			 * @param source The source.
			 * @param amount The emission amount.
			 * @return bool
			 */
			bool setAutoIlluminationComponent (const TextureSource & source, float amount = DefaultAutoIlluminationAmount) noexcept;

			/**
			 * @brief Sets the albedo (base color) component from a raw GPU texture (render target).
			 * @note For images the resource system does not own — a render target used as a
			 * surface (a screen showing a camera feed, a mirror-as-albedo). There is no resource
			 * dependency to register: the caller owns the lifetime and MUST keep the texture
			 * alive for as long as the material is used.
			 * @warning This function is available before creation time.
			 * @param texture A reference to a GPU texture smart pointer.
			 * @param enableAlpha Sample the texture's alpha channel. Default false.
			 * @return bool
			 */
			bool setAlbedoComponentFromRenderTarget (const std::shared_ptr< Vulkan::TextureInterface > & texture, bool enableAlpha = false) noexcept;

			/**
			 * @brief Enables the per-vertex colour attribute, which MODULATES the albedo.
			 * @note glTF COLOR_0 semantics: the vertex colour MULTIPLIES the base colour. There is
			 * no second "vertex colours AS the albedo" mode — that is this same path with the
			 * neutral White albedo factor and no texture, i.e. the default state.
			 * @warning The geometry MUST carry the colour attribute (Geometry::EnableVertexColor);
			 * shader generation fails hard otherwise. This function is available before creation time.
			 */
			void enableVertexColor () noexcept;

			/**
			 * @brief Declares the material UNLIT: no light pass runs over it, and its colour IS
			 * its emitted radiance (glTF KHR_materials_unlit semantics).
			 * @note For skyboxes, sprites, debug helpers and any content carrying its own BAKED
			 * lighting — re-lighting them double-counts light already present in the texel. The
			 * unlit path writes `fragmentColor().rgb * emissionMultiplier()`, so pair this with
			 * an AutoIllumination component to carry the luminance (without one the surface
			 * writes its raw [0,1] colour and reads black under photometric exposure).
			 * @warning This function is available before creation time.
			 */
			void enableUnlit () noexcept;

			/**
			 * @brief Sets the roughness component as a value (0.0 = mirror, 1.0 = fully rough).
			 * @warning This function is available before creation time.
			 * @param value The roughness value between 0.0 and 1.0. Default 0.5.
			 * @return bool
			 */
			bool setRoughnessComponent (float value = DefaultRoughness) noexcept;

			/**
			 * @brief Sets the roughness component as a texture.
			 * @warning This function is available before creation time.
			 * @param texture A reference to a texture smart pointer.
			 * @param value The roughness factor MULTIPLYING the sampled texel (glTF 'roughnessFactor' contract). Default 1.0 (neutral).
			 * @param invert If true, the texture is treated as a smoothness/gloss map and inverted (1.0 - texel) before the factor applies. Default false.
			 * @param sourceChannel The texel color channel holding the roughness (glTF packed metallic-roughness uses Green). Default Red.
			 * @return bool
			 */
			bool setRoughnessComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float value = DefaultTextureFactor, bool invert = false, Base::PixelFactory::Channel sourceChannel = Base::PixelFactory::Channel::Red) noexcept;

			/**
			 * @brief Sets the metalness component as a value (0.0 = dielectric, 1.0 = metal).
			 * @warning This function is available before creation time.
			 * @param value The metalness value between 0.0 and 1.0. Default 0.0.
			 * @return bool
			 */
			bool setMetalnessComponent (float value = DefaultMetalness) noexcept;

			/**
			 * @brief Sets the metalness component as a texture.
			 * @warning This function is available before creation time.
			 * @param texture A reference to a texture smart pointer.
			 * @param value The metalness factor MULTIPLYING the sampled texel (glTF 'metallicFactor' contract). Default 1.0 (neutral).
			 * @param sourceChannel The texel color channel holding the metalness (glTF packed metallic-roughness uses Blue). Default Red.
			 * @return bool
			 */
			bool setMetalnessComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float value = DefaultTextureFactor, Base::PixelFactory::Channel sourceChannel = Base::PixelFactory::Channel::Red) noexcept;

			/**
			 * @brief Selects the texture coordinate SET a texture component samples (glTF's TextureInfo.texCoord): 0 the
			 * primary, 1 the secondary (a geometry built with EnableSecondaryTextureCoordinates must then carry it).
			 * @note Before the resource is created. The set rides the component's UVW table entry (a UBO value): no
			 * program per combination.
			 * @param componentType The texture component.
			 * @param channel The set, 0 or 1.
			 * @return bool False when created, the set does not exist, or the component is not a texture.
			 */
			bool setComponentUVWChannel (ComponentType componentType, uint32_t channel) noexcept;

			/**
			 * @brief Puts every texture component back on the primary texture coordinates (a loader's fallback for a
			 * geometry that lacks the secondary set its source material asks for).
			 * @note Before the resource is created.
			 * @return bool False when the resource is created.
			 */
			bool usePrimaryTextureCoordinatesOnly () noexcept;

			/**
			 * @brief Sets the UV transform of a texture component (KHR_texture_transform).
			 * @warning This function is available before creation time. The rotation part of the
			 * extension is NOT supported (logged and ignored by the loaders).
			 * @note Applied in the shader as 'uv * scale + offset'. Stored on the component
			 * (single source of truth, JSON "UVW"/"UVWOffset" keys land there too) and synced
			 * to the material UBO slots at creation time.
			 * @param componentType The targeted component (Albedo, Roughness, Metalness, Normal, AmbientOcclusion, AutoIllumination).
			 * @param scale The UV scale factors.
			 * @param offset The UV offsets.
			 * @return bool True when the component exists as a texture and supports a transform slot.
			 */
			bool setComponentUVWTransform (ComponentType componentType, const Base::Math::Vector< 2, float > & scale, const Base::Math::Vector< 2, float > & offset, float rotation = 0.0F) noexcept;

			/**
			 * @brief Sets the normal component as a texture.
			 * @warning This function is available before creation time.
			 * @param texture A reference to a texture smart pointer.
			 * @param scale The scale value. Default 1.0.
			 * @return bool
			 */
			bool setNormalComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float scale = DefaultNormalScale) noexcept;

			/**
			 * @brief Sets the height component for parallax occlusion mapping.
			 * @warning This function is available before creation time.
			 * @param texture A reference to a height map texture smart pointer.
			 * @param scale The height scale (depth of parallax effect). Default 0.05.
			 * @param sourceChannel The channel of the texture holding the height (a packed data texture: alpha). Default red.
			 * @return bool
			 */
			bool setHeightComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float scale = DefaultHeightScale, Base::PixelFactory::Channel sourceChannel = Base::PixelFactory::Channel::Red) noexcept;

			/**
			 * @brief Changes the height scale for parallax occlusion mapping.
			 * @note This is a dynamic property.
			 * @param value The height scale value.
			 */
			void setHeightScale (float value) noexcept;

			/**
			 * @brief Sets the maximum ray-march layer count of the parallax occlusion mapping.
			 * @note This is a dynamic property (a material UBO value, never a GLSL literal). It is the count at a
			 * grazing view; a view along the normal takes a quarter of it. 0 switches the parallax off for this
			 * material: the height map is then ignored and the surface is plain normal mapping.
			 * @note Without a call, the material takes 'Core/Graphics/Texture/POMIterations' at creation.
			 * @param iterations The layer count, clamped to [0, MaxParallaxIterations].
			 */
			void setParallaxIterations (int iterations) noexcept;

			/**
			 * @brief Sets the camera distances over which the parallax occlusion mapping fades out.
			 * @note This is a dynamic property. Full effect closer than @p start, none beyond @p end: past that
			 * distance the ray march is skipped entirely, which is what keeps a large surface affordable.
			 * @param start The distance where the fade begins, in metres.
			 * @param end The distance where the parallax is gone, in metres. Raised to @p start if lower.
			 */
			void setParallaxFadeDistances (float start, float end) noexcept;

			/**
			 * @brief Sets the band over which a MESH-SHADING surface hands its relief from real geometry to the parallax.
			 * @note This is a dynamic property. Closer than @p start the relief is displaced geometry, beyond @p end it
			 * is parallax (then the usual parallax fade-out), and in between the two depths share the relief:
			 * geometry · (1 − t) + parallax · t. Read only by a mesh-shading program (Geometry::MeshShadingSurface);
			 * without a band the surface is geometry only. Owner decision 5, 2026-09-22.
			 * @param start The distance where the parallax starts to take over, in metres.
			 * @param end The distance where the relief is parallax only, in metres. Raised to @p start if lower.
			 */
			void setParallaxHandover (float start, float end) noexcept;

			/** @copydoc EmEn::Graphics::Material::Interface::reliefDepth() const */
			[[nodiscard]]
			float reliefDepth () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::waterVolume() const */
			[[nodiscard]]
			const Scenes::WaterMedium *
			waterVolume () const noexcept override
			{
				return m_waterVolume.isEnabled() ? &m_waterVolume : nullptr;
			}

			/**
			 * @brief Sets the reflection/IBL component as a cubemap texture.
			 * @warning This function is available before creation time.
			 * @param texture A reference to a cubemap texture smart pointer.
			 * @return bool
			 */
			bool setReflectionComponent (const std::shared_ptr< TextureResource::Abstract > & texture) noexcept;

			/**
			 * @brief Sets the reflection/IBL component using a render target (for dynamic cubemap).
			 * @warning This function is available before creation time.
			 * @param renderTarget A reference to a texture interface smart pointer.
			 * @return bool
			 */
			bool setReflectionComponentFromRenderTarget (const std::shared_ptr< Vulkan::TextureInterface > & renderTarget) noexcept;

			/**
			 * @brief Sets the reflection/IBL component using scene environment cubemap.
			 * @note When enabled, the material will use the scene's environment cubemap for reflection
			 * instead of a material-specific texture. This is resolved at render time.
			 * @param IBLIntensity The IBL intensity. Default 1.0.
			 * @return bool
			 */
			bool setReflectionComponentFromEnvironmentCubemap (float IBLIntensity = DefaultIBLIntensity) noexcept;

			/**
			 * @brief Sets a post-process-only reflection: no cubemap is sampled, the material
			 * merely publishes a reflectivity in the material-properties G-buffer so the
			 * screen-space/ray-traced effects (SSR, RTR) can reflect it.
			 * @note This is the C++ mirror of the @code {"Reflection": {"Type": "Value", "Amount": x}} @endcode
			 * manifest filling type. It is the isolation switch of the reflection pipeline: with it,
			 * anything visible in the reflection comes from the post-process stack and nothing else.
			 * @warning This function is available before creation time.
			 * @param amount The reflectivity published to the G-buffer, in [0,1]. Default 50%.
			 * @return bool
			 */
			bool setPostProcessReflectivity (float amount = 0.5F) noexcept;

			/**
			 * @brief Sets the refraction component using the scene's environment cubemap.
			 * @note When enabled, the material will use the scene's environment cubemap for refraction
			 * instead of a material-specific texture. This is resolved at render time.
			 * @param ior The index of refraction (1.0 = air, 1.33 = water, 1.5 = glass, 2.4 = diamond). Default glass.
			 * @return bool
			 */
			bool setRefractionComponentFromEnvironmentCubemap (float ior = DefaultIOR) noexcept;

			/**
			 * @brief Sets the refraction component as a cubemap texture for glass-like materials.
			 * @warning This function is available before creation time.
			 * @note Fresnel will automatically blend between reflection and refraction.
			 * @param texture A reference to a cubemap texture smart pointer.
			 * @param ior The index of refraction (1.0 = air, 1.33 = water, 1.5 = glass, 2.4 = diamond). Default glass.
			 * @return bool
			 */
			bool setRefractionComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float ior = DefaultIOR) noexcept;

			/**
			 * @brief Sets the refraction component using a render target (for dynamic cubemap).
			 * @warning This function is available before creation time.
			 * @note Fresnel will automatically blend between reflection and refraction.
			 * @param renderTarget A reference to a texture interface smart pointer.
			 * @param ior The index of refraction. Default glass.
			 * @return bool
			 */
			bool setRefractionComponentFromRenderTarget (const std::shared_ptr< Vulkan::TextureInterface > & renderTarget, float ior = DefaultIOR) noexcept;

			/** @copydoc EmEn::Graphics::Material::Interface::useEnvironmentCubemap() const noexcept */
			[[nodiscard]]
			bool
			useEnvironmentCubemap () const noexcept override
			{
				return m_isUsingEnvironmentCubemap || m_isUsingEnvironmentCubemapForRefraction || m_isUsingEnvironmentCubemapForTransmission;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::requiresGrabPass() const noexcept */
			[[nodiscard]]
			bool
			requiresGrabPass () const noexcept override
			{
				return m_isUsingGrabPassForTransmission;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::samplesTexture() const noexcept */
			[[nodiscard]]
			bool samplesTexture (const Vulkan::TextureInterface * texture) const noexcept override;

			/**
			 * @brief Sets the auto-illumination (emissive) component as a value only.
			 * @note The emissive color is set to white so the amount alone drives the emission
			 * (PBR's default emissive color is black — behavioural parity with StandardResource,
			 * whose default is white).
			 * @warning This function is available before creation time.
			 * @param amount The intensity multiplier. Default 1.0.
			 * @return bool
			 */
			bool setAutoIlluminationComponent (float amount = DefaultAutoIlluminationAmount) noexcept;

			/**
			 * @brief Sets the auto-illumination (emissive) component as a color.
			 * @warning This function is available before creation time.
			 * @param color A reference to the emissive color.
			 * @param amount The intensity multiplier. Default 1.0.
			 * @return bool
			 */
			bool setAutoIlluminationComponent (const Base::PixelFactory::Color< float > & color, float amount = DefaultAutoIlluminationAmount) noexcept;

			/**
			 * @brief Sets the auto-illumination (emissive) component as a texture.
			 * @warning This function is available before creation time.
			 * @param texture A reference to a texture smart pointer.
			 * @param amount The intensity multiplier. Default 1.0.
			 * @return bool
			 */
			bool setAutoIlluminationComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float amount = DefaultAutoIlluminationAmount) noexcept;

			/**
			 * @brief Sets the opacity component as a global value (rule 1: uniform transparency).
			 * @note Enables blending: the whole surface becomes uniformly translucent.
			 * @warning This function is available before creation time.
			 * @param amount The global opacity [0,1] (0.0 = invisible, 1.0 = opaque).
			 * @return bool
			 */
			bool setOpacityComponent (float amount) noexcept;

			/**
			 * @brief Sets the opacity component as a texture (rules 2 and 3).
			 * @note Grayscale mode (default): the map scales the alpha per pixel and the material
			 * blends (rule 3). Cutout mode: call enableAlphaTest() afterwards — texels below the
			 * threshold are discarded and the material STAYS OPAQUE (rule 2).
			 * @warning This function is available before creation time.
			 * @param texture A reference to a texture smart pointer (grayscale opacity map, red channel).
			 * @param amount The opacity multiplier applied to the sampled texel. Default 1.0.
			 * @param sourceChannel The channel of the texture holding the opacity (alpha: a packed albedo). Default red.
			 * @return bool
			 */
			bool setOpacityComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float amount = DefaultOpacity, Base::PixelFactory::Channel sourceChannel = Base::PixelFactory::Channel::Red) noexcept;

			/**
			 * @brief Updates the global opacity amount (dynamic property).
			 * @param value The opacity [0,1].
			 */
			void setOpacity (float value) noexcept;

			/**
			 * @brief Returns the global opacity amount.
			 * @return float
			 */
			[[nodiscard]]
			float
			opacity () const noexcept
			{
				const Base::MutexLock lock{m_propertiesAccess};

				return m_materialProperties[OpacityOffset];
			}

			/**
			 * @brief Declares the material a binary CUTOUT (glTF alphaMode MASK): fragments whose
			 * alpha falls below the threshold are discarded and the material STAYS OPAQUE.
			 * @note Opaque render list, depth write kept, no back-to-front sorting. The alpha
			 * source is the opacity texture component when present, the albedo texture alpha
			 * channel otherwise. The threshold lives in the material UBO (never a shader literal,
			 * per the program-cache contract), so it is configurable per material and at runtime.
			 * @param threshold The alpha cutoff [0,1]. Default 0.5 (glTF alphaCutoff default).
			 */
			void enableAlphaTest (float threshold = DefaultAlphaThreshold) noexcept;

			/**
			 * @brief Updates the alpha-test threshold (dynamic property).
			 * @param threshold The alpha cutoff [0,1].
			 */
			void setAlphaThresholdToDiscard (float threshold) noexcept;

			/**
			 * @brief Enables the binary cutout with a HASHED threshold (Wyman & McGuire, "Hashed Alpha Testing",
			 * I3D 2017): each pixel compares its alpha against its own pseudo-random threshold in (0,1].
			 * @note The fraction of the surface kept is then EQUAL to the alpha, at every distance — a fixed threshold
			 * keeps all of a texel or none of it, and a box-filtered mip of a sparse mask falls below 0.5 a few levels
			 * down: a needle card covering 23 % vanishes whole. The mode wants the alpha MEAN in the mips, which is what
			 * a box filter keeps. Opaque render list, depth write kept, like enableAlphaTest(). The threshold stored
			 * by enableAlphaTest() still drives the ray-traced alpha test, which does not hash.
			 * @see MaterialFlagBits::AlphaHashedEnabled for the anchor of the hash.
			 */
			void enableHashedAlphaTest () noexcept;

			/**
			 * @brief Turns the material into the OCTAHEDRAL IMPOSTER of an object: albedo and normal from an atlas baked
			 * from it (Graphics::ImposterAtlas, baked by Scenes::Toolkit::bakeTreeImposter()), lit at runtime like any
			 * surface (owner decision 2026-09-23).
			 * @note Draw it on a quad whose vertices span [-1, 1]² in x and y: the vertex stage places the quad in object
			 * space, facing the eye, over the bounding sphere (AbstractVertexStage::enableImposterBillboarding()). The
			 * fragment blends the three views around the direction to the eye — albedo UN-premultiplied by the blended
			 * coverage, the view-space normals of each view brought back to object space by that view's frame, then
			 * into the billboard's tangent space — and cuts it with the HASHED alpha test, anchored on the quad itself.
			 * @note Must be called before the material is created. The atlas must outlive the material.
			 * @param atlas A reference to the imposter atlas.
			 * @param bounds The bounding sphere the atlas was baked around (centre.xyz, radius), object space.
			 * @return bool
			 */
			bool setImposterAtlas (const std::shared_ptr< ImposterAtlas > & atlas, const Base::Math::Vector< 4, float > & bounds) noexcept;

			/**
			 * @brief Sets the artistic reflection mix amount (dynamic property, D2 override).
			 * @note Applies to the artistic texture/probe reflection modes only; the neutral 1.0
			 * leaves the mix BRDF-controlled. The environment IBL path keeps IBLIntensity as its knob.
			 * @param value The mix amount [0,1].
			 */
			void setReflectionAmount (float value) noexcept;

			/**
			 * @brief Sets the artistic refraction mix amount (dynamic property, D2 override).
			 * @note Applies to the artistic texture refraction mode only; the neutral 1.0 leaves
			 * the blend Fresnel-controlled.
			 * @param value The mix amount [0,1].
			 */
			void setRefractionAmount (float value) noexcept;

			/**
			 * @brief Returns the alpha-test threshold.
			 * @return float
			 */
			[[nodiscard]]
			float
			alphaThresholdToDiscard () const noexcept
			{
				const Base::MutexLock lock{m_propertiesAccess};

				return m_materialProperties[AlphaThresholdOffset];
			}

			/**
			 * @brief Sets the ambient occlusion component as a baked texture.
			 * @warning This function is available before creation time.
			 * @param texture A reference to a texture smart pointer (grayscale AO map).
			 * @param intensity The AO intensity (0.0 = no AO, 1.0 = full AO). Default 1.0.
			 * @param sourceChannel The channel of the texture holding the AO (a packed data texture: red). Default red.
			 * @return bool
			 */
			bool setAmbientOcclusionComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float intensity = DefaultAOIntensity, Base::PixelFactory::Channel sourceChannel = Base::PixelFactory::Channel::Red) noexcept;

			/**
			 * @brief Sets the reflectivity map component as a texture.
			 * @warning This function is available before creation time.
			 * @param texture A reference to a texture smart pointer (reflectivity map).
			 * @return bool
			 */
			bool setReflectivityMapComponent (const std::shared_ptr< TextureResource::Abstract > & texture) noexcept;

			/**
			 * @brief Sets the clear coat component as scalar values.
			 * @warning This function is available before creation time.
			 * @param factor The clear coat factor (0.0 = no coat, 1.0 = full coat). Default 0.0.
			 * @param roughness The clear coat roughness (0.0 = mirror, 1.0 = diffuse). Default 0.0.
			 * @return bool
			 */
			bool setClearCoatComponent (float factor = DefaultClearCoatFactor, float roughness = DefaultClearCoatRoughness) noexcept;

			/**
			 * @brief Sets the clear coat factor component as a texture.
			 * @warning This function is available before creation time.
			 * @note The sampled channel MULTIPLIES the scalar factor, as KHR_materials_clearcoat
			 * requires. The default factor of 1.0 makes the map the whole value, which is what
			 * every caller predating the glTF wiring expects.
			 * @param texture A reference to a texture smart pointer for the clear coat factor map.
			 * @param roughness The clear coat roughness value. Default 0.0.
			 * @param factor The clear coat factor the map multiplies. Default 1.0.
			 * @param sourceChannel The texel channel holding the clear coat factor (glTF uses Red). Default Red.
			 * @return bool
			 */
			bool setClearCoatComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float roughness = DefaultClearCoatRoughness, float factor = 1.0F, Base::PixelFactory::Channel sourceChannel = Base::PixelFactory::Channel::Red) noexcept;

			/**
			 * @brief Sets the clear coat roughness component as a texture.
			 * @warning This function is available before creation time.
			 * @note ⚠️ glTF packs the clear coat roughness in the **GREEN** channel, not the red one
			 * every other scalar map in this engine uses — pass it explicitly. The sampled channel
			 * MULTIPLIES the scalar roughness, whose default of 1.0 here (not DefaultClearCoatRoughness,
			 * which is 0) keeps a map-only caller behaving as it did before the multiplication existed.
			 * @param texture A reference to a texture smart pointer for the clear coat roughness map.
			 * @param factor The clear coat factor value. Default 1.0.
			 * @param roughness The clear coat roughness the map multiplies. Default 1.0.
			 * @param sourceChannel The texel channel holding the clear coat roughness (glTF uses Green). Default Red.
			 * @return bool
			 */
			bool setClearCoatRoughnessComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float factor = 1.0F, float roughness = 1.0F, Base::PixelFactory::Channel sourceChannel = Base::PixelFactory::Channel::Red) noexcept;

			/**
			 * @brief Sets the clear coat normal component as a texture (KHR_materials_clearcoat).
			 * @warning This function is available before creation time.
			 * @param texture A reference to a texture smart pointer for the clear coat normal map.
			 * @param scale The normal map scale factor. Default 1.0.
			 * @return bool
			 */
			bool setClearCoatNormalComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float scale = DefaultClearCoatNormalScale) noexcept;

			/**
			 * @brief Changes the clear coat normal map scale factor.
			 * @note This is a dynamic property.
			 * @param value The scale value.
			 */
			void setClearCoatNormalScale (float value) noexcept;

			/**
			 * @brief Returns whether a material component is present.
			 * @param componentType The type of component.
			 * @return bool
			 */
			[[nodiscard]]
			bool isComponentPresent (ComponentType componentType) const noexcept;

			/* ==================== Dynamic Property Setters (Post-creation) ==================== */

			/**
			 * @brief Changes the albedo color.
			 * @note This is a dynamic property.
			 * @param color A reference to a color.
			 */
			void setAlbedoColor (const Base::PixelFactory::Color< float > & color) noexcept;

			/**
			 * @brief Changes the roughness value.
			 * @note This is a dynamic property.
			 * @param value A value between 0.0 and 1.0.
			 */
			void setRoughness (float value) noexcept;

			/**
			 * @brief Changes the metalness value.
			 * @note This is a dynamic property.
			 * @param value A value between 0.0 and 1.0.
			 */
			void setMetalness (float value) noexcept;

			/**
			 * @brief Changes the normal mapping scale factor.
			 * @note This is a dynamic property.
			 * @param value A scale value.
			 */
			void setNormalScale (float value) noexcept;

			/**
			 * @brief Changes the index of refraction.
			 * @note This is a dynamic property. Only effective if refraction component is present.
			 * @param value The IOR value (1.0 to 3.0).
			 */
			void setIOR (float value) noexcept;

			/**
			 * @brief Changes the IBL (Image-Based Lighting) intensity.
			 * @note This is a dynamic property. Controls the contribution of environment cubemaps.
			 * @param value The IBL intensity (0.0 = none, 1.0 = full). Default 1.0.
			 */
			void setIBLIntensity (float value) noexcept;

			/**
			 * @brief Changes the auto-illumination color.
			 * @note This is a dynamic property.
			 * @param color A reference to the emissive color.
			 */
			void setAutoIlluminationColor (const Base::PixelFactory::Color< float > & color) noexcept;

			/**
			 * @brief Changes the auto-illumination intensity multiplier.
			 * @note This is a dynamic property.
			 * @param value The intensity multiplier.
			 */
			void setAutoIlluminationAmount (float value) noexcept;

			/**
			 * @brief Changes the ambient occlusion intensity.
			 * @note This is a dynamic property.
			 * @param value The AO intensity (0.0 = no AO, 1.0 = full AO).
			 */
			void setAOIntensity (float value) noexcept;

			/**
			 * @brief Changes how much the atmospheric fog affects this surface.
			 * @note This is a dynamic property, packed into the material-properties G-buffer
			 * (A channel, high nibble) and read by AtmosphericFog.
			 * @param value 1.0 = fully fogged (the default), 0.0 = immune — HUD overlays,
			 * in-world icons and decals that must stay readable through the haze.
			 */
			void setFogResponse (float value) noexcept;

			/**
			 * @brief Changes how much the post-process ambient occlusion (SSAO, RTAO) darkens this surface.
			 * @note A dynamic property: material UBO slot 144 (`aoResponseParameters.x`), packed into the
			 * material-properties G-buffer (G channel, high nibble) the AO effects read. With an ambient occlusion
			 * TEXTURE the packed response is aoIntensity × this value; without one, this value alone (it was forced to
			 * 1.0 before 2026-10-27). JSON key "AOResponse".
			 * @param value 1.0 = fully occluded (the default), 0.0 = immune — an open water surface, which sees the whole
			 * sky (RTAO measures ~0 on it) but which screen-space AO darkens at grazing angles.
			 */
			void setAOResponse (float value) noexcept;

			/**
			 * @brief Changes how much the depth of field affects this surface.
			 * @note This is a dynamic property, packed into the material-properties G-buffer
			 * (A channel, low nibble) and read by DepthOfField.
			 * @param value 1.0 = fully defocused (the default), 0.0 = stays crisp whatever the
			 * focus distance.
			 */
			void setDoFMask (float value) noexcept;

			/**
			 * @brief Declares the material the visible FACE of light sources — a lamp's panel, a bulb's glass: its
			 * emission IS the light those sources already emit, so no indirect-diffuse estimator re-emits it (SSGI,
			 * RTGI, the irradiance probe volume). The camera and the reflections still see it.
			 * @note A dynamic property: material UBO slot 140 (`lightFaceParameters.x`), packed into the
			 * material-properties G-buffer (R channel, low nibble, bit 1) and exported as the RT material flag
			 * GPURTMaterialData::IsLightFace. AbstractLightEmitter::linkEmissiveMaterial() sets it; a material that
			 * several lights share (one panel model for many steady lamps) declares it itself, or through the JSON
			 * key "LightFace". Graphics doc 13-12 § 42.
			 * @param state True for the face of a light, false for a free emitter (the default).
			 */
			void setLightFace (bool state) noexcept;

			/**
			 * @brief Returns whether the material is the visible face of light sources (setLightFace()).
			 * @return bool
			 */
			[[nodiscard]]
			bool isLightFace () const noexcept;

			/**
			 * @brief Changes the clear coat factor.
			 * @note This is a dynamic property.
			 * @param value A value between 0.0 and 1.0.
			 */
			void setClearCoatFactor (float value) noexcept;

			/**
			 * @brief Changes the clear coat roughness.
			 * @note This is a dynamic property.
			 * @param value A value between 0.0 and 1.0.
			 */
			void setClearCoatRoughness (float value) noexcept;

			/* ==================== Subsurface Scattering Component Setters (Pre-creation) ==================== */

			/**
			 * @brief Sets the subsurface scattering component as scalar values.
			 * @warning This function is available before creation time.
			 * @param intensity The SSS intensity (0.0 = none, 1.0 = full). Default 0.0.
			 * @param radius The scatter radius. Default 1.0.
			 * @param color The SSS color tint. Default reddish (skin-like).
			 * @return bool
			 */
			bool setSubsurfaceComponent (float intensity = DefaultSubsurfaceIntensity, float radius = DefaultSubsurfaceRadius, const Base::PixelFactory::Color< float > & color = DefaultSubsurfaceColor) noexcept;

			/**
			 * @brief Sets the subsurface thickness component as a texture.
			 * @warning This function is available before creation time.
			 * @param texture A reference to a texture smart pointer for the thickness map.
			 * @return bool
			 */
			bool setSubsurfaceThicknessComponent (const std::shared_ptr< TextureResource::Abstract > & texture) noexcept;

			/* ==================== Sheen Component Setters (Pre-creation) ==================== */

			/**
			 * @brief Sets the sheen component as scalar values for fabric-like materials.
			 * @warning This function is available before creation time.
			 * @param color The sheen color tint (black = disabled). Default black.
			 * @param roughness The sheen roughness (0.0 = satin, 1.0 = wool). Default 0.5.
			 * @return bool
			 */
			bool setSheenComponent (const Base::PixelFactory::Color< float > & color = DefaultSheenColor, float roughness = DefaultSheenRoughness) noexcept;

			/**
			 * @brief Sets the sheen component as a texture for fabric-like materials.
			 * @warning This function is available before creation time.
			 * @param texture A reference to a texture smart pointer for the sheen color map.
			 * @param roughness The sheen roughness value. Default 0.5.
			 * @return bool
			 */
			bool setSheenComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float roughness = DefaultSheenRoughness) noexcept;

			/**
			 * @brief Sets the sheen roughness component as a texture (KHR_materials_sheen).
			 * @warning This function is available before creation time.
			 * @note ⚠️ The extension puts the sheen roughness in the **ALPHA** channel, and lets an
			 * asset pack it into the very image whose RGB carries the sheen colour — SheenCloth
			 * does. That is why this is a component of its own rather than a channel of the colour
			 * one: the two maps may also be different images, and they have different colour spaces
			 * (the colour is sRGB, this is linear data).
			 * @note The sampled channel MULTIPLIES the scalar roughness, whose default of 1.0 here
			 * makes the map the whole value.
			 * @param texture A reference to a texture smart pointer for the sheen roughness map.
			 * @param color The sheen colour the material keeps when no colour map is present.
			 * @param roughness The sheen roughness the map multiplies. Default 1.0.
			 * @param sourceChannel The texel channel holding the sheen roughness (glTF uses Alpha). Default Alpha.
			 * @return bool
			 */
			bool setSheenRoughnessComponent (const std::shared_ptr< TextureResource::Abstract > & texture, const Base::PixelFactory::Color< float > & color = DefaultSheenColor, float roughness = 1.0F, Base::PixelFactory::Channel sourceChannel = Base::PixelFactory::Channel::Alpha) noexcept;

			/* ==================== Anisotropy Component Setters (Pre-creation) ==================== */

			/**
			 * @brief Sets the anisotropy component as scalar values for brushed metal effects.
			 * @warning This function is available before creation time.
			 * @param anisotropy The anisotropy strength (-1..1, 0 = isotropic). Default 0.0.
			 * @param rotation The anisotropy direction rotation (0..1). Default 0.0.
			 * @return bool
			 */
			bool setAnisotropyComponent (float anisotropy = DefaultAnisotropy, float rotation = DefaultAnisotropyRotation) noexcept;

			/**
			 * @brief Sets the anisotropy component as a texture (direction flowmap).
			 * @warning This function is available before creation time.
			 * @param texture A reference to a texture smart pointer for the anisotropy direction map.
			 * @param anisotropy The anisotropy strength. Default 0.5.
			 * @param rotation The anisotropy direction rotation. Default 0.0.
			 * @return bool
			 */
			bool setAnisotropyComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float anisotropy = 0.5F, float rotation = DefaultAnisotropyRotation) noexcept;

			/* ==================== Subsurface Scattering Dynamic Property Setters (Post-creation) ==================== */

			/**
			 * @brief Changes the subsurface scattering intensity.
			 * @note This is a dynamic property.
			 * @param value A value between 0.0 and 1.0.
			 */
			void setSubsurfaceIntensity (float value) noexcept;

			/**
			 * @brief Changes the subsurface scattering radius.
			 * @note This is a dynamic property.
			 * @param value The scatter radius.
			 */
			void setSubsurfaceRadius (float value) noexcept;

			/**
			 * @brief Changes the subsurface scattering color.
			 * @note This is a dynamic property.
			 * @param color A reference to the SSS color tint.
			 */
			void setSubsurfaceColor (const Base::PixelFactory::Color< float > & color) noexcept;

			/* ==================== Sheen Dynamic Property Setters (Post-creation) ==================== */

			/**
			 * @brief Changes the sheen color.
			 * @note This is a dynamic property.
			 * @param color A reference to the sheen color tint.
			 */
			void setSheenColor (const Base::PixelFactory::Color< float > & color) noexcept;

			/**
			 * @brief Changes the sheen roughness.
			 * @note This is a dynamic property.
			 * @param value A value between 0.0 and 1.0.
			 */
			void setSheenRoughness (float value) noexcept;

			/* ==================== Anisotropy Dynamic Property Setters (Post-creation) ==================== */

			/**
			 * @brief Changes the anisotropy strength.
			 * @note This is a dynamic property.
			 * @param value A value between -1.0 and 1.0.
			 */
			void setAnisotropy (float value) noexcept;

			/**
			 * @brief Changes the anisotropy rotation.
			 * @note This is a dynamic property.
			 * @param value A value between 0.0 and 1.0.
			 */
			void setAnisotropyRotation (float value) noexcept;

			/* ==================== Transmission Component Setters (Pre-creation) ==================== */

			/**
			 * @brief Sets the transmission component as a scalar value.
			 * @warning This function is available before creation time.
			 * @param factor The transmission factor (0.0 = opaque, 1.0 = fully transmissive). Default 0.0.
			 * @param attenuationColor The Beer's law attenuation color. Default white (no absorption).
			 * @param attenuationDistance The distance for full attenuation. Default 1.0.
			 * @param thickness The material thickness. Default 1.0.
			 * @return bool
			 */
			bool setTransmissionComponent (float factor = DefaultTransmissionFactor, const Base::PixelFactory::Color< float > & attenuationColor = DefaultAttenuationColor, float attenuationDistance = DefaultAttenuationDistance, float thickness = DefaultThicknessFactor) noexcept;

			/**
			 * @brief Sets the transmission component as a texture (per-pixel transmission factor).
			 * @warning This function is available before creation time.
			 * @param texture A reference to a texture smart pointer for the transmission factor map.
			 * @param attenuationColor The Beer's law attenuation color. Default white (no absorption).
			 * @param attenuationDistance The distance for full attenuation. Default 1.0.
			 * @param thickness The material thickness. Default 1.0.
			 * @return bool
			 */
			bool setTransmissionComponent (const std::shared_ptr< TextureResource::Abstract > & texture, const Base::PixelFactory::Color< float > & attenuationColor = DefaultAttenuationColor, float attenuationDistance = DefaultAttenuationDistance, float thickness = DefaultThicknessFactor) noexcept;

			/**
			 * @brief Sets the transmission component using the GrabPass for screen-space refraction.
			 * @warning This function is available before creation time.
			 * @note When enabled, the material samples the GrabPass texture (bindless slot 4) with UV distortion
			 * based on IOR and surface normal, producing screen-space refraction instead of cubemap-based transmission.
			 * @param factor The transmission factor (0.0 = opaque, 1.0 = fully transmissive). Default 0.0.
			 * @param attenuationColor The Beer's law attenuation color. Default white (no absorption).
			 * @param attenuationDistance The distance for full attenuation. Default 1.0.
			 * @param thickness The material thickness. Default 1.0.
			 * @return bool
			 */
			bool setTransmissionComponentFromGrabPass (float factor = DefaultTransmissionFactor, const Base::PixelFactory::Color< float > & attenuationColor = DefaultAttenuationColor, float attenuationDistance = DefaultAttenuationDistance, float thickness = DefaultThicknessFactor) noexcept;

			/**
			 * @brief Sets the volume THICKNESS map (KHR_materials_volume).
			 * @warning This function is available before creation time.
			 * @note Its **G** channel MULTIPLIES `thicknessFactor`, giving a per-pixel volume depth. It
			 * feeds BOTH consumers of the thickness: Beer's law absorption and the LENGTH of the
			 * refraction ray whose exit point the screen-space refraction projects. It is DATA, never
			 * sRGB. Without it the factor applies uniformly.
			 * @param texture A reference to a texture smart pointer for the thickness map.
			 * @return bool
			 */
			bool setVolumeThicknessComponent (const std::shared_ptr< TextureResource::Abstract > & texture) noexcept;

			/**
			 * @brief Returns the GLSL expression giving the volume thickness at this fragment.
			 * @note ⚠️ THE single place the thickness is resolved. It has TWO consumers that must never
			 * disagree — Beer's law absorption in the light generator, and the LENGTH of the refraction
			 * ray whose exit point the screen-space refraction projects (three sites: standard,
			 * dispersion, low quality). KHR_materials_volume's thicknessTexture MULTIPLIES the factor,
			 * it does not replace it.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string volumeThicknessExpression () const noexcept;

			/**
			 * @brief Returns the GLSL expression giving the volume thickness at this fragment in WORLD units.
			 * @note KHR_materials_volume gives `thicknessFactor` in the MESH's space and `attenuationDistance`
			 * in WORLD space, so Beer's law divides a world thickness by a world distance: the mesh
			 * thickness times the model scale (`svModelScale`, averaged over its three axes — exact for a
			 * uniform scale). ⚠️ It needs `ShaderVariable::ModelScale` in the fragment stage, which
			 * generateVertexShaderCode() requests for every transmissive material (declaresTransmission()).
			 * @return std::string
			 */
			[[nodiscard]]
			std::string volumeThicknessWorldExpression () const noexcept;

			/**
			 * @brief Returns whether the material transmits light (a transmission component or factor).
			 * @note The ONE condition shared by the vertex requests and the light generator declaration.
			 * @return bool
			 */
			[[nodiscard]]
			bool declaresTransmission () const noexcept;

			/**
			 * @brief Returns whether the material's STRUCTURE lets the deferred light resolve shade it: lit, opaque, and
			 * none of the features the resolve does not model (clear coat, sheen, subsurface, anisotropy, iridescence,
			 * transmission, refraction, KHR specular maps, shore foam).
			 * @note Evaluated when the light generator is set up — some features are switched on by a VALUE at that time
			 * (a clear coat factor above 0) — and memorised in m_deferredLightingCompiled, which is what the CPU half
			 * reads: what the compiled ambient program writes, not what the parameters say later.
			 * @return bool
			 */
			[[nodiscard]]
			bool deferredLightingStructure () const noexcept;

			/**
			 * @brief Returns whether the material's DYNAMIC parameters keep the resolve's F0 = 0.04 assumption true: IOR 1.5
			 * and a neutral KHR specular factor and colour. The GPU half evaluates the same test on the uniform block.
			 * @return bool
			 */
			[[nodiscard]]
			bool deferredLightingParameters () const noexcept;

			/**
			 * @brief Enables or disables depth-based opacity for GrabPass transmission.
			 * @warning This function is available before creation time.
			 * @note When enabled, the fragment shader samples the grab pass depth buffer to compute the water
			 * column depth per-pixel and uses it as the thickness in Beer's law attenuation.
			 * Requires grab pass transmission to be active.
			 * @param state True to enable depth-based opacity, false to disable.
			 */
			void enableDepthBasedOpacity (bool state) noexcept;

			/**
			 * @brief Declares the WATER behind the surface: the surface becomes the interface of that water, and the
			 * material its ONE statement (Interface::waterVolume(), owner decision 2026-11-24).
			 * @warning This function is available while the material loads only (before its load succeeds): the
			 * statement is read without a lock afterwards.
			 * @note One call sets everything the surface reads of its water, so that nothing is typed twice:
			 * - the transmission through the grab pass, fully transmissive, absorbed by the water's own attenuation
			 *   (setTransmissionComponentFromGrabPass());
			 * - the real water column as the absorption's thickness (enableDepthBasedOpacity());
			 * - the index of refraction of water (Scenes::WaterMedium::RefractiveIndex);
			 * - the water's diffuse reflectance (Scenes::WaterMedium::diffuseReflectance(), material UBO slot 148,
			 *   `volumeReflectance.rgb`): what the BACK face shows where it reflects — seen from inside the water, the
			 *   total internal reflection around Snell's window is the water itself, lit from the other side of the
			 *   surface by the direct lights and the sky.
			 * @note A sea that wears the material answers this water to the scene (Renderable::AbstractSea): it is drawn
			 * on both sides and the scene gets its underwater view.
			 * @warning ⚠️ The dynamic setters of those values (setIOR(), setAttenuationColor(), setAttenuationDistance())
			 * stay free: called afterwards, they make the surface disagree with the water it declared.
			 * @param water A reference to the water. One without extinction (a default-constructed one) is refused.
			 * @param thickness The transmission's thickness factor: how far the refraction displaces what is seen
			 * through the surface. Default 1.0.
			 * @return bool False when the material is already loaded or the water has no extinction: nothing changed.
			 */
			[[nodiscard]]
			bool setWaterVolume (const Scenes::WaterMedium & water, float thickness = DefaultThicknessFactor) noexcept;

			/**
			 * @brief Enables a foam band along the shore line: where the water column measured by the depth-based opacity
			 * thins to nothing, the surface turns to a lit, rough, opaque foam.
			 * @warning This function is available before creation time. Needs enableDepthBasedOpacity(true) and the grab-pass
			 * transmission; without them (or in the low-quality tier, which has no grab pass) the foam is absent.
			 * @note The band follows the VERTICAL water depth under the surface (the view ray's column projected on the world
			 * up), so it keeps its width whatever the viewing angle, and it moves with a displaced surface (ocean waves
			 * running up the beach). Its edge is broken by a procedural world-space noise, faded to its mean where a pattern
			 * cell gets smaller than a pixel. The foam folds into the lighting inputs — albedo toward the foam colour,
			 * roughness toward the foam roughness, transmission toward zero — so the sun, the shadows and the sky light it
			 * like any other surface. Technique: W. Toman, "Rendering Water as a Post-process Effect", 2010 (foam from the
			 * depth difference against the scene), the shoreline foam of Crest (MIT, wave-harmonic/crest).
			 * @note On an OCEAN geometry (Geometry::OceanSurfaceResource) the colour and the roughness also dress the
			 * whitecaps the sea state produces (Graphics::OceanWaveParameters::whitecapThreshold…): the foam coverage is
			 * max(shore band, whitecaps). Without enableShoreFoam() an ocean shows no whitecaps.
			 * @param color The foam colour (linear).
			 * @param width The water depth, in metres, at which the band has faded out. Default 1.5.
			 * @param coverage The foam amount at the water line (0-1). Default 1.
			 * @param patternScale The noise cells per metre (larger = finer foam patches). Default 1.
			 * @param roughness The foam roughness. Default 0.9.
			 */
			void enableShoreFoam (const Base::PixelFactory::Color< float > & color, float width = 1.5F, float coverage = 1.0F, float patternScale = 1.0F, float roughness = 0.9F) noexcept;

			/* ==================== Iridescence Component Setters (Pre-creation) ==================== */

			/**
			 * @brief Sets the iridescence component (thin-film interference) as scalar values.
			 * @warning This function is available before creation time.
			 * @param factor The iridescence factor (0.0 = none, 1.0 = full). Default 0.0.
			 * @param ior The thin film IOR (1.0-2.333). Default 1.3.
			 * @param thicknessMin The minimum thin film thickness in nm. Default 100.
			 * @param thicknessMax The maximum thin film thickness in nm. Default 400.
			 * @return bool
			 */
			bool setIridescenceComponent (float factor = DefaultIridescenceFactor, float ior = DefaultIridescenceIOR, float thicknessMin = DefaultIridescenceThicknessMin, float thicknessMax = DefaultIridescenceThicknessMax) noexcept;

			/**
			 * @brief Sets the iridescence component with a texture (per-pixel iridescence factor).
			 * @warning This function is available before creation time.
			 * @param texture A reference to a texture smart pointer for the iridescence factor map.
			 * @param ior The thin film IOR (1.0-2.333). Default 1.3.
			 * @param thicknessMin The minimum thin film thickness in nm. Default 100.
			 * @param thicknessMax The maximum thin film thickness in nm. Default 400.
			 * @return bool
			 */
			bool setIridescenceComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float ior = DefaultIridescenceIOR, float thicknessMin = DefaultIridescenceThicknessMin, float thicknessMax = DefaultIridescenceThicknessMax) noexcept;

			/**
			 * @brief Sets the iridescence THICKNESS map (KHR_materials_iridescence).
			 * @warning This function is available before creation time.
			 * @note A SECOND map, independent of the factor one. Its **G** channel places each texel
			 * between thicknessMinimum and thicknessMaximum: `mix(min, max, texel.g)`. It is DATA,
			 * never sRGB. Without it the film thickness is the MAXIMUM — the spec's fallback, not
			 * the midpoint.
			 * @param texture A reference to a texture smart pointer for the thickness map.
			 * @param thicknessMin The minimum thin film thickness in nm. Default 100.
			 * @param thicknessMax The maximum thin film thickness in nm. Default 400.
			 * @return bool
			 */
			bool setIridescenceThicknessComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float thicknessMin = DefaultIridescenceThicknessMin, float thicknessMax = DefaultIridescenceThicknessMax) noexcept;

			/* ==================== Dispersion Component Setters (Pre-creation) ==================== */

			/**
			 * @brief Sets the chromatic dispersion component (KHR_materials_dispersion).
			 * @warning This function is available before creation time.
			 * @param dispersion The dispersion value (0.0 = off). Typical: diamond 0.362, emerald 0.53.
			 * @return bool
			 */
			bool setDispersionComponent (float dispersion) noexcept;

			/* ==================== Iridescence Dynamic Property Setters (Post-creation) ==================== */

			/**
			 * @brief Changes the iridescence factor.
			 * @note This is a dynamic property.
			 * @param value A value between 0.0 and 1.0.
			 */
			void setIridescenceFactor (float value) noexcept;

			/**
			 * @brief Changes the iridescence thin film IOR.
			 * @note This is a dynamic property.
			 * @param value A value between 1.0 and 2.333.
			 */
			void setIridescenceIOR (float value) noexcept;

			/**
			 * @brief Changes the iridescence minimum film thickness.
			 * @note This is a dynamic property.
			 * @param value The minimum thickness in nanometers.
			 */
			void setIridescenceThicknessMin (float value) noexcept;

			/**
			 * @brief Changes the iridescence maximum film thickness.
			 * @note This is a dynamic property.
			 * @param value The maximum thickness in nanometers.
			 */
			void setIridescenceThicknessMax (float value) noexcept;

			/* ==================== Dispersion Dynamic Property Setters (Post-creation) ==================== */

			/**
			 * @brief Changes the chromatic dispersion value.
			 * @note This is a dynamic property.
			 * @param value The dispersion value (0.0 = off).
			 */
			void setDispersion (float value) noexcept;

			/* ==================== Specular Component Setters (KHR_materials_specular) ==================== */

			/**
			 * @brief Sets the specular component (KHR_materials_specular).
			 * @warning This function is available before creation time.
			 * @param factor The specular factor that scales dielectric F0 (0.0=no specular, 1.0=default). Default 1.0.
			 * @param color The specular color that tints dielectric F0. Default white (no tint).
			 * @return bool
			 */
			bool setSpecularComponent (float factor, const Base::PixelFactory::Color< float > & color = DefaultSpecularColor) noexcept;

			/**
			 * @brief Sets the specular FACTOR from a texture (KHR_materials_specular specularTexture).
			 * @warning This function is available before creation time.
			 * @note glTF stores that value in the texture's **A channel** and MULTIPLIES it by the
			 * scalar factor, so the factor stays meaningful and is folded into the sampled variable by
			 * the component codegen — never re-apply it downstream.
			 * @param texture A reference to a texture resource smart pointer.
			 * @param factor The specular factor the texel is multiplied by. Default 1.0.
			 * @return bool
			 */
			bool setSpecularComponent (const std::shared_ptr< TextureResource::Abstract > & texture, float factor = DefaultSpecularFactor) noexcept;

			/**
			 * @brief Sets the specular COLOUR from a texture (KHR_materials_specular specularColorTexture).
			 * @warning This function is available before creation time.
			 * @note A SECOND map, independent of the factor one: glTF's `specularColorTexture` carries
			 * the F0 tint in its RGB and is **sRGB-encoded**, and it MULTIPLIES `specularColorFactor`.
			 * @param texture A reference to a texture resource smart pointer.
			 * @param color The specular colour the texel is multiplied by. Default white (no tint).
			 * @return bool
			 */
			bool setSpecularColorComponent (const std::shared_ptr< TextureResource::Abstract > & texture, const Base::PixelFactory::Color< float > & color = DefaultSpecularColor) noexcept;

			/**
			 * @brief Sets the specular colour map with an UNCLAMPED three-component factor.
			 * @warning See setSpecularColor(const Vector< 3, float > &) for why a Color cannot
			 * carry this value.
			 * @param texture A reference to a texture smart pointer for the specular colour map.
			 * @param factor The linear specular colour factor the map multiplies. May exceed 1.
			 * @return bool
			 */
			bool setSpecularColorComponent (const std::shared_ptr< TextureResource::Abstract > & texture, const Base::Math::Vector< 3, float > & factor) noexcept;

			/* ==================== Specular Dynamic Property Setters (Post-creation) ==================== */

			/**
			 * @brief Changes the specular factor (KHR_materials_specular).
			 * @note This is a dynamic property.
			 * @param value The specular factor (0.0 = no specular highlight, 1.0 = default).
			 */
			void setSpecularFactor (float value) noexcept;

			/**
			 * @brief Changes the specular color (KHR_materials_specular).
			 * @note This is a dynamic property.
			 * @param color A reference to the specular color tint.
			 */
			void setSpecularColor (const Base::PixelFactory::Color< float > & color) noexcept;

			/**
			 * @brief Sets the specular colour factor from an UNCLAMPED three-component factor.
			 * @warning ⚠️ `KHR_materials_specular` allows `specularColorFactor` **above 1.0**, so
			 * that a material's IOR does not cap its specular response — `SpecularTest`'s last row
			 * exists to check exactly that, and its final sphere must read as a mirror ball. A
			 * `PixelFactory::Color` cannot carry it: its constructor clamps every component to
			 * [0, 1], which is right for a colour and wrong for a MULTIPLIER. Hence this overload,
			 * rather than widening a foundation type used everywhere.
			 * @note Energy conservation is unaffected: the shader already clamps the RESULT
			 * (`F0 = min(dielectricF0 * specularColor * specularFactor, 1)`).
			 * @param factor The linear specular colour factor. Components may exceed 1.
			 */
			void setSpecularColor (const Base::Math::Vector< 3, float > & factor) noexcept;

			/* ==================== Emissive Strength Component (KHR_materials_emissive_strength) ==================== */

			/**
			 * @brief Sets the emissive strength HDR multiplier (KHR_materials_emissive_strength).
			 * @warning This function is available before creation time.
			 * @param strength The emissive strength multiplier (>= 0.0, default 1.0). Values > 1.0 enable HDR bloom.
			 * @return bool
			 */
			bool setEmissiveStrength (float strength) noexcept;

			/**
			 * @brief Changes the emissive strength HDR multiplier (KHR_materials_emissive_strength).
			 * @note This is a dynamic property.
			 * @param value The emissive strength multiplier (>= 0.0).
			 */
			void setEmissiveStrengthValue (float value) noexcept;

			/* ==================== Transmission Dynamic Property Setters (Post-creation) ==================== */

			/**
			 * @brief Changes the transmission factor.
			 * @note This is a dynamic property.
			 * @param value A value between 0.0 and 1.0.
			 */
			void setTransmissionFactor (float value) noexcept;

			/**
			 * @brief Changes the attenuation color for Beer's law.
			 * @note This is a dynamic property.
			 * @param color A reference to the attenuation color.
			 */
			void setAttenuationColor (const Base::PixelFactory::Color< float > & color) noexcept;

			/**
			 * @brief Changes the attenuation distance for Beer's law.
			 * @note This is a dynamic property.
			 * @param value The distance in meters.
			 */
			void setAttenuationDistance (float value) noexcept;

			/**
			 * @brief Changes the material thickness factor.
			 * @note This is a dynamic property.
			 * @param value The thickness value.
			 */
			void setThicknessFactor (float value) noexcept;

		private:

			/** @copydoc EmEn::Resources::ResourceTrait::onLoadFinishing() */
			[[nodiscard]]
			bool onLoadFinishing () noexcept override;

			/**
			 * @brief Records a component declared by its source, in the JSON definition format (graphics § 40, L5).
			 * @param key The component's JSON key.
			 * @param type The component.
			 * @param source The source.
			 * @param block The component's block, its scalars already set ("Value", "Scale", "Amount"…).
			 * @param enableAlpha The albedo's alpha.
			 * @return bool
			 */
			[[nodiscard]]
			bool declareSource (const char * key, ComponentType type, const TextureSource & source, Json::Value block, bool enableAlpha) noexcept;

			/** @copydoc EmEn::Graphics::Material::Interface::onBeforeCreation() */
			void onBeforeCreation () noexcept override;

			/**
			 * @brief Turns a material that DECLARES blending but carries a binary coverage mask into a
			 * real cutout.
			 *
			 * @note An asset routinely mis-declares a coverage mask as a blend: glTF `alphaMode = BLEND`
			 * on foliage, and on this engine's side setOpacityComponent() arms BlendingMode::Normal
			 * because a material manifest has no JSON key to ask for a cutout. The cost is not cosmetic:
			 * a blended surface writes DEPTH and the whole G-buffer wherever its alpha clears the blend
			 * floor, so every G-buffer effect — reflections first — applies on the leaf QUAD instead of
			 * on the visible leaves. The same defect was fixed for the shadow maps alone in
			 * requiresAlphaTestedShadows(); this is the colour pass catching up, at the root rather
			 * than per-pass.
			 * @note It is decided on the PIXELS, never on the declaration: only an alpha channel that is
			 * actually binary is promoted (TextureResource::Abstract::isBinaryAlphaMask()). Graded alpha
			 * is left blended — promoting a decal at a uniform opacity of 0.35 would erase it.
			 */
			void promoteBinaryCoverageToCutout () noexcept;

			/** @copydoc EmEn::Graphics::Material::Interface::create() noexcept */
			[[nodiscard]]
			bool create (Renderer & renderer, const std::stop_token & stopToken) noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::updateVideoMemory() */
			bool updateVideoMemory (uint32_t frameIndex) noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::destroy() noexcept */
			void destroy () noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::getSharedUniformBufferIdentifier() */
			[[nodiscard]]
			std::string getSharedUniformBufferIdentifier () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::createElementInSharedBuffer() */
			[[nodiscard]]
			bool createElementInSharedBuffer (Renderer & renderer, const std::string & identifier) noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::createDescriptorSetLayout() */
			[[nodiscard]]
			bool createDescriptorSetLayout (Vulkan::LayoutManager & layoutManager, const std::string & identifier) noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::createDescriptorSet() */
			[[nodiscard]]
			bool createDescriptorSet (Renderer & renderer, const Vulkan::UniformBufferObject & uniformBufferObject) noexcept override;

			/**
			 * @brief Creates the texture components and gives ONE binding to each DISTINCT texture: the first component
			 * (in ComponentType order) showing a texture leads its binding, every other component showing the same
			 * texture shares that binding and that sampler (graphics § 39, D1).
			 * @note Fills m_textureBindings in binding order (binding 0 is the UBO, the textures start at 1).
			 * @param renderer A reference to the graphics renderer.
			 * @param stopToken The stop token of the load task (Resources::ResourceTrait::LoadStopScope).
			 * @return bool
			 */
			[[nodiscard]]
			bool createTextureComponents (Renderer & renderer, const std::stop_token & stopToken) noexcept;

			/**
			 * @brief Creates one texture component (createTextureComponents()): the first to show its texture leads a new
			 * binding (nextBinding, then incremented), a later one shares the leader's binding and sampler.
			 * @param renderer A reference to the graphics renderer.
			 * @param componentType The component's type.
			 * @param component A reference to the texture component.
			 * @param nextBinding A reference to the next free binding.
			 * @param stopToken The stop token of the load task (Resources::ResourceTrait::LoadStopScope).
			 * @return bool False when the component could not be created (or the stop cut it short).
			 */
			[[nodiscard]]
			bool createTextureComponent (Renderer & renderer, ComponentType componentType, Component::Texture & component, uint32_t & nextBinding, const std::stop_token & stopToken) noexcept;

			/**
			 * @brief Parses the components of a material definition, from the albedo to the iridescence; each failure
			 * is logged.
			 * @param data The material definition.
			 * @param serviceProvider A reference to the service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseComponents (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Plans the texture packing of a material definition (graphics § 39, L2): the canonical maps read at
			 * the same UVs (D11) are packed — albedo + opacity, AO / roughness / metalness / height — into
			 * generated images and textures, and the definition is rewritten so those maps read them (their name, their
			 * SourceChannel). Everything else of the definition is kept.
			 * @note Before any texture is requested: a requested texture is loaded and uploaded at once.
			 * @param source The material definition.
			 * @param packed The rewritten definition, written only when something was packed.
			 * @param serviceProvider A reference to the service provider.
			 * @return bool True when the definition was rewritten.
			 */
			[[nodiscard]]
			bool planPackedTextures (const Json::Value & source, Json::Value & packed, Resources::AbstractServiceProvider & serviceProvider) const noexcept;

			/**
			 * @brief Plans the GPU-ready textures of a material definition (graphics § 40, L2): the GPUTextures entries of
			 * its texture set — the "TextureSet" key, else the material's name — replace the SOURCE of the components the
			 * definition declares as textures (their name, their SourceChannel); a component declared as a value, or
			 * absent, is untouched, and a component no entry serves keeps its image (the repack then takes the rest).
			 * @note Before any texture is requested, and before the repack. An ambiguous set is refused (logged): nothing
			 * is rewritten.
			 * @param source The material definition.
			 * @param resolved The rewritten definition, written only when an entry was used.
			 * @param serviceProvider A reference to the service provider.
			 * @return bool True when the definition was rewritten; false when nothing was (or "TextureSet" is not a string,
			 * logged — the material then uses its sources).
			 */
			[[nodiscard]]
			bool planGPUTextures (const Json::Value & source, Json::Value & resolved, Resources::AbstractServiceProvider & serviceProvider) const noexcept;

			/**
			 * @brief Returns the number of distinct textures the material's texture components show.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t distinctTextureCount () const noexcept;

			/**
			 * @brief Parses the albedo component from JSON data.
			 * @param data A reference to the JSON data.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseAlbedoComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the roughness component from JSON data.
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseRoughnessComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the metalness component from JSON data.
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseMetalnessComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the normal component from JSON data.
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseNormalComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the height component from JSON data for parallax occlusion mapping.
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseHeightComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the reflection component from JSON data.
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseReflectionComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the refraction component from JSON data.
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseRefractionComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the auto-illumination component from JSON data.
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseAutoIlluminationComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the opacity component from JSON data (owner's 3-rule contract).
			 * @note Type Value = global transparency, blending (rule 1). Texture WITH AlphaThreshold
			 * key = binary cutout, alpha test, stays opaque (rule 2). Texture WITHOUT AlphaThreshold
			 * = grayscale per-pixel alpha scale, blending (rule 3).
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseOpacityComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the ambient occlusion component from JSON data.
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseAmbientOcclusionComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the reflectivity map component from JSON data.
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseReflectivityMapComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the clear coat component from JSON data.
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseClearCoatComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the subsurface scattering component from JSON data.
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseSubsurfaceComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the sheen component from JSON data.
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseSheenComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the anisotropy component from JSON data.
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseAnisotropyComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the transmission component from JSON data.
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseTransmissionComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the iridescence component from JSON data.
			 * @param data A reference to the JSON data.
			 * @param serviceProvider A reference to the resource manager through a service provider.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseIridescenceComponent (const Json::Value & data, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Parses the specular component (KHR_materials_specular) from JSON data.
			 * @note { "Type": "Value", "Data": <factor>, "Color": [...] } (docs/material-json-format.md). An absent component
			 * keeps the defaults; a present one of the wrong shape is refused.
			 * @param data A reference to the JSON data.
			 * @return bool False when the component is not an object, its type not 'Value', its factor not a finite number
			 * or its color not an array.
			 */
			[[nodiscard]]
			bool parseSpecularComponent (const Json::Value & data) noexcept;

			/**
			 * @brief Parses one optional companion TEXTURE MAP, declared as a TOP-LEVEL component.
			 * @note ⚠️ THE single place a companion map is read, and the rule the JSON material
			 * format follows: a feature's maps are top-level components named after their
			 * `ComponentType`, never nested inside another block and never conditional on how that
			 * block was filled. Before 2026-08-29 `ClearCoatRoughness` was read only when
			 * `ClearCoat` itself happened to be a texture — so a scalar clear coat silently dropped
			 * its roughness map — while `ClearCoatNormal`, `SpecularColor`, `IridescenceThickness`
			 * and `VolumeThickness` had no JSON path at all.
			 * @note ⚠️ sRGB is decided by the VARIABLE NAME: `Component::Texture` enables it when the
			 * name ends with "Color". That is why `SurfaceSpecularColor` is sRGB (glTF declares
			 * `specularColorTexture` as such) while the thickness maps stay linear. Renaming one of
			 * these variables silently changes its colour space.
			 * @param data A reference to the material JSON value.
			 * @param componentName The top-level key to look for. Absent is not an error.
			 * @param componentType The component slot to fill.
			 * @param samplerName The GLSL sampler name.
			 * @param variableName The GLSL surface variable name.
			 * @param serviceProvider A reference to the service provider.
			 * @return bool
			 */
			bool parseTextureMapComponent (const Json::Value & data, const char * componentName, ComponentType componentType, const char * samplerName, const char * variableName, Resources::AbstractServiceProvider & serviceProvider) noexcept;

			/**
			 * @brief Writes the diffuse reflectance of the volume behind the surface (material UBO slot 148,
			 * `volumeReflectance.rgb`): what the back face of a depth-based-opacity surface shows where it reflects.
			 * @note The water's, through setWaterVolume() alone: black (the default) leaves that mirror dark.
			 * @param reflectance The reflectance per channel (red, green, blue), each clamped to [0, 1].
			 */
			void setVolumeReflectance (const Base::Math::Vector< 3, float > & reflectance) noexcept EMEN_EXCLUDES(m_propertiesAccess);

			/**
			 * @brief Raises every frame region after a change of the material properties, and registers the material for
			 * the renderer's per-frame flush when it is not registered yet (DirtyFrameRegions) — the single path every
			 * dynamic setter takes, AFTER it released the properties lock.
			 */
			void markVideoMemoryDirty () noexcept EMEN_EXCLUDES(m_propertiesAccess);

			/**
			 * @brief Registers the material for the renderer's next flush.
			 */
			void requestFlush () noexcept;

			/**
			 * @brief Writes the material properties into every frame region, at the creation, and arms the region tracking.
			 * @return bool
			 */
			[[nodiscard]]
			bool writeEveryRegion () noexcept EMEN_EXCLUDES(m_propertiesAccess);

			/**
			 * @brief Generates the fragment shader code for a specific texture component.
			 * @param componentType The component type to find in the material.
			 * @param codeGenerator A reference to a function to generate the actual code.
			 * @param fragmentShader A reference to the fragment shader being generated.
			 * @param materialSet The current material set.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateTextureComponentFragmentShader (ComponentType componentType, const std::function< bool (Saphir::FragmentShader &, const Component::Texture *) > & codeGenerator, Saphir::FragmentShader & fragmentShader, uint32_t materialSet) const noexcept;

			/**
			 * @brief Returns the right texture coordinates for a component.
			 * @param component A pointer to the texture component.
			 * @return const char *
			 */
			[[nodiscard]]
			const char * textCoords (const Component::Texture * component) const noexcept;

			/**
			 * @brief Declares the environment frame in the fragment shader: `reflectionI` (the world incident
			 * vector) and `reflectionNormal` (the world-space shading normal, normal-mapped, TURNED TOWARD THE
			 * VIEWER on a back face).
			 * @note One definition for every environment consumer; call it once per fragment shader.
			 * @param fragmentShader A reference to the fragment shader.
			 */
			void declareEnvironmentFrame (Saphir::FragmentShader & fragmentShader) const noexcept;

			/**
			 * @brief Returns the GLSL texture coordinates expression with the component's UV
			 * transform applied (uv * scale + offset, from the material UBO — identity neutral).
			 * @param componentType The component type (selects the UBO transform slot).
			 * @param component A pointer to the texture component.
			 * @param coordinates The coordinates to transform. Default: the component's own (textCoords()).
			 * @return std::string
			 */
			[[nodiscard]]
			std::string transformedTexCoords (ComponentType componentType, const Component::Texture * component, const std::string & coordinates = {}) const noexcept;

			/**
			 * @brief Returns whether a texture binding is read through ONE shared fetch (graphics § 39, D10): a packed
			 * canonical texture read by two components or more at the base UVs (the height is not: the parallax marches
			 * it at its own UVs).
			 * @param binding The binding.
			 * @return bool
			 */
			[[nodiscard]]
			bool sharesFetch (uint32_t binding) const noexcept;

			/**
			 * @brief Returns the GLSL texel of a component: the shared fetch of its binding (sharesFetch()), else its own
			 * `texture()` at its transformed coordinates.
			 * @param componentType The component type.
			 * @param component A pointer to the texture component.
			 * @return std::string A vec4 expression.
			 */
			[[nodiscard]]
			std::string texelExpression (ComponentType componentType, const Component::Texture * component) const noexcept;

			/**
			 * @brief Declares the shared fetches (D10), once each, after the parallax computed the coordinates: one vec4
			 * per shared binding, read at the UVs of the component leading the binding (D11: every reader has the same).
			 * @param fragmentShader A reference to the fragment shader.
			 * @param materialSet The material descriptor set index.
			 * @return bool
			 */
			[[nodiscard]]
			bool declareSharedFetches (Saphir::FragmentShader & fragmentShader, uint32_t materialSet) const noexcept;

			/**
			 * @brief Returns the GLSL name of the material's roughness BEFORE the shore foam: the roughness component's
			 * variable, or the UBO value.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string roughnessInputExpression () const noexcept;

			/**
			 * @brief Returns the GLSL name of the material's transmission factor BEFORE the shore foam: the transmission
			 * component's variable, or the UBO value.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string transmissionFactorExpression () const noexcept;

			/**
			 * @brief Generates the shore foam (enableShoreFoam()): its coverage and the albedo, roughness and transmission
			 * it folds, under the names setupLightGenerator() declared.
			 * @note Called LAST by generateFragmentShaderCode(): it reads the water column of the grab-pass code and every
			 * component variable. Where the column is not measured (no depth-based opacity, low-quality tier, no bindless),
			 * the coverage is zero and the folds pass the inputs through.
			 * @param generator A reference to the shader generator.
			 * @param fragmentShader A reference to the fragment shader.
			 * @return bool
			 */
			bool generateShoreFoamFragmentShader (Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader) const noexcept;

			/**
			 * @brief Returns the texture component feeding the alpha test, if any.
			 * @note The alpha source is the opacity texture component when present, the albedo
			 * texture (alpha channel) otherwise. Used by the cutout codegen and the alpha-tested
			 * shadow path so both read the same source by construction.
			 * @return const Component::Texture *
			 */
			[[nodiscard]]
			const Component::Texture * alphaSourceTextureComponent () const noexcept;

			/**
			 * @brief Returns the statement of SurfaceImposterRelief: how far in front of its card an imposter stands, in radii.
			 * @param depth The GLSL float expression of the bake's depth in one view, premultiplied by the coverage.
			 * @param coverage The GLSL float expression of the coverage, the same way.
			 * @param tilt The GLSL float expression of how far the card stands in front of the plane of that view, in radii.
			 * @return std::string
			 */
			[[nodiscard]]
			static std::string imposterReliefStatement (const std::string & depth, const std::string & coverage, const std::string & tilt) noexcept;

			/**
			 * @brief Makes a vertex stage build the octahedral imposter's card (Saphir::AbstractVertexStage::enableImposterBillboarding()):
			 * declares the material uniform block it reads the bounds and the grid from. For the colour and the shadow passes.
			 * @pre The material is an imposter (setImposterAtlas()) and the program has the material set.
			 * @param generator A reference to the shader generator.
			 * @param vertexShader A reference to the vertex stage.
			 * @param shadowPass The stage belongs to a shadow pass, which writes the depth of the relief. Default false.
			 * @return bool
			 */
			[[nodiscard]]
			bool enableImposterBillboarding (const Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & vertexShader, bool shadowPass = false) const noexcept;

			/**
			 * @brief Declares hashedDraws(vec3 anchor): two independent uniform draws in ]0, 1], the same ones wherever the anchor is seen
			 * from, about one new pair per pixel.
			 * @note It reads derivatives: call it in UNIFORM control flow, never inside a branch.
			 * @param fragmentShader A reference to the fragment shader.
			 * @return bool
			 */
			[[nodiscard]]
			static bool declareHashedDraws (Saphir::FragmentShader & fragmentShader) noexcept;

			/**
			 * @brief Returns the statements that draw ONE of the three views of an imposter, with the weight it has in their blend:
			 * imposterDraws (x for the cutout, y spent on the view), imposterViewEnds, imposterView, imposterCoordinates,
			 * imposterAtlasSize and imposterLevel.
			 * @note Stochastic texture filtering: Pharr, Wronski, Salvi & Fajardo, "Filtering After Shading with Stochastic Texture
			 * Filtering", Proc. ACM Comput. Graph. Interact. Tech. 7(1), 2024.
			 * @pre declareHashedDraws(), and the vertex stage of enableImposterBillboarding().
			 * @param sampler The GLSL name of one of the two atlases (they have the same size).
			 * @param levelBias What is added to the mip level (GLSL literal).
			 * @return std::string
			 */
			[[nodiscard]]
			static std::string imposterViewDrawStatements (const std::string & sampler, const std::string & levelBias) noexcept;

			/**
			 * @brief Returns the GLSL statement discarding the fragment when @a alpha fails the cutout, and declares
			 * what that statement needs in @a fragmentShader.
			 * @note The ONE place the fixed and the hashed cutouts are spelled, for the three sites that test an alpha:
			 * the albedo alpha, the opacity component and the shadow pass. The hashed threshold reads derivatives:
			 * the statement must be emitted in UNIFORM control flow, never inside a branch.
			 * @pre On an imposter, imposterViewDrawStatements() was emitted before: its draw is the threshold.
			 * @param fragmentShader A reference to the fragment shader.
			 * @param alpha The GLSL expression of the alpha under test.
			 * @return std::string An empty string when a declaration failed.
			 */
			[[nodiscard]]
			std::string alphaCutoutStatement (Saphir::FragmentShader & fragmentShader, const std::string & alpha) const noexcept;

			/**
			 * @brief Returns the GLSL name/expression carrying the FINAL albedo.
			 * @note With vertex colours enabled this is the folded variable (SurfaceAlbedoFinal),
			 * declared once at the top of the fragment shader; otherwise it is the albedo texture
			 * component's variable or the material UBO colour. Every consumer (light generator,
			 * fragment colour, alpha test) must go through this so they all read the same value.
			 * @warning Decidable from the FLAG alone: setupLightGenerator() runs before the
			 * fragment stage is generated.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string albedoExpression () const noexcept;

			/**
			 * @brief Copies each texture component's UV transform into its material UBO slot.
			 * @note Called at creation time, before the first video memory update — the
			 * components are the single source of truth (loader and JSON paths both land there).
			 */
			void syncComponentUVWTransforms () noexcept;

			/**
			 * @brief Generates fragment shader code for bindless reflection using the scene's environment cubemap.
			 * @note Used when automatic reflection is enabled AND bindless textures are supported.
			 * @param generator A reference to the shader generator.
			 * @param fragmentShader A reference to the fragment shader being generated.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateBindlessReflectionFragmentShader (const Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader) const noexcept;

			/**
			 * @brief Generates fragment shader code for bindless refraction using the scene's environment cubemap.
			 * @note Used when automatic refraction is enabled AND bindless textures are supported.
			 * @param generator A reference to the shader generator.
			 * @param fragmentShader A reference to the fragment shader being generated.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateBindlessRefractionFragmentShader (const Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader) const noexcept;

			/**
			 * @brief Generates fragment shader code for bindless transmission using the scene's prefiltered cubemap.
			 * @note Used when automatic transmission is enabled AND bindless textures are supported.
			 * @param generator A reference to the shader generator.
			 * @param fragmentShader A reference to the fragment shader being generated.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateBindlessTransmissionFragmentShader (const Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader) const noexcept;

			/**
			 * @brief Generates fragment shader code for screen-space transmission using the GrabPass texture.
			 * @note Samples the GrabPass (bindless 2D slot 4) with UV distortion based on IOR and surface normal.
			 * @param generator A reference to the shader generator.
			 * @param fragmentShader A reference to the fragment shader being generated.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateGrabPassTransmissionFragmentShader (const Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader) const noexcept;

			/* Uniform buffer object layout (STD140 aligned, 80 floats = 320 bytes):
			 * vec4 albedoColor			  (offset 0-3)
			 * float roughness			   (offset 4)
			 * float metalness			   (offset 5)
			 * float normalScale			 (offset 6)
			 * float specularFactor		  (offset 7)  - KHR_materials_specular factor (scales dielectric F0)
			 * float ior					 (offset 8)  - Index of refraction for glass/transparent
			 * float iblIntensity			(offset 9)  - IBL contribution intensity (0.0-1.0)
			 * float autoIlluminationAmount  (offset 10) - Emissive intensity multiplier
			 * float aoIntensity			 (offset 11) - Ambient occlusion intensity
			 * vec4 autoIlluminationColor	(offset 12-15) - Emissive color
			 * float clearCoatFactor		 (offset 16) - Clear coat intensity (0.0-1.0)
			 * float clearCoatRoughness	  (offset 17) - Clear coat roughness (0.0-1.0)
			 * float subsurfaceIntensity	 (offset 18) - SSS master weight + wrap amount (0.0-1.0)
			 * float subsurfaceRadius		(offset 19) - SSS scatter distance for thickness falloff
			 * vec4 subsurfaceColor		  (offset 20-23) - SSS scattered light color tint
			 * vec4 sheenColor			   (offset 24-27) - Sheen color tint (black = disabled)
			 * float sheenRoughness		  (offset 28) - Sheen roughness (0.0 = satin, 1.0 = wool)
			 * float anisotropy			 (offset 29) - Anisotropy strength (-1..1, 0 = isotropic)
			 * float anisotropyRotation	 (offset 30) - Anisotropy direction rotation (0..1)
			 * float transmissionFactor	 (offset 31) - Transmission weight (0.0 = opaque, 1.0 = transmissive)
			 * vec4 attenuationColor		(offset 32-35) - Beer's law absorption color
			 * float attenuationDistance	(offset 36) - Distance for full attenuation
			 * float thicknessFactor		(offset 37) - Constant material thickness for Beer's law
			 * float heightScale			(offset 38) - Parallax occlusion mapping depth
			 * float iridescenceFactor	  (offset 39) - Iridescence intensity (0.0-1.0)
			 * float iridescenceIOR		 (offset 40) - Thin film IOR (1.0-2.333)
			 * float iridescenceThicknessMin (offset 41) - Min thin film thickness (nm)
			 * float iridescenceThicknessMax (offset 42) - Max thin film thickness (nm)
			 * float dispersion			 (offset 43) - Chromatic dispersion (KHR_materials_dispersion)
			 * vec4 specularColorFactor	 (offset 44-47) - KHR_materials_specular color (tints dielectric F0)
			 * float emissiveStrength	   (offset 48) - KHR_materials_emissive_strength HDR multiplier
			 * float clearCoatNormalScale   (offset 49) - Clear coat normal map scale
			 * float opacity				 (offset 50) - Global/texture opacity amount (1.0 = opaque)
			 * float alphaThreshold		   (offset 51) - Alpha-test cutoff (cutout mode, glTF alphaCutoff)
			 * float reflectionAmount		 (offset 52) - Artistic reflection mix (texture/probe modes; 1.0 = BRDF-controlled)
			 * float refractionAmount		 (offset 53) - Artistic refraction mix (texture mode; 1.0 = Fresnel-controlled)
			 * float fogResponse			 (offset 54) - Atmospheric fog response (1 = full, 0 = immune)
			 * float dofMask				(offset 55) - Depth-of-field response (1 = full, 0 = stays crisp)
			 * vec4 albedoUVWTransform	  (offset 56-59) - UV transform (scale.xy, offset.zw), KHR_texture_transform
			 * vec4 roughnessUVWTransform   (offset 60-63) - UV transform (scale.xy, offset.zw)
			 * vec4 metalnessUVWTransform   (offset 64-67) - UV transform (scale.xy, offset.zw)
			 * vec4 normalUVWTransform	  (offset 68-71) - UV transform (scale.xy, offset.zw)
			 * vec4 aoUVWTransform		  (offset 72-75) - UV transform (scale.xy, offset.zw)
			 * vec4 emissiveUVWTransform	(offset 76-79) - UV transform (scale.xy, offset.zw)
			 * vec4 uvwRotation[4]		  (offset 72-87) - UV rotation table (cos, sin, 0, 0)
			 * vec4 uvwIndex[7]			 (offset 88-115) - Per-ComponentType index into the two tables
			 * vec4 parallaxParameters	  (offset 116-119) - POM (max layers, fade start, fade end, unused)
			 * vec4 parallaxHandover		(offset 120-123) - geometry-to-parallax handover (start, end) of a mesh-shading surface
			 * vec4 imposterBounds		  (offset 124-127) - octahedral imposter: bounding sphere (centre.xyz, radius), object space
			 * vec4 imposterGrid			(offset 128-131) - octahedral imposter: (views per side, 1 / views per side, relief at the bake's near plane, at its far plane)
			 * vec4 shoreFoamColor		  (offset 132-135) - shore foam (colour.rgb linear, coverage)
			 * vec4 shoreFoamParameters	 (offset 136-139) - shore foam (band width m, pattern cells per metre, roughness, unused)
			 * vec4 lightFaceParameters	 (offset 140-143) - light face (1 = the visible face of light sources, unused ×3)
			 * vec4 aoResponseParameters	(offset 144-147) - post-process AO response (1 = full, 0 = immune; unused ×3)
			 */
			static constexpr auto AlbedoColorOffset{0UL};
			static constexpr auto RoughnessOffset{4UL};
			static constexpr auto MetalnessOffset{5UL};
			static constexpr auto NormalScaleOffset{6UL};
			static constexpr auto SpecularFactorOffset{7UL};
			static constexpr auto IOROffset{8UL};
			static constexpr auto IBLIntensityOffset{9UL};
			static constexpr auto AutoIlluminationAmountOffset{10UL};
			static constexpr auto AOIntensityOffset{11UL};
			static constexpr auto AutoIlluminationColorOffset{12UL};
			static constexpr auto ClearCoatFactorOffset{16UL};
			static constexpr auto ClearCoatRoughnessOffset{17UL};
			static constexpr auto SubsurfaceIntensityOffset{18UL};
			static constexpr auto SubsurfaceRadiusOffset{19UL};
			static constexpr auto SubsurfaceColorOffset{20UL};
			static constexpr auto SheenColorOffset{24UL};
			static constexpr auto SheenRoughnessOffset{28UL};
			static constexpr auto AnisotropyOffset{29UL};
			static constexpr auto AnisotropyRotationOffset{30UL};
			static constexpr auto TransmissionFactorOffset{31UL};
			static constexpr auto AttenuationColorOffset{32UL};
			static constexpr auto AttenuationDistanceOffset{36UL};
			static constexpr auto ThicknessFactorOffset{37UL};
			static constexpr auto HeightScaleOffset{38UL};
			static constexpr auto IridescenceFactorOffset{39UL};
			static constexpr auto IridescenceIOROffset{40UL};
			static constexpr auto IridescenceThicknessMinOffset{41UL};
			static constexpr auto IridescenceThicknessMaxOffset{42UL};
			static constexpr auto DispersionOffset{43UL};
			static constexpr auto SpecularColorOffset{44UL};
			static constexpr auto EmissiveStrengthOffset{48UL};
			static constexpr auto ClearCoatNormalScaleOffset{49UL};
			static constexpr auto OpacityOffset{50UL};
			static constexpr auto AlphaThresholdOffset{51UL};
			static constexpr auto ReflectionAmountOffset{52UL};
			static constexpr auto RefractionAmountOffset{53UL};
			static constexpr auto FogResponseOffset{54UL};
			static constexpr auto DoFMaskOffset{55UL};
			/* Per-component UV transforms (KHR_texture_transform): vec4 = (scale.xy, offset.zw).
			 * Neutral (1,1,0,0) — applied UNCONDITIONALLY at the sampling sites, so the neutral
			 * value MUST be the identity (same precedent as DefaultAlbedoColor/DefaultTextureFactor). */
			/** @brief Entries in the indexed UV transform table. Slot 0 is ALWAYS the identity,
			 * leaving three for the distinct transforms a material declares — which covers every
			 * asset measured (1347 materials, maximum three distinct). Beyond that the surplus
			 * components fall back to the identity and the material says so once. */
			static constexpr auto UVWTransformSlots{4UL};
			/** @brief vec4 count of the per-ComponentType index table (4 indices per vec4). */
			static constexpr auto UVWIndexVectors{7UL};
			static constexpr auto UVWTransformTableOffset{56UL};
			static constexpr auto UVWRotationTableOffset{72UL};
			static constexpr auto UVWIndexTableOffset{88UL};
			/** @brief The bit of a UVW table entry that selects the secondary texture coordinates (bits 0-2: the transform slot). */
			static constexpr auto SecondaryTextureCoordinatesBit{8.0F};
			static_assert(UVWTransformSlots <= 8UL, "the UVW table entry packs the transform slot in bits 0-2, the texture coordinate set in bit 3");
			/** @brief POM parameters vec4: (max layer count, fade start, fade end, unused). */
			static constexpr auto ParallaxParametersOffset{116UL};
			/** @brief POM handover vec4 on a mesh-shading surface: (geometry-to-parallax start, end, unused, unused). */
			static constexpr auto ParallaxHandoverOffset{120UL};
			/** @brief Octahedral imposter vec4: the object's bounding sphere (centre.xyz, radius), object space. */
			static constexpr auto ImposterBoundsOffset{124UL};
			/** @brief Octahedral imposter vec4: (views per side, 1 / views per side, relief at the bake's near plane, at its far plane). */
			static constexpr auto ImposterGridOffset{128UL};
			/** @brief Shore foam vec4: (colour.rgb linear, coverage 0-1). */
			static constexpr auto ShoreFoamColorOffset{132UL};
			/** @brief Shore foam vec4: (band width in metres of water, pattern cells per metre, foam roughness, unused). */
			static constexpr auto ShoreFoamParametersOffset{136UL};
			/** @brief Light-face vec4: (1 = the visible face of light sources, 0 = a free emitter; unused, unused, unused). */
			static constexpr auto LightFaceParametersOffset{140UL};
			/** @brief AO-response vec4: (post-process ambient occlusion response 0-1, unused, unused, unused). */
			static constexpr auto AOResponseParametersOffset{144UL};
			/** @brief Volume-reflectance vec4: (the diffuse reflectance of the volume behind the surface, per channel; unused). */
			static constexpr auto VolumeReflectanceOffset{148UL};
			/** @brief Float count of the material UBO. */
			static constexpr auto MaterialPropertiesSize{152UL};

			/* Default values. */
			/* White, NOT grey: the albedo colour is also the TINT factor multiplying the albedo
			 * texture in the generated shader, so its neutral value has to be the multiplicative
			 * identity. A grey default would darken every textured material by half. */
			static constexpr auto DefaultAlbedoColor{Base::PixelFactory::White};
			static constexpr auto DefaultRoughness{0.5F};
			static constexpr auto DefaultMetalness{0.0F};
			/* 1.0, NOT DefaultRoughness/DefaultMetalness: when a texture drives the component,
			 * the scalar becomes the FACTOR multiplying the sampled texel (glTF contract:
			 * 'roughnessFactor * texel.g', 'metallicFactor * texel.b'), so its neutral value
			 * has to be the multiplicative identity — same precedent as DefaultAlbedoColor. */
			static constexpr auto DefaultTextureFactor{1.0F};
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
			static constexpr auto DefaultAnisotropyRotation{0.0F}; /* No rotation (tangent direction). */
			static constexpr auto DefaultTransmissionFactor{0.0F}; /* No transmission by default (opaque). */
			static constexpr Base::PixelFactory::Color< float > DefaultAttenuationColor{1.0F, 1.0F, 1.0F, 1.0F}; /* White = no absorption. */
			static constexpr auto DefaultAttenuationDistance{1.0F}; /* 1 meter for full attenuation. */
			static constexpr auto DefaultThicknessFactor{1.0F}; /* Default material thickness. */
			static constexpr auto DefaultHeightScale{0.02F}; /* Parallax occlusion mapping depth, in UV units. */
			static constexpr auto ParallaxRefinementSteps{5}; /* Bisection steps after the layer march: the crossing to 1/32 of a layer. */
			static constexpr auto DefaultParallaxFadeStart{8.0F}; /* Metres: full parallax closer than this. */
			static constexpr auto DefaultParallaxFadeEnd{18.0F}; /* Metres: no parallax (and no ray march) beyond this. */
			static constexpr auto DefaultIridescenceFactor{0.0F}; /* No iridescence by default. */
			static constexpr auto DefaultIridescenceIOR{1.3F}; /* Thin film IOR (soap bubble ~1.3). */
			static constexpr auto DefaultIridescenceThicknessMin{100.0F}; /* Min thin film thickness in nm. */
			static constexpr auto DefaultIridescenceThicknessMax{400.0F}; /* Max thin film thickness in nm. */
			static constexpr auto DefaultDispersion{0.0F}; /* No chromatic dispersion (0.0 = off). */
			static constexpr Base::PixelFactory::Color< float > DefaultSpecularColor{1.0F, 1.0F, 1.0F, 1.0F}; /* White = no tint (pass-through). */
			static constexpr auto DefaultEmissiveStrength{1.0F}; /* KHR_materials_emissive_strength: HDR multiplier (1.0 = pass-through). */
			static constexpr auto DefaultClearCoatNormalScale{1.0F}; /* Clear coat normal map scale (1.0 = full effect). */
			static constexpr auto DefaultOpacity{1.0F}; /* Fully opaque; also the multiplicative identity when a texture drives the component. */
			static constexpr auto DefaultAlphaThreshold{0.5F}; /* glTF alphaCutoff default (cutout mode). */
			static constexpr auto DefaultReflectionAmount{1.0F}; /* Neutral: the BRDF controls the mix (artistic override, D2). */
			static constexpr auto DefaultRefractionAmount{1.0F}; /* Neutral: Fresnel controls the mix (artistic override, D2). */
			static constexpr auto DefaultFogResponse{1.0F}; /* Fully affected by the atmospheric fog. */
			static constexpr auto DefaultAOResponse{1.0F}; /* Fully affected by the post-process ambient occlusion. */
			static constexpr auto DefaultDoFMask{1.0F}; /* Fully affected by the depth of field. */

			/**
			 * @brief One combined image sampler of the material's descriptor set: the component that leads it, and
			 * whether a component read through it is sampled by the mesh stage too (the height map).
			 */
			struct TextureBinding
			{
				const Component::Texture * leader{nullptr};
				bool readByMeshStage{false};
			};

			/** @brief At most one texture binding per component type (m_components holds one component per type). */
			static constexpr size_t MaxTextureBindings{static_cast< size_t >(ComponentType::SheenRoughness) + 1};

			Physics::PhysicalMaterial m_physicalMaterial;
			/* NOTE: A std::map, walked in ComponentType order on every OS (owner decision 2026-12-20). An unordered_map's walk
			 * followed std::hash< ComponentType >: the identity in libstdc++ and libc++, FNV-1a over the bytes in MSVC's
			 * STL. It decided which map kept its UVW transform past UVWTransformSlots, which animated map frameCount()
			 * answered, and the order of the generated GLSL declarations (item results-that-depend-on-a-tie-order). */
			std::map< ComponentType, std::unique_ptr< Component::Interface > > m_components;
			/** @brief The components declared by their source, in the JSON definition format, until the load finishes (L5). */
			Json::Value m_declaredSources{Json::objectValue};
			Base::StaticVector< TextureBinding, MaxTextureBindings > m_textureBindings;
			BlendingMode m_blendingMode{BlendingMode::None};
			/**
			 * @brief Returns the neutral material properties.
			 * @note ⚠️ ONE definition, deliberately. The member initialiser and destroy() each
			 * carried their own copy of this list and they had DRIFTED: destroy()'s stopped after
			 * ClearCoatNormalScale, so assigning it zero-filled the remaining 28 floats — opacity 0,
			 * reflection amount 0, and every UV transform at scale 0, which collapses each texture
			 * lookup onto a single texel. A duplicated initialiser list for a fixed-offset UBO is a
			 * defect waiting on the next field; never reintroduce the second copy.
			 * @return const std::array< float, MaterialPropertiesSize > &
			 */
			[[nodiscard]]
			static const std::array< float, MaterialPropertiesSize > & neutralMaterialProperties () noexcept;

			/**
			 * @brief Returns one material property, read under the properties lock.
			 * @param offset The property's offset in the uniform block, below MaterialPropertiesSize.
			 * @return float
			 */
			[[nodiscard]]
			float property (size_t offset) const noexcept EMEN_EXCLUDES(m_propertiesAccess);

			/**
			 * @brief Returns one material property by reference, the properties lock held.
			 * @pre @p offset is below MaterialPropertiesSize (asserted in Debug: an internal offset, never data).
			 * @param offset The property's offset in the uniform block.
			 * @return float &
			 */
			[[nodiscard]]
			float &
			propertyAt (size_t offset) noexcept EMEN_REQUIRES(m_propertiesAccess)
			{
				assert(offset < MaterialPropertiesSize);

				return *std::next(m_materialProperties.begin(), static_cast< std::ptrdiff_t >(offset));
			}

			/**
			 * @brief Returns one material property, the properties lock held.
			 * @pre @p offset is below MaterialPropertiesSize (asserted in Debug: an internal offset, never data).
			 * @param offset The property's offset in the uniform block.
			 * @return float
			 */
			[[nodiscard]]
			float
			propertyAt (size_t offset) const noexcept EMEN_REQUIRES(m_propertiesAccess)
			{
				assert(offset < MaterialPropertiesSize);

				return *std::next(m_materialProperties.cbegin(), static_cast< std::ptrdiff_t >(offset));
			}

			/**
			 * @brief Writes one material property under the properties lock, WITHOUT registering an upload (the setters
			 * that run before the creation, which writes every region).
			 * @param offset The property's offset in the uniform block, below MaterialPropertiesSize.
			 * @param value The value.
			 */
			void setProperty (size_t offset, float value) noexcept EMEN_EXCLUDES(m_propertiesAccess);

			/**
			 * @brief Returns a consistent copy of every material property, read under the properties lock.
			 * @return std::array< float, MaterialPropertiesSize >
			 */
			[[nodiscard]]
			std::array< float, MaterialPropertiesSize > propertiesSnapshot () const noexcept EMEN_EXCLUDES(m_propertiesAccess);

			/* NOTE: Guards the material properties (the uniform block's copy): written by the setters (logic, console,
			 * loading threads), read by the flush and the ray-tracing export (render thread) and by the shader generation
			 * (loading threads). */
			mutable Base::Mutex m_propertiesAccess;
			std::array< float, MaterialPropertiesSize > m_materialProperties EMEN_GUARDED_BY(m_propertiesAccess){neutralMaterialProperties()};
			std::shared_ptr< Vulkan::DescriptorSetLayout > m_descriptorSetLayout;
			/* One per frame in flight, each on its own region of the block (Interface::updateVideoMemory()). */
			Base::StaticVector< std::unique_ptr< Vulkan::DescriptorSet >, MaxFramesInFlight > m_descriptorSets;
			std::shared_ptr< SharedUniformBuffer > m_sharedUniformBuffer;
			/* The seat in m_sharedUniformBuffer (Ave Robustus II P4): its end frees it. Declared after the buffer. */
			Base::ScopedRegistration m_sharedUBOSeat;
			/** @brief The atlas of an imposter material (setImposterAtlas()), held so its textures outlive the material. */
			std::shared_ptr< ImposterAtlas > m_imposterAtlas;
			Renderer * m_renderer{nullptr}; ///< Set by create(): the flusher of dynamic properties (owned by the engine, outlives every material).
			DirtyFrameRegions m_dirtyRegions; ///< The regions still holding an older copy of the properties, and the flush registration.
			uint32_t m_sharedUBOIndex{0};
			bool m_invertRoughness{false};
			bool m_isUsingEnvironmentCubemap{false};
			/** @brief Explicitly authored cubemap reflection (texture mode): never replaced by SSR/RTR. */
			bool m_reflectionIsArtistic{false};
			/** @brief Reflection source is a render target (probe/mirror): absolute luminance, no environment luminance scale. */
			bool m_reflectionSourceIsAbsolute{false};
			/** @brief The pre-exposure the render-target reflection source stores its luminance with (renderTargetScale()). */
			float m_reflectionSourceScale{1.0F};
			/** @brief Refraction source is a render target: absolute luminance, no environment luminance scale. */
			bool m_refractionSourceIsAbsolute{false};
			/** @brief The pre-exposure the render-target refraction source stores its luminance with. */
			float m_refractionSourceScale{1.0F};
			/** @brief The deferred-lighting structure the last generated program was compiled with (deferredLightingStructure()). */
			mutable std::atomic< bool > m_deferredLightingCompiled{false};
			/** @brief The water behind the surface (setWaterVolume()); disabled when the material declares none. */
			Scenes::WaterMedium m_waterVolume;
			bool m_isUsingEnvironmentCubemapForRefraction{false};
			bool m_isUsingEnvironmentCubemapForTransmission{false};
			bool m_isUsingGrabPassForTransmission{false};
			bool m_isUsingDepthBasedOpacity{false};
			bool m_useParallaxOcclusionMapping{false};
			/** @brief Raised by setParallaxIterations(): the material chose its layer count, the setting must not override it at creation. */
			bool m_parallaxIterationsSet{false};
			mutable bool m_pomGenerationActive{false};
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using StandardMaterials = Container< Graphics::Material::StandardResource >;
}
