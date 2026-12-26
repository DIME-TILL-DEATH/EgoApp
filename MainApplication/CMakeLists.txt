set(MY_PRODUCT_NUMBER 1)
set(MY_PRODUCT_VERSION 2)
set(MY_BUILD_NUMBER 1)
set(EGOGIG_APP_VERSION "${MY_PRODUCT_NUMBER}.${MY_PRODUCT_VERSION}.${MY_BUILD_NUMBER}")

if(WIN32)
    configure_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/version.rc.in
        "${CMAKE_CURRENT_BINARY_DIR}/version.rc"
        @ONLY
    )
    # Keep the Windows icon resource in the build tree. The .rc file is
    # generated from a tracked template so clean CI checkouts have it too.
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/icons/icon.rc.in"
        "${CMAKE_CURRENT_BINARY_DIR}/icon.rc"
        @ONLY
    )

    set(EGOGIG_APP_TARGET EgoGig)
    set(PLATFORM_SPECIFIC_SOURCES
        "${CMAKE_CURRENT_BINARY_DIR}/icon.rc"
        ${CMAKE_CURRENT_BINARY_DIR}/version.rc
    )
elseif(APPLE)
    set(EGOGIG_APP_TARGET egogig)
    set(PLATFORM_SPECIFIC_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/icons/EgoGig-App.icns"
    )

    set_source_files_properties(
        ${PLATFORM_SPECIFIC_SOURCES}
        PROPERTIES MACOSX_PACKAGE_LOCATION "Resources"
    )

elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(EGOGIG_APP_TARGET EgoGig)
endif()

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    Qml
    Quick
    QuickControls2
    Svg
    Multimedia
    Concurrent
    LinguistTools
)
qt_policy(SET QTP0001 NEW)

qt_add_executable(${EGOGIG_APP_TARGET}
    main.cpp
    ${PLATFORM_SPECIFIC_SOURCES}
)

target_compile_definitions(${EGOGIG_APP_TARGET}
    PRIVATE EGOGIG_APP_VERSION=\"${EGOGIG_APP_VERSION}\"
)

# Keep generated QML module metadata outside the source tree. The import
# path points at the parent directory containing the EgoApp module.
set(QT_QML_GENERATE_QMLLS_INI ON)
set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml")
set(QML_IMPORT_PATH "${QT_QML_OUTPUT_DIRECTORY}" CACHE STRING
    "Import paths for Qt Creator's code model" FORCE
)

set(QML_DIR "${CMAKE_CURRENT_SOURCE_DIR}/qml")
file(GLOB_RECURSE QML_FILES CONFIGURE_DEPENDS
    "${QML_DIR}/*.qml"
)

foreach(qml_file IN LISTS QML_FILES)
    file(RELATIVE_PATH qml_alias "${QML_DIR}" "${qml_file}")
    set_source_files_properties(
        "${qml_file}"
        PROPERTIES QT_RESOURCE_ALIAS "${qml_alias}"
    )
endforeach()

set_source_files_properties(
    "${QML_DIR}/AppGlobals.qml"
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE
)

qt6_add_resources(RCC_FILES
    icons.qrc
    onboarding.qrc
)

qt_add_lrelease(
    LRELEASE_TARGET egogig_mainapp_lrelease
    TS_FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/translations/EgoGIG_en.ts"
        "${CMAKE_CURRENT_SOURCE_DIR}/translations/EgoGIG_ru.ts"
        "${CMAKE_CURRENT_SOURCE_DIR}/translations/EgoGIG_it.ts"
        "${CMAKE_CURRENT_SOURCE_DIR}/translations/EgoGIG_de.ts"
    QM_FILES_OUTPUT_VARIABLE EGOGIG_TRANSLATION_QM_FILES
)

