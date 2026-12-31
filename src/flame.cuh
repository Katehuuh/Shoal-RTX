// Fire lives in world space. A short ray segment integrates the flame and
// smoke fields between the viewer and the first visible surface.
FN float heatNoise(F p){
    int x=__float2int_rd(p.x),y=__float2int_rd(p.y),z=__float2int_rd(p.z);
    F f={p.x-x,p.y-y,p.z-z};
    f=f*f*(unit(3)-f*2);
    float v[2];
    #pragma unroll
    for(int k=0;k<2;k++){
        int i=x+417*(z+k),j=y+133*(z+k);
        float a=hash2(i,j),b=hash2(i+1,j),c=hash2(i,j+1),d=hash2(i+1,j+1);
        v[k]=(a+(b-a)*f.x)*(1-f.y)+(c+(d-c)*f.x)*f.y;
    }
    return v[0]+(v[1]-v[0])*f.z;
}
FN float flameDistance(F p,F A,F B){
    F v=B-A;
    float t=sat(dot(p-A,v)/fmaxf(.0001f,sq(v)));
    return sqrtf(sq((p-A)-t*v-params.heatBend*(4*t*(1-t))));
}
FN F emberLight(F p,F n,F A,F B,float magnitude){
    F u=B-A;
    float a=sat(dot(p-A,u)/fmaxf(.0001f,sq(u)));
    F q=A+u*a+F{.002f,.20f,.002f}+params.heatBend*(4*a*(1-a));
    F r=q-p;float d2=sq(r);
    float flicker=.84f+.082f*sinf(params.time*25+8*a)+.098f*sinf(params.time*13.8f+p.y*5);
    float light=.511f*magnitude*flicker*(.171f+.829f*sat(dot(n,norm(r))))/(.077f+d2);
    return F{1.f,.30f,.065f}*light;
}
static __noinline__ __device__ F volumeFire(F eye,F d,float distance,F A,F B,float radius,float strength,unsigned idx,float& pass){
    F march={};
    float t=params.time;
    float size=fmaxf(.045f,fminf(radius,.69f));
    F fuel=B-A;

    F C=(A+B)*.5f+F{.22f,1.3f,.04f}*size;
    F ext=F{1.56f,3.98f,1.61f}*size+F{fabsf(fuel.x),fabsf(fuel.y),fabsf(fuel.z)}*.5f;
    F curvature=params.heatBend*saturamp(.3f,1.f,sq(fuel));
    ext=ext+max3(curvature,-curvature)*1.12f;
    F inv={1/(d.x+1e-10f),1/(d.y+1e-10f),1/(d.z+1e-10f)};
    F a=(C-ext-eye)*inv,b=(C+ext-eye)*inv;
    F low=min3(a,b),high=max3(a,b);
    float nearD=fmaxf(.005f,maxComponent(low));
    float farD=fminf(distance,-maxComponent(-high));
    if(nearD>=farD)return {};
    int N=int(fminf(params.quality>=2?87.f:63.f,fmaxf(14.f,(farD-nearD)*23.f/size)));
    float step=(farD-nearD)/N;
    float jitter=(scramble(idx+params.frame*13u)&65535u)*(1.f/65536.f);
    float start=nearD+jitter*step;
    F segment={fuel.x,fuel.y*.78f,fuel.z};

    // Shear the vertical column along a turbulent updraft.
    #pragma unroll 1
    for(int k=0;k<N;k++){
        F q=eye+d*(start+k*step);
        float u=sat(dot(q-A,segment)/fmaxf(.0001f,dot(segment,fuel)));
        F close=A+fuel*u+curvature*(4*u*(1-u));
        F local=(q-close)/size;
        float air=saturamp(.04f,1.44f,fabsf(fuel.y));
        float upright=1.f+.442f*(1.f-air)*saturamp(.29f,.95f,strength);
        float z=local.y/upright;
        float altitude=fmaxf(0,z);
        float wind=.042f+.116f*sinf(t*3.1f+q.y*2.7f);
        F drift=q*F{2.253f,1.186f,2.016f}/size+F{-.64f*t,-5.19f*t,.31f*t};
        float swirl=heatNoise(drift)-.5f;
        float shape=heatNoise(drift*2.61f+F{0,-6*t,swirl*1.41f})-.5f;
        float curl=heatNoise(drift*4.83f+F{swirl*2.3f,1.6f*shape,-1.7f*t})-.5f;
        float licks=heatNoise(drift*9.113f+F{.25f*swirl,-16*t,1.39f*curl})-.5f;
        float f=swirl+.453f*shape+.226f*curl+.194f*licks;
        float coreFlow=heatNoise(drift*F{.922f,.61f,.83f}+F{curl,.783f*swirl,licks*1.221f});
        local.x-=altitude*(wind+.294f*swirl+.071f*cosf(4.47f*t+2.17f*q.y));
        local.z-=altitude*.15f*shape;
        float r=sqrtf(local.x*local.x+local.z*local.z);
        float origin=sat(1.05f-z*.339f);
        // Flame fronts tear open with turbulent air. A long burn follows
        // the exposed bark, leaving cooler char between tongues of flame.
        float stand=saturamp(.46f,1.65f,fabsf(fuel.y));
        float patch=heatNoise(q*F{2.8f,1.7f,3.8f}-F{.27f,.92f,.34f}*t);
        float fibre=heatNoise(F{local.x*4.86f+swirl,local.y*1.6f-t*3.1f,local.z*5.1f+shape});
        float taper=.251f+.817f*coreFlow;
        float open=origin*(.413f+.159f*fibre)*taper-r+.645f*f+.364f*(patch-.5f)+.153f*(fibre-.5f);
        float tongue=.786f-r+.711f*f+.611f*(patch-.54f)+.155f*sinf(q.y*13+1.94f*t+3.42f*shape);
        float mask=open+(tongue-open)*stand;
        float base=saturamp(-.76f,-.08f,z)*saturamp(3.21f,1.1f,z);
        if(z<0)base*=saturamp(1.02f,.49f,-z);
        float edge=saturamp(-.032f,.13f,mask);
        float density=edge*(.313f+.687f*sat(mask*5.38f))*base;
        float flame=sat(.281f+.501f*edge-.127f*altitude+.372f*f+.176f*curl+.108f*(coreFlow-.5f)-.061f*stand);
        F core=mix(F{1,.067f,.002f},F{1,.289f,.047f},saturamp(.147f,.63f,flame));
        core=mix(core,F{1.f,.758f,.352f},saturamp(.661f,.948f,flame));
        float smoke=saturamp(.44f,.98f,z)*saturamp(3.42f,2.22f,z)*sat((1.12f-r+.39f*f)*2)*(.62f+.60f*f);
        float absorp=(density*2.183f+smoke*.143f)*strength;
        float opacity=1-expf(-absorp*step/size);
        float emission=(1.767f+flame*(10.741f+5.88f*stand))*density;
        float haze=.18f+.53f*sat(params.sun.y*5.7f)+.351f*saturamp(-.14f,.02f,params.sun.y);
        F color=core*emission+F{.134f,.136f,.147f}*(smoke*haze);
        march=march+color*(opacity*pass);
        pass*=1-opacity;
        if(pass<.009f)break;
    }
    return march;
}

// Return front-to-back emission and the transmittance seen by a
// background, a solid surface or a reflection in shallow water.
static __noinline__ __device__ F fireField(F origin,F d,float distance,unsigned idx,float& pass){
    F plasma={};
    if(params.hotB.w>0)
        plasma=volumeFire(origin,d,distance,xyz(params.hotA),xyz(params.hotB),params.hotA.w,params.hotB.w,idx,pass);
    for(unsigned i=0;i<params.fuelCount;i++){
        const BurningWood& log=params.firewood[i];
        if(log.b.w<.026f)continue;
        F head=xyz(log.a),tail=xyz(log.b);
        if(log.state.w>0){
            // Flames cling to the middle of a longer charred section.
            F mid=(head+tail)*.5f,half=(tail-head)*(.5f*log.state.w);
            head=mid-half;tail=mid+half;
        }
        F heat=volumeFire(origin,d,distance,head,tail,log.a.w,log.b.w,idx+127*i,pass);
        plasma=plasma+heat;
    }
    if(params.burning>.004f){
        F base=params.fire-F{0,.143f,0};
        plasma=plasma+volumeFire(origin,d,distance,base-F{.18f,0,0},base+F{.18f,0,0},.351f,params.burning,idx,pass);
    }
    return plasma;
}
