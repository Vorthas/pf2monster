# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Vorthas

# Template regression harness: applies a template file to every test
# creature with several sets of choices and writes the statblocks (Scribe
# text) to one file, to compare with a baseline. See main.cpp.
#
#   cmake -S tools/harness/rimebound -B <scratch>/build && cmake --build <scratch>/build
#   (from the project root) see tools/harness/rimebound/run.sh

cmake_minimum_required(VERSION 3.21)
project(rimeboundharness LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 REQUIRED COMPONENTS Widgets)

get_filename_component(P "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
file(GLOB MODEL ${P}/src/Model/*.cpp ${P}/src/Model/Changes/*.cpp)
file(GLOB RULES ${P}/resources/roadmaps/*.json ${P}/resources/adjustments/*.json)
add_executable(harness main.cpp ${MODEL})
target_include_directories(harness PRIVATE ${P}/src)
target_link_libraries(harness PRIVATE Qt6::Widgets)
qt_add_resources(harness "data" PREFIX "/data" BASE "${P}/resources"
    FILES ${P}/resources/benchmarks.json ${P}/resources/dcs.json ${P}/resources/hazard-benchmarks.json
          ${P}/resources/traits.json ${P}/resources/domains.json ${P}/resources/recall-knowledge.json
          ${P}/resources/ancestry-traits.json ${RULES})
