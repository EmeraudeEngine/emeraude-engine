/*
 * src/Saphir/ShaderManager.cpp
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

#include "ShaderManager.hpp"

/* Project configuration. */
#include "emeraude_config.hpp"
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <algorithm>
#include <atomic>
#include <charconv>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

/* Third-party inclusions. */
#include <glslang/Include/ResourceLimits.h>
#include <glslang/MachineIndependent/Versions.h>
#include <glslang/Public/ShaderLang.h>
#include <glslang/SPIRV/GlslangToSpv.h>
#include <glslang/SPIRV/Logger.h>

/* Local inclusions. */
#include "AbstractShader.hpp"
#include "Any.hpp"
#include "Arguments.hpp"
#include "BlobTrait.hpp"
#include "FaultInjection.hpp"
#include "FileSystem.hpp"
#include "IO/IO.hpp"
#include "Mutex.hpp"
#include "PrimaryServices.hpp"
#include "Program.hpp"
#include "Saphir/ShaderSourceWatcher.hpp"
#include "Saphir/Types.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "SourceCodeParser.hpp"
#include "SourceIncludeResolver.hpp"
#include "String.hpp"
#include "TokenFormatter.hpp"
#include "Tracer.hpp"
#include "Vulkan/ShaderModule.hpp"

namespace EmEn::Saphir
{
	using namespace Base;
	using namespace Vulkan;

	/**
	 * @brief The GLSLang compilation context, kept out of ShaderManager.hpp so that
	 * <glslang/Public/ShaderLang.h> does not leak into every consumer of the manager.
	 */
	struct ShaderManager::GLSLangContext
	{
		TBuiltInResource builtInResource{};
		/* No source handed to glslang ever carries an #include directive: Saphir generates its GLSL, and a supplied file
		 * is assembled with its includes before it gets here (Base::SourceIncludeResolver, owner decision 2026-12-23).
		 * glslang still requires an Includer for preprocess()/parse(): its own no-op one FAILS an include, which is what
		 * we want if a directive ever appears by accident. */
		glslang::TShader::ForbidIncluder includer;
		EProfile profile{ECoreProfile}; // ENoProfile
		int defaultVersion{100};
		EShMessages messageFilter{static_cast< EShMessages >(EShMsgDefault | EShMsgSpvRules | EShMsgVulkanRules | EShMsgDebugInfo)};
		bool forceDefaultVersionAndProfile{false};
		bool forwardCompatible{false};
	};

	ShaderManager::ShaderManager (PrimaryServices & primaryServices) noexcept
		: ServiceInterface{ClassId},
		m_primaryServices{primaryServices},
		m_glslang{std::make_unique< GLSLangContext >()}
	{

	}

	ShaderManager::~ShaderManager () = default;

	void
	ShaderManager::setTargetAPIVersion (uint32_t apiVersion) noexcept
	{
		const auto version = VK_MAKE_API_VERSION(0, VK_API_VERSION_MAJOR(apiVersion), VK_API_VERSION_MINOR(apiVersion), 0);

		if constexpr ( IsMacOS )
		{
			/* NOTE: MoltenVK translates SPIR-V up to 1.5 (Vulkan 1.2) reliably: never above it there. */
			m_targetAPIVersion = std::min(version, VK_API_VERSION_1_2);
		}
		else
		{
			m_targetAPIVersion = version;
		}
	}

	namespace
	{
	/**
	 * @brief Converts a Saphir shader type to its GLSLang counterpart.
	 * @note File-local: its EShLanguage return type used to drag the glslang public
	 * header into ShaderManager.hpp.
	 * @param shaderType The Saphir shader type.
	 * @return EShLanguage
	 */
	[[nodiscard]]
	EShLanguage
	toGLSLangShaderType (ShaderType shaderType) noexcept
	{
		switch ( shaderType )
		{
			case ShaderType::VertexShader :
				return EShLangVertex;

			case ShaderType::TesselationControlShader :
				return EShLangTessControl;

			case ShaderType::TesselationEvaluationShader :
				return EShLangTessEvaluation;

			case ShaderType::GeometryShader :
				return EShLangGeometry;

			case ShaderType::FragmentShader :
				return EShLangFragment;

			case ShaderType::ComputeShader :
				return EShLangCompute;

			case ShaderType::TaskShader :
				return EShLangTask;

			case ShaderType::MeshShader :
				return EShLangMesh;

			default:
				Tracer::error(ShaderManager::ClassId, "Unknown shader type !");

				return EShLangCount;
		}
	}
	}

