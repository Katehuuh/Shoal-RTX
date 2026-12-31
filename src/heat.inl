// Combustion follows the current rigid poses. Each short piece stores its
// own heat, remaining fuel and char. Immersion cools the surface rapidly.
struct FuelState {
    struct Piece { float heat=0,fuel=1,carbon=0; };
    std::array<Piece,4> history{};
    std::array<int,4> ids{-1,-1,-1,-1};
    V spark{};
    float age=-1,draft=1,reach=0;
    bool active=false;
    void light(V pos,const int* logs){
        spark=pos;age=0;active=true;history={};draft=1;reach=0;
        for(int j=0;j<4;j++)ids[j]=logs[j];
    }
    void advance(View& view,Physics& physics,Beach& bed,float dt){
        if(!active)return;
        age+=dt;
        view.fuelCount=0;
        auto clamp=[](float x){return std::clamp(x,0.f,1.f);};
        float tinder=clamp(age/.38f)*clamp((62.f-age)/9.63f);
        // A gust initially starves the small flame, then supplies fresh air
        // to the embers. Persistent heat now has to come from the wood.
        float lull=clamp((age-5.17f)/.97f)*clamp((7.89f-age)/.93f);
        tinder*=1-.96f*lull;
        float settle=clamp((age-2.f)*.6f)*clamp((14.f-age)*.26f);
        if(bed.sea(spark.x,spark.z)>spark.y+.036f)tinder=0;
        std::array<V,4> centers,axes;
        std::array<bool,4> okay{};
        for(int j=0;j<4;j++){
            Q q{};
            if(!physics.body(ids[j],centers[j],&q))continue;
            okay[j]=true;
            XMStoreFloat3(&axes[j],XMVector3Rotate(XMVectorSet(0,1,0,0),XMLoadFloat4(&q)));
        }
        float maximum=tinder;
        for(int j=0;j<4;j++){
            if(!okay[j])continue;
            Piece& piece=history[j];V center=centers[j],axis=axes[j];
            float offset=std::clamp(dot(spark-center,axis),-.584f,.584f);
            V start=center+axis*offset;
            float proximity=clamp((.361f-len(start-spark))/.196f);
            float incoming=tinder*proximity;
            for(int k=0;k<4;k++)if(j!=k&&okay[k]){
                // Distance between finite centre lines, so crossed logs
                // exchange heat even when their centres are far apart.
                V r=center-centers[k];
                float cosine=dot(axis,axes[k]),du=dot(axis,r),dv=dot(axes[k],r);
                float s=std::clamp((cosine*dv-du)/std::max(.001f,1.f-cosine*cosine),-.681f,.681f);
                float t=std::clamp(dv+cosine*s,-.681f,.681f);
                s=std::clamp(t*cosine-du,-.681f,.681f);
                float gap=len(r+axis*s-axes[k]*t);
                incoming+=history[k].heat*.784f*clamp((.582f-gap)/.314f);
            }
            float immersion=clamp((bed.sea(center.x,center.z)-center.y+.056f)/.183f);
            float target=clamp(incoming+.936f*clamp((piece.heat-.242f)*2.117f))*clamp(2.71f*piece.fuel);
            piece.heat=clamp(piece.heat+dt*((target-piece.heat)*.267f-immersion*2.9f));
            piece.carbon=clamp(piece.carbon+dt*piece.heat*.091f);
            piece.fuel=clamp(piece.fuel-dt*piece.heat*.0131f);
            maximum=std::max(maximum,piece.heat);
            float spread=.041f+piece.carbon*.246f;
            V a=center+axis*std::max(-.592f,offset*(1-piece.carbon)-spread);
            V b=center+axis*std::min(.592f,offset*(1-piece.carbon)+spread);
            auto& lane=view.fuel[view.fuelCount++];
            lane.a={a.x,a.y,a.z,.052f+.095f*piece.heat};
            lane.b={b.x,b.y,b.z,piece.heat*.876f*draft};
            lane.state={piece.carbon,piece.fuel,immersion,reach};
        }
        view.fire=spark;view.heat=.758f*maximum;
        view.hotA={spark.x,spark.y+.031f,spark.z,(.087f+tinder*.062f)*(1.f+1.3f*std::max(0.f,draft-1.f))};
        view.hotB={spark.x+.05f,spark.y+.054f,spark.z+.077f,tinder*(1.f-.476f*settle)};
        view.charAmount=clamp(age/21.f);
    }
};
FuelState burn;
void firelight(){
    // Small airborne cinders are additional geometry in the depth-tested
    // particle pass. The flame itself is a participating medium.
    if(view.hotB.w<=.017f&&view.fuelCount==0)return;
    V a{view.hotA.x,view.hotA.y,view.hotA.z},b{view.hotB.x,view.hotB.y,view.hotB.z};
    float t=view.time;
    for(int k=0;k<129;k++){
        float f=k*.61803398875f;f-=floorf(f);
        float age=.838f*f+t*(1.12f+.41f*sinf(k*17.f));
        age-=floorf(age);
        float magnitude=view.hotB.w;
        V p=a+(b-a)*f+view.heatBend*(4*f*(1-f));
        if(view.fuelCount&&k%3){
            auto& fuel=view.fuel[k%view.fuelCount];
            V left={fuel.a.x,fuel.a.y,fuel.a.z},right={fuel.b.x,fuel.b.y,fuel.b.z};
            p=left+(right-left)*f;magnitude=fuel.b.w;
        }
        if(magnitude<.075f||f>magnitude*.817f)continue;
        float life=1-age;
        V jitter{.071f*sinf(k*.789f+t*3.2f),.021f*f,.085f*cosf(k*2.411f-t*1.12f)};
        p=p+jitter+V{age*(.28f+.153f*sinf(k)),age*(.57f+.74f*f),age*.17f*cosf(k*.22f)};
        float size=.003f+.008f*life*life;
        particles.push_back({p,size,{3.812f,1.455f,.189f,life*life*magnitude}});
    }
}
