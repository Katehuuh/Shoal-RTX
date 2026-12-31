#include "render.h"
#include "grains.h"
#include "rt.h"
#include <wrl/client.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <stdexcept>
#include <cstdio>
#include <sstream>
#include <filesystem>
#include <array>
#undef small
namespace shoal {
using namespace DirectX;
using Microsoft::WRL::ComPtr;
template<class T> using Ptr=ComPtr<T>;
static void check(HRESULT hr,const char* msg="D3D error"){
    if(FAILED(hr)){
        char s[400];sprintf_s(s,"%s (%08x)",msg,unsigned(hr));throw std::runtime_error(s);
    }
}
struct Texture {
    Ptr<ID3D11Texture2D> tex;
    Ptr<ID3D11RenderTargetView> rtv;
    Ptr<ID3D11ShaderResourceView> srv;
    Ptr<ID3D11DepthStencilView> dsv;
};
struct GMesh {Ptr<ID3D11Buffer> vb,ib;UINT n=0;};
struct Instance {M world;Q tint;};
struct Batch { UINT slot,start,n; };
struct Constants {
 M vp,invVP,lightVP;
 V eye;float time;
 V sunDir;float hall;
 V sunLight;float mirror;
 V skyLight;float shadow;
 V2 pixel;float day,exposure;
 V right;float sim;
 V up;float underwater;
 V fire;float burning;
 Q crystal[8];
 Q optics;
 Q surfaceOptics,islandShape;
};
static_assert(sizeof(Constants)%16==0);
using Buffer=Ptr<ID3D11Buffer>;
using VS=Ptr<ID3D11VertexShader>;
using PS=Ptr<ID3D11PixelShader>;
class D3D final : public Render {
    Ptr<ID3D11Device> dev;
    Ptr<ID3D11DeviceContext> ctx;
    Ptr<IDXGISwapChain> swap;
    Ptr<IWICImagingFactory> wic;
    Ptr<ID2D1Factory> two;
    Ptr<ID2D1RenderTarget> ui;
    Ptr<ID2D1SolidColorBrush> brush;
    Ptr<IDWriteFactory> write;
    Ptr<IDWriteTextFormat> text,small,title,mono;
    Texture back,depth,mirror,mirrorZ,shadow,scene,coast,finalZ,finalImg,bloom;
    Texture materials[10];
    VS vs,screen,puffs,grainVertex;
    PS ps,water,sky,grade,puff,bloomPS,grainPixel,tracePS;
    bool shadowReady=false;
    int architectureSlot=3;
    unsigned oldDrape=0;
    float oldScale=0;
    V oldSun{};
    std::unique_ptr<Grains> grains;
    uint64_t grainVersion=0;
    std::unique_ptr<Trace> rays;
    bool enableRays=true, rayFrame=false;
    Ptr<ID3D11InputLayout> layout,points;
    Ptr<ID3D11SamplerState> clamp,nearest,wrap,compare;
    Ptr<ID3D11DepthStencilState> dwrite,dread;
    Ptr<ID3D11RasterizerState> normal,bias;
    Ptr<ID3D11BlendState> blend;
    Buffer cb,instances,particles;
    std::vector<GMesh> meshes;
    std::vector<Batch> batches;
    std::vector<Instance> inst;
    std::vector<Draw> sorted;
    Constants f{};
    int w=0,h=0;
    template<class T> Buffer buffer(UINT n,UINT bind,const T* data=nullptr){
        D3D11_BUFFER_DESC b{};b.ByteWidth=sizeof(T)*n;b.BindFlags=bind;
        b.Usage=data?D3D11_USAGE_IMMUTABLE:D3D11_USAGE_DYNAMIC;
        b.CPUAccessFlags=data?0:D3D11_CPU_ACCESS_WRITE;
        D3D11_SUBRESOURCE_DATA sub{data}; Buffer buf;
        check(dev->CreateBuffer(&b,data?&sub:nullptr,&buf),"CreateBuffer");return buf;
    }
    void upload(ID3D11Buffer* b,const void* p,size_t bytes) {
        if(!bytes)return;
        D3D11_MAPPED_SUBRESOURCE map{};
        check(ctx->Map(b,0,D3D11_MAP_WRITE_DISCARD,0,&map),"Map buffer");
        memcpy(map.pData,p,bytes);ctx->Unmap(b,0);
    }
    Texture target(UINT x,UINT y,bool isZ=false,bool isField=false) {
        Texture t;
        D3D11_TEXTURE2D_DESC d{}; d.Width=x;d.Height=y;d.ArraySize=1;d.MipLevels=1;d.SampleDesc.Count=1;
        d.Format=isField?DXGI_FORMAT_R32G32B32A32_FLOAT:isZ?DXGI_FORMAT_R32_TYPELESS:DXGI_FORMAT_R16G16B16A16_FLOAT;
        d.BindFlags=D3D11_BIND_SHADER_RESOURCE|(isZ?D3D11_BIND_DEPTH_STENCIL:isField?0:D3D11_BIND_RENDER_TARGET);
        check(dev->CreateTexture2D(&d,nullptr,&t.tex),"Frame texture");
        if(isZ){
            D3D11_DEPTH_STENCIL_VIEW_DESC a{};a.Format=DXGI_FORMAT_D32_FLOAT;a.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
            check(dev->CreateDepthStencilView(t.tex.Get(),&a,&t.dsv));
            D3D11_SHADER_RESOURCE_VIEW_DESC b{};b.Format=DXGI_FORMAT_R32_FLOAT;b.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;b.Texture2D.MipLevels=1;
            check(dev->CreateShaderResourceView(t.tex.Get(),&b,&t.srv));
        }else{
            if(!isField)check(dev->CreateRenderTargetView(t.tex.Get(),nullptr,&t.rtv));
            check(dev->CreateShaderResourceView(t.tex.Get(),nullptr,&t.srv));
        }
        return t;
    }
    Texture photo(const std::wstring& name){
        Texture t;Ptr<IWICBitmapDecoder> decoder;
        check(wic->CreateDecoderFromFilename(name.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder),"Missing surface texture");
        Ptr<IWICBitmapFrameDecode> frame;check(decoder->GetFrame(0,&frame));
        UINT x,y;check(frame->GetSize(&x,&y));
        Ptr<IWICFormatConverter> convert;check(wic->CreateFormatConverter(&convert));
        check(convert->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
        std::vector<BYTE> pixels(4*x*y);
        check(convert->CopyPixels(nullptr,4*x,UINT(pixels.size()),pixels.data()));
        D3D11_TEXTURE2D_DESC d{};d.Width=x;d.Height=y;d.ArraySize=1;d.SampleDesc.Count=1;
        d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        d.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
        check(dev->CreateTexture2D(&d,nullptr,&t.tex));
        check(dev->CreateShaderResourceView(t.tex.Get(),nullptr,&t.srv));
        ctx->UpdateSubresource(t.tex.Get(),0,nullptr,pixels.data(),4*x,0);
        ctx->GenerateMips(t.srv.Get());return t;
    }
    Ptr<ID3DBlob> compile(const char* name,const char* target) {
        Ptr<ID3DBlob> code,msg;
        HRESULT hr=D3DCompileFromFile(L"shaders/world.hlsl",nullptr,D3D_COMPILE_STANDARD_FILE_INCLUDE,name,target,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&msg);
        if(FAILED(hr)&&msg)throw std::runtime_error((char*)msg->GetBufferPointer());
        check(hr,"Could not compile scene shaders");return code;
    }
    void program(){
        auto vertex=[&](VS& v,const char* fn){
            auto code=compile(fn,"vs_5_0");check(dev->CreateVertexShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&v));return code;
        };
        auto frag=[&](PS& p,const char* fn){
            auto code=compile(fn,"ps_5_0");check(dev->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&p));
        };
        auto v=vertex(vs,"vs");auto u=vertex(puffs,"puffVS");vertex(screen,"screenVS");
        vertex(grainVertex,"grainVS");frag(grainPixel,"grainPS");frag(tracePS,"tracePS");
        grains=std::make_unique<Grains>(dev.Get(),ctx.Get());
        frag(ps,"ps");frag(grade,"grade");frag(sky,"skyPS");frag(water,"waterPS");frag(puff,"puffPS");frag(bloomPS,"bloomPS");
        constexpr auto f3=DXGI_FORMAT_R32G32B32_FLOAT,f4=DXGI_FORMAT_R32G32B32A32_FLOAT;
        constexpr auto ins=D3D11_INPUT_PER_INSTANCE_DATA;
        D3D11_INPUT_ELEMENT_DESC model[]={
            {"POSITION",0,f3,0,0},{"NORMAL",0,f3,0,12},{"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,24},
            {"COLOR",0,f3,0,32},{"MATERIAL",0,DXGI_FORMAT_R32_UINT,0,44},
            {"INST",0,f4,1,0,ins,1},{"INST",1,f4,1,16,ins,1},{"INST",2,f4,1,32,ins,1},{"INST",3,f4,1,48,ins,1},
            {"TINT",0,f4,1,64,ins,1}
        };
        check(dev->CreateInputLayout(model,10,v->GetBufferPointer(),v->GetBufferSize(),&layout));
        D3D11_INPUT_ELEMENT_DESC p[]={{"POSITION",0,f3,0,0,ins,1},{"SIZE",0,DXGI_FORMAT_R32_FLOAT,0,12,ins,1},{"COLOR",0,f4,0,16,ins,1}};
        check(dev->CreateInputLayout(p,3,u->GetBufferPointer(),u->GetBufferSize(),&points));
        cb=buffer<Constants>(1,D3D11_BIND_CONSTANT_BUFFER);instances=buffer<Instance>(45056,D3D11_BIND_VERTEX_BUFFER);
        particles=buffer<Particle>(16384,D3D11_BIND_VERTEX_BUFFER);
        D3D11_RASTERIZER_DESC raster{};raster.CullMode=D3D11_CULL_NONE;raster.FillMode=D3D11_FILL_SOLID;raster.DepthClipEnable=TRUE;
        check(dev->CreateRasterizerState(&raster,&normal));
        raster.DepthBias=80;raster.SlopeScaledDepthBias=1.35f;raster.DepthBiasClamp=.002f;
        check(dev->CreateRasterizerState(&raster,&bias));
        D3D11_DEPTH_STENCIL_DESC depthState{};depthState.DepthEnable=1;depthState.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;depthState.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL;
        check(dev->CreateDepthStencilState(&depthState,&dwrite));depthState.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;
        check(dev->CreateDepthStencilState(&depthState,&dread));
        D3D11_SAMPLER_DESC s{};s.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        s.MaxLOD=D3D11_FLOAT32_MAX;s.ComparisonFunc=D3D11_COMPARISON_NEVER;s.MaxAnisotropy=1;
        check(dev->CreateSamplerState(&s,&clamp));s.Filter=D3D11_FILTER_MIN_MAG_MIP_POINT;
        check(dev->CreateSamplerState(&s,&nearest));s.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;s.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;
        check(dev->CreateSamplerState(&s,&compare));
        s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;s.Filter=D3D11_FILTER_ANISOTROPIC;s.MaxAnisotropy=8;
        check(dev->CreateSamplerState(&s,&wrap));
        D3D11_BLEND_DESC bs{};auto& a=bs.RenderTarget[0];a.BlendEnable=TRUE;a.SrcBlend=D3D11_BLEND_SRC_ALPHA;a.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;a.BlendOp=D3D11_BLEND_OP_ADD;
        a.SrcBlendAlpha=D3D11_BLEND_ONE;a.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;a.BlendOpAlpha=D3D11_BLEND_OP_ADD;a.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
        check(dev->CreateBlendState(&bs,&blend));
    }
    void resources(UINT start,std::initializer_list<ID3D11ShaderResourceView*> list){
        ctx->PSSetShaderResources(start,(UINT)list.size(),list.begin());
    }
    void rect(float x,float y,float a,float b,uint32_t rgb,float opacity=1,float radius=0);
    void label(float x,float y,const std::wstring& s,IDWriteTextFormat* fmt,uint32_t rgb=0xffffff);
    void drawUI(const View&,const Overlay&);
    void frameData(XMMATRIX vp,float width,float height){
        XMStoreFloat4x4(&f.vp,vp);XMStoreFloat4x4(&f.invVP,XMMatrixInverse(nullptr,vp));
        f.pixel={1/width,1/height};
        upload(cb.Get(),&f,sizeof f);
        D3D11_VIEWPORT v{0,0,width,height,0,1};
        ctx->RSSetViewports(1,&v);
    }
    void full(PS& shader){
        ctx->IASetInputLayout(nullptr);ctx->VSSetShader(screen.Get(),nullptr,0);
        ctx->PSSetShader(shader.Get(),nullptr,0);ctx->Draw(3,0);
    }
    void objects(bool waterOnly=false,bool shadowPass=false,bool grainOnly=false){
        ctx->IASetInputLayout(layout.Get());ctx->VSSetShader(vs.Get(),nullptr,0);
        ctx->PSSetShader(shadowPass?nullptr:waterOnly?water.Get():ps.Get(),nullptr,0);
        if(!grainOnly)for(auto b:batches){
            // Slot 1 is the ocean surface, drawn after the opaque color and depth copies.
            if((b.slot==1)!=waterOnly)continue;
            if(f.hall&&rayFrame&&shadowPass&&b.slot!=architectureSlot)continue;
            auto& m=meshes[b.slot];if(!m.n)continue;
            ID3D11Buffer* a[]={m.vb.Get(),instances.Get()};
            UINT stride[]={sizeof(Vertex),sizeof(Instance)},offset[]={0,0};
            ctx->IASetVertexBuffers(0,2,a,stride,offset);
            ctx->IASetIndexBuffer(m.ib.Get(),DXGI_FORMAT_R32_UINT,0);
            // The raster fallback has to transform every instance, even
            // those behind the camera. Bound the heaviest canopy batches.
            UINT copies=b.n;
            if(f.hall>1.5f&&m.n>100000&&b.n>24)copies=std::min(b.n,static_cast<UINT>(std::max(2u,6500000u/m.n)));
            ctx->DrawIndexedInstanced(m.n,copies,0,0,b.start);
        }
        if(!waterOnly&&grains->count()&&(!rayFrame||!enableRays)){
            ID3D11ShaderResourceView* data=grains->data();
            ctx->VSSetShaderResources(20,1,&data);
            ctx->VSSetShader(grainVertex.Get(),nullptr,0);
            ctx->PSSetShader(shadowPass?nullptr:grainPixel.Get(),nullptr,0);
            ctx->IASetInputLayout(nullptr);
            ctx->DrawInstanced(6,grains->count(),0,0);
            data=nullptr;ctx->VSSetShaderResources(20,1,&data);
        }
    }
public:
    D3D(HWND wnd,int width,int height) {
        DXGI_SWAP_CHAIN_DESC sc{};sc.BufferCount=2;sc.BufferDesc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
        sc.BufferDesc.Width=width;sc.BufferDesc.Height=height;
        sc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sc.SampleDesc.Count=1;sc.OutputWindow=wnd;
        sc.Windowed=TRUE;sc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        D3D_FEATURE_LEVEL want=D3D_FEATURE_LEVEL_11_0;
        check(D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,&want,1,D3D11_SDK_VERSION,&sc,&swap,&dev,nullptr,&ctx),"Direct3D 11 hardware");
        Ptr<IDXGIFactory> dx;swap->GetParent(IID_PPV_ARGS(&dx));dx->MakeWindowAssociation(wnd,DXGI_MWA_NO_ALT_ENTER);
        check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
        check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,two.GetAddressOf()));
        check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),(IUnknown**)write.GetAddressOf()));
        auto font=[&](IDWriteTextFormat** out,const wchar_t* face,float size,DWRITE_FONT_WEIGHT wt){
            check(write->CreateTextFormat(face,nullptr,wt,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"en-us",out));
        };
        font(&text,L"Segoe UI",15,DWRITE_FONT_WEIGHT_SEMI_BOLD);font(&title,L"Segoe UI",22,DWRITE_FONT_WEIGHT_BOLD);
        font(&small,L"Segoe UI",13,DWRITE_FONT_WEIGHT_NORMAL);font(&mono,L"Consolas",14,DWRITE_FONT_WEIGHT_NORMAL);
        program();
        rays=std::make_unique<Trace>(dev.Get(),ctx.Get());
        shadow=target(4096,4096,true);coast=target(512,512,false,true);
        int n=0;
        for(auto tag:{L"sand_03",L"rock_08",L"sandstone_cracks",L"wood_table_001",L"tree_bark_03"}){
            for(auto suffix:{L"_Diffuse.jpg",L"_nor_gl.jpg"})materials[n++]=photo(std::wstring(L"assets/")+tag+suffix);
        }
        resize(width,height);
    }
    void resize(int width,int height)override{
        if(w==width&&h==height)return;
        ctx->ClearState();ui.Reset();brush.Reset();back={};recordBuffer.Reset();
        w=width;h=height;
        rays->resize(w,h);
        check(swap->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0),"Resize");
        check(swap->GetBuffer(0,IID_PPV_ARGS(&back.tex)));check(dev->CreateRenderTargetView(back.tex.Get(),nullptr,&back.rtv));
        depth=target(w,h,true);scene=target(w,h);mirror=target(w/2,h/2);mirrorZ=target(w/2,h/2,true);
        finalZ=target(w,h,true);finalImg=target(w,h);bloom=target(w/4,h/4);
        Ptr<IDXGISurface> surface;check(back.tex.As(&surface));
        auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
        check(two->CreateDxgiSurfaceRenderTarget(surface.Get(),&props,&ui),"HUD surface");
        check(ui->CreateSolidColorBrush(D2D1::ColorF(1,1,1),&brush));ui->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    }
    void load(const std::vector<Mesh>& data,int gallerySlot)override{
        auto ivy=photo(L"palace/arc_sponza_thorn_mask.png");
        auto planter=photo(L"palace/arc_vase_plant_mask.png");
        auto chain=photo(L"palace/arc_chain_texture_mask.png");
        grains->setCourt(dev.Get(),data.at(gallerySlot),ivy.srv.Get(),planter.srv.Get(),chain.srv.Get());
        rays->load(data);shadowReady=false;
        meshes.clear();meshes.resize(data.size());
        for(size_t i=0;i<data.size();i++){
            auto& in=data[i];if(in.indices.empty())continue;
            auto& out=meshes[i];out.n=UINT(in.indices.size());
            if(in.deformable){
                out.vb=buffer<Vertex>(UINT(in.vertices.size()),D3D11_BIND_VERTEX_BUFFER);
                upload(out.vb.Get(),in.vertices.data(),sizeof(Vertex)*in.vertices.size());
            }else out.vb=buffer(UINT(in.vertices.size()),D3D11_BIND_VERTEX_BUFFER,in.vertices.data());
            out.ib=buffer(out.n,D3D11_BIND_INDEX_BUFFER,in.indices.data());
        }
    }
    void present(bool vsync)override{check(swap->Present(vsync?1:0,0),"Present");}
    void grainReset()override{grains->reset();++grainVersion;}
    std::string rayState()const override{
        return !rays->available()?"Unavailable "+rays->error():!enableRays?"Off":rayFrame?"OptiX":"Ready";
    }
    void toggleTracing()override{enableRays=!enableRays;}
    int grainCount()const override{return grains->count();}
