#pragma once
#include "excavator.hpp"
#include <assert.h>
#include <chrono>
#include <vector>
#include <string>
#include <limits>
namespace bucket::excavator::test {
using blade::test::put;
struct Mock {
    std::string texts[10]{};
    bool fitted=false;
    Color colors[10]{};
    float width=0;
    int n=0,lines=0;
    void text(const char* value,float x,float y,float size,float maxWidth,Color color){
        width=fminf(float(strlen(value))*.6f*size,maxWidth);
        assert(n<10 && x>=width/2 && x+width/2<=504);
        if(y<185){
            assert(y-size/2>=0);
            if(n<4)assert((x+width/2<252 || x-width/2>252) && y+size/2<96 && size>=32);
            else{
                assert(y-size/2>96 && y+size/2<=(fitted?180:139) && size>=36);
                assert(y==(n>=6?160:119));
                assert(n%2?x-width/2>=380:x+width/2<=365);
            }
        }else assert(y-size/2>=695 && y+size/2<754);
        colors[n]=color;texts[n++]=value;
    }
    float lastWidth(){return width;}
    void line(Point a,Point b,Color,float w){
        for(auto v:{a,b})assert(v.x>=0 && v.x<=504 &&
            ((v.y>=w*.5f && v.y<184) || (v.y>695 && v.y<753)));
        ++lines;
    }
};
inline void panelTests(){
    Profile p{0x30};
    p.tool=0x1a20;p.kg=0x1200;
    std::vector<char> frame(0x1a38),tool(0x1230);
    auto m=uintptr_t(frame.data()),t=uintptr_t(tool.data());
    put(m,0,uintptr_t(0x1030));put(m,layout.stock.classSource,ItemId{"excavator_21",12});put(m,p.tool,t);
    put(t,8,blade::Path{"excavator_own_bucket",20});put(t,p.kg,1740.f);
    put(m,0x1174,1.f);
    Screen s=sample(0x1000,m,p,{});
    assert(s.machine==m && s.hundredths==174 && s.slope.incline==0);
    assert(!sample(0x1070,m,p,{}).machine);
    put(t,8,blade::Path{"delivered_excavator_bucket",26});
    assert(sample(0x1000,m,p,{}).hundredths==174);
    put(t,8,blade::Path{"excavator_hammer",16});
    assert(sample(0x1000,m,p,{}).hundredths==174);
    put(t,p.kg,0.f);
    assert(sample(0x1000,m,p,{}).hundredths==0);
    // Swap to a different capacity and a custom ID without a "bucket" token.
    std::vector<char> extra(0x1300),spec(0x1400);
    const auto second=uintptr_t(extra.data()),g=uintptr_t(spec.data());
    put(m,p.tool,second);put(second,8,blade::Path{"wide_scoop",10});
    put(second,0xff0,g);put(second,p.kg,3496.f);
    put(g,0x1300,1.4f);put(g,0x1308,-.6f);put(g,0x130c,1.45f);
    assert(sample(0x1000,m,p,s).hundredths==350);
    p.toolSpec=true;
    assert(coupled(m,p).kind==Kind::Bucket && sample(0x1000,m,p,s).hundredths==350);
    put(second,8,blade::Path{"bigbucket",9});
    assert(sample(0x1000,m,p,s).hundredths==350);
    put(g,0x1300,NAN);assert(coupled(m,p).kind==Kind::Other);
    put(g,0x1300,1.4f);put(g,0x130c,-.6f);assert(coupled(m,p).kind==Kind::Other);
    put(g,0x130c,1.45f);put(second,8,blade::Path{"test_bucket",11});
    for(int flag:{0xab8,0x1200}){
        put(g,flag,uint8_t(1));
        assert(coupled(m,p).kind==(flag==0xab8?Kind::Breaker:Kind::Claw));
        assert(sample(0x1000,m,p,s).hundredths==350);
        put(g,flag,uint8_t(0));assert(coupled(m,p).kind==Kind::Bucket);
    }
    put(m,p.tool,uintptr_t(0));assert(sample(0x1000,m,p,{}).hundredths==-1);
    for(int kg=0;kg<99995;kg++)assert(tonnes(float(kg))==(kg+5)/10);
    assert(tonnes(-1)==-1 && tonnes(NAN)==-1 && tonnes(INFINITY)==-1);
    assert(attitude(NAN,1,0).incline<0 && attitude(0,0,0).incline<0);
    assert(warning(20,Alert::Normal)==Alert::Amber);
    assert(warning(19,Alert::Amber)==Alert::Amber && warning(17.9f,Alert::Amber)==Alert::Normal);
    assert(warning(30,Alert::Amber)==Alert::Red && warning(28,Alert::Red)==Alert::Red);
    assert(warning(27.9f,Alert::Red)==Alert::Amber);
    unsigned count=0;
    for(int a=0;a<=180;a++)for(int dir=0;dir<360;dir+=5){
        float k=sinf(a*rad);
        auto att=attitude(k*cosf(dir*rad),cosf(a*rad),k*sinf(dir*rad));
        assert(fabsf(att.incline-a)<.001f);
        s.slope=att;s.alert=warning(s.slope.incline,Alert::Normal);
        s.depthPerception=(count&1)!=0;
        Mock pnt{};
        for(int i=0;i<4;i++)paint(pnt,i,s,i?"-12.34":"DEPTH");
        assert(pnt.n==8 && pnt.lines==14 && pnt.texts[0]=="DEPTH" && pnt.texts[1]=="TONNAGE");
        assert(pnt.texts[2]=="-12.34" && pnt.texts[3]=="1.74 t");
        assert(pnt.texts[4]=="Depth Perception" && pnt.texts[5]==(s.depthPerception?"On":"Off"));
        assert(pnt.colors[5]==(s.depthPerception?rgb(0x48fa87):rgb(0xff5143)));
        if(a>30)assert(pnt.texts[6]=="ROLLOVER");
        if(a<19)assert(pnt.texts[6]=="INCLINE");
        ++count;
    }
    for(bool ring:{false,true})for(bool lock:{false,true})for(bool grade:{false,true}){
        s.rotatorAuto=grade;
        s.depthPerception=ring;s.rotatorFitted=true;s.rotatorLocked=lock;
        Mock m{};m.fitted=true;
        for(int i=0;i<4;++i)paint(m,i,s,i?"-12.34":"DEPTH");
        assert(m.n==10 && m.lines==14 && m.texts[4]=="Depth Perception" && m.texts[6]=="Lock Tilt & Turn");
        assert(m.texts[5]==(ring?"On":"Off") && m.colors[5]==(ring?rgb(0x48fa87):rgb(0xff5143)));
        assert(m.texts[7]==(grade?"Auto":lock?"On":"Off") && m.colors[7]==(grade?rgb(0xffdf34):lock?rgb(0x48fa87):rgb(0xff5143)));
        assert(m.texts[8]=="ROLLOVER");
    }
    puts("PASS. Both status labels, eight green On / red Off / yellow Auto combinations, numeric clearance and no-rotator layout.");
    printf("PASS. Excavator payload, attachment swaps, alert thresholds, %u chassis attitudes, screen bounds.\n",count);
}
inline void ringTests(){
    static_assert(ring.nr==3 && ring.ni==Ring::indices*2+3);
    for(unsigned i=0;i<2*Ring::indices;i+=3){
        const auto a=ring.v[ring.idx[i]],b=ring.v[ring.idx[i+1]],c=ring.v[ring.idx[i+2]];
        const Vec normal=(b.pos-a.pos).cross(c.pos-a.pos);
        assert(normal.dot(a.normal)>0 && normal.dot(b.normal)>0 && normal.dot(c.normal)>0);
        assert(a.color==(i<segments*6?rgb(0xefe0a6):rgb(0x040404)));
    }
    for(unsigned i=0;i<Ring::verts;++i){
        const auto pos=ring.v[i].pos;
        assert(pos.x*pos.x+pos.z*pos.z<=radius*radius+1.e-6f);
        assert(ring.v[i+Ring::verts].color==rimColor);
    }
    Part parts[6]{};
    const char* names[]={"base","house","stick","boom","coupler","bucket_link"};
    for(int i=0;i<6;i++){strcpy(parts[i].name,names[i]);parts[i].rotation.w=1;parts[i].parent=i?0:-1;}
    for(unsigned version=1;version<=4;version++){
        Header h{0x4d474944,version,6,1,3,3};
        Range r{0,0,0,3,0};uint32_t ix[3]={0,1,2};
        std::vector<uint8_t> model(sizeof h+sizeof parts+sizeof r+3*(version==1?24:28)+sizeof ix+8);
        auto b=model.data();append(b,&h,sizeof h);append(b,parts,sizeof parts);append(b,&r,sizeof r);
        b+=3*(version==1?24:28);append(b,ix,sizeof ix);
        Asset a{},copy{};
        assert(a.parse(model.data(),model.size(),true));Part child{};
        assert(mount(a,child));assert(!strcmp(child.name,tag));
        auto parent=a.find("base");assert(child.parent==parent);
        std::vector<uint8_t> data(model.size()+addedBytes(a,ring));appendPanel(a,ring,child,data.data());
        assert(copy.parse(data.data(),data.size(),true) && copy.h.parts==7 && copy.h.ranges==4);
        assert(!mount(copy,child));
        for(int i=1;i<4;i++)assert(safeRange(copy.h,copy.ranges[i]));
    }
    Surface surface{}; int calls=0;
    auto height=[&](float x,float z){++calls;return 30.f+.25f*x-.15f*z;};
    Position tip{13.625,50,24.75};
    auto v=surface.at(1,9,tip,.25f,100,height);
    assert(calls==4 && v.machine==9);
    for(int i=101;i<150;i++)surface.at(1,9,tip,.25f,i,height);
    assert(calls==4);
    surface.at(1,9,tip,.25f,150,height);assert(calls==8);
    assert(v.center.x==tip.x && v.center.z==tip.z);
    assert(fabs(v.center.y-height(tip.x,tip.z)-.025)<.00001);
    auto visible=groundRing(v,8);
    assert(visible.pose.position[2]==tip.z && visible.pose.position[1]==v.center.y);
    for(unsigned i=0;i<segments*2;i++){
        auto q=visible.pose.dir(ring.v[i].pos);
        assert(fabsf(q.dot(visible.pose.y)-Ring::top)<1.e-6f);
    }
    Item item{};item.range=25;
    assert(place(item,25,9,visible) && item.range==25 && item.pose.position[0]==tip.x);
    assert(!place(item,25,10,visible) && item.range==26);
    item.range=25;visible.rock=true;
    assert(place(item,25,9,visible) && item.range==27);
    assert(!place(item,25,9,visible) && item.range==26);
    item.range=25;
    assert(!place(item,25,9,{}) && item.range==26);
    item.range=24;assert(!place(item,25,9,visible) && item.range==24);
    assert(!surface.at(1,9,{NAN,0,0},.25f,250,height).machine);
    assert(!surface.at(1,9,tip,.25f,250,[](float,float){return NAN;}).machine);
    puts("PASS. Raised paper and black rings, DIGM 1–4, sloped terrain, moving teeth, inactive and remote machines.");
}
inline void pileTests(){
    blade::test::Scene a;
    auto& offset=a.p.grains;
    Position tip{.11,4,.12};
    auto flat=[](float,float){return 0.f;};
    Surface surf{};
    auto check=[&](uint64_t now){
        auto t=surf.at(a.w,a.m,tip,.25f,now,flat,offset);
        if(!t.machine)return -1.;
        assert(t.machine==a.m && t.center.x==tip.x && t.center.z==tip.z);
        return t.center.y;
    };
    a.index();
    assert(fabs(check(1)-.025)<.00001);
    // The load can include untagged grains. It is above an air gap.
    a.add({.1f,2.10f,.1f});
    a.add({.1f,.09f,.1f},0,0x04000000u);
    a.add({.1f,.06f,.1f},0,0,0);
    a.index();
    assert(fabs(check(51)-.025)<.00001);
    for(int i=0;i<10;++i)a.add({.12f,.05f+.1f*i,.13f},0,0x90000000u);
    a.add({.1f,1.14f,.1f},0,0x04000000);
    a.add({.37f,1.18f,.12f}); // outside the disc
    a.index();
    assert(fabs(check(101)-1.060)<.0001);
    // A cached pile must still hide the ring the instant the teeth enter.
    tip.y=.3;assert(check(121)==-1);
    tip.y=.55;assert(check(151)==-1);
    tip.y=1.105;assert(check(162)==-1);
    tip.y=1.13;assert(fabs(check(167)-1.060)<.0001);
    tip.y=4;tip.x=.12;
    a.grains.clear();a.index();
    assert(fabs(check(180)-1.060)<.0001); // reuse cached heights
    assert(fabs(check(201)-.025)<.00001); // stationary excavation
    // Traverse a cell boundary without waiting for the cache timeout.
    a.add({.38f,.06f,.12f});
    a.index();tip.x=.38;
    assert(fabs(check(202)-.17)<.0001);
    auto index=32*64+32+1;
    a.links[0]=0; // cycle. Use last recent plane, then fall back safely.
    assert(fabs(check(252)-.17)<.0001 && surf.pile.visited==1);
    assert(fabs(check(353)-.025)<.00001);
    a.heads[index]=100000;
    assert(fabs(check(403)-.025)<.00001 && surf.pile.visited==0);
    a.grains.clear();
    for(int i=0;i<500000;i++)a.add({-4.f,.1f,2.f});
    a.add({.39f,.06f,.12f});a.index();
    assert(fabs(check(503)-.17)<.0001 && surf.pile.visited==1);
    for(unsigned i=0;i<Pile::visitLimit+1;i++)a.add({.39f,.16f,.12f});
    a.index();
    assert(fabs(check(553)-.27)<.0001 && surf.pile.visited==Pile::visitLimit);
    // Displaced tip and two overlapping layers on a sloping base.
    a.grains.clear();
    tip={-.032,2,-.033};
    for(int i=1;i<=7;i++)a.add({-.05f,.10f*i,-.08f});
    a.add({-.09f,.95f,.13f});
    a.add({-.01f,1.80f,.01f});
    a.index();
    auto slope=[](float x,float z){return -.18f*x+.60f*z;};
    auto raised=surf.at(a.w,a.m,tip,.25f,701,slope,offset);
    auto c=Vec{float(tip.x),float(raised.center.y),float(tip.z)};
    assert(c.y>.78f && c.y<1.1f);
    assert(raised.sx==0 && raised.sz==0);  // Deep pile over a buried slope
    auto pileRing=groundRing(raised,8);
    assert(pileRing.machine && pileRing.pose.y.y==1);
    for(auto& g:a.grains)if(g.p.y<1.5f)
        assert((c-g.p).dot(Vec{-raised.sx,1,-raised.sz})>.08f);
    // Empty and unverified particle data must not suppress the original ring.
    assert(fabs(surf.at(a.w,a.m,tip,.25f,801,flat,0).center.y-.025)<.00001);
    assert(tonnes(1216.f)==122 && tonnes(0.f)==0 && tonnes(1469.f)==147);
    puts("PASS. Loose piles, air gaps, carried material, buried teeth, sloping rim, cache, bounded work, invalid index, native payload rounding.");
}
inline void projectionTests(){
    Surface s{};
    int lookups=0;
    auto flat=[&](float,float){++lookups;return 0.f;};
    auto sample=[&](double y,bool cut=false){return s.at(1,9,{0,y,0},.25f,100,flat,0,cut);};
    assert(sample(1).machine && !sample(.059).machine && !sample(0).machine);
    assert(!sample(-.3).machine && !sample(.07).machine && sample(.081).machine);
    assert(sample(.07).machine && !sample(.06).machine);
    for(int i=0;i<500;i++)assert(!sample(i%2?.079:.059).machine);
    assert(lookups==4 && sample(.2).machine);
    assert(!sample(.5,true).machine && lookups==4);
    assert(sample(.5).machine && lookups==8);
    const auto anchor=sample(1);
    assert(!groundRing(anchor,0).machine && !groundRing({},1).machine);
    // Count only faces pointing toward the camera. The edge-on view
    // must still cover a usable vertical span from above and below.
    const auto ringPose=groundRing(anchor,1).pose;
    unsigned views=0;
    for(int az=0;az<360;az+=5)for(int el=-90;el<=90;el++){
        const float yaw=az*rad,pitch=-el*rad;
        Vec front{sinf(yaw)*cosf(pitch),sinf(pitch),-cosf(yaw)*cosf(pitch)};
        Vec right{cosf(yaw),0,sinf(yaw)},up=right.cross(front);
        float x0=1,x1=-1,y0=1,y1=-1;
        for(unsigned i=0;i<Ring::indices;i+=3){
            const auto a=ringPose.dir(ring.v[ring.idx[i]].pos);
            const auto b=ringPose.dir(ring.v[ring.idx[i+1]].pos);
            const auto c=ringPose.dir(ring.v[ring.idx[i+2]].pos);
            if((b-a).cross(c-a).dot(a+front*8)>=0)continue;
            for(Vec v:{a,b,c}){
                const float z=8+v.dot(front);
                const float u=v.dot(right)/z,w=v.dot(up)/z;
                x0=fminf(x0,u);x1=fmaxf(x1,u);y0=fminf(y0,w);y1=fmaxf(y1,w);
            }
        }
        assert(x1-x0>.036f && y1-y0>.0034f);
        const float ratio=(y1-y0)/(x1-x0);
        if(el==0)assert(ratio>.09f && ratio<.12f);
        if(el==90)assert(fabsf(ratio-1.f)<.001f);
        ++views;
    }
    unsigned count=0;
    for(int ix=-12;ix<=12;ix++)for(int iz=-12;iz<=12;iz++){
        float sx=.25f*ix,sz=.25f*iz;
        Surface surface{};
        auto height=[&](float x,float z){return 27.f+sx*x+sz*z;};
        for(double h:{24.,26.9,27.05,27.09,27.17,28.,35.}){
            const auto a=surface.at(1,2,{0,h,0},.25f,100,height);
            const auto t=groundRing(a,8);
            Item draw{};draw.range=25;
            bool visible=h>27.08;
            assert(place(draw,25,2,t)==visible && draw.range==(visible?25:26));
            ++count;
            if(!visible)continue;
            const auto& pose=draw.pose;
            assert(pose.position[0]==0 && pose.position[2]==0 && fabs(pose.position[1]-27.025)<1.e-6);
            assert(pose.y.y>0 && pose.x.cross(pose.y).dot(pose.z)>0);
            const auto normal=Vec{-sx,1,-sz}*(1.f/sqrtf(1+sx*sx+sz*sz));
            const float size=sqrtf(pose.y.dot(pose.y));
            assert(size>0 && size<1.00001f);
            for(unsigned i=0;i<Ring::verts;i++){
                const auto q=pose.dir(ring.v[i].pos);
                assert(fabsf(q.dot(normal)-ring.v[i].pos.y*size)<1.e-6f);
                assert(pose.position[1]+q.y<h);
            }
        }
    }
    printf("PASS. Ground ring, tooth clearance, auto-hide and lift across %u surface cases, visible rim across %u views.\n",count,views);
}
inline void benchmark(){
    Surface point{};unsigned lookups=0;
    auto begin=std::chrono::steady_clock::now();
    volatile double result=0;
    const int ticks=600000;
    for(int i=0;i<ticks;i++){
        auto t=point.at(1,2,{12.375+double(i%300)/60.,38.,16.2},.25f,uint64_t(i)*1000/60,
                   [&](float x,float z){++lookups;return 29.f+x*.1f+z*.15f;});
        result+=groundRing(t,11).pose.position[1];
    }
    auto end=std::chrono::steady_clock::now();
    printf("Offline ring placement %.1f ns/tick. %u mock height lookups, %d ticks. Excludes game queries, synchronization and rendering.\n",
        std::chrono::duration<double,std::nano>(end-begin).count()/ticks,lookups,ticks);
    assert(result>0 && lookups<=ticks*4);
}
}
