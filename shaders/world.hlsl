cbuffer Frame : register(b0) {
    row_major float4x4 vp, invVP, lightVP;
    float3 eye; float time;
    float3 sunDir; float inHall;
    float3 sunLight; float isMirror;
    float3 skyLight; float isShadow;
    float2 pixel; float day; float exposure;
    float3 right; float simTime;
    float3 up; float underwater;
    float3 firePos; float burning;
    float4 crystal[8];
    float4 optics;
    float4 surfaceOptics;
    float4 islandShape;
};
Texture2D<float4> coastMap : register(t0);
Texture2D<float4> reflectionMap : register(t1);
Texture2D<float4> sceneMap : register(t2);
Texture2D<float> depthMap : register(t3);
Texture2D<float> shadows : register(t4);
Texture2D<float4> sandD : register(t5);
Texture2D<float4> sandNorm : register(t6);
Texture2D<float4> rockD : register(t7);
Texture2D<float4> rockNorm : register(t8);
Texture2D<float4> stoneD : register(t9);
Texture2D<float4> stoneNorm : register(t10);
Texture2D<float4> woodD : register(t11);
Texture2D<float4> woodNorm : register(t12);
Texture2D<float4> barkD : register(t13);
Texture2D<float4> barkNorm : register(t14);
Texture2D<float4> finalMap : register(t15);
Texture2D<float4> glowMap : register(t16);
Texture2D<float> finalDepth : register(t17);
Texture2D<float4> rayMap : register(t18);
SamplerState linearClamp:register(s0);
SamplerState pointClamp:register(s1);
SamplerState repeatSampler:register(s2);
SamplerComparisonState cmp:register(s3);
float3 sandTex(float2 uv){return sandD.Sample(repeatSampler,uv).rgb;}
float3 sandN(float2 uv){return sandNorm.Sample(repeatSampler,uv).rgb*2-1;}
float3 unproject(float2 uv,float depth) {
    float4 h=mul(float4(uv*float2(2,-2)+float2(-1,1),depth,1),invVP);
    return h.xyz/h.w;
}
float hash(float2 p){
    float3 h=frac(float3(p.xyx)*float3(.1031,.1030,.0973));
    h+=dot(h,h.yzx+33.33);
    return frac((h.x+h.y)*h.z);
}
float noise(float2 p){
    float2 i=floor(p),u=frac(p); u=u*u*(3-2*u);
    return lerp(lerp(hash(i),hash(i+float2(1,0)),u.x),lerp(hash(i+float2(0,1)),hash(i+1),u.x),u.y);
}
float fbm(float2 p){
    float a=0,w=.54;
    [unroll]for(int k=0;k<4;k++){
        a+=w*noise(p);
        p=mul(p,float2x2(1.63,1.21,-1.21,1.63))+11.6; w*=.48;
    } return a;
}
float3 lightCoord(float3 p){
    float3 b=mul(float4(p,1),lightVP).xyz;
    return float3(b.xy*float2(.5,-.5)+.5,b.z);
}
float shadow(float3 p,float3 n){
    float d=abs(dot(n,sunDir));
    float3 b=lightCoord(p+n*(.011+.012*(1-d))+sunDir*.004);
    float margin=max(abs(b.x-.5),abs(b.y-.5));
    if(margin>=.5||b.z>1||b.z<0)return 1;
    float vis=0;
    [unroll]for(int x=-1;x<=1;x++)[unroll]for(int y=-1;y<=1;y++){
        vis+=shadows.SampleCmpLevelZero(cmp,b.xy+float2(x,y)*(1.32/4096),b.z-.00004);
    }
    return lerp(vis/9,1,smoothstep(.454,.5,margin));
}
float3 sky(float3 dir){
    float mu=saturate(dot(dir,sunDir));
    float h=max(.0,dir.y);
    float3 zenith=lerp(float3(.018,.056,.132),float3(.038,.148,.35),day);
    float3 horizon=lerp(float3(.91,.42,.23),float3(.66,.80,.97),day);
    float3 c=lerp(zenith,horizon,exp(-h*6.4));
    float glow=pow(mu,12);
    float3 warm=lerp(float3(1,.40,.12),float3(1,.81,.56),day);
    c+=warm*(.08+glow*.52)*exp(-h*2.35);
    float2 st=dir.xz/(max(.0,dir.y)+.08);
    float2 coord=st*float2(1.06,2.1)+float2(time*.004+29.7,2.3);
    float cloud=fbm(coord*.72+fbm(coord*1.2)*.72)*.79+.21*fbm(coord*5);
    float a=smoothstep(.48,.75,cloud)*smoothstep(.0,.11,h)*.82;
    c=lerp(c,(.7+warm*.8+warm*glow*1.1)*(1-.70*smoothstep(.61,.9,cloud)),a);
    c+=warm*(pow(mu,55)*.76+pow(mu,630)*1.4+pow(mu,4000)*3.4);
    c+=float3(26,21,14)*smoothstep(.999920,.999970,mu);
    return c;
}
float3 haze(float3 c,float3 p){
    float3 v=p-eye;
    float d=length(v);
    float mu=saturate(dot(normalize(v),sunDir));
    float3 atm=lerp(float3(.83,.57,.41),float3(.60,.76,.9),day)+sunLight*(.18*pow(mu,12)+.19*pow(mu,150));
    return lerp(c,atm,1-exp(-max(0,d-2.6)*(inHall>.5?.0021:.0043)));
}
#include "coast.hlsli"

