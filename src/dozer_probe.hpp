#pragma once
#include "fields.hpp"

// All signatures are checked once, before installing any hooks. A changed
// dozer profile must never affect the wheel loader or its switches.
namespace bucket::blade {
struct Terrain {
    uint32_t size,step,origin,heads,links;
};
struct Fields {
    uint32_t centre,rotation,tracks,disabled,engine,speed,sides;
    uint32_t rig,spec,grade,frame,offset,materialStride,density;
    uint32_t command,limit,force,stride;
    float volume;
};
struct Profile {
    uint32_t table=0,call=0,draw=0;
    uint32_t grains=0,materials=0,mesh=0;
    bool grade=false,motion=false,engine=false,effort=false;
    Fields f{};
};
// Verify the dozer metrics writer and the two leaf functions that produce
// its normalized "push" value. Neither leaf needs an unwind table entry.
// Read the track values directly on tick and never call game code here.
inline bool verifyEffort(const discovery::Image& im,uint32_t call,uint32_t vt,Fields& d){
    using namespace discovery;
    if(!call || !im.at(im.text,call,"e8........"))return false;
    auto wrapper=call+5+im.u32(call+1);
    if(!bindAt(im,im.text,wrapper,
        "80b9@007517488b91@488b81@4829d04883f8#7f08c5f857c0c30f1f004889d1e9........",
        Field(d.disabled,0,1),ptrField(d.tracks),ptrField(d.tracks,8),small(d.stride)))return false;
    auto f=wrapper+48+im.u32(wrapper+44);
    auto drive=member(im,vt,"488b83........c5fa1040..c5fa5880........c5fa1183");
    uint32_t other=0,check=0;
    return bindAt(im,im.text,f,"c5f857c0c5fa1049#c5f82ec87a61755fc5f857c0c5fa1089@",
                small(d.command),small(d.command,d.stride)) &&
        bindAt(im,im.text,f+0x30,"c5fa1091@c5e057dbc5f259cac5f82fcb76e3c5fa1089@",
                small(d.force,d.stride),small(d.limit,d.stride)) &&
        bindAt(im,im.text,f+0x70,"c5fa1041#c5e857d2c5f259c8c5f82fca768ec5fa1049#",
                small(d.force),small(d.limit)) &&
        im.at(im.text,f+0x5e,"c5ea5ed1c5ea5fc0c3") && im.at(im.text,f+0x98,"c5fa5ec1c5fa5fc2") &&
        capture(im,im.function(drive),"488b83@c5fa1040#c5fa5880@c5fa1183",
                ptrField(d.tracks),small(other),small(check)) && check==other+d.stride &&
        d.command<d.limit && d.limit<d.force && d.force+4<=d.stride;
}
// The excavator and dozer use the same simulation index. A change to the
// dozer model or the material density calculation cannot disable the ring.
inline uint32_t grainGrid(const discovery::Image& im,uint32_t g,uint32_t cells,uint32_t insert,Terrain& t){
    using namespace discovery;
    auto csv=im.function(g),cell=im.function(cells);
    if(!g || !im.find(csv,"418b461c85c00f84........c4c17a1006") ||
       !im.find(csv,"4983c6304c39f60f85") || !im.find(csv,"418b462c") ||
       !capture(im,cell,"c5fa1081@8ba9@89d04889cb89ea",scene(t.step,0,4),scene(t.size,0,4)) ||
       !capture(im,cell,"398b@0f8e........4c8b83",scene(t.size,4,4)) ||
       !capture(im,cell,"442bab@458d6502c4e3790ac009c5fa2cc02b81@",scene(t.origin,0,4),scene(t.origin,4,4)) ||
       !bindAt(im,im.text,cells,"4c8b83@4489f2418b149085d20f88........4c8bbb@",scene(t.heads),scene(t.links)) ||
       !bindAt(im,im.text,insert,"498b97@899c24........4889d848c1e3024801da8b0a85c90f88........498b87@890cb8892a",
            scene(t.heads),scene(t.links)) || t.heads+24>t.links || t.step==t.size)return 0;
    uint32_t offset=0;
    return scene(offset).set(im.u32(g)) && scene(offset,8).set(im.u32(g+7))?offset:0;
}
// The caller resolves all anchors in the existing single image scan.
inline Profile probe(const discovery::Image& im,uint32_t BladePose,uint32_t Grains,uint32_t Density,
                     uint32_t Volume,uint32_t DrivePush){
    using namespace discovery;
    Profile p{};
    auto& d=p.f;
    auto pose=im.function(BladePose);
    auto vt=primary(im,pose.begin);
    uint32_t end=0,mesh=0;
    if(!vt || !bindAt(im,im.text,BladePose,"c5f81183@c5fa10433c4889f24889d9c5fa1183@",Field(d.rotation,0,16),end) ||
       !capture(im,pose,"c5fe7f83@c4c17a105524",Field(d.centre,0,8)) ||
       d.centre+32!=d.rotation || end<=d.rotation)return {};
    const auto wrapper=member(im,vt,"4883b9........0074054584c07411450fb6c0e9",true);
    if(!wrapper || !bindAt(im,im.text,wrapper,"4883b9@00",ptrField(mesh)) ||
       !bindAt(im,im.text,wrapper+32,"4989d04889ca4881c1@e9........",ptrField(d.rig)))return {};
    auto draw=wrapper+50+im.u32(wrapper+46);
    auto scope=im.function(draw);
    if(!scope || scope.begin!=draw ||
       !im.find(scope,"498d4d304989d94889f2"))return {};
    auto call=im.find(scope,"c5fa1183b00000004889442420|e8........4180bd........00");
    auto emit=im.target(call);
    auto f=im.function(emit);
    if(!emit || !im.find(f,"39bd2802000074..486bc72c4c8bb424........8b040241803c0600"))return {};
    auto item=im.target(im.find(f,"49c1e0054c038424........|e8........"));
    if(!item || !im.find(im.function(item),"6689537ac5fe7f434088437c") ||
       !im.find(im.function(item),"498d80e0feffff"))return {};
    // The mesh in the type-specific wrapper must also be the one supplied
    // to the stock draw routine. Machine names are editable per instance.
    if(!capture(im,scope,"488b82@448b39",ptrField(mesh)))return {};
    p.table=vt;p.call=call;p.draw=emit;p.mesh=mesh;
    // Failure of the material reader leaves engine and slip available.
    auto csv=im.function(Grains);
    auto m=im.find(csv,"488b93|........488b83........48b9a737bde94d6f7ad3458b4e0c");
    auto vol=Volume;
    uint32_t materials=0;
    if(Grains && m && Density && vol && scene(materials).set(im.u32(m)) &&
       scene(materials).set(im.u32(Density)) && scene(materials,8).set(im.u32(m+7)) &&
       scene(materials,8).set(im.u32(Density+7)) &&
       capture(im,csv,"4d69c9@4c896c24",Field(d.materialStride,0,8,64,4096)) &&
       Field(d.density,0,4,4,4092).set(im.u32(Density+21)) &&
       d.density==im.u32(vol+28) && d.density+4<=d.materialStride &&
       im.find(im.function(vol),"468b1493c4c1db2ac2c5fb59c5c5fb59c2c5fb5ac0")){
        auto literal=vol+4+im.u32(vol);
        double cubic=im.read<double>(literal);
        if(im.rodata.contains(literal,8) && cubic>.000001 && cubic<.1){
            d.volume=float(cubic);p.grains=im.u32(Grains);p.materials=materials;
        }
    }
    p.grade=bindAt(im,scope,call+5,"4180bd@000f84........488b86@80b8@00",
                Field(d.grade,0,1),ptrField(d.spec),Field(d.offset,0,1)) &&
        capture(im,scope,"c4417810a5@c5fa10a0@",Field(d.frame,16),Field(d.offset,3,1)) &&
        capture(im,scope,"c4e35921a0@10c441781085@c4c17810ad@c44178108d@",
             Field(d.offset,7,1),d.frame,Field(d.frame,32),Field(d.frame,48)) &&
        capture(im,scope,"c5fa1080@c4e37904ceff",Field(d.offset,11,1)) &&
        im.find(scope,"c5fe7f4320") && im.find(scope,"c5fe7f4340") && im.find(scope,"c5fe7f7b60");
    if(p.grade)d.offset+=3;
    p.motion=capture(im,pose,"c5fa104024c5fa1183@c5fa10909c000000",d.sides) &&
        capture(im,pose,"c5fa1193@c5f85ac9c4e2f1a883",Field(d.sides,4)) &&
        capture(im,pose,"c5f858c1c5f858c3c5fa1183@",d.speed);
    auto getter=member(im,vt,"80b9........007517488b81........4885c0740bc5fa1000c3",true);
    p.engine=bindAt(im,im.text,getter,"80b9@007517488b81@4885c0740bc5fa1000c3............c5f857c0c3",
             Field(d.disabled,0,1),ptrField(d.engine));
    p.effort=p.engine && verifyEffort(im,DrivePush,vt,d);
    return p;
}
}
