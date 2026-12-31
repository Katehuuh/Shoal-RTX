#pragma once
#include "render.h"
#include <array>
namespace shoal {
// Camera in metres, angles in degrees. Film time is always the 60 Hz
// presentation time. Two 1/120 s fixed steps advance each film frame.
struct Beat {
    float t;
    V pos;
    float az,el;
    float fov=59;
    float energy=.6f;
};
struct Path {
    static float soft(float a,float b,float x){
        float s=std::clamp((x-a)/(b-a),0.f,1.f);
        return (3-2*s)*s*s;
    }
    static V toward(float yaw,float pitch){
        float y=yaw*.01745329252f,p=pitch*.01745329252f;
        return V{sinf(y)*cosf(p),sinf(p),cosf(y)*cosf(p)};
    }
    // Monotone cubic interpolation preserves stationary holds and screen
    // direction across key frames, even around fast turns.
    static float slope(float x,float y,float a,float b){
        return x*y<=0?0:(a+b)/(a/x+b/y);
    }
    static float curve(float x,float a,float b,float c,float d,float d0,float d1,float d2){
        float l=d0>.00001f?(b-a)/d0:0,m=(c-b)/d1,r=d2>.00001f?(d-c)/d2:0;
        float u=slope(l,m,d0,d1)*d1,v=slope(m,r,d1,d2)*d1;
        return b+x*(u+x*(3*(c-b)-2*u-v+x*(-2*(c-b)+u+v)));
    }
    template<size_t N>static Beat sample(const Beat (&keys)[N],float t){
        if(t<=keys[0].t)return keys[0];
        size_t i=0;
        while(i<N-1&&t>=keys[i+1].t)i++;
        if(i==N-1)return keys[i];
        auto& a=keys[i?i-1:0];auto& b=keys[i];auto& c=keys[i+1];auto& d=keys[std::min(N-1,i+2)];
        float x=(t-b.t)/(c.t-b.t);
        auto e=[&](float i0,float i1,float i2,float i3){return curve(x,i0,i1,i2,i3,b.t-a.t,c.t-b.t,d.t-c.t);};
        return {t,{e(a.pos.x,b.pos.x,c.pos.x,d.pos.x),e(a.pos.y,b.pos.y,c.pos.y,d.pos.y),e(a.pos.z,b.pos.z,c.pos.z,d.pos.z)},
                e(a.az,b.az,c.az,d.az),e(a.el,b.el,c.el,d.el),e(a.fov,b.fov,c.fov,d.fov),e(a.energy,b.energy,c.energy,d.energy)};
    }
};
struct Take {
    static constexpr int lengths[]={0,21348,3091,4205,46229,33741,18836,3599,10599};
    static constexpr int count=8;
    int index=0,sequence=0,now=0;
    float t=0;
    bool active=false,unattended=false,partial=false;
    V last{},mark{},dragFrom{};
    float range=0,pile=0,subclock=0,nextDrop=1.46f,bed=0;
    int released=0,grainSteps=0;
    int logId=-1;
    std::array<int,24> bodies{};
    std::array<float,24> clearance{};
    Q turn{};
    std::vector<Draw> set;
    bool at(float seconds)const{return now==int(seconds*120.f+.5f);}
    bool between(float a,float b)const{return t>=a&&t<b;}
    static constexpr const wchar_t* labels[]={L"Free camera",L"Materials and motion",L"Architecture",L"Sand and water",L"Ragdoll cascade",
        L"A day at low tide",L"Shoreline study",L"Skipping stones",L"Palms and fire"};
};
}
