#pragma once
#include "fields.hpp"
#include "page_probe.hpp"
#include "rotator_probe.hpp"

namespace bucket::excavator {
struct Fields {
    uint32_t basis,tip,step,mesh,spec,claw,hammer,width;
    uint32_t boxes,chisel,pivot,jaws,pose,jawPose,grip,rotor;
    uint32_t world,joints,rocks,rockMap,active,mass;
};
struct RockLayout {
    uint32_t physics=0,pose=0,variants=0,half=0,variant=0,points=0,planes=0;
};
struct Profile {
    uint32_t table=0, source=0, lookup=0, drawText=0, measure=0, line=0;
    uint32_t text[4]{};
    uint32_t tool=0, kg=0, ground=0, itemCall=0, finishItem=0;
    uint32_t grains=0,cutForce=0;
    bool switchRow=false,toolSpec=false,toolTips=false,heldRocks=false,itemRedirected=false;
    Fields f{};
    rotator::Profile rot{};
    RockLayout rock{};
    PageLayout page{};
    uint32_t clipCall=0,clip=0;
    bool screen()const{return table && source && lookup && drawText && measure && line && kg;}
    bool marker()const{return table && tool && ground && itemCall && finishItem;}
};
inline uint32_t relativeCall(const discovery::Image& im,uint32_t site){
    if(!im.text.contains(site,5) || im.u8(site)!=0xe8)return 0;
    auto target=site+5+im.u32(site+1);
    return im.text.contains(target)?target:0;
}
inline uint32_t named(const discovery::Image& im, discovery::Span area,const discovery::Pattern& pattern,
                      uint32_t operand,const char* key){
    discovery::Unique found;
    for(auto a=area.begin;area.contains(a,pattern.n);++a)
        if(im.at(area,a,pattern) && im.stringAt(im.rodata,a+operand+4+im.u32(a+operand),key))found.add(a);
    return found.get();
}
inline bool literal(const discovery::Image& im,uint32_t code,const char* name){
    return im.at(im.text,code,"488d0d........") &&
           im.stringAt(im.rodata,code+7+im.u32(code+3),name);
}
// Optional attachment layouts. A failed match must leave the stock cab,
// native tool payload and game-provided tip available independently.
inline void attachments(Profile& p,const discovery::Image& im,uint32_t width,
                        uint32_t poses,uint32_t claw,uint32_t mass,uint32_t mapInit){
    using namespace discovery;
    auto& e=p.f;
    if(!p.toolSpec || width<8)return;
    auto spec=im.function(width),pose=im.function(poses);
    p.toolSpec=bindAt(im,spec,width-8,"c5fa1093@488d15........4889f1e8........c5fa1093@c5fa1183@",
        e.width,Field(e.width,4),e.width) &&
        bindAt(im,spec,width+46,"c5fa1093@c5fa1183@488d15........4889f1e8........c5fa1093@c5fa1183@",
            Field(e.width,8),Field(e.width,4),Field(e.width,12),Field(e.width,8)) &&
        im.stringAt(im.rodata,width+46+23+im.u32(width+46+19),"back_z") &&
        im.stringAt(im.rodata,width+77+23+im.u32(width+77+19),"lip_z");
    if(!p.toolSpec)return;
    // Confirm the profile list and the adjacent load geometry before
    // sampling any bucket shell. The aiming ring uses a separate tip.
    const auto shape=named(im,spec,"488d05........c5fa5fc14889e9488d7e30",3,"profile");
    uint32_t profile=0;
    if(shape && shape<width && im.stringAt(im.rodata,width+38+im.u32(width+34),"floor_y") &&
       capture(im,spec,"488b83@488bb3@4989c04929f04983f8080f8e",ptrField(profile,8),ptrField(profile)) &&
       capture(im,spec,"4c8bb3@488b93@4939d60f84........c4413814c1",ptrField(profile,8),ptrField(profile,16)))
        p.page.profile=profile;
    // The soil load can be narrower than the actual rear plate. Verify
    // the bucket's physical width and wall inset separately from its payload.
    const auto dims=named(im,spec,"488d15........4889c1e8........c5fa1093........c5fa1183........488d15........",34,"wall_inset");
    uint32_t physical=0,inset=0;
    if(dims>=8 && dims<shape && im.stringAt(im.rodata,dims+7+im.u32(dims+3),"width") &&
       bindAt(im,spec,dims-8,"c5fa1093@488d15........4889c1e8........c5fa1093@c5fa1183@",physical,inset,physical) &&
       bindAt(im,spec,dims+31,"488d15........4889f1e8........c5fa1093........c5fa1183@",inset)){
        p.page.shellWidth=physical;p.page.inset=inset;
    }
    const auto plates=named(im,spec,"4c8d83........488d15........4889f1e8",10,"shell");
    uint32_t configured=0;
    if(plates && plates>width && bindAt(im,spec,plates,"4c8d83@",ptrField(configured)) &&
       configured==profile+24)p.page.boxes=configured;
    auto pivots=named(im,spec,"488d05........488dac24........31d248c78424........0000000048898424........488d83........48898424........488d05",3,"pivots");
    auto boxes=named(im,spec,"4c8d83........488d15........4889f1e8........4c8d83........488d15........4889f1e8........c5fa1093",10,"jaw_a_boxes");
    p.toolTips=poses && bindAt(im,pose,poses,"c5fe7f8403@c5fe6f4620c5fe7f8403@c5fe6f4640c5fe7f8403@488b83@",
            Field(e.jawPose,0,16),Field(e.jawPose,32),Field(e.jawPose,64),ptrField(e.grip)) &&
        capture(im,pose,"c5fe7f83@c5fe6f442440c5fe7f83@c5fe6f442460c5fe7f83@4885c9",
                Field(e.pose,0,16),Field(e.pose,32),Field(e.pose,64)) &&
        capture(im,pose,"448b83@4889fa488d4c24204531e4488dab",e.rotor) &&
        capture(im,spec,"80bb@0074744c8b8b@4c8b83@",Field(e.hammer,0,1),ptrField(e.boxes),ptrField(e.boxes,8)) &&
        capture(im,spec,"8b83@85c07820486bc01cc5fa10490cc5f258094c01c8c5fa104014c5fa584008",e.chisel) &&
        capture(im,spec,"8993@4883c2014883c11c4c39c272",e.chisel) &&
        pivots && im.stringAt(im.rodata,pivots+7+im.u32(pivots+3),"pivots") &&
        Field(e.pivot,0,16).set(im.u32(pivots+40)) &&
        boxes && im.stringAt(im.rodata,boxes+14+im.u32(boxes+10),"jaw_a_boxes") &&
        im.stringAt(im.rodata,boxes+36+im.u32(boxes+32),"jaw_b_boxes") &&
        ptrField(e.jaws).set(im.u32(boxes+3)) && ptrField(e.jaws,24).set(im.u32(boxes+25));
    if(!claw || !mapInit || mass<16 || !literal(im,mass,
        "tick %d carry: picks up a %.0f kg rock at (%.2f, %.2f, %.2f), squatting for it"))return;
    auto grip=im.function(claw);
    auto call=im.find(grip,"448b86........488d8c24........4889eac5f877|e8........488b8424");
    auto reader=relativeCall(im,call);
    uint32_t container=0;
    p.heldRocks=reader && Field(e.rotor).set(im.u32(call-18)) &&
        bindAt(im,grip,claw,"4883be@000f84........4c8bbe........488daf@",ptrField(e.grip),scene(container)) &&
        bindAt(im,im.text,reader+14,"488b42#488b98@488ba8@",small(e.world,0,8),ptrField(e.joints),ptrField(e.joints,8)) &&
        im.at(im.text,reader+64,"4883c3304839dd7429393b75f34c8b4e08488b56104939d174268b43044983c1044883c330") &&
        bindAt(im,im.text,mapInit,"41b80000040031d2e8........b90002000048c783@01000000488983@",scene(e.rockMap,16),scene(e.rockMap)) &&
        capture(im,grip,"4c8b97@4589fb49b8398ee3388ee3388e4181e3ffff7f00438b049a488b8f@488b97@",
            scene(e.rockMap),scene(e.rocks),scene(e.rocks,8)) &&
        im.find(grip,"4c8d0cc049c1e1074901c9453b39") &&
        capture(im,grip,"4180b9@000f84........418b11",Field(e.active,0,1,1,0x47f)) &&
        small(e.mass).set(im.u8(mass-12));
    if(p.heldRocks)e.world+=container;
}
// Resolve the read-only body pose from the game's rock diagnostics, and
// cross-check dimensions against the two rock/soil intersection paths.
// Keep the optional boulder surface independent of normal depth placement.
inline void rockSurface(Profile& p,const discovery::Image& im,uint32_t csv,uint32_t hull){
    using namespace discovery;
    if(!p.heldRocks || !csv || !hull)return;
    RockLayout s{};
    const auto diag=im.function(csv),clip=im.function(hull);
    const auto header=csv+7+im.u32(csv+3);
    constexpr char columns[]="rock,key,mat,x,y,z,qx,qy,qz,qw,hx,hy,hz,m3,";
    if(!im.rodata.contains(header,sizeof columns) || memcmp(im.bytes+header,columns,sizeof columns-1) ||
       !bindAt(im,diag,csv+12,"498b96@493996@",scene(p.f.rocks),scene(p.f.rocks,8)) ||
       !capture(im,diag,"c5c25a43#c441225adbc57b106b20c4417b10642468c5c25a53#c5c25a4b14",
                small(s.half),small(s.half,8)))return;
    auto body=im.find(diag,"448b03498d96........4c89e1|e8........498b442410498b1424c4411057ed");
    if(!body || !scene(s.physics).set(im.u32(body-7)) || s.physics+0x28!=p.f.world)return;
    s.pose=im.target(body);
    if(!s.pose || !im.at(im.function(s.pose),s.pose,
        "534883ec20488b4228488b503844894424404889cb4c8d4424404881c2f8000000e8........4889d84883c4205bc3"))return;
    auto transform=im.function(im.target(s.pose+33));
    if(!im.find(transform,"c5f8113bc5f8116310c5f8115320") || !im.find(transform,"c5fd114340"))return;
    if(!bindAt(im,clip,hull,"488b47#483987@0f84........488d8424........488d97@",
          small(s.points,0,8),small(s.points,8,8),small(s.planes,0,8)) ||
       s.planes!=s.points+24)return;
    auto stock=hull+17+im.u32(hull+13);
    if(!clip.contains(stock,62) || !bindAt(im,clip,stock+8,"c5fa6f4f#8b57#",
        small(s.half),small(s.variant)))return;
    const auto unit=im.function(im.target(stock+61));
    const auto table=im.find(unit,"0fb605........c4e3c922f501|488d2d........84c00f84........89fab8cdcccccc480fafd048c1ea228d049229c7");
    if(!table || !im.find(unit,"488d0440488d44c5004c8b4808488b084d89c84929c84981f800040000") ||
       !im.find(unit,"c5d85ee6"))return;
    s.variants=table+7+im.u32(table+3);
    if(!im.bss.contains(s.variants,5*24) || (s.variants&7))return;
    p.rock=s;
}
// Mod Loader 4's draw_item event redirects the shared entry to a nearby
// jump, followed at +0x20 by the original 0x71-byte function (kit.cpp).
// Validate both the loader destination and copied body. The excavator call
// must still target the game entry so that every subscribed mod runs.
inline bool loaderDrawItem(const discovery::Image& im,uint32_t entry,
                           discovery::CodeOwner ownedByLoader,discovery::CodeReader readCode){
    constexpr size_t copyOffset=0x20,bodySize=0x71;
    if(!ownedByLoader || !readCode || !im.text.contains(entry,bodySize) ||
       im.u8(entry)!=0xe9 || im.u8(entry+bodySize-1)!=0xc3)return false;
    const uintptr_t address=im.base+entry+5+im.read<int32_t>(entry+1);
    uint8_t stub[copyOffset+bodySize]{};
    if(!readCode(address,stub,sizeof stub) || !discovery::Pattern("ff2500000000").matches(stub))return false;
    uintptr_t handler=0;
    memcpy(&handler,stub+6,sizeof handler);
    const auto* body=stub+copyOffset;
    return handler && ownedByLoader(handler) &&
        discovery::Pattern("4183f801744a4183f802741cc7828000000000000000c5f857c0c5fa118284000000c3").matches(body) &&
        memcmp(body+5,im.bytes+entry+5,bodySize-5)==0;
}
inline Profile probe(const discovery::Image& im,uint32_t depth,uint32_t weight,uint32_t update,
                     discovery::CodeOwner ownedByLoader=nullptr,discovery::CodeReader readCode=nullptr){
    using namespace discovery;
    Profile p{};
    auto& e=p.f;
    const auto pose=im.function(update),screen=im.function(depth),metrics=im.function(weight);
    p.table=primary(im,pose.begin);
    auto drive=im.function(member(im,p.table,"488b93........4885d27408c5fa1082........89442428c5e258d8"));
    if(!p.table || !drive || !pose ||
       !bindAt(im,pose,update,"c4c17d1185@4180bd........000f84",Field(e.tip,0,8)) ||
       !capture(im,pose,"c4c17e7f85@c5fe6f8424........c4c17e7f85@c5fe6f8424........c4c17e7f85@c4c17a1085@",
             Field(e.basis,0,16),Field(e.basis,32),Field(e.basis,64),Field(e.basis,20)) ||
       !capture(im,drive,"488b93@4885d27408c5fa1082@89442428c5e258d8",ptrField(p.tool),p.kg) ||
       !capture(im,pose,"4d8ba5@c5fd5ac0c5f859c0c5fa16d0",ptrField(p.tool)))return {};
    // Verify an independent payload reader and the coordinate frame.
    auto reader=relativeCall(im,weight);
    // The diagnostic record can move independently of the machine. Cross-
    // check its member spacing while resolving the real pose and tip.
    uint32_t record=0;
    if(!weight || !scene(record).set(im.u32(weight-4)))return {};
    if(!bindAt(im,im.text,reader,"c5f857c0488b81@4885c07408c5fa1080@c3",ptrField(p.tool),p.kg) ||
       !capture(im,metrics,"c5f91085@488d98@",ptrField(e.tip),scene(record,0xe0)) ||
       !capture(im,metrics,"c5fa1085@488b442478c5782fc0c57811c1488d98@",Field(e.basis,36),scene(record,0xc0)) ||
       !capture(im,metrics,"c5fa108d@488b442478c57811c0c5782fc1488d98@",Field(e.basis,4),scene(record,0x380)))return {};
    p.rot=rotator::probe(im,drive,pose,p.tool);
    rotator::gradeProbe(im,drive,screen,p.rot);
    auto force=im.find(metrics,"c5fa1035........c5ca5985|........488b442478488d98........4889d9");
    auto store=im.find(pose,"c4c17a1044243cc4c17a1185|........4d8bb5........498b86");
    if(force && store && im.u32(force+12)==record+0x40 && im.u32(store)==im.u32(force)){
        auto factor=force-4+im.u32(force-8);
        if(im.rodata.contains(factor,4) && im.read<float>(factor)==.001f)Field(p.cutForce).set(im.u32(force));
    }
    p.toolSpec=capture(im,drive,"488b93@c5fa1183........4180fd020f944424..4531f64885d2740f488b82@440fb6b0@",
                ptrField(p.tool),ptrField(e.spec),Field(e.hammer,0,1)) &&
        capture(im,drive,"488b93@0fb68b........4885d20f84........488b92@440fb6a2@",
                ptrField(p.tool),ptrField(e.spec),Field(e.claw,0,1)) && e.claw!=e.hammer &&
        capture(im,pose,"498b8424@c4e2791880@c4c24198c2c5fc5ac0c5fd58c1c4c17d1185@",
                ptrField(e.spec),Field(e.width,12),ptrField(e.tip));
    auto draw=im.function(member(im,p.table,"6644896b7a4c8b86........"));
    uint32_t items=0;
    if(draw && capture(im,draw,"488bb9@488d9c24........48895424..4889ce4883e3e04885ff",ptrField(e.mesh)) &&
       capture(im,draw,"488b86@483986@",ptrField(items),ptrField(items,8)) &&
       capture(im,draw,"6644896b7a4c8b86@",ptrField(items))){
        auto a=im.find(draw,"4889da4889f1c5f877|e8........488b4424..488b68084c8b40104c39c5");
        auto b=relativeCall(im,a);
        p.itemRedirected=b && im.u8(b)==0xe9;
        if(im.at(im.text,b,"4183f801744a4183f802741cc7828000000000000000") ||
           (p.itemRedirected && loaderDrawItem(im,b,ownedByLoader,readCode))){
            p.itemCall=a;p.finishItem=b;
        }
    }
    if(!screen || !literal(im,depth,"DEPTH") ||
       !capture(im,screen,"c4417b1085@c57a1025........4889d9c4e27918c0c4c1785985@c4c221b885@c4c221b885@",
                Field(e.tip,8),Field(e.basis,16),e.basis,Field(e.basis,32)))return p;
    uint32_t h=relativeCall(im,depth-5);
    auto terrain=im.find(screen,"c4e37d19d201c5eb5ad2c5f877|e8........c4410b5ac6");
    if(bindAt(im,im.text,h,"c5fa1081@c5ea5ed0c5f25ec8c4e3690ad209",scene(e.step,0,4)) &&
       relativeCall(im,terrain)==h)p.ground=h;
    auto at=im.find(screen,"4889f24889d9|e8........4885c04989c50f94c04084e8");
    auto lookup=relativeCall(im,at);
    if(!im.at(im.text,lookup,"488b89........e9........"))return p;
    const auto reach=im.find(screen,"488d0d........e8........4889c6e8........4889742420c5e057db4889c14889c3");
    if(!literal(im,reach,"REACH"))return p;
    p.text[0]=im.find({depth,reach},"c5f8138424........|e8........c4c13a5ae8");
    p.text[1]=im.find({depth,reach},"c5f8138424........|e8........c57a102d");
    p.text[2]=im.find({reach,screen.end},"c5f8138424........|e8........b901000000");
    p.text[3]=im.find({reach,screen.end},"c5f8138424........|e8........c4c17a1095........");
    if(!(depth<p.text[0] && p.text[0]<p.text[1] && p.text[1]<reach &&
         reach<p.text[2] && p.text[2]<p.text[3]))return p;
    if(im.u32(p.text[1]-4)!=im.u32(p.text[0]-4)+8 ||
       im.u32(p.text[3]-4)!=im.u32(p.text[2]-4)+8)return p;
    auto text=im.target(p.text[0]);
    for(auto site:p.text)if(!text || im.target(site)!=text)return p;
    auto measure=im.target(im.find(screen,"48c744242800000000|e8........c4e1f96ed8c57a102d........4989c4"));
    auto line=im.target(im.find(screen,"48898424........|e8........48b80000fc4300000244"));
    if(!im.at(im.text,text,"4881ec880000000f117424600f117c2470") ||
       !im.at(im.text,measure,"41554154555756534881ecd80000000f11742440") ||
       !im.at(im.text,line,"4883ec384181f9ffffff007645f3410f104004"))return p;
    // Only the stock excavator diagram's own (0,100)-(504,520) clip.
    auto clip=im.find({p.text[1],reach},"48b80000fc4300000244488d9424........4889f941b90100000048898424........4c8d8424........48b8000000000000c84248898424........e8");
    if(clip && im.at(screen,clip+61,"e8........c4e27918") &&
       im.at(im.text,im.target(clip+61),"534883ec40f30f7e0af3410f105804f3410f101066490f7ecb4989ca4584c9")){
        p.clipCall=clip+61;p.clip=im.target(p.clipCall);
    }
    p.measure=measure;p.line=line;p.source=at;p.lookup=lookup;p.drawText=text;
    return p;
}
}
