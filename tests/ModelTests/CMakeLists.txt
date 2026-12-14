# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Vorthas

# Tests of src/Model, which has no widgets: each test program compiles the
# Model sources and the rules data itself, so the app's target stays as it
# is.
include("${CMAKE_SOURCE_DIR}/cmake/ModelSources.cmake")
file(GLOB PF2MONSTER_TEST_RULES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/resources/roadmaps/*.json"
    "${CMAKE_SOURCE_DIR}/resources/adjustments/*.json")

function(pf2monster_model_test name)
    add_executable(${name} ${name}.cpp ${PF2MONSTER_MODEL_SOURCES})
    target_include_directories(${name} PRIVATE "${CMAKE_SOURCE_DIR}/src")
    target_link_libraries(${name} PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
    # Where a test finds its fixtures and expected output, and the
    # project's (the built-in files, the examples).
    target_compile_definitions(${name} PRIVATE PF2MONSTER_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
                                               PF2MONSTER_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    qt_add_resources(${name} "${name}_data"
        PREFIX "/data"
        BASE "${CMAKE_SOURCE_DIR}/resources"
        FILES "${CMAKE_SOURCE_DIR}/resources/benchmarks.json" "${CMAKE_SOURCE_DIR}/resources/dcs.json"
              "${CMAKE_SOURCE_DIR}/resources/hazard-benchmarks.json"
              "${CMAKE_SOURCE_DIR}/resources/traits.json" "${CMAKE_SOURCE_DIR}/resources/domains.json"
              "${CMAKE_SOURCE_DIR}/resources/recall-knowledge.json"
              "${CMAKE_SOURCE_DIR}/resources/ancestry-traits.json" ${PF2MONSTER_TEST_RULES})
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

pf2monster_model_test(StatblockTextTests)
pf2monster_model_test(HomebrewLoaderTests)
pf2monster_model_test(ChangeLinesTests)
pf2monster_model_test(AdjustmentsTests)
pf2monster_model_test(ShownStatTests)
pf2monster_model_test(SpokenNameTests)
pf2monster_model_test(StatblockContentTests)
pf2monster_model_test(MythicTests)
pf2monster_model_test(ObsidianExportTests)
pf2monster_model_test(DocumentTests)
pf2monster_model_test(CollectionFilterTests)
