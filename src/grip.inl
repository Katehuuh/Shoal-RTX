struct GripPath {
    float hoop=.396f,head=.471f;
    float pitch=-.309f,yaw=-1.173f,roll=.087f;
    float x=0,z=0;
    float tilt=.478f,heading=-1.237f,bend=.411f;
};
static constexpr V rackCenter{.424f,.042f,-9.613f};
void loadPair(const GripPath& a){
    auto& p=*physics;
    take.bodies[1]=p.create(Prop::Torus,rackCenter,rotateXYZ(0,0,0),{.209f,.245f,.943f},a.hoop);
    take.bodies[0]=p.create(Prop::TestHead,rackCenter+V{.17f,.421f,.377f},
                      rotateXYZ(.226f,.87f,-.21f),swatch(0),a.head);
}
void turnPair(const GripPath& a){
    auto& p=*physics;
    float t=take.t;
    float travel=Path::soft(144.38f,147.45f,t);
    float drop=Path::soft(147.59f,149.83f,t);
    if(take.now<17989){
        V q=rackCenter+V{.17f*(1-travel)+a.x*travel,.348f+.036f*sinf(t*2.7f)-.284f*drop,.377f*(1-travel)+a.z*travel};
        float prep=Path::soft(145.41f,147.47f,t);
        p.drive(take.bodies[0],q,rotateXYZ(.226f+prep*(a.pitch-.226f),.87f+prep*(a.yaw-.87f),-.21f+prep*(a.roll+.21f)));
        return;
    }
    if(take.now==17989)p.release({});
    if(take.now==18040)take.dragFrom=actor(1,rackCenter);
    if(take.now>=18040&&take.now<20331){
        // Move only the ring with the same spring used by the mouse.
        // The red sculpt is free to slide out through the opening.
        // The contour gives the orientation of the opening. It is
        // insensitive to spin about its own axis. Preserve a little of
        // the grip's twist across that ambiguity.
#include "grip_keys.inl"
        float s=std::clamp((t+.074f-150.25f)*8.f,0.f,float(std::size(gripKeys)-1));
        int i=int(s);
        auto& A=gripKeys[i];
        auto& B=gripKeys[std::min(i+1,int(std::size(gripKeys))-1)];
        float u=s-i;
        float lift=Path::soft(150.334f,151.072f,t);
        V target=A.center+(B.center-A.center)*u;
        V point=take.dragFrom+(target-take.dragFrom)*lift;
        point.y+=(.007f+.041f*Path::soft(156.87f,157.83f,t)*(1.f-Path::soft(158.f,158.95f,t)))*lift;
        V axis=norm(A.normal+(B.normal-A.normal)*u);
        axis=norm(V{0,1,0}*(1-lift)+axis*lift);
        auto orient=XMQuaternionNormalize(XMVectorSet(axis.z,0,-axis.x,1+axis.y));
        float angle=(.12f*a.tilt+.17f*a.bend*sinf(1.47f*t)+.297f*a.heading)*lift;
        auto twist=XMQuaternionRotationAxis(XMVectorSet(0,1,0,0),angle);
        Q rotation;XMStoreFloat4(&rotation,XMQuaternionMultiply(twist,orient));
        p.drive(take.bodies[1],point,rotation);
    }
    if(take.now==20331)p.release({});
}
