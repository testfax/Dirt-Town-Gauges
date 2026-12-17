#pragma once
#include "excavator.hpp"
namespace bucket::hauler {
struct Readout {
    float speed=0,tip=0,kg=-1,front=0,rear=0,volume=-1,free=-1;
    float left=-1,frontAxle=-1,steer=0,km=0,tonnes=0,hourly=0,rate=0;
    float targetRate=0; // zero hides the Auto Dump strip
    bool turning=false;
    excavator::Alert alert=excavator::Alert::Normal;
};
struct XYZ { double x,y,z; };
inline Vec difference(XYZ a,XYZ b){
    return {float(a.x-b.x),float(a.y-b.y),float(a.z-b.z)};
}
// Integrate horizontal slices up to the rails. This is struck capacity,
// independent of a material's bulk density and of any heap above the sides.
struct Box {
    float floorHalf,railHalf,floor,knee,rail,front,chute,lip,rise,lean;
    float capacity()const{
        float h=rail-floor;
        if(!(floorHalf>.2f && floorHalf<6 && railHalf>.2f && railHalf<6 &&
             h>.1f && h<8 && knee>=floor && knee<=rail && front>chute &&
             front-chute<20 && fabsf(chute-lip)<6 && fabsf(rise)<6 && fabsf(lean)<75))return -1;
        float slope=tanf(lean*rad),volume=0;
        for(unsigned i=0;i<32;i++){
            float y=h*(float(i)+.5f)/32;
            float flare=fminf(1,y/fmaxf(.001f,knee-floor));
            float width=2*(floorHalf+(railHalf-floorHalf)*flare);
            float length=front-chute+(chute-lip)*fminf(1,y/fmaxf(.001f,rise))+slope*y;
            volume+=length*width;
        }
        return volume*h/32;
    }
};
// Stored material matches the record_m3 diagnostic. It excludes grains
// still in motion and grains that have yet to enter the bed record.
inline float recorded(uintptr_t site,int index){
    unsigned n=0,k=0;
    if(index<0)return -1;
    auto bins=read<blade::Span>(site+layout.hauler.f.bins);
    if(!bins.size(layout.hauler.f.stride,65536,n) || unsigned(index)>=n)return -1;
    auto r=bins.first+size_t(index)*layout.hauler.f.stride+layout.hauler.f.record;
    auto cells=read<blade::Span>(r+0x20),extra=read<blade::Span>(r+layout.hauler.f.extras);
    if(!cells.size(32,65536,n) || !extra.size(8,65536,k) || n+k>8192)return -1;
    float area=read<float>(r+16)*read<float>(r+20);
    if(n && !(area>0 && area<100))return -1;
    double height=0,added=0;
    for(auto a=cells.first;a<cells.end;a+=32){
        height+=read<float>(a+16);height+=read<float>(a+20);
        height+=read<float>(a+24);height+=read<float>(a+28);
    }
    for(auto a=extra.first;a<extra.end;a+=8)added+=read<double>(a);
    double v=(n?height*area:0)+added;
    return v>=-.00001 && v<2000?fmaxf(0,float(v)):-1;
}
// Dirt Town already maintains counts by container and material. Only
// read the selected row. Each count has the same volume regardless of
// density. The game bills the stored record and these grains separately.
inline float contents(uintptr_t site,int index){
    const auto& h=layout.hauler.f;
    if(!site || index<0 || !h.counts || !h.materials || !h.materialStride || !(h.grainM3>0))return -1;
    float stored=recorded(site,index);
    if(stored<0)return -1;
    auto counters=read<blade::Span>(site+h.counts);
    auto materials=read<blade::Span>(site+h.materials);
    unsigned n=0,kinds=0;
    if(!counters.size(sizeof(uint32_t),65536*countersPerBed,n) || n%countersPerBed ||
       !materials.size(h.materialStride,4096,kinds) || !kinds)return -1;
    // When no row has been allocated the native query contributes zero.
    // A positive payload with no measurable volume is handled by the caller.
    if(unsigned(index)>=n/countersPerBed)return stored;
    auto base=counters.first+size_t(index)*countersPerBed*sizeof(uint32_t);
    uint64_t count=0;
    for(unsigned i=0;i<kinds && i<countersPerBed;++i)count+=read<uint32_t>(base+i*sizeof(uint32_t));
    double total=stored+count*h.grainM3;
    return total>=0 && total<2000?float(total):-1;
}
// Pair each axle by its actual wheel centres. Determine lateral direction
// separately for cab and bogie so steering cannot exchange sides. Stock
// haulers use +Z forward, +X left. Cache the verified mapping per body.
struct Wheels {
    unsigned leftMask=0;
    bool locate(uintptr_t m){
        auto positions=read<blade::Span>(m+layout.hauler.f.position);
        unsigned n=0;
        if(!positions.size(sizeof(Pose),64,n) || n!=6)return false;
        unsigned mask=0;
        for(unsigned i=0;i<6;i+=2){
            auto v=positions.first+i*sizeof(Pose)+0x40;
            Vec delta=difference(read<XYZ>(v),read<XYZ>(v+sizeof(Pose)));
            Vec axis=read<Vec>(m+(i?layout.hauler.f.rear:layout.hauler.f.front));
            float side=delta.dot(axis);
            if(!(fabsf(side)>.6f && fabsf(side)<8 && side*side>.8f*delta.dot(delta)))return false;
            mask|=1u<<(i+(side<0));
        }
        leftMask=mask;
        return true;
    }
    void weigh(uintptr_t m,Readout& out){
        auto loads=read<blade::Span>(m+layout.hauler.f.forces);
        unsigned n=0;
        if(!loads.size(4,64,n) || n!=6)return;
        float all=0,left=0,front=0;
        for(unsigned i=0;i<6;i++){
            float f=read<float>(loads.first+4*i);
            if(!(f>=0 && f<1e8f))return;
            all+=f;
            if(i<2)front+=f;
            if(leftMask&(1u<<i))left+=f;
        }
        if(all>100){
            if(leftMask)out.left=100*left/all;
            out.frontAxle=100*front/all;
        }
    }
};
struct Trip {
    uintptr_t machine=0,spec=0;
    unsigned body=0;
    uint64_t last=0,nextVolume=0;
    XYZ previous{};
    double metres=0,seconds=0,delivered=0;
    float minKg=-1,baseKg=-1,capacity=-1,volume=-1,limit=0;
    int bedIndex=-1;
    bool wasEmpty=false;
    bool raised=false,turning=false;
    Wheels wheels{};
    excavator::Alert alert=excavator::Alert::Normal;
    struct Mark { uint64_t ms; double tonnes; } marks[12]{};
    unsigned cursor=0;
    void advance(Readout& v,XYZ pos,uint64_t now,bool continuous){
        uint64_t elapsed=now-last;
        bool joined=continuous && last && elapsed && elapsed<=500;
        Vec d=difference(pos,previous);
        float dist=sqrtf(d.dot(d));
        if(joined){
            seconds+=elapsed*.001;
            if(!(dist<=.5f+.065f*elapsed))joined=false; // reset, teleport or reload
            else if(dist>.00004f*elapsed && v.speed>.12f)metres+=dist;
        }
        v.rate=0;
        if(!joined || v.kg<0){
            if(raised)delivered+=double(baseKg-minKg)*.001;
            raised=false;minKg=baseKg=-1;
            for(auto& mark:marks)mark={};
        }
        // Once tipping starts, count net loss. A short rebound in the payload
        // sensor must never count an already weighed bucket a second time.
        if(v.kg>=0){
            if(!raised && v.tip>=4){
                raised=true;
                if(baseKg<0)baseKg=v.kg;
                minKg=baseKg;
            }
            if(raised && v.kg<minKg){
                minKg=v.kg;
                if(minKg<.5f)minKg=0;
            }
            if(raised && v.tip<2.75f){
                delivered+=double(baseKg-minKg)*.001;
                raised=false;
            }
            if(!raised)baseKg=v.kg;
        }
        double total=delivered+(raised?double(baseKg-minKg)*.001:0);
        v.tonnes=float(total);v.km=float(metres*.001);
        v.hourly=seconds>0?float(3600*total/seconds):0;
        uint64_t span=0;
        for(const auto& mark:marks){
            uint64_t dt=now-mark.ms;
            if(mark.ms && dt>=100 && dt<=650 && dt>span){
                span=dt;
                v.rate=float(1000*(total-mark.tonnes)/dt);
            }
        }
        marks[cursor]={now,total};cursor=(cursor+1)%12;
        previous=pos;last=now;
    }
    void alarms(Readout& v,float pitch,bool inverted){
        float worst=fmaxf(fabsf(v.front),fabsf(v.rear));
        float tilt=fmaxf(worst,fabsf(pitch));
        float penalty=clamp((v.tip-8)*.18f,0,8);
        if(v.left>=0 && fabsf(v.left-50)>40)penalty+=4;
        v.alert=alert=excavator::warning(inverted?180.f:fminf(180,tilt+penalty),alert);
        v.turning=turning=limit>0 && fabsf(v.steer)>=limit*(turning?.78f:.85f);
    }
};
constexpr unsigned sampleMs=50,volumeMs=250;
struct Fleet {
    Trip trips[16]{};
    uintptr_t world=0,active=0;
    unsigned tick=0;
    uint64_t next=0;
    Trip& select(uintptr_t m,unsigned body){
        Trip *use=trips;
        for(auto& t:trips){
            if(t.machine==m && t.body==body)return t;
            if(t.last<use->last)use=&t;
        }
        *use={};use->machine=m;use->body=body;
        return *use;
    }
    bool update(uintptr_t site,uintptr_t m,uint64_t now,const Profile& profile,Readout& v){
        if(!m){bool was=active!=0;active=0;return was;}
        unsigned step=read<unsigned>(site+layout.hauler.f.time);
        if(world!=site || step<tick){
            for(auto& t:trips)t={};
            world=site;active=0;
        }
        tick=step;
        if(active==m && now<next)return false;
        auto& t=select(m,read<unsigned>(m+layout.hauler.f.body));
        auto spec=read<uintptr_t>(m+layout.hauler.f.spec);
        if(spec<=65535 || spec>=0x7ffffffff000ULL){
            t.capacity=-1;t.spec=0;t.limit=0;
        }else if(spec!=t.spec){
            t.nextVolume=0;
            t.capacity=layout.hauler.f.box?read<Box>(spec+layout.hauler.f.box).capacity():-1;
            float limit=read<float>(spec+layout.hauler.f.limit);
            t.limit=limit>=10 && limit<100?limit:0;
            t.spec=spec;
        }
        v.speed=fabsf(read<float>(m+layout.hauler.f.speed))*3.6f;
        v.tip=read<float>(m+layout.hauler.f.tip)/rad;
        v.kg=read<float>(m+layout.hauler.f.kg);
        v.front=read<float>(m+layout.hauler.f.roll);v.rear=read<float>(m+layout.hauler.f.roll+4);
        v.steer=read<float>(m+layout.hauler.f.steer)/rad;
        float pitch=read<float>(m+layout.hauler.f.pitch);
        auto pos=read<XYZ>(m+layout.hauler.f.front+offsetof(Pose,position));
        if(!(v.speed<500 && fabsf(v.tip)<110 && fabsf(v.steer)<181 &&
             fabsf(v.front)<=91 && fabsf(v.rear)<=91 && fabsf(pitch)<=91 &&
             fabs(pos.x)<1e9 && fabs(pos.y)<1e9 && fabs(pos.z)<1e9)){
            active=0;return true;
        }
        if(!(v.kg>=0 && v.kg<1e6f))v.kg=-1;
        const int index=profile.volume?read<int>(m+layout.hauler.f.index):-1;
        bool due=active!=m || now>=t.nextVolume || t.bedIndex!=index;
        if(due){
            if(profile.loads && !t.wheels.leftMask)t.wheels.locate(m);
            t.nextVolume=now+volumeMs;
            t.bedIndex=index;
        }
        // Clear an old reading immediately on the first empty sample,
        // even while the bed is raised and its record is still settling.
        bool empty=v.kg>=0 && v.kg<.5f;
        if(empty)t.volume=0;
        else if(!profile.volume || index<0)t.volume=-1;
        else if(due || t.wasEmpty){
            t.volume=contents(site,index);
            if(t.volume==0)t.volume=-1;
            t.nextVolume=now+volumeMs;
        }
        t.wasEmpty=empty;
        if(profile.loads)t.wheels.weigh(m,v);
        v.volume=t.volume;
        v.free=v.volume>=0 && t.capacity>0?fmaxf(0,t.capacity-v.volume):-1;
        t.alarms(v,pitch,read<float>(m+layout.hauler.f.front+offsetof(Pose,y)+4)<0 || read<float>(m+layout.hauler.f.rear+offsetof(Pose,y)+4)<0);
        t.advance(v,pos,now,active==m);
        active=m;next=now+sampleMs;
        return true;
    }
};
}
