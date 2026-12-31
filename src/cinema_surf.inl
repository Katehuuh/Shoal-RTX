
// Shared tools for the intertidal takes. Lead applies a spring at the
// requested point; the rigid body stays in the simulation under load.
V table(float x,float z,float h=0)const{return {x,beach.ground(x,z)+h,z};}
V actor(int i,V backup)const{
    V p{};
    return physics->body(take.bodies[i],p)?p:backup;
}
int newRock(int i,Prop kind,float x,float z,float k,float az,float sink=0){
    if(sink>0){
        beach.imprint(x,z,k*.149f,sink);
        beach.imprint(x,z,k*.116f,sink*.5f);
    }
    V pos=table(x,z,(kind==Prop::FallenStone?.053f:kind==Prop::WornStone||kind==Prop::Oblong?.083f:.107f)*k+.027f);
    V hue=kind==Prop::BlackBoulder?(k>3.78f?V{.647f,.669f,.704f}:V{.764f,.741f,.697f}):V{1,1,1};
    int id=physics->create(kind,pos,rotateXYZ(.033f,az,-.06f),hue,k);
    take.bodies[i]=id;
    take.clearance[i]=(kind==Prop::BlackBoulder?.213f:.193f)*k+.159f;
    return id;
}
void keepLensClear(){
    // Back up along the view ray when the camera would pass into a moving
    // stone. The cue path remains smooth and the subject stays framed.
    for(int pass=0;pass<2;pass++)for(int i=0;i<12;i++){
        float r=take.clearance[i];
        if(!(r>0))continue;
        V focus;
        if(!physics->body(take.bodies[i],focus))continue;
        V delta=view.eye-focus;
        float offset=dot(delta,view.forward);
        float c=dot(delta,delta)-r*r;
        if(c<0){
            float move=offset+sqrtf(std::max(.0f,offset*offset-c));
            view.eye=view.eye-view.forward*move;
        }
    }
    view.eye.y=std::max(view.eye.y,beach.ground(view.eye.x,view.eye.z)+.193f);
}
void prints(V start,V end,float startTime,float distanceTime,int count=9){
    for(int k=0;k<count;k++){
        if(!take.at(startTime+k*distanceTime))continue;
        float q=k/float(count-1);
        V along=norm(end-start),side=cross({0,1,0},along);
        V base=start+(end-start)*q+side*(k%2==0?.102f:-.102f);
        for(int p=-1;p<=1;p++){
            V site=base+along*(p*.102f);
            beach.imprint(site.x,site.z,p<1?.105f:.121f,.033f);
        }
    }
}
// Approach the long incoming surge from the dry strand. On the crest
// the camera path is expressed as clearance above the local water, so a
// moving crest crosses the glass rather than cutting to an underwater view.
void throughCrest(){
    int frame=take.now/2;
    if(frame<14400||frame>=15805)return;
    const float t=take.t;
    constexpr Beat keys[]={
        {240.f,{-1.12f,1.929f,-4.75f},-41.94f,-41.43f,59,.744f},
        {240.79f,{-1.126f,1.934f,-4.73f},-41.94f,-41.43f,59,.736f},
        {241.19f,{-1.164f,1.962f,-4.613f},-41.26f,-33.16f,59,.742f},
        {241.98f,{-1.206f,1.893f,-4.52f},-37.63f,-9.873f,59,.705f},
        {242.32f,{-1.22f,1.862f,-4.4f},-40.42f,-5.24f,59,.711f},
        {242.94f,{-1.241f,1.819f,-3.826f},-49.325f,-3.36f,59,.718f},
        {243.50f,{-1.417f,1.851f,-3.516f},-55.6f,-3.81f,59,.765f},
        {244.18f,{-1.94f,1.751f,-3.14f},-51.2f,-2.61f,59,.74f},
        {244.98f,{-2.15f,1.719f,-3.11f},-36.91f,-1.47f,59,.716f},
        {245.33f,{-2.37f,1.665f,-3.03f},-15.31f,-3.2f,60,.75f},
        {245.89f,{-2.794f,1.57f,-2.892f},22.7f,-3.316f,60,.77f},
        {246.19f,{-3.023f,1.592f,-2.939f},20.7f,-3.9f,60,.75f},
        {246.77f,{-3.837f,1.627f,-3.455f},-45.28f,-5.88f,60,.733f},
        {247.14f,{-4.356f,1.721f,-3.942f},-61.37f,-4.32f,60,.71f},
        {248.03f,{-5.927f,1.739f,-4.521f},-60.4f,-7.2f,60,.714f},
        {249.02f,{-7.38f,1.734f,-4.933f},-25.96f,-8.21f,60,.732f},
        {250.04f,{-8.67f,1.72f,-5.325f},-25.1f,-8.23f,60,.732f},
        {251.03f,{-10.611f,1.933f,-5.42f},-25.2f,-6.95f,60,.754f},
        {251.86f,{-11.376f,1.882f,-4.992f},33.2f,-5.7f,60,.772f},
        {252.25f,{-11.538f,1.77f,-4.895f},31.8f,-5.7f,60,.775f},
        {252.96f,{-11.638f,1.689f,-3.481f},-57.1f,-2.46f,60,.783f},
        {253.32f,{-11.691f,1.514f,-2.469f},-49.41f,-5.f,60,.739f},
        {253.85f,{-11.69f,1.298f,-.313f},-30.6f,-6.036f,60,.694f},
        {254.09f,{-11.72f,1.241f,.613f},-26.97f,-7.391f,60,.672f},
        {254.46f,{-11.71f,.868f,2.483f},23.41f,-13.21f,60,.708f},
        {254.77f,{-11.58f,.33f,3.98f},46.2f,-15.08f,60,.704f},
        {255.007f,{-11.49f,.096f,4.987f},23.46f,-26.44f,61,.732f},
        {255.27f,{-11.406f,-.0152f,5.47f},4.18f,-8.52f,61,.694f},
        {255.55f,{-11.397f,.0107f,5.911f},-51.86f,-3.63f,61,.622f},
        {255.82f,{-11.524f,.007f,6.36f},-87.34f,-4.74f,61,.655f},
        {256.13f,{-11.77f,-.005f,6.76f},-96.7f,-5.633f,61,.664f},
        {256.31f,{-11.89f,-.069f,6.834f},-94.91f,2.74f,61,.656f},
        {256.5f,{-12.042f,-.318f,7.004f},-94.65f,.131f,62,.552f},
        {257.16f,{-12.36f,-.537f,7.664f},-103.17f,-2.21f,62,.673f},
        {257.95f,{-12.833f,-.551f,8.36f},-101.76f,8.611f,62,.742f},
        {258.325f,{-13.155f,-.339f,8.715f},-86.58f,6.29f,62,.75f},
        {258.4667f,{-13.159f,.079f,8.725f},-78.74f,2.63f,62,.843f},
        {258.844f,{-13.16f,.138f,8.72f},-64.41f,1.026f,62,.819f},
        {259.18f,{-13.16f,.036f,8.79f},-43.98f,-.06f,62,.776f},
        {259.444f,{-13.177f,.0048f,8.827f},-41.38f,-4.87f,62,.712f},
        {259.656f,{-13.191f,-.0017f,8.924f},-57.722f,-1.771f,62,.656f},
        {259.95f,{-13.214f,-.097f,9.28f},-85.106f,1.214f,62,.681f},
        {260.12f,{-13.274f,-.537f,9.656f},-91.22f,2.31f,62,.704f},
        {260.651f,{-13.347f,-.397f,9.789f},-91.31f,3.03f,62,.756f},
        {260.877f,{-13.373f,-.139f,9.722f},-82.17f,2.88f,62,.784f},
        {260.957f,{-13.411f,.081f,9.63f},-78.35f,1.29f,62,.827f},
        {261.19f,{-13.478f,.133f,9.422f},-67.99f,1.77f,62,.778f},
        {261.56f,{-13.634f,.051f,9.36f},-58.07f,-1.93f,62,.758f},
        {261.913f,{-13.815f,.126f,9.16f},-75.963f,-2.271f,62,.742f},
        {262.34f,{-13.914f,.357f,8.847f},-105.16f,-2.849f,61,.76f},
        {262.85f,{-13.657f,.393f,8.126f},-136.37f,-2.2f,60,.801f},
        {263.411f,{-13.379f,.497f,7.241f},-138.62f,-6.71f,60,.83f}
    };
    auto pose=Path::sample(keys,t);
    expose(pose);
    view.eye.x-=10.705f-4.684f*Path::soft(246.981f,251.128f,t);
    float sea=beach.sea(view.eye.x,view.eye.z);
    view.eye.y+=sea*Path::soft(254.226f,254.851f,t);
    view.eye.y=std::max(view.eye.y,beach.ground(view.eye.x,view.eye.z)+.158f);
    float underwater=Path::soft(256.3f,256.755f,t)*(1.f-Path::soft(258.13f,258.51f,t));
    view.sunDir=Path::toward(-42.1f,3.89f+.724f*underwater+1.861f*Path::soft(253.75f,255.7f,t));
    view.skyGain={1.f,.925f,.927f};
    view.solarGain={1.37f,1.081f,.849f};
    view.sunRadius=.0138f;view.bloom=1.156f+.386f*underwater;
}
#include "snorkel.inl"
#include "backwash.inl"
#include "coast_shots.inl"
#include "runup.inl"
#include "stone_study.inl"
#include "amber.inl"
void beachStudy(){
    // Rock is soaked when the boulder leaves its bed and under the wave.
    view.charAmount=take.between(149.2f,164.7f)||take.between(240.f,256.3f)?-1.f:0.f;
    beach.tideLevel=.046f-.074f*Path::soft(181.f,196.331f,take.t);
    if(take.at(238.177f)){
        newRock(0,Prop::Oblong,-12.753f,-3.708f,1.298f,2.16f,.097f);
        newRock(11,Prop::WornStone,-13.471f,-2.896f,1.281f,.663f,.061f);
        newRock(6,Prop::Granite,-18.48f,-3.285f,1.046f,.686f,.046f);
        newRock(3,Prop::SmoothBoulder,-17.644f,3.88f,2.76f,.531f,.155f);
    }
    if(take.now==28800){
        newRock(1,Prop::WornStone,-17.013f,3.069f,1.643f,.97f,.085f);
        take.dragFrom=actor(9,{3.28f,0,5.86f});
    }
    if(take.between(240.f,244.182f)){
        float u=Path::soft(240.f,244.053f,take.t);
        V end=table(2.134f,11.816f,.413f);
        physics->lead(take.bodies[9],take.dragFrom+(end-take.dragFrom)*u+V{0,.628f*sinf(u*3.141592f),0});
    }
    if(take.at(244.182f))physics->release({});
    if(take.now>=31610){backwashStudy();return;}
    if(take.now>=28800){
        if(take.at(244.382f))beach.surgeTime=beach.elapsed;
        throughCrest();
        return;
    }
    if(take.now>=23576){reefRun();return;}
    if(take.now==0)openStrand();
    if(take.now<2652)dawnFront();
    else if(take.now<3742)turnOver();
    else if(take.now<5834)castSeaward();
    else if(take.now<11110)lowSunWalk();
    else if(take.now<16054)rockToRock();
    else weightAndWater();
    view.eye.y=std::max(view.eye.y,beach.ground(view.eye.x,view.eye.z)+.193f);
}

