// Live camera tracks. Motion is authored with world-space keys and real simulation
// events. There is deliberately no video decoder, reference frame or screen plate.
// Small relative corrections from background feature tracking, in degrees
// and lens scale. They complement the world-space path. The file contains
// three scalars for each 100 ms of camera movement.
struct CameraCurves {
    std::array<std::vector<V>,9> keys;
    void read(){
        std::ifstream f("assets/camera-curves.bin",std::ios::binary);
        uint32_t magic=0,n=0;
        f.read(reinterpret_cast<char*>(&magic),4);f.read(reinterpret_cast<char*>(&n),4);
        if(magic!=0x53414331u||n!=8)throw std::runtime_error("Missing or invalid assets/camera-curves.bin");
        for(unsigned j=1;j<=n;j++){
            uint32_t count=0;f.read(reinterpret_cast<char*>(&count),4);
            if(!f||count>12000u||count<2)throw std::runtime_error("Invalid motion sample count");
            keys[j].resize(count);
            f.read(reinterpret_cast<char*>(keys[j].data()),count*sizeof(V));
            if(!f)throw std::runtime_error("Incomplete camera track");
        }
    }
    V offset(int index,float t)const{
        auto& k=keys.at(index);
        if(k.empty())return {};
        float u=std::max(0.f,t*10.f);
        int i=int(u);
        auto at=[&](int j){return k[std::clamp(j,0,int(k.size())-1)];};
        V a=at(i-1),b=at(i),c=at(i+1),d=at(i+2);
        auto val=[&](float x,float y,float z,float w){return Path::curve(u-i,x,y,z,w,1,1,1);};
        return {val(a.x,b.x,c.x,d.x),val(a.y,b.y,c.y,d.y),val(a.z,b.z,c.z,d.z)};
    }
};
CameraCurves curves;
CourtCameras courtCameras;
LightingTrack lightTrack;
Framing seaGrade,timberGrade;
FlightTrack flights;
FinishTrack finish;
Take take{};
bool bareForShot=false;
bool makeLayouts=false;
int layoutLoads=0;
bool quietCamp=false;
void startTake(int id,bool unattended=false){
    if(id<1||id>Take::count)return;
    sparse=(id==5||id==6);
    change(id<=4,id);
    if(!view.hall)for(int i=0;i<240;i++)step();
    take.index=id;take.active=true;take.unattended=unattended;
    hud.fly=true;
    quietCamp=id==7||id==8;
    fireHidden=quietCamp;
    if(quietCamp)camp.toggleFire();
    say(Take::labels[id]);
}
// Each entry starts a shot with a fresh, reproducible simulation. These
// are camera/edit boundaries, so a jump does not require fast-forwarding
// thousands of contact solves on the presentation thread.
void section(int index){
    index=std::clamp(index,0,int(std::size(cueFrames))-1);
    startTake(1);
    int now=cueFrames[index]*2;
    take.now=ticks=now;take.t=now/120.f;take.partial=now!=0;
    view.time=view.simTime=take.t;
    say(cueLabels[index]);
}
void skipToSection(int direction){
    section(currentCue(take.now)+direction);
}
void finishTake(){
    take.active=false;
    take.set.clear();
    if(scoopId!=-1)releaseClod({});
    if(physics->holding())physics->release({});
    if(view.suite){
        physics->reset(true,{},&meshes[studio],9);
    }else if(view.forest&&take.index==1){
        Mesh full=meshes[wild.below];
        uint32_t base=uint32_t(full.vertices.size());
        auto& summit=meshes[sanctuary];
        full.vertices.insert(full.vertices.end(),summit.vertices.begin(),summit.vertices.end());
        for(uint32_t k:summit.indices)full.indices.push_back(k+base);
        physics->reset(true,wild.groveTrunks,&full,2);
    }
    view.heat=0;view.fade=1;view.bloom=1;
    view.exposure=std::clamp(view.exposure,.28f,1.66f);
    if(view.eye.y>20.f)view.exposure=std::min(view.exposure,.57f);
    pouring=false;
    hud.fly=true;
    hud.started=input.locked;
    yaw=atan2f(view.forward.x,view.forward.z);pitch=asinf(std::clamp(view.forward.y,-1.f,1.f));
    view.fov=62;
}
void expose(const Beat& b){
    view.eye=b.pos;view.forward=Path::toward(b.az,b.el);
    view.exposure=b.energy;view.fov=b.fov;
}
void aimAt(V eye,V target,float fov,float exposure){
    view.eye=eye;view.forward=norm(target-eye);
    view.exposure=exposure;view.fov=fov;
}
static Q rotateXYZ(float rx,float ry,float rz){
    Q q;
    XMStoreFloat4(&q,XMQuaternionRotationRollPitchYaw(rx,ry,rz));
    return q;
}
V localToCamera(float sx,float sy,float dist)const{
    V right=norm(cross({0,1,0},view.forward)),up=cross(view.forward,right);
    float k=tanf(view.fov*.00872664626f);
    return view.eye+(view.forward+right*(sx*k*1.7777778f)+up*(sy*k))*dist;
}
void holdProp(Prop type,V p,Q rot,V scale,V color={1,1,1}){
    take.set.push_back({physics->meshId(type),pose(p,rot,scale),color});
}
#include "cinema_surf.inl"
#include "cinema_court.inl"
#include "cinema_wild.inl"
#include "cinema_show.inl"
#include "island_walk.inl"
#include "stone_flight.inl"
#include "timber_take.inl"
#include "flint_hand.inl"
#include "hearth_take.inl"
#include "stand_take.inl"