	bool
	ShaderManager::onInitialize () noexcept
	{
		/* Read core settings. */
		{
			const auto & arguments = m_primaryServices.arguments();
			auto & settings = m_primaryServices.settings();

			m_showInformation = settings.getOrSetDefault< bool >(VideoShowInformationKey, DefaultVideoShowInformation) ||
				arguments.isSwitchPresent("--show-all-infos") ||
				arguments.isSwitchPresent("--show-video-infos");
			m_showSourceCode = settings.getOrSetDefault< bool >(ShowSourceCodeKey, DefaultShowSourceCode);
			m_sourceCodeDumpEnabled = settings.getOrSetDefault< bool >(SourceCodeDumpEnabledKey, DefaultSourceCodeDumpEnabled);
			m_binaryCacheEnabled = settings.getOrSetDefault< bool >(BinaryCacheEnabledKey, DefaultBinaryCacheEnabled);
		}

		/* Shader source DUMP directory (see the class documentation: this is an inspection dump,
		 * not a cache). Only created when the feature is on — a disabled debug facility must
		 * never be able to bring the renderer down, which is what a hard failure here used to do. */
		if ( m_sourceCodeDumpEnabled )
		{
			m_generatedShadersDirectory = m_primaryServices.fileSystem().cacheDirectory(GeneratedShadersDirectoryName);

			if ( !IO::createDirectory(m_generatedShadersDirectory) )
			{
				TraceWarning{ClassId} << "Unable to create '" << m_generatedShadersDirectory << "' directory ! The generated source dump is disabled.";

				m_generatedShadersDirectory.clear();
				m_sourceCodeDumpEnabled = false;
			}
		}

		/* Shader binaries cache directory. */
		if ( m_binaryCacheEnabled )
		{
			m_shadersBinariesDirectory = m_primaryServices.fileSystem().cacheDirectory(ShaderBinariesDirectoryName);

			if ( !IO::createDirectory(m_shadersBinariesDirectory) )
			{
				TraceWarning{ClassId} << "Unable to create '" << m_shadersBinariesDirectory << "' directory ! The binary cache is disabled.";

				m_shadersBinariesDirectory.clear();
				m_binaryCacheEnabled = false;
			}
		}

		/* Checks shader cache. */
		if ( m_primaryServices.arguments().isSwitchPresent("--clear-renderer-cache") )
		{
			this->clearCache();
		}
		else if ( m_binaryCacheEnabled )
		{
			/* NOTE: Only the BINARY cache is ever read back; the source dump index was scanned
			 * for nothing (nothing ever reads a dumped source — see dumpShaderSourceCode()). */
			this->readBinaryCache();
		}

		if ( m_showInformation )
		{
			TraceInfo{ClassId} << "GLSLang GLSL version supported : " << glslang::GetGlslVersionString();
		}

		if ( !glslang::InitializeProcess() )
		{
			Tracer::error(ClassId, "Unable to initialize GLSLang process !");

			return false;
		}

		auto & builtInResource = m_glslang->builtInResource;
		builtInResource.maxLights = 32;
		builtInResource.maxClipPlanes = 6;
		builtInResource.maxTextureUnits = 32;
		builtInResource.maxTextureCoords = 32;
		builtInResource.maxVertexAttribs = 64;
		builtInResource.maxVertexUniformComponents = 4096;
		builtInResource.maxVaryingFloats = 64;
		builtInResource.maxVertexTextureImageUnits = 32;
		builtInResource.maxCombinedTextureImageUnits = 80;
		builtInResource.maxTextureImageUnits = 32;
		builtInResource.maxFragmentUniformComponents = 4096;
		builtInResource.maxDrawBuffers = 32;
		builtInResource.maxVertexUniformVectors = 128;
		builtInResource.maxVaryingVectors = 8;
		builtInResource.maxFragmentUniformVectors = 16;
		builtInResource.maxVertexOutputVectors = 16;
		builtInResource.maxFragmentInputVectors = 15;
		builtInResource.minProgramTexelOffset = -8;
		builtInResource.maxProgramTexelOffset = 7;
		builtInResource.maxClipDistances = 8;
		builtInResource.maxComputeWorkGroupCountX = 65535;
		builtInResource.maxComputeWorkGroupCountY = 65535;
		builtInResource.maxComputeWorkGroupCountZ = 65535;
		builtInResource.maxComputeWorkGroupSizeX = 1024;
		builtInResource.maxComputeWorkGroupSizeY = 1024;
		builtInResource.maxComputeWorkGroupSizeZ = 64;
		builtInResource.maxComputeUniformComponents = 1024;
		builtInResource.maxComputeTextureImageUnits = 16;
		builtInResource.maxComputeImageUniforms = 8;
		builtInResource.maxComputeAtomicCounters = 8;
		builtInResource.maxComputeAtomicCounterBuffers = 1;
		builtInResource.maxVaryingComponents = 60;
		builtInResource.maxVertexOutputComponents = 64;
		builtInResource.maxGeometryInputComponents = 64;
		builtInResource.maxGeometryOutputComponents = 128;
		builtInResource.maxFragmentInputComponents = 128;
		builtInResource.maxImageUnits = 8;
		builtInResource.maxCombinedImageUnitsAndFragmentOutputs = 8;
		builtInResource.maxCombinedShaderOutputResources = 8;
		builtInResource.maxImageSamples = 0;
		builtInResource.maxVertexImageUniforms = 0;
		builtInResource.maxTessControlImageUniforms = 0;
		builtInResource.maxTessEvaluationImageUniforms = 0;
		builtInResource.maxGeometryImageUniforms = 0;
		builtInResource.maxFragmentImageUniforms = 8;
		builtInResource.maxCombinedImageUniforms = 8;
		builtInResource.maxGeometryTextureImageUnits = 16;
		builtInResource.maxGeometryOutputVertices = 256;
		builtInResource.maxGeometryTotalOutputComponents = 1024;
		builtInResource.maxGeometryUniformComponents = 1024;
		builtInResource.maxGeometryVaryingComponents = 64;
		builtInResource.maxTessControlInputComponents = 128;
		builtInResource.maxTessControlOutputComponents = 128;
		builtInResource.maxTessControlTextureImageUnits = 16;
		builtInResource.maxTessControlUniformComponents = 1024;
		builtInResource.maxTessControlTotalOutputComponents = 4096;
		builtInResource.maxTessEvaluationInputComponents = 128;
		builtInResource.maxTessEvaluationOutputComponents = 128;
		builtInResource.maxTessEvaluationTextureImageUnits = 16;
		builtInResource.maxTessEvaluationUniformComponents = 1024;
		builtInResource.maxTessPatchComponents = 120;
		builtInResource.maxPatchVertices = 32;
		builtInResource.maxTessGenLevel = 64;
		builtInResource.maxViewports = 16;
		builtInResource.maxVertexAtomicCounters = 0;
		builtInResource.maxTessControlAtomicCounters = 0;
		builtInResource.maxTessEvaluationAtomicCounters = 0;
		builtInResource.maxGeometryAtomicCounters = 0;
		builtInResource.maxFragmentAtomicCounters = 8;
		builtInResource.maxCombinedAtomicCounters = 8;
		builtInResource.maxAtomicCounterBindings = 1;
		builtInResource.maxVertexAtomicCounterBuffers = 0;
		builtInResource.maxTessControlAtomicCounterBuffers = 0;
		builtInResource.maxTessEvaluationAtomicCounterBuffers = 0;
		builtInResource.maxGeometryAtomicCounterBuffers = 0;
		builtInResource.maxFragmentAtomicCounterBuffers = 1;
		builtInResource.maxCombinedAtomicCounterBuffers = 1;
		builtInResource.maxAtomicCounterBufferSize = 16384;
		builtInResource.maxTransformFeedbackBuffers = 4;
		builtInResource.maxTransformFeedbackInterleavedComponents = 64;
		builtInResource.maxCullDistances = 8;
		builtInResource.maxCombinedClipAndCullDistances = 8;
		builtInResource.maxSamples = 4;
		/* NOTE: The mesh and task stages (VK_EXT_mesh_shader, optional). Left at zero, glslang rejects
		 * EVERY mesh shader ("max_vertices exceeds..."): these are its own reference values (the
		 * glslang default resources), which cover what the spec guarantees. The device's real ceilings
		 * are PhysicalDevice::meshShaderProperties(), and a shader must stay under those. */
		builtInResource.maxMeshOutputVerticesEXT = 256;
		builtInResource.maxMeshOutputPrimitivesEXT = 256;
		builtInResource.maxMeshWorkGroupSizeX_EXT = 128;
		builtInResource.maxMeshWorkGroupSizeY_EXT = 128;
		builtInResource.maxMeshWorkGroupSizeZ_EXT = 128;
		builtInResource.maxTaskWorkGroupSizeX_EXT = 128;
		builtInResource.maxTaskWorkGroupSizeY_EXT = 128;
		builtInResource.maxTaskWorkGroupSizeZ_EXT = 128;
		builtInResource.maxMeshViewCountEXT = 4;

		builtInResource.limits.nonInductiveForLoops = true;
		builtInResource.limits.whileLoops = true;
		builtInResource.limits.doWhileLoops = true;
		builtInResource.limits.generalUniformIndexing = true;
		builtInResource.limits.generalAttributeMatrixVectorIndexing = true;
		builtInResource.limits.generalVaryingIndexing = true;
		builtInResource.limits.generalSamplerIndexing = true;
		builtInResource.limits.generalVariableIndexing = true;
		builtInResource.limits.generalConstantMatrixVectorIndexing = true;

		/* NOTE: A convenience for the author of a shader: without its thread, the engine runs and the console command remains. */
		if ( m_primaryServices.settings().getOrSetDefault< bool >(HotReloadEnabledKey, DefaultHotReloadEnabled) &&
			/* NOTE: 'this' is safe here: this object owns the watcher, whose destructor joins its thread. */
			!m_sourceWatcher.start([this] {
				this->notifyVersionChanged();
			}) )
		{
			Tracer::warning(ClassId, "Unable to start the thread that watches the shader files: use Core.RendererService.reloadShaderSources().");
		}

		return true;
	}

