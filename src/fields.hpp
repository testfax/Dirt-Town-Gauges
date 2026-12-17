#pragma once
#include "image.hpp"

// These are offsets, never cached pointers into an instance. Zero until the
// startup pass has recovered them from this process's mapped image.
namespace bucket::discovery {
struct Field {
    uint32_t& base;
    unsigned delta=0,align=4,low=0x80,high=0x6000;
    constexpr Field(uint32_t& dest,unsigned plus=0,unsigned alignment=4,
                    unsigned min=0x80,unsigned max=0x6000):
        base(dest),delta(plus),align(alignment),low(min),high(max){}
    bool set(uint32_t raw)const{
        if(raw<delta)return false;
        auto value=raw-delta;
        if(value<low || value>high || value%align || (base && value!=base))return false;
        base=value;
        return true;
    }
};
inline Field ptrField(uint32_t& v,unsigned d=0){return {v,d,8};}
inline Field scene(uint32_t& v,unsigned d=0,unsigned a=8){return {v,d,a,0x100,0x100000};}
inline Field small(uint32_t& v,unsigned d=0,unsigned a=4){return {v,d,a,1,0x1000};}
// @ consumes a little-endian field displacement, # a one-byte operand.
// Repeated captures must agree, including captures across methods.
template<class... Args>
bool bindAt(const Image& im,Span s,uint32_t at,const Pattern& pattern,Args&&...args){
    if(!at || pattern.fields!=sizeof...(args) || !im.at(s,at,pattern))return false;
    const Field values[]={args...};
    for(unsigned i=0;i<pattern.fields;++i){
        auto cap=pattern.capture[i];
        auto pos=at+(cap&0x7f);
        if(!values[i].set((cap&0x80)?im.u8(pos):im.u32(pos)))return false;
    }
    return true;
}
template<class... Args>
bool capture(const Image& im,Span s,const Pattern& pattern,Args&&...args){
    return bindAt(im,s,im.find(s,pattern),pattern,args...);
}
// Enumerate only contiguous methods of a primary table. Never infer a
// method by selecting the nearest matching address in another table.
inline uint32_t primary(const Image& im,uint32_t method){
    if(!method || !im.text.contains(method))return 0;
    Unique hit;
    for(auto i=im.rodata.begin+16;i+8<=im.rodata.end;i+=8){
        if(im.ptr(i)!=method)continue;
        uint32_t a=i;
        while(a>im.rodata.begin+16 && i-a<160*8 && im.text.contains(im.ptr(a-8)))a-=8;
        if(im.read<uint64_t>(a-16)==0 && im.read<uint64_t>(a-8)==0)hit.add(a);
    }
    return hit.get();
}
inline uint32_t member(const Image& im,uint32_t table,const Pattern& anchor,bool entry=false){
    if(!table)return 0;
    Unique hit;
    for(auto i=table;i<table+160*8 && im.rodata.contains(i,8);i+=8){
        auto a=im.ptr(i);
        if(!im.text.contains(a))break;
        auto f=im.function(a);
        if(entry?im.at(im.text,a,anchor):(f.begin==a && im.find(f,anchor))){
            if(hit.first!=a)hit.add(a);
        }
    }
    return hit.get();
}
}
