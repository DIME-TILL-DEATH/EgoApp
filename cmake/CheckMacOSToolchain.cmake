# Qt 6.7 predates the macOS 26 SDK. Keep toolchain selection in the
# developer's hands; this is a diagnostic, not a deployment-target check.
function(egogig_check_macos_toolchain qt_version)
    if(NOT APPLE OR IOS OR qt_version VERSION_GREATER_EQUAL 6.8)
        return()
    endif()

    set(xcode_version "${CMAKE_XCODE_VERSION}")
    if(NOT xcode_version)
        execute_process(
            COMMAND xcodebuild -version
            RESULT_VARIABLE xcode_result
            OUTPUT_VARIABLE xcode_output
            ERROR_QUIET
            TIMEOUT 5
        )
        if(xcode_result STREQUAL "0" AND xcode_output MATCHES "Xcode ([0-9]+(\\.[0-9]+)*)")
            set(xcode_version "${CMAKE_MATCH_1}")
        endif()
    endif()

    # Respect an explicitly configured SDK, including a path outside the
    # currently selected Xcode. Do not mistake the host OS for the build SDK.
    set(sdk_version "")
    if(IS_ABSOLUTE "${CMAKE_OSX_SYSROOT}")
        if(EXISTS "${CMAKE_OSX_SYSROOT}/SDKSettings.json")
            file(READ "${CMAKE_OSX_SYSROOT}/SDKSettings.json" sdk_settings)
            string(JSON sdk_version ERROR_VARIABLE sdk_json_error GET "${sdk_settings}" Version)
            if(sdk_json_error)
                set(sdk_version "")
            endif()
        endif()
        if(NOT sdk_version)
            file(REAL_PATH "${CMAKE_OSX_SYSROOT}" sdk_path)
            if(sdk_path MATCHES "/MacOSX([0-9]+(\\.[0-9]+)*)\\.sdk/?$")
                set(sdk_version "${CMAKE_MATCH_1}")
            endif()
        endif()
    else()
        set(sdk_name "${CMAKE_OSX_SYSROOT}")
        if(NOT sdk_name)
            set(sdk_name macosx)
        endif()
        execute_process(
            COMMAND xcrun --sdk "${sdk_name}" --show-sdk-version
            RESULT_VARIABLE sdk_result
            OUTPUT_VARIABLE sdk_version
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
            TIMEOUT 5
        )
        if(NOT sdk_result STREQUAL "0")
            set(sdk_version "")
        endif()
    endif()

    if((xcode_version AND xcode_version VERSION_GREATER_EQUAL 17)
       OR (sdk_version AND sdk_version VERSION_GREATER_EQUAL 26))
        message(WARNING
            "Qt ${qt_version}: Xcode '${xcode_version}', macOS SDK '${sdk_version}'. "
            "For Qt 6.7.x and earlier, use Xcode 16.x with the macOS 15 SDK "
            "(or an appropriate older toolchain). Newer SDKs can fail to link "
            "because of removed frameworks such as AGL. Select the older Xcode "
            "with xcode-select or DEVELOPER_DIR, check any explicit SDK override, "
            "and configure in a fresh build directory.")
    endif()
endfunction()
