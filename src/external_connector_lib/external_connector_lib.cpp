/**
 * @file external_connector_lib.cpp
 * @brief External connector tests for Zynq UltraScale+ MPSoC.
 *        Most methods reference automotive connector designators (J703-J712,
 *        KL15, BCM-CAN, VCU-CAN) from an OEM carrier board.  Zion platform maps these
 *        to its 40-pin GPIO header, USB-C power, CSI-2, DSI, and USB ports.
 *        CAN tests use SocketCAN (can0) if a MCP2515 or SN65HVD230 HAT is fitted.
 * @author sandesh ghimire
 * @copyright (C) Lucid Motors
 */

#include "external_connector_lib.h"
#include "platform/zynq_board.h"
#include "../platform_zynq.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <net/if.h>
#include <sstream>
#include <string>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

// ---------------------------------------------------------------------------
static std::string ecReadFile(const std::string& path)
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

static std::string ecRunCmd(const std::string& cmd)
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

static bool ecPathExists(const std::string& p)
{
    struct stat st {};
    return stat(p.c_str(), &st) == 0;
}

// Check if a network interface exists
static bool ecIfaceExists(const std::string& iface)
{
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) return false;
    struct ifreq ifr {};
    strncpy(ifr.ifr_name, iface.c_str(), IFNAMSIZ - 1);
    bool ok = ioctl(sock, SIOCGIFINDEX, &ifr) == 0;
    close(sock);
    return ok;
}
// ---------------------------------------------------------------------------

/**
 * @brief Constructor for ExternalConnectorTesting
 */
ExternalConnectorTesting::ExternalConnectorTesting()
{
}

/**
 * @brief Destructor for ExternalConnectorTesting
 */
ExternalConnectorTesting::~ExternalConnectorTesting()
{
}

/**
 * @brief KL15 power input (ignition line) — Zion platform USB-C 5V proxy.
 * @details Automotive KL15 = ignition-switched 12V.  Zion platform is powered via USB-C.
 *          Checks for under-voltage throttle flag (proxy for KL15 brownout).
 */
TestOutput ExternalConnectorTesting::testKl15PowerInput()
{
    return hal::zynq::skipped("the Kria carriers have no KL15 input");
}

/**
 * @brief ADENLR signals (Automotive Digital ENable/Link Redundancy) — GPIO proxy.
 */
