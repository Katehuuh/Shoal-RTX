// The same dynamic bed drives both collisions and the shoreline mesh.
// Each active cell stores bottom height, free surface height, retained
// moisture and aeration. Heights are world-space metres.
static const float coastCell=48.0/511.0;
float4 coastRead(float2 s) {
    return coastMap.SampleLevel(linearClamp,(s/48.0+.5)*(511./512.)+(.5/512.),0);
}

float2 coastHeights(float2 s) {
    float x=s.x,z=s.y;
    float4 state=coastRead(s);
    float a=sin(.77*z+.085*x+2.10*time+.30*sin(.38*x));
    float sea=.158*a+.050*(a*a-.5)+.065*sin(1.09*z-.22*x+2.86*time)
              +.045*sin(.48*z+.32*x+1.91*time);
    // Keep the seafloor sloping beyond the full-resolution mesh.
    float fade=smoothstep(22.0,24.,max(abs(x),abs(z)));
    float sand=(2.-z)*.108+.12*sin(.68*x+.18*z)+.045*sin(1.11*z-.45*x)
               +.022*sin(x*3.25+z*2.35)+.024*cos(z*4.2+.5*x);
    if(islandShape.x>0){
        float h=(2.-z)*islandShape.y;
        if(islandShape.x==7.){
            float head=saturate((x-1.)*.0862);
            h=min(h*(1.-.496*head*head*(3.-2.*head)),1.81-head*.873+.046*sin(.866*x-.37*z));
        }
        if(islandShape.x==1.){
            float delta=saturate((z+2.)*.47);
            float shelf=.986+.214*sin(.729*x+.217*z);
            float waterline=2.19+saturate((x-4.188)*.34)*1.387-.316*sin(.517*x+1.147);
            h=lerp(h,(waterline-z)*.126*shelf,delta*delta*(3.-2.*delta));
        }
        h=min(h,min((z+islandShape.z)*.158,(47.-abs(x))*.131));
        float low=sin(x*.492+z*.184)*.052+sin(z*.77-x*.574)*.032;
        sand=max(-8.,h+low*(1.15-.48*saturate(h*2.7))+.012*sin(x*3.25+z*2.35)+.011*cos(z*4.2+.5*x));
    }
    float outer=max(smoothstep(9.3,10.,z),fade);
    float sy=lerp(state.x,sand,fade);
    // Expose dry cells to the depth buffer even outside the simulation.
    float wy=lerp(state.y-.008*(1.-smoothstep(.0005,.005,state.y-state.x)),sea,outer);
    return float2(sy,wy);
}

float3 beachVertex(float3 pos,bool ocean,out float3 normal) {
    float2 s=pos.xz;
    float2 dx=float2(coastCell,0.);
    float2 h=coastHeights(s);
    float2 du=coastHeights(s+dx)-coastHeights(s-dx);
    float2 dv=coastHeights(s+dx.yx)-coastHeights(s-dx.yx);
    pos.y=ocean?h.y:h.x;
    normal=normalize(float3(ocean?-du.y:-du.x,2.*coastCell,ocean?-dv.y:-dv.x));
    return pos;
}

// Bidirectional, non-periodic ripples. Smoothly discard frequency bands
// that fall below a pixel at low viewing angles.
float2 coastRipples(float2 xz,float dist) {
    float2 drift=xz+float2(-.11,.42)*time;
    float a=noise(drift*1.83), b=noise(drift*5.61+float2(23.8,-1.7));
    float2 p=xz+.07*float2(a,b);
    float2 m=float2( .018,-.042)*cos(dot(float2(2.6,-7.2),p)-3.4*time+3.1*a)
            +float2(-.014,-.024)*cos(dot(float2(7.7,13.3),p)+5.2*time+4.7*a);
    m+= (1.-smoothstep(15.,50.,dist))*(
          float2(.015,.021)*sin(dot(float2(14.,21.),p)+7.3*time+3.7*b)
         +float2(.009,-.017)*sin(dot(float2(-22.,46.),p)+8.7*time+6.*a));
    float2 small=xz*23.+float2(.6,-2.4)*time+.9*float2(b,a);
    m+=(1.-smoothstep(3.,16.,dist))*.046*
        (float2(noise(small),noise(small.yx+4.))-.5);
    return m;
}

