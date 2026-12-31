// The shore pickup and the blow against the anvil are two shots.
// Within each shot the controller drives the actual colliding body.
struct FlintHand {
    int lump=-1,flake=-1,fracture=-1;
    float speed=0;
    V target{};
    Q turn{};
}flint;
struct FlakeImpulse{
    float roll=-1.67f;
    V linear{.0594205f,.4232863f,-.3005196f},spin{1.1739073f,-7.8397105f,-3.6685521f};
    V separation{-.168f,.0096704f,-.0363035f};
    float bevel=-1.6015738f,kick=.0950736f;
} releaseFlake;
void flakeWash(){
    V p{};
    auto& w=view.stoneWash;
    if(flint.lump==-1||!physics->body(flint.lump,p))return;
    if(p.z>0&&p.y<.279f){
        float a=beach.sea(p.x,p.z+.258f),b=beach.sea(p.x,p.z-.258f);
        float c=beach.sea(p.x-.259f,p.z),d=beach.sea(p.x+.259f,p.z);
        float water=.25f*(a+b+c+d);
        float air=Path::soft(.016f,.131f,water-beach.ground(p.x,p.z));
        w={p.x,water,p.z,std::max(air,w.w*.956f)};
    }else w.w*=.961f;
}
void flintStudy(){
    auto& p=*physics;
    float f=take.now*.5f;
    view.fade=1;view.sunRadius=.009f;view.dust=.09f;view.day=.89f;
    view.heat=0;view.charAmount=0;view.hotA=view.hotB={};view.bounce={};
    if(take.now<346){
        if(!courtCameras.sample(view,take))throw std::runtime_error("Missing shore pickup");
        view.eye.y-=.036f;
        view.sunDir=Path::toward(-48.483f,10.94f);
        view.bloom=1.27f;
        view.solarGain={.848f,.847f,.739f};
        view.skyGain={.829f,.836f,.876f};
        view.exposure=.339f+.111f*Path::soft(32,59,f)+.457f*Path::soft(58,126,f);
        if(take.now==0){
            flint={};
            V point={3.16f,beach.ground(3.16f,2.811f)+.118f,2.811f};
            flint.lump=p.create(Prop::FlintStone,point,rotateXYZ(1.59f,-.79f,.159f));
        }
        if(take.now==287)p.body(flint.lump,take.dragFrom,&flint.turn);
        if(take.now>=287){
            float a=Path::soft(143.5f,160.f,f);
            V q=localToCamera(-.0477f,-.027f,1.584f);
            flint.target=take.dragFrom+(q-take.dragFrom)*a;
            Q aim=rotateXYZ(1.036f,-1.167f,.069f);
            Q t;XMStoreFloat4(&t,XMQuaternionSlerp(XMLoadFloat4(&flint.turn),XMLoadFloat4(&aim),a));
            p.drive(flint.lump,flint.target,t);
        }
        return;
    }
    V eye={4,beach.ground(4,-4.785f)+1.126f,-4.785f};
    view.eye=eye;
    view.forward=Path::toward(0,-47.84f);
    view.fov=60.f;
    view.sunDir=Path::toward(-84.76f,19.71f);
    view.bloom=1.08f;
    view.solarGain={1.174f,1.246f,1.351f};
    view.skyGain={1.056f,1.062f,1.104f};
    view.exposure=.411f;
    float push=Path::soft(180.994f,189.69f,f);
    float draw=Path::soft(188.39f,199.03f,f);
    float retreat=Path::soft(218,227,f);
    float z=.557f+.27f*push-.189f*draw-.019f*retreat;
    flint.target=localToCamera(.241f-.18f*push+.225f*draw,
                                 .022f-.067f*push+.107f*draw,z);
    flint.turn=rotateXYZ(.823f-.057f*draw,.046f+.121f*draw,-.112f+.112f*draw);
    if(flint.fracture>=0){
        float age=(take.now-flint.fracture)*(1.f/120);
        float recoil=releaseFlake.kick*expf(-11.47f*age);
        flint.target=flint.target+V{recoil,recoil*.184f,-recoil*.515f};
    }
    if(take.now==346){
        p.release({});p.remove(flint.lump);
        flint.lump=p.create(Prop::FlintStone,flint.target,flint.turn);
    }
    p.drive(flint.lump,flint.target,flint.turn);
}
void flintStrike(){
    auto& p=*physics;
    float speed=p.impactOnFlint();
    if(flint.fracture>=0||speed<.967f||take.now<347||take.now>454)return;
    V q;Q turn;
    if(!p.body(flint.lump,q,&turn))return;
    flint.speed=speed;flint.fracture=take.now-1;
    // Open the cleavage plane at the measured impact. Release the spall
    // with an outward component, preserving the held side of the nodule.
    p.release({});p.remove(flint.lump);
    flint.lump=p.create(Prop::FlintCore,q+V{.029f,.003f,0},turn,{.998f,.973f,.956f});
    V fracture=q+releaseFlake.separation;
    float impulse=std::clamp(speed/2.14639f,.35f,1.579f);
    Q pose=rotateXYZ(.802f,0,releaseFlake.bevel);
    XMStoreFloat4(&pose,XMQuaternionMultiply(XMQuaternionRotationAxis(XMVectorSet(1,0,0,0),releaseFlake.roll),XMLoadFloat4(&pose)));
    flint.flake=p.create(Prop::Biface,fracture,pose,{.936f,.94f,.927f},.864f,
                          releaseFlake.linear*impulse,releaseFlake.spin*impulse);
    impact(fracture,speed);
}
