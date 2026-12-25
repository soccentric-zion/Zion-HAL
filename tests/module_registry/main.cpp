// Parses protos/registry/modules.yaml the way Zion-Client and Zion-Server do.
#include <yaml-cpp/yaml.h>

#include <filesystem>
#include <iostream>
#include <set>
#include <string>

int main() {
    const std::filesystem::path protos = HAL_PROTOS_DIR;
    int failures = 0;
    auto fail = [&](const std::string& what) {
        std::cerr << "FAIL: " << what << "\n";
        ++failures;
    };

    const YAML::Node root =
        YAML::LoadFile((protos / "registry" / "modules.yaml").string());
    const YAML::Node entries = root["modules"];
    if (!entries || !entries.IsSequence()) {
        fail("no top-level 'modules' sequence");
        return 1;
    }

    std::set<std::string> ids;
    for (const auto& node : entries) {
        const auto id = node["id"] ? node["id"].as<std::string>() : std::string{};
        if (!ids.insert(id).second) fail("duplicate id '" + id + "'");

        for (const char* key : {"name", "description", "category", "version",
                                "status", "proto_package", "config_type",
                                "result_type", "config_type_url",
                                "result_type_url"}) {
            if (!node[key] || node[key].as<std::string>().empty())
                fail(id + ": missing " + key);
        }
        if (!node["source_path"]) fail(id + ": missing source_path");
        // A module with a library in src/ must point at its header.
        const auto src = protos / ".." / "src";
        for (const std::string& dir : {id + "_lib", id}) {
            const std::string header = "src/" + dir + "/" + dir + ".h";
            if (node["source_path"] && std::filesystem::exists(src / dir / (dir + ".h")) &&
                node["source_path"].as<std::string>() != header)
                fail(id + ": source_path should be " + header);
        }
        if (!node["modes"] || !node["modes"].IsSequence() || node["modes"].size() == 0)
            fail(id + ": missing modes");
        if (failures) continue;

        const std::string package = "hal.modules." + id;
        const std::string url = "type.googleapis.com/";
        if (node["proto_package"].as<std::string>() != package)
            fail(id + ": wrong proto_package");
        for (const std::string kind : {"config", "result"}) {
            const std::string type =
                package + (kind == "config" ? ".Config" : ".Result");
            if (node[kind + "_type"].as<std::string>() != type)
                fail(id + ": wrong " + kind + "_type");
            if (node[kind + "_type_url"].as<std::string>() != url + type)
                fail(id + ": wrong " + kind + "_type_url");
        }
    }

    // One entry per module proto, and the other way round.
    std::set<std::string> proto_ids;
    for (const auto& file : std::filesystem::directory_iterator(protos / "modules"))
        if (file.path().extension() == ".proto")
            proto_ids.insert(file.path().stem().string());
    if (ids != proto_ids) fail("ids do not match protos/modules/*.proto");
    if (ids.size() != 53)
        fail("expected 53 unique ids, found " + std::to_string(ids.size()));

    if (!failures) std::cout << "PASS: " << ids.size() << " modules\n";
    return failures ? 1 : 0;
}
