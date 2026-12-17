#pragma once
#include "blade.hpp"
#include "excavator_probe.hpp"

namespace bucket::excavator {
struct Position {double x,y,z;};
enum class Kind {Other,Bucket,Breaker,Claw};
struct Attachment {
    uintptr_t tool=0,spec=0;
    Kind kind=Kind::Other;
};
inline bool bucketName(blade::Path id){
    if(!id.text || id.n<6 || id.n>255)return false;
    for(size_t i=0;i+6<=id.n;++i)
        if((!i || id.text[i-1]=='_') && !memcmp(id.text+i,"bucket",6) &&
           (i+6==id.n || id.text[i+6]=='_'))return true;
    return false;
}
// The coupled tool is sufficient for the native payload and tip. Only
// special geometry, held rocks and the cutting flag depend on its type.
inline Attachment coupled(uintptr_t m,const Profile& p){
    if(!m || !p.tool)return {};
    auto t=read<uintptr_t>(m+p.tool);
    if(t<0x10000 || t>0x7fffffffe000ULL || (t&3))return {};
    auto g=p.toolSpec?read<uintptr_t>(t+layout.excavator.f.spec):0;
    if(g && (g<0x10000 || g>0x7fffffffe000ULL || (g&3)))return {};
    if(g){
        if(read<uint8_t>(g+layout.excavator.f.claw))return {t,g,Kind::Claw};
        if(read<uint8_t>(g+layout.excavator.f.hammer))return {t,g,Kind::Breaker};
        float width=read<float>(g+layout.excavator.f.width),back=read<float>(g+layout.excavator.f.width+8),lip=read<float>(g+layout.excavator.f.width+12);
        if(width>0 && width<100 && fabsf(back)<100 && fabsf(lip)<100 && back!=lip)
            return {t,g,Kind::Bucket};
    }
    return {t,g,bucketName(itemClass(read<blade::Path>(t+layout.stock.classSource)))?Kind::Bucket:Kind::Other};
}
// Read only the game's live grip joints. The rotor identifies the holder.
// The map uses 1-based indices, with generation bits in the full body ID.
// Never populate the game's map or search all rocks on a cache miss.
inline double heldKg(uintptr_t site,uintptr_t tool){
    if(!site || !read<uintptr_t>(tool+layout.excavator.f.grip))return -1;
    const auto rotor=read<uint32_t>(tool+layout.excavator.f.rotor);
    const auto world=read<uintptr_t>(site+layout.excavator.f.world);
    if(rotor==0xffffffffu || world<0x10000 || world>0x7ffffffff000ULL || (world&7))return -1;
    const auto joints=read<blade::Span>(world+layout.excavator.f.joints);
    unsigned n=0,used=0;
    if(!joints.size(0x30,4096,n))return -1;
    uint32_t caught[64];
    for(unsigned i=0;i<n;++i){
        const auto joint=joints.first+i*0x30;
        if(read<uint32_t>(joint)!=rotor)continue;
        const auto id=read<uint32_t>(joint+4);
        unsigned j=0;
        while(j<used && caught[j]!=id)++j;
        if(j!=used)continue;
        if(used==64)return -1;
        caught[used++]=id;
    }
    if(!used)return 0;
    const auto rocks=read<blade::Span>(site+layout.excavator.f.rocks);
    const auto map=read<uintptr_t>(site+layout.excavator.f.rockMap);
    if(map<0x10000 || map>0x7ffffffbffffULL || (map&3) || !rocks.size(0x480,65536,n))return -1;
    double kg=0;
    for(unsigned i=0;i<used;++i){
        const auto id=caught[i],slot=id&0x7fffffu;
        if(slot>=65536)return -1;
        const auto index=read<uint32_t>(map+4*slot);
        if(!index || index>n)return -1;
        const auto rock=rocks.first+(index-1)*0x480;
        if(read<uint32_t>(rock)!=id || !read<uint8_t>(rock+layout.excavator.f.active))return -1;
        const float mass=read<float>(rock+layout.excavator.f.mass);
        if(!(mass>0 && mass<99995))return -1;
        kg+=mass;
    }
    return kg;
}
inline double carriedKg(uintptr_t site,const Attachment& a,const Profile& p){
    if(!a.tool || !p.kg)return -1;
    const float native=read<float>(a.tool+p.kg);
    if(a.kind==Kind::Claw){
        if(!p.heldRocks)return native>0?native:-1;
        const double caught=heldKg(site,a.tool);
        // When the grip accounts for a rock, never count it a second time
        // via a tool's own reported load. Fail closed on stale body IDs.
        if(caught!=0)return caught;
    }
    return native;
}

struct ToolBox {Vec center,half;float degrees;};
static_assert(sizeof(ToolBox)==28 && sizeof(Pose)==0x60);
inline bool endPoint(const ToolBox& b,Vec& end){
    if(!b.center.valid() || !b.half.valid() || !(b.half.z>0))return false;
    end={b.center.x,b.center.y,b.center.z+b.half.z};
    return true;
}
// Cache only local shape coordinates. Read the moving poses each tick.
// Use the game's chisel index and the distal end of each jaw in its
// own hinge frame. Invalid geometry falls back to the native tip.
struct Tips {
    Attachment active{};
    Vec local[2]{};
    bool ready=false;
    bool resolve(){
        const auto spec=active.spec;
        if(!spec)return false;
        unsigned n=0;
        if(active.kind==Kind::Breaker){
            auto boxes=read<blade::Span>(spec+layout.excavator.f.boxes);
            auto i=read<uint32_t>(spec+layout.excavator.f.chisel);
            return boxes.size(sizeof(ToolBox),256,n) && i<n &&
                endPoint(read<ToolBox>(boxes.first+i*sizeof(ToolBox)),local[0]);
        }
        if(active.kind!=Kind::Claw)return false;
        for(unsigned i=0;i<2;++i){
            const auto pivot=read<Vec>(spec+layout.excavator.f.pivot+i*16);
            auto boxes=read<blade::Span>(spec+layout.excavator.f.jaws+i*24);
            if(!pivot.valid() || !boxes.size(sizeof(ToolBox),256,n) || !n)return false;
            float farthest=-200;
            for(unsigned j=0;j<n;++j){
                Vec point{};
                if(!endPoint(read<ToolBox>(boxes.first+j*sizeof(ToolBox)),point))return false;
                if(point.z>farthest)farthest=point.z;
            }
            // A jaw may have several tines. Centre equally long ends
            // instead of choosing the first tine in the collision list.
            Vec sum{};
            unsigned ends=0;
            for(unsigned j=0;j<n;++j){
                Vec point{};
                if(!endPoint(read<ToolBox>(boxes.first+j*sizeof(ToolBox)),point))return false;
                if(point.z>=farthest-.01f){sum=sum+point;++ends;}
            }
            if(!ends)return false;
            local[i]=sum*(1.f/float(ends))-pivot;
        }
        return true;
    }
    bool update(const Attachment& a,bool layouts){
        if(active.tool==a.tool && active.spec==a.spec && active.kind==a.kind)return false;
        active=a;ready=layouts && resolve();
        return true;
    }
    bool project(uintptr_t offset,Vec point,Position reference,Position& out)const{
        const auto pose=read<Pose>(active.tool+offset);
        if(!(fabsf(pose.x.dot(pose.x)-1)<.02f && fabsf(pose.y.dot(pose.y)-1)<.02f &&
             fabsf(pose.z.dot(pose.z)-1)<.02f && fabsf(pose.x.cross(pose.y).dot(pose.z)-1)<.02f))return false;
        const Vec v=pose.dir(point);
        out={pose.position[0]+v.x,pose.position[1]+v.y,pose.position[2]+v.z};
        const double x=out.x-reference.x,y=out.y-reference.y,z=out.z-reference.z;
        return x*x+y*y+z*z<144;
    }
    Position position(Position native)const{
        if(!ready)return native;
        Position a{},b{};
        if(active.kind==Kind::Breaker)return project(layout.excavator.f.pose,local[0],native,a)?a:native;
        if(!project(layout.excavator.f.jawPose,local[0],native,a) || !project(layout.excavator.f.jawPose+sizeof(Pose),local[1],native,b))return native;
        // Centre the mark between the moving jaws. The lower jaw governs clearance.
        return {(a.x+b.x)*.5,fmin(a.y,b.y),(a.z+b.z)*.5};
    }
};
}
