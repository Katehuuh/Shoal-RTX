// The leaning palm burns through at a height of one metre. The upper part
// is a single rigid body from then on: it lies on the beach, reaches into
// the surf, loses its heat to the water and finally floats. Picture cuts
// put the same body in a new place. A dry frond in the grove closes.
struct Blaze{
    int palm=-1,stub=-1;
    bool loose=false;
    float heat[8]{},stubHeat=1;
    V low{},high{},bow{};
}blaze;
static constexpr float charred=.52f; // burnt share of the loose trunk
void enterShore(int site,float swell,float tide=0){
    auto& p=*physics;
    if(p.holding())p.release({});
    burn={};view.fuelCount=0;view.heat=0;view.hotA=view.hotB={};view.scorch={};view.stoneWash={};
    view.strand=site;view.windSlot=groveSlots[site-1];
    beach.swellGain=swell;beach.tideLevel=tide;beach.changeBank(site);
    p.reset(false,groves[site-1].rocks,nullptr,10);
    drops.clear();std::fill_n(ripples,12,Q{});view.lensWet=0;surfaced=-100.f;
    auto& tree=groves[10];
    blaze.palm=blaze.stub=-1;blaze.loose=false;
    blaze.low=tree.palmLow;blaze.high=tree.palmHigh;
    blaze.bow=tree.palmMid-(tree.palmLow+tree.palmHigh)*.5f;
    if(site!=13)p.plant(standSlot,tree.palmLow,tree.palmMid,tree.palmHigh);
    take.logId=-1;
}
// A point on the axis of the loose trunk, 0 at the break and 1 at the crown.
V trunkPoint(float u)const{
    V q=(blaze.high-blaze.low)*(u-.5f)+blaze.bow*(4*u*(1-u));
    V centre=(blaze.low+blaze.high)*.5f;
    if(!blaze.loose)return centre+q;
    Q turn{0,0,0,1};physics->body(blaze.palm,centre,&turn);
    return centre+transformed(turn,q);
}
// Resting pose with the break at (x,z), the crown toward the heading and
// the natural bend of the stem lying flat to the right.
void restPose(float x,float z,float heading,float lift,V& centre,Q& turn)const{
    V d=blaze.high-blaze.low;float l=len(d);
    float a=heading*.01745329f;
    V tip{x+sinf(a)*l,0,z+cosf(a)*l};
    V from{x,beach.ground(x,z)+lift,z};
    tip.y=beach.ground(tip.x,tip.z)+lift+.13f;
    V e1=d*(1/l),es=norm(blaze.bow-e1*dot(blaze.bow,e1)),e3=cross(e1,es);
    V t1=norm(tip-from),ts=norm(cross({0,1,0},t1)),t3=cross(t1,ts);
    XMMATRIX A={e1.x,es.x,e3.x,0, e1.y,es.y,e3.y,0, e1.z,es.z,e3.z,0, 0,0,0,1};
    XMMATRIX B={t1.x,t1.y,t1.z,0, ts.x,ts.y,ts.z,0, t3.x,t3.y,t3.z,0, 0,0,0,1};
    XMStoreFloat4(&turn,XMQuaternionNormalize(XMQuaternionRotationMatrix(XMMatrixMultiply(A,B))));
    centre=from-transformed(turn,d*-.5f);
}
void layTrunk(float x,float z,float heading,float lift=.176f){
    auto& p=*physics;
    if(!blaze.loose){blaze.palm=p.topple({},{});blaze.loose=true;take.logId=blaze.palm;}
    V c;Q q;restPose(x,z,heading,lift,c,q);p.place(blaze.palm,c,q);
}
// Position on the standing stem at a height above the foot.
float atHeight(float h)const{
    float a=0,b=1,foot=beach.ground(0,0);
    for(int i=0;i<22;i++){float t=(a+b)*.5f;(trunkPoint(t).y-foot<h?a:b)=t;}
    return a;
}
void trunkFire(float from,float to,float strength,float girth,float scorchTo){
    V raise{0,blaze.loose?.057f:0.f,0};
    V a=trunkPoint(from)+raise,b=trunkPoint(to)+raise,m=trunkPoint((from+to)*.5f)+raise,e=trunkPoint(scorchTo);
    view.hotA={a.x,a.y,a.z,girth};view.hotB={b.x,b.y,b.z,strength};
    view.heatBend=m-(a+b)*.5f;
    view.scorch={e.x,e.y,e.z,1.f};
    view.heat=.78f*strength;
}
void smallFire(V a,V b,float radius,float strength){
    if(view.fuelCount>=4||strength<.03f)return;
    view.fuel[view.fuelCount++]={{a.x,a.y,a.z,radius},{b.x,b.y,b.z,strength},{.4f,.8f,0,0}};
}
void standLight(float f){
    view.fade=std::clamp((10599.f-f)/30.f,0.f,1.f);
    view.burning=0;view.bounce={};view.charAmount=1;view.sunRadius=.0087f;view.dust=.04f;
    view.solarGain=view.skyGain={1,1,1};view.bloom=1.14f;view.fuelCount=0;view.heatBend={};
    if(f<7168){view.sunDir=Path::toward(38.f,56.f);view.day=.96f;view.exposure=.43f;}
    else if(f<7332){view.sunDir=Path::toward(137.4f,1.9f);view.day=.53f;view.exposure=.62f;view.solarGain={1.7f,1.27f,.93f};}
    else if(f<7489){view.sunDir=Path::toward(137.4f,-4.3f);view.day=.21f;view.exposure=.54f;}
    else if(f<7778){view.sunDir=Path::toward(137.4f,-21.f);view.day=.02f;view.exposure=.47f;view.skyGain={.001f,.001f,.001f};view.bloom=2.7f;}
    else if(f<8019){view.sunDir=Path::toward(-61.f,3.1f);view.day=.49f;view.exposure=.63f;view.solarGain={1.93f,1.34f,.91f};}
    else if(f<9789){view.sunDir=Path::toward(-84.f,2.3f);view.day=.51f;view.exposure=.63f;view.solarGain={1.83f,1.31f,.89f};}
    else{view.sunDir=Path::toward(71.f,5.2f);view.day=.56f;view.exposure=.63f;view.solarGain={.93f,.71f,.53f};}
}
void surfHeat(float f){
    // Eight sections along the burnt part. A section cools while the
    // simulated water covers it, and dies for good once it is cold.
    for(int i=0;i<8;i++){
        V q=trunkPoint(charred*(i+.5f)/8.f);
        float sea=beach.sea(q.x,q.z),bed=beach.ground(q.x,q.z);
        float under=sea>bed+.02f?std::clamp((sea-q.y+.17f)/.27f,0.f,1.f):0.f;
        float shelter=i==0?.17f:i==1?.37f:1.f; // the break points up the beach
        if(f<9114)blaze.heat[i]=std::max(i==0?.46f:0.f,blaze.heat[i]-under*shelter*.0137f);
        else blaze.heat[i]=std::max(0.f,blaze.heat[i]-(.0011f+under*.0061f));
    }
}
void standStudy(){
    auto& p=*physics;
    const int now=take.now;const float f=now*.5f;
    if(now==14038)enterShore(11,.41f);
    if(now==15556)layTrunk(1.70f,3.74f,90.f);
    if(now==16038){
        enterShore(12,.63f);layTrunk(-3.9f,-1.3f,18.f);
        blaze.stub=p.create(Prop::TrunkStub,{2.6f,1.1f,3.4f},rotateXYZ(1.5708f,0,0),{.9f,.8f,.7f},1.f);
        blaze.stubHeat=1.f;
    }
    if(now==16594)layTrunk(-.7f,-2.5f,18.f);
    if(now==16686){
        p.remove(blaze.stub);blaze.stub=-1;
        std::fill_n(blaze.heat,8,1.f);
        layTrunk(0,-.4f,18.f);
    }
    if(now==18228){layTrunk(0,1.9f,18.f,.31f);for(int i=1;i<8;i++)blaze.heat[i]=0;blaze.heat[0]=.57f;}
    if(now==19578)enterShore(13,.41f);
    if(!courtCameras.sample(view,take))throw std::runtime_error("Missing burning palm camera");
    standLight(f);
    if(f<7778){
        float night=Path::soft(7489,7500,f);
        float from=atHeight(1.34f-.33f*night);
        float to=atHeight(2.41f+.05f*Path::soft(7168,7332,f)+.29f*Path::soft(7332,7480,f)+.41f*Path::soft(7600,7770,f));
        float force=f<7168?.37f+.11f*Path::soft(7022,7160,f):f<7332?.47f+.13f*Path::soft(7170,7320,f):f<7489?.87f:1.13f;
        trunkFire(from,to,force,.176f,to+.021f);
        return;
    }
    if(f<8019){
        trunkFire(.005f,charred-.02f,1.07f,.183f,charred);
        V stump=blaze.low;
        smallFire(stump-V{.06f,.19f,.07f},stump+V{.01f,.06f,.01f},.121f,.87f);
        smallFire({.83f,beach.ground(.83f,1.27f)+.04f,1.27f},{.87f,beach.ground(.83f,1.27f)+.09f,1.31f},.083f,.79f);
        return;
    }
    if(f<8343){
        // A glowing piece of the stem is carried out and pushed under.
        V eye=view.eye,aim=localToCamera(0,-.055f,3.13f);
        float dip=Path::soft(8183,8207,f)*(1.f-Path::soft(8236,8268,f));
        aim.y-=.67f*dip;
        float yaw=atan2f(view.forward.x,view.forward.z);
        p.steer(blaze.stub,aim,rotateXYZ(1.5708f,yaw,0),.93f);
        V c=aim;Q t{0,0,0,1};p.body(blaze.stub,c,&t);
        float under=std::clamp((beach.sea(c.x,c.z)-c.y+.11f)/.21f,0.f,1.f);
        blaze.stubHeat=std::max(0.f,blaze.stubHeat-under*.021f);
        V a=c-transformed(t,{0,.11f,0}),b=c+transformed(t,{0,.11f,0});
        view.hotA={a.x,a.y,a.z,.147f};view.hotB={b.x,b.y,b.z,.91f*blaze.stubHeat};
        view.scorch={b.x,b.y,b.z,1.f};view.heat=.6f*blaze.stubHeat;
        return;
    }
    if(f<9789){
        surfHeat(f);
        if(f>=9114){
            // Afloat. The body follows the simulated surface.
            V c;Q q;restPose(0,1.9f,18.f,0,c,q);
            V a=trunkPoint(.1f),b=trunkPoint(.9f);
            c.y=.5f*(beach.sea(a.x,a.z)+beach.sea(b.x,b.z))+.047f;
            p.steer(blaze.palm,c,q,.31f);
        }
        int n=0;while(n<8&&blaze.heat[n]>.05f)n++;
        float sum=0;for(int i=0;i<n;i++)sum+=blaze.heat[i]/n;
        trunkFire(.004f,std::max(.03f,charred*n/8.f),n?1.03f*sum:0.f,.181f,charred);
        for(int i=n+1;i<8;i++)if(blaze.heat[i]>.09f){
            V q=trunkPoint(charred*(i+.2f)/8.f),r=trunkPoint(charred*(i+.8f)/8.f);
            smallFire(q,r,.117f,.71f*blaze.heat[i]);
        }
        return;
    }
    // The flame climbs from the tip of the hanging frond toward the crown.
    view.charAmount=0;view.hotA=view.hotB={};view.scorch={};
    V crown=groves[12].fernHigh;
    auto frond=[&](float u){
        V tip{.03f,beach.ground(0,-3.9f)+.29f,-3.87f};
        V q=crown+(tip-crown)*u;q.y+=1.57f*4*u*(1-u);return q;
    };
    float climb=Path::soft(9990,10590,f);
    view.heat=.4f;
    auto lick=[&](float u,float r,float s){V q=frond(u);smallFire(q,q+V{.013f,.117f,.021f},r,s);};
    lick(.99f-.29f*climb,.087f,.83f);
    if(f>10060)lick(.88f-.41f*climb,.071f,.67f*Path::soft(10060,10110,f));
    if(f>10240)lick(.71f-.47f*climb,.067f,.71f*Path::soft(10240,10290,f));
    if(f>10050&&f<10290){V q{.27f,beach.ground(.27f,-4.6f)+.05f,-4.6f};smallFire(q,q+V{.19f,.03f,.11f},.077f,.83f*(1.f-Path::soft(10190,10290,f)));}
}
