add_executable(settingsstore_tests
    settingsstore_tests.cpp
    $<TARGET_OBJECTS:egogig_test_settings_store>
)
target_include_directories(settingsstore_tests PRIVATE ${EGOGIG_MAINAPP_SOURCE_DIR})
target_link_libraries(settingsstore_tests PRIVATE Qt6::Core Qt6::Test)
add_test(NAME settingsstore_tests COMMAND settingsstore_tests)
