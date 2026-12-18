#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "modloader.h"
#include "shelf.hpp"
#include "controls.hpp"
#include "excavator.hpp"
#include "rock_surface.hpp"
#include "excavator_page.hpp"
#include "hauler_cab.hpp"
#include "auto_dump.hpp"
#include "preferences.hpp"
#include "rotator.hpp"
#include "discovery.hpp"
#include "travel.hpp"
#include "script_data.hpp"
#include <stdlib.h>

namespace {
using namespace bucket;
constexpr char MOD[]="DirtTownGauges";
const MLApi *ml;
uintptr_t game;
controls::Alloc gameAlloc=nullptr;
controls::Free gameFree=nullptr;
Dial dial{};
// Only the loader occupied by this player can receive corrections. Never
// dereference a cached pointer. Compare it to the current callback's machine.
using ActivateBody=void(*)(uintptr_t,uint32_t,bool);
using Hydraulics=void(*)(uintptr_t,uintptr_t,float,float,float,float,float);
void* original=nullptr;
volatile LONG available=0;
// Without a verified binding row the normalized hydraulic input still
// supplies the 10% check. A failed native poll pauses automatic motion.
volatile LONG bucketInput=LONG(BucketInput::Neutral);
// Input, hydraulics and drawing share a complete selection. The lock covers
// just the copy. A stale dump release cannot overwrite a newer switch
// choice or apply a correction to a replacement attachment.
struct Published {
    Selection selected{};
    unsigned serial=0;
};
SRWLOCK stateLock=SRWLOCK_INIT;
Published state{};
Published snapshot(){
    AcquireSRWLockShared(&stateLock);
    Published copy=state;
    ReleaseSRWLockShared(&stateLock);
    return copy;
}
void publish(Selection command){
    AcquireSRWLockExclusive(&stateLock);
    state.selected=command;
    ++state.serial;
    ReleaseSRWLockExclusive(&stateLock);
}
bool update(unsigned serial,Selection next){
    AcquireSRWLockExclusive(&stateLock);
    bool fresh=state.serial==serial;
    if(fresh){state.selected=next;++state.serial;}
    ReleaseSRWLockExclusive(&stateLock);
    return fresh;
}
void suspend(const Published& current){
    auto next=current.selected.suspended();
    if(changed(current.selected,next))update(current.serial,next);
}

void runHydraulics(uintptr_t m,uintptr_t physics,float lift,float tilt,float auxiliary,float gain,float dt){
    float out=tilt;
    auto current=snapshot();
    if(current.selected.forMachine(m)!=Mode::Off){
        __try {
            static unsigned seen=0;
            static ReturnToZero level{};
            if(seen!=current.serial){
                seen=current.serial;
                level={current.selected.mode==Mode::AutoLevel?current.selected.tool:0,0.f};
            }
            auto next=current.selected;
            auto input=BucketInput(InterlockedCompareExchange(&bucketInput,0,0));
            out=drive(next,level,game,m,lift,tilt,gain,dt,input);
            if(changed(current.selected,next)){
                if(!update(current.serial,next))out=tilt;
            }else if(out!=tilt && snapshot().serial!=current.serial)out=tilt;
            // In the idle branch the game skips its normal body activation
            // before the hydraulic call. Repeat the native pair for the
            // new input, so a parked loader can respond with no lift input.
            if(physics && out!=0.f && out!=tilt && lift==0.f && auxiliary==0.f){
                auto activate=(ActivateBody)(game+layout.activateBody);
                activate(physics,read<uint32_t>(m+layout.frontBody),true);
                activate(physics,read<uint32_t>(m+layout.rearBody),true);
            }
        }
        __except(EXCEPTION_EXECUTE_HANDLER){suspend(current);out=tilt;}
    }
    // The native function is always called exactly once, including manual override.
    ((Hydraulics)original)(m,physics,lift,out,auxiliary,gain,dt);
}
struct Action {
    controls::Switch binding;
    volatile LONG row=-1,pending=0,heldLast=0,menuLogged=0;
    bool pressed(){
        if(InterlockedCompareExchange(&row,0,0)>=0)return InterlockedExchange(&pending,0)!=0;
        return ml->KeyPressed(MOD,binding.spec->fallback)!=0;
    }
};
Action actions[]={{{&controls::levelSpec}},{{&controls::holdSpec}},{{&controls::depthSpec}},
                  {{&controls::autoDumpSpec}},{{&controls::fasterSpec}},{{&controls::slowerSpec}},
                  {{&controls::resetSpec}},{{&controls::lockSpec}},
                  {{&controls::previousPageSpec}},{{&controls::nextPageSpec}}};
#include "hauler_runtime.hpp"
#include "rotator_runtime.hpp"
#include "excavator_runtime.hpp"
struct Buffer { uint8_t* data;size_t size;size_t capacity;uintptr_t unused; };
#include "script_runtime.hpp"
void *oldInit=nullptr,*oldPoll=nullptr,*oldDefault=nullptr;
void *oldMenu=nullptr,*oldContext=nullptr,*oldF1Filter=nullptr;
volatile LONG contextChecked=0;
using ParseSlot=bool(*)(uint8_t,uint8_t,const controls::View*,int,controls::Slot*);
using ParseSource=bool(*)(uint8_t,const controls::View*,controls::Source*);
bool parseDefault(uint8_t device,uint8_t kind,const controls::View* text,int alt,controls::Slot* slot){
    // The outer button parser refuses a modifier on a switch. For our
    // own default only, ask the game to parse the complete key combination.
    // This happens before the game copies defaults and reads user overrides.
    if(device==0 && kind==0 && alt==0 && text && slot){
        for(auto spec:travel::buttons)if(text->str==spec->key && text->size==strlen(spec->key)){
            auto source=slot->primary;
            if(!((ParseSource)(game+layout.parseSource))(device,text,&source))
                source=controls::factoryBinding(*spec).device[0].primary;
            slot->primary=source;return true;
        }
        for(auto& action:actions)if(action.binding.matches(*text)){
            auto source=slot->primary;
            if(!((ParseSource)(game+layout.parseSource))(device,text,&source))
                source=controls::factoryBinding(*action.binding.spec).device[0].primary;
            slot->primary=source;
            return true;
        }
    }
    return ((ParseSlot)oldDefault)(device,kind,text,alt,slot);
}
using GetRegistry=controls::Registry*(*)();
using GetBindings=controls::Bindings*(*)();
using F1Filter=bool(*)(const controls::Control*);
// The panel's second pass handles just a fixed set of stock switches.
// Admit our rows in the first pass so the game's own slot lookup, key
// labels, layout and F1 minimize behavior are used for the active device.
bool includeF1Control(const controls::Control* row){
    if(controls::f1Row(*row))return !controls::rotatorId(row->id) || wrist::available()!=0;
    return ((F1Filter)oldF1Filter)(row);
}
using Poll=void*(*)(void*,const controls::Bindings*,uint8_t,const void*,void*,void*,void*,float);
volatile LONG liveBed=-1,liveCurl=-1;
void installSwitches(controls::Registry* reg,controls::Bindings* loaded,bool menu){
    // Re-resolve on registry load or menu rebuild. Other mods can
    // insert rows. Input polling only reads the cached integer indices.
    int bed=-1,curl=-1;
    __try {
        bed=controls::axis(reg,true);
        curl=controls::axis(reg,false);
    } __except(EXCEPTION_EXECUTE_HANDLER){bed=curl=-1;}
    InterlockedExchange(&liveBed,bed);
    InterlockedExchange(&liveCurl,curl);
    // Append in display order. Each switch has its own row, defaults,
    // saved device bindings, edge detector and independent fallback.
    for(auto& action:actions){
        const bool dig=action.binding.spec->context==controls::excavatorContext;
        const bool rot=controls::rotatorId(action.binding.spec->id);
        const bool page=controls::pageId(action.binding.spec->id);
        if(dig && (!layout.excavator.switchRow || !(page?digger::pagesReady:rot?wrist::ready:digger::markerReady)))continue;
        bool haul=action.binding.spec->context==controls::haulerContext;
        if(haul && (!assist::ready || !layout.hauler.switches))continue;
        if(!dig && !haul && !InterlockedCompareExchange(&available,0,0))continue;
        int index=-1;
        __try {
            index=action.binding.add(reg,gameAlloc,gameFree,loaded);
        } __except(EXCEPTION_EXECUTE_HANDLER){index=-1;}
        LONG before=InterlockedExchange(&action.row,index);
        if(before!=index){
            InterlockedExchange(&action.pending,0);
            InterlockedExchange(&action.heldLast,0);
        }
        auto title=action.binding.spec->title;
        if(index>=0 && index!=before)
            ml->Log(MOD,"Registered %s / Switches / %s, row %d (%s).",
                    haul?"Hauler":dig?"Excavator":"Loader",title,index,loaded?"existing bindings":"initialization");
        if(index<0){
            if(!InterlockedExchange(&action.menuLogged,-1))
                ml->Log(MOD,"%s registration failed. Using the mod shortcut.",title);
        }else if(menu && InterlockedExchange(&action.menuLogged,1)!=1)
            ml->Log(MOD,"Controls menu read %s at row %d.",title,index);
    }
    __try {
        auto& fleet=scripted::controlsForSeat;
        auto before=fleet.used;
        fleet.install(reg,gameAlloc,gameFree,loaded);
        for(unsigned i=before;i<fleet.used;++i){
            auto& v=fleet.models[i];
            ml->Log(MOD,"Excavator %s. Travel %d, Travel Steer %d, Depth Perception %d, Previous %d, Next %d.",
                v.id,v.index[0],v.index[1],v.index[2],v.index[3],v.index[4]);
            if(v.gradeRow>=0)ml->Log(MOD,"R 9350 Hold grade while held row %d, inherited binding row %d.",v.gradeRow,v.stockHeld);
            ml->Log(MOD,"Excavator %s Travel group. Left track %d, right track %d, combined axes %d and %d.",
                v.id,v.left,v.right,v.combined[0],v.combined[1]);
        }
    } __except(EXCEPTION_EXECUTE_HANDLER){ml->Log(MOD,"Skipped invalid scripted control rows.");}
}
controls::Registry* registryForInit(){
    auto* reg=((GetRegistry)oldInit)();
    installSwitches(reg,nullptr,false);
    return reg;
}
// Recheck grouping on menu rebuild without replacing saved bindings.
void ensureSwitch(controls::Bindings* b,bool menu){
    if(!b)return;
    __try {
        auto* reg=((GetRegistry)(game+layout.getRegistry))();
        installSwitches(reg,b,menu);
    } __except(EXCEPTION_EXECUTE_HANDLER){
        for(auto& action:actions)InterlockedExchange(&action.row,-1);
    }
}
controls::Bindings* menuBindings(){
    auto* b=((GetBindings)oldMenu)();
    ensureSwitch(b,true);
    return b;
}
controls::Bindings* contextBindings(){
    auto* b=((GetBindings)oldContext)();
    if(b && !InterlockedCompareExchange(&contextChecked,1,0))ensureSwitch(b,false);
    return b;
}
void* pollControls(void* out,const controls::Bindings* bindings,uint8_t context,const void* input,
                   void* arg5,void* arg6,void* arg7,float dt){
    controls::PollState poll{game,bindings,context,input};
    if(assist::selected()){
        // Inspect only the occupied hauler's bed row. A hardware input
        // can be suppressed at a travel limit in the hydraulic signal.
        bool moved=false;
        __try {moved=poll.axisInput(unsigned(InterlockedCompareExchange(&liveBed,0,0)),controls::haulerContext)==BucketInput::Moving;}
        __except(EXCEPTION_EXECUTE_HANDLER){moved=false;}
        assist::setMoving(moved);
    }
    if(layout.curlRow!=UINT32_MAX){
        BucketInput sample=BucketInput::Unknown;
        __try {sample=poll.axisInput(unsigned(InterlockedCompareExchange(&liveCurl,0,0)),controls::loaderContext);}
        __except(EXCEPTION_EXECUTE_HANDLER){sample=BucketInput::Unknown;}
        InterlockedExchange(&bucketInput,LONG(sample));
    }
    for(auto& action:actions){
        int row=InterlockedCompareExchange(&action.row,0,0);
        if(row<0)continue;
        bool down=false;
        __try {down=poll.held(row,action.binding.spec->context);}
        __except(EXCEPTION_EXECUTE_HANDLER){down=false;}
        LONG previous=InterlockedExchange(&action.heldLast,down?1:0);
        if(context!=controls::inputContext(action.binding.spec->context))InterlockedExchange(&action.pending,0);
        else if(down && !previous)InterlockedExchange(&action.pending,1);
    }
    auto result=((Poll)oldPoll)(out,bindings,context,input,arg5,arg6,arg7,dt);
    __try {
        auto& fleet=scripted::controlsForSeat;
        const unsigned motion=fleet.poll(poll,out);
        // Report the first nonzero command on each axis once per session.
        static unsigned reported=0;
        if(fleet.last && !(reported&4u)){
            reported|=4u;
            ml->Log(MOD,"Scripted input ready for %s. Matched game controls owner %d, context %d.",
                    fleet.last->id,fleet.last->owner,int(context));
        }
        if(motion & ~reported){
            const unsigned fresh=motion & ~reported;
            reported|=motion;
            if(fresh&1)ml->Log(MOD,"Excavator Travel sent to both tracks on %s.",fleet.last->id);
            if(fresh&2)ml->Log(MOD,"Excavator Travel Steer sent to both tracks on %s.",fleet.last->id);
        }
    }
    __except(EXCEPTION_EXECUTE_HANDLER){
        if(!InterlockedExchange(&scripted::warningOnce,1))ml->Log(MOD,"Skipped invalid scripted travel input.");
    }
    return result;
}
blade::Profile dozer{};
blade::Sampler meter{};
const blade::Face blankFace=blade::face({});
blade::Face reading=blankFace;
Dial shelf{};
bool shelfEnabled=false;
volatile LONG fitted=0,faulted=0;
volatile LONG shelfSubmitted=0,noTag=0,noGroup=0,invalidRig=0,excludedPath=0,drawFault=0;
LONGLONG sliceBudget=0;
SRWLOCK meterLock=SRWLOCK_INIT;
void* oldDozer=nullptr;
using DrawDozer=void(*)(uintptr_t,uintptr_t,const LiveMesh*,uintptr_t,ItemList*);
namespace truck {
bool enabled=false;
void* originalDraw=nullptr;
SRWLOCK gate=SRWLOCK_INIT;
hauler::Mount mount{};
hauler::Fleet fleet{};
const hauler::View off=hauler::display(0,{});
hauler::View current=off;
volatile LONG ready=0,badRig=0,submitted=0,failed=0,missing=0;
void sample(uintptr_t site,uintptr_t m){
    if(!enabled || !ready || failed)return;
    __try {
        if(!stockMachine(game,m,layout.hauler.table,Equipment::Hauler))m=0;
        assist::tick(site,m);
        if(!m && !fleet.active)return;
        hauler::Readout v{};
        if(!fleet.update(site,m,GetTickCount64(),layout.hauler,v))return;
        if(fleet.active)assist::show(m,v);
        else assist::clear();
        auto view=fleet.active?hauler::display(m,v):off;
        AcquireSRWLockExclusive(&gate);
        current=view;
        ReleaseSRWLockExclusive(&gate);
    } __except(EXCEPTION_EXECUTE_HANDLER){
        assist::clear();
        if(!InterlockedExchange(&failed,1))ml->Log(MOD,"Hauler readings stopped. Invalid machine data.");
    }
}
void draw(uintptr_t rig,uintptr_t m,const LiveMesh* mesh,uintptr_t context,ItemList* list){
    size_t prior=list?(uintptr_t(list->end)-uintptr_t(list->first))/sizeof(Item):0;
    ((DrawDozer)originalDraw)(rig,m,mesh,context,list);
    __try {
        if(!enabled || !m || !mesh || read<uintptr_t>(m)!=game+layout.hauler.table)return;
        unsigned start;
        if(!hauler::panel(*mesh,start)){
            if(!InterlockedExchange(&missing,1))
                ml->Log(MOD,"Hauler mesh has no instrument group. Parts %u, ranges %u.",
                    unsigned(mesh->partEnd-mesh->parts),unsigned((mesh->rangeEnd-mesh->ranges)/44));
            return;
        }
        AcquireSRWLockShared(&gate);
        auto mt=mount;
        auto view=current;
        ReleaseSRWLockShared(&gate);
        const auto& displayed=view.machine==m && !failed?view:off;
        bool owned=layout.stock.matches(m,Equipment::Hauler);
        if(hauler::present(start,list,prior,mt,displayed,owned) && owned){
            if(!submitted && !InterlockedExchange(&submitted,1))
                ml->Log(MOD,"Hauler submitted two dials and three monitors. %u fixed slots.",hauler::slots);
        }else if(owned && !InterlockedExchange(&missing,1))ml->Log(MOD,"Hauler draw group incomplete.");
    } __except(EXCEPTION_EXECUTE_HANDLER){
        if(!InterlockedExchange(&missing,1))ml->Log(MOD,"Hauler cab unavailable.");
    }
}
}
void drawDozer(uintptr_t rig,uintptr_t m,const LiveMesh* mesh,uintptr_t context,ItemList* list){
    size_t prior=list?(uintptr_t(list->end)-uintptr_t(list->first))/sizeof(Item):0;
    ((DrawDozer)oldDozer)(rig,m,mesh,context,list);
    __try {
        if(!shelfEnabled || !mesh || !blade::dozerType(game,m,dozer))return;
        unsigned start;
        if(!blade::panel(*mesh,start)){
            if(!noTag && !InterlockedExchange(&noTag,1))
                ml->Log(MOD,"Stock dozer draw received a mesh without the shelf. Parts %u, ranges %u.",
                        unsigned((uintptr_t(mesh->partEnd)-uintptr_t(mesh->parts))/sizeof(LivePart)),
                        unsigned((uintptr_t(mesh->rangeEnd)-uintptr_t(mesh->ranges))/44));
            return;
        }
        if(!layout.stock.matches(m,Equipment::Dozer)){
            blade::presentPanel(start,list,prior,blankFace,nullptr,false);
            return;
        }
        AcquireSRWLockShared(&meterLock);
        auto view=reading;
        ReleaseSRWLockShared(&meterLock);
        if(view.machine!=m)view=blankFace;
        Pose anchor{};
        Frame local{};
        bool aligned=dozer.grade && blade::liveShelf(m,rig,context,anchor,&local);
        if(blade::presentPanel(start,list,prior,view,aligned?&anchor:nullptr,true)){
            if(!shelfSubmitted && !InterlockedExchange(&shelfSubmitted,1)){
                ml->Log(MOD,"Stock dozer gauges submitted. %u fixed draw slots. Mount uses %s.",
                        blade::slots,aligned?"grade screen":"body pivot");
                if(aligned)ml->Log(MOD,"D5 gauge center (forward, left, up) %.3f %.3f %.3f m. Facing seat %.3f, upright %.3f.",
                        double(local.t.x),double(local.t.y),double(local.t.z),double(local.z.x),double(local.y.z));
            }
        }else if(!noGroup && !InterlockedExchange(&noGroup,1)){
            ml->Log(MOD,"Stock dozer shelf present but no complete gauge draw group at range %u.",start);
        }
    } __except(EXCEPTION_EXECUTE_HANDLER){
        if(!InterlockedExchange(&drawFault,1))ml->Log(MOD,"Stock dozer draw data unavailable.");
    }
}
struct Budget {
    LONGLONG deadline;
    bool operator()()const{
        LARGE_INTEGER now{};
        return !QueryPerformanceCounter(&now) || now.QuadPart>=deadline;
    }
};
// ML_TICK is a main-thread callback. The lock only protects the
// prepared glyph indices. Sampling and mesh work both run outside it.
void sampleDozer(uintptr_t site,uintptr_t m){
    if(!shelfEnabled || !InterlockedCompareExchange(&fitted,0,0))return;
    auto before=meter.value;
    __try {
        if(m && (InterlockedCompareExchange(&faulted,0,0) || !blade::stockDozer(game,m,dozer)))m=0;
        if(!m && !before.machine)return;
        const auto now=GetTickCount64();
        if(!meter.due(site,m,now))return;
        LARGE_INTEGER begin{};
        if(meter.loadDue(site,m,now))QueryPerformanceCounter(&begin);
        meter.update(site,m,dozer,now,Budget{begin.QuadPart+sliceBudget});
    } __except(EXCEPTION_EXECUTE_HANDLER){
        meter={};InterlockedExchange(&faulted,1);
    }
    auto value=meter.value;
    if(value.machine!=before.machine || value.engine!=before.engine ||
       value.slip!=before.slip || value.hundredths!=before.hundredths){
        const auto next=blade::face(value);
        AcquireSRWLockExclusive(&meterLock);
        reading=next;
        ReleaseSRWLockExclusive(&meterLock);
    }
}
#include "loader_switches.hpp"
void tick(uintptr_t site){
    // Query the seat once so every controller sees the same vehicle on swaps.
    uintptr_t m=0;
    __try {
        if(site && layout.playerMode && read<int>(site+layout.playerMode)==2)m=ml->Controlled(site);
    } __except(EXCEPTION_EXECUTE_HANDLER){m=0;}
    digger::tick(site,m);
    scripted::tick(site,m);
    sampleDozer(site,m);
    truck::sample(site,m);
    loaderSwitches::tick(site,m);
}
// The game's private file buffer uses the 64-bit libstdc++ string layout.
// Use the same CRT allocator as the game's string operator new and delete.

using ReadMesh=uintptr_t(*)(const void*,Buffer*);
using DrawLoader=void(*)(uintptr_t,const LiveMesh*,uint32_t,uintptr_t,uintptr_t,uintptr_t,ItemList*);
using ReadCoarse=bool(*)(const void*,uint64_t,LiveMesh*,void*);
void *oldReader=nullptr,*oldDraw=nullptr,*oldCoarse=nullptr;
volatile LONG posted=0,fitNotice=0;
bool loaderPanel=false;
void modify(const void* path,Buffer& file){
    if(!file.data || file.data==(uint8_t*)&file.capacity || file.size>file.capacity)return;
    Asset a{};
    Fit mount{};
    if(!a.parse(file.data,file.size,shelfEnabled || digger::markerReady || truck::enabled))return;
    if(path && scripted::fit(a,read<ItemId>(uintptr_t(path)),file))return;
    if(truck::enabled && path && (a.find("cab_lever_hoist")>=0 || a.find("cab_lever_hoist_knob")>=0)
       && blade::stockPath(read<blade::Path>(uintptr_t(path)))){
        hauler::Mount mt{};
        Part child{};
        if(!hauler::fitCab(a,mt,child)){
            if(!InterlockedExchange(&truck::badRig,1))
                ml->Log(MOD,"Skipped hauler cab. Wheel %d, rev %d, speed %d, parts %u.",
                    a.find("cab_wheel"),a.find("cab_needle_rev"),a.find("cab_needle_speed"),a.h.parts);
            return;
        }
        auto geom=(hauler::Mesh*)gameAlloc(sizeof(hauler::Mesh));
        if(!geom)return;
        if(!geom->build(mt)){gameFree(geom);return;}
        size_t n=file.size+addedBytes(a,*geom);
        auto data=(uint8_t*)gameAlloc(n+1);
        if(!data){gameFree(geom);return;}
        appendPanel(a,*geom,child,data);gameFree(geom);
        hauler::removeNeedles(a,mt,data);data[n]=0;
        AcquireSRWLockExclusive(&truck::gate);
        truck::mount=mt;
        ReleaseSRWLockExclusive(&truck::gate);
        auto before=file.data;
        file.data=data;file.size=n;file.capacity=n;gameFree(before);
        if(!InterlockedExchange(&truck::ready,1))
            ml->Log(MOD,"Hauler cab fitted. Dial spacing %.1f mm, centre %.3f %.3f %.3f, dial clearance %.1f mm, roof posts %.1f mm.",
                double(mt.unit*250000),double(child.pivot.x),double(child.pivot.y),double(child.pivot.z),
                double(mt.dialDepth*mt.unit*1000),double(mt.roofDrop[0]*hauler::overheadScale*mt.unit*1000));
        return;
    }
    if(digger::markerReady && path && a.find("house")>=0 &&
       blade::stockPath(read<blade::Path>(uintptr_t(path)))){
        Part child{};
        if(excavator::mount(a,child)){
            const auto& ring=excavator::ring;
            size_t n=file.size+addedBytes(a,ring);
            auto data=(uint8_t*)gameAlloc(n+1);
            if(!data)return;
            appendPanel(a,ring,child,data);data[n]=0;
            auto before=file.data;
            file.data=data;file.size=n;file.capacity=n;
            gameFree(before);
            if(!InterlockedExchange(&digger::mountLog,1))
                ml->Log(MOD,"Stock excavator mesh fitted with Depth Perception.");
            return;
        }
    }
    if(shelfEnabled && a.find("d5_body")>=0){
        Part child{};
        if(!path || !blade::stockPath(read<blade::Path>(uintptr_t(path)))){
            if(!InterlockedExchange(&excludedPath,1))ml->Log(MOD,"Skipped a D5 model outside the stock asset paths.");
            return;
        }
        if(!blade::mount(a,child)){
            if(a.find(blade::tag)<0 && !InterlockedExchange(&invalidRig,1))
                ml->Log(MOD,"Skipped incomplete D5 rig. Frame %d, yaw %d, blade %d.",
                        a.find("d5_frame"),a.find("d5_yaw"),a.find("d5_blade"));
            return;
        }
        size_t n=file.size+addedBytes(a,shelf);
        auto data=(uint8_t*)gameAlloc(n+1);
        if(!data){ml->Log(MOD,"Could not allocate the stock dozer gauge mesh.");return;}
        appendPanel(a,shelf,child,data);data[n]=0;
        auto before=file.data;
        file.data=data;file.size=n;file.capacity=n;
        gameFree(before);
        if(!InterlockedExchange(&fitted,1))
            ml->Log(MOD,"Stock dozer shelf fitted. Body pivot %.3f %.3f %.3f m. Engine Load, Loaded Blade and Track Slip.",
                double(child.pivot.x),double(child.pivot.y),double(child.pivot.z));
        return;
    }
    if(!loaderPanel || a.h.version==1 || !path || !blade::stockPath(read<blade::Path>(uintptr_t(path))))return;
    if(!fit(a,mount)){
        if(a.find("cab_lever_lift")>=0 && !InterlockedExchange(&fitNotice,1))
            ml->Log(MOD,"No usable cab roof on this model. Left the original mesh intact.");
        return;
    }
    size_t n=file.size+addedBytes(a,dial);
    uint8_t* data=(uint8_t*)gameAlloc(n+1);
    if(!data)return;
    assemble(a,dial,mount,data);data[n]=0;
    auto* before=file.data;
    file.data=data;file.size=n;file.capacity=n;
    gameFree(before);
    ml->Log(MOD,"Mounted overhead instrument on %s at %.3f %.3f %.3f m.",
            mount.metal?"roof":"cab volume",double(mount.roof.x),double(mount.roof.y),double(mount.roof.z));
}
uintptr_t loadMesh(const void* path,Buffer* out){
    // Mod Loader forwards the full return register. The game tests AL.
    uintptr_t result=((ReadMesh)oldReader)(path,out);
    if((result&0xff) && out){
        __try {modify(path,*out);}
        __except(EXCEPTION_EXECUTE_HANDLER){ml->Log(MOD,"Unable to fit gauges to this model.");}
    }
    return result;
}
// The stock DIGC file contains two lower-detail runs per ORIGINAL range.
// During this synchronous load only, present its matching range prefix.
// The file hash and native checks are unchanged. The new instrument has
// no coarse triangles and is only detailed up close.
void* oldScriptCoarse=nullptr;
template<bool Official=false> bool loadCoarse(const void* file,uint64_t hash,LiveMesh* mesh,void* error){
    auto originalReader=(ReadCoarse)(Official?oldScriptCoarse:oldCoarse);
    unsigned start=0;
    if(!mesh || (!panelRange(*mesh,start) && !blade::panel(*mesh,start) && !excavator::panel(*mesh,start) && !hauler::panel(*mesh,start) && !cabcopy::panel(*mesh,start)))return originalReader(file,hash,mesh,error);
    auto end=mesh->rangeEnd;
    bool ok=false;
    __try {
        mesh->rangeEnd=mesh->ranges+44*start;
        ok=originalReader(file,hash,mesh,error);
    } __finally {
        mesh->rangeEnd=end;
    }
    return ok;
}
void drawLoader(uintptr_t spec,const LiveMesh* mesh,uint32_t model,uintptr_t frames,
                uintptr_t mask,uintptr_t machine,ItemList* list){
    size_t prior=list?(uintptr_t(list->end)-uintptr_t(list->first))/sizeof(Item):0;
    ((DrawLoader)oldDraw)(spec,mesh,model,frames,mask,machine,list);
    __try {
        if(display(game,machine,mesh,list,prior,snapshot().selected) &&
           !InterlockedCompareExchange(&posted,1,0))
            ml->Log(MOD,"First 3D cab instrument submitted with %u fixed draw slots.",instrumentSlots);
    } __except(EXCEPTION_EXECUTE_HANDLER){suspend(snapshot());}
}
// Only accept handlers in the same executable image as the Mod Loader API.
bool loaderOwnsCode(uintptr_t address){
    MEMORY_BASIC_INFORMATION api{},target{};
    if(!VirtualQuery((const void*)ml->HookCall,&api,sizeof api) ||
       !VirtualQuery((const void*)address,&target,sizeof target))return false;
    constexpr DWORD code=PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    return target.State==MEM_COMMIT && target.Type==MEM_IMAGE && api.AllocationBase &&
           target.AllocationBase==api.AllocationBase && !(target.Protect&PAGE_GUARD) &&
           (target.Protect&code)!=0;
}
// The loader's draw_item jump and original body are on a private stub
// page. Copy once during discovery, without calling any inspected address.
bool readItemStub(uintptr_t address,void* out,size_t count){
    MEMORY_BASIC_INFORMATION region{};
    constexpr DWORD readableCode=PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    if(!VirtualQuery((const void*)address,&region,sizeof region) ||
       region.State!=MEM_COMMIT || region.Type!=MEM_PRIVATE ||
       (region.Protect&PAGE_GUARD) || !(region.Protect&readableCode))return false;
    const size_t offset=address-uintptr_t(region.BaseAddress);
    if(offset>=region.RegionSize || count>region.RegionSize-offset)return false;
    __try {memcpy(out,(const void*)address,count);}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
    return true;
}
// All discovery happens here, before the first subscription or hook.
// The module is already mapped and relocated by Windows.
bool resolve(){
    if(game!=(uintptr_t)GetModuleHandleW(nullptr))return false;
    const auto* dos=(const IMAGE_DOS_HEADER*)game;
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<64 || dos->e_lfanew>0x10000)return false;
    const auto* nt=(const IMAGE_NT_HEADERS64*)(game+dos->e_lfanew);
    discovery::Image im{};
    if(!im.init(ml->game,nt->OptionalHeader.SizeOfImage,game))return false;
    layout=discovery::discover(im,loaderOwnsCode,readItemStub);
    if(layout.sharedMesh && layout.playerMode)dozer=layout.dozer;
    if(layout.mallocIAT && layout.freeIAT){
        gameAlloc=read<controls::Alloc>(game+layout.mallocIAT);
        gameFree=read<controls::Free>(game+layout.freeIAT);
    }
    return layout.sharedMesh || layout.autoLevel || layout.excavator.screen() || layout.excavator.rot.verified();
}
template<class T>bool install(uint32_t site,uint32_t dest,T replacement,void** saved){
    return site && dest && ml->HookCall(MOD,site,dest,(void*)replacement,saved) && *saved;
}
#include "native_cab.hpp"
void start(){
    ml->Log(MOD,"R9350-Native build active. DirtTownGauges 1.1.1.");
    LARGE_INTEGER freq{},before{},after{};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&before);
    bool usable=resolve();
    QueryPerformanceCounter(&after);
    ml->Log(MOD,"v1.1.1 game %s. Startup discovery %.2f ms. Cab=%d payload=%d labels=%d hydraulics=%d controls=%d F1=%d.",
            ml->game_id?ml->game_id:"unknown",
            freq.QuadPart?1000.0*(after.QuadPart-before.QuadPart)/freq.QuadPart:0.0,
            layout.instruments,layout.payloadKg!=0,layout.toolInterface!=0,layout.autoLevel,
            layout.controls,layout.f1Site!=0);
    ml->Log(MOD,"Cab checks: reader=%s draw=%d distance=%d heap=%d.",
            layout.loaderReader?"Mod Loader":layout.readFile?"game":"unverified",
            layout.drawParts!=0,layout.readCoarse!=0,gameAlloc && gameFree);
    ml->Log(MOD,"Startup layout: %u controls, curl %d, hoist %d. Hauler payload=%x tip=%x joint=%x, excavator tool=%x tip=%x, dozer blade=%x tracks=%x.",
            layout.keys.count,int(layout.curlRow),int(layout.bedRow),layout.hauler.f.kg,layout.hauler.f.tip,
            layout.hauler.f.joints,layout.excavator.tool,layout.excavator.f.tip,layout.dozer.f.centre,layout.dozer.f.tracks);
    ml->Log(MOD,"Stock item IDs. large_loader=%d excavator=%d dozer=%d hauler=%d. Catalog rows %u, class source %x.",
            layout.stock.has(Equipment::Loader),layout.stock.has(Equipment::Excavator),
            layout.stock.has(Equipment::Dozer),layout.stock.has(Equipment::Hauler),layout.stock.count,layout.stock.classSource);
    if(!usable){
        ml->Log(MOD,"No verified display or hydraulic interface for this build.");
        return;
    }
    // Limit the work per tick even when a very dense pile needs several ticks.
    sliceBudget=freq.QuadPart*blade::sliceMicros/1000000;
    bool subscribed=ml->Controlled && ml->Subscribe && ml->Subscribe(MOD,ML_TICK,(void*)tick);
    auto& ex=layout.excavator;
    digger::screenReady=ex.screen() &&
        install(ex.source,ex.lookup,oem::identify,&digger::oldSource) &&
        install(ex.text[0],ex.drawText,digger::text<0>,&digger::oldText[0]) &&
        install(ex.text[1],ex.drawText,digger::text<1>,&digger::oldText[1]) &&
        install(ex.text[2],ex.drawText,digger::text<2>,&digger::oldText[2]) &&
        install(ex.text[3],ex.drawText,digger::text<3>,&digger::oldText[3]);
    digger::enlarged=digger::screenReady && install(ex.clipCall,ex.clip,digger::diagramClip,&digger::oldClip);
    const auto& page=ex.page;
    digger::pagesReady=digger::screenReady && page.rect && subscribed && layout.playerMode && ml->KeyPressed;
    ml->Log(MOD,"Excavator pages=%d. Tracks=%d bucket shell=%d rams=%d pump=%d. Page 2 refresh %u ms.",
        digger::pagesReady,page.cell && page.poses,page.cell && page.profile && page.contacts && page.body && ex.toolTips,
        page.ram!=0,page.flow!=0,excavator::pageInterval);
    ml->Log(MOD,"Bucket compaction contacts. Ground=%d soil fields=%d.",page.contacts!=0,page.fields!=0);
    ml->Log(MOD,"Bucket floor. Physical width=%d configured shell=%d. Planing lip guard 8 cm. 33 ms idle check, idle -.-",
            page.shellWidth!=0,page.boxes!=0);
    ml->Log(MOD,"Excavator large status rows %s.",digger::enlarged?"ready":"unavailable");
    // Hook the mesh reader last so that partial setup cannot append geometry
    // without a matching draw callback and distance-mesh reader.
    bool roof=layout.sharedMesh && gameAlloc && gameFree &&
        install(layout.coarseCall,layout.readCoarse,loadCoarse<false>,&oldCoarse);
    loaderPanel=roof && layout.instruments && dial.build() &&
        install(layout.loaderDrawCall,layout.drawParts,drawLoader,&oldDraw);
    shelfEnabled=roof && subscribed && dozer.table && sliceBudget>0 && blade::build(shelf) &&
        install(dozer.call,dozer.draw,drawDozer,&oldDozer);
    digger::markerReady=roof && subscribed && ml->KeyPressed && layout.playerMode && ex.marker() &&
        install(ex.itemCall,ex.finishItem,digger::item,&digger::oldItem);
    truck::enabled=roof && subscribed && layout.playerMode && layout.hauler.table &&
        install(layout.hauler.call,layout.hauler.draw,truck::draw,&truck::originalDraw);
    if(ml->Setting)ml->Setting(MOD,"excavator ids",scripted::controlsForSeat.ids,sizeof scripted::controlsForSeat.ids-1);
    scripted::ready=roof && subscribed && layout.scriptParts && layout.stock.classSource && layout.keys.modContext &&
        install(layout.scriptDraw[0],layout.scriptParts,scripted::draw<0>,&scripted::oldDraw[0]) &&
        install(layout.scriptDraw[1],layout.scriptParts,scripted::draw<1>,&scripted::oldDraw[1]);
    const bool packed=scripted::ready && layout.scriptParse && layout.scriptParseSite && layout.scriptCoarseSite &&
        install(layout.scriptCoarseSite,layout.readCoarse,loadCoarse<true>,&oldScriptCoarse) &&
        install(layout.scriptParseSite,layout.scriptParse,scripted::decode,&scripted::oldParse);
    ml->Log(MOD,"Format 2 excavator model reader=%d. Delivered machine IDs and track grouping enabled.",packed);
    roof=roof && (scripted::ready || loaderPanel || shelfEnabled || digger::markerReady || truck::enabled) &&
        install(layout.meshReadCall,layout.readFile,loadMesh,&oldReader);
    scripted::ready=scripted::ready && (roof || packed);
    scripted::nativeEnabled=scripted::ready && digger::screenReady && digger::pagesReady && oem::enable();
    auto& native=layout.native;
    bool grade=scripted::nativeEnabled && install(native.parse,native.decoder,oem::plan,&oem::oldPlan);
    if(!grade)native.parse=0;
    bool response=scripted::ready && install(native.step,native.update,scripted::jointStep,&scripted::oldUpdate);
    ml->Log(MOD,"R 9350 native screen=%d grade reader=%d ram feedback=%d.",scripted::nativeEnabled,grade,response);
    ml->Log(MOD,"Excavator travel %u/%u. Scripted screens=%d, ram response=%d, pump=%d, bodies=%d.",
        layout.keys.travel,layout.keys.steer,scripted::ready,layout.scriptRams,layout.scriptFlow,layout.scriptBodies);
    loaderPanel=loaderPanel && roof;
    shelfEnabled=shelfEnabled && roof;
    truck::enabled=truck::enabled && roof;
    ml->Log(MOD,"Stock articulated hauler %s. Wheel loads %d, stored and loose bed volume %d. Updates %u / %u ms.",
            truck::enabled?"ready":"unavailable",layout.hauler.loads,layout.hauler.volume,hauler::sampleMs,hauler::volumeMs);
    const bool drawHook=digger::markerReady;
    digger::markerReady=drawHook && roof;
    if(digger::markerReady)
        ml->Log(MOD,"Depth Perception draw path: %s.",ex.itemRedirected?"Mod Loader draw_item":"game");
    else
        ml->Log(MOD,"Depth Perception checks: mesh=%d tick=%d keys=%d player=%d machine=%d tool=%d ground=%d draw=%d redirected=%d hook=%d.",
                roof,subscribed,ml->KeyPressed!=nullptr,layout.playerMode!=0,ex.table!=0,ex.tool!=0,
                ex.ground!=0,ex.itemCall!=0,ex.itemRedirected,drawHook);
    if(digger::markerReady)ml->Log(MOD,"Depth Perception ground ring and auto-hide ready. Cutting force=%d tool geometry=%d.",
        ex.cutForce!=0,ex.toolSpec);
    ml->Log(MOD,"Excavator attachment tips=%d held rock mass=%d.",ex.toolTips,ex.heldRocks);
    if(digger::markerReady)ml->Log(MOD,"Depth Perception surface: %s.",
        ex.grains?"terrain and local loose grains":"terrain only, grain index unavailable");
    if(digger::markerReady)ml->Log(MOD,"Depth Perception raised rim ready. Rock surfaces=%d.",ex.rock.pose!=0);
    ml->Log(MOD,"Stock excavator screen %s. Depth Perception %s. Switch layout %s.",
        digger::screenReady?"ready":"unavailable",digger::markerReady?"ready":"unavailable",
        ex.switchRow?"verified":"unavailable");
    ml->Log(MOD,"Stock dozer instruments %s. Up to %u grains per tick.",
            shelfEnabled?"ready":"unavailable",blade::batch);
    if(shelfEnabled)ml->Log(MOD,"Engine Load %s. Track Slip %s. Drive %u ms, blade %u ms.",
        dozer.effort?"engine + drive effort":dozer.engine?"engine only":"unavailable",dozer.motion?"ready":"unavailable",blade::intervalMs,blade::loadIntervalMs);
    if(loaderPanel)ml->Log(MOD,"Cab hooks ready. Waiting for the wheel loader model.");
    else ml->Log(MOD,"Wheel loader cab unavailable. Leaving its original mesh intact.");
    if(loaderPanel && !layout.payloadKg)ml->Log(MOD,"Payload field unverified. Showing dashes.");
    bool ready=layout.autoLevel && ml->Session && ml->Simulator && ml->Controlled &&
        ml->KeyPressed && subscribed &&
        install(layout.hydraulicCall,layout.hydraulicUpdate,runHydraulics,&original);
    InterlockedExchange(&available,ready?1:0);
    const auto& rot=ex.rot;
    wrist::ready=rot.verified() && layout.playerMode && subscribed && ml->KeyPressed &&
        ml->Session && ml->Simulator && install(rot.call,rot.motor,wrist::motor,&wrist::originalMotor);
    ml->Log(MOD,"Excavator tiltrotator %s. Reset Tilt & Turn, Lock Tilt & Turn.",
            wrist::ready?"ready":"unavailable");
    ml->Log(MOD,"Grade Hold automatic tilt and turn %s.",rot.autoGrade()?"verified":"unavailable");
    auto& haul=layout.hauler;
    assist::ready=truck::enabled && haul.automatic() && ml->Session && ml->Simulator && ml->KeyPressed &&
        install(haul.postCall,haul.post,assist::post,&assist::originalPost) &&
        install(haul.hoistCall,haul.hoist,assist::hoist,&assist::originalHoist);
    ml->Log(MOD,"Hauler Auto Dump %s. Initially off. Start above 10 degrees, steps of 0.5 t/s.",
            assist::ready?"ready":"unavailable");
    if(!ready){
        ml->Log(MOD,"Auto Level and Angle Hold off. Hydraulics or local simulation checks unavailable.");
        // The excavator switch does not depend on wheel loader hydraulics.
        if(!scripted::ready && !assist::ready && !wrist::ready && ((!digger::markerReady && !digger::pagesReady) || !ex.switchRow))return;
    }
    // Without a verified controls ABI, the normal loader shortcut still works.
    // Install the default parser before any callback that can add the new rows.
    bool poll=layout.controls && gameAlloc && gameFree &&
        install(layout.inputSite,layout.collectInputs,pollControls,&oldPoll) &&
        install(layout.defaultSite,layout.parseSlot,parseDefault,&oldDefault);
    ml->Log(MOD,"Auto Level and Angle Hold input check: %s, 10 percent neutral range.",
            poll && layout.curlRow!=UINT32_MAX?"loader.curl bindings and hydraulic input":"hydraulic input");
    bool menu=poll && install(layout.menuSite,layout.getBindings,menuBindings,&oldMenu);
    bool context=poll && install(layout.contextSite,layout.getBindings,contextBindings,&oldContext);
    bool init=poll && install(layout.initSite,layout.getRegistry,registryForInit,&oldInit);
    bool f1=(menu || context || init) && install(layout.f1Site,layout.f1Filter,includeF1Control,&oldF1Filter);
    if(!(menu || context || init))ml->Log(MOD,"Native controls unavailable. Using the mod shortcuts.");
    ml->Log(MOD,"Bucket Auto Level hooks: init=%d menu=%d context=%d input=%d F1=%d.",init,menu,context,poll,f1);
    if(ready)ml->Log(MOD,"Overhead mount %s. Auto Level and Angle Hold available, initially off.",loaderPanel?"ready":"unavailable");
}
}
extern "C" BOOL WINAPI DllMain(HINSTANCE,DWORD reason,LPVOID){
    if(reason!=DLL_PROCESS_ATTACH)return TRUE;
    ml=MLBind();
    if(!ml || ml->version<5 || !ml->Log)return TRUE;
    if(!ml->engine || !ml->game || !ml->HookCall){
        ml->Log(MOD,"Mod Loader engine support is required for this game build.");
        return TRUE;
    }
    game=(uintptr_t)ml->game;
    __try {start();}
    __except(EXCEPTION_EXECUTE_HANDLER){
        publish({});
        ml->Log(MOD,"Startup stopped after an unexpected layout or loader error.");
    }
    return TRUE;
}
