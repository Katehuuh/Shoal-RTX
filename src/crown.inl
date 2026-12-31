// Island vegetation. Lengths are metres. The stem is a continuous
// curved surface with a cuticle ridge and a recess at each leaf scar.
int shore=0;
V rootAt(float x,float z)const{return {x,strand::bank(x,z,shore),z};}
struct Crown {
    V root,top,curve;
    float girth,reach;
    int style,detail;
    V up=Y;
    V stem(float t)const{return root+(top-root)*t+curve*(4*t*(1-t));}
    V slope(float t)const{return norm((top-root)+curve*(4-8*t));}
};
void annulated(const Crown& c,float phase){
    float h=c.top.y-c.root.y,g=c.girth;
    int rings=std::max(14,int((c.style==8?len(c.top-c.root):h)*randf(3.21f,4.76f)*(c.style>=15?1.57f:1.f)));
    int sides=c.detail>1?31:c.detail?17:10;
    int steps=c.detail?5:3;
    bool scale=c.style==2;
    float pale=scale?.18f:(c.style==3?.391f:shore==1?.448f:shore==3?.883f:shore>=11&&c.style>=15?.971f:.624f)+.13f*sinf(phase*3.1f);
    V stem=mix({.302f,.219f,.16f},{.739f,.681f,.612f},pale);
    auto girth=[&](float t){
        float root=c.style==3?1.27f:c.style==15?0.f:c.style==16?.57f:.71f;
        return g*(1.025f-.165f*t+root*expf(-19.1f*t)+.18f*powf(sat(t),11.2f)+.037f*sinf(12.5f*t+phase));
    };
    float track=0.f;
    for(int j=0;j<=rings*steps;j++){
        int ring=j/steps,lane=j%steps;
        static constexpr float layers[5]={0.f,.021f,.076f,.318f,.981f};
        static constexpr float shell[5]={.984f,1.036f,1.016f,1.f,1.f};
        static constexpr float tint[5]={.446f,.686f,1.09f,1.f,.949f};
        int band=steps==5?lane:lane==0?0:lane==1?2:4;
        float start=ring+.069f*sinf(.824f*ring+phase),end=ring+1+.069f*sinf(.824f*(ring+1)+phase);
        float mark=(start+(end-start)*layers[band])/rings;
        float r=girth(mark);
        float shade=.833f+.139f*sinf(3.621f*ring+phase)+.133f*sinf(19.f*mark+phase);
        float heel=1.f-.511f*expf(-18.f*mark);
        V color=stem*(heel*tint[band]*shade);
        auto off=count();
        for(int i=0;i<sides;i++){
            float a=float(i)*TAU/sides;
            float t=mark+(.111f*sinf(a+phase)+.044f*sinf(a*3+phase)+.02f*cosf(a*5+phase*2+mark*9))/rings;
            V up=c.slope(t),east=norm(cross(up,Z)),north=cross(east,up);
            float ridge=1.f+.021f*sinf(7*a+4*t)+.011f*cosf(13*a+phase+t*8);
            float ribbon=sinf(a*18+phase*8+.811f*t);
            float fiber=sinf(a*5+phase+3.1f*t);
            V face=east*cosf(a)+north*sinf(a);
            float rim=band==0?-.065f:band==1?-.224f:band==2?.077f:.012f;
            V normal=norm(face+up*rim+(north*cosf(a)-east*sinf(a))*(.089f*fiber+.054f*ribbon));
            V point=c.stem(t)+face*(r*ridge*shell[band]);
            V pigment=color*(1.f+.157f*fiber+.079f*ribbon);
            m.vertices.push_back({point,normal,{a*g,t*h},pigment,Bark});
            if(j){
                unsigned prev=off-sides+i,next=off-sides+(i+1)%sides;
                span(prev,prev+sides,next+sides,next);
            }
        }
        if(lane==0&&mark<.984f){
            int n=std::max(1,int(len(c.stem(mark)-c.stem(track))/std::max(.064f,1.23f*r)));
            for(int i=0;i<n;++i){
                float t=track+(mark-track)*(i+.5f)/n;
                V centre=c.stem(t);
                if(fabsf(centre.x)>23.8f||fabsf(centre.z)>23.8f)continue;
                result.rocks.push_back({centre,{r,r+.047f,r}});
            }
            track=mark;
        }
    }
    // A fan palm carries an armour of cut petiole remnants. Alternate
    // their pitch and leave an open hollow between successive bases.
    int n=c.style==16?0:int(h*(scale?18.8f:3.74f));
    if(c.detail==0)n/=2;
    for(int j=0;j<n;j++){
        float f=(j+.37f)/n;
        float t=scale?.096f+.91f*f:.866f+.14f*f;
        float r=girth(t);
        V d=dir(phase+j*2.39996323f),s=cross(Y,d),p=c.stem(t);
        V tangent=c.slope(t);
        V root=p+d*(r*.901f);
        V apex=root+tangent*(r*(scale?1.816f:1.393f))+d*(r*randf(.498f,1.06f))+s*(r*randf(-.338f,.332f));
        V center=root+tangent*.049f+d*(r*.523f);
        V side=s*(r*(scale?.987f:.661f));
        V a=mix({.353f,.216f,.1f},{.71f,.519f,.329f},randf(.03f,1.f));
        quad(root-tangent*.071f,root+side,apex,center,norm(d+s*.621f),a*.92f,Bark);
        quad(root-tangent*.071f,center,apex,root-side,norm(d-s*.621f),a,Bark);
        if(c.detail>1){
            cylinder(apex,apex-tangent*.068f-d*.05f,.015f,.029f,a*.813f,Fresh,5);
            for(int v=0;v<2;v++){
                V h=center+s*randf(-.052f,.052f);
                cylinder(h,h+d*randf(.008f,.061f)-Y*randf(.076f,.203f),.003f,.0009f,a*.7f,Bark,3);
            }
        }
    }
    if(!c.detail||c.style>=15)return;
    for(int k=0;k<11;k++){
        V h=dir(phase+2.404f*k),s=cross(h,Y);
        V heel=c.stem(.046f)+h*(g*.64f);
        V at=c.root+h*g*randf(1.02f,1.94f);
        at=rootAt(at.x,at.z);
        V col=stem*randf(.299f,.728f);
        quad(at-Y*.015f,at+s*(g*.34f),heel+Y*.114f,heel,norm(h-s*.31f),col,Bark);
        quad(at-Y*.015f,at-s*(g*.21f),heel+Y*.086f,heel,norm(h+s*.31f),col*.73f,Bark);
    }
    for(int k=0;k<29;k++){
        V h=dir(phase+k*2.394f);
        float f=randf(.052f,.074f);
        V base=c.stem(f)+h*(girth(f)*.931f);
        V root=c.root+h*g*randf(1.63f,2.21f);
        V p=rootAt(root.x,root.z)-Y*.04f;
        float r=randf(.0039f,.0141f);
        cylinder(base,p,r,r*.44f,stem*randf(.35f,.7f),Bark,4);
    }
}
void crownFan(V anchor,V direction,float radius,float height,V green,int detail){
    V s=cross(Y,direction),d=norm(direction+Y*height),up=norm(cross(d,s));
    float size=radius*randf(.53f,.68f);
    V elbow=anchor+direction*radius*.231f+Y*(height*.58f*radius);
    V hub=anchor+d*(radius*.577f)+up*radius*.061f;
    cylinder(anchor,elbow,.037f,.022f,green*.784f,Bark,6);
    cylinder(elbow,hub,.022f,.012f,green,Bark,5);
    int parts=detail>1?42:detail?32:21;
    float arc=randf(1.31f,1.717f);
    for(int j=0;j<parts;j++){
        float t=(j+.5f)/parts*2.f-1.f;
        float a=t*arc;
        V ray=s*sinf(a)+d*cosf(a);
        V width=s*cosf(a)-d*sinf(a);
        float length=size*(1.f-.36f*t*t)*randf(.825f,1.091f);
        float fall=length*randf(.08f,.361f);
        V color=green*randf(.813f,1.116f);
        auto off=count();
        constexpr int edges=5;
        for(int k=0;k<=edges;++k){
            float f=float(k)/edges;
            V p=hub+ray*(length*f)+up*(length*.157f*sinf(PI*f))-Y*(fall*f*f*f);
            float w=size*arc/parts*f*(k<4?1.096f:k==4?.759f:.041f);
            V N=norm(up-Y*(height*.22f)+ray*(.36f*f));
            for(int l=-1;l<=1;l++){
                V q=p+width*(w*l)-up*(fabsf(float(l))*w*.58f);
                m.vertices.push_back({q,norm(N+width*(l*.46f)),{.5f+.5f*l,f},color*(.70f+.39f*f),Leaf});
            }
            if(k){
                uint32_t i=off+(k-1)*3;
                span(i,i+3,i+4,i+1);span(i+1,i+4,i+5,i+2);
            }
        }
    }
}
void palmGroup(const Crown& c){
    float phase=randf(0,TAU);
    annulated(c,phase);
    bool lying=c.style==8||c.style==15;
    int lots=lying?25:c.style==14?31:c.style==2?24:c.detail>1?28:c.detail?23:17;
    for(int j=0;j<lots;++j){
        float f=(j+.53f)/lots;
        V d=dir(phase+j*2.39996323f+randf(-.137f,.137f)),s=cross(Y,d);
        // Windward crowns keep a thick skirt of dead fronds until a storm.
        bool skirt=shore>=1&&shore<=7;
        float dry=skirt?sat(1.17f-3.71f*f+.23f*sinf(j*3.1f+phase)):sat(1.017f-4.84f*f+.17f*sinf(j*3.1f+phase));
        V anchor=c.top+Y*((f-.5f)*.32f);
        V green=mix({.115f,.209f,.051f},{.409f,.546f,.168f},sat(.63f*f+randf(-.16f,.376f)));
        V straw=mix({.329f,.281f,.187f},{.661f,.514f,.268f},randf(.28f,.98f));
        // Tan rather than yellow. The light through the leaf adds the warmth.
        if(skirt)straw=mix({.431f,.307f,.223f},{.747f,.549f,.417f},randf(.17f,.97f));
        green=mix(green,straw,c.style==2?.391f*dry:dry);
        if(c.style==2){
            float pitch=(f-.34f)*2.89f+randf(-.21f,.19f);
            crownFan(anchor,d,c.reach*randf(.73f,1.08f),pitch,green,c.detail);
            continue;
        }
        float length=c.reach*randf(.87f,1.13f)*(lying?1.19f:1.f);
        float azimuth=(f-.54f)*1.17f+randf(-.081f,.093f);
        V end=d*(length*(.393f+.635f*sinf(PI*f)))+Y*(length*(azimuth-(skirt?.413f:.292f)*dry));
        float crown=length*(.222f+.083f*sinf(PI*f));
        float arc=length*randf(-.156f,.163f);
        if(c.style==8||c.style==15){
            // The trunk lies on its side. Fronds spread around its axis and
            // the ones underneath are pushed out to the left and right.
            V axis=c.slope(1.f),across=norm(cross(c.up,axis));
            float a=phase+j*2.39996323f,h=cosf(a);
            if(h<.08f)h=.08f+.13f*fabsf(h);
            V spread=norm(c.up*h+across*(1.17f*sinf(a)));
            end=(axis*(.13f+.61f*f)+spread*(.97f-.37f*f))*length;
            crown=length*.061f;arc*=.6f;
            s=norm(cross(axis,spread));
        }
        if(c.style==14&&j<7){
            // A skirt of dead fronds hangs in front of the trunk. The tips
            // rest just above the sand on the side of the camera.
            float a=PI+(j-3)*.417f+randf(-.07f,.07f);
            d={sinf(a),0,cosf(a)};s=cross(Y,d);
            end=d*(length*randf(.77f,.91f))-Y*(length*randf(.89f,1.01f));
            crown=length*randf(.31f,.39f);arc=length*randf(-.08f,.08f);
            green=straw=mix({.607f,.459f,.331f},{.843f,.689f,.531f},randf());dry=1.f;
        }
        V chordColor=mix({.68f,.473f,.19f},green,.637f);
        auto stem=[&](float t){return anchor+end*t+Y*(4*crown*t*(1-t))+s*(arc*t*t);};
        int pieces=c.detail>0?13:7;
        for(int i=0;i<pieces;++i){
            float t=float(i)/pieces,u=float(i+1)/pieces;
            cylinder(stem(t),stem(u),(.044f-.042f*t),(.044f-.042f*u),chordColor,Bark,c.detail?5:3);
        }
        int blades=lying?83:c.detail>1?59:c.detail?40:23;
        float roll=randf(-.172f,.172f);
        for(int i=0;i<blades;++i)for(float sign:{-1.f,1.f}){
            float t=.048f+.942f*(i+randf(.16f,.874f))/blades;
            V tangent=norm(end+Y*(crown*4*(1-2*t))+s*(arc*2*t));
            V side=norm(s+Y*(roll+.183f*sinf(7*t+phase)));
            float drop=(randf(.384f,.97f)*(.82f+.36f*(1.f-f))+.39f*dry)*(c.style==8||c.style==15?.37f:1.f);
            float lengthScale=length*(.086f+.177f*sinf(powf(t,.79f)*PI))*randf(.791f,1.141f)*(lying?.81f:1.f);
            V tip=side*(sign*(.762f-.422f*t))+tangent*(.328f+.366f*t)-Y*drop;
            float g=randf(.754f,1.225f);
            V tone=mix(green*g,straw,sat(dry*.56f+.118f*sinf(3.21f*j+1.6f*t)));
            float width=length*randf(.431f,.655f)/blades*(lying?.79f:c.style==14&&j<7?1.73f:1.f);
            blade(stem(t),tip*lengthScale,Y,norm(tangent+side*randf(-.32f,.32f)),
                  lengthScale*randf(.183f,.331f),width,-.383f,tone,c.detail>1?5:c.detail?3:2,c.detail>1);
        }
    }
    if(c.detail&&c.style!=2)for(int j=0;j<12;++j){
        V d=dir(phase+2.4f*j);
        V p=c.top+d*randf(.184f,.39f)-Y*randf(.13f,.449f);
        cobble(p,{.103f,.137f,.096f},mix({.27f,.32f,.061f},{.64f,.421f,.062f},randf()),Bark,8,.07f);
    }
}
void rootCluster(V p,float size,int count){
    if(shore>=1&&shore<=7){
        // Dense, rounded naupaka bushes with a little dry grass at the foot.
        for(int i=0;i<count;i++){
            V q=p+dir(i*2.4f+randf())*size*sqrtf((i+.5f)/count)*1.07f;
            halfFlower(rootAt(q.x,q.z)-Y*.047f,size*randf(.61f,1.39f),int(randf(6.f,10.4f)),1.01f,.61f);
            V r=q+dir(randf(0,TAU))*.41f;
            shrub(rootAt(r.x,r.z)-Y*.029f,size*randf(.16f,.43f),13,true);
        }
        return;
    }
    for(int i=0;i<count;i++){
        V q=p+dir(i*2.4f+randf())*size*sqrtf((i+.5f)/count)*.98f;
        seaGrape(rootAt(q.x,q.z)-Y*.051f,size*randf(.65f,1.24f));
        for(int j=0;j<2;j++){
            V r=q+dir(randf(0,TAU))*.34f;
            shrub(rootAt(r.x,r.z)-Y*.029f,size*randf(.16f,.51f),13,j==0);
        }
    }
}
// Beach naupaka. Bare stems fork near the top and end in rosettes of
// broad, blunt leaves which tilt up toward the light.
void halfFlower(V p,float size,int stems,float broad=1.f,float spread=1.f){
    float phase=randf(0,TAU);
    V wood{.297f,.262f,.193f};
    for(int i=0;i<stems;i++){
        V out=dir(phase+2.39996f*i+randf(-.31f,.31f));
        float rise=size*randf(.43f,.93f),lean=size*spread*randf(.19f,.79f);
        V foot=p+out*(size*randf(.012f,.071f)),knee=foot+Y*(rise*.46f)+out*(lean*.34f);
        cylinder(foot,knee,.0131f*size,.0104f*size,wood,Bark,6);
        int forks=2+int(randf(0,1.4f));
        for(int j=0;j<forks;j++){
            V side=norm(out*randf(.3f,1.f)+dir(randf(0,TAU))*.83f);
            V top=knee+Y*(rise*randf(.34f,.61f))+side*(lean*randf(.42f,.97f));
            cylinder(knee,top,.0095f*size,.0057f*size,wood,Bark,5);
            int leaves=10+int(randf(0,4.f));
            float turn=randf(0,TAU);
            for(int k=0;k<leaves;k++){
                float t=(k+.5f)/leaves;
                V d=dir(turn+2.39996f*k);
                float l=size*broad*randf(.121f,.173f)*(1.13f-.47f*t);
                V ext=(d*(1.07f-.46f*t)+Y*(-.07f+.79f*t))*l;
                V tone=mix({.137f,.283f,.061f},{.363f,.577f,.149f},sat(.21f+.71f*t+randf(-.2f,.2f)));
                if(t<.12f&&randf()<.23f)tone={.592f,.516f,.158f};
                blade(top-Y*(size*.052f*(1-t)),ext,Y,norm(cross(Y,d)+Y*randf(-.17f,.17f)),l*.13f,l*randf(.247f,.319f),.16f,tone,7,true);
            }
        }
    }
}
void shedPalm(V p,float size,int count){
    for(int j=0;j<count;++j){
        V a=p+dir(randf(0,TAU))*size*sqrtf(randf());
        V rib=dir(randf(0,TAU));float h=randf(.149f,.576f);
        V s=norm(cross(Y,rib));
        V end=a+rib*h;
        V from=rootAt(a.x,a.z)+Y*.006f;
        V ray=rootAt(end.x,end.z)-from+Y*.006f;
        V dead=mix({.366f,.242f,.111f},{.871f,.738f,.518f},randf());
        blade(from,ray,Y,s,randf(.018f,.062f),randf(.008f,.025f),-.382f,dead,6,false);
        if(j%6==0){
            V t=rootAt(a.x,a.z)-Y*.009f;
            shrub(t,randf(.075f,.183f),19,true);
        }
    }
}
// The file contains physical plant locations and dimensions only. Every
// crown, scar, rock and fallen blade is built from the same spatial model.
void stretch(int site){
    shore=site;
    std::ifstream input("assets/islands.txt");
    if(!input)throw std::runtime_error("Missing island locations");
    seed=0x63ac2u+site*0x7e35u;
    std::string line;
    while(std::getline(input,line)){
        if(line.empty()||line[0]=='#')continue;
        std::istringstream read(line);
        int loc,kind,detail;
        float x,z,h,u,v,c,d,s,r;
        if(!(read>>loc>>kind>>x>>z>>h>>u>>v>>c>>d>>s>>r>>detail))
            throw std::runtime_error("Bad island location record");
        if(loc!=site)continue;
        V root=rootAt(x,z);
        switch(kind){
        case 1:case 2:case 3:{
            Crown crown{root-Y*.117f,root+V{u,h,v},{c,0,d},r,s,kind,detail};
            palmGroup(crown);
            if(detail>0)shedPalm(root,randf(.63f,1.121f),detail>1?19:8);
            break;
        }
        case 4:rootCluster(root,h,detail);break;
        case 5:for(int j=0;j<detail;++j){
           V q=root+dir(randf(0,TAU))*sqrtf(randf())*s;
           shrub(rootAt(q.x,q.z)-Y*.031f,h*randf(.41f,1.113f),int(randf(16,39)),true);
        }break;
        case 6:{
           V b=root+V{0,d,0};
           V extent={u,h,v};
           bool anvil=shore==9&&h>.273f&&z< -2.f;
           V color=mix({.212f,.199f,.166f},{.518f,.471f,.394f},randf());
           if(anvil)color=x<4?V{.394f,.329f,.278f}:V{.739f,.693f,.623f};
           if(shore==10&&h>.11f)color=mix({.427f,.359f,.331f},{.763f,.641f,.587f},randf());
           cobble(b,extent,color,Rock,anvil?103:detail,anvil?.123f:.195f);
           if(h>.11f)result.rocks.push_back({b,extent});
           break;
        }
        case 7:shedPalm(root,h,detail);break;
        case 9:halfFlower(root,h,detail,s);break;
        case 12:{
            // The palm that burns through. A rooted stump stays with the
            // scenery. Everything above the break becomes one loose body.
            V top=root+V{u,h,v},bend{c,detail*.001f,d};
            Crown whole{root,top,bend,r,s,1,2};
            float cut=0,above=1;
            for(int k=0;k<24;k++){float t=(cut+above)*.5f;(whole.stem(t).y-root.y<1.f?cut:above)=t;}
            V hinge=whole.stem(cut);
            Crown stump{root-Y*.09f,hinge,bend*(cut*cut),r,s,16,2};
            annulated(stump,1.7f);
            cylinder(hinge-Y*.02f,hinge+whole.slope(cut)*.011f,r*.93f,r*.89f,{.231f,.147f,.083f},Fresh,33,true);
            size_t base=m.vertices.size(),face=m.indices.size();
            V bow=bend*((1.f-cut)*(1.f-cut)),axis=norm(top-hinge),side=norm(bow-axis*dot(bow,axis));
            Crown upper{hinge,top,bow,r*.97f,s,15,2,cross(axis,side)};
            palmGroup(upper);
            cylinder(hinge-upper.slope(0)*.012f,hinge,r*.91f,r*.95f,{.231f,.147f,.083f},Fresh,33,true);
            V centre=(hinge+top)*.5f;
            for(size_t j=base;j<m.vertices.size();j++){Vertex q=m.vertices[j];q.pos=q.pos-centre;result.tree.vertices.push_back(q);}
            for(size_t j=face;j<m.indices.size();j++)result.tree.indices.push_back(m.indices[j]-uint32_t(base));
            m.vertices.resize(base);m.indices.resize(face);
            while(!result.rocks.empty()&&result.rocks.back().center.y>hinge.y)result.rocks.pop_back();
            result.palmLow=hinge;result.palmHigh=top;result.palmMid=centre+bow;
            break;
        }
        case 13:{
            Crown skirt{root-Y*.05f,root+V{u,h,v},{c,0,d},r,s,14,detail};
            palmGroup(skirt);
            result.fernHigh=skirt.top;
            break;
        }
        case 8:{
            V end=rootAt(x+u,z+v)+Y*h;
            size_t base=m.vertices.size();
            Crown fallen{root+Y*.212f,end,{c,-.118f,d},r,s,8,detail};
            palmGroup(fallen);
            for(size_t j=base;j<m.vertices.size();j++){
                V& p=m.vertices[j].pos;
                float floor=strand::bank(p.x,p.z,site)+.013f;
                if(p.y<floor)p.y=floor+(floor-p.y)*.188f;
            }
            break;
        }
        default:throw std::runtime_error("Unknown island species");
        }
    }
    m.wind=true;
    if(m.indices.empty())throw std::runtime_error("Empty island geometry");
}
