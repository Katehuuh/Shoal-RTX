// Lift a hand-sized sample, then let it return to the bed under gravity.
// The same collect, spring and release calls handle Shift+Z during play.
void sampleSand(float start,float end,float x,float z,float radius,float depth,V goal,V throwSpeed={}){
    int a=int(start*120.f+.5f),b=int(end*120.f+.5f);
    if(take.now<a||take.now>b)return;
    if(take.now==a){
        V pos=table(x,z,.109f);
        if(collect(pos,radius,depth)!=-1){
            take.dragFrom=pos;physics->body(scoopId,take.dragFrom);
        }
    }
    if(take.now==b){releaseClod(throwSpeed);return;}
    if(scoopId==-1)return;
    float u=Path::soft(a,a+.59f*(b-a),take.now);
    V at=take.dragFrom+(goal-take.dragFrom)*u;
    at.y+=.214f*sinf(u*3.14159265f);
    physics->lead(scoopId,at);
}
void shorelineArrival(){
    auto& p=*physics;
    float t=take.t;
    view.sunDir=Path::toward(-46.17f,17.146f);
    view.sunRadius=.012f;
    view.skyGain={.886f,.987f,1.138f};view.solarGain={1.006f,.974f,.956f};
    view.bloom=1.09f;
    static constexpr Beat cameraTrack[]={
        {0,{.129f,1.777f,-1.933f},-3.1f,-25.34f,57,.504f},
        {2.89f,{.127f,1.772f,-1.932f},-3.18f,-25.36f,57,.504f},
        {3.68f,{-.11f,1.793f,-2.16f},-7.91f,-32.31f,57,.516f},
        {4.65f,{-.445f,1.686f,-2.571f},-26.14f,-35.77f,57,.516f},
        {5.328f,{-.673f,1.593f,-2.87f},-52.677f,-17.16f,57,.498f},
        {6.23f,{-.716f,1.577f,-2.962f},-63.28f,-12.067f,57,.493f},
        {7.09f,{-.316f,1.633f,-2.516f},-34.6f,-34.59f,57,.518f},
        {7.886f,{.112f,1.76f,-1.92f},-5.351f,-25.651f,57,.517f},
        {8.917f,{-.411f,1.882f,-1.478f},19.9f,-57.79f,57,.58f},
        {9.481f,{-1.142f,1.947f,-.932f},28.44f,-63.813f,57,.571f},
        {10.57f,{-1.826f,1.928f,-.314f},-33.12f,-74.172f,57,.55f},
        {11.44f,{-2.153f,1.917f,-.272f},-124.163f,-62.417f,57,.531f},
        {12.115f,{-2.21f,1.892f,-.27f},-144.24f,-62.711f,57,.527f},
        {13.263f,{-2.231f,1.805f,-.296f},-145.6f,-66.651f,57,.54f},
        {13.554f,{-2.21f,1.793f,-.288f},-108.27f,-47.673f,57,.557f},
        {13.907f,{-2.187f,1.706f,-.362f},-37.84f,-22.01f,57,.556f},
        {14.36f,{-2.204f,1.677f,-.413f},-22.72f,-23.32f,57,.549f},
        {15.116f,{-2.247f,1.663f,-.492f},-62.21f,-13.781f,57,.51f},
        {16.439f,{-2.879f,1.594f,-.276f},-41.76f,-32.119f,57,.521f},
        {17.541f,{-3.184f,1.89f,.281f},-52.79f,-59.871f,57,.555f},
        {18.169f,{-3.066f,1.76f,.213f},-4.631f,-38.213f,57,.547f},
        {19.437f,{-3.211f,1.772f,-.192f},-32.23f,-15.268f,57,.52f},
        {20.347f,{-2.247f,1.787f,-.761f},-39.64f,-52.87f,58,.539f},
        {21.18f,{-2.116f,1.833f,-.798f},-25.f,-57.914f,58,.541f},
        {22.65f,{-1.972f,1.837f,-.837f},-17.26f,-58.162f,58,.552f},
        {23.95f,{-1.66f,1.788f,-.962f},-19.471f,-53.16f,58,.545f},
        {24.526f,{-1.67f,1.763f,-.691f},-29.111f,-66.86f,57,.529f},
        {25.535f,{-1.773f,1.782f,-.411f},-39.124f,-74.134f,57,.523f},
        {26.671f,{-1.944f,1.761f,-.436f},-34.74f,-69.15f,57,.552f},
        {27.319f,{-1.802f,1.761f,-.534f},-31.699f,-72.219f,57,.561f},
        {28.326f,{-1.783f,1.742f,-.545f},-26.72f,-72.219f,57,.551f},
        {29.65f,{-1.763f,1.741f,-.525f},-24.443f,-75.217f,57,.535f},
        {31.121f,{-1.682f,1.782f,-.404f},-25.893f,-73.781f,57,.534f},
        {31.97f,{-1.606f,1.783f,-.497f},-16.351f,-72.291f,57,.536f},
        {32.952f,{-1.337f,1.787f,-.757f},-8.337f,-78.192f,57,.549f},
        {34.357f,{-1.371f,1.786f,-.751f},-9.041f,-77.39f,57,.541f},
        {34.774f,{-1.43f,1.717f,-.471f},-15.56f,-35.4f,57,.513f},
        {35.845f,{-1.681f,1.67f,1.42f},7.98f,-36.92f,57,.537f},
        {36.76f,{-1.177f,1.543f,2.117f},11.11f,-51.17f,57,.531f},
        {37.52f,{-.933f,1.377f,2.453f},9.216f,-46.013f,57,.508f},
        {38.729f,{-1.294f,1.488f,2.644f},-29.55f,-49.f,57,.536f},
        {39.173f,{-1.365f,1.541f,2.377f},-32.f,-39.81f,57,.528f},
        {40.54f,{-1.61f,1.661f,.61f},-51.2f,-41.131f,57,.532f},
        {41.86f,{-1.512f,1.761f,-.041f},6.147f,-75.74f,57,.52f},
        {42.61f,{-1.613f,1.667f,.072f},-16.557f,-40.65f,57,.539f},
        {43.951f,{-1.779f,1.742f,.641f},-21.43f,-16.2f,57,.53f},
        {44.426f,{-1.894f,1.73f,.629f},-43.443f,-17.44f,57,.52f},
        {45.044f,{-2.181f,1.803f,.191f},-159.39f,-44.539f,57,.528f},
        {45.441f,{-2.31f,1.762f,.081f},-141.418f,-49.83f,57,.517f},
        {46.047f,{-2.291f,1.722f,.137f},-51.297f,-22.667f,57,.521f},
        {46.557f,{-2.166f,1.669f,.243f},-46.47f,5.947f,57,.456f},
        {47.476f,{-2.123f,1.688f,.339f},-10.631f,-12.679f,57,.472f},
        {48.221f,{-2.057f,1.589f,.876f},-12.31f,-17.943f,57,.503f},
        {49.542f,{-1.611f,1.494f,2.144f},-22.114f,-38.741f,57,.476f},
        {51.316f,{-.802f,1.521f,3.349f},-14.51f,-65.189f,57,.496f},
        {52.452f,{-.553f,1.51f,3.616f},7.311f,-74.315f,57,.493f},
        {53.996f,{-.28f,1.468f,4.173f},39.96f,-22.712f,58,.491f},
        {55.531f,{.184f,1.159f,5.174f},101.17f,-13.64f,58,.46f},
        {56.261f,{.374f,1.043f,5.941f},45.53f,-17.671f,58,.492f},
        {57.373f,{.541f,.768f,7.268f},-.84f,-30.324f,58,.496f},
        {58.46f,{.563f,.402f,8.483f},-32.181f,-8.51f,58,.49f},
        {59.332f,{.63f,.136f,9.791f},-27.41f,-10.65f,58,.488f},
        {59.854f,{.691f,-.347f,10.52f},-26.34f,-11.617f,63,.74f},
        {60.397f,{.674f,-.666f,10.933f},-4.38f,-1.63f,64,.76f},
        {61.849f,{.611f,-.637f,10.523f},108.716f,.116f,64,.745f},
        {62.74f,{.491f,-.212f,10.177f},112.373f,1.35f,64,.752f},
        {63.173f,{.532f,.159f,9.642f},110.33f,-4.24f,61,.499f},
        {64.401f,{.519f,.417f,8.989f},121.512f,-6.23f,60,.496f},
        {65.781f,{.797f,.602f,6.634f},157.784f,-14.387f,60,.519f},
        {67.447f,{.343f,.836f,3.571f},196.233f,-19.816f,60,.529f},
        {68.782f,{-.057f,1.716f,.264f},218.74f,-32.56f,60,.526f}
    };
    float clear=Path::soft(56.48f,58.17f,t)*(1.f-Path::soft(65.677f,68.542f,t));
    swim(Path::sample(cameraTrack,t),clear);
    // Keep the first impression above the run-up line and carry the
    // stone toward the shadow cast by the large split boulder.
    view.eye.z-=1.18f*Path::soft(8.49f,11.38f,t)*(1.f-Path::soft(33.91f,35.86f,t));
    view.eye.x-=.175f*Path::soft(20.1f,21.64f,t)*(1.f-Path::soft(31.421f,32.823f,t));
    float pickup=Path::soft(8.97f,11.38f,t)*(1.f-Path::soft(13.831f,14.964f,t));
    view.eye.x+=1.396f*pickup;
    view.eye.z+=.225f*pickup;
    if(take.between(11.451f,13.267f)){
        float a=Path::soft(11.451f,11.96f,t)*(1-Path::soft(13.134f,13.267f,t));
        V q=actor(2,{-1.25f,.414f,-1.77f});
        view.forward=norm(view.forward+(norm(q-view.eye)-view.forward)*a);
    }
    // The stone is pulled out by its upper edge. Its bed is imprinted
    // while it bears weight and remains below the surface after lifting.
    if(take.at(11.5f))beach.fine.open(-1.93f,-1.43f);
    if(take.at(11.62f)){
        V q=actor(2,{-2.612f,.337f,-.823f});
        beach.cut(q.x,q.z,.231f,.177f,.114f,.195f,.78f);
    }
    if(take.at(13.13f))take.dragFrom=actor(2,{-2.612f,.337f,-.823f});
    if(take.between(13.13f,16.162f)){
        V q=localToCamera(.032f,.13f,1.157f);
        auto u=Path::soft(13.13f,13.553f,t),v=Path::soft(14.532f,16.12f,t);
        q=take.dragFrom+(q-take.dragFrom)*u;
        V end=table(-2.436f,-1.099f,.136f);
        q=q+(end-q)*v;
        p.drive(take.bodies[2],q,rotateXYZ(.146f*u,.283f+.513f*sinf(t*3.f),-.324f*(1-v)));
    }
    if(take.at(16.162f))p.release({.12f,-.242f,.036f});
    if(take.at(20.451f)){
        take.dragFrom=actor(2,{-2.436f,.24f,.081f});
        take.mark=take.dragFrom;
    }
    if(take.between(20.451f,24.312f)){
        float u=Path::soft(20.451f,21.271f,t);
        V head{-2.417f,0,-1.127f};
        head=head+V{.331f,0,.019f}*Path::soft(21.716f,22.448f,t);
        head=head+V{.307f,0,.032f}*Path::soft(22.674f,23.401f,t);
        head=head+V{.271f,0,.095f}*Path::soft(23.439f,24.214f,t);
        float lift=0.f;
        for(float beat:{21.667f,22.579f,23.464f}){
            float j=Path::soft(beat,beat+.346f,t)*(1.f-Path::soft(beat+.424f,beat+.738f,t));
            lift+=.49f*j;
            if(take.at(beat)){
                V point=actor(2,head);
                beach.cut(point.x,point.z,.219f,.138f,-.269f,.134f,.796f);
            }
        }
        head.y=baseY(head.x,head.z)+.064f+lift;
        p.drive(take.bodies[2],take.dragFrom+(head-take.dragFrom)*u,rotateXYZ(.146f,.192f+lift*.264f,-.098f));
    }
    if(take.at(24.312f))p.release({.094f,.04f,-.14f});
    // A row of hand-scooped pits beside the rectangular track.
    // Each ball of damp sand is lifted out whole, carried over and set down.
    const V drop{-.13f,-.31f,.04f};
    sampleSand(24.344f,25.127f,-2.17f,-1.43f,.119f,.127f,table(-2.79f,-1.67f,.17f),drop);
    sampleSand(25.28f,26.253f,-1.95f,-1.69f,.117f,.130f,table(-2.93f,-1.39f,.17f),drop);
    sampleSand(26.886f,27.61f,-1.78f,-1.79f,.123f,.125f,table(-2.41f,-1.99f,.16f),drop);
    sampleSand(27.781f,28.423f,-2.11f,-1.83f,.119f,.131f,table(-2.66f,-1.93f,.16f),drop);
    sampleSand(28.514f,29.383f,-1.61f,-1.68f,.125f,.119f,table(-2.52f,-1.57f,.16f),drop);
    sampleSand(29.54f,30.23f,-1.56f,-1.42f,.121f,.123f,table(-1.19f,-1.27f,.18f),drop);
    if(take.at(23.9f))beach.cut(-1.03f,-1.81f,.164f,.249f,.273f,.31f,.971f);
    if(take.at(33.219f))beach.splash(-1.03f,-1.81f,.135f,1.145f);
    if(take.at(36.76f))p.create(Prop::SmoothBoulder,{-.884f,.381f,3.719f},
                                     rotateXYZ(.47f,.67f,1.88f),{.638f,.598f,.533f},1.319f);
    if(take.at(44.721f)){
        take.logId=take.bodies[2];
        take.dragFrom={-2.31f,.414f,-1.614f};
        p.body(take.logId,take.dragFrom);
    }
    if(take.between(44.721f,46.733f)){
        float u=Path::soft(44.822f,45.519f,t);
        V q=localToCamera(.064f,.092f,1.274f);
        p.drive(take.logId,take.dragFrom+(q-take.dragFrom)*u,rotateXYZ(.11f*t,.77f,.761f));
    }
    if(take.at(46.733f))p.release(view.forward*7.529f);
    if(take.at(59.623f)||take.at(62.843f))beach.splash(view.eye.x,view.eye.z,.243f,3.172f);
}

