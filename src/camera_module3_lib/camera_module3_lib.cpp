/**
 * @file camera_module3_lib.cpp
 * @brief CameraModule3Testing on the Zynq UltraScale+ MPSoC
 * @author sandesh ghimire
 * @copyright (C) SOCCENTRIC LLC
 *
 * Capture on Zynq UltraScale+ goes through a CSI-2 receiver in the PL, so only
 * the sensor can be looked up until that design exists.
 */

#include "camera_module3_lib.h"
#include "platform/zynq_board.h"

#include <chrono>
#include <string>
#include <vector>

CameraModule3Testing::CameraModule3Testing()
{
}

CameraModule3Testing::~CameraModule3Testing()
{
}

TestOutput CameraModule3Testing::testCameraDetection()
{
    for (const auto& node : hal::zynq::listDir("/sys/class/video4linux")) {
        const std::string name = hal::zynq::readLine("/sys/class/video4linux/" + node + "/name");
        if (name.find("imx708") != std::string::npos)
            return hal::zynq::verdict(true, {"IMX708 found: " + node + " (" + name + ")"});
    }
    return hal::zynq::skipped("no IMX708 in V4L2; it needs an IMX708 driver and a PL capture pipeline on the board");
}

TestOutput CameraModule3Testing::testSensorResolution()
{
    return hal::zynq::skipped("not measured: needs an IMX708 driver and a PL capture pipeline on the board");
}

TestOutput CameraModule3Testing::testAutofocus()
{
    return hal::zynq::skipped("not measured: needs an IMX708 driver and a PL capture pipeline on the board");
}

TestOutput CameraModule3Testing::testHdrMode()
{
    return hal::zynq::skipped("not measured: needs an IMX708 driver and a PL capture pipeline on the board");
}

TestOutput CameraModule3Testing::testStillCapture()
{
    return hal::zynq::skipped("not measured: needs an IMX708 driver and a PL capture pipeline on the board");
}

TestOutput CameraModule3Testing::testMipiCsiInterface()
{
    return hal::zynq::skipped("not measured: needs an IMX708 driver and a PL capture pipeline on the board");
}

TestOutput CameraModule3Testing::testPixelFormats()
{
    return hal::zynq::skipped("not measured: needs an IMX708 driver and a PL capture pipeline on the board");
}

TestOutput CameraModule3Testing::testVideoStreaming()
{
    return hal::zynq::skipped("not measured: needs an IMX708 driver and a PL capture pipeline on the board");
}

std::vector<TestResult> CameraModule3Testing::runAllTests()
{
    std::vector<TestResult> results;
    auto run = [&](const std::string& name, TestOutput (CameraModule3Testing::*fn)()) {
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
    run("testCameraDetection",   &CameraModule3Testing::testCameraDetection);
    run("testSensorResolution",  &CameraModule3Testing::testSensorResolution);
    run("testAutofocus",         &CameraModule3Testing::testAutofocus);
    run("testHdrMode",           &CameraModule3Testing::testHdrMode);
    run("testStillCapture",      &CameraModule3Testing::testStillCapture);
    run("testMipiCsiInterface",  &CameraModule3Testing::testMipiCsiInterface);
    run("testPixelFormats",      &CameraModule3Testing::testPixelFormats);
    run("testVideoStreaming",     &CameraModule3Testing::testVideoStreaming);
    return results;
}

std::vector<std::string> CameraModule3Testing::getAvailableTests()
{
    return {
        "testCameraDetection",
        "testSensorResolution",
        "testAutofocus",
        "testHdrMode",
        "testStillCapture",
        "testMipiCsiInterface",
        "testPixelFormats",
        "testVideoStreaming",
    };
}

TestResult CameraModule3Testing::runSingleTest(const std::string& testName)
{
    auto start = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "test not dispatched";

    if      (testName == "testCameraDetection")   result = testCameraDetection();
    else if (testName == "testSensorResolution")   result = testSensorResolution();
    else if (testName == "testAutofocus")          result = testAutofocus();
    else if (testName == "testHdrMode")            result = testHdrMode();
    else if (testName == "testStillCapture")       result = testStillCapture();
    else if (testName == "testMipiCsiInterface")   result = testMipiCsiInterface();
    else if (testName == "testPixelFormats")       result = testPixelFormats();
    else if (testName == "testVideoStreaming")      result = testVideoStreaming();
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
