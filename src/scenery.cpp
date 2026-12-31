// Procedural coastal vegetation, shoreline rocks and sun court.
// Dimensions are in metres. Only the architecture generator uses a local frame.
#include "shared.h"
#include "physics_mesh.h"
#include <utility>
#include <array>
#include <string>
#include <sstream>
#include <fstream>
#include <stdexcept>

namespace shoal {
namespace {
constexpr float PI = 3.14159265359f, TAU=2*PI;
constexpr V Y{0,1,0},X{1,0,0},Z{0,0,1};
inline V dir(float a){return {cosf(a),0,sinf(a)};}
inline V mix(V a,V b,float t){return a+(b-a)*t;}
inline float sat(float a){return std::clamp(a,0.f,1.f);}
inline V sandAt(float x,float z){return {x,baseY(x,z),z};}
struct Garden {
 Scenery result;
 Mesh& m=result.mesh;
 uint32_t seed=0x5C0A826Bu;
 float randf(float low=0,float high=1){
    seed=1664525u*seed+1013904223u;
    return low+(high-low)*float(seed>>8u)*(1.f/16777216.f);
 }
 uint32_t count()const{return uint32_t(m.vertices.size());}
 void tri(uint32_t a,uint32_t b,uint32_t c){
    m.indices.push_back(a);m.indices.push_back(b);m.indices.push_back(c);
 }
 void span(uint32_t a,uint32_t b,uint32_t c,uint32_t d){
    tri(a,b,c);tri(a,c,d);
 }
 void quad(V a,V b,V c,V d,V n,V col,Material mat){
    uint32_t i=count();
    bool reverse=dot(cross(b-a,d-a),n)<0;
    float w=len(b-a),h=len(d-a);
    m.vertices.push_back({a,n,{0,0},col,mat}); m.vertices.push_back({b,n,{w,0},col,mat});
    m.vertices.push_back({c,n,{w,h},col,mat}); m.vertices.push_back({d,n,{0,h},col,mat});
    if(reverse)span(i,i+3,i+2,i+1);else span(i,i+1,i+2,i+3);
 }
 // Extrude an arbitrary convex four-sided cross section along a straight axis.
 void prism(V a,V b,V c,V d,V shift,V col,Material mat){
    V n=norm(shift);
    quad(a,b,c,d,-n,col,mat);quad(a+shift,b+shift,c+shift,d+shift,n,col,mat);
    V p[]={a,b,c,d,a};
    V centre=(a+b+c+d)*.25f;
    for(int j=0;j<4;++j){
       V lo=p[j],hi=p[j+1],normal=norm(cross(n,hi-lo));
       if(dot(normal,lo-centre)<0)normal=-normal;
       quad(lo,hi,hi+shift,lo+shift,normal,col,mat);
    }
 }
 void box(V p,V r,V col,Material mat){
    V a=p-r,b=a+X*(2*r.x),c=b+Y*(2*r.y),d=a+Y*(2*r.y);
    prism(a,b,c,d,Z*(2*r.z),col,mat);
 }
 void cylinder(V a,V b,float ra,float rb,V col,Material mat,int sides=8,bool capped=false){
    V axis=norm(b-a),ex=norm(cross(axis,fabsf(axis.x)>.8f?Z:X)),ez=cross(ex,axis);
    float h=len(b-a);
    uint32_t base=count();
    for(int i=0;i<sides;++i){
       float t=float(i)/sides;
       V r=ex*cosf(t*TAU)+ez*sinf(t*TAU);
       V normal=norm(r*h+axis*(ra-rb));
       m.vertices.push_back({a+r*ra,normal,{t,0},col,mat});
       m.vertices.push_back({b+r*rb,normal,{t,h},col,mat});
       uint32_t j=base+2*i,k=base+2*((i+1)%sides);
       span(j,j+1,k+1,k);
    }
    if(!capped)return;
    for(int s=0;s<2;++s){
        auto start=count();
        for(int i=0;i<sides;++i){
            V p=m.vertices[base+2*i+s].pos;
            m.vertices.push_back({p,s?axis:-axis,{0,0},col,mat});
        }
        for(int i=1;i<sides-1;++i){
            if(s)tri(start,start+i+1,start+i);else tri(start,start+i,start+i+1);
        }
    }
 }
 // Latitude rows with continuous normals around their seam.
 void cobble(V centre,V r,V col,Material mat,int n,float rough=0){
    int rings=n/2+1;
    float phase=randf(0,TAU);
    auto start=count();
    for(int j=0;j<=rings;++j){
       float v=float(j)/rings,phi=(v-.5f)*PI;
       for(int i=0;i<n;++i){
          float u=float(i)/n;
          V d=dir(TAU*u)*cosf(phi)+Y*sinf(phi);
          float t=phase+dot(d,V{4.4f,3.8f,2.1f});
          float strata=sinf(phase+12*d.y+3*d.x+2*d.z);
          float q=.39f*sinf(t)+.32f*cosf(5*d.z+3*d.x-2*d.y)+.2f*strata+.12f*sinf(9*d.x-13*d.z+phase);
          V pert=d;
          if(rough>0){
            pert=pert*(1+rough*q);
            pert.y+=rough*(.6f*d.y*(1.f-d.y*d.y)+.1f*d.x);
            pert.x+=rough*(.5f*d.z+.4f*d.y);
          }
          V p=centre+mul(r,pert);
          V normal=norm({d.x/r.x,d.y/r.y,d.z/r.z});
          float grade=(1+rough*(.3f*q+.1f*strata))*(.77f+.23f*sat(d.y*1.1f+.35f));
          if(mat==Rock)grade*=.73f+.27f*sat((p.y+.12f)*2.8f);
          m.vertices.push_back({p,normal,{u,v},col*grade,mat});
       }
    }
    for(int j=0;j<=rings;++j)for(int i=0;i<n;++i){
       int k=(i+1)%n;
       uint32_t i0=start+j*n+i,i1=start+j*n+k;
       if(j<rings){
         if(j>0)tri(i0,i0+n,i1);
         if(j<rings-1)tri(i1,i0+n,i1+n);
       }
       if(j&&j<rings&&rough>0){
          V du=m.vertices[i1].pos-m.vertices[start+j*n+(i+n-1)%n].pos;
          V dv=m.vertices[i0+n].pos-m.vertices[i0-n].pos;
          m.vertices[i0].normal=norm(cross(dv,du));
       }
    }
 }
 // Each blade is a separate arched ribbon with a midrib and rolled edges.
 void blade(V root,V ext,V up,V side,float lift,float width,float fold,V col,int segments,bool ridge=true){
    int splits=ridge?2:1, stride=splits+1;
    auto first=count();
    for(int j=0;j<=segments;++j){
       float t=float(j)/segments,mid=4*t*(1-t);
       float w=width*(.13f*(1-t)+powf(std::max(0.f,mid),.66f)*(1.14f-.37f*t));
       V p=root+ext*t+up*(lift*mid);
       V tangent=norm(ext+up*(4*lift*(1-2*t)));
       V n=norm(cross(tangent,side));
       if(dot(n,up)<0)n=-n;
       bool flip=dot(cross(tangent,side),n)<0;
       for(int i=0;i<=splits;++i){
          float u=float(i)/splits,k=u*2-1;
          V at=p+side*(k*w)+up*(w*fold*fabsf(k));
          V no=norm(n-side*(k*fold));
          float tone=(.65f+.45f*t)*(1.f-.06f*fabsf(k));
          m.vertices.push_back({at,no,{u,t},col*tone,Leaf});
          if(j<segments&&i<splits){
             auto a=first+j*stride+i;
             if(j==segments-1){
                if(!flip)tri(a,a+stride+1,a+1);else tri(a,a+1,a+stride+1);
             }else if(!flip)span(a,a+stride,a+stride+1,a+1);
             else span(a,a+1,a+stride+1,a+stride);
          }
       }
    }
 }
 void shrub(V origin,float h,int stems,bool grass=false){
    float phase=randf(0,TAU);
    for(int i=0;i<stems;++i){
       float a=phase+i*2.39996f+randf(-.25f,.25f),t=(i+.5f)/stems;
       V d=dir(a),s=cross(Y,d),p=origin+d*(h*randf(.02f,.16f));
       float size=h*randf(.66f,1.25f);
       V tip=(d*(.8f-.66f*t)+Y*(.12f+.91f*t))*size;
       V tone=mix({.115f,.245f,.07f},{.48f,.61f,.16f},sat(t*.51f+randf(-.22f,.54f)));
       if(grass)tone=mix(tone,{.74f,.60f,.31f},randf(.12f,.8f));
       blade(p,tip,Y,norm(s+Y*randf(-.35f,.35f)),size*randf(.035f,.29f),
             size*(grass?randf(.009f,.039f):randf(.067f,.153f)),grass?.12f:-.36f,tone,grass?3:6,!grass);
    }
 }
 void seaGrape(V p,float size){
    float angle=randf(0,TAU);
    V old{.173f,.156f,.081f};
    // Leaning stems carry paired oval leaves. Their attachment angle changes
    // with the age of the branch and the height above the sand.
    int n=int(randf(4.f,9.f));
    for(int i=0;i<n;i++){
        V dir0=dir(angle+2.4f*i);
        float H=size*randf(.41f,1.18f);
        V root=p+dir0*size*randf(.01f,.16f);
        V top=root+Y*H+dir0*(size*randf(.19f,.82f));
        V elbow=mix(root,top,.44f)+dir0*(size*.104f);
        cylinder(root,elbow,.019f*size,.012f*size,old,Bark,5);
        cylinder(elbow,top,.013f*size,.003f*size,old,Bark,5);
        float off=randf(0,TAU);
        for(int j=0;j<12;j++){
            float t=(j+.4f)/12.f;
            V stem=mix(elbow,top,t),d=dir(off+2.44f*j);
            V start=stem+d*.024f;
            float l=randf(.094f,.21f)*(.66f+.32f*size);
            V tone=mix({.09f,.164f,.064f},{.29f,.469f,.147f},randf(.1f,.97f)*(.65f+.45f*t));
            if(randf()<.12f)tone={.411f,.288f,.108f};
            V ext=(d+Y*(randf(-.35f,.38f)+t*.57f))*l;
            cylinder(stem,start,.004f,.003f,old,Bark,4);
            blade(start,ext,Y,norm(cross(d,Y)+Y*randf(-.33f,.33f)),l*randf(.08f,.22f),
                  l*randf(.24f,.44f),-.15f,tone,6,true);
        }
    }
 }
 void palm(V foot,V lean,float h,float spread,int quality){
    float phase=randf(0,TAU);
    V sway=dir(phase)*h*.045f;
    auto trunk=[&](float t){return foot+Y*(h*t)+lean*(t*(1.8f-.8f*t))+sway*sinf(t*PI);};
    bool mobile=fabsf(foot.x-4.31f)<.002f&&fabsf(foot.z+.51f)<.002f;
    if(mobile){
       result.palmLow=trunk(.064f);
       result.palmHigh=trunk(.923f);
       result.palmMid=trunk(.4935f);
    }else if(fabsf(foot.x+2.41f)<.002f&&fabsf(foot.z+5.35f)<.002f){
       result.fernLow=trunk(.063f);result.fernHigh=trunk(.915f);result.fernMid=trunk(.489f);
    }
    float radius=std::min(.255f,.060f+.018f*h);
    auto girth=[&](float t){return radius*(1.03f-.28f*t+.62f*expf(-19*t)+.2f*powf(t,14.f)+.045f*sinf(11*t+phase));};
    V bark=mix({.34f,.275f,.195f},{.61f,.53f,.425f},randf());
    int segs=quality==2?16:9,n=int(h*(quality>0?6.6f:3.5f));
    if(mobile){
        V base=trunk(.064f);
        cylinder(base-Y*.021f,base,girth(.064f)*1.012f,girth(.064f),{.564f,.406f,.216f},Wood,39,true);
        for(int j=0;j<7;j++){
            float r=.023f+j*.018f;
            for(int i=0;i<38;i++){
                V a=base+dir(TAU*i/38)*r-Y*.022f,b=base+dir(TAU*(i+1)/38)*r-Y*.022f;
                cylinder(a,b,.00141f,.00136f,{.442f,.241f,.12f},Fresh,5);
            }
        }
    }
    for(int i=0;i<n;++i){
       const auto heightAt=[&](int k){
          float p=float(k)/n;
          return (k==0||k==n)?p:p+.16f*sinf(k*2.7f+phase)/n;
       };
       float t=heightAt(i),b=heightAt(i+1);
       bool buried=mobile&&b<=.064f;
       if(mobile&&!buried)t=std::max(t,.064f);
       V a=trunk(t),c=trunk(b);
       V shade=bark*(randf(.92f,1.09f)*(.77f+.23f*sat(t*4)));
       if(buried)continue;
       float ra=girth(t),rb=girth(b);
       V overlap=norm(c-a)*.011f;
       cylinder(a-overlap,c+overlap,ra,rb*1.015f,shade,Bark,segs);
       if(quality){
         float f=.88f+.055f*sinf(i*3.6f+.3f*phase);
         V ring=mix(a,c,f);
         cylinder(ring,c,rb*1.041f,rb*1.014f,shade*.734f,Bark,segs);
         cylinder(mix(a,c,f-.07f),ring,rb*.994f,rb*1.055f,shade*1.23f,Bark,segs);
       }
    }
    if(quality>0)for(int i=0;i<18;++i){
       V d=dir(TAU*i/18.f);
       V a=trunk(.064f),b=foot+d*randf(.3f,.6f)+Y*randf(.12f,.27f),c=foot+d*randf(.62f,.9f)-Y*.04f;
       if(mobile)continue;
       cylinder(a,b,.055f,.036f,bark*.73f,Bark,5);
       cylinder(b,c,.036f,.013f,bark*.62f,Bark,5);
    }
    V top=trunk(1);
    if(quality)for(int j=0;j<20;++j){
       V d=dir(phase+j*2.39996f);
       V p=top-Y*(.46f-j*.023f);
       cylinder(p,p+d*randf(.19f,.32f)+Y*randf(.05f,.3f),.157f,.058f,bark*randf(.55f,1),Bark,6,true);
    }
    // Each frond sheds a shield-shaped petiole base. Place these on
    // overlapping helices at the crown rather than a stack of bands.
    if(quality){
        int shields=quality==2?72:37;
        for(int j=0;j<shields;j++){
            float v=(j+.5f)/shields;
            float age=1-v;
            float t=.55f+.422f*v+.013f*sinf(j*3.47f);
            float a=phase+j*2.39996323f;
            V d=dir(a),s=cross(Y,d),p=trunk(t);
            float k=girth(t);
            V start=p+d*(k*.88f);
            V wide=s*k*(.53f+.19f*v);
            V face=p+d*(k*(1.025f+.389f*v*v));
            V peak=face+Y*(.089f+.12f*v+.026f*sinf(j*7.35f));
            V lo=face-Y*(.098f+.043f*v);
            V tip=peak+d*(v*.038f)+s*(.035f*cosf(.57f*j));
            V l=start+wide,r=start-wide;
            V shell=mix({.40f,.236f,.096f},{.564f,.373f,.176f},.47f+.44f*sinf(a*2.53f));
            shell=mix(shell,bark,.64f*age);
            V c=face+d*(.014f+.029f*v);
            quad(lo,r,tip,c,norm(d-s*.397f),shell*.801f,Bark);
            quad(lo,c,tip,l,norm(d+s*.397f),shell,Bark);
            cylinder(tip,tip-d*.053f+Y*.018f,.012f,.0047f,shell*1.23f,Bark,5);
            if(quality==2){
                V end=lo+d*(.029f+.03f*v)-Y*(.041f+.034f*cosf(3.12f*j));
                cylinder(c,lo,.0042f,.0038f,shell*.74f,Bark,4);
                cylinder(lo,end,.0038f,.0009f,shell*.89f,Bark,3);
            }
        }
    }
    int fronds=quality==2?27:quality?23:17;
    for(int i=0;i<fronds;++i){
       float az=phase+i*2.399963f+randf(-.22f,.22f);
       float f=(i+.5f)/fronds;
       V d=dir(az),s=cross(Y,d);
       V base=top+Y*(.31f*(f-.5f));
       float power=spread*randf(.85f,1.12f),arc=power*randf(.21f,.31f),curve=power*randf(-.124f,.124f);
       V reach=d*(power*(.52f+.48f*sinf(f*PI)))+Y*(power*(-.78f+f*1.40f));
       auto axis=[&](float t){return base+reach*t+Y*(arc*4*t*(1-t))+s*(curve*t*t);};
       V green=mix({.123f,.217f,.087f},{.41f,.556f,.212f},sat(f*.43f+randf(-.17f,.37f)));
       // Desiccate the pendant lower fronds. Their leaflets turn
       // yellow and then brown while the compact central shoots stay green.
       float dryness=sat((.342f-f+.051f*sinf(9.71f*i+phase))*3.81f);
       V straw=mix({.512f,.365f,.144f},{.726f,.527f,.236f},.44f+.35f*sinf(i*.654f+phase));
       green=mix(green,straw,dryness*.885f);
       float L=power/3.5f;
       int pieces=quality?10:5;
       for(int j=0;j<pieces;++j){
          float t=float(j)/pieces,u=float(j+1)/pieces;
          cylinder(axis(t),axis(u),(.039f-.033f*t)*L,(.039f-.033f*u)*L,mix(bark,green,t),Bark,quality?5:3);
       }
       int blades=quality==2?52:quality?29:19;
       for(int j=0;j<blades;++j)for(float sign:{-1.f,1.f}){
          float t=.085f+.902f*(j+randf(.1f,.88f))/blades;
          V tangent=norm(reach+Y*(arc*4*(1-2*t))+s*(curve*2*t));
          float wide=power*(.065f+.17f*sinf(powf(t,.64f)*PI))*randf(.8f,1.14f);
          float drop=randf(.27f,.96f)*(1.1f-.33f*f);
          V ray=(s*sign*(1.13f-.82f*t)+tangent*(.28f+.47f*t)-Y*(drop+.371f*dryness))*wide;
          ray=ray*(1-.081f*dryness);
          V across=norm(tangent+Y*randf(-.32f,.22f));
          blade(axis(t),ray,Y,across,wide*randf(.05f,.26f),power*randf(.32f,.58f)/blades,
                -.34f,green*randf(.74f,1.32f),quality==2?4:quality?3:2,quality==2);
       }
    }
    if(quality)for(int i=0;i<11;++i){
       V c=top+dir(phase+2.4f*i)*randf(.24f,.37f)-Y*randf(.13f,.46f);
       cobble(c,{.115f,.151f,.112f},mix({.37f,.42f,.12f},{.7f,.44f,.13f},randf()),Bark,9,.09f);
    }
 }
 // Ridge field in local terrain units. Each island has a different tidal outline.
 float headHeight(float x,float z,float seedPhase,float h){
    float r2=x*x+z*z;
    float f=.85f-.70f*r2;
    float px=x*4+seedPhase,pz=z*4.5f;
    f+=.15f*cosf(px)*sinf(pz)+.12f*sinf(px+pz*.75f);
    float amplitude=.067f;
    for(int k=0;k<4;++k){
       f+=amplitude*(sinf(2.1f*px+pz)*cosf(1.7f*pz-px)-fabsf(sinf(2.7f*px+pz*1.35f))*.75f);
       float xx=2*px-pz*.33f;
       pz=2.1f*pz+px*.65f;px=xx;
       amplitude*=.57f;
    }
    return std::max(-2.2f,h*f);
 }
 void headland(float x,float z,float width,float depth,float height,int steps,int trees){
    auto start=count();
    float phase=randf(0,200);
    auto point=[&](float u,float v){
       return V{x+u*width,headHeight(u,v,phase,height),z+v*depth};
    };
    float delta=2.92f/steps;
    for(int j=0;j<=steps;++j)for(int i=0;i<=steps;++i){
       float u=-1.46f+i*delta,v=-1.46f+j*delta;
       V p=point(u,v);
       V normal=norm(cross(point(u,v+delta*.5f)-point(u,v-delta*.5f),
                           point(u+delta*.5f,v)-point(u-delta*.5f,v)));
       float k=sat((normal.y-.63f)*5.5f);
       V green=mix({.115f,.222f,.145f},{.33f,.395f,.186f},randf(.02f,.8f)+.14f*sinf(u*43+v*22));
       V tint=mix({.34f,.302f,.272f},green,k);
       if(p.y<.58f)tint=mix({.67f,.59f,.43f},tint,sat(1.f-2*(normal.y-.5f)+p.y));
       m.vertices.push_back({p,normal,{u,v},tint,Island});
       if(i<steps&&j<steps){
          auto k0=start+j*(steps+1)+i;
          span(k0,k0+steps+1,k0+steps+2,k0+1);
       }
    }
    for(int i=0;i<trees;++i){
       V p=point(randf(-1,1),randf(-1,1));
       if(p.y<-.02f)continue;
       float w=randf(.55f,1.3f),h=w*randf(.75f,1.51f);
       V green=mix({.11f,.195f,.103f},{.32f,.407f,.143f},randf());
       auto saved=seed;
       if(trees>200 && p.x*p.x+p.z*p.z<32.f*32.f){
          // Small overlapping lobes and fringes give the near canopy a porous silhouette.
          V c=p+Y*.32f;
          cobble(c,{w*.85f,h*.89f,w*.96f},green*.75f,Island,8,.35f);
          for(int b=0;b<5;++b){
             V out=dir(b*2.4f+phase);
             V q=c+out*(w*randf(.28f,.8f))+Y*(h*randf(.2f,.77f));
             float s=w*randf(.25f,.53f);
             cobble(q,{s,s*.83f,s},green*randf(.74f,1.18f),Island,6,.42f);
             if(trees<300||i%3==0){
                for(int l=0;l<5;++l){
                   V d=dir(l*2.4f+randf());
                   V ray=(d*.73f+Y*randf(.22f,1.14f))*s;
                   blade(q+Y*(s*.38f),ray,Y,cross(d,Y),.22f*s,.24f*s,-.22f,green,2,false);
                }
             }
          }
          seed=saved;randf(); // Keep distant scenery independent of crown detail.
       }else cobble(p+Y*.23f,{w,h,w*1.13f},green,Island,7,.42f);
       if(i%49==0&&trees>=300)palm(p-Y*.4f,dir(randf(0,TAU)),randf(3.2f,5.7f),randf(1.9f,2.7f),0);
    }
 }
 void outcrop(float x,float z,float r,float yScale,float buried=0.f,bool collide=true){
    V radii{r*randf(.9f,1.14f),r*yScale,r*randf(.71f,1.2f)};
    V p=sandAt(x,z)-Y*(buried*radii.y);
    V colour=mix({.23f,.204f,.20f},{.58f,.511f,.435f},randf(.1f,1));
    cobble(p,radii,colour,Rock,r>.8f?24:r>.33f?18:11,randf(.17f,.342f));
    if(r>.24f&&collide)result.rocks.push_back({p,radii});
    for(int j=0;j<7;++j){
       V q=p+dir(randf(0,TAU))*(r*randf(.86f,1.24f));
       q.y=baseY(q.x,q.z);
       float s=randf(.045f,.32f)*r;
       V radii2{s,s*randf(.45f,.85f),s*randf(.75f,1.1f)};
       cobble(q,radii2,colour*randf(.75f,1.36f),Rock,s>.18f?12:7,.3f);
       if(s>.32f&&collide)result.rocks.push_back({q,radii2});
    }
 }
 void shell(V p,float size){
    V d=dir(randf(0,TAU)),s=cross(Y,d);
    auto first=count();
    V outer=mix({.88f,.78f,.63f},{.78f,.446f,.29f},randf());
    for(int i=0;i<=14;++i){
       float a=(i/14.f-.5f)*1.98f;
       V away=d*cosf(a)+s*sinf(a);
       float ridge=i%2==0?1.f:.78f;
       for(int k=0;k<=4;++k){
          float t=k*.25f;
          float y=(.025f+.32f*sinf(powf(t,.76f)*PI)*cosf(a))*ridge;
          V n=norm(Y+away*(t-.3f)+s*a*.48f);
          V col=mix(outer,{.95f,.907f,.806f},t)*(.81f+.21f*ridge);
          m.vertices.push_back({p+(away*(t+.14f)+Y*y)*size,n,{t,0},col,Plain});
          auto index=first+i*5+k;
          if(i&&k)span(index-6,index-5,index,index-1);
       }
    }
 }
#include "crown.inl"
 // Sandy shelf, with a second sparse variant for the rock experiments.
 void beach(bool bare,bool cove){
    if(!bare){
        headland(-36,-55,36,22,7,75,0);
        headland(31,-61,39,24,6,70,0);
    }
    if(!cove){
    outcrop(-6.35f,4.15f,.87f,.82f,.24f);
    outcrop(-6.97f,3.55f,.39f,.66f,.2f);
    outcrop(-8.04f,4.37f,1.08f,.96f,.21f);
    outcrop(-4.76f,2.53f,.62f,.72f,.28f);
    outcrop(5.51f,3.03f,.67f,.63f,.19f);
    outcrop(7.46f,3.27f,.47f,.92f,.11f);
    outcrop(7.85f,4.63f,.84f,.71f,.22f);
    for(int i=0;i<19;++i){
       float side=i%2?1.f:-1.f;
       float scale=bare&&side<0?.149f:1.f;
       outcrop(side*randf(11.5f,22.3f),randf(-.5f,6.74f),scale*randf(.28f,1.29f),randf(.46f,.95f));
    }
    }else{
        // A long open reach at dawn. The foreground is populated by the
        // dynamic stones, with two small groups left far down the strand.
        for(int i=0;i<17;i++){
            float side=i%3?1.f:-1.f;
            float radius=randf(.188f,.881f);
            outcrop(side*randf(22.7f,31.43f),randf(-1.5f,6.41f),radius,randf(.54f,.983f));
        }
    }
    auto clear=[](V p){
       bool cutSite=p.x>4.39f&&p.x<6.54f&&p.z> -2.71f&&p.z<1.17f;
       bool pit=(p.x-3.68f)*(p.x-3.68f)+(p.z+4.1f)*(p.z+4.1f)<1.17f;
       return cutSite||pit||((p.x-5)*(p.x-5)+(p.z+3)*(p.z+3)<2.78f) || (p.x*p.x<5.7f&&p.z>=-7);
    };
    // Small shoreline pebbles break up the contact between sand and large rocks.
    for(int i=0;i<(cove?54:123);++i){
       float x=randf(-14.f,14.f),z=randf(-4.8f,2.74f);
       if(fabsf(x)<2.2f&&i%4)continue;
       for(int j=0;j<9;++j){
          float r=randf(.009f,.048f)*(j==0?1.62f:.67f);
          V p=sandAt(x+randf(-.52f,.52f),z+randf(-.33f,.33f));
          if(clear(p)&&fabsf(p.x)>2.24f)continue;
          if(i%7==0&&j<2)shell(p,.068f);
          else cobble(p,{r,r*randf(.31f,.65f),r*.78f},mix({.27f,.198f,.14f},{.92f,.794f,.623f},randf()),Rock,6,.16f);
       }
    }
    shell(sandAt(-.88f,-2.14f),.103f);
    shell(sandAt(1.55f,-2.81f),.084f);
    shell(sandAt(1.59f,-2.73f),.055f);
    if(bare)return;
    auto tree=[&](float x,float z,float h,V lean,float spread,int quality){
       V p=sandAt(x,z);
       auto begin=count();auto index=m.indices.size();
       palm(p-Y*.19f,lean,h,spread,quality);
       // Keep the seaward palm separate so it can be uprooted along with
       // the entire crown. Root and tip are shared by physics and optics.
       if(fabsf(x-4.31f)<.002f&&fabsf(z+.51f)<.002f){
           Mesh& trunk=result.tree;
           V centre=(result.palmLow+result.palmHigh)*.5f;
           for(size_t j=begin;j<m.vertices.size();j++){
               Vertex point=m.vertices[j];point.pos=point.pos-centre;
               trunk.vertices.push_back(point);
           }
           for(size_t j=index;j<m.indices.size();j++)trunk.indices.push_back(m.indices[j]-begin);
           m.vertices.resize(begin);m.indices.resize(index);
           // Ground anchor and exposed, fractured wood under the hinge.
           cylinder(p-Y*.26f,p+Y*.09f,.286f,.198f,{.373f,.271f,.162f},Bark,25,true);
       }
       for(int j=0;j<4;++j){
          V q=p+dir(randf(0,TAU))*randf(.25f,.93f);
          if(!clear(q))shrub(sandAt(q.x,q.z)-Y*.04f,randf(.32f,.83f),11);
       }
       if(fabsf(x)<17)for(int k=0;k<3;++k){
           float t=(k+.5f)*.225f;
           V q=p+Y*(h*t)+lean*(t*(1.8f-.8f*t));
           result.rocks.push_back({q,{.174f,h*.143f,.174f}});
       }
    };
    // Low lateral crowns give the player a strong foreground silhouette.
    tree(4.31f,-.51f,5.27f,{-2.186f,0,.36f},3.34f,2);
    tree(6.54f,-.82f,5.72f,{.88f,0,.61f},3.16f,2);
    tree(8.13f,.61f,3.72f,{.62f,0,1.44f},2.63f,1);
    tree(-4.04f,-.94f,6.84f,{-1.19f,0,1.04f},3.53f,2);
    tree(-7.31f,-.02f,4.76f,{1.f,0,.12f},3.39f,2);
    tree(-8.61f,-1.21f,5.96f,{-1.14f,0,.84f},3.52f,1);
    tree(6.7f,-5.09f,5.74f,{-.21f,0,.93f},3.24f,2);
    tree(-5.17f,-5.03f,5.81f,{-1.51f,0,.73f},3.6f,2);
    tree(-2.41f,-5.35f,5.97f,{-1.70f,0,.27f},3.24f,2);
    tree(-2.76f,.72f,4.30f,{1.14f,0,.51f},2.89f,2);
    tree(2.71f,-11.1f,6.2f,{-1.22f,0,.62f},3.42f,2);
    tree(-2.8f,-9.6f,3.84f,{-.36f,0,1.13f},2.53f,1);
    for(int i=0;i<44;++i){
       float x=randf(-21.3f,21.3f),z=randf(-22,.7f);
       if(fabsf(x)<9.15f&&z>-11.f)continue;
       float h=randf(3.58f,7.4f);
       tree(x,z,h,dir(randf(0,TAU))*h*.236f,randf(2.12f,3.68f),len(V{x,0,z+5.7f})<11.f?1:0);
    }
    // Mixed patches of beach morning glory, sedges and sun-bleached leaf litter.
    for(int i=0;i<250;++i){
        float x=randf(-20,20),z=randf(-21,.3f);
        if(fabsf(x)<2.13f&&z>-11)continue;
        V p=sandAt(x,z);
        if(!clear(p))seaGrape(p-Y*.045f,randf(.15f,.87f));
    }
    for(V p:{sandAt(-2.04f,-1.5f),sandAt(-2.19f,-1.72f),sandAt(-3.f,-2.61f),sandAt(-1.74f,-3.84f),sandAt(5.41f,-3.98f),sandAt(2.917f,-1.325f)})
        seaGrape(p-Y*.05f,randf(.36f,.81f));
    for(int i=0;i<184;++i){
       float x=randf(-21,21),z=randf(-22,.69f);
       V p=sandAt(x,z);
       if(clear(p) || (z>-8.f&&fabsf(x)<3.05f+.45f*cosf(1.3f*z)))continue;
       float h=randf(.13f,.61f);
       shrub(p-Y*.044f,h,13);
       for(int j=0;j<3;++j){
          float dx=x+randf(-.47f,.47f),dz=z+randf(-.47f,.47f);
          shrub(sandAt(dx,dz)-Y*.025f,h*randf(.13f,.39f),8,true);
       }
    }
    for(int i=0;i<58;++i){
       float x=randf(-10,10),z=randf(-12,.46f);
       if(clear(sandAt(x,z)))continue;
       V p=sandAt(x,z),axis=dir(randf(0,TAU)),s=cross(axis,Y);
       float length=randf(.34f,1.51f);
       V end=p+axis*length;
       end.y=baseY(end.x,end.z);
       cylinder(p,end,.023f,.008f,{.459f,.356f,.263f},Bark,6,true);
       for(int j=0;j<12;++j){
          float t=randf(.11f,.98f);
          V ray=(axis*randf(.12f,.29f)+s*(j%2?.17f:-.17f))*length;
          V root=mix(p,end,t);
          ray.y=baseY(root.x+ray.x,root.z+ray.z)-root.y;
          blade(root,ray,Y,axis,.044f,.017f,-.25f,{.69f,.475f,.189f},3,false);
       }
    }
    // A mature palm retains a drooping skirt of dead fronds. Each one
    // has a load-bearing rib, paired pinnae and split, dry tips.
    V crown=result.fernHigh;
    V toe=result.fernLow+V{.173f,.18f,-1.276f};
    V arch{.517f,.522f,-1.22f};
    result.fernLow=toe;
    result.fernMid=(toe+crown)*.5f+arch;
    for(int branch=-1;branch<=1;branch++){
        V origin=toe+V{branch*1.76f,branch?.693f:0.f,branch?.618f:0.f};
        V bend=arch+V{.686f*branch,.017f,branch?.417f:0.f};
        auto branchAt=[&](float t){
            return origin+(crown-origin)*t+bend*(4*t*(1-t));
        };
        for(int j=0;j<39;j++){
            float s=float(j)/39.f,e=float(j+1)/39.f;
            V p=branchAt(s),q=branchAt(e),f=norm(q-p);
            float r=.005f+.028f*s;
            cylinder(p,q,r,r+.0008f,{.417f,.266f,.122f},Bark,7);
            V twin=norm(cross(f,V{-.071f,.151f,1.f}));
            for(float sign:{-1.f,1.f}){
                if(randf()<.047f)continue;
                V tip=norm(twin*sign*randf(.47f,1.31f)-Y*randf(.711f,1.96f)-f*.43f+V{0,0,randf(-.51f,.11f)});
                float length=(.358f+.669f*sinf(3.42f*s))*randf(.77f,1.13f);
                V normal=norm(cross(f,tip));
                V side=norm(cross(normal,tip));
                V tint=mix({.377f,.178f,.071f},{.873f,.617f,.331f},randf(.29f,.92f));
                V start=mix(p,q,sign>0?.31f:.76f);
                blade(start,tip*length,Y,side,randf(.027f,.106f),randf(.013f,.037f),-.29f,tint,10);
                if(randf()<.37f)
                    blade(start,tip*(length*.96f)+side*.044f,Y,side,.056f,.008f,.416f,tint*.814f,7);
            }
        }
    }
    for(int i=0;i<43;i++){
        V p=sandAt(-2.87f+randf(-1.861f,.791f),-5.52f+randf(-1.16f,1.86f));
        if((p.x+.97f)*(p.x+.97f)+(p.z+6.01f)*(p.z+6.01f)<1.17f)continue;
        float h=randf(.24f,.47f);
        shrub(p-Y*.051f,h,14,true);
        if(i%3==0)seaGrape(p-Y*.029f,randf(.293f,.625f));
    }
 }
 // Masonry and decoration for the coastal sun court.
 const V buff{.737f,.65f,.533f},cream{.853f,.803f,.692f};
 const V blueGrey{.246f,.288f,.319f},brass{.84f,.598f,.267f},iron{.16f,.134f,.112f};