struct Input {
    float3 p:POSITION; float3 n:NORMAL; float2 uv:TEXCOORD0; float3 color:COLOR; uint mat:MATERIAL;
    float4 r0:INST0; float4 r1:INST1; float4 r2:INST2; float4 r3:INST3;
    float4 tint:TINT;
};
struct Pix {
    float4 pos:SV_POSITION;
    float3 p:POSITION; float3 n:NORMAL; float2 uv:TEXCOORD0; float3 color:COLOR; nointerpolation uint mat:MATERIAL;
    float3 local:TEXCOORD1;
    float clip:SV_ClipDistance0;
};
Pix vs(Input v) {
    Pix o;
    float3 p=v.p.x*v.r0.xyz+v.p.y*v.r1.xyz+v.p.z*v.r2.xyz+v.r3.xyz;
    float3 n=normalize(v.n.x*v.r0.xyz/max(1e-8,dot(v.r0.xyz,v.r0.xyz))+
     v.n.y*v.r1.xyz/max(1e-8,dot(v.r1.xyz,v.r1.xyz))+v.n.z*v.r2.xyz/max(1e-8,dot(v.r2.xyz,v.r2.xyz)));
    if(v.mat==11||v.mat==12)p=beachVertex(p,v.mat==12,n);
    if(v.mat==3) {
        float gust=sin(simTime*1.4+p.x*.72+p.z*.55)+.35*sin(3.43*simTime+p.z*1.4);
        p.xz+=float2(.033,.014)*gust*v.uv.y*saturate(p.y*.6);
    }
    if(v.mat==9)p.z+=.033*sin(p.x*3+simTime*2.1+p.y*2);
    o.pos=mul(float4(p,1),vp);o.p=p;o.n=n;o.uv=v.uv;o.color=v.color*v.tint.rgb;o.mat=v.mat;
    o.local=v.p;
    o.clip=isMirror>.5?p.y+.03:1;
    return o;
}
float3 tex3(Texture2D<float4> tex,float3 p,float3 w) {
    return tex.Sample(repeatSampler,p.zy).rgb*w.x+tex.Sample(repeatSampler,p.xz).rgb*w.y+tex.Sample(repeatSampler,p.xy).rgb*w.z;
}
float3 bump3(Texture2D<float4> tex,float3 p,float3 n,float3 w,float f) {
    float2 a=tex.Sample(repeatSampler,p.zy).rg*2-1;
    float2 b=tex.Sample(repeatSampler,p.xz).rg*2-1;
    float2 c=tex.Sample(repeatSampler,p.xy).rg*2-1;
    float3 grad=float3(0,-a.y,a.x)*w.x+float3(b.x,0,-b.y)*w.y+float3(c.x,-c.y,0)*w.z;
    return normalize(n+(grad-n*dot(n,grad))*f);
}
float3 surface(Pix i) {
    float3 N=normalize(i.n), base=saturate(i.color);
    float3 p=i.p,V=normalize(eye-p);
    float3 H=normalize(V+sunDir);
    float3 w=pow(abs(N),5);w/=max(.001,dot(w,1));
    float3 albedo=pow(base,2.2);
    float rough=.64,metal=0,sheen=1;
    if(i.mat>=32) {
        uint ref=(i.mat&127)-32;
        albedo=ref==29?float3(.24,.012,.026):ref==30?float3(.022,.038,.16):ref==31?float3(.024,.12,.038):
                ref==32?float3(.033,.13,.025):ref==17?float3(.14,.075,.036):float3(.51,.42,.33);
    }
    float3 t=p*.59;
    uint m=i.mat>=32?(((i.mat&127)-32)>=29?9:4):i.mat;
    float ao=1;
    if(m==1||m==13){
        float3 r=tex3(rockD,t,w);
        float det=dot(r,float3(.5,1.5,.5));
        albedo*=clamp(det*det,.26,2.5);
        N=bump3(rockNorm,t,N,w,1.13);
        float wet=(1-smoothstep(-.02,.44,p.y+noise(p.xz*6)*.092))*(1-inHall);
        rough=.74-wet*.51; albedo*=1-wet*.50;
        ao=lerp(.60,1,saturate(det));
        if(m==13)albedo*=.74;
    } else if (m==2) {
        t=p*float3(.83,1.08,.83);
        float3 r=tex3(barkD,t,w);
        albedo*=clamp(r*2.3,.32,1.65);
        N=bump3(barkNorm,t,N,w,.84);
        rough=.8;
    } else if (m==3){
        float vein=smoothstep(.1,.0,abs(i.uv.x-.5));
        albedo*=.78+.22*vein+noise(i.uv*float2(16,3))*.22;
        rough=.4;
    } else if(m==4||m==8) {
        float3 r=tex3(stoneD,t,w);
        float f=dot(r,float3(.46,1.2,.30));
        albedo*=clamp(f*f,.44,1.47);
        N=bump3(stoneNorm,t,N,w,m==4?.75:.18);
        rough=m==4?.64:.23;
        if(m==8) albedo*=lerp(.75,1.05,fbm(p.xz*4+p.y*.89));
        ao=lerp(.52,1,saturate(f));
    } else if(m==5) {
        float3 u=i.local*float3(.45,1.5,1.1)+.62;
        float3 wood=tex3(woodD,u,w);
        albedo*=clamp(dot(wood,float3(.75,1.4,.9)),.34,1.55);
        rough=.34;
    } else if(m==6) {metal=.96;rough=.16;}
    else if(m==7){rough=.245;sheen=1.6;}
    else if(m==9){albedo*=.87+.2*noise(p.xy*494);rough=.78;}
    else if(m==10){return albedo*6.2;}
    float3 R=reflect(-V,N);
    float nl=dot(N,sunDir);
    float NdotL=m==3?abs(nl):saturate(nl);
    float NdotV=saturate(dot(N,V));
    float h=saturate(dot(N,H));
    float vis=shadow(p,i.n);
    float4 rt=isMirror>.5?0:rayMap.Load(int3(i.pos.xy,0));
    if(rt.a<0&&m!=3)vis=lerp(vis,rt.r,.77);
    float sun=vis*NdotL;
    float3 F0=lerp(.04*sheen,albedo,metal);
    float a2=rough*rough*rough*rough;
    float gg=h*h*(a2-1)+1;
    float D=a2/(3.14159*gg*gg+.000001);
    float k=(rough+1)*(rough+1)*.125;
    float G=.25/max(.016,(NdotL*(1-k)+k)*(NdotV*(1-k)+k));
    float3 F=F0+(1-F0)*pow(1-saturate(dot(H,V)),5);
    float3 spec=D*G*F;
    float3 ambient=skyLight*(.34+.42*saturate(N.y*.5+.5)+.21*max(0,N.y));
    ambient+=float3(.24,.183,.118)*saturate(.6-N.y);
    if(inHall>.5) {
        ambient*=.32+.36*saturate(p.y/8);
        ambient+=float3(.102,.063,.045)*(.5+.5*N.y);
        ao*=.52+.48*smoothstep(.0,.8,min(7-abs(p.x),14-abs(p.z))+.22);
    }
    float3 diffuse=albedo*(1-metal)*(ambient*ao*.84+sunLight*sun*.84);
    if(m==3){
        float wrap=pow(saturate(dot(-V,sunDir)),4);
        diffuse+=albedo*float3(1.25,1.14,.42)*vis*(.6+wrap*3.1)*(.35+abs(nl));
    }
    float3 c=diffuse+spec*sunLight*sun;
    // Narrow pools of transmitted sunlight at the far side of the glass.
    if(inHall>.5 && (m==4||m==8) && N.y>.65){
        [unroll]for(int j=0;j<8;j++){
            float radius=crystal[j].w;
            if(radius>.02){
                float3 d=crystal[j].xyz-p;
                float t=dot(d,sunDir);
                float2 r=float2(dot(d,normalize(cross(sunDir,float3(0,1,0)))),0);
                float dist=length(d-sunDir*t)/radius;
                float lens=smoothstep(.86,.67,dist)*smoothstep(.0,.54,t/radius)*(1-smoothstep(1.7,3.8,t/radius));
                float band=exp(-19*abs(dist-.31));
                c+=albedo*sunLight*float3(.64,.90,1)*lens*(.10+1.88*exp(-16*dist*dist)+.35*band);
            }
        }
    }
    float3 incident=lerp(float3(.22,.15,.105),skyLight,smoothstep(-.32,.37,R.y));
    if(rough<.4&&m!=3) {
        float3 cloudy=float3(.28,.22,.14)+.10*noise(R.xz*7);
        float3 env=lerp(cloudy,min(2.5,sky(R)),smoothstep(-.04,.02,R.y));
        if(inHall>.5){
            float ux=atan2(R.x,R.z)*2.86;
            float arch=1-smoothstep(.29,.34,abs(frac(ux)-.5));
            float3 wall=lerp(float3(.8,.52,.33),float3(.065,.045,.03),arch*smoothstep(-.22,.12,R.y)*(1-smoothstep(.24,.5,R.y)));
            env=lerp(env,wall,(1-smoothstep(.46,.52,R.y))*smoothstep(-.25,-.16,R.y));
        }
        incident=lerp(incident,env,.94-rough);
    }
    float3 fenv=F0+(1-F0)*pow(1-NdotV,5);
    c+=fenv*incident*(1-rough*.89)*ao;
    if(burning>0){
        float3 df=firePos-p;
        float at=burning*(.96+.10*sin(time*15)+.09*sin(time*27.4))/(.28+dot(df,df));
        c+=float3(5,1.47,.37)*albedo*at*saturate(dot(N,normalize(df)));
    }
    if(m==14&&rt.w<=0){
        float3 transmitted=sky(refract(-V,N,.658));
        c=lerp(transmitted*float3(.45,.65,.79),sky(R),.06+.94*pow(1-NdotV,5));
    }
    if((m==14||m==6||m==7)&&rt.a>0)c=lerp(c,rt.rgb,rt.a);
    return c;
}
float4 ps(Pix i):SV_TARGET {
    float2 uv=i.pos.xy*pixel;
    float3 c;
    [branch]if (i.mat==11)c=sandShade(i.p,normalize(i.n),uv);
    else c=surface(i);
    return float4(haze(c,i.p),1);
}
float4 waterPS(Pix i):SV_TARGET {
    float3 c=seaShade(i.p,normalize(i.n),i.pos.xy*pixel);
    return float4(haze(c,i.p),1);
}
struct Full {float4 pos:SV_POSITION;float2 uv:TEXCOORD0;};
Full screenVS(uint id:SV_VertexID){
    Full o;
    o.uv=float2((id<<1)&2,id&2);o.pos=float4(o.uv*float2(2,-2)+float2(-1,1),1,1);return o;
}
float4 skyPS(Full i):SV_TARGET {
    return float4(sky(normalize(unproject(i.uv,1)-eye)),1);
}


