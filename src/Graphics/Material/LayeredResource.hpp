/*
 * src/Graphics/Material/LayeredResource.hpp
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
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stop_token>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"
#include "volk.h"

/* Local inclusions for inheritances. */
#include "AbstractSurface.hpp"

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/Types.hpp"
#include "Resources/ResourceTrait.hpp"
#include "Resources/Types.hpp"
#include "StaticVector.hpp"
#include "SurfaceProgram.hpp"
#include "ThreadSafety.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics
	{
		class ImageResource;
		class Renderer;

		namespace Material
		{
			class SurfaceDefinition;
		}

		namespace TextureResource
		{
			class Texture2DArray;
		}
	}

	namespace Resources
	{
		template< typename resource_t >
		class Container;
	}
}

namespace EmEn::Graphics::Material
{
	/**
	 * @brief A lit material made of an ordered stack of layers, each one a standard material of the store, and of a
	 * rule per layer which says where it covers what lies under it.
	 *
	 * A JSON file of the `Materials` data store, known by its "Layers" key:
	 *
	 * @code{.json}
	 * {
	 *   "SliceSize": 1024,
	 *   "Variation": { "Amplitude": 0.12, "Scale": 180, "Octaves": 3, "Seed": 3 },
	 *   "Layers": [
	 *     { "Material": "Grounds/Sand002", "Repeat": 4.0, "FarRepeat": 0.5 },
	 *     { "Material": "Grounds/Grass001", "Repeat": 6.0, "Rule": [
	 *       { "Type": "Slope", "Min": 0, "Max": 28, "FeatherMin": 0, "FeatherMax": 8 },
	 *       { "Type": "Altitude", "Min": 3, "Max": 900, "FeatherMin": 2, "FeatherMax": 150,
	 *         "Noise": { "Amplitude": 25, "Scale": 60 } },
	 *       { "Type": "Noise", "Scale": 40, "Seed": 7, "Min": 0.4, "Max": 1, "FeatherMin": 0.15 } ] }
	 *   ]
	 * }
	 * @endcode
	 *
	 * @note Layer 0 is the ground: it has no rule. Each following layer covers what is under it where EVERY term of
	 * its rule holds (the terms are multiplied), the border moved by the heights of the two (the higher one wins).
	 * @note A noise is a field of values from 0 to 1 read at the world position (X and Z, in metres): its "Scale" is
	 * the size of its largest features, "Octaves" (1 to 4, 3 by default) how many finer ones are added, "Seed" (0 to
	 * 65535) which field it is. A "Slope" or "Altitude" term with a "Noise" reads its measure moved by up to
	 * "Amplitude" (degrees, metres) either way: its border leaves the level line. A term of "Type": "Noise" is a band
	 * over the field itself: patches. "Variation" lightens and darkens the colour of the whole stack by up to its
	 * "Amplitude". Two noises of the same three numbers are one field, computed once; a material holds 8 at most.
	 * @note "FarRepeat" gives a layer a second, larger scale: where one of its tiles is narrower than "FarTileSize" of
	 * the height of the view (0.08 by default), the larger one is drawn instead, the two mixed up to twice that size.
	 * Measured in the picture, so the size of the view and the zoom count.
	 * @note Owner decisions of 2026-12-29 for both. Unreal Engine 5: the distance blend and the macro variation of a
	 * Landscape material, both wired by hand, the first on the distance to the camera.
	 * @note Every layer is brought to the same form, whatever its material declares: three 2D array textures of one
	 * size ("SliceSize": 512, 1024 or 2048), one slice per layer — the albedo (sRGB), the normal, and a data slice
	 * (occlusion R, roughness G, metalness B, height A). A component the material gives as a value, or does not give,
	 * fills its channel with that value or the neutral one. The fragment program therefore reads three samplers
	 * whatever the count of layers, and its text is generated per material (the count of layers and the terms of each
	 * rule), the numbers staying in the uniform block.
	 * @note Owner decisions of 2026-12-28 and 2026-12-29 (docs/subsystems/graphics, the layered material). Unreal
	 * Engine 5: a Landscape material of layer blends, or Material Layers; Unity HDRP: LayeredLit (4 layers), a terrain
	 * layer stack. Up to 16 layers here.
	 * @note Thread: loaded and created on a resource pool thread; its values are read under the level's lock.
	 * @extends EmEn::Graphics::Material::AbstractSurface The material of a surface.
	 */
	class EMEN_LEAN_API LayeredResource final : public AbstractSurface
	{
		friend class Resources::Container< LayeredResource >;

