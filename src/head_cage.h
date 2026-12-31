// Deform the subdivided test head with a separate volumetric contact
// model. The ear rims, muzzle and crown have their own collision points.
// Each marker is stored in the undeformed model's coordinate system.
struct HeadCage {
    struct Node {V q;float radius;};
    static constexpr Node rest[]={
        {{0,.058f,.0f},.12f},
        {{-.134f,.067f,.026f},.078f},{{.134f,.067f,.026f},.078f},
        {{0,.179f,.031f},.077f},{{0,-.045f,.031f},.072f},
        {{0,.062f,-.141f},.076f},{{0,.062f,.121f},.091f},
        {{-.084f,.073f,-.152f},.069f},{{.084f,.073f,-.152f},.069f},
        {{-.105f,.151f,-.069f},.068f},{{.105f,.151f,-.069f},.068f},
        {{-.116f,.144f,.089f},.073f},{{.116f,.144f,.089f},.073f},
        {{-.092f,-.008f,.107f},.074f},{{.092f,-.008f,.107f},.074f},
        {{-.141f,.014f,-.083f},.062f},{{.141f,.014f,-.083f},.062f},
        {{0,-.038f,-.138f},.081f},{{0,-.133f,-.145f},.063f},
        {{-.042f,-.204f,-.149f},.057f},{{.042f,-.204f,-.149f},.057f},
        {{-.234f,.054f,.079f},.042f},{{.234f,.054f,.079f},.042f},
        {{-.298f,.093f,.114f},.044f},{{.298f,.093f,.114f},.044f},
        {{-.316f,.031f,.119f},.042f},{{.316f,.031f,.119f},.042f},
        {{-.264f,.014f,.1f},.038f},{{.264f,.014f,.1f},.038f}
    };
    static constexpr int count=int(std::size(rest));
    static constexpr int width=9;
    struct Bond {int i,k;float length,frequency;};
    struct Influence {uint8_t index[width];Q weights[width];};
    std::vector<Bond> bonds;
    std::vector<Influence> weights;
    float total=0;
    float fraction(int i)const{
        float r=rest[i].radius;
        return (.36f+.64f*(r*r/.0049f));
    }
    void prepare(const std::vector<Vertex>& src){
        for(int i=0;i<count;i++){
            total+=fraction(i);
            for(int k=0;k<i;++k){
                float distance=len(rest[i].q-rest[k].q);
                bool ear=i>=21,chin=i>=18&&i<=20;
                bool bridge=i<=6&&k<=6;
                float reach=ear?.211f:chin?.232f:.238f;
                if(distance>reach&&!bridge)continue;
                float frequency=ear?10.14f:chin?9.83f:bridge?13.5f:8.73f;
                if(distance>.183f)frequency*=.751f;
                bonds.push_back({i,k,distance,frequency});
            }
        }
        // Compact support with a zero-slope boundary. Precompute the
        // partition of unity and its spatial derivatives. Each frame only
        // needs the residual displacements of the nine nearest particles.
        weights.resize(src.size());
        for(size_t j=0;j<src.size();++j){
            std::array<std::pair<float,int>,count> distances;
            for(int i=0;i<count;++i){
                V d=src[j].pos-rest[i].q;
                distances[i]={dot(d,d),i};
            }
            std::partial_sort(distances.begin(),distances.begin()+width+1,distances.end());
            auto& w=weights[j];
            float radius2=std::max(.034f,distances[width].first);
            V gradient{};float sum=0;
            for(int k=0;k<width;++k){
                auto [r2,i]=distances[k];
                float f=std::max(.0f,1.f-r2/radius2);
                float val=f*f*f;
                V g=(src[j].pos-rest[i].q)*(-6.f*f*f/radius2);
                w.index[k]=uint8_t(i);
                w.weights[k]={g.x,g.y,g.z,val};
                sum+=val;gradient=gradient+g;
            }
            if(sum<1.e-6f)throw std::runtime_error("Invalid skin weights");
            for(auto& q:w.weights){
                q.w/=sum;
                V g=(V{q.x,q.y,q.z}-gradient*q.w)/sum;
                q.x=g.x;q.y=g.y;q.z=g.z;
            }
        }
    }
    void apply(const std::vector<Vertex>& src,std::vector<Vertex>& dst,const V* residual)const{
        if(dst.size()!=src.size())dst=src;
        for(size_t j=0;j<weights.size();++j){
            const auto& w=weights[j];
            V p=src[j].pos,dx{1,0,0},dy{0,1,0},dz{0,0,1};
            for(int k=0;k<width;++k){
                const V d=residual[w.index[k]];
                const auto& q=w.weights[k];
                p=p+d*q.w;
                dx=dx+d*q.x;dy=dy+d*q.y;dz=dz+d*q.z;
            }
            V n=src[j].normal;
            V cofactor=cross(dy,dz)*n.x+cross(dz,dx)*n.y+cross(dx,dy)*n.z;
            dst[j].pos=p;
            dst[j].normal=dot(cofactor,cofactor)>1.e-7f?norm(cofactor):n;
        }
    }
};

