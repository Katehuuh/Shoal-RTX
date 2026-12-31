#include "wilds.h"
#include <random>
#include <array>
namespace shoal {
namespace {
constexpr float tau=6.28318530718f;
float ramp(float a,float b,float x){
    x=std::clamp((x-a)/(b-a),0.f,1.f);
    return x*x*(3.f-2.f*x);
}
float terrainSeed(int x,int y){
    uint32_t v=uint32_t(x)*575497ul+uint32_t(y)*0x91e10da5UL;
    v^=v>>16;v*=0x846ca68bu;v^=v>>16;
    return (v>>8u)*(1.f/8388608.f)-1;
}
float terrainNoise(float x,float z){
    int i=int(floorf(x)),j=int(floorf(z));
    float a=ramp(0,1,x-i),b=ramp(0,1,z-j);
    return (1-b)*((1-a)*terrainSeed(i,j)+a*terrainSeed(i+1,j))+
        b*((1-a)*terrainSeed(i,j+1)+a*terrainSeed(i+1,j+1));
}
}
// Grow leaves from the actual terraces. The height atlas is temporary, so
// hidden faces, interior walls and the underside never seed a second mat.
static Mesh garden(const Mesh& site,size_t endIndex){
    constexpr int n=535;
    constexpr float spacing=.15f;
    std::vector<float> atlas(n*n,-100.f);
    auto grid=[](float x){return x/spacing+(n-1)*.5f;};
    auto index=[](float x){return std::clamp(int(x),0,n-1);};
    for(size_t j=0;j+2<endIndex;j+=3){
        V a=site.vertices[site.indices[j]].pos;
        V b=site.vertices[site.indices[j+1]].pos;
        V c=site.vertices[site.indices[j+2]].pos;
        float bx=grid(b.x),cx=grid(c.x),ax=grid(a.x);
        float bz=grid(b.z),cz=grid(c.z),az=grid(a.z);
        int x0=index(std::min({ax,bx,cx})),x1=index(std::max({ax,bx,cx})+1.f);
        int z0=index(std::min({az,bz,cz})),z1=index(std::max({az,bz,cz})+1.f);
        bx-=ax;bz-=az;cx-=ax;cz-=az;
        float d=bx*cz-bz*cx;
        if(fabsf(d)<.0001f)continue;
        float inv=1.f/d;
        for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++){
            float u=((x-ax)*cz-(z-az)*cx)*inv;
            float v=((z-az)*bx-(x-ax)*bz)*inv;
            if(u<0||v<0||u+v>1)continue;
            float& h=atlas[z*n+x];
            h=std::max(h,a.y+(b.y-a.y)*u+(c.y-a.y)*v);
        }
    }
    Mesh bed;
    std::mt19937 gen{0xf800da87u};
    auto rnd=[&](){return float(gen()>>8u)*(1.f/16777216.f);};
    auto leaf=[&](V root,V axis,V side,V dye){
        auto base=uint32_t(bed.vertices.size());
        V blade=norm(cross(axis,side));
        if(blade.y<-.15f)blade=-blade;
        V ridge=root+axis*.457f+blade*(.308f*len(side));
        V center=root+axis*.423f;
        V widen=norm(side)*.53f;
        bed.vertices.push_back({root,blade,{},dye*.62f,Leaf});
        bed.vertices.push_back({center+side,norm(blade+widen),{},dye*.834f,Leaf});
        bed.vertices.push_back({root+axis,blade,{},dye*1.12f,Leaf});
        bed.vertices.push_back({center-side,norm(blade-widen),{},dye,Leaf});
        bed.vertices.push_back({ridge,blade,{},dye*1.047f,Leaf});
        for(uint32_t s=0;s<4;s++)bed.indices.insert(bed.indices.end(),{base+s,base+(s+1)%4,base+4});
    };
    bed.vertices.reserve(830000);bed.indices.reserve(1992000);
    for(int row=1;row<n-1;row++)for(int col=1;col<n-1;col++){
        float x=(col-(n-1)*.5f)*spacing,z=(row-(n-1)*.5f)*spacing;
        int i=row*n+col;float y=atlas[i];
        if(y< -35.67f||x< -12.f||fabsf(z)>33.8f)continue;
        float depth=ramp(-9.f,4.f,x)*ramp(33.f,13.f,fabsf(z));
        float patch=terrainNoise(x*.35f+.143f,z*.32f-4.1f)*.51f+terrainNoise(x*1.37f,z*1.46f)*.27f;
        float spine=(1-ramp(1.26f,3.74f,fabsf(z)))*ramp(8.7f,12.f,x);
        float abundance=(.274f+.63f*depth+patch)*(1.f-.564f*spine);
        if(rnd()>abundance)continue;
        V p{x+.15f*(rnd()-.5f),y+.009f,z+.15f*(rnd()-.5f)};
        float light=.781f+.411f*rnd()+.32f*patch;
        V tint=V{.308f+.163f*rnd(),.324f+.118f*rnd(),.146f+.104f*rnd()}*light;
        float length=(.095f+.142f*rnd())*(1-.37f*spine);
        int shoots=1+int(2.69f*rnd());
        float angle=tau*rnd();
        for(int s=0;s<shoots;s++){
            angle+=2.399963f;
            float rise=.22f+.822f*rnd();
            V axis=V{sinf(angle),rise,cosf(angle)}*length;
            V side=V{cosf(angle),.096f,-sinf(angle)}*(length*(.198f+.331f*rnd()));
            leaf(p,axis,side,tint);
        }
        // Vines overhang each riser and occasionally reach the next ledge.
        float drop=y-atlas[i+1];
        if(drop<.424f||drop>6.05f||rnd()>.81f)continue;
        V origin=p+V{.172f,.004f,0};
        float depthLimit=std::min(drop,.44f+2.64f*rnd())*(.621f+.445f*rnd());
        float turn=rnd()*tau;
        for(float h=0;h<depthLimit;h+=.085f+.058f*rnd()){
            float curl=turn+3.1f*h;
            V q=origin+V{.106f*sinf(curl),-h,.167f*cosf(.8f*curl)};
            V axis=V{.79f,-.89f,.83f*sinf(h*26)}*(.14f+.094f*rnd());
            leaf(q,axis,V{.29f,.19f,.96f}*(.078f+.025f*rnd()),tint*(1.12f-.24f*h/depthLimit));
        }
    }
    return bed;
}
float Wilds::ground(float x,float z){
    const float r=sqrtf(x*x+z*z);
    float low=terrainNoise(x*.018f+.12f,z*.018f-3.1f);
    float sector=sinf(6*atan2f(z,x)+.4f);
    float basin=r+.16f*z+5*sector;
    float high=ramp(56,177,basin);
    float wall=ramp(36,65,std::max(fabsf(x),fabsf(z)));
    float h=-35.79f+wall*(2.5f+low*7)+high*(18+10*low+4*sector)+ramp(142,257,r)*13;
    float f=terrainNoise(x*.072f,z*.072f)*1.63f+
            terrainNoise(x*.21f,z*.205f)*.417f+terrainNoise(x*.538f,z*.538f)*.175f;
    // Two distant ridgelines sit beyond the collision grove. Shallow
    // saddles break the profile of the far canopy against the sky.
    float distant=ramp(114.f,203.f,r);
    float ridge=terrainNoise(x*.0114f+81.f,z*.012f+63.2f);
    float valley=sinf(1.81f*sector+.977f*low);
    // The valley opens to one side, where the skyline stays low.
    float open=ramp(4.f,116.f,-z)*ramp(17.f,131.f,-x)*ramp(149.f,206.f,r);
    h+=distant*(37.83f+11.4f*ridge+6.58f*valley+8.7f*ramp(135.f,209.f,-x)-37.f*open);
    return h+f*(.041f+wall*.96f+high*1.6f);
}
// The canopy cameras look down a low pass to the west. A second ridge
// catches the advancing sunlight on the opposite side of the valley.
float Wilds::glade(float x,float z){
    float h=ground(x,z);
    float r=hypotf(x,z);
    float t=ramp(71.f,159.f,r);
    if(t==0)return h;
    float a=terrainNoise(x*.0187f+3.17f,z*.017f+13.99f);
    float b=terrainNoise(x*.038f+.74f,z*.0473f);
    float side=ramp(-113.f,55.f,x-.281f*z);
    float west=ramp(22.f,157.f,-x);
    float outer=ramp(134.f,299.f,r);
    float high=ramp(112.f,241.f,z+.46f*x+31.f*a);
    float saddle=-30.7f+8.8f*side-7.1f*west+17.f*outer;
    float offset=ramp(-63.f,106.f,x);
    float ridges=high*(1.71f+7.61f*offset+4.99f*b)+offset*(21.9f+10.f*a)+
                 outer*(13.6f+12.43f*a+2.3f*b);
    float rock=saddle+ridges+3.03f*a+.993f*b+1.168f*terrainNoise(x*.123f,z*.142f);
    return h+t*(rock-h);
}
float Wilds::foothills(float x,float z){
    float r=hypotf(x,z);
    float a=terrainNoise(.0104f*x+1.3f,.011f*z-.74f);
    float b=terrainNoise(.0237f*x+.67f,.0229f*z+5.73f);
    float shift=ramp(4,153,z)*15-ramp(0,89,-z)*4;
    float terrace=ramp(61,131,r+shift);
    float nearH=-35.6f+terrace*(26.6f+4.1f*a+2.63f*b)+ramp(91.f,181.f,r)*(13.f+8.8f*a);
    float range=ramp(148.f,328.f,r+22.f*a+shift);
    float ridge=range*(53.68f+19.7f*a+4.52f*b+9.4f*ramp(-27,93,z));
    nearH+=ramp(69.f,144.f,-x)*(12.83f+2.67f*b);
    float mix=ramp(92,162,r);
    return (1.f-mix)*Wilds::ground(x,z)+mix*(nearH+ridge+1.42f*terrainNoise(x*.095f,z*.095f));
}
float Wilds::flightGround(float x,float z){
    return flightScale*foothills(x/flightScale,z/flightScale);
}
void Wilds::init(std::vector<Mesh>& meshes){
    using namespace DirectX;
    below=int(meshes.size());
    Mesh estate=readPack("palace/pyramid.mesh");
    for(auto& q:estate.vertices)q.pos=(q.pos-V{0,3.825f,0})*height;
    // Denser tessellation in the central basin.
    uint32_t first=uint32_t(estate.vertices.size());
    constexpr int halfN=167,s=halfN*2+1;
    auto axis=[](int j){
        float r=std::abs(float(j));
        return std::copysign(.65f*r+std::pow(r/halfN,4.f)*272.f,float(j));
    };
    for(int row=0;row<s;row++)for(int col=0;col<s;col++){
        float x=axis(col-halfN),z=axis(row-halfN),y=ground(x,z);
        float dx=ground(x+.3f,z)-ground(x-.3f,z),dz=ground(x,z+.3f)-ground(x,z-.3f);
        V n=norm({-dx,.6f,-dz}),t=norm({.6f,dx,0.f});
        estate.vertices.push_back({{x,y,z},n,{x*.031f,z*.031f},t,32+78+128});
        if(col&&row){
            uint32_t i=first+row*s+col;
            estate.indices.insert(estate.indices.end(),{i-s-1,i-1,i,i-s-1,i,i-s});
        }
    }
    meshes.emplace_back(std::move(estate));
    set.push_back({below,pose({})});
    firstTree=int(meshes.size());
    for(const char* name:{"RiverForest0","RiverForest1","QueenForest0","RiverSapling0","RiverSeedling0","Anthurium0","Grass0","Shrub0"})
        meshes.emplace_back(readPack("palace/"+std::string(name)+".mesh"));
    lastTree=int(meshes.size())-1;
    std::mt19937 rng{0x8173aac};
    auto rnd=[&](float a=0,float b=1){return a+(b-a)*float(rng()>>8u)*(1.f/16777216.f);};
    auto place=[&](int which,float x,float z,float k,float bury=0){
        float y=ground(x,z);
        Q q;
        float yaw=rnd(0,tau);
        float spread=which<4?.069f:.224f;
        XMStoreFloat4(&q,XMQuaternionRotationRollPitchYaw(rnd(-spread,spread),yaw,rnd(-spread,spread)));
        float w=k*rnd(.935f,1.27f),summer=rnd(0,1);
        V tint={.964f+.292f*summer,rnd(.936f,1.119f),.65f+.253f*summer};
        V scale={w,k*rnd(.869f,1.16f),w*rnd(.913f,1.123f)};
        set.push_back({firstTree+which,pose({x,y-bury,z},q,scale),tint,0});
        if(which<4&&x*x+z*z<112.f*112.f){
            float h=scale.y*(which==3?1.34f:which==2?3.5f:2.49f);
            float r=(which==2?.187f:which==3?.069f:.146f)*k;
            trunks.push_back({{x,y+h-bury,z},{r,h,r}});
        }
    };
    // Offset rings vary both crown spacing and the local distribution of
    // species. The stairs open onto a bright clearing in the forest.
    for(float radius=31.f;radius<263.f;){
        float pitch=4.46f+.016f*radius+ramp(81,225,radius)*3.95f;
        float offset=rnd(0,tau);
        int n=int(tau*radius/pitch);
        for(int i=0;i<n;++i){
            float a=offset+(i+rnd(-.3f,.3f))*tau/n;
            float m=radius+rnd(-.33f,.33f)*pitch;
            float x=m*cosf(a),z=m*sinf(a);
            if(std::max(fabsf(x),fabsf(z))<35.5f||m<40.5f)continue;
            if(m<65&&fabsf(z)<8.f)continue;
            float part=terrainNoise(x*.041f,z*.041f);
            float r=rnd();
            int type=r<.086f+.134f*part?2:(rng()&1);
            float t=pitch*rnd(.196f,.319f)*(1.f-.159f*ramp(135,244,radius));
            t*=1.f+.25f*ramp(67,117,m);
            place(type,x,z,t,type==2?.53f:.12f);
            if(m<104.f&&rnd()<.81f)place(3,x+rnd(-2,2),z+rnd(-2,2),rnd(.98f,2.52f),.21f);
            if(m<72.f&&rnd()<.8f)place(4,x+rnd(-3,3),z+rnd(-3,3),rnd(1.11f,3.18f),.123f);
        }
        radius+=pitch*.903f;
    }
    // Ground cover along the two paths where the camera passes below the canopy.
    for(int i=0;i<4500;i++){
        float x=rnd(-59.f,-26.5f),z=rnd(-50.5f,6.f);
        if(x> -34&&z> -35)continue;
        float patch=terrainNoise(x*.41f,z*.41f);
        if(patch<-.54f)continue;
        float u=rnd();
        if(u<.168f)place(5,x,z,rnd(.633f,1.84f),.014f);
        else if(u<.56f)place(6,x,z,rnd(.923f,3.5f),.031f);
        else if(u<.846f)place(7,x,z,rnd(1.84f,4.33f),.018f);
        else place(4,x,z,rnd(.63f,1.97f),.075f);
    }
    for(int j=0;j<390;j++){
        float x=-rnd(29,70),z=rnd(-10,10);
        if(x> -35.f&&fabsf(z)<5)continue;
        place(6,x,z,rnd(1.26f,3.33f),.033f);
    }
    // Root the close vegetation directly on upward-facing steps. Samples
    // are area weighted and the stair centres stay clear for the camera.
    auto& hill=meshes[below];
    size_t faceCount=hill.indices.size()-size_t(s-1)*(s-1)*6;
    unsigned growth=0;
    for(size_t j=0;j+2<faceCount&&growth<2470;j+=3){
        auto A=hill.vertices[hill.indices[j]].pos;
        auto B=hill.vertices[hill.indices[j+1]].pos;
        auto C=hill.vertices[hill.indices[j+2]].pos;
        V n=cross(B-A,C-A);float twiceArea=len(n);
        if(twiceArea<.012f||fabsf(n.y)<.774f*twiceArea)continue;
        float abundance=std::min(16.f,twiceArea*.217f);
        int trials=int(abundance+rnd());
        for(int iter=0;iter<trials;iter++){
            float u=sqrtf(rnd());
            float v=rnd();
            V point=A*(1-u)+(B*v+C*(1-v))*u;
            if(point.y> -3.1f||std::min(fabsf(point.x),fabsf(point.z))<3.86f)continue;
            if(terrainNoise(point.x*.44f+.57f,point.z*.44f-1.6f)<-.158f)continue;
            int id=rnd()<.086f?5:6;
            float k=id==5?rnd(.28f,.47f):rnd(.71f,1.92f);
            Q rotation;XMStoreFloat4(&rotation,XMQuaternionRotationRollPitchYaw(rnd(-.198f,.198f),rnd(0,tau),rnd(-.199f,.199f)));
            set.push_back({firstTree+id,pose(point-V{0,.064f,0},rotation,{k,k,k}),{1.11f,1.019f,.81f}});
            ++growth;
        }
    }
    // Reserve the outer slopes for small, tightly spaced crowns. Beyond
    // the intermediate saddle a second ridge breaks the skyline.
    flightFloor=int(meshes.size());
    Mesh valley=hill;
    for(size_t j=first;j<valley.vertices.size();j++){
        auto& v=valley.vertices[j];float x=v.pos.x,z=v.pos.z;
        if(hypotf(x,z)<91.4f)continue;
        float dx=foothills(x+.3f,z)-foothills(x-.3f,z),dz=foothills(x,z+.3f)-foothills(x,z-.3f);
        v.pos.y=foothills(x,z);
        v.normal=norm({-dx,.6f,-dz});
        v.color=norm({.6f,dx,0.f});
    }
    meshes.emplace_back(std::move(valley));
    // Keep tree origins, crown widths and trunk colliders in the same frame.
    auto treeScale=[](float x,float z){
        float r=hypotf(x,z);
        return 1.f-.519f*ramp(92,175,r)-.151f*ramp(19,5,hypotf(x-53.91f,z+11.5f));
    };
    auto clearing=[](float x,float z){
        float patch=terrainNoise(x*.127f+1.77f,z*.091f);
        return x< -40.f&&x> -111.f&&fabsf(z+11.61f+.082f*x)<12.63f+5.62f*patch;
    };
    flight.reserve(set.size()+6200);
    for(auto tree:set){
        auto& m=tree.world;
        float x=m._41,z=m._43;
        if(tree.mesh==below)tree.mesh=flightFloor;
        else {
            if(tree.mesh<=firstTree+3&&clearing(x,z))continue;
            float crown=treeScale(x,z);
            for(int i=0;i<3;i++)for(int j=0;j<3;j++)m(i,j)*=crown;
            if(hypotf(x,z)>91.f)m._42+=foothills(x,z)-ground(x,z);
        }
        for(int i=0;i<4;i++)for(int j=0;j<3;j++)m(i,j)*=flightScale;
        flight.push_back(tree);
    }
    for(auto tree:trunks){
        float x=tree.center.x,z=tree.center.z;
        if(clearing(x,z))continue;
        float crown=treeScale(x,z);
        tree.center.y+=foothills(x,z)-ground(x,z)+(crown-1.f)*tree.radii.y;
        tree.center=tree.center*flightScale;
        tree.radii=tree.radii*(flightScale*crown);
        flightTrunks.push_back(tree);
    }
    // A belt of broad-leaved saplings on the east approach. Their
    // overlapping crowns leave the central stair and the summit clear.
    std::mt19937 trail{0x3361c3u};
    auto sample=[&](float a,float b){return a+(b-a)*float(trail()>>8u)*(1.f/16777216.f);};
    for(int j=0;j<352;j++){
        float x=sample(35.6f,77.f),z=sample(-41.f,11.f);
        if(hypotf(x,z)<39.f||fabsf(z)<5.4f)continue;
        float k=sample(1.02f,2.38f);
        float radius=hypotf(x-53.6f,z+1.6f);
        int kind=sample(0,1)<.27f?3:int(trail()&1);
        k*=.75f+.206f*ramp(18,6,radius);
        Q q;XMStoreFloat4(&q,XMQuaternionRotationRollPitchYaw(sample(-.117f,.117f),sample(0,tau),sample(-.10f,.10f)));
        V pt=V{x,ground(x,z)-.26f,z}*flightScale;
        V scale=V{sample(.868f,1.187f),sample(.925f,1.048f),1}*(k*flightScale);
        V tint={sample(.983f,1.263f),sample(.953f,1.073f),sample(.648f,.922f)};
        flight.push_back({firstTree+kind,pose(pt,q,scale),tint});
        float h=scale.y*(kind==3?1.34f:2.49f);
        float r=scale.x*(kind==3?.069f:.146f);
        flightTrunks.push_back({pt+V{0,h,0},{r,h,r}});
    }
    // The high shoulder to the west supports the pair of distant
    // buildings. Taller trunks rise from the two lower terraces.
    for(int j=0;j<175;j++){
        float x,z;
        if(j<72){x=sample(-89.f,-51.f);z=sample(1.7f,44.9f);}
        else if(j<144){x=sample(-44,28);z=sample(49,82);}
        else {x=sample(-72,-40);z=sample(24,52);}
        if(hypotf(x,z)<52)continue;
        float k=sample(2.48f,3.713f),y=foothills(x,z)-.39f;
        V pt=V{x,y,z}*flightScale;
        float angle=sample(0,tau);
        Q q;XMStoreFloat4(&q,XMQuaternionRotationRollPitchYaw(0,angle,0));
        V scale=V{.811f,1.f,.871f}*(k*flightScale);
        V tint={sample(1.03f,1.31f),sample(.982f,1.126f),sample(.822f,.896f)};
        int kind=sample(0,1)<.47f?2:int(trail()&1);
        flight.push_back({firstTree+kind,pose(pt,q,scale),tint});
        float h=scale.y*(kind==2?4.186f:3.629f);
        float r=scale.x*(kind==2?.162f:.109f);
        flightTrunks.push_back({pt+V{0,h,0},{r,h,r}});
    }
    // Small plants have their own meshes and masks. Tighter spacing in
    // the distance gives the ridge its fine outline at long focal lengths.
    for(int j=0;j<4668;j++){
        float r=sample(119.f,352.f),a=sample(1.11f,4.935f);
        if(j%3==0)a=sample(0.f,tau);
        float x=r*cosf(a),z=r*sinf(a);
        float k=sample(3.21f,6.51f);
        V pt=V{x,foothills(x,z)-.39f,z}*flightScale;
        Q q;XMStoreFloat4(&q,XMQuaternionRotationRollPitchYaw(sample(-.21f,.21f),sample(0,tau),sample(-.26f,.26f)));
        V scale=V{1.521f,sample(.643f,.97f),1.633f}*(k*flightScale);
        V tint={sample(1.077f,1.34f),sample(1.f,1.156f),sample(.656f,.905f)};
        flight.push_back({firstTree+4,pose(pt,q,scale),tint});
    }
    Mesh leaves=garden(meshes[flightFloor],faceCount);
    int hanging=int(meshes.size());
    meshes.emplace_back(std::move(leaves));
    flight.push_back({hanging,pose({},Q{0,0,0,1},{flightScale,flightScale,flightScale})});
    // Reserve room for the two individually grabbable river trees.
    // These are drawn by the sequence before they are uprooted.
    auto occupied=[](float x,float z){
        return hypotf(x-47.121f,z+10.699f)<3.22f||hypotf(x-41.519f,z+13.688f)<3.139f;
    };
    std::erase_if(flight,[&](const Draw& tree){
        return tree.mesh>=firstTree&&tree.mesh<firstTree+4&&occupied(tree.world._41,tree.world._43);
    });
    std::erase_if(flightTrunks,[&](const Collider& t){return occupied(t.center.x,t.center.z);});
    for(const auto& item:flight)triangles+=meshes[item.mesh].indices.size()/3u;
    // The flight has its own landscape and instances by now. Fit the
    // walking forest, its plants and its trunk colliders to the lower pass.
    auto& park=meshes[below];
    for(size_t j=first;j<park.vertices.size();++j){
        auto& v=park.vertices[j];
        float x=v.pos.x,z=v.pos.z;
        if(hypotf(x,z)<71.f)continue;
        float dx=glade(x+.3f,z)-glade(x-.3f,z);
        float dz=glade(x,z+.3f)-glade(x,z-.3f);
        v.pos.y=glade(x,z);v.normal=norm({-dx,.6f,-dz});v.color=norm({.6f,dx,0.f});
    }
    for(auto& d:set){
        auto& m=d.world;
        if(d.mesh<firstTree||d.mesh>lastTree)continue;
        float x=m._41,z=m._43;
        m._42+=glade(x,z)-ground(x,z);
        float k=1.f-.565f*ramp(74.f,172.f,hypotf(x,z));
        for(int i=0;i<3;i++)for(int j=0;j<3;j++)m(i,j)*=k;
    }
    groveTrunks=trunks;
    for(auto& t:groveTrunks){
        float x=t.center.x,z=t.center.z;
        float k=1.f-.565f*ramp(74.f,172.f,hypotf(x,z));
        t.center.y+=glade(x,z)-ground(x,z)+t.radii.y*(k-1.f);
        t.radii=t.radii*k;
    }
    // A separate grove for the walking and rising cameras. An open trail
    // separates the foreground trunks and the low fern canopy.
    auto natural=[&](int kind,float x,float z,float factor,float angle){
        Q rot;XMStoreFloat4(&rot,XMQuaternionRotationRollPitchYaw(rnd(-.071f,.071f),angle,rnd(-.056f,.056f)));
        V pos{x,glade(x,z)-.089f,z};
        V scale{factor*rnd(.891f,1.16f),factor,factor*rnd(.951f,1.26f)};
        V tint{rnd(.937f,1.21f),rnd(.929f,1.056f),rnd(.726f,.913f)};
        grove.push_back({firstTree+kind,pose(pos,rot,scale),tint});
        if(kind<4){
            float h=scale.y*(kind==3?1.34f:kind==2?3.5f:2.49f);
            float r=(kind==2?.179f:kind==3?.069f:.146f)*factor;
            groveTrunks.push_back({pos+V{0,h,0},{r,h,r}});
        }
    };
    for(int j=0;j<20;j++){
        float x=-55.68f+(j%2?-1:1)*rnd(1.16f,7.83f),z=rnd(-5.f,9.f);
        natural(j%2,x,z,rnd(.916f,1.423f),rnd(0,tau));
    }
    for(int j=0;j<14;j++){
        float x=-55.68f+((j&1)?-1:1)*rnd(1.811f,9.81f),z=rnd(1.716f,12.f);
        natural(2,x,z,rnd(1.589f,2.053f),rnd(0,tau));
    }
    natural(2,-61.03f,2.06f,1.665f,1.61f);natural(2,-51.67f,3.54f,1.584f,-.41f);
    for(int j=0;j<1264;j++){
        float x=-55.68f+rnd(-9.46f,9.46f),z=rnd(-6.f,11.f);
        if(fabsf(x+55.86f)<.83f&&z<7.36f)continue;
        float kind=rnd();
        if(kind>.911f)natural(3,x,z,rnd(.431f,.973f),rnd(0,tau));
        else if(kind>.57f)natural(7,x,z,rnd(.679f,1.757f),rnd(0,tau));
        else if(kind>.23f)natural(5,x,z,rnd(1.38f,3.18f),rnd(0,tau));
        else natural(4,x,z,rnd(.718f,1.812f),rnd(0,tau));
    }
    // A lower carpet of leaves along the footpath. The narrow break
    // through the saplings lets the close pass skim over the crowns.
    for(int j=0;j<857;++j){
        float x=-55.657f+rnd(-3.9f,4.72f),z=rnd(-6.4f,11.3f);
        float size=.678f+.429f*terrainNoise(x*1.719f,z*1.397f);
        natural(j%5==1?4:5,x,z,std::clamp(size,.54f,1.19f)*rnd(.79f,1.47f),rnd(0,tau));
    }
    // A palm stand at the lip of the pass. Keep the centre of the climb
    // clear so the camera comes out between two layers of fronds.
    for(int j=0;j<371;++j){
        float x=rnd(-109.f,-42.f),z=rnd(13.f,101.f);
        if(hypotf(x+55.6f,z-34.f)<3.35f||hypotf(x+62.41f,z-39.27f)<3.14f)continue;
        float canopy=terrainNoise(.077f*x+.72f,.101f*z);
        if(canopy<-.47f)continue;
        float size=rnd(1.191f,1.811f)+.416f*canopy;
        int kind=j%4==0?((j/4)&1):2;
        natural(kind,x,z,size,rnd(0,tau));
    }
    // Three foreground palms frame the two ascending paths. Each stem
    // has a collider for exploration after leaving a scripted shot.
    auto palm=[&](float x,float z,float s,float angle){
        Q rot;XMStoreFloat4(&rot,XMQuaternionRotationRollPitchYaw(.011f,angle,.012f));
        V p{x,glade(x,z)-.135f,z};
        V scale{s*.961f,s,s*.984f};
        grove.push_back({firstTree+2,pose(p,rot,scale),{1.137f,1.08f,.842f}});
        groveTrunks.push_back({p+V{0,3.376f*s,0},{.189f*s,3.376f*s,.189f*s}});
    };
    palm(-45.788f,32.274f,1.793f,-.176f);
    palm(-52.732f,36.681f,1.973f,-.28f);
    palm(-66.767f,35.881f,1.956f,-.492f);
    palm(-67.133f,28.76f,1.866f,1.642f);
    // Lower bushes on the far hills soften their skyline. The foreground
    // still uses the full triangle and masked leaf meshes.
    for(int j=0;j<5849;++j){
        float r=rnd(112.f,344.f),a=rnd(-2.51f,1.48f);
        float x=r*sinf(a),z=r*cosf(a);
        float k=rnd(1.63f,4.44f);
        V p{x,glade(x,z)-.377f,z};
        Q rot;XMStoreFloat4(&rot,XMQuaternionRotationRollPitchYaw(rnd(-.3f,.3f),rnd(0,tau),rnd(-.17f,.17f)));
        V tint={rnd(1.01f,1.36f),rnd(1.043f,1.19f),rnd(.661f,.842f)};
        grove.push_back({firstTree+4,pose(p,rot,V{1.841f,.994f,1.681f}*k),tint});
    }
    // A second stand beside the trail for the two low flights. Broad leaves
    // cover the ground, seedlings rise out of them and slender trees leave
    // room for the light. A narrow lane stays free for the camera.
    auto lane=[](float x,float z){return fabsf(x+74.2f)<.93f&&z>-9.f&&z<8.f;};
    for(int j=0;j<10400;++j){
        float x=rnd(-93.f,-65.7f),z=rnd(-15.f,37.f);
        float patch=terrainNoise(x*.29f+1.7f,z*.31f-4.1f);
        natural(5,x,z,rnd(.51f,.89f)*(1.f+.27f*patch),rnd(0,tau));
    }
    for(int j=0;j<2700;++j){
        float x=rnd(-93.f,-65.7f),z=rnd(-15.f,37.f);
        if(lane(x,z))continue;
        natural(4,x,z,rnd(.31f,.77f)*(1.f+.31f*terrainNoise(x*.23f,z*.21f+7.f)),rnd(0,tau));
    }
    for(int j=0;j<83;++j){
        float x=rnd(-94.f,-64.f),z=rnd(-2.f,39.f);
        if(fabsf(x+74.2f)<2.3f&&z<13.f)continue;
        natural(j%7==0?j%2:3,x,z,j%7==0?rnd(.77f,1.19f):rnd(1.13f,2.17f),rnd(0,tau));
    }
    // The flight rig carries a continuous tile roof and a recessed opening
    // above the atrium. The tiles are corrugated geometry with open gables.
    cap=int(meshes.size());
    Mesh roof;
    auto traces=[&](float x0,float x1,float z0,float z1,float tilt){
        int columns=int(std::round((x1-x0)*2.12f)),rows=int(std::round((z1-z0)*4.31f))*6;
        uint32_t base=uint32_t(roof.vertices.size());
        for(int i=0;i<columns;i++){
            for(int j=0;j<=rows;j++){
                float v=float(j)/rows;
                float phi=j*1.04719755f;
                float z=z0+v*(z1-z0);
                float ripple=.036f*(1.f-cosf(phi));
                V n=norm({-tilt,1,-.815f*sinf(phi)});
                for(int s=0;s<2;s++){
                    float u=float(i+s)/columns;
                    float bias=s?-.008f:.011f;
                    float x=x0+(x1-x0)*u;
                    float y=18.986f+tilt*x+ripple+bias;
                    float tex=.08f+.84f*(i%9+s)/9.f;
                    float tv=.087f+.827f*(j%54)/54.f;
                    roof.vertices.push_back({V{x,y,z}*palaceScale,n,{tex,tv},norm({1,tilt,0}),32+26+128});
                }
                if(j){
                    auto k=uint32_t(roof.vertices.size()-4);
                    roof.indices.insert(roof.indices.end(),{k,k+2,k+1,k+1,k+2,k+3});
                }
            }
        }
        // Dark cut edges keep the ridge readable when looking up at an eave.
        for(auto x:{x0,x1}){
            float sign=x==x0?-1.f:1.f;
            uint32_t k=uint32_t(roof.vertices.size());
            for(float z:{z0,z1})for(float y:{15.044f,19.018f+x*tilt})
                roof.vertices.push_back({V{x,y,z}*palaceScale,{sign,0,0},{.1f*z,.29f*y},{0,0,1},32+16});
            roof.indices.insert(roof.indices.end(),{k,k+1,k+2,k+1,k+3,k+2});
        }
        for(float z:{z0,z1}){
            float sign=z==z0?-1.f:1.f;
            uint32_t k=uint32_t(roof.vertices.size());
            for(float x:{x0,x1})for(float y:{15.044f,19.008f+x*tilt})
                roof.vertices.push_back({V{x,y,z}*palaceScale,{0,0,sign},{.14f*x,.25f*y},{1,0,0},32+16});
            roof.indices.insert(roof.indices.end(),{k,k+1,k+2,k+1,k+3,k+2});
        }
    };
    traces(-10.56f,-2.16f,-20.15f,16.395f,.015f);
    traces(2.16f,9.561f,-20.15f,16.395f,-.015f);
    traces(-2.16f,2.16f,-20.15f,-8.71f,0);
    traces(-2.16f,2.16f,8.52f,16.395f,0);
    meshes.emplace_back(std::move(roof));
}
} // namespace shoal
