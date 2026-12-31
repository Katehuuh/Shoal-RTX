#pragma once
#include "shared.h"
#include <d3d11.h>
#include <memory>

namespace shoal {
// Positions stay on the GPU. The CPU only tracks emission and dispatches.
class Grains {
public:
    static constexpr int capacity=201262;
    Grains(ID3D11Device*,ID3D11DeviceContext*);
    ~Grains();
    void reset();
    void setCourt(ID3D11Device*,const Mesh&,ID3D11ShaderResourceView* ivy,ID3D11ShaderResourceView* planter,ID3D11ShaderResourceView* chain);
    int count() const;
    void tick(float dt,bool pouring,V position,ID3D11ShaderResourceView* coastMap,int mode=0,unsigned waterFrom=0xffffffffu,const StoneCatchment* rock=nullptr,V direction={});
    ID3D11ShaderResourceView* data() const; // StructuredBuffer<float4> (world xyz, radius)
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
}
