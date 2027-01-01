# CMakeLists.txt
# Chess — Terminal Chess Platform
# Copyright (C) 2026 ax82l
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program. If not, see <https://www.gnu.org/licenses/>.

cmake_minimum_required(VERSION 3.16)
project(chess_tui CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(CHESS_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(CHESS_BUILD_TESTS "Build the test suite" ON)

find_package(Threads REQUIRED)

set(CHESS_WARNING_FLAGS -Wall -Wextra)
set(CHESS_SANITIZE_FLAGS "")
if(CHESS_SANITIZE)
    set(CHESS_SANITIZE_FLAGS -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined -g -O1)
endif()

include(CheckIPOSupported)
check_ipo_supported(RESULT CHESS_IPO_SUPPORTED OUTPUT CHESS_IPO_REASON)
if(CHESS_IPO_SUPPORTED)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
endif()

add_library(chess_core STATIC
    ../core/src/board.cpp
    ../core/src/notation.cpp
    src/terminal_ui.cpp
    src/color_theme.cpp
    src/command.cpp
    src/terminal_input.cpp
    src/settings_persistence.cpp
    ../core/src/bb_attacks.cpp
    ../core/src/bb_position.cpp
    ../core/src/bb_eval.cpp
    ../core/src/bb_search.cpp
    ../core/src/durable_file.cpp
    ../core/src/glicko2.cpp
    ../core/src/puzzle_types.cpp
    ../core/src/puzzle_themes.cpp
    ../core/src/puzzle_difficulty.cpp
    ../core/src/puzzle_generator.cpp
    src/puzzle_showcase.cpp
    ../core/src/puzzle_bank.cpp
    ../core/src/puzzle_profile.cpp
    ../core/src/puzzle_session.cpp
    ../core/src/puzzle_worker.cpp
    src/puzzle_app.cpp
    src/puzzle_ui.cpp
    src/process_pipe.cpp
    src/uci_engine.cpp
    src/engine_manager.cpp
    src/engine_slots.cpp
    src/content_text.cpp
    src/game_actions.cpp
    src/menu_ui.cpp
    src/settings_overlay.cpp
    src/game_screen.cpp
    src/analysis.cpp
    src/theme_preview.cpp
    src/ui_prompts.cpp
    src/device_info.cpp
    ../core/src/time_control.cpp
    ../core/src/logger.cpp
    src/debug_panel.cpp
)
target_include_directories(chess_core PUBLIC include ../core/include)
target_link_libraries(chess_core PUBLIC Threads::Threads)
target_compile_options(chess_core PUBLIC ${CHESS_WARNING_FLAGS} ${CHESS_SANITIZE_FLAGS})
target_link_options(chess_core PUBLIC ${CHESS_SANITIZE_FLAGS})

add_executable(chess_tui src/main.cpp)
target_link_libraries(chess_tui PRIVATE chess_core)

add_executable(board_svg tools/board_svg.cpp)
target_link_libraries(board_svg PRIVATE chess_core)

add_executable(match tools/match.cpp)
target_link_libraries(match PRIVATE chess_core)

add_executable(puzzle_seed tools/puzzle_seed.cpp)
target_link_libraries(puzzle_seed PRIVATE chess_core)

if(CHESS_BUILD_TESTS)
    enable_testing()

    file(COPY tests/fake_engine.sh
         DESTINATION ${CMAKE_CURRENT_BINARY_DIR}/tests
         FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)

    foreach(test_name test_board test_clock test_engine test_game test_bitboard test_puzzle test_log)
        add_executable(${test_name} tests/${test_name}.cpp)
        target_include_directories(${test_name} PRIVATE tests)
        target_link_libraries(${test_name} PRIVATE chess_core)
        add_test(NAME ${test_name} COMMAND ${test_name})
        set_tests_properties(${test_name} PROPERTIES TIMEOUT 180)
    endforeach()

    foreach(test_name test_engine test_game test_log)
        target_compile_definitions(${test_name} PRIVATE FAKE_ENGINE_PATH="${CMAKE_CURRENT_BINARY_DIR}/tests/fake_engine.sh")
    endforeach()
endif()
