#pragma once
#include "cinema.h"
#include <fstream>
#include <sstream>
#include <cmath>

namespace shoal {
// Slopes specify a direction in the sky. Exposure, solar intensity and
// indirect light are in stops. Warmth controls the incident spectrum,
// not a lookup performed on the resolved image.
struct LightSetting {
    float x=0,z=0,ev=0,sun=0,sky=0,warm=0,dust=0,spot=0,bloom=1,air=0;
    static LightSetting read(const View& view){
        float inv=1.f/std::max(.015f,view.sunDir.y);
        return {view.sunDir.x*inv,view.sunDir.z*inv,log2f(std::max(.00001f,view.exposure)),0,0,0,view.dust,view.spot,view.bloom,0};
    }
    void apply(View& v)const{
        v.sunDir=norm({x,1.f,z});
        v.exposure=exp2f(ev);
        v.solarGain={exp2f(sun+.474f*warm),exp2f(sun+.027f*warm),exp2f(sun-.835f*warm)};
        v.skyGain={exp2f(sky+.783f*air),exp2f(sky+.103f*air),exp2f(sky-.861f*air)};
        v.dust=dust;v.spot=spot;v.bloom=bloom;
    }
};
static_assert(sizeof(LightSetting)==40);
class LightingTrack {
    struct Key {int begin,end,stamp;LightSetting value;};
    std::array<std::vector<Key>,Take::count+1> clips;
public:
    void load(){
        std::ifstream in("assets/illumination.txt");
        std::string line;
        while(std::getline(in,line)){
            if(line.empty()||line[0]=='#')continue;
            std::istringstream read(line);
            int i;
            Key key;
            auto& L=key.value;
            if(!(read>>i>>key.begin>>key.end>>key.stamp>>L.x>>L.z>>L.ev>>L.sun>>L.sky>>L.warm>>L.dust>>L.spot>>L.bloom>>L.air)||
               i<=0||i>Take::count||key.begin<0||key.end>Take::lengths[i]||
               key.stamp<key.begin||key.stamp>=key.end)
                throw std::runtime_error("Invalid lighting key");
            clips[i].push_back(key);
        }
    }
    void apply(View& v,const Take& t)const{
        int frame=t.now/2;
        const Key* previous=nullptr;
        for(auto& k:clips[t.index]){
            if(k.begin>frame)break;
            if(frame>=k.end)continue;
            if(frame>=k.stamp){previous=&k;continue;}
            if(!previous){k.value.apply(v);return;}
            float f=float(frame-previous->stamp)/(k.stamp-previous->stamp);
            float u=f*(1.f+.42f*(1.f-f)*(2.f*f-1.f));
            auto mix=[u](float x,float y){return x+(y-x)*u;};
            auto& a=previous->value;auto& b=k.value;
            LightSetting light{mix(a.x,b.x),mix(a.z,b.z),mix(a.ev,b.ev),mix(a.sun,b.sun),mix(a.sky,b.sky),
                mix(a.warm,b.warm),mix(a.dust,b.dust),mix(a.spot,b.spot),mix(a.bloom,b.bloom),mix(a.air,b.air)};
            light.apply(v);return;
        }
        if(previous)previous->value.apply(v);
    }
};
}
