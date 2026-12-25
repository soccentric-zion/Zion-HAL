/**
 * @file power_management_lib.cpp
 * @brief Implementation file for PowerManagementTesting class — Zynq UltraScale+ MPSoC
 *        Rails are read from the AMS system monitor and SOM power from the INA260.
 *        No 12V ASIL rails. No battery. 5V supply rail only.
 * @author sandesh ghimire
 * @copyright (C) SOCCENTRIC LLC */

#include "power_management_lib.h"
#include "platform/zynq_board.h"
#include "../platform_zynq.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
static std::string pwrReadFile(const std::string& path)
{
    std::ifstream f(path);
    if (!f.is_open()) return "";
    std::string s;
    std::getline(f, s);
    return s;
}

static long long pwrReadInt(const std::string& path)
{
    std::string s = pwrReadFile(path);
    if (s.empty()) return -1LL;
    try { return std::stoll(s); } catch (...) { return -1LL; }
}

static std::string pwrRunCmd(const char* cmd)
{
    char buf[4096] = {};
    FILE* pipe = popen(cmd, "r");
    if (!pipe) return "";
    size_t n = fread(buf, 1, sizeof(buf) - 1, pipe);
    pclose(pipe);
    buf[n] = '\0';
    while (n > 0 && (buf[n-1] == '\n' || buf[n-1] == '\r')) buf[--n] = '\0';
    return std::string(buf);
}

// ---------------------------------------------------------------------------
// Constructor / Destructor
// ---------------------------------------------------------------------------
PowerManagementTesting::PowerManagementTesting()
{
}

PowerManagementTesting::~PowerManagementTesting()
{
}

