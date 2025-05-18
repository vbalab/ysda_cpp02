#include "common.h"

#include <iostream>
#include <unordered_map>
#include <string>
#include <filesystem>
#include <fstream>
#include <optional>
#include <vector>

#include <catch2/catch_test_macros.hpp>

std::unordered_map<std::string, Statistics> ReadExpected(const std::filesystem::path& path) {
    std::ifstream in{path};
    std::unordered_map<std::string, Statistics> map;
    std::string file;

    size_t n;
    for (in >> n; n; --n) {
        in >> file;
        auto& [bad_names, mistakes] = map.emplace(file, Statistics{}).first->second;

        size_t k;
        for (in >> k; k; --k) {
            auto& bad_name = bad_names.emplace_back();
            int entity;
            in >> bad_name.file >> bad_name.name >> entity >> bad_name.line;
            bad_name.entity = static_cast<Entity>(entity);
        }

        for (in >> k; k; --k) {
            auto& mistake = mistakes.emplace_back();
            in >> mistake.file >> mistake.name;
            in >> mistake.wrong_word >> mistake.ok_word >> mistake.line;
        }
    }
    return map;
}

void WriteResult(const std::unordered_map<std::string, Statistics>& map,
                 const std::filesystem::path& path) {
    std::ofstream out{path};
    out << map.size() << '\n';
    for (const auto& [file, stats] : map) {
        out << file << '\n';
        const auto& [bad_names, mistakes] = stats;

        out << bad_names.size() << '\n';
        for (const auto& bad_name : bad_names) {
            out << bad_name.file << ' ' << bad_name.name << ' ';
            out << static_cast<int>(bad_name.entity) << ' ' << bad_name.line << '\n';
        }

        out << mistakes.size() << '\n';
        for (const auto& mistake : mistakes) {
            out << mistake.file << ' ' << mistake.name << ' ' << mistake.wrong_word << ' ';
            out << mistake.ok_word << ' ' << mistake.line << '\n';
        }
    }
}

std::vector<std::filesystem::path> GetCppFiles(const std::filesystem::path& dir) {
    std::vector<std::filesystem::path> result;
    for (const auto& entry : std::filesystem::directory_iterator{dir}) {
        if (const auto& path = entry.path(); path.extension() == ".cpp") {
            result.push_back(path);
        }
    }
    return result;
}

void CheckDir(const std::filesystem::path& dir, const std::optional<std::filesystem::path>& dict) {
    auto files = GetCppFiles(dir);
    REQUIRE_FALSE(files.empty());

    std::vector args = {"./test_check_names", "-p", "."};
    if (dict) {
        args.push_back("-dict");
        args.push_back(dict->c_str());
    }
    for (const auto& file : files) {
        args.push_back(file.c_str());
    }

    auto result = CheckNames(args.size(), args.data());
    auto expected = ReadExpected(dir / "expected.txt");

    std::cout << "BAD_NAMES:\n";
    for (auto [file, exp] : expected) {
        if (exp.bad_names.size() != result[file].bad_names.size()) {
            std::cout << "diffrents in size in file: " << file << std::endl;
        }

        auto bn = result[file].bad_names;
        for (auto name : exp.bad_names) {
            if (std::find(bn.begin(), bn.end(), name) == bn.end()) {
                std::cout << "Not found: " << name.file << " " << name.name << " "
                          << static_cast<int>(name.entity) << " " << name.line << std::endl;
            }
        }

        for (auto name : bn) {
            if (std::find(exp.bad_names.begin(), exp.bad_names.end(), name) ==
                exp.bad_names.end()) {
                std::cout << "Found extra: " << name.file << " " << name.name << " "
                          << static_cast<int>(name.entity) << " " << name.line << std::endl;
            }
        }
    }

    std::cout << "MISTAKES:\n";
    for (auto [file, exp] : expected) {
        if (exp.mistakes.size() != result[file].mistakes.size()) {
            std::cout << "diffrents in size in file: " << file << std::endl;
        }

        auto bn = result[file].mistakes;
        for (auto name : exp.mistakes) {
            if (std::find(bn.begin(), bn.end(), name) == bn.end()) {
                std::cout << "Not found: " << name.file << " " << name.name << " "
                          << name.wrong_word << " " << name.ok_word << " " << name.line
                          << std::endl;
            }
        }

        for (auto name : bn) {
            if (std::find(exp.mistakes.begin(), exp.mistakes.end(), name) == exp.mistakes.end()) {
                std::cout << "Found extra: " << name.file << " " << name.name << " "
                          << name.wrong_word << " " << name.ok_word << " " << name.line
                          << std::endl;
            }
        }
    }

    CHECK(result == expected);
}
