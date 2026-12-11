# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Vorthas

# Before/after check: writes every creature or hazard's Scribe text and a
# hash of its rendered statblock, to diff against an earlier run. See
# main.cpp and run.sh.
#
#   tools/harness/statblockdump/run.sh <scratch folder> <label>   (from the project root)

cmake_minimum_required(VERSION 3.21)
project(statblockdump LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 REQUIRED COMPONENTS Widgets)

get_filename_component(P "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
include(${P}/cmake/ModelSources.cmake)
file(GLOB RENDERING CONFIGURE_DEPENDS ${P}/src/Rendering/*.cpp)
file(GLOB RULES CONFIGURE_DEPENDS ${P}/resources/roadmaps/*.json ${P}/resources/adjustments/*.json)
add_executable(statblockdump main.cpp ${PF2MONSTER_MODEL_SOURCES} ${RENDERING} ${P}/src/Export/StatblockExport.cpp)
target_include_directories(statblockdump PRIVATE ${P}/src)
target_link_libraries(statblockdump PRIVATE Qt6::Widgets)
find_package(Fontconfig)
if(Fontconfig_FOUND)
    target_link_libraries(statblockdump PRIVATE Fontconfig::Fontconfig)
    target_compile_definitions(statblockdump PRIVATE SCRIBE_HAVE_FONTCONFIG)
endif()
qt_add_resources(statblockdump "data" PREFIX "/data" BASE "${P}/resources"
    FILES ${P}/resources/benchmarks.json ${P}/resources/dcs.json ${P}/resources/hazard-benchmarks.json
          ${P}/resources/traits.json ${P}/resources/domains.json ${P}/resources/recall-knowledge.json
          ${P}/resources/ancestry-traits.json ${RULES})