void lowTide(){
    if(take.now>=53640){bankDives();return;}
    float t=take.t;
    if(take.at(0)){
        newRock(0,Prop::GraniteSlab,-1.821f,3.41f,3.167f,-.415f,.047f);
        newRock(1,Prop::GraniteSlab,.908f,-.861f,2.724f,.237f,.146f);
        newRock(2,Prop::Limestone,-1.28f,-1.771f,1.503f,.066f,.077f);
        newRock(3,Prop::WornStone,-3.422f,-.646f,1.426f,.12f,.081f);
        newRock(4,Prop::WornStone,2.211f,-5.883f,1.332f,1.23f,.074f);
        newRock(5,Prop::FallenStone,3.42f,-6.46f,1.19f,.911f,.079f);
        newRock(6,Prop::GraniteSlab,-6.32f,1.709f,7.916f,.57f,.186f);
        newRock(7,Prop::Oblong,-2.134f,.98f,.771f,1.01f,.055f);
        newRock(8,Prop::SmoothBoulder,1.291f,.63f,1.227f,.324f,.084f);
        newRock(9,Prop::BlackBoulder,4.92f,3.4f,4.76f,.61f,.085f);
        beach.cut(-.326f,-12.309f,.711f,.758f,.137f,.103f);
        tray.track(newRock(10,Prop::LavaRock,-.326f,-12.309f,4.161f,.44f),4.161f);
        newRock(11,Prop::Oblong,7.88f,14.f,3.06f,.11f);
    }
    if(t<68.529f)shorelineArrival();
    else if(t<118.f)dryBank();
    else if(t<205.f)wakeTrail();
    else if(t<286.f)channelStudy();
    else if(t<361.25f)tidePoolStudy();
    else quarryWalk();
    view.eye.y=std::max(view.eye.y,beach.ground(view.eye.x,view.eye.z)+.19f);
}
