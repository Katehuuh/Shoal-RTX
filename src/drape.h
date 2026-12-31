#pragma once
#include "shared.h"

namespace shoal {
// Positions and material coordinates are kept in atrium metres. The same
// dynamic vertex buffer supplies the depth, visibility and radiance passes.
struct Drape {
    static constexpr int cols=94,rows=63,stride=cols+1,points=(cols+1)*(rows+1);
    struct Strand {uint16_t i,j;float rest,weight;};
    std::vector<V> start,now,old;
    std::vector<Strand> links;
    std::vector<float> inv;
    std::vector<FabricContact> contacts;
    std::vector<Vertex>* surface=nullptr;
    unsigned version=0;
    bool weighted=false;
    int slot=-1,tickCount=0;
    float peak=0.f;
    int impacts=0;
    void init(Mesh& panel,int slot);
    void reset();
    void tick(float dt,float metres,Physics& physics);
    void project(FabricContact& contact,float metres,float dt,bool feedback,Physics& physics);
    void refresh();
};
}
