# Base files
set(EMERAUDE_HEADER_FILES
    # Net
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/APIClient.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/APIRequestItem.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/DownloadItem.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/Manager.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/NetworkInterfaces.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/SerialPort.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/TCPClient.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/TCPServer.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/UDPClient.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/Types.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/WiFiScanner.hpp
    # PlatformSpecific
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/CyclePacer.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/StorageInfo.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Helpers.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/SystemInfo.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/SystemLocation.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Types.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/UserInfo.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/VideoCaptureDevice.hpp
    # ROOT
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Arguments.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Constants.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/emeraude_export.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/FaultInjection.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/FileSystem.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Identification.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PrimaryServices.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ServiceInterface.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SettingKeys.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Settings.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SettingsKeyRestoration.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemNotification.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Tracer.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/User.hpp
)

set(EMERAUDE_SOURCE_FILES
    # Net
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/APIClient.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/APIClient.console.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/Manager.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/Manager.console.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/NetworkInterfaces.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/TCPClient.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/TCPServer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/UDPClient.cpp
    # PlatformSpecific
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/CyclePacer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/SystemInfo.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/SystemLocation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/UserInfo.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/VideoCaptureDevice.cpp
    # ROOT
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Arguments.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Arguments.console.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/FaultInjection.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/FileSystem.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/FileSystem.console.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/PrimaryServices.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Settings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Settings.console.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SettingsKeyRestoration.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SystemNotification.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Tracer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/User.cpp
)

# Per-OS files
if ( UNIX AND NOT APPLE )
    message("Prepare sources for building Emeraude-Engine for Linux.")

    list(APPEND EMERAUDE_SOURCE_FILES
        # Net
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/SerialPort.linux.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/WiFiScanner.linux.cpp
        # PlatformSpecific
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/StorageInfo.linux.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Helpers.linux.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Process.posix.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/TerminationSignals.posix.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/SystemInfo.linux.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/SystemLocation.posix.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/UserInfo.linux.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/VideoCaptureDevice.linux.cpp
    )
endif ()

if ( APPLE )
    message("Prepare sources for building Emeraude-Engine for macOS.")

    list(APPEND EMERAUDE_SOURCE_FILES
        # Net
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/SerialPort.mac.mm
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/WiFiScanner.mac.mm
        # PlatformSpecific
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/StorageInfo.mac.mm
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/AppKitDefaults.mac.mm
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Helpers.mac.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/MicrophoneAccess.mac.mm
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/ProcessActivity.mac.mm
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Process.posix.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/TerminationSignals.posix.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/SystemInfo.mac.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/SystemLocation.posix.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/UserInfo.mac.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/VideoCaptureDevice.mac.mm
    )
endif ()

if ( MSVC )
    message("Prepare sources for building Emeraude-Engine for Windows.")

    list(APPEND EMERAUDE_SOURCE_FILES
        # Net
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/SerialPort.windows.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/WiFiScanner.windows.cpp
        # PlatformSpecific
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/StorageInfo.windows.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Helpers.windows.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/SystemInfo.windows.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/SystemLocation.windows.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/UserInfo.windows.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/VideoCaptureDevice.windows.cpp
    )
endif ()

if ( EMERAUDE_BUILD_SERVICES_ONLY )
    message("Prepare sources for building Emeraude-Engine as a service provider.")
