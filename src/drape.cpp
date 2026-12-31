#include "drape.h"
#include <stdexcept>

namespace shoal {
void Drape::init(Mesh& mesh,int number){
    surface=&mesh.vertices;slot=number;
    if(surface->size()<points)throw std::runtime_error("Incomplete textile");
    weighted=(surface->front().mat&256u)!=0;
    start.resize(points);inv.resize(points);
    for(int i=0;i<points;i++){
        start[i]=(*surface)[i].pos;
        inv[i]=i>=rows*stride?0.f:i<stride?.57f:1.f;
    }
    auto join=[&](int a,int b,float stiffness){
        if(!inv[a]&&!inv[b])return;
        float d=len(start[a]-start[b]);
        if(d>1.e-6f)links.push_back({uint16_t(a),uint16_t(b),d,stiffness/(inv[a]+inv[b])});
    };
    for(int y=0;y<=rows;y++)for(int x=0;x<=cols;x++){
        int i=y*stride+x;
        if(x)join(i-1,i,.992f);
        if(y)join(i-stride,i,.995f);
        if(x&&y){
            join(i-stride-1,i,.519f);
            join(i-stride,i-1,.519f);
        }
        if(x>=2)join(i-2,i,.201f);
        if(y>=2)join(i-stride*2,i,.188f);
        if(weighted){
            // Distances over several rows transmit tension into the
            // heading before the next projectile arrives.
            if(y>=7)join(i-stride*7,i,.449f);
            if(y>=21)join(i-stride*21,i,.267f);
            if(x>=7)join(i-7,i,.054f);
        }
    }
    contacts.reserve(24);
    reset();
}
void Drape::reset(){
    peak=0;impacts=tickCount=0;old=now=start;
    refresh();
}
void Drape::refresh(){
    for(int j=0;j<=rows;j++)for(int i=0;i<=cols;i++){
        int k=j*stride+i;
        V a=now[k+(i<cols?1:0)]-now[k-(i?1:0)];
        V b=now[k+(j<rows?stride:0)]-now[k-(j?stride:0)];
        V normal=norm(cross(b,a));
        auto& v=(*surface)[k];
        v.pos=now[k];
        if(len(normal)>.91f)v.normal=normal;
        if((v.mat&256u)&&dot(a,a)>1.e-10f)v.color=-norm(a);
    }
    ++version;
}
void Drape::project(FabricContact& c,float scale,float dt,bool feedback,Physics& physics){
    V center=c.p/scale;
    float radius=c.radius/scale+.018f;
    float r2=radius*radius;
    V sum{};
    int n=0;
    for(int j=0;j<points-stride;j++){
        V dir=now[j]-center;
        if(fabsf(dir.z)>radius||fabsf(dir.y)>radius)continue;
        float l=dot(dir,dir);
        if(l>=r2)continue;
        float d=sqrtf(l);
        V normal=d>1.e-5f?dir/d:V{-1,0,0};
        V dx=normal*((radius-d)*.876f);
        now[j]=now[j]+dx;
        if(feedback){
            V relative=(now[j]-old[j])-c.v*(dt/scale);
            V slide=relative-normal*dot(normal,relative);
            old[j]=old[j]+slide*.195f;
            sum=sum+dx;
            ++n;
        }
    }
    if(n&&feedback){
        V reaction=-sum*((weighted?.00904f:.00331f)*scale/dt);
        float speed=len(reaction);
        float limit=c.mass*(weighted?(.293f+.217f*len(c.v)):(.225f+.123f*len(c.v)));
        if(speed>limit)reaction=reaction*(limit/speed);
        if(speed>.002f)physics.push(c.id,reaction,c.p);
        if(speed>.033f)++impacts;
    }
}
void Drape::tick(float dt,float scale,Physics& physics){
    if(!surface)return;
    ++tickCount;
    physics.clothContacts(scale,contacts);
    const float t=tickCount*dt;
    for(int i=0;i<points-stride;i++){
        V q=now[i],v=(q-old[i])*(weighted?.97f:.977f);
        const V& rest=start[i];
        float f=i/float(points);
        float wind=.387f*sinf(.823f*t+3.515f*rest.z+.59f*rest.y)+.361f*cosf(.98f*t+rest.z*4.113f);
        V force={(1-f)*wind,-9.81f/scale,0};
        // A weak crease memory keeps the folds, without pinning the hem.
        V crease=rest-q;
        force=force+(weighted?V{crease.x*6.86f,0,crease.z*8.15f}:V{crease.x*3.1f,0,crease.z*4.6f});
        old[i]=q;
        now[i]=q+v+force*(dt*dt);
    }
    const float lower=std::min(start.front().z,start[stride-1].z)-.031f;
    const float upper=std::max(start.front().z,start[stride-1].z)+.031f;
    // Alternate sweep direction to reduce bias under gravity.
    for(int pass=0;pass<6;pass++){
        int n=int(links.size());
        for(int k=0;k<n;k++){
            const Strand& e=links[(pass&1)?n-1-k:k];
            V q=now[e.i]-now[e.j];
            float l=sqrtf(dot(q,q)+1.e-16f);
            V correction=q*((e.rest/l-1)*e.weight);
            now[e.i]=now[e.i]+correction*inv[e.i];
            now[e.j]=now[e.j]-correction*inv[e.j];
        }
        for(auto& c:contacts)project(c,scale,dt,pass==0,physics);
        for(int i=0;i<points-stride;i++){
            // Paving, jambs and the back wall.
            V& q=now[i];
            q.y=std::max(.011f,q.y);
            q.z=std::clamp(q.z,lower,upper);
            q.x=std::clamp(q.x,-4.915f,-.63f);
        }
    }
    for(int i=0;i<points;i++)peak=std::max(peak,fabsf(now[i].x-start[i].x));
    refresh();
}
}