	bool
	ShaderManager::onTerminate () noexcept
	{
		m_sourceWatcher.stop();

		glslang::FinalizeProcess();

		const MutexLock lock{m_cacheAccess};

		m_cachedShaderBinaries.clear();
		m_shaderModules.clear();

		return true;
	}

	bool
	ShaderManager::dumpShaderSourceCode (const AbstractShader & shader, const char * generatorClassId) const noexcept
	{
		if ( !m_sourceCodeDumpEnabled )
		{
			return true;
		}

		const auto dumpFilepath = this->generateShaderDumpFilepath(shader, generatorClassId);

		if ( dumpFilepath.empty() )
		{
			TraceError{ClassId} << "Unable to get a proper source dump path for shader '" << shader.name() << "' !";

			return false;
		}

		if ( !shader.writeSourceCode(dumpFilepath) )
		{
			TraceError{ClassId} << "Unable to write the source dump file '" << dumpFilepath << "' for shader '" << shader.name() << "' !";

			return false;
		}

		return true;
	}

	namespace
	{
		/* Application wrapper around the SPIR-V blob. The filename says WHICH shader
		 * (name + source hash); this header says whether the blob is still VALID — i.e. whether
		 * the toolchain that produced it is the one running now. Without it a stale blob survives
		 * a glslang upgrade or a target-environment change and is handed to vkCreateShaderModule
		 * unchecked. Same discipline as the pipeline cache (see src/Vulkan/AGENTS.md). */
		struct ShaderBinaryFileHeader
		{
			uint32_t magic;
			uint32_t formatVersion;
			uint64_t sourceHash;
			uint64_t dataSize;
			uint64_t dataHash;
			uint64_t toolchainHash;
			uint32_t shaderType;
			uint32_t reserved;
		};

