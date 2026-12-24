/*
 * src/Saphir/ShaderManager.hpp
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
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "ServiceInterface.hpp"
#include "ObservableTrait.hpp"

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"
#include "Mutex.hpp"
#include "ShaderSourceWatcher.hpp"
#include "StaticVector.hpp"
#include "ThreadSafety.hpp"
#include "Types.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Vulkan
	{
		class Device;
		class ShaderModule;
	}

	namespace Saphir
	{
		class AbstractShader;
		class Program;
	}

	class PrimaryServices;
}

namespace EmEn::Saphir
{
	/**
	 * @brief All recognized shader source file extensions.
	 * @note Used to filter shader source files apart from any other file sharing the
	 * same directory (the generated-source dump, clearCache()).
	 */
	static constexpr std::array< const char * const, 8 > ShaderFileExtensions{
		VertexShaderFileExtension,
		TesselationControlShaderFileExtension,
		TesselationEvaluationShaderFileExtension,
		GeometryShaderFileExtension,
		FragmentShaderFileExtension,
		ComputeShaderFileExtension,
		TaskShaderFileExtension,
		MeshShaderFileExtension
	};

	/**
	 * @brief The shader manager service class.
	 * @note [OBS][STATIC-OBSERVABLE]
	 * @extends EmEn::ServiceInterface This is a service.
	 * @extends EmEn::Base::ObservableTrait This service is observable.
	 */
	class EMEN_LEAN_API ShaderManager final : public ServiceInterface, public Base::ObservableTrait
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ShaderManagerService"};

			/**
			 * @brief Observable notification codes.
			 * @note ShaderCompilationSucceed carries the shader identifier (std::string) as its
			 * notify() payload. ShaderCompilationFailed carries a
			 * std::pair< std::string, std::string > of (shader identifier, source code annotated
			 * with the compiler errors inline).
			 */
			enum NotificationCode : std::uint8_t
			{
				ShaderCompilationSucceed, ///< A shader was successfully compiled to SPIR-V.
				ShaderCompilationFailed, ///< A shader failed to compile; see the class note for the payload.
				ShaderVersionChanged, ///< A shader file in use has a new version, or one was just compiled: it is taken by the next frame, which a paused engine must draw.
				/* Enumeration boundary. */
				MaxEnum
			};

			/**
			 * @brief Notifies ShaderVersionChanged.
			 * @note Thread-safe. The caller holds no lock.
			 */
			void
			notifyVersionChanged () noexcept
			{
				this->notify(ShaderVersionChanged);
			}

			/**
			 * @brief Constructs the shader manager.
			 * @note Defined out-of-line (not inline here): it initializes a
			 * std::unique_ptr< GLSLangContext > pointing to an incomplete type, whose
			 * complete definition is only visible in ShaderManager.cpp.
			 * @param primaryServices A reference to the primary services.
			 */
			explicit ShaderManager (PrimaryServices & primaryServices) noexcept;

			/**
			 * @brief Destructs the shader manager.
			 * @note Defined out-of-line for the same reason as the constructor: destroying
			 * the std::unique_ptr< GLSLangContext > requires the complete type for the
			 * deleter. See docs/windows-export-api.md § "exported pimpl".
			 */
			~ShaderManager () override;

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			ShaderManager (const ShaderManager & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			ShaderManager (ShaderManager && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return ShaderManager &
			 */
			ShaderManager & operator= (const ShaderManager & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return ShaderManager &
			 */
			ShaderManager & operator= (ShaderManager && copy) noexcept = delete;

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

			/**
			 * @brief Sets the Vulkan API version the shaders are compiled for (the graphics device's effective version):
			 * 1.3 → SPIR-V 1.6, 1.2 → SPIR-V 1.5, 1.1 → SPIR-V 1.3; at most 1.2 on macOS (MoltenVK). It is part of the
			 * binary cache identity.
			 * @pre Called before initialize(), before any compilation (main thread); constant afterwards.
			 * @param apiVersion A packed version.
			 */
			void setTargetAPIVersion (uint32_t apiVersion) noexcept;

			/**
			 * @brief Returns the Vulkan API version the shaders are compiled for.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			targetAPIVersion () const noexcept
			{
				return m_targetAPIVersion;
			}

			/**
			 * @brief Returns whether the print of shader source code in the console is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			showSourceCode () const noexcept
			{
				return m_showSourceCode;
			}

			/**
			 * @brief Returns the watcher of the shader files. Its thread runs when Core/Graphics/Shader/EnableHotReload is on.
			 * @note Usable whatever the state of this service.
			 * @return ShaderSourceWatcher &
			 */
			[[nodiscard]]
			ShaderSourceWatcher &
			sourceWatcher () noexcept
			{
				return m_sourceWatcher;
			}

			/**
			 * @brief Builds a Vulkan shader module from a shader generated by the Saphir system.
			 * @note The shader must have already been generated (AbstractShader::isGenerated())
			 * before calling this. Its hash (AbstractShader::hash()) keys both the in-memory
			 * module cache and the disk source/binary caches, so a shader whose generated source
			 * is unchanged is served from cache instead of being recompiled.
			 * @param device A reference to a device smart pointer.
			 * @param shader A reference to a Saphir shader.
			 * @return std::shared_ptr< Vulkan::ShaderModule >, or nullptr on failure (service not
			 * usable, shader not generated, compilation failed, or Vulkan module creation failed).
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ShaderModule > getShaderModuleFromGeneratedShader (const std::shared_ptr< Vulkan::Device > & device, const AbstractShader & shader, const char * generatorClassId = nullptr) noexcept;

			/**
			 * @brief Builds a Vulkan shader module from source code.
			 * @note The SPIR-V comes from the disk cache when this source was already compiled for this stage. The module
			 * itself is not shared: each call returns a new one.
			 * @note Thread-safe.
			 * @param device A reference to a device smart pointer.
			 * @param shaderName A reference to a string.
			 * @param shaderType The type of shader.
			 * @param sourceCode A reference to a string.
			 * @return std::shared_ptr< Vulkan::ShaderModule >, or nullptr on failure.
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ShaderModule > getShaderModuleFromSourceCode (const std::shared_ptr< Vulkan::Device > & device, const std::string & shaderName, ShaderType shaderType, const std::string & sourceCode) noexcept;

			/**
			 * @brief Returns whether a source code compiles. No Vulkan object is made.
			 * @note The errors are traced, with the author's file and line. A valid binary goes to the disk cache: the same
			 * text is not compiled at the next launch.
			 * @note Thread-safe.
			 * @param shaderName A reference to a string.
			 * @param shaderType The type of shader.
			 * @param sourceCode A reference to a string.
			 * @return bool
			 */
			[[nodiscard]]
			bool compiles (const std::string & shaderName, ShaderType shaderType, const std::string & sourceCode) noexcept;

			/**
			 * @brief Returns shader modules corresponding to a program.
			 * @note If the program declares specialization constants, the fragment shader
			 * module's boolean constants are set from Program::fragmentSpecializationConstantsBool()
			 * and its pipeline shader stage create info is rebuilt before being returned (used for
			 * features toggled at pipeline level, e.g. shadow mapping).
			 * @param device A reference to a device smart pointer.
			 * @param program A reference to a program smart pointer.
			 * @param generatorClassId The class identifier of the generator that produced the
			 * program. Only used to sort the generated-source dump into one directory per
			 * generator; pass nullptr to dump at the root.
			 * @return Base::StaticVector< std::shared_ptr< Vulkan::ShaderModule >, 5 >, empty if
			 * any of the program's shaders failed to produce a module.
			 */
			[[nodiscard]]
			Base::StaticVector< std::shared_ptr< Vulkan::ShaderModule >, 5 > getShaderModules (const std::shared_ptr< Vulkan::Device > & device, const std::shared_ptr< Program > & program, const char * generatorClassId = nullptr) noexcept;

		private:

			/** @copydoc EmEn::ServiceInterface::onInitialize() */
			bool onInitialize () noexcept override;

			/** @copydoc EmEn::ServiceInterface::onTerminate() */
			bool onTerminate () noexcept override;

			/** @brief What identifies a compiled binary in the disk cache. */
			struct BinaryKey
			{
				std::string name; ///< For the messages and the file name.
				ShaderType type{ShaderType::VertexShader};
				size_t sourceHash{0};
			};

			/**
			 * @brief Returns the identity of the binary of a source that no generator made.
			 * @param shaderName The name of the shader.
			 * @param shaderType The type of shader.
			 * @param sourceCode The source code.
			 * @return BinaryKey
			 */
			[[nodiscard]]
			static BinaryKey rawSourceKey (const std::string & shaderName, ShaderType shaderType, const std::string & sourceCode) noexcept;

			/**
			 * @brief Gets the binary of a source from the disk cache, or by compiling it.
			 * @param key The identity of the binary.
			 * @param sourceCode The source code.
			 * @param binaryCode The binary, written.
			 * @return bool False when it does not compile.
			 */
			[[nodiscard]]
			bool buildBinaryCode (const BinaryKey & key, const std::string & sourceCode, std::vector< uint32_t > & binaryCode) noexcept;

			/**
			 * @brief Builds a shader module from the cached binary of a source, or by compiling it.
			 * @param device A reference to a device smart pointer.
			 * @param key The identity of the binary.
			 * @param sourceCode The source code.
			 * @return std::shared_ptr< Vulkan::ShaderModule >, or nullptr on failure.
			 */
			[[nodiscard]]
			std::shared_ptr< Vulkan::ShaderModule > buildShaderModule (const std::shared_ptr< Vulkan::Device > & device, const BinaryKey & key, const std::string & sourceCode) noexcept;

			/**
			 * @brief Compiles a shader from a source code.
			 * @param shaderName A reference to a string.
			 * @param type The shader type.
			 * @param sourceCode A reference to a string.
			 * @param binaryCode A reference to the binary data vector to complete.
			 * @return bool
			 */
			[[nodiscard]]
			bool compile (const std::string & shaderName, ShaderType type, const std::string & sourceCode, std::vector< uint32_t > & binaryCode) noexcept;

			/**
			 * @brief Dumps a generated shader source to disk for inspection.
			 * @note This is a DUMP, not a cache: nothing ever reads these files back.
			 * @param shader A reference to a shader.
			 * @param generatorClassId The generator identity, used as the sub-directory name.
			 * @return bool
			 */
			[[nodiscard]]
			bool dumpShaderSourceCode (const AbstractShader & shader, const char * generatorClassId) const noexcept;

			/**
			 * @brief Writes a shader binary on disk cache.
			 * @param key The identity of the binary.
			 * @param binaryCode A reference to the binary data vector.
			 * @return bool
			 */
			[[nodiscard]]
			bool cacheShaderBinary (const BinaryKey & key, const std::vector< uint32_t > & binaryCode) noexcept;

			/**
			 * @brief Erases an unusable binary from the disk cache.
			 * @param key The identity of the binary.
			 * @param filepath Its file.
			 */
			void discardCachedBinary (const BinaryKey & key, const std::filesystem::path & filepath) noexcept;

			/**
			 * @brief Indexes the SPIR-V binary cache directory, keyed by shader hash.
			 * @note Binaries ONLY. The generated-source dump is never indexed: nothing reads it
			 * back, and since this runs only when the binary cache is on while the dump is off by
			 * default, scanning it meant walking an EMPTY path on every startup.
			 */
			void readBinaryCache () noexcept;

			/**
			 * @brief Erases every dumped source and every cached binary from disk.
			 * @note Each loop is guarded: a disabled facility leaves its directory path empty.
			 */
			void clearCache () noexcept;

			/**
			 * @brief Generates a unique filepath for a dumped shader source.
			 * @param shader A reference to a shader.
			 * @param generatorClassId The generator identity, used as the sub-directory name.
			 * @return std::filesystem::path
			 */
			[[nodiscard]]
			std::filesystem::path generateShaderDumpFilepath (const AbstractShader & shader, const char * generatorClassId) const noexcept;

			/**
			 * @brief Generates a unique cache filepath for the shader binary.
			 * @param key The identity of the binary.
			 * @return std::filesystem::path
			 */
			[[nodiscard]]
			std::filesystem::path generateShaderBinaryCacheFilepath (const BinaryKey & key) const noexcept;

			/**
			 * @brief Returns the shader hash from the filepath.
			 * @note Expects a filename matching "<name>_<hash>.<extension>", the last '_' being the separator. Returns 0 — never a valid hash — otherwise; callers
			 * (readBinaryCache()) must treat 0 as "reject this cache entry", not as an actual hash.
			 * @param filepath A reference to a filesystem path.
			 * @return size_t
			 */
			[[nodiscard]]
			static size_t extractHashFromFilepath (const std::filesystem::path & filepath) noexcept;

			/**
			 * @brief Checks whether a binary exists in the cache.
			 * @note Returns false whenever the binary disk cache is disabled, even if a matching
			 * entry exists — callers must not read false as "not compiled yet".
			 * @param key The identity of the binary.
			 * @param binaryCode A reference to the binary code to complete if exists in the cache.
			 * @return bool
			 */
			[[nodiscard]]
			bool checkBinaryFromCache (const BinaryKey & key, std::vector< uint32_t > & binaryCode) noexcept;

			/**
			 * @brief Prints compilation errors, each one under its line, with the file and line of a supplied source.
			 * @note Beyond tracing the annotated source, this also fires the
			 * ShaderCompilationFailed notification with a std::pair< std::string, std::string >
			 * of (shaderIdentifier, annotated source code) as its payload.
			 * @param shaderIdentifier A reference to a string.
			 * @param sourceCode A reference to a string.
			 * @param log A pointer to a C-string.
			 */
			void printCompilationErrors (const std::string & shaderIdentifier, const std::string & sourceCode, const char * log) noexcept;

			/**
			 * @brief Converts a shader type from saphir to Vulkan type.
			 * @param shaderType The Saphir shader type.
			 * @return VkShaderStageFlagBits, or 0 (no bit set) if shaderType is not one of the
			 * known Saphir shader types.
			 */
			[[nodiscard]]
			static VkShaderStageFlagBits vkShaderType (ShaderType shaderType) noexcept;

			/** @brief Name of the subdirectory holding the generated GLSL dump. */
			static constexpr auto GeneratedShadersDirectoryName{"generated-shaders"};
			/** @brief Name of the cache subdirectory holding compiled SPIR-V binaries. */
			static constexpr auto ShaderBinariesDirectoryName{"shader-binaries"};

			/**
			 * @brief The GLSLang compilation context: built-in resource limits, shader
			 * includer, GLSL profile, target version and message filter.
			 * @note Held by pointer so that <glslang/Public/ShaderLang.h> stays OUT of this
			 * header. Every one of these fields is a glslang type (TBuiltInResource,
			 * TShader::ForbidIncluder, EProfile, EShMessages), so keeping them by value leaked
			 * the whole glslang public header into each of the 21 translation units
			 * including ShaderManager.hpp — and, through Graphics/Renderer.hpp, into 81 more.
			 * Defined in ShaderManager.cpp; never null after a successful onInitialize().
			 */
			struct GLSLangContext;

			PrimaryServices & m_primaryServices;
			Base::Mutex m_cacheAccess; ///< Held for a lookup or an insertion only, never during a compilation or a file access.
			std::map< size_t, std::shared_ptr< Vulkan::ShaderModule > > m_shaderModules EMEN_GUARDED_BY(m_cacheAccess); ///< Loaded shader modules, keyed by AbstractShader::hash().
			std::map< size_t, std::filesystem::path > m_cachedShaderBinaries EMEN_GUARDED_BY(m_cacheAccess); ///< Disk binary cache index, keyed by shader hash; looked up by checkBinaryFromCache() to skip a recompilation.
			std::filesystem::path m_generatedShadersDirectory;
			std::filesystem::path m_shadersBinariesDirectory;
			std::unique_ptr< GLSLangContext > m_glslang;
			/* NOTE: Written once before initialize() (setTargetAPIVersion()), read-only afterwards from any compiling thread. */
			uint32_t m_targetAPIVersion{IsMacOS ? VK_API_VERSION_1_2 : VK_API_VERSION_1_3};
			bool m_showInformation{false};
			bool m_showSourceCode{false};
			bool m_sourceCodeDumpEnabled{false};
			bool m_binaryCacheEnabled{false};
			ShaderSourceWatcher m_sourceWatcher;
	};
}
