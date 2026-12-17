#pragma once
#include "vehicle.hpp"
#include <stdlib.h>

namespace bucket {
// One cache per instrument, used exclusively on tick. A machine address
// is an identity token only. Never read from it after leaving the seat.
// Store the full delivery name so two deliveries of the same class do
// not share preferences. No map searches or allocations during driving.
template<class Settings> struct SeatMemory {
    struct Entry {
        uintptr_t token=0;
        uint32_t body=0;
        unsigned length=0;
        char name[256]{};
        Settings saved{};
    };
    static_assert(__is_trivially_copyable(Entry),"flat preferences");
    Entry* data=nullptr;
    size_t count=0,capacity=0,current=0;
    uintptr_t world=0,machine=0;
    unsigned tick=0,body=0;
    Settings value{};
    SeatMemory()=default;
    SeatMemory(const SeatMemory&)=delete;
    ~SeatMemory(){free(data);}
    void leave(){
        if(machine && current<count)data[current].saved=value;
        machine=0;body=0;value={};
    }
    bool visit(uintptr_t site,uintptr_t m,unsigned identity=0){
        unsigned step=site && layout.siteTick?read<unsigned>(site+layout.siteTick):0;
        if(!site)m=0;
        bool replaced=world!=site || step<tick;
        world=site;tick=step;
        if(!replaced && m==machine && (!m || body==identity))return false;
        if(replaced)count=0;
        leave();
        if(!m)return true;
        auto id=read<ItemId>(m+layout.stock.classSource);
        current=count;
        if(id.text && id.n && id.n<=255){
            for(size_t i=0;i<count;++i){
                const auto& e=data[i];
                if(e.token==m && e.body==identity && e.length==id.n && !memcmp(id.text,e.name,id.n)){
                    current=i;value=e.saved;break;
                }
            }
            if(current==count){
                if(count==capacity){
                    size_t next=capacity?capacity*2:8;
                    if(auto* block=static_cast<Entry*>(realloc(data,next*sizeof(Entry)))){
                        data=block;capacity=next;
                    }
                }
                if(count<capacity){
                    auto& e=data[count++];e={};e.token=m;e.body=identity;
                    e.length=unsigned(id.n);memcpy(e.name,id.text,id.n);
                }
            }
        }
        machine=m;body=identity;return true;
    }
};
struct DigSwitches {
    bool depth=false,lock=false;
    uintptr_t unit=0;
    bool secondPage=false;
    void fit(uintptr_t next){
        if(next!=unit){lock=false;unit=next;}
    }
};
struct LoaderSwitches {
    Mode mode=Mode::Off;
    uintptr_t tool=0;
    float angle=0;
    void save(const Selection& s){mode=s.mode;tool=s.tool;angle=s.savedAngle;}
    Selection restore(uintptr_t game,uintptr_t m)const{
        if(!m || mode==Mode::Off)return {};
        if(mode==Mode::AutoLevel)return {mode,m,0,0};
        if(!tool || read<uintptr_t>(m+layout.attachment)!=tool)return Selection::capture(game,m);
        return {mode,m,tool,angle};
    }
};
}
