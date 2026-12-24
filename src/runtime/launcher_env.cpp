// Original project work: djultra64.
#include "runtime/launcher_env.hpp"
#include "runtime/persistence_guard.hpp"
#include "platform.hpp"
#include "iss2000_version.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <system_error>
#include <thread>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif
namespace iss2000 {
namespace {
std::atomic<bool> dialogs_forbidden{false};
std::atomic<int> fatal_code{exit_code::ok};
std::atomic<bool> runtime_failed{false};
// Initialized before main(), on the thread that later creates the window.
const std::thread::id main_thread=std::this_thread::get_id();
std::filesystem::path environment_path(const char* name){
#ifdef _WIN32
    const std::string narrow(name);
    const wchar_t* value=_wgetenv(std::wstring(narrow.begin(),narrow.end()).c_str());
#else
    const char* value=std::getenv(name);
#endif
    return value?std::filesystem::path(value):std::filesystem::path();
}
std::filesystem::path program_folder(){
#ifdef _WIN32
    std::wstring name(MAX_PATH,L'\0');
    while(true){
        const DWORD size=GetModuleFileNameW(nullptr,name.data(),DWORD(name.size()));
        if(!size)throw std::system_error(int(GetLastError()),std::system_category(),"Cannot locate the program folder");
        if(size<name.size()){name.resize(size);break;}
        name.resize(name.size()*2);
    }
    return std::filesystem::path(name).parent_path();
#else
    return std::filesystem::read_symlink("/proc/self/exe").parent_path();
#endif
}
void flush_streams(){std::fflush(stdout);std::fflush(stderr);}
}
const LauncherEnvironment& launcher_environment(){
    static const LauncherEnvironment environment=[]{
        LauncherEnvironment result;
        const auto pad=path_text(environment_path("RECOMPLAUNCHER_PAD"));
        result.launcher=path_text(environment_path("RECOMPLAUNCHER"))=="1";
        result.big_picture=path_text(environment_path("RECOMPLAUNCHER_MODE"))=="bigpicture";
        result.pad=pad=="xbox"?LauncherPad::Xbox:pad=="playstation"?LauncherPad::PlayStation:LauncherPad::Unknown;
        return result;
    }();
    return environment;
}
std::vector<std::filesystem::path> command_arguments(int argc,char** argv){
    std::vector<std::filesystem::path> result;
#ifdef _WIN32
    int count=0;
    if(wchar_t** wide=CommandLineToArgvW(GetCommandLineW(),&count)){
        for(int i=1;i<count;++i)result.emplace_back(wide[i]);
        LocalFree(wide);
        return result;
    }
#endif
    for(int i=1;i<argc;++i)result.emplace_back(argv[i]);
    return result;
}
std::string path_text(const std::filesystem::path& path){
#ifdef _WIN32
    const std::wstring& wide=path.native();
    const int size=WideCharToMultiByte(CP_UTF8,0,wide.data(),int(wide.size()),nullptr,0,nullptr,nullptr);
    if(size<=0)return {};
    std::string text(size_t(size),'\0');
    WideCharToMultiByte(CP_UTF8,0,wide.data(),int(wide.size()),text.data(),size,nullptr,nullptr);
    return text;
#else
    return path.native();
#endif
}
std::string utf8_text(std::string_view text){
#ifdef _WIN32
    const int bytes=int(text.size());
    if(bytes&&!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),bytes,nullptr,0)){
        const int size=MultiByteToWideChar(CP_ACP,0,text.data(),bytes,nullptr,0);
        if(size>0){
            std::wstring wide(size_t(size),L'\0');
            MultiByteToWideChar(CP_ACP,0,text.data(),bytes,wide.data(),size);
            return path_text(std::filesystem::path(wide));
        }
    }