# Keep the tracked translation sources synchronized with the application's C++ and QML.
# Objective-C++ is not parsed by lupdate; workspace/workspaceaccess_mac_lupdate.cpp mirrors those marked strings.
# This target is explicit so ordinary builds never rewrite developer-maintained .ts files.
file(GLOB_RECURSE EGOGIG_TRANSLATION_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.qml"
)
list(FILTER EGOGIG_TRANSLATION_SOURCES EXCLUDE REGEX "/tests/")
qt_add_lupdate(
    TS_FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/translations/EgoGIG_en.ts"
        "${CMAKE_CURRENT_SOURCE_DIR}/translations/EgoGIG_ru.ts"
        "${CMAKE_CURRENT_SOURCE_DIR}/translations/EgoGIG_it.ts"
        "${CMAKE_CURRENT_SOURCE_DIR}/translations/EgoGIG_de.ts"
    SOURCES ${EGOGIG_TRANSLATION_SOURCES}
    LUPDATE_TARGET egogig_mainapp_lupdate
    OPTIONS -no-obsolete -extensions c,c++,cc,cpp,cxx,h,h++,hh,hpp,hxx,qml
)

foreach(translation_qm IN LISTS EGOGIG_TRANSLATION_QM_FILES)
    get_filename_component(translation_qm_name "${translation_qm}" NAME)
    set_source_files_properties("${translation_qm}"
        PROPERTIES QT_RESOURCE_ALIAS "translations/${translation_qm_name}"
    )
endforeach()

qt_add_resources(${EGOGIG_APP_TARGET} "translations"
    PREFIX "/"
    FILES ${EGOGIG_TRANSLATION_QM_FILES}
)

qt_add_qml_module(${EGOGIG_APP_TARGET}
    URI EgoApp
    VERSION 1.0

    QML_FILES
        ${QML_FILES}

    SOURCES
        audio/soundcore.h
        audio/soundplayer.h
        playlists/playlistmodel.h
        playlists/librarycontentmodel.h
        playlists/librarymanager.h
        media/sdcontentmodel.h
        midi/midi_settings.h
        uicore.h
        onboardingpolicy.h
        onboardingcontent.h
)

target_sources(${EGOGIG_APP_TARGET}
    PRIVATE
        audio/audiooutput.h
        audio/audiooutput.cpp
        audio/audiomixer.h
        audio/audiomixer.cpp
        audio/decodestream.h
        audio/decodestream.cpp
        audio/soundcore.cpp
        audio/soundplayer.cpp
        playlists/playlistmodel.cpp
        playlists/songlibrary.h
        playlists/songlibrary.cpp
        playlists/librarycontentmodel.cpp
        playlists/librarymanager.cpp
        playlists/playlistrepository.h
        playlists/playlistrepository.cpp
        playlists/directorytreewatcher.h
        playlists/directorytreewatcher.cpp
        playlists/playlistservice.h
        playlists/playlistservice.cpp
        playlists/playlistduration.h
        playlists/playlistduration.cpp
        playlists/playlistdurationcontroller.h
        playlists/playlistdurationcontroller.cpp
        media/mediapath.h
        media/mediametadata.h
        media/mediafileinfoprovider.h
        media/mediafileinfoprovider.cpp
        playlists/playliststorage.h
        playlists/playliststorage.cpp
        playlists/song.h
        playlists/song.cpp
        media/sdcontentmodel.cpp
        media/mediacompatibility.h
        media/mediaimportservice.h
        media/mediaimportservice.cpp
        media/wavimportqueue.h
        media/wavimportqueue.cpp
        midi/midi_settings.cpp
        midi/midi_settings_file.h
        midi/midi_settings_file.cpp
        uicore.cpp
        onboardingpolicy.cpp
        onboardingcontent.cpp
        uicoredependencies.h
        uicoredependencies_p.h
        uicoredependencies.cpp
        settings/settingsstore.h
        settings/qtsettingsstore.h
        settings/qtsettingsstore.cpp
        workspace/workspacediscovery.h
        workspace/workspacediscovery.cpp
        workspace/workspacecoordinator.h
        workspace/workspacecoordinator.cpp
        workspace/workspacestartupcontroller.h
        workspace/workspacestartupcontroller.cpp
        localizationservice.h
        localizationservice.cpp
        externaltoollauncher.h
        externaltoollauncher.cpp
        externaltoolplatform.cpp
        ${RCC_FILES}
)

