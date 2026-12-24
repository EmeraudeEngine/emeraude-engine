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
#include <cstddef>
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
		class ShaderSourceResource;
	}

	namespace Vulkan
	{
		class DescriptorSet;
		class DescriptorSetLayout;
	}
}

namespace EmEn::Graphics::Material
{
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
	 * @note Opaque. The GLSL file can be edited while the material is drawn (ShaderReloader). A file that does not compile at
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
				return m_isDrawnAsError;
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
			 * @note Always: opaque, and no lobe the deferred resolve does not model.
			 */
			[[nodiscard]]
			bool
			deferredLightingEligible () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::generateVertexShaderCode() */
			[[nodiscard]]
			bool generateVertexShaderCode (Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & vertexShader) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::generateFragmentShaderCode() */
			[[nodiscard]]
			bool generateFragmentShaderCode (Saphir::Generator::Abstract & generator, Saphir::LightGenerator & lightGenerator, Saphir::FragmentShader & fragmentShader) const noexcept override;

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
			 * @note Refused with a warning: the material is opaque.
			 */
			void enableBlending (BlendingMode mode) noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::blendingMode() */
			[[nodiscard]]
			BlendingMode
			blendingMode () const noexcept override
			{
				return BlendingMode::None;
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
			enum class Requirement : uint8_t
			{
				UV = 1U << 0U,
				UV1 = 1U << 1U,
				TangentSpace = 1U << 2U,
				WorldPosition = 1U << 3U,
				WorldNormal = 1U << 4U,
				VertexColor = 1U << 5U,
				ViewDirection = 1U << 6U
			};

			/** @brief A texture the material declares. Its binding is its place in the list, after the uniform block. */
			struct TextureParameter final
			{
				std::string name; ///< As the JSON file writes it: the GLSL reads it with a 'u' before.
				std::shared_ptr< TextureResource::Abstract > resource;
			};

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
				return (m_requirements & static_cast< uint8_t >(requirement)) != 0U;
			}

			/**
			 * @brief Returns a whole fragment shader that does nothing but call surface(): the text of a version compiles in the
			 * programs of the material when it compiles in this one.
			 * @note It declares the names of the engine without a reserved prefix (EngineNames). The author's macros end with the
			 * text (Base::SourceIncludeResolver), here as in the programs.
			 * @note Constant once the resource is loaded, for one version.
			 * @param content The version. The neutral surface when it is null.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string probeGLSL (const Saphir::ShaderSource::Content * content) const noexcept;

			/**
			 * @brief Returns the name of the shader of probeGLSL(), for the messages: it holds the one of the file.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string probeName () const noexcept;

			/**
			 * @brief Draws with a version of the file.
			 * @note Render thread between two frames, or the creation.
			 * @param content A version that compiles, or nullptr for the magenta material.
			 */
			void takeVersion (const std::shared_ptr< const Saphir::ShaderSource::Content > & content) noexcept;

			/**
			 * @brief Reads the first version of the file, and follows the next ones.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool False when the material names no usable resource.
			 */
			[[nodiscard]]
			bool createVersion (Renderer & renderer) noexcept;

			/** @brief Returns the bytes of the uniform block, as 32-bit words: a multiple of four, never 0. */
			[[nodiscard]]
			uint32_t blockWordCount () const noexcept;

			/** @brief Returns everything put before main(): the parameters, the structures, the helpers, then the author's text. */
			[[nodiscard]]
			std::string declarationsGLSL (uint32_t materialSet, const Saphir::ShaderSource::Content * content) const noexcept;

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
			ShaderParameterList m_parameters;
			std::vector< TextureParameter > m_textures;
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
			uint32_t m_sharedUBOIndex{0};
			uint8_t m_requirements{0}; ///< Requirement bits.
			bool m_isDrawnAsError{false};
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using ShaderMaterials = Container< Graphics::Material::ShaderResource >;
}
