/**
 * @file gpu_lib.cpp
 * @brief GpuTesting for the Arm Mali-400 MP2 of the Zynq UltraScale+ MPSoC
 * @author sandesh ghimire
 * @copyright (C) SOCCENTRIC LLC
 *
 * Mali-400 is an OpenGL ES 1.1 / 2.0 rasteriser. It has no compute API, no
 * tensor hardware and no user-visible caches, so most checks report SKIPPED.
 * Test names are kept: they are part of the module's public interface.
 */

#include "gpu_lib.h"
#include "../platform_zynq.h"
#include "platform/zynq_board.h"

#include <chrono>
#include <cmath>
#include <string>
#include <unistd.h>
#include <vector>

GpuTesting::GpuTesting()
{
}

GpuTesting::~GpuTesting()
{
}

TestOutput GpuTesting::testCudaCoresFunctionality()
{
    const std::string node = "/sys/bus/platform/devices/fd4b0000.gpu";
    if (access(node.c_str(), F_OK) != 0)
        return hal::zynq::skipped("no Mali-400 GPU node (fd4b0000.gpu) on this machine");

    std::vector<std::string> data = {"Arm Mali-400 MP2 found at " + node};
    const bool bound = access((node + "/driver").c_str(), F_OK) == 0;
    data.push_back(bound ? "A kernel driver is bound to it." : "No kernel driver is bound to it.");
    for (const char* dev : {"/dev/mali", "/dev/dri/renderD128"})
        if (access(dev, F_OK) == 0)
            data.push_back(std::string("Device node: ") + dev);
    return hal::zynq::verdict(bound, data);
}

TestOutput GpuTesting::testTensorCoresOperation()
{
    return hal::zynq::skipped("Mali-400 has no tensor cores");
}

TestOutput GpuTesting::testGpuClockFrequencyStabilityAndThrottling()
{
    // The devfreq entry is there only when the board's kernel scales the GPU clock.
    for (const auto& name : hal::zynq::listDir("/sys/class/devfreq")) {
        if (name.find("fd4b0000") == std::string::npos)
            continue;
        const std::string hz = hal::zynq::readLine("/sys/class/devfreq/" + name + "/cur_freq");
        if (!hz.empty())
            return hal::zynq::verdict(true, {"GPU clock (devfreq " + name + "): " + hz + " Hz"},
                                      {{"frequency_mhz", std::strtod(hz.c_str(), nullptr) / 1e6}});
    }
    return hal::zynq::skipped("the kernel exposes no devfreq entry for the Mali-400; read its clock on the board");
}

TestOutput GpuTesting::testGraphicsProcessingClustersBothClusters()
{
    return hal::zynq::skipped("needs an OpenGL ES rendering workload on the board; not measured by the HAL");
}

TestOutput GpuTesting::testTextureProcessingClustersAll8Tpcs()
{
    return hal::zynq::skipped("needs an OpenGL ES rendering workload on the board; not measured by the HAL");
}

TestOutput GpuTesting::testStreamingMultiprocessorsAll16Sms()
{
    return hal::zynq::skipped("Mali-400 has no streaming multiprocessors");
}

TestOutput GpuTesting::testRenderOutputUnitsAll32Rops()
{
    return hal::zynq::skipped("needs an OpenGL ES rendering workload on the board; not measured by the HAL");
}

TestOutput GpuTesting::testTextureMappingUnitsAll64Tmus()
{
    return hal::zynq::skipped("needs an OpenGL ES rendering workload on the board; not measured by the HAL");
}

TestOutput GpuTesting::testL1CachePerSm()
{
    return hal::zynq::skipped("Mali-400 has no per-core cache that software can address");
}

TestOutput GpuTesting::testL2Cache()
{
    return hal::zynq::skipped("the Mali-400 L2 cache cannot be measured without a GPU workload on the board");
}

TestOutput GpuTesting::testCacheCoherencyAndHitRates()
{
    return hal::zynq::skipped("Mali-400 exposes no cache counters to the HAL");
}

TestOutput GpuTesting::testMemoryBandwidthToGpu()
{
    return hal::zynq::skipped("needs an OpenGL ES rendering workload on the board; not measured by the HAL");
}

TestOutput GpuTesting::testInt8PerformanceVerification()
{
    return hal::zynq::skipped("Mali-400 has no compute API (no OpenCL or CUDA); it renders OpenGL ES only");
}

