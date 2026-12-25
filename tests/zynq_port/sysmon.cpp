// The AMS reader against a made-up sysfs tree.
#include "platform/zynq_board.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

int main()
{
    int failures = 0;
    auto expect = [&](bool ok, const char* what) {
        if (!ok) {
            std::cerr << "FAIL: " << what << "\n";
            ++failures;
        }
    };

    const fs::path sys = fs::current_path() / "fake_sys";
    const fs::path device = sys / "bus/iio/devices/iio:device0";
    fs::create_directories(device);
    fs::create_directories(sys / "firmware/devicetree/base");
    auto write = [](const fs::path& path, const std::string& text) {
        std::ofstream(path, std::ios::binary) << text;
    };

    expect(!hal::zynq::readSysmon((sys / "nothing").string()).present(), "no sysmon without devices");
    expect(std::isnan(hal::zynq::dieTemperatureC((sys / "nothing").string())), "no temperature");

    write(device / "name", "xilinx-ams\n");
    write(device / "in_temp0_raw", "1000\n");
    write(device / "in_temp0_offset", "-200\n");
    write(device / "in_temp0_scale", "50.0\n");
    write(device / "in_voltage1_raw", "17000\n");
    write(device / "in_voltage1_scale", "0.05\n");
    write(device / "in_voltage1_label", "VCC_PSPLL\n");

    const auto monitor = hal::zynq::readSysmon(sys.string());
    expect(monitor.temperatures.size() == 1 && std::fabs(monitor.temperatures[0].value - 40.0) < 1e-6,
           "temperature is (raw + offset) * scale / 1000");
    expect(monitor.voltages.size() == 1 && monitor.voltages[0].name == "VCC_PSPLL" &&
               std::fabs(monitor.voltages[0].value - 0.85) < 1e-6,
           "voltage keeps the driver's label");
    expect(std::fabs(hal::zynq::dieTemperatureC(sys.string()) - 40.0) < 1e-6, "die temperature");

    expect(std::isnan(hal::zynq::somPowerW((sys / "nothing").string())), "no power without an INA260");
    fs::create_directories(sys / "class/hwmon/hwmon3");
    write(sys / "class/hwmon/hwmon3/name", "ina260_u14\n");
    write(sys / "class/hwmon/hwmon3/power1_input", "4200000\n");
    expect(std::fabs(hal::zynq::somPowerW(sys.string()) - 4.2) < 1e-6, "INA260 reports microwatts");

    write(sys / "firmware/devicetree/base/compatible", std::string("xlnx,zynqmp-sk-kv260\0xlnx,zynqmp\0", 33));
    expect(hal::zynq::isZynqMp(sys.string()), "ZynqMP compatible string");
    expect(!hal::zynq::isZynqMp((sys / "nothing").string()), "no device tree");

    const fs::path net = sys / "class/net";
    fs::create_directories(net / "can0/device");
    write(net / "can0/type", "280\n");
    fs::create_directories(net / "docker0"); // no hardware behind it
    write(net / "docker0/type", "1\n");
    fs::create_directories(net / "wlan0/device");
    fs::create_directories(net / "wlan0/wireless");
    write(net / "wlan0/type", "1\n");
    fs::create_directories(net / "end0/device");
    write(net / "end0/type", "1\n");
    expect(hal::zynq::ethIface(sys.string()) == "end0", "the wired port, whatever it is called");
    expect(hal::zynq::ethIface((sys / "nothing").string()) == "eth0", "eth0 when nothing is seen");
    hal::zynq::sysRoot() = sys.string();
    expect(hal::zynq::onEth("ip link show eth0") == "ip link show end0", "commands name the real port");

    return failures ? 1 : 0;
}