		constexpr uint32_t ShaderBinaryMagic{0x45534243U}; /* "ESBC" */
		constexpr uint32_t ShaderBinaryFormatVersion{1};
		constexpr uint32_t SpirVMagicWord{0x07230203U};

		[[nodiscard]]
		uint64_t
		hashBytes (const void * data, size_t size) noexcept
		{
			const auto * bytes = static_cast< const uint8_t * >(data);

			uint64_t hash = 14695981039346656037ULL;

			for ( size_t index = 0; index < size; ++index )
			{
				hash ^= static_cast< uint64_t >(bytes[index]);
				hash *= 1099511628211ULL;
			}

			return hash;
		}

		/* Everything that changes the bytes glslang produces for identical GLSL: the compiler
		 * itself, the client/target environment pair, and the engine version (a change in how the
		 * source is assembled invalidates nothing here, but a change in the compile SETUP does). */
		[[nodiscard]]
		uint64_t
		toolchainIdentity (uint32_t apiVersion) noexcept
		{
			std::string identity{glslang::GetGlslVersionString()};
			identity += '|';
			identity += std::to_string(glslang::GetSpirvGeneratorVersion());
			identity += '|';

			if ( apiVersion >= VK_API_VERSION_1_3 )
			{
				identity += "vk1.3-spv1.6";
			}
			else if ( apiVersion >= VK_API_VERSION_1_2 )
			{
				identity += "vk1.2-spv1.5";
			}
			else
			{
				identity += "vk1.1-spv1.3";
			}

			identity += '|';
			identity += VersionString;

			return hashBytes(identity.data(), identity.size());
		}
	}

	bool
	ShaderManager::cacheShaderBinary (const BinaryKey & key, const std::vector< uint32_t > & binaryCode) noexcept
	{
		if ( !m_binaryCacheEnabled )
		{
			return true;
		}

		const auto cacheFilepath = this->generateShaderBinaryCacheFilepath(key);

		if ( cacheFilepath.empty() )
		{
			TraceError{ClassId} << "Unable to get a proper binary cache path for shader '" << key.name << "' !";

			return false;
		}

		const auto blobSize = binaryCode.size() * sizeof(uint32_t);

		ShaderBinaryFileHeader header{};
		header.magic = ShaderBinaryMagic;
		header.formatVersion = ShaderBinaryFormatVersion;
		header.sourceHash = key.sourceHash;
		header.dataSize = blobSize;
		header.dataHash = hashBytes(binaryCode.data(), blobSize);
		header.toolchainHash = toolchainIdentity(m_targetAPIVersion);
		header.shaderType = static_cast< uint32_t >(key.type);
		header.reserved = 0;

		std::vector< uint8_t > fileContent(sizeof(header) + blobSize);
		std::memcpy(fileContent.data(), &header, sizeof(header));
		std::memcpy(fileContent.data() + sizeof(header), binaryCode.data(), blobSize);

		/* ⚠️ Written aside then renamed: a SIGKILL — the documented shutdown fallback — must not
		 * be able to leave a truncated blob behind for the next launch to load. */
		/* NOTE: One name per write: two threads may compile the same source. */
		static std::atomic_uint32_t s_writeCount{0};

		auto temporaryPath = cacheFilepath;
		temporaryPath += "." + std::to_string(s_writeCount.fetch_add(1, std::memory_order_relaxed)) + ".tmp";

		if ( !IO::filePutContents(temporaryPath, fileContent) )
		{
			TraceError{ClassId} << "Unable to write the shader binary code to file '" << temporaryPath << "' for shader '" << key.name << "' !";

			return false;
		}

		/* Through IO::renameFile(): a cache path past MAX_PATH works on Windows (the write above already does). */
		if ( !IO::renameFile(temporaryPath, cacheFilepath) )
		{
			TraceError{ClassId} << "Unable to commit the shader binary cache file '" << cacheFilepath << "' !";

			IO::eraseFile(temporaryPath);

			return false;
		}

		const MutexLock lock{m_cacheAccess};

		m_cachedShaderBinaries.insert_or_assign(key.sourceHash, cacheFilepath);

		return true;
	}

	void
	ShaderManager::discardCachedBinary (const BinaryKey & key, const std::filesystem::path & filepath) noexcept
	{
		IO::eraseFile(filepath);

		const MutexLock lock{m_cacheAccess};

		m_cachedShaderBinaries.erase(key.sourceHash);
	}

