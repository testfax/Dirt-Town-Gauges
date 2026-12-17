#pragma once
// Included in the mod's private namespace. The seat and simulator are
// checked on tick. The hook dereferences only the rotator passed by the game.
namespace wrist {
using Motor=void(*)(uintptr_t,uintptr_t,float,float,float,float,float,float,uint64_t,uint64_t,float);
void* originalMotor=nullptr;
bool ready=false;
SRWLOCK guard=SRWLOCK_INIT;
struct Seat {
    uintptr_t site=0,machine=0,unit=0;
    bool operator==(Seat s)const{return site==s.site && machine==s.machine && unit==s.unit;}
};
Seat owner{};
rotator::Controller controller{};
uintptr_t availableCab=0,lockedCab=0,activeUnit=0,automaticCab=0;
uintptr_t automatic(){return __atomic_load_n(&automaticCab,__ATOMIC_ACQUIRE);}
uintptr_t available(){return __atomic_load_n(&availableCab,__ATOMIC_ACQUIRE);}
uintptr_t locked(){return __atomic_load_n(&lockedCab,__ATOMIC_ACQUIRE);}
uintptr_t active(){return __atomic_load_n(&activeUnit,__ATOMIC_ACQUIRE);}
void publish(){
    // Auto hands BOTH inputs to the unmodified game, including combined
    // movements. The manual lock is retained as a preference only.
    __atomic_store_n(&activeUnit,!controller.grade && (controller.locked || controller.resetting)?owner.unit:0,__ATOMIC_RELEASE);
    __atomic_store_n(&automaticCab,controller.grade?owner.machine:0,__ATOMIC_RELEASE);
    __atomic_store_n(&lockedCab,controller.locked?owner.machine:0,__ATOMIC_RELEASE);
    __atomic_store_n(&availableCab,owner.machine,__ATOMIC_RELEASE);
}
void clear(){
    if(!available())return;
    AcquireSRWLockExclusive(&guard);
    controller={};owner={};publish();
    ReleaseSRWLockExclusive(&guard);
}
void tick(uintptr_t site,uintptr_t excavator,DigSwitches& saved,bool entered){
    if(!ready)return;
    const bool reset=actions[6].pressed(),toggle=actions[7].pressed();
    const auto& p=layout.excavator.rot;
    auto unit=rotator::coupledUnit(excavator,p);
    if(excavator)saved.fit(unit);
    if(!unit){clear();return;}
    int local=0;
    if(ml->Session(&local) && (local<0 || ml->Simulator(site,excavator)!=local)){
        clear();return;
    }
    const Seat next{site,excavator,unit};
    const bool grade=p.autoGrade() && read<uint8_t>(excavator+p.grade)==1;
    if(!entered && owner==next && (automatic()==excavator)==grade && !reset && !toggle)return;
    AcquireSRWLockExclusive(&guard);
    if(entered || !(owner==next)){
        owner=next;controller={};controller.locked=saved.lock;
    }
    controller.grade=grade;
    if(grade)controller.resetting=false;
    else controller.command(reset,toggle);
    saved.lock=controller.locked;
    publish();
    ReleaseSRWLockExclusive(&guard);
}
void motor(uintptr_t unit,uintptr_t physics,float tilt,float turn,float inertiaA,float inertiaB,
           float powerA,float powerB,uint64_t tuneA,uint64_t tuneB,float dt){
    rotator::Pair output{tilt,turn};
    if(unit && active()==unit){
        rotator::Sample sample{};
        // A lock uses the game's neutral-axis brakes. Feedback is needed
        // only during a reset. Keep native reads outside the critical section.
        AcquireSRWLockShared(&guard);
        bool resetting=controller.resetting && owner.unit==unit;
        ReleaseSRWLockShared(&guard);
        if(resetting){
            __try {sample=rotator::measure(unit,powerA,powerB,tuneA,tuneB,dt,layout.excavator.rot);}
            __except(EXCEPTION_EXECUTE_HANDLER){sample={};}
        }
        AcquireSRWLockExclusive(&guard);
        if(owner.unit==unit && active()==unit){
            if(!controller.resetting || resetting){
                output=controller.step(output,sample);
                if(!controller.resetting && !controller.locked)publish();
            }else if(controller.locked)output={};
        }
        ReleaseSRWLockExclusive(&guard);
    }
    ((Motor)originalMotor)(unit,physics,output.tilt,output.turn,inertiaA,inertiaB,powerA,powerB,tuneA,tuneB,dt);
}
}
