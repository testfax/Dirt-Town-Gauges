#pragma once
// Exercise both new switches through the same calls as the plugin.
namespace rotorTest {
using namespace bucket;
constexpr uint64_t speedA=0x3f4000003f800000ULL,speedB=0x400000003f000000ULL;
unsigned calls=0;
rotator::Pair last{};
void original(uintptr_t,uintptr_t physics,float a,float b,float ia,float ib,float pa,float pb,
              uint64_t ga,uint64_t gb,float dt){
    ++calls;last={a,b};
    assert(physics==77 && ia==5 && ib==7 && pa==1 && pb==.75f && ga==speedA && gb==speedB && dt==.01f);
}
void run(){
    auto& p=layout.excavator.rot;
    // Non-stock offsets to ensure that the runtime uses the discovered fields.
    p={0x100,0x108,0x208,0x2c0,0x28,0x40,0x120,0x180,1,2,128,0x301,5,6};
    alignas(8) uint8_t objects[2][0x300]{},links[0x100]{},settings[0x200]{};
    uintptr_t unit=uintptr_t(objects),other=uintptr_t(objects[1]),j=uintptr_t(links),spec=uintptr_t(settings);
    put(unit,0,spec);put(unit,p.links,j);put(spec,p.tiltRate,.8f);put(spec,p.turnRate,2.4f);
    auto drive=[&](uintptr_t id,float a,float b){
        auto before=calls;
        wrist::motor(id,77,a,b,5,7,1,.75f,speedA,speedB,.01f);
        assert(calls==before+1);
        return last;
    };
    auto tick=[](bool reset,bool lock){
        actions[6].value=reset;actions[7].value=lock;
        digger::tick(scene);
    };
    auto status=[&](bool fitted,bool lock,bool ring){
        assert(digger::identify(scene,m)==m);
        assert(digger::cab.rotatorFitted==fitted && digger::cab.rotatorLocked==lock);
        assert(digger::cab.depthPerception==ring);
        Point pos{};auto before=stateCalls;
        digger::text<1>((void*)1,(void*)2,24,&pos,0,"-2.13",nullptr,0,nullptr);
        assert(stateCalls-before==(fitted?2:1) && on==(fitted?lock:ring));
    };
    ml->current=m;
    wrist::ready=true;wrist::originalMotor=(void*)original;
    put(m,p.unit,unit);put(m,p.fitted,uint8_t(0));
    tick(true,true);status(false,false,false);
    assert(!wrist::active() && drive(unit,.4f,-.9f).tilt==.4f);
    put(m,p.fitted,uint8_t(1));tick(false,false);status(true,false,false);
    assert(!wrist::active());
    actions[2].value=true;
    tick(false,true);status(true,true,true);
    auto x=drive(unit,.7f,-.9f);
    assert(x.tilt==0 && x.turn==0);
    checkChart(184);
    for(bool manualLock:{true,false}){
        if(manualLock!=bool(wrist::locked()))tick(false,true);
        tick(true,false);assert(wrist::controller.resetting);
        put(m,p.grade,uint8_t(1));tick(false,false);
        assert(wrist::automatic()==m && !wrist::active() && !wrist::controller.resetting);
        assert(digger::identify(scene,m)==m && digger::cab.rotatorAuto);
        Point pos{};
        digger::text<1>((void*)1,(void*)2,24,&pos,0,"-2.13",nullptr,0,nullptr);
        assert(automatic);
        for(float a:{-.87f,0.f,.62f})for(float b:{-1.f,0.f,.74f}){
            x=drive(unit,a,b);assert(x.tilt==a && x.turn==b);
        }
        tick(true,true);assert(!wrist::active() && !wrist::controller.resetting);
        ml->current=0;tick(false,false);assert(!wrist::available());
        ml->current=m;tick(false,false);assert(wrist::automatic()==m);
        put(m,p.grade,uint8_t(0));tick(false,false);
        assert(!wrist::automatic());status(true,manualLock,true);
        x=drive(unit,.4f,-.9f);
        assert(x.tilt==(manualLock?0.f:.4f) && x.turn==(manualLock?0.f:-.9f));
    }
    tick(false,true);status(true,true,true);
    digger::enlarged=false;status(true,true,true);checkChart(100);
    digger::enlarged=true;
    x=drive(other,.7f,-.9f);assert(x.tilt==.7f && x.turn==-.9f);
    put(unit,p.angles,rotator::Pair{.32f,-1.5f});
    put(j,p.tiltTarget,.32f);put(j,p.turnTarget,-1.5f);
    tick(true,false);x=drive(unit,1,-1);
    assert(x.tilt<0 && x.turn>0 && wrist::locked()==m);
    put(unit,p.angles,rotator::Pair{});
    put(j,p.tiltTarget,0.f);put(j,p.turnTarget,0.f);
    for(unsigned i=0;i<15;i++){x=drive(unit,1,-1);assert(!x.tilt && !x.turn);}
    assert(!wrist::controller.resetting && wrist::locked()==m);
    tick(false,true);status(true,false,true);
    x=drive(unit,.38f,.9f);assert(x.tilt==.38f && x.turn==.9f);
    tick(true,false);x=drive(unit,.11f,.08f);
    assert(x.tilt==.11f && x.turn==.08f && !wrist::active());
    tick(false,true);put(m,p.unit,other);tick(false,false);status(true,false,true);
    assert(!wrist::active());
    put(m,p.unit,unit);tick(false,false);assert(!wrist::locked());
    tick(false,true);status(true,true,true);
    put(m,p.fitted,uint8_t(0));tick(false,false);status(false,false,true);
    assert(!wrist::active() && !wrist::available());
    put(m,p.fitted,uint8_t(1));ml->online=1;ml->sim=1;ml->local=2;
    tick(true,true);assert(!wrist::active() && !wrist::available());
    ml->sim=2;tick(false,true);assert(wrist::locked()==m);
    ml->sim=0;tick(false,false);assert(!wrist::locked() && !wrist::active());
    ml->online=0;tick(true,false);assert(wrist::active());
    ml->current=0;tick(false,false);status(false,false,false);
    assert(!wrist::active() && !wrist::locked());
    ml->current=m;tick(false,false);status(true,true,true);
    assert(!wrist::controller.resetting);
    uint8_t spare[sizeof machine]{};memcpy(spare,machine,sizeof spare);
    auto b=uintptr_t(spare);put(b,p.unit,other);put(b,layout.stock.classSource,ItemId{"excavator_4",11});
    ml->current=b;tick(false,false);
    assert(wrist::available()==b && !wrist::locked() && !digger::enabledMachine());
    ml->current=m;tick(false,false);status(true,true,true);
    put(scene,layout.siteTick,55u);tick(false,false);
    put(scene,layout.siteTick,2u);tick(false,false);status(true,false,false);
    puts("PASS. Yellow Auto passes tilt only, turn only, both and neutral from either prior lock state. Re-entry, direct swap and reset interruption.");
    puts("PASS. Tiltrotator mounted, lock, reset while locked, unlock, override, swap, detach, exit, independent switches and remote authority.");
}
void motion(){
    unsigned count=0;
    for(float tilt:{-40.f,0.f,26.f})for(float turn:{-179.f,-71.f,0.f,65.f,179.f,270.f})
    for(float dt:{1.f/30,1.f/60,1.f/120,1.f/240})for(bool lock:{false,true}){
        rotator::Sample s{};
        s.angle=s.target={tilt*rad,turn*rad};s.speed={1.f,1.8f};s.dt=dt;
        rotator::Controller c;c.command(true,lock);
        for(int i=0;i<6000 && c.resetting;i++){
            auto input=c.step(lock?rotator::Pair{-.9f,1.f}:rotator::Pair{},s);
            auto move=[&](float& actual,float& target,float axis,float speed){
                assert(fabsf(axis)<=1);
                if(!axis){target=actual;return;}
                target=clamp(target+axis*speed*dt,actual-.005f,actual+.005f);
                actual+=(target-actual)*.8f;
                if(fabsf(actual)>3.141593f){
                    float adjusted=rotator::wrapped(actual);
                    target+=adjusted-actual;actual=adjusted;
                }
            };
            move(s.angle.tilt,s.target.tilt,input.tilt,s.speed.tilt);
            move(s.angle.turn,s.target.turn,input.turn,s.speed.turn);
        }
        assert(!c.resetting && c.locked==lock && c.settled>=.12f && c.elapsed<30);
        assert(fabsf(s.angle.tilt)<=.04f*rad && fabsf(s.angle.turn)<=.04f*rad);
        ++count;
    }
    rotator::Controller c;c.command(true,false);
    rotator::Sample s{{.3f,.5f},{.3f,.5f},{0,0},.05f};
    for(int i=0;i<610;i++){auto out=c.step({},s);assert(!out.tilt && !out.turn);}
    assert(!c.resetting);
    c.command(true,false);s.angle.turn=NAN;
    auto out=c.step({.01f,0},s);assert(!c.resetting && out.tilt==.01f);
    printf("PASS. %u combined tilt/turn returns to 0.0 degrees, wrap, variable rates, timeout and invalid sensors.\n",count);
}
}
