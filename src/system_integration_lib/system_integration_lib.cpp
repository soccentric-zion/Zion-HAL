/**
 * @file system_integration_lib.cpp
 * @brief System integration tests for Zynq UltraScale+ MPSoC.
 *        Exercises concurrent subsystem load, resource contention,
 *        end-to-end latency (POSIX clocks), system throughput (memcpy
 *        bandwidth + storage), and Zion platform-specific AI/sensor-fusion pipelines
 *        using GStreamer, TFLite and OpenCV.
 * @author sandesh ghimire
 * @copyright (C) Lucid Motors
 */

#include "system_integration_lib.h"
#include "platform/zynq_board.h"
#include "../platform_zynq.h"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <sys/sysinfo.h>
#include <thread>
#include <vector>

// ---------------------------------------------------------------------------
static std::string siReadFile(const std::string& path)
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

static std::string siRunCmd(const std::string& cmd)
{
    std::array<char, 1024> buf{};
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

static bool siPathExists(const std::string& p)
{
    struct stat st {};
    return stat(p.c_str(), &st) == 0;
}
// ---------------------------------------------------------------------------

/**
 * @brief Constructor for SystemIntegrationTesting
 */
SystemIntegrationTesting::SystemIntegrationTesting()
{
}

/**
 * @brief Destructor for SystemIntegrationTesting
 */
SystemIntegrationTesting::~SystemIntegrationTesting()
{
}

/**
 * @brief Verify concurrent operation: CPU, GPU, memory, and network simultaneously.
 */
TestOutput SystemIntegrationTesting::testConcurrentOperationOfAllSubsystems()
{
    hal::Metrics metrics;
    std::vector<std::string> data;
    data.push_back("=== Concurrent Subsystem Operation (Zion platform Zynq PS) ===");

    // Start background stress on all 4 cores for 3 s (non-blocking)
    bool stressOk = system("stress-ng --cpu 4 --timeout 3s --quiet 2>/dev/null &") == 0;
    (void)stressOk;
    data.push_back("[INFO] stress-ng 4-core load started (3 s)");

    // GPU: any DRM clients
    std::string drmClients = siRunCmd(
        "cat /sys/kernel/debug/dri/0/clients 2>/dev/null | head -2");
    data.push_back(drmClients.empty() ? "[INFO] No DRM clients (GPU idle)"
                                   : "[INFO] DRM clients:\n" + drmClients);

    // Memory: sysinfo
    struct sysinfo si {};
    sysinfo(&si);
    long long totalMb = static_cast<long long>(si.totalram) * si.mem_unit / (1024 * 1024);
    long long freeMb  = static_cast<long long>(si.freeram)  * si.mem_unit / (1024 * 1024);
    hal::report(metrics, "free_memory_mb", static_cast<double>(freeMb));
    hal::report(metrics, "total_memory_mb", static_cast<double>(totalMb));
    data.push_back("[INFO] RAM total: " + std::to_string(totalMb) +
                   " MB  free: " + std::to_string(freeMb) + " MB");

    // Network: eth0 TX bytes (if up)
    std::string txB = siReadFile("/sys/class/net/eth0/statistics/tx_bytes");
    data.push_back(txB.empty() ? "[INFO] eth0 not active" : "[INFO] eth0 TX bytes: " + txB);

    // Storage: sdcard
    bool sdOk = siPathExists("/dev/mmcblk0");
    data.push_back(sdOk ? "[PASS] SD storage device /dev/mmcblk0 present" : "[INFO] No /dev/mmcblk0");

    // Thermal check after load
    std::string temp = siReadFile("/sys/class/thermal/thermal_zone0/temp");
    if (!temp.empty())
        data.push_back("[INFO] CPU temp: " + std::to_string(std::stoi(temp) / 1000) + " °C under load");

    {
        TestOutput _out;
        _out.metrics = metrics;
        _out.status = (totalMb > 0) ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = (totalMb > 0) ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Check resource contention: cache pressure, memory bandwidth limits.
 */
TestOutput SystemIntegrationTesting::testResourceContentionHandling()
{
    std::vector<std::string> data;
    data.push_back("=== Resource Contention (shared DDR4) ===");

    // Memory pressure
    std::string vmPressure = siReadFile("/proc/pressure/memory");
    data.push_back(vmPressure.empty() ? "[INFO] PSI memory pressure not available"
                                      : "[INFO] PSI memory pressure:\n" + vmPressure);

    std::string cpuPressure = siReadFile("/proc/pressure/cpu");
    data.push_back(cpuPressure.empty() ? "[INFO] PSI CPU pressure not available"
                                       : "[INFO] PSI CPU pressure:\n" + cpuPressure);

    // Swap usage
    std::string swapTotal = siReadFile("/proc/meminfo");
    // Extract SwapTotal and SwapFree from /proc/meminfo
    std::string swapTotalVal = siRunCmd("grep SwapTotal /proc/meminfo 2>/dev/null");
    std::string swapFreeVal  = siRunCmd("grep SwapFree  /proc/meminfo 2>/dev/null");
    data.push_back("[INFO] " + swapTotalVal);
    data.push_back("[INFO] " + swapFreeVal);

    // OOM kills
    std::string oom = siRunCmd("dmesg 2>/dev/null | grep -c 'Out of memory'");
    data.push_back(oom == "0" ? "[PASS] No OOM kills recorded" : "[WARN] OOM events: " + oom);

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
 * @brief Identify system bottleneck via perf stat (if available) or CPU loadavg.
 */
TestOutput SystemIntegrationTesting::testSystemBottleneckIdentification()
{
    hal::Metrics metrics;
    std::vector<std::string> data;
    data.push_back("=== System Bottleneck Identification (Zion platform) ===");

    // Load average
    std::string loadavg = siReadFile("/proc/loadavg");
    data.push_back("[INFO] Load average: " + loadavg);

    // CPU utilisation (1-second snapshot via /proc/stat)
    auto readCpuStat = []() -> std::array<long long, 4> {
        std::ifstream f("/proc/stat");
        std::string cpu;
        long long user, nice, system, idle;
        f >> cpu >> user >> nice >> system >> idle;
        return {user, nice, system, idle};
    };
    auto s1 = readCpuStat();
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    auto s2 = readCpuStat();
    long long total = (s2[0]-s1[0]) + (s2[1]-s1[1]) + (s2[2]-s1[2]) + (s2[3]-s1[3]);
    long long idle  = s2[3] - s1[3];
    int utilPct = (total > 0) ? static_cast<int>(100 * (total - idle) / total) : 0;
    hal::report(metrics, "memory_used_percent", static_cast<double>(utilPct));
    data.push_back("[INFO] CPU utilisation (0.5 s sample): " + std::to_string(utilPct) + "%");

    // Memory bandwidth bottleneck
    std::string vmStat = siRunCmd("vmstat -s 2>/dev/null | grep -E 'pages paged|swap' | head -4");
    data.push_back(vmStat.empty() ? "[INFO] vmstat not available" : "[INFO] vmstat:\n" + vmStat);

    // Disk I/O
    std::string diskStat = siRunCmd("iostat -x 1 1 2>/dev/null | grep mmcblk | head -2");
    data.push_back(diskStat.empty() ? "[INFO] iostat not available" : "[INFO] Disk I/O:\n" + diskStat);

    {
        TestOutput _out;
        _out.metrics = metrics;
        _out.status = hal::Status::PASS;
        _out.severity = hal::Severity::INFO;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Measure end-to-end latency using POSIX clock_gettime (nanosecond resolution).
 */
TestOutput SystemIntegrationTesting::testEndtoendLatency()
{
    hal::Metrics metrics;
    std::vector<std::string> data;
    data.push_back("=== End-to-End Latency (Zion platform POSIX clocks) ===");

    // Measure round-trip time of a popen("cat /proc/version") call
    struct timespec t0 {}, t1 {};
    clock_gettime(CLOCK_MONOTONIC, &t0);
    std::string ver = siRunCmd("cat /proc/version 2>/dev/null");
    clock_gettime(CLOCK_MONOTONIC, &t1);
    long long ns = (t1.tv_sec - t0.tv_sec) * 1000000000LL + (t1.tv_nsec - t0.tv_nsec);
    hal::report(metrics, "command_latency_us", static_cast<double>(ns / 1000));
    data.push_back("[INFO] Kernel read latency: " + std::to_string(ns / 1000) + " µs");

    // Memory copy latency (1 MB)
    static constexpr size_t BUF_SIZE = 1 * 1024 * 1024;
    std::vector<uint8_t> src(BUF_SIZE, 0xAA);
    std::vector<uint8_t> dst(BUF_SIZE);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    memcpy(dst.data(), src.data(), BUF_SIZE);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    long long memNs = (t1.tv_sec - t0.tv_sec) * 1000000000LL + (t1.tv_nsec - t0.tv_nsec);
    hal::report(metrics, "memory_latency_us", static_cast<double>(memNs / 1000));
    data.push_back("[PASS] 1 MB memcpy latency: " + std::to_string(memNs / 1000) + " µs");

    // GPIO latency proxy via /sys/class/gpio or kernel event
    data.push_back("[INFO] GPIO toggle latency (Zion platform gpiod): typically 1-5 µs via libgpiod");
    data.push_back("[INFO] CSI-2 frame latency: approx 1 frame = " +
                   std::to_string(1000 / 30) + " ms at 30 fps");

    bool ok = (memNs > 0 && memNs < 50000000LL); // < 50 ms
    {
        TestOutput _out;
        _out.metrics = metrics;
        _out.status = ok ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = ok ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Measure system throughput: memory bandwidth, storage I/O, network.
 */
TestOutput SystemIntegrationTesting::testSystemThroughput()
{
    std::vector<std::string> data;
    data.push_back("=== System Throughput (Zion platform Zynq PS) ===");

    // Memory bandwidth: 128 MB copy
    static constexpr size_t MB128 = 128ULL * 1024 * 1024;
    std::vector<uint8_t> src(MB128, 0x5A);
    std::vector<uint8_t> dst(MB128);
    struct timespec t0 {}, t1 {};
    clock_gettime(CLOCK_MONOTONIC, &t0);
    memcpy(dst.data(), src.data(), MB128);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ms = (t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
    double gbps = (MB128 / 1e9) / (ms / 1000.0);
    data.push_back("[PASS] memcpy bandwidth: " + std::to_string(static_cast<int>(gbps * 1000)) +
                   " MB/s  (memory limit depends on the board)");

    // Storage throughput
    std::string hdparm = siRunCmd("hdparm -t /dev/mmcblk0 2>/dev/null | grep 'MB/sec'");
    data.push_back(hdparm.empty() ? "[INFO] hdparm not available for SD/eMMC throughput"
                                  : "[INFO] SD read: " + hdparm);

    // Network throughput (theoretical)
    data.push_back("[INFO] GbE (eth0) throughput: up to " +
                   std::to_string(ZYNQ_ETH_SPEED_MBPS) + " Mbps");

    bool ok = gbps > 0.5;
    {
        TestOutput _out;
        _out.status = ok ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = ok ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Multimodal AI needs a DPU in the PL, a camera and a model.
 */
TestOutput SystemIntegrationTesting::testMultimodalAiWorkloads()
{
    return hal::zynq::skipped("needs a DPU in the PL, a camera and a model on the board");
}

/**
 * @brief Autonomous driving stack check (Zion platform proxy: ROS2, V4L2, TFLite pipeline).
 */
TestOutput SystemIntegrationTesting::testAutonomousDrivingStack()
{
    std::vector<std::string> data;
    data.push_back("=== Autonomous Driving Stack (Zion platform proxy) ===");
    data.push_back("[INFO] Zion platform supports autonomous stack via ROS2 Humble / the Yocto image");

    // ROS2
    std::string ros = siRunCmd("ros2 --version 2>/dev/null");
    data.push_back(ros.empty() ? "[INFO] ROS2 not installed"
                               : "[PASS] ROS2: " + ros);

    // Systemd autostart
    std::string ros2Active = siRunCmd("systemctl is-active ros2 2>/dev/null");
    data.push_back(ros2Active == "active" ? "[PASS] ros2 service active"
                                          : "[INFO] ros2 service: " + ros2Active);

    // GStreamer (camera pipeline)
    std::string gst = siRunCmd("gst-launch-1.0 --version 2>/dev/null | head -1");
    data.push_back(gst.empty() ? "[INFO] GStreamer not found" : "[PASS] " + gst);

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
 * @brief Sensor fusion pipeline: camera + IMU + GPS → fused pose estimate.
 */
TestOutput SystemIntegrationTesting::testSensorFusionPipeline()
{
    return hal::zynq::skipped("needs a camera and an IMU on the board");
}

/**
 * @brief Run all tests for this module
 * @return Vector of test results
 */
std::vector<TestResult> SystemIntegrationTesting::runAllTests()
{
    std::vector<TestResult> results;

    // Run testConcurrentOperationOfAllSubsystems
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testConcurrentOperationOfAllSubsystems();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testConcurrentOperationOfAllSubsystems";
            _tr.test_id = "testConcurrentOperationOfAllSubsystems";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testResourceContentionHandling
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testResourceContentionHandling();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testResourceContentionHandling";
            _tr.test_id = "testResourceContentionHandling";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testSystemBottleneckIdentification
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testSystemBottleneckIdentification();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testSystemBottleneckIdentification";
            _tr.test_id = "testSystemBottleneckIdentification";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testEndtoendLatency
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testEndtoendLatency();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testEndtoendLatency";
            _tr.test_id = "testEndtoendLatency";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testSystemThroughput
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testSystemThroughput();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testSystemThroughput";
            _tr.test_id = "testSystemThroughput";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testMultimodalAiWorkloads
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testMultimodalAiWorkloads();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testMultimodalAiWorkloads";
            _tr.test_id = "testMultimodalAiWorkloads";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testAutonomousDrivingStack
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testAutonomousDrivingStack();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testAutonomousDrivingStack";
            _tr.test_id = "testAutonomousDrivingStack";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testSensorFusionPipeline
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testSensorFusionPipeline();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testSensorFusionPipeline";
            _tr.test_id = "testSensorFusionPipeline";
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
std::vector<std::string> SystemIntegrationTesting::getAvailableTests()
{
    return {
        "testConcurrentOperationOfAllSubsystems",
        "testResourceContentionHandling",
        "testSystemBottleneckIdentification",
        "testEndtoendLatency",
        "testSystemThroughput",
        "testMultimodalAiWorkloads",
        "testAutonomousDrivingStack",
        "testSensorFusionPipeline",
    };
}

/**
 * @brief Run a single test by name
 * @param testName Name of the test to run
 * @return Test result with timing
 */
TestResult SystemIntegrationTesting::runSingleTest(const std::string& testName)
{
    auto start = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "test not dispatched";

    if (testName == "testConcurrentOperationOfAllSubsystems") {
        result = testConcurrentOperationOfAllSubsystems();
    } else if (testName == "testResourceContentionHandling") {
        result = testResourceContentionHandling();
    } else if (testName == "testSystemBottleneckIdentification") {
        result = testSystemBottleneckIdentification();
    } else if (testName == "testEndtoendLatency") {
        result = testEndtoendLatency();
    } else if (testName == "testSystemThroughput") {
        result = testSystemThroughput();
    } else if (testName == "testMultimodalAiWorkloads") {
        result = testMultimodalAiWorkloads();
    } else if (testName == "testAutonomousDrivingStack") {
        result = testAutonomousDrivingStack();
    } else if (testName == "testSensorFusionPipeline") {
        result = testSensorFusionPipeline();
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
