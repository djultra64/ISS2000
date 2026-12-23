// Original project work: djultra64.
#pragma once
#include <filesystem>
namespace iss2000 {
// --prepare: check and import the player's ROM without a window or a question.
// Prints progress lines for the launcher, with any failure reason last, and
// returns the exit code. An empty game path checks the ROM imported earlier.
int prepare_command(const std::filesystem::path& data_dir,const std::filesystem::path& game);
}
