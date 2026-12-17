#pragma once
// Included inside the mod's private namespace. Call the stock hoist and
// suspension update once apiece even if the controller is unavailable.
namespace assist {
using Hoist=void(*)(uintptr_t,float,float,float);
using Post=void(*)(uintptr_t,uintptr_t);
void *originalHoist=nullptr,*originalPost=nullptr;
bool ready=false;
SRWLOCK guard=SRWLOCK_INIT;
hauler::Controller control{};
struct Options {hauler::Rate rate{};bool enabled=false;};
SeatMemory<Options> settings{};
uintptr_t owner=0;
bool boundMoving=false;
void setMoving(bool moving){
    __atomic_store_n(&boundMoving,moving,__ATOMIC_RELEASE);
}
uintptr_t selected(){
    // One acquire load is the entire added check on an unselected hoist.
    return __atomic_load_n(&owner,__ATOMIC_ACQUIRE);
}
void publishOwner(){
    if(selected()!=control.driver.machine){
        setMoving(false);
        __atomic_store_n(&owner,control.driver.machine,__ATOMIC_RELEASE);
    }
}
void clear(){
    if(!selected())return;
    AcquireSRWLockExclusive(&guard);
    control.reset();
    publishOwner();
    ReleaseSRWLockExclusive(&guard);
}
// Only tick obtains a controlled machine from the game. The physics hooks
// compare identities and read the argument they just received, never a
// stored machine pointer. No game call is made with the lock held.
void tick(uintptr_t site,uintptr_t machine){
    if(!ready)return;
    bool toggle=actions[3].pressed(),up=actions[4].pressed(),down=actions[5].pressed();
    unsigned body=machine?read<unsigned>(machine+layout.hauler.f.body):0;
    auto& saved=settings.value;
    // A manual override in the physics callback turns off this cab's switch.
    if(settings.machine && !selected())saved.enabled=false;
    bool entered=settings.visit(site,machine,body);
    if(entered)clear();
    if(!machine || (!saved.enabled && !toggle && !up && !down))return;
    int player=0;
    if(ml->Session(&player) && (player<0 || ml->Simulator(site,machine)!=player)){
        settings.leave();clear();return;
    }
    hauler::Driver seat{site,machine,body,read<unsigned>(site+layout.hauler.f.time)};
    AcquireSRWLockExclusive(&guard);
    if(!control.enabled()){
        control.rate=saved.rate;
        if(entered && saved.enabled){control.reset(seat);control.waitForLow=true;}
    }
    control.controls(seat,toggle,up,down);
    saved={control.rate,control.enabled()};
    publishOwner();
    ReleaseSRWLockExclusive(&guard);
}
void show(uintptr_t m,hauler::Readout& v){
    if(!m || selected()!=m)return;
    AcquireSRWLockShared(&guard);
    if(control.driver.machine==m){
        v.targetRate=control.rate.target();
        if(control.phase==hauler::Phase::Metering || control.phase==hauler::Phase::Closing)
            v.rate=control.flow;
    }
    ReleaseSRWLockShared(&guard);
}
void hoist(uintptr_t m,float manual,float gain,float dt){
    float axis=manual;
    if(m && selected()==m){
        __try {
            auto valid=stockMachine(game,m,layout.hauler.table,Equipment::Hauler);
            auto input=valid?hauler::readInput(m,manual,gain,dt):hauler::Input{};
            input.boundMoving=__atomic_load_n(&boundMoving,__ATOMIC_ACQUIRE);
            auto body=valid?read<unsigned>(m+layout.hauler.f.body):0;
            AcquireSRWLockExclusive(&guard);
            if(control.driver.machine==m){
                if(valid && control.driver.body==body)axis=control.drive(input);
                else control.reset();
                if(!control.enabled())publishOwner();
            }
            ReleaseSRWLockExclusive(&guard);
        } __except(EXCEPTION_EXECUTE_HANDLER){clear();axis=manual;}
    }
    ((Hoist)originalHoist)(m,axis,gain,dt);
}
// With a centered lever the usual chassis wake calls can be skipped.
// Wake the bed itself too, including once its payload force has gone.
// At the next call in the same step we have both the machine and physics.
void post(uintptr_t m,uintptr_t physics){
    if(m && physics && selected()==m){
        AcquireSRWLockExclusive(&guard);
        bool wake=control.driver.machine==m && control.wake;
        unsigned body=control.driver.body;
        if(wake)control.wake=false;
        ReleaseSRWLockExclusive(&guard);
        if(wake){
            __try {
                if(stockMachine(game,m,layout.hauler.table,Equipment::Hauler) &&
                   read<unsigned>(m+layout.hauler.f.body)==body && selected()==m){
                    auto activate=(ActivateBody)(game+layout.hauler.wake);
                    activate(physics,body,true);
                    activate(physics,read<unsigned>(m+layout.hauler.f.body+4),true);
                    activate(physics,read<unsigned>(m+layout.hauler.f.body+8),true);
                }
            } __except(EXCEPTION_EXECUTE_HANDLER){clear();}
        }
    }
    ((Post)originalPost)(m,physics);
}
}
