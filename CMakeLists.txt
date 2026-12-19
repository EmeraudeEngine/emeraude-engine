#######################################################################
## CMake configuration
cmake_minimum_required(VERSION 3.25.1)
cmake_policy(SET CMP0042 NEW) # MACOSX_RPATH is enabled by default.
cmake_policy(SET CMP0091 NEW) # MSVC runtime library flags are selected by an abstraction.
#cmake_policy(SET CMP0177 NEW) # Normalize all install path 3.31

# Adds custom CMake scripts/modules
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)

message("[EmeraudeEngine] Using CMake ${CMAKE_VERSION}")

#######################################################################
## Configure the parallel job count.
cmake_host_system_information(RESULT DETECTED_JOB_COUNT QUERY NUMBER_OF_PHYSICAL_CORES)

set(JOB_COUNT ${DETECTED_JOB_COUNT} CACHE STRING "The number of job used for compilation. Default auto.")
set(CMAKE_BUILD_PARALLEL_LEVEL ${JOB_COUNT})

message("[EmeraudeEngine] Job processes used : ${CMAKE_BUILD_PARALLEL_LEVEL}")

#######################################################################
## Declare project and options.
option(EMERAUDE_BUILD_SERVICES_ONLY "Build only the Emeraude-Engine services (Default Off)" Off)

if ( EMERAUDE_BUILD_SERVICES_ONLY )
	set(BINARY_NAME EmeraudeServices)
else ()
	set(BINARY_NAME Emeraude)
endif ()

# NOTE: An explicit macOS SDK, set before project(). Without -isysroot (CMake 4 no longer sets one), Apple clang adds a
# USER -I/usr/local/include, searched before every -isystem: an installed Vulkan SDK's or Homebrew's headers there won
# over the external dependencies' (measured 2026-10-11: glslang and vulkan headers of a 1.4.357 SDK in /usr/local).
# Only as the TOP-LEVEL project: it must precede the first project(), which resolves it. A consumer that adds this
# project after its own project() sets it itself before that call (an unresolved "macosx" reached clang verbatim:
# "no such sysroot directory", every standard header missing — macOS peer, 2026-10-11).
if ( CMAKE_HOST_APPLE AND NOT CMAKE_OSX_SYSROOT AND CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR )
	set(CMAKE_OSX_SYSROOT "macosx" CACHE STRING "The macOS SDK (resolved by xcrun)." FORCE)
endif ()

project(
	${BINARY_NAME}
	VERSION 1.5.1
	DESCRIPTION "Emeraude-Engine is an open-source (LGPLv3) 3D Graphics engine using Vulkan and written in C++20."
	HOMEPAGE_URL "https://github.com/EmeraudeEngine/emeraude-engine"
	LANGUAGES C CXX
)

set_property(GLOBAL PROPERTY USE_FOLDERS On)

set(CMAKE_VERBOSE_MAKEFILE On)
set(CMAKE_EXPORT_COMPILE_COMMANDS On)

#######################################################################
## Build type
set(CMAKE_CONFIGURATION_TYPES Debug Release RelWithDebInfo MinSizeRel)

if ( MSVC )
	if ( MSVC_BUILD_TYPE )
		set(CMAKE_BUILD_TYPE ${MSVC_BUILD_TYPE})
	elseif ( NOT CMAKE_BUILD_TYPE )
		message(FATAL_ERROR "[EmeraudeEngine] Set -DMSVC_BUILD_TYPE=Debug|Release|RelWithDebInfo|MinSizeRel on Windows.")
	endif ()
elseif ( NOT CMAKE_BUILD_TYPE )
	set(CMAKE_BUILD_TYPE Release)
endif ()

message("[EmeraudeEngine] Build type : ${CMAKE_BUILD_TYPE}")

# Configure output directory by compilation type.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>")

# Emeraude libraries project variables and options.
set(EMERAUDE_COMPILATION_DIR "" CACHE STRING "Declare where the project is compiled. For macOS this should point the 'package.app' in the compilation folder.")
option(EMERAUDE_INFOS_DEFAULTS "Declare every settings keys defaults to produce logs (Default Off)." Off)
option(EMERAUDE_RENDERING_HIGH_QUALITY_DEFAULTS "Declare every settings keys defaults for a high quality rendering (Default Off)." Off)
option(EMERAUDE_CAPTURE_DEFAULTS "Declare every settings keys defaults for capturing and recording features (Default Off)." Off)
option(EMERAUDE_USE_STATIC_RUNTIME "Build Emeraude-Engine with the static MSVC runtime (Windows only, Default Off)." Off)

