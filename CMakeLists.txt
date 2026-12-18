cmake_minimum_required(VERSION 3.13)
if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()

project(pingkk VERSION 1.1.1 LANGUAGES CXX)

# Keep our executables (including the separately installed CLI) self-contained.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(PINGKK_BUILD_GUI "构建 Qt 图形界面" ON)
option(PINGKK_BUILD_TESTS "构建离线单元测试" OFF)
if(ANDROID)
    set(default_qt_major 6)
else()
    set(default_qt_major 5)
endif()
set(PINGKK_QT_MAJOR "${default_qt_major}" CACHE STRING "Qt major version; prefer Qt 5 for compatibility")
set_property(CACHE PINGKK_QT_MAJOR PROPERTY STRINGS 5 6)
file(WRITE "${CMAKE_BINARY_DIR}/pingkk-version.txt" "${PROJECT_VERSION}\n")

configure_file(
    include/pingkk/version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/pingkk/version.h
    @ONLY
)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/src/cli/update_unix.sh" PINGKK_UNIX_UPDATER)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/src/cli/update_windows.ps1" PINGKK_WINDOWS_UPDATER)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    src/cli/update_unix.sh src/cli/update_windows.ps1)
configure_file(src/cli/updater_scripts.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/pingkk/updater_scripts.h @ONLY)
configure_file(
    src/windows/version.rc.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/pingkk-version.rc
    @ONLY
)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Keep all user-facing Chinese literals encoded as UTF-8 on every build host.
if(MSVC)
    add_compile_options(/utf-8)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    add_compile_options(-finput-charset=UTF-8 -fexec-charset=UTF-8)
endif()

add_library(pingkk_core
    src/core.cpp
    src/probe/socket_utils.cpp
    src/probe/tcp_probe.cpp
    src/probe/udp_payloads.cpp
    src/probe/udp_probe.cpp
    src/language.cpp
    src/diagnostics.cpp
    src/diagnostics_ipv6.cpp
    src/network_check.cpp
    src/http_check.cpp
)
target_include_directories(pingkk_core PUBLIC
    include
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)
target_include_directories(pingkk_core PRIVATE src)

if(APPLE)
    # 使用系统 SDK 的 libcurl，独立 CLI 不依赖 Homebrew 运行库。
    target_link_libraries(pingkk_core PUBLIC curl)
else()
    find_package(CURL 7.52 REQUIRED)
    target_link_libraries(pingkk_core PUBLIC CURL::libcurl)
endif()

if(WIN32)
    if(CMAKE_GENERATOR_PLATFORM STREQUAL "ARM64")
        add_compile_definitions(_WIN32_WINNT=0x0A00 WINVER=0x0A00)
    else()
        add_compile_definitions(_WIN32_WINNT=0x0601 WINVER=0x0601)
    endif()
    target_link_libraries(pingkk_core PUBLIC ws2_32 iphlpapi winhttp)
endif()

if(APPLE)
    find_library(SYSTEMCONFIGURATION_FRAMEWORK SystemConfiguration REQUIRED)
    find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)
    target_link_libraries(pingkk_core PUBLIC
        ${SYSTEMCONFIGURATION_FRAMEWORK}
        ${COREFOUNDATION_FRAMEWORK}
    )
endif()

add_executable(pingkk
    src/cli/main.cpp
    src/cli/arguments.cpp
    src/cli/output/gui_events.cpp
    src/cli/update.cpp
    src/cli/http.cpp
)
target_link_libraries(pingkk PRIVATE pingkk_core)
if(APPLE)
    find_library(CORESERVICES_FRAMEWORK CoreServices REQUIRED)
    target_link_libraries(pingkk PRIVATE ${CORESERVICES_FRAMEWORK})
endif()
if(WIN32)
    target_link_libraries(pingkk PRIVATE advapi32)
    target_sources(pingkk PRIVATE
        ${CMAKE_CURRENT_BINARY_DIR}/generated/pingkk-version.rc
    )
endif()

