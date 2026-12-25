/**
 * @file display_interfaces.cpp
 * @brief Implementation file for DisplayInterfaces class — Zynq UltraScale+ MPSoC
 *        Zion platform has 2x micro-HDMI ports (HDMI0/HDMI1), no DisplayPort.
 *        Supports 4K@60Hz on HDMI0, 4K@60Hz on HDMI1 simultaneously.
 * @author sandesh ghimire
 * @copyright (C) SOCCENTRIC LLC */

#include "display_interfaces.h"
#include "platform/zynq_board.h"
#include "../platform_zynq.h"

#include <cstdio>
#include <dirent.h>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

// ---------------------------------------------------------------------------
// Constructor / Destructor
// ---------------------------------------------------------------------------
DisplayInterfaces::DisplayInterfaces()
{
}

DisplayInterfaces::~DisplayInterfaces()
{
}

// ---------------------------------------------------------------------------
// 1. testDisplayPortOutput
//    Zion platform does NOT have native DisplayPort — only micro-HDMI.
// ---------------------------------------------------------------------------
TestOutput DisplayInterfaces::testDisplayPortOutput()
{
    std::vector<std::string> data;
    data.push_back("DisplayPort output (DRM connectors)");

    int connected = 0;
    const std::string drm = hal::zynq::sysRoot() + "/class/drm";
    for (const auto& name : hal::zynq::listDir(drm)) {
        if (name.find("-DP") == std::string::npos)
            continue;
        const std::string status = hal::zynq::readLine(drm + "/" + name + "/status");
        data.push_back(name + ": " + status);
        if (status == "connected")
            ++connected;
    }
    return hal::zynq::measured(connected >= 1, "no display is connected to a DisplayPort connector", data);
}

// ---------------------------------------------------------------------------
// 2. testHdmiOutput
//    Check micro-HDMI 0 and 1 via DRM sysfs.
// ---------------------------------------------------------------------------
TestOutput DisplayInterfaces::testHdmiOutput()
{
    std::vector<std::string> data;
    data.push_back("HDMI output (DRM connectors)");

    int connected = 0;
    const std::string drm = hal::zynq::sysRoot() + "/class/drm";
    for (const auto& name : hal::zynq::listDir(drm)) {
        if (name.find("-HDMI") == std::string::npos)
            continue;
        const std::string status = hal::zynq::readLine(drm + "/" + name + "/status");
        data.push_back(name + ": " + status);
        if (status == "connected")
            ++connected;
    }
    return hal::zynq::measured(connected >= 1, "no display is connected to an HDMI connector", data);
}

// ---------------------------------------------------------------------------
// 3. testMultiDisplaySupport
// ---------------------------------------------------------------------------
TestOutput DisplayInterfaces::testMultiDisplaySupport()
{
    std::vector<std::string> data;
    data.push_back("Displays connected at once (DRM connectors)");

    int connected = 0;
    const std::string drm = hal::zynq::sysRoot() + "/class/drm";
    for (const auto& name : hal::zynq::listDir(drm)) {
        if (name.find("-") == std::string::npos)
            continue;
        const std::string status = hal::zynq::readLine(drm + "/" + name + "/status");
        data.push_back(name + ": " + status);
        if (status == "connected")
            ++connected;
    }
    return hal::zynq::measured(connected >= 2, "fewer than two displays are connected", data);
}

// ---------------------------------------------------------------------------
// 4. testVariousResolutions
// ---------------------------------------------------------------------------
TestOutput DisplayInterfaces::testVariousResolutions()
{
    std::vector<std::string> data;
    for (const auto& connector : hal::zynq::listDir("/sys/class/drm")) {
        std::ifstream modes("/sys/class/drm/" + connector + "/modes");
        for (std::string mode; std::getline(modes, mode);)
            data.push_back(connector + ": " + mode);
    }
    if (data.empty())
        return hal::zynq::skipped("no display modes; connect a display to the board");
    return hal::zynq::verdict(true, data);
}

// ---------------------------------------------------------------------------
// 5. testVariousRefreshRates
// ---------------------------------------------------------------------------
TestOutput DisplayInterfaces::testVariousRefreshRates()
{
    return hal::zynq::skipped("sysfs does not list refresh rates; read them with modetest on the board");
}

// ---------------------------------------------------------------------------
// 6. testHdrSupport
// ---------------------------------------------------------------------------
TestOutput DisplayInterfaces::testHdrSupport()
{
    return hal::zynq::skipped("HDR depends on the display pipeline in the PL and the attached display");
}

// ---------------------------------------------------------------------------
// 7. testDisplayHotPlugDetection
// ---------------------------------------------------------------------------
TestOutput DisplayInterfaces::testDisplayHotPlugDetection()
{
    return hal::zynq::skipped("hot-plug needs a cable plugged and unplugged during the test");
}

/**
 * @brief Run all tests for this module
 * @return Vector of test results
 */
std::vector<TestResult> DisplayInterfaces::runAllTests()
{
    std::vector<TestResult> results;

    // Run testDisplayPortOutput
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testDisplayPortOutput();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testDisplayPortOutput";
            _tr.test_id = "testDisplayPortOutput";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testHdmiOutput
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testHdmiOutput();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testHdmiOutput";
            _tr.test_id = "testHdmiOutput";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testMultiDisplaySupport
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testMultiDisplaySupport();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testMultiDisplaySupport";
            _tr.test_id = "testMultiDisplaySupport";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testVariousResolutions
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testVariousResolutions();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testVariousResolutions";
            _tr.test_id = "testVariousResolutions";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testVariousRefreshRates
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testVariousRefreshRates();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testVariousRefreshRates";
            _tr.test_id = "testVariousRefreshRates";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testHdrSupport
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testHdrSupport();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testHdrSupport";
            _tr.test_id = "testHdrSupport";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testDisplayHotPlugDetection
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testDisplayHotPlugDetection();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testDisplayHotPlugDetection";
            _tr.test_id = "testDisplayHotPlugDetection";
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
std::vector<std::string> DisplayInterfaces::getAvailableTests()
{
    return {
        "testDisplayPortOutput",   "testHdmiOutput", "testMultiDisplaySupport",     "testVariousResolutions",
        "testVariousRefreshRates", "testHdrSupport", "testDisplayHotPlugDetection",
    };
}

/**
 * @brief Run a single test by name
 * @param testName Name of the test to run
 * @return Test result with timing
 */
TestResult DisplayInterfaces::runSingleTest(const std::string& testName)
{
    auto start = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "test not dispatched";

    if (testName == "testDisplayPortOutput") {
        result = testDisplayPortOutput();
    } else if (testName == "testHdmiOutput") {
        result = testHdmiOutput();
    } else if (testName == "testMultiDisplaySupport") {
        result = testMultiDisplaySupport();
    } else if (testName == "testVariousResolutions") {
        result = testVariousResolutions();
    } else if (testName == "testVariousRefreshRates") {
        result = testVariousRefreshRates();
    } else if (testName == "testHdrSupport") {
        result = testHdrSupport();
    } else if (testName == "testDisplayHotPlugDetection") {
        result = testDisplayHotPlugDetection();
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
