void tidePoolStudy(){
    float t=take.t;
    auto& p=*physics;
    tidelineLight();
    static constexpr Beat cameraTrack[]={
        {285.99f,{-1.168f,1.724f,-.29f},-45.528f,-15.771f,58,.486f},
        {287.347f,{-1.046f,1.597f,.226f},-42.771f,-15.662f,58,.479f},
        {288.871f,{-.956f,1.623f,2.733f},-9.08f,-46.917f,58,.504f},
        {290.524f,{-.611f,1.475f,4.157f},24.528f,-51.318f,58,.515f},
        {292.118f,{-.053f,1.483f,4.846f},45.393f,-64.881f,58,.535f},
        {294.116f,{.386f,1.52f,5.364f},71.734f,-68.41f,58,.529f},
        {295.771f,{.537f,1.615f,5.593f},11.23f,-51.94f,58,.509f},
        {297.652f,{.817f,1.682f,5.729f},-11.96f,-69.87f,58,.52f},
        {298.468f,{.793f,1.674f,5.68f},-1.397f,-71.381f,58,.516f},
        {299.87f,{.723f,1.717f,5.729f},20.19f,-68.41f,58,.493f},
        {301.357f,{.62f,1.632f,5.661f},22.618f,-48.178f,58,.49f},
        {302.852f,{.603f,1.598f,5.493f},27.96f,-48.477f,58,.49f},
        {304.576f,{.76f,1.344f,4.939f},36.28f,2.469f,58,.492f},
        {306.243f,{.939f,1.479f,4.231f},21.683f,-20.873f,58,.532f},
        {307.881f,{1.336f,1.726f,3.519f},139.679f,-56.831f,58,.532f},
        {309.82f,{1.711f,1.837f,2.891f},154.184f,-41.37f,58,.523f},
        {311.38f,{1.23f,1.863f,2.043f},114.69f,-31.485f,58,.523f},
        {312.996f,{1.383f,1.794f,2.124f},121.44f,-63.376f,58,.538f},
        {314.856f,{1.641f,1.812f,1.761f},164.527f,-65.249f,58,.527f},
        {316.604f,{1.631f,1.809f,1.764f},112.38f,-57.48f,58,.542f},
        {318.479f,{1.42f,1.784f,1.582f},98.95f,-61.311f,58,.533f},
        {320.331f,{1.457f,1.812f,1.751f},112.726f,-59.692f,58,.542f},
        {322.393f,{1.559f,1.776f,1.841f},129.65f,-68.912f,58,.539f},
        {324.74f,{1.56f,1.738f,1.837f},108.226f,-64.829f,58,.538f},
        {326.416f,{1.57f,1.776f,1.787f},116.571f,-65.547f,58,.524f},
        {329.316f,{1.741f,1.794f,1.639f},129.288f,-71.414f,58,.534f},
        {330.656f,{1.79f,1.881f,1.937f},202.317f,-65.128f,58,.539f},
        {332.58f,{2.031f,1.871f,1.811f},246.648f,-64.119f,58,.534f},
        {334.14f,{2.068f,1.816f,1.773f},257.882f,-62.731f,58,.538f},
        {336.011f,{2.064f,1.841f,1.789f},249.27f,-63.683f,58,.528f},
        {337.919f,{1.674f,1.714f,1.628f},289.522f,-52.162f,58,.511f},
        {339.63f,{1.487f,1.62f,1.412f},302.38f,-46.14f,58,.525f},
        {341.276f,{1.141f,1.58f,1.646f},245.216f,-55.638f,58,.53f},
        {343.f,{1.024f,1.514f,1.69f},231.916f,-51.731f,58,.532f},
        {344.736f,{.814f,1.492f,1.695f},268.396f,-49.462f,58,.526f},
        {346.391f,{.569f,1.63f,1.424f},349.628f,-19.525f,58,.481f},
        {348.198f,{.67f,1.604f,1.486f},379.361f,-43.641f,58,.53f},
        {350.221f,{.855f,1.565f,1.126f},332.98f,-48.371f,58,.495f},
        {351.964f,{.756f,1.467f,1.004f},321.31f,-37.761f,58,.487f},
        {353.439f,{.764f,1.529f,.803f},323.247f,-52.116f,58,.518f},
        {355.142f,{.894f,1.541f,.914f},316.317f,-52.179f,58,.506f},
        {357.628f,{.78f,1.61f,1.028f},278.47f,-44.517f,58,.528f},
        {359.182f,{.895f,1.785f,.848f},258.06f,-43.191f,58,.507f},
        {361.25f,{.721f,1.831f,.534f},280.59f,-34.421f,59,.511f}
    };
    expose(Path::sample(cameraTrack,t));
    if(take.at(286.233f))take.dragFrom=actor(7,{-2.15f,.144f,1.21f});
    if(take.between(286.233f,287.314f)){
        V q=localToCamera(.031f,-.081f,1.448f);
        p.lead(take.bodies[7],take.dragFrom+(q-take.dragFrom)*Path::soft(286.233f,286.753f,t));
    }
    if(take.at(287.314f))p.release({.317f,1.033f,7.416f});
    if(take.at(289.86f))take.dragFrom=actor(8,{1.27f,.198f,.67f});
    if(take.between(289.86f,295.037f)){
        float u=Path::soft(289.86f,292.616f,t);
        V q=table(1.359f,5.618f,.169f);
        p.drive(take.bodies[8],take.dragFrom+(q-take.dragFrom)*u+V{0,.846f*sinf(u*3.141592f),0},rotateXYZ(.33f,1.179f,.943f));
    }
    if(take.at(295.037f))p.release({-.173f,-.098f,-.089f});
    if(take.at(296.844f))take.dragFrom=actor(8,{1.377f,-.218f,5.637f});
    if(take.between(296.844f,304.87f)){
        float u=Path::soft(296.844f,299.16f,t);
        float high=Path::soft(300.642f,303.98f,t);
        V q=localToCamera(.027f,.127f,1.525f);
        q.y+=(beach.sea(q.x,q.z)+.037f-q.y)*(.74f*(1.f-high));
        p.drive(take.bodies[8],take.dragFrom+(q-take.dragFrom)*u,rotateXYZ(.67f,t,.71f));
    }
    if(take.at(304.87f))p.release(view.forward*3.71f);
    if(take.at(306.72f))take.dragFrom=actor(8,{2.34f,.153f,1.534f});
    if(take.between(306.72f,327.731f)){
        float u=Path::soft(306.72f,308.471f,t);
        float angle=t*.78f;
        V q{1.962f+.26f*cosf(.72f*t),0,1.386f+.45f*sinf(.61f*t)};
        for(float beat:{314.322f,318.952f,321.411f,325.582f}){
            float press=Path::soft(beat-.394f,beat,t)*(1.f-Path::soft(beat,beat+.41f,t));
            angle+=.854f*press;
            if(take.at(beat)){
                V site=actor(8,q);
                beach.cut(site.x,site.z,.179f,.161f,angle,.176f,.46f);
            }
        }
        float hover=.311f+.247f*cosf((t-314.3f)*2.113f+3.141592f);
        q.y=baseY(q.x,q.z)+hover;
        if(t<312.74f){
            V onScreen=localToCamera(.021f,.179f,1.28f);
            q=q+(onScreen-q)*(1-Path::soft(311.491f,312.74f,t));
        }
        p.drive(take.bodies[8],take.dragFrom+(q-take.dragFrom)*u,rotateXYZ(.198f,angle,.86f+.471f*sinf(1.94f*t)));
        float focus=Path::soft(306.721f,308.351f,t)*(1.f-Path::soft(325.f,327.73f,t));
        view.forward=norm(view.forward+(norm(q-view.eye)-view.forward)*(.78f*focus));
    }
    if(take.at(327.731f))p.release({.142f,-.064f,-.087f});
    if(take.at(319.37f))beach.cut(2.404f,1.417f,.138f,.151f,.183f,.123f);
    prints({2.02f,0,1.048f},{1.19f,0,1.213f},328.894f,.43f,6);
    if(take.at(328.49f))take.dragFrom=actor(1,{.91f,.681f,-.84f});
    if(take.between(328.49f,361.249f)){
        V q{1.519f,0,1.186f};
        auto go=[&](V dest,float a,float b){q=q+(dest-q)*Path::soft(a,b,t);};
        go({1.386f,0,1.668f},331.f,335.f);
        go({.788f,0,2.413f},335.f,338.712f);
        go({.337f,0,1.526f},339.218f,342.16f);
        go({.022f,0,2.26f},342.317f,345.421f);
        go({.427f,0,2.144f},345.621f,349.426f);
        go({.115f,0,1.594f},350.215f,353.018f);
        go({.081f,0,1.872f},353.444f,356.124f);
        go({.246f,0,.98f},356.824f,359.481f);
        float lift=.319f;
        for(float beat:{331.31f,333.83f,337.46f,342.14f,344.64f,347.52f,350.83f,354.781f,357.891f}){
            lift-=.199f*Path::soft(beat-.576f,beat,t)*(1-Path::soft(beat,beat+.562f,t));
            if(take.at(beat)){
                V site=actor(1,q);
                beach.cut(site.x,site.z,.468f,.36f,t*.16f,.184f,.63f);
            }
        }
        q.y=baseY(q.x,q.z)+lift+.572f*Path::soft(344.62f,346.311f,t)*(1-Path::soft(346.48f,347.41f,t));
        float a=Path::soft(328.49f,330.61f,t);
        q=take.dragFrom+(q-take.dragFrom)*a;
        p.drive(take.bodies[1],q,rotateXYZ(-.062f+.163f*sinf(t*1.41f),.581f+1.316f*sinf(t*.37f),-.173f*cosf(.531f*t)));
        float aim=Path::soft(333.449f,335.74f,t)*(1-Path::soft(360.56f,361.45f,t));
        view.forward=norm(view.forward+(norm(q-view.eye)-view.forward)*(.724f*aim));
    }
}

