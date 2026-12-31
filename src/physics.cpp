#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/GroupFilterTable.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/ScaledShape.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <array>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <fstream>
#include <memory>
#include <random>
#include <stdexcept>
#include <thread>
#include "shared.h"
#include "physics_mesh.h"

namespace shoal {
void impact(V pos,float speed,int kind);
namespace rigid {
using namespace JPH;
static Vec3 j(V v){return {v.x,v.y,v.z};}
static V v(Vec3 a){return {a.GetX(),a.GetY(),a.GetZ()};}
static Q q(Quat a){return {a.GetX(),a.GetY(),a.GetZ(),a.GetW()};}
static V limit(V x,float k){return x*(k/std::max(k,len(x)));}

static void trace(const char* fmt,...){
    va_list ap; va_start(ap,fmt); vfprintf(stderr,fmt,ap); va_end(ap);
}
struct Runtime {
    Runtime(){
        RegisterDefaultAllocator();
        Trace=trace;
#ifdef JPH_ENABLE_ASSERTS
        AssertFailed=[](const char* expr,const char* msg,const char* file,uint line){
            trace("%s:%u %s %s\n",file,line,expr,msg?msg:"");
            return true;
        };
#endif
        Factory::sInstance=new Factory;
        RegisterTypes();
    }
    ~Runtime(){
        UnregisterTypes();
        delete Factory::sInstance;
        Factory::sInstance=nullptr;
    }
};
struct Rules final: BroadPhaseLayerInterface, ObjectVsBroadPhaseLayerFilter, ObjectLayerPairFilter {
    uint GetNumBroadPhaseLayers()const override{return 2;}
    BroadPhaseLayer GetBroadPhaseLayer(ObjectLayer n)const override{return BroadPhaseLayer(uint8(n));}
    bool ShouldCollide(ObjectLayer a,BroadPhaseLayer b)const override{return a||b==BroadPhaseLayer(1);}
    bool ShouldCollide(ObjectLayer a,ObjectLayer b)const override{return a||b;}
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    const char* GetBroadPhaseLayerName(BroadPhaseLayer l)const override{return l==BroadPhaseLayer(1)?"Movers":"Fixed";}
#endif
};

// Jolt invokes the listener concurrently. Only copy values into reserved slots.
// All audio and terrain changes are dispatched by the game thread after Update.
struct Hits final: ContactListener {
    struct Event{V pos;float speed;bool sand;int kind;};
    struct Crack{BodyID id; V normal;float speed;};
    std::array<Event,256> events;
    std::array<Crack,128> cracks;
    std::atomic_uint n{0},broken{0};
    std::atomic<float> stoneSpeed{0.f},cutSpeed{0.f},pairSpeed{0.f};
    BodyID beach;
    float impactLimit=4.178f;
    bool compacted=false;
    void OnContactAdded(const Body& a,const Body& b,const ContactManifold& m,ContactSettings&)override {
        Vec3 pos=m.GetWorldSpaceContactPointOn1(0);
        float speed=(a.GetPointVelocity(pos)-b.GetPointVelocity(pos)).Dot(m.mWorldSpaceNormal);
        // The low byte names special props, the next one the material sound.
        const auto tagA=a.GetUserData(),tagB=b.GetUserData();
        if(((tagA&255)==3||(tagB&255)==3)&&speed>.39f){
            float current=stoneSpeed.load(std::memory_order_relaxed);
            while(current<speed&&!stoneSpeed.compare_exchange_weak(current,speed,std::memory_order_relaxed)){}
        }
        auto typeA=tagA&255,typeB=tagB&255;
        if(speed>.182f&&typeA&&typeB){
            auto record=[&](std::atomic<float>& peak){
                float old=peak.load(std::memory_order_relaxed);
                while(old<speed&&!peak.compare_exchange_weak(old,speed,std::memory_order_relaxed)){}
            };
            if((typeA==4&&typeB==5)||(typeA==5&&typeB==4))record(cutSpeed);
            if(typeA==3&&typeB==3)record(pairSpeed);
        }
        if(speed<1.8f)return;
        if(speed>=3){
            auto check=[&](const Body& body,const Body& other,Vec3 normal){
                auto value=body.GetUserData()&255;
                if(value!=1&&value!=2)return;
                float effective=speed;
                if(value==2){
                    // Fracture energy in the contact frame is proportional
                    // to the reduced mass. A tiny chip should not destroy a
                    // whole ring just because it rebounds quickly.
                    if(other.IsDynamic()){
                        float a=body.GetMotionProperties()->GetInverseMass();
                        float b=other.GetMotionProperties()->GetInverseMass();
                        effective*=sqrtf(a/std::max(1.e-6f,a+b));
                    }
                    if(effective<impactLimit)return;
                }
                unsigned k=broken.fetch_add(1,std::memory_order_relaxed);
                if(k<cracks.size())cracks[k]={body.GetID(),v(normal),effective};
            };
            check(a,b,-m.mWorldSpaceNormal);
            check(b,a, m.mWorldSpaceNormal);
        }
        unsigned index=n.fetch_add(1,std::memory_order_relaxed);
        const bool shore=a.GetID()==beach||b.GetID()==beach;
        // The more brilliant of the two materials carries the sound.
        auto rank=[](int kind){constexpr int order[]={2,0,8,4,1,6,5,9,7,10,3};return order[kind];};
        int one=int(tagA>>8)&15,two=int(tagB>>8)&15;
        if(index<events.size())events[index]={v(pos),speed,shore,shore&&rank(one)<8&&rank(two)<8?int(SandSound):rank(one)>rank(two)?one:two};
    }
    void flush(Coast& coast) {
        size_t used=std::min<size_t>(n.exchange(0),events.size());
        std::sort(events.begin(),events.begin()+used,[](auto& a,auto& b){return a.speed>b.speed;});
        V emitted[3];int count=0;
        for(size_t i=0;i<used && count<3;i++){
            const auto& e=events[i];
            bool fresh=true;
            for(int z=0;z<count;z++)if(len(e.pos-emitted[z])<.52f)fresh=false;
            if(!fresh)continue;
            emitted[count++]=e.pos;
            impact(e.pos,e.speed,e.kind);
            if(e.sand){
                // The wind-packed bench yields far less than the saturated
                // swash zone. Keep scoop and footprint tools independent.
                float radius=std::clamp(.19f+.018f*e.speed,.20f,.57f);
                float sink=std::min(.12f,.006f*e.speed);
                coast.imprint(e.pos.x,e.pos.z,radius*(compacted?.483f:1.f),sink*(compacted?.087f:1.f));
            }
        }
    }
};

#include "head_cage.h"
struct BodyView {
    BodyID id;
    Model model;
    V tint;
    float scale;
    float mass;
    bool wet=false;
    float cooldown=0;
    bool tower=false,round=false;
    V origin{};
    int treeSlot=-1;
};
struct Bundle {
    std::vector<BodyView> parts;
    std::vector<Ref<Constraint>> joints;
    Model skin=Gel;
    float skinScale=1.f;
    mutable std::vector<Vertex> live;
    V color{.46f,.95f,.106f};
};
class Demo final: public Physics {
    Rules rules;
    Hits hits;
    TempAllocatorImplWithMallocFallback arena{48u<<20};
    JobSystemThreadPool workers{cMaxPhysicsJobs,cMaxPhysicsBarriers,6};
    std::unique_ptr<TempAllocatorImplWithMallocFallback> stressArena;
    std::unique_ptr<JobSystemThreadPool> stressWorkers;
    std::vector<BodyID> pending;
    bool batch=false;
    ShapeRefC hallSurface;
    std::unique_ptr<PhysicsSystem> sim;
    std::array<ShapeRefC,ModelCount> shapes;
    ShapeRefC wristAssembly,roundCore;
    Ref<GroupFilterTable> filters;
    Ref<HeightFieldShape> terrain;
    Coast& coast;
    BodyID held,tracked,cutter;
    float reach=0,massHeld=1,plowScale=0;
    V desired{},localHit{},lastScrape{},plowSize=diskSize;
    int offset=0;
    bool hall=false;
    int layout=0;
    bool orienting=false;
    Quat targetTurn=Quat::sIdentity();
    uint32_t clock=0,group=0;
    std::mt19937 rng{1237};
    std::vector<Draw> fixed;
    std::deque<Bundle> bundles;
    std::array<std::vector<Vertex>,ModelCount> skinRest;
    int total=0,rebounds=0;
    int grid=256;
    float cell=48.f/(grid-1);
    std::vector<float> heights,bedUpdate;
    BodyInterface& api()const{return sim->GetBodyInterfaceNoLock();}
    float random(float lo,float hi){return std::uniform_real_distribution<float>(lo,hi)(rng);}
    V shade(){return colors[rng()%8];}

    void discard(Bundle& bundle){
        for(auto& c:bundle.joints)sim->RemoveConstraint(c);
        bundle.joints.clear();
        for(auto& b:bundle.parts){
            if(b.id==held)held=BodyID();
            if(b.id==tracked)tracked=BodyID();
            if(b.id==cutter)cutter=BodyID();
            api().RemoveBody(b.id);
            api().DestroyBody(b.id);
            --total;
        }
    }
    void start(int size=1){
        while(total+size>(stressArena?42000:layout==1?4096:1536)){
            discard(bundles.front());bundles.pop_front();
        }
        bundles.emplace_back();
        bundles.back().parts.reserve(size);
    }
    BodyID anchor(const Shape* shape,V p,Quat rot=Quat::sIdentity()){
        BodyCreationSettings c(shape,j(p),rot,EMotionType::Static,0);
        c.mFriction=.79f;
        return api().CreateAndAddBody(c,EActivation::DontActivate);
    }
    BodyID add(Model m,V p,V tint,float kg,float scale=1,Quat rot=Quat::sIdentity(),V vel={},V spin={},bool sleep=false,int limb=-1,bool fragile=false,bool joinedWrist=false,int roundChoice=-1){
        ShapeRefC shape=joinedWrist?wristAssembly:shapes[m];
        // Inside the shaft we can use the inexpensive convex core. Near
        // the tiles use the fuller collision shape to resist rolling.
        bool round=m==DenseForm&&(roundChoice<0?p.y<14.161f:roundChoice!=0);
        if(round)shape=roundCore;
        if(scale!=1)shape=new ScaledShape(shape,Vec3::sReplicate(scale));
        BodyCreationSettings c(shape,j(p),rot,EMotionType::Dynamic,1);
        c.mOverrideMassProperties=EOverrideMassProperties::CalculateInertia;
        c.mMassPropertiesOverride.mMass=kg;
        c.mUserData=fragile?(m==QuartzRing&&layout==1?2:1):0;
        c.mFriction=m==Disk?.83f:m==Brick?(layout==1?.379f:.61f):m==DenseForm?.71f:.43f;
        c.mRestitution=m==SmoothBall?.61f:m==Chrome?.4f:m==Hoop?.22f:m==Disk?.13f:.06f;
        if(m==Flint||m==Core){
            c.mFriction=.79f;
            c.mRestitution=.106f;
            if(m==Flint)c.mUserData=3;
        }
        if(m==Gel)c.mRestitution=.52f;
        if(layout==1&&(m==Enamel||m==MirrorBlock||m==Ember||(m==Chrome&&kg>=10.f)||((m==Hoop||m==QuartzRing)&&kg==.229f)||(m==QuartzHead&&kg>5.f))){
            c.mFriction=.50f;c.mRestitution=.38f;
        }
        if(m==Chrome&&layout==1&&scale<.245f)c.mRestitution=.232f;
        if(m==AxeStone||m==CampBlade)c.mUserData=5;
        if(m==CampCobble){c.mUserData=3;c.mFriction=.71f;c.mRestitution=.09f;c.mAngularDamping=.62f;}
        if(m==PalmSection||m==SplitWood||m==HalfSection||m==WedgeWood){
            c.mUserData=4;c.mRestitution=.023f;c.mFriction=.877f;
        }
        if(m==Kindling){c.mFriction=.941f;c.mRestitution=.023f;}
        if(m>=FirstShard){c.mRestitution=.36f;c.mFriction=.27f;}
        if(layout==1&&stressArena&&(m==Monkey||m==DenseForm)){
            c.mFriction=.50f;c.mRestitution=.38f;
        }
        c.mUserData|=uint64(m==Pavilion?BoomSound:(m==Crystal||m==QuartzRing||m==QuartzHead||m==PrismGlass||m==BallLens||m>=FirstShard)?GlassSound:
            m==Brick||m==Pail||m==PalmSection||m==HalfSection||m==SplitWood||m==WedgeWood||m==StubWood||m==PalmTree?WoodSound:
            m>=Chest&&m<=Boot?FigureSound:m==Chrome||m==Link||m==Bail||m==MirrorBlock||m==Halo?MetalSound:
            m==Hoop||m==Monkey||m==DenseForm||m==Enamel||m==Trefoil||m==ColorCube?ToySound:
            m==SandClod||m==TideTuft||m==Gel||m==Gumdrop?SandSound:StoneSound)<<8;
        c.mLinearDamping=.056f;
        c.mAngularDamping=m==Disk?.16f:.18f;
        if(m==Chrome&&layout==1&&scale<.245f)c.mAngularDamping=.86f;
        if(m==Pavilion){
            c.mGravityFactor=1.f;c.mLinearDamping=.064f;
            c.mAngularDamping=.14f;c.mFriction=.50f;c.mRestitution=.30f;
        }
        c.mMotionQuality=(m==Disk||m==Flint||m==CampCobble||m==Kindling||m>=FirstShard||len(vel)>8)?EMotionQuality::LinearCast:EMotionQuality::Discrete;
        c.mLinearVelocity=j(vel);c.mAngularVelocity=j(spin);
        c.mMaxLinearVelocity=85;c.mMaxAngularVelocity=95;
        if(m==PalmSection||m==SplitWood||m==HalfSection||m==WedgeWood)c.mAngularDamping=.759f;
        if(layout==4){
            c.mAllowSleeping=false;
            if(limb>=0)c.mFriction=.732f;
        }
        if(limb>=0)c.mCollisionGroup=CollisionGroup(filters,group,uint(limb));
        BodyID id;
        if(batch){
            Body* body=api().CreateBody(c);
            if(!body)throw std::runtime_error("Stress body capacity exceeded");
            id=body->GetID();
            pending.push_back(id);
        }else id=api().CreateAndAddBody(c,sleep?EActivation::DontActivate:EActivation::Activate);
        if(id.IsInvalid())throw std::runtime_error("Physics capacity exceeded");
        bundles.back().parts.push_back({id,m,tint,scale,kg});
        bundles.back().parts.back().round=round;
        total++;
        return id;
    }
    void join(const TwoBodyConstraintSettings& settings,BodyID a,BodyID b){
        Ref<Constraint> c=api().CreateConstraint(&settings,a,b);
        sim->AddConstraint(c);
        bundles.back().joints.push_back(c);
    }

