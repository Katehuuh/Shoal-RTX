#pragma once
#include "strand.h"
#include <DirectXMath.h>
#include <vector>
#include <string>
#include <cstdint>
#include <cmath>
#include <algorithm>
namespace shoal {
using V=DirectX::XMFLOAT3;
using V2=DirectX::XMFLOAT2;
using Q=DirectX::XMFLOAT4;
using M=DirectX::XMFLOAT4X4;
inline V operator+(V a,V b){ return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline V operator-(V a,V b){ return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline V operator-(V a){return {-a.x,-a.y,-a.z};}
inline V operator*(V a,float k){return {a.x*k,a.y*k,a.z*k};}
inline V operator*(float k,V a){return a*k;}
inline V operator/(V a,float k){return a*(1.f/k);}
inline V mul(V a,V b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float len(V a){return sqrtf(dot(a,a));}
inline V norm(V a){return a/std::max(len(a),1.e-8f);}
inline M pose(V pos,Q rot={0,0,0,1},V scale={1,1,1}){
 using namespace DirectX; M r; XMStoreFloat4x4(&r,XMMatrixScaling(scale.x,scale.y,scale.z)*XMMatrixRotationQuaternion(XMLoadFloat4(&rot))*XMMatrixTranslation(pos.x,pos.y,pos.z));return r;
}
// All input colors are sRGB [0,1]. Ground nominally meets water at z=2.
// Reference height for distant scenery and initialization. Changes through Coast.
inline float baseY(float x,float z){
 float h=(2.f-z)*.108f + .12f*sinf(.68f*x+.18f*z)+.045f*sinf(1.11f*z-.45f*x);
 return h+.022f*sinf(x*3.25f+z*2.35f)+.024f*cosf(z*4.2f+.5f*x);
}
enum Material : uint32_t { Plain=0,Rock=1,Bark=2,Leaf=3,Stone=4,Wood=5,Metal=6,Paint=7,Marble=8,Cloth=9,Glow=10,Sand=11,Ocean=12,Island=13,Glass=14,Brocade=17,Quartz=18,Linen=19,Brushed=20,Oak=21,Matt=22,Visor=23,Fresh=24,Chert=25,Stave=26,Maple=27,Slate=28,Satin=29,Fibre=30,PackedSand=31 };
// Packed atrium geometry uses color as a tangent and bit 7 for its handedness.
constexpr unsigned palaceFirst=32;
constexpr float palaceScale=2.2f;
inline float galleryScale(int layout){
    return (layout>=1&&layout<=4)?1.f:palaceScale;
}
struct Vertex { V pos, normal; V2 uv; V color; uint32_t mat; };
struct Mesh { std::vector<Vertex> vertices; std::vector<uint32_t> indices; bool deformable=false,wind=false; };
// A 2.4 metre height map follows one moving rock. The rasterisation
// samples the uppermost visible triangle in a vertical column. Sand can
// fall over the edge or bridge small pits by direct grain contacts.
struct StoneCatchment {
    static constexpr int side=256;
    static constexpr float width=2.4f;
    std::vector<float> surface;
    std::vector<V> points;
    V lower{},position{};
    Q turn{};
    unsigned generation=0,emit=0;
    int id=-1;
    float scale=1;
    V source{};
    void track(int body,float size){
        id=body;scale=size;surface.clear();emit=0;generation++;
    }
    void rebuild(const Mesh& mesh,V p,Q rot){
        using namespace DirectX;
        if(!surface.empty()&&len(p-position)<.00073f&&
           std::abs(rot.x-turn.x)+std::abs(rot.y-turn.y)+std::abs(rot.z-turn.z)+std::abs(rot.w-turn.w)<.001f)return;
        position=p;turn=rot;
        lower={p.x-.5f*width,p.z-.5f*width,1.f/width};
        surface.assign(side*side,-20.f);
        points.resize(mesh.vertices.size());
        M matrix=pose(p,rot,{scale,scale,scale});
        auto m=XMLoadFloat4x4(&matrix);
        for(size_t i=0;i<points.size();++i){
            V q;
            XMStoreFloat3(&q,XMVector3TransformCoord(XMLoadFloat3(&mesh.vertices[i].pos),m));
            points[i]={(q.x-lower.x)*(side/width)-.5f,q.y,(q.z-lower.y)*(side/width)-.5f};
        }
        for(size_t t=0;t+2<mesh.indices.size();t+=3){
            V a=points[mesh.indices[t]],b=points[mesh.indices[t+1]],c=points[mesh.indices[t+2]];
            int x0=std::max(0,int(ceilf(std::min({a.x,b.x,c.x}))));
            int x1=std::min(side-1,int(floorf(std::max({a.x,b.x,c.x}))));
            int z0=std::max(0,int(ceilf(std::min({a.z,b.z,c.z}))));
            int z1=std::min(side-1,int(floorf(std::max({a.z,b.z,c.z}))));
            b=b-a;c=c-a;
            float d=b.x*c.z-b.z*c.x;
            if(std::abs(d)<.00001f)continue;
            for(int j=z0;j<=z1;j++)for(int i=x0;i<=x1;i++){
                float u=((i-a.x)*c.z-(j-a.z)*c.x)/d;
                float v=((j-a.z)*b.x-(i-a.x)*b.z)/d;
                if(u<-.00001f||v<-.00001f||u+v>1.00001f)continue;
                auto& cell=surface[i+j*side];
                cell=std::max(cell,a.y+u*b.y+v*c.y);
            }
        }
        ++generation;
    }
    float at(V q)const{
        int i=int(floorf((q.x-lower.x)*(side/width))),j=int(floorf((q.z-lower.y)*(side/width)));
        return surface.empty()||unsigned(i)>=side||unsigned(j)>=side?-20.f:surface[i+j*side];
    }
};
struct Draw { int mesh; M world; V tint{1,1,1}; float param=0; const std::vector<Vertex>* flex=nullptr; };
struct Collider { V center; V radii; }; // approximate ellipsoid
struct Scenery {
    Mesh mesh,tree;
    std::vector<Collider> rocks;
    V palmLow{},palmMid{},palmHigh{},fernLow{},fernMid{},fernHigh{};
};
Scenery islandGrove(int site);
Mesh readPack(const std::string& path);
Mesh stoneScan(int i);
Mesh residence();
Mesh summitRoom();
Mesh fabricMesh(int width,int height);
Mesh pinMesh();
Scenery landscape(bool hall,bool bare=false,bool cove=false); // hall floor y=0, any invisible ground supplied by physics
struct Coast {
 virtual float ground(float x,float z)const=0;
 virtual float originalBed(float x,float z)const{return baseY(x,z);}
 virtual void copyBed(float* output,int size)const=0;
 virtual float sea(float x,float z)const=0;
 virtual void imprint(float x,float z,float radius,float depth)=0; // positive depth digs
 virtual void splash(float x,float z,float radius,float strength)=0; // in m/s
 virtual void obstacle(V center,V halfExtents)=0;
 virtual ~Coast()=default;
};
enum ThrowType { Pebble, Ball, Box, Torus, Doll, GlassBall, ShardBall, Jelly, PrismThrow, TypeCount };
// What a contact sounds like, and the steady sounds around the listener.
enum SoundKind { StoneSound,WaterSound,GlassSound,WoodSound,SandSound,MetalSound,FigureSound,ShatterSound,ToySound,BoomSound,CrackSound };
struct Ambience { float fire=0,sand=0,pour=0,under=0,storm=0,swim=0,gust=0,creak=0; };
enum class Prop { Stone,Tool,Sphere,Mirror,Brick,Torus,Glass,Steel,Timber,WoodChip,ChromeBox,Special,Coal,Granite,FallenStone,SmoothBoulder,WornStone,Oblong,BlackBoulder,Palace,GlowRing,Bucket,TestHead,MassHead,SoftHead,SoftBox,GlassRing,GlassHead,Biface,BrittleRing,SoftPrism,LiquidBall,ColorCube,FibreBall,SandClump,Limestone,GraniteSlab,LavaRock,PaintedHead,SilverBall,VarnishRing,ChromeDrop,TintedHead,FlintStone,FlintCore,HalfLog,DryLeaf,WedgeLog,CampAxe,CampStone,TrunkStub,Count };
struct FabricContact {int id;V p,v;float radius,mass;};
struct Physics {
 virtual int meshId(Prop type)const=0;
 virtual float impactOnFlint()const=0;
 virtual float bladeOnWood()const=0;
 virtual float sparkBlow()const=0;
 virtual void steer(int id,V position,Q desired,float gain=1.f)=0;
#ifdef SHOAL_QA
 virtual void impactLimit(float speed)=0;
#endif
 virtual int releaseRobot(V base,V velocity,float angle,float pitch=0,bool fixedWrists=false,float size=1,V spin={})=0;
 virtual float pileLevel()const=0;
 virtual float cameraClearance(V eye)const=0;
 virtual void showRobot(std::vector<Draw>& out,V base,float angle)const=0;
 virtual int create(Prop type,V p,Q rot={0,0,0,1},V tint={1,1,1},float scale=1,V vel={},V spin={})=0;
 virtual bool body(int id,V& p,Q* q=nullptr)const=0;
 virtual bool lead(int id,V target,V local={})=0;
 virtual bool drive(int id,V position,Q target)=0;
 virtual void carryHandle(int id,bool lifted)=0;
 virtual int elastic(Prop model,V position,V velocity,V tint,float scale=1.f,Q angle={0,0,0,1})=0;
 virtual void remove(int id)=0;
 virtual void reset(bool hall,const std::vector<Collider>& rocks,const Mesh* scenery=nullptr,int scene=0,float surfaceScale=1.f)=0;
 virtual void plant(int slot,V base,V mid,V tip)=0;
 virtual int topple(V velocity,V spin)=0;
 virtual void place(int id,V position,Q turn)=0;
 virtual int uproot(int slot,V base,float size,bool reflected)=0;
 virtual void clearLoose()=0;
 virtual void clothContacts(float scale,std::vector<FabricContact>& contact)const=0;
 virtual void shapeGrip(int id,V position,Q target,V handle,float gain=1.f)=0;
 virtual void push(int id,V impulse)=0;
 virtual void push(int id,V impulse,V at)=0;
 virtual void toss(int id,V linear,V angular)=0;
 virtual void spring(int id,V impulse,float balance)=0;
 virtual void snag(int id,int limb,V pin,V local)=0;
 virtual void turnHead(int root,float angle,bool enabled)=0;
 virtual int articulatedPart(int root,int part)const=0;
 virtual bool initialPile(int cut,int size,bool write)=0;
 virtual void stress(int parts)=0; // replace court exhibits with a dropped ragdoll load
#ifdef SHOAL_QA
 virtual void measureAnchors(std::vector<float>& errors)const=0;
#endif
 virtual void tick(float dt)=0; // fixed 1/120
 virtual void launch(ThrowType type,V position,V direction,float speed,float scale=1.f)=0;
 virtual void burst(V position,V direction,int count)=0;
 virtual bool grab(V eye,V dir)=0;
 virtual void aim(V eye,V dir,float scroll)=0; // scroll in detents
 virtual bool holding()const=0;
 virtual void release(V extraVelocity)=0;
 virtual void draw(std::vector<Draw>& out)const=0;
 virtual int count()const=0;
 virtual int awake()const=0;
 virtual int contained()const=0; // original marbles still in the moving pail
 virtual int stacked()const=0;   // initial tower blocks within 12 cm of their starting points
 virtual int skipped()const=0;   // confirmed water rebounds since reset
 virtual int rings()const=0;     // rings currently threaded through the peg
 virtual bool track(V& p)const=0; // world position of most recently launched pebble
 virtual int shards()const=0;
 virtual float deformation()const=0; // largest fractional edge strain across jelly cubes
 virtual ~Physics()=default;
};
Physics* createPhysics(std::vector<Mesh>& meshes,Coast& coast); // append instanced meshes at startup
}