void advanceTake(){
    take.set.clear();take.t=float(take.now)*(1.f/120);
    view.solarGain=view.skyGain={1.f,1.f,1.f};view.forestMode=0;
    if(take.index==8){
        if(take.now<454)flintStudy();
        else if(take.now<4314)cutStudy();
        else if(take.now<14038)fireStudy();
        else standStudy();
        timberGrade.apply(view,8,take.now*.5f,true);
        finish.apply(view,8,take.now*.5f);
        if(++take.now>=Take::lengths[8]*2&&!take.unattended&&!hud.paused)finishTake();
        return;
    }
    switch(take.index){
    case 1:showcase();break;
    case 2:architecture();break;
    case 3:fountain();break;
    case 4:cascade();break;
    case 5:lowTide();break;
    case 6:beachStudy();break;
    case 7:skipSequence();break;
    default:break;
    }
    bool survey=take.index==5||take.index==6;
    bool fabric=take.index==1&&take.now>=20472&&take.now<21084;
    if(!survey&&!fabric&&!view.suite&&take.index!=4&&!view.forestMode&&!courtCameras.sample(view,take))
        framing.apply(view,take.index,take.now*.5f);
    lightTrack.apply(view,take);
    if(take.index==3&&take.now<6230)view.spot=0;
    if(fabric){
        view.spot*=.917f;
        view.bloom*=.596f;
        view.sunDir=norm({-.164f+.181f*Path::soft(172.59f,174.78f,take.t),1.f,.179f});
        view.skyGain=view.skyGain*.635f;
        view.solarGain=view.solarGain*.735f;
        view.exposure*=.885f;
    }
    if(take.index==1&&take.now>=12768&&take.now<14688){
        view.dust*=1.17f;
        view.bloom*=1.163f;
    }
    if(take.index==1&&take.now>=14688&&take.now<17304){
        view.bloom*=1.414f;
        view.dust*=1.34f;
        view.skyGain=mul(view.skyGain,{.871f,.968f,1.116f});
    }
    if(take.index==1&&take.now>=4734&&take.now<6918){
        float approach=Path::soft(40.2f,43.04f,take.t);
        float focus=Path::soft(49.43f,54.64f,take.t);
        view.bloom*=1.396f+.36f*focus;
        view.exposure*=.813f+.096f*approach;
        view.dust+=.634f*(1.f-focus);
    }
    if(take.index==2&&view.forest){
        view.eye=view.eye*.5f;
        view.fade=std::clamp((3091.f-take.now*.5f)/30.f,0.f,1.f);
    }
    if(take.index==1&&take.now>=21084&&take.now<22142){
        view.spot*=1.24f;view.bloom*=1.08f;
        view.dust*=1.19f;
        view.solarGain=view.solarGain*.675f;
    }
    if(take.index==1&&take.now>=24314&&take.now<25566){
        view.dust*=.844f;
        view.skyGain=mul(view.skyGain,{.784f,.813f,.926f});
        view.exposure*=.826f;
    }
    if(take.index==1&&take.now>=26262&&take.now<31118){
        // A wide lamp below the lens follows the bowl up off the floor.
        float focus=Path::soft(231.81f,232.9f,take.t);
        view.spot=1.184f*view.spot+5.33f*focus;
        view.bloom+=.372f*focus;
        view.dust+=.116f;
    }
    if(take.index==4){
        float high=Path::soft(10.3f,15.3f,view.eye.y);
        float atFloor=Path::soft(5.1f,6.35f,take.t)*(1.f-Path::soft(26.8f,33.7f,take.t));
        float maze=Path::soft(47.f,55.f,take.t)*(1.f-Path::soft(63.f,72.f,take.t));
        float crowd=Path::soft(186.f,221.f,take.t)*(1.f-Path::soft(518.f,598.f,take.t));
        float canopy=Path::soft(117.f,135.f,take.t);
        view.dust+=.281f+.659f*maze+high*.202f+crowd*.541f;
        view.bloom*=1.061f+.173f*maze;
        view.exposure*=1.f+.083f*(1.f-high)-.11f*high+.119f*maze-.081f*atFloor;
        view.spot*=1.f+.114f*crowd+.129f*(1.f-high);
        float gallery=Path::soft(259.f,274.4f,take.t)*(1-Path::soft(469.f,484.f,take.t));
        float descent=Path::soft(651.f,681.f,take.t);
        float dim=Path::soft(89.f,139.f,take.t)*(1-Path::soft(583.f,623.f,take.t));
        float court=Path::soft(41.8f,58.4f,take.t)*(1-Path::soft(84.f,94.f,take.t));
        view.exposure*=exp2f(.173f*court-.188f*dim-.193f*gallery+.172f*descent);
        view.spot*=1.f-.192f*gallery-.079f*dim;
        view.dust*=1.f-.162f*dim;
#include "meter.inl"
        view.exposure*=exp2f(.013f*gallery+.047f*maze-.039f*descent);
        // Soften the sharp highlight when the figure passes close to the lamp.
        float close=Path::soft(338.f,340.f,take.t)*(1.f-Path::soft(349.f,353.f,take.t));
        view.spot*=1.f-.314f*close;
        view.solarGain=mul(view.solarGain,V{1,1,1}+V{.041f,.029f,-.022f}*canopy);
    }
    if(!view.hall){
        seaGrade.apply(view,take.index,take.now*.5f,true);
        if(take.index==5||take.index==6)keepLensClear();
    }
    finish.apply(view,take.index,take.now*.5f);
    if(++take.now>=Take::lengths[take.index]*2&&!take.unattended&&!hud.paused)finishTake();
}
