#pragma once
#include "fields.hpp"

namespace bucket::excavator {
struct PageLayout {
    uint32_t rect=0,ram=0,remote=0,pump=0,flow=0;
    uint32_t profile=0,soil=0,cell=0,origin=0,size=0,step=0,poses=0;
    uint32_t contacts=0,body=0,fields=0;
    uint32_t shellWidth=0,inset=0,boxes=0;
};

inline void pageHydraulics(const discovery::Image& im,uint32_t ram,PageLayout& out){
    using namespace discovery;
    auto diag=im.function(ram);
    // Match the game's diagnostic names and x64 argument order. The
    // machine stores boom, stick, bucket, slew and thumb consecutively.
    const auto header=ram+7+im.u32(ram+3);
    constexpr char names[]="rams_kept slew %.2f boom %.2f stick %.2f bucket %.2f thumb %.2f";
    uint32_t base=0;
    if(!ram || !im.rodata.contains(header,sizeof names) || memcmp(im.bytes+header,names,sizeof names-1) ||
       !bindAt(im,diag,ram+7,"c4c14a5a8424@c4c1f97ec1c4c14a5a8424@c5f910f8c4c1f97ec0c4c14a5a8424@",
               base,Field(base,12),Field(base,16)) ||
       !bindAt(im,diag,ram+66,"c4c14a5a8424@c5f913442428c4c14a5a8424@c5f913442420e8........",
               Field(base,8),Field(base,4)))return;
    out.ram=base;
    uint32_t flag=0,pump=0,flow=0;
    const auto flowLabel=ram+184;
    const auto text=flowLabel+7+im.u32(flowLabel+3);
    constexpr char title[]="pump flow %.2f load %.2f";
    if(!im.at(diag,flowLabel,"488d15........c4c1f97ef8") ||
       !im.rodata.contains(text,sizeof title) || memcmp(im.bytes+text,title,sizeof title-1) ||
       !bindAt(im,diag,ram+103,"4180bc24@000f85........4983bc24@000f84........",
               Field(flag,0,1),ptrField(pump)))return;
    const auto fn=im.target(ram+159);
    if(fn && bindAt(im,im.text,fn,"80b9@007517488b81@4885c0740bc5fa1080@c3",
                    Field(flag,0,1),ptrField(pump),flow)){
        out.pump=pump;out.remote=flag;out.flow=flow;
    }
}

// Resolve both reads of the bucket body ID from the game's coupler
// report. Two independent consumers must agree on the contact vector,
// stride, body IDs, world position, normal and positive solver impulse.
inline void pageContacts(const discovery::Image& im,uint32_t diagnostic,uint32_t list,
                         uint32_t point,uint32_t fieldTypes,uint32_t tool,PageLayout& out){
    using namespace discovery;
    const auto report=im.function(diagnostic);
    if(!report || !list || !point || !tool)return;
    auto call=im.find(report,"4889f24c89f9e8........48898424........4989c54885c00f84........498daf........4889c14889ea|e8........898424........4c89e8");
    auto touch=im.function(im.target(call));
    uint32_t body=0,contacts=0,fields=0;
    if(!call || !touch ||
       !capture(im,touch,"488b81@4889cb4889d74885c00f84........31ed80b9........000f85........8b90@448b83........4889f9e8",ptrField(tool),body) ||
       !capture(im,touch,"488b83@8b90@e8........31d2",ptrField(tool),body))return;
    const auto solver=im.function(list);
    if(!bindAt(im,solver,list,"488b83@488b93@",scene(contacts),scene(contacts,8)) ||
       !im.find(solver,"4883e8804839d07453390875f3c5fa104050c5fa595044448b4804") ||
       !im.find(solver,"807868000f85........c5f82f4058c5d857e4") ||
       !capture(im,im.function(point),"488b8b@488b80@4839c10f84........c5f016c3",scene(contacts,8),scene(contacts)))return;
    out.contacts=contacts;
    out.body=body;
    // Separate soil fields use full body IDs. Allow a direct ground
    // contact without this optional body-index table.
    if(fieldTypes && bindAt(im,im.text,fieldTypes,"b80100000083faff74264c8b81@488b81@81e2ffff7f00",scene(fields),scene(fields,8)))
        out.fields=fields;
}

inline void pageTerrain(const discovery::Image& im,uint32_t readSite,uint32_t rollers,
                        uint32_t ground,PageLayout& out){
    using namespace discovery;
    // Cross-check the roller pose vector against the 96-byte stride in
    // the same wheel pass. Failure here only disables the track columns.
    auto wheel=im.function(rollers);
    uint32_t poses=0;
    if(bindAt(im,wheel,rollers,"488b8b@4a8d0cb9c5fe6f4140c4c17e7f8680000000",ptrField(poses)) &&
       capture(im,wheel,"49b8abaaaaaaaaaaaaaa488b83@482b83@4889f248c1f805",
               ptrField(poses,8),ptrField(poses)))out.poses=poses;
    // Use the terrain's own read-only cell lookup. Verify that its data is
    // the low 16 bits of byte offset 8 in a 32-byte cell, scaled by 65535.
    auto pressure=im.function(readSite);
    if(!readSite || !ground || !pressure)return;
    const auto normalize=im.find(pressure,"8bb424a8000000c5c057ffc5fa1035|........c5782fe50fb7cec57810d64189f7c5c22ac1400f97c6c5fa5ef6");
    const auto scalar=normalize+4+im.u32(normalize);
    const auto cell=im.target(readSite+9);
    const auto load=readSite+28+im.u32(readSite+24);
    uint32_t soil=0,width=0,step=0,origin=0;
    if(!normalize || !im.rodata.contains(scalar,4) || im.read<float>(scalar)!=65535.f ||
       !im.at(pressure,load,"c5fe6f00488d8b........c5fa119424c0010000c5fe7f8424a0000000") ||
       !bindAt(im,pressure,readSite,"89c2488d8b@e8........c5fa109424c0010000e9........",scene(soil)) ||
       !cell || !im.at(im.function(cell),cell,"5756534c8b89........89d04189d031d2f7b1........c1e805") ||
       !im.find(im.function(cell),"4489c048c1e005480381........5b5e5fc3") ||
       !bindAt(im,im.text,ground,"c5fa1081@c5ea5ed0c5f25ec8c4e3690ad209",scene(step,0,4)) ||
       !capture(im,im.function(ground),"442b81@4489c0c4e3710ac909c57a2cc9442b89@4409c878..448b91@4539ca7e..443981@",
             scene(origin,4,4),scene(origin,0,4),scene(width,0,4),scene(width,4,4)) ||
       !capture(im,im.function(ground),"4c8d91@c1e8050faf81@c1ea0501d0",scene(soil),scene(width,8,4)) ||
       soil+im.u32(cell+19)!=width)return;
    out.soil=soil;out.cell=cell;out.size=width;out.origin=origin;out.step=step;
}
inline uint32_t pageFill(const discovery::Image& im,uint32_t lastText){
    // Reuse the native filled rectangle drawn just after the last text.
    // Leave the machine's bottom progress strip (y=754..768) untouched.
    if(!lastText)return 0;
    const auto f=im.function(lastText);
    const auto fill=im.find({lastText,f.end},"c5c25df9|e8........c5fa1035........c5f82f3d........4889f9");
    if(!fill || fill>lastText+192 || !im.find({lastText,fill},"48b80000fc4300004044") ||
       !im.find({lastText,fill},"48bb0000000000803c44"))return 0;
    auto rect=im.target(fill);
    return rect && im.target(fill+103)==rect &&
        im.at(im.function(rect),rect,"534883ec304889cb4989d24d89c34181f9ffffff007659f30f1005........0f2f442460")
        ?rect:0;
}
}
