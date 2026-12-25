// test_framework.hpp
/*

* Chess — Terminal Chess Platform
* Copyright (C) 2026 ax82l
* 
* This program is free software: you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation, either version 3 of the License, or
* (at your option) any later version.
* 
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
* GNU General Public License for more details.
* 
* You should have received a copy of the GNU General Public License
* along with this program. If not, see <https://www.gnu.org/licenses/>.
  */
#pragma once
#include <cstdio>
#include <sstream>
#include <string>

namespace testing {

inline int& failures() {
    static int count = 0;
    return count;
}

inline int& checks() {
    static int count = 0;
    return count;
}

template <typename A, typename B>
inline void checkEqual(const A& a, const B& b, const char* exprA, const char* exprB, const char* file, int line) {
    checks()++;
    if (a == b) return;
    std::ostringstream left, right;
    left << a;
    right << b;
    std::fprintf(stderr, "%s:%d: CHECK_EQ failed: %s == %s\n    left:  %s\n    right: %s\n",
                 file, line, exprA, exprB, left.str().c_str(), right.str().c_str());
    failures()++;
}

inline int finish(const char* name) {
    if (failures() == 0) {
        std::printf("%s: %d checks passed\n", name, checks());
        return 0;
    }
    std::fprintf(stderr, "%s: %d of %d checks FAILED\n", name, failures(), checks());
    return 1;
}

}

#define CHECK(cond) do { \
    testing::checks()++; \
    if (!(cond)) { \
        std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
        testing::failures()++; \
    } \
} while (0)

#define CHECK_EQ(a, b) testing::checkEqual((a), (b), #a, #b, __FILE__, __LINE__)
