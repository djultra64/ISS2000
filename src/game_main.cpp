#include "runtime/pal_real_names.hpp"
// Original project work: djultra64.
#include "platform.hpp"
#include "renderer_settings.hpp"
#include "runtime/native_game.hpp"
#include "runtime/game_revision.hpp"
#include "runtime/rom_image.hpp"
#include "runtime/pak_services.hpp"
#include "runtime/input_preferences.hpp"
#include "runtime/pal_options_skin.hpp"
#include "runtime/pal_controller_screen.hpp"
#include "runtime/menu_sprite_runtime.hpp"
#include "runtime/launcher_env.hpp"
#include "runtime/prepare_command.hpp"
#include "iss2000_version.h"
#include <librecomp/game.hpp>
#include <librecomp/overlays.hpp>
#include <ultramodern/config.hpp>
#include <nfd.h>
#define XXH_INLINE_ALL
#include <xxHash/xxhash.h>
#include <filesystem>
#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
namespace exit_code=iss2000::exit_code;
enum class Mode {Play,ValidateRom,Prepare,Help,Version};
struct Arguments {Mode mode=Mode::Play;std::filesystem::path rom,data;};
struct UsageError:std::runtime_error {using std::runtime_error::runtime_error;};
Arguments parse_arguments(const std::vector<std::filesystem::path>& arguments){
    Arguments result;
    bool prepare=false,help=false,version=false;
    std::string rom_option;
    for(std::size_t i=0;i<arguments.size();++i){
        auto option=iss2000::path_text(arguments[i]);
        // --rom=FILE passes a name that starts with -- and lets RecompLauncher leave the
        // ROM out as a whole argument.
        std::filesystem::path attached;bool has_attached=false;
        for(const std::string name:{"--rom","--validate-rom","--data-dir","--game"}){
            if(!option.starts_with(name+"="))continue;
            attached=arguments[i].native().substr(name.size()+1);has_attached=true;
            option=name;break;
        }
        const auto value=[&]()->std::filesystem::path{
            if(has_attached){
                if(attached.empty())throw UsageError("Missing value for "+option);
                return attached;
            }
            const auto next=i+1<arguments.size()?iss2000::path_text(arguments[i+1]):std::string();
            if(next.empty())throw UsageError("Missing value for "+option);
            if(next.starts_with("--"))throw UsageError("Missing value for "+option+" before "+next+". For a name that starts with --, use "+option+"=NAME");
            return arguments[++i];
        };
        const auto rom=[&](const std::string& name,std::filesystem::path file){
            if(rom_option==name)throw UsageError(name+" was given more than once");
            if(!rom_option.empty())throw UsageError(name+" cannot be combined with "+rom_option);
            rom_option=name;result.rom=std::move(file);
        };
        if(option=="--help")help=true;
        else if(option=="--version")version=true;
        else if(option=="--prepare")prepare=true;
        else if(option=="--data-dir")result.data=value();
        else if(option=="--rom"||option=="--validate-rom"||option=="--game")rom(option,value());
        else throw UsageError("Unknown option: "+option);
    }
    if(prepare&&!rom_option.empty()&&rom_option!="--game")throw UsageError("--prepare cannot be combined with "+rom_option);
    if(!prepare&&rom_option=="--game")throw UsageError("--game needs --prepare");
    result.mode=help?Mode::Help:version?Mode::Version:prepare?Mode::Prepare:rom_option=="--validate-rom"?Mode::ValidateRom:Mode::Play;
    return result;
}
int validate_rom(const std::filesystem::path& rom){
    try{
        const auto image=iss2000::read_rom_image(rom);
        std::cout<<"{\"rom_valid\":true,\"bytes\":"<<image.size()<<"}\n"<<std::flush;return exit_code::ok;
    }catch(const std::runtime_error& error){
        std::cerr<<"ISS2000 ROM error: "<<iss2000::utf8_text(error.what())<<'\n';return exit_code::wrong_rom;
    }
}
// The settings and storage code reports failures as plain runtime errors, so each
// startup step supplies its own exit code.
template<class Step> auto run_step(int code,const char* failure,Step step){
    try{return step();}
    catch(const std::exception& error){iss2000::fatal(code,std::string(failure)+": "+iss2000::utf8_text(error.what()));}
}
}

