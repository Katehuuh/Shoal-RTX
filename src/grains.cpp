#include "grains.h"
#include <wrl/client.h>
#include <d3dcompiler.h>
#include <stdexcept>
#include <cstring>
#include <utility>

namespace shoal {
namespace {
using Microsoft::WRL::ComPtr;
constexpr UINT buckets=1u<<20u;
constexpr UINT groupSize=128;
struct Config {
    UINT count,previous,tick,mask;
    V source;
    float dt;
    UINT floorMode,waterStart;float massScale,scatter;
    V shelf;UINT burst;
};
static_assert(sizeof(Config)==64);
void require(HRESULT result,const char* msg) {
    if(FAILED(result)) throw std::runtime_error(msg);
}
struct Field {
    ComPtr<ID3D11Buffer> buffer;
    ComPtr<ID3D11ShaderResourceView> read;
    ComPtr<ID3D11UnorderedAccessView> write;
    void allocate(ID3D11Device* d,UINT count,UINT stride) {
        D3D11_BUFFER_DESC b{};
        b.ByteWidth=stride*count;
        b.BindFlags=D3D11_BIND_UNORDERED_ACCESS|D3D11_BIND_SHADER_RESOURCE;
        b.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        b.StructureByteStride=stride;
        require(d->CreateBuffer(&b,nullptr,&buffer),"Grain buffer allocation");
        D3D11_SHADER_RESOURCE_VIEW_DESC s{};
        s.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;
        s.Buffer.NumElements=count;
        require(d->CreateShaderResourceView(buffer.Get(),&s,&read),"Grain buffer SRV");
        D3D11_UNORDERED_ACCESS_VIEW_DESC view{};
        view.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;
        view.Buffer.NumElements=count;
        require(d->CreateUnorderedAccessView(buffer.Get(),&view,&write),"Grain buffer UAV");
    }
};
#include "grain_surface.h"
ComPtr<ID3D11ComputeShader> compileGrains(ID3D11Device* d,const char* entry){
    ComPtr<ID3DBlob> code,errors;
    HRESULT hr=D3DCompileFromFile(L"shaders/grains.hlsl",nullptr,D3D_COMPILE_STANDARD_FILE_INCLUDE,entry,
          "cs_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&errors);
    if(FAILED(hr))throw std::runtime_error(errors?static_cast<char*>(errors->GetBufferPointer()):"Cannot load shaders/grains.hlsl");
    ComPtr<ID3D11ComputeShader> shader;
    require(d->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&shader),"Grain compute shader");
    return shader;
}
}

struct Grains::Impl {
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<ID3D11ComputeShader> predict,solve;
    ComPtr<ID3D11Buffer> params;
    CourtGrid gallery;
    ComPtr<ID3D11ShaderResourceView> rockView;
    ComPtr<ID3D11Texture2D> rockHeight;
    unsigned rockVersion=0;
    ComPtr<ID3D11SamplerState> sample;
    Field position,velocity,forecast,speed,heads,links;
    UINT n=0,frame=0;
    unsigned carry=0;
    V oldNozzle{},oldDirection{};
    bool hadNozzle=false;
    float wake=0;