#ifdef SHOAL_QA
    // Deliberate blocking readback for the particle conservation test only.
    std::vector<Q> sampleGrainCenters()override{
        const int n=grains->count();
        if(!n)return {};
        Ptr<ID3D11Resource> src;
        grains->data()->GetResource(&src);
        D3D11_BUFFER_DESC b{};b.ByteWidth=Grains::capacity*sizeof(Q);
        b.Usage=D3D11_USAGE_STAGING;b.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        Buffer copy;
        if(FAILED(dev->CreateBuffer(&b,nullptr,&copy)))throw std::runtime_error("Grain snapshot buffer");
        ctx->CopyResource(copy.Get(),src.Get());
        D3D11_MAPPED_SUBRESOURCE data{};
        std::vector<Q> result(n);
        if(FAILED(ctx->Map(copy.Get(),0,D3D11_MAP_READ,0,&data)))throw std::runtime_error("Read grain positions");
        memcpy(result.data(),data.pData,n*sizeof(Q));ctx->Unmap(copy.Get(),0);
        return result;
    }
#endif
    void grainStep(const void* surface,bool pour,V source,int mode,unsigned waterFrom,int steps,const StoneCatchment* rock,V direction)override{
        if(pour||grains->count()||(rock&&rock->emit)){
            ctx->UpdateSubresource(coast.tex.Get(),0,nullptr,surface,512*16,0);
            ++grainVersion;
            grains->tick(std::clamp(steps,1,2)/120.f,pour,source,coast.srv.Get(),mode,waterFrom,rock,direction);
        }
    }
    void render(const View&,const Overlay&,const std::vector<Draw>&,const std::vector<Particle>&,const void*)override;
    void save(const wchar_t* file)override;
    Ptr<ID3D11Texture2D> recordBuffer;
    void raw(FILE* file) override{
        if(!recordBuffer){
            D3D11_TEXTURE2D_DESC desc;back.tex->GetDesc(&desc);
            desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;
            check(dev->CreateTexture2D(&desc,nullptr,&recordBuffer));
        }
        ctx->CopyResource(recordBuffer.Get(),back.tex.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        check(ctx->Map(recordBuffer.Get(),0,D3D11_MAP_READ,0,&mapped));
        for(int y=0;y<h;y++)if(fwrite((BYTE*)mapped.pData+y*mapped.RowPitch,4,w,file)!=size_t(w))throw std::runtime_error("Frame write failed");
        ctx->Unmap(recordBuffer.Get(),0);
    }
    void drain() override{
        Ptr<ID3D11Query> q;
        D3D11_QUERY_DESC info{D3D11_QUERY_EVENT,0};
        check(dev->CreateQuery(&info,&q));
        ctx->End(q.Get());ctx->Flush();
        HRESULT result;
        while((result=ctx->GetData(q.Get(),nullptr,0,0))==S_FALSE)Sleep(0);
        check(result,"GPU completion");
    }
};


