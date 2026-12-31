#include "rt.h"
#include <wrl/client.h>
#include <cuda_runtime.h>
#include <cuda_d3d11_interop.h>
#include <optix.h>
#include <optix_function_table_definition.h>
#include <optix_stubs.h>
#include <optix_stack_size.h>
#include "rt_shared.h"
#include <array>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <cstddef>
#include <cstring>
#include <wincodec.h>
#include <map>
#include <atomic>
#include <future>
#include <memory>
#include <chrono>

#if defined(SHOAL_QA)
static void stage(const char* name){
    static auto last=std::chrono::steady_clock::now();
    auto now=std::chrono::steady_clock::now();
    if(auto path=std::getenv("SHOAL_STAGES"))std::ofstream(path,std::ios::app)<<name<<" "<<std::chrono::duration<double>(now-last).count()<<std::endl;
    last=now;
}
#else
static void stage(const char*){}
#endif

namespace shoal {
namespace {
using Microsoft::WRL::ComPtr;
static_assert(sizeof(Vertex)==sizeof(RayVertex) && offsetof(Vertex,color)==offsetof(RayVertex,color));
float3 xyz(V v){return {v.x,v.y,v.z};}
void gpu(cudaError_t code){
    if(code!=cudaSuccess) throw std::runtime_error(std::string("CUDA: ")+cudaGetErrorString(code));
}
void rt(OptixResult code,const char* extra=""){
    if(code!=OPTIX_SUCCESS){
        const char* text=optixGetErrorName(code);
        throw std::runtime_error(std::string(text?text:"OptiX error")+" "+std::to_string(int(code))+" "+extra);
    }
}
void d3d(HRESULT code){
    if(FAILED(code))throw std::runtime_error("D3D11 interop error "+std::to_string(code));
}
struct GPUBuffer {
    CUdeviceptr ptr=0;
    size_t bytes=0;
    GPUBuffer()=default;
    GPUBuffer(const GPUBuffer&)=delete;
    GPUBuffer& operator=(const GPUBuffer&)=delete;
    GPUBuffer(GPUBuffer&& rhs) noexcept :ptr(std::exchange(rhs.ptr,0)),bytes(std::exchange(rhs.bytes,0)){}
    void clear(){
        if(ptr)cudaFree(reinterpret_cast<void*>(ptr));
        ptr=0;bytes=0;
    }
    ~GPUBuffer(){clear();}
    void reserve(size_t size){
        if(size<=bytes)return;
        clear();
        void* p=nullptr;
        gpu(cudaMalloc(&p,size));
        ptr=reinterpret_cast<CUdeviceptr>(p);bytes=size;
    }
    template<class T> T* data()const{return reinterpret_cast<T*>(ptr);}
    template<class T> void send(const T* src,size_t n,cudaStream_t stream){
        size_t size=sizeof(T)*n;
        reserve(size);
        gpu(cudaMemcpyAsync(data<T>(),src,size,cudaMemcpyHostToDevice,stream));
    }
};
#include "ray_materials.h"
struct Geometry {
    GPUBuffer vb,ib,accel,lastVertices,windBase;
    int softSource=-1;unsigned lastShapeFrame=0;
    OptixTraversableHandle handle=0;
    bool glass=false,cutout=false,dynamic=false;
    float radius=0;
    unsigned nv=0,ni=0;
};
struct alignas(OPTIX_SBT_RECORD_ALIGNMENT) Header {
    unsigned char data[OPTIX_SBT_RECORD_HEADER_SIZE];
};
std::string readPTX(){
    wchar_t file[MAX_PATH*4]{};
    GetModuleFileNameW(nullptr,file,DWORD(std::size(file)));
    std::ifstream input(std::filesystem::path(file).parent_path() / L"rt_device.ptx",std::ios::binary);
    if(!input)throw std::runtime_error("Missing rt_device.ptx beside executable");
    return std::string(std::istreambuf_iterator<char>(input),{});
}
}

struct Trace::Impl {
    ID3D11Device* device=nullptr;
    OptixDeviceContext context=nullptr;
    OptixModule module=nullptr,spheres=nullptr;
    OptixTraversableHandle previousSpheres=0;
    GPUBuffer grainPositions[2],grainBLAS,liquidDensity,traceRadii;
    cudaTextureObject_t reservoirSampler=0;
    cudaArray_t reservoirField=nullptr;
    unsigned currentGrainSet=0;
    uint64_t previousGrainVersion=0;
    ComPtr<ID3D11Resource> grainD3D;
    cudaGraphicsResource* grainCUDA=nullptr;
    bool grainMapped=false;
    OptixPipeline pipeline=nullptr;
    OptixProgramGroup groups[4]{};
    OptixShaderBindingTable sbt{};
    cudaStream_t stream=nullptr;
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> srv;
    cudaGraphicsResource* resource=nullptr;
    std::vector<Geometry> geometry;
    size_t rigidMeshCount=0;
    std::vector<OptixInstance> instances;
    std::vector<RayObject> objects;
    GPUBuffer headers,params,top,work,records,transforms,output,field,flowMap,solar;
    float lastWaterTime=-50;
    GPUBuffer canopy,nearMask,emitters,firewood,progressive,focus;
    std::array<float4,32> activeLamps{};
    V oldForestSun{};
    unsigned lastFabricVersion=0;
    light::SurfacePack palette;
    std::vector<RayObject> previous;
    RayParams last{};
    GPUBuffer normals,guide,filtered,irradiance,primary,motion,hist[2],dnState,dnWork;
    OptixDenoiser dn=nullptr;
    unsigned frame=0;
    int w=0,h=0;
    bool mapped=false,first=true;

