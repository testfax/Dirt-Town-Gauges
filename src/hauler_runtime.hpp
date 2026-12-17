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
    if(!selected() && !toggle && !up && !down)return;
    if(!machine){clear();return;}
    int player=0;
    if(ml->Session(&player) && (player<0 || ml->Simulator(site,machine)!=player)){
        clear();return;
    }
    hauler::Driver seat{site,machine,read<unsigned>(machine+0x1168),read<unsigned>(site+0x16d44)};
    AcquireSRWLockExclusive(&guard);
    control.controls(seat,toggle,up,down);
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
            auto input=hauler::readInput(m,manual,gain,dt);
            input.boundMoving=__atomic_load_n(&boundMoving,__ATOMIC_ACQUIRE);
            auto body=read<unsigned>(m+0x1168);
            AcquireSRWLockExclusive(&guard);
            if(control.driver.machine==m){
                if(control.driver.body==body)axis=control.drive(input);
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
                if(read<unsigned>(m+0x1168)==body && selected()==m){
                    auto activate=(ActivateBody)(game+layout.hauler.wake);
                    activate(physics,body,true);
                    activate(physics,read<unsigned>(m+0x116c),true);
                    activate(physics,read<unsigned>(m+0x1170),true);
                }
            } __except(EXCEPTION_EXECUTE_HANDLER){clear();}
        }
    }
    ((Post)originalPost)(m,physics);
}
}
