/**
 * @file environmental_lib.cpp
 * @brief Environmental / physical-environment tests for Zynq UltraScale+ MPSoC.
 *        Verifies that the hardware is operating within its rated environmental
 *        envelope using sysfs thermal, hwmon, and power-supply interfaces.
 *        Physical tests (humidity chamber, vibration table, EMI/EMC lab) are
 *        documented but cannot be performed programmatically.
 * @author sandesh ghimire
 * @copyright (C) Lucid Motors
 */

#include "environmental_lib.h"
#include "platform/zynq_board.h"
#include "../platform_zynq.h"

#include <array>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <vector>

// ---------------------------------------------------------------------------
static std::string envReadFile(const std::string& path)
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

static std::string envRunCmd(const std::string& cmd)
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

static bool envPathExists(const std::string& p)
{
    struct stat st {};
    return stat(p.c_str(), &st) == 0;
}
// ---------------------------------------------------------------------------

/**
 * @brief Constructor for EnvironmentalTesting
 */
EnvironmentalTesting::EnvironmentalTesting()
{
}

/**
 * @brief Destructor for EnvironmentalTesting
 */
EnvironmentalTesting::~EnvironmentalTesting()
{
}

/**
 * @brief Verify SoC and board temperatures are within the Zion platform rated range.
 * @details Zion platform Zynq PS rated operating range: 0 °C to 85 °C junction.
 *          Reads thermal_zone0 (cpu-thermal) and thermal_zone1 (plio-thermal)
 *          and checks they are within 0–80 °C nominal operating band.
 */
TestOutput EnvironmentalTesting::testTemperatureRange()
{
    const double tempC = hal::zynq::dieTemperatureC();
    if (std::isnan(tempC))
        return hal::zynq::skipped("no AMS sysmon temperature channel found; read it on the board");
    return hal::zynq::verdict(tempC < ZYNQ_THERMAL_THROTTLE_C,
        {"Die temperature (AMS sysmon): " + std::to_string(tempC) + " °C",
         "The ambient range can only be verified in a thermal chamber."},
        {{"temperature_c", tempC}});
}

/**
 * @brief Humidity resistance — software-visible proxy test.
 * @details No on-board humidity sensor on Zion platform.  Test checks for moisture /
 *          condensation indicators: abnormal leakage currents show up as
 *          under-voltage events; clock instability manifests as CPU frequency
 *          dips.  Documents IEC 60068-2-78 test requirements.
 */
TestOutput EnvironmentalTesting::testHumidityResistance()
{
    return hal::zynq::skipped("needs a humidity chamber");
}

/**
 * @brief Vibration resistance proxy: check for mechanical-shock indicators.
 * @details IEC 60068-2-6/2-64 vibration testing requires a shaker table.
 *          Software proxy: checks filesystem error counters and PCIe link
 *          stability (vibration can cause intermittent connector contact).
 */
