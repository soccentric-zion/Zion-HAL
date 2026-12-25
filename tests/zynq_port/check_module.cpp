// Runs every test of one module on this host and checks the result.
//
//   argv[1]   the module's source folder, scanned for leftovers of the old board
//   argv[2..] tests that must report SKIPPED, with a reason, away from a ZynqMP
#include MODULE_HEADER

#include "platform/zynq_board.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <set>
#include <string>

namespace {
struct AllTests : MODULE_CLASS {
    using MODULE_CLASS::runAllTests;
};
} // namespace

int main(int argc, char* argv[])
{
    static const std::regex leftover(
        "vcgencmd|v3d|V3D|[Vv]ideo[Cc]ore|VC7|[Hh]ailo|BCM[0-9]|bcm[0-9]|[Cc]ortex-?[Aa]7[0-9]|"
        "[Rr]aspberry|\\bRPi\\b|\\bPi ?[45]\\b|RP1[0-9]*\\b|\\brp1\\b|brcm|[Uu]nicam|UNICAM|rpicam|"
        "libcamera|config\\.txt|/boot/firmware|raspi|[Jj]etson|\\bOrin\\b|\\b[Tt]egra|\\bAGX\\b|nvcam|nvargus|Argus|NvMedia|T234|L4T|[Nn]vidia[,-]|/nvidia|Ampere|MXL7704|bcmgenet|LPDDR4X|dtparam|dtoverlay|Pi OS|rpi[-_]|1f00[0-9a-f]{4}|Coral\\b|mttcan|ttyAMA");
    int failures = 0;
    auto check_text = [&](const std::string& where, const std::string& text) {
        std::smatch found;
        if (std::regex_search(text, found, leftover)) {
            std::cerr << "FAIL " << where << ": mentions '" << found.str() << "'\n";
            ++failures;
        }
    };

    for (const auto& file : std::filesystem::directory_iterator(argv[1])) {
        std::ifstream in(file.path());
        std::string line;
        for (int number = 1; std::getline(in, line); ++number)
            check_text(file.path().filename().string() + ":" + std::to_string(number), line);
    }

    const bool on_board = hal::zynq::isZynqMp();
    const std::set<std::string> must_skip(argv + 2, argv + argc);
    std::set<std::string> seen;
    AllTests module;
    // Every test a module runs must also be listed, and can be asked for by name.
    const auto listed = module.getAvailableTests();
    const std::set<std::string> available(listed.begin(), listed.end());
    for (const auto& result : module.runAllTests())
        if (!available.count(result.name)) {
            std::cerr << "FAIL " << result.name << ": runs but is not listed\n";
            ++failures;
        }
    for (const auto& result : module.runSelectedTests(listed)) {
        const auto& out = result.output;
        for (const auto& [key, text] : out.reason)
            check_text(result.name, text);
        check_text(result.name, out.error_message);
        if (!must_skip.count(result.name))
            continue;
        seen.insert(result.name);
        if (!on_board && (out.status != hal::Status::SKIPPED || out.reason.empty())) {
            std::cerr << "FAIL " << result.name << ": expected SKIPPED with a reason\n";
            ++failures;
        }
    }
    for (const auto& name : must_skip)
        if (!seen.count(name)) {
            std::cerr << "FAIL " << name << ": no such test\n";
            ++failures;
        }

    if (!failures)
        std::cout << "PASS\n";
    return failures ? 1 : 0;
}