    Impl(ID3D11Device* d,ID3D11DeviceContext* c):ctx(c) {
        D3D11_TEXTURE2D_DESC patch{};
        patch.Width=patch.Height=StoneCatchment::side;
        patch.ArraySize=patch.MipLevels=patch.SampleDesc.Count=1;
        patch.Usage=D3D11_USAGE_DEFAULT;patch.Format=DXGI_FORMAT_R32_FLOAT;
        patch.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        require(d->CreateTexture2D(&patch,nullptr,&rockHeight),"Upper stone contact texture");
        require(d->CreateShaderResourceView(rockHeight.Get(),nullptr,&rockView),"Upper stone contact view");
        predict=compileGrains(d,"predict"); solve=compileGrains(d,"solve");
        for(Field* f:{&position,&velocity,&forecast,&speed})f->allocate(d,capacity,16);
        heads.allocate(d,buckets,4); links.allocate(d,capacity,4);
        D3D11_BUFFER_DESC b{};
        b.ByteWidth=sizeof(Config);
        b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        b.Usage=D3D11_USAGE_DYNAMIC;
        b.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        require(d->CreateBuffer(&b,nullptr,&params),"Grain parameters");
        D3D11_SAMPLER_DESC s{};
        s.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        s.MaxLOD=D3D11_FLOAT32_MAX;
        s.ComparisonFunc=D3D11_COMPARISON_NEVER;
        require(d->CreateSamplerState(&s,&sample),"Grain height sampler");
    }
    void dispatch(ID3D11ComputeShader* cs,ID3D11ShaderResourceView** src,ID3D11UnorderedAccessView** dest){
        ctx->CSSetShader(cs,nullptr,0);
        ctx->CSSetShaderResources(0,12,src);
        ctx->CSSetUnorderedAccessViews(0,4,dest,nullptr);
        ctx->Dispatch((n+groupSize-1)/groupSize,1,1);
        // Detach resources before changing a view from read to write.
        ID3D11UnorderedAccessView* nullOut[4]{};
        ID3D11ShaderResourceView* nullIn[12]{};
        ctx->CSSetUnorderedAccessViews(0,4,nullOut,nullptr);
        ctx->CSSetShaderResources(0,12,nullIn);
    }
    void advance(float dt,bool pouring,V source,ID3D11ShaderResourceView* coast,int mode,unsigned waterFrom,const StoneCatchment* rock,V direction) {
        if(dt<=0||!coast) return;
        dt=std::min(dt,1.f/60.f);
        UINT previous=n;
        V shelf=mode==1?direction:V{};
        bool concentrated=rock&&rock->emit;
        if(rock&&!rock->surface.empty()){
            if(rock->generation!=rockVersion){
                ctx->UpdateSubresource(rockHeight.Get(),0,nullptr,rock->surface.data(),StoneCatchment::side*sizeof(float),0);
                rockVersion=rock->generation;
            }
            shelf=rock->lower;
        }
        if(concentrated){
            source=rock->source;
            n=std::min(n+rock->emit,UINT(capacity));
        }else if(pouring&&n<capacity){
            // Accumulate the fractional grain exactly, without dependence
            // on floating-point rounding at a 60 / 120 Hz boundary.
            const unsigned steps=std::max(1u,unsigned(dt*120.f+.5f));
            carry+=steps*(previous>=waterFrom?9395u:20000u);
            // The camera pour is sampled just before the right endpoint.
            // A particle coincident with that boundary belongs to the next tick.
            UINT add=(mode==1?carry-1:carry)/120u;
            carry-=120u*add;
            n=std::min(mode?UINT(capacity):200000u,n+add);
        }
        // While nothing is poured the source is the eye of a diver and the
        // direction its velocity. The wake lives on for a second or two.
        const bool stir=mode==1&&!pouring&&!rock&&n>waterFrom;
        if(stir){
            const float push=std::min(1.f,3.7f*len(direction));
            wake+=(push-wake)*std::min(1.f,dt*(push>wake?7.f:.47f));
            hadNozzle=false;
        }else wake=0;
        if(!n)return;
        ++frame;
        ID3D11ShaderResourceView* a[12]={position.read.Get(),velocity.read.Get(),nullptr,nullptr,coast,nullptr,rockView.Get()};
        ID3D11UnorderedAccessView* b[]={forecast.write.Get(),speed.write.Get(),heads.write.Get(),links.write.Get()};
        ID3D11ShaderResourceView* c[12]={forecast.read.Get(),speed.read.Get(),heads.read.Get(),links.read.Get(),coast,
            gallery.bounds.Get(),rockView.Get(),gallery.faces.Get(),gallery.indices.Get(),
            gallery.coverage[0].Get(),gallery.coverage[1].Get(),gallery.coverage[2].Get()};
        ID3D11UnorderedAccessView* out[]={position.write.Get(),velocity.write.Get(),nullptr,nullptr};
        const UINT blank[4]={0xffffffff,0xffffffff,0xffffffff,0xffffffff};
        ctx->CSSetSamplers(0,1,sample.GetAddressOf());
        const UINT substeps=mode==1&&n>waterFrom?4u:3u;
        const UINT initial=previous;
        const bool swept=mode==1&&hadNozzle&&dot(oldDirection,shelf)>.8f&&len(oldNozzle-source)<.23f;
        for(UINT step=0;step<substeps;++step){
            const UINT active=mode==1?initial+((n-initial)*(step+1))/substeps:n;
            const float u=(step+.5f)/substeps;
            V from=swept?oldNozzle+(source-oldNozzle)*u:source;
            V axis=swept?norm(oldDirection+(shelf-oldDirection)*u):shelf;
            Config info{active,previous,frame,buckets-1,from,dt/substeps,UINT(mode),waterFrom,mode?.345f:1.f,stir?wake:mode?.76f:1.f,axis,stir?2u:UINT(concentrated)};
            previous=active;
            D3D11_MAPPED_SUBRESOURCE map{};
            require(ctx->Map(params.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&map),"Grain upload");
            memcpy(map.pData,&info,sizeof info);
            ctx->Unmap(params.Get(),0);
            ctx->CSSetConstantBuffers(0,1,params.GetAddressOf());
            ctx->ClearUnorderedAccessViewUint(heads.write.Get(),blank);
            dispatch(predict.Get(),a,b);
            dispatch(solve.Get(),c,out);
        }
        oldNozzle=source;oldDirection=shelf;hadNozzle=mode==1&&!stir;
        ctx->CSSetShader(nullptr,nullptr,0);
    }
};

Grains::Grains(ID3D11Device* d,ID3D11DeviceContext* c):impl(std::make_unique<Impl>(d,c)){}
Grains::~Grains()=default;
void Grains::setCourt(ID3D11Device* d,const Mesh& mesh,ID3D11ShaderResourceView* ivy,
    ID3D11ShaderResourceView* planter,ID3D11ShaderResourceView* chain){
    impl->gallery.build(d,mesh,ivy,planter,chain);
}
void Grains::reset(){impl->hadNozzle=false;impl->n=impl->frame=0;impl->carry=impl->rockVersion=0;}
int Grains::count()const{return int(impl->n);}
ID3D11ShaderResourceView* Grains::data()const{return impl->position.read.Get();}
void Grains::tick(float dt,bool pouring,V position,ID3D11ShaderResourceView* coastMap,int mode,unsigned waterFrom,const StoneCatchment* rock,V direction){
    impl->advance(dt,pouring,position,coastMap,mode,waterFrom,rock,direction);
}
}
