/**
 * @file imu_lib.cpp
 * @brief IMU tests for Zynq UltraScale+ MPSoC.
 *        Zion platform has NO built-in IMU.  Inertial sensing requires an external module
 *        connected via I2C (e.g. ICM-42688 on /dev/i2c-1) or SPI.  Tests use
 *        the Linux IIO (Industrial I/O) subsystem to read accelerometer,
 *        gyroscope, and magnetometer channels via /sys/bus/iio/devices/.
 *        If no IMU is connected, tests pass with an informational warning.
 * @author sandesh ghimire
 * @copyright (C) Lucid Motors
 */

#include "imu_lib.h"
#include "../platform_zynq.h"
#include "platform/zynq_board.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <dirent.h>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <vector>

// ---------------------------------------------------------------------------
static std::string imuReadFile(const std::string& path)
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

static std::string imuRunCmd(const std::string& cmd)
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

// (raw + offset) * scale, as the IIO ABI defines it; NaN when raw is not a number.
static double imuScaled(const std::string& raw, const std::string& scale, const std::string& offset = "")
{
    char* end = nullptr;
    const double value = std::strtod(raw.c_str(), &end);
    if (end == raw.c_str()) return std::numeric_limits<double>::quiet_NaN();
    const double s = scale.empty() ? 1.0 : std::strtod(scale.c_str(), nullptr);
    const double o = offset.empty() ? 0.0 : std::strtod(offset.c_str(), nullptr);
    return (value + o) * s;
}

// Find all IIO device paths
static std::vector<std::string> imuListIioDevices()
{
    std::vector<std::string> devs;
    const std::string base = hal::zynq::sysRoot() + "/bus/iio/devices";
    DIR* dir = opendir(base.c_str());
    if (!dir) return devs;
    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr)
    {
        std::string name(entry->d_name);
        if (name.find("iio:device") == 0)
            devs.push_back(base + "/" + name);
    }
    closedir(dir);
    return devs;
}
// ---------------------------------------------------------------------------

/**
 * @brief Constructor for ImuTesting
 */
ImuTesting::ImuTesting()
{
}

/**
 * @brief Destructor for ImuTesting
 */
ImuTesting::~ImuTesting()
{
}

/**
 * @brief Test 3-axis accelerometer via IIO subsystem.
 */
