#pragma once
// Included in the mod's private namespace after action registration.
namespace digger {
using namespace bucket::excavator;
using FindMachine=uintptr_t(*)(uintptr_t,uintptr_t);
using AddText=void(*)(void*,void*,float,const Point*,Color,const char*,const char*,float,const void*);
using Measure=uint64_t(*)(void*,float,float,float,const char*,const char*,const char**);
using Line=void(*)(void*,const Point*,const Point*,Color,float);
using Height=float(*)(uintptr_t,float,float);
using Finalize=void(*)(uintptr_t,Item*,unsigned);
void* oldSource=nullptr;
void* oldText[4]{};
void* oldItem=nullptr;
bool screenReady=false,markerReady=false;
volatile LONG mountLog=0,markerLog=0,cabLog=0,problem=0;
Screen cab{};
using Clip=void(*)(void*,const Point*,const Point*,bool);
void* oldClip=nullptr;
bool enlarged=false;
void diagramClip(void* list,const Point* start,const Point* end,bool intersect){
    Point top{};
    if(enlarged && screenReady && cab.machine && start && end && start->x==0 && start->y==100 &&
       end->x==504 && end->y==520 && intersect){
        top={start->x,chartTop(cab)};start=&top;
    }
    ((Clip)oldClip)(list,start,end,intersect);
}
SeatMemory<DigSwitches> settings{};
Surface ground{};
Tips tips{};
Target target{};
// The switch can be on while the teeth are buried or the tool is off.
// Share only its owning machine ID with the display, never a cached pointer to read.
uintptr_t switchOwner=0;
inline uintptr_t enabledMachine(){return __atomic_load_n(&switchOwner,__ATOMIC_ACQUIRE);}
inline void publishSwitch(uintptr_t owner){__atomic_store_n(&switchOwner,owner,__ATOMIC_RELEASE);}
SRWLOCK targetLock=SRWLOCK_INIT;
// Both this lookup and the four text calls run on the same synchronous
// cab texture pass. Capture the actual excavator the game selected.
uintptr_t identify(uintptr_t site,uintptr_t machine){
    auto m=((FindMachine)oldSource)(site,machine);
    if(screenReady){
        __try {
            cab=excavator::sample(game,m,layout.excavator,cab,site);
            cab.largeHeader=enlarged;
            cab.depthPerception=cab.machine && enabledMachine()==cab.machine;
            cab.rotatorFitted=cab.machine && wrist::available()==cab.machine;
            cab.rotatorLocked=cab.rotatorFitted && wrist::locked()==cab.machine;
            cab.rotatorAuto=cab.rotatorFitted && wrist::automatic()==cab.machine;
        }
        __except(EXCEPTION_EXECUTE_HANDLER){cab={};}
    }
    return m;
}
struct Native {
    void* list;
    void* font;
    AddText add;
    float width=0;
    Point measure(float size,const char* str)const{
        auto packed=((Measure)(game+layout.excavator.measure))(font,size,3.40282346e38f,0,str,nullptr,nullptr);
        Point dim{};
        memcpy(&dim,&packed,sizeof dim);
        return dim;
    }
    void text(const char* value,float x,float y,float size,float maxWidth,Color color){
        auto dim=measure(size,value);
        if(dim.x>maxWidth){
            size=floorf(size*maxWidth/dim.x);
            dim=measure(size,value);
        }
        width=dim.x;
        Point pos{roundf(x-dim.x*.5f),roundf(y-dim.y*.5f)};
        add(list,font,size,&pos,color,value,nullptr,0,nullptr);
    }
    float lastWidth()const{return width;}
    void line(Point a,Point b,Color color,float widthPx){
        ((Line)(game+layout.excavator.line))(list,&a,&b,color,widthPx);
    }
};
template<int I> void text(void* list,void* font,float size,const Point* pos,Color color,
                          const char* str,const char* end,float wrap,const void* clip){
    auto originalText=(AddText)oldText[I];
    if(!screenReady || !cab.machine || !font || !list || !pos || !str){
        originalText(list,font,size,pos,color,str,end,wrap,clip);return;
    }
    __try {
        Native p{list,font,originalText};
        paint(p,I,cab,str);
        if(I==3 && !cabLog && !InterlockedExchange(&cabLog,1))
            ml->Log(MOD,"Excavator cab submitted. Depth, tonnage, Depth Perception, inclination and rollover alert.");
    } __except(EXCEPTION_EXECUTE_HANDLER){
        screenReady=false;
        originalText(list,font,size,pos,color,str,end,wrap,clip);
        ml->Log(MOD,"Excavator screen unavailable. Restored original text.");
    }
}
void clear(){
    tips={};
    if(!ground.lastTool && !target.machine)return;
    ground={};
    AcquireSRWLockExclusive(&targetLock);
    target={};
    ReleaseSRWLockExclusive(&targetLock);
}
void tick(uintptr_t site,uintptr_t m){
    if(!markerReady && !wrist::ready)return;
    __try {
        const bool pressed=markerReady && actions[2].pressed();
        auto& p=layout.excavator;
        if(!stockMachine(game,m,p.table,Equipment::Excavator))m=0;
        const bool entered=settings.visit(site,m);
        if(entered){publishSwitch(0);clear();}
        auto& saved=settings.value;
        if(wrist::ready)wrist::tick(site,m,saved,entered);
        if(!m || !markerReady)return;
        if(pressed){
            saved.depth=!saved.depth;
            ml->Log(MOD,"Depth Perception %s.",saved.depth?"on":"off");
        }
        const bool enabled=saved.depth;
        if(pressed || entered || (enabled && !enabledMachine()))publishSwitch(enabled?m:0);
        if(!enabled || !mountLog){clear();return;}
        const auto a=coupled(m,p);
        if(!a.tool){clear();return;}
        if(tips.update(a,p.toolTips)){ground={};ground.lastTool=a.tool;}
        auto point=tips.position(read<Position>(m+layout.excavator.f.tip));
        const float force=p.cutForce && a.kind==Kind::Bucket?read<float>(m+p.cutForce):0.f;
        auto anchor=ground.at(site,m,point,read<float>(site+layout.excavator.f.step),GetTickCount64(),
            [&](float x,float z){return ((Height)(game+p.ground))(site,x,z);},p.grains,force>0);
        auto sample=groundRing(anchor,a.tool);
        // Publish a hidden target immediately while retaining the switch
        // and surface state so lifting the attachment restores the ring.
        AcquireSRWLockExclusive(&targetLock);
        target=sample;
        ReleaseSRWLockExclusive(&targetLock);
    } __except(EXCEPTION_EXECUTE_HANDLER){
        wrist::clear();publishSwitch(0);clear();
        if(!InterlockedExchange(&problem,1))ml->Log(MOD,"Depth Perception suspended after a missing position or terrain reading.");
    }
}
// This is the excavator's own material finalizer. There is no global draw
// subscription. Reject all ordinary ranges before tag checks or locking.
void item(uintptr_t m,Item* draw,unsigned mode){
    ((Finalize)oldItem)(m,draw,mode);
    if(!markerReady || !draw || draw->rest[0]!=10 || !mountLog)return;
    __try {
        auto mesh=read<const LiveMesh*>(m+layout.excavator.f.mesh);
        if(!mesh || uintptr_t(mesh->rangeEnd)-uintptr_t(mesh->ranges)!=(size_t(draw->range)+2)*44)return;
        unsigned first=0;
        if(!panel(*mesh,first) || draw->range!=first)return;
        AcquireSRWLockShared(&targetLock);
        auto local=target;
        ReleaseSRWLockShared(&targetLock);
        if(local.machine==m && local.tool!=read<uintptr_t>(m+layout.excavator.tool))local={};
        bool visible=place(*draw,first,m,local);
        if(visible && !markerLog && !InterlockedExchange(&markerLog,1))
            ml->Log(MOD,"Depth Perception submitted the pale-yellow ground ring.");
    } __except(EXCEPTION_EXECUTE_HANDLER){
        if(!InterlockedExchange(&problem,1))ml->Log(MOD,"Depth Perception skipped an invalid render item.");
    }
}
}
