// Original project work: djultra64.
#pragma once
#include "platform.hpp"
#include <filesystem>
namespace iss2000 {
struct InputPreferences {
    std::array<platform::PortPreferences,4> ports{};
    bool operator==(const InputPreferences&)const=default;
};
InputPreferences default_input_preferences();
InputPreferences parse_input_preferences(std::string_view text);
std::string serialize_input_preferences(const InputPreferences& preferences);
// Migrate valid v1 files on load when the original can be preserved.
InputPreferences load_input_preferences(const std::filesystem::path& data);
// Validate and preserve v1 before a staged save without replacing the live file.
void prepare_input_preferences_save(const std::filesystem::path& data);
void save_input_preferences(const std::filesystem::path& data,const InputPreferences& preferences);
void save_n64_mapping(const std::filesystem::path& path,std::string_view mapping);
InputPreferences capture_input_preferences();
void apply_input_preferences(const InputPreferences& preferences);
}
