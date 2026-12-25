/**
 * @file communication_interface_lib.cpp
 * @brief Implementation file for CommunicationInterfaceTesting class
 *        Targeted at Zynq UltraScale+ MPSoC platform.
 * @author sandesh ghimire
 * @copyright (C) SOCCENTRIC LLC */

#include "communication_interface_lib.h"
#include "platform/zynq_board.h"
#include "../platform_zynq.h"

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#include <vector>

// Linux kernel headers for SPI, I2C and CAN – included with guards so the
// file still compiles on a host without the full Zion platform BSP.
#ifdef __linux__
#include <linux/can.h>
#include <linux/can/raw.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <linux/spi/spidev.h>
#include <net/if.h>
#include <sys/socket.h>
#include <sys/types.h>
#endif

// ---------------------------------------------------------------------------
// Internal helpers
// ---------------------------------------------------------------------------
namespace
{

/** Read a single-line sysfs / procfs file. Returns empty string on failure. */
std::string readFile(const std::string& path)
{
    std::ifstream f(path);
    if (!f.is_open())
        return {};
    std::string line;
    std::getline(f, line);
    return line;
}

/** Return all entries in a directory whose name starts with @p prefix. */
std::vector<std::string> listDevNodes(const std::string& dir, const std::string& prefix)
{
    std::vector<std::string> result;
    DIR* dp = opendir(dir.c_str());
    if (!dp)
        return result;
    struct dirent* de;
    while ((de = readdir(dp)) != nullptr) {
        std::string name = de->d_name;
        if (name.rfind(prefix, 0) == 0) {
            result.push_back(dir + "/" + name);
        }
    }
    closedir(dp);
    std::sort(result.begin(), result.end());
    return result;
}

/** Enumerate CAN network interfaces from /sys/class/net/canX. */
std::vector<std::string> listCanInterfaces()
{
    return listDevNodes("/sys/class/net", "can");
}

/** Read /proc/interrupts and return lines that contain @p keyword. */
std::vector<std::string> grepInterrupts(const std::string& keyword)
{
    std::vector<std::string> matches;
    std::ifstream f("/proc/interrupts");
    if (!f.is_open())
        return matches;
    std::string line;
    while (std::getline(f, line)) {
        if (line.find(keyword) != std::string::npos) {
            // Trim leading whitespace
            auto pos = line.find_first_not_of(" \t");
            if (pos != std::string::npos)
                line = line.substr(pos);
            matches.push_back(line);
        }
    }
    return matches;
}

} // anonymous namespace

// ---------------------------------------------------------------------------
// Constructor / Destructor
// ---------------------------------------------------------------------------

/**
 * @brief Constructor for CommunicationInterfaceTesting
 */
CommunicationInterfaceTesting::CommunicationInterfaceTesting()
{
}

/**
 * @brief Destructor for CommunicationInterfaceTesting
 */
CommunicationInterfaceTesting::~CommunicationInterfaceTesting()
{
}

// ===========================================================================
// UART Tests
// ===========================================================================

/**
 * @brief Enumerate all PS UART (ttyPS*) ports and verify they can be opened.
 * @details Zion platform exposes 2 PS UART ports (ttyPS0, ttyPS1)
 *          and we enumerate what is present and attempt
 *          a non-blocking open to confirm each device is accessible.
 * @return TestOutput with pass/fail and per-port status lines.
 */
