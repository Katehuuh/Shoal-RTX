#pragma once
#include "shared.h"
#include "guide.h"
#include <Windows.h>
#include <string>
#include <cstdio>
namespace shoal {
struct Particle { V p; float size; Q color; };
struct ThermalSegment {Q a,b,state;};
struct View {
 V eye={0,2,-5},forward={0,0,1},sunDir={-.38f,.26f,.89f},fire{5,1.3f,-3};
 float day=.68f,exposure=.84f,time=0,simTime=0,burning=1,fov=62;
 bool hall=false,underwater=false,forest=false,suite=false;
 unsigned forestMode=0;
 unsigned strand=0,windSlot=2;
 unsigned quality=1; float sunRadius=.006f,dust=.62f;
 bool frozen=false,motionBlur=true;
 Q wakes[12]{};
 // Endpoints and width / intensity of a burning log in world space.
 Q hotA{},hotB{},bounce{},scorch{};
 ThermalSegment fuel[4]{};unsigned fuelCount=0;
 V heatBend{};
 V solarGain{1,1,1},skyGain{1,1,1};
 float swell=1,tide=0,surge=-100,waterline=40;
 Q stoneWash{};
 Q digPatch{};
 const void* coastalFlow=nullptr;
 float spot=0; unsigned liquidFrom=0xffffffffu;
 float charAmount=0,heat=0,fade=1,bloom=1,lensWet=0;
 const std::vector<Vertex>* fabric=nullptr;
 int fabricSlot=-1;
 unsigned fabricVersion=0;
};
struct Overlay {
 bool shown=true,help=false,paused=false,slow=false,muted=false,fly=false,hold=false,started=false;
 int object=0,bodies=0,fps=0;
 int awake=0,skips=0,marbles=0,tower=0,rings=0,breaks=0;
 bool stats=false,stress=false,catalog=false;
 int choice=0;
 float stepMS=0;
 float power=28,metric=0;
 int replay=0,frame=0,totalFrames=0,photoStep=0;
 bool inputFrame=false;
 int goal=-1,origin=0;
 std::wstring note,scenario,digits;
};
struct Render {
 virtual void resize(int w,int h)=0;
 virtual void load(const std::vector<Mesh>& meshes,int gallerySlot)=0;
 virtual void grainReset()=0;
 virtual void grainStep(const void* terrain,bool pour,V source,int mode=0,unsigned waterFrom=0xffffffffu,int steps=2,const StoneCatchment* rock=nullptr,V direction={})=0;
 virtual int grainCount()const=0;
#ifdef SHOAL_QA
 virtual std::vector<Q> sampleGrainCenters()=0;
#endif
 virtual std::string rayState()const=0;
 virtual void toggleTracing()=0;
 virtual void render(const View&,const Overlay&,const std::vector<Draw>& draws,const std::vector<Particle>& particles,const void* surface)=0;
 virtual void save(const wchar_t* file)=0;
 virtual void raw(FILE* file)=0;
 virtual void drain()=0;
 virtual void present(bool vsync)=0;
 virtual ~Render()=default;
};
Render* createRenderer(HWND hwnd, int w,int h);
}