if(APPLE AND NOT IOS)
    set(EGOGIG_WORKSPACE_ACCESS_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/workspace/workspaceaccess_mac.mm")
    find_library(EGOGIG_APPKIT_FRAMEWORK AppKit REQUIRED)
    find_library(EGOGIG_FOUNDATION_FRAMEWORK Foundation REQUIRED)
    target_link_libraries(${EGOGIG_APP_TARGET} PRIVATE
        ${EGOGIG_APPKIT_FRAMEWORK}
        ${EGOGIG_FOUNDATION_FRAMEWORK}
    )
else()
    set(EGOGIG_WORKSPACE_ACCESS_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/workspace/workspaceaccess_stub.cpp")
endif()
target_sources(${EGOGIG_APP_TARGET} PRIVATE ${EGOGIG_WORKSPACE_ACCESS_SOURCE})

target_include_directories(${EGOGIG_APP_TARGET}
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/playlists"
        "${CMAKE_CURRENT_SOURCE_DIR}/audio"
        "${CMAKE_CURRENT_SOURCE_DIR}/media"
        "${CMAKE_CURRENT_SOURCE_DIR}/workspace"
        "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(${EGOGIG_APP_TARGET}
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Quick
        Qt6::Svg
        Qt6::Qml
        Qt6::QuickControls2
        Qt6::Multimedia
        Qt6::Concurrent
        WavHeader
)

if(WIN32)
    if(EGOGIG_ENABLE_RELEASE_PACKAGING AND (CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_CONFIGURATION_TYPES))
        find_program(WINDEPLOYQT_EXECUTABLE
            NAMES windeployqt
            HINTS "${Qt6_DIR}/../../../bin"
            REQUIRED
        )
        find_program(ISCC_EXECUTABLE NAMES ISCC ISCC.exe REQUIRED)
    endif()

    set_target_properties(${EGOGIG_APP_TARGET} PROPERTIES
        WIN32_EXECUTABLE TRUE
    )

    if(EGOGIG_ENABLE_RELEASE_PACKAGING AND (CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_CONFIGURATION_TYPES))
        # Derive the installer architecture from the active generator/toolchain.
        # Fail closed rather than emitting an installer with a misleading filename.
        if(CMAKE_GENERATOR_PLATFORM)
            set(_EGOGIG_WINDOWS_PLATFORM "${CMAKE_GENERATOR_PLATFORM}")
        elseif(CMAKE_VS_PLATFORM_NAME)
            set(_EGOGIG_WINDOWS_PLATFORM "${CMAKE_VS_PLATFORM_NAME}")
        else()
            set(_EGOGIG_WINDOWS_PLATFORM "${CMAKE_SYSTEM_PROCESSOR}")
        endif()
        string(TOLOWER "${_EGOGIG_WINDOWS_PLATFORM}" _EGOGIG_WINDOWS_PLATFORM)
        if(_EGOGIG_WINDOWS_PLATFORM MATCHES "^(arm64|aarch64)$")
            set(EGOGIG_WINDOWS_ARCH "arm64")
            set(EGOGIG_INNO_ARCHITECTURE "arm64")
        elseif(_EGOGIG_WINDOWS_PLATFORM MATCHES "^(x64|amd64|x86_64)$")
            set(EGOGIG_WINDOWS_ARCH "x64")
            set(EGOGIG_INNO_ARCHITECTURE "x64")
        else()
            message(FATAL_ERROR
                "Unsupported Windows target architecture '${_EGOGIG_WINDOWS_PLATFORM}'. "
                "EgoGIG Windows Release packaging supports x64 and ARM64 only.")
        endif()

        set(DEPLOY_PATH "${CMAKE_SOURCE_DIR}/deploy_windows")
        set(DEPLOY_SOURCE_PATH "${CMAKE_SOURCE_DIR}/deploy_windows")
        set(EGOGIG_VC_REDIST_NAME "VC_redist.${EGOGIG_WINDOWS_ARCH}.exe")
        set(EGOGIG_VC_REDIST_PATH
            "${DEPLOY_SOURCE_PATH}/release/${EGOGIG_VC_REDIST_NAME}"
            CACHE FILEPATH "Path to the Microsoft Visual C++ redistributable for the target architecture"
        )
        if(NOT EXISTS "${EGOGIG_VC_REDIST_PATH}")
            message(FATAL_ERROR
                "The Windows installer requires ${EGOGIG_VC_REDIST_NAME}. Set "
                "EGOGIG_VC_REDIST_PATH to a Microsoft Visual C++ redistributable matching "
                "the target architecture (${EGOGIG_WINDOWS_ARCH})."
            )
        endif()
        if(NOT IS_DIRECTORY "${DEPLOY_SOURCE_PATH}/resources")
            message(FATAL_ERROR "Missing tracked Windows installer resources: ${DEPLOY_SOURCE_PATH}/resources")
        endif()

        file(MAKE_DIRECTORY "${DEPLOY_PATH}/release" "${DEPLOY_PATH}/bin")
        set_target_properties(${EGOGIG_APP_TARGET} PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY_RELEASE "${DEPLOY_PATH}/release"
            PDB_OUTPUT_DIRECTORY_RELEASE "${DEPLOY_PATH}/release"
        )

        add_dependencies(${EGOGIG_APP_TARGET} WavConverter)

        add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
            COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E copy_directory
                "${CMAKE_CURRENT_SOURCE_DIR}/docs"
                "${DEPLOY_PATH}/release/docs/"
            VERBATIM
        )

        if(NOT EGOGIG_VC_REDIST_PATH STREQUAL "${DEPLOY_PATH}/release/${EGOGIG_VC_REDIST_NAME}")
            add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
                COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E copy
                    "${EGOGIG_VC_REDIST_PATH}"
                    "${DEPLOY_PATH}/release/${EGOGIG_VC_REDIST_NAME}"
                VERBATIM
            )
        endif()

        configure_file(
            ${DEPLOY_SOURCE_PATH}/template_script.iss
            ${DEPLOY_PATH}/installer_script.iss
            @ONLY
        )

        add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
            COMMAND "$<$<CONFIG:Release>:${WINDEPLOYQT_EXECUTABLE}>"
                "${DEPLOY_PATH}/release/EgoGig.exe"
                --qmldir "${QML_DIR}"
        )

        add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
            COMMAND "$<$<CONFIG:Release>:${ISCC_EXECUTABLE}>"
                "/O${DEPLOY_PATH}/bin"
                "${DEPLOY_PATH}/installer_script.iss"
        )
    endif()