float4 tracePS(Full i,out float depth:SV_Depth):SV_TARGET {
    float4 trace=rayMap.Load(int3(i.pos.xy,0));
    float3 d=normalize(unproject(i.uv,1)-eye);
    float4 clipP=mul(float4(eye+d*trace.w,1),vp);
    depth=trace.w>449?1:saturate(clipP.z/clipP.w);
    return float4(trace.rgb,1);
}
float4 bloomPS(Full i):SV_TARGET {
    float3 c=0;
    [unroll]for(int x=-2;x<=2;x++)[unroll]for(int y=-2;y<=2;y++){
        float3 v=finalMap.SampleLevel(linearClamp,i.uv+pixel*float2(x,y)*1.8,0).rgb;
        c+=max(0,min(v,9)-1.12);
    }
    return float4(c/25,1);
}
float3 film(float3 x) {
    // Smooth shoulder with enough hue remaining in the highlights.
    x=max(0,x*exposure);
    float3 y=(x*(2.51*x+.03))/(x*(2.43*x+.59)+.14);
    return pow(saturate(y),.45454);
}
float occ(float2 uv,float3 p,float3 N,float r){
    float z=finalDepth.SampleLevel(pointClamp,uv,0);
    float3 d=unproject(uv,z)-p;
    float l2=dot(d,d);
    return saturate((dot(N,d)-.004)*rsqrt(l2+.0001))*(1-saturate(l2/r));
}
float lumaMap(float3 col){return sqrt(saturate(dot(col/(1+col),float3(.25,.68,.07))));}
float3 resolveEdges(float2 uv){
    float3 m=finalMap.SampleLevel(linearClamp,uv,0).rgb;
    float a=lumaMap(finalMap.SampleLevel(linearClamp,uv+float2(-1,-1)*pixel,0).rgb);
    float b=lumaMap(finalMap.SampleLevel(linearClamp,uv+float2( 1,-1)*pixel,0).rgb);
    float c=lumaMap(finalMap.SampleLevel(linearClamp,uv+float2(-1, 1)*pixel,0).rgb);
    float d=lumaMap(finalMap.SampleLevel(linearClamp,uv+float2( 1, 1)*pixel,0).rgb);
    float low=min(min(a,b),min(c,d)),high=max(max(a,b),max(c,d));
    if(high-low<.046)return m;
    float2 g=float2(c+d-a-b,a+c-b-d);
    float2 dir=clamp(g/(min(abs(g.x),abs(g.y))+.03125*(a+b+c+d)+.008),-4,4)*pixel;
    float3 narrow=.5*(finalMap.SampleLevel(linearClamp,uv+dir*.166,0).rgb+
                      finalMap.SampleLevel(linearClamp,uv-dir*.166,0).rgb);
    float3 wide=narrow*.5+.25*(finalMap.SampleLevel(linearClamp,uv+dir*.5,0).rgb+
                                finalMap.SampleLevel(linearClamp,uv-dir*.5,0).rgb);
    float mixLum=lumaMap(wide);
    return lerp(m,mixLum<low||mixLum>high?narrow:wide,.47);
}
float4 grade(Full i):SV_TARGET {
    float2 uv=i.uv;
    float z=finalDepth.SampleLevel(pointClamp,uv,0);
    float3 p=unproject(uv,z);
    if(burning>.1||optics.x>.001){
        float4 flame=mul(float4(firePos,1),vp);
        float2 local=(uv*float2(2,-2)+float2(-1,1))*flame.w-flame.xy;
        if(flame.w>0 && distance(eye,p)>flame.w-.4 && abs(local.x)<.72 && local.y>0 && local.y<2.8){
            float strength=max(burning,optics.x)*smoothstep(0,.27,local.y)*(1-smoothstep(.3,2.8,local.y))*(1-smoothstep(.12,.72,abs(local.x)));
            float jitter=fbm(local*4-float2(.54,4.7)*time)-.5;
            float drift=fbm(local*8+float2(1.11,-5.7)*time)-.5;
            uv+=float2(.004,.002)*strength*jitter+optics.x*strength*float2(.0027*drift,.0032*jitter);
        }
    }
    float3 c=resolveEdges(uv);
    if(surfaceOptics.x>.001){
        // A thin sheet of seawater drains down the lens on surfacing.
        float3 portView=normalize(unproject(uv,.79)-eye);
        float dry=smoothstep(-.043,.053,surfaceOptics.w+.142*portView.y);
        float wet=surfaceOptics.x*lerp(.311,1.,dry);
        float2 loc=uv*float2(pixel.y/pixel.x,1.);
        loc.y-=time*.317;
        float filmHeight=fbm(loc*6.37+3.1*noise(loc*2.17));
        float2 bend=float2(noise(loc*5+4),filmHeight)-.5;
        float2 refractUV=uv+wet*float2(pixel.x/pixel.y,1)*bend*.068;
        float3 waterBlur=0.;
        [unroll]for(int k=0;k<15;k++){
            float a=k*2.399963;
            float2 s=float2(cos(a),sin(a))*float2(pixel.x/pixel.y,1)*sqrt(k+.6)*.0035*wet;
            waterBlur+=finalMap.SampleLevel(linearClamp,refractUV+s,0).rgb;
        }
        c=lerp(c,waterBlur*(1./15.)*(1.042+.098*filmHeight),wet*.78);
    }
    float3 N=normalize(cross(ddy(p),ddx(p)));
    float3 ray=p-eye;
    float d=length(ray); ray/=d;
    if(dot(N,ray)>0)N=-N;
    float rn=hash(i.pos.xy);
    if(z<.99999&&d<42){
        float occlusion=0;
        float r=.25+.04*min(10,d);
        float radius=min(.083,.54*r/d);
        [unroll]for(int k=0;k<14;k++){
            float a=2.39996*k+rn*6.28;
            float2 off=float2(cos(a)*pixel.x/pixel.y,sin(a))*radius*(k+.62)/14;
            occlusion+=occ(uv+off,p,N,r*r);
        }
        c*=lerp(max(.52,1-occlusion*.088),1,smoothstep(18,42,d));
    }
    float3 blur=0;
    [unroll]for(int j=0;j<12;j++){
        float a=j*2.39996;
        blur+=glowMap.SampleLevel(linearClamp,uv+float2(cos(a),sin(a))*pixel*(5+j*2.7),0).rgb;
    }
    c+=blur*(optics.y*(inHall>.5?.14:.067)/12);
    if(optics.y>1.18){
        // A broad lens halo around very bright emitters, after visibility.
        float3 flare=0;
        [unroll]for(int k=0;k<19;k++){
            float a=k*2.399963;
            float2 s=uv+float2(cos(a),sin(a))*float2(pixel.x/pixel.y,1)*(.034+.0046*k);
            flare+=glowMap.SampleLevel(linearClamp,s,0).rgb;
        }
        c+=flare*((optics.y-1.18)*.0032);
    }
    float mu=saturate(dot(ray,sunDir));
    if(inHall>.5&&inHall<1.5){
        float distanceFog=min(d,58.);
        float density=max(.001,-burning)*.019;
        float visibility=0;
        float3 entry=lightCoord(eye);
        float3 delta=lightCoord(eye+ray*distanceFog)-entry;
        [loop]for(int j=0;j<48;j++){
            float3 b=entry+delta*((float(j)+rn)/48);
            visibility+=shadows.SampleCmpLevelZero(cmp,b.xy,b.z-.00003);
        }
        float opacity=1-exp(-density*distanceFog);
        if(d>90.)opacity*=.125;
        float phase=.105+.51*pow(mu,3.8)+2.25*pow(mu,14);
        float3 scattered=sunLight*(visibility/48)*phase+skyLight*float3(.078,.084,.093);
        c=lerp(c,scattered,opacity);
    }
    if(inHall<.5&&surfaceOptics.w+.141*ray.y<0&&z<.999998){
        float depthFade=1-exp(-.013*min(11.0,d));
        c=lerp(c*float3(.887,1.023,1.046),float3(.014,.093,.132),depthFade);
    }else if((inHall<.5||inHall>1.5||optics.z>.5) && sunDir.y>-.025){
        float4 sun=mul(float4(eye+sunDir*95.,1),vp);
        if(sun.w>0 && mu>.45){
            float2 q=sun.xy/sun.w*float2(.5,-.5)+.5;
            float2 dist=abs(q-.5);
            float mask=saturate((.54-max(dist.x,dist.y))*18);
            float fraction=.0;
            [unroll]for(int j=0;j<13;j++){
                float2 offset=float2(cos(j*2.39996),sin(j*2.39996))*sqrt(j+.35)*.0027*float2(pixel.x/pixel.y,1);
                fraction+=step(.999998,finalDepth.SampleLevel(pointClamp,q+offset,0));
            }
            float glimmer=(.16+.84*fraction/13)*mask*smoothstep(-.025,.069,sunDir.y);
            if(islandShape.x>0.)glimmer*=.65;
            float2 r=(uv-q)*float2(pixel.y/pixel.x,1);
            c+=float3(1,.838,.544)*glimmer*(.26*exp(-10*length(r))+.38*exp(-33*length(r))+
                .15*exp(-80*abs(r.y)-6*abs(r.x)));
        }
    }
    // The thin film scatters the visible sun through moving channels.
    // The light stays anchored to the projected solar direction while
    // gravity draws the film vertically down the glass.
    if(surfaceOptics.x>.001&&sunDir.y>-.011&&inHall<.5){
        float4 center=mul(float4(eye+sunDir*62,1),vp);
        if(center.w>0){
            float2 lightUV=center.xy/center.w*float2(.5,-.5)+.5;
            float2 screen=(uv-lightUV)*float2(pixel.y/pixel.x,1);
            float light=saturate(1.0-max(abs(lightUV.x-.5),abs(lightUV.y-.5))*1.68);
            float ftime=time*.414;
            float2 warp=screen+float2(.109*fbm(6.7*screen+ftime),.065*noise(8.7*screen+ftime))-.041;
            float2 streak=warp*float2(11.83,2.7)+float2(.165*sin(ftime),-ftime);
            float a=noise(streak);
            float r=noise(streak*float2(2.07,2.1)+float2(.017,-.58)*time);
            float q=noise(streak*5.44+float2(0,-.8)*time);
            float ribbon=smoothstep(.329,.849,.618*a+.384*r+.115*q);
            float glare=exp(-19*dot(screen,screen))+.37*exp(-7*dot(screen,screen));
            float glow=exp(-30*screen.x*screen.x-6.8*screen.y*screen.y);
            float blue=smoothstep(.041,.37,sunDir.y);
            float3 sunColor=lerp(float3(1,.304,.091),float3(1,.927,.758),blue);
            float onGlass=surfaceOptics.x*sqrt(light)*smoothstep(-.186,-.017,surfaceOptics.w);
            float refract=1-smoothstep(.025,.182,abs(surfaceOptics.w));
            float bright=.943+.724*refract;
            c+=sunColor*onGlass*((.30+2.073*(1-refract))*glare+
                         (.026+1.053*ribbon*ribbon)*glow*bright);
        }
    }
    float2 q=uv-.5;
    c*=1-.35*dot(q,q);
    float3 result=film(c);
    // Keep colored speculars in gamut and lift detail near black.
    float satWeight=inHall>.5?.945:.921;
    result=lerp(dot(result,float3(.24,.70,.06)),result,satWeight);
    result=(result-.41)*1.022+.408;
    result+=(rn-.5)*.006;
    return float4(result*optics.w,1);
}
struct ParticleIn {float3 p:POSITION;float size:SIZE;float4 tint:COLOR;};
struct ParticleOut{float4 pos:SV_POSITION;float2 xy:TEXCOORD0;float4 tint:COLOR;};
ParticleOut puffVS(ParticleIn v,uint id:SV_VertexID) {
    ParticleOut o;
    float2 corner=float2(id==1||id==2||id==4?1:-1,id==2||id==4||id==5?1:-1);
    float3 off=v.size*(right*corner.x+up*corner.y);
    o.pos=mul(float4(v.p+off,1),vp);o.xy=corner;o.tint=v.tint;return o;
}
float4 puffPS(ParticleOut i):SV_TARGET {
    float r=dot(i.xy,i.xy);
    float a=saturate(1-r);
    if(i.tint.w<0){
        float spec=pow(saturate(1-2*length(i.xy+float2(.21,.32))),6.);
        return float4(i.tint.rgb*(.65+.74*a+spec*2.7),-i.tint.w*saturate(a*1.6));
    }
    return float4(i.tint.rgb,i.tint.w*a*a);
}