// In the dry patch the small round holes and the elongated impression
// come from different tools. Loose samples break apart on landing.
void dryBank(){
    auto& p=*physics;
    float t=take.t;
    view.sunDir=Path::toward(-46.17f,17.146f);
    view.sunRadius=.011f;
    view.skyGain={.841f,.956f,1.094f};view.solarGain={.957f,.973f,.988f};
    view.bloom=1.049f;
    static constexpr Beat track[]={
        {68.31f,{.339f,1.632f,1.207f},210.73f,-32.84f,60,.524f},
        {69.22f,{.147f,1.731f,-.41f},182.657f,-27.421f,59,.54f},
        {70.45f,{-.182f,1.986f,-1.784f},165.14f,-66.164f,59,.532f},
        {71.89f,{.104f,2.117f,-2.631f},166.52f,-53.46f,59,.514f},
        {72.973f,{.588f,2.33f,-4.267f},165.813f,-69.84f,59,.537f},
        {74.12f,{1.371f,2.511f,-6.79f},22.122f,-34.128f,59,.549f},
        {75.49f,{1.571f,2.484f,-7.517f},-26.771f,-53.57f,59,.529f},
        {76.879f,{2.432f,2.56f,-9.223f},-23.42f,-31.37f,59,.511f},
        {77.992f,{2.742f,2.717f,-9.742f},42.381f,-22.14f,59,.509f},
        {79.157f,{2.925f,2.691f,-10.03f},51.61f,-65.928f,59,.521f},
        {81.692f,{2.818f,2.871f,-10.016f},47.62f,-59.86f,59,.529f},
        {85.191f,{2.822f,2.871f,-10.031f},46.81f,-59.819f,59,.527f},
        {87.041f,{2.781f,2.84f,-10.032f},46.174f,-55.172f,59,.523f},
        {88.781f,{2.898f,2.781f,-9.775f},73.661f,-72.772f,59,.511f},
        {90.216f,{3.266f,2.619f,-9.236f},106.454f,-73.778f,59,.519f},
        {91.844f,{3.174f,2.664f,-9.321f},104.973f,-67.113f,59,.52f},
        {93.115f,{3.029f,2.526f,-9.438f},83.994f,-56.27f,59,.526f},
        {94.536f,{2.91f,2.7f,-9.412f},88.251f,-68.413f,59,.532f},
        {96.337f,{2.854f,2.775f,-9.58f},90.161f,-67.341f,59,.521f},
        {97.849f,{2.72f,2.792f,-9.893f},46.397f,-63.54f,59,.514f},
        {99.22f,{2.22f,2.682f,-9.326f},-21.233f,-23.741f,59,.531f},
        {100.521f,{1.706f,2.327f,-6.713f},26.419f,-49.67f,59,.521f},
        {101.834f,{1.879f,2.267f,-6.639f},44.72f,-37.72f,59,.537f},
        {103.246f,{2.588f,2.411f,-7.682f},71.87f,-51.862f,59,.523f},
        {104.15f,{2.604f,2.515f,-7.772f},64.532f,-65.133f,59,.515f},
        {105.494f,{2.473f,2.472f,-7.47f},155.143f,-21.996f,59,.49f},
        {106.842f,{2.66f,2.547f,-7.131f},147.871f,-26.91f,59,.503f},
        {108.32f,{3.371f,2.686f,-7.594f},155.514f,-66.48f,59,.519f},
        {110.247f,{3.341f,2.57f,-7.647f},149.619f,-63.231f,59,.517f},
        {112.68f,{3.306f,2.583f,-7.631f},150.741f,-63.599f,59,.516f},
        {114.427f,{3.249f,2.571f,-7.732f},138.77f,-64.281f,59,.519f},
        {116.27f,{3.378f,2.576f,-7.557f},138.55f,-66.719f,59,.52f},
        {117.98f,{3.391f,2.54f,-7.526f},144.863f,-67.117f,59,.518f}
    };
    expose(Path::sample(track,t));
    prints({-.38f,0,-1.98f},{2.448f,0,-9.563f},69.111f,.393f,17);
    constexpr V sites[]={{3.215f,0,-9.481f},{3.317f,0,-9.56f},{3.441f,0,-9.65f},{3.457f,0,-9.797f},
        {3.124f,0,-9.623f},{3.059f,0,-9.746f},{3.011f,0,-9.88f},{3.378f,0,-9.895f}};
    if(take.between(79.32f,87.431f)){
        for(int i=0;i<8;i++){
            V q=sites[i];
            float u=79.4f+i*.972f;
            float radius=.089f+.0113f*(i%3);
            V hold=localToCamera(-.094f+.146f*sinf(i*.714f),.44f+.26f*cosf(.633f*i),1.186f);
            sampleSand(u,u+.811f,q.x,q.z,radius,.091f+.012f*(i%3),hold,{.226f,.196f,.272f});
        }
    }
    V pocket{3.727f,0,-9.356f};
    if(take.between(88.04f,97.744f)){
        for(int i=0;i<6;i++){
            float u=88.068f+i*1.611f;
            float x=pocket.x+.116f*cosf(.632f*i),z=pocket.z+.14f*sinf(i*.71f);
            V target=localToCamera(-.158f+.122f*sinf(1.71f*i),.12f+.276f*sinf(.747f*i),1.094f);
            sampleSand(u,u+1.366f,x,z,.132f,.125f,target,{.253f,.163f,.518f});
        }
    }
    if(take.at(100.748f))take.dragFrom=actor(4,{2.211f,.819f,-5.883f});
    if(take.between(100.748f,103.81f)){
        float u=Path::soft(100.748f,101.691f,t),v=Path::soft(102.01f,103.54f,t);
        V q=localToCamera(-.032f,.13f,.906f);
        q=take.dragFrom+(q-take.dragFrom)*u;
        V end=table(3.292f,-7.368f,.108f);
        p.drive(take.bodies[4],q+(end-q)*v,rotateXYZ(.115f,1.84f,.531f));
    }
    if(take.at(103.81f))p.release({.03f,-.093f,.047f});
    if(take.at(104.17f))take.dragFrom=actor(4,{3.292f,1.03f,-7.368f});
    if(take.between(104.17f,108.376f)){
        float u=Path::soft(104.17f,104.637f,t);
        float hold=Path::soft(104.31f,105.45f,t)*(1.f-Path::soft(106.6f,107.93f,t));
        V q=localToCamera(-.029f,.141f+hold*.93f,1.181f+.768f*hold);
        q=take.dragFrom+(q-take.dragFrom)*u;
        float descend=Path::soft(106.656f,108.18f,t);
        V end=table(3.644f,-8.163f,.144f);
        p.drive(take.bodies[4],q+(end-q)*descend,rotateXYZ(.13f+.531f*hold,1.236f,.639f));
    }
    if(take.at(108.376f))p.release({-.19f,-.28f,.127f});
    if(take.at(108.676f))beach.cut(3.723f,-8.319f,.197f,.263f,.116f,.214f,.651f);
    sampleSand(109.046f,110.426f,3.682f,-8.131f,.172f,.164f,localToCamera(.09f,.116f,1.247f),{.112f,-.1f,-.114f});
    sampleSand(110.678f,111.953f,3.66f,-7.97f,.144f,.186f,localToCamera(.083f,.139f,1.136f),{.082f,.094f,-.179f});
    sampleSand(112.6f,113.754f,3.616f,-8.163f,.147f,.129f,localToCamera(-.08f,.118f,1.14f),{-.082f,.092f,-.118f});
    sampleSand(114.34f,115.491f,3.667f,-8.476f,.121f,.125f,localToCamera(0,.127f,1.261f),{.077f,.19f,.072f});
    sampleSand(115.664f,116.409f,3.86f,-8.416f,.101f,.116f,localToCamera(.1f,.092f,1.316f),{.312f,.124f,.156f});
}
