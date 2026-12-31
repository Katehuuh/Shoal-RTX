// The camera path in this grove uses the standing tree's cut centre
// as its origin. Six numbers describe the grip at a key, in lens units.
struct ToolGuide {
    struct Key {float ax,ay,bx,by,reach,roll;};
    std::vector<Key> keys;
    static constexpr int begin=227,end=2157;
    void read(){
        std::ifstream in("assets/tool-arcs.txt");
        keys.resize(end-begin);
        for(auto& q:keys){
            if(!(in>>q.ax>>q.ay>>q.bx>>q.by>>q.reach>>q.roll)||
                !(q.reach>.6f&&q.reach<1.6f)||!std::isfinite(q.ax+q.ay+q.bx+q.by+q.roll))
                throw std::runtime_error("Missing or invalid stone tool motion");
        }
    }
    Key sample(int tick)const{
        int k=tick/2;
        int i=std::clamp(k-begin,0,int(keys.size())-1);
        auto a=keys[i];
        if(!(tick&1)||i+1>=int(keys.size()))return a;
        for(int cut:{369,913,1097,1705,1909,2073})if(k+1==cut)return a;
        auto b=keys[i+1];
        return {(a.ax+b.ax)*.5f,(a.ay+b.ay)*.5f,(a.bx+b.bx)*.5f,
                (a.by+b.by)*.5f,(a.reach+b.reach)*.5f,(a.roll+b.roll)*.5f};
    }
};
ToolGuide blade;
struct Grip {
    int id=-1;
    V last{},edge{},goal{};
    float speed=0;
    bool valid=false,armed=false,saw=false;
}grip;
static constexpr float toolSize=1.054f;
void cutStudy(){
    auto& p=*physics;
    int k=take.now/2;
    float f=.5f*take.now;
    if(take.now==454){
        if(p.holding())p.release({});
        view.strand=8;view.windSlot=groveSlots[7];
        beach.swellGain=.183f;beach.tideLevel=0;beach.changeBank(8);
        p.reset(false,groves[7].rocks,nullptr,6);
        camp.reset(beach);camp.toggleFire();
        drops.clear();std::fill_n(ripples,12,Q{});
        view.lensWet=0;surfaced=-100.f;grip={};
    }
    if(!courtCameras.sample(view,take))throw std::runtime_error("Missing timber camera");
    view.eye=view.eye+(k>=1705?camp.stemAt(.032f+.968f*10/35):camp.origin());
    float falling=Path::soft(1366,1441,f);
    float west=k<369?-93.51f:k<913?-16.81f:k<1097?-57.571f:k<1705?-32.62f-28.578f*falling:k<1909?-143.8f:-136.14f;
    float elevation=k<369?25.22f:k<913?16.8f:k<1097?12.3f:k<1705?36.833f-19.981f*falling:k<1909?13.52f:23.8f;
    view.sunDir=Path::toward(west,elevation);
    view.sunRadius=.011f;view.exposure=k>=1705?.633f:.484f;view.bloom=1.046f;view.dust=.016f;
    view.fade=1.f;view.day=.906f;view.hotA=view.hotB={};view.burning=0;
    view.solarGain={.934f,.987f,.943f};view.skyGain={1.169f,1.183f,1.214f};
    if(k>=1705){
        view.solarGain={1.264f,1.337f,1.39f};
        view.skyGain={1.221f,1.258f,1.343f};
    }
    view.bounce={.061f,.047f,.038f,.85f};
    for(int cut:{369,913,1097,1705,1909,2073})if(take.now==2*cut){
        if(p.holding())p.release({});
        p.remove(grip.id);
        grip={};
    }
    auto cue=blade.sample(take.now);
    V forward=view.forward;
    V right=norm(cross({0,1,0},forward)),up=cross(forward,right);
    V u=norm(forward+right*cue.ax+up*cue.ay),v=norm(forward+right*cue.bx+up*cue.by);
    float span=toolSize*.488f;
    float depth=std::clamp(span/std::max(.083f,len(v*cue.reach-u)),.492f,2.77f);
    if(k>=1705){
        // Keep the hand above the uncut log when the tool is drawn
        // back. The next swing aims through the selected cutting plane.
        V center=camp.stemAt(.032f+.968f*10/35);
        depth=std::min(depth,dot(center-view.eye,u)-.172f);
    }
    V head=view.eye+u*depth;
    V x=norm(v*cue.reach-u),sight=norm(u+v);
    if(k<1705){
        cue.roll=cue.roll*.851f+.381f;
        if(k<369)cue.roll=-.045f;
        else if(k<425)cue.roll=.092f;
    }else cue.roll=cue.roll*.677f+.397f;
    V guide=norm(cross(sight,x));
    V y=guide*cosf(cue.roll)+cross(x,guide)*sinf(cue.roll),z=cross(x,y);
    using namespace DirectX;
    XMMATRIX R{XMVectorSet(x.x,x.y,x.z,0),XMVectorSet(y.x,y.y,y.z,0),
               XMVectorSet(z.x,z.y,z.z,0),XMVectorSet(0,0,0,1)};
    Q turn;XMStoreFloat4(&turn,XMQuaternionNormalize(XMQuaternionRotationMatrix(R)));
    grip.armed=false;grip.saw=k>=1705;
    auto swing=[&](auto& frames){
        int index=0;
        for(int tick:frames){
            float delta=f-tick;
            if(delta>=-4.1f&&delta<5.38f){
                V target=camp.edgeTarget(index,grip.saw);
                V away=norm(view.eye-target);
                float close=Path::soft(-4.1f,.041f,delta)*(1-Path::soft(1.f,5.38f,delta));
                float bite=Path::soft(-1.5f,1.5f,delta);
                target=target+away*(.037f-.088f*bite);
                head=head+(target-head)*close;
                grip.armed=delta>=-.008f&&delta<=3.52f;
            }
            ++index;
        }
    };
    static constexpr int chop[]={631,785,864,925,1019,1113,1191,1287,1366};
    static constexpr int sawing[]={1779,1869,1925,1997,2103};
    if(grip.saw)swing(sawing);else swing(chop);
    V aim=head+x*(.5f*span)-y*(.013f*toolSize);
    if(grip.id==-1)
        grip.id=p.create(Prop::Biface,aim,turn,{.976f,.941f,.927f},toolSize);
    p.drive(grip.id,aim,turn);
    grip.goal=head;
    if(k>2105&&!camp.segmented()&&camp.crossDepth()>=5){
        V pos;Q q;
        if(camp.separate(pos,q)){
            take.logId=p.create(Prop::Timber,pos,q,{1,1,1},1.376f);
            take.mark=pos;
        }
    }
}
void toolContact(){
    if(!take.active||take.index!=8||view.strand!=8||grip.id==-1)return;
    V center;Q turn;
    if(!physics->body(grip.id,center,&turn))return;
    V edge;
    XMStoreFloat3(&edge,XMVector3Rotate(XMVectorSet(-.244f*toolSize,.013f*toolSize,0,0),XMLoadFloat4(&turn)));
    edge=edge+center;
    if(grip.valid){
        V velocity=(edge-grip.last)*120.f;
        grip.speed=len(velocity);
        if(grip.armed&&camp.contact(grip.last,edge,velocity,grip.saw))
            impact(edge,std::min(grip.speed,12.f),WoodSound);
    }
    grip.last=grip.edge=edge;grip.valid=true;
}
