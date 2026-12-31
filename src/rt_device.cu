#include <optix.h>
#include <cuda_runtime.h>
#include "rt_shared.h"

extern "C" { __constant__ RayParams params; }

#define FN static __forceinline__ __device__
using F = float3;
FN F operator+(F a,F b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
FN F operator-(F a,F b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
FN F operator-(F a){return {-a.x,-a.y,-a.z};}
FN F operator*(F a,F b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
FN F operator*(F a,float b){return {a.x*b,a.y*b,a.z*b};}
FN F operator*(float b,F a){return a*b;}
FN F operator/(F a,float b){return a*(1.f/b);}
FN F unit(float a){return {a,a,a};}
FN F xyz(float4 a){return {a.x,a.y,a.z};}
FN float4 vec4(F a,float b){return {a.x,a.y,a.z,b};}
FN float dot(F a,F b){return a.x*b.x+a.y*b.y+a.z*b.z;}
FN F cross(F a,F b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
FN float sq(F a){return dot(a,a);}
FN F norm(F a){return a*rsqrtf(fmaxf(1e-14f,dot(a,a)));}
FN F mix(F a,F b,float s){return a*(1-s)+b*s;}
FN float sat(float a){return __saturatef(a);}
FN float fifth(float a){return a*a*a*a*a;}
FN F lin(F a){return {powf(sat(a.x),2.2f),powf(sat(a.y),2.2f),powf(sat(a.z),2.2f)};}
FN F min3(F a,F b){return {fminf(a.x,b.x),fminf(a.y,b.y),fminf(a.z,b.z)};}
FN F max3(F a,F b){return {fmaxf(a.x,b.x),fmaxf(a.y,b.y),fmaxf(a.z,b.z)};}
FN float maxComponent(F a){return fmaxf(a.x,fmaxf(a.y,a.z));}
FN float brightness(F a){return dot(a,{.2126f,.7152f,.0722f});}
FN F apply(RayTransform m,F xyz1){
    return {dot(xyz(m.x),xyz1)+m.x.w,dot(xyz(m.y),xyz1)+m.y.w,dot(xyz(m.z),xyz1)+m.z.w};
}
FN F vectorOnly(RayTransform m,F n){return {dot(xyz(m.x),n),dot(xyz(m.y),n),dot(xyz(m.z),n)};}
FN F applyNormal(RayTransform m,F n){
    F a=xyz(m.x),b=xyz(m.y),c=xyz(m.z);
    return norm({dot(n,cross(b,c)),dot(n,cross(c,a)),dot(n,cross(a,b))});
}
FN unsigned scramble(unsigned value){
    value ^=value>>16;value *=0x7feb352du;
    value ^=value>>15;value *=0x846ca68bu;
    return value^(value>>16);
}
struct Sequence {
    unsigned seed;
    __device__ float sample(){seed=1664525u*seed+1013904223u;return (seed>>8u)*(1.f/16777216.f);}
    __device__ F hemi(F N){
        float a=6.283185307f*sample(),r=sample();
        F U=norm(cross(fabsf(N.z)>.76f?F{0,1,0}:F{0,0,1},N));
        F W=cross(N,U);float s,c;sincosf(a,&s,&c);
        return (U*c+W*s)*sqrtf(r)+N*sqrtf(1-r);
    }
};
enum Surface:unsigned{Rock=1,Bark=2,Leaf=3,Stone=4,Wood=5,Metal=6,Paint=7,Marble=8,Cloth=9,Glow=10,Island=13,Glass=14,Palace=32};
#include "runswell.h"
#include "coast_rt.cuh"
#include "flame.cuh"
// Weathered granite as a solid texture, in metres. It has no seams and no
// stretched sides: warm grain, etched pits, small rusty lichen flecks and
// a few open joints that run through the whole block.
static __noinline__ __device__ F weathered(F v,float value,bool secondary){
    float big=heatNoise(v*1.71f+F{5.f,1.f,8.f}),mid=heatNoise(v*7.3f);
    float etched=secondary?.5f:.57f*heatNoise(v*37.f)+.43f*heatNoise(v*91.f);
    float grain=secondary?.5f:heatNoise(v*277.f);
    float fleck=secondary?.07f:saturamp(.573f,.659f,.57f*heatNoise(v*F{227.f,251.f,239.f})+.43f*heatNoise(v*F{461.f,433.f,449.f})+.19f*(mid-.5f)+.11f*(big-.5f));
    F grit=mix(F{.217f,.171f,.127f},F{.341f,.283f,.217f},sat(.09f+.71f*big+.37f*(mid-.5f)));
    F stone=grit*(value*(.71f+.37f*etched+.21f*grain));
    stone=mix(stone,F{.061f,.047f,.037f}*(.69f+.63f*grain),fleck*(.83f-.33f*saturamp(.31f,.67f,params.sun.y)));
    // Broad, soft weather stains instead of a uniform pattern.
    stone=stone*(1.f-.13f*saturamp(.54f,.73f,.61f*heatNoise(v*3.1f+F{3.f,14.f,6.f})+.39f*mid));
    float joint=heatNoise(v*.83f+F{11.3f,4.1f,8.9f})+.047f*(mid-.5f)+.011f*(etched-.5f);
    float open=(1.f-saturamp(.0023f,.0117f,fabsf(joint-.5f)))*saturamp(.39f,.53f,heatNoise(v*.57f+F{2.f,9.f,4.f}));
    stone=stone*(1.f-.81f*open);
    if(params.swell<.5f){
        // Sunset film: light granite with a warm tone. Rock that has just
        // left the wet sand or the surf is soaked, dark and brown, darkest
        // below the line where it stood. A high sun shows its own grey.
        float soaked=sat(-params.charAmount),noon=saturamp(.21f,.67f,params.sun.y);
        float line=1.f-saturamp(-.047f,.043f,v.y+.19f*(big-.5f)+.07f*(mid-.5f));
        F dry=mix(F{.843f,.771f,.697f},F{.947f,.931f,.957f},noon)*(1.f-.17f*line);
        stone=stone*mix(dry,F{.437f,.353f,.281f}*(1.f-.37f*line),soaked);
    }
    return stone;
}
// Grain that stays at the size of a few pixels. Every octave is fixed to the
// ground, two neighbours are blended while the distance changes.
static __noinline__ __device__ F sandGrain(float x,float y,float pixel){
    float level=log2f(fmaxf(.00055f,pixel)*1.63f),b=floorf(level),f=level-b;
    float s=exp2f(-b),q=2.f*s;
    float w0=1.f-f,w1=f,k=rsqrtf(w0*w0+w1*w1);
    float a=(w0*(smoothNoise(x*q,y*q)-.5f)+w1*(smoothNoise(x*s+7.3f,y*s)-.5f))*k;
    float c=(w0*(smoothNoise(y*q+31.7f,x*q)-.5f)+w1*(smoothNoise(y*s+3.1f,x*s+11.f)-.5f))*k;
    float e=(w0*smoothNoise(x*s*.71f+y*s*.63f,y*s*.71f-x*s*.63f)+w1*smoothNoise(x*s*.36f+y*s*.31f,y*s*.36f-x*s*.31f));
    return {a,c,e};
}
struct Hit{
    unsigned material;
    float t;
    F n,albedo,geometric,prev;
    float rough,metal,extent,flood,wet,foam;
};
extern "C" __global__ void __miss__scene(){optixSetPayload_0(0);}
extern "C" __global__ void __closesthit__grain(){
    optixSetPayload_0(0xffffffffu);
    optixSetPayload_1(optixGetPrimitiveIndex());
    optixSetPayload_4(__float_as_uint(optixGetRayTmax()));
}
extern "C" __global__ void __closesthit__scene(){
    float2 uv=optixGetTriangleBarycentrics();
    optixSetPayload_0(optixGetInstanceId()+1);
    optixSetPayload_1(optixGetPrimitiveIndex());
    optixSetPayload_2(__float_as_uint(uv.x));
    optixSetPayload_3(__float_as_uint(uv.y));
    optixSetPayload_4(__float_as_uint(optixGetRayTmax()));
}
FN F fetch(unsigned long long map,float u,float v,float lod){
    return xyz(tex2DLod<float4>(map,u,v,lod));
}
#include "velvet.cuh"
#include "reservoir.cuh"
#include "forest_rt.cuh"
static __noinline__ __device__ bool shadeInstance(F origin,F d,Hit& h,unsigned id,unsigned ix,unsigned fu,unsigned fv,float footprint,bool secondary);
FN bool cast(F origin,F d,Hit& h,float tmin=.00034f,float footprint=0.f,bool secondary=false,unsigned mask=255){
    unsigned id=0,ix=0,fu=0,fv=0,fd=0;
    optixTrace(params.scene,origin,d,tmin,580.f,0.f,mask,OPTIX_RAY_FLAG_NONE,0,1,0,id,ix,fu,fv,fd);
    if(params.density&&(mask&2u)&&!secondary&&liquidBoundary(origin,d,h,tmin,id?__uint_as_float(fd):580.f))return true;
    if(!id)return false;
    h.t=__uint_as_float(fd);
    if(params.digPatch.w>0.f&&(mask&4u)&&id!=0xffffffffu&&d.y<0.f&&params.objects[id-1].vertices==params.water){
        // A film too thin to see must not close the scoops like a lid. The
        // ray goes on to the sand below it.
        F q=origin+d*h.t;
        if(fmaxf(fabsf(q.x-params.digPatch.x),fabsf(q.z-params.digPatch.y))<params.digPatch.z-.03f){
            float4 film=cubicField(q.x,q.z);
            if(film.y-film.x<.0067f){
                id=0;
                optixTrace(params.scene,origin,d,tmin,580.f,0.f,mask&~4u,OPTIX_RAY_FLAG_NONE,0,1,0,id,ix,fu,fv,fd);
                if(!id)return false;
                h.t=__uint_as_float(fd);
            }
        }
    }
    if(id==0xffffffffu){
        float4 item=params.grains[ix];
        F local=origin+d*h.t-xyz(item);
        h.prev=local+xyz(ix<params.oldGrains?params.pastGrains[ix]:item);
        h.geometric=h.n=norm(local);
        h.extent=item.w;h.wet=h.flood=h.foam=h.metal=0;
        float rng=(scramble(ix)&0xffffu)/65535.f;
        if(ix>=params.liquidFrom){
            h.material=Glass;h.wet=1;h.albedo={.872f,.956f,.914f};h.rough=.043f;
        }else{
            h.material=16;
            if(params.hall<.5f&&item.w<=.006f)
                h.albedo=mix({.063f,.043f,.027f},{.227f,.182f,.137f},rng);
            else if(params.hall>.5f){
                h.albedo=mix({.473f,.337f,.162f},{.829f,.717f,.521f},rng);
                // Warm lantern colour in the corner with the basin.
                if(fabsf(item.x+4.4f)<1.3f&&fabsf(item.z-11.38f)<1.3f)h.albedo=h.albedo*mix(F{1.f,.913f,.731f},F{1.17f,.931f,.667f},saturamp(1.31f,1.13f,item.y));
            }
            else h.albedo=mix({.29f,.182f,.087f},{.79f,.682f,.472f},rng);
            h.rough=.73f;
        }
        return true;
    }
    return shadeInstance(origin,d,h,id,ix,fu,fv,footprint,secondary);
}
// Keep the material program separate so mirror, water, diffuse and primary
// paths share its machine code and use identical texture conventions.
static __noinline__ __device__ bool shadeInstance(F origin,F d,Hit& h,unsigned id,unsigned ix,unsigned fu,unsigned fv,float footprint,bool secondary){
    float v=__uint_as_float(fu),w=__uint_as_float(fv),u=1-v-w;
    const RayObject& obj=params.objects[id-1];
    const unsigned* triangle=obj.indices+3*ix;
    const RayVertex &a=obj.vertices[triangle[0]],&b=obj.vertices[triangle[1]],&c=obj.vertices[triangle[2]];
    const RayVertex &a_=a,&b_=b,&c_=c;
    F local=a.pos*u+b.pos*v+c.pos*w;
    F last=local;
    if(obj.previousShape && !secondary){
        const auto* old=obj.previousShape;
        last=old[triangle[0]].pos*u+old[triangle[1]].pos*v+old[triangle[2]].pos*w;
    }
    h.prev=apply(obj.prev,last);h.extent=obj.param;
    F normal=norm(a.normal*u+b.normal*v+c.normal*w);
    F N=applyNormal(obj.world,normal);
    h.geometric=N;h.n=N;
    unsigned mat=a.mat&127;
    h.material=mat;h.rough=.52f;h.metal=0;h.flood=h.wet=h.foam=0;
    float x=a.u*u+b.u*v+c.u*w,y=a.v*u+b.v*v+c.v*w;
    if(mat>=Palace){
        unsigned index=mat-Palace+((a.mat&256u)?96u:0u);
        const RayMaterial& m=params.materials[index];
        float lod=secondary?3.5f:1.f;
        if(!secondary){
            F e1=vectorOnly(obj.world,b.pos-a.pos),e2=vectorOnly(obj.world,c.pos-a.pos);
            float det=fabsf((b.u-a.u)*(c.v-a.v)-(c.u-a.u)*(b.v-a.v));
            float texel=sqrtf(det*rsqrtf(fmaxf(1e-16f,sq(cross(e1,e2)))));
            float spread=footprint*h.t*m.pixelWidth*texel;
            lod=log2f(fmaxf(.75f,spread*rsqrtf(fmaxf(.10f,fabsf(dot(N,d))))))-.40f;
        }
        F base=m.color;
        if(m.colorMap)base=base*fetch(m.colorMap,x,y,lod);
        h.albedo=lin(base);
        h.rough=m.rough;
        h.metal=m.metal;
        // The second atrium has a different material bank, selected by
        // bit 8. Its supplier gives height, specular and coverage textures.
        if(index>=96){
            unsigned type=index-96;
            float spec=m.roughMap?fetch(m.roughMap,x,y,lod).x:0;
            if(type==3||type==4){
                h.material=Leaf;
                h.rough=.52f;
                h.albedo=h.albedo*(params.granular?F{.338f,.325f,.442f}:F{.73f,.87f,.82f});
                return true;
            }
            if(type==17||type==0||type==15){
                h.rough=type==15?.141f:.284f;
                h.metal=type==15?.862f:.63f;
                h.albedo=mix(h.albedo,F{.318f,.279f,.215f},type==15?.49f:.25f);
                if(type==15){
                    float metal=spec*.317f+brightness(h.albedo);
                    h.albedo=F{.098f,.094f,.092f}*(.46f+.91f*metal);
                    if(params.granular)h.albedo=h.albedo*F{.469f,.538f,.641f};
                    h.metal=params.granular?.792f:.972f;h.rough=params.granular?.33f:.237f;
                    h.wet=-3.f;
                }
            }else if(type>=18&&type<=23){
                float yellow=saturamp(.081f,.268f,fminf(base.x,base.y)-base.z*.71f);
                F pigment=h.albedo*F{.636f,.701f,.686f};
                h.albedo=mix(pigment,h.albedo*F{1.293f,1.103f,.83f},yellow);
                if(params.granular){
                    F silk=unit(brightness(h.albedo))*F{1.09f,1.018f,.953f};
                    h.albedo=mix(h.albedo,silk,.259f)*F{.952f,.817f,.911f};
                }
                h.rough=.82f-.39f*yellow;
                h.metal=.293f*yellow;
                if(a.mat&512u){
                    // The waxed red backing has a broad white fibre lobe.
                    // Dark, tightly woven sections expose less gilding.
                    float gilding=saturamp(.037f,.207f,base.y-base.z*.77f);
                    float yarn=saturamp(.151f,.489f,base.x);
                    F dye=F{.112f,.0047f,.0095f}*(.395f+.863f*yarn);
                    F gold=lin(base)*F{.516f,.478f,.438f};
                    h.albedo=mix(dye,gold,gilding);
                    h.albedo=h.albedo*(.86f+.14f*yarn);
                    h.metal=.312f*gilding;h.rough=.787f-.447f*gilding;
                    h.wet=-2.f;
                }
                if(!secondary){
                    float grazing=fifth(1-sat(fabsf(dot(d,N))));
                    h.albedo=h.albedo*(1.f+.29f*grazing);
                }
            }else if(type==24){
                // Faded vermilion, lime deposits and glazed barrel tiles.
                h.albedo=mix(h.albedo*F{.49f,.543f,.691f},unit(brightness(h.albedo)*.545f),.55f);
                h.rough=.639f;
            }else if(type==5&&params.canopy&&
                    (fabsf(local.x)>10.36f*2.2f||fabsf(local.z)>17.54f*2.2f||local.y<-.53f*2.2f)){
                // Broad exterior faces need a planar normal up to the
                // edge. Interpolating across a corner rounds the entire wall.
                F geometric=norm(vectorOnly(obj.world,cross(b.pos-a.pos,c.pos-a.pos)));
                if(dot(geometric,N)<0.f)geometric=-geometric;
                N=geometric;h.n=h.geometric=N;
                float age=secondary?.42f:smoothNoise(.16f*local.x+.083f*local.y,local.z*.219f);
                h.albedo=mix(h.albedo,unit(brightness(h.albedo)),.42f)*F{.544f,.526f,.541f}*(.791f+.104f*age);
                h.rough=.861f;
            }else if(type==13){
                // Polished volcanic stone at the octagonal basin. The
                // rounded edge reflects its own moving light sources.
                float polished=saturamp(1.05f,1.31f,origin.y+h.t*d.y);
                h.metal=.224f+.157f*polished;
                h.rough=.523f-.287f*polished;
                h.albedo=h.albedo*F{.644f,.548f,.496f};
                if(params.granular){
                    F pt=origin+d*h.t;
                    float basin=hypotf(pt.x+4.40f,pt.z-11.38f);
                    if(basin<.584f&&pt.y<1.357f&&pt.y>.98f){
                        // Rain-worn limestone. Keep the grain of the
                        // stone continuous across the bevel and wall UVs.
                        F t=norm(cross(fabsf(N.y)>.9f?F{1,0,0}:F{0,1,0},N));
                        F b=cross(N,t);
                        float s=pt.x*19.4f+pt.z*26.73f+pt.y*3.23f;
                        float r=pt.y*32.67f-pt.z*8.116f+pt.x*7.051f;
                        float noise=octave(s,r);
                        float grit=smoothNoise(6.7f*s,6.767f*r);
                        float inclusion=saturamp(.414f,.24f,noise+.169f*(grit-.5f));
                        float mineral=.414f+.725f*noise+.268f*grit-.29f*inclusion;
                        h.albedo=h.albedo*F{1.41f,1.508f,1.493f}*mineral;
                        h.rough=.52f-.221f*noise;
                        h.metal=.057f;
                        if(!secondary){
                            float u=octave(s+.116f,r)-octave(s-.116f,r);
                            float v=octave(s,r+.116f)-octave(s,r-.116f);
                            h.n=norm(N+(t*u+b*v)*.939f);
                        }
                    }else h.albedo=h.albedo*F{1.153f,1.207f,1.179f};
                }
            }else if(type==11){
                h.albedo=h.albedo*F{.934f,.947f,.961f};
                h.rough=fmaxf(.235f,.656f-.428f*spec);
            }else{
                h.albedo=h.albedo*F{.914f,.926f,.944f};
                h.rough=fmaxf(.317f,.743f-.52f*spec);
            }
            if(!secondary&&(m.normalMap||type==24||(type>=18&&type<=23))){
                F T=vectorOnly(obj.world,a.color*u+b.color*v+c.color*w);
                T=norm(T-N*dot(T,N));
                F B=cross(N,T)*(a.mat&128?-1.f:1.f);
                auto map=m.normalMap?m.normalMap:m.colorMap;
                float px=exp2f(fminf(4.f,fmaxf(0,lod)))/m.pixelWidth;
                float gx=fetch(map,x-px,y,lod).x-fetch(map,x+px,y,lod).x;
                float gy=fetch(map,x,y-px,lod).x-fetch(map,x,y+px,lod).x;
                float k=type==24?.646f:type>=18?.155f:type==11?.444f:(type==5&&params.canopy)?.813f:1.72f;
                h.n=norm(h.n+(T*gx+B*gy)*k);
            }
            return true;
        }
        if(!secondary){
            if(m.roughMap&&index<80)h.rough*=fetch(m.roughMap,x,y,lod-1).x;
            if(m.normalMap){
                F T=vectorOnly(obj.world,a.color*u+b.color*v+c.color*w);
                T=norm(T-N*dot(T,N));
                F B=cross(N,T)*(a.mat&128?-1.f:1.f);
                F q=fetch(m.normalMap,x,y,lod)*2-unit(1);
                h.n=norm((T*q.x+B*q.y)*.86f+N*fmaxf(q.z,.18f));
            }
        }
        if((index==0||index==16||index==3)&&!params.canopy){
            float upper=saturamp(7.21f,12.f,local.y*.454545f);
            h.albedo=mix(h.albedo,F{.47f,.424f,.351f},.106f+.19f*upper);
            h.rough=fmaxf(.49f,h.rough);
        }
        if(index==11){h.rough=.21f;h.albedo={.068f,.061f,.05f};}
        if(index==12){h.material=Glow;h.albedo={1,.53f,.18f};}
        if(index==14){h.rough=.16f;h.albedo={.026f,.032f,.037f};}
        if(!params.canopy&&local.y>15.34f*2.2f&&(index==16||index==8||index==3)&&fabsf(N.y)>.75f){
            float row=floorf(local.x*.93f),f=local.x*.93f-row;
            float w=local.z*1.76f+row*.457f;
            float lip=fabsf(frac1(w)-.5f)*2.f;
            float grain=octave(local.z*6.37f,local.x*7.77f);
            float l=.18f+.13f*smoothNoise(row,floorf(w))+.095f*(grain-.46f);
            float seam=.63f*saturamp(.86f,1.f,lip)+.54f*saturamp(.86f,.99f,f);
            h.albedo=F{1.04f,.953f,.957f}*(l*(1.f-sat(seam)));
            h.n=norm(N+F{.178f*f,0,.423f*sinf(w*6.283185f)});
            h.rough=.66f;
        }
        if(index==26){
            float patina=secondary?.63f:octave(local.x*7.7f+local.y*6.2f,local.z*7.3f);
            float aged=saturamp(.37f,.66f,patina);
            h.albedo=mix(h.albedo,unit(brightness(h.albedo)),.786f+.212f*aged)*
                    F{.81f,.86f,1.03f}*(.30f+aged*.55f);
            h.rough=.69f;
        }
        if((index==16||index==8)&&params.canopy){
            F p=local*(1.f/2.2f);
            if(fabsf(p.x)>8.06f||p.z< -17.51f||p.z>15.5f||p.y>16.8f){
                F aged=fetch(params.materials[3].colorMap,x*1.721f,y*1.86f,lod);
                float y0=smoothNoise(p.z*.19f+p.x*.18f,p.y*.19f);
                F value=mix(h.albedo,lin(aged)*F{.745f,.759f,.78f},.23f);
                h.albedo=mix(value,F{.276f,.268f,.25f},.29f)*(.188f+y0*.098f);
                h.rough=.832f;
            }
        }
        if(index==19){
            // A rough stone matrix interrupted by pits and worn, smoother patches.
            float detail=fetch(params.materials[52].colorMap,x*4.5f,y*4.5f,lod+.7f).y;
            float patina=sat((.40f-detail)*5.f);
            h.albedo=h.albedo*(1.f-.60f*patina)*F{1.11f,1.076f,1.03f};
            h.rough=fmaxf(.26f,.12f+h.rough*.59f-.073f*patina);
        }
        if(index>=29&&index<32){
            h.rough=.84f;h.albedo=h.albedo*.96f;
            if(index==29)h.albedo=h.albedo*F{1.05f,.32f,1.26f};
            if(index==30)h.albedo=h.albedo*F{.69f,.46f,1.45f};
            if(index==31)h.albedo=h.albedo*F{.61f,.65f,.73f};
            F place=local*(1.f/2.2f);
            if(place.y<3.51f&&fabsf(place.z)<7.96f){
                float a=fmodf(place.z+8.13f,4.f)-2.f;
                float b=place.y-1.81f;
                float angle=atan2f(b,a);
                float r=hypotf(a,b);
                float embroidery=0;
                if(r<.83f){
                    float petal=cosf(17.f*angle+.48f*sinf(36*r));
                    float inner=cosf(8.f*angle-.4f*cosf(r*26));
                    float edge=1-saturamp(.007f,.017f,fabsf(r-.56f+.06f*petal));
                    float band=1-saturamp(.002f,.011f,fabsf(r-.68f+.033f*petal));
                    float flower=1-saturamp(.015f,.024f,fabsf(r-.34f-.098f*inner));
                    float stitch=saturamp(.015f,.03f,r-.063f)*saturamp(.25f,.184f,r)*sat(.55f+petal);
                    embroidery=sat(edge+band+flower+stitch);
                }
                if(place.y<.29f)embroidery=fmaxf(embroidery,sat(1.f-55.f*fabsf(.166f+.044f*sinf(35*a)-place.y)));
                h.albedo=mix(h.albedo,F{.51f,.304f,.077f},embroidery);
                h.metal=embroidery*.39f;h.rough-=embroidery*.34f;
            }
        }
        if(index==32)h.material=Leaf;
        if(index>=56&&index<75){
            float patina=secondary?.5f:octave(local.x*.72f+local.y*.64f,local.z*.82f-local.y*.49f);
            float exposed=saturamp(1.63f,4.1f,fminf(fabsf(local.x),fabsf(local.z)));
            float moss=saturamp(.275f,.694f,patina)*sat(.46f+.58f*N.y);
            float stain=sat(.71f*exposed+.29f*moss);
            float grit=secondary?.44f:smoothNoise(local.x*7.f+local.y*3.f,local.z*7.f);
            F lichen=F{.034f,.062f,.007f}*(.32f+patina+.58f*grit);
            h.albedo=mix(h.albedo*F{.719f,.696f,.568f},lichen,sat(stain*1.05f));
            if(params.canopy&&!params.forestMode){
                float path=smoothNoise(1.84f*local.x+1.29f*local.y,local.z*1.72f);
                float fleck=smoothNoise(5.56f*local.x+4.08f*local.y,5.013f*local.z);
                float step=sat((4.3f-fminf(fabsf(local.x),fabsf(local.z)))*1.37f);
                float shoot=saturamp(.356f,.73f,.52f*grit+.29f*path+.19f*fleck);
                F leaf=F{.065f,.082f,.024f}*(.337f+1.875f*path);
                h.albedo=mix(h.albedo*F{1.024f,.871f,.822f},leaf,shoot*(.84f-.39f*step));
                h.albedo=h.albedo*F{1.116f,1.044f,1.f}*(.67f+.835f*fleck);
                if(index==68||index==69)h.albedo=mix(h.albedo,F{.167f,.114f,.064f}*(.56f+.98f*grit),.426f);
            }
            h.rough=fmaxf(.571f,h.rough);
        }
        if(index==78){
            float fleck=secondary?.5f:octave(local.x*1.43f,local.z*1.43f);
            float mask=saturamp(.28f,.695f,smoothNoise(local.x*.076f,local.z*.076f));
            h.albedo=mix(h.albedo*F{.72f,.72f,.47f},F{.049f,.077f,.011f},.385f+.456f*mask)*(.76f+.59f*fleck);
            h.rough=.95f;
        }
        if(index>=80){
            h.material=Leaf;
            h.albedo=h.albedo*lin(obj.tint)*F{.648f,.894f,.729f}+F{.008f,.0164f,.0062f};
            h.albedo=mix(h.albedo,unit(brightness(h.albedo)),.067f);
            if(params.canopy&&!params.forestMode)h.albedo=mix(h.albedo,unit(brightness(h.albedo)),.041f)*F{1.017f,.989f,.683f};
            h.rough=.42f;
        }
        if(index>=75&&index<=77){
            h.rough=.81f;
            float age=secondary?.38f:octave(local.y*9.f+local.x*14.f,local.z*8.9f);
            h.albedo=h.albedo*(.75f+age*.54f);
        }
        if(index>=34&&index<42){
            float wet=1-saturamp(.05f,.52f,origin.y+h.t*d.y);
            F rough=fetch(m.roughMap,x,y,lod);
            h.albedo=mix(h.albedo,unit(brightness(h.albedo)),.46f)*(.66f+.48f*rough.x)*(1-.324f*wet);
            h.albedo=h.albedo*lin(obj.tint);
            h.rough=fmaxf(.17f,rough.y*(1-.58f*wet));
            if(params.hall<.5f&&params.strand==0){
                // Scanned boulders keep their relief and the soft shading of
                // the scan. Colour and fine structure come from the granite.
                float zoom=sqrtf(fmaxf(.0001f,sq(xyz(obj.world.x))));
                F v=local*zoom;
                float scan=saturamp(.0f,.47f,brightness(lin(base)));
                F hue=lin(obj.tint);
                h.albedo=weathered(v,(.61f+.57f*scan)*(.57f+.47f*rough.x)*(.53f+.47f*brightness(hue)),secondary)*(1.f-.46f*wet);
                h.rough=.83f-.51f*wet;
                if(!secondary){
                    float near=1.f-saturamp(2.f,13.f,h.t);
                    F pit={heatNoise(v*61.f)-.5f,heatNoise(v*61.f+F{17.f,3.f,29.f})-.5f,heatNoise(v*61.f+F{7.f,31.f,13.f})-.5f};
                    h.n=norm(h.n+pit*(.59f*near));
                }
            }
            h.wet=wet;h.material=Rock;
        }
        return true;
    }
    h.albedo=lin((a.color*u+b.color*v+c.color*w)*obj.tint);
    if(mat==17){weave(h,x,y,footprint,N,d,secondary);return true;}
    if(mat==11||mat==12){
        float4 wet=cubicField(x,y);
        F point=origin+d*h.t;
        float bounds=saturamp(22,24,fmaxf(fabsf(x),fabsf(y)));
        float bed=(1-bounds)*wet.x+bounds*(params.strand?strand::bank(x,y,params.strand):(2.f-y)*.108f);
        h.wet=wet.z;h.foam=wet.w*(1-bounds);
        h.flood=(mat==12)?fmaxf(0,point.y-bed):fmaxf(0,(y>9.6f?params.tide:wet.y)-point.y);
        // Only the water that really stands on the sand counts in a scoop.
        if(obj.param==21.f)h.flood=fminf(h.flood,fmaxf(0.f,wet.y-wet.x-.003f));
        if(mat==12){h.rough=.08f;return true;}
        if(mat==11){
            const auto& sand=params.materials[50];
            float low=octave(x*.74f,y*.61f),dither=smoothNoise(6*x,6*y);
            float s=x*.48f+.023f*low,t=y*.48f+.025f*dither;
            float lod=secondary?3.8f:log2f(fmaxf(.75f,footprint*h.t*885.f*rsqrtf(fmaxf(.13f,fabsf(dot(d,N))))))-.61f;
            F color=fetch(sand.colorMap,s,t,lod);
            F lightColor=fetch(sand.colorMap,-t*.58f,s*.58f,lod+.4f);
            F pigment=mix(color,lightColor,.39f);
            float l=dot(pigment,F{.4f,.42f,.18f});
            float a=.928f+.149f*low+.361f*(l-.63f);
            float cross=smoothNoise(x*1.47f-y*.186f,y*1.61f+.33f*x);
            float joint=octave(x*.946f+2.22f,y*1.516f);
            float ridge=27.87f*x+3.6f*y+6.48f*low+3.276f*cross+1.114f*joint;
            float ridges=sinf(ridge)+.253f*sinf(2*ridge-.536f);
            float cover=saturamp(.256f,.757f,smoothNoise(x*.554f+.25f,y*.401f+5.9f)+.314f*(joint-.42f));
            cover*=(1-saturamp(6,22,h.t))*(1-.66f*wet.z)*saturamp(-.25f,.53f,point.y);
            if(params.strand){
                // Wind scours small isolated patches. The high ridges
                // remain visible only on the lip of a wind shadow.
                float ripple=37.95f*x+8.8f*y+12.54f*joint+5.73f*cross+1.6f*dither;
                float age=octave(x*.665f+1.58f,y*.716f-1.11f);
                cover*=.057f+.239f*saturamp(.531f,.784f,age);
                ridges=sinf(ripple)+.29f*sinf(ripple*2.f+1.22f);
                if(params.strand==8){
                    float bedform=36.4f*x-11.35f*y+6.46f*joint+1.589f*age+2.993f*dither;
                    float ridged=saturamp(.219f,.761f,age+.203f*(cross-.5f));
                    cover=ridged*.461f*saturamp(.33f,.889f,point.y)*(1-saturamp(7.7f,25.f,h.t));
                    ridges=sinf(bedform)+.419f*sinf(2*bedform-1.11f);
                }
                if(params.strand>=10){
                    // Dry wind ripples, a hand's width apart. Crests are
                    // sharper than the troughs and fork around soft spots.
                    float wander=octave(x*.83f+4.1f,y*.57f-2.3f),kink=smoothNoise(2.31f*x+.9f,1.67f*y);
                    float phase=71.6f*x+8.7f*y+20.7f*wander+5.9f*kink+1.9f*smoothNoise(6.1f*x-2.3f,3.7f*y);
                    float worn=octave(x*.417f-3.7f,y*.391f+1.9f)+.27f*(kink-.5f);
                    cover=(.07f+.93f*saturamp(.33f,.61f,worn))*(.47f+.53f*smoothNoise(3.9f*x+1.7f,5.3f*y-.6f))*(1-saturamp(8.f,27.f,h.t))*(1-wet.z)*saturamp(.12f,.61f,point.y)*(params.strand==13?0.f:params.strand==11?.43f:1.f);
                    ridges=cosf(phase)+.38f*cosf(2*phase+.41f);
                }
            }
            if(params.strand==0&&params.hall<.5f){
                // Narrow wind ripples in loose patches between smooth sand.
                float wander=octave(x*.71f+4.1f,y*.53f-2.3f),kink=smoothNoise(2.11f*x+.9f,1.57f*y);
                float phase=8.3f*x+61.7f*y+19.3f*wander+5.7f*kink+1.9f*smoothNoise(3.7f*x,5.9f*y-2.3f);
                float worn=octave(x*.393f-3.7f,y*.371f+1.9f)+.27f*(kink-.5f);
                cover=(.07f+.93f*saturamp(.33f,.57f,worn))*(.53f+.47f*smoothNoise(5.3f*x+1.7f,3.9f*y-.6f))*(1-saturamp(7.f,25.f,h.t))*(1-(params.swell<.5f?.47f:1.f)*wet.z)*saturamp(.12f,.47f,point.y);
                ridges=cosf(phase)+.38f*cosf(2*phase+.41f);
                if(params.swell<.5f){
                    // The evening beach is rippled nearly everywhere. The low
                    // sun leaves the troughs dark.
                    float dry=saturamp(.12f,.43f,point.y)*(1.f-.61f*wet.z)*(1-saturamp(9.f,31.f,h.t));
                    cover=fminf(1.f,cover+dry*(.31f+.49f*saturamp(.27f,.61f,worn)));
                    a*=1.f-.43f*cover*sat(-.71f*ridges+.13f);
                }
            }
            float capillary=1-saturamp(.017f,.193f,point.y-params.tide);
            h.wet=fmaxf(wet.z,.713f*capillary);
            F base=mix({.295f,.225f,.162f},{.416f,.325f,.235f},low);
            float grit=smoothNoise(428.f*x,428.f*y-.19f);
            float pore=smoothNoise(146.1f*x+5.f,165.f*y+4);
            float close=1.f-saturamp(1.4f,5.75f,h.t);
            float grit2=smoothNoise(332.7f*x-186.f*y,127.6f*x+359.6f*y);
            float grains=1.f+close*(.44f*(grit-.5f)+.203f*(grit2-.5f)+.22f*(pore-.5f)-.49f*saturamp(.8f,.926f,pore));
            base=base*((.41f+.563f*a*a)*(.93f+.13f*dither))*(1-.083f*cover*ridges)*grains;
            if(params.swell<.5f)base=base*F{1.027f,.968f,.956f};
            else if(params.swell<.75f)base=base*(params.strand==0?F{1.187f,1.063f,.793f}:F{1.124f,.976f,.824f});
            base=base*F{1.013f,.963f,.912f};
            if(params.strand){
                float occluded=octave(x*1.155f-y*.313f,1.61f*y);
                float fleck=smoothNoise(14.55f*x+6.f*y,15.1f*y);
                F tint=mix(F{.807f,.755f,.676f},F{1.084f,1.066f,1.032f},saturamp(.18f,.737f,occluded));
                if(params.strand==2)tint=tint*F{.771f,.68f,.55f};
                if(params.strand==7)tint=F{1.162f,1.144f,1.077f};
                if(params.strand==1)tint=mix(tint,F{.973f,1.103f,.987f},.631f);
                if(params.strand==8){
                    float dried=octave(17.5f*x+13.67f*y,27.5f*y-4.1f*x);
                    tint=tint*F{1.029f,.996f,1.016f}*(.513f+.358f*dried+.353f*fleck+.233f*occluded);
                }
                if(params.strand>=10){
                    float dried=octave(19.1f*x+7.3f*y,23.7f*y-5.9f*x);
                    tint=mix(tint,unit(1),.41f)*F{1.41f,1.52f,1.57f}*(.733f+.361f*dried+.137f*fleck);
                }
                if(params.strand==13||params.strand==11){
                    // Dark humus under the palms, thinning out to sand.
                    float r=params.strand==13?0.f:sqrtf(x*x+y*y)*.31f;
                    float soil=sat(1.17f-r+.61f*(octave(.93f*x+3.f,.87f*y)-.5f))*(params.strand==13?1.f:.67f);
                    tint=tint*mix(unit(1),F{.451f,.337f,.271f},soil);
                }
                base=base*tint*(.948f+.109f*fleck);
            }
            float flooded=saturamp(.011f,.24f,h.flood);
            F stained=base*mix({.692f,.594f,.517f},{.93f,.838f,.68f},flooded);
            h.albedo=mix(base,stained,h.wet);
            if(params.strand==9){
                float bare=saturamp(.10f,.237f,params.sun.y);
                F tuff=mix({.324f,.238f,.162f},{.378f,.291f,.215f},low);
                h.albedo=mix(h.albedo*F{1.187f,1.252f,1.259f},tuff,.38f*(1.f-.219f*bare));
            }
            if(params.strand==1){
                float bare=saturamp(-.118f,.155f,point.y);
                F fine=F{.259f,.152f,.10f}*(1.f+.142f*(dither-.5f));
                h.albedo=mix(h.albedo,fine,.35f*bare+.13f);
            }
            if(!secondary&&bounds<.01f){
                // Fines slide into hollows, while the newly pushed lip is
                // drier and catches a little more of the grazing light.
                float untouched=(2.f-y)*.108f+.12f*sinf(.68f*x+.18f*y)+.045f*sinf(1.11f*y-.45f*x)
                              +.022f*sinf(3.25f*x+2.35f*y)+.024f*cosf(4.2f*y-.5f*x);
                if(params.strand)untouched=strand::bank(x,y,params.strand);
                float cut=untouched-sampleCoast(x,y).x;
                float well=saturamp(.013f,.112f,cut);
                float pushed=saturamp(.006f,.065f,-cut);
                float bevel=saturamp(.31f,.762f,1-fabsf(N.y));
                float compact=saturamp(.009f,.073f,fabsf(cut));
                float fleck=smoothNoise(516.f*x-244.f*y,373.f*y+231.f*x);
                float grain=close*(fleck-.5f)*(.256f+compact*.271f);
                F excavated=mix(unit(1),params.strand>=10?F{.881f,.853f,.831f}:F{.649f,.519f,.428f},well);
                float silt=1.f+grain+.117f*pushed-compact*bevel*.147f;
                h.albedo=h.albedo*excavated*silt;
                h.wet=fmaxf(h.wet,well*(.34f+.223f*capillary));
            }
            if(params.strand==10&&params.charAmount>0){
                // Ash and soot collect in the sand around the hearth.
                float3 pit=xyz(params.hotA);
                float r=sqrtf((x-pit.x)*(x-pit.x)+(y-pit.z)*(y-pit.z))+.37f*(octave(5.1f*x+.7f,4.7f*y)-.5f);
                h.albedo=mix(h.albedo,F{.079f,.063f,.055f}*(.61f+.83f*grit),.47f*sat(params.charAmount)*saturamp(.79f,.17f,r));
            }
            F fineGrain={};
            if(!secondary&&bounds<.5f){
                float pixel=footprint*h.t*rsqrtf(fmaxf(.09f,fabsf(dot(d,N))));
                fineGrain=sandGrain(x,y,pixel);
                float show=(1.f-.71f*saturamp(.009f,.047f,pixel))*(params.strand?.71f:1.f);
                float dry=1.f-h.wet;
                if(params.strand==0&&params.swell>.5f){
                    // Above the wash the surface dries in crusts with a ragged edge.
                    float crust=octave(x*.83f+2.1f,y*.71f-.7f)+.31f*(octave(x*4.7f,y*5.3f)-.5f)+.11f*(smoothNoise(x*31.f,y*29.f)-.5f);
                    float edge=saturamp(.487f,.531f,crust+.21f*saturamp(.3f,1.1f,point.y-params.tide)+.47f*saturamp(.39f,.69f,point.y-params.tide));
                    h.albedo=h.albedo*mix(F{.823f,.807f,.791f},F{1.117f,1.123f,1.139f},edge*saturamp(.17f,.39f,point.y-params.tide));
                }
                if(h.extent==21.f){
                    float dug=a_.color.x*u+b_.color.x*v+c_.color.x*w;
                    // The coarse ground has already darkened the hollow. In
                    // daylight the sunlit rim fills it with warm light.
                    h.albedo=h.albedo*mix(unit(1),params.swell<.5f?F{.847f,.743f,.641f}:F{1.93f,1.87f,1.77f},dug);h.wet=h.wet+(.21f-h.wet)*sat(dug*1.7f);show*=1.f+.31f*dug;
                    float pool=a_.color.z*u+b_.color.z*v+c_.color.z*w;
                    if(pool>.5f){h.albedo=F{.061f,.037f,.021f};h.wet=1.35f;show=0.f;N=F{0,1,0};}
                }
                float dark=saturamp(.742f,.861f,fineGrain.z),light=saturamp(.247f,.139f,fineGrain.z);
                h.albedo=h.albedo*(1.f+show*((params.strand==0&&params.swell>.5f?.71f:1.f)*(.79f*fineGrain.x*(.55f+.45f*dry)-.37f*dark+.27f*light*dry)));
                fineGrain=fineGrain*show;
            }
            h.rough=params.underwater?.886f:.904f-.647f*h.wet;
            if(h.flood>.097f&&y>5.61f){
                float ridge=y*16.131f+.814f*sinf(x*1.731f)+2.511f*cosf(.458f*y-.56f*x)
                           +3.407f*octave(.91f*x,.744f*y);
                float ripple=.779f+.117f*sinf(ridge-.52f)+.062f*sinf(2*ridge+.375f);
                float deep=saturamp(5.5f,13.f,y);
                if(params.strand==1)deep*=.094f;
                if(params.swell<.5f)ripple=1.f+(ripple-1.f)*(.189f+.441f*saturamp(.064f,.54f,params.sun.y));
                else if(params.swell<.75f){
                    float direction=y*16.131f+.814f*sinf(x*1.731f)+2.511f*cosf(.458f*y-.56f*x)+3.407f*octave(.91f*x,.744f*y);
                    float ribs=.989f+.195f*sinf(direction)-.048f*sinf(2*direction+.742f);
                    ripple+=(ribs-ripple)*.716f*saturamp(9.1f,16.9f,y);
                }
                h.albedo=h.albedo*(1+(ripple-1)*deep)*mix(unit(1),{.774f,1.04f,.832f},deep);
            }
            if(!secondary){
                F q=fetch(sand.normalMap,s,t,lod)*2-unit(1);
                float glitter=close*(grit-.47f)*.104f;
                float grazing=params.swell<.5f?.498f:.756f;
                if(params.strand==1)grazing*=.496f;
                h.n=norm(N+(F{q.x,0,-q.y}*(.333f-.231f*h.wet)+(params.strand>=10?F{.217f,0,.031f}:params.strand==0?F{.043f,0,.287f}:F{.097f,0,.033f})*(cover*ridges)+F{glitter,0,-.851f*glitter})*grazing+F{fineGrain.x,0,fineGrain.y}*(.59f-.31f*h.wet));
            }
            return true;
        }
    }
    if(mat==Rock&&h.extent>2.5f){
        // Wet basalt. The high ridges are porous and slowly dry out,
        // with a thin reflective film in the depressions near the crown.
        F t=local*6.f;
        float x=t.x+.43f*t.y,z=t.z-.49f*t.y;
        float blob=octave(x*4.141f,z*4.27f);
        float crag=octave(x*9.142f+1.5f*blob,z*11.37f);
        float grit=secondary?.5f:octave(49.7f*x+.83f*crag,51.2f*z-.66f*blob);
        float edge=saturamp(.83f,.317f,sqrtf(x*x+z*z));
        float low=1.f-saturamp(.064f,.098f,local.y+.008f*(.5f-blob));
        float reservoir=edge*low*saturamp(.032f,.071f,local.y);
        float speckle=smoothNoise(187.37f*x+73.58f*z,162.582f*z+5.7f*crag);
        float dry=saturamp(.241f,.728f,.534f*grit+.376f*crag+.34f*blob);
        float mask=sat(reservoir*2.7f+1.08f*(1.f-dry));
        float scattered=.47f+.82f*grit+.65f*speckle;
        F stone=F{.067f,.051f,.042f}*(.378f+.682f*blob)*scattered;
        h.albedo=mix(stone,F{.008f,.0093f,.011f}*scattered,mask);
        h.rough=.832f-.718f*mask;
        F bump=F{speckle-.5f,crag-.49f,grit-.52f};
        F surface=norm(N+vectorOnly(obj.world,bump)*(.074f*(1-.754f*mask)));
        h.n=norm(mix(surface,{0,1,0},sat(reservoir*1.217f)*saturamp(.39f,.94f,N.y)));
        h.wet=mask;
        return true;
    }
    if(mat==Rock&&h.extent>0.f){
        bool plate=h.extent>1.5f;
        float3 v=local*(plate?13.75f:9.66f);
        float strata=octave(v.x+v.z*.61f,v.y+.13f*sinf(4.5f*v.x));
        float old=octave(4.71f*v.x-2.83f*v.z,5.779f*v.y+.59f*v.x);
        float pock=smoothNoise(56.7f*v.z+v.y*28.1f,47.9f*v.x+v.y*31.7f);
        float micro=smoothNoise(79.4f*v.z-71.73f*v.y,124.91f*v.x-76.15f*v.y);
        float scatter=.817f+.53f*strata+.134f*old;
        float basalt=saturamp(.419f,.647f,.48f*old+.21f*strata+.31f*pock);
        float litter=saturamp(.592f,.72f,.42f*old+.4f*micro+.18f*strata);
        float voids=saturamp(.665f,.819f,.51f*micro+.49f*pock);
        float contact=1.f-saturamp(.036f,.367f,origin.y+h.t*d.y-params.tide);
        F stained=h.albedo*(.62f+.265f*strata)*(1.f-.894f*litter-.318f*voids);
        h.albedo=mix(h.albedo*scatter,stained*F{.51f,.54f,.581f},sat(.18f+.762f*basalt+.748f*litter));
        h.albedo=h.albedo*(.752f-.263f*contact);
        h.rough=.861f-.386f*contact;
        if(!secondary){
            F bump=F{pock-.5f,micro-.5f,old-.5f}*(.118f-.071f*contact);
            h.n=norm(N+norm(vectorOnly(obj.world,bump))*(.016f+.058f*basalt+.091f*voids));
        }
        if(params.strand==0&&params.hall<.5f){
            // The large hand-made boulders share the granite of the scans.
            F q=local*sqrtf(fmaxf(.0001f,sq(xyz(obj.world.x))));
            h.albedo=weathered(q,.97f+.23f*(strata-.5f),secondary)*(1.f-.49f*contact);
            h.rough=.83f-.51f*contact;
            if(!secondary){
                float near=1.f-saturamp(2.f,13.f,h.t);
                F pit={heatNoise(q*61.f)-.5f,heatNoise(q*61.f+F{17.f,3.f,29.f})-.5f,heatNoise(q*61.f+F{7.f,31.f,13.f})-.5f};
                h.n=norm(N+pit*(.61f*near));
            }
        }
        h.wet=contact;
        return true;
    }
    if(mat==31){
        float grit=secondary?.5f:smoothNoise(local.x*271.f-local.y*156.f,local.z*318.f+local.x*156.f);
        if(!secondary){
            float scale=sqrtf(fmaxf(.0001f,sq(xyz(obj.world.x))));
            // Three-dimensional grain, so nothing stretches around the ball.
            float level=log2f(fmaxf(.00055f,footprint*h.t)*1.63f),b0=floorf(level),f0=level-b0,s0=2.f*exp2f(-b0);
            F q0=local*(scale*s0),q1=q0*.5f;
            auto three=[&](F o){return (heatNoise(q0+o)-.5f)*(1.f-f0)+(heatNoise(q1+o)-.5f)*f0;};
            F g={1.37f*three({}),1.37f*three({13.f,7.f,29.f}),.5f+three({5.f,31.f,11.f})};
            h.albedo=h.albedo*F{.837f,.771f,.693f}*(1.f+.93f*g.x-.41f*saturamp(.71f,.85f,g.z));h.n=norm(N+F{g.x,.5f*g.y,g.y}*.83f);
        }
        float patch=octave(local.x*21.41f+local.y*4.66f,local.z*23.787f-local.y*20.78f);
        h.albedo=h.albedo*(.329f+.319f*patch+.408f*grit);
        h.rough=.861f;
        return true;
    }
    if(mat==30){
        h.rough=.522f;
        h.albedo=h.albedo*(.816f+.458f*sat(.5f+2.6f*local.y));
        return true;
    }
    if(mat==24){
        float f=octave(local.x*34.f+local.z*32.f,local.y*3.48f);
        float micro=smoothNoise(local.x*991.f+local.z*667.f,local.y*13.f);
        float fibres=.32f*sinf(local.x*679.f+local.z*511.f+8.77f*f)+.67f*micro;
        float check=smoothNoise(75.f*local.x+54.f*local.z,local.y*38.1f);
        float mar=octave(local.y*8.15f+3.46f*local.z,local.x*36.461f+.86f*check);
        float breakage=saturamp(.386f,.076f,mar)*saturamp(.227f,.735f,check);
        h.albedo=h.albedo*(.202f+.441f*f+.287f*fibres+.478f*mar-.142f*breakage)*F{.812f,.829f,.89f};
        h.rough=.707f;
        if(!secondary)h.n=norm(N+vectorOnly(obj.world,{.071f*(fibres-.5f),0,.05f*(f-.5f)}));
        return true;
    }
    if(mat==29){
        // A powder finish has a much broader highlight than polished paint.
        float grain=secondary?.5f:smoothNoise(local.x*734.3f+local.y*349.8f,local.z*754.f);
        h.albedo=mix(h.albedo,unit(.176f),.079f)*(.912f+.079f*grain);
        h.rough=h.extent==6.f?.294f+.029f*grain:.471f+.041f*grain;
        return true;
    }
    if(mat==28){
        // Water-polished shale. Veins follow the local cleavage planes
        // through a full revolution of the skipping stone.
        const auto& bank=params.materials[51];
        float lod=secondary?3.5f:log2f(fmaxf(.68f,footprint*h.t*737.f));
        float a=local.x*2.844f+local.y*.29f+.443f;
        float b=local.z*2.774f-local.y*.918f+.143f;
        F map=fetch(bank.colorMap,a,b,lod);
        float texture=brightness(map);
        float foliation=octave(a*1.117f,b*2.717f);
        float warp=octave(17.67f*a,9.3f*b);
        float rim=saturamp(.54f,1.08f,local.x*local.x*41.6f+local.z*local.z*52.5f);
        // Two crossing seams are exposed on opposite faces.
        float field=local.y>0 ? local.z+.037f-local.x*.372f+.012f*sinf(local.x*23.f)
                               : local.x+.038f-.042f*sinf(local.z*14.f);
        field+=.028f*(warp-.5f);
        float strata=octave(a*7.71f,b*14.12f);
        float quartz=saturamp(.0146f,.0009f,fabsf(field))*(.17f+.78f*saturamp(.32f,.78f,strata));
        float vein2=local.x+.059f+.013f*sinf(local.z*17.f)+.011f*strata;
        quartz+=saturamp(.0078f,.0011f,fabsf(vein2))*.48f*saturamp(.416f,.841f,strata);
        float luster=.51f+.473f*foliation+.337f*texture;
        float pore=octave(79.f*a+24.f*b,99.f*b-63.f*a);
        float fleck=saturamp(.625f,.714f,.83f*pore+.371f*warp-.06f)
                    *saturamp(.365f,.814f,.79f*rim+foliation*.54f);
        float salt=saturamp(.732f,.859f,pore)*(1.f-rim);
        F body=h.albedo*F{.419f,.495f,.69f}*(luster*(.837f+.243f*warp));
        body=mix(body,F{.216f,.183f,.151f},quartz*.83f);
        h.albedo=mix(body,F{.0098f,.008f,.0093f},fleck*.98f)+unit(salt*.134f);
        if(local.y<0)h.albedo=h.albedo*F{.651f,.813f,1.177f};
        h.rough=.226f+.113f*texture-.051f*quartz+.33f*fleck;
        h.metal=.041f;
        if(!secondary){
            F offset=fetch(bank.normalMap,a,b,lod)*2-unit(1);
            h.n=norm(N+vectorOnly(obj.world,{offset.x,.0f,offset.y})*(.093f+.288f*fleck));
        }
        return true;
    }
    if(mat==25&&params.strand==10){
        // Sun-bleached granite with rust-brown mineral flecks.
        float cloud=heatNoise(local*F{14.f,17.f,13.f}+F{3.f,1.f,7.f});
        float fleck=.57f*heatNoise(local*71.f+F{5.f,2.f,9.f})+.29f*heatNoise(local*149.f)+.14f*heatNoise(local*313.f);
        float grain=heatNoise(local*467.f);
        float spot=saturamp(.603f,.647f,fleck+.23f*(cloud-.5f));
        h.albedo=mix(F{.293f,.277f,.247f}*(.661f+.381f*cloud+.237f*grain),F{.137f,.103f,.063f}*(.69f+.51f*grain),spot*.87f);
        h.rough=.86f;h.wet=0;
        if(!secondary)h.n=norm(N+vectorOnly(obj.world,F{cloud-.5f,fleck-.5f,grain-.5f}*.43f));
        return true;
    }
    if(mat==25){
        F v=local*6.7f;
        float flakes=octave(17.2f*v.x+v.z*9.4f,11.31f*v.y+.47f*sinf(9*v.x));
        float grit=octave(73.77f*v.x+31.7f*v.y,91.f*v.z-14.4f*v.y);
        float silica=saturamp(.46f,.68f,grit*.54f+flakes*.46f);
        float l=brightness(fetch(params.materials[51].colorMap,v.x*.83f,v.y,1.2f));
        float broken=saturamp(.86f,.47f,1.23f*grit+.18f*flakes);
        h.albedo=mix(h.albedo*F{.787f,.866f,1.066f},F{.057f,.055f,.051f},silica*.693f)*(.213f+1.143f*l+.236f*broken);
        // An oxidised surface over darker chert. The glossy matrix is
        // exposed in small sharp-edged pits and wider scalloped facets.
        float grain=octave(17.2f*v.x+4.f*v.z,24.3f*v.y+.62f*v.x+7.167f*v.z);
        float plate=octave(v.x*3.71f+5.73f*v.y,4.52f*v.z-5.31f*v.y);
        float fume=octave(v.z*51.7f+v.x*64.2f,v.y*38.3f-.239f*grain);
        float oxide=saturamp(.604f,.652f,.642f*grain+.153f*fume+.221f*plate);
        float pale=saturamp(.729f,.812f,grit);
        float base=.63f+.419f*plate+.627f*fume+.29f*flakes+.292f*pale;
        F crust=F{.124f,.107f,.079f}*(base*(.411f+.727f*l));
        h.albedo=mix(h.albedo*.324f,crust,.86f);
        h.albedo=mix(h.albedo,F{.026f,.021f,.017f}*(.612f+1.184f*silica),oxide*.971f);
        float saddle=local.y-.223f*local.x+.011f*grain+.018f*plate+.011f*sinf(local.x*35.f);
        float facet=saturamp(.002f,.021f,saddle);
        float glaze=saturamp(.54f,.66f,fume)*.27f;
        h.albedo=h.albedo*mix({1.016f,.967f,.931f},{.619f,.699f,.897f},facet);
        h.albedo=h.albedo*(.862f+glaze+.216f*plate);
        h.wet=facet;
        h.rough=.692f-.162f*silica-.204f*oxide;
        if(!secondary){
            F bump=fetch(params.materials[51].normalMap,v.x*.83f,v.y,1.08f)*2-unit(1);
            F chips={grain-.51f,flakes-.49f,grit-.51f};
            h.n=norm(N+vectorOnly(obj.world,F{bump.x,bump.y,0}*(params.strand==9?.167f:.423f)+chips*.36f));
        }
        return true;
    }
    if(mat==Rock||mat==Island||mat==Bark){
        F pigment=h.albedo;
        const auto& bank=params.materials[mat==Bark?54:51];
        float zoom=sqrtf(fmaxf(.0001f,sq(xyz(obj.world.x))));
        F v=local*zoom;
        float inv=mat==Bark?.92f:mat==Rock?.86f:.22f;
        v=v*inv;
        float lod=secondary?3.75f:log2f(fmaxf(.76f,footprint*h.t*inv*bank.pixelWidth))-.4f;
        F w=normal*normal;w=w*w;w=w/fmaxf(1e-6f,w.x+w.y+w.z);
        F c0=fetch(bank.colorMap,v.z,v.y,lod);
        F c1=fetch(bank.colorMap,v.x,v.z,lod);
        F c2=fetch(bank.colorMap,v.x,v.y,lod);
        F mapColor=c0*w.x+c1*w.y+c2*w.z;
        F at=origin+d*h.t;
        float contact=(1-saturamp(-.02f,.39f,at.y+.03f*smoothNoise(v.x*8,v.y*8)))*(1-params.hall);
        if(mat==Bark){
            float f=octave(25.f*v.z+42.5f*v.x,3.f*v.y);
            float groove=smoothNoise(167.2f*v.z+185.5f*v.x,v.y*9.5f);
            h.albedo=(h.albedo*F{.89f,.91f,1.05f}+unit(.024f))*(.67f+.66f*groove);
            h.albedo=mix(h.albedo,F{.224f,.187f,.155f},.207f)*(mapColor*1.59f+unit(.19f))*(.59f+.761f*f);
            float l=brightness(h.albedo);
            h.albedo=mix(h.albedo,unit(l)*F{1.033f,1.004f,.988f},.39f);
            if(params.strand){
                float seam=octave(6.7f*v.z+9.1f*v.x,18.3f*v.y+.071f*v.x);
                float salt=octave(1.161f*v.x+v.z*.787f,v.y*2.557f);
                h.albedo=h.albedo*F{1.047f,.911f,.756f}*(.734f+.433f*seam);
                float patina=saturamp(.56f,.827f,salt);
                h.albedo=mix(h.albedo,h.albedo*F{.397f,.337f,.318f},patina);
            }
            if(y>42.f&&y<62.f){
                // Longitudinal bundles on the rising stem wrap all the
                // way around, under the annular scars and through the bend.
                float h0=y-50.f;
                float fibre=octave(x*217.f+.368f*sinf(8.271f*h0),h0*4.11f);
                float rib=smoothNoise(667.f*x+.714f*sinf(16.7f*h0+x),12.4f*h0);
                float weather=octave(x*14.23f+3.1f*h0,h0*18.93f);
                float mark=saturamp(.68f,.723f,weather*.34f+rib*.35f+fibre*.31f);
                float light=.484f+.272f*weather+.379f*fibre+.448f*rib;
                F wood=pigment;
                F bundles=wood*F{1.113f,1.058f,.981f}*(light*(1.f-.477f*mark));
                h.albedo=mix(h.albedo,bundles,.827f);
                float line=smoothNoise(427.7f*x+.412f*fibre,43.57f*h0+weather);
                float knot=octave(x*59.7f+.46f*weather,31.24f*h0);
                float lichen=saturamp(.618f,.801f,line*.33f+knot*.67f);
                float spec=smoothNoise(x*931.1f+17*fibre,349.24f*h0+1.3f*weather);
                float fleck=saturamp(.703f,.809f,spec*.648f+weather*.348f);
                float scale=.278f+.472f*line+.193f*fibre+.285f*knot+.559f*spec-.19f*fleck;
                F bark=mix(wood*F{1.063f,1.017f,.958f}*light,h.albedo,.316f);
                h.albedo=bark*F{.808f,.814f,.818f}*(scale*(1-.43f*lichen));
            }
            h.rough=.87f;
        }else{
            float vein=octave(v.x*3.1f+v.y*4.4f,v.z*4.8f);
            float patina=secondary?1.f:1.f-.74f*saturamp(.615f,.74f,octave(v.x*39.f+v.z*137.f,v.y*124.f+v.x*141.f));
            h.albedo=h.albedo*(mapColor*2.35f+unit(.07f))*(.54f+.86f*vein)*patina*(1-.37f*contact);
            h.rough=.69f-.48f*contact;
            if(mat==Rock&&params.strand==9){
                float g1=octave(v.x*119.4f+v.z*74.81f,117.36f*v.y+.95f*v.x);
                float g2=octave(v.z*174.73f+.654f*v.y,142.8f*v.x+84.73f*v.y);
                float spots=saturamp(.625f,.697f,.394f*g1+.606f*g2);
                float grain=smoothNoise(639.176f*v.z+271.53f*v.x,793.21f*v.y-173.11f*v.x);
                F magmatic=pigment*(mapColor*1.216f+unit(.333f))*(.47f+g1*.39f+g2*.47f+.25f*grain);
                h.albedo=mix(h.albedo,magmatic*(1.f-.716f*spots),.85f);
            }
            if(mat==Rock&&params.strand==0&&params.hall<.5f){
                h.albedo=weathered(v,.71f+.43f*brightness(pigment),secondary)*(1.f-.47f*contact);
                h.rough=.81f-.53f*contact;
            }else if(mat==Rock&&!secondary&&h.t<8){
                float salt=smoothNoise(v.x*276.f+v.z*371.f,v.y*440.f-97.f*v.z);
                h.albedo=h.albedo*(.75f+.45f*salt);
                h.rough=fmaxf(.14f,h.rough+.26f*(salt-.59f));
            }
            if(mat==Rock&&(params.strand||params.hall>.5f)){
                float shore=1.f-saturamp(.61f,.75f,params.swell);
                float basalt=shore*saturamp(1.02f,2.44f,zoom);
                F accent=F{.053f,.048f,.039f}*((1-.68f*basalt)*patina*(1-.59f*contact));
                h.albedo=h.albedo*(1.189f-.36f*basalt)+accent;
                h.albedo=h.albedo*mix(unit(1),{1.077f,.943f,.798f},shore);
            }
        }
        h.wet=contact;
        if(!secondary){
            F a1=fetch(bank.normalMap,v.z,v.y,lod)*2-unit(1);
            F a2=fetch(bank.normalMap,v.x,v.z,lod)*2-unit(1);
            F a3=fetch(bank.normalMap,v.x,v.y,lod)*2-unit(1);
            F offset=F{0,-a1.y,a1.x}*w.x+F{a2.x,0,-a2.y}*w.y+F{a3.x,-a3.y,0}*w.z;
            if(mat==Bark&&y>42.f&&y<62.f){
                float flute=smoothNoise(283.f*x+.83f*sinf(y*11.2f),16.7f*y)-.5f;
                offset=offset*.537f+cross(normal,{0,1,0})*(flute*.751f);
            }
            h.n=norm(N+vectorOnly(obj.world,offset)*((mat==Bark?.61f:.87f)/zoom));
            if(mat==Rock&&params.strand==0&&params.hall<.5f){
                float a=heatNoise(v*53.f),b=heatNoise(v*53.f+F{17.f,3.f,29.f}),c=heatNoise(v*53.f+F{7.f,31.f,13.f});
                float f=1.f-saturamp(3.f,14.f,h.t);
                h.n=norm(N+vectorOnly(obj.world,offset)*(.29f/zoom)+F{a-.5f,b-.5f,c-.5f}*(.67f*f));
            }
        }
    }
    if(mat==Leaf){
        float f=1-.70f*saturamp(0,1.2f,h.t*.2f);
        float midrib=1-saturamp(.006f,.029f,fabsf(x-.5f));
        float vein=(sinf(151.2f*y-17.f*fabsf(x-.5f))*.074f+midrib*.52f)*f;
        h.albedo=h.albedo*(.658f+vein+.241f*smoothNoise(7*x,18*y))*F{.879f,.913f,1.06f}+F{.009f,.016f,.003f};
        if(!secondary){
            // A central keel folds each pinna. A very thin waxy layer
            // catches a grazing highlight along the rib.
            float curl=sinf(x*3.14159265f)*.11f+.037f*sinf(64.f*y);
            h.n=norm(h.n+F{curl,.054f*midrib,.074f*vein});
        }
        h.rough=.38f;
    }
    if(mat==Metal||mat==23){
        h.rough=.08f;h.metal=1;
        if(mat==23){h.material=Metal;h.wet=-1;}
    }

    if(mat==Paint)h.rough=.24f;
    if(mat==18){
        // Fine veins run through a pale quartz slab, including the cut edges.
        float a=local.x*.78f+.37f*local.y,b=local.z-.91f*local.y;
        float marbling=octave(a*1.6f,b*1.65f);
        float thread=smoothNoise(12.37f*a,9.3f*b);
        float trace=smoothNoise(a*1.975f+marbling,b*1.441f+marbling+.053f*thread);
        float vein=(1-saturamp(.013f,.064f,fabsf(trace-.566f)))*(.61f+.39f*thread);
        float v=.705f+.387f*marbling-.254f*vein-.053f*thread;
        if(local.z>5.f){
            // Fine trowel marks in the concrete under the chair.
            float fleck=octave(local.x*8.137f+local.z,local.z*6.616f);
            float stain=octave(local.x*17.53f,local.z*16.127f);
            float pore=secondary?.54f:smoothNoise(192.f*local.x,173.f*local.z);
            h.albedo=h.albedo*(.547f+.796f*fleck+.389f*stain+.174f*marbling+.324f*pore);
            h.rough=.787f;
            if(!secondary)h.n=norm(N+F{.063f*(pore-.5f),0,.068f*(fleck-.5f)});
        }else{
            h.albedo=h.albedo*(.547f+.515f*v*v);
            h.rough=.219f;
        }
    }else if(mat==19){
        float fibre=secondary?.46f:smoothNoise(407.f*(local.x+local.y),466.f*(local.z-local.y));
        float tuft=octave(local.x*8.3f+local.y*9.1f,local.z*8.61f);
        h.albedo=h.albedo*(.62f+.34f*fibre+.283f*tuft)+unit(.039f*fifth(1.f-fabsf(dot(N,d))));
        if(local.z>12.f&&local.z<14.56f&&local.y>.51f&&local.y<1.1f&&h.albedo.z>h.albedo.x*1.41f){
            float row=floorf(y*2.166f);
            float U=frac1(x*7.551f+row*.5f)-.5f,V=frac1(y*2.166f)-.5f;
            float dotPattern=1-saturamp(.137f,.201f,hypotf(U,V));
            h.albedo=mix(h.albedo,F{.854f,.795f,.701f},dotPattern*.81f);
        }
        h.rough=.89f;
    }else if(mat==20){
        float line=secondary?.54f:smoothNoise(local.x*11.f+local.z*4.f,local.y*482.f);
        h.albedo=h.albedo*(.823f+.285f*line);
        h.rough=.343f;h.metal=.868f;
    }else if(mat==21){
        const auto& m=params.materials[53];
        float age=fetch(m.colorMap,local.x*.296f+local.y*.231f,local.z*.54f+local.y*.73f,secondary?3.5f:log2f(1+footprint*h.t*1266.f)).x;
        h.albedo=h.albedo*(.374f+1.496f*age*age);h.rough=.359f;
    }else if(mat==22)h.rough=.394f;
    if(mat==Stone||mat==Marble){
        F loc=local*.73f;
        const auto& m=params.materials[52];
        F weights=normal*normal;
        float lod=secondary?3.5f:log2f(fmaxf(.74f,footprint*h.t*576.f));
        F detail=fetch(m.colorMap,loc.z,loc.y,lod)*weights.x+fetch(m.colorMap,loc.x,loc.z,lod)*weights.y+fetch(m.colorMap,loc.x,loc.y,lod)*weights.z;
        float l=brightness(detail);
        float pigment=secondary?.52f:octave(loc.x*3.1f+loc.z*2.7f,loc.y*6.2f-loc.z*.63f);
        float pitting=1.f-saturamp(.23f,.40f,l);
        h.albedo=h.albedo*(.18f+1.18f*l)*(.42f+1.02f*pigment)*F{1.07f,.997f,.96f}*(1-.57f*pitting);
        if(!secondary){
            F a1=fetch(m.normalMap,loc.z,loc.y,lod)*2-unit(1);
            F a2=fetch(m.normalMap,loc.x,loc.z,lod)*2-unit(1);
            F a3=fetch(m.normalMap,loc.x,loc.y,lod)*2-unit(1);
            F offset=F{0,-a1.y,a1.x}*weights.x+F{a2.x,0,-a2.y}*weights.y+F{a3.x,-a3.y,0}*weights.z;
            float scale=rsqrtf(fmaxf(.001f,sq(xyz(obj.world.x))));
            h.n=norm(N+vectorOnly(obj.world,offset)*(scale*1.17f));
        }
        h.rough=mat==Stone?.68f:.31f;
    }
    if(mat==26){
        // Quarter-sawn oak. Cylindrical grain belongs to the moving pail.
        // Fine raised fibres fade into the footprint across the far side.
        const auto& m=params.materials[53];
        float theta=atan2f(local.x,local.z)*.159154943f+.5f;
        float height=local.y;
        float lod=secondary?3.5f:log2f(fmaxf(.72f,footprint*h.t*3150.f));
        float knot=octave(6.f*theta,1.736f*height+2.7f);
        float s=theta*4.f+.019f*knot;
        F timber=fetch(m.colorMap,height*.319f+.52f,s,lod);
        float bands=smoothNoise(169.f*theta+1.184f*knot,2.1f*height+5.73f);
        float fibres=smoothNoise(s*150.f,height*8.7f);
        float wear=smoothNoise(s*65.6f,height*89.1f);
        float skirt=saturamp(.414f,.458f,fabsf(height));
        float shed=saturamp(.34f,.78f,.24f*fibres+.46f*wear+.3f*knot);
        float side=saturamp(.29f,.724f,1.f-fabsf(normal.y));
        float lignin=.661f+.28f*bands+.533f*brightness(timber)+.151f*fibres+.153f*shed;
        F plank=h.albedo*(lignin*lignin*.897f)+unit(shed*shed*.023f);
        h.albedo=mix(h.albedo*.774f,plank,side)*(1.f-.331f*skirt);
        h.rough=.52f-.193f*shed;
        if(!secondary&&side>0.f){
            F basis=norm(F{local.z,0,-local.x});
            F micro=vectorOnly(obj.world,basis);
            float slope=(fibres-.48f)*.211f+(bands-.5f)*.119f+(wear-.5f)*.087f;
            h.n=norm(N+norm(micro)*(slope*side*(1.f-saturamp(1.7f,4.7f,lod))));
        }
    }
    if(mat==27){
        // Bleached maple with a broad sanded bevel and subtle end grain.
        const auto& m=params.materials[53];
        float lod=secondary?3.f:log2f(fmaxf(.9f,footprint*h.t*1937));
        float band=local.z*1.173f+.719f*local.y;
        float age=octave(local.x*.81f,band*4.f);
        float pattern=fetch(m.colorMap,.415f*local.x+.318f,band+.031f*age,lod).x;
        float stripe=sin(45.31f*band+27.1f*age+2.3f*local.x);
        float growth=sqrtf((local.y+.323f)*(local.y+.323f)+(local.z-.516f)*(local.z-.516f));
        float end=normal.x*normal.x;
        float rings=cosf(159.f*growth+2.f*age);
        float wood=1.059f+.047f*(stripe+end*rings)+.156f*(age-.5f)+.181f*(pattern-.35f);
        float edge=saturamp(.069f,.112f,local.y);
        float joint=saturamp(.089f,.113f,-local.y);
        wood*=.913f+edge*.512f-joint*.264f;
        h.albedo=mix(h.albedo,F{.906f,.741f,.532f},.414f)*wood;
        h.rough=.463f;
    }
    if(mat==Wood){
        const auto& m=params.materials[53];
        F uv=local;
        float lod=secondary?3.f:log2f(fmaxf(1.f,footprint*h.t*1250));
        F z=fetch(m.colorMap,uv.x*.8f+.44f,uv.z*2+uv.y*1.6f+.24f,lod);
        float grain=sat(dot(z,F{.46f,.9f,.16f}));
        float bend=octave(local.x*.93f,local.z*5.f+local.y*4.417f);
        float end=h.geometric.x*h.geometric.x;
        float growth=123.f*local.y+4.f*sinf(local.z*5.7f)+1.4f*sinf(local.x*3.1f)+4.6f*bend;
        float veins=cosf(growth)+.389f*cosf(growth*2.4f+1.3f*grain);
        float lumber=.70f+.49f*grain*grain+.277f*(bend-.5f)+(.041f+.016f*end)*veins;
        h.albedo=mix(h.albedo,F{.59f,.437f,.26f},.156f)*lumber;
        h.rough=.51f;
    }
    return true;
}
FN float visible(F p,F n,F sun){
    unsigned blocked=1;
    optixTrace(params.scene,p+n*.0011f,sun,.00058f,260.f,0.f,1,
      OPTIX_RAY_FLAG_TERMINATE_ON_FIRST_HIT|OPTIX_RAY_FLAG_DISABLE_CLOSESTHIT,
      0,1,0,blocked);
    return blocked?0.f:1.f;
}
FN float shadow(F p,F n){return visible(p,n,params.sun);}
FN F bounced(F d,F n){return d-n*(2.f*dot(n,d));}
// The shading normal points into the incident medium. The actual exit surface
// is found by a second traversal of the triangle mesh, including on scaled bodies.
FN bool snell(F d,F n,float ratio,F& out){
    float c=sat(-dot(d,n)),k=1-ratio*ratio*(1-c*c);
    if(k<=0)return false;
    out=norm(d*ratio+n*(ratio*c-sqrtf(k)));
    return true;
}
FN float dielectric(float cosTheta){
    return .0426f+.9574f*fifth(1.f-sat(cosTheta));
}
// The atrium camera integrates sun visibility and two or more diffuse segments.
// Denoise only the noisy half of the estimator. This retains the primary
// material frequency, sharp mirror edges and refraction across moving solids.
FN F atmosphere(F d){
    if(params.hall<.5f)return beachSky(d,false);
    float cosS=sat(dot(d,params.sun));
    float day=params.day,up=sat(d.y);
    F zen=mix({.115f,.174f,.30f},{.175f,.346f,.70f},day);
    F horizon=mix({1.22f,.80f,.58f},{1.13f,1.30f,1.52f},day);
    F air=mix(zen,horizon,expf(-4.75f*up));
    return (air+F{1,.915f,.85f}*(powf(cosS,16)*.91f+powf(cosS,140)*1.56f))*(.74f+1.05f*day)*params.skyGain;
}
FN F environment(F d){
    if(params.hall<.5f)return beachSky(d,true);
    if(params.hall>1.f&&params.hall<1.6f){
        float n=sat(d.y*.89f+.12f);
        float align=sat(dot(d,params.sun));
        F color=mix({3.25f,2.927f,2.421f},{1.483f,1.975f,2.89f},n);
        return (color+F{1.154f,.911f,.562f}*(6.26f*powf(align,19.1f)))*params.skyGain;
    }
    if(params.canopy){
        float mu=sat(dot(d,params.sun));
        F blue=mix(F{.063f,.223f,.519f},F{.651f,1.04f,1.365f},expf(-4.3f*fmaxf(d.y,0.f)));
        F late=mix(F{.137f,.173f,.288f},F{1.18f,.776f,.478f},expf(-4.3f*fmaxf(d.y,0.f)));
        F haze=mix(late,blue,saturamp(.056f,.41f,params.day));
        if(params.forestMode){
            float disc=8.17f*powf(mu,1024.f)+167.f*powf(mu,28860.f)+.71f*powf(mu,19.f);
            F sky=params.forestMode==6?mix(blue,late,.57f):params.forestMode==1?mix(blue,late,.79f)*F{1.03f,.963f,.861f}:mix(blue,late,.35f);
            if(params.forestMode==2||params.forestMode==6){
                float twilight=saturamp(.074f,.511f,d.y);
                F base=mix({1.217f,.957f,.827f},{.127f,.261f,.538f},twilight);
                float forward=powf(mu,4.27f);
                return base*(.986f+forward*.751f)+F{1,.857f,.604f}*(disc*1.518f+2.036f*powf(mu,34.f));
            }
            return sky*(params.forestMode==5?4.76f:1.19f)+F{1,.839f,.479f}*disc;
        }
        haze=haze*F{1.139f,1.035f,1.213f};
        return haze+F{1,.918f,.695f}*(.56f*powf(mu,32.f)+7*powf(mu,1700.f)+135*powf(mu,32000.f));
    }
    if(params.eye.y>10.f){
        float u=saturamp(10.f,15.f,params.eye.y);
        F air=mix(F{.162f,.381f,.825f},F{1.153f,1.342f,1.548f},expf(-4.97f*fmaxf(0,d.y)));
        air=mix(air,F{1.119f,1.153f,1.249f},saturamp(.058f,-.215f,d.y));
        float light=sat(dot(d,params.sun));
        return mix(atmosphere(d),air,u)+F{1.f,.915f,.786f}*(6*powf(light,2600.f)+82*powf(light,31000.f));
    }
    float mu=sat(dot(d,params.sun));
    return atmosphere(d)+F{1.f,.927f,.807f}*(4*powf(mu,3000)+89*powf(mu,32000));
}
FN F beam(){
    if(params.hall<.5f)return beachSun()*params.solarGain;
    return mix({4.5f,2.6f,1.38f},{6.44f,5.87f,5.18f},params.day)*params.solarGain;
}
FN F specular(Hit h,F v,F l,F n){
    F halfV=norm(l+v);
    float ndv=fmaxf(.015f,dot(n,v)),ndl=sat(dot(n,l)),ndh=sat(dot(n,halfV));
    float rough=fmaxf(.126f,h.rough);
    float alpha=rough*rough;
    float a2=alpha*alpha;
    float scale=ndh*ndh*(a2-1)+1;
    float D=a2/(scale*scale+.0000001f);
    float G=.5f/fmaxf(.004f,ndl*(ndv*(1-alpha)+alpha)+ndv*(ndl*(1-alpha)+alpha));
    F f0=mix(unit(h.material==Paint?.045f:.032f),h.albedo,h.metal);
    F Fv=mix(f0,unit(1),fifth(1-sat(dot(v,halfV))));
    return min3(unit(11),Fv*(D*G*ndl));
}
FN F cosinePath(F p,F d,Sequence& rnd,int limit){
    F sum={},atten=unit(1);
    #pragma unroll 1
    for(int k=0;k<limit;k++){
        Hit hit;
        if(!cast(p,d,hit,.001f,.0f,true,3)){
            sum=sum+atten*atmosphere(d);break;
        }
        p=p+d*hit.t;
        F n=dot(hit.n,d)>0?-hit.n:hit.n;
        if(hit.material==Glow){sum=sum+atten*hit.albedo*.5f;break;}
        if(hit.material==Glass){
            // Transmission of a diffuse path through both interfaces.
            p=p+d*.002f;atten=atten*F{.88f,.94f,.95f};continue;
        }
        if(hit.material==Metal){
            d=bounced(d,n);p=p+n*.002f;atten=atten*hit.albedo;continue;
        }
        float nl=sat(dot(n,params.sun));
        atten=atten*hit.albedo;
        if(nl>0){
            float visibility=shadow(p,n);
            sum=sum+atten*beam()*(nl*visibility);
        }
        if(k+1==limit){
            sum=sum+atten*(F{.067f,.077f,.093f}*(.58f+.4f*n.y));
        }
        if(maxComponent(atten)<.014f)break;
        d=rnd.hemi(n);p=p+n*.0022f;
    }
    return min3(sum,unit(4.5f));
}
FN F absorption(F dye){
    float dyeStrength=saturamp(.39f,.791f,maxComponent(dye)+maxComponent(-dye));
    F linear=min3(unit(1),max3(unit(.058f-.032f*dyeStrength),dye));
    return F{.117f,.077f,.052f}-F{logf(linear.x),logf(linear.y),logf(linear.z)}*(2.489f+1.958f*dyeStrength);
}
static __noinline__ __device__ F reflectPath(F p,F d,bool inside,Sequence& rnd,F glassSigma={.117f,.077f,.052f},float* nearDistance=nullptr,float lobe=.00155f){
    F tint=unit(1);
    // A submerged camera sees brown, clear water in every direction. The
    // green belongs to the view from outside through the whole pool.
    bool under=params.density&&fluidDensity((params.eye-liquidMin)*liquidInvDx)>liquidThreshold;
    #pragma unroll 1
    for(int k=0;k<8;k++){
        Hit h;
        bool overSea=nearDistance&&params.strand&&!inside&&k==0;
        if(!cast(p,d,h,overSea?.0047f:.0003f,lobe,false,overSea?7u:3u)){
            if(overSea&&params.strand==1)return tint*beachSky(d,false);
            return tint*environment(d);
        }
        if(nearDistance&&k==0)*nearDistance=h.t;
        if(overSea&&h.material==12){
            // A glancing ray can encounter the next wave. Treat that
            // interface as water so it does not see dry sand below it.
            F surf=h.geometric;
            if(surf.y<0.f)surf=-surf;
            F bounce=bounced(d,surf);
            bounce.y=fmaxf(.018f,bounce.y);
            float face=sat(-dot(d,surf));
            float transfer=.02037f+.97963f*fifth(1.f-face);
            F sky=beachSky(norm(bounce),false);
            float skyward=saturamp(-.17f,.31f,params.sun.y);
            F volume=F{.041f,.131f,.123f}*(.052f+.951f*skyward);
            F film=mix(volume,sky,.734f*transfer);
            return tint*mix(film,F{.229f,.237f,.257f}*skyward,.339f*h.foam);
        }
        p=p+d*h.t;
        float offset=fminf(.005f,.00065f+h.t*.00008f);
        F normal=dot(h.geometric,d)>0?-h.geometric:h.geometric;
        F n=dot(h.n,d)>0?-h.n:h.n;
        if(inside){
            // The liquid's absorption length is shorter than that of the
            // clear glass props. Integrate along the actual transmitted ray.
            F sigma=!params.density?glassSigma:under?F{.503f,.666f,.91f}:F{3.047f,2.291f,5.613f};
            tint=tint*F{expf(-sigma.x*h.t),expf(-sigma.y*h.t),expf(-sigma.z*h.t)};
        }
        if(h.material==Glass){
            F next;
            float index=h.wet>.7f?1.33333f:1.52f;
            if(snell(d,n,inside?index:1.f/index,next)){
                if(!inside)glassSigma=absorption(h.albedo);
                tint=tint*(1.f-.7f*dielectric(-dot(d,n)));
                p=p-normal*offset;d=next;inside=!inside;
            }else{
                d=bounced(d,n);p=p+normal*offset;
            }
        }else if(h.material==Metal){
            tint=tint*mix(h.albedo,unit(1),fifth(1-sat(-dot(d,n))));
            p=p+normal*offset;d=bounced(d,n);
        }else{
            float s=sat(dot(n,params.sun));
            float sun=s>0?shadow(p,normal):0;
            F indirect=F{.145f,.164f,.19f}*(.67f+.52f*n.y)+F{.09f,.055f,.036f}*(.45f-.42f*n.y);
            if(params.hall>.5f&&!params.canopy){
                float exposed=saturamp(1.7f,9.3f,p.y);
                F fill=F{.126f,.197f,.314f}+F{.344f,.419f,.486f}*exposed;
                indirect=indirect*mix(fill*params.skyGain,unit(1),.341f*sun);
                // Diffuse return from the neighbouring arcade and the
                // luminous sky on a long specular path.
                float floor=sat(.49f+.51f*n.y);
                indirect=indirect+F{.036f,.048f,.061f}*(.46f+.79f*floor)*params.skyGain;
            }
            if(lobe>.002f){
                // The cone subtends more of the vaulted room as the
                // reflected ray travels. Include the warm floor bounce
                // on suspended textiles and the cool return on the tiles.
                float facingUp=saturamp(.49f,.95f,n.y);
                F fill=mix({.114f,.073f,.048f},{.022f,.024f,.024f},facingUp);
                float courtLight=.32f+.68f*saturamp(-.4f,1.9f,p.y);
                indirect=indirect+fill*courtLight;
            }
            F color=h.albedo*(indirect+beam()*(sun*s));
            if(params.spot>0){
                F pointLamp=params.eye-p;
                float r2=sq(pointLamp);
                float c=saturamp(.86f,.943f,dot(-norm(pointLamp),params.forward));
                F incident=F{1.f,.85f,.67f}*h.albedo*(c*params.spot*sat(dot(norm(pointLamp),n))/(.69f+r2));
                if(params.density){
                    float grazing=fifth(1.f-sat(-dot(d,n)));
                    // The submersible lamp lights the walls beyond the
                    // surface as well as submerged grains in the return.
                    if(!inside)incident=incident*(1.97f+.76f*grazing);
                    else{
                        F toEye=norm(pointLamp);
                        float cone=saturamp(.87f,.962f,dot(-toEye,params.forward));
                        float shine=powf(sat(dot(toEye,n)),2.3f);
                        // Absorption on the light's journey into the
                        // water affects the back wall and the sand bed.
                        float angle=sat(dot(-toEye,params.forward));
                        float flare=powf(angle,9.f);
                        incident=incident*F{.913f,.98f,1.091f}*(.35f+.65f*cone);
                        incident=incident+F{1.721f,1.41f,.723f}*(shine*params.spot*(.0019f+.017f*flare)*(hypotf(p.x+4.40f,p.z-11.38f)<.81f?1.f:.03f));
                    }
                }
                color=color+incident;
            }
            if(h.material==Glow)color=h.albedo*(h.extent<0?22.f:2.f);
            if(sun>0)color=color+beam()*specular(h,-d,params.sun,n)*sun;
            if(params.hall>.5f&&!params.canopy&&params.dust>.07f){
                float amount=1-expf(-fminf(h.t,28.f)*params.dust*(lobe>.002f?.00086f:.0096f));
                color=mix(color,F{.147f,.162f,.193f}*(.39f+.61f*sat(.28f+.572f*d.y)),amount);
            }
            return tint*color;
        }
        if(maxComponent(tint)<.012f)break;
    }
    // In the dark basin room a lost ray must not glow.
    return tint*unit(params.density?.0031f:.04f);
}
// Sample a finite GGX reflection lobe, rotating the distribution each
// frame. The texture footprint also grows with the angular aperture.
// Seven rays cover the brushed finish in Fine mode. Nothing is sampled
// from the colour buffer, including off-screen or occluded geometry.
static __noinline__ __device__ F silver(F origin,F d,F n,F N,Sequence& rnd,bool convex){
    F U=norm(cross(n,fabsf(n.y)>.96f?F{0,0,1}:F{0,1,0}));
    F V=cross(n,U);
    const int count=params.quality>=2?7:4;
    float angle=6.2831853f*rnd.sample();
    float jitter=.34f+.317f*rnd.sample();
    float a=convex?.0072f:.0093f;
    F sum={};
    float total=0;
    #pragma unroll 1
    for(int j=0;j<count;++j){
        float cs,sn;
        sincosf(angle+j*2.39996323f,&sn,&cs);
        float u=(j+jitter)*(.94f/count);
        float width=a*sqrtf(u/(1.f-u));
        F H=norm(n+(U*cs+V*sn)*width);
        F r=bounced(d,H);
        if(dot(r,N)<.001f)continue;
        float w=sat(dot(-d,H))/fmaxf(.1f,dot(n,H));
        F energy=reflectPath(origin,r,false,rnd,{},nullptr,a*.787f);
        sum=sum+energy*w;
        total+=w;
    }
    return total>.0001f?sum/total:reflectPath(origin,bounced(d,n),false,rnd);
}
// Trace light from the source through closed, moving meshes and deposit
// transmitted flux on the stage. Rays are stratified in the plane where
// they would have landed without refraction. This estimates the Jacobian
// of the full refracting path, including a second piece of glass.
static __noinline__ __device__ void focusPhoton(uint3 coord,uint3 size){
    unsigned id=coord.y*size.x+coord.x;
    Sequence sequence{scramble(id+params.frame*0x38fa658du)};
    auto rect=params.focusRegion;
    float x=rect.x+(coord.x+sequence.sample())*(rect.z/size.x);
    float z=rect.y+(coord.y+sequence.sample())*(rect.w/size.y);
    F sun=norm(params.sun+sequence.hemi(params.sun)*params.sunRadius);
    float height=31.f/fmaxf(.14f,sun.y);
    F start=F{x,0,z}+sun*height;
    F d=-sun;
    Hit h;
    if(!cast(start,d,h,.0003f,.00012f,true,2)||h.material!=Glass||h.t>height)return;
    F p=start+d*h.t;
    if(shadow(p,h.geometric)<.5f)return;
    float den=(float(FocusPitch)*float(FocusPitch))/(size.x*size.y);
    // Stratify the visible spectrum. A crown glass model bends short
    // wavelengths farther. No offsets are applied to the camera image.
    unsigned band=(coord.x+coord.y*2+params.frame)%3u;
    F energy=band==0?F{3,0,0}:band==1?F{0,3,0}:F{0,0,3};
    float ior=band==0?1.5132f:band==1?1.519f:1.5242f;
    bool inside=false;
    F pigment=unit(1);
    #pragma unroll 1
    for(int k=0;k<8;k++){
        if(h.material!=Glass)break;
        F n=dot(d,h.n)>0?-h.n:h.n;
        F out;
        if(snell(d,n,inside?ior:1.f/ior,out)){
            energy=energy*(1-dielectric(-dot(n,d)));
            if(!inside)pigment=mix(unit(1),h.albedo,.932f);
            d=out;p=p-n*.00067f;
            inside=!inside;
        }else{
            d=bounced(d,n);p=p+n*.00067f;
        }
        if(!cast(p,d,h,.00037f,.0004f,true,3))return;
        if(inside){
            float len=h.t*5.45f;
            energy=energy*F{powf(pigment.x,len),powf(pigment.y,len),powf(pigment.z,len)};
        }
        if(maxComponent(energy)<.013f)return;
        p=p+d*h.t;
    }
    if(fabsf(p.y)>.061f||h.geometric.y<.89f||h.material==Glass)return;
    float a=(p.x-rect.x)*(FocusPitch/rect.z)-.5f,b=(p.z-rect.y)*(FocusPitch/rect.w)-.5f;
    int i=__float2int_rd(a),j=__float2int_rd(b);
    if(unsigned(i)>=FocusPitch-1||unsigned(j)>=FocusPitch-1)return;
    a-=i;b-=j;
    float* dest=(float*)(params.focus+j*FocusPitch+i)+band;
    float gain=(energy.x+energy.y+energy.z)*den;
    atomicAdd(dest,gain*(1-a)*(1-b));
    atomicAdd(dest+4,gain*a*(1-b));
    atomicAdd(dest+4*FocusPitch,gain*(1-a)*b);
    atomicAdd(dest+4*FocusPitch+4,gain*a*b);
}
FN F causticFlux(F point){
    auto r=params.focusRegion;
    float u=(point.x-r.x)*(FocusPitch/r.z)-.5f;
    float v=(point.z-r.y)*(FocusPitch/r.w)-.5f;
    int x=__float2int_rd(u),y=__float2int_rd(v);
    if(x<1||y<1||x>=int(FocusPitch)-2||y>=int(FocusPitch)-2)return {};
    float a=u-x,b=v-y;
    float wx[]={.25f*(1-a),.50f-.25f*a,.25f+.25f*a,.25f*a};
    float wy[]={.25f*(1-b),.50f-.25f*b,.25f+.25f*b,.25f*b};
    const auto* shelf=params.focus+(y-1)*FocusPitch+x-1;
    F c{};
    #pragma unroll
    for(int j=0;j<4;j++)for(int i=0;i<4;i++)c=c+xyz(shelf[j*FocusPitch+i])*(wx[i]*wy[j]);
    return min3(c,unit(17.f));
}
FN F focusSun(F p,F sun){
    Hit h;
    bool glass=cast(p,sun,h,.00051f,.001f,true,2)&&h.material==Glass;
    if(params.focus&&fabsf(p.y)<.064f){
        // A broad fill through coloured glass keeps the diffuse
        // penumbra separate from the tightly focused solar component.
        // Leave contact darkening where a body meets the paving.
        F baseline=unit(1.f);
        if(glass){
            float dye=saturamp(.39f,.791f,maxComponent(h.albedo)+maxComponent(-h.albedo));
            float separation=1.f-expf(-26.f*h.t);
            float transmission=dye*(.37f+.63f*separation);
            baseline=unit(.028f)+mix(unit(1),h.albedo,.158f)*(.686f*transmission);
        }
        return baseline+causticFlux(p);
    }
    if(!glass)return unit(1);
    float incident=sat(-dot(h.geometric,sun));
    return unit(.04f)+mix(unit(1),h.albedo,.85f)*(.23f+.34f*incident);
}

// A small multi-scale field of bubbles. Distance to the nearest seed
// determines hole radius, velocity warps the edges before they dissolve.
FN float bubbles(float x,float z,float level,float variation){
    int gx=__float2int_rd(x),gz=__float2int_rd(z);
    float u=frac1(x),v=frac1(z),d=2;
    #pragma unroll
    for(int j=-1;j<2;j++)for(int i=-1;i<2;i++){
        unsigned h=scramble((gx+i)*0x456843adu+(gz+j)*0x95d67599u);
        float px=u-i-.12f-.76f*(h&1023)/1023.f;
        float py=v-j-.12f-.76f*((h>>10)&1023)/1023.f;
        float size=.35f+((h>>20)&255)/255.f;
        d=fminf(d,(px*px+py*py)/size);
    }
    float r=level*(.65f+.35f*variation);
    return saturamp(.026f*r,.17f*r,d);
}
FN float membranes(float u,float v,float width){
    float x=frac1(u),y=frac1(v);
    int ix=__float2int_rd(u),iy=__float2int_rd(v);
    float best=3,next=3;
    #pragma unroll
    for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
        unsigned h=scramble(unsigned(ix+i)*0x4ea2bc97u+unsigned(iy+j)*0x78a87db1u);
        float dx=x-i-.14f-.72f*(h&0xfff)/4095.f;
        float dy=y-j-.14f-.72f*((h>>12)&0xfff)/4095.f;
        float d=dx*dx+dy*dy;
        next=fminf(next,fmaxf(best,d));best=fminf(best,d);
    }
    return 1-saturamp(.009f,width,sqrtf(next)-sqrtf(best));
}
// Interpolate the fluid's inverse flow. The advancing front and entrained
// air come from the same finite-volume flux that displaces the sand.
FN float4 driftAt(float x,float z){
    if(!params.coastalFlow||fabsf(x)>23.8f||z>9.9f||z< -7.9f)return {};
    float xf=(x+24.f)*(511.f/48.f),zf=(z+24.f)*(511.f/48.f);
    unsigned i=unsigned(zf)*512+unsigned(xf);
    float tx=frac1(xf),tz=frac1(zf);
    const auto* f=params.coastalFlow+i;
    F m=mix(mix(xyz(f[0]),xyz(f[1]),tx),mix(xyz(f[512]),xyz(f[513]),tx),tz);
    float front=(f[0].w*(1-tx)+f[1].w*tx)*(1-tz)+(f[512].w*(1-tx)+f[513].w*tx)*tz;
    return vec4(m,front);
}
// Curvature, the meniscus and the cast shadow of a single bubble. Diameters
// vary continuously. Fade the unresolved small caps into the mean foam
// colour as the projected footprint falls below a pixel.
FN F bubbleCaps(float u,float v,F d,F seaN,F base,F sun,float visibility,float radius,float detail){
    if(detail<.007f)return base;
    float x=u*radius,vv=v*radius;
    int i=__float2int_rd(x),j=__float2int_rd(vv);
    unsigned noise=scramble(0x986b32adu*i+0x459acf6du*j);
    float population=(noise>>26)*(1.f/63.f);
    if(population>.702f)return base;
    float q=((noise>>19)&127)*(1.f/127);
    float r=.048f+.165f*q*q;
    float a=(frac1(x)-(.23f+.54f*(noise&511)/511.f))/r;
    float b=(frac1(vv)-(.23f+.54f*((noise>>9)&1023)/1023.f))/r;
    float ds=a*a+b*b;
    if(ds>4.5f)return base;
    float shadeU=a+.60f*params.sun.x,shadeV=b+.60f*params.sun.z;
    float shade=1-saturamp(.24f,1.95f,shadeU*shadeU+shadeV*shadeV);
    float edge=1-saturamp(.73f,1.57f,ds);
    float rim=saturamp(.193f,.895f,ds);
    float ny=sqrtf(fmaxf(.004f,1-ds));
    F normCap=norm(F{a,ny,b}+(seaN-F{0,1,0})*.51f);
    float nl=sat(dot(normCap,params.sun));
    float spec=powf(sat(dot(normCap,norm(params.sun-d))),51.f);
    float amount=detail*saturamp(0,1.16f,(q+.32f)*detail*3);
    F f=base*(1-shade*visibility*.60f);
    float reflected=.135f+.38f*fifth(1-sat(-dot(d,normCap)));
    F cap=base*(reflected+.52f*rim)+F{.076f,.119f,.181f}*(.09f+.15f*ny);
    cap=cap+sun*(visibility*(.16f*nl*(.23f+rim)+.82f*spec));
    return mix(base,mix(f,cap,edge),amount);
}
// Open bubbles in a thick foam layer. Each one is a dark pit whose far wall
// catches the sun. The result scales the foam colour.
static __noinline__ __device__ float foamPits(float u,float v,float scale,float share){
    float x=u*scale,y=v*scale;
    int i=__float2int_rd(x),j=__float2int_rd(y);
    unsigned k=scramble(0x7a3d91b5u*i+0x2c96e14fu*j);
    if((k>>24)*(1.f/255.f)>share)return 1.f;
    float q=((k>>17)&127)*(1.f/127.f);
    float r=.074f+.163f*q*q;
    float a=(frac1(x)-(.26f+.48f*(k&255)/255.f))/r,b=(frac1(y)-(.26f+.48f*((k>>8)&255)/255.f))/r;
    float s=a*a+b*b;
    if(s>2.6f)return 1.f;
    float inside=1.f-saturamp(.46f,1.03f,s);
    float side=(a*params.sun.x+b*params.sun.z)*rsqrtf(fmaxf(.003f,params.sun.x*params.sun.x+params.sun.z*params.sun.z));
    float ring=saturamp(.52f,1.f,s)*(1.f-saturamp(1.11f,2.5f,s));
    return (1.f-inside*(.71f-.17f*sat(-side)))*(1.f+ring*(.13f-.17f*side));
}
// Height of the thick layer. The slow tracer decides where it lies, noise
// carried with the water breaks up its trailing edge into streaks.
static __noinline__ __device__ float foamSheet(float x,float z,float t,float close,float& u,float& v,float& relief){
    float4 f=driftAt(x,z);
    u=x-f.x*.384f+.057f*sinf(1.48f*z+.45f*t);
    v=z-f.y*.391f-.033f*cosf(.87f*x+.32f*t);
    relief=octave(u*2.63f+4.1f,v*2.29f-1.7f);
    float streak=octave(u*7.9f+1.1f*relief,v*2.17f+9.3f);
    float s=f.z+.41f*(relief-.5f)+.36f*(streak-.5f);
    // Behind the solid front the layer thins out into loose bubbles.
    float loose=smoothNoise(u*127.f,v*121.f)*.53f+smoothNoise(u*283.f+7.f,v*271.f)*.47f;
    s+=close*.41f*(loose-.5f)*(1.f-saturamp(.47f,.79f,s))*(1.f-saturamp(.013f,.17f,f.w));
    return .81f*saturamp(.347f,.619f,s)+.19f*saturamp(.45f,.93f,s);
}
FN float foamFraction(F p,Hit h,float wave,float dist,float island,F d,F n,F sun,float visibility,F& froth){
    const float depth=h.flood;
    if(depth>(params.strand==1?1.39f:.805f)||depth<.00027f||p.z>10.9f)return 0;
    float4 flow=driftAt(p.x,p.z);
    float t=params.seaClock;
    float u=p.x-flow.x*.384f+.057f*sinf(1.48f*p.z+.45f*t);
    float v=p.z-flow.y*.391f-.033f*cosf(.87f*p.x+.32f*t);
    if(params.strand==1){
        v+=.69f*(p.y-params.tide);
        u+=.043f*sinf(14.2f*v+t*2.7f+.719f*p.x);
    }
    float foam=sat(.735f*h.foam+.174f*flow.z);
    // Turbulent, aerated swash and clearer slow rollers have different
    // bubble lifetimes. Attenuate foam in the sheltered cove at dusk.
    float open=saturamp(.49f,.65f,params.swell)*(1-saturamp(.683f,.762f,params.swell));
    float lowSun=1-saturamp(.024f,.197f,params.sun.y);
    float foamLife=(.328f+.491f*open+.143f*saturamp(.84f,.99f,params.swell))*(1-.708f*lowSun);
    if(params.strand==1)foamLife*=1.47f;
    if(params.strand==7)foamLife*=.671f;
    if(params.strand==9)foamLife=.273f;
    float field=octave(u*3.11f,v*3.69f+.044f*t);
    float tight=octave(10.21f*u+.57f*field,11.31f*v-.11f*t+1.53f*field+.19f*wave);
    float lift=saturamp(.013f,.115f,depth);
    float shallows=1-saturamp(.143f,.68f,depth);
    float lip=(1-saturamp(.004f,.055f,depth+(field-.5f)*.025f))*saturamp(.0004f,.008f,depth);
    float density=(foam*(.786f+.442f*field)+.251f*flow.w)*(.69f+.31f*open)+.35f*wave+.29f*island;
    float lace=membranes(u*3.91f+.56f*tight+.34f*field,v*4.68f+.31f*tight+.66f*field,.321f);
    float film=membranes(u*8.331f+tight*.96f,v*8.114f+.48f*field+tight,.272f);
    float holes=bubbles(u*4.217f+.9f*tight,v*4.61f+.8f*field,.831f,field);
    float troughs=1.36f*(field-.5f)+.73f*(tight-.48f)+.51f*(holes-1.f);
    float roll=saturamp(.618f,1.241f,density+.781f*troughs+.19f*lace+.079f*film);
    float cover=sat(roll*.91f+density*(.21f*lace+.114f*film+.106f*tight));
    cover=fmaxf(cover,lip*(.51f+.38f*field+.17f*lace)*saturamp(.12f,.58f,foam+.132f));
    cover*=shallows*(.46f+.54f*saturamp(.005f,.053f,depth))*foamLife;
    if(params.strand==0&&params.hall<.5f&&dist<34.f){
        float su,sv,relief,a,b,c;
        float close=1.f-saturamp(2.7f,10.3f,dist);
        float sheet=foamSheet(p.x,p.z,t,close,su,sv,relief)*(.06f+.94f*saturamp(.13f,.41f,params.sun.y))*(1.f-saturamp(.108f,.347f,depth));
        if(sheet>.004f){
            // Slope of the layer towards the sun, taken from a second sample.
            float2 to={params.sun.x,params.sun.z};
            float l=rsqrtf(fmaxf(.0025f,to.x*to.x+to.y*to.y))*.036f;
            float ahead=foamSheet(p.x+to.x*l,p.z+to.y*l,t,close,a,b,c);
            float slope=(sheet-ahead)*.73f+(relief-c)*2.17f;
            float pits=1.f;
            if(close>.01f)pits=1.f-close*(1.f-foamPits(su,sv,16.3f,.51f)*foamPits(sv+.31f,.17f-su,33.7f,.43f)*(1.f-.57f*(1.f-foamPits(su+.23f,sv-.41f,79.f,.67f))));
            float fine=.93f+.31f*(1.f-saturamp(1.3f,5.1f,dist))*(smoothNoise(141.f*su,137.f*sv)-.5f)+.13f*(octave(19.f*su,17.f*sv)-.5f);
            F thickFoam=F{.823f,.767f,.691f}*(F{.231f,.276f,.369f}+sun*(visibility*(.319f*sat(params.sun.y+.17f)+.107f)*sat(1.f+1.31f*slope)));
            thickFoam=thickFoam*(pits*fine);
            float keep=sat(sheet*1.21f);
            if(cover<.003f){froth=thickFoam;return keep*.976f;}
            float share=keep/(keep+cover*(1.f-keep)+.0001f);
            F lace3=froth*((.80f+.28f*tight+.13f*field)*.679f);
            froth=mix(lace3,thickFoam,share);
            return fmaxf(keep*.976f,sat(cover+keep-cover*keep));
        }
    }
    if(cover<.003f)return 0;
    float low=octave(23.5f*u+1.6f*tight,22.64f*v+field);
    float grain=smoothNoise(279.f*u+3*tight,291.f*v+field);
    float detail=(1-saturamp(1.98f,6.12f,dist))*saturamp(.045f,.27f,-d.y);
    float shape=.80f+.28f*tight+.13f*field+.29f*(low-.46f)+.27f*detail*(grain-.5f);
    float crest=saturamp(.0f,.26f,cover)*(1-saturamp(.27f,.92f,cover));
    froth=froth*((shape-.107f*crest-.103f*lift)*.679f)*F{1.01f,.948f,.908f};
    froth=bubbleCaps(u+v*.143f,v-u*.143f,d,n,froth,sun,visibility,19.72f,detail);
    froth=bubbleCaps(u*.866f-v*.5f,v*.866f+u*.5f,d,n,froth,sun,visibility,54.32f,detail*detail*.82f);
    return sat(cover);
}
FN float sunFlash(F N,F V,float roughness){
    float alpha=roughness*roughness;
    float cosH=sat(dot(N,norm(params.sun+V)));
    float den=(1.f+(alpha-1.f)*(cosH*cosH));
    float fres=.020f+.98f*fifth(1-sat(dot(V,norm(params.sun+V))));
    return fminf(32.f,fres*alpha/(4*3.141593f*den*den*fmaxf(.08f,dot(V,N))));
}

// Forward projection of refracted sun rays. Each ray carries the same area
// of the incident wavefront, with bilinear energy deposition on the seabed.
FN float2 lightSurface(float x,float z){
    float4 cell=sampleCoast(x,z);
    if(z<9.5f)return {cell.x,cell.y+impactWave(x,z,cell.y-cell.x)};
    float t=params.seaClock;
    float a=sinf(.77f*z+.085f*x+2.10f*t+.3f*sinf(.38f*x));
    float wave=.158f*a+.050f*(a*a-.5f)+.065f*sinf(1.09f*z-.22f*x+2.86f*t)
          +.045f*sinf(.48f*z+.32f*x+1.91f*t);
    float y=params.tide+shoal_wave::train(z,x,t,params.swell,wave*params.swell,params.strand)+crossWaves(x,z,t)*params.swell;
    return {cell.x,y+impactWave(x,z,y-cell.x)};
}
FN void photon(uint3 coord){
    float x=(coord.x+.5f)*(32.f/2304)-16;
    float z=(coord.y+.5f)*(32.f/2304)-6;
    float2 H=lightSurface(x,z);
    if(H.y-H.x<.025f)return;
    const float h=.052f;
    float sx=lightSurface(x+h,z).y-lightSurface(x-h,z).y;
    float sz=lightSurface(x,z+h).y-lightSurface(x,z-h).y;
    F pos={x,H.y,z};
    // Farther out the bank is sheltered from the cross-sea. Preserve
    // impact wakes and the long swell while damping the capillary band.
    bool bank=params.swell>.50f&&params.swell<.75f;
    float lee=bank?saturamp(8.42f,14.f,z):0;
    F n=norm(F{-sx,2*h,-sz}+ripples(pos,0,1.27f-.921f*lee)*(2*h));
    // Short, wind-driven capillary waves ride on top of the main swell.
    float time=params.seaClock;
    float delta=.039f;
    float u=2.21f*x+.72f*sinf(1.38f*z+.61f*time)+.45f*time;
    float v=2.21f*z+.55f*cosf(1.53f*x+.33f*time)+.67f*time;
    float slopeX=smoothNoise(u+delta,v)-smoothNoise(u-delta,v);
    float slopeZ=smoothNoise(u,v+delta)-smoothNoise(u,v-delta);
    float ripple=sinf(7.79f*x-3.72f*z+2.01f*sinf(3.43f*x-2.2f*z)+2.4f*time);
    float waves=sinf(5.2f*x+8.8f*z+1.33f*sinf(2.22f*x+3.1f*z)+3.71f*time);
    float noon=saturamp(.231f,.743f,params.sun.y);
    float causticStudy=params.swell<.5f?noon:0;
    n=norm(n+F{1.18f*slopeX+.048f*ripple+.052f*waves,0,1.18f*slopeZ+.05f*waves-.028f*ripple}*(1.f-.851f*lee));
    if(causticStudy>0.f){
        float phase=2.118f*x+1.12f*z+time*.891f;
        // Noise bends the wave trains, so no regular net appears.
        float a=16.78f*x-10.594f*z+3.46f*time+2.106f*sinf(phase)+9.1f*smoothNoise(1.37f*x+.21f*time,1.19f*z-.17f*time);
        float b=15.893f*z+9.86f*x+4.29f*time+2.f*cosf(1.84f*z+.94f*time)+8.3f*smoothNoise(1.61f*z+.23f*time,1.43f*x+5.7f);
        float f=cosf(a)-.616f*sinf(b);
        float g=.58f*cosf(a)+sinf(b);
        n=norm(n+F{f,0,g}*(.078f*causticStudy));
    }
    F T;
    if(!snell(-params.sun,n,.75188f,T))return;
    if(T.y>=-.025f)return;
    float t=(H.y-H.x)/-T.y;
    float bed=sampleCoast(x+T.x*t,z+T.z*t).x;
    t=(H.y-bed)/-T.y;
    float a=(x+T.x*t+16)*24-.5f,b=(z+T.z*t+6)*24-.5f;
    int i=__float2int_rd(a),j=__float2int_rd(b);
    if(unsigned(i)>=767u||unsigned(j)>=767u)return;
    float* dest=params.solar+j*768+i;
    a-=i;b-=j;
    float weight=1.f/9.f;
    atomicAdd(dest,weight*(1-a)*(1-b));
    atomicAdd(dest+1,weight*a*(1-b));
    atomicAdd(dest+768,weight*(1-a)*b);
    atomicAdd(dest+769,weight*a*b);
}
FN float focusAt(float x,float z){
    float a=(x+16.f)*24.f-.5f,b=(z+6.f)*24.f-.5f;
    int ix=__float2int_rd(a),iy=__float2int_rd(b);
    if(unsigned(ix)>=767u||unsigned(iy)>=767u)return 1;
    a-=ix;b-=iy;float* p=params.solar+iy*768+ix;
    return (p[0]*(1-a)+p[1]*a)*(1-b)+(p[768]*(1-a)+p[769]*a)*b;
}
FN F bottomLight(F deep,F pos,float l,float w){
    if(params.sun.y<.025f||l<.004f)return deep;
    float caustic=fminf(4.4f,focusAt(pos.x,pos.z));
    float k=1.f+(caustic-1)*saturamp(.091f,.531f,l)*w*(1.f-saturamp(1.17f,2.76f,l)*.62f)*(1.f-saturamp(7.f,15.f,l));
    float day=saturamp(.283f,.646f,params.sun.y);
    if(day>.001f){
        float focus=params.swell<.5f?1.275f:.788f;
        float detail=1.f+(caustic-1.f)*focus*saturamp(.073f,.488f,l)*(1.f-saturamp(3.9f,8.f,l));
        k+=day*(fmaxf(.114f,detail)-k);
    }
    if(params.swell>.5f&&params.swell<.75f&&pos.z>9.f){
        float wake=0;
        #pragma unroll 1
        for(unsigned j=0;j<params.wakeCount;j++){
            float4 w=params.wakes[j];
            float dx=pos.x-w.x,dz=pos.z-w.y;
            float radius=sqrtf(dx*dx+dz*dz);
            float t=params.time-w.z;
            float wave=saturamp(.07f,.33f,t)*(1-saturamp(1.34f,2.4f,t));
            wake=fmaxf(wake,wave*(1-saturamp(.41f,1.31f,fabsf(radius-.99f*t))));
        }
        float calm=saturamp(9.f,14.f,pos.z);
        float depthFactor=.463f-.239f*calm;
        float gain=depthFactor+(1.44f-depthFactor)*wake;
        k=fmaxf(.194f,1.f+(caustic-1.f)*gain);
    }
    return deep*k;
}
FN F seaTransport(Hit h,F p,F d,Sequence& rng,bool below){
    float height=h.flood;
    float3 N=h.geometric;
    if(below)N=-N;
    float wet=saturamp(.006f,.169f,height);
    float sheltered=1.f-saturamp(.013f,.311f,height);
    float quiet=1.f-saturamp(.039f,.254f,params.sun.y);
    float wind=sat(.26f+.74f*params.swell);
    // Viscous damping in a receding film leaves a short mirror path on
    // sloping sand. Retain the steep normals of a crest and moving wakes.
    float pool=sheltered*(.731f+.201f*quiet)*(1-saturamp(.18f,.59f,h.foam));
    F horizon={0.f,below?-1.f:1.f,0.f};
    F filmNormal=norm(mix(N,horizon,pool));
    float waterDetail=below?2.871f:1.168f;
    if(params.swell<.5f)waterDetail=1.83f+4.661f*saturamp(.28f,.741f,params.sun.y);
    if(below)waterDetail*=1.939f;
    if(params.strand==1){
        waterDetail*=.814f+.83f*saturamp(2.4f,8.9f,h.t)-.86f*saturamp(10.f,27.f,h.t);
        wet=fmaxf(wet,.427f*saturamp(.004f,.041f,height));
    }
    if(params.strand==1&&h.foam>.32f)waterDetail*=1.f+.478f*h.foam;
    if(params.strand==7)waterDetail*=.593f;
    if(params.strand==8)waterDetail*=.327f;
    if(params.strand==9)waterDetail*=.319f;
    if(params.strand==10)waterDetail*=.43f;
    if(params.strand>=11)waterDetail*=.61f;
    F n=norm(filmNormal+ripples(p,h.t,wet*wind*waterDetail*(1.f-.438f*quiet)));
    float storm=below?0.f:stormMask(p.y);
    // The foot of the great wave is as torn and murky as its crest.
    if(!below&&params.strand==0&&params.hall<.5f&&params.swell<.5f&&params.surge>6.f&&params.surge<16.f)
        storm=fmaxf(storm,saturamp(.03f,.19f,height)*(1.f-saturamp(13.f,16.f,params.surge)));
    if(storm>.01f){
        // The height is part of the pattern coordinate. Otherwise the
        // steep front would show stripes from top to bottom.
        float e=.009f+.0019f*h.t,zz=p.z-1.31f*p.y,s0=stormHeight(p.x,zz,params.seaClock,2);
        float along=s0-stormHeight(p.x+e,zz,params.seaClock,2),down=s0-stormHeight(p.x,zz+e,params.seaClock,2);
        n=norm(n+F{along,-1.31f*down*(1.f-sat(fabsf(N.y))),down}*(storm*1.07f/e));
    }
    if(dot(d,n)>-.005f)n=norm(n-d*(dot(d,n)+.005f));
    F refl=bounced(d,n);
    if(storm>.01f&&refl.y<.031f){
        // On a rough sea the next slope sends the ray back up to the sky.
        refl.y+=(.031f+.37f*fabsf(refl.y)-refl.y)*storm;refl=norm(refl);
    }
    float nv=sat(dot(-d,n));
    float fres=.0204f+.9796f*fifth(1-nv);
    F sun=beam();
    float shadowVis=shadow(p,N);
    F T={};
    bool pass=snell(d,n,below?1.33333f:.75f,T);
    float span=121.f;
    F R=reflectPath(p+n*.0012f,refl,false,rng,{.117f,.077f,.052f},&span);
    if(below){
        // Internal reflection sees the bottom through a second length
        // of water. Its colour and contrast decay along that leg too.
        float distance=fminf(span,42.f);
        F extinction={expf(-.476f*distance),expf(-.251f*distance),expf(-.181f*distance)};
        float quiet=1.f-saturamp(.081f,.483f,params.sun.y);
        float shallow=1.f-saturamp(.36f,3.8f,height);
        F veil=mix({.021f,.228f,.278f},{.142f,.167f,.186f},quiet);
        float sunward=powf(sat(dot(d,params.sun)),7.f);
        F upper=veil*F{.63f,.73f,.83f}+F{.101f,.154f,.163f}*shallow;
        R=mix(upper,R*F{.744f,.821f,.783f},.84f)*extinction+veil*(unit(1)-extinction);
        float cloud=octave(.91f*p.x+.076f*params.seaClock,.966f*p.z+.181f*params.seaClock);
        R=R+F{.232f,.297f,.297f}*(sat(.092f+.686f*cloud)*quiet);
        R=mix(R,veil*(.812f+.552f*cloud),quiet*.347f);
        R=R+F{.646f,.339f,.163f}*(sunward*quiet*saturamp(.31f,.81f,cloud));
        // Light scattered around Snell's window. Fine normal changes at
        // the interface split the sun into moving highlights.
        float elevation=sat(params.sun.y);
        float sky=1.f-quiet;
        F innerSun=norm({.75f*params.sun.x,sqrtf(.4375f+.5625f*elevation*elevation),.75f*params.sun.z});
        float axial=sat(dot(d,innerSun));
        float haze=powf(axial,11.f);
        F halo=F{.167f,.394f,.372f}*(haze*.69f+powf(axial,37.f)*.327f);
        if(!pass)return R+halo*sky;
        F exterior=reflectPath(p-n*.0018f,T,false,rng);
        float caustic=powf(sat(dot(T,params.sun)),37.f);
        float spec=powf(sat(dot(T,params.sun)),510.f);
        F direct=F{1.f,.957f,.689f}*(caustic*.47f+spec*2.88f);
        exterior=mix(exterior,exterior*F{.47f,.692f,.511f}+veil*.483f,sky*.752f);
        return mix(exterior+direct*sky,R,fres)+halo*sky;
    }
    if(!pass)return R*.66f;
    // Beer-Lambert transport to the actual hit, including moved rigid bodies.
    F optical={.721f,.245f,.159f};
    float depth=20;
    float ambient=saturamp(-.15f,.23f,params.sun.y);
    F floor=F{.112f,.082f,.057f}*(.04f+.89f*ambient);
    Hit hit;
    float rockfoam=0;
    // The projected depth of a millimetre film can be smaller than a
    // normal ray offset. Trace from just above that surface, excluding the
    // water mask, so the refracted ray cannot start below the actual sand.
    F subStart=p+n*(height<.022f?.0081f:-.00056f);
    if(cast(subStart,T,hit,.00012f,.00069f,false,3)){
        F Q=subStart+T*hit.t;
        F B=dot(hit.n,T)>0?-hit.n:hit.n;
        float sunVis=hit.t<.15f?shadowVis:shadow(Q,hit.geometric);
        depth=fminf(sqrtf(sq(Q-p)),20.f);
        rockfoam=hit.material==11?0:1-saturamp(.05f,.30f,depth);
        float thin=saturamp(.00f,.068f,depth);
        float illumination=B.y;
        F fill=mix({.427f,.535f,.708f},{.354f,.461f,.646f},thin);
        float diffuse=.57f+.38f*sat(.5f+.5f*illumination);
        floor=hit.albedo*(sun*(sunVis*sat(dot(B,params.sun))*.785f)+fill*((.168f+.839f*ambient)*diffuse));
        // Diffuse return off the saturated pool walls keeps a recessed
        // area from turning featureless when the sun is at a low angle.
        if(hit.material==11)floor=floor+F{.037f,.043f,.055f}*(.18f+ambient)*(1-sunVis)*diffuse;
        floor=bottomLight(floor,Q,depth,(params.strand?.057f:.359f)*sunVis);
        if(hit.material==Metal||hit.material==Glass)floor=reflectPath(p-n*.0012f,T,false,rng);
    }
    if(depth>10&&height<.048f)depth=height*2;
    float depthPath=depth*(params.swell>.5f&&params.swell<.75f?1.f+1.547f*saturamp(11.f,19.f,p.z):1.f);
    F trans={expf(-optical.x*depthPath),expf(-optical.y*depthPath),expf(-optical.z*depthPath)};
    float sunHeight=saturamp(-.07f,.46f,params.sun.y);
    float deep=saturamp(.32f,3.8f,height);
    float back=sat(dot(params.sun,d))*wet;
    float forward=powf(back,4.f)*sat(.58f-dot(n,params.sun));
    F scatter=mix({.024f,.291f,.245f},{.012f,.114f,.172f},deep);
    scatter=scatter*(.044f+.978f*sunHeight)*(.37f+.63f*shadowVis);
    scatter=scatter+F{.049f,.173f,.128f}*forward*shadowVis*(1.f-deep);
    if(storm>0.f){
        // Stirred-up sand and air make it nearly opaque within a hand's depth.
        float murk=storm*(1.f-expf(-9.7f*depthPath)),pz=p.z-1.31f*p.y;
        trans=trans*(1.f-.94f*murk);
        // The murky body itself is lit like a rough surface, with lighter
        // streaks of air pulled out along the current.
        float tc=params.seaClock;
        float churn=octave(p.x*1.9f+.4f*tc,pz*2.7f+1.9f*tc)*.61f+octave(p.x*7.3f-.6f*tc,pz*8.9f+4.1f*tc)*.39f;
        float streaks=ridge(p.x*3.7f+1.9f*churn,pz*1.57f+2.3f*tc)*saturamp(.43f,.71f,churn);
        float relief=sat(.41f+.37f*n.y+1.93f*(n.x*params.sun.x+n.z*params.sun.z));
        F body=F{.083f,.097f,.129f}*(.31f+1.31f*churn)+F{.171f,.167f,.181f}*(.79f*streaks);
        scatter=mix(scatter,body*((.23f+1.31f*ambient)*(.37f+1.13f*relief))+sun*F{.043f,.031f,.023f}*(relief*(.3f+.7f*shadowVis)),.91f*murk);
    }
    F water=floor*trans+scatter*(unit(1)-trans);
    if(params.strand==1){
        float channel=saturamp(.047f,.377f,height);
        float reach=saturamp(1.6f,7.3f,p.z);
        F shallows=F{.083f,.165f,.164f}*(.706f+.378f*shadowVis);
        water=mix(water*F{.752f,.846f,.96f},shallows,channel*reach*.66f);
        float away=saturamp(-.779f,.056f,-dot(d,params.sun));
        F backlight=F{1.071f,.948f,.901f};
        F shorelight=F{1.258f,1.047f,.986f};
        R=R*mix(backlight,shorelight,away);
        // Keep the solar reflection inside a filtered cone as the
        // direction crosses zero elevation between neighbouring waves.
        float high=saturamp(6.6f,19.f,h.t);
        float pitch=saturamp(.073f,-.044f,refl.y)*high;
        if(pitch>0){
            F path=norm({refl.x,.064f+.211f*fabsf(refl.y),refl.z});
            F farSky=beachSky(path,false);
            R=mix(R,farSky*.614f,pitch*.802f);
        }
        water=water*mix(F{1.111f,.983f,.879f},F{1.419f,1.124f,1.031f},away);
        // Unresolved short waves disperse the reflected sky close to
        // the horizon. A narrow specular star remains on the solar path.
        float outer=saturamp(14.f,51.f,h.t);
        float solar=powf(sat(dot(refl,params.sun)),39.f);
        float chop=octave(p.x*.174f+.033f*params.time,p.z*.98f+.937f*params.time);
        float gloss=outer*(.41f+.527f*saturamp(.22f,.721f,chop))*(1.f-.611f*solar);
        R=mix(R,F{.043f,.088f,.148f}*(.625f+.689f*chop),gloss);
        R=R*mix(unit(1),{.902f,.94f,.962f},saturamp(8.f,17.f,h.t)*(1-.81f*solar));
        water=mix(water,water*F{.602f,.844f,.918f},.79f*outer);
        float shore=saturamp(4.79f,10.7f,h.t)*(1-saturamp(21.f,58.f,h.t));
        float incoming=saturamp(.25f,.926f,dot(d,params.sun));
        F hazy=F{.419f,.353f,.265f}*(.58f+.49f*solar);
        water=mix(water,hazy,.204f*shore*incoming);
        // Long, pale return from the sky through the last centimetres.
        float beach=saturamp(.59f,.121f,height)*saturamp(.4f,.789f,dot(d,params.sun));
        water=water+F{.146f,.128f,.094f}*(beach*.542f*shadowVis);
        F pearl=F{.119f,.13f,.164f};
        water=mix(water,pearl,.256f*(1.f-incoming)*saturamp(.041f,.252f,height));
        float roller=crestSupport(p,N,h.foam,height,h.t);
        if(roller>0.f){
            F green=F{.033f,.131f,.079f}*(.6f+.92f*shadowVis);
            water=mix(water,green,roller*.819f);
            R=mix(R,R*F{.238f,.41f,.384f},roller);
        }
    }
    if(params.swell<.75f)water=water*mix(unit(1),{.737f,1.066f,1.22f},saturamp(.19f,.81f,height));
    if(params.swell>.5f&&params.swell<.75f){
        float outer=saturamp(8.89f,18.653f,p.z);
        water=water*mix(unit(1),{.337f,.391f,.469f},outer);
        R=R*mix(unit(1),{.748f,.793f,.855f},outer);
    }
    if(params.hotB.w>.017f||params.fuelCount||params.burning>.004f){
        float pass=1;
        F fire=fireField(p,refl,span,scramble(unsigned(fabsf(p.x)*353552.f)),pass);
        R=R*pass+fire;
    }
    // Sunlight enters opposite the breaking front and exits through a
    // shorter optical path near the crest. The blue-green component
    // survives red absorption through the deeper part of the wave.
    float waveSlope=saturamp(.017f,.197f,-n.z);
    float crest=saturamp(.024f,.218f,p.y-params.tide);
    float litFace=waveSlope*crest*shadowVis*sunHeight*(1.f-saturamp(.674f,1.58f,height));
    water=water+F{.058f,.341f,.255f}*litFace*(.27f+.73f*back)*(params.strand==1?.424f:1.f);
    if(params.swell<.5f){
        float low=1.f-saturamp(.11f,.393f,params.sun.y);
        float storm=saturamp(-.76f,.28f,params.surge)*(1.f-saturamp(15.f,23.f,params.surge));
        float wall=saturamp(.065f,1.11f,p.y-params.tide);
        water=water*mix(unit(1),{.728f,.588f,.483f},low);
        float shaded=low*storm*wall;
        R=R*mix(unit(1),{.32f,.326f,.391f},shaded);
        water=mix(water,F{.053f,.047f,.066f},.84f*shaded);
    }
    F c=mix(water,min3(unit(11),R),fres);
    float flare=sunFlash(n,-d,.011f+.017f*saturamp(8,100,h.t));
    if(params.strand==1){
        // Resolve capillary-scale glitter with a finite angular footprint.
        float strength=saturamp(1.9f,4.9f,h.t);
        flare=(.034f+.027f*strength)*sunFlash(n,-d,.046f+.046f*saturamp(3,17,h.t))+.012f*flare;
    }
    c=c+sun*(shadowVis*flare*saturamp(.003f,.029f,height));
    float slope=saturamp(.06f,.46f,1-n.y);
    F froth=F{.878f,.874f,.905f}*(F{.361f,.417f,.569f}+sun*shadowVis*(.506f*sat(dot(n,params.sun))+.116f));
    float white=foamFraction(p,h,slope,h.t,rockfoam,d,n,sun,shadowVis,froth);
    // A compact roller entrains air at its crest, distinct from the lace
    // pattern carried back out to sea by the current.
    float breaking=crest*waveSlope*saturamp(.097f,.418f,h.foam)*saturamp(.053f,.224f,height);
    if(params.strand==1){
        float drop=saturamp(.27f,.566f,1-n.y);
        float face=saturamp(.238f,.506f,p.y-params.tide)*saturamp(.09f,.7f,-n.z);
        float offshore=saturamp(4.5f,7.5f,p.z)*(1.f-saturamp(10.2f,13.43f,p.z));
        breaking=fmaxf(breaking,face*offshore);
        float rise=saturamp(.046f,.368f,p.y-params.tide)*offshore;
        c=mix(c,c*F{.302f,.407f,.388f}+F{.029f,.053f,.036f},.876f*rise);
        float bubble=octave(9.34f*p.x,8.51f*p.z+19.364f*params.time+5.33f*p.y);
        float cap=saturamp(.498f,.837f,bubble+.177f*face+.059f*drop);
        white=fmaxf(white,rise*cap*(.319f+.465f*face));
        froth=froth*mix(unit(1),{.781f,.779f,.944f},rise);
    }
    if(breaking>.01f&&height<.92f){
        float skin=p.z+(params.strand==1?.919f*p.y:0.f);
        float flecks=octave(17.3f*p.x,16.9f*skin+params.seaClock*1.73f);
        float fizz=saturamp(.284f,.818f,flecks+.214f*breaking);
        float crestCover=.79f*fizz*breaking*(1.f-saturamp(.59f,.919f,height));
        white=fmaxf(white,crestCover);
    }
    white*=1.f-.91f*storm;
    // Thin swash is nearly transparent at the wet edge. Let the refracted
    // bottom win over the Fresnel approximation at a disappearing interface.
    float meniscus=saturamp(.0f,.013f,height);
    if(params.swell<.5f&&params.surge>0&&params.surge<20){
        float eraser=1.f-saturamp(9.9f,14.f,params.surge);
        white*=1.f-.718f*eraser;
    }
    if(params.strand==1){
        float shape=crestSupport(p,N,h.foam,height,h.t);
        float v=octave(8.13f*p.x+.714f*p.z,7.782f*(p.z+.87f*p.y)+8.66f*params.time);
        float rim=saturamp(.369f,.891f,v+shape*.26f);
        white=fmaxf(white*(.667f+.355f*rim),shape*rim*.616f);
        float sunward=saturamp(.602f,.856f,dot(d,params.sun));
        F veil=F{.023f,.019f,.014f}*(sunward*shape);
        c=c*mix(unit(1),{.697f,.718f,.796f},sunward*shape)+veil;
        float crestSun=saturamp(-.61f,-.21f,-dot(d,params.sun));
        froth=froth*mix({.678f,.686f,.726f},{1.046f,1.022f,1.178f},crestSun);
        if(height<.217f&&h.t<8.5f){
            float wet=1.f-saturamp(.008f,.157f,height);
            float facing=sat(1.f+dot(d,N));
            float coat=.086f+.611f*powf(facing,2.1f);
            c=mix(c,min3(R,unit(4.31f)),wet*coat);
        }
    }
    if(params.strand==9){
        float low=1.f-saturamp(.204f,.34f,params.sun.y);
        float4 w=params.stoneWash;
        float near=saturamp(.008f,.061f,height)*(1.f-saturamp(.546f,1.56f,height));
        float radial=sqrtf((p.x-w.x)*(p.x-w.x)+(p.z-w.z)*(p.z-w.z));
        float t=params.seaClock;
        float4 flow=driftAt(p.x,p.z);
        float x=p.x-w.x,z=w.z-p.z;
        float u=x-.137f*flow.x,v=z+.481f*flow.y;
        float turbulent=octave(6.7f*u-.171f*t,7.2f*v-1.6f*t);
        float plume=(turbulent-.512f)*.211f+.048f*sinf(9.49f*z-t*3.13f);
        float ripple=smoothNoise(118.f*u-4.45f*t,96.f*v+1.6f*t);
        float wavelet=octave(17.91f*u+.52f*plume,20.73f*v-t*2.186f);
        float incident=saturamp(.067f,.232f,w.y+.031f);
        float ring=1-saturamp(.025f,.154f,fabsf(radial-.166f+plume+.123f*(wavelet-.51f)));
        float skirt=saturamp(.226f,.038f,fabsf(x+.164f*z+plume)+.041f*z);
        float tail=saturamp(.043f,.238f,z)*saturamp(1.71f,.317f,z)*skirt;
        float air=w.w*near*sat((.124f+.245f*incident)*ring+tail*(.379f+.252f*wavelet));
        float churn=saturamp(.124f,.841f,1.29f*turbulent+.377f*(ripple-.5f));
        float fog=1.f-expf(-11.77f*depth);
        float cloud=near*low*(.017f+.082f*fog)*(1.f-.473f*sat(.89f*shadowVis-.17f));
        F skyColor=F{.348f,.399f,.441f};
        F silt=F{.107f,.091f,.081f}*low;
        F mist=skyColor*(cloud*(.743f+.54f*quiet));
        float sunlit=powf(sat(dot(refl,params.sun)),16.f);
        float fading=saturamp(.28f,.86f,radial);
        float tint=low*near*saturamp(.013f,.311f,p.z-w.z);
        float halo=low*near*(.019f+.182f*sunlit+.025f*fading)+.109f*tint;
        F returnPath=mix(c*F{.809f,.847f,.919f},silt,.182f*low*near);
        if(near>.001f){
            float shine=.021f+.117f*sat(1.f+dot(d,N))+.061f*powf(sat(dot(refl,params.sun)),6.f);
            returnPath=mix(returnPath,R*.461f,near*low*shine);
        }
        c=returnPath+mist+F{.291f,.341f,.423f}*halo;
        if(rockfoam>.21f)c=mix(c,c*F{.435f,.617f,.817f},w.w*.76f);
        float broil=(.052f+.508f*churn+.46f*ripple)*air;
        float film=saturamp(.264f,.473f,w.w);
        float mask=low*near*(1.f-saturamp(.256f,.35f,radial));
        c=c*(1.f-.213f*mask*film);
        float glossy=low*near*saturamp(.411f,.79f,fading)*sat(.081f+.467f*sunlit);
        float field=octave(p.x*11.37f-.038f*t,p.z*13.53f+.13f*t);
        float rippleShade=1-saturamp(.104f,.222f,w.y);
        float reflectedSky=low*near*(1.f-saturamp(.017f,.74f,height))*fading;
        c=mix(c,c*F{.881f,.917f,.931f},.551f*near*fading);
        c=c+F{.161f,.207f,.274f}*(tint*.146f*reflectedSky);
        white=fmaxf(white,.069f*low*near*(field+.38f));
        c=c*(1-.22f*mask*(1.f-rippleShade));
        c=c+F{.173f,.18f,.209f}*(glossy*(.385f+.399f*field));
        white=fmaxf(white*(1.f-.824f*low),broil*(.261f+1.116f*wavelet));
        float pin=saturamp(.77f,.926f,smoothNoise(u*278.431f,v*321.15f));
        froth=mix(froth,F{.694f,.631f,.586f}*(.312f+.381f*churn+.281f*ripple),low*.786f);
        float bubble=pin*(.12f+.88f*churn)*near*(.15f+.586f*air)*low;
        c=c+F{.76f,.753f,.713f}*bubble;
    }
    if(params.strand>=10&&params.sun.y<.3f){
        // Churned sand and fine bubbles return the low light. The surf is
        // milky instead of clear, with a broad sheen from the bright sky.
        float day=saturamp(-.13f,.02f,params.sun.y);
        float silt=(1.f-expf(-height*(params.strand==12?6.1f:3.1f)))*(1.f-.77f*saturamp(7.f,27.f,h.t));
        F murk=F{.191f,.178f,.147f}*(.27f+.73f*day);
        c=mix(c,murk*.63f+R*.37f,(params.strand==12?.59f:.37f)*silt);
    }
    if(params.strand==8){
        float lee=saturamp(7.7f,25.f,h.t);
        F mist=F{.125f,.177f,.267f}*(.971f+.241f*brightness(c));
        c=mix(c,mist,lee*.557f);
    }
    F waterOut=mix(floor,mix(c,froth,white),meniscus);
    float dry=1-saturamp(.0001f,.009f,height);
    if(dry>0){
        F wetBed=F{.18f,.124f,.076f}*(sun*(sat(params.sun.y)*shadowVis)+F{.32f,.38f,.46f}*(.28f+.6f*ambient));
        waterOut=mix(waterOut,wetBed,dry*(1-saturamp(.14f,.38f,depth))*.114f);
    }
    return waterOut;
}

// Incorporate the two window openings into the direct lighting integral.
// The estimator samples the finite area of the opening and tests the ray
// all the way to it, including chairs, taps, mullions and shelf supports.
static __noinline__ __device__ F windowLight(F point,F n,F N,Sequence& rng){
    bool north=point.z>6.f;
    F normal=north?F{0,0,-1}:F{1,0,0};
    float area=north?9.341f:12.771f;
    F energy={};
    int count=params.quality>=2?8:4;
    #pragma unroll 1
    for(int k=0;k<count;k++){
        float a=(float(k&1)+rng.sample())*.5f;
        float b=(float(k>>1)+rng.sample())*(2.f/count);
        float z=a*3.638f-2.104f;
        float h=2.77f+.471f*(1.646f-z);
        F window=north?F{3.006f*a-1.828f,.04f+3.073f*b,16.599f}:F{-6.953f,b*h,z};
        F delta=window-point;
        float r=fmaxf(.106f,sqrtf(sq(delta)));
        F ray=delta/r;
        float flux=sat(dot(n,ray))*sat(-dot(normal,ray));
        if(flux<.002f||dot(N,ray)<-.02f)continue;
        unsigned blocked=1;
        optixTrace(params.scene,point+N*.0011f,ray,.0005f,r,0.f,1,
            OPTIX_RAY_FLAG_TERMINATE_ON_FIRST_HIT|OPTIX_RAY_FLAG_DISABLE_CLOSESTHIT,0,1,0,blocked);
        if(blocked)continue;
        float angle=sat(.42f+.66f*ray.y);
        F sky=mix({.543f,.482f,.414f},{.79f,.896f,1.219f},angle);
        float weight=fminf(1.37f,flux*area/(3.14159265f*r*r));
        energy=energy+sky*weight;
    }
    return energy*params.skyGain*((north?1.363f:1.817f)/count);
}
static __noinline__ __device__ F roomReflection(F p,F d,F n,F N,Hit h,Sequence& rng){
    bool steel=h.material==20;
    bool wood=h.material==21;
    float blur=steel?.169f:wood?.144f:.053f;
    F reflected=bounced(d,n);
    F tangent=norm(cross(n,fabsf(n.y)>.82f?F{0,0,1}:F{0,1,0}));
    F vertical=cross(n,tangent);
    float phi=6.2831853f*rng.sample();
    F sum={};
    int steps=params.quality>=2?9:4;
    #pragma unroll 1
    for(int k=0;k<steps;k++){
        float si,co;
        sincosf(phi+2.39996323f*k,&si,&co);
        float radius=blur*sqrtf((k+.153f+rng.sample()*.67f)/steps);
        F m=norm(n+radius*(tangent*(co*(steel?.32f:1.f))+vertical*si));
        F r=bounced(d,m);
        if(dot(r,N)<.001f)r=reflected;
        F value=reflectPath(p,r,false,rng,{},nullptr,.0143f);
        sum=sum+min3(unit(5.47f),value);
    }
    return sum/steps;
}
#include "port.cuh"
FN void sampleWorld(F d,unsigned idx,unsigned height){
    Sequence rng{scramble(idx^(params.frame*0x9e3779b9u))};
    Hit h;
    float cone=sqrtf(sq(params.up))*2.f/height;
    PortSample port={false,params.density?.00037f:.045f,0.f,40.f};
    if(params.hall<.5f)port=cameraPort(d);
    if(!cast(params.eye,d,h,port.start,cone)){
        F skyColor=environment(d),w{};
        if(port.wet)skyColor=waterHaze(d);
        if(params.forestMode)humidAir(d,170.f,skyColor,w,rng);
        if(params.hall<.5f&&(params.hotB.w>.017f||params.fuelCount||params.burning>.004f)){
            float pass=1;
            F fire=fireField(params.eye,d,450,idx,pass);
            skyColor=skyColor*pass+fire;
        }
        params.direct[idx]=vec4(skyColor,450);
        params.indirect[idx]=vec4({},1);
        params.normals[idx]=vec4(-d,0);
        params.guide[idx]=vec4({},1);
        params.motion[idx]=vec4(params.prev.eye+d*450,.855f);
        return;
    }
    float fractionWet=0;
    F filmColor={};
    if(!port.wet&&h.material==12&&h.flood<.038f){
        Hit dry;
        if(cast(params.eye,d,dry,fmaxf(.04f,h.t-.134f),cone,false,3)&&dry.material==11&&dry.t<h.t+.247f){
            fractionWet=saturamp(.0029f,.038f,h.flood);
            if(fractionWet>.003f)filmColor=seaTransport(h,params.eye+d*h.t,d,rng,false);
            dry.wet=1;dry.rough=.247f;
            h=dry;
        }
    }
    F point=params.eye+h.t*d;
    if(port.wet&&h.material==11)h.rough=.948f;
    bool inner=dot(d,h.geometric)>0;
    F n=inner?-h.n:h.n;
    F N=inner?-h.geometric:h.geometric;
    if(dot(d,n)>-.002f)n=norm(n-d*(dot(d,n)+.002f));
    float ndv=sat(-dot(d,n));
    float m=1.f-ndv;
    float eps=fmaxf(.00084f,h.t*.000045f);
    if(h.material==Glass&&h.wet>.7f)eps=fminf(.00186f,.00046f+.006f*h.t);
    F origin=point+N*eps;
    F lit={},noisy={};
    F filterWeight=h.albedo;
    float persistent=.93f;
    bool wood=h.material==Wood||h.material==Bark||h.material==24;
    if(params.fuelCount&&wood){
        float scorch=0;
        for(unsigned j=0;j<params.fuelCount;j++){
            const BurningWood& log=params.firewood[j];
            float gap=flameDistance(point,xyz(log.a),xyz(log.b));
            scorch=fmaxf(scorch,(params.strand>=10?saturamp(.387f,.139f,gap):saturamp(.291f,.126f,gap))*log.state.x);
        }
        float crack=heatNoise(point*F{31.f,57.f,21.f});
        h.albedo=mix(h.albedo,F{.021f,.014f,.012f}*(.313f+crack),sat(scorch*1.48f));
        filterWeight=h.albedo;
    }
    if(params.strand>=11&&wood&&params.scorch.w>0){
        F A=xyz(params.hotA),E=xyz(params.scorch),S=E-A;
        float along=dot(point-A,S)/fmaxf(.0001f,sq(S));
        float away=sqrtf(sq(point-(A+S*sat(along))-params.heatBend*(4*sat(along)*(1-sat(along)))));
        float ragged=.047f*(octave(point.x*17.f+point.y*11.f,point.z*19.f-point.y*7.f)-.5f);
        float end=saturamp(1.021f+ragged,.991f+ragged,along)*saturamp(-.071f+ragged,-.033f+ragged,along);
        float black=end*saturamp(.43f,.31f,away);
        float scale=octave(point.x*31.f-point.z*13.f,point.y*37.f+point.z*29.f);
        float ash=saturamp(.53f,.71f,.61f*scale+.39f*heatNoise(point*F{23.f,41.f,29.f}));
        F skin=mix(F{.019f,.014f,.0125f}*(.6f+.9f*scale),F{.271f,.263f,.259f},ash*.71f*saturamp(.31f,.94f,n.y*.5f+.5f));
        h.albedo=mix(h.albedo,skin,black);filterWeight=h.albedo;
    }else if(params.charAmount>0 && (wood||h.material==Leaf) && !(params.strand==10&&h.material==Leaf)){
        F end=params.scorch.w>0?xyz(params.scorch):xyz(params.hotB);
        float dist=flameDistance(point,xyz(params.hotA),end);
        float patch=octave(point.y*9.f+point.x*21.f,point.z*17.f);
        float charring=sat(params.charAmount)*saturamp(params.strand==10?.27f:.53f,params.strand==10?.09f:.12f,dist+patch*.12f);
        float ash=heatNoise(point*F{62.f,31.f,57.4f})*.28f+heatNoise(point*14.f)*.72f;
        F charred=mix(F{.022f,.016f,.011f}*(.17f+patch*1.25f),F{.418f,.397f,.375f},saturamp(.592f,.818f,ash)*(params.strand==10?.09f:.712f));
        h.albedo=mix(h.albedo,charred,charring);
        filterWeight=h.albedo;
    }
    if(h.material==12){
        lit=seaTransport(h,point,d,rng,port.wet);filterWeight=unit(0);persistent=.67f;
    }else if(h.material==Glass||h.material==Metal){
        bool polished=h.material==Metal&&h.extent>3.5f&&h.extent<5.5f;
        F reflected=polished?silver(origin,d,n,N,rng,h.extent>4.5f):
                reflectPath(origin,bounced(d,n),inner&&h.material==Glass,rng,absorption(h.albedo));
        if(h.material==Glass){
            F refracted{};
            float index=h.wet>.7f?1.33333f:1.52f;
            if(snell(d,n,inner?index:1.f/index,refracted)){
                F passing=reflectPath(point-N*eps,refracted,!inner,rng,absorption(h.albedo));
                if(params.quality>=2&&h.wet<.5f&&h.t<9.5f){
                    // BK7-like dispersion at the entry surface, with each
                    // band tracing its own geometry through the medium.
                    F rr,bb;
                    if(snell(d,n,inner?1.5132f:1.f/1.5132f,rr))
                        passing.x=reflectPath(point-N*eps,rr,!inner,rng,absorption(h.albedo)).x;
                    if(snell(d,n,inner?1.5242f:1.f/1.5242f,bb))
                        passing.z=reflectPath(point-N*eps,bb,!inner,rng,absorption(h.albedo)).z;
                }
                float fresnel=h.wet>.7f?.0204f+.9796f*fifth(1-ndv):dielectric(ndv);
                float saturation=maxComponent(h.albedo)+maxComponent(-h.albedo);
                float bodyTint=.046f+.037f*saturamp(.344f,.72f,saturation);
                lit=mix(passing*mix(unit(1),h.albedo,bodyTint),reflected,fresnel);
                if(params.density&&h.wet>.7f&&!inner&&params.spot<.2f){
                    // Trapped air makes the falling water a little milky.
                    float murk=heatNoise(point*F{6.3f,4.7f,6.3f}+F{0,params.time*1.3f,0});
                    lit=lit+F{.0083f,.0091f,.0071f}*(murk*murk*(.35f+.65f*ndv));
                }
                if(h.wet<=.7f&&params.hall>.5f&&dot(params.sun,n)>.0f){
                    // The finite solar disc catches a moving bevel. Its
                    // projected footprint broadens below a few pixels.
                    float mu=sat(dot(bounced(d,n),params.sun));
                    float power=1.f/(.00062f+cone*h.t*.59f);
                    float glint=powf(mu,power);
                    if(glint>.0007f){
                        float solar=visible(point,N,params.sun)*glint*fmaxf(.23f,fresnel*2.f);
                        lit=lit+beam()*(solar*(1.f+4.3f*saturamp(.24f,.86f,saturation)));
                    }
                }
                if(h.extent==7.f||h.extent==8.f){
                    // The upper part of a curved surface catches a wide
                    // skylight through the roof. Film on the bright sample
                    // scatters more light than the clear, flexible casting.
                    F r=bounced(d,n);
                    float roof=saturamp(-.16f,.664f,r.y);
                    float veil=.22f+.78f*sat(.28f+.723f*n.y);
                    F sky=F{.196f,.243f,.425f}*(.14f+roof*.859f);
                    lit=lit+sky*(.19f+.32f*fifth(m))+h.albedo*sky*(.41f*veil);
                    if(h.extent==8.f){
                        float pale=.138f+.862f*sat(n.y*.73f+.26f);
                        lit=lit+(unit(.261f)+h.albedo*.67f)*(.183f+.529f*pale);
                    }
                }
                if(h.wet>.7f){
                    // Reflect the finite lens of the moving lamp on drops
                    // and the reconstructed surface, including oblique views.
                    float viewLight=saturamp(.81f,.951f,dot(d,params.forward));
                    float spec=powf(ndv,159.f)+.081f*powf(ndv,11.f);
                    float radius=1.f/(.28f+h.t*h.t);
                    float lens=saturamp(.927f,.991f,dot(bounced(d,n),norm(F{-.73f,.67f,.197f})));
                    float power=saturamp(.14f,3.8f,params.spot);
                    float slice=sat(dot(bounced(d,n),norm(F{.938f,.24f,-.187f})));
                    float sparkle=powf(slice,167.f);
                    lit=lit+F{.225f,.221f,.182f}*(.271f*spec*power+.274f*lens);
                    lit=lit+F{1.0f,.911f,.72f}*(spec*viewLight*params.spot*radius*.357f);
                    // Water in the dark is clear. Only the glints show it.
                    float gloom=1.f-saturamp(.06f,.21f,params.spot);
                    lit=lit*(1.f-.41f*gloom)+F{.085f,.078f,.044f}*((.058f+.27f*(1.f-ndv))*(1.f-.93f*gloom));
                    if(params.spot<.21f){
                        // Fluids moving through the column of reflected
                        // daylight pick up a second, more distant highlight.
                        F delta=norm(F{-1.58f,1.71f,7.85f}-point);
                        F direction=bounced(d,n);
                        float flash=powf(sat(dot(direction,delta)),321.f);
                        float blur=powf(sat(dot(direction,delta)),6.52f);
                        float facing=sat(1.f-ndv);
                        lit=lit+F{1.f,.922f,.791f}*(flash*7.13f+.031f*blur+.011f*facing);
                    }
                    if(!inner){
                        // Shallow suspended material returns a muted green
                        // lobe even outside the central cone.
                        float angle=1.f-ndv;
                        float caustic=.023f+.047f*angle*angle;
                        float lensPower=saturamp(.21f,19.f,params.spot);
                        lit=lit+F{.513f,.475f,.171f}*(lensPower*caustic);
                        F shimmer=F{1.157f,1.098f,.953f}*(.072f+.31f*angle);
                        float slope=powf(sat(n.y),37.f)*saturamp(.088f,.517f,-d.y);
                        float distance=saturamp(.072f,.418f,h.t);
                        lit=lit+shimmer*(slope*viewLight*params.spot*.039f*distance);
                    }
                    lit=lit+F{1.643f,1.377f,.879f}*(sparkle*.81f);
                    if(!inner)lit=lit*F{.789f,.778f,.763f};
                }
            }else lit=reflected;
        }else{
            // The metallic base retains a narrow clear-coat highlight.
            float chroma=maxComponent(h.albedo)+maxComponent(-h.albedo);
            float enamel=saturamp(.18f,.61f,chroma);
            float sunFacing=sat(dot(n,params.sun));
            float disk=powf(sat(dot(params.sun,bounced(d,n))),134.f);
            F glint={};
            if(sunFacing>.0f&&disk>.0009f)
                glint=beam()*(disk*visible(point,N,params.sun)*(.051f+.394f*enamel));
            F broad=F{.076f,.093f,.123f}*(.43f+sat(n.y));
            lit=(reflected+broad*(.065f+enamel)+glint)*mix(h.albedo,unit(1),fifth(m))+glint*(.044f+enamel*.156f);
            if(params.hall>.5f&&params.eye.y>6.f&&enamel>.07f){
                // The high-gloss coat reflects the broad sky and a
                // narrower, uncoloured image of the overhead sun.
                float visibility=dot(n,params.sun)>0.f?visible(point,N,params.sun):0.f;
                F lobe=specular(h,-d,params.sun,n);
                float e=enamel*saturamp(6.f,12.7f,params.eye.y);
                F sky=F{.254f,.273f,.294f}*sat(.42f+.57f*n.y);
                float wrap=.24f+.76f*sat(.38f+.62f*dot(params.sun,n));
                F highlights=F{1.f,.977f,.925f}*(sat(sunFacing)*disk*16.12f+.757f*powf(disk,.156f));
                float coat=.029f+.733f*fifth(m);
                F clear=mix(h.albedo,unit(1),coat);
                lit=lit+e*(clear*(sky*wrap+reflected*.549f)+visibility*(.871f*lobe+highlights));
                lit=lit+reflected*(.041f*e);
                F rim=bounced(d,n);
                float sunArc=powf(sat(dot(params.sun,rim)),18.f);
                float exposed=saturamp(8.15f,13.04f,point.y);
                F pearl=mix(F{.044f,.058f,.098f},F{.613f,.686f,.834f},saturamp(-.107f,.249f,rim.y));
                lit=lit+e*exposed*(h.albedo*pearl*(.137f+.567f*sunArc)+visibility*unit(.617f*sunArc));
                if(enamel>.172f){
                    // Broaden clear-coat glints as an object becomes a few
                    // pixels across. The peak narrows again at close range.
                    float radians=h.t*cone/.181f;
                    float power=1.f/(.0042f+.235f*radians*radians);
                    float facing=powf(sat(dot(params.sun,rim)),power);
                    float back=powf(sat(dot(norm(F{-.456f,.772f,.391f}),rim)),.76f*power);
                    float coat=visibility*facing+.36f*back;
                    lit=lit+F{1.f,.969f,.916f}*coat*exposed*(5.f+8.f*sat(power*.01f));
                }
            }
            if(params.hall>.5f&&params.eye.y<6.31f&&enamel>.25f){
                F R=bounced(d,n);
                float overhead=saturamp(-.17f,.679f,R.y);
                float lacquer=powf(sat(dot(R,params.sun)),51.f);
                F clear=mix(h.albedo,unit(1),.069f);
                lit=lit+clear*F{.129f,.174f,.268f}*(.21f+.79f*overhead);
                lit=lit+unit(1.09f*lacquer*sunFacing);
            }
            if(polished){
                F direction=bounced(d,n);
                float low=1.f-saturamp(-.39f,.045f,direction.y);
                // The grazing clear coat retains the full sky reflection,
                // while the wider lobe averages neighbouring marble details.
                float broad=low*(1.f-.793f*fifth(m));
                F silverF0=mix(h.albedo,unit(1),fifth(m));
                F finish=mix({.021f,.024f,.035f},{.043f,.049f,.059f},sat(point.y*2.78f));
                float sheen=1.f-.166f*saturamp(.061f,.398f,direction.y);
                lit=(reflected*(sheen-.648f*broad)+finish*(.69f*broad)+glint)*silverF0;
            }
            if(h.wet<-.5f){
                F dome=bounced(d,n);
                F skyFilm=mix({.015f,.018f,.024f},{.145f,.259f,.484f},saturamp(-.16f,.74f,dome.y));
                float open=saturamp(7.5f,14.f,point.y);
                F polar=mix({.046f,.059f,.071f},{.119f,.199f,.354f},saturamp(-.18f,.61f,dome.y));
                lit=lit*(1.116f+.112f*open)+skyFilm*(.117f+.181f*ndv)+polar*open;
                lit=lit+unit(.016f*powf(ndv,8.f));
            }
        }
        filterWeight=unit(0);persistent=polished?.838f:.74f;
    }else if(h.material==Glow){
        if(h.extent<0&&h.albedo.y<.65f){
            float heat=sat(.24f+.76f*ndv);
            lit=F{1.f,.331f+.172f*heat,.025f+.073f*heat}*(6.3f+14.958f*heat*heat);
        }else if(h.extent<0){
            float face=powf(sat(dot(n,params.sun)),2.f);
            lit=h.albedo*(2.71f+2.641f*ndv+11.31f*face)+unit(.066f+1.981f*face);
        }else lit=h.albedo*3.2f;
        filterWeight={};
    }else{
        float sh=0;
        float nl=sat(dot(n,params.sun));
        if(h.material==Leaf)nl=fabsf(dot(n,params.sun));
        int samples=params.quality>=2?4:2;
        if(nl>0){
            #pragma unroll 1
            for(int j=0;j<samples;j++){
                F L=norm(params.sun+rng.hemi(params.sun)*params.sunRadius);
                sh+=visible(point,dot(N,L)>=0?N:-N,L);
            }
            sh/=float(samples);
        }
        F direct=beam()*sh;
        if(port.wet&&h.material==Rock&&point.y<.14f){
            direct=bottomLight(direct,point,-point.y,.97f);
            float patch=octave(point.x*3.1f+point.y*1.89f,point.z*3.86f-point.y*1.3f);
            float grit=smoothNoise(61.11f*point.x-51.71f*point.z,83.5f*point.y+22.11f*point.x);
            float kelp=saturamp(.187f,.697f,patch+.183f*(grit-.5f))*saturamp(.127f,-.17f,point.y);
            if(params.swell<.5f)h.albedo=h.albedo*F{.437f,.353f,.281f};
            h.albedo=mix(h.albedo,F{.056f,.109f,.016f}*((params.swell<.5f?.37f:1.f)*(.413f+.836f*grit+.629f*patch)),kelp*.96f);
            h.rough=fmaxf(h.rough,.59f);
            filterWeight=h.albedo;
        }
        if(sh>0&&h.material>=Palace)direct=direct*focusSun(origin,params.sun);
        F glint=specular(h,-d,params.sun,n);
        if(h.material==11||h.material==Leaf)glint=glint*.11f;
        if(h.material==30)glint=glint*.421f;
        if(port.wet&&(h.material==Rock||h.material==11||h.material==30)){
            float y=sat(params.sun.y);
            F bent=norm({.75f*params.sun.x,sqrtf(.4375f+.5625f*y*y),.75f*params.sun.z});
            float trueCos=sat(dot(n,bent));
            float sunlight=saturamp(.064f,.328f,y);
            if(trueCos>.002f&&sunlight>.002f){
                float litArea=visible(point,dot(bent,N)>.0f?N:-N,bent);
                float attenuation=expf(-.137f*fmaxf(0.f,-point.y));
                direct=mix(direct,beam()*(litArea*attenuation),sunlight*.742f);
            }
            nl+=(trueCos-nl)*sunlight*.846f;
            if(h.material==11)glint=unit(.0001f);
        }
        lit=((h.albedo*((1-h.metal)*nl))+glint)*direct;
        if(port.wet&&h.material==Rock&&point.y<.14f){
            float kelp=saturamp(.148f,-.187f,point.y);
            float focus=focusAt(point.x,point.z);
            float spots=octave(point.x*3.151f+point.y*1.41f,point.z*2.61f-point.y*3.41f);
            float lobe=fminf(4.4f,focus*focus*.816f+.42f);
            F fill=h.albedo*F{.649f,1.161f,.913f}+F{.005f,.021f,.034f};
            float grazing=sat(.49f+.51f*n.y);
            lit=lit+fill*(kelp*(.271f+.922f*grazing)*(.761f+.727f*spots)*lobe);
        }
        if(h.material==Palace+24&&params.hall>.5f&&!params.canopy&&point.y>12.42f){
            // Short-range diffuse return from the exposed ridge caps.
            float open=saturamp(13.13f,14.18f,point.y);
            lit=lit+F{.812f,.863f,1.f}*open*(unit(.045f)+h.albedo*1.193f);
        }
        if(h.material==27&&params.hall>.5f){
            // Diffuse return from the sunlit flagstones and opposite gallery.
            float floor=sat(.49f-.493f*n.y);
            float reach=sat(dot(n,F{.647f,-.041f,.761f}));
            float wash=.0018f+.009f*floor+.087f*reach*reach;
            lit=lit+h.albedo*beam()*wash;
        }
        if(h.material==Leaf){
            lit=lit*F{1.04f,1.08f,.83f};
            float glimmer=sat(dot(n,params.sun)*-.5f+.5f);
            lit=lit+h.albedo*beam()*F{.59f,.61f,.341f}*(.062f+.17f*glimmer);
            float skyward=saturamp(1.7f,4.71f,point.y);
            float golden=saturamp(.014f,.136f,params.sun.y)*(1-saturamp(.27f,.58f,params.sun.y));
            lit=lit+h.albedo*F{.421f,.377f,.217f}*(golden*skyward*(.31f+.64f*nl));
            float backScatter=powf(sat(dot(d,params.sun)),5.f);
            lit=lit+direct*h.albedo*F{.85f,.85f,.24f}*backScatter;
            if(params.strand){
                // Light scattered from neighbouring pinnae warms the
                // underside, with a glossy ridge along the waxed fold.
                float reach=saturamp(.75f,3.8f,point.y);
                float pigment=saturamp(.735f,1.271f,(h.albedo.x+.008f)/(h.albedo.y+.009f));
                float plane=powf(sat(dot(n,norm(params.sun-d))),27.f);
                float film=fifth(1.f-ndv);
                float warm=reach*sat(.28f+.723f*nl);
                F amber=mix(F{.884f,1.006f,.652f},F{1.197f,1.083f,.742f},pigment);
                lit=lit+h.albedo*beam()*amber*((.052f+.162f*warm)*(.44f+.56f*reach));
                lit=lit+direct*F{.435f,.477f,.288f}*(.17f*plane+.069f*film);
                if(params.strand==5){
                    float open=1.f-.729f*powf(sat(dot(d,params.sun)),4.f);
                    lit=lit*open;filterWeight=filterWeight*open;
                }
            }
            if(params.canopy){
                // Thin leaves pass warm sunlight through the mesophyll.
                // Waxy glints use the bent leaf surface and the actual view.
                float transmission=sat(-dot(n,params.sun));
                float plane=powf(sat(dot(n,norm(params.sun-d))),48.f);
                float close=1-saturamp(7.f,52.f,h.t);
                float veins=.638f+.362f*smoothNoise(31.3f*point.x-34.f*point.z,61.76f*point.y);
                lit=lit+direct*(h.albedo*F{.881f,.696f,.197f}*(transmission*veins+.523f*backScatter)
                    +F{.73f,.75f,.571f}*(plane*(.13f+.27f*close)));
                if(params.forestMode&&params.forestMode!=5){
                    float soil=saturamp(18.34f,1.66f,h.t);
                    float radial=sat(dot(d,params.sun));
                    float warm=.67f*radial*radial;
                    float open=sh*(.523f+.477f*nl);
                    F exterior=F{1.114f,.983f,.786f}*open;
                    F shade=mix({.545f,.441f,.466f},{.254f,.273f,.306f},warm);
                    if(params.forestMode<4)shade=shade*(params.forestMode==1?F{.93f,.857f,.743f}:F{.76f,.85f,.934f});
                    float ridge=saturamp(76.f,161.f,h.t);
                    F sunlit=mix(exterior,F{1.23f,1.117f,.733f}*open,ridge);
                    lit=lit*mix(shade,sunlit,sat(.78f*sh));
                    filterWeight=filterWeight*mix(shade,unit(1),sh);
                    float wax=powf(sat(dot(n,norm(params.sun-d))),138.f);
                    lit=lit+direct*F{.91f,.86f,.672f}*(.794f*soil*wax+.07f*ndv*plane);
                }
                if(params.forestMode==5){
                    float grazing=fifth(sat(1.f-ndv));
                    lit=lit+direct*F{.772f,.482f,.17f}*(.268f*backScatter+.399f*grazing);
                }
            }
        }
        if(params.strand==1&&h.material==Rock&&h.t<18.f){
            float contact=1.f-saturamp(.1f,1.2f,point.y);
            float reflected=powf(sat(dot(bounced(d,n),params.sun)),34.f);
            F shade=F{.729f,.621f,.549f}*(1.f-.231f*contact);
            lit=lit*mix(shade,unit(.871f),sh*.87f)+F{1.f,.884f,.697f}*reflected*sh*.277f;
            filterWeight=filterWeight*.691f;
            float wrap=powf(sat(dot(d,params.sun)),9.19f);
            lit=lit+F{.141f,.092f,.047f}*(wrap*(.341f+.66f*sat(n.y)));
        }
        if(params.strand==1&&h.material==28){
            F reflected=bounced(d,n);
            float horizon=expf(-4.37f*fabsf(reflected.y));
            float flash=powf(sat(dot(reflected,params.sun)),24.f);
            F sky=beachSky(reflected,false);
            float weight=.028f+.243f*fifth(1.f-ndv);
            float above=saturamp(.24f,.77f,point.y);
            float shadowed=saturamp(1.36f,.063f,sh);
            float blue=saturamp(-.25f,.56f,reflected.y);
            lit=lit*mix(unit(.756f),F{.312f,.45f,.85f},above*shadowed);
            F rimSky=F{.023f,.067f,.126f}*(.5f+.5f*horizon);
            lit=lit+sky*weight*(.191f+.45f*horizon)+F{1.f,.791f,.613f}*(.479f*flash*sh);
            lit=lit+rimSky*(blue*above*shadowed)*.341f;
            float blueWater=saturamp(.11f,.621f,reflected.y)*above;
            if(n.y<0){
                F cool=F{.0164f,.0341f,.087f}*(.74f+.271f*blue);
                float opening=1-saturamp(.11f,.799f,d.x);
                float lean=saturamp(-.341f,.339f,d.z);
                float f=above*opening*lean;
                lit=mix(lit,lit*F{.184f,.395f,.617f}+cool*.683f,f);
                filterWeight=filterWeight*mix(unit(1),{.183f,.448f,.771f},f);
            }
            lit=lit+F{.017f,.024f,.043f}*(blueWater*shadowed);
            // Warm return from the beach on the face looking away
            // from the sun, with the quartz vein still visible.
            float onshore=saturamp(.148f,.731f,-dot(d,params.sun))*above;
            float rim=powf(sat(dot(reflected,params.sun)*.51f+.49f),4.551f);
            F sand=F{.119f,.077f,.042f}*(.562f+3.416f*rim);
            lit=lit*mix(unit(1),{1.38f,1.157f,.87f},onshore)+sand*(onshore*(.54f+3.879f*h.albedo.x));
            float lower=1-saturamp(.21f,.54f,point.y);
            lit=mix(lit,lit*F{1.321f,1.133f,.874f}+F{.019f,.009f,.004f},lower);
        }
        if(params.strand==9&&h.material==Rock&&h.t<2.8f){
            float wet=saturamp(-4.52f,-3.39f,point.z);
            float brown=1.0f-saturamp(4.127f,4.478f,point.x);
            F tone=mix(F{.856f,.779f,.649f},F{.917f,.931f,.932f},brown);
            lit=lit*tone*mix(unit(1),{.776f,.698f,.568f},wet*.47f);
        }
        if(params.strand==9&&h.material==11){
            float wet=saturamp(.29f,.92f,h.wet);
            float low=1.f-saturamp(.114f,.29f,params.sun.y);
            lit=lit+h.albedo*F{.119f,.111f,.082f}*(.233f+.471f*low);
            lit=lit*(unit(1)+F{.026f,.069f,.097f}*(low*wet));
        }
        if(params.strand==9&&h.material==25){
            float front=sat(.5f+.5f*n.y);
            float down=1.f-saturamp(.199f,.329f,params.sun.y);
            F cold=mix({.881f,.831f,.696f},{.409f,.612f,1.071f},down);
            lit=lit*mix(unit(.862f),F{.376f,.583f,.91f},(1-sh)*down);
            lit=lit+h.albedo*cold*((.283f+1.007f*front)*(1-.858f*down));
            float whet=saturamp(.198f,.329f,params.sun.y);
            float facets=sat(.3f+.607f*dot(params.sun,N));
            F directFlake=F{1.86f,1.401f,.946f}*(sh*facets);
            F shade=F{.213f,.304f,.611f};
            lit=lit*mix(unit(1),mix(shade,{1.14f,1.08f,1.04f},facets),whet);
            lit=lit+h.albedo*directFlake*whet;
            if(whet>0.f){
                float face=saturamp(-.412f,.436f,-N.x);
                F amber=F{.234f,.176f,.113f}*face;
                lit=lit*mix({.687f,.769f,.989f},{1.17f,1.08f,1.f},face)+amber*sat(h.albedo.x*4.144f);
            }
            if(down>.081f){
                F glint=beachSky(bounced(d,n),false);
                float y=saturamp(.17f,.47f,n.y);
                lit=lit+min3(glint,unit(1.13f))*(y*sat(params.stoneWash.w+.36f)*down*.204f);
            }
            filterWeight=filterWeight*.79f;
        }
        if(params.strand==8){
            if(h.material==25){
                // Sunlit sand reflects onto the otherwise shaded face of
                // the tool. A flake facing the sky picks up cooler light.
                float face=sat(.5f+.5f*n.y);
                F bounced=mix({1.093f,.916f,.672f},{.504f,.693f,.988f},face);
                float dry=1.f-saturamp(.43f,1.33f,h.t);
                float lower=saturamp(.69f,-.176f,n.y);
                F fill=h.albedo*bounced*(1.213f+.311f*face+.191f*lower);
                fill=fill*mix({1.043f,1.055f,1.154f},{1.347f,1.288f,1.086f},dry);
                lit=lit*mix(unit(.799f),unit(.371f),sh)+fill;
                float survey=saturamp(.32f,.92f,-d.y);
                F blue=F{.091f,.142f,.221f}*(h.wet*(1.f-.53f*sh));
                lit=lit+blue*sat(2.6f*h.albedo.y)*.71f;
                lit=lit+F{.344f,.263f,.116f}*h.albedo*(survey*(.072f+.788f*sh));
                filterWeight=filterWeight*.71f;
            }
            if(h.material==24){
                float nearLog=saturamp(.715f,.94f,-d.y);
                float warm=.822f+.296f*sat(.5f+.5f*n.y)+1.377f*nearLog;
                lit=lit+h.albedo*F{.44f,.314f,.226f}*warm;
            }
            if(h.material==Leaf){
                float back=.52f+.48f*sat(dot(params.sun,d));
                lit=lit+h.albedo*F{.664f,.823f,.439f}*back;
            }
        }
        if(params.strand&&h.material==Bark){
            float y=saturamp(.31f,4.2f,point.y);
            float light=saturamp(.043f,.168f,params.sun.y);
            float wrap=sat(.71f+.43f*dot(params.sun,n));
            F bounce=F{.539f,.393f,.224f}*(.47f+.553f*wrap)*(.38f+.79f*y);
            lit=lit+h.albedo*bounce*light;
            if(params.strand==8){
                float back=.22f+.911f*(1.f-sat(dot(n,params.sun)));
                float wild=saturamp(.54f,.88f,-d.y);
                F overhead=mix(F{.423f,.48f,.593f},F{.572f,.52f,.439f},saturamp(.17f,.516f,params.sun.y));
                overhead=mix(overhead,{.122f,.205f,.418f},wild);
                lit=lit+h.albedo*overhead*back;
            }
            if(params.strand==4||params.strand==3)
                lit=lit+h.albedo*F{.527f,.321f,.171f}*light*(.295f+.885f*y);
        }
        if(params.hall<.5f&&h.material==11){
            // A thin film of water remains on freshly exposed sand.
            if(h.wet>.003f&&!port.wet){
                F wetN=norm(mix(n,N,.94f*h.wet));
                wetN=norm(mix(wetN,{0,1,0},.68f*h.wet*(1-saturamp(.03f,.167f,point.y-params.tide))));
                if(params.strand==1){
                    float damp=saturamp(.51f,.956f,h.wet);
                    float film=1.f-saturamp(.01f,.174f,point.y);
                    // Capillary retention follows the average shore grade.
                    // Film on a gently sloping beach still has a downhill
                    // component as the last of the swash runs back out.
                    float side=-.027f+.009f*sinf(point.z*2.7f+point.x*1.3f);
                    float slope=.116f+.010f*cosf(.712f*point.x-1.653f*point.z);
                    float mirror=saturamp(.571f,.885f,h.wet)*(.596f+.351f*film);
                    wetN=norm(mix(wetN,norm({side,1.f,slope}),mirror));
                    wetN=norm(wetN+F{.0026f,0,.0029f}*(damp*sinf(point.x*16.1f-point.z*27.3f)));
                }
                F reflected=reflectPath(origin,bounced(d,wetN),false,rng);
                float coat=1-saturamp(.014f,.197f,point.y-params.tide);
                float reflectivity=(.023f+.108f*coat+(.659f+.149f*coat)*fifth(1-sat(-dot(wetN,d))))*h.wet;
                if(params.strand==1||params.strand==7){
                    // Trapped water in the sand glazes the upper face as
                    // the front withdraws. The rough substrate stays below.
                    float sheen=saturamp(.53f,.938f,h.wet)*saturamp(.279f,.04f,point.y);
                    float fall=sat(1+dot(wetN,d));
                    reflectivity=fminf(.842f,reflectivity+sheen*(.063f+.51f*fall*fall));
                    if(params.strand==1){
                        float sheenSun=powf(sat(dot(bounced(d,wetN),params.sun)),66.f);
                        float glaze=saturamp(.131f,-.026f,point.y);
                        reflectivity*=.783f+.198f*glaze;
                        float fire=powf(sat(dot(bounced(d,wetN),params.sun)),338.f);
                        float cone=saturamp(.416f,.907f,dot(d,params.sun));
                        float tight=powf(sat(dot(bounced(d,wetN),params.sun)),1847.f);
                        float beam=.76f+.24f*sh;
                        float filmLight=glaze*sheen*beam*(.044f+.16f*sheenSun+.311f*fire+3.297f*tight);
                        lit=lit+F{.449f,.384f,.221f}*filmLight*cone;
                        lit=lit+h.albedo*F{.331f,.425f,.559f}*((1.f-sh)*h.wet*.777f);
                    }
                }
                lit=mix(lit,min3(reflected,unit(4)),reflectivity)+direct*(h.wet*.12f*sunFlash(wetN,-d,.024f));
                filterWeight=filterWeight*(1-reflectivity);
            }
            if(port.wet&&h.flood>.008f){
                lit=bottomLight(lit,point,h.flood,.573f);
                lit=lit*F{.73f,1.07f,.93f};
            }
        }
        if(params.hall<.5f&&params.burning>.004f){
            F off=params.fire-point;
            float radial=sq(off);
            if(radial<28){
                float j=.91f+.065f*sinf(31*params.time)+.134f*sinf(18.4f*params.time);
                lit=lit+F{4.5f,1.15f,.165f}*h.albedo*(params.burning*j*sat(dot(n,norm(off)))/(.14f+radial));
            }
        }
        if(params.hotB.w>0){
            float heat=params.hotB.w;
            F A=xyz(params.hotA),B=xyz(params.hotB);
            // The eye and the lens adapt to the fire after sunset.
            float adapted=params.strand==10?params.sun.y<0?1.43f:.61f:1.f;
            if(params.strand>=11)adapted=params.sun.y>.3f?.47f:params.sun.y<-.2f?1.21f:1.07f;
            lit=lit+emberLight(point,n,A,B,heat*adapted*(params.fuelCount&&params.strand<11?.8f:1.f))*h.albedo;
            if(params.strand>=11&&wood){
                // Incandescent bark. Cells of charcoal brighten and fade as
                // the air reaches them, and the glow rises with the heat.
                F S=B-A;float along=dot(point-A,S)/fmaxf(.0001f,sq(S));
                float away=sqrtf(sq(point-(A+S*sat(along))-params.heatBend*(4*sat(along)*(1-sat(along)))));
                float cell=heatNoise(point*F{33.f,21.f,35.f}+F{0,-.43f*params.time,0});
                float vein=heatNoise(point*F{97.f,51.f,91.f}+F{0,-1.1f*params.time,0});
                float bed=saturamp(1.03f,.93f,along)*saturamp(-.04f,.05f,along)*saturamp(.43f,.3f,away);
                float dark=1.f-saturamp(-.07f,.09f,params.sun.y);
                float level=heat*(.13f+.87f*dark)*(heat>.8f?1.f:.53f);
                float hot=saturamp(.31f,.63f,.61f*cell+.39f*vein);
                lit=lit+F{2.31f,.571f,.241f}*(bed*level*(.41f+.93f*hot))+F{3.17f,2.03f,1.07f}*(bed*level*saturamp(.51f,.69f,.55f*cell+.45f*vein));
            }
            if(wood&&params.strand<11){
                float dist=flameDistance(point,A,B);
                float spot=saturamp(.33f,.171f,dist)*(params.fuelCount?.39f:1.f)*(params.strand==10?params.sun.y>0?.031f:.17f:1.f);
                float fissure=heatNoise(point*F{57.28f,29.3f,57.913f})*.366f+heatNoise(point*11.7f)*.634f;
                float crack=1-saturamp(.006f,.037f,fabsf(fissure-.518f));
                float glow=saturamp(.306f,.586f,heatNoise(point*3.1f));
                float active=saturamp(.414f,1.10f,heat);
                float flare=saturamp(.13f,.64f,heat)*saturamp(.042f,-.187f,params.sun.y);
                // Hot bark radiates through the thin flame front. Scale
                // the bed of coals by fuel, carbonisation and local fissures.
                float runner=heatNoise(point*F{38.1f,5.74f,38.17f}+F{0,-1.7f*params.time,0});
                float ember=.26f+.74f*glow;
                F charHeat=F{1.54f,.195f,.026f}*(active*ember*(.349f+runner*.767f));
                charHeat=charHeat+F{4.11f,1.63f,.262f}*(crack*ember*(.483f+.517f*runner));
                lit=lit+charHeat*(spot*heat*(1.f+flare*2.83f));
                lit=lit+F{2.14f,.239f,.018f}*(spot*heat*flare*(.53f+.86f*runner));
            }
        }
        if(params.fuelCount){
            for(unsigned j=0;j<params.fuelCount;j++){
                const BurningWood& log=params.firewood[j];
                if(log.b.w<.04f)continue;
                F a=xyz(log.a),b=xyz(log.b);
                lit=lit+emberLight(point,n,a,b,log.b.w*(params.strand==10?params.sun.y<0?.67f:.47f:.594f))*h.albedo;
                if(wood){
                    float halo=saturamp(.202f,.065f,flameDistance(point,a,b));
                    float fibre=heatNoise(point*F{81.1f,32.7f,44.31f}+F{0,.821f*params.time,0});
                    float spark=saturamp(.39f,.744f,fibre)*saturamp(.158f,.537f,log.state.x);
                    lit=lit+F{1.748f,.212f,.0116f}*(spark*halo*log.b.w*(params.strand==10?params.sun.y>0?.043f:.29f:1.f));
                }
            }
        }
        bool furnished=params.hall>1.f&&params.hall<1.6f;
        bool inlay=furnished&&(h.material==20||h.material==21||(h.material==18&&point.z<6.f));
        if(inlay){
            F returnLight=roomReflection(origin,d,n,N,h,rng);
            float f=h.material==21?.039f:.053f;
            F strength=mix(unit(f+(1.f-f)*fifth(m)),h.albedo,h.metal);
            lit=lit+returnLight*strength*F{.963f,.927f,.895f};
        }else if(h.material!=11&&(h.material==Paint||h.material==28||h.metal>.4f||h.rough<.24f)){
            F R=bounced(d,n);
            if(h.material==20)R=norm(R+rng.hemi(R)*.22f);
            if(dot(R,N)>.01f){
                F reflection=reflectPath(origin,R,false,rng);
                float blend=dielectric(ndv)*(1.f-h.rough*.65f);
                F strength=mix(unit(blend),h.albedo,h.metal);
                lit=lit+reflection*strength;
            }
        }
        // Keep a small base fill for very long light paths.
        lit=lit+filterWeight*(params.hall>.5f?F{.031f,.037f,.056f}*params.skyGain:F{.104f,.131f,.18f}*(params.strand>=11?saturamp(-.31f,-.03f,params.sun.y):1.f));
        if(params.hall<.5f&&params.swell<.5f){
            float late=saturamp(-.065f,.101f,params.sun.y)*(1.f-saturamp(.19f,.71f,params.sun.y));
            float indirect=.31f+.69f*sat(.5f+.5f*n.y);
            float strength=h.material==Rock?.78f:1.f;
            lit=lit+(h.albedo*F{.089f,.164f,.203f}+F{.021f,.031f,.037f})*
                    (late*strength*indirect*(1.f-.53f*sh));
        }
        if(params.bounce.w>.001f){
            float up=.77f+.23f*n.y;
            lit=lit+filterWeight*xyz(params.bounce)*(up*(1-params.bounce.w*sh));
        }
        bool room=params.hall>1.f&&params.hall<1.6f;
        if(room){
            F window=point.z>6.f?F{-.19f,.32f,.92f}:F{-.98f,.15f,.12f};
            float bounce=.047f+.073f*sat(.28f+.77f*dot(window,n));
            if(point.z>6.f&&h.material==19){
                float light=saturamp(.013f,.44f,point.y);
                bounce+=.167f*light;
            }
            F warm=point.z>6.f?F{.997f,.983f,.972f}:F{1.151f,.904f,.754f};
            lit=lit+filterWeight*warm*bounce;
            if(h.metal>.35f)filterWeight=filterWeight*(1-.83f*h.metal);
            else noisy=noisy+windowLight(point,n,N,rng)*(params.quality>=2?3.f:2.f);
        }
        int diffSamples=params.quality>=2?3:room?2:1;
        #pragma unroll 1
        for(int j=0;j<diffSamples;j++){
            F D=rng.hemi(n);
            if(dot(D,N)<.001f)D=norm(D+N*(.001f-dot(D,N)));
            noisy=noisy+cosinePath(origin,D,rng,room?4:params.quality>=2?3:params.canopy&&h.material==Leaf?1:2);
        }
        noisy=noisy/(float)diffSamples;
        if(!inlay&&(h.material==Palace+19||h.material==21) && h.rough<.63f) {
            F q=norm(bounced(d,n)+rng.hemi(n)*(h.rough*h.rough*.67f));
            float fresnel=.032f+.45f*fifth(m);
            if(dot(q,N)>.03f){
                F glossy=reflectPath(origin,q,false,rng);
                float r=.95f-sat(h.rough);
                noisy=noisy+min3(glossy,unit(3.2f))*(fresnel*r/fmaxf(.06f,brightness(filterWeight)));
            }
        }
        if(h.material==47u&&h.wet<-2.f){
            // Burnished edges catch the floor even in the recesses.
            float rim=powf(1-ndv,2.77f);
            F R=bounced(d,n);
            if(dot(R,N)>.01f)lit=lit+min3(unit(6),reflectPath(origin,R,false,rng))*(.043f+.218f*rim);
            filterWeight=filterWeight*.156f;
        }
        if(h.material==29&&h.extent==6.f){
            // Broad white lobe from the translucent powder coating.
            float open=saturamp(1.7f,7.f,point.y);
            float top=saturamp(.261f,.926f,n.y);
            float width=powf(sat(dot(params.sun,n)),5.4f);
            float skylight=sat(.26f+.74f*n.y);
            F lobe=F{.812f,.922f,1.f}*(top*width*(.368f+1.092f*open)*sh);
            lit=lit+lobe+F{.023f,.038f,.072f}*(skylight*open)
                +h.albedo*F{.328f,.36f,.494f}*(.22f+.614f*skylight+.83f*open)
                +unit(.082f*fifth(m));
        }
        if(h.material==Paint)persistent=.85f;
        if(h.material==16){
            if(params.hall>.5f){
                // Approximate light that scatters through a few translucent
                // neighbouring grains in the sunlit central aisle.
                float atrium=saturamp(3.38f,2.19f,fabsf(point.x));
                float toSurface=saturamp(1.34f,1.94f,point.y);
                float glow=.0037f*sat(.45f+.55f*n.y)+.066f*toSurface+atrium*(.113f+.101f*saturamp(.087f,.51f,point.y));
                lit=lit+h.albedo*F{1.f,.962f,.812f}*beam()*glow;
            }
            filterWeight=filterWeight*.91f;
            persistent=.73f;
        }
        if(h.material==Leaf)persistent=.915f;
        if(params.granular&&params.hall>.5f){
            // The dark side arcade sees light from the bright centre
            // bay. Occlusion of that opening is strong under the rim.
            float west=saturamp(1.71f,3.83f,-point.x);
            float light=sat(.476f+.521f*n.x);
            float opening=saturamp(.23f,1.66f,point.y);
            float gather=light*light*(.081f+.219f*opening);
            if(h.material==45u){
                float facing=sat(1.f-n.y*.67f);
                float well=hypotf(point.x+4.40f,point.z-11.38f);
                float rim=saturamp(.532f,.764f,well);
                float edge=.002f+.038f*rim;
                float gleam=sat(dot(n,norm(F{1.f,.281f,-.5f})));
                float band=powf(gleam,5.f)*rim;
                if(!params.density||params.spot<.2f){
                    float grazing=fifth(1.f-ndv);
                    float r=dot(norm(F{.814f,.52f,-.21f}),bounced(d,n));
                    float lateral=powf(sat(r),7.f);
                    float corner=powf(sat(1.f-fabsf(point.y-1.304f)*4.65f),1.2f);
                    lit=lit+F{.151f,.087f,.036f}*(rim*corner*(.783f*grazing+.74f*lateral));
                }
                lit=lit+h.albedo*F{.139f,.096f,.052f}*(band*opening);
                lit=lit+h.albedo*F{1.f,.715f,.407f}*(gather+.184f*facing)*edge*6.28f;
            }
            if(h.material>=32u){
                lit=lit+h.albedo*F{1.f,.654f,.388f}*(west*gather*.087f);
            }
            if(h.material==Leaf)lit=lit*F{.62f,.621f,.619f};
        }
    }
    if(params.lampCount&&h.material!=Glow){
        if(params.thermal){
            // Flame-coloured return along the stone lip and a cool
            // shadow under the bowl where the first bounce is blocked.
            float rim=1-saturamp(.52f,1.26f,hypotf(point.x+4.40f,point.z+11.837f));
            float border=rim*saturamp(.229f,.776f,point.y);
            lit=lit*mix(unit(.76f),F{.396f,.313f,.259f},border);
            h.albedo=mix(h.albedo,h.albedo*F{.75f,.531f,.345f},border);
        }
        #pragma unroll 1
        for(unsigned k=0;k<params.lampCount;k++){
            float4 lamp=params.lamps[k];
            F delta=xyz(lamp)-point;
            float radius=lamp.w,r2=dot(delta,delta);
            if(r2>89||r2<.0001f)continue;
            // Broad warm fill from diffuse interreflection, especially
            // inside an opaque basin that occludes many of the point samples.
            float wash=radius*radius/fmaxf(.264f,r2);
            F bouncedLight=params.thermal?F{2.524f,.682f,.091f}:F{2.19f,.652f,.099f};
            lit=lit+h.albedo*bouncedLight*wash;
            F L=norm(delta);float nl=sat(dot(L,n));
            if(nl<=0)continue;
            F jitter=rng.hemi(-L)*(radius*.73f);
            F toLight=delta+jitter;
            unsigned occluded=1;
            float dist=sqrtf(r2);
            if(dist>radius+.003f){
                optixTrace(params.scene,origin,norm(toLight),.0004f,dist-radius-.002f,0.f,1,
                           OPTIX_RAY_FLAG_TERMINATE_ON_FIRST_HIT|OPTIX_RAY_FLAG_DISABLE_CLOSESTHIT,
                           0,1,0,occluded);
            }else occluded=0;
            if(!occluded){
                F source=(params.thermal?F{1,.234f,.029f}*36.23f:F{1,.291f,.031f}*31.f)*(radius*radius/fmaxf(r2,.012f));
                lit=lit+source*(h.albedo*nl+specular(h,-d,L,n));
                if(params.thermal&&h.material==45u&&point.y>1.17f){
                    // Closest point on a spherical emitter to the reflected
                    // ray. This stretches the highlight over the rough lip.
                    F reflection=bounced(d,n);
                    float along=fmaxf(.0f,dot(reflection,delta));
                    float gap=sqrtf(sq(delta-reflection*along));
                    float width=.044f+dist*.076f;
                    float trail=fmaxf(.0f,gap-radius)/width;
                    float brightness=expf(-.651f*trail*trail);
                    lit=lit+F{1.f,.473f,.117f}*(6.32f*brightness*sat(along*6.4f));
                }
            }
        }
    }
    bool inBasin=params.density&&params.hall>.5f;
    bool immersed=inBasin&&fluidDensity((params.eye-liquidMin)*liquidInvDx)>liquidThreshold;
    if(inBasin&&!immersed&&h.material!=Glass){
        // The narrow-beam headlamp sees very little daylight in the side aisle.
        float dark=saturamp(1.33f,3.54f,-point.x)*saturamp(2.f,24.f,params.spot);
        lit=lit*(1.f-.78f*dark);filterWeight=filterWeight*(1.f-.78f*dark);
    }
    if(immersed&&h.material!=Glass){
        // Little ambient illumination penetrates the sides of the
        // vessel. The lamp's direct and diffuse returns are added below.
        lit=lit*F{.261f,.172f,.082f};filterWeight=filterWeight*.197f;
    }
    if(params.spot>0){
        float radial=saturamp(.861f,.934f,dot(d,params.forward));
        float mask=radial*(.59f+.41f*saturamp(.91f,1.f,dot(d,params.forward)));
        F direct=F{1,.884f,.738f}*((params.spot*mask)/(.7f+h.t*h.t));
        if(inBasin){
            float alignment=dot(d,params.forward);
            float aperture=saturamp(.862f,.923f,alignment);
            float radius=.706f+h.t*h.t;
            F lamp=F{1.f,.923f,.828f}*(params.spot/radius);
            float beam=aperture*(.813f+.187f*saturamp(.914f,1.f,alignment));
            if(immersed){
                // Wide scattered lobe from the lamp housing in water.
                float range=sat(.68f+h.t);
                float returnLight=powf(sat(.39f+.61f*alignment),4.f)*.0087f;
                beam=beam*range+returnLight;
                lamp=lamp*F{1.f,.976f,.965f};
            }
            direct=lamp*beam;
        }
        F scattering=h.material==Glass?unit(.003f):h.material==Metal?h.albedo*.014f:h.albedo;
        if(h.material==Paint)scattering=h.albedo*.143f;
        if(params.granular&&params.hall>.5f&&h.material==45u)
            scattering=h.albedo*1.61f+F{.051f,.042f,.023f};
        if(h.material==Glass&&h.extent==8.f)scattering=unit(.047f)+h.albedo*.052f;
        if(immersed){
            if(h.material==45u){
                // Fines and sediment collect in the angle between two
                // stone faces. Give the bevel a narrower wet lobe.
                float ax=fabsf(point.x+4.402f),az=fabsf(point.z-11.377f);
                float bevel=fabsf(fminf(ax,az)-.41421356f*fmaxf(ax,az));
                float line=expf(-bevel*225.f);
                float surface=saturamp(1.23f,1.327f,point.y);
                float loss=line*surface*.958f;
                scattering=h.albedo*(2.419f*(1.f-loss));
                lit=lit*(1.f-loss);
            }
            if(h.material==16u){
                scattering=h.albedo*.671f;
                float spec=powf(sat(dot(-d,n)),17.f);
                scattering=scattering*(.53f+.697f*spec);
            }
        }
        if(h.material==51u&&h.wet<-1.f){
            float fiber=sat(.49f+.51f*dot(-d,n));
            scattering=scattering+F{.0081f,.009f,.011f}*fiber;
        }
        if(h.material==47u)scattering=h.albedo*.018f;
        lit=lit+scattering*direct*sat(-dot(d,n));
        if(immersed&&h.material==16u){
            // A rough dielectric surface on the sand produces a narrow
            // lamp reflection and leaves occluded sides in shadow.
            F fromLight=norm(params.eye+F{-.041f,.029f,.017f}-point);
            float peak=powf(sat(dot(n,norm(fromLight-d))),16.f);
            float grain=powf(sat(dot(-d,n)),.51f);
            float scattered=.0037f+.0033f*sat(n.y);
            lit=lit+F{1.f,.722f,.283f}*((peak*.0042f+scattered*grain)*params.spot);
        }
        if(h.material==Paint){
            float alignment=sat(dot(-d,n));
            // Broad coat over the dyed layer and the tighter reflection
            // of the lamp's emitting aperture.
            lit=lit+direct*(.039f*powf(alignment,12.f)+.518f*powf(alignment,106.f));
        }
        if(h.material==Glass||h.material==Metal){
            float shine=powf(sat(dot(-d,n)),132.f);
            if(h.wet>.7f)shine*=saturamp(.13f,3.8f,params.spot)*(inBasin?.071f:.52f);
            if(h.material==Metal&&params.spot>18.f){
                float facing=powf(sat(-dot(d,n)),10.f);
                float pigment=saturamp(.27f,.67f,maxComponent(h.albedo)+maxComponent(-h.albedo));
                float a=saturamp(18.f,34.f,params.spot);
                lit=lit+direct*(h.albedo*(.076f+.188f*facing)+unit(.074f*facing))*(pigment+.048f)*a;
                shine+=.094f*facing*a;
            }
            lit=lit+direct*shine;
        }
    }
    if(params.density&&params.hall>.5f){
        // The beam and its return travel through the same suspended
        // water volume. The coloured attenuation follows the total path.
        if(immersed){
            float length=fminf(h.t,3.42f)*(h.material==Glass?1.f:2.f);
            F attenuation={expf(-.503f*length),expf(-.666f*length),expf(-.91f*length)};
            F diffuse=F{.046f,.024f,.008f}*saturamp(.21f,19.f,params.spot);
            lit=lit*attenuation+(unit(1)-attenuation)*diffuse;
            filterWeight=filterWeight*attenuation;
        }
    }
    if(params.hall>1.f&&params.hall<1.6f&&point.x< -6.86f){
        float fog=1.f-expf(-.177f*fmaxf(0.f,-point.x-6.96f));
        F daylight=F{1.312f,1.204f,1.087f}*params.skyGain;
        lit=mix(lit,daylight,fog);
        filterWeight=filterWeight*(1.f-fog);
    }
    if(port.wet){
        float depth=fminf(h.t,48.f);
        float day=saturamp(.087f,.417f,params.sun.y);
        float opticalPath=depth*(1.336f-.219f*day);
        F extinction={expf(-.279f*opticalPath),expf(-.135f*opticalPath),expf(-.091f*opticalPath)};
        F skyColor=waterHaze(d);
        float bed=saturamp(.027f,1.59f,-point.y);
        F pigment=F{1-.274f*bed,1-.183f*bed,1+.013f*bed};
        if(h.material!=12){
            pigment=pigment*mix({.31f,.412f,.496f},{.837f,.879f,.883f},day);
            if(h.material==11){
                float wetSand=octave(point.x*16.151f+point.z*9.f,point.z*12.971f);
                pigment=pigment*(.694f+.658f*wetSand);
            }
            if(params.swell<.5f&&h.material==11){
                float silt=octave(point.x*3.1f+.27f*point.z,point.z*3.6f-point.x*.91f);
                float shoal=octave(point.x*1.776f-point.z*.83f,point.z*2.609f+point.x*.718f);
                pigment=pigment*(.584f+(.718f+.167f*day)*silt)*(.883f+.233f*shoal);
                pigment=pigment*mix(unit(1),{.921f,.759f,.767f},day);
            }else if(params.swell<.75f&&h.material==11){
                float phase=point.z*16.131f+.814f*sinf(point.x*1.731f)+2.511f*cosf(.458f*point.z-.56f*point.x)+3.407f*octave(.91f*point.x,.744f*point.z);
                float soft=1.f+.126f*sinf(phase)+.069f*cosf(2*phase-.632f);
                float cover=saturamp(8.11f,14.f,point.z)*(1.f-saturamp(6.f,23.f,depth));
                pigment=pigment*mix(unit(1),{1.086f,1.076f,1.11f},cover);
                pigment=pigment*(1.f+cover*(soft-1.f));
            }
        }
        if(params.swell<.5f&&h.material==11){
            // Short rays below a breaking front encounter suspended sand.
            float cloud=octave(1.813f*point.x-params.seaClock*.06f,1.727f*point.z);
            float strength=(1.f-day)*saturamp(.77f,.181f,-params.waterline);
            F haze=F{.068f,.061f,.063f}*(.553f+.943f*cloud);
            lit=mix(min3(lit,unit(1.f+day*19.f)),haze,.63f*strength);
            pigment=mix(pigment,F{.686f,.611f,.575f},strength);
            extinction=mix(extinction,unit(.77f),.65f*strength);
        }
        lit=lit*extinction*pigment+skyColor*(unit(1)-extinction);
        filterWeight=filterWeight*extinction*pigment;
        // The beam through the low crest varies on two spatial scales.
        // This is integrated only along the water side of the glass.
        if(params.waterline>-.43f&&params.sun.y>.016f){
            float scatter=powf(sat(dot(d,params.sun)),13.1f);
            float top=saturamp(-.392f,-.044f,params.waterline);
            float column=0;
            if(scatter>.012f){
                F crossSun=norm(cross({0,1,0},params.sun));
                float plane=dot(params.eye,crossSun),dir=dot(d,crossSun);
                float rate=.216f*params.seaClock;
                #pragma unroll
                for(int s=0;s<7;s++){
                    float t=(s+.64f)*fminf(depth,1.59f)*.139f;
                    float a=4.225f*(plane+dir*t)+.21f*sinf(14.98f*d.y+1.56f*rate);
                    float b=.92f*(params.eye.y+d.y*t)-rate;
                    float wave=smoothNoise(a+.317f*rate,b);
                    column+=saturamp(.451f,.861f,wave+.21f*smoothNoise(3.21f*a,b));
                }
            }
            float w=top*scatter*sat(depth*2.7f);
            if(params.swell<.5f)w*=1.41f;
            F gold=mix({1.271f,.391f,.092f},{.416f,.708f,.74f},day);
            lit=lit+gold*(w*(.046f+.199f*column));
            persistent=fminf(persistent,.45f);
        }
        aerate(d,h.t,cone,port,lit,filterWeight,persistent);
    }else if(params.hall<.5f){
        float fog=1-expf(-fmaxf(0,h.t-7)*.00265f);
        if(params.strand){
            // Short dry-season sightlines. A little forward scatter
            // separates the sunlit edges from the darker crowns.
            float mu=powf(sat(dot(d,params.sun)),10.f);
            float r=saturamp(.022f,.161f,params.sun.y);
            fog=fminf(.367f,fog*.431f+mu*r*(1.f-expf(-.044f*h.t))*(params.strand==5?.043f:params.strand==1?.066f:.219f));
            if(params.strand==6){lit=lit*.14f;filterWeight=filterWeight*.079f;}
            if(params.strand==7){
                float through=saturamp(.29f,.895f,sat(dot(d,params.sun)));
                float sand=saturamp(.17f,.97f,n.y);
                F aureole=F{1.31f,.647f,.293f}*(.012f*through);
                F lift=F{.12f,.09f,.074f}*(.176f+.824f*sand);
                float back=powf(sat(dot(params.sun,d)),42.f);
                F color=h.material==12?F{.172f,.156f,.147f}:h.albedo;
                if(h.material!=12&&h.material!=11)lift=lift*.43f;
                lit=lit+color*lift+F{.571f,.251f,.099f}*(back*.071f)+aureole;
                fog=fminf(.371f,.46f*fog+.39f*back*saturamp(1.2f,19.f,h.t));
            }
        }
        F air=beachSky(norm({d.x,.048f,d.z}),false);
        lit=mix(lit,air,fog);
        filterWeight=filterWeight*(1-fog);
    }
    if(params.hall<.5f && (params.burning>.004f || params.hotB.w>0||params.fuelCount)){
        float pass=1;
        F plasma=fireField(params.eye,d,h.t,idx,pass);
        if(pass<.998f){
            lit=lit*pass+plasma;
            filterWeight=filterWeight*pass;
            persistent=.39f;
        }
    }
    if(params.forestMode)humidAir(d,h.t,lit,filterWeight,rng);
    else if(params.canopy)forestAir(d,h.t,lit,filterWeight,rng);
    if(fractionWet>.003f){
        lit=mix(lit,filmColor,fractionWet);
        filterWeight=filterWeight*(1-fractionWet);
        persistent=.668f;
    }
    if(port.edge>.001f){
        float glimmer=powf(sat(dot(params.sun,d)),12.f);
        lit=mix(lit,lit*.68f+F{.168f,.177f,.178f}+F{.88f,.491f,.178f}*glimmer,port.edge*.61f);
        persistent=fminf(persistent,.144f);
    }
    if(params.hall>1.f&&params.hall<1.6f&&h.material!=Glass&&h.material!=Metal&&h.material!=Glow){
        // Mildly rough surfaces carry sampling noise in both their
        // diffuse and specular terms. Let the normal- and albedo-guided
        // pass reconstruct the glossy lobe and the small penumbrae, while
        // retaining an unfiltered share of the primary edge contrast.
        float clean=h.material==20?.086f:h.material==21?.123f:h.rough<.47f?.188f:.292f;
        F albedo=max3(filterWeight,unit(.087f));
        F variance=noisy*filterWeight+lit*(1.f-clean);
        noisy={variance.x/albedo.x,variance.y/albedo.y,variance.z/albedo.z};
        lit=lit*clean;
        filterWeight=albedo;
    }
    params.direct[idx]=vec4(lit,h.t);
    params.indirect[idx]=vec4(noisy,1.f);
    params.guide[idx]=vec4(filterWeight,1);
    params.normals[idx]=vec4(N,0);
    params.motion[idx]=vec4(h.prev,persistent);
}
FN F linear(unsigned idx){
    return xyz(params.direct[idx])+xyz(params.filtered[idx])*xyz(params.guide[idx]);
}
FN void resolve(uint3 c,uint3 sz,unsigned idx){
    F current=linear(idx);
    if(params.accumulated){
        // A truly stationary view can integrate independent subpixel and
        // lighting samples directly in linear HDR, without spatial history
        // clipping. A changed light or camera starts a fresh accumulation.
        F previous=params.accumulated>1?xyz(params.progressive[idx]):F{};
        F average=mix(previous,current,1.f/params.accumulated);
        float4 answer=vec4(min3(max3(average,{}),unit(100)),params.direct[idx].w);
        params.progressive[idx]=params.resolved[idx]=params.pixels[idx]=answer;
        return;
    }
    float4 flow=params.motion[idx];
    float4 velocity={0.f,0.f,0.f,0.f};
    if(params.historyOK && flow.w>.0f){
        RayCamera old=params.prev;
        F v=xyz(flow)-old.eye;
        float z=dot(old.forward,v);
        float px=(.5f+.5f*dot(old.right,v)/(z*sq(old.right)))*sz.x-.5f;
        float py=(.5f-.5f*dot(old.up,v)/(z*sq(old.up)))*sz.y-.5f;
        // Reproject to the pixel centre, keeping this frame's subpixel
        // jitter out of the history coordinate so static detail converges.
        px-=params.jitter.x;py-=params.jitter.y;
        if(params.shutter>.0f&&z>.065f){
            float ux=px-c.x,uy=py-c.y;
            float depth=params.direct[idx].w;
            float3 ray=norm(params.forward+params.right*((c.x+.5f+params.jitter.x)*2/sz.x-1.f)
                                         +params.up*(1.f-(c.y+.5f+params.jitter.y)*2/sz.y));
            float3 travel=(params.eye+ray*depth)-xyz(flow);
            float motion2=sq(travel);
            float speed2=motion2/(params.interval*params.interval);
            // Reject recycled instance slots and abrupt scene changes.
            if(speed2<7396.f||depth>440.f){
                float action=depth>440.f?0.f:saturamp(.013f,1.33f,speed2);
                float factor=params.shutter*(.15f+.85f*action);
                velocity={ux*factor,uy*factor,(sqrtf(sq(v))-depth)*factor,action};
            }
        }
        if(z>.01f&&px>=0&&py>=0&&px<sz.x-1&&py<sz.y-1){
            float target=sqrtf(dot(v,v));
            int x=int(px),y=int(py);
            float xt=px-x,yt=py-y;
            F oldRGB={},allColors={};float total=0;
            #pragma unroll
            for(int j=0;j<2;j++)for(int i=0;i<2;i++){
                float4 tap=params.history[(y+j)*sz.x+x+i];
                float weight=(i?xt:1-xt)*(j?yt:1-yt);
                allColors=allColors+xyz(tap)*weight;
                if(fabsf(tap.w-target)<.011f+.012f*target){
                    total+=weight;oldRGB=oldRGB+xyz(tap)*weight;
                }
            }
            {
                float motion=fabsf(c.x-px)+fabsf(c.y-py);
                // At a partially covered leaf edge, alternate samples can
                // legitimately belong to the sky. Discard history on large
                // disocclusions but permit partial coverage at stable edges.
                float trust=1-saturamp(.65f,3.8f,motion);
                float soft=(1-saturamp(0,.92f,total))*trust;
                if(total>.002f)oldRGB=oldRGB/total;else oldRGB=allColors;
                oldRGB=mix(oldRGB,allColors,soft);
                if(total>.985f&&x>0&&y>0&&x<int(sz.x)-2&&y<int(sz.y)-2){
                    // A cubic filter keeps fine grain through many
                    // reprojections. The linear one washes it out.
                    float wx[4]={xt*(-.5f+xt*(1.f-.5f*xt)),1.f+xt*xt*(-2.5f+1.5f*xt),xt*(.5f+xt*(2.f-1.5f*xt)),xt*xt*(-.5f+.5f*xt)};
                    float wy[4]={yt*(-.5f+yt*(1.f-.5f*yt)),1.f+yt*yt*(-2.5f+1.5f*yt),yt*(.5f+yt*(2.f-1.5f*yt)),yt*yt*(-.5f+.5f*yt)};
                    F sharp={};
                    #pragma unroll
                    for(int j=0;j<4;j++)for(int i=0;i<4;i++)sharp=sharp+xyz(params.history[(y+j-1)*sz.x+x+i-1])*(wx[i]*wy[j]);
                    oldRGB=max3(sharp,oldRGB*.31f);
                }
                F low=current,high=current;
                int x0=max(0,int(c.x)-1),x1=min(int(sz.x)-1,int(c.x)+1);
                int y0=max(0,int(c.y)-1),y1=min(int(sz.y)-1,int(c.y)+1);
                unsigned nearBy[4]={y0*sz.x+c.x,y1*sz.x+c.x,c.y*sz.x+x0,c.y*sz.x+x1};
                #pragma unroll
                for(int l=0;l<4;l++){
                    F rgb=linear(nearBy[l]);
                    low=min3(low,rgb);high=max3(high,rgb);
                }
                F pad=unit(.006f)+current*.22f;
                oldRGB=max3(low-pad,min3(oldRGB,high+pad));
                float blend=flow.w*fminf(1,1.8f*total+.86f*soft)/fmaxf(1.f,1.f+.035f*motion);
                // Resolve coverage in a softly compressed HDR domain to keep
                // a single sample of the solar disc from flooding the history.
                float currentW=(1-blend)/(1+brightness(current));
                float pastW=blend/(1+brightness(oldRGB));
                current=(current*currentW+oldRGB*pastW)/fmaxf(.0001f,currentW+pastW);
            }
        }
    }
    float4 ans=vec4(min3(max3(current,{}),unit(100)),params.direct[idx].w);
    params.resolved[idx]=ans;
    params.pixels[idx]=ans;
    if(params.shutter>0)params.motion[idx]=velocity;
}
// A shutter integrates scene-linear radiance along the projected displacement
// of each visible sample. Keep the unblurred resolve for history and reject
// a neighbouring surface when it is passing in front of this one.
FN void shutter(uint3 c,uint3 sz,unsigned idx){
    float4 flow=params.motion[idx];
    float q=flow.x*flow.x+flow.y*flow.y;
    if(q<.72f)return;
    float4 center=params.resolved[idx];
    float length=sqrtf(q);
    float cutoff=(.024f*sz.y)/fmaxf(.024f*sz.y,length);
    float x=flow.x*cutoff,y=flow.y*cutoff;
    int side=int(fminf(params.quality>=2?10.f:7.f,.66f*length+1));
    float exposure=.92f*saturamp(.81f,2.4f,length);
    F sum=xyz(center);
    float weights=1.f;
    float tolerance=.045f+.062f*center.w+fabsf(flow.z)*.46f;
    #pragma unroll 1
    for(int i=-side;i<=side;++i){
        if(!i)continue;
        float u=float(i)/float(2*side+1);
        int a=__float2int_rn(float(c.x)+x*u),b=__float2int_rn(float(c.y)+y*u);
        if(unsigned(a)>=sz.x||unsigned(b)>=sz.y)continue;
        unsigned sample=b*sz.x+a;
        float4 tap=params.resolved[sample];
        float4 other=params.motion[sample];
        // Foreground motion disoccludes what's behind it. The ray on a
        // slower background must not drag a nearby object along with it.
        float dt=tap.w-center.w;
        float scale=saturamp(-2.2f*tolerance,-.19f*tolerance,dt);
        float crossed=saturamp(.68f*tolerance,2.1f*tolerance,dt);
        float2 delta={flow.x-other.x,flow.y-other.y};
        float agree=rsqrtf(1.f+(.026f*(delta.x*delta.x+delta.y*delta.y)));
        float weight=scale*(.29f+.71f*agree)*(1.f-.293f*crossed)*(1.f-.51f*u*u);
        weight/=1+.029f*brightness(xyz(tap));
        sum=sum+xyz(tap)*weight;
        weights+=weight;
    }
    params.pixels[idx]=vec4(mix(xyz(center),sum/weights,exposure),center.w);
}
extern "C" __global__ void __raygen__scene(){
    uint3 coord=optixGetLaunchIndex(),size=optixGetLaunchDimensions();
    unsigned idx=coord.y*size.x+coord.x;
    if(params.stage==2){buildCoast(idx);return;}
    if(params.stage==3){photon(coord);return;}
    if(params.stage==4){scatterFluid(idx);return;}
    if(params.stage==9){classifyFluid(idx);return;}
    if(params.stage==5){mapCanopy(coord);return;}
    if(params.stage==6){focusPhoton(coord,size);return;}
    if(params.stage==7){mapGrove(coord);return;}
    if(params.stage==8){shutter(coord,size,idx);return;}
    if(params.stage){resolve(coord,size,idx);return;}
    float x=(coord.x+.5f+params.jitter.x)*2.f/size.x-1.f;
    float y=1.f-(coord.y+.5f+params.jitter.y)*2.f/size.y;
    F d=norm(params.forward+params.right*x+params.up*y);
    sampleWorld(d,idx,size.y);
}