void quarryWalk(){
    float t=take.t;
    auto& p=*physics;
    tidelineLight();
    static constexpr Beat travel[]={
        {361.25f,{.721f,1.831f,.534f},280.59f,-34.421f,59,.511f},
        {362.85f,{.574f,1.553f,.117f},295.38f,-6.315f,59,.517f},
        {364.111f,{.517f,1.624f,.082f},316.329f,-24.19f,59,.522f},
        {365.147f,{.318f,1.762f,-.771f},271.74f,-53.812f,59,.537f},
        {367.741f,{-.182f,1.948f,-1.613f},181.94f,-48.632f,59,.538f},
        {369.178f,{-.046f,1.977f,-1.951f},129.618f,-36.74f,59,.547f},
        {370.942f,{.286f,2.067f,-2.16f},111.74f,-18.48f,59,.54f},
        {372.56f,{1.006f,2.127f,-2.617f},132.71f,-55.271f,59,.552f},
        {374.949f,{1.194f,2.23f,-2.974f},118.63f,-14.629f,59,.561f},
        {377.41f,{1.972f,2.399f,-4.378f},137.87f,-18.64f,59,.547f},
        {378.996f,{2.236f,2.454f,-5.593f},153.44f,-63.726f,59,.534f},
        {381.02f,{2.271f,2.53f,-6.96f},177.26f,-40.86f,59,.533f},
        {382.934f,{2.509f,2.663f,-8.187f},197.32f,-17.29f,59,.531f},
        {385.311f,{2.058f,2.853f,-9.327f},212.117f,-23.729f,59,.527f},
        {387.276f,{1.471f,3.051f,-10.433f},231.74f,-18.473f,59,.529f},
        {389.267f,{.57f,3.226f,-11.885f},237.626f,-52.284f,59,.539f},
        {390.891f,{-.324f,3.149f,-11.52f},188.404f,-51.368f,59,.538f}
    };
    if(t<390.89f)expose(Path::sample(travel,t));
    if(t<373.26f){
        if(take.at(361.25f))take.dragFrom=actor(1,{.25f,.313f,.98f});
        V q=localToCamera(.09f,.242f,1.774f);
        float u=Path::soft(361.25f,362.55f,t);
        q=take.dragFrom+(q-take.dragFrom)*u;
        V rest=table(1.71f,-3.237f,.217f);
        float place=Path::soft(363.09f,365.11f,t)*(1.f-Path::soft(367.116f,368.48f,t));
        V ground=table(.23f,-.826f,.362f);
        q=q+(ground-q)*place;
        q=q+(rest-q)*Path::soft(369.27f,372.922f,t);
        if(take.at(372.914f))beach.cut(rest.x,rest.z,.479f,.343f,1.211f,.211f,.482f);
        if(take.at(365.147f))beach.cut(ground.x,ground.z,.417f,.38f,.111f,.197f,.45f);
        float angle=1.211f*Path::soft(363.76f,365.367f,t);
        p.drive(take.bodies[1],q,rotateXYZ(.113f,.739f,angle));
        view.forward=norm(view.forward+(norm(q-view.eye)-view.forward)*(.819f*place));
    }
    if(take.at(373.26f))p.release({.114f,-.071f,-.072f});
    prints({1.627f,0,-3.371f},{2.331f,0,-10.551f},373.28f,.604f,12);
    if(t<387.516f)return;
    V block=actor(10,{-.326f,1.751f,-12.309f});
    V top=block+V{0,.291f,0};
    float orbit=Path::soft(387.516f,389.316f,t);
    V a=view.eye,b=view.forward;float old=view.exposure;
    if(t<407.86f){
        static constexpr Beat loop[]={
            {387.5f,{1.32f,1.51f,1.21f},0,0,60,.534f},
            {389.16f,{.792f,1.133f,.517f},0,0,58,.565f},
            {390.13f,{.158f,1.662f,.361f},0,0,58,.56f},
            {391.538f,{-.771f,1.324f,.341f},0,0,58,.558f},
            {392.95f,{-1.296f,1.19f,-.265f},0,0,58,.55f},
            {394.43f,{-1.047f,1.027f,-.817f},0,0,59,.555f},
            {396.147f,{-.722f,1.236f,-1.274f},0,0,58,.565f},
            {398.116f,{-.634f,1.248f,-1.278f},0,0,58,.563f},
            {399.481f,{-.521f,1.424f,-1.39f},0,0,59,.564f},
            {403.915f,{-.53f,1.446f,-1.358f},0,0,59,.564f},
            {405.297f,{-.47f,1.281f,-1.267f},0,0,59,.549f},
            {407.803f,{-.479f,1.319f,-1.238f},0,0,59,.553f}
        };
        auto k=Path::sample(loop,t);
        float hand=Path::soft(393.44f,394.528f,t)*(1.f-Path::soft(397.11f,399.71f,t));
        float inspect=Path::soft(404.36f,405.63f,t)*(1.f-Path::soft(406.424f,407.55f,t));
        V at=top+V{.451f*hand,.137f+.229f*inspect,.286f*hand+.371f*inspect};
        V camera=block+k.pos;
        float overlook=Path::soft(391.871f,395.608f,t)*(1.f-Path::soft(406.689f,407.84f,t));
        V closer=block+V{-.418f,1.721f,1.328f};
        camera=camera+(closer-camera)*overlook;
        view.eye=a+(camera-a)*orbit;
        view.forward=norm(b+(norm(at-camera)-b)*orbit);
        view.fov=k.fov;
        view.exposure=old+(k.energy-old)*orbit;
        sampleSand(393.731f,396.319f,block.x+.936f,block.z+.473f,.094f,.092f,
            top+V{.316f,.31f,-.063f},{-.16f,-.72f,.06f});
        sampleSand(397.15f,399.26f,block.x+.958f,block.z+.301f,.113f,.103f,
            top+V{.09f,.32f,.039f},{-.21f,-.53f,.04f});
        sampleSand(400.19f,402.671f,block.x+.871f,block.z+.362f,.119f,.112f,
            top+V{-.089f,.345f,.117f},{.16f,-.51f,-.09f});
        return;
    }
    if(t<428.51f){
        V q=block+V{1.176f,-.23f,.27f};
        float rotate=Path::soft(422.16f,426.54f,t);
        float at=Path::soft(407.861f,409.159f,t);
        float across=Path::soft(412.84f,422.71f,t);
        float bearing=26.42f+.441f*sinf(t*3.f)+129.f*rotate;
        V dest=q+V{.449f*across,0,-.741f*across};
        V camera=dest+V{0,1.551f+.213f*rotate,0}-Path::toward(bearing,0)*(.891f-.479f*across);
        camera=block+V{-.479f,1.319f,-1.238f}+(camera-block-V{-.479f,1.319f,-1.238f})*at;
        aimAt(camera,top+(dest-top)*at,59,.459f);
        for(int i=0;i<13;++i){
            float j=409.137f+1.062f*i;
            float x=q.x+.157f*sinf(i*.823f)+i*.033f;
            float z=q.z-.069f*i+.147f*cosf(.521f*i);
            sampleSand(j,j+.924f,x,z,.082f+.013f*(i%3),.084f,table(x+.072f,z-.176f,.391f),
                       {.173f,-.291f,.154f});
        }
        prints(q+V{0,0,-.36f},q+V{1.15f,0,-1.788f},416.12f,1.183f,8);
        return;
    }
    static constexpr Beat returnToSea[]={
        {428.503f,{1.16f,3.13f,-12.739f},143.642f,-68.41f,60,.537f},
        {429.357f,{1.31f,3.17f,-13.471f},-29.611f,-19.717f,60,.528f},
        {431.f,{1.36f,3.274f,-13.497f},-29.562f,-16.741f,60,.522f},
        {433.19f,{1.461f,3.27f,-13.19f},-17.853f,-57.422f,60,.537f},
        {434.59f,{1.316f,3.137f,-12.61f},-22.813f,-22.721f,60,.519f},
        {436.496f,{1.197f,2.987f,-11.32f},-21.75f,-26.91f,60,.524f},
        {438.753f,{1.092f,2.88f,-9.316f},-18.678f,-49.528f,60,.526f},
        {441.18f,{.98f,2.596f,-6.487f},-19.319f,-27.625f,60,.536f},
        {443.09f,{.376f,2.183f,-3.616f},-14.64f,-36.437f,60,.517f},
        {445.49f,{.211f,1.72f,-1.38f},3.861f,-46.608f,60,.526f},
        {446.988f,{.078f,1.584f,-.414f},32.83f,-26.581f,61,.518f}
    };
    expose(Path::sample(returnToSea,t));
    if(take.at(430.138f)){
        newRock(4,Prop::Limestone,.967f,-11.536f,.914f,.252f,.018f);
    }
    if(take.at(433.65f))take.dragFrom=actor(4,{.961f,1.421f,-11.536f});
    if(take.between(433.65f,444.978f)){
        float u=Path::soft(433.65f,434.777f,t);
        V q=localToCamera(-.007f,.091f+.076f*cosf(t*1.746f),1.838f);
        p.drive(take.bodies[4],take.dragFrom+(q-take.dragFrom)*u,rotateXYZ(.764f,t*.67f,t*.814f));
    }
    if(take.at(444.978f))p.release(view.forward*3.073f);
}