	bool
	ShaderManager::checkBinaryFromCache (const BinaryKey & key, std::vector< uint32_t > & binaryCode) noexcept
	{
		if ( !m_binaryCacheEnabled )
		{
			return false;
		}

		std::filesystem::path filepath;

		{
			const MutexLock lock{m_cacheAccess};

			const auto binaryIt = m_cachedShaderBinaries.find(key.sourceHash);

			if ( binaryIt == m_cachedShaderBinaries.cend() )
			{
				return false;
			}

			filepath = binaryIt->second;
		}

		std::vector< uint8_t > fileContent;

		if ( !IO::fileGetContents(filepath, fileContent) )
		{
			TraceError{ClassId} << "Unable to read the shader binary code from file '" << filepath << "' !";

			return false;
		}

		if ( fileContent.size() <= sizeof(ShaderBinaryFileHeader) )
		{
			TraceWarning{ClassId} << "The shader binary file '" << filepath << "' is truncated ! Discarding it.";

			this->discardCachedBinary(key, filepath);

			return false;
		}

		ShaderBinaryFileHeader header{};
		std::memcpy(&header, fileContent.data(), sizeof(header));

		const auto blobSize = fileContent.size() - sizeof(header);
		const auto * blob = fileContent.data() + sizeof(header);

		/* ⚠️ EVERY field is checked before a single byte can reach vkCreateShaderModule. A SPIR-V
		 * blob is only valid for the exact source AND the exact toolchain that produced it; the
		 * toolchain hash is what makes a glslang upgrade invalidate the file instead of silently
		 * feeding the driver stale bytes. */
		const auto rejected =
			header.magic != ShaderBinaryMagic ||
			header.formatVersion != ShaderBinaryFormatVersion ||
			header.sourceHash != key.sourceHash ||
			header.shaderType != static_cast< uint32_t >(key.type) ||
			header.dataSize != blobSize ||
			header.toolchainHash != toolchainIdentity(m_targetAPIVersion) ||
			blobSize < sizeof(uint32_t) ||
			blobSize % sizeof(uint32_t) != 0 ||
			header.dataHash != hashBytes(blob, blobSize);

		if ( rejected )
		{
			TraceDebug{ClassId} << "The cached binary of shader '" << key.name << "' is stale or corrupt ! Recompiling.";

			this->discardCachedBinary(key, filepath);

			return false;
		}

		binaryCode.resize(blobSize / sizeof(uint32_t));
		std::memcpy(binaryCode.data(), blob, blobSize);

		/* Last sanity check, on the SPIR-V itself: a valid module always starts with its magic. */
		if ( binaryCode.front() != SpirVMagicWord )
		{
			TraceWarning{ClassId} << "The cached binary of shader '" << key.name << "' is not SPIR-V ! Discarding it.";

			this->discardCachedBinary(key, filepath);
			binaryCode.clear();

			return false;
		}

		return true;
	}

	std::shared_ptr< ShaderModule >
	ShaderManager::getShaderModuleFromGeneratedShader (const std::shared_ptr< Device > & device, const AbstractShader & shader, const char * generatorClassId) noexcept
	{
		if ( !this->usable() )
		{
			Tracer::error(ClassId, "There is no device to load create the shader module !");

			return {};
		}

		/* The shader must have a source code before anything else.
		 * The hash depends on it. */
		if ( !shader.isGenerated() )
		{
			TraceError{ClassId} <<
				"The shader '" << shader.name() << "' is empty ! "
				"Generate it first.";

			return {};
		}

		const auto shaderHash = shader.hash();

		/* Checks in a loaded shader list with the hash. */
		{
			const MutexLock lock{m_cacheAccess};

			if ( const auto shaderIt = m_shaderModules.find(shaderHash); shaderIt != m_shaderModules.cend() )
			{
				return shaderIt->second;
			}
		}

		/* Dump the generated source for inspection. ⚠️ Done BEFORE the binary-cache check on
		 * purpose: this is not a cache, it is the window onto what the generators produced, and
		 * hanging it off the compile path meant a binary cache hit silently stopped producing it. */
		if ( !this->dumpShaderSourceCode(shader, generatorClassId) )
		{
			TraceWarning{ClassId} << "Unable to dump the generated source of shader '" << shader.name() << "' !";
		}

		auto shaderModule = this->buildShaderModule(device, {.name = shader.name(), .type = shader.type(), .sourceHash = shaderHash}, shader.sourceCode());

		if ( shaderModule == nullptr )
		{
			return {};
		}

		/* Save a copy into loaded shaders with the associated vulkan shader module. When another thread built the same one
		 * meanwhile, its module is kept and served. */
		const MutexLock lock{m_cacheAccess};

		const auto [newShader, success] = m_shaderModules.emplace(shaderHash, shaderModule);

		return newShader->second;
	}

	std::shared_ptr< ShaderModule >
	ShaderManager::getShaderModuleFromSourceCode (const std::shared_ptr< Device > & device, const std::string & shaderName, ShaderType shaderType, const std::string & sourceCode) noexcept
	{
		if ( !this->usable() )
		{
			Tracer::error(ClassId, "There is no device to load create the shader module !");

			return {};
		}

		/* NOTE: The module is not shared, unlike a generated shader's: only its binary is cached. */
		return this->buildShaderModule(device, rawSourceKey(shaderName, shaderType, sourceCode), sourceCode);
	}

	bool
	ShaderManager::compiles (const std::string & shaderName, ShaderType shaderType, const std::string & sourceCode) noexcept
	{
		if ( !this->usable() )
		{
			return false;
		}

		std::vector< uint32_t > binaryCode;

		return this->buildBinaryCode(rawSourceKey(shaderName, shaderType, sourceCode), sourceCode, binaryCode);
	}

	ShaderManager::BinaryKey
	ShaderManager::rawSourceKey (const std::string & shaderName, ShaderType shaderType, const std::string & sourceCode) noexcept
	{
		/* NOTE: The stage is part of the hash because it is not in a raw source: the same text may be asked for two stages. */
		std::string identity{to_cstring(shaderType)};
		identity += '\n';
		identity += sourceCode;

		return {.name = shaderName, .type = shaderType, .sourceHash = std::hash< std::string >{}(identity)};
	}

