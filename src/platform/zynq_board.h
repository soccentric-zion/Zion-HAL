/**
 * @file zynq_board.h
 * @brief Small helpers shared by module tests on Zynq UltraScale+ MPSoC
 * @copyright (C) SOCCENTRIC LLC
 *
 * Header only, so a module library needs no extra link dependency. The sysfs
 * root is a parameter so the readers can be tested against a made-up tree.
 */

#pragma once

#include "lib_base.h"

#include <cmath>
#include <cstdlib>
#include <dirent.h>
#include <fstream>
#include <algorithm>
#include <string>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace hal {
namespace zynq {

inline TestOutput makeOutput(Status status, Severity severity, const std::vector<std::string>& lines)
{
    TestOutput out;
    out.status = status;
    out.severity = severity;
    for (size_t i = 0; i < lines.size(); ++i)
        out.reason["detail_" + std::to_string(i)] = lines[i];
    return out;
}

/** The check cannot be made here; `reason` says why. */
inline TestOutput skipped(const std::string& reason)
{
    return makeOutput(Status::SKIPPED, Severity::INFO, {"SKIPPED: " + reason});
}

/** A verdict with the lines that led to it. */
inline TestOutput verdict(bool passed, const std::vector<std::string>& lines, Metrics metrics = {})
{
    TestOutput out = makeOutput(passed ? Status::PASS : Status::FAIL,
                                passed ? Severity::INFO : Severity::ERROR, lines);
    out.metrics = std::move(metrics);
    return out;
}

/**
 * For a test that only passes when something was read: PASS when it was,
 * otherwise SKIPPED, with the reason ahead of the lines gathered on the way.
 */
inline TestOutput measured(bool found, const std::string& reason, std::vector<std::string> lines,
                           Metrics metrics = {})
{
    if (!found)
        lines.insert(lines.begin(), "SKIPPED: " + reason);
    TestOutput out = makeOutput(found ? Status::PASS : Status::SKIPPED, Severity::INFO, lines);
    out.metrics = std::move(metrics);
    return out;
}

/** First line of a file, or "" when it cannot be read. */
inline std::string readLine(const std::string& path)
{
    std::ifstream file(path);
    std::string line;
    if (file.is_open())
        std::getline(file, line);
    return line;
}

/** Names in a directory, sorted; empty when it cannot be opened. */
inline std::vector<std::string> listDir(const std::string& path)
{
    std::vector<std::string> names;
    if (DIR* dir = opendir(path.c_str())) {
        while (const dirent* entry = readdir(dir)) {
            const std::string name = entry->d_name;
            if (name != "." && name != "..")
                names.push_back(name);
        }
        closedir(dir);
    }
    std::sort(names.begin(), names.end());
    return names;
}

/** True when `path` exists and is a directory or a link to one. */
inline bool isDirectory(const std::string& path)
{
    struct stat info {};
    return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}

/** True when `path` is on tmpfs or ramfs, so writing there times memory, not storage. */
inline bool isRamBacked(const std::string& path)
{
    struct statfs info {};
    return statfs(path.c_str(), &info) == 0 &&
           (info.f_type == 0x01021994 /* tmpfs */ || info.f_type == static_cast<decltype(info.f_type)>(0x858458f6) /* ramfs */);
}

/** Where the readers below look; the host tests point it at a made-up tree. */
inline std::string& sysRoot()
{
    static std::string root = "/sys";
    return root;
}

/**
 * The first wired network interface with real hardware behind it. The name
 * depends on the image (eth0, end0, ...); "eth0" when none can be seen.
 */
inline std::string ethIface(const std::string& sys = sysRoot())
{
    const std::string net = sys + "/class/net/";
    for (const auto& name : listDir(net))
        if (readLine(net + name + "/type") == "1" && access((net + name + "/device").c_str(), F_OK) == 0 &&
            access((net + name + "/wireless").c_str(), F_OK) != 0)
            return name;
    return "eth0";
}

/** `text` with "eth0" replaced by the interface that is really there. */
inline std::string onEth(std::string text)
{
    const std::string name = ethIface();
    for (size_t at = text.find("eth0"); at != std::string::npos; at = text.find("eth0", at + name.size()))
        text.replace(at, 4, name);
    return text;
}

/** True when the device tree says this is a Zynq UltraScale+ MPSoC. */
inline bool isZynqMp(const std::string& sys = sysRoot())
{
    std::ifstream file(sys + "/firmware/devicetree/base/compatible");
    std::string entry;
    while (std::getline(file, entry, '\0'))
        if (entry.find("xlnx,zynqmp") != std::string::npos)
            return true;
    return false;
}

struct Reading {
    std::string name; ///< channel label when the driver gives one, else the channel
    double value;     ///< degrees C or volts
};

struct Sysmon {
    std::vector<Reading> temperatures;
    std::vector<Reading> voltages;
    bool present() const { return !temperatures.empty() || !voltages.empty(); }
};

/**
 * Read the AMS system monitor through the standard Linux IIO attributes.
 * Which rail a voltage channel measures depends on the kernel and the board,
 * so readings are reported as they are and not judged here.
 */
inline Sysmon readSysmon(const std::string& sys = sysRoot())
{
    Sysmon monitor;
    const std::string root = sys + "/bus/iio/devices";
    for (const auto& device : listDir(root)) {
        const std::string dir = root + "/" + device + "/";
        if (readLine(dir + "name").find("ams") == std::string::npos)
            continue;
        for (const auto& file : listDir(dir)) {
            const bool temp = file.rfind("in_temp", 0) == 0;
            if (!temp && file.rfind("in_voltage", 0) != 0)
                continue;
            const auto suffix = file.rfind('_');
            const std::string kind = file.substr(suffix + 1);
            if (kind != "raw" && kind != "input")
                continue;
            const std::string channel = file.substr(0, suffix);
            const std::string value = readLine(dir + file);
            if (value.empty())
                continue;
            try {
                // IIO reports milli-units, either directly or after offset and scale.
                double milli = std::stod(value);
                if (kind == "raw") {
                    const std::string offset = readLine(dir + channel + "_offset");
                    const std::string scale = readLine(dir + channel + "_scale");
                    if (scale.empty())
                        continue;
                    milli = (milli + (offset.empty() ? 0.0 : std::stod(offset))) * std::stod(scale);
                }
                const std::string label = readLine(dir + channel + "_label");
                (temp ? monitor.temperatures : monitor.voltages)
                    .push_back({label.empty() ? channel.substr(3) : label, milli / 1000.0});
            }
            catch (const std::exception&) {
                continue; // not a number: ignore this channel
            }
        }
    }
    return monitor;
}

/** Hottest sysmon temperature in degrees C, or NaN when there is no sysmon. */
inline double dieTemperatureC(const std::string& sys = sysRoot())
{
    double hottest = NAN;
    for (const auto& reading : readSysmon(sys).temperatures)
        if (std::isnan(hottest) || reading.value > hottest)
            hottest = reading.value;
    return hottest;
}

/**
 * Power drawn by the Kria SOM in watts, from the INA260 on the carrier, or NaN
 * when the board has no such sensor.
 */
inline double somPowerW(const std::string& sys = sysRoot())
{
    const std::string root = sys + "/class/hwmon";
    for (const auto& device : listDir(root)) {
        if (readLine(root + "/" + device + "/name").find("ina260") == std::string::npos)
            continue;
        const std::string microwatts = readLine(root + "/" + device + "/power1_input");
        if (!microwatts.empty())
            return std::strtod(microwatts.c_str(), nullptr) / 1e6;
    }
    return NAN;
}

} // namespace zynq
} // namespace hal
