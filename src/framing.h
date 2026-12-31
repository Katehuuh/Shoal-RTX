#pragma once
#include "render.h"
#include <fstream>
#include <sstream>
#include <cstring>
#include <array>
namespace shoal {
// A lens key gives a small camera-relative offset, angles, exposure in
// stops, sun-direction adjustment and aerosol density, in that order.
struct LensKey {
    float x=0,y=0,z=0,pan=0,tilt=0,field=0,exposure=0,sunX=0,sunZ=0,air=0;
};
static_assert(sizeof(LensKey)==40);
inline void frameShot(View& v,const LensKey& k){
    const V right=norm(cross({0,1,0},v.forward)),up=norm(cross(v.forward,right));
    v.eye=v.eye+right*k.x+up*k.y+v.forward*k.z;
    if(k.pan||k.tilt){
        float az=atan2f(v.forward.x,v.forward.z)+.017453293f*k.pan;
        float el=asinf(std::clamp(v.forward.y,-1.f,1.f));
        el=std::clamp(el+.017453293f*k.tilt,-1.558f,1.558f);
        v.forward={sinf(az)*cosf(el),sinf(el),cosf(az)*cosf(el)};
    }
    v.fov=std::clamp(v.fov+k.field,35.f,96.f);
    v.exposure*=exp2f(k.exposure);
    if(k.sunX||k.sunZ)v.sunDir=norm(v.sunDir+V{k.sunX,0,k.sunZ});
    v.dust=std::clamp(v.dust*exp2f(k.air),0.f,7.77f);
}
// A second controller for the shore keeps small exposure, light and
// camera adjustments independent of the scripted body trajectories.
inline void coastalShot(View& v,const LensKey& k){
    auto lens=k;
    lens.sunX=lens.sunZ=lens.air=0;
    frameShot(v,lens);
    float warmth=k.air;
    v.solarGain=mul(v.solarGain,{exp2f(k.sunZ+.47f*warmth),exp2f(k.sunZ+.061f*warmth),exp2f(k.sunZ-.82f*warmth)});
    v.skyGain=mul(v.skyGain,{exp2f(k.sunX+.52f*warmth),exp2f(k.sunX+.08f*warmth),exp2f(k.sunX-.763f*warmth)});
}
// Complete camera and light states for the flights over the valley. Between
// two keys of one shot every value follows a smooth cubic.
struct FlightTrack{
    struct Key{int begin,end,frame;float v[10];};
    std::vector<Key> keys;
    void read(const char* file){
        std::ifstream in(file);std::string line;
        while(std::getline(in,line)){
            std::istringstream s(line);Key k{};
            if(!(s>>k.begin>>k.end>>k.frame))continue;
            bool ok=true;for(float& x:k.v)ok=ok&&bool(s>>x);
            if(ok)keys.push_back(k);
        }
    }
    bool sample(float f,float* out)const{
        for(size_t i=0;i<keys.size();i++){
            auto& a=keys[i];
            if(f<a.begin||f>=a.end)continue;
            bool last=i+1==keys.size()||keys[i+1].begin!=a.begin;
            if(f<=a.frame||last){std::copy_n(a.v,10,out);return true;}
            auto& b=keys[i+1];
            if(f>b.frame)continue;
            float h=float(b.frame-a.frame),t=(f-a.frame)/h,t2=t*t,t3=t2*t;
            const Key* p=i&&keys[i-1].begin==a.begin?&keys[i-1]:nullptr;
            const Key* q=i+2<keys.size()&&keys[i+2].begin==a.begin?&keys[i+2]:nullptr;
            for(int j=0;j<10;j++){
                float m=(b.v[j]-a.v[j])/h;
                float ma=p?.5f*(m+(a.v[j]-p->v[j])/float(a.frame-p->frame)):m;
                float mb=q?.5f*(m+(q->v[j]-b.v[j])/float(q->frame-b.frame)):m;
                out[j]=(2*t3-3*t2+1)*a.v[j]+(t3-2*t2+t)*h*ma+(3*t2-2*t3)*b.v[j]+(t3-t2)*h*mb;
            }
            return true;
        }
        return false;
    }
};
// The last correction of a finished picture, per film. Exposure, sun, sky,
// warmth, haze, bloom, lamp, red and blue in stops, on top of every other setting.
struct FinishTrack{
    std::array<FlightTrack,9> film;
    void read(const char* file){
        std::ifstream in(file);std::string line;
        while(std::getline(in,line)){
            std::istringstream s(line);FlightTrack::Key k{};int n=0;
            if(!(s>>n>>k.begin>>k.end>>k.frame)||n<1||n>8)continue;
            bool ok=true;for(float& x:k.v)ok=ok&&bool(s>>x);
            if(ok)film[n].keys.push_back(k);
        }
    }
    static void apply(View& v,const float* k){
        float w=k[3];
        v.exposure*=exp2f(k[0]);
        v.solarGain=mul(v.solarGain,{exp2f(k[1]+.47f*w),exp2f(k[1]+.061f*w),exp2f(k[1]-.82f*w)});
        v.skyGain=mul(v.skyGain,{exp2f(k[2]+.52f*w),exp2f(k[2]+.08f*w),exp2f(k[2]-.763f*w)});
        V balance{exp2f(k[7]),1.f,exp2f(k[8])};
        v.solarGain=mul(v.solarGain,balance);v.skyGain=mul(v.skyGain,balance);
        v.dust*=exp2f(k[4]);v.bloom*=exp2f(k[5]);v.spot*=exp2f(k[6]);
    }
    void apply(View& v,int clip,float frame)const{
        float k[10];
        if(film[clip].sample(frame,k))apply(v,k);
    }
};
struct Framing {
    struct Frame {
        int begin=0,end=0,center=0;
        LensKey k;
    };
    std::array<std::vector<Frame>,9> keys;
    void read(const char* file="assets/framing.txt"){
        std::ifstream in(file);
        std::string line;
        while(std::getline(in,line)){
            std::istringstream s(line);
            int i=0;
            Frame item;
            auto& k=item.k;
            if(!(s>>i>>item.begin>>item.end>>item.center>>k.x>>k.y>>k.z>>k.pan>>k.tilt>>k.field>>k.exposure>>k.sunX>>k.sunZ>>k.air))continue;
            if(i<1||i>=int(keys.size())||item.begin>=item.end||item.center<item.begin||item.center>=item.end)continue;
            if(i>=5 && !std::strcmp(file,"assets/framing.txt")){
                // A recording batch can end partway through a pan. Interpolate
                // across that boundary instead of jumping to the next offset.
                item.begin=0;item.end=Take::lengths[i];
            }
            keys[i].push_back(item);
        }
    }
    void apply(View& v,int index,float frame,bool coastal=false)const{
        auto project=[&](const LensKey& p){if(coastal)coastalShot(v,p);else frameShot(v,p);};
        auto& table=keys[index];
        const Frame* a=nullptr;
        for(auto& q:table){
            if(q.begin>frame||q.end<=frame)continue;
            if(frame>=q.center){a=&q;continue;}
            if(!a){project(q.k);return;}
            float t=std::clamp((frame-a->center)/(q.center-a->center),0.f,1.f);
            t=t*t*(3-2*t);
            LensKey pose;
            const auto& b=q.k;
            auto f=[&](float x,float y){return x+(y-x)*t;};
            pose.x=f(a->k.x,b.x);pose.y=f(a->k.y,b.y);pose.z=f(a->k.z,b.z);
            pose.pan=f(a->k.pan,b.pan);pose.tilt=f(a->k.tilt,b.tilt);pose.field=f(a->k.field,b.field);
            pose.exposure=f(a->k.exposure,b.exposure);pose.sunX=f(a->k.sunX,b.sunX);
            pose.sunZ=f(a->k.sunZ,b.sunZ);pose.air=f(a->k.air,b.air);
            project(pose);return;
        }
        if(a)project(a->k);
    }
};
}
