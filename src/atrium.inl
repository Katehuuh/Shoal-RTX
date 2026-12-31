
// Architectural props are in the atrium's local coordinate frame.
void lathe(V center, std::initializer_list<V2> profile, V col,Material material,int sides){
    auto start=count();
    int j=0;
    for(V2 section:profile){
        for(int k=0;k<sides;k++){
            float a=TAU*k/sides;
            V d=dir(a);
            m.vertices.push_back({center+d*section.x+Y*section.y,d,{k/float(sides),section.y},col,material});
            if(j){
                auto L=start+(j-1)*sides+k,R=start+(j-1)*sides+(k+1)%sides;
                span(L,L+sides,R+sides,R);
            }
        }
        j++;
    }
    for(int y=0;y<j;y++)for(int x=0;x<sides;x++){
        uint32_t base=start+y*sides;
        V a=m.vertices[start+std::max(y-1,0)*sides+x].pos,b=m.vertices[start+std::min(j-1,y+1)*sides+x].pos;
        V d=norm(cross(b-a,m.vertices[base+(x+1)%sides].pos-m.vertices[base+(x+sides-1)%sides].pos));
        m.vertices[base+x].normal=d;
    }
}
void ironRing(V p,V U,V W,float majorA,float majorB,float wire,V tint,int segments=16){
    auto begin=count();
    V axis=norm(cross(U,W));
    for(int k=0;k<segments;k++)for(int j=0;j<7;j++){
        float a=k*TAU/segments,b=j*TAU/7;
        V r=norm(U*cosf(a)/majorA+W*sinf(a)/majorB),n=r*cosf(b)+axis*sinf(b);
        m.vertices.push_back({p+U*(cosf(a)*majorA)+W*(sinf(a)*majorB)+n*wire,n,{a,b},tint,Metal});
        auto k0=begin+k*7+j,k1=begin+(k+1)%segments*7+j;
        span(k0,k1,begin+(k+1)%segments*7+(j+1)%7,begin+k*7+(j+1)%7);
    }
}
void chandelier(V center,float side){
    V steel={.71f,.633f,.507f},iron={.553f,.484f,.392f};
    V hook=center+Y*2.67f;
    cylinder(hook+X*(side*.85f),hook-X*(side*.14f),.055f,.036f,iron,Metal,12,true);
    cylinder(hook+X*(side*.81f)-Y*.36f,hook+X*(side*.18f),.046f,.024f,steel,Metal,10);
    lathe(center,{{.004f,-.41f},{.082f,-.36f},{.125f,-.25f},{.194f,-.21f},{.284f,-.13f},{.327f,-.022f},{.33f,.027f},
        {.374f,.061f},{.389f,.109f},{.37f,.143f},{.347f,.149f},{.337f,.128f},{.294f,.079f},{.231f,.033f},{.103f,-.004f},{.002f,-.013f}},iron,Metal,54);
    for(float y:{.0f,.039f,.078f,.130f})ironRing(center+Y*y,X,Z,.332f+.3f*y,.332f+.3f*y,.008f,steel,44);
    ironRing(center-Y*.37f,X,Y,.063f,.085f,.018f,steel);
    for(int k=0;k<3;k++){
        V D=dir(k*TAU/3+.21f),R=cross(Y,D);
        V end=center+D*.358f+Y*.136f,pivot=hook-Y*.307f;
        ironRing(end,R,Y,.058f,.082f,.011f,steel);
        V u=norm(pivot-end);
        for(int j=0;j<35;j++){
            float t=(j+.57f)/35;
            V v=norm(j%2?cross(R,u):R);
            ironRing(mix(end,pivot,t),v,u,.021f,.043f,.0074f,steel,12);
        }
    }
    for(int j=0;j<5;j++)ironRing(hook-Y*(.069f*j),j%2?X:Z,Y,.031f,.051f,.008f,iron);
}
void urn(V p,float size){
    uint32_t first=count();
    V ivory{.406f,.333f,.366f},slate{.345f,.267f,.283f};
    lathe(p,{{.251f,.002f},{.26f,.034f},{.22f,.095f},{.126f,.123f},{.102f,.254f},{.16f,.32f},{.223f,.33f},
        {.355f,.439f},{.377f,.553f},{.349f,.649f},{.411f,.673f},{.415f,.716f},{.357f,.731f},{.345f,.701f},{.338f,.659f}},ivory,Stone,40);
    for(int j=0;j<39;j++){
        V d=dir(j*TAU/39);
        cylinder(p+d*.226f+Y*.345f,p+d*.371f+Y*.539f,.0095f,.024f,ivory*.86f,Stone,7);
    }
    for(float y:{.6f,.63f,.658f})cylinder(p+Y*y,p+Y*(y+.017f),.374f,.373f,slate,Stone,42);
    cylinder(p+Y*.642f,p+Y*.676f,.352f,.35f,{.108f,.073f,.053f},Stone,36,true);
    for(int j=0;j<145;j++){
        float a=j*2.4f;
        V d=dir(a),l=cross(d,Y);
        float s=sqrtf((j+.5f)/145);
        V stem=p+d*.274f*s+Y*.68f;
        float len=randf(.132f,.26f);
        V v=d*(s*len)+Y*(len*(1.f-s*1.03f));
        V tint=mix({.046f,.165f,.059f},{.18f,.455f,.095f},randf());
        blade(stem,v,Y,l,.063f,len*.167f,-.16f,tint,6);
        if(j%5==1){
            V head=stem+d*.039f+Y*(.174f+randf(0,.086f));
            cylinder(stem,head,.0028f,.0022f,tint,Bark,4);
            for(int k=0;k<6;k++){
                V a=dir(k*1.047f+.37f*j);
                blade(head,a*.057f+Y*.021f,Y,cross(a,Y),.008f,.019f,.23f,j%2?V{.89f,.086f,.021f}:V{.997f,.61f,.014f},4);
            }
            cobble(head+Y*.013f,{.015f,.013f,.015f},{.995f,.427f,.01f},Leaf,6);
        }
    }
    for(auto i=first;i<count();i++)m.vertices[i].pos=p+(m.vertices[i].pos-p)*size;
}
// The front valances have genuine pleats and a weighted hem. The tangent
// follows the sag, keeping the woven design attached to the cloth.
void curtain(float side,float z,float width,V tint,float phase,int uCount=196,int vCount=38){
    uint32_t first=count();
    auto pattern=[&](float u,float v){
        float sag=sinf(TAU*.5f*u);
        float a=u*TAU*(6.78f+.16f*sinf(z))+.091f*sinf(9.f*v+u*7.8f)+phase;
        float crease=cosf(a+.74f*sinf(a*.38f+.5f*v));
        float folds=.081f*crease+.028f*sinf(2*a+.61f*v)+.013f*cosf(3.1f*a+v);
        float y=.049f+3.49f*v;
        float hang=.052f*cosf(5*u+.44f)*sag+.012f*cosf(a)*(1-v);
        return V{side*(2.734f+folds*(1.09f-.38f*v)+.10f*(.67f-v)*sag+.025f*sinf(3.5f*u+7*v)),y+hang,z+width*(u-.5f)+.037f*sinf(3*v+phase)*sag};
    };
    for(int j=0;j<=vCount;j++)for(int i=0;i<=uCount;i++){
        float u=float(i)/uCount,v=float(j)/vCount;
        V p=pattern(u,v),U=pattern(u+.001f,v)-pattern(u-.001f,v),H=pattern(u,v+.002f)-pattern(u,v-.002f);
        V n=norm(cross(U,H))*side;
        m.vertices.push_back({p,n,{(u-.5f)*width,(v-.5f)*3.49f},tint,Brocade});
        auto k=first+j*(uCount+1)+i;
        if(j*i)span(k-uCount-2,k-uCount-1,k,k-1);
    }
    cylinder({2.71f*side,3.588f,z-width*.537f},{2.71f*side,3.588f,z+width*.537f},.036f,.036f,brass,Metal,12,true);
    for(int i=0;i<=21;i++){
        V h=pattern(float(i)/21,1);
        ironRing(h+Y*.036f,X,Y,.046f,.072f,.0095f,brass,12);
    }
}
// Individual heart-shaped ivy leaves with a folded midrib. Growth follows
// the edge of a stone capital, then trails onto the paving.
void vine(V root,float side,float height,int vines,float spread){
    for(int k=0;k<vines;k++){
        float offset=randf(-spread,spread),phase=randf(0,TAU);
        float drop=height*randf(.54f,1);
        int pieces=int(drop*16);
        V old=root+V{0,drop,offset};
        for(int j=0;j<pieces;j++){
            float f=float(j+1)/pieces;
            float dx=.091f*sinf(5*f+phase)+.059f*cosf(9*f)+.168f*f*f;
            V stem=root+V{side*dx,(1-f)*drop,offset+.096f*sinf(8*f+phase)};
            cylinder(old,stem,.0067f*(1-.5f*f),.006f*(1-.55f*f),{.285f,.245f,.105f},Bark,5);
            old=stem;
            for(int leaf=0;leaf<2;leaf++){
                float a=randf(-1.22f,1.22f)+.54f*(leaf*2-1);
                V D=V{side*cosf(a),0,sinf(a)};
                V H=cross(Y,D);
                V start=stem+D*randf(.036f,.093f);
                V n=norm(Y*randf(.43f,1)+D*randf(.24f,1));
                V stemDir=norm(cross(H,n));
                cylinder(stem,start,.0029f,.0017f,{.226f,.245f,.101f},Bark,4);
                float size=randf(.093f,.184f)*(1-.32f*f);
                V shade=mix({.061f,.123f,.045f},{.416f,.529f,.224f},randf(.11f,.99f));
                uint32_t base=count();
                for(int r=0;r<=7;r++){
                    float y=float(r)/7;
                    float l=(r==0?.044f:r==1?.68f:r==2?.67f:r==3?.51f:r==4?.59f:r==5?.27f:r==6?.17f:.003f);
                    for(int i=-1;i<=1;i++){
                        V loc=start+(stemDir*y+H*(i*l)+n*(.195f*sinf(3.3f*y)+.037f*abs(i)-.23f*y*y))*size;
                        V N=norm(n+stemDir*(y-.42f)-H*(i*.185f));
                        m.vertices.push_back({loc,N,{.5f+.5f*i,y},shade*(i==0?1.14f:1.f),Leaf});
                        uint32_t p=base+3*r+i+1;
                        if(i!=-1&&r)span(p-4,p-3,p,p-1);
                    }
                }
            }
        }
    }
}
void drapes(){
    for(auto& vertex:m.vertices){
        unsigned index=(vertex.mat&127u)-32u;
        auto& p=vertex.pos;
        if((index==29||index==30)&&p.y<3.86f&&fabsf(p.x)>2.24f&&fabsf(p.z)<8.05f){
            float d=std::clamp((3.86f-p.y)*3,0.f,1.f);
            p.x+=copysignf(std::max(.0f,2.973f-fabsf(p.x))*d,p.x);
        }
    }
    V ruby{.485f,.113f,.124f},fern{.102f,.311f,.103f},indigo{.105f,.122f,.318f};
    for(float side:{-1.f,1.f}){
        curtain(side,-6.223f,3.366f,side<0?indigo:ruby,-.46f);
        if(side>0)curtain(side,-2.163f,3.449f,fern,.53f);
        curtain(side,1.878f,3.43f,fern,-1.34f);
        curtain(side,5.884f,3.377f,side<0?ruby:indigo,.92f);
    }
    vine({-2.53f,.028f,-.134f},1,2.14f,13,.306f);
    vine({2.53f,.028f,-4.24f},-1,2.13f,11,.316f);
}
void gallery(){
    drapes();
    chandelier({-2.01f,1.28f,-.14f},-1);
    chandelier({2.01f,1.28f,-4.24f},1);
    for(float s:{-1.f,1.f}){
        for(float z:{3.98f,-4.26f,7.88f,-7.3f}){
            urn({s*2.07f,0,z},z==3.98f?1.f:.89f);
        }
    }
    V t{4.66f,0,1.76f};
    V rim={.496f,.424f,.331f};
    lathe(t,{{.615f,0},{.631f,.113f},{.442f,.199f},{.405f,.298f},{.363f,.559f},{.437f,.617f},{.505f,.668f},
        {.49f,.74f},{.755f,.92f},{.809f,.947f},{.843f,1.021f},{.809f,1.101f},{.784f,1.24f},{.88f,1.27f},{.91f,1.33f},
        {.779f,1.36f},{.706f,1.315f},{.664f,1.187f},{.512f,1.112f},{.014f,1.093f}},rim,Stone,8);
    for(int k=0;k<8;k++){
        V d=dir(TAU*(k+.5f)/8),l=cross(Y,d);
        for(int s=-2;s<=2;s++)ironRing(t+d*.732f+Y*1.18f+l*(s*.105f),l,Y,.049f,.059f,.008f,brass);
    }
    for(auto line:std::array<V2,9>{{{.640f,.106f},{.427f,.587f},{.511f,.670f},{.819f,.969f},{.854f,1.015f},{.802f,1.111f},{.805f,1.232f},{.91f,1.295f},{.793f,1.341f}}}){
        lathe(t,{{line.x-.018f,line.y-.029f},{line.x+.016f,line.y-.015f},{line.x+.019f,line.y+.012f},{line.x-.012f,line.y+.036f}},rim*.806f,Stone,8);
    }
}
void testRail(){
    // A sliding test rail on an upper arcade.
    V p={-2.66f,10.36f,-.37f};
    cylinder(p-X*.55f,p+X*2.3f+Y*.43f,.064f,.056f,iron,Metal,26,true);
    cylinder(p+X*2.3f+Y*.43f,p+X*2.63f+Y*.48f,.128f,.004f,{.87f,.88f,.927f},Metal,26,true);
}
