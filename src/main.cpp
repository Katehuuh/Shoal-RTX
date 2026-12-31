#include "render.h"
#include "coast.h"
#include "camp.h"
#include "cinema.h"
#include "court_cameras.h"
#include "lighting_track.h"
#include "framing.h"
#include "startup.h"
#include "wilds.h"
#include "drape.h"
#include <shellapi.h>
#include <objbase.h>
#include <chrono>
#include <memory>
#include <filesystem>
#include <random>
#include <fstream>
#include <iterator>
#include <io.h>
#include <stdexcept>
#include <windowsx.h>
using namespace DirectX;
namespace fs=std::filesystem;
namespace shoal {
void soundStart();
void soundStop();
void soundListener(V eye,V right,bool hall,bool mute,float waveTime);
void soundHit(V p,float speed,int kind);
void soundAround(const Ambience& a);
void soundRender(int16_t* out,int count);
void impact(V p,float speed,int kind=StoneSound){soundHit(p,speed,kind);}
struct Drop { V pos,vel;float radius,life; };
static std::vector<Drop> drops;
static Beach* wet=nullptr;
static int splashes=0;
static Q ripples[12]{};
void spray(float x,float z,float r,float speed){
    ++splashes;
    float y=wet->sea(x,z);
    soundHit({x,y,z},speed,WaterSound);
    static std::mt19937 rng{112};
    auto rnd=[&](){return float(rng()&65535)/65535;};
    ripples[(splashes-1)%12]={x,z,wet->elapsed,std::clamp(speed*.062f,.05f,1.f)};
    int n=std::clamp(int(42+speed*23.f+r*31.f),26,418);
    float size=std::clamp(r,.17f,.67f);
    for(int k=0;k<n&&drops.size()<7500;k++){
        float a=rnd()*6.283185f;
        V horiz{cosf(a),0,sinf(a)};
        float cone=.47f+.25f*sinf(a*6)+.28f*rnd();
        float rise=.27f+(.41f+speed*.22f)*cone*rnd();
        float fraction=powf(rnd(),2.f);
        V vel=horiz*(.19f+cone*(.45f+.16f*speed))+V{0,rise,0};
        drops.push_back({V{x,y+.015f,z}+horiz*(size*(.32f+.23f*rnd())),vel,
            .005f+fraction*(.014f+size*.046f),rise*.21f+.073f});
    }
}
Mesh grid(uint32_t material){
    constexpr int pad=104;
    Mesh m;
    auto knots=[&](int half,int center,int sub){
        std::vector<float> coords;
        for(int i=-pad;i<=511+pad;i++){
            int t=i<0?-i:i-511;
            float d=float(t);
            float pos=t<=0?-24.f+i*(48.f/511):copysignf(24.f+d*.105f+.019f*d*d,float(i));
            coords.push_back(pos);
            if(i>=center-half && i<center+half)
                for(int k=1;k<sub;k++)coords.push_back(pos+(48.f/511)*(float(k)/sub));
        }
        return coords;
    };
    auto u=knots(109,256,3),v=knots(66,275,4);
    uint32_t cols=uint32_t(u.size()),rows=uint32_t(v.size());
    m.vertices.reserve(cols*rows);m.indices.reserve((cols-1)*(rows-1)*6);
    for(uint32_t j=0;j<rows;j++)for(uint32_t i=0;i<cols;i++){
        float x=u[i],z=v[j];
        m.vertices.push_back({{x,0,z},{0,1,0},{x,z},{1,1,1},material});
        if(i>0&&j>0){uint32_t t=i+j*cols;
            if((i+j)%2)m.indices.insert(m.indices.end(),{t-cols-1,t-1,t,t-cols-1,t,t-cols});
            else m.indices.insert(m.indices.end(),{t-cols-1,t-1,t-cols,t-cols,t-1,t});}
    }
    return m;
}
struct Controls {
    HWND wnd=nullptr;
    bool keys[256]{},pressed[256]{},locked=false,fullscreen=false,quit=false,active=true;
    int width=1440,height=810,mx=0,my=0,scroll=0;
    RECT old{};DWORD style=WS_OVERLAPPEDWINDOW;
    std::vector<int> ordered;
    void key(int k,bool state){
        if(k<0||k>=256)return;
        if(state&&!keys[k]){
            pressed[k]=true;
            if(ordered.size()<64)ordered.push_back(k);
        }
        keys[k]=state;
    }
    void clip(){
        RECT rc;GetClientRect(wnd,&rc);
        MapWindowPoints(wnd,nullptr,(POINT*)&rc,2);
        ClipCursor(&rc);
    }
    void lock(bool state){
        if(state==locked||!wnd)return;
        locked=state;mx=my=0;
        if(state){SetCapture(wnd);clip();ShowCursor(FALSE);}
        else{ClipCursor(nullptr);ReleaseCapture();ShowCursor(TRUE);}
    }
    void toggle(){
        fullscreen=!fullscreen;
        if(fullscreen){
            GetWindowRect(wnd,&old);
            MONITORINFO m{sizeof m};GetMonitorInfoW(MonitorFromWindow(wnd,MONITOR_DEFAULTTONEAREST),&m);
            auto& r=m.rcMonitor;
            SetWindowLongPtrW(wnd,GWL_STYLE,WS_POPUP|WS_VISIBLE);
            SetWindowPos(wnd,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
        }else{
            SetWindowLongPtrW(wnd,GWL_STYLE,style|WS_VISIBLE);
            SetWindowPos(wnd,nullptr,old.left,old.top,old.right-old.left,old.bottom-old.top,SWP_NOZORDER|SWP_FRAMECHANGED);
        }
        if(locked)clip();
    }
    void next(){ordered.clear();mx=my=scroll=0;std::fill_n(pressed,256,false);}
} input;
LRESULT CALLBACK Wnd(HWND wnd,UINT msg,WPARAM wp,LPARAM lp) {
    auto& in=input;
    switch(msg){
        case WM_CLOSE: in.quit=true;return 0;
        case WM_DESTROY: in.quit=true;PostQuitMessage(0);return 0;
        case WM_ACTIVATEAPP: in.active=!!wp;
            if(!in.active){in.lock(false);std::fill_n(in.keys,256,false);in.next();}
            return 0;
        case WM_GETMINMAXINFO: ((MINMAXINFO*)lp)->ptMinTrackSize={860,560};return 0;
        case WM_SIZE: if(wp!=SIZE_MINIMIZED){in.width=LOWORD(lp);in.height=HIWORD(lp);if(in.locked)in.clip();}return 0;
        case WM_KEYDOWN:in.key(int(wp),true);return 0;
        case WM_SYSKEYDOWN:if(wp==VK_F10){in.key(int(wp),true);return 0;}break;
        case WM_SYSKEYUP:if(wp==VK_F10){in.key(int(wp),false);return 0;}break;
        case WM_KEYUP:in.key(int(wp),false);return 0;
        case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:
            if(!in.locked){in.lock(true);return 0;}
            in.key(msg==WM_LBUTTONDOWN?VK_LBUTTON:VK_RBUTTON,true);return 0;
        case WM_LBUTTONUP:case WM_RBUTTONUP:in.key(msg==WM_LBUTTONUP?VK_LBUTTON:VK_RBUTTON,false);return 0;
        case WM_MOUSEWHEEL:in.scroll+=GET_WHEEL_DELTA_WPARAM(wp)/120;return 0;
        case WM_INPUT: {
            if(in.locked){
                RAWINPUT raw{};UINT size=sizeof raw;
                if(GetRawInputData((HRAWINPUT)lp,RID_INPUT,&raw,&size,sizeof(RAWINPUTHEADER))==size&&raw.header.dwType==RIM_TYPEMOUSE&&!(raw.data.mouse.usFlags&MOUSE_MOVE_ABSOLUTE)){
                    in.mx+=raw.data.mouse.lLastX;in.my+=raw.data.mouse.lLastY;
                }
            }break;
        }
    }
    return DefWindowProcW(wnd,msg,wp,lp);
}
class Game {
public:
    std::vector<Mesh> meshes;
    std::vector<Draw> draws;
    std::vector<Particle> particles;
    Scenery env[4],groves[13];
    int groveSlots[13]{},standSlot=0;
    bool campSite()const{return !view.hall&&!sparse&&(!view.strand||view.strand==8);}
    bool sparse=false;
    int sandSheet=-1;
    int scenerySlot[4]{},arcadeSlot=-1,stageSlot=-1,sanctuary=-1,camera=0,light=0;
    static bool historic(int layout){return layout>=1&&layout<=4;}
    int hallGeometry()const{return layout==1?stageSlot:historic(layout)?arcadeSlot:scenerySlot[1];}
    Wilds wild;
    Framing framing;
    Drape drape,theatre;
    int studio=0,rail=0,treeSlot=0;
    uint64_t robotFaces=0,sceneFaces=0;
    bool airborne=false;
    float surfaced=-100.f;
    Beach beach;
    Camp camp;
    std::unique_ptr<Physics> physics;
    View view;
    Overlay hud;
    float yaw=0,pitch=0,stepDistance=0,notice=0;
    int side=1,ticks=0,integrations=0;
    float lastSolverMS=0;
    double accumulator=0;
    bool screenshot=false,largeStill=false;
    Render* device=nullptr;
    bool pouring=false;
    V nozzle{},diver{};
    // Memory of the sound: water left after a pour, lean of the palm.
    float drip=0,wakeHeard=0,lean=0,leanRate=0;bool trunkBroken=false;V earlier{};
    bool stress=false;
    int layout=0;
    int demo=0,phase=0;
    void look(V from,V to) {
        view.eye=from;
        view.forward=norm(to-from);
        yaw=atan2f(view.forward.x,view.forward.z);pitch=asinf(view.forward.y);
    }
    bool fireHidden=false;
    #include "heat.inl"
    #include "scoop.inl"
    #include "cinema.inl"
    void play(int index){
        sparse=index==3;
        change(index>=6);
        hud.fly=true;
        if(index==10){
            physics->stress(35000);
            stress=true;
            view.sunDir=norm({.145f,1.f,-.29f});view.exposure=.405f;view.dust=.33f;
            look({.08f,12.4f,-13.65f},{0,3.5f,1});
            say(L"35,000 parts   /   R to exit");
            return;
        }
        for(int i=0;i<240;i++)step();
        demo=index;phase=0;
        switch(index){
        case 2:lighting(1);view.sunDir=norm({-.32f,.172f,.92f});view.exposure=.54f;look({0,beach.ground(0,-5.7f)+1.55f,-5.7f},{0,beach.ground(0,-5.7f)+1.385f,-4.7f});say(L"Stone skip");break;
        case 3:lighting(1);look({2.28f,2.5f,-1.12f},{-.42f,.20f,.24f});say(L"Sand displacement");break;
        case 4:position(1);say(L"Palm cut");break;
        case 5:look({1.7f,1.44f,-4.06f},{0,1.22f,-2.f});nozzle={0,2.72f,-2};say(L"GPU sand");break;
        case 6:look({-1.48f,2.1f,-4.44f},{-2.85f,1.86f,-.72f});say(L"Ring lift");break;
        case 7:look({-.85f,2.17f,-4.52f},{0,1.79f,1.2f});say(L"Stack impact");break;
        case 8:say(L"Pail and marbles");break;
        case 9:look({-1.6f,.87f,-7.2f},{-1.f,.55f,-5.f});say(L"Glass and chrome");break;
        }
    }
    void perform(){
        const int t=phase++;
        const V origin{0,2,-9},pin{-2.85f,2,-5},dig{-.42f,2,-1.62f};
        const V towardPin=norm(V{-2.85f,1.724f,-.72f}-pin),pail=norm(V{-3.65f,.55f,-3.3f}-origin);
        auto& p=*physics;
        switch(demo){
        case 2:{
            if(!t)p.launch(Pebble,view.eye,view.forward,28);
            V stone;
            if(p.track(stone)){
                float z=std::min(stone.z,27.f);
                look({1.87f,1.37f,z-2.4f},{-.05f,.28f+.50f*std::max(0.f,stone.y),z+.21f});
            }
            if(t==345){say(std::to_wstring(p.skipped())+L" rebounds");position(0);}
            break;
        }
        case 3:
            if(t==46)p.grab(dig,{0,-1,0});
            if(t>=46&&t<346){float u=std::min(1.f,(t-46)/240.f);p.aim(dig+V{0,-.25f-.31f*u,3.8f*u},{0,-1,0},0);}
            if(t==346)p.release({});
            break;
        case 4:
            if(t<202&&t>=28)camp.chop(view.eye,view.forward);
            if(t>166){
                float f=std::clamp((t-166)/180.f,0.f,1.f);
                look({2.64f-.73f*f,2.1f+.82f*f,-5.75f+3.45f*f},{5.9f,1.24f+.1f*f,-2.14f+3.5f*f});
            }
            break;
        case 5:pouring=t<354;break;
        case 6:{
            int n=(t-36)/21;
            if(t==36)p.grab(pin,towardPin);
            if(t>=36&&n<12)p.aim(pin+V{.32f*std::max(0,n-7),2.1f*std::min(n+1,8)/8.f,0},towardPin,0);
            if(t==288)p.release({2,0,1});
            break;
        }
        case 7:
            if(t==75)p.launch(Ball,origin,norm({.018f,-.09f,1}),37);
            if(t==131)p.launch(Ball,origin,norm({-.015f,.075f,1}),38);
            if(t==180)p.launch(Ball,origin,norm({.021f,-.122f,1}),38);
            break;
        case 8:{
            if(!t)p.grab(origin,pail);
            if(t<140)p.aim(origin+V{0,.23f*(1+int(t/20)),0},pail,0);
            if(t==140)p.release({6,2,1});
            float f=std::clamp((t-140)/140.f,0.f,1.f);
            look({-1.6f,2.55f,-6.61f},{-3.3f+2.35f*f,.98f+.28f*sinf(1.34f*t/120.f),-3.f});
            break;
        }
        case 9:
            if(t==40)p.launch(Torus,{-3,1.45f,-4.15f},{1,.35f,0},4);
            if(t>0&&t%50==0)p.launch(Ball,{-2.85f,1.55f,-4.36f},{1,.36f,0},5);
            break;
        }
        if(t==479){demo=0;pouring=false;if(p.holding())p.release({});}
    }
    void init(Render& renderer,bool hall,Startup& startup) {
        startup.progress(1);
        device=&renderer;curves.read();framing.read();courtCameras.load();blade.read();lightTrack.load();seaGrade.read("assets/shore-cues.txt");timberGrade.read("assets/timber-cues.txt");flights.read("assets/forest-cues.txt");finish.read("assets/finish-cues.txt");
        wet=&beach;beach.onSplash=spray;
        meshes.push_back(grid(Sand));meshes.push_back(grid(Ocean));
        for(int i=0;i<3;++i){
            env[i]=landscape(i==1,i==2);
            scenerySlot[i]=int(meshes.size());meshes.push_back(std::move(env[i].mesh));
        }
        arcadeSlot=int(meshes.size());
        meshes.emplace_back(readPack("palace/arcade.mesh"));
        for(auto& v:meshes.back().vertices)v.pos=v.pos*palaceScale;
        // A separate draw list for the moving panel avoids two coincident
        // cloth surfaces. The rest of the arcade remains untouched.
        stageSlot=int(meshes.size());
        Mesh stage;stage.vertices=meshes[arcadeSlot].vertices;
        auto& ix=meshes[arcadeSlot].indices;
        stage.indices.reserve(ix.size());
        for(size_t j=0;j<ix.size();j+=3){
            auto& v=stage.vertices[ix[j]];
            if((v.mat&127u)==51u&&v.pos.x<0&&v.pos.z>1.82f*palaceScale)continue;
            // Keep the leaves of the planter. Prune the low ivy on
            // the two columns at the edges of the movable curtain.
            if((v.mat&127u)==35u&&v.pos.x<0&&v.pos.z>1.14f*palaceScale&&v.pos.z<6.12f*palaceScale
               &&(v.pos.z<2.6f*palaceScale||v.pos.y<1.17f*palaceScale))continue;
            stage.indices.insert(stage.indices.end(),ix.begin()+j,ix.begin()+j+3);
        }
        meshes.emplace_back(std::move(stage));
        startup.progress(2);
        physics.reset(createPhysics(meshes,beach));
        treeSlot=int(meshes.size());meshes.push_back(std::move(env[0].tree));
        camp.setup(meshes);
        wild.init(meshes);
        sanctuary=int(meshes.size());meshes.emplace_back(summitRoom());
        studio=int(meshes.size());meshes.emplace_back(residence());
        rail=int(meshes.size());meshes.push_back(pinMesh());
        sandSheet=int(meshes.size());meshes.push_back(FineSand::sheet());
        meshes.push_back(fabricMesh(Drape::cols,Drape::rows));
        Mesh textile=fabricMesh(Drape::cols,Drape::rows);
        for(auto& v:textile.vertices){
            v.pos.x+=.396f;v.pos.y*=.8027f;v.pos.z=(v.pos.z+2.163f)*.835f+3.696f;
            if(v.mat==Brocade)v.pos.x=-2.341f+(v.pos.x+2.341f)*.523f;
            if(v.mat==Brocade){
                // Match the rest coordinates of the fabric_c panel
                // removed from the arcade, leaving the rings and rod alone.
                v.mat=512u+256u+32u+19u;
                v.uv={.4958f-.9406f*(v.uv.x/3.449f),.49695f-1.0061f*(v.uv.y/3.49f)};
                v.color={0,0,-1};
            }
        }
        meshes.emplace_back(std::move(textile));
        drape.init(meshes[meshes.size()-2],int(meshes.size()-2));
        theatre.init(meshes.back(),int(meshes.size()-1));
        env[3]=landscape(false,true,true);
        scenerySlot[3]=int(meshes.size());meshes.push_back(std::move(env[3].mesh));
        for(int i=0;i<13;++i){
            groves[i]=islandGrove(i+1);groveSlots[i]=int(meshes.size());
            meshes.push_back(std::move(groves[i].mesh));
        }
        standSlot=int(meshes.size());meshes.push_back(std::move(groves[10].tree));
        std::vector<Draw> suit;
        physics->showRobot(suit,{},0.f);
        for(auto& d:suit)robotFaces+=meshes[d.mesh].indices.size()/3u;
        sceneFaces=meshes[scenerySlot[1]].indices.size()/3u;
        startup.progress(3);
        renderer.load(meshes,arcadeSlot);
        for(size_t i=0;i<meshes.size();i++)if(i!=scenerySlot[0]&&i!=scenerySlot[1]&&i!=scenerySlot[2]&&i!=scenerySlot[3]&&i!=arcadeSlot&&i!=stageSlot&&i!=sanctuary&&i!=wild.below&&i!=wild.flightFloor&&i!=physics->meshId(Prop::LavaRock)&&i!=studio&&i!=drape.slot&&i!=theatre.slot)meshes[i]={};
        startup.progress(4);
        change(hall);
    }
    void say(std::wstring text){hud.note=std::move(text);notice=2.3f;}
    void lighting(int i){
        view.solarGain=view.skyGain={1.f,1.f,1.f};
        light=i%3;
        view.day=light==0?(view.hall?.92f:.72f):light==1?.069f:1;
        view.sunDir=norm(light==0?(view.hall?V{.051f,.96f,.37f}:V{-.38f,.26f,.89f}):light==1?(view.hall?V{.094f,.82f,-.42f}:V{-.24f,.078f,.96f}):V{.02f,.99f,.09f});
        view.exposure=.65f;
        view.dust=.52f;
        if(!view.hall){
            view.day=light==0?.58f:light==1?.17f:.88f;
            view.sunDir=norm(light==0?V{-.61f,.21f,1.f}:light==1?V{-.44f,.083f,1}:V{.81f,.81f,.61f});
            view.exposure=light==0?.525f:light==1?.615f:.61f;
            view.sunRadius=.012f;
        }
        if(view.hall){
            view.day=light==1?.39f:.97f;
            view.sunDir=norm(light==0?V{-.067f,1,-.369f}:light==1?V{.131f,1,.435f}:V{.03f,1,-.04f});
            view.exposure=light==0?.74f:.69f;
            view.sunRadius=.009f;
        }
    }
    void position(int index){
        camera=index%4;
        V target{};
        view.fov=62;
        if(!view.hall){
            switch(camera){
            case 0:view.eye={4.38f,beach.ground(4.38f,-10.07f)+1.55f,-10.07f};target={-1.38f,2.77f,.06f};
                if(sparse){view.eye={.10f,beach.ground(.10f,-1.02f)+1.51f,-1.02f};target={-.6f,.37f,4.23f};}
                break;
            case 1:view.eye={2.64f,2.1f,-5.75f};target={5.9f,1.24f,-2.14f};break;
            case 2:view.eye={.41f,.84f,.07f};target={-.64f,.18f,4.29f};break;
            default:view.eye={8.5f,6.6f,12};target={-.2f,1,-1.7f};break;
            }
        }else{
            switch(camera){
            case 0:view.eye={-1.7f,2,-10.65f};target={.23f,2.92f,1.16f};break;
            case 1:view.eye={-4.f,1.7f,-6.2f};target={-3.55f,.5f,-3.3f};break;
            case 2:view.eye={5.6f,2.65f,-4.5f};target={0,1.6f,1.4f};break;
            default:view.eye={-4.9f,7,8};target={0,1.05f,-1.5f};break;
            }
        }
        view.forward=norm(target-view.eye);
        yaw=atan2f(view.forward.x,view.forward.z);pitch=asinf(view.forward.y);
        hud.fly=camera!=0;
        if(physics->holding())physics->release({});
    }
    void change(bool hall,int variant=0){
        layout=variant;stress=false;demo=0;hud.stepMS=0;take={};quietCamp=false;fireHidden=false;bareForShot=false;
        device->grainReset();pouring=false;drape.reset();theatre.reset();grip={};firePit={};blaze={};
        clods.clear();scoopId=-1;gathered=returned=escaped=scattered=0;
        tray.track(-1,1);looseSand.clear();
        burn={};view.fuelCount=0;view.hotA={};view.hotB={};view.bounce={};view.scorch={};view.charAmount=0;view.heatBend={};view.spot=0;view.liquidFrom=0xffffffffu;
        view.strand=0;view.windSlot=sparse?scenerySlot[2]:2;beach.strandId=0;view.stoneWash={};flint={};
        view.hall=hall;view.forestMode=0;view.forest=view.suite=false;airborne=false;view.heat=0;view.fade=1;view.bloom=1;view.lensWet=0;surfaced=-100.f;
        if(!hall){
            beach.swellGain=variant==5?.66f:variant==6?.39f:variant==7?.77f:1.f;
            beach.tideLevel=variant==5?.013f:variant==6?.046f:variant==7?-.1777f:0;
            if(variant==7){
                view.strand=beach.strandId=1;view.windSlot=groveSlots[0];
            }else if(variant==8){
                view.strand=beach.strandId=9;view.windSlot=groveSlots[8];
                beach.swellGain=.449f;beach.tideLevel=-.19581f;
            }
            beach.reset();camp.reset(beach);
        }
        int stage=hall?1:(variant==6?3:sparse?2:0);
        if(variant==7)physics->reset(false,groves[0].rocks,nullptr,7);
        else if(variant==8)physics->reset(false,groves[8].rocks,nullptr,6);
        else physics->reset(hall,env[stage].rocks,&meshes[hall?hallGeometry():scenerySlot[stage]],variant==2?1:variant);
        if(!hall&&!sparse&&!view.strand)physics->plant(treeSlot,env[0].palmLow,env[0].palmMid,env[0].palmHigh);
        drops.clear();std::fill_n(ripples,12,Q{});splashes=0;ticks=0;view.time=0;view.simTime=0;
        hud.object=hall?Ball:Pebble;hud.power=hall?19.f:28.f;
        hud.slow=hud.paused=hud.help=hud.catalog=hud.inputFrame=false;hud.note.clear();materialColor=0;
        hud.digits.clear();hud.goal=-1;
        accumulator=0;position(0);lighting(0);
    }
    void step(){
        constexpr float dt=1.f/120;
        if(take.active)advanceTake();
        if(demo)perform();
        const auto start=std::chrono::steady_clock::now();
        bool integrate=true;
        int advances=1;
        if(take.active&&take.index==4){
            // Preserve a 1/120 s dynamics step. Near the end of the cascade
            // the demonstration slows to 40 physical updates per film second.
            take.subclock+=1.f-.6666667f*Path::soft(42,623,take.t);
            integrate=take.subclock>=1.f;
            if(integrate)take.subclock-=1;
        }
        if(take.active&&take.index==2&&take.now>=1489){
            // Preserve fixed timesteps during the quick pull and the
            // subsequent view of the valley in slow motion.
            float scale=1.f+.136f*(1.f-Path::soft(13.14f,13.43f,take.t));
            scale-=(1.f-valleySlow)*Path::soft(valleyTurn-.504f,valleyTurn+.504f,take.t);
            scale+=(.197f-valleySlow)*Path::soft(32.4f,34.4f,take.t)*(1.f-Path::soft(44.2f,47.55f,take.t));
            take.subclock+=scale;
            advances=int(take.subclock);
            integrate=advances>0;
            take.subclock-=advances;
            if(integrate)integrations+=advances-1;
        }
        // The slow-motion impacts advance one fixed tick per 60 Hz frame.
        if(take.active&&take.index==1&&((take.now>=2568&&take.now<=6918)||
            (take.now>=10780&&take.now<=14688)||(take.now>=21084&&take.now<=24314)||
            (take.now>=25566&&take.now<=26262)))
            integrate=(take.now&1)==0;
        if(take.active&&take.index==1&&take.t>299.4f){
            take.subclock+=1.f-.60833f*Path::soft(299.4f,323.28f,take.t);
            integrate=take.subclock>=1.f;
            if(integrate)take.subclock-=1;
        }
        if(integrate){
            bool fabricStudy=take.active&&take.index==1&&take.between(170.6f,175.7f);
            bool live=!take.active&&!stress&&!demo&&!view.suite&&!view.forest;
            if(view.hall&&(live||fabricStudy))(layout==1?theatre:drape).tick(dt,galleryScale(layout),*physics);
            for(int j=0;j<advances;j++)physics->tick(dt);
            if(grip.id!=-1)toolContact();
            if(take.active&&view.strand==9)flintStrike();
            if(take.active&&view.strand==10)stockContact();
        }
        float sample=std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-start).count();
        if(integrate){
            sample/=advances;
            ++integrations;lastSolverMS=sample;
            hud.stepMS+=(sample-hud.stepMS)*(stress?.18f:.037f);
        }
        ticks++;
        if(view.hall&&ticks%2==0&&layout==3)
        {
            // The camera stirs the sand while it swims in the basin.
            V moved=(view.eye-diver)*60.f;diver=view.eye;
            const bool diving=!pouring&&std::hypot(view.eye.x+4.40f,view.eye.z-11.38f)<.77f&&view.eye.y<1.46f;
            if(!diving||len(moved)>9.f)moved={};
            device->grainStep(beach.pixels(),pouring,pouring?nozzle:view.eye,1,view.liquidFrom,
                              take.active&&take.grainSteps?take.grainSteps:2,nullptr,pouring?view.forward:moved);
        }
        if(!view.hall){
            if(tray.id!=-1&&(!clods.empty()||pouring||!looseSand.empty()||device->grainCount()))updateTray();
            if(!clods.empty())depositClods(dt);
            if(ticks%2==0){
                beach.tick(2*dt);stepShoreGrains();
                if(!view.strand&&ticks%12==0&&view.forward.y<-.05f){
                    // Earlier diggings come back when the camera returns to them.
                    const float reach=(view.eye.y-beach.ground(view.eye.x,view.eye.z))/-view.forward.y;
                    if(reach>0&&reach<7.f)beach.lookAt(view.eye.x+view.forward.x*reach,view.eye.z+view.forward.z*reach);
                }
                if(view.strand==9)flakeWash();
            }
            if(campSite())camp.tick(dt);
            if(burn.active)burn.advance(view,*physics,beach,dt);
            for(auto& d:drops){
                d.vel.y-=9.81f*dt;d.life-=dt;d.pos=d.pos+d.vel*dt;
                if(d.vel.y<0&&d.pos.y<beach.sea(d.pos.x,d.pos.z))d.life=-1;
            }
            std::erase_if(drops,[](const Drop& d){return d.life<=0;});
        }
        view.time=view.hall?ticks*dt:beach.elapsed;view.simTime=view.time;
    }
    int materialColor=0;
    void throwTool(V eye,V dir){
        if(hud.object<TypeCount){
            physics->launch(ThrowType(hud.object),eye,dir,hud.power);
            return;
        }
        const auto& tool=materials[hud.object-TypeCount];
        V color=tool.kind==Prop::Coal?V{1.f,.532f,.088f}:
                tool.kind==Prop::SilverBall||tool.kind==Prop::ChromeBox?V{.964f,.984f,.997f}:
                swatch(++materialColor);
        float tilt=tool.kind==Prop::GlassRing||tool.kind==Prop::VarnishRing?1.588f:0;
        float heading=tool.kind==Prop::PaintedHead||tool.kind==Prop::GlassHead?yaw+3.141593f:yaw;
        Q rotation=rotateXYZ(.051f,heading,tilt);
        V velocity=dir*hud.power;
        V position=eye+dir*tool.range;
        if(tool.elastic)physics->elastic(tool.kind,position,velocity,color,tool.size,rotation);
        else physics->create(tool.kind,position,rotation,color,tool.size,velocity,
                tool.kind==Prop::PaintedHead?V{.17f,.066f,.15f}:V{.38f,.813f,.49f});
    }
    void selectTool(int i,bool second){
        if(take.active)finishTake();
        if(demo){demo=0;pouring=false;if(physics->holding())physics->release({});}
        if(second)hud.power=materials[i].power;
        else if(hud.object>=TypeCount)hud.power=view.hall?19.f:28.f;
        hud.object=i+(second?TypeCount:0);
        hud.help=hud.catalog=false;
        say(toolName(hud.object));
    }
    float valleyFloor(float x,float z)const{
        return layout==2&&!view.forestMode?Wilds::flightGround(x,z):Wilds::glade(x,z);
    }
    #include "frame_jump.inl"
    void update(float dt){
        auto& i=input;auto k=i.keys;auto press=i.pressed;
        if(notice>0){notice-=dt;if(notice<=0)hud.note.clear();}
        if(press[VK_F11])i.toggle();
        if((hud.inputFrame||hud.goal>=0)&&press[VK_F12])screenshot=true;
        if(seeking())return;
        if(press['N']){view.motionBlur=!view.motionBlur;say(view.motionBlur?L"Motion blur on":L"Motion blur off");}
        if(press[VK_F12]){
            if(k[VK_SHIFT]||press[VK_SHIFT])largeStill=true;
            else screenshot=true;
        }
        if(press[VK_ESCAPE]){
            if(hud.help){hud.help=hud.catalog=false;return;}
            i.lock(false);if(physics->holding())physics->release({});
        }
        if(press[VK_F1]){hud.help=!hud.help;hud.catalog=false;}
        if(press[VK_HOME]){
            bool open=!(hud.help&&hud.catalog);
            hud.help=hud.catalog=open;
            if(open)hud.choice=take.active&&take.index==1?currentCue(take.now):0;
            return;
        }
        if(press['K']){
            view.quality=view.quality==1?2:1;
            say(view.quality==2?L"Fine lighting":L"Live lighting");
        }
        if(k[VK_CONTROL]||press[VK_CONTROL]){
            if(press[VK_RIGHT]||press[VK_LEFT]){
                startTake(((take.index?take.index-1:0)+(press[VK_RIGHT]?1:-1)+8)%8+1);
                return;
            }
            for(int j=1;j<=Take::count;j++)if(press['0'+j]){startTake(j);return;}
        }
        if(hud.help&&(press[VK_LEFT]||press[VK_RIGHT])){
            hud.catalog=!hud.catalog;
            if(take.active&&take.index==1)hud.choice=currentCue(take.now);
            return;
        }
        if(hud.catalog&&hud.help){
            if(press[VK_UP]||press[VK_DOWN]||i.scroll){
                int delta=press[VK_UP]||i.scroll>0?-1:1;
                hud.choice=(hud.choice+delta+cueCount)%cueCount;
            }
            if(press[VK_RETURN]){section(hud.choice);return;}
        }
        if(take.active&&press[VK_BACK]){startTake(take.index);return;}
        if(take.active&&take.index==1&&(press[VK_NEXT]||press[VK_PRIOR])){
            skipToSection(press[VK_NEXT]?1:-1);return;
        }
        if(press['U']){sparse=!sparse;change(false);say(sparse?L"Open shoreline":L"Palm coast");return;}
        if(press['I'])hud.stats=!hud.stats;
        if(press['J']){view.spot=view.spot>.0f?0.f:19.f;say(view.spot>0?L"Headlamp on":L"Headlamp off");}
        for(int n=2;n<=10;n++)if(press[VK_F1+n-1]){play(n);return;}
        if(press['H'])hud.shown=!hud.shown;
        if(press['O']){device->toggleTracing();say(device->rayState()=="Off"?L"Ray tracing off":device->rayState().starts_with("Unavailable")?L"OptiX unavailable":L"Ray tracing on");}
        if(press['M']){hud.muted=!hud.muted;say(hud.muted?L"Sound off":L"Sound on");}
        if(press[VK_TAB]||press['R']){change(view.hall^press[VK_TAB]);return;}
        if(press['V']){position(camera+1);if(camera==1&&!view.hall&&!view.strand&&!sparse)say(L"Hold C to cut the palm");if(stress){hud.fly=true;look({0,6.35f,-12.1f},{0,1.4f,1});}}
        if(press[VK_SPACE]){
            hud.paused=!hud.paused;
            if(hud.paused)alignFrame();
            else if(take.active&&take.now>=2*Take::lengths[take.index]){finishTake();return;}
        }
        if(press['T'])hud.slow=!hud.slow;
        if(press['L'])lighting(light+1);
        if(press['Y']&&!view.hall){beach.surgeTime=beach.elapsed;say(L"Incoming swell");}
        if(press['G']){hud.fly=!hud.fly;say(hud.fly?L"Flight  Q / E":L"Walking");}
        if(campSite()&&press['F']){fireHidden=false;camp.toggleFire();}
        if(!view.hall&&!sparse&&!view.strand&&!take.active&&k[VK_SHIFT]&&press['C']){
            int trunkId=physics->topple({1.14f,.38f,1.195f},{.93f,0,-1.774f});
            if(trunkId!=-1)say(L"Timber   /   Seaward palm released");
        }
        hud.started=input.locked;
        for(int n=0;n<TypeCount;n++)if(press['1'+n])selectTool(n,k[VK_SHIFT]||press[VK_SHIFT]);
        if(hud.help)return;
        if(take.active&&(press[VK_ESCAPE]||press[VK_LBUTTON]||press[VK_RBUTTON]||press['V']||press['W']||press['A']||press['S']||press['D']))finishTake();
        if(demo&&(press[VK_ESCAPE]||press[VK_LBUTTON]||press[VK_RBUTTON]||press['V'])){
            demo=0;pouring=false;if(physics->holding())physics->release({});
        }
        if(demo||take.active){
            if(hud.paused&&press[VK_OEM_PERIOD]&&(!take.active||take.now<2*Take::lengths[take.index])){
                step();step();
            }
            if(!hud.paused)accumulator+=double(dt)*(hud.slow?.20:1.);
            if(take.active&&physics->count()>3500)accumulator=std::min(accumulator,.016667);
            while(accumulator>=1./120){step();accumulator-=1./120;}
            soundListener(view.eye,norm(cross({0,1,0},view.forward)),view.hall,hud.muted,view.time);
            return;
        }
        if(i.locked){
            yaw+=i.mx*.00225f;
            pitch=std::clamp(pitch-i.my*.00225f,-1.515f,1.515f);
            view.forward={sinf(yaw)*cosf(pitch),sinf(pitch),cosf(yaw)*cosf(pitch)};
        }
        V right={cosf(yaw),0,-sinf(yaw)};
        V onFloor={sinf(yaw),0,cosf(yaw)};
        V offset=(hud.fly?view.forward:onFloor)*float(k['W']-k['S'])+right*float(k['D']-k['A']);
        if(hud.fly)offset.y+=float(k['E']-k['Q']);
        float speed=k[VK_SHIFT]?(view.forest?25.f:8.5f):3.3f;
        V last=view.eye;
        if(len(offset)>.05f)view.eye=view.eye+norm(offset)*speed*dt;
        if(!hud.fly){
            float ground=view.hall?0:beach.ground(view.eye.x,view.eye.z);
            float target=view.forest?valleyFloor(view.eye.x,view.eye.z)+1.62f:view.hall?2.0f:std::max(ground+1.55f,.62f);
            view.eye.y+=(target-view.eye.y)*(1-expf(-dt*12));
            if(!view.hall&&ground>-.16f&&!hud.paused){
                stepDistance+=len(view.eye-last);
                if(stepDistance>.56f){
                    stepDistance=0;side*=-1;
                    V sole=view.eye+right*(.126f*side);
                    for(float ds:{-.08f,.015f,.087f}){
                        V q=sole+onFloor*ds;
                        beach.imprint(q.x,q.z,.102f,.022f);
                    }
                }
            }
        }
        auto& pos=view.eye;
        if(view.forest){
            pos.x=std::clamp(pos.x,-222.f,222.f);
            pos.z=std::clamp(pos.z,-222.f,222.f);
            pos.y=std::clamp(pos.y,valleyFloor(pos.x,pos.z)+.22f,122.f);
        }else if(view.suite){
            pos.x=std::clamp(pos.x,-8.5f,5.51f);
            pos.z=std::clamp(pos.z,-4.7f,17.92f);
            pos.y=std::clamp(pos.y,.121f,6.f);
        }else if(view.hall){
            pos.x=std::clamp(pos.x,-34.f,34.f);
            pos.z=std::clamp(pos.z,-48.f,48.f);
            pos.y=std::clamp(pos.y,.16f,74.f);
        }else{
            pos.x=std::clamp(pos.x,-21.f,21.f);
            pos.z=std::clamp(pos.z,-18.f,21.f);
            pos.y=std::clamp(pos.y,beach.ground(pos.x,pos.z)+.16f,30.f);
        }
        V dir=view.forward;
        pouring=k['P']&&(!view.hall||layout==3);
        nozzle=pos+dir*2.7f+V{0,.74f,0};
        nozzle.y=std::max(nozzle.y,beach.ground(nozzle.x,nozzle.z)+.38f);
        if(view.hall&&layout==3)nozzle=pos+dir*.5f;
        bool scoop=!view.hall&&(scoopId!=-1||(k[VK_SHIFT]&&k['Z']));
        if(!view.hall&&!hud.paused){
            if(scoop)holdSand(pos,dir,press['Z']||(press[VK_SHIFT]&&k['Z']),k['Z'],press[VK_LBUTTON]&&i.locked,i.scroll);
            if(k['C']&&!k[VK_SHIFT]&&campSite()&&!camp.chop(pos,dir)&&notice<=0)say(L"Use V to find the camp palm");
            if(!scoop&&(k['Z']||k['X'])){
                for(float s=.3f;s<12;s+=.05f){
                    V p=pos+dir*s;
                    if(p.y<=beach.ground(p.x,p.z)){
                        beach.imprint(p.x,p.z,.47f,dt*(k['Z']?.92f:-.92f));break;
                    }
                }
            }
        }
        if(!scoop){
            if(press[VK_RBUTTON]&&i.locked)physics->grab(pos,dir);
            if(physics->holding()){
                physics->aim(pos,dir,float(i.scroll));
                if(!k[VK_RBUTTON]||!i.locked)physics->release({});
            }else hud.power=std::clamp(hud.power+float(i.scroll)*2,3.f,55.f);
            if(press[VK_LBUTTON]&&i.locked){
                if(physics->holding())physics->release(dir*hud.power);
                else throwTool(pos,dir);
            }
            if(press['B'])physics->burst(pos,dir,88);
            if(press['0']&&!view.hall&&k[VK_SHIFT]){
                int id=physics->create(Prop::LavaRock,pos+dir*1.961f+V{0,.69f,0},
                            rotateXYZ(0,yaw,0),{1,1,1},3.782f,{0,-.418f,0});
                tray.track(id,3.782f);
                say(L"Basalt   /   hold P to pour sand over the stone");
            }else if(press['0']){
                physics->create(Prop::FibreBall,pos+dir*.65f,rotateXYZ(.464f,yaw,.21f),
                                {1,1,1},1.f,dir*std::min(8.15f,hud.power*.48f),{.64f,1.67f,.54f});
                say(L"Fibre ball");
            }
            if(press['Y']&&view.hall)physics->create(Prop::BrittleRing,pos+dir*.89f,rotateXYZ(1.314f,yaw,.26f),swatch(ticks/5),.871f,
                        dir*hud.power,{3.f,1.f,1.6f});
        }
        if(!hud.paused)accumulator+=double(dt)*(hud.slow?.20:1.);
        if(hud.paused&&press[VK_OEM_PERIOD]){step();step();}
        int n=0;
        while(accumulator>=1./120&&n<(stress?1:12)){accumulator-=1./120;step();n++;}
        if(stress)accumulator=0;
        if(accumulator>.1)accumulator=0;
        feedSound(right,hud.muted);
    }
    void feedSound(V right,bool mute){
        soundListener(view.eye,right,view.hall,mute,view.time);
        Ambience a;
        for(int i=0;i<view.fuelCount;i++)a.fire+=.31f*std::min(1.5f,view.fuel[i].b.w);
        a.fire=std::clamp(std::max(a.fire,view.hall?0.f:.8f*view.burning),0.f,1.3f);
        if(pouring&&device){
            bool liquid=view.liquidFrom!=0xffffffffu&&device->grainCount()>view.liquidFrom;
            (liquid?a.pour:a.sand)=1.f;
            if(liquid)drip=1.f;
        }else if(drip>.01f){drip*=.9971f;a.pour=.17f*drip;}
        a.under=view.underwater&&!view.hall?1.f:0.f;
        const float swum=std::min(1.f,len(view.eye-earlier)*60.f*.9f);earlier=view.eye;
        if(view.hall&&layout==3&&device&&view.liquidFrom!=0xffffffffu&&device->grainCount()>view.liquidFrom
           &&std::hypot(view.eye.x+4.40f,view.eye.z-11.38f)<.77f&&view.eye.y<1.29f){
            // In the full basin: dull water, and sand that rubs in the wake.
            wakeHeard+=(swum-wakeHeard)*(swum>wakeHeard?.13f:.011f);
            a.under=1.f;a.sand=.09f+.31f*wakeHeard;a.pour=0;
        }else wakeHeard*=.97f;
        a.swim=a.under*std::max(wakeHeard,swum*.6f);
        // Wind over the forest, and up on the roof of the hall.
        a.gust=airborne||view.forest?1.f:view.hall&&!view.suite?Path::soft(11.f,17.f,view.eye.y):0.f;
        // The palm groans while it leans, tears off and hits the ground.
        const float now=camp.inclination(),speed=std::fabs(now-lean)*60.f;
        const V trunk=view.eye+view.forward*3.f;
        if(view.strand&&speed<9.f){
            if(camp.segmented()&&!trunkBroken)soundHit(trunk,11.f,CrackSound);
            a.creak=std::min(1.f,1.7f*speed);
            if(leanRate>.55f&&speed<.45f*leanRate){soundHit(trunk,13.f,BoomSound);soundHit(trunk,9.f,CrackSound);leanRate=0;}
            else leanRate=std::max(speed,leanRate*.9f);
        }
        trunkBroken=camp.segmented();lean=now;
        if(view.surge>4.f&&view.surge<16.f&&view.swell<.5f)a.storm=std::min({1.f,(view.surge-4.f)*.21f,(16.f-view.surge)*.31f});
        soundAround(a);
    }
    void paint(Render& r){
        draws.clear();particles.clear();
        float scale=view.hall?galleryScale(layout)/palaceScale:1;
        if(view.suite){
            draws.push_back({studio,pose({})});
            draws.push_back({wild.firstTree,pose({-8.353f,1.49f,-1.09f},rotateXYZ(-.024f,.481f,.042f),{.724f,.583f,.73f})});
            for(int i=0;i<17;i++){
                float s=.59f+float(i%3)*.141f;
                draws.push_back({wild.firstTree+i%2,pose({-12.31f-1.16f*i,-.153f,10.17f*cosf(i*2.39f)},rotateXYZ(0,1.67f*i,0),{s,s,s})});
            }
            for(int i=0;i<471;i++){
                V a={-6.968f-.027f*i,-.083f,3.8f*sinf(i*2.39f)};
                draws.push_back({wild.firstTree+6,pose(a,rotateXYZ(0,.71f*i,0),{2.321f,1.66f,2.53f})});
            }
        }else if(view.strand)draws.push_back({groveSlots[view.strand-1],pose({})});
        else if(!airborne)draws.push_back({view.hall?hallGeometry():scenerySlot[layout==6?3:sparse?2:0],pose({},Q{0,0,0,1},{scale,scale,scale})});
        if(view.forest){
            const auto& valley=view.forestMode?wild.set:wild.flight;
            draws.insert(draws.end(),valley.begin(),valley.end());
            if(view.forestMode){
                draws.push_back({sanctuary,pose({})});
                draws.insert(draws.end(),wild.grove.begin(),wild.grove.end());
            }
        }
        bool wasSubmerged=view.underwater;
        float tideHere=beach.sea(view.eye.x,view.eye.z);
        view.waterline=view.hall?40.f:view.eye.y-tideHere;
        view.underwater=view.waterline<0;
        if(!view.hall&&wasSubmerged&&!view.underwater)surfaced=view.time;
        float atSurface=1.f-Path::soft(.03f,.166f,fabsf(view.eye.y-tideHere));
        float nearWater=Path::soft(.086f,.64f,tideHere-beach.ground(view.eye.x,view.eye.z));
        float lens=std::max(atSurface*nearWater,1.f-Path::soft(.19f,1.92f,view.time-surfaced));
        view.lensWet=view.hall?0:lens;
        view.coastalFlow=beach.flowMap();
        view.swell=beach.swellGain;view.tide=beach.tideLevel;view.surge=beach.elapsed-beach.surgeTime;
        if(!view.hall){
            draws.push_back({0,pose({})});draws.push_back({1,pose({})});
            view.digPatch={};
            if(beach.fine.on&&!view.strand){
                beach.refine();view.digPatch={beach.fine.cx,beach.fine.cz,beach.fine.half,1};
                draws.push_back({sandSheet,pose({}),{1,1,1},21.f,&beach.fine.skin});
            }
            if(campSite())camp.draw(draws,particles,fireHidden);
            if(!burn.active)view.fire=camp.firePos();
            view.burning=!campSite()||fireHidden?0.f:camp.burning();
            if(view.hotB.w>.001f){
                if(!burn.active)view.fire={view.hotA.x,view.hotA.y,view.hotA.z};
                firelight();
            }
            std::copy_n(ripples,12,view.wakes);
            for(auto& d:drops)particles.push_back({d.pos,d.radius,{.81f,.99f,1.16f,-std::min(.74f,d.life*6.f)}});
        }
        if(take.active)draws.insert(draws.end(),take.set.begin(),take.set.end());
        physics->draw(draws);
        // The small hall on the summit and the rings were simulated in
        // courtyard coordinates. Convert the complete assembly to valley
        // metres until it becomes one moving half-scale rigid body.
        if(view.forest&&!airborne&&layout==2){
            for(auto& d:draws)if(d.mesh==arcadeSlot||d.mesh==physics->meshId(Prop::GlowRing)){
                for(int i=0;i<4;i++)for(int j=0;j<3;j++)d.world(i,j)*=.5f;
                if(d.param<0.f)d.param*=.5f;
            }
        }
        auto& panel=layout==1?theatre:drape;
        view.fabric=view.hall&&(!historic(layout)||layout==1)?panel.surface:nullptr;
        view.fabricSlot=panel.slot;
        view.fabricVersion=panel.version+(layout==1?0x40000000u:0);
        if(campSite())camp.canopyData(view);
        if(view.hall&&layout==1&&!airborne&&!view.suite)
            draws.push_back({panel.slot,pose({})});
        if(view.hall&&!view.suite){
            for(size_t i=0,n=draws.size();i<n;i++)if(draws[i].mesh==3){
                if(layout==2){draws[i].mesh=arcadeSlot;continue;}
                if(view.forest){
                    Draw cap=draws[i];cap.mesh=wild.cap;draws.push_back(cap);
                }
                Draw textile=draws[i];textile.mesh=drape.slot;
                for(int j=0;j<3;j++)for(int k=0;k<3;k++)textile.world(j,k)*=palaceScale;
                draws.push_back(textile);
                if(layout!=4){textile.mesh=rail;draws.push_back(textile);}
            }
        }
        hud.bodies=physics->count();hud.hold=physics->holding();
        hud.replay=take.active?take.index:0;
        hud.frame=std::max(0,take.now-1)/2;
        hud.totalFrames=Take::lengths[take.index];
        hud.scenario=Take::labels[take.index];
        hud.started=input.locked||take.active||demo!=0;
        hud.stress=stress;
        if(hud.stats||stress){
            hud.awake=physics->awake();hud.skips=physics->skipped();
            if(!stress&&view.hall){
                hud.marbles=physics->contained();hud.tower=physics->stacked();hud.rings=physics->rings();hud.breaks=physics->shards();
            }
        }
        view.frozen=hud.paused;
        r.render(view,hud,draws,particles,beach.pixels());
    }
};


using Clock=std::chrono::steady_clock;
static double seconds(Clock::time_point start){return std::chrono::duration<double>(Clock::now()-start).count();}
#ifdef SHOAL_QA
#include <io.h>
#include "verify.inl"
#endif
int run(HINSTANCE mod,int argc,wchar_t**argv,bool batch){
    auto arg=[&](const std::wstring& name)->std::wstring{
        for(int i=1;i<argc;i++)if(argv[i]==name)return i+1<argc?argv[i+1]:L"1";
        return {};
    };
    fs::current_path(fs::canonical(argv[0]).parent_path());
    std::error_code cacheError;
    auto cache=fs::current_path()/L"Cache";
    if(!GetEnvironmentVariableW(L"OPTIX_CACHE_PATH",nullptr,0)){
        fs::create_directories(cache/L"OptiX",cacheError);
        if(!cacheError)SetEnvironmentVariableW(L"OPTIX_CACHE_PATH",(cache/L"OptiX").c_str());
    }
    if(!GetEnvironmentVariableW(L"CUDA_CACHE_PATH",nullptr,0)){
        fs::create_directories(cache/L"CUDA",cacheError);
        if(!cacheError)SetEnvironmentVariableW(L"CUDA_CACHE_PATH",(cache/L"CUDA").c_str());
    }
    WNDCLASSEXW wc{sizeof wc};wc.hInstance=mod;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    wc.hIcon=LoadIcon(nullptr,IDI_APPLICATION);wc.lpfnWndProc=Wnd;wc.lpszClassName=L"ShoalCoast";
    RegisterClassExW(&wc);
    RECT work;SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    int w=std::min(1920,int((work.right-work.left)*.86f)),h=std::min(1080,int((work.bottom-work.top)*.82f));
    w=std::min(w,h*16/9);h=w*9/16;
    if(!arg(L"--width").empty()){w=std::clamp(_wtoi(arg(L"--width").c_str()),960,3840);h=w*9/16;}
#ifdef SHOAL_QA
    if(batch&&arg(L"--verify")==L"tune"){w=416;h=234;}
#endif
    RECT rc{0,0,w,h};AdjustWindowRect(&rc,input.style,FALSE);
    auto wnd=CreateWindowExW(0,wc.lpszClassName,L"Shoal  |  Real-time physics",input.style,
        (work.left+work.right-rc.right+rc.left)/2,(work.top+work.bottom-rc.bottom+rc.top)/2,
        rc.right-rc.left,rc.bottom-rc.top,nullptr,nullptr,mod,nullptr);
    if(!wnd)throw std::runtime_error("Window creation failed");
    input.wnd=wnd;input.width=w;input.height=h;
    RAWINPUTDEVICE mouse{1,2,0,wnd};RegisterRawInputDevices(&mouse,1,sizeof mouse);
    Startup opening(mod,work,!batch&&arg(L"--no-splash").empty());
    std::unique_ptr<Render> renderer(createRenderer(wnd,w,h));
    if(opening.canceled()){renderer.reset();DestroyWindow(wnd);return 0;}
    Game world;
    world.init(*renderer,!arg(L"--hall").empty()||!arg(L"--stress").empty(),opening);
    opening.finish();
    if(opening.canceled()){renderer.reset();DestroyWindow(wnd);return 0;}
    if(!arg(L"--stress").empty())world.play(10);
#ifdef SHOAL_QA
    if(batch){verify(world,*renderer,w,h,arg(L"--verify"));return 0;}
#endif
    if(!arg(L"--take").empty())world.startTake(_wtoi(arg(L"--take").c_str()));
    if(!arg(L"--chapter").empty())world.section(_wtoi(arg(L"--chapter").c_str())-1);
    if(!arg(L"--frame").empty()){
        if(!world.take.active)world.startTake(1);
        world.seekFrame(_wtoi(arg(L"--frame").c_str()));
    }
    if(!arg(L"--fine").empty())world.view.quality=2;
    if(!arg(L"--no-blur").empty())world.view.motionBlur=false;
    if(!arg(L"--clean").empty())world.hud.shown=false;
    if(!arg(L"--stats").empty())world.hud.stats=true;
    if(!arg(L"--menu").empty())world.hud.help=world.hud.catalog=true;
    world.hud.muted=!arg(L"--mute").empty();
    soundStart();
    ShowWindow(wnd,SW_SHOW);UpdateWindow(wnd);
    if(!arg(L"--fullscreen").empty())input.toggle();
    auto last=Clock::now(),sample=last;
    int frames=0;
    int stillProgress=0;
    unsigned savedQuality=1;
    Overlay savedHUD{};
    auto savePhoto=[&](bool large){
        auto dir=fs::current_path()/L"Captures";fs::create_directories(dir);
        auto stamp=std::chrono::system_clock::now().time_since_epoch();
        auto name=std::to_wstring(std::chrono::duration_cast<std::chrono::milliseconds>(stamp).count())+
                  (large?L"-4K.png":L".png");
        renderer->save((dir/name).c_str());
    };
    auto restore=[&](){
        world.hud=savedHUD;world.view.quality=savedQuality;
        renderer->resize(w,h);
        stillProgress=0;last=sample=Clock::now();frames=0;
    };
    while(!input.quit){
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT)input.quit=true;
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        if(input.quit)break;
        if(!input.active||IsIconic(wnd)){
            soundListener(world.view.eye,{1,0,0},world.view.hall,true,world.view.time);
            Sleep(70);last=sample=Clock::now();frames=0;continue;
        }
        if(stillProgress){
            bool cancel=input.pressed[VK_ESCAPE];
            input.next();
            if(cancel){restore();world.say(L"Capture canceled");continue;}
            world.hud.photoStep=stillProgress<64?stillProgress:0;
            world.paint(*renderer);
            if(stillProgress>=64){
                savePhoto(true);
                restore();world.say(L"Saved 4K still in Captures");
            }else{
                renderer->present(false);
                ++stillProgress;
            }
            continue;
        }
        if(w!=input.width||h!=input.height){
            w=input.width;h=input.height;renderer->resize(w,h);
        }
        float dt=std::clamp(float(seconds(last)),.0001f,.1f);last=Clock::now();
        world.update(dt);input.next();
        if(world.largeStill){
            world.largeStill=false;
            savedHUD=world.hud;savedQuality=world.view.quality;
            world.hud.shown=world.hud.help=false;
            world.hud.paused=true;world.view.quality=2;
            renderer->resize(3840,2160);
            stillProgress=1;
            continue;
        }
        if(seconds(sample)>.48){
            world.hud.fps=int(frames/seconds(sample)+.5);frames=0;sample=last;
        }
        world.paint(*renderer);
        if(world.screenshot){
            savePhoto(false);world.screenshot=false;world.say(L"Saved in Captures");
        }
        renderer->present(true);++frames;
    }
    input.lock(false);soundStop();renderer.reset();DestroyWindow(wnd);return 0;
}
}
int WINAPI wWinMain(HINSTANCE mod,HINSTANCE,LPWSTR,int){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    int argc=0;wchar_t** argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    bool batch=false;
#ifdef SHOAL_QA
    for(int i=1;i<argc;i++)if(std::wstring(argv[i])==L"--verify")batch=true;
#endif
    int result=1;
    try{result=shoal::run(mod,argc,argv,batch);}
    catch(const std::exception& e){
        shoal::input.lock(false);shoal::soundStop();
        if(batch)std::ofstream(fs::temp_directory_path()/"shoal-error.log")<<e.what();
        else MessageBoxA(nullptr,e.what(),"Shoal",MB_ICONERROR);
    }
    LocalFree(argv);CoUninitialize();return result;
}
