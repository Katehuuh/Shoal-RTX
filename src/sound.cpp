#include "shared.h"
#include <windows.h>
#include <mmsystem.h>
#include <array>
#include <atomic>
#include <thread>
#include <mutex>

namespace shoal {
namespace {
constexpr int rate=48000, frames=480, blocks=4;
constexpr float tau=6.28318530718f, rad=tau/rate;
float saturate(float n){return std::clamp(n,0.f,1.f);}
struct Listener { V eye{},right{1,0,0}; bool hall=false,mute=true; float time=0; };
struct Hit { V p; float speed; int kind; };
struct Bus {
    Listener listener{};
    Ambience around{};
    Hit hits[24]{};
    int count=0;
};
Bus bus;
std::mutex busLock;
std::atomic_bool exiting=false;
std::thread audioThread;

struct Random {
    uint32_t bits=0xab336f81u;
    float noise(){
        bits^=bits<<13; bits^=bits>>17; bits^=bits<<5;
        return float(bits>>8u)*(1.f/8388608.f)-1.f;
    }
};
struct Tone {
    float x=0,y=0,c=0,s=0;
    void start(float freq){
        x=1;y=0;c=cosf(freq*rad);s=sinf(freq*rad);
    }
    float next(){
        float z=x*c-y*s; y=y*c+x*s; x=z;
        return y;
    }
};
// Damped modes of one kind of object: base pitch, its spread, two overtones,
// ringing time, share of contact noise and loudness.
struct Timbre { float base,spread,second,third,ring,noise,gain; };
constexpr Timbre timbres[]={
    {205,120,2.61f,5.18f,.065f,.39f,.28f},{79,27,2.61f,5.18f,.24f,0,.48f},{2350,890,2.77f,5.43f,.137f,.17f,.15f},
    {318,121,2.41f,4.17f,.083f,.31f,.31f},{59,13,1.73f,2.9f,.094f,.83f,.41f},{611,263,2.93f,5.67f,.49f,.13f,.19f},
    {437,171,1.93f,3.37f,.061f,.29f,.22f},{3150,1300,1.87f,3.11f,.23f,.94f,.33f},{743,287,2.23f,4.61f,.14f,.23f,.21f},
    {47,13,1.57f,2.39f,.67f,.9f,.47f},{171,49,2.17f,4.7f,.19f,.93f,.63f}};
struct Voice {
    bool liquid{};
    int kind=0;
    float wait=0,shaped=0;
    float volume=0,left=0,right=0,age=0,decay=0;
    float band=0,air=0,phase=0,sweep=0;
    Tone body{},ring{},edge{};
    void trigger(Hit hit,Listener listener,Random& rng) {
        V delta=hit.p-listener.eye;
        float dist=len(delta);
        float pan=std::clamp(dot(delta,listener.right)/std::max(.35f,dist),-.95f,.95f);
        left=sqrtf(.5f-.5f*pan); right=sqrtf(.5f+.5f*pan);
        float power=saturate(hit.speed*.074f);
        liquid=hit.kind==WaterSound;kind=std::clamp(hit.kind,0,10);wait=shaped=0;
        const Timbre& make=timbres[kind];
        age=0; air=band=phase=0;
        volume=make.gain*sqrtf(power)/(1+(kind==BoomSound?.007f:.12f)*dist);
        float base=make.base+make.spread*rng.noise();
        body.start(base);
        ring.start(std::min(17000.f,base*(make.second+.3f*rng.noise())));
        edge.start(std::min(18500.f,base*(make.third+.6f*rng.noise())));
        sweep=rad*(539.f+185.f*rng.noise());
        float duration=make.ring+power*(liquid?.44f:make.ring*2.3f+.07f);
        decay=expf(-6.f/(duration*rate));
    }
    float next(float noise) {
        if(wait>0){wait-=1.f/rate;return 0;}
        age+=1.f/rate;
        volume*=decay;
        if(liquid){
            air+=.41f*(noise-air);
            band+=.058f*(noise-band);
            float wetAir=(air-band)*1.8f+band;
            // Decaying pressure pulse and a rising air-bubble resonance.
            phase+=sweep*(1.f+age*2.9f);
            float bubble=sinf(phase)*.135f*(1.f+.42f*sinf(age*236.f));
            float thunk=body.next()*saturate(1-age*14.f)*.55f;
            return (wetAir+bubble+thunk)*saturate(age*143.f)*volume;
        }
        // Damped, inharmonic modes of a hard object on a resonant floor.
        const Timbre& make=timbres[kind];
        if(kind==SandSound){
            // A soft thud: dull noise with hardly any pitch.
            shaped+=.071f*(noise-shaped);
            return (shaped*2.9f+.31f*body.next())*volume*saturate(age*390.f);
        }
        if(kind==BoomSound){
            // A whole building: a slow, dull blow without a clear pitch.
            shaped+=.021f*(noise-shaped);
            return (shaped*6.7f+.83f*body.next()+.27f*ring.next())*volume*saturate(age*97.f);
        }
        if(kind==CrackSound){
            // Fibres of a trunk tear one after the other.
            shaped+=.29f*(noise-shaped);
            float tear=sinf(age*211.f+3.7f*sinf(age*83.f))>.37f?1.f:.13f;
            return (noise*saturate(1.f-age*43.f)+shaped*1.9f*tear+.43f*body.next())*volume*saturate(age*1300.f);
        }
        if(kind==ShatterSound){
            shaped+=.37f*(noise-shaped);
            float crash=(noise-shaped)*saturate(1.f-age*8.3f);
            return (crash*.93f+.17f*body.next()+.13f*ring.next())*volume*saturate(age*2900.f);
        }
        float tap=(noise*make.noise+edge.next()*.25f)*saturate(1.f-age*72.f);
        return (tap+.74f*body.next()+.40f*ring.next())*volume*saturate(age*1750.f);
    }
};
struct Wind {
    float low=0,mid=0,hiss=0,roar=0,flutter=0;
    float next(float n,float airy,float wash,float bass){
        low+=.005f*(n-low);
        mid+=.069f*(n-mid);
        hiss+=.59f*(n-hiss);
        roar+=.023f*(n-roar);
        flutter+=.00062f*(n-flutter);
        return (low*airy+(roar-low)*bass+(mid-roar)*wash+(hiss-mid)*wash*.29f)*
                (1.f+flutter*3.f);
    }
};
template<int size> struct Echo {
    float data[size]{};
    int pos=0;
    float damped=0;
    float next(float input,float decay) {
        float old=data[pos];
        damped+=.27f*(old-damped);
        data[pos]=input+damped*decay;
        if(++pos==size) pos=0;
        return old;
    }
};
struct Mixer {
    Random rng;
    Voice voices[54]{};
    Ambience aura{};
    float pop=0,popDecay=0,popTone=0,popBand=0,ember=0,hissA=0,hissB=0,muffleL=0,muffleR=0,bubble=0,breath=0,leafA=0,leafB=0,groan=0;
    Wind leftWind{},rightWind{},centerWind{};
    Echo<1951> a;
    Echo<2371> b;
    Echo<3557> c;
    Echo<4507> d;
    float volume=0,room=0,surf=0,air=0,low=0,t=0;
    float chirp=-7.f,phase=0,callSide=.6f;
    float bird(){
        chirp+=1.f/rate;
        if(chirp<0) return 0;
        if(chirp>.58f) {chirp=-9.f-4.f*rng.noise();callSide=.50f+.30f*rng.noise();return 0;}
        float x=chirp<.26f?chirp:chirp-.35f;
        if(x<0||x>.22f) return 0;
        float env=std::max(0.f,sinf(x*14.27997f));
        phase+=rad*((chirp<.26f?2240.f:1820.f)+env*605.f-x*2470.f+52.f*sinf(x*127.f));
        if(phase>tau) phase-=tau;
        return (sinf(phase)+.28f*sinf(phase*2.02f))*env*env*.012f;
    }
    int16_t pcm(float v) {
        float y=v*volume;
        return int16_t(30000.f*y/sqrtf(1+y*y));
    }
    Voice& idle(){Voice* q=&voices[0];for(auto& v:voices)if(v.volume<q->volume)q=&v;return *q;}
    // Crackling wood: dry pops of random strength over a low flutter.
    float fireSound(float n){
        if(aura.fire<.004f&&pop<.0005f)return 0;
        float chance=.5f+.5f*rng.noise();
        if(chance<aura.fire*17.f/rate){pop=.09f+.41f*powf(.5f+.5f*rng.noise(),3.f);popDecay=expf(-1.f/(rate*(.0011f+.0047f*(.5f+.5f*rng.noise()))));popTone=.23f+.6f*(.5f+.5f*rng.noise());}
        pop*=popDecay;popBand+=popTone*(n-popBand);ember+=.0091f*(n-ember);
        return pop*popBand*1.7f+ember*aura.fire*.59f*(.8f+.2f*sinf(t*13.f));
    }
    // Wind in many leaves, and the groan of a leaning trunk.
    float treeSound(float n){
        if(aura.gust+aura.creak<.004f)return 0;
        leafA+=.47f*(n-leafA);leafB+=.11f*(n-leafB);
        groan+=rad*(83.f+31.f*sinf(t*1.9f)+57.f*aura.creak);if(groan>tau)groan-=tau;
        float rub=powf(.5f+.5f*sinf(groan),7.f)-.21f;
        return (leafA-leafB)*(.047f*aura.gust+.083f*aura.creak)+rub*(.7f+.6f*n)*.057f*aura.creak;
    }
    float pourSound(float n){
        float level=aura.sand+aura.pour;
        if(level<.004f)return 0;
        hissA+=.61f*(n-hissA);hissB+=(.13f+.05f*aura.sand)*(n-hissB);
        return (hissA-hissB)*(.105f*aura.sand+.071f*aura.pour);
    }
    void mix(int16_t* out,int frames=shoal::frames){
        Bus current;
        {std::lock_guard lock(busLock);current=bus;bus.count=0;}
        auto state=current.listener;
        if(!state.mute) for(int i=0;i<current.count;++i){
            auto& hit=current.hits[i];
            Voice* quiet=&idle();
            if(quiet->volume<.025f) quiet->trigger(hit,state,rng);
            if(hit.kind==ShatterSound)for(int k=0;k<11;k++){
                // Splinters ring one after the other as they land.
                Voice& chip=idle();
                if(chip.volume>.02f)break;
                chip.trigger({hit.p,hit.speed*(.13f+.3f*fabsf(rng.noise())),GlassSound},state,rng);
                chip.wait=.03f+.61f*fabsf(rng.noise());
            }
        }
        t+=float(frames)/rate;
        const Ambience goal=state.mute?Ambience{}:current.around;
        auto follow=[](float& a,float b){a+=(b-a)*.13f;};
        follow(aura.fire,goal.fire);follow(aura.sand,goal.sand);follow(aura.pour,goal.pour);follow(aura.under,goal.under);follow(aura.storm,goal.storm);follow(aura.swim,goal.swim);follow(aura.gust,goal.gust);follow(aura.creak,goal.creak);
        // Air bubbles around a diver.
        // They rise in loose groups, never in a steady beat.
        if(aura.under>.3f)for(breath-=float(frames)/rate*(1.1f+7.f*aura.swim);breath<0.f;){
            const float gap=.5f+.5f*rng.noise();
            breath+=gap<.61f?.07f+.23f*gap:.6f+2.9f*gap*gap;
            const float size=.5f+.5f*rng.noise();
            Voice& pearl=idle();if(pearl.volume<.02f)pearl.trigger({state.eye+V{rng.noise()*.7f,.3f,rng.noise()*.7f},.6f+2.7f*size*size,WaterSound},state,rng);
        }
        if(aura.pour>.2f)for(bubble+=float(frames)/rate*31.f*aura.pour;bubble>1.f;bubble-=1.f){
            Voice& drop=idle();if(drop.volume<.02f)drop.trigger({state.eye+V{rng.noise()*.5f,-.6f,rng.noise()*.5f},.7f+2.9f*fabsf(rng.noise()),WaterSound},state,rng);
        }
        float seaTime=state.time;
        float crest=.5f+.5f*sinf(2.10f*seaTime-.19f+.085f*state.eye.x);
        float breeze=.5f+.33f*sinf(.57f*t+1.f)+.17f*sinf(t*1.217f);
        float swash=crest*crest*(.86f+.14f*sinf(2.86f*seaTime));
        float nearSurf=1/(1+.049f*std::abs(state.eye.z-2.f)+.042f*std::abs(state.eye.y));
        float windGoal=(state.hall?.026f:.061f+.069f*breeze)+.31f*aura.gust*(.6f+.4f*breeze);
        float foamGoal=state.hall?.002f:(.035f+.124f*swash+.29f*aura.storm)*nearSurf;
        float rumbleGoal=state.hall?.017f:(.14f+.19f*crest+.87f*aura.storm+.21f*aura.under)*nearSurf+(state.hall?.37f*aura.under:0.f);
        for(int i=0;i<frames;++i) {
            volume+=.003f*((state.mute?0.f:.78f)-volume);
            surf+=.00055f*(foamGoal-surf);
            low+=.0008f*(rumbleGoal-low);
            air+=.001f*(windGoal-air);
            room+=.00085f*((state.hall?1.f:0.f)-room);
            float call=bird()*(1-room);
            float center=centerWind.next(rng.noise(),air*(1.f-.83f*aura.under),surf*.75f,low)+fireSound(rng.noise())+pourSound(rng.noise())+treeSound(rng.noise());
            float l=center+leftWind.next(rng.noise(),air,surf,low)+call*callSide;
            float r=center+rightWind.next(rng.noise(),air,surf,low)+call*(1-callSide);
            float dryL=0,dryR=0;
            for(auto& voice:voices) if(voice.volume>.0002f){
                float sound=voice.next(rng.noise());
                dryL+=sound*voice.left; dryR+=sound*voice.right;
            }
            float l1=a.next(dryL,.68f*room);
            float r1=b.next(dryR,.72f*room);
            float l2=c.next((dryR+r1-l1)*.52f,.69f*room);
            float r2=d.next((dryL+l1+r1)*.52f,.71f*room);
            float gain=.031f+.24f*room;
            float outL=l+dryL+(l1+l2-.27f*r1)*gain,outR=r+dryR+(r1+r2+.27f*l1)*gain;
            // Water in the ears takes the treble away.
            muffleL+=.037f*(outL-muffleL);muffleR+=.037f*(outR-muffleR);
            out[2*i]=pcm(outL+(1.9f*muffleL-outL)*aura.under);
            out[2*i+1]=pcm(outR+(1.9f*muffleR-outR)*aura.under);
        }
    }
};

void stream(){
    HANDLE event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(!event) return;
    WAVEFORMATEX format{WAVE_FORMAT_PCM,2,rate,rate*4,4,16,0};
    HWAVEOUT device{};
    if(waveOutOpen(&device,WAVE_MAPPER,&format,reinterpret_cast<DWORD_PTR>(event),0,CALLBACK_EVENT)
       !=MMSYSERR_NOERROR){CloseHandle(event);return;}
    Mixer mixer;
    std::array<std::array<int16_t,frames*2>,blocks> pcm{};
    WAVEHDR headers[blocks]{};
    bool ok=true;
    for(int i=0;i<blocks;++i){
        auto& h=headers[i];
        h.lpData=reinterpret_cast<LPSTR>(pcm[i].data());
        h.dwBufferLength=sizeof(pcm[i]);
        if(waveOutPrepareHeader(device,&h,sizeof h)!=MMSYSERR_NOERROR){ok=false;break;}
        mixer.mix(pcm[i].data());
        if(waveOutWrite(device,&h,sizeof h)!=MMSYSERR_NOERROR){ok=false;break;}
    }
    int next=0;
    while(ok&&!exiting.load(std::memory_order_relaxed)) {
        auto& h=headers[next];
        if(!(h.dwFlags&WHDR_DONE)){WaitForSingleObject(event,25); continue;}
        mixer.mix(pcm[next].data());
        if(waveOutWrite(device,&h,sizeof h)!=MMSYSERR_NOERROR) break;
        next=(next+1)%blocks;
    }
    waveOutReset(device);
    for(auto& h:headers) if(h.dwFlags&WHDR_PREPARED) waveOutUnprepareHeader(device,&h,sizeof h);
    waveOutClose(device);
    CloseHandle(event);
}

struct StreamShutdown {
    ~StreamShutdown(){exiting=true;if(audioThread.joinable()) audioThread.join();}
} streamShutdown;
}

void soundStart(){
    if(audioThread.joinable()) return;
    exiting=false;
    audioThread=std::thread(stream);
}
void soundStop(){
    exiting=true;
    if(audioThread.joinable()) audioThread.join();
}
void soundListener(V eye,V right,bool hall,bool mute,float waveTime) {
    std::lock_guard lock(busLock);
    bus.listener={eye,right,hall,mute,waveTime};
}
void soundAround(const Ambience& a){std::lock_guard lock(busLock);bus.around=a;}
// Renders the same mix without a sound card, for a recording in step with
// the simulated clock.
void soundRender(int16_t* out,int count){static Mixer mixer;mixer.mix(out,count);}
void soundHit(V p,float speed,int kind) {
    if(!(speed>.48f)||!std::isfinite(p.x+p.y+p.z)) return;
    std::lock_guard lock(busLock);
    if(bus.listener.mute||len(p-bus.listener.eye)>(kind==BoomSound?700.f:58.f)) return;
    // Merge simultaneous contacts from adjacent joints in the same ragdoll.
    for(int i=0;i<bus.count;++i){
        auto& h=bus.hits[i];
        if(h.kind==kind&&len(h.p-p)<.63f) {h.speed=std::max(speed,h.speed);return;}
    }
    if(bus.count<int(std::size(bus.hits))) bus.hits[bus.count++]={p,speed,kind};
}
}

