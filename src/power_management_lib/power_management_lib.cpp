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
    return hal::zynq::skipped("no power state is changed or measured; that would disturb the running board");
}

// ---------------------------------------------------------------------------
// 2. testPoweroptimizedModes
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testPoweroptimizedModes()
{
    return hal::zynq::skipped("no power state is changed or measured; that would disturb the running board");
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
    return hal::zynq::skipped("no power state is changed or measured; that would disturb the running board");
}

// ---------------------------------------------------------------------------
// 5. testPowerStateTransitions
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testPowerStateTransitions()
{
    return hal::zynq::skipped("no power state is changed or measured; that would disturb the running board");
}

// ---------------------------------------------------------------------------
// 6. testWakeupSources
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testWakeupSources()
{
    return hal::zynq::skipped("no power state is changed or measured; that would disturb the running board");
}

// ---------------------------------------------------------------------------
// 7. testPowerButtonFunctionality
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testPowerButtonFunctionality()
{
    return hal::zynq::skipped("needs hands or instruments on the board");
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
    return hal::zynq::skipped("needs hands or instruments on the board");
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
    return hal::zynq::skipped("needs hands or instruments on the board");
}

// ---------------------------------------------------------------------------
// 22. testUpsFunctionality
// ---------------------------------------------------------------------------
TestOutput PowerManagementTesting::testUpsFunctionality()
{
    return hal::zynq::skipped("needs hands or instruments on the board");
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
