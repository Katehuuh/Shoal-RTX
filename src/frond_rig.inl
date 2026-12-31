// Twenty-six flexible petioles with fixed-length links. The leaflets
// follow the local rotation of the supporting link, including on landing.
void Camp::flexCrown(V top,float dt){
    for(auto& branch:fronds){
        auto& p=branch.x;
        auto& prev=branch.previous;
        auto& bind=branch.rest;
        if(!shaped){
            for(int i=0;i<15;i++)prev[i]=p[i]=top+rotate(bind[i],angle);
        }
        p[0]=top+rotate(bind[0],angle);
        for(int i=1;i<15;i++){
            float t=i/14.f;
            V target=top+rotate(bind[i],angle);
            V vel=(p[i]-prev[i])*std::max(.41f,1-7.66f*dt);
            prev[i]=p[i];
            float stiffness=144.f-103.f*t;
            V accel=(target-p[i])*stiffness-Y*(3.52f*t);
            p[i]=p[i]+vel+accel*(dt*dt);
        }
        for(int sweep=0;sweep<6;sweep++){
            for(int j=0;j<14;j++){
                int i=(sweep&1)?14-j:1+j;
                V edge=p[i]-p[i-1];
                float rest=len(bind[i]-bind[i-1]);
                V correction=edge*(1.f-rest/std::max(.00001f,len(edge)));
                float ratio=i==1?1.f:.513f;
                p[i]=p[i]-correction*ratio;
                p[i-1]=p[i-1]+correction*(1.f-ratio);
            }
            for(int i=1;i<15;i++){
                float floor=bed->ground(p[i].x,p[i].z)+.068f;
                if(p[i].y<floor){
                    p[i].y=floor;
                    // Deaden horizontal motion by contact friction.
                    prev[i]=prev[i]+(p[i]-prev[i])*.413f;
                    prev[i].y=std::min(prev[i].y,floor);
                }
            }
        }
    }
    shaped=true;
    ++frondVersion;
}
void Camp::canopyData(View& v){
    if(crownBase.empty())return;
    if(shaped&&loadedVersion!=frondVersion){
        V top=stemAt(1);
        for(auto& branch:fronds){
            for(int i=0;i<14;i++){
                const auto& bind=branch.rest;
                V a=bind[i],b=bind[i+1];
                V c=rotate(branch.x[i]-top,-angle);
                V d=rotate(branch.x[i+1]-top,-angle);
                V from=norm(b-a),to=norm(d-c);
                V axis=cross(from,to);
                float k=1.f/std::max(.01f,1.f+dot(from,to));
                auto turn=[&](V x){
                    V delta=cross(axis,x);
                    return x+delta+cross(axis,delta)*k;
                };
                for(auto j:branch.bound[i]){
                    auto& src=crownBase[j];
                    auto& dst=crownShape[j];
                    V q=c+turn(src.pos-a);
                    V n=turn(src.normal);
                    V world=top+rotate(q,angle);
                    if(world.y<top.y+.957f){
                        float floor=bed->ground(world.x,world.z)+.013f;
                        if(world.y<floor){
                            // The flexible blade curls back off the sand.
                            float bend=std::min(1.f,(floor-world.y)*4.7f);
                            world.y=floor+.145f*(floor-world.y);
                            q=rotate(world-top,-angle);
                            n=norm(n+rotate(Y,-angle)*bend);
                        }
                    }
                    dst.pos=q;dst.normal=n;
                }
            }
        }
        loadedVersion=frondVersion;
    }
    v.fabricSlot=crown;v.fabricVersion=0x80000000u|frondVersion;
    v.fabric=shaped?&crownShape:&crownBase;
}

