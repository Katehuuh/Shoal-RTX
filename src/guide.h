#pragma once
#include "shared.h"
#include <iterator>

namespace shoal {
inline constexpr int cueFrames[]={0,1230,2367,3459,4141,4489,5390,6384,7344,8652,10236,10542,11071,11795,12157,13131,15559,17125};
inline constexpr const wchar_t* cueLabels[]={L"Sun shafts",L"Mirrors",L"Incandescence",L"Canopy",L"Sunlit interiors",
        L"Morning mist",L"Rolling rings",L"Suspended bowl",L"Threading the peg",L"Interlocking shapes",
        L"Woven cloth",L"Fracturing glass",L"Soft bodies",L"Elastic loops",L"Coloured glass",L"Pail and marbles",L"Tower",L"Roof avalanche"};
static_assert(std::size(cueFrames)==std::size(cueLabels));
constexpr int cueCount=int(std::size(cueFrames));
inline int currentCue(int tick){
    int cue=0;
    for(int k=1;k<cueCount&&cueFrames[k]*2<=tick;++k)cue=k;
    return cue;
}
// Both the guide and the running HUD use this same list. A second bank
// makes the showcase materials available to a free camera.
inline constexpr const wchar_t* basicTools[]={
    L"Skipping stone",L"Steel ball",L"Oak block",L"Ring",L"Ragdoll",
    L"Glass sphere",L"Fragile glass",L"Jelly",L"Elastic prism"
};
struct Specimen {const wchar_t* name;Prop kind;float power,size,range;bool elastic;};
inline constexpr Specimen materials[]={
    {L"Mirror cube",Prop::ChromeBox,5.94f,.458163f,.923f,false},
    {L"Chrome sphere",Prop::SilverBall,5.94f,.746f,.766f,false},
    {L"Hot sphere",Prop::Coal,5.77f,.8097f,.733f,false},
    {L"Enamel ring",Prop::VarnishRing,5.77f,.421f,.774f,false},
    {L"Painted head",Prop::PaintedHead,5.77f,.572f,.757f,false},
    {L"Glass ring",Prop::GlassRing,6.17f,.471f,.818f,false},
    {L"Elastic ring",Prop::GlassRing,3.77f,.812f,1.32f,true},
    {L"Elastic head",Prop::GlassHead,3.46f,.741f,.948f,true},
    {L"Liquid lens",Prop::LiquidBall,4.74f,1.f,.727f,true}
};
static_assert(std::size(basicTools)==TypeCount&&std::size(materials)==TypeCount);
inline const wchar_t* toolName(int i){
    return i<TypeCount?basicTools[i]:materials[i-TypeCount].name;
}
}

