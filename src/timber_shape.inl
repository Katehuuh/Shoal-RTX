// The root leans seaward. The upper stem gradually straightens again.
V trunk(float f){
    float y=height*f,u=std::max(0.f,f);
    return {.06834f*y+.371f*u*u,y,.41709f*y-.454f*u*u};
}
V slopeAt(float f){
    float u=std::max(0.f,f);
    return norm({.06834f*height+.742f*u,height,.41709f*height-.908f*u});
}
V radial(float f,float a){
    V t=slopeAt(f),i=norm(cross(t,{0,0,1})),k=cross(i,t);
    return i*cosf(a)+k*sinf(a);
}
constexpr float cutFraction=.032f+.968f*10/35;
struct Blow {
    // Radial bearing, remaining chord, half width, opening, skew.
    float phi,chord,span,gap,rake;
};
constexpr Blow bites[]={
    {4.236f,.715f,.392f,.049f,.12f},
    {3.472f,.65f,.494f,.057f,-.04f},
    {3.037f,.445f,.516f,.062f,.077f},
    {2.125f,.484f,.555f,.062f,.134f},
    {1.627f,.247f,.705f,.068f,-.053f},
    {4.902f,.468f,.634f,.067f,.077f},
    {4.494f,.317f,.589f,.061f,-.136f},
    {4.249f,.101f,.778f,.079f,.037f},
    {3.731f,-.707f,.939f,.066f,-.196f}
};
constexpr Blow kerfs[]={
    {4.331f,.576f,.537f,.049f,-.161f},
    {4.773f,.19f,.817f,.077f,.129f},
    {5.573f,.015f,.859f,.108f,.207f},
    {6.176f,.121f,.918f,.083f,-.182f},
    {5.647f,-.742f,.994f,.102f,-.216f}
};
float stemRadius(float f){
    float u=sat(f),a=1.f-.31f*u+.133f*powf(u,14.f);
    float base=sat((-f*height-.22f)/(cut-.21f));
    return r*(a+.594f*base*base);
}
float furrow(float a,float f){
    return 1.f+.0121f*sinf(9*a+3.6f*f)+.0081f*cosf(13*a-1.88f*f)+.0063f*sinf(29*a+5.73f*f);
}
float scarAngle(float a,float f){
    return .0046f*sinf(a*2+f*7)+.0023f*sinf(a*6-18*f)+.00094f*sinf(a*19+f*36);
}