else ()
    message("Prepare sources for building Emeraude-Engine.")

    # Globbing
    set(
        EMERAUDE_DIRECTORIES
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Scenes::Loaders
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Animations
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Audio
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Console
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Graphics
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Input
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Overlay
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Physics
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Resources
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Saphir
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Scenes
        ${CMAKE_CURRENT_SOURCE_DIR}/src/TileWorld
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Tool
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Vulkan
    )

    foreach ( EMERAUDE_DIRECTORY ${EMERAUDE_DIRECTORIES} )
        file(GLOB_RECURSE EMERAUDE_DIRECTORY_EMERAUDE_HEADER_FILES ${EMERAUDE_DIRECTORY}/*.hpp)
        list(APPEND EMERAUDE_HEADER_FILES ${EMERAUDE_DIRECTORY_EMERAUDE_HEADER_FILES})

        file(GLOB_RECURSE EMERAUDE_DIRECTORY_EMERAUDE_SOURCE_FILES ${EMERAUDE_DIRECTORY}/*.cpp)
        list(APPEND EMERAUDE_SOURCE_FILES ${EMERAUDE_DIRECTORY_EMERAUDE_SOURCE_FILES})
    endforeach ()
    
    list(APPEND EMERAUDE_HEADER_FILES
        # Help
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Help/AbstractDoc.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Help/ArgumentDoc.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Help/ShortcutDoc.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Help/Lexicon.hpp
        # PlatformSpecific
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/Abstract.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/CustomMessage.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/Message.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/OpenFile.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/SaveFile.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/TextInput.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/Types.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Commands.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Notification.hpp
        # ROOT
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Core.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/CursorAtlas.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformManager.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Notifier.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Window.hpp
    )

    list(APPEND EMERAUDE_SOURCE_FILES
        # Help
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Help/ArgumentDoc.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Help/ShortcutDoc.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Help/Lexicon.cpp
        # PlatformSpecific
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/Types.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Commands.cpp
        # ROOT
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Core.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Core.console.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Core.startup.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/CursorAtlas.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformManager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Notifier.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Window.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Window.console.cpp
    )

    # Per-OS files
    if ( UNIX AND NOT APPLE )
        message("Prepare sources for building Emeraude-Engine for Linux.")

        list(APPEND EMERAUDE_SOURCE_FILES
            # PlatformSpecific
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/CustomMessage.linux.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/Message.linux.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/OpenFile.linux.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/SaveFile.linux.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/TextInput.linux.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Commands.linux.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Notification.linux.cpp
            # ROOT
            ${CMAKE_CURRENT_SOURCE_DIR}/src/Window.linux.cpp
        )
    endif ()

    if ( APPLE )
        message("Prepare sources for building Emeraude-Engine for macOS.")

        list(APPEND EMERAUDE_SOURCE_FILES
            # PlatformSpecific
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/CustomMessage.mac.mm
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/Message.mac.mm
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/OpenFile.mac.mm
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/SaveFile.mac.mm
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/TextInput.mac.mm
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Commands.mac.mm
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Notification.mac.mm
            ${CMAKE_CURRENT_SOURCE_DIR}/src/Input/Manager.mac.mm
            # ROOT
            ${CMAKE_CURRENT_SOURCE_DIR}/src/Window.mac.mm
        )
    endif ()

    if ( MSVC )
        message("Prepare sources for building Emeraude-Engine for Windows.")

        list(APPEND EMERAUDE_SOURCE_FILES
            # PlatformSpecific
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/CustomMessage.windows.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/Message.windows.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/OpenFile.windows.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/SaveFile.windows.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Dialog/TextInput.windows.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Commands.windows.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/src/PlatformSpecific/Desktop/Notification.windows.cpp
            # ROOT
            ${CMAKE_CURRENT_SOURCE_DIR}/src/Window.windows.cpp
        )
    endif ()
endif ()

# NOTE: The engine's Objective-C++ sources are written for ARC (no retain / release anywhere): compiled without it, every
# alert, notification and capture session leaked (triad 14, 2026-10-01). Each .mm refuses to build without it.
if ( APPLE )
    foreach ( EMERAUDE_SOURCE_FILE IN LISTS EMERAUDE_SOURCE_FILES )
        if ( EMERAUDE_SOURCE_FILE MATCHES "\\.mm$" )
            set_source_files_properties(${EMERAUDE_SOURCE_FILE} PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
        endif ()
    endforeach ()
endif ()
