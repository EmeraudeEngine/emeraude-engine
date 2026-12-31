/*
 * src/Graphics/Renderer.console.cpp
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

#include "Renderer.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <ratio>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"
#include "volk.h"

/* Local inclusions. */
#include "Console/CommandResult.hpp"
#include "Console/Controller.hpp"
#include "Console/JSONNumber.hpp"
#include "Console/Output.hpp"
#include "Console/Parameter.hpp"
#include "Console/Types.hpp"
#include "FastJSON.hpp"
#include "FileSystem.hpp"
#include "Graphics/DeferredLightResolve.hpp"
#include "Graphics/FrameCapture.hpp"
#include "Graphics/FrameDiagnostics.hpp"
#include "Graphics/Material/LayerRules.hpp"
#include "Graphics/Material/LayeredResource.hpp"
#include "Graphics/Material/ShaderResource.hpp"
#include "Graphics/Material/StandardResource.hpp"
#include "Graphics/PostProcessor.hpp"
#include "Graphics/RenderDocCapture.hpp"
#include "Graphics/ShaderParameter.hpp"
#include "Graphics/TextureResource/Abstract.hpp"
#include "Graphics/TextureResource/AnimatedTexture2D.hpp"
#include "Graphics/TextureResource/AnimatedTextureCubemap.hpp"
#include "Graphics/TextureResource/Texture1D.hpp"
#include "Graphics/TextureResource/Texture2D.hpp"
#include "Graphics/TextureResource/Texture2DArray.hpp"
#include "Graphics/TextureResource/Texture3D.hpp"
#include "Graphics/TextureResource/TextureCubemap.hpp"
#include "Graphics/Types.hpp"
#include "IO/IO.hpp"
#include "MDI/BatchBuilder.hpp"
#include "Math/Vector.hpp"
#include "OceanWaves.hpp"
#include "OverflowCensus.hpp"
#include "PixelFactory/Types.hpp"
#include "PrimaryServices.hpp"
#include "Resources/Manager.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/ShaderSourceWatcher.hpp"
#include "StaticVector.hpp"
#include "Time/Statistics/RealTime.hpp"
#include "VideoFrameConverter.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/GPUProfiler.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/Instance.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/SwapChain.hpp"
#include "Vulkan/VideoEncoderH265.hpp"

namespace EmEn::Graphics
{
	using namespace Base;

