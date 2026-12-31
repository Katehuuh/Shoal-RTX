// A sunlight atlas for the scattered light in the valley. It is generated
// directly from the instance hierarchy, including the masked foliage.
constexpr float skyExtent=224.f;
FN void mapCanopy(uint3 q){
    float px=(float(q.x)+.5f)/float(CanopySize)-.5f;
    float pz=(float(q.y)+.5f)/float(CanopySize)-.5f;
    F start=F{px*skyExtent,0,pz*skyExtent}+params.sun*137.f;
    unsigned id=0,ix=0,fu=0,fv=0,fd=0;
    optixTrace(params.scene,start,-params.sun,.0003f,324.f,0.f,1,OPTIX_RAY_FLAG_NONE,0,1,0,id,ix,fu,fv,fd);
    params.canopy[q.y*CanopySize+q.x]=id?start.y-params.sun.y*__uint_as_float(fd):-200.f;
}
FN float sunGap(F p){
    float shift=p.y/fmaxf(.125f,params.sun.y);
    int x=int((p.x-shift*params.sun.x)*(CanopySize/skyExtent)+CanopySize*.5f);
    int z=int((p.z-shift*params.sun.z)*(CanopySize/skyExtent)+CanopySize*.5f);
    if((unsigned)x>=CanopySize||(unsigned)z>=CanopySize)return .65f;
    return saturamp(-.14f,.22f,p.y-params.canopy[z*CanopySize+x]);
}
FN void forestAir(F ray,float distance,F& color,F& weight,Sequence& rnd){
    float t=fminf(distance,268.f);
    float forward=powf(sat(dot(ray,params.sun)),6.f);
    float visibility=0.f;
    float density=0.f;
    float j=.29f+.42f*rnd.sample();
    const int steps=23;
    F advance=ray*(t/steps);
    F p=params.eye+advance*j;
    // The lower parts of the clearing contain more moisture. The
    // short jittered integral is accumulated before the temporal resolve.
    #pragma unroll 1
    for(int i=0;i<steps;i++){
        float layer=smoothNoise(p.x*.024f+.22f,p.z*.036f);
        float mist=1-saturamp(-16.f,12.f,p.y+6.f*layer);
        float rho=.167f+mist*(.631f+1.931f*layer);
        density+=rho;
        visibility+=rho*sunGap(p);
        p=p+advance;
    }
    float daylight=saturamp(.39f,.81f,params.day);
    float tau=(.0011f+.00441f*params.dust)*density*t/steps*(1.f-.223f*daylight);
    float transmission=expf(-tau);
    float direct=visibility/fmaxf(.0001f,density);
    F daytime=F{.221f,.237f,.284f}+F{.612f,.601f,.597f}*(direct*(.646f+1.117f*forward));
    F late=F{.134f,.104f,.091f}+F{1.f,.653f,.341f}*(direct*(.422f+2.971f*forward));
    F scatter=mix(late,daytime,saturamp(.05f,.394f,params.day));
    color=color*transmission+scatter*(1-transmission);
    weight=weight*transmission;
}