StructuredBuffer<float4> grains:register(t20);
struct GOut { float4 pos:SV_POSITION;float2 xy:TEXCOORD0;float3 p:TEXCOORD1;float shade:TEXCOORD2;float clip:SV_ClipDistance0; };
GOut grainVS(uint k:SV_VertexID,uint id:SV_InstanceID){
    GOut o;
    float4 g=grains[id];
    o.xy=float2(k==1||k==2||k==4?1:-1,k==2||k==4||k==5?1:-1);
    float3 r=isShadow>.5?normalize(cross(float3(0,1,0),sunDir)):right;
    float3 u=isShadow>.5?cross(sunDir,r):up;
    o.p=g.xyz+g.w*(r*o.xy.x+u*o.xy.y)*(isShadow>.5?.77:1.04);
    o.shade=.62+.52*frac(g.w*4412);
    o.pos=mul(float4(o.p,1),vp);o.clip=isMirror>.5?o.p.y:1;
    return o;
}
float4 grainPS(GOut i):SV_TARGET {
    float z=1-dot(i.xy,i.xy);clip(z);
    float3 n=normalize(right*i.xy.x+up*i.xy.y+normalize(eye-i.p)*sqrt(saturate(z)));
    float vis=shadow(i.p,n);
    float3 c=float3(.83,.58,.285)*i.shade*(skyLight*(.42+.37*n.y)+sunLight*saturate(dot(n,sunDir))*vis*.88);
    return float4(haze(c,i.p),1);
}