// Distances to two nearest bubble seeds. The gap between them defines
// irregular liquid films. Small features are faded into the mean foam.
float2 coastBubble(float2 p) {
    float2 f=frac(p);
    float2 cell=floor(p);
    float d1=5., d2=5.;
    [unroll] for(int j=-1;j<=1;++j)
    [unroll] for(int i=-1;i<=1;++i) {
        float2 offset=float2(i,j);
        float2 rnd=float2(hash(cell+offset),hash(cell+offset+137.85));
        float2 v=offset+.12+.76*rnd-f;
        float d=dot(v,v);
        d2=min(d2,max(d,d1));
        d1=min(d1,d);
    }
    return sqrt(float2(d1,d2));
}

float3 sandShade(float3 p,float3 n,float2 uv) {
    float2 xz=p.xz;
    float4 state=coastRead(xz);
    float wet=state.z;
    float dist=length(eye-p);
    float3 view=(eye-p)/max(.001,dist);
    float shade=shadow(p,n);
    float patchiness=fbm(xz*.64);
    float coarse=noise(xz*4.6);
    float2 s=xz*.49+(.026*float2(coarse,patchiness));
    float3 grains=sandTex(s);
    float3 variation=sandTex(float2(-s.y,s.x)*.46+float2(.27,.43));
    float3 tex=lerp(grains,variation,.25+.15*patchiness);
    float3 nm=sandN(s);
    // Wind and receding water lay down discontinuous, branching ridges.
    float ridges=dot(xz,float2(3.2,32.0))+4.5*patchiness+1.7*noise(xz*1.25)+.85*coarse;
    float cover=smoothstep(.32,.68,noise(xz*.53+1.9))*(1.-smoothstep(.6,1.8,p.y))
          *(1.-smoothstep(6.,16.,dist));
    float ridge=cos(ridges)*cover;
    float small=1.-smoothstep(2.,11.,dist);
    float3 smoothNormal=n;
    n=normalize(n+float3(nm.x,0.,nm.y)*(.74-.35*wet)+float3(.012,0.,.068)*ridge);
    float shadeV=saturate(dot(view,smoothNormal));
    float rough=saturate(1.-smoothNormal.y);
    float horizonOcclusion=1.-.4*rough;
    float grain=hash(floor(xz*1040.));
    float mineral=lerp(1.,.78+.44*grain,small);
    float3 sandColor=lerp(float3(.69,.505,.32),float3(.9,.755,.535),patchiness);
    sandColor*=clamp(pow(max(tex,.01)/.71,1.48),.43,1.65);
    sandColor*=mineral*(.89+.19*coarse+.048*ridge);
    sandColor*=lerp(float3(1.,1.,1.),float3(.50,.46,.41),wet);
    float3 ambient=skyLight*(.59+.20*n.y)+float3(.082,.055,.029);
    float3 lambert=(ambient*horizonOcclusion+sunLight*shade*saturate(dot(n,sunDir)))*sandColor*.57;

    float3 h=normalize(sunDir+view);
    float3 wetN=normalize(lerp(n,smoothNormal,.83));
    float spec=pow(saturate(dot(wetN,h)),220.)*wet*.32;
    spec+=pow(saturate(dot(n,h)),34.)*.009;
    spec+=pow(grain,30.)*small*pow(saturate(dot(n,h)),100.)*.43;
    float fresnel=(.018+.78*pow(1.-shadeV,5.))*wet;
    float3 refl=reflect(-view,wetN);
    float3 skyColor=sky(float3(refl.x,abs(refl.y),refl.z));
    float3 lit=lerp(lambert,min(skyColor,3.8)*horizonOcclusion,fresnel);
    return lit+spec*sunLight*shade;
}

