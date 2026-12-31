#pragma once
#include <cmath>

namespace strand {
#if defined(__CUDACC__)
#define STRAND_INLINE static __forceinline__ __device__
#else
#define STRAND_INLINE inline
#endif
// Beach transects. A shallow reef continues off the leeward side and
// the sandy ridge rolls over to a second shore instead of rising forever.
STRAND_INLINE float grade(int site){
    return site==5?.0795f:site==6?.0558f:site==2?.111f:site==7?.185f:.136f;
}
STRAND_INLINE float bank(float x,float z,int site){
    if(site==11){
        // Quadratic surface through the survey points around the leaning
        // palm. Beyond the surveyed square it keeps falling to the sea.
        float a=fminf(15.f,fmaxf(-6.f,x)),b=fminf(9.f,fmaxf(-9.f,z));
        float y=1.534f-.12176f*a-.12166f*b+.00238f*a*a+.00514f*a*b-.00192f*b*b;
        y-=.13f*fmaxf(0.f,z-9.f)+.11f*fmaxf(0.f,x-15.f);
        y+=.031f*sinf(.83f*x+.47f*z)+.023f*sinf(1.31f*z-.62f*x);
        float rim=fminf((z+36.f)*.17f,(46.f-fabsf(x))*.13f);
        return fmaxf(-8.f,fminf(fminf(y,3.1f),rim));
    }
    if(site==12){
        // An even, shallow foreshore. The trunk lies across the waterline.
        float back=fmaxf(0.f,-2.f-z);
        float y=(2.1f-z)*.0713f+.047f*back-.0031f*fmaxf(0.f,z-6.f)*(z-6.f);
        y+=.013f*sinf(.57f*x+.81f*z)+.009f*sinf(1.27f*x-.44f*z);
        return fmaxf(-8.f,fminf(y,(z+39.f)*.16f));
    }
    if(site==13){
        // Level ground under the grove with the sea beyond it.
        float out=x*.62f+z*.78f;
        float y=1.42f+.043f*sinf(.41f*x-.33f*z)+.027f*sinf(.77f*z+.29f*x);
        y-=.097f*fmaxf(0.f,out-13.f);
        return fmaxf(-8.f,fminf(y,(47.f-fabsf(x))*.15f));
    }
    if(site==10){
        // A gentle slope across the fire site. The camera, split log
        // and collision patch below the tinder share this tangent plane.
        float lateral=fminf(4.f,fmaxf(-4.f,x));
        float drop=fminf(1.f,fmaxf(0.f,(z-2.7f)*.146f));
        // The foreshore flattens toward the boulders at the waterline.
        float shelf=fmaxf(0.f,z-.8f);
        float plane=1.56f-.1644f*(z+1.2f)-.0775f*lateral*(1.f-drop*drop*(3-2*drop))+.0535f*shelf*shelf/(shelf+1.6f);
        float radius=x*x+(z+1.2f)*(z+1.2f);
        float blend=fminf(1.f,fmaxf(0.f,(radius-3.06f)*.041f));
        float rise=.062f*sinf(.61f*x+.86f*z)+.039f*sinf(1.371f*x-.733f*z);
        plane+=rise*blend;
        float back=fminf((z+34.f)*.195f,(48.f-fabsf(x))*.14f);
        return fmaxf(-8.f,fminf(plane,back));
    }
    if(site==9){
        // Low shell bar and an oval scour pool behind it. The pocket
        // traps part of the retreating sheet and drains at its east end.
        float bar=fmaxf(0.f,1.f-(z-7.03f)*(z-7.03f)*.749f);
        float pool=fmaxf(0.f,1.f-(x+.647f)*(x+.647f)*.056f-(z-5.126f)*(z-5.126f)*.263f);
        float along=fminf(1.f,fmaxf(0.f,(4.17f-x)*.191f));
        float drop=fmaxf(0.f,z-6.86f);
        float terrace=-.0313f-.0541f*(z-2.811f)+.048f*along-.058f*drop;
        float ripples=.006f*sinf(.671f*x+1.051f*z)+.011f*cosf(.734f*z-.267f*x);
        float channel=fminf(1.f,fmaxf(0.f,(x-3.431f)*.561f));
        float step=.127f*bar*bar*along-.217f*pool*pool-.098f*channel*channel;
        return fmaxf(-8.f,fminf(terrace+step+ripples,(z+27.f)*.124f));
    }
    if(site==8){
        // A broad dry terrace where the crown can land above the water.
        float y=1.287f-.0548f*(z+2.14f)-.0162f*(x-5.9f);
        y+=.076f*sinf(.347f*x+.255f*z)+.039f*sinf(.569f*z-.154f*x);
        y-=.0825f*fmaxf(0.f,z-4.1f);
        return fmaxf(-8.f,fminf(y,(z+31.f)*.187f));
    }
    float slope=grade(site);
    float h=(2.f-z)*slope;
    if(site==7){
        float head=fminf(1.f,fmaxf(0.f,(x-1.f)*.0862f));
        float shelf=h*(1.f-.496f*head*head*(3-2*head));
        h=fminf(shelf,1.81f-head*.873f+.046f*sinf(.866f*x-.37f*z));
    }
    float back=site==1?38.f:site==5?35.f:27.f;
    if(site==1){
        float depth=fminf(1.f,fmaxf(0.f,(z+2.f)*.47f));
        float shelf=.986f+.214f*sinf(.729f*x+.217f*z);
        float offset=fminf(1.f,fmaxf(0.f,(x-4.188f)*.34f));
        float waterline=2.19f+offset*1.387f-.316f*sinf(.517f*x+1.147f);
        float bar=(waterline-z)*.126f*shelf;
        h+=(bar-h)*(depth*depth*(3.f-2.f*depth));
    }
    float ridge=(z+back)*.158f;
    float side=(47.f-fabsf(x))*.131f;
    h=fminf(h,fminf(ridge,side));
    // Short, wind-worked undulations let the shallow sheet of water
    // seep into depressions and drain beneath the next incoming ripple.
    float soft=fminf(1.f,fmaxf(0.f,h*2.7f));
    float low=sinf(x*.492f+z*.184f)*.052f+sinf(z*.77f-x*.574f)*.032f;
    float mid=.012f*sinf(x*3.25f+z*2.35f)+.011f*cosf(z*4.2f+.5f*x);
    float swell=low*(1.15f-.48f*soft)+mid;
    return fmaxf(-8.f,h+swell);
}
#undef STRAND_INLINE
}
