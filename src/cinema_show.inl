// The studio tour is a single scripted client of the interactive physics
// controls. Positions are metres. Scene cuts use the 60 Hz presentation clock.
V swatch(int i)const{
    static constexpr V hues[]={{.985f,.062f,.129f},{.124f,.964f,.314f},{.177f,.204f,.996f},{1,.843f,.028f}};
    return hues[i&3];
}
// Clear glass with a breath of colour.
V clear(int i)const{return swatch(i)*.41f+V{.543f,.571f,.521f};}
#include "metal_throws.inl"
void illumination(){
    const float t=take.t;
    auto& p=*physics;
    view.sunRadius=.0061f;
    if(take.now<1776){
        float rise=Path::soft(.2f,4.07f,t);
        float sky=Path::soft(5.2f,6.573f,t);
        view.day=.15f+.81f*rise;
        float turn=Path::soft(5.34f,9.731f,t)*(1.f-Path::soft(9.92f,14.55f,t));
        view.sunDir=norm({-.079f-.198f*turn,1.f,.575f+.325f*turn});
        view.fade=.051f+.949f*Path::soft(0.f,3.8f,t);
        view.bloom=1.697f;
        view.dust=.91f+2.42f*sky;
        view.exposure=.0003f+.032f*rise+.971f*sky;
    }else if(take.now<2460){
        float pan=Path::soft(14.86f,20.36f,t);
        view.sunDir=norm({-.629f,1.f,.136f-.065f*pan});
        view.day=.872f;
        view.dust=2.18f;view.bloom=1.411f;
        view.exposure=.86f;
    }else{
        view.day=.925f;view.dust=1.85f;view.bloom=1.625f;
        view.sunDir=norm({-.053f,1.f,.723f});
        view.exposure=1.073f;
        fireMetal();
    }
}
void incandescence(){
    const float t=take.t;
    auto& p=*physics;
    if(take.now==4734)p.reset(true,{},nullptr,1);
    view.day=.782f;
    view.bloom=1.958f;
    view.dust=.097f;
    view.sunDir=norm({.012f,1.f,.105f});view.sunRadius=.011f;
    constexpr V tray{-4.40f,1.281f,-11.837f};
    view.fire=tray;view.heat=1.64f*Path::soft(46.69f,54.f,t);
    view.exposure=.692f;
    courtCameras.sample(view,take);
    fireMetal();
}
#include "canopy_moves.inl"
void intermission(){
    const float t=take.t;
    int frame=take.now/2;
    if(take.now==6918)physics->clearLoose();
    view.suite=frame>=4141&&frame<4489;
    airborne=!view.suite;view.forest=!view.suite;
    if(view.suite){
        view.day=.819f;view.sunRadius=.0145f;view.dust=.102f;view.bloom=1.21f;
        if(frame<4311){
            float d=Path::soft(69.02f,71.76f,t);
            view.sunDir=norm({-1,.175f+.087f*d,-.427f+.791f*d});
            view.skyGain={1.146f,1.211f,1.47f};
            view.solarGain={2.836f,2.116f,1.412f};
            expose({t,{2.782f,1.862f,-2.417f},-41.618f,-13.061f,68.28f,.592f});
        }else{
            float d=Path::soft(71.85f,74.55f,t);
            view.sunDir=norm({-1.338f+4.57f*d,.481f+.571f*d,1.f});
            view.skyGain={1.324f,1.461f,1.841f};
            view.solarGain={1.824f,1.583f,1.211f};
            expose({t,{-1.9655f,1.728f,11.1838f},45.637f,-11.3508f,69.9678f,.479f});
        }
    }else{
        forestMove(frame);
        float v[10];
        if(flights.sample(take.now*.5f,v)){
            expose({t,{v[0],v[1],v[2]},v[3],v[4],v[5],exp2f(v[6])});
            view.sunDir=Path::toward(v[7],v[8]);view.dust=v[9];
        }
    }
}
#include "rings.inl"
void contactStudies(){
    auto& p=*physics;
    float t=take.t;
    int f=take.now/2;
    view.day=.861f;view.dust=.61f;view.bloom=1.1f;
    view.sunDir=norm({.023f,1.f,-.159f});view.sunRadius=.006f;
    if(f<6384){
        V a{.53f,1.46f,-4.143f},b{.03f,.216f,.64f};
        float pan=Path::soft(89.82f,92.01f,t),swivel=Path::soft(97,100,t);
        a=a+V{.368f,0,1.707f}*pan+V{.562f,-.41f,1.364f}*swivel;
        b=b+V{-.11f,0,2.489f}*pan+V{-.817f,.09f,-1.47f}*swivel;
        view.sunDir=norm({-.058f,1,-.078f});
        aimAt(a,b,58,.69f-.331f*pan);
        courtCameras.sample(view,take);
        constexpr int rolls[]={5422,5447,5462,5477,5496,5516,5531,5553,
            5676,5755,5789,6002,6018,6030,6042,6052,6062};
        for(int i=0;i<int(std::size(rolls));++i){
            if(take.now!=rolls[i]*2)continue;
            float azimuth=atan2f(view.forward.x,view.forward.z);
            V start=localToCamera(0,-.015f,.739f);
            V forward=norm(view.forward+V{.009f*sinf(i*2.08f),.027f,.009f});
            Q turn=rotateXYZ(.007f*cosf(.616f*i),azimuth-.026f,-1.408f+.036f*sinf(1.47f*i));
            p.create(Prop::VarnishRing,start,turn,pigment((i+2)%4),.422f,
                     forward*5.77f,{.386f*cosf(i),.258f*sinf(i),.117f*i});
        }
    }else if(f<7344){
        // The spherical contacts use the actual hollow metal fixture.
        if(take.now==12768)p.reset(true,{},nullptr,1);
        view.sunDir=norm({-.061f,1.f,.133f});
        view.dust=2.84f;view.bloom=1.61f;
        view.exposure=.74f;
        fireMetal();
    }else{
        arcStudy();
        view.dust=1.844f;
        view.exposure=.716f;
        view.sunDir=norm({-.187f,1,.114f});
        view.bounce={.146f,.192f,.253f,.79f};
        view.bloom=1.328f;
    }
}
#include "grip.inl"
GripPath gripPath{.342697456f,.423650667f,-.649854183f,-2.35080338f,-.807293773f,-.034234345f,-.0155268162f,.429626644f,-1.81696403f,.0433007479f};
void ringAndSculpt(){
    auto& p=*physics;
    const float t=take.t;
    constexpr V center=rackCenter;
    if(take.now==17304){
        p.reset(true,{},nullptr,1);
        loadPair(gripPath);
        for(int i=0;i<17;i++){
            int k=i%6;
            p.create(Prop::TestHead,{1.224f+.254f*(i%3),.172f+.206f*(i/6),-9.787f+.247f*k},rotateXYZ(.37f*i,1.577f*i,.12f*i),
                     swatch((i+1)/2),.432f,{.169f*cosf(i*.847f),-.125f,.112f});
        }
        constexpr V spots[]={{.021f,.043f,-9.538f},{-.131f,.045f,-9.207f},{-.285f,.042f,-8.836f},
                             {.911f,.041f,-12.517f},{.622f,.044f,-12.892f},{1.341f,.042f,-12.342f}};
        for(int i=0;i<int(std::size(spots));i++)
            p.create(Prop::Torus,spots[i],rotateXYZ(.008f*i,.276f*i,0),swatch(i),.382f);
    }
    turnPair(gripPath);
    V a{1.653f,2.476f,.127f};
    V b{-.53f,.16f,1.981f};
    float u=Path::soft(152.28f,155.72f,t);
    float close=Path::soft(155.27f,160.13f,t);
    V q=actor(1,center),moving=actor(0,center);
    V aim=q+(moving-q)*.32f;
    a=a+((aim+V{1.826f-.794f*close,.719f-.387f*close,-.764f+.412f*close})-a)*u;
    b=b+(aim-b)*u;
    view.sunDir=norm({-.081f,1,.386f});view.dust=.316f;
    aimAt(a,b,57,.334f);
}
#include "glass_handle.inl"
void fractureAndElasticity(){
    const float t=take.t;
    const int f=take.now/2;
    auto& p=*physics;
    view.day=.824f;view.sunDir=norm({-.096f,1.f,-.141f});
    view.sunRadius=.005f;view.dust=.79f;
    if(f<10542){
        if(take.now==20472){p.clearLoose();theatre.reset();take.released=0;}
        view.sunDir=norm({-.276f,1.f,-.03f});
        // Walk from the planter to the hanging vase. Keep the centre
        // of the woven medallion as the reference for the handheld pan.
        constexpr Beat sweep[]={
            {170.60f,{-0.5846f,1.7695f,2.7045f},-85.8121f,-26.0558f},
            {170.80f,{-0.7315f,1.7061f,2.8400f},-85.7047f,-25.5094f},
            {171.00f,{-0.8738f,1.6509f,2.9715f},-83.8540f,-22.9606f},
            {171.20f,{-0.9721f,1.6259f,3.0888f},-86.0722f,-21.0357f},
            {171.60f,{-1.1901f,1.6025f,3.1933f},-86.4125f,-10.4632f},
            {172.00f,{-1.2920f,1.6187f,3.2404f},-82.7039f,-1.3394f},
            {172.40f,{-1.2887f,1.6058f,3.2898f},-70.8208f,-2.4467f},
            {172.60f,{-1.2637f,1.6026f,3.3112f},-69.4591f,-10.4800f},
            {173.00f,{-1.1869f,1.5836f,3.4245f},-70.3523f,-16.1730f},
            {173.30f,{-1.1347f,1.6137f,3.5416f},-68.5234f,-18.3808f},
            {173.60f,{-1.0850f,1.6840f,3.6684f},-67.6831f,-20.0126f},
            {174.00f,{-0.9673f,1.7169f,3.8134f},-65.5505f,-21.1818f},
            {174.60f,{-0.7153f,1.8013f,4.0200f},-64.5834f,-21.3870f},
            {175.00f,{-0.5784f,1.8643f,4.2394f},-64.9615f,-22.6441f},
            {175.60f,{-0.4246f,1.8658f,4.6981f},-65.2925f,-24.2906f},
        };
        auto key=Path::sample(sweep,t);
        view.eye=key.pos;view.forward=Path::toward(key.az,key.el);
        view.exposure=.759f;view.fov=69.9638f;
        view.spot=38.f;
        constexpr int shots[]={10255,10270,10282,10294,10306,10317,10328,10339,10351,
                               10362,10373,10384,10395,10407,10418,10430,10442,10453};
        for(int i=0;i<int(std::size(shots));i++)if(take.now==2*shots[i]){
            V q=localToCamera(-.043f,-.009f,.753f);
            V launch=norm(view.forward+V{0,.027f,.009f*sinf(i)})*5.77f;
            float yaw=atan2f(view.forward.x,view.forward.z);
            Q rotation=rotateXYZ(.037f,yaw+3.141593f,0);
            take.logId=p.create(Prop::PaintedHead,q,rotation,swatch(i+1),.572f,launch,
                {.17f,.066f*cosf(.7f*i),.15f*sinf(.419f*i)});
            ++take.released;
        }
    }else if(f<11071){
        if(take.now==21084){
            p.clearLoose();
            constexpr V rings[]={{.959f,.052f,-1.796f},{-.663f,.052f,-5.027f},
                {-.679f,.047f,-5.625f},{-.477f,.047f,-6.016f},{-.081f,.046f,-5.852f},
                {-.283f,.138f,-5.601f},{1.397f,.049f,-4.166f},{2.085f,.046f,-4.578f}};
            constexpr int hues[]={3,1,1,3,2,2,2,0};
            for(int i=0;i<8;i++)p.create(i==0||i>5?Prop::Torus:Prop::GlassRing,rings[i],
                    rotateXYZ(.026f*i,.38f*i,.017f*i),i==0||i>5?swatch(hues[i]):clear(hues[i]),.369f);
            p.create(Prop::GlassHead,{-.739f,.124f,-5.351f},rotateXYZ(.21f,.714f,0),clear(1),.403f);
            p.create(Prop::GlassHead,{-.133f,.136f,-5.314f},rotateXYZ(.114f,1.114f,.4f),clear(1),.381f);
        }
        courtCameras.sample(view,take);
        view.spot=16.14f;view.exposure=.179f;
        // Release each ring as soon as it crosses the lens. The first
        // burst strikes the paving edge-on, the second is turned towards
        // the eye. Only impacts over the fracture threshold free the arcs.
        constexpr int firing[]={10546,10559,10569,10580,10590,10601,10613,10623,
            10633,10642,10652,10661,10672,10687,10698,10766,10799,10822,
            10835,10850,10861,10889,10915,10930};
        for(int i=0;i<int(std::size(firing));i++){
            if(take.now!=2*firing[i])continue;
            bool spin=i>=15;
            float depth=.788f+.026f*cosf(.411f*i);
            V q=localToCamera(-.012f,-.005f,depth);
            float yaw=atan2f(view.forward.x,view.forward.z);
            Q turn=rotateXYZ(.011f*cosf(i*1.72f),yaw+(spin?.657f:.268f)+.048f*sinf(i*.73f),
                    1.493f+.053f*cosf(i*.48f));
            V direction=norm(view.forward+V{.013f*sinf(i*2.39f),.017f+.044f*cosf(i*.928f),.016f});
            take.logId=p.create(Prop::BrittleRing,q,turn,clear(i+1),.403f,direction*5.77f,
                 {.617f*sinf(i*.311f),.246f*cosf(i*.711f),.117f*i});
        }
    }else if(f<11795){
        if(take.now==22142)p.reset(true,{},nullptr,1);
        courtCameras.sample(view,take);
        view.exposure=.204f;
        // The second angle begins with four blocks still in the aisle.
        if(take.now==22690){
            p.clearLoose();
            constexpr V blocks[]={{-1.181f,.229f,-4.737f},{-.633f,.228f,-5.677f},
                                  {-.488f,.228f,-2.808f},{.77f,.227f,-2.943f}};
            constexpr int color[]={0,1,3,3};
            constexpr float angles[]={.29f,-.97f,.633f,1.486f};
            for(int i=0;i<4;i++)p.elastic(Prop::Glass,blocks[i],{},swatch(color[i]),1.047f,rotateXYZ(.0f,angles[i],0));
        }
        constexpr int fire[]={11119,11148,11211,11345,11355,11374,11481,11645};
        constexpr int palette[]={3,0,1,0,1,2,3,0};
        for(int i=0;i<int(std::size(fire));++i){
            if(take.now!=2*fire[i])continue;
            Prop kind=i<3?Prop::Glass:i<6?Prop::LiquidBall:Prop::SoftPrism;
            float depth=i<3?.69f:i<6?.676f:.71f;
            V start=localToCamera(0,-.013f,depth);
            V launch=norm(view.forward+V{.012f*sinf(i),.031f+.017f*cosf(1.33f*i),0})*5.77f;
            float yaw=atan2f(view.forward.x,view.forward.z);
            p.elastic(kind,start,launch,swatch(palette[i]),i<3?1.054f:1.f,
                      rotateXYZ(.02f,yaw+.11f,.017f*i));
        }
    }else if(f<12157){
        if(take.now==23590){
            p.reset(true,{},nullptr,1);
            constexpr V floorRings[]={{-.319f,.049f,-9.101f},{-.85f,.049f,-8.925f},
                                     {-1.085f,.049f,-8.396f},{-1.561f,.049f,-7.708f}};
            constexpr int hues[]={2,1,0,3};
            for(int k=0;k<4;k++)p.create(Prop::GlassRing,floorRings[k],rotateXYZ(.02f*k,.887f*k,.014f*k),swatch(hues[k]),.457f);
            // The camera cuts in with two rolling rings approaching the
            // settled set from the left.
            p.elastic(Prop::GlassRing,{.401f,.235f,-8.917f},{.51f,.094f,-2.34f},swatch(3),.973f,rotateXYZ(.0f,.01f,1.508f));
            p.elastic(Prop::GlassRing,{.343f,.231f,-7.806f},{.62f,.178f,-2.944f},swatch(0),.974f,rotateXYZ(.03f,-.13f,1.447f));
        }
        courtCameras.sample(view,take);
        view.exposure=.241f;
        if(take.now==23590||take.now==23622){
            int i=take.now==23590?0:1;
            float yaw=atan2f(view.forward.x,view.forward.z);
            p.elastic(Prop::GlassRing,localToCamera(.007f,.0f,i?.763f:.911f),
                      norm(view.forward+V{.009f,.036f,0})*5.77f,swatch(i+1),.967f,
                      rotateXYZ(.016f,yaw-.044f,1.502f));
        }
        constexpr int send[]={11986,12091,12109,12122,12134,12146};
        for(int i=0;i<int(std::size(send));++i){
            if(take.now!=send[i]*2)continue;
            float yaw=atan2f(view.forward.x,view.forward.z)+3.141593f;
            p.elastic(Prop::GlassHead,localToCamera(0,-.009f,.722f),
                    norm(view.forward+V{.012f*cosf(i),.031f,.009f})*5.77f,
                    swatch(i+3),.884f,rotateXYZ(.018f,yaw,.017f));
        }
    }else if(f<12783){
        lensStudy();
        view.exposure=.231f;
    }else{
        if(take.now==25566){
            p.reset(true,{},nullptr,1);
            constexpr V bases[]={{.569f,.049f,-6.386f},{.417f,.14f,-6.466f},{.789f,.047f,-7.395f},
                 {-.189f,.044f,-7.199f},{.092f,.046f,-9.543f},{-.492f,.046f,-9.162f},{-.036f,.046f,-9.206f},
                 {-.321f,.046f,-10.73f},{.283f,.043f,-12.357f},{.866f,.044f,-12.042f},
                 {-.472f,.045f,-12.33f},{1.31f,.046f,-11.93f}};
            constexpr int bands[]={1,2,3,3,0,2,1,3,0,3,1,1};
            for(int k=0;k<int(std::size(bases));k++)p.create(Prop::Torus,bases[k],
                rotateXYZ(.008f*k,.42f*k,.006f*k),swatch(bands[k]),.423f);
            // Keep the earlier pile of polished pieces around the planter.
            for(int j=0;j<21;j++){
                int level=j/11;
                V q={1.593f+.054f*(j%3),.135f+.293f*level,-8.35f-.169f*(j%11)};
                q.x+=.355f*(j%2);
                p.create(Prop::TestHead,q,rotateXYZ(.32f*j,.871f*j,1.153f*j),swatch(j/2),.413f);
            }
            constexpr V at[]={{-.033f,.131f,-6.663f},{.006f,.13f,-6.985f},{.296f,.147f,-7.284f},
              {.602f,.138f,-7.644f},{.068f,.12f,-7.866f},{.561f,.141f,-8.182f},
              {.337f,.118f,-8.47f},{.598f,.131f,-8.732f},{.171f,.116f,-8.023f}};
            constexpr int colors[]={2,1,0,3,0,2,1,0,2};
            for(int i=0;i<int(std::size(at));i++)
                p.create(Prop::TintedHead,at[i],rotateXYZ(.327f*i,.718f*i,.291f*i),
                    swatch(colors[i]),.531f,{.071f*i,.176f*.14f*i,-1.47f+.12f*i});
        }
        courtCameras.sample(view,take);
        view.exposure=.242f;
        view.spot=19.f;
        constexpr int fire[]={12836,12850,12862,12876,12887};
        for(int i=0;i<int(std::size(fire));i++)if(take.now==fire[i]*2){
            float yaw=atan2f(view.forward.x,view.forward.z)+3.141593f;
            p.create(Prop::TintedHead,localToCamera(0,-.009f,.737f),rotateXYZ(.049f,yaw,0),
                     swatch(i+3),.531f,view.forward*5.77f,{.141f,.226f*cosf(i),.91f});
        }
    }
}
void bucketStudy(){
    const float t=take.t;
    auto& p=*physics;
    view.day=.875f;view.dust=.774f;view.sunDir=norm({.12f,1,-.169f});view.sunRadius=.0064f;
    constexpr float size=.552f;
    const V station{-.065f,.459f*size,-9.58f};
    if(take.now==26262){
        p.clearLoose();
        take.bodies[0]=p.create(Prop::Bucket,station+V{.327f,.427f,.618f},rotateXYZ(-.047f,-.377f,.071f),{.722f,.768f,.791f},size,
                             {-.719f,.773f,-.874f},{-.37f,.951f,.593f});
    }
    const int bucket=take.bodies[0];
    auto go=[&](V a,V b,float u,float v){return a+(b-a)*Path::soft(u,v,t);};
    if(take.between(219.65f,221.07f)){
        float u=Path::soft(219.65f,221.01f,t);
        p.drive(bucket,station+V{.058f,.254f+.243f*sinf(u*3.1f),-.386f+.325f*u}*size,rotateXYZ(-.28f*u,.756f,1.441f*u));
    }
    if(take.at(221.07f))p.release({-.493f,-.074f,.086f});
    if(take.at(224.43f))take.dragFrom=actor(0,station);
    if(take.between(224.43f,226.97f)){
        float u=Path::soft(224.43f,226.45f,t);
        V q=go(take.dragFrom,station,224.43f,226.56f);
        q.y+=size*(.219f*sinf(3.14159265f*u)+.014f);
        p.drive(bucket,q,rotateXYZ(-.274f*(1-u),1.122f-.143f*u,1.433f*(1-u)));
    }
    if(take.at(226.73f))p.carryHandle(bucket,true);
    if(take.at(226.97f))p.release({});
    if(take.at(229.09f))p.carryHandle(bucket,false);
    V center=actor(0,station);
    if(take.now>=27968&&take.now<29064&&(take.now-27968)%21==0){
        int n=(take.now-27968)/21;
        float a=n*2.399963f,r=.132f+.051f*sinf(n*.462f);
        V origin=center+V{r*cosf(a),.714f+.079f*sinf(n*1.561f),r*sinf(a)}*size;
        p.create(Prop::Mirror,origin,rotateXYZ(.377f*n,0,.81f),{.955f,.951f,.939f},.38f*size,{.072f*sinf(n*1.08f),-.686f,.046f*cosf(.87f*n)});
    }
    if(take.at(243.608f))p.carryHandle(bucket,true);
    if(take.at(252.69f))p.carryHandle(bucket,false);
    if(take.between(244.11f,258.84f)){
        float lift=Path::soft(244.16f,246.95f,t);
        float tilt=.47f*Path::soft(248.84f,250.23f,t)*(1-Path::soft(250.67f,252.81f,t));
        float spill=Path::soft(253.093f,254.804f,t);
        float empty=Path::soft(256.117f,257.087f,t);
        V pos=station+V{.253f*lift-.142f*spill-.041f*empty,.493f*lift-.128f*spill+.28f*empty,.179f*lift+.157f*spill}*size;
        pos=pos+V{.018f*tilt,.081f*tilt,.079f*tilt}*size;
        p.drive(bucket,pos,rotateXYZ(-.057f+.072f*tilt+.162f*spill+.171f*empty,.945f-.138f*tilt-.196f*spill+.622f*empty,tilt*.381f-1.843f*spill+2.578f*empty));
    }
    if(take.at(258.84f))p.release({});
    view.spot=Path::soft(231.77f,232.19f,t)*(4.71f-1.071f*Path::soft(242.f,247.f,t));
    view.exposure=.363f;
    view.sunDir=norm({.101f,1.f,.231f});
}
void towerStudy(){
    auto& p=*physics;
    float t=take.t;
    const V base{.17f,0,-4.436f};
    constexpr float size=.329f;
    constexpr float yaw=-.31616f;
    auto orient=[](V q){return V{.95043f*q.x-.31092f*q.z,q.y,.31092f*q.x+.95043f*q.z};};
    auto delta=[&](V q){return orient(q)*(.329f/.868f);};
    if(take.now==31118){
        p.clearLoose();
        for(int layer=0;layer<18;layer++)for(int k=0;k<3;k++){
            float r=(k-1)*.43f;
            V pos=base+orient({layer%2?r:0,.1131f+layer*.22615f,layer%2?0:r})*size;
            float amber=.893f+.044f*sinf((layer*3+k)*51.17f);
            int id=p.create(Prop::Brick,pos,rotateXYZ(0,yaw+(layer%2)*1.570796327f,0),{amber,amber*.893f,amber*.752f},size);
            if(layer==12&&k==1)take.bodies[0]=id;
            if(layer==10&&k==2)take.bodies[1]=id;
            if(layer==8&&k==0)take.bodies[2]=id;
            if(layer==11&&k==2)take.bodies[3]=id;
            if(layer==9&&k==1)take.bodies[4]=id;
            if(layer==7&&k==0)take.bodies[5]=id;
            if(layer==2&&k==1)take.bodies[6]=id;
            if(layer==0&&k==2)take.bodies[7]=id;
            if(layer==1&&k==0)take.bodies[8]=id;
        }
    }
    auto pull=[&](int index,float a,float b,float range){
        if(take.at(a))take.dragFrom=actor(index,base);
        if(take.between(a,b)){
            float u=Path::soft(a,b-.294f,t);
            V q=take.dragFrom+delta(index<3?V{u*range,0,0}:V{0,0,u*range});
            q.y+=.0081f*Path::soft(.76f,1.f,u);
            p.drive(take.bodies[index],q,rotateXYZ(0,yaw+(index<3?0.f:1.570796327f),0));
        }
        if(take.at(b))p.release(index<3?V{.241f,-1.167f,-.21f}:V{.19f,-.912f,.188f});
    };
    pull(0,261.27f,265.52f,1.611f);
    pull(1,265.93f,268.83f,-1.647f);
    pull(2,269.29f,272.31f,1.724f);
    pull(3,272.52f,275.29f,1.447f);
    pull(4,275.51f,277.04f,-1.603f);
    pull(5,277.14f,277.74f,-1.704f);
    if(take.at(277.954f))take.dragFrom=actor(6,base);
    if(take.between(277.954f,278.52f)){
        float push=Path::soft(277.954f,278.47f,t);
        p.drive(take.bodies[6],take.dragFrom+delta({1.312f,.98f,.821f})*push,rotateXYZ(push*.881f,yaw,push*.937f));
    }
    if(take.at(278.154f))p.push(take.bodies[8],{-.318f,.047f,.163f});
    if(take.at(278.52f))p.release({.31f,.616f,.094f});
    if(take.at(278.575f))take.dragFrom=actor(7,base);
    if(take.between(278.575f,279.158f)){
        float push=Path::soft(278.575f,279.136f,t);
        p.drive(take.bodies[7],take.dragFrom+delta({.82f,.81f,-.91f})*push,rotateXYZ(push*.754f,yaw,push*.91f));
    }
    if(take.at(279.158f))p.release({.474f,-.258f,.41f});
    if(take.at(279.239f))p.push(take.bodies[8],{-.147f,.027f,.062f});
    view.day=.807f;view.sunDir=norm({-.041f,1,.317f});
    view.sunRadius=.0059f;view.dust=.593f;
    aimAt({2.384f,2.198f,-3.814f},base+V{-.027f,1.49f-.88f*Path::soft(279.f,281.75f,t),0},57,.236f);
}