TestOutput GpuTesting::testInt8SparsePerformance()
{
    return hal::zynq::skipped("Mali-400 has no compute API (no OpenCL or CUDA); it renders OpenGL ES only");
}

TestOutput GpuTesting::testFp32ComputePerformance()
{
    return hal::zynq::skipped("Mali-400 has no compute API (no OpenCL or CUDA); it renders OpenGL ES only");
}

TestOutput GpuTesting::testFp16ComputePerformance()
{
    return hal::zynq::skipped("Mali-400 has no compute API (no OpenCL or CUDA); it renders OpenGL ES only");
}

TestOutput GpuTesting::testFp16TensorCorePerformance()
{
    return hal::zynq::skipped("Mali-400 has no compute API (no OpenCL or CUDA); it renders OpenGL ES only");
}

TestOutput GpuTesting::testMixedPrecisionOperations()
{
    return hal::zynq::skipped("Mali-400 has no compute API (no OpenCL or CUDA); it renders OpenGL ES only");
}

TestOutput GpuTesting::testGpuThermalThrottlingBehavior()
{
    const double tempC = hal::zynq::dieTemperatureC();
    if (std::isnan(tempC))
        return hal::zynq::skipped("no AMS sysmon temperature channel found; read it on the board");
    return hal::zynq::verdict(tempC < ZYNQ_GPU_TEMP_MAX_C,
        {"Die temperature, shared by GPU and CPU (AMS sysmon): " + std::to_string(tempC) + " C",
         "Limit: " + std::to_string(ZYNQ_GPU_TEMP_MAX_C) + " C"},
        {{"temperature_c", tempC}});
}

TestOutput GpuTesting::testGpuPowerConsumptionAtVariousLoads()
{
    return hal::zynq::skipped("there is no power sensor for the GPU alone");
}

TestOutput GpuTesting::testSustainedPerformanceOverTime()
{
    return hal::zynq::skipped("needs an OpenGL ES rendering workload on the board; not measured by the HAL");
}

std::vector<TestResult> GpuTesting::runAllTests()
{
    std::vector<TestResult> results;
    auto run = [&](const std::string& name, auto fn) {
        auto t0 = std::chrono::high_resolution_clock::now();
        {
            TestResult _tr;
            _tr.name = name;
            _tr.test_id = name;
            auto _out = fn();
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::high_resolution_clock::now() - t0);
            _tr.output = _out;
            results.push_back(_tr);
        }
    };
    run("testCudaCoresFunctionality",                  [this]{ return testCudaCoresFunctionality(); });
    run("testTensorCoresOperation",                    [this]{ return testTensorCoresOperation(); });
    run("testGpuClockFrequencyStabilityAndThrottling", [this]{ return testGpuClockFrequencyStabilityAndThrottling(); });
    run("testGraphicsProcessingClustersBothClusters",  [this]{ return testGraphicsProcessingClustersBothClusters(); });
    run("testTextureProcessingClustersAll8Tpcs",       [this]{ return testTextureProcessingClustersAll8Tpcs(); });
    run("testStreamingMultiprocessorsAll16Sms",        [this]{ return testStreamingMultiprocessorsAll16Sms(); });
    run("testRenderOutputUnitsAll32Rops",               [this]{ return testRenderOutputUnitsAll32Rops(); });
    run("testTextureMappingUnitsAll64Tmus",             [this]{ return testTextureMappingUnitsAll64Tmus(); });
    run("testL1CachePerSm",                            [this]{ return testL1CachePerSm(); });
    run("testL2Cache",                                 [this]{ return testL2Cache(); });
    run("testCacheCoherencyAndHitRates",               [this]{ return testCacheCoherencyAndHitRates(); });
    run("testMemoryBandwidthToGpu",                    [this]{ return testMemoryBandwidthToGpu(); });
    run("testInt8PerformanceVerification",             [this]{ return testInt8PerformanceVerification(); });
    run("testInt8SparsePerformance",                   [this]{ return testInt8SparsePerformance(); });
    run("testFp32ComputePerformance",                  [this]{ return testFp32ComputePerformance(); });
    run("testFp16ComputePerformance",                  [this]{ return testFp16ComputePerformance(); });
    run("testFp16TensorCorePerformance",               [this]{ return testFp16TensorCorePerformance(); });
    run("testMixedPrecisionOperations",                [this]{ return testMixedPrecisionOperations(); });
    run("testGpuThermalThrottlingBehavior",            [this]{ return testGpuThermalThrottlingBehavior(); });
    run("testGpuPowerConsumptionAtVariousLoads",       [this]{ return testGpuPowerConsumptionAtVariousLoads(); });
    run("testSustainedPerformanceOverTime",            [this]{ return testSustainedPerformanceOverTime(); });
    return results;
}

