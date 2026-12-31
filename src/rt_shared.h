#pragma once
// Shared CPU / PTX data. The vertex view is binary compatible with shoal::Vertex.
struct RayVertex {
    float3 pos;
    float3 normal;
    float u,v;
    float3 color;
    unsigned mat;
};
struct RayMaterial {
    unsigned long long colorMap,normalMap,roughMap;
    float3 color;
    float rough,metal;
    float pixelWidth;
};
struct RayTransform {
    float4 x,y,z;
};
struct RayObject {
    const RayVertex* vertices;
    const unsigned* indices;
    float3 tint;
    float param;
    RayTransform world,prev;
    const RayVertex* previousShape;
};
struct RayCamera {
    float3 eye,forward,right,up;
};
constexpr int ReservoirPitch=104;
constexpr unsigned FocusPitch=512;
constexpr unsigned CanopySize=1792;
struct BurningWood {float4 a,b,state;};
struct RayParams {
    OptixTraversableHandle scene;
    const RayObject* objects;
    float4* pixels;
    float3 eye,forward,right,up,sun,solarGain,skyGain;
    float day;
    float hall;
    float time;
    const RayMaterial* materials;
    RayCamera prev;
    unsigned frame,stage;
    float2 jitter;
    float4 *direct,*indirect,*filtered,*normals,*guide,*motion,*history,*resolved;
    unsigned historyOK,quality;
    float shutter,interval;
    float4* progressive;
    unsigned accumulated;
    float sunRadius;
    float dust;
    const float4* coast;
    const float4* coastalFlow;
    RayVertex *terrain,*water,*plants;
    const RayVertex* restPlants;
    unsigned terrainCount,plantCount;
    float3 fire;
    float burning;
    unsigned underwater;
    float seaClock;
    unsigned wakeCount;
    float4 wakes[12];
    float4 hotA,hotB,bounce,scorch;
    float3 heatBend;
    float swell,tide,surge,waterline;
    float4 stoneWash;
    float4 digPatch;
    float* solar;
    float4* focus;
    float4 focusRegion;
    const float4 *grains,*pastGrains;
    unsigned granular,oldGrains,liquidFrom;
    float spot;
    const float4* lamps;
    unsigned lampCount,thermal;
    float charAmount;
    float *density,*canopy;
    unsigned long long densityMap;
    float *grainRadii;
    float *nearMask;
    float2 canopyCenter;
    unsigned forestMode;
    unsigned strand;
    const BurningWood* firewood;
    unsigned fuelCount;
};
static_assert(sizeof(RayVertex)==48 && sizeof(RayObject)==144);
