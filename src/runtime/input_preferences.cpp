// Original project work: djultra64.
#include "input_preferences.hpp"
#include "persistence_guard.hpp"
#include "json/json.hpp"
#include <atomic>
#include <fstream>
#include <random>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif
namespace iss2000 {
namespace {
using Json=nlohmann::json;
constexpr size_t limit=16384;
constexpr std::array<const char*,4> player_names{"p1","p2","p3","p4"};
const char* family_name(platform::Family family){
    switch(family){case platform::Family::Automatic:return "auto";case platform::Family::Xbox:return "xbox";case platform::Family::PlayStation:return "playstation";case platform::Family::Nintendo:return "switch";default:throw std::invalid_argument("Invalid manual controller family");}
}
const char* scheme_name(ControllerScheme scheme){
    switch(scheme){
    case ControllerScheme::Type1:return "type1";case ControllerScheme::Type2:return "type2";
    case ControllerScheme::Type3:return "type3";case ControllerScheme::Type4:return "type4";
    case ControllerScheme::Type5:return "type5";case ControllerScheme::Free:return "free";
    }
    throw std::invalid_argument("Invalid football controller scheme");
}
ControllerScheme parse_scheme(std::string_view name){
    for(auto scheme:{ControllerScheme::Type1,ControllerScheme::Type2,ControllerScheme::Type3,ControllerScheme::Type4,ControllerScheme::Type5,ControllerScheme::Free})
        if(name==scheme_name(scheme))return scheme;
    throw std::runtime_error("Unknown football controller scheme");
}
constexpr std::array<const char*,8> physical_names{"south","east","west","north","l1","r1","l2","r2"};
const char* physical_name(PhysicalControl control){
    if(unsigned(control)>=physical_names.size())throw std::invalid_argument("Invalid football physical control");
    return physical_names[unsigned(control)];
}
PhysicalControl parse_physical(std::string_view name){
    for(unsigned n=0;n<physical_names.size();++n)if(name==physical_names[n])return PhysicalControl(n);
    throw std::runtime_error("Unknown football physical control");
}
void validate(const InputPreferences& preferences){
    for(const auto& port:preferences.ports){
        family_name(port.manual_family);
        scheme_name(port.football_scheme);
        if(!valid_football_bindings(port.free_football_bindings))throw std::invalid_argument("Free football controls must be a complete permutation");
        for(auto button:port.bindings)if(int(button)<-1||button>=SDL_CONTROLLER_BUTTON_MAX)throw std::invalid_argument("Invalid controller button mapping");
    }
}
void target(const std::filesystem::path& path){
    auto type=std::filesystem::symlink_status(path).type();
    if(type!=std::filesystem::file_type::not_found&&type!=std::filesystem::file_type::regular)throw std::runtime_error("Input preferences must be a regular file");
}
void publish(const std::filesystem::path& path,std::string_view text,bool replace=true){
    static std::atomic_uint64_t sequence{};auto temporary=path;
    temporary+=".tmp-"+std::to_string(std::random_device{}())+"-"+std::to_string(sequence++);
#ifdef _WIN32
    HANDLE file=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot create input preferences temporary file");
    DWORD count{};bool okay=WriteFile(file,text.data(),DWORD(text.size()),&count,nullptr)&&count==text.size()&&FlushFileBuffers(file);CloseHandle(file);
    if(!okay){DeleteFileW(temporary.c_str());throw std::runtime_error("Cannot synchronize input preferences");}
    DWORD flags=MOVEFILE_WRITE_THROUGH;if(replace)flags|=MOVEFILE_REPLACE_EXISTING;
    if(!MoveFileExW(temporary.c_str(),path.c_str(),flags)){DeleteFileW(temporary.c_str());throw std::runtime_error("Cannot publish input preferences");}
#else
    int file=open(temporary.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600);
    if(file<0)throw std::runtime_error("Cannot create input preferences temporary file");
    size_t offset=0;bool okay=true;
    while(offset<text.size()){
        auto count=write(file,text.data()+offset,text.size()-offset);if(count<0&&errno==EINTR)continue;
        if(count<=0){okay=false;break;}offset+=size_t(count);
    }
    if(okay&&fsync(file))okay=false;
    if(close(file))okay=false;
    if(!okay){unlink(temporary.c_str());throw std::runtime_error("Cannot synchronize input preferences");}
    if(replace?rename(temporary.c_str(),path.c_str()):link(temporary.c_str(),path.c_str())){unlink(temporary.c_str());throw std::runtime_error("Cannot publish input preferences");}
    if(!replace&&unlink(temporary.c_str()))throw std::runtime_error("Cannot remove input preferences temporary file");
    int directory=open(path.parent_path().c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC);
    if(directory<0)throw std::runtime_error("Cannot open input preferences directory for synchronization");
    bool synced=fsync(directory)==0;int closed=close(directory);
    if(!synced||closed)throw std::runtime_error("Cannot synchronize input preferences directory");
#endif
}
Json serialize_port(const platform::PortPreferences& port){
    Json buttons=Json::array(),football=Json::array();
    for(auto button:port.bindings)buttons.push_back(int(button));
    for(auto control:port.free_football_bindings)football.push_back(physical_name(control));
    return {{"manualFamily",family_name(port.manual_family)},{"buttons",buttons},{"vibration",port.vibration},
        {"footballScheme",scheme_name(port.football_scheme)},{"freeFootballBindings",football}};
}
// Four complete ports. Fields a legacy port may omit keep the values already in preferences.
void parse_ports(const Json& ports,bool legacy,InputPreferences& preferences){
    // Preserve v1 comparisons. Use an unsigned upper bound in v2 so large unsigned JSON values cannot wrap to -1.
    const Json button_limit=legacy?Json(SDL_CONTROLLER_BUTTON_MAX):Json(unsigned(SDL_CONTROLLER_BUTTON_MAX));
    for(unsigned i=0;i<4;++i){
        const auto& port=ports[i];
        if(!port.is_object()||!port.contains("manualFamily")||!port["manualFamily"].is_string()||!port.contains("buttons")||!port["buttons"].is_array()||port["buttons"].size()!=size_t(platform::Action::Count))throw std::runtime_error("Invalid controller preferences");
        const bool football=port.contains("footballScheme");
        if(football!=port.contains("freeFootballBindings")||
           port.size()!=2+unsigned(port.contains("vibration"))+2*unsigned(football))throw std::runtime_error("Invalid controller preference fields");
        if(football){
            if(!port["footballScheme"].is_string()||!port["freeFootballBindings"].is_array()||port["freeFootballBindings"].size()!=8)
                throw std::runtime_error("Invalid football controller preferences");
            auto& output=preferences.ports[i];output.football_scheme=parse_scheme(port["footballScheme"].get<std::string>());
            for(unsigned action=0;action<output.free_football_bindings.size();++action){
                const auto& control=port["freeFootballBindings"][action];
                if(!control.is_string())throw std::runtime_error("Football physical controls must be named positions");
                output.free_football_bindings[action]=parse_physical(control.get<std::string>());
            }
        }
        if(port.contains("vibration")){if(!port["vibration"].is_boolean())throw std::runtime_error("Vibration preference must be a boolean");preferences.ports[i].vibration=port["vibration"].get<bool>();}
        auto family=port["manualFamily"].get<std::string>();
        if(family=="auto")preferences.ports[i].manual_family=platform::Family::Automatic;
        else if(family=="xbox")preferences.ports[i].manual_family=platform::Family::Xbox;
        else if(family=="playstation")preferences.ports[i].manual_family=platform::Family::PlayStation;
        else if(family=="switch")preferences.ports[i].manual_family=platform::Family::Nintendo;
        else throw std::runtime_error("Unknown manual controller family");
        for(unsigned action=0;action<size_t(platform::Action::Count);++action){
            const auto& value=port["buttons"][action];
            if(!value.is_number_integer()||value<-1||value>=button_limit)throw std::runtime_error("Invalid controller button mapping");
            preferences.ports[i].bindings[action]=SDL_GameControllerButton(value.get<int>());
        }
    }
    validate(preferences);
}
InputPreferences parse_preferences(std::string_view text,bool& legacy){
    if(text.size()>limit)throw std::runtime_error("Input preferences exceed size limit");
    std::vector<std::set<std::string>> keys;
    auto json=Json::parse(text.begin(),text.end(),[&](int,Json::parse_event_t event,Json& value){
        if(event==Json::parse_event_t::object_start)keys.emplace_back();
        if(event==Json::parse_event_t::key&&!keys.back().insert(value.get<std::string>()).second)throw std::runtime_error("Duplicate input preferences key");
        if(event==Json::parse_event_t::object_end)keys.pop_back();
        return true;
    });
    if(!json.is_object()||!json.contains("schemaVersion")||!json["schemaVersion"].is_number_integer()||
       (json["schemaVersion"]!=1&&json["schemaVersion"]!=2)||
       json.size()!=1+unsigned(json.contains("ports"))+unsigned(json.contains("players")))throw std::runtime_error("Invalid input preferences schema");
    InputPreferences preferences;
    // The ports array marks a v1 file. Its version number does not: the launcher can
    // edit the file, and add players, before the game has migrated it.
    legacy=json.contains("ports");
    if(legacy){
        const auto& ports=json["ports"];
        if(!ports.is_array()||ports.size()!=4)throw std::runtime_error("Invalid input preferences schema");
        parse_ports(ports,true,preferences);
    }
    if(!json.contains("players"))return preferences;
    const auto& players=json["players"];
    if(!players.is_object())throw std::runtime_error("Invalid input preferences schema");
    // Complete only object-shaped players before applying the strict field checks.
    Json complete=Json::array();unsigned seen=0;
    for(unsigned i=0;i<player_names.size();++i){
        auto port=serialize_port(preferences.ports[i]);
        if(players.contains(player_names[i])){
            const auto& fields=players[player_names[i]];
            if(!fields.is_object())throw std::runtime_error("Invalid controller preferences");
            port.update(fields);++seen;
        }
        complete.push_back(std::move(port));
    }
    if(seen!=players.size())throw std::runtime_error("Invalid input preferences players");
    parse_ports(complete,false,preferences);
    return preferences;
}
InputPreferences read_preferences(const std::filesystem::path& data,bool for_save){
    auto path=data/"input-preferences.json";target(path);if(!std::filesystem::exists(path))return {};
    if(std::filesystem::file_size(path)>limit)throw std::runtime_error("Input preferences exceed size limit");
    std::ifstream input(path,std::ios::binary);if(!input.is_open())throw std::runtime_error("Cannot open input preferences");
    std::string text(limit+1,'\0');input.read(text.data(),text.size());
    if(input.bad())throw std::runtime_error("Cannot read input preferences");
    text.resize(size_t(input.gcount()));input.close();
    bool legacy=false;auto preferences=parse_preferences(text,legacy);
    if(legacy){
        try{
            auto backup=data/"input-preferences.v1.json";target(backup);
            if(!std::filesystem::exists(backup))publish(backup,text,false);
            if(!for_save)publish(path,serialize_input_preferences(preferences));
        }catch(const std::exception&){
            // Startup can use the parsed values. A save must never skip a failed backup.
            if(for_save)throw;
        }
    }
    return preferences;
}
}
InputPreferences default_input_preferences(){return {};}
InputPreferences parse_input_preferences(std::string_view text){bool legacy=false;return parse_preferences(text,legacy);}
std::string serialize_input_preferences(const InputPreferences& preferences){
    validate(preferences);Json json{{"schemaVersion",2},{"players",Json::object()}};
    for(unsigned i=0;i<player_names.size();++i)json["players"][player_names[i]]=serialize_port(preferences.ports[i]);
    return json.dump(2)+"\n";
}
InputPreferences load_input_preferences(const std::filesystem::path& data){return read_preferences(data,false);}
void prepare_input_preferences_save(const std::filesystem::path& data){(void)read_preferences(data,true);}
void save_input_preferences(const std::filesystem::path& data,const InputPreferences& preferences){
    std::lock_guard guard(persistence_mutex);
    auto text=serialize_input_preferences(preferences);prepare_input_preferences_save(data);
    publish(data/"input-preferences.json",text);
}
void save_n64_mapping(const std::filesystem::path& path,std::string_view mapping){
    target(path);
    publish(path,mapping);
}
InputPreferences capture_input_preferences(){return {platform::port_preferences()};}
void apply_input_preferences(const InputPreferences& preferences){validate(preferences);platform::apply_port_preferences(preferences.ports);}
}
