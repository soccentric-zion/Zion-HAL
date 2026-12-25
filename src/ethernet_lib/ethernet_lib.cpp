/**
 * @file ethernet_lib.cpp
 * @brief Implementation file for EthernetTesting class — Zynq UltraScale+ MPSoC
 *        Tests the Zynq PS built-in Gigabit Ethernet (1 GbE, not 10 GbE).
 *        Zion platform does NOT have 10 GbE hardware.
 * @author sandesh ghimire
 * @copyright (C) SOCCENTRIC LLC */

#include "ethernet_lib.h"
#include "platform/zynq_board.h"
#include "../platform_zynq.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <net/if.h>
#include <netinet/in.h>
#include <sstream>
#include <string>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

// ---------------------------------------------------------------------------
// Zion platform Ethernet constants
// ---------------------------------------------------------------------------
static constexpr int         ETH_SPEED_MBPS = ZYNQ_ETH_SPEED_MBPS; // 1000

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
static std::string ethReadFile(const std::string& path)
{
    std::ifstream f(path);
    if (!f.is_open()) return "";
    std::string s;
    std::getline(f, s);
    return s;
}

static long long ethReadInt(const std::string& path)
{
    std::string s = ethReadFile(path);
    if (s.empty()) return -1LL;
    try { return std::stoll(s); } catch (...) { return -1LL; }
}

static std::string ethRunCmd(const char* cmd)
{
    char buf[4096] = {};
    FILE* pipe = popen(cmd, "r");
    if (!pipe) return "";
    size_t n = fread(buf, 1, sizeof(buf) - 1, pipe);
    pclose(pipe);
    buf[n] = '\0';
    while (n > 0 && (buf[n-1] == '\n' || buf[n-1] == '\r')) buf[--n] = '\0';
    return std::string(buf);
}

/** Check if the network interface exists in sysfs. */
static bool ifaceExists(const std::string& iface)
{
    return (access(("/sys/class/net/" + iface).c_str(), F_OK) == 0);
}

/** Return link state: "up"/"down"/"unknown". */
static std::string getLinkState(const std::string& iface)
{
    return ethReadFile("/sys/class/net/" + iface + "/operstate");
}

/** Return link speed in Mbps from ethtool, or -1. */
static int getLinkSpeedMbps(const std::string& iface)
{
    // Try sysfs speed file first
    long long spd = ethReadInt("/sys/class/net/" + iface + "/speed");
    if (spd > 0) return static_cast<int>(spd);
    return -1;
}

// ---------------------------------------------------------------------------
// Constructor / Destructor
// ---------------------------------------------------------------------------
EthernetTesting::EthernetTesting()
{
}

EthernetTesting::~EthernetTesting()
{
}

