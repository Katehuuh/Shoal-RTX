#include "camp.h"

namespace shoal {
namespace {
constexpr float tau=6.28318530718f;
constexpr V Y{0,1,0},zero{0,0,0};
constexpr float tx=5.9f,tz=-2.14f,cut=.963f,height=5.66f,r=0.206f;
constexpr V bark{.523f,.498f,.454f},heart{.886f,.683f,.417f};
float sat(float v){return std::clamp(v,0.f,1.f);}
V ray(float a){return {cosf(a),0,sinf(a)};}
Q turn(V axis,float a){V s=axis*sinf(a*.5f);return {s.x,s.y,s.z,cosf(a*.5f)};}
V rotate(V p,float a){return {p.x,p.y*cosf(a)-p.z*sinf(a),p.y*sinf(a)+p.z*cosf(a)};}
#include "timber_shape.inl"
struct Random {
    uint32_t seed=163589;
    float rand(float a=0,float b=1){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return a+(b-a)*float(seed>>8)*(1.f/16777216.f);}
};

struct Builder : Random {
    Mesh m;
    std::vector<Mesh>& pool;
    explicit Builder(std::vector<Mesh>& meshes):pool(meshes){}
    int store() {
        int i=int(pool.size()); pool.push_back(std::move(m)); m={}; return i;
    }
    void tri(Vertex a,Vertex b,Vertex c){
        auto i=uint32_t(m.vertices.size());
        m.vertices.insert(m.vertices.end(),{a,b,c});
        m.indices.insert(m.indices.end(),{i,i+1,i+2});
    }
    void quad(Vertex a,Vertex b,Vertex c,Vertex d) {
        auto i=uint32_t(m.vertices.size());
        m.vertices.insert(m.vertices.end(),{a,b,c,d});
        m.indices.insert(m.indices.end(),{i,i+1,i+2,i,i+2,i+3});
    }
    Vertex vert(V p,V n,V col,uint32_t mat){return {p,n,{0,0},col,mat};}
    void limb(V a,V b,float l,float u,V color,int count=12,uint32_t mat=Bark,bool cap=false){
        V d=norm(b-a),ix=norm(cross(d,fabsf(d.y)<.8f?Y:V{0,0,-1})),iz=cross(ix,d);
        auto arc=[=](int j){return ix*cosf(tau*j/count)+iz*sinf(tau*j/count);};
        V tint=mat==Bark?heart:color;
        for(int j=0;j<count;++j) {
            V e=arc(j),f=arc(j+1),c=color*rand(.94f,1.055f);
            quad(vert(a+e*l,e,c,mat),vert(a+f*l,f,c,mat),vert(b+f*u,f,c,mat),vert(b+e*u,e,c,mat));
            if(cap){
                tri(vert(a,-d,tint,Wood),vert(a+e*l,-d,tint,Wood),vert(a+f*l,-d,tint,Wood));
                tri(vert(b,d,tint,Wood),vert(b+e*u,d,tint,Wood),vert(b+f*u,d,tint,Wood));
            }
        }
    }
    void lump(V p,V scale,V color,uint32_t mat,int sides=10){
        int rings=sides/2;
        float phase=rand(0,tau);
        auto node=[&](int i,int j){
            float polar=tau*(float(j)/rings-.5f)*.5f;
            V d=ray(tau*i/sides)*cosf(polar)+Y*sinf(polar);
            float wear=1.f+.083f*sinf(9*d.x+phase)*cosf(3*d.y-6*d.z);
            V q=p+mul(d,scale)*wear;
            return vert(q,norm({d.x/scale.x,d.y/scale.y,d.z/scale.z}),color*(.86f+.14f*d.y),mat);
        };
        for(int i=0;i<sides;++i)for(int j=0;j<rings;++j)
            quad(node(i,j),node(i+1,j),node(i+1,j+1),node(i,j+1));
    }
    #include "timber_mesh.inl"
    void canopy(std::array<PalmFrond,26>& fronds) {
        for(int i=0;i<16;++i){
            V d=ray(2.40f*i),p=Y*(-.5f+i*.028f);
            limb(p,p+d*.29f+Y*rand(-.02f,.22f),.134f,.053f,bark*rand(.57f,.95f),9);
        }
        for(int i=0;i<26;++i){
            V d=ray(i*2.399963f+rand(-.245f,.245f)),side=cross(d,Y);
            float f=(i+.5f)/26.f;
            float radius=rand(2.48f,3.214f);
            float reach=(.46f+.58f*sinf(3.14f*f))*radius;
            float lengthY=(-.79f+1.48f*f)*radius, arch=radius*rand(.19f,.32f), bend=rand(-.43f,.43f);
            auto stemPoint=[=](float u){
                return d*(reach*u)+side*(bend*u*u)+Y*(.37f*f-.18f+lengthY*u+4*arch*u*(1-u));
            };
            auto& branch=fronds[i];
            for(int j=0;j<=14;++j)branch.rest[j]=stemPoint(j/14.f);
            auto bind=[&](size_t first,int link){
                auto& group=branch.bound[link];
                for(size_t j=first;j<m.vertices.size();++j)group.push_back((unsigned)j);
            };
            V color={.153f+.26f*f,.247f+.30f*f,.051f+.098f*f};
            color=color*rand(.84f,1.11f);
            if(i<3)color=V{.51f,.338f,.116f}*rand(.65f,.92f);
            for(int j=0;j<14;++j){
                float t=j/14.f,s=(j+1)/14.f;
                auto first=m.vertices.size();
                limb(stemPoint(t),stemPoint(s),.038f-.034f*t,.038f-.034f*s,color*.86f,6);
                bind(first,j);
            }
            for(float sign:{-1.f,1.f})for(int j=0;j<36;++j) {
                float t=.069f+.912f*(j+rand(.09f,.89f))/36;
                float span=.15f+.585f*sinf(3.14f*powf(t,.64f));
                V tangent=norm(stemPoint(t+.01f)-stemPoint(t));
                V start=stemPoint(t);
                V along=(side*sign*(1.16f-.68f*t)+tangent*(.28f+.47f*t)-Y*rand(.36f,.91f))*span*rand(.82f,1.14f);
                V across=norm(tangent+Y*rand(-.23f,.23f));
                float curl=rand(.04f,.13f),width=rand(.017f,.036f);
                V leaf=color*rand(.77f,1.24f);
                auto blade=[&](int k,float sideSign){
                    float u=k*.2f;
                    V mid=start+along*u+Y*(curl*4*u*(1-u));
                    V n=norm(cross(along+Y*(curl*(4-8*u)),across));
                    if(n.y<0)n=-n;
                    V point=mid+(across*sideSign-n*(.41f*fabsf(sideSign)))*width*std::min(1.f,(1-u)*2.1f);
                    auto node=vert(point,norm(n+across*(.35f*sideSign)),leaf*(.84f+.23f*u),Leaf);
                    node.uv={.5f+.5f*sideSign,u};
                    return node;
                };
                auto first=m.vertices.size();
                for(int k=0;k<5;++k)for(float edge:{-1.f,1.f})
                    quad(blade(k,0),blade(k,edge),blade(k+1,edge),blade(k+1,0));
                bind(first,std::min(13,int(t*14)));
            }
        }
        for(int i=0;i<9;++i){
            V d=ray(2.4f*i);
            V pos=d*rand(.24f,.37f)-Y*rand(.11f,.41f);
            limb(zero,pos,.029f,.022f,{.4f,.33f,.1f},5);
            lump(pos,{.117f,.157f,.111f},V{.55f,.42f,.17f}*rand(.74f,1.14f),Bark,12);
        }
    }
};
}

void Camp::setup(std::vector<Mesh>& meshes){
    Builder b(meshes);
    // Masonry and logs sit at different heights on the sloping beach.
    float level=baseY(5,-3);
    for(int i=0;i<16;++i) {
        V p=ray(i*tau/16.f)*b.rand(.53f,.62f);
        p.y=baseY(5+p.x,-3+p.z)-level+.037f;
        V col=V{.49f,.45f,.40f}*b.rand(.6f,1.15f);
        b.lump(p,{b.rand(.109f,.145f),b.rand(.072f,.127f),b.rand(.12f,.164f)},col,Rock,12);
    }
    for(int i=0;i<72;++i){
        V p=ray(i*2.4f)*b.rand(.013f,.42f);
        p.y=baseY(5+p.x,-3+p.z)-level+.038f;
        b.lump(p,{.066f,.047f,.082f},i%3?V{.16f,.12f,.09f}:V{.30f,.29f,.27f},Rock,8);
    }
    stones=b.store();
    for(int i=0;i<7;++i){
        V d=ray(i*2.39996f);
        V a=d*.52f;
        a.y=baseY(5+a.x,-3+a.z)-level+.068f;
        V z=Y*(.17f+i*.054f)-d*.28f;
        b.limb(a,z,.091f,.059f,bark*b.rand(.47f,.82f),13,Bark,true);
        b.limb(a+(z-a)*.31f,z,.084f,.064f,{.14f,.104f,.081f},13,Bark,false);
    }
    logs=b.store();
    for(int i=0;i<76;++i){
        V p=ray(i*2.4f)*b.rand(.01f,.40f);
        p.y=baseY(5+p.x,-3+p.z)-level+b.rand(.058f,.109f);
        b.lump(p,{.026f,.027f,.06f},{.88f,.28f,.041f},Glow,6);
    }
    embers=b.store();
    b.limb(zero,{0,.17f,0},.034f,.009f,heart,5,Wood,true);
    chip=b.store();
    for(int i=0;i<19;++i){
        auto at=[&](int j,bool outer){
            float phi=tau*j/19;
            float h=.041f*sinf(phi),width=.073f*cosf(phi);
            float tooth=outer?.0041f*sinf(phi*13):.0113f*cosf(phi*7+.35f);
            V q{width,h,(outer?.017f:-.018f)+tooth-.209f*fabsf(width)};
            V n=norm({width*2.7f,h*4.f,outer?1.f:-1.f});
            return b.vert(q,n,outer?bark:heart,outer?Bark:Fresh);
        };
        auto a=at(i,true),c=at(i,false),d=at(i+1,false),e=at(i+1,true);
        b.tri(b.vert({0,0,.022f},{0,0,1},bark,Bark),a,e);
        b.tri(b.vert({0,0,-.029f},{0,0,-1},heart,Fresh),d,c);
        a.mat=e.mat=Fresh;a.color=e.color=heart*.68f;
        b.quad(a,c,d,e);
    }
    flake=b.store();
    b.baseTrunk();
    stump=b.store();
    b.stem(); palm=b.store();
    b.stem(0,9);midSection=b.store();b.stem(11);cutPalm=b.store();
    crossPlane=trunk(cutFraction);
    b.canopy(fronds);b.m.deformable=true;
    crownBase=b.m.vertices;crownShape=crownBase;
    crown=b.store();
    static_assert(std::size(bites)==strikes&&std::size(kerfs)==kerfCount);
    for(int i=0;i<=strikes;++i){
        b.notch(i,-1);lower[i]=b.store();
        b.notch(i, 1);upper[i]=b.store();
    }
    for(int i=0;i<=kerfCount;++i){
        b.notch(i,-1,true);sliceNear[i]=b.store();
        b.notch(i, 1,true);sliceFar[i]=b.store();
    }
    for(int k=0;k<95;++k){
        float a=b.rand(0,tau),r=b.rand(.021f,.118f);
        V center=ray(a)*r+Y*b.rand(.004f,.041f);
        V dir=ray(b.rand(.0f,tau))*b.rand(.036f,.137f);
        V amber=V{.523f,.342f,.176f}*b.rand(.43f,1.18f);
        b.limb(center-dir,center+dir+Y*b.rand(.001f,.056f),b.rand(.002f,.011f),.002f,amber,5,Fresh,true);
    }
    kindling=b.store();
}

void Camp::reset(Coast& coast){
    bed=&coast;
    fire={5,coast.ground(5,-3),-3};
    pivot={tx,coast.ground(tx,tz)+cut,tz};
    seat=pivot;crossHits=0;
    angle=omega=cooldown=clock=slide=slideSpeed=settle=dropSpeed=0;
    shaped=grounded=false;++frondVersion;
    lit=true;fireHeat=1;
    fallen=splashed=split=slowFall=false;
    damage=0;
    pieces.clear();
}
void Camp::toggleFire(){lit=!lit;}
V Camp::stemAt(float f)const{return seat+rotate(trunk(f),angle);}
V Camp::edgeTarget(int index,bool saw)const{
    const Blow& face=saw?kerfs[std::clamp(index,0,kerfCount-1)]:bites[std::clamp(index,0,strikes-1)];
    float f=saw?cutFraction:0;
    float depth=std::clamp(.646f+.311f*face.chord,.47f,.927f);
    V pt=trunk(f)+radial(f,face.phi)*(stemRadius(f)*depth);
    return seat+rotate(pt,angle);
}
bool Camp::contact(V from,V to,V velocity,bool saw){
    if(cooldown>0||split||!bed||len(velocity)<.69f)return false;
    if(saw?(angle<1.09f||crossHits==kerfCount):(damage==strikes))return false;
    float f=saw?cutFraction:0;
    V center=stemAt(f),T=rotate(slopeAt(f),angle);
    V q=to-from;
    float t=sat(dot(center-from,q)/std::max(.0000001f,dot(q,q)));
    // A continuous working-edge test catches rapid swings that move
    // through the remaining fibres between two 120 Hz samples.
    V hit=from+q*t,cut=hit-center;
    float h=dot(cut,T);
    if(fabsf(h)>.112f||len(cut-T*h)>stemRadius(f)+.027f)return false;
    const auto& face=saw?kerfs[crossHits]:bites[damage];
    V axis=rotate(radial(f,face.phi),angle);
    if(saw)++crossHits;else ++damage;
    cooldown=.248f;
    splinter(center,axis,velocity,saw?crossHits:damage);
    if(!saw&&damage==strikes){omega=.018f;slowFall=true;}
    return true;
}
void Camp::splinter(V center,V out,V incoming,int count){
    Random rng{(uint32_t)count*3539u};
    float energy=std::clamp(len(incoming)*.31f,.574f,2.77f);
    V launch=norm(out*.91f+norm(incoming)*.491f+Y*.348f);
    V tangent=norm(cross(out,Y));
    for(int i=0;i<19;++i){
        float w=rng.rand(-.09f,.09f);
        V dir=norm(launch+tangent*rng.rand(-.978f,.978f)+Y*rng.rand(-.46f,1.34f));
        V p=center+out*rng.rand(.151f,.205f)+tangent*w;
        V speed=dir*(energy*rng.rand(.512f,1.126f));
        pieces.push_back({p,speed,0,rng.rand(.076f,.354f),rng.rand(4,26)});
    }
    V p=center+out*.143f;
    V velocity=launch*energy+Y*.29f+tangent*rng.rand(-.78f,.78f);
    pieces.push_back({p,velocity,0,rng.rand(.798f,1.16f),rng.rand(3,10),true});
}
bool Camp::crosscut(){
    if(damage!=strikes||angle<1.17f||split)return false;
    crossHits=std::min(kerfCount,crossHits+1);flyChips(seat+rotate(crossPlane,angle));
    return true;
}
bool Camp::separate(V& pos,Q& rot){
    if(damage!=strikes||angle<1.17f||split)return false;
    split=true;crossHits=kerfCount;
    pos=stemAt(.154f);
    rot=turn({1,0,0},angle+.358f);
    flyChips(stemAt(.30f));
    return true;
}
void Camp::flyChips(V pos){
    Random rng{(uint32_t)(clock*2354)+4231u};
    for(int i=0;i<18;i++){
        V d=ray(rng.rand(.0f,6.283f));
        pieces.push_back({pos+d*.14f,d*rng.rand(.25f,1.48f)+Y*rng.rand(.35f,1.87f),0,
                         rng.rand(.145f,.58f),rng.rand(3,19)});
    }
}
bool Camp::chop(V eye,V direction){
    if(!bed||damage==strikes)return false;
    direction=norm(direction);
    float t=std::clamp(dot(pivot-eye,direction),.01f,6.5f);
    // Find the closest point on the curved trunk from each height.
    bool hit=false;
    for(int i=-5;i<43;++i){
        V target=pivot+trunk(i/43.f);
        t=std::clamp(dot(target-eye,direction),.01f,6.5f);
        if(len(eye+direction*t-target)<.38f){hit=true;break;}
    }
    if(!hit)return false;
    if(cooldown>0)return true;
    damage=std::min(damage+2,strikes);
    cooldown=.26f;
    splinter(pivot,radial(0,bites[damage-1].phi),direction*6.6f,damage);
    if(damage==strikes)omega=.23f;
    return true;
}
void Camp::advance(float dt){
    clock+=dt;cooldown-=dt;
    fireHeat=sat(fireHeat+(lit?dt*2.7f:-dt*1.72f));
    float bedY=bed->ground(fire.x,fire.z);
    fire.y+=(bedY-fire.y)*std::min(1.f,dt*4);
    if(bed->sea(fire.x,fire.z)>fire.y+.123f)lit=false;
    for(auto& c:pieces) {
        c.age+=dt;
        if(c.velocity.y==0&&c.velocity.x==0)continue;
        c.velocity=c.velocity*std::max(0.f,1.f-(c.wedge?.184f:1.034f)*dt);
        c.velocity.y-=9.81f*dt;
        c.pos=c.pos+c.velocity*dt;
        float y=bed->ground(c.pos.x,c.pos.z)+(c.wedge?.028f:.007f)*c.size;
        if(c.pos.y<y){
            if(c.velocity.y<-.93f)c.velocity=mul(c.velocity,{.286f,-.187f,.338f});
            else c.velocity=zero;
            c.pos.y=y;
        }
    }
    if(damage<strikes)return;
    // Until the last fibres part, the inner edge of the cut is a
    // pivot. The truncated base then slides off the stump under the
    // horizontal load from the rotating crown.
    if(slowFall)dt*=.563f;
    if(angle>.027f&&!fallen){
        slideSpeed+=dt*(3.448f*sinf(angle+.302f)-.917f*slideSpeed);
        slide+=dt*slideSpeed;
    }
    V hinge{.034f,0,.187f};
    float prior=angle;
    if(!fallen){
        // Integrate the gravity torque about the supporting end.
        omega+=dt*(1.5f*9.81f/height*sinf(angle+.296f)-.124f*omega);
        angle+=omega*dt;
    }
    if(slide<.387f&&!fallen){
        seat=pivot+hinge-rotate(hinge,angle)+V{-.186f,0,1}*slide;
    }else{
        if(!fallen){
            seat.z+=dt*slideSpeed;seat.x-=dt*slideSpeed*.186f;
        }
        dropSpeed+=dt*9.81f;
        seat.y-=dropSpeed*dt;
        float floor=bed->ground(seat.x,seat.z)+.223f;
        if(seat.y<floor){seat.y=floor;dropSpeed*=-.149f;}
    }
    // Project the curved bole above the sand along its whole length.
    // Grounding on an intermediate section can keep the tip suspended.
    float limit=1.77f;
    if(angle>1.01f){
        for(int iter=0;iter<2;iter++){
            float a=iter?limit:angle;
            for(int i=1;i<=38;i++){
                float f=float(i)/38;
                V q=trunk(f),p=seat+rotate(q,a);
                float y=bed->ground(p.x,p.z)+stemRadius(f)+.0065f;
                if(i>28)y=std::max(y,bed->sea(p.x,p.z)+.113f);
                float c=std::clamp((y-seat.y)/std::max(.031f,hypotf(q.y,q.z)),-1.f,1.f);
                limit=std::min(limit,acosf(c)-atan2f(q.z,q.y));
            }
        }
        limit=std::clamp(limit,1.021f,1.77f);
    }
    if(fallen){
        angle+=std::clamp(limit-angle,-dt*.46f,dt*.331f);
        angle=std::min(angle,limit);
    }else if(angle>limit){
        float speed=omega;
        angle=limit;
        if(!grounded&&speed>.63f){
            for(int i=1;i<=23;++i){
                float f=i/23.f;
                V p=stemAt(f);
                if(p.y<bed->ground(p.x,p.z)+stemRadius(f)+.021f)
                     bed->imprint(p.x,p.z,.243f,.018f);
            }
            grounded=true;
        }
        slideSpeed*=.149f;
        omega*=-.118f;
        if(fabsf(omega)<.069f){fallen=true;omega=0;}
    }
    V top=stemAt(1.f);
    float sea=bed->sea(top.x,top.z);
    if(!splashed&&top.y<sea+.9f&&sea>bed->ground(top.x,top.z)){
        splashed=true;bed->splash(top.x,top.z,.91f,9.3f);
    }
    if(!fallen||fabsf(prior-angle)>.0005f)settle=0;
    else settle+=dt;
    if(settle<1.6f)flexCrown(top,dt);
}
#include "frond_rig.inl"
void Camp::tick(float dt){
    if(!bed)return;
    dt=std::min(.15f,dt);
    while(dt>0){
        float h=std::min(1.f/120,dt);
        advance(h);dt-=h;
    }
}
void Camp::draw(std::vector<Draw>& out,std::vector<Particle>& p,bool hideFire)const{
    if(!bed)return;
    M site=pose(fire);
    if(!hideFire){out.push_back({stones,site});out.push_back({logs,site});}
    if(!hideFire&&fireHeat>.002f)out.push_back({embers,site,{fireHeat,fireHeat,fireHeat}});
    Q tilt=turn({1,0,0},angle);
    M fixed=pose(pivot),swing=pose(seat,tilt);
    out.push_back({stump,fixed});out.push_back({lower[damage],fixed});
    if(crossHits>0){
        M cutPose=pose(seat+rotate(crossPlane,angle),tilt);
        out.push_back({cutPalm,swing});out.push_back({sliceFar[crossHits],cutPose});
        if(!split){out.push_back({midSection,swing});out.push_back({sliceNear[crossHits],cutPose});}
    }else out.push_back({palm,swing});
    if(!split)out.push_back({upper[damage],swing});
    V top=seat+rotate(trunk(1.f),angle);
    out.push_back({crown,pose(top,tilt)});
    for(auto& c:pieces){
        float a=len(c.velocity)>.001f?c.age*c.spin:tau*.25f;
        V axis=norm(V{cosf(c.spin),0,sinf(c.spin)});
        if(c.wedge&&len(c.velocity)<.001f)axis={1,0,0};
        out.push_back({c.wedge?flake:chip,pose(c.pos,turn(axis,a),{c.size,c.size,c.size})});
    }
    if(hideFire||fireHeat<.002f)return;
    Random rand;
    float heat=fireHeat;
    auto phase=[](float v){return v-floorf(v);};
    // Wisps and sparks take separate paths. Every column has a
    // different duration, lift and travel through a shared gust.
    for(int i=0;i<40;++i){
        float t=phase(rand.rand()+clock*rand.rand(.20f,.35f));
        float w=clock*2.42f+i*2.34f+5.0f*t;
        V pos=fire+V{.36f*t+.139f*sinf(w),.55f+t*2.f,.08f*cosf(w*1.36f)+t*.11f};
        p.push_back({pos,.23f+.58f*t,{.26f,.238f,.219f,.033f*(1.f-t)*heat}});
    }
    for(int i=0;i<18;++i){
        V root=fire+ray(i*2.4f)*rand.rand(.03f,.275f)+Y*rand.rand(.12f,.28f);
        float speed=rand.rand(7.7f,15.1f),h=rand.rand(.29f,.725f);
        float radius=rand.rand(.086f,.169f);
        float flicker=.76f+.17f*sinf(speed*clock+i)+.09f*cosf(speed*.57f*clock+i*.9f);
        for(int j=0;j<12;++j){
            float t=(j+.5f)/12.f;
            float w=i*2.43f+speed*clock-t*5.2f;
            V pos=root+V{(.073f*sinf(w)+.083f)*t,t*h*flicker,.062f*cosf(.79f*w)*t}*heat;
            float size=radius*(1-.84f*t)*heat;
            float a=heat*(.105f-.089f*t);
            p.push_back({pos,size,{5.8f,1.73f-1.42f*t,.23f*(1-t),a}});
        }
    }
    for(int i=0;i<55;++i){
        float t=phase(clock*rand.rand(.39f,1.66f)+rand.rand());
        float angle0=rand.rand(0,tau);
        V pos=fire+ray(angle0+3*t)*(.12f+.16f*t)+V{.41f*t,.18f+rand.rand(.37f,1.56f)*t,0};
        p.push_back({pos,.005f+.006f*(1-t),{11.f,2.8f,.17f,.8f*(1-t)*heat}});
    }
}
}