    void fracture(){
        // A body can have several contacts in a single tick. Consume only
        // the strongest, outside Jolt's worker threads and after solving.
        size_t used=std::min<size_t>(hits.broken.exchange(0),hits.cracks.size());
        if(used==0)return;
        std::sort(hits.cracks.begin(),hits.cracks.begin()+used,[](const auto& a,const auto& b){return a.speed>b.speed;});
        for(size_t n=0;n<used;n++){
            const auto& hit=hits.cracks[n];
            auto parent=std::find_if(bundles.begin(),bundles.end(),[&](const Bundle& b){
                return (b.parts.front().model==Crystal||b.parts.front().model==QuartzRing)&&b.parts.front().id==hit.id;
            });
            if(parent==bundles.end())continue;
            V center=v(api().GetPosition(hit.id)), normal=hit.normal;
            V vel=v(api().GetLinearVelocity(hit.id)), spin=v(api().GetAngularVelocity(hit.id));
            Quat rot=api().GetRotation(hit.id);
            bool ring=parent->parts.front().model==QuartzRing;
            float mass=parent->parts.front().mass;
            float size=ring?parent->parts.front().scale:1.f;
            V pigment=parent->parts.front().tint;
            discard(*parent);bundles.erase(parent);
            impact(center,hit.speed*2.1f,ShatterSound);
            float expansion=std::clamp(.24f*hit.speed,1.1f,6.8f);
            if(ring&&layout==1)expansion=std::min(6.3f,expansion*1.37f);
            int count=ring?ringPieces:shardCount;
            for(int i=0;i<count;i++){
                // The finest splinters are too small to follow.
                if(ring&&layout==1&&(i*37+int(hit.speed*91.f))%100>=54)continue;
                V radial=v(rot*j(ring?GlassArc(i).center*size:Wedge(i).center));
                V axis=norm(radial);
                V randomAxis=norm(V{cosf(i*15.3f),sinf(i*7.31f),cosf(i*4.9f)});
                float retain=ring&&layout==1?.91f:.84f;
                V velocity=(vel+cross(spin,radial))*retain+axis*expansion*(1+.31f*sinf(i*18.31f));
                // Account for an impulse from the striking plane on the near side.
                velocity=velocity+normal*std::max(0.f,-1.34f*dot(velocity,normal));
                start();
                add(Model((ring?FirstArc:FirstShard)+i),center+radial+normal*.014f,pigment,mass/count,size,
                    rot,limit(velocity,43),limit(spin+randomAxis*(2+3.7f*expansion),55));
            }
        }
    }

    HeadCage cage;
    static bool detailed(const Bundle& b){return b.skin==Enamel||b.skin==QuartzHead;}
    int makeHead(Prop model,V p,V vel,V tint,float scale,Quat rotation){
        start(HeadCage::count);
        ++group;
        auto& b=bundles.back();
        b.skin=model==Prop::GlassHead?QuartzHead:Enamel;
        b.color=tint;
        b.skinScale=scale*(layout==1?.645f:.93f);
        float mass=.262f*powf(b.skinScale/.572f,3.f);
        // All internal neighbours belong to one non-colliding subgroup.
        // Overlapping volume samples only contact the external world.
        V node[HeadCage::count];
        for(int i=0;i<HeadCage::count;++i){
            auto& marker=cage.rest[i];
            V q=p+v(rotation*j(marker.q))*b.skinScale;
            node[i]=q;
            float size=marker.radius/gelRadius*b.skinScale;
            add(Gel,q,white,mass*cage.fraction(i)/cage.total,size,Quat::sIdentity(),vel,{},false,0);
        }
        for(const auto& bond:cage.bonds){
            DistanceConstraintSettings spring;
            spring.mPoint1=j(node[bond.i]);spring.mPoint2=j(node[bond.k]);
            spring.mLimitsSpringSettings=SpringSettings(ESpringMode::FrequencyAndDamping,bond.frequency,.181f);
            join(spring,b.parts[bond.i].id,b.parts[bond.k].id);
        }
        return int(b.parts.front().id.GetIndexAndSequenceNumber());
    }
    M headFrame(const Bundle& b)const{
        V position[HeadCage::count],residual[HeadCage::count];
        for(int i=0;i<HeadCage::count;++i)
            position[i]=v(api().GetPosition(b.parts[i].id));
        V x=norm((position[2]-position[1])+.36f*(position[8]-position[7])+
                 .36f*(position[14]-position[13])+.4f*(position[12]-position[11]));
        V y=norm(position[3]-position[4]);
        V z=norm(cross(x,y));
        if(len(z)<.91f||len(x)<.91f)return pose(position[0],{0,0,0,1},white*b.skinScale);
        y=norm(cross(z,x));
        float scale=b.skinScale;
        auto toScene=[=](V q){return (x*q.x+y*q.y+z*q.z)*scale;};
        V origin=position[0]-toScene(cage.rest[0].q);
        M m=pose(origin);
        for(int i=0;i<3;i++){
            V d=(i==0?x:i==1?y:z)*scale;
            m(i,0)=d.x;m(i,1)=d.y;m(i,2)=d.z;
        }
        for(int i=0;i<HeadCage::count;++i){
            V offset=(position[i]-origin)/scale;
            residual[i]=V{dot(offset,x),dot(offset,y),dot(offset,z)}-cage.rest[i].q;
        }
        cage.apply(skinRest[b.skin],b.live,residual);
        return m;
    }
    // A compliant grip distributes forces over part of the skin. Every
    // particle still integrates, collides, and reacts to the springs.
    void shapeGrip(int id,V position,Q target,V handle,float gain)override{
        BodyID key((uint32_t)id);
        for(const auto& b:bundles){
            if(b.parts.front().id!=key||b.parts.front().model!=Gel)continue;
            bool loop=b.skin==Hoop||b.skin==QuartzRing;
            if(!detailed(b)&&!loop)return;
            Quat rotation{target.x,target.y,target.z,target.w};
            for(int i=0;i<int(b.parts.size());++i){
                const auto& part=b.parts[i];
                float a=i*(2*pi/18);
                V rest=loop?V{R*cosf(a),0,R*sinf(a)}:cage.rest[i].q;
                V q=position+v(rotation*j(rest))*b.skinScale;
                V d=q-v(api().GetPosition(part.id));
                V velocity=v(api().GetLinearVelocity(part.id));
                float separation=len(rest-handle);
                float point=expf(-separation*separation*(loop?15.f:12.f));
                float k=(24.3f+21.f*point)*gain;
                V gravity{0,9.81f,0};
                V accel=limit(d*(k*k)-velocity*(k*1.65f)+gravity,284.f);
                api().AddImpulse(part.id,j(accel*(part.mass/120.f)));
            }
            return;
        }
    }
    // Four corners and six edge nodes are coupled by a complete spring
    // graph. The contact solve includes the weight and inertia of every node.
    void prism(V p,V vel,V tint){
        start(10);
        auto& b=bundles.back();
        b.skin=PrismGlass;b.color=tint;
        std::array<V,10> node{};
        for(int j=0;j<4;j++)node[j]=tetraPoint(j);
        int count=4;
        for(int j=0;j<4;j++)for(int k=0;k<j;k++)
            node[count++]=(node[j]+node[k])*.5f;
        for(int i=0;i<10;i++){
            V turn=cross(V{2.1f,1.56f,.76f},node[i]);
            add(Gel,p+node[i],white,.161f,i<4?.439f:.602f,Quat::sIdentity(),vel+turn);
            for(int k=0;k<i;k++){
                DistanceConstraintSettings s;
                s.mPoint1=j(p+node[k]);s.mPoint2=j(p+node[i]);
                s.mLimitsSpringSettings=SpringSettings(ESpringMode::FrequencyAndDamping,i<4?12.4f:7.8f,.164f);
                join(s,b.parts[k].id,b.parts[i].id);
            }
        }
    }
    M prismFrame(const Bundle& b)const{
        V centre{},basis[3]{};
        for(int k=0;k<4;k++){
            V p=v(api().GetPosition(b.parts[k].id)),q=tetraPoint(k)*(.25f/(tetraArm*tetraArm));
            centre=centre+p*.25f;
            basis[0]=basis[0]+p*q.x;basis[1]=basis[1]+p*q.y;basis[2]=basis[2]+p*q.z;
        }
        if(fabsf(dot(basis[0],cross(basis[1],basis[2])))<.067f)return pose(centre);
        M m=pose(centre);
        for(int k=0;k<3;k++){
            m(k,0)=basis[k].x;m(k,1)=basis[k].y;m(k,2)=basis[k].z;
        }
        return m;
    }
    // Fit the residual displacement after removing the body's affine
    // frame. OptiX refits this mesh per body. The rigid transformation
    // stays available for motion vectors and the simpler raster path.
    const std::vector<Vertex>* flexSkin(const Bundle& b,const M& frame)const{
        const auto& rest=skinRest[b.skin];
        if(rest.empty()||b.skin==PrismGlass)return nullptr;
        auto& dst=b.live;
        if(dst.size()!=rest.size())dst=rest;
        using namespace DirectX;
        XMVECTOR det;
        auto inv=XMMatrixInverse(&det,XMLoadFloat4x4(&frame));
        if(fabsf(XMVectorGetX(det))<.021f)return nullptr;
        auto relative=[&](int i){
            V q=v(api().GetPosition(b.parts[i].id)),p;
            XMStoreFloat3(&p,XMVector3TransformCoord(XMLoadFloat3(&q),inv));
            return p;
        };
        if(b.skin==Hoop||b.skin==QuartzRing){
            constexpr int n=18;
            std::array<V,n> centres;
            for(int i=0;i<n;++i)centres[i]=relative(i);
            // Interpolate the actual loop of 18 particles as a periodic
            // Catmull-Rom spline. Build cross sections perpendicular to it.
            for(size_t i=0;i<rest.size();i++){
                auto& v=rest[i];
                float f=atan2f(v.pos.z,v.pos.x)*(n/(2*pi))+n;
                int j=int(f);
                float t=f-j;
                V A=centres[(j-1)%n],B=centres[j%n],C=centres[(j+1)%n],D=centres[(j+2)%n];
                V c1=(C-A)*.5f,c2=A-2.5f*B+2*C-.5f*D,c3=(D-A)*.5f+1.5f*(B-C);
                V spine=B+t*(c1+t*(c2+c3*t));
                V tangent=norm(c1+t*(2.f*c2+3.f*t*c3));
                V radial=norm(cross(V{0,1,0},tangent));
                if(len(radial)<.5f)radial=norm(V{v.pos.x,0,v.pos.z});
                V up=norm(cross(tangent,radial));
                float radius=hypotf(v.pos.x,v.pos.z);
                dst[i].pos=spine+radial*(radius-R)+up*v.pos.y;
                float amount=(v.normal.x*v.pos.x+v.normal.z*v.pos.z)/std::max(.0001f,radius);
                dst[i].normal=norm(radial*amount+up*v.normal.y);
            }
            return &dst;
        }
        // Each spring corner contributes one trilinear weight. Remove
        // linear terms already carried by the frame. Analytic gradients
        // keep the refracted normal continuous across a compressed face.
        V yz{},xz{},xy{},xyz{};
        for(int i=0;i<8;i++){
            V s=gelPoint(i)/gelEdge,p=relative(i)*.125f;
            yz=yz+p*(s.y*s.z);xz=xz+p*(s.x*s.z);
            xy=xy+p*(s.x*s.y);xyz=xyz+p*(s.x*s.y*s.z);
        }
        V offset=relative(8);
        float extent=b.skin==SmoothBall||b.skin==BallLens?.251f:gelEdge+gelRadius;
        float gain=1.f/extent;
        for(size_t i=0;i<rest.size();++i){
            auto& v=rest[i];
            V p=v.pos*gain;
            float x=p.x,y=p.y,z=p.z;
            float w=std::max(0.f,1.f-(x*x+y*y+z*z)/3.f);
            V q=xy*(x*y)+xz*(x*z)+yz*(y*z)+xyz*(x*y*z);
            dst[i].pos=v.pos+q+offset*(w*.39f);
            V dx=V{1,0,0}+gain*(xy*y+xz*z+xyz*(y*z)-offset*(x*.26f));
            V dy=V{0,1,0}+gain*(xy*x+yz*z+xyz*(x*z)-offset*(y*.26f));
            V dz=V{0,0,1}+gain*(xz*x+yz*y+xyz*(x*y)-offset*(z*.26f));
            V n=v.normal;
            V normal=cross(dy,dz)*n.x+cross(dz,dx)*n.y+cross(dx,dy)*n.z;
            dst[i].normal=len(normal)>.04f?norm(normal):n;
        }
        return &dst;
    }
    void jelly(V p,V vel,float scale=1.f,Quat orientation=Quat::sIdentity()){
        // All 8 corners and the center have independent collision spheres.
        // Edge, face-diagonal, body-diagonal and center springs resist shear.
        start(9);
        float s0=(layout==1?.623f:1.f)*scale;
        auto point=[&](int i){return p+v(orientation*j(gelPoint(i)))*s0;};
        bundles.back().skinScale=s0;
        BodyID id[9];
        for(int i=0;i<9;i++){
            V pos=point(i);
            id[i]=add(Gel,pos,white,.49f*s0*s0*s0,s0,Quat::sIdentity(),vel);
            for(int k=0;k<i;k++){
                DistanceConstraintSettings s;
                s.mPoint1=j(point(k));s.mPoint2=j(pos);
                s.mLimitsSpringSettings=SpringSettings(ESpringMode::FrequencyAndDamping,i==8?5.8f:4.7f,.13f);
                join(s,id[k],id[i]);
            }
        }
    }

