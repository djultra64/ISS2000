// Original project work: djultra64.
#include "runtime/prepare_command.hpp"
#include "runtime/game_revision.hpp"
#include "runtime/launcher_env.hpp"
#include "runtime/rom_image.hpp"
#include <array>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif
namespace iss2000 {
namespace {
void print_line(const std::string& text){
    std::fprintf(stdout,"%s\n",text.c_str());std::fflush(stdout);
}
// The lock file and primitive of rom_image.cpp's importer, so no import can be
// writing while its leftovers are removed. Release it before ensure_rom_storage:
// that call takes the same lock through a handle of its own.
class ImportLock {
#ifdef _WIN32
    HANDLE file_=INVALID_HANDLE_VALUE;
    OVERLAPPED range_{};
#else
    int file_=-1;
#endif
public:
    explicit ImportLock(std::filesystem::path path){
        path+=".import-lock";
#ifdef _WIN32
        file_=CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,
            FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(file_!=INVALID_HANDLE_VALUE&&!LockFileEx(file_,LOCKFILE_EXCLUSIVE_LOCK,0,MAXDWORD,MAXDWORD,&range_)){
            CloseHandle(file_);file_=INVALID_HANDLE_VALUE;
        }
#else
        file_=::open(path.c_str(),O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW,0600);
        while(file_>=0&&::flock(file_,LOCK_EX)<0){
            if(errno==EINTR)continue;
            ::close(file_);file_=-1;
        }
#endif
    }
    ImportLock(const ImportLock&)=delete;
    ImportLock& operator=(const ImportLock&)=delete;
    ~ImportLock(){
        if(!held())return;
#ifdef _WIN32
        UnlockFileEx(file_,0,MAXDWORD,MAXDWORD,&range_);CloseHandle(file_);
#else
        ::flock(file_,LOCK_UN);::close(file_);
#endif
    }
    bool held()const{
#ifdef _WIN32
        return file_!=INVALID_HANDLE_VALUE;
#else
        return file_>=0;
#endif
    }
};
// An import cut short leaves its temporary image behind. This is housekeeping: a
// folder that cannot be written is reported by the import itself. The player's chosen
// file is never removed, whatever its name.
void remove_leftover_imports(const std::filesystem::path& stored,const std::filesystem::path& game){
    const ImportLock lock(stored);
    if(!lock.held())return;
    std::error_code error;
    std::vector<std::filesystem::path> leftovers;
    for(auto entry=std::filesystem::directory_iterator(stored.parent_path(),error);
            !error&&entry!=std::filesystem::directory_iterator();entry.increment(error)){
        if(rom_detail::is_temporary_import(entry->path(),stored))leftovers.push_back(entry->path());
    }
    for(const auto& path:leftovers){
        if(!game.empty()){
            std::error_code unknown;
            if(std::filesystem::equivalent(path,game,unknown)||unknown)continue;
        }
        std::filesystem::remove(path,error);
    }
}
// The game loads the stored file as raw bytes, so a valid ROM in another byte
// order or in an archive still has to be imported.
bool stored_rom_ready(const std::filesystem::path& stored){
    std::error_code error;
    if(!std::filesystem::is_regular_file(std::filesystem::symlink_status(stored,error)))return false;
    constexpr std::array<std::uint8_t,4> canonical{0x80,0x37,0x12,0x40};
    std::array<std::uint8_t,4> magic{};
    {
        std::ifstream input(stored,std::ios::binary);
        if(!input.read(reinterpret_cast<char*>(magic.data()),std::streamsize(magic.size())))return false;
    }
    if(magic!=canonical)return false;
    try{(void)read_rom_image(stored);return true;}catch(const std::runtime_error&){return false;}
}
// Cartridge identities from config/roms.
struct Release {const GameRevision* revision;std::string_view cartridge;const char* name;};
constexpr Release usa_release{&us_revision,"NISE","USA"};
constexpr Release europe_release{&pal_revision,"NISX","European (English/German)"};
#ifdef ISS2000_PAL_ENGLISH
constexpr Release wanted_release=europe_release,other_release=usa_release;
#else
constexpr Release wanted_release=usa_release,other_release=europe_release;
#endif
// The reader reports every other ROM as a digest mismatch. Name the release when
// the refused file identifies itself; otherwise keep the reader's reason.
std::string refusal(const std::filesystem::path& game,const std::string& reason){
    constexpr std::size_t rom_bytes=16u*1024u*1024u;
    const std::string wanted=wanted_release.name;
    std::error_code error;
    if(std::filesystem::file_size(game,error)==rom_bytes&&!error){
        std::vector<std::uint8_t> bytes(rom_bytes);
        std::ifstream input(game,std::ios::binary);
        if(input.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(bytes.size()))){
            try{
                const auto image=rom_detail::normalize_byte_order(bytes);
                const std::string cartridge(image.begin()+0x3B,image.begin()+0x3F);
                if(cartridge==other_release.cartridge||rom_detail::sha256_hex(image)==other_release.revision->sha256)
                    return std::string("This is the ")+other_release.name+" release. The game needs the "+wanted+" release.";
                if(cartridge==wanted_release.cartridge)
                    return "This "+wanted+" ROM is damaged or modified. Choose an unmodified copy.";
            }catch(const std::runtime_error&){} // Not an N64 image.
        }
    }
    return "This file can't be used: "+reason+". Choose your own "+wanted+" ROM.";
}
}
int prepare_command(const std::filesystem::path& data_dir,const std::filesystem::path& game){
    try{
        std::filesystem::path data;
        try{data=resolve_data_root(data_dir);}
        catch(const std::runtime_error& error){
            print_line("The data folder can't be used: "+utf8_text(error.what()));return exit_code::data_write;
        }
        const auto stored=data/active_revision().storage_name;
        remove_leftover_imports(stored,game);
        print_line("progress 0.1 Checking your ROM");
        std::vector<std::uint8_t> image;
        if(!game.empty()){
            // A new choice is always checked, even when a good ROM is already stored.
            try{image=read_rom_image(game);}
            catch(const std::runtime_error& error){
                print_line("wrong-input game "+refusal(game,utf8_text(error.what())));return exit_code::wrong_rom;
            }
        }
        if(stored_rom_ready(stored)){print_line("progress 1 Already built");return exit_code::ok;}
        if(game.empty()){
            try{image=read_rom_image(stored);}
            catch(const std::runtime_error& error){
                std::error_code status;
                if(std::filesystem::exists(stored,status))
                    print_line("The imported ROM is damaged ("+utf8_text(error.what())+"). Choose your ROM and set the game up again.");
                else print_line("There is no imported ROM. Choose your ROM and set the game up again.");
                return exit_code::stored_rom;
            }
        }
        print_line("progress 0.6 Importing your ROM");
        try{ensure_rom_storage(stored,image);}
        catch(const std::runtime_error& error){
            print_line("The ROM couldn't be imported: "+utf8_text(error.what()));return exit_code::data_write;
        }
        print_line("progress 1 Ready");
        return exit_code::ok;
    }catch(const std::exception& error){
        print_line("Setup stopped: "+utf8_text(error.what()));return exit_code::unexpected;
    }
}
}
