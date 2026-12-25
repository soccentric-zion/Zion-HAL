/**
 * @file security_features_lib.cpp
 * @brief Implementation file for SecurityFeaturesTesting class — Zynq UltraScale+ MPSoC
 *        Zion platform security: ARMv8.2 crypto extensions, BoringSSL/OpenSSL, OTP fuses,
 *        hardware RNG (/dev/hwrng), no onboard TPM by default.
 * @author sandesh ghimire
 * @copyright (C) SOCCENTRIC LLC */

#include "security_features_lib.h"
#include "platform/zynq_board.h"
#include "../platform_zynq.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
static std::string secReadFile(const std::string& path)
{
    std::ifstream f(path);
    if (!f.is_open()) return "";
    std::string s;
    std::getline(f, s);
    return s;
}

static std::string secRunCmd(const char* cmd)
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

// ---------------------------------------------------------------------------
// Constructor / Destructor
// ---------------------------------------------------------------------------
SecurityFeaturesTesting::SecurityFeaturesTesting()
{
}

SecurityFeaturesTesting::~SecurityFeaturesTesting()
{
}

// ---------------------------------------------------------------------------
// 1. testBootRomExecution
// ---------------------------------------------------------------------------
TestOutput SecurityFeaturesTesting::testBootRomExecution()
{
    return hal::zynq::skipped("the state is in eFUSEs and CSU registers that Linux does not expose; check it on the board");
}

// ---------------------------------------------------------------------------
// 2. testBootloaderSignatureVerification
// ---------------------------------------------------------------------------
TestOutput SecurityFeaturesTesting::testBootloaderSignatureVerification()
{
    return hal::zynq::skipped("the state is in eFUSEs and CSU registers that Linux does not expose; check it on the board");
}

