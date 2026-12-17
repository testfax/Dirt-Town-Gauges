// Run the same control and callback bodies as the DLL against a simulated
// actuator. The simple flow models exercise feedback, not game calibration.
#include "preferences.hpp"
#include "auto_dump.hpp"
#include "hauler.hpp"
#include <cstdio>
#include <cassert>
#include <initializer_list>
#include <limits>
#include <chrono>
using namespace bucket;
using namespace bucket::hauler;
#define __try try
#define __except(x) catch(...)
#define SRWLOCK_INIT 0
using SRWLOCK=int;
void AcquireSRWLockExclusive(int* v){assert(!*v);*v=1;}
void ReleaseSRWLockExclusive(int* v){assert(*v);*v=0;}
void AcquireSRWLockShared(int* v){AcquireSRWLockExclusive(v);}
void ReleaseSRWLockShared(int* v){ReleaseSRWLockExclusive(v);}
struct Key {bool pending;bool pressed(){bool v=pending;pending=false;return v;}} actions[6];
struct Api {
    int session=0,player=0,sim=0,calls=0;
    int Session(int* p){*p=player;++calls;return session;}
    int Simulator(uintptr_t,uintptr_t){return sim;}
} api,*ml=&api;
using ActivateBody=void(*)(uintptr_t,uint32_t,bool);
uintptr_t game;
#include "hauler_runtime.hpp"
static uint8_t world[0x19000]{},rig[0x1900]{},spec[0xa00]{},joints[0x80]{};
static uintptr_t w=uintptr_t(world),m=uintptr_t(rig);
static unsigned calls=0,posts=0,wakes=0;
static float output=0;
template<class T>void put(uintptr_t a,T v){memcpy((void*)a,&v,sizeof v);}
void original(uintptr_t,float axis,float gain,float dt){
    assert(!assist::guard && gain==1 && dt==.01f);++calls;output=axis;
}
void after(uintptr_t,uintptr_t){assert(!assist::guard);++posts;}
void activate(uintptr_t physics,unsigned body,bool on){
    assert(!assist::guard && physics==42 && body==11+(wakes%3) && on);++wakes;
}
void tick(bool toggle=false,bool up=false,bool down=false,uintptr_t machine=m){
    actions[3].pending=toggle;actions[4].pending=up;actions[5].pending=down;
    assist::tick(w,machine);
}
float step(float degrees,float kg,float in,uintptr_t machine=m){
    put(m+0x1394,degrees*rad);put(m+0x13ac,kg);put(uintptr_t(joints)+0x10,degrees*rad);
    auto c=calls;assist::hoist(machine,in,1,.01f);assist::post(machine,42);
    assert(calls==c+1 && posts==calls);return output;
}
float shown(){
    Readout v{};assist::show(m,v);return v.targetRate;
}
void binding(){
    game=uintptr_t(activate)-16;layout.hauler.wake=16;
    layout.hauler.table=24;
    put(m,game+layout.hauler.table);put(m+layout.stock.classSource,ItemId{"hauler_22",9});
    put(m+0x1158,uintptr_t(spec));put(m+0x1780,uintptr_t(joints));
    put(m+0x1168,11u);put(m+0x116c,12u);put(m+0x1170,13u);
    put(uintptr_t(spec)+0x890,60.f);put(uintptr_t(spec)+0x894,.2f);
    put(w+0x16d44,44u);
    assist::ready=true;assist::originalHoist=(void*)original;assist::originalPost=(void*)after;
    for(unsigned i=0;i<20000;i++){tick();assert(step(30,4000,.4f)==.4f);}
    assert(!api.calls && !wakes && !shown());
    tick(true);assert(shown()==3);
    put(m+layout.stock.classSource,ItemId{"hauler_mod",10});
    assert(step(20,3000,.41f)==.41f && !shown() && !wakes);
    put(m+layout.stock.classSource,ItemId{"hauler_22",9});tick(true);assert(shown()==3);
    tick(false,true);assert(shown()==3.5f);
    tick(false,true,true);assert(shown()==3.5f);
    tick(false,false,true);assert(shown()==3);
    assert(step(9.99f,4000,.7f)==.7f && step(10,4000,0)==0 && !wakes);
    assert(step(10.001f,4000,0)>0 && wakes==3);
    assert(step(30,4000,.42f,m+8)==.42f && wakes==3);
    tick(true);assert(!shown() && step(34,3400,.4f)==.4f);
    tick(true);assert(step(40,3400,-.5f)==-.5f && !shown());
    tick(true);assert(step(40,-1,0)==0 && !shown());
    tick(true);step(40,std::numeric_limits<float>::quiet_NaN(),0);assert(!shown());
    tick(true);tick(false,false,false,0);assert(!shown());
    tick();assert(shown()==3 && step(35,5000,0)==0);
    tick(false,true);assert(shown()==3.5f);
    uint8_t spare[sizeof rig];memcpy(spare,rig,sizeof rig);
    auto other=uintptr_t(spare);put(other+layout.stock.classSource,ItemId{"hauler_45",9});
    tick(false,false,false,other);assert(!assist::selected());
    tick(true,false,true,other);assert(assist::selected()==other && assist::control.rate.target()==2.5f);
    tick();assert(shown()==3.5f);
    for(int i=0;i<60;++i)assert(!step(32,6000,0));
    assert(step(32,6000,-.5f)==-.5f && step(9,6000,-.5f)==-.5f);
    assert(step(5,6000,-.5f)==-.5f && step(0,6000,0)==0 && shown()==3.5f);
    assert(step(15,5500,0)>0);
    tick(false,false,false,other);assert(assist::control.rate.target()==2.5f);
    tick();assert(shown()==3.5f && !step(15,5500,0));
    puts("PASS. Independent Auto Dump switches and 0.5 t/s targets. Re-entering above 10 degrees waits for a fresh cycle.");
    put(w+0x16d44,2u);tick();assert(!shown());
    tick(true);put(m+0x1168,22u);assert(step(30,1000,.6f)==.6f && !shown());
    put(m+0x1168,11u);
    api.session=1;api.player=1;api.sim=0;
    tick(true);assert(!shown());
    api.sim=1;tick(true);assert(shown()==3);
    api.sim=0;tick();assert(!shown() && step(35,1000,0)==0);
    api.session=0;tick();assert(shown()==3 && !step(36,1000,0) && !step(5,1000,0));
    for(int i=0;i<30;i++)assert(step(36,1000,0)>=0);
    for(int i=0;i<24;i++)assert(step(36,0,0)==0);
    step(36,1000,0);assert(assist::control.phase==Phase::Metering);
    assert(assist::control.minimum==1000 && assist::control.flow==0);
    for(int i=0;i<25;i++)step(36,0,0);
    assert(output<0 && assist::control.phase==Phase::Closing);
    step(32,1000,0);assert(output==0 && assist::control.phase==Phase::Closing);
    assert(step(32,1,0)<0);
    for(int i=0;i<20;i++)assert(step(32,1000,0)==0);
    assert(assist::control.phase==Phase::Armed);
    assert(step(32,1000,0)>0);
    for(int i=0;i<25;i++)step(36,0,0);
    assert(step(5,0,.10f)<0 && step(1.47f,0,-.10f)<0);
    for(int i=0;i<10;i++)assert(step(0,0,.1f)==0);
    assert(assist::control.phase==Phase::Armed && shown()==3);
    assert(step(0,0,-.1f)==0 && step(0,10000,1)==1 && shown()==3);
    assert(step(11,10000,1)==1 && assist::control.phase==Phase::Armed);
    assert(step(11,10000,0)>0 && assist::control.phase==Phase::Metering);
    assist::setMoving(true); // hardware control held at a hydraulic stop
    assert(step(60,10000,0)==0 && !shown());
    tick(true);
    assert(step(15,10000,0)>0 && shown()==3);
    tick(true);
    puts("PASS. Hauler hooks, power, empty debounce, reloading, held raise, vehicle, authority and world changes. Inactive for 20000 ticks with no session or wake calls.");
}
void extremes(){
    Rate r;
    for(int i=0;i<500;i++)r.adjust(false,true);
    assert(r.target()==.5f);
    for(int i=1;i<=199;i++){
        assert(r.target()==i*.5f);
        r.adjust(true,false);
    }
    assert(r.target()==99.5f);
    Controller a;
    a.controls({1,1,1,1},true,false,false);
    Input in{30*rad,20000,0,1,1.f/60,60*rad,.25f,30*rad};
    float before=a.drive(in);
    for(int i=0;i<60;i++){in.kg-=100;a.drive(in);}
    assert(before>0 && a.flow>5.7f && a.drive(in)<0);
    for(int i=0;i<10;i++)a.controls(a.driver,false,true,false);
    assert(a.drive(in)>0);
    in.gain=0;assert(a.drive(in)==0);
    in.gain=1;in.hingeTarget=in.limit;assert(a.drive(in)==0);
    in.dt=-1;assert(a.drive(in)==0 && !a.enabled());
    in.dt=.01f;in.hingeTarget=15*rad;in.kg=0;
    a.controls({1,1,1,1},true,false,false);
    for(int i=0;i<26;i++)a.drive(in);
    assert(a.phase==Phase::Closing);
    assert(a.drive(in)<0);
    puts("PASS. 199 exact half-tonne rates, limits, rate reversal, mid-cycle adjustment, empty start and invalid samples.");
}
void cycles(){
    int runs=0;
    for(float dt:{1/30.f,1/60.f,1/120.f,1/240.f})
    for(float slope:{.45f,1.5f,3.f})for(unsigned halves:{1u,4u,6u,10u}){
        Controller c{};c.controls({2,1,3,0},true,false,false);c.rate.halves=halves;
        Input v{0,18000,1,1,dt,60*rad,.21f,0};
        float start=0,end=0,kgAtStart=0;
        bool closing=false,done=false;
        for(unsigned i=0;i<unsigned(90/dt);i++){
            if(v.tip>10*rad)v.manual=0;
            float lever=c.drive(v);
            assert(fabsf(lever)<=1 && c.enabled());
            float delta=clamp(lever*dt*v.speed,-.005f,.005f);
            v.tip=v.hingeTarget=clamp(v.tip+delta,0,v.limit);
            // As the load drops the simulated material needs a steeper angle.
            float discharge=fmaxf(0,slope*(v.tip/rad-22-6*(1-v.kg/18000)));
            v.kg=fmaxf(0,v.kg-discharge*1000*dt);
            if(!start && v.kg<16900){start=i*dt;kgAtStart=v.kg;}
            if(!end && !v.kg)end=i*dt;
            if(c.phase==Phase::Closing){assert(v.kg<.5f);closing=true;}
            if(closing && c.phase==Phase::Armed){assert(v.tip==0);done=true;break;}
        }
        assert(done && end>start && start>0);
        float average=kgAtStart*.001f/(end-start);
        assert(average>.72f*c.rate.target() && average<1.28f*c.rate.target());
        ++runs;
    }
    printf("PASS. %d simulated full dump and close cycles with varying step rates, flow models and targets.\n",runs);
}
void pulseLoad(){
    // A slow target must reduce the hoist even with discrete grain packets.
    Controller c;c.controls({2,1,3,0},true,false,false);c.rate.halves=1;
    Input v{24*rad,20000,0,1,.01f,58*rad,.21f,24*rad};
    unsigned slow=0,fast=0;
    for(int i=0;i<500;i++){
        if(i%10==0)v.kg-=100;
        if(i==250)c.controls(c.driver,false,true,false);
        if(i==251)c.controls(c.driver,false,true,false);
        float result=c.drive(v);
        if(i>100 && i<250 && result<0)slow++;
        if(i>300 && result>0)fast++;
    }
    assert(slow>120 && fast>175 && c.rate.target()==1.5f);
    for(int i=0;i<500;i++)c.drive(v);
    assert(c.drive(v)>0);
    printf("PASS. Discrete discharge feedback, step changes and recovery after flow stops.\n");
}
void overrides(){
    unsigned runs=0;
    for(int stage=0;stage<5;++stage)for(float direction:{-1.f,1.f}){
        for(float amount:{0.f,.01f,.099999f,.1f,nextafterf(.1f,1.f),.2f,1.f}){
            Controller c;
            c.controls({1,1,1,1},true,false,false);
            Input in{34*rad,1000,0,1,.01f,60*rad,.2f,34*rad};
            c.drive(in);
            if(stage>0){
                in.kg=0;
                for(int i=0;i<(stage==1?10:26);++i)c.drive(in);
            }
            if(stage==3)in.tip=in.hingeTarget=5*rad;
            if(stage==4)in.hingeTarget=0;
            assert(c.phase==(stage>=2?Phase::Closing:Phase::Metering));
            in.manual=direction*amount;
            auto centered=c;Input zero=in;zero.manual=0;
            auto expected=centered.drive(zero);
            auto result=c.drive(in);
            if(amount<=.1f){
                assert(c.enabled() && result==expected);
            }else{
                assert(!c.enabled() && result==in.manual && !c.wake);
                assert(c.drive(zero)==0 && !c.enabled());
            }
            ++runs;
        }
    }
    printf("PASS. %u override checks, both signs, exact 10 percent, next float, metering, empty confirmation, descent and final settle.\n",runs);
}
void returnTests(){
    unsigned runs=0;
    for(float dt:{1/30.f,1/60.f,1/120.f,1/240.f})
    for(float residue:{0.f,.5f,3.f,23.f,49.99f}){
        Controller c;c.controls({1,1,1,1},true,false,false);
        Input v{55*rad,14000,0,1,dt,60*rad,.24f,55*rad};
        c.drive(v);v.kg=residue;
        for(int i=0;i<int(1/dt);i++)c.drive(v);
        assert(c.phase==Phase::Closing && c.wake);
        v.gain=0;assert(c.drive(v)==0 && !c.wake);
        v.gain=1;
        bool near=false,done=false;
        // The measured hinge follows its target with a delay. With motion
        // commanded, the game limits the target to ±.005 rad from actual.
        for(int i=0;i<int(30/dt);++i){
            v.manual=(i%2?.1f:-.1f);
            auto lever=c.drive(v);
            assert(c.enabled() && lever<=0);
            if(c.phase==Phase::Armed){
                assert(v.tip<=closedAngle && v.hingeTarget<=.00001f);
                done=true;break;
            }
            assert(c.wake);
            if(v.tip<=2*rad && v.tip>.1f*rad)near=true;
            if(lever!=0)v.hingeTarget=fmaxf(0,clamp(v.hingeTarget+v.speed*lever*dt,v.tip-.005f,v.tip+.005f));
            v.tip+=(v.hingeTarget-v.tip)*(dt/(.034f+dt));
        }
        assert(near && done);
        ++runs;
    }
    Controller c;c.controls({1,1,1,1},true,false,false);
    Input in{16*rad,45,0,1,.01f,60*rad,.2f,16*rad};
    for(int i=0;i<150;i++)assert(c.drive(in)>0);
    in.tip=in.hingeTarget=in.limit;
    in.kg=50;
    for(int i=0;i<150;i++)assert(c.drive(in)==0 && c.phase==Phase::Metering);
    in.kg=49;
    for(int i=0;i<60;i++)c.drive(in);
    assert(c.phase==Phase::Closing);
    in.hingeTarget=0;in.tip=1.47f*rad;
    for(int i=0;i<200;i++)assert(c.drive(in)==0 && c.wake && c.phase==Phase::Closing);
    in.tip=.03f*rad;
    for(int i=0;i<9;i++){c.drive(in);assert(c.phase==Phase::Closing);}
    in.tip=.06f*rad;c.drive(in);
    in.tip=.03f*rad;
    for(int i=0;i<10;i++)c.drive(in);
    assert(c.phase==Phase::Armed);
    printf("PASS. %u empty returns including payload residue, power interruption, delayed hinge, measured zero confirmation, noise and second lift.\n",runs);
}
#include "fixtures.hpp"
void relocatedInput(){
    auto& f=layout.hauler.f;
    auto saved=f;
    f.spec=0x11a8;f.joints=0x1820;f.target=0x18;f.tip=0x1398;f.kg=0x1500;
    f.maxTip=0x8c0;f.rate=0x8c4;
    put(m+f.spec,uintptr_t(spec));put(m+f.joints,uintptr_t(joints));
    put(m+f.kg,7200.f);put(m+f.tip,27.f*rad);
    put(m+saved.kg,-1.f);put(m+saved.tip,0.f);
    put(uintptr_t(spec)+f.maxTip,60.f);put(uintptr_t(spec)+f.rate,.18f);
    put(uintptr_t(joints)+f.target,20.f*rad);
    const auto in=readInput(m,0,1,.01f);
    assert(in.valid() && in.kg==7200 && in.tip==27.f*rad && in.hingeTarget==20.f*rad);
    assert(in.limit==60.f*rad && in.speed==.18f);
    f=saved;
    memset(rig,0,sizeof rig);memset(spec,0,sizeof spec);memset(joints,0,sizeof joints);
    puts("PASS. Auto Dump reads relocated fields while obsolete offsets contain invalid values.");
}
int main(){mockFields(layout);relocatedInput();
    binding();extremes();cycles();pulseLoad();overrides();returnTests();
}
