# Shared production objects for tests. Keep each group small enough that tests
# can link only the implementation they exercise, without changing their Qt
# link dependencies, resources, or test-specific compile definitions.
# The production application and its QML module are built independently.
function(egogig_add_test_objects target)
    add_library(${target} OBJECT ${ARGN})
    target_include_directories(${target} PRIVATE
        ${EGOGIG_MAINAPP_SOURCE_DIR}
        ${EGOGIG_MAINAPP_SOURCE_DIR}/audio
        ${EGOGIG_MAINAPP_SOURCE_DIR}/media
        ${EGOGIG_MAINAPP_SOURCE_DIR}/midi
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace
    )
    target_link_libraries(${target} PRIVATE Qt6::Core WavHeader)
endfunction()

# The QML integration executable compiles its QML_ELEMENT implementations
# itself so AUTOMOC and qmltyperegistrar see their original metadata.
# All other consumers reuse the objects below; non-QML sources are shared
# with the QML integration executable as well.

egogig_add_test_objects(egogig_test_playlist_storage
    ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
    ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
)

egogig_add_test_objects(egogig_test_media_file_info
    ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediafileinfoprovider.cpp
)

egogig_add_test_objects(egogig_test_playlist_model
    ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistmodel.cpp
)
target_link_libraries(egogig_test_playlist_model PRIVATE Qt6::Qml)

egogig_add_test_objects(egogig_test_playlist_service
    ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistrepository.cpp
    ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/directorytreewatcher.cpp
    ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistservice.cpp
    ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistduration.cpp
    ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistdurationcontroller.cpp
)
target_link_libraries(egogig_test_playlist_service PRIVATE Qt6::Qml Qt6::Concurrent)

egogig_add_test_objects(egogig_test_song_library
    ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/songlibrary.cpp
)

egogig_add_test_objects(egogig_test_library_model
    ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/librarycontentmodel.cpp
)

egogig_add_test_objects(egogig_test_library_manager
    ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/librarymanager.cpp
)
target_link_libraries(egogig_test_library_manager PRIVATE Qt6::Qml)

egogig_add_test_objects(egogig_test_audio
    ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/audiooutput.cpp
    ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/audiomixer.cpp
    ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/decodestream.cpp
    ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/soundplayer.cpp
)
target_link_libraries(egogig_test_audio PRIVATE Qt6::Qml Qt6::Multimedia)

egogig_add_test_objects(egogig_test_sound_core
    ${EGOGIG_MAINAPP_SOURCE_DIR}/audio/soundcore.cpp
)
target_link_libraries(egogig_test_sound_core PRIVATE Qt6::Gui Qt6::Widgets Qt6::Qml Qt6::Multimedia)

egogig_add_test_objects(egogig_test_media_import
    ${EGOGIG_MAINAPP_SOURCE_DIR}/media/wavimportqueue.cpp
    ${EGOGIG_MAINAPP_SOURCE_DIR}/media/mediaimportservice.cpp
)
target_link_libraries(egogig_test_media_import PRIVATE Qt6::Gui Qt6::Widgets Qt6::Qml Qt6::Multimedia)

egogig_add_test_objects(egogig_test_sd_model
    ${EGOGIG_MAINAPP_SOURCE_DIR}/media/sdcontentmodel.cpp
)
target_link_libraries(egogig_test_sd_model PRIVATE Qt6::Gui Qt6::Widgets Qt6::Qml Qt6::Multimedia)

egogig_add_test_objects(egogig_test_external_tool_launcher
    ${EGOGIG_MAINAPP_SOURCE_DIR}/externaltoollauncher.cpp
)

egogig_add_test_objects(egogig_test_localization
    ${EGOGIG_MAINAPP_SOURCE_DIR}/localizationservice.cpp
)

egogig_add_test_objects(egogig_test_workspace_discovery
    ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacediscovery.cpp
)

egogig_add_test_objects(egogig_test_workspace_startup
    ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacestartupcontroller.h
    ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacestartupcontroller.cpp
)
target_link_libraries(egogig_test_workspace_startup PRIVATE Qt6::Gui Qt6::Widgets Qt6::Qml Qt6::Multimedia Qt6::Concurrent)

egogig_add_test_objects(egogig_test_workspace_coordinator
    ${EGOGIG_MAINAPP_SOURCE_DIR}/workspace/workspacecoordinator.cpp
)
target_link_libraries(egogig_test_workspace_coordinator PRIVATE Qt6::Gui Qt6::Widgets Qt6::Qml Qt6::Multimedia)

egogig_add_test_objects(egogig_test_ui_core
    ${EGOGIG_MAINAPP_SOURCE_DIR}/uicore.cpp
)
target_link_libraries(egogig_test_ui_core PRIVATE Qt6::Gui Qt6::Widgets Qt6::Qml Qt6::Multimedia Qt6::Concurrent)

egogig_add_test_objects(egogig_test_settings_store
    ${EGOGIG_MAINAPP_SOURCE_DIR}/settings/qtsettingsstore.cpp
)

egogig_add_test_objects(egogig_test_ui_adapters
    ${EGOGIG_MAINAPP_SOURCE_DIR}/uicoredependencies.cpp
    ${EGOGIG_MAINAPP_SOURCE_DIR}/externaltoolplatform.cpp
    ${EGOGIG_WORKSPACE_ACCESS_SOURCE}
)
target_link_libraries(egogig_test_ui_adapters PRIVATE Qt6::Gui Qt6::Widgets Qt6::Qml Qt6::Multimedia Qt6::Concurrent)

egogig_add_test_objects(egogig_test_midi_file
    ${EGOGIG_MAINAPP_SOURCE_DIR}/midi/midi_settings_file.h
    ${EGOGIG_MAINAPP_SOURCE_DIR}/midi/midi_settings_file.cpp
)

egogig_add_test_objects(egogig_test_midi_controller
    ${EGOGIG_MAINAPP_SOURCE_DIR}/midi/midi_settings.h
    ${EGOGIG_MAINAPP_SOURCE_DIR}/midi/midi_settings.cpp
)

egogig_add_test_objects(egogig_test_converter_core
    ${CMAKE_CURRENT_LIST_DIR}/../converter_resampler_stub.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../../WavConverterShell/core.cpp
)
target_link_libraries(egogig_test_converter_core PRIVATE Qt6::Concurrent)
target_include_directories(egogig_test_converter_core PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/../../../WavConverterShell
    ${CMAKE_CURRENT_LIST_DIR}/../../../WavConverterLib
)
target_compile_definitions(egogig_test_converter_core PRIVATE WAVCONVERTERLIB_LIBRARY)
