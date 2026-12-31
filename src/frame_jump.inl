// A target is a zero-based 60 Hz frame. Only presentation is skipped.
// All fixed steps run, including input, fracture and GPU grain injection.
void seekFrame(int frame){
    if(!take.active)return;
    const int id=take.index;
    frame=std::clamp(frame,0,Take::lengths[id]-1);
    if(take.partial||take.now>2*(frame+1))startTake(id);
    hud.inputFrame=hud.catalog=hud.help=false;
    hud.paused=true;hud.digits.clear();hud.note.clear();
    hud.goal=frame;
    hud.origin=take.now;
    accumulator=0;
}
bool seeking(){
    if(!take.active)return false;
    auto& p=input.pressed;
    if(hud.goal<0&&!hud.inputFrame){
        if(!p['G']||!(input.keys[VK_CONTROL]||p[VK_CONTROL]))return false;
        hud.inputFrame=true;
        hud.help=hud.catalog=false;
        hud.digits.clear();
        return true;
    }
    if(p[VK_ESCAPE]){
        hud.inputFrame=false;hud.goal=-1;
        return true;
    }
    if(hud.inputFrame){
        for(int vk:input.ordered){
            if(vk==VK_BACK){if(!hud.digits.empty())hud.digits.pop_back();continue;}
            if(vk==VK_RETURN){
                if(!hud.digits.empty()&&_wtoi(hud.digits.c_str())<Take::lengths[take.index])
                    seekFrame(_wtoi(hud.digits.c_str()));
                break;
            }
            if(vk>=VK_NUMPAD0&&vk<=VK_NUMPAD9)vk=vk-VK_NUMPAD0+'0';
            if(vk>='0'&&vk<='9'&&hud.digits.size()<5)hud.digits.push_back(wchar_t(vk));
        }
        if(hud.inputFrame)return true;
    }
    const int end=2*(hud.goal+1);
    const auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(42);
    soundListener(view.eye,norm(cross({0,1,0},view.forward)),view.hall,true,view.time);
    // Keep Escape and window messages responsive even on the heaviest shot.
    // Avoid a half frame on cancellation, including when paused mid-frame.
    for(int k=0;k<48&&take.now<end;k++){
        if(take.now%2==0)step();
        step();
        if(std::chrono::steady_clock::now()>=until)break;
    }
    if(take.now>=end){
        hud.goal=-1;
        hud.note.clear();
    }
    return true;
}
void alignFrame(){
    if(!take.active)return;
    if(take.now==0)step();
    if(take.now%2)step();
    accumulator=0;
}