	namespace
	{
		/**
		 * @brief Names the formats a texture resource is created with (the uploads, the KTX2 pass-through).
		 * @param format The format.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		textureFormatName (VkFormat format) noexcept
		{
			switch ( format )
			{
				case VK_FORMAT_R8_UNORM : return "R8_UNORM";
				case VK_FORMAT_R8G8_UNORM : return "R8G8_UNORM";
				case VK_FORMAT_R8G8B8A8_UNORM : return "R8G8B8A8_UNORM";
				case VK_FORMAT_R8G8B8A8_SRGB : return "R8G8B8A8_SRGB";
				case VK_FORMAT_B8G8R8A8_UNORM : return "B8G8R8A8_UNORM";
				case VK_FORMAT_B8G8R8A8_SRGB : return "B8G8R8A8_SRGB";
				case VK_FORMAT_R16G16B16A16_SFLOAT : return "R16G16B16A16_SFLOAT";
				case VK_FORMAT_R32G32B32A32_SFLOAT : return "R32G32B32A32_SFLOAT";
				case VK_FORMAT_BC1_RGB_UNORM_BLOCK : return "BC1_RGB_UNORM";
				case VK_FORMAT_BC1_RGB_SRGB_BLOCK : return "BC1_RGB_SRGB";
				case VK_FORMAT_BC1_RGBA_UNORM_BLOCK : return "BC1_RGBA_UNORM";
				case VK_FORMAT_BC1_RGBA_SRGB_BLOCK : return "BC1_RGBA_SRGB";
				case VK_FORMAT_BC2_UNORM_BLOCK : return "BC2_UNORM";
				case VK_FORMAT_BC2_SRGB_BLOCK : return "BC2_SRGB";
				case VK_FORMAT_BC3_UNORM_BLOCK : return "BC3_UNORM";
				case VK_FORMAT_BC3_SRGB_BLOCK : return "BC3_SRGB";
				case VK_FORMAT_BC4_UNORM_BLOCK : return "BC4_UNORM";
				case VK_FORMAT_BC5_UNORM_BLOCK : return "BC5_UNORM";
				case VK_FORMAT_BC6H_UFLOAT_BLOCK : return "BC6H_UFLOAT";
				case VK_FORMAT_BC7_UNORM_BLOCK : return "BC7_UNORM";
				case VK_FORMAT_BC7_SRGB_BLOCK : return "BC7_SRGB";
				case VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK : return "ETC2_RGBA8_UNORM";
				case VK_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK : return "ETC2_RGBA8_SRGB";
				case VK_FORMAT_ASTC_4x4_UNORM_BLOCK : return "ASTC_4x4_UNORM";
				case VK_FORMAT_ASTC_4x4_SRGB_BLOCK : return "ASTC_4x4_SRGB";
				/* NOTE: VkFormat is a large external enum: only the texture formats are named. */
				default : return "VkFormat(" + std::to_string(static_cast< int64_t >(format)) + ")";
			}
		}

		/**
		 * @brief Names the texel channel a material component reads, as its GLSL swizzle.
		 * @param channel The channel.
		 * @return const char *
		 */
		[[nodiscard]]
		const char *
		channelSwizzle (PixelFactory::Channel channel) noexcept
		{
			switch ( channel )
			{
				case PixelFactory::Channel::Red : return "r";
				case PixelFactory::Channel::Green : return "g";
				case PixelFactory::Channel::Blue : return "b";
				case PixelFactory::Channel::Alpha : return "a";
			}

			return "?";
		}

		/**
		 * @brief Appends the resources of one texture container to a list.
		 * @tparam texture_t The texture resource type.
		 * @param manager The resource manager.
		 * @param textures The list to append to.
		 */
		template< typename texture_t >
		void
		appendTextures (const Resources::Manager & manager, std::vector< std::shared_ptr< TextureResource::Abstract > > & textures) noexcept
		{
			const auto * container = manager.container< texture_t >();

			if ( container == nullptr )
			{
				return;
			}

			for ( auto & texture : container->resourcesSnapshot() )
			{
				textures.emplace_back(std::move(texture));
			}
		}

		/**
		 * @brief Returns the GPU image of a loaded texture, or nullptr.
		 * @param texture The texture resource (may be nullptr).
		 * @return std::shared_ptr< Vulkan::Image >
		 */
		[[nodiscard]]
		std::shared_ptr< Vulkan::Image >
		loadedImage (const std::shared_ptr< TextureResource::Abstract > & texture) noexcept
		{
			if ( texture == nullptr || !texture->isLoaded() )
			{
				return nullptr;
			}

			return texture->image();
		}

		/**
		 * @brief Returns a parameter's value as JSON, written like in a material file: a number, true / false, or an array.
		 * @param value The value.
		 * @return Json::Value
		 */
		[[nodiscard]]
		Json::Value
		toJSON (const ShaderValue & value) noexcept
		{
			const auto & words = value.words();

			switch ( value.type() )
			{
				case ShaderParameterType::Float :
					return {static_cast< double >(std::bit_cast< float >(words.front()))};

				case ShaderParameterType::Integer :
					return {std::bit_cast< int32_t >(words.front())};

				case ShaderParameterType::Boolean :
					return {words.front() != 0};

				case ShaderParameterType::Vector2 :
				case ShaderParameterType::Vector3 :
				case ShaderParameterType::Vector4 :
				case ShaderParameterType::Color :
					break;
			}

			Json::Value components{Json::arrayValue};

			for ( const auto word : words | std::views::take(wordCount(value.type())) )
			{
				components.append(static_cast< double >(std::bit_cast< float >(word)));
			}

			return components;
		}

		/**
		 * @brief Returns the parameters of a material written in GLSL as JSON.
		 * @pre The material is loaded.
		 * @param material A reference to the material.
		 * @return Json::Value
		 */
		[[nodiscard]]
		Json::Value
		shaderMaterialState (const Material::ShaderResource & material) noexcept
		{
			Json::Value parameters{Json::arrayValue};

			for ( const auto & parameter : material.parameters() )
			{
				Json::Value entry{Json::objectValue};
				entry["name"] = parameter.name;
				entry["type"] = to_cstring(parameter.defaultValue.type());
				entry["value"] = toJSON(material.parameter(parameter.name).value_or(parameter.defaultValue));
				entry["default"] = toJSON(parameter.defaultValue);

				if ( parameter.minimum.has_value() )
				{
					entry["minimum"] = static_cast< double >(*parameter.minimum);
				}

				if ( parameter.maximum.has_value() )
				{
					entry["maximum"] = static_cast< double >(*parameter.maximum);
				}

				parameters.append(std::move(entry));
			}

			Json::Value state{Json::objectValue};
			state["material"] = material.name();
			state["parameters"] = std::move(parameters);

			return state;
		}

		/**
		 * @brief Returns a loaded material written in GLSL.
		 * @note Never loads one: a command changes what a scene draws.
		 * @param manager The resource manager.
		 * @param name The name of the material.
		 * @return std::shared_ptr< Material::ShaderResource > nullptr when no loaded material has this name.
		 */
		[[nodiscard]]
		std::shared_ptr< Material::ShaderResource >
		findShaderMaterial (const Resources::Manager & manager, std::string_view name) noexcept
		{
			const auto * container = manager.container< Material::ShaderResource >();

			if ( container == nullptr )
			{
				return nullptr;
			}

			for ( const auto & material : container->resourcesSnapshot() )
			{
				if ( material != nullptr && material->isLoaded() && material->name() == name )
				{
					return material;
				}
			}

			return nullptr;
		}

		/**
		 * @brief Returns a loaded layered material.
		 * @note Never loads one: a command changes what a scene draws.
		 * @param manager The resource manager.
		 * @param name The name of the material.
		 * @return std::shared_ptr< Material::LayeredResource > nullptr when no loaded material has this name.
		 */
		[[nodiscard]]
		std::shared_ptr< Material::LayeredResource >
		findLayeredMaterial (const Resources::Manager & manager, std::string_view name) noexcept
		{
			const auto * container = manager.container< Material::LayeredResource >();

			if ( container == nullptr )
			{
				return nullptr;
			}

			for ( const auto & material : container->resourcesSnapshot() )
			{
				if ( material != nullptr && material->isLoaded() && material->name() == name )
				{
					return material;
				}
			}

			return nullptr;
		}

		/**
		 * @brief Returns what a command answers when no loaded layered material has the name it was given: the names of
		 * those which are loaded.
		 * @param manager The resource manager.
		 * @param name The name asked for.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		noLayeredMaterial (const Resources::Manager & manager, const std::string & name) noexcept
		{
			std::string loaded;

			if ( const auto * container = manager.container< Material::LayeredResource >(); container != nullptr )
			{
				for ( const auto & material : container->resourcesSnapshot() )
				{
					if ( material != nullptr && material->isLoaded() )
					{
						loaded += loaded.empty() ? "'" : ", '";
						loaded += material->name();
						loaded += '\'';
					}
				}
			}

			if ( loaded.empty() )
			{
				return "No loaded layered material is named '" + name + "': none is loaded.";
			}

			return "No loaded layered material is named '" + name + "'. Loaded: " + loaded + ".";
		}

		/**
		 * @brief Returns one number of the definition of a layered material as JSON: its path, its value now, and the
		 * value its file gave ("file": null for a number the file did not hold).
		 * @param number The number.
		 * @return Json::Value
		 */
		[[nodiscard]]
		Json::Value
		layeredMaterialNumber (const Material::LayeredResource::TunedNumber & number) noexcept
		{
			Json::Value entry{Json::objectValue};
			entry["path"] = number.path;
			entry["value"] = number.value;
			entry["file"] = number.loaded;

			return entry;
		}

		/**
		 * @brief Writes a JSON value of the definition of a layered material: nine significant digits, with which a
		 * float comes back to the bit, and a number which needs fewer is written with fewer (0.3, not 0.300000012).
		 * @param value The value.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		layeredMaterialText (const Json::Value & value) noexcept
		{
			Json::StreamWriterBuilder builder{};
			builder["commentStyle"] = "None";
			builder["indentation"] = "";
			builder["enableYAMLCompatibility"] = false;
			builder["dropNullPlaceholders"] = false;
			builder["useSpecialFloats"] = false;
			builder["precision"] = 9;
			builder["precisionType"] = "significant";
			builder["emitUTF8"] = true;

			return Json::writeString(builder, value);
		}

		/**
		 * @brief Converts bytes to mebibytes for a report.
		 * @param bytes The byte count.
		 * @return double
		 */
		[[nodiscard]]
		double
		toMiB (VkDeviceSize bytes) noexcept
		{
			return static_cast< double >(bytes) / 1048576.0;
		}

		/** @brief A loaded texture and the device memory of its image. */
		struct TextureMemoryEntry
		{
			std::shared_ptr< TextureResource::Abstract > texture;
			std::shared_ptr< Vulkan::Image > image;
			VkDeviceSize bytes{0};
		};

		/** @brief A loaded material: its texture components and the device memory of its distinct images. */
		struct MaterialMemoryEntry
		{
			std::shared_ptr< Material::StandardResource > material;
			std::vector< Material::StandardResource::TextureUsage > usages;
			size_t distinctTextures{0};
			size_t bindings{0};
			VkDeviceSize bytes{0};
		};

		/**
		 * @brief Measures one material from its texture components.
		 * @param material The loaded material.
		 * @return MaterialMemoryEntry Without usage when the material samples no texture.
		 */
		[[nodiscard]]
		MaterialMemoryEntry
		measureMaterial (std::shared_ptr< Material::StandardResource > material) noexcept
		{
			MaterialMemoryEntry entry{};
			entry.usages = material->textureUsages();
			entry.material = std::move(material);

			std::unordered_set< const TextureResource::Abstract * > distinctTextures;
			std::unordered_set< uint32_t > distinctBindings;
			std::unordered_set< const Vulkan::Image * > images;

			for ( const auto & usage : entry.usages )
			{
				distinctTextures.insert(usage.texture.get());
				distinctBindings.insert(usage.binding);

				/* NOTE: Two components showing one image count it once. */
				if ( const auto image = loadedImage(usage.texture); image != nullptr && images.insert(image.get()).second )
				{
					entry.bytes += image->deviceMemoryBytes();
				}
			}

			entry.distinctTextures = distinctTextures.size();
			entry.bindings = distinctBindings.size();

			return entry;
		}

		/**
		 * @brief Describes one material of the report.
		 * @param entry The measured material.
		 * @return Json::Value
		 */
		[[nodiscard]]
		Json::Value
		materialJSON (const MaterialMemoryEntry & entry) noexcept
		{
			Json::Value components{Json::arrayValue};

			for ( const auto & usage : entry.usages )
			{
				Json::Value component{Json::objectValue};
				component["component"] = to_cstring(usage.componentType);
				component["texture"] = usage.texture != nullptr ? usage.texture->name() : std::string{"(none)"};
				component["channel"] = channelSwizzle(usage.sourceChannel);
				component["binding"] = usage.binding;

				components.append(std::move(component));
			}

			Json::Value item{Json::objectValue};
			item["name"] = entry.material->name();
			item["textureComponents"] = static_cast< Json::UInt64 >(entry.usages.size());
			item["distinctTextures"] = static_cast< Json::UInt64 >(entry.distinctTextures);
			item["bindings"] = static_cast< Json::UInt64 >(entry.bindings);
			item["MiB"] = toMiB(entry.bytes);
			item["components"] = std::move(components);

			return item;
		}

		/**
		 * @brief Writes the texture section of the texture memory report: every loaded texture resource, largest first.
		 * @param manager The resource manager.
		 * @param top How many textures to list.
		 * @param report The report object to fill (textureCount, textureMiB, textures).
		 */
		void
		reportTextures (const Resources::Manager & manager, size_t top, Json::Value & report) noexcept
		{
			std::vector< std::shared_ptr< TextureResource::Abstract > > textures;

			appendTextures< TextureResource::Texture1D >(manager, textures);
			appendTextures< TextureResource::Texture2D >(manager, textures);
			appendTextures< TextureResource::Texture2DArray >(manager, textures);
			appendTextures< TextureResource::Texture3D >(manager, textures);
			appendTextures< TextureResource::TextureCubemap >(manager, textures);
			appendTextures< TextureResource::AnimatedTexture2D >(manager, textures);
			appendTextures< TextureResource::AnimatedTextureCubemap >(manager, textures);

			std::vector< TextureMemoryEntry > entries;
			entries.reserve(textures.size());

			std::unordered_set< const Vulkan::Image * > countedImages;
			VkDeviceSize totalBytes = 0;

			for ( auto & texture : textures )
			{
				auto image = loadedImage(texture);

				if ( image == nullptr )
				{
					continue;
				}

				const auto bytes = image->deviceMemoryBytes();

				/* NOTE: Two resources may show one image: the total counts it once. */
				if ( countedImages.insert(image.get()).second )
				{
					totalBytes += bytes;
				}

				entries.push_back({std::move(texture), std::move(image), bytes});
			}

			std::ranges::sort(entries, std::ranges::greater{}, &TextureMemoryEntry::bytes);

			Json::Value list{Json::arrayValue};

			for ( size_t index = 0; index < entries.size() && index < top; ++index )
			{
				const auto & entry = entries[index];
				const auto & createInfo = entry.image->createInfo();

				Json::Value item{Json::objectValue};
				item["name"] = entry.texture->name();
				item["class"] = entry.texture->classLabel();
				item["format"] = textureFormatName(createInfo.format);
				item["width"] = createInfo.extent.width;
				item["height"] = createInfo.extent.height;
				item["depth"] = createInfo.extent.depth;
				item["layers"] = createInfo.arrayLayers;
				item["mips"] = createInfo.mipLevels;
				item["MiB"] = toMiB(entry.bytes);

				list.append(std::move(item));
			}

			report["textureCount"] = static_cast< Json::UInt64 >(entries.size());
			report["textureMiB"] = toMiB(totalBytes);
			report["textures"] = std::move(list);
		}

		/**
		 * @brief Writes the material section of the texture memory report: every loaded material that samples a
		 * texture, largest first.
		 * @param manager The resource manager.
		 * @param top How many materials to list.
		 * @param report The report object to fill (materialCount, texturedMaterialCount, textureComponentCount,
		 * bindingCount, materials).
		 */
		void
		reportMaterials (const Resources::Manager & manager, size_t top, Json::Value & report) noexcept
		{
			std::vector< MaterialMemoryEntry > entries;
			size_t materialCount = 0;
			size_t componentCount = 0;
			size_t bindingCount = 0;

			if ( const auto * container = manager.container< Material::StandardResource >(); container != nullptr )
			{
				for ( auto & material : container->resourcesSnapshot() )
				{
					if ( material == nullptr || !material->isLoaded() )
					{
						continue;
					}

					++materialCount;

					auto entry = measureMaterial(std::move(material));

					if ( entry.usages.empty() )
					{
						continue;
					}

					componentCount += entry.usages.size();
					bindingCount += entry.bindings;

					entries.push_back(std::move(entry));
				}
			}

			std::ranges::sort(entries, std::ranges::greater{}, &MaterialMemoryEntry::bytes);

			Json::Value list{Json::arrayValue};

			for ( size_t index = 0; index < entries.size() && index < top; ++index )
			{
				list.append(materialJSON(entries[index]));
			}

			report["materialCount"] = static_cast< Json::UInt64 >(materialCount);
			report["texturedMaterialCount"] = static_cast< Json::UInt64 >(entries.size());
			report["textureComponentCount"] = static_cast< Json::UInt64 >(componentCount);
			report["bindingCount"] = static_cast< Json::UInt64 >(bindingCount);
			report["materials"] = std::move(list);
		}

		/**
		 * @brief Names the usage flags of a buffer or an image (the bits that tell resources apart).
		 * @param image Whether the flags are image usage flags.
		 * @param flags The flags.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		usageNames (bool image, uint64_t flags) noexcept
		{
			struct Bit
			{
				uint64_t mask;
				const char * name;
			};

			static constexpr std::array< Bit, 10 > BufferBits{{
				{.mask = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, .name = "VERTEX"},
				{.mask = VK_BUFFER_USAGE_INDEX_BUFFER_BIT, .name = "INDEX"},
				{.mask = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, .name = "UNIFORM"},
				{.mask = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, .name = "STORAGE"},
				{.mask = VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT, .name = "INDIRECT"},
				{.mask = VK_BUFFER_USAGE_TRANSFER_SRC_BIT, .name = "TRANSFER_SRC"},
				{.mask = VK_BUFFER_USAGE_TRANSFER_DST_BIT, .name = "TRANSFER_DST"},
				{.mask = VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, .name = "DEVICE_ADDRESS"},
				{.mask = VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR, .name = "AS_STORAGE"},
				{.mask = VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR, .name = "AS_INPUT"}
			}};

			static constexpr std::array< Bit, 7 > ImageBits{{
				{.mask = VK_IMAGE_USAGE_SAMPLED_BIT, .name = "SAMPLED"},
				{.mask = VK_IMAGE_USAGE_STORAGE_BIT, .name = "STORAGE"},
				{.mask = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, .name = "COLOR_ATTACHMENT"},
				{.mask = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, .name = "DEPTH_STENCIL"},
				{.mask = VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT, .name = "INPUT_ATTACHMENT"},
				{.mask = VK_IMAGE_USAGE_TRANSFER_SRC_BIT, .name = "TRANSFER_SRC"},
				{.mask = VK_IMAGE_USAGE_TRANSFER_DST_BIT, .name = "TRANSFER_DST"}
			}};

			std::string names;

			const auto append = [&names, flags] (const auto & bits) {
				for ( const auto & bit : bits )
				{
					if ( (flags & bit.mask) != 0 )
					{
						if ( !names.empty() )
						{
							names += '|';
						}

						names += bit.name;
					}
				}
			};

			if ( image )
			{
				append(ImageBits);
			}
			else
			{
				append(BufferBits);
			}

			return names.empty() ? std::string{"NONE"} : names;
		}

		/** @brief Allocations of one heap, kind and usage. */
		struct AllocationGroup
		{
			uint64_t bytes{0};
			uint64_t largest{0};
			size_t count{0};
		};

		/**
		 * @brief Walks VMA's detailed statistics and sums the allocations by (heap, kind, usage).
		 * @note Any object carrying "Type" (a string other than FREE), "Size" and "Usage" is an allocation; the memory
		 * type comes from the enclosing "Type <n>" key of the pools. Defensive: an unexpected shape is skipped.
		 * @param node The JSON node.
		 * @param memoryType The memory type of the enclosing pool, when known.
		 * @param device The device (memory type → heap).
		 * @param groups The groups [in/out].
		 * @param depth The recursion depth (bounded).
		 */
		void
		collectAllocations (const Json::Value & node, std::optional< uint32_t > memoryType, const Vulkan::Device & device, std::map< std::tuple< uint32_t, std::string, std::string >, AllocationGroup > & groups, int depth) noexcept
		{
			if ( depth > 16 )
			{
				return;
			}

			if ( node.isArray() )
			{
				for ( const auto & child : node )
				{
					collectAllocations(child, memoryType, device, groups, depth + 1);
				}

				return;
			}

			if ( !node.isObject() )
			{
				return;
			}

			const auto type = FastJSON::getValue< std::string >(node, "Type");
			const auto size = FastJSON::getValue< uint64_t >(node, "Size");
			const auto usage = FastJSON::getValue< uint64_t >(node, "Usage");

			if ( type && size && usage && memoryType )
			{
				if ( *type != "FREE" )
				{
					const auto isImage = type->starts_with("IMAGE");
					const auto heap = device.memoryTypeHeapIndex(*memoryType).value_or(UINT32_MAX);
					auto & group = groups[{heap, isImage ? std::string{"IMAGE"} : *type, usageNames(isImage, *usage)}];

					group.bytes += *size;
					group.largest = std::max(group.largest, *size);
					++group.count;
				}

				return;
			}

			for ( const auto & key : node.getMemberNames() )
			{
				auto childType = memoryType;

				/* "Type 3": the pools of memory type 3. */
				if ( key.starts_with("Type ") )
				{
					uint32_t index = 0;

					if ( const auto [end, error] = std::from_chars(key.data() + 5, key.data() + key.size(), index); error == std::errc{} && end == key.data() + key.size() )
					{
						childType = index;
					}
				}

				collectAllocations(node[key], childType, device, groups, depth + 1);
			}
		}
	}

	void
	Renderer::onRegisterToConsole () noexcept
	{
		this->bindCommand("screenshot", "Captures the next presented frame (UI included) and saves it as <unix seconds>.png in the captures directory.", [this] () {
			/* The next presented frame, copied inside that frame (FrameCapture): exactly what reaches the screen. */
			const auto result = this->captureFrames(1, false, std::chrono::seconds{5});

			if ( !result.success || result.files.empty() )
			{
				return Console::CommandResult::error("Screenshot failed: " + result.error);
			}

			std::stringstream message;
			message << "Screenshot saved: " << Base::IO::toU8String(result.files.front());

			/* An IMAGE result: the MCP channel shows it (reduced), the text console prints this message. */
			return Console::CommandResult::image(result.files.front(), "image/png", message.str());
		});

		this->bindCommand("temporalCapture", "DEV: captures N consecutive presented frames as <unix seconds>-<n>.png, plus <unix seconds>.json with the per-frame metadata (jitter, camera, exposure, timing, temporal-discontinuity mark). With triggerFrame and command: runs that console command once triggerFrame frames are captured (an event recorded from before it happens).",
			{
				Console::Parameter{"frameCount", "Number of consecutive frames to capture.", static_cast< int32_t >(FrameCapture::DefaultTemporalFrameCount)}.atLeast(1),
				{"triggerFrame", "Optional, with command: the number of frames captured before the command runs (1 to frameCount - 1)."},
				{"command", "Optional, with triggerFrame: a full console command, quoted (e.g. \"Core.SceneManagerService.CelestialClock.setTimeOfDay(CitySun0, CitySunClock, 0.95)\")."}
			},
			[this] (int32_t requestedFrameCount, std::optional< int32_t > triggerFrame, const std::optional< std::string > & command) {
				/* DEV tool (owner, 2026-09-23): N CONSECUTIVE presented frames, to see shimmer and temporal artefacts on a
				 * still camera. The frames pay one GPU copy each and nothing on the CPU until the last one is done. */
				/* NOTE: At least 1 by the parameter's declared bound, enforced by the console. */
				const auto frameCount = static_cast< uint32_t >(requestedFrameCount);

				/* The trigger (owner decision 2026-11-03): the console is blocked while a capture waits, so an event can
				 * only be recorded from before it happens if the capture itself runs it. */
				if ( triggerFrame.has_value() != command.has_value() )
				{
					return Console::CommandResult::error("temporalCapture(): triggerFrame and command go together.");
				}

				if ( triggerFrame.has_value() && ( *triggerFrame < 1 || std::cmp_greater_equal(*triggerFrame, frameCount) ) )
				{
					return Console::CommandResult::error("temporalCapture(): triggerFrame must lie between 1 and frameCount - 1.");
				}

				auto * console = this->rootConsole();

				if ( command.has_value() && ( command->empty() || console == nullptr ) )
				{
					return Console::CommandResult::error(command->empty() ? "temporalCapture(): the command is empty." : "temporalCapture(): no console to run the command.");
				}

				Console::Outputs triggerOutputs;
				bool triggered = false;
				std::function< void () > trigger;

				if ( command.has_value() )
				{
					trigger = [console, &command, &triggerOutputs, &triggered] () {
						triggered = true;

						static_cast< void >(console->executeCommand(*command, triggerOutputs));
					};
				}

				/* The frames themselves, then one PNG per frame on the thread pool: generous, a slow machine runs at 20 fps. */
				const auto timeout = std::chrono::seconds{10} + std::chrono::milliseconds{500} * frameCount;
				const auto result = this->captureFrames(frameCount, true, std::chrono::duration_cast< std::chrono::milliseconds >(timeout), triggerFrame.has_value() ? static_cast< uint32_t >(*triggerFrame) : 0U, trigger);

				if ( !result.success )
				{
					return Console::CommandResult::error("Temporal capture failed: " + result.error);
				}

				std::stringstream message;
				message << "Temporal capture of " << frameCount << " consecutive frames saved:";

				if ( command.has_value() )
				{
					message << "\n  " << (triggered ? "Ran after frame #" + std::to_string(*triggerFrame - 1) + ": " : "NOT run (the capture ended first): ") << *command;

					for ( const auto & output : triggerOutputs )
					{
						message << "\n    " << output.message();
					}
				}

				for ( const auto & file : result.files )
				{
					message << "\n  " << Base::IO::toU8String(file);
				}

				return Console::CommandResult::success(message.str());
			});

		this->bindCommand("testVideoFrameConverter", "Self-tests the GPU BGRA->I420 converter against the CPU reference (hardware video encode path).", [this] () {
			/* Self-test of the GPU BGRA->I420 converter (hardware video-encode path):
			 * converts a procedural pattern and compares byte-for-byte against the CPU
			 * reference running the same shared BT.709 integer math. */
			VideoFrameConverter converter{this->device(), this->shaderManager()};

			if ( !converter.create(1280U, 720U) )
			{
				return Console::CommandResult::error("Unable to create the video frame converter !");
			}

			uint64_t mismatchedBytes = 0;

			if ( !converter.selfTest(mismatchedBytes) )
			{
				return Console::CommandResult::error("GPU/CPU conversion mismatch (" + std::to_string(mismatchedBytes) + " bytes differ) !");
			}

			return Console::CommandResult::success("GPU BGRA->I420 conversion matches the CPU reference byte-for-byte (1280x720, BT.709 integer path).");
		});

		this->bindCommand("testOceanWaves", "Self-tests the GPU FFT ocean waves (JONSWAP spectrum, 3 cascades of 256²) against a CPU reference FFT of the same spectrum.", [this] () {
			/* Engine item ocean-fft-surface, step 1: the GPU evolution + Stockham FFT + resolve, read back and compared
			 * field by field with a double-precision Cooley-Tukey reference. */
			OceanWaves waves{this->device(), this->shaderManager()};

			if ( !waves.create(OceanWaveParameters{}) )
			{
				return Console::CommandResult::error("Unable to create the ocean wave generator !");
			}

			std::string report;

			if ( !waves.selfTest(3.7F, report) )
			{
				return Console::CommandResult::error("GPU/CPU ocean mismatch: " + report);
			}

			return Console::CommandResult::success("GPU ocean waves match the CPU reference: " + report);
		});

		this->bindCommand("testVideoEncoderH265", "End-to-end hardware H.265 encode self-test: writes an Annex-B .h265 stream in the captures directory.", [this] () {
			/* End-to-end hardware encode self-test: converts the procedural pattern once,
			 * then encodes 90 frames (3 GOPs) through the Vulkan Video session and writes
			 * an Annex-B .h265 elementary stream — decode it with ffprobe/ffplay. */
			if ( !this->device()->videoEncodeH265Enabled() )
			{
				return Console::CommandResult::error("No H.265 hardware encode support on this device.");
			}

			VideoFrameConverter converter{this->device(), this->shaderManager()};

			if ( !converter.create(2880U, 1620U) )
			{
				return Console::CommandResult::error("Unable to create the video frame converter !");
			}

			uint64_t mismatchedBytes = 0;

			if ( !converter.selfTest(mismatchedBytes) )
			{
				return Console::CommandResult::error("The converter self-test failed !");
			}

			Vulkan::VideoEncoderH265 encoder{this->device()};
			Vulkan::VideoEncoderH265::Settings settings{};
			settings.width = 2880;
			settings.height = 1620;
			settings.frameRate = 30;
			settings.averageBitrateKbps = 8000;
			settings.maximumBitrateKbps = 12000;
			settings.idrPeriod = 1; /* TEMP: all-intra bench. */

			if ( !encoder.create(settings) )
			{
				return Console::CommandResult::error("Unable to create the H.265 hardware encoder !");
			}

			const auto captureDirectory = m_primaryServices.fileSystem().userDataDirectory("captures");
			const auto filepath = captureDirectory / "hw-encode-test.h265";

			std::ofstream stream{filepath, std::ios::binary | std::ios::trunc};

			if ( !stream.is_open() )
			{
				std::stringstream message;
				message << "Unable to open " << Base::IO::toU8String(filepath) << " !";

				return Console::CommandResult::error(message.str());
			}

			const auto & header = encoder.headerBytes();
			stream.write(reinterpret_cast< const char * >(header.data()), static_cast< std::streamsize >(header.size()));

			uint64_t totalBytes = header.size();
			uint32_t idrCount = 0;
			std::vector< uint8_t > packet;

			for ( uint32_t frame = 0; frame < 90; frame++ )
			{
				bool wasIDR = false;

				if ( !encoder.encodeFrame(*converter.lumaImage(), *converter.chromaImage(), packet, wasIDR) )
				{
					return Console::CommandResult::error("Encode failed at frame " + std::to_string(frame) + " !");
				}

				stream.write(reinterpret_cast< const char * >(packet.data()), static_cast< std::streamsize >(packet.size()));

				totalBytes += packet.size();

				if ( wasIDR )
				{
					idrCount++;
				}
			}

			std::stringstream message;
			message << "90 frames hardware-encoded (" << totalBytes << " bytes, " << idrCount << " IDR) -> " << Base::IO::toU8String(filepath);

			return Console::CommandResult::success(message.str());
		});

		this->bindCommand("getGPUTimings", "Returns the per-pass GPU timings (timestamp queries), or clears their statistics.",
			{
				{"action", "'reset' clears the accumulated statistics (averages, maxima) instead of reading them."}
			},
			[this] (const std::optional< std::string > & action) {
				if ( action.has_value() && *action != "reset" )
				{
					return Console::CommandResult::error("getGPUTimings(): unknown action '" + *action + "' (only 'reset').");
				}

				if ( m_GPUProfiler == nullptr )
				{
					return Console::CommandResult::warning("The GPU profiler is disabled. Set 'Core/Graphics/GPUProfiler/Enabled' to true and restart.");
				}

				if ( action.has_value() )
				{
					m_GPUProfiler->resetStatistics();

					return Console::CommandResult::success("GPU timing statistics reset.");
				}

				const auto timings = m_GPUProfiler->snapshot();

				if ( timings.empty() )
				{
					return Console::CommandResult::info("No GPU timings harvested yet (needs a few rendered frames).");
				}

				/* Display order = command stream order; the depth column indents nested scopes.
				 * The averages are ~60-frame rolling values (see GPUProfiler::AverageAlpha). */
				std::stringstream table;
				table << "GPU timings (ms):" "\n";
				table << std::fixed << std::setprecision(3);

				for ( const auto & timing : timings )
				{
					table << "  ";

					for ( uint32_t level = 0; level < timing.depth; level++ )
					{
						table << "  ";
					}

					/* The label column shrinks by the indent; a nesting deeper than 20 levels gets no padding, not a wrapped width. */
					table << std::left << std::setw(static_cast< int >(40U - (std::min(timing.depth, 20U) * 2U))) << timing.label
						<< " last " << std::setw(8) << timing.lastMS
						<< " avg " << std::setw(8) << timing.averageMS
						<< " max " << std::setw(8) << timing.maximumMS
						<< " samples " << timing.sampleCount << "\n";
				}

				return Console::CommandResult::info(table.str());
			});

		/* ---- The overflow census (scene-colour pre-exposure, step B1a). ---- */

		this->bindCommand("setOverflowCensus", "Arms or disarms the overflow census: per-frame NaN / Inf / fp16-ceiling texel counts of the scene-radiance images.",
			{
				{"armed", "1 (true) arms the census from the next rendered frame, 0 (false) disarms it."}
			},
			[this] (bool armed) {
				auto * census = m_postProcessor.overflowCensus();

				if ( census == nullptr || !census->available() )
				{
					return Console::CommandResult::error("The overflow census is unavailable: not created yet, or its creation failed (see the log).");
				}

				/* Latched by the render thread at the next rendered frame, like any console switch. */
				census->setArmed(armed);

				if ( armed )
				{
					return Console::CommandResult::success("Overflow census available and ARMED from the next rendered frame (the HDR chain only). Read it with getFrameDiagnostics() or Core.SceneManagerService.PostProcess.getStatus(); testOverflowCensus() must have answered PASS on this machine for a count to mean anything.");
				}

				return Console::CommandResult::success("Overflow census disarmed from the next rendered frame (its last counts and its window are kept).");
			}, Console::CommandHint::Idempotent);

		/* ---- The pre-exposure override (scene-colour pre-exposure, step B1b). ---- */

		this->bindCommand("setPreExposureOverride", "Forces the pre-exposure E_pre (scene colour = nits × E_pre), or gives it back to the camera. The displayed image must not move when only E_pre moves: the invariance test of the pre-exposure.",
			{
				{"value", "The forced E_pre, > 0 (e.g. 0.0625 = 2^-4). 0 gives it back to the camera."}
			},
			[this] (float value) {
				if ( !std::isfinite(value) || value < 0.0F )
				{
					return Console::CommandResult::error("The pre-exposure must be a finite value > 0, or 0 to give it back to the camera.");
				}

				/* Latched by the render thread at its next frame. */
				this->setPreExposureOverride(value);

				if ( value > 0.0F )
				{
					return Console::CommandResult::success("Pre-exposure FORCED from the next rendered frame. Read it back with getFrameDiagnostics() (metering.preExposure) or Core.SceneManagerService.PostProcess.getStatus().");
				}

				return Console::CommandResult::success("Pre-exposure given back to the camera from the next rendered frame.");
			}, Console::CommandHint::Idempotent);

		this->bindCommand("setPerceptualQualityFactorOverride", "Forces the perceptual quality factor of the image (1 = the full quality of the settings, 0 = the picture moves too fast for its details), or gives it back to the motion of the camera. Forced, the captures are drawn with it too: the A/B of every algorithm that reads it.",
			{
				{"value", "The forced factor, from 0 to 1. -1 gives it back to the motion of the camera."}
			},
			[this] (float value) {
				if ( !std::isfinite(value) || value > 1.0F || (value < 0.0F && value != -1.0F) )
				{
					return Console::CommandResult::error("The perceptual quality factor must be from 0 to 1, or -1 to give it back to the motion of the camera.");
				}

				/* Latched by the render thread at its next frame. */
				this->setPerceptualQualityFactorOverride(value);

				if ( value >= 0.0F )
				{
					return Console::CommandResult::success("Perceptual quality factor FORCED from the next rendered frame. Read it back with getFrameDiagnostics() (perceptualQualityFactor).");
				}

				return Console::CommandResult::success("Perceptual quality factor given back to the motion of the camera from the next rendered frame.");
			}, Console::CommandHint::Idempotent);

		this->bindCommand("setPostProcessorEnabled", "Allows or forbids post-processing (the master switch, PostProcessor::enable()). Forbidden, every frame takes the DIRECT swap-chain path: no scene target, no exposure nor tone mapping (a photometric frame clips to white) — a diagnostic of that path, not an A/B of the effects (use PostProcess.bypassSceneEffects for that).",
			{
				{"enabled", "1 (true) allows post-processing (the default), 0 (false) forbids it."}
			},
			[this] (bool enabled) {
				/* Read by the render thread at its next frame. */
				m_postProcessor.enable(enabled);

				return Console::CommandResult::success(enabled ?
					"Post-processing allowed from the next frame (taken when the active scene has effects to run)." :
					"Post-processing forbidden from the next frame: every frame takes the direct swap-chain path.");
			}, Console::CommandHint::Idempotent);

		this->bindCommand("setDeferredPunctualLights", "Switches the deferred resolve of the unshadowed, unprojected point and spot lights on or off (DeferredLightResolve; the settings key Core/Graphics/DeferredPunctualLights/Enabled at launch). Off, every light gets its forward pass per batch again — the A/B of the two paths, same frame, same pose.",
			{
				{"enabled", "1 (true) resolves them deferred (the default), 0 (false) restores the forward passes."}
			},
			[this] (bool enabled) {
				/* Read by the render thread at its next frame: the snapshot is taken per frame. */
				this->enableDeferredPunctualLights(enabled);

				return Console::CommandResult::success(enabled ?
					"Deferred punctual lights ON from the next frame (the GPU profiler shows the 'DeferredLights' scope when a light is resolved)." :
					"Deferred punctual lights OFF from the next frame: every point and spot light is drawn by forward passes.");
			}, Console::CommandHint::Idempotent);

		this->bindCommand("setDeferredDirectionalLights", "Switches the deferred resolve of the directional lights (the sun, its shadow maps included) on or off (DeferredLightResolve; the settings key Core/Graphics/DeferredDirectionalLights/Enabled at launch). Off, each one gets its forward pass per batch again — the A/B of the two paths, same frame, same pose.",
			{
				{"enabled", "1 (true) shades them once per pixel (the default), 0 (false) restores the forward passes."}
			},
			[this] (bool enabled) {
				/* Read by the render thread at its next frame: the snapshot is taken per frame. */
				this->enableDeferredDirectionalLights(enabled);

				return Console::CommandResult::success(enabled ?
					"Deferred directional lights ON from the next frame (getDeferredLightStatistics() counts them, the GPU profiler shows the 'DeferredLights' scope)." :
					"Deferred directional lights OFF from the next frame: every directional light is drawn by forward passes.");
			}, Console::CommandHint::Idempotent);

		this->bindCommand("setShadowMapsEnabled", "Switches the shadow maps of every light on or off, for this run: the setting Core/Graphics/ShadowMapping/Enabled gives the value at launch and is not written. Off, no shadow map is rendered nor sampled, and every light lights without shadow (the ray-traced shadows are not concerned).",
			{
				{"enabled", "1 (true) renders and samples the shadow maps, 0 (false) lights without them."}
			},
			[this] (bool enabled) {
				/* Read by the render thread at its next frame, once for the whole frame. */
				this->enableShadowMaps(enabled);

				return Console::CommandResult::success(enabled ?
					"Shadow maps ON from the next frame." :
					"Shadow maps OFF from the next frame: every light lights without shadow.");
			}, Console::CommandHint::Idempotent);

		this->bindCommand("setRenderToTexturesEnabled", "Switches the renders to textures on or off, for this run (reflection probes, surveillance screens, every render target a scene samples). Off, each one keeps its last picture. On at launch, no setting holds it.",
			{
				{"enabled", "1 (true) updates the render targets, 0 (false) freezes them."}
			},
			[this] (bool enabled) {
				/* Read by the render thread at its next frame, once for the whole frame. */
				this->enableRenderToTextures(enabled);

				return Console::CommandResult::success(enabled ?
					"Renders to textures ON from the next frame." :
					"Renders to textures OFF from the next frame: each render target keeps its last picture.");
			}, Console::CommandHint::Idempotent);

		this->bindCommand("getDeferredLightStatistics", "Returns what the last frame did with the unshadowed, unprojected point and spot lights (DeferredLightResolve): how many were eligible, how many missed the camera frustum and how many were beyond their draw distance (both drawn by nobody), how many the resolve shaded (at most DeferredLightResolve::MaxLights = 1024, the closest to the camera, tile-culled), and how many visible ones beyond that budget were dropped (the farthest, drawn by nobody). Then the directional lights it shaded.", [this] () {
			const auto statistics = m_deferredLightResolve.statistics();

			std::stringstream message;
			message <<
				"Deferred punctual lights (last prepared frame): " << statistics.eligible << " eligible, " <<
				statistics.invisible << " outside the frustum, " <<
				statistics.distant << " beyond their draw distance, " <<
				statistics.resolved << " resolved (max " << DeferredLightResolve::MaxLights << "), " <<
				statistics.dropped << " dropped beyond the budget." <<
				( m_deferredPunctualLightsEnabled.load(std::memory_order_relaxed) ? "" : " Their resolve is switched OFF: these counts are from before." ) <<
				" Directional lights: " << statistics.directional << " resolved" <<
				( m_deferredDirectionalLightsEnabled.load(std::memory_order_relaxed) ? "." : ", their resolve is switched OFF." );

			return Console::CommandResult::success(message.str());
		});

		this->bindCommand("getDeferredLightSelection", "Returns as JSON the lights the deferred resolve shaded in one frame (DeferredLightResolve), in light-buffer order: per light its entity's creation number and name, the component's link ordinal and name, point or spot. The frame is the one prepared after the PREVIOUS call (frameSerial): the first call after a start answers frameSerial 0, call again once a frame has been rendered. Two launches of one scene give the same list: the selection and its order follow the emitters, never the addresses.", [this] () {
			const auto selection = m_deferredLightResolve.requestSelection();

			Json::Value lights{Json::arrayValue};

			for ( const auto & light : selection.lights )
			{
				Json::Value entry{Json::objectValue};
				entry["entityCreationNumber"] = static_cast< Json::UInt64 >(light.entityCreationNumber);
				entry["entity"] = light.entityName;
				entry["linkOrdinal"] = static_cast< Json::UInt >(light.linkOrdinal);
				entry["component"] = light.componentName;
				entry["type"] = light.isSpot ? "spot" : "point";
				lights.append(std::move(entry));
			}

			Json::Value report{Json::objectValue};
			report["frameSerial"] = static_cast< Json::UInt64 >(selection.frameSerial);
			report["visible"] = static_cast< Json::UInt >(selection.visible);
			report["resolved"] = static_cast< Json::UInt >(selection.lights.size());
			report["maxLights"] = static_cast< Json::UInt >(DeferredLightResolve::MaxLights);
			report["resolveEnabled"] = m_deferredPunctualLightsEnabled.load(std::memory_order_relaxed);
			report["lights"] = std::move(lights);

			return Console::CommandResult::json(FastJSON::stringify(report));
		}, Console::CommandHint::ReadOnly);

		this->bindCommand("setDeferredLightTileCulling", "Switches the tile culling of the deferred resolve on or off (DeferredLightResolve, 16 x 16 tiles). Off, every tile holds every resolved light: the per-pixel loop of before. The exactness A/B — both frames must be bit-identical, only the DeferredLights time differs.",
			{
				{"enabled", "1 (true) culls per tile (the default), 0 (false) gives every tile every light."}
			},
			[this] (bool enabled) {
				m_deferredLightResolve.enableTileCulling(enabled);

				return Console::CommandResult::success(enabled ?
					"Deferred light tile culling ON from the next frame." :
					"Deferred light tile culling OFF from the next frame: every tile holds every resolved light.");
			}, Console::CommandHint::Idempotent);

		this->bindCommand("resetOverflowCensus", "Opens a new statistics window of the overflow census (maxima, frames with an overflow), from the next rendered frame.", [this] () {
			auto * census = m_postProcessor.overflowCensus();

			if ( census == nullptr || !census->available() )
			{
				return Console::CommandResult::error("The overflow census is unavailable: not created yet, or its creation failed (see the log).");
			}

			const auto startsAfter = census->resetWindow();

			std::stringstream message;
			message <<
				"Overflow census window reset: it holds the frames rendered after frame " << startsAfter << "." <<
				( census->armed() ? "" : " The census is disarmed: nothing is counted until setOverflowCensus(1)." );

			return Console::CommandResult::success(message.str());
		});

		this->bindCommand("testOverflowCensus", "Positive control of the overflow census: counts a 16x16 image of raw half bit patterns in the next frame (blocks at most 3 s) and answers PASS or FAIL with the expected and measured tuples.", [this] () {
			auto * census = m_postProcessor.overflowCensus();

			if ( census == nullptr || !census->available() )
			{
				return Console::CommandResult::error("FAIL: the overflow census is unavailable (not created yet, or its creation failed: see the log).");
			}

			/* Blocks this (main) thread until a frame counted the self-test image: the render thread produces it. */
			const auto result = census->runSelfTest(std::chrono::seconds{3});

			if ( !result.ran )
			{
				return Console::CommandResult::error("FAIL: no frame counted the self-test image within 3 s. A scene must be rendering through the HDR post-process chain (the census counts nothing else).");
			}

			const auto & measured = result.measured;

			std::stringstream message;
			message << std::setprecision(9);

			if ( result.passed )
			{
				message << "PASS (frame " << result.frameSerial << "): tested " << measured.tested << ", NaN " << measured.nanTexels << ", Inf " << measured.infTexels << ", ceiling " << measured.ceilingTexels << ", peak " << measured.peakFinite << ". The census sees every class on this machine.";

				return Console::CommandResult::success(message.str());
			}

			message <<
				"FAIL (frame " << result.frameSerial << "): expected tested " << OverflowCensus::SelfTestExpectedTested << ", NaN " << OverflowCensus::SelfTestExpectedNaN << ", Inf " << OverflowCensus::SelfTestExpectedInf << ", ceiling " << OverflowCensus::SelfTestExpectedCeiling << ", peak 65472; "
				"measured tested " << measured.tested << ", NaN " << measured.nanTexels << ", Inf " << measured.infTexels << ", ceiling " << measured.ceilingTexels << ", peak " << measured.peakFinite << ". "
				"The census is BLIND on this machine: take no baseline here.";

			return Console::CommandResult::error(message.str());
		});

		this->bindCommand("getFrameDiagnostics", "Returns the diagnostics of the last rendered frame as JSON: the perceptual quality factor (speed of the picture in screen heights per second, level from 0 to 1, forced or not), the tone mapper metering and the overflow census (last counted frame, statistics window, self-test).", [this] () {
			const auto diagnostics = this->frameDiagnostics();

			/* JSON has no NaN nor infinity: a non-finite float is written as null (Console/JSONNumber.hpp). */
			const auto number = [] (float value) {
				return Console::jsonNumber(value);
			};

			/* The names are engine identifiers; escape what JSON requires anyway. */
			const auto name = [] (const OverflowCensusChannelName & value) {
				std::string text{"\""};

				for ( const char character : std::string_view{value.data()} )
				{
					if ( character == '"' || character == '\\' )
					{
						text += '\\';
					}

					text += character;
				}

				return text + "\"";
			};

			const auto boolean = [] (bool value) {
				return value ? "true" : "false";
			};

			const auto & metering = diagnostics.metering;
			const auto & census = diagnostics.census;
			const auto & latest = census.latest;
			const auto & window = census.window;
			const auto & selfTest = census.selfTest;

			std::stringstream json;

			json << R"({"renderedFrame":)" << diagnostics.renderedFrame << ",";

			json << R"("perceptualQualityFactor":{"speed":)" << number(diagnostics.viewSpeed) << R"(,"level":)" << number(diagnostics.perceptualQualityFactor) << R"(,"forced":)" << boolean(diagnostics.perceptualQualityFactorForced) << "},";

			json << R"("metering":{)" <<
				R"("toneMapper":)" << boolean(metering.toneMapper) << "," <<
				R"("auto":)" << boolean(metering.autoExposure) << "," <<
				R"("meteredLuminance":)" << number(metering.meteredLuminance) << "," <<
				R"("meteredSensitivity":)" << number(metering.meteredSensitivity) << "," <<
				R"("meteredShutterSpeed":)" << number(metering.meteredShutterSpeed) << "," <<
				R"("rejected":)" << metering.rejectedCount << "," <<
				R"("preExposure":)" << number(metering.preExposure) << "," <<
				R"("preExposureOverridden":)" << boolean(metering.preExposureOverridden) << "},";

			json << R"("census":{)" <<
				R"("available":)" << boolean(census.available) << "," <<
				R"("armed":)" << boolean(census.armed) << "," <<
				R"("valid":)" << boolean(latest.valid) << "," <<
				R"("frame":)" << latest.frameSerial << "," <<
				R"("toneMapped":)" << boolean(latest.toneMapped) << "," <<
				R"("channels":[)";

			for ( uint32_t index = 0; index < latest.channelCount; ++index )
			{
				const auto & channel = latest.channels[index];

				json << ( index > 0 ? "," : "" ) << "{" <<
					R"("name":)" << name(channel.name) << "," <<
					R"("tested":)" << channel.tested << "," <<
					R"("expected":)" << channel.expectedTexels << "," <<
					R"("nan":)" << channel.nanTexels << "," <<
					R"("inf":)" << channel.infTexels << "," <<
					R"("ceiling":)" << channel.ceilingTexels << "," <<
					R"("overflow":)" << (static_cast< uint64_t >(channel.nanTexels) + channel.infTexels + channel.ceilingTexels) << "," <<
					R"("peakFinite":)" << number(channel.peakFinite) << "," <<
					R"("invalid":)" << boolean(channel.invalid) << "}";
			}

			json << "]," << R"("window":{)" <<
				R"("startsAfterFrame":)" << window.startsAfterFrame << "," <<
				R"("firstFrame":)" << window.firstFrame << "," <<
				R"("lastFrame":)" << window.lastFrame << "," <<
				R"("frames":)" << window.framesCounted << "," <<
				R"("framesWithOverflow":)" << window.framesWithOverflow << "," <<
				R"("staleSlots":)" << window.staleSlots << "," <<
				R"("channels":[)";

			for ( uint32_t index = 0; index < window.channelCount; ++index )
			{
				const auto & entry = window.channels[index];

				json << ( index > 0 ? "," : "" ) << "{" <<
					R"("name":)" << name(entry.name) << "," <<
					R"("framesCounted":)" << entry.framesCounted << "," <<
					R"("framesOverflowing":)" << entry.framesOverflowing << "," <<
					R"("maxOverflow":)" << entry.maxOverflow << "," <<
					R"("maxOverflowFrame":)" << entry.maxOverflowFrame << "," <<
					R"("maxPeakFinite":)" << number(entry.maxPeakFinite) << "}";
			}

			json << "]}," << R"("selfTest":{)" <<
				R"("ran":)" << boolean(selfTest.ran) << "," <<
				R"("passed":)" << boolean(selfTest.passed) << "," <<
				R"("frame":)" << selfTest.frameSerial << "," <<
				R"("tested":)" << selfTest.measured.tested << "," <<
				R"("nan":)" << selfTest.measured.nanTexels << "," <<
				R"("inf":)" << selfTest.measured.infTexels << "," <<
				R"("ceiling":)" << selfTest.measured.ceilingTexels << "," <<
				R"("peakFinite":)" << number(selfTest.measured.peakFinite) << "}}}";

			return Console::CommandResult::json(json.str());
		}, Console::CommandHint::ReadOnly);

		this->bindCommand("triggerRenderDocCapture", "Triggers a RenderDoc frame capture (requires launch under renderdoccmd).",
			{
				{"frameCount", "Number of consecutive frames to capture (1 to 100): capturing past the first frame catches per-frame / state-tracking bugs.", 1}
			},
			[this] (int32_t requestedFrameCount) {
				/* NOTE: Owner ruling (2026-10-01): longer than 100 frames is not a debugging session. */
				constexpr int32_t MaxFrameCount{100};

				if ( requestedFrameCount < 1 || requestedFrameCount > MaxFrameCount )
				{
					return Console::CommandResult::error("triggerRenderDocCapture(): frameCount must be from 1 to " + std::to_string(MaxFrameCount) + ".");
				}

				auto & renderDoc = m_vulkanInstance.renderDocCapture();

				/* cppcheck-suppress knownConditionTrueFalse ; true only in a build without RenderDoc support (the stub). */
				if ( !renderDoc.isAvailable() )
				{
					return Console::CommandResult::error("RenderDoc is not available (launch the app under renderdoccmd to inject it).");
				}

				/* Define WHERE captures are written. RenderDoc is never told otherwise, so without this
				 * the .rdc lands in an undefined default and the autonomous capture workflow produces
				 * nothing findable. Point it at the user-data RenderDoc directory. */
				auto captureDirectory = m_primaryServices.fileSystem().userDataDirectory("RenderDoc");

				if ( IO::writable(captureDirectory) )
				{
					renderDoc.setCaptureFilePath(Base::IO::toU8String(captureDirectory.append("capture")));
				}

				const auto frameCount = static_cast< uint32_t >(requestedFrameCount);

				if ( frameCount > 1U )
				{
					renderDoc.triggerMultiFrameCapture(frameCount);

					return Console::CommandResult::success("RenderDoc: " + std::to_string(frameCount) + " consecutive frame captures triggered.");
				}

				renderDoc.triggerCapture();

				return Console::CommandResult::success("RenderDoc: frame capture triggered (captured on the next present).");
			});

		this->bindCommand("retryFailedPrograms", "Forgets the shader programs whose generation failed (a failed program is otherwise refused without a new attempt): each one is generated again at its next request, and an instance refused for a render target is prepared for it again. An instance marked broken (a structural failure) stays so.", [this] () {
			const auto count = this->retryFailedPrograms();

			if ( count == 0 )
			{
				return Console::CommandResult::success("No shader program is remembered as failed.");
			}

			return Console::CommandResult::success(std::to_string(count) + " failed shader program(s) forgotten: each one is generated again at its next request.");
		});

		this->bindCommand("reloadShaderSources", "Reads again every shader file in use (the 'Shaders' data store) with what it includes, whatever the setting Core/Graphics/Shader/EnableHotReload. A file that cannot be used is named, with the line and the reason, and its previous version is kept.", [this] () {
			const auto report = m_shaderManager.sourceWatcher().reloadAll();

			std::string answer = std::to_string(report.sourceCount) + " shader source(s) read, " + std::to_string(report.updatedCount) + " changed, " + std::to_string(report.errors.size()) + " refused.";

			for ( const auto & error : report.errors )
			{
				answer += "\n" + error;
			}

			return report.errors.empty() ? Console::CommandResult::success(answer) : Console::CommandResult::error(answer);
		});

		this->bindCommand("listShaderMaterials", "Lists the loaded materials written in GLSL as JSON, each with its parameters: name, type, current value, default value and limits. setShaderMaterialParameter() changes one.", [this] () {
			Json::Value materials{Json::arrayValue};

			if ( const auto * container = m_resourcesManager.container< Material::ShaderResource >(); container != nullptr )
			{
				for ( const auto & material : container->resourcesSnapshot() )
				{
					if ( material != nullptr && material->isLoaded() )
					{
						materials.append(shaderMaterialState(*material));
					}
				}
			}

			return Console::CommandResult::json(FastJSON::stringify(materials));
		}, Console::CommandHint::ReadOnly);

		this->bindCommand("getStandardMaterialState", "Returns what a loaded standard material holds once read, as JSON: its flag word, blending mode, density, the choices of its reading, every component (a texture: sampler, resource name, set of coordinates, scale, offset, rotation, source channel, alpha) and the words of its block as 32-bit patterns. A description to compare two readings, not a file format. Never loads a material.",
			{
				{"material", "The name of the material, as its store names it (Core.ResourcesManagerService.loadResource() loads one)."}
			},
			[this] (const std::string & materialName) {
				const auto * container = m_resourcesManager.container< Material::StandardResource >();

				if ( container != nullptr )
				{
					for ( const auto & material : container->resourcesSnapshot() )
					{
						if ( material != nullptr && material->isLoaded() && material->name() == materialName )
						{
							return Console::CommandResult::json(FastJSON::stringify(material->readState()));
						}
					}
				}

				return Console::CommandResult::error("No loaded standard material is named '" + materialName + "'.");
			}, Console::CommandHint::ReadOnly);

		this->bindCommand("getLayeredMaterialLayersAt", "Returns where the layers of a loaded layered material lie at a point of a surface, as JSON, computed in C++ by the rules the fragment program runs: the slope read, then per layer the name of its material, its mask (what its rule gives, 0 to 1) and its share (what it shows once the layers above are laid, the heights of the textures taken as neutral; the shares sum to 1), the layer which shows most, and 'wetness', how wet the rule of the material's wetness makes the point (0 to 1; 0 for a material without one). No texture is read: across the border between two layers the picture may differ, over the width of the blend.",
			{
				{"material", "The name of the layered material, as its store names it (Core.ResourcesManagerService.loadResource() loads one)."},
				{"x", "The world X of the point, in metres."},
				{"y", "The world Y of the point, in metres: its altitude."},
				{"z", "The world Z of the point, in metres."},
				{"normalX", "The X of the world normal of the surface at the point (any length)."},
				{"normalY", "The Y of the normal: 1 with X and Z at 0 for flat ground."},
				{"normalZ", "The Z of the normal."},
				{"waterLevel", "The level at rest of the sea the point is measured above, the world Y in metres (Core.SceneManagerService.getSea() gives the one of the active scene). Omitted: no sea, a term 'HeightAboveWater' gives 0."},
				{"waveHeight", "The root-mean-square height of the waves of that sea at the point, in metres: what a 'HeightAboveWater' term of a wetness counts with its 'Waves'. Omitted: 0, a sea at rest."}
			},
			[this] (const std::string & materialName, float positionX, float positionY, float positionZ, float normalX, float normalY, float normalZ, std::optional< float > waterLevel, std::optional< float > waveHeight) {
				const Math::Vector< 3, float > position{positionX, positionY, positionZ};
				const auto normalLength = Math::Vector< 3, float >{normalX, normalY, normalZ}.length();

				if ( !std::isfinite(positionX) || !std::isfinite(positionY) || !std::isfinite(positionZ) || !std::isfinite(normalLength) || normalLength <= 0.0F )
				{
					return Console::CommandResult::error("The point is three finite numbers and the normal a finite vector which is not zero.");
				}

				if ( waterLevel.has_value() && !std::isfinite(*waterLevel) )
				{
					return Console::CommandResult::error("The level of the water is a finite number, or is not given.");
				}

				if ( waveHeight.has_value() && ( !std::isfinite(*waveHeight) || *waveHeight < 0.0F ) )
				{
					return Console::CommandResult::error("The height of the waves is a finite number, 0 or more, or is not given.");
				}

				const Math::Vector< 3, float > normal{normalX, normalY, normalZ};
				/* JSON has no number for what is not one. */
				const auto number = [] (float value) {
					return std::isfinite(value) ? Json::Value{static_cast< double >(value)} : Json::Value{};
				};

				const auto * container = m_resourcesManager.container< Material::LayeredResource >();

				if ( container != nullptr )
				{
					for ( const auto & material : container->resourcesSnapshot() )
					{
						if ( material == nullptr || !material->isLoaded() || material->name() != materialName )
						{
							continue;
						}

						const auto weights = material->rules().weights({.position = position, .normal = normal, .waterLevel = waterLevel, .waveHeight = waveHeight.value_or(0.0F)});

						Json::Value layers{Json::arrayValue};

						for ( size_t layer = 0; layer < weights.shares.size(); ++layer )
						{
							Json::Value entry{Json::objectValue};
							entry["layer"] = static_cast< Json::UInt >(layer);
							entry["material"] = material->layerMaterialName(layer);
							entry["mask"] = number(weights.masks[layer]);
							entry["share"] = number(weights.shares[layer]);

							layers.append(entry);
						}

						Json::Value answer{Json::objectValue};
						answer["material"] = materialName;
						answer["slope"] = number(weights.slope);
						answer["dominant"] = static_cast< Json::UInt >(weights.dominant);
						answer["wetness"] = number(weights.wetness);
						answer["layers"] = layers;

						return Console::CommandResult::json(FastJSON::stringify(answer));
					}
				}

				return Console::CommandResult::error("No loaded layered material is named '" + materialName + "'.");
			}, Console::CommandHint::ReadOnly);

		this->bindCommand("listLayeredMaterialNumbers", R"(Lists the numbers of the definition of a loaded layered material as JSON: for each one its path (the keys and the ranks of the definition down to it, joined by '/': "BlendDepth", "Layers/1/Repeat", "Layers/2/Rule/0/Max"), its value now and the value its file gave. setLayeredMaterialNumber() changes one. Not listed: 'SliceSize' and the 'Mask' of a layer, read once when the material is created. The limits of a number are those of the reader of the file: a refused change answers them.)",
			{
				{"material", "The name of the layered material, as its store names it (Core.ResourcesManagerService.loadResource() loads one)."}
			},
			[this] (const std::string & materialName) {
				const auto material = findLayeredMaterial(m_resourcesManager, materialName);

				if ( material == nullptr )
				{
					return Console::CommandResult::error(noLayeredMaterial(m_resourcesManager, materialName));
				}

				Json::Value numbers{Json::arrayValue};

				for ( const auto & number : material->numbers() )
				{
					numbers.append(layeredMaterialNumber(number));
				}

				Json::Value answer{Json::objectValue};
				answer["material"] = materialName;
				answer["numbers"] = std::move(numbers);

				return Console::CommandResult::json(layeredMaterialText(answer));
			}, Console::CommandHint::ReadOnly);

		this->bindCommand("setLayeredMaterialNumber", "Changes one number of the definition of a loaded layered material, for everything drawn with it and for this run: its file is not touched, nothing is compiled. The definition with that number is read again by what reads the file (the same limits), then the fragment programs, the rays and the rules computed in C++ (getLayeredMaterialLayersAt(), Core.SceneManagerService.getGroundLevel()) take it together, from the next frames. Refused with its reason, nothing changed: a path which names no number, a value the reader refuses, a value which changes the generated program and not its numbers alone (a relief, a far scale, a variation or a sheet of water which appears or disappears; a noise several terms share, changed through one of them), a relief deeper than the deepest one the file gave, a number nothing reads. Answers the number: its path, its value now, the value of the file. getLayeredMaterialDefinition() gives the definition to copy into the file.",
			{
				{"material", "The name of the layered material (a wrong name answers the loaded ones)."},
				{"path", "Where the number is in the definition, as listLayeredMaterialNumbers() gives it: \"Layers/1/Repeat\"."},
				{"value", "The number. Where the definition holds an integer (a count of octaves, a seed), a whole value stays an integer."}
			},
			[this] (const std::string & materialName, const std::string & path, float value) {
				const auto material = findLayeredMaterial(m_resourcesManager, materialName);

				if ( material == nullptr )
				{
					return Console::CommandResult::error(noLayeredMaterial(m_resourcesManager, materialName));
				}

				if ( const auto why = material->setNumber(path, value); !why.empty() )
				{
					return Console::CommandResult::error("The layered material '" + materialName + "' keeps its '" + path + "': " + why + ".");
				}

				for ( const auto & number : material->numbers() )
				{
					if ( number.path == path )
					{
						auto answer = layeredMaterialNumber(number);
						answer["material"] = materialName;

						return Console::CommandResult::json(layeredMaterialText(answer));
					}
				}

				/* NOTE: Changed, and not listed: beyond the most numbers a list holds. */
				return Console::CommandResult::success("The '" + path + "' of the layered material '" + materialName + "' is changed.");
			}, Console::CommandHint::Idempotent);

		this->bindCommand("getLayeredMaterialDefinition", "Returns the definition of a loaded layered material as it is now, as JSON: what its file would hold with the numbers setLayeredMaterialNumber() changed. To keep a tuning, copy it into the file of the material in its store: the engine never writes there. A real number is written with nine significant digits at most, which give its float back.",
			{
				{"material", "The name of the layered material (a wrong name answers the loaded ones)."}
			},
			[this] (const std::string & materialName) {
				const auto material = findLayeredMaterial(m_resourcesManager, materialName);

				if ( material == nullptr )
				{
					return Console::CommandResult::error(noLayeredMaterial(m_resourcesManager, materialName));
				}

				const auto definition = material->definition();

				if ( !definition.isObject() )
				{
					return Console::CommandResult::error("The layered material '" + materialName + "' has no definition: it was not read from a file.");
				}

				return Console::CommandResult::json(layeredMaterialText(definition));
			}, Console::CommandHint::ReadOnly);
		this->bindCommand("setShaderMaterialParameter", "Changes a parameter of a loaded material written in GLSL, for everything drawn with that material and for this run: its file is not touched, nothing is compiled. The value is brought within the limits of the parameter; the answer gives the values kept.",
			{
				{"material", "The name of the material (listShaderMaterials() gives them)."},
				{"parameter", "The name of the parameter, as the material file writes it."},
				{"value", "The value, as the material file writes it: 0.5, true, or between quotes \"[1, 0.5, 0.2, 1]\" for a colour (four numbers) or a vector (as many numbers as it has components)."}
			},
			[this] (const std::string & materialName, const std::string & parameterName, const std::string & text) {
				const auto material = findShaderMaterial(m_resourcesManager, materialName);

				if ( material == nullptr )
				{
					return Console::CommandResult::error("No loaded material written in GLSL is named '" + materialName + "' (listShaderMaterials() gives them).");
				}

				const auto current = material->parameter(parameterName);

				if ( !current )
				{
					return Console::CommandResult::error("The material '" + materialName + "' has no parameter '" + parameterName + "'.");
				}

				/* NOTE: A document's root is an object or an array: the value is read as the one element of an array. */
				const auto document = FastJSON::getRootFromString("[" + text + "]", 3, true);
				const auto value = document && document->isArray() && document->size() == 1 ? ShaderParameterList::readValue((*document)[0], current->type()) : std::nullopt;

				if ( !value || !material->setParameter(parameterName, *value) )
				{
					return Console::CommandResult::error("'" + text + "' is no value for the parameter '" + parameterName + "' of the material '" + materialName + "': it takes a finite " + to_cstring(current->type()) + ", written like " + FastJSON::stringify(toJSON(*current)) + ".");
				}

				return Console::CommandResult::json(FastJSON::stringify(shaderMaterialState(*material)));
			}, Console::CommandHint::Idempotent);

		this->bindCommand("getStatus", "Returns renderer statistics (FPS, frame time, resolution), then whether the shadow maps and the renders to textures are on.", [this] () {
			const auto & stats = this->statistics();

			std::stringstream status;
			status << "Renderer status:" "\n";
			status << "  FPS: " << stats.executionsPerSecond() << " (avg: " << stats.averageExecutionsPerSecond() << ")" "\n";
			status << "  Frame time: " << stats.duration() << " ms (avg: " << stats.averageDuration() << " ms)" "\n";
			status << "  Frames in flight: " << this->framesInFlight() << "\n";

			if ( m_swapChain != nullptr )
			{
				const auto extent = m_swapChain->extent();
				status << "  Resolution: " << extent.width << "x" << extent.height << "\n";
			}

			status << "  Shadow maps: " << ( this->isShadowMapsEnabled() ? "on" : "off" ) << "\n";
			status << "  Renders to textures: " << ( this->isRenderToTexturesEnabled() ? "on" : "off" ) << "\n";

			return Console::CommandResult::info(status.str());
		}, Console::CommandHint::ReadOnly);

		this->bindCommand("getGPUMemory", "Returns the GPU memory as JSON: each heap's budget and usage (VK_EXT_memory_budget), the allocations grouped by heap, kind (buffer / image) and usage flags, largest first (at most 'top' groups), then per memory family (what the memory is for) the live allocations and the movement since start: created, destroyed, uploaded through staging, written directly by the CPU into a mapping.",
			{
				{"top", "How many groups to return (default 20)."}
			},
			[this] (std::optional< int > top) {
				if ( m_device == nullptr )
				{
					return Console::CommandResult::error("No device.");
				}

				Json::Value heaps{Json::arrayValue};

				for ( const auto & heap : m_device->memoryBudgets() )
				{
					Json::Value entry{Json::objectValue};
					entry["heap"] = heap.heapIndex;
					entry["deviceLocal"] = heap.deviceLocal;
					entry["sizeMiB"] = static_cast< double >(heap.size) / 1048576.0;
					entry["budgetMiB"] = static_cast< double >(heap.budget) / 1048576.0;
					entry["usageMiB"] = static_cast< double >(heap.usage) / 1048576.0;
					entry["allocatedMiB"] = static_cast< double >(heap.allocationBytes) / 1048576.0;
					entry["reservedMiB"] = static_cast< double >(heap.blockBytes) / 1048576.0;
					entry["atBudget"] = static_cast< double >(heap.usage) >= 0.98 * static_cast< double >(heap.budget);

					heaps.append(std::move(entry));
				}

				const auto limit = static_cast< size_t >(std::clamp(top.value_or(20), 1, 1000));

				Json::Value families{Json::arrayValue};
				size_t familyIndex = 0;

				for ( const auto & family : m_device->memoryLedger().snapshot() )
				{
					const auto memoryFamily = static_cast< Vulkan::MemoryFamily >(familyIndex);

					++familyIndex;

					if ( family.createdCount == 0 && family.uploadCount == 0 && family.hostWriteCount == 0 )
					{
						continue;
					}

					Json::Value entry{Json::objectValue};
					entry["family"] = Vulkan::to_cstring(memoryFamily);
					entry["liveCount"] = static_cast< Json::UInt64 >(family.liveCount());
					entry["liveMiB"] = static_cast< double >(family.liveBytes()) / 1048576.0;
					entry["createdCount"] = static_cast< Json::UInt64 >(family.createdCount);
					entry["createdMiB"] = static_cast< double >(family.createdBytes) / 1048576.0;
					entry["destroyedCount"] = static_cast< Json::UInt64 >(family.destroyedCount);
					entry["destroyedMiB"] = static_cast< double >(family.destroyedBytes) / 1048576.0;
					entry["uploadCount"] = static_cast< Json::UInt64 >(family.uploadCount);
					entry["uploadMiB"] = static_cast< double >(family.uploadBytes) / 1048576.0;
					entry["hostWriteCount"] = static_cast< Json::UInt64 >(family.hostWriteCount);
					entry["hostWriteMiB"] = static_cast< double >(family.hostWriteBytes) / 1048576.0;

					families.append(std::move(entry));
				}

				Json::Value report{Json::objectValue};
				report["heaps"] = std::move(heaps);
				report["groups"] = this->gpuAllocationGroups(limit);
				report["families"] = std::move(families);

				return Console::CommandResult::json(FastJSON::stringify(report));
			}, Console::CommandHint::ReadOnly);

		this->bindCommand("getTextureMemory", "Returns the device memory of the loaded textures as JSON (largest first, at most 'top'), and per loaded material its texture components, distinct textures, bindings and the memory of its distinct images (largest first, at most 'top'). The totals cover everything.",
			{
				{"top", "How many textures and materials to list (default 20)."}
			},
			[this] (std::optional< int > top) {
				if ( m_device == nullptr )
				{
					return Console::CommandResult::error("No device.");
				}

				const auto limit = static_cast< size_t >(std::clamp(top.value_or(20), 1, 10000));

				return Console::CommandResult::json(FastJSON::stringify(this->textureMemoryReport(limit)));
			}, Console::CommandHint::ReadOnly);

		this->bindCommand("writeGPUMemoryReport", "Writes VMA's detailed statistics (every block and allocation) as JSON into the captures directory and answers its path.", [this] () {
			if ( m_device == nullptr )
			{
				return Console::CommandResult::error("No device.");
			}

			const auto json = m_device->memoryDetailedStatisticsJSON();

			if ( json.empty() )
			{
				return Console::CommandResult::error("No memory allocator.");
			}

			const auto seconds = std::chrono::duration_cast< std::chrono::seconds >(std::chrono::system_clock::now().time_since_epoch()).count();
			const auto filepath = m_primaryServices.fileSystem().userDataDirectory("captures") / Base::IO::u8path("gpu-memory-" + std::to_string(seconds) + ".json");

			if ( !IO::filePutContents(filepath, json, false, true) )
			{
				return Console::CommandResult::error("Unable to write " + IO::toU8String(filepath) + " !");
			}

			return Console::CommandResult::success(IO::toU8String(filepath));
		}, Console::CommandHint::ReadOnly);

		this->bindCommand("getMDIStats", "Returns the multi-draw indirect statistics of the last frame as JSON (indirect calls, objects drawn by them, objects drawn one by one, objects refused by a full indirect buffer, the buffer's capacity, the share of objects drawn indirectly in %).", [this] () {
			std::stringstream json;

			if ( !m_MDIEnabled || m_MDIBatchBuilder == nullptr )
			{
				json << R"({"enabled":false,"reason":)"
					<< ( m_device == nullptr ? R"("no device")" : R"("setting disabled or hardware unsupported")" )
					<< "}";

				return Console::CommandResult::json(json.str());
			}

			const auto statistics = m_MDIBatchBuilder->lastFrameStatistics();
			const auto total = static_cast< uint64_t >(statistics.indirectDraws) + statistics.individualDraws;
			const double indirectRatio = total > 0 ? 100.0 * static_cast< double >(statistics.indirectDraws) / static_cast< double >(total) : 0.0;

			json << R"({"enabled":true,)"
				<< R"("ready":)" << ( m_MDIBatchBuilder->isReady() ? "true" : "false" ) << ","
				<< R"("indirectCalls":)" << statistics.indirectCalls << ","
				<< R"("indirectDraws":)" << statistics.indirectDraws << ","
				<< R"("individualDraws":)" << statistics.individualDraws << ","
				<< R"("refusedDraws":)" << statistics.refusedDraws << ","
				<< R"("commandCapacity":)" << statistics.commandCapacity << ","
				<< R"("totalDraws":)" << total << ","
				<< R"("indirectRatio":)" << std::fixed << std::setprecision(2) << indirectRatio
				<< "}";

			return Console::CommandResult::json(json.str());
		}, Console::CommandHint::ReadOnly);
	}

	Json::Value
	Renderer::gpuAllocationGroups (size_t top) const noexcept
	{
		Json::Value list{Json::arrayValue};

		if ( m_device == nullptr )
		{
			return list;
		}

		std::map< std::tuple< uint32_t, std::string, std::string >, AllocationGroup > groups;

		if ( const auto statistics = FastJSON::getRootFromString(m_device->memoryDetailedStatisticsJSON(), 32, true); statistics )
		{
			collectAllocations(*statistics, std::nullopt, *m_device, groups, 0);
		}

		std::vector< std::pair< std::tuple< uint32_t, std::string, std::string >, AllocationGroup > > sorted{groups.begin(), groups.end()};

		std::ranges::sort(sorted, std::ranges::greater{}, [] (const auto & entry) {
			return entry.second.bytes;
		});

		for ( size_t index = 0; index < sorted.size() && index < top; ++index )
		{
			const auto & [key, group] = sorted[index];

			Json::Value entry{Json::objectValue};
			entry["heap"] = std::get< 0 >(key);
			entry["kind"] = std::get< 1 >(key);
			entry["usage"] = std::get< 2 >(key);
			entry["count"] = static_cast< Json::UInt64 >(group.count);
			entry["MiB"] = static_cast< double >(group.bytes) / 1048576.0;
			entry["largestMiB"] = static_cast< double >(group.largest) / 1048576.0;

			list.append(std::move(entry));
		}

		return list;
	}

	Json::Value
	Renderer::textureMemoryReport (size_t top) const noexcept
	{
		Json::Value report{Json::objectValue};

		reportTextures(m_resourcesManager, top, report);
		reportMaterials(m_resourcesManager, top, report);

		return report;
	}
}
