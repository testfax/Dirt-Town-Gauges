#pragma once
#include "shelf.hpp"
#include <algorithm>
#include <chrono>
#include <vector>
#include <assert.h>
#include <stdio.h>

namespace bucket::blade::test {
template<class T> inline void put(uintptr_t base,unsigned offset,T v){
    memcpy((void*)(base+offset),&v,sizeof v);
}
template<class T> Span span(std::vector<T>& v){
    auto begin=uintptr_t(v.data()),end=begin+v.size()*sizeof(T);
    return {begin,end,end};
}
struct Scene {
    Profile p{1,2,3,0x4f58,0x31d8,0x588,true,true,true,true};
    alignas(8) uint8_t tracks[2*0x78]{};
    void traction(unsigned side,float command,float limit,float force){
        assert(side<2);
        const auto row=uintptr_t(tracks)+0x78*side;
        put(row,0x44,command);put(row,0x48,limit);put(row,0x54,force);
    }
    float engineLoad=.58f;
    std::vector<unsigned char> site=std::vector<unsigned char>(0x26000);
    std::vector<unsigned char> machine=std::vector<unsigned char>(0x2000);
    std::vector<unsigned char> materials=std::vector<unsigned char>(0x170*2);
    std::vector<int> heads=std::vector<int>(64*64,-1),links;
    std::vector<Grain> grains;
    uintptr_t w=uintptr_t(site.data()),m=uintptr_t(machine.data());
    Scene(){
        put(w,p.materials,span(materials));
        put(uintptr_t(materials.data()),0xbc,800.f);
        put(uintptr_t(materials.data()),0x170+0xbc,1600.f);
        put(m,0xf30,uintptr_t(tracks));put(m,0xf38,uintptr_t(tracks)+sizeof tracks);
        put(m,0x16a0,uintptr_t(&engineLoad));put(m,0x1480,Quat{0,0,0,1});
        put(w,0x3a44,64);put(w,0x3a48,64);put(w,0x3a54,.25f);
        put(w,0x3a64,-32);put(w,0x3a68,-32);
    }
    void add(Vec pos,unsigned material=0,unsigned flags=0,unsigned active=1){
        grains.push_back({pos,material,{},active,{},flags});
    }
    void index(){
        std::fill(heads.begin(),heads.end(),-1);links.assign(grains.size(),-1);
        for(unsigned i=0;i<grains.size();i++){
            auto q=grains[i].p;
            int x=int(floorf(q.x*4))+32,z=int(floorf(q.z*4))+32;
            if(x<0 || x>=64 || z<0 || z>=64)continue;
            auto& cell=heads[z*64+x];
            links[i]=cell;cell=int(i);
        }
        put(w,0x25b88,span(heads));put(w,0x25ba0,span(links));put(w,p.grains,span(grains));
    }
};
inline void drive(){
    Scene a;
    auto engine=[&](float ratio){a.engineLoad=ratio;return enginePercent(a.m,a.p);};
    assert(engine(.089f)==9 && engine(.9297f)==93 && engine(1)==100 && engine(0)==0);
    assert(engine(NAN)<0 && engine(-.5f)<0 && engine(2)<0 && engine(INFINITY)<0);
    // Stock dozer "push" samples from normal driving and a heavy cut.
    a.traction(0,2.6f,100000.f,21200.f);
    a.traction(1,2.6f,100000.f,10000.f);
    assert(engine(0)==21 && engine(.109f)==21 && engine(.93f)==93);
    a.traction(0,2.6f,100000.f,3200.f);
    a.traction(1,2.6f,100000.f,2700.f);
    assert(engine(0)==3);
    a.traction(0,1.f,100000.f,300.f);
    a.traction(1,0,100000.f,20000.f);
    assert(engine(0)==1);
    a.traction(0,0,100000.f,10000.f);
    assert(engine(0)==0); // coasting
    a.traction(0,1.f,100000.f,-32000.f);
    a.traction(1,-1.f,100000.f,44000.f);
    assert(engine(0)==0); // braking
    a.traction(1,-1.f,100000.f,-44000.f);
    assert(engine(0)==44 && engine(.39f)==44 && engine(.99f)==99);
    a.traction(0,1.f,100000.f,105000.f);
    assert(engine(0)==100); // counter-rotation can still load the engine
    a.traction(0,1.f,0,100000.f);a.traction(1,-1.f,NAN,-44000.f);
    assert(engine(.5f)==50);
    a.traction(0,1.f,100000.f,INFINITY);a.traction(1,1.f,100000.f,NAN);
    assert(engine(.5f)==50);
    a.traction(0,1.f,100000.f,91000.f);a.p.effort=false;
    assert(engine(.4f)==40);
    a.p.effort=true;
    put(a.m,0xf38,uintptr_t(a.tracks)+0x78);
    assert(engine(.4f)==40);
    put(a.m,0xf38,uintptr_t(a.tracks)+sizeof a.tracks);
    assert(engine(.4f)==91);
    put(a.m,0xa0,uint8_t(1));assert(engine(.9f)==0);
    put(a.m,0xa0,uint8_t(0));put(a.m,0x16a0,uintptr_t(0));assert(engine(.9f)==0);
    put(a.m,0x16a0,uintptr_t(3));assert(engine(.9f)==-1);
    a.p.engine=false;assert(enginePercent(1,a.p)<0);
    assert(slipPercent(0,0,0)<0 && slipPercent(0,.04f,.05f)<0);
    assert(slipPercent(0,1,-1)<0 && slipPercent(-.3f,-1,.4f)<0);
    assert(slipPercent(0,1,1)==100 && slipPercent(-.4f,1,1)==100);
    assert(slipPercent(.6f,1.2f,.8f)==40 && slipPercent(-.6f,-1.2f,-.8f)==40);
    assert(slipPercent(1.2f,1,1)==0 && slipPercent(.6f,1.2f,0)==0);
    assert(slipPercent(1,NAN,1)<0 && slipPercent(1,1,INFINITY)<0 && slipPercent(NAN,1,1)<0);
    // Recorded D5 samples during a push, from free travel to near stall.
    assert(slipPercent(1.12156f,1.14081f,1.1223f)==1);
    assert(slipPercent(.2262f,.5752f,.5472f)==60);
    assert(slipPercent(.0048676f,.58571f,.480073f)==99);
    for(int slip=-1;slip<=100;slip++){
        int top=-1;
        for(unsigned i=0;i<lights;i++){
            if(slipGlyph(slip,i)==hidden)continue;
            assert(i==0 || slipGlyph(slip,i-1)!=hidden);
            top=int(slipGlyph(slip,i)-lamp);
        }
        assert(top==(slip<0?-1:slip<15?0:slip<30?1:slip<50?2:3));
    }
    Scene b;
    put(b.m,0x13b0,1.f);put(b.m,0x13b4,1.f);put(b.m,0x6ac,.7f);
    Sampler c;
    auto sample=[&](unsigned ms){c.update(b.w,b.m,b.p,ms,[](){return false;});};
    sample(0);assert(c.value.slip==30 && c.value.engine==58);
    put(b.m,0x6ac,.1f);b.engineLoad=.8f;
    sample(99);assert(c.value.slip==30 && c.value.engine==58);
    sample(100);assert(c.value.slip==90 && c.value.engine==80);
    b.p.engine=false;sample(200);assert(c.value.engine==-1 && c.value.slip==90 && c.value.hundredths==0);
    b.p.motion=false;b.p.engine=true;sample(300);assert(c.value.engine==80 && c.value.slip==-1);
    b.traction(0,1,100000,91000);sample(399);assert(c.value.engine==80);
    sample(400);assert(c.value.engine==91 && c.value.slip==-1);
    puts("PASS. Engine Load, drive effort, braking, coasting, forward and reverse slip, pivots, stops, invalid values, light thresholds and sampling interval.");
}
inline void sampling(){
    drive();
    auto never=[](){return false;};
    Scene a;Sampler b;put(a.m,0x6ac,.5f);
    for(int i=0;i<100;i++){
        a.add({0,0,.1f});a.add({0,0,.3f},1); // 100 + 200 kg
        a.add({0,0,1.4f}); // separated pile
        a.add({-.5f,0,-.3f});a.add({.5f,0,0},0,0x04000000);
        a.add({1.f,0,0},0,0,0);a.add({0,1.6f,0});a.add({2.2f,0,0});
    }
    a.index();
    auto step=[&](int ms){return b.update(a.w,a.m,a.p,ms,never);};
    assert(step(0)==800 && b.indexed && b.value.hundredths==30 && b.value.engine==58);
    a.engineLoad=0;
    assert(!step(99) && b.value.engine==58);
    a.grains.clear();a.index();
    assert(!b.due(a.w,a.m,99) && b.due(a.w,a.m,100) && !b.loadDue(a.w,a.m,100));
    assert(!step(100) && b.value.hundredths==30 && !b.value.engine);
    assert(b.loadDue(a.w,a.m,200) && !step(200) && !b.value.hundredths);
    put(a.m,0x1480,Quat{0,-.70710678f,0,.70710678f});
    for(int i=0;i<80;i++){a.add({-.25f,0,0});a.add({.25f,0,0});}
    a.index();step(400);assert(b.value.hundredths==8);
    a.links[159]=159;step(600);assert(b.value.hundredths==-1);
    a.index();a.grains[0].material=88;step(800);assert(b.value.hundredths==-1);
    a.grains[0].material=0;put(a.m,0x1480,Quat{});
    assert(!step(1000) && b.value.hundredths==-1);
    put(a.m,0x1480,Quat{0,0,0,1});
    put(a.w,a.p.grains,Span{0,48,48});assert(!step(1200) && b.value.hundredths==-1);
    a.grains.clear();
    for(int i=0;i<9000;i++)a.add({-.875f+.25f*(i%8),0,.125f+.25f*((i/8)%6)});
    for(int i=0;i<500000;i++)a.add({6.f,0,6.f});
    a.index();
    auto n=step(1400);
    assert(n<=batch && n>0 && b.cursor && b.value.hundredths==-1);
    for(int t=1416;b.cursor;t+=16){assert(t<1599);auto v=step(t);assert(v<=batch);n+=v;}
    assert(n==9000 && b.value.hundredths==900 && !b.cursor);
    assert(!step(1599));
    auto expired=[](){return true;};
    assert(b.update(a.w,a.m,a.p,1600,expired)<batch && b.cursor);
    b.update(0,0,a.p,1601,never);
    assert(!b.cursor && !b.value.machine && b.value.hundredths==-1);
    put(a.w,0x25b88,Span{});
    assert(step(1800)==0 && !b.cursor && b.value.hundredths==-1);
    a.grains.resize(500);put(a.w,a.p.grains,span(a.grains));
    assert(b.update(a.w,a.m,a.p,2000,expired)==chunk);
    a.grains.resize(90);a.index();step(2016);
    assert(b.indexed && b.value.hundredths==9 && !b.cursor);
    puts("PASS. Blade orientation, kg, spill, detached dirt, invalid links, vehicle change, 500000 distant grains and work limits.");
}
// The dozer draw routine takes the simulation's forward / left / up
// directions as the three columns of the D5 mesh-to-world transform.
inline Pose gradeMount(){
    Scene s;
    std::vector<unsigned char> spec(0x1000),ctx(0x200);
    uintptr_t setup=uintptr_t(spec.data()),context=uintptr_t(ctx.data());
    const auto base=s.m+0x1040,rig=base+0x30;
    put(s.m,0x1028,setup);
    const Vec needle{-1.683f,-.105f,2.2045f};
    put(base,0x270,Vec{0,-1,0});put(base,0x280,Vec{0,0,1});put(base,0x290,Vec{-1,0,0});
    put(base,0x2a0,needle);
    put(setup,0x8f4,Vec{-.105f,.072f,.0035f});
    Pose p{{0,0,1},0,{1,0,0},0,{0,1,0},0,{}, {72,31,64,1}},result{};
    put(context,0x20,p);
    assert(!liveShelf(s.m,rig,context,result));
    put(base,0x260,uint8_t(1));
    assert(!liveShelf(s.m,rig+8,context,result));
    Frame local{};
    assert(liveShelf(s.m,rig,context,result,&local));
    assert(fabs(result.position[0]-72)<1.e-5 && fabs(result.position[1]-33.3315)<1.e-5 &&
           fabs(result.position[2]-62.2685)<1.e-5);
    assert(local.x.y>.999f && local.y.z>.999f && local.z.x>.999f);
    auto same=[](Vec a,Vec b){Vec d=a-b;return d.dot(d)<1.e-9f;};
    // Vary heading, ground slope and the grade screen tilt independently.
    for(int i=0;i<360;i+=5)for(int incline:{-12,0,16})for(int tilt:{-14,0,10}){
        float c=cosf(i*rad),q=sinf(i*rad),g=cosf(incline*rad),h=sinf(incline*rad);
        Vec forward{q*g,h,c*g},left{c,0,-q},up=forward.cross(left);
        Pose body=p;body.x=forward;body.y=left;body.z=up;put(context,0x20,body);
        float ct=cosf(tilt*rad),st=sinf(tilt*rad);
        put(base,0x280,Vec{st,0,ct});put(base,0x290,Vec{-ct,0,st});
        Pose rotated{};
        assert(liveShelf(s.m,rig,context,rotated));
        Vec screenUp=forward*st+up*ct,seat=up*st-forward*ct;
        assert(same(rotated.x,left) && same(rotated.y,screenUp) && same(rotated.z,seat*(-1)));
        Vec actual{float(rotated.position[0]-72),float(rotated.position[1]-31),float(rotated.position[2]-64)};
        Vec screen=forward*needle.x+up*needle.z+screenUp*.072f+seat*.0035f;
        assert(same(actual,screen+screenUp*.055f+seat*.045f));
        // Driver's view. Both meters should have the same height and
        // depth. Their full faces should clear the central grade display.
        Vec eye=screen+seat*1.05f+screenUp*.21f;
        for(float sign:{1.f,-1.f}){
            Vec face=actual+rotated.x*(sign*offset)-rotated.z*.0035f;
            Vec toEye=eye-face;
            assert(toEye.dot(rotated.z)<-.98f);
            assert(fabs((face-screen).dot(screenUp)-lift)<1.e-5f);
            assert(sign*(face-screen).dot(left)-68*unit>.146f);
        }
    }
    put(context,0x20,p);
    put(base,0x270,Vec{0,1,0});put(base,0x280,Vec{0,0,1});put(base,0x290,Vec{1,0,0});
    put(setup,0x8f4,Vec{.105f,.072f,-.0035f});
    Pose reversed{};
    assert(liveShelf(s.m,rig,context,reversed));
    assert(reversed.z.z>0 && reversed.x.x>0 && fabs(reversed.position[0]-72)<1.e-5);
    put(setup,0x8f4,Vec{NAN,0,0});assert(!liveShelf(s.m,rig,context,reversed));
    put(setup,0x8f4,defaultScreen);put(base,0x270,Vec{0,0,1});
    assert(!liveShelf(s.m,rig,context,reversed));
    // The loader basis in a D5 frame would point the faces at the floor.
    put(base,0x270,Vec{1,0,0});put(base,0x280,Vec{0,1,0});put(base,0x290,Vec{0,0,1});
    assert(!liveShelf(s.m,rig,context,reversed));
    return result;
}
inline void minimalRig(const Dial& d){
    // A valid stock rig can have a pivot-only blade and no separate dash.
    Part parts[]={{"d5_body",-1,{},{0,0,0,1}},{"d5_frame",0,{},{0,0,0,1}},
                  {"d5_yaw",1,{},{0,0,0,1}},{"d5_blade",2,{},{0,0,0,1}}};
    Range range{0,10,0,3,0};
    uint32_t indices[]={0,1,2};
    for(unsigned version=1;version<=4;version++){
        Header h{0x4d474944,version,4,1,3,3};
        size_t stride=version==1?24:28;
        size_t tail=version==4?12:version==3?4:0;
        std::vector<uint8_t> buf(sizeof h+sizeof parts+sizeof range+stride*3+sizeof indices+tail);
        auto p=buf.data();append(p,&h,sizeof h);append(p,parts,sizeof parts);append(p,&range,sizeof range);
        for(int n=0;n<3;++n){Vertex v{};v.pos.x=float(n);append(p,&v,stride);}
        append(p,indices,sizeof indices);
        if(version==4)memset(p+4,255,4);
        Asset a{};Part child{};
        assert(a.parse(buf.data(),buf.size(),true) && mount(a,child));
        assert(child.parent==0 && child.pivot.valid());
        std::vector<uint8_t> out(buf.size()+addedBytes(a,d));
        appendPanel(a,d,child,out.data());
        Asset updated{};assert(updated.parse(out.data(),out.size()));
        assert(updated.h.version==std::max(2u,version) && updated.h.parts==5 &&
               updated.h.ranges==1+slots && updated.find(tag)==4 && !mount(updated,child));
        assert(updated.vertices[2].pos.x==2 && !memcmp(updated.indices,indices,sizeof indices));
        if(version==1)assert(read<unsigned>(uintptr_t(updated.vertices)+24)==0xffffffff);
        for(unsigned j=0;j<4;j++){
            auto& ch=buf[sizeof h+j*sizeof(Part)];
            ch^=1;assert(!mount(a,child));ch^=1;
        }
        if(version<3)assert(!a.parse(buf.data(),buf.size()-1,true));
    }
}
inline void panels(){
    static Dial d{};
    const char stock[]="C:/Dirt Town/data/machines/dozer.mesh",mod[]="C:/Dirt Town/mods/D11/data/dozer.mesh";
    assert(stockPath({stock,sizeof(stock)-1}) && !stockPath({mod,sizeof(mod)-1}));
    for(const char* p:{"d5.mesh","./machines/dozer.mesh","..\\data\\vehicles\\d5.mesh","DATA/stock/d5.mesh"})
        assert(stockPath({p,strlen(p)}));
    for(const char* p:{"mods/a/d5.mesh","data/official/d5.mesh","Workshop/content/d5.mesh","d11.mesh",
                       "C:\\Dirt Town\\MODS\\.cache\\machines\\D5.mesh","data/bulldozer_D11.mesh"})
        assert(!stockPath({p,strlen(p)}));
    Pose anchor=gradeMount();
    Header h={0x4d474944,4,7,2,6,6};
    const Part parts[]={
        {"d5_body",-1,{},{0,0,0,1}},{"d5_frame",0,{},{0,0,0,1}},
        {"d5_yaw",1,{},{0,0,0,1}},{"d5_blade",2,{},{0,0,0,1}},
        {"cab_dash",0,{0,1,1},{0,0,0,1}},{"cab_blade_stick",0,{},{0,0,0,1}},
        {"cab_needle_rev",0,{-1.683f,-.105f,2.2045f},{0,0,0,1}}
    };
    Range ranges[]={{3,10,0,3,0},{4,10,3,3,0}};
    Vertex v[6]{};
    v[0].pos.x=-2.04f;v[1].pos.x=2.04f;v[2].pos.y=1.f;
    v[3].pos={-.146f,-.096f,0};v[4].pos={.146f,-.096f,0};v[5].pos={.146f,.096f,0};
    unsigned ix[]={0,1,2,3,4,5,0,0,0};
    std::vector<uint8_t> buffer(sizeof h+sizeof parts+sizeof ranges+sizeof v+sizeof ix);
    auto data=buffer.data();append(data,&h,sizeof h);append(data,parts,sizeof parts);
    append(data,ranges,sizeof ranges);append(data,v,sizeof v);append(data,ix,sizeof ix);
    Asset a{};Part child{};
    assert(a.parse(buffer.data(),buffer.size()) && mount(a,child));
    assert(fabsf(child.pivot.x+1.7315f)<1e-5f && fabsf(child.pivot.y)<1e-5f &&
           fabsf(child.pivot.z-2.3315f)<1e-5f);
    assert(rotate(child.rotation,{1,0,0}).y>.9999f);
    assert(rotate(child.rotation,{0,1,0}).z>.9999f);
    assert(rotate(child.rotation,{0,0,-1}).x<-.9999f);
    auto vertex=(Vertex*)a.vertices;vertex[0].pos.x=-3.06f;
    assert(mount(a,child));vertex[0].pos.x=-2.04f;
    auto nodes=(Part*)a.parts;
    nodes[4].parent=5;nodes[5].name[0]='_';
    assert(mount(a,child) && child.parent==0);
    {
        assert(build(d) && d.nr==slots);
        minimalRig(d);
        for(unsigned j=0;j<d.ni;j++)assert(d.idx[j]<d.nv);
        float x0=1,x1=-1;
        for(unsigned j=0;j<d.nv;j++){
            assert(d.v[j].pos.valid());x0=fminf(x0,d.v[j].pos.x);x1=fmaxf(x1,d.v[j].pos.x);
        }
        assert(fabsf(x0+offset+68*unit)<1e-5f && fabsf(x1-offset-68*unit)<1e-5f);
        // The captured lip crosses the old title line about 118 mm
        // above the grade reference. Require space for the full strokes.
        unsigned leftText=0,rightText=0,slipText=0;
        for(unsigned i=0;i<d.ranges[0].count;i++){
            const auto& v=d.v[d.idx[i]];
            if(v.color!=rgb(0xedf5fc))continue;
            const Vec q=v.pos;
            if(q.y>20*unit){
                assert(lift+q.y<.108f);
                assert(fabsf(fabsf(q.x)-offset)<61*unit);
                if(q.x>0)++leftText;else ++rightText;
            }else if(q.y< -27*unit){
                assert(fabsf(q.x+offset)<29*unit);
                assert(q.y< -31*unit && q.y> -62*unit);
                ++slipText;
            }
        }
        assert(leftText && rightText && slipText);
        assert(lift-(slipCenter+slipHalfHeight)*unit>=-.096f);
        std::vector<uint8_t> out(buffer.size()+addedBytes(a,d));
        appendPanel(a,d,child,out.data());
        Asset parsed{};assert(parsed.parse(out.data(),out.size()));
        assert(parsed.find(tag)==7 && parsed.h.ranges==2+slots && !mount(parsed,child));
        for(unsigned j=0;j<parsed.h.ranges;j++)assert(safeRange(parsed.h,parsed.ranges[j]));
    }
    LivePart part[8]{};part[7].name=tag;part[7].len=sizeof(tag)-1;
    uint8_t raw[44*(2+slots)]{};
    for(unsigned j=2;j<slots+2;j++)put(uintptr_t(raw),44*j,7u);
    LiveMesh mesh{part,part+8,part+8,raw,raw+sizeof raw,raw+sizeof raw};
    {
        Profile p{};p.table=0x920;p.mesh=0x78;
        constexpr uintptr_t game=0x140000000ULL;
        uint8_t object[0x100]{};
        auto m=uintptr_t(object);
        put(m,0,game+p.table);
        put(m,p.mesh,&mesh);
        for(auto name:{"dozer","dozer_2","dozer_02","dozer_190"}){
            put(m,layout.stock.classSource,Path{name,strlen(name)});
            assert(dozerType(game,m,p) && stockDozer(game,m,p));
        }
        for(auto name:{"dozer_","dozer_custom","dozer_x_2","dozer_2x","dozer_2_3","dozer2","d11",""}){
            put(m,layout.stock.classSource,Path{name,strlen(name)});
            assert(!stockDozer(game,m,p));
        }
        put(m,layout.stock.classSource,Path{"dozer",5});
        part[7].name="wrong_shelf";
        assert(!stockDozer(game,m,p));
        part[7].name=tag;
        put(m,0,game+p.table+8);
        assert(!stockDozer(game,m,p));
        put(m,0,game+p.table);
        put(m,p.mesh,uintptr_t(0));
        assert(!stockDozer(game,m,p));
        Scene delivered;
        assert(layout.stock.classSource);
        put(delivered.m,0,game+delivered.p.table);
        put(delivered.m,delivered.p.mesh,&mesh);
        put(delivered.m,layout.stock.classSource,Path{"dozer_2",7});
        put(delivered.m,0x13b0,1.f);put(delivered.m,0x13b4,1.f);put(delivered.m,0x6ac,.7f);
        for(int i=0;i<100;i++)delivered.add({0,0,.1f});
        delivered.index();
        Sampler meter;
        assert(stockDozer(game,delivered.m,delivered.p));
        meter.update(delivered.w,delivered.m,delivered.p,0,[](){return false;});
        auto v=meter.value;
        assert(v.engine==58 && v.hundredths==10 && v.slip==30);
        unsigned start=0;
        assert(panel(mesh,start) && start==2);
        Item items[slots]{};
        for(unsigned i=0;i<slots;i++)items[i].range=uint16_t(start+i);
        ItemList list{items,items+slots,items+slots};
        assert(presentPanel(start,&list,0,face(v),nullptr,layout.stock.matches(delivered.m,Equipment::Dozer)));
        assert(items[0].range==start && items[3].range==start+digit+8 &&
               items[6].range==start+digit+1 && items[firstLight].range==start+lamp);
        puts("PASS. Stock dozers with numeric delivery suffixes keep all gauges. Untagged meshes and other vehicle types excluded.");
    }
    auto present=[](const LiveMesh* m,ItemList* l,size_t prior,Result reading,const Pose* pose=nullptr,bool show=true){
        unsigned start;
        return m && panel(*m,start) && presentPanel(start,l,prior,face(reading),pose,show);
    };
    Item items[slots+20]{};ItemList list{items,items+slots+20,items+slots+20};
    for(int round=0;round<1200;round++){
        for(unsigned j=0;j<slots;j++){
            auto& it=items[j+4];it={};it.range=uint16_t(j+2);
            it.pose.x.x=it.pose.y.y=it.pose.z.z=1;
        }
        int engine=round%102-1,kg=round%3?1234:-1,slip=(round*13)%102-1;
        const Pose* live=round%2?&anchor:nullptr;
        items[4].pose.position[3]=17;
        items[4].paint[3]=52;
        assert(present(&mesh,&list,1,{1,engine,kg,slip},live) && list.end==list.limit);
        assert(items[4].pose.position[3]==17 && items[4].paint[3]==52);
        double centerX=live?72:0;
        assert(fabs(items[4].pose.position[0]-centerX)<1.e-5);
        if(live)assert(fabs(items[4].pose.position[1]-33.3315)<1.e-5 && fabs(items[4].pose.position[2]-62.2685)<1.e-5);
        assert(!items[3].range && !items[4+slots].range && items[4].range==2);
        assert(items[7].range==(engine<0?2+dash:2+digit+unsigned(engine%10)));
        assert(items[5].range==(engine<100?2+hidden:2+digit+1));
        assert(items[6].range==(engine<0?2+dash:engine<10?2+hidden:2+digit+unsigned(engine/10%10)));
        assert(items[11].range==(kg<0?2+dash:2+digit+4));
        assert(items[7].pose.position[0]-centerX-offset>.15f && items[11].pose.position[0]-centerX-offset<-.15f);
        for(unsigned j=0;j<lights;j++){
            const auto& it=items[4+firstLight+j];
            assert(it.range==2+slipGlyph(slip,j));
            assert(fabs(it.pose.position[0]-centerX)<1.e-5);
            // The dark lenses and lit overlays share the right LCD center.
            assert(fabs(it.pose.position[1]-items[4].pose.position[1]+lightY(j)*unit)<1.e-5);
            assert(lightY(j)-lensHeight*.5f>27.f);
            if(j)assert(it.pose.position[1]>items[4+firstLight+j-1].pose.position[1]);
        }
    }
    // Check that the per-frame shortcut and the static-mount transform
    // produce the same coordinates under rotation and translation.
    for(unsigned sample=0;sample<120;sample++){
        const float a=sample*3*rad,b=.32f*sinf(2*a);
        Pose rot=anchor;
        rot.x={cosf(a),0,sinf(a)};
        rot.y={-sinf(a)*sinf(b),cosf(b),cosf(a)*sinf(b)};
        rot.z=rot.x.cross(rot.y);
        Item direct[slots]{},cached[slots]{};
        for(auto& part:direct)part.pose=rot;
        Face view=face({1,int(sample%101),378,int(sample%102)-1});
        arrange(direct,2,view);
        arrange(cached,2,view,&rot);
        for(unsigned i=1;i<slots;i++){
            assert(cached[i].range==direct[i].range);
            for(unsigned axis=0;axis<3;axis++)
                assert(fabs(cached[i].pose.position[axis]-direct[i].pose.position[axis])<1e-6);
        }
    }
    assert(!present(&mesh,&list,1,{}));
    for(unsigned j=0;j<slots;j++)items[4+j].range=uint16_t(2+j);
    assert(!present(&mesh,&list,1,{},nullptr,false));
    for(unsigned j=0;j<slots;j++)assert(items[4+j].range==hidden+2);
    assert(!items[3].range && !items[4+slots].range);
    puts("PASS. Stock-only mesh, DIGM 1-4, optional cab parts absent, 648 D5 orientations (72 headings, 3 slopes, 3 display tilts), symmetric meters, title clearance, Track Slip below Loaded Blade, 1200 fixed-slot updates and untouched surrounding draw items.");
}
inline void benchmark(){
    using Clock=std::chrono::steady_clock;
    Scene a;
    for(int i=0;i<100000;i++)a.add({5,0,5});
    // Interleave local lanes to exercise scattered memory access.
    for(int i=0;i<3840;i++)a.add({-1.875f+.25f*(i%16),.2f,.125f+.25f*((i/16)%6)});
    a.index();Sampler b;
    std::vector<double> timing(5000);
    unsigned splits=0,maxVisited=0;
    uint64_t stamp=0;
    for(auto& us:timing){
        auto t=Clock::now();
        auto deadline=t+std::chrono::microseconds(sliceMicros);
        auto n=b.update(a.w,a.m,a.p,stamp,[&](){return Clock::now()>=deadline;});
        auto end=Clock::now();
        us=std::chrono::duration<double,std::micro>(end-t).count();
        maxVisited=std::max(n,maxVisited);
        if(b.cursor){
            ++splits;
            // Validate the remainder independently of a scheduler preemption.
            while(b.cursor){
                auto more=b.update(a.w,a.m,a.p,stamp+1,[](){return false;});
                assert(more<=batch && n+more<=3840);
                n+=more;
            }
        }
        assert(n==3840 && b.value.hundredths==384 && !b.cursor);
        stamp+=loadIntervalMs;
    }
    std::sort(timing.begin(),timing.end());
    printf("Peak grain visits %u, multi-tick samples %u. ",maxVisited,splits);
    printf("First slice of an indexed CPU sample, 3840 nearby and 100000 distant grains, 5000 runs. Median %.2f us, p95 %.2f us, p99 %.2f us, max %.2f us.\n",
            timing[2500],timing[4750],timing[4950],timing.back());
}
}
