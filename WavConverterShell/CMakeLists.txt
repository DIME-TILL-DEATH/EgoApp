if(WIN32)
    set(WAVCONVERTER_TARGET WavConverter)

    # Generate the converter icon resource in the build tree so a clean
    # checkout can configure the complete Windows application.
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/resources.rc.in"
        "${CMAKE_CURRENT_BINARY_DIR}/resources.rc"
        @ONLY
    )

    set(PLATFORM_SPECIFIC_SOURCES
        "${CMAKE_CURRENT_BINARY_DIR}/resources.rc"
    )

elseif(APPLE)
    # On macOS the converter is NOT a separate .app: it is a plain executable
    # that MainApplication copies into EgoGIG.app/Contents/MacOS and that shares
    # the main app's Frameworks/PlugIns/qml (one copy of Qt instead of two).
    set(WAVCONVERTER_TARGET wavconverter)

elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(WAVCONVERTER_TARGET WavConverter)

endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Concurrent)

qt6_add_resources(RCC_FILES
    "qml.qrc"
)

qt_add_executable(${WAVCONVERTER_TARGET} WIN32
    core.cpp core.h
    main.cpp

    ${RCC_FILES}
    ${PLATFORM_SPECIFIC_SOURCES}
)

target_include_directories(${WAVCONVERTER_TARGET} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../WavConverterLib/"
)

target_link_libraries(${WAVCONVERTER_TARGET} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Qml
    Qt6::Concurrent

    converter-lib
)



if(WIN32)
    if(EGOGIG_ENABLE_RELEASE_PACKAGING AND (CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_CONFIGURATION_TYPES))
        find_program(WINDEPLOYQT_EXECUTABLE
            NAMES windeployqt
            HINTS "${Qt6_DIR}/../../../bin"
            REQUIRED
        )
    endif()

    if(EGOGIG_ENABLE_RELEASE_PACKAGING AND (CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_CONFIGURATION_TYPES))
        set(DEPLOY_PATH "${CMAKE_BINARY_DIR}/deploy_windows")
        file(MAKE_DIRECTORY "${DEPLOY_PATH}/release")
        add_custom_command(TARGET ${WAVCONVERTER_TARGET} POST_BUILD
                COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E copy
                "$<TARGET_FILE:${WAVCONVERTER_TARGET}>"
                "${DEPLOY_PATH}/release/WavConverter.exe")

        add_custom_command(TARGET ${WAVCONVERTER_TARGET} POST_BUILD
                COMMAND "$<$<CONFIG:Release>:${WINDEPLOYQT_EXECUTABLE}>" "${DEPLOY_PATH}/release/WavConverter.exe"
                                    --qmldir "${CMAKE_CURRENT_SOURCE_DIR}/")
    endif()
endif()

if(APPLE)
    # Plain (non-bundle) executable: build output is
    #   ${CMAKE_BINARY_DIR}/WavConverterShell/wavconverter
    # Deployment (macdeployqt -executable=..., signing) is done by MainApplication.
    set_target_properties(${WAVCONVERTER_TARGET} PROPERTIES MACOSX_BUNDLE FALSE)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    if(EGOGIG_ENABLE_RELEASE_PACKAGING AND (CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_CONFIGURATION_TYPES))
        add_custom_command(TARGET ${WAVCONVERTER_TARGET} POST_BUILD
                COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E copy
                "$<TARGET_FILE:${WAVCONVERTER_TARGET}>"
                "${CMAKE_BINARY_DIR}/deploy_linux/app/bin/WavConverter")
    endif()
endif()

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)

    add_executable(wavconverter_core_tests
        tests/core_tests.cpp
        core.cpp
    )
    target_include_directories(wavconverter_core_tests
        PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/../WavConverterLib"
    )
    target_link_libraries(wavconverter_core_tests
        PRIVATE
            Qt6::Core
            Qt6::Concurrent
            Qt6::Test
            converter-lib
    )
    add_test(NAME wavconverter_core_tests COMMAND wavconverter_core_tests)
endif()