if(PINGKK_BUILD_GUI)
    if(ANDROID)
        if(NOT PINGKK_QT_MAJOR STREQUAL "6")
            message(FATAL_ERROR "Android requires Qt 6.8 or later")
        endif()
        find_package(Qt6 6.8 COMPONENTS Widgets Network REQUIRED)
    elseif(PINGKK_QT_MAJOR STREQUAL "5")
        find_package(Qt5 5.11 COMPONENTS Widgets Network REQUIRED)
    elseif(PINGKK_QT_MAJOR STREQUAL "6")
        find_package(Qt6 6.2 COMPONENTS Widgets Network REQUIRED)
    else()
        message(FATAL_ERROR "PINGKK_QT_MAJOR must be 5 or 6")
    endif()
    if(DEFINED PINGKK_QT_MAJOR)
        set(CMAKE_AUTOMOC ON)
        set(CMAKE_AUTORCC ON)
        if(APPLE)
            set(CMAKE_MACOSX_BUNDLE ON)
        endif()
        set(gui_sources
            src/gui/main.cpp
            src/gui/main_window.cpp
            src/gui/main_window.h
            src/gui/window_style.cpp
            src/gui/window_style.h
            src/gui/timeout_spin_box.cpp
            src/gui/timeout_spin_box.h
            src/gui/settings_dialog.cpp
            src/gui/settings_dialog.h
            src/gui/output/gui_event.cpp
            src/gui/output/gui_event.h
            src/gui/output/log_highlighter.cpp
            src/gui/output/log_highlighter.h
            src/gui/output/report_exporter.cpp
            src/gui/output/report_exporter.h
            src/gui/output/wave_series_store.cpp
            src/gui/output/wave_series_store.h
            src/gui/panels/segmented_control.cpp
            src/gui/panels/segmented_control.h
            src/gui/panels/test_control_bar.cpp
            src/gui/panels/test_control_bar.h
            src/gui/panels/wave_painter.cpp
            src/gui/panels/wave_painter.h
            src/gui/support/dialogs.cpp
            src/gui/support/dialogs.h
            src/gui/support/cli_installer.cpp
            src/gui/support/cli_installer.h
            src/gui/support/test_runner.cpp
            src/gui/support/test_runner.h
            src/gui/widgets/mode_tab_bar.cpp
            src/gui/widgets/mode_tab_bar.h
            src/gui/widgets/latency_wave_widget.cpp
            src/gui/widgets/latency_wave_widget.h
            src/gui/widgets/probe_visual_panel.cpp
            src/gui/widgets/probe_visual_panel.h
            src/gui/widgets/tcp_handshake_widget.cpp
            src/gui/widgets/tcp_handshake_widget.h
            src/gui/update_check.cpp
            src/gui/update_check.h
            src/gui/update_transfer.cpp
            src/gui/update_transfer.h
            src/gui/update_installer.cpp
            src/gui/update_installer.h
            src/gui/resources.qrc
        )
        if(ANDROID)
            qt_add_executable(pingkk_gui MANUAL_FINALIZATION ${gui_sources})
            include(packaging/android/package.cmake)
        else()
            add_executable(pingkk_gui ${gui_sources})
        endif()
        if(WIN32)
            target_sources(pingkk_gui PRIVATE
                src/gui/windows.rc
                ${CMAKE_CURRENT_BINARY_DIR}/generated/pingkk-version.rc
            )
            if(MSVC)
                target_link_options(pingkk_gui PRIVATE
                    /MANIFEST:EMBED
                    "/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/src/gui/windows.manifest"
                )
            endif()
            set_target_properties(pingkk_gui PROPERTIES
                OUTPUT_NAME pingkk-gui
                WIN32_EXECUTABLE TRUE
            )
        elseif(APPLE)
            set_source_files_properties(assets/pingkk-icon.icns PROPERTIES
                MACOSX_PACKAGE_LOCATION "Resources"
            )
            target_sources(pingkk_gui PRIVATE assets/pingkk-icon.icns)
            set_target_properties(pingkk_gui PROPERTIES
                OUTPUT_NAME pingkk
                MACOSX_BUNDLE_ICON_FILE pingkk-icon.icns
                MACOSX_BUNDLE_BUNDLE_NAME pingkk
                MACOSX_BUNDLE_GUI_IDENTIFIER cn.trah.pingkk
                MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
                MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
            )
        elseif(NOT ANDROID)
            set_target_properties(pingkk_gui PROPERTIES OUTPUT_NAME pingkk-gui)
        endif()
        target_link_libraries(pingkk_gui PRIVATE
            pingkk_core
            Qt${PINGKK_QT_MAJOR}::Widgets
            Qt${PINGKK_QT_MAJOR}::Network
        )
        add_dependencies(pingkk_gui pingkk)
        if(ANDROID)
            qt_finalize_executable(pingkk_gui)
        endif()
        if(APPLE)
            add_custom_command(TARGET pingkk_gui POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    $<TARGET_FILE:pingkk>
                    $<TARGET_FILE_DIR:pingkk_gui>/pingkk-cli
                COMMENT "将命令行工具放入 macOS 应用包"
            )
        endif()
    else()
        message(STATUS "未找到 Qt，跳过图形界面，仅构建命令行工具")
    endif()
