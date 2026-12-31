// A grass-covered sanctuary on the summit. The gaps are open geometry,
// so the low sun throws real shafts between the pilasters and through the
// interior vegetation. The same walls enter the collision mesh on takeover.
void sanctuary(){
    seed=0xa11b9a2c;
    V old{.398f,.34f,.23f},olive{.318f,.351f,.128f},ochre{.632f,.493f,.26f};
    auto slab=[&](V at,V span,V shade){
        box(at,span,shade,Stone);
        if(span.x>.5f&&span.z>.6f&&span.y>.094f)
            box(at+Y*(span.y+.018f),{span.x+.058f,.031f,span.z+.035f},shade*.84f,Stone);
    };
    for(int k=0;k<4;k++){
        float r=.267f*(3-k);
        slab({0,-1.194f+.307f*k,0},{5.883f+r,.157f,5.4f+r},old*randf(.67f,.92f));
    }
    for(int z=-6;z<=6;z++)for(int x=-5;x<=5;x++){
        V col=mix({.256f,.235f,.163f},old,randf(.07f,.64f));
        box({x*.942f,-.062f+randf(-.009f,.023f),z*.719f},{.469f,.067f,.357f},col,Stone);
    }
    auto pier=[&](float x,float z,float wide){
        V p{x,0,z};
        for(int j=0;j<8;j++){
            float r=wide*(1.f+.29f*(j==0||j==7)+randf(-.03f,.035f));
            V shade=mix({.36f,.25f,.148f},{.459f,.397f,.256f},randf());
            slab(p+Y*(j*.407f+.203f),{r,.2045f,r*.93f},shade);
            if(j==6||j==0)box(p+Y*(j*.407f+.38f),{r+.072f,.059f,r*1.08f},shade*.891f,Stone);
            for(int i=0;i<8;i++){
                V a=dir(randf(0,TAU));
                V spot=p+a*(r*.94f)+Y*(j*.407f+randf(.07f,.33f));
                if(j>2&&randf()>.43f)continue;
                cobble(spot,{.077f,.094f,.095f},olive*randf(.51f,.89f),Stone,5,.11f);
            }
        }
        for(int k=0;k<3;k++){
            V a=p+dir(randf(0,TAU))*.495f;
            shrub(a,.38f,8,true);
        }
    };
    for(float side:{-1.f,1.f}){
        for(int i=-2;i<=2;++i)pier(i*2.087f,side*3.527f,i==0?.532f:.443f);
        for(int i=-1;i<=1;i++)pier(side*4.174f,i*1.77f,.457f);
        for(int i=-3;i<=3;i++)
            box({i*1.417f,2.966f,side*3.526f},{.706f,.351f,.467f},old*randf(.76f,1.08f),Stone);
        box({side*4.164f,2.964f,0},{.492f,.369f,3.966f},old,Stone);
        for(int r=0;r<7;r++){
            float y=.214f+r*.418f;
            box({side*4.178f,y,-.747f},{.427f,.215f,2.411f},old*randf(.77f,1.f),Stone);
            box({side*3.737f,y,3.516f},{.812f,.217f,.411f},old*randf(.79f,1.03f),Stone);
        }
    }
    box({0,1.556f,-3.652f},{4.266f,1.651f,.397f},old,Stone);
    for(int j=0;j<4;j++){
        float k=.104f*std::cos(.5f*j*PI);
        slab({0,3.346f+j*.225f,0},{5.023f+k,.112f,4.369f+k},old*randf(.73f,1.05f));
    }
    // Individual arching blades, including split tips and seed panicles.
    for(int clump=0;clump<684;clump++){
        float x=randf(-5.4f,5.4f),z=randf(-4.99f,5.27f);
        bool roof=clump%4==0;
        if(!roof&&fabsf(x-.61f)<.71f&&fabsf(z+2.6f)<.91f)continue;
        float h=randf(.105f,.591f)*(.96f+.38f*sinf(x*3.1f+.5f*z));
        V p{x,roof?4.18f:.027f,z};
        V col=mix(olive,ochre,randf(.16f,.98f));
        if(roof){p.x*=.933f;p.z*=.816f;col=olive*1.43f;}
        if(!roof&&randf()<.23f)
            cobble(p-Y*.014f,{.232f,.126f,.164f},old*randf(.43f,1.017f),Rock,11,.17f);
        for(int i=0;i<24;i++){
            float a=randf(0,TAU);
            V q=dir(a);
            float s=h*randf(.67f,1.18f);
            V root=p+q*randf(.032f,.13f)-Y*.051f;
            float tall=randf(.113f,1.08f);
            V ext=(q*(1.053f-.51f*tall)+Y*tall)*s;
            V side=norm(cross(q,Y)+Y*randf(-.45f,.45f));
            float arch=randf(.028f,.616f)*s;
            blade(root,ext,Y,side,arch,randf(.0028f,.0118f),-.19f,col*randf(.642f,1.3f),6,false);
            if(i%11==0){
                V tip=norm(ext-Y*arch*3.1f);
                cylinder(root+ext,root+ext+tip*.089f,.0057f,.002f,{.616f,.474f,.228f},Leaf,4);
            }
        }
    }
    // Hanging vines on the lintels and growth on the terraces.
    for(int i=0;i<81;i++){
        V p{randf(-4.96f,4.96f),4.211f,(i%2?1.f:-1.f)*4.39f};
        int count=int(randf(5,31));
        float w=randf(0,TAU);
        for(int j=0;j<count;j++){
            V next=p+V{.028f*sinf(j*1.1f+w),-.079f,.037f*cosf(.761f*j+w)};
            cylinder(p,next,.0073f,.0061f,olive*.781f,Bark,4);
            V r=dir(w+j*2.4f);
            blade(next,r*.097f-Y*randf(.046f,.16f),Y,cross(r,Y),.042f,.051f,-.263f,olive*randf(.647f,1.266f),4);
            p=next;
        }
    }
    // Fern mats, ivy stems and tufts growing out of mortar joints.
    for(V out:{X,-X,Z,-Z}){
        V side=cross(Y,out);
        float extent=out.x==0?4.439f:5.043f;
        float half=out.x==0?5.01f:4.34f;
        for(int i=0;i<196;i++){
            float s=randf(-half,half);
            V root=out*(extent+randf(-.081f,.097f))+side*s+Y*4.211f;
            V green=mix({.141f,.202f,.076f},{.409f,.481f,.119f},randf(.16f,.92f));
            int length=int(randf(2,26)*(.76f+.43f*sinf(s*.73f+.6f)));
            if(i%4==0)length+=19;
            if(out.z>0&&fabsf(s)<2.78f)length=std::min(length,5);
            V p=root;
            for(int j=0;j<length;j++){
                V next=p-Y*randf(.062f,.136f)+side*randf(-.076f,.068f)+out*randf(-.021f,.029f);
                cylinder(p,next,.013f,.009f,green*.78f,Bark,4);
                V vein=side*(j%2?1.f:-1.f)*randf(.081f,.193f)-Y*randf(.07f,.171f)+out*randf(.044f,.137f);
                blade(p,vein,out,norm(cross(vein,out)),.066f,randf(.033f,.093f),-.26f,green*randf(.61f,1.116f),4);
                p=next;
            }
            if(i%3==0)shrub(root-out*.186f,randf(.27f,.682f),13,true);
            for(int step=0;step<4;step++){
                V spot=out*(extent+.89f+.264f*step)+side*(s*1.17f)-Y*(.089f+.31f*step);
                if(step==0||randf()<.47f)shrub(spot,randf(.15f,.577f),10,true);
            }
        }
    }
}