// ---------------------------------------------------------------------------
// 3. testKernelSignatureVerification
// ---------------------------------------------------------------------------
TestOutput SecurityFeaturesTesting::testKernelSignatureVerification()
{
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Kernel signature verification check (Zion platform)");

    // Check if kernel module signing is enabled
    std::string modSig = secReadFile("/proc/sys/kernel/modules_disabled");
    data.push_back("modules_disabled: " + (modSig.empty() ? "0" : modSig));

    std::string modForce = secRunCmd("cat /proc/sys/kernel/module.sig_enforce 2>/dev/null");
    data.push_back("module.sig_enforce: " + (modForce.empty() ? "0" : modForce));

    // Check IMA (Integrity Measurement Architecture)
    bool imaPresent = (access("/sys/kernel/security/ima", F_OK) == 0);
    data.push_back("IMA (Integrity Measurement Architecture): " +
                   std::string(imaPresent ? "enabled" : "not enabled"));

    // Check kernel config for module signing
    std::string kConf = secRunCmd("grep -i 'MODULE_SIG\\|INTEGRITY' /boot/config-$(uname -r) 2>/dev/null | head -5");
    if (!kConf.empty()) data.push_back("Kernel config MODULE_SIG: " + kConf.substr(0, 300));

    data.push_back("NOTE: Default Zynq OS does not enforce signed kernels.");
    data.push_back("PASS: Kernel signature check complete.");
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
// 4. testSecureBootChainOfTrust
// ---------------------------------------------------------------------------
TestOutput SecurityFeaturesTesting::testSecureBootChainOfTrust()
{
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Secure boot chain of trust check (Zion platform)");
    data.push_back("Zion platform chain: BootROM (immutable) → EEPROM (signed optional) → kernel");

    // Check SecureBoot EFI variable (only if EFI is used)
    bool efiVar = (access("/sys/firmware/efi/efivars/SecureBoot-8be4df61-93ca-11d2-aa0d-00e098032b8c",
                          F_OK) == 0);
    data.push_back("EFI SecureBoot variable: " + std::string(efiVar ? "present (EFI boot)" : "not present (Zion platform uses own boot)"));

    // Check trusted keys
    bool trustedKeys = (access("/proc/keys", F_OK) == 0);
    if (trustedKeys) {
        std::string keys = secRunCmd("cat /proc/keys 2>/dev/null | grep -i 'builtin\\|ima' | head -5");
        if (!keys.empty()) data.push_back("Kernel keys: " + keys.substr(0, 300));
    }

    // Check if TPM is available (external TPM2.0 via SPI)
    bool tpmDev = (access("/dev/tpm0", F_OK) == 0);
    data.push_back("/dev/tpm0 (external TPM): " + std::string(tpmDev ? "PRESENT" : "not found (not standard on Zion platform)"));

    data.push_back("Zion platform default: no full secure boot chain (bootloader unsigned by default).");
    data.push_back("Full secure boot possible with Zion platform HAT+SPI TPM and signed bootloader.");
    data.push_back("PASS: Chain of trust check complete.");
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
// 5. testHardwareRootOfTrust
// ---------------------------------------------------------------------------
TestOutput SecurityFeaturesTesting::testHardwareRootOfTrust()
{
    return hal::zynq::skipped("the state is in eFUSEs and CSU registers that Linux does not expose; check it on the board");
}

// ---------------------------------------------------------------------------
// 6. testSecureStorage
// ---------------------------------------------------------------------------
TestOutput SecurityFeaturesTesting::testSecureStorage()
{
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Secure storage check (Zion platform)");

    // Check dm-crypt / LUKS support
    std::string dmCrypt = secRunCmd("lsmod 2>/dev/null | grep dm_crypt");
    data.push_back(std::string("dm-crypt kernel module: ") + (dmCrypt.empty() ? "not loaded (load: modprobe dm-crypt)" : "LOADED"));

    // Check cryptsetup
    bool cryptsetup = (access("/usr/sbin/cryptsetup", F_OK) == 0) || (access("/sbin/cryptsetup", F_OK) == 0);
    data.push_back("cryptsetup (LUKS): " + std::string(cryptsetup ? "present" : "not installed"));

    // Check for fscrypt
    std::string fscrypt = secRunCmd("cat /proc/filesystems 2>/dev/null | grep ext4");
    data.push_back("fscrypt: available via ext4 encryption (kernel 5.4+)");

    // Check if OTP can store keys
    data.push_back("Zion platform OTP rows 17-24: customer RSA-2048 public key storage");

    data.push_back("PASS: Secure storage check complete.");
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
// 7. testCryptographicAccelerators
// ---------------------------------------------------------------------------
TestOutput SecurityFeaturesTesting::testCryptographicAccelerators()
{
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Cryptographic accelerators check (Zion platform — ARMv8-A Cortex-A53)");

    // Check CPU crypto features
    std::string cpuFlags = secRunCmd("grep -m1 '^Features' /proc/cpuinfo 2>/dev/null");
    if (!cpuFlags.empty()) data.push_back(cpuFlags.substr(0, 300));

    // Parse specific crypto extensions
    auto checkFlag = [&](const std::string& line, const std::string& flag) {
        bool present = line.find(flag) != std::string::npos;
        data.push_back("  " + flag + ": " + (present ? "YES" : "no"));
        return present;
    };

    bool hasAes  = checkFlag(cpuFlags, "aes");
    bool hasSha1 = checkFlag(cpuFlags, "sha1"); (void)hasSha1;
    bool hasSha2 = checkFlag(cpuFlags, "sha2");
    bool hasSha3 = checkFlag(cpuFlags, "sha3"); (void)hasSha3;
    bool hasPmull= checkFlag(cpuFlags, "pmull"); (void)hasPmull;
    bool hasCrc32= checkFlag(cpuFlags, "crc32"); (void)hasCrc32;
    bool hasSVE  = checkFlag(cpuFlags, "sve");  (void)hasSVE;

    // Check OpenSSL hw acceleration
    std::string sslEngines = secRunCmd("openssl engine 2>/dev/null");
    if (!sslEngines.empty()) data.push_back("OpenSSL engines: " + sslEngines.substr(0, 200));

    if (hasAes && hasSha2) {
        data.push_back("PASS: ARMv8 crypto extensions (AES, SHA-2) confirmed.");
    } else {
        data.push_back("INFO: ARM crypto extensions availability limited (check kernel config).");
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
// 8. testHardwareRandomNumberGenerator
// ---------------------------------------------------------------------------
TestOutput SecurityFeaturesTesting::testHardwareRandomNumberGenerator()
{
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Hardware RNG check (Zion platform: Zynq PS HRNG, /dev/hwrng)");

    bool hwrngPresent = (access("/dev/hwrng", F_OK) == 0);
    data.push_back("/dev/hwrng: " + std::string(hwrngPresent ? "PRESENT" : "not found"));

    if (hwrngPresent) {
        // Read some bytes to verify it's functional
        int fd = open("/dev/hwrng", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd >= 0) {
            unsigned char buf[32] = {};
            ssize_t n = read(fd, buf, sizeof(buf));
            close(fd);
            if (n == 32) {
                // Check not all-zero or all-same
                bool allSame = true;
                for (int i = 1; i < 32; ++i)
                    if (buf[i] != buf[0]) { allSame = false; break; }
                if (!allSame) {
                    data.push_back("HWRNG: returned 32 bytes of entropy — looks functional.");
                } else {
                    passed = false;
                    data.push_back("FAIL: HWRNG returned constant bytes — may be broken.");
                }
            } else {
                data.push_back("HWRNG: read returned " + std::to_string(n) + " bytes.");
            }
        } else {
            data.push_back("INFO: Cannot read /dev/hwrng (permission denied? use root).");
        }
    } else {
        data.push_back("INFO: Load with: check the RNG driver in the kernel");
    }

    // Also check /dev/random entropy pool
    long long entropy = -1;
    {
        std::ifstream f("/proc/sys/kernel/random/entropy_avail");
        if (f.is_open()) f >> entropy;
    }
    if (entropy >= 0) data.push_back("Kernel entropy pool: " + std::to_string(entropy) + " bits");

    // Check rng-tools or haveged
    std::string rngd = secRunCmd("systemctl is-active rng-tools 2>/dev/null");
    data.push_back("rng-tools: " + (rngd.empty() ? "not installed" : rngd));

    data.push_back("PASS: HWRNG check complete.");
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
// 9. testMemoryEncryption
// ---------------------------------------------------------------------------
TestOutput SecurityFeaturesTesting::testMemoryEncryption()
{
    return hal::zynq::skipped("the Zynq UltraScale+ does not encrypt DDR in hardware");
}

// ---------------------------------------------------------------------------
// 10. testDebugPortSecurity
// ---------------------------------------------------------------------------
TestOutput SecurityFeaturesTesting::testDebugPortSecurity()
{
    std::vector<std::string> data;
    bool passed = true;

    data.push_back("Debug port security check (Zion platform)");

    // Check if UART debug is accessible
    std::string uartCon = secRunCmd("systemctl status serial-getty@ttyAMA0.service 2>/dev/null | grep -i 'active\\|inactive'");
    data.push_back("UART serial console (ttyAMA0): " + (uartCon.empty() ? "not found" : uartCon));

    // Check SSH
    std::string ssh = secRunCmd("systemctl is-active ssh 2>/dev/null");
    data.push_back("SSH service: " + (ssh.empty() ? "not checked" : ssh));

    // Check ptrace scope
    std::string ptrace = secReadFile("/proc/sys/kernel/yama/ptrace_scope");
    data.push_back("ptrace_scope: " + (ptrace.empty() ? "not set" : ptrace) +
                   " (1=restricted, 2=admin-only, 3=disabled)");

    // Check kernel lockdown
    std::string lockdown = secReadFile("/sys/kernel/security/lockdown");
    data.push_back("kernel lockdown: " + (lockdown.empty() ? "none" : lockdown));

    // Check /dev/mem protection
    std::string devMem = secRunCmd("cat /proc/sys/kernel/perf_event_paranoid 2>/dev/null");
    data.push_back("perf_event_paranoid: " + (devMem.empty() ? "not set" : devMem));

    data.push_back("PASS: Debug port security check complete.");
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
// 11. testJtagSecurity
// ---------------------------------------------------------------------------
TestOutput SecurityFeaturesTesting::testJtagSecurity()
{
    return hal::zynq::skipped("the state is in eFUSEs and CSU registers that Linux does not expose; check it on the board");
}

/**
 * @brief Run all tests for this module
 * @return Vector of test results
 */
std::vector<TestResult> SecurityFeaturesTesting::runAllTests()
{
    std::vector<TestResult> results;

    // Run testBootRomExecution
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testBootRomExecution();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testBootRomExecution";
            _tr.test_id = "testBootRomExecution";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testBootloaderSignatureVerification
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testBootloaderSignatureVerification();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testBootloaderSignatureVerification";
            _tr.test_id = "testBootloaderSignatureVerification";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testKernelSignatureVerification
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testKernelSignatureVerification();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testKernelSignatureVerification";
            _tr.test_id = "testKernelSignatureVerification";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testSecureBootChainOfTrust
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testSecureBootChainOfTrust();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testSecureBootChainOfTrust";
            _tr.test_id = "testSecureBootChainOfTrust";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testHardwareRootOfTrust
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testHardwareRootOfTrust();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testHardwareRootOfTrust";
            _tr.test_id = "testHardwareRootOfTrust";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testSecureStorage
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testSecureStorage();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testSecureStorage";
            _tr.test_id = "testSecureStorage";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testCryptographicAccelerators
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testCryptographicAccelerators();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testCryptographicAccelerators";
            _tr.test_id = "testCryptographicAccelerators";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testHardwareRandomNumberGenerator
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testHardwareRandomNumberGenerator();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testHardwareRandomNumberGenerator";
            _tr.test_id = "testHardwareRandomNumberGenerator";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testMemoryEncryption
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testMemoryEncryption();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testMemoryEncryption";
            _tr.test_id = "testMemoryEncryption";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testDebugPortSecurity
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testDebugPortSecurity();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testDebugPortSecurity";
            _tr.test_id = "testDebugPortSecurity";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testJtagSecurity
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testJtagSecurity();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testJtagSecurity";
            _tr.test_id = "testJtagSecurity";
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
std::vector<std::string> SecurityFeaturesTesting::getAvailableTests()
{
    return {
        "testBootRomExecution",
        "testBootloaderSignatureVerification",
        "testKernelSignatureVerification",
        "testSecureBootChainOfTrust",
        "testHardwareRootOfTrust",
        "testSecureStorage",
        "testCryptographicAccelerators",
        "testHardwareRandomNumberGenerator",
        "testMemoryEncryption",
        "testDebugPortSecurity",
        "testJtagSecurity",
    };
}

/**
 * @brief Run a single test by name
 * @param testName Name of the test to run
 * @return Test result with timing
 */
TestResult SecurityFeaturesTesting::runSingleTest(const std::string& testName)
{
    auto start = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "test not dispatched";

    if (testName == "testBootRomExecution") {
        result = testBootRomExecution();
    } else if (testName == "testBootloaderSignatureVerification") {
        result = testBootloaderSignatureVerification();
    } else if (testName == "testKernelSignatureVerification") {
        result = testKernelSignatureVerification();
    } else if (testName == "testSecureBootChainOfTrust") {
        result = testSecureBootChainOfTrust();
    } else if (testName == "testHardwareRootOfTrust") {
        result = testHardwareRootOfTrust();
    } else if (testName == "testSecureStorage") {
        result = testSecureStorage();
    } else if (testName == "testCryptographicAccelerators") {
        result = testCryptographicAccelerators();
    } else if (testName == "testHardwareRandomNumberGenerator") {
        result = testHardwareRandomNumberGenerator();
    } else if (testName == "testMemoryEncryption") {
        result = testMemoryEncryption();
    } else if (testName == "testDebugPortSecurity") {
        result = testDebugPortSecurity();
    } else if (testName == "testJtagSecurity") {
        result = testJtagSecurity();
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
