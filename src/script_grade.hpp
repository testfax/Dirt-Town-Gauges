#pragma once
// Included inside scripted. Only observe the selected 9350, and only
// collect per-step ram feedback while the hydraulics page is visible.
using JointUpdate=void(*)(uintptr_t,uintptr_t,float);
void* oldUpdate=nullptr;
uintptr_t watch=0;
RamSample lastSample{};
void jointStep(uintptr_t m,uintptr_t context,float dt){
    auto original=(JointUpdate)oldUpdate;
    if(!m || __atomic_load_n(&watch,__ATOMIC_ACQUIRE)!=m){
        original(m,context,dt);return;
    }
    blade::Span joints{},state{},velocity{};
    unsigned count=0,n=0,v=0;
    float before[16]{},rate[16]{};
    bool valid=false,hasPump=dt>0 && dt<=1;
    float watts=0;
    __try {
        auto spec=read<uintptr_t>(m+0x12e8);
        if(spec>65536){
            joints=read<blade::Span>(spec+0x38);
            state=read<blade::Span>(m+0x1310);
            velocity=read<blade::Span>(m+0x1f60);
            valid=joints.size(224,16,count) && count && state.size(48,16,n) && n==count &&
                  velocity.size(4,16,v) && v==count;
            if(valid)for(unsigned i=0;i<count;++i){
                before[i]=read<float>(state.first+48*i+16);
                rate[i]=read<float>(velocity.first+4*i);
                if(!hasPump || !read<uint8_t>(joints.first+224*i+0xd0))continue;
                // Hinge or slider solver impulse, in the same signed
                // convention used by the stock excavator's pump.
                auto motor=read<uintptr_t>(state.first+48*i);
                if(!motor)motor=read<uintptr_t>(state.first+48*i+8);
                if(motor<65536 || motor>0x7ffffffff000ULL || (motor&7)){
                    hasPump=false;continue;
                }
                float power=read<float>(motor+0x33c)/dt*rate[i];
                if(!isfinite(power)){hasPump=false;continue;}
                watts+=fmaxf(0,power);
            }
        }
    } __except(EXCEPTION_EXECUTE_HANDLER){valid=false;}
    original(m,context,dt);
    if(!valid)return;
    RamSample sample{};
    __try {
        auto end=read<blade::Span>(m+0x1310);
        if(!end.size(48,16,n) || n!=count || end.first!=state.first)return;
        sample.machine=m;sample.count=n;sample.time=GetTickCount64();
        for(unsigned i=0;i<count;i++)
            sample.fraction[i]=kept(before[i],read<float>(end.first+48*i+16),rate[i],
                                    read<float>(joints.first+224*i+0x60),dt);
    } __except(EXCEPTION_EXECUTE_HANDLER){return;}
    AcquireSRWLockExclusive(&gate);
    float previous=lastSample.machine==m && sample.time-lastSample.time<=200?lastSample.flow:1.f;
    if(hasPump)sample.flow=pumpFlow(previous,watts,dt);
    lastSample=sample;
    ReleaseSRWLockExclusive(&gate);
}
using Area=int(*)(uintptr_t,uintptr_t,float,float);
using HeightAt=bool(*)(uintptr_t,uintptr_t,int,float,float,float*);
bool gradeLoaded=false;
inline int correction(float error,float reach){
    if(!isfinite(error) || fabsf(error)<=.02f || !(reach>1 && reach<30))return 0;
    // Rate is 12.3 deg/s at full demand. Ramp down near the selected line.
    return int(clamp(error*1.6f/(reach*.2146755f),-.55f,.55f)*1000.f);
}
void gradeTick(uintptr_t site,uintptr_t m,travel::Model& model,const Capture& cap,Display& d){
    d.grade={};
    if(!cap.mt.r9350 || !layout.native.area || !layout.native.sample || !cap.rig.has(ToolPart))return;
    auto tip=cap.rig.at(ToolPart,cap.mt.tip);
    float x=float(tip.x),z=float(tip.z);
    if(!isfinite(x) || !isfinite(z))return;
    auto& g=d.grade;
    auto spec=read<uintptr_t>(m+0x12e8);
    const bool enabled=gradeLoaded && spec>65536 && read<uint8_t>(spec+0xb40)==1;
    if(enabled){
        g.engaged=read<uint8_t>(m+0x5bc)==1;
        g.flat=g.engaged && read<uint8_t>(m+0x5c4)==1;
        g.group=read<int>(m+0x5dc);
        if(g.group< -2 || g.group>7)return;
        g.offset=read<float>(m+0x5d8);
        if(!(fabsf(g.offset)<=3.01f)){g={};return;}
        if(g.flat){
            g.datum=read<float>(m+0x5c0);
            if(!(fabsf(g.datum)<1e5f)){g={};return;}
        }
        if(g.engaged && !g.flat)g.area=read<int>(m+0x5c8);
    }
    if(g.area<0 || g.area>7)g.area=((Area)(game+layout.native.area))(site,m,x,z);
    if(g.area<0 || g.area>7)g.area=-1;
    if(!enabled || model.gradeRow<0 || !cap.rig.has(BoomPart) || !cap.rig.has(House) ||
       (!g.engaged && !__atomic_load_n(&model.gradeDown,__ATOMIC_ACQUIRE)))return;
    float y=0;
    if(!((HeightAt)(game+layout.native.sample))(site,m,g.area,x,z,&y))return;
    auto shoulder=cap.rig.at(BoomPart);
    const auto& f=cap.rig.pose[House].z;
    float reach=float((tip.x-shoulder.x)*f.x+(tip.z-shoulder.z)*f.z);
    int value=correction(y+g.offset-float(tip.y),reach);
    __atomic_store_n(&model.momentary,unsigned(!g.engaged),__ATOMIC_RELEASE);
    __atomic_store_n(&model.assist,value,__ATOMIC_RELEASE);
}
