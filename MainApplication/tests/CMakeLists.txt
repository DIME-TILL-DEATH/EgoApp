    find_package(Qt6 REQUIRED COMPONENTS Test Widgets)

    add_executable(playlist_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/playlist_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistrepository.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistservice.cpp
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
        ${EGOGIG_MAINAPP_SOURCE_DIR}/sdcontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistmodel.cpp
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
        ${EGOGIG_MAINAPP_SOURCE_DIR}/sdcontentmodel.cpp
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
        ${RCC_FILES}
        ${EGOGIG_MAINAPP_SOURCE_DIR}/localizationservice.cpp
    )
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

    add_executable(workspacecoordinator_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/workspacecoordinator_tests.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspacecoordinator.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/sdcontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistrepository.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistservice.cpp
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
        ${RCC_FILES}
        ${EGOGIG_MAINAPP_SOURCE_DIR}/uicore.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/uicoredependencies.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/workspacecoordinator.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/localizationservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/externaltoollauncher.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/externaltoolplatform.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/sdcontentmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistmodel.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistrepository.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playlistservice.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/playliststorage.cpp
        ${EGOGIG_MAINAPP_SOURCE_DIR}/playlists/song.cpp
    )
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
    set_tests_properties(uicore_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