    int elastic(Prop model,V p,V vel,V tint,float scale=1.f,Q angle={0,0,0,1})override{
        Quat rotation{angle.x,angle.y,angle.z,angle.w};
        if(model==Prop::GlassHead||model==Prop::SoftHead)return makeHead(model,p,vel,tint,scale,rotation);
        if(model==Prop::SoftPrism){
            prism(p,vel,tint);
            return int(bundles.back().parts[0].id.GetIndexAndSequenceNumber());
        }
        if(model!=Prop::Torus&&model!=Prop::GlassRing){
            jelly(p,vel,scale,rotation);
            Bundle& b=bundles.back();
            b.skin=model==Prop::LiquidBall?BallLens:model==Prop::Sphere?SmoothBall:model==Prop::Glass?Gumdrop:Gel;
            b.color=tint;
            return int(b.parts[8].id.GetIndexAndSequenceNumber());
        }
        // A loop of small contact spheres with short edge springs and a
        // softer diameter spring. Nothing obstructs the centre of the loop.
        constexpr int count=18;
        start(count);
        Bundle& body=bundles.back();
        body.skin=model==Prop::GlassRing?QuartzRing:Hoop;body.color=tint;
        body.skinScale=(layout==1?.466f:1.f)*scale;
        std::array<V,count> nodes;
        for(int i=0;i<count;i++){
            float a=2*pi*i/count;
            nodes[i]=p+v(rotation*Vec3(R*cosf(a),0,R*sinf(a)))*body.skinScale;
            add(Gel,nodes[i],white,.103f*body.skinScale,.484f*body.skinScale,Quat::sIdentity(),vel+V{.4f,1.1f,0}*cosf(a));
        }
        for(int i=0;i<count;i++)for(int k:{1,2,4,count/2}){
            int it=(i+k)%count;
            if(k==count/2&&i>it)continue;
            DistanceConstraintSettings s;
            s.mPoint1=j(nodes[i]);s.mPoint2=j(nodes[it]);
            s.mLimitsSpringSettings=SpringSettings(ESpringMode::FrequencyAndDamping,k==1?21.f:k<4?12.f:3.74f,.143f);
            join(s,body.parts[i].id,body.parts[it].id);
        }
        return int(body.parts.front().id.GetIndexAndSequenceNumber());
    }
    M hoopFrame(const Bundle& b)const{
        V x{},z{},o{};
        int count=int(b.parts.size());
        for(int j=0;j<count;j++){
            float a=2*pi*j/count;
            V p=v(api().GetPosition(b.parts[j].id));
            o=o+p*(1.f/count);
            x=x+p*(2.f*cosf(a)/(R*count));
            z=z+p*(2.f*sinf(a)/(R*count));
        }
        V y=norm(cross(z,x));
        if(len(y)<.9f||len(x)<.06f||len(z)<.06f)return pose(o,{0,0,0,1},white*b.skinScale);
        y=y*b.skinScale;
        return M{x.x,x.y,x.z,0, y.x,y.y,y.z,0, z.x,z.y,z.z,0, o.x,o.y,o.z,1};
    }
    M gelFrame(const Bundle& bundle)const{
        // Least-squares affine fit of the skin to the actual simulated corners.
        V center{},basis[3]{};
        for(int k=0;k<8;k++){
            V pos=v(api().GetPosition(bundle.parts[k].id));
            center=center+pos*(1.f/8);
            for(int axis=0;axis<3;axis++)basis[axis]=basis[axis]+pos*((k&(1<<axis))?.125f:-.125f);
        }
        M frame=pose(center);
        for(int axis=0;axis<3;axis++){
            float width=len(basis[axis]);
            if(width<.008f)return pose(center);
            V u=basis[axis]*((width+gelRadius*bundle.skinScale)/((gelEdge+gelRadius)*width));
            frame(axis,0)=u.x;frame(axis,1)=u.y;frame(axis,2)=u.z;
        }
        return frame;
    }

    void robot(V base,V velocity,bool rest,float angle=0.f,bool extended=false,float pitch=0.f,bool fixedWrists=false,float size=1.f,V spin={}){
        Quat rotation=Quat::sRotation(Vec3::sAxisY(),angle)*Quat::sRotation(Vec3::sAxisX(),pitch);
        auto place=[&](V at){return v(j(base)+rotation*j(at*size));};
        ++group;
        start(fixedWrists?13:15);
        int part=0;
        auto segment=[&](Model m,V p,float kg,float roll=0.f){
            Quat orientation=rotation*Quat::sRotation(Vec3::sAxisZ(),roll);
            // The whole skeleton is launched with the same angular
            // velocity. Off-axis links receive the associated tangential
            // velocity, so there is no initial joint separation.
            V at=place(p),v0=velocity+cross(spin,at-place({0,1.121f,0}));
            return add(m,at,white,kg*size*size*size,size,orientation,v0,spin,rest,part++,false,
                       fixedWrists&&m==Forearm);
        };
        auto socket=[&](BodyID a,BodyID b,V p,float angle,float twist){
            SwingTwistConstraintSettings s;
            s.mPosition1=s.mPosition2=j(place(p));
            s.mTwistAxis1=s.mTwistAxis2=rotation*Vec3::sAxisY();
            s.mPlaneAxis1=s.mPlaneAxis2=rotation*Vec3::sAxisZ();
            s.mNormalHalfConeAngle=s.mPlaneHalfConeAngle=angle;
            s.mTwistMaxAngle=twist;s.mTwistMinAngle=-twist;
            s.mMaxFrictionTorque=1.5f;
            join(s,a,b);
        };
        auto hinge=[&](BodyID a,BodyID b,V p,bool knee){
            HingeConstraintSettings h;
            h.mHingeAxis1=h.mHingeAxis2=rotation*Vec3::sAxisX();
            h.mNormalAxis1=h.mNormalAxis2=rotation*Vec3::sAxisZ();
            h.mPoint1=h.mPoint2=j(place(p));
            h.mLimitsMin=knee?-2.25f:-.09f;
            h.mLimitsMax=knee?.09f:2.32f;
            h.mMaxFrictionTorque=.68f;
            join(h,a,b);
        };
        auto chest=segment(Chest,{0,1.35f,0},10);
        auto pelvis=segment(Hips,{0,1.015f,0},7);
        auto head=segment(Head,{0,1.775f,0},4);
        socket(chest,pelvis,{0,1.115f,0},.50f,.53f);
        socket(chest,head,{0,1.59f,0},.58f,.78f);
        for(float side:{-1.f,1.f}){
            float a=.31f*side,l=.103f*side;
            float roll=extended?side*.822f:0;
            V d{std::sin(roll),-std::cos(roll),0},shoulder{.265f*side,1.48f,0};
            auto upper=segment(UpperArm,extended?shoulder+d*.144f:V{a,1.35f,0},2.1f,roll);
            auto lower=segment(Forearm,extended?shoulder+d*.43f:V{a,1.055f,0},fixedWrists?2.45f:1.6f,roll);
            BodyID hand;
            if(fixedWrists)++part; // preserve the collision subgroup indices
            else hand=segment(Palm,extended?shoulder+d*.655f:V{a,.843f,0},.85f,roll);
            auto thigh=segment(Thigh,{l,.711f,0},5);
            auto shin=segment(Shin,{l,.313f,0},3.4f);
            auto boot=segment(Boot,{l,.069f,-.044f},1.45f);
            socket(chest,upper,{side*.27f,1.48f,0},1.90f,1.2f);
            hinge(upper,lower,extended?shoulder+d*.285f:V{a,1.195f,0},false);
            if(!fixedWrists)socket(lower,hand,extended?shoulder+d*.56f:V{a,.92f,0},.48f,.44f);
            socket(pelvis,thigh,{l,.922f,0},1.01f,.51f);
            hinge(thigh,shin,{l,.498f,0},true);
            socket(shin,boot,{l,.132f,0},.37f,.33f);
        }
    }
    // Build the static collision BVH straight from the visible triangles.
    // Sand has its own changing height field. Foliage and cloth remain permeable.
    bool installScene(const Mesh* src,float surfaceScale){
        if(!src)return false;
        TriangleList triangles;
        // Forest terrain is already in world units. Only packed atrium
        // geometry needs the modelling-scale conversion.
        const float scale=hall&&layout!=2?galleryScale(layout)/palaceScale:surfaceScale;
        for(size_t k=0;k+2<src->indices.size();k+=3){
            const auto& a=src->vertices[src->indices[k]];
            if(hall&&layout==9){
                if(a.mat==Leaf||a.mat==Linen)continue;
            }else if(hall&&layout==2){
                if(fabsf(a.pos.x)>211.f||fabsf(a.pos.z)>211.f)continue;
            }else if(hall){
                if(a.mat>=palaceFirst){
                    // Large structural surfaces, floors, columns and walls. Leave drapes permeable.
                    unsigned m=(a.mat&127)-palaceFirst;
                    if(a.mat&256u){
                        if(m==3||m==4||m==17||(m>=18&&m<=23))continue;
                    }else if(m>=28||m==21||m==11||m==12||m==20||m==10||m==22||m==24)continue;
                    if(a.pos.y*scale>19.f||fabsf(a.pos.z*scale)>23.f||fabsf(a.pos.x*scale)>13.f)continue;
                }else if(a.mat!=Stone&&a.mat!=Marble&&a.mat!=Wood&&a.mat!=Metal)continue;
            }else{
                if((a.mat!=Rock&&a.mat!=Bark)||fabsf(a.pos.x)>24||fabsf(a.pos.z)>24)continue;
            }
            const auto& b=src->vertices[src->indices[k+1]];
            const auto& c=src->vertices[src->indices[k+2]];
            if(hall&&layout!=2&&std::max({a.pos.y,b.pos.y,c.pos.y})<.03f)continue;
            V n=cross(b.pos-a.pos,c.pos-a.pos);
            if(dot(n,n)<1.e-10f)continue;
            if(dot(n,a.normal+b.normal+c.normal)<0)triangles.emplace_back(j(a.pos*scale),j(c.pos*scale),j(b.pos*scale));
            else triangles.emplace_back(j(a.pos*scale),j(b.pos*scale),j(c.pos*scale));
        }
        if(triangles.empty())return false;
        MeshShapeSettings settings(triangles);
        settings.mBuildQuality=MeshShapeSettings::EBuildQuality::FavorBuildSpeed;
        auto result=settings.Create();
        if(!result.IsValid())return false;
        if(hall)hallSurface=result.Get();
        anchor(result.Get(),{});
        return true;
    }

    void hallBounds(bool hasMesh){
        auto wall=[&](V p,V h){anchor(new BoxShape(j(h)),p);};
        float side=hasMesh?10.95f:7.f,endZ=hasMesh?17.95f:14.f;
        wall({0,-.3f,0},{side+.4f,.3f,endZ+.4f});
        if(layout==1&&stressArena){
            // A catch floor below the external walls keeps the escaped
            // bodies in the stress population as they spill off the roof.
            wall({0,-21.04f,0},{131,.32f,131});
        }
        if(layout==0){
            float s=galleryScale(layout);
            V start{-3.21f,10.36f,-.37f};
            V delta{2.85f,.43f,0};
            Quat tilt=Quat::sFromTo(Vec3::sAxisY(),j(norm(delta)));
            anchor(new CylinderShape(len(delta)*.5f*s,.061f*s,.006f*s),(start+delta*.5f)*s,tilt);
            V tip=start+delta;
            Array<Vec3> hull;
            for(int i=0;i<16;++i){
                float a=i*2*pi/16;
                hull.emplace_back(.127f*s*cosf(a),0,.127f*s*sinf(a));
            }
            hull.emplace_back(0,.333f*s,0);
            auto barb=ConvexHullShapeSettings(hull,.002f).Create();
            if(barb.IsValid())anchor(barb.Get(),tip*s,tilt);
        }
        if(layout==4||(layout==1&&stressArena)){
            // Behind the drapes. Lower rails keep the pile in the atrium.
            for(float sign:{-1.f,1.f}){
                wall({sign*2.715f,3.8f,0},{.11f,3.8f,7.17f});
                wall({0,3.82f,sign*7.33f},{2.84f,3.82f,.12f});
            }
        }
        for(float s:{-1.f,1.f}){
            wall({s*(side+.26f),5,0},{.26f,6,endZ});
            wall({0,5,s*(endZ+.26f)},{side+.4f,6,.26f});
        }
    }
    void placeHall(bool hasMesh){
        hallBounds(hasMesh);
        // Alternating layers are individually movable, with clearance between neighbors.
        for(int y=0;y<18;y++)for(int x=-1;x<=1;x++){
            float d=x*.43f;
            V p={y%2?d:0,.113f+y*.2261f,1.2f+(y%2?0:d)};
            start();
            add(Brick,p,{random(.758f,.849f),random(.662f,.725f),random(.529f,.57f)},1.35f,1,
                Quat::sRotation(Vec3::sAxisY(),(y%2)*pi*.5f),{},{},true);
            auto& block=bundles.back().parts.back();
            block.tower=true;
            block.origin=p;
        }
        V pin=peg;
        anchor(new CylinderShape(1.26f,.071f,.01f),pin+V{0,1.26f,0});
        anchor(new CylinderShape(.036f,.485f,.01f),pin+V{0,.036f,0});
        fixed.push_back({offset+Pin,pose(pin)});
        for(int i=0;i<9;i++){
            start();
            add(Hoop,pin+V{.023f*sinf(i*2.f),.17f+i*.1942f,.021f*cosf(i*2.f)},colors[i%8],1.2f,1,Quat::sIdentity(),{},{},true);
        }
        // Six packed square layers of reflective spheres.
        for(int n=6;n>=1;n--)for(int x=0;x<n;x++)for(int z=0;z<n;z++){
            V p={3.23f+.47f*(x-.5f*(n-1)),.235f+.33236f*(6-n),.11f+.47f*(z-.5f*(n-1))};
            start();
            add(Chrome,p,n%2?V{.95f,.77f,.54f}:V{.88f,.93f,1},2,1,Quat::sIdentity(),{},{},true);
        }
        robot({1.65f,0,-2.35f},{},true);
        robot({-2.33f,0,3.8f},{},true);
        for(int i=0;i<4;i++){
            start(); add(SmoothBall,{-1.65f+.57f*i,.235f,-2.1f-.58f*sinf(i*2.7f)},colors[(i*3)%8],1.4f,1,Quat::sIdentity(),{},{},true);
        }
        for(V g:{V{-1.35f,.56f,-5.40f},V{-.44f,.285f,-5.46f},V{-2.02f,.224f,-5.93f},V{2.43f,.404f,-4.01f}}){
            start();
            add(Crystal,g,{.96f,.99f,1.f},std::clamp(115.f*g.y*g.y*g.y,2.f,18.f),g.y,Quat::sIdentity(),{},{},true);
        }
        // The pail itself is movable. Its floor and 22 staves are one compound
        // body, with an empty interior. The marbles are all independent bodies.
        V station={-3.65f,.408f,-3.3f};
        start();
        add(Pail,station,white,6.f,1,Quat::sIdentity(),{},{},true);
        for(int layer=0;layer<4;layer++)for(int n=-1;n<=1;n++)for(int k=-1;k<=1;k++){
            V p=station+V{.180f*n,-.261f+.180f*layer,.180f*k};
            start();
            add(Chrome,p,((k+n+layer)&1)?V{.84f,.915f,1}:brass,.112f,.38f,Quat::sIdentity(),{},{},true);
        }
        // A pendulum attached via individual constrained metal links.
        start(21);
        V top={-4.45f,5.64f,2.95f};
        fixed.push_back({offset+Crane,pose(top)});
        anchor(new BoxShape(Vec3(1.51f,.075f,.096f)),top+V{-1.36f,.075f,0});
        BodyID upper;
        for(int i=0;i<20;i++){
            V p=top-V{0,(i+.5f)*.16f,0};
            BodyID next=add(Link,p,brass,.60f,1,Quat::sIdentity(),{},{},true);
            PointConstraintSettings joint;
            joint.mPoint1=joint.mPoint2=j(p+V{0,.08f,0});
            join(joint,upper,next);upper=next;
        }
        V p=top-V{0,3.2f,0};
        auto weight=add(Chrome,p-V{0,.47f,0},shell,12,2,Quat::sIdentity(),{},{},true);
        PointConstraintSettings end;
        end.mPoint1=end.mPoint2=j(p);
        join(end,upper,weight);
    }

