# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Vorthas

# Tests of src/Rendering (the code shared with pf2scribe) on its own,
# without the Model: documents and build jobs written in the test. They run
# from the project's folder (./fonts), offscreen, with HOME and the XDG
# folders in the build directory.
find_package(Qt6 REQUIRED COMPONENTS Widgets)

set(PF2MONSTER_RENDERING_SOURCES
    "${CMAKE_SOURCE_DIR}/src/Rendering/Fonts.cpp"
    "${CMAKE_SOURCE_DIR}/src/Rendering/ImageCache.cpp"
    "${CMAKE_SOURCE_DIR}/src/Rendering/PageLayout.cpp"
    "${CMAKE_SOURCE_DIR}/src/Rendering/PageOutput.cpp"
    "${CMAKE_SOURCE_DIR}/src/Rendering/RenderScheduler.cpp"
    "${CMAKE_SOURCE_DIR}/src/Rendering/ScribeParser.cpp"
    "${CMAKE_SOURCE_DIR}/src/Rendering/Theme.cpp"
    "${CMAKE_SOURCE_DIR}/src/Rendering/TraitRow.cpp")

function(pf2monster_render_test name)
    add_executable(${name} ${name}.cpp ${PF2MONSTER_RENDERING_SOURCES})
    set_target_properties(${name} PROPERTIES AUTOMOC ON)
    target_include_directories(${name} PRIVATE "${CMAKE_SOURCE_DIR}/src")
    target_link_libraries(${name} PRIVATE Qt6::Widgets Qt6::Test)
    if(Fontconfig_FOUND)
        target_link_libraries(${name} PRIVATE Fontconfig::Fontconfig)
        target_compile_definitions(${name} PRIVATE SCRIBE_HAVE_FONTCONFIG)
    endif()
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
    set(scratch "${CMAKE_CURRENT_BINARY_DIR}/${name}-scratch")
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${scratch}/home;XDG_CONFIG_HOME=${scratch}/config;XDG_DATA_HOME=${scratch}/data;XDG_CACHE_HOME=${scratch}/cache"
        TIMEOUT 120)
endfunction()

# When builds start and show, stale renders dropped, cancelling, layouts
# keeping the build thread alive (fake build jobs behind a gate).
pf2monster_render_test(RenderSchedulerTests)

# The boxes (info, rules, note, sample, math) in each theme: background
# colours, and the sample box's headings against the note's.
pf2monster_render_test(BoxStyleTests)

# The images a document refers to: those loaded and those not found.
pf2monster_render_test(ImageListTests)

# Trait badge rows: squeezed before they wrap, wrapping between whole badges,
# copied text (one word per badge, repeats included), colours, end caps.
pf2monster_render_test(TraitRowTests)

# Writing a layout's pages: the PDF (every page, the page size, title,
# creator, progress) and a page as an image.
pf2monster_render_test(PageOutputTests)
