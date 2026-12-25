// Driver loading and diagnostic coverage fail as soon as a required part is missing.
#include "functional_safety_lib/functional_safety_lib.h"
#include "platform/zynq_board.h"
#include "software_interface_lib/software_interface_lib.h"

#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

int main()
{
    int failures = 0;
    const fs::path sys = fs::current_path() / "fake_required";
    fs::remove_all(sys);
    hal::zynq::sysRoot() = sys.string();

    SoftwareInterfaceTesting software;
    FunctionalSafetyTesting safety;
    auto expect = [&](hal::Status drivers, hal::Status coverage, const char* what) {
        const auto d = software.runSelectedTests({"testDeviceDriverLoading"}).at(0).output.status;
        const auto c = safety.runSelectedTests({"testDiagnosticCoverage"}).at(0).output.status;
        if (d != drivers || c != coverage) {
            std::cerr << "FAIL: " << what << "\n";
            ++failures;
        }
    };

    for (const char* driver : {"macb", "xhci-hcd"})
        fs::create_directories(sys / "bus/platform/drivers" / driver);
    fs::create_directories(sys / "class/watchdog/watchdog0");
    fs::create_directories(sys / "bus/gpio/devices/gpiochip0");
    expect(hal::Status::FAIL, hal::Status::FAIL, "watchdog driver and temperature sensor missing");

    fs::create_directories(sys / "bus/platform/drivers/cdns-wdt");
    const fs::path ams = sys / "bus/iio/devices/iio:device0";
    fs::create_directories(ams);
    std::ofstream(ams / "name") << "xilinx-ams\n";
    std::ofstream(ams / "in_temp0_input") << "45000\n";
    expect(hal::Status::PASS, hal::Status::PASS, "every required part there");

    fs::remove_all(sys / "class/watchdog");
    expect(hal::Status::PASS, hal::Status::FAIL, "no watchdog device");
    return failures ? 1 : 0;
}
