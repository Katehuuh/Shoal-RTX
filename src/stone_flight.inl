// Pick the same rigid slab up off the beach and then release it. Counter-
// rotation of the grip lets the small edge catch light as the operator
// turns the stone over. Nothing guides the body once it has been thrown.
void skipSequence(){
    islandWalk();
    int k=take.now/2;
    if(k>=719)return;
    const float f=take.now*.5f;
    courtCameras.sample(view,take);
    view.exposure=.455f+.157f*Path::soft(79,106,f)*(1-Path::soft(202,268,f));
    view.exposure*=1.f-.18f*Path::soft(467,530,f)*(1-Path::soft(668,715,f));
    view.bloom=1.358f;
    view.sunDir=Path::toward(-57.04f,10.24f);
    view.skyGain={1.f,1.f,1.f};view.solarGain={.903f,1.f,1.128f};
    if(k>519)return;
    auto& p=*physics;
    constexpr float size=.597f;
    if(take.now==0){
        V seat{3.797f,beach.ground(3.797f,1.087f)+.011f,1.087f};
        take.bodies[0]=p.create(Prop::Stone,seat,rotateXYZ(.155f,-.163f,.006f),{.425f,.407f,.394f},size);
        take.mark=seat;
    }
    const int stone=take.bodies[0];
    if(k<193){
        if(take.now==279||take.now==292){
            float sign=take.now==279?-1.f:1.f;
            for(float q:{-.055f,.054f}){
                V off={.192f+q,0,.074f*sign};
                beach.imprint(take.mark.x+off.x,take.mark.z+off.z,.044f,.0176f);
            }
        }
        return;
    }
    if(take.now==386){
        Q angle{};
        p.body(stone,take.dragFrom,&angle);
        take.turn=angle;
    }
    if(take.now<1038){
        // Rows encode time, normalized framing, grip range, tilt,
        // sideways roll and rotation about the normal.
        static constexpr Beat motion[]={
            {193,{-.006f,-.024f,1.59f},79,-7,4,0},
            {201,{.016f,.054f,1.31f},42.f,6,9,0},
            {210,{.104f,.069f,1.011f},23,1,16,0},
            {219,{.317f,.143f,.542f},29,-12,6,0},
            {228,{.611f,.037f,.442f},32,-15,1,0},
            {241,{.629f,.024f,.441f},31,-14,0,0},
            {302,{.619f,.038f,.448f},31,-14,0,0},
            {311,{.64f,.124f,.434f},12.4f,-7,8,0},
            {319,{.66f,.133f,.431f},1.f,-4,12,0},
            {326,{.665f,.123f,.425f},-2,-10,11,0},
            {334,{.665f,.113f,.426f},-7.5f,-17,9,0},
            {342,{.642f,.08f,.432f},-21.2f,-23,6,0},
            {358,{.624f,.047f,.447f},-36.2f,-22.2f,-7,0},
            {391,{.63f,.036f,.452f},-35.3f,-19.4f,-9,0},
            {431,{.648f,.007f,.436f},-34.95f,-19.54f,-11,0},
            {496,{.651f,.019f,.433f},-35.f,-21,-10,0},
            {515,{.652f,.046f,.422f},-34.f,-19,-10,0},
            {516,{.627f,.042f,.427f},-31.4f,-18.5f,-9,0},
            {517,{.493f,.019f,.45f},-24.2f,-15.3f,-8,0},
            {518,{.136f,-.012f,.483f},-15.67f,-4.7f,0,0}
        };
        auto marker=Path::sample(motion,f);
        V aim=localToCamera(marker.pos.x,marker.pos.y,marker.pos.z);
        V sight=norm(aim-view.eye);
        V right=norm(cross({0,1,0},view.forward)),up=cross(view.forward,right);
        float roll=marker.el*.01745329252f,angle=marker.az*.01745329252f,spin=marker.fov*.01745329252f;
        V axial=right*cosf(roll)+up*sinf(roll);
        axial=norm(axial-sight*dot(sight,axial));
        V rise=norm(cross(sight,axial));
        V normal=rise*cosf(angle)-sight*sinf(angle);
        V forward=norm(cross(axial,normal));
        V side=norm(axial*cosf(spin)+forward*sinf(spin));
        forward=cross(side,normal);
        using namespace DirectX;
        XMMATRIX R{XMVectorSet(side.x,side.y,side.z,0),
                   XMVectorSet(normal.x,normal.y,normal.z,0),
                   XMVectorSet(forward.x,forward.y,forward.z,0),XMVectorSet(0,0,0,1)};
        float riseTime=Path::soft(193,208,f);
        Q target;
        auto turn=XMQuaternionSlerp(XMLoadFloat4(&take.turn),XMQuaternionRotationMatrix(R),riseTime);
        float release=Path::soft(515.6f,518.61f,f);
        V axis=norm({.224f,1.f,-.421f});
        XMVECTOR upright=XMQuaternionRotationAxis(XMVectorSet(axis.z,0,-axis.x,0),acosf(axis.y));
        XMStoreFloat4(&target,XMQuaternionNormalize(XMQuaternionSlerp(turn,upright,release)));
        V point=take.dragFrom+(aim-take.dragFrom)*riseTime;
        V launch=view.eye+V{-.194f,.078f,.499f};
        point=point+(launch-point)*Path::soft(517.f,518.24f,f);
        p.drive(stone,point,target);
    }else if(take.now==1038){
        p.release({});
        p.toss(stone,{-7.429f,2.526f,13.443f},norm({.224f,1.f,-.421f})*61.18f);
    }
}