#endif
    return std::string(text);
}
std::filesystem::path resolve_data_root(const std::filesystem::path& requested){
    auto data=requested;
    if(data.empty())data=environment_path("RECOMPLAUNCHER_DATA");
    if(data.empty()){
        const auto image=environment_path("APPIMAGE");
        if(!image.empty())data=std::filesystem::absolute(image).parent_path()/"ISS2000-data";
    }
    if(data.empty())data=program_folder()/"data";
    std::filesystem::create_directories(data);
    auto root=std::filesystem::canonical(data);
#ifdef _WIN32
    // Keep the drive letter of a mapped network drive, not the \\server\share behind it.
    if(root.native().starts_with(L"\\\\"))root=std::filesystem::absolute(data).lexically_normal();
#endif
    if(!std::filesystem::is_directory(root))throw std::runtime_error("The data path is not a folder: "+path_text(root));
    return root;
}
void open_log(const std::filesystem::path& data){
    const auto folder=data/"logs";
    const auto name=[&](int run){return folder/(run?"iss2000."+std::to_string(run)+".log":std::string("iss2000.log"));};
    std::error_code ignored;
    std::filesystem::create_directories(folder,ignored);
    std::filesystem::remove(name(4),ignored);
    for(int run=3;run>=0;--run)std::filesystem::rename(name(run),name(run+1),ignored);
    const auto path=name(0);
#ifdef _WIN32
    const int file=_wopen(path.c_str(),_O_WRONLY|_O_CREAT|_O_APPEND|_O_TEXT,_S_IREAD|_S_IWRITE);
#else
    const int file=::open(path.c_str(),O_WRONLY|O_CREAT|O_APPEND|O_CLOEXEC,0666);
#endif
    if(file<0){
        std::fprintf(stderr,"[Log] Cannot open %s; continuing without a log file\n",path_text(path).c_str());
        return;
    }
    flush_streams();
    // Both streams share one open file and its position, so neither overwrites what the
    // other wrote. A stream that cannot be redirected keeps its original target.
#ifdef _WIN32
    for(std::FILE* stream:{stdout,stderr}){
        // A windowed program started without a console has no descriptor to replace.
        if(_fileno(stream)<0&&!_wfreopen(L"NUL",L"w",stream))continue;
        // This runtime treats line buffering as full buffering.
        if(_dup2(file,_fileno(stream))==0)std::setvbuf(stream,nullptr,_IONBF,0);
    }
    _close(file);
#else
    if(::dup2(file,STDOUT_FILENO)>=0)std::setvbuf(stdout,nullptr,_IOLBF,BUFSIZ);
    ::dup2(file,STDERR_FILENO); // Never buffered.
    ::close(file);
#endif
    const auto& environment=launcher_environment();
    std::fprintf(stderr,"[Log] ISS2000 " ISS2000_VERSION_STRING " | mode: %s%s | data root: %s\n",
        environment.launcher?"RecompLauncher ":"standalone ",environment.big_picture?"Big Picture":"desktop",path_text(data).c_str());
}
bool on_main_thread(){return std::this_thread::get_id()==main_thread;}
bool dialogs_allowed(){return !dialogs_forbidden.load()&&!launcher_environment().big_picture;}
void forbid_dialogs(){dialogs_forbidden.store(true);}
void note_runtime_error(){runtime_failed.store(true);}
int pending_exit_code(){
    const int code=fatal_code.load();
    return code?code:runtime_failed.load()?exit_code::unexpected:exit_code::ok;
}
void end_process(int code){
    // Never unlocked, so no other save can start. The limit keeps a stuck disk from
    // holding the process open.
    (void)persistence_mutex.try_lock_for(std::chrono::seconds(10));
    flush_streams();
#ifdef _WIN32
    // _Exit() waits for the loader lock, which a stuck thread may be holding.
    TerminateProcess(GetCurrentProcess(),UINT(code));
#endif
    std::_Exit(code);
}
void fatal(int code,std::string_view message){
    const auto text=utf8_text(message);
    std::fprintf(stderr,"[Fatal] %s\n",text.c_str());
    flush_streams();
    int first=exit_code::ok;
    if(!fatal_code.compare_exchange_strong(first,code)){
        // Another thread is already ending the process, perhaps after its message is read.
        while(true)std::this_thread::sleep_for(std::chrono::hours(1));
    }
    if(dialogs_allowed())SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"ISS2000: execution stopped",text.c_str(),on_main_thread()?platform::window():nullptr);
    end_process(code);
}
}