TestOutput ExternalConnectorTesting::testAdenlrSignals()
{
    std::vector<std::string> data;
    data.push_back("=== ADENLR Signals (Zion platform GPIO proxy) ===");
    data.push_back("[INFO] ADENLR digital enable signals map to Zion platform GPIO header (40-pin)");

    bool gpioOk = ecPathExists(ZYNQ_GPIOCHIP_PATH);
    data.push_back(gpioOk ? "[PASS] GPIO chip " + std::string(ZYNQ_GPIOCHIP_PATH) + " present"
                          : "[WARN] GPIO chip not found");

    std::string gpioInfo = ecRunCmd("gpioinfo 2>/dev/null | head -6");
    data.push_back(gpioInfo.empty() ? "[INFO] gpioinfo not available" : "[INFO] " + gpioInfo);

    {
        TestOutput _out;
        _out.status = gpioOk ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = gpioOk ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief BCM-CAN interface (Body Control Module CAN bus) via SocketCAN.
 */
TestOutput ExternalConnectorTesting::testBcmCanInterface()
{
    std::vector<std::string> data;
    data.push_back("=== BCM CAN Interface (Zion platform SocketCAN can0) ===");
    data.push_back("[INFO] BCM-CAN requires MCP2515 HAT or SN65HVD230 on SPI bus");

    bool can0 = ecIfaceExists("can0");
    data.push_back(can0 ? "[PASS] can0 interface present" : "[INFO] can0 not found (add CAN HAT)");

    if (can0)
    {
        std::string canState = ecReadFile("/sys/class/net/can0/operstate");
        data.push_back("[INFO] can0 operstate: " + canState);
        std::string canStats = ecRunCmd("ip -details link show can0 2>/dev/null | tail -3");
        data.push_back("[INFO] can0 details:\n" + canStats);
    }
    {
        TestOutput _out;
        _out.status = can0 ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = can0 ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief VCU-CAN interface (Vehicle Control Unit CAN bus).
 */
TestOutput ExternalConnectorTesting::testVcuCanInterface()
{
    std::vector<std::string> data;
    data.push_back("=== VCU CAN Interface (Zion platform SocketCAN can1) ===");
    data.push_back("[INFO] VCU-CAN maps to second CAN interface (can1) if dual CAN HAT fitted");

    bool can1 = ecIfaceExists("can1");
    data.push_back(can1 ? "[PASS] can1 (VCU-CAN) present" : "[INFO] can1 not found");

    bool can0 = ecIfaceExists("can0");
    if (!can1 && can0)
        data.push_back("[INFO] can0 (BCM-CAN) present; can1 (VCU-CAN) requires dual-port CAN HAT");

    {
        TestOutput _out;
        _out.status = (can0 || can1) ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = (can0 || can1) ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Verify all connector pins continuity (GPIO loopback / I2C scan proxy).
 */
TestOutput ExternalConnectorTesting::testAllConnectorPinsContinuity()
{
    return hal::zynq::skipped("pin continuity needs a test fixture");
}

/**
 * @brief Connector retention force (mechanical — documented as N/A for software test).
 */
TestOutput ExternalConnectorTesting::testConnectorRetentionForce()
{
    return hal::zynq::skipped("retention force needs a force gauge");
}

/**
 * @brief Connector contact resistance (measured via 4-wire Kelvin probe — documented).
 */
TestOutput ExternalConnectorTesting::testConnectorContactResistance()
{
    return hal::zynq::skipped("needs a milliohm meter on the connector");
}

/**
 * @brief 12V ASIL QS-R power rail (N/A on Zion platform — not on this board).
 */
TestOutput ExternalConnectorTesting::test12vAsilQsRPower()
{
    return hal::zynq::skipped("the Kria carriers have no ASIL QS-R 12 V rail");
}

/**
 * @brief Connector mechanical integrity (visual inspection proxy — dmesg errors).
 */
TestOutput ExternalConnectorTesting::testConnectorMechanicalIntegrity()
{
    return hal::zynq::skipped("mechanical integrity needs inspection; an empty kernel log proves nothing");
}

/**
 * @brief Ethernet connector J703 (ETCL3) — maps to Zion platform eth0 GbE.
 */
TestOutput ExternalConnectorTesting::testEtcl3j703()
{
    return hal::zynq::skipped("the Zion carrier has no connector of this name");
}

/**
 * @brief Ethernet connector J704 (ETCL2) — proxy via second Ethernet if available.
 */
TestOutput ExternalConnectorTesting::testEtcl2j704()
{
    return hal::zynq::skipped("the Zion carrier has no connector of this name");
}

/**
 * @brief Ethernet connector J705 (ETC3) — proxy via USB-C/PCIe NIC.
 */
TestOutput ExternalConnectorTesting::testEtc3j705()
{
    return hal::zynq::skipped("the Zion carrier has no connector of this name");
}

/**
 * @brief Verify all Ethernet PHY connections (ethtool on all interfaces).
 */
TestOutput ExternalConnectorTesting::testAllEthernetPhyConnections()
{
    // J_ETH1 and J_ETH2 on the Zion carrier are PS GEM3 and GEM2.
    std::vector<std::string> data;
    int links = 0;
    const std::string net = hal::zynq::sysRoot() + "/class/net/";
    for (const auto& name : hal::zynq::listDir(net)) {
        if (hal::zynq::readLine(net + name + "/type") != "1" || !hal::zynq::isDirectory(net + name + "/device"))
            continue;
        const bool up = hal::zynq::readLine(net + name + "/carrier") == "1";
        data.push_back(name + (up ? ": link up" : ": link down"));
        links += up ? 1 : 0;
    }
    return hal::zynq::measured(links > 0, "no wired network port has a link", data);
}

/**
 * @brief CC1 connector J709 — CSI-2 camera connector 1 (Zion platform CAM1/CSI-2).
 */
TestOutput ExternalConnectorTesting::testCc1j709()
{
    return hal::zynq::skipped("the Zion carrier has no connector of this name");
}

/**
 * @brief CC2 connector J710 — CSI-2 camera connector 2 (Zion platform CAM0/CSI-2).
 */
TestOutput ExternalConnectorTesting::testCc2j710()
{
    return hal::zynq::skipped("the Zion carrier has no connector of this name");
}

/**
 * @brief CC3 connector J711 — display connector (Zion platform HDMI0 / DSI).
 */
TestOutput ExternalConnectorTesting::testCc3j711()
{
    return hal::zynq::skipped("the Zion carrier has no connector of this name");
}

/**
 * @brief CC4 connector J712 — secondary display (Zion platform HDMI1).
 */
TestOutput ExternalConnectorTesting::testCc4j712()
{
    return hal::zynq::skipped("the Zion carrier has no connector of this name");
}

/**
 * @brief SV (Surround View) connector — checks V4L2 multi-camera pipeline.
 */
TestOutput ExternalConnectorTesting::testSv()
{
    return hal::zynq::skipped("the Zion carrier has no connector of this name");
}

/**
 * @brief GNSS antenna connector — checks GNSS receiver availability.
 */
TestOutput ExternalConnectorTesting::testGnssAntCon()
{
    return hal::zynq::skipped("the Zion carrier has no GNSS antenna connector");
}

/**
 * @brief Ethernet debug connector — checks debug Ethernet (second NIC or USB NIC).
 */
TestOutput ExternalConnectorTesting::testEthdebugCon()
{
    return hal::zynq::skipped("the Zion carrier has no connector of this name");
}

/**
 * @brief Verify all connector pin assignments match the expected pinout table.
 */
TestOutput ExternalConnectorTesting::testAllConnectorPinAssignments()
{
    return hal::zynq::skipped("pin assignments cannot be read back from Linux");
}

/**
 * @brief Run all tests for this module
 * @return Vector of test results
 */
std::vector<TestResult> ExternalConnectorTesting::runAllTests()
{
    std::vector<TestResult> results;

    // Run testKl15PowerInput
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testKl15PowerInput();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testKl15PowerInput";
            _tr.test_id = "testKl15PowerInput";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testAdenlrSignals
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testAdenlrSignals();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testAdenlrSignals";
            _tr.test_id = "testAdenlrSignals";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testBcmCanInterface
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testBcmCanInterface();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testBcmCanInterface";
            _tr.test_id = "testBcmCanInterface";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testVcuCanInterface
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testVcuCanInterface();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testVcuCanInterface";
            _tr.test_id = "testVcuCanInterface";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testAllConnectorPinsContinuity
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testAllConnectorPinsContinuity();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testAllConnectorPinsContinuity";
            _tr.test_id = "testAllConnectorPinsContinuity";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testConnectorRetentionForce
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testConnectorRetentionForce();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testConnectorRetentionForce";
            _tr.test_id = "testConnectorRetentionForce";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testConnectorContactResistance
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testConnectorContactResistance();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testConnectorContactResistance";
            _tr.test_id = "testConnectorContactResistance";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run test12vAsilQsRPower
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = test12vAsilQsRPower();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "test12vAsilQsRPower";
            _tr.test_id = "test12vAsilQsRPower";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testConnectorMechanicalIntegrity
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testConnectorMechanicalIntegrity();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testConnectorMechanicalIntegrity";
            _tr.test_id = "testConnectorMechanicalIntegrity";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testEtcl3j703
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testEtcl3j703();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testEtcl3j703";
            _tr.test_id = "testEtcl3j703";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testEtcl2j704
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testEtcl2j704();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testEtcl2j704";
            _tr.test_id = "testEtcl2j704";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testEtc3j705
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testEtc3j705();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testEtc3j705";
            _tr.test_id = "testEtc3j705";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testAllEthernetPhyConnections
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testAllEthernetPhyConnections();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testAllEthernetPhyConnections";
            _tr.test_id = "testAllEthernetPhyConnections";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testCc1j709
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testCc1j709();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testCc1j709";
            _tr.test_id = "testCc1j709";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testCc2j710
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testCc2j710();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testCc2j710";
            _tr.test_id = "testCc2j710";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testCc3j711
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testCc3j711();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testCc3j711";
            _tr.test_id = "testCc3j711";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testCc4j712
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testCc4j712();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testCc4j712";
            _tr.test_id = "testCc4j712";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testSv
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testSv();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testSv";
            _tr.test_id = "testSv";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGnssAntCon
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGnssAntCon();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGnssAntCon";
            _tr.test_id = "testGnssAntCon";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testEthdebugCon
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testEthdebugCon();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testEthdebugCon";
            _tr.test_id = "testEthdebugCon";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testAllConnectorPinAssignments
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testAllConnectorPinAssignments();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testAllConnectorPinAssignments";
            _tr.test_id = "testAllConnectorPinAssignments";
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
std::vector<std::string> ExternalConnectorTesting::getAvailableTests()
{
    return {
        "testKl15PowerInput",
        "testAdenlrSignals",
        "testBcmCanInterface",
        "testVcuCanInterface",
        "testAllConnectorPinsContinuity",
        "testConnectorRetentionForce",
        "testConnectorContactResistance",
        "test12vAsilQsRPower",
        "testConnectorMechanicalIntegrity",
        "testEtcl3j703",
        "testEtcl2j704",
        "testEtc3j705",
        "testAllEthernetPhyConnections",
        "testCc1j709",
        "testCc2j710",
        "testCc3j711",
        "testCc4j712",
        "testSv",
        "testGnssAntCon",
        "testEthdebugCon",
        "testAllConnectorPinAssignments",
    };
}

/**
 * @brief Run a single test by name
 * @param testName Name of the test to run
 * @return Test result with timing
 */
TestResult ExternalConnectorTesting::runSingleTest(const std::string& testName)
{
    auto start = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "test not dispatched";

    if (testName == "test12vAsilQsRPower") {
        result = test12vAsilQsRPower();
    } else if (testName == "testKl15PowerInput") {
        result = testKl15PowerInput();
    } else if (testName == "testAdenlrSignals") {
        result = testAdenlrSignals();
    } else if (testName == "testBcmCanInterface") {
        result = testBcmCanInterface();
    } else if (testName == "testVcuCanInterface") {
        result = testVcuCanInterface();
    } else if (testName == "testAllConnectorPinsContinuity") {
        result = testAllConnectorPinsContinuity();
    } else if (testName == "testConnectorRetentionForce") {
        result = testConnectorRetentionForce();
    } else if (testName == "testConnectorContactResistance") {
        result = testConnectorContactResistance();
    } else if (testName == "testConnectorMechanicalIntegrity") {
        result = testConnectorMechanicalIntegrity();
    } else if (testName == "testEtcl3j703") {
        result = testEtcl3j703();
    } else if (testName == "testEtcl2j704") {
        result = testEtcl2j704();
    } else if (testName == "testEtc3j705") {
        result = testEtc3j705();
    } else if (testName == "testAllEthernetPhyConnections") {
        result = testAllEthernetPhyConnections();
    } else if (testName == "testCc1j709") {
        result = testCc1j709();
    } else if (testName == "testCc2j710") {
        result = testCc2j710();
    } else if (testName == "testCc3j711") {
        result = testCc3j711();
    } else if (testName == "testCc4j712") {
        result = testCc4j712();
    } else if (testName == "testSv") {
        result = testSv();
    } else if (testName == "testGnssAntCon") {
        result = testGnssAntCon();
    } else if (testName == "testEthdebugCon") {
        result = testEthdebugCon();
    } else if (testName == "testAllConnectorPinAssignments") {
        result = testAllConnectorPinAssignments();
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