endif()

install(TARGETS pingkk RUNTIME DESTINATION bin)
if(TARGET pingkk_gui AND NOT ANDROID)
    install(TARGETS pingkk_gui
        RUNTIME DESTINATION bin
        BUNDLE DESTINATION .
    )
endif()

if(PINGKK_BUILD_TESTS)
    enable_testing()
    find_package(Threads REQUIRED)
    add_executable(test_probe
        tests/test_probe.cpp
        src/cli/output/gui_events.cpp
    )
    set_target_properties(test_probe PROPERTIES MACOSX_BUNDLE FALSE)
    target_include_directories(test_probe PRIVATE src)
    target_link_libraries(test_probe PRIVATE pingkk_core Threads::Threads)
    add_test(NAME pingkk_probe_tests COMMAND test_probe)

    if(TARGET pingkk_gui AND NOT ANDROID)
        add_executable(test_gui_events
            tests/test_gui_events.cpp
            src/cli/output/gui_events.cpp
            src/gui/window_style.cpp
            src/gui/window_style.h
            src/gui/timeout_spin_box.cpp
            src/gui/timeout_spin_box.h
            src/gui/settings_dialog.cpp
            src/gui/settings_dialog.h
            src/gui/update_check.cpp
            src/gui/update_check.h
            src/gui/update_transfer.cpp
            src/gui/update_transfer.h
            src/gui/update_installer.cpp
            src/gui/update_installer.h
            src/gui/output/gui_event.cpp
            src/gui/output/gui_event.h
            src/gui/output/log_highlighter.cpp
            src/gui/output/log_highlighter.h
            src/gui/output/report_exporter.cpp
            src/gui/output/report_exporter.h
            src/gui/output/wave_series_store.cpp
            src/gui/output/wave_series_store.h
            src/gui/panels/segmented_control.cpp
            src/gui/panels/segmented_control.h
            src/gui/panels/test_control_bar.cpp
            src/gui/panels/test_control_bar.h
            src/gui/panels/wave_painter.cpp
            src/gui/panels/wave_painter.h
            src/gui/support/dialogs.cpp
            src/gui/support/dialogs.h
            src/gui/support/test_runner.cpp
            src/gui/support/test_runner.h
            src/gui/widgets/mode_tab_bar.cpp
            src/gui/widgets/mode_tab_bar.h
            src/gui/widgets/latency_wave_widget.cpp
            src/gui/widgets/latency_wave_widget.h
            src/gui/widgets/probe_visual_panel.cpp
            src/gui/widgets/probe_visual_panel.h
            src/gui/widgets/tcp_handshake_widget.cpp
            src/gui/widgets/tcp_handshake_widget.h
        )
        set_target_properties(test_gui_events PROPERTIES AUTOMOC ON MACOSX_BUNDLE FALSE)
        target_include_directories(test_gui_events PRIVATE src)
        target_link_libraries(test_gui_events PRIVATE pingkk_core Qt${PINGKK_QT_MAJOR}::Widgets Qt${PINGKK_QT_MAJOR}::Network)
        add_test(NAME pingkk_gui_event_tests COMMAND test_gui_events)
    endif()
endif()
