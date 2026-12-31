#include "coast.h"
#include "runswell.h"

namespace shoal {
namespace {
constexpr int N=Beach::N;
constexpr float dx=Beach::dx;
constexpr float gx(float x){return (x+24.f)/dx;}
constexpr float wx(int i){return i*dx-24.f;}
constexpr int first=int(gx(-8.f)), last=int(gx(11.f));
constexpr int startDrive=int(gx(7.f)), endDrive=int(gx(10.f));
inline float sat(float a){return std::clamp(a,0.f,1.f);}
inline float lerp1(float a,float b,float w){return a+(b-a)*w;}

// Match the offshore vertex function in coast.hlsli. A shorter second
// harmonic lifts the crests and keeps the troughs broad.
float swell(float x,float z,float t) {
    float a=sinf(.77f*z+.085f*x+2.10f*t+.3f*sinf(.38f*x));
    return .158f*a+.050f*(a*a-.5f)+.065f*sinf(1.09f*z-.22f*x+2.86f*t)
          +.045f*sinf(.48f*z+.32f*x+1.91f*t);
}
struct Rect {
    int x0,x1,z0,z1;
    Rect(float x,float z,float r) : x0(std::max(1,int(gx(x-r)))),x1(std::min(N-2,int(gx(x+r))+1)),
        z0(std::max(1,int(gx(z-r)))),z1(std::min(N-2,int(gx(z+r))+1)) {}
};
}

Beach::Beach() : flow(N*N),incoming(N*N),field(N*N),flux(N*N),base(N*N),solid(N*N),compaction(N*N) {reset();}

float Beach::offshoreHeight(float x,float z)const{
    const float d=elapsed-surgeTime;
    const float u=(z-33.f+d*3.2f+.18f*std::cos(.47f*x))*.49f;
    const float boost=d>=0&&d<=16?(swellGain<.5f?1.376f:1.87f)*expf(-u*u):0;
    return tideLevel+shoal_wave::train(z,x,elapsed,swellGain,swellGain*swell(x,z,elapsed),strandId)+boost;
}
void Beach::reset(){
    // Populate the swash zone before the first frame.
    elapsed=-2.0f;surgeTime=-100.f;mixing=0;face.clear();fine.close();shelf.clear();
    std::fill(flux.begin(),flux.end(),Flux{});
    std::fill(flow.begin(),flow.end(),Transport{});
    std::fill(incoming.begin(),incoming.end(),Transport{});
    std::fill(solid.begin(),solid.end(),0.f);
    std::fill(compaction.begin(),compaction.end(),0.f);
    for(int j=0;j<N;++j) for(int i=0;i<N;++i){
        const int k=i+j*N;
        const float x=wx(i),z=wx(j);
        float b=base[k]=strandId?strand::bank(x,z,strandId):baseY(x,z);
        float w=z>0?offshoreHeight(x,z)*sat(z*.2f):tideLevel;
        field[k]={b,std::max(b,w),sat((.42f-b)*4.0f),0};
        // Only initialise a current where there is water. A tide offset
        // changes the free surface, not the flux at the dry inland boundary.
        flux[k].offshore=b<w?-2.3f*(w-tideLevel):0.f;
    }
    for(int k=0;k<120;++k) step(1.f/60.f);
    elapsed=0;
}

void Beach::changeBank(int section){
    if(strandId==section)return;
    strandId=section;fine.close();shelf.clear();
    for(int j=0;j<N;++j)for(int i=0;i<N;++i){
        int k=i+j*N;
        float x=wx(i),z=wx(j);
        float b=section?strand::bank(x,z,section):baseY(x,z);
        float depth=std::max(0.f,field[k].surface-field[k].bed);
        float level=z< -7.5f||z>10.f?tideLevel:std::max(b,field[k].surface);
        if(b>tideLevel+.41f||depth<.00075f){
            level=std::max(b,tideLevel);flux[k]={};
        }
        base[k]=b;
        field[k]={b,std::max(b,level),sat((.347f-b)*4.34f),0};
        solid[k]=compaction[k]=0.f;
        flow[k]={};incoming[k]={};
    }
}
float Beach::sample(float x,float z,float Cell::*v)const{
    const float u=std::clamp(gx(x),0.f,float(N-1)), w=std::clamp(gx(z),0.f,float(N-1));
    const int i=std::min(int(u),N-2), j=std::min(int(w),N-2);
    const auto* p=&field[i+j*N];
    return lerp1(lerp1(p[0].*v,p[1].*v,u-i),lerp1(p[N].*v,p[N+1].*v,u-i),w-j);
}
float Beach::ground(float x,float z)const{
    return std::abs(x)>24.f||std::abs(z)>24.f ? (strandId?strand::bank(x,z,strandId):baseY(x,z)) : sample(x,z,&Cell::bed)+fine.at(x,z);
}
// The same smooth surface that the ray tracer builds from the coarse grid.
float Beach::smoothBed(float x,float z)const{
    float u=gx(x),v=gx(z);int i=int(floorf(u)),j=int(floorf(v));
    if(i<1||j<1||i>N-3||j>N-3)return sample(x,z,&Cell::bed);
    float s=u-i,t=v-j,s0=1-s,t0=1-t,bed=0;
    float a[4]={s0*s0*s0/6,(4-6*s*s+3*s*s*s)/6,(4-6*s0*s0+3*s0*s0*s0)/6,s*s*s/6};
    float b[4]={t0*t0*t0/6,(4-6*t*t+3*t*t*t)/6,(4-6*t0*t0+3*t0*t0*t0)/6,t*t*t/6};
    for(int q=0;q<4;q++)for(int p=0;p<4;p++)bed+=a[p]*b[q]*field[(j+q-1)*N+i+p-1].bed;
    if(std::abs(bed-originalBed(x,z))>.009f)bed+=(sample(x,z,&Cell::bed)-bed)*.681f;
    return bed;
}
// The average of the fine patch goes into the coarse shore, the patch
// itself onto the shelf.
void Beach::leave(){
    if(fine.on){
        Shelved kept{fine.cx,fine.cz,fine.cell};
        Rect area(fine.cx,fine.cz,fine.half-dx);
        for(int j=area.z0;j<=area.z1;j++)for(int i=area.x0;i<=area.x1;i++){
            float mean=0;
            for(int b=0;b<4;b++)for(int a=0;a<4;a++)mean+=fine.at(wx(i)+(a-1.5f)*dx*.25f,wx(j)+(b-1.5f)*dx*.25f);
            auto& f=field[i+j*N];f.bed+=mean/16;f.surface=std::max(f.bed,f.surface+mean/16);
            if(std::abs(mean)>.0016f)kept.mean.push_back({i+j*N,mean/16});
        }
        if(!kept.mean.empty()){
            kept.dh=std::move(fine.dh);kept.damp=std::move(fine.damp);
            if(shelf.size()>=6)shelf.erase(shelf.begin());
            shelf.push_back(std::move(kept));
        }
    }
    fine.close();
}
bool Beach::recall(float x,float z,float radius){
    for(size_t n=shelf.size();n-->0;){
        const float reach=(FineSand::M-1)*shelf[n].cell*.5f-radius-.05f;
        if(std::abs(x-shelf[n].cx)>=reach||std::abs(z-shelf[n].cz)>=reach)continue;
        Shelved back=std::move(shelf[n]);shelf.erase(shelf.begin()+n);
        leave();
        for(auto& [k,mean]:back.mean){
            // Take back only what the sea has left of the coarse dent.
            auto& f=field[k];float dent=f.bed-originalBed(wx(k%N),wx(k/N));
            dent=mean>0?std::clamp(dent,0.f,mean):std::clamp(dent,mean,0.f);
            const float water=std::max(0.f,f.surface-f.bed);f.bed-=dent;f.surface=f.bed+water;
        }
        fine.open(back.cx,back.cz,back.cell);fine.dh=std::move(back.dh);fine.damp=std::move(back.damp);
        return true;
    }
    return false;
}
// Bring a fine patch to the place where the sand is about to change.
void Beach::settle(float x,float z,float radius){
    if(fine.covers(x,z,radius)||recall(x,z,radius))return;
    leave();
    fine.open(x,z,radius>1.4f?.0171f:FineSand::finest);
}
void Beach::copyBed(float* out,int size)const{
    if(size==N){
        for(int i=0;i<size*size;++i)out[i]=field[i].bed;
    }else{
        float step=48.f/(size-1);
        for(int j=0;j<size;++j)for(int i=0;i<size;++i)
            out[i+size*j]=ground(i*step-24,j*step-24);
    }
}
float Beach::sea(float x,float z)const{
    if(z>10.f||std::abs(x)>24.f) return offshoreHeight(x,z);
    if(z<wx(first)) return 0.f;
    float w=sample(x,z,&Cell::surface);
    return w-sample(x,z,&Cell::bed)<.002f?std::min(0.f,w-.01f):w;
}

void Beach::forceSwells(float dt){
    // Factor the plane waves into sine/cosine products so the boundary
    // needs just O(N) trigonometric evaluations per update.
    struct Waves{float a,b,c,d,e,f;};
    static const auto waves=[] {
        std::vector<Waves> r(N);
        for(int i=0;i<N;++i){
            float x=wx(i),p=.085f*x+.3f*sinf(.38f*x);
            r[i]={sinf(p),cosf(p),sinf(-.22f*x),cosf(-.22f*x),sinf(.32f*x),cosf(.32f*x)};
        }
        return r;
    }();
    for(int j=startDrive;j<=last;++j){
        float z=wx(j);
        float a=.77f*z+2.10f*elapsed, b=1.09f*z+2.86f*elapsed, c=.48f*z+1.91f*elapsed;
        float sa=sinf(a),ca=cosf(a),sb=sinf(b),cb=cosf(b),sc=sinf(c),cc=cosf(c);
        float d=sat(float(j-startDrive)/(endDrive-startDrive));
        float w=sat(d*d*(.36f+d)*60.f*dt);
        if(j>=endDrive) w=1;
        float surge=elapsed-surgeTime;
        for(int i=0;i<N;++i){
            auto& p=waves[i];
            float h=p.a*ca+p.b*sa;
            float y=.158f*h+.050f*(h*h-.5f)+.065f*(p.c*cb+p.d*sb)+.045f*(p.e*cc+p.f*sc);
            auto& q=flux[i+j*N]; auto& f=field[i+j*N];
            y=tideLevel+shoal_wave::train(z,wx(i),elapsed,swellGain,swellGain*y,strandId);
            if(surge>=0&&surge<=16){
                const float u=(z-33.f+surge*3.2f+.18f*std::cos(.47f*wx(i)))*.49f;
                y+=(swellGain<.5f?1.376f:1.87f)*expf(-u*u);
            }
            q.offshore=lerp1(q.offshore,-2.62f*(y-tideLevel),w);
            q.right*=1-w;
            f.surface=std::max(f.bed,lerp1(f.surface,y,w));
        }
    }
}

void Beach::tick(float dt){
    if(!(dt>0)) return;
    dt=std::min(dt,.1f);
    int steps=std::max(1,int(ceilf(dt*59.999f)));
    for(int k=0;k<steps;++k) step(dt/steps);
    if(strandId==9){
        // The flow solver stores the water column alone. Over a moving
        // submerged obstacle, the optical surface also includes the
        // solid displacement beneath the water. Keep dry faces exposed.
        face=field;
        for(int i=first*N;i<(last+1)*N;i++){
            if(solid[i]<=0.f)continue;
            auto& cell=face[i];
            float h=cell.surface-cell.bed;
            cell.surface+=solid[i]*sat((h-.00047f)*198.f);
        }
    }
    std::fill(solid.begin()+first*N,solid.begin()+(last+1)*N,0.f);
    fine.wash(dt,[&](float x,float z){return sample(x,z,&Cell::surface)-sample(x,z,&Cell::bed);});
}

// Staggered shallow-water update in the active strip. Each internal face
// is computed once and contributes equal and opposite volume to its cells.
void Beach::step(float dt){
    elapsed+=dt;
    if(strandId==1)tideLevel=-.1777f*(1.f-shoal_wave::ramp(14.03f,19.f,elapsed));
    const float d=dt/dx;
    const float force=9.81f*d;
    const float limit=.249f/d;
    // The grid stores water depth over the original bed. Add each rigid
    // obstacle to the effective bed for the pressure solve only. Advecting
    // a rock then moves the surrounding water without creating or deleting it.
    auto edge=[&](Cell a,Cell b,float q,float ai,float bi){
        a.bed+=ai;a.surface+=ai;b.bed+=bi;b.surface+=bi;
        const float h=std::min(.89f,std::max(a.surface,b.surface)-std::max(a.bed,b.bed));
        if(h<.0005f) return 0.f;
        const float drag=.1f+1.88f*sat(1.f-h*6.f);
        // Dissipate energy in shallow toe cells. Bound each outward
        // flux to at most one quarter of the cell's available water.
        q=q*(1-dt*drag)+force*h*(a.surface-b.surface);
        return std::max(-limit*(b.surface-b.bed),std::min(q,limit*(a.surface-a.bed)));
    };
    for(int j=first;j<last;++j){
        for(int i=0;i<N;++i){
            int k=j*N+i;
            auto& q=flux[k];
            q.right=i==N-1?0.f:edge(field[k],field[k+1],q.right,solid[k],solid[k+1]);
            q.offshore=edge(field[k],field[k+N],q.offshore,solid[k],solid[k+N]);
        }
    }
    // Follow air entrained at the front. Backtrace a passive tracer with
    // cell-centred face velocities, limited to a sub-cell step at the toe.
    // The displacement is the low-frequency inverse flow map for the
    // shader. Decay prevents the material coordinates folding indefinitely.
    // The open beach also carries a thick, slowly draining foam layer. It
    // rides on the same flow and only affects the shading.
    const bool thick=strandId==0;
    if(thick&&blanket.size()!=field.size())blanket.assign(field.size(),0.f);
    for(int j=first;j<last;++j)for(int i=0;i<N;++i){
        int k=i+j*N;
        const auto& f=field[k];
        float h=f.surface-f.bed;
        if(h<.00012f && f.foam<.003f){
            if(thick)blanket[k]=0;
            incoming[k]={};continue;
        }
        float inv=.5f/std::max(.023f,h);
        float sx=std::clamp(inv*d*(flux[k].right+(i?flux[k-1].right:0.f)),-.8f,.8f);
        float sz=std::clamp(inv*d*(flux[k].offshore+flux[k-N].offshore),-.8f,.8f);
        float u=std::abs(sx),v=std::abs(sz);
        int a=sx>0?(i?-1:0):(i<N-1?1:0),b=sz>0?-N:N;
        auto at=[&](int c){return flow[k+c];};
        auto blend=[&](float x,float y,float z,float w){return lerp1(lerp1(x,y,u),lerp1(z,w,u),v);};
        auto x=at(0),y=at(a),z=at(b),w=at(a+b);
        float carry=1.f-dt*.915f;
        float px=(blend(x.x,y.x,z.x,w.x)+sx*dx)*carry;
        float pz=(blend(x.z,y.z,z.z,w.z)+sz*dx)*carry;
        incoming[k]={px,pz,blend(f.foam,field[k+a].foam,field[k+b].foam,field[k+a+b].foam),0};
        if(thick)blanket[k]=blend(x.coverage,y.coverage,z.coverage,w.coverage);
    }
    flow.swap(incoming);
    for(int j=first;j<last;++j){
        for(int i=0;i<N;++i){
            const int k=j*N+i;
            auto& f=field[k];
            float fx=i==0?0:flux[k-1].right, fz=j==first?0:flux[k-N].offshore;
            float change=d*(fx+fz-flux[k].right-flux[k].offshore);
            f.surface=std::max(f.bed,f.surface+change);
            float h=f.surface-f.bed;
            f.wet=h>.001f?1.f:std::max(0.f,f.wet-.023f*dt);
            float front=sat((.140f-h)*9.f)*sat(h*112.f);
            float aeration=sat((change/dt-.096f)*.64f)+front*sat((std::abs(flux[k].offshore)+.58f*std::abs(flux[k].right))*13.5f);
            float old=std::max(.39f*f.foam,flow[k].coverage);
            float froth=old*(1.f-dt*(h>.002f?1.31f:3.85f));
            flow[k].front=sat((change/dt+.008f)*3.1f)*front;
            f.foam=std::min(1.f,std::max(froth,sat(aeration+flow[k].front*.36f)));
            if(thick)flow[k].coverage=std::max(blanket[k]*(1.f-dt*(h>.0026f?1.13f:2.61f)),sat(2.43f*flow[k].front-.571f));
        }
    }
    forceSwells(dt);
    if((++mixing&3)==0)sediment(dt*4);
}
// Wave work loosens the displaced fraction of the sand. Exchange that
// fraction across each interior face just once. The two sides receive
// opposite sediment volumes and carry their own water columns with them.
void Beach::sediment(float stepSeconds){
    constexpr int firstRow=int(gx(-5.f)),lastRow=int(gx(8.f));
    for(int j=firstRow;j<lastRow;j++)for(int i=1;i<N-2;i++){
        int k=i+j*N;
        if(std::abs(field[k].bed-base[k])<.00031f&&
           std::abs(field[k+1].bed-base[k+1])<.00031f&&
           std::abs(field[k+N].bed-base[k+N])<.00031f)continue;
        if(field[k].wet<.401f)continue;
        for(int b:{k+1,k+N}){
            Cell& a=field[k];Cell& c=field[b];
            float height=std::max(a.surface-a.bed,c.surface-c.bed);
            if(height<.00073f)continue;
            float moving=std::abs(flux[k].right)+std::abs(flux[k].offshore);
            float wet=sat(48.f*height);
            float energy=.046f*wet+1.12f*sat(8.2f*moving)+.28f*a.foam;
            float resistance=1-sat((solid[k]+solid[b])*11.f);
            // Compacted walls resist a slow film. Only water moving
            // across a saturated face loosens the consolidated fraction.
            float wash=sat(8.7f*moving)*wet;
            compaction[k]=std::max(0.f,compaction[k]-.000121f*stepSeconds*wash);
            float mobility=1.f-.996f*std::max(compaction[k],compaction[b]);
            float f=std::min(.081f,stepSeconds*energy*resistance*mobility);
            float diff=(a.bed-base[k])-(c.bed-base[b]);
            float moved=std::clamp(f*diff,-.0048f,.0048f);
            if(fabsf(moved)>.0000005f){
                a.bed-=moved;c.bed+=moved;
                a.surface=std::max(a.bed,a.surface-moved);
                c.surface=std::max(c.bed,c.surface+moved);
            }
        }
    }
}

void Beach::obstacle(V center,V radii){
    if(std::abs(center.x)>23.8f || center.z>9.15f || center.z< -7.3f || center.y-radii.y>1.92f)return;
    radii.x=std::max(.048f,radii.x);radii.z=std::max(.048f,radii.z);
    Rect area(center.x,center.z,std::max(radii.x,radii.z)+dx);
    for(int j=std::max(first,area.z0);j<=std::min(last,area.z1);++j)for(int i=area.x0;i<=area.x1;++i){
        int k=i+j*N;
        const Cell& c=field[k];
        float x=(wx(i)-center.x)/radii.x,z=(wx(j)-center.z)/radii.z;
        if(x*x+z*z>=1)continue;
        float rad=radii.y*sqrtf(1-x*x-z*z);
        float lo=center.y-rad;
        if(lo>c.surface+.086f && lo>c.bed+.098f)continue;
        float height=std::min(.82f,std::max(0.f,center.y+rad-std::max(c.bed,lo)));
        solid[k]=std::max(solid[k],height*sat(2.1f*(1.f-x*x-z*z)));
    }
}

void Beach::imprint(float x,float z,float radius,float depth){
    if(std::abs(x)>23.8f||std::abs(z)>23.8f||std::abs(depth)<.00001f) return;
    if(strandId==0&&radius<.61f&&fine.covers(x,z,radius)){fine.press(x,z,std::max(.05f,radius),depth);return;}
    float r=std::clamp(radius,.105f,3.8f);
    depth=std::clamp(depth,-.42f,.42f);
    Rect area(x,z,r*1.53f+2.f*dx);
    float removed=0, rimWeight=0;
    auto shift=[&](int k,float a){
        auto& f=field[k];
        float dy=std::clamp(f.bed+a,base[k]-.92f,base[k]+1.35f)-f.bed;
        f.bed+=dy;
        f.surface=std::max(f.bed,f.surface+dy);
        return dy;
    };
    auto distanceTo=[&](int i,int j){float u=wx(i)-x,v=wx(j)-z;return sqrtf(u*u+v*v)/r;};
    auto rim=[](float d){float v=(d-1.14f)*2.65f;return sat(1-v*v);};
    for(int j=area.z0;j<=area.z1;++j) for(int i=area.x0;i<=area.x1;++i){
        float d=distanceTo(i,j);
        rimWeight+=rim(d);
        if(d<1.f) removed-=shift(i+j*N,-depth*sat(1-d*d)*sat(2-2*d*d));
    }
    if(removed>0&&rimWeight>.0001f) {
        float height=removed/rimWeight;
        for(int j=area.z0;j<=area.z1;++j) for(int i=area.x0;i<=area.x1;++i)
            shift(i+j*N,height*rim(distanceTo(i,j)));
    }
    // Relax just the disturbed patch. Saturated sand holds steeper walls.
    for(int pass=0;pass<4;++pass){
        for(int j=area.z0;j<=area.z1;++j)for(int i=area.x0;i<=area.x1;++i){
            int k=j*N+i;
            for(int n:{k+1,k+N}){
                float dh=field[k].bed-field[n].bed;
                float excess=std::abs(dh)-dx*(.66f+.56f*field[k].wet);
                if(excess>0){
                    float transfer=copysignf(.31f*excess,dh);
                    shift(n,-shift(k,-transfer));
                }
            }
        }
    }
}

// Press an oriented footprint into the local sand. The target follows
// the undisturbed bank. Overlapping contacts extend the furrow without
// removing the same mass twice, then the displaced sand builds its rim.
float Beach::cut(float x,float z,float rx,float rz,float angle,float depth,float square,float retain){
    if(std::abs(x)>23.3f||std::abs(z)>23.3f||depth<=0)return 0;
    retain=sat(retain);
    rx=std::clamp(rx,.084f,1.66f);rz=std::clamp(rz,.084f,1.66f);
    depth=std::min(depth,.582f);
    const float c=std::cos(angle),s=std::sin(angle);
    const float extent=std::max(rx,rz);
    if(strandId==0&&extent<.4f){
        settle(x,z,extent*1.5f);
        return retain*fine.cut(x,z,rx,rz,angle,depth,square);
    }
    // A large pit also shapes the water. The fine patch then holds the
    // difference between the crisp pit and the coarse one.
    std::vector<float> before;
    const bool crisp=strandId==0&&extent<1.7f;
    if(crisp){
        settle(x,z,extent*1.41f);fine.cut(x,z,rx,rz,angle,depth,square);
        before.resize(fine.dh.size());
        for(int j=0;j<FineSand::M;j++)for(int i=0;i<FineSand::M;i++)before[i+j*FineSand::M]=smoothBed(fine.cx-fine.half+i*fine.cell,fine.cz-fine.half+j*fine.cell);
    }
    Rect area(x,z,extent*2.35f+.21f);
    auto footprint=[&](int i,int j){
        float a=wx(i)-x,b=wx(j)-z;
        float u=(c*a-s*b)/rx,v=(s*a+c*b)/rz;
        float r2=u*u+v*v;
        float sharp=std::sqrt(u*u*u*u+v*v*v*v);
        float d=std::sqrt(lerp1(r2,sharp,sat(square)));
        float wear=.022f*std::sin(i*1.782f+j*.613f)+.041f*std::sin(i*.5321f-j*.9415f);
        return d+wear*sat(d);
    };
    float displaced=0,weight=0;
    auto move=[&](int k,float change){
        auto& f=field[k];
        float dy=std::clamp(f.bed+change,base[k]-.92f,base[k]+1.35f)-f.bed;
        f.bed+=dy;
        f.surface=std::max(f.bed,f.surface+dy);
        return dy;
    };
    auto rim=[](float d){
        float r=sat(1.f-std::abs(d-1.487f)*1.51f);
        return r*r*(3.f-2*r);
    };
    for(int j=area.z0;j<=area.z1;j++)for(int i=area.x0;i<=area.x1;i++){
        int k=i+j*N;
        float d=footprint(i,j);
        weight+=rim(d);
        if(d>1.17f)continue;
        float f=sat((1.17f-d)*2.206f);
        f=f*f*(3-2*f);
        float original=retain>0?field[k].bed:base[k];
        float target=original-depth*f*(1.f-.163f*std::min(1.f,d*d));
        if(field[k].bed>target){
            compaction[k]=std::max(compaction[k],retain>.01f?.944f:1.f);
            displaced-=move(k,target-field[k].bed);
            float damp=sat(1.f-std::max(0.f,field[k].bed-.284f)*1.337f);
            field[k].wet=std::max(field[k].wet,damp*.407f*f);
        }
    }
    if(weight>.0001f)for(int j=area.z0;j<=area.z1;j++)for(int i=area.x0;i<=area.x1;i++){
        float f=rim(footprint(i,j));
        if(f>0){
            int k=i+j*N;
            compaction[k]=std::max(compaction[k],.879f*f);
            move(k,f*((1.f-retain)*displaced/weight));
        }
    }
    // Newly packed faces stand steeper than a free pile. Transfer the
    // material exceeding that limit in equal amounts across an edge.
    for(int pass=0;pass<3;pass++){
        for(int j=area.z0;j<=area.z1;j++)for(int i=area.x0;i<=area.x1;i++){
            int a=i+j*N;
            for(int b:{a+1,a+N}){
                float dh=field[a].bed-field[b].bed;
                float limit=dx*(1.217f+.545f*field[a].wet);
                if(std::abs(dh)>limit){
                    float shift=std::copysign((std::abs(dh)-limit)*.43f,dh);
                    move(b,-move(a,-shift));
                }
            }
        }
    }
    if(crisp)for(int j=3;j<FineSand::M-3;j++)for(int i=3;i<FineSand::M-3;i++){
        int k=i+j*FineSand::M;
        fine.dh[k]+=before[k]-smoothBed(fine.cx-fine.half+i*fine.cell,fine.cz-fine.half+j*fine.cell);
    }
    return displaced*retain*dx*dx;
}
// Deposit the available volume over a sloped footprint. The water depth
// travels with the bed. The caller retains any amount that did not fit.
float Beach::deposit(float x,float z,float volume){
    if(!(volume>0)||std::abs(x)>23.3f||std::abs(z)>23.3f)return 0.f;
    if(strandId==0&&volume<.021f){settle(x,z,std::cbrt(volume)*1.4f);return fine.add(x,z,volume);}
    float radius=std::clamp(std::cbrt(volume)*1.33f,.169f,1.525f);
    Rect area(x,z,radius+dx);
    auto weight=[&](int i,int j){
        float u=(wx(i)-x)/radius,v=(wx(j)-z)/radius;
        float w=sat(1.f-u*u-v*v);
        return w*w;
    };
    float norm=0.f;
    for(int j=area.z0;j<=area.z1;j++)for(int i=area.x0;i<=area.x1;i++)norm+=weight(i,j);
    if(norm<.0001f)return 0;
    float added=0.f;
    for(int j=area.z0;j<=area.z1;j++)for(int i=area.x0;i<=area.x1;i++){
        int k=i+j*N;
        auto& f=field[k];float h=weight(i,j)*(volume/(norm*dx*dx));
        float a=std::max(0.f,std::min(h,base[k]+1.35f-f.bed));
        f.bed+=a;f.surface+=a;
        added+=a;
    }
    return added*dx*dx;
}

void Beach::splash(float x,float z,float radius,float strength){
    const float r=std::clamp(radius,.16f,1.8f);
    float intensity=std::clamp(std::abs(strength),.1f,16.f);
    if(onSplash) onSplash(x,z,r,intensity);
    if(std::abs(x)>23.8f||z<wx(first)+1||z>wx(endDrive)) return;
    Rect area(x,z,2*r);
    for(int j=area.z0;j<=area.z1;++j)for(int i=area.x0;i<=area.x1;++i){
        const int k=j*N+i;
        auto& f=field[k];
        float h=f.surface-f.bed;
        float u=(wx(i)-x)/r,v=(wx(j)-z)/r,d2=u*u+v*v;
        if(h<.001f || d2>4.f) continue;
        float impact=std::min(.55f,h)*std::min(7.f,intensity)*expf(-1.6f*d2);
        flux[k].right+=u*impact;
        flux[k].offshore+=v*impact;
        f.foam=std::max(f.foam,sat((2.f-d2)*intensity*.28f));
    }
}
}