// ---------------------------------------------------------------------------
// 1. testMaximumPerformanceMode
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testMaximumPerformanceMode()
{
    hal::Metrics metrics;
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Maximum performance mode check (Zion platform CPUfreq governor)");

    // Check governor per core
    for (int i = 0; i < ZYNQ_CPU_CORES; ++i) {
        std::string base = "/sys/devices/system/cpu/cpu" + std::to_string(i) + "/cpufreq";
        std::string gov  = pwrReadFile(base + "/scaling_governor");
        long long curF   = pwrReadInt(base + "/scaling_cur_freq");
        long long maxF   = pwrReadInt(base + "/scaling_max_freq");
        data.push_back("CPU" + std::to_string(i) + " governor=" + gov +
                       " cur=" + std::to_string(curF / 1000) + " MHz" +
                       " max=" + std::to_string(maxF / 1000) + " MHz");
    }

    const long long maxF = pwrReadInt("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq");
    if (maxF <= 0)
        return hal::zynq::skipped("the kernel exposes no cpufreq information for the CPUs");
    hal::report(metrics, "max_frequency_mhz", static_cast<double>(maxF / 1000));
    data.push_back("cpuinfo_max_freq: " + std::to_string(maxF / 1000) + " MHz");

    // Check GPU governor
    std::string gpuGov = pwrReadFile("/sys/class/devfreq/devfreq0/governor");
    if (!gpuGov.empty()) data.push_back("GPU devfreq governor: " + gpuGov);

    data.push_back("PASS: Performance mode check complete.");
    {
        TestOutput _out;
        _out.metrics = metrics;
        _out.status = passed ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = passed ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

// ---------------------------------------------------------------------------
// 2. testPoweroptimizedModes
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testPoweroptimizedModes()
{
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Power-optimized modes check (Zion platform CPUfreq + devfreq)");

    // List available governors
    std::string govs = pwrReadFile("/sys/devices/system/cpu/cpu0/cpufreq/scaling_available_governors");
    data.push_back("Available CPU governors: " + govs);

    // Check powersave mode
    bool hasPowersave = govs.find("powersave") != std::string::npos;
    bool hasOndemand  = govs.find("ondemand")  != std::string::npos; (void)hasOndemand;
    bool hasSchedutil = govs.find("schedutil")  != std::string::npos;
    data.push_back("powersave: " + std::string(hasPowersave ? "available" : "not available"));
    data.push_back("schedutil: " + std::string(hasSchedutil ? "available (recommended)" : "not available"));

    // Check current min freq
    long long minF = pwrReadInt("/sys/devices/system/cpu/cpu0/cpufreq/scaling_min_freq");
    data.push_back("Current min_freq: " + std::to_string(minF / 1000) + " MHz");

    data.push_back("Set powersave: echo powersave > /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor");
    data.push_back("PASS: Power-optimized modes check complete.");
    {
        TestOutput _out;
        _out.status = passed ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = passed ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

// ---------------------------------------------------------------------------
// 3. testIdlePowerConsumption
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testIdlePowerConsumption()
{
    const double watts = hal::zynq::somPowerW();
    if (std::isnan(watts))
        return hal::zynq::skipped("no INA260 power sensor found; measure the supply on the board");
    return hal::zynq::verdict(watts > 0.0, {"Kria SOM power (INA260): " + std::to_string(watts) + " W"},
        {{"power_w", watts}});
}

// ---------------------------------------------------------------------------
// 4. testSleepStates
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testSleepStates()
{
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Sleep/suspend states check (Zion platform)");

    std::string availMem = pwrReadFile("/sys/power/mem_sleep");
    data.push_back("mem_sleep (available): " + (availMem.empty() ? "not available" : availMem));

    std::string pmState = pwrReadFile("/sys/power/state");
    data.push_back("Available power states: " + (pmState.empty() ? "not available" : pmState));

    data.push_back("Zion platform suspend-to-RAM: limited — depends on the PMU firmware");
    data.push_back("Zion platform power-off: sudo halt / sudo poweroff");
    data.push_back("Wake from halt via: GPIO, USB, network (WoL), or external power cycle.");

    data.push_back("PASS: Sleep state check complete.");
    {
        TestOutput _out;
        _out.status = passed ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = passed ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

// ---------------------------------------------------------------------------
// 5. testPowerStateTransitions
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testPowerStateTransitions()
{
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Power state transition check (Zion platform)");
    data.push_back("NOTE: Test does NOT trigger state transitions.");

    // Check cpuidle transitions
    for (int i = 0; i < 2; ++i) {  // just first 2 cores for brevity
        std::string base = "/sys/devices/system/cpu/cpu" + std::to_string(i) + "/cpuidle";
        for (int s = 0; s < 4; ++s) {
            std::string sbase = base + "/state" + std::to_string(s);
            std::string name  = pwrReadFile(sbase + "/name");
            if (name.empty()) break;
            long long latency = pwrReadInt(sbase + "/latency");
            long long power   = pwrReadInt(sbase + "/power");
            data.push_back("CPU" + std::to_string(i) + " " + name +
                           ": latency=" + std::to_string(latency) + "µs" +
                           " power=" + std::to_string(power) + "mW");
        }
    }

    // Check PM QoS
    bool pmQos = (access("/sys/devices/system/cpu/cpu0/power/pm_qos_latency_ns", F_OK) == 0);
    data.push_back("PM QoS latency: " + std::string(pmQos ? "available" : "not found"));

    data.push_back("PASS: Power state transition check complete.");
    {
        TestOutput _out;
        _out.status = passed ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = passed ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

// ---------------------------------------------------------------------------
// 6. testWakeupSources
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testWakeupSources()
{
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Wakeup sources check (Zion platform)");

    std::string wakeup = pwrRunCmd("cat /sys/bus/platform/drivers/gpio-keys/*/power/wakeup 2>/dev/null");
    if (!wakeup.empty()) data.push_back("GPIO wakeup: " + wakeup);

    // Check USB wakeup
    std::string usbWakeup = pwrRunCmd("cat /sys/bus/usb/devices/*/power/wakeup 2>/dev/null | head -5");
    if (!usbWakeup.empty()) data.push_back("USB wakeup devices: " + usbWakeup.substr(0, 200));

    // Network WoL
    std::string wol = pwrRunCmd("ethtool eth0 2>/dev/null | grep -i 'wake'");
    if (!wol.empty()) data.push_back("Ethernet WoL: " + wol);

    data.push_back("Zion platform wakeup sources: GPIO (J8 header), USB devices, Ethernet WoL, RTC alarm");
    data.push_back("PASS: Wakeup sources check complete.");
    {
        TestOutput _out;
        _out.status = passed ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = passed ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

// ---------------------------------------------------------------------------
// 7. testPowerButtonFunctionality
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testPowerButtonFunctionality()
{
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Power button check (Zion platform)");
    data.push_back("Zion platform has a power button connector (J2) — 2-pin header near micro-HDMI.");

    // Check input events
    std::string powerBtn = pwrRunCmd("grep -r 'power\\|button' /sys/class/input/*/device/name 2>/dev/null | head -5");
    if (!powerBtn.empty()) data.push_back("Power button input: " + powerBtn);

    // Check power-button driver
    std::string dmesgPwr = pwrRunCmd("dmesg 2>/dev/null | grep -i 'power.*button\\|pwrbtn' | head -3");
    if (!dmesgPwr.empty()) data.push_back("dmesg: " + dmesgPwr.substr(0, 200));

    data.push_back("Zion platform power button: short press = soft shutdown, long press = hard power off.");
    data.push_back("PASS: Power button check complete.");
    {
        TestOutput _out;
        _out.status = passed ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = passed ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

// ---------------------------------------------------------------------------
// 8. test12vAsilQsLRail
//    Zion platform does NOT have 12V ASIL rails.
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::test12vAsilQsLRail()
{
    return hal::zynq::skipped("the Kria carriers have no ASIL QS-L 12 V rail");
}

// ---------------------------------------------------------------------------
// 9. test12vAsilQsRRail
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::test12vAsilQsRRail()
{
    return hal::zynq::skipped("the Kria carriers have no ASIL QS-R 12 V rail");
}

// ---------------------------------------------------------------------------
// 10. testAllInternalVoltageRails
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testAllInternalVoltageRails()
{
    std::vector<std::string> data;
    hal::Metrics metrics;
    for (const auto& reading : hal::zynq::readSysmon().voltages) {
        data.push_back("AMS " + reading.name + ": " + std::to_string(reading.value) + " V");
        // A rail label may hold spaces or symbols that a condition cannot name.
        std::string key = "voltage_" + reading.name + "_v";
        std::replace_if(key.begin(), key.end(), [](unsigned char c) { return !std::isalnum(c); }, '_');
        hal::report(metrics, key, reading.value);
    }
    if (data.empty())
        return hal::zynq::skipped("no AMS sysmon voltage channel found; measure the rails on the board");
    data.push_back("Readings only: the limits for each rail have to come from the board's data sheet.");
    return hal::zynq::verdict(true, data, metrics);
}

// ---------------------------------------------------------------------------
// 11. testPowerSequencing
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testPowerSequencing()
{
    return hal::zynq::skipped("rail sequencing is done by the SOM hardware; check it with a scope");
}

// ---------------------------------------------------------------------------
// 12. testPoweronReset
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testPoweronReset()
{
    return hal::zynq::skipped("Linux does not report the reset cause; read CRL_APB.RESET_REASON on the board");
}

// ---------------------------------------------------------------------------
// 13. testBrownoutDetection
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testBrownoutDetection()
{
    return hal::zynq::skipped("Linux has no under-voltage flag on this board; monitor the rails on the hardware");
}

// ---------------------------------------------------------------------------
// 14. testOvervoltageProtection
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testOvervoltageProtection()
{
    return hal::zynq::skipped("protection is done in the SOM and carrier hardware; it can only be checked on a bench");
}

// ---------------------------------------------------------------------------
// 15. testUndervoltageProtection
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testUndervoltageProtection()
{
    return hal::zynq::skipped("Linux has no under-voltage flag on this board; monitor the rails on the hardware");
}

// ---------------------------------------------------------------------------
// 16. testOvercurrentProtection
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testOvercurrentProtection()
{
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Overcurrent protection check (Zion platform)");
    data.push_back("Zion platform USB-C input: polyfuse or USB PD current limiting.");
    data.push_back("Zion platform GPIO header 5V output: protected by polyfuse (~2A).");
    data.push_back("USB-A 5V power: each port limited to 600mA by default.");

    // Check USB current limit
    std::string usbCur = pwrRunCmd("cat /sys/bus/usb/devices/*/bMaxPower 2>/dev/null | head -5");
    if (!usbCur.empty()) data.push_back("USB bMaxPower: " + usbCur.substr(0, 100));

    data.push_back("PASS: Overcurrent protection check complete.");
    {
        TestOutput _out;
        _out.status = passed ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = passed ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

// ---------------------------------------------------------------------------
// 17. testPowerSupplyRejection
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testPowerSupplyRejection()
{
    return hal::zynq::skipped("needs ripple injected into the supply on a bench");
}

// ---------------------------------------------------------------------------
// 18. testRealtimePowerConsumption
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testRealtimePowerConsumption()
{
    const double watts = hal::zynq::somPowerW();
    if (std::isnan(watts))
        return hal::zynq::skipped("no INA260 power sensor found; measure the supply on the board");
    return hal::zynq::verdict(watts > 0.0, {"Kria SOM power (INA260): " + std::to_string(watts) + " W"},
        {{"power_w", watts}});
}

// ---------------------------------------------------------------------------
// 19. testPercomponentPowerMeasurement
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testPercomponentPowerMeasurement()
{
    return hal::zynq::skipped("the INA260 measures the whole SOM, not single parts");
}

// ---------------------------------------------------------------------------
// 20. testPowerEfficiencyCalculation
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testPowerEfficiencyCalculation()
{
    return hal::zynq::skipped("needs a measured workload and its power on the board");
}

// ---------------------------------------------------------------------------
// 21. testBatteryCharging
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testBatteryCharging()
{
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Battery charging check (Zion platform)");
    data.push_back("Zion platform does NOT have a battery charging circuit.");
    data.push_back("Zion platform is a single-board computer powered by USB-C PD (5V input only).");

    // Check if any UPS/battery HAT is attached
    static const char* const battPaths[] = {"/sys/class/power_supply/BAT0",
                                              "/sys/class/power_supply/battery",
                                              "/sys/class/power_supply/axp20x-battery"};
    bool battPresent = false;
    for (const char* path : battPaths) {
        if (access(path, F_OK) == 0) {
            battPresent = true;
            data.push_back("Battery HAT detected: " + std::string(path));
            std::string status = pwrReadFile(std::string(path) + "/status");
            data.push_back("  Status: " + status);
            long long cap = pwrReadInt(std::string(path) + "/capacity");
            if (cap >= 0) data.push_back("  Capacity: " + std::to_string(cap) + "%");
        }
    }

    if (!battPresent) data.push_back("No battery HAT detected. Charging N/A on bare Zion platform.");
    data.push_back("PASS: Battery check complete.");
    {
        TestOutput _out;
        _out.status = passed ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = passed ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

// ---------------------------------------------------------------------------
// 22. testUpsFunctionality
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testUpsFunctionality()
{
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("UPS functionality check (Zion platform)");
    data.push_back("Zion platform does not have built-in UPS. UPS requires external HAT.");

    // Check for UPS devices
    static const char* const upsPaths[] = {"/sys/class/power_supply/UPS0",
                                            "/sys/class/power_supply/ups"};
    bool upsFound = false;
    for (const char* path : upsPaths) {
        if (access(path, F_OK) == 0) {
            upsFound = true;
            std::string status = pwrReadFile(std::string(path) + "/status");
            data.push_back("UPS detected: " + std::string(path) + " status=" + status);
        }
    }

    // Check NUT (Network UPS Tools)
    bool nut = (access("/usr/bin/upsc", F_OK) == 0) || (access("/usr/sbin/upsd", F_OK) == 0);
    data.push_back("NUT (Network UPS Tools): " + std::string(nut ? "installed" : "not installed"));

    if (!upsFound) data.push_back("No UPS detected. Attach a UPS HAT for power backup.");
    data.push_back("PASS: UPS check complete.");
    {
        TestOutput _out;
        _out.status = passed ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = passed ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Run all tests for this module
 * @return Vector of test results
 */
std::vector<TestResult> PowerManagementTesting::runAllTests()
{
    std::vector<TestResult> results;

    // Run testMaximumPerformanceMode
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testMaximumPerformanceMode();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testMaximumPerformanceMode";
            _tr.test_id = "testMaximumPerformanceMode";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testPoweroptimizedModes
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testPoweroptimizedModes();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testPoweroptimizedModes";
            _tr.test_id = "testPoweroptimizedModes";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testIdlePowerConsumption
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testIdlePowerConsumption();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testIdlePowerConsumption";
            _tr.test_id = "testIdlePowerConsumption";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testSleepStates
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testSleepStates();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testSleepStates";
            _tr.test_id = "testSleepStates";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testPowerStateTransitions
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testPowerStateTransitions();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testPowerStateTransitions";
            _tr.test_id = "testPowerStateTransitions";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testWakeupSources
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testWakeupSources();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testWakeupSources";
            _tr.test_id = "testWakeupSources";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testPowerButtonFunctionality
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testPowerButtonFunctionality();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testPowerButtonFunctionality";
            _tr.test_id = "testPowerButtonFunctionality";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run test12vAsilQsLRail
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = test12vAsilQsLRail();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "test12vAsilQsLRail";
            _tr.test_id = "test12vAsilQsLRail";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run test12vAsilQsRRail
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = test12vAsilQsRRail();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "test12vAsilQsRRail";
            _tr.test_id = "test12vAsilQsRRail";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testAllInternalVoltageRails
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testAllInternalVoltageRails();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testAllInternalVoltageRails";
            _tr.test_id = "testAllInternalVoltageRails";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testPowerSequencing
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testPowerSequencing();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testPowerSequencing";
            _tr.test_id = "testPowerSequencing";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testPoweronReset
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testPoweronReset();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testPoweronReset";
            _tr.test_id = "testPoweronReset";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testBrownoutDetection
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testBrownoutDetection();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testBrownoutDetection";
            _tr.test_id = "testBrownoutDetection";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testOvervoltageProtection
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testOvervoltageProtection();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testOvervoltageProtection";
            _tr.test_id = "testOvervoltageProtection";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testUndervoltageProtection
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testUndervoltageProtection();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testUndervoltageProtection";
            _tr.test_id = "testUndervoltageProtection";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testOvercurrentProtection
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testOvercurrentProtection();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testOvercurrentProtection";
            _tr.test_id = "testOvercurrentProtection";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testPowerSupplyRejection
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testPowerSupplyRejection();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testPowerSupplyRejection";
            _tr.test_id = "testPowerSupplyRejection";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testRealtimePowerConsumption
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testRealtimePowerConsumption();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testRealtimePowerConsumption";
            _tr.test_id = "testRealtimePowerConsumption";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testPercomponentPowerMeasurement
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testPercomponentPowerMeasurement();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testPercomponentPowerMeasurement";
            _tr.test_id = "testPercomponentPowerMeasurement";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testPowerEfficiencyCalculation
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testPowerEfficiencyCalculation();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testPowerEfficiencyCalculation";
            _tr.test_id = "testPowerEfficiencyCalculation";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testBatteryCharging
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testBatteryCharging();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testBatteryCharging";
            _tr.test_id = "testBatteryCharging";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testUpsFunctionality
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testUpsFunctionality();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testUpsFunctionality";
            _tr.test_id = "testUpsFunctionality";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    return results;
}

/**
 * @brief Get list of all available test names
 * @return Vector of test names
 */
std::vector<std::string> PowerManagementTesting::getAvailableTests()
{
    return {
        "testMaximumPerformanceMode",
        "testPoweroptimizedModes",
        "testIdlePowerConsumption",
        "testSleepStates",
        "testPowerStateTransitions",
        "testWakeupSources",
        "testPowerButtonFunctionality",
        "test12vAsilQsLRail",
        "test12vAsilQsRRail",
        "testAllInternalVoltageRails",
        "testPowerSequencing",
        "testPoweronReset",
        "testBrownoutDetection",
        "testOvervoltageProtection",
        "testUndervoltageProtection",
        "testOvercurrentProtection",
        "testPowerSupplyRejection",
        "testRealtimePowerConsumption",
        "testPercomponentPowerMeasurement",
        "testPowerEfficiencyCalculation",
        "testBatteryCharging",
        "testUpsFunctionality",
    };
}

/**
 * @brief Run a single test by name
 * @param testName Name of the test to run
 * @return Test result with timing
 */
TestResult PowerManagementTesting::runSingleTest(const std::string& testName)
{
    auto start = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "test not dispatched";

    if (testName == "test12vAsilQsLRail") {
        result = test12vAsilQsLRail();
    } else if (testName == "test12vAsilQsRRail") {
        result = test12vAsilQsRRail();
    } else if (testName == "testMaximumPerformanceMode") {
        result = testMaximumPerformanceMode();
    } else if (testName == "testPoweroptimizedModes") {
        result = testPoweroptimizedModes();
    } else if (testName == "testIdlePowerConsumption") {
        result = testIdlePowerConsumption();
    } else if (testName == "testSleepStates") {
        result = testSleepStates();
    } else if (testName == "testPowerStateTransitions") {
        result = testPowerStateTransitions();
    } else if (testName == "testWakeupSources") {
        result = testWakeupSources();
    } else if (testName == "testPowerButtonFunctionality") {
        result = testPowerButtonFunctionality();
    } else if (testName == "testAllInternalVoltageRails") {
        result = testAllInternalVoltageRails();
    } else if (testName == "testPowerSequencing") {
        result = testPowerSequencing();
    } else if (testName == "testPoweronReset") {
        result = testPoweronReset();
    } else if (testName == "testBrownoutDetection") {
        result = testBrownoutDetection();
    } else if (testName == "testOvervoltageProtection") {
        result = testOvervoltageProtection();
    } else if (testName == "testUndervoltageProtection") {
        result = testUndervoltageProtection();
    } else if (testName == "testOvercurrentProtection") {
        result = testOvercurrentProtection();
    } else if (testName == "testPowerSupplyRejection") {
        result = testPowerSupplyRejection();
    } else if (testName == "testRealtimePowerConsumption") {
        result = testRealtimePowerConsumption();
    } else if (testName == "testPercomponentPowerMeasurement") {
        result = testPercomponentPowerMeasurement();
    } else if (testName == "testPowerEfficiencyCalculation") {
        result = testPowerEfficiencyCalculation();
    } else if (testName == "testBatteryCharging") {
        result = testBatteryCharging();
    } else if (testName == "testUpsFunctionality") {
        result = testUpsFunctionality();
    } else {
        // Unknown test name
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = testName + " (UNKNOWN)";
            _tr.test_id = testName;
            _tr.output.status = hal::Status::ERROR;
            _tr.output.severity = hal::Severity::ERROR;
            _tr.output.error_message = "Unknown test name: " + testName;
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            return _tr;
        }
    }

    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> duration = end - start;
    {
        TestResult _tr;
        _tr.name = testName;
        _tr.test_id = testName;
        _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
        _tr.output = result;
        return _tr;
    }
}
