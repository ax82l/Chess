# CMakeLiat.txt
# Chess by ax82l
# Minimal CMake setup for the starter version of the terminal chess platform.
cmake_minimum_required(VERSION 3.16)
project(chess_tui CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

add_executable(chess_tui
    src/main.cpp
    src/board.cpp
    src/notation.cpp
    src/terminal_ui.cpp
    src/color_theme.cpp
    src/command.cpp
    src/terminal_input.cpp
    src/settings_persistence.cpp
    src/mate_finder.cpp
    src/mate_search.cpp
    src/puzzle_gen.cpp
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
)

target_include_directories(chess_tui PRIVATE include)
target_link_libraries(chess_tui PRIVATE Threads::Threads)
