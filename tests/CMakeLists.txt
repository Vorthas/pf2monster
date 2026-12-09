# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Vorthas

# Tests for pf2monster, built with -DPF2MONSTER_BUILD_TESTS=ON and run with
# ctest. Each runs headless with its settings and homebrew in a scratch
# folder inside the build directory, never the user's.
find_package(Qt6 REQUIRED COMPONENTS Test)

add_subdirectory(ModelTests)
add_subdirectory(RenderTests)
add_subdirectory(WidgetTests)
add_subdirectory(AppTests)
