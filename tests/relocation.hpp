#pragma once
// Deliberately alter only a local memory image of the regression fixtures.
// These are the confirmed baseline builds. The release has no baseline offsets.
#include <algorithm>
namespace relocation {
using namespace bucket;
using namespace bucket::discovery;
inline void test(const Image& im,const Profile& p,std::vector<uint8_t>& data){
    const auto original=data;
    auto restore=[&]{memcpy(data.data(),original.data(),original.size());};
    auto change=[&](uint32_t pos,uint32_t old,uint32_t next){
        assert(pos && im.u32(pos)==old && pos+4<=data.size());
        memcpy(data.data()+pos,&next,4);
    };
    auto operands=[&](Span f,uint32_t old,uint32_t next){
        int matches=0;
        for(auto i=f.begin;f.contains(i,4);++i)if(im.u32(i)==old){
            change(i,old,next);++matches;i+=3;
        }
        assert(matches);
    };
    auto swap=[&](uint32_t a,uint32_t b,unsigned n){
        assert(a+n<=data.size() && b+n<=data.size() && (a+n<=b || b+n<=a));
        std::swap_ranges(data.data()+a,data.data()+a+n,data.data()+b);
    };
    assert(p.stock.count>=4 && p.stock.classSource);
    auto catalog=im.find(im.text,"488d15........4889c148894424..e8........4885ff74..");
    auto items=im.find(im.text,"488d1d........b8........488db3........eb..0f1f004883c3204839f3");
    assert(catalog && items);
    for(auto site:{catalog,items}){
        data[site]^=1;
        auto fallback=discover(im);
        assert(fallback.instruments && fallback.dozer.table && fallback.hauler.automatic() && fallback.excavator.screen());
        restore();
    }
    data[items+3]^=1;
    auto bad=discover(im);
    assert(!bad.instruments && !bad.dozer.table && !bad.hauler.table && !bad.excavator.screen() && !bad.autoLevel);
    restore();
    auto record=[&](const char* key){
        for(auto a=p.stock.first;a<p.stock.first+p.stock.count*32;a+=32)
            if(im.stringAt(im.rodata,im.ptr(a),key))return a;
        return 0u;
    };
    auto dozerId=record("dozer"),loaderId=record("large_loader");
    assert(dozerId && loaderId);
    swap(dozerId,loaderId,32);
    auto sorted=discover(im);
    assert(sorted.instruments && sorted.autoLevel && sorted.dozer.engine && sorted.hauler.automatic());
    restore();
    data[dozerId+24]=1;
    auto notStock=discover(im);
    assert(!notStock.dozer.table && notStock.instruments && notStock.hauler.automatic() && notStock.excavator.screen());
    restore();
    puts("PASS. Both catalog references, shifted stock rows, mismatched bases and independent machine shutdown.");
    const auto k=p.keys;
    constexpr uint32_t row=104;
    auto at=[&](uint32_t i){assert(i<k.count);return k.first+i*row;};
    swap(at(p.bedRow),at(67),row);swap(at(p.curlRow),at(8),row);
    swap(at(35),at(37),row);swap(at(39),at(16),row);
    memcpy(data.data()+at(0)-row,data.data()+at(12),row);
    auto keys=discover(im);
    assert(keys.keys.count==k.count+1 && keys.bedRow==68 && keys.curlRow==9);
    assert(keys.controls && keys.excavator.switchRow && keys.hauler.automatic());
    memcpy(data.data()+at(12),data.data()+at(67),row);
    auto ambiguous=discover(im);
    assert(!ambiguous.hauler.automatic() && ambiguous.hauler.table && ambiguous.excavator.switchRow);
    restore();
    puts("PASS. Moved control rows, changed stock count, ambiguous hauler binding rejected.");

    const auto truck=p.hauler;
    const auto h=truck.f;
    auto loose=im.function(im.find(im.text,"4189d24c8b88@89d241c1e204c5f910d0488b80@c5fb101d"));
    auto mass=im.function(im.find(im.text,"c5d857e44531c9c5fb102d........4531db48c1ef04"));
    assert(loose && mass && h.counts && h.grainM3>.00124 && h.grainM3<.00126);
    operands(loose,h.counts,0x26200);operands(loose,h.counts+8,0x26208);
    auto disagreement=discover(im).hauler;
    assert(!disagreement.volume && disagreement.automatic() && disagreement.loads);
    operands(mass,h.counts,0x26200);operands(mass,h.counts+8,0x26208);
    auto changedBins=discover(im).hauler;
    assert(changedBins.volume && changedBins.f.counts==0x26200);
    restore();
    puts("PASS. Moved per-bed grain counters. A conflicting position disables volume alone.");
    auto motor=im.function(truck.hoist);
    auto drive=im.function(im.ptr(truck.table+0x18));
    auto step=im.function(im.ptr(truck.table+0x20));
    auto setter=im.ptr(truck.table+0x1e8);
    operands(motor,h.joints,0x1820);
    auto conflict=discover(im);
    assert(!conflict.hauler.automatic() && conflict.hauler.table==truck.table && conflict.hauler.volume);
    operands(step,h.joints,0x1820);
    operands(step,h.tip,0x1398);
    operands(step,h.speed,0x6b0);
    operands(drive,h.kg,0x1d80);
    change(setter+9,h.kg,0x1d80);change(setter+17,h.kg+4,0x1d84);
    auto moved=discover(im).hauler;
    assert(moved.automatic() && moved.loads && moved.volume && moved.f.kg==0x1d80 &&
           moved.f.joints==0x1820 && moved.f.tip==0x1398 && moved.f.speed==0x6b0);
    restore();
    puts("PASS. Moved hauler payload, speed, bed angle and joint. Conflicting joint stops Auto Dump alone.");

    const auto ex=p.excavator;
    auto exDrive=im.function(im.ptr(ex.table+0x18));
    auto exStep=im.function(im.ptr(ex.table+0x20));
    auto rotUpdate=im.target(im.find(exStep,"4180bd........000f84........498b8d........83f6014889da440fb6c6c5f877|e8........498b85"));
    assert(rotUpdate && ex.rot.verified());
    auto measure=im.function(rotUpdate);
    auto spin=im.function(ex.rot.motor);
    auto grade=im.function(ex.rot.gradeQuery);
    operands(grade,ex.rot.grade,0x690);
    assert(!discover(im).excavator.rot.autoGrade());
    operands(exDrive,ex.rot.grade,0x690);operands(im.function(ex.text[0]),ex.rot.grade,0x690);
    operands(grade,ex.rot.fitted,0x10ed);
    operands(grade,ex.rot.unit,0x10f0);
    for(auto f:{exDrive,exStep}){
        operands(f,ex.rot.fitted,0x10ed);
        operands(f,ex.rot.unit,0x10f0);
    }
    for(auto f:{spin,measure}){
        operands(f,ex.rot.angles,0x320);operands(f,ex.rot.angles+4,0x324);
        operands(f,ex.rot.links,0x340);
    }
    operands(measure,ex.rot.angles+8,0x328);
    auto relocated=discover(im).excavator;
    assert(relocated.rot.autoGrade() && relocated.rot.grade==0x690);
    assert(relocated.rot.verified() && relocated.rot.angles==0x320 && relocated.rot.links==0x340 &&
           relocated.rot.fitted==0x10ed && relocated.rot.unit==0x10f0);
    restore();
    puts("PASS. Moved tiltrotator attachment, hinge angles, and joint data.");
    auto getter=im.find(im.text,"c5f857c0488b81|201a00004885c07408c5fa108000120000c3");
    auto weight=im.find(exDrive,"488b93........4885d27408c5fa1082|........89442428c5e258d8");
    operands(exDrive,ex.tool,0x1b28);operands(exStep,ex.tool,0x1b28);
    change(getter,ex.tool,0x1b28);
    change(getter+13,ex.kg,0x14a0);change(weight,ex.kg,0x14a0);
    auto force=im.find(im.text,"c5fa1035........c5ca5985|c4190000488b442478488d98b0e200004889d9");
    change(force,ex.cutForce,0x1b44);operands(exStep,ex.cutForce,0x1b44);
    auto metrics=im.function(force);
    for(auto displacement:{0xe270u,0xe2b0u,0xe350u,0xe330u,0xe5f0u})
        operands(metrics,displacement,displacement+0x1000u);
    for(auto call:ex.text)change(call-4,im.u32(call-4),im.u32(call-4)+0x20u);
    auto movedEx=discover(im).excavator;
    assert(movedEx.tool==0x1b28 && movedEx.kg==0x14a0 && movedEx.cutForce==0x1b44 &&
           movedEx.toolTips && movedEx.heldRocks && movedEx.marker() && movedEx.screen());
    restore();
    puts("PASS. Moved excavator attachment, payload and cutting force. Screen, attachment tips and claw mass available.");

    const auto d=p.dozer;
    auto header=im.find(im.text,"4c8b48|084989d84889c6488b8c24........488d15........e8........488b7e104885ff74..4c8b6608");
    assert(header && p.stock.classSource==8 && d.mesh);
    auto common=im.function(header);
    auto label=im.find(common,"4c8b4e|08894c24304189f889542428488b8c24........488d15........896c24484489642440");
    assert(label && im.u8(header+30)==16 && im.u8(header+39)==8);
    data[header]=24;data[header+30]=32;data[header+39]=24;
    assert(!discover(im).dozer.table);
    data[label]=24;
    auto movedClass=discover(im);
    assert(movedClass.dozer.table && movedClass.stock.classSource==24);
    restore();
    puts("PASS. Moved machine class source. Conflicting instance and class layouts rejected.");
    auto pose=im.function(im.ptr(d.table+32));
    operands(pose,d.f.centre,0x1420);operands(pose,d.f.rotation,0x1440);
    change(im.ptr(d.table+0x2a8)+12,d.f.engine,0x1720);
    auto blade=discover(im).dozer;
    assert(blade.engine && blade.grade && blade.motion && blade.effort &&
           blade.f.centre==0x1420 && blade.f.rotation==0x1440 && blade.f.engine==0x1720);
    restore();
    puts("PASS. Moved dozer blade centre, rotation and engine.");
    for(auto table:{truck.table,ex.table,d.table,p.wheelLoader})swap(table+24,table+32,8);
    swap(truck.table+0x1e8,truck.table+0x210,8);
    swap(p.toolInterface+40,p.toolInterface+48,8);
    auto reordered=discover(im);
    assert(reordered.hauler.automatic() && reordered.hauler.volume && reordered.dozer.engine &&
           reordered.dozer.motion && reordered.excavator.marker() && reordered.excavator.screen() &&
           reordered.autoLevel && reordered.instruments && reordered.toolInterface==p.toolInterface);
    restore();
    puts("PASS. Reordered vehicle methods on all four machines.");
}
}