		using ResourceTrait::load;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"MaterialLayeredResource"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::Few};

			/* JSON keys. */
			static constexpr auto JKLayers{"Layers"};
			static constexpr auto JKSliceSize{"SliceSize"};
			static constexpr auto JKBlendDepth{"BlendDepth"};
			static constexpr auto JKMaterial{"Material"};
			static constexpr auto JKRepeat{"Repeat"};
			static constexpr auto JKRule{"Rule"};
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
			static constexpr auto JKVariation{"Variation"};
			static constexpr auto JKFarRepeat{"FarRepeat"};
			static constexpr auto JKFarTileSize{"FarTileSize"};

			/** @brief The most layers one material can stack (owner, 2026-12-27). */
			static constexpr size_t MaxLayers{16};

			/** @brief The most terms the rule of one layer can hold. */
			static constexpr size_t MaxTerms{8};

			/** @brief The most different noises one material can hold: each one is computed for every pixel. */
			static constexpr size_t MaxFields{8};

			/** @brief The most octaves of a noise, and the count when the file does not give "Octaves". */
			static constexpr uint32_t MaxOctaves{4};
			static constexpr uint8_t DefaultOctaves{3};

			/** @brief The share of the view's height under which a tile gives way to its far scale, without "FarTileSize". */
			static constexpr float DefaultFarTileSize{0.08F};

			/** @brief The field index of a term which reads no noise. */
			static constexpr uint8_t NoField{255};

			/** @brief The side of a slice when the file does not give "SliceSize" (owner, 2026-12-28). */
			static constexpr uint32_t DefaultSliceSize{1024};

			/** @brief The share of the height range over which two layers mix when the file does not give "BlendDepth". */
			static constexpr float DefaultBlendDepth{0.2F};

			/** @brief What a term of a rule measures. */
			enum class TermType : uint8_t
			{
				/** @brief The angle between the normal of the geometry and the vertical, in degrees: 0 on flat ground. */
				Slope,
				/** @brief The world height (+Y), in metres. */
				Altitude,
				/** @brief A noise of the material, from 0 to 1. */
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

			/**
			 * @brief Constructs a layered material.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource.
			 * @param resourceFlags The resource flag bits. Default none. (Unused yet)
			 */
			LayeredResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags = 0) noexcept;

			/** @brief Deleted copy and move. */
			LayeredResource (const LayeredResource & copy) noexcept = delete;
			LayeredResource (LayeredResource && copy) noexcept = delete;
			LayeredResource & operator= (const LayeredResource & copy) noexcept = delete;
			LayeredResource & operator= (LayeredResource && copy) noexcept = delete;

			/** @brief Destructs the layered material: the descriptor sets first, then the textures they point to. */
			~LayeredResource () override;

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

