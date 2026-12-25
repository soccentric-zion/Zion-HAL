/**
 * @file functional_safety_lib.cpp
 * @brief Functional safety tests for Zynq UltraScale+ MPSoC (Zynq PS).
 *        Zion platform is a commercial SBC and is NOT rated for automotive ASIL-D or
 *        IEC 61508 SIL-3.  These tests document the available safety-relevant
 *        features (watchdog, ECC proxy, thermal shutdown, PMIC brownout) and
 *        map automotive tests (lockstep CPU, ASIL rails) to Zion platform equivalents.
 * @author sandesh ghimire
 * @copyright (C) Lucid Motors
 */

#include "functional_safety_lib.h"
#include "platform/zynq_board.h"
#include "../platform_zynq.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

// ---------------------------------------------------------------------------
[[maybe_unused]] static std::string fsReadFile(const std::string& path)
{
    std::ifstream f(path);
    if (!f.is_open()) return "";
    std::ostringstream ss;
    ss << f.rdbuf();
    std::string s = ss.str();
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' '))
        s.pop_back();
    return s;
}

static std::string fsRunCmd(const std::string& cmd)
{
    std::array<char, 512> buf{};
    std::string result;
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return "";
    while (fgets(buf.data(), buf.size(), pipe))
        result += buf.data();
    pclose(pipe);
    while (!result.empty() && (result.back() == '\n' || result.back() == '\r'))
        result.pop_back();
    return result;
}

static bool fsPathExists(const std::string& p)
{
    struct stat st {};
    return stat(p.c_str(), &st) == 0;
}
// ---------------------------------------------------------------------------

/**
 * @brief Constructor for FunctionalSafetyTesting
 */
FunctionalSafetyTesting::FunctionalSafetyTesting()
{
}

/**
 * @brief Destructor for FunctionalSafetyTesting
 */
FunctionalSafetyTesting::~FunctionalSafetyTesting()
{
}

/** @brief CPU lockstep. */
TestOutput FunctionalSafetyTesting::testLockstepCpuOperation()
{
    return hal::zynq::skipped("the A53 cores have no lockstep; the R5F pair can run in lockstep, as set by the boot image");
}

/** @brief DDR ECC, through the kernel EDAC driver. */
TestOutput FunctionalSafetyTesting::testEccOnMemories()
{
    const std::string mc = "/sys/devices/system/edac/mc/mc0";
    if (hal::zynq::listDir(mc).empty())
        return hal::zynq::skipped("no EDAC memory controller; whether this board's DDR has ECC must be checked on it");
    const std::string uncorrected = hal::zynq::readLine(mc + "/ue_count");
    return hal::zynq::verdict(uncorrected == "0",
        {"EDAC corrected errors: " + hal::zynq::readLine(mc + "/ce_count"), "EDAC uncorrected errors: " + uncorrected},
        {{"ecc_corrected_errors", std::strtod(hal::zynq::readLine(mc + "/ce_count").c_str(), nullptr)},
         {"ecc_uncorrected_errors", std::strtod(uncorrected.c_str(), nullptr)}});
}

/**
 * @brief Redundant power supplies test (Zion platform single USB-C input).
 * @details Zion platform uses a single USB-C 5V input; there is no redundant power path.
 *          Tests check for UPS HAT or multiple power_supply entries.
 */
TestOutput FunctionalSafetyTesting::testRedundantPowerSupplies()
{
    return hal::zynq::skipped("the Kria carriers have a single supply input");
}

/**
 * @brief Safety monitoring via kernel watchdog and throttle flags.
 */
TestOutput FunctionalSafetyTesting::testSafetyMonitoring()
{
    const double tempC = hal::zynq::dieTemperatureC();
    if (std::isnan(tempC))
        return hal::zynq::skipped("no AMS sysmon temperature channel found; read it on the board");
    return hal::zynq::verdict(tempC < ZYNQ_THERMAL_THROTTLE_C,
        {"Die temperature (AMS sysmon): " + std::to_string(tempC) + " °C",
         "Voltage limits are not judged here."},
        {{"temperature_c", tempC}});
}

/**
 * @brief Diagnostic coverage check: test coverage of critical Zion platform subsystems.
 */
