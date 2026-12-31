// A section of bole is carried to the sandy bench. Local +X is down
// the beach toward the sea and local +Z is along the shadow at noon.
struct Hearth{
    int whole=-1,halves[2]={-1,-1},quarters[5]={-1,-1,-1,-1,-1};
    int blade=-1,pebbles[2]={-1,-1},leaves[5]={-1,-1,-1,-1,-1};
    int splits=0,blows=0,lastHit=-128,lastSpark=-128;
    int firstSplit=-1,secondSplit=-1,litAt=-1;
    float energy=0,cutSpeed=0,strikeSpeed=0;
    V start[9]{},spark{};
    Q turn[9]{};
} firePit;
static V benchPoint(float x,float h,float z){
    return {-z,1.56f+h-.1644f*x+.0775f*z,x-1.2f};
}
static Q aroundY(Q pose,float angle){
    Q turn;
    XMStoreFloat4(&turn,XMQuaternionMultiply(XMQuaternionRotationAxis(XMVectorSet(0,1,0,0),angle),XMLoadFloat4(&pose)));
    return turn;
}
static V transformed(Q rotation,V point){
    V q;XMStoreFloat3(&q,XMVector3Rotate(XMLoadFloat3(&point),XMLoadFloat4(&rotation)));return q;
}
static Q fadeTurn(Q a,Q b,float f){
    Q q;XMStoreFloat4(&q,XMQuaternionNormalize(XMQuaternionSlerp(XMLoadFloat4(&a),XMLoadFloat4(&b),f)));
    return q;
}
static Q stockAxis(float skew=0,float roll=0,float lift=-.16f){
    return aroundY(rotateXYZ(1.57079633f-lift,skew,0),roll);
}
static constexpr float stockScale=1.376f;
V stockTarget()const{return benchPoint(.182f,.231f,1.161f);}
void stockLighting(float f){
    view.heat=0;view.heatBend={};view.burning=0;
    view.fade=1;view.charAmount=0;view.scorch={};view.hotA=view.hotB={};
    float early=Path::soft(2157,2311,f);
    // The direction was solved from the visible disc. Two cuts then jump
    // to the first and second half of the following dusk.
    bool dusk=f>=5840.f,dark=f>=6429.f&&f<6746.f;
    view.sunDir=dusk?Path::toward(-67.4f,dark?-3.1f:-1.27f):Path::toward(-76.4f,10.11f+.09f*early);
    view.sunRadius=.0087f;view.dust=.032f;view.day=dusk?dark?.31f:.57f:.937f;
    view.bloom=dusk?1.31f:1.127f;
    view.exposure=dusk?dark?.29f:.67f:.523f;
    view.solarGain={1.131f,1.247f,1.392f};
    view.skyGain=dusk?V{1.061f,1.f,.953f}:V{1.177f,1.151f,1.407f};
    burn.draft=dusk?dark?1.37f:1.17f:.53f;burn.reach=dusk?.77f:.43f;
    view.bounce=dusk?Q{.013f,.011f,.011f,.89f}:Q{.047f,.051f,.054f,.89f};
}
void arriveAtBench(){
    auto& p=*physics;
    auto& pit=firePit;pit={};
    bool cut=camp.segmented();
    if(p.holding())p.release({});
    grip={};flint={};
    view.strand=10;view.windSlot=groveSlots[9];view.stoneWash={};
    beach.swellGain=.444f;beach.tideLevel=0;beach.changeBank(10);
    p.reset(false,groves[9].rocks,nullptr,10);
    drops.clear();std::fill_n(ripples,12,Q{});
    view.lensWet=0;surfaced=-100.f;burn={};view.fuelCount=0;
    // Two uneven tracks of heel and toe marks lead past the clearing.
    for(int i=0;i<30;i++){
        bool out=i>=15;int n=i%15;float s=n%2?1.f:-1.f;
        float along=-2.31f+.487f*n+.093f*sinf(n*2.7f+i);
        float across=(out?1.94f:1.44f)+s*.108f+.121f*sinf(n*.61f+(out?1.9f:.3f));
        V heel=benchPoint(across,0,along),toe=benchPoint(across+s*.013f,0,along+.139f);
        beach.imprint(heel.x,heel.z,.105f,.047f+.013f*sinf(n*4.1f));
        beach.imprint(toe.x,toe.z,.107f,.039f+.011f*cosf(n*3.3f));
    }
    // Older, half-filled prints all around the place.
    for(int i=0;i<44;i++){
        float a=i*2.39996f,r=1.71f+.131f*i;
        V h=benchPoint(.3f+r*cosf(a),0,.4f+r*sinf(a));
        beach.imprint(h.x,h.z,.107f+.021f*sinf(i*1.7f),.031f+.017f*sinf(i*2.9f));
        beach.imprint(h.x+.087f*cosf(a*3),h.z+.087f*sinf(a*3),.105f,.027f);
    }
    const V leaves[]={{.087f,.024f,.096f},{.486f,.019f,-.421f},{-.388f,.019f,.103f},
                      {-.37f,.018f,-.76f},{.779f,.02f,-.883f}};
    const float spin[]={-.81f,.46f,1.1f,-1.93f,-.24f};
    for(int i=0;i<5;i++){
        V q=leaves[i];V point=benchPoint(q.x,q.y,q.z);
        pit.leaves[i]=p.create(Prop::DryLeaf,point,rotateXYZ(.106f,spin[i],.076f),{.97f,.98f,.96f},i==3?1.31f:1.04f);
    }
    pit.spark=benchPoint(.109f,.019f,.084f);
    V carry=localToCamera(.069f,-.036f,1.555f);
    if(cut)pit.whole=p.create(Prop::Timber,carry,stockAxis(.141f,.736f,.063f),{.934f,.931f,.973f},stockScale);
    take.logId=pit.whole;
    pit.pebbles[0]=p.create(Prop::CampStone,localToCamera(-.494f,-1.246f,.814f),rotateXYZ(.215f,.108f,.161f));
    pit.pebbles[1]=p.create(Prop::CampStone,benchPoint(1.469f,.131f,-.027f),rotateXYZ(.083f,-.933f,.071f),{.93f,.947f,1},1.03f);
}
void carryStock(float f){
    auto& p=*physics;
    auto& pit=firePit;
    if(f<2276){
        float turn=Path::soft(2211,2265,f);
        float lift=Path::soft(2194,2211,f)*(1.f-Path::soft(2220,2238,f));
        float dx=.067f-.113f*lift;
        V carry=localToCamera(dx,-.033f-.106f*lift,1.546f-.078f*lift);
        V target=stockTarget()+V{0,.011f,0};
        float place=Path::soft(2249,2275,f);
        p.steer(pit.whole,carry+(target-carry)*place,
                stockAxis(.094f*(1.f-turn),.617f,.086f-.246f*turn),1.245f);
    }
    if(f<2818){
        if(take.now==4564){
            V held=localToCamera(-.494f,-1.203f,.814f);
            p.remove(pit.pebbles[0]);
            pit.pebbles[0]=p.create(Prop::CampStone,held,rotateXYZ(.23f,.12f,.16f));
        }
        V held=localToCamera(-.495f,-1.209f,.815f);
        held.y=std::max(held.y,beach.ground(held.x,held.z)+.263f);
        p.steer(pit.pebbles[0],held,rotateXYZ(.233f,.121f,.16f),1.203f);
        // Gather individual curled leaves. Their contacts with each other
        // and the bed determine the final shape of the tinder.
        auto scoop=[&](int i,int slot,int a,int end,V dest,float angle){
            if(f<a||f>=end)return;
            if(take.now==a*2)p.body(pit.leaves[i],pit.start[slot],&pit.turn[slot]);
            float w=Path::soft(float(a),float(end)-1.f,f);
            V q=pit.start[slot]+(dest-pit.start[slot])*w+V{0,.186f*sinf(w*3.141593f),0};
            p.steer(pit.leaves[i],q,fadeTurn(pit.turn[slot],rotateXYZ(.126f,angle,.017f),w),1.107f);
        };
        scoop(1,1,2437,2472,benchPoint(.132f,.022f,.036f),-.867f);
        scoop(3,3,2537,2597,benchPoint(.175f,.033f,.011f),1.237f);
        scoop(4,4,2663,2738,benchPoint(.135f,.026f,.101f),.413f);
    }
}
void splitStock(bool first,float speed){
    auto& p=*physics;
    auto& h=firePit;
    float effort=std::min(1.48f,speed*.371f);
    if(first){
        V q;Q t;
        if(!p.body(h.whole,q,&t))return;
        p.remove(h.whole);h.whole=take.logId=-1;
        V axis=norm(transformed(t,{0,1,0}));
        float yaw=atan2f(axis.x,axis.z),pitch=asinf(std::clamp(axis.y,-.92f,.92f));
        for(int i=0;i<2;++i){
            Q turn=stockAxis(yaw,i?-1.570796f:1.570796f,pitch);
            V outward=transformed(turn,{0,0,1});
            h.halves[i]=p.create(Prop::HalfLog,q+outward*.107f+V{0,.027f,0},turn,{.964f,.968f,.936f},stockScale,
                    outward*(.358f*effort)+V{0,.122f*effort,0},{.013f,.024f,i?.67f:-.67f});
        }
        h.splits=1;h.firstSplit=take.now-1;
        impact(q,speed,WoodSound);
    }else{
        for(int j=0;j<2;++j){
            V center;Q rot;
            if(!p.body(h.halves[j],center,&rot))return;
            p.remove(h.halves[j]);h.halves[j]=-1;
            center=center-transformed(rot,{0,0,.0685f*stockScale});
            // The near half opens along two rays into three wedges, the
            // far half along one ray into two quarters.
            int parts=j?2:3;
            for(int i=0;i<parts;++i){
                Q turn=aroundY(rot,j?(i?-.78539816f:.78539816f):1.04719755f*(1-i));
                V side=transformed(turn,{0,0,1});
                int slot=i+3*j;
                h.quarters[slot]=p.create(slot==4?Prop::WoodChip:Prop::WedgeLog,center+side*.143f+V{0,.051f,0},turn,{1,1,1},stockScale,
                       side*(.224f*effort)+V{0,.126f,0},{.038f,.04f,i?.389f:-.481f});
                take.bodies[slot]=h.quarters[slot];
            }
            impact(center,speed,WoodSound);
        }
        h.splits=2;h.secondSplit=take.now-1;
    }
}
void cleaveStock(float f){
    auto& h=firePit;
    auto& p=*physics;
    const V up{0,1,0};
    if(take.now==5636){
        p.remove(h.pebbles[0]);
        h.pebbles[0]=-1;
        h.blade=p.create(Prop::CampAxe,localToCamera(.2f,.61f,.62f),rotateXYZ(1.02f,1.571f,.11f),{1,1,1},1.31f);
    }
    if(take.now==6024){
        // The picture cuts to the opposite side of the log.
        p.remove(h.blade);
        h.blade=p.create(Prop::CampAxe,localToCamera(.17f,.39f,1.83f),rotateXYZ(-.61f,2.37f,.11f),{1,1,1},1.31f);
    }
    if(f<3146){
        float wind=Path::soft(2920,2934,f)*(1-Path::soft(2958,2988,f));
        float swing=Path::soft(3075,3086,f)*(1-Path::soft(3091,3118,f));
        float s=Path::soft(2821,2874,f);
        float study=f>=3012.f?1.f:0.f;
        V raised=study>0?localToCamera(.17f,.39f,1.83f):localToCamera(.2f-.17f*s,.61f-.21f*s,.62f+.03f*s);
        V q=stockTarget();
        if(h.whole!=-1)p.body(h.whole,q);
        if(h.halves[0]!=-1)p.body(h.halves[0],q);
        V hit=q+V{-.036f,.228f,.079f+.096f*study};
        float t=std::max(wind,swing);
        if(h.splits&&f<3012)t*=1.f-.81f*Path::soft(2934,2978,f);
        // The broad face tips toward the viewer between blows and stands
        // upright along the grain at the moment of contact.
        Q turn=rotateXYZ((1.02f-1.63f*study)*(1.f-.83f*t),1.571f+.8f*study*(1.f-t),.11f);
        V aim=raised+(hit-raised)*t;
        if(h.splits==1&&f<3012)aim.y+=.41f*Path::soft(2939,2961,f)*(1.f-Path::soft(2975,3004,f));
        p.steer(h.blade,aim,turn,1.216f);
        if(h.splits==1&&f>=2947.f&&f<3009.f)for(int i=0;i<2;i++){
            // Both halves are rolled open until the fresh faces look up.
            if(take.now==5894)p.body(h.halves[i],h.start[i],&h.turn[i]);
            float w=Path::soft(2947,3004,f);
            V to=benchPoint(.2f,.137f,i?1.21f:.73f);
            p.steer(h.halves[i],h.start[i]+(to-h.start[i])*w+up*(.071f*sinf(3.14159f*w)),fadeTurn(h.turn[i],stockAxis(0,-.41f),w),.91f);
        }
    }else if(f<3205){
        V q=benchPoint(.962f,.153f,-.12f);
        p.steer(h.blade,q,rotateXYZ(1.58f,.33f,.443f),.67f);
    }
    if(h.splits<2||f<3083)return;
    for(int i=0;i<5;i++){
        int id=h.quarters[i];
        if(id==-1)continue;
        float start=float(h.secondSplit)*.5f+2.f;
        if(f<start||f>=3328)continue;
        if(f<start+1.f)p.body(id,h.start[i],&h.turn[i]);
        static constexpr float x[]={.23f,.25f,.18f,.4f,.36f},z[]={.405f,.622f,.837f,2.07f,1.76f};
        V aim=benchPoint(x[i],i<3?.087f:.112f,z[i]);
        float t=Path::soft(start,3141,f);
        V q=h.start[i]+(aim-h.start[i])*t+up*(.237f*sinf(3.14159f*t));
        Q rot=stockAxis(.0f,i<3?-2.0944f:i==4?2.3562f:-2.3562f);
        if(i==3){
            float flip=Path::soft(3159,3193,f),put=Path::soft(3269,3321,f);
            float lift=Path::soft(3159,3183,f)*(1.f-Path::soft(3183,3204,f));
            V apex=benchPoint(.141f,.463f,1.884f);
            q=q+(apex-q)*flip+up*(.868f*lift);
            rot=stockAxis(1.332f*flip*(1.f-put)+.31f*put,-2.3562f,-.16f+.77f*lift+.157f*put);
            q=q+(benchPoint(.42f,.253f,1.94f)-q)*put;
        }
        p.steer(id,q,fadeTurn(h.turn[i],rot,t),.824f);
        if(take.now==6655)p.toss(id,{0,-.058f,0},{});
    }
}
void strikeLight(float f){
    auto& h=firePit;
    auto& p=*physics;
    float lift=Path::soft(3403.f,3444.f,f);
    float close=0;
    for(float hit:{3477.f,3569.f,3585.f,3670.f,3699.f,3768.f,3825.f}){
        float pulse=Path::soft(hit-6.2f,hit+.53f,f)*(1-Path::soft(hit+.56f,hit+8.41f,f));
        close=std::max(close,pulse);
    }
    float move=Path::soft(3421,3485,f);
    V a=localToCamera(-.447f+.162f*move+.149f*close,-1.13f+.184f*move+.129f*close,.643f-.028f*move);
    V b=localToCamera(.535f-.151f*move-.281f*close,-.431f-.311f*move-.079f*close,.746f-.109f*move);
    if(take.now==6696){
        h.pebbles[0]=p.create(Prop::CampStone,a,rotateXYZ(-.27f,-1.37f,.171f),{1,1,1},1.13f);
        p.body(h.pebbles[1],h.start[6],&h.turn[6]);
    }
    float glance=Path::soft(3797,3816,f)*(1-Path::soft(3816,3827,f));
    b=b+V{-.013f,.02f,-.076f}*glance;
    Q ta=rotateXYZ(-.27f,-1.37f,.171f-.113f*close);
    Q tb=rotateXYZ(-1.13f,-1.571f+.119f*close,-.127f);
    if(f<4093){
        if(f>=4036){
            float d=Path::soft(4036,4093,f);
            a=a+(benchPoint(.12f,.139f,-1.62f)-a)*d;
        }
        p.steer(h.pebbles[0],a,ta,1.27f);
    }
    if(f>=3403&&f<4075){
        float d=Path::soft(4018,4075,f);
        b=h.start[6]+(b-h.start[6])*lift+V{0,.616f*sinf(lift*3.141593f),0};
        b=b+(benchPoint(.13f,.135f,-1.17f)-b)*d;
        p.steer(h.pebbles[1],b,fadeTurn(h.turn[6],tb,lift),1.27f);
    }
}
void stoke(float f){
    auto& h=firePit;
    auto& p=*physics;
    auto lay=[&](int i,int from,int end,V dest,float angle,float roll,float incline,float arc){
        int id=h.quarters[i];
        if(id==-1||f<from||f>=end)return;
        if(take.now==from*2)p.body(id,h.start[i],&h.turn[i]);
        float t=Path::soft(float(from),float(end)-3.f,f);
        V q=h.start[i]+(dest-h.start[i])*t+V{0,arc*sinf(t*3.141593f),0};
        Q aim=stockAxis(angle,roll,incline);
        p.steer(id,q,fadeTurn(h.turn[i],aim,t),.859f);
        if(take.now==end*2-1)p.toss(id,{0,-.057f,0},{});
    };
    // Final positions of the five pieces, triangulated from six views.
    lay(0,4334,4412,benchPoint(.48f,.103f,.19f),.192f,-2.0944f,-.172f,.136f);
    lay(1,4444,4503,benchPoint(.06f,.089f,-.17f),.219f,-2.0944f,-.176f,.352f);
    lay(2,4481,4617,benchPoint(.265f,.291f,-.335f),.814f,-2.0944f,-.369f,.331f);
    lay(3,4744,4874,benchPoint(.19f,.431f,-.15f),.067f,-2.0944f,-.371f,.487f);
    lay(4,4922,5036,benchPoint(.86f,.113f,1.52f),1.f,-2.3562f,-.155f,.294f);
}
void fireStudy(){
    int k=take.now/2;
    float f=take.now*.5f;
    if(!courtCameras.sample(view,take))throw std::runtime_error("Missing beach fire camera");
    stockLighting(f);
    if(take.now==4314)arriveAtBench();
    if(k<2818)carryStock(f);
    else if(k<3348)cleaveStock(f);
    else if(k<4106)strikeLight(f);
    if(k>=4190)stoke(f);
}
void stockContact(){
    if(!take.active||take.index!=8||view.strand!=10)return;
    auto& p=*physics;
    auto& h=firePit;
    int k=(take.now-1)/2;
    float blow=p.bladeOnWood();
    if(blow>0.f){
        h.cutSpeed=std::max(h.cutSpeed,blow);
        bool first=h.splits==0&&k>2904&&k<2953;
        bool second=h.splits==1&&k>3059&&k<3110;
        if((first||second)&&blow>.618f){
            splitStock(first,blow);
            h.lastHit=take.now-1;
        }
    }
    float spark=p.sparkBlow();
    if(k<3410||k>=4041)return;
    h.energy*=.99939f;
    if(spark>.74f&&take.now-h.lastSpark>=21){
        h.lastSpark=take.now-1;h.strikeSpeed=spark;h.blows++;
        V a,b;
        if(p.body(h.pebbles[0],a)&&p.body(h.pebbles[1],b)){
            V strike=(a+b)*.5f;
            float close=std::clamp(1.36f-len(strike-h.spark)*.736f,.09f,1.f);
            float flux=close*std::min(spark*spark,12.25f);
            h.energy+=flux;
            impact(strike,spark,StoneSound);
            if(!burn.active&&h.energy>38.1f){
                burn.light(h.spark,h.quarters);h.litAt=take.now-1;
            }
        }
    }
}
