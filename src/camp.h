#pragma once
#include "render.h"
#include <array>

namespace shoal {
struct PalmFrond {
    std::array<V,15> rest{},x{},previous{};
    std::array<std::vector<unsigned>,14> bound;
};
class Camp {
    struct Splinter { V pos, velocity; float age, size, spin; bool wedge=false; };
    static constexpr int strikes=9,kerfCount=5;
    Coast* bed=nullptr;
    int stones=0,logs=0,embers=0,palm=0,stump=0,crown=0,chip=0,flake=0;
    std::array<int,strikes+1> lower{},upper{};
    std::array<int,kerfCount+1> sliceNear{},sliceFar{};
    int midSection=0,crossHits=0,kindling=0;
    V pivot{},fire{},seat{},crossPlane{};
    std::vector<Splinter> pieces;
    float clock=0, fireHeat=1, angle=0, omega=0, cooldown=0,dropSpeed=0;
    float slide=0,slideSpeed=0,settle=0;
    bool shaped=false,grounded=false;
    std::array<PalmFrond,26> fronds;
    std::vector<Vertex> crownBase,crownShape;
    unsigned frondVersion=0,loadedVersion=0;
    void flexCrown(V top,float dt);
    int damage=0;
    bool lit=true,fallen=false,splashed=false,split=false,slowFall=false;
    int cutPalm=0;
    void advance(float dt);
    void splinter(V center,V out,V incoming,int count);
public:
    Camp()=default;
    void setup(std::vector<Mesh>&);
    void reset(Coast&);
    void tick(float dt);
    bool chop(V eye,V direction);
    V edgeTarget(int index,bool saw=false)const;
    V origin()const{return pivot;}
    int crossDepth()const{return crossHits;}
    bool contact(V from,V to,V velocity,bool saw);
    void toggleFire();
    void canopyData(View& v);
    V stemAt(float f) const;
    bool separate(V& pos,Q& rot);
    bool crosscut();
    int cutDepth()const{return damage;}
    float inclination()const{return angle;}
    bool segmented()const{return split;}
    int tinderMesh()const{return kindling;}
    bool severed() const { return damage==strikes; }
    void flyChips(V p);
    V firePos()const {return fire+V{0,.36f,0};}
    float burning()const {return fireHeat;}
    void draw(std::vector<Draw>& out,std::vector<Particle>& p,bool hideFire=false)const;
};
}
