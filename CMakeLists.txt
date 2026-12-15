cmake_minimum_required(VERSION 3.18)
project(obs-lgx LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(LGX_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../lgx2userspace/src/liblgx" CACHE PATH "Path to lgx2userspace src/liblgx")
set(OBS_TAG "33.0.3" CACHE STRING "OBS Studio tag to sparse-checkout for libobs headers if OBS_HEADERS is not provided")
set(OBS_HEADERS "" CACHE PATH "Optional path to existing libobs headers directory")

if(NOT EXISTS "${LGX_ROOT}/src/CapturePipeline.cpp")
    message(FATAL_ERROR "liblgx not found at LGX_ROOT=${LGX_ROOT}")
endif()

if(NOT OBS_HEADERS)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/obs-studio/libobs/obs-module.h")
        set(OBS_HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/obs-studio/libobs")
    else()
        set(_OBS_CHECKOUT "${CMAKE_BINARY_DIR}/_deps/obs-studio")
        if(NOT EXISTS "${_OBS_CHECKOUT}/libobs/obs-module.h")
            find_package(Git REQUIRED)
            message(STATUS "Fetching libobs headers for OBS Studio ${OBS_TAG}...")
            execute_process(
                COMMAND "${GIT_EXECUTABLE}" clone --depth 1 --branch "${OBS_TAG}" --filter=blob:none --sparse
                        https://github.com/obsproject/obs-studio.git "${_OBS_CHECKOUT}"
                RESULT_VARIABLE _GIT_RES
            )
            if(NOT _GIT_RES EQUAL 0)
                message(FATAL_ERROR "Failed to clone obs-studio headers for tag ${OBS_TAG}")
            endif()
            execute_process(
                COMMAND "${GIT_EXECUTABLE}" -C "${_OBS_CHECKOUT}" sparse-checkout set libobs
                RESULT_VARIABLE _SPARSE_RES
            )
            if(NOT _SPARSE_RES EQUAL 0)
                message(FATAL_ERROR "Failed to sparse-checkout libobs headers")
            endif()
        endif()
        set(OBS_HEADERS "${_OBS_CHECKOUT}/libobs")
    endif()
endif()

set(LIBLGX_CORE_SOURCES
    "${LGX_ROOT}/src/lgxdevice.cpp"
    "${LGX_ROOT}/src/CapturePipeline.cpp"
    "${LGX_ROOT}/src/NoSignalCard.cpp"
    "${LGX_ROOT}/src/FrameBuilder.cpp"
    "${LGX_ROOT}/src/BufferReorderer.cpp"
    "${LGX_ROOT}/src/AudioGate.cpp"
    "${LGX_ROOT}/src/SignalStatus.cpp"
    "${LGX_ROOT}/src/NullVideoOutput.cpp"
    "${LGX_ROOT}/src/NullAudioOutput.cpp"
    "${LGX_ROOT}/src/FakeUsbStream.cpp"
    "${LGX_ROOT}/src/SimpleErrorSink.cpp"
    "${LGX_ROOT}/src/logging/NOOPLogger.cpp"
    "${LGX_ROOT}/src/logging/ChronoLogger.cpp"
)

set(LIBLGX_USB_SOURCES
    "${LGX_ROOT}/liblgx-usb/src/usb/UsbStream.cpp"
    "${LGX_ROOT}/liblgx-usb/src/usb/CommandBridge.cpp"
    "${LGX_ROOT}/liblgx-usb/src/usb/Bootstrapper.cpp"
    "${LGX_ROOT}/liblgx-usb/src/usb/StatusMonitor.cpp"
    "${LGX_ROOT}/liblgx-usb/src/usb/CaptureStream.cpp"
    "${LGX_ROOT}/liblgx-usb/src/usb/UsbContext.cpp"
    "${LGX_ROOT}/liblgx-usb/src/usb/DeviceSession.cpp"
    "${LGX_ROOT}/liblgx-usb/src/bootstrap/commanddata_lgx.cpp"
    "${LGX_ROOT}/liblgx-usb/src/bootstrap/commanddata_lgx2.cpp"
)

add_library(obs-lgx MODULE
    src/obs-lgx-plugin.cpp
    ${LIBLGX_CORE_SOURCES}
    ${LIBLGX_USB_SOURCES}
)

target_compile_definitions(obs-lgx PRIVATE GC550_SUPPORT)
if(MSVC)
    target_compile_options(obs-lgx PRIVATE /W4)
else()
    target_compile_options(obs-lgx PRIVATE -Wall -Wextra)
    if(MINGW)
        target_link_options(obs-lgx PRIVATE -static-libgcc -static-libstdc++ -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic)
    endif()
endif()

target_include_directories(obs-lgx PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/config"
    "${OBS_HEADERS}"
    "${LGX_ROOT}/src"
    "${LGX_ROOT}/liblgx-usb/src"
)

if(APPLE)
    set(OBS_APP "/Applications/OBS.app" CACHE PATH "Path to OBS.app")
    set(OBS_LIB "${OBS_APP}/Contents/Frameworks/libobs.framework/Versions/A/libobs")
    if(NOT EXISTS "${OBS_LIB}")
        message(FATAL_ERROR "libobs not found at ${OBS_LIB}")
    endif()

    find_package(PkgConfig REQUIRED)
    pkg_check_modules(LIBUSB REQUIRED IMPORTED_TARGET libusb-1.0)
    find_library(LIBUSB_DYLIB NAMES usb-1.0 libusb-1.0.0.dylib libusb-1.0.dylib HINTS ${LIBUSB_LIBRARY_DIRS} REQUIRED)
    find_path(SIMDE_INCLUDE_DIR NAMES simde/x86/sse2.h HINTS ${LIBUSB_INCLUDE_DIRS} /opt/homebrew/include /usr/local/include)
    if(NOT SIMDE_INCLUDE_DIR)
        message(FATAL_ERROR "simde headers not found (install via: brew install simde)")
    endif()

    target_include_directories(obs-lgx PRIVATE ${LIBUSB_INCLUDE_DIRS} "${SIMDE_INCLUDE_DIR}")
    foreach(_inc IN LISTS LIBUSB_INCLUDE_DIRS)
        get_filename_component(_parent "${_inc}" DIRECTORY)
        target_include_directories(obs-lgx PRIVATE "${_parent}")
    endforeach()

    target_link_libraries(obs-lgx PRIVATE
        "${OBS_LIB}"
        "${LIBUSB_DYLIB}"
    )

    set_target_properties(obs-lgx PROPERTIES
        BUNDLE TRUE
        BUNDLE_EXTENSION "plugin"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/data/Info.plist.in"
        OUTPUT_NAME "obs-lgx"
        BUILD_RPATH "@loader_path/../Frameworks;@executable_path/../Frameworks"
        INSTALL_RPATH "@loader_path/../Frameworks;@executable_path/../Frameworks"
    )

    add_custom_command(TARGET obs-lgx POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/data/locale"
            "$<TARGET_BUNDLE_CONTENT_DIR:obs-lgx>/Resources/locale"
        COMMAND ${CMAKE_COMMAND}
            -DBUNDLE_DIR=$<TARGET_BUNDLE_DIR:obs-lgx>
            -DTARGET_EXE=$<TARGET_FILE:obs-lgx>
            -DLIBUSB_DYLIB=${LIBUSB_DYLIB}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/BundleMacOsLibusb.cmake"
        COMMENT "Bundling locale, libusb-1.0.0.dylib (LGPL), and ad-hoc signing obs-lgx.plugin"
        VERBATIM
    )

    install(DIRECTORY "$<TARGET_BUNDLE_DIR:obs-lgx>"
        DESTINATION "$ENV{HOME}/Library/Application Support/obs-studio/plugins"
        USE_SOURCE_PERMISSIONS
    )
elseif(WIN32)
    set(OBS_INSTALL_DIR "C:/Program Files/obs-studio" CACHE PATH "Path to OBS Studio installation or SDK")
    find_library(OBS_LIB NAMES obs
        HINTS
            "${OBS_INSTALL_DIR}/bin/64bit"
            "${OBS_INSTALL_DIR}/lib"
            "${OBS_INSTALL_DIR}"
    )
    if(NOT OBS_LIB AND MINGW)
        find_file(OBS_LIB NAMES obs.dll
            HINTS
                "${OBS_INSTALL_DIR}/bin/64bit"
                "${OBS_INSTALL_DIR}"
        )
    endif()
    if(NOT OBS_LIB)
        message(FATAL_ERROR "OBS library (obs.lib or obs.dll) not found. Set -DOBS_INSTALL_DIR=... or -DOBS_LIB=...")
    endif()

    set(LIBUSB_DIR "" CACHE PATH "Optional path to prebuilt libusb Windows SDK")
    if(LIBUSB_DIR)
        find_path(LIBUSB_INCLUDE_DIR NAMES libusb-1.0/libusb.h libusb.h
            HINTS "${LIBUSB_DIR}/include"
        )
        find_library(LIBUSB_LIBRARY NAMES usb-1.0 libusb-1.0
            HINTS
                "${LIBUSB_DIR}/VS2022/MS64/dll"
                "${LIBUSB_DIR}/VS2022/MS64/static"
                "${LIBUSB_DIR}/VS2019/MS64/dll"
                "${LIBUSB_DIR}/MinGW64/dll"
                "${LIBUSB_DIR}/MinGW64/static"
                "${LIBUSB_DIR}/lib"
        )
        if(NOT LIBUSB_INCLUDE_DIR OR NOT LIBUSB_LIBRARY)
            message(FATAL_ERROR "libusb not found under LIBUSB_DIR=${LIBUSB_DIR}")
        endif()
        target_include_directories(obs-lgx PRIVATE "${LIBUSB_INCLUDE_DIR}")
        target_link_libraries(obs-lgx PRIVATE "${OBS_LIB}" "${LIBUSB_LIBRARY}" setupapi)
    else()
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(LIBUSB REQUIRED IMPORTED_TARGET libusb-1.0)
        target_include_directories(obs-lgx PRIVATE ${LIBUSB_INCLUDE_DIRS})
        foreach(_inc IN LISTS LIBUSB_INCLUDE_DIRS)
            get_filename_component(_parent "${_inc}" DIRECTORY)
            target_include_directories(obs-lgx PRIVATE "${_parent}")
        endforeach()
        target_link_libraries(obs-lgx PRIVATE "${OBS_LIB}" PkgConfig::LIBUSB setupapi)
    endif()

    set_target_properties(obs-lgx PROPERTIES
        PREFIX ""
        OUTPUT_NAME "obs-lgx"
    )

    install(TARGETS obs-lgx
        LIBRARY DESTINATION "obs-plugins/64bit"
        RUNTIME DESTINATION "obs-plugins/64bit"
    )
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/data/locale"
        DESTINATION "data/obs-plugins/obs-lgx"
    )
else()
    message(FATAL_ERROR "obs-lgx currently supports macOS and Windows builds")
endif()