option(EMERAUDE_USE_FULL_EXPORTS "Export the whole annotated public API (EMEN_API + EMEN_LEAN_API) (Windows only)." "${MSVC}")
option(EMERAUDE_USE_LEAN_EXPORTS "Export only the scopes annotated EMEN_LEAN_API, i.e. those actually consumed by the embedding application (Windows only)." Off)

if ( EMERAUDE_USE_FULL_EXPORTS AND EMERAUDE_USE_LEAN_EXPORTS )
	message(FATAL_ERROR "[EmeraudeEngine] EMERAUDE_USE_FULL_EXPORTS and EMERAUDE_USE_LEAN_EXPORTS are mutually exclusive. Enable exactly one (or neither to fall back on WINDOWS_EXPORT_ALL_SYMBOLS).")
endif ()

# The sanitizers (EMERAUDE_ENABLE_ASAN / LSAN / TSAN / UBSAN / MSAN) are emeraude-base options: base declares them,
# checks what the toolchain offers and carries the flags to the whole cascade (emeraude-base README.md § Options).
option(EMERAUDE_ENABLE_IMGUI "Enable 'libimgui' library. Adds a GUI to the engine [LOCAL] (Default Off)." Off)

# Debug preprocessor macros control (Ignored in Release).
option(EMERAUDE_DEBUG_KEYBOARD_INPUT "Enable printing of events to the console from keyboard inputs (Default Off)." Off)
option(EMERAUDE_DEBUG_POINTER_INPUT "Enable printing of events to the console from pointer inputs (Default Off)." Off)
option(EMERAUDE_DEBUG_POINTER_HEAVY_INPUT "Enable printing of events to the console from pointer heavy (move/wheel) inputs (Default Off)." Off)
option(EMERAUDE_DEBUG_WINDOW_EVENTS "Enable printing of events to the console from window events (Default Off)." Off)
option(EMERAUDE_DEBUG_VULKAN_TRACKING "Enable printing of Vulkan objects lifespan (Default Off)." Off)
option(EMERAUDE_FAULT_INJECTION "Enable the startup fault injection (--inject-startup-failure=SERVICE) and its test executable: a TEST build only, never a release (Default Off)." Off)
option(EMERAUDE_ENABLE_RENDERDOC "Enable RenderDoc in-application API for GPU frame capture. The RenderDoc sources (~219 MB) are fetched by cmake/SetupRenderDoc.cmake ONLY when this is On [FETCHED] (Default Off)." Off)

# Create constant variable for dependency inclusions
get_filename_component(TEMP_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src ABSOLUTE)
set(EMERAUDE_SOURCE_DIR ${TEMP_DIR} CACHE STRING "Emeraude-Engine source directory.")

# Create constant variable for dependency inclusions
get_filename_component(TEMP_DIR ${CMAKE_CURRENT_SOURCE_DIR}/dependencies ABSOLUTE)
set(EMERAUDE_DEPENDENCIES_DIR ${TEMP_DIR} CACHE STRING "Emeraude-Engine dependencies directory.")

# The target architecture on Linux and Windows, DERIVED like emeraude-base derives it (its docs/integration.md § 1),
# never assumed: a hard-coded "x86_64" made a Linux arm64 configure use the x86_64 external dependencies (2026-12-19).
# The value reaches the base, which refuses anything but x86_64 / arm64. macOS takes CMAKE_OSX_ARCHITECTURES below.
if ( NOT APPLE AND NOT DEFINED APP_ARCH )
	if ( MSVC AND CMAKE_CXX_COMPILER_ARCHITECTURE_ID )
		set(_emeraude_target_processor "${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}")
	else ()
		set(_emeraude_target_processor "${CMAKE_SYSTEM_PROCESSOR}")
	endif ()
	string(TOLOWER "${_emeraude_target_processor}" _emeraude_target_processor_lower)
	if ( _emeraude_target_processor_lower MATCHES "^(x86_64|amd64|x64)$" )
		set(APP_ARCH "x86_64")
	elseif ( _emeraude_target_processor_lower MATCHES "^(aarch64|arm64)$" )
		set(APP_ARCH "arm64")
	else ()
		message(FATAL_ERROR "[EmeraudeEngine] Unsupported target architecture '${_emeraude_target_processor}' (CMAKE_SYSTEM_PROCESSOR '${CMAKE_SYSTEM_PROCESSOR}'): the external dependencies are published for x86_64 and arm64 only.")
	endif ()
