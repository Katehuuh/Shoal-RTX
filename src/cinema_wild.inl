// The shafts are part of the actual triangle mesh. Both tests throw a
// hollow, rotating ring over a pointed end, with clearance for the taper.
void threadLoop(int index,bool bright){
    constexpr V choices[]={{.982f,.782f,.029f},{.997f,.089f,.164f},{.233f,.933f,.347f},{.09f,.211f,.987f}};
    float z=(bright?-1.865f:1.833f)+.0081f*sinf(index*.97f);
    float tilt=1.829f+.038f*sinf(1.71f*index);
    float speed=bright?3.243f:3.47f;
    V pos{.228f,8.946f+.013f*cosf(.5f*index),z};
    V v{speed,-.823f,.036f*cosf(index*.36f)};
    int id=physics->create(bright?Prop::GlowRing:Prop::Torus,pos,
        rotateXYZ(.034f*cosf(.83f*index),-.025f*sinf(2.15f*index),-tilt),
        bright?V{1.f,.986f,.393f}:choices[index%4],bright?.531f:.344f,v,
        {6.57f,-1.49f,-.132f});
    if(index>=0&&index<int(take.bodies.size()))take.bodies[index]=id;
}
// The canopy experiment starts with two rooted trees. The first hand
// contact frees the selected tree. Later grips pick up its existing body.
void canopyPulls(){
    const int tick=take.now;
    auto& p=*physics;
    constexpr int first[]={2074,2424};
    constexpr float size[]={1.371f,1.122f};
    constexpr V site[]={{47.121f,0,-10.699f},{41.519f,0,-13.688f}};
    for(int j=0;j<2;j++){
        V q=site[j];
        q.y=Wilds::ground(q.x/Wilds::flightScale,q.z/Wilds::flightScale)*Wilds::flightScale+.109f;
        int model=wild.firstTree+j;
        if(tick<first[j]*2)
            take.set.push_back({model,pose(q,{0,0,0,1},{size[j],size[j],size[j]}),{1.197f,1.043f,.789f}});
        if(tick==first[j]*2){
            take.bodies[j+10]=p.uproot(model,q,size[j],j!=0);
            p.toss(take.bodies[j+10],{0,j==1?34.16f:15.96f,0},{});
        }
    }
    auto haul=[&](int n,int start,int stop,V dest,V angle,V release,V spin){
        int id=take.bodies[n+10];
        if(tick<start*2||tick>stop*2)return;
        if(tick==start*2){
            take.dragFrom=actor(n+10,dest);
            take.turn={0,0,0,1};
            p.body(id,take.dragFrom,&take.turn);
        }
        float u=Path::soft(float(2*start),float(start+stop),float(tick));
        if(tick<2*stop){
            auto rot=rotateXYZ(angle.x,angle.y,angle.z);
            Q aim;
            XMStoreFloat4(&aim,XMQuaternionSlerp(XMLoadFloat4(&take.turn),XMLoadFloat4(&rot),u));
            p.drive(id,take.dragFrom+(dest-take.dragFrom)*u,aim);
        }else{
            p.release({});
            p.toss(id,release,spin);
        }
    };
    haul(0,2074,2121,{46.2f,-10.663f,-8.19f},{-.23f,.84f,.782f},
        {-5.98f,1.32f,-2.682f},{.626f,-.163f,.716f});
    haul(0,2340,2365,{38.12f,-8.844f,-13.986f},{.077f,1.36f,.718f},
        {-19.66f,11.31f,-5.25f},{-.491f,1.23f,1.177f});
    haul(1,2424,2448,{37.449f,-9.41f,-12.384f},{.148f,.18f,.391f},
        {-11.7f,3.748f,-2.76f},{.176f,.513f,.623f});
    haul(1,2500,2511,{32.58f,-7.739f,-13.445f},{.176f,.03f,.774f},
        {-39.3f,15.4f,-15.27f},{.083f,-.184f,.395f});
}
struct FlightInput {
    float range=20.527f,lift=.97f;
    float pan=0,tilt=0;
    V spin{};
};
std::array<FlightInput,9> throws={{
    {22.0302647f,1.0895379f,0.2305907f,1.3893994f,{0.0754279f,0.0198253f,-0.0066936f}},
    {22.4693792f,0.5732007f,0.6234109f,1.4026210f,{0.1177022f,-0.0283768f,0.0938819f}},
    {21.5205347f,2.0630000f,0.0892381f,1.1603188f,{0.0321511f,-0.0361510f,0.0701256f}},
    {22.7442055f,0.7607592f,-1.5472648f,0.9319425f,{-0.0615763f,-0.0218117f,0.1328285f}},
    {22.2165355f,-0.1103942f,0.4542242f,0.4372660f,{-0.0448128f,-0.0790693f,-0.0820605f}},
    {22.3416094f,0.9397370f,-1.9080540f,-0.9589514f,{0.1040042f,0.0208001f,-0.0364584f}},
    {21.5500919f,1.3572039f,-0.5835812f,-2.1537300f,{0.0586498f,-0.0605607f,-0.0016848f}},
    {21.6291257f,1.1768177f,0.2859387f,-2.2694374f,{0.0828158f,0.0802934f,0.1540724f}},
    {21.7016061f,2.1148346f,4.3188187f,-3.4074572f,{-0.0095245f,-0.2009343f,0.1170927f}}
}};
float valleyTurn=29.2292141f;
float valleySlow=0.1375039f;
#ifdef SHOAL_QA
bool recycleFlight=false;
#endif
void architecture(){
    const float t=take.t;
    view.day=.91f;
    view.forest=t>=5.81f;
    if(view.forest)canopyPulls();
    view.sunDir=norm({-.332f,1.f,.137f});
    view.bounce={.22f,.254f,.317f,.818f};
    view.sunRadius=.0067f;
    view.dust=.37f;
    constexpr int loops[]={42,73,96,120,147,172,194,217,238,259};
    for(int n=0;n<int(std::size(loops));++n)if(take.now==loops[n]*2)threadLoop(n,true);
    // Continue the measured exit from the roof along the same tangent,
    // before entering the canopy to the side of the main staircase.
    static constexpr Beat travel[]={
        {0,{-.932f,9.662f,-2.221f},73.66f,-29.66f,70,.85f},
        {5.8f,{.02f,11.31f,-3.11f},32.f,-29.5f,70,.75f},
        {7.5833f,{5.731f,22.367f,-13.18f},-28.16f,-37.72f,70,.36f},
        {8.f,{10.476f,26.687f,-15.27f},-40.986f,-37.813f,70,.32f},
        {8.66f,{20.147f,33.342f,-16.65f},-54.56f,-37.73f,70,.324f},
        {9.42f,{36.69f,39.347f,-15.251f},-65.636f,-35.15f,70,.317f},
        {10.05f,{51.3f,40.845f,-13.81f},-73.73f,-30.33f,70,.318f},
        {11.16f,{70.782f,35.484f,-9.843f},-85.74f,-13.41f,70,.329f},
        {17.01f,{71.61285f,46.8374f,-5.7f},-78.9764f,-15.17163f,70,.329f},
        {17.67f,{71.4f,25.17f,-9.747f},-86.31f,-4.393f,70,.367f},
        {18.336f,{75.41f,21.81f,-8.347f},-85.189f,-1.364f,70,.361f},
        {19.15f,{73.6f,19.981f,-7.774f},-54.051f,2.1f,70,.319f},
        {19.76f,{72.13f,19.31f,-11.399f},-58.07f,2.313f,70,.317f},
        {20.51f,{74.27f,17.22f,-13.42f},-90.6f,7.27f,70,.311f},
        {21.13f,{73.53f,17.26f,-14.97f},-124.71f,5.641f,70,.302f},
        {21.52f,{68.28f,17.34f,-15.66f},-107.32f,3.98f,70,.292f},
        {22.03f,{69.77f,17.541f,-14.25f},-100.28f,1.71f,70,.316f},
        {22.87f,{71.18f,18.86f,-12.66f},-80.1f,1.985f,70,.33f},
        {23.52f,{74.23f,19.33f,-11.91f},-64.72f,1.34f,70,.33f},
        {24.54f,{74.18f,17.9f,-13.1f},-66.48f,3.31f,70,.32f},
        {25.51f,{78.24f,18.55f,-18.589f},-84.27f,7.54f,70,.326f},
        {26.22f,{80.84f,19.11f,-21.71f},-94.4f,4.11f,70,.33f},
        {26.68f,{81.31f,18.67f,-16.65f},-107.4f,3.91f,70,.32f},
        {27.81f,{74.1f,16.84f,-5.01f},-88.49f,-3.6f,70,.321f},
        {28.91f,{66.97f,16.45f,7.3f},-100.69f,-18.48f,70,.333f},
        {30.2f,{49.98f,7.14f,21.03f},-138.84f,-45.9f,70,.36f},
        {31.93f,{44.9f,-6.84f,30.19f},-193.14f,-62.71f,70,.37f},
        {33.39f,{44.78f,-11.47f,34.39f},-228.4f,-51.04f,70,.411f},
        {34.77f,{43.88f,-16.21f,36.94f},-273.31f,-37.36f,70,.451f},
        {36.73f,{42.26f,-21.35f,38.75f},-301.3f,-20.7f,70,.523f},
        {38.42f,{42.34f,-19.58f,37.31f},-242.33f,-23.72f,70,.508f},
        {40.58f,{45.07f,-15.84f,33.49f},-168.8f,-31.31f,70,.449f},
        {42.14f,{44.37f,-16.32f,24.71f},-151.f,-23.53f,70,.438f},
        {43.31f,{46.48f,-12.47f,11.31f},-134.1f,-15.f,70,.56f},
        {44.57f,{51.57f,-7.42f,2.71f},-102.43f,13.16f,70,.377f},
        {46.43f,{57.07f,-.48f,1.08f},-94.36f,12.76f,70,.345f},
        {47.99f,{65.1f,12.53f,-4.69f},-88.4f,3.33f,70,.331f},
        {50.12f,{88.2f,31.43f,-10.52f},-80.61f,-16.3f,70,.333f},
        {51.51f,{94.07f,36.49f,-11.23f},-78.51f,-18.94f,70,.333f}
    };
    expose(Path::sample(travel,t));
    if(t<5.905f)view.exposure=.944f;
    if(t<4.92f)view.dust=.74f;
    if(view.forest){
        view.sunDir=norm(V{.044f,1.f,.35f}+V{-.562f,0,.206f}*Path::soft(6.7f,8.22f,t));
        view.bounce={.038f,.049f,.035f,.651f};
        view.exposure*=1.f+.77f*(1.f-Path::soft(6.39f,7.27f,t));
        view.dust=.78f+.45f*Path::soft(28,34,t)*(1-Path::soft(41,49,t));
    }
    // The operator tips the first building off its plinth, then releases
    // it with a strong forward tumble. Nine launches follow the measured
    // press times. Each hall is one 74,500 kg rigid assembly.
    if(take.now==1418){
        airborne=true;
        const Mesh* floor=&meshes[wild.flightFloor];
#ifdef SHOAL_QA
        if(recycleFlight)floor=nullptr;
#endif
        physics->reset(true,wild.flightTrunks,floor,2,Wilds::flightScale);
        take.bodies[0]=physics->create(Prop::Palace,{0,4.088f,0},rotateXYZ(0,0,0),{1,1,1},.5f);
        take.released=1;
    }
    if(take.now>=1418&&take.now<1488){
        float u=Path::soft(11.822f,12.41f,t);
        physics->drive(take.bodies[0],{-.075f-2.6555f*u,4.088f+1.63f*u,.365f*u},
                       rotateXYZ(.047f*u,.043f*sinf(u*3.1f),.269f*u));
    }
    if(take.now==1488){
        physics->release({});
        physics->toss(take.bodies[0],norm(V{.174f,1.f,.320f})*50.f,{2.031f,-.972f,4.719f});
    }
    constexpr int frames[]={1060,1145,1232,1292,1347,1441,1483,1589,1661};
    for(int k=0;k<int(std::size(frames));k++){
        if(take.now!=2*frames[k])continue;
        View nozzle=view;
        courtCameras.sample(nozzle,take);
        auto& control=throws[k];
        V eye=nozzle.eye*.5f;
        V aim=nozzle.forward;
        // The release direction can differ slightly from the centre ray
        // during a pan. All full-size halls leave the launcher at 50 m/s.
        V forward=Path::toward(57.29578f*atan2f(aim.x,aim.z)+control.pan,
                                57.29578f*asinf(aim.y)+control.tilt);
        V origin=eye+aim*control.range+V{0,control.lift,0};
        take.bodies[1+k]=physics->create(Prop::Palace,origin,rotateXYZ(0,0,0),{1,1,1},1.f,forward*50.f,control.spin);
        impact(origin,16.f,BoomSound);
        ++take.released;
    }
}
