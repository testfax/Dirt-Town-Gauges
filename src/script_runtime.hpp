#pragma once
namespace scripted {
using namespace cabcopy;
travel::Fleet controlsForSeat{};
bool ready=false,nativeEnabled=false;
volatile LONG warningOnce=0,posted=0,noPanel=0,noDraw=0;
void* oldDraw[2]{};
SRWLOCK gate=SRWLOCK_INIT;
struct Fitted { unsigned parts,ranges;Mount mt; };
Fitted fitted[48]{};
unsigned count=0;
struct Capture {
    uintptr_t m=0;
    Rig rig{};
    Mount mt{};
    uint64_t time=0;
};
Capture captured{};
#include "script_grade.hpp"
Display view{};
SeatMemory<DigSwitches> seats{};
Surface surface{};
RockSurface rocks{};
Payload payload{};
FloorReadout floorValue{};
uint64_t due=0,checkFloor=0;
unsigned step=0;
void publish(const Display& value){
    AcquireSRWLockExclusive(&gate);
    view=value;
    ReleaseSRWLockExclusive(&gate);
}
void tick(uintptr_t site,uintptr_t m){
    if(!controlsForSeat.used || !layout.stock.classSource)return;
    // Seat selection belongs to the drive input path. A missing cab or
    // an unavailable gauge reading must not cancel validated track input.
    travel::Model* model=nullptr;
    __try {
        if(site && m)model=controlsForSeat.find(read<ItemId>(m+layout.stock.classSource));
    } __except(EXCEPTION_EXECUTE_HANDLER){model=nullptr;}
    if(!model)m=0;
    __atomic_store_n(&controlsForSeat.seated,model?model->owner:-1,__ATOMIC_RELEASE);
    if(model)__atomic_store_n(&model->assist,0,__ATOMIC_RELEASE);
    __try {
        auto changed=seats.visit(site,m);
        if(changed){
            surface={};rocks={};payload={};floorValue={};due=checkFloor=0;
            AcquireSRWLockExclusive(&gate);captured={};lastSample={};ReleaseSRWLockExclusive(&gate);
            __atomic_store_n(&watch,uintptr_t(0),__ATOMIC_RELEASE);
            if(model)model->resetGrade();
            publish({});
        }
        if(!m || !model)return;
        if(changed)ml->Log(MOD,"Occupied excavator %s, controls owner %d.",model->id,model->owner);
        auto& saved=seats.value;
        unsigned press=model->consume();
        if(press&(1u<<travel::Depth))saved.depth=!saved.depth;
        if(bool(press&(1u<<travel::Prev))!=bool(press&(1u<<travel::Next))){
            saved.secondPage=!saved.secondPage;due=checkFloor=0;floorValue={};payload={};
        }
        if(!ready)return;
        AcquireSRWLockShared(&gate);
        auto cap=captured;
        auto d=view;auto sample=lastSample;
        ReleaseSRWLockShared(&gate);
        if(d.cab.machine!=m)d={};
        d.cab.machine=m;d.cab.depthPerception=saved.depth;d.second=saved.secondPage;
        d.marker={};d.depthValid=false;d.grade={};
        uint64_t now=GetTickCount64();
        __atomic_store_n(&watch,cap.m==m && cap.mt.r9350 && d.second && now-cap.time<=200?m:uintptr_t(0),__ATOMIC_RELEASE);
        if(cap.m!=m || now-cap.time>200){
            d.cab.slope={};d.cab.hundredths=-1;d.readings={};due=0;
            publish(d);return;
        }
        const auto& rig=cap.rig;auto& mt=cap.mt;
        const auto& p=layout.excavator;
        if(nativeEnabled && now-cap.time<=100)gradeTick(site,m,*model,cap,d);
        if(rig.has(Base)){
            const auto& base=rig.pose[Base];
            d.cab.slope=attitude(base.x.y,base.y.y,base.z.y);
            d.cab.alert=excavator::warning(d.cab.slope.incline,d.cab.alert);
        }else d.cab.slope={};
        if(rig.has(ToolPart)){
            auto tip=rig.at(ToolPart,mt.tip);
            if(rig.has(Base)){
                // The base part's origin is the track contact plane.
                float depth=float(tip.y-rig.at(Base).y);
                if(fabsf(depth)<100){d.depth=depth;d.depthValid=true;}
            }
            if(saved.depth && p.ground && p.f.step){
                auto anchor=surface.at(site,m,tip,read<float>(site+p.f.step),now,
                    [&](float x,float z){return ((digger::Height)(game+p.ground))(site,x,z);},p.grains);
                if(anchor.machine && p.rock.pose && p.rock.variants){
                    __try {
                        rocks.update(anchor,tip,site,{},now,p,(BodyPose)(game+p.rock.pose),game+p.rock.variants);
                    } __except(EXCEPTION_EXECUTE_HANDLER){rocks={};}
                }
                d.marker=groundRing(anchor,m);
            }
        }
        if(!saved.depth && surface.lastMachine){surface={};rocks={};}
        if(!d.second){
            d.cab.hundredths=mt.r9350?payload.sample(site,rig,now):-1;
        }else{
            bool refresh=now>=due;
            if(refresh){
                due=now+pageInterval;d.readings={};d.readings.machine=m;
                if(now-sample.time>200)sample={};
                hydraulics(m,d.readings,mt.r9350?&sample:nullptr);
            }
            SoilGrid grid{};
            if(mt.r9350 && grid.open(site,p.page,(CellRead)(game+p.page.cell))){
                if(refresh)tracks(rig,grid,d.readings);
                if(refresh || now>=checkFloor){
                    int raw=floorReading(site,m,rig,grid);
                    d.readings.soil[BucketFloor]=floorValue.update(raw,layout.siteTick?seats.tick:++step,now);
                    checkFloor=raw<0?now+33:0;
                }else d.readings.soil[BucketFloor]=-1;
            }
        }
        publish(d);
    } __except(EXCEPTION_EXECUTE_HANDLER){
        publish({});
        if(!InterlockedExchange(&warningOnce,1))ml->Log(MOD,"Scripted excavator readings suspended. Unavailable telemetry.");
    }
}
using Draw=void(*)(uintptr_t,uintptr_t,const LiveMesh*,uintptr_t,ItemList*);
template<unsigned I> void draw(uintptr_t rig,uintptr_t m,const LiveMesh* mesh,uintptr_t context,ItemList* list){
    size_t prior=list?(uintptr_t(list->end)-uintptr_t(list->first))/sizeof(Item):0;
    ((Draw)oldDraw[I])(rig,m,mesh,context,list);
    if(!ready || !mesh || !m || !list)return;
    __try {
        unsigned start=0;
        if(!cabcopy::panel(*mesh,start)){
            if(!noPanel && layout.stock.classSource && controlsForSeat.find(read<ItemId>(m+layout.stock.classSource)) &&
               !InterlockedExchange(&noPanel,1))
                ml->Log(MOD,"Scripted excavator model has no panel. Parts %u, ranges %u.",
                        unsigned(mesh->partEnd-mesh->parts),unsigned((mesh->rangeEnd-mesh->ranges)/44));
            return;
        }
        unsigned np=unsigned(mesh->partEnd-mesh->parts);
        auto center=mesh->parts[np-1].pivot;
        AcquireSRWLockShared(&gate);
        auto d=view;
        Mount mt{};
        bool matched=false;
        for(unsigned k=0;k<count;k++){
            const auto& f=fitted[k];
            auto shift=center-f.mt.plane.t;
            if(np==f.parts && start==f.ranges && shift.dot(shift)<.000001f){
                mt=f.mt;matched=true;break;
            }
        }
        ReleaseSRWLockShared(&gate);
        d.nativePanel=matched && nativeEnabled && mt.r9350;
        Capture cap{};cap.mt=mt;cap.m=m;
        if(present(*mesh,list,prior,start,mt,matched && d.cab.machine==m?&d:nullptr,cap.rig)){
            cap.time=GetTickCount64();
            AcquireSRWLockExclusive(&gate);
            // A second, culled camera pass must not replace an intact rig.
            if(!d.nativePanel || cap.rig.seen==(1u<<Parts)-1 || captured.m!=m ||
               captured.rig.seen!=(1u<<Parts)-1 || cap.time-captured.time>200)captured=cap;
            ReleaseSRWLockExclusive(&gate);
            if(!InterlockedExchange(&posted,1))
                ml->Log(MOD,"Scripted excavator cab submitted. Parts mask %x, R 9350 layout %d.",cap.rig.seen,mt.r9350);
        }else if(d.cab.machine==m && !InterlockedExchange(&noDraw,1)){
            ml->Log(MOD,"Scripted excavator draw incomplete. Matched %d, parts mask %x, draw records %u.",
                matched,cap.rig.seen,unsigned(list->end-list->first)-unsigned(prior));
        }
    } __except(EXCEPTION_EXECUTE_HANDLER){
        if(!InterlockedExchange(&warningOnce,1))ml->Log(MOD,"Scripted excavator cab skipped an invalid display item.");
    }
}
// Prepare a separate byte string. The loader still owns the original
// bytes and hashes them after decoding the official model.
bool prepare(const Asset& a,size_t size,Buffer& staged,bool official,ItemId path={}){
    if(!ready || a.find("cab_screen")<0)return false;
    Mount mt{};Part marker{};
    if(!mt.fit(a,marker) || (!official && !mt.r9350 && blade::stockPath(path)))return false;
    marker.pivot=mt.plane.t;
    size_t n=0;
    uint8_t* data=nullptr;
    auto encode=[&](const auto& geometry){
        n=size+addedBytes(a,geometry);
        if(official && (n>maxPacked || a.h.parts>=1024 || a.h.ranges+geometry.nr>2048)){
            ml->Log(MOD,"Skipped oversize excavator panel. Model %u bytes, with panel %u.",unsigned(size),unsigned(n));
            return;
        }
        data=(uint8_t*)gameAlloc(n+1);
        if(data){appendPanel(a,geometry,marker,data);data[n]=0;}
    };
    if(mt.r9350 && nativeEnabled){
        memcpy(marker.name,nativeTag,sizeof nativeTag);
        encode(excavator::ring);
    }else{
        auto g=(hauler::Mesh*)gameAlloc(sizeof(hauler::Mesh));
        if(!g)return false;
        if(cabcopy::build(*g))encode(*g);
        gameFree(g);
    }
    if(!data)return false;
    AcquireSRWLockExclusive(&gate);
    unsigned k=0;
    for(;k<count;k++)if(fitted[k].parts==a.h.parts+1 && fitted[k].ranges==a.h.ranges &&
        !memcmp(&mt.plane.t,&fitted[k].mt.plane.t,sizeof(Vec)))break;
    if(k<48){
        fitted[k]={a.h.parts+1,a.h.ranges,mt};
        if(k==count)++count;
    }
    ReleaseSRWLockExclusive(&gate);
    if(k>=48){gameFree(data);return false;}
    staged={data,n,n,0};
    if(!official)InterlockedExchange(&digger::extraMount,1);
    ml->Log(MOD,"Fitted %s cab screen and Gauges pages. %s mesh %u bytes, centre %.3f %.3f %.3f.",
        mt.r9350?"Liebherr R 9350":"scripted excavator",official?"Format 2":"File",unsigned(n),
        double(marker.pivot.x),double(marker.pivot.y),double(marker.pivot.z));
    return true;
}
bool fit(const Asset& a,ItemId path,Buffer& file){
    Buffer staged{};
    if(!prepare(a,file.size,staged,false,path))return false;
    gameFree(file.data);file=staged;return true;
}
using Parse=bool(*)(const Buffer*,LiveMesh*,void*);
void* oldParse=nullptr;
bool decode(const Buffer* file,LiveMesh* mesh,void* error){
    auto original=(Parse)oldParse;
    Asset a{};
    Buffer staged{};
    if(!file || !mesh || !ready || file->size>maxPacked ||
       !a.parse(file->data,file->size) || !prepare(a,file->size,staged,true))
        return original(file,mesh,error);
    // The packed reader builds temporary vectors and commits them only
    // on success. Leave the original container and paint table intact.
    bool ok=false;
    __try {
        ok=original(&staged,mesh,error);
    } __finally {
        gameFree(staged.data);
    }
    unsigned first=0;
    if(ok && cabcopy::panel(*mesh,first)){
        ml->Log(MOD,"Format 2 cab accepted. %u original ranges, %u panel slots.",first,unsigned((mesh->rangeEnd-mesh->ranges)/44)-first);
        return true;
    }
    ml->Log(MOD,"Format 2 cab rejected or missing. Loading the original model.");
    return original(file,mesh,error);
}
}
