#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "modloader.h"
#include "display.hpp"
#include "controls.hpp"
#include "discovery.hpp"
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
Action actions[]={{{&controls::levelSpec}},{{&controls::holdSpec}}};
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
    if(controls::f1Row(*row))return true;
    return ((F1Filter)oldF1Filter)(row);
}
using Poll=void*(*)(void*,const controls::Bindings*,uint8_t,const void*,void*,void*,void*,float);
void installSwitches(controls::Registry* reg,controls::Bindings* loaded,bool menu){
    // Append in display order. Each switch has its own row, defaults,
    // saved device bindings, edge detector and independent fallback.
    for(auto& action:actions){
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
            ml->Log(MOD,"Registered Loader / Switches / %s, row %d (%s).",
                    title,index,loaded?"existing bindings":"initialization");
        if(index<0){
            if(!InterlockedExchange(&action.menuLogged,-1))
                ml->Log(MOD,"%s registration failed. Using the mod shortcut.",title);
        }else if(menu && InterlockedExchange(&action.menuLogged,1)!=1)
            ml->Log(MOD,"Controls menu read %s at row %d.",title,index);
    }
}
controls::Registry* registryForInit(){
    auto* reg=((GetRegistry)oldInit)();
    installSwitches(reg,nullptr,false);
    return reg;
}
// Skip all writes for existing rows, including explicitly unbound ones.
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
    if(layout.curlRow){
        BucketInput sample=BucketInput::Unknown;
        __try {sample=poll.bucketInput();}
        __except(EXCEPTION_EXECUTE_HANDLER){sample=BucketInput::Unknown;}
        InterlockedExchange(&bucketInput,LONG(sample));
    }
    for(auto& action:actions){
        int row=InterlockedCompareExchange(&action.row,0,0);
        if(row<0)continue;
        bool down=false;
        __try {down=poll.held(row);}
        __except(EXCEPTION_EXECUTE_HANDLER){down=false;}
        LONG previous=InterlockedExchange(&action.heldLast,down?1:0);
        if(context!=controls::loaderContext)InterlockedExchange(&action.pending,0);
        else if(down && !previous)InterlockedExchange(&action.pending,1);
    }
    return ((Poll)oldPoll)(out,bindings,context,input,arg5,arg6,arg7,dt);
}
void tick(uintptr_t site){
    auto current=snapshot();
    __try {
        const bool level=actions[0].pressed(),hold=actions[1].pressed();
        const bool pressed=level || hold;
        const auto& selected=current.selected;
        if(!pressed && selected.mode==Mode::Off)return;
        uintptr_t m=site?ml->Controlled(site):0;
        if(!wheel(game,m) || read<int>(site+layout.playerMode)!=2 ||
           !InterlockedCompareExchange(&available,0,0)){
            suspend(current);
            return;
        }
        int player=0;
        if(ml->Session(&player) && (player<0 || ml->Simulator(site,m)!=player)){
            suspend(current);
            return;
        }
        if(pressed){
            // The cab dial is the only mode indicator.
            Mode request=level && hold?Mode::Off:hold?Mode::AngleHold:Mode::AutoLevel;
            publish(selected.toggle(game,m,request));
            return;
        }
        if(selected.mode==Mode::AngleHold){
            if(!selected.attached(m)){
                auto next=Selection::capture(game,m);
                if(changed(selected,next))update(current.serial,next);
            }
        }else if(selected.machine!=m)suspend(current);
        else if(selected.tool && !selected.attached(m))update(current.serial,{Mode::AutoLevel,m,0,0});
    } __except(EXCEPTION_EXECUTE_HANDLER){suspend(current);}
}
// The game's private file buffer uses the 64-bit libstdc++ string layout.
// Use the same CRT allocator as the game's string operator new and delete.
struct Buffer { uint8_t* data;size_t size;size_t capacity;uintptr_t unused; };
using ReadMesh=uintptr_t(*)(const void*,Buffer*);
using DrawLoader=void(*)(uintptr_t,const LiveMesh*,uint32_t,uintptr_t,uintptr_t,uintptr_t,ItemList*);
using ReadCoarse=bool(*)(const void*,uint64_t,LiveMesh*,void*);
void *oldReader=nullptr,*oldDraw=nullptr,*oldCoarse=nullptr;
volatile LONG posted=0,fitNotice=0;
void modify(Buffer& file){
    if(!file.data || file.data==(uint8_t*)&file.capacity || file.size>file.capacity)return;
    Asset a{};
    Fit mount{};
    if(!a.parse(file.data,file.size))return;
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
        __try {modify(*out);}
        __except(EXCEPTION_EXECUTE_HANDLER){ml->Log(MOD,"Unable to fit the overhead gauge to this model.");}
    }
    return result;
}
// The stock DIGC file contains two lower-detail runs per ORIGINAL range.
// During this synchronous load only, present its matching range prefix.
// The file hash and native checks are unchanged. The new instrument has
// no coarse triangles and is only detailed up close.
bool loadCoarse(const void* file,uint64_t hash,LiveMesh* mesh,void* error){
    auto originalReader=(ReadCoarse)oldCoarse;
    unsigned start=0;
    if(!mesh || !panelRange(*mesh,start))return originalReader(file,hash,mesh,error);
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
// Only recognize a redirected reader when the destination is executable
// code in the same loaded DLL as the Mod Loader API. Never call it directly.
bool loaderOwnsReader(uintptr_t address){
    MEMORY_BASIC_INFORMATION api{},reader{};
    if(!VirtualQuery((const void*)ml->HookCall,&api,sizeof api) ||
       !VirtualQuery((const void*)address,&reader,sizeof reader))return false;
    constexpr DWORD code=PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    return reader.State==MEM_COMMIT && reader.Type==MEM_IMAGE && api.AllocationBase &&
           reader.AllocationBase==api.AllocationBase && !(reader.Protect&PAGE_GUARD) &&
           (reader.Protect&code)!=0;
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
    layout=discovery::discover(im,loaderOwnsReader);
    if(layout.mallocIAT && layout.freeIAT){
        gameAlloc=read<controls::Alloc>(game+layout.mallocIAT);
        gameFree=read<controls::Free>(game+layout.freeIAT);
    }
    return layout.instruments || layout.autoLevel;
}
template<class T>bool install(uint32_t site,uint32_t dest,T replacement,void** saved){
    return site && dest && ml->HookCall(MOD,site,dest,(void*)replacement,saved) && *saved;
}
void start(){
    LARGE_INTEGER freq{},before{},after{};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&before);
    bool usable=resolve();
    QueryPerformanceCounter(&after);
    ml->Log(MOD,"v2.3.7 game %s. Startup discovery %.2f ms. Cab=%d payload=%d labels=%d hydraulics=%d controls=%d F1=%d.",
            ml->game_id?ml->game_id:"unknown",
            freq.QuadPart?1000.0*(after.QuadPart-before.QuadPart)/freq.QuadPart:0.0,
            layout.instruments,layout.payloadKg!=0,layout.toolInterface!=0,layout.autoLevel,
            layout.controls,layout.f1Site!=0);
    ml->Log(MOD,"Cab checks: reader=%s draw=%d distance=%d heap=%d.",
            layout.loaderReader?"Mod Loader":layout.readFile?"game":"unverified",
            layout.drawParts!=0,layout.readCoarse!=0,gameAlloc && gameFree);
    if(!usable){
        ml->Log(MOD,"Wheel loader layout unavailable. Gauges and bucket controls off.");
        return;
    }
    // Hook the mesh reader last so that partial setup cannot append geometry
    // without a matching draw callback and distance-mesh reader.
    bool roof=layout.instruments && gameAlloc && gameFree && dial.build() &&
        install(layout.coarseCall,layout.readCoarse,loadCoarse,&oldCoarse) &&
        install(layout.loaderDrawCall,layout.drawParts,drawLoader,&oldDraw) &&
        install(layout.meshReadCall,layout.readFile,loadMesh,&oldReader);
    if(roof)ml->Log(MOD,"Cab hooks ready. Waiting for the wheel loader model.");
    else ml->Log(MOD,"Cab instruments unavailable. Leaving the original mesh intact.");
    if(roof && !layout.payloadKg)ml->Log(MOD,"Payload field unverified. Showing dashes.");
    bool ready=layout.autoLevel && ml->Session && ml->Simulator && ml->Controlled &&
        ml->KeyPressed && ml->Subscribe && ml->Subscribe(MOD,ML_TICK,(void*)tick) &&
        install(layout.hydraulicCall,layout.hydraulicUpdate,runHydraulics,&original);
    InterlockedExchange(&available,ready?1:0);
    if(!ready){
        ml->Log(MOD,"Auto Level and Angle Hold off. Hydraulics or local simulation checks unavailable.");
        return;
    }
    // Without a verified controls ABI, the normal loader shortcut still works.
    // Install the default parser before any callback that can add the new rows.
    bool poll=layout.controls && gameAlloc && gameFree &&
        install(layout.inputSite,layout.collectInputs,pollControls,&oldPoll) &&
        install(layout.defaultSite,layout.parseSlot,parseDefault,&oldDefault);
    ml->Log(MOD,"Auto Level and Angle Hold input check: %s, 10 percent neutral range.",
            poll && layout.curlRow?"loader.curl bindings and hydraulic input":"hydraulic input");
    bool menu=poll && install(layout.menuSite,layout.getBindings,menuBindings,&oldMenu);
    bool context=poll && install(layout.contextSite,layout.getBindings,contextBindings,&oldContext);
    bool init=poll && install(layout.initSite,layout.getRegistry,registryForInit,&oldInit);
    bool f1=(menu || context || init) && install(layout.f1Site,layout.f1Filter,includeF1Control,&oldF1Filter);
    if(!(menu || context || init))ml->Log(MOD,"Native controls unavailable. Using the mod shortcuts.");
    ml->Log(MOD,"Bucket Auto Level hooks: init=%d menu=%d context=%d input=%d F1=%d.",init,menu,context,poll,f1);
    ml->Log(MOD,"Overhead mount %s. Auto Level and Angle Hold available, initially off.",roof?"ready":"unavailable");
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
