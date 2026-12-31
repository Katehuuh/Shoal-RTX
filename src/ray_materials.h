#pragma once
// Included once by rt.cpp, after the CUDA status helper.
namespace light {
using Pixel=unsigned int;
struct Bitmap {
    std::wstring name;
    int w=0,h=0;
    std::vector<Pixel> buf;
    cudaMipmappedArray_t mip=nullptr;
    cudaTextureObject_t texture=0;
    ~Bitmap(){
        if(texture)cudaDestroyTextureObject(texture);
        if(mip)cudaFreeMipmappedArray(mip);
    }
    void decode(IWICImagingFactory* decoder){
        ComPtr<IWICBitmapDecoder> file;
        d3d(decoder->CreateDecoderFromFilename(name.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&file));
        ComPtr<IWICBitmapFrameDecode> frame;
        d3d(file->GetFrame(0,&frame));UINT x=0,y=0;
        d3d(frame->GetSize(&x,&y));
        if(!x||!y||x>8192||y>8192)throw std::runtime_error("Invalid material map");
        w=int(x);h=int(y);buf.resize(x*y);
        ComPtr<IWICFormatConverter> convert;d3d(decoder->CreateFormatConverter(&convert));
        d3d(convert->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
        d3d(convert->CopyPixels(nullptr,4*x,x*y*4,(BYTE*)buf.data()));
    }
    void upload(){
        int width=w,height=h;
        int levels=1+int(std::floor(log2f(float(std::min(w,h)))));
        cudaChannelFormatDesc desc=cudaCreateChannelDesc<uchar4>();
        gpu(cudaMallocMipmappedArray(&mip,&desc,make_cudaExtent(w,h,0),levels));
        std::vector<Pixel> scratch;
        for(int level=0;level<levels;level++){
            cudaArray_t a;
            gpu(cudaGetMipmappedArrayLevel(&a,mip,level));
            gpu(cudaMemcpy2DToArray(a,0,0,buf.data(),4*width,4*width,height,cudaMemcpyHostToDevice));
            if(level+1==levels)break;
            int nx=width/2,ny=height/2;
            scratch.resize(nx*ny);
            for(int j=0;j<ny;j++){
                auto* s=buf.data()+2*width*j;
                auto* row=scratch.data()+j*nx;
                for(int i=0;i<nx;i++){
                    Pixel x0=s[i*2],x1=s[i*2+1],x2=s[width+i*2],x3=s[width+i*2+1];
                    constexpr Pixel mask=0x00ff00ffu;
                    Pixel rb=(((x0&mask)+(x1&mask)+(x2&mask)+(x3&mask)+0x20002u)>>2)&mask;
                    Pixel g=(((x0&0xff00u)+(x1&0xff00u)+(x2&0xff00u)+(x3&0xff00u)+0x200u)>>2)&0xff00u;
                    row[i]=0xff000000u|rb|g;
                }
            }
            buf.swap(scratch);
            width=nx;height=ny;
        }
        std::vector<Pixel>().swap(buf);
        cudaResourceDesc r{};r.resType=cudaResourceTypeMipmappedArray;r.res.mipmap.mipmap=mip;
        cudaTextureDesc tex{};
        tex.addressMode[0]=tex.addressMode[1]=cudaAddressModeWrap;
        tex.readMode=cudaReadModeNormalizedFloat;tex.normalizedCoords=1;
        tex.filterMode=tex.mipmapFilterMode=cudaFilterModeLinear;
        tex.maxMipmapLevelClamp=float(levels-1);
        tex.maxAnisotropy=4;
        gpu(cudaCreateTextureObject(&texture,&r,&tex,nullptr));
    }
};
class SurfacePack {
    using Image=std::unique_ptr<Bitmap>;
    std::map<std::string,Image> images;
    struct Slot {
        RayMaterial info{};
        Bitmap *base=nullptr,*normal=nullptr,*rough=nullptr;
    };
    Bitmap* map(const std::string& path){
        if(path=="-")return nullptr;
        if(!images.count(path)){
            auto item=std::make_unique<Bitmap>();
            item->name=std::filesystem::path(path).wstring();
            images.emplace(path,std::move(item));
        }
        return images[path].get();
    }
public:
    GPUBuffer materials;
    void load(cudaStream_t stream){
        std::array<Slot,128> sets{};
        for(const char* manifest:{"palace/materials.txt","palace/arcade.txt"}){
            std::ifstream in(manifest);
            if(!in)throw std::runtime_error(std::string("Missing material manifest ")+manifest);
            std::string a,b,c,label;
            int id;
            while(in>>id>>a>>b>>c){
                if(id<0||id>=128||(id>=50&&id<55))throw std::runtime_error("Invalid material index");
                auto& m=sets[id];
                in>>m.info.color.x>>m.info.color.y>>m.info.color.z>>m.info.rough>>m.info.metal>>label;
                auto asset=[](const std::string& k){return k=="-"?k:"palace/"+k;};
                m.base=map(asset(a));m.normal=map(asset(b));m.rough=map(asset(c));
            }
        }
        for(auto [num,key]:{std::pair{50,"sand_03"},std::pair{51,"rock_08"},std::pair{52,"sandstone_cracks"},std::pair{53,"wood_table_001"},std::pair{54,"tree_bark_03"}}){
            auto& m=sets[num];auto path=std::string("assets/")+key;
            m.base=map(path+"_Diffuse.jpg");m.normal=map(path+"_nor_gl.jpg");
            m.info.color={1,1,1};m.info.rough=.66f;
        }
        std::vector<Bitmap*> order;
        for(auto& it:images)order.push_back(it.second.get());
        // Decode in small batches to keep host memory below the full uncompressed texture set.
        for(int start=0;start<int(order.size());start+=10){
            auto n=std::min(int(order.size())-start,10);
            std::atomic_int next{0};
            auto decode=[&](){
                CoInitializeEx(nullptr,COINIT_MULTITHREADED);
                ComPtr<IWICImagingFactory> factory;
                d3d(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
                for(;;){
                    int j=next++;
                    if(j>=n)break;
                    order[start+j]->decode(factory.Get());
                }
                factory.Reset();CoUninitialize();
            };
            std::array<std::future<void>,5> jobs;
            for(auto& job:jobs)job=std::async(std::launch::async,decode);
            for(auto& job:jobs)job.get();
            for(int j=0;j<n;j++)order[start+j]->upload();
        }
        std::array<RayMaterial,128> ready{};
        for(int i=0;i<int(sets.size());i++){
            auto& m=sets[i];
            if(m.base){m.info.colorMap=m.base->texture;m.info.pixelWidth=float(m.base->w);}
            if(m.normal)m.info.normalMap=m.normal->texture;
            if(m.rough)m.info.roughMap=m.rough->texture;
            ready[i]=m.info;
        }
        materials.send(ready.data(),ready.size(),stream);
        gpu(cudaStreamSynchronize(stream));
    }
};
}
