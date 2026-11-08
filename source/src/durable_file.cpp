// durable_file.cpp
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
#include "durable_file.hpp"
#include "logger.hpp"
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>

namespace chess {

bool commitTempFile(const std::string& tempPath, const std::string& finalPath) {
    int fd = open(tempPath.c_str(), O_RDONLY);
    if (fd < 0) {
        LOG_ERROR("file", "commit failed: cannot reopen " << tempPath);
        std::remove(tempPath.c_str());
        return false;
    }
    bool synced = (fsync(fd) == 0);
    close(fd);
    if (!synced) {
        LOG_ERROR("file", "commit failed: fsync of " << tempPath << " failed");
        std::remove(tempPath.c_str());
        return false;
    }
    if (std::rename(tempPath.c_str(), finalPath.c_str()) != 0) {
        LOG_ERROR("file", "commit failed: rename to " << finalPath << " failed");
        std::remove(tempPath.c_str());
        return false;
    }
    LOG_DEBUG("file", "committed " << finalPath);
    return true;
}

}
