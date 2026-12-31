// The complete section, its halves and the riven quarters all use a
// common bark surface. Each mesh is centred on its own collider.
inline Mesh firewood(Model m){
    Sculpt s;
    const bool whole=m==PalmSection||m==StubWood;
    const float span=m==StubWood?.331f:1.199f;
    const float sweep=whole?2*pi:m==HalfSection?pi:m==WedgeWood?pi/3.f:pi*.5f;
    const float inset=whole?0.f:m==HalfSection?.0685f:m==WedgeWood?.1031f:.098f;
    const int columns=whole?136:m==HalfSection?79:55;
    constexpr int rows=218;
    constexpr float logRadius=.162f;
    auto at=[=](float u,float v){
        float a=sweep*(u-.5f);
        float wood=9.f*v+.071f*sinf(3*a+5.1f*v)+.033f*cosf(4.541f*v+7*a);
        float crest=powf(.5f+.5f*cosf(2*pi*wood),23.f);
        float lift=.998f+.047f*crest+.016f*sinf(13*a+v*5.31f)+.011f*cosf(32*a-v*2.67f);
        float radius=logRadius*(1.053f-.114f*v-.043f*sinf(4.71f*v+.58f))*lift;
        float tear=.0047f*sinf(a*13.f+v*15.3f)+.0029f*sinf(41*a+.223f*v)+.0091f*cosf(a*5-v*3.67f);
        float h=(v-.5f)*span+tear*powf(fabsf(v-.5f)*2,19);
        return V{radius*sinf(a),h,radius*cosf(a)-inset};
    };
    s.surface(columns,rows,{},{.617f,.581f,.517f},Bark,[&](float u,float v){
        V n=norm(cross(at(u+.0003f,v)-at(u-.0003f,v),at(u,v+.0003f)-at(u,v-.0003f)));
        return std::pair{at(u,v),n};
    });
    for(auto& q:s.mesh.vertices){
        float a=sweep*(q.uv.x-.5f),v=q.uv.y;
        float wood=9*v+.071f*sinf(3*a+5.1f*v)+.033f*cosf(4.541f*v+7*a);
        float band=powf(.5f+.5f*cosf(2*pi*(wood-.042f)),14.f);
        float groove=powf(.5f+.5f*cosf(2*pi*(wood+.033f)),39.f);
        float tone=.974f-.099f*band-.183f*groove+.079f*sinf(23*a+3.1f*v);
        q.color=q.color*tone;
        q.uv={a*logRadius,50.f+q.pos.y};
    }
    auto center=[=](float v){return V{0,(v-.5f)*span,-inset};};
    for(float side:{0.f,1.f}){
        float sign=side==0?-1.f:1.f;
        s.surface(columns,19,{},{.891f,.739f,.553f},Fresh,[&](float u,float v){
            auto p=center(side)*(1-v)+at(u,side)*v;
            float ring=sinf((v+.012f*sinf(u*57.f))*141.f)*.00114f;
            p.y+=ring*v*(1-v);
            return std::pair{p,V{.031f*sinf(28.3f*u),sign,.047f*cosf(41.8f*u)}};
        });
        if(whole)continue;
        float a=sign*.5f*sweep;
        V n={sign*cosf(a),0,-fabsf(sinf(a))};
        s.surface(38,73,{},{.957f,.767f,.583f},Fresh,[&](float u,float v){
            float warp=.0027f*sinf(45.2f*u+.41f*sinf(7.21f*v))+.0015f*sinf(121.71f*u+.671f*v);
            V q=center(v)*(1-u)+at(side,v)*u+n*(warp*sinf(pi*u));
            V tangent={sinf(a),0,cosf(a)};
            return std::pair{q,norm(n+tangent*(warp*27.3f))};
        });
    }
    return std::move(s.mesh);
}
// A thin, flat hand axe with a chipped rim, and a smooth beach cobble.
// Both were shaped by hand from simple rounded solids.
inline Mesh campStone(bool blade){
    Sculpt s;
    auto at=[=](float u,float v){
        float a=2*pi*u,b=(v-.5f)*pi;
        float c=std::max(0.f,cosf(b)),h=sinf(b);
        if(blade){
            float rim=1.f+.051f*sinf(2*a+.7f)+.034f*sinf(3*a+2.3f)+.013f*sinf(7*a+1.9f)+.004f*sinf(17*a+3*sinf(2*a))+.003f*cosf(31*a+.4f);
            float r=powf(c,.41f)*rim;
            float dish=.0021f*sinf(11.f*r*cosf(a)+2.f)*cosf(9.f*r*sinf(a));
            return V{.196f*r*cosf(a),.171f*r*sinf(a)-.012f*r*r*cosf(2*a),.034f*h*(1.f-.17f*r)+dish};
        }
        V d{cosf(a)*c,h,sinf(a)*c};
        float r=1.f+.091f*sinf(2.3f*d.x+1.9f*d.z+.6f)+.067f*sinf(3.7f*d.y-2.6f*d.x)+.039f*sinf(5.9f*d.z+4.3f*d.y+1.1f)
                +.017f*sinf(11.f*d.x-9.f*d.y+4.f*d.z)+.007f*sinf(23.f*d.z+17.f*d.x-13.f*d.y);
        // Two worn faces interrupt the rounded outline.
        r*=1.f-.17f*std::max(0.f,dot(d,norm(V{.61f,.52f,-.59f}))-.71f)-.23f*std::max(0.f,dot(d,norm(V{-.77f,.31f,.55f}))-.66f);
        return V{.203f*d.x*r,.121f*d.y*r+.011f*d.x,.166f*d.z*r};
    };
    s.surface(148,104,{},{1.f,1.f,1.f},Chert,[&](float u,float v){
        V p=at(u,v),n=cross(at(u+.0007f,v)-at(u-.0007f,v),at(u,std::min(1.f,v+.0007f))-at(u,std::max(0.f,v-.0007f)));
        if(len(n)<1e-12f||v<.004f||v>.996f)n=blade?V{0,0,v-.5f}:V{0,v-.5f,0};
        n=norm(n);
        if(dot(n,blade?V{p.x*.05f,p.y*.05f,p.z}:p)<0)n=n*-1.f;
        return std::pair{p,n};
    });
    return std::move(s.mesh);
}
inline Mesh tinderLeaf(){
    Sculpt s;
    auto leaf=[](float u,float v){
        float line=2*v-1,span=std::max(0.f,1.f-line*line);
        float w=2*u-1;
        float x=.045f*w*powf(span,.708f)*(1.12f+.25f*line+.09f*sinf(31*v+u*5));
        float bend=.015f*line*line+.0042f*sinf(7.f*line+.93f*w);
        float cup=.011f*w*w+.011f*line*w;
        return V{x+.008f*sinf(line*2.14f),cup+bend-.003f,v*.172f-.086f};
    };
    s.surface(22,42,{},{.871f,.607f,.391f},Fresh,[&](float u,float v){
        V n=norm(cross(leaf(u,v+.001f)-leaf(u,v-.001f),leaf(u+.001f,v)-leaf(u-.001f,v)));
        return std::pair{leaf(u,v),n};
    });
    for(auto& q:s.mesh.vertices){
        float center=std::abs(q.uv.x-.5f);
        float mid=std::max(0.f,1.f-center*21);
        float veins=powf(std::max(.0f,sinf((q.uv.y-center*.227f)*65.1f)),6.f);
        q.color=q.color*(.881f+.19f*mid+.13f*veins+.098f*sinf(q.uv.y*26.7f+q.uv.x*13.4f));
    }
    return std::move(s.mesh);
}