int main(int argc,char** argv){
    try{
        Arguments arguments;
        try{arguments=parse_arguments(iss2000::command_arguments(argc,argv));}
        catch(const UsageError& error){std::fprintf(stderr,"ISS2000: %s\n",error.what());return exit_code::usage;}
        if(arguments.mode!=Mode::Play)iss2000::forbid_dialogs();
        switch(arguments.mode){
        case Mode::Help:
            std::fputs("ISS2000 " ISS2000_VERSION_STRING " | djultra64\n"
                "  iss2000 [--rom FILE] [--data-dir DIR]             Play\n"
                "  iss2000 --validate-rom FILE                       Check a ROM and exit\n"
                "  iss2000 --prepare [--game FILE] [--data-dir DIR]  Check and import a ROM without a window\n"
                "  iss2000 --help | --version\n"
                "FILE and DIR can also follow an equals sign, as in --rom=FILE. Names that start with -- need that form.\n",stdout);
            std::fflush(stdout);return exit_code::ok;
        case Mode::Version:std::fputs("ISS2000 " ISS2000_VERSION_STRING "\n",stdout);std::fflush(stdout);return exit_code::ok;
        case Mode::ValidateRom:return validate_rom(arguments.rom);
        case Mode::Prepare:return iss2000::prepare_command(arguments.data,arguments.rom);
        case Mode::Play:break;
        }
        const auto data=run_step(exit_code::data_write,"The data folder cannot be used",[&]{return iss2000::resolve_data_root(arguments.data);});
        iss2000::open_log(data);
        iss2000::platform::initialize();
        const auto stored=data/iss2000::active_revision().storage_name;
        auto input=arguments.rom;
        const bool from_storage=input.empty()&&std::filesystem::exists(stored);
        if(from_storage)input=stored;
        std::vector<uint8_t> image;
        while(true){
            if(input.empty()){
                if(!iss2000::dialogs_allowed())iss2000::fatal(exit_code::stored_rom,"There is no imported ROM. Set the game up again with your own copy.");
                const std::string prompt=std::string("Select your own International Superstar Soccer 2000 ")+iss2000::active_revision().description+" ROM. ZIP, Z64, N64 and V64 are supported. It will be imported into this portable folder.";
                SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION,"ISS2000: select your ROM",prompt.c_str(),iss2000::platform::window());
                if(NFD_Init()!=NFD_OKAY)throw std::runtime_error("Cannot open ROM file selector");
                nfdu8char_t* selection=nullptr;nfdu8filteritem_t filters[]={{"ISS2000 ROM","zip,z64,n64,v64"}};
                auto selected=NFD_OpenDialogU8(&selection,filters,1,nullptr);
                if(selected==NFD_CANCEL){NFD_Quit();iss2000::platform::shutdown();return 0;}
                if(selected!=NFD_OKAY){NFD_Quit();throw std::runtime_error("ROM selection failed");}
                input=std::filesystem::u8path(selection);NFD_FreePathU8(selection);NFD_Quit();
            }
            try{image=iss2000::read_rom_image(input);break;}
            catch(const std::exception& error){
                if(!iss2000::dialogs_allowed())iss2000::fatal(from_storage?exit_code::stored_rom:exit_code::wrong_rom,
                    std::string(from_storage?"The imported ROM is damaged: ":"The ROM cannot be used: ")+iss2000::utf8_text(error.what()));
                SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"ISS2000: ROM not supported",error.what(),iss2000::platform::window());
                input.clear();
            }
        }
        run_step(exit_code::data_write,"The ROM cannot be stored",[&]{iss2000::ensure_rom_storage(stored,image);});
#ifdef ISS2000_PAL_ENGLISH
        if(!iss2000::pal_real_names_override().configure(image,iss2000::pal_default_real_names()))throw std::runtime_error("Historical player names do not match the supported PAL release");
        if(!iss2000::configure_pal_options_skin(image))throw std::runtime_error("Original menu artwork does not match the supported PAL release");
        if(!iss2000::configure_menu_sprite_runtime(image))throw std::runtime_error("Original menu sprite profile does not match the supported PAL release");
        if(!iss2000::configure_pal_controller_screen(image))throw std::runtime_error("Original Controller artwork does not match the supported PAL release");