    // A height-field edit can lift a patch through an entire thin stone
    // between collision updates. Transfer the change in support height
    // before replacing the triangles so the body remains on the solid side.
    void supportRaisedBed(int lx,int lz,int hx,int hz){
        auto height=[&](const std::vector<float>& data,float x,float z){
            float u=std::clamp((x+24)/cell,0.f,float(grid-1)-.001f);
            float w=std::clamp((z+24)/cell,0.f,float(grid-1)-.001f);
            int i=int(u),j=int(w);u-=i;w-=j;
            auto p=data.data()+j*grid+i;
            return (1-w)*((1-u)*p[0]+u*p[1])+w*((1-u)*p[grid]+u*p[grid+1]);
        };
        for(auto& bundle:bundles)for(auto& part:bundle.parts){
            if(part.model!=Disk&&part.model!=TideTuft&&part.model!=SandClod&&
               (part.model<Granite||part.model>=FirstShard))continue;
            V pos=v(api().GetPosition(part.id));
            if(pos.x<lx*cell-24.5f||pos.x>hx*cell-23.5f||pos.z<lz*cell-24.5f||pos.z>hz*cell-23.5f)continue;
            float before=height(heights,pos.x,pos.z);
            float after=height(bedUpdate,pos.x,pos.z);
            float rise=after-before;
            bool plate=part.model==Disk;
            if(plate){
                // A thin plate can bridge several cells. The rim may
                // rise while the centre of its supporting patch is still.
                Quat turn=api().GetRotation(part.id);
                for(int j=0;j<20;j++){
                    float a=6.283185307f*j/20;
                    V rim=pos+v(turn*Vec3(cosf(a)*diskSize.x,0.f,sinf(a)*diskSize.z)*part.scale);
                    rise=std::max(rise,height(bedUpdate,rim.x,rim.z)-height(heights,rim.x,rim.z));
                }
            }
            if(rise<(plate?.00021f:.005f))continue;
            const Body* body=sim->GetBodyLockInterfaceNoLock().TryGetBody(part.id);
            if(!body)continue;
            float bottom=body->GetWorldSpaceBounds().mMin.GetY();
            float lift=std::min(rise,after-bottom+.002f);
            if(lift<(plate?.00018f:.004f))continue;
            pos.y+=lift;
            api().SetPosition(part.id,j(pos),EActivation::Activate);
            Vec3 vel=api().GetLinearVelocity(part.id);
            if(vel.GetY()<0)api().SetLinearVelocity(part.id,{vel.GetX(),0.f,vel.GetZ()});
        }
    }
    // A one-sided height field cannot recover a thin body once an
    // edit has closed above it. Keep the centre on the solid side of
    // the local tangent plane and discard only inward normal velocity.
    void supportPlate(const BodyView& b){
        bool leaf=b.model==Kindling;
        if(!leaf&&b.model!=Disk)return;
        auto& bodies=api();
        V p=v(bodies.GetPosition(b.id));
        float bed=coast.ground(p.x,p.z);
        if(p.y>bed+.17f*b.scale)return;
        constexpr float step=.038f;
        V n=norm({coast.ground(p.x-step,p.z)-coast.ground(p.x+step,p.z),
                  2*step,coast.ground(p.x,p.z-step)-coast.ground(p.x,p.z+step)});
        V local=v(bodies.GetRotation(b.id).Conjugated()*j(n));
        float support=leaf?.0064f+.025f*fabsf(local.x)+.061f*fabsf(local.z):.915f*len(mul(local,diskSize));
        float depth=b.scale*support-(p.y-bed)*n.y;
        if(depth<.00087f)return;
        auto vel=bodies.GetLinearVelocity(b.id);
        V correction=leaf?V{0,depth/std::max(n.y,.24f),0}:n*depth;
        bodies.SetPosition(b.id,j(p+correction),EActivation::Activate);
        float vn=vel.Dot(j(n));
        if(vn<0){
            Vec3 slide=vel-j(n)*vn;
            if(leaf)slide*=std::max(0.f,1.f+.784f*vn/std::max(.0003f,slide.Length()));
            bodies.SetLinearVelocity(b.id,slide);
        }
    }
    void syncTerrain(){
        // Update only the changed rectangle, on 4-sample boundaries for Jolt.
        int lx=grid,lz=grid,hx=-1,hz=-1;
        coast.copyBed(bedUpdate.data(),grid);
        for(int z=0;z<grid;z++)for(int x=0;x<grid;x++){
            int i=x+grid*z;
            if(std::abs(bedUpdate[i]-heights[i])<.002f)continue;
            lx=std::min(lx,x); hx=std::max(hx,x); lz=std::min(lz,z); hz=std::max(hz,z);
        }
        if(lx>hx)return;
        supportRaisedBed(lx,lz,hx,hz);
        lx&=~3;lz&=~3;hx=(hx|3)+1;hz=(hz|3)+1;
        for(int z=lz;z<hz;z++)
            std::copy_n(bedUpdate.data()+lx+grid*z,hx-lx,heights.data()+lx+grid*z);
        Vec3 prev=terrain->GetCenterOfMass();
        terrain->SetHeights(lx,lz,hx-lx,hz-lz,heights.data()+lx+grid*lz,grid,arena);
        api().NotifyShapeChanged(hits.beach,prev,false,EActivation::DontActivate);
        api().ActivateBodiesInAABox(AABox(Vec3(lx*cell-24.3f,-6,lz*cell-24.3f),Vec3(hx*cell-23.7f,6,hz*cell-23.7f)),
            BroadPhaseLayerFilter(),ObjectLayerFilter());
    }

    // The compressed patch follows the rock's underside, not the mouse ray.
    // Integrate over horizontal distance, so stationary pressure cannot drill
    // indefinitely and a quick stroke leaves a continuous wake of raised sand.
    void scrape(V contact){
        V pos=v(api().GetPosition(held));
        V shift=pos-lastScrape;
        float distance=sqrtf(shift.x*shift.x+shift.z*shift.z);
        V up=v(api().GetRotation(held).Conjugated()*Vec3::sAxisY());
        float support=len(mul(up,plowSize))*plowScale;
        float radius=std::clamp(.171f*plowScale,.18f,.63f);
        float pressure=std::clamp(.27f+(contact.y-desired.y)*4.5f,0.f,1.f);
        if(pressure==0||pos.y-support>coast.ground(pos.x,pos.z)+.058f){
            lastScrape=pos;
            return;
        }
        if(distance<.024f)return;
        int samples=std::clamp(int(ceilf(distance/.065f)),1,10);
        for(int i=1;i<=samples;i++){
            V pt=lastScrape+shift*(float(i)/samples);
            float incision=coast.originalBed(pt.x,pt.z)-coast.ground(pt.x,pt.z);
            float regolith=std::clamp(1.f-incision/(.073f+.312f*radius),0.f,1.f);
            coast.imprint(pt.x,pt.z,radius,std::min(.041f,distance*.347f/samples)*pressure*regolith);
        }
        lastScrape=pos;
    }

    void extendBeach(){
        // Continue the moving 48 m patch across the full playable
        // footprint. A plate can skip beyond the last deformable cell
        // before it sinks. The outer beds have the same elevations as
        // the rays and share the edge samples of the editable field.
        constexpr int count=256;
        constexpr float cellWidth=48.f/(count-1);
        std::vector<float> sample(count*count);
        for(int z=-2;z<=2;z++)for(int x=-2;x<=2;x++){
            if(!x&&!z)continue;
            float x0=48.f*x-24.f,z0=48.f*z-24.f;
            // Keep the high-resolution ring around the playable core.
            // Distant tiles are below the long-wave part of the mesh.
            int n=(std::abs(x)<2&&std::abs(z)<2)?count:64;
            float step=n==count?cellWidth:48.f/(n-1);
            for(int j=0;j<n;++j)for(int i=0;i<n;++i){
                float X=x0+i*step,Z=z0+j*step;
                sample[j*n+i]=std::abs(X)<=24.f&&std::abs(Z)<=24.f
                    ?coast.ground(X,Z):coast.originalBed(X,Z);
            }
            HeightFieldShapeSettings settings(sample.data(),Vec3(x0,0,z0),Vec3(step,1,step),n);
            settings.mBlockSize=4;
            auto floor=settings.Create();
            if(!floor.IsValid())throw std::runtime_error("Can't construct outer seabed");
            anchor(floor.Get(),{});
        }
    }
    void placeBeach(const std::vector<Collider>& rocks){
        grid=(layout>=5&&layout<=7)||layout==10?512:256;
        cell=48.f/(grid-1);
        heights.resize(grid*grid);bedUpdate.resize(grid*grid);
        coast.copyBed(heights.data(),grid);
        HeightFieldShapeSettings settings(heights.data(),Vec3(-24,0,-24),Vec3(cell,1,cell),grid);
        settings.mBlockSize=4;
        settings.mMinHeightValue=-6;
        settings.mMaxHeightValue=6;
        auto ground=settings.Create();
        if(!ground.IsValid())throw std::runtime_error("Can't construct beach collider");
        terrain=static_cast<HeightFieldShape*>(ground.Get().GetPtr());
        hits.beach=anchor(terrain,{});
        for(const auto& rock:rocks){
            if(std::min({rock.radii.x,rock.radii.y,rock.radii.z})<.013f)continue;
            Vec3 points[30];int n=0;
            for(int i=0;i<30;i++){
                float h=1-2.f*i/29, a=i*2.39996323f, radius=sqrtf(std::max(0.f,1-h*h));
                points[n++]=j(mul(rock.radii,{cosf(a)*radius,h,sinf(a)*radius}));
            }
            auto shape=ConvexHullShapeSettings(points,n,.003f).Create();
            if(shape.IsValid())anchor(shape.Get(),rock.center);
        }
        // A scattering of grab-able stones from the dry shore to the swash line.
        auto placeStone=[&](Model m,float x,float z,float scale,float angle){
            start();
            float k=m==FlatStone?.052f:(m==LongStone||m==SandStone?.081f:.107f);
            V pos={x,coast.ground(x,z)+k*scale+.015f,z};
            float kg=1.07f*scale*scale*scale;
            add(m,pos,white,kg,scale,Quat::sRotation(Vec3::sAxisY(),angle));
        };
        if(layout==6||layout==10)return;
        if(layout==5){
            placeStone(LongStone,7.88f,2.77f,3.8f,.17f);
            placeStone(RoundStone,-7.95f,3.67f,4.87f,.95f);
            placeStone(BeigeStone,-4.76f,7.94f,6.18f,.65f);
            placeStone(FlatStone,-.92f,3.91f,.92f,.23f);
            placeStone(FlatStone,3.48f,-.35f,.86f,.86f);
            placeStone(LongStone,-5.22f,-2.44f,2.51f,.28f);
            placeStone(SandStone,9.42f,14.f,8.48f,.35f);
            return;
        }
        if(layout==8){
            placeStone(MarbleStone,3.54f,1.187f,2.77f,.538f);
            placeStone(RoundStone,3.823f,1.473f,1.28f,2.18f);
            placeStone(BeigeStone,4.181f,1.794f,2.08f,.743f);
            placeStone(RoundStone,5.183f,1.179f,1.77f,2.34f);
            placeStone(LongStone,-5.735f,4.798f,3.575f,.34f);
            return;
        }
        if(layout==7){
            placeStone(RoundStone,-1.198f,3.294f,5.753f,.666f);
            placeStone(RoundStone,-3.53f,6.549f,2.612f,-.79f);
            placeStone(RoundStone,5.381f,6.661f,1.181f,.74f);
            placeStone(LongStone,6.199f,6.374f,1.229f,-.13f);
            placeStone(FlatStone,5.661f,5.114f,1.338f,.358f);
            placeStone(RoundStone,8.243f,3.628f,.812f,1.123f);
            placeStone(SandStone,9.174f,5.96f,1.397f,.37f);
            placeStone(RoundStone,9.456f,4.728f,.902f,.17f);
            placeStone(MarbleStone,14.912f,2.761f,6.233f,.872f);
            return;
        }
        placeStone(Granite,-.42f,-1.62f,1.58f,.33f);
        placeStone(SandStone,.98f,-.5f,1.23f,-.32f);
        placeStone(FlatStone,-.94f,-.77f,1.06f,1.25f);
        placeStone(LongStone,.22f,-2.61f,.66f,.55f);
        placeStone(BeigeStone,-1.83f,.19f,1.41f,-.12f);
        placeStone(FlatStone,.58f,1.7f,.72f,.06f);
        placeStone(Granite,1.71f,1.54f,1.23f,-.22f);
        placeStone(RoundStone,-2.07f,2.1f,3.98f,.54f);
        placeStone(Granite,-2.59f,2.53f,1.24f,.06f);
        placeStone(BeigeStone,-1.74f,2.85f,1.55f,-1.57f);
        placeStone(Granite,3.36f,1.56f,3.4f,-1.14f);
        placeStone(SandStone,3.2f,.81f,1.54f,.46f);
        placeStone(Granite,-3.96f,-2.9f,1.3f,-1.5f);
        placeStone(MarbleStone,-5.43f,-3.32f,2.89f,.6f);
        placeStone(LongStone,7.53f,-4.21f,4.5f,.4f);
        placeStone(RoundStone,-4.76f,7.88f,5.51f,.02f);
        placeStone(Granite,-3.7f,9.21f,3.2f,.22f);
        placeStone(Reef,6.42f,9.78f,4.7f,.72f);
        placeStone(FlatStone,4.9f,-2.16f,1.16f,.66f);
        placeStone(LongStone,-.64f,1.35f,.48f,.89f);
    }

