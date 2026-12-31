#pragma once
#include "shared.h"

namespace shoal {
// A single static forest is shared by the architecture and material studies.
// Large trees share geometry and a BLAS. The ground and pyramid are also
// retained on the CPU for triangle-level collisions in the flight scene.
struct Wilds {
    int below=-1,flightFloor=-1,firstTree=-1,lastTree=-1,cap=-1;
    std::vector<Collider> trunks,groveTrunks,flightTrunks;
    std::vector<Draw> set,grove,flight;
    uint64_t triangles=0;
    void init(std::vector<Mesh>&);
    static float ground(float x,float z);
    static float glade(float x,float z);
    static float foothills(float x,float z);
    static float flightGround(float x,float z);
    static constexpr float height=1.94f;
    static constexpr float flightScale=.75f;
};
}
