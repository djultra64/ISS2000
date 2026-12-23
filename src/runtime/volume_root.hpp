// Original project work: djultra64.
#pragma once
#include <filesystem>
namespace iss2000 {
// The leading part of an absolute path that is not an ordinary folder: "/", "C:\" or
// \\server\share. Windows cannot inspect \\server, so folder checks start below this.
inline std::filesystem::path volume_root(const std::filesystem::path& absolute){
    auto root=absolute.root_path();
#ifdef _WIN32
    const auto below=absolute.relative_path();
    if(!below.empty()&&absolute.root_name().native().starts_with(L"\\\\"))root/=*below.begin();
#endif
    return root;
}
}
