#pragma once
// Original segmented shell for the jointed laboratory mannequin.
// Local +Y is the spine. The visor faces -Z. All joint locations follow
// the rigid-body skeleton. No per-frame vertex updates are needed.
namespace armor {
constexpr V porcelain{.966f,.969f,.978f}, pale{.849f,.864f,.882f}, trim{.206f,.229f,.237f};
constexpr V gasket{.060f,.067f,.077f}, lens{.786f,.827f,.861f}, nickel{.54f,.56f,.58f};
struct Section {float y,x,z,off=0;};
inline float spow(float x,float e){return copysignf(powf(fabsf(x),e),x);}
inline void loft(Sculpt& s,std::initializer_list<Section> sections,V color,Material mat,float exponent=.85f,int n=24){
    std::vector<Section> contour(sections);
    const int count=int(contour.size());
    auto at=[&](float a,int j){
        auto [y,x,z,o]=contour[j];
        return V{x*spow(sinf(a),exponent),y,o-z*spow(cosf(a),exponent)};
    };
    auto point=[&](float a,float v){
        float row=std::clamp(v,0.f,1.f)*(count-1);
        int j=std::min(int(row),count-2);
        float t=row-j;
        V lhs=at(a,j),rhs=at(a,j+1);
        V prev=at(a,std::max(j-1,0)),next=at(a,std::min(j+2,count-1));
        float distance=len(rhs-lhs);
        V v0=norm(rhs-prev)*std::min(distance,.5f*len(rhs-prev));
        V v1=norm(next-lhs)*std::min(distance,.5f*len(next-lhs));
        return lhs+(rhs-lhs)*(t*t*(3-2*t))+v0*(t*(1-t)*(1-t))-v1*(t*t*(1-t));
    };
    s.surface(n*2,(count-1)*4,{},color,mat,[&](float u,float v){
        float a=u*2*pi;
        V along=point(a+.00043f,v)-point(a-.00043f,v);
        V up=point(a,v+.00046f)-point(a,v-.00046f);
        return std::pair{point(a,v),norm(cross(up,along))};
    });
}
// A machined joint cover, oriented along the local X hinge axis.
inline void axle(Sculpt& s,float y,float z,float x,float r){
    uint32_t first=uint32_t(s.mesh.vertices.size());
    s.cylinder(r,2*x,{},gasket,Plain);
    for(float side:{1.f,-1.f}){
        s.cylinder(r*.84f,.007f,{0,side*(x-.0004f),0},trim,Metal);
        s.cylinder(r*.76f,.008f,{0,side*(x+.0025f),0},porcelain,Paint);
        s.cylinder(r*.23f,.009f,{0,side*(x+.004f),0},trim,Plain);
        s.cylinder(r*.16f,.011f,{0,side*(x+.005f),0},nickel,Metal);
        for(int i=0;i<5;i++){
            float a=2*pi*i/5;
            s.cylinder(r*.056f,.008f,{r*.706f*cosf(a),side*(x+.0024f),r*.706f*sinf(a)},gasket,Plain);
        }
    }
    for(size_t i=first;i<s.mesh.vertices.size();i++){
        auto& v=s.mesh.vertices[i];
        v.pos={v.pos.y,v.pos.x+y,v.pos.z+z};v.normal={v.normal.y,v.normal.x,v.normal.z};
    }
}
inline void faceplate(Sculpt& s){
    // A continuous double-curved view port that wraps around the cheekbones.
    for(int ring=0;ring<2;ring++){
        s.surface(68,32,{},ring?lens:gasket,ring?Visor:Plain,[=](float u,float v){
            auto point=[&](float u,float v){
                float a=(2*u-1)*1.46f;
                float trim=ring?.006f:0;
                float temple=powf(fabsf(sinf(a)),2.2f);
                float crest=.032f*expf(-5.143f*a*a);
                float h=.174f+crest-.082f*temple;
                float y=.059f+crest-.043f*temple-trim-v*(h-2*trim);
                float r=sqrtf(std::max(.02f,1-y*y/.026f));
                if(ring) r+=.017f;
                return V{.132f*r*sinf(a),y,-.019f-.154f*r*cosf(a)};
            };
            V p=point(u,v),dx=point(u+.0001f,v)-point(u-.0001f,v);
            V dy=point(u,v+.0001f)-point(u,v-.0001f);
            return std::pair{p,norm(cross(dx,dy))};
        });
    }
}
inline void build(Sculpt& s,Model m){
    switch(m){
    case Head:
        loft(s,{{-.159f,.021f,.046f,-.044f},{-.153f,.059f,.082f,-.033f},{-.132f,.084f,.115f,-.023f},
                {-.092f,.103f,.133f,-.009f},{-.035f,.124f,.146f,-.003f},{.025f,.129f,.151f},
                {.083f,.114f,.129f,.005f},{.122f,.086f,.094f,.008f},{.148f,.049f,.059f,.009f},{.155f,.002f,.002f,.009f}},
                porcelain,Paint,.984f,36);
        faceplate(s);
        axle(s,-.016f,.007f,.125f,.036f);
        // Chin guard, brow seam and recessed ventilation slits.
        loft(s,{{-.157f,.07f,.070f,-.050f},{-.143f,.084f,.099f,-.038f},{-.107f,.103f,.121f,-.018f},{-.102f,.105f,.122f,-.017f}},
                pale,Paint,.81f);
        for(int i=0;i<3;i++)s.block({0,-.116f-.009f*i,-.139f},{.034f,.0025f,.0038f},.0016f,trim,Plain);
        for(float sign:{-1.f,1.f}){
            s.oval({sign*.069f,.072f,-.11f},{.006f,.006f,.007f},trim,Metal,10);
            s.oval({sign*.087f,.006f,.108f},{.009f,.056f,.008f},trim,Plain,14);
        }
        break;
    case Chest:
        loft(s,{{-.24f,.105f,.076f},{-.218f,.119f,.094f},{-.06f,.163f,.103f},{.10f,.192f,.11f},{.172f,.154f,.088f}},
             gasket,Plain,.77f);
        for(int i=0;i<4;i++){
            float y=-.208f+i*.041f,x=.135f+.0045f*i;
            loft(s,{{y-.025f,x-.005f,.118f},{y-.019f,x,.121f},{y+.017f,x+.005f,.122f},{y+.023f,x+.001f,.118f}},
                 i==0?pale:porcelain,Paint,.71f,20);
        }
        loft(s,{{-.077f,.151f,.119f},{-.063f,.163f,.128f},{.016f,.202f,.139f,-.009f},{.111f,.243f,.149f,-.012f},
            {.141f,.219f,.139f,-.014f},{.167f,.181f,.129f,-.008f},{.196f,.133f,.105f},{.211f,.097f,.086f}},
            porcelain,Paint,.86f,32);
        s.cylinder(.087f,.119f,{0,.222f,0},trim,Metal);
        s.ring(.103f,.012f,porcelain,Paint,.202f);
        s.ring(.079f,.009f,gasket,Plain,.258f);
        s.block({0,.028f,.134f},{.061f,.081f,.012f},.011f,pale,Paint);
        for(int j=0;j<7;j++)s.block({0,-.021f+j*.014f,.147f},{.034f,.002f,.002f},.001f,gasket,Plain);
        for(float side:{-1.f,1.f})s.oval({side*.214f,.119f,0},{.062f,.061f,.081f},pale,Paint,16);
        break;
    case Hips:
        loft(s,{{-.121f,.03f,.098f},{-.104f,.105f,.115f},{-.029f,.18f,.128f},{.025f,.194f,.124f},
            {.058f,.173f,.115f},{.099f,.145f,.094f}},porcelain,Paint,.79f);
        loft(s,{{.036f,.191f,.126f},{.051f,.192f,.125f},{.072f,.159f,.112f}},pale,Paint,.81f);
        for(float side:{-1.f,1.f})s.oval({side*.114f,-.044f,-.021f},{.084f,.108f,.109f},gasket,Plain,20);
        break;
    case UpperArm:
        s.oval({0,.105f,0},{.084f,.102f,.094f},porcelain,Paint,23);
        loft(s,{{-.15f,.049f,.056f},{-.112f,.065f,.064f},{.022f,.069f,.071f},{.091f,.077f,.082f},{.147f,.065f,.071f}},
             porcelain,Paint,.91f,20);
        s.ring(.061f,.004f,pale,Paint,-.1175f);
        s.oval({0,-.126f,0},{.061f,.071f,.066f},trim,Plain,16);
        axle(s,-.138f,0,.066f,.047f);
        // Flush inspection ports at the elbow on both sides.
        for(float sign:{-1.f,1.f})
            s.oval({0,-.111f,sign*.066f},{.049f,.059f,.008f},graphite,Plain,10);
        break;
    case Forearm:
        loft(s,{{-.137f,.048f,.047f},{-.13f,.052f,.05f},{-.083f,.055f,.061f,.003f},{.024f,.074f,.08f,.009f},
              {.087f,.071f,.078f,.012f},{.12f,.064f,.061f,.017f}},porcelain,Paint,.78f);
        s.cylinder(.051f,.031f,{0,-.119f,0},trim,Metal);
        s.ring(.052f,.0032f,gasket,Plain,-.106f);
        s.oval({0,.104f,.022f},{.069f,.055f,.069f},pale,Paint,16);
        break;
    case Palm:
        s.oval({0,.073f,0},{.043f,.05f,.045f},gasket,Plain,14);
        s.block({0,.017f,0},{.037f,.053f,.058f},.028f,trim,Metal);
        for(float side:{-1.f,1.f})s.oval({.032f*side,.019f,0},{.014f,.043f,.057f},porcelain,Paint,14);
        for(int i=0;i<4;i++){
            float z=(-1.5f+i)*.026f;
            float drift=.014f*fabsf(i-1.6f);
            for(int j=0;j<3;j++){
                s.oval({.003f+.0037f*j*j,-.035f-.024f*j+drift,z},{.0117f,.0168f,.0115f},j==2?trim:porcelain,j==2?Plain:Paint,11);
                if(j)s.oval({.002f+.0037f*j*j,-.023f-.024f*j+drift,z},{.0125f,.007f,.0123f},gasket,Plain,9);
            }
        }
        s.oval({.008f,-.008f,-.059f},{.022f,.044f,.017f},graphite,Plain,14);break;
    case Thigh:
        loft(s,{{-.183f,.078f,.074f},{-.151f,.087f,.088f},{-.028f,.098f,.104f,-.006f},
              {.088f,.101f,.116f,-.005f},{.148f,.106f,.121f},{.168f,.099f,.115f}},porcelain,Paint,.84f);
        s.oval({0,.151f,0},{.097f,.095f,.118f},gasket,Plain,20);
        axle(s,-.196f,0,.074f,.073f);
        s.block({0,-.048f,.093f},{.045f,.061f,.012f},.009f,trim,Plain);
        break;
    case Shin:
        loft(s,{{-.175f,.048f,.057f},{-.154f,.054f,.062f},{.02f,.078f,.099f,.011f},{.085f,.084f,.101f,.008f},
              {.126f,.082f,.094f},{.167f,.065f,.069f}},porcelain,Paint,.79f);
        s.oval({0,.153f,-.053f},{.079f,.09f,.056f},porcelain,Paint,19);
        s.oval({0,-.159f,0},{.058f,.077f,.064f},gasket,Plain,16);
        break;
    case Boot:
        loft(s,{{-.062f,.082f,.138f},{-.043f,.087f,.152f},{.011f,.083f,.142f},{.046f,.075f,.096f,.037f},
            {.08f,.062f,.077f,.051f}},porcelain,Paint,.69f);
        s.block({0,-.045f,0},{.083f,.025f,.15f},.021f,graphite,Plain);
        for(int i=-4;i<=4;i++)s.block({0,-.066f,i*.03f},{.071f,.006f,.009f},.003f,trim,Plain);
        break;
    default:break;
    }
    // Shoulder breadth, forearm taper and the visor's horizontal curve
    // are tuned in part space. Joint frames stay on the original axes.
    V scale{1,1,1};
    if(m==Head)scale={.976f,.966f,.951f};
    if(m==Chest)scale={.973f,1.f,1.f};
    if(m==UpperArm)scale={1.102f,1.f,1.116f};
    if(m==Forearm)scale={1.107f,1.f,1.094f};
    if(m==Boot)scale={1.012f,1.f,.923f};
    if(m==Thigh||m==Shin)scale={1.036f,1.f,1.038f};
    for(auto& v:s.mesh.vertices){
        v.pos=mul(v.pos,scale);
        v.normal=norm(V{v.normal.x/scale.x,v.normal.y/scale.y,v.normal.z/scale.z});
    }
}
}