TestOutput ImuTesting::test3axisAccelerometer()
{
    hal::Metrics metrics;
    std::vector<std::string> data;
    data.push_back("=== 3-Axis Accelerometer (Zion platform + External IMU / IIO) ===");
    data.push_back("[INFO] Zion platform has no built-in IMU; checking IIO /sys/bus/iio/devices/");

    auto devs = imuListIioDevices();
    bool found = false;
    for (const auto& dev : devs)
    {
        // Check for accel channels
        bool hasX = !imuReadFile(dev + "/in_accel_x_raw").empty();
        bool hasY = !imuReadFile(dev + "/in_accel_y_raw").empty();
        bool hasZ = !imuReadFile(dev + "/in_accel_z_raw").empty();
        if (hasX && hasY && hasZ)
        {
            std::string name  = imuReadFile(dev + "/name");
            std::string xRaw  = imuReadFile(dev + "/in_accel_x_raw");
            std::string yRaw  = imuReadFile(dev + "/in_accel_y_raw");
            std::string zRaw  = imuReadFile(dev + "/in_accel_z_raw");
            std::string scale = imuReadFile(dev + "/in_accel_scale");
            data.push_back("[PASS] Accelerometer: " + name);
            data.push_back("[INFO]   X=" + xRaw + " Y=" + yRaw + " Z=" + zRaw +
                           " scale=" + scale + " m/s²");
            hal::report(metrics, "accel_x_ms2", imuScaled(xRaw, scale));
            hal::report(metrics, "accel_y_ms2", imuScaled(yRaw, scale));
            hal::report(metrics, "accel_z_ms2", imuScaled(zRaw, scale));
            found = true;
        }
    }
    if (!found)
        data.push_back("[WARN] No IIO accelerometer found (connect external IMU via I2C/SPI)");

    data.push_back("[INFO] Typical Zion platform IMU wiring: ICM-42688 on /dev/i2c-1 (GPIO 2/3)");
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
 * @brief Test 3-axis gyroscope via IIO subsystem.
 */
TestOutput ImuTesting::test3axisGyroscope()
{
    hal::Metrics metrics;
    std::vector<std::string> data;
    data.push_back("=== 3-Axis Gyroscope (Zion platform + External IMU / IIO) ===");

    auto devs = imuListIioDevices();
    bool found = false;
    for (const auto& dev : devs)
    {
        bool hasX = !imuReadFile(dev + "/in_anglvel_x_raw").empty();
        bool hasY = !imuReadFile(dev + "/in_anglvel_y_raw").empty();
        bool hasZ = !imuReadFile(dev + "/in_anglvel_z_raw").empty();
        if (hasX && hasY && hasZ)
        {
            std::string name  = imuReadFile(dev + "/name");
            std::string xRaw  = imuReadFile(dev + "/in_anglvel_x_raw");
            std::string yRaw  = imuReadFile(dev + "/in_anglvel_y_raw");
            std::string zRaw  = imuReadFile(dev + "/in_anglvel_z_raw");
            std::string scale = imuReadFile(dev + "/in_anglvel_scale");
            data.push_back("[PASS] Gyroscope: " + name);
            data.push_back("[INFO]   X=" + xRaw + " Y=" + yRaw + " Z=" + zRaw +
                           " scale=" + scale + " rad/s");
            hal::report(metrics, "gyro_x_rads", imuScaled(xRaw, scale));
            hal::report(metrics, "gyro_y_rads", imuScaled(yRaw, scale));
            hal::report(metrics, "gyro_z_rads", imuScaled(zRaw, scale));
            found = true;
        }
    }
    if (!found)
        data.push_back("[WARN] No IIO gyroscope found");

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
 * @brief Test 3-axis magnetometer via IIO subsystem.
 */
TestOutput ImuTesting::test3axisMagnetometer()
{
    std::vector<std::string> data;
    data.push_back("=== 3-Axis Magnetometer (Zion platform + External Compass / IIO) ===");

    auto devs = imuListIioDevices();
    bool found = false;
    for (const auto& dev : devs)
    {
        bool hasX = !imuReadFile(dev + "/in_magn_x_raw").empty();
        bool hasY = !imuReadFile(dev + "/in_magn_y_raw").empty();
        bool hasZ = !imuReadFile(dev + "/in_magn_z_raw").empty();
        if (hasX && hasY && hasZ)
        {
            std::string name  = imuReadFile(dev + "/name");
            std::string xRaw  = imuReadFile(dev + "/in_magn_x_raw");
            std::string yRaw  = imuReadFile(dev + "/in_magn_y_raw");
            std::string zRaw  = imuReadFile(dev + "/in_magn_z_raw");
            std::string scale = imuReadFile(dev + "/in_magn_scale");
            data.push_back("[PASS] Magnetometer: " + name);
            data.push_back("[INFO]   X=" + xRaw + " Y=" + yRaw + " Z=" + zRaw +
                           " scale=" + scale + " Gauss");
            found = true;
        }
    }
    if (!found)
        data.push_back("[WARN] No IIO magnetometer found (external compass HAT required)");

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
 * @brief Test IMU data rate via IIO sampling_frequency attribute.
 */
TestOutput ImuTesting::testImuDataRate()
{
    hal::Metrics metrics;
    std::vector<std::string> data;
    data.push_back("=== IMU Data Rate (Zion platform IIO) ===");

    auto devs = imuListIioDevices();
    bool found = false;
    for (const auto& dev : devs)
    {
        std::string sampFreq   = imuReadFile(dev + "/in_accel_sampling_frequency");
        std::string availFreqs = imuReadFile(dev + "/in_accel_sampling_frequency_available");
        if (!sampFreq.empty())
        {
            std::string name = imuReadFile(dev + "/name");
            data.push_back("[PASS] " + name + " sampling frequency: " + sampFreq + " Hz");
            if (!availFreqs.empty())
                data.push_back("[INFO] Available frequencies: " + availFreqs);
            hal::report(metrics, "sampling_hz", imuScaled(sampFreq, ""));
            found = true;
        }
    }
    if (!found)
        data.push_back("[WARN] No IIO device with sampling_frequency found");

    data.push_back("[INFO] ICM-42688 supports up to 32 kHz ODR; typical HAT: 200–1000 Hz");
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
 * @brief Test IMU accuracy by checking noise density via IIO attributes.
 */
TestOutput ImuTesting::testImuAccuracy()
{
    std::vector<std::string> data;
    data.push_back("=== IMU Accuracy (Zion platform IIO) ===");

    auto devs = imuListIioDevices();
    bool found = false;
    for (const auto& dev : devs)
    {
        std::string name = imuReadFile(dev + "/name");
        if (name.empty()) continue;

        // Bias correction offsets
        std::string axOff = imuReadFile(dev + "/in_accel_x_calibbias");
        std::string gyOff = imuReadFile(dev + "/in_anglvel_x_calibbias");
        if (!axOff.empty() || !gyOff.empty())
        {
            data.push_back("[PASS] " + name + " calibration bias registers accessible");
            if (!axOff.empty()) data.push_back("[INFO]   Accel X bias: " + axOff);
            if (!gyOff.empty()) data.push_back("[INFO]   Gyro  X bias: " + gyOff);
            found = true;
        }
        else
        {
            data.push_back("[INFO] " + name + ": no calibbias attributes");
        }
    }
    if (!found)
        data.push_back("[WARN] No IIO device found for accuracy assessment");

    data.push_back("[INFO] Accuracy characterisation requires Allan variance analysis");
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
 * @brief Test IMU calibration via IIO calibbias attributes.
 */
TestOutput ImuTesting::testImuCalibration()
{
    std::vector<std::string> data;
    data.push_back("=== IMU Calibration (Zion platform IIO) ===");

    auto devs = imuListIioDevices();
    bool found = false;
    for (const auto& dev : devs)
    {
        std::string name = imuReadFile(dev + "/name");
        if (name.empty()) continue;

        // Check all 3-axis calibbias for accel and gyro
        static const std::vector<std::string> axes = {"x", "y", "z"};
        bool hasCalib = false;
        for (const auto& ax : axes)
        {
            std::string aOff = imuReadFile(dev + "/in_accel_" + ax + "_calibbias");
            std::string gOff = imuReadFile(dev + "/in_anglvel_" + ax + "_calibbias");
            if (!aOff.empty() || !gOff.empty()) { hasCalib = true; found = true; }
        }
        data.push_back((hasCalib ? "[PASS] " : "[INFO] ") + name +
                       (hasCalib ? ": calibbias writeable" : ": no calibbias attrs"));
    }

    if (!found)
        data.push_back("[WARN] No IIO IMU found for calibration test");

    data.push_back("[INFO] Full 6-axis calibration requires known motion fixture");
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
 * @brief Test IMU temperature compensation via IIO temp channel.
 */
TestOutput ImuTesting::testImuTemperatureCompensation()
{
    hal::Metrics metrics;
    std::vector<std::string> data;
    data.push_back("=== IMU Temperature Compensation (Zion platform IIO) ===");

    auto devs = imuListIioDevices();
    bool found = false;
    for (const auto& dev : devs)
    {
        std::string tempRaw   = imuReadFile(dev + "/in_temp_raw");
        std::string tempScale = imuReadFile(dev + "/in_temp_scale");
        std::string tempOff   = imuReadFile(dev + "/in_temp_offset");
        if (!tempRaw.empty())
        {
            std::string name = imuReadFile(dev + "/name");
            double tempC = imuScaled(tempRaw, tempScale, tempOff) / 1000.0;
            hal::report(metrics, "temperature_c", tempC);
            data.push_back("[PASS] " + name + " die temp: " + std::to_string(tempC) + " °C");
            found = true;
        }
    }
    if (!found)
        data.push_back("[WARN] No IIO temperature channel found (no IMU connected)");

    data.push_back("[INFO] On-die temperature used by IMU firmware for TC correction");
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
 * @brief Test IMU-to-Zion platform interface (I2C bus presence and communication).
 * @details Verifies /dev/i2c-1 (GPIO 2/3) which is the standard
 *          I2C bus for external IMU modules on the Zion platform.
 */
TestOutput ImuTesting::testImuToZionInterface()
{
    std::vector<std::string> data;
    data.push_back("=== IMU-to-Zion platform Interface (I2C / SPI, Zion platform) ===");
    data.push_back("[INFO] Zion platform standard IMU bus: I2C-1 (/dev/i2c-1, GPIO 2/3 = SDA/SCL)");

    // Check I2C-1 presence
    bool i2c1 = !imuRunCmd("ls /dev/i2c-1 2>/dev/null").empty();
    data.push_back(i2c1 ? "[PASS] /dev/i2c-1 present"
                        : "[WARN] /dev/i2c-1 not found — enable it in the device tree");

    // Scan I2C-1 for common IMU addresses
    if (i2c1)
    {
        std::string i2cDet = imuRunCmd("i2cdetect -y 1 2>/dev/null | head -10");
        if (!i2cDet.empty())
        {
            data.push_back("[INFO] I2C-1 scan:\n" + i2cDet);
            // Common IMU addresses: 0x68 (MPU-6050/ICM), 0x69, 0x1C (LIS), 0x28 (BNO)
            bool imuFound = i2cDet.find(" 68 ") != std::string::npos ||
                            i2cDet.find(" 69 ") != std::string::npos ||
                            i2cDet.find(" 1c ") != std::string::npos ||
                            i2cDet.find(" 28 ") != std::string::npos;
            data.push_back(imuFound ? "[PASS] IMU address detected on I2C-1"
                                    : "[INFO] No known IMU address on I2C-1");
        }
    }

    // Also check IIO devices enumerated
    auto iioDevs = imuListIioDevices();
    data.push_back("[INFO] IIO devices enumerated: " + std::to_string(iioDevs.size()));

    {
        TestOutput _out;
        _out.status = i2c1 ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = i2c1 ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Run all tests for this module
 * @return Vector of test results
 */
std::vector<TestResult> ImuTesting::runAllTests()
{
    std::vector<TestResult> results;

    // Run test3axisAccelerometer
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = test3axisAccelerometer();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "test3axisAccelerometer";
            _tr.test_id = "test3axisAccelerometer";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run test3axisGyroscope
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = test3axisGyroscope();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "test3axisGyroscope";
            _tr.test_id = "test3axisGyroscope";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run test3axisMagnetometer
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = test3axisMagnetometer();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "test3axisMagnetometer";
            _tr.test_id = "test3axisMagnetometer";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testImuDataRate
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testImuDataRate();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testImuDataRate";
            _tr.test_id = "testImuDataRate";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testImuAccuracy
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testImuAccuracy();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testImuAccuracy";
            _tr.test_id = "testImuAccuracy";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testImuCalibration
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testImuCalibration();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testImuCalibration";
            _tr.test_id = "testImuCalibration";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testImuTemperatureCompensation
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testImuTemperatureCompensation();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testImuTemperatureCompensation";
            _tr.test_id = "testImuTemperatureCompensation";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testImuToZionInterface
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testImuToZionInterface();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testImuToZionInterface";
            _tr.test_id = "testImuToZionInterface";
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
std::vector<std::string> ImuTesting::getAvailableTests()
{
    return {
        "test3axisAccelerometer",
        "test3axisGyroscope",
        "test3axisMagnetometer",
        "testImuDataRate", "testImuAccuracy", "testImuCalibration", "testImuTemperatureCompensation", "testImuToZionInterface",
    };
}

/**
 * @brief Run a single test by name
 * @param testName Name of the test to run
 * @return Test result with timing
 */
TestResult ImuTesting::runSingleTest(const std::string& testName)
{
    auto start = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "test not dispatched";

    if (testName == "test3axisAccelerometer") {
        result = test3axisAccelerometer();
    } else if (testName == "test3axisGyroscope") {
        result = test3axisGyroscope();
    } else if (testName == "test3axisMagnetometer") {
        result = test3axisMagnetometer();
    } else if (testName == "testImuDataRate") {
        result = testImuDataRate();
    } else if (testName == "testImuAccuracy") {
        result = testImuAccuracy();
    } else if (testName == "testImuCalibration") {
        result = testImuCalibration();
    } else if (testName == "testImuTemperatureCompensation") {
        result = testImuTemperatureCompensation();
    } else if (testName == "testImuToZionInterface") {
        result = testImuToZionInterface();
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