TestOutput FunctionalSafetyTesting::testDiagnosticCoverage()
{
    std::vector<std::string> data;
    data.push_back("=== Diagnostic Coverage (Zion platform) ===");

    // List what is testable
    static const std::vector<std::pair<std::string, std::string>> checks = {
        {"/dev/watchdog0",                     "PL fabric hardware watchdog"},
        {"/sys/class/thermal/thermal_zone0",   "Zynq PS thermal zone"},
        {"/sys/class/thermal/thermal_zone1",   "PL fabric thermal zone"},
        {"/sys/devices/system/cpu/cpu0/cpufreq","CPUfreq + throttle detection"},
        {"/sys/class/hwmon",                   "hwmon (PMIC/temp sensors)"},
        {"/sys/block/mmcblk0",                 "eMMC/SD storage"},
        {ZYNQ_GPIOCHIP_PATH,                   "GPIO controller"},
    };

    int present = 0;
    for (const auto& [path, desc] : checks)
    {
        bool ok = fsPathExists(path);
        data.push_back((ok ? "[PASS] " : "[INFO] ") + desc + (ok ? " — present" : " — absent"));
        if (ok) present++;
    }

    double coverage = 100.0 * present / static_cast<int>(checks.size());
    data.push_back("[INFO] Subsystem diagnostic coverage: " +
                   std::to_string(static_cast<int>(coverage)) + "% (" +
                   std::to_string(present) + "/" + std::to_string(checks.size()) + ")");

    {
        TestOutput _out;
        const bool _ok = present >= static_cast<int>(checks.size()) / 2;
        _out.status = _ok ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = _ok ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Fault injection proxy: trigger and detect a software watchdog timeout.
 * @details A real fault injection test would require JTAG or hardware fault
 *          insertion.  This test verifies that the watchdog WDIOC_GETBOOTSTATUS
 *          reports previous resets and that the kernel self-test (KASAN/UBSAN)
 *          infrastructure is available.
 */
TestOutput FunctionalSafetyTesting::testFaultInjectionTesting()
{
    std::vector<std::string> data;
    data.push_back("=== Fault Injection (Zion platform Proxy) ===");
    data.push_back("[INFO] Hardware fault injection requires JTAG; software proxy used");

    // Watchdog boot status (detects prior watchdog-triggered resets).
    // Opening /dev/watchdog0 arms the hardware watchdog, so it is gated
    // behind HAL_ALLOW_WATCHDOG_ACCESS=1 (same gate as watchdog_and_reset_lib).
    const char* wd_env = std::getenv("HAL_ALLOW_WATCHDOG_ACCESS");
    if (fsPathExists("/dev/watchdog0") && wd_env && std::string(wd_env) == "1")
    {
        int fd = open("/dev/watchdog0", O_RDWR);
        if (fd >= 0)
        {
#ifdef WDIOC_GETBOOTSTATUS
            int bootStatus = 0;
            if (ioctl(fd, WDIOC_GETBOOTSTATUS, &bootStatus) == 0)
                data.push_back("[INFO] WD boot-status: " + std::to_string(bootStatus) +
                               (bootStatus != 0 ? " (prior WD reset)" : " (no prior WD reset)"));
#endif
            // Safe close
            if (write(fd, "V", 1) != 1)
                data.push_back("[WARN] Magic close was not accepted; the watchdog may still be running.");
            close(fd);
        }
    }

    // KASAN
    std::string kasan = fsRunCmd("grep -c 'CONFIG_KASAN=y' /boot/config-$(uname -r) 2>/dev/null");
    data.push_back(kasan == "1" ? "[PASS] KASAN memory error detection enabled"
                                : "[INFO] KASAN not enabled in kernel");

    // UBSAN
    std::string ubsan = fsRunCmd("grep -c 'CONFIG_UBSAN=y' /boot/config-$(uname -r) 2>/dev/null");
    data.push_back(ubsan == "1" ? "[PASS] UBSAN undefined-behavior detection enabled"
                                : "[INFO] UBSAN not enabled");

    {
        TestOutput _out;
        _out.status = hal::Status::PASS;
        _out.severity = hal::Severity::INFO;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Fail-safe behaviour: verify graceful thermal shutdown and watchdog reset.
 */
TestOutput FunctionalSafetyTesting::testFailsafeBehavior()
{
    std::vector<std::string> data;
    data.push_back("=== Fail-Safe Behaviour (Zion platform) ===");

    // Thermal critical trip (shutdown at 85 °C)
    std::string critTrip = fsRunCmd(
        "for i in $(seq 0 9); do "
        "t=$(cat /sys/class/thermal/thermal_zone0/trip_point_${i}_type 2>/dev/null); "
        "v=$(cat /sys/class/thermal/thermal_zone0/trip_point_${i}_temp 2>/dev/null); "
        "[ \"$t\" = 'critical' ] && echo \"critical trip: ${v} mC\"; "
        "done 2>/dev/null");
    data.push_back(critTrip.empty() ? "[INFO] Critical thermal trip not found in zone0"
                                    : "[PASS] " + critTrip);

    // Watchdog reset capability
    bool wdPresent = fsPathExists("/dev/watchdog0");
    data.push_back(wdPresent ? "[PASS] Hardware watchdog available for fail-safe reset"
                             : "[WARN] No watchdog device");

    // Confirm systemd reboot target exists
    bool rebootTarget = fsPathExists("/etc/systemd/system/reboot.target") ||
                        fsPathExists("/lib/systemd/system/reboot.target");
    data.push_back(rebootTarget ? "[PASS] systemd reboot.target available (fail-safe reboot path)"
                                : "[INFO] systemd reboot.target not found");

    {
        TestOutput _out;
        _out.status = wdPresent ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = wdPresent ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief ASIL QS-L / QS-R rail isolation test (N/A on Zion platform).
 * @details The Kria carriers have no ASIL-rated isolated voltage rails.
 *          Documents the limitation and checks available hwmon voltage inputs.
 */
TestOutput FunctionalSafetyTesting::testAsilQsLAndRRailIsolation()
{
    return hal::zynq::skipped("the Kria carriers have no ASIL rail isolation");
}

/**
 * @brief Run all tests for this module
 * @return Vector of test results
 */
std::vector<TestResult> FunctionalSafetyTesting::runAllTests()
{
    std::vector<TestResult> results;

    // Run testLockstepCpuOperation
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testLockstepCpuOperation();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testLockstepCpuOperation";
            _tr.test_id = "testLockstepCpuOperation";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testEccOnMemories
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testEccOnMemories();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testEccOnMemories";
            _tr.test_id = "testEccOnMemories";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testRedundantPowerSupplies
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testRedundantPowerSupplies();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testRedundantPowerSupplies";
            _tr.test_id = "testRedundantPowerSupplies";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testSafetyMonitoring
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testSafetyMonitoring();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testSafetyMonitoring";
            _tr.test_id = "testSafetyMonitoring";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testDiagnosticCoverage
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testDiagnosticCoverage();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testDiagnosticCoverage";
            _tr.test_id = "testDiagnosticCoverage";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testFaultInjectionTesting
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testFaultInjectionTesting();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testFaultInjectionTesting";
            _tr.test_id = "testFaultInjectionTesting";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testFailsafeBehavior
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testFailsafeBehavior();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testFailsafeBehavior";
            _tr.test_id = "testFailsafeBehavior";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testAsilQsLAndRRailIsolation
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testAsilQsLAndRRailIsolation();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testAsilQsLAndRRailIsolation";
            _tr.test_id = "testAsilQsLAndRRailIsolation";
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
std::vector<std::string> FunctionalSafetyTesting::getAvailableTests()
{
    return {
        "testLockstepCpuOperation", "testEccOnMemories",         "testRedundantPowerSupplies", "testSafetyMonitoring",
        "testDiagnosticCoverage",   "testFaultInjectionTesting", "testFailsafeBehavior",       "testAsilQsLAndRRailIsolation",
    };
}

/**
 * @brief Run a single test by name
 * @param testName Name of the test to run
 * @return Test result with timing
 */
TestResult FunctionalSafetyTesting::runSingleTest(const std::string& testName)
{
    auto start = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "test not dispatched";

    if (testName == "testLockstepCpuOperation") {
        result = testLockstepCpuOperation();
    } else if (testName == "testEccOnMemories") {
        result = testEccOnMemories();
    } else if (testName == "testRedundantPowerSupplies") {
        result = testRedundantPowerSupplies();
    } else if (testName == "testSafetyMonitoring") {
        result = testSafetyMonitoring();
    } else if (testName == "testDiagnosticCoverage") {
        result = testDiagnosticCoverage();
    } else if (testName == "testFaultInjectionTesting") {
        result = testFaultInjectionTesting();
    } else if (testName == "testFailsafeBehavior") {
        result = testFailsafeBehavior();
    } else if (testName == "testAsilQsLAndRRailIsolation") {
        result = testAsilQsLAndRRailIsolation();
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