    ~Impl(){
        if(stream)cudaStreamSynchronize(stream);
        textureOff();
        if(grainMapped)cudaGraphicsUnmapResources(1,&grainCUDA,stream);
        if(grainCUDA)cudaGraphicsUnregisterResource(grainCUDA);
        if(reservoirSampler)cudaDestroyTextureObject(reservoirSampler);
        if(reservoirField)cudaFreeArray(reservoirField);
        if(dn)optixDenoiserDestroy(dn);
        if(pipeline)optixPipelineDestroy(pipeline);
        for(auto g:groups)if(g)optixProgramGroupDestroy(g);
        if(module)optixModuleDestroy(module);
        if(spheres)optixModuleDestroy(spheres);
        if(context)optixDeviceContextDestroy(context);
        if(stream)cudaStreamDestroy(stream);
    }
    void textureOff(){
        if(mapped)cudaGraphicsUnmapResources(1,&resource,stream);
        mapped=false;
        if(resource)cudaGraphicsUnregisterResource(resource);
        resource=nullptr;
        srv.Reset();texture.Reset();output.clear();
        w=0;h=0;
    }
    void resize(int width,int height){
        if(width==w&&height==h)return;
        gpu(cudaStreamSynchronize(stream));
        textureOff();
        if(width<=0||height<=0)return;
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width=width;desc.Height=height;
        desc.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;
        desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
        desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        d3d(device->CreateTexture2D(&desc,nullptr,&texture));
        d3d(device->CreateShaderResourceView(texture.Get(),nullptr,&srv));
        gpu(cudaGraphicsD3D11RegisterResource(&resource,texture.Get(),cudaGraphicsRegisterFlagsNone));
        gpu(cudaGraphicsResourceSetMapFlags(resource,cudaGraphicsMapFlagsWriteDiscard));
        output.reserve(size_t(width)*height*sizeof(float4));
        w=width;h=height;frame=0;progressive.clear();
        size_t bytes=size_t(width)*height*sizeof(float4);
        for(auto* b:{&normals,&guide,&filtered,&irradiance,&primary,&motion,&hist[0],&hist[1]})b->reserve(bytes);
        OptixDenoiserSizes sizes{};
        rt(optixDenoiserComputeMemoryResources(dn,w,h,&sizes));
        dnState.reserve(sizes.stateSizeInBytes);dnWork.reserve(sizes.withoutOverlapScratchSizeInBytes);
        rt(optixDenoiserSetup(dn,stream,w,h,dnState.ptr,dnState.bytes,dnWork.ptr,dnWork.bytes));
    }
    void denoise(){
        auto img=[&](GPUBuffer& b){
            return OptixImage2D{b.ptr,(unsigned)w,(unsigned)h,(unsigned)(16*w),16,OPTIX_PIXEL_FORMAT_FLOAT4};
        };
        OptixDenoiserGuideLayer gl{};
        gl.normal=img(normals);gl.albedo=img(guide);
        OptixDenoiserLayer layer{};
        layer.input=img(irradiance);layer.output=img(filtered);
        OptixDenoiserParams settings{};
        rt(optixDenoiserInvoke(dn,stream,&settings,dnState.ptr,dnState.bytes,&gl,&layer,1,0,0,dnWork.ptr,dnWork.bytes));
    }
    void start(ID3D11Device* d){
        device=d;
        ComPtr<IDXGIDevice> dx;ComPtr<IDXGIAdapter> adapter;
        d3d(device->QueryInterface(IID_PPV_ARGS(&dx)));
        d3d(dx->GetAdapter(&adapter));
        int adapterId=0;
        gpu(cudaD3D11GetDevice(&adapterId,adapter.Get()));
        gpu(cudaSetDevice(adapterId));
        gpu(cudaStreamCreateWithFlags(&stream,cudaStreamNonBlocking));
        auto status=optixInit();
        if(status!=OPTIX_SUCCESS)throw std::runtime_error("OptiX driver not found, code "+std::to_string(int(status)));
        OptixDeviceContextOptions opt{};
#if defined(SHOAL_QA)
        if(std::getenv("SHOAL_VALIDATION")){
            opt.validationMode=OPTIX_DEVICE_CONTEXT_VALIDATION_MODE_ALL;
            opt.logCallbackLevel=4;
            opt.logCallbackFunction=[](unsigned int level,const char* tag,const char* message,void*){
                std::ofstream(std::filesystem::temp_directory_path()/"shoal-optix.log",std::ios::app)<<level<<" "<<tag<<" "<<message<<std::endl;
            };
        }
#endif
        rt(optixDeviceContextCreate(nullptr,&opt,&context));stage("context");
        OptixModuleCompileOptions mo{};
        mo.optLevel=OPTIX_COMPILE_OPTIMIZATION_LEVEL_3;
        mo.debugLevel=OPTIX_COMPILE_DEBUG_LEVEL_NONE;
        OptixPipelineCompileOptions po{};
        po.traversableGraphFlags=OPTIX_TRAVERSABLE_GRAPH_FLAG_ALLOW_SINGLE_LEVEL_INSTANCING;
        po.numPayloadValues=8;po.numAttributeValues=2;
        po.pipelineLaunchParamsVariableName="params";
        po.usesPrimitiveTypeFlags=OPTIX_PRIMITIVE_TYPE_FLAGS_TRIANGLE|OPTIX_PRIMITIVE_TYPE_FLAGS_SPHERE;
        OptixBuiltinISOptions built{};
        built.builtinISModuleType=OPTIX_PRIMITIVE_TYPE_SPHERE;
        built.buildFlags=OPTIX_BUILD_FLAG_PREFER_FAST_BUILD;
        rt(optixBuiltinISModuleGet(context,&mo,&po,&built,&spheres));
        char log[4096]{};size_t logSize=sizeof log;
        auto code=readPTX();
        stage("sphere module");
        rt(optixModuleCreate(context,&mo,&po,code.c_str(),code.size(),log,&logSize,&module),log);stage("ray module");
        OptixProgramGroupOptions go{};
        OptixProgramGroupDesc g[4]{};
        g[0].kind=OPTIX_PROGRAM_GROUP_KIND_RAYGEN;
        g[0].raygen.module=module;g[0].raygen.entryFunctionName="__raygen__scene";
        g[1].kind=OPTIX_PROGRAM_GROUP_KIND_MISS;
        g[1].miss.module=module;g[1].miss.entryFunctionName="__miss__scene";
        g[2].kind=OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
        g[2].hitgroup.moduleCH=module;g[2].hitgroup.entryFunctionNameCH="__closesthit__scene";
        g[2].hitgroup.moduleAH=module;g[2].hitgroup.entryFunctionNameAH="__anyhit__foliage";
        logSize=sizeof log;log[0]=0;
        g[3].kind=OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
        g[3].hitgroup.moduleCH=module;g[3].hitgroup.entryFunctionNameCH="__closesthit__grain";
        g[3].hitgroup.moduleIS=spheres;
        g[3].hitgroup.moduleAH=module;g[3].hitgroup.entryFunctionNameAH="__anyhit__droplet";
        rt(optixProgramGroupCreate(context,g,4,&go,log,&logSize,groups),log);stage("program groups");
        OptixPipelineLinkOptions link{};
        // Secondary paths advance in a bounded raygen loop, keeping trace stack depth at one.
        link.maxTraceDepth=1;
        logSize=sizeof log;log[0]=0;
        rt(optixPipelineCreate(context,&po,&link,groups,4,log,&logSize,&pipeline),log);stage("pipeline");
        OptixStackSizes stack{};
        Header hds[4]{};
        for(int i=0;i<4;i++){
            rt(optixUtilAccumulateStackSizes(groups[i],&stack,pipeline));
            rt(optixSbtRecordPackHeader(groups[i],hds+i));
        }
        unsigned traversal=0,state=0,continuation=0;
        rt(optixUtilComputeStackSizes(&stack,1,0,0,&traversal,&state,&continuation));
        rt(optixPipelineSetStackSize(pipeline,traversal,state,continuation,2));
        headers.send(hds,4,stream);
        sbt.raygenRecord=headers.ptr;
        sbt.missRecordBase=headers.ptr+sizeof(Header);sbt.missRecordStrideInBytes=sizeof(Header);sbt.missRecordCount=1;
        sbt.hitgroupRecordBase=headers.ptr+2*sizeof(Header);sbt.hitgroupRecordStrideInBytes=sizeof(Header);sbt.hitgroupRecordCount=2;
        params.reserve(sizeof(RayParams));
        // Reserve streaming buffers once. Thousands of individual allocations
        // would synchronise CUDA each time a single new rigid body appeared.
        transforms.reserve(45056u*sizeof(OptixInstance));records.reserve(45056u*sizeof(RayObject));
        objects.reserve(45056);previous.reserve(45056);instances.reserve(45056);
        OptixDenoiserOptions dop{};dop.guideNormal=1;dop.guideAlbedo=1;
        rt(optixDenoiserCreate(context,OPTIX_DENOISER_MODEL_KIND_HDR,&dop,&dn));stage("denoiser");
        gpu(cudaStreamSynchronize(stream));
    }
    OptixTraversableHandle build(const OptixBuildInput& in,unsigned flags,GPUBuffer& dest,bool refit=false){
        OptixAccelBuildOptions o{};
        o.buildFlags=flags;
        o.operation=refit?OPTIX_BUILD_OPERATION_UPDATE:OPTIX_BUILD_OPERATION_BUILD;
        OptixAccelBufferSizes size{};
        rt(optixAccelComputeMemoryUsage(context,&o,&in,1,&size));
        if(refit){
            if(size.outputSizeInBytes>dest.bytes)throw std::runtime_error("OptiX update size changed");
        }else{
            size_t bytes=size.outputSizeInBytes;
            if(in.type!=OPTIX_BUILD_INPUT_TYPE_TRIANGLES)bytes=(bytes+1048575u)&~size_t(1048575u);
            dest.reserve(bytes);
        }
        auto scratch=std::max(size.tempSizeInBytes,size.tempUpdateSizeInBytes);
        work.reserve((scratch+1048575u)&~size_t(1048575u));
        OptixTraversableHandle handle=0;
        rt(optixAccelBuild(context,stream,&o,&in,1,work.ptr,work.bytes,dest.ptr,dest.bytes,&handle,nullptr,0));
        return handle;
    }
    void geometryBuild(size_t index,bool refit){
        auto& m=geometry[index];
        OptixBuildInput in{};in.type=OPTIX_BUILD_INPUT_TYPE_TRIANGLES;
        auto& t=in.triangleArray;
        unsigned flag=m.cutout?OPTIX_GEOMETRY_FLAG_NONE:OPTIX_GEOMETRY_FLAG_DISABLE_ANYHIT;
        t.vertexFormat=OPTIX_VERTEX_FORMAT_FLOAT3;t.vertexBuffers=&m.vb.ptr;
        t.vertexStrideInBytes=sizeof(Vertex);
        t.numVertices=m.nv;
        t.indexFormat=OPTIX_INDICES_FORMAT_UNSIGNED_INT3;t.indexBuffer=m.ib.ptr;
        t.numIndexTriplets=m.ni/3;
        t.indexStrideInBytes=3*sizeof(uint32_t);
        t.flags=&flag;t.numSbtRecords=1;
        unsigned flags=OPTIX_BUILD_FLAG_PREFER_FAST_TRACE;
        if(index<=2||m.dynamic)flags|=OPTIX_BUILD_FLAG_ALLOW_UPDATE;
        m.handle=build(in,flags,m.accel,refit);
    }
    void load(const std::vector<Mesh>& meshes){
        gpu(cudaStreamSynchronize(stream));
        geometry.clear();geometry.reserve(meshes.size()+64);geometry.resize(meshes.size());
        rigidMeshCount=meshes.size();
        field.reserve(512*512*sizeof(float4));flowMap.reserve(512*512*sizeof(float4));solar.reserve(768*768*sizeof(float));
        for(size_t i=0;i<meshes.size();++i){
            auto& src=meshes[i];
            if(src.indices.empty()||src.vertices.empty())continue;
            auto& m=geometry[i];
            m.dynamic=src.deformable||src.wind;
            m.cutout=std::any_of(src.vertices.begin(),src.vertices.end(),[](auto& v){return (v.mat&127u)>=112u||(v.mat&256u);});
            m.glass=std::all_of(src.vertices.begin(),src.vertices.end(),[](auto& v){return v.mat==Glass;});
            if(m.glass)for(auto& pt:src.vertices)m.radius=std::max(m.radius,len(pt.pos));
            m.vb.send(src.vertices.data(),src.vertices.size(),stream);
            m.ib.send(src.indices.data(),src.indices.size(),stream);
            m.nv=unsigned(src.vertices.size());m.ni=unsigned(src.indices.size());
            if(i==2||src.wind)m.windBase.send(src.vertices.data(),src.vertices.size(),stream);
            geometryBuild(i,false);
        }
        gpu(cudaStreamSynchronize(stream));
        // Large static construction buffers are not needed for subsequent IAS builds.
        work.clear();
        palette.load(stream);
    }
    // Each active spring body has its own updateable bottom-level
    // structure. Its topology is copied once, then only positions and
    // normals are updated. Retain the previous skin for reprojection.
    size_t updateSkin(const Draw& d,size_t slot){
        if(slot==geometry.size())geometry.emplace_back();
        auto& m=geometry.at(slot);
        auto& source=geometry.at(d.mesh);
        if(d.flex->size()!=source.nv)throw std::runtime_error("Mismatched soft topology");
        bool reuse=m.softSource==d.mesh&&m.handle;
        size_t bytes=source.nv*sizeof(Vertex);
        m.lastVertices.reserve(bytes);
        if(!reuse){
            m.nv=source.nv;m.ni=source.ni;m.softSource=d.mesh;
            m.ib.reserve(m.ni*sizeof(unsigned));
            gpu(cudaMemcpyAsync(m.ib.data<unsigned>(),source.ib.data<unsigned>(),
                                m.ni*sizeof(unsigned),cudaMemcpyDeviceToDevice,stream));
            m.dynamic=true;m.glass=source.glass;m.cutout=source.cutout;
            m.radius=source.radius*1.51f;
        }
        bool continuous=reuse&&m.lastShapeFrame+1==frame;
        if(continuous)gpu(cudaMemcpyAsync(m.lastVertices.data<RayVertex>(),m.vb.data<RayVertex>(),bytes,cudaMemcpyDeviceToDevice,stream));
        m.vb.send(d.flex->data(),d.flex->size(),stream);
        if(!continuous)gpu(cudaMemcpyAsync(m.lastVertices.data<RayVertex>(),m.vb.data<RayVertex>(),bytes,cudaMemcpyDeviceToDevice,stream));
        geometryBuild(slot,reuse);
        m.lastShapeFrame=frame;
        return slot;
    }
    void updateReservoir(RayParams& p){
        constexpr size_t grid=ReservoirPitch;
        constexpr size_t elements=grid*grid*grid;
        auto dims=make_cudaExtent(grid,grid,grid);
        if(!reservoirSampler){
            // CUDA's linear 3D sampler computes eight-corner interpolation
            // in the texture path. Border samples are physically empty.
            auto desc=cudaCreateChannelDesc<float>();
            gpu(cudaMalloc3DArray(&reservoirField,&desc,dims));
            cudaResourceDesc resourceDesc{};
            resourceDesc.resType=cudaResourceTypeArray;
            resourceDesc.res.array.array=reservoirField;
            cudaTextureDesc tex{};
            tex.filterMode=cudaFilterModeLinear;
            tex.readMode=cudaReadModeElementType;
            tex.normalizedCoords=0;
            tex.addressMode[0]=tex.addressMode[1]=tex.addressMode[2]=cudaAddressModeBorder;
            gpu(cudaCreateTextureObject(&reservoirSampler,&resourceDesc,&tex,nullptr));
        }
        liquidDensity.reserve(elements*sizeof(float));
        traceRadii.reserve(p.granular*sizeof(float));
        p.density=liquidDensity.data<float>();
        p.grainRadii=traceRadii.data<float>();
        gpu(cudaMemsetAsync(p.density,0,elements*sizeof(float),stream));
        p.stage=4;params.send(&p,1,stream);
        rt(optixLaunch(pipeline,stream,params.ptr,sizeof p,&sbt,256,(p.granular-p.liquidFrom+255)/256,1));
        cudaMemcpy3DParms transfer{};
        transfer.dstArray=reservoirField;
        transfer.srcPtr=make_cudaPitchedPtr(p.density,grid*sizeof(float),grid*sizeof(float),grid);
        transfer.extent=dims;
        transfer.kind=cudaMemcpyDeviceToDevice;
        gpu(cudaMemcpy3DAsync(&transfer,stream));
        p.densityMap=reservoirSampler;
        // Preclassify droplets once, before the ray acceleration build.
        p.stage=9;params.send(&p,1,stream);
        rt(optixLaunch(pipeline,stream,params.ptr,sizeof p,&sbt,256,(p.granular+255)/256,1));
        p.stage=0;
    }
    void updateGrains(RayParams& p,ID3D11ShaderResourceView* srv,int count,uint64_t revision){
        if(!grainCUDA){
            srv->GetResource(&grainD3D);
            gpu(cudaGraphicsD3D11RegisterResource(&grainCUDA,grainD3D.Get(),cudaGraphicsRegisterFlagsNone));
            gpu(cudaGraphicsResourceSetMapFlags(grainCUDA,cudaGraphicsMapFlagsReadOnly));
            for(auto& set:grainPositions)set.reserve(size_t(201262)*sizeof(float4));
        }
        OptixInstance i{};i.sbtOffset=1;i.visibilityMask=1;
        i.transform[0]=i.transform[5]=i.transform[10]=1;
        // Paused frames, photo-mode subpixels and camera-only motion
        // share the particle data until a new physics step is submitted.
        if(previousSpheres&&revision==previousGrainVersion&&unsigned(count)==last.granular&&
            last.liquidFrom==p.liquidFrom){
            p.granular=p.oldGrains=unsigned(count);
            p.grains=p.pastGrains=grainPositions[currentGrainSet].data<float4>();
            p.density=last.density;p.densityMap=last.densityMap;p.grainRadii=last.grainRadii;
            i.traversableHandle=previousSpheres;
            instances.push_back(i);return;
        }
        currentGrainSet^=1;
        auto& current=grainPositions[currentGrainSet];
        gpu(cudaGraphicsMapResources(1,&grainCUDA,stream));grainMapped=true;
        void* source=nullptr;size_t bytes=0;
        gpu(cudaGraphicsResourceGetMappedPointer(&source,&bytes,grainCUDA));
        size_t used=count*sizeof(float4);
        if(used>bytes||used>current.bytes)throw std::runtime_error("Grain buffer size");
        gpu(cudaMemcpyAsync(current.data<float4>(),source,used,cudaMemcpyDeviceToDevice,stream));
        gpu(cudaGraphicsUnmapResources(1,&grainCUDA,stream));grainMapped=false;
        p.grains=current.data<float4>();p.granular=unsigned(count);
        p.pastGrains=grainPositions[currentGrainSet^1].data<float4>();
        p.oldGrains=frame?last.granular:0;
        bool wet=p.granular>p.liquidFrom;
        if(wet)updateReservoir(p);
        OptixBuildInput input{};input.type=OPTIX_BUILD_INPUT_TYPE_SPHERES;
        unsigned flags=wet?OPTIX_GEOMETRY_FLAG_NONE:OPTIX_GEOMETRY_FLAG_DISABLE_ANYHIT;
        auto& a=input.sphereArray;
        CUdeviceptr radii=wet?traceRadii.ptr:current.ptr+12;
        a.vertexBuffers=&current.ptr;a.vertexStrideInBytes=16;a.numVertices=unsigned(count);
        a.radiusBuffers=&radii;a.radiusStrideInBytes=wet?sizeof(float):16;a.numSbtRecords=1;a.flags=&flags;
        i.traversableHandle=build(input,OPTIX_BUILD_FLAG_PREFER_FAST_BUILD,grainBLAS);
        previousSpheres=i.traversableHandle;previousGrainVersion=revision;
        instances.push_back(i);
    }
    ID3D11ShaderResourceView* render(const View& view,const std::vector<Draw>& draws,const void* surface,ID3D11ShaderResourceView* particles,int count,uint64_t grainVersion){
        if(!resource||geometry.empty())return nullptr;
        RayParams p{};
        p.time=view.time;p.seaClock=view.time;p.strand=view.strand;
        p.swell=view.swell;p.tide=view.tide;p.surge=view.surge;
        p.stoneWash={view.stoneWash.x,view.stoneWash.y,view.stoneWash.z,view.stoneWash.w};
        p.digPatch={view.digPatch.x,view.digPatch.y,view.digPatch.z,view.digPatch.w};
        for(auto& q:view.wakes){
            float age=view.time-q.z;
            if(q.w>.001f&&age>=0&&age<2.86f)
                p.wakes[p.wakeCount++]={q.x,q.y,q.z,q.w};
        }
        memcpy(&p.hotA,&view.hotA,sizeof(float4));memcpy(&p.hotB,&view.hotB,sizeof(float4));
        p.charAmount=view.charAmount;p.heatBend=xyz(view.heatBend);
        memcpy(&p.bounce,&view.bounce,sizeof(float4));memcpy(&p.scorch,&view.scorch,sizeof(float4));
        if(view.fuelCount){
            static_assert(sizeof(ThermalSegment)==sizeof(BurningWood));
            firewood.send(view.fuel,view.fuelCount,stream);
            p.firewood=firewood.data<BurningWood>();p.fuelCount=view.fuelCount;
        }
        p.fire=xyz(view.fire);p.burning=view.hall?0:view.burning;
        p.underwater=view.underwater;p.waterline=view.waterline;
        p.coast=field.data<float4>();
        p.coastalFlow=view.coastalFlow?flowMap.data<float4>():nullptr;
        p.solar=solar.data<float>();p.sun=xyz(norm(view.sunDir));
        if(!view.hall && surface && (view.time!=lastWaterTime||p.strand!=last.strand)){
            gpu(cudaMemcpyAsync(field.data<float4>(),surface,512*512*sizeof(float4),cudaMemcpyHostToDevice,stream));
            if(view.coastalFlow)
                gpu(cudaMemcpyAsync(flowMap.data<float4>(),view.coastalFlow,512*512*sizeof(float4),cudaMemcpyHostToDevice,stream));
            p.terrain=geometry[0].vb.data<RayVertex>();p.water=geometry[1].vb.data<RayVertex>();
            p.terrainCount=geometry[0].nv;
            auto& foliage=geometry.at(view.windSlot);
            if(foliage.windBase.ptr){
                p.plants=foliage.vb.data<RayVertex>();p.restPlants=foliage.windBase.data<RayVertex>();
                p.plantCount=foliage.nv;
            }
            p.stage=2;
            params.send(&p,1,stream);
            unsigned dim=(std::max(p.plantCount,p.terrainCount)+255u)/256u;
            rt(optixLaunch(pipeline,stream,params.ptr,sizeof p,&sbt,256,dim,1));
            geometryBuild(0,true);geometryBuild(1,true);
            if(p.plantCount)geometryBuild(view.windSlot,true);
            if(p.sun.y>.025f){
                // Trace refracted sunlight into a 32 m receiver patch.
                gpu(cudaMemsetAsync(p.solar,0,768*768*sizeof(float),stream));
                p.stage=3;
                params.send(&p,1,stream);
                rt(optixLaunch(pipeline,stream,params.ptr,sizeof p,&sbt,2304,2304,1));
            }
            lastWaterTime=view.time;
            p.stage=0;
        }
        if(view.fabric&&lastFabricVersion!=view.fabricVersion){
            Geometry& cloth=geometry.at(view.fabricSlot);
            if(!cloth.dynamic||cloth.nv!=view.fabric->size())throw std::runtime_error("Drape topology changed");
            cloth.vb.send(view.fabric->data(),view.fabric->size(),stream);
            geometryBuild(view.fabricSlot,true);
            lastFabricVersion=view.fabricVersion;
        }
        if(view.hall)lastWaterTime=-50;
        instances.clear();previous.swap(objects);objects.clear();
        instances.reserve(draws.size());objects.reserve(draws.size());
        float minX=1000.f,minZ=1000.f,maxX=-1000.f,maxZ=-1000.f;
        const bool glassStudy=view.hall&&!view.forest&&p.sun.y>.21f;
        size_t flexSlot=rigidMeshCount;
        for(auto& d:draws){
            if(d.mesh<0||size_t(d.mesh)>=rigidMeshCount)continue;
            size_t slot=d.flex?updateSkin(d,flexSlot++):size_t(d.mesh);
            auto& g=geometry[slot];
            if(!g.handle)continue;
            auto& m=d.world;
            if(glassStudy&&g.glass){
                float sx=p.sun.x/p.sun.y,sz=p.sun.z/p.sun.y;
                float px=m._41-m._42*sx,pz=m._43-m._42*sz;
                float xExtent=len({m._11-m._12*sx,m._21-m._22*sx,m._31-m._32*sx})*g.radius;
                float zExtent=len({m._13-m._12*sz,m._23-m._22*sz,m._33-m._32*sz})*g.radius;
                float pad=.29f+.12f*std::clamp(m._42,0.f,9.f);
                minX=std::min(minX,px-xExtent-pad);maxX=std::max(maxX,px+xExtent+pad);
                minZ=std::min(minZ,pz-zExtent-pad);maxZ=std::max(maxZ,pz+zExtent+pad);
            }
            OptixInstance i{};
            for(unsigned row=0;row<3;row++)
                for(unsigned col=0;col<4;col++)i.transform[row*4+col]=m.m[col][row];
            // Transparent instances take part in transport but do not occlude
            // the entire solar beam like opaque walls on a binary shadow ray.
            i.instanceId=unsigned(objects.size());i.visibilityMask=d.mesh==1?4:g.glass?2:1;
            i.traversableHandle=g.handle;
            instances.push_back(i);
            if(d.param<0 && p.lampCount<activeLamps.size()){
                activeLamps[p.lampCount++]={m._41,m._42,m._43,-d.param};
                if(d.tint.y<.65f)p.thermal=1;
            }
            RayTransform now{{m._11,m._21,m._31,m._41},{m._12,m._22,m._32,m._42},{m._13,m._23,m._33,m._43}};
            const auto idx=objects.size();
            RayTransform before=(idx<previous.size()&&previous[idx].vertices==g.vb.data<RayVertex>())?previous[idx].world:now;
            objects.push_back({g.vb.data<RayVertex>(),g.ib.data<unsigned>(),xyz(d.tint),d.param,now,before,
                               d.flex?g.lastVertices.data<RayVertex>():nullptr});
        }
        if(p.lampCount){
            emitters.send(activeLamps.data(),activeLamps.size(),stream);
            p.lamps=emitters.data<float4>();
        }
#if defined(SHOAL_QA)
        if(std::getenv("SHOAL_NO_EMITTERS"))p.lampCount=0;
#endif
        p.spot=view.spot;
        p.liquidFrom=view.liquidFrom;
        if(particles&&count>0)updateGrains(p,particles,count,grainVersion);
        if(instances.empty())return nullptr;
        transforms.send(instances.data(),instances.size(),stream);
        records.send(objects.data(),objects.size(),stream);
        OptixBuildInput in{};
        in.type=OPTIX_BUILD_INPUT_TYPE_INSTANCES;
        in.instanceArray.instances=transforms.ptr;
        in.instanceArray.numInstances=unsigned(instances.size());
        p.scene=build(in,OPTIX_BUILD_FLAG_PREFER_FAST_BUILD,top);
        p.objects=records.data<RayObject>();
        p.pixels=output.data<float4>();
        V f=norm(view.forward),r=norm(cross({0,1,0},f)),up=cross(f,r);
        float y=tanf(view.fov*(DirectX::XM_PI/360.f));
        p.eye=xyz(view.eye);p.forward=xyz(f);
        p.right=xyz(r*(y*w/h));p.up=xyz(up*y);
        p.sun=xyz(norm(view.sunDir));p.day=view.day;
        p.solarGain=xyz(view.solarGain);p.skyGain=xyz(view.skyGain);
        p.hall=view.forest?2.f:view.suite?1.25f:view.hall?1.f:0.f;p.time=view.time;
        p.materials=palette.materials.data<RayMaterial>();
        p.frame=frame;p.forestMode=view.forest?view.forestMode:0;
        p.quality=view.quality;
        p.dust=view.dust;p.sunRadius=view.sunRadius;
        p.direct=primary.data<float4>();p.indirect=irradiance.data<float4>();
        p.normals=normals.data<float4>();p.guide=guide.data<float4>();
        p.filtered=filtered.data<float4>();
        p.motion=motion.data<float4>();p.history=hist[frame%2].data<float4>();
        p.resolved=hist[(frame+1)%2].data<float4>();
        p.prev={last.eye,last.forward,last.right,last.up};
        p.historyOK=frame&&last.hall==p.hall&&fabsf(last.day-p.day)<.096f&&last.quality==p.quality;
        p.interval=p.time-last.time;
        if(!view.frozen&&view.motionBlur&&p.historyOK&&p.interval>.0004f&&p.interval<.076f&&
           (last.forward.x*p.forward.x+last.forward.y*p.forward.y+last.forward.z*p.forward.z)>.981f){
            float dx=p.eye.x-last.eye.x,dy=p.eye.y-last.eye.y,dz=p.eye.z-last.eye.z;
            if(dx*dx+dy*dy+dz*dz<.982f)p.shutter=std::clamp(.0077f/p.interval,.13f,.61f);
        }
        auto jitter=[](unsigned n,unsigned radix){
            float denom=1,ret=0;
            while(n){denom/=radix;ret+=denom*(n%radix);n/=radix;}
            return ret-.5f;
        };
        if(view.frozen){
            progressive.reserve(size_t(w)*h*sizeof(float4));
            p.progressive=progressive.data<float4>();
            bool steady=p.historyOK&&last.accumulated&&p.time==last.time&&p.spot==last.spot&&
                !std::memcmp(&p.eye,&last.eye,sizeof(float3)*5)&&p.surge==last.surge&&p.burning==last.burning;
            p.accumulated=steady?std::min(512u,last.accumulated+1):1;
        }
        unsigned j=p.accumulated?1+frame%1024:1+frame%32;
        p.jitter={jitter(j,2),jitter(j,3)};
        if(glassStudy&&maxX>minX&&maxZ>minZ){
            constexpr size_t bytes=FocusPitch*FocusPitch*sizeof(float4);
            focus.reserve(bytes);
            p.focus=focus.data<float4>();
            p.focusRegion={minX,minZ,maxX-minX,maxZ-minZ};
            p.stage=6;
            gpu(cudaMemsetAsync(p.focus,0,bytes,stream));
            params.send(&p,1,stream);
            unsigned width=FocusPitch*(p.quality==2?4:3);
            rt(optixLaunch(pipeline,stream,params.ptr,sizeof p,&sbt,width,width,1));
            p.stage=0;
        }
        if(view.forest){
            canopy.reserve(CanopySize*CanopySize*sizeof(float));
            p.canopy=canopy.data<float>();
            if(!last.canopy||last.forestMode!=p.forestMode||len(oldForestSun-view.sunDir)>.019f||frame%39==0){
                p.stage=5;
                params.send(&p,1,stream);
                rt(optixLaunch(pipeline,stream,params.ptr,sizeof p,&sbt,CanopySize,CanopySize,1));
                p.stage=0;oldForestSun=view.sunDir;
            }
            if(view.forestMode>0&&view.forestMode<=5){
                nearMask.reserve(CanopySize*CanopySize*sizeof(float));
                p.nearMask=nearMask.data<float>();
                float s=view.eye.y/std::max(.125f,p.sun.y);
                auto snap=[](float val){return roundf(val*.25f)*4.f;};
                p.canopyCenter={snap(view.eye.x-s*p.sun.x),snap(view.eye.z-s*p.sun.z)};
                if(!last.nearMask||last.canopyCenter.x!=p.canopyCenter.x||last.canopyCenter.y!=p.canopyCenter.y||
                   last.forestMode!=p.forestMode||fabsf(p.sun.x-last.sun.x)>.00006f||
                   fabsf(p.sun.y-last.sun.y)>.00006f||fabsf(p.sun.z-last.sun.z)>.00006f){
                    p.stage=7;params.send(&p,1,stream);
                    rt(optixLaunch(pipeline,stream,params.ptr,sizeof p,&sbt,CanopySize,CanopySize,1));
                    p.stage=0;
                }
            }
        }
        params.send(&p,1,stream);
        rt(optixLaunch(pipeline,stream,params.ptr,sizeof p,&sbt,w,h,1));
        {
            denoise();
            auto post=p;post.stage=1;
            params.send(&post,1,stream);
            rt(optixLaunch(pipeline,stream,params.ptr,sizeof p,&sbt,w,h,1));
            if(post.shutter>0){
                post.stage=8;
                params.send(&post,1,stream);
                rt(optixLaunch(pipeline,stream,params.ptr,sizeof p,&sbt,w,h,1));
            }
        }
        last=p;frame++;
        gpu(cudaGraphicsMapResources(1,&resource,stream));
        mapped=true;
        cudaArray_t tex=nullptr;
        gpu(cudaGraphicsSubResourceGetMappedArray(&tex,resource,0,0));
        size_t pitch=w*sizeof(float4);
        gpu(cudaMemcpy2DToArrayAsync(tex,0,0,p.pixels,pitch,pitch,h,cudaMemcpyDeviceToDevice,stream));
        gpu(cudaGraphicsUnmapResources(1,&resource,stream));
        mapped=false;
        if(first){gpu(cudaStreamSynchronize(stream));first=false;}
        return srv.Get();
    }
};

void Trace::disable(const char* msg){
    reason=msg;
    impl.reset();
    OutputDebugStringA(("Shoal OptiX disabled: "+reason+"\n").c_str());
    std::fprintf(stderr,"Shoal OptiX disabled: %s\n",reason.c_str());
}
Trace::Trace(ID3D11Device* d,ID3D11DeviceContext*){
    try{impl=std::make_unique<Impl>();impl->start(d);}
    catch(const std::exception& e){disable(e.what());}
}
Trace::~Trace()=default;
void Trace::load(const std::vector<Mesh>& m){
    try{if(impl)impl->load(m);}
    catch(const std::exception& e){disable(e.what());}
}
void Trace::resize(int w,int h){
    try{if(impl)impl->resize(w,h);}
    catch(const std::exception& e){disable(e.what());}
}
ID3D11ShaderResourceView* Trace::render(const View& v,const std::vector<Draw>& d,const void* surface,ID3D11ShaderResourceView* particles,int count,uint64_t grainVersion){
    try{if(impl)return impl->render(v,d,surface,particles,count,grainVersion);}
    catch(const std::exception& e){disable(e.what());}
    return nullptr;
}
}
