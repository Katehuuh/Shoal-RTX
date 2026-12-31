// Coverage queries are enabled on masked plant geometry only.
// They also run on shadow rays, so sunlight gets through the leaf gaps.
extern "C" __global__ void __anyhit__foliage(){
    const RayObject& obj=params.objects[optixGetInstanceId()];
    const unsigned* triangle=obj.indices+3*optixGetPrimitiveIndex();
    const RayVertex& a=obj.vertices[triangle[0]];
    unsigned slot=(a.mat&127u);
    bool classic=(a.mat&256u)!=0;
    if(classic){
        if(slot!=35u&&slot!=36u&&slot!=49u)return;
    }else if(slot<112u)return;
    const RayMaterial& field=params.materials[slot-32u+(classic?96u:0u)];
    if(!field.roughMap)return;
    const RayVertex& b=obj.vertices[triangle[1]],&c=obj.vertices[triangle[2]];
    float2 uv=optixGetTriangleBarycentrics();
    float x=a.u+(b.u-a.u)*uv.x+(c.u-a.u)*uv.y;
    float y=a.v+(b.v-a.v)*uv.x+(c.v-a.v)*uv.y;
    if(tex2DLod<float4>(field.roughMap,x,y,1.55f).x<.423f)optixIgnoreIntersection();
}

FN float thread(float distance,float width,float aa){
    return 1.f-saturamp(width,width+aa,fabsf(distance));
}
// Corded rosette. Distances are in cloth coordinates so all details follow
// the folds. A pixel cone widens distant stitches to suppress false motion.
static __noinline__ __device__ void weave(Hit& h,float x,float y,float footprint,F normal,F ray,bool far){
    float aa=far?.015f:fminf(.018f,.00147f+footprint*h.t*.73f);
    F base=h.albedo;
    float r=hypotf(x,y+.04f),angle=atan2f(x,y+.04f);
    float m=0,under=0;
    if(r<.91f){
        float p=cosf(18.f*angle),q=cosf(9*angle);
        float lace=cosf(36.f*angle+1.23f*sinf(r*76.f));
        float spoke=sinf(9.f*angle+.17f*cosf(r*38.f));
        float petal=cosf(12.f*angle+.13f*sinf(31.f*r));
        float rim=.783f+.021f*p+.005f*lace;
        under=(1-saturamp(rim,rim+aa,r))*.29f;
        m=thread(r-rim,.0068f,aa)+thread(r-rim+.024f,.0057f,aa)
            +thread(r-.647f,.0093f,aa)+thread(r-.626f,.003f,aa)
            +thread(r-.171f,.0047f,aa)+thread(r-.114f,.0095f,aa);
        m+=.87f*thread(r-.702f+.019f*lace,.0065f,aa);
        m+=thread(r-.48f+.092f*p,.0065f,aa)+thread(r-.466f+.092f*p,.0043f,aa);
        m+=thread(r-.558f+.031f*lace,.0069f,aa)+thread(r-.28f+.087f*petal,.0072f,aa);
        m+=thread(r-.269f+.084f*petal,.0066f,aa)+thread(r-.218f+.045f*petal,.0074f,aa);
        m+=thread(r-.118f+.036f*petal,.0037f,aa)+.66f*thread(r-.078f+.025f*q,.006f,aa);
        m+=thread(spoke*.037f,.002f,aa)*saturamp(.18f,.31f,r)*(1-saturamp(.54f,.62f,r));
        m+=thread(r-.69f+.011f*spoke,.004f,aa);
    }
    float hem=y+1.745f;
    if(hem<.36f){
        float a=39.27f*x;
        float knots=cosf(a), cord=cosf(a*.5f+.21f);
        float shape=.234f+.023f*cord;
        m+=thread(hem-.032f,.024f,aa)+thread(hem-.085f,.006f,aa)
           +thread(hem-.119f-.013f*knots,.005f,aa)+thread(hem-shape,.0081f,aa)
           +thread(hem-shape+.046f,.007f,aa)+thread(hem-.19f-.031f*knots,.0053f,aa);
        under+=saturamp(.079f,.111f,hem)*saturamp(.30f,.245f,hem)*.21f;
    }
    m=sat(m)*(.95f-.28f*saturamp(.004f,.02f,aa));
    float bias=far?.53f:smoothNoise(x*212.f,y*373.f);
    float detail=far?.71f:.58f+.40f*bias+.19f*octave(x*8.6f,y*8.7f);
    float velvet=fifth(1.f-fabsf(dot(normal,ray)));
    h.albedo=mix(base*(.79f+.23f*detail)+F{.021f,.017f,.015f}*(.15f+velvet),
                 F{.305f,.16f,.046f}*detail,sat(.75f*m+under));
    h.metal=.44f*m;h.rough=.832f-.44f*m;
    if(!far&&footprint*h.t<.022f){
        float lod=log2f(.98f+footprint*h.t*925);
        F q=fetch(params.materials[29].normalMap,x*.8f,y*.8f,lod)*2-unit(1);
        h.n=norm(normal+F{0,.21f*q.x,-.20f*q.y}+F{0,1,-1}*((bias-.50f)*.16f*m));
    }
}
