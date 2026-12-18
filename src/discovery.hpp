#pragma once
#include "image.hpp"
#include "profile.hpp"
#include "native_probe.hpp"

namespace bucket::discovery {
// A short index of literal three-byte prefixes lets all global patterns share
// a single pass over .text. Always verify the complete pattern, including on
// hash collisions. A second candidate invalidates the result.
struct Query {
    Pattern sig;
    Unique hits{};
    uint32_t second=0;
    uint8_t next=0;
    uint32_t expected=0;
    Pattern parent;
    const char* literal;
    constexpr Query(const char* s,uint32_t callee=0,const char* caller="",const char* name=nullptr):
        sig(s),expected(callee),parent(caller),literal(name){}
};
template<size_t N> void scan(const Image& im,Query (&q)[N]){
    static_assert(N<255);
    uint8_t heads[16384]{};
    auto hash=[](uint32_t x){return ((x&0xffffff)*2654435761u)>>18;};
    for(size_t j=0;j<N;j++){
        auto& p=q[j].sig;
        if(p.n<4 || p.mask[0]!=255 || p.mask[1]!=255 || p.mask[2]!=255)continue;
        uint32_t key;
        memcpy(&key,p.value,4);
        auto& head=heads[hash(key)];
        q[j].next=head;head=uint8_t(j+1);
    }
    for(uint32_t i=im.text.begin;i+4<=im.text.end;i++){
        uint32_t key;
        memcpy(&key,im.bytes+i,4);
        for(uint8_t j=heads[hash(key)];j;){
            auto& item=q[j-1];
            if(im.at(im.text,i,item.sig)){
                auto r=i+item.sig.mark;
                auto owner=im.function(r);
                if(owner.contains(i,item.sig.n) &&
                   (!item.literal || im.stringAt(im.rodata,r+7+im.u32(r+3),item.literal)) &&
                   (!item.expected || im.target(r)==item.expected) &&
                   (!item.parent.n || im.at(owner,owner.begin,item.parent))){
                    if(item.hits.first)item.second=item.hits.repeated?0:r;
                    item.hits.add(r);
                }
            }
            j=item.next;
        }
    }
}
inline bool hook(const Image& im,uint32_t site,uint32_t& call,uint32_t& dest,
                 const Pattern& prologue){
    uint32_t t=im.target(site);
    if(!t || !im.function(site).contains(site,5) ||
       !im.at(im.function(t),t,prologue))return false;
    call=site;dest=t;
    return true;
}
// With file overrides, Mod Loader 4 installs its reader before native plugins.
// The mesh call still points to the game entry. Keep that destination so the
// loader continues to choose between the override and the original asset.
inline void meshReader(const Image& im,uint32_t site,Profile& p,CodeOwner ownedByLoader){
    if(hook(im,site,p.meshReadCall,p.readFile,
            "4157415641554154555756534881ec........488dbc24........4989cc488d742470"))return;
    uint32_t t=im.target(site);
    if(!ownedByLoader || !t || !im.function(site).contains(site,5))return;
    auto fn=im.function(t);
    // The loader replaces 19 bytes. Verify its entry format, the intact
    // reader body immediately after it, and ownership of the destination.
    if(!im.at(fn,t,"ff2500000000................9090909090") ||
       !im.at(fn,t+19,"488dbc24800000004989cc488d7424704889d348897c2470c68424800000000048c744247800000000e8"))return;
    auto handler=im.read<uintptr_t>(t+6);
    if(!handler || !ownedByLoader(handler))return;
    p.meshReadCall=site;p.readFile=t;p.loaderReader=true;
}
inline bool field(uint32_t v,uint32_t low,uint32_t high,uint32_t align=4){
    return v>=low && v<=high && v%align==0;
}
inline bool machine(uint32_t v,uint32_t align=4){return field(v,0x400,0x3000,align);}

// Check an independent store to each field recovered from a load or copy.
// A changed displacement in only one path is insufficient evidence.
inline bool stored(const Image& im,Span f,const Pattern& op,uint32_t offset){
    for(uint32_t i=f.begin;i+op.n+4<=f.end;i++)
        if(im.at(f,i,op) && im.u32(i+op.n)==offset)return true;
    return false;
}

// Identify the wheel loader via its pose update, then validate the two
// associated virtual methods. The tool interface is optional (label only).
inline Span tables(const Image& im,Profile& p,uint32_t poseCopy){
    Span motion=im.function(poseCopy);
    if(!motion || !motion.contains(poseCopy,12))return {};
    Unique tool;
    uint32_t kind=0;
    for(uint32_t v=im.rodata.begin+16;v+112<=im.rodata.end;v+=8){
        if(im.read<uint64_t>(v-8))continue;
        int64_t adjust=im.read<int64_t>(v-16);
        if(adjust>=-0x4000 && adjust<=-0x100){
            const auto getter=member(im,v,"8079..01740a8b41..c3",true);
            if(!getter)continue;
            auto tag=im.u8(getter+2);
            auto other=member(im,v,"4889c80fb64a..84c9741580f9",true);
            if(!other || im.u8(other+6)!=tag || !field(tag,0x10,0x78,1))continue;
            // Multiple owner methods can legitimately use the same adjustment.
            for(unsigned i=v;i<v+160*8 && im.rodata.contains(i,8);i+=8){
                auto owner=im.ptr(i);
                if(!im.text.contains(owner))break;
                if(im.at(im.text,owner,"488d81........c3") && im.read<int32_t>(owner+3)==adjust){
                    tool.add(v);kind=tag;break;
                }
            }
        }
    }
    p.wheelLoader=primary(im,motion.begin);p.toolInterface=tool.get();p.kind=p.toolInterface?kind:0;
    if(!p.wheelLoader)return {};
    auto step=im.function(member(im,p.wheelLoader,"488b93........4c8da0........488b83........c5..10"));
    if(!step || !member(im,p.wheelLoader,"4154555756534883ec..4889ce4889d54883b9",true))return {};
    // Copy from the empty coupler into the displayed attachment pose.
    p.couplerPose=im.u32(poseCopy);
    p.orientation=im.u32(poseCopy+8);
    uint32_t mount=im.find(motion,"c4e26998c1c5f81183|........4885c90f84");
    uint32_t attached=im.find(motion,"c4e37904d024488b8b|........c5e059ddc4e37904e13f");
    p.attachment=im.u32(attached);
    if(!machine(p.orientation,16) || !machine(p.attachment,8) ||
       !stored(im,motion,"c5f81183",p.orientation) ||
       !machine(p.couplerPose,16) || im.u32(mount)!=p.couplerPose ||
       p.attachment+8>p.couplerPose || p.couplerPose+16>p.orientation)return {};
    return step;
}
inline bool drawLayout(const Image& im,const Profile& p,uint32_t drawEntry){
    if(!drawEntry || !p.readFile || !p.readCoarse || !p.mallocIAT || !p.freeIAT)return false;
    auto draw=im.function(drawEntry),lod=im.function(p.readCoarse);
    // Fixed draw-record stride and range index, live part and range sizes.
    return im.find(draw,"6644897b7a") && im.find(draw,"4881c620010000c5fe7f86e0feffff") &&
           im.find(draw,"4883c650") && im.find(draw,"4d6bc72c") && im.find(lod,"44494743");
}
inline bool bodies(const Image& im,Span step,Profile& p){
    // The two native wake calls must be adjacent, target the same function,
    // and immediately precede hydraulics. Some builds spill two XMM registers.
    uint32_t site=p.hydraulicCall;
    if(!step.contains(site,5))return false;
    Span before{site>step.begin+180?site-180:step.begin,site};
    uint32_t rear=im.find(before,"8b93|........41b8010000004889..e8........c5fa10");
    if(!rear || rear<before.begin+7)return false;
    uint32_t front=im.find({before.begin,rear-2},"8b93|........41b8010000004889");
    if(!front || (rear-front!=20 && rear-front!=32))return false;
    uint32_t a=im.target(rear-7),b=im.target(rear+13);
    if(!a || a!=b || !im.at(im.function(a),a,"56534883ec28488b4128488b58384881c3"))return false;
    p.frontBody=im.u32(front);p.rearBody=im.u32(rear);p.activateBody=a;
    return machine(p.frontBody) && p.rearBody==p.frontBody+4;
}
inline bool actuators(const Image& im,Span f,Profile& p){
    auto joints=im.find(f,"49837d|..000f84........");
    if(!joints || joints<f.begin+14)return false;
    auto spherical=im.find({joints-14,joints},"49837d|..00");
    p.hingeJoint=im.u8(joints);p.sphericalJoint=im.u8(spherical);
    auto ram=im.find(f,"488b83|........488b8b........c5fa1058..488b014c8d8424");
    if(!ram || im.u32(ram)!=p.hydraulics || im.u32(ram+7)!=p.attachment)return false;
    p.sphericalTarget=im.u8(ram+15);
    // Older builds keep coupling on the ram (r13). Newer ones load it
    // directly from the machine (rbx). Never mix operands from both paths.
    auto here=im.find(f,"8b93|........85d20f8e........c5fa1083");
    auto nested=im.find(f,"418b55|..85d20f8e........c4c13a59");
    auto shortTarget=im.find(f,"c5fa5c40|..c5fa5ec1c5f82ff8");
    auto longTarget=im.find(f,"c4c17a5c85|........c5fa103d");
    if(here && shortTarget && !nested && !longTarget){
        p.couplingSteps=im.u32(here);p.hingeTarget=im.u8(shortTarget);
        auto second=im.find(f,"8b83|........85c00f8e........c4c13a");
        if(!second || im.u32(second)!=p.couplingSteps || !machine(p.couplingSteps))return false;
    }else if(nested && longTarget && !here && !shortTarget){
        p.couplingOnRam=true;p.couplingSteps=im.u8(nested);p.hingeTarget=im.u32(longTarget);
        if(!field(p.couplingSteps,0x20,0x80))return false;
    }else return false;
    return field(p.hingeJoint,8,0x40,8) && field(p.sphericalJoint,p.hingeJoint+8,0x48,8) &&
           field(p.sphericalTarget,p.sphericalJoint+8,0x100) &&
           field(p.hingeTarget,p.sphericalTarget+4,0x180);
}
inline bool hydraulics(const Image& im,Span step,Span motion,Profile& p){
    if(!p.hydraulicUpdate || !bodies(im,step,p))return false;
    Span f=im.function(p.hydraulicUpdate);
    auto arm=im.find(motion,"488b93|........c5f857c0c5fa108b........488993");
    auto tilt=im.find(motion,"c5fa108b|........4c8983........8993");
    auto speed=im.find(motion,"c5fa1183|........c5fa5c8b........8b93");
    auto spec=im.find(step,"488b93|........4c8da0f8000000488b83........c5..10");
    auto hold=im.find(f,"c57259d180b9|........007509c50a59");
    auto floating=im.find(f,"c4c23199c2c5fa1146..80bb|........000f84");
    auto rate=im.find(f,"c5525980|........");
    auto limits=im.find(f,"c5fa10..|........80b89809000000740e4883bb........000f84........c5fa1098........c5e259de");
    if(!arm || !tilt || !speed || !spec || !hold || !floating || !rate || !limits)return false;
    p.armAngle=im.u32(arm+12);p.armVelocity=im.u32(speed);p.tiltAngle=im.u32(tilt);
    p.specification=im.u32(spec);p.hydraulics=im.u32(spec+14);
    p.hold=im.u32(hold);p.floatMode=im.u32(floating);p.tiltRate=im.u32(rate);
    p.highLimit=im.u32(limits);p.lowLimit=im.u32(limits+31);
    return field(p.playerMode,0x4000,0x40000) && machine(p.armAngle) &&
           p.armAngle>=p.orientation+16 && p.armAngle<=p.orientation+64 &&
           p.tiltAngle==p.armAngle+4 && machine(p.armVelocity) && p.armVelocity>p.tiltAngle &&
           stored(im,motion,"c5fa1183",p.armAngle) && stored(im,motion,"c5fa1183",p.tiltAngle) &&
           p.armVelocity==im.u32(arm) && machine(p.hold,1) && machine(p.floatMode,1) &&
           p.hold!=p.floatMode && machine(p.specification,8) && machine(p.hydraulics,8) &&
           p.specification==im.u32(p.hydraulicCall+23) &&
           p.attachment==im.u32(limits+16) && field(p.lowLimit,0x200,0x2000) &&
           p.highLimit==p.lowLimit+4 && field(p.tiltRate,p.highLimit+4,p.highLimit+128) &&
           actuators(im,f,p);
}
inline bool stockRows(const Image& im,Profile& p,uint32_t dispatch){
    constexpr unsigned stride=104; // ABI, independent of the number of entries
    auto& k=p.keys;
    p.hauler.switches=false;
    p.excavator.switchRow=false;
    if(!dispatch)return false;
    auto map=dispatch+16+im.u32(dispatch+12);
    unsigned maxScope=im.u8(dispatch+2);
    if(maxScope>63 || !im.rodata.contains(map,4*(maxScope+1)))return false;
    auto context=[&](uint8_t scope)->uint8_t{
        if(!scope || scope>maxScope)return 0;
        auto test=map+im.u32(map+4*scope);
        if(!im.at(im.text,test,"80fa..0f94c0c3"))return 0;
        auto id=im.u8(test+2);
        return id<64?id:0;
    };
    // Use a stable ID to find the contiguous definition table. Validate the
    // boundaries before converting addresses to indices. A changed record
    // size or a second table cannot silently become a live input binding.
    auto valid=[&](uint32_t a){
        if(!im.rodata.contains(a,stride) || im.u8(a+9)>maxScope)return false;
        uint32_t id=im.ptr(a);
        if(!im.rodata.contains(id,3))return false;
        auto c=im.u8(id);
        return c>='a' && c<='z';
    };
    Unique seed;
    for(auto a=im.rodata.begin;a+stride<=im.rodata.end;a+=8)
        if(im.u8(a+8)==2 && im.stringAt(im.rodata,im.ptr(a),"machines.drive"))seed.add(a);
    auto begin=seed.get();
    if(!begin)return false;
    while(begin>=im.rodata.begin+stride && valid(begin-stride))begin-=stride;
    k.first=begin;
    for(;k.count<8192 && valid(begin+k.count*stride);++k.count){}
    if(k.count<6 || k.count==8192)return false;
    auto get=[&](const char* id,uint8_t type,bool section=false){
        Unique row;
        for(unsigned i=0;i<k.count;++i){
            auto a=begin+i*stride;
            if(im.stringAt(im.rodata,im.ptr(a),id))row.add(a);
        }
        auto a=row.get();
        return a && im.u8(a+8)==type && (!section ||
            im.stringAt(im.rodata,im.ptr(a+32),"SWITCHES")) ? a:0u;
    };
    auto lift=get("loader.lift",2),curl=get("loader.curl",2);
    auto lock=get("machines.implement_lock",0,true);
    if(lift && lock){
        k.loaderScope=im.u8(lift+9);k.loader=context(k.loaderScope);
        if(curl && im.u8(curl+9)==k.loaderScope && im.u8(curl+42)!=im.u8(lift+42)){
            p.curlRow=(curl-begin)/stride;k.curlAxis=im.u8(curl+42);
        }
    }
    auto horn=get("excavator.horn",0,true);
    if(horn){
        k.excavatorScope=im.u8(horn+9);k.excavator=context(k.excavatorScope);
        p.excavator.switchRow=k.excavator && k.excavator!=k.loader;
    }
    auto rotTilt=get("excavator.rotator_tilt",2),rotTurn=get("excavator.rotator_turn",2);
    if(p.excavator.switchRow && rotTilt && rotTurn && im.u8(rotTilt+9)==k.excavatorScope &&
       im.u8(rotTurn+9)==k.excavatorScope && im.u8(rotTilt+42)!=im.u8(rotTurn+42) &&
       im.read<uint16_t>(rotTilt+72)==im.read<uint16_t>(rotTurn+72))
        p.excavator.rot.mask=im.read<uint16_t>(rotTilt+72);
    // Excavators and feeders share an input scope. Confirm the vehicle
    // bit independently on the excavator's swing and thumb controls.
    const auto swing=get("excavator.slew",2),thumb=get("excavator.thumb",2);
    if(p.excavator.switchRow && swing && thumb && im.u8(swing+9)==k.excavatorScope &&
       im.u8(thumb+9)==k.excavatorScope){
        const auto mask=im.read<uint16_t>(swing+72);
        if(mask && !(mask&(mask-1)) && mask==im.read<uint16_t>(thumb+72))k.excavatorMask=mask;
    }
    auto travel=[&](const char* id,const char* pos,const char* neg)->uint8_t{
        auto a=get(id,2);
        if(!a || !k.excavatorMask || im.u8(a+9)!=k.excavatorScope || im.u8(a+43) ||
           im.u32(a+44)!=1 || !im.stringAt(im.rodata,im.ptr(a+32),"TRAVEL") ||
           !im.stringAt(im.rodata,im.ptr(a+80),pos) || !im.stringAt(im.rodata,im.ptr(a+88),neg))return 0;
        return im.u8(a+42);
    };
    k.travel=travel("excavator.travel","forward","reverse");
    k.steer=travel("excavator.travel_steer","right","left");
    if(k.travel==k.steer)k.travel=k.steer=0;
    auto arm=get("machines.lift",2),gate=get("machines.tailgate_lock",0,true);
    if(arm && gate && im.u8(arm+9)==im.u8(gate+9)){
        k.haulerScope=im.u8(arm+9);k.hauler=context(k.haulerScope);
        k.armMask=im.read<uint16_t>(arm+72);k.gateMask=im.read<uint16_t>(gate+72);
        k.mask=uint16_t(k.armMask&~k.gateMask);
        k.armAxis=im.u8(arm+42);
        if(k.hauler && k.hauler!=k.excavator && k.hauler!=k.loader &&
           k.gateMask && (k.gateMask&k.armMask)==k.gateMask && k.mask && !(k.mask&(k.mask-1)) &&
           k.armAxis && (!lift || k.armAxis==im.u8(lift+42))){
            p.bedRow=(arm-begin)/stride;p.hauler.switches=true;
        }
    }
    return k.loader || p.excavator.switchRow || p.hauler.switches;
}
inline Profile discover(const Image& im,CodeOwner ownedByLoader=nullptr,CodeReader readCode=nullptr){
    Profile p{};
    enum {Pose,Mode,ModeAgain,Mass,Hydraulic,Coarse,Mesh,Draw,Init,Menu,Context,Default,Input,F1,
          BladePose,Grains,Density,Volume,Cells,Insert,DrivePush,ExcDepth,ExcMass,BucketWidth,
          JawPose,ClawGrip,RockMass,RockMap,HaulDraw,HaulLoads,HaulBins,ExcPose,Clock,TimeRead,Machine,Catalog,Items,Digits,BedGrains,RockCsv,RockHull,RamStats,SoilRead,RollerPoses,SoilContacts,ContactPoint,FieldTypes,ScriptParts,ScriptBodies,ScriptRig,ScriptRams,ScriptRead,ScriptNames,ScriptFlow,ScriptParse,ScriptCoarse,Count};
    constexpr char filter[]="4883ec588b416085c0780d31c04883c458c3";
    const auto f1=im.entry(filter);
    Query signatures[]={
        Query("c5fe7f83........c5fa6f83|........c5fa7f83........"),
        Query("488b490831d2c6000083b9|........027508e8........4889c2e8"),
        Query("488b0e4c8b560831f683b9|........027508e8"),
        Query("488b01ff50..c5fa5883|........"),
        Query("c57a116c2420|e8........4889..4889d9e8........c5f857c0488b83........c5f82e83"),
        Query("4c8d8040ffffff4c89f94d89e1|e8........84c00f84"),
        Query("48c78424e800000000000000|e8........89c384c075..488b55004c8d05",0,
              "4157415641554154555756534881ecd80200004889942428030000"),
        Query("4889442430..8b..........|e8..........85..7413488b942498000000"),
        Query("56534883ec384889cb|e8........48b9c54eecc44eecc44e488b5008482b10"),
        // Menu anchor follows the call, unlike the other signatures.
        Query("488d8c24........48898424........e8........c5fa108424........c5fa118424........e8........89c2"),
        Query("56534883ec484889cb|e8........488b13488d4c24204889c6e8"),
        Query("488b442430c5fa7f9c24........4889442420|e8........84c0498b0674..498b5608"),
        Query("4889442428488d8424........4889442420|e8........488b8424........488b8c24........c5fc108424"),
        Query("4889f1c5f877|e8........84c00f..........",f1),
        // Independent stock dozer anchors.
        Query("c5f81183@c5fa10433c4889f24889d9c5fa1183@c5f877e8"),
        Query("4889c1e8........4c8bb3|........488bb3........4939f60f84........c4413057c931ed"),
        Query("4883c701e8........488b96|........488b86........c5fb5ac0c4a279b9b422@"),
        Query("c5d857e44531c9c5fb102d|........4531db48c1ef0448b9a737bde94d6f7ad3480fafc84c8da2@"),
        Query("4c8b83@4489f2418b149085d20f88........4c8bbb@"),
        Query("498b97@899c24........4889d848c1e3024801da8b0a85c90f88........498b87@890cb8892a"),
        Query("c5f81380........|e8........488b8424........488bbc24........4889da488b4c24..c5fa1180........c5fa6f83........"),
        Query("c4411a5dc9c5f877e8........|488d0d........c53a5cc0e8",0,"","DEPTH"),
        Query("4889e9488d98........|e8........c5fa118424........4889d9e8........488d9424........4889d9e8........488b4424..c5f857c0"),
        Query("c5fa1093@|488d15........4889f1e8........c5fa1093@c5fa1183@",0,"","load_half_width"),
        Query("c5fe7f8403@c5fe6f4620c5fe7f8403@c5fe6f4640c5fe7f8403@488b83@"),
        Query("4883be@000f84........4c8bbe........488daf@4d85ff"),
        Query("c5ea5a56#8b93@c4c1f97ed0|488d0d........c5fb11442428c5fb104748",0,"","tick %d carry: picks up a %.0f kg rock at (%.2f, %.2f, %.2f), squatting for it"),
        Query("41b80000040031d2e8........b90002000048c783@01000000488983@"),
        Query("48898424........|488d05........48898424........488d05........48898424........c5fa118c24........",0,"","cab_needle_rev"),
        Query("488b8e@488b86@c5e157db4829c848c1f802"),
        Query("8b6f28c5c857f685ed0f88........4869ed@4803ab@"),
        Query("c4c17d1185@4180bd........000f84........31d2498d8d........41b880030000"),
        Query("c4c17a2a80|........c5fa5e05........c5fa114424204c8b4e18e8"),
        Query("488b01448b80|........4889cb488d0d........e8........488b4b08e8........488b4310c70003000000"),
        Query("4c8b48..4989d84889c6488b8c24........|488d15........e8........488b7e..4885ff74..4c8b66..",0,"","[machine %zu %s]\n"),
        Query("488d15........4889c148894424..e8........4885ff74.."),
        Query("488d1d........b8........488db3........eb..0f1f004883c3204839f3"),
        Query("410fbe142c41b80a000000|488d0d........e8........4885c075..488d45014839f873..41803c2c5f480f44fd",0,"","0123456789"),
        Query("4189d24c8b88@89d241c1e204c5f910d0488b80@c5fb101d|........49b8................490fafc84c29c848c1f80248c1e804"),
        Query("488d15........e8........498b96........493996........"),
        Query("488b47..483987........0f84........488d8424........488d97........c5fa7f8424........48894424..4c8d8424........4889c1c5f877e8"),
        Query("488d15........c4c14a5a8424........c4c1f97ec1c4c14a5a8424........c5f910f8c4c1f97ec0"),
        Query("89c2488d8b........e8........c5fa109424........e9"),
        Query("488b8b........4a8d0cb9c5fe6f4140c4c17e7f8680000000"),
        Query("488b83@488b93@c5fa7eb424........c4e3c922b424........014839c20f84........c4410857f68b0e"),
        Query("4883e8804839c80f84........391075ef837804ff75e9c5fa104850c5f82fcdc5fa58c176dac4e27d196820c4627d194028c4e27d197830"),
        Query("b80100000083faff74264c8b81@488b81@81e2ffff7f004c29c04839c27312410fb60410f7d0c0e807c3"),
        Query("488b8424........48894424204c8b86........|e8........8b87........85c00f88........488b86e8120000"),
        Query("4869c0e0000000490381f8120000c5fe6f4060c5fe7f02"),
        Query("4c8b91001300004c2b91f812000049b9b76ddbb66ddbb66d"),
        Query("488b93281d00004c8b44245083f001c5f25fc280be8c00000000440fb64c2448c5ca5ec0c4a17a110402"),
        Query("c5f957c0488b4108488b88281d0000488b80301d00004829c84863d248c1f8024839c273..c5fa100c91"),
        Query("534883ec40488b41084c8b02488b5a08488b80e81200004c8b48384c8b58404d29cb0f84........48b8b76ddbb66ddbb66d"),
        Query("488b93e8120000488b83a813000048639268090000c5fa110490"),
        Query("488b542450488978084889f14c89004c8b8424........|e8........84c0488b4424480f84........4883b83813000000"),
        Query("4831ca490fafd04939c275..4c8b8c24........4c8b4424504889f9|e8........84c00f85")
    };
    static_assert(sizeof signatures/sizeof *signatures==Count);
    scan(im,signatures);
    auto hit=[&](int i){return signatures[i].hits.get();};
    auto scope=im.entry("80f9..0f87........4c8d05........0fb6c9496304884c01c0ffe0");
    p.stock=stockClasses(im,hit(Machine),hit(Catalog),hit(Items),hit(Digits));
    if(p.stock.has(Equipment::Excavator))
        p.excavator=excavator::probe(im,hit(ExcDepth),hit(ExcMass),hit(ExcPose),ownedByLoader,readCode);
    auto width=hit(BucketWidth);
    p.excavator.toolSpec=p.excavator.toolSpec && width &&
        im.stringAt(im.rodata,width+7+im.u32(width+3),"load_half_width");
    excavator::attachments(p.excavator,im,width,hit(JawPose),hit(ClawGrip),hit(RockMass),hit(RockMap));
    excavator::rockSurface(p.excavator,im,hit(RockCsv),hit(RockHull));
    if(p.excavator.screen()){
        auto& page=p.excavator.page;
        page.rect=excavator::pageFill(im,p.excavator.text[3]);
        excavator::pageHydraulics(im,hit(RamStats),page);
        excavator::pageContacts(im,hit(RamStats),hit(SoilContacts),hit(ContactPoint),
                                hit(FieldTypes),p.excavator.tool,page);
        excavator::pageTerrain(im,hit(SoilRead),hit(RollerPoses),p.excavator.ground,page);
    }
    auto clockRef=hit(Clock) && hit(TimeRead) && im.u32(hit(Clock))==im.u32(hit(TimeRead))?hit(Clock):0;
    if(clockRef)scene(p.siteTick,0,4).set(im.u32(clockRef));
    if(p.stock.has(Equipment::Hauler))p.hauler=hauler::probe(im,hit(HaulDraw),hit(HaulLoads),hit(HaulBins),clockRef,hit(Volume),hit(BedGrains));
    Span step=p.stock.has(Equipment::Loader)?tables(im,p,hit(Pose)):Span{};
    if(!step)p.wheelLoader=0;
    p.mallocIAT=im.heapImport("malloc");p.freeIAT=im.heapImport("free");
    hook(im,hit(Coarse),p.coarseCall,p.readCoarse,"4157415641554154555756534881ecc8000000488d44246048894c2470");
    meshReader(im,hit(Mesh),p,ownedByLoader);
    hook(im,hit(Draw),p.loaderDrawCall,p.drawParts,"4157415641554154555756534881ec........c5f811b424........c5f811bc24........488b32488b8424");
    // Verify the record ABI separately if the wheel loader caller moves.
    const auto checked=p.drawParts?p.drawParts:im.entry("4157415641554154555756534881ec........c5f811b424........c5f811bc24........488b32488b8424");
    p.sharedMesh=drawLayout(im,p,checked);
    p.instruments=p.sharedMesh && p.wheelLoader && p.drawParts;
    if(p.sharedMesh){
        p.excavator.grains=blade::grainGrid(im,hit(Grains),hit(Cells),hit(Insert),p.terrain);
        if(p.excavator.grains && p.excavator.f.step && p.terrain.step!=p.excavator.f.step)p.excavator.grains=0;
        if(p.stock.has(Equipment::Dozer))p.dozer=blade::probe(im,hit(BladePose),p.excavator.grains?hit(Grains):0,hit(Density),hit(Volume),hit(DrivePush));
    }

    hook(im,hit(Hydraulic),p.hydraulicCall,p.hydraulicUpdate,"4157415641554154555756534881ec........c5f811b424........c5f811bc24");
    // The payload is the operand added after the empty tool's virtual mass
    // getter. Verify the second load path agrees before displaying a number.
    auto mass=hit(Mass);
    auto f=im.function(mass);
    if(step && f && (!p.hydraulicUpdate || f.begin==p.hydraulicUpdate)){
        auto value=im.u32(mass);
        auto other=im.find({mass+4,f.end},"c5fa5883|........");
        if(machine(value) && value==im.u32(other) &&
           (value<p.attachment || value>=p.attachment+8) &&
           (value<p.orientation || value>=p.orientation+16) &&
           (value<p.couplerPose || value>=p.couplerPose+16))p.payloadKg=value;
    }
    if(hit(Mode) && hit(ModeAgain) && field(im.u32(hit(Mode)),0x4000,0x40000) && im.u32(hit(Mode))==im.u32(hit(ModeAgain)))p.playerMode=im.u32(hit(Mode));
    p.autoLevel=step && hydraulics(im,step,im.function(hit(Pose)),p);
    if(!p.mallocIAT || !p.freeIAT || !stockRows(im,p,scope))return p;
    if(!p.autoLevel && !p.excavator.rot.verified() && !(p.excavator.page.rect && p.excavator.switchRow) &&
       !(p.sharedMesh && ((p.excavator.marker() && p.excavator.switchRow) ||
       p.hauler.automatic())))return p;

    uint32_t menuTarget=0;
    hook(im,hit(Init),p.initSite,p.getRegistry,"41565756534883ec380fb605........84c074..488d05");
    if(hit(Menu)>5 && im.function(hit(Menu)).contains(hit(Menu)-5,5) && hit(Context)){
        auto bindings=im.target(hit(Context));
        auto region=im.function(bindings);
        if(im.at(region,bindings,"534883ec200fb605........84c074..488d05") ||
           im.at(region,bindings,"4881ec980000000fb605........84c074..488d05")){
            p.contextSite=hit(Context);p.getBindings=bindings;
            menuTarget=im.target(hit(Menu)-5);
            if(menuTarget==bindings)p.menuSite=hit(Menu)-5;
        }
    }
    hook(im,hit(Default),p.defaultSite,p.parseSlot,"4157415641554154555756534881ec........498b284d8b68080fb6f189d7");
    hook(im,hit(Input),p.inputSite,p.collectInputs,"415641554154555756534881ece0000000c5f811b42490000000c5f811bc24a0000000");
    // Resolve the format 2 seat owner context and the game's output
    // vector independently. The custom axis gatherer must still build
    // records of one owner index followed by 32 bounded float channels.
    if(p.collectInputs && p.menuSite && p.keys.travel && p.keys.steer){
        const auto menu=im.function(p.menuSite);
        auto owner=im.find(menu,"4c89f9ba|........48898424........e8........84c00f85");
        auto gather=im.find(im.function(p.collectInputs),
            "488d43..c57811c34989f889f248894424204889e9|e8........41837d0003");
        auto f=im.function(im.target(gather));
        if(owner && im.u32(owner)==7 && gather && im.u8(gather-18)==0x48 && f &&
           im.find(f,"488b41504c8b7148") &&
           im.find(f,"41c74500ffffffff4981c584000000") &&
           im.find(f,"4189b57cffffff0fb6bc24........4531ff89742428418d5f21") &&
           im.find(f,"c4817a1144bd804983c7014983ff2075804983c604")){
            p.keys.modContext=uint8_t(im.u32(owner));p.keys.modOutput=im.u8(gather-18);
        }
    }
    // Two format 2 renderers pass (rig, machine, live mesh, context, list)
    // to the same parts renderer as the articulated hauler. Verify both
    // callers and the shared destination before enabling model changes.
    if(p.hauler.draw && p.excavator.f.mesh){
        auto& q=signatures[ScriptParts];
        auto a=q.hits.first,b=q.second;
        if(a && b && im.function(a).begin!=im.function(b).begin &&
           im.u32(a-4)==p.excavator.f.mesh && im.u32(b-4)==p.excavator.f.mesh &&
           im.target(a)==p.hauler.draw && im.target(b)==p.hauler.draw){
            p.scriptDraw[0]=a;p.scriptDraw[1]=b;p.scriptParts=p.hauler.draw;
            // The official item parser consumes an in-memory DIGM, with a
            // separate optional coarse model. Neither goes through the
            // file-reader calls used for the game's built-in machines.
            auto site=hit(ScriptParse),lod=hit(ScriptCoarse),parser=im.target(site);
            auto f=im.function(parser);
            if(site && parser && lod && p.readCoarse && im.target(lod)==p.readCoarse &&
               im.function(site).begin==im.function(lod).begin &&
               im.find(f,"488b69084989cc4889d64c89c34881fd000000010f86") &&
               im.find(f,"81ff4449474d74") &&
               im.find(f,"4181f9000400000f87........817c2420000800000f87") &&
               im.find(f,"488b2e488b5e084c8b6610488906")){
                p.scriptParseSite=site;p.scriptParse=parser;p.scriptCoarseSite=lod;
            }
            p.scriptBodies=hit(ScriptBodies) && hit(ScriptRig);
            p.scriptRams=hit(ScriptRams) && hit(ScriptRead) && hit(ScriptNames) &&
                im.find(im.function(hit(ScriptNames)),"4983c1684531d2") &&
                im.find(im.function(hit(ScriptRams)),"488b93281d000084c0440fb6542450c5ba5fc1c5ca5ec0c4a17a11042a");
            p.scriptFlow=p.scriptRams && hit(ScriptFlow) && im.function(hit(ScriptFlow)).begin==im.function(hit(ScriptRams)).begin;
        }
    }
    nativeScreen(im,p);
    if(f1)hook(im,hit(F1),p.f1Site,p.f1Filter,filter);
    p.parseSource=im.entry("4157415641554154555756534881ec........4c8b2a4c8b52084189ce4c89c34983fd02");
    p.readSource=im.entry("534883ec30c5e857d20fb641064989ca4989d384c074..3c02");
    p.getSlot=im.entry("4489c84989ca4863d266c1e80874..488b4930488d0452488d0cc1");
    p.keyMask=im.entry("4157415641554154555756534881ec........c5f9efc04531ff49bcc54eecc44eecc44e");
    p.padMask=im.entry("4157415641554154555756534881ec........4531e431ed48bbc54eecc44eecc44e");
    p.controls=p.initSite && p.menuSite && p.contextSite && p.inputSite && p.defaultSite &&
               p.parseSource && p.readSource && p.getSlot && p.keyMask && p.padMask;
    return p;
}
}
