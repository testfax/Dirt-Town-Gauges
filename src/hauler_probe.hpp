#pragma once
#include "image.hpp"
namespace bucket::hauler {
struct Profile {
    uint32_t table=0,call=0,draw=0;
    bool loads=false,volume=false;
    uint32_t hoistCall=0,hoist=0,postCall=0,post=0,wake=0;
    bool switches=false;
    bool automatic()const{return table && hoistCall && hoist && postCall && post && wake && switches;}
};
// The hauler has its own rig builder and invokes the common mesh emitter.
// Resolve its call site independently of the loader, dozer and excavator.
inline Profile probe(const discovery::Image& im,uint32_t ref,uint32_t loads,uint32_t bins){
    Profile p{};
    if(!ref || !im.stringAt(im.rodata,ref+7+im.u32(ref+3),"cab_needle_rev") ||
       !im.stringAt(im.rodata,ref+22+im.u32(ref+18),"cab_needle_speed"))return {};
    auto draw=im.function(ref);
    if(!draw)return {};
    p.call=im.find(draw,"4c8d8be00100004d89e04889f2c1e81f488d8e50150000888328030000488b4424684889442420|e8........4d85ed");
    p.draw=im.target(p.call);
    if(!p.draw || !im.find(im.function(p.draw),"39bd2802000074..486bc72c4c8bb424........8b040241803c0600"))return {};
    for(uint32_t v=im.rodata.begin+16;v+0x218<=im.rodata.end;v+=8){
        if(im.ptr(v+0x210)!=draw.begin || im.read<uint64_t>(v-8) || im.read<uint64_t>(v-16))continue;
        if(p.table)return {};
        p.table=v;
    }
    if(!p.table)return {};
    auto method=[&](unsigned off){return im.function(im.ptr(p.table+off));};
    auto step=method(0x20);
    if(!im.find(step,"c5fa1183ac060000") || !im.find(step,"448b8168110000") ||
       !im.find(step,"c5fe7f8300130000c5fe6f8424........c5fe7f8320130000c5fe6f8424........c5fe7f8340130000") ||
       !im.find(method(0x18),"c57a100d........c532598a14080000c53259c8") ||
       !im.find(step,"c5fe7f83a0120000c5fe6f8424........c5fe7f83c0120000c5fe6f8424........c5fe7f83e0120000") ||
       !im.find(step,"c5fa118390130000488b4808e8........8b83cc130000488b93c4130000c5f057c9c5fa118394130000") ||
       !im.find(step,"c5fa1183a0130000c57811c07704c5b25dc1e8........c5fa59c6c5fa1183a4130000") ||
       !im.find(step,"c5fa1183a8130000") ||
       !im.at(im.text,im.ptr(p.table+0x1e8),"c4c17a6f00c5fa1189ac130000c5fa7f81b0130000c3") ||
       !im.find(method(0x1e0),"488b8158110000c5fa10a068080000c5fa10b070080000c5fa108874080000c57a108878080000"))return {};
    p.loads=loads && im.find(draw,"4c8baef80000004c8b8e00010000") &&
        im.find(draw,"4983c6014981c7a00100004983c5604983fe06");
    auto shape=method(0x1e0);
    if(!im.find(shape,"c57a109880080000c4c16a59d2c57a10a084080000c5fa109860080000") ||
       !im.find(shape,"c5fa10b87c0800004c89cec4c1725cc1c4c17258e9c57a10b064080000c57a10a86c080000"))return {};
    auto call=im.find(im.function(bins),"488d8d08010000|e8........c5fb5ac0");
    auto volume=im.function(im.target(call));
    p.volume=bins && call && im.find(method(0x1c0),"448b92e00f0000488d44241f4989c84989d14883e0e04585d2") &&
        im.find(volume,"498b90880000004d8b8890000000") && im.find(volume,"c4c17a104010c4c17a594014c5fa5ac0c4e2f199c4");
    // Isolate assisted hoisting from passive telemetry. Verify the manual
    // input, both activation calls, the native rate and the hinge limits.
    auto drive=method(0x18);
    auto a=im.find(drive,"8b936811000041b8010000004889f1c5fa114c244c|e8........8b936c11000041b8010000004889f1e8........c5fa104c244c");
    auto wake=im.target(a);
    auto b=im.find(drive,"c5f877c5fa10573cc5f810de4889d9|e8........4889f24889d9e8........c5f857c0488b8358110000");
    auto motor=im.target(b),post=im.target(b+11);
    auto f=im.function(motor);
    if(a && b && wake && im.target(a+20)==wake && motor && post &&
       // Require the third body ID in both the bed load path and the rig.
       im.find(drive,"4c8d4c24504889e9488d93701100004c8d442470c4e35921e010") &&
       im.find(step,"448b83701100004889fa4889f1e8........488b4610488b16") &&
       im.at(im.function(wake),wake,"56534883ec28488b4128488b58384881c3f8000000") &&
       im.at(im.function(post),post,"4157415641554154555756534881ec........c5f811b42470010000") &&
       im.find(drive,"c5fa104708c5782fd80f86........c57a119b10100000") &&
       im.find(drive,"c5fa118b101000000f8a........0f85........c5f82ec8") &&
       im.at(f,motor,"56534881eca8000000c5f811742450c5f8117c2460") &&
       im.find(f,"488b8158110000488b9980170000c5fa108098080000c5fa59809c080000") &&
       im.find(f,"c5f259b094080000c5ca59f2c54a59c3c5fa117314c5ba584310c5fa114310") &&
       im.find(f,"c5fa102d........c5d259aa90080000c5d25de2c57a104b18c4412857d2c5fa116310")){
        p.hoistCall=b;p.hoist=motor;p.postCall=b+11;p.post=post;p.wake=wake;
    }
    return p;
}
}
