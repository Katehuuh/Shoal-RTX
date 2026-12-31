// GPU-resident granular contacts. Each pass reads an immutable snapshot.
// Velocity and position have separate buffers so the render pass only
// needs one float4 read per instance.
cbuffer Parameters:register(b0){
    uint count, oldCount, iteration, hashMask;
    float3 source; float dt;
    uint floorMode, waterStart; float particleScale, scatter;
    float3 shelf; uint burst;
};
StructuredBuffer<float4> positions:register(t0);
StructuredBuffer<float4> velocity:register(t1);
StructuredBuffer<uint> heads:register(t2);
StructuredBuffer<uint> links:register(t3);
Texture2D<float4> terrain:register(t4);
SamplerState bilinear:register(s0);
RWStructuredBuffer<float4> nextP:register(u0);
RWStructuredBuffer<float4> nextV:register(u1);
RWStructuredBuffer<uint> nextHeads:register(u2);
RWStructuredBuffer<uint> nextLinks:register(u3);
static const uint empty=0xffffffff;
float pitch(){return floorMode>0?(waterStart==0xffffffffu?.0131:.01917):.0365;}

#include "solid.hlsli"
Texture2D<float> rockBed:register(t6);
float2 seaBed(float2 xz,float y){
    if(floorMode==1)return 0;
    float2 bed=terrain.SampleLevel(bilinear,(xz/48.+.5)*(511./512.)+(.5/512.),0).xy;
    if(shelf.z>0){
        float2 uv=(xz-shelf.xy)*shelf.z;
        if(all(uv>0)&&all(uv<1)){
            float stone=rockBed.SampleLevel(bilinear,uv,0);
            if(y>stone-.077)bed.x=max(bed.x,stone);
        }
    }
    return bed;
}
uint key(int3 c){
    uint h=(asuint(c.x)*73856093u)^(asuint(c.y)*19349663u)^(asuint(c.z)*83492791u);
    return (h^(h>>15))&hashMask;
}
float rand01(uint x){
    x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; x^=x>>16;
    return float(x>>8)*(1./16777216.);
}
[numthreads(128,1,1)]
void predict(uint id:SV_DispatchThreadID){
    if(id>=count)return;
    float4 ball;
    float3 v;
    float previousSupport=0;
    if(id<oldCount){
        ball=positions[id];
        v=velocity[id].xyz;
        previousSupport=velocity[id].w;
        if(id>=waterStart)previousSupport=0;
    }else{
        // A rotating phyllotactic disk avoids seams in successive pours.
        uint k=id-oldCount;
        float a=float(k)*2.39996323+float(iteration%8192u)*.764;
        float2 ray=float2(cos(a),sin(a));
        float r=floorMode>0?.005:particleScale*(.0125+.004*rand01(id+321u));
        if(id>=waterStart)r=.0125;
        float2 s=ray*(sqrt(k+.5)*.0205*scatter);
        float phase=rand01(id+91u);
        ball=float4(source+float3(s.x,.041*phase,s.y),r);
        v=float3(.31*ray.x,-2.36-.32*rand01(id+173u),.31*ray.y);
        if(floorMode==2){
            float j=k%207u;
            float2 disc=ray*sqrt(j+.5)*.01023;
            float layer=.01215*floor(k/207u);
            ball.xyz=source+float3(disc.x,layer+.0018*phase,disc.y);
            v=float3(disc.x*1.173,-.684-.096*phase,disc.y*1.174);
            if(burst) v.xz+=.075*ray;
        }
        if(floorMode==1){
            // A 50 cm camera-mounted nozzle. Distribute each sub-frame
            // layer over a disc perpendicular to the actual launch axis.
            bool liquid=id>=waterStart;
            // Fill the aperture at 240 Hz. Successive phyllotactic
            // discs advance by a small angle so the jet is continuous
            // even as the presentation cadence varies.
            uint offsetIndex=liquid?id-waterStart:id;
            uint layer=liquid?(offsetIndex*120u+119u)/9395u:(offsetIndex*3u+2u)/250u;
            uint j=offsetIndex-(liquid?(layer*9395u)/120u:(layer*250u)/3u);
            float turn=-.00269*float(layer%8192u)-.381966*float(j)-.01717
                       +.01021*sin(layer*1.556);
            float phi=liquid?j*2.39996323+.343*float(layer%1024u):turn*6.28318531;
            float2 disc=float2(cos(phi),sin(phi))*(liquid?.02184:.01568)*sqrt(j+.5);
            float3 axis=dot(shelf,shelf)>.5?normalize(shelf):float3(-1,0,0);
            float3 right=normalize(cross(abs(axis.y)>.97?float3(0,0,1):float3(0,1,0),axis));
            float3 up=cross(axis,right);
            float3 offset=disc.x*right+disc.y*up;
            // Each batch is born during this substep. Accounting for
            // the remaining integration time avoids a double advance
            // where the frame changes between one and two solver ticks.
            float age=(count-id-1+.5)/(liquid?9395.:20000.);
            float u=(layer%4096u)*.173;
            float shift=sin(21.*disc.x+u)*cos(16.*disc.y-.7*u);
            float travel=3.*(age-dt)+(liquid?.0243*shift+.0106*cos(57.*disc.y+1.23*u):.00053*shift);
            ball.xyz=source+offset+axis*travel;
            float3 swirl=right*(disc.y*cos(u)+.043*sin(23.*disc.x))
                        -up*(disc.x*sin(u)+.039*cos(29.*disc.y));
            v=3.*normalize(axis+offset*.026+(liquid?.517:.067)*swirl);
        }
    }
    float2 bed=seaBed(ball.xz,ball.y);
    float immersion=saturate((bed.y-ball.y+ball.w)/(2.*ball.w));
    // Cache the support of a grain resting on a cluster to temper
    // compaction error from the single Jacobi contact pass per substep.
    float lift=0;
    if(burst==2&&id<waterStart&&id<oldCount){
        // A diver in the basin: source is the eye, shelf its velocity and
        // scatter the strength of the wake. The moving water picks up the
        // grains around the diver, they sink again when it calms down.
        float3 r=ball.xyz-source;
        float d=length(r),t=float(iteration)*.01667;
        // One grain in eight is light enough to drift, the rest is the bed.
        lift=scatter*smoothstep(.79,.23,d)*smoothstep(1.27,1.16,ball.y)*(rand01(id*7u+13u)<.127?1.:0.);
        float3 q=ball.xyz*11.3;
        float3 eddy=float3(sin(q.y+1.7*t)+cos(1.3*q.z-1.1*t),sin(1.1*q.z+1.3*t)+cos(.9*q.x+.7*t),sin(1.2*q.x-.9*t)+cos(1.4*q.y+1.9*t));
        float3 flow=.33*eddy+.37*shelf+float3(0,.29,0);
        v+=(flow-v)*min(1.,lift*119.*dt);
        // The diver keeps the space in front of the glass free.
        v+=r/max(d,.01)*(23.*dt*smoothstep(.37,.17,d));
    }
    v.y-=dt*(9.81-4.9*immersion)*lerp(1.,.10,previousSupport)*(1.-.93*lift);
    v*=1.-dt*(.063+immersion*4.5);
    ball.xyz+=v*dt;
    ball.y=max(ball.y,bed.x+ball.w);
    ball.xz=clamp(ball.xz,-23.9,23.9);
    nextP[id]=ball;
    nextV[id]=float4(v,immersion);
    uint old;
    InterlockedExchange(nextHeads[key((int3)floor(ball.xyz/pitch()))],id,old);
    nextLinks[id]=old;
}