void D3D::render(const View& view,const Overlay& overlay,const std::vector<Draw>& draws,const std::vector<Particle>& pts,const void* surface){
    if(view.fabric&&oldDrape!=view.fabricVersion){
        upload(meshes.at(view.fabricSlot).vb.Get(),view.fabric->data(),view.fabric->size()*sizeof(Vertex));
        oldDrape=view.fabricVersion;
    }
    if(draws.size()>45056)throw std::runtime_error("Draw capacity exceeded");
    auto rasterInstances=[&](bool justStructure){
        inst.clear();batches.clear();
        if(justStructure){
            if(draws.empty())return;
            const auto& d=draws[0];
            batches.push_back({UINT(d.mesh),0,1});
            inst.push_back({d.world,{d.tint.x,d.tint.y,d.tint.z,d.param}});
        }else{
            sorted=draws;
            std::sort(sorted.begin(),sorted.end(),[](auto& a,auto& b){return a.mesh<b.mesh;});
            for(auto& d:sorted){
                if(batches.empty()||batches.back().slot!=d.mesh)batches.push_back({UINT(d.mesh),UINT(inst.size()),0});
                batches.back().n++;
                inst.push_back({d.world,{d.tint.x,d.tint.y,d.tint.z,d.param}});
            }
        }
        upload(instances.Get(),inst.data(),inst.size()*sizeof(Instance));
    };
    if(!view.hall)ctx->UpdateSubresource(coast.tex.Get(),0,nullptr,surface,512*16,0);
    ctx->VSSetConstantBuffers(0,1,cb.GetAddressOf());ctx->PSSetConstantBuffers(0,1,cb.GetAddressOf());
    ID3D11SamplerState* ss[]={clamp.Get(),nearest.Get(),wrap.Get(),compare.Get()};
    ctx->VSSetSamplers(0,4,ss);ctx->PSSetSamplers(0,4,ss);
    ctx->VSSetShaderResources(0,1,coast.srv.GetAddressOf());
    resources(0,{coast.srv.Get(),nullptr,nullptr,nullptr,nullptr});
    for(int i=0;i<10;i++)resources(5+i,{materials[i].srv.Get()});
    f={};f.eye=view.eye;f.time=view.time;f.hall=view.forest?2.f:float(view.hall);f.sunDir=norm(view.sunDir);f.sim=view.simTime;
    f.underwater=view.underwater?1.f:0.f;
    float day=view.day;f.day=day;f.exposure=view.exposure;
    f.sunLight=V{4.5f,3.55f,2.4f}*day+V{4.25f,1.52f,.54f}*(1-day);
    f.skyLight=V{.52f,.68f,.94f}*day+V{.39f,.39f,.52f}*(1-day);
    f.sunLight=mul(f.sunLight,view.solarGain);
    f.skyLight=mul(f.skyLight,view.skyGain);
    f.fire=view.fire;f.burning=view.hall?-view.dust:view.burning;
    f.optics={view.heat,view.bloom,view.suite?1.f:0.f,view.fade};
    f.surfaceOptics={view.lensWet,view.swell,view.tide,view.waterline};
    f.islandShape={float(view.strand),strand::grade(view.strand),view.strand==1?38.f:view.strand==5?35.f:27.f,0.f};

    V front=view.forward;f.right=norm(cross({0,1,0},front));f.up=cross(front,f.right);
    auto persp=XMMatrixPerspectiveFovLH(XMConvertToRadians(view.fov),float(w)/float(h),.045f,450);
    XMMATRIX main=XMMatrixLookToLH(XMLoadFloat3(&f.eye),XMLoadFloat3(&front),XMVectorSet(0,1,0,0))*persp;
    V center=view.hall?V{0,3,0}:V{0,1,-1};
    V lightPos=center+f.sunDir*68;
    float extent=view.hall?84.f:52.f;
    XMMATRIX light=XMMatrixLookAtLH(XMLoadFloat3(&lightPos),XMLoadFloat3(&center),XMVectorSet(0,1,0,0))*XMMatrixOrthographicLH(extent,extent,1,150);
    XMStoreFloat4x4(&f.lightVP,light);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->OMSetDepthStencilState(dwrite.Get(),0);
    ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
    auto rt=enableRays?rays->render(view,draws,surface,grains->data(),grains->count(),grainVersion):nullptr;
    rayFrame=rt!=nullptr;
    resources(18,{rt});
    // The shafts need only the static envelope. Object shadows in the atrium are traced.
    if(!draws.empty()&&draws[0].mesh!=architectureSlot){
        shadowReady=false;architectureSlot=draws[0].mesh;
    }
    if(!view.hall||view.forest||draws.empty()||oldScale!=draws[0].world._11)shadowReady=false;
    if(!draws.empty())oldScale=draws[0].world._11;
    if(!rayFrame||(view.hall&&!view.forest&&(!shadowReady||len(oldSun-f.sunDir)>1.e-5f))){
        rasterInstances(rayFrame);
        if(!rayFrame){
            int focused=0;
            for(auto& d:draws)if(d.param>0&&focused<8)
                f.crystal[focused++]={d.world._41,d.world._42,d.world._43,d.param};
        }
        ctx->RSSetState(bias.Get());
        f.shadow=1;frameData(light,4096,4096);
        ctx->ClearDepthStencilView(shadow.dsv.Get(),D3D11_CLEAR_DEPTH,1,0);
        ctx->OMSetRenderTargets(0,nullptr,shadow.dsv.Get());
        objects(false,true);
        ctx->OMSetRenderTargets(0,nullptr,nullptr);f.shadow=0;
        oldSun=f.sunDir;shadowReady=view.hall&&rayFrame;
    }
    resources(4,{shadow.srv.Get()});
    ctx->RSSetState(normal.Get());
    auto solid=[&](Texture& c,Texture& d){
        ctx->OMSetRenderTargets(1,c.rtv.GetAddressOf(),d.dsv.Get());
        ctx->ClearDepthStencilView(d.dsv.Get(),D3D11_CLEAR_DEPTH,1,0);
        objects();full(sky);
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
    };
    if(!view.hall&&!rayFrame){
        f.eye.y=-f.eye.y;f.mirror=1;
        frameData(XMMatrixScaling(1,-1,1)*main,float(w/2),float(h/2));solid(mirror,mirrorZ);
        f.mirror=0;f.eye=view.eye;
    }
    frameData(main,float(w),float(h));
    if(rayFrame){
        ctx->OMSetRenderTargets(1,finalImg.rtv.GetAddressOf(),finalZ.dsv.Get());
        ctx->ClearDepthStencilView(finalZ.dsv.Get(),D3D11_CLEAR_DEPTH,1,0);
        full(tracePS);

    }else{
        solid(scene,depth);
        ctx->CopyResource(finalImg.tex.Get(),scene.tex.Get());ctx->CopyResource(finalZ.tex.Get(),depth.tex.Get());
        ctx->OMSetRenderTargets(1,finalImg.rtv.GetAddressOf(),finalZ.dsv.Get());
    }
    if(!view.hall&&!rayFrame){
        resources(1,{mirror.srv.Get(),scene.srv.Get(),depth.srv.Get()});objects(true);
    }
    if(!pts.empty()){
        UINT count=UINT(std::min<size_t>(16384,pts.size()));
        upload(particles.Get(),pts.data(),sizeof(Particle)*count);
        ctx->OMSetDepthStencilState(dread.Get(),0);
        ctx->OMSetBlendState(blend.Get(),nullptr,0xffffffff);
        ctx->IASetInputLayout(points.Get());
        ctx->VSSetShader(puffs.Get(),nullptr,0);ctx->PSSetShader(puff.Get(),nullptr,0);
        UINT stride=sizeof(Particle),offset=0;
        ctx->IASetVertexBuffers(0,1,particles.GetAddressOf(),&stride,&offset);
        ctx->DrawInstanced(6,count,0,0);
        ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
    }
    ctx->OMSetRenderTargets(1,bloom.rtv.GetAddressOf(),nullptr);
    resources(15,{finalImg.srv.Get(),nullptr,finalZ.srv.Get()});
    D3D11_VIEWPORT b{0,0,float(w/4),float(h/4),0,1};ctx->RSSetViewports(1,&b);full(bloomPS);
    b.Width=float(w);b.Height=float(h);
    ctx->RSSetViewports(1,&b);ctx->OMSetRenderTargets(1,back.rtv.GetAddressOf(),nullptr);
    resources(16,{bloom.srv.Get()});full(grade);
    ctx->OMSetRenderTargets(0,nullptr,nullptr);
    resources(0,{nullptr,nullptr,nullptr,nullptr,nullptr});resources(15,{nullptr,nullptr,nullptr,nullptr});
    ID3D11ShaderResourceView* empty=nullptr;ctx->VSSetShaderResources(0,1,&empty);
    if(overlay.shown||overlay.help||overlay.photoStep||overlay.inputFrame||overlay.goal>=0)drawUI(view,overlay);
}
void D3D::save(const wchar_t* file){
    D3D11_TEXTURE2D_DESC desc;back.tex->GetDesc(&desc);
    desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;
    Ptr<ID3D11Texture2D> staging;check(dev->CreateTexture2D(&desc,nullptr,&staging));
    ctx->CopyResource(staging.Get(),back.tex.Get());
    Ptr<IWICStream> stream;check(wic->CreateStream(&stream));check(stream->InitializeFromFilename(file,GENERIC_WRITE),"Capture path");
    Ptr<IWICBitmapEncoder> enc;check(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&enc));
    check(enc->Initialize(stream.Get(),WICBitmapEncoderNoCache));
    Ptr<IWICBitmapFrameEncode> frame;check(enc->CreateNewFrame(&frame,nullptr));check(frame->Initialize(nullptr));
    check(frame->SetSize(w,h));auto format=GUID_WICPixelFormat32bppBGRA;
    check(frame->SetPixelFormat(&format));
    D3D11_MAPPED_SUBRESOURCE map{};check(ctx->Map(staging.Get(),0,D3D11_MAP_READ,0,&map));
    check(frame->WritePixels(h,map.RowPitch,h*map.RowPitch,(BYTE*)map.pData));
    ctx->Unmap(staging.Get(),0);check(frame->Commit());check(enc->Commit());
}
void D3D::rect(float x,float y,float a,float b,uint32_t rgb,float opacity,float radius){
    brush->SetColor(D2D1::ColorF(rgb,opacity));
    ui->FillRoundedRectangle(D2D1::RoundedRect({x,y,x+a,y+b},radius,radius),brush.Get());
}
void D3D::label(float x,float y,const std::wstring& s,IDWriteTextFormat* fmt,uint32_t rgb){
    brush->SetColor(D2D1::ColorF(rgb));
    ui->DrawText(s.c_str(),UINT(s.size()),fmt,{x,y,x+900,y+70},brush.Get());
}
void D3D::drawUI(const View& v,const Overlay& o){
    using std::to_wstring;
    constexpr uint32_t ink=0x0b191e,accent=0x98f1d8,white=0xf5f8f6,sub=0xc6d4d7;
    float scale=std::clamp(std::min(w/1370.f,h/780.f),.76f,2.2f);
    float W=w/scale,H=h/scale;
    ui->BeginDraw();ui->SetTransform(D2D1::Matrix3x2F::Scale(scale,scale));
    if(o.photoStep>0){
        float x=W*.5f-186,y=H-78;
        rect(x,y,372,51,ink,.879f,11);
        label(x+20,y+11,L"4K    /    "+to_wstring(o.photoStep)+L" of 64 samples",mono.Get(),white);
        label(x+261,y+11,L"Esc  Cancel",mono.Get(),sub);
        rect(x+19,y+37,333,2,white,.18f);
        rect(x+19,y+37,333.f*o.photoStep/64.f,2,accent,1);
        check(ui->EndDraw(),"Photo indicator");return;
    }
    if(o.inputFrame||o.goal>=0){
        float x=.5f*W-236,y=H-140;
        rect(x,y,472,111,ink,.945f,14);
        label(x+20,y+14,L"0"+to_wstring(o.replay)+L"    /    "+o.scenario,mono.Get(),accent);
        label(x+353,y+14,L"Esc  Cancel",mono.Get(),sub);
        if(o.inputFrame){
            bool valid=_wtoi(o.digits.c_str())<o.totalFrames;
            label(x+20,y+42,L"Go to frame",text.Get(),white);
            label(x+161,y+42,o.digits+L"_",text.Get(),valid?white:0xffa288);
            label(x+285,y+45,L"0 – "+to_wstring(o.totalFrames-1),mono.Get(),valid?sub:0xffa288);
            label(x+20,y+78,valid?L"Type a number and press Enter":L"Frame outside this film. Use Backspace to edit.",small.Get(),sub);
        }else{
            float ratio=std::clamp((2.f*(o.frame+1)-o.origin)/std::max(1,2*(o.goal+1)-o.origin),0.f,1.f);
            label(x+20,y+41,L"Simulating   "+to_wstring(o.frame)+L"   /   "+to_wstring(o.goal),text.Get(),white);
            rect(x+20,y+82,432,3,white,.18f);
            rect(x+20,y+82,432*ratio,3,accent,1);
        }
        check(ui->EndDraw(),"Frame jump");return;
    }
    if(o.shown&&o.replay&&!o.help){
        const bool show=o.stats||o.paused||o.slow||!o.note.empty();
        if(show){
            float left=28,top=H-93;
            float fraction=(o.frame+1)/float(std::max(1,o.totalFrames));
            rect(left,top,451,68,ink,.851f,10);
            label(left+17,top+9,L"0"+to_wstring(o.replay),mono.Get(),accent);
            label(left+56,top+7,o.note.empty()?o.scenario:o.note,text.Get(),white);
            wchar_t time[96];int s=o.frame/60,all=o.totalFrames/60;
            swprintf_s(time,L"%02d:%02d / %02d:%02d",s/60,s%60,all/60,all%60);
            label(left+304,top+10,time,mono.Get(),sub);
            std::wstring hint=o.paused?L"Frame "+to_wstring(o.frame)+L"     .  Step      Ctrl G  Go to      Space  Play":o.slow?L"0.20x speed         T   Resume normal speed":
                o.replay==1?L"PgUp / PgDn   Chapter        Esc   Take control":L"Space   Pause        Esc   Take control";
            label(left+17,top+31,hint,small.Get(),sub);
            rect(left+17,top+56,416,2,white,.186f);
            rect(left+17,top+56,std::max(1.f,416*fraction),2,accent,1);
        }
        if(o.stats){
            float x=W-256,y=25;
            rect(x,y,231,211,ink,.873f,12);
            label(x+17,y+14,rayFrame?L"OptiX   /   "+to_wstring(h)+L"p":L"Raster   /   "+to_wstring(h)+L"p",mono.Get(),accent);
            rect(x+17,y+42,198,1,white,.244f);
            auto row=[&](int i,const wchar_t* name,std::wstring value){
                label(x+17,y+54+21*i,name,mono.Get(),sub);
                label(x+133,y+54+21*i,value,mono.Get(),white);
            };
            row(0,L"Render",to_wstring(o.fps)+L" FPS");
            row(1,L"Film frame",to_wstring(o.frame));
            row(2,L"Bodies",to_wstring(o.bodies));row(3,L"Awake",to_wstring(o.awake));
            wchar_t ms[48];swprintf_s(ms,L"%.2f ms",o.stepMS);row(4,L"CPU physics",ms);
            if(grains->count())row(5,L"Particles",to_wstring(grains->count()));
            else if(o.replay==1&&o.frame>=7344&&o.frame<8652)row(5,L"On the peg",to_wstring(o.rings));
            else if(o.replay==1&&o.frame>=13131&&o.frame<15559)row(5,L"In the pail",to_wstring(o.marbles));
            else if(o.replay==1&&o.frame>=15559&&o.frame<17125)row(5,L"In position",to_wstring(o.tower));
            else if(o.replay==7)row(5,L"Rebounds",to_wstring(o.skips));
            else if(o.replay==1&&o.breaks)row(5,L"Fragments",to_wstring(o.breaks));
            else row(5,L"Fixed step",L"1/120 s");
            row(6,L"Lighting",v.quality>=2?L"Fine":L"Live");
        }
    }
    if(o.shown&&!o.replay&&!o.help){
        rect(24,22,263,44,ink,.82f,12);
        for(int i=0;i<3;i++){
            brush->SetColor(D2D1::ColorF(accent));
            float y=40.f+i*4;ui->DrawLine({40,y},{45,y-2},brush.Get(),1.7f);
            ui->DrawLine({45,y-2},{51,y+1},brush.Get(),1.7f);
            ui->DrawLine({51,y+1},{57,y-1},brush.Get(),1.7f);
        }
        label(68,33,L"S H O A L",text.Get());rect(149,35,1,18,0xffffff,.29f);
        label(164,34,v.forest?L"03   Forest":v.suite?L"04   Interior":v.hall?L"02   Courtyard":L"01   Shoreline",text.Get(),accent);
        rect(W-235,22,211,44,ink,.82f,12);
        label(W-221,36,o.fps?to_wstring(o.fps)+L" FPS":L"– FPS",mono.Get(),white);
        label(W-139,36,to_wstring(o.bodies)+L" BODIES",mono.Get(),sub);
        float x=W*.5f,y=H*.5f;
        brush->SetColor(D2D1::ColorF(ink,.55f));ui->DrawEllipse({{x,y},4,4},brush.Get(),2);
        brush->SetColor(D2D1::ColorF(o.hold?accent:white));ui->DrawEllipse({{x,y},3.5f,3.5f},brush.Get(),1.45f);
        rect(24,H-91,264,67,ink,.85f,12);
        label(41,H-81,toolName(o.object),text.Get());
        wchar_t speed[32];swprintf_s(speed,L"%.2f m/s",o.power);
        label(195,H-79,speed,mono.Get(),accent);
        label(41,H-54,o.hold?L"Release to drop    •    Click to fling":L"1 – 9   Object     /     Shift + 1 – 9   More",small.Get(),sub);
        if(grains->count()){
            rect(24,75,154,32,ink,.8f,9);label(41,82,to_wstring(grains->count())+L" grains",mono.Get(),white);
        }
        if((o.stats||o.stress)&&!o.help){
            float left=W-235;
            rect(left,74,211,o.stress?154.f:(v.hall?221.f:158.f),ink,.86f,12);
            float row=87;
            auto metric=[&](const std::wstring& name,const std::wstring& value){
                label(left+14,row,name,mono.Get(),sub);label(left+127,row,value,mono.Get(),accent);row+=22;
            };
            metric(L"Lighting",rayFrame?L"OptiX":L"Raster");
            metric(L"Resolution",to_wstring(h)+L"p");
            metric(L"Awake",to_wstring(o.awake));
            wchar_t m[48];swprintf_s(m,L"%.2f ms",o.stepMS);metric(L"CPU physics",m);
            metric(L"Fixed step",L"1/120 s");
            if(o.stress)metric(L"Stress reset",L"R");
            else if(v.hall){
                metric(L"Pail marbles",to_wstring(o.marbles));
                metric(L"Rings on peg",to_wstring(o.rings));
                metric(L"In position",to_wstring(o.tower));
                metric(L"Shards",to_wstring(o.breaks));
            } else metric(L"Stone skips",to_wstring(o.skips));
        }
        std::wstring state=o.paused?L"PAUSED":o.slow?L"0.20×  SLOW MOTION":o.note;
        if(!state.empty()){
            float width=std::max(90.f,float(state.length())*8+32);
            rect((W-width)/2,26,width,36,ink,.86f,10);label((W-width)/2+16,36,state,mono.Get(),accent);
        }
        if(!o.started&&!o.help) {
            rect(W*.5f-231,H-76,462,48,ink,.83f,12);
            label(W*.5f-210,H-62,L"Click to explore   •   Home   Chapters   •   F1   All controls",text.Get(),white);
        }
        rect(W-258,H-65,234,41,ink,.83f,10);
        label(W-241,H-54,L"Tab    Switch scene     /     F1    Help",small.Get(),white);
    }
    if(o.help&&o.catalog){
        float x=W*.5f-534,y=H*.5f-315;
        rect(0,0,W,H,0x051016,.473f);
        rect(x,y,502,630,ink,.969f,15);
        label(x+26,y+20,L"01    /    MATERIALS AND MOTION",mono.Get(),accent);
        label(x+25,y+47,L"Choose a chapter",title.Get(),white);
        label(x+358,y+54,L"ENTER   PLAY",mono.Get(),accent);
        rect(x+25,y+92,452,1,white,.16f);
        for(int i=0;i<cueCount;++i){
            bool active=o.choice==i;
            float line=y+105+25.f*i;
            if(active)rect(x+15,line-1,472,25,accent,1,5);
            wchar_t index[12],stamp[32];
            swprintf_s(index,L"%02d",i+1);
            int k=cueFrames[i];
            swprintf_s(stamp,L"%02d:%02d.%02d",k/3600,(k/60)%60,(k%60)*100/60);
            label(x+27,line+4,index,mono.Get(),active?ink:accent);
            label(x+76,line+1,cueLabels[i],text.Get(),active?ink:white);
            label(x+395,line+4,stamp,mono.Get(),active?ink:sub);
        }
        rect(x+25,y+568,452,1,white,.16f);
        label(x+26,y+584,L"Up / down or wheel    Select     •     Enter    Play",text.Get(),white);
        label(x+26,y+605,L"Home   Close      /      Left arrow   All controls",small.Get(),sub);
        x+=518;
        rect(x,y,550,630,ink,.969f,15);
        label(x+26,y+20,L"LIVE    /    FREE CAMERA",mono.Get(),accent);
        label(x+25,y+47,L"Throw an object",title.Get(),white);
        label(x+26,y+85,L"Select a number. Add Shift for the second column. Click to throw.",text.Get(),sub);
        rect(x+25,y+119,500,1,white,.16f);
        label(x+26,y+135,L"KEY",mono.Get(),accent);
        label(x+105,y+135,L"NUMBER",mono.Get(),accent);
        label(x+309,y+135,L"SHIFT + NUMBER",mono.Get(),accent);
        for(int i=0;i<TypeCount;++i){
            float line=y+167+27.f*i;
            label(x+28,line+2,to_wstring(i+1),mono.Get(),accent);
            label(x+105,line,basicTools[i],text.Get(),white);
            label(x+309,line,shoal::materials[i].name,text.Get(),white);
        }
        rect(x+25,y+419,500,1,white,.16f);
        label(x+26,y+439,L"BEACH    /    EXPERIMENTS",mono.Get(),accent);
        auto action=[&](int i,const wchar_t* key,const wchar_t* detail){
            label(x+27,y+470+26*i,key,mono.Get(),accent);
            label(x+150,y+467+26*i,detail,text.Get(),white);
        };
        action(0,L"0  /  Shift 0",L"Toss a fibre ball or place a basalt rock");
        action(1,L"P",L"Pour sand over the rock");
        action(2,L"Shift Z",L"Hold to lift a sand clump");
        action(3,L"Wheel",L"Bring it closer or move it away");
        action(4,L"Release Z",L"Drop the clump, or click while holding to throw");
        label(x+26,y+604,L"Ctrl + 1–8    Other showcases      /      Backspace   Restart film",small.Get(),sub);
    }
    if(o.help&&!o.catalog) {
        float x=W*.5f-551,y=H*.5f-254;
        rect(x,y,476,508,ink,.96f,17);
        label(x+26,y+19,L"Field controls",title.Get());label(x+357,y+27,L"F1   CLOSE",mono.Get(),accent);
        rect(x+25,y+65,426,1,0xffffff,.15f);
        float base=y+80;
        auto pair=[&](const wchar_t* keys,const wchar_t* help){
            label(x+27,base+1,keys,mono.Get(),accent);label(x+184,base,help,text.Get(),white);base+=26;};
        pair(L"W A S D   Shift",L"Move and sprint");
        pair(L"Mouse    Esc",L"Look around and release mouse");
        pair(L"Left click",L"Throw or fling held object");
        pair(L"Right drag",L"Pick up a body and move it");
        pair(L"Wheel    1–9",L"Power or hold distance, object type");
        pair(L"B    R",L"Launch a burst or reset scene");
        pair(L"Space    T",L"Pause or slow down time");
        pair(L"G   Q / E",L"Toggle flight, descend or climb");
        pair(L"Z / X    P",L"Dig, build or pour sand");
        pair(L"C    F",L"Chop camp palm or toggle fire");
        pair(L"L    M",L"Cycle light or mute audio");
        pair(L"H    F11",L"Hide display or switch fullscreen");
        pair(L"Tab    V",L"Change scene or cycle viewpoints");
        pair(L"F12   Shift F12",L"Screenshot or 4K still");
        label(x+26,y+459,L"Home    Chapter list and extra objects",text.Get(),accent);
        label(x+26,y+481,rayFrame?L"OptiX ray tracing active   /   Alt + F4 to quit":L"Raster shading   /   Alt + F4 to quit",small.Get(),sub);
        x+=490;
        rect(x,y,280,508,ink,.96f,17);
        label(x+22,y+19,L"Live tests",title.Get());
        rect(x+22,y+65,235,1,0xffffff,.15f);
        const wchar_t* tests[]={L"Follow a skipping stone",L"Drag rock through sand",L"Cut down the palm",L"Pour GPU grains",L"Lift a ring off the peg",L"Collapse the tower",L"Spill the pail",L"Glass and reflections",L"35,000-body stress test"};
        for(int i=0;i<9;i++){
            float line=y+85+36*i;
            label(x+22,line+2,L"F"+to_wstring(i+2),mono.Get(),accent);
            label(x+70,line,tests[i],text.Get());
        }
        label(x+22,y+394,L"N   Shutter motion blur",small.Get(),sub);
        label(x+22,y+417,L"O   Toggle OptiX ray tracing",small.Get(),sub);
        label(x+22,y+440,L"Shift C   Release the seaward palm",small.Get(),sub);
        label(x+22,y+464,L"Y   Throw a fragile glass ring indoors",small.Get(),accent);
        x+=294;
        rect(x,y,318,508,ink,.96f,17);
        label(x+22,y+19,L"Showcase",title.Get());
        rect(x+22,y+65,273,1,0xffffff,.15f);
        const wchar_t* entries[]={L"Materials and motion",L"Architecture",L"Sand and water",L"Ragdoll cascade",
            L"A day at low tide",L"Shoreline study",L"Skipping stones",L"Palms and fire"};
        for(int i=0;i<8;i++){
            float line=y+85+30*i;
            label(x+22,line+2,L"Ctrl "+to_wstring(i+1),mono.Get(),accent);
            label(x+93,line,entries[i],text.Get());
        }
        rect(x+22,y+331,273,1,0xffffff,.15f);
        label(x+22,y+346,L"PgUp / PgDn   Jump within film 1",small.Get(),sub);
        label(x+22,y+367,L"Space   Pause     .   Next frame",small.Get(),sub);
        label(x+22,y+388,L"Ctrl G   Go to frame     Esc   Exit film",small.Get(),sub);
        label(x+22,y+418,L"K   Fine lighting     J   Headlamp",small.Get(),sub);
        label(x+22,y+440,L"U   Open beach     Y   Wave surge",small.Get(),sub);
        label(x+22,y+464,L"I   Statistics     H   Clean view",small.Get(),accent);
    }
    check(ui->EndDraw(),"HUD paint");
}
Render* createRenderer(HWND wnd,int w,int h){return new D3D(wnd,w,h);}
}
