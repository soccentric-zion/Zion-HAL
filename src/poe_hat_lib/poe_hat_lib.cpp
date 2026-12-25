/**
 * @file poe_hat_lib.cpp
 * @brief PoeHatTesting on the Zynq UltraScale+ MPSoC
 * @author sandesh ghimire
 * @copyright (C) SOCCENTRIC LLC
 *
 * Test names are kept; none of them applies to the Kria starter carriers.
 */

#include "poe_hat_lib.h"
#include "platform/zynq_board.h"

#include <chrono>
#include <string>
#include <vector>

PoeHatTesting::PoeHatTesting()
{
}

PoeHatTesting::~PoeHatTesting()
{
}

TestOutput PoeHatTesting::testPoeHatDetection()
{
    return hal::zynq::skipped("the Kria KV260 and KR260 carriers have no PoE HAT or PoE controller");
}

TestOutput PoeHatTesting::testPoePowerNegotiation()
{
    return hal::zynq::skipped("the Kria KV260 and KR260 carriers have no PoE HAT or PoE controller");
}

TestOutput PoeHatTesting::testPowerMonitoring()
{
    return hal::zynq::skipped("the Kria KV260 and KR260 carriers have no PoE HAT or PoE controller");
}

TestOutput PoeHatTesting::testFanControl()
{
    return hal::zynq::skipped("the Kria KV260 and KR260 carriers have no PoE HAT or PoE controller");
}

TestOutput PoeHatTesting::testFanSpeed()
{
    return hal::zynq::skipped("the Kria KV260 and KR260 carriers have no PoE HAT or PoE controller");
}

TestOutput PoeHatTesting::testThermalProtection()
{
    return hal::zynq::skipped("the Kria KV260 and KR260 carriers have no PoE HAT or PoE controller");
}

TestOutput PoeHatTesting::testVoltageRegulator()
{
    return hal::zynq::skipped("the Kria KV260 and KR260 carriers have no PoE HAT or PoE controller");
}

TestOutput PoeHatTesting::testPowerDelivery()
{
    return hal::zynq::skipped("the Kria KV260 and KR260 carriers have no PoE HAT or PoE controller");
}

std::vector<TestResult> PoeHatTesting::runAllTests()
{
    std::vector<TestResult> results;
    auto run = [&](const std::string& name, TestOutput (PoeHatTesting::*fn)()) {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput out = (this->*fn)();
        auto end = std::chrono::high_resolution_clock::now();
        {
            TestResult _tr;
            _tr.name = name;
            _tr.test_id = name;
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start);
            _tr.output = out;
            results.push_back(_tr);
        }
    };
    run("testPoeHatDetection",     &PoeHatTesting::testPoeHatDetection);
    run("testPoePowerNegotiation", &PoeHatTesting::testPoePowerNegotiation);
    run("testPowerMonitoring",     &PoeHatTesting::testPowerMonitoring);
    run("testFanControl",          &PoeHatTesting::testFanControl);
    run("testFanSpeed",            &PoeHatTesting::testFanSpeed);
    run("testThermalProtection",   &PoeHatTesting::testThermalProtection);
    run("testVoltageRegulator",    &PoeHatTesting::testVoltageRegulator);
    run("testPowerDelivery",       &PoeHatTesting::testPowerDelivery);
    return results;
}

std::vector<std::string> PoeHatTesting::getAvailableTests()
{
    return {
        "testPoeHatDetection",
        "testPoePowerNegotiation",
        "testPowerMonitoring",
        "testFanControl",
        "testFanSpeed",
        "testThermalProtection",
        "testVoltageRegulator",
        "testPowerDelivery",
    };
}

TestResult PoeHatTesting::runSingleTest(const std::string& testName)
{
    auto start = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "test not dispatched";

    if      (testName == "testPoeHatDetection")     result = testPoeHatDetection();
    else if (testName == "testPoePowerNegotiation") result = testPoePowerNegotiation();
    else if (testName == "testPowerMonitoring")     result = testPowerMonitoring();
    else if (testName == "testFanControl")          result = testFanControl();
    else if (testName == "testFanSpeed")            result = testFanSpeed();
    else if (testName == "testThermalProtection")   result = testThermalProtection();
    else if (testName == "testVoltageRegulator")    result = testVoltageRegulator();
    else if (testName == "testPowerDelivery")       result = testPowerDelivery();
    else {
        auto end = std::chrono::high_resolution_clock::now();
        {
            TestResult _tr;
            _tr.name = testName + " (UNKNOWN)";
            _tr.test_id = testName;
            _tr.output.status = hal::Status::ERROR;
            _tr.output.severity = hal::Severity::ERROR;
            _tr.output.error_message = "Unknown test name: " + testName;
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start);
            return _tr;
        }
    }

    auto end = std::chrono::high_resolution_clock::now();
    {
        TestResult _tr;
        _tr.name = testName;
        _tr.test_id = testName;
        _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start);
        _tr.output = result;
        return _tr;
    }
}