 void ring(V p,float r0,float r1,V col,int n=128,Material mat=Marble){
    if(r0==0){
       auto start=count();
       m.vertices.push_back({p,Y,{0,0},col,mat});
       for(int k=0;k<n;++k){
          V d=dir(TAU*k/n)*r1;
          m.vertices.push_back({p+d,Y,{d.x,d.z},col,mat});
          tri(start,start+1+(k+1)%n,start+1+k);
       }
       return;
    }
    for(int k=0;k<n;++k){
       V d=dir(TAU*k/n),e=dir(TAU*(k+1)/n);
       quad(p+d*r0,p+d*r1,p+e*r1,p+e*r0,Y,col,mat);
    }
 }
 void pavement(){
    // Individual limestone flags with small worn chamfers and recessed mortar.
    box({0,-.17f,0},{11,.159f,18},blueGrey*.6f,Stone);
    for(int z=-18;z<18;++z)for(int x=-11;x<11;++x){
       V p{float(x)+.5f,-.00015f,float(z)+.5f};
       V col=mix({.545f,.509f,.444f},{.718f,.672f,.592f},randf(.16f,.98f));
       float u=.495f;
       V a=p-X*u-Z*u,b=p-X*u+Z*u,c=p+X*u+Z*u,d=p+X*u-Z*u;
       if(fabsf(p.x)>6.0f||fabsf(p.z)>13.f)col=col*.77f;
       quad(a,b,c,d,Y,col,Stone);
       V pts[]={a,b,c,d,a};
       for(int j=0;j<4;++j){
          V e=pts[j],f=pts[j+1];
          V g=p+(f-p)*1.009f-Y*.006f,h=p+(e-p)*1.009f-Y*.006f;
          quad(e,f,g,h,norm(Y+e+f-p*2.f),col*.83f,Stone);
       }
    }
    for(float side:{-1.f,1.f})for(float k:{0.f,.39f}){
       float x=side*(5.72f+k),z=side*(12.67f+k);
       box({x,-.021f,0},{.072f,.022f,12.75f+k},blueGrey,Marble);
       box({0,-.021f,z},{5.72f+k,.022f,.072f},blueGrey,Marble);
       box({x,-.019f,0},{.011f,.021f,12.67f+k},brass,Metal);
       box({0,-.019f,z},{5.72f+k,.021f,.011f},brass,Metal);
    }
    V p{0,.001f,0};
    ring(p,3.54f,3.81f,blueGrey,144);
    ring(p,3.425f,3.497f,blueGrey,144);
    ring(p+Y*.0007f,3.584f,3.612f,brass,144,Metal);
    ring(p,1.52f,1.62f,blueGrey,96);
    ring(p,1.412f,1.44f,brass,96,Metal);
    for(int j=0;j<144;++j){
        V d=dir(TAU*j/144.f),s=cross(Y,d),q=p+d*3.71f+Y*.001f;
        float w=j%9==0?.069f:.024f;
        quad(q-d*w,q+s*w*.64f,q+d*w,q-s*w*.64f,Y,j%9==0?brass:cream,Marble);
    }
    for(int j=0;j<16;++j){
       V d=dir(TAU*j/16.f),s=cross(Y,d),q=p+d*.97f+Y*.002f;
       V tip=p+d*(j%2?1.88f:3.24f)+Y*.002f,a=q-s*.173f,b=q+s*.173f;
       V c=p+d*.163f+Y*.002f;
       auto triangle=[&](V v0,V v1,V v2,V col){
         auto i=count();for(V v:{v0,v1,v2})m.vertices.push_back({v,Y,{v.x,v.z},col,Marble});
         if(cross(v1-v0,v2-v0).y>0)tri(i,i+1,i+2);
         else tri(i,i+2,i+1);
       };
       triangle(a,c,q,blueGrey);triangle(q,c,b,brass);
       triangle(tip,a,q,blueGrey);triangle(tip,q,b,brass);
    }
    ring(p+Y*.003f,0,.195f,brass,48,Metal);
 }
 void column(V p,float h,float r){
    V stone=buff*randf(.915f,1.073f);
    auto tier=[&](float lo,float hi,float r0,float r1,V col){
       cylinder(p+Y*(lo*h),p+Y*(hi*h),r*r0,r*r1,col,Stone,16,true);
    };
    float k=1.38f*r;
    box(p+Y*(h*.034f),{k,h*.034f,k},stone*.91f,Stone);
    box(p+Y*(h*.074f),{k*1.04f,h*.009f,k*1.04f},cream,Stone);
    tier(.083f,.102f,1.43f,1.27f,stone);
    tier(.102f,.114f,1.21f,1.27f,cream);
    tier(.114f,.135f,1.26f,1.025f,stone);
    tier(.135f,.15f,1.03f,1.04f,cream);
    // Flute channels modulate the shaft's silhouette as well as its normals.
    int n=r>.24f?84:36;
    auto first=count();
    for(int j=0;j<4;++j)for(int i=0;i<n;++i){
        float t=j/3.f,az=TAU*i/n,rad=(1.f-.166f*t+.055f*sinf(t*PI));
        float amp=r>.24f?.041f:.027f;
        float grooves=n/6.f;
        V d=dir(az),s=cross(Y,d);
        V normal=norm(d+s*(grooves*amp*sinf(grooves*az))+Y*.026f);
        V position=p+d*(rad*r*(1+amp*cosf(grooves*az)))+Y*((.15f+.712f*t)*h);
        m.vertices.push_back({position,normal,{az*r,t*h},stone*(.91f+.10f*t+.05f*cosf(grooves*az)),Stone});
        auto a=first+j*n+i,b=first+j*n+(i+1)%n;
        if(j<3)span(a,a+n,b+n,b);
    }
    tier(.862f,.884f,.93f,1.04f,cream);
    tier(.884f,.913f,1.f,.99f,stone*.89f);
    tier(.913f,.955f,.92f,1.44f,stone);
    tier(.955f,.968f,1.47f,1.36f,cream);
    box(p+Y*(h*.984f),{k*1.09f,h*.016f,k*1.09f},cream,Stone);
 }
 void arch(V p,V right,V front,float inner,float outer,float width,float crown,int divisions){
    for(int j=0;j<divisions;++j){
       float t0=(j+.008f)/divisions,t1=(j+.992f)/divisions;
       float a=t0*PI,b=t1*PI;
       V d=right*cosf(a)+Y*sinf(a),e=right*cosf(b)+Y*sinf(b);
       bool key=j==divisions/2;
       V col=key?cream:buff*randf(.925f,1.088f);
       V q=p-front*(width*.5f);
       float r=inner*(key?.971f:1.f);
       float ro=outer*(key?1.032f:1.f);
       prism(q+d*r,q+d*ro,q+e*ro,q+e*r,front*(width*(key?1.17f:1)),col,Stone);
       // Rounded stone bead along the intrados.
       V lo=q+front*(width+.013f);
       prism(lo+d*(inner+.02f),lo+d*(inner+.078f),lo+e*(inner+.078f),lo+e*(inner+.02f),front*.04f,col*1.07f,Stone);
       V back=q+front*.105f;
       prism(back+d*outer,back+right*(d.x*right.x*outer+d.z*right.z*outer)+Y*crown,
             back+right*(e.x*right.x*outer+e.z*right.z*outer)+Y*crown,back+e*outer,front*(width-.21f),buff*.93f,Stone);
    }
 }
 void hanging(V top,V right,V front,float width,float height,V cloth){
    // Woven banner with hanging folds, gold hems and an inlaid star motif.
    V bar=top+Y*.008f;
    cylinder(bar-right*(.66f*width),bar+right*(.66f*width),.03f,.03f,iron,Metal,8,true);
    for(float side:{-1.f,1.f}){
       V tip=bar+right*(side*.66f*width);
       cobble(tip,{.064f,.064f,.064f},brass,Metal,8);
       cylinder(tip-front*.71f,tip,.027f,.027f,iron,Metal,6);
    }
    float phase=randf(0,TAU);
    auto clothAt=[&](float u,float v){
      float y=v*(height-.23f*width*fabsf(u));
      float ripple=.052f*sinf(u*11+phase+v*1.1f)+.011f*sinf(31*u+v*5)
          +.07f*sinf(7*v-.82f*u+phase)*v+.12f*sinf(PI*v);
      return top+right*(width*.5f*u+.047f*sinf(v*7+phase)*v)-Y*y+front*ripple;
    };
    auto patch=[&](float u0,float u1,float v0,float v1,V col,int nx,int ny,float layer){
       auto first=count();
       for(int j=0;j<=ny;++j)for(int i=0;i<=nx;++i){
          float u=u0+(u1-u0)*i/nx,v=v0+(v1-v0)*j/ny;
          V n=norm(cross(clothAt(u+.001f,v)-clothAt(u-.001f,v),clothAt(u,v+.001f)-clothAt(u,v-.001f)));
          if(dot(n,front)<0)n=-n;
          V p=clothAt(u,v)+front*layer;
          auto k=first+j*(nx+1)+i;
          m.vertices.push_back({p,n,{u,v},col,Cloth});
          if(i<nx&&j<ny){
             if(dot(cross(right,-Y),front)>0)span(k,k+1,k+nx+2,k+nx+1);
             else span(k,k+nx+1,k+nx+2,k+1);
          }
       }
    };
    auto clothBase=count();
    patch(-1,1,0,1,cloth,32,28,0);
    V gilt{.968f,.721f,.301f};
    patch(-.94f,-.85f,0,1,gilt,3,28,.014f);
    patch(.85f,.94f,0,1,gilt,3,28,.014f);
    patch(-1,1,.039f,.059f,gilt,32,2,.014f);
    patch(-1,1,.956f,.977f,gilt,32,2,.014f);
    // Tessellate the embroidered compass over the cloth's exact triangle planes.
    auto emblem=[&](float x,float y){
       float u=.5f*(x+1)*32.f,v=(.57f*height+y*.5f*width)/(height-.23f*width*fabsf(x))*28;
       uint32_t a=clothBase+uint32_t(v)*33+uint32_t(u);
       float fx=u-floorf(u),fy=v-floorf(v);
       auto &va=m.vertices[a],&vb=m.vertices[a+34],&vc=m.vertices[a+(fx>=fy?1:33)];
       float wa=1-std::max(fx,fy),wb=std::min(fx,fy),wc=fabsf(fx-fy);
       V p=va.pos*wa+vb.pos*wb+vc.pos*wc+front*.012f;
       V n=norm(va.normal*wa+vb.normal*wb+vc.normal*wc);
       m.vertices.push_back({p,n,{u,v},gilt,Cloth});
    };
    auto rim=[](int k){
       float a=k*TAU/16.f,r=k%2?.194f:(k%4?.454f:.648f);
       return V2{r*cosf(a),r*sinf(a)};
    };
    for(int k=0;k<16;++k){
       V2 a=rim(k),b=rim(k+1);
       constexpr int n=10;
       for(int i=0;i<=n;++i)for(int j=0;j<=i;++j){
          float sa=float(i-j)/n,sb=float(j)/n;
          auto cur=count();
          emblem(a.x*sa+b.x*sb,a.y*sa+b.y*sb);
          if(i==0||j==0)continue;
          bool flip=dot(cross(right,-Y),front)<0;
          auto connect=[&](uint32_t v0,uint32_t v1,uint32_t v2){
             if(flip)tri(v0,v2,v1);else tri(v0,v1,v2);
          };
          connect(cur-1-i,cur-1,cur);
          if(j<i)connect(cur-1-i,cur,cur-i);
       }
    }
 }
 void lantern(V origin,V front,float drop){
    V p=origin+front*.57f-Y*drop;
    V high=p+Y*drop;
    cylinder(origin,high,.031f,.031f,iron,Metal,6,true);
    cylinder(origin-Y*.21f,high-front*.14f,.017f,.017f,iron,Metal,6);
    cylinder(high,p+Y*.285f,.013f,.013f,iron,Metal,6);
    cylinder(p+Y*.17f,p+Y*.294f,.197f,.035f,brass,Metal,8,true);
    cylinder(p-Y*.17f,p+Y*.17f,.119f,.15f,{1.f,.61f,.189f},Glow,8,true);
    cylinder(p-Y*.29f,p-Y*.17f,.035f,.156f,brass,Metal,8,true);
    for(int i=0;i<8;++i){
       V d=dir(TAU*i/8.f);
       cylinder(p+d*.122f-Y*.179f,p+d*.155f+Y*.179f,.013f,.013f,iron,Metal,5);
    }
 }
 void ivy(V a,V right,V front,float length){
    for(int j=0;j<11;++j){
       float reach=length*randf(.34f,1.32f),offset=randf(-.66f,.66f);
       int n=std::max(3,int(reach*10));
       V prev=a+right*offset;
       for(int k=0;k<n;++k){
          float u=(k+1.f)/n;
          V p=a+right*(offset+.095f*sinf(u*8+3*j))+front*randf(.05f,.15f)-Y*(u*reach);
          V leaf=mix({.1f,.19f,.048f},{.38f,.56f,.079f},randf());
          cylinder(prev,p,.011f,.009f,leaf*.6f,Bark,3);
          V ext=front*randf(.056f,.2f)-Y*randf(.087f,.21f)+right*randf(-.16f,.16f);
          blade(p,ext,Y,right,.047f,randf(.033f,.088f),-.17f,leaf,2,false);
          prev=p;
       }
    }
 }
 void planter(V p,float size){
    V pot=mix({.5f,.19f,.095f},{.80f,.397f,.24f},randf(.16f,.78f));
    auto lip=[&](float a,float b,float r,float s,V c){
       cylinder(p+Y*(size*a),p+Y*(size*b),size*r,size*s,c,Stone,16,true);
    };
    lip(0,.14f,.38f,.37f,pot*.65f);
    lip(.14f,.46f,.34f,.52f,pot);
    lip(.46f,.78f,.52f,.468f,pot);
    lip(.77f,.84f,.47f,.49f,cream);
    lip(.84f,1,.46f,.54f,pot);
    lip(1,1.034f,.5f,.5f,blueGrey*.38f);
    shrub(p+Y*size,1.13f*size,24);
    shrub(p+Y*size,1.52f*size,14);
 }
 void arcade(V middle,V right,V front,float pitch,int bays,bool flank){
    float len=pitch*bays;
    auto slab=[&](V p,float w,float h,float depth,V col,Material mat=Stone){
       box(p,{fabsf(right.x)*w*.5f+fabsf(front.x)*depth*.5f,h*.5f,
              fabsf(right.z)*w*.5f+fabsf(front.z)*depth*.5f},col,mat);
    };
    V start=middle-right*(.5f*len);
    float spring=3.54f,deck=6.38f;
    // Keep the perimeter open for rays at low solar elevations.
    for(int i=0;i<=bays;++i){
        V p=start+right*(pitch*i);
        if(flank || (i>0&&i<bays)){
           column(p,spring,.337f);
           column(p+Y*deck,2.54f,.233f);
           if(i%2==1)lantern(p+Y*3.13f,front,.71f);
           else if(i!=bays&&i>0){
              planter(p+front*.80f,.89f);
           }
           if(i!=0&&i!=bays){
              V q=p+Y*7.61f+front*.87f;
              V colour=(i%3==0)?V{.034f,.247f,.263f}:V{.654f,.077f,.058f};
              hanging(q,right,front,1.59f,randf(3.42f,4.52f),colour);
           }
        }
        if(i==bays)continue;
        V centre=p+right*(pitch*.5f);
        arch(centre+Y*spring,right,front,pitch*.409f,pitch*.501f,.93f,2.48f,19);
        for(float s:{-.25f,.25f}){
           arch(centre+right*(pitch*s)+Y*(deck+2.54f),right,front,pitch*.194f,pitch*.2505f,.62f,1.32f,11);
        }
        column(centre+Y*deck,2.54f,.176f);
        for(int k=1;k<16;++k){
            V b=p+right*(pitch*k/16)+front*.212f+Y*(deck+.05f);
            cylinder(b,b+Y*.23f,.071f,.098f,cream,Stone,7);
            cylinder(b+Y*.23f,b+Y*.49f,.096f,.056f,buff,Stone,7);
            cylinder(b+Y*.49f,b+Y*.71f,.056f,.083f,cream,Stone,7);
        }
        if(randf()<.71f)ivy(centre+front*.717f+Y*(deck+.13f)+right*randf(-1,1),right,front,randf(.74f,1.91f));
        if(randf()<.57f)planter(centre+front*.04f+right*(pitch*.28f)+Y*deck,.68f);
        if(flank){
           // The shadowed passage behind each bay includes a second row of arches.
           V back=centre-front*3.34f;
           arch(back+Y*spring,right,front,pitch*.391f,pitch*.501f,.62f,2.84f,13);
           column(back-right*(pitch*.5f),spring,.328f);
           slab(back+Y*.39f,pitch,.78f,.55f,buff);
           slab(back+Y*.79f,pitch,.084f,.65f,cream);
           slab(back+Y*8.15f,pitch,3.54f,.42f,buff);
           for(int w=0;w<2;++w){
              V q=back+Y*8.03f+front*.235f+right*(pitch*(w==0?-.25f:.25f));
              slab(q,1.24f,2.48f,.1f,blueGrey*.28f,Wood);
              for(int j=0;j<12;++j)slab(q+front*.073f+Y*(-1.13f+j*.19f),1.16f,.145f,.071f,blueGrey*.76f,Wood);
              slab(q-Y*1.25f,1.48f,.108f,.43f,cream);
           }
        }else{
           slab(centre+Y*.31f,pitch,.62f,.34f,buff);
           slab(centre+Y*.62f,pitch,.12f,.47f,cream);
           planter(centre+front*.46f,.79f);
        }
    }
    slab(middle+Y*6.075f,len+.34f,.145f,1.11f,cream);
    slab(middle+Y*6.156f,len+.38f,.083f,1.23f,blueGrey);
    slab(middle+Y*6.276f,len+1.18f,.201f,1.46f,cream);
    slab(middle+Y*6.45f,len,.136f,.69f,buff);
    slab(middle+Y*7.165f+front*.16f,len,.132f,.39f,cream);
    slab(middle+Y*10.31f,len+.48f,.147f,.97f,buff);
    slab(middle+Y*10.462f,len+.79f,.159f,1.18f,cream);
    slab(middle+Y*10.59f,len+.93f,.117f,1.28f,iron,Wood);
    if(flank){
       slab(middle-front*1.84f+Y*6.21f,len,.32f,3.48f,cream);
       slab(middle-front*1.95f+Y*10.35f,len,.29f,3.81f,iron,Wood);
    }
    // Terracotta barrel tiles and a dentil cornice around the open roof.
    for(int i=0;i<int(len/.211f);++i){
       V p=start+right*(i*.211f+.1055f);
       if(i%2==0)slab(p+Y*10.217f+front*.44f,.24f,.204f,.134f,cream);
       V lip=p+Y*10.704f+front*.668f;
       cylinder(lip,lip-front*1.78f+Y*.332f,.115f,.116f,
                mix({.446f,.169f,.087f},{.771f,.33f,.164f},randf()),Stone,7,true);
    }
 }
#include "atrium.inl"
#include "sanctuary.inl"
#include "interior.inl"
 void court(){
    pavement();
    arcade({7.2f,0,0},Z,-X,4.8f,6,true);
    arcade({-7.2f,0,0},Z,X,4.8f,6,true);
    arcade({0,0,14.4f},X,-Z,4.8f,3,false);
    arcade({0,0,-14.4f},X,Z,4.8f,3,false);
    // Foliage and distant hills beyond the arcades.
    for(float side:{-1.f,1.f}){
       for(int j=0;j<5;++j){
          V p{side*randf(12,17),-.46f,randf(-17,17)};
          palm(p,dir(randf(0,TAU)),randf(4.44f,7.36f),randf(2.4f,3.61f),0);
       }
       palm({side*4.9f,-.58f,18.55f},V{-side*.77f,0,0},5.62f,3.19f,1);
       palm({side*6.8f,-.58f,-19.11f},V{side*.47f,0,0},4.75f,3.14f,0);
       for(int i=0;i<38;++i){
           shrub({side*randf(11.f,14.5f),-.26f,randf(-15,15)},randf(1.05f,2.67f),12);
           shrub({randf(-12,12),-.26f,side*randf(17.f,21.f)},randf(1.33f,2.29f),11);
       }
    }
    box({0,-1.23f,0},{120,1,120},{.267f,.296f,.132f},Island);
    headland(56,34,32,28,12,56,143);
    headland(-74,43,38,27,17,68,124);
    headland(-36,-58,30,29,25,66,100);
    headland(26,-63,21,28,15,71,122);
    headland(6,89,55,34,12,80,164);
 }
};
} // anonymous namespace

Mesh pinMesh(){
    Garden scene;scene.testRail();
    return std::move(scene.m);
}
Mesh fabricMesh(int width,int height){
    Garden scene;
    scene.curtain(-1.f,-2.163f,3.449f,{.485f,.113f,.124f},.53f,width,height);
    scene.m.deformable=true;
    return std::move(scene.m);
}
Mesh summitRoom(){
    Garden scene;scene.sanctuary();
    return std::move(scene.m);
}
Mesh residence(){
    Garden scene;
    scene.kitchen();scene.library();
    return std::move(scene.m);
}
Mesh readPack(const std::string& path){
    std::ifstream input(path,std::ios::binary);
    if(!input)throw std::runtime_error("Missing mesh "+path);
    uint32_t hdr[3]{};
    input.read((char*)hdr,sizeof(hdr));
    if(hdr[0]!=0x53504e5a||hdr[1]>9000000||hdr[2]>36000000||!hdr[1]||!hdr[2])
        throw std::runtime_error("Invalid geometry "+path);
    Mesh mesh;
    mesh.vertices.resize(hdr[1]);mesh.indices.resize(hdr[2]);
    input.read((char*)mesh.vertices.data(),hdr[1]*sizeof(Vertex));
    input.read((char*)mesh.indices.data(),hdr[2]*4);
    if(!input)throw std::runtime_error("Incomplete geometry "+path);
    for(auto k:mesh.indices)if(k>=hdr[1])throw std::runtime_error("Geometry index out of bounds");
    return mesh;
}
Mesh stoneScan(int i){
    auto mesh=readPack("palace/rock"+std::to_string(i)+".mesh");
    V half{};
    for(auto& v:mesh.vertices){
        half.x=std::max(half.x,std::abs(v.pos.x));half.y=std::max(half.y,std::abs(v.pos.y));half.z=std::max(half.z,std::abs(v.pos.z));
    }
    V factor=V{.160f/half.x,.107f/half.y,.136f/half.z};
    if(i==1)factor.y=.052f/half.y;
    if(i==4||i==7)factor.y=.081f/half.y;
    if(i==6)factor.x=.112f/half.x;
    for(auto& v:mesh.vertices){
        v.pos=mul(v.pos,factor);
        v.normal=norm(V{v.normal.x/factor.x,v.normal.y/factor.y,v.normal.z/factor.z});
        v.color=norm(mul(v.color,factor));
    }
    return mesh;
}

Scenery islandGrove(int site){
    Garden scene;scene.m.vertices.reserve(460000);scene.m.indices.reserve(1200000);
    scene.stretch(site);return std::move(scene.result);
}

Scenery landscape(bool hall,bool bare,bool cove) {
   Garden scene;
   scene.m.vertices.reserve(hall?460000:1120000);
   scene.m.indices.reserve(hall?1250000:3600000);
   if(hall){
       scene.m=readPack("palace/palace.mesh");
       scene.gallery();
       for(auto& v:scene.m.vertices)v.pos=v.pos*palaceScale;
   }else scene.beach(bare,cove);
   return std::move(scene.result);
}
} // namespace shoal
