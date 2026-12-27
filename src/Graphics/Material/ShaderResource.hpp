/*
 * src/Graphics/Material/ShaderResource.hpp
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
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions for inheritances. */
#include "Interface.hpp"

/* Local inclusions for usages. */
#include "Constants.hpp"
#include "DirtyFrameRegions.hpp"
#include "Graphics/ShaderParameter.hpp"
#include "Graphics/Types.hpp"
#include "Hash/FNV1a.hpp"
#include "Mutex.hpp"
#include "Physics/PhysicalMaterial.hpp"
#include "Resources/ResourceTrait.hpp"
#include "Resources/Types.hpp"
#include "Saphir/ShaderSource.hpp"
#include "ScopedRegistration.hpp"
#include "StaticVector.hpp"
#include "ThreadSafety.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics
	{
		class Renderer;
		class SharedUniformBuffer;

		namespace Material
		{
			enum class RTTextureRole : uint8_t;
		}

		namespace TextureResource
		{
			class Abstract;
		}
	}

	namespace Resources
	{
		template< typename resource_t >
		class Container;
	}

	namespace Saphir
	{
		class FragmentShader;
		class ShaderSourceResource;

		namespace Generator
		{
			class Abstract;
		}
	}

	namespace Vulkan
	{
		class DescriptorSet;
		class DescriptorSetLayout;
	}
}

namespace EmEn::Graphics::Material
{
	/** @brief The GLSL files of a material written in a file (ShaderResource). */
	enum class ShaderFile : uint8_t
	{
		Surface, ///< "Source": surface(), compiled in the fragment stage.
		Displace ///< "Displace": displace(), compiled in the vertex stage.
	};

	/**
	 * @brief A lit material whose surface is computed by a `surface()` function written in a GLSL file.
	 *
	 * A JSON file of the `Materials` data store, beside the ones of StandardResource. The engine keeps the lighting, the
	 * shadows received, the reflections and the G-buffer: the file only says what the surface is.
	 *
	 * @code{.json}
	 * {
	 *   "Source": "Materials/WetRock", "Requires": ["UV", "TangentSpace"],
	 *   "Parameters": {
	 *     "Wetness": { "Type": "Float", "Value": 0.3, "Min": 0.0, "Max": 1.0 },
	 *     "Rock": { "Type": "Texture2D", "Value": "Grounds/Rock-albedo", "ColorSpace": "sRGB" },
	 *     "RockNormal": { "Type": "NormalMap", "Value": "Grounds/Rock-normal" }
	 *   }
	 * }
	 * { "Parent": "WetRock", "Parameters": { "Wetness": 0.9 } }
	 * @endcode
	 *
	 * @note Opaque, or a cutout: with the key "AlphaThreshold" (0 to 1), a pixel whose `opacity` is below it is not drawn, in
	 * the picture and in the shadow maps, which call the same surface(). The threshold is the parameter of that name, changed
	 * like the others. A cutout cannot require "ViewDirection": a shadow map has no camera.
	 * @note The vertices may move: the key "Displace" names a second GLSL file whose `displace()` runs in the vertex stage,
	 * after the skinning and the wind, in the picture, the shadow maps and the motion vectors; "MaxDisplacement" (mandatory
	 * then, above 0, in the units of the object) is how far it moves a vertex at most, and what the bounding volumes of a
	 * mesh grow by. The rays and the physics do not see it.
	 * @note The GLSL files can be edited while the material is drawn (ShaderReloader). A file that does not compile at
	 * the load gives a magenta material.
	 * @see docs/subsystems/graphics (materials written in a file)
	 * @extends EmEn::Graphics::Material::Interface The material contract.
	 */
	class EMEN_LEAN_API ShaderResource final : public Interface
	{
		friend class Resources::Container< ShaderResource >;
		friend class ShaderReloader;

		using ResourceTrait::load;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"MaterialShaderResource"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::Few};

