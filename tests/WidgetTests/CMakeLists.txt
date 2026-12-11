# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Vorthas

# Tests of src/Widgets, run offscreen: each test program compiles the Model
# sources, the widgets it needs and the rules data itself, so the app's
# target stays as it is.
find_package(Qt6 REQUIRED COMPONENTS Widgets)

include("${CMAKE_SOURCE_DIR}/cmake/ModelSources.cmake")
file(GLOB PF2MONSTER_WIDGET_TEST_RULES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/resources/roadmaps/*.json"
    "${CMAKE_SOURCE_DIR}/resources/adjustments/*.json")

# `name`.cpp plus the widget sources named after it (relative to src/Widgets).
function(pf2monster_widget_test name)
    set(widgets)
    foreach(source ${ARGN})
        list(APPEND widgets "${CMAKE_SOURCE_DIR}/src/Widgets/${source}")
    endforeach()
    add_executable(${name} ${name}.cpp ${widgets} ${PF2MONSTER_MODEL_SOURCES})
    set_target_properties(${name} PROPERTIES AUTOMOC ON)
    target_include_directories(${name} PRIVATE "${CMAKE_SOURCE_DIR}/src")
    target_link_libraries(${name} PRIVATE Qt6::Widgets Qt6::Test)
    # Where the test finds the built-in files, the examples and its
    # expected output.
    target_compile_definitions(${name} PRIVATE PF2MONSTER_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
                                               PF2MONSTER_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    qt_add_resources(${name} "${name}_data"
        PREFIX "/data"
        BASE "${CMAKE_SOURCE_DIR}/resources"
        FILES "${CMAKE_SOURCE_DIR}/resources/benchmarks.json" "${CMAKE_SOURCE_DIR}/resources/dcs.json"
              "${CMAKE_SOURCE_DIR}/resources/hazard-benchmarks.json"
              "${CMAKE_SOURCE_DIR}/resources/traits.json" "${CMAKE_SOURCE_DIR}/resources/domains.json"
              "${CMAKE_SOURCE_DIR}/resources/recall-knowledge.json"
              "${CMAKE_SOURCE_DIR}/resources/ancestry-traits.json" ${PF2MONSTER_WIDGET_TEST_RULES})
    qt_add_resources(${name} "${name}_docs"
        PREFIX "/docs"
        BASE "${CMAKE_SOURCE_DIR}/docs"
        FILES "${CMAKE_SOURCE_DIR}/docs/CustomData.md")
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME ${name} COMMAND ${name})
    set(scratch "${CMAKE_CURRENT_BINARY_DIR}/${name}-scratch")
    set_tests_properties(${name} PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;XDG_CONFIG_HOME=${scratch}/config;XDG_DATA_HOME=${scratch}/data")
endfunction()

pf2monster_widget_test(AdjustmentEditorTests
    AdjustmentEditor.cpp AdjustmentEditor.h HomebrewEditor.cpp HomebrewEditor.h HelpDialog.cpp HelpDialog.h)

# The Collection's list: chips and the tag tree (Find), typed filters,
# folder groups.
pf2monster_widget_test(MonsterListTests
    MonsterList.cpp MonsterList.h TagCompleter.cpp TagCompleter.h)

# The file dialogs' favorite folders (Todo item 14).
pf2monster_widget_test(FavoritesFileDialogTests FavoritesFileDialog.cpp FavoritesFileDialog.h)

# The creature form's benchmark boxes with a benchmark the table doesn't
# have (an "extreme" Hit Points).
pf2monster_widget_test(BenchmarkBoxTests
    BenchmarkBox.cpp BenchmarkBox.h MonsterEditor.cpp MonsterEditor.h
    EntryList.cpp EntryList.h TagCompleter.cpp TagCompleter.h)