[numthreads(128,1,1)]
void solve(uint id:SV_DispatchThreadID){
    if(id>=count)return;
    float4 ball=positions[id];

    float4 state=velocity[id];
    float3 at=ball.xyz,v=state.xyz;
    float cellPitch=pitch();

    float3 displacement=0,impulse=0;
    float contacts=0, support=0;
    bool flow=id>=waterStart;
    float3 viscosity=0;
    float nearby=0;
    // The linked list is rebuilt every substep. Hash collisions may add
    // extra candidates but the exact distance test rejects unrelated cells.
    // A small grit sample never needs the full volume of a liquid
    // neighbour query. Use the actual support of the pair potential.
    float volume=flow?.03212:(floorMode==1?(waterStart==0xffffffffu?.01082:.01894):cellPitch);
    int3 lower=(int3)floor((at-volume)/cellPitch);
    int3 upper=(int3)floor((at+volume)/cellPitch);
    [loop]for(int z=lower.z;z<=upper.z;++z)
    [loop]for(int y=lower.y;y<=upper.y;++y)
    [loop]for(int x=lower.x;x<=upper.x;++x){
        uint j=heads[key(int3(x,y,z))];
        uint budget=48;
        [loop]while(j!=empty&&budget>0){
            float4 b=positions[j];
            float3 d=at-b.xyz;
            float ds=dot(d,d);
            // A small margin preloads contacts before visible overlap.
            float contactDistance=(flow&&j>=waterStart?1.139:1.08)*(ball.w+b.w);
            if(flow && j>=waterStart && ds<.0287*.0287 && id!=j){
                float w=saturate(1.-ds/(.0287*.0287));
                viscosity+=(velocity[j].xyz-v)*w;
                nearby+=w;
            }
            if(ds<contactDistance*contactDistance && id!=j && ds>1e-14){
                float inv=rsqrt(ds);
                float3 n=d*inv;
                float overlap=contactDistance-ds*inv;
                float3 rel=v-velocity[j].xyz;
                float vn=dot(rel,n);
                float3 tangent=rel-vn*n;
                float pressure=(flow?.574:.53)*overlap/dt;
                if(flow&&j>=waterStart){
                    // Newly ejected water is a fast free jet. Limit its
                    // pressure correction but retain the full hydrostatic
                    // support at depth after it loses momentum.
                    float launch=smoothstep(.71,5.7,dot(state.xyz,state.xyz));
                    pressure=min(pressure,lerp(1.72,.372,launch)+max(-vn,0.)*.17);
                }
                float normalPush=max(-vn,0.)*.25+pressure;
                float granularFriction=floorMode==1?.68:floorMode>0?.52:.374;
                float friction=(flow||j>=waterStart)?.002:min(.59,(granularFriction+.15*state.w)*normalPush*rsqrt(dot(tangent,tangent)+1.e-6));
                // The projected response is distributed in proportion to
                // inverse mass. A 25 mm water parcel has roughly six times
                // the mass of a 10 mm quartz grain.
                float weight=flow==(j>=waterStart)?1.:(flow?.292:1.708);
                impulse+=(n*normalPush-friction*tangent)*weight;
                displacement+=n*(overlap*.31*weight);
                support+=max(0.,n.y);
                contacts++;
            }else if(id>=waterStart&&j>=waterStart&&id!=j&&ds<contactDistance*contactDistance*1.25){
                float r=sqrt(ds);
                impulse-=d/r*(.025*saturate(1.-(r-contactDistance)/(contactDistance*.12)));
            }
            j=links[j];budget--;
        }
    }
    at+=displacement/(1.+.09*max(0.,contacts-2.));
    v+=impulse/(1.+.21*max(0.,contacts-1.));
    // Damp small motions in densely supported grains while keeping the
    // exposed upper layer mobile enough to avalanche down the pile.
    if(flow){
        v+=viscosity*(.214/max(nearby,.51));
        v*=.997;
    }else if(contacts>=3 && support>.60){
        float packed=saturate((contacts-2)*.24);
        v*=1.-packed*(floorMode==1?.203:floorMode>0?.213:.14);
        if(dot(v,v)<.0007 && packed>.7) v=0;
        // Limit creep of dry grains packed under the flow. A fresh
        // impact exceeds the static threshold and releases the grains.
        if(floorMode==1&&support>.94&&dot(v,v)<.0037)v=0;
    }
    if(floorMode==1){
        float3 before=ball.xyz-state.xyz*dt;
        float3 saved=at;
        collideCourt(at,v,ball.w,before,flow);
        if(!flow&&at.y>saved.y+.00000025){
            float slip=dot(v,v);
            if(slip<.0073) v=0;
            else if(slip<.257) v*=.774;
        }
    }
    float ground=seaBed(at.xz,at.y).x+ball.w;

    if(at.y<=ground+.00015){
        float s=floorMode>0?.0097:48./511.;
        float gx=seaBed(at.xz+float2(s,0),at.y).x-seaBed(at.xz-float2(s,0),at.y).x;
        float gz=seaBed(at.xz+float2(0,s),at.y).x-seaBed(at.xz-float2(0,s),at.y).x;
        float3 n=normalize(float3(clamp(-gx,-s*4.,s*4.),2.*s,clamp(-gz,-s*4.,s*4.)));
        float vn=dot(v,n);
        float3 vt=v-vn*n;
        float friction=(flow?.021:(floorMode>0?.832:.54)+.18*state.w)*max(0.,-vn);
        float bounce=vn<-.25?-vn*(floorMode&&!flow?.069:.13):max(0.,vn);
        v=vt*(1.-saturate(friction*rsqrt(dot(vt,vt)+1.e-10)))+n*bounce;
        at.y=max(at.y,ground);
    }
    nextP[id]=float4(at,ball.w);
    nextV[id]=float4(clamp(v,-9.,9.),saturate((support-.15)*2)*saturate((contacts-1)*.4));
}
