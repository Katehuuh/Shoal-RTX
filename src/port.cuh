FN F waterHaze(F d){
    float daylight=saturamp(-.102f,.501f,params.sun.y);
    float ceiling=saturamp(-.43f,.147f,d.y);
    F sea=mix({.022f,.041f,.029f},{.015f,.065f,.087f},ceiling);
    F turquoise=mix({.042f,.236f,.171f},{.019f,.175f,.367f},ceiling);
    float forward=sat(dot(d,norm(F{params.sun.x,params.sun.y+.51f,params.sun.z})));
    return mix(sea,turquoise,daylight)+F{.043f,.139f,.118f}*(powf(forward,6.f)*daylight);
}
// A flat camera port can be partially immersed. Start the primary ray
// on the outside of its glass, in the medium at that point. All other
// water interfaces are found by intersecting the displaced water mesh.
struct PortSample {
    bool wet;
    float start;
    float edge;
    float level;
};
static __noinline__ __device__ PortSample cameraPort(F d){
    PortSample port={params.underwater!=0,.045f,0.f,params.waterline};
    if(fabsf(params.waterline)>.276f)return port;
    float forward=fmaxf(.444f,dot(d,norm(params.forward)));
    float radius=.119f/forward;
    F pane=params.eye+d*radius;
    // Query the final horizontally displaced triangle, including the
    // orbit of the breaking crest. A height field alone cannot classify
    // the two sides of a near-horizontal ray at a steep waterline.
    unsigned id=0,ix=0,fu=0,fv=0,fd=0;
    optixTrace(params.scene,pane+F{0,.821f,0},F{0,-1,0},.00001f,1.642f,
               0.f,4,OPTIX_RAY_FLAG_NONE,0,1,0,id,ix,fu,fv,fd);
    if(!id)return port;
    float gap=__uint_as_float(fd)-.821f;
    port.start=radius+.000011f;
    port.level=gap;
    port.edge=1-saturamp(.00016f,.00351f,fabsf(gap));
    port.wet=gap<0;
    return port;
}

// Integrate a moving volume of millimetre air bubbles. A voxel traversal
// visits each candidate once. Positions are in world space, rising along
// +Y with a small current toward the shore. Intersections stop at the
// nearest visible surface so dry rocks never acquire a layer of bubbles.
static __noinline__ __device__ void aerate(F d,float stop,float pixel,const PortSample& port,
                                          F& light,F& throughput,float& history){
    if(!port.wet||stop<=port.start+.001f||params.waterline<-.832f)return;
    const float clock=params.seaClock;
    float storm=saturamp(3.2f,8.2f,params.surge)*(1.f-saturamp(17.f,21.f,params.surge));
    float disturbed=.059f+.843f*storm+.224f*saturamp(.455f,1.08f,params.swell);
    float localDepth=-params.waterline;
    float density=disturbed*(1.f-saturamp(.071f,.235f,localDepth));
    if(density<.006f)return;
    float length=fminf(stop,1.075f+.436f*storm);
    float cell=.068f;
    float invCell=1.f/cell;
    float drift=.032f*sinf(.84f*clock);
    F wind={drift,.233f*clock,-.226f*clock+.053f*cosf(.938f*clock)};
    F eye=params.eye-wind;
    F from=eye+d*port.start;
    int ix=__float2int_rd(from.x*invCell);
    int iy=__float2int_rd(from.y*invCell);
    int iz=__float2int_rd(from.z*invCell);
    int dx=d.x>=0?1:-1,dy=d.y>=0?1:-1,dz=d.z>=0?1:-1;
    float rx=1.f/fmaxf(1e-8f,fabsf(d.x));
    float ry=1.f/fmaxf(1e-8f,fabsf(d.y));
    float rz=1.f/fmaxf(1e-8f,fabsf(d.z));
    float tx=port.start+dx*(cell*(ix+(dx>0))-from.x)*rx;
    float ty=port.start+dy*(cell*(iy+(dy>0))-from.y)*ry;
    float tz=port.start+dz*(cell*(iz+(dz>0))-from.z)*rz;
    float at=port.start;
    #pragma unroll 1
    for(int k=0;k<45&&at<length;k++){
        unsigned h=scramble(0x4156d8d1u*unsigned(ix)^0x43f684afu*unsigned(iy)^0x8bc4e231u*unsigned(iz));
        if((h&65535u)<64191.f*density){
            unsigned bits=scramble(h+4918723u);
            F delta=F{float(ix)+.102f+.796f*float(bits&1023u)*(1.f/1024.f),
                      float(iy)+.102f+.796f*float((bits>>10u)&1023u)*(1.f/1024.f),
                      float(iz)+.102f+.796f*float((bits>>20u)&1023u)*(1.f/1024.f)}*cell-eye;
            float t=dot(delta,d);
            float size=(h>>16u)*(1.f/65536.f);
            float radius=.00161f+.00428f*size*size*size;
            float cutoff=fmaxf(.00012f,.654f*t*pixel);
            float blur=cutoff+radius*.17f*(1.f-saturamp(.16f,.473f,t));
            F offset=d*t-delta;
            float r2=sq(offset);
            if(t>port.start&&t<length&&r2<(radius+blur)*(radius+blur)){
                float r=sqrtf(r2);
                float y=delta.y+params.waterline;
                float air=saturamp(.054f,-.062f,y)*(1.f-saturamp(.26f,.945f,-y));
                air*=saturamp(length,length*.747f,t);
                float alpha=air*saturamp(radius+blur,radius-blur,r)*(.882f+.104f*size);
                if(alpha>.004f){
                    float cosine=sqrtf(fmaxf(0.f,1.f-r2/(radius*radius)));
                    F n=norm(offset/radius-d*(.061f+cosine));
                    F reflected=bounced(d,n);
                    float lighting=sat(dot(reflected,params.sun));
                    float sunset=1.f-saturamp(.079f,.354f,params.sun.y);
                    float skyward=sat(reflected.y*.66f+.42f);
                    float TIR=1-saturamp(.592f,.779f,cosine);
                    float rim=saturamp(-.13f,.61f,n.y);
                    float sunward=sat(dot(d,params.sun));
                    float silver=(.121f+1.886f*rim)*(.034f+.964f*TIR)*(.313f+.687f*skyward);
                    float flash=powf(lighting,71.f)*5.8f+powf(lighting,12.f)*.94f;
                    F spectrum=mix({.753f,.978f,1.f},{1.f,.513f,.248f},sunset);
                    F glint=spectrum*((.479f*silver+flash)*(.976f+1.48f*sunward));
                    glint=glint+F{.196f,.224f,.242f}*(TIR*skyward*.86f);
                    float trans=.186f+.397f*cosine;
                    light=mix(light,light*trans+glint,alpha);
                    throughput=throughput*(1.f-alpha*(1-trans));
                    history=fminf(history,.176f);
                    break;
                }
            }
        }
        if(tx<=ty&&tx<=tz){ix+=dx;at=tx;tx+=cell*rx;}
        else if(ty<=tz){iy+=dy;at=ty;ty+=cell*ry;}
        else{iz+=dz;at=tz;tz+=cell*rz;}
    }
}
