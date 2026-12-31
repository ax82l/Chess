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

cmake_minimum_required(VERSION 3.22)
project(chessbridge CXX)
set(CMAKE_CXX_STANDARD 17)
# shared with the terminal version: one copy of the logic
set(T ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../core)
set(SRC)
foreach(n board notation time_control bb_attacks bb_position bb_eval bb_search durable_file logger
          glicko2 puzzle_types puzzle_bank puzzle_profile puzzle_session
          puzzle_worker puzzle_generator puzzle_themes puzzle_difficulty)
  list(APPEND SRC ${T}/src/${n}.cpp)
endforeach()
add_library(chessbridge SHARED bridge.cpp ${SRC})
target_include_directories(chessbridge PRIVATE ${T}/include ${T}/../terminal/include)
target_link_options(chessbridge PRIVATE -Wl,-z,max-page-size=16384)
