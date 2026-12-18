#pragma once
// Offline checks only. Nothing here is linked into DirtTownGauges.dll.
#include "discovery.hpp"
#include "dozer_probe.hpp"
#include <assert.h>
#include <stdio.h>
#include <chrono>
#include <vector>
#include "../tests/relocation.hpp"

namespace checks {
using namespace bucket;
using namespace bucket::discovery;
inline void patterns(){
    uint8_t data[4096]={};
    Image im{};
    assert(!im.init(data,0,1) && !im.init(data,sizeof data,1));
    im.bytes=data;im.size=sizeof data;im.text={8,40};
    uint8_t code[]={1,2,3,4,5,6,7,8};
    memcpy(data+32,code,8);
    assert(im.find(im.text,"01020304|....0708")==36);
    assert(!im.find(im.text,"010203040506070809"));
    assert(!im.find({8,39},"0102030405060708"));
    assert(!im.find(im.text,"01zz") && !im.find(im.text,"01a"));
    memcpy(data+8,code,8);
    data[12]=50;
    assert(!im.find(im.text,"01020304|....0708"));
    assert(im.find(im.text,"0102030405060708")==32);
    assert(im.u32(4094)==0 && !im.target(38));
    puts("PASS. Wildcards, ambiguous signatures and scan boundaries.");
}
// Test data used only when running without an executable.
inline Profile fixture(){
    Profile p{};
    p.wheelLoader=0x100;p.toolInterface=0x200;p.kind=0x44;
    p.attachment=0x1040;p.orientation=0x1340;p.couplerPose=0x11a0;p.payloadKg=0x1048;
    p.specification=0x11b0;p.hydraulics=0x1520;p.armVelocity=0x1360;
    p.tiltAngle=0x1358;p.armAngle=0x1354;p.floatMode=0xccc;p.hold=0x5bc;
    p.hingeJoint=0x10;p.sphericalJoint=0x18;p.couplingSteps=0x10d8;
    p.sphericalTarget=0x4c;p.hingeTarget=0x74;
    p.lowLimit=0x854;p.highLimit=0x858;p.tiltRate=0x874;
    return p;
}
// Reproduce the loader's optional draw_item event in a private image.
// Leave the loader file override active, as on a modded installation.
inline void drawItemEvent(Image& im,std::vector<uint8_t>& data,const excavator::Profile& ex,CodeOwner owner){
    assert(!ex.itemRedirected && ex.marker() && ex.switchRow);
    const auto entry=ex.finishItem;
    assert(im.text.contains(entry,0x71) && im.target(ex.itemCall)==entry);
    auto* gameEntry=data.data()+entry;
    static uint8_t stub[0x20+0x71]={0xff,0x25};
    static uintptr_t address;
    const uint64_t handler=0x180015510ULL;
    memcpy(stub+6,&handler,8);
    memcpy(stub+0x20,gameEntry,0x71);
    auto readStub=[](uintptr_t where,void* to,size_t n){
        if(where!=address || n!=sizeof stub)return false;
        memcpy(to,stub,n);
        return true;
    };
    auto redirect=[&](uintptr_t to){
        address=to;
        const auto rel=int32_t(int64_t(to)-int64_t(im.base+entry+5));
        gameEntry[0]=0xe9;
        memcpy(gameEntry+1,&rel,4);
    };
    redirect(im.base+im.size+0x10300);
    const auto missing=discover(im,owner);
    assert(missing.excavator.switchRow && missing.excavator.screen() &&
           missing.excavator.itemRedirected && !missing.excavator.marker());
    for(uintptr_t dest:{address,uintptr_t(im.base-0x10000+0x300)}){
        redirect(dest);
        const auto result=discover(im,owner,readStub);
        const auto& dig=result.excavator;
        assert(result.loaderReader && result.sharedMesh && result.controls && result.playerMode);
        assert(dig.marker() && dig.screen() && dig.switchRow && dig.itemRedirected);
        assert(dig.itemCall==ex.itemCall && dig.finishItem==entry && dig.ground==ex.ground);
        assert(im.target(dig.itemCall)==entry && gameEntry[0]==0xe9);
    }
    // Bad opcode, indirect jump, foreign handler, altered saved entry,
    // changed body or unreadable address must never enable a draw hook.
    for(unsigned at:{0u,2u,6u,0x20u,0x20u+0x55u}){
        stub[at]^=1;
        const auto bad=discover(im,owner,readStub);
        assert(!bad.excavator.marker() && bad.excavator.screen() && bad.excavator.switchRow &&
               bad.instruments && bad.controls && bad.loaderReader);
        stub[at]^=1;
    }
    for(unsigned at:{1u,5u,0x6fu,0x70u}){
        gameEntry[at]^=1;
        assert(!excavator::loaderDrawItem(im,entry,owner,readStub));
        gameEntry[at]^=1;
    }
    assert(!excavator::loaderDrawItem(im,entry,nullptr,readStub));
    memcpy(gameEntry,stub+0x20,5);
    assert(!memcmp(gameEntry,stub+0x20,0x71));
    puts("PASS. Depth Perception with Mod Loader draw_item and file overrides. Unverified redirects rejected.");
}
inline bool probe(const char* path,bool reportOnly=false){
    // build.py maps the sections at their virtual addresses in a private
    // temporary file. Never launch the game or change its files.
    FILE* file=fopen(path,"rb");
    if(!file)return false;
    fseek(file,0,SEEK_END);
    auto length=ftell(file);
    if(length<4096 || length>0x40000000){fclose(file);return false;}
    std::vector<uint8_t> data(static_cast<size_t>(length));
    rewind(file);
    auto count=fread(data.data(),1,data.size(),file);
    fclose(file);
    if(count!=data.size())return false;
    uint32_t pe=0;
    memcpy(&pe,data.data()+60,4);
    if(pe>data.size()-264)return false;
    uint64_t base=0;
    memcpy(&base,data.data()+pe+48,8);
    Image im{};
    auto t=std::chrono::steady_clock::now();
    if(!im.init(data.data(),data.size(),base))return false;
    Profile p=discover(im);
    auto ex=p.excavator;
    auto truck=p.hauler;
    if(reportOnly){
        auto d=p.dozer;
        printf("Built-in catalog %u items. Class field %x. Native control rows %u.\n",p.stock.count,p.stock.classSource,p.keys.count);
        for(unsigned i=0;i<equipmentCount;++i)printf("  %-14s %s\n",itemKeys[i],p.stock.has(Equipment(i))?"verified":"unavailable");
        auto row=[](const char* name,bool ok){printf("%-40s %s\n",name,ok?"verified":"unavailable");return ok;};
        bool ok=true;
        ok&=row("Wheel loader cab, payload, tool labels",p.instruments && p.payloadKg && p.toolInterface);
        ok&=row("Auto Level, Angle Hold",p.autoLevel && p.curlRow!=UINT32_MAX && p.keys.loader);
        ok&=row("Excavator screen and payload",ex.screen());
        ok&=row("Depth Perception, terrain, grains",ex.marker() && ex.grains && ex.switchRow && ex.cutForce);
        ok&=row("Tiltrotator reset, lock and switches",ex.rot.verified() && p.playerMode && ex.switchRow);
        ok&=row("Grade Hold, enlarged header, site clock",ex.rot.autoGrade() && ex.clip && ex.clipCall && p.siteTick);
        ok&=row("Tool geometry, claw and held rocks",ex.toolSpec && ex.toolTips && ex.heldRocks);
        ok&=row("Dozer blade load and grade screen",d.table && d.mesh && d.grade && d.grains && d.materials);
        ok&=row("Dozer engine, drive effort, track slip",d.engine && d.effort && d.motion);
        ok&=row("Hauler dials and monitors",truck.table && truck.loads && truck.volume && truck.f.box);
        ok&=row("Auto Dump, rate controls and bed axis",truck.automatic() && p.bedRow!=UINT32_MAX);
        ok&=row("Controls, Switches and F1",p.controls && p.f1Site);
        ok&=row("Cab mesh and active player",p.sharedMesh && p.playerMode);
        ok&=row("Excavator travel and HID channels",p.keys.travel && p.keys.steer && p.keys.excavatorMask && p.keys.modContext && p.keys.modOutput);
        ok&=row("Format 2 model and distance readers",p.scriptParseSite && p.scriptCoarseSite && p.scriptParse);
        ok&=row("R 9350 native cab, grade and ram response",p.native.gate && p.native.parse && p.native.step);
        ok&=row("Format 2 cab, bodies and hydraulic data",p.scriptParts && p.scriptBodies && p.scriptRams && p.scriptFlow);
        puts("Static checks only. Mesh fitting, hook installation and driving require the running game.");
        return ok;
    }
    printf("Hauler. Table %x, call %x, loads %d, volume %d.\n",truck.table,truck.call,truck.loads,truck.volume);fflush(stdout);
    assert(truck.table && truck.call && truck.loads && truck.volume && im.target(truck.call)==truck.draw);
    assert(truck.automatic() && im.target(truck.hoistCall)==truck.hoist &&
           im.target(truck.postCall)==truck.post && truck.wake==p.activateBody);
    printf("Auto Dump. Hoist %x, post %x, wake %x, hauler switches verified.\n",truck.hoist,truck.post,truck.wake);
    printf("Excavator. Table %x, tool %x, kg %x, text %x, measure %x, marker %x, ground %x, switch %d.\n",
        ex.table,ex.tool,ex.kg,ex.drawText,ex.measure,ex.itemCall,ex.ground,ex.switchRow);
    assert(ex.screen() && ex.marker() && ex.switchRow && ex.tool==0x1a20 && ex.kg==0x1200);
    assert(ex.grains && ex.grains==p.dozer.grains);
    assert(ex.cutForce==0x19c4 && ex.toolSpec);
    printf("Excavator tips %d, caught rock mass %d.\n",ex.toolTips,ex.heldRocks);
    assert(ex.toolTips && ex.heldRocks);
    assert(p.native.gate && p.native.step && p.native.parse && p.native.area && p.native.sample);
    puts("PASS. Native cab gate, diagram and grade calls, machine plan and joint response reader.");
    assert(p.keys.travel && p.keys.steer && p.keys.excavatorMask && p.keys.modOutput && p.keys.modContext);
    assert(p.scriptParts && p.scriptDraw[0] && p.scriptDraw[1] && p.scriptRams && p.scriptBodies && p.scriptFlow);
    assert(p.scriptParseSite && p.scriptCoarseSite && p.scriptParse &&
           im.target(p.scriptParseSite)==p.scriptParse && im.target(p.scriptCoarseSite)==p.readCoarse);
    puts("PASS. Separate format 2 packed mesh decoder, size cap, primitive limits and distance reader.");
    puts("PASS. Scripted cab renderers, ram channels, bodies, pump, native travel and scripted HID controls.");
    const auto& pg=ex.page;
    assert(pg.rect && pg.ram && pg.pump && pg.flow && pg.remote && pg.profile &&
           pg.poses && pg.cell && pg.origin && pg.size && pg.step==ex.f.step && pg.soil);
    assert(pg.contacts && pg.fields && pg.body && pg.shellWidth && pg.inset && pg.boxes==ex.f.boxes);
    puts("PASS. Excavator body, native soil contacts, field types and collision positions.");
    puts("PASS. Screen page fill, roller poses, soil grid, bucket shell, five ram values and pump flow.");
    assert(ex.rock.pose && ex.rock.physics+0x28==ex.f.world && ex.rock.variants &&
           ex.rock.half==16 && ex.rock.variant==0x70 && ex.rock.planes==0x90);
    puts("PASS. Excavator stock and broken rock surfaces verified.");
    for(auto r:ex.text)assert(im.target(r)==ex.drawText);
    auto dozer=p.dozer;
    double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
    printf("Discovery %.2f ms. Cab=%d payload=%d labels=%d hydraulics=%d controls=%d F1=%d.\n",
           ms,p.instruments,p.payloadKg!=0,p.toolInterface!=0,p.autoLevel,p.controls,p.f1Site!=0);
    if(!p.instruments || !p.payloadKg || !p.toolInterface || !p.autoLevel || !p.controls || !p.f1Site)
        return false;
    if(dozer.table){
        assert(dozer.call && im.target(dozer.call)==dozer.draw && dozer.call!=p.loaderDrawCall);
        assert(dozer.grade && dozer.motion && dozer.engine && dozer.effort);
        const auto driveStep=im.function(im.ptr(dozer.table+0x18));
        const auto tracks=im.find(driveStep,"488b83|300f0000c5fa10404cc5fa5880c4000000");
        assert(tracks);data[tracks]^=1;
        auto noEffort=discover(im).dozer;
        assert(noEffort.engine && !noEffort.effort && noEffort.motion && noEffort.grade);
        data[tracks]^=1;
        auto getter=im.ptr(dozer.table+0x2a8);
        data[getter+12]^=1;
        auto noEngine=discover(im).dozer;
        assert(noEngine.table==dozer.table && !noEngine.engine && !noEngine.effort && noEngine.motion && noEngine.grade);
        data[getter+12]^=1;
        const auto step=im.function(im.ptr(dozer.table+32));
        const auto velocity=im.find(step,"c5f858c1c5f858c3c5fa1183|ac060000");
        assert(velocity);data[velocity]^=1;
        const auto noSpeed=discover(im).dozer;
        assert(noSpeed.table==dozer.table && noSpeed.grade && noSpeed.engine && !noSpeed.motion);
        data[velocity]^=1;
        // A change to the screen data must only disable alignment.
        data[dozer.call+22]^=1;
        auto fallback=discover(im).dozer;
        assert(fallback.table==dozer.table && !fallback.grade);
        data[dozer.call+22]^=1;
        data[dozer.call]=0x90;
        auto noDozer=discover(im);
        assert(!noDozer.dozer.table && noDozer.excavator.grains==ex.grains);
        data[dozer.call]=0xe8;
        assert(discover(im).dozer.table==dozer.table);
        printf("PASS. Dozer table %08x, call %08x, draw %08x. Grade frame, drive effort and engine verified. Changed call rejected.\n",dozer.table,dozer.call,dozer.draw);
    }else puts("Stock dozer checks unavailable. Dozer disabled for this image.");
    assert(p.curlRow==17);
    puts("PASS. Verified native loader.curl axis for gamepad, joystick and keyboard release checks.");
    const uint32_t sites[]={p.coarseCall,p.loaderDrawCall,p.meshReadCall,p.hydraulicCall,
        p.inputSite,p.menuSite,p.contextSite,p.defaultSite,p.initSite,p.f1Site};
    const uint32_t targets[]={p.readCoarse,p.drawParts,p.readFile,p.hydraulicUpdate,
        p.collectInputs,p.getBindings,p.getBindings,p.parseSlot,p.getRegistry,p.f1Filter};
    for(size_t i=0;i<10;i++){
        assert(sites[i] && im.target(sites[i])==targets[i]);
        for(size_t j=0;j<i;j++)assert(sites[j]!=sites[i]);
        printf("%08x -> %08x\n",sites[i],targets[i]);
    }
    // Model Mod Loader 4's file override on the private image. The address
    // stands in for an executable function owned by the loader's DLL.
    const uint8_t entry[19]={0xff,0x25,0,0,0,0,0x10,0x55,0x01,0x80,0x01,0,0,0,0x90,0x90,0x90,0x90,0x90};
    auto isLoader=[](uintptr_t dest){return dest==0x180015510ULL;};
    uint8_t stock[sizeof entry];
    assert(!p.loaderReader && im.function(p.readFile).contains(p.readFile,sizeof entry+1));
    memcpy(stock,data.data()+p.readFile,sizeof stock);
    memcpy(data.data()+p.readFile,entry,sizeof entry);
    auto redirected=discover(im,isLoader);
    assert(redirected.instruments && redirected.loaderReader && redirected.readFile==p.readFile &&
           redirected.meshReadCall==p.meshReadCall && redirected.drawParts==p.drawParts &&
           redirected.readCoarse==p.readCoarse && redirected.payloadKg==p.payloadKg &&
           redirected.autoLevel && redirected.controls && redirected.f1Site==p.f1Site);
    assert(!discover(im).instruments);
    for(uint32_t where:{p.readFile+6,p.readFile+14,p.readFile+19,p.meshReadCall+1}){
        data.at(where)^=1;
        auto rejected=discover(im,isLoader);
        assert(!rejected.instruments && !rejected.loaderReader && rejected.autoLevel && rejected.controls);
        data[where]^=1;
    }
    assert(!memcmp(data.data()+p.readFile,entry,sizeof entry));
    drawItemEvent(im,data,ex,isLoader);
    memcpy(data.data()+p.readFile,stock,sizeof stock);
    puts("PASS. Mod Loader 4 file overrides, Cab=1. Foreign and malformed readers rejected.");
    // Reject missing or redirected calls without taking unrelated features down.
    auto changed=[&](uint32_t where){
        auto saved=data.at(where);
        data[where]^=1;
        auto r=discover(im);
        data[where]=saved;
        return r;
    };
    auto noCab=changed(truck.call);
    assert(!noCab.hauler.table && noCab.excavator.screen() && noCab.dozer.table==dozer.table);
    auto noTruckMass=changed(im.ptr(truck.table+0x1e8)+9);
    assert(!noTruckMass.hauler.table && noTruckMass.instruments);
    auto loads=im.find(im.text,"488b8e60020000488b8668020000c5e157db4829c8");
    assert(loads);
    auto noLoads=changed(loads+3).hauler;
    assert(noLoads.table==truck.table && !noLoads.loads && noLoads.volume);
    auto bins=im.find(im.text,"8b6f28c5c857f685ed0f88........4869ed400300004803ab00600100");
    assert(bins);
    auto noBed=changed(bins+21).hauler;
    assert(noBed.table==truck.table && noBed.loads && !noBed.volume);
    for(auto address:{truck.hoistCall,truck.hoist,truck.postCall,truck.post,truck.wake}){
        auto passive=changed(address);
        assert(!passive.hauler.automatic() && passive.hauler.table==truck.table && passive.instruments);
    }
    puts("PASS. Changed hoist or wake call leaves the dashboard intact and Auto Dump unavailable.");
    puts("PASS. Hauler call, payload setter, wheel loads and bed record checked independently.");
    auto force=im.find(im.text,"c5fa1035........c5ca5985|c4190000488b442478488d98b0e200004889d9");
    auto write=im.find(im.text,"c4c17a1044243cc4c17a1185|c41900004d8bb5181a0000");
    assert(force && write);
    for(auto where:{force,write,force-7}){
        auto missing=changed(where);
        assert(!missing.excavator.cutForce && missing.excavator.marker() && missing.excavator.screen());
    }
    auto width=im.find(im.text,"c5fa109300130000|488d15........4889f1e8........c5fa109304130000c5fa118300130000");
    assert(width);
    auto noSpec=changed(width+3);
    assert(!noSpec.excavator.toolSpec && noSpec.excavator.marker() && noSpec.excavator.screen());
    assert(!noSpec.excavator.toolTips && !noSpec.excavator.heldRocks);
    auto grip=im.find(im.text,"4883bef8130000000f84........4c8bbee80f0000488daf204a0000");
    auto jaw=im.find(im.text,"c5fe7f8403e0120000c5fe6f4620c5fe7f840300130000c5fe6f4640c5fe7f840320130000488b83f8130000");
    assert(grip && jaw);
    auto noGrip=changed(grip).excavator,noTips=changed(jaw).excavator;
    assert(!noGrip.heldRocks && noGrip.toolTips && noGrip.screen() && noGrip.marker());
    assert(!noTips.toolTips && noTips.heldRocks && noTips.screen() && noTips.marker());
    assert(ex.rot.verified() && ex.rot.fitted && ex.rot.unit && ex.rot.angles && ex.rot.links &&
           ex.rot.tiltRate && ex.rot.turnRate && ex.rot.mask && im.target(ex.rot.call)==ex.rot.motor);
    for(auto address:{ex.rot.call,ex.rot.call+1,ex.rot.motor,ex.rot.call+8}){
        auto partial=changed(address);
        assert(!partial.excavator.rot.verified() && partial.excavator.screen() &&
               partial.excavator.marker() && partial.hauler.automatic() && partial.instruments);
    }
    assert(ex.rot.autoGrade() && ex.clip && ex.clipCall && p.siteTick);
    auto noGrade=changed(ex.rot.gradeCall).excavator;
    auto noClip=changed(ex.clipCall).excavator;
    assert(!noGrade.rot.autoGrade() && noGrade.rot.verified() && noGrade.screen());
    assert(!noClip.clip && noClip.screen() && noClip.rot.autoGrade());
    puts("PASS. Verified tiltrotator call and fields. Inconsistent rotator data leaves the existing instruments working.");
    auto noDepth=changed(ex.text[0]+1);
    assert(!noDepth.excavator.screen() && noDepth.excavator.marker() && noDepth.instruments);
    const auto collision=im.find(im.text,"4883e8804839c80f84........391075ef837804ff75e9c5fa104850c5f82fcdc5fa58c176dac4e27d196820c4627d194028c4e27d197830");
    assert(collision);
    auto noContact=changed(collision+37).excavator;
    assert(!noContact.page.contacts && noContact.page.rect && noContact.page.ram && noContact.page.poses && noContact.marker());
    auto noPage=changed(ex.page.rect).excavator;
    assert(!noPage.page.rect && noPage.screen() && noPage.marker());
    auto noSoil=changed(ex.page.cell).excavator;
    assert(!noSoil.page.cell && noSoil.page.rect && noSoil.page.ram && noSoil.screen());
    auto noRock=changed(ex.rock.pose);
    assert(!noRock.excavator.rock.pose && noRock.excavator.marker() && noRock.excavator.heldRocks);
    auto noRing=changed(ex.itemCall);
    assert(noRing.excavator.screen() && !noRing.excavator.marker() && noRing.instruments);
    auto noTerrain=changed(ex.ground);
    assert(noTerrain.excavator.screen() && !noTerrain.excavator.marker());
    auto noDraw=changed(p.loaderDrawCall+1);
    assert(!noDraw.instruments && noDraw.autoLevel);
    auto noLevel=changed(p.hydraulicCall);
    assert(!noLevel.autoLevel && noLevel.instruments);
    assert(noLevel.controls && noLevel.excavator.marker() && noLevel.excavator.switchRow);
    auto noKeys=changed(p.inputSite);
    assert(!noKeys.controls && noKeys.autoLevel && noKeys.instruments);
    auto noPanel=changed(p.f1Site+1);
    assert(!noPanel.f1Site && noPanel.controls && noPanel.autoLevel);
    // Change a single displacement, then change both to simulate a moved field.
    auto f=im.function(p.hydraulicUpdate);
    uint32_t a=im.find(f,"488b01ff50..c5fa5883|........");
    assert(a && im.u32(a)==p.payloadKg);
    uint32_t b=im.find({a+4,f.end},"c5fa5883|........");
    assert(b && im.u32(b)==p.payloadKg);
    auto noMass=changed(a);
    assert(!noMass.payloadKg && noMass.instruments && noMass.autoLevel);
    uint32_t moved=0x2200;
    memcpy(data.data()+a,&moved,4);memcpy(data.data()+b,&moved,4);
    auto shifted=discover(im);
    assert(shifted.payloadKg==moved && shifted.instruments);
    memcpy(data.data()+a,&p.payloadKg,4);memcpy(data.data()+b,&p.payloadKg,4);
    // Duplicate the angle copy signature in a second function. The resolver
    // must reject the ambiguity even if the first match looks correct.
    auto pos=im.find(im.text,"c5fe7f83........c5fa6f83........c5fa7f83........");
    uint8_t saved[24]{};
    assert(pos && im.function(p.collectInputs).contains(p.collectInputs,sizeof saved));
    memcpy(saved,data.data()+p.collectInputs,sizeof saved);
    memcpy(data.data()+p.collectInputs,data.data()+pos,sizeof saved);
    auto duplicate=discover(im);
    assert(!duplicate.wheelLoader && !duplicate.instruments && !duplicate.autoLevel);
    memcpy(data.data()+p.collectInputs,saved,sizeof saved);
    auto mismatch=changed(pos+20);
    assert(!mismatch.instruments && !mismatch.autoLevel);
    auto missing=changed(p.wheelLoader+32);
    assert(!missing.instruments && !missing.autoLevel);
    assert(missing.sharedMesh && missing.hauler.automatic() && missing.excavator.screen() && missing.dozer.table);
    auto noLoaderCall=changed(p.loaderDrawCall);
    assert(!noLoaderCall.instruments && noLoaderCall.sharedMesh && noLoaderCall.dozer.table && noLoaderCall.hauler.table);
    relocation::test(im,p,data);
    layout=p;
    puts("PASS. Ten calls, moved payload, missing and conflicting data, independent feature shutdown.");
    return true;
}
}
