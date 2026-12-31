// Static triangles of the classic courtyard. A cell contains indices of
// nearby faces including a margin for the radius and motion of a grain.
// Vertices and UVs come from the same mesh that the OptiX path traverses.
struct Surface {
    float4 p,u,v,n,tex,rest;
};
StructuredBuffer<uint> rangeStart:register(t5);
StructuredBuffer<Surface> surfaces:register(t7);
StructuredBuffer<uint> surfaceIndex:register(t8);
Texture2D<float4> ivyMask:register(t9);
Texture2D<float4> flowerMask:register(t10);
Texture2D<float4> chainMask:register(t11);

float solidAlpha(float type,float2 st){
    st=frac(st);
    return type==1?ivyMask.SampleLevel(bilinear,st,.57).r:
           type==2?flowerMask.SampleLevel(bilinear,st,.57).r:
                   chainMask.SampleLevel(bilinear,st,.57).r;
}
bool covered(Surface s,float2 uv,float radius){
    if(s.p.w==0)return true;
    float2 st=s.tex.xy+s.tex.zw*uv.x+s.rest.xy*uv.y;
    if(solidAlpha(s.p.w,st)>=.423)return true;
    // At an edge, test the grain's finite patch in two orthogonal
    // directions of the triangle. A small hole between leaves can
    // still support a sphere whose diameter is larger than the opening.
    float2 du=s.tex.zw*(rsqrt(s.u.w)*radius*.947);
    float2 dv=(s.rest.xy-s.tex.zw*(s.rest.z/s.u.w))*(sqrt(s.u.w*s.n.w)*radius*.947);
    float a=solidAlpha(s.p.w,st+du)+solidAlpha(s.p.w,st-du);
    float b=solidAlpha(s.p.w,st+dv)+solidAlpha(s.p.w,st-dv);
    return max(a,b)>=.778||a+b>=1.13;
}
float2 coordinates(Surface s,float3 p){
    float du=dot(s.u.xyz,p),dv=dot(s.v.xyz,p);
    return float2(s.v.w*du-s.rest.z*dv,s.u.w*dv-s.rest.z*du)*s.n.w;
}
bool faceInterior(float2 b){
    return b.x>=0&&b.y>=0&&b.x+b.y<=1;
}
float2 nearestEdge(Surface s,float3 offset){
    float a=saturate(dot(s.u.xyz,offset)/s.u.w);
    float b=saturate(dot(s.v.xyz,offset)/s.v.w);
    float3 edge=s.v.xyz-s.u.xyz;
    float c=saturate(dot(edge,offset-s.u.xyz)*s.rest.w);
    float3 p0=offset-a*s.u.xyz,p1=offset-b*s.v.xyz,p2=offset-(s.u.xyz+edge*c);
    float t0=dot(p0,p0),t1=dot(p1,p1),t2=dot(p2,p2);
    return t2<min(t0,t1)?float2(1-c,c):t0<t1?float2(a,0):float2(0,b);
}
void resolveWall(inout float3 at,inout float3 v,float3 normal,float depth,bool water){
    at+=depth*normal;
    float vn=dot(v,normal);
    if(vn>=0)return;
    float3 slip=v-vn*normal;
    float friction=water?.039:.798;
    float e=vn<-.25?(water?.085:.064):0.;
    float fade=saturate(friction*(-vn)*rsqrt(dot(slip,slip)+1.e-10));
    v=slip*(1.-fade)-normal*(vn*e);
}
void collideCourt(inout float3 at,inout float3 v,float radius,float3 before,bool water){
    int3 tile=(int3)floor((at-float3(-6.32,-.04,3.64))*25.);
    if(any(tile<0)||any(tile>=int3(160,96,240)))return;
    uint cell=tile.x+160*(tile.y+96*tile.z);
    uint key=rangeStart[cell],stop=rangeStart[cell+1];
    [loop]for(;key<stop;++key){
        Surface s=surfaces[surfaceIndex[key]];
        float3 offset=at-s.p.xyz;
        float3 N=s.n.xyz;
        float height=dot(N,offset);
        float prior=dot(N,before-s.p.xyz);
        bool crossed=height*prior<0;
        if(!crossed&&abs(height)>radius+.00012)continue;
        float2 uv=coordinates(s,offset);
        bool planeHit=faceInterior(uv);
        if(crossed){
            float3 meet=lerp(before-s.p.xyz,offset,saturate(prior/(prior-height)));
            float2 through=coordinates(s,meet);
            if(faceInterior(through)&&covered(s,through,radius)){
                resolveWall(at,v,N*(prior>0?1.:-1.),radius+abs(height),water);
                continue;
            }
        }
        if(!planeHit)uv=nearestEdge(s,offset);
        float3 d=offset-uv.x*s.u.xyz-uv.y*s.v.xyz;
        float len2=dot(d,d);
        if(len2>radius*radius||!covered(s,uv,radius))continue;
        float depth=sqrt(len2);
        float3 normal=depth>.000002?d/depth:N*(prior>0?1.:-1.);
        resolveWall(at,v,normal,radius-depth,water);
    }
}