#endif
        run_step(exit_code::settings,"Cannot read input-preferences.json",[&]{iss2000::apply_input_preferences(iss2000::load_input_preferences(data));});
        const auto selected_graphics=run_step(exit_code::settings,"Cannot read graphics.json",[&]{return iss2000::load_graphics_settings(data);});
        iss2000::platform::set_render_settings(selected_graphics);
        run_step(exit_code::data_write,"Cannot write graphics.json",[&]{
            if(!std::filesystem::exists(data/"graphics.json"))iss2000::save_graphics_settings(data,selected_graphics);
        });
#ifdef ISS2000_PAL_ENGLISH
        const auto saves=data/"saves"/iss2000::active_revision().id;
#else
        const auto saves=data/"saves";
#endif
        run_step(exit_code::data_write,"Cannot use the Controller Pak storage",[&]{
            try{iss2000::configure_paks(saves,true);}
            catch(const iss2000::PakSettingsError& error){iss2000::fatal(exit_code::settings,"Cannot read controller-paks.json in "+iss2000::path_text(saves)+": "+iss2000::utf8_text(error.what()));}
        });
        for(unsigned port=0;port<4;++port)iss2000::set_pak_port_connected(port,
            iss2000::platform::input_callbacks().get_connected_device_info(int(port)).connected_device!=ultramodern::input::Device::None);
        recomp::register_config_path(data);
        iss2000::initialize_native_game();
        recomp::GameEntry game{};
        game.rom_hash=XXH3_64bits(image.data(),image.size());game.internal_name="I.S.S.2000";
        game.display_name="International Superstar Soccer 2000";
#ifdef ISS2000_PAL_ENGLISH
        game.game_id=u8"iss2000-pal-en-de";
#else
        game.game_id=u8"iss2000-us";
#endif
        game.mod_game_id="iss2000";
        game.is_enabled=true;game.save_type=recomp::SaveType::None;
        game.entrypoint_address=S32(0x80000400);
        game.entrypoint=[](uint8_t* rdram,recomp_context* ctx){iss2000::platform::notify_guest_started();iss2000::enter_game(rdram,ctx);};
        game.on_init_callback=iss2000::on_game_init;
        recomp::register_game(game);
        ultramodern::renderer::GraphicsConfig graphics{};
        graphics.developer_mode=false;graphics.res_option=ultramodern::renderer::Resolution::Original;
        graphics.wm_option=ultramodern::renderer::WindowMode::Windowed;graphics.hr_option=ultramodern::renderer::HUDRatioMode::Original;
        graphics.api_option=ultramodern::renderer::GraphicsApi::Vulkan;graphics.ar_option=ultramodern::renderer::AspectRatio::Original;
        graphics.msaa_option=ultramodern::renderer::Antialiasing::None;graphics.rr_option=ultramodern::renderer::RefreshRate::Original;
        graphics.hpfb_option=ultramodern::renderer::HighPrecisionFramebuffer::Off;graphics.ds_option=1;graphics.rr_manual_value=60;
        ultramodern::renderer::set_graphics_config(graphics);
        char app[]="iss2000";char flag[]="--game";char id[]="iss2000";char* runtime_args[]={app,flag,id};
        recomp::Configuration config{};config.argc=3;config.argv=runtime_args;config.project_version={ISS2000_VERSION_MAJOR,ISS2000_VERSION_MINOR,ISS2000_VERSION_PATCH,""};
        config.window_handle=iss2000::platform::render_window();config.rsp_callbacks={iss2000::platform::rsp_microcode};
        config.renderer_callbacks=iss2000::platform::renderer_callbacks();config.audio_callbacks=iss2000::platform::audio_callbacks();
        config.input_callbacks=iss2000::platform::input_callbacks();config.gfx_callbacks=iss2000::platform::gfx_callbacks();
        config.error_handling_callbacks={[](const char* message){iss2000::note_runtime_error();iss2000::runtime_message(message);}};
        std::fprintf(stderr,"[Launch] ISS2000 " ISS2000_VERSION_STRING " | djultra64. Portable data: %s\n",iss2000::path_text(data).c_str());
        recomp::start(config);
        iss2000::shutdown_paks();iss2000::platform::shutdown();return iss2000::pending_exit_code();
    }catch(const std::filesystem::filesystem_error& error){iss2000::fatal(exit_code::data_write,iss2000::utf8_text(error.what()));}
    catch(const std::exception& error){iss2000::fatal(exit_code::unexpected,iss2000::utf8_text(error.what()));}
}
