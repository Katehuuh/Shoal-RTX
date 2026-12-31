struct Landing {
    V at{-.10660172996f,1.7603441811f,-2.2346449588f};
    V speed{-.41292023683f,-.11713062472f,7.4065794941f};
    float yaw=-.15653143253f,pitch=.018526413585f;
    int kick=74;
    V impulse{3.9723916177f,56.083721485f,-37.896700576f};
    float balance=1.3660523374f;
    float turn=1.4973374927f,lift=.10366763661f,slide=-.063226401194f;
    V arm{-.69799201929f,.053561975671f,6.7039871965f};
    V hand{-.7979260571f,.33001817605f,6.5637773487f};
};
Landing landing;
void visorDrop(){
    auto& p=*physics;
    float t=take.t;
    auto& input=landing;
    if(take.now==166){
        take.bodies[0]=p.releaseRobot(input.at,input.speed,input.yaw,input.pitch);
        take.released=take.sequence=1;
    }
    // A six-tick kick at the soles during the landing. The joints, gravity
    // and friction produce the roll, second impact and final prone pose.
    if(take.now>=166+input.kick&&take.now<172+input.kick)
        p.spring(take.bodies[0],input.impulse*(1.f/6),input.balance);
    if(take.at(4.06f)){
        take.bodies[5]=p.articulatedPart(take.bodies[0],5);
        take.dragFrom=actor(5,input.arm);
    }
    if(take.between(4.06f,5.36f)){
        float u=Path::soft(4.06f,5.13f,t);
        p.lead(take.bodies[5],take.dragFrom+(input.arm-take.dragFrom)*u);
    }
    if(take.at(5.36f))p.release({.03f,-.061f,.037f});
    if(take.at(11.151f)){
        take.bodies[6]=p.articulatedPart(take.bodies[0],2);
        take.mark=actor(6,{-.613f,.147f,5.673f});
    }
    if(take.between(11.151f,12.76f)){
        float w=Path::soft(11.151f,11.637f,t)*(1.f-Path::soft(11.974f,12.458f,t));
        p.lead(take.bodies[6],take.mark+V{input.slide,input.lift,.015f}*w);
    }
    if(take.at(12.76f))p.release({});
    if(take.between(11.286f,21.32f)){
        float turn=Path::soft(11.31f,12.14f,t);
        float release=Path::soft(17.18f,21.31f,t);
        p.turnHead(take.bodies[0],input.turn*turn*(1.f-.356f*release),true);
    }
    if(take.at(21.32f))p.turnHead(take.bodies[0],0,false);
    if(take.at(15.241f))take.dragFrom=actor(5,input.arm);
    if(take.between(15.241f,20.417f)){
        float u=Path::soft(15.241f,15.856f,t),v=Path::soft(17.03f,20.423f,t);
        V point=input.hand+V{.116f,-.018f,-.086f}*v;
        p.lead(take.bodies[5],take.dragFrom+(point-take.dragFrom)*u);
    }
    if(take.at(20.417f))p.release({.04f,-.079f,.02f});
}
// The camera path uses the 70 degree vertical field measured in the
// static architecture. Avatar releases are part of the dynamic scene.
void cascade(){
    const float t=take.t;
    auto& p=*physics;
    view.day=.956f;
    view.bloom=1.281f;
    view.sunRadius=.00613f;
    if(!courtCameras.sample(view,take))throw std::runtime_error("Incomplete cascade track");
    float sky=Path::soft(8.7f,15.2f,view.eye.y);
    float narrow=Path::soft(257,293,t)*(1-Path::soft(601.f,618.f,t));
    float high=Path::soft(651.f,677.f,t)*(1-Path::soft(748.f,758.f,t));
    V sun=norm({.131f,1.f,-.414f});
    V midday=norm(V{.166f,1.f,-.371f}*(1-narrow-high)+
                  V{.049f,1.f,.137f}*narrow+V{.18f,1,-.129f}*high);
    view.sunDir=norm(sun*(1.f-sky)+midday*sky);
    view.dust=.726f-.532f*sky;
    float lit=1-Path::soft(4,6.11f,t);
    view.exposure=.554f-.338f*sky+.34f*lit;
    float low=Path::soft(4,8,t)*(1.f-Path::soft(26.5f,32.61f,t));
    view.exposure*=1-.648f*low;
    view.sunDir=norm(view.sunDir+V{-.05f*low,0,.053f*low});
    view.exposure*=1+.168f*Path::soft(45,53,t)*(1-Path::soft(69.7f,75,t));
    view.spot=Path::soft(68.9f,71.6f,t)*(27.3f-14.61f*Path::soft(620.f,663.5f,t))*(1.f-Path::soft(746.7f,750.51f,t));
    if(t>51.f){
        // Use the nearest clear height without reframing the whole scene.
        if(take.now%6==0)take.bed=p.cameraClearance(view.eye);
        take.pile+=(take.bed-take.pile)*(take.bed>take.pile?.486f:.121f);
        view.eye.y+=take.pile;
    }
    if(take.between(347.2f,355.47f)){
        float u=Path::soft(347.13f,347.97f,t)*(1.f-Path::soft(353.51f,355.2f,t));
        view.eye=view.eye+(V{.295f,9.172f,-6.102f}-view.eye)*u;
        view.forward=norm(view.forward+(Path::toward(58.3f,-29.17f)-view.forward)*u);
    }
    if(take.between(339.11f,347.09f)){
        float push=Path::soft(339.11f,340.32f,t)*(1.f-Path::soft(344.46f,347.09f,t));
        float angle=Path::soft(341.03f,344.f,t);
        V close={.547f+.181f*angle,8.729f-.29f*angle,-4.981f-.537f*angle};
        V gaze=norm(V{1.438f,8.151f,-5.848f}-close);
        view.eye=view.eye+(close-view.eye)*push;
        view.forward=norm(view.forward+(gaze-view.forward)*push);
    }
    if(take.between(132.16f,675.f)){
        float inside=1.f-Path::soft(10.47f,14.55f,view.eye.y);
        float spotlight=Path::soft(257,271,t)*(1.f-Path::soft(608.4f,635.f,t));
        view.dust=.131f+.361f*inside;
        view.spot=16.48f+16.23f*inside+31.48f*spotlight;
        view.exposure=.235f+.117f*inside;
        view.skyGain={.92f,1.f,1.091f};
        view.solarGain={.886f,.947f,1.08f};
        float zenith=Path::soft(603.f,637.f,t);
        view.sunDir=norm({.094f+.281f*zenith,1.f,-.212f-.17f*zenith});
    }
    if(t>=675.f){
        view.spot=18.2f*(1.f-Path::soft(741.61f,749.f,t));
        view.solarGain={.826f,.847f,.931f};
        view.exposure=.228f;
    }
    if(take.now<2560)visorDrop();
    if(take.at(21.33f))take.dragFrom=actor(0,{-.421f,.163f,6.01f});
    if(take.between(21.33f,22.817f)){
        float u=Path::soft(21.33f,21.607f,t)*(1.f-Path::soft(22.513f,22.817f,t));
        p.drive(take.bodies[0],take.dragFrom+(V{-.476f,.746f,6.203f}-take.dragFrom)*u,
                rotateXYZ(-1.514f+.761f*u,.473f-.174f*u,-.07f*u));
    }
    if(take.at(22.817f))p.release({-.117f,-1.146f,.017f});
    if(take.at(24.817f))take.dragFrom=actor(0,{-.531f,.167f,5.917f});
    if(take.between(24.817f,25.743f)){
        float u=Path::soft(24.817f,25.138f,t);
        V goal={-.479f,.422f+2.833f*u,5.675f-.727f*u};
        p.drive(take.bodies[0],take.dragFrom+(goal-take.dragFrom)*u,rotateXYZ(-1.43f+1.41f*u,.342f-.255f*u,.21f*u));
    }
    if(take.at(25.743f))p.release({.44f,-6.412f,.337f});
    // Two snag tests on the horizontal rail. Only the point of contact
    // and the manipulator move under control. Other joints swing freely.
    if(take.at(338.81f)){
        int body=p.releaseRobot({1.584f,7.782f,-5.735f},{-.119f,.042f,-.076f},.214f);
        take.bodies[1]=body;
        p.snag(body,5,{.852f,8.828f,-5.576f},{0,-.013f,0});
        ++take.released;
    }
    if(take.between(338.81f,353.38f)){
        float rise=Path::soft(339.1f,341.63f,t),lean=Path::soft(346.7f,350.9f,t);
        float shift=.083f*sinf(t*2.15f);
        V torso{1.414f+.156f*lean,8.025f+.253f*rise+.043f*lean,-5.946f+.219f*lean+shift};
        p.drive(take.bodies[1],torso,rotateXYZ(-.137f+.293f*lean,.641f+.823f*rise,.39f-.162f*lean));
    }
    if(take.at(353.38f)){
        p.snag(take.bodies[1],-1,{},{});
        p.release({-.87f,.62f,.35f});
    }
    if(take.at(366.17f)){
        int body=p.releaseRobot({1.078f,9.314f,-5.473f},{-.031f,-.027f,.101f},-1.566f,-3.14159265f);
        take.bodies[2]=body;
        take.bodies[3]=p.articulatedPart(body,8);
        take.bodies[4]=p.articulatedPart(body,14);
        p.snag(body,6,{1.082f,8.796f,-5.576f},{0,-.196f,.034f});
        ++take.released;
    }
    if(take.between(366.17f,376.65f)){
        float twist=Path::soft(366.17f,367.42f,t);
        p.drive(take.bodies[3],{1.076f+.458f*twist,9.231f-.302f*twist,-5.611f+.052f*sinf(t)},
                rotateXYZ(-3.14f-1.42f*twist,-1.571f,.091f));
    }
    if(take.at(376.65f))p.release({.031f,-.778f,-.352f});
    if(take.between(376.7f,381.79f)){
        float twist=Path::soft(376.71f,380.16f,t);
        V q{.124f+.583f*twist,8.056f+.881f*twist,-5.69f-.238f*twist};
        p.lead(take.bodies[4],q);
    }
    if(take.at(381.79f)){
        p.snag(take.bodies[2],-1,{},{});
        p.release({.129f,.336f,-.516f});
    }
    // The trigger is held in bursts and released when inspecting the
    // heap. The film clock schedules input, and only the solver moves bodies.
#include "cascade_cues.inl"
    constexpr int launches=int(std::size(launchFrames)),cubes=int(std::size(blockFrames));
    // The first figure and the two lift experiments have mobile wrists.
    // The denser streams use some rigid cuffs, retaining the palm mesh,
    // collision volume and combined inertia. Each saves two moving links.
    constexpr int rigidWrists=(15*(launches+2)+cubes-35000)/2;
    static_assert(rigidWrists>0&&rigidWrists<launches-1);
    static_assert(15*(launches+2)-2*rigidWrists+cubes==35000);
    if(take.sequence>0&&take.sequence<launches&&take.now==2*launchFrames[take.sequence]){
        int i=take.sequence++;
        bool joined=(i*rigidWrists/(launches-1))!=((i-1)*rigidWrists/(launches-1));
        float a=i*2.39f+.1f*t;
        float size=1.013f+.089f*Path::soft(234.f,293.f,t)+.028f*Path::soft(577.f,668.f,t)+.014f*sinf(i*.1761f);
        float depth=size*(1.464f+.026f*sinf(.717f*t));
        V origin=localToCamera(0,-.061f,depth)-V{0,1.065f*size,0};
        float yaw=atan2f(view.forward.x,view.forward.z);
        float speed=5.917f-.977f*Path::soft(167.f,690.f,t);
        V v=view.forward*speed+V{.143f*cosf(a),.299f,.158f*sinf(a)};
        if(t>94.f&&origin.y<13.75f){
            origin.x=std::clamp(origin.x,-2.371f,2.371f);
            origin.z=std::clamp(origin.z,-11.33f,11.33f);
        }
        origin.y=std::max(.157f,origin.y);
        if(t>671.5f){
            // Walk along the ridge and pitch the figures across the gap.
            v=view.forward*4.82f+V{.16f*sinf(a),.26f,.173f*cosf(a)};
        }
        float rooftop=Path::soft(661.f,683.f,t);
        float pitch=(.016f+.082f*rooftop)*sinf(a*.753f);
        yaw+=(.012f+.061f*rooftop)*cosf(2.81f*a);
        float amount=.027f+1.317f*rooftop;
        V spin=V{.641f*cosf(.733f*a),.317f*sinf(.816f*a),.641f*sinf(.521f*a)}*amount;
        v=v+V{.457f*sinf(1.71f*i),.507f*cosf(1.227f*i),.431f*sinf(.72f*a)}*rooftop;
        p.releaseRobot(origin,v,yaw,pitch,joined,size,spin);
        ++take.released;
    }
    // Two short bursts of individually coloured, colliding enamel cubes.
    if(take.between(262.5f,268.51f)){
        for(int i=0;i<cubes;++i)if(take.now==blockFrames[i]*2){
            float azimuth=atan2f(view.forward.x,view.forward.z);
            V q=localToCamera(0,.01f,1.416f);
            V direction=view.forward*(4.41f+.293f*sinf(i));
            V enamel=swatch(i+1)*.706f+V{.243f,.243f,.251f};
            int box=p.create(Prop::ColorCube,q,rotateXYZ(.035f,azimuth,.023f),enamel,.863f,
                direction+V{.238f*sinf(1.13f*i),.281f,.013f},{.16f*i,.867f*sinf(i),.053f*i});
            take.bodies[3+(i%9)]=box;
        }
    }
    if(take.between(268.77f,275.64f)){
        float u=Path::soft(268.77f,270.3f,t)*(1.f-Path::soft(273.59f,275.64f,t));
        float approach=Path::soft(270.37f,271.98f,t)*(1.f-Path::soft(273.03f,274.67f,t));
        V center{};
        for(int i=3;i<12;i++)center=center+actor(i,{0,5,-.5f});
        center=center/9;
        if(take.at(268.77f))take.last=center;
        take.last=take.last+(center-take.last)*.058f;
        V eye=take.last+V{-.153f-.48f*approach,3.126f-1.833f*approach,1.658f-.92f*approach};
        V gaze=norm(take.last+V{.01f,.167f,-.238f}-eye);
        view.eye=view.eye+(eye-view.eye)*u;
        view.forward=norm(view.forward+(gaze-view.forward)*u);
    }
}

