#pragma once
#include "cinema.h"
#include <fstream>
#include <vector>
#include <cstdint>
#include <stdexcept>

namespace shoal {
// World-space camera samples. Six scalar values per key, with independent
// shot boundaries to avoid interpolating through geometry at a film cut.
class CourtCameras {
    struct Lens { V position; float heading, elevation, fov; };
    static_assert(sizeof(Lens)==24);
    struct Segment {
        uint32_t first=0, end=0, spacing=0;
        std::vector<Lens> keys;
    };
    std::array<std::vector<Segment>,Take::count+1> clips;
public:
    void load() {
        std::ifstream in("assets/court-poses.bin", std::ios::binary);
        auto number=[&](){
            uint32_t value=0;
            if(!in.read(reinterpret_cast<char*>(&value),sizeof(value)))throw std::runtime_error("Missing or incomplete court camera tracks");
            return value;
        };
        if(number()!=0x53434d31u)throw std::runtime_error("Invalid court camera tracks");
        auto count=number();
        if(count>256)throw std::runtime_error("Invalid court camera cut count");
        for(unsigned i=0;i<count;++i){
            auto clip=number();
            if(!clip||clip>Take::count)throw std::runtime_error("Invalid camera clip");
            auto& seq=clips[clip];
            Segment s;
            s.first=number();s.end=number();s.spacing=number();
            uint32_t n=number();
            if(!s.spacing||s.spacing>600||s.first>=s.end||s.end>unsigned(Take::lengths[clip])||
                n<1||n>50000u||n!=(s.end-s.first+s.spacing-1)/s.spacing||
                (!seq.empty()&&s.first<seq.back().end))throw std::runtime_error("Invalid camera interval");
            s.keys.resize(n);
            if(!in.read(reinterpret_cast<char*>(s.keys.data()),n*sizeof(Lens)))throw std::runtime_error("Incomplete camera key");
            for(const auto& k:s.keys){
                if(!(k.fov>10&&k.fov<135&&k.elevation>-90&&k.elevation<90)||
                    !std::isfinite(k.heading+k.position.x+k.position.y+k.position.z))throw std::runtime_error("Invalid camera key");
            }
            seq.push_back(std::move(s));
        }
    }
    bool sample(View& v,const Take& take)const{
        int k=take.now/2;
        for(const auto& s:clips[take.index]){
            if(k<int(s.first))break;
            if(k>=int(s.end))continue;
            float u=(k-s.first)/float(s.spacing);
            int i=int(u);
            auto key=[&](int a)->const Lens&{return s.keys[std::clamp(a,0,int(s.keys.size())-1)];};
            auto& a=key(i-1);auto& b=key(i);auto& c=key(i+1);auto& d=key(i+2);
            auto blend=[&](float a,float b,float c,float d){return Path::curve(u-i,a,b,c,d,1,1,1);};
            v.eye={blend(a.position.x,b.position.x,c.position.x,d.position.x),
                   blend(a.position.y,b.position.y,c.position.y,d.position.y),
                   blend(a.position.z,b.position.z,c.position.z,d.position.z)};
            float heading=blend(a.heading,b.heading,c.heading,d.heading);
            float elevation=blend(a.elevation,b.elevation,c.elevation,d.elevation);
            v.forward=Path::toward(heading,elevation);
            v.fov=blend(a.fov,b.fov,c.fov,d.fov);
            return true;
        }
        return false;
    }
};
}