			/* JSON keys. */
			static constexpr auto JKSource{"Source"};
			static constexpr auto JKParent{"Parent"};
			static constexpr auto JKRequires{"Requires"};
			static constexpr auto JKParameters{"Parameters"};
			static constexpr auto JKColorSpace{"ColorSpace"};
			static constexpr auto JKRayTracing{"RayTracing"};
			static constexpr auto JKParameter{"Parameter"};
			static constexpr auto JKFactor{"Factor"};
			static constexpr auto JKDisplace{"Displace"};
			static constexpr auto JKMaxDisplacement{"MaxDisplacement"};

			/** @brief The most textures one material can declare. */
			static constexpr size_t MaxTextures{12};

			/** @brief The most parents between a variant and the material that names a source. */
			static constexpr size_t MaxParents{8};

			/**
			 * @brief Constructs a shader material.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource.
			 * @param resourceFlags The resource flag bits. Default none. (Unused yet)
			 */
			ShaderResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags = 0) noexcept;

			/** @brief Deleted copy and move. */
			ShaderResource (const ShaderResource & copy) noexcept = delete;
			ShaderResource (ShaderResource && copy) noexcept = delete;
			ShaderResource & operator= (const ShaderResource & copy) noexcept = delete;
			ShaderResource & operator= (ShaderResource && copy) noexcept = delete;

			/** @brief Destructs the shader material. */
			~ShaderResource () override;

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
			 * @note The neutral material has no file: a grey surface, the defaults of `Surface`.
			 */
			bool load () noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const Json::Value &) */
			bool load (const Json::Value & data) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::memoryOccupied() const noexcept */
			[[nodiscard]]
			size_t memoryOccupied () const noexcept override;

			/**
			 * @brief Returns the parameters of the uniform block. The textures are not among them.
			 * @pre The resource is loaded: the list no longer changes.
			 * @return const std::vector< ShaderParameter > &
			 */
			[[nodiscard]]
			const std::vector< ShaderParameter > &
			parameters () const noexcept
			{
				return m_parameters.items();
			}

			/**
			 * @brief Changes a parameter, for everything drawn with this material. Never compiles a shader.
			 * @note Thread-safe. The value is brought within the limits of the parameter.
			 * @param name The name, as the JSON file writes it.
			 * @param value The value.
			 * @return bool False, with a warning, for an unknown name, another type, a value that is not finite, or while loading.
			 */
			bool setParameter (std::string_view name, ShaderValue value) noexcept;

			/**
			 * @brief Returns the value of a parameter.
			 * @note Thread-safe.
			 * @param name The name.
			 * @return std::optional< ShaderValue > Nothing for an unknown name, or while the material is loading.
			 */
			[[nodiscard]]
			std::optional< ShaderValue > parameter (std::string_view name) const noexcept;

			/**
			 * @brief Returns whether the material is drawn in magenta: no version of its file compiled yet.
			 * @note Render thread.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDrawnAsError () const noexcept
			{
				return m_isSurfaceRefused || m_isDisplaceRefused;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::updateVideoMemory() */
			bool updateVideoMemory (uint32_t frameIndex) noexcept override;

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

			/** @copydoc EmEn::Graphics::Material::Interface::codegenIdentity() */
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
			 * @note Unless it blends: no lobe the deferred resolve does not model, and that resolve lights opaque pixels.
			 */
			[[nodiscard]]
			bool
			deferredLightingEligible () const noexcept override
			{
				return !this->isFlagEnabled(BlendingEnabled);
			}

			/** @copydoc EmEn::Graphics::Material::Interface::deferredDirectionalLightingEligible() */
			[[nodiscard]]
			bool
			deferredDirectionalLightingEligible () const noexcept override
			{
				return this->deferredLightingEligible();
			}

			/** @copydoc EmEn::Graphics::Material::Interface::generateVertexShaderCode() */
			[[nodiscard]]
			bool generateVertexShaderCode (Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & vertexShader) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::generateFragmentShaderCode() */
			[[nodiscard]]
			bool generateFragmentShaderCode (Saphir::Generator::Abstract & generator, Saphir::LightGenerator & lightGenerator, Saphir::FragmentShader & fragmentShader) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::requiresAlphaTestedShadows() */
			[[nodiscard]]
			bool
			requiresAlphaTestedShadows () const noexcept override
			{
				/* NOTE: A blended surface casts the shadow of a cutout at 0.5, or none (castsNoShadow()): both discard. */
				return this->isFlagEnabled(AlphaTestEnabled) || this->isFlagEnabled(BlendingEnabled);
			}

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::maxVertexDisplacement()
			 * @note The "MaxDisplacement" of the file, which a "Displace" file makes mandatory.
			 */
			[[nodiscard]]
			float
			maxVertexDisplacement () const noexcept override
			{
				return m_maxDisplacement;
			}

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::generateVertexDisplacementCode()
			 * @note The stage calls the displace() of the "Displace" file, with the time of surface() and the one of the
			 * previous frame when the material requires "Time".
			 */
			[[nodiscard]]
			bool generateVertexDisplacementCode (const Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & vertexShader) const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::generateShadowVertexCode()
			 * @note Asks the vertex stage for what surface() requires: the shadow pass calls the same function.
			 */
			[[nodiscard]]
			bool generateShadowVertexCode (const Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & vertexShader) const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::generateShadowAlphaTestCode()
			 * @note The same surface() and the same threshold as the picture; 0.5 for a blended surface, the rays' own rule
			 * (GPURTMaterialData::RTBlendedCutoff). A blended surface that requires the view direction discards everything.
			 */
			[[nodiscard]]
			bool generateShadowAlphaTestCode (const Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader) const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::shadowPassReadsView()
			 * @note The animation time is in the view's block.
			 */
			[[nodiscard]]
			bool
			shadowPassReadsView () const noexcept override
			{
				return this->needs(Requirement::Time) && !this->castsNoShadow();
			}

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::shadowPassReadsWorldSpace()
			 * @note A cutout that requires "WorldPosition" or "WorldNormal".
			 */
			[[nodiscard]]
			bool
			shadowPassReadsWorldSpace () const noexcept override
			{
				return ( this->needs(Requirement::WorldPosition) || this->needs(Requirement::WorldNormal) ) && !this->castsNoShadow();
			}

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::reactiveMaskExpression()
			 * @note What surface() left in 's.reactive', for a material that requires "Time" only: without the time, the
			 * picture of a surface only changes with what moves, which the motion vectors follow.
			 */
			[[nodiscard]]
			std::string reactiveMaskExpression () const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::exportRTMaterialData()
			 * @note What the "RayTracing" block declares, a grey dielectric for the roles it leaves out, and the threshold of
			 * a cutout. A role that names a parameter gives its value of the moment (setParameter()).
			 */
			void exportRTMaterialData (GPURTMaterialData & outData) const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::collectRTTextures()
			 * @note The textures the roles of the "RayTracing" block name, read by the rays at the mesh's own coordinates.
			 */
			void collectRTTextures (std::vector< RTTextureSlot > & outSlots) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::physicalMaterial() const */
			[[nodiscard]]
			const Physics::PhysicalMaterial &
			physicalMaterial () const noexcept override
			{
				return m_physicalMaterial;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::physicalMaterial() */
			[[nodiscard]]
			Physics::PhysicalMaterial &
			physicalMaterial () noexcept override
			{
				return m_physicalMaterial;
			}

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
			 * @note Refused with a warning: the key "BlendingMode" of the definition decides.
			 */
			void enableBlending (BlendingMode mode) noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::blendingMode() */
			[[nodiscard]]
			BlendingMode
			blendingMode () const noexcept override
			{
				return this->isFlagEnabled(BlendingEnabled) ? m_blendingMode : BlendingMode::None;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::fragmentColor() */
			[[nodiscard]]
			std::string fragmentColor () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::descriptorSetLayout() */
			[[nodiscard]]
			std::shared_ptr< Vulkan::DescriptorSetLayout >
			descriptorSetLayout () const noexcept override
			{
				return m_descriptorSetLayout;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::UBOIndex() */
			[[nodiscard]]
			uint32_t
			UBOIndex () const noexcept override
			{
				return m_sharedUBOIndex;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::UBOAlignment() */
			[[nodiscard]]
			uint32_t UBOAlignment () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::UBOOffset() */
			[[nodiscard]]
			uint32_t UBOOffset () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::descriptorSet() */
			[[nodiscard]]
			const Vulkan::DescriptorSet *
			descriptorSet (uint32_t frameIndex) const noexcept override
			{
				return frameIndex < m_descriptorSets.size() ? m_descriptorSets[frameIndex].get() : nullptr;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::getUniformBlock() */
			[[nodiscard]]
			Saphir::Declaration::UniformBlock getUniformBlock (uint32_t set, uint32_t binding) const noexcept override;

		private:

			/** @brief What surface() can ask for in "Requires", one bit each. */
			enum class Requirement : uint16_t
			{
				UV = 1U << 0U,
				UV1 = 1U << 1U,
				TangentSpace = 1U << 2U,
				WorldPosition = 1U << 3U,
				WorldNormal = 1U << 4U,
				VertexColor = 1U << 5U,
				ViewDirection = 1U << 6U,
				Time = 1U << 7U,
				PerceptualQualityFactor = 1U << 8U
			};

			/** @brief A texture the material declares. Its binding is its place in the list, after the uniform block. */
			struct TextureParameter final
			{
				std::string name; ///< As the JSON file writes it: the GLSL reads it with a 'u' before.
				std::shared_ptr< TextureResource::Abstract > resource;
				bool isNormalMap{false};
			};

			/** @brief The roles of the "RayTracing" block: the ones of RTTextureRole. */
			static constexpr size_t RayTracingRoleCount{6};

			/**
			 * @brief What the rays see of one role of the material: nothing declared, a constant, the value of a parameter
			 * at the moment of the export, or one of the material's textures.
			 * @note surface() is not run by a ray: the roles are what the author says the surface looks like from afar.
			 */
			struct RayTracingRole final
			{
				enum class Source : uint8_t
				{
					None,
					Constant,
					Parameter,
					Texture
				};

				std::array< float, 4 > constant{0.0F, 0.0F, 0.0F, 1.0F}; ///< Source::Constant.
				std::shared_ptr< TextureResource::Abstract > texture; ///< Source::Texture: one of m_textures.
				float factor{1.0F}; ///< What multiplies a texel, or the colour of the emission, when no parameter gives it.
				uint32_t valueOffset{0}; ///< Source::Parameter: the place of the value in m_values, in words.
				uint32_t valueWords{0}; ///< Source::Parameter: how many words the value takes.
				std::optional< uint32_t > factorOffset; ///< The place in m_values of the Float parameter that gives the factor.
				uint8_t sourceChannel{0}; ///< Source::Texture, a scalar role: the channel of the texel, 0 (red) to 3 (alpha).
				Source source{Source::None};
			};

			/** @brief What a role of the "RayTracing" block names in the file, before it is looked for in the material. */
			struct RayTracingReference;

			/** @copydoc EmEn::Graphics::Material::Interface::create() */
			[[nodiscard]]
			bool create (Renderer & renderer, const std::stop_token & stopToken) noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::destroy() */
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
			 * @brief Replaces a variant by the definition of its first ancestor, with the values that change.
			 * @note Reads the files of the parents: their types are known before a texture is asked for.
			 * @param data The definition of the variant.
			 * @return std::optional< Json::Value > Nothing, traced, when a parent or a value is refused.
			 */
			[[nodiscard]]
			std::optional< Json::Value > resolveParents (const Json::Value & data) const noexcept;

			/**
			 * @brief Reads the file of the parent a definition names.
			 * @param variant The definition.
			 * @return std::optional< Json::Value > Nothing, traced, when it is not a readable file of the store.
			 */
			[[nodiscard]]
			std::optional< Json::Value > readParent (const Json::Value & variant) const noexcept;

			/**
			 * @brief Gives the first ancestor the values its variants change.
			 * @param ancestor The definition that declares the parameters.
			 * @param values The values, by name.
			 * @return bool False, traced, when a name is not declared by the ancestor.
			 */
			[[nodiscard]]
			bool overrideValues (Json::Value & ancestor, const Json::Value & values) const noexcept;

			/**
			 * @brief Reads a complete definition.
			 * @param data The definition, without "Parent".
			 * @return bool
			 */
			[[nodiscard]]
			bool parse (const Json::Value & data) noexcept;

			/**
			 * @brief Reads the "Requires" array.
			 * @param data The definition.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseRequirements (const Json::Value & data) noexcept;

			/**
			 * @brief Reads the "Parameters" object, textures included.
			 * @param data The definition.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseParameters (const Json::Value & data) noexcept;

			/**
			 * @brief Reads the "AlphaThreshold" key: the material becomes a cutout, its threshold a parameter of that name.
			 * @pre parseRequirements() and parseParameters() ran.
			 * @param data The definition.
			 * @return bool False, traced, for a value outside 0 to 1, a cutout that requires the view direction, or a
			 * parameter of the same name, a value or a texture.
			 */
			[[nodiscard]]
			bool parseAlphaThreshold (const Json::Value & data) noexcept;

			/**
			 * @brief Reads the "BlendingMode" key: "Normal" and "Add" make the material a blended surface, drawn after the
			 * opaque ones, back to front, and lit forward; "None" leaves it opaque. "Multiply" is refused: a lit surface
			 * writes a radiance, not a factor.
			 * @pre parseRequirements() and parseAlphaThreshold() ran.
			 * @param data The definition.
			 * @return bool False, traced, for an unknown mode or a mode beside "AlphaThreshold".
			 */
			[[nodiscard]]
			bool parseBlendingMode (const Json::Value & data) noexcept;

			/**
			 * @brief Reads "Displace" and "MaxDisplacement": the GLSL file of displace(), a dependency, and how far it moves a
			 * vertex at most.
			 * @param data The description of the material.
			 * @return bool False, traced, when one key comes without the other, the distance is not a number above 0, or the
			 * file does not exist.
			 */
			[[nodiscard]]
			bool parseDisplacement (const Json::Value & data) noexcept;

			/**
			 * @brief Returns whether the material casts no shadow in a shadow map: a blended surface whose surface() reads
			 * the view direction, which a shadow map does not have (owner, 2026-12-24).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			castsNoShadow () const noexcept
			{
				return this->isFlagEnabled(BlendingEnabled) && this->needs(Requirement::ViewDirection);
			}

			/**
			 * @brief Reads the "RayTracing" block: what the rays see of the material, role by role.
			 * @pre parseRequirements(), parseParameters(), parseAlphaThreshold() and parseBlendingMode() ran.
			 * @param data The definition.
			 * @return bool False, traced, for an unknown role, a value of the wrong form, a name that is no parameter of the
			 * material, a parameter of the wrong type, or an "Opacity" given as a number or a Float parameter beside a texture
			 * as "Albedo" (no ray would read it).
			 */
			[[nodiscard]]
			bool parseRayTracing (const Json::Value & data) noexcept;

			/**
			 * @brief Reads one role of the "RayTracing" block.
			 * @param role The role.
			 * @param key The name of the role in the file, for the messages.
			 * @param node Its value: a number, a colour, the name of a parameter, or an object with "Parameter".
			 * @param target The declaration of that role, reset first.
			 * @return bool False, traced, when it is refused.
			 */
			[[nodiscard]]
			bool parseRayTracingRole (RTTextureRole role, std::string_view key, const Json::Value & node, RayTracingRole & target) const noexcept;

			/**
			 * @brief Reads a role given as a constant: three numbers for a colour, one number for a scalar.
			 * @param role The role.
			 * @param key The name of the role in the file, for the messages.
			 * @param node Its value, neither a string nor an object.
			 * @param target The declaration of that role.
			 * @return bool False, traced, when it is refused.
			 */
			[[nodiscard]]
			bool parseRayTracingConstant (RTTextureRole role, std::string_view key, const Json::Value & node, RayTracingRole & target) const noexcept;

			/**
			 * @brief Reads a role given as the name of a parameter, alone or in an object which says how it is read.
			 * @param key The name of the role in the file, for the messages.
			 * @param node Its value.
			 * @param reference What it names, a non-empty parameter name on success.
			 * @return bool False, traced, when it is refused.
			 */
			[[nodiscard]]
			bool parseRayTracingReference (std::string_view key, const Json::Value & node, RayTracingReference & reference) const noexcept;

			/**
			 * @brief Gives a role the value parameter or the texture a reference names.
			 * @pre parseRequirements() and parseParameters() ran.
			 * @param role The role.
			 * @param key The name of the role in the file, for the messages.
			 * @param reference What the file names.
			 * @param target The declaration of that role.
			 * @return bool False, traced, for a name that is no parameter of the material, a parameter of the wrong type, or a
			 * texture in a material that does not require the primary texture coordinates.
			 */
			[[nodiscard]]
			bool bindRayTracingSource (RTTextureRole role, std::string_view key, const RayTracingReference & reference, RayTracingRole & target) const noexcept;

			/**
			 * @brief Gives a role its factor: a number, or the name of a Float parameter.
			 * @pre bindRayTracingSource() ran on that role.
			 * @param role The role.
			 * @param key The name of the role in the file, for the messages.
			 * @param factorNode The value of "Factor".
			 * @param target The declaration of that role.
			 * @return bool False, traced, when the role takes no factor or the value is refused: below 0, or above 1 for a
			 * roughness or a metalness.
			 */
			[[nodiscard]]
			bool bindRayTracingFactor (RTTextureRole role, std::string_view key, const Json::Value & factorNode, RayTracingRole & target) const noexcept;

			/**
			 * @brief Traces why a role of the "RayTracing" block is refused.
			 * @param key The name of the role in the file.
			 * @param reason The reason, ending the sentence "… is refused: ".
			 */
			void traceRayTracingRefusal (std::string_view key, const char * reason) const noexcept;

			/**
			 * @brief Reads a texture parameter, and makes it a dependency.
			 * @param name Its name.
			 * @param node Its description.
			 * @param isNormalMap Whether its type is the normal map one.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseTexture (const std::string & name, const Json::Value & node, bool isNormalMap) noexcept;

			/** @brief Returns whether surface() asked for an input. */
			[[nodiscard]]
			bool
			needs (Requirement requirement) const noexcept
			{
				return (m_requirements & static_cast< uint16_t >(requirement)) != 0U;
			}

			/**
			 * @brief Returns a whole fragment shader that does nothing but call surface(): the text of a version compiles in the
			 * programs of the material when it compiles in this one.
			 * @note It declares the names of the engine without a reserved prefix (EngineNames). The author's macros end with the
			 * text (Base::SourceIncludeResolver), here as in the programs.
			 * @note Constant once the resource is loaded, for one version.
			 * @note For ShaderFile::Displace: a whole vertex shader that does nothing but call displace().
			 * @param file Which file of the material.
			 * @param content The version. The neutral surface, or the neutral displacement, when it is null.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string probeGLSL (ShaderFile file, const Saphir::ShaderSource::Content * content) const noexcept;

			/**
			 * @brief Returns the name of the shader of probeGLSL(), for the messages: it holds the one of the file.
			 * @param file Which file of the material.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string probeName (ShaderFile file) const noexcept;

			/**
			 * @brief Draws with a version of a file.
			 * @note Render thread between two frames, or the creation.
			 * @param file Which file of the material.
			 * @param content A version that compiles, or nullptr for the magenta material.
			 */
			void takeVersion (ShaderFile file, const std::shared_ptr< const Saphir::ShaderSource::Content > & content) noexcept;

			/**
			 * @brief Reads the first version of the files, and follows the next ones.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool False when the material names no usable resource.
			 */
			[[nodiscard]]
			bool createVersion (Renderer & renderer) noexcept;

			/**
			 * @brief Reads the first version of one file. createVersion() then follows the next ones.
			 * @pre The material names that file.
			 * @param renderer A reference to the graphics renderer.
			 * @param file Which file of the material.
			 * @return std::optional< uint32_t > The revision read, or nothing when the resource holds no source.
			 */
			[[nodiscard]]
			std::optional< uint32_t > takeFirstVersion (Renderer & renderer, ShaderFile file) noexcept;

			/** @brief Returns what both stages get: the declarations of the parameters' block and of the textures, in a set, and emNormalMap(). */
			[[nodiscard]]
			std::string resourcesGLSL (uint32_t materialSet) const noexcept;

			/**
			 * @brief Returns everything the vertex stage gets before main(): the parameters, the structures, the author's
			 * displace(), then the function the stage calls (Saphir::AbstractVertexStage::DisplaceFunction).
			 * @param materialSet The set of the material in the program.
			 * @param content The version. The neutral displacement when it is null.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string displaceDeclarationsGLSL (uint32_t materialSet, const Saphir::ShaderSource::Content * content) const noexcept;

			/** @brief Returns the bytes of the uniform block, as 32-bit words: a multiple of four, never 0. */
			[[nodiscard]]
			uint32_t blockWordCount () const noexcept;

			/** @brief Returns everything put before main(): the parameters, the structures, the helpers, then the author's text. */
			[[nodiscard]]
			std::string declarationsGLSL (uint32_t materialSet, const Saphir::ShaderSource::Content * content) const noexcept;

			/**
			 * @brief Writes, at the top of main(), the inputs of surface(), its call, and the test of a cutout.
			 * @note The picture and the shadow maps: one text, so the two cannot disagree.
			 * @pre The stage declares the variables the requirements read (generateVertexShaderCode(), generateShadowVertexCode()).
			 * @param generator The generator of the program: it declares the view's block for the time.
			 * @param fragmentShader The fragment shader, declarationsGLSL() given as its supplied code.
			 * @return bool False when the view's block cannot be declared.
			 */
			[[nodiscard]]
			bool writeSurfaceCall (const Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader) const noexcept;

			/** @brief Writes a value in the block. */
			void writeValue (const ShaderParameter & parameter, const ShaderValue & value) noexcept EMEN_REQUIRES(m_valuesAccess);

			/** @brief Writes the block into every frame region. */
			[[nodiscard]]
			bool writeEveryRegion () noexcept;

			/** @brief Asks the renderer to flush this material in the next frame. */
			void requestFlush () noexcept;

			std::shared_ptr< Saphir::ShaderSourceResource > m_source;
			std::shared_ptr< const Saphir::ShaderSource::Content > m_sourceContent; ///< The version drawn. Null: the neutral surface.
			Base::ScopedRegistration m_reloadRegistration; ///< Its end stops following the file.
			std::shared_ptr< Saphir::ShaderSourceResource > m_displaceSource; ///< The file of displace(). Null: the vertices stay.
			std::shared_ptr< const Saphir::ShaderSource::Content > m_displaceContent; ///< The version drawn. Null: no displacement.
			Base::ScopedRegistration m_displaceReloadRegistration; ///< Its end stops following the file of displace().
			ShaderParameterList m_parameters;
			std::vector< TextureParameter > m_textures;
			std::array< RayTracingRole, RayTracingRoleCount > m_rayTracingRoles; ///< In the order of RTTextureRole.
			Physics::PhysicalMaterial m_physicalMaterial;
			mutable Base::Mutex m_valuesAccess;
			std::array< uint32_t, ShaderParameterList::MaxWords > m_values EMEN_GUARDED_BY(m_valuesAccess){};
			std::shared_ptr< SharedUniformBuffer > m_sharedUniformBuffer;
			/* The seat in m_sharedUniformBuffer: its end frees it. Declared after the buffer. */
			Base::ScopedRegistration m_sharedUBOSeat;
			std::shared_ptr< Vulkan::DescriptorSetLayout > m_descriptorSetLayout;
			/* One per frame in flight, each on its own region of the block (Interface::updateVideoMemory()). */
			Base::StaticVector< std::unique_ptr< Vulkan::DescriptorSet >, MaxFramesInFlight > m_descriptorSets;
			Renderer * m_renderer{nullptr}; ///< Set by create(): the flusher of the changed values (owned by the engine).
			DirtyFrameRegions m_dirtyRegions; ///< The regions still holding an older block, and the flush registration.
			size_t m_codegenIdentity{0};
			BlendingMode m_blendingMode{BlendingMode::None}; ///< Written by the load, read once created.
			float m_maxDisplacement{0.0F}; ///< "MaxDisplacement", above 0 with a "Displace" file. Written by the load.
			uint32_t m_sharedUBOIndex{0};
			uint16_t m_requirements{0}; ///< Requirement bits.
			bool m_isSurfaceRefused{false}; ///< No version of the "Source" file compiled yet.
			bool m_isDisplaceRefused{false}; ///< No version of the "Displace" file compiled yet.
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using ShaderMaterials = Container< Graphics::Material::ShaderResource >;
}
