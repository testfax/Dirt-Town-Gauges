#pragma once
#include "image.hpp"

// All signatures are checked once, before installing any hooks. A changed
// dozer profile must never affect the wheel loader or its switches.
namespace bucket::blade {
struct Profile {
    uint32_t table=0,call=0,draw=0;
    uint32_t grains=0,materials=0;
    bool grade=false,motion=false,engine=false,effort=false;
};
// Verify the dozer metrics writer and the two leaf functions that produce
// its normalized "push" value. Neither leaf needs an unwind table entry.
// Read the track values directly on tick and never call game code here.
inline bool verifyEffort(const discovery::Image& im,uint32_t call,uint32_t vt){
    if(!call || !im.at(im.text,call,"e8........"))return false;
    const auto wrapper=call+5+im.u32(call+1);
    if(!im.at(im.text,wrapper,
        "80b9a0000000007517488b91300f0000488b81380f00004829d04883f8787f08c5f857c0c30f1f004889d1e9........"))return false;
    const auto f=wrapper+48+im.u32(wrapper+44);
    if(!im.at(im.text,f,"c5f857c0c5fa104944c5f82ec87a61755fc5f857c0c5fa1089bc000000") ||
       !im.at(im.text,f+0x30,"c5fa1091cc000000c5e057dbc5f259cac5f82fcb76e3c5fa1089c0000000") ||
       !im.at(im.text,f+0x70,"c5fa104154c5e857d2c5f259c8c5f82fca768ec5fa104948") ||
       !im.at(im.text,f+0x5e,"c5ea5ed1c5ea5fc0c3") ||
       !im.at(im.text,f+0x98,"c5fa5ec1c5fa5fc2"))return false;
    // Confirm that the stock machine also uses this pair of track records.
    return im.find(im.function(im.ptr(vt+0x18)),
        "488b83300f0000c5fa10404cc5fa5880c4000000c5fa1183a0060000")!=0;
}
// The excavator and dozer use the same simulation index. A change to the
// dozer model or the material density calculation cannot disable the ring.
inline uint32_t grainGrid(const discovery::Image& im,uint32_t Grains,uint32_t Cells,uint32_t Insert){
    // Match the game's own live-grain diagnostic reader, including record
    // stride, active state and the container flag field.
    auto g=Grains;
    auto csv=im.function(g);
    if(!g || !im.find(csv,"418b461c85c00f84........c4c17a1006") ||
       !im.find(csv,"4983c6304c39f60f85") || !im.find(csv,"418b462c") ||
       !im.find(csv,"4d69c970010000"))return 0;
    // Validate both the read and insertion paths for the local cell lists.
    auto cell=im.function(Cells);
    if(!cell || !im.find(cell,"c5fa1081543a00008ba9443a0000") ||
       !im.find(cell,"398b483a0000") ||
       !im.find(cell,"442bab643a0000458d6502c4e3790ac009c5fa2cc02b81683a0000") ||
       !Insert)return 0;
    auto offset=im.u32(g);
    return offset>=0x4000 && offset<=0x6000 && !(offset&7) &&
           im.u32(g+7)==offset+8 ? offset : 0;
}
// The caller resolves all anchors in the existing single image scan.
inline Profile probe(const discovery::Image& im,uint32_t BladePose,uint32_t Grains,uint32_t Density,
                     uint32_t Volume,uint32_t DrivePush){
    using namespace discovery;
    auto pose=im.function(BladePose);
    if(!pose || !im.find(pose,"c5fe7f8360140000"))return {};
    Unique table;
    for(uint32_t v=im.rodata.begin+16;v+0x2b0<=im.rodata.end;v+=8){
        if(!im.read<uint64_t>(v-8) && !im.read<uint64_t>(v-16) && im.ptr(v+32)==pose.begin
           && im.at(im.text,im.ptr(v+0x210),"4883b98805000000"))table.add(v);
    }
    auto vt=table.get();
    if(!vt)return {};
    // Only the stock machine's draw wrapper, its own rig and the checked
    // draw item emitter. Never install on the generic mod renderer.
    auto wrapper=im.ptr(vt+0x210);
    if(!im.at(im.text,wrapper+32,"4989d04889ca4881c140100000e9........"))return {};
    auto draw=wrapper+50+im.u32(wrapper+46);
    auto scope=im.function(draw);
    if(!scope || scope.begin!=draw ||
       !im.find(scope,"498d4d304989d94889f2"))return {};
    auto call=im.find(scope,"c5fa1183b00000004889442420|e8........4180bd6002000000");
    auto emit=im.target(call);
    auto f=im.function(emit);
    if(!emit || !im.find(f,"39bd2802000074..486bc72c4c8bb424........8b040241803c0600"))return {};
    auto item=im.target(im.find(f,"49c1e0054c038424........|e8........"));
    if(!item || !im.find(im.function(item),"6689537ac5fe7f434088437c") ||
       !im.find(im.function(item),"498d80e0feffff"))return {};
    if(!Grains)return {};
    auto g=Grains;
    auto csv=im.function(g);
    auto m=im.find(csv,"488b93|........488b83........48b9a737bde94d6f7ad3458b4e0c");
    auto density=Density;
    if(!m || !density || im.u32(m)!=im.u32(density) || im.u32(m+7)!=im.u32(m)+8 ||
       im.u32(density+7)!=im.u32(m)+8 || im.u32(g+7)!=im.u32(g)+8)return {};
    uint32_t grains=im.u32(g),materials=im.u32(m);
    if(materials<0x2000 || materials>0x4000 || grains<0x4000 || grains>0x6000 ||
       ((grains|materials)&7))return {};
    auto vol=Volume;
    if(!vol || !im.find(im.function(vol),"468b1493c4c1db2ac2c5fb59c5c5fb59c2c5fb5ac0") ||
       !im.find(im.function(vol),"488b91........488b81........488ba990600100"))return {};
    auto literal=vol+4+im.u32(vol);
    double cubic=im.read<double>(literal);
    if(!im.rodata.contains(literal,8) || !(cubic>.00124999 && cubic<.00125001))return {};
    // The optional live mount reads the exact frame used for the grade
    // display. A changed signature leaves the static mesh mount usable.
    bool grade=im.at(scope,call+5,"4180bd60020000000f84........488b862810000080b8f108000000") &&
        im.find(scope,"c4417810a580020000c5fa10a0f4080000") &&
        im.find(scope,"c4e35921a0f808000010c44178108570020000c4c17810ad90020000c44178108da0020000") &&
        im.find(scope,"c5fa1080fc080000") &&
        im.find(scope,"8b8638100000c5fe7f4320") && im.find(scope,"c5fe7f4340") && im.find(scope,"c5fe7f7b60");
    // Match the D5 simulation step that publishes both track speeds and
    // the signed ground speed along the machine's forward axis.
    bool motion=im.find(pose,"c5fa104024c5fa1183b0130000c5fa10909c000000") &&
        im.find(pose,"c5fa1193b4130000c5f85ac9c4e2f1a883a0130000") &&
        im.find(pose,"c5f858c1c5f858c3c5fa1183ac060000");
    // The game's engine_load reader is a leaf function. Match the whole
    // getter, including both zero paths, without requiring unwind metadata.
    const auto reader=im.ptr(vt+0x2a8);
    bool engine=im.at(im.text,reader,"80b9a0000000007517488b81a01600004885c0740bc5fa1000c3............c5f857c0c3");
    return {vt,call,emit,grains,materials,grade,motion,engine,engine && verifyEffort(im,DrivePush,vt)};
}
}
