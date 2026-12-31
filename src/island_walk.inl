// The camera passes through seven cutaways after the throw. Each
// location has a full solid bank, palm colliders, shrubs and a wind mesh.
void islandWalk(){
    int k=take.now/2;
    unsigned site=k<1184?1:k<1269?2:k<1619?3:k<2015?4:k<2591?5:k<2756?6:7;
    if(site!=view.strand){
        view.strand=site;view.windSlot=groveSlots[site-1];
        beach.changeBank(int(site));
        physics->reset(false,groves[site-1].rocks,nullptr,6);
        drops.clear();std::fill_n(ripples,12,Q{});
        view.lensWet=0;surfaced=-100.f;view.bounce={};
    }
    static constexpr float bearing[]={0,-57.04f,19.5f,47.13f,-84.68f,22.51f,-21.42f,142.41f};
    static constexpr float altitude[]={0,10.22f,12.41f,10.22f,10.22f,10.22f,-8.51f,-1.69f};
    static constexpr float response[]={0,.493f,.543f,.497f,.482f,.366f,.576f,.676f};
    view.sunDir=Path::toward(bearing[site],altitude[site]);
    view.exposure=response[site];
    view.sunRadius=.0061f;view.bloom=1.421f;view.dust=.081f;
    view.solarGain={.962f,.997f,1.08f};
    view.skyGain={1.04f,1.017f,1.041f};
    view.fade=1;view.day=.88f;
    if(site==6){
        view.bloom=.624f;view.day=.051f;
        view.solarGain={.003f,.006f,.009f};view.skyGain={.476f,.501f,.579f};
    }else if(site==7){
        view.day=.471f;view.bloom=1.181f;view.dust=.148f;
        view.fade=std::clamp((3599.f-take.now*.5f)/60.f,0.f,1.f);
        view.skyGain={1.f,.976f,1.04f};
        view.exposure=1.119f;
    }
}