endif()

if(APPLE)
    if(EGOGIG_ENABLE_RELEASE_PACKAGING AND (CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_CONFIGURATION_TYPES))
        find_program(MACDEPLOYQT_EXECUTABLE
            NAMES macdeployqt
            HINTS "${Qt6_DIR}/../../../bin"
            REQUIRED
        )
    endif()

    set_target_properties(${EGOGIG_APP_TARGET} PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/MacOS/Info.plist"
        MACOSX_BUNDLE_ICON_FILE "EgoGig-App.icns"
        MACOSX_BUNDLE_GUI_IDENTIFIER com.amtelectronics.EgoGIG
        MACOSX_BUNDLE_BUNDLE_VERSION
            "${MY_PRODUCT_NUMBER}.${MY_PRODUCT_VERSION}.${MY_BUILD_NUMBER}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING
            ${EGOGIG_APP_VERSION}
        MACOSX_BUNDLE TRUE
    )

    # Keep the ICNS source in the target source list for dependency tracking,
    # but copy it explicitly because MACOSX_PACKAGE_LOCATION alone did not
    # reliably populate the generated Qt app bundle in the owner-side build.
    set(EGOGIG_ICON_SOURCE
        "${CMAKE_CURRENT_SOURCE_DIR}/icons/EgoGig-App.icns"
    )
    if(NOT EXISTS "${EGOGIG_ICON_SOURCE}")
        message(FATAL_ERROR "Missing macOS application icon: ${EGOGIG_ICON_SOURCE}")
    endif()

    add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "$<TARGET_BUNDLE_DIR:${EGOGIG_APP_TARGET}>/Contents/Resources"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${EGOGIG_ICON_SOURCE}"
            "$<TARGET_BUNDLE_DIR:${EGOGIG_APP_TARGET}>/Contents/Resources/EgoGig-App.icns"
        COMMENT "Copying EgoGIG application icon into the macOS bundle"
        VERBATIM
    )

    if(EGOGIG_ENABLE_RELEASE_PACKAGING AND (CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_CONFIGURATION_TYPES))
        set(RELEASE_APP_PATH "$<TARGET_BUNDLE_DIR:${EGOGIG_APP_TARGET}>")

        add_dependencies(${EGOGIG_APP_TARGET} wavconverter)

        set(MAC_STAGING ${CMAKE_BINARY_DIR}/mac_staging)
        cmake_path(
            IS_PREFIX CMAKE_BINARY_DIR
            "${MAC_STAGING}"
            NORMALIZE
            MAC_STAGING_INSIDE_BUILD
        )

        if(NOT MAC_STAGING_INSIDE_BUILD)
            message(FATAL_ERROR
                "MAC_STAGING must be inside the build dir: ${MAC_STAGING}"
            )
        endif()

        set(MAC_DEPLOY_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../deploy_mac)

        add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
            COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E copy_directory
                "${CMAKE_CURRENT_SOURCE_DIR}/docs"
                "${RELEASE_APP_PATH}/Contents/Resources/docs"
        )

        set(BUNDLED_CONVERTER
            "${RELEASE_APP_PATH}/Contents/MacOS/wavconverter"
        )

        add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
            COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E rm -rf
                "${RELEASE_APP_PATH}/Contents/MacOS/wavconverter.app"
            COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E copy
                $<TARGET_FILE:wavconverter>
                "${BUNDLED_CONVERTER}"
            VERBATIM
        )

        add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
            COMMAND "$<$<CONFIG:Release>:${MACDEPLOYQT_EXECUTABLE}>"
                "${RELEASE_APP_PATH}"
                "-qmldir=${QML_DIR}"
                "-qmldir=${CMAKE_CURRENT_SOURCE_DIR}/../WavConverterShell/"
                "-executable=${BUNDLED_CONVERTER}"
                "-libpath=$<TARGET_FILE_DIR:converter-lib>"
                "-appstore-compliant"
            VERBATIM
        )


        if(EGOGIG_VERIFY_MIN_MACOS)
            add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
                COMMAND "$<$<CONFIG:Release>:bash>"
                    "${MAC_DEPLOY_DIR}/verify_min_macos.sh"
                    "${RELEASE_APP_PATH}"
                    "${EGOGIG_MIN_MACOS}"
                VERBATIM
            )
        endif()

        set(MAS_DIR ${MAC_STAGING}/appstore)
        set(MAS_APP ${MAS_DIR}/EgoGIG.app)

        add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
            COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E rm -rf "${MAS_DIR}"
            COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E make_directory "${MAS_DIR}"
            COMMAND "$<$<CONFIG:Release>:ditto>" "${RELEASE_APP_PATH}" "${MAS_APP}"
            COMMAND "$<$<CONFIG:Release>:/usr/libexec/PlistBuddy>"
                -c "Set :EgoGIGDistribution AppStore"
                "${MAS_APP}/Contents/Info.plist"
            VERBATIM
        )


        set(APPLE_CERTIFICATE_APP_STORE
            "Apple Distribution: AMT corporation S.R.L. (4PGXCAZDT5)"
        )

        add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
            COMMAND "$<$<CONFIG:Release>:codesign>"
                "-f" "--deep" "-s" "${APPLE_CERTIFICATE_APP_STORE}"
                "--entitlements" "${MAC_DEPLOY_DIR}/entitlements_egoapp.xml"
                "${MAS_APP}"
            COMMAND "$<$<CONFIG:Release>:codesign>"
                "-f" "-s" "${APPLE_CERTIFICATE_APP_STORE}"
                "-i" "com.amtelectronics.EgoGIG.wavconverter"
                "--entitlements" "${MAC_DEPLOY_DIR}/entitlements_converter.xml"
                "${MAS_APP}/Contents/MacOS/wavconverter"
            COMMAND "$<$<CONFIG:Release>:codesign>"
                "-f" "-s" "${APPLE_CERTIFICATE_APP_STORE}"
                "--entitlements" "${MAC_DEPLOY_DIR}/entitlements_egoapp.xml"
                "${MAS_APP}"
            COMMAND "$<$<CONFIG:Release>:codesign>"
                "--verify" "--deep" "--strict" "--verbose=2"
                "${MAS_APP}"
            VERBATIM
        )

        set(APPLE_CERTIFICATE_APP_STORE_PKG
            "3rd Party Mac Developer Installer: AMT corporation S.R.L. (4PGXCAZDT5)"
        )

        add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
            COMMAND "$<$<CONFIG:Release>:productbuild>"
                "--sign" "${APPLE_CERTIFICATE_APP_STORE_PKG}"
                "--component" "${MAS_APP}"
                "/Applications"
                "${MAS_DIR}/EgoGig.pkg"
            VERBATIM
        )

        set(APPSTORE_DEPLOY_DIR "${MAC_DEPLOY_DIR}/AppStore")
        add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
            COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E make_directory
                "${APPSTORE_DEPLOY_DIR}"
            COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E copy_if_different
                "${MAS_DIR}/EgoGig.pkg"
                "${APPSTORE_DEPLOY_DIR}/EgoGig.pkg"
            VERBATIM
        )

        set(STANDALONE_ROOT ${MAC_STAGING}/standalone)
        set(STANDALONE_APP ${STANDALONE_ROOT}/Payload/EgoGIG.app)

        add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
            COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E rm -rf "${STANDALONE_ROOT}"
            COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E make_directory
                "${STANDALONE_ROOT}/Payload"
            COMMAND "$<$<CONFIG:Release>:ditto>" "${RELEASE_APP_PATH}" "${STANDALONE_APP}"
            VERBATIM
        )


        set(APPLE_CERTIFICATE_STANDALONE
            "Developer ID Application: AMT corporation S.R.L. (4PGXCAZDT5)"
        )

        add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
            COMMAND "$<$<CONFIG:Release>:codesign>"
                "-f" "--deep" "-s" "${APPLE_CERTIFICATE_STANDALONE}"
                "--options=runtime" "--timestamp"
                "${STANDALONE_APP}"
            COMMAND "$<$<CONFIG:Release>:codesign>"
                "-f" "-s" "${APPLE_CERTIFICATE_STANDALONE}"
                "-i" "com.amtelectronics.EgoGIG.wavconverter"
                "--options=runtime" "--timestamp"
                "${STANDALONE_APP}/Contents/MacOS/wavconverter"
            COMMAND "$<$<CONFIG:Release>:codesign>"
                "-f" "--deep" "-s" "${APPLE_CERTIFICATE_STANDALONE}"
                "--options=runtime" "--timestamp"
                "${STANDALONE_APP}"
            COMMAND "$<$<CONFIG:Release>:codesign>"
                "--verify" "--deep" "--strict" "--verbose=2"
                "${STANDALONE_APP}"
            COMMAND "$<$<CONFIG:Release>:bash>"
                "${MAC_DEPLOY_DIR}/check_signing.sh"
                "${STANDALONE_APP}"
                standalone
            VERBATIM
        )

        add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
            COMMAND "$<$<CONFIG:Release>:pkgbuild>"
                "--identifier" "com.amtelectronics.EgoGIG"
                "--root" "${STANDALONE_ROOT}/Payload"
                "--component-plist" "${MAC_DEPLOY_DIR}/Standalone/pkg.plist"
                "--install-location" "/Applications"
                "${STANDALONE_ROOT}/EgoGig-unsigned.pkg"
            VERBATIM
        )

        set(APPLE_CERTIFICATE_STANDALONE_PKG
            "Developer ID Installer: AMT corporation S.R.L. (4PGXCAZDT5)"
        )

        add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
            COMMAND "$<$<CONFIG:Release>:productbuild>"
                "--sign" "${APPLE_CERTIFICATE_STANDALONE_PKG}"
                "--package" "${STANDALONE_ROOT}/EgoGig-unsigned.pkg"
                "${STANDALONE_ROOT}/EgoGig.pkg"
            VERBATIM
        )

        set(STANDALONE_DEPLOY_DIR "${MAC_DEPLOY_DIR}/Standalone")
        add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
            COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E make_directory
                "${STANDALONE_DEPLOY_DIR}"
            COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E copy_if_different
                "${STANDALONE_ROOT}/EgoGig.pkg"
                "${STANDALONE_DEPLOY_DIR}/EgoGig.pkg"
            VERBATIM
        )
    endif()
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND EGOGIG_ENABLE_RELEASE_PACKAGING AND (CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_CONFIGURATION_TYPES))
    # Resolve every deployment tool at configure time. An empty command in a
    # POST_BUILD rule must not silently produce a partial package.
    find_program(CQTDEPLOYER_EXECUTABLE NAMES cqtdeployer REQUIRED)
    find_program(QMAKE_EXECUTABLE
        NAMES qmake6 qmake
        HINTS "${Qt6_DIR}/../../../bin"
        REQUIRED
    )
    find_program(TAR_EXECUTABLE NAMES tar REQUIRED)
    find_program(DPKG_DEB_EXECUTABLE NAMES dpkg-deb REQUIRED)

    add_dependencies(${EGOGIG_APP_TARGET} WavConverter)

    set(DEPLOY_SOURCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../deploy_linux")
    set(DEPLOY_PATH "${CMAKE_SOURCE_DIR}/deploy_linux")
    file(MAKE_DIRECTORY "${DEPLOY_PATH}/app/bin" "${DEPLOY_PATH}/app/docs" "${DEPLOY_PATH}/app/lib" "${DEPLOY_PATH}/debian_deploy/EgoGIG/DEBIAN")

    add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
        COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E copy
            $<TARGET_FILE:${EGOGIG_APP_TARGET}>
            "${DEPLOY_PATH}/app/bin/EgoGIG"
    )

    add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
        COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/docs"
            "${DEPLOY_PATH}/app/docs/"
    )

    add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
        COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E copy_directory
            "${DEPLOY_SOURCE_PATH}/libs"
            "${DEPLOY_PATH}/app/lib"
    )

    add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
        COMMAND "$<$<CONFIG:Release>:${CQTDEPLOYER_EXECUTABLE}>"
            -bin "${DEPLOY_PATH}/app/bin/EgoGIG"
            -targetDir "${DEPLOY_PATH}/app/"
            -libDir "${CMAKE_CURRENT_SOURCE_DIR}/../sox_lib/lib.linux"
            -extralibs "libavformat"
            -qmlDir "${QML_DIR}"
            -qmake "${QMAKE_EXECUTABLE}"
        COMMAND "$<$<CONFIG:Release>:${CQTDEPLOYER_EXECUTABLE}>"
            -bin "${DEPLOY_PATH}/app/bin/WavConverter"
            -targetDir "${DEPLOY_PATH}/app/"
            -libDir "${CMAKE_CURRENT_SOURCE_DIR}/../sox_lib/lib.linux"
            -extralibs "libavformat"
            -qmlDir "${CMAKE_CURRENT_SOURCE_DIR}/../WavConverterShell"
            -qmake "${QMAKE_EXECUTABLE}"
            -disableRunScript WavConverter
            -disableShortCut WavConverter
    )

    add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
        COMMAND "$<$<CONFIG:Release>:${TAR_EXECUTABLE}>" -czvf
            "${DEPLOY_PATH}/EgoGIG.tar.gz"
            -C "${DEPLOY_PATH}" "app/"
    )

    add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
        COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E copy_directory
            "${DEPLOY_PATH}/app/"
            "${DEPLOY_PATH}/debian_deploy/EgoGIG/usr/local/EgoGIG/"
    )

    string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" _EGOGIG_LINUX_PROCESSOR)
    if(_EGOGIG_LINUX_PROCESSOR MATCHES "^(x86_64|amd64|x64)$")
        set(EGOGIG_DEB_ARCH "amd64")
    elseif(_EGOGIG_LINUX_PROCESSOR MATCHES "^(aarch64|arm64)$")
        set(EGOGIG_DEB_ARCH "arm64")
    else()
        message(FATAL_ERROR
            "Unsupported Linux DEB architecture '${CMAKE_SYSTEM_PROCESSOR}'. "
            "Supported architectures are x86_64 and ARM64.")
    endif()

    configure_file(
        ${DEPLOY_SOURCE_PATH}/DEBIAN/control
        ${DEPLOY_PATH}/debian_deploy/EgoGIG/DEBIAN/control
        @ONLY
    )

    add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
        COMMAND "$<$<CONFIG:Release>:${CMAKE_COMMAND}>" -E copy_directory
            "${DEPLOY_SOURCE_PATH}/usr/"
            "${DEPLOY_PATH}/debian_deploy/EgoGIG/usr/"
    )

    add_custom_command(TARGET ${EGOGIG_APP_TARGET} POST_BUILD
        COMMAND "$<$<CONFIG:Release>:${DPKG_DEB_EXECUTABLE}>" --build
            "${DEPLOY_PATH}/debian_deploy/EgoGIG/"
            "${DEPLOY_PATH}/EgoGIG.deb"
    )
endif()


if(BUILD_TESTING)
    set(EGOGIG_MAINAPP_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    set(EGOGIG_MAINAPP_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}")
    add_subdirectory(tests)
endif()
