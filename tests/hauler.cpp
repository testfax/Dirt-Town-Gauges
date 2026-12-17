#include "hauler_cab.hpp"
#include <cassert>
#include <cstdio>
#include <chrono>
#include <vector>
#include <limits>
#include <algorithm>
using namespace bucket;
using namespace bucket::hauler;
namespace {
using Clock=std::chrono::steady_clock;
template<typename T>void put(uintptr_t addr,T v){memcpy((void*)addr,&v,sizeof v);}
template<typename T,size_t N>blade::Span span(T(&a)[N]){
    return {uintptr_t(a),uintptr_t(a)+sizeof a,uintptr_t(a)+sizeof a};
}
void near(double a,double b,double eps=.0001){assert(fabs(a-b)<eps);}
static uint8_t site[0x29000]{},rig[0x2000]{},spec[0xa00]{},containers[0x340*2]{};
static uint32_t grains[2][countersPerBed]{};
static uint8_t materials[16][0x170]{};
static float cell[512][8]{};
static double extra[]={.25,.75};
static float loads[]={56892,47574,14306,22115,14025,22140};
static Pose wheels[6]{};
uintptr_t w=uintptr_t(site),m=uintptr_t(rig),r=uintptr_t(containers)+0x340+0x108;
static Mesh b;
static Mount mt;
static Item group[slots+5];
static ItemList list{group,group+slots+5,group+slots+5};
void rigTests(){
    near(dialClearance({125,36,-52},baseDepth),baseDepth+11.66f,1);
    near(dialClearance({-125,42,-79},baseDepth),maximumDepth);
    near(dialClearance({0,35,-74},baseDepth),baseDepth);
    near(dialClearance({125,35,-166},baseDepth),baseDepth);
    for(unsigned ver=1;ver<=4;ver++)for(bool blender:{false,true}){
        Header h{0x4d474944,ver,6,3,3,9};
        Part parts[]={{"front",-1,{},{0,0,0,1}},
            {"cab_seat",0,{0,0,-1},{0,0,0,1}},{"cab_wheel",0,{0,0,-.4f},{0,0,0,1}},
            {"cab_needle_rev",0,{.125f,0,0},{0,0,0,1}},
            {"cab_needle_speed",0,{-.125f,0,0},{0,0,0,1}},
            {"cab_lever_hoist",0,{},{0,0,0,1}}};
        if(blender)for(auto& p:parts)p.pivot={p.pivot.z,p.pivot.x,p.pivot.y};
        Range ranges[]={{3,1,0,3,0},{4,1,3,3,0},{0,1,6,3,0}};
        unsigned ix[]={0,1,2,0,1,2,0,1,2};
        Vertex v[3]{};
        uint8_t raw[1024]{},*ptr=raw;
        append(ptr,&h,sizeof h);append(ptr,parts,sizeof parts);append(ptr,ranges,sizeof ranges);
        append(ptr,v,ver==1?72:sizeof v);append(ptr,ix,sizeof ix);
        if(ver==4)ptr+=16;
        Asset a;
        assert(a.parse(raw,ptr-raw,true));
        Part child{};
        assert(fitCab(a,mt,child) && named(child,tag) && child.parent==0);
        near(mt.unit,.001);near(mt.dialDepth,baseDepth);
        Vec x=mt.plane[Speed].x;
        near(mt.plane[Speed].t.dot(x),-.11732);
        near(mt.plane[Roll].t.dot(x),.11732);
        near(mt.plane[Body].t.dot(x),-.401);
        near(mt.plane[Journey].t.dot(x),-.310);
        near(mt.plane[Balance].t.dot(x),.310);
        near(mt.roofDrop[0],118);near(mt.roofDrop[1],118);
        near(mt.plane[Body].x.dot(mt.plane[Body].x),.73f*.73f);
        near(mt.plane[Journey].x.dot(mt.plane[Journey].x),.765f*.765f);
        for(unsigned i=0;i<Stations;i++){
            auto p=mt.plane[i];float n=1/mountScale(i);
            assert(blade::basis(p.x*n,p.y*n,p.z*n));
        }
        if(ver>=2){
            // A projecting dashboard lip on just one side must pull both
            // faces forward by the same amount. Glass should be ignored.
            auto* vv=const_cast<Vertex*>(a.vertices);
            vv[2].pos=blender?Vec{-.08f,.125f,.043f}:Vec{.125f,.043f,-.08f};
            Mount trim{};
            assert(fitCab(a,trim,child) && trim.dialDepth==maximumDepth);
            near(trim.plane[Speed].t.dot(x),-trim.plane[Roll].t.dot(x));
            auto* rr=const_cast<Range*>(a.ranges);
            rr[2].material=5;
            assert(fitCab(a,trim,child) && trim.dialDepth==baseDepth);
            rr[2].material=1;
            vv[2].pos={};
        }
        assert(b.build(mt) && b.nr==slots);
        for(unsigned j=0;j<b.ni;j++)assert(b.idx[j]<b.nv);
        std::vector<uint8_t> data(ptr-raw+addedBytes(a,b));
        appendPanel(a,b,child,data.data());removeNeedles(a,mt,data.data());
        Asset out;
        assert(out.parse(data.data(),data.size(),true));
        assert(out.h.ranges==slots+3 && out.h.parts==7 && out.find(tag)==6);
        for(auto j=0;j<6;j++)assert(out.indices[j]==0 && a.indices[j]==ix[j]);
        assert(!memcmp(out.indices+6,ix+6,12));
        assert(!fitCab(out,mt,child));
        parts[5].name[0]='_';memcpy(raw+sizeof h,parts,sizeof parts);
        assert(!fitCab(a,mt,child));
    }
    printf("PASS. Eight synthetic cab fits, DIGM 1-4, both model axis conventions, untouched stock ranges. %u vertices, %u static and reusable triangles.\n",b.nv,b.ni/3);
}
void telemetry(){
    auto s=uintptr_t(spec);
    put(m+0x1158,s);put(m+0x1168,20u);
    put(s+0x814,45.f);
    put(s+0x860,Box{1,1,0,.25f,2,2,-2,-2,.5f,0});
    put(w+layout.hauler.f.counts,span(grains));
    put(w+layout.hauler.f.materials,span(materials));
    put(w+0x16000,span(containers));put(m+0xfe0,1);
    put(r+16,.25f);put(r+20,.25f);put(r+32,span(cell));put(r+0x88,span(extra));
    cell[0][0]=500;cell[0][4]=1;cell[0][5]=1;cell[1][6]=2;cell[1][7]=4;
    near(recorded(w,1),1.5);assert(recorded(w,-1)<0 && recorded(w,2)<0);
    auto bad=span(cell);bad.end++;put(r+32,bad);assert(recorded(w,1)<0);
    bad.end=bad.capacity=bad.first+8193*32;put(r+32,bad);assert(recorded(w,1)<0);put(r+32,span(cell));
    put(m+0x6ac,-10.f);put(m+0x1390,-40*rad);put(m+0x1394,1.47f*rad);
    put(m+0x13ac,12600.f);put(m+0x13a0,-1.06f);put(m+0x13a4,-.34f);
    put(m+0x260,span(loads));put(m+0xf8,span(wheels));
    put(m+0x12a0,Vec{1,0,0});put(m+0x1300,Vec{.8f,0,.6f});
    for(int i=0;i<6;i++){
        float sign=i%2?-1:1;
        wheels[i].position[0]=i>=2?.8*sign:sign;
        wheels[i].position[2]=i>=2?.6*sign:0;
    }
    Fleet fleet;
    hauler::Profile profile{1,1,1,true,true};
    auto sample=[&](unsigned t){
        Readout v{};
        put(w+0x16d44,t);
        assert(fleet.update(w,m,t,profile,v));
        return v;
    };
    auto v=sample(1000);
    near(v.speed,36);near(v.kg,12600);near(v.tip,1.47);near(v.volume,1.5);near(v.free,14.5);
    near(v.front,-1.06);near(v.rear,-.34);
    near(v.frontAxle,10446600./177052);near(v.left,8522300./177052);
    assert(v.turning && v.alert==excavator::Alert::Normal);
    cell[0][4]=9;
    assert(!fleet.update(w,m,1049,profile,v));
    put(m+0x1390,36*rad);put(m+0x13a4,21.f);put(m+0x12e0,XYZ{0,0,.5});
    v=sample(1050);near(v.km,.0005,.000001);near(v.volume,1.5);
    assert(v.turning && v.alert==excavator::Alert::Amber);
    put(m+0x1390,33*rad);put(m+0x13a4,-31.f);put(m+0x1394,50*rad);
    v=sample(1250);near(v.volume,2);near(v.free,14);
    assert(!v.turning && v.alert==excavator::Alert::Red);
    put(m+0x13ac,9600.f);v=sample(1500);near(v.tonnes,3);near(v.rate,6);
    put(m+0x13ac,10000.f);v=sample(1550);near(v.tonnes,3);
    put(m+0x13ac,9500.f);v=sample(1600);near(v.tonnes,3.1);
    assert(fleet.update(w,0,1650,profile,v));
    put(m+0x12e0,XYZ{1000,0,0});
    v=sample(3000);near(v.tonnes,3.1);near(v.rate,0);near(v.km,.0005,.000001);
    put(m+0x1394,1.5f*rad);put(m+0x13ac,1000.f);
    v=sample(3100);near(v.tonnes,11.6);
    put(m+0x13ac,0.f);v=sample(3150);near(v.tonnes,11.6);near(v.volume,0);near(v.free,16);
    put(m+0x13ac,14000.f);v=sample(3200);near(v.volume,2);near(v.free,14);
    put(m+0x1394,30*rad);put(m+0x13ac,0.f);
    v=sample(3300);near(v.tonnes,25.6);near(v.hourly,25.6*3600/.9,.02);
    put(m+0x1168,22u);v=sample(3400);near(v.tonnes,0);
    put(m+0x1168,20u);v=sample(3500);near(v.tonnes,25.6);
    put(m+0x260,blade::Span{});put(m+0x1314,-1.f);
    v=sample(1);near(v.tonnes,0);assert(v.frontAxle<0 && v.left<0 && v.alert==excavator::Alert::Red);
    put(m+0x260,span(loads));put(m+0x1314,1.f);
    puts("PASS. Six live wheel positions and loads, signed motion, records and extras, update limits, capacity, alarms, repeated dumping, partial unload, reseating, body swaps and reloads.");
}
void reset(){
    for(unsigned i=0;i<slots;i++){
        auto& a=group[i+2];
        a.range=uint16_t(35+i);a.pose={};
        a.pose.x.x=a.pose.y.y=a.pose.z.z=1;
    }
}
void bedVolume(){
    Fleet fleet{};
    hauler::Profile profile{1,1,1,true,true};
    // Reuse the telemetry rig, with a 16 m3 bed. Check the actual display
    // digits in both rows, including the unavailable-reading glyphs.
    put(m+0x1394,0.f);put(m+0xfe0,1);
    memset(cell,0,sizeof cell);extra[0]=extra[1]=0;
    auto sample=[&](unsigned now,float kg,float used,float remaining){
        Readout v{};
        put(w+0x16d44,now);put(m+0x13ac,kg);
        assert(fleet.update(w,m,now,profile,v));
        near(v.volume,used);near(v.free,remaining);
        auto frame=display(m,v);
        auto row=[&](float y,float expected){
            unsigned n=expected>=0?unsigned(expected*10+.5f):0;
            unsigned j=0;
            for(const auto& a:frame.sprites)if(a.station==Body && a.offset.y==y){
                auto symbol=expected<0?unsigned(j<=2?Dash:Hidden):
                    (j<2 || n?unsigned(Zero)+n%10:unsigned(Hidden));
                assert(a.shape==symbol);
                n/=10;++j;
            }
            assert(j==4);
        };
        row(65,used);row(92,remaining);
    };
    grains[0][0]=16000; // Different truck must not contribute.
    sample(100,0,0,16);
    grains[1][0]=800;grains[1][15]=400;
    sample(150,2300,1.5f,14.5f);
    grains[1][0]=grains[1][15]=0;
    extra[0]=1;cell[0][4]=8; // settled, unchanged total
    sample(400,2300,1.5f,14.5f);
    grains[1][2]=2800;
    sample(650,8100,5,11);
    grains[1][2]=12400;
    sample(900,27000,17,0);
    put(m+0x1394,33*rad);
    grains[1][2]=400;
    sample(1150,3100,2,14);
    sample(1200,0,0,16); // stale grain and record data during unloading
    sample(1250,.49f,0,16);
    put(m+0x1394,0.f);grains[1][2]=0;
    sample(1300,2200,1.5f,14.5f);
    put(m+0xfe0,0);sample(1350,30000,20,0);
    put(m+0xfe0,1);sample(1400,2200,1.5f,14.5f);
    auto bad=span(grains);bad.end-=4;
    put(w+layout.hauler.f.counts,bad);
    sample(1650,2200,-1,-1);
    sample(1700,0,0,16);
    put(w+layout.hauler.f.counts,blade::Span{});
    sample(1750,2200,1.5f,14.5f);
    extra[0]=0;cell[0][4]=0;
    sample(2000,1800,-1,-1);
    put(w+layout.hauler.f.counts,span(grains));
    grains[1][1]=800;sample(2250,1800,1,15);
    put(m+0x1158,uintptr_t(0));sample(2300,1800,1,-1);
    put(m+0x1158,uintptr_t(spec));sample(2350,1800,1,15);
    profile.volume=false;sample(2400,1800,-1,-1);
    sample(2450,0,0,16);
    puts("PASS. Volume and Remaining digits through loose loading, settling, mixed loads, overfill, partial dump, empty, refill, bed switch and unavailable data.");
}
void drawings(){
    reset();auto invalid=display(0,{});
    assert(invalid.used==slots);
    group[4].range=12;
    assert(!present(35,&list,0,mt,invalid) && group[2].pose.position[0]==0);
    reset();
    assert(present(35,&list,2,mt,display(0,{}),false));
    for(unsigned j=0;j<slots;j++)assert(group[j+2].range==35+Hidden);
    group[1].range=201;group[slots+2].range=202;
    static Readout v;
    for(int i=0;i<=800;i++){
        v.speed=i*.1f;v.tip=i*.1f;
        v.front=-i*.1f;v.rear=i*.1f;v.left=i/8.f;v.frontAxle=100-v.left;
        v.alert=excavator::warning(i*.1f,v.alert);
        v.targetRate=i%2?0.f:.5f*(1+(i/2)%199);
        auto f=display(1,v);assert(f.used==slots);
        assert(f.sprites[23-Stations].shape==(v.targetRate?Automatic:Hidden));
        if(!v.targetRate)for(unsigned j=24;j<=26;j++)assert(f.sprites[j-Stations].shape==Hidden);
        else {
            unsigned halves=unsigned(v.targetRate*2);
            assert(f.sprites[24-Stations].shape==Zero+5*(halves%2));
            assert(f.sprites[25-Stations].shape==Zero+(halves/2)%10);
            assert(f.sprites[26-Stations].shape==(halves<20?unsigned(Hidden):Zero+halves/20));
        }
        reset();
        assert(present(35,&list,2,mt,f));
        assert(group[1].range==201 && group[slots+2].range==202);
        for(auto a:f.sprites){
            assert(a.shape<Shapes && a.station<Stations);
            assert(isfinite(a.stretch) && a.stretch>0);
            if(a.shape==Hoist){
                auto bed=f.sprites[20-Stations];
                assert(bed.shape==Bed);
                near(a.offset.x+a.cosine*a.stretch*50,bed.offset.x-57*bed.cosine);
                near(a.offset.y+a.sine*a.stretch*50,bed.offset.y-57*bed.sine);
            }
            if(a.shape!=Bed)continue;
            auto range=b.ranges[Bed];
            for(unsigned j=0;j<range.count;j++){
                Vec pt=b.v[b.idx[range.first+j]].pos*(1/mt.unit);
                float x=a.offset.x+a.cosine*pt.x-a.sine*pt.y;
                float y=a.offset.y+a.sine*pt.x+a.cosine*pt.y;
                assert(fabsf(x)<84 && y>(v.targetRate?-92:-113) && y<-3);
            }
        }
    }
    puts("PASS. 801 speed, raised bed, roll and balance settings. Fixed slots, retained neighbors, corrupted draw rejection and bed clearance.");
}
template<typename F>void bench(const char* name,int rounds,F task){
    auto a=Clock::now();
    for(int i=0;i<rounds;i++)task(i);
    auto elapsed=std::chrono::duration<double,std::micro>(Clock::now()-a).count()/rounds;
    printf("%s, %d iterations, mean %.3f us.\n",name,rounds,elapsed);
}
void cost(){
    volatile float guard=0;
    Fleet fleet;
    hauler::Profile profile{1,1,1,true,true};
    View frame{};
    put(m+0x13ac,5000.f);
    bench("Active sample + gauge preparation including 512 cells every fifth update",100000,[&](int i){
        Readout v{};
        put(m+0x1394,(i%50)*rad);
        assert(fleet.update(w,m,5000+i*50,profile,v));frame=display(m,v);
        guard+=v.volume+frame.sprites[i%70].cosine;
    });
    bench("Restore simulated game records + place instruments",100000,[&](int i){
        reset();assert(present(35,&list,2,mt,frame));guard+=group[2+i%slots].pose.position[0];
    });
    assert(guard>0);
    puts("Host-only timing excludes native mesh emission, engine draw submission, locks and GPU work.");
}
}
#include "fixtures.hpp"
int main(){mockFields(layout);rigTests();telemetry();bedVolume();drawings();cost();}
