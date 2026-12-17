#pragma once
#include "cab.hpp"
namespace bucket {
// Draw records checked at startup. Copy the rest of the record intact.
// The engine still does the perspective, occlusion, lighting and shadows.
struct Pose {
    Vec x;float padX;
    Vec y;float padY;
    Vec z;float padZ;
    float unused[4];
    double position[4];
    Vec dir(Vec a) const{return x*a.x+y*a.y+z*a.z;}
    void move(Vec local){
        Vec change=dir(local);
        position[0]+=change.x;position[1]+=change.y;position[2]+=change.z;
    }
};
struct Item {
    Pose pose;
    uint8_t paint[0x1a];
    uint16_t range;
    uint8_t rest[0x120-0x7c];
};
struct ItemList {Item *first,*end,*limit;};
struct LivePart {
    const char* name;size_t len;uint8_t small[16];
    int parent; uint8_t pad[12];Vec pivot;float w;Quat rotation;
};
struct LiveMesh {
    LivePart *parts,*partEnd,*partLimit;
    uint8_t *ranges,*rangeEnd,*rangeLimit;
};
static_assert(sizeof(Pose)==0x60 && offsetof(Pose,position)==0x40);
static_assert(sizeof(Item)==0x120 && offsetof(Item,range)==0x7a);
static_assert(sizeof(LivePart)==0x50 && offsetof(LivePart,pivot)==0x30);
static_assert(offsetof(LiveMesh,ranges)==0x18);
template<size_t N> inline bool suffix(const LiveMesh& mesh,unsigned& start,const char (&name)[N],unsigned count){
    if(!mesh.parts || !mesh.ranges)return false;
    size_t np=(uintptr_t(mesh.partEnd)-uintptr_t(mesh.parts))/sizeof(LivePart);
    size_t nr=(uintptr_t(mesh.rangeEnd)-uintptr_t(mesh.ranges))/44;
    if(!np || np>4096 || nr<count || nr>65535)return false;
    const auto& part=mesh.parts[np-1];
    if(part.len!=N-1 || !part.name ||
       memcmp(part.name,name,N-1)!=0)return false;
    start=unsigned(nr)-count;
    return read<unsigned>(uintptr_t(mesh.ranges)+44*start)==np-1 &&
           read<unsigned>(uintptr_t(mesh.ranges)+44*(nr-1))==np-1;
}
inline bool panelRange(const LiveMesh& mesh,unsigned& start){
    return suffix(mesh,start,podName,Count);
}
inline void rotateIndicator(Pose& pose,float degrees){
    const Point tip=direction(indicated(degrees));
    Vec x=pose.x,y=pose.y;
    // The tip is model +Y. The driver's left is model +X.
    pose.x=y*tip.x-x*tip.y;
    pose.y=x*(-tip.x)-y*tip.y;
}
// Dirt Town matches each machine's draw group to its previous count
// and pairs transforms by index. Keep both the size and the role of every
// index constant. The game emits the complete instrument suffix first.
// Only compact that suffix, always to the same 14 slots.
constexpr unsigned angleSlots=9, instrumentSlots=angleSlots+5;
static_assert(Pointer==1 && Auto==2 && HoldLabel>=3 && HoldLine>3 && HoldPointer>4);
static_assert(Label>4 && Minus>5 && Amber>=angleSlots && Load>=instrumentSlots && Blank+1==Count);
inline void arrange(Item* items,Reading reading,bool valid,Mode mode,float savedAngle,bool savedAngleActive){
    if(!valid || !isfinite(reading.degrees) || unsigned(reading.tool)>=6){
        for(unsigned i=1;i<angleSlots;++i)items[i]=items[Blank];
        return;
    }
    const float angle=indicated(reading.degrees);
    const bool hold=mode==Mode::AngleHold && reading.tool!=Tool::Mount && isfinite(savedAngle);
    if(hold)items[1]=items[HoldPointer];
    rotateIndicator(items[1].pose,reading.degrees);
    // Read the hold label before writing the marker and tool slots.
    if(hold)items[2]=items[savedAngleActive?HoldLabel:HoldManualLabel];
    else if(mode!=Mode::AutoLevel)items[2]=items[Blank];
    items[3]=items[hold?HoldLine:Blank];
    if(hold)rotateIndicator(items[3].pose,savedAngle);
    items[4]=items[Label+unsigned(reading.tool)];
    const unsigned value=unsigned(floorf(fabsf(angle)*10+.5f));
    items[5]=items[value?(angle<0?Minus:Plus):Blank];
    const unsigned color=value<=5?Mint:Amber;
    auto digit=[&](unsigned slot,unsigned glyph,float px){
        items[slot]=items[glyph];
        items[slot].pose.move({-px*scale*reduction,0,0});
    };
    digit(6,value>=100?color+value/100:unsigned(Blank),tensX);
    digit(7,color+value/10%10,unitsX);
    digit(8,color+value%10,tenthsX);
}
inline void payload(Item* items,float kg){
    // The decimal and unit stay in slot 9. Keep all four digit positions
    // reserved across zero, the 10 t boundary and attachment changes.
    const bool ok=kg>=0.f && kg<99995.f;
    const unsigned v=ok?unsigned(floorf(kg*.1f+.5f)):0;
    const float shift=ok && v<1000?8.5f:0.f;
    auto place=[&](unsigned slot,unsigned glyph,float x){
        items[slot]=items[glyph];
        items[slot].pose.move({(shift-x)*scale*reduction,0,0});
    };
    place(9,ok?LoadDot:LoadMissing,0);
    place(10,v>=1000?Load+v/1000:unsigned(Blank),-38.f);
    place(11,ok?Load+v/100%10:unsigned(Blank),-21.f);
    place(12,ok?Load+v/10%10:unsigned(Blank),4.f);
    place(13,ok?Load+v%10:unsigned(Blank),21.f);
}
inline bool display(uintptr_t game,uintptr_t machine,const LiveMesh* mesh,ItemList* list,
                    size_t prior,const Selection& selected){
    if(!mesh||!list||!list->first||!machine||!layout.wheelLoader||read<uintptr_t>(machine)!=game+layout.wheelLoader)return false;
    unsigned start;
    if(!panelRange(*mesh,start))return false;
    size_t count=(uintptr_t(list->end)-uintptr_t(list->first))/sizeof(Item);
    if(count>10000000 || prior>count || count-prior<Count || list->end>list->limit)return false;
    Item* items=list->end-Count;
    for(unsigned j=0;j<Count;j++)if(items[j].range!=start+j)return false;
    if(!layout.stock.matches(machine,Equipment::Loader)){
        list->end=items;
        return false;
    }
    Reading r={};
    bool valid=sample(game,machine,r);
    Mode mode=selected.forMachine(machine);
    if(mode==Mode::AngleHold && !selected.attached(machine))mode=Mode::Off;
    arrange(items,r,valid,mode,selected.savedAngle,selected.savedAngleActive);
    float kg=layout.payloadKg && read<uintptr_t>(machine+layout.attachment)?
             read<float>(machine+layout.payloadKg):-1.f;
    payload(items,kg);
    list->end=items+instrumentSlots;
    return true;
}
}
