// Place a moving subject at a fractional film coordinate. The requested
// ray is normalized in camera space first, preserving the vertical field.
void composeAt(V subject,float x,float y,float weight=1.f){
    V aim=norm(subject-view.eye);
    if(len(aim)<.99f)return;
    float f=tanf(view.fov*.00872664626f);
    V local=norm({(2*x-1)*f*1.7777778f,(1-2*y)*f,1.f});
    float slope=hypotf(local.y,local.z);
    float pitch=asinf(std::clamp(aim.y/slope,-.998f,.998f))-atan2f(local.y,local.z);
    float pan=atan2f(aim.x,aim.z)-atan2f(local.x,local.z*cosf(pitch)-local.y*sinf(pitch));
    V target={sinf(pan)*cosf(pitch),sinf(pitch),cosf(pan)*cosf(pitch)};
    view.forward=norm(view.forward+(target-view.forward)*weight);
}
// The quiet coast is an open reach of the beach. The large rocks and
// the small cobbles have dynamic bodies and leave distinct impressions.
void openStrand(){
    newRock(0,Prop::BlackBoulder,-2.047f,-1.136f,1.316f,.741f,.057f);
    newRock(1,Prop::Limestone,-.713f,1.31f,1.335f,-.328f,.075f);
    newRock(2,Prop::GraniteSlab,5.148f,2.214f,8.147f,.313f,.198f);
    newRock(3,Prop::BlackBoulder,-.948f,4.481f,3.51f,.583f,.187f);
    beach.cut(9.481f,3.234f,.841f,.717f,.518f,.169f);
    tray.track(newRock(4,Prop::LavaRock,9.481f,3.234f,4.214f,.226f,.034f),4.214f);
    newRock(5,Prop::GraniteSlab,-7.986f,2.411f,1.414f,.637f,.076f);
    newRock(6,Prop::Limestone,9.186f,-3.645f,1.496f,.671f,.036f);
    newRock(7,Prop::BlackBoulder,2.937f,10.751f,5.27f,.85f,.08f);
    newRock(8,Prop::WornStone,1.47f,3.29f,1.86f,-.56f,.03f);
    newRock(9,Prop::FallenStone,-3.646f,3.248f,1.44f,-.42f,.072f);
    newRock(10,Prop::Limestone,8.71f,-1.218f,1.883f,.763f,.046f);
    newRock(11,Prop::BlackBoulder,10.341f,-4.75f,1.518f,.786f,.058f);
    for(int i=0;i<8;i++){
        float x=-11.66f+.517f*cosf(.417f*i)+.155f*i;
        float z=1.99f+1.723f*sinf(i*2.119f);
        physics->create(Prop::WornStone,table(x,z,.243f),rotateXYZ(.087f*i,1.57f*i,.617f*i),
                        {.813f,.796f,.821f},.571f+.389f*(i%4));
    }
}
void morningLight(){
    view.sunDir=Path::toward(-50.67f,3.811f);
    view.sunRadius=.0127f;
    view.skyGain={1.074f,1.062f,1.013f};
    view.solarGain={1.66f,1.026f,.741f};
    view.bloom=1.212f;
    view.bounce={.046f,.024f,.012f,.581f};
}
void dawnFront(){
    float t=take.t;
    morningLight();
    static constexpr Beat walk[]={
        {0,{.417f,1.551f,-1.73f},-36.f,-15.86f,59.86f,.743f},
        {4.913f,{.417f,1.551f,-1.73f},-36.f,-15.86f,59.86f,.743f},
        {5.769f,{.318f,1.646f,-1.873f},-41.042f,-23.17f,59.86f,.724f},
        {6.647f,{.287f,1.734f,-1.942f},-46.961f,-48.469f,59.86f,.722f},
        {9.13f,{.291f,1.729f,-1.944f},-46.841f,-48.324f,59.86f,.726f},
        {11.186f,{.285f,1.728f,-1.949f},-45.631f,-51.238f,59.86f,.724f},
        {13.446f,{.281f,1.724f,-1.951f},-45.436f,-51.83f,59.86f,.721f},
        {16.245f,{.276f,1.718f,-1.964f},-45.39f,-52.014f,59.86f,.723f},
        {19.351f,{.28f,1.723f,-1.958f},-45.419f,-52.127f,59.86f,.723f},
        {22.097f,{.28f,1.723f,-1.958f},-45.235f,-52.141f,59.86f,.723f}
    };
    expose(Path::sample(walk,t));
    sampleSand(9.171f,10.274f,-.492f,-1.214f,.139f,.084f,{-.415f,.691f,-1.213f},{.075f,.114f,.065f});
    sampleSand(10.876f,13.418f,-.568f,-1.177f,.181f,.129f,{-.686f,.823f,-1.184f},{-.135f,.32f,.026f});
    sampleSand(16.24f,18.483f,-.654f,-1.046f,.15f,.139f,{-.61f,.765f,-1.113f},{-.198f,.019f,.031f});
    sampleSand(18.741f,21.746f,-.649f,-1.396f,.172f,.143f,{-.594f,.818f,-1.328f},{.136f,.04f,-.13f});
}
void turnOver(){
    const float t=take.t;
    auto& p=*physics;
    morningLight();
    if(take.now==2652)take.mark=actor(0,{-2.041f,.352f,-1.11f});
    V q=take.mark;
    float pan=Path::soft(28.3f,31.12f,t);
    V forward=Path::toward(-141.617f+44.32f*pan,-64.372f+9.117f*pan);
    V eye=q-forward*(1.638f+.176f*pan);
    eye=eye+V{-.181f*pan,.007f,.006f};
    aimAt(eye,q+V{.113f*pan,-.027f,.186f*pan},58,.723f);
    if(take.at(22.84f))take.dragFrom=actor(0,q);
    if(take.between(22.84f,26.61f)){
        float push=Path::soft(22.84f,24.27f,t),dig=Path::soft(23.291f,25.79f,t);
        V spot=q+V{.255f,.0f,-.117f}*(push-dig*.75f);
        if(take.now%12==0&&t<25.46f)beach.cut(spot.x,spot.z,.273f,.29f,.42f,.098f+.077f*push,.51f);
        spot.y=beach.ground(spot.x,spot.z)+.152f;
        p.drive(take.bodies[0],take.dragFrom+(spot-take.dragFrom)*push,rotateXYZ(.35f,.671f+1.36f*push,1.97f*dig));
    }
    if(take.at(26.61f))p.release({.031f,-.117f,.009f});
    prints(q+V{.317f,0,.427f},q+V{.827f,0,.652f},28.679f,.551f,3);
}
void castSeaward(){
    auto& p=*physics;float t=take.t;
    morningLight();
    static constexpr Beat rig[]={
        {31.18f,{.636f,1.751f,-1.712f},-86.438f,-15.26f,60,.736f},
        {32.24f,{.374f,1.693f,-.611f},-62.865f,-40.347f,60,.738f},
        {33.162f,{.371f,1.551f,.418f},-55.912f,-54.279f,60,.748f},
        {34.483f,{.619f,1.608f,.082f},-59.173f,-34.938f,60,.72f},
        {35.441f,{.91f,1.393f,-.054f},-24.788f,-13.674f,60,.687f},
        {36.33f,{1.027f,1.343f,.097f},-4.618f,.819f,60,.702f},
        {37.846f,{1.067f,1.375f,.287f},-4.738f,-9.984f,60,.722f},
        {39.228f,{.883f,1.605f,.36f},-27.442f,-20.71f,60,.711f},
        {40.894f,{.319f,1.761f,.341f},-43.188f,-32.748f,60,.722f},
        {42.917f,{-.316f,1.761f,.566f},-58.143f,-44.647f,60,.749f},
        {44.833f,{-.647f,1.783f,.628f},-61.913f,-47.128f,60,.76f},
        {45.716f,{-.816f,1.761f,.817f},-48.73f,-41.44f,60,.742f},
        {46.891f,{-1.072f,1.661f,1.118f},-28.332f,-59.61f,60,.746f},
        {48.609f,{-1.316f,1.614f,1.861f},-20.67f,-56.319f,60,.748f}
    };
    expose(Path::sample(rig,t));
    if(take.at(32.911f))take.dragFrom=actor(1,{-.7f,.17f,1.06f});
    if(take.between(32.911f,36.728f)){
        float u=Path::soft(32.911f,34.239f,t);
        V point=localToCamera(.146f-.107f*Path::soft(34,36,t),.12f,1.79f);
        p.drive(take.bodies[1],take.dragFrom+(point-take.dragFrom)*u,
                rotateXYZ(.311f*t,.613f*t,.311f));
    }
    if(take.at(36.728f)){
        p.release({});p.toss(take.bodies[1],norm(view.forward+V{0,.17f,0})*9.144f,{.587f,2.47f,1.71f});
    }
    if(take.at(38.795f)){
        newRock(1,Prop::Limestone,-1.047f,1.403f,1.254f,.61f,.035f);
        newRock(9,Prop::Oblong,-1.595f,1.043f,1.812f,.123f,.083f);
        newRock(10,Prop::GraniteSlab,-1.721f,1.744f,1.384f,.854f,.081f);
    }
    if(take.at(40.863f))take.dragFrom=actor(1,{-.972f,.07f,1.39f});
    if(take.between(40.863f,47.493f)){
        float u=Path::soft(40.863f,43.941f,t);
        V path={-1.602f,.127f,1.543f};
        path.y=beach.ground(path.x,path.z)+.147f;
        path=path+(V{-1.722f,.283f,2.65f}-path)*Path::soft(45.135f,47.337f,t);
        p.lead(take.bodies[1],take.dragFrom+(path-take.dragFrom)*u+V{0,.173f*sinf(3.141592f*u),0});
    }
    if(take.at(47.493f))p.release({.158f,.668f,1.35f});
}
// Walk around the tilted slab, press a stone into the damp shelf, then
// lift some of the compacted sand. All the previous marks remain in place.
void lowSunWalk(){
    float t=take.t;
    auto& p=*physics;
    morningLight();
    static constexpr Beat track[]={
        {48.6167f,{8.623f,2.018f,-4.556f},136.931f,-18.427f,59,.705f},
        {49.583f,{8.357f,2.02f,-4.508f},152.163f,-22.466f,59,.709f},
        {50.162f,{7.894f,2.011f,-3.992f},73.662f,-19.675f,59,.715f},
        {51.178f,{6.933f,1.871f,-.539f},-39.127f,-15.001f,59,.703f},
        {52.302f,{7.661f,1.838f,-.51f},-65.313f,-17.438f,59,.723f},
        {52.81f,{7.627f,1.922f,-1.562f},-81.569f,-23.32f,59,.71f},
        {54.24f,{7.886f,2.024f,-1.761f},-111.41f,-24.138f,59,.697f},
        {55.912f,{8.017f,2.016f,-2.208f},-43.12f,-34.17f,59,.689f},
        {57.882f,{8.016f,1.974f,-2.351f},-38.619f,-35.23f,59,.692f},
        {59.196f,{8.111f,1.957f,-2.487f},-37.48f,-47.542f,59,.716f},
        {61.38f,{8.122f,1.939f,-2.511f},-27.142f,-50.107f,59,.721f},
        {63.686f,{8.196f,1.92f,-2.581f},-26.848f,-49.67f,59,.724f},
        {66.334f,{8.274f,1.969f,-2.51f},-26.681f,-45.14f,59,.731f},
        {67.576f,{8.393f,1.991f,-2.233f},-55.92f,-25.209f,59,.709f},
        {68.965f,{8.957f,2.064f,-2.603f},-50.24f,-51.136f,59,.724f},
        {70.563f,{9.131f,2.113f,-2.971f},-49.149f,-63.744f,59,.734f},
        {72.873f,{9.313f,2.113f,-3.576f},-22.151f,-62.663f,59,.718f},
        {74.393f,{9.417f,2.144f,-3.613f},-21.938f,-63.103f,59,.72f},
        {75.61f,{9.449f,2.193f,-3.564f},-54.181f,-58.63f,59,.737f},
        {77.481f,{9.761f,2.175f,-3.21f},-28.739f,-53.471f,59,.723f},
        {79.432f,{9.727f,2.175f,-3.207f},-26.57f,-55.76f,59,.711f},
        {81.58f,{9.934f,2.041f,-2.96f},-56.18f,-60.12f,59,.701f},
        {83.623f,{9.625f,2.003f,-2.623f},-61.811f,-63.669f,59,.713f},
        {85.571f,{9.724f,1.979f,-2.431f},-79.672f,-63.994f,59,.702f},
        {87.18f,{9.544f,1.983f,-2.915f},-38.711f,-63.127f,59,.706f},
        {89.441f,{9.218f,1.958f,-3.273f},-15.911f,-59.143f,59,.736f},
        {91.582f,{9.379f,1.83f,-3.02f},-32.846f,-43.629f,59,.75f},
        {92.569f,{9.297f,1.79f,-2.866f},-34.956f,-40.58f,59,.748f}
    };
    expose(Path::sample(track,t));
    if(take.now==5834)take.dragFrom=actor(11,{10.34f,.817f,-4.75f});
    if(take.between(48.6167f,56.224f)){
        float u=Path::soft(48.617f,49.348f,t);
        float at=Path::soft(53.621f,56.02f,t);
        V h=localToCamera(.16f+.031f*sinf(t),-.04f,1.583f);
        h=h+(table(7.43f,-1.588f,.179f)-h)*at;
        p.drive(take.bodies[11],take.dragFrom+(h-take.dragFrom)*u,
                rotateXYZ(t*.387f,t*.613f,.08f+.16f*sinf(.823f*t)));
    }
    if(take.at(56.224f))p.release({.04f,-.044f,.017f});
    if(take.at(58.466f))take.dragFrom=actor(11,{7.431f,.629f,-1.588f});
    if(take.between(58.466f,67.011f)){
        float u=Path::soft(58.466f,59.789f,t);
        float x=7.653f+.279f*sinf(t*1.854f),z=-1.426f+.241f*cosf(.863f*t);
        float h=0;
        for(float beat:{59.51f,61.63f,63.817f,65.946f}){
            float j=Path::soft(beat-.416f,beat,t)*(1-Path::soft(beat,beat+.417f,t));
            h+=j;
            if(take.at(beat)){
                V point=actor(11,{x,0,z});
                beach.cut(point.x,point.z,.316f,.276f,.816f,.123f,.467f);
            }
        }
        V q=table(x,z,.247f-.189f*h);
        p.drive(take.bodies[11],take.dragFrom+(q-take.dragFrom)*u,rotateXYZ(.34f,t,.872f*sinf(t)));
        V subject=actor(11,q);
        float aim=.692f*u*(1.f-Path::soft(65.81f,67.01f,t));
        view.forward=norm(view.forward+(norm(subject-view.eye)-view.forward)*aim);
    }
    if(take.at(67.011f))p.release({.1f,-.031f,-.018f});
    prints({8.337f,0,-1.81f},{9.321f,0,-3.927f},68.471f,.532f,6);
    for(int j=0;j<4;j++){
        float beat=71.814f+.712f*j,x=9.049f+.144f*j,z=-2.867f+.031f*j;
        sampleSand(beat,beat+.472f,x,z,.098f,.073f,table(x-.164f,z+.036f,.34f),{.241f,.049f,.073f});
    }
    if(take.at(75.31f))take.dragFrom=actor(6,{9.186f,.722f,-3.645f});
    if(take.between(75.31f,92.57f)){
        float u=Path::soft(75.31f,76.94f,t);
        float x=9.052f-.141f*cosf(t*1.071f);
        float z=-2.684f+.31f*Path::soft(78.17f,88.194f,t)+.082f*cosf(t*2.66f);
        float crest=0;
        for(float beat:{78.62f,81.29f,84.19f,86.697f,88.96f}){
            crest+=Path::soft(beat-.581f,beat,t)*(1.f-Path::soft(beat,beat+.652f,t));
            if(take.at(beat))beach.cut(x,z,.288f,.201f,-.16f+.46f*cosf(t),.133f,.281f);
        }
        V q=table(x,z,.296f-.227f*crest);
        q=q+(localToCamera(.114f,.041f,1.03f)-q)*Path::soft(90.371f,92.581f,t);
        p.drive(take.bodies[6],take.dragFrom+(q-take.dragFrom)*u,
                    rotateXYZ(.243f+1.184f*crest,.711f+.473f*sinf(t),.971f*cosf(1.47f*t)));
        view.forward=norm(view.forward+(norm(q-view.eye)-view.forward)*(.863f*u));
        float turning=Path::soft(73.81f,76.314f,t)*(1-Path::soft(90.12f,92.56f,t));
        view.sunDir=Path::toward(-50.67f-16.7f*turning,4.49f+.637f*turning);
    }
}
void rockToRock(){
    float t=take.t;
    auto& p=*physics;
    morningLight();
    V a=actor(2,{5.15f,.84f,.47f});
    V b=actor(4,{6.982f,.27f,3.416f});
    if(take.now<2*6190){
        float drift=Path::soft(92.58f,97.216f,t);
        float release=Path::soft(96.861f,98.71f,t);
        V target=a+V{.326f,.36f,-.084f};
        view.skyGain={1.24f,1.104f,.992f};view.solarGain={1.692f,1.128f,.845f};
        V eye=target+V{.738f+.316f*drift,1.698f,-1.271f+.264f*drift};
        V away={5.417f,1.472f,-1.285f};
        eye=eye+(away-eye)*release;
        V turn=norm(target-eye);
        float sun=Path::soft(97.984f,99.27f,t)*(1-Path::soft(99.844f,101.518f,t));
        V seaward=Path::toward(-23.f-12.31f*sun,-25.1f+17.71f*sun);
        turn=norm(turn+(seaward-turn)*release);
        aimAt(eye,eye+turn,59,.73f);
        if(take.between(92.575f,97.539f)){
            float hit=0;
            for(float q:{93.683f,94.83f,95.754f,96.671f}){
                hit+=Path::soft(q-.25f,q,t)*(1.f-Path::soft(q,q+.25f,t));
            }
            V point=target+V{.617f,.728f-.347f*hit,.092f-.162f*drift};
            p.drive(take.bodies[6],point,rotateXYZ(.458f,1.13f-.673f*drift,.691f*hit));
        }
        if(take.at(97.539f))p.release({.288f,.73f,3.222f});
        if(take.at(101.84f))take.dragFrom=actor(1,{-.91f,.013f,3.148f});
        return;
    }
    if(take.now<2*6492){
        float u=Path::soft(103.21f,106.691f,t);
        V camera=b+V{1.23f-.411f*u,1.463f-.426f*u,.573f};
        aimAt(camera,b+V{.071f,.238f,.033f},61,.716f);
        view.sunDir=Path::toward(-63.416f,7.18f);
        sampleSand(103.22f,104.327f,b.x+.884f,b.z-.517f,.112f,.135f,b+V{.068f,.681f,.028f},{.021f,-.713f,.046f});
        sampleSand(104.631f,106.212f,b.x+.931f,b.z-.643f,.099f,.095f,b+V{.162f,.571f,.237f},{.071f,-.412f,-.184f});
        return;
    }
    V peg=actor(11,{7.43f,.48f,-1.52f});
    if(take.now<2*7046){
        static constexpr Beat way[]={
            {108.2f,{8.273f,1.773f,1.028f},-62.351f,-26.44f,60,.736f},
            {109.43f,{8.969f,1.802f,.517f},-76.15f,-22.73f,60,.716f},
            {111.47f,{10.483f,1.88f,.133f},-55.818f,-42.638f,60,.732f},
            {113.69f,{10.912f,2.008f,-.533f},-56.37f,-44.71f,60,.732f},
            {116.823f,{10.522f,1.927f,-1.124f},-87.414f,-45.123f,60,.721f},
            {117.428f,{10.517f,1.923f,-1.126f},-87.437f,-45.131f,60,.719f}
        };
        expose(Path::sample(way,t));
        sampleSand(111.073f,112.161f,9.693f,.476f,.151f,.132f,{9.576f,.874f,.296f},{.031f,-.194f,.027f});
        sampleSand(113.464f,114.497f,9.818f,.39f,.112f,.097f,{9.828f,.994f,.158f},{-.284f,-.481f,.293f});
        sampleSand(115.037f,116.849f,9.619f,.422f,.121f,.137f,{9.411f,.717f,.098f},{-.734f,.12f,.023f});
    }else if(take.now<2*7801){
        float r=Path::soft(117.43f,121.836f,t);
        V camera={7.971f+.341f*r,1.968f,-2.337f-.27f*r};
        V q=peg+V{-.112f,0,.24f};
        aimAt(camera,q,59,.696f);
        for(int i=0;i<5;i++){
            float hit=118.572f+i*2.166f;
            V spot=peg+V{-.347f+.096f*i,0,.391f-.043f*i};
            sampleSand(hit,hit+1.183f,spot.x,spot.z,.098f,.119f,peg+V{0,.424f,.063f},{.133f,-.341f,.081f});
        }
    }else{
        float u=Path::soft(130.02f,133.78f,t);
        V eye={7.883f+.482f*u,1.891f,-1.323f-.46f*u};
        aimAt(eye,{7.175f,.182f,.087f},59,.713f);
    }
}
void weightAndWater(){
    auto& p=*physics;float t=take.t;
    morningLight();
    if(take.now<2*9880){
        static constexpr Beat walk[]={
            {133.783f,{.169f,1.343f,1.968f},-12.341f,-13.921f,59,.709f},
            {134.49f,{.132f,1.333f,1.994f},-11.923f,-21.617f,59,.712f},
            {136.317f,{.111f,1.318f,2.09f},-11.33f,-6.223f,59,.707f},
            {138.974f,{.113f,1.313f,2.123f},-11.716f,1.227f,59,.693f},
            {141.632f,{.061f,1.351f,2.17f},-14.447f,10.227f,59,.697f},
            {142.718f,{.07f,1.371f,2.014f},-18.118f,-1.597f,59,.711f},
            {144.33f,{.412f,1.562f,1.427f},-29.366f,-7.72f,59,.718f},
            {145.021f,{1.71f,1.71f,-.529f},57.134f,-16.31f,59,.707f},
            {146.794f,{8.953f,1.768f,-2.761f},-58.93f,-13.118f,59,.726f},
            {149.295f,{8.942f,1.818f,-2.72f},-49.631f,-16.11f,59,.728f},
            {151.57f,{8.613f,1.846f,-2.439f},-53.349f,-17.636f,59,.719f},
            {154.097f,{8.409f,1.938f,-2.6f},-57.257f,-17.341f,59,.704f},
            {156.546f,{8.108f,2.001f,-2.463f},-64.815f,-14.921f,59,.713f},
            {159.076f,{7.771f,1.879f,-2.249f},-61.528f,-15.217f,59,.732f},
            {161.421f,{6.812f,1.86f,-1.544f},-45.785f,-47.163f,59,.744f},
            {163.627f,{5.046f,1.847f,-1.839f},-19.316f,-43.319f,59,.716f},
            {164.652f,{5.027f,1.836f,-1.913f},-19.667f,-41.429f,59,.71f}
        };
        expose(Path::sample(walk,t));
        if(take.now==16054)take.dragFrom=actor(3,{-.95f,.081f,4.117f});
        if(take.between(133.79f,142.27f)){
            float u=Path::soft(134.173f,136.392f,t);
            float fly=Path::soft(139.783f,142.22f,t);
            V q=localToCamera(.593f-.543f*fly,.049f+.055f*fly,1.872f+.018f*fly);
            p.drive(take.bodies[3],take.dragFrom+(q-take.dragFrom)*u,
                rotateXYZ(-.173f+1.111f*fly,.31f+.692f*sinf(t),.163f+.1f*t));
        }
        if(take.at(142.27f)){
            p.release({});
            p.toss(take.bodies[3],norm(view.forward+V{0,.313f,0})*11.863f,{1.628f,1.875f,.871f});
        }
        if(take.at(149.008f)){
            take.mark=actor(2,{5.148f,.917f,.467f});
            beach.cut(take.mark.x,take.mark.z,1.638f,1.051f,.278f,.441f,.814f);
        }
        if(take.at(149.466f))take.dragFrom=actor(2,take.mark);
        if(take.between(149.466f,156.344f)){
            float u=Path::soft(149.466f,152.038f,t);
            float out=Path::soft(153.487f,156.324f,t);
            V q=take.dragFrom+V{.057f,1.717f,.571f};
            q=q+(V{5.768f,4.138f,6.874f}-q)*out;
            p.drive(take.bodies[2],take.dragFrom+(q-take.dragFrom)*u,rotateXYZ(.129f-.176f*out,.278f+.281f*out,-.016f));
            // As the seaward lip opens the shallow water can drain back
            // and then refill the hollow on the next incoming swell.
            if(take.now%12==0&&t<152.714f){
                float a=Path::soft(149.8f,152.63f,t);
                beach.cut(take.mark.x+.41f*a,take.mark.z+.874f+1.318f*a,
                          .561f+.344f*a,.493f,.278f,.226f,.375f);
            }
        }
        if(take.at(156.344f))p.release({-.266f,-1.41f,1.141f});
        if(t>145.31f){
            float preview=Path::soft(145.31f,146.75f,t);
            float approachStone=Path::soft(147.836f,150.879f,t);
            float lift=Path::soft(149.37f,151.662f,t);
            float follow=preview*(1.f-Path::soft(154.03f,155.879f,t));
            float depart=Path::soft(151.791f,153.031f,t)*(1.f-Path::soft(153.038f,154.84f,t));
            V rock=actor(2,{5.161f,.569f,2.214f});
            V plinth=t>149.013f?take.mark:rock;
            V from=plinth+V{4.669f-.988f*approachStone,1.31f,-2.811f+.489f*approachStone};
            view.eye=view.eye+(from-view.eye)*(preview*(1.f-Path::soft(156.891f,161.535f,t)));
            composeAt(rock,.532f+.282f*lift,.519f-.229f*lift,follow*(1.f-.789f*depart));
            float pool=Path::soft(154.773f,156.377f,t);
            float dive=Path::soft(159.267f,162.111f,t);
            V q=plinth;
            q.y=beach.ground(q.x,q.z)+.317f;
            V close=q+V{1.586f,1.731f,-1.16f};
            view.eye=view.eye+(close-view.eye)*dive;
            composeAt(q,.356f+.194f*dive,.741f-.236f*dive,pool);
            float beam=Path::soft(145.15f,146.27f,t)*(1.f-Path::soft(149.91f,151.38f,t));
            view.sunDir=Path::toward(-41.23f+32.715f*beam,4.84f+.94f*beam);
        }
        return;
    }
    if(take.now==19760)take.dragFrom=actor(2,{5.63f,.343f,7.77f});
    if(take.between(164.662f,173.62f)){
        float u=Path::soft(164.667f,169.7f,t);
        float release=Path::soft(169.1f,172.64f,t);
        V mound={8.149f,1.224f,-6.183f};
        mound.y=beach.ground(mound.x,mound.z)+.573f;
        V q=take.dragFrom+(mound-take.dragFrom)*u+V{0,2.184f*sinf(u*3.141592f),0};
        p.drive(take.bodies[2],q,rotateXYZ(.075f,.643f-.383f*release,-.085f));
    }
    if(take.at(173.62f))p.release({-.041f,-.014f,.034f});
    if(take.now<2*10623){
        V q=actor(2,{8.14f,1.41f,-6.18f});
        V camera=q+V{-1.424f,.327f,2.616f};
        float retreat=Path::soft(165.29f,168.787f,t);
        camera=camera+V{-1.642f,.448f,2.714f}*retreat;
        camera=camera+(q+V{-.521f,1.617f,2.312f}-camera)*Path::soft(169.43f,173.673f,t);
        camera=camera+(q+V{1.37f,1.131f,1.572f}-camera)*Path::soft(174.11f,177.05f,t);
        aimAt(camera,q+V{.127f,.112f,0},61,.732f);
        if(take.at(175.743f)){
            newRock(1,Prop::GraniteSlab,-3.427f,1.462f,6.573f,.194f,.181f);
            newRock(10,Prop::Limestone,-1.182f,.552f,1.918f,1.139f,.074f);
        }
        return;
    }
    V base=actor(1,{-3.417f,.512f,1.466f});
    if(take.now==21246)take.dragFrom=actor(10,{-1.183f,.236f,.55f});
    if(take.between(177.049f,186.351f)){
        float u=Path::soft(177.051f,178.898f,t);
        float high=Path::soft(178.15f,181.663f,t);
        float down=Path::soft(181.711f,186.24f,t);
        V q=take.dragFrom+V{-.148f,.88f+.31f*high,.566f};
        q=q+(base+V{.27f,.966f,-.019f}-q)*down;
        p.drive(take.bodies[10],take.dragFrom+(q-take.dragFrom)*u,rotateXYZ(.81f*u,1.418f,.537f*u));
    }
    if(take.at(186.351f))p.release({-.04f,-.07f,.033f});
    V stone=actor(10,base+V{.2f,.619f,0});
    float place=Path::soft(178.15f,182.74f,t);
    V camera=base+V{1.202f,1.664f,-1.556f};
    V point=base+V{.21f,.31f,-.078f};
    camera=camera+(stone+V{-.167f,.121f,-1.179f}-camera)*place;
    point=point+(stone+V{-.217f,.014f,0}-point)*place;
    float toWater=Path::soft(182.47f,184.84f,t);
    camera=camera+(base+V{1.611f,1.028f,-1.436f}-camera)*toWater;
    point=point+(base+V{.641f,-.061f,2.42f}-point)*toWater;
    float back=Path::soft(185.443f,186.531f,t);
    camera=camera+(base+V{1.131f,1.731f,-.72f}-camera)*back;
    point=point+(stone+V{-.296f,-.173f,.017f}-point)*back;
    float side=Path::soft(187.311f,189.5f,t)*(1.f-Path::soft(189.993f,191.41f,t));
    camera=camera+V{-.54f,.118f,.361f}*side;
    aimAt(camera,point,59,.719f);
    view.sunDir=Path::toward(18.14f+23.17f*side,7.96f);
}
