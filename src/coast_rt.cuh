#include "strand.h"
// Dynamic terrain and wave normals. The 512² finite-volume strip and its
// offshore continuation share world coordinates, heights and time with Jolt.
FN float saturamp(float a,float b,float x){
    x=sat((x-a)/(b-a));return x*x*(3-2*x);
}
FN float frac1(float f){return f-floorf(f);}
FN float hash2(int x,int y){
    return float(scramble(unsigned(x)*0x1234fedbu+unsigned(y)*0x8dd56827u)>>8)*(1.f/16777216.f);
}
FN float smoothNoise(float x,float y) {
    int ix=__float2int_rd(x),iy=__float2int_rd(y);
    float s=x-ix,t=y-iy;s=s*s*(3-2*s);t=t*t*(3-2*t);
    float a=hash2(ix,iy),b=hash2(ix+1,iy),c=hash2(ix,iy+1),d=hash2(ix+1,iy+1);
    return (a+(b-a)*s)*(1-t)+(c+(d-c)*s)*t;
}
FN float octave(float x,float y){
    float a=smoothNoise(x,y);
    float b=smoothNoise(1.59f*x+1.41f*y+12.6f,1.59f*y-1.41f*x);
    float c=smoothNoise(4.4f*y+18.1f,-4.4f*x);
    float d=smoothNoise(-6.9f*x-5.8f*y+3.1f,5.8f*x-6.9f*y);
    return a*.542f+b*.264f+c*.13f+d*.064f;
}
FN float4 sampleCoast(float x,float z){
    float ix=fminf(510.99994f,fmaxf(0,(x+24.f)*(511.f/48.f)));
    float iz=fminf(510.99994f,fmaxf(0,(z+24.f)*(511.f/48.f)));
    unsigned i=unsigned(iz)*512u+unsigned(ix);
    float u=ix-int(ix),v=iz-int(iz);
    float4 a=params.coast[i],b=params.coast[i+1],c=params.coast[i+512],d=params.coast[i+513];
    F val=mix(mix(xyz(a),xyz(b),u),mix(xyz(c),xyz(d),u),v);
    return vec4(val,((1-u)*a.w+u*b.w)*(1-v)+v*((1-u)*c.w+u*d.w));
}
// A compact separable cubic filter removes the 9 cm finite-volume grid
// from the silhouette of the wave front at very low grazing angles.
FN float4 cubicField(float x,float z){
    float xf=(x+24.f)*(511.f/48.f),zf=(z+24.f)*(511.f/48.f);
    int ix=__float2int_rd(xf),iz=__float2int_rd(zf);
    if(ix<1||ix>509||iz<1||iz>509)return sampleCoast(x,z);
    float tx=xf-ix,tz=zf-iz;
    float x0=1-tx,z0=1-tz;
    float wx[4]={x0*x0*x0/6,(4-6*tx*tx+3*tx*tx*tx)/6,(4-6*x0*x0+3*x0*x0*x0)/6,tx*tx*tx/6};
    float wz[4]={z0*z0*z0/6,(4-6*tz*tz+3*tz*tz*tz)/6,(4-6*z0*z0+3*z0*z0*z0)/6,tz*tz*tz/6};
    float4 cell{};
    #pragma unroll
    for(int j=0;j<4;j++){
        #pragma unroll
        for(int i=0;i<4;i++){
            float weight=wx[i]*wz[j];float4 c=params.coast[(iz+j-1)*512+ix+i-1];
            cell.x+=weight*c.x;cell.y+=weight*c.y;cell.z+=weight*c.z;cell.w+=weight*c.w;
        }
    }
    return cell;
}
// Short gravity waves at several angles around the dominant swell.
// Angular frequency is sqrt(g*k). Phase offsets break up regular bands.
FN float crossWaves(float x,float z,float t){
    float storm=.69f+.31f*cosf(.51f*x-.362f*z+.577f*t);
    float waves=.027f*sinf(.61f*x+1.196f*z+3.628f*t+1.32f)
               +.019f*sinf(-.854f*x+1.68f*z+4.298f*t+3.43f)
               +.011f*sinf(.941f*x+2.704f*z+5.293f*t+1.66f)
               +.005f*sinf(-1.833f*x+4.039f*z+6.597f*t+.381f);
    return waves*storm*.554f;
}
// Directional gravity-wave spectrum beyond the shallow-water boundary.
// At long range phase aliasing on the exponential vertex grid would look
// like regular stripes. Transfer the shortest waves into normal detail.
FN float offshoreSwell(float x,float z,float t){
    float out=0.f;
    float dirX=.34202014f,dirZ=.93969262f;
    float weight=1.f;
    #pragma unroll
    for(int i=0;i<13;++i){
        // The directions fan out about the incoming swell. Each term
        // satisfies the deep-water dispersion relation omega² = g k.
        float k=.131f+i*.052f+i*i*.0061f;
        float phase=(x*dirX+z*fabsf(dirZ))*k+t*sqrtf(9.81f*k)+float(i*i)*1.7164f;
        float slope=1-saturamp(.79f,2.1f,k*.0072f*z);
        float crest=sinf(phase);
        out+=.093f*weight*slope*(crest+.128f*(crest*crest-.5f));
        weight*=.896f;
        float tx=.258819f*dirX-.9659258f*dirZ;
        dirZ=.9659258f*dirX+.258819f*dirZ;
        dirX=tx;
    }
    return out;
}
// The same impact packet is used to displace triangles and to focus
// photons below them. The short waves trail the main gravity wave.
FN float impactWave(float x,float z,float depth){
    if(depth<=.007f||params.wakeCount==0)return 0;
    float sum=0;
    #pragma unroll 1
    for(unsigned i=0;i<params.wakeCount;i++){
        float4 w=params.wakes[i];
        float age=params.time-w.z;
        float dx=x-w.x,dz=z-w.y;
        float r2=dx*dx+dz*dz;
        if(r2>22.09f)continue;
        float r=sqrtf(r2);
        float crest=r-(.136f+1.49f*age);
        float amp=.051f*expf(-1.65f*age-9.1f*crest*crest);
        float jet=age-.189f;
        float rebound=.215f*expf(-56.f*jet*jet-71.f*r2);
        float cup=-.12f*expf(-215.f*age*age-26.f*r2);
        float inner=r-.959f*age-.13f;
        float shoulder=.0151f*expf(-.686f*age-4.91f*inner*inner);
        float train=shoulder*(cosf(21.3f*r-14.5f*age)+.48f*cosf(28.7f*r-16.78f*age));
        sum+=w.w*(rebound+cup+amp*cosf(26.f*crest)+train);
    }
    return sum*saturamp(.01f,.19f,depth);
}
FN float crestSupport(F p,F n,float foam,float depth,float distance){
    float slope=saturamp(.029f,.223f,-n.z);
    float face=saturamp(.082f,.267f,p.y-params.tide);
    float bulk=saturamp(.016f,.123f,depth)*(1-saturamp(.65f,1.19f,depth));
    float spray=.192f+.478f*foam+.57f*slope;
    return sat(face*bulk*spray)*(1.f-saturamp(12.6f,24.f,distance));
}
// Wind-torn water on the great wave. Sharp ridges at several sizes travel at
// their own speeds, so the pattern keeps forming and falling apart.
FN float ridge(float x,float z){float n=1.f-fabsf(2.f*smoothNoise(x,z)-1.f);return n*n;}
FN float stormHeight(float x,float z,float t,int detail){
    float w=x+.47f*(smoothNoise(.91f*x,.83f*z+t*.61f)-.5f);
    float h=.087f*ridge(.79f*w+.21f*t,1.13f*z+1.61f*t)+.047f*ridge(1.97f*x-.37f*z-.33f*t,2.51f*z+.4f*x+2.83f*t);
    if(detail>0)h+=.0227f*ridge(4.9f*x+1.3f*z+.71f*t,5.7f*z-1.1f*x+4.7f*t);
    if(detail>1)h+=.0113f*ridge(12.1f*x-2.3f*z-1.1f*t,13.7f*z+2.9f*x+7.9f*t)+.0051f*ridge(29.f*x+7.f*z,31.f*z-9.f*x+13.f*t);
    return h;
}
FN float stormMask(float water){
    if(params.strand!=0||params.hall>.5f||params.swell>=.5f||params.surge<0.f||params.surge>16.f)return 0.f;
    return saturamp(.02f,.37f,water-params.tide)*saturamp(.7f,3.1f,params.surge)*(1.f-saturamp(13.f,16.f,params.surge));
}
FN float2 bedAndSea(float x,float z){
    float t=params.seaClock;
    float4 a=cubicField(x,z);
    float edge=saturamp(22,24,fmaxf(fabsf(x),fabsf(z)));
    float s=sinf(.77f*z+.085f*x+2.10f*t+.3f*sinf(.38f*x));
    float wave=.158f*s+.050f*(s*s-.5f)+.065f*sinf(1.09f*z-.22f*x+2.86f*t)
          +.045f*sinf(.48f*z+.32f*x+1.91f*t);
    float h=(2.f-z)*.108f + .12f*sinf(.68f*x+.18f*z)+.045f*sinf(1.11f*z-.45f*x)
        +.022f*sinf(x*3.25f+z*2.35f)+.024f*cosf(z*4.2f+.5f*x);
    if(params.strand)h=strand::bank(x,z,params.strand);
    float outside=fmaxf(edge,saturamp(9.3f,10,z));
    float bed=a.x+(h-a.x)*edge;
    if(fabsf(bed-h)>.009f&&edge<.01f)bed+=(sampleCoast(x,z).x-bed)*.681f;
    float delta=a.y-a.x;
    float water=a.y-.00297f;
    float damp=saturamp(.007f,.519f,delta)*saturamp(1.46f,8.5f,z);
    if(z<9.5f&&z>-4.f){
        float dz=.123f;
        float shore=sampleCoast(x,z-dz).y,sea=sampleCoast(x,z+dz).y;
        float sm=(sampleCoast(x+dz,z).y+sampleCoast(x-dz,z).y+sea+shore)*.25f;
        water+=(sm-water)*.51f*saturamp(0,.028f,delta);
        if(params.strand==1||params.strand==9){
            // Spread the plunging jet over a depth-dependent mixing
            // length. A wet, aerated front is wider than a dry contact.
            const float m=.158f;
            float a1=sampleCoast(x,z+m).y,b1=sampleCoast(x,z-m).y;
            float a2=sampleCoast(x,z+2*m).y,b2=sampleCoast(x,z-2*m).y;
            float a3=sampleCoast(x,z+3*m).y,b3=sampleCoast(x,z-3*m).y;
            float roller=.213f*water+.2005f*(a1+b1)+.130f*(a2+b2)+.063f*(a3+b3);
            float front=saturamp(.026f,.115f,a2-b2)*saturamp(.015f,.187f,a2-bed);
            float w=saturamp(.002f,.056f,delta)*.36f+front*.71f;
            if(params.strand==9)w=front*.773f+.59f*saturamp(.001f,.024f,delta);
            float film=water+.061f*saturamp(.029f,.15f,sea-bed);
            float sheet=fminf(roller,fmaxf(film,water+.59f*fmaxf(0.f,a2-water)));
            water+=(sheet-water)*sat(w);
        }
        float ripple=smoothNoise(8.15f*x+.175f*t,7.27f*z+.93f*t)-.5f;
        water+=.00182f*ripple*saturamp(0,.04f,delta);
    }
    float blend=saturamp(12,48,z);
    float shoal=blend>0.f?offshoreSwell(x,z,t):0.f;
    wave+=blend*(shoal*(params.strand==1?1.18f:.574f)-wave*.95f);
    wave=shoal_wave::train(z,x,t,params.swell,wave*params.swell,params.strand)+params.tide;
    if(params.surge>=0&&params.surge<=16){
        float u=(z-33.f+params.surge*3.2f+.18f*cosf(.47f*x))*.49f;
        wave+=(params.swell<.5f?1.376f:1.87f)*expf(-u*u);
    }
    water=water+(wave-water)*outside;
    water+=crossWaves(x,z,t)*params.swell*fmaxf(damp,saturamp(9.1f,10,z))*(1-saturamp(54.f,211.f,z));
    float storm=stormMask(water);
    if(storm>0.f)water+=storm*saturamp(.01f,.3f,water-bed)*(stormHeight(x,z,t,1)-.051f);
    // A residual wet film bevels the silhouette of the leading edge.
    water+=.00186f*saturamp(0,.009f,delta)*(1-saturamp(.025f,.093f,delta));
    water+=impactWave(x,z,water-bed);
    if((params.strand==1||params.strand==7||params.strand==12)&&z<11.f){
        float air=saturamp(.12f,.78f,a.w);
        float waterDepth=fmaxf(.0f,water-bed);
        float mask=saturamp(.005f,.146f,waterDepth)*(1.f-saturamp(.6f,1.18f,waterDepth));
        float surge=mask*saturamp(.072f,.255f,water-params.tide);
        // Cross-waves lift alternate lobes of the advancing front.
        float ph=6.01f*z+5.73f*t+.973f*sinf(1.71f*x+1.236f*t);
        float cross=sinf(5.73f*x+ph)+.618f*cosf(8.18f*x-1.42f*ph);
        float fingers=octave(7.138f*x,8.243f*z+t*9.f)-.5f;
        float folds=sinf(12.1f*x+10.3f*z+t*15.f+3*fingers);
        float lobe=saturamp(.124f,.319f,waterDepth);
        float chop=surge*(params.strand==1?.008f+.026f*air+.061f*lobe:.057f+.061f*air);
        float roll=surge*(.025f*cross+.009f*folds+.014f*fingers)*(params.strand==1?.37f+1.076f*lobe:1.f);
        water+=(roll+chop)*saturamp(1.74f,4.2f,z)*(params.strand==7?.479f:params.strand==12?.61f:1.f);
        water+=.0197f*air*fingers*saturamp(.001f,.068f,waterDepth);
        if(params.strand==1){
            float outer=saturamp(5.2f,7.74f,z);
            float spilling=saturamp(.08f,.323f,water-params.tide)*outer;
            float carried=octave(x*4.137f+ph*.15f,z*3.93f+10.98f*t);
            water+=spilling*(.024f*cross+.074f*(carried-.5f)+.0074f*folds);
        }
    }
    if(params.strand==9&&z<9.46f){
        float4 w=params.stoneWash;
        float px=x-w.x,pz=z-w.z;
        float r2=px*px+pz*pz;
        if(w.w>.005f&&r2<.641f){
            // The displaced surface climbs over the submerged nodule,
            // entraining a horseshoe vortex on its seaward shoulder.
            float rise=expf(-r2*13.8f)*w.w;
            float b=sinf(34.81f*px-13.627f*t+3.16f*sinf(31.3f*pz))*.0054f;
            float level=w.y+(.045f+b)*rise;
            water=water+(fmaxf(water,level)-water)*saturamp(.22f,.073f,r2)*w.w;
        }
    }
    // Submerged ripples in shallow sand. Normal derivatives continue
    // through the water line instead of switching on under the camera.
    float submerged=saturamp(1.6f,6.6f,z);
    if(submerged>0.f && z<48.f){
        float ridge=z*16.131f+.814f*sinf(x*1.731f)+2.511f*cosf(.458f*z-.56f*x)+3.407f*octave(.91f*x,.744f*z);
        float band=.0109f*sinf(ridge)+.0031f*sinf(2*ridge-.81f);
        float relief=params.swell<.5f?.035f+.567f*saturamp(.17f,.44f,params.sun.y):1.056f;
        if(params.strand==1)relief*=.076f;
        bed+=band*submerged*relief*(1.-saturamp(15.f,48.f,z));
    }
    return {bed,water};
}
FN void buildCoast(unsigned i) {
    // Orbit shoaling crests toward the beach. The displacements vanish
    // at the wet edge. A bounded derivative keeps the parametrisation
    // one-to-one when a reflected wave runs into an incoming bore.
    auto wavePoint=[&](float x,float z,float2 h){
        float depth=fmaxf(.0f,h.y-h.x);
        float active=saturamp(.027f,.23f,depth)*(1.f-saturamp(.69f,1.21f,depth));
        float crest=fmaxf(h.y-params.tide,.0f);
        float orbit=-active*.47f*fminf(.33f,crest);
        if(params.strand==9)orbit*=.019f;
        if(params.strand==1){
            // Keep the shoreward run longer than the local orbital
            // displacement. Do not fold a single-valued face over itself.
            float shift=saturamp(.02f,.251f,crest)*saturamp(.024f,.271f,depth);
            orbit=(.20f+.42f*saturamp(.129f,.334f,depth))*orbit+shift*(.022f*sinf(4.99f*x+params.time*1.63f));
        }
        return F{x+.072f*orbit,h.y,z+orbit};
    };
    if(i<params.terrainCount){
        RayVertex v=params.terrain[i];
        float x=v.pos.x,z=v.pos.z;
        const float h=.052f;
        float2 h0=bedAndSea(x,z),dx=bedAndSea(x+h,z),ax=bedAndSea(x-h,z),dz=bedAndSea(x,z+h),az=bedAndSea(x,z-h);
        v.pos.y=h0.x;
        // The fine sand patch replaces the coarse surface below it.
        if(params.digPatch.w>0.f&&fmaxf(fabsf(x-params.digPatch.x),fabsf(z-params.digPatch.y))<params.digPatch.z-.19f)v.pos.y-=1.1f;
        v.normal=norm({ax.x-dx.x,2*h,az.x-dz.x});
        v.u=x;v.v=z;
        params.terrain[i]=v;
        v.pos=wavePoint(x,z,h0);
        F width=wavePoint(x+h,z,dx)-wavePoint(x-h,z,ax);
        F run=wavePoint(x,z+h,dz)-wavePoint(x,z-h,az);
        v.normal=norm(cross(run,width));
        v.mat=12;
        params.water[i]=v;
    }
    if(i<params.plantCount){
        const auto& base=params.restPlants[i];
        if(base.mat==Leaf){
            F p=base.pos;
            float sway=.64f*sinf(p.x*.62f+p.z*.55f+params.time*1.27f)
                       +.35f*sinf(p.z*.86f+p.y*2.2f+params.time*2.53f)
                       +.10f*cosf(p.x*3.9f+params.time*4.41f);
            F delta=F{.031f,-.009f,.016f}*(sway*base.v*sat(.28f+.42f*p.y));
            params.plants[i].pos=p+delta;
            params.plants[i].normal=norm(base.normal+delta*1.65f);
        }
    }
}
// A resolved horizon, solar aureole, cirrus streaks, and directional sky fill.
// Return the atmosphere without the solar disc for diffuse path samples.
FN F beachSky(F dir,bool disc){
    float y=sat(dir.y),cosS=sat(dot(params.sun,dir));
    if(params.strand==8){
        F blue=mix(F{.209f,.329f,.51f},F{.074f,.143f,.288f},saturamp(.119f,1.f,y));
        F haze=F{.344f,.305f,.216f}*expf(-y*5.13f);
        F cloud=F{.784f,.674f,.532f}*(.259f*powf(cosS,5.7f)+.497f*powf(cosS,53.8f));
        F flare=F{19.f,17.f,14.f}*(disc?powf(cosS,9416.f):0.f);
        return (blue+haze+cloud+flare)*params.skyGain;
    }
    if(params.strand>=11){
        // The day around the burning palm. Clear noon, a low sun, dusk and
        // a moonless night share one set of colours along the elevation.
        float s=params.sun.y;
        F noon=mix(F{.253f,.337f,.443f},F{.067f,.127f,.263f},saturamp(.0f,.46f,y))+F{.61f,.57f,.47f}*(.17f*powf(cosS,7.f)+(disc?.9f*powf(cosS,211.f)+31.f*powf(cosS,9416.f):0.f));
        if(s>.3f)return noon*params.skyGain;
        float facing=powf(sat(.5f+.5f*dot(norm({dir.x,0,dir.z}),norm({params.sun.x,0,params.sun.z}))),2.7f);
        F upper=mix(F{.231f,.287f,.329f},F{.317f,.299f,.247f},facing);
        F low=mix(F{.561f,.383f,.331f},F{1.23f,.731f,.307f},facing);
        F gold=upper+(low-upper)*expf(-y*(8.3f-3.9f*facing));
        gold=gold+F{1.37f,.901f,.373f}*(.27f*powf(cosS,9.f)+.51f*powf(cosS,57.f));
        if(disc)gold=gold+F{2.7f,1.93f,.93f}*powf(cosS,517.f)+F{27.f,19.f,9.f}*powf(cosS,9416.f);
        F violet=mix(F{.097f,.077f,.127f},F{.131f,.089f,.121f},facing);
        F ember=mix(F{.151f,.087f,.121f},F{.667f,.273f,.117f},facing);
        F late=violet+(ember-violet)*expf(-y*9.1f);
        float w=saturamp(-.047f,.013f,s);
        F sky=mix(late,gold,w);
        return sky*(saturamp(-.31f,-.13f,s)*params.skyGain);
    }
    if(params.strand==10){
        // Morning haze over the camp, and the clear band of colour left
        // on the horizon shortly after the sun has set.
        if(params.sun.y>.02f){
            F blue=mix(F{.253f,.353f,.451f},F{.089f,.176f,.307f},saturamp(.05f,.87f,y));
            F haze=F{.291f,.283f,.239f}*expf(-y*4.71f);
            F aureole=F{1.01f,.943f,.784f}*(.446f*powf(cosS,5.17f)+.633f*powf(cosS,33.f));
            F flare=disc?F{2.71f,2.38f,1.87f}*powf(cosS,417.f)+F{23.f,20.4f,16.f}*powf(cosS,9416.f):F{};
            return (blue+haze+aureole+flare)*params.skyGain;
        }
        float facing=powf(sat(.5f+.5f*dot(norm({dir.x,0,dir.z}),norm({params.sun.x,0,params.sun.z}))),3.1f);
        F upper=mix(F{.257f,.277f,.331f},F{.309f,.301f,.317f},facing);
        F low=mix(F{.457f,.337f,.331f},F{1.09f,.517f,.291f},facing);
        F belt=F{.67f,.089f,.081f}*(facing*expf(-y*37.f));
        return (upper+(low-upper)*expf(-y*7.3f)+belt)*params.skyGain;
    }
    if(((params.strand&&params.strand<=5)||params.strand==9)&&params.sun.y>.08f){
        // Sky extinction and forward-scattered light of the humid strand.
        // A broad Rayleigh term, low aerosol horizon, two solar lobes
        // and a small disc. Secondary rays see the extended sky only.
        float mu2=cosS*cosS;
        F zenith=F{.13105f,.24555f,.46225f}*(1.f-.39f*mu2);
        F aerosol=F{.29368f,.23875f,.006f}*expf(-y*5.33591f);
        F forward=F{1.29132f,1.17038f,.9002f}*(expf(-2.76657f*y)*powf(cosS,5.80123f));
        F halo=F{1.98081f,1.45432f,.85916f}*powf(cosS,47.84585f);
        F sky=zenith+aerosol+forward+halo;
        if(!disc)return (zenith+aerosol+forward*.847f+halo*.503f)*params.skyGain*1.117f;
        float veil=expf(-10.7f*y);
        float puff=octave(1.71f*dir.x/(.121f+y),3.22f*dir.z/(.129f+y)+.003f*params.time);
        float cloud=saturamp(.565f,.83f,puff)*veil;
        sky=mix(sky,F{.711f,.627f,.544f},.097f*cloud);
        F glint=F{7.816f,5.426f,2.947f}*powf(cosS,1129.f);
        F discRadiance=F{47.f,43.f,35.f}*powf(cosS,18122.f);
        return (sky+glint+discRadiance)*params.skyGain;
    }
    float elev=sat(params.sun.y);
    float sunset=1.f-saturamp(.044f,.352f,elev);
    float light=saturamp(-.16f,.12f,params.sun.y);
    float day=saturamp(.09f,.64f,elev);
    F zen=mix(F{.059f,.134f,.253f},F{.061f,.204f,.478f},day);
    F horizon=mix(F{.476f,.52f,.555f},F{.61f,.73f,.79f},day);
    horizon=mix(horizon,F{.94f,.516f,.289f},sunset*(.39f+.61f*powf(cosS,5)));
    F h=mix(zen,horizon,expf(-y*(5.63f+2.77f*sunset)));
    if(params.swell>=.5f)h=h*F{.925f,.983f,1.08f};
    float aerosol=.029f+powf(cosS,5.f)*.739f;
    F sun=mix(F{1,.956f,.786f},F{1,.703f,.372f},sunset);
    h=h+sun*(aerosol*expf(-y*1.8f)*.51f);
    // Mie scattering has a warmer shoulder around the low sun. The
    // horizon opposite the sun retains a blue component at dusk.
    float belt=expf(-y*7.7f)*sunset;
    float halo=powf(cosS,12.f)*sunset;
    h=h*mix(unit(1),{1.18f,1.016f,.791f},belt)+F{.318f,.175f,.044f}*(halo+.365f*belt);
    if(params.swell<.50f){
        float glow=expf(-y*4.85f)*(1.f-day);
        h=h*mix(F{.82f,.91f,1.09f},F{1.32f,.83f,.57f},glow)+F{.46f,.14f,.02f}*glow*powf(cosS,10.f);
    }
    h=h+sun*(.48f*powf(cosS,26)+.74f*powf(cosS,107)+1.36f*powf(cosS,680));
    if(disc){
        float den=1.f/(.09f+y);
        float x=dir.x*den, z=dir.z*den+params.time*.0023f;
        float cloud=octave(x*.9f+41.f,z*2.7f-.44f);
        float fog=saturamp(.46f,.83f,cloud)*.062f*saturamp(0,.29f,y);
        h=mix(h,sun*(.91f+.25f*cosS),fog);
        h=h+sun*(4.7f*powf(cosS,6870.f)+53.f*saturamp(.99993f,.999977f,cosS));
    }
    // Low sun scatters back over the opposite horizon. Keep a blue
    // mid-sky gradient while the beach and clouds pick up warm skylight.
    float afterglow=(1.f-saturamp(.018f,.14f,params.sun.y))*saturamp(-.17f,-.004f,params.sun.y);
    h=mix(h,h*F{1.08f,1.016f,.943f}+F{.203f,.121f,.071f}*expf(-4.81f*y),afterglow);
    h=h*((.035f+.965f*light)*(disc?.85f:1.39f));
    if(light<1.f){
        float last=powf(cosS,7);
        h=h+mix(F{.063f,.083f,.137f},F{.83f,.419f,.243f},last*expf(-y*7.9f))*(1.f-light)*(.1f+.8f*light);
    }
    // The thin orange belt at the horizon and the cooler sky above it
    // have different optical paths at grazing sun angles.
    float low=saturamp(-.105f,.043f,params.sun.y)*(1.f-saturamp(.225f,.564f,elev));
    float inner=powf(cosS,5.1f);
    float overhead=saturamp(.027f,.523f,y);
    F blueSky=mix({.612f,.748f,.884f},{.118f,.332f,.546f},saturamp(.013f,.414f,y));
    float clean=low*(1.f-.611f*inner)*(.278f+.287f*overhead);
    h=mix(h,blueSky,clean);
    h=h*mix(unit(1),{1.007f,1.079f,.957f},low*(1.f-overhead)*(.52f+.48f*inner));
    F warm=mix({1.34f,.349f,.091f},{1.37f,1.01f,.386f},saturamp(-.045f,.084f,params.sun.y));
    h=h+warm*(.231f*low*inner*expf(-y*4.74f));
    float skyCap=(1.f+.77f*saturamp(.34f,.89f,dir.y));
    // The post-sunset arch remains visible after direct radiation ends.
    if(params.sun.y<.012f){
        float dusk=1-saturamp(-.167f,.012f,params.sun.y);
        float arc=expf(-6.3f*y);
        float glow=expf(-14.11f*y);
        F upper=mix({.024f,.048f,.136f},{.058f,.047f,.134f},inner);
        F belt=mix({.265f,.091f,.123f},{.532f,.144f,.087f},inner);
        F late=(upper*(.181f+.316f*arc)+belt*(.81f*arc+.533f*glow))*(.916f-.512f*dusk);
        h=mix(h,late,dusk*(disc?.88f:.289f));
        float first=saturamp(-.078f,-.044f,params.sun.y)*(1.f-saturamp(-.022f,.012f,params.sun.y));
        h=h*mix(unit(1),{1.13f,.974f,1.04f},first)+F{.213f,.059f,.041f}*(arc*first);
    }
    if(params.swell<.5f&&params.sun.y>-.073f&&params.sun.y<.51f){
        // Narrow amber band under a cooler, dusty sky. The direct solar
        // disc and the broad sky term have different angular profiles.
        float haze=saturamp(-.071f,.031f,params.sun.y)*(1.f-saturamp(.153f,.469f,params.sun.y));
        float low=expf(-y*12.23f);
        float mid=expf(-y*3.47f);
        F air=F{.109f,.153f,.196f}+F{.246f,.207f,.097f}*mid
             +F{.467f,.154f,-.139f}*(low*(.436f+.564f*inner));
        float forward=powf(cosS,16.f);
        float fire=powf(cosS,101.f);
        air=air+F{.121f,.058f,.014f}*forward+F{.431f,.166f,.032f}*fire;
        if(disc){
            float tail=powf(cosS,512.f);
            air=air+F{1.f,.414f,.073f}*(.76f*tail+2.42f*powf(cosS,4486.f))
                   +F{1.f,.823f,.464f}*(21.f*saturamp(.999872f,.999969f,cosS));
        }else air=air*F{1.633f,1.016f,.89f}+F{.041f,.027f,.019f};
        h=mix(h,air,haze*(disc?.988f:.803f));
    }
    if(params.strand){
        if(params.strand==6){
            float orange=expf(-y*12.f),violet=expf(-y*4.86f);
            F dusk=F{.047f,.041f,.076f}+violet*F{.219f,.116f,.081f}
                      +orange*F{.376f,.067f,.003f};
            h=dusk*(.31f+.38f*inner);
        }else if(params.strand==7){
            float hot=powf(cosS,16.f);
            float flare=powf(cosS,65.f);
            F haze=mix(F{.346f,.325f,.293f},F{.162f,.174f,.192f},saturamp(.012f,.581f,y));
            F arch=F{.192f,.065f,.012f}*expf(-y*7.9f);
            F flareColor=F{1.061f,.376f,.067f}*(.188f*hot+1.246f*flare);
            h=(h*.062f+haze+arch+flareColor)*(disc?.524f:.73f);
        }
    }
    return h*skyCap*params.skyGain;
}
FN F beachSun(){
    float altitude=params.sun.y;
    float sun=saturamp(-.022f,.16f,altitude);
    float golden=1.f-saturamp(.024f,.336f,altitude);
    F sunColor=mix(F{3.93f,3.67f,3.19f},F{5.83f,3.94f,2.073f},golden);
    if(params.swell<.5f)sunColor=sunColor*mix(F{1.153f,1.013f,.798f},unit(1),saturamp(.14f,.38f,altitude));
    return sunColor*sun;
}
FN F ripples(F p,float dist,float scale){
    float t=params.seaClock;
    float x=p.x,z=p.z;
    float a=smoothNoise(.86f*x,.79f*z+t*.52f);
    float b=smoothNoise(4.86f*x-.37f*t,3.61f*z+t*.76f);
    float c=smoothNoise(1.42f*x+t*.41f,2.4f*z+t*.45f);
    float bx=sinf(x*3.1f+z*6.8f+3.7f*t+3.31f*a);
    float bz=cosf(x*2.4f-z*10.4f-4.1f*t+2.78f*c);
    float mid=sinf(7.5f*x-15.f*z-5.4f*t+2.2f*b+5.f*c);
    F small={.007f*bx+.008f*bz-.008f*mid,0,.026f*bx-.019f*bz+.013f*mid};
    float close=1-saturamp(6.f,39.f,dist);
    float u=x*28.f-t*.22f+3.2f*a,v=z*21.f+t*2.23f+3.2f*b;
    small=small+F{.016f*(smoothNoise(u,v)-.5f)+.006f*sinf(15.7f*x-25.f*z-t*8.15f+3*c),
                  0,.015f*(smoothNoise(v,-u)-.5f)+.009f*sinf(5.3f*x+32.f*z+t*9.f+3*c)}*close;
    float glint=sinf(71.93f*x+33.8f*z-21.51f*t+10.f*smoothNoise(x*4.85f,z*5.45f-t));
    float capillary=cosf(76.f*z-16.18f*x+19.36f*t+8.f*c);
    small=small+F{.008f*glint+.0033f*capillary,0,.005f*glint-.0086f*capillary}*close;
    if(params.strand==1){
        // Crossing trains of short wind ripples. Directional derivatives
        // spread a grazing solar reflection across the specular path.
        float lobe=1.f-saturamp(13.f,46.f,dist);
        float f0=31.64f*z-15.09f*x+18.54f*t+3.46f*b+4.71f*a;
        float f1=27.07f*z+18.77f*x+17.98f*t+6.01f*c-2.67f*b;
        float f2=45.79f*z+5.33f*x+21.27f*t+5.93f*a+2.94f*c;
        float s0=sinf(f0),s1=sinf(f1),s2=sinf(f2);
        small=small+F{.0112f*s0-.0107f*s1-.0024f*s2,0,-.0217f*s0-.0154f*s1-.0211f*s2}*lobe;
    }
    float far=saturamp(6.f,31.f,dist);
    float k=1.f/(1+.0128f*dist);
    float q=.942f*t+1.81f*a-.74f*c;
    F scattered={.027f*cosf(.841f*x+1.563f*z+3.69f*t+q)-.033f*sinf(1.11f*x-2.27f*z-4.954f*t),
                 0,.039f*sinf(1.733f*z-.993f*x+4.42f*t+q)+.023f*sinf(2.07f*z+2.35f*x+5.539f*t+q)};
    return (small*(.373f+.552f*a)+scattered*(far*k*.531f))*(scale*(1-.547f*saturamp(34.f,145.f,dist)));
}
