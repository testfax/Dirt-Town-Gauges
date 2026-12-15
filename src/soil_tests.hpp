#pragma once
#include "bucket_rest.hpp"
#include "wheel_spread.hpp"
#include <assert.h>
#include <stdio.h>
#include <vector>
#include <math.h>

namespace checks {
namespace terrain {
using namespace bucket::soil;
template<typename T> void put(uintptr_t addr,T t){memcpy((void*)addr,&t,sizeof t);}
template<typename T> Vec vec(T* array,size_t n){
    return {uintptr_t(array),uintptr_t(array+n),uintptr_t(array+n)};
}
// Replay the 21 part reactions at F8 tick 41560. Frame and attachment
// sleep flags below are test inputs, not reconstructed Jolt state.
inline void checkRest(Layout l,RestLayout r){
    if(!r.ready()){
        l.machines=64;l.tick=100;l.speed=112;l.tread=116;
        r={1,2,3,128,160,192,224,256,272,280,288,312,344,376,380};
    }
    static BucketRest guard{};
    guard.reset();
    static uint32_t awake;
    static uintptr_t expected;
    auto active=[](uintptr_t physics,uint32_t body){
        assert(physics==expected);
        return body==awake;
    };
    awake=0;
    std::vector<uint64_t> site((r.groups+512)/8),vehicle((r.bucket+512)/8),attachment((r.body+512)/8);
    uintptr_t w=uintptr_t(site.data()),m=uintptr_t(vehicle.data()),tool=uintptr_t(attachment.data());
    expected=w+r.physics;
    uintptr_t machines[]={0,0,m,0,tool,0};
    Vec list=vec(machines+2,1);
    put(w+l.machines,vec(machines,6));put(w+r.excavators,uintptr_t(&list));
    int32_t owners[6]{};
    uint8_t resting[6]={0,0,1,0,1,0};
    put(w+r.resting,vec(resting,6));put(w+r.owners,vec(owners,6));
    put(w+r.local,0);put(w+r.seat,5);put(m+r.bucket,tool);put(tool+r.index,4);
    constexpr uint32_t id=8388627;
    put(tool+r.body,id);
    uint32_t targets[]={8388615,8388616,8388617,8388618,8388619,8388620,id};
    ReactionGroup groups[3]{};
    groups[0].body=8388610;groups[0].first=21;groups[0].recipients=vec(targets,1);
    groups[1].body=id;groups[1].recipients=vec(targets,7);
    groups[2].body=8388608;groups[2].independent=1;
    const Vec before=vec(groups,3);
    put(w+r.groups,before);
    constexpr Force captured[]={
        {0.000f,0.000f,0.000f},{0.000f,0.000f,0.000f},{0.732f,-9.668f,-0.278f},
        {0.000f,0.000f,0.000f},{12.627f,-2243.965f,670.532f},{187.529f,-706.685f,893.760f},
        {0.000f,0.000f,0.000f},{0.000f,0.000f,0.000f},{4.849f,0.176f,-1.055f},
        {206.631f,60.952f,-61.948f},{0.000f,0.000f,0.000f},{86.953f,29.839f,-15.029f},
        {0.366f,-9.243f,-0.908f},{-188.188f,23.613f,19.102f},{0.000f,0.000f,0.000f},
        {-121.699f,23.599f,-10.591f},{-63.354f,-132.510f,-433.667f},{-52.383f,-156.094f,-460.547f},
        {4.878f,-60.234f,-208.184f},{4.731f,-67.383f,-227.900f},{-68.496f,-148.623f,-328.213f}
    };
    Part parts[22]{};Reaction loads[22]{};
    for(unsigned i=0;i<21;i++){
        parts[i].body=id;parts[i].index=i;
        loads[i].a=captured[i];
    }
    parts[21].body=8388610;
    loads[21].a.y=7000.f;
    put(w+r.parts,vec(parts,22));put(w+r.forces,vec(loads,22));
    View<Part> pv{};View<Reaction> fv{};
    assert(pv.open(w+r.parts,64) && fv.open(w+r.forces,64));
    Force total{};
    assert(BucketRest::light(groups[1],pv,fv,total));
    assert(fabsf(total.y+3396.226f)<.01f);
    auto tick=[&](uint32_t t,bool skip,int session=1,int player=0){
        put(w+l.tick,t);
        assert(guard.prepare(w,l,r,active,session,player)==skip);
        auto view=fetch<Vec>(w+r.groups);
        if(skip){
            assert(guard.quiet==1 && guard.armed==1 && view.first!=before.first);
            auto data=(const ReactionGroup*)view.first;
            assert(!memcmp(&groups[0],data,sizeof groups[0]));
            assert(data[1].recipients.first==data[1].recipients.end && data[1].body==id);
            assert(!memcmp(&groups[2],data+2,sizeof groups[2]));
            assert(groups[1].recipients.end==uintptr_t(targets+7));
        }else assert(!memcmp(&view,&before,sizeof before));
        guard.restore();
        assert(!memcmp((void*)(w+r.groups),&before,sizeof before));
    };
    // A full second of rest, then a real wake and re-entry.
    for(unsigned i=0;i<60;i++)tick(41500+i,i>=stableTicks);
    for(auto body:targets){awake=body;tick(41560,false);}
    awake=0;tick(41560,true);
    put(w+r.seat,2);tick(41561,false);put(w+r.seat,5);tick(41562,false);
    uint32_t t=41563;
    auto arm=[&](){
        guard.reset();
        for(unsigned i=0;i<stableTicks;i++)tick(t++,false,0,-1);
        tick(t++,true,0,-1);
    };
    arm();resting[2]=0;tick(t++,false);resting[2]=1;
    arm();resting[4]=0;tick(t++,false);resting[4]=1;
    arm();put(m+l.tread,.2f);tick(t++,false);put(m+l.tread,0.f);
    arm();put(m+l.speed,.1f);tick(t++,false);put(m+l.speed,0.f);
    arm();tick(t++,false,1,1);
    arm();owners[2]=1;tick(t++,false);owners[2]=0;
    arm();owners[4]=2;tick(t++,false);owners[4]=0;
    arm();loads[4].b.y=-1650.f;tick(t++,false);loads[4].b.y=0;
    arm();loads[4].b.y=-9000.f;tick(t++,false);loads[4].b.y=0;
    arm();loads[4].b.x=2600.f;tick(t++,false);loads[4].b.x=0;
    arm();loads[4].b.x=NAN;tick(t++,false);loads[4].b.x=0;
    arm();put(m+r.bucket,uintptr_t(0));tick(t++,false);put(m+r.bucket,tool);
    arm();put(tool+r.body,id+1);tick(t++,false);put(tool+r.body,id);
    arm();put(tool+r.index,3);tick(t++,false);put(tool+r.index,4);
    arm();groups[1].independent=1;tick(t++,false);groups[1].independent=0;
    arm();groups[1].first=1;tick(t++,false);groups[1].first=0;
    arm();groups[1].recipients.end--;tick(t++,false);groups[1].recipients.end++;
    arm();put(w+r.forces,vec(loads,17));tick(t++,false);put(w+r.forces,vec(loads,22));
    arm();t+=2;tick(t++,false);tick(0,false);
    arm();assert(guard.prepare(w,l,r,active,1,0));
    Vec changed=vec(groups+1,2);put(w+r.groups,changed);guard.restore();
    assert(!memcmp((void*)(w+r.groups),&changed,sizeof changed));
    guard.reset();
    puts("PASS. F8 tick 41560. Sleeping bucket load, all linked wakes, driver, motion, impacts, ownership, restoration and invalid inputs.");
}
static float layers[8]{};
static uint32_t reads;
static const float* getCell(uintptr_t,uint32_t id){
    assert(id<512*512);
    reads++;
    return layers;
}
// Native allowance in whole grains for a quarter-metre cell. The game
// multiplies by the inverse cell area, then rounds capacity down.
inline int capacity(float top,float limit,int offered){
    if(limit>=1.e30f)return offered;
    constexpr float step=.00125f/(.25f*.25f);
    int n=int(floorf((limit-top)/step+.0001f));
    return n<0?0:n<offered?n:offered;
}
inline void run(Layout l={},Settlement path={}){
    static Guard g{};
    g.reset();reads=0;
    if(!l.ready()){
        l.machines=64;l.contacts=64;l.speed=112;l.tread=116;l.ground=256;
        l.poses=32;l.scale=320;l.originX=324;l.originZ=328;l.pressure=352;
        l.width=300;l.height=304;l.tick=340;l.tools=400;l.dirty=460;
    }
    if(!path.ready())path={1,2,3,4,l.tools+64,96,120};
    std::vector<uint64_t> site(path.queue/8+12),machine(l.tread/8+4),other(l.tread/8+4);
    uintptr_t w=uintptr_t(site.data()),m=uintptr_t(machine.data()),m2=uintptr_t(other.data());
    auto world=(uint8_t*)site.data();
    std::vector<float> limits(512*512,1.e30f);
    uintptr_t machines[]={0,m,m2};
    put(w+l.width,512);put(w+l.height,512);put(w+l.scale,.25f);
    Pair native[]={{8,30.75f},{258*512+279,29.95f}};
    Vec original=vec(native,2);
    put(w+l.pressure,original);
    Wheel four[4]{},one[1]{};
    put(m+l.poses,vec(four,4));put(m2+l.poses,vec(one,1));
    put(w+l.machines,vec(machines,3));put(w+l.tools,vec(limits.data(),limits.size()));
    // The raised-side F8 footprint was 11 x 4 cells. The final pressure
    // samples below are measurements. Acquisition on 30 m flat ground
    // and the deposit attempts are synthetic, not a recording of a tick.
    const float finalPress[44]={
        30.7637f,30.4504f,30.3807f,30.3851f,30.3753f,30.3692f,30.3700f,30.3832f,30.3497f,30.3662f,30.3316f,
        30.8066f,30.4925f,30.4237f,30.4280f,30.4181f,30.4121f,30.4129f,30.4259f,30.3925f,30.4089f,30.3743f,
        30.8495f,30.5346f,30.4666f,30.4710f,30.4610f,30.4550f,30.4558f,30.4687f,30.4352f,30.4517f,30.4170f,
        30.8924f,30.5767f,30.5095f,30.5139f,30.5039f,30.4979f,30.4987f,30.5114f,30.4780f,30.4944f,30.4598f,
    };
    constexpr uint32_t first=258*512+279;
    Pair raised[44];
    for(unsigned i=0;i<44;i++)raised[i]={first+(i/11)*512+i%11,30.018f};
    Pair overlap[]={{first,30.04f},{first-1,30.5f},{first-2,29.5f},{512*512,30.f}};
    Vec wheels[]={vec(raised,22),vec(raised+22,22),vec(overlap,4),{}};
    put(m+l.contacts,vec(wheels,4));
    Pair separate[]={{first+100,30.03f}};
    Vec back[]={vec(separate,1)};
    put(m2+l.contacts,vec(back,1));
    put(m2+l.speed,.5f);
    layers[0]=29.f;layers[4]=.1f;layers[5]=.2f;layers[6]=.3f;layers[7]=.4f;
    auto prepare=[&](uint32_t tick){
        put(w+l.tick,tick);
        assert(g.prepare(w,l,getCell));
    };
    auto done=[&](){
        g.bank.finish();g.changes.undo();world[l.dirty]=0;
        assert(!memcmp(&original,(void*)(w+l.pressure),sizeof original));
    };
    auto merged=[&](uint32_t id){
        View<Pair> v{};
        assert(v.open(w+l.pressure,maxLimits+maxRefs));
        float value=1.e30f;
        for(unsigned i=0;i<v.size;i++){
            auto pair=v.get(i);
            if(pair.id==id && pair.limit<value)value=pair.limit;
        }
        return value;
    };
    for(unsigned i=0;i<stableTicks;i++){
        prepare(i);assert(!g.last().held && !g.changes.count);done();
    }
    prepare(stableTicks-1);
    assert(!g.last().held && !reads);done();
    prepare(stableTicks);
    assert(world[l.dirty] && g.last().held==44 && g.changes.source==w+l.pressure);
    assert(merged(first)==29.95f && merged(first+1)>=30.f && merged(first+1)<30.002f);
    assert(merged(8)==30.75f && merged(first-1)==1.e30f);
    assert(overlap[0].limit==30.04f && overlap[1].limit==30.5f);
    done();
    assert(raised[0].limit==30.018f && overlap[0].limit==30.04f);
    for(unsigned i=0;i<44;i++)raised[i].limit=finalPress[i];
    // Resistant to pressure increases. A more restrictive native cap wins.
    limits[first]=29.95f;
    unsigned attempts=0,unguarded=0;
    assert(capacity(30.f,30.02f,1)==1 && capacity(30.f,29.9f,1)==0);
    // At the edge, the stock neighbor remains eligible. When all candidates
    // are blocked, do not invent capacity in the protected sample.
    g.deposit(w,l);
    assert(capacity(30.f,limits[first+1],5)==0);
    assert(capacity(30.f,limits[first-1],5)==5);
    done();
    for(unsigned t=stableTicks+1;t<=stableTicks+300;t++){
        put(w+l.tick,t);
        g.deposit(w,l);
        assert(g.changes.count==43 && limits[first]==29.95f && limits[first-1]==1.e30f);
        for(Pair sample:raised){
            assert(limits[sample.id]<30.002f);
            assert(capacity(30.f,limits[sample.id],1)==0);
            unguarded+=capacity(30.f,sample.limit,1);
            attempts++;
        }
        done();assert(limits[first+1]==1.e30f && limits[first]==29.95f);
        world[l.dirty]=1;
        prepare(t);
        for(Pair sample:raised)assert(merged(sample.id)<30.002f);
        done();
        for(unsigned i=0;i<44;i++)assert(raised[i].limit==finalPress[i]);
    }
    assert(attempts==13200 && unguarded==13200 && reads<100);
    put(m+l.tread,-.3f);g.deposit(w,l);assert(!g.changes.count);
    prepare(316);assert(!g.last().held && world[l.dirty]);done();
    put(m+l.tread,0.f);put(m+l.speed,.04f);put(m2+l.speed,0.f);
    for(unsigned t=317;t<=332;t++){prepare(t);done();}
    assert(g.last().held==1);
    machines[2]=0;g.deposit(w,l);assert(!g.changes.count);
    machines[2]=m2;g.deposit(w,l);assert(g.changes.count==1);
    limits[first+100]=29.f;done();assert(limits[first+100]==29.f);
    put(w+l.tick,336u);g.deposit(w,l);assert(!g.changes.count);
    prepare(0);assert(!g.last().held && world[l.dirty]);done();
    put(m2+l.contacts,Vec{0x10000,0x10001,0x10001});
    assert(!g.prepare(w,l,getCell) && !g.changes.count);
    put(m2+l.contacts,vec(back,1));
    put(w+l.height,511u);assert(!g.prepare(w,l,getCell));
    put(w+l.height,512u);
    // A stationary machine with contacts that disappear, then return higher.
    // Baseline must survive even if the whole pressure list goes quiet.
    g.reset();put(m+l.speed,0.f);machines[2]=0;
    for(auto& p:raised)p.limit=30.02f;
    for(unsigned t=0;t<=stableTicks;t++){prepare(t);done();}
    assert(g.last().held==44);
    Vec saved[4];memcpy(saved,wheels,sizeof saved);memset(wheels,0,sizeof wheels);
    put(m+l.speed,.09f);
    for(unsigned t=16;t<=80;t++){
        world[l.dirty]=1;
        prepare(t);assert(g.last().held==44 && merged(first+1)<30.002f);done();
        g.deposit(w,l);assert(limits[first+1]<30.002f);done();
    }
    put(m+l.speed,0.f);layers[0]=29.4f;
    memcpy(wheels,saved,sizeof wheels);
    for(unsigned i=0;i<44;i++)raised[i].limit=finalPress[i];
    world[l.dirty]=1;prepare(81);assert(merged(first+1)<30.002f);done();
    // Removal, teleport and driving must also clear stale terrain limits.
    four[0].p.x=1.;
    g.deposit(w,l);assert(!g.changes.count);
    prepare(82);assert(!g.last().held && world[l.dirty]);done();
    g.reset();layers[0]=29.f;
    // Recreate two 7-roller tracks on level ground. All four sides,
    // corners and the open channel have to accept the first solid layer.
    Wheel rollers[14]{};
    Vec rails[14]{};
    put(m+l.poses,vec(rollers,14));put(m+l.contacts,vec(rails,14));
    auto orient=[&](double angle,double offset=0.){
        for(int i=0;i<14;++i){
            double x=(i%7-3)*.5,z=(i<7?-1.:1.);
            auto& r=rollers[i];
            r.basis[0]=float(-sin(angle));r.basis[2]=float(cos(angle));
            r.p={64.125+x*cos(angle)-z*sin(angle)+offset,30.45,64.125+z*cos(angle)+x*sin(angle),0};
        }
    };
    auto id=[](int x,int z){return uint32_t((256+z)*512+256+x);};
    auto held=[&](int x,int z){
        auto c=g.last().find(m,id(x,z));
        return c && c->held;
    };
    uint32_t tick=100;
    auto advance=[&](bool blend=true,bool damp=true,bool settle=true){
        put(w+l.tick,++tick);assert(g.prepare(w,l,getCell,blend,damp,settle));
    };
    auto park=[&](bool blend=true,bool damp=true,bool settle=true){
        g.reset();put(m+l.speed,0.f);put(m+l.tread,0.f);
        for(unsigned t=0;t<=stableTicks;t++){
            advance(blend,damp,settle);
            if(t<stableTicks)assert(!g.last().held);
            done();
        }
    };
    orient(0);
    // Even a native pressure sample beyond an end must not be frozen.
    Pair front[]={{id(7,4),30.f}};
    rails[0]=vec(front,1);park();rails[0]={};
    assert(g.last().held==78 && g.last().paired==1 && g.last().areaCount==2);
    world[l.dirty]=1;advance();
    assert(merged(id(6,4))<30.002f && merged(id(7,4))==1.e30f);
    done();
    g.deposit(w,l,true);
    for(int x=-10;x<=10;++x)for(int z=-8;z<=8;++z){
        bool under=abs(x)<=6 && abs(abs(z)-4)<=1;
        assert(held(x,z)==under);
        float h=limits[id(x,z)];
        assert(under?fabs(h-30.001f)<.00001f:h==1.e30f);
        assert(capacity(30.f,h,1)==int(!under));
    }
    done();
    assert(limits[id(0,4)]==1.e30f);
    // An inclined, banked track has a different height at each edge.
    Run sloped{};double left=0,right=0,sole=0;
    assert(sloped.setup({-1,1,0,0},{1,1.6,0,0},{.4,.4},{0,.6,.8,0}));
    assert(sloped.contains(sloped.a,sole));
    Point middle{sloped.a.x+1.,0,sloped.a.z,0};
    assert(sloped.contains({middle.x,0,middle.z+.16,0},left));
    assert(sloped.contains({middle.x,0,middle.z-.16,0},right));
    assert(fabs(left-right-.24)<.00001);
    assert(!sloped.contains({sloped.b.x+.001,0,sloped.b.z,0},sole));
    assert(!sloped.contains({middle.x,0,middle.z+.321,0},sole));
    assert(!sloped.contains({sloped.a.x-.001,0,sloped.a.z,0},sole));
    // Check both known data-accessor forms with a mock image. Simulate a
    // loaded 0.80 m tread at one side and a suspended tread on the other.
    auto savedLayout=l;
    std::vector<uint8_t> mock(1024);
    constexpr uintptr_t base=0x140000000ULL;
    l.image.bytes=mock.data();l.image.size=uint32_t(mock.size());l.image.base=base;
    l.image.text={64,384};l.image.rodata={512,1024};l.wheelDefaults=288;
    put(uintptr_t(mock.data()+512+0xd0),base+l.wheelDefaults);
    put(uintptr_t(mock.data()+512+0x28),base+80);
    uint32_t field=(l.tread+15)&~7u;
    put(m,base+512);
    uint8_t accessor[]={0x48,0x8d,0x81,0,0,0,0,0xc3};
    memcpy(mock.data()+80,accessor,sizeof accessor);
    put(uintptr_t(mock.data()+83),field);
    put(m+field,.45f);put(m+field+4,.80f);
    Size dimensions=Size::read(l,m);
    assert(fabs(dimensions.radius-.45)<1.e-5 && fabs(dimensions.halfWidth-.40)<1.e-5);
    mock[81]=0x8b;
    float spec[]={.45f,.8f};put(m+field,uintptr_t(spec));
    assert(Size::read(l,m).radius==dimensions.radius);
    mock[87]=0;assert(!Size::read(l,m).radius);mock[87]=0xc3;
    orient(0);
    for(int i=7;i<14;i++)rollers[i].p.y+=.40;
    park();g.deposit(w,l,true);
    assert(fabs(limits[id(0,-4)]-30.001f)<.00001f);
    assert(fabs(limits[id(0,4)]-30.40f)<.0001f);
    assert(limits[id(7,4)]==1.e30f && limits[id(0,2)]==1.e30f);
    done();l=savedLayout;put(m,uintptr_t(0));
    // Apply the capture's body rotation to synthetic 7-roller rows.
    const double qx=-.2765,qy=-.6683,qz=.0546,qw=.6884;
    Point axle{1-2*(qy*qy+qz*qz),2*(qx*qy+qw*qz),2*(qx*qz-qw*qy),0};
    Point axis{2*(qx*qz+qw*qy),2*(qy*qz-qw*qx),1-2*(qx*qx+qy*qy),0};
    for(int i=0;i<14;++i){
        auto& r=rollers[i];double u=i<7?-1.:1.,v=(i%7-3)*.5;
        r.basis[0]=float(axle.x);r.basis[1]=float(axle.y);r.basis[2]=float(axle.z);
        r.p={64+u*axle.x+v*axis.x,30+u*axle.y+v*axis.y,64+u*axle.z+v*axis.z,0};
    }
    Tracks rolled{};
    assert(rolled.fit({uintptr_t(rollers),14},dimensions) && rolled.count==2);
    for(unsigned i=0;i<2;++i){
        auto& r=rolled.run[i];
        assert(r.contains({r.a.x+.5*r.dx,0,r.a.z+.5*r.dz,0},sole));
        assert(!r.contains({r.a.x+1.001*r.dx,0,r.a.z+1.001*r.dz,0},sole));
    }
    for(auto& r:rollers)r.basis[1]=0;
    for(double angle:{.37,1.5707963267948966,2.4,3.141592653589793}){
        orient(angle);std::swap(rollers[1],rollers[13]);park();
        assert(g.last().held>40);
        for(int x=-10;x<=10;x++)for(int z=-10;z<=10;z++){
            double u=.25*(x*cos(angle)+z*sin(angle)),v=.25*(z*cos(angle)-x*sin(angle));
            if(fabs(u)>1.50001 || fabs(fabs(v)-1.)>.30001)assert(!held(x,z));
            if(fabs(u)<1.49999 && fabs(fabs(v)-1.)<.29999)assert(held(x,z));
        }
    }
    // Multiple independent roller rows, without slot or machine IDs.
    Wheel fourTracks[16]{};
    for(int i=0;i<16;++i){
        auto& r=fourTracks[i];r.basis[2]=1;
        r.p={double(i%4)*.4,4.,double(i/4)*1.5,0};
    }
    Tracks shape{};View<Wheel> fourRuns{uintptr_t(fourTracks),16};
    assert(shape.fit(fourRuns,{.2,.4}) && shape.count==4);
    fourTracks[3].p.x=NAN;assert(!shape.fit(fourRuns,{}));
    orient(0);park();
    put(m+l.tread,.2f);
    for(int i=1;i<=13;i++){
        orient(0,.25*i);advance();
        if(i<=12){
            assert(g.last().exits==1 && held(i-6,4) && !held(i-7,4));
            assert(!held(i+7,-4) && !held(i,0));
        }else assert(!g.last().held);
        done();
    }
    park();assert(held(13,4));
    orient(0,3.0);advance();done();assert(held(6,4) && !held(19,4));
    for(unsigned i=0;i<=stableTicks;i++){advance();done();}
    assert(g.last().stops[1].tracked && !g.last().stops[1].leaving);
    orient(0,10.);g.deposit(w,l,true);assert(!g.changes.count);done();
    advance();assert(!g.last().held);done();
    orient(0);park();
    machines[1]=0;g.deposit(w,l,true);assert(!g.changes.count);done();machines[1]=m;
    puts("PASS. Individual treads, 1 mm support, open perimeter and center gap, pitch, roll, rotation, four runs, departure and re-parking.");

    std::vector<float> a(512*512,1.e30f),b(512*512,1.e30f);
    put(w+path.limitA,vec(a.data(),a.size()));put(w+path.limitB,vec(b.data(),b.size()));
    // Query per-column solid layers without touching an actual game save.
    static float grid[512*512][8];
    auto local=[](uintptr_t,uint32_t cell){
        assert(cell<512*512);++reads;return (const float*)grid[cell];
    };
    for(auto& c:grid)c[0]=30.f;
    auto place=[&](std::vector<Request>& rows,bool spill=true){
        auto originalRows=rows;
        Vec list=vec(rows.data(),rows.size());put(w+path.queue,list);
        g.deposit(w,l,true);
        auto settle=[&](){return g.bank.settle(w,l,path,local,g.last(),g.valid,spill);};
        auto moved=settle();
        assert(!settle() && !memcmp(&list,(void*)(w+path.queue),sizeof list));
        unsigned seen=0;
        for(unsigned i=0;i<rows.size();++i){
            auto& q=rows[i];auto& prior=originalRows[i];
            if(q.id!=prior.id){
                ++seen;assert(q.id<limits.size() && limits[q.id]>grid[q.id][0]+.019f);
                assert(a[q.id]>grid[q.id][0]+.019f && b[q.id]>grid[q.id][0]+.019f);
                int x=abs(int(q.id%512)-int(prior.id%512)),z=abs(int(q.id/512)-int(prior.id/512));
                assert(x*x+z*z<=25);
            }
            prior.id=q.id;assert(!memcmp(&prior,&q,sizeof q));
        }
        assert(seen==moved);done();return moved;
    };
    auto load=[&](uint32_t cell,unsigned n,float y=31.5f){
        std::vector<Request> batch;
        for(unsigned i=0;i<n;++i)batch.push_back({cell,i+20,i%3,y,{1,2,3,4}});
        return batch;
    };
    // 68 requests model a 1.36 m column on this 25 cm grid. The F8
    // capture at tick 156795 has adjacent surfaces of 10.0384 and 8.6894.
    // Keep actual requests intact. Assume native acceptance only in this model.
    float worst=0;
    for(auto source:{id(7,4),id(-7,4),id(0,6),id(0,-6),id(0,2),id(0,-2)}){
        auto pile=load(source,68);
        auto changed=place(pile);
        assert(changed && changed<68);
        for(auto& q:pile)grid[q.id][0]+=.02f;
        assert(grid[source][0]>30.f);
        for(int x=-12;x<=12;x++)for(int z=-12;z<=12;z++){
            auto cell=id(x,z);auto h=grid[cell][0];
            if(held(x,z))assert(h==30.f);
            worst=fmaxf(worst,fmaxf(fabsf(h-grid[cell+1][0]),fabsf(h-grid[cell+512][0])));
        }
        for(auto& q:pile)grid[q.id][0]=30.f;
    }
    printf("F8 tick 156795 measured difference %.3f m. Modeled 68-grain load, worst adjacent rise %.3f m.\n",10.0384-8.6894,worst);
    assert(worst<=.141f);
    // Three fresh dumps. The most crowded column in the capture held
    // 84 loose grains. Give the model a full new offer on each pass.
    for(auto source:{id(7,4),id(-7,-4),id(0,6),id(0,-6)}){
        for(int pass=0;pass<3;++pass){
            advance();done();
            auto batch=load(source,84);
            assert(place(batch)>0);
            for(auto& q:batch)grid[q.id][0]+=.02f;
        }
        float peak=0,volume=0;
        for(int x=-14;x<=14;x++)for(int z=-14;z<=14;z++){
            auto cell=id(x,z);float h=grid[cell][0];
            volume+=h-30.f;
            if(held(x,z))assert(h==30.f);
            peak=fmaxf(peak,fmaxf(fabsf(h-grid[cell+1][0]),fabsf(h-grid[cell+512][0])));
        }
        assert(fabsf(volume-252*.02f)<.002f);
        printf("Three simulated 84-grain loads, maximum adjacent rise %.3f m.\n",peak);
        assert(peak<=.141f);
        for(int x=-14;x<=14;x++)for(int z=-14;z<=14;z++)grid[id(x,z)][0]=30.f;
    }
    auto from=id(7,4),to=id(8,4);
    grid[from][0]=10.0384f;grid[to][0]=8.6894f;
    auto face=load(from,1,10.10f);assert(place(face)==1 && face[0].id==to);
    a[to]=8.69f;face=load(from,1,10.10f);assert(!place(face));a[to]=1.e30f;
    b[to]=8.69f;assert(!place(face));b[to]=1.e30f;
    limits[to]=8.69f;assert(!place(face));limits[to]=1.e30f;
    limits[from]=9.f;assert(!place(face));limits[from]=1.e30f;
    grid[from][0]=grid[to][0]=30.f;
    auto under=load(id(6,4),1);assert(!place(under,false));assert(place(under));
    auto gap=load(id(0,0),1);assert(!place(gap) && gap[0].id==id(0,0));
    auto bad=load(id(6,4),2);bad[1].id=512*512;assert(!place(bad));
    bad[1].id=from;bad[1].y=NAN;assert(!place(bad));
    put(w+path.limitB,Vec{});auto block=load(id(6,4),1);assert(!place(block));
    put(w+path.limitB,vec(b.data(),b.size()));
    auto farAway=load(id(25,4),20);reads=0;assert(!place(farAway) && !reads);
    machines[1]=0;assert(!place(block));machines[1]=m;
    auto tooMany=load(id(7,4),Bank::budget+20);
    assert(place(tooMany)>0);
    assert(g.bank.lookups<152000);
    for(unsigned i=Bank::budget;i<tooMany.size();i++)assert(tooMany[i].id==id(7,4));
    auto unchanged=load(id(6,4),1);
    put(w+path.queue,Vec{0x10000,0x10001,0x10001});
    g.deposit(w,l,true);assert(!g.bank.settle(w,l,path,local,g.last(),g.valid,true));done();
    put(w+path.queue,vec(unchanged.data(),unchanged.size()));
    g.deposit(w,l,true);put(w+l.tick,tick+1);
    assert(!g.bank.settle(w,l,path,local,g.last(),g.valid,true));done();put(w+l.tick,tick);
    // Try a deposit on the edge of a site with a nonzero origin.
    put(w+l.originX,263);put(w+l.originZ,260);
    orient(0);park();
    // The tracks themselves are beyond the boundary, so no active support.
    assert(!g.last().held);
    put(w+l.originX,262);park();assert(g.last().held);
    auto outside=load(1,12);place(outside);
    for(auto& row:outside)assert(row.id%512<7 && row.id/512<6);
    put(w+l.originX,0);put(w+l.originZ,0);park();
    // F8 tick 190281. Replay the recorded wheel and tool totals on one
    // active cell. The neighboring heights are from the first logged
    // spike, so this is a constrained model, not a recording of physics.
    WheelSites ws{1,2,3,4,152};
    if(l.wheelDefaults)ws=locateWheels(l.image,l,path);
    assert(ws.ready());
    WheelSpread spread{};
    std::vector<float> press(512*512,1.e30f);
    put(w+ws.press,vec(press.data(),press.size()));
    auto tile=[](uint32_t c){return Tile{c,-1,((c/512)%32)*32+c%32};};
    auto lookup=[](Tile* out,uintptr_t,uint32_t index,float){
        *out={index,-1,((index/512)%32)*32+index%32};return out;
    };
    auto reloadWheels=[&](){return spread.open(g.last().site,l,path,ws);};
    assert(reloadWheels() && spread.used==2);
    auto center=id(7,6);
    const float atBirth[]={9.454f,9.001f,8.888f,9.707f,11.916f,9.802f,9.896f,9.788f,9.760f};
    auto ring=[&](int i){return id(6+i%3,5+i/3);};
    auto resetRing=[&](){
        for(int i=0;i<9;++i)grid[ring(i)][0]=atBirth[i];
        press[ring(1)]=8.961f;press[ring(2)]=8.888f;
    };
    auto divert=[&](uint32_t index){
        Tile out=tile(index);
        auto diff=spread.redirect(out,w+l.ground,10.f,local,lookup,true);
        assert(diff==(out.id!=index));
        assert(out.surface(out.id,512));
        auto target=spread.pending.take(w,index,10.f);
        assert(target==out.id && spread.pending.take(w,index,10.f)==index);
        return target;
    };
    resetRing();
    assert(divert(center)==ring(3));
    grid[center][0]=13.437f;
    assert(divert(center)==ring(3));
    // 4 cm from tools stays at the source. Simulate the 3.046 m wheel
    // contribution in 2 mm increments, measuring all nine columns.
    grid[center][0]=10.351f+.040f;
    double moved=0;unsigned countMoved=0;
    for(int i=0;i<1523;++i){
        auto to=divert(center);
        assert(to!=ring(0) && to!=ring(1) && to!=ring(2));
        auto& h=grid[to][0];float before=h;h+=.002f;
        moved+=h-before;
        if(to!=center)++countMoved;
    }
    float high=0;
    for(int i=0;i<9;i++)high=fmaxf(high,grid[ring(i)][0]);
    assert(countMoved>1350 && fabs(moved-3.046)<.001 && high<10.65f);
    printf("F8 tick 190281. Measured peak 13.437 m. Modeled 3.046 m wheel input, peak %.3f m, %u of 1523 offers redirected.\n",high,countMoved);
    // Repeat with uneven, larger pushes. All 3.046 m of wheel input is
    // preserved. No native flow or subsequent digging is assumed here.
    for(float step:{.013f,.045f,.090f}){
        resetRing();grid[center][0]=10.391f;
        float left=3.046f;double added=0.f;
        unsigned chunk=0;float peak=0;
        while(left>0.f){
            float part=fminf(left,step*(1+chunk%5)/5.f);
            auto to=divert(center);
            assert(to!=ring(0) && to!=ring(1) && to!=ring(2));
            auto& h=grid[to][0];float before=h;h+=part;
            added+=h-before;left-=part;++chunk;
        }
        for(int i=0;i<9;++i)peak=fmaxf(peak,grid[ring(i)][0]);
        printf("Uneven wheel input up to %.3f m per transfer, peak %.3f m.\n",step,peak);
        assert(fabs(added-3.046)<.001 && peak<10.7f);
    }
    // F8 at the original map origin and recorded body orientation.
    // Row length/spacing are synthetic. The positions and 3x3 heights
    // exercise the actual block boundary and map coordinates.
    {
        auto oldSite=spread.site;
        spread.site.oz=-384;
        spread.site.h=1056;
        double qx=-.0579,qy=-.8410,qz=-.0509,qw=.5356;
        Point ax{1-2*(qy*qy+qz*qz),2*(qx*qy+qw*qz),2*(qx*qz-qw*qy),0};
        Point drive{2*(qx*qz+qw*qy),2*(qy*qz-qw*qx),1-2*(qx*qx+qy*qy),0};
        for(int i=0;i<2;i++){
            double across=i?-1.2:1.2;
            auto at=[&](double along){
                return Point{36.955+across*ax.x+along*drive.x,9.649+across*ax.y+along*drive.y,
                             140.223+across*ax.z+along*drive.z,0};
            };
            Run& tread=spread.rows[i];
            assert(tread.setup(at(-1.65),at(1.65),{.40,.40},ax));
            spread.bands[i]={1,tread.a,tread.dx,tread.dz,horizontal(tread.a,tread.b),1.90*1.90};
        }
        constexpr unsigned total=512*1056;
        std::vector<float> clear(total,1.e30f),pressure(total,1.e30f);
        spread.site.limits=spread.a=spread.b={uintptr_t(clear.data()),total};
        spread.press={uintptr_t(pressure.data()),total};
        constexpr uint32_t origin=(565+384)*512+138;
        auto exact=Guard::cellCenter(spread.site,origin);
        assert(exact.x==34.625 && exact.z==141.375);
        pressure[origin-512]=8.961f;pressure[origin-511]=8.888f;
        static float samples[9][8];
        for(int i=0;i<9;++i)samples[i][0]=atBirth[i];
        auto readCapture=[](uintptr_t,uint32_t c){
            int x=int(c%512)-138,z=int(c/512)-949;
            assert(abs(x)<=1 && abs(z)<=1);
            return (const float*)samples[4+z*3+x];
        };
        auto to=spread.pick(w+l.ground,origin,readCapture,true);
        assert(to!=origin && pressure[to]>100 && !spread.under(to));
        spread.site=oldSite;
        assert(reloadWheels());
    }
    resetRing();
    // Leave all 8 neighbors accessible on planar slopes, ridges with
    // one sloping side and flat terrain. A layer over a tunnel is excluded.
    for(int i=0;i<9;++i)grid[ring(i)][0]=10.f+float(i%3-1)*.45f+float(i/3-1)*.1f;
    assert(divert(center)==center);
    for(int i=0;i<9;++i)grid[ring(i)][0]=10.f;
    assert(divert(center)==center);
    grid[center][0]=10.13f;
    assert(divert(center)==center);
    resetRing();
    Tile upper=tile(center);upper.layer=1;
    assert(!spread.redirect(upper,w+l.ground,10.f,local,lookup,true));
    auto raisedLayer=[](Tile* out,uintptr_t,uint32_t c,float){
        *out={c,0,((c/512)%32)*32+c%32};return out;
    };
    Tile groundTile=tile(center);
    assert(!spread.redirect(groundTile,w+l.ground,10.f,local,raisedLayer,true) && groundTile.id==center);
    assert(!spread.redirect(groundTile,w+l.ground,NAN,local,lookup,true));
    assert(spread.redirect(groundTile,w+l.ground,10.f,local,lookup,true));
    assert(spread.pending.take(w+1,center,10.f)==center && !spread.pending.world);
    press[ring(3)]=9.f;limits[ring(5)]=9.3f;a[ring(6)]=9.f;b[ring(7)]=9.1f;
    // At the corner of two blocked columns the diagonal cannot be used.
    assert(divert(center)==center);
    limits[ring(5)]=1.e30f;
    const auto side=divert(center);assert(side==ring(8) || side==ring(5));
    assert(spread.pick(w+l.ground,0,local,true)==0);
    assert(spread.pick(w+l.ground,512*512,local,true)==512*512);
    reads=0;
    assert(divert(id(32,32))==id(32,32) && !reads);
    spread.offers=4096;assert(divert(center)==center);
    put(w+ws.press,Vec{});assert(!reloadWheels() && !spread.active);
    put(w+ws.press,vec(press.data(),press.size()));
    put(w+l.tick,tick+3);assert(!reloadWheels());
    put(w+l.tick,tick+1);
    put(m+l.tread,.8f);assert(reloadWheels() && spread.used==2);
    orient(0,8.);assert(reloadWheels() && divert(center)==center);
    machines[1]=0;assert(!reloadWheels());
    machines[1]=m;put(m+l.tread,0.f);orient(0);put(w+l.tick,tick);
    for(int i=0;i<9;i++)grid[ring(i)][0]=30.f;
    a[ring(6)]=b[ring(7)]=1.e30f;
    puts("PASS. Wheel placement, opposing slopes, tread clearance, alternate layers, handoff, movement, limits and stale frames.");
    park(false,true,true);assert(!place(block) && held(6,4));
    park(true,true,false);assert(!place(block) && held(6,4));
    assert(owner(0,-1) && owner(1,0) && !owner(1,1) && !owner(1,-1) && !owner(-1,0));
    g.reset();
    puts("PASS. Solid fill on four sides and inner edges, queue integrity, slope, pressure, tools, invalid data, settings, host and distance.");
    puts("PASS. 44 F8 cells, 13200 simulated attempts, cap restore, movement, time reset, invalid vectors, host rules.");
}
inline void probe(bucket::discovery::Image& im,std::vector<uint8_t>& data){
    auto l=locate(im);
    assert(l.ready() && im.target(l.mergeSite)==l.merge && im.target(l.depositSite)==l.deposit);
    auto path=locateSettlement(im,l);
    assert(path.ready() && im.target(path.earlySite)==path.early && im.target(path.phaseSite)==path.phase);
    auto rest=locateRest(im,l);
    assert(rest.ready() && im.target(rest.site)==rest.push);
    checkRest(l,rest);
    for(auto pos:{rest.site,rest.site+16,rest.site-8,im.find(im.function(rest.push),"488b5d00488b7d084839df0f84........c4413057c9c4437904c209")}){
        assert(pos);
        data.at(pos)^=1;
        assert(!locateRest(im,l).ready() && locate(im).ready());
        data[pos]^=1;
    }
    assert(locateRest(im,l).ready());
    puts("PASS. Coupled grain reaction, sleep report and excavator checks on mapped game. Unsupported sites disable the optional hook.");
    assert(l.wheelDefaults && path.limitA && path.limitB);
    auto prep=im.function(im.target(l.mergeSite-57));
    auto ref=im.find(prep,"488b13488d0d|........4963f4488b82d00000004839c80f84........");
    assert(ref);
    data.at(ref-1)^=1;
    auto basic=locate(im);assert(basic.ready() && !basic.wheelDefaults);
    data.at(ref-1)^=1;
    auto grids=im.find(im.function(l.deposit),"498b87|........c5fa100ca8498b87........c5fa1014a8c5f25dc2c5f82ff076");
    assert(grids);
    data.at(grids)^=8;
    auto partial=locateSettlement(im,l);assert(!partial.limitA && !partial.limitB && locate(im).ready());
    data.at(grids)^=8;
    puts("PASS. Verified wheel geometry, independent clearance grids and safe fallback.");
    auto wheelLayout=locateWheels(im,l,path);
    assert(wheelLayout.ready());
    for(auto pos:{wheelLayout.lookupSite,wheelLayout.flowSite,wheelLayout.lookupSite-3,
                  wheelLayout.flowSite-191,wheelLayout.flowSite+56,wheelLayout.flowSite+98,
                  wheelLayout.lookup+20,wheelLayout.flow+12}){
        data.at(pos)^=1;
        assert(!locateWheels(im,l,path).ready());
        data.at(pos)^=1;
    }
    assert(locateWheels(im,l,path).ready());
    puts("PASS. Wheel transfer sites matched the mapped executable and rejected changed arguments and mismatched branches.");
    run(l,path);
    for(auto pos:{path.earlySite,path.phaseSite,path.phaseSite+15,path.earlySite+10}){
        data.at(pos)^=1;
        assert(!locateSettlement(im,l).ready() && locate(im).ready());
        data[pos]^=1;
    }
    assert(locateSettlement(im,l).ready());
    puts("PASS. Optional grain calls verified, incompatible calls leave basic soil support available.");
    printf("Dirt Physics %08x -> %08x and %08x -> %08x. Grid %x, limits %x, pressure lists %x.\n",
           l.mergeSite,l.merge,l.depositSite,l.deposit,l.width,l.tools,l.contacts);
    auto cap=im.find(im.function(l.deposit),"498b87|........c5fa1004a8c5f82ff076..c5fa5c07c5f1efc9");
    auto prod=im.find(im.function(im.target(l.mergeSite-23)),"4c8b8b|........4c8b83........4c89d0c5fa1005");
    assert(cap && prod);
    auto source=im.find(im.function(l.merge),"488bb9|........488bb1........c681........004c8ba1........488ba9........4889fb4829f3");
    auto pose=im.find(im.function(im.target(l.mergeSite-57)),"488b8b|........4a8d0cb9c5fe6f4140c4c17e7f8680000000");
    assert(source && pose);
    for(auto pos:{l.mergeSite,l.depositSite+1,l.getCell,cap,prod,source,pose}){
        data.at(pos)^=1;
        assert(!locate(im).ready());
        data[pos]^=1;
    }
    uint32_t shifted=l.tools+128;
    put(uintptr_t(&data[cap]),shifted);put(uintptr_t(&data[prod+7]),shifted);put(uintptr_t(&data[prod]),shifted+24);
    assert(locate(im).tools==shifted);
    put(uintptr_t(&data[cap]),l.tools);put(uintptr_t(&data[prod+7]),l.tools);put(uintptr_t(&data[prod]),l.tools+24);
    uint8_t saved[22];
    auto at=l.deposit+256;
    memcpy(saved,&data.at(at),sizeof saved);
    memcpy(&data[at],&data.at(l.depositSite-16),sizeof saved);
    assert(!locate(im).ready());
    memcpy(&data[at],saved,sizeof saved);
    assert(locate(im).ready());
    puts("PASS. Both soil calls, paired field relocation, ambiguous or inconsistent soil layout rejected.");
}
}
}
