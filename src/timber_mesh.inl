    // Each half of a bite is the union of the planes reached by the
    // working edge so far. The two sides stay joined along intact fibres.
    static constexpr int sectors=117;
    static constexpr int bands=21;
    Vertex surface(float h,float a,float shell=1,float color=1,float lip=0){
        float f=h/height;
        V e=radial(f,a),along=slopeAt(f);
        float strength=.887f+.107f*sinf(2.206f*a+2.641f*f)+.055f*sinf(a*17.0f+3*f);
        float root=.653f+.347f*sat((h+cut)*2.22f);
        V axis=radial(f,a+tau*.25f);
        V n=norm(e+axis*(.041f*sinf(7*a+.42f)+.037f*cosf(13*a+f))+along*lip);
        V p=trunk(f)+e*(stemRadius(f)*furrow(a,f)*shell);
        return {p,n,{a*r,50.f+h},bark*(root*color*strength),Bark};
    }
    void interval(float a,float b,float shellA=1.f,float shellB=1.f,
                  float colorA=1.f,float colorB=1.f,float lip=0){
        for(int i=0;i<sectors;i++){
            float u=i*tau/sectors,v=(i+1)*tau/sectors;
            auto at=[&](float h,float phi,float scale,float value){
                return surface(h+scarAngle(phi,h/height),phi,scale,value,lip);
            };
            quad(at(a,u,shellA,colorA),at(a,v,shellA,colorA),at(b,v,shellB,colorB),at(b,u,shellB,colorB));
        }
    }
    void band(float a,float b,int ring){
        float tint=1.f+.079f*sinf(23.624f*ring);
        float d=b-a;
        interval(a,a+d*.024f,.987f,1.019f,.591f,.612f,-.417f);
        interval(a+d*.024f,a+d*.064f,1.019f,1.012f,.787f,1.01f,.189f);
        interval(a+d*.064f,a+d*.17f,1.012f,1.002f,tint*1.053f,tint,.064f);
        interval(a+d*.17f,a+d*.95f,1.002f,1.00f,tint,.962f*tint);
        interval(a+d*.95f,b,1.00f,.987f,.943f*tint,.752f,.173f);
    }
    void stem(int first=0,int last=35){
        for(int i=first;i<last;i++){
            float a=height*(.032f+.968f*i/35);
            float b=height*(.032f+.968f*(i+1)/35);
            band(a,b,i);
        }
    }
    void baseTrunk(){
        float lo=-cut-.197f,hi=-.032f*height;
        for(int i=0;i<6;i++)band(lo+(hi-lo)*i/6,lo+(hi-lo)*(i+1)/6,-7+i);
        // Long, fine roots under the flared leading edge.
        for(int i=0;i<101;++i){
            float phi=tau*i/101.f;
            V d=ray(phi);
            float z=rand(.017f,.211f)-cut;
            V p=surface(z,phi).pos;
            V e=p+d*rand(.038f,.143f)-Y*(cut+z+.067f);
            V q=(p+e)*.5f+d*rand(.018f,.043f);
            float size=rand(.0021f,.019f);
            V col=V{.39f,.235f,.127f}*rand(.613f,1.5f);
            limb(p,q,size,size*.754f,col,5,Bark);
            limb(q,e,size*.756f,.001f,col*.78f,5,Bark);
        }
    }
    void notch(int count,float side,bool saw=false){
        float center=saw?cutFraction:0.f;
        float outer=center*height+side*height*(saw?.968f/35:.032f);
        V origin=trunk(center),axis=slopeAt(center);
        float radius=stemRadius(center);
        auto planes=saw?kerfs:bites;
        int all=saw?int(std::size(kerfs)):int(std::size(bites));
        auto face=[&](int i,int j){
            float a=tau*i/sectors,t=j/float(bands);
            V n=radial(center,a);
            float rib=furrow(a,center);
            float grain=.671f*sinf(a*11.0f+.15f)+.449f*sinf(a*26.0f+3*t)+.21f*cosf(7*a);
            float v=0,skew=0;
            V slope{};
            for(int k=0;k<count;k++){
                const auto& m=planes[k];
                float in=t*cosf(a-m.phi),around=t*sinf(a-m.phi);
                float advance=in-m.chord+.035f*t*grain;
                float width=m.span-fabsf(around-.048f*in);
                float depth=sat(advance*4.21f+.334f*t*grain);
                float edge=sat(width*9.1f+.516f*t*grain);
                float amount=depth*edge;
                float tilt=.76f+.24f*cosf(5*around+float(k));
                float lift=m.gap*amount*tilt;
                if(lift<=v)continue;
                v=lift;
                skew=m.rake*around;
                slope=radial(center,m.phi)*(.21f+1.81f*(1.f-depth))+
                    radial(center,m.phi+tau*.25f)*(-1.3f*std::copysign(1.f,around)*(1.f-edge));
            }
            float fibre=1.1f*sinf(a*41.f+13.f*t)+.411f*cosf(a*19.f+58*t);
            float tooth=std::min(v,.013f)*t*(.311f*fibre+.37f*grain);
            if(count==all)v=std::max(.011f+.007f*grain*t,v);
            float y=side*v+tooth+skew*v;
            float tone=.881f+.127f*sinf(t*93.f+.37f*grain)+.106f*sinf(a*31.f)*t;
            V p=n*(rib*radius*t)+axis*y;
            V normal=norm(-side*axis+slope+n*(tooth*17.6f));
            return vert(p,normal,heart*(tone*(1.f-.227f*sat((t-.895f)*11.f))),Fresh);
        };
        std::vector<Vertex> cap((sectors+1)*(bands+1));
        auto at=[&](int i,int j)->Vertex&{return cap[i*(bands+1)+j];};
        for(int i=0;i<=sectors;i++)for(int j=0;j<=bands;j++)at(i,j)=face(i,j);
        for(int i=0;i<sectors;i++){
            auto shell=[&](int k){
                float a=k*tau/sectors;
                Vertex base=surface(center*height,a);
                base.pos=at(k,bands).pos;
                base.uv.y+=dot(axis,base.pos);
                Vertex last=surface(outer+scarAngle(a,outer/height),a,.987f,.921f);
                last.pos=last.pos-origin;
                float dh=dot(axis,last.pos-base.pos);
                float u=std::min(.767f,.021f/(.024f+fabsf(dh)));
                auto ring=[&](float t,float shell,float value){
                    Vertex v=surface(center*height+dot(axis,base.pos)+t*dh,a,shell,value);
                    v.pos=v.pos-origin;
                    return v;
                };
                if(side>0)return std::array<Vertex,5>{base,ring(.31f,1.0f,.97f),ring(.62f,.999f,1.07f),ring(.925f,.993f,1.025f),last};
                // A new leaf scar remains immediately under the axe line.
                return std::array<Vertex,5>{base,ring(u,1.017f,1.106f),ring(u+.026f,.982f,.61f),ring(u+.047f,1.f,1.013f),last};
            };
            auto a=shell(i),b=shell(i+1);
            for(int j=0;j<4;j++)quad(a[j],b[j],b[j+1],a[j+1]);
            if(!count)continue;
            for(int j=0;j<bands;j++){
                auto& p=at(i,j);auto& q=at(i,j+1);auto& s=at(i+1,j+1);auto& t=at(i+1,j);
                float opening=fabsf(dot(axis,p.pos))+fabsf(dot(axis,q.pos))+fabsf(dot(axis,s.pos))+fabsf(dot(axis,t.pos));
                if(opening<.00002f)continue;
                if(!j)tri(p,q,s);
                else quad(p,q,s,t);
            }
        }
        // Raised bundles are generated on the broken rim only.
        Random fiber{1035u+(side>0?633u:0u)+(saw?391u:0u)};
        for(int j=0;j<284&&count>0;j++){
            int i=std::min(sectors-1,int(fiber.rand(0,sectors)));
            V p=at(i,std::min(bands,int(fiber.rand(9,bands+1)))).pos;
            float width=fiber.rand(.00043f,.00239f);
            V e=p+norm(p)*fiber.rand(-.001f,.011f)-side*axis*fiber.rand(.005f,.023f);
            V tone=heart*fiber.rand(.479f,1.17f);
            if(fabsf(dot(axis,p))<.010f)continue;
            limb(p,e,width,.00012f,tone,4,Fresh);
        }
        // Split bundles peel along the grain. A few longer bundles stay
        // attached to the lip of the crosscut until the section detaches.
        if(saw&&count>1){
            int n=std::min(19,5*count);
            for(int j=0;j<n;j++){
                int i=int(fiber.rand(.591f,.976f)*sectors);
                V p=at(i,bands-1).pos;
                if(fabsf(dot(axis,p))<.037f)continue;
                V d=radial(center,tau*i/sectors);
                V lateral=norm(cross(d,axis));
                float a=fiber.rand(.012f,.035f);
                V base=p+axis*(side*.006f);
                V point=p+d*fiber.rand(.029f,.092f)-axis*(side*fiber.rand(.04f,.134f))+lateral*fiber.rand(-.045f,.059f);
                V kink=(base+point)*.5f+d*fiber.rand(.009f,.041f);
                auto part=[&](V u,V v,float thick,float tip){
                    V shade=heart*fiber.rand(.614f,1.119f);
                    auto vert0=[&](V q,float w,float h){return vert(q+lateral*w+d*h,d,shade,Fresh);};
                    quad(vert0(u,-thick,.002f),vert0(u,thick,.002f),vert0(v,tip,0),vert0(v,-tip,0));
                    quad(vert0(u,-thick,.002f),vert0(u,-thick,-.012f),vert0(v,-tip,-.003f),vert0(v,-tip,0));
                    for(int t=0;t<5;t++){
                        float s=fiber.rand(-1,1);
                        limb(u+lateral*(thick*s),v+lateral*(s*tip),.0014f,.00069f,shade*1.044f,4,Fresh);
                    }
                };
                part(base,kink,a,a*.81f);part(kink,point,a*.81f,.001f);
            }
        }
    }
