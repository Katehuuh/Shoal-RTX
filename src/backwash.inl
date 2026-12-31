struct Seat {
    float x=1.46931f,z=5.30878f,depth=.22781f,radius=.26497f;
    float yaw=2.34059f,roll=1.19101f,pitch=.23198f,lower=.09202f;
};
Seat seat;
void raiseBreakwater(){
    for(int j=0;j<=20;++j){
        float u=j/20.f;
        float x=1.42f+.343f*(1-u)+.133f*sinf(u*6.f);
        float z=3.128f+2.436f*u;
        beach.imprint(x,z,.672f+.116f*u,-(.025f+.032f*u));
    }
    for(int j=0;j<13;++j){
        float z=3.043f+.126f*j;
        beach.imprint(1.621f+.141f*sinf(1.84f*z),z,.269f,.067f);
    }
    beach.imprint(1.42f,5.366f,.864f,-.218f);
    beach.imprint(seat.x,seat.z,seat.radius,seat.depth);
}
// Return with the receding tide. A short sand ridge is eroded by the
// computed currents. The stone on the end has its own mass and inertia.
void backwashStudy(){
    auto& p=*physics;
    float t=take.t;
    int frame=take.now/2;
    view.sunDir=Path::toward(-42.1f,4.62f);
    view.sunRadius=.013f;view.bloom=1.124f;
    view.skyGain={1.04f,.975f,1.083f};
    view.solarGain={1.19f,1.033f,.846f};
    if(take.now==31610)raiseBreakwater();
    if(take.at(265.11f))take.dragFrom=actor(8,{1.44f,.13f,3.28f});
    if(take.between(265.11f,267.44f)){
        float u=Path::soft(265.11f,267.17f,t);
        V destination=table(seat.x,seat.z,seat.lower);
        p.drive(take.bodies[8],take.dragFrom+(destination-take.dragFrom)*u+V{0,.674f*sinf(3.141592f*u),0},
                rotateXYZ(seat.pitch,seat.yaw,seat.roll*u));
    }
    if(take.at(267.44f))p.release({0,-.076f,0});
    if(take.at(265.31f)){
        newRock(0,Prop::Oblong,-13.476f,.375f,1.148f,.44f,.027f);
        beach.cut(-9.814f,-3.777f,.759f,.651f,-.71f,.216f);
        newRock(4,Prop::Limestone,-9.814f,-3.777f,4.617f,-.477f,.062f);
    }
    if(frame<16053){
        V q=actor(3,{-17.83f,.197f,3.988f});
        static constexpr Beat orbit[]={
            {263.417f,{-2.622f,.477f,-.79f},71.32f,-13.21f,61,.781f},
            {264.17f,{-2.301f,.457f,-.772f},73.16f,-14.26f,61,.777f},
            {264.74f,{-1.171f,.411f,-.676f},63.414f,-17.46f,60,.748f},
            {265.134f,{-.874f,.376f,-.48f},66.74f,-24.86f,59,.699f},
            {265.54f,{-.714f,.382f,-.55f},57.826f,-24.263f,59,.704f},
            {265.792f,{-.164f,.364f,-.989f},-7.74f,-12.49f,59,.746f},
            {266.023f,{.757f,.411f,-.677f},-39.71f,-6.716f,60,.774f},
            {266.746f,{1.127f,.613f,-.633f},-54.519f,-14.259f,60,.744f},
            {267.538f,{1.53f,.767f,-.541f},-73.545f,-18.095f,60,.787f}
        };
        auto pose=Path::sample(orbit,t);
        pose.pos=pose.pos+q;
        expose(pose);
    }else if(frame<16364){
        static constexpr Beat path[]={
            {267.55f,{1.474f,.579f,1.791f},-4.681f,-12.673f,60,.713f},
            {267.97f,{1.674f,.646f,1.824f},-4.214f,-16.089f,60,.706f},
            {268.68f,{1.614f,.698f,1.876f},7.24f,-19.316f,60,.719f},
            {269.495f,{1.632f,.784f,1.697f},4.973f,-22.92f,60,.728f},
            {270.35f,{1.625f,.823f,1.71f},6.7f,-31.422f,60,.728f},
            {271.021f,{1.628f,.79f,1.828f},-45.785f,-29.12f,60,.748f},
            {271.743f,{1.704f,.786f,1.816f},-62.16f,-17.535f,60,.749f},
            {272.228f,{2.473f,.708f,2.562f},-78.76f,-10.919f,60,.733f},
            {272.72f,{2.613f,.618f,3.031f},-72.36f,-12.98f,60,.735f}
        };
        expose(Path::sample(path,t));
        view.eye.z+=1.989f;
        view.eye.y-=.159f;
        V focus=actor(8,{1.44f,.26f,5.32f});
        float aim=.84f*(1.f-Path::soft(267.85f,269.157f,t))
            +.641f*Path::soft(271.556f,272.31f,t);
        view.forward=norm(view.forward+(norm(focus-view.eye)-view.forward)*aim);
    }else if(frame<17555){
        view.sunDir=Path::toward(-33.f,15.46f);
        view.skyGain={.916f,.924f,.94f};view.solarGain={1.101f,1.024f,.938f};
        view.bloom=1.061f;
        V peg=actor(0,{-13.476f,.249f,.375f});
        static constexpr Beat ahead[]={
            {272.733f,{-13.48f,1.701f,.284f},-29.61f,-79.461f,59,.523f},
            {273.261f,{-13.447f,1.688f,.188f},-28.66f,-77.463f,59,.518f},
            {273.912f,{-13.441f,1.636f,-.51f},-21.92f,-45.727f,59,.527f},
            {274.77f,{-13.37f,1.638f,-.679f},-21.663f,-24.777f,59,.538f},
            {275.913f,{-13.18f,1.663f,-.668f},-13.25f,-10.35f,59,.532f},
            {277.349f,{-13.034f,1.592f,-.53f},-13.23f,-10.394f,59,.518f},
            {277.91f,{-13.132f,1.411f,-.316f},-13.58f,-3.762f,59,.523f},
            {278.78f,{-13.227f,1.348f,.046f},-13.53f,-4.64f,59,.536f},
            {279.32f,{-13.09f,1.53f,.264f},-46.67f,-16.f,59,.552f},
            {279.91f,{-13.361f,1.671f,.87f},-115.16f,-26.883f,59,.56f},
            {280.644f,{-13.641f,1.711f,1.377f},-168.96f,-38.346f,59,.609f},
            {281.758f,{-13.91f,1.689f,1.265f},-173.86f,-77.33f,59,.607f},
            {284.411f,{-13.816f,1.669f,1.041f},-192.44f,-79.117f,59,.613f},
            {285.196f,{-13.68f,1.654f,.984f},-215.497f,-77.67f,59,.624f},
            {286.43f,{-13.694f,1.795f,.67f},-249.719f,-58.146f,59,.61f},
            {287.151f,{-12.91f,1.812f,-.964f},-234.139f,-41.946f,59,.54f},
            {287.906f,{-10.586f,1.268f,-1.732f},-186.333f,-39.39f,59,.523f},
            {292.58f,{-10.561f,1.277f,-1.739f},-185.951f,-39.68f,59,.526f}
        };
        expose(Path::sample(ahead,t));
        if(t<274.1f){
            float f=1-Path::soft(273.364f,274.1f,t);
            view.forward=norm(view.forward+(norm(peg-view.eye)-view.forward)*f);
        }
        if(take.at(276.47f))take.dragFrom=peg;
        if(take.between(276.47f,279.27f)){
            float u=Path::soft(276.47f,277.16f,t);
            V q=localToCamera(.171f+.119f*sinf(t*3.f),.543f,1.091f);
            p.drive(take.bodies[0],take.dragFrom+(q-take.dragFrom)*u,rotateXYZ(.36f,t*.7f,-.32f));
        }
        if(take.at(279.27f))p.release(view.forward*4.211f);
        prints({-13.973f,0,1.178f},{-13.623f,0,.389f},281.84f,.741f,4);
        if(t>287.151f){
            V crown=actor(4,{-10.271f,.824f,-2.046f});
            float a=Path::soft(287.151f,287.923f,t);
            V point=crown+V{-.21f,.918f,-.643f};
            view.eye=view.eye+(point-view.eye)*a;
            view.forward=norm(view.forward+(norm(crown+V{0,.129f,.16f}-point)-view.forward)*a);
            view.sunDir=Path::toward(-32.71f,16.91f);
        }
        return;
    }else if(frame<18311){
        view.sunDir=Path::toward(108.9f,-3.19f-.751f*Path::soft(297.f,304.f,t));
        view.skyGain={1.46f,1.329f,1.246f};
        view.solarGain={1.f,.827f,.861f};
        view.bloom=.96f;
        static constexpr Beat dusk[]={
            {292.583f,{-11.78f,1.658f,.378f},88.79f,-8.7f,60,.724f},
            {293.84f,{-11.734f,1.639f,.371f},89.91f,-9.173f,60,.728f},
            {294.776f,{-11.142f,1.622f,.422f},51.32f,-22.34f,60,.564f},
            {295.824f,{-10.818f,1.642f,.623f},34.715f,-67.82f,60,.453f},
            {297.743f,{-10.847f,1.611f,.317f},44.281f,-75.37f,60,.446f},
            {298.785f,{-10.204f,1.633f,.838f},50.769f,-56.68f,60,.496f},
            {299.633f,{-9.817f,1.778f,.618f},63.557f,-31.17f,60,.632f},
            {300.516f,{-9.463f,1.831f,.429f},90.46f,-8.461f,60,.794f},
            {301.357f,{-9.231f,1.856f,.343f},24.66f,-9.98f,60,.69f},
            {301.95f,{-9.109f,1.77f,.337f},-66.361f,-9.378f,60,.686f},
            {303.474f,{-8.807f,1.829f,.482f},-79.329f,-17.35f,60,.672f},
            {304.386f,{-8.776f,1.751f,.428f},-89.72f,-37.186f,60,.52f},
            {305.178f,{-8.795f,1.804f,.377f},-89.387f,-42.08f,60,.529f}
        };
        expose(Path::sample(dusk,t));
        view.eye.x-=9.f;
        view.eye.z-=.526f;
        view.exposure*=1.229f;
        view.bounce={.088f,.061f,.037f,.31f};
        prints({-19.63f,0,-.405f},{-19.463f,0,.56f},294.671f,.39f,3);
        if(take.now==35110){
            newRock(4,Prop::BlackBoulder,-21.973f,1.43f,3.046f,.691f,.101f);
            newRock(9,Prop::WornStone,-19.533f,.405f,.927f,.327f,.013f);
        }
        if(take.at(298.834f))take.dragFrom=actor(9,{-10.531f,.18f,.934f});
        if(take.between(298.834f,304.17f)){
            float u=Path::soft(298.834f,299.662f,t);
            V q=localToCamera(.281f,-.558f,.887f);
            p.lead(take.bodies[9],take.dragFrom+(q-take.dragFrom)*u);
        }
        if(take.at(304.17f))p.release({0,-.331f,.131f});
        if(take.at(302.405f)){
            // Prepare the final part of the beach behind the camera.
            beach.cut(-13.518f,.684f,.54f,.443f,-.639f,.174f);
            newRock(3,Prop::GraniteSlab,-13.502f,.683f,2.961f,-.467f,.014f);
            newRock(1,Prop::GraniteSlab,-16.486f,.391f,6.411f,-.179f,.167f);
            newRock(8,Prop::FallenStone,-13.98f,-.35f,1.046f,.484f,.04f);
            newRock(10,Prop::Oblong,-12.043f,.86f,1.865f,-.127f,.065f);
            newRock(7,Prop::Granite,-12.32f,2.03f,1.39f,.617f,.011f);
            newRock(5,Prop::WornStone,-15.534f,3.33f,2.286f,1.14f,.02f);
        }
    }else{
        view.bounce={};
        expose({t,{-12.f,1.431f,-1.316f},-29.f,-12.89f,59.86f,.771f});
        view.sunDir=Path::toward(-38.592f,3.393f);
        view.skyGain={1.071f,1.179f,1.184f};
        view.solarGain={2.284f,1.183f,.803f};
        view.bloom=1.221f;
        view.fade=std::clamp((18836.f-frame)/31.f,0.f,1.f);
    }
}