// The local cascade spans 28 metres at the height of the camera. It
// includes leaves and vines with cutouts. A separate footprint around the
// sanctuary prevents crawl at the edges of the individual window shafts.
constexpr float closeWidth=28.f;
FN void mapGrove(uint3 q){
    float px=((float(q.x)+.5f)/float(CanopySize)-.5f)*closeWidth+params.canopyCenter.x;
    float pz=((float(q.y)+.5f)/float(CanopySize)-.5f)*closeWidth+params.canopyCenter.y;
    F start=F{px,0,pz}+params.sun*92.f;
    unsigned id=0,ix=0,fu=0,fv=0,fd=0;
    optixTrace(params.scene,start,-params.sun,.0003f,324.f,0.f,1,OPTIX_RAY_FLAG_NONE,0,1,0,id,ix,fu,fv,fd);
    params.nearMask[q.y*CanopySize+q.x]=id?start.y-params.sun.y*__uint_as_float(fd):-200.f;
}
FN float localGap(F p){
    float slope=p.y/fmaxf(.125f,params.sun.y);
    float x=(p.x-params.sun.x*slope-params.canopyCenter.x)*(CanopySize/closeWidth)+CanopySize*.5f-.5f;
    float z=(p.z-params.sun.z*slope-params.canopyCenter.y)*(CanopySize/closeWidth)+CanopySize*.5f-.5f;
    int ix=__float2int_rd(x),iz=__float2int_rd(z);
    if((unsigned)ix>=CanopySize-1u||(unsigned)iz>=CanopySize-1u)return sunGap(p);
    auto* a=params.nearMask+ix+iz*CanopySize;
    float u=frac1(x),v=frac1(z);
    return (saturamp(-.014f,.04f,p.y-a[0])*(1-u)+saturamp(-.014f,.04f,p.y-a[1])*u)*(1-v)
        +(saturamp(-.014f,.04f,p.y-a[CanopySize])*(1-u)+saturamp(-.014f,.04f,p.y-a[CanopySize+1])*u)*v;
}
static __noinline__ __device__ void humidAir(F ray,float distance,F& color,F& weight,Sequence& rnd){
    float s=sat(dot(ray,params.sun));
    unsigned mode=params.forestMode;
    bool indoor=mode==5;
    bool vista=mode==6;
    bool palms=mode==2;
    bool moss=mode==3;
    float g=indoor?.749f:vista?.773f:palms?.793f:moss?.781f:.731f;
    float phase=(1-g*g)*powf(fmaxf(.002f,1+g*g-2*g*s),-1.5f);
    float stop=fminf(distance,indoor?27.f:vista?219.f:88.f);
    int n=params.quality>=2?127:indoor?84:vista?88:69;
    float step=stop/n;
    float jitter=.161f+.678f*rnd.sample();
    float optical=0,solar=0;
    float amplitude=indoor?.054f:vista?.019f:palms?.027f:mode==4?.023f:.031f;
    F line=params.eye+ray*(jitter*step);
    #pragma unroll 1
    for(int k=0;k<n;k++){
        float patch=smoothNoise(line.x*.071f+.77f,line.z*.087f);
        float air=indoor?1.f:vista?.046f+.93f*(1.f-saturamp(-17.f,9.f,line.y+.83f*patch)):
                .189f+(1-saturamp(-20.f,12.f,line.y))*.801f;
        // A broken layer of low mist lies in the hollow below the
        // rising camera. Upper air stays clear above the hilltops.
        if(vista||palms||mode==4){
            float floorFog=saturamp(7.46f,-17.5f,line.y+8.29f*patch);
            float bank=expf(-.014f*(line.y+5.23f+3.26f*patch)*(line.y+5.23f+3.26f*patch));
            air=(vista?.027f:mode==4?.029f:.054f)+.763f*floorFog+.654f*bank;
            if(vista)air*=.66f+.48f*smoothNoise(line.z*.041f+.2f,line.x*.068f);
        }
        float rho=(.68f+.76f*patch)*air*step*amplitude*params.dust;
        float open=params.nearMask?localGap(line):sunGap(line);
        float ds=1.f-expf(-rho);
        solar+=ds*(1.f-optical)*open;
        optical+=(1.f-optical)*ds;
        line=line+ray*step;
    }
    F radiant=indoor?F{1.327f,.902f,.562f}:vista?F{1.267f,.796f,.416f}:F{1.084f,.825f,.583f};
    if(mode==1||mode==3)radiant={1.226f,1.105f,1.007f};
    float angular=indoor?.465f+.212f*phase:vista?.69f+.255f*phase:palms?.182f+.274f*phase:.425f+.273f*phase;
    if(vista)radiant={1.21f,.865f,.563f};
    if(moss)angular=.577f+.282f*phase;
    F ambient=indoor?F{.009f,.006f,.004f}:vista?F{.046f,.059f,.093f}:F{.038f,.049f,.073f};
    if(mode==3)ambient=F{.084f,.082f,.081f};
    if(mode==1)ambient=F{.067f,.0607f,.0541f};
    if(palms)ambient=F{.064f,.059f,.068f};
    if(vista)ambient=F{.045f,.041f,.058f};
    float transmission=1-optical;
    if(mode==4||mode==6)transmission*=.716f+.284f*saturamp(-.3f,.11f,ray.y);
    if(mode==1||mode==3){
        float f=mode==1?.281f:.408f;
        color=color*F{.89f,.834f,.85f}*f;
        weight=weight*F{.89f,.834f,.85f}*f;
    }
    if(vista||palms){
        float halo=powf(s,82.f);
        float horizon=saturamp(-.376f,.026f,ray.y);
        float glare=halo*saturamp(3.f,27.f,distance)*horizon;
        color=color*(palms?.779f:.891f)+radiant*(glare*.225f);
        weight=weight*(palms?.779f:.891f);
    }
    color=color*transmission+ambient*optical+radiant*(solar*angular);
    weight=weight*transmission;
}
