// device_info.hpp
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
#include <string>

namespace chess {

struct DeviceInfo {
    int logicalThreads = 0;
    int physicalCores = 0;
    long long totalRamMb = 0;
};

DeviceInfo detectDeviceInfo();
const DeviceInfo& deviceInfo();

long long recommendedThreads(const DeviceInfo& info);
long long recommendedHashMb(const DeviceInfo& info);

bool isThreadsOption(const std::string& optionName);
bool isHashOption(const std::string& optionName);

std::string deviceSummaryLine(const DeviceInfo& info);

}
