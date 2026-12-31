#pragma once
#include "shared.h"
#include "fine_sand.h"

namespace shoal {
// Surface positions in metres, volume flux per unit width in m²/s.
// Coordinates run from -24 to +24 including both endpoints.
class Beach final : public Coast {
public:
    static constexpr int N = 512;
    static constexpr float dx = 48.f / (N-1);
    Beach();
    void reset();
    void changeBank(int section);
    int strandId=0;
    void tick(float dt);
    const void* pixels() const { return strandId==9&&face.size()==field.size()?face.data():field.data(); }
    const void* flowMap() const { return flow.data(); }
    float ground(float x, float z) const override;
    float originalBed(float x,float z)const override{return strandId?strand::bank(x,z,strandId):baseY(x,z);}
    void copyBed(float* output,int size)const override;
    float sea(float x, float z) const override;
    void imprint(float x, float z, float radius, float depth) override;
    float cut(float x,float z,float rx,float rz,float yaw,float depth,float square=.6f,float retain=0.f);
    float deposit(float x,float z,float volume);
    FineSand fine;
    // Patches that are out of sight keep their exact shape. Meanwhile the
    // coarse shore carries their average, which is taken back on return.
    struct Shelved{float cx,cz,cell;std::vector<float> dh,damp;std::vector<std::pair<int,float>> mean;};
    std::vector<Shelved> shelf;
    void leave();
    bool recall(float x,float z,float radius);
    void lookAt(float x,float z){if(strandId==0&&!fine.covers(x,z,0.f))recall(x,z,.29f);}
    float smoothBed(float x,float z)const;
    void refine(){fine.build([&](float x,float z){return smoothBed(x,z);});}
    void splash(float x, float z, float radius, float strength) override;
    void obstacle(V center,V halfExtents) override;
    void (*onSplash)(float x,float z,float radius,float strength) = nullptr;
    float elapsed = 0;
    float swellGain=1,tideLevel=0,surgeTime=-100.f;
    float offshoreHeight(float x,float z)const;
private:
    struct Cell { float bed, surface, wet, foam; };
    struct Flux { float right, offshore; };
    struct Transport { float x,z,coverage,front; };
    static_assert(sizeof(Transport)==16);
    std::vector<Transport> flow,incoming;
    std::vector<float> blanket;
    static_assert(sizeof(Cell)==16);
    std::vector<Cell> field,face;
    std::vector<Flux> flux;
    std::vector<float> base,solid,compaction;
    int mixing=0;
    void settle(float x,float z,float radius);
    void sediment(float stepSeconds);
    float sample(float x,float z, float Cell::*v) const;
    void step(float dt);
    void forceSwells(float dt);
};
}
