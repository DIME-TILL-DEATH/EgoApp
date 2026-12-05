find_package(Qt6 REQUIRED COMPONENTS Core)

if(IOS)
    message(FATAL_ERROR "The legacy SoX converter has no iOS SoX binary in sox_lib; disable the converter on iOS.")
endif()

if(NOT ANDROID AND NOT WIN32 AND NOT APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "No SoX library is configured for platform '${CMAKE_SYSTEM_NAME}'.")
endif()

qt_add_library(converter-lib SHARED
    resampler.cpp resampler.h
    wavutils.cpp wavutils.h
    wavconverterlib_global.h
)

if(ANDROID)
    set(_EGOGIG_SOX_LIBRARY "${CMAKE_CURRENT_SOURCE_DIR}/../sox_lib/lib.android/${CMAKE_ANDROID_ARCH_ABI}/libsox.so")
    if(NOT EXISTS "${_EGOGIG_SOX_LIBRARY}")
        message(FATAL_ERROR "Missing SoX library for Android ABI '${CMAKE_ANDROID_ARCH_ABI}': ${_EGOGIG_SOX_LIBRARY}")
    endif()
    target_link_libraries(converter-lib PUBLIC Qt6::Core "${_EGOGIG_SOX_LIBRARY}")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" _EGOGIG_LINUX_PROCESSOR)
    if(NOT _EGOGIG_LINUX_PROCESSOR MATCHES "^(x86_64|amd64|x64)$")
        message(FATAL_ERROR
            "The bundled Linux SoX library is x86_64 only (detected '${CMAKE_SYSTEM_PROCESSOR}'). "
            "Build or provide a matching SoX library before enabling the legacy WAV converter.")
    endif()

    set(_EGOGIG_SOX_LIBRARY "${CMAKE_CURRENT_SOURCE_DIR}/../sox_lib/lib.linux/libsox.so")
    if(NOT EXISTS "${_EGOGIG_SOX_LIBRARY}")
        message(FATAL_ERROR "Missing Linux SoX library: ${_EGOGIG_SOX_LIBRARY}")
    endif()
    target_link_libraries(converter-lib PUBLIC Qt6::Core "${_EGOGIG_SOX_LIBRARY}")

    if(EGOGIG_ENABLE_RELEASE_PACKAGING AND (CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_CONFIGURATION_TYPES))
        set(DEPLOY_PATH "${CMAKE_SOURCE_DIR}/deploy_linux")
        file(MAKE_DIRECTORY "${DEPLOY_PATH}/app/lib")
        add_custom_command(TARGET converter-lib POST_BUILD
                COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E copy
                "$<TARGET_FILE:converter-lib>"
                "${DEPLOY_PATH}/app/lib/libconverter-lib.so")

        add_custom_command(TARGET converter-lib POST_BUILD
                COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E copy_directory
                "${CMAKE_CURRENT_SOURCE_DIR}/../sox_lib/lib.linux/"
                "${DEPLOY_PATH}/app/lib/")
    endif()
endif()

