#pragma once
#include "excavator.hpp"

namespace bucket::excavator {
struct Face {Vec normal;float distance;};
static_assert(sizeof(Face)==16);
using BodyPose=Pose*(*)(Pose*,uintptr_t,uint32_t);

// Intersect the vertical under the tool with all half spaces. A variant
// uses a unit hull scaled by its half extents. Broken pieces can carry
// their own unscaled hull. The upper limiting face supplies the slope.
inline bool rockTop(Anchor& anchor,Position tip,const Pose& pose,const Vec& scale,
                    const blade::Span& planes){
    unsigned n=0;
    if(!planes.size(sizeof(Face),64,n) || n<4 ||
       !(scale.x>.0001f && scale.y>.0001f && scale.z>.0001f && scale.valid()))return false;
    const float x=float(tip.x-pose.position[0]),z=float(tip.z-pose.position[2]);
    float hi=200.f,lo=-200.f,sx=0,sz=0;
    for(unsigned i=0;i<n;++i){
        const auto face=read<Face>(planes.first+sizeof(Face)*i);
        const auto v=face.normal;
        if(!v.valid() || !(v.dot(v)>1e-10f && fabsf(face.distance)<200.f))return false;
        const Vec normal=pose.dir({v.x/scale.x,v.y/scale.y,v.z/scale.z});
        const float d=face.distance-normal.x*x-normal.z*z;
        if(fabsf(normal.y)<1e-6f){if(d<0)return false;continue;}
        const float y=d/normal.y;
        if(normal.y<0)lo=fmaxf(lo,y);
        else if(y<hi){hi=y;sx=-normal.x/normal.y;sz=-normal.z/normal.y;}
        if(hi<=lo)return false;
    }
    const double top=pose.position[1]+hi;
    if(!(lo> -200 && hi<200 && top+.025>anchor.center.y && top<=tip.y+.015))return false;
    anchor.center.y=top+.025;
    anchor.sx=clamp(sx,-5,5);anchor.sz=clamp(sz,-5,5);
    // Keep the outline around a chisel in light contact with stone. Dirt
    // burial and the game's bucket cutting signal have already been checked.
    anchor.gap=fmax(.04,tip.y-anchor.center.y);
    anchor.rock=true;
    return true;
}

// Refresh a bounded set of nearby bodies. Keep offsets and generation IDs,
// never references into the rock array. A moving tip intersects cached poses
// at its current X/Z even on frames between physics samples.
struct RockSurface {
    static constexpr unsigned batch=96,limit=12,stride=0x480;
    struct Candidate {unsigned index;uint32_t id;float score;Pose pose;};
    Candidate nearBody[limit]{};
    unsigned used=0,cursor=0,count=0;
    uintptr_t scene=0,machine=0,first=0;
    uint64_t next=0;
    void update(Anchor& anchor,Position tip,uintptr_t site,const Attachment& a,uint64_t now,
                const Profile& p,BodyPose transform,uintptr_t variants){
        if(!anchor.machine || !transform || !p.rock.pose || !p.heldRocks || !variants)return;
        const auto& s=p.rock;
        const auto rocks=read<blade::Span>(site+p.f.rocks);
        unsigned n=0;
        if(!rocks.size(stride,65536,n) || !n){used=count=0;return;}
        const auto world=read<uintptr_t>(site+p.f.world);
        if(world<65536 || world>0x7fffffff0000ULL || (world&7))return;
        const auto system=read<uintptr_t>(world+0x38);
        if(system<65536 || system>0x7fffffff0000ULL || (system&7))return;
        if(scene!=site || machine!=anchor.machine){
            machine=anchor.machine;scene=site;used=cursor=0;next=0;
        }
        // Fragment creation can resize the list repeatedly. Revalidate
        // prior indices as hints without restarting every scan at zero.
        if(first!=rocks.first || count!=n){
            first=rocks.first;count=n;cursor%=n;next=0;
        }
        if(now>=next){
            next=now+50;
            unsigned retained[limit]{},old=used;
            for(unsigned i=0;i<old;++i)retained[i]=nearBody[i].index;
            used=0;
            const auto consider=[&](unsigned index){
                const auto rock=first+stride*index;
                const uint32_t id=read<uint32_t>(rock);
                if((id&0x7fffffu)>=65536)return;
                const auto half=read<Vec>(rock+s.half);
                if(!(half.valid() && half.x>0 && half.y>0 && half.z>0))return;
                alignas(32) Pose pose{};
                if(transform(&pose,site+s.physics,id)!=&pose)return;
                const double dx=tip.x-pose.position[0],dz=tip.z-pose.position[2];
                const float reach=sqrtf(half.dot(half));
                const double sq=dx*dx+dz*dz;
                if(!(sq<=(reach+1.)*(reach+1.) && pose.position[1]+reach>=anchor.center.y-.03 &&
                     pose.position[1]-reach<=tip.y+.02 &&
                     fabsf(pose.x.dot(pose.x)-1)<.02f && fabsf(pose.y.dot(pose.y)-1)<.02f &&
                     fabsf(pose.z.dot(pose.z)-1)<.02f && fabsf(pose.x.cross(pose.y).dot(pose.z)-1)<.02f))return;
                const float score=float(sq)/(half.dot(half)+.001f);
                unsigned slot=used;
                if(used<limit)++used;
                else{
                    slot=0;
                    for(unsigned j=1;j<used;++j)if(nearBody[j].score>nearBody[slot].score)slot=j;
                    if(nearBody[slot].score<=score)return;
                }
                nearBody[slot]={index,id,score,pose};
            };
            // Recheck previous candidates outside this slice, including
            // stationary rocks. Visiting new entries never evicts a closer hit.
            const unsigned take=n<batch?n:batch;
            for(unsigned i=0;i<old;++i)
                if(retained[i]<n && (retained[i]+n-cursor)%n>=take)consider(retained[i]);
            for(unsigned i=0;i<take;++i)consider((cursor+i)%n);
            cursor=(cursor+take)%n;
        }
        if(!used)return;
        // Skip the rocks currently held in this claw.
        blade::Span joints{};unsigned nj=0;uint32_t rotor=0;
        if(a.kind==Kind::Claw && a.tool && read<uintptr_t>(a.tool+p.f.grip)){
            rotor=read<uint32_t>(a.tool+p.f.rotor);
            joints=read<blade::Span>(world+p.f.joints);
            if(!joints.size(0x30,4096,nj))return;
        }
        unsigned carried=0;
        for(unsigned j=0;j<nj;++j){
            const uintptr_t joint=joints.first+j*0x30;
            if(read<uint32_t>(joint)!=rotor)continue;
            const auto id=read<uint32_t>(joint+4);
            for(unsigned i=0;i<used;++i)if(nearBody[i].id==id)carried|=1u<<i;
        }
        for(unsigned i=0;i<used;++i){
            if(carried&(1u<<i))continue;
            const auto& c=nearBody[i];
            const auto rock=first+stride*c.index;
            if(read<uint32_t>(rock)!=c.id){next=0;continue;}
            const auto points=read<blade::Span>(rock+s.points);
            const bool custom=points.first!=points.end;
            const auto hull=custom?rock+s.planes:variants+24*(read<uint32_t>(rock+s.variant)%5);
            const auto scale=custom?Vec{1,1,1}:read<Vec>(rock+s.half);
            rockTop(anchor,tip,c.pose,scale,read<blade::Span>(hull));
        }
    }
};
}
