/**
 * @file monitor_items.h
 * @brief Shared Zynq UltraScale+ MPSoC sysfs hardware monitor items.
 * @copyright (C) Soccentric LLC
 *
 * Used by both the CLI test runner (test_runner.h) and the gRPC server
 * (typed_module_handler.h) so monitoring mode reports real values.
 * Readers return "N/A" when the sysfs path does not exist on this board.
 */
#pragma once

#include "lib_base.h"

#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

inline std::string miReadSysfs(const std::string& path)
{
    std::ifstream f(path);
    if (!f.is_open()) {
        return "";
    }
    std::string line;
    std::getline(f, line);
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r' || line.back() == ' ')) {
        line.pop_back();
    }
    return line;
}

inline std::vector<MonitorItem> zionMonitorItems()
{
    return {
        {"cpu_temp_C", []() {
            std::string v = miReadSysfs("/sys/class/thermal/thermal_zone0/temp");
            if (v.empty()) return std::string("N/A");
            std::ostringstream ss;
            ss << std::fixed << std::setprecision(1) << (std::stod(v) / 1000.0);
            return ss.str();
        }},
        {"cpu0_freq_MHz", []() {
            std::string v = miReadSysfs("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq");
            if (v.empty()) return std::string("N/A");
            return std::to_string(std::stoll(v) / 1000);
        }},
        {"gpu_freq_MHz", []() {
            std::string v = miReadSysfs("/sys/class/devfreq/fde00000.gpu/cur_freq");
            if (v.empty()) return std::string("N/A");
            return std::to_string(std::stoll(v) / 1000000);
        }},
        {"mem_avail_MB", []() {
            std::ifstream f("/proc/meminfo");
            if (!f.is_open()) return std::string("N/A");
            std::string line;
            while (std::getline(f, line)) {
                if (line.rfind("MemAvailable:", 0) == 0) {
                    std::istringstream ss(line.substr(13));
                    long long kb = 0;
                    ss >> kb;
                    return std::to_string(kb / 1024) + " MB";
                }
            }
            return std::string("N/A");
        }},
    };
}