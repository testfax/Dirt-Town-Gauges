#pragma once
#include "script_screen.hpp"
namespace bucket::cabcopy {
// Never interpret a format 2 object as a native excavator. These tables
// are accessed only for the machine that submitted the matching cab.
// Same fraction of requested travel kept as the stock rams_kept path.
// Use the target before and after the joint update in a single physics step.
// Never divide a frame-to-frame visual angle by an unrelated input sample.
inline float kept(float before,float after,float rate,float maximum,float dt){
    if(!isfinite(before) || !isfinite(after) || !isfinite(rate) ||
       !(dt>0 && dt<=1) || !(maximum>0 && maximum<100))return -1;
    if(fabsf(rate)<=maximum*.1f || rate*dt==0)return 1;
    return clamp((after-before)/(rate*dt),0,1);
}
// Vanilla pump flow is a smoothed fraction of available output. The
// format 2 "flow" channel instead sums lever activity and reads zero at
// idle. Use the motor impulses and asked joint rates from the same step.
// The supplied 9350 has one engine-driven pump and no separate power cap.
// Its engine is rated at 2 MW and the original response time is 0.5 s.
inline float pumpFlow(float previous,float watts,float dt){
    if(!(watts>=0 && isfinite(watts) && dt>0 && dt<=1))return -1;
    constexpr float available=2000000.f,seconds=.5f;
    float target=watts>available?available/watts:1.f;
    if(!(previous>=0 && previous<=1))previous=1.f;
    return previous+(target-previous)*dt/fmaxf(dt,seconds);
}
struct RamSample {
    uintptr_t machine=0;
    uint64_t time=0;
    unsigned count=0;
    float fraction[16]{};
    float flow=-1;
};
inline void hydraulics(uintptr_t m,Readings& out,const RamSample* response=nullptr){
    if(!layout.scriptRams || !m)return;
    auto spec=read<uintptr_t>(m+0x12e8);
    if(spec<65536 || spec>0x7ffffffff000ULL || (spec&7))return;
    auto joints=read<blade::Span>(spec+0x38);
    auto values=read<blade::Span>(m+0x1d28);
    unsigned n=0,nv=0;
    if(!joints.size(224,128,n) || !values.size(4,128,nv) || n!=nv || !n)return;
    constexpr const char* ids[]={"slew","boom","stick","bucket","thumb"};
    for(unsigned i=0;i<n;++i){
        auto j=joints.first+224*i;
        if(!read<uint8_t>(j+0xd0))continue;
        auto name=read<ItemId>(j+0x68);
        if(!name.text || name.n<4 || name.n>16)continue;
        for(unsigned k=0;k<5;k++){
            size_t len=strlen(ids[k]);
            if((name.n!=len && name.n!=len+4) || memcmp(name.text,ids[k],len) ||
               (name.n>len && memcmp(name.text+len,"_ram",4)))continue;
            if(!response)out.hydraulic[k]=percent(read<float>(values.first+4*i));
            else if(response->machine==m && response->count==n && i<16)
                out.hydraulic[k]=percent(response->fraction[i]);
        }
    }
    if(response){
        if(response->machine==m && response->count==n)out.hydraulic[Pump]=percent(response->flow);
        return;
    }
    // The game's shared pump channel is total requested flow, clamped
    // to unity. The next channel is load, not a pressure sensor.
    if(layout.scriptFlow){
        int index=read<int>(spec+0x968);
        auto channels=read<blade::Span>(m+0x13a8);
        unsigned count=0;
        if(index>=0 && channels.size(4,4096,count) && unsigned(index)+1<count){
            float flow=read<float>(channels.first+4*unsigned(index));
            out.hydraulic[Pump]=percent(flow);
        }
    }
}
inline Vec local(const Pose& pose,Position p){
    Vec d{float(p.x-pose.position[0]),float(p.y-pose.position[1]),float(p.z-pose.position[2])};
    return {d.dot(pose.x),d.dot(pose.y),d.dot(pose.z)};
}
inline bool onPlate(Vec p){
    // Final flat shell segment in the R 9350's bucket frame. Trim both
    // ends and the side walls to exclude the curved back and all teeth.
    float y=p.y-1.00659f,z=p.z-2.93946f;
    float along=-y*.9175f+z*.3978f;
    float normal=y*.3978f+z*.9175f;
    return fabsf(p.x)<1.38f && along>.08f && along<1.58f && fabsf(normal)<.135f;
}
inline int floorReading(uintptr_t site,uintptr_t m,const Rig& rig,const SoilGrid& grid){
    const auto& p=layout.excavator.page;
    if(!layout.scriptBodies || !p.contacts || !rig.has(ToolPart))return -1;
    auto bodies=read<blade::Span>(m+0x12f8);
    unsigned total=0,count=0,slots=0;
    if(!bodies.size(224,128,total) || total!=5)return -1;
    uint32_t id=read<uint32_t>(bodies.first+224*4);
    if(!id || id==UINT32_MAX)return -1;
    auto contacts=read<blade::Span>(site+p.contacts);
    if(!contacts.size(sizeof(SoilGrid::Contact),65536,count) || count>4096)return -1;
    blade::Span fields{};
    if(p.fields){
        fields=read<blade::Span>(site+p.fields);
        if(!fields.size(1,0x800000,slots))slots=0;
    }
    SoilGrid::Average avg{};
    for(unsigned i=0;i<count && avg.n<32;i++){
        uintptr_t ptr=contacts.first+i*sizeof(SoilGrid::Contact);
        if(read<uint32_t>(ptr)!=id)continue;
        auto c=read<SoilGrid::Contact>(ptr);
        if(c.ignored || !(c.impulse>0 && c.impulse<1.e6f) ||
           !(c.normal.y>=0 && fabsf(c.normal.dot(c.normal)-1)<.02f))continue;
        auto slot=c.other&0x7fffffu;
        if(c.other!=UINT32_MAX && (!c.other || slot>=slots || read<uint8_t>(fields.first+slot)))continue;
        if(onPlate(local(rig.pose[ToolPart],c.point)))grid.add(avg,c.point.x,c.point.z);
    }
    return avg.result();
}
inline void tracks(const Rig& rig,const SoilGrid& grid,Readings& out){
    if(!rig.has(Base))return;
    for(unsigned side=0;side<2;side++){
        SoilGrid::Average avg{};
        for(int i=-3;i<=3;++i){
            auto v=rig.at(Base,{side?-2.78709f:2.78709f,0,1.43762f*i});
            grid.add(avg,v.x,v.z);
        }
        out.soil[side]=avg.result();
    }
}
// Bound the payload estimate to the physical cavity. The stock payload
// field does not exist on this machine. Do not count material beyond
// the lip or in the bank outside the curved shell.
inline bool inside(Vec p){
    if(!(fabsf(p.x)<1.405f && p.z>.04739f && p.z<3.60193f && p.y<2.24f &&
         p.y>.21327f-.20667f*(p.z-.04739f)))return false;
    for(unsigned i=1;i<sizeof shell/sizeof *shell;++i){
        auto a=shell[i-1],b=shell[i];
        if(p.z<=b.x)return (p.y-a.y)*(b.x-a.x)<(p.z-a.x)*(b.y-a.y);
    }
    return false;
}
struct Payload {
    uint64_t due=0,start=0;
    unsigned cursor=0;
    int last=-1;
    double kg=0;
    int sample(uintptr_t site,const Rig& rig,uint64_t now){
        if(!cursor && now<due)return last;
        const auto& p=layout.dozer;
        auto& f=p.f;
        if(!p.grains || !p.materials || !f.volume || !f.materialStride ||
           !layout.terrain.heads || !layout.terrain.links || !rig.has(ToolPart))return -1;
        auto loose=read<blade::Span>(site+p.grains),mats=read<blade::Span>(site+p.materials);
        unsigned n=0,kinds=0;
        if(!loose.size(sizeof(blade::Grain),4194304,n) || !mats.size(f.materialStride,4096,kinds) || !kinds)return -1;
        if(!n){cursor=0;due=now+200;return last=0;}
        auto mid=rig.at(ToolPart,{0,.85f,1.77f});
        blade::Grid grid{};
        if(!grid.openAt(site,n,float(mid.x),float(mid.z)))return -1;
        if(!cursor || now-start>500){kg=0;start=now;cursor=0;}
        unsigned visits=0;
        while(cursor<blade::Grid::cells && visits<=1792){
            unsigned prev=n,cellCount=0;
            for(int i=grid.head(cursor++);i!=-1;){
                if(unsigned(i)>=prev || ++cellCount>256){cursor=0;due=now+200;return last=-1;}
                prev=unsigned(i);++visits;
                auto g=read<blade::Grain>(loose.first+prev*sizeof(blade::Grain));
                if(g.active && !(g.flags&0x04000000u) && g.material<kinds &&
                   inside(local(rig.pose[ToolPart],{g.p.x,g.p.y,g.p.z}))){
                    float density=read<float>(mats.first+g.material*f.materialStride+f.density);
                    if(density>=0 && density<=15000)kg+=density*f.volume;
                }
                i=read<int>(grid.links.first+4ull*prev);
            }
        }
        if(cursor==blade::Grid::cells){last=tonnes(kg);cursor=0;due=now+200;}
        return last;
    }
};
}
