// Use the same seat-change logic as the Windows loader callback.
#include "preferences.hpp"
#include "fixtures.hpp"
#include <cstdio>
#include <cassert>
using namespace bucket;
#define __try try
#define __except(x) catch(...)
int available=1;
int InterlockedCompareExchange(int* p,int,int){return *p;}
struct Button {bool value;bool pressed(){auto v=value;value=false;return v;}}actions[2]{};
struct Mock {
    int online=0,simulator=0;
    int Session(int* out){*out=0;return online;}
    int Simulator(uintptr_t,uintptr_t){return simulator;}
} api,*ml=&api;
uintptr_t game=0x1000;
struct Published {Selection selected{};unsigned serial=0;} state{};
Published snapshot(){return state;}
void publish(Selection next){state.selected=next;++state.serial;}
void update(unsigned expected,Selection next){assert(expected==state.serial);publish(next);}
#include "loader_switches.hpp"
template<class T>void put(uintptr_t a,T v){memcpy((void*)a,&v,sizeof v);}
int main(){
    mockFields(layout);
    layout.wheelLoader=64;layout.frontBody=40;layout.orientation=48;layout.attachment=72;
    unsigned char rigs[64][128]{},site[64]{};
    uintptr_t world=uintptr_t(site),a=uintptr_t(rigs[0]),b=uintptr_t(rigs[1]);
    layout.siteTick=16;
    put(world+16,20u);
    auto pose=[](float deg){return Quat{sinf(deg*rad*.5f),0,0,cosf(deg*rad*.5f)};};
    char names[64][32]{};
    for(unsigned i=0;i<64;++i){
        uintptr_t m=uintptr_t(rigs[i]);
        snprintf(names[i],32,"large_loader_%u",i+1);
        put(m,game+layout.wheelLoader);
        put(m+8,ItemId{names[i],strlen(names[i])});
        put(m+40,11u+i);put(m+48,pose(17));put(m+72,uintptr_t(8000+i));
    }
    auto visit=[&](uintptr_t m,bool level=false,bool hold=false){
        actions[0].value=level;actions[1].value=hold;
        loaderSwitches::tick(world,m);
        return state.selected;
    };
    auto saved=visit(a,false,true);
    assert(saved.mode==Mode::AngleHold && fabsf(saved.savedAngle)>16);
    state.selected.manual=Manual::DeepDump;
    put(a+48,pose(-40));visit(0);assert(state.selected.mode==Mode::Off);
    assert(visit(b).mode==Mode::Off);
    assert(visit(b,true).mode==Mode::AutoLevel);
    auto restored=visit(a);
    assert(restored.savedAngle==saved.savedAngle && restored.workingAngle==saved.savedAngle);
    assert(restored.manual==Manual::Idle && restored.machine==a);
    assert(visit(b).mode==Mode::AutoLevel && !state.selected.tool);
    for(unsigned i=2;i<64;++i){
        auto m=uintptr_t(rigs[i]);
        assert(visit(m).mode==Mode::Off);
        visit(m,i%2,!(i%2));
    }
    for(unsigned i=2;i<64;++i)assert(visit(uintptr_t(rigs[i])).mode==(i%2?Mode::AutoLevel:Mode::AngleHold));
    visit(0);put(a+72,uintptr_t(9000));
    assert(visit(a).savedAngle!=saved.savedAngle && state.selected.tool==9000);
    api.online=1;api.simulator=1;
    assert(visit(a).mode==Mode::Off);
    api.simulator=0;assert(visit(a).mode==Mode::AngleHold);
    assert(visit(a,false,true).mode==Mode::Off);
    visit(b);assert(visit(a).mode==Mode::Off);
    put(b+40,311u);assert(visit(b).mode==Mode::Off);
    visit(b,true);visit(0);put(b+8,ItemId{"large_loader_94",15});
    assert(visit(b).mode==Mode::Off);
    visit(b,true);put(world+16,1u);
    assert(visit(b).mode==Mode::Off);
    visit(a,false,true);world+=8;assert(visit(a).mode==Mode::Off);
    puts("PASS. 64 independent loader settings, saved angle, replacement tool, old dump cancelled, authority, body, delivery and site changes.");
}
