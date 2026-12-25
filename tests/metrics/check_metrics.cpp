// Runs named tests of one module against a made-up sysfs tree and checks that
// they report the numbers they read.
//
//   argv[1..]  testName:metric[,metric...]
#include MODULE_HEADER

#include "platform/zynq_board.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>

namespace fs = std::filesystem;

int main(int argc, char* argv[])
{
    // 45 degrees C, one 0.85 V rail and 4.2 W.
    const fs::path sys = fs::current_path() / ("fake_sys_" MODULE_NAME);
    const fs::path ams = sys / "bus/iio/devices/iio:device0";
    const fs::path ina = sys / "class/hwmon/hwmon0";
    fs::create_directories(ams);
    fs::create_directories(ina);
    auto write = [](const fs::path& path, const char* text) { std::ofstream(path) << text; };
    write(ams / "name", "xilinx-ams\n");
    write(ams / "in_temp0_input", "45000\n");
    write(ams / "in_voltage1_input", "850\n");
    write(ams / "in_voltage1_label", "VCC PSPLL\n");
    write(ina / "name", "ina260_u14\n");
    write(ina / "power1_input", "4200000\n");
    const std::pair<const char*, const char*> iio[] = {
        {"iio:device1/name", "icm42600\n"},
        {"iio:device1/in_accel_x_raw", "100\n"}, {"iio:device1/in_accel_y_raw", "200\n"}, {"iio:device1/in_accel_z_raw", "1000\n"},
        {"iio:device1/in_accel_scale", "0.01\n"}, {"iio:device1/in_accel_sampling_frequency", "200\n"},
        {"iio:device1/in_anglvel_x_raw", "10\n"}, {"iio:device1/in_anglvel_y_raw", "20\n"}, {"iio:device1/in_anglvel_z_raw", "30\n"},
        {"iio:device1/in_anglvel_scale", "0.001\n"}, {"iio:device1/in_temp_raw", "41000\n"}, {"iio:device1/in_temp_scale", "1\n"},
        {"iio:device2/name", "hts221\n"}, {"iio:device2/in_temp_raw", "22\n"}, {"iio:device2/in_humidityrelative_raw", "40\n"},
        {"iio:device3/name", "lps25h\n"}, {"iio:device3/in_pressure_raw", "101\n"}};
    for (const auto& [file, text] : iio) {
        const fs::path path = sys / "bus" / "iio" / "devices" / file;
        fs::create_directories(path.parent_path());
        write(path, text);
    }
    hal::zynq::sysRoot() = sys.string();

    static const std::regex usable("[A-Za-z_][\\w.]*"); // what an event condition can name
    int failures = 0;
    MODULE_CLASS module;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        const std::string test = arg.substr(0, arg.find(':'));
        const auto results = module.runSelectedTests({test});
        const auto& metrics = results.at(0).output.metrics;
        std::istringstream names(arg.substr(arg.find(':') + 1));
        for (std::string name; std::getline(names, name, ',');) {
            const auto it = metrics.find(name);
            if (it == metrics.end() || !std::holds_alternative<double>(it->second)) {
                std::cerr << "FAIL " << test << ": no number called " << name << "\n";
                ++failures;
            }
            else {
                std::cout << test << ": " << name << " = " << std::get<double>(it->second) << "\n";
            }
        }
        for (const auto& [name, value] : metrics)
            if (!std::regex_match(name, usable)) {
                std::cerr << "FAIL " << test << ": '" << name << "' cannot be used in a condition\n";
                ++failures;
            }
    }
    return failures ? 1 : 0;
}