			/**
			 * @copydoc EmEn::Resources::ResourceTrait::load()
			 * @note The neutral material has no file: one grey layer, 4 texels a side.
			 */
			bool load () noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const Json::Value &) */
			bool load (const Json::Value & data) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::memoryOccupied() const noexcept */
			[[nodiscard]]
			size_t memoryOccupied () const noexcept override;

			/** @brief Returns the count of layers. */
			[[nodiscard]]
			size_t
			layerCount () const noexcept
			{
				return m_layers.size();
			}

			/** @brief Returns the side of a slice, in texels. */
			[[nodiscard]]
			uint32_t
			sliceSize () const noexcept
			{
				return m_sliceSize;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::isComplex() */
			[[nodiscard]]
			bool
			isComplex () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::useEnvironmentCubemap() */
			[[nodiscard]]
			bool
			useEnvironmentCubemap () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::samplesTexture() */
			[[nodiscard]]
			bool samplesTexture (const Vulkan::TextureInterface * texture) const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::codegenIdentity()
			 * @note The hash of the generated text: the layout only tells the size of the block.
			 */
			[[nodiscard]]
			size_t
			codegenIdentity () const noexcept override
			{
				return m_codegenIdentity;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::setupLightGenerator() */
			[[nodiscard]]
			bool setupLightGenerator (Saphir::LightGenerator & lightGenerator) const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::deferredLightingEligible()
			 * @note Always: opaque, no lobe the deferred resolve does not model.
			 */
			[[nodiscard]]
			bool
			deferredLightingEligible () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::deferredDirectionalLightingEligible() */
			[[nodiscard]]
			bool
			deferredDirectionalLightingEligible () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::generateVertexShaderCode() */
			[[nodiscard]]
			bool generateVertexShaderCode (Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & vertexShader) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::generateFragmentShaderCode() */
			[[nodiscard]]
			bool generateFragmentShaderCode (Saphir::Generator::Abstract & generator, Saphir::LightGenerator & lightGenerator, Saphir::FragmentShader & fragmentShader) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::frameCount() */
			[[nodiscard]]
			uint32_t
			frameCount () const noexcept override
			{
				return 1;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::duration() */
			[[nodiscard]]
			uint32_t
			duration () const noexcept override
			{
				return 0;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::frameIndexAt() */
			[[nodiscard]]
			uint32_t
			frameIndexAt (uint32_t /*sceneTime*/) const noexcept override
			{
				return 0;
			}

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::enableBlending()
			 * @note Refused with a warning: a layered material is opaque.
			 */
			void enableBlending (BlendingMode mode) noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::fragmentColor() */
			[[nodiscard]]
			std::string fragmentColor () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::getUniformBlock() */
			[[nodiscard]]
			Saphir::Declaration::UniformBlock getUniformBlock (uint32_t set, uint32_t binding) const noexcept override;

		private:

			/** @brief The three array textures. */
			enum class ArrayUsage : uint8_t
			{
				Albedo,
				Normal,
				Data
			};

			/** @brief The bindings of the three array textures in the material's set (the block is at BlockBinding). */
			static constexpr uint32_t AlbedoBinding{1};
			static constexpr uint32_t NormalBinding{2};
			static constexpr uint32_t DataBinding{3};

			/* Defined with the implementation: the slices of the three arrays while they are composed, and what the
			 * reading of one layer's material carries from one component to the next. */
			struct SliceSet;
			struct Intake;

			/** @brief What fills one channel of a data slice: a channel of an image, or a constant. */
			struct ChannelSource final
			{
				std::shared_ptr< ImageResource > image;
				float factor{1.0F};
				Base::PixelFactory::Channel channel{Base::PixelFactory::Channel::Red};
				uint8_t constant{255};
				bool inverted{false};
			};

			/** @brief One layer, as the file and its material give it. */
			struct Layer final
			{
				std::string materialName;
				std::shared_ptr< ImageResource > albedo;
				std::shared_ptr< ImageResource > normal;
				ChannelSource occlusion;
				ChannelSource roughness;
				ChannelSource metalness;
				ChannelSource height;
				Base::Math::Vector< 2, float > scale{1.0F, 1.0F};
				float normalScale{1.0F};
				/* The far scale over the near one; 0 for a layer of one scale. */
				float farRatio{0.0F};
				uint8_t albedoRed{255};
				uint8_t albedoGreen{255};
				uint8_t albedoBlue{255};
				Base::StaticVector< Term, MaxTerms > rule;
			};

			/**
			 * @brief Reads the definition: the size of a slice, the blend depth, the layers.
			 * @param data The JSON object of the material.
			 * @return bool False, traced, when the definition is refused.
			 */
			[[nodiscard]]
			bool parse (const Json::Value & data) noexcept;

			/**
			 * @brief Reads one layer: its material, its repeat and its rule.
			 * @param index The rank of the layer, 0 being the ground.
			 * @param node The JSON object of the layer.
			 * @return bool False, traced, when the layer is refused.
			 */
			[[nodiscard]]
			bool parseLayer (size_t index, const Json::Value & node) noexcept;

			/**
			 * @brief Reads the rule of a layer.
			 * @param index The rank of the layer.
			 * @param node The JSON array of the terms.
			 * @param layer The layer which receives them.
			 * @return bool False, traced, when a term is refused.
			 */
			[[nodiscard]]
			bool parseRule (size_t index, const Json::Value & node, Layer & layer) noexcept;

			/**
			 * @brief Reads one term of a rule.
			 * @param node The JSON value of the term.
			 * @param term The term which receives it.
			 * @return const char * nullptr, or why the term is refused.
			 */
			[[nodiscard]]
			const char * readTerm (const Json::Value & node, Term & term) noexcept;

			/**
			 * @brief Reads the three numbers of a noise and finds its field, added when the material has not got it.
			 * @param node The JSON value which holds "Scale", "Octaves" and "Seed".
			 * @param index Where the index of the field goes.
			 * @return const char * nullptr, or why the noise is refused.
			 */
			[[nodiscard]]
			const char * readField (const Json::Value & node, uint8_t & index) noexcept;

			/**
			 * @brief Reads what the file says of the whole stack beside its layers: the far tile size, the variation.
			 * @param data The JSON object of the material.
			 * @return const char * nullptr, or why the definition is refused.
			 */
			[[nodiscard]]
			const char * readStackOptions (const Json::Value & data) noexcept;

			/**
			 * @brief Takes from the definition of a standard material what a layer reads, and asks for its images.
			 * @param index The rank of the layer.
			 * @param definition The definition of the layer's material.
			 * @param layer The layer which receives it.
			 * @return bool False, traced, when an image is unknown or cannot be a dependency.
			 */
			[[nodiscard]]
			bool takeDefinition (size_t index, const SurfaceDefinition & definition, Layer & layer) noexcept;

			/**
			 * @brief Asks for an image of the store and makes it a dependency of the material.
			 * @param index The rank of the layer, for the traces.
			 * @param imageName The name of the image.
			 * @return std::shared_ptr< ImageResource > nullptr, traced, when it is unknown or refused.
			 */
			[[nodiscard]]
			std::shared_ptr< ImageResource > requestImage (size_t index, const std::string & imageName) noexcept;

			/**
			 * @brief Writes the values of the block and the text of surface() from the layers. Sets the flags of the
			 * vertex needs and the identity of the program.
			 */
			void finalize () noexcept;

			/**
			 * @brief Composes the three slices of one layer from the images of its material.
			 * @param index The rank of the layer, for the traces.
			 * @param layer The layer.
			 * @param slices The slices of the three arrays: the layer's are added at their end.
			 * @return bool False, traced, when a slice cannot be allocated or an image cannot be read.
			 */
			[[nodiscard]]
			bool composeLayer (size_t index, const Layer & layer, SliceSet & slices) const noexcept;

			/**
			 * @brief Makes one of the three array textures from its slices and creates it on the device.
			 * @param renderer A reference to the renderer.
			 * @param stopToken The stop request of the creation.
			 * @param usage Which array.
			 * @param slices The slices of the three arrays: the ones of this array are moved out.
			 * @return std::shared_ptr< TextureResource::Texture2DArray > nullptr, traced, on a failure.
			 */
			[[nodiscard]]
			std::shared_ptr< TextureResource::Texture2DArray > createArray (Renderer & renderer, const std::stop_token & stopToken, ArrayUsage usage, SliceSet & slices) noexcept;

			/**
			 * @brief Returns the GLSL of the block, of the three samplers and of surface().
			 * @param materialSet The index of the material's descriptor set in the program.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string declarationsGLSL (uint32_t materialSet) const noexcept;

			/** @brief Returns what the shared functions of a surface function need to know of this material. */
			[[nodiscard]]
			SurfaceProgram::Description
			surfaceDescription () const noexcept
			{
				return {
					.classId = ClassId,
					.kind = "layered material",
					.name = this->name(),
					.requirements = m_requirements,
					.blended = false,
					.drawnAsError = false
				};
			}

			/**
			 * @copydoc EmEn::Graphics::Material::Abstract::prepareCreation()
			 * @note Composes the slices of every layer, makes the three array textures and creates them on the device.
			 */
			[[nodiscard]]
			bool prepareCreation (Renderer & renderer, const std::stop_token & stopToken) noexcept override;

			/** @copydoc EmEn::Graphics::Material::Abstract::getSharedUniformBufferIdentifier() */
			[[nodiscard]]
			std::string getSharedUniformBufferIdentifier () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Abstract::declareDescriptorSetLayout() */
			[[nodiscard]]
			bool declareDescriptorSetLayout (Vulkan::DescriptorSetLayout & layout, VkShaderStageFlags meshStages) const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Abstract::writeDescriptorSet()
			 * @note The three array textures, at AlbedoBinding, NormalBinding and DataBinding.
			 */
			[[nodiscard]]
			bool writeDescriptorSet (Vulkan::DescriptorSet & descriptorSet, uint32_t region) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Abstract::blockData() */
			[[nodiscard]]
			const void *
			blockData () const noexcept override EMEN_REQUIRES(propertiesAccess())
			{
				return m_values.data();
			}

			/** @brief What surface() reads of the geometry whatever the layers; a far scale adds the size of the view. */
			static constexpr uint16_t BaseRequirements{
				static_cast< uint16_t >(SurfaceProgram::Requirement::UV) |
				static_cast< uint16_t >(SurfaceProgram::Requirement::TangentSpace) |
				static_cast< uint16_t >(SurfaceProgram::Requirement::WorldPosition) |
				static_cast< uint16_t >(SurfaceProgram::Requirement::WorldNormal)
			};

			/* The layers; read by the creation, constant after the load. */
			std::vector< Layer > m_layers;
			/* The noises of the rules and of the variation, each one once; constant after the load. */
			Base::StaticVector< Field, MaxFields > m_fields;
			/* The block: 4 floats a word. Word 0 is (blend depth, count of layers, far tile size, twice it); one word
			 * per noise (1 / scale, octaves, seed, 0); one for the variation when there is one (amplitude, 0, 0, 0);
			 * then, per layer, one word (repeat X, repeat Y, normal scale, far ratio) followed, per term, by one word
			 * (min, max, feather min, feather max) and, for a term moved by a noise, one more (amplitude, 0, 0, 0). */
			std::vector< float > m_values EMEN_GUARDED_BY(propertiesAccess());
			/* The text of surface() and of its helpers: generated at the load, constant afterwards. */
			std::string m_surfaceGLSL;
			std::shared_ptr< TextureResource::Texture2DArray > m_albedoArray;
			std::shared_ptr< TextureResource::Texture2DArray > m_normalArray;
			std::shared_ptr< TextureResource::Texture2DArray > m_dataArray;
			size_t m_codegenIdentity{0};
			uint32_t m_wordCount{0};
			uint32_t m_sliceSize{DefaultSliceSize};
			float m_blendDepth{DefaultBlendDepth};
			float m_farTileSize{DefaultFarTileSize};
			float m_variationAmplitude{0.0F};
			uint16_t m_requirements{BaseRequirements};
			uint8_t m_variationField{NoField};
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using LayeredMaterials = Container< Graphics::Material::LayeredResource >;
}
