#pragma once
#include "shared.h"
#include "render.h"
#include <d3d11.h>
#include <memory>
#include <cstdint>

namespace shoal {
// A single Trace object owns the OptiX context, geometry and interop resources.
// D3D11 owns the lifetime of the graphics device and immediate context.
class Trace {
public:
    Trace(ID3D11Device*,ID3D11DeviceContext*);
    ~Trace();
    void load(const std::vector<Mesh>&);
    void resize(int w,int h);
    ID3D11ShaderResourceView* render(const View&,const std::vector<Draw>&,const void* surface,ID3D11ShaderResourceView* particles,int count,uint64_t grainVersion);
    bool available()const { return impl!=nullptr; }
    const std::string& error()const { return reason; }
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
    std::string reason;
    void disable(const char*);
};
}
