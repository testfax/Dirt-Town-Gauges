#pragma once
#include "vehicle.hpp"
namespace bucket::rotator {
struct Pair {float tilt=0,turn=0;};
struct Sample {
    Pair angle,target,speed;
    float dt;
    bool valid()const{
        return dt>0 && dt<=.25f && fabsf(angle.tilt)<2 && fabsf(angle.turn)<=6.29f &&
               fabsf(target.tilt)<2 && fabsf(target.turn)<=6.3f &&
               fabsf(speed.tilt)<=100 && fabsf(speed.turn)<=100;
    }
};
inline float wrapped(float r){
    constexpr float pi=3.14159265359f;
    return r>pi?r-2*pi:r< -pi?r+2*pi:r;
}
inline float factor(uint64_t setting){
    float value;
    uint32_t low=uint32_t(setting);
    memcpy(&value,&low,sizeof value);
    return value;
}
inline bool pointer(uintptr_t v){return v>=65536 && v<0x7fffffff0000ULL && !(v&7);}
inline uintptr_t coupledUnit(uintptr_t m,const Profile& p){
    if(!m || !p.unit || !p.fitted || read<uint8_t>(m+p.fitted)!=1)return 0;
    auto unit=read<uintptr_t>(m+p.unit);
    return pointer(unit)?unit:0;
}
inline Sample measure(uintptr_t unit,float tiltPower,float turnPower,uint64_t tiltSettings,
                      uint64_t turnSettings,float dt,const Profile& p){
    auto spec=read<uintptr_t>(unit),links=read<uintptr_t>(unit+p.links);
    if(!pointer(spec) || !pointer(links))return {};
    return {read<Pair>(unit+p.angles),
            {read<float>(links+p.tiltTarget),read<float>(links+p.turnTarget)},
            {tiltPower*factor(tiltSettings)*read<float>(spec+p.tiltRate),
             turnPower*factor(turnSettings)*read<float>(spec+p.turnRate)},dt};
}
struct Controller {
    bool locked=false,resetting=false,grade=false;
    float elapsed=0,settled=0;
    void command(bool reset,bool toggle){
        if(toggle)locked=!locked;
        if(reset){resetting=true;elapsed=settled=0;}
    }
    static constexpr float centered=.04f*rad;
    // Return a normalized lever request, never a change to game memory.
    // Approach zero using the native target. Use the measured angle for
    // centering and to limit the lead when the mechanism lags under load.
    static float axis(float angle,float target,float speed,float dt){
        if(fabsf(angle)<=centered || fabsf(speed)<.00001f)return 0;
        float travel=clamp(-target,-fabsf(angle)-.005f,fabsf(angle)+.005f);
        if(fabsf(travel)<centered || travel*angle>0)travel=-angle*.25f;
        return clamp(travel/(speed*dt),-1,1);
    }
    Pair step(Pair manual,Sample sample){
        if(!resetting)return locked?Pair{}:manual;
        if(!sample.valid() || !isfinite(manual.tilt) || !isfinite(manual.turn)){
            resetting=false;
            return locked?Pair{}:manual;
        }
        if(!locked && (fabsf(manual.tilt)>neutralLimit || fabsf(manual.turn)>neutralLimit)){
            resetting=false;return manual;
        }
        elapsed+=sample.dt;
        if(elapsed>30){resetting=false;return {};}
        float turn=wrapped(sample.angle.turn);
        if(fabsf(sample.angle.tilt)<=centered && fabsf(turn)<=centered){
            settled+=sample.dt;
            if(settled>=.12f)resetting=false;
            return {};
        }
        settled=0;
        return {axis(sample.angle.tilt,sample.target.tilt,sample.speed.tilt,sample.dt),
                axis(turn,wrapped(sample.target.turn),sample.speed.turn,sample.dt)};
    }
};
}
