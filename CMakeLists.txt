# SPDX-FileCopyrightText: 2026 minelogy-dev
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.21)
project(SshDesk VERSION 1.9.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Concurrent)

# Qt 6.8's OpenGL wrapper adds a legacy fallback link flag even when
# the selected SDK no longer ships AGL (macOS 26 and later).
if(APPLE AND TARGET WrapOpenGL::WrapOpenGL AND NOT WrapOpenGL_AGL)
    get_target_property(qt_gl_links WrapOpenGL::WrapOpenGL INTERFACE_LINK_LIBRARIES)
    if("-framework AGL" IN_LIST qt_gl_links)
        list(REMOVE_ITEM qt_gl_links "-framework AGL")
        set_property(TARGET WrapOpenGL::WrapOpenGL PROPERTY INTERFACE_LINK_LIBRARIES "${qt_gl_links}")
    endif()
endif()

if(MSVC)
    add_compile_options(/utf-8 /permissive- /Zc:__cplusplus)
endif()
if(WIN32)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
endif()

add_library(desk STATIC
    src/config.cpp src/config.h src/values.cpp src/values.h
    src/valuebuilder.cpp src/valuebuilder.h
    src/matcheditor.cpp src/matcheditor.h
    src/advanced.cpp src/advanced.h src/options.cpp
    src/storage.cpp src/storage.h
    src/picker.cpp src/picker.h
    src/preferences.cpp src/preferences.h
    src/remote.cpp src/remote.h
    src/design.cpp src/design.h src/theme.cpp
    src/frame.cpp src/frame.h
    src/prompts.cpp src/prompts.h
    src/window.cpp src/window.h
    assets/assets.qrc)
target_include_directories(desk PUBLIC src)
target_link_libraries(desk PUBLIC Qt6::Widgets Qt6::Concurrent)
if(WIN32)
    target_link_libraries(desk PRIVATE ole32 shell32 uuid advapi32 dwmapi)
endif()

qt_add_executable(SshDesk WIN32 MACOSX_BUNDLE src/main.cpp)
if(WIN32)
    target_sources(SshDesk PRIVATE assets/windows.rc)
endif()
target_link_libraries(SshDesk PRIVATE desk)
if(MSVC)
    set_property(TARGET desk SshDesk PROPERTY INTERPROCEDURAL_OPTIMIZATION_MINSIZEREL TRUE)
endif()
set_target_properties(SshDesk PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME "SSH Desk"
    MACOSX_BUNDLE_GUI_IDENTIFIER "app.sshdesk.editor"
    MACOSX_BUNDLE_BUNDLE_VERSION "1.9.0"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "1.9")
include(GNUInstallDirs)
install(TARGETS SshDesk BUNDLE DESTINATION . RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/sshdesk RENAME copyright)
    install(FILES assets/sshdesk.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES assets/sshdesk.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
endif()
include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(desk_tests tests/test.cpp)
    target_link_libraries(desk_tests PRIVATE desk Qt6::Test)
    add_test(NAME desk_tests COMMAND desk_tests)
    set_tests_properties(desk_tests PROPERTIES
        TIMEOUT 100
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_FORCE_STDERR_LOGGING=1")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(CPACK_PACKAGE_NAME "sshdesk")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Qt desktop editor for OpenSSH client configuration")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "minelogy-dev")
    set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/minelogy-dev/SSH-Desk")
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "qt6-qpa-plugins, openssh-client")
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "fonts-noto-cjk, qt6-translations-l10n")
    set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
    set(CPACK_RPM_PACKAGE_ARCHITECTURE "${CMAKE_SYSTEM_PROCESSOR}")
    set(CPACK_RPM_PACKAGE_REQUIRES "qt6-qtbase-gui, openssh-clients")
    set(CPACK_RPM_PACKAGE_LICENSE "MIT")
    set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
        "/usr/share/applications" "/usr/share/icons" "/usr/share/icons/hicolor"
        "/usr/share/icons/hicolor/scalable" "/usr/share/icons/hicolor/scalable/apps")
    set(CPACK_STRIP_FILES ON)
    include(CPack)
endif()
