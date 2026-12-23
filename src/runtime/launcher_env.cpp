// Original project work: djultra64.
#include "runtime/launcher_env.hpp"
#include "platform.hpp"
#include "iss2000_version.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <system_error>
#include <thread>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif
namespace iss2000 {
namespace {
std::atomic<bool> dialogs_forbidden{false};
std::atomic<int> fatal_code{exit_code::ok};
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
    // A mapped network drive resolves to \\server\share, which the settings readers
    // cannot walk one component at a time. Keep its drive letter.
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
    // Try the file first: a failed reopen would close the standard streams.
    if(!std::ofstream(path,std::ios::app)){
        std::fprintf(stderr,"[Log] Cannot open %s; continuing without a log file\n",path_text(path).c_str());
        return;
    }
    flush_streams();
    // Both streams append, so neither overwrites what the other wrote.
    for(std::FILE* stream:{stdout,stderr}){
#ifdef _WIN32
        // This runtime treats line buffering as full buffering.
        if(_wfreopen(path.c_str(),L"a",stream))std::setvbuf(stream,nullptr,_IONBF,0);
#else
        if(std::freopen(path.c_str(),"a",stream))std::setvbuf(stream,nullptr,_IOLBF,BUFSIZ);
#endif
    }
    const auto& environment=launcher_environment();
    std::fprintf(stderr,"[Log] ISS2000 " ISS2000_VERSION_STRING " | mode: %s%s | data root: %s\n",
        environment.launcher?"RecompLauncher ":"standalone ",environment.big_picture?"Big Picture":"desktop",path_text(data).c_str());
}
bool dialogs_allowed(){return !dialogs_forbidden.load()&&!launcher_environment().big_picture;}
void forbid_dialogs(){dialogs_forbidden.store(true);}
int pending_exit_code(){return fatal_code.load();}
void fatal(int code,std::string_view message){
    const auto text=utf8_text(message);
    std::fprintf(stderr,"[Fatal] %s\n",text.c_str());
    flush_streams();
    int first=exit_code::ok;
    if(!fatal_code.compare_exchange_strong(first,code)){
        // Another thread is already showing its message. Leave time to read it.
        std::this_thread::sleep_for(std::chrono::seconds(30));
        std::_Exit(first);
    }
    if(dialogs_allowed())SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"ISS2000: execution stopped",text.c_str(),platform::window());
    flush_streams();
    std::_Exit(code);
}
}
