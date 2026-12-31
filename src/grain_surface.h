// Static scene acceleration for the gallery's GPU particle solver. The
// solver sees the triangles of the rendered objects, including both sides
// of the vessels, the planter leaves, the hanging chains and the pillars.
// In the narrow phase the pixel coverage maps are sampled at the closest
// point on a triangle, so an opening in the ivy stays open to grains.
struct CourtGrid {
    static constexpr int nx=160,ny=96,nz=240;
    static constexpr int cells=nx*ny*nz;
    static constexpr float step=.04f;
    static constexpr V origin={-6.32f,-.04f,3.64f};
    struct Triangle {
        Q p,u,v,n,texture,rest;
    };
    static_assert(sizeof(Triangle)==96);
    std::vector<Triangle> triangles;
    std::vector<UINT> offsets,items;
    ComPtr<ID3D11ShaderResourceView> bounds,faces,indices,coverage[3];
    template<class T>
    static ComPtr<ID3D11ShaderResourceView> data(ID3D11Device* device,const std::vector<T>& values){
        if(values.empty()||values.size()>0x7fffffffu/sizeof(T))throw std::runtime_error("Invalid collision grid");
        D3D11_BUFFER_DESC b{};
        b.ByteWidth=UINT(values.size()*sizeof(T));
        b.Usage=D3D11_USAGE_IMMUTABLE;b.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        b.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;b.StructureByteStride=sizeof(T);
        D3D11_SUBRESOURCE_DATA init{};init.pSysMem=values.data();
        ComPtr<ID3D11Buffer> buffer;
        require(device->CreateBuffer(&b,&init,&buffer),"Cannot allocate the collision grid");
        D3D11_SHADER_RESOURCE_VIEW_DESC d{};
        d.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;d.Buffer.NumElements=UINT(values.size());
        ComPtr<ID3D11ShaderResourceView> result;
        require(device->CreateShaderResourceView(buffer.Get(),&d,&result),"Cannot bind collision grid");
        return result;
    }
    void build(ID3D11Device* device,const Mesh& mesh,ID3D11ShaderResourceView* ivy,
               ID3D11ShaderResourceView* flower,ID3D11ShaderResourceView* chain){
        coverage[0]=ivy;coverage[1]=flower;coverage[2]=chain;
        std::vector<std::pair<UINT,UINT>> entries;
        entries.reserve(1u<<20u);
        offsets.assign(cells+1,0);
        // The extra margin is larger than a water droplet plus the
        // motion of a 5 m/s grain over a typical substep.
        static constexpr float reach=.030f;
        const float radius=step*.866026f+reach;
        auto lo=[](float x,float a,float b,float c){
            return int(std::floor((std::min({a,b,c})-x-reach)/step));};
        auto hi=[](float x,float a,float b,float c){
            return int(std::floor((std::max({a,b,c})-x+reach)/step));};
        for(size_t j=0;j+2<mesh.indices.size();j+=3){
            const auto& A=mesh.vertices[mesh.indices[j]];
            const auto& B=mesh.vertices[mesh.indices[j+1]];
            const auto& C=mesh.vertices[mesh.indices[j+2]];
            V a=A.pos/palaceScale,b=B.pos/palaceScale,c=C.pos/palaceScale;
            if(std::max({a.y,b.y,c.y})<=.003f)continue;
            int x0=std::max(0,lo(origin.x,a.x,b.x,c.x)),x1=std::min(nx-1,hi(origin.x,a.x,b.x,c.x));
            int y0=std::max(0,lo(origin.y,a.y,b.y,c.y)),y1=std::min(ny-1,hi(origin.y,a.y,b.y,c.y));
            int z0=std::max(0,lo(origin.z,a.z,b.z,c.z)),z1=std::min(nz-1,hi(origin.z,a.z,b.z,c.z));
            if(x0>x1||y0>y1||z0>z1)continue;
            V u=b-a,v=c-a,N=cross(u,v);
            float area2=dot(N,N);
            if(area2<1.e-16f)continue;
            N=N/sqrtf(area2);
            V e0=norm(cross(N,u)),e1=norm(cross(N,c-b)),e2=norm(cross(N,a-c));
            unsigned material=(A.mat&127u)-32u;
            float masked=material==3?1.f:material==4?2.f:material==17?3.f:0.f;
            UINT id=UINT(triangles.size());
            triangles.push_back({{a.x,a.y,a.z,masked},{u.x,u.y,u.z,dot(u,u)},
                {v.x,v.y,v.z,dot(v,v)},{N.x,N.y,N.z,1.f/area2},
                {A.uv.x,A.uv.y,B.uv.x-A.uv.x,B.uv.y-A.uv.y},
                {C.uv.x-A.uv.x,C.uv.y-A.uv.y,dot(u,v),1.f/dot(c-b,c-b)}});
            for(int z=z0;z<=z1;z++)for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
                V p=origin+V{x+.5f,y+.5f,z+.5f}*step;
                if(fabsf(dot(p-a,N))>radius||dot(p-a,e0)<-radius||
                    dot(p-b,e1)<-radius||dot(p-c,e2)<-radius)continue;
                UINT cell=UINT(x+nx*(y+ny*z));
                ++offsets[cell+1];entries.emplace_back(cell,id);
            }
        }
        for(int i=1;i<=cells;i++)offsets[i]+=offsets[i-1];
        items.resize(entries.size());
        auto index=offsets;
        for(auto [cell,id]:entries)items[index[cell]++]=id;
        bounds=data(device,offsets);faces=data(device,triangles);indices=data(device,items);
        std::vector<UINT>().swap(offsets);std::vector<UINT>().swap(items);
        std::vector<Triangle>().swap(triangles);
    }
};

