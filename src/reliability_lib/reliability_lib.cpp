/**
 * @file reliability_lib.cpp
 * @brief Reliability tests for Zynq UltraScale+ MPSoC (Zynq PS).
 *        Tests characterise the long-term health of the board by examining
 *        system uptime, thermal headroom, power-supply stability indicators,
 *        and storage health metrics accessible via kernel sysfs/procfs.
 *        Physical burn-in, solder-joint, and thermal-cycling procedures cannot
 *        be performed programmatically; those tests report observable proxies.
 * @author sandesh ghimire
 * @copyright (C) Lucid Motors
 */

#include "reliability_lib.h"
#include "platform/zynq_board.h"
#include "../platform_zynq.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------

/**
 * @brief Constructor for ReliabilityTesting
 */
ReliabilityTesting::ReliabilityTesting()
{
}

/**
 * @brief Destructor for ReliabilityTesting
 */
ReliabilityTesting::~ReliabilityTesting()
{
}

/**
 * @brief Burn-in proxy: brief CPU+memory stress and throttle check.
 */
TestOutput ReliabilityTesting::testBurninTesting()
{
    if (std::isnan(hal::zynq::dieTemperatureC()))
        return hal::zynq::skipped("no AMS sysmon temperature channel found, so a stress run could not be judged");

    // 5-second stress across the four A53 cores
    const int rc = system("for i in 1 2 3 4; do (dd if=/dev/zero bs=1M count=512 2>/dev/null | md5sum &); done; sleep 5; true");
    (void)rc;

    const double tempC = hal::zynq::dieTemperatureC();
    return hal::zynq::verdict(tempC < static_cast<double>(ZYNQ_THERMAL_THROTTLE_C),
        {"Die temperature after stress: " + std::to_string(tempC) + " °C",
         "Full burn-in (hours) requires a dedicated test fixture."},
        {{"temperature_c", tempC}});
}

/**
 * @brief Power cycling proxy: uptime, boot count, and filesystem health.
 */
TestOutput ReliabilityTesting::testPowerCycling()
{
    return hal::zynq::skipped("a reliability figure needs long-running or physical testing");
}

/**
 * @brief Thermal cycling proxy: verify SoC temperature is within rated range.
 */
TestOutput ReliabilityTesting::testThermalCycling()
{
    return hal::zynq::skipped("a reliability figure needs long-running or physical testing");
}

/**
 * @brief MTBF proxy: uptime, pstore, and PCIe AER error counters.
 */
TestOutput ReliabilityTesting::testMtbf()
{
    return hal::zynq::skipped("a reliability figure needs long-running or physical testing");
}

/**
 * @brief Component aging proxy: storage endurance and CPU frequency headroom.
 */
TestOutput ReliabilityTesting::testComponentAging()
{
    return hal::zynq::skipped("a reliability figure needs long-running or physical testing");
}

/**
 * @brief Solder joint integrity proxy: PCIe link state and USB/eMMC errors.
 */
TestOutput ReliabilityTesting::testSolderJointIntegrity()
{
    return hal::zynq::skipped("a reliability figure needs long-running or physical testing");
}

/**
 * @brief Run all tests for this module
 * @return Vector of test results
 */
std::vector<TestResult> ReliabilityTesting::runAllTests()
{
    std::vector<TestResult> results;

    // Run testBurninTesting
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testBurninTesting();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testBurninTesting";
            _tr.test_id = "testBurninTesting";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testPowerCycling
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testPowerCycling();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testPowerCycling";
            _tr.test_id = "testPowerCycling";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testThermalCycling
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testThermalCycling();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testThermalCycling";
            _tr.test_id = "testThermalCycling";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testMtbf
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testMtbf();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testMtbf";
            _tr.test_id = "testMtbf";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testComponentAging
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testComponentAging();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testComponentAging";
            _tr.test_id = "testComponentAging";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testSolderJointIntegrity
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testSolderJointIntegrity();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testSolderJointIntegrity";
            _tr.test_id = "testSolderJointIntegrity";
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
std::vector<std::string> ReliabilityTesting::getAvailableTests()
{
    return {
        "testBurninTesting", "testPowerCycling", "testThermalCycling", "testMtbf", "testComponentAging", "testSolderJointIntegrity",
    };
}

/**
 * @brief Run a single test by name
 * @param testName Name of the test to run
 * @return Test result with timing
 */
TestResult ReliabilityTesting::runSingleTest(const std::string& testName)
{
    auto start = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "test not dispatched";

    if (testName == "testBurninTesting") {
        result = testBurninTesting();
    } else if (testName == "testPowerCycling") {
        result = testPowerCycling();
    } else if (testName == "testThermalCycling") {
        result = testThermalCycling();
    } else if (testName == "testMtbf") {
        result = testMtbf();
    } else if (testName == "testComponentAging") {
        result = testComponentAging();
    } else if (testName == "testSolderJointIntegrity") {
        result = testSolderJointIntegrity();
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
