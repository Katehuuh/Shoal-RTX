// A lounge chair, steel reading light and open shelves. The solids
// extend behind the camera so the reflected lighting stays continuous.
void library(){
    constexpr V base{0,0,13};
    const V chalk{.873f,.85f,.817f},cream{.819f,.728f,.649f},whiteware{.941f,.915f,.871f};
    const V ink{.066f,.062f,.062f},shell{.633f,.618f,.592f},slate{.156f,.137f,.206f},nickel{.633f,.621f,.581f};
    const V brassware{.752f,.548f,.235f},copper{.696f,.421f,.324f};
    constexpr float right=1.821f;
    auto panel=[&](V x,V h,V c,Material kind){bevel(base+x,h,c,kind,.004f);};
    box(base-Y*.056f,{4.48f,.055f,4.27f},shell,Quartz);
    box(base+V{0,3.789f,0},{4.51f,.056f,4.25f},chalk,Plain);
    box(base+V{0,1.81f,-4.f},{4.56f,1.96f,.07f},chalk,Plain);
    box(base+V{right+.057f,1.81f,0},{.057f,1.96f,4.3f},chalk,Plain);
    box(base+V{-4.1f,1.81f,0},{.054f,1.96f,4.3f},chalk,Plain);
    // Deep returns around a six-pane-wide window. The gaps between
    // the bars are open to let each moving shaft cross the seat.
    box(base+V{-2.951f,1.894f,3.496f},{1.143f,1.898f,.095f},chalk,Plain);
    box(base+V{1.477f,1.894f,3.496f},{.32f,1.898f,.095f},chalk,Plain);
    box(base+V{-.325f,3.467f,3.496f},{1.559f,.342f,.095f},chalk,Plain);
    for(int i=0;i<=6;i++){
        float x=-1.829f+.501f*i;
        float half=i%2==0?.026f:.009f;
        panel({x,1.586f,3.446f},{half,1.59f,.044f},ink,Paint);
    }
    for(int i=0;i<=5;i++)
        panel({-.325f,.028f+.622f*i,3.456f},{1.5f,i%5?.011f:.046f,.037f},ink,Paint);
    // Slender double uprights with transverse rails, resting on the floor.
    for(float z:{.563f,-.686f}){
        for(float x:{1.413f,1.77f})
            cylinder(base+V{x,.002f,z},base+V{x,2.184f,z},.0063f,.0063f,nickel,Metal,10);
        for(int i=0;i<=6;i++){
            float y=i*.363f;
            cylinder(base+V{1.413f,y,z},base+V{1.77f,y,z},.0058f,.0058f,nickel,Metal,8);
        }
    }
    constexpr float heights[]={.547f,1.081f,1.585f,2.107f};
    for(float y:heights)panel({1.61f,y,-.079f},{.196f,.021f,1.242f},chalk,Matt);
    // Framed prints beyond the shelf and a panel of translucent glazing.
    for(int i=0;i<2;++i){
        float y=.968f+i*1.168f;
        panel({1.768f,y,1.724f},{.031f,.536f,.393f},nickel,Brushed);
        panel({1.731f,y,1.724f},{.012f,.515f,.371f},whiteware,Matt);
        panel({1.716f,y,1.724f},{.007f,.364f,.259f},i?V{.392f,.473f,.593f}:V{.204f,.155f,.139f},Matt);
        for(int j=0;j<4;++j)
            panel({1.707f,y-.18f+.061f*j,1.836f-j*.07f},{.0024f,.056f+.028f*j,.014f},slate,Matt);
    }
    auto book=[&](V at,float h,float t,V ink,bool upright){
        if(upright){
            panel(at+Y*(.5f*h),{.125f,.5f*h,.5f*t},ink,Matt);
            box(base+at+Y*(h-.002f),{.119f,.0025f,.416f*t},cream,Plain);
            for(float b:{.057f,.079f,h-.054f})
                box(base+at-X*.125f+Y*b,{.001f,.002f,.404f*t},nickel,Matt);
        }else{
            panel(at+Y*(.5f*t),{.129f,t*.5f,h*.5f},ink,Matt);
            box(base+at+Y*(t*.5f)-X*.003f,{.127f,.36f*t,.485f*h},cream,Plain);
        }
    };
    float loc=.586f;
    for(int i=0;i<11;++i){
        float thick=randf(.019f,.07f);
        book({1.574f,2.129f,loc+.5f*thick},randf(.342f,.482f),thick,mix(ink,slate,randf(.1f,.96f)),true);
        loc+=thick+.003f;
    }
    for(int i=0;i<5;i++){
        book({1.581f,2.131f,-.918f+.039f*i},.402f+.008f*i,.036f,i==0?chalk:ink,true);
        book({1.57f,.568f+.035f*i,.506f},.39f,.035f,mix(cream,copper,randf()),false);
    }
    for(int i=0;i<3;i++)book({1.526f,.001f+i*.054f,-1.052f},.372f,.052f,i==1?cream:ink,false);
    // Ceramic work, a hammered copper pot and a slim reed lamp.
    V pot=base+V{1.541f,2.129f,-.133f};
    lathe(pot,{{0,0},{.082f,0},{.117f,.084f},{.082f,.159f},{.079f,.181f},{.088f,.191f},{.077f,.194f},{.063f,.15f},{.079f,.057f},{0,.037f}},copper,Brushed,56);
    ironRing(pot+Y*.163f,Y,Z,.091f,.138f,.0065f,copper,36);
    for(int i=0;i<11;i++){
        V q=pot+Y*.102f;
        cylinder(q,q+Y*randf(.203f,.446f)+dir(2.4f*i)*randf(.062f,.163f),.0025f,.0021f,ink,Matt,6,true);
    }
    auto sculpture=[&](V at,float size){
        V p=base+at;
        cobble(p,V{1,1,1}*(size*.156f),brassware,Metal,14);
        for(int k=0;k<52;k++){
            float c=k/25.5f-1;
            V d=dir(2.39996f*k)*sqrtf(std::max(0.f,1.f-c*c))+Y*c;
            cylinder(p,p+d*randf(.806f,1.013f)*size,.0032f,.0009f,brassware,Metal,5);
        }
    };
    sculpture({1.58f,2.342f,.263f},.115f);
    sculpture({1.571f,1.258f,-.479f},.172f);
    cylinder(base+V{1.58f,2.129f,.263f},base+V{1.58f,2.342f,.263f},.007f,.004f,nickel,Metal,8);
    auto cup=[&](V p,float r,V col,bool spotted){
        p=base+p;
        lathe(p,{{0,0},{r*.636f,0},{r,.08f},{r*.963f,.146f},{r*.881f,.147f},
                 {r*.895f,.089f},{r*.542f,.017f},{0,.015f}},col,Paint,32);
        ironRing(p+Y*.074f+Z*r,Y,Z,.044f,.054f,.007f,col,26);
        if(spotted)for(int j=0;j<11;++j)for(int i=0;i<3;++i){
            V n=dir((j+.5f*(i%2))*TAU/11);
            V q=p+n*r*(i==0?.856f:.974f)+Y*(.046f+.037f*i);
            cylinder(q-n*.005f,q+n*.003f,.0093f,.0093f,ink,Paint,7,true);
        }
    };
    for(int i=0;i<3;++i){
        V p=base+V{1.553f,1.606f,-.056f-.171f*i};
        lathe(p,{{0,0},{.041f,.003f},{.064f,.052f},{.065f,.072f},{.059f,.071f},{.043f,.022f},{0,.014f}},ink,Paint,36);
    }
    cup({1.527f,1.606f,-.867f},.092f,whiteware,true);
    cup({1.527f,1.606f,-1.094f},.092f,whiteware,true);
    panel({1.586f,1.125f,-1.026f},{.157f,.014f,.217f},ink,Brushed);
    panel({1.717f,1.31f,-1.026f},{.012f,.177f,.216f},ink,Paint);
    for(int i=0;i<4;i++){
        V at={1.591f,1.104f,.897f-.131f*i};
        cylinder(base+at,base+at+Y*(.141f+.029f*i),.051f,.059f,slate,Brushed,24,true);
    }
    cobble(base+V{1.581f,1.179f,.073f},{.071f,.073f,.073f},copper,Brushed,20,.17f);
    for(int i=0;i<4;++i){
        V p=base+V{1.574f,.569f,-.381f+.11f*i};
        lathe(p,{{0,0},{.035f,.002f},{.049f,.073f},{.022f,.14f},{.021f,.177f},{0,.177f}},i%2?ink:nickel,Brushed,16);
    }
    book({1.531f,.569f,-1.047f},.431f,.028f,ink,false);
    panel({1.76f,2.351f,-1.097f},{.027f,.214f,.156f},V{.274f,.179f,.107f},Oak);
    for(int i=0;i<4;i++)for(int j=0;j<5;j++)
        panel({1.727f,2.204f+j*.074f,-1.197f+i*.069f},{.012f,.028f,.022f},ink,Matt);

    // Low reading chaise. The moving sunlight picks out the piping and
    // the recessed quilting. The far legs are visible through the frame.
    panel({-.017f,.009f,-.079f},{1.077f,.011f,1.371f},V{.771f,.736f,.713f},Linen);
    V u=norm({.801f,0,-.598f}),w=cross(u,Y);
    V chair=base+V{.116f,.439f,.777f};
    for(float side:{-1.f,1.f}){
        V t=chair+u*(side*.414f);
        cylinder(t-Y*.314f+w*.519f,t-Y*.314f-w*.512f,.011f,.011f,nickel,Metal,16,true);
        cylinder(t-Y*.314f-w*.512f,t-Y*.048f-w*.591f,.011f,.011f,nickel,Metal,16,true);
        cylinder(t-Y*.314f+w*.519f,t+Y*.789f+w*.71f,.011f,.011f,nickel,Metal,16,true);
        cylinder(t-Y*.314f-w*.512f,t-Y*.314f-w*.512f-u*(side*.414f),.011f,.011f,nickel,Metal,16);
    }
    V back=norm(w*.256f+Y*.966f),normal=norm(cross(back,u));
    cushion(chair,u,w,Y,.499f,.615f,.098f,cream,true);
    cushion(chair+w*.513f+Y*.454f,u,back,normal,.487f,.441f,.076f,cream,true);
    cushion(chair+w*.609f+Y*.816f+normal*.082f,u,back,normal,.463f,.152f,.111f,cream,false);
    cushion(chair+w*.347f+Y*.235f,u,back,normal,.472f,.147f,.079f,slate,false);
    V lamp=base+V{-.141f,0,1.643f};
    cylinder(lamp,lamp+Y*.029f,.164f,.159f,ink,Matt,38,true);
    cylinder(lamp,lamp+Y*1.657f,.009f,.009f,nickel,Metal,18,true);
    cylinder(lamp+Y*1.657f,lamp+Y*1.657f+u*.425f,.013f,.013f,ink,Paint,20,true);
    V end=base+V{1.018f,.819f,.698f};
    cylinder(end-Y*.031f,end,.288f,.282f,ink,Paint,46,true);
    for(int k=0;k<3;k++){
        V t=end+dir(k*2.0944f)*.224f;
        cylinder(t,t-Y*.731f,.008f,.008f,ink,Metal,12,true);
    }
    cup({.911f,.819f,.603f},.082f,whiteware,false);
    // Folded wool trails down the right side and pools on the rug.
    auto foldAt=[&](float a,float t){
        float along=a*2-1;
        float warp=t+.011f*sinf(5.1f*along+4.1f*t);
        float s=std::clamp((warp-.13f)/.261f,0.f,1.f);
        float drop=std::clamp((warp-.30f)/.38f,0.f,1.f);
        float heap=std::clamp((warp-.638f)/.304f,0.f,1.f);
        float width=.435f-.213f*s+.173f*heap;
        float across=.067f+.417f*s+.175f*drop+.057f*sinf(t*19);
        float rise=sinf(PI*s)*.061f;
        float y=.563f-.497f*drop+rise+.091f*sinf(PI*heap)*sinf(PI*heap);
        float z=.171f-.178f*s-.351f*drop-.388f*heap-.146f*t;
        float thread=.021f*sinf(21.3f*a+2.68f*cosf(t*11))+.014f*cosf(43.1f*a+3.1f*sinf(t*14.37f));
        float rumple=.016f*sinf(27.5f*t+3.61f*a)+.005f*cosf(t*86.36f+7.13f*along);
        y+=thread+rumple;
        return base+V{.116f,std::max(.026f,y),.777f}+u*(along*width+across+.9f*thread)+w*(z+.05f*sinf(5.9f*a+7*t));
    };
    auto start=count();
    for(int j=0;j<=143;j++)for(int i=0;i<=87;i++){
        float s=i/87.f,t=j/143.f;
        V p=foldAt(s,t),n=norm(cross(foldAt(s+.001f,t)-p,foldAt(s,t+.001f)-p));
        m.vertices.push_back({p,n,{s,t},shell*(.87f+.07f*sinf(232.f*s)),Linen});
        uint32_t k=start+j*88+i;
        if(i*j)span(k-89,k-88,k,k-1);
    }
    for(int i=0;i<149;i++){
        V p=foldAt(i/148.f,1);
        V q=p-w*randf(.039f,.095f)+u*randf(-.009f,.009f);
        q.y=.026f;
        cylinder(p,q,.0014f,.00063f,shell,Linen,4);
    }
}
