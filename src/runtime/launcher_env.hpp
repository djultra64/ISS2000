// Original project work: djultra64.
#pragma once
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
namespace iss2000 {
// Process exit codes; recomplauncher.json explains the ones a player can act on.
namespace exit_code {
inline constexpr int ok=0;
inline constexpr int unexpected=1;
inline constexpr int usage=64;       // bad command line
inline constexpr int wrong_rom=65;   // the supplied ROM is wrong or damaged
inline constexpr int data_write=73;  // the data folder cannot be used or written
inline constexpr int stored_rom=74;  // the imported ROM is missing or damaged and no picker is allowed
inline constexpr int graphics=75;    // Vulkan window or renderer setup failed
inline constexpr int settings=78;    // a settings file cannot be read
}
enum class LauncherPad { Unknown, Xbox, PlayStation };
struct LauncherEnvironment {
    bool launcher=false,big_picture=false;
    LauncherPad pad=LauncherPad::Unknown;
};
// RECOMPLAUNCHER, RECOMPLAUNCHER_MODE and RECOMPLAUNCHER_PAD, read once.
const LauncherEnvironment& launcher_environment();
// Arguments after the program name. Windows uses the wide command line, so paths
// outside the ANSI code page survive.
std::vector<std::filesystem::path> command_arguments(int argc,char** argv);
// UTF-8 for logs, dialogs and the launcher; never throws on unpaired surrogates.
std::string path_text(const std::filesystem::path& path);
// Exception text as UTF-8: Windows system messages arrive in the ANSI code page.
std::string utf8_text(std::string_view text);
// --data-dir, RECOMPLAUNCHER_DATA, ISS2000-data beside $APPIMAGE, then data beside
// the program. Creates the folder and returns its canonical path, because the
// readers and writers of that folder reject symlinked components. Throws on failure.
std::filesystem::path resolve_data_root(const std::filesystem::path& requested);
// Rotate logs/iss2000.log and send both standard streams to a new one. A log that
// cannot be opened leaves the streams alone.
void open_log(const std::filesystem::path& data);
// Message boxes and the file picker: never in Big Picture or in command-line modes.
bool dialogs_allowed();
bool on_main_thread();
void forbid_dialogs();
// Log the message, show it when dialogs are allowed, and end the process. Callable
// from any thread. Only the main thread, which owns the window, attaches the message
// to it; elsewhere the message has no parent and cannot wait on the main thread.
[[noreturn]] void fatal(int code,std::string_view message);
// End the process without running destructors under live guest threads. A settings
// save in progress gets a limited time to finish first.
[[noreturn]] void end_process(int code);
// The runtime reported an error of its own, so the process must not report success.
void note_runtime_error();
// The code of a fatal() in progress, unexpected after a runtime error, otherwise ok.
int pending_exit_code();
}
