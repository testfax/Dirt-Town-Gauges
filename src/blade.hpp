#pragma once
#include "dozer_probe.hpp"
#include "display.hpp"

namespace bucket::blade {
// Engine and tracks need just a few reads. Dirt counting has a separate
// lower cadence, a hard visit cap and a time target checked between groups.
constexpr uint32_t batch=2048, chunk=256, intervalMs=100, loadIntervalMs=200;
constexpr uint32_t sliceMicros=50;

struct Result {
    uintptr_t machine=0;
    int engine=-1,hundredths=-1,slip=-1;
};
// The dozer reports engine_load as zero through much of normal travel.
// Its "push" diagnostic tracks the fraction of available drive effort on
// the more heavily loaded track. Only effort in the commanded direction
// counts. Braking or rolling without a command cannot create drive load.
inline float trackEffort(uintptr_t track){
    const float command=read<float>(track+layout.dozer.f.command);
    const float limit=read<float>(track+layout.dozer.f.limit);
    const float force=read<float>(track+layout.dozer.f.force);
    if(!isfinite(command) || !isfinite(force) || !isfinite(limit) || limit<=0 ||
       command==0 || (command>0 ? force<=0 : force>=0))return 0;
    return clamp(fabsf(force)/fmaxf(1.f,limit),0,1);
}
inline float driveEffort(uintptr_t m){
    const auto first=read<uintptr_t>(m+layout.dozer.f.tracks),end=read<uintptr_t>(m+layout.dozer.f.tracks+8);
    const unsigned stride=layout.dozer.f.stride;
    if(first<0x10000 || (first&3) || end>0x7fffffffffffULL || end<first ||
       end-first!=2*stride)return 0;
    return fmaxf(trackEffort(first),trackEffort(first+stride));
}
inline int enginePercent(uintptr_t m,const Profile& p){
    if(!p.engine || !m)return -1;
    if(read<uint8_t>(m+layout.dozer.f.disabled))return 0;
    auto power=read<uintptr_t>(m+layout.dozer.f.engine);
    if(!power)return 0;
    if(power<0x10000 || power>0x7ffffffffffcULL || (power&3))return -1;
    const float load=read<float>(power);
    if(!(load>=0 && load<=1.01f))return -1;
    // Use the larger signal. They describe overlapping work and adding
    // them would double-count a push. Keep a genuine light pull visible.
    const float push=p.effort ? driveEffort(m) : 0.f;
    const int percent=int(100.f*fmaxf(clamp(load,0,1),push)+.5f);
    return percent==0 && push>=.001f ? 1 : percent;
}
// Estimate longitudinal slip at the center of the machine. Signed speeds
// work in reverse too. Suppress stationary noise and counter-rotation.
// A rollback against the drive direction counts as complete slip.
inline int slipPercent(float speed,float left,float right){
    if(!(fabsf(speed)<100 && fabsf(left)<100 && fabsf(right)<100))return -1;
    if((left>.03f && right<-.03f) || (right>.03f && left<-.03f))return -1;
    const float tracks=(left+right)*.5f;
    if(fabsf(tracks)<.08f)return -1;
    return int(100.f*clamp(1.f-speed/tracks,0,1)+.5f);
}
struct Grain {Vec p;uint32_t material;float velocity[3];uint32_t active,reserved[3],flags;};
static_assert(sizeof(Grain)==48 && offsetof(Grain,flags)==44);
struct Span {
    uintptr_t first,end,capacity;
    bool size(unsigned stride,unsigned maximum,unsigned& n)const{
        if((first&3) || end<first || capacity<end || (end-first)%stride ||
           capacity-first>uintptr_t(maximum)*stride ||
           (first && (first<0x10000 || capacity>0x7fffffffffffULL)) || (!first && capacity))return false;
        n=unsigned((end-first)/stride);
        return true;
    }
};
struct Source {
    Frame blade;
    Span loose,materials;
    unsigned count=0,kinds=0;
    bool open(uintptr_t site,uintptr_t machine,const Profile& p){
        if(!p.grains || !p.materials || !layout.dozer.f.materialStride || !layout.dozer.f.volume)return false;
        auto q=read<Quat>(machine+layout.dozer.f.rotation);
        float norm=q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w;
        if(!(norm>.98f && norm<1.02f))return false;
        Vec center{float(read<double>(machine+layout.dozer.f.centre)),float(read<double>(machine+layout.dozer.f.centre+8)),
                   float(read<double>(machine+layout.dozer.f.centre+16))};
        if(!(center.dot(center)<1.e12f))return false;
        blade={rotate(q,{1,0,0}),rotate(q,{0,1,0}),rotate(q,{0,0,1}),center};
        loose=read<Span>(site+p.grains);
        materials=read<Span>(site+p.materials);
        return loose.size(sizeof(Grain),4194304,count) && materials.size(layout.dozer.f.materialStride,4096,kinds) && kinds;
    }
};
// Count connected bands of mobile and resting material at the blade. A
// detached pile further forward, dirt behind the blade and container grains
// should not contribute.
struct Load {
    float mass[8][6]{};
    bool add(const Grain& g,const Source& src){
        if(!g.active || (g.flags&0x04000000u))return true;
        Vec d=g.p-src.blade.t;
        if(!(d.dot(d)<10.f))return true;
        float x=d.dot(src.blade.x),y=d.dot(src.blade.y),z=d.dot(src.blade.z);
        if(!(x>=-2.04f && x<2.04f && y>=-.53f && y<1.14f && z>=-.14f && z<1.66f))return true;
        if(g.material>=src.kinds)return false;
        float density=read<float>(src.materials.first+g.material*layout.dozer.f.materialStride+layout.dozer.f.density);
        if(!(density>=0.f && density<=15000.f))return false;
        unsigned lane=unsigned((x+2.04f)/.51f),row=unsigned((z+.14f)/.30f);
        if(lane<8 && row<6)mass[lane][row]+=density*layout.dozer.f.volume;
        return true;
    }
    int result()const{
        float kg=0;
        for(const auto& lane:mass){
            // Allow a small separation due to the curvature of the face.
            if(!lane[0] && !lane[1])continue;
            kg+=lane[0]+lane[1];
            for(unsigned j=2;j<6 && lane[j]>0;j++)kg+=lane[j];
        }
        return kg>=0 && kg<99995.f?int(kg*.1f+.5f):-1;
    }
};
// The 23-by-23 square encloses the blade-oriented contact region at any
// yaw on the stock quarter-metre grid. Read just these cell heads, even if
// an entire site is active. Each link points to an earlier grain index.
struct Grid {
    static constexpr unsigned side=23,cells=side*side;
    int left=0,back=0;
    unsigned width=0,height=0;
    Span heads{},links{};
    bool open(uintptr_t site,const Source& s){
        auto mid=s.blade.point({0,.305f,.76f});
        return openAt(site,s.count,mid.x,mid.z);
    }
    bool openAt(uintptr_t site,unsigned count,float cx,float cz){
        float step=read<float>(site+layout.terrain.step);
        width=read<unsigned>(site+layout.terrain.size);height=read<unsigned>(site+layout.terrain.size+4);
        int ox=read<int>(site+layout.terrain.origin),oz=read<int>(site+layout.terrain.origin+4);
        if(!width || width>32768 || !height || height>32768 || !(step>=.225f && step<=1.f) ||
           ox < -10000000 || ox>10000000 || oz < -10000000 || oz>10000000)return false;
        left=int(floorf(cx/step))-ox-11;
        back=int(floorf(cz/step))-oz-11;
        heads=read<Span>(site+layout.terrain.heads);links=read<Span>(site+layout.terrain.links);
        unsigned n=0;
        return heads.size(4,1u<<30,n) && n>=width*height &&
               links.size(4,4194304,n) && n>=count;
    }
    int head(unsigned cell)const{
        unsigned x=unsigned(left+int(cell%side)),z=unsigned(back+int(cell/side));
        if(x>=width || z>=height)return -1;
        return read<int>(heads.first+4ull*(z*width+x));
    }
};
struct Sampler {
    Result value{};
    uintptr_t world=0;
    uint64_t nextLoad=0,nextDrive=0,started=0;
    unsigned cursor=0,limit=0;
    bool indexed=false;
    Load load{};
    Vec origin{},forward{};
    bool due(uintptr_t site,uintptr_t m,uint64_t now)const{
        return site!=world || m!=value.machine || cursor || now>=nextLoad || now>=nextDrive;
    }
    bool loadDue(uintptr_t site,uintptr_t m,uint64_t now)const{
        return m && site && (site!=world || m!=value.machine || cursor || now>=nextLoad);
    }
    // No game pointers from an old tick are dereferenced. Only a numeric
    // index and partial totals survive between slices. No catch-up loops.
    template<class Expired>
    unsigned update(uintptr_t site,uintptr_t m,const Profile& p,uint64_t now,Expired expired){
        if(!m || !site){
            if(world)*this={};
            return 0;
        }
        if(value.machine!=m || world!=site){*this={};value.machine=m;world=site;}
        if(now>=nextDrive){
            value.engine=enginePercent(m,p);
            value.slip=p.motion ? slipPercent(read<float>(m+layout.dozer.f.speed),
                read<float>(m+layout.dozer.f.sides),read<float>(m+layout.dozer.f.sides+4)) : -1;
            nextDrive=now+intervalMs;
        }
        if(!cursor && now<nextLoad)return 0;
        Source s{};
        if(!s.open(site,m,p)){
            value.hundredths=-1;cursor=0;nextLoad=now+loadIntervalMs;
            return 0;
        }
        Vec shift=s.blade.t-origin;
        if(cursor && (now-started>750 || shift.dot(shift)>4.f || s.blade.z.dot(forward)<.86f)){
            value.hundredths=-1;cursor=0;
        }
        if(!s.count){value.hundredths=0;cursor=0;nextLoad=now+loadIntervalMs;return 0;}
        Grid grid{};
        bool validGrid=grid.open(site,s);
        // A missing or malformed grid on a large site must never turn
        // into a scan of the whole site. Retry at the next load interval.
        if(!validGrid && s.count>batch){
            cursor=0;value.hundredths=-1;nextLoad=now+loadIntervalMs;
            return 0;
        }
        if(cursor && indexed!=validGrid)cursor=0;
        if(!cursor){
            started=now;origin=s.blade.t;forward=s.blade.z;
            load={};indexed=validGrid;
            limit=indexed?Grid::cells:s.count;nextLoad=now+loadIntervalMs;
        }
        unsigned visited=0;
        if(indexed){
            unsigned check=chunk;
            // A cell is indivisible. Reserve space for up to 256 entries.
            // A corrupt index, cycle or impossible column invalidates this
            // estimate without following any out-of-range pointer.
            while(cursor<limit && visited<=batch-chunk){
                int id=grid.head(cursor++);
                unsigned last=s.count,inCell=0;
                while(id!=-1){
                    if(unsigned(id)>=last || inCell==chunk ||
                       !load.add(read<Grain>(s.loose.first+sizeof(Grain)*unsigned(id)),s)){
                        cursor=0;value.hundredths=-1;nextLoad=now+loadIntervalMs;
                        return visited;
                    }
                    ++visited;++inCell;last=unsigned(id);
                    id=read<int>(grid.links.first+4ull*last);
                }
                if(visited>=check || !(cursor%128)){
                    if(expired())break;
                    check=visited+chunk;
                }
            }
            if(cursor>=limit){value.hundredths=load.result();cursor=0;}
            return visited;
        }
        // A new site can have particles before it has a populated grid.
        // Only small sites (at most one batch) reach this path.
        if(s.count<limit)limit=s.count;
        while(cursor<limit && visited<batch){
            unsigned end=cursor+chunk;
            if(end>limit)end=limit;
            for(;cursor<end;++cursor){
                ++visited;
                auto grain=read<Grain>(s.loose.first+sizeof(Grain)*cursor);
                if(!load.add(grain,s)){
                    cursor=0;value.hundredths=-1;nextLoad=now+loadIntervalMs;
                    return visited;
                }
            }
            if(cursor<limit && expired())break;
        }
        if(cursor>=limit){value.hundredths=load.result();cursor=0;}
        return visited;
    }
};
}
