#pragma once
#include "fields.hpp"
namespace bucket::hauler {
struct Fields {
    uint32_t spec,body,speed,front,rear,steer,tip,roll,pitch,kg,time;
    uint32_t position,forces,box,limit,bins,stride,record,index,extras;
    uint32_t joints,maxTip,rate,target;
    uint32_t counts=0,materials=0,materialStride=0;
    double grainM3=0;
};
struct Profile {
    uint32_t table=0,call=0,draw=0;
    bool loads=false,volume=false;
    uint32_t hoistCall=0,hoist=0,postCall=0,post=0,wake=0;
    bool switches=false;
    Fields f{};
    bool automatic()const{return table && hoistCall && hoist && postCall && post && wake && switches;}
};
// The payload calculation and the game's loose-volume diagnostic each
// index 16 counters per container. Verify their views of the same vectors
// and grain size independently of the dozer and the renderer.
constexpr unsigned countersPerBed=16;
inline bool grainLayout(const discovery::Image& im,uint32_t mass,uint32_t loose,Fields& h){
    using namespace discovery;
    if(!mass || !loose || !h.bins)return false;
    auto m=im.function(mass),v=im.function(loose);
    if(!m || !v || m.begin==v.begin)return false;
    auto unit=[&](uint32_t ref){
        auto literal=ref+4+im.u32(ref);
        return im.rodata.contains(literal,8)?im.read<double>(literal):0.;
    };
    double cubic=unit(mass);
    if(!(cubic>.000001 && cubic<.1) || cubic!=unit(loose))return false;
    if(!capture(im,m,"488bb1@482bb1@0f84........488b99@488bb9@48c1fe..48b8",
                scene(h.bins,8),scene(h.bins),scene(h.counts),scene(h.counts,8)) ||
       !capture(im,m,"480faff0488b91@488b81@488ba9",scene(h.materials),scene(h.materials,8)) ||
       !capture(im,m,"4881c2@83f80f77..4584c074..458d1403c5da5a124883c001468b1493c4c1db2ac2c5fb59c5c5fb59c2",
                Field(h.materialStride,0,8,64,4096)) ||
       !im.find(m,"4983c1014939f173..4183c310") ||
       !capture(im,v,"4889c8488b89@482b88@0f84........48c1f9",scene(h.materials,8),scene(h.materials)) ||
       !capture(im,v,"4189d24c8b88@89d241c1e204c5f910d0488b80@c5fb101d",scene(h.counts),scene(h.counts,8)) ||
       !im.find(v,"83f80f77..84d275") ||
       !im.find(v,"458d04024883c001478b0481c4c1db2ac8c4e2f1b9c34839c872") ||
       h.counts==h.bins || h.counts==h.materials || h.materials==h.bins)return false;
    h.grainM3=cubic;
    return true;
}
inline Profile probe(const discovery::Image& im,uint32_t ref,uint32_t loads,uint32_t bins,uint32_t clock,
                     uint32_t mass,uint32_t loose){
    using namespace discovery;
    Profile p{};
    if(!ref || !im.stringAt(im.rodata,ref+7+im.u32(ref+3),"cab_needle_rev") ||
       !im.stringAt(im.rodata,ref+22+im.u32(ref+18),"cab_needle_speed"))return {};
    auto draw=im.function(ref);
    if(!draw)return {};
    p.call=im.find(draw,"4c8d8b........4d89e04889f2c1e81f488d8e........8883........488b4424..4889442420|e8........4d85ed");
    p.draw=im.target(p.call);
    if(!p.draw || !im.find(im.function(p.draw),"39bd2802000074..486bc72c4c8bb424........8b040241803c0600"))return {};
    p.table=primary(im,draw.begin);
    auto step=im.function(member(im,p.table,"c5fa1183........488b4808e8........8b83........488b93........c5f057c9c5fa1183"));
    auto drive=im.function(member(im,p.table,"c57a100d........c532598a........c53259c8"));
    auto payload=member(im,p.table,"c4c17a6f00c5fa1189........c5fa7f81........c3",true);
    auto& h=p.f;
    if(!step || !drive || !payload ||
       !capture(im,step,"c5fa1183@80bb........000f84",h.speed) ||
       !capture(im,step,"c5fa1083@c5f85405........c5fa10",h.speed) ||
       !capture(im,step,"448b81@4889cb488d8c24........4889d7e8",h.body) ||
       !capture(im,step,"c5fe7f83@c5fe6f8424........c5fe7f83@c5fe6f8424........c5fe7f83@c5f877e8........4889fa4889d9",
                Field(h.front,0,16),Field(h.front,32),Field(h.front,64)) ||
       !capture(im,step,"c5fe7f83@c5fe6f8424........c5fe7f83@c5fe6f8424........c5fe7f83@c5f877e8........448b83",
                Field(h.rear,0,16),Field(h.rear,32),Field(h.rear,64)) ||
       !capture(im,step,"c5fa1183@488b4808e8........8b83........488b93........c5f057c9c5fa1183@",h.steer,h.tip) ||
       !capture(im,step,"c5fa1183@c57811c07704c5b25dc1e8........c5fa59c6c5fa1183@",h.roll,Field(h.roll,4)) ||
       !capture(im,step,"c5fa1183@c5f810b424........c5f810bc24........c578108424",h.pitch) ||
       !bindAt(im,im.text,payload,"c4c17a6f00c5fa1189@c5fa7f81@c3",h.kg,Field(h.kg,4)) ||
       !capture(im,drive,"c5fa1083@c5f82fc276..c5fa5905........c5fa114c24..4c8d4c24",h.kg) ||
       !capture(im,drive,"c5e2589b@448b83@e8",h.kg,Field(h.body,4)) ||
       !capture(im,drive,"488b93@440fb683........488da8",ptrField(h.spec)) ||
       !capture(im,drive,"c57a100d........c532598a@c53259c8",h.limit) ||
       !clock || !scene(h.time,0,4).set(im.u32(clock)) ||
       h.rear<h.front+96 || h.steer==h.tip || h.roll+8>h.pitch || h.pitch+4>h.kg ||
       h.tip>=h.roll || h.steer>=h.roll || h.body<h.spec+8)return {};
    p.loads=loads && bindAt(im,im.text,loads,"488b8e@488b86@c5e157db4829c848c1f802",
            ptrField(h.forces),ptrField(h.forces,8)) &&
        capture(im,draw,"4c8bae@4c8b8e@",ptrField(h.position),ptrField(h.position,8)) &&
        im.find(draw,"4983c6014981c7a00100004983c5604983fe06");
    auto shape=im.function(member(im,p.table,"488b81........c5fa10a0........c5fa10b0........c5fa1088........c57a1088"));
    bool box=capture(im,shape,"488b81@c5fa10a0@c5fa10b0@c5fa1088@c57a1088@",ptrField(h.spec),
            Field(h.box,8),Field(h.box,16),Field(h.box,20),Field(h.box,24)) &&
        capture(im,shape,"c57a1098@c4c16a59d2c57a10a0@c5fa1098@",Field(h.box,32),Field(h.box,36),h.box) &&
        capture(im,shape,"c5fa10b8@4c89cec4c1725cc1c4c17258e9c57a10b0@c57a10a8@",
            Field(h.box,28),Field(h.box,4),Field(h.box,12));
    if(!box)h.box=0; // The measured volume remains useful on its own.
    auto call=im.find(im.function(bins),"488d8d........|e8........c5fb5ac0");
    auto volume=im.function(im.target(call));
    auto record=im.find(im.function(member(im,p.table,"448b92........488d44241f4989c84989d14883e0e04585d2")),
                        "448b92........488d44241f4989c84989d14883e0e04585d2");
    p.volume=bins && call && record &&
        bindAt(im,im.text,bins,"8b6f28c5c857f685ed0f88........4869ed@4803ab@",Field(h.stride,0,8,0x100,0x4000),scene(h.bins)) &&
        ptrField(h.record).set(im.u32(call-4)) && h.record+0xa0<=h.stride &&
        Field(h.index).set(im.u32(record+3)) &&
        capture(im,volume,"498b90@4d8b88@",ptrField(h.extras),ptrField(h.extras,8)) &&
        h.record+h.extras+24<=h.stride &&
        im.find(volume,"c4c17a104010c4c17a594014c5fa5ac0c4e2f199c4") &&
        grainLayout(im,mass,loose,h);
    // Cross-check body identities, payload, hinge target and wake calls
    // before allowing assisted input. Passive data does not need the hooks.
    auto a=im.find(drive,"8b93........41b8010000004889f1c5fa114c24..|e8........8b93........41b8010000004889f1e8........c5fa104c24..");
    auto wake=im.target(a);
    auto b=im.find(drive,"c5f877c5fa10573cc5f810de4889d9|e8........4889f24889d9e8........c5f857c0488b83........");
    auto motor=im.target(b),post=im.target(b+11);
    auto f=im.function(motor);
    uint32_t axis=0;
    if(a && b && wake && im.target(a+20)==wake && motor && post &&
       im.u32(a-19)==h.body && im.u32(a+7)==h.body+4 && im.u32(b+23)==h.spec &&
       capture(im,drive,"4c8d4c24..4889e9488d93@4c8d4424..c4e35921e010",Field(h.body,8)) &&
       capture(im,step,"448b83@4889fa4889f1e8........488b4610488b16",Field(h.body,8)) &&
       im.at(im.function(wake),wake,"56534883ec28488b4128488b58384881c3........") &&
       im.at(im.function(post),post,"4157415641554154555756534881ec........c5f811b424........") &&
       capture(im,drive,"c5fa104708c5782fd80f86........c57a119b@",axis) &&
       capture(im,drive,"c5fa118b@0f8a........0f85........c5f82ec8",axis) &&
       im.at(f,motor,"56534881ec........c5f811742450c5f8117c2460") &&
       capture(im,f,"488b81@488b99@c5fa1080@c5fa5980@",ptrField(h.spec),ptrField(h.joints),Field(h.maxTip,8),Field(h.maxTip,12)) &&
       capture(im,step,"488b83@c5fa1183@488b4808e8",ptrField(h.joints),h.steer) &&
       capture(im,f,"c5f259b0@c5ca59f2c54a59c3c5fa1173#c5ba5843#c5fa1143#",h.rate,small(h.target,4),small(h.target),small(h.target)) &&
       capture(im,f,"c5fa102d........c5d259aa@c5d25de2c57a104b..c4412857d2c5fa1163#",h.maxTip,small(h.target)) &&
       h.rate==h.maxTip+4 && h.joints!=h.spec && h.target<128){
        p.hoistCall=b;p.hoist=motor;p.postCall=b+11;p.post=post;p.wake=wake;
    }
    return p;
}
}