if(WIN32)
    target_compile_definitions(converter-lib PRIVATE WAVCONVERTERLIB_LIBRARY)

    set_target_properties(converter-lib PROPERTIES OUTPUT_NAME WavConverterLib)

    if(CMAKE_GENERATOR_PLATFORM)
        set(_EGOGIG_WINDOWS_PLATFORM "${CMAKE_GENERATOR_PLATFORM}")
    elseif(CMAKE_VS_PLATFORM_NAME)
        set(_EGOGIG_WINDOWS_PLATFORM "${CMAKE_VS_PLATFORM_NAME}")
    else()
        set(_EGOGIG_WINDOWS_PLATFORM "${CMAKE_SYSTEM_PROCESSOR}")
    endif()
    string(TOLOWER "${_EGOGIG_WINDOWS_PLATFORM}" _EGOGIG_WINDOWS_PLATFORM)

    if(_EGOGIG_WINDOWS_PLATFORM MATCHES "^(arm64|aarch64)$")
        set(_EGOGIG_SOX_LIBRARY_DIRECTORY
            "${CMAKE_CURRENT_SOURCE_DIR}/../sox_lib/lib.msvc2022-arm64")
    elseif(_EGOGIG_WINDOWS_PLATFORM MATCHES "^(x64|amd64|x86_64)$")
        set(_EGOGIG_SOX_LIBRARY_DIRECTORY
            "${CMAKE_CURRENT_SOURCE_DIR}/../sox_lib/lib.msvc2019")
    else()
        message(FATAL_ERROR
            "Unsupported Windows converter architecture '${_EGOGIG_WINDOWS_PLATFORM}'.")
    endif()

    foreach(_EGOGIG_SOX_LIBRARY IN ITEMS libsox.lib liblpc10.lib libgsm.lib)
        if(NOT EXISTS "${_EGOGIG_SOX_LIBRARY_DIRECTORY}/${_EGOGIG_SOX_LIBRARY}")
            if(_EGOGIG_WINDOWS_PLATFORM MATCHES "^(arm64|aarch64)$")
                message(FATAL_ERROR
                    "Missing ARM64 SoX dependency '${_EGOGIG_SOX_LIBRARY}'. "
                    "Run scripts/build_sox_arm64.ps1 before configuring the Windows ARM64 build.")
            else()
                message(FATAL_ERROR
                    "Missing Windows SoX dependency '${_EGOGIG_SOX_LIBRARY}' in "
                    "'${_EGOGIG_SOX_LIBRARY_DIRECTORY}'.")
            endif()
        endif()
    endforeach()

    target_link_libraries(converter-lib PUBLIC
        Qt6::Core
        "${_EGOGIG_SOX_LIBRARY_DIRECTORY}/libsox.lib"
        "${_EGOGIG_SOX_LIBRARY_DIRECTORY}/liblpc10.lib"
        "${_EGOGIG_SOX_LIBRARY_DIRECTORY}/libgsm.lib"
    )

    if(EGOGIG_ENABLE_RELEASE_PACKAGING AND (CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_CONFIGURATION_TYPES))
        set(_EGOGIG_WINDOWS_DEPLOY_RELEASE "${CMAKE_SOURCE_DIR}/deploy_windows/release")
        file(MAKE_DIRECTORY "${_EGOGIG_WINDOWS_DEPLOY_RELEASE}")
        set_target_properties(converter-lib PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY_RELEASE "${_EGOGIG_WINDOWS_DEPLOY_RELEASE}"
            ARCHIVE_OUTPUT_DIRECTORY_RELEASE "${_EGOGIG_WINDOWS_DEPLOY_RELEASE}"
            PDB_OUTPUT_DIRECTORY_RELEASE "${_EGOGIG_WINDOWS_DEPLOY_RELEASE}"
        )
    endif()
endif()

if(APPLE)
    set(_EGOGIG_SOX_LIBRARY "${CMAKE_CURRENT_SOURCE_DIR}/../sox_lib/lib.mac/libsox.a")
    if(NOT EXISTS "${_EGOGIG_SOX_LIBRARY}")
        message(FATAL_ERROR "Missing macOS SoX static library: ${_EGOGIG_SOX_LIBRARY}")
    endif()

    find_program(LIPO_EXECUTABLE lipo REQUIRED)
    if(CMAKE_OSX_ARCHITECTURES)
        set(_EGOGIG_REQUIRED_MACOS_ARCHITECTURES "${CMAKE_OSX_ARCHITECTURES}")
    else()
        set(_EGOGIG_REQUIRED_MACOS_ARCHITECTURES "${CMAKE_SYSTEM_PROCESSOR}")
    endif()
    if(NOT _EGOGIG_REQUIRED_MACOS_ARCHITECTURES)
        message(FATAL_ERROR "Cannot determine the macOS architecture required by the SoX archive.")
    endif()
    foreach(_EGOGIG_REQUIRED_MACOS_ARCH IN LISTS _EGOGIG_REQUIRED_MACOS_ARCHITECTURES)
        execute_process(
            COMMAND "${LIPO_EXECUTABLE}" -verify_arch "${_EGOGIG_REQUIRED_MACOS_ARCH}" "${_EGOGIG_SOX_LIBRARY}"
            RESULT_VARIABLE _EGOGIG_SOX_ARCH_RESULT
            ERROR_VARIABLE _EGOGIG_SOX_ARCH_ERROR
        )
        if(NOT _EGOGIG_SOX_ARCH_RESULT EQUAL 0)
            message(FATAL_ERROR
                "The bundled macOS SoX archive does not contain the required architecture "
                "'${_EGOGIG_REQUIRED_MACOS_ARCH}': ${_EGOGIG_SOX_ARCH_ERROR}")
        endif()
    endforeach()

    # libsox.a собрана с обработчиком CoreAudio, ему нужны системные фреймворки
    find_library(COREAUDIO_FRAMEWORK CoreAudio REQUIRED)
    find_library(AUDIOTOOLBOX_FRAMEWORK AudioToolbox REQUIRED)
    find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)

    target_link_libraries(converter-lib PUBLIC
        Qt6::Core

        ${_EGOGIG_SOX_LIBRARY}
        ${COREAUDIO_FRAMEWORK}
        ${AUDIOTOOLBOX_FRAMEWORK}
        ${COREFOUNDATION_FRAMEWORK}
    )
endif()

target_link_libraries(converter-lib PUBLIC WavHeader)

target_include_directories(converter-lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../sox_lib/include/
)