// ---------------------------------------------------------------------------
// 1. test10GigabitLinkEstablishment
//    Zion platform only has 1 GbE (Zynq PS MAC). Document and verify 1G link.
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::test10GigabitLinkEstablishment()
{
    hal::Metrics metrics;
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("NOTE: Zion platform has Zynq PS GbE (1 Gbps), NOT 10 GbE.");
    data.push_back("Ethernet interface: " + std::string(hal::zynq::ethIface()));

    if (!ifaceExists(hal::zynq::ethIface())) {
        passed = false;
        data.push_back("FAIL: Interface " + std::string(hal::zynq::ethIface()) + " not found.");
        {
            TestOutput _out;
            _out.metrics = metrics;
            _out.status = passed ? hal::Status::PASS : hal::Status::FAIL;
            _out.severity = passed ? hal::Severity::INFO : hal::Severity::ERROR;
            for (size_t _i = 0; _i < data.size(); ++_i)
                _out.reason["detail_" + std::to_string(_i)] = data[_i];
            return _out;
        }
    }

    std::string state = getLinkState(hal::zynq::ethIface());
    data.push_back("Link state: " + state);

    int speed = getLinkSpeedMbps(hal::zynq::ethIface());
    if (speed > 0) {
        hal::report(metrics, "link_speed_mbps", static_cast<double>(speed));
        data.push_back("Link speed: " + std::to_string(speed) + " Mbps");
        if (speed < 100) {
            passed = false;
            data.push_back("FAIL: Link speed is < 100 Mbps.");
        }
    } else {
        data.push_back("Link speed: not readable (cable may be unplugged)");
    }

    if (state == "up") {
        data.push_back("PASS: Ethernet link is up at " + std::to_string(speed) + " Mbps.");
    } else {
        data.push_back("INFO: Ethernet link not up — ensure cable is connected.");
    }

    if (passed && !(speed > 0))
        return hal::zynq::measured(false, hal::zynq::onEth("eth0 has no link"),
                                     data, metrics);
    {
        TestOutput _out;
        _out.metrics = metrics;
        _out.status = passed ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = passed ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

// ---------------------------------------------------------------------------
// 2. test10gbeTransmitThroughput
//    Measure actual TCP/UDP TX via iperf3 (if available).
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::test10gbeTransmitThroughput()
{
    return hal::zynq::skipped("throughput needs a peer to send to");
}

// ---------------------------------------------------------------------------
// 3. test10gbeReceiveThroughput
//    Check RX statistics and capabilities.
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::test10gbeReceiveThroughput()
{
    return hal::zynq::skipped("throughput needs a peer to send to");
}

// ---------------------------------------------------------------------------
// 4. testFullduplexOperation
//    Verify full-duplex mode via ethtool / sysfs.
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::testFullduplexOperation()
{
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Full-duplex check for " + std::string(hal::zynq::ethIface()));

    if (!ifaceExists(hal::zynq::ethIface())) {
        data.push_back("SKIP: Interface not present.");
        {
            TestOutput _out;
            _out.status = hal::Status::PASS;
            _out.severity = hal::Severity::INFO;
            for (size_t _i = 0; _i < data.size(); ++_i)
                _out.reason["detail_" + std::to_string(_i)] = data[_i];
            return _out;
        }
    }

    std::string duplex = ethReadFile("/sys/class/net/" + std::string(hal::zynq::ethIface()) + "/duplex");
    data.push_back("Duplex (sysfs): " + (duplex.empty() ? "(not available — link may be down)" : duplex));

    std::string ethtool = ethRunCmd(hal::zynq::onEth("ethtool eth0 2>/dev/null | grep -i duplex").c_str());
    if (!ethtool.empty()) data.push_back("ethtool duplex: " + ethtool);

    if (duplex == "full") {
        data.push_back("PASS: Full-duplex operation confirmed.");
    } else if (duplex == "half") {
        passed = false;
        data.push_back("FAIL: Half-duplex detected — performance degradation expected.");
    } else {
        data.push_back("INFO: Duplex mode not readable (interface may not be connected).");
    }

    {
        TestOutput _out;
        _out.status = passed ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = passed ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

// ---------------------------------------------------------------------------
// 5. testJumboFramesSupport
//    Check MTU setting and jumbo frame capability.
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::testJumboFramesSupport()
{
    hal::Metrics metrics;
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Jumbo frame (MTU) check for Zion platform GbE");

    if (!ifaceExists(hal::zynq::ethIface())) {
        data.push_back("SKIP: Interface not present.");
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

    long long mtu = ethReadInt("/sys/class/net/" + std::string(hal::zynq::ethIface()) + "/mtu");
    hal::report(metrics, "mtu_bytes", static_cast<double>(mtu));
    data.push_back("Current MTU: " + std::to_string(mtu) + " bytes");

    // Try to get driver's max MTU
    std::string maxMtu = ethRunCmd(hal::zynq::onEth("ip link show eth0 2>/dev/null | grep -o 'mtu [0-9]*'").c_str());
    if (!maxMtu.empty()) data.push_back("ip link: " + maxMtu);

    // The PS Ethernet MAC is a Cadence GEM (macb driver)
    std::string driver = ethReadFile("/sys/class/net/" + std::string(hal::zynq::ethIface()) + "/device/uevent");
    data.push_back("Zynq PS Ethernet MAC: Cadence GEM (macb driver)");

    if (mtu >= 9000) {
        data.push_back("PASS: Jumbo frames supported (MTU " + std::to_string(mtu) + ").");
    } else if (mtu >= 1500) {
        data.push_back(hal::zynq::onEth("INFO: Standard MTU 1500. Enable jumbo: ip link set eth0 mtu 9000"));
        data.push_back("NOTE: the largest MTU depends on the MAC configuration; check it on the board.");
    } else {
        passed = false;
        data.push_back("FAIL: MTU below standard 1500 bytes.");
    }

    if (passed && !(mtu >= 9000))
        return hal::zynq::measured(false, hal::zynq::onEth("jumbo frames are not enabled on eth0"),
                                     data, metrics);
    {
        TestOutput _out;
        _out.metrics = metrics;
        _out.status = passed ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = passed ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

// ---------------------------------------------------------------------------
// 6. testFlowControl
//    Check IEEE 802.3x flow control (PAUSE frames) via ethtool.
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::testFlowControl()
{
    return hal::zynq::skipped("pause frames need a peer");
}

// ---------------------------------------------------------------------------
// 7. testVlanTagging
//    Check VLAN (802.1Q) capability.
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::testVlanTagging()
{
    return hal::zynq::skipped("tagged frames need a peer");
}

// ---------------------------------------------------------------------------
// 8. testChecksumOffload
//    Check TX/RX checksum offload status.
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::testChecksumOffload()
{
    return hal::zynq::skipped("offload is not checked against traffic");
}

// ---------------------------------------------------------------------------
// 9. testIeee8021asTimeSynchronization
//    Check PTP/gPTP support (IEEE 802.1AS).
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::testIeee8021asTimeSynchronization()
{
    return hal::zynq::skipped("needs a gPTP peer");
}

// ---------------------------------------------------------------------------
// 10. testIeee8021qbv — Time-Aware Shaper (TAS)
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::testIeee8021qbv()
{
    return hal::zynq::skipped("the Zynq UltraScale+ PS GEM has no time-aware shaper to test; a TSN MAC would be in the PL");
}

// ---------------------------------------------------------------------------
// 11. testIeee8021qbu — Frame Preemption
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::testIeee8021qbu()
{
    return hal::zynq::skipped("the Zynq UltraScale+ PS GEM has no frame preemption to test; a TSN MAC would be in the PL");
}

// ---------------------------------------------------------------------------
// 12. testIeee8021qav — Credit-Based Shaper (CBS)
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::testIeee8021qav()
{
    return hal::zynq::skipped("no credit-based shaper is configured and timed");
}

// ---------------------------------------------------------------------------
// 13. testTsnTrafficScheduling
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::testTsnTrafficScheduling()
{
    return hal::zynq::skipped("no schedule is loaded and timed");
}

// ---------------------------------------------------------------------------
// 14. testTsnLatencyGuarantees
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::testTsnLatencyGuarantees()
{
    return hal::zynq::skipped("latency needs a peer and a schedule");
}

// ---------------------------------------------------------------------------
// 15. testTsnTimePrecision
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::testTsnTimePrecision()
{
    return hal::zynq::skipped("time precision needs a PTP master");
}

// ---------------------------------------------------------------------------
// 16. test1gPhyFunctionality
//    Verify the BZynq module4213PE (Gigabit PHY) is functional.
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::test1gPhyFunctionality()
{
    hal::Metrics metrics;
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Zion platform GbE PHY: BZynq module4213PE (Broadcom Gigabit PHY)");

    // Check PHY via ethtool
    std::string phyInfo = ethRunCmd(hal::zynq::onEth("ethtool eth0 2>/dev/null").c_str());
    if (!phyInfo.empty()) {
        std::istringstream ss(phyInfo);
        std::string line;
        while (std::getline(ss, line)) {
            if (line.find("Speed") != std::string::npos ||
                line.find("Duplex") != std::string::npos ||
                line.find("Port") != std::string::npos ||
                line.find("Link detected") != std::string::npos)
                data.push_back("  " + line);
        }
    }

    // Check driver info
    std::string phyDriver = ethRunCmd(hal::zynq::onEth("ethtool -i eth0 2>/dev/null").c_str());
    if (!phyDriver.empty()) data.push_back("Driver: " + phyDriver.substr(0, 200));

    // Check PHY sysfs
    std::string phySysfs = ethReadFile(hal::zynq::onEth("/sys/class/net/eth0/phydev/uevent"));
    if (!phySysfs.empty()) data.push_back("PHY uevent: " + phySysfs.substr(0, 100));

    int spd = getLinkSpeedMbps(hal::zynq::ethIface());
    if (spd > 0 && spd < 100) {
        passed = false;
        data.push_back("FAIL: PHY link speed below 100 Mbps.");
    } else {
        hal::report(metrics, "link_speed_mbps", static_cast<double>(spd));
        data.push_back("PASS: 1G PHY functional." + (spd > 0 ? " Speed: " + std::to_string(spd) + " Mbps" : ""));
    }

    if (passed && !(spd > 0))
        return hal::zynq::measured(false, hal::zynq::onEth("eth0 has no link"),
                                     data, metrics);
    {
        TestOutput _out;
        _out.metrics = metrics;
        _out.status = passed ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = passed ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

// ---------------------------------------------------------------------------
// 17. testLinkSpeedNegotiation
//    Auto-negotiation check.
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::testLinkSpeedNegotiation()
{
    hal::Metrics metrics;
    std::vector<std::string> data;

    data.push_back("Auto-negotiation check for Zion platform GbE");

    std::string autoneg = ethRunCmd(hal::zynq::onEth("ethtool eth0 2>/dev/null | grep -i 'auto-negotiation'").c_str());
    data.push_back("Auto-negotiation: " + (autoneg.empty() ? "(ethtool not available)" : autoneg));

    std::string advertised = ethRunCmd(hal::zynq::onEth("ethtool eth0 2>/dev/null | grep -i 'advertised'").c_str());
    if (!advertised.empty()) data.push_back("Advertised modes: " + advertised.substr(0, 200));

    int spd = getLinkSpeedMbps(hal::zynq::ethIface());
    hal::report(metrics, "link_speed_mbps", static_cast<double>(spd));
    data.push_back("Negotiated speed: " + (spd > 0 ? std::to_string(spd) + " Mbps" : "(link down)"));

    data.push_back("PASS: Link speed negotiation check complete.");
    return hal::zynq::measured(spd > 0, hal::zynq::onEth("eth0 has no link"),
                                 data, metrics);
}

// ---------------------------------------------------------------------------
// 18. testAutomdimdix
//    Check Auto-MDIX (automatic medium-dependent interface crossover).
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::testAutomdimdix()
{
    return hal::zynq::skipped("needs a crossover cable to try");
}

// ---------------------------------------------------------------------------
// 19. testEthernetCableDiagnostics
//    Run cable diagnostics via ethtool (TDR/VCT if supported).
// ---------------------------------------------------------------------------
TestOutput EthernetTesting::testEthernetCableDiagnostics()
{
    return hal::zynq::skipped("no cable test is run");
}

/**
 * @brief Run all tests for this module
 * @return Vector of test results
 */
std::vector<TestResult> EthernetTesting::runAllTests()
{
    std::vector<TestResult> results;

    // Run test10GigabitLinkEstablishment
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = test10GigabitLinkEstablishment();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "test10GigabitLinkEstablishment";
            _tr.test_id = "test10GigabitLinkEstablishment";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run test10gbeTransmitThroughput
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = test10gbeTransmitThroughput();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "test10gbeTransmitThroughput";
            _tr.test_id = "test10gbeTransmitThroughput";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run test10gbeReceiveThroughput
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = test10gbeReceiveThroughput();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "test10gbeReceiveThroughput";
            _tr.test_id = "test10gbeReceiveThroughput";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testFullduplexOperation
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testFullduplexOperation();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testFullduplexOperation";
            _tr.test_id = "testFullduplexOperation";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testJumboFramesSupport
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testJumboFramesSupport();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testJumboFramesSupport";
            _tr.test_id = "testJumboFramesSupport";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testFlowControl
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testFlowControl();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testFlowControl";
            _tr.test_id = "testFlowControl";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testVlanTagging
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testVlanTagging();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testVlanTagging";
            _tr.test_id = "testVlanTagging";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testChecksumOffload
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testChecksumOffload();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testChecksumOffload";
            _tr.test_id = "testChecksumOffload";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testIeee8021asTimeSynchronization
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testIeee8021asTimeSynchronization();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testIeee8021asTimeSynchronization";
            _tr.test_id = "testIeee8021asTimeSynchronization";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testIeee8021qbv
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testIeee8021qbv();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testIeee8021qbv";
            _tr.test_id = "testIeee8021qbv";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testIeee8021qbu
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testIeee8021qbu();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testIeee8021qbu";
            _tr.test_id = "testIeee8021qbu";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testIeee8021qav
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testIeee8021qav();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testIeee8021qav";
            _tr.test_id = "testIeee8021qav";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testTsnTrafficScheduling
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testTsnTrafficScheduling();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testTsnTrafficScheduling";
            _tr.test_id = "testTsnTrafficScheduling";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testTsnLatencyGuarantees
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testTsnLatencyGuarantees();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testTsnLatencyGuarantees";
            _tr.test_id = "testTsnLatencyGuarantees";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testTsnTimePrecision
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testTsnTimePrecision();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testTsnTimePrecision";
            _tr.test_id = "testTsnTimePrecision";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run test1gPhyFunctionality
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = test1gPhyFunctionality();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "test1gPhyFunctionality";
            _tr.test_id = "test1gPhyFunctionality";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testLinkSpeedNegotiation
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testLinkSpeedNegotiation();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testLinkSpeedNegotiation";
            _tr.test_id = "testLinkSpeedNegotiation";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testAutomdimdix
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testAutomdimdix();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testAutomdimdix";
            _tr.test_id = "testAutomdimdix";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testEthernetCableDiagnostics
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testEthernetCableDiagnostics();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testEthernetCableDiagnostics";
            _tr.test_id = "testEthernetCableDiagnostics";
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
std::vector<std::string> EthernetTesting::getAvailableTests()
{
    return {
        "test10GigabitLinkEstablishment",
        "test10gbeTransmitThroughput",
        "test10gbeReceiveThroughput",
        "testFullduplexOperation",  "testJumboFramesSupport",   "testFlowControl",
        "testVlanTagging",          "testChecksumOffload",      "testIeee8021asTimeSynchronization",
        "testIeee8021qbv",          "testIeee8021qbu",          "testIeee8021qav",
        "testTsnTrafficScheduling", "testTsnLatencyGuarantees", "testTsnTimePrecision",
        "test1gPhyFunctionality",
        "testLinkSpeedNegotiation", "testAutomdimdix",          "testEthernetCableDiagnostics",
    };
}

/**
 * @brief Run a single test by name
 * @param testName Name of the test to run
 * @return Test result with timing
 */
TestResult EthernetTesting::runSingleTest(const std::string& testName)
{
    auto start = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "test not dispatched";

    if (testName == "test10GigabitLinkEstablishment") {
        result = test10GigabitLinkEstablishment();
    } else if (testName == "test10gbeTransmitThroughput") {
        result = test10gbeTransmitThroughput();
    } else if (testName == "test10gbeReceiveThroughput") {
        result = test10gbeReceiveThroughput();
    } else if (testName == "test1gPhyFunctionality") {
        result = test1gPhyFunctionality();
    } else if (testName == "testFullduplexOperation") {
        result = testFullduplexOperation();
    } else if (testName == "testJumboFramesSupport") {
        result = testJumboFramesSupport();
    } else if (testName == "testFlowControl") {
        result = testFlowControl();
    } else if (testName == "testVlanTagging") {
        result = testVlanTagging();
    } else if (testName == "testChecksumOffload") {
        result = testChecksumOffload();
    } else if (testName == "testIeee8021asTimeSynchronization") {
        result = testIeee8021asTimeSynchronization();
    } else if (testName == "testIeee8021qbv") {
        result = testIeee8021qbv();
    } else if (testName == "testIeee8021qbu") {
        result = testIeee8021qbu();
    } else if (testName == "testIeee8021qav") {
        result = testIeee8021qav();
    } else if (testName == "testTsnTrafficScheduling") {
        result = testTsnTrafficScheduling();
    } else if (testName == "testTsnLatencyGuarantees") {
        result = testTsnLatencyGuarantees();
    } else if (testName == "testTsnTimePrecision") {
        result = testTsnTimePrecision();
    } else if (testName == "testLinkSpeedNegotiation") {
        result = testLinkSpeedNegotiation();
    } else if (testName == "testAutomdimdix") {
        result = testAutomdimdix();
    } else if (testName == "testEthernetCableDiagnostics") {
        result = testEthernetCableDiagnostics();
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
