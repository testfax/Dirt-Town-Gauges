#pragma once
#include "fields.hpp"

namespace bucket {
// The class keys are the same ones used in the built-in shop. A machine
// instance can have a numeric delivery suffix. Keep internal underscores.
enum class Equipment : unsigned {Loader,Excavator,Dozer,Hauler,Count};
constexpr unsigned equipmentCount=unsigned(Equipment::Count);
constexpr const char* itemKeys[equipmentCount]={"large_loader","excavator","dozer","hauler"};
struct ItemId {const char* text;size_t n;};
inline ItemId itemClass(ItemId instance){
    if(!instance.text || !instance.n || instance.n>255)return {};
    size_t i=instance.n;
    while(i && instance.text[i-1]>='0' && instance.text[i-1]<='9')--i;
    if(i && i<instance.n && instance.text[i-1]=='_')instance.n=i-1;
    return instance;
}
struct Stock {
    uint32_t classSource=0,first=0,count=0;
    bool known[equipmentCount]{};
    bool has(Equipment type)const{
        return classSource && unsigned(type)<equipmentCount && known[unsigned(type)];
    }
    bool matches(uintptr_t machine,Equipment type)const{
        if(!machine || !has(type))return false;
        ItemId view{};
        memcpy(&view,reinterpret_cast<const void*>(machine+classSource),sizeof view);
        auto id=itemClass(view);
        auto key=itemKeys[unsigned(type)];
        return id.n==strlen(key) && !memcmp(id.text,key,id.n);
    }
};
namespace discovery {
// This is the game's original catalog, before live mods append their rows.
// Recover its base and length from the copy into the registry. Count only
// exact, unique vehicle entries. Never query the shop from a draw callback.
inline Stock stockClasses(const Image& im,uint32_t machine,uint32_t catalog,uint32_t items,uint32_t digits){
    Stock p{};
    // Recover the view used to print both the instance and the class.
    // The game strips one final _<decimal digits> for the class label.
    if(!digits)return {};
    auto diagnostics=im.function(digits);
    // The class operation is independent of the exact diagnostic heading.
    // The length and pointer must agree with the later class print call.
    Span before{digits-diagnostics.begin>160?digits-160:diagnostics.begin,digits};
    auto view=im.find(before,"488b7e..4885ff74..4c8b66..488d6fff");
    if(!view || (machine && machine+12!=view) ||
       !bindAt(im,before,view,"488b7e#4885ff74..4c8b66#488d6fff",
              small(p.classSource,8,8),small(p.classSource,0,8)))return {};
    auto cls=im.find(diagnostics,"4c8b4e..894c24304189f889542428488b8c24........|488d15........896c24484489642440");
    constexpr char heading[]="class %.*s";
    auto format=cls+7+im.u32(cls+3);
    if(!cls || digits>=cls || cls-digits>1024 ||
       !im.stringAt(im.rodata,digits+7+im.u32(digits+3),"0123456789") ||
       !im.rodata.contains(format,sizeof heading) || memcmp(im.bytes+format,heading,sizeof heading-1) ||
       (machine && im.u8(machine-15)!=p.classSource) ||
       p.classSource>=120 || p.classSource!=im.u8(cls-20))return {};
    // The shop copies this table and the item lookup walks it directly.
    // Accept either independent reference. Two references must agree.
    if(!catalog && !items)return {};
    uint32_t start=0,bytes=0;
    if(catalog){
        if(catalog<16 || !im.at(im.function(catalog),catalog-16,
            "b9........e8........41b8........488d15........4889c148894424..e8"))return {};
        bytes=im.u32(catalog-4);
        start=catalog+7+im.u32(catalog+3);
        if(bytes!=im.u32(catalog-15))return {};
    }
    constexpr uint32_t record=32;
    if(items){
        auto base=items+7+im.u32(items+3),size=im.u32(items+15);
        if(catalog && (base!=start || size!=bytes))return {};
        start=base;bytes=size;
    }
    if(!bytes || bytes%record || bytes>4096*record || !im.rodata.contains(start,bytes))return {};
    p.first=start;p.count=bytes/record;
    Unique entries[equipmentCount]{};
    for(auto r=start;r<start+bytes;r+=record){
        if(im.u8(r+24)!=0)continue;
        auto id=im.ptr(r);
        if(!im.rodata.contains(id) || !im.rodata.contains(im.ptr(r+8)))continue;
        for(unsigned i=0;i<equipmentCount;++i)
            if(im.stringAt(im.rodata,id,itemKeys[i]))entries[i].add(r);
    }
    for(unsigned i=0;i<equipmentCount;++i)p.known[i]=entries[i].get()!=0;
    return p;
}
}
}
