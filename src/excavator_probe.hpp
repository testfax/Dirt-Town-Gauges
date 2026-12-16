#pragma once
#include "image.hpp"

namespace bucket::excavator {
struct Profile {
    uint32_t table=0, source=0, lookup=0, drawText=0, measure=0, line=0;
    uint32_t text[4]{};
    uint32_t tool=0, kg=0, ground=0, itemCall=0, finishItem=0;
    uint32_t grains=0,cutForce=0;
    bool switchRow=false,toolSpec=false,toolTips=false,heldRocks=false;
    bool screen()const{return table && source && lookup && drawText && measure && line && kg;}
    bool marker()const{return table && tool && ground && itemCall && finishItem;}
};
inline uint32_t relativeCall(const discovery::Image& im,uint32_t site){
    if(!im.text.contains(site,5) || im.u8(site)!=0xe8)return 0;
    auto target=site+5+im.u32(site+1);
    return im.text.contains(target)?target:0;
}
inline bool literal(const discovery::Image& im,uint32_t code,const char* name){
    return im.at(im.text,code,"488d0d........") &&
           im.stringAt(im.rodata,code+7+im.u32(code+3),name);
}
// Optional attachment layouts. A failed match must leave the stock cab,
// native tool payload and game-provided tip available independently.
inline void attachments(Profile& p,const discovery::Image& im,uint32_t width,
                        uint32_t poses,uint32_t claw,uint32_t mass,uint32_t mapInit){
    if(!p.toolSpec)return;
    auto spec=im.function(width),pose=im.function(poses);
    p.toolTips=poses && im.find(pose,"c5fe7f8360100000c5fe6f442440c5fe7f8380100000c5fe6f442460c5fe7f83a0100000") &&
        im.find(pose,"448b835c1200004889fa488d4c24204531e4488dab60120000") &&
        im.find(spec,"80bbb80a00000074744c8b8b600a00004c8b83680a0000") &&
        im.find(spec,"8b83900a000085c07820486bc01cc5fa10490cc5f258094c01c8c5fa104014c5fa584008") &&
        im.find(spec,"4c8d8398120000488d15........4889f1e8........4c8d83b0120000488d15");
    if(!claw || !mapInit || !mass || !literal(im,mass,
        "tick %d carry: picks up a %.0f kg rock at (%.2f, %.2f, %.2f), squatting for it"))return;
    // Follow the claw's own caught-body reader. Require the same rotor,
    // joint stride, body map, rock stride, active flag and kg getter.
    auto grip=im.function(claw);
    auto call=im.find(grip,"448b865c120000488d8c24........4889eac5f877|e8........488b8424");
    auto reader=relativeCall(im,call);
    p.heldRocks=reader &&
        im.at(im.text,reader+14,"488b4228488b98d0010000488ba8d8010000") &&
        im.at(im.text,reader+64,"4883c3304839dd7429393b75f34c8b4e08488b56104939d174268b43044983c1044883c330") &&
        im.find(grip,"4c8b97f01501004589fb49b8398ee3388ee3388e4181e3ffff7f00438b049a488b8f90150100488b9798150100") &&
        im.find(grip,"4c8d0cc049c1e1074901c9453b39") &&
        im.find(grip,"4180b9be010000000f84........418b11");
}
// Verify the built-in machine by its frame and draw methods, independently
// of instance name (for example, excavator_2). All addresses are RVAs.
inline Profile probe(const discovery::Image& im,uint32_t depth,uint32_t weight,uint32_t control){
    using namespace discovery;
    Profile p{};
    Unique table;
    for(uint32_t v=im.rodata.begin+16;v+0x298<=im.rodata.end;v+=8){
        if(im.read<uint64_t>(v-8) || im.read<uint64_t>(v-16))continue;
        if(im.at(im.text,im.ptr(v+0xe0),"c5fe6f82a01100004889c8c5fe7f01") &&
           im.at(im.text,im.ptr(v+0x120),"c5f81082801100004889c8c5f81101c3") &&
           im.at(im.text,im.ptr(v+0x138),"c5f057c9c5f8109ad0110000") &&
           im.find(im.function(im.ptr(v+32)),"c4c17d1185601900004180bda000000000"))table.add(v);
    }
    p.table=table.get();
    auto screen=im.function(depth),metrics=im.function(weight);
    if(!p.table || !screen || !metrics || !literal(im,depth,"DEPTH") ||
       !im.find(screen,"c4417b108568190000") ||
       !im.find(metrics,"c5f9108560190000488d9850e30000") ||
       !im.find(metrics,"c5fa108584110000488b442478") ||
       !im.find(metrics,"c5fa108d64110000488b442478"))return {};
    // The diagnostics' load_kg getter reads a float on the coupled tool.
    // The next two diagnostic fields are volume and cutting force.
    auto reader=relativeCall(im,weight);
    if(!im.at(im.text,reader,"c5f857c0488b81201a00004885c07408c5fa108000120000c3"))return {};
    p.tool=im.u32(reader+7);p.kg=im.u32(reader+20);
    // The stock excavator selects the pinned tool's spec in both step
    // functions. Verify the hammer and claw tests and the lip offset that
    // supplies the three world-space tooth coordinates.
    auto drive=im.function(im.ptr(p.table+0x18));
    auto pose=im.function(im.ptr(p.table+0x20));
    // Match the force written during the bucket pose update with the
    // excavator's cut_kn readout. Height checks work without this field.
    auto force=im.find(metrics,"c5fa1035........c5ca5985|........488b442478488d98b0e200004889d9");
    auto store=im.find(pose,"c4c17a1044243cc4c17a1185|........4d8bb5181a0000");
    if(force && store && im.u32(force)==0x19c4 && im.u32(store)==im.u32(force)){
        auto factor=force-4+im.u32(force-8);
        if(im.rodata.contains(factor,4) && im.read<float>(factor)==.001f)p.cutForce=im.u32(force);
    }
    p.toolSpec=im.find(drive,"488b93201a0000c5fa1183b80600004180fd020f944424604531f64885d2740f488b82f00f0000440fb6b0b80a0000") &&
        im.find(drive,"488b93201a00000fb68bed0f00004885d20f84........488b92f00f0000440fb6a200120000") &&
        im.find(pose,"498b8424f00f0000c4e27918800c130000c4c24198c2c5fc5ac0c5fd58c1c4c17d118560190000");
    const auto draw=im.function(im.ptr(p.table+0x210));
    if(draw && im.find(draw,"488b86f810000048398600110000") &&
       im.find(draw,"6644896b7a4c8b86f8100000")){
        auto a=im.find(draw,"4889da4889f1c5f877|e8........488b442460488b68084c8b40104c39c5");
        auto b=relativeCall(im,a);
        if(im.at(im.text,b,"4183f801744a4183f802741cc7828000000000000000")){
            p.itemCall=a;p.finishItem=b;
        }
    }
    // The section and context must match the game's excavator horn.
    auto map=control+16+im.u32(control+12);
    p.switchRow=control && im.rodata.contains(map,52) &&
        im.at(im.text,map+im.u32(map+6*4),"80fa030f94c0c3") &&
        im.at(im.text,map+im.u32(map+9*4),"80fa050f94c0c3");
    uint32_t h=relativeCall(im,depth-5);
    auto terrain=im.find(screen,"c4e37d19d201c5eb5ad2c5f877|e8........c4410b5ac6");
    if(im.at(im.text,h,"c5fa1081543a0000c5ea5ed0c5f25ec8c4e3690ad209") &&
       relativeCall(im,terrain)==h)p.ground=h;
    auto at=im.find(screen,"4889f24889d9|e8........4885c04989c50f94c04084e8");
    auto lookup=relativeCall(im,at);
    if(!im.at(im.text,lookup,"488b8910180100e9........"))return p;
    const auto reach=im.find(screen,"488d0d........e8........4889c6e8........4889742420c5e057db4889c14889c3");
    if(!literal(im,reach,"REACH"))return p;
    p.text[0]=im.find(screen,"c5f813842420030000|e8........c4c13a5ae8");
    p.text[1]=im.find(screen,"c5f813842428030000|e8........c57a102d");
    p.text[2]=im.find(screen,"c5f813842498030000|e8........b901000000");
    p.text[3]=im.find(screen,"c5f8138424a0030000|e8........c4c17a10953c130000");
    if(!(depth<p.text[0] && p.text[0]<p.text[1] && p.text[1]<reach &&
         reach<p.text[2] && p.text[2]<p.text[3]))return p;
    auto text=im.target(p.text[0]);
    for(auto site:p.text)if(!text || im.target(site)!=text)return p;
    auto measure=im.target(im.find(screen,"48c744242800000000|e8........c4e1f96ed8c57a102d........4989c4"));
    auto line=im.target(im.find(screen,"4889842400030000|e8........48b80000fc4300000244"));
    if(!im.at(im.text,text,"4881ec880000000f117424600f117c2470") ||
       !im.at(im.text,measure,"41554154555756534881ecd80000000f11742440") ||
       !im.at(im.text,line,"4883ec384181f9ffffff007645f3410f104004"))return p;
    p.measure=measure;p.line=line;p.source=at;p.lookup=lookup;p.drawText=text;
    return p;
}
}