    // Hydrodynamic approximation. Normal impulse from a spinning, flat stone
    // entering at a shallow angle, continuous drag and buoyancy once submerged.
    // The full felled palm uses a chain of rigidly joined tapered sections.
    // Hydrodynamic forces are sampled over that curved span, so one end can
    // be on the beach while the other is floating or being pulled by a wave.
    int trunkSlot=-1;
    BodyID anchoredPalm;
    V pivot{},trunkDelta{},trunkSag{};
    V localTree(float u)const{return trunkDelta*(u-.5f)+trunkSag*(4*u*(1-u));}
    void plant(int slot,V root,V mid,V tip)override{
        trunkSlot=slot;
        pivot=(root+tip)*.5f;trunkSag=mid-pivot;trunkDelta=tip-root;
        StaticCompoundShapeSettings body;
        for(int i=0;i<9;i++){
            float u=i/9.f;
            V a=localTree(u),b=localTree(u+1.f/9.f),d=b-a;
            float radius=.178f-.052f*u;
            body.AddShape(j((a+b)*.5f),Quat::sFromTo(Vec3::sAxisY(),j(norm(d))),
                          new CapsuleShape(std::max(.02f,len(d)*.5f-.36f*radius),radius));
        }
        body.AddShape(j(localTree(.997f)),Quat::sIdentity(),new SphereShape(.342f));
        auto shape=body.Create();
        if(!shape.IsValid())throw std::runtime_error("Palm assembly");
        shapes[PalmTree]=shape.Get();anchoredPalm=anchor(shape.Get(),pivot);
    }
    int topple(V vel,V spin)override{
        if(anchoredPalm.IsInvalid())return -1;
        api().RemoveBody(anchoredPalm);api().DestroyBody(anchoredPalm);anchoredPalm=BodyID();
        start();
        auto id=add(PalmTree,pivot,white,53.f,1,Quat::sIdentity(),vel,spin);
        return (int)id.GetIndexAndSequenceNumber();
    }
    // An edit in the film can continue with the same body somewhere else.
    void place(int id,V position,Q turn)override{
        BodyID key((uint32_t)id);
        if(id==-1||!api().IsAdded(key))return;
        api().SetPositionAndRotation(key,j(position),Quat(turn.x,turn.y,turn.z,turn.w).Normalized(),EActivation::Activate);
        api().SetLinearAndAngularVelocity(key,Vec3::sZero(),Vec3::sZero());
    }
    // Two trunks can be selected independently. The trunk, roots and
    // forks form a compound, with the leaves free to pass one another.
    int uproot(int slot,V base,float size,bool reflected)override{
        StaticCompoundShapeSettings tree;
        auto branch=[&](V a,V b,float radius){
            if(reflected){a.x=-a.x;a.z=-a.z;b.x=-b.x;b.z=-b.z;}
            V axis=b-a;
            float half=std::max(.011f,.5f*len(axis)-.308f*radius);
            tree.AddShape(j((a+b)*.5f-V{0,4.f,0}),Quat::sFromTo(Vec3::sAxisY(),j(norm(axis))),
                          new CapsuleShape(half,radius));
        };
        branch({0,.263f,0},{.013f,1.98f,-.236f},.155f);
        branch({.013f,1.98f,-.236f},{.192f,3.8f,-.114f},.123f);
        branch({.192f,3.8f,-.114f},{-.115f,5.831f,.219f},.096f);
        branch({-.115f,5.831f,.219f},{.366f,8.096f,1.61f},.058f);
        branch({-.11f,5.48f,.19f},{-1.08f,7.088f,-.73f},.055f);
        branch({.079f,2.38f,-.18f},{.44f,4.417f,-1.84f},.073f);
        branch({.02f,2.88f,-.2f},{1.59f,5.174f,1.28f},.057f);
        for(int i=0;i<5;i++){
            float a=1.256637f*i+.317f;
            branch({0,.63f,0},{.717f*sinf(a),.253f+.046f*(i%3),.79f*cosf(a)},.068f);
        }
        auto shape=tree.Create();
        if(!shape.IsValid())throw std::runtime_error("Tree compound");
        start();
        auto palm=shapes[PalmTree];
        shapes[PalmTree]=shape.Get();
        BodyID id=add(PalmTree,base+V{0,4.f*size,0},{1.197f,1.043f,.789f},163.f*size*size*size,size);
        shapes[PalmTree]=palm;
        bundles.back().parts.back().treeSlot=slot;
        return int(id.GetIndexAndSequenceNumber());
    }
    void floatTree(BodyView& b,float dt){
        V centre=v(api().GetPosition(b.id));
        Quat rotation=api().GetRotation(b.id);
        int submerged=0;
        for(int i=0;i<10;i++){
            float u=(i+.5f)*.1f;
            V q=centre+v(rotation*j(localTree(u)));
            float r=.174f-.052f*u;
            float level=coast.sea(q.x,q.z);
            if(q.y>level+r||level<coast.ground(q.x,q.z)+.004f)continue;
            float fraction=std::clamp(.5f+(level-q.y)/(2*r),0.f,1.f);
            V vel=v(api().GetPointVelocity(b.id,j(q)));
            coast.obstacle(q,{.342f,r,.305f});
            if(!submerged&&!b.wet&&vel.y<-.86f)coast.splash(q.x,q.z,.542f,-vel.y*1.35f);
            ++submerged;
            float slopeX=coast.sea(q.x-.19f,q.z)-coast.sea(q.x+.19f,q.z);
            float slopeZ=coast.sea(q.x,q.z-.19f)-coast.sea(q.x,q.z+.19f);
            V acc=V{slopeX*6.32f,9.81f*1.691f,slopeZ*6.32f}-vel*(2.45f+.35f*len(vel));
            api().AddImpulse(b.id,j(acc*(b.mass*.1f*dt*fraction)),j(q));
        }
        b.wet=submerged>0;
    }
    void water(BodyView& b,V p,float dt){
        if(b.model==PalmTree){floatTree(b,dt);return;}
        if(b.model==PalmSection&&p.y<coast.ground(p.x,p.z)+.193f*b.scale&&api().IsActive(b.id)&&held!=b.id){
            // Static friction resists rolling in a shallow depression.
            Vec3 angular=api().GetAngularVelocity(b.id),vel=api().GetLinearVelocity(b.id);
            float horizontal=std::sqrt(vel.GetX()*vel.GetX()+vel.GetZ()*vel.GetZ());
            if(horizontal<1.74f){
                float friction=std::max(.0f,1.f-.293f*9.81f*dt/std::max(.003f,horizontal));
                api().SetLinearAndAngularVelocity(b.id,Vec3(vel.GetX()*friction,vel.GetY(),vel.GetZ()*friction),angular*friction);
            }
        }
        if(layout==10&&(b.model==CampCobble||b.model==WedgeWood||b.model==SplitWood||b.model==HalfSection)
           &&p.y<coast.ground(p.x,p.z)+(b.model==CampCobble?.171f:.147f)*b.scale&&api().IsActive(b.id)&&held!=b.id){
            // Heavy pieces settle into loose sand, which resists slow
            // sliding and rolling on the slope.
            Vec3 turn=api().GetAngularVelocity(b.id),vel=api().GetLinearVelocity(b.id);
            float slide=std::sqrt(vel.GetX()*vel.GetX()+vel.GetZ()*vel.GetZ());
            if(slide<1.1f){
                float keep=std::max(0.f,1.f-.61f*9.81f*dt/std::max(.003f,slide+.12f*turn.Length()));
                api().SetLinearAndAngularVelocity(b.id,Vec3(vel.GetX()*keep,vel.GetY(),vel.GetZ()*keep),turn*keep);
            }
        }
        if(p.y>1.55f||p.z< -7||!api().IsActive(b.id))return;
        float surface=coast.sea(p.x,p.z);
        const float h=b.scale*(b.model>=FirstShard?.066f:b.model==Flint?.114f:b.model>=Granite?.091f:b.model==Gel?gelRadius:b.model==Crystal?1.f:b.model==Disk?.018f:b.model==Brick?.13f:b.model==Hoop?.097f:
            b.model>=Chest?.114f:.235f);
        const float depth=surface+h-p.y;
        b.cooldown-=dt;
        if(depth<=0||coast.ground(p.x,p.z)>surface-.004f){
            b.wet=false;
            return;
        }
        Vec3 linear,spin;api().GetLinearAndAngularVelocity(b.id,linear,spin);
        V vel=v(linear);
        if(!b.wet&&b.cooldown<=0&&vel.y<-.65f){
            float spread=std::clamp(std::max(.15f*b.scale,h)*1.8f,.21f,1.1f);
            coast.splash(p.x,p.z,spread,std::clamp(len(vel)*.61f,1.f,14.f));
            b.cooldown=.065f;
            float lateral=sqrtf(vel.x*vel.x+vel.z*vel.z);
            V axis=v(api().GetRotation(b.id)*Vec3::sAxisY());
            if(b.model==Disk&&lateral>6.75f&&-vel.y<lateral*.59f&&std::abs(axis.y)>.86f&&spin.LengthSq()>16){
                float lift=std::min({3.4f,.078f*lateral+.31f*(-vel.y),.85f*(-vel.y)+.11f});
                float rebound=std::min(std::max(.54f,lift),-.99f*vel.y+.1f);
                api().SetPosition(b.id,j({p.x,surface+h+.008f,p.z}),EActivation::Activate);
                api().SetLinearAndAngularVelocity(b.id,Vec3(vel.x*.755f,rebound,vel.z*.755f),spin*.85f);
                ++rebounds;
                return;
            }
        }
        b.wet=true;
        float fraction=std::min(1.f,depth/(2*h));
        float buoy=(b.model==Brick||b.model==PalmSection||b.model==SplitWood)?1.87f:b.model==Disk||b.model==Crystal||b.model>=Granite?.42f:b.model==Chrome?.21f:b.model==TideTuft?.872f:b.model==SandClod?.596f:b.model==SmoothBall?1.55f:1.04f;
        vel.y+=9.81f*dt*buoy*fraction;
        vel=vel/(1+dt*fraction*(1.9f+.45f*len(vel)));
        api().SetLinearAndAngularVelocity(b.id,j(vel),spin/(1+dt*2.4f*fraction));
    }

public:
    Demo(std::vector<Mesh>& meshes,Coast& c):coast(c),offset(int(meshes.size())){
        for(int i=0;i<ModelCount;i++)meshes.emplace_back(makeModel(Model(i)));
        for(auto kind:{Gel,Hoop,SmoothBall,Enamel,QuartzRing,QuartzHead,Gumdrop,BallLens})
            skinRest[kind]=meshes[offset+kind].vertices;
        cage.prepare(skinRest[QuartzHead]);
        Array<Vec3> cloud;
        const auto& vertices=meshes[offset+Disk].vertices;
        for(size_t i=0;i<vertices.size();i+=11)cloud.push_back(j(vertices[i].pos));
        auto hull=ConvexHullShapeSettings(cloud,.00154f).Create();
        if(!hull.IsValid())throw std::runtime_error("Can't construct stone hull");
        shapes[Disk]=hull.Get();
        for(int i=Granite;i<FirstShard;i++){
            const auto& scan=meshes[offset+i].vertices;cloud.clear();
            auto stride=std::max<size_t>(1,scan.size()/1400);
            for(size_t k=0;k<scan.size();k+=stride)cloud.push_back(j(scan[k].pos));
            auto shape=ConvexHullShapeSettings(cloud,.003f).Create();
            if(!shape.IsValid())throw std::runtime_error("Rock collider construction failed");
            shapes[i]=shape.Get();
        }
        shapes[Chrome]=shapes[SmoothBall]=new SphereShape(.235f);
        shapes[TideTuft]=new SphereShape(.109f);
        shapes[SandClod]=new SphereShape(.105f);
        shapes[Crystal]=new SphereShape(1.f);
        for(int i=0;i<ringPieces;i++){
            const auto& arc=meshes[offset+FirstArc+i];
            Array<Vec3> points;
            for(auto& q:arc.vertices)points.push_back(j(q.pos));
            auto hull=ConvexHullShapeSettings(points,.0014f).Create();
            if(!hull.IsValid())throw std::runtime_error("Torus fragment hull");
            shapes[FirstArc+i]=hull.Get();
        }
        // The small test sculpt uses a detailed contact compound up close.
        // A rounded convex core keeps a broad brow and flatter contact patches
        // for the avalanche, so a resting heap resists rolling downhill.
        StaticCompoundShapeSettings figure;
        figure.AddShape({0,.028f,.052f},Quat::sIdentity(),new SphereShape(.191f));
        figure.AddShape({0,-.153f,-.132f},Quat::sIdentity(),new SphereShape(.106f));
        for(float sign:{-1.f,1.f}){
            figure.AddShape({sign*.104f,.044f,-.099f},Quat::sIdentity(),new SphereShape(.105f));
            figure.AddShape({sign*.261f,.023f,.086f},Quat::sIdentity(),new SphereShape(.086f));
            figure.AddShape({sign*.316f,.055f,.104f},Quat::sIdentity(),new SphereShape(.042f));
        }
        auto form=figure.Create();
        if(!form.IsValid())throw std::runtime_error("Compound sculpt");
        shapes[Monkey]=shapes[QuartzHead]=shapes[Enamel]=form.Get();
        shapes[DenseForm]=new BoxShape({.237f,.193f,.199f},.146f);
        roundCore=new SphereShape(.247f);
        StaticCompoundShapeSettings wire;
        for(int k=0;k<19;k++){
            float angle=(k+.5f)*pi/19;
            wire.AddShape({.479f*cosf(angle),.479f*sinf(angle),0},Quat::sRotation(Vec3::sAxisZ(),angle),new CylinderShape(.0396f,.011f,.003f));
        }
        auto handleForm=wire.Create();
        if(!handleForm.IsValid())throw std::runtime_error("Bucket handle");
        shapes[Bail]=handleForm.Get();
        shapes[PalmSection]=new CylinderShape(.602f,.161f,.009f);
        shapes[Kindling]=new BoxShape({.037f,.0095f,.081f},.002f);
        shapes[StubWood]=new CylinderShape(.165f,.161f,.009f);
        {
            for(Model m:{HalfSection,SplitWood,WedgeWood}){
                float z=m==HalfSection?-.0685f:m==SplitWood?-.098f:-.1031f;
                float sector=m==HalfSection?1.f:m==SplitWood?.5f:1.f/3.f;
                Array<Vec3> cloud;
                for(float side:{-1.f,1.f}){
                    cloud.emplace_back(0,.596f*side,z);
                    for(int i=0;i<15;i++){
                        float a=(i/14.f-.5f)*pi*sector;
                        cloud.emplace_back(.161f*sinf(a),.596f*side,.161f*cosf(a)+z);
                    }
                }
                auto form=ConvexHullShapeSettings(cloud,.0039f).Create();
                if(!form.IsValid())throw std::runtime_error("Split log collision hull");
                shapes[m]=form.Get();
            }
            Array<Vec3> blade;
            auto& points=meshes[offset+AxeStone].vertices;
            for(size_t i=0;i<points.size();i+=17)blade.push_back(j(points[i].pos));
            auto stone=ConvexHullShapeSettings(blade,.0013f).Create();
            if(!stone.IsValid())throw std::runtime_error("Stone edge collision hull");
            shapes[AxeStone]=stone.Get();
            for(Model m:{CampBlade,CampCobble}){
                Array<Vec3> cloud;
                auto& skin=meshes[offset+m].vertices;
                for(size_t i=0;i<skin.size();i+=23)cloud.push_back(j(skin[i].pos));
                auto form=ConvexHullShapeSettings(cloud,.0019f).Create();
                if(!form.IsValid())throw std::runtime_error("Camp stone collision hull");
                shapes[m]=form.Get();
            }
        }
        shapes[ColorCube]=new BoxShape({.219f,.219f,.219f},.011f);
        shapes[MirrorBlock]=new BoxShape({.384f,.384f,.384f},.007f);
        shapes[Ember]=new SphereShape(.216f);
        {
            // Moving palace. Keep the centre open, including the slot in
            // the roof, with a compound of floors, walls and colonnades.
            StaticCompoundShapeSettings building;
            auto slab=[&](V p,V h){
                building.AddShape(j(p),Quat::sIdentity(),new BoxShape(j(h),.038f));
            };
            slab({0,-7.615f,0},{10.719f,.436f,18.02f});
            for(float side:{-1.f,1.f}){
                slab({0,-.479f,17.862f*side},{10.69f,6.712f,.16f});
                slab({10.574f*side,-.479f,0},{.163f,6.712f,17.93f});
                auto roofRot=Quat::sRotation(Vec3::sAxisZ(),-.154f*side);
                building.AddShape({6.839f*side,6.263f,0},roofRot,new BoxShape({4.626f,.203f,18.54f},.036f));
                slab({0,6.359f,13.98f*side},{2.367f,.226f,4.466f});
                slab({4.12f*side,-3.213f,0},{1.98f,.214f,9.83f});
                for(int j=-2;j<=3;j++)
                    building.AddShape({2.414f*side,-.916f,3.717f*j-1.84f},Quat::sIdentity(),new CylinderShape(6.184f,.216f,.012f));
            }
            auto composite=building.Create();
            if(!composite.IsValid())throw std::runtime_error("Compound architecture");
            shapes[Pavilion]=composite.Get();
        }
        StaticCompoundShapeSettings braided;
        for(int i=0;i<36;i++){
            float a=2*pi*i/36;
            Vec3 p=.124f*Vec3(sinf(a)+2*sinf(2*a),cosf(a)-2*cosf(2*a),-1.6f*sinf(3*a));
            braided.AddShape(p,Quat::sIdentity(),new SphereShape(.074f));
        }
        auto knot=braided.Create();if(!knot.IsValid())throw std::runtime_error("Trefoil collider");
        shapes[Trefoil]=knot.Get();
        shapes[Gel]=new SphereShape(gelRadius);
        for(int k=0;k<shardCount;k++){
            Wedge wedge(k);
            Vec3 points[6];for(int i=0;i<6;i++)points[i]=j(wedge.points[i]);
            auto part=ConvexHullShapeSettings(points,6,.002f).Create();
            if(!part.IsValid())throw std::runtime_error("Can't construct shard shape");
            shapes[FirstShard+k]=part.Get();
        }
        shapes[Brick]=new BoxShape(j(blockSize),.012f);
        for(int i=Chest;i<=Boot;i++)shapes[i]=new BoxShape(j(suitSize[i-Chest]),.036f);
        // A rigid protective cuff is a compound of the same palm and
        // forearm, with their masses combined and both surfaces rendered.
        StaticCompoundShapeSettings sleeve;
        sleeve.AddShape(Vec3::sZero(),Quat::sIdentity(),shapes[Forearm]);
        sleeve.AddShape({0,-.225f,0},Quat::sIdentity(),shapes[Palm]);
        auto cuff=sleeve.Create();
        if(!cuff.IsValid())throw std::runtime_error("Compound wrist");
        wristAssembly=cuff.Get();
        shapes[Link]=new SphereShape(.077f);
        // Capsule chords leave a real hole through which a peg or other ring can pass.
        StaticCompoundShapeSettings ring;
        constexpr int subdivisions=20;
        ShapeRefC arc=new CapsuleShape(R*sinf(pi/subdivisions),r);
        for(int i=0;i<subdivisions;i++){
            float a=2*pi*i/subdivisions;
            ring.AddShape(R*cosf(pi/subdivisions)*Vec3(cosf(a),0,sinf(a)),
                Quat::sFromTo(Vec3::sAxisY(),Vec3(-sinf(a),0,cosf(a))),arc);
        }
        auto result=ring.Create();
        if(!result.IsValid())throw std::runtime_error("Can't construct hoop");
        shapes[Hoop]=shapes[Halo]=shapes[QuartzRing]=result.Get();
        StaticCompoundShapeSettings pail;
        pail.AddShape(Vec3(0,-staveHeight+.03f,0),Quat::sIdentity(),new CylinderShape(.026f,.404f,.005f));
        ShapeRefC stave=new BoxShape(j(staveHalf()),.004f);
        for(int i=0;i<staveCount;i++)pail.AddShape(j(staveAxis(i)*staveRadius),Quat::sRotation(Vec3::sAxisY(),2*pi*i/staveCount),stave);
        auto pailResult=pail.Create();
        if(!pailResult.IsValid())throw std::runtime_error("Can't construct pail");
        shapes[Pail]=pailResult.Get();
        filters=new GroupFilterTable(15);
        filters->DisableCollision(0,1);filters->DisableCollision(0,2);
        for(int n:{3,9}){
            filters->DisableCollision(0,n);filters->DisableCollision(n,n+1);
            filters->DisableCollision(n+1,n+2);filters->DisableCollision(1,n+3);
            filters->DisableCollision(n+3,n+4);filters->DisableCollision(n+4,n+5);
        }
    }
    void reset(bool inside,const std::vector<Collider>& rocks,const Mesh* scenery,int scene,float surfaceScale)override{
        // A cut between tabletop exercises starts with a fresh contact
        // cache and body identifiers, even after jumping to a chapter.
        ShapeRefC retained;
        if(!scenery&&inside&&hall&&scene==layout&&(layout==1||layout==2))retained=hallSurface;
        layout=scene;
        stressWorkers.reset();stressArena.reset();
        pending.clear();batch=false;hallSurface=nullptr;
        anchoredPalm=BodyID();trunkSlot=-1;
        cutter=held=tracked=BodyID();orienting=false; hits.beach=BodyID(); hits.n=0;hits.broken=0;
        rng.seed(1237); clock=group=0; total=rebounds=0;
        fixed.clear(); bundles.clear();terrain=nullptr;
        hall=inside;
        sim=std::make_unique<PhysicsSystem>();
        sim->Init(8192,0,65536,32768,rules,rules,rules);
        auto conf=sim->GetPhysicsSettings();
        conf.mNumVelocitySteps=14;conf.mNumPositionSteps=4;
        hits.compacted=!inside&&scene==10;
        if(!inside&&(scene==7||scene==10)){
            conf.mPenetrationSlop=.00086f;
            conf.mSpeculativeContactDistance=.0034f;
            conf.mLinearCastMaxPenetration=.047f;
        }
        sim->SetPhysicsSettings(conf);
        sim->SetContactListener(&hits);
        if(retained){hallSurface=retained;anchor(hallSurface,{});}
        const bool meshReady=retained!=nullptr||installScene(scenery,surfaceScale);
        if(hall){
            if(layout==4)stress(0);
            else if(layout==2){
                for(auto& tree:rocks){
                    auto shape=new CylinderShape(tree.radii.y,tree.radii.x,std::min(tree.radii.x*.2f,.013f));
                    anchor(shape,tree.center);
                }
            }else if(layout>0)hallBounds(meshReady);
            else placeHall(meshReady);
        }
        else if(meshReady)placeBeach({});
        else placeBeach(rocks);
        if(!hall)extendBeach();
        sim->OptimizeBroadPhase();
    }
    void clothContacts(float scale,std::vector<FabricContact>& out)const override{
        out.clear();
        if(total>2200)return;
        for(auto& bundle:bundles){
            for(auto& part:bundle.parts){
                V p=v(api().GetPosition(part.id));
                float panelX=layout==1?-2.34f:-2.86f,panelZ=layout==1?3.696f:-2.163f;
                if(fabsf(p.x/scale-panelX)>1.386f||fabsf(p.z/scale-panelZ)>2.137f||fabsf(p.y/scale-1.773f)>2.151f)continue;
                auto m=part.model;
                float r=m==Crystal?1.f:m==Brick?.317f:m==Hoop?.37f:m==Pail?.428f:m==Bail?.035f:
                        (m>=Chest&&m<=Boot)?.143f:m>=FirstShard?.093f:.232f;
                int id=int(part.id.GetIndexAndSequenceNumber());
                V vel=v(api().GetLinearVelocity(part.id));
                out.push_back({id,p,vel,r*part.scale,part.mass});
                if(m==Enamel){
                    auto turn=api().GetRotation(part.id);
                    V spin=v(api().GetAngularVelocity(part.id));
                    for(float sign:{-1.f,1.f}){
                        V off=v(turn*Vec3(.269f*sign,.032f,.084f))*part.scale;
                        out.push_back({id,p+off,vel+cross(spin,off),.086f*part.scale,.32f*part.mass});
                    }
                }
            }
        }
    }
    // A twist motor around the existing neck axis leaves the head free
    // to pitch and roll. A torque limit prevents the motor from dragging
    // the whole upper body along the floor.
    void turnHead(int root,float angle,bool enabled)override{
        for(auto& bundle:bundles){
            if(bundle.parts.size()!=15||bundle.parts.front().model!=Chest||
               bundle.parts.front().id!=BodyID((uint32_t)root))continue;
            auto* neck=static_cast<SwingTwistConstraint*>(bundle.joints[1].GetPtr());
            if(!enabled){
                neck->SetTwistMotorState(EMotorState::Off);
                return;
            }
            neck->SetTwistMaxAngle(1.716f);neck->SetTwistMinAngle(-1.716f);
            auto& motor=neck->GetTwistMotorSettings();
            motor.mSpringSettings.mFrequency=9.85f;
            motor.mSpringSettings.mDamping=1.04f;
            motor.SetTorqueLimit(32.4f);
            neck->SetTargetOrientationCS(Quat::sRotation(Vec3::sAxisX(),angle));
            neck->SetTwistMotorState(EMotorState::Position);
            api().ActivateBody(bundle.parts[2].id);
            return;
        }
    }
    // These are temporary contact constraints. The simulated hand or knee
    // stays on the narrow rail while the other joints are free to swing.
    void snag(int id,int limb,V pin,V local)override{
        for(auto& bundle:bundles){
            if(bundle.parts.empty()||bundle.parts.front().model!=Chest||
               bundle.parts.front().id!=BodyID((uint32_t)id))continue;
            if(bundle.joints.size()==bundle.parts.size()){
                sim->RemoveConstraint(bundle.joints.back());
                bundle.joints.pop_back();
            }
            if(limb<0||limb>=int(bundle.parts.size()))return;
            BodyID part=bundle.parts[limb].id;
            PointConstraintSettings link;
            link.mPoint1=j(pin);
            link.mPoint2=api().GetPosition(part)+api().GetRotation(part)*j(local);
            Ref<Constraint> c=api().CreateConstraint(&link,BodyID(),part);
            sim->AddConstraint(c);
            bundle.joints.push_back(c);
            api().ActivateBody(part);
            return;
        }
    }
    int articulatedPart(int root,int part)const override{
        for(auto& bundle:bundles)if(part>=0&&part<int(bundle.parts.size())&&
          bundle.parts.front().model==Chest&&bundle.parts.front().id==BodyID((uint32_t)root))
            return (int)bundle.parts[part].id.GetIndexAndSequenceNumber();
        return -1;
    }
    void spring(int id,V impulse,float balance)override{
        // A short impulse at the soles launches a free, jointed somersault.
        for(auto& bundle:bundles){
            if(bundle.parts.size()!=15||bundle.parts.front().id!=BodyID((uint32_t)id))continue;
            for(auto& b:bundle.parts)if(b.model==Boot){
                api().AddImpulse(b.id,j(impulse)*balance);
                balance=2.f-balance;
            }
            return;
        }
    }
    void toss(int id,V linear,V angular)override{
        BodyID key((uint32_t)id);
        if(!sim->GetBodyLockInterfaceNoLock().TryGetBody(key))return;
        api().ActivateBody(key);
        api().SetLinearAndAngularVelocity(key,j(linear),j(angular));
    }
#ifdef SHOAL_QA
    void impactLimit(float value)override{hits.impactLimit=value;}
#endif
    void push(int id,V impulse)override{
        BodyID key((uint32_t)id);
        if(sim->GetBodyLockInterfaceNoLock().TryGetBody(key))api().AddImpulse(key,j(impulse));
    }
    void push(int id,V impulse,V at)override{
        BodyID key((uint32_t)id);
        if(sim->GetBodyLockInterfaceNoLock().TryGetBody(key))api().AddImpulse(key,j(impulse),j(at));
    }
    void clearLoose()override{
        orienting=false;
        for(auto& bundle:bundles)discard(bundle);
        bundles.clear();
        tracked=held=BodyID();
        hits.n=0;hits.broken=0;
    }
#ifdef SHOAL_QA
    void measureAnchors(std::vector<float>& errors)const override{
        for(auto& bundle:bundles){
            if(bundle.parts.empty()||bundle.parts.front().model!=Chest)continue;
            for(auto& link:bundle.joints){
                auto* c=static_cast<const TwoBodyConstraint*>(link.GetPtr());
                const auto& a=*c->GetBody1();
                const auto& b=*c->GetBody2();
                Vec3 x=a.GetCenterOfMassPosition()+a.GetRotation()*c->GetConstraintToBody1Matrix().GetTranslation();
                Vec3 y=b.GetCenterOfMassPosition()+b.GetRotation()*c->GetConstraintToBody2Matrix().GetTranslation();
                errors.push_back((x-y).Length()*1000.f);
            }
        }
    }
#endif
#include "avalanche.inl"
    void stress(int parts)override{
        if(!hall||parts<0)return;
        parts=std::min(parts,42000);
        held=tracked=BodyID();orienting=false; hits.n=0;hits.broken=0;
        clock=group=0; total=rebounds=0;
        fixed.clear(); bundles.clear();sim.reset();
        if(!stressArena)stressArena=std::make_unique<TempAllocatorImplWithMallocFallback>(320u<<20);
        // The calling thread participates in barrier work. On the 13900K
        // all 32 hardware threads improved throughput at the same accuracy.
        int jobs=std::clamp(int(std::thread::hardware_concurrency())-1,1,31);
#ifdef SHOAL_QA
        if(auto* w=std::getenv("LAB_JOBS")){jobs=std::clamp(std::atoi(w),1,31);stressWorkers.reset();}
#endif
        if(!stressWorkers)stressWorkers=std::make_unique<JobSystemThreadPool>(cMaxPhysicsJobs,cMaxPhysicsBarriers,jobs);
        sim=std::make_unique<PhysicsSystem>();
        sim->Init(45056,0,524288,245760,rules,rules,rules);
        auto conf=sim->GetPhysicsSettings();
        // The large test trades solver iterations for throughput. Its smaller
        // contact margin also avoids excess speculative pairs in the dense pile.
        conf.mNumVelocitySteps=6;conf.mNumPositionSteps=2;
        conf.mSpeculativeContactDistance=.007f;
        conf.mPenetrationSlop=.012f;
        conf.mMaxInFlightBodyPairs=65536;
#ifdef SHOAL_QA
        if(auto* s=std::getenv("LAB_VELOCITY_STEPS"))conf.mNumVelocitySteps=std::clamp(atoi(s),3,10);
        if(auto* s=std::getenv("LAB_POSITION_STEPS"))conf.mNumPositionSteps=std::clamp(atoi(s),1,4);
        if(auto* s=std::getenv("LAB_CACHE_LIMIT")){
            float delta=strtof(s,nullptr);
            conf.mBodyPairCacheMaxDeltaPositionSq=delta*delta;
        }
#endif
        sim->SetPhysicsSettings(conf);
        sim->SetContactListener(&hits);
        if(hallSurface)anchor(hallSurface,{});
        hallBounds(hallSurface!=nullptr);
        if(!parts)return;

        // Full-scale 1.94 m figures. All 15 colliders and 14 joints are live.
        // Small deterministic variations break the symmetry of the falling grid.
        std::mt19937 seq(95621);
        auto jitter=[&](float a){return std::uniform_real_distribution<float>(-a,a)(seq);};
        constexpr int nx=14,nz=42,perLayer=nx*nz;
        pending.clear();pending.reserve(parts);batch=true;
        for(int i=0;i<parts/15;i++){
            float x=(i%nx-.5f*(nx-1))*.86f+jitter(.017f);
            float z=((i/nx)%nz-.5f*(nz-1))*.58f+jitter(.046f);
            float y=.16f+2.29f*(i/perLayer)+jitter(.09f);
            robot({x,y,z},{jitter(.2f),jitter(.18f),jitter(.38f)},false);
        }
        // Fill the small remainder, up to 14 balls, outside the robot columns.
        for(int i=0;i<parts%15;i++){
            start();
            add(Chrome,{(i-.5f*(parts%15-1))*.6f,2.1f,12.85f},brass,2.f);
        }
        batch=false;
        auto state=api().AddBodiesPrepare(pending.data(),parts);
        api().AddBodiesFinalize(pending.data(),parts,state,EActivation::Activate);
        pending.clear();
        sim->OptimizeBroadPhase();
    }
    bool grab(V eye,V dir)override{
        orienting=false;
        RayCastResult hit;
        RRayCast ray(j(eye),j(norm(dir))*22);
        if(!sim->GetNarrowPhaseQueryNoLock().CastRay(ray,hit))return false;
        for(auto& bundle:bundles)for(auto& part:bundle.parts){
            if(part.id!=hit.mBodyID)continue;
            held=part.id;
            reach=22*hit.mFraction;
            desired=v(ray.GetPointOnRay(hit.mFraction));
            localHit=v(api().GetRotation(held).Conjugated()*(j(desired)-api().GetCenterOfMassPosition(held)));
            massHeld=part.mass;
            plowScale=!hall&&(part.model==Disk||(part.model>=Granite&&part.model<FirstShard))?part.scale:0.f;
                plowSize=part.model==Disk?diskSize:(part.model==FlatStone?V{.16f,.052f,.136f}:V{.16f,.107f,.14f});
            lastScrape=v(api().GetPosition(held));
            api().ActivateBody(held);
            return true;
        }
        return false;
    }
    void aim(V eye,V dir,float scroll)override{
        reach=std::clamp(reach+scroll*.46f,.81f,22.f);
        desired=eye+norm(dir)*reach;
    }
    void release(V extraVelocity)override{
        if(!holding())return;
        api().ActivateBody(held);
        if(layout==1&&total==54)api().SetFriction(held,.389f);
        Vec3 speed=api().GetLinearVelocity(held);
        api().SetLinearVelocity(held,j(limit(v(speed)+extraVelocity,65.f)));
        held=BodyID();orienting=false;
    }
    float cameraClearance(V eye)const override{
        // A body on the far side of the court cannot lift the lens. Bind
        // the clearance query to the viewer's local column, including the
        // short gaps between overlapping capsules in a dense pile.
        unsigned bins=0;
        for(auto& bundle:bundles){
            for(auto& part:bundle.parts){
                Vec3 pos=api().GetPosition(part.id);
                float y=pos.GetY()-eye.y;
                if(y<-.32f||y>1.82f)continue;
                float x=pos.GetX()-eye.x,z=pos.GetZ()-eye.z;
                float radius=part.model==Chest?.31f:part.model==Head||part.model==Hips?.235f:.183f;
                float h2=radius*radius-x*x-z*z;
                if(h2<=0)continue;
                float extent=sqrtf(h2);
                int a=std::clamp(int(19.f*(y-extent)),0,30);
                int b=std::clamp(int(19.f*(y+extent))+1,0,31);
                if(b>a)bins|=((1u<<b)-1u)^((1u<<a)-1u);
            }
        }
        int count=0;
        while(count<28&&(bins&(1u<<count)))++count;
        return float(count)/19.f;
    }
    float pileLevel()const override{
        // Ignore the freshly launched bodies when estimating the pile for the camera.
        std::array<int,257> height{};
        for(auto& bundle:bundles){
            for(auto& part:bundle.parts){
                Vec3 pos=api().GetPosition(part.id);
                if(fabsf(pos.GetX())>2.11f||fabsf(pos.GetZ())>6.36f||pos.GetY()<0||pos.GetY()>25.6f)continue;
                if(api().GetLinearVelocity(part.id).LengthSq()>5.f)continue;
                height[int(pos.GetY()*10)]++;
            }
        }
        int n=0;
        for(int i=256;i>0;i--){
            n+=height[i];if(n>18)return i*.1f;
        }
        return 0;
    }
    int releaseRobot(V base,V velocity,float angle,float pitch,bool fixedWrists,float size,V spin)override{
        robot(base,velocity,false,angle,true,pitch,fixedWrists,size,spin);
        return (int)bundles.back().parts.front().id.GetIndexAndSequenceNumber();
    }
    void showRobot(std::vector<Draw>& out,V base,float angle)const override{
        // A three-dimensional placement preview. The articulated figure
        // spawned at release replaces it and follows rigid-body dynamics.
        Quat turn=Quat::sRotation(Vec3::sAxisY(),angle);
        auto part=[&](Model m,V p,float rot=0){
            Quat q0=turn*Quat::sRotation(Vec3::sAxisZ(),rot);
            out.push_back({offset+int(m),pose(base+v(turn*j(p)),q(q0))});
        };
        part(Chest,{0,1.35f,0});part(Hips,{0,1.015f,0});part(Head,{0,1.775f,0});
        for(float s:{-1.f,1.f}){
            float phi=s*.822f;
            V d={sinf(phi),-cosf(phi),0},a={.241f*s,1.489f,0};
            part(UpperArm,a+d*.151f,phi);
            part(Forearm,a+d*.435f,phi);
            part(Palm,a+d*.658f,phi);
            part(Thigh,{.104f*s,.711f,0});
            part(Shin,{.104f*s,.313f,0});
            part(Boot,{.104f*s,.069f,-.044f});
        }
    }
    float impactOnFlint()const override{return hits.stoneSpeed.load(std::memory_order_relaxed);}
    // Independent hand guides apply bounded impulses to real dynamic
    // bodies. Several pieces can be held, touching each other and the
    // surrounding colliders throughout the motion.
    void steer(int id,V position,Q desiredTurn,float gain)override{
        if(id==-1)return;
        BodyID key((uint32_t)id);
        auto* body=sim->GetBodyLockInterfaceNoLock().TryGetBody(key);
        if(!body||!body->IsDynamic())return;
        float k=std::clamp(gain,.18f,1.39f);
        api().ActivateBody(key);
        auto rotation=api().GetRotation(key);
        Quat goal{desiredTurn.x,desiredTurn.y,desiredTurn.z,desiredTurn.w};
        Quat delta=goal*rotation.Conjugated();
        V axis=v(delta.GetXYZ())*(delta.GetW()<0?-1.f:1.f);
        V omega=limit(axis*(101.f*k),23.f);
        V arm=v(rotation*body->GetShape()->GetCenterOfMass());
        V offset=position-v(api().GetPosition(key));
        V aim=limit(offset*(57.4f*k),8.56f*k)+cross(omega,arm);
        V change=aim-v(api().GetLinearVelocity(key));
        float inv=body->GetMotionProperties()->GetInverseMass();
        V dv=limit(change+V{0,9.81f/120.f,0},5.48f*k);
        api().AddImpulse(key,j(dv/std::max(inv,.000001f)));
        V speed=v(api().GetAngularVelocity(key));
        api().SetAngularVelocity(key,j(speed+limit(omega-speed,11.67f*k)));
    }
    float bladeOnWood()const override{return hits.cutSpeed.load(std::memory_order_relaxed);}
    float sparkBlow()const override{return hits.pairSpeed.load(std::memory_order_relaxed);}
    int meshId(Prop type)const override{
        static constexpr Model ids[]={Disk,FlatStone,SmoothBall,Chrome,Brick,Hoop,Crystal,Chrome,PalmSection,SplitWood,MirrorBlock,Trefoil,Ember,Granite,FlatStone,RoundStone,SandStone,LongStone,MarbleStone,Pavilion,Halo,Pail,Monkey,DenseForm,Enamel,Gel,QuartzRing,QuartzHead,AxeStone,QuartzRing,PrismGlass,BallLens,ColorCube,TideTuft,SandClod,ChalkPiece,ReefSlab,TidePool,Enamel,Chrome,Hoop,Chrome,QuartzHead,Flint,Core,HalfSection,Kindling,WedgeWood,CampBlade,CampCobble,StubWood};
        static_assert(std::size(ids)==int(Prop::Count));
        return offset+int(ids[int(type)]);
    }
    int create(Prop type,V p,Q rot,V tint,float size,V velocity,V spin)override{
        Model m=Model(meshId(type)-offset);
        if(m==Gel||m==PrismGlass||m==BallLens){
            elastic(type,p,velocity,tint);
            return int(bundles.back().parts[m==PrismGlass?0:8].id.GetIndexAndSequenceNumber());
        }
        float mass=(m==SandClod?8.12f:m==TideTuft?6.22f:m==Pail?5.7f:m==Crystal?13.f:m==PalmSection?7.f:m==SplitWood?.74f:2.f)*size*size*size;
        start();
        if(layout==1&&stressArena&&(m==Monkey||m==DenseForm))mass=.983f;
        if(type==Prop::PaintedHead)mass=.262f;
        if(type==Prop::ChromeBox)mass=176.f;
        if(type==Prop::SilverBall)mass=90.7f;
        if(type==Prop::VarnishRing)mass=.229f;
        if(type==Prop::ChromeDrop)mass=10.6f;
        if(type==Prop::FlintStone)mass=49.2f;
        if(type==Prop::FlintCore)mass=42.4f;
        if(type==Prop::DryLeaf)mass=.013f*size*size;
        if(type==Prop::HalfLog)mass=3.5f*size*size*size;
        if(type==Prop::TrunkStub)mass=7.3f*size*size*size;
        if(type==Prop::WedgeLog)mass=1.17f*size*size*size;
        if(type==Prop::CampStone)mass=34.6f*size*size*size;
        if(type==Prop::WoodChip)mass=1.75f*size*size*size;
        if(type==Prop::TintedHead)mass=5.24f;
        if(type==Prop::BrittleRing&&layout==1){
            // The arc cross-sections are a few millimetres thick near
            // the cut. Use a smaller contact tolerance in this experiment.
            mass=.229f;
            auto conf=sim->GetPhysicsSettings();
            conf.mPenetrationSlop=.00138f;
            conf.mSpeculativeContactDistance=.004f;
            conf.mLinearCastMaxPenetration=.071f;
            sim->SetPhysicsSettings(conf);
        }
        if(type==Prop::Coal&&layout==1)mass=24.2f;
        auto id=add(m,p,tint,m==Pavilion?74500.f:std::clamp(mass,.04f,176.f),size,Quat(rot.x,rot.y,rot.z,rot.w),velocity,spin,false,-1,type==Prop::BrittleRing);
        if(m==Disk&&layout==7)tracked=id;
        if((m==AxeStone&&cutter.IsInvalid())||m==Flint||m==Core)cutter=id;
        if(m==Brick&&layout==1){
            auto& block=bundles.back().parts.front();
            block.tower=true;block.origin=p;
        }
        if(m==Pail){
            Quat turn{rot.x,rot.y,rot.z,rot.w};
            Vec3 offset=turn*Vec3(0,handleHeight*size,0);
            Vec3 pivot=j(p)+offset;
            auto handle=add(Bail,v(pivot),{.64f,.547f,.428f},.348f,size,turn,velocity,spin);
            HingeConstraintSettings h;
            h.mHingeAxis1=h.mHingeAxis2=turn*Vec3::sAxisX();
            h.mNormalAxis1=h.mNormalAxis2=turn*Vec3::sAxisY();
            h.mPoint1=h.mPoint2=pivot;
            h.mLimitsMin=-1.829f;h.mLimitsMax=1.829f;
            h.mMaxFrictionTorque=.281f*size*size;
            h.mMotorSettings=MotorSettings(4.14f,.867f,86.f,2.1f*size);
            join(h,id,handle);
        }
        return (int)id.GetIndexAndSequenceNumber();
    }
    bool body(int id,V& pos,Q* rot)const override{
        if(id==-1)return false;
        BodyID key((uint32_t)id);
        if(!sim->GetBodyLockInterfaceNoLock().TryGetBody(key))return false;
        pos=v(api().GetPosition(key));if(rot)*rot=q(api().GetRotation(key));return true;
    }
    void carryHandle(int id,bool lifted)override{
        BodyID key((uint32_t)id);
        for(auto& bundle:bundles){
            if(bundle.parts.size()!=2||bundle.parts.front().model!=Pail||bundle.parts.front().id!=key||bundle.joints.size()!=1)continue;
            auto hinge=static_cast<HingeConstraint*>(bundle.joints.front().GetPtr());
            hinge->SetTargetAngle(0.f);
            hinge->SetMotorState(lifted?EMotorState::Position:EMotorState::Off);
            for(auto& b:bundle.parts)api().ActivateBody(b.id);
            return;
        }
    }
    bool drive(int id,V position,Q target)override{
        if(!lead(id,position,{}))return false;
        if(layout==1&&total==54)api().SetFriction(held,.079f);
        orienting=true;targetTurn=Quat(target.x,target.y,target.z,target.w);
        return true;
    }
    bool lead(int id,V target,V local)override{
        orienting=false;
        V position{};
        if(!body(id,position,nullptr))return false;
        BodyID key((uint32_t)id);
        if(held!=key){
            for(auto& bundle:bundles)for(auto& part:bundle.parts){
                if(part.id!=key)continue;
                held=key;massHeld=part.mass;
                plowScale=!hall&&(part.model==Disk||(part.model>=Granite&&part.model<FirstShard))?part.scale:0.f;
                plowSize=part.model==Disk?diskSize:(part.model==FlatStone?V{.16f,.052f,.136f}:V{.16f,.107f,.14f});
                lastScrape=position;
                api().ActivateBody(key);break;
            }
        }
        localHit=local;desired=target;return held==key;
    }
    void remove(int id)override{
        if(id==-1)return;
        for(auto itr=bundles.begin();itr!=bundles.end();itr++){
            if(!itr->parts.empty()&&itr->parts.front().id.GetIndexAndSequenceNumber()==uint32_t(id)){
                discard(*itr);bundles.erase(itr);return;
            }
        }
    }
    bool holding()const override{return !held.IsInvalid();}
    bool track(V& p)const override{
        if(tracked.IsInvalid())return false;
        p=v(api().GetPosition(tracked));
        return true;
    }
    int count()const override{return total;}
    int awake()const override{
        return sim?int(sim->GetNumActiveBodies(EBodyType::RigidBody)):0;
    }
    int contained()const override{
        if(!hall)return 0;
        BodyID pail;float size=1;
        for(const auto& bundle:bundles){
            if(bundle.parts.front().model==Pail){pail=bundle.parts.front().id;size=bundle.parts.front().scale;break;}
        }
        if(pail.IsInvalid())return 0;
        // Test in pail-local space so this works even while tipping or tumbling.
        Vec3 base=api().GetPosition(pail);
        Quat inv=api().GetRotation(pail).Conjugated();
        int n=0;
        for(const auto& bundle:bundles)for(const auto& b:bundle.parts){
            if(b.model!=Chrome||std::abs(b.scale-.38f*size)>.0001f)continue;
            V p=v(inv*(api().GetPosition(b.id)-base))/size;
            float radius=staveRadius-staveDepth;
            if(p.x*p.x+p.z*p.z<radius*radius&&p.y>-staveHeight+.056f&&p.y<staveHeight)n++;
        }
        return n;
    }
    int stacked()const override{
        int n=0;
        for(const auto& bundle:bundles)for(const auto& b:bundle.parts){
            if(b.tower&&(api().GetPosition(b.id)-j(b.origin)).LengthSq()<.0189f*b.scale*b.scale)n++;
        }
        return n;
    }
    int skipped()const override{return rebounds;}
    int shards()const override{
        int n=0;
        for(const auto& bundle:bundles)if(bundle.parts.front().model>=FirstShard)n++;
        return n;
    }
    float deformation()const override{
        float strain=0;
        for(const auto& bundle:bundles)if(bundle.parts.front().model==Gel){
            if(detailed(bundle)){
                for(auto& bond:cage.bonds){
                    Vec3 edge=api().GetPosition(bundle.parts[bond.i].id)-api().GetPosition(bundle.parts[bond.k].id);
                    strain=std::max(strain,std::abs(edge.Length()/(bond.length*bundle.skinScale)-1));
                }
                continue;
            }
            if(bundle.skin==PrismGlass){
                for(int i=0;i<4;i++)for(int j=0;j<i;j++){
                    Vec3 edge=api().GetPosition(bundle.parts[i].id)-api().GetPosition(bundle.parts[j].id);
                    strain=std::max(strain,std::abs(edge.Length()/(tetraArm*sqrtf(8.f))-1));
                }
                continue;
            }
            if(bundle.skin==Hoop||bundle.skin==QuartzRing){
                for(int i=0;i<9;i++){
                    Vec3 axis=api().GetPosition(bundle.parts[i+9].id)-api().GetPosition(bundle.parts[i].id);
                    strain=std::max(strain,std::abs(axis.Length()/(2*R*bundle.skinScale)-1));
                }
                continue;
            }
            for(int i=0;i<8;i++)for(int bit:{1,2,4})if(!(i&bit)){
                Vec3 edge=api().GetPosition(bundle.parts[i|bit].id)-api().GetPosition(bundle.parts[i].id);
                strain=std::max(strain,std::abs(edge.Length()/(2*gelEdge*bundle.skinScale)-1));
            }
        }
        return strain;
    }
    int rings()const override{
        if(!hall)return 0;
        int n=0;
        for(const auto& bundle:bundles)for(const auto& b:bundle.parts){
            if(b.model!=Hoop&&b.model!=Halo)continue;
            V center=v(api().GetPosition(b.id));
            V axis=v(api().GetRotation(b.id)*Vec3::sAxisY());
            if(layout==1){
                // Intersect the actual upper bronze poles with each moving
                // loop. A count requires the shaft to pass through the hole.
                for(float z:{-5.576f,-1.865f,1.833f,5.536f})for(float side:{-1.f,1.f}){
                    V start{.431f*side,8.872f,z},delta{1.741f*side,-.455f,0.f};
                    float cosine=dot(delta,axis);
                    if(fabsf(cosine)<.001f)continue;
                    float t=dot(center-start,axis)/cosine;
                    if(t>0.f&&t<1.f&&len(start+delta*t-center)<(R-r)*b.scale-.006f)++n;
                }
                continue;
            }
            if(std::abs(axis.y)<.001f)continue;
            // Intersect the actual peg segment with the tilted ring plane.
            float t=dot(axis,center-peg)/axis.y;
            if(t>0&&t<2.53f&&len(peg+V{0,t,0}-center)<(R-r)*b.scale)n++;
        }
        return n;
    }
    void draw(std::vector<Draw>& out)const override{
        out.insert(out.end(),fixed.begin(),fixed.end());
        if(!anchoredPalm.IsInvalid())out.push_back({trunkSlot,pose(pivot)});
        for(auto& bundle:bundles){
            if(bundle.parts.front().model==Gel){
                if(detailed(bundle)){
                    M m=headFrame(bundle);
                    out.push_back({offset+bundle.skin,m,bundle.color,7.f,&bundle.live});
                    continue;
                }
                M m=bundle.skin==PrismGlass?prismFrame(bundle):(bundle.skin==Hoop||bundle.skin==QuartzRing)?hoopFrame(bundle):gelFrame(bundle);
                if(bundle.skin==SmoothBall||bundle.skin==BallLens){
                    float mult=1.39f;
                    for(int i=0;i<3;i++)for(int j=0;j<3;j++)m(i,j)*=mult;
                }
                out.push_back({offset+bundle.skin,m,bundle.color,0,flexSkin(bundle,m)});
                continue;
            }
            for(auto& b:bundle.parts){
                Vec3 p;Quat rot;
                api().GetPositionAndRotation(b.id,p,rot);
                if(b.model==PalmTree&&b.treeSlot>=0){
                    V foot=v(p-rot*Vec3(0,4.f*b.scale,0));
                    out.push_back({b.treeSlot,pose(foot,q(rot),white*b.scale),b.tint,0});
                }else if(b.model==PalmTree){
                    out.push_back({trunkSlot,pose(v(p),q(rot))});
                }else if(b.model==Pavilion){
                    V origin=v(p-rot*Vec3(0,7.166f,0)*b.scale);
                    out.push_back({3,pose(origin,q(rot),white*(b.scale/palaceScale)),b.tint,0});
                }else {
                    float light=b.model==Ember?-.216f:b.model==Halo?-.179f:0.f;
                    Model model=b.model==DenseForm?Monkey:b.model;
                    float detail=model==ChalkPiece?1.f:model==ReefSlab?2.f:model==TidePool?3.f:b.model==Crystal?b.scale:light*b.scale;
                    if(model==MirrorBlock||(model==Chrome&&b.mass>89.f))detail=model==MirrorBlock?4.f:5.f;
                    if(model==Hoop&&b.mass==.229f)detail=6.f;
                    if(model==QuartzHead&&b.mass>5.f)detail=8.f;
                    out.push_back({offset+model,pose(v(p),q(rot),white*b.scale),b.tint,detail});
                    if(b.model==Forearm&&bundle.parts.size()==13)
                        out.push_back({offset+Palm,pose(v(p+rot*Vec3(0,-.225f*b.scale,0)),q(rot),white*b.scale)});
                }
            }
        }
    }
    void tick(float dt)override{
        hits.stoneSpeed.store(0.f,std::memory_order_relaxed);
        hits.pairSpeed.store(0.f,std::memory_order_relaxed);hits.cutSpeed.store(0.f,std::memory_order_relaxed);
        if(!hall&&clock%8==0)syncTerrain();
        if(holding()){
            V p=v(api().GetCenterOfMassPosition(held)+api().GetRotation(held)*j(localHit));
            if(plowScale>0)scrape(p);
            V vel=v(api().GetPointVelocity(held,j(p)));
            bool blade=orienting&&held==cutter;
            bool plate=(layout==7&&held==tracked&&orienting)||blade;
            if(blade){
                // The chipped stone is asymmetric. Guide its geometric
                // centre while applying the spring force at the grip.
                p=v(api().GetPosition(held));
            }
            V accel=limit((desired-p)*460.f-vel*36.f+V{0,9.81f,0},530.f);
            if(plate){
                // The centre grip on this very light disc follows a fast
                // wrist turn. Limit both the response and the impulse.
                V velocity=limit((desired-p)*102.f,26.8f);
                accel=limit((velocity-vel)/dt+V{0,9.81f,0},2410.f);
            }
            // Split the force to keep the effective spring mass stable at a long lever arm.
            api().AddImpulse(held,j(accel*dt*massHeld*.75f));
            api().AddImpulse(held,j(accel*dt*massHeld*.25f),j(p));
            if(orienting){
                Quat delta=targetTurn*api().GetRotation(held).Conjugated();
                V correction=limit(v(delta.GetXYZ())*(delta.GetW()<0?-38.f:38.f),15.f);
                if(plate)api().SetAngularVelocity(held,j(limit(v(delta.GetXYZ())*(delta.GetW()<0?-153.f:153.f),49.f)));
                else api().SetAngularVelocity(held,api().GetAngularVelocity(held)*.68f+j(correction)*.32f);
            }else api().SetAngularVelocity(held,api().GetAngularVelocity(held)*.93f);
        }
        if(!hall||clock%30==0){
            for(auto& bundle:bundles){
                bool stale=false;
                for(auto& b:bundle.parts){
                    V p=v(api().GetPosition(b.id));
                    bool outside=layout==2?(p.y< -108||std::abs(p.x)>302||std::abs(p.z)>302):
                        layout==1&&stressArena?(p.y< -74||std::abs(p.x)>143||std::abs(p.z)>143):
                        (p.y<(hall?-8.f:-22.f)||std::abs(p.x)>80||std::abs(p.z)>95);
                    if(outside){stale=true;break;}
                    if(!hall){
                        if(b.model==Flint){
                            coast.obstacle(p,{.204f,.115f,.221f});
                        }else if(b.model>=Granite&&b.model<FirstShard&&b.scale>1.05f){
                            float r=.135f*b.scale;
                            coast.obstacle(p,{r,.695f*r,r});
                        }
                        if(b.model==PalmSection||b.model==SplitWood)coast.obstacle(p,{.18f*b.scale,.096f*b.scale,.34f*b.scale});
                        water(b,p,dt);
                    }
                }
                if(stale){discard(bundle);bundle.parts.clear();}
            }
            std::erase_if(bundles,[](const auto& b){return b.parts.empty();});
        }
        if(stressArena){
            auto result=sim->Update(dt,1,stressArena.get(),total>5500?stressWorkers.get():&workers);
            if(result!=EPhysicsUpdateError::None)
                throw std::runtime_error("Stress contact capacity exceeded");
        }else sim->Update(dt,1,&arena,&workers);
        if(!hall)for(auto& bundle:bundles)for(auto& b:bundle.parts){
            if(b.model==Disk||b.model==Kindling)supportPlate(b);
        }
        fracture();
        hits.flush(coast);
        clock++;
    }
    void launch(ThrowType type,V position,V direction,float speed,float scale)override{
        V dir=norm(direction),p=position+dir*(type==Doll?1.55f:type==Pebble?.48f:.91f);
        V vel=dir*speed;
        if(type==Doll){
            p.y=std::max(p.y,(hall?0.f:coast.ground(p.x,p.z))+1.01f);
            robot(p-V{0,1,0},vel,false);
            return;
        }
        if(type==Pebble){
            start();
            Vec3 axis=Vec3(-.14f*dir.x,1,-.14f*dir.z).Normalized();
            tracked=add(Disk,p,V{.37f,.346f,.34f},.84f*scale*scale*scale,scale,Quat::sFromTo(Vec3::sAxisY(),axis),vel,v(axis*59.f));
        }else if(type==Box){
            start();
            add(Brick,p,{.86f,.675f,.39f},1.7f,1,Quat::sRotation(Vec3::sAxisY(),random(-.64f,.64f)),vel,{4,5,1.3f});
        }else if(type==Torus){
            start();
            V axis=norm(V{.04f,1,.28f});
            add(Hoop,p,shade(),1.15f,1,Quat::sFromTo(Vec3::sAxisY(),j(axis)),vel,axis*14);
        }else if(type==PrismThrow){
            prism(p,vel,shade());
        }else if(type==Jelly){
            jelly(p,vel);
        }else if(type==ShardBall){
            start();
            add(Crystal,p,{.88f,.955f,1},1.92f,.325f,Quat::sIdentity(),vel,{1,2,-1},false,-1,true);
        }else if(type==GlassBall){
            start();
            add(Crystal,p,{.96f,.99f,1.f},4.f,.325f,Quat::sIdentity(),vel);
        }else{
            start();
            add(Chrome,p,{.87f,.915f,.95f},4.6f,1,Quat::sIdentity(),vel);
        }
    }
    void burst(V eye,V direction,int count)override{
        V d=norm(direction);
        V right=norm(cross(std::abs(d.y)>.94f?V{0,0,1}:V{0,1,0},d));
        V up=norm(cross(d,right));
        for(int i=0;i<std::clamp(count,0,480);i++){
            int layer=i/49;
            V p=eye+d*(1.16f+layer*.47f)+right*((i%7-3)*.466f)+up*(((i/7)%7-3)*.466f);
            if(hall){
                p.x=std::clamp(p.x,-6.76f,6.76f);
                p.z=std::clamp(p.z,-13.76f,13.76f);
            }
            p.y=std::max(p.y,(hall?0.f:coast.ground(p.x,p.z))+.22f);
            V u=d*(random(13,16)+layer*.67f)+right*random(-2,2)+up*random(-1,3);
            start();
            if(i%4==0)add(Chrome,p,i%12?shell:brass,2.4f,.88f,Quat::sIdentity(),u);
            else add(SmoothBall,p,shade(),1.26f,random(.58f,.91f),Quat::sIdentity(),u);
        }
    }
};
}
Physics* createPhysics(std::vector<Mesh>& meshes,Coast& coast){
    static rigid::Runtime runtime;
    return new rigid::Demo(meshes,coast);
}
}
