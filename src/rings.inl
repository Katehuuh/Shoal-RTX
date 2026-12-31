// Slip the first sixteen rings over the tapered bronze pole, then throw
// another burst across the rack. Every ring has a real opening formed by
// contacting capsule chords. The shaft belongs to the static arcade mesh.
struct RingFeed {
    float size=.43522951f,speed=4.83395529f,center=8.92093563f,drop=-1.05144572f,
          twist=4.99983168f,aim=.0148684159f,tilt=1.8184526f,offset=.307503253f;
} feed;
static constexpr int loadedAt[]={7468,7484,7497,7507,7517,7526,7534,7540,
    7546,7551,7556,7560,7565,7570,7575,7579};
static constexpr int volleyAt[]={8210,8221,8229,8237,8246,8255,8265,8274,8283,8292,
    8302,8312,8322,8331,8340,8350,8359,8369,8380,8390,8400,8410,8420,8430,8440,
    8452,8462,8472,8483,8493,8504,8515,8525,8534,8544,8553,8564,8574};
V pigment(int i)const{
    static constexpr V dye[]={{1.f,.893f,.146f},{.997f,.149f,.242f},
        {.163f,.962f,.284f},{.258f,.31f,1.f}};
    return dye[i&3];
}
int loadSpike(int i){
    float j=sinf(float(i)*2.39996323f);
    V q={feed.offset+.009f*j,feed.center+feed.aim*cosf(i*1.41f),1.833f+feed.aim*j};
    V v={sqrtf(feed.speed*feed.speed-feed.drop*feed.drop),feed.drop,.035f*cosf(.417f*i)};
    return physics->create(Prop::VarnishRing,q,rotateXYZ(.032f*j,-.015f*cosf(.317f*i),
        -feed.tilt+.033f*sinf(i*.761f)),pigment(i),feed.size,v,{feed.twist,-.243f*feed.twist,.53f*j});
}
void arcStudy(){
    if(take.now==14688)physics->reset(true,{},nullptr,1);
    courtCameras.sample(view,take);
    for(int i=0;i<int(std::size(loadedAt));++i)
        if(take.now==loadedAt[i]*2)take.bodies[i]=loadSpike(i);
    // Inspect three individual rings with a compliant angular grab.
    auto slide=[&](int i,float a,float b,float along,float lift,float turn){
        int begin=int(a*120+.5f),end=int(b*120+.5f);
        if(take.now==end){physics->release({});return;}
        if(take.now<begin||take.now>end)return;
        if(take.now==begin)take.mark=actor(i,{1.44f,8.52f,1.832f});
        float u=(take.now-begin)/float(end-begin);
        float weight=Path::soft(0.f,.267f,u)*(1.f-.78f*Path::soft(.62f,.984f,u));
        float pull=Path::soft(.034f,.512f,u);
        V q=take.mark+V{-along,.263f*along,0}*pull+V{0,lift,.064f*sinf(9.6f*u)}*weight;
        physics->drive(take.bodies[i],q,rotateXYZ(-.118f*weight,turn*.621f*weight,
                       -1.83f+turn*weight));
    };
    slide(14,129.405f,131.697f,.054f,.165f,.793f);
    slide(15,132.13f,133.496f,.08f,.166f,1.17f);
    slide(9,133.754f,135.583f,.066f,.157f,-.58f);
    if(!(take.now&1))for(int i=0;i<int(std::size(volleyAt));++i){
        if(take.now!=volleyAt[i]*2)continue;
        float angle=atan2f(view.forward.x,view.forward.z);
        V q=localToCamera(0,.009f,.737f);
        V direction=norm(view.forward+V{.043f*sinf(i*2.013f),.055f+.017f*cosf(.54f*i),0});
        physics->create(Prop::VarnishRing,q,rotateXYZ(.074f*sinf(i),angle,-1.561f),
            pigment(i),feed.size,direction*5.77f,{2.99f,1.476f*sinf(i*1.363f),1.711f});
    }
}