void fountain(){
    float t=take.t;
    view.day=.91f;
    view.sunDir=norm({.145f*(1.f-2.f*Path::soft(19.8f,22.f,t)),1.f,-.123f});
    view.sunRadius=.008f;
    view.dust=.37f;
    view.spot=0;
    // Each event records film frame and elapsed emitter ticks (1/120 s).
    // Five sand pulses (including a short burst) and one water pour.
    // Time dilates within the pours. Particle count always comes from the
    // running GPU system, using the rate and physical time actually advanced.
    constexpr int cue[][2]={
        {0,0},{39,0},{52,21},{59,32},{75,56},{77,60},{81,65},{85,72},
        {89,77},{96,88},{121,123},{130,135},{135,142},{160,175},{163,178},{164,180},
        {168,185},{177,197},{180,200},{181,202},{188,210},{398,210},{401,215},{406,221},
        {428,250},{431,253},{432,255},{458,288},{472,305},{485,321},{501,340},{512,352},
        {513,354},{521,362},{522,364},{536,379},{538,383},{547,392},{593,441},{599,447},
        {1352,447},{1355,451},{1361,461},{1397,514},{1408,530},{1415,540},{1430,561},{1442,577},
        {1450,587},{1451,589},{1458,598},{1499,650},{1500,651},{1526,682},{1527,683},{1540,698},
        {2030,698},{2035,706},{2037,707},{2043,707},{2044,708},{2051,719},{2066,742},{2082,765},
        {2094,782},{2100,790},{2113,808},{2118,814},{2122,820},{2148,854},{2153,860},{2169,881},
        {2189,906},{2190,908},{2193,911},{2207,929},{2237,966},{2273,1009},{2304,1045},{2306,1047},
        {2309,1051},{2324,1067},{2325,1069},{2737,1069},{2740,1072},{2741,1074},{2759,1098},{2769,1110},
        {2792,1134},{2829,1171},{2845,1186},{2846,1188},{2849,1190},{2879,1219},{2920,1257},{2923,1260},
        {2979,1312},{2999,1330},{3033,1360},{3034,1361},{3038,1364}
    };
    auto elapsed=[&](int frame){
        if(frame<0)return 0;
        for(int i=1;i<int(std::size(cue));i++){
            int length=cue[i][0]-cue[i-1][0];
            if(frame<=cue[i][0])
                return cue[i-1][1]+((frame-cue[i-1][0])*(cue[i][1]-cue[i-1][1])+length/2)/length;
        }
        return cue[std::size(cue)-1][1];
    };
    int film=take.now/2;
    take.grainSteps=elapsed(film)-elapsed(film-1);
    pouring=take.grainSteps>0;
    // The camera carries the nozzle. Impacts with the vessels, leaves
    // and columns then determine where the grains come to rest.
    float fade=Path::soft(19.8f,22.72f,t);
    view.sunDir=norm({-.066f+.123f*fade,1.f,-.268f+.55f*fade});
    view.exposure=.898f-.554f*Path::soft(4.86f,7.27f,t)+.227f*Path::soft(20.3f,21.88f,t);
    courtCameras.sample(view,take);
    nozzle=view.eye+view.forward*.5f;
    if(t>=21.66f&&t<31.4f){
        view.sunDir=norm({.054f,1.f,-.231f});
        view.exposure=.631f;
    }else if(t>=31.4f){
        // The calibrated dimmer and exposure are evaluated from the light
        // track, with a discrete lamp switch on frame 3115.
        view.exposure=.916f;
        view.sunDir=norm({.082f,1.f,.386f});
        view.bounce={.014f,.004f,.0f,.88f};
        if(take.at(45.5f))view.liquidFrom=device->grainCount();
    }
}
