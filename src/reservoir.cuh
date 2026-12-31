// Reconstruct the free surface of the poured liquid from the particle solve.
// Both sides of the *same* surface are traversed. A ray can enter a drop,
// leave it, and then hit the reservoir where the previous drops have landed.
constexpr int liquidPitch=ReservoirPitch;
constexpr int liquidSlab=liquidPitch*liquidPitch;
constexpr float liquidInvDx=50.f;
constexpr F liquidMin={-4.40f-liquidPitch*.01f,.742f,11.38f-liquidPitch*.01f};
constexpr float liquidThreshold=1.127f;

FN void scatterFluid(unsigned k){
    if(k+params.liquidFrom>=params.granular)return;
    F x=(xyz(params.grains[k+params.liquidFrom])-liquidMin)*liquidInvDx;
    int a=int(floorf(x.x)),b=int(floorf(x.y)),c=int(floorf(x.z));
    if(a<3||a>=liquidPitch-3||b<3||b>=liquidPitch-3||c<3||c>=liquidPitch-3)return;
    x=x-F{float(a),float(b),float(c)};
    float* dest=params.density+(c*liquidPitch+b)*liquidPitch+a;
    // The compact poly6 kernel peaks at the particle centre and has a
    // continuous first derivative where it reaches zero.
    const float inv=1.f/(2.63f*2.63f);
    #pragma unroll 1
    for(int z=-2;z<=3;z++){
        float dz=x.z-z;
        #pragma unroll 1
        for(int y=-2;y<=3;y++){
            float dy=x.y-y;
            float w=1-(dz*dz+dy*dy)*inv;
            if(w<=0)continue;
            #pragma unroll
            for(int i=-2;i<=3;i++){
                float dx=x.x-i;
                float W=w-dx*dx*inv;
                if(W>0)atomicAdd(dest+z*liquidSlab+y*liquidPitch+i,W*W*W);
            }
        }
    }
}
FN float fluidDensity(F p){
    return tex3D<float>(params.densityMap,p.x+.5f,p.y+.5f,p.z+.5f);
}
// Sand and isolated droplets use the physical radius. When several
// droplets build a connected isosurface, the much smaller acceleration
// bounds keep the ray traversal from intersecting all the interior
// spheres. The any-hit program rejects even a direct centre hit.
FN void classifyFluid(unsigned k){
    if(k>=params.granular)return;
    float4 ball=params.grains[k];
    if(k>=params.liquidFrom){
        F x=(xyz(ball)-liquidMin)*liquidInvDx;
        if(fluidDensity(x)>liquidThreshold*.976f)ball.w=.000002f;
    }
    params.grainRadii[k]=ball.w;
}
extern "C" __global__ void __anyhit__droplet(){
    unsigned id=optixGetPrimitiveIndex();
    if(id>=params.liquidFrom&&params.grainRadii&&params.grainRadii[id]<.00001f)
        optixIgnoreIntersection();
}
static __noinline__ __device__ bool liquidBoundary(F eye,F d,Hit& h,float nearT,float farT){
    F pos=(eye-liquidMin)*liquidInvDx;
    F ray=d*liquidInvDx,inv=F{1/(ray.x+1e-14f),1/(ray.y+1e-14f),1/(ray.z+1e-14f)};
    F edge=(unit(float(liquidPitch-1))-pos)*inv,front=(-pos)*inv;
    float low=fmaxf(nearT,maxComponent(min3(edge,front)));
    float high=fminf(farT,-maxComponent(-max3(edge,front)));
    if(low>=high)return false;
    float t=low,v=fluidDensity(pos+ray*t)-liquidThreshold;
    // Smooth gradients for refraction, more samples near the air interface.
    #pragma unroll 1
    for(int step=0;step<284;step++){
        float t2=fminf(high,t+((v<-.987f||v>2.65f)?.0207f:.0091f));
        float w=fluidDensity(pos+ray*t2)-liquidThreshold;
        if((v>0)!=(w>0)){
            #pragma unroll 1
            for(int j=0;j<4;j++){
                float at=(t+t2)*.5f;
                float f=fluidDensity(pos+ray*at)-liquidThreshold;
                if((f>0)==(v>0)){t=at;v=f;}else {t2=at;w=f;}
            }
            h.t=t+(t2-t)*sat(v/(v-w));
            F u=pos+ray*h.t;
            // From below the surface is a wide, calm mirror.
            float width=v>0?2.61f:.88f;
            F dx={width,0,0},dy={0,width,0},dz={0,0,width};
            F n=norm(F{fluidDensity(u-dx)-fluidDensity(u+dx),fluidDensity(u-dy)-fluidDensity(u+dy),fluidDensity(u-dz)-fluidDensity(u+dz)});
            if(v>0?dot(n,d)<0:dot(n,d)>0)n=-n;
            h.geometric=n;
            // Small ripples between the falling drops break up the highlights.
            F q=u*(1.f/liquidInvDx);q.y+=params.time*1.7f;
            F bump=F{heatNoise(q*37.f),heatNoise(q*37.f+F{17.f,5.f,3.f}),heatNoise(q*37.f+F{5.f,29.f,11.f})}-unit(.5f);
            bump=bump+(F{heatNoise(q*89.f),heatNoise(q*89.f+F{7.f,3.f,19.f}),heatNoise(q*89.f+F{23.f,13.f,1.f})}-unit(.5f))*.47f;
            // Falling water is rough, a filled pool and its underside are calm.
            n=norm(n+bump*(v>0?.043f:.71f-.63f*saturamp(.69f,.96f,fabsf(n.y))));
            if(dot(n,h.geometric)<.05f)n=h.geometric;
            h.n=n;
            h.material=Glass;
            h.metal=0;h.extent=.00004f;h.rough=.034f;
            h.prev=eye+d*h.t;h.wet=1;h.flood=h.foam=0;
            h.albedo={.912f,.978f,.961f};
            return true;
        }
        if(t2>=high)return false;
        v=w;t=t2;
    }
    return false;
}
