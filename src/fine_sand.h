#pragma once
#include "shared.h"
#include <vector>
#include <algorithm>
#include <cmath>

namespace shoal {
// A dense patch of sand over the coarse shore grid, 8 mm per cell. Scoops
// leave clean cups with a thin lip, dropped sand forms a cracked heap.
// Passing water softens both. The patch is one deforming mesh.
class FineSand {
public:
    static constexpr int M=449;
    static constexpr float finest=.0078125f;
    float cell=finest,half=(M-1)*finest*.5f;
    bool on=false;
    float cx=0,cz=0;
    std::vector<float> dh,damp;
    std::vector<Vertex> skin;
    static Mesh sheet(){
        Mesh m;m.deformable=true;m.vertices.resize(size_t(M)*M);
        for(int j=0;j<M;j++)for(int i=0;i<M;i++)m.vertices[i+j*M]={{i*finest,-60.f,j*finest},{0,1,0},{},{0,0,0},Sand};
        m.indices.reserve(size_t(M-1)*(M-1)*6);
        for(uint32_t j=0;j+1<M;j++)for(uint32_t i=0;i+1<M;i++){
            uint32_t k=i+j*M;
            m.indices.insert(m.indices.end(),{k,k+M,k+1,k+1,k+M,k+M+1});
        }
        return m;
    }
    void close(){on=false;}
    void open(float x,float z,float size=finest){
        cell=size;half=(M-1)*size*.5f;
        on=true;cx=std::round(x/cell)*cell;cz=std::round(z/cell)*cell;
        dh.assign(size_t(M)*M,0.f);damp.assign(size_t(M)*M,0.f);
    }
    bool covers(float x,float z,float r)const{return on&&std::abs(x-cx)<half-r-.05f&&std::abs(z-cz)<half-r-.05f;}
    float at(float x,float z)const{
        if(!on)return 0;
        float u=(x-cx+half)/cell,v=(z-cz+half)/cell;
        if(u<0||v<0||u>=M-1||v>=M-1)return 0;
        int i=int(u),j=int(v);u-=i;v-=j;const float* p=&dh[i+j*M];
        return (p[0]*(1-u)+p[1]*u)*(1-v)+(p[M]*(1-u)+p[M+1]*u)*v;
    }
    // Returns the removed volume in cubic metres.
    float cut(float x,float z,float rx,float rz,float angle,float depth,float square){
        float c=cosf(angle),s=sinf(angle),big=std::max(rx,rz);
        auto dist=[&](float px,float pz){
            float a=px-x,b=pz-z,u=(c*a-s*b)/rx,v=(s*a+c*b)/rz;
            float round=sqrtf(u*u+v*v),box=powf(u*u*u*u+v*v*v*v,.25f);
            float d=round+(box-round)*std::clamp(square,0.f,1.f);
            float turn=atan2f(v,u);
            return d*(1.f+.023f*sinf(5*turn+x*31.f)+.016f*sinf(11*turn+z*47.f)+.011f*(noise(px*61.f,pz*61.f)-.5f));
        };
        float level=0;
        for(int k=0;k<16;k++){float a=k*.3926991f;level+=std::max(-.02f,at(x+cosf(a)*rx*1.31f,z+sinf(a)*rz*1.31f));}
        level/=16;
        double volume=0;
        each(x,z,big*1.9f,[&](int k,float px,float pz){
            float d=dist(px,pz);
            if(d<1.f){
                float f=big>.52f?powf(1.f-powf(d,1.37f),1.03f):sqrtf(1.f-powf(d,2.31f));
                float target=level-depth*f*(1.f+.05f*(noise(px*83.f,pz*79.f)-.5f));
                // Seeping water stands at the bottom of a deep pit.
                bool pool=depth>.22f&&big<.4f&&target<level-.71f*depth;
                if(pool)target=level-.71f*depth;
                if(dh[k]>target){volume+=dh[k]-target;dh[k]=target;damp[k]=std::max(damp[k],big>.52f?.23f:std::min(1.f,.47f+f));if(pool)damp[k]=2.f;}
            }else if(d<1.5f&&dh[k]>-.012f&&big<.52f){
                // The lip is a few millimetres of pushed sand and loose crumbs.
                float lip=expf(-(d-1.05f)*(d-1.05f)*(big*big)*1450.f);
                float crumb=std::max(0.f,noise(px*47.f+x*9.f,pz*47.f)-.71f)*std::max(0.f,1.5f-d);
                dh[k]+=.0062f*lip*(.6f+.8f*noise(px*39.f,pz*41.f))+.052f*crumb;
                damp[k]=std::max(damp[k],std::min(.7f,.31f*lip+4.f*crumb));
            }
        });
        slump(x,z,big*2.3f+.05f);
        return float(volume*cell*cell);
    }
    // Loose sand slides as soon as a heap is steeper than it can hold.
    // Only raised sand moves, so the edge of a scoop stays crisp.
    void slump(float x,float z,float r){
        // Long slides first, then finer ones that smooth their traces.
        for(int stride:{6,3,2,1})for(int n=0;n<(stride>1?34:58);n++){
            const int side[2][4]={{stride,stride*M,-stride,-stride*M},{-stride*M,-stride,stride*M,stride}};
            float most=0;
            each(x,z,r,[&](int k,float,float){
                if(dh[k]<.014f)return;
                const int i=k%M,j=k/M;if(i<stride+1||j<stride+1||i>=M-stride-1||j>=M-stride-1)return;
                // Damp lumps stand steeper than a high dry pile.
                const float steep=(dh[k]>.093f?.63f:.91f)*float(stride);
                for(int o:side[n&1]){
                    const float excess=dh[k]-dh[k+o]-steep*cell;
                    if(excess<=0)continue;
                    const float m=std::min(dh[k]*.5f,excess*.24f);
                    dh[k]-=m;dh[k+o]+=m;damp[k+o]=std::max(std::min(1.f,damp[k+o]),damp[k]*.83f);most=std::max(most,m);
                }
            });
            if(most<.0005f)break;
        }
    }
    float add(float x,float z,float volume){
        float ball=std::cbrt(volume*.2387f),radius=std::max(.05f,1.71f*ball),height=.91f*ball;
        // On top of an earlier heap the sand runs down its sides.
        float below=0;for(int k=0;k<12;k++){float a=k*.5235988f;below+=std::max(0.f,at(x+cosf(a)*radius*.57f,z+sinf(a)*radius*.57f))/12.f;}
        radius*=1.f+std::min(1.1f,4.7f*below);height/=1.f+std::min(2.f,9.f*below);
        double sum=0;
        auto shape=[&](float px,float pz){
            float u=(px-x)/radius,v=(pz-z)/radius,turn=atan2f(v,u);
            float d=sqrtf(u*u+v*v)*(1.f+.13f*sinf(3*turn+x*53.f)+.07f*sinf(7*turn+z*37.f));
            if(d>=1)return 0.f;
            float lumps=.79f+.27f*noise(px*17.f+7.f,pz*17.f)+.13f*noise(px*41.f,pz*41.f+3.f);
            float crack=std::abs(noise(px*13.f+x*13.f,pz*13.f)-.5f);
            return powf(1.f-d*d,.81f)*lumps*(crack<.031f?.81f+6.1f*crack:1.f);
        };
        each(x,z,radius*1.25f,[&](int,float px,float pz){sum+=shape(px,pz);});
        if(sum<=0)return 0;
        float k0=std::min(height*1.5f,float(volume/(sum*cell*cell)));double placed=0;
        each(x,z,radius*1.25f,[&](int k,float px,float pz){float h=k0*shape(px,pz);if(h>0){dh[k]+=h;placed+=h;damp[k]=std::max(damp[k],.33f);}});
        slump(x,z,radius*2.1f+.06f);
        return float(placed*cell*cell);
    }
    // Contact with a resting stone. The print keeps a clear outline.
    void press(float x,float z,float r,float depth){
        if(depth<=0)return;
        each(x,z,r,[&](int k,float px,float pz){
            float u=(px-x)/r,v=(pz-z)/r,d=u*u+v*v;
            if(d<1)dh[k]=std::max(dh[k]-depth*.37f*(1.f-d*d),std::min(dh[k],-.041f));
        });
    }
    template<class Depth> void wash(float dt,Depth depth){
        if(!on)return;
        constexpr int B=8;
        for(int j=B;j<M-B;j+=B)for(int i=B;i<M-B;i+=B){
            float h=depth(cx-half+(i+B/2)*cell,cz-half+(j+B/2)*cell);
            if(h<.006f)continue;
            float keep=1.f-std::min(.2f,dt*.037f*std::min(1.f,h*19.f)),mix=std::min(.22f,dt*.19f*std::min(1.f,h*14.f));
            for(int b=0;b<B;b++)for(int a=0;a<B;a++){
                int k=i+a+(j+b)*M;
                float mean=.25f*(dh[k-1]+dh[k+1]+dh[k-M]+dh[k+M]);
                dh[k]=(dh[k]+(mean-dh[k])*mix)*keep;damp[k]=std::min(1.f,damp[k])*(1.f-dt*.031f);
            }
        }
    }
    template<class Bed> void build(Bed bed){
        if(skin.size()!=size_t(M)*M){skin.resize(size_t(M)*M);}
        // The coarse shore is smooth at this scale: every fourth point is enough.
        constexpr int S=4,K=(M-1)/S+1;
        base.resize(size_t(K)*K);
        for(int j=0;j<K;j++)for(int i=0;i<K;i++)base[i+j*K]=bed(cx-half+i*S*cell,cz-half+j*S*cell);
        height.resize(size_t(M)*M);
        for(int j=0;j<M;j++)for(int i=0;i<M;i++){
            int a=std::min(i/S,K-2),b=std::min(j/S,K-2);float u=float(i-a*S)/S,v=float(j-b*S)/S;const float* p=&base[a+b*K];
            height[i+j*M]=(p[0]*(1-u)+p[1]*u)*(1-v)+(p[K]*(1-u)+p[K+1]*u)*v+dh[i+j*M]+.0014f;
        }
        for(int j=0;j<M;j++)for(int i=0;i<M;i++){
            int k=i+j*M;float x=cx-half+i*cell,z=cz-half+j*cell;
            float gx=height[k+(i<M-1)]-height[k-(i>0)],gz=height[k+(j<M-1?M:0)]-height[k-(j>0?M:0)];
            skin[k]={{x,height[k],z},norm(V{-gx,2*cell,-gz}),{x,z},{std::min(1.f,damp[k]),std::min(1.f,std::abs(dh[k])*31.f),damp[k]>1.5f?1.f:0.f},Sand};
        }
    }
private:
    std::vector<float> base,height;
    static float hash(int x,int y){uint32_t h=uint32_t(x)*0x8da6b343u^uint32_t(y)*0xd8163841u;h^=h>>13;h*=0x5bd1e995u;h^=h>>15;return float(h>>8u)/16777216.f;}
    static float noise(float x,float y){
        int i=int(floorf(x)),j=int(floorf(y));x-=i;y-=j;x=x*x*(3-2*x);y=y*y*(3-2*y);
        return (hash(i,j)*(1-x)+hash(i+1,j)*x)*(1-y)+(hash(i,j+1)*(1-x)+hash(i+1,j+1)*x)*y;
    }
    template<class Fn> void each(float x,float z,float r,Fn fn){
        int i0=std::max(2,int((x-r-cx+half)/cell)),i1=std::min(M-3,int((x+r-cx+half)/cell)+1);
        int j0=std::max(2,int((z-r-cz+half)/cell)),j1=std::min(M-3,int((z+r-cz+half)/cell)+1);
        for(int j=j0;j<=j1;j++)for(int i=i0;i<=i1;i++)fn(i+j*M,cx-half+i*cell,cz-half+j*cell);
    }
};
}
