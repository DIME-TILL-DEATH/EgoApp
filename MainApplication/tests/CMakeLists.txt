    find_package(Qt6 REQUIRED COMPONENTS Test Widgets Concurrent)
    include_directories(
        ${EGOGIG_MAINAPP_SOURCE_DIR}
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace
    )
    link_libraries(WavHeader)

    add_subdirectory(settings)

    # Keep every UiCore test target linked to the complete production MIDI
    # settings implementation. The controller delegates its binary operations
    # to MidiSettingsFile, so both translation units are required together.
    set(EGOGIG_MIDI_SETTINGS_SOURCES
        ${EGOGIG_MAINAPP_SOURCE_DIR}/midi/midi_settings.h
        ${EGOGIG_MAINAPP_SOURCE_DIR}/midi/midi_settings.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/midi/midi_settings_file.h
        ${EGOGIG_MAINAPP_SOURCE_DIR}/midi/midi_settings_file.cpp
    )

    # Tests that exercise the production translator need the bundled catalogs,
    # but must generate their own resource sources instead of reusing the
    # application target's generated RCC files.
    function(egogig_add_test_translation_resources target)
        # The converter and main application both use qt_add_lrelease().
        # Give the main application's generator an explicit name so this
        # dependency cannot resolve to the converter's earlier lrelease target.
        add_dependencies(${target} egogig_mainapp_lrelease)
        # Source-file properties are directory-scoped. Reapply the resource
        # aliases here because this helper runs from the tests subdirectory.
        foreach(translation_qm IN LISTS EGOGIG_TRANSLATION_QM_FILES)
            get_filename_component(translation_qm_name "${translation_qm}" NAME)
            set_source_files_properties("${translation_qm}"
                PROPERTIES QT_RESOURCE_ALIAS "translations/${translation_qm_name}"
            )
        endforeach()

        qt_add_resources(${target} "${target}_translations"
            PREFIX "/"
            FILES
                ${EGOGIG_TRANSLATION_QM_FILES}
        )
    endfunction()

    # Verify real Qt Quick key-event delivery to the production playlist list view.
    add_executable(playlist_keyboard_navigation_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/playlist_keyboard_navigation_tests.cpp
    )
    target_compile_definitions(playlist_keyboard_navigation_tests
        PRIVATE PLAYLIST_KEYBOARD_NAVIGATION_TEST_QML="${CMAKE_CURRENT_SOURCE_DIR}/qml/PlaylistKeyboardNavigationHarness.qml"
    )
    target_link_libraries(playlist_keyboard_navigation_tests
        PRIVATE
            Qt6::Core
            Qt6::Gui
            Qt6::Qml
            Qt6::Quick
            Qt6::Test
    )
    add_test(NAME playlist_keyboard_navigation_tests COMMAND playlist_keyboard_navigation_tests)
    set_tests_properties(playlist_keyboard_navigation_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )

    add_executable(playlist_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/playlist_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediafileinfoprovider.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistrepository.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/directorytreewatcher.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistduration.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistdurationcontroller.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
    )

    target_include_directories(playlist_tests
        PRIVATE
            ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists
    )

    target_link_libraries(playlist_tests
        PRIVATE
            Qt6::Core
            Qt6::Qml
            Qt6::Test
    )

    add_test(NAME playlist_tests COMMAND playlist_tests)

    add_executable(songlibrary_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/songlibrary_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/songlibrary.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
    )
    target_include_directories(songlibrary_tests PRIVATE ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists)
    target_link_libraries(songlibrary_tests PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME songlibrary_tests COMMAND songlibrary_tests)

    add_executable(librarycontentmodel_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/librarycontentmodel_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/librarycontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/songlibrary.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
    )
    target_include_directories(librarycontentmodel_tests PRIVATE ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists)
    target_link_libraries(librarycontentmodel_tests PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME librarycontentmodel_tests COMMAND librarycontentmodel_tests)

    add_executable(librarymanager_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/librarymanager_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/librarymanager.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/librarycontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/songlibrary.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
    )
    target_include_directories(librarymanager_tests PRIVATE ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists)
    target_link_libraries(librarymanager_tests PRIVATE Qt6::Core Qt6::Qml Qt6::Test)
    add_test(NAME librarymanager_tests COMMAND librarymanager_tests)


    add_executable(audio_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/audio_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/audiooutput.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/audiomixer.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/decodestream.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/soundplayer.cpp
    )

    target_include_directories(audio_tests
        PRIVATE
            ${EGOGIG_MAINAPP_SOURCE_DIR}/audio
    )

    target_link_libraries(audio_tests
        PRIVATE
            Qt6::Core
            Qt6::Qml
            Qt6::Multimedia
            Qt6::Test
    )

    add_test(NAME audio_tests COMMAND audio_tests)

    add_executable(soundcore_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/soundcore_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/audiooutput.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/audiomixer.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/decodestream.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/soundplayer.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/soundcore.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/sdcontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/wavimportqueue.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediaimportservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediafileinfoprovider.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
    )

    target_include_directories(soundcore_tests
        PRIVATE
            ${EGOGIG_MAINAPP_SOURCE_DIR}
            ${EGOGIG_MAINAPP_SOURCE_DIR}/audio
            ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists
    )

    target_link_libraries(soundcore_tests
        PRIVATE
            Qt6::Core
            Qt6::Gui
            Qt6::Widgets
            Qt6::Qml
            Qt6::Multimedia
            Qt6::Test
    )

    add_test(NAME soundcore_tests COMMAND soundcore_tests)
    set_tests_properties(soundcore_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(sdcontentmodel_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/sdcontentmodel_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/sdcontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/wavimportqueue.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediaimportservice.cpp
    )

    target_include_directories(sdcontentmodel_tests
        PRIVATE
            ${EGOGIG_MAINAPP_SOURCE_DIR}
    )

    target_link_libraries(sdcontentmodel_tests
        PRIVATE
            Qt6::Core
            Qt6::Gui
            Qt6::Widgets
            Qt6::Qml
            Qt6::Multimedia
            Qt6::Test
    )

    add_test(NAME sdcontentmodel_tests COMMAND sdcontentmodel_tests)
    set_tests_properties(sdcontentmodel_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(externaltoollauncher_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/externaltoollauncher_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/externaltoollauncher.cpp
    )
    target_include_directories(externaltoollauncher_tests
        PRIVATE
            ${EGOGIG_MAINAPP_SOURCE_DIR}
    )
    target_link_libraries(externaltoollauncher_tests
        PRIVATE
            Qt6::Core
            Qt6::Test
    )
    add_test(NAME externaltoollauncher_tests COMMAND externaltoollauncher_tests)

    add_executable(localizationservice_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/localizationservice_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/localizationservice.cpp
    )
    egogig_add_test_translation_resources(localizationservice_tests)
    target_include_directories(localizationservice_tests
        PRIVATE
            ${EGOGIG_MAINAPP_SOURCE_DIR}
    )
    target_link_libraries(localizationservice_tests
        PRIVATE
            Qt6::Core
            Qt6::Test
    )
    add_test(NAME localizationservice_tests COMMAND localizationservice_tests)

    add_executable(workspace_discovery_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/workspace_discovery_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacediscovery.cpp
    )
    target_include_directories(workspace_discovery_tests
        PRIVATE
            ${EGOGIG_MAINAPP_SOURCE_DIR}
    )
    target_link_libraries(workspace_discovery_tests
        PRIVATE
            Qt6::Core
            Qt6::Test
    )
    add_test(NAME workspace_discovery_tests COMMAND workspace_discovery_tests)

    add_executable(workspace_startup_controller_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/workspace_startup_controller_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacestartupcontroller.h
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacestartupcontroller.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacediscovery.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacecoordinator.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/sdcontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/wavimportqueue.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediaimportservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediafileinfoprovider.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistrepository.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/directorytreewatcher.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistduration.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistdurationcontroller.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
    )
    target_include_directories(workspace_startup_controller_tests PRIVATE
        ${EGOGIG_MAINAPP_SOURCE_DIR} ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists)
    target_link_libraries(workspace_startup_controller_tests PRIVATE
        Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Qml Qt6::Multimedia Qt6::Concurrent Qt6::Test)
    add_test(NAME workspace_startup_controller_tests COMMAND workspace_startup_controller_tests)
    set_tests_properties(workspace_startup_controller_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(workspacecoordinator_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/workspacecoordinator_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacecoordinator.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/sdcontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/wavimportqueue.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediaimportservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediafileinfoprovider.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistrepository.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/directorytreewatcher.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistduration.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistdurationcontroller.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
    )
    target_include_directories(workspacecoordinator_tests
        PRIVATE
            ${EGOGIG_MAINAPP_SOURCE_DIR}
            ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists
    )
    target_link_libraries(workspacecoordinator_tests
        PRIVATE
            Qt6::Core
            Qt6::Gui
            Qt6::Widgets
            Qt6::Qml
            Qt6::Multimedia
            Qt6::Test
    )
    add_test(NAME workspacecoordinator_tests COMMAND workspacecoordinator_tests)
    set_tests_properties(workspacecoordinator_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(uicore_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/uicore_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacestartupcontroller.h
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacestartupcontroller.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/uicore.cpp
        ${EGOGIG_MIDI_SETTINGS_SOURCES}
        ${EGOGIG_MAINAPP_SOURCE_DIR}/uicoredependencies.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/settings/qtsettingsstore.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacediscovery.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacecoordinator.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/localizationservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/externaltoollauncher.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/externaltoolplatform.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/sdcontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/wavimportqueue.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediaimportservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediafileinfoprovider.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistrepository.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/directorytreewatcher.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistduration.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistdurationcontroller.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/librarymanager.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/librarycontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/songlibrary.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
    )
    egogig_add_test_translation_resources(uicore_tests)
    target_include_directories(uicore_tests
        PRIVATE
            ${EGOGIG_MAINAPP_SOURCE_DIR}
            ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists
    )
    target_link_libraries(uicore_tests
        PRIVATE
            Qt6::Core
            Qt6::Gui
            Qt6::Widgets
            Qt6::Qml
            Qt6::Multimedia
            Qt6::Test
    )
    add_test(NAME uicore_tests COMMAND uicore_tests)

    add_executable(onboardingpolicy_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/onboardingpolicy_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/onboardingpolicy.cpp
    )
    target_include_directories(onboardingpolicy_tests PRIVATE
        ${EGOGIG_MAINAPP_SOURCE_DIR}
    )
    target_link_libraries(onboardingpolicy_tests PRIVATE
        Qt6::Core
        Qt6::Qml
        Qt6::Test
    )
    add_test(NAME onboardingpolicy_tests COMMAND onboardingpolicy_tests)

    set_tests_properties(uicore_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    # Exercise UiCore with its production QSettings/filesystem adapters and
    # real workspace, playlist, and media-model collaborators.
    add_executable(workspace_application_integration_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/integration/workspace_application_integration_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacestartupcontroller.h
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacestartupcontroller.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/uicore.cpp
        ${EGOGIG_MIDI_SETTINGS_SOURCES}
        ${EGOGIG_MAINAPP_SOURCE_DIR}/uicoredependencies.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/settings/qtsettingsstore.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacediscovery.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacecoordinator.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/localizationservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/externaltoollauncher.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/externaltoolplatform.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/sdcontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/wavimportqueue.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediaimportservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediafileinfoprovider.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistrepository.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/directorytreewatcher.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistduration.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistdurationcontroller.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/librarymanager.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/librarycontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/songlibrary.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
    )
    egogig_add_test_translation_resources(workspace_application_integration_tests)
    target_include_directories(workspace_application_integration_tests
        PRIVATE
            ${EGOGIG_MAINAPP_SOURCE_DIR}
            ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists
    )
    target_link_libraries(workspace_application_integration_tests
        PRIVATE
            Qt6::Core
            Qt6::Gui
            Qt6::Widgets
            Qt6::Qml
            Qt6::Multimedia
            Qt6::Test
    )
    add_test(NAME workspace_application_integration_tests
             COMMAND workspace_application_integration_tests)
    set_tests_properties(workspace_application_integration_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )

    # Load the real EgoApp QML module and its generated UiCore singleton
    # registration in a QQmlApplicationEngine. The harness deliberately
    # exercises only the UiCore-facing contract, not the full application UI.
    set_source_files_properties(
        ${CMAKE_CURRENT_SOURCE_DIR}/integration/qml/UiCoreHarness.qml
        PROPERTIES QT_RESOURCE_ALIAS UiCoreHarness.qml
    )
    set_source_files_properties(
        ${EGOGIG_MAINAPP_SOURCE_DIR}/qml/WorkspaceDiscoveryDialog.qml
        PROPERTIES QT_RESOURCE_ALIAS WorkspaceDiscoveryDialog.qml
    )
    set_source_files_properties(
        ${EGOGIG_MAINAPP_SOURCE_DIR}/qml/AppDialog.qml
        PROPERTIES QT_RESOURCE_ALIAS AppDialog.qml
    )
    set_source_files_properties(
        ${EGOGIG_MAINAPP_SOURCE_DIR}/qml/AppGlobals.qml
        PROPERTIES QT_RESOURCE_ALIAS AppGlobals.qml QT_QML_SINGLETON_TYPE TRUE
    )
    set_source_files_properties(
        ${EGOGIG_MAINAPP_SOURCE_DIR}/qml/MidiSettingsWindow.qml
        PROPERTIES QT_RESOURCE_ALIAS MidiSettingsWindow.qml
    )
    set_source_files_properties(
        ${EGOGIG_MAINAPP_SOURCE_DIR}/qml/PlaylistManagerDialog.qml
        PROPERTIES QT_RESOURCE_ALIAS PlaylistManagerDialog.qml
    )
    add_executable(uicore_qml_integration_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/integration/uicore_qml_integration_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacestartupcontroller.h
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacestartupcontroller.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/uicore.cpp
        ${EGOGIG_MIDI_SETTINGS_SOURCES}
        ${EGOGIG_MAINAPP_SOURCE_DIR}/uicoredependencies.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/settings/qtsettingsstore.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacediscovery.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacecoordinator.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/localizationservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/externaltoollauncher.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/externaltoolplatform.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/sdcontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/wavimportqueue.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediaimportservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediafileinfoprovider.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistrepository.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/directorytreewatcher.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistduration.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistdurationcontroller.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/librarymanager.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/librarycontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/songlibrary.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
    )
    egogig_add_test_translation_resources(uicore_qml_integration_tests)
    qt_add_qml_module(uicore_qml_integration_tests
        URI EgoApp
        VERSION 1.0
        OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml-integration/EgoApp"
        QML_FILES
            integration/qml/UiCoreHarness.qml
            ${EGOGIG_MAINAPP_SOURCE_DIR}/qml/AppGlobals.qml
            ${EGOGIG_MAINAPP_SOURCE_DIR}/qml/AppDialog.qml
            ${EGOGIG_MAINAPP_SOURCE_DIR}/qml/WorkspaceDiscoveryDialog.qml
            ${EGOGIG_MAINAPP_SOURCE_DIR}/qml/MidiSettingsWindow.qml
            ${EGOGIG_MAINAPP_SOURCE_DIR}/qml/PlaylistManagerDialog.qml
        SOURCES
            ${EGOGIG_MAINAPP_SOURCE_DIR}/uicore.h
    )
    target_include_directories(uicore_qml_integration_tests
        PRIVATE
            ${EGOGIG_MAINAPP_SOURCE_DIR}
            ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists
    )
    target_link_libraries(uicore_qml_integration_tests
        PRIVATE
            Qt6::Core
            Qt6::Gui
            Qt6::Widgets
            Qt6::Qml
            Qt6::Quick
            Qt6::Multimedia
            Qt6::Test
    )
    add_test(NAME uicore_qml_integration_tests
             COMMAND uicore_qml_integration_tests)
    set_tests_properties(uicore_qml_integration_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic"
    )

    # Exercise the production WAV import -> media proxy -> SoundCore playback
    # path with isolated settings/workspace fixtures and a fake audio output.
    add_executable(media_playback_integration_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/integration/media_playback_integration_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/sdcontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/wavimportqueue.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediaimportservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/audiooutput.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/audiomixer.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/decodestream.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/soundplayer.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/soundcore.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediafileinfoprovider.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
    )
    target_include_directories(media_playback_integration_tests
        PRIVATE
            ${EGOGIG_MAINAPP_SOURCE_DIR}
            ${EGOGIG_MAINAPP_SOURCE_DIR}/audio
            ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists
    )
    target_link_libraries(media_playback_integration_tests
        PRIVATE
            Qt6::Core
            Qt6::Gui
            Qt6::Widgets
            Qt6::Qml
            Qt6::Multimedia
            Qt6::Test
    )
    add_test(NAME media_playback_integration_tests
             COMMAND media_playback_integration_tests)
    set_tests_properties(media_playback_integration_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )

    # Exercise Core's asynchronous converter lifecycle without linking the
    # legacy SoX implementation; the test resampler is a deterministic stub.
    add_executable(converter_core_tests
        converter_core_tests.cpp
        converter_resampler_stub.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../WavConverterShell/core.cpp
    )
    target_include_directories(converter_core_tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/../../WavConverterShell
            ${CMAKE_CURRENT_SOURCE_DIR}/../../WavConverterLib
    )
    target_compile_definitions(converter_core_tests
        PRIVATE WAVCONVERTERLIB_LIBRARY
    )
    target_link_libraries(converter_core_tests
        PRIVATE
            Qt6::Core
            Qt6::Concurrent
            Qt6::Test
    )
    add_test(NAME converter_core_tests COMMAND converter_core_tests)


    add_executable(wavheader_tests
        wavheader_tests.cpp
    )
    target_link_libraries(wavheader_tests
        PRIVATE
            Qt6::Core
            Qt6::Test
            WavHeader
    )
    add_test(NAME wavheader_tests COMMAND wavheader_tests)

    if(TARGET converter-lib)
        add_executable(converter_resampler_tests
            converter_resampler_tests.cpp
        )
        target_include_directories(converter_resampler_tests
            PRIVATE
                ${CMAKE_CURRENT_SOURCE_DIR}/../../WavConverterLib
                ${CMAKE_CURRENT_SOURCE_DIR}/../../WavHeader
        )
        target_link_libraries(converter_resampler_tests
            PRIVATE
                Qt6::Core
                Qt6::Test
                converter-lib
                WavHeader
        )
        add_test(NAME converter_resampler_tests COMMAND converter_resampler_tests)
        set_tests_properties(converter_resampler_tests PROPERTIES TIMEOUT 120)
        add_custom_command(TARGET converter_resampler_tests POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_FILE:converter-lib>"
                "$<TARGET_FILE_DIR:converter_resampler_tests>"
            COMMENT "Staging the converter runtime DLL beside its integration test"
            VERBATIM
        )
    endif()

    if(TARGET converter-lib)
        find_package(Qt6 REQUIRED COMPONENTS Quick Qml QuickControls2)
        add_executable(converter_qml_integration_tests
            converter_qml_integration_tests.cpp
            converter_resampler_stub.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/../../WavConverterShell/core.cpp
        )
        target_include_directories(converter_qml_integration_tests
            PRIVATE
                ${CMAKE_CURRENT_SOURCE_DIR}/../../WavConverterShell
                ${CMAKE_CURRENT_SOURCE_DIR}/../../WavConverterLib
        )
        target_compile_definitions(converter_qml_integration_tests
            PRIVATE WAVCONVERTERLIB_LIBRARY
        )
        target_link_libraries(converter_qml_integration_tests
            PRIVATE
                Qt6::Core
                Qt6::Concurrent
                Qt6::Test
                Qt6::Widgets
                Qt6::Quick
                Qt6::Qml
                Qt6::QuickControls2
        )
        qt_add_resources(converter_qml_integration_tests "converter_qml"
            PREFIX "/"
            BASE ${CMAKE_CURRENT_SOURCE_DIR}/../../WavConverterShell
            FILES ${CMAKE_CURRENT_SOURCE_DIR}/../../WavConverterShell/main.qml
        )
        add_test(NAME converter_qml_integration_tests COMMAND converter_qml_integration_tests)
        set_tests_properties(converter_qml_integration_tests PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic"
        )
    endif()

foreach(workspace_access_test_target IN ITEMS
        uicore_tests
        workspace_application_integration_tests
        uicore_qml_integration_tests)
    target_link_libraries(${workspace_access_test_target} PRIVATE Qt6::Concurrent)
    target_sources(${workspace_access_test_target} PRIVATE ${EGOGIG_WORKSPACE_ACCESS_SOURCE})
    if(APPLE AND NOT IOS)
        target_link_libraries(${workspace_access_test_target} PRIVATE
            ${EGOGIG_APPKIT_FRAMEWORK}
            ${EGOGIG_FOUNDATION_FRAMEWORK}
        )
    endif()
endforeach()

    add_executable(midi_settings_file_tests
        midi_settings_file_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/midi/midi_settings_file.h
        ${EGOGIG_MAINAPP_SOURCE_DIR}/midi/midi_settings_file.cpp
    )
    target_include_directories(midi_settings_file_tests PRIVATE ${EGOGIG_MAINAPP_SOURCE_DIR}/midi)
    target_link_libraries(midi_settings_file_tests PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME midi_settings_file_tests COMMAND midi_settings_file_tests)

    add_executable(midi_settings_tests
        midi_settings_tests.cpp
        ${EGOGIG_MIDI_SETTINGS_SOURCES}
    )
    target_include_directories(midi_settings_tests
        PRIVATE
            ${EGOGIG_MAINAPP_SOURCE_DIR}
            ${EGOGIG_MAINAPP_SOURCE_DIR}/midi
    )
    target_link_libraries(midi_settings_tests
        PRIVATE
            Qt6::Core
            Qt6::Test
    )
    add_test(NAME midi_settings_tests COMMAND midi_settings_tests)

foreach(duration_test_target IN ITEMS playlist_tests workspacecoordinator_tests)
    target_link_libraries(${duration_test_target} PRIVATE Qt6::Concurrent)
endforeach()