endif ()

# Common libraries directory
if ( UNIX AND NOT APPLE )
	message("[EmeraudeEngine] Linux platform detected !")

	message("[EmeraudeEngine] Linux platform targets arch ${APP_ARCH}")
elseif ( APPLE )
	message("[EmeraudeEngine] Apple platform detected ! macOS architecture : ${CMAKE_OSX_ARCHITECTURES}, default target SDK : ${CMAKE_OSX_DEPLOYMENT_TARGET}")

	if ( "${CMAKE_OSX_ARCHITECTURES}" STREQUAL "x86_64" )
		set(APP_ARCH "x86_64")
		set(APP_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum SDK for macOS.")
	elseif ( "${CMAKE_OSX_ARCHITECTURES}" STREQUAL "arm64" )
		set(APP_ARCH "arm64")
		set(APP_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum SDK for macOS.")
	else ()
		message(FATAL_ERROR "[EmeraudeEngine] Please specify the architecture for macOS with -DCMAKE_OSX_ARCHITECTURES=x86_64 or -DCMAKE_OSX_ARCHITECTURES=arm64 !")
	endif ()

	# NOTE: TO be sure
	set(CMAKE_OSX_ARCHITECTURES ${APP_ARCH})
	set(CMAKE_OSX_DEPLOYMENT_TARGET ${APP_OSX_DEPLOYMENT_TARGET})

	message("[EmeraudeEngine] Apple platform targets arch ${APP_ARCH} with SDK ${APP_OSX_DEPLOYMENT_TARGET}")
elseif ( MSVC )
	message("[EmeraudeEngine] Windows platform detected !")

	message("[EmeraudeEngine] Windows platform targets arch ${APP_ARCH}")

	if ( EMERAUDE_USE_STATIC_RUNTIME )
		message("[EmeraudeEngine] Using static MSVC Runtime library!")

		if ( NOT CMAKE_MSVC_RUNTIME_LIBRARY )
			# Set /MT or /MTd compiler flag.
			set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
		else ()
			message("[EmeraudeEngine] CMAKE_MSVC_RUNTIME_LIBRARY variable already setup from top project. Skipping ...")
		endif ()

	else ()
		message("[EmeraudeEngine] Using dynamic MSVC Runtime library!")

		if ( NOT CMAKE_MSVC_RUNTIME_LIBRARY )
			# Set /MD or /MDd compiler flag (Default behavior).
			set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
		else ()
			message("[EmeraudeEngine] CMAKE_MSVC_RUNTIME_LIBRARY variable already setup from top project. Skipping ...")
		endif ()

	endif ()

	# Remove default MSVC flags added by CMake to avoid D9025 warnings
	string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
	string(REPLACE "/Ob2" "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
endif ()

#######################################################################
## Foundation library (emeraude-base)
# Provides Base/*, platform/config headers, and the external dependencies. Cloned if
# absent, then add_subdirectory'd. Pulled in BEFORE the engine target so its targets
# (emeraude::base*) and exported variables (EMERAUDE_EXT_LIBS_* …) are available.
include(InstallEmeraudeBase)

# emeraude-base owns the Setup*.cmake for every ext-deps-generator library (incl. ones only
# the engine uses: ufbx, fastgltf, simdjson, taglib, bc7enc, cpu_features, hwloc, libvpx). Add its
# cmake/ dir so the engine can include(Setup<Lib>) from there.
list(APPEND CMAKE_MODULE_PATH ${EMERAUDE_BASE_CMAKE_DIR})

# Print out project paths
message("[EmeraudeEngine] Project directory: ${CMAKE_SOURCE_DIR}, current : ${CMAKE_CURRENT_SOURCE_DIR}")
message("[EmeraudeEngine] Binary directory: ${CMAKE_BINARY_DIR}, current : ${CMAKE_CURRENT_BINARY_DIR}")
message("[EmeraudeEngine] Local external dependencies: ${EMERAUDE_EXT_LIBS_PATH}")

#######################################################################
## Pre sources assembly operations.
if ( EMERAUDE_ENABLE_IMGUI )
	include(SetupPreSourcesImGui)
endif ()

#######################################################################
## Project header and source files.
include(PrepareEngineSourceFiles)

#######################################################################
## Declare the library target and configure it per platform.
# NOTE: As the library is published through LGPLv3 licence, the binary must be a shared library.
add_library(${PROJECT_NAME} SHARED ${EMERAUDE_SOURCE_FILES})

# Settings defaults profiles: compile definitions, not a generated header — SettingKeys.hpp must see the same value in
# EVERY translation unit, the consumers' included, whatever their include order.
foreach ( _defaultsProfile IN ITEMS EMERAUDE_RENDERING_HIGH_QUALITY_DEFAULTS EMERAUDE_INFOS_DEFAULTS EMERAUDE_CAPTURE_DEFAULTS )
	if ( ${_defaultsProfile} )
		target_compile_definitions(${PROJECT_NAME} PUBLIC ${_defaultsProfile})
	endif ()
endforeach ()

if ( MSVC )
	if ( EMERAUDE_USE_FULL_EXPORTS OR EMERAUDE_USE_LEAN_EXPORTS )
		emeraude_base_target_enable_pch(${PROJECT_NAME} "${EMERAUDE_BASE_STL_PCH_HEADERS}")

		if ( EMERAUDE_USE_FULL_EXPORTS )
			message(STATUS "[EmeraudeEngine] Explicit exports: FULL (whole annotated public API).")
			target_compile_definitions(${PROJECT_NAME} PUBLIC EMERAUDE_USE_FULL_EXPORTS)
		else ()
			message(STATUS "[EmeraudeEngine] Explicit exports: LEAN (EMEN_LEAN_API scopes only).")
			target_compile_definitions(${PROJECT_NAME} PUBLIC EMERAUDE_USE_LEAN_EXPORTS)
		endif ()

		set(EMERAUDE_WINDOWS_EXPORT_ALL OFF)
	else ()
		message(STATUS "[EmeraudeEngine] PCH disabled on MSVC for '${PROJECT_NAME}' (WINDOWS_EXPORT_ALL_SYMBOLS + PCH break the DLL link).")
		set(EMERAUDE_WINDOWS_EXPORT_ALL ON)
	endif ()
endif ()

if ( APPLE )
	# CMake (since 3.23) rejects a HEADERS file set on a FRAMEWORK target — it cannot place the
	# headers inside the bundle's Headers/ structure. The macOS packaging needs the framework
	# (a downstream application symlinks Emeraude.framework into the CEF helper bundles), so propagate the
	# include path directly instead; consumers read the headers from the source tree anyway.
	target_include_directories(${PROJECT_NAME} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
else ()
	target_sources(${PROJECT_NAME} PUBLIC FILE_SET HEADERS BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src FILES ${EMERAUDE_HEADER_FILES})
endif ()

target_link_directories(${PROJECT_NAME} PUBLIC ${EMERAUDE_EXT_LIBS_LIB_DIR})

# Link the emeraude-base foundation library. PUBLIC so its headers and external
# dependencies propagate to the engine sources and downstream consumers (projet-alpha).
target_link_libraries(${PROJECT_NAME} PUBLIC emeraude::base)

# Platform-specific target properties.
if ( MSVC )
	message("[EmeraudeEngine] Configuring C++ compiler (>= MSVC 2022) for Windows ...")

	# Compile definitions/options come from emeraude-base (EMERAUDE_COMPILE_*).

	set_target_properties(${PROJECT_NAME} PROPERTIES
		C_STANDARD ${EMERAUDE_C_VERSION}
		C_STANDARD_REQUIRED On
		C_EXTENSIONS Off
		CXX_STANDARD ${EMERAUDE_CXX_VERSION}
		CXX_STANDARD_REQUIRED On
		CXX_EXTENSIONS Off
		VERSION ${PROJECT_VERSION}
		WINDOWS_EXPORT_ALL_SYMBOLS ${EMERAUDE_WINDOWS_EXPORT_ALL}
	)

	# Link Secur32 for GetUserNameExW (Extended Security API).
	target_link_libraries(${PROJECT_NAME} PRIVATE Secur32)

	# Link Dwmapi for DwmSetWindowAttribute (title bar light/dark appearance).
	target_link_libraries(${PROJECT_NAME} PRIVATE Dwmapi)

	# Link Iphlpapi for GetAdaptersAddresses (Net::NetworkInterfaces).
	target_link_libraries(${PROJECT_NAME} PRIVATE Iphlpapi)
elseif ( APPLE )
	message("[EmeraudeEngine] Configuring C++ compiler (>= AppleClang 17.0) for macOS ...")

	# Compile definitions/options come from emeraude-base (EMERAUDE_COMPILE_*).
	set_target_properties(${PROJECT_NAME} PROPERTIES
		C_STANDARD ${EMERAUDE_C_VERSION}
		C_STANDARD_REQUIRED On
		C_EXTENSIONS Off
		CXX_STANDARD ${EMERAUDE_CXX_VERSION}
		CXX_STANDARD_REQUIRED On
		CXX_EXTENSIONS Off
		VERSION ${PROJECT_VERSION}
		SOVERSION ${PROJECT_VERSION_MAJOR}
		FRAMEWORK TRUE
		FRAMEWORK_VERSION ${PROJECT_VERSION}
		MACOSX_FRAMEWORK_IDENTIFIER org.ln-isle.emeraude
		INSTALL_NAME_DIR "@rpath"
		MACOSX_RPATH TRUE
	)

	# Link UniformTypeIdentifiers framework for UTType (macOS 11.0+)
	target_link_libraries(${PROJECT_NAME} PRIVATE "-framework UniformTypeIdentifiers")

	# Link CoreWLAN framework for WiFi scanner.
	target_link_libraries(${PROJECT_NAME} PRIVATE "-framework CoreWLAN")

	# Link DiskArbitration framework for disk info (removable detection).
	target_link_libraries(${PROJECT_NAME} PRIVATE "-framework DiskArbitration")

	# Link CoreFoundation framework for the bundle lookup (PlatformSpecific::pinVulkanLoaderToBundledDriver()).
	target_link_libraries(${PROJECT_NAME} PRIVATE "-framework CoreFoundation")

	# Link CoreGraphics and IOKit for the display wake before the window (PlatformSpecific::wakeDisplays()).
	target_link_libraries(${PROJECT_NAME} PRIVATE "-framework CoreGraphics" "-framework IOKit")
elseif ( UNIX )
	message("[EmeraudeEngine] Configuring C++ compiler (>= G++13.3) for Linux ...")

	# Compile definitions/options come from emeraude-base (EMERAUDE_COMPILE_*).
	# INSTALL_RPATH: without it, CMake bakes the ABSOLUTE build-machine path of the
	# ext-deps lib directory into the shared library's DT_RUNPATH. That directory only
	# holds static archives (every runtime dependency of libEmeraude is a system lib),
	# so the entry is vestigial at runtime — but it leaks the build tree into shipped
	# binaries and trips the consumers' packaging portability checks (a consumer's
	# deploy/package.py fails on any absolute RPATH/RUNPATH since the AppImage field
	# incident where the same pattern made a library unresolvable). "$ORIGIN" keeps
	# resolution relative to wherever the library is installed.
	set_target_properties(${PROJECT_NAME} PROPERTIES
		C_STANDARD ${EMERAUDE_C_VERSION}
		C_STANDARD_REQUIRED On
		C_EXTENSIONS Off
		CXX_STANDARD ${EMERAUDE_CXX_VERSION}
		CXX_STANDARD_REQUIRED On
		CXX_EXTENSIONS Off
		VERSION ${PROJECT_VERSION}
		SOVERSION ${PROJECT_VERSION_MAJOR}
		INSTALL_RPATH "$ORIGIN"
		BUILD_WITH_INSTALL_RPATH TRUE
	)
else ()
	message(FATAL_ERROR "[EmeraudeEngine] Unsupported platform/compiler! NOTE: If you are on Windows be sure to use 'Visual Studio 2022' (>=).")
endif ()

target_compile_definitions(${PROJECT_NAME} PUBLIC ${EMERAUDE_COMPILE_DEFINITIONS})

message("[EmeraudeEngine] '${PROJECT_NAME}' will be compiled with definitions: ${EMERAUDE_COMPILE_DEFINITIONS}")

target_compile_options(${PROJECT_NAME} PUBLIC ${EMERAUDE_COMPILE_OPTIONS})

message("[EmeraudeEngine] '${PROJECT_NAME}' will be compiled with flags: ${EMERAUDE_COMPILE_OPTIONS}")

target_include_directories(${PROJECT_NAME} SYSTEM PUBLIC
    ${CMAKE_BINARY_DIR}/include
    ${EMERAUDE_EXT_LIBS_INCLUDE_DIR}
)

#######################################################################
## Dependencies
# Common cmake switch to turn to OFF for ever below dependencies.
set(BUILD_SHARED_LIBS Off CACHE BOOL "" FORCE)

# Set to what binary the dependencies will be linked.
set(TARGET_BINARY_FOR_SETUP ${PROJECT_NAME})

# Magic Enum (engine-only)
target_include_directories(${PROJECT_NAME} SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/dependencies/magic_enum/include)

# TagLib (engine-only audio metadata)
if ( NOT EMERAUDE_BUILD_SERVICES_ONLY )
	include(SetupTagLib)
endif ()

include(SetupCPUFeatures)

include(SetupHWLOC)

if ( NOT EMERAUDE_BUILD_SERVICES_ONLY )
	# Threads are provided by emeraude::base (its ThreadPool) and inherited transitively.

	include(SetupVulkan) # Using add_subdirectory()

	include(SetupGLFW) # Using add_subdirectory()

	include(SetupReproc) # Using add_subdirectory()

	include(SetupFastGLTF)

	include(SetupSimdjson) # JSON parsing — fastgltf's backend, MUST come after SetupFastGLTF (static link order)

	include(SetupUFBX) # FBX parsing library

	include(SetupTinyUSDZ) # OpenUSD parsing library (USDA / USDC crate / USDZ)

	include(SetupBC7EncRDO) # BC7 texture compression

	include(SetupKTX) # KTX2 container + Basis transcoder (KHR_texture_basisu)

	include(SetupMeshOptimizer) # Vertex/index codec (EXT_meshopt_compression)

	include(SetupDraco) # Mesh codec (KHR_draco_mesh_compression)

	include(SetupOpenAL)

	if ( EMERAUDE_ENABLE_IMGUI )
		include(SetupPostSourcesImGui)
	endif ()

	include(SetupVideoDeviceCapture)

	include(SetupLibVPX)

	if ( EMERAUDE_ENABLE_RENDERDOC )
		include(SetupRenderDoc)
	endif ()
else ()
	# NOTE: Work-around for multi-builds
	if ( EMERAUDE_ENABLE_IMGUI )
		set(IMGUI_ENABLED On)
	endif ()
endif ()

unset(TARGET_BINARY_FOR_SETUP)

# Every third-party archive (base's + the engine's own) is attached at this point: keep them out of
# the shared library's export table. Without this, the static copies vendored here interpose the
# system libraries of every plugin the host process loads — measured with libpng, where cairo,
# FreeType and gdk-pixbuf behind CEF all bound to the engine's libpng 1.6.58 instead of the system
# libpng16.so.16 1.6.48, and libdecor refused its GTK3 plugin over the conflict.
# jsoncpp is the documented exception: Json::Value is part of the surface a consumer resolves from
# libEmeraude (measured on projet-alpha), and jsoncpp has no system twin to interpose.
# See emeraude-base/cmake/HideThirdPartyExports.cmake.
include(HideThirdPartyExports)

emeraude_base_target_hide_third_party_exports(${PROJECT_NAME} EXCEPT jsoncpp)

#######################################################################
## Write the project C++ config file
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/src/emeraude_config.hpp.in ${CMAKE_BINARY_DIR}/include/emeraude_config.hpp)

if ( EMERAUDE_ENABLE_TSAN )
	message("[EmeraudeEngine] Use env variable : TSAN_OPTIONS=\"suppressions=tsan_suppressions.txt\"")

	file(
		COPY ${CMAKE_CURRENT_SOURCE_DIR}/resources/tsan_suppressions.txt
		DESTINATION ${EMERAUDE_COMPILATION_DIR}
	)
endif ()

# Leak detection exists on Linux only (AppleClang has no LeakSanitizer, MSVC neither): emeraude-base README.md § Options.
if ( ( EMERAUDE_ENABLE_ASAN OR EMERAUDE_ENABLE_LSAN ) AND NOT MSVC AND NOT APPLE )
	message("[EmeraudeEngine] Use env variable : LSAN_OPTIONS=\"suppressions=lsan_suppressions.txt\"")

	file(
		COPY ${CMAKE_CURRENT_SOURCE_DIR}/resources/lsan_suppressions.txt
		DESTINATION ${EMERAUDE_COMPILATION_DIR}
	)
endif ()

if ( NOT "${EMERAUDE_COMPILATION_DIR}" STREQUAL "" )
	# Copy debug file
	if ( CMAKE_BUILD_TYPE STREQUAL "Debug" )
		add_custom_target(copy_debug_files ALL
			COMMAND ${CMAKE_COMMAND} -E copy_if_different
			"${CMAKE_CURRENT_SOURCE_DIR}/resources/vk_layer_settings.txt"
			"${EMERAUDE_COMPILATION_DIR}/vk_layer_settings.txt"
			VERBATIM
		)
	endif ()

	# The engine's Vulkan loader (Vulkan::Loader opens <binary>/vulkan/<loader> by explicit path; on macOS the
	# consumer's bundle carries it in Contents/Frameworks).
	if ( NOT APPLE )
		if ( WIN32 )
			set(_emeraudeLoaderSource "${EMERAUDE_EXT_LIBS_PATH}/vulkan-sdk/lib/vulkan-1.dll")
			set(_emeraudeLoaderName "vulkan-1.dll")
		else ()
			set(_emeraudeLoaderSource "${EMERAUDE_EXT_LIBS_PATH}/vulkan-sdk/lib/libvulkan.so.1")
			set(_emeraudeLoaderName "libvulkan.so.1")
		endif ()

		if ( NOT EXISTS "${_emeraudeLoaderSource}" )
			message(FATAL_ERROR "[EmeraudeEngine] The external dependencies' Vulkan SDK carries no loader ('${_emeraudeLoaderSource}').")
		endif ()

		file(REAL_PATH "${_emeraudeLoaderSource}" _emeraudeLoaderReal)
		file(MAKE_DIRECTORY "${EMERAUDE_COMPILATION_DIR}/vulkan")
		file(COPY_FILE "${_emeraudeLoaderReal}" "${EMERAUDE_COMPILATION_DIR}/vulkan/${_emeraudeLoaderName}" ONLY_IF_DIFFERENT)
	endif ()

	# The validation layer of the external dependencies' Vulkan SDK, found at run time through VK_ADD_LAYER_PATH
	# (PlatformManager prepends this directory).
	if ( EXISTS "${EMERAUDE_EXT_LIBS_PATH}/vulkan-sdk/layers" )
		if ( APPLE )
			set(_emeraudeLayerDirectory "${EMERAUDE_COMPILATION_DIR}/Contents/Resources/vulkan/explicit_layer.d")
		else ()
			set(_emeraudeLayerDirectory "${EMERAUDE_COMPILATION_DIR}/vulkan/explicit_layer.d")
		endif ()

		file(COPY "${EMERAUDE_EXT_LIBS_PATH}/vulkan-sdk/layers/" DESTINATION "${_emeraudeLayerDirectory}")
	endif ()

	# Copy 'gamecontrollerdb.txt' in the compilation directory.
	if ( APPLE )
		file(
			COPY ${CMAKE_CURRENT_SOURCE_DIR}/dependencies/SDL_GameControllerDB/gamecontrollerdb.txt
			DESTINATION ${EMERAUDE_COMPILATION_DIR}/Contents/Resources/data
		)
	else ()
		file(
			COPY ${CMAKE_CURRENT_SOURCE_DIR}/dependencies/SDL_GameControllerDB/gamecontrollerdb.txt
			DESTINATION ${EMERAUDE_COMPILATION_DIR}/data
		)
	endif ()
else ()
	message(STATUS "[EmeraudeEngine] EMERAUDE_COMPILATION_DIR is not set, the compilation directory won't have all files for development ! This is a sub-project warning !")
endif ()

## Template guard (owner decision 2026-10-19): every header and every class template compiled, never linked
if ( APPLE )
	# NOTE: Objective-C++ with ARC (the .mm includes the .cpp): an engine header is Objective-C++ only.
	add_library(EmeraudeTemplateGuard OBJECT ${CMAKE_CURRENT_SOURCE_DIR}/tools/template-guard/TemplateInstantiation.mac.mm)
	set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/tools/template-guard/TemplateInstantiation.mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
else ()
	add_library(EmeraudeTemplateGuard OBJECT ${CMAKE_CURRENT_SOURCE_DIR}/tools/template-guard/TemplateInstantiation.cpp)
endif ()
target_link_libraries(EmeraudeTemplateGuard PRIVATE ${PROJECT_NAME})
# NOTE: The engine's PRIVATE dependencies and definitions too: some headers reach a dependency's header (lightusd). Linked
# as targets, their include directories stay SYSTEM, as in the engine's own translation units.
target_link_libraries(EmeraudeTemplateGuard PRIVATE $<TARGET_PROPERTY:${PROJECT_NAME},LINK_LIBRARIES>)
target_compile_definitions(EmeraudeTemplateGuard PRIVATE $<TARGET_PROPERTY:${PROJECT_NAME},COMPILE_DEFINITIONS>)
# NOTE: The engine is an EXCLUDE_FROM_ALL subproject of its applications: an application makes its own target depend on
# EmeraudeTemplateGuard so its builds compile it (the guard links the engine for its flags: the engine cannot depend on it).

## Startup fault injection executable (EMERAUDE_FAULT_INJECTION, Ave Robustus II P3)
if ( EMERAUDE_FAULT_INJECTION )
	add_executable(EmeraudeStartupFaultInjection ${CMAKE_CURRENT_SOURCE_DIR}/tools/stress/StartupFaultInjection.cpp)
	target_link_libraries(EmeraudeStartupFaultInjection PRIVATE ${PROJECT_NAME})
endif ()

## Texture bake executable (graphics § 39, the baked assets): built on demand only (--target EmeraudeTextureBake)
add_executable(EmeraudeTextureBake EXCLUDE_FROM_ALL ${CMAKE_CURRENT_SOURCE_DIR}/tools/texture-bake/TextureBake.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tools/texture-bake/MaterialBake.cpp)
target_link_libraries(EmeraudeTextureBake PRIVATE ${PROJECT_NAME})

## The MCP relay (emeraude-mcp-relay, docs/subsystems/console/08-7c-the-mcp-relay.md): the stdio bridge an MCP client
# starts (Claude Code, Claude Desktop), relayed to the application's MCP server across its restarts. It links the
# foundation library only (a small binary that starts at once). Built on demand: an application that ships it makes its
# own target depend on EmeraudeMCPRelay and places it beside its binary (Console::Controller::startMCPClientOperation()
# looks for it in FileSystem::binaryDirectory(); macOS: Contents/MacOS of the bundle).
add_executable(EmeraudeMCPRelay EXCLUDE_FROM_ALL
	${CMAKE_CURRENT_SOURCE_DIR}/tools/mcp-relay/main.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tools/mcp-relay/Endpoint.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tools/mcp-relay/Exchange.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tools/mcp-relay/Relay.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tools/mcp-relay/StandardStreams.cpp
)
set_target_properties(EmeraudeMCPRelay PROPERTIES OUTPUT_NAME "emeraude-mcp-relay")
target_include_directories(EmeraudeMCPRelay PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tools/mcp-relay)
target_link_libraries(EmeraudeMCPRelay PRIVATE emeraude::base)
# NOTE: the engine's own definitions and flags (the PARANOID warnings, -Werror, no exceptions): it links the base only.
target_compile_definitions(EmeraudeMCPRelay PRIVATE ${EMERAUDE_COMPILE_DEFINITIONS})
target_compile_options(EmeraudeMCPRelay PRIVATE ${EMERAUDE_COMPILE_OPTIONS})

## ThreadSanitizer stress executables (EMERAUDE_ENABLE_TSAN, decision D12)
if ( EMERAUDE_ENABLE_TSAN )
	add_executable(EmeraudeTrackMixerStress ${CMAKE_CURRENT_SOURCE_DIR}/tools/stress/TrackMixerStress.cpp)
	target_link_libraries(EmeraudeTrackMixerStress PRIVATE ${PROJECT_NAME})
	add_executable(EmeraudeOverlayResizeStress ${CMAKE_CURRENT_SOURCE_DIR}/tools/stress/OverlayResizeStress.cpp)
	target_link_libraries(EmeraudeOverlayResizeStress PRIVATE ${PROJECT_NAME})
	add_executable(EmeraudeResourceJobsStress ${CMAKE_CURRENT_SOURCE_DIR}/tools/stress/ResourceJobsStress.cpp)
	target_link_libraries(EmeraudeResourceJobsStress PRIVATE ${PROJECT_NAME})
	add_executable(EmeraudeInputStateStress ${CMAKE_CURRENT_SOURCE_DIR}/tools/stress/InputStateStress.cpp)
	target_link_libraries(EmeraudeInputStateStress PRIVATE ${PROJECT_NAME})
endif ()

## The tools compile in the engine's ISO dialect: CMake's default (EXTENSIONS ON) would give them -std=gnu++20, where a GNU
# extension used by mistake compiles on GCC / Clang and fails on MSVC only (owner decision 2026-12-19).
foreach ( toolTarget IN ITEMS EmeraudeTemplateGuard EmeraudeStartupFaultInjection EmeraudeTextureBake EmeraudeMCPRelay EmeraudeTrackMixerStress EmeraudeOverlayResizeStress EmeraudeResourceJobsStress EmeraudeInputStateStress )
	if ( TARGET ${toolTarget} )
		set_target_properties(${toolTarget} PROPERTIES C_EXTENSIONS Off CXX_EXTENSIONS Off)
	endif ()
endforeach ()
