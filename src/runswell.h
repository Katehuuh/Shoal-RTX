#pragma once
#include <cmath>

#ifdef __CUDACC__
#define SHOAL_WAVE __device__ __forceinline__
#else
#define SHOAL_WAVE inline
#endif
namespace shoal_wave {
SHOAL_WAVE float ramp(float a,float b,float t){
    float u=fminf(1.f,fmaxf(0.f,(t-a)/(b-a)));
    return u*u*(3.f-2.f*u);
}
// A train of shallow breakers reaches the swash zone at an angle.
// The waves carry their velocity and height through the same finite
// volume boundary that drives wetting, drag and the stone impacts.
SHOAL_WAVE float crest(float u,float radius){
    float p=u/radius;
    // A compact approximation to the shallow-water solitary profile.
    float s=fmaxf(0.f,1.f-.193f*p*p);
    return s*s*s*s;
}
SHOAL_WAVE float trainWave(float x,float z,float t,float background,float angle,float drag,
        float a,float ha,float b,float hb,float c,float hc,float d,float hd,float width,float rise){
    float p=t+(z-8.f)*.344f+angle*(x-5.3f)+.047f*sinf(.562f*x+.168f*t);
    float h=ha*crest(p-a,.63f*width)+hb*crest(p-b,.541f*width);
    h+=hc*crest(p-c,.616f*width)+hd*crest(p-d,.51f*width);
    h-=rise*(crest(p-(b+c)*.5f,.72f*width)+.56f*crest(p-(c+d)*.5f,.63f*width));
    return h+background*drag;
}
// The long component arrives in sets. Both the boundary flux solver and
// the offshore ray surface use this same wave train, in metres and seconds.
SHOAL_WAVE float train(float z,float x,float t,float state,float ordinary,int site=0){
    if(site==9&&z<24.f&&t<18.f){
        float packet=trainWave(x,z,t,ordinary,.294f,.2307f,
            .31535f,.38774f,3.87371f,.30762f,7.01252f,.23819f,10.2238f,.07629f,.94965f,.18687f);
        float extent=(1.f-ramp(11.5f,22.7f,z))*(1.f-ramp(5.1f,9.3f,t));
        return ordinary+(packet-ordinary)*extent;
    }
    if(site==1&&z<24.f&&t<20.f){
        float packet=trainWave(x,z,t,ordinary,-.0076f,.5468f,
             2.891f,.428f,5.572f,.0481f,7.875f,.156f,9.628f,.328f,.547f,.0548f);
        float extent=(1.f-ramp(11.5f,22.7f,z))*(1.f-ramp(14.03f,19.f,t));
        return ordinary+(packet-ordinary)*extent;
    }
    if(site==12){
        // The front runs up in uneven tongues along the shore.
        float skew=.61f*sinf(.93f*x+.31f*t)+.39f*sinf(1.87f*x-.47f*t+.8f);
        ordinary=ordinary*(1.f+.37f*skew)+.021f*skew;
    }
    if(state<=.5f||state>=.75f||z>24.f)return ordinary;
    float first=.246f*(1.f-ramp(5.f,12.f,t));
    float low=ramp(108.f,121.f,t)*(1.f-ramp(277.f,302.f,t));
    float later=ramp(306.f,316.f,t)*(1.f-ramp(347.f,360.f,t));
    float returning=ramp(545.f,553.f,t);
    float weight=(first+low+.72f*later+.582f*returning)*(1-ramp(12.f,23.f,z));
    if(weight<=.00001f)return ordinary;
    float p=.928627f*(t-125.86f)+.349f*(z-9.f)-.0527f*x+.126f*sinf(.319f*x+.26f*t);
    float amplitude=.837f+.179f*cosf(.176f*t+.061f*x);
    float fundamental=cosf(p);
    float h=(.181f*fundamental+.047f*(2.f*fundamental*fundamental-1.f))*amplitude;
    return ordinary*(1-.663f*weight)+h*weight;
}
}
#undef SHOAL_WAVE
