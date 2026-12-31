// Window wall, kitchen joinery and island. Measurements are in metres.
// The outside garden and the cupboard recesses remain real geometry so
// reflected camera views and the moving shadows agree.
void kitchen(){
    const V chalk{.876f,.841f,.784f},ivory{.898f,.881f,.865f},oak{.678f,.491f,.338f};
    const V steel{.628f,.619f,.60f},coal{.103f,.085f,.078f},ink{.026f,.024f,.024f};
    constexpr float west=-6.827f,top=2.768f,joinery=2.264f;
    auto soffit=[](float z){return 2.77f+.471f*(1.646f-z);};
    V underside=norm({0,-1,-.471f});
    quad({west-.1f,soffit(-4.3f),-4.3f},{west-.1f,soffit(2.347f),2.347f},
         {4.32f,soffit(2.347f),2.347f},{4.32f,soffit(-4.3f),-4.3f},underside,chalk*.617f,Plain);
    box({4.157f,2.966f,-.59f},{.068f,3.024f,3.85f},chalk,Plain);
    box({-1.f,2.966f,-4.213f},{5.971f,3.024f,.082f},chalk,Plain);
    box({-1.f,1.385f,3.019f},{5.986f,1.506f,.063f},chalk,Plain);
    for(int j=0;j<39;j++){
        float z=j*.196f-4.109f;
        box({-1.353f,-.05f,z},{5.501f,.05f,.09795f},oak*randf(.948f,1.034f),Oak);
    }
    // Sunken steel window frame and the deep reveal by the appliance wall.
    box({west,2.967f,-3.184f},{.091f,3.019f,1.113f},chalk,Matt);
    box({west,1.501f,2.273f},{.091f,1.526f,.719f},chalk,Matt);
    for(float z:{-2.114f,-1.512f,.452f,1.545f})
        box({west+.049f,.5f*soffit(z),z},{.045f,.505f*soffit(z),.027f},coal,Paint);
    box({west+.037f,.032f,-.261f},{.062f,.035f,1.821f},coal,Paint);
    box({-5.973f,2.874f,-2.531f},{.082f,2.891f,.392f},chalk*.519f,Matt);
    box({-5.873f,1.57f,-2.608f},{.019f,1.14f,.332f},ink,Paint);
    box({-5.85f,1.57f,-2.608f},{.007f,1.096f,.308f},chalk,Matt);
    box({-5.841f,1.57f,-2.608f},{.004f,.87f,.23f},coal,Paint);
    box({-6.427f,2.874f,-2.178f},{.421f,2.891f,.063f},coal,Matt);
    // Cabinet slabs with aligned seams, ovens, an inset timber niche and
    // a stainless refrigerator. The undercut plinth carries a long shadow.
    box({-1.327f,1.419f,2.659f},{5.447f,1.34f,.351f},coal,Plain);
    box({-1.327f,.067f,2.644f},{5.379f,.071f,.213f},ink,Paint);
    constexpr float edges[]={-6.763f,-5.743f,-4.689f,-3.80f,-2.888f,-2.032f,-1.21f,-.373f,
            .411f,1.247f,1.697f,2.655f,3.636f,4.087f};
    auto panel=[&](float x,float a,float b,float w,V c){
        bevel({x,(a+b)*.5f,joinery+.012f},{w-.0041f,(b-a)*.5f-.0046f,.054f},c,Matt,.004f);
    };
    for(int i=0;i<13;++i){
        float x=.5f*(edges[i]+edges[i+1]),w=.5f*(edges[i+1]-edges[i]);
        V tint=chalk*randf(.961f,1.026f);
        if(i==10||i==11){
            panel(x,2.258f,top,w,tint);
            continue;
        }
        panel(x,1.683f,top,w,tint);
        if(i==2||i==4||i==5||i==6){
            if(i==2){
                for(float h:{1.012f,1.379f}){
                    bevel({x,h+.044f,joinery+.016f},{w-.004f,.191f,.058f},coal,Brushed,.007f);
                    bevel({x,h+.049f,joinery-.053f},{w-.017f,.047f,.047f},steel,Brushed,.013f);
                }
            }else{
                bevel({x,1.261f,joinery+.007f},{w-.006f,.412f,.062f},ink,Paint,.006f);
                bevel({x,1.21f,joinery-.06f},{w-.059f,.237f,.007f},coal,Paint,.003f);
                bevel({x,1.519f,joinery-.102f},{w-.051f,.012f,.026f},steel,Brushed);
                for(float dx:{-.338f,.338f}){
                    cylinder({x+dx,1.521f,joinery-.13f},{x+dx,1.521f,joinery-.032f},
                             .009f,.009f,steel,Metal,16,true);
                    cylinder({x+dx,1.602f,joinery-.067f},{x+dx,1.602f,joinery-.091f},
                             .026f,.024f,steel,Metal,22,true);
                }
                for(int j=0;j<4;j++)box({x+.022f*j,1.598f,joinery-.065f},{.004f,.003f,.006f},{1,.63f,.31f},Glow);
            }
            panel(x,.102f,.837f,w,tint);
        }else if(i==8){
            for(int j=0;j<5;++j)panel(x,.102f+j*.316f,.102f+(j+1)*.316f,w,tint);
        }else panel(x,.102f,1.683f,w,tint);
    }
    for(int side:{-1,1}){
        float x=2.667f+side*.481f;
        bevel({x,1.07f,joinery-.032f},{.475f,.969f,.088f},steel,Brushed,.014f);
        float axis=2.667f+side*.077f;
        cylinder({axis,.475f,2.048f},{axis,1.576f,2.048f},.012f,.012f,steel,Metal,28,true);
        for(float h:{.506f,1.53f})cylinder({axis,h,2.048f},{axis,h,2.16f},.011f,.011f,steel,Brushed,16);
    }
    box({2.668f,2.162f,joinery+.039f},{.942f,.139f,.061f},ink,Paint);
    for(int i=0;i<12;i++)
        box({2.668f,2.047f+i*.017f,joinery-.061f},{.93f,.003f,.046f},steel*.411f,Brushed);
    // Honed quartz slabs wrap the island. Drawer faces are inset and have
    // a recessed handle running along the full top edge.
    bevel({0,.988f,0},{2.447f,.065f,.688f},ivory,Quartz,.006f);
    for(float s:{-1.f,1.f})bevel({s*2.381f,.47f,0},{.066f,.471f,.688f},ivory,Quartz,.008f);
    box({-.858f,.464f,.0f},{1.506f,.437f,.614f},oak*.732f,Wood);
    for(int col=0;col<2;++col)for(int row=0;row<3;++row){
        V p={-.858f+(col-.5f)*1.48f,.204f+.284f*row,-.627f};
        bevel(p,{.736f,.134f,.023f},chalk,Matt,.004f);
        box(p+V{0,.137f,.011f},{.733f,.008f,.016f},steel*.76f,Brushed);
    }
    bevel({-1.72f,1.058f,.044f},{.565f,.0047f,.403f},ink,Paint);
    for(float x:{-1.981f,-1.448f})for(float z:{-.141f,.232f})
        ironRing({x,1.064f,z},X,Z,.127f,.127f,.0013f,steel,48);
    // Tap, cup, and sink insert with a continuous rim and spout.
    bevel({.52f,1.059f,.295f},{.291f,.0057f,.211f},steel,Brushed);
    bevel({.52f,1.067f,.295f},{.269f,.0057f,.186f},coal,Paint,.005f);
    V tap{.754f,1.057f,.522f};
    cylinder(tap,tap+Y*.382f,.026f,.013f,steel,Metal,28,true);
    V end=tap+Y*.382f;
    for(int j=0;j<34;j++){
        float a=(j+1)*PI/34;
        V next=tap+Y*(.382f+.139f*sinf(a))-X*(.127f*(1-cosf(a)));
        cylinder(end,next,.0102f,.0102f,steel,Metal,14);end=next;
    }
    cylinder(end,end-Y*.082f,.018f,.019f,steel,Brushed,20,true);
    cylinder(tap+Y*.087f,tap+Y*.087f+X*.114f,.009f,.009f,steel,Metal,14,true);
    lathe({.925f,1.056f,.246f},{{0,0},{.051f,0},{.063f,.105f},{.057f,.106f},{.041f,.021f},{0,.017f}},coal,Paint,32);
    // Herbs in an oblong ceramic planter.
    bevel({-.573f,1.101f,.251f},{.273f,.046f,.138f},ivory,Paint,.041f);
    bevel({-.573f,1.142f,.251f},{.253f,.009f,.119f},coal,Stone,.005f);
    for(int i=0;i<103;i++){
        V D=dir(i*2.399963f);
        V root={randf(-.796f,-.36f),1.147f,randf(.17f,.34f)};
        V tip=root+D*randf(.03f,.114f)+Y*randf(.021f,.177f);
        V hue=mix(V{.048f,.189f,.021f},V{.451f,.638f,.141f},randf());
        cylinder(root,tip,.0021f,.0013f,hue,Leaf,5);
        blade(tip,D*randf(.031f,.088f)-Y*.011f,Y,cross(D,Y),.017f,.022f,-.419f,hue,7);
    }
    // A linen towel on the work surface. Curved hems produce a thin
    // sliver of shadow underneath the raised folds.
    auto towel=[&](float x,float z,float lift){
        auto at=[&](float s,float t){
            float slip=.019f*sinf(s*5+t*6);
            float h=.005f+.009f*(.5f+.5f*cosf(s*42+2.3f*sinf(t*7)));
            h+=.023f*sinf(s*9.921f)*sinf(s*9.921f)+.008f*sinf(t*17)*sinf(t*17);
            return V{x+s*.433f+.124f*t,1.055f+h+lift,z+.296f*t+slip};
        };
        for(int j=0;j<=32;j++)for(int i=0;i<=59;i++){
            float s=i/59.f,t=j/32.f;
            V p=at(s,t),n=norm(cross(at(s,t+.001f)-p,at(s+.001f,t)-p));
            V color=i%11==0?V{.486f,.513f,.52f}:V{.755f,.73f,.699f};
            m.vertices.push_back({p,n,{s,t},color,Linen});
            auto k=count()-1;if(i*j)span(k-61,k-1,k,k-60);
        }
    };
    towel(.028f,-.422f,0);
    // Bread with scored crust, board, fruit dish, and books.
    bevel({.84f,1.066f,-.208f},{.301f,.013f,.196f},oak,Oak,.01f);
    V loaf{.829f,1.109f,-.212f};
    cobble(loaf,{.194f,.094f,.119f},{.854f,.658f,.359f},Matt,52,.041f);
    for(int i=-3;i<=3;i++){
        V lastPoint{};
        for(int j=0;j<=16;j++){
            float b=j/16.f*1.85f-.861f;
            float x=i*.037f+.019f*b;
            float r=sqrtf(1.f-(x*x)/(.194f*.194f));
            V q=loaf+V{x,.096f*r*cosf(b),.12f*r*sinf(b)};
            if(j)cylinder(lastPoint,q,.0028f,.0028f,{.734f,.448f,.173f},Matt,5);
            lastPoint=q;
        }
    }
    lathe({1.331f,1.055f,.077f},{{.001f,0},{.112f,.006f},{.191f,.082f},{.201f,.118f},{.183f,.117f},{.154f,.059f},{.084f,.032f},{.001f,.028f}},coal,Paint,44);
    for(int i=0;i<5;i++){
        V c=V{1.329f,1.148f,.073f}+dir(i*1.571f)*(i==4?.009f:.094f);
        if(i==4)c.y+=.058f;
        cobble(c,{.064f,.059f,.064f},i%2?V{.931f,.376f,.017f}:V{.668f,.061f,.026f},Paint,26,.046f);
        cylinder(c+Y*.054f,c+Y*.066f,.005f,.002f,oak,Bark,5);
    }
    for(int i=0;i<3;i++){
        V p={1.803f,1.07f+i*.027f,.334f+i*.017f};
        bevel(p,{.187f,.013f,.137f},i==1?V{.58f,.237f,.141f}:coal,Matt,.003f);
        box(p-Z*.008f,{.18f,.009f,.129f},chalk,Plain);
        if(i==2)box(p+Y*.0132f,{.109f,.0009f,.082f},{.496f,.209f,.115f},Plain);
    }
    for(float side:{-1.f,1.f}){
        V p={1.676f+.128f*side,1.063f,-.418f};
        bevel(p,{.127f,.009f,.153f},ivory,Plain);
        for(int j=0;j<17;j++)box(p+V{0,.0094f,.12f-j*.014f},{randf(.058f,.109f),.00029f,.0014f},coal,Plain);
    }
    for(auto p:{V{1.119f,.912f,-.827f},V{1.862f,.901f,-.928f}}){
        // A saddle profile is bent over a blackened timber rail.
        auto start=count();
        for(int j=0;j<=30;++j)for(int i=0;i<=41;++i){
            float u=i/41.f*2-1,w=j/30.f*2-1;
            float y=.049f*(1-u*u)-.007f*w*w;
            V q=p+V{u*.252f,y,w*.143f};
            V n=norm({u*.098f,.25f,w*.024f});
            m.vertices.push_back({q,n,{u,w},{.287f,.254f,.229f},Linen});
            auto k=count()-1;
            if(i*j)span(k-43,k-1,k,k-42);
        }
        for(int j:{0,30})for(int i=1;i<=41;++i){
            V a=m.vertices[start+j*42+i-1].pos,b=m.vertices[start+j*42+i].pos;
            quad(a,b,b-Y*.042f,a-Y*.042f,j?Z:-Z,{.203f,.177f,.164f},Linen);
            cylinder(a,b,.0025f,.0025f,coal,Linen,7);
        }
        for(int i:{0,41})for(int j=1;j<=30;++j){
            V a=m.vertices[start+(j-1)*42+i].pos,b=m.vertices[start+j*42+i].pos;
            quad(a,b,b-Y*.042f,a-Y*.042f,i?X:-X,{.203f,.177f,.164f},Linen);
        }
        bevel(p-Y*.002f,{.164f,.018f,.118f},coal,Oak);
        for(float a:{-1.f,1.f})for(float b:{-1.f,1.f}){
            V foot={p.x+a*.208f,.02f,p.z+b*.189f};
            V joint=p+V{a*.109f,-.018f,b*.092f};
            cylinder(foot,joint,.014f,.026f,oak*.49f,Oak,10);
            cylinder(foot-Y*.02f,foot,.016f,.016f,ink,Matt,10,true);
        }
        for(float a:{-1.f,1.f}){
            cylinder({p.x-.18f,.218f,p.z+a*.158f},{p.x+.18f,.218f,p.z+a*.158f},.012f,.012f,oak*.46f,Oak,12,true);
            cylinder({p.x+a*.178f,.222f,p.z-.159f},{p.x+a*.178f,.222f,p.z+.159f},.012f,.012f,oak*.46f,Oak,12,true);
        }
    }
    box({-20.f,-.29f,0},{13.281f,.26f,7.53f},{.302f,.369f,.155f},Plain);
    box({-9.155f,.327f,-2.771f},{2.61f,.387f,.061f},chalk,Matt);
    // Trunk and the low fork outside the tall window.
    V stem={-8.259f,-.044f,-1.088f};
    V fork=stem+V{.052f,2.543f,.043f};
    cylinder(stem,fork,.161f,.079f,{.261f,.191f,.121f},Bark,28,true);
    for(int k=0;k<6;k++){
        V q=fork+dir(k*1.7f)*randf(.756f,1.232f)+Y*randf(.547f,1.822f);
        cylinder(fork,q,.046f,.024f,oak*.44f,Bark,12,true);
        for(int j=0;j<8;++j){
            V head=q+dir(.718f*j)*randf(.264f,.764f)+Y*randf(-.27f,.527f);
            cylinder(q,head,.018f,.007f,oak*.42f,Bark,7);
            for(int i=0;i<31;++i){
                V a=dir(i*2.39f);
                V root=head+a*randf(.01f,.411f)+Y*randf(-.238f,.232f);
                blade(root,a*.18f-Y*.071f,Y,cross(a,Y),.057f,.042f,-.214f,
                      mix({.124f,.261f,.061f},{.491f,.565f,.159f},randf()),5,false);
            }
        }
    }
}