float3 seaShade(float3 p,float3 n,float2 uv) {
    float2 xz=p.xz;
    float4 state=coastRead(xz);
    float inside=1.-smoothstep(22.,24.,max(abs(xz.x),abs(xz.y)));
    float height=p.y-lerp((2.-p.z)*.108,state.x,inside);
    clip(height-.0005);
    float dist=length(eye-p);
    float3 v=(eye-p)/max(dist,.001);
    float2 m=coastRipples(xz,dist);
    float shade=shadow(p,n);
    float wet=smoothstep(.005,.09,height);
    float3 wn=normalize(n+float3(m.x,0.,m.y)*wet);
    float3 r=reflect(-v,wn);
    float ndv=saturate(dot(wn,v));
    float3 h=normalize(sunDir+v);
    // Refraction with a depth test to reject foreground objects.
    float2 offset=float2(wn.x,-wn.z)*min(.046,height*.085)/max(.55,v.y);
    float2 hituv=saturate(uv+offset);
    float z=depthMap.SampleLevel(pointClamp,hituv,0);
    float3 back=unproject(hituv,z);
    if(back.y>p.y+.01 || dot(p-back,v)<0) {
        hituv=uv;
        z=depthMap.SampleLevel(pointClamp,hituv,0);
        back=unproject(hituv,z);
    }
    float travel=clamp(dot(p-back,v),.001,40.);
    float3 under=sceneMap.SampleLevel(linearClamp,hituv,0).rgb;
    float luminance=saturate(sunDir.y*1.55+.24);
    float3 scatter=lerp(float3(.017,.30,.24),float3(.009,.077,.113),
                      smoothstep(.16,2.7,height));
    scatter*=.19+.45*skyLight+.14*sunLight*shade;
    float3 extinction=exp(-travel*float3(.83,.265,.225));
    // Refracted bands of light on the sand.
    float2 q=back.xz*2.6-.49*time;
    float d=sin(q.x+2.1*sin(q.y*.7+time))+cos(q.y*1.5+q.x*.38+time*.6);
    float e=sin(q.y*1.4+sin(q.x-time))+cos(q.x*1.3+q.y*.45+time*.71);
    float pools=exp(-abs(d)*9.)+exp(-abs(e)*10.);
    under*=1.+pools*shade*.60*wet*(1.-smoothstep(2.,12.,travel));
    float3 body=lerp(scatter,under,extinction);
    float facing=saturate((1.-saturate(dot(v,sunDir)*.5+.5)));
    float transmission=pow(saturate(dot(-v,sunDir)+.11),6.)*saturate(1.-dot(wn,sunDir));
    body+=float3(.045,.215,.132)*transmission*wet*shade*luminance;
    float fresnel=.022+.91*pow(1.-ndv,4.7);
    float2 mirror=uv+float2(wn.x,-wn.z)*(.034+.042*wet);
    mirror.y-=.14*p.y/max(dist,.25);
    float3 reflected=reflectionMap.SampleLevel(linearClamp,saturate(mirror),0).rgb;
    float3 fallback=sky(float3(r.x,abs(r.y),r.z));
    float edges=saturate(min(min(mirror.x,1.-mirror.x),min(mirror.y,1.-mirror.y))*16.);
    reflected=lerp(min(fallback,4.),min(reflected,4.),edges*.84);
    float3 ocean=lerp(body,reflected,fresnel);
    float sunPow=pow(saturate(dot(h,wn)),1850.);
    float glitter=pow(saturate(dot(h,wn)),200.);
    ocean+=sunLight*shade*(5.8*sunPow+.12*glitter)*(.32+.68*wet);

    // Air introduced by breaking waves and impact events rides the
    // resolved free surface. A cellular film modulates its coverage.
    float foam=state.w*inside;
    float2 trail=float2(xz.x*.97,xz.y*1.38+time*.42);
    float streak=fbm(trail*2.27);
    float2 bubbles=coastBubble(trail*17.0+1.2*float2(streak,noise(xz*6.)));
    float film=1.-smoothstep(.04,.18,bubbles.y-bubbles.x);
    float aa=saturate((dist-3.)*.115);
    float air=lerp(film,.33,aa);
    float lace=saturate(1.-height*7.5);
    float edgeFoam=lace*(.57+.33*foam);
    // A foamy edge where a breaking wave meets an obstacle.
    float rockFoam=(1.-smoothstep(.01,.19,travel))*wet*foam;
    float cluster=max(max(saturate(foam*1.16),edgeFoam),rockFoam);
    float density=smoothstep(.48,.84,cluster+1.18*(streak-.49)+.23*(air-.33));
    float whitening=density*(.67+.29*air)+.10*foam;
    float3 froth=(.43*skyLight+.59*sunLight*shade*saturate(dot(wn,sunDir)+.15))*
                float3(.89,.965,1.)*(.83+.24*streak);
    return lerp(ocean,froth,saturate(whitening)*smoothstep(.0005,.009,height));
}
