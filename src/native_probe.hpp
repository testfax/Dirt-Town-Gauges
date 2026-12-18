#pragma once
// Only enable the presentation adapter on verified screen and grade readers.
// All sites below are relative to the extracted excavator selection call.
namespace bucket::discovery {
inline void nativeScreen(const Image& im,Profile& p){
    auto& ex=p.excavator;
    if(!p.scriptParseSite || !ex.screen() || !ex.ground || !p.scriptBodies)return;
    auto fingerprint=[&](uint32_t start,unsigned n){
        if(!im.text.contains(start,n))return 0u;
        uint32_t value=2166136261u;
        for(unsigned i=0;i<n;++i)value=(value^im.u8(start+i))*16777619u;
        return value;
    };
    auto at=[&](unsigned reference){return ex.source+(reference-0x1233284u);};
    const auto screen=im.function(ex.source);
    if(screen.begin!=ex.source-0x154 || screen.end!=at(0x1235fd4))return;
    auto selector=im.target(at(0x1234a77));
    const auto paint=fingerprint(ex.source-6,0x2d56);
    const auto grade=fingerprint(selector,0x1ae);
    if(!((paint==0x822cc7be && grade==0xa268a9ed) ||
         (paint==0x98d35ebe && grade==0x8bae402d)))return;
    Profile::Native n{};
    n.gate=im.find(im.text,"4983bf88050000000f84........4c89fa4889f1|e8........4885c00f84........498bbf88050000488d15........4889f9e8");
    if(!n.gate || im.target(n.gate)!=ex.lookup)return;
    n.area=im.target(at(0x1235f8d));
    n.sample=im.target(at(0x1234ae2));
    if(!selector || n.area!=selector+0xc0 || n.sample!=selector+0x110)return;
    const unsigned points[]={0x1235249,0x1235267,0x1235287,0x1234643,0x1234951,0x12349c2,
                             0x1234ae2,0x1234bc7,0x1234c32,0x1235898};
    for(unsigned i=0;i<10;i++){
        n.site[i]=at(points[i]);n.dest[i]=im.target(n.site[i]);
        if(!n.dest[i] || (i>=3 && i<6 && n.dest[i]!=ex.ground) ||
           (i>=6 && i<9 && n.dest[i]!=n.sample))return;
    }
    auto load=im.find(im.function(p.scriptParseSite),"488b7c24504c8b8c24........4c8b442470488b5424584889f9|e8........84c00f84........488b542458");
    auto decoder=im.target(load);
    auto code=fingerprint(decoder,128);
    if(decoder && (code==0x67d69293 || code==0xbc79c1df)){
        n.parse=load;n.decoder=decoder;
    }
    auto step=im.find(im.text,"80ba00060000000f85........c5f810d64889f24889d9|e8........4c8ba3e81200004180bc240006000000");
    auto update=im.target(step);
    const auto ram=im.function(update);
    if(update && p.scriptRams && im.find(ram,"488ba910130000488bb118130000") &&
       im.find(ram,"488b83601f00004c8d3c7f") && im.find(ram,"c5fa1175140f87........c5f25de8") &&
       im.find(ram,"c5fa116d10")){
        auto force=im.find(ram,"4889fa4889d94c8944244844884c2440|e8........");
        auto impulse=im.target(force);
        if(impulse && im.find(im.function(impulse),"488b104885d274..c5fa10823c030000")){
            n.step=step;n.update=update;
        }
    }
    p.native=n;
}
}
