#pragma once
#include "vehicle.hpp"

namespace bucket::hauler {
// All angles here are native hinge radians, independent of road slope.
// Carry rate selections as half-tonnes so a button edge is always exact.
struct Rate {
    unsigned halves=6;
    float target()const{return halves*.5f;}
    void adjust(bool up,bool down){
        if(up==down)return;
        if(up && halves<199)++halves;
        if(down && halves>1)--halves;
    }
};
struct Driver {
    uintptr_t world=0,machine=0;
    unsigned body=0,step=0;
    bool same(Driver v)const{
        return machine && machine==v.machine && world==v.world && body==v.body && v.step>=step;
    }
};
struct Input {
    float tip,kg,manual,gain,dt,limit,speed,hingeTarget;
    bool boundMoving=false;
    bool valid()const{
        return limit>10*rad && limit<=110*rad && tip>=-5*rad && tip<=limit+5*rad &&
            kg>=0 && kg<1e6f && fabsf(manual)<=1.01f && gain>=0 && gain<=10 &&
            dt>0 && dt<=.25f && speed>0 && speed<=10 &&
            hingeTarget>=-.01f && hingeTarget<=limit+.01f;
    }
};
inline Input readInput(uintptr_t m,float manual,float gain,float dt){
    auto spec=read<uintptr_t>(m+layout.hauler.f.spec),joints=read<uintptr_t>(m+layout.hauler.f.joints);
    if(!spec || !joints)return {};
    return {read<float>(m+layout.hauler.f.tip),read<float>(m+layout.hauler.f.kg),manual,gain,dt,
            read<float>(spec+layout.hauler.f.maxTip)*rad,read<float>(spec+layout.hauler.f.rate),read<float>(joints+layout.hauler.f.target)};
}
enum class Phase { Armed, Metering, Closing };
// Rounding to tenths of a tonne shows 0.0 below 50 kg. Use the same
// boundary for a stable trace after discharge, never a rounded angle
// for the initial trigger. The controller runs on simulation time.
constexpr float traceKg=50.f,closedAngle=.04f*rad;
struct Controller {
    Driver driver{};
    Rate rate{};
    Phase phase=Phase::Armed;
    float minimum=0,window=0,lost=0,flow=0,empty=0;
    float trace=0,reload=0,settled=0;
    bool flowing=false,wake=false,launching=false,waitForLow=false;
    bool enabled()const{return driver.machine!=0;}
    void reset(Driver next={}){
        auto target=rate;
        *this={};driver=next;rate=target;
    }
    void controls(Driver seat,bool toggle,bool up,bool down){
        if(!driver.same(seat))reset();
        if(!seat.machine)return;
        if(toggle)reset(enabled()?Driver{}:seat);
        if(enabled())driver=seat;
        rate.adjust(up,down);
    }
    // Measure net mass loss on the simulation clock. A weigh-in that
    // bounces up and back must not register as a second discharge.
    void weigh(float kg,float dt){
        if(kg<minimum){
            lost+=minimum-kg;minimum=kg;
            if(lost>=.5f)flowing=true;
        }
        window+=dt;
        if(window>=.10f-.000001f){
            float measured=lost*(.001f/window);
            flow+=(measured-flow)*(window/(.16f+window));
            window=lost=0;
        }
    }
    float drive(const Input& in){
        wake=false;
        if(!enabled())return in.manual;
        if(!in.valid()){reset();return in.manual;}
        // A driver returning to a raised bed gets the armed switch back,
        // never an unsolicited continuation of the previous dump.
        if(waitForLow){
            if(in.tip>10*rad || in.manual< -neutralLimit || (in.boundMoving && in.manual<=neutralLimit))
                return fabsf(in.manual)>neutralLimit?in.manual:0.f;
            waitForLow=false;
        }
        const bool moved=in.boundMoving || fabsf(in.manual)>neutralLimit;
        // The driver must be able to lift through 10 degrees. Only the
        // original continuous lift is allowed to finish before takeover.
        // Never feed centered stick drift back into a seated bed.
        if(phase==Phase::Armed){
            if(moved && in.manual>=-neutralLimit && (in.tip<=10*rad || launching)){
                launching=true;
                return in.manual>neutralLimit?in.manual:0;
            }
            launching=false;
            if(!moved && in.tip<=10*rad)return 0;
        }
        // Apply this to both directions on every assisted step, including
        // empty confirmation, descent through 10 degrees and settling.
        if(moved){
            reset();
            return in.manual;
        }
        if(phase==Phase::Armed){
            phase=Phase::Metering;
            minimum=in.kg;
        }
        if(phase==Phase::Metering){
            empty=in.kg<.5f?empty+in.dt:0;
            // A full-size load can leave a little loose residue. Do not
            // close on a small fresh load before giving it a chance to spill.
            bool finishing=flowing || in.tip>=in.limit-rad || in.hingeTarget>=in.limit-.005f;
            if(in.kg>=traceKg || !finishing || in.kg<minimum-.5f)trace=0;
            else trace+=in.dt;
            if(empty>=.25f-.000001f || trace>=.50f-.000001f)phase=Phase::Closing;
            // Hold the minimum through a fleeting zero sample.
            weigh(empty>0 && phase==Phase::Metering?minimum:in.kg,in.dt);
            if(phase==Phase::Metering && empty>0)return 0;
            if(phase==Phase::Closing)flow=0;
        }
        if(phase==Phase::Closing){
            // A particle bouncing back onto the load sensor should not
            // reverse the hoist. Stop for a genuinely new load.
            if(in.kg>=traceKg){
                settled=0;reload+=in.dt;
                if(reload>=.2f-.000001f)reset(driver);
                return 0;
            }
            reload=0;
            // The target can reach zero before the physical bed. A further
            // nonzero velocity then makes the game clamp the target back
            // toward the current angle. Hold the zero target and keep the
            // hinge awake until the measured angle also settles at zero.
            bool atStop=in.hingeTarget<=.00001f;
            if(atStop && in.tip<=closedAngle){
                settled+=in.dt;
                if(settled>=.10f-.000001f){reset(driver);return 0;}
            }else settled=0;
            if(in.gain<=.0001f)return 0;
            wake=true;
            return atStop?0.f:-1.f;
        }
        // Approach the material's breakaway angle, then regulate the bed's
        // angular velocity using the measured flow error. Gravity continues
        // to discharge on hold, so ease back when flow exceeds the target.
        float desired=rate.target();
        float demand=clamp((desired-flow)/desired,-1.f,1.f);
        float dps=0;
        if(!flowing){
            dps=in.tip<17*rad?12.f:clamp(2.f+desired,2.5f,12.f);
        }else if(fabsf(demand)>.045f){
            dps=demand*clamp(1.4f+desired*1.2f,2.f,12.f);
        }
        if((dps>0 && in.hingeTarget>=in.limit-.00001f) ||
           (dps<0 && in.tip<=10.5f*rad))return 0;
        if(in.gain<=.0001f)return 0;
        float axis=clamp(dps*rad/(in.speed*in.gain),-1.f,1.f);
        wake=axis!=0;
        return axis;
    }
};
}