	bool
	ShaderManager::buildBinaryCode (const BinaryKey & key, const std::string & sourceCode, std::vector< uint32_t > & binaryCode) noexcept
	{
		/* Checks in cached binaries to prevent a compilation. */
		if ( this->checkBinaryFromCache(key, binaryCode) )
		{
			TraceSuccess{ClassId} << "The shader '" << key.name << "' (" << binaryCode.size() * sizeof(uint32_t) << " bytes) loaded from binary cache !";

			return true;
		}

		if ( !this->compile(key.name, key.type, sourceCode, binaryCode) )
		{
			TraceError{ClassId} << "Unable to compile shader '" << key.name << "' !";

			return false;
		}

		if ( !this->cacheShaderBinary(key, binaryCode) )
		{
			TraceWarning{ClassId} << "Unable to write the binary code of shader '" << key.name << "' to the cache !";
		}

		return true;
	}

	std::shared_ptr< ShaderModule >
	ShaderManager::buildShaderModule (const std::shared_ptr< Device > & device, const BinaryKey & key, const std::string & sourceCode) noexcept
	{
		std::vector< uint32_t > binaryCode;

		if ( !this->buildBinaryCode(key, sourceCode, binaryCode) )
		{
			return {};
		}

		auto shaderModule = std::make_shared< ShaderModule >(device, ShaderManager::vkShaderType(key.type), binaryCode);
		shaderModule->setIdentifier(ClassId, key.name, "ShaderModule");

		if ( !shaderModule->createOnHardware() )
		{
			Tracer::error(ClassId, "Unable to create a shader module !");

			return {};
		}

		return shaderModule;
	}

	StaticVector< std::shared_ptr< ShaderModule >, 5 >
	ShaderManager::getShaderModules (const std::shared_ptr< Device > & device, const std::shared_ptr< Program > & program, const char * generatorClassId) noexcept
	{
		StaticVector< std::shared_ptr< ShaderModule >, 5 > shaderModules;

		for ( const auto * shader : program->getShaderList() )
		{
			const auto shaderModule = this->getShaderModuleFromGeneratedShader(device, *shader, generatorClassId);

			if ( shaderModule == nullptr )
			{
				TraceError{ClassId} << "Unable to create the shader module from the shader '" << shader->name() << "' source code !";

				return {};
			}

			/* NOTE: Apply specialization constants from the Program to the fragment shader.
			 * This is used for features like shadow mapping which can be enabled/disabled via spec constants. */
			if ( shader->type() == ShaderType::FragmentShader && program->hasSpecializationConstants() )
			{
				for ( const auto & [constantId, value] : program->fragmentSpecializationConstantsBool() )
				{
					shaderModule->setSpecializationConstant(constantId, value);
				}

				if ( !shaderModule->rebuildPipelineShaderStageCreateInfo() )
				{
					TraceError{ClassId} << "Unable to rebuild pipeline shader stage create info for shader '" << shader->name() << "' !";

					return {};
				}
			}

			shaderModules.emplace_back(shaderModule);
		}

		return shaderModules;
	}

	void
	ShaderManager::readBinaryCache () noexcept
	{
		/* NOTE: Only the BINARY cache is ever read back. The source directory is an inspection
		 * DUMP that nothing reloads, so indexing it served no purpose; worse, this function only
		 * runs when the binary cache is on, and the dump is off by default, which meant scanning
		 * an EMPTY path and logging an IO error on every single startup. */
		if ( m_shadersBinariesDirectory.empty() )
		{
			return;
		}

		for ( const auto & filepath : IO::directoryEntries(m_shadersBinariesDirectory) )
		{
			if ( IO::getFileExtension(filepath) != "bin" )
			{
				continue;
			}

			auto hash = ShaderManager::extractHashFromFilepath(filepath);

			if ( hash == 0 )
			{
				TraceError{ClassId} << "The hash from shader binary file '" << filepath << "' is invalid !";

				continue;
			}

			const MutexLock lock{m_cacheAccess};

			m_cachedShaderBinaries.emplace(hash, filepath);
		}
	}

	void
	ShaderManager::clearCache () noexcept
	{
		/* NOTE: A disabled facility leaves its directory path EMPTY, and --clear-renderer-cache runs
		 * whatever the settings say, so both loops must be guarded. */
		for ( const auto & filepath : m_generatedShadersDirectory.empty() ? std::vector< std::filesystem::path >{} : IO::directoryEntries(m_generatedShadersDirectory) )
		{
			const auto extension = IO::getFileExtension(filepath);
			bool isShaderFile = false;

			for ( const auto & allowedExtension : ShaderFileExtensions )
			{
				if ( extension == allowedExtension )
				{
					isShaderFile = true;
					break;
				}
			}

			if ( !isShaderFile )
			{
				continue;
			}

			if ( !IO::eraseFile(filepath) )
			{
				TraceError{ClassId} << "Unable to erase '" << filepath << "' !";
			}
		}

		for ( const auto & filepath : m_shadersBinariesDirectory.empty() ? std::vector< std::filesystem::path >{} : IO::directoryEntries(m_shadersBinariesDirectory) )
		{
			if ( IO::getFileExtension(filepath) != "bin" )
			{
				continue;
			}

			if ( !IO::eraseFile(filepath) )
			{
				TraceError{ClassId} << "Unable to erase '" << filepath << "' !";
			}
		}

		const MutexLock lock{m_cacheAccess};

		m_cachedShaderBinaries.clear();
	}