void rainCut(int cut,int startCount){
    auto& p=*physics;
    if(makeLayouts||!p.initialPile(cut,startCount,false)){
        // A missing scene can always be regenerated from a real Jolt pour.
        // Settle the extra drops that fell between the two recorded shots.
        const int stream=cut==0?20:cut==1?15:19;
        const int calm=cut==0?118:cut==1?86:151;
        int n=p.count();
        int elapsed=0;
        while(n<startCount){
            int end=std::min(startCount,n+stream);
            for(;n<end;++n){
                float phase=2.39996323f*n;
                int id=(n*103)%379;
                float column=(id%9)-4.f;
                float row=(id/9)-20.5f;
                float radius=.793f+.026f*sinf(n);
                float y=(cut==0?8.97f:cut==1?15.453f:18.73f)+.209f*cosf(.33f*phase);
                float sweep=.079f*sinf(phase)+.153f*sinf(elapsed*.056f);
                V nozzle={column*.422f+sweep,y,row*.455f+.38f*cosf(phase*.042f)};
                V velocity={2.14f*sinf(phase*.59f),-12.72f+1.23f*sinf(n*.761f),1.99f*cosf(phase)};
                if(cut==2){
                    nozzle.z+=2.027f*sinf(elapsed*.069f)+.47f;
                    if(n%11<=1){
                        float side=(n%9<4)?1.f:-1.f;
                        nozzle.x=side*(2.25f+1.87f*fabsf(sinf(n*.515f)));
                        velocity.x+=side*(.644f+1.38f*sinf(n*.46f));
                    }
                }
                V color=swatch(n^(n>>5)^(n>>7));
                p.create(Prop::MassHead,nozzle,rotateXYZ(.77f*n,phase,.16f*n),color,radius,velocity,
                    {1.88f*sinf(n),2.77f*cosf(phase),.411f});
            }
            p.tick(1.f/120);
            if(++elapsed>3000)throw std::runtime_error("Avalanche start did not converge");
        }
        for(int i=0;i<calm;++i)p.tick(1.f/120);
        if(makeLayouts&&!p.initialPile(cut,startCount,true))throw std::runtime_error("Could not save an avalanche start");
    }else ++layoutLoads;
    take.released=p.count();
    take.pile=take.bed=p.pileLevel();
}
void faultLine(){
    const float t=take.t;
    auto& p=*physics;
    if(take.now==34250){
        p.stress(0);take.released=0;take.pile=0;take.bed=0;
        take.subclock=0;stress=true;
    }
    static constexpr Beat rise[]={
        {285.4166f,{-.347f,2.369f,-11.314f},9.77f,-17.21f,70,.56f},
        {287.84f,{-.45f,2.145f,-10.297f},21.7f,-12.95f,70,.639f},
        {290.57f,{-.496f,2.01f,-10.18f},42.19f,9.44f,70,.711f},
        {292.61f,{-.541f,1.936f,-9.933f},62.23f,-21.4f,70,.552f},
        {292.6333f,{.103f,1.892f,7.303f},-3.93f,-10.28f,70,.592f},
        {295.23f,{-.872f,1.97f,8.452f},-34.72f,-13.21f,70,.442f},
        {297.26f,{-1.33f,3.09f,8.71f},-52.1f,-52.13f,70,.436f},
        {298.46f,{-.693f,3.54f,8.107f},-56.34f,-56.68f,70,.428f},
        {298.4833f,{-.1f,5.78f,-2.74f},-347.6f,-72.6f,61,.628f},
        {302.57f,{.44f,6.11f,-2.49f},-361.98f,-79.44f,63,.679f},
        {305.61f,{-.29f,7.44f,-.41f},-334.05f,-54.4f,62,.648f},
        {308.61f,{-.16f,8.52f,-1.47f},-384.04f,-78.38f,59,.674f},
        {310.54f,{.76f,8.931f,-1.991f},-389.21f,-69.98f,60,.725f},
        {310.55f,{.63f,10.06f,-1.04f},-368.08f,-46.11f,60,.797f},
        {313.58f,{-.872f,11.746f,-1.28f},-346.91f,-50.21f,59,.776f},
        {317.94f,{-.618f,13.346f,-3.781f},-352.83f,-26.886f,61,.657f},
        {320.04f,{1.17f,14.31f,-2.74f},-368.3f,-11.8f,61,.482f},
        {322.55f,{-.854f,16.743f,-3.188f},-346.11f,-58.72f,60,.448f},
        {326.19f,{.69f,17.92f,-4.71f},-366.41f,-43.83f,61,.423f},
        {329.75f,{-.52f,18.75f,-5.56f},-347.1f,-29.97f,61,.412f},
        {332.36f,{-2.22f,20.56f,-5.019f},-335.f,-21.4f,61,.401f},
        {335.38f,{-2.58f,19.41f,-5.414f},-334.85f,-15.86f,60,.409f},
        {337.96f,{.05f,19.19f,-5.293f},-355.14f,-18.938f,61,.399f},
        {341.91f,{.32f,23.341f,-10.549f},-357.1f,-19.94f,61,.429f},
        {345.59f,{-3.731f,27.602f,-14.654f},-346.57f,-36.791f,60,.432f},
        {348.29f,{-8.594f,34.513f,-18.126f},-336.9f,-45.97f,60,.438f},
        {350.03f,{-13.311f,44.457f,-22.61f},-330.84f,-49.76f,59,.443f}
    };
    Beat cam=Path::sample(rise,t);
    if(take.now%45==0)take.bed=p.pileLevel();
    take.pile+=(take.bed-take.pile)*.023f;
    if(t>299)cam.pos.y=std::max(cam.pos.y-.898f*Path::soft(304.51f,311.46f,t),take.pile+1.665f);
    expose(cam);
    courtCameras.sample(view,take);
    float open=Path::soft(313,323,t);
    view.day=.91f;
    view.dust=2.19f-1.771f*Path::soft(290,294.86f,t);
    view.sunDir=norm(V{.032f,1,-.221f}*(1-open)+V{-.579f,.821f,.354f}*open);
    view.sunRadius=.009f;
    view.spot=58.33f*Path::soft(292.57f,292.83f,t)*(1-Path::soft(318.f,322.61f,t));
    view.spot+=18.924f*Path::soft(317.58f,322.73f,t)*(1-Path::soft(337,344,t));
    if(t<292.63f){
        view.sunDir=norm({.092f,1.f,.673f});view.dust=3.494f;
        view.skyGain={.461f,.466f,.551f};
    }
    view.bloom=1.77f;
    if(t>=298.48f&&t<322.55f)view.fov=69.96f;
    view.exposure*=1.014f-.298f*Path::soft(321.f,329.01f,t);
    view.solarGain={.861f,.923f,.997f};
    float blackout=Path::soft(292.57f,292.7f,t)*(1.f-Path::soft(304.75f,310.16f,t));
    view.solarGain=view.solarGain*(1.f-.974f*blackout);
    view.skyGain=view.skyGain*(1.f-.916f*blackout);
    view.dust+=1.641f*Path::soft(303.56f,311.77f,t)*(1.f-Path::soft(318.71f,326.f,t));
    view.spot+=47.12f*blackout;
    if(take.now>=35818&&take.now<38706){
        view.spot=76.3f-49.23f*Path::soft(301.21f,319.33f,t);
        view.dust+=2.56f*(1.f-Path::soft(313.f,320.73f,t));
    }
    view.exposure*=1.f-.176f*Path::soft(318.f,332.36f,t);
    view.fade=std::clamp((21020.f-take.now*.5f)/60.f,0.f,1.f);
    // The profiler opens at 5m10.55s. The additional bodies at three
    // hard cuts are physical starting layouts, never a new frame stream.
    if(take.now==18633*2)rainCut(0,11673);
    if(take.now==19353*2)rainCut(1,16583);
    if(take.now==19785*2)rainCut(2,24033);
    constexpr float timing[][2]={
        {285.416667f,0},{285.88f,0},{285.90f,1},{286.351f,1},{286.425f,2},{289.f,39},{292.63f,92},
        {295.71f,151},{298.469f,205},{301.f,1693},{305.f,3718},{310.55f,5772},
        {310.551f,11673},{311.f,11783},{312.f,12059},{313.7f,12495},{315.f,12769},
        {316.f,12993},{317.f,13269},{318.58f,13569},{320.f,13859},{321.33f,14231},
        {322.548f,14543},{322.55f,16583},{323.f,16601},{325.f,17039},{327.66f,17589},
        {329.749f,18065},{329.75f,24033},{330.46f,24138}
    };
    float amount=0;
    for(int j=1;j<int(std::size(timing));j++){
        float a=std::clamp((t-timing[j-1][0])/(timing[j][0]-timing[j-1][0]),0.f,1.f);
        amount+=(timing[j][1]-timing[j-1][1])*a;
    }
    int target=std::min(24138,int(amount+.5f));
    while(take.released<target){
        int n=take.released++;
        float phi=2.39996323f*n;
        auto rot=rotateXYZ(phi,.845f*n,.113f*n);
        float az=atan2f(view.forward.x,view.forward.z),el=asinf(std::clamp(view.forward.y,-1.f,1.f));
        V omega={.91f*sinf(n),2.3f*cosf(.781f*n),.84f};
        if(n<205){
            V source=localToCamera(.008f*sinf(phi),-.011f,1.173f);
            float speed=t<292.633f?7.90f:20.67f;
            V velocity=view.forward*speed;
            rot=rotateXYZ(0,az,.022f*sinf(phi));
            omega=omega*.133f;
            p.create(Prop::TestHead,source,rot,swatch(n+2),.714f,velocity,omega);
        }else{
            // A disc of muzzles in camera space spreads each group across
            // the field of view. There is a clear central lane. Each piece
            // leaves the emitter with its own velocity and angular momentum.
            int lane=n%19,band=lane>6?2:lane>0?1:0;
            float theta=(lane-(band==2?7:1))*3.14159265f/(band==2?6:3)+.038f*t;
            float radius=.767f+.025f*sinf(n);
            float r=band==2?1.026f:band==1?.471f:0.f;
            float x=cosf(theta)*r,y=sinf(theta)*r;
            float distance=(band==2?1.805f:band==1?1.852f:1.356f)+.066f*sinf(phi);
            V source=localToCamera(x,y,distance);
            V axis=norm(source-view.eye);
            V velocity=norm(view.forward*.762f+axis*.238f)*20.67f;
            rot=rotateXYZ(-.23f*el+.263f*sinf(theta),az+.316f*cosf(theta),.01f);
            omega=omega*.157f;
            p.create(Prop::MassHead,source,rot,swatch(n+2),radius,velocity,omega);
        }
    }
}
void showcase(){
    const int f=take.now/2;
    view.suite=view.forest=airborne=false;
    view.heat=0;view.fade=1;view.bloom=1;view.bounce={};
    view.spot=0.f;
    if(f<2367)illumination();
    else if(f<3459)incandescence();
    else if(f<5390)intermission();
    else if(f<8652)contactStudies();
    else if(f<10236)ringAndSculpt();
    else if(f<13131)fractureAndElasticity();
    else if(f<15559)bucketStudy();
    else if(f<17125)towerStudy();
    else faultLine();
}
