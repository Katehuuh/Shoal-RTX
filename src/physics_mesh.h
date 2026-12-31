// Procedural render geometry. Centered in the same local coordinates as each
// collision shape. Rounded box faces include curved bevels to pick up highlights.
#pragma once
namespace shoal::rigid {
constexpr float pi = 3.14159265359f;
constexpr V white{1,1,1}, graphite{.09f,.116f,.155f}, shell{.94f,.953f,.96f}, brass{.93f,.57f,.17f};
constexpr V colors[]={{.97f,.11f,.17f},{1,.44f,.04f},{1,.79f,.06f},{.08f,.75f,.45f},{.04f,.65f,.91f},{.18f,.31f,.96f},{.67f,.18f,.9f},{.98f,.15f,.46f}};
struct Sculpt {
    Mesh mesh;
    bool precision=false;
    template<class F>
    void surface(int cols,int rows,V origin,V color,Material mat,F sample) {
        uint32_t first=uint32_t(mesh.vertices.size());
        for(int j=0;j<=rows;j++) for(int i=0;i<=cols;i++){
            float u=float(i)/cols,v=float(j)/rows;
            auto [p,n]=sample(u,v);
            mesh.vertices.push_back({origin+p,n,{u,v},color,mat});
            if(i<cols&&j<rows){
                uint32_t a=first+j*(cols+1)+i,b=a+cols+1;
                mesh.indices.insert(mesh.indices.end(),{a,b,b+1,a,b+1,a+1});
            }
        }
    }
    void oval(V center,V r,V color,Material mat,int div=20,bool worn=false) {
        auto profile=[=](float u,float v){
            float a=u*(2*pi),b=(v-.5f)*pi;
            V p={cosf(a)*cosf(b),sinf(b),sinf(a)*cosf(b)};
            if(worn) {
                float wiggle=.056f*sinf(4*p.x+3*p.y-2*p.z)+.037f*sinf(6*p.z+1.6f*p.x)+.016f*cosf(13*p.x-4*p.z);
                p=p*(1+wiggle);
                p.y*=1.24f-.24f*p.y*p.y;
                p.x+=.10f*p.z;
            }
            return mul(p,r);
        };
        if(precision)div=div*2;
        surface(div,div/2,center,color,mat,[&](float u,float v){
            V p=profile(u,v);
            V n=norm({p.x/(r.x*r.x),p.y/(r.y*r.y),p.z/(r.z*r.z)});
            if(worn&&v>.01f&&v<.99f) n=norm(cross(profile(u,v+.004f)-profile(u,v-.004f),profile(u+.004f,v)-profile(u-.004f,v)));
            return std::pair{p,n};
        });
    }
    void block(V center,V half,float r,V color,Material mat) {
        V e=half-V{r,r,r};
        // Sample both radiused corners more densely than the flat middle.
        int cuts=precision?6:3;
        auto spacing=[&](float a,float h){
            int steps=2*cuts+1,i=int(.5f+steps*a);
            return i<=cuts?-h+r*(float(i)/cuts):h-r*(float(steps-i)/cuts);
        };
        for(int face=0;face<6;face++) surface(2*cuts+1,2*cuts+1,center,color,mat,[&](float u,float v){
            V p;
            switch(face){
            case 0:p={ half.x,spacing(v,half.y),spacing(u,half.z)};break;
            case 1:p={-half.x,spacing(v,half.y),-spacing(u,half.z)};break;
            case 2:p={spacing(u,half.x), half.y,spacing(v,half.z)};break;
            case 3:p={spacing(u,half.x),-half.y,-spacing(v,half.z)};break;
            case 4:p={spacing(v,half.x), spacing(u,half.y),half.z};break;
            default:p={spacing(v,half.x), -spacing(u,half.y),-half.z};
            }
            V foot={std::clamp(p.x,-e.x,e.x),std::clamp(p.y,-e.y,e.y),std::clamp(p.z,-e.z,e.z)};
            V n=norm(p-foot);
            return std::pair{foot+n*r,n};
        });
    }
    void ring(float major,float minor,V color,Material mat,float y=0) {
        surface(precision?86:64,precision?24:20,{0,y,0},color,mat,[=](float u,float v){
            float a=u*2*pi,b=v*2*pi;
            V d{cosf(a),0,sinf(a)};
            V n=d*cosf(b)+V{0,sinf(b),0};
            return std::pair{d*major+n*minor,n};
        });
    }
    void cylinder(float radius,float h,V center,V color,Material mat,bool capped=true) {
        surface(precision?66:36,1,center,color,mat,[=](float u,float v){
            V n={cosf(u*2*pi),0,sinf(u*2*pi)};
            return std::pair{n*radius+V{0,h*(v-.5f),0},n};
        });
        if(capped)for(float s:{-1.f,1.f})surface(precision?66:36,1,center,color,mat,[=](float u,float v){
            return std::pair{V{cosf(u*2*pi)*radius*v,s*h*.5f,-s*sinf(u*2*pi)*radius*v},V{0,s,0}};
        });
    }
};
constexpr int shardCount=24,ringSlices=29,ringPieces=3*ringSlices;
enum Model { Disk, SmoothBall, Brick, Hoop, Pin, Chrome, Chest, Hips, Head, UpperArm, Forearm, Palm, Thigh, Shin, Boot, Link, Crane, Pail, Crystal, Gel, PalmSection, SplitWood, MirrorBlock, Trefoil, Ember, Pavilion, Halo, Bail, PalmTree, AxeStone, Monkey, DenseForm, Enamel, QuartzRing, QuartzHead, Gumdrop, PrismGlass, BallLens, ColorCube, TideTuft, SandClod, HalfSection, Kindling, WedgeWood, StubWood, CampBlade, CampCobble, Granite, FlatStone, MarbleStone, Reef, LongStone, RoundStone, BeigeStone, SandStone, ChalkPiece, ReefSlab, TidePool, Flint, Core, FirstShard, FirstArc=FirstShard+shardCount, ModelCount=FirstArc+ringPieces };
// A regular tetrahedron with cut-back faces, six bevels and four corner
// caps. Explicit shared positions close the optical volume along every edge.
constexpr float tetraArm=.171f;
inline V tetraPoint(int i){
    return V{(i&1)?1.f:-1.f,(i&2)?1.f:-1.f,(i==0||i==3)?1.f:-1.f}*tetraArm;
}
inline Mesh cutGlass(){
    Mesh m;
    V corner[4][4];
    auto facet=[&](V a,V b,V c){
        V n=norm(cross(b-a,c-a));
        if(dot(n,a+b+c)<0){n=-n;std::swap(b,c);}
        for(V p:{a,b,c}){
            m.indices.push_back(unsigned(m.vertices.size()));
            m.vertices.push_back({p,n,{0,0},white,Glass});
        }
    };
    for(int face=0;face<4;face++){
        V center=tetraPoint(face)*(-1.f/3);
        for(int j=0;j<4;j++)corner[face][j]=(tetraPoint(j)*.963f+center*.037f)*1.23f;
        facet(corner[face][(face+1)%4],corner[face][(face+2)%4],corner[face][(face+3)%4]);
    }
    for(int i=0;i<4;i++){
        facet(corner[(i+1)%4][i],corner[(i+2)%4][i],corner[(i+3)%4][i]);
        for(int j=0;j<i;j++){
            int faces[2],f=0;
            for(int k=0;k<4;k++)if(k!=i&&k!=j)faces[f++]=k;
            V a=corner[faces[0]][i],b=corner[faces[0]][j];
            V c=corner[faces[1]][j],d=corner[faces[1]][i];
            facet(a,b,c);facet(a,c,d);
        }
    }
    return m;
}
constexpr float gelEdge=.207f,gelRadius=.139f;
inline V gelPoint(int k){
    if(k==8)return {};
    return {k&1?gelEdge:-gelEdge,k&2?gelEdge:-gelEdge,k&4?gelEdge:-gelEdge};
}
// One closed wedge of a triangulated hollow shell. The two staggered rings
// share the same vertices so the fragments tile the orb at break time.
struct Wedge {
    V center, points[6];
    explicit Wedge(int i){
        auto site=[](int n,float s){
            float a=(n%6)*pi/3+s*.21f;
            float y=s*(.38f+.098f*sinf(a*2+s));
            float w=sqrtf(1-y*y);
            return V{w*cosf(a),y,w*sinf(a)};
        };
        int k=i/4;
        V upper=site(k,1),lower=site(k,-1),nextUpper=site(k+1,1),nextLower=site(k+1,-1);
        V p[3];
        switch(i%4){
            case 0:p[0]={0,1,0};p[1]=upper;p[2]=nextUpper;break;
            case 1:p[0]=upper;p[1]=nextUpper;p[2]=nextLower;break;
            case 2:p[0]=upper;p[1]=lower;p[2]=nextLower;break;
            default:p[0]={0,-1,0};p[1]=lower;p[2]=nextLower;
        }
        center=(p[0]+p[1]+p[2])*(.30f/3);
        for(int j=0;j<6;j++)points[j]=(p[j%3]*(j<3?.323f:.277f)-center)*.973f;
    }
    Mesh surface() const {
        Mesh mesh;
        auto face=[&](V a,V b,V c){
            V n=norm(cross(b-a,c-a));
            if(dot(n,a)<0){std::swap(b,c);n=-n;}
            uint32_t first=uint32_t(mesh.vertices.size());
            for(V corner:{a,b,c})mesh.vertices.push_back({corner,n,{},white,Glass});
            mesh.indices.insert(mesh.indices.end(),{first,first+1,first+2});
        };
        face(points[0],points[1],points[2]);
        face(points[3],points[4],points[5]);
        for(int k=0;k<3;k++){
            int l=(k+1)%3;
            face(points[k],points[l],points[l+3]);
            face(points[k],points[l+3],points[k+3]);
        }
        return mesh;
    }
};
constexpr V peg={-2.85f,0,-.72f};
constexpr float R=.385f,r=.097f;
// Irregular, matched fracture planes for a glass torus. The mesh remains
// circular between breaks. Each segment gets its own collision hull.
struct GlassArc {
    int index;
    V center;
    // The seams meet across neighbouring sectors. Vary both the angle of
    // the cut through the tube and the angle around the whole ring.
    static float boundary(int i){
        float t=float(i)*2*pi/ringSlices;
        return t+.046f*sinf(9*t)+.033f*cosf(5*t);
    }
    void position(float x,float v,float radius,V& point,V& normal,V& along,V& axial)const{
        int k=index/3,sector=index%3;
        float start=boundary(k),end=boundary(k+1);
        float s=start+(end-start)*x;
        auto split=[&](int side){
            float phi=2*pi*side/3;
            return phi+.461f*sinf(5*s+.8f)+.206f*cosf(7*s+phi);
        };
        float a=split(sector)+(split(sector+1)-split(sector))*v;
        auto drift=[&](float a0){return .033f*sinf(a+3.1f*a0)+.009f*cosf(8*a0+2*a);};
        float angle=s+radius*(drift(start)*(1-x)+drift(end)*x);
        V outward{cosf(angle),0,sinf(angle)},y{0,1,0};
        normal=outward*cosf(a)+y*sinf(a);
        along=-outward*sinf(a)+y*cosf(a);
        axial={-sinf(angle),0,cosf(angle)};
        point=outward*R+normal*(r*radius);
    }
    explicit GlassArc(int i):index(i){
        V a,b,c;position(.5f,.5f,.51f,center,a,b,c);
    }
    Mesh surface() const {
        Sculpt s;
        auto facet=[&](float x,float a,float radius,int mode,int sign){
            V q,n,edge,axis;position(x,a,radius,q,n,edge,axis);
            V N=mode==1?axis*float(sign):mode==2?edge*float(sign):n;
            return std::pair{(q-center)*.944f,N};
        };
        s.surface(5,9,{},white,Glass,[&](float u,float v){return facet(u,v,1,0,1);});
        for(int side=0;side<2;side++){
            int sign=side?1:-1;
            s.surface(9,2,{},white,Glass,[&](float u,float v){return facet(float(side),u,v,1,sign);});
            s.surface(5,2,{},white,Glass,[&](float u,float v){return facet(u,float(side),v,2,sign);});
        }
        return std::move(s.mesh);
    }
};
constexpr int staveCount=22;
constexpr float staveRadius=.416f, staveDepth=.024f, staveHeight=.458f, handleHeight=.439f;
inline V staveHalf(){return {staveRadius*tanf(pi/staveCount),staveHeight,staveDepth};}
inline V staveAxis(int i){float a=2*pi*i/staveCount;return {sinf(a),0,cosf(a)};}
constexpr V blockSize={.641f,.113f,.207f};
constexpr V diskSize={.155f,.00792f,.138f};
constexpr V suitSize[]={{.219f,.234f,.131f},{.189f,.099f,.119f},{.153f,.163f,.147f},{.079f,.155f,.087f},{.073f,.135f,.075f},{.07f,.076f,.068f},{.091f,.213f,.112f},{.082f,.185f,.091f},{.093f,.068f,.152f}};
#include "rig_geometry.h"
#include "wood_stock.inl"
inline Mesh makeModel(Model m) {
    if(m==Kindling)return tinderLeaf();
    if(m==PalmSection||m==HalfSection||m==SplitWood||m==WedgeWood||m==StubWood)return firewood(m);
    if(m==CampBlade||m==CampCobble)return campStone(m==CampBlade);
    if(m>=FirstArc)return GlassArc(m-FirstArc).surface();
    if(m>=FirstShard)return Wedge(m-FirstShard).surface();
    if(m==Disk){
        // A water-worn plate of shale with a broad face, asymmetric
        // shoulders and thin chipped edges. Sample its actual surface
        // when constructing the collision hull.
        Sculpt rock;
        auto at=[](float u,float v){
            float phi=u*2*pi,e=(v-.5f)*pi;
            float a=cosf(phi),b=sinf(phi),q=cosf(e);
            auto squash=[](float z,float r){return copysignf(powf(fabsf(z),r),z);};
            V p{squash(a*q,.724f),squash(sinf(e),.593f),squash(b*q,.788f)};
            float r=1+.031f*sinf(4*p.x+4*p.z)+.043f*cosf(5.83f*p.x-3*p.z)+.012f*sinf(17.f*p.z+8.f*p.x);
            float rim=expf(-4.27f*p.y*p.y);
            float chip=powf(std::max(.0f,sinf(23*p.x+6*p.z)*cosf(27*p.z+21*p.x)),3.f);
            p.x+=.094f*p.z+.054f*(p.z*p.z-.3f);
            p.x*=r-.034f*chip*rim;
            p.z*=r-.027f*chip*rim;
            p.y*=1.f+.061f*sinf(3.71f*p.x+1.6f*p.z)+.033f*cosf(5.3f*p.z-5.67f*p.x)-.24f*chip*rim;
            p.y+=.036f*sinf(5.f*p.z+1.29f*p.x)-.061f*p.z;
            return mul(p,diskSize);
        };
        rock.surface(156,76,{},white,Slate,[&](float u,float v){
            V n=norm(cross(at(u,v+.0008f)-at(u,v-.0008f),at(u+.0008f,v)-at(u-.0008f,v)));
            if(v<.002f||v>.998f)n={0,v<.5f?-1.f:1.f,0};
            return std::pair{at(u,v),n};
        });
        return std::move(rock.mesh);
    }
    if(m==Flint||m==Core){
        // A river-worn nodule. A fresh irregular plane cuts the left
        // shoulder away when the stone meets the anvil.
        Sculpt rock;
        auto at=[&](float u,float v){
            float phi=u*2*pi,e=(v-.5f)*pi;
            float x=cosf(phi)*cosf(e),y=sinf(e),z=sinf(phi)*cosf(e);
            auto squash=[](float z,float r){return copysignf(powf(fabsf(z),r),z);};
            V p{squash(x,.776f),squash(y,.759f),squash(z,.759f)};
            float r=1+.088f*sinf(4*p.x+2.17f*p.y+2.53f*p.z)-.046f*cosf(4.731f*p.x-4*p.y)
                     +.0173f*sinf(17.f*p.z+8.f*p.x-8.5f*p.y)+.0091f*sinf(x*31.71f-25.91f*y+12.14f*z);
            p.x+=.097f*p.y+.058f*(p.z*p.z-.3f);
            p.z-=.133f*p.x*p.y;
            p=mul(p*r,{.188f,.227f,.113f});
            if(m==Core){
                float s=-.071f+.021f*sinf(y*4.19f+z*2.7f)+.037f*y*y+.011f*cosf(14*y+z*9.13f);
                p.x=std::max(s,p.x);
            }
            return p;
        };
        rock.surface(164,139,{},{.763f,.773f,.779f},Chert,[&](float u,float v){
            V n=norm(cross(at(u,v+.00039f)-at(u,v-.00039f),at(u+.00039f,v)-at(u-.00039f,v)));
            if(v<.001f||v>.999f)n={0,v<.5f?-1.f:1.f,0};
            return std::pair{at(u,v),n};
        });
        return std::move(rock.mesh);
    }
    if(m==MarbleStone){
        // A water-worn granite boulder with a split mineral vein. The crack
        // changes the surface as well as the reflectance of the stone.
        Sculpt rock;
        auto at=[](float u,float v){
            float azimuth=u*(2*pi),lat=(v-.5f)*pi;
            V d{cosf(azimuth)*cosf(lat),sinf(lat),sinf(azimuth)*cosf(lat)};
            float field=d.x-.16f*d.y+.031f*sinf(9*d.z+3*d.y)+.018f*sinf(22*d.y-d.z*12);
            float seam=expf(-fabsf(field+.087f)*32.f);
            V q{armor::spow(d.x,.72f),armor::spow(d.y,.73f),armor::spow(d.z,.69f)};
            float r=.997f+.058f*sinf(4*d.x+2*d.y)*cosf(4*d.z-3*d.x)+.026f*sinf(6*d.y+d.z*7+d.x*3);
            r+=.009f*cosf(15*d.z+14*d.y-18*d.x)+.008f*sinf(21*d.x-8*d.y+7*d.z)-.112f*seam;
            q.y+=q.x*.075f-q.z*.18f;
            q.z+=q.x*.12f;
            return mul(q,{.184f,.115f,.135f})*r;
        };
        rock.surface(164,96,{},{.62f,.574f,.517f},Rock,[&](float u,float v){
            V n=norm(cross(at(u,v+.00025f)-at(u,v-.00025f),at(u+.00025f,v)-at(u-.00025f,v)));
            if(v<.002f||v>.998f)n={0,v<.5f?-1.f:1.f,0};
            return std::pair{at(u,v),n};
        });
        for(auto& x:rock.mesh.vertices){
            float f=x.pos.x-.155f*x.pos.y+.005f*sinf(84*x.pos.z+29*x.pos.y)+.016f;
            x.color=x.color*(.97f-.75f*expf(-fabsf(f)*196.f));
        }
        return std::move(rock.mesh);
    }
    if(m==TidePool){
        // A largely level lava block with a raised lip and two shallow
        // pockets where material can collect.
        Sculpt rock;
        auto at=[](float u,float v){
            float azimuth=2*pi*u,lat=(v-.5f)*pi;
            V d{cosf(azimuth)*cosf(lat),sinf(lat),sinf(azimuth)*cosf(lat)};
            V q{armor::spow(d.x,.639f),armor::spow(d.y,.558f),armor::spow(d.z,.692f)};
            q.z+=.061f*q.x-.042f*q.y;
            float warp=1.f+.042f*sinf(4.18f*q.x+8.77f*q.z)+.037f*cosf(2.07f*q.x+6.436f*q.z)
                      +.012f*sinf(15.41f*q.z-18.7f*q.x+9.52f*q.y);
            float rim=std::max(0.f,d.y);
            float bowl=expf(-4.3f*q.x*q.x-4.1f*q.z*q.z)+.47f*expf(-18*(q.x-.32f)*(q.x-.32f)-9.52f*(q.z+.316f)*(q.z+.316f));
            float crag=.032f*cosf(11.9f*q.x+7.82f*q.z)*sinf(10.73f*q.z-3.1f*q.x);
            return V{q.x*.187f*warp,(q.y-.31f*bowl*rim+crag*rim)*.098f,q.z*.168f*warp};
        };
        rock.surface(188,108,{},{.516f,.451f,.397f},Rock,[&](float u,float v){
            V n=norm(cross(at(u,v+.00018f)-at(u,v-.00018f),at(u+.00018f,v)-at(u-.00018f,v)));
            if(v<.002f||v>.998f)n={0,v<.5f?-1.f:1.f,0};
            return std::pair{at(u,v),n};
        });
        return std::move(rock.mesh);
    }
    if(m==ChalkPiece||m==ReefSlab){
        // A pale, angular limestone fragment and a low weathered slab.
        // Extract the collision hull from these same displaced vertices.
        Sculpt rock;
        bool plate=m==ReefSlab;
        auto at=[&](float u,float v){
            float azimuth=2*pi*u,lat=(v-.5f)*pi;
            V d{cosf(azimuth)*cosf(lat),sinf(lat),sinf(azimuth)*cosf(lat)};
            float k=plate?.671f:.623f;
            V q{armor::spow(d.x,k),armor::spow(d.y,k+.033f),armor::spow(d.z,k)};
            float f=d.x+.169f*d.y-.29f*d.z+.038f*sinf(9*d.z+6*d.y)+.018f*sinf(22*d.y+16*d.z);
            float seam=plate?expf(-fabsf(f-.273f)*23.2f):0.f;
            float radius=.992f+.071f*cosf(4*d.x+2.72f*d.y)*sinf(3.1f*d.z-1.11f*d.y)
                       +.028f*sinf(5*d.y+d.z*7+d.x*3)-.14f*seam;
            radius+=.009f*cosf(15*d.z+14*d.y-18*d.x)+.008f*sinf(21*d.x-8*d.y+7*d.z);
            q.z+=q.y*(plate?.033f:.102f)+q.x*.063f;
            q.y+=q.x*.034f-q.z*.041f;
            if(plate)q.y+=.038f*sinf(7.7f*q.x)*cosf(5.77f*q.z);
            else q.x-=.113f*q.y+.083f*q.z;
            return mul(q,plate?V{.222f,.084f,.137f}:V{.144f,.087f,.118f})*radius;
        };
        V tint=plate?V{.576f,.537f,.493f}:V{.792f,.754f,.683f};
        rock.surface(154,80,{},tint,Rock,[&](float u,float v){
            V n=norm(cross(at(u,v+.00025f)-at(u,v-.00025f),at(u+.00025f,v)-at(u-.00025f,v)));
            if(v<.002f||v>.998f)n={0,v<.5f?-1.f:1.f,0};
            return std::pair{at(u,v),n};
        });
        if(plate)for(auto& x:rock.mesh.vertices){
            float f=x.pos.x+.414f*x.pos.y-.446f*x.pos.z+.0041f*sinf(87*x.pos.y+57*x.pos.z)-.047f;
            x.color=x.color*(1.f-.82f*expf(-fabsf(f)*163.f));
        }
        return std::move(rock.mesh);
    }
    if(m>=Granite)return stoneScan(m-Granite);
    Sculpt s;
    s.precision=m>=Chest&&m<=Boot;
    switch(m) {
    case AxeStone:{
        // A flaked stone with a bevelled, chipped edge and a thick palm rest.
        auto point=[](float u,float v){
            // A broad butt, one scalloped ridge and a curved cutting bed.
            // Several conchoidal scars terminate at the same leading edge.
            float a=u*2*pi,b=(v-.5f)*pi;
            float x=sinf(b),z=std::max(0.f,cosf(b));
            float arc=sinf(a),side=cosf(a);
            float small=sinf(x*31.1f+7.13f*arc)*cosf(18.f*side-7.f*x);
            float rad=.99f+.063f*sinf(x*8.46f+4.4f*side)+.028f*small+.018f*cosf(39.f*x-11.f*arc);
            float end=std::max(.0f,1.f-x*x);
            float crown=powf(end,.57f)*(.968f+.124f*x);
            float bevel=.021f*expf(-19.1f*(x-.03f)*(x-.03f))*std::max(arc,0.f);
            float belly=1.f-.463f*std::max(arc,0.f);
            float h=.119f*crown*belly*armor::spow(arc,.884f)*rad;
            h+=.051f*x*x-.041f-.003f*x+.013f*sinf(9.1f*x)*z-bevel;
            float edge=.26f+.74f*(1.f+x)*.5f;
            float ridge=.016f*sinf(x*5.36f)+.013f*arc;
            float width=.079f*armor::spow(side,.656f)*powf(end,.51f)*edge*rad;
            float face=std::min(1.f,fabsf(arc-.229f*x-.13f));
            width*=1.24f-.581f*face;
            float knap=fmaxf(0.f,1.f-4.3f*fabsf(x-.26f*arc+.14f));
            float cut=knap*knap*fmaxf(0.f,-side);
            return V{.244f*x+.0041f*small*z,h,width+ridge*z+.024f*cut*z};
        };
        s.surface(108,142,{},{.726f,.712f,.678f},Chert,[&](float u,float v){
            V n=norm(cross(point(u+.00025f,v)-point(u-.00025f,v),point(u,v+.00025f)-point(u,v-.00025f)));
            if(v<.002f||v>.998f)n={v<.5f?-1.f:1.f,0,0};
            return std::pair{point(u,v),n};
        });
        break;
    }
    case ColorCube:s.block({},{.219f,.219f,.219f},.011f,white,Paint);break;
    case MirrorBlock:s.block({},{.384f,.384f,.384f},.007f,white,Metal);break;
    case Ember:s.oval({},{.216f,.216f,.216f},white,Glow,38);break;
    case Trefoil:{
        auto curve=[](float a){return .124f*V{sinf(a)+2*sinf(2*a),cosf(a)-2*cosf(2*a),-1.6f*sinf(3*a)};};
        s.surface(156,16,{},white,Metal,[&](float u,float v){
            float a=u*2*pi,b=v*2*pi;
            V tangent=norm(curve(a+.001f)-curve(a-.001f));
            V N=norm(cross(tangent,V{0,0,1})),B=cross(tangent,N);
            V q=N*cosf(b)+B*sinf(b);
            return std::pair{curve(a)+q*.066f,q};
        });break;
    }
    case Disk:break; // Built above with its own rim profile.
    case SandClod:{
        s.oval({},{.108f,.102f,.106f},{.781f,.698f,.536f},PackedSand,50);
        auto& v=s.mesh.vertices;
        for(auto& q:v){
            V n=q.normal;
            float jag=.011f*sinf(n.x*33.f+n.y*5.f)*cosf(n.y*24.f-n.z*8.14f)
                     +.017f*cosf(n.z*5.f+n.x*12.f+n.y*9.38f);
            q.pos=q.pos*(1+jag);
        }
        break;
    }
    case TideTuft:{
        // A dense ball of short, interleaved fibres. Each tuft is a
        // tapered strip with a seed at its tip and a darker root.
        s.oval({},{.085f,.085f,.085f},{.207f,.196f,.109f},Fibre,36);
        uint32_t seed=319112u;
        auto sample=[&](){seed=1664525u*seed+1013904223u;return (seed>>8u)*(1.f/16777216.f);};
        auto& mesh=s.mesh;
        constexpr int strands=23940;
        mesh.vertices.reserve(strands*7+4980);mesh.indices.reserve(strands*12+10120);
        for(int j=0;j<strands;j++){
            float y=2.f*(j+sample())/strands-1;
            float a=j*2.39996323f+sample()*.0137f;
            float r=sqrtf(std::max(0.f,1.f-y*y));
            V N{cosf(a)*r,y,sinf(a)*r};
            V A{-sinf(a),0,cosf(a)},B=cross(N,A);
            float shade=sample();
            V dye=V{.571f+.227f*shade,.449f+.189f*shade,.307f+.147f*shade}*(.41f+.67f*sample());
            V root=N*.088f;
            float bend=sample()*2*pi;
            float turn=sample()*2*pi;
            V side=A*cosf(turn)+B*sinf(turn);
            V lever=(A*sinf(bend)+B*cosf(bend))*(.0037f+.013f*sample());
            V tip=N*(.101f+.016f*sample()+.019f*sample()*sample())+lever;
            V mid=(root+tip)*.5f+.33f*lever;
            float w=.00059f+.00061f*sample();
            V dark=dye*.31f;
            uint32_t v=uint32_t(mesh.vertices.size());
            mesh.vertices.push_back({root-side*w,N,{},dark,Fibre});
            mesh.vertices.push_back({root+side*w,N,{},dark,Fibre});
            mesh.vertices.push_back({mid-side*w,N,{},dye,Fibre});
            mesh.vertices.push_back({mid+side*w,N,{},dye,Fibre});
            mesh.vertices.push_back({tip-side*w*.55f,norm(N-side*.4f),{},dye*1.41f,Fibre});
            mesh.vertices.push_back({tip+side*w*.55f,norm(N+side*.4f),{},dye*1.41f,Fibre});
            mesh.indices.insert(mesh.indices.end(),{v,v+2,v+1,v+2,v+3,v+1,v+2,v+4,v+3,v+4,v+5,v+3});
        }
        break;
    }
    case SmoothBall:s.oval({},{.235f,.235f,.235f},white,Paint,32);break;
    case Chrome:s.oval({},{.235f,.235f,.235f},white,Metal,40);break;
    case Crystal:s.oval({},{1,1,1},white,Glass,64);break;
    case Gel:s.block({},white*(gelEdge+gelRadius),gelRadius,white,Paint);break;
    case Gumdrop:s.block({},white*(gelEdge+gelRadius),.032f,white,Glass);break;
    case PrismGlass:return cutGlass();
    case BallLens:s.oval({},{.235f,.235f,.235f},white,Glass,52);break;
    case Brick:s.block({},blockSize,.024f,white,Maple);break;
    case Hoop:s.ring(R,r,white,Satin);break;
    case Halo:s.ring(R,r,white,Glow);break;
    case Pavilion:case PalmTree:case DenseForm:break;
    case Monkey:case Enamel:case QuartzHead:{
        auto figure=readPack("palace/testshape.mesh");
        for(auto& q:figure.vertices)q.mat=m==Monkey?Metal:m==Enamel?Paint:Glass;
        return figure;
    }
    case QuartzRing:s.ring(R,r,white,Glass);break;
    case Bail:{
        s.surface(74,10,{},white,Metal,[&](float u,float v){
            float a=u*pi,b=v*2*pi;
            V d{cosf(a),sinf(a),0};
            V n=d*cosf(b)+V{0,0,sinf(b)};
            return std::pair{d*.479f+n*.0105f,n};
        });
        for(float side:{-1.f,1.f}){
            s.oval({side*.462f,0,0},{.031f,.022f,.022f},{.65f,.56f,.422f},Metal,16);
        }
        break;
    }
    case Pin:
        s.cylinder(.071f,2.52f,{0,1.26f,0},shell,Metal);
        s.cylinder(.485f,.072f,{0,.036f,0},graphite,Metal);
        s.ring(.44f,.018f,brass,Metal,.068f);
        s.cylinder(.081f,.094f,{0,2.48f,0},brass,Metal);
        s.oval({0,2.524f,0},{.08f,.035f,.08f},brass,Metal);
        break;
    case Crane:
        s.block({-1.36f,.075f,0},{1.51f,.075f,.096f},.018f,{.38f,.25f,.19f},Wood);
        for(float x:{-2.27f,-.2f,.082f})
            s.block({x,.075f,0},{.042f,.086f,.104f},.008f,brass,Metal);
        break;
    case Pail: {
        s.cylinder(.401f,.052f,{0,-staveHeight+.03f,0},{.557f,.457f,.404f},Stave);
        for(int i=0;i<staveCount;i++){
            V radial=staveAxis(i), tangent=cross({0,1,0},radial);
            auto turn=[&](V a){return tangent*a.x+V{0,a.y,0}+radial*a.z;};
            auto start=s.mesh.vertices.size();
            s.block({},staveHalf(),.0038f,V{.571f,.498f,.459f}*(.911f+.141f*sinf(i*8.01f)),Stave);
            for(size_t k=start;k<s.mesh.vertices.size();k++){
                Vertex& pt=s.mesh.vertices[k];
                pt.pos=turn(pt.pos)+radial*staveRadius;
                pt.normal=turn(pt.normal);
                float taper=1.f+.061f*pt.pos.y;
                pt.pos.x*=taper;pt.pos.z*=taper;
                pt.normal=norm(pt.normal-V{0,.0254f*dot(pt.normal,radial),0});
            }
            if(!(i%2))for(float height:{-.413f,.413f})
                s.oval(radial*(.451f+.026f*height)+V{0,height,0},{.008f,.008f,.008f},{.409f,.361f,.323f},Brushed,10);
        }
        V iron{.381f,.336f,.311f};
        for(float h:{-.413f,.413f}){
            float radius=.45f+.026f*h;
            s.cylinder(radius,.085f,{0,h,0},iron,Brushed,false);
            for(float dh:{-.041f,.041f})s.ring(radius,.0039f,iron,Brushed,h+dh);
        }
        for(float side:{-1.f,1.f}){
            s.block({side*.456f,.444f,0},{.0085f,.088f,.061f},.006f,iron,Brushed);
            s.oval({side*.461f,.528f,0},{.013f,.018f,.059f},iron,Brushed,18);
            s.oval({side*.462f,.48f,0},{.01f,.021f,.02f},{.22f,.211f,.202f},Brushed,16);
        }
        s.ring(.447f,.014f,iron,Brushed,staveHeight);
        break;
    }
    case Link:
        s.oval({},{.083f,.083f,.083f},white,Metal,16); break;
    default:armor::build(s,m);break;
    }
    return std::move(s.mesh);
}
} // namespace shoal::rigid
