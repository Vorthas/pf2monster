# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Vorthas

# The Model sources (src/Model and its subfolders), for every target that
# compiles them: the app, the tests (tests/ModelTests, tests/WidgetTests) and
# the harnesses (tools/harness/*), so a new Model file or folder needs no
# CMake edit anywhere. Include it, then use
#   PF2MONSTER_MODEL_SOURCES  the .cpp files
#   PF2MONSTER_MODEL_HEADERS  the .h files (for IDEs; the app lists them)
get_filename_component(PF2MONSTER_MODEL_DIR "${CMAKE_CURRENT_LIST_DIR}/../src/Model" ABSOLUTE)
file(GLOB_RECURSE PF2MONSTER_MODEL_SOURCES CONFIGURE_DEPENDS "${PF2MONSTER_MODEL_DIR}/*.cpp")
file(GLOB_RECURSE PF2MONSTER_MODEL_HEADERS CONFIGURE_DEPENDS "${PF2MONSTER_MODEL_DIR}/*.h")
