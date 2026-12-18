#include <initializer_list>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cassert>
#include <cstdarg>
#include "controls.hpp"
#include "excavator.hpp"
#include "script_screen.hpp"
#include "rock_surface.hpp"
#include "excavator_page.hpp"
#include "preferences.hpp"
#include "rotator.hpp"
using namespace bucket;
#define __try try
#define __except(x) catch(...)
using LONG=int;
using SRWLOCK=int;
#define SRWLOCK_INIT 0
static int InterlockedExchange(volatile int *v,int n){int o=*v;*v=n;return o;}
void AcquireSRWLockExclusive(int*){}
void ReleaseSRWLockExclusive(int*){}
void AcquireSRWLockShared(int*){}
void ReleaseSRWLockShared(int*){}
uint64_t now=0;
uint64_t GetTickCount64(){return now;}
uintptr_t game;
struct Api {
    int local=0,sim=0,online=0;
    int Session(int* p){*p=local;return online;}
    int Simulator(uintptr_t,uintptr_t){return sim;}
    uintptr_t current;uintptr_t Controlled(uintptr_t){return current;}void Log(const char*,const char* s,...){puts(s);}} fake,*ml=&fake;
const char* MOD="test";
struct Input {bool value;bool pressed(){bool v=value;value=false;return v;}}actions[10];
#include "rotator_runtime.hpp"
#include "excavator_runtime.hpp"
namespace digger {
void tick(uintptr_t site){tick(site,site && read<int>(site+layout.playerMode)==2?ml->Controlled(site):0);}
}
using namespace bucket::excavator;
uint8_t raw[0x26000]{},machine[0x2050]{},attachment[0x2000]{};
uintptr_t scene=uintptr_t(raw),m=uintptr_t(machine),tool=uintptr_t(attachment);
int n=0;
float terrain(uintptr_t site,float x,float z){assert(site==scene);n++;return 25.f+.4f*x-.3f*z;}
uintptr_t selectMachine(uintptr_t site,uintptr_t machine){return site==scene?machine:0;}
unsigned poseReads=0,finished=0;
blade::Span variants[5]{};
double rockX=12.5;
Pose* bodyPose(Pose* pose,uintptr_t physics,uint32_t id){
    ++poseReads;
    assert(physics==scene+0x4a20 && !(uintptr_t(pose)&31));
    *pose={};
    pose->x={1,0,0};pose->y={0,1,0};pose->z={0,0,1};
    pose->position[0]=id<4?rockX:10000.;
    pose->position[1]=id==2?30.:27.;
    pose->position[2]=19.25;
    return pose;
}
void finish(uintptr_t,Item*,unsigned){++finished;}
int texts=0,lines=0;
int stateCalls=0;
bool on=false,automatic=false;
float clipY=0;
void clip(void*,const Point* a,const Point* b,bool intersect){
    assert(a->x==0 && b->x==504 && b->y==520 && intersect);clipY=a->y;
}
void checkChart(float y){
    Point a{0,100},b{504,520};
    digger::diagramClip((void*)1,&a,&b,true);
    assert(clipY==y && a.y==100);
    a.y=99;digger::diagramClip((void*)1,&a,&b,true);assert(clipY==99);
}
void add(void*,void*,float,const Point* pos,Color c,const char* str,const char*,float,const void*){
    if(!strcmp(str,"On") || !strcmp(str,"Off") || !strcmp(str,"Auto")){
        automatic=!strcmp(str,"Auto");
        on=!strcmp(str,"On");
        assert(c==(automatic?rgb(0xffdf34):on?rgb(0x48fa87):rgb(0xff5143)));
        assert(pos->y==99 || pos->y==140 || pos->y==68);
        stateCalls++;
    }
    texts++;
}
void line(void*,const Point*,const Point*,Color,float){lines++;}
uint64_t size(void*,float s,float,float,const char* str,const char*,const char**){Point p{.58f*s*strlen(str),s};uint64_t k;memcpy(&k,&p,8);return k;}
template<class T>void put(uintptr_t b,size_t i,T v){memcpy((void*)(b+i),&v,sizeof(v));}
#include "fixtures.hpp"
#include "tiltrotator.hpp"
#include "screen_pages.hpp"
int main(){mockFields(layout);
  game=uintptr_t(terrain)-0x100000;auto& p=layout.excavator;
  p.table=10;p.tool=0x1a20;p.kg=0x1200;p.ground=uintptr_t(terrain)-game;
  p.line=uintptr_t(line)-game;p.measure=uintptr_t(size)-game;
  layout.playerMode=0x154f0;
  put(scene,layout.playerMode,2);put(scene,0x3a54,.25f);
  p.grains=0x4f58;p.cutForce=0x19c4;p.toolSpec=true;
  put(scene,0x3a44,4u);put(scene,0x3a48,4u);
  put(scene,0x3a64,46);put(scene,0x3a68,74);
  int heads[16];memset(heads,0xff,sizeof heads);heads[10]=3;
  int links[4]={-1,0,1,2};
  blade::Grain grains[4]{};
  for(unsigned i=0;i<4;++i){
      grains[i].p={12.04f,24.15f+.1f*i,19.04f};
      grains[i].active=1;
  }
  grains[3].p.y=36.1f;
  auto bind=[](unsigned offset,void* data,size_t bytes){
      uintptr_t begin=uintptr_t(data);
      put(scene,offset,blade::Span{begin,begin+bytes,begin+bytes});
  };
  bind(0x25b88,heads,sizeof heads);bind(0x25ba0,links,sizeof links);
  bind(p.grains,grains,sizeof grains);
  put(m,0,game+p.table);put(m,layout.stock.classSource,ItemId{"excavator_3",11});put(m,p.tool,tool);put(tool,8,blade::Path{"excavator_own_bucket",20});put(tool,p.kg,1740.f);
  put(m,0x1164,0.f);put(m,0x1174,1.f);put(m,0x1184,0.f);
  put(m,0x1960,Position{12,36,19});
  LiveMesh mesh{};LivePart parts[5]{};uint8_t ranges[51*44]{};
  parts[4].name=tag;parts[4].len=strlen(tag);
  mesh.parts=parts;mesh.partEnd=parts+5;mesh.ranges=ranges;mesh.rangeEnd=ranges+sizeof ranges;
  put(uintptr_t(ranges),48*44,4u);put(uintptr_t(ranges),49*44,4u);put(uintptr_t(ranges),50*44,4u);
  put(m,0x588,&mesh);ml->current=m;
  digger::markerReady=true;digger::mountLog=1;digger::oldItem=(void*)finish;
  digger::oldClip=(void*)clip;digger::enlarged=true;
  digger::screenReady=true;digger::oldSource=(void*)selectMachine;
  for(auto& x:digger::oldText)x=(void*)add;
  assert(digger::identify(scene,m)==m && digger::cab.hundredths==174);
  Point pos{};
  for(auto fun:{digger::text<0>,digger::text<1>,digger::text<2>,digger::text<3>})
    fun((void*)1,(void*)2,24,&pos,0,texts?"-1.17":"DEPTH",nullptr,0,nullptr);
  checkChart(144);
  assert(texts==8 && lines==14 && stateCalls==1 && !on);
  auto checkStatus=[&](bool expected,uintptr_t vehicle){
      int calls=stateCalls;
      assert(digger::identify(scene,vehicle)==vehicle);
      digger::text<1>((void*)1,(void*)2,24,&pos,0,"-1.17",nullptr,0,nullptr);
      assert(stateCalls==calls+1 && expected==on);
  };
  for(int i=0;i<10000;i++){now+=16;digger::tick(scene);}assert(n==0 && !digger::ground.pile.world);
  auto item=[](){Item a{};a.range=48;a.rest[0]=10;digger::item(m,&a,0);return a;};
  Item spare{};spare.range=50;spare.rest[0]=10;digger::item(m,&spare,0);assert(spare.range==49);
  assert(item().range==49);
  actions[2].value=true;digger::tick(scene);
  assert(item().range==48 && item().pose.position[0]==12 && item().pose.position[2]==19 && n==4);
  checkStatus(true,m);
  uint8_t otherCab[sizeof machine]{};
  memcpy(otherCab,machine,sizeof machine);
  checkStatus(false,uintptr_t(otherCab));
  checkStatus(true,m);
  assert(digger::ground.pile.visited==4 && digger::ground.pile.cached.raised);
  assert(item().pose.position[1]>24.43 && item().pose.position[1]<24.50);
  for(int i=0;i<10000;i++){now+=16;digger::tick(scene);}
  assert(n==10004);
  put(m,0x1960,Position{12,24.15,19});digger::tick(scene);
  assert(!digger::target.machine && item().range==49 && (digger::enabledMachine()==m));
  checkStatus(true,m);
  put(m,0x1960,Position{12,26,19});digger::tick(scene);
  assert(item().range==48 && (digger::enabledMachine()==m));
  put(m,p.cutForce,20937.f);
  int before=n;
  for(int i=0;i<120;i++){now+=16;digger::tick(scene);assert(item().range==49 && (digger::enabledMachine()==m));}
  assert(n==before && digger::identify(scene,m)==m && digger::cab.hundredths==174);
  checkStatus(true,m);
  put(m,p.cutForce,0.f);digger::tick(scene);
  assert(item().range==48 && n==before+4);
  assert(item().pose.position[0]==12 && item().pose.position[2]==19);
  assert(item().pose.y.y>.9999f);
  put(m,0x1960,Position{12,24.10,19});digger::tick(scene);
  assert(item().range==49);
  actions[2].value=true;digger::tick(scene);
  put(m,0x1960,Position{12,26,19});digger::tick(scene);
  assert(item().range==49 && !(digger::enabledMachine()==m));
  actions[2].value=true;digger::tick(scene);assert(item().range==48 && (digger::enabledMachine()==m));
  uint8_t second[0x1300]{},shape[0x1400]{};
  auto other=uintptr_t(second),spec=uintptr_t(shape);
  put(other,8,blade::Path{"wide_scoop",10});put(other,0xff0,spec);put(other,p.kg,3420.f);
  put(spec,0x1300,1.6f);put(spec,0x1308,-.45f);put(spec,0x130c,1.2f);
  put(m,p.tool,other);assert(item().range==49);
  put(m,0x1960,Position{12.01,35,19.01});
  int calls=n;digger::tick(scene);
  assert(n==calls+4 && digger::target.tool==other);
  assert(item().range==48 && item().pose.position[0]==12.01 && item().pose.position[2]==19.01);
  assert(digger::identify(scene,m)==m && digger::cab.hundredths==342);
  auto load=[](){assert(digger::identify(scene,m)==m);return digger::cab.hundredths;};
  auto pose=[](double x,double y,double z){
      Pose frame{};
      frame.x={1,0,0};frame.y={0,0,1};frame.z={0,-1,0};
      frame.position[0]=x;frame.position[1]=y;frame.position[2]=z;
      return frame;
  };
  auto span=[](void* data,size_t bytes){
      auto b=uintptr_t(data);return blade::Span{b,b+bytes,b+bytes};
  };
  p.toolTips=p.heldRocks=true;
  ToolBox chisels[]={{{0,0,0},{.1f,.1f,.1f},0},{{.25f,.5f,1},{.1f,.1f,.5f},0}};
  put(spec,0xa60,span(chisels,sizeof chisels));put(spec,0xa90,1);
  put(spec,0xab8,uint8_t(1));put(other,p.kg,0.f);put(m,p.cutForce,15000.f);
  put(other,0x1060,pose(13,34,20));digger::tick(scene);
  assert(load()==0 && item().range==48 && item().pose.position[0]==13.25 && item().pose.position[2]==20.5);
  put(other,0x1060,pose(13,25,20));digger::tick(scene);
  assert(item().range==49 && (digger::enabledMachine()==m) && load()==0);
  put(other,0x1060,pose(13,34,20));digger::tick(scene);assert(item().range==48);
  // Real IDs include generation bits. Model a second claw, a duplicate
  // constraint, two caught rocks, and an unrelated heavier rock nearby.
  uint8_t clawBytes[0x1500]{},clawSpec[0x1400]{},worldBytes[0x200]{};
  const auto claw=uintptr_t(clawBytes),g=uintptr_t(clawSpec),world=uintptr_t(worldBytes);
  put(claw,0xff0,g);put(g,0x1200,uint8_t(1));
  put(claw,0x13f8,uintptr_t(0x10000));put(claw,0x125c,91u);
  put(scene,0x4a48,world);put(world,0x38,world);
  ToolBox jaw[]={{{0,0,.2f},{.1f,.1f,.1f},0},{{-.25f,.25f,1},{.15f,.1f,.5f},0},
                 {{.75f,.25f,1},{.15f,.1f,.5f},0}};
  for(unsigned i=0;i<2;++i){
      put(g,0x1220+i*16,Vec{.25f,0,.5f});put(g,0x1298+i*24,span(jaw,sizeof jaw));
      put(claw,0x12e0+i*96,pose(12+2*i,33,19));
  }
  uint32_t joints[4][12]={{92,3},{91,0x800001},{91,0x800001},{91,2}};
  uint32_t index[4]={0,2,1,3};
  uint8_t stones[3][0x480]{};
  put(scene,0x115f0,uintptr_t(index));bind(0x11590,stones,sizeof stones);
  unsigned ids[]={2,0x800001,3};float kg[]={2874.9f,2400.8f,11200.f};
  for(unsigned i=0;i<3;++i){
      put(uintptr_t(stones[i]),0,ids[i]);put(uintptr_t(stones[i]),0x28,kg[i]);
      put(uintptr_t(stones[i]),0x1be,uint8_t(1));
  }
  put(m,p.tool,claw);assert(item().range==49);digger::tick(scene);
  assert(load()==0 && item().range==48 && item().pose.position[0]==13 && item().pose.position[2]==19.25);
  put(claw,0x1340,Pose{});digger::tick(scene);
  assert(item().range==48 && item().pose.position[0]==12.01 && item().pose.position[2]==19.01);
  put(claw,0x1340,pose(13,33,19));digger::tick(scene);assert(item().pose.position[0]==12.5);
  put(claw,0x12e0,pose(12,25,19));digger::tick(scene);assert(item().range==49 && (digger::enabledMachine()==m));
  put(claw,0x12e0,pose(12,33,19));digger::tick(scene);assert(item().range==48);
  actions[2].value=true;digger::tick(scene);assert(!(digger::enabledMachine()==m));
  int after=n;
  for(unsigned i=1;i<=4;++i){
      put(world,0x1d0,span(joints,sizeof joints[0]*i));
      assert(load()==(i==1?0:i==4?528:240));
  }
  assert(n==after && item().range==49);
  put(claw,p.kg,5275.7f);assert(load()==528);
  put(claw,p.kg,0.f);index[1]=0;assert(load()==-1);
  index[1]=1;assert(load()==-1);index[1]=2;
  joints[1][1]=1;assert(load()==-1);joints[1][1]=0x800001;
  joints[1][1]=65536;assert(load()==-1);joints[1][1]=0x800001;
  put(uintptr_t(stones[0]),0x28,NAN);assert(load()==-1);
  put(uintptr_t(stones[0]),0x28,kg[0]);assert(load()==528);
  put(world,0x1d0,span(joints,sizeof joints[0]));assert(load()==0);
  put(claw,p.kg,835.f);assert(load()==84);
  actions[2].value=true;digger::tick(scene);assert(item().range==48);
  // Feed the real tick and draw callbacks a nearby rock, a higher held
  // rock and a distant one. Start with the ring directly over the lower one.
  Face faces[]={{{1,0,0},1},{{-1,0,0},1},{{0,1,0},1},{{0,-1,0},1},{{0,0,1},1},{{0,0,-1},1}};
  variants[2]=span(faces,sizeof faces);
  p.rock={0x4a20,uint32_t(uintptr_t(bodyPose)-game),uint32_t(uintptr_t(variants)-game),16,0x70,0x78,0x90};
  assert(game+p.rock.pose==uintptr_t(bodyPose) && game+p.rock.variants==uintptr_t(variants));
  for(auto& stone:stones){
      put(uintptr_t(stone),16,Vec{.7f,.6f,.7f});
      put(uintptr_t(stone),0x70,7u);
  }
  put(world,0x1d0,span(joints,sizeof joints));
  now+=50;digger::tick(scene);
  const unsigned oldDraw=finished;
  const auto onStone=item();
  assert(finished==oldDraw+1 && onStone.range==50 && fabs(onStone.pose.position[1]-27.625)<1e-5);
  assert(poseReads==3);
  spare.range=50;digger::item(m,&spare,0);assert(spare.range==49);
  // Releasing the upper rock makes it the new highest surface without
  // waiting on the pose cache. Re-gripping removes it again.
  put(world,0x1d0,span(joints,sizeof joints[0]));
  digger::tick(scene);assert(item().range==50 && fabs(item().pose.position[1]-30.625)<1e-5);
  put(world,0x1d0,span(joints,sizeof joints));digger::tick(scene);
  assert(poseReads==3 && fabs(item().pose.position[1]-27.625)<1e-5);
  // A fragment's own sloped hull supersedes the scaled unit shape.
  Face piece[6];memcpy(piece,faces,sizeof piece);piece[2]={{-.5f,1,0},.4f};
  put(uintptr_t(stones[2]),0x78,span(piece,sizeof piece));
  put(uintptr_t(stones[2]),0x90,span(piece,sizeof piece));
  digger::tick(scene);
  assert(item().range==50 && fabs(item().pose.position[1]-27.425)<1.e-5 && item().pose.x.y>.44f);
  piece[2].distance=NAN;digger::tick(scene);assert(item().range==48);
  piece[2].distance=.4f;
  rockX=18;now+=50;digger::tick(scene);assert(item().range==48);
  rockX=12.5;now+=50;digger::tick(scene);assert(item().range==50);
  // Replacement body, removal, break-up and switch-off invalidate hits.
  put(uintptr_t(stones[2]),0,0x800003u);digger::tick(scene);assert(item().range==48);
  bind(0x11590,nullptr,0);digger::tick(scene);assert(item().range==48 && item().pose.position[1]<26);
  // With more than two batches, the current hit survives every slice.
  static uint8_t many[241][0x480]{};
  for(unsigned i=0;i<241;++i){
      put(uintptr_t(many[i]),0,i+5);
      put(uintptr_t(many[i]),16,Vec{.7f,.6f,.7f});
      put(uintptr_t(many[i]),0x70,7u);
  }
  put(uintptr_t(many[2]),0,3u);
  bind(0x11590,many,sizeof many);
  for(unsigned i=0;i<1000;++i){
      const unsigned prior=poseReads;
      now+=50;digger::tick(scene);
      assert(item().range==50 && poseReads-prior<=RockSurface::batch+RockSurface::limit);
      const unsigned sampled=poseReads;
      now+=10;digger::tick(scene);assert(item().range==50 && poseReads==sampled);
  }
  // Reallocating a pile must not lose a still-valid hit between slices.
  for(unsigned i=0;i<30;++i){
      bind(0x11590,many,sizeof many-i*0x480);now+=10;digger::tick(scene);assert(item().range==50);
  }
  actions[2].value=true;digger::tick(scene);
  const unsigned stopped=poseReads;
  for(int i=0;i<100;++i){now+=50;digger::tick(scene);assert(item().range==49);}
  assert(poseReads==stopped);
  actions[2].value=true;digger::tick(scene);assert(item().range==50);
  bind(0x11590,nullptr,0);digger::tick(scene);assert(item().range==48);
  p.rock={};
  puts("PASS. Black ring on stock and fractured rocks, grip exclusion, movement, stale IDs, removal, draw chaining and 1000 bounded scans.");
  // Generic attachment without a bucket token or load box, then detach.
  put(m,p.tool,other);put(spec,0xab8,uint8_t(0));put(spec,0x1300,0.f);
  put(other,p.kg,2525.f);digger::tick(scene);
  assert(item().range==48 && item().pose.position[0]==12.01 && load()==253);
  put(m,p.cutForce,0.f);
  puts("PASS breaker, moving claw, switch off, grip isolation, release, stale IDs, double counting and generic payload.");
  put(m,p.tool,uintptr_t(0));digger::tick(scene);assert(item().range==49 && load()==-1);
  checkStatus(true,m);
  put(m,p.tool,tool);digger::tick(scene);assert(item().range==48);
  actions[2].value=true;digger::tick(scene);assert(item().range==49);auto stop=n;
  for(int i=0;i<10000;i++){now+=16;digger::tick(scene);}assert(n==stop && !digger::ground.pile.world);
  actions[2].value=true;digger::tick(scene);assert(item().range==48);
  ml->current=0;digger::tick(scene);assert(item().range==49 && !(digger::enabledMachine()==m));
  checkStatus(false,m);
  puts("PASS. Depth Perception indicator follows the switch, including burial, cutting, tool changes, other cabs and exit.");
  ml->current=m;digger::tick(scene);checkStatus(true,m);assert(item().range==48);
  ml->current=uintptr_t(otherCab);digger::tick(scene);checkStatus(false,ml->current);
  ml->current=m;digger::tick(scene);checkStatus(true,m);
  actions[2].value=true;digger::tick(scene);checkStatus(false,m);
  pageTest::run();
  rotorTest::run();rotorTest::motion();
  puts("PASS native callback simulation. 20,000 disabled updates, zero terrain or pile queries. Ground clods separated from the load. Hide on cut or burial, lift, ground placement, switch off while buried, swap to custom scoop, hammer, detach, reattach, toggle, exit seat.");
}
