// A picked-up clod stores the measured volume missing from the height
// field. After release it follows the rigid-body solver until it strikes
// the bank or falls apart in the water. Return this same volume to shore.
struct Clod {
    int id;
    float volume,radius,wetAge=0;
    bool released=false;
};
struct GrainShower {
    V at;
    unsigned count;
};
StoneCatchment tray;
std::vector<GrainShower> looseSand;
double scattered=0;
void updateTray(){
    if(tray.id==-1)return;
    V pos;Q q;
    if(!physics->body(tray.id,pos,&q)){
        tray.track(-1,1);
        return;
    }
    tray.rebuild(meshes[physics->meshId(Prop::LavaRock)],pos,q);
}
void stepShoreGrains(){
    if(physics->count()==0&&tray.id!=-1)tray.track(-1,1);
    if(!looseSand.empty()){
        auto& next=looseSand.front();
        tray.source=next.at;
        tray.emit=std::min(414u,next.count);
        next.count-=tray.emit;
        if(!next.count)looseSand.erase(looseSand.begin());
    }else tray.emit=0;
    bool useTray=tray.id!=-1||tray.emit;
    device->grainStep(beach.pixels(),pouring,nozzle,useTray?2:0,0xffffffffu,2,useTray?&tray:nullptr);
}
std::vector<Clod> clods;
int scoopId=-1;
float scoopDistance=1.293f;
double gathered=0,returned=0,escaped=0;
int collect(V site,float radius,float depth){
    if(scoopId!=-1||physics->holding())return -1;
    float ground=beach.ground(site.x,site.z);
    float v=beach.cut(site.x,site.z,radius,radius,0,depth,0.f,.953f);
    if(v<.000021f){beach.deposit(site.x,site.z,v);return -1;}
    float r=std::cbrt(v*(.75f/3.14159265f));
    site.y=ground+r+.041f;
    float damp=std::clamp(.373f-ground,0.f,.39f);
    V tint=V{.921f,.912f,.918f}*(1.f-.38f*damp);
    scoopId=physics->create(Prop::SandClump,site,{0,0,0,1},tint,r/.105f,{0,.17f,0});
    gathered+=v;
    soundHit(site,4.7f,SandSound);
    clods.push_back({scoopId,v,r});
    return scoopId;
}
void releaseClod(V impulse){
    if(scoopId==-1)return;
    for(auto& c:clods)if(c.id==scoopId)c.released=true;
    physics->release(impulse);scoopId=-1;
}
void depositClods(float dt){
    for(auto& clod:clods){
        if(!clod.released)continue;
        V p{};
        if(!physics->body(clod.id,p)){
            escaped+=clod.volume;clod.volume=0;
            continue;
        }
        float bed=beach.ground(p.x,p.z);
        float water=beach.sea(p.x,p.z);
        if(water>bed+.023f&&p.y<water)clod.wetAge+=dt;
        // Test the footprint, including where a stone or a steep rim
        // supports the ball away from its vertical centre line.
        float supported=bed+clod.radius;
        float cap=tray.at(p);
        for(int i=0;i<8;i++){
            float a=i*.7853981634f;
            V side=p+V{cosf(a),0,sinf(a)}*(clod.radius*.729f);
            supported=std::max(supported,beach.ground(side.x,side.z)+clod.radius*.685f);
            cap=std::max(cap,tray.at(side)-clod.radius*.316f);
        }
        if(cap>bed+.029f&&p.y<=cap+clod.radius+.046f&&p.y>=cap-.17f){
            // Grain volumes occupy 62% of a settled sample. Convert one
            // scoop into independent, colliding 10 mm grains.
            constexpr float grainVolume=5.235987756e-7f;
            unsigned n=unsigned(std::round(clod.volume*.62f/grainVolume));
            unsigned reserved=device->grainCount();
            for(auto& q:looseSand)reserved+=q.count;
            if(n&&reserved+n<=200000u){
                V top=p;top.y=std::max(cap+.117f,p.y);
                looseSand.push_back({top,n});
                scattered+=clod.volume;clod.volume=0;
                physics->remove(clod.id);continue;
            }
        }
        if(p.y>supported+.034f&&clod.wetAge<.287f)continue;
        if(std::abs(p.x)>23.3f||std::abs(p.z)>23.3f)continue;
        float volume=beach.deposit(p.x,p.z,clod.volume);
        soundHit(p,6.3f,SandSound);
        returned+=volume;
        if(volume<clod.volume-.000001f){
            for(int j=0;j<7&&clod.volume>volume+.000001f;j++){
                float angle=j*2.39996323f;
                float extra=beach.deposit(p.x+.381f*cosf(angle),p.z+.381f*sinf(angle),clod.volume-volume);
                returned+=extra;volume+=extra;
            }
        }
        escaped+=std::max(0.f,clod.volume-volume);
        clod.volume=0;physics->remove(clod.id);
    }
    std::erase_if(clods,[](auto& c){return c.volume<=0;});
}
void holdSand(V eye,V dir,bool pressed,bool active,bool launch,int scroll){
    if(pressed&&!physics->holding()&&scoopId==-1){
        for(float t=.37f;t<10;t+=.037f){
            V p=eye+dir*t;
            if(p.y>beach.ground(p.x,p.z))continue;
            if(collect(p,.184f,.158f)>=0){
                scoopDistance=std::clamp(t-.35f,.62f,1.614f);
                say(L"Sand   /   release Z to drop, left click to throw");
            }
            break;
        }
    }
    if(scoopId==-1)return;
    if(!active||launch){
        releaseClod(launch?dir*std::clamp(hud.power,2.f,17.f):V{});
        return;
    }
    scoopDistance=std::clamp(scoopDistance+scroll*.218f,.54f,6.f);
    V p=eye+dir*scoopDistance;
    p.y=std::max(p.y,beach.ground(p.x,p.z)+.193f);
    physics->lead(scoopId,p);
}
