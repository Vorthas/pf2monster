# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Vorthas

# Tests of the main window, run offscreen: each test program compiles every
# app source but main.cpp, with the app's fonts and data. They run from the
# project's folder (./fonts), with HOME and the XDG folders in the build
# directory, so the user's settings, homebrew and Documents are never
# touched.
find_package(Qt6 REQUIRED COMPONENTS Widgets)

# pf2monster_app_objects (the app's sources, compiled once for every test
# program here) is defined in the top CMakeLists.txt, beside the source list,
# so moc sees a new header as soon as it's listed.
function(pf2monster_app_test name)
    add_executable(${name} ${name}.cpp $<TARGET_OBJECTS:pf2monster_app_objects>)
    set_target_properties(${name} PROPERTIES AUTOMOC ON)
    pf2monster_app_setup(${name})
    target_link_libraries(${name} PRIVATE Qt6::Test)
    add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
    set(scratch "${CMAKE_CURRENT_BINARY_DIR}/${name}-scratch")
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${scratch}/AppTests-home;XDG_CONFIG_HOME=${scratch}/config;XDG_DATA_HOME=${scratch}/data;XDG_CACHE_HOME=${scratch}/cache"
        TIMEOUT 180)
endfunction()

pf2monster_app_test(RenderSchedulingTests)
pf2monster_app_test(DocumentFlowTests)
pf2monster_app_test(ExportFlowTests)
pf2monster_app_test(StatblockExportTests)
pf2monster_app_test(CollectionMenuTests)
pf2monster_app_test(FileDialogFlowTests)