	std::filesystem::path
	ShaderManager::generateShaderDumpFilepath (const AbstractShader & shader, const char * generatorClassId) const noexcept
	{
		const auto & name = shader.name();
		const auto hashStr = std::to_string(shader.hash());
		const auto * extension = getShaderFileExtension(shader.type());

		std::string filename;
		filename.reserve(name.size() + hashStr.size() + 16);
		filename += name;
		filename += '_';
		filename += hashStr;
		filename += '.';
		filename += extension;

		auto filepath = m_generatedShadersDirectory;

		/* One sub-directory per generator, so the dump can be inspected by category instead of
		 * being one flat pile. Created lazily: a generator that never runs leaves no directory. */
		if ( generatorClassId != nullptr )
		{
			filepath /= IO::u8path(generatorClassId);

			if ( !IO::createDirectory(filepath) )
			{
				TraceWarning{ClassId} << "Unable to create the generator sub-directory '" << filepath << "' ! Dumping at the dump root instead.";

				filepath = m_generatedShadersDirectory;
			}
		}

		filepath /= IO::u8path(filename);

		return filepath;
	}

	std::filesystem::path
	ShaderManager::generateShaderBinaryCacheFilepath (const BinaryKey & key) const noexcept
	{
		std::string filename{key.name};

		/* NOTE: A raw source's name is free text: what a file name cannot hold on one of the OS is replaced. The hash tells
		 * two names apart. */
		std::ranges::replace_if(filename, [] (char character) {
			return static_cast< unsigned char >(character) < 0x20U || std::string_view{"<>:\"/\\|?*"}.find(character) != std::string_view::npos;
		}, '-');

		filename += '_';
		filename += std::to_string(key.sourceHash);
		filename += ".bin";

		auto filepath = m_shadersBinariesDirectory;
		filepath /= IO::u8path(filename);

		return filepath;
	}

	size_t
	ShaderManager::extractHashFromFilepath (const std::filesystem::path & filepath) noexcept
	{
		/* NOTE: The LAST '_' separates the name from the hash: a name may hold others ("RTAO_Trace_FS"), and dots. */
		const auto filename = Base::IO::toU8String(filepath.filename());
		const auto underscorePos = filename.rfind('_');

		if ( underscorePos == std::string::npos )
		{
			return 0;
		}

		/* Exactly one '.' after it, between the hash and the extension. */
		const auto dotPos = filename.find('.', underscorePos + 1);

		if ( dotPos == std::string::npos || dotPos != filename.rfind('.') )
		{
			return 0;
		}

		/* ⚠️ NOT std::stoull: the cascade builds with -fno-exceptions (EMERAUDE_DISABLE_EXCEPTIONS,
		 * default ON), so a stray file in this user-writable directory — anything shaped like
		 * "name_notanumber.vert" — would throw and terminate the process AT STARTUP. from_chars
		 * reports the failure instead, and an unparsable entry is simply ignored. */
		const auto * first = filename.data() + underscorePos + 1;
		const auto * last = filename.data() + dotPos;

		size_t hash = 0;

		if ( const auto [ptr, error] = std::from_chars(first, last, hash); error != std::errc{} || ptr != last )
		{
			return 0;
		}

		return hash;
	}

	VkShaderStageFlagBits
	ShaderManager::vkShaderType (ShaderType shaderType) noexcept
	{
		switch ( shaderType )
		{
			case ShaderType::VertexShader :
				return VK_SHADER_STAGE_VERTEX_BIT;

			case ShaderType::TesselationControlShader :
				return VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT;

			case ShaderType::TesselationEvaluationShader :
				return VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT;

			case ShaderType::GeometryShader :
				return VK_SHADER_STAGE_GEOMETRY_BIT;

			case ShaderType::FragmentShader :
				return VK_SHADER_STAGE_FRAGMENT_BIT;

			case ShaderType::ComputeShader :
				return VK_SHADER_STAGE_COMPUTE_BIT;

			case ShaderType::TaskShader :
				return VK_SHADER_STAGE_TASK_BIT_EXT;

			case ShaderType::MeshShader :
				return VK_SHADER_STAGE_MESH_BIT_EXT;

			default:
				return static_cast< VkShaderStageFlagBits >(0);
		}
	}