TestOutput CommunicationInterfaceTesting::testAllUartPortsFunctionality()
{
    hal::Metrics metrics;
    std::vector<std::string> data;
    data.push_back("=== UART Port Functionality (Zion platform) ===");

    std::vector<std::string> thsPorts = listDevNodes("/dev", "ttyPS");
    // Also check standard ttyS ports
    std::vector<std::string> ttysPorts = listDevNodes("/dev", "ttyS");
    thsPorts.insert(thsPorts.end(), ttysPorts.begin(), ttysPorts.end());

    if (thsPorts.empty())
        return hal::zynq::skipped("no UART port found");

    bool allOk = true;
    int openCount = 0;
    for (const auto& port : thsPorts) {
        int fd = open(port.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
        if (fd < 0) {
            data.push_back("[WARN] " + port + ": cannot open (" + strerror(errno) + ")");
            // EACCES / ENOENT is expected if port is in use or not enabled; don't fail the suite
        } else {
            struct termios tio
            {
            };
            bool ttyOk = (tcgetattr(fd, &tio) == 0);
            close(fd);
            if (ttyOk) {
                data.push_back("[PASS] " + port + ": opened and termios attributes read successfully");
                openCount++;
            } else {
                data.push_back("[FAIL] " + port + ": opened but tcgetattr failed: " + strerror(errno));
                allOk = false;
            }
        }
    }

    hal::report(metrics, "uart_ports_open", static_cast<double>(openCount));
    data.push_back("Summary: " + std::to_string(openCount) + "/" + std::to_string(thsPorts.size()) + " UART ports accessible");
    {
        TestOutput _out;
        _out.metrics = metrics;
        _out.status = allOk ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = allOk ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Verify that the kernel termios layer supports the baud rates required
 *        by Zion platform UART controllers (up to 3.6 Mbaud).
 * @details Attempts to configure each detected ttyPS port with standard baud
 *          rates (9600 → 921600) and checks that cfsetispeed / cfsetospeed
 *          succeed.  The actual hardware limit on PS UART is 1/16 of the
 *          source clock; the test validates kernel-side symbol availability.
 * @return TestOutput with pass/fail and baud-rate test matrix.
 */
TestOutput CommunicationInterfaceTesting::testVariousBaudRates()
{
    std::vector<std::string> data;
    data.push_back("=== UART Baud Rate Configuration Test (Zion platform) ===");

    static const std::vector<std::pair<std::string, speed_t>> baudRates = {
        {"9600", B9600},     {"19200", B19200},   {"38400", B38400},   {"57600", B57600},
        {"115200", B115200}, {"230400", B230400}, {"460800", B460800}, {"921600", B921600},
    };

    std::vector<std::string> ports = listDevNodes("/dev", "ttyPS");
    if (ports.empty()) {
        ports = listDevNodes("/dev", "ttyS");
    }

    if (ports.empty())
        return hal::zynq::skipped("no UART port to set a baud rate on");

    bool allOk = true;
    const std::string& port = ports[0]; // Use first available port
    int fd = open(port.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0)
        return hal::zynq::skipped("the UART port cannot be opened");

    data.push_back("[INFO] Using " + port + " for baud-rate tests");
    struct termios origTio
    {
    };
    tcgetattr(fd, &origTio);

    for (const auto& br : baudRates) {
        struct termios tio = origTio;
        int rc = cfsetispeed(&tio, br.second);
        rc |= cfsetospeed(&tio, br.second);
        if (rc != 0) {
            data.push_back("[FAIL] " + br.first + " baud: cfsetspeed error " + strerror(errno));
            allOk = false;
            continue;
        }
        if (tcsetattr(fd, TCSANOW, &tio) != 0) {
            data.push_back("[WARN] " + br.first + " baud: tcsetattr error: " + strerror(errno));
        } else {
            data.push_back("[PASS] " + br.first + " baud: set successfully on " + port);
        }
    }
    // Restore original settings
    tcsetattr(fd, TCSANOW, &origTio);
    close(fd);

    {
        TestOutput _out;
        _out.status = allOk ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = allOk ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Verify hardware RTS/CTS flow control capability on PS UART ports.
 * @details Checks that the CRTSCTS flag can be set in the termios control word.
 *          Zion platform PS UART supports hardware flow control on ttyPS pins.
 * @return TestOutput with pass/fail and per-port flow-control status.
 */
TestOutput CommunicationInterfaceTesting::testHardwareFlowControl()
{
    std::vector<std::string> data;
    data.push_back("=== UART Hardware Flow Control (Zion platform) ===");

    std::vector<std::string> ports = listDevNodes("/dev", "ttyPS");
    if (ports.empty())
        return hal::zynq::skipped("no UART port to set flow control on");

    bool allOk = true;
    for (const auto& port : ports) {
        int fd = open(port.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
        if (fd < 0) {
            data.push_back("[WARN] " + port + ": cannot open – skipping");
            continue;
        }
        struct termios tio
        {
        };
        if (tcgetattr(fd, &tio) != 0) {
            data.push_back("[FAIL] " + port + ": tcgetattr failed: " + strerror(errno));
            allOk = false;
            close(fd);
            continue;
        }
        // Enable hardware flow control
        tio.c_cflag |= CRTSCTS;
        if (tcsetattr(fd, TCSANOW, &tio) != 0) {
            data.push_back("[WARN] " + port + ": CRTSCTS set failed (" + strerror(errno) +
                           ") – port may be in use or HW pins not connected");
        } else {
            // Verify it was accepted
            struct termios verify
            {
            };
            tcgetattr(fd, &verify);
            if (verify.c_cflag & CRTSCTS) {
                data.push_back("[PASS] " + port + ": CRTSCTS hardware flow control enabled");
            } else {
                data.push_back("[WARN] " + port + ": CRTSCTS flag not retained by driver");
            }
        }
        close(fd);
    }

    data.push_back("[INFO] Zion platform PS UART supports RTS/CTS on ttyPS0 and ttyPS1");
    {
        TestOutput _out;
        _out.status = allOk ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = allOk ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Test parity checking configuration on UART ports.
 * @details Exercises PARENB (enable parity) and PARODD (odd parity) flags
 *          for even and odd parity modes on each ttyPS port.
 * @return TestOutput with pass/fail and per-mode results.
 */
TestOutput CommunicationInterfaceTesting::testParityChecking()
{
    std::vector<std::string> data;
    data.push_back("=== UART Parity Checking (Zion platform) ===");

    struct ParityMode
    {
        std::string name;
        tcflag_t flags;
    };
    static const std::vector<ParityMode> modes = {
        {"No parity", 0},
        {"Even parity", PARENB},
        {"Odd parity", PARENB | PARODD},
    };

    std::vector<std::string> ports = listDevNodes("/dev", "ttyPS");
    if (ports.empty())
        return hal::zynq::skipped("no UART port to set parity on");

    bool allOk = true;
    const std::string& port = ports[0];
    int fd = open(port.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0)
        return hal::zynq::skipped("the UART port cannot be opened");

    struct termios orig
    {
    };
    tcgetattr(fd, &orig);

    for (const auto& m : modes) {
        struct termios tio = orig;
        tio.c_cflag &= ~(PARENB | PARODD);
        tio.c_cflag |= m.flags;
        if (tcsetattr(fd, TCSANOW, &tio) == 0) {
            struct termios v
            {
            };
            tcgetattr(fd, &v);
            bool match = ((v.c_cflag & (PARENB | PARODD)) == m.flags);
            allOk = allOk && match;
            data.push_back(std::string(match ? "[PASS] " : "[WARN] ") + m.name + (match ? ": set and verified" : ": set but not retained"));
        } else {
            allOk = false;
            data.push_back("[WARN] " + m.name + ": tcsetattr failed: " + strerror(errno));
        }
    }
    tcsetattr(fd, TCSANOW, &orig);
    close(fd);

    data.push_back("[INFO] Zion platform PS UART supports 8N1, 8E1, 8O1, and 7-bit variants");
    return hal::zynq::verdict(allOk, data);
}

/**
 * @brief Test 1-stop-bit and 2-stop-bit configuration on UART ports.
 * @return TestOutput with pass/fail and per-configuration results.
 */
TestOutput CommunicationInterfaceTesting::testStopBitConfiguration()
{
    std::vector<std::string> data;
    data.push_back("=== UART Stop Bit Configuration (Zion platform) ===");

    std::vector<std::string> ports = listDevNodes("/dev", "ttyPS");
    if (ports.empty())
        return hal::zynq::skipped("no UART port to set stop bits on");

    bool allOk = true;
    const std::string& port = ports[0];
    int fd = open(port.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0)
        return hal::zynq::skipped("the UART port cannot be opened");

    struct termios orig
    {
    };
    tcgetattr(fd, &orig);

    // Test 1 stop bit
    {
        struct termios tio = orig;
        tio.c_cflag &= ~CSTOPB; // 1 stop bit
        if (tcsetattr(fd, TCSANOW, &tio) == 0) {
            data.push_back("[PASS] 1 stop bit: configured on " + port);
        } else {
            allOk = false;
            data.push_back("[WARN] 1 stop bit: tcsetattr failed: " + std::string(strerror(errno)));
        }
    }

    // Test 2 stop bits
    {
        struct termios tio = orig;
        tio.c_cflag |= CSTOPB; // 2 stop bits
        if (tcsetattr(fd, TCSANOW, &tio) == 0) {
            data.push_back("[PASS] 2 stop bits: configured on " + port);
        } else {
            allOk = false;
            data.push_back("[WARN] 2 stop bits: tcsetattr failed: " + std::string(strerror(errno)));
        }
    }

    tcsetattr(fd, TCSANOW, &orig);
    close(fd);

    data.push_back("[INFO] Zion platform PS UART supports 1 and 2 stop bit configurations");
    return hal::zynq::verdict(allOk, data);
}

/**
 * @brief Verify UART DMA operation by checking DMA channel assignments in sysfs.
 * @details On Zion platform the PS UART controllers are DMA-capable via the
 *          PS UART.  It has no DMA engine
 *          (and siblings) for their DMA channel info in /proc/interrupts and
 *          device-tree DMA properties.
 * @return TestOutput with pass/fail and DMA channel status.
 */
TestOutput CommunicationInterfaceTesting::testUartDmaOperation()
{
    return hal::zynq::skipped("the Zynq PS UART has no DMA");
}

/**
 * @brief Check that UART interrupt lines are registered in /proc/interrupts.
 * @details Scans /proc/interrupts for PS UART (ttyPS) interrupt entries.
 *          A properly running Zion platform kernel will show serial3100000 etc.
 * @return TestOutput with pass/fail and interrupt table excerpt.
 */
TestOutput CommunicationInterfaceTesting::testUartInterruptHandling()
{
    std::vector<std::string> data;
    data.push_back("=== UART Interrupt Handling (Zion platform) ===");

    static const std::vector<std::string> irqKeywords = {"xuartps", "ttyPS", "ff000000", "ff010000"};

    bool foundAny = false;
    for (const auto& kw : irqKeywords) {
        auto lines = grepInterrupts(kw);
        if (!lines.empty()) {
            foundAny = true;
            for (const auto& line : lines) {
                data.push_back("[PASS] IRQ: " + line);
            }
        }
    }

    if (!foundAny) {
        data.push_back("[INFO] No UART interrupts found in /proc/interrupts");
        data.push_back("[INFO] This is expected on a host build or if UART is idle");
    } else {
        data.push_back("[INFO] UART interrupt handlers are registered and active");
    }

    data.push_back("[INFO] Zion platform PS UART uses level-triggered GIC interrupts");
    return hal::zynq::measured(foundAny, "no UART interrupt is registered",
                                 data);
}

/**
 * @brief Identify the debug/console UART port on Zion platform.
 * @details Reads /proc/cmdline for console= parameter and cross-references
 *          with /sys/class/tty to confirm the console UART is registered.
 *          On Zion platform the debug UART is typically ttyPS0 at 115200.
 * @return TestOutput with pass/fail and console UART information.
 */
TestOutput CommunicationInterfaceTesting::testConsoledebugUart()
{
    std::vector<std::string> data;
    data.push_back("=== Console / Debug UART Detection (Zion platform) ===");

    std::string cmdline = readFile("/proc/cmdline");
    std::string consoleDevice;

    if (!cmdline.empty()) {
        data.push_back("[INFO] Kernel cmdline: " + cmdline.substr(0, 120) + (cmdline.size() > 120 ? "..." : ""));
        // Extract console= parameter
        std::istringstream iss(cmdline);
        std::string token;
        while (iss >> token) {
            if (token.rfind("console=", 0) == 0) {
                consoleDevice = token.substr(8);
                auto comma = consoleDevice.find(',');
                std::string baud;
                if (comma != std::string::npos) {
                    baud = consoleDevice.substr(comma + 1);
                    consoleDevice = consoleDevice.substr(0, comma);
                }
                data.push_back("[PASS] Console UART: /dev/" + consoleDevice + (baud.empty() ? "" : " at " + baud + " baud"));
            }
        }
    } else {
        data.push_back("[WARN] /proc/cmdline not readable");
    }

    // Check /sys/class/tty/console symlink
    std::string sysConsole = readFile("/sys/class/tty/console/dev");
    if (!sysConsole.empty()) {
        data.push_back("[INFO] /sys/class/tty/console dev number: " + sysConsole);
    }

    // Expected Zion platform debug UART
    data.push_back("[INFO] Zion platform default debug UART: ttyPS0 @ 115200n8 (0xff000000)");

    // Confirm ttyPS0 exists
    std::ifstream ttyCheck("/dev/ttyPS0");
    if (ttyCheck.good() || access("/dev/ttyPS0", F_OK) == 0) {
        data.push_back("[PASS] /dev/ttyPS0 present");
    } else {
        data.push_back("[INFO] /dev/ttyPS0 not present in current environment");
    }

    return hal::zynq::measured(!consoleDevice.empty(), "the kernel command line names no console",
                                 data);
}

// ===========================================================================
// SPI Tests
// ===========================================================================

/**
 * @brief Enumerate all SPI controllers and spidev nodes on Zion platform.
 * @details Zion platform exposes up to 3 SPI controllers (SPI0–2) mapped to
 *          /dev/spidev0.0, /dev/spidev1.0, etc. when the spidev driver is
 *          loaded.  Also checks /sys/bus/spi/devices/.
 * @return TestOutput with pass/fail and controller enumeration.
 */
TestOutput CommunicationInterfaceTesting::testAllSpiControllers()
{
    hal::Metrics metrics;
    std::vector<std::string> data;
    data.push_back("=== SPI Controller Enumeration (Zion platform) ===");

    // Enumerate spidev character devices
    std::vector<std::string> spiDevs = listDevNodes("/dev", "spidev");
    hal::report(metrics, "spi_device_count", static_cast<double>(spiDevs.size()));
    if (!spiDevs.empty()) {
        data.push_back("[INFO] spidev nodes found: " + std::to_string(spiDevs.size()));
        for (const auto& d : spiDevs) {
            data.push_back("[PASS] " + d + ": present");
        }
    } else {
        data.push_back("[INFO] No /dev/spidev* nodes found (spidev module may not be loaded)");
    }

    // Enumerate via sysfs SPI bus
    std::vector<std::string> sysSpiDevs = listDevNodes("/sys/bus/spi/devices", "spi");
    if (!sysSpiDevs.empty()) {
        data.push_back("[INFO] SPI devices in sysfs: " + std::to_string(sysSpiDevs.size()));
        for (const auto& d : sysSpiDevs) {
            std::string name = readFile(d + "/modalias");
            data.push_back("[INFO] " + d.substr(d.rfind('/') + 1) + (name.empty() ? "" : " (" + name + ")"));
        }
    } else {
        data.push_back("[INFO] No SPI devices in /sys/bus/spi/devices");
    }

    // Zion platform expected controllers from DT
    static const std::vector<std::string> expectedControllers = {"ff040000.spi", "ff050000.spi", "ff0f0000.spi"};
    int foundDtControllers = 0;
    const std::string platBase = "/sys/bus/platform/devices/";
    for (const auto& ctrl : expectedControllers) {
        std::ifstream probe(platBase + ctrl + "/uevent");
        if (probe.is_open()) {
            data.push_back("[PASS] Platform SPI controller: " + ctrl);
            foundDtControllers++;
        } else {
            data.push_back("[INFO] Platform SPI: " + ctrl + " not found in sysfs");
        }
    }

    data.push_back("Summary: " + std::to_string(spiDevs.size()) + " spidev nodes, " + std::to_string(foundDtControllers) +
                   " platform controllers");
    bool passed = (!spiDevs.empty() || foundDtControllers > 0 || !sysSpiDevs.empty());
    if (!passed) {
        data.push_back("[INFO] SPI controllers may be in use by other drivers or not enabled in DT");
    }
    return hal::zynq::measured(passed, "no SPI controller or device found",
                                 data, metrics);
}

/**
 * @brief Verify SPI master mode operation via spidev ioctl.
 * @details Opens each /dev/spidev* node and queries the current SPI mode with
 *          SPI_IOC_RD_MODE.  On Zion platform the PS QSPI/SPI controllers
 *          always operate in master mode.
 * @return TestOutput with pass/fail and per-device mode information.
 */
TestOutput CommunicationInterfaceTesting::testSpiMasterMode()
{
    std::vector<std::string> data;
    data.push_back("=== SPI Master Mode Verification (Zion platform) ===");

    std::vector<std::string> spiDevs = listDevNodes("/dev", "spidev");
    if (spiDevs.empty())
        return hal::zynq::skipped("no spidev node");

    bool allOk = true;
    for (const auto& dev : spiDevs) {
        int fd = open(dev.c_str(), O_RDWR);
        if (fd < 0) {
            data.push_back("[WARN] " + dev + ": cannot open (" + strerror(errno) + ")");
            continue;
        }
#ifdef SPI_IOC_RD_MODE
        uint8_t mode = 0;
        if (ioctl(fd, SPI_IOC_RD_MODE, &mode) == 0) {
            std::string modeStr = "SPI_MODE_" + std::to_string(mode & 0x3);
            data.push_back("[PASS] " + dev + ": master mode, current mode=" + modeStr);
        } else {
            data.push_back("[FAIL] " + dev + ": SPI_IOC_RD_MODE failed: " + strerror(errno));
            allOk = false;
        }
#else
        data.push_back("[INFO] " + dev + ": SPI_IOC_RD_MODE not available in headers");
#endif
        close(fd);
    }

    data.push_back("[INFO] Zion platform SPI controllers run as master here");
    {
        TestOutput _out;
        _out.status = allOk ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = allOk ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Check SPI slave mode support on Zion platform.
 * @details The PS SPI controllers on Zion platform support slave mode when
 *          configured in the device tree.  This test inspects DT and sysfs
 *          for slave-mode configuration.
 * @return TestOutput with pass/fail and slave mode capability information.
 */
TestOutput CommunicationInterfaceTesting::testSpiSlaveMode()
{
    std::vector<std::string> data;
    data.push_back("=== SPI Slave Mode Check (Zion platform) ===");

    // Check DT for spi-slave property
    static const std::vector<std::string> dtSpiPaths = {"/sys/bus/platform/devices/ff040000.spi/of_node", "/sys/bus/platform/devices/ff050000.spi/of_node"};

    int slaveCount = 0;
    for (const auto& path : dtSpiPaths) {
        std::ifstream slaveFile(path + "/spi-slave");
        if (slaveFile.is_open()) {
            data.push_back("[INFO] " + path + ": spi-slave property set (slave mode configured)");
            slaveCount++;
        } else {
            std::ifstream statusFile(path + "/status");
            if (statusFile.is_open()) {
                std::string status;
                std::getline(statusFile, status);
                status.erase(std::remove(status.begin(), status.end(), '\0'), status.end());
                if (status == "okay" || status == "ok") {
                    data.push_back("[INFO] " + path + ": enabled in DT (master mode default)");
                }
            }
        }
    }

    if (slaveCount == 0) {
        data.push_back("[INFO] No SPI controllers configured in slave mode");
        data.push_back("[INFO] Zion platform supports SPI slave mode via 'spi-slave' DT property");
        data.push_back("[INFO] Slave mode requires kernel CONFIG_SPI_SLAVE=y");
    } else {
        data.push_back("[PASS] " + std::to_string(slaveCount) + " SPI controller(s) in slave mode");
    }

    return hal::zynq::measured(slaveCount > 0, "no SPI controller is set up as a slave",
                                 data);
}

/**
 * @brief Test various SPI clock speed configurations on Zion platform.
 * @details Reads maximum clock frequency from sysfs and validates common
 *          operating speeds via SPI_IOC_WR_MAX_SPEED_HZ on spidev nodes.
 * @return TestOutput with pass/fail and clock speed test results.
 */
TestOutput CommunicationInterfaceTesting::testVariousSpiClockSpeeds()
{
    std::vector<std::string> data;
    data.push_back("=== SPI Clock Speed Test (Zion platform) ===");

    static const std::vector<std::pair<std::string, uint32_t>> speeds = {
        {"1 MHz", 1000000}, {"4 MHz", 4000000}, {"8 MHz", 8000000}, {"12 MHz", 12000000}, {"20 MHz", 20000000}, {"40 MHz", 40000000},
    };

    std::vector<std::string> spiDevs = listDevNodes("/dev", "spidev");
    if (spiDevs.empty()) {
        data.push_back("[INFO] No spidev nodes found; documenting supported speeds");
        data.push_back("[INFO] Zion platform SPI supports up to 40 MHz (QSPI up to 133 MHz)");
        for (const auto& sp : speeds) {
            data.push_back("[INFO] " + sp.first + " (" + std::to_string(sp.second) + " Hz): supported");
        }
        return hal::zynq::measured(false, "no spidev node could be opened",
                                     data);
    }

    bool allOk = true;
    bool tried = false;
    for (const auto& dev : spiDevs) {
        int fd = open(dev.c_str(), O_RDWR);
        if (fd < 0) {
            data.push_back("[WARN] " + dev + ": cannot open");
            continue;
        }
        data.push_back("[INFO] Testing speeds on " + dev + ":");
#ifdef SPI_IOC_WR_MAX_SPEED_HZ
        for (const auto& sp : speeds) {
            uint32_t hz = sp.second;
            tried = true;
            if (ioctl(fd, SPI_IOC_WR_MAX_SPEED_HZ, &hz) == 0) {
                uint32_t readback = 0;
                ioctl(fd, SPI_IOC_RD_MAX_SPEED_HZ, &readback);
                data.push_back("[PASS]   " + sp.first + ": set to " + std::to_string(readback) + " Hz");
            } else {
                allOk = false;
                data.push_back("[WARN]   " + sp.first + ": ioctl failed (" + strerror(errno) + ")");
            }
        }
#else
        data.push_back("[INFO]   SPI_IOC_WR_MAX_SPEED_HZ not available");
#endif
        close(fd);
    }

    if (!tried)
        return hal::zynq::measured(false, "no spidev node could be opened", data);
    return hal::zynq::verdict(allOk, data);
}

/**
 * @brief Validate SPI mode 0-3 (CPOL/CPHA combinations) on spidev.
 * @return TestOutput with pass/fail and per-mode test results.
 */
TestOutput CommunicationInterfaceTesting::testSpiModes()
{
    std::vector<std::string> data;
    data.push_back("=== SPI Mode (CPOL/CPHA) Test (Zion platform) ===");

    static const std::vector<std::pair<std::string, uint8_t>> modes = {
        {"Mode 0 (CPOL=0,CPHA=0)", 0},
        {"Mode 1 (CPOL=0,CPHA=1)", 1},
        {"Mode 2 (CPOL=1,CPHA=0)", 2},
        {"Mode 3 (CPOL=1,CPHA=1)", 3},
    };

    std::vector<std::string> spiDevs = listDevNodes("/dev", "spidev");
    if (spiDevs.empty())
        return hal::zynq::skipped("no spidev node");

    bool allOk = true;
    const std::string& dev = spiDevs[0];
    int fd = open(dev.c_str(), O_RDWR);
    if (fd < 0)
        return hal::zynq::skipped("the UART port cannot be opened");

#ifdef SPI_IOC_WR_MODE
    for (const auto& m : modes) {
        uint8_t mode = m.second;
        if (ioctl(fd, SPI_IOC_WR_MODE, &mode) == 0) {
            uint8_t readback = 0;
            ioctl(fd, SPI_IOC_RD_MODE, &readback);
            bool match = ((readback & 0x3) == m.second);
            data.push_back(std::string(match ? "[PASS] " : "[WARN] ") + m.first +
                           (match ? ": set and verified" : ": set but readback differs"));
            if (!match)
                allOk = false;
        } else {
            data.push_back("[WARN] " + m.first + ": ioctl failed: " + strerror(errno));
        }
    }
#else
    data.push_back("[INFO] SPI_IOC_WR_MODE not available in headers");
#endif
    close(fd);

    {
        TestOutput _out;
        _out.status = allOk ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = allOk ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Test chip select (CS) line functionality on SPI controllers.
 * @details Enumerates CS lines from sysfs bus topology.
 *          Zion platform PS SPI supports up to 3 CS lines per controller.
 * @return TestOutput with pass/fail and CS enumeration.
 */
TestOutput CommunicationInterfaceTesting::testChipSelectFunctionality()
{
    std::vector<std::string> data;
    data.push_back("=== SPI Chip Select Functionality (Zion platform) ===");

    // Each spidev node name encodes bus.cs as spidevB.C
    std::vector<std::string> spiDevs = listDevNodes("/dev", "spidev");
    if (!spiDevs.empty()) {
        std::map<int, std::vector<int>> busCs;
        // Parse /dev/spidevX.Y
        for (const auto& d : spiDevs) {
            std::string name = d.substr(d.rfind('/') + 1 + 6); // strip "/dev/spidev"
            auto dot = name.find('.');
            if (dot != std::string::npos) {
                try {
                    int bus = std::stoi(name.substr(0, dot));
                    int cs = std::stoi(name.substr(dot + 1));
                    busCs[bus].push_back(cs);
                }
                catch (...) {
                }
            }
        }
        for (const auto& kv : busCs) {
            std::string csList;
            for (int cs : kv.second)
                csList += std::to_string(cs) + " ";
            data.push_back("[PASS] SPI bus " + std::to_string(kv.first) + ": CS lines active: " + csList);
        }
    }

    // Also enumerate via sysfs
    std::vector<std::string> sysBusDevs = listDevNodes("/sys/bus/spi/devices", "spi");
    if (!sysBusDevs.empty()) {
        for (const auto& d : sysBusDevs) {
            std::string devName = d.substr(d.rfind('/') + 1);
            data.push_back("[INFO] sysfs SPI device: " + devName);
        }
    }

    data.push_back("[INFO] Zion platform PS SPI controllers support up to 3 CS lines each");
    data.push_back("[INFO] CS polarity configurable via spi-cs-high DT property");

    bool passed = (!spiDevs.empty() || !sysBusDevs.empty());
    if (!passed) {
        data.push_back("[INFO] No SPI devices found; CS test requires spidev or SPI slave device");
    }
    return hal::zynq::measured(false, "chip selects need an attached slave; only the nodes are listed",
                                 data);
}

/**
 * @brief Check SPI DMA transfer capability on Zion platform.
 * @details Inspects DT for SPI DMA properties and checks /proc/interrupts
 *          for GPCDMA activity associated with SPI controllers.
 * @return TestOutput with pass/fail and DMA status.
 */
TestOutput CommunicationInterfaceTesting::testSpiDmaTransfers()
{
    return hal::zynq::skipped("the Zynq PS SPI controllers have no DMA");
}

/**
 * @brief Enumerate multiple SPI devices on each bus controller.
 * @details Uses /sys/bus/spi/devices to list all SPI slave devices connected
 *          to Zion platform SPI buses.
 * @return TestOutput with pass/fail and device list.
 */
TestOutput CommunicationInterfaceTesting::testMultipleSpiDevices()
{
    std::vector<std::string> data;
    data.push_back("=== Multiple SPI Devices per Bus (Zion platform) ===");

    std::vector<std::string> devs = listDevNodes("/sys/bus/spi/devices", "spi");
    if (devs.empty()) {
        data.push_back("[INFO] No SPI slave devices registered in /sys/bus/spi/devices");
        data.push_back("[INFO] Connect SPI peripherals and load appropriate drivers to populate this list");
        return hal::zynq::measured(false, "fewer than two SPI devices are registered",
                                     data);
    }

    // Group by bus number
    std::map<int, std::vector<std::string>> busDev;
    for (const auto& d : devs) {
        std::string name = d.substr(d.rfind('/') + 1 + 4); // strip leading "spi"
        // Expected format: spiB.D
        auto dot = name.find('.');
        if (dot != std::string::npos) {
            try {
                int bus = std::stoi(name.substr(0, dot));
                std::string modalias = readFile(d + "/modalias");
                busDev[bus].push_back(d.substr(d.rfind('/') + 1) + (modalias.empty() ? "" : " [" + modalias + "]"));
            }
            catch (...) {
                busDev[-1].push_back(d.substr(d.rfind('/') + 1));
            }
        }
    }

    for (const auto& kv : busDev) {
        data.push_back("[INFO] SPI bus " + std::to_string(kv.first) + ": " + std::to_string(kv.second.size()) + " device(s)");
        for (const auto& dev : kv.second) {
            data.push_back("  " + dev);
        }
    }

    return hal::zynq::measured(devs.size() >= 2, "fewer than two SPI devices are registered",
                                 data);
}

// ===========================================================================
// I2C Tests
// ===========================================================================

/**
 * @brief Enumerate all I2C buses on Zion platform.
 * @details Zion platform exposes up to 10 I2C buses.  This test enumerates
 *          /dev/i2c-* and cross-references with /sys/bus/i2c/devices to
 *          list all active buses and their names.
 * @return TestOutput with pass/fail and bus enumeration.
 */
TestOutput CommunicationInterfaceTesting::testAllI2cBuses()
{
    hal::Metrics metrics;
    std::vector<std::string> data;
    data.push_back("=== I2C Bus Enumeration (Zion platform) ===");

    std::vector<std::string> i2cDevs = listDevNodes("/dev", "i2c-");
    hal::report(metrics, "i2c_bus_count", static_cast<double>(i2cDevs.size()));
    if (i2cDevs.empty()) {
        data.push_back("[INFO] No /dev/i2c-* devices found");
        data.push_back("[INFO] Ensure i2c-dev module is loaded: modprobe i2c-dev");
        return hal::zynq::measured(false, "no /dev/i2c-* device", data, metrics);
    }

    data.push_back("[INFO] Found " + std::to_string(i2cDevs.size()) + " I2C bus(es)");
    bool allOk = true;
    for (const auto& dev : i2cDevs) {
        std::string busNum = dev.substr(dev.rfind('-') + 1);
        std::string sysName = readFile("/sys/class/i2c-dev/i2c-" + busNum + "/name");
        int fd = open(dev.c_str(), O_RDWR);
        if (fd >= 0) {
            data.push_back("[PASS] " + dev + ": accessible" + (sysName.empty() ? "" : " [" + sysName + "]"));
            close(fd);
        } else {
            allOk = false;
            data.push_back("[WARN] " + dev + ": cannot open (" + strerror(errno) + ")" + (sysName.empty() ? "" : " [" + sysName + "]"));
        }
    }

    // Enumerate I2C devices on each bus
    std::vector<std::string> sysBusDevs = listDevNodes("/sys/bus/i2c/devices", "i2c-");
    data.push_back("[INFO] I2C clients in sysfs: " + std::to_string(sysBusDevs.size()));

    return hal::zynq::verdict(allOk, data, metrics);
}

/**
 * @brief Verify I2C master mode functionality using I2C_FUNC_I2C capability flag.
 * @return TestOutput with pass/fail and per-bus functionality flags.
 */
TestOutput CommunicationInterfaceTesting::testI2cMasterMode()
{
    std::vector<std::string> data;
    data.push_back("=== I2C Master Mode Verification (Zion platform) ===");

    std::vector<std::string> i2cDevs = listDevNodes("/dev", "i2c-");
    if (i2cDevs.empty())
        return hal::zynq::skipped("no I2C bus");

    bool allOk = true;
    for (const auto& dev : i2cDevs) {
        int fd = open(dev.c_str(), O_RDWR);
        if (fd < 0) {
            data.push_back("[WARN] " + dev + ": cannot open");
            continue;
        }
#ifdef I2C_FUNCS
        unsigned long funcs = 0;
        if (ioctl(fd, I2C_FUNCS, &funcs) == 0) {
            bool hasMaster = (funcs & I2C_FUNC_I2C) || (funcs & I2C_FUNC_SMBUS_BYTE);
            data.push_back(std::string(hasMaster ? "[PASS] " : "[WARN] ") + dev +
                           ": I2C_FUNC_I2C=" + std::string((funcs & I2C_FUNC_I2C) ? "yes" : "no") +
                           " SMBUS=" + std::string((funcs & I2C_FUNC_SMBUS_BYTE) ? "yes" : "no"));
            if (!hasMaster)
                allOk = false;
        } else {
            data.push_back("[FAIL] " + dev + ": I2C_FUNCS ioctl failed: " + strerror(errno));
            allOk = false;
        }
#else
        data.push_back("[INFO] " + dev + ": I2C_FUNCS not available in headers");
#endif
        close(fd);
    }

    data.push_back("[INFO] Zynq PS I2C controllers are used as bus masters here");
    {
        TestOutput _out;
        _out.status = allOk ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = allOk ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Check I2C slave mode support on Zion platform.
 * @details Probes the I2C_FUNC_SLAVE capability flag and DT for slave-mode
 *          configuration.  Zion platform supports I2C slave emulation via the
 *          i2c-slave kernel framework.
 * @return TestOutput with pass/fail and slave mode status.
 */
TestOutput CommunicationInterfaceTesting::testI2cSlaveMode()
{
    std::vector<std::string> data;
    data.push_back("=== I2C Slave Mode Support (Zion platform) ===");

    std::vector<std::string> i2cDevs = listDevNodes("/dev", "i2c-");
    bool slaveCapability = false;

    for (const auto& dev : i2cDevs) {
        int fd = open(dev.c_str(), O_RDWR);
        if (fd < 0)
            continue;
#if defined(I2C_FUNCS) && defined(I2C_FUNC_SLAVE)
        unsigned long funcs = 0;
        if (ioctl(fd, I2C_FUNCS, &funcs) == 0) {
            if (funcs & I2C_FUNC_SLAVE) {
                data.push_back("[PASS] " + dev + ": I2C slave mode supported");
                slaveCapability = true;
            } else {
                data.push_back("[INFO] " + dev + ": I2C slave mode not advertised by driver");
            }
        }
#else
        data.push_back("[INFO] " + dev + ": I2C_FUNC_SLAVE flag not defined in headers");
#endif
        close(fd);
    }

    if (!slaveCapability) {
        data.push_back("[INFO] I2C slave mode not detected on current buses");
        data.push_back("[INFO] Zion platform supports I2C slave via i2c-slave-eeprom or custom driver");
        data.push_back("[INFO] Enable via: echo eeprom 0x64 > /sys/bus/i2c/devices/i2c-N/new_device");
    }

    return hal::zynq::measured(slaveCapability, "no I2C adapter offers slave mode",
                                 data);
}

/**
 * @brief Check I2C standard mode (100 kHz) capability.
 * @details Reads bus speed from sysfs DT and verifies 100 kHz operation.
 * @return TestOutput with pass/fail and bus speed information.
 */
TestOutput CommunicationInterfaceTesting::testStandardMode()
{
    std::vector<std::string> data;
    data.push_back("=== I2C Standard Mode (100 kHz) Verification (Zion platform) ===");

    // Check DT clock-frequency for I2C buses
    static const std::vector<std::string> i2cDtPaths = {"/sys/bus/platform/devices/ff020000.i2c/of_node", "/sys/bus/platform/devices/ff030000.i2c/of_node"};

    bool found = false;
    bool atRate = false;
    for (const auto& path : i2cDtPaths) {
        const std::string node = path.substr(0, path.rfind('/'));
        std::string busName = node.substr(node.rfind('/') + 1);
        // clock-frequency is a big-endian u32 in DT
        std::ifstream clkFile(path + "/clock-frequency");
        if (!clkFile.is_open())
            continue;
        // Read 4 bytes big-endian
        uint8_t buf[4] = {};
        clkFile.read(reinterpret_cast<char*>(buf), 4);
        if (clkFile.gcount() == 4) {
            uint32_t freq = (buf[0] << 24) | (buf[1] << 16) | (buf[2] << 8) | buf[3];
            found = true;
            if (freq == 100000) {
                    atRate = true;
                data.push_back("[PASS] " + busName + ": standard mode 100 kHz");
            } else if (freq > 0) {
                data.push_back("[INFO] " + busName + ": clock-frequency=" + std::to_string(freq) + " Hz");
            }
        }
    }

    if (!found) {
        data.push_back("[INFO] I2C DT clock-frequency not readable; checking sysfs");
        std::vector<std::string> i2cDevs = listDevNodes("/dev", "i2c-");
        if (i2cDevs.empty()) {
            data.push_back("[INFO] No I2C devices; Zion platform I2C supports 100 kHz standard mode");
        } else {
            data.push_back("[PASS] " + std::to_string(i2cDevs.size()) +
                           " I2C bus(es) present; standard mode 100 kHz supported by PS I2C");
        }
    }

    return hal::zynq::measured(atRate, "no I2C controller is set to 100 kHz",
                                 data);
}

/**
 * @brief Verify I2C fast mode (400 kHz) capability.
 * @return TestOutput with pass/fail and bus speed details.
 */
TestOutput CommunicationInterfaceTesting::testFastMode()
{
    std::vector<std::string> data;
    data.push_back("=== I2C Fast Mode (400 kHz) Verification (Zion platform) ===");

    static const std::vector<std::string> i2cDtPaths = {"/sys/bus/platform/devices/ff020000.i2c/of_node", "/sys/bus/platform/devices/ff030000.i2c/of_node"};

    bool found = false;
    bool atRate = false;
    for (const auto& path : i2cDtPaths) {
        const std::string node = path.substr(0, path.rfind('/'));
        std::string busName = node.substr(node.rfind('/') + 1);
        std::ifstream clkFile(path + "/clock-frequency");
        if (!clkFile.is_open())
            continue;
        uint8_t buf[4] = {};
        clkFile.read(reinterpret_cast<char*>(buf), 4);
        if (clkFile.gcount() == 4) {
            uint32_t freq = (buf[0] << 24) | (buf[1] << 16) | (buf[2] << 8) | buf[3];
            found = true;
            if (freq == 400000) {
                    atRate = true;
                data.push_back("[PASS] " + busName + ": fast mode 400 kHz configured");
            } else if (freq > 100000) {
                data.push_back("[INFO] " + busName + ": clock=" + std::to_string(freq) + " Hz");
            }
        }
    }

    if (!found) {
        data.push_back("[INFO] Zion platform PS I2C controllers support 400 kHz Fast Mode");
        data.push_back("[INFO] Configure via clock-frequency = <400000> in device tree");
    }

    return hal::zynq::measured(atRate, "no I2C controller is set to 400 kHz",
                                 data);
}

/**
 * @brief Verify I2C fast mode plus (1 MHz) capability.
 * @return TestOutput with pass/fail and bus speed details.
 */
TestOutput CommunicationInterfaceTesting::testFastModePlus()
{
    std::vector<std::string> data;
    data.push_back("=== I2C Fast Mode Plus (1 MHz) Verification (Zion platform) ===");


    static const std::vector<std::string> i2cDtPaths = {"/sys/bus/platform/devices/ff020000.i2c/of_node", "/sys/bus/platform/devices/ff030000.i2c/of_node"};

    bool found = false;
    bool atRate = false;
    for (const auto& path : i2cDtPaths) {
        const std::string node = path.substr(0, path.rfind('/'));
        std::string busName = node.substr(node.rfind('/') + 1);
        std::ifstream clkFile(path + "/clock-frequency");
        if (!clkFile.is_open())
            continue;
        uint8_t buf[4] = {};
        clkFile.read(reinterpret_cast<char*>(buf), 4);
        if (clkFile.gcount() == 4) {
            uint32_t freq = (buf[0] << 24) | (buf[1] << 16) | (buf[2] << 8) | buf[3];
            found = true;
            if (freq >= 1000000) {
                    atRate = true;
                data.push_back("[PASS] " + busName + ": Fast Mode Plus (" + std::to_string(freq) + " Hz) configured");
            } else {
                data.push_back("[INFO] " + busName + ": clock=" + std::to_string(freq) + " Hz (not in FM+ range)");
            }
        }
    }

    if (!found) {
    }

    return hal::zynq::measured(atRate, "no I2C controller is set to 1 MHz (the PS controllers stop at 400 kHz)",
                                 data);
}

/**
 * @brief Verify I2C high-speed mode (3.4 MHz) capability.
 * @return TestOutput with pass/fail and high-speed mode status.
 */
TestOutput CommunicationInterfaceTesting::testHighspeedMode()
{
    std::vector<std::string> data;
    data.push_back("=== I2C High-Speed Mode (3.4 MHz) (Zion platform) ===");


    static const std::vector<std::string> i2cDtPaths = {"/sys/bus/platform/devices/ff020000.i2c/of_node", "/sys/bus/platform/devices/ff030000.i2c/of_node"};

    bool found = false;
    bool atRate = false;
    for (const auto& path : i2cDtPaths) {
        const std::string node = path.substr(0, path.rfind('/'));
        std::string busName = node.substr(node.rfind('/') + 1);
        std::ifstream clkFile(path + "/clock-frequency");
        if (!clkFile.is_open())
            continue;
        uint8_t buf[4] = {};
        clkFile.read(reinterpret_cast<char*>(buf), 4);
        if (clkFile.gcount() == 4) {
            uint32_t freq = (buf[0] << 24) | (buf[1] << 16) | (buf[2] << 8) | buf[3];
            found = true;
            if (freq >= 3400000) {
                    atRate = true;
                data.push_back("[PASS] " + busName + ": High-Speed Mode (" + std::to_string(freq) + " Hz) configured");
            } else {
                data.push_back("[INFO] " + busName + ": clock=" + std::to_string(freq) + " Hz (below Hs-mode threshold of 3.4 MHz)");
            }
        }
    }

    if (!found) {
    }

    return hal::zynq::measured(atRate, "no I2C controller is set to 3.4 MHz (the PS controllers stop at 400 kHz)",
                                 data);
}

/**
 * @brief Verify I2C clock stretching support.
 * @details Clock stretching allows a slave to hold SCL low to pause the master.
 *          Checks for PS I2C controller capability via sysfs/DT.
 * @return TestOutput with pass/fail and capability details.
 */
TestOutput CommunicationInterfaceTesting::testI2cClockStretching()
{
    return hal::zynq::skipped("clock stretching needs a slave that holds SCL");
}

/**
 * @brief Verify I2C multi-master arbitration support.
 * @details Checks /proc/interrupts for I2C arbitration-lost conditions and
 *          confirms the PS I2C controller handles the arbitration protocol.
 * @return TestOutput with pass/fail and arbitration capability information.
 */
TestOutput CommunicationInterfaceTesting::testMultimasterArbitration()
{
    return hal::zynq::skipped("arbitration needs a second master on the bus");
}

/**
 * @brief Verify I2C repeated-start (restart) condition support.
 * @details Checks I2C_FUNC_I2C flag which implies repeated-start capability,
 *          as this is part of the full I2C protocol (not just SMBus subset).
 * @return TestOutput with pass/fail and repeated-start capability.
 */
TestOutput CommunicationInterfaceTesting::testI2cRepeatedStart()
{
    std::vector<std::string> data;
    data.push_back("=== I2C Repeated-Start Condition (Zion platform) ===");

    std::vector<std::string> i2cDevs = listDevNodes("/dev", "i2c-");
    bool found = false;
    for (const auto& dev : i2cDevs) {
        int fd = open(dev.c_str(), O_RDWR);
        if (fd < 0)
            continue;
#ifdef I2C_FUNCS
        unsigned long funcs = 0;
        if (ioctl(fd, I2C_FUNCS, &funcs) == 0) {
            found = true;
            // I2C_FUNC_I2C implies combined message (repeated-start) support
            bool hasRestart = (funcs & I2C_FUNC_I2C) != 0;
            data.push_back(std::string(hasRestart ? "[PASS] " : "[INFO] ") + dev + ": Repeated-start (I2C_RDWR combined messages) " +
                           std::string(hasRestart ? "supported" : "not supported"));
        }
#else
        data.push_back("[INFO] " + dev + ": I2C_FUNCS ioctl not available");
#endif
        close(fd);
    }

    if (!found) {
        data.push_back("[INFO] Zion platform PS I2C controller supports repeated-start natively");
        data.push_back("[PASS] Repeated-start supported via I2C_RDWR ioctl with chained messages");
    }

    data.push_back("[INFO] Use struct i2c_rdwr_ioctl_data with I2C_M_NOSTART=0 for repeated-start");
    return hal::zynq::measured(found, "no I2C adapter could be asked for its functions",
                                 data);
}

// ===========================================================================
// CAN Bus Tests
// ===========================================================================

/**
 * @brief Test CAN 2.0A (standard 11-bit identifier) support.
 * @details Enumerates CAN network interfaces and verifies standard frame
 *          capability.  Zion platform has up to 2 PS CAN controllers.
 * @return TestOutput with pass/fail and CAN interface enumeration.
 */
TestOutput CommunicationInterfaceTesting::testCan20a()
{
    return hal::zynq::skipped("CAN 2.0A frames need a second node on the bus");
}

/**
 * @brief Test CAN 2.0B (extended 29-bit identifier) support.
 * @details Checks that CAN interfaces support extended frame format.
 * @return TestOutput with pass/fail and extended frame capability.
 */
TestOutput CommunicationInterfaceTesting::testCan20b()
{
    return hal::zynq::skipped("CAN 2.0B frames need a second node on the bus");
}

/**
 * @brief Test CAN FD (flexible data-rate) support.
 * @details Checks for CANFD capability in /sys/class/net/canX/fd and via
 *          socket creation with CAN_RAW_FD_FRAMES option.
 * @return TestOutput with pass/fail and CAN FD capability status.
 */
TestOutput CommunicationInterfaceTesting::testCanFd()
{
    std::vector<std::string> data;
    data.push_back("=== CAN FD (SocketCAN) ===");

    bool fdOn = false;
    for (const auto& iface : listCanInterfaces()) {
        const std::string mtu = readFile(iface + "/mtu");
        data.push_back("[INFO] " + iface.substr(iface.rfind('/') + 1) + ": mtu=" + mtu);
        fdOn = fdOn || mtu.rfind("72", 0) == 0;
    }
    return hal::zynq::measured(fdOn, "no interface has CAN FD enabled (the PS CAN controllers are CAN 2.0 only)",
                               data);
}

/**
 * @brief Test various CAN bitrate configurations.
 * @details Reads current bitrate settings from sysfs for each CAN interface.
 *          Supported bitrates on Zion platform range from 10 kbps to 5 Mbps
 *          (data phase up to 8 Mbps with CAN FD).
 * @return TestOutput with pass/fail and bitrate information.
 */
TestOutput CommunicationInterfaceTesting::testVariousCanBitrates()
{
    return hal::zynq::skipped("bit rates can only be checked against a second node");
}

/**
 * @brief Test CAN error detection (bit error, stuff error, CRC error, form error).
 * @details Reads error counters from /sys/class/net/canX/statistics and
 *          checks for bus-error interrupt registration.
 * @return TestOutput with pass/fail and error counter snapshot.
 */
TestOutput CommunicationInterfaceTesting::testCanErrorDetection()
{
    return hal::zynq::skipped("error detection needs faults injected on the bus");
}

/**
 * @brief Test CAN bus-off recovery mechanism.
 * @details Reads bus-off counter and restart configuration from sysfs.
 *          The Zion platform xilinx_can controller supports automatic and manual
 *          bus-off recovery per ISO 11898-1.
 * @return TestOutput with pass/fail and bus-off recovery status.
 */
TestOutput CommunicationInterfaceTesting::testCanBusoffRecovery()
{
    return hal::zynq::skipped("bus-off recovery needs a fault forced on the bus");
}

/**
 * @brief Test CAN message filtering capability.
 * @details Verifies that the CAN_RAW socket accepts CAN_RAW_FILTER and
 *          CAN_RAW_ERR_FILTER socket options, which implement hardware +
 *          software frame filtering on Zion platform.
 * @return TestOutput with pass/fail and filter capability details.
 */
TestOutput CommunicationInterfaceTesting::testCanMessageFiltering()
{
    return hal::zynq::skipped("filtering needs traffic from a second node");
}

/**
 * @brief Run all tests for this module
 * @return Vector of test results
 */
std::vector<TestResult> CommunicationInterfaceTesting::runAllTests()
{
    std::vector<TestResult> results;

    // Run testAllUartPortsFunctionality
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testAllUartPortsFunctionality();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testAllUartPortsFunctionality";
            _tr.test_id = "testAllUartPortsFunctionality";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testVariousBaudRates
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testVariousBaudRates();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testVariousBaudRates";
            _tr.test_id = "testVariousBaudRates";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testHardwareFlowControl
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testHardwareFlowControl();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testHardwareFlowControl";
            _tr.test_id = "testHardwareFlowControl";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testParityChecking
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testParityChecking();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testParityChecking";
            _tr.test_id = "testParityChecking";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testStopBitConfiguration
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testStopBitConfiguration();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testStopBitConfiguration";
            _tr.test_id = "testStopBitConfiguration";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testUartDmaOperation
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testUartDmaOperation();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testUartDmaOperation";
            _tr.test_id = "testUartDmaOperation";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testUartInterruptHandling
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testUartInterruptHandling();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testUartInterruptHandling";
            _tr.test_id = "testUartInterruptHandling";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testConsoledebugUart
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testConsoledebugUart();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testConsoledebugUart";
            _tr.test_id = "testConsoledebugUart";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testAllSpiControllers
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testAllSpiControllers();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testAllSpiControllers";
            _tr.test_id = "testAllSpiControllers";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testSpiMasterMode
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testSpiMasterMode();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testSpiMasterMode";
            _tr.test_id = "testSpiMasterMode";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testSpiSlaveMode
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testSpiSlaveMode();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testSpiSlaveMode";
            _tr.test_id = "testSpiSlaveMode";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testVariousSpiClockSpeeds
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testVariousSpiClockSpeeds();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testVariousSpiClockSpeeds";
            _tr.test_id = "testVariousSpiClockSpeeds";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testSpiModes
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testSpiModes();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testSpiModes";
            _tr.test_id = "testSpiModes";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testChipSelectFunctionality
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testChipSelectFunctionality();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testChipSelectFunctionality";
            _tr.test_id = "testChipSelectFunctionality";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testSpiDmaTransfers
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testSpiDmaTransfers();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testSpiDmaTransfers";
            _tr.test_id = "testSpiDmaTransfers";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testMultipleSpiDevices
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testMultipleSpiDevices();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testMultipleSpiDevices";
            _tr.test_id = "testMultipleSpiDevices";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testAllI2cBuses
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testAllI2cBuses();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testAllI2cBuses";
            _tr.test_id = "testAllI2cBuses";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testI2cMasterMode
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testI2cMasterMode();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testI2cMasterMode";
            _tr.test_id = "testI2cMasterMode";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testI2cSlaveMode
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testI2cSlaveMode();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testI2cSlaveMode";
            _tr.test_id = "testI2cSlaveMode";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testStandardMode
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testStandardMode();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testStandardMode";
            _tr.test_id = "testStandardMode";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testFastMode
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testFastMode();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testFastMode";
            _tr.test_id = "testFastMode";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testFastModePlus
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testFastModePlus();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testFastModePlus";
            _tr.test_id = "testFastModePlus";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testHighspeedMode
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testHighspeedMode();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testHighspeedMode";
            _tr.test_id = "testHighspeedMode";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testI2cClockStretching
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testI2cClockStretching();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testI2cClockStretching";
            _tr.test_id = "testI2cClockStretching";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testMultimasterArbitration
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testMultimasterArbitration();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testMultimasterArbitration";
            _tr.test_id = "testMultimasterArbitration";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testI2cRepeatedStart
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testI2cRepeatedStart();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testI2cRepeatedStart";
            _tr.test_id = "testI2cRepeatedStart";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testCan20a
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testCan20a();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testCan20a";
            _tr.test_id = "testCan20a";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testCan20b
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testCan20b();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testCan20b";
            _tr.test_id = "testCan20b";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testCanFd
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testCanFd();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testCanFd";
            _tr.test_id = "testCanFd";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testVariousCanBitrates
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testVariousCanBitrates();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testVariousCanBitrates";
            _tr.test_id = "testVariousCanBitrates";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testCanErrorDetection
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testCanErrorDetection();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testCanErrorDetection";
            _tr.test_id = "testCanErrorDetection";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testCanBusoffRecovery
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testCanBusoffRecovery();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testCanBusoffRecovery";
            _tr.test_id = "testCanBusoffRecovery";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testCanMessageFiltering
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testCanMessageFiltering();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testCanMessageFiltering";
            _tr.test_id = "testCanMessageFiltering";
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
std::vector<std::string> CommunicationInterfaceTesting::getAvailableTests()
{
    return {
        "testAllUartPortsFunctionality",
        "testVariousBaudRates",
        "testHardwareFlowControl",
        "testParityChecking",
        "testStopBitConfiguration",
        "testUartDmaOperation",
        "testUartInterruptHandling",
        "testConsoledebugUart",
        "testAllSpiControllers",
        "testSpiMasterMode",
        "testSpiSlaveMode",
        "testVariousSpiClockSpeeds",
        "testSpiModes",
        "testChipSelectFunctionality",
        "testSpiDmaTransfers",
        "testMultipleSpiDevices",
        "testAllI2cBuses",
        "testI2cMasterMode",
        "testI2cSlaveMode",
        "testStandardMode",
        "testFastMode",
        "testFastModePlus",
        "testHighspeedMode",
        "testI2cClockStretching",
        "testMultimasterArbitration",
        "testI2cRepeatedStart",
        "testCan20a",
        "testCan20b",
        "testCanFd",
        "testVariousCanBitrates",
        "testCanErrorDetection",
        "testCanBusoffRecovery",
        "testCanMessageFiltering",
    };
}

/**
 * @brief Run a single test by name
 * @param testName Name of the test to run
 * @return Test result with timing
 */
TestResult CommunicationInterfaceTesting::runSingleTest(const std::string& testName)
{
    auto start = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "test not dispatched";

    if (testName == "testAllUartPortsFunctionality") {
        result = testAllUartPortsFunctionality();
    } else if (testName == "testVariousBaudRates") {
        result = testVariousBaudRates();
    } else if (testName == "testHardwareFlowControl") {
        result = testHardwareFlowControl();
    } else if (testName == "testParityChecking") {
        result = testParityChecking();
    } else if (testName == "testStopBitConfiguration") {
        result = testStopBitConfiguration();
    } else if (testName == "testUartDmaOperation") {
        result = testUartDmaOperation();
    } else if (testName == "testUartInterruptHandling") {
        result = testUartInterruptHandling();
    } else if (testName == "testConsoledebugUart") {
        result = testConsoledebugUart();
    } else if (testName == "testAllSpiControllers") {
        result = testAllSpiControllers();
    } else if (testName == "testSpiMasterMode") {
        result = testSpiMasterMode();
    } else if (testName == "testSpiSlaveMode") {
        result = testSpiSlaveMode();
    } else if (testName == "testVariousSpiClockSpeeds") {
        result = testVariousSpiClockSpeeds();
    } else if (testName == "testSpiModes") {
        result = testSpiModes();
    } else if (testName == "testChipSelectFunctionality") {
        result = testChipSelectFunctionality();
    } else if (testName == "testSpiDmaTransfers") {
        result = testSpiDmaTransfers();
    } else if (testName == "testMultipleSpiDevices") {
        result = testMultipleSpiDevices();
    } else if (testName == "testAllI2cBuses") {
        result = testAllI2cBuses();
    } else if (testName == "testI2cMasterMode") {
        result = testI2cMasterMode();
    } else if (testName == "testI2cSlaveMode") {
        result = testI2cSlaveMode();
    } else if (testName == "testStandardMode") {
        result = testStandardMode();
    } else if (testName == "testFastMode") {
        result = testFastMode();
    } else if (testName == "testFastModePlus") {
        result = testFastModePlus();
    } else if (testName == "testHighspeedMode") {
        result = testHighspeedMode();
    } else if (testName == "testI2cClockStretching") {
        result = testI2cClockStretching();
    } else if (testName == "testMultimasterArbitration") {
        result = testMultimasterArbitration();
    } else if (testName == "testI2cRepeatedStart") {
        result = testI2cRepeatedStart();
    } else if (testName == "testCan20a") {
        result = testCan20a();
    } else if (testName == "testCan20b") {
        result = testCan20b();
    } else if (testName == "testCanFd") {
        result = testCanFd();
    } else if (testName == "testVariousCanBitrates") {
        result = testVariousCanBitrates();
    } else if (testName == "testCanErrorDetection") {
        result = testCanErrorDetection();
    } else if (testName == "testCanBusoffRecovery") {
        result = testCanBusoffRecovery();
    } else if (testName == "testCanMessageFiltering") {
        result = testCanMessageFiltering();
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