/**
 * @brief Get list of all available test names
 * @return Vector of test names
 */
std::vector<std::string> GpuTesting::getAvailableTests()
{
    return {
        "testCudaCoresFunctionality",
        "testTensorCoresOperation",
        "testGpuClockFrequencyStabilityAndThrottling",
        "testGraphicsProcessingClustersBothClusters",
        "testTextureProcessingClustersAll8Tpcs",
        "testStreamingMultiprocessorsAll16Sms",
        "testRenderOutputUnitsAll32Rops",
        "testTextureMappingUnitsAll64Tmus",
        "testL1CachePerSm",
        "testL2Cache",
        "testCacheCoherencyAndHitRates",
        "testMemoryBandwidthToGpu",
        "testInt8PerformanceVerification",
        "testInt8SparsePerformance",
        "testFp32ComputePerformance",
        "testFp16ComputePerformance",
        "testFp16TensorCorePerformance",
        "testMixedPrecisionOperations",
        "testGpuThermalThrottlingBehavior",
        "testGpuPowerConsumptionAtVariousLoads",
        "testSustainedPerformanceOverTime",
    };
}

TestResult GpuTesting::runSingleTest(const std::string& testName)
{
    auto t0 = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "Unknown test: " + testName;

    if      (testName == "testCudaCoresFunctionality")                  result = testCudaCoresFunctionality();
    else if (testName == "testTensorCoresOperation")                    result = testTensorCoresOperation();
    else if (testName == "testGpuClockFrequencyStabilityAndThrottling") result = testGpuClockFrequencyStabilityAndThrottling();
    else if (testName == "testGraphicsProcessingClustersBothClusters")  result = testGraphicsProcessingClustersBothClusters();
    else if (testName == "testTextureProcessingClustersAll8Tpcs")       result = testTextureProcessingClustersAll8Tpcs();
    else if (testName == "testStreamingMultiprocessorsAll16Sms")        result = testStreamingMultiprocessorsAll16Sms();
    else if (testName == "testRenderOutputUnitsAll32Rops")               result = testRenderOutputUnitsAll32Rops();
    else if (testName == "testTextureMappingUnitsAll64Tmus")             result = testTextureMappingUnitsAll64Tmus();
    else if (testName == "testL1CachePerSm")                            result = testL1CachePerSm();
    else if (testName == "testL2Cache")                                 result = testL2Cache();
    else if (testName == "testCacheCoherencyAndHitRates")               result = testCacheCoherencyAndHitRates();
    else if (testName == "testMemoryBandwidthToGpu")                    result = testMemoryBandwidthToGpu();
    else if (testName == "testInt8PerformanceVerification")             result = testInt8PerformanceVerification();
    else if (testName == "testInt8SparsePerformance")                   result = testInt8SparsePerformance();
    else if (testName == "testFp32ComputePerformance")                  result = testFp32ComputePerformance();
    else if (testName == "testFp16ComputePerformance")                  result = testFp16ComputePerformance();
    else if (testName == "testFp16TensorCorePerformance")               result = testFp16TensorCorePerformance();
    else if (testName == "testMixedPrecisionOperations")                result = testMixedPrecisionOperations();
    else if (testName == "testGpuThermalThrottlingBehavior")            result = testGpuThermalThrottlingBehavior();
    else if (testName == "testGpuPowerConsumptionAtVariousLoads")       result = testGpuPowerConsumptionAtVariousLoads();
    else if (testName == "testSustainedPerformanceOverTime")            result = testSustainedPerformanceOverTime();

    {
        TestResult _tr;
        _tr.name = testName;
        _tr.test_id = testName;
        _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::high_resolution_clock::now() - t0);
        _tr.output = result;
        return _tr;
    }
}