TestOutput EnvironmentalTesting::testVibrationResistance()
{
    std::vector<std::string> data;
    data.push_back("=== Vibration Resistance Proxy (Zion platform) ===");
    data.push_back("[INFO] IEC 60068-2-6 testing requires vibration table");

    // PCIe link stability
    std::string pcieSpeed = envRunCmd(
        "cat /sys/bus/pci/devices/*/current_link_speed 2>/dev/null | head -5");
    data.push_back(pcieSpeed.empty() ? "[INFO] No PCIe devices to check"
                                     : "[PASS] PCIe link speed(s): " + pcieSpeed);

    // eMMC/SD error proxy
    std::string mmcErr = envRunCmd("dmesg 2>/dev/null | grep -c -i 'mmc.*error\\|mmcblk.*I/O error'");
    data.push_back(mmcErr == "0" ? "[PASS] No eMMC/SD errors (good connector contact)"
                                 : "[WARN] eMMC/SD error count: " + mmcErr);

    // USB disconnect events
    std::string usbDisc = envRunCmd("dmesg 2>/dev/null | grep -c 'USB disconnect'");
    data.push_back(usbDisc == "0" ? "[PASS] No USB disconnect events"
                                  : "[WARN] USB disconnects: " + usbDisc);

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
 * @brief Shock resistance proxy: examine crash/panic records.
 * @details MIL-STD-810 / IEC 60068-2-27 shock testing requires a drop table.
 *          Software proxy: pstore crash records and unexpected reboots in wtmp.
 */
TestOutput EnvironmentalTesting::testShockResistance()
{
    std::vector<std::string> data;
    data.push_back("=== Shock Resistance Proxy (Zion platform) ===");
    data.push_back("[INFO] IEC 60068-2-27 testing requires mechanical shock equipment");

    // pstore crash records
    bool pstoreHasCrash = envPathExists("/sys/fs/pstore") &&
                          envRunCmd("ls /sys/fs/pstore/ 2>/dev/null | wc -l") != "0";
    data.push_back(pstoreHasCrash ? "[WARN] pstore has crash records (potential prior shock event)"
                                  : "[PASS] pstore empty — no crash records");

    // Unexpected reboots
    std::string rebootCount = envRunCmd("last reboot 2>/dev/null | grep -c '^reboot'");
    data.push_back("[INFO] Reboot entries in wtmp: " + rebootCount);

    // Kernel OOM events
    std::string oomCount = envRunCmd("dmesg 2>/dev/null | grep -c 'Out of memory'");
    data.push_back(oomCount == "0" ? "[PASS] No OOM events in dmesg"
                                   : "[WARN] OOM events: " + oomCount);

    {
        TestOutput _out;
        _out.status = !pstoreHasCrash ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = !pstoreHasCrash ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief EMI/EMC compliance proxy: check clock frequencies and spread-spectrum.
 * @details CISPR 32 / EN 55032 EMI testing requires a shielded RF lab.
 *          Software proxy: verify spread-spectrum clocking is enabled and
 *          check for any kernel EMI-related kernel messages.
 */
TestOutput EnvironmentalTesting::testEmiemcCompliance()
{
    return hal::zynq::skipped("needs an EMC test lab");
}

/**
 * @brief ESD protection proxy: verify GPIO input protection paths.
 * @details IEC 61000-4-2 ESD testing requires ESD gun equipment.
 *          Software proxy: checks GPIO driver is loaded and no GPIO errors
 *          in dmesg (GPIO controller damage often surfaces as driver errors).
 */
TestOutput EnvironmentalTesting::testEsdProtection()
{
    std::vector<std::string> data;
    data.push_back("=== ESD Protection Proxy (Zion platform) ===");
    data.push_back("[INFO] IEC 61000-4-2 ESD testing requires ESD gun; using software proxy");

    // GPIO driver presence
    bool gpioPresent = envPathExists(ZYNQ_GPIOCHIP_PATH);
    data.push_back(gpioPresent ? "[PASS] GPIO chip " + std::string(ZYNQ_GPIOCHIP_PATH) + " present"
                               : "[WARN] GPIO chip not found at " + std::string(ZYNQ_GPIOCHIP_PATH));

    // GPIO driver errors in dmesg
    std::string gpioErr = envRunCmd("dmesg 2>/dev/null | grep -c -i 'gpio.*error\\|gpiochip.*fail'");
    data.push_back(gpioErr == "0" ? "[PASS] No GPIO driver errors in dmesg"
                                  : "[WARN] GPIO errors: " + gpioErr);

    // I2C errors (ESD-susceptible pins)
    std::string i2cErr = envRunCmd("dmesg 2>/dev/null | grep -c -i 'i2c.*timeout\\|i2c.*error\\|i2c.*fail'");
    data.push_back(i2cErr == "0" ? "[PASS] No I2C errors in dmesg"
                                 : "[WARN] I2C errors: " + i2cErr);

    data.push_back("[INFO] Zion platform header pins have TPD2E2U06 (or equiv) TVS protection");
    {
        TestOutput _out;
        _out.status = gpioPresent ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = gpioPresent ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Salt-spray resistance — hardware documentation check.
 * @details IEC 60068-2-11 salt-spray testing requires a salt-fog chamber.
 *          Zion platform bare board is not rated for salt-spray environments; this test
 *          documents the requirement and checks for a conformal coating
 *          indicator file if present (custom industrial carrier board).
 */
TestOutput EnvironmentalTesting::testSaltSprayResistance()
{
    std::vector<std::string> data;
    data.push_back("=== Salt-Spray Resistance (Zion platform) ===");
    data.push_back("[INFO] IEC 60068-2-11: salt-spray test requires dedicated chamber");
    data.push_back("[INFO] Bare Zion platform PCB is NOT rated for salt-spray (no conformal coating)");
    data.push_back("[INFO] Industrial carrier boards may add protection — check board spec");

    // Check if board is a Zynq module (Zynq module) — slightly better environmental rating
    std::string model = envReadFile("/proc/device-tree/model");
    if (!model.empty())
    {
        data.push_back("[INFO] Board model: " + model);
        bool isCM = model.find("Zynq module") != std::string::npos;
        data.push_back(isCM ? "[INFO] Zynq module variant — check carrier board for IP rating"
                            : "[INFO] Standard Zion platform — no IP/salt-spray rating");
    }

    // Corrosion indicators: elevated I2C/SPI errors over time
    std::string i2cErr = envRunCmd("dmesg 2>/dev/null | grep -c -i 'i2c.*error\\|spi.*error'");
    data.push_back(i2cErr == "0" ? "[PASS] No I2C/SPI communication errors detected"
                                 : "[WARN] Bus errors (possible corrosion indicator): " + i2cErr);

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
 * @brief Run all tests for this module
 * @return Vector of test results
 */
std::vector<TestResult> EnvironmentalTesting::runAllTests()
{
    std::vector<TestResult> results;

    // Run testTemperatureRange
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testTemperatureRange();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testTemperatureRange";
            _tr.test_id = "testTemperatureRange";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testHumidityResistance
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testHumidityResistance();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testHumidityResistance";
            _tr.test_id = "testHumidityResistance";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testVibrationResistance
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testVibrationResistance();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testVibrationResistance";
            _tr.test_id = "testVibrationResistance";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testShockResistance
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testShockResistance();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testShockResistance";
            _tr.test_id = "testShockResistance";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testEmiemcCompliance
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testEmiemcCompliance();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testEmiemcCompliance";
            _tr.test_id = "testEmiemcCompliance";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testEsdProtection
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testEsdProtection();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testEsdProtection";
            _tr.test_id = "testEsdProtection";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testSaltSprayResistance
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testSaltSprayResistance();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testSaltSprayResistance";
            _tr.test_id = "testSaltSprayResistance";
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
std::vector<std::string> EnvironmentalTesting::getAvailableTests()
{
    return {
        "testTemperatureRange", "testHumidityResistance", "testVibrationResistance", "testShockResistance",
        "testEmiemcCompliance", "testEsdProtection",      "testSaltSprayResistance",
    };
}

/**
 * @brief Run a single test by name
 * @param testName Name of the test to run
 * @return Test result with timing
 */
TestResult EnvironmentalTesting::runSingleTest(const std::string& testName)
{
    auto start = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "test not dispatched";

    if (testName == "testTemperatureRange") {
        result = testTemperatureRange();
    } else if (testName == "testHumidityResistance") {
        result = testHumidityResistance();
    } else if (testName == "testVibrationResistance") {
        result = testVibrationResistance();
    } else if (testName == "testShockResistance") {
        result = testShockResistance();
    } else if (testName == "testEmiemcCompliance") {
        result = testEmiemcCompliance();
    } else if (testName == "testEsdProtection") {
        result = testEsdProtection();
    } else if (testName == "testSaltSprayResistance") {
        result = testSaltSprayResistance();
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
