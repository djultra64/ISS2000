// Original project work: djultra64.
#pragma once
#include "runtime/input_preferences.hpp"
#include <cstdlib>
#include <cstdio>
#include <stdexcept>
#include <fstream>
#include <set>
#include <vector>

namespace iss2000::platform {
// Use distinct SDL buttons even for opposite C directions. Combining them on
// right-stick axes would lose simultaneous presses in the original packet.
inline constexpr ButtonBindings n64_buttons{
    SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_START,
    SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
    SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK,
    SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT
};
inline constexpr const char* n64_labels[]{
    "A","B","Start","Z","L","R","C Up","C Down","C Left","C Right",
    "D-pad Up","D-pad Down","D-pad Left","D-pad Right","Stick Right","Stick Up"
};

class N64AdapterSetup {
    std::vector<SDL_Joystick*> devices;
    SDL_Joystick* selected{};
    std::vector<std::string> inputs;
    bool releasing{};
    std::string original_title;
    std::set<std::string> loaded;
    static constexpr auto name="ISS2000 N64 Adapter";
    static_assert(std::size(n64_labels)==n64_buttons.size()+2);

    static std::string guid(SDL_JoystickGUID id){
        char text[33]{};
        SDL_JoystickGetGUIDString(id,text,sizeof(text));
        return text;
    }
    static auto path(const std::filesystem::path& data,const std::string& id){
        return data/("n64-"+id+".txt");
    }
    void title(SDL_Window* window,std::string message){
        SDL_SetWindowTitle(window,("N64 USB | "+message+" | Esc to cancel").c_str());
    }
    void prompt(SDL_Window* window){
        title(window,std::string(inputs.size()<n64_buttons.size()?"Press ":"Move ")+n64_labels[inputs.size()]);
    }
    void save(const std::filesystem::path& data){
        auto id=guid(SDL_JoystickGetGUID(selected));
        std::string mapping=id+","+name+",";
        for(size_t i=0;i<n64_buttons.size();++i)
            mapping+=std::string(SDL_GameControllerGetStringForButton(n64_buttons[i]))+":"+inputs[i]+",";
        for(size_t i=0;i<2;++i){
            const auto& axis=inputs[n64_buttons.size()+i];
            mapping+=i?"lefty:":"leftx:";
            mapping+=axis.substr(1);
            if(axis.front()!=(i?'-':'+'))mapping+="~";
            mapping+=",";
        }
        save_n64_mapping(path(data,id),mapping);
        if(SDL_GameControllerAddMapping(mapping.c_str())<0)throw std::runtime_error(SDL_GetError());
        loaded.insert(id);
    }
public:
    void load(const std::filesystem::path& data,int device){
        auto id=guid(SDL_JoystickGetDeviceGUID(device));
        if(!loaded.insert(id).second)return;
        std::ifstream file(path(data,id));
        std::string mapping;
        if(std::getline(file,mapping)&&mapping.starts_with(id+","+name+","))
            SDL_GameControllerAddMapping(mapping.c_str());
    }
    static bool mapped(SDL_GameController* controller){
        // SDL may display the hardware name even with a custom mapping.
        char* mapping=SDL_GameControllerMapping(controller);
        if(!mapping)return false;
        std::string_view text(mapping);
        const auto first=text.find(',');
        const bool result=first!=text.npos&&text.substr(first+1,text.find(',',first+1)-first-1)==name;
        SDL_free(mapping);
        return result;
    }
    bool active()const{return !devices.empty();}
    void begin(SDL_Window* window){
        if(original_title.empty())original_title=SDL_GetWindowTitle(window);
        for(int i=0;i<SDL_NumJoysticks();++i)
            if(auto* joystick=SDL_JoystickOpen(i))devices.push_back(joystick);
        if(active())prompt(window);
        else SDL_SetWindowTitle(window,"N64 USB | No joystick found. Connect it and press F8.");
    }
    void close(SDL_Window* window){
        for(auto* device:devices)SDL_JoystickClose(device);
        devices.clear();
        selected=nullptr;
        releasing=false;
        inputs.clear();
        SDL_SetWindowTitle(window,original_title.c_str());
    }
    // The first A press picks the device, including unmapped SDL joysticks.
    bool update(SDL_Window* window,const std::filesystem::path& data){
        if(!selected){
            for(auto* device:devices){
                for(int b=0;b<SDL_JoystickNumButtons(device);++b)
                    if(SDL_JoystickGetButton(device,b)){selected=device;break;}
                if(selected)break;
            }
            if(!selected)return false;
        }
        if(!SDL_JoystickGetAttached(selected)){close(window);return false;}
        std::string input;
        for(int b=0;b<SDL_JoystickNumButtons(selected);++b)
            if(SDL_JoystickGetButton(selected,b))input="b"+std::to_string(b);
        for(int h=0;h<SDL_JoystickNumHats(selected);++h){
            int value=SDL_JoystickGetHat(selected,h);
            if(value&&(value&(value-1)))return false;
            if(value)input="h"+std::to_string(h)+"."+std::to_string(value);
        }
        int strongest=releasing?9000:16000;
        for(int a=0;a<SDL_JoystickNumAxes(selected);++a){
            int value=SDL_JoystickGetAxis(selected,a);
            // Unused axes and trigger-style Z inputs can rest at an endpoint.
            Sint16 initial{};
            if(SDL_JoystickGetAxisInitialState(selected,a,&initial)&&
               std::abs(int(initial))>24000&&std::abs(value-initial)<9000)continue;
            if(std::abs(value)>strongest){
                strongest=std::abs(value);
                input=(value<0?"-a":"+a")+std::to_string(a);
            }
        }
        if(releasing){
            if(!input.empty())return false;
            releasing=false;
            if(inputs.size()==std::size(n64_labels)){
                try{save(data);}
                catch(const std::exception& error){
                    std::fprintf(stderr,"[N64] %s\n",error.what());
                    close(window);
                    SDL_SetWindowTitle(window,"N64 USB | Setup failed. Check the log and press F8 to retry.");
                    return false;
                }
                close(window);
                return true;
            }
            prompt(window);
        }else if(!input.empty()){
            const bool stick=inputs.size()>=n64_buttons.size();
            const bool axis=input.front()=='+'||input.front()=='-';
            bool invalid=stick&&!axis;
            for(size_t i=0;i<inputs.size();++i){
                if(inputs[i]==input)invalid=true;
                if(stick&&axis&&inputs[i].substr(1)==input.substr(1))invalid=true;
            }
            if(!invalid)inputs.push_back(input);
            releasing=true;
            title(window,invalid?"Invalid or repeated input. Release and retry":"Release all controls");
        }
        return false;
    }
};
}