	bool
	ShaderManager::compile (const std::string & shaderName, ShaderType type, const std::string & sourceCode, std::vector< uint32_t > & binaryCode) noexcept
	{
		/* NOTE: The shader must have a source code before a compilation can occur. */
		if ( sourceCode.empty() )
		{
			TraceError{ClassId} << "The source code is empty !";

			return false;
		}

		auto shaderIdentifier = TokenFormatter::toUpperSpaced(to_cstring(type));
		shaderIdentifier += " (";
		shaderIdentifier += shaderName;
		shaderIdentifier += ')';

		/* NOTE: Test builds only (EMERAUDE_FAULT_INJECTION): the compiler receives this shader's source with an error
		 * directive, so the real failure path runs (the log, the notification, the application's hook). */
		std::string compiledSourceCode = SourceIncludeResolver::restoreGeneratedLines(sourceCode);

		if ( FaultInjection::shaderCompilationFailureInjected(shaderName, sourceCode) )
		{
			compiledSourceCode += "\n#error Injected by the fault injection (--inject-shader-compilation-failure).\n";
		}

		/* NOTE: Convert shader shaderType to GLSLang shaderType. */
		const auto shaderType = toGLSLangShaderType(type);
		const auto * sourceCodeCString = compiledSourceCode.c_str();

		glslang::TShader glslShader{shaderType};
		glslShader.setStrings(&sourceCodeCString, 1);
		glslShader.setEnvInput(glslang::EShSourceGlsl, shaderType, glslang::EShClientVulkan, m_glslang->defaultVersion);
		/* [VULKAN-API-SETUP] GLSL/SPIR-V version for Vulkan: the graphics device's effective version
		 * (setTargetAPIVersion(); macOS at most 1.2, MoltenVK). A device rejects a module above its version. */
		if ( m_targetAPIVersion >= VK_API_VERSION_1_3 )
		{
			glslShader.setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_3);
			glslShader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_6);
		}
		else if ( m_targetAPIVersion >= VK_API_VERSION_1_2 )
		{
			glslShader.setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_2);
			glslShader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_5);
		}
		else
		{
			glslShader.setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_1);
			glslShader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_3);
		}

		/* NOTE: Preprocess the source code. */
		std::string preprocessedSource;

		if ( !glslShader.preprocess(&m_glslang->builtInResource, m_glslang->defaultVersion, m_glslang->profile, m_glslang->forceDefaultVersionAndProfile, m_glslang->forwardCompatible, m_glslang->messageFilter, &preprocessedSource, m_glslang->includer) )
		{
			this->printCompilationErrors(shaderIdentifier, compiledSourceCode, glslShader.getInfoLog());

			return false;
		}

		if ( this->showSourceCode() )
		{
			/* NOTE: Show the pre-processed version of the source code by GLSlang.
			 * This can be helpful when trying to understand a shader compilation error.
			 * The empty lines go away from this print only: in the parsed source they keep the line numbers right. */
			auto printedSource = preprocessedSource;

			printedSource.erase(std::ranges::unique(printedSource, [] (char chrA, char chrB) {
				return chrA == '\n' && chrB == '\n';
			}).begin(), printedSource.end());

			TraceDebug{ClassId} << "\n"
				"/****** START OF PRE-PROCESSED GLSL " << shaderIdentifier << " CODE ******/" "\n" <<
				SourceCodeParser::parse(printedSource, 0, true) <<
				"/****** END OF PRE-PROCESSED GLSL " << shaderIdentifier << " CODE ******/" "\n";
		}

		/* NOTE: Parse the final source code. */
		const auto * c_string = preprocessedSource.c_str();

		glslShader.setStrings(&c_string, 1);

		if ( !glslShader.parse(&m_glslang->builtInResource, m_glslang->defaultVersion, m_glslang->profile, m_glslang->forceDefaultVersionAndProfile, m_glslang->forwardCompatible, m_glslang->messageFilter, m_glslang->includer) )
		{
			this->printCompilationErrors(shaderIdentifier, compiledSourceCode, glslShader.getInfoLog());

			return false;
		}

		/* NOTE: Link the shader. */
		glslang::TProgram program;
		program.addShader(&glslShader);

		if ( !program.link(m_glslang->messageFilter) )
		{
			this->printCompilationErrors(shaderIdentifier, compiledSourceCode, program.getInfoLog());

			return false;
		}

		/* NOTE: Retrieve the binary data. */
		spv::SpvBuildLogger logger;
		glslang::SpvOptions spvOptions{
			.generateDebugInfo = false,
			.stripDebugInfo = false,
			.disableOptimizer = true,
			.optimizeSize = false,
			.disassemble = false,
			.validate = false,
			.emitNonSemanticShaderDebugInfo = false,
			.emitNonSemanticShaderDebugSource = false,
			//.compileOnly = false,
			//.optimizerAllowExpandedIDBound = false
		};

		GlslangToSpv(*program.getIntermediate(shaderType), binaryCode, &logger, &spvOptions);

		if ( const auto messages = logger.getAllMessages(); !messages.empty() )
		{
			TraceInfo{ClassId} << "GLSL to SPIR-V messages : " << messages;
		}

		this->notify(ShaderCompilationSucceed, shaderIdentifier);

		return true;
	}

	void
	ShaderManager::printCompilationErrors (const std::string & shaderIdentifier, const std::string & sourceCode, const char * log) noexcept
	{
		SourceCodeParser parser{sourceCode, 5, false};
		const SourceIncludeResolver::Translator translator{sourceCode};

		for ( const auto & error : String::explode(log, '\n') )
		{
			/* NOTE: A line 0 (no known position) is a footer. The compiler gives no column. */
			const auto message = translator.translate(error);

			parser.annotate(message.line, 0, message.text);
		}

		const std::string annotatedSourceCode = parser.getParsedSourceCode();

		TraceError{ClassId} << "\n"
			"/****** START OF ERRONEOUS GLSL " << shaderIdentifier << " CODE ******/" "\n" <<
			annotatedSourceCode <<
			"/****** END OF ERRONEOUS GLSL " << shaderIdentifier << " CODE ******/" "\n";

		this->notify(ShaderCompilationFailed, std::pair< std::string, std::string >(shaderIdentifier, annotatedSourceCode));
	}
}
