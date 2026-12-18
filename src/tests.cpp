#include "controls.hpp"
#include "../tests/fixtures.hpp"
#include "checks.hpp"
#include <stdlib.h>
#include "blade_tests.hpp"
#include "excavator_tests.hpp"
#include <vector>
#include <assert.h>
#include <stdio.h>
#include <limits>
#include <initializer_list>
using namespace bucket;

static Quat orientation(float tilt,float yaw) {
    float a=tilt*rad*.5f,b=yaw*rad*.5f;
    return {sinf(a)*cosf(b),cosf(a)*sinf(b),-sinf(a)*sinf(b),cosf(a)*cosf(b)};
}
template<typename T>void writeAt(uintptr_t address,T val){memcpy((void*)address,&val,sizeof val);}
static unsigned char sim[0x38000]{},machine[0x3040]{},part[0x100]{};
void testMount();
void testDisplay(uintptr_t game,uintptr_t m);

namespace {
int allocations,failAfter,releases;
void testRelease(void* ptr){assert(ptr);releases++;free(ptr);}
void* testAlloc(size_t bytes){
    if(failAfter==allocations)return nullptr;
    allocations++;
    return malloc(bytes);
}
void checkReorderedRegistry(){
    using namespace controls;
    auto original=layout.keys;
    auto& k=layout.keys;
    k.hauler=17;k.haulerScope=32;k.armAxis=11;k.armMask=0x50;k.mask=0x40;k.gateMask=0x10;
    Control rows[9]{};Definition* defs[9]{};
    Registry reg{{rows,rows+4,rows+9},{},{defs,defs+4,defs+9}};
    rows[0].id="machines.lift";rows[0].scope=32;rows[0].kind=2;
    rows[0].axis=11;rows[0].machines=0x50;
    rows[1].id="loader.curl";rows[1].scope=k.loaderScope;rows[1].kind=2;rows[1].axis=k.curlAxis;
    rows[2].id="machines.tailgate_lock";rows[2].scope=32;rows[2].section="SWITCHES";rows[2].machines=0x10;
    rows[3].id="another_mod.switch";
    Switch sw{&autoDumpSpec};
    assert(axis(&reg,true)==0 && axis(&reg,false)==1 && inputContext(haulerContext)==17);
    assert(sw.add(&reg,testAlloc,testRelease)==4 && f1Row(rows[4]) && rows[4].machines==0x40);
    std::swap(rows[4],rows[0]);std::swap(defs[4],defs[0]);
    assert(sw.add(&reg,testAlloc,testRelease)==0 && axis(&reg,true)==4 && reg.rows.end==rows+5);
    rows[3]=rows[4];assert(axis(&reg,true)<0 && sw.add(&reg,testAlloc,testRelease)<0);
    layout.keys=original;
    puts("PASS. Live control registry moved after registration, row zero, changed mask, scope and axis, duplicate refusal.");
}
void checkHaulerRows(controls::Registry& reg,controls::Bindings* b){
    using namespace controls;
    Switch rows[]={{&autoDumpSpec},{&fasterSpec},{&slowerSpec}};
    int n=int(reg.rows.end-reg.rows.first);
    assert(rows[0].add(&reg,testAlloc,testRelease,b)<0);
    auto& arm=reg.rows.first[14];
    arm.id="machines.lift";arm.kind=2;arm.axis=4;arm.scope=7;arm.machines=0x14;
    auto& gate=reg.rows.first[39];gate.id="machines.tailgate_lock";
    gate.scope=7;gate.machines=0x10;gate.section="SWITCHES";
    const char* titles[]={"Auto Dump","Dump Rate Up","Dump Rate Down"};
    unsigned keys[]={13,75,78};
    for(int i=0;i<3;i++){
        auto& sw=rows[i];
        assert(sw.add(&reg,testAlloc,testRelease,b)==n+i);
        auto row=reg.rows.first[n+i];
        assert(row.machines==4 && row.scope==7 && row.kind==0 && row.owner==-1 && f1Row(row));
        assert(!strcmp(row.title,titles[i]) && !strcmp(row.section,"SWITCHES"));
        assert(!row.axis && !row.dispatch && !row.action);
        row.machines=16;assert(!f1Row(row));
        assert(sw.spec->context==2 && sw.spec->scancode==keys[i]);
        if(b){
            auto& key=b->current.first[n+i].device[0].primary;
            assert(key.type==1 && key.code==keys[i] && key.modifierCode==226);
            key.type=0;
            assert(sw.add(&reg,testAlloc,testRelease,b)==n+i && key.type==0);
            assert(b->defaults.first[n+i].device[0].primary.code==keys[i]);
        }
    }
    assert(int(reg.rows.end-reg.rows.first)==n+3);
}
void checkTiltRows(controls::Registry& reg,controls::Bindings* b){
    using namespace controls;
    Switch buttons[]={{&resetSpec},{&lockSpec}};
    int n=int(reg.rows.end-reg.rows.first);
    auto& mask=layout.excavator.rot.mask;
    auto saved=mask;mask=0;
    assert(buttons[0].add(&reg,testAlloc,testRelease,b)<0);
    mask=0x200;
    for(int i=0;i<2;++i){
        auto& button=buttons[i];
        assert(button.add(&reg,testAlloc,testRelease,b)==n+i);
        auto row=reg.rows.first[n+i];
        assert(!strcmp(row.title,i?"Lock Tilt & Turn":"Reset Tilt & Turn"));
        assert(!strcmp(row.section,"SWITCHES") && row.scope==layout.keys.excavatorScope);
        assert(row.machines==mask && f1Row(row) && !row.axis && !row.kind);
        row.machines=0x80;assert(!f1Row(row));
        assert(button.spec->context==excavatorContext && !strcmp(button.key.str,i?"Left Alt + T":"Left Alt + R"));
        if(b){
            auto& slot=b->current.first[n+i].device[0].primary;
            assert(slot.code==(i?23:21) && slot.modifierCode==226);
            slot.code=79;
            b->current.first[n+i].device[2].primary.type=2;
            assert(button.add(&reg,testAlloc,testRelease,b)==n+i && slot.code==79 &&
                   b->current.first[n+i].device[2].primary.type==2);
        }
    }
    assert(reg.rows.end-reg.rows.first==n+2);
    mask=saved;
}
void checkPageRows(controls::Registry& reg,controls::Bindings* b){
    using namespace controls;
    Switch buttons[]={{&previousPageSpec},{&nextPageSpec}};
    int n=int(reg.rows.end-reg.rows.first);
    for(int i=0;i<2;++i){
        auto& button=buttons[i];
        assert(button.add(&reg,testAlloc,testRelease,b)==n+i);
        auto row=reg.rows.first[n+i];
        assert(!strcmp(row.title,i?"Screen Page Next":"Screen Page Previous"));
        assert(!strcmp(row.section,"SWITCHES") && row.scope==layout.keys.excavatorScope);
        assert(row.machines==layout.keys.excavatorMask && f1Row(row) && !row.axis && !row.kind && pageId(row.id));
        row.scope=layout.keys.haulerScope;assert(!f1Row(row));
        assert(button.spec->context==excavatorContext && !strcmp(button.key.str,i?"Left Alt + PageDown":"Left Alt + PageUp"));
        if(b){
            auto& slot=b->current.first[n+i].device[0].primary;
            assert(slot.code==(i?78:75) && slot.modifierCode==226);
            slot.code=79;
            b->current.first[n+i].device[2].primary.type=2;
            assert(button.add(&reg,testAlloc,testRelease,b)==n+i && slot.code==79 &&
                   b->current.first[n+i].device[2].primary.type==2);
        }
    }
    assert(reg.rows.end-reg.rows.first==n+2);
}
void testControls(){
    using namespace bucket::controls;
    for(int extra=0;extra<2;extra++){
        for(int capacity=0;capacity<4;capacity++){
            const unsigned n=104+extra;
            const unsigned nr=n+(capacity&1),nd=n+((capacity>>1)&1);
            auto rows=(Control*)calloc(nr,sizeof(Control));
            auto defs=(Definition**)calloc(nd,sizeof(Definition*));
            assert(rows && defs);
            Registry registry{};
            registry.rows={rows,rows+n,rows+nr};registry.definitions={defs,defs+n,defs+nd};
            rows[16].id="loader.lift";rows[16].scope=6;
            rows[37].id="machines.implement_lock";rows[37].section="SWITCHES";
            Definition other{};
            if(extra){rows[104].id="mod.other";defs[104]=&other;}
            Switch sw{};
            if(capacity==0){
                for(int fail=0;fail<2;fail++){
                    allocations=releases=0;failAfter=fail;
                    assert(sw.add(&registry,testAlloc,testRelease)==-1);
                    assert(allocations==releases);
                    assert(registry.rows.first==rows && registry.rows.end==rows+n);
                    assert(registry.definitions.first==defs && registry.definitions.end==defs+n);
                }
            }
            allocations=releases=0;failAfter=-1;
            assert(sw.add(&registry,testAlloc,testRelease)==int(n));
            assert(sw.add(&registry,testAlloc,testRelease)==int(n));
            assert(check(registry.rows,n+1) && check(registry.definitions,n+1));
            const auto& entry=registry.rows.first[n];
            assert(!strcmp(entry.id,"loader.bucket_auto_level") && entry.scope==6);
            assert(f1Row(entry));
            for(unsigned i=0;i<n;i++)assert(!f1Row(registry.rows.first[i]));
            Control foreign=entry;
            char duplicate[]="loader.bucket_auto_level";
            foreign.id=duplicate;assert(!f1Row(foreign));
            foreign=entry;foreign.scope=9;assert(!f1Row(foreign));
            foreign=entry;foreign.owner=0;assert(!f1Row(foreign));
            assert(!strcmp(entry.title,"Bucket Auto Level") && !strcmp(entry.section,"SWITCHES"));
            assert(entry.owner==-1 && !entry.kind && !entry.global && !entry.dispatch);
            auto* def=registry.definitions.first[n];
            assert(check(def->keys,1) && !strcmp(def->keys.first->str,"Left Alt + L"));
            assert(!strcmp(registry.rows.first[37].id,"machines.implement_lock"));
            if(extra){
                assert(!strcmp(registry.rows.first[104].id,"mod.other"));
                assert(registry.definitions.first[104]==&other);
            }
            Switch hold{&holdSpec};
            int second=hold.add(&registry,testAlloc,testRelease);
            assert(second==int(n+1) && check(registry.rows,n+2) && check(registry.definitions,n+2));
            assert(sw.add(&registry,testAlloc,testRelease)==int(n));
            assert(hold.add(&registry,testAlloc,testRelease)==second);
            auto& h=registry.rows.first[second];
            assert(!strcmp(h.id,"loader.bucket_angle_hold") && h.scope==6 && f1Row(h));
            assert(!strcmp(h.title,"Angle Hold") && !strcmp(h.section,"SWITCHES"));
            assert(f1Row(registry.rows.first[n]));
            assert(h.owner==-1 && !h.kind && !h.global && !h.dispatch);
            assert(!strcmp(hold.key.str,"Left Alt + K"));
            View key{hold.key.size,hold.key.str};
            assert(hold.matches(key) && !sw.matches(key));
            Switch duplicateHold{&holdSpec};
            assert(duplicateHold.add(&registry,testAlloc,testRelease)==-1);
            Switch depth{&depthSpec};
            assert(depth.add(&registry,testAlloc,testRelease)==-1);
            auto& horn=registry.rows.first[35];
            horn.id="excavator.horn";horn.section="SWITCHES";horn.scope=layout.keys.excavatorScope;
            int third=depth.add(&registry,testAlloc,testRelease);
            assert(third==int(n+2) && depth.add(&registry,testAlloc,testRelease)==third);
            auto& z=registry.rows.first[third];
            assert(f1Row(z) && z.scope==9 && z.kind==0 && z.owner==-1);
            assert(!strcmp(z.section,"SWITCHES") && !strcmp(z.title,"Depth Perception"));
            assert(!strcmp(z.id,"excavator.depth_perception") && !strcmp(depth.key.str,"Left Alt + P"));
            Control bad=z;bad.scope=layout.keys.loaderScope;assert(!f1Row(bad));
            checkHaulerRows(registry,nullptr);checkTiltRows(registry,nullptr);checkPageRows(registry,nullptr);
            assert(allocations==releases);
            free(registry.rows.first);free(registry.definitions.first);
        }
    }
    // The game can initialize its keyboard, controller and joystick
    // bindings before the mod is ready. Preserve existing rows and overrides.
    for(int failure=0;failure<=5;failure++){
        Registry reg{}; Bindings b{};
        auto fill=[](auto& vector){
            using PointerType=decltype(vector.first);
            vector.first=(PointerType)calloc(104,sizeof(*vector.first));
            assert(vector.first);
            vector.end=vector.cap=vector.first+104;
        };
        fill(reg.rows);fill(reg.definitions);
        fill(b.current);fill(b.defaults);fill(b.overrides);
        reg.rows.first[16].id="loader.lift";reg.rows.first[16].scope=6;
        reg.rows.first[37].id="machines.implement_lock";reg.rows.first[37].section="SWITCHES";
        auto test=factoryBinding();test.device[0].primary.code=65;
        b.current.first[37]=test;
        b.defaults.first[37]=factoryBinding();
        uint8_t payload[104]={3,1};
        b.overrides.first[37]={payload,payload+104,payload+104};
        auto saved=b;auto original=reg;
        Switch sw{};failAfter=failure;allocations=releases=0;
        int row=sw.add(&reg,testAlloc,testRelease,&b);
        if(failure<5){
            assert(row==-1 && !memcmp(&saved,&b,sizeof b));
            assert(!memcmp(&original,&reg,sizeof reg));
        }else{
            assert(row==104 && check(b.current,105) && check(b.defaults,105) && check(b.overrides,105));
            auto& key=b.current.first[104].device[0].primary;
            assert(key.type==1 && key.code==15 && key.modifier==1 && key.modifierCode==226);
            assert(!memcmp(&b.current.first[104],&b.defaults.first[104],sizeof(DeviceSet)));
            key.type=0;
            assert(sw.add(&reg,testAlloc,testRelease,&b)==104 && key.type==0);
            Switch hold{&holdSpec};
            auto beforeHold=b;
            for(int fail=0;fail<5;fail++){
                failAfter=allocations+fail;
                assert(hold.add(&reg,testAlloc,testRelease,&b)==-1);
                assert(!memcmp(&beforeHold,&b,sizeof b) && check(reg.rows,105));
                assert(allocations==releases);
            }
            failAfter=-1;
            assert(hold.add(&reg,testAlloc,testRelease,&b)==105);
            assert(check(b.current,106) && check(b.defaults,106) && check(b.overrides,106));
            auto& second=b.current.first[105].device[0].primary;
            assert(second.type==1 && second.code==14 && second.modifierCode==226 && second.modifier==1);
            assert(!memcmp(&b.current.first[105],&b.defaults.first[105],sizeof(DeviceSet)));
            assert(!b.current.first[104].device[0].primary.type);
            second.code=59;
            assert(hold.add(&reg,testAlloc,testRelease,&b)==105 && second.code==59);
            assert(b.defaults.first[105].device[0].primary.code==14);
            assert(sw.add(&reg,testAlloc,testRelease,&b)==104 && !b.current.first[104].device[0].primary.type);
        }
        if(failure==5){
            auto& horn=reg.rows.first[35];
            horn.id="excavator.horn";horn.section="SWITCHES";horn.scope=layout.keys.excavatorScope;
            Switch depth{&depthSpec};
            assert(depth.add(&reg,testAlloc,testRelease,&b)==106 && check(b.overrides,107));
            auto& slot=b.current.first[106].device[0].primary;
            assert(slot.code==19 && slot.type==1 && slot.modifierCode==226);
            slot.code=51;
            assert(depth.add(&reg,testAlloc,testRelease,&b)==106 && slot.code==51);
            checkHaulerRows(reg,&b);checkTiltRows(reg,&b);checkPageRows(reg,&b);
            assert(b.current.first[106].device[0].primary.code==51);
            assert(b.defaults.first[106].device[0].primary.code==19);
            assert(b.current.first[105].device[0].primary.code==59);
        }
        assert(b.current.first[37].device[0].primary.code==65);
        assert(b.defaults.first[37].device[0].primary.code==15);
        assert(b.overrides.first[37].first==payload);
        assert(allocations==releases);
        free(b.current.first);free(b.defaults.first);free(b.overrides.first);
        free(reg.rows.first);free(reg.definitions.first);
    }
    puts("PASS. Both screen page switches, F1, keyboard defaults and saved joystick bindings.");
    puts("PASS. Reset and Lock Tilt & Turn in Excavator Switches, mask, keyboard defaults, rebind, joystick and duplicate protection.");
    puts("PASS Late control registration, unchanged user bindings, all five allocation failures");
    puts("PASS Loader control registration, allocation failure, other custom controls and duplicate protection");
}
}

void testHold(uintptr_t game,uintptr_t m,uintptr_t tool,uintptr_t ram){
    constexpr auto hold=Mode::AngleHold;
    constexpr auto level=Mode::AutoLevel;
    Selection command{};
    ReturnToZero initial{tool,0};
    writeAt(m+layout.orientation,orientation(17.357f,80.f));
    command=command.toggle(game,m,level);
    assert(command.mode==level);
    command=command.toggle(game,m,hold);
    assert(command.mode==hold && command.tool==tool && command.forMachine(m+8)==Mode::Off);
    assert(fabsf(command.savedAngle-17.357f)<.001f);
    assert(drive(command,initial,game,m,0,0,1,.016f)==0 && command.mode==hold);
    assert(drive(command,initial,game,m+8,0,.5f,1,.016f)==.5f && command.mode==hold);
    command=command.toggle(game,m,level);
    assert(command.mode==level && command.savedAngle==0);
    assert(drive(command,initial,game,m,0,0,1,.016f)>0);
    assert(command.toggle(game,m,level).mode==Mode::Off);
    command=command.toggle(game,m,hold);
    assert(command.toggle(game,m,hold).mode==Mode::Off);
    for(float tilt:{-.25f,.25f,-.1001f,.1001f})for(float power:{1.f,0.f}){
        auto copy=command;
        assert(drive(copy,initial,game,m,1,tilt,power,.016f)==tilt);
        assert(copy.mode==hold && copy.attached(m));
        assert(copy.manual==Manual::Adjusting);
        writeAt(m+layout.orientation,orientation(8,90));
        assert(drive(copy,initial,game,m,1,0,1,.016f)==0);
        assert(copy.mode==hold && fabsf(copy.workingAngle-8)<.001f && copy.manual==Manual::Temporary && !copy.savedAngleActive);
        assert(copy.savedAngle==command.savedAngle);
    }
    // A detached or swapped attachment cannot inherit a previous target.
    for(auto next:{uintptr_t(0),tool+8}){
        writeAt(m+layout.attachment,next);
        auto copy=command;
        assert(drive(copy,initial,game,m,-1,0,1,.016f)==0);
        assert(copy.mode==hold && !copy.machine && !copy.tool);
        assert(copy.toggle(game,m,hold).mode==Mode::Off);
    }
    writeAt(m+layout.attachment,tool);
    writeAt(m+layout.orientation,Quat{});
    assert(!Selection{}.toggle(game,m,hold).machine);
    assert(drive(command,initial,game,m,-1,0,1,.016f)==0);
    writeAt(m+layout.orientation,orientation(25,0));
    for(auto flag:{layout.hold,layout.floatMode}){
        writeAt(m+flag,uint8_t(1));
        assert(drive(command,initial,game,m,1,0,1,.016f)==0);
        auto copy=command;
        assert(drive(copy,initial,game,m,1,.3f,1,.016f)==.3f && copy.mode==hold);
        writeAt(m+flag,uint8_t(0));
    }
    auto base=layout.couplingOnRam?ram:m;
    writeAt(base+layout.couplingSteps,1);
    assert(drive(command,initial,game,m,0,0,1,.016f)==0);
    writeAt(base+layout.couplingSteps,0);
    assert(drive(command,initial,game,m,0,0,1,.016f)>0);
    int cases=0;
    for(int spherical:{0,1})for(int hz:{30,60,120,240})
    for(float power:{1.f,.2f})for(float pitchDeg:{-49.6f,-17.357f,0.f,27.2f,58.4f})
    for(float disturbance:{-4.f,4.f}){
        const float dt=1.f/hz;
        float actual=0,target=0;
        writeAt(ram+layout.sphericalJoint,uintptr_t(spherical));
        writeAt(m+layout.orientation,orientation(pitchDeg,45));
        auto held=Selection{}.toggle(game,m,hold);
        assert(held.mode==hold && fabsf(held.savedAngle-pitchDeg)<.001f);
        for(int stage=0;stage<4;stage++){
            float lift=stage==1?1.f:stage==2?-1.f:0.f;
            float offset=stage%2?0.f:disturbance;
            writeAt(m+layout.armVelocity,lift*.1f);
            for(int j=0;j<hz*2;j++){
                writeAt(m+layout.tiltAngle,actual);
                writeAt(ram+(spherical?layout.sphericalTarget:layout.hingeTarget),target);
                writeAt(m+layout.orientation,orientation(pitchDeg+offset-actual/rad,40+stage*20.f));
                float u=drive(held,initial,game,m,lift,0,power,dt);
                assert(fabsf(u)<=1 && held.mode==hold);
                target+=u*.8f*power*dt;
                actual+=(target-actual)*dt*12;
            }
            assert(fabsf(offset-actual/rad)<.062f);
        }
        cases++;
    }
    writeAt(m+layout.tiltAngle,0.f);
    writeAt(ram+layout.sphericalJoint,uintptr_t(0));
    writeAt(ram+layout.sphericalTarget,0.f);
    writeAt(ram+layout.hingeTarget,0.f);
    writeAt(m+layout.orientation,orientation(-14,118));
    printf("PASS. %d angle hold simulations at rest, lifting, lowering and after 8 seconds. Manual adjustment, switching and tool changes.\n",cases);
}

// Drive the same resolver as the native input hook using independent
// samples for both directions and their alternate bindings.
namespace {
using namespace bucket::controls;
const Slot* lookupTestSlot(const Bindings* b,int row,uint8_t d,uint16_t context){
    assert(d<3 && ((row==17 && context==(0x100|loaderContext)) ||
        (row==14 && context==(0x100|haulerContext)) ||
        (row>=107 && row<=109 && context==(0x100|haulerContext)) ||
        (row==106 && context==(0x100|excavatorContext))));
    return &b->current.first[row].device[d];
}
struct InputFrame {uintptr_t devices[8]{};float values[12]{};};
float resolveTestSource(const Source* s,const void* frame,int,int,const uint32_t*,int){
    assert(s->code<12);
    return static_cast<const InputFrame*>(frame)->values[s->code];
}
void testBucketBindings(){
    auto old=layout;
    uintptr_t a=uintptr_t(lookupTestSlot),b=uintptr_t(resolveTestSource);
    uintptr_t base=(a<b?a:b)-1;
    assert(a-base<=UINT32_MAX && b-base<=UINT32_MAX);
    layout.getSlot=uint32_t(a-base);layout.readSource=uint32_t(b-base);
    layout.curlRow=17;
    Bindings bindings{};
    DeviceSet current[18]{};
    Vector<uint8_t> overrides[18]{};
    bindings.current={current,current+18,current+18};
    bindings.overrides={overrides,overrides+18,overrides+18};
    InputFrame frame{};
    {
        DeviceSet set[110]{};
        Vector<uint8_t> overrideRows[110]{};
        Bindings active{};
        active.current={set,set+110,set+110};active.overrides={overrideRows,overrideRows+110,overrideRows+110};
        for(int d=0;d<3;d++)for(bool alt:{false,true}){
            auto& s=set[106].device[d];auto& key=alt?s.alternate:s.primary;
            key.type=1;key.code=uint16_t(d+5);
            PollState exc{base,&active,excavatorContext,&frame};
            PollState other{base,&active,loaderContext,&frame};
            assert(!exc.held(106,excavatorContext));
            frame.values[key.code]=1;
            assert(exc.held(106,excavatorContext) && !other.held(106,excavatorContext));
            assert(!exc.held(106,loaderContext) && exc.bucketInput()==BucketInput::Unknown);
            key.type=0;assert(!exc.held(106,excavatorContext));
            frame.values[key.code]=0;
        }
        for(int i=107;i<=109;i++)for(int d=0;d<3;d++)for(bool alt:{false,true}){
            auto& slot=set[i].device[d];
            auto& key=alt?slot.alternate:slot.primary;
            key.type=1;key.code=uint16_t(d+1);
            PollState haul{base,&active,haulerContext,&frame};
            PollState loader{base,&active,loaderContext,&frame};
            assert(!haul.held(i,haulerContext));
            frame.values[key.code]=1;
            assert(haul.held(i,haulerContext) && !loader.held(i,haulerContext));
            key.type=0;assert(!haul.held(i,haulerContext));frame.values[key.code]=0;
        }
        puts("PASS. Hauler-only Auto Dump and both rate switches, defaults, rebind, unbind, keyboard, pad and joystick.");
        puts("PASS. Depth Perception in Excavator / Switches, keyboard, pad, joystick, alternate, unbound and Loader isolation.");
    }
    auto sampleInput=[&](uint8_t context=loaderContext){
        PollState poll{base,&bindings,context,&frame};
        return poll.bucketInput();
    };
    assert(sampleInput(0)==BucketInput::Unknown);
    for(unsigned d=0;d<3;d++){
        auto& slot=current[17].device[d];
        Source* sources[]={&slot.primary,&slot.alternate,&slot.negative,&slot.negativeAlt};
        for(unsigned i=0;i<4;i++){
            sources[i]->code=uint16_t(4*d+i);sources[i]->type=1;
            auto& v=frame.values[4*d+i];
            for(float sign:{1.f,-1.f}){
                v=sign*(d?.10f:0.f);
                assert(sampleInput()==BucketInput::Neutral);
                v=sign*(d?.10001f:1.f);
                assert(sampleInput()==BucketInput::Moving);
            }
            v=std::numeric_limits<float>::quiet_NaN();
            assert(sampleInput()==BucketInput::Unknown);
            v=0;
        }
    }
    frame.values[0]=1;frame.values[2]=-1;
    assert(sampleInput()==BucketInput::Moving);
    frame.values[0]=0;
    assert(sampleInput()==BucketInput::Moving);
    frame.values[2]=0;
    assert(sampleInput()==BucketInput::Neutral);
    frame={};
    for(int d=0;d<3;d++){
        auto& slot=current[14].device[d];
        Source* controls[]={&slot.primary,&slot.alternate,&slot.negative,&slot.negativeAlt};
        for(int j=0;j<4;j++){
            auto& source=*controls[j];
            source.type=1;source.code=uint16_t(d*4+j);
            for(float sign:{1.f,-1.f}){
                PollState p{base,&bindings,haulerContext,&frame};
                frame.values[source.code]=sign*.1f;
                assert(p.bedInput()==BucketInput::Neutral);
                frame.values[source.code]=sign*.10001f;
                assert(p.bedInput()==BucketInput::Moving);
                frame.values[source.code]=0;
            }
        }
    }
    frame.values[0]=1;frame.values[2]=-1;
    PollState hp{base,&bindings,haulerContext,&frame};
    assert(hp.bedInput()==BucketInput::Moving);
    frame={};
    puts("PASS. Bed controls, 12 sources, signs, opposing presses, 10 percent boundary.");
    bindings.overrides.end--;
    assert(sampleInput()==BucketInput::Unknown);
    layout=old;
    puts("PASS. All 12 bucket bindings, opposing controls, stick boundary and invalid input.");
}
}

void testDumpReturn(uintptr_t game,uintptr_t m,uintptr_t tool,uintptr_t ram){
    ReturnToZero initial{};
    auto pose=[&](float a,float yaw=56.f){writeAt(m+layout.orientation,orientation(a,yaw));};
    auto start=[&](float angle){
        pose(angle);
        auto selected=Selection{}.toggle(game,m,Mode::AngleHold);
        assert(selected.mode==Mode::AngleHold && selected.attached(m));
        return selected;
    };
    auto command=[&](Selection& s,float tilt){
        return drive(s,initial,game,m,0,tilt,1,1.f/60);
    };
    // The gauge has the opposite sign. Do not use absolute pitch or
    // the rounded or clamped digit display for the threshold.
    for(float yaw:{-179.f,-65.f,0.f,90.f,180.f}){
        for(float peak:{49.99f,50.f,50.01f,55.f,60.f}){
            auto s=start(-13.25f);
            pose(peak,yaw);
            assert(command(s,-.4f)==-.4f && s.mode==Mode::AngleHold);
            auto u=command(s,0);
            assert(fabsf(s.savedAngle+13.25f)<.001f);
            if(peak>50)assert(u>0 && s.manual==Manual::Returning && s.workingAngle==s.savedAngle && s.savedAngleActive);
            else assert(u==0 && fabsf(s.workingAngle-peak)<.001f && s.manual==Manual::Temporary && !s.savedAngleActive);
        }
    }
    auto s=start(12.f);
    pose(49.9f);assert(command(s,-.85f)==-.85f);
    pose(50.1f);assert(command(s,0)>0 && fabsf(s.savedAngle-12.f)<.001f);
    // The bucket can coast past -50 after release. Don't continually
    // recapture the shallow working angle while monitoring for that.
    s=start(-20);
    pose(49.7f);assert(command(s,-.8f)==-.8f);
    pose(49.8f);assert(command(s,0)==0 && s.manual==Manual::Temporary && !s.savedAngleActive);
    pose(49.95f);assert(command(s,0)>0 && fabsf(s.workingAngle-49.8f)<.001f && !s.savedAngleActive);
    pose(50.1f);assert(command(s,0)>.5f && s.manual==Manual::Returning && s.savedAngleActive);
    assert(s.workingAngle==s.savedAngle && fabsf(s.savedAngle+20)<.001f);
    s=start(12.f);
    // Repeat dumps, including a rebound before letting go.
    for(int i=0;i<3;i++){
        pose(52);assert(command(s,-1)==-1 && s.manual==Manual::DeepDump);
        pose(48);assert(command(s,-.2f)==-.2f && s.manual==Manual::DeepDump);
        assert(command(s,0)>0 && fabsf(s.savedAngle-12.f)<.001f);
    }
    // The bucket may sit on a hard stop with no hydraulic command while
    // the key is still down. Require release of every source independently.
    for(float residual:{-.10f,-.05f,0.f,.05f,.10f}){
        s=start(-20);float mark=s.savedAngle;
        pose(24);assert(command(s,-.9f)==-.9f);
        assert(command(s,0)==0 && fabsf(s.workingAngle-24)<.001f && s.savedAngle==mark);
        pose(54);
        for(int i=0;i<20;i++){
            assert(drive(s,initial,game,m,0,0,1,.016f,BucketInput::Moving)==0);
            assert(s.manual==Manual::DeepDump && s.savedAngle==mark);
        }
        assert(drive(s,initial,game,m,0,0,1,.016f,BucketInput::Unknown)==0);
        pose(47);
        for(float v:{-.10001f,.10001f,.8f,-.25f}){
            assert(command(s,v)==v && s.manual==Manual::DeepDump);
        }
        assert(command(s,residual)>0 && s.manual==Manual::Returning);
        pose(15);assert(command(s,.2f)==.2f);
        assert(command(s,residual)>0 && s.workingAngle==mark && s.savedAngle==mark);
        pose(-20);assert(command(s,residual)==0 && s.manual==Manual::Idle);
        for(int i=0;i<120;i++)assert(command(s,i%2?residual:-residual)==0 && s.savedAngle==mark);
        // Missing data must not silently capture the current pose.
        pose(53);assert(command(s,-1.f)==-1.f);
        writeAt(m+layout.orientation,Quat{});
        assert(command(s,0)==0 && s.savedAngle==mark && s.attached(m));
        pose(52);assert(command(s,0)>0 && s.savedAngle==mark);
    }
    puts("PASS. Fixed marker, held button at stop, +/-10% neutral, >10% override, interrupted return and sensor dropout.");
    // A switch, attachment swap or loss of control retires the old target.
    s=start(13);pose(55);assert(command(s,-1)==-1);
    assert(s.toggle(game,m,Mode::AngleHold).mode==Mode::Off);
    auto level=s.toggle(game,m,Mode::AutoLevel);
    assert(level.mode==Mode::AutoLevel && level.manual==Manual::Idle && level.savedAngle==0.f);
    auto pause=s.suspended();
    assert(pause.mode==Mode::AngleHold && !pause.machine && !pause.tool && pause.manual==Manual::Idle);
    writeAt(m+layout.attachment,uintptr_t(0));
    assert(command(s,0)==0 && !changed(s,pause));
    writeAt(m+layout.attachment,tool);
    // Forks and plows still use ordinary manual adjustment.
    for(int kind:{1,4}){
        writeAt(tool+layout.kind,uint8_t(kind));
        s=start(13);pose(54);assert(command(s,-.5f)==-.5f);
        assert(command(s,0)==0 && fabsf(s.workingAngle-54.f)<.001f && fabsf(s.savedAngle-13.f)<.001f);
    }
    int runs=0;
    for(int kind:{0,3})for(int spherical:{0,1})for(int hz:{30,60,120,240})
    for(float power:{.2f,1.f})for(float previous:{-35.25f,-20.f,-6.7f,0.f,12.456f,38.f})
    for(float residual:{-.1f,0.f,.1f}){
        writeAt(tool+layout.kind,uint8_t(kind));
        writeAt(ram+layout.sphericalJoint,uintptr_t(spherical));
        auto set=ram+(spherical?layout.sphericalTarget:layout.hingeTarget);
        s=start(previous);
        const float dt=1.f/hz;
        const float mark=s.savedAngle;
        // Multiple shallow adjustments must not move the return line.
        for(float temp:{23.f,-7.f,18.f}){
            pose(temp);command(s,-.5f);command(s,0);
            assert(fabsf(s.workingAngle-temp)<.001f && s.savedAngle==mark && !s.savedAngleActive);
        }
        for(float a=18.f;a<55.f;a+=.5f){
            pose(a);
            assert(drive(s,initial,game,m,1,-.75f,power,dt)==-.75f);
            assert(s.mode==Mode::AngleHold && fabsf(s.savedAngle-previous)<.001f);
        }
        assert(s.manual==Manual::DeepDump);
        float actual=0.f,target=-.01f;
        for(int i=0;i<hz*13;i++){
            writeAt(m+layout.tiltAngle,actual);
            writeAt(set,target);
            pose(55-actual/rad);
            // No lift input, no extra key press, only a centered control.
            auto u=drive(s,initial,game,m,0,residual,power,dt);
            if(!i)assert(u>0 && s.manual==Manual::Returning);
            assert(s.savedAngleActive && s.savedAngle==mark && s.workingAngle==mark && s.mode==Mode::AngleHold && fabsf(u)<=1);
            target+=u*.8f*power*dt;
            actual+=(target-actual)*dt*12;
        }
        assert(fabsf(55-actual/rad-previous)<.062f && s.manual==Manual::Idle);
        runs++;
    }
    writeAt(tool+layout.kind,uint8_t(0));
    writeAt(m+layout.tiltAngle,0.f);
    writeAt(ram+layout.sphericalJoint,uintptr_t(0));
    writeAt(ram+layout.sphericalTarget,0.f);
    writeAt(ram+layout.hingeTarget,0.f);
    pose(-14.f,118.f);
    printf("PASS. %d automatic dump returns with stationary lift, fixed marker, both rams and multiple tick rates.\n",runs);
}

void testAutoRelease(uintptr_t game,uintptr_t m,uintptr_t tool,uintptr_t ram){
    Selection s=Selection{}.toggle(game,m,Mode::AutoLevel);
    assert(s.mode==Mode::AutoLevel && s.tool==tool);
    ReturnToZero level{tool,0};
    auto pose=[&](float pitch){writeAt(m+layout.orientation,orientation(pitch,60));};
    auto command=[&](float v,BucketInput input=BucketInput::Neutral,float power=1.f,float lift=0.f){
        return drive(s,level,game,m,lift,v,power,1.f/60,input);
    };
    // Settle the activation before the player moves the bucket. Each manual
    // adjustment must work without a new toggle, from either side of zero.
    pose(0);
    assert(command(-.10f)==0 && !level.tool);
    for(float direction:{1.f,-1.f}){
        for(float v:{0.f,.05f,-.05f,.10f,-.10f}){
            pose(22*direction);
            assert(command(v)==0 && !level.tool && !level.manualTool);
            float manual=-direction*.10001f;
            for(int i=0;i<330;i++)assert(command(manual)==manual);
            assert(level.manualTool==tool && !level.tool);
            // Zero hydraulic input at a mechanical stop isn't a release.
            assert(command(0,BucketInput::Moving)==0 && level.manualTool==tool);
            assert(command(0,BucketInput::Unknown)==0 && level.manualTool==tool);
            assert(command(v)*direction>0 && level.tool==tool && !level.manualTool);
            assert(command(-v)*direction>0 && level.tool==tool);
            assert(command(-manual)==-manual && !level.tool);
            assert(command(v)*direction>0 && level.tool==tool);
            pose(0);
            assert(command(v)==0 && !level.tool && !level.manualTool);
            assert(s.mode==Mode::AutoLevel);
        }
    }
    // The neutral range applies during switch-on and arm following too.
    pose(15);
    level={tool,0};
    assert(command(-.10f)>0 && command(.10f)>0);
    pose(0);assert(command(.10f)==0 && !level.tool);
    pose(-15);
    writeAt(m+layout.armVelocity,.2f);
    assert(command(.10f,BucketInput::Neutral,1,1)<0);
    writeAt(m+layout.armVelocity,0.f);
    // Don't move until hydraulic power is available. Replacing the tool,
    // detaching it, or stalling must not cause a repeated restart.
    assert(command(.4f)==.4f);
    assert(command(0,BucketInput::Neutral,0)==0);
    for(auto flag:{layout.hold,layout.floatMode}){
        writeAt(m+flag,uint8_t(1));
        assert(command(0)==0 && level.manualTool==tool);
        writeAt(m+flag,uint8_t(0));
    }
    assert(command(0)<0);
    for(auto replacement:{uintptr_t(0),tool+8}){
        assert(command(.4f)==.4f);
        writeAt(m+layout.attachment,replacement);
        assert(command(0)==0 && !level.manualTool && !level.tool);
        writeAt(m+layout.attachment,tool);
        assert(command(0)==0);
    }
    assert(command(-.2f)==-.2f);
    assert(command(0)<0);
    for(int i=0;i<300;i++)command(i%2?.10f:-.10f);
    assert(!level.manualTool && !level.tool && command(0)==0);
    assert(command(-.2f)==-.2f && command(0)<0);
    puts("PASS. Auto override, repeated release, stuck controls, power, tool swaps, timeout, +/-10% and lifts.");
    int runs=0;
    for(int spherical:{0,1})for(int hz:{30,60,120,240})
    for(float power:{.2f,1.f})for(float arm:{-30.f,0.f,55.f})
    for(float start:{-46.f,-12.f,-.3f,.3f,22.f,55.f})for(float residual:{-.1f,0.f,.1f}){
        writeAt(ram+layout.sphericalJoint,uintptr_t(spherical));
        writeAt(m+layout.armAngle,arm*rad);
        auto set=ram+(spherical?layout.sphericalTarget:layout.hingeTarget);
        float dt=1.f/hz,actual=0.f,target=0.f;
        writeAt(m+layout.tiltAngle,actual);writeAt(set,target);
        pose(0);
        assert(command(0)==0 && !level.tool);
        float manual=start>0?-.65f:.65f;
        pose(start);
        assert(drive(s,level,game,m,0,manual,power,dt)==manual);
        for(int i=0;i<hz*9;i++){
            pose(start-actual/rad);
            writeAt(m+layout.tiltAngle,actual);writeAt(set,target);
            float out=drive(s,level,game,m,0,residual,power,dt);
            if(!i)assert(out*start>0 && level.tool==tool);
            assert(fabsf(out)<=1.f && s.mode==Mode::AutoLevel);
            target+=out*.8f*power*dt;
            actual+=(target-actual)*dt*12;
        }
        assert(!level.tool && !level.manualTool && fabsf(start-actual/rad)<.04f);
        runs++;
    }
    writeAt(m+layout.tiltAngle,0.f);writeAt(m+layout.armAngle,0.f);
    writeAt(ram+layout.sphericalJoint,uintptr_t(0));
    writeAt(ram+layout.sphericalTarget,0.f);writeAt(ram+layout.hingeTarget,0.f);
    pose(-14);
    printf("PASS. %d manual releases to 0 degrees in Auto with stationary arm, both rams and +/-10%% residual input.\n",runs);
}

int main(int argc,char** argv){
    if(argc==3 && !strcmp(argv[1],"--probe"))return checks::probe(argv[2],true)?0:1;
    checks::patterns();
    layout=checks::fixture();mockFields(layout);
    if(argc>1 && !checks::probe(argv[1])){
        fputs("The supplied image did not pass full compatibility checks.\n",stderr);
        return 1;
    }
    excavator::test::panelTests();
    excavator::test::ringTests();
    excavator::test::pileTests();
    excavator::test::projectionTests();
    if(argc==1)excavator::test::benchmark();
    blade::test::sampling();
    blade::test::panels();
    if(argc==1)blade::test::benchmark();
    {
        const auto backup=layout.stock;
        for(auto offset:{8u,40u}){
            layout.stock.classSource=offset;
            uint8_t body[128]{};
            const uintptr_t m=uintptr_t(body);
            writeAt(m,uintptr_t(0x2340));
            for(unsigned i=0;i<equipmentCount;i++){
                for(auto suffix:{"","_2","_008","_1024","_custom","_2x","_11_2","_","x"}){
                    char name[64]{};
                    snprintf(name,sizeof name,"%s%s",itemKeys[i],suffix);
                    writeAt(m+offset,ItemId{name,strlen(name)});
                    bool expected=!strcmp(suffix,"") || !strcmp(suffix,"_2") || !strcmp(suffix,"_008") || !strcmp(suffix,"_1024");
                    for(unsigned j=0;j<equipmentCount;j++)
                        assert(stockMachine(0x2300,m,0x40,Equipment(j))==(expected && i==j));
                    assert(!stockMachine(0x2300,m,0x48,Equipment(i)));
                }
            }
        }
        layout.stock=backup;
        puts("PASS. All stock classes, original and numbered deliveries, shifted ID views, wrong classes and similar mod IDs.");
    }
    checkReorderedRegistry();
    testControls();
    testBucketBindings();
    testMount();
    float degrees;
    assert(!pitch({},degrees));
    assert(!pitch({0,0,std::numeric_limits<float>::quiet_NaN(),1},degrees));
    assert(!pitch({0,1,1,0},degrees));
    for(int y=-180;y<=180;y+=15) for(int t=-900;t<=900;t++){
        float a=t*.1f;
        Quat q=orientation(a,(float)y);
        assert(pitch(q,degrees)&&fabsf(degrees-a)<.001f);
        assert(pitch({-q.x,-q.y,-q.z,-q.w},degrees)&&fabsf(degrees-a)<.001f);
    }
    uintptr_t site=(uintptr_t)sim,m=(uintptr_t)machine,tool=(uintptr_t)part,game=0x140000000ull;
    writeAt(m,game+layout.wheelLoader);
    writeAt(m+layout.stock.classSource,ItemId{"large_loader_23",15});
    Reading rd{};
    assert(!sample(game,0,rd));
    assert(!sample(game,m,rd));
    writeAt(m+layout.couplerPose,orientation(9,76));
    assert(sample(game,m,rd)&&rd.tool==Tool::Mount&&fabsf(rd.degrees-9)<.001f);
    writeAt(m+layout.attachment,tool);
    writeAt(tool,game+layout.toolInterface);
    assert(!sample(game,m,rd));
    writeAt(m+layout.orientation,orientation(-14,118));
    uintptr_t spec=site+0x4000,ram=site+0x7000;
    writeAt(m+layout.specification,spec);
    writeAt(m+layout.hydraulics,ram);
    writeAt(ram+layout.hingeJoint,uintptr_t(1));
    writeAt(spec+layout.lowLimit,-30.f);writeAt(spec+layout.highLimit,55.f);
    writeAt(spec+layout.tiltRate,.8f);
    testDisplay(game,m);
    testHold(game,m,tool,ram);
    testDumpReturn(game,m,tool,ram);
    testAutoRelease(game,m,tool,ram);
    assert(correction(game,m,1,0,1,.016f)==0); // commanded but stationary
    assert(correction(game,m,-1,0,1,.016f)==0);
    writeAt(m+layout.armVelocity,.2f);
    const Tool kinds[]={Tool::Bucket,Tool::Plow,Tool::Other,Tool::Bucket,Tool::Forks,Tool::Jib,Tool::Other};
    for(int i=0;i<7;i++){
        writeAt(tool+layout.kind,(unsigned char)i);
        assert(sample(game,m,rd)&&rd.tool==kinds[i]&&fabsf(rd.degrees+14)<.001f);
        for(float lift : {1.f,-1.f}){
            writeAt(m+layout.armVelocity,.2f*lift);
            assert(correction(game,m,lift,0,1,.016f)<0.f);
            assert(correction(game,m,lift,-.2f,1,.016f)==-.2f);
            assert(correction(game,m,lift,.4f,1,.016f)==.4f);
        }
    }
    assert(correction(game,m,0,0,1,.016f)==0);
    assert(correction(game,m,1,0,0,.016f)==0);
    assert(correction(game,m,1,0,1,0)==0);
    // On the December 13 build 0x30 in the ram now holds inertia.
    // A nonzero load alone must never suppress auto level.
    if(!layout.couplingOnRam)writeAt(ram+0x30,1250.f);
    auto couplingBase=layout.couplingOnRam?ram:m;
    assert(correction(game,m,1,0,1,.016f)<0.f);
    writeAt(couplingBase+layout.couplingSteps,2);
    assert(correction(game,m,1,0,1,.016f)==0);
    ReturnToZero coupling{tool,0};
    assert(correction(game,m,0,0,1,.016f,&coupling)==0 && !coupling.tool);
    writeAt(couplingBase+layout.couplingSteps,0);
    writeAt(ram+layout.hingeJoint,uintptr_t(0));
    assert(correction(game,m,1,0,1,.016f)==0);
    writeAt(ram+layout.hingeJoint,uintptr_t(1));
    for(auto off:{layout.hold,layout.floatMode}){
        writeAt(m+off,uint8_t(1));assert(correction(game,m,1,0,1,.016f)==0);
        writeAt(m+off,uint8_t(0));
    }
    for(float limit:{-30.f,55.f}){
        writeAt(m+layout.armAngle,limit*rad);
        float lift=limit>0?1.f:-1.f;
        assert(correction(game,m,lift,0,1,.016f)==0);
        assert(correction(game,m,-lift,0,1,.016f)<0);
    }
    writeAt(m+layout.armAngle,0.f);
    // Enabling auto level at rest must work even at either lift limit.
    int cases=0;
    for(int spherical:{0,1})for(int hz:{30,60,120,240})
    for(float power:{1.f,.2f})for(float arm:{-30.f,0.f,55.f})for(float start:{-46.f,-5.f,-.3f,0.f,.3f,5.f,55.f}){
        writeAt(ram+layout.sphericalJoint,uintptr_t(spherical));
        writeAt(m+layout.armAngle,arm*rad);
        writeAt(m+layout.armVelocity,0.f);
        float dt=1.f/hz,target=.08f,actual=target;
        ReturnToZero initial{tool,0};
        for(int i=0;i<hz*(power<1?8:3);i++){
            writeAt(m+layout.tiltAngle,actual);
            writeAt(ram+(spherical?layout.sphericalTarget:layout.hingeTarget),target);
            writeAt(m+layout.orientation,orientation(start-(actual-.08f)/rad,60));
            float u=correction(game,m,0,0,power,dt,&initial);
            assert(fabsf(u)<=1.f && u*start>=0);
            target+=u*.8f*power*dt;
            actual+=(target-actual)*dt*12;
        }
        assert(!initial.tool && initial.seconds<3.f);
        assert(fabsf(start-(actual-.08f)/rad)<.04f);
        // Oscillation or driving over a hill must not restart it at rest.
        writeAt(m+layout.orientation,orientation(12,60));
        assert(correction(game,m,0,0,1,dt,&initial)==0);
        cases++;
    }
    for(auto off:{layout.hold,layout.floatMode}){
        ReturnToZero initial{tool,0};
        writeAt(m+off,uint8_t(1));
        assert(correction(game,m,0,0,1,.016f,&initial)==0 && !initial.tool);
        writeAt(m+off,uint8_t(0));
    }
    ReturnToZero initial{tool,0};
    assert(correction(game,m,0,.35f,1,.016f,&initial)==.35f && !initial.tool && initial.manualTool==tool);
    initial={tool+1,0};
    assert(correction(game,m,0,0,1,.016f,&initial)==0 && !initial.tool);
    initial={tool,0};
    for(int i=0;i<260;i++)correction(game,m,0,0,1,1.f/60,&initial);
    assert(!initial.tool);
    printf("PASS. %d stationary returns including both stops and both tilt rams. Override, replacement, hold, float and timeout.\n",cases);
    // Both hydraulic arrangements. Simulate actuator lag at several tick rates.
    for(int spherical:{0,1})for(int hz:{30,60,120,240})for(float lift:{1.f,-1.f})
    for(float start:{-32.f,-2.f,0.f,2.f,32.f}){
        writeAt(ram+layout.sphericalJoint,uintptr_t(spherical));
        float dt=1.f/hz,target=0.f,actual=0.f;
        for(int i=0;i<hz*2;i++){
            writeAt(m+layout.armAngle,lift*.2f*i*dt);
            writeAt(m+layout.armVelocity,lift*.2f);
            writeAt(m+layout.tiltAngle,actual);
            writeAt(ram+(spherical?layout.sphericalTarget:layout.hingeTarget),target);
            writeAt(m+layout.orientation,orientation(start-actual/rad,60));
            float u=correction(game,m,lift,0,1,dt);
            assert(fabsf(u)<=1.f && u*start>=0);
            target+=u*.8f*dt;
            actual+=(target-actual)*dt*12;
        }
        assert(fabsf(start-actual/rad)<.061f);
    }
    writeAt(m+layout.attachment,uintptr_t(0));
    assert(correction(game,m,1,0,1,.016f)==0);
    writeAt(m,game+0x55555);
    assert(!sample(game,m,rd));
    puts("PASS. Pitch, tool types, manual priority, detachment, arm limits and leveling.");
}
static Dial dial;
static Item items[Count+2];
void testDisplay(uintptr_t game,uintptr_t m){
    LivePart part{};
    part.name=podName;
    part.len=sizeof(podName)-1;
    uint8_t ranges[44*Count]{};
    LiveMesh mesh{&part,&part+1,&part+1,ranges,ranges+sizeof ranges,ranges+sizeof ranges};
    auto render=[&](Selection state=Selection{}){
        for(unsigned i=0;i<Count;i++){
            items[i].range=i;
            items[i].pose={{1,0,0},0,{0,1,0},0,{0,0,1},0,{}, {}};
        }
        ItemList list{items,items+Count,items+Count};
        assert(display(game,m,&mesh,&list,0,state));
        assert(list.end==items+14);
        return list.end;
    };
    writeAt(m+layout.payloadKg,12340.f);
    auto kg=layout.payloadKg;
    layout.payloadKg=0;
    assert(render()[-5].range==LoadMissing);
    layout.payloadKg=kg;
    auto end=render();
    assert(end[-5].range==LoadDot);
    for(int i=1;i<=4;i++)assert(end[i-5].range==Load+unsigned(i));
    auto tool=read<uintptr_t>(m+layout.attachment);
    Selection selection{Mode::AngleHold,m,tool,-20,Manual::DeepDump,31.f};
    end=render(selection);
    assert(items[1].range==HoldPointer && items[2].range==HoldManualLabel && items[3].range==HoldLine);
    assert(fabsf(items[3].pose.y.y-sinf(20*rad))<.00001f);
    assert(fabsf(items[1].pose.y.y-sinf(14*rad))<.00001f);
    // Go through the hydraulic controller and the real cab draw path.
    // Centered input is not proof that a saved-angle return has started.
    ReturnToZero initial{};
    writeAt(m+layout.orientation,orientation(-20,47));
    selection=Selection::capture(game,m);
    assert(fabsf(selection.savedAngle+20.f)<.001f);
    render(selection);
    const Pose saved=items[3].pose;
    auto checkLabel=[&](float pitch,float tilt,BucketInput input,Pieces label,float power=1.f,float lift=0.f){
        writeAt(m+layout.orientation,orientation(pitch,47));
        auto out=drive(selection,initial,game,m,lift,tilt,power,.016f,input);
        auto last=render(selection);
        assert(items[2].range==label);
        assert(items[3].range==HoldLine && !memcmp(&saved,&items[3].pose,sizeof saved));
        unsigned labels=0;
        for(auto p=items;p<last;p++)
            labels+=p->range==HoldLabel || p->range==HoldManualLabel;
        assert(labels==1);
        return out;
    };
    auto neutral=BucketInput::Neutral;
    checkLabel(-20,0,neutral,HoldLabel);
    checkLabel(-10,-.10001f,neutral,HoldManualLabel);
    checkLabel(-10,-.10f,neutral,HoldManualLabel);
    for(int i=0;i<600;i++){
        checkLabel(-10,i%2?.1f:0.f,neutral,HoldManualLabel,1.f,i%3?.8f:0.f);
        assert(selection.manual==Manual::Temporary);
    }
    // A temporary angle can coincide with the saved angle. Matching the
    // number alone or lifting the arm must not turn the label green.
    checkLabel(-20,.4f,neutral,HoldManualLabel);
    checkLabel(-20,0,neutral,HoldManualLabel);
    checkLabel(-20,0,neutral,HoldManualLabel,1.f,.9f);
    checkLabel(50,-1,neutral,HoldManualLabel);
    checkLabel(50,0,neutral,HoldManualLabel);
    checkLabel(55,0,BucketInput::Moving,HoldManualLabel);
    checkLabel(55,0,BucketInput::Unknown,HoldManualLabel);
    assert(checkLabel(55,0,neutral,HoldManualLabel,0.f)==0);
    for(auto flag:{layout.floatMode,layout.hold}){
        writeAt(m+flag,uint8_t(1));
        assert(checkLabel(55,0,neutral,HoldManualLabel)==0);
        writeAt(m+flag,uint8_t(0));
    }
    // Once the ram can run, return, interrupt, resume and settle.
    assert(checkLabel(55,0,neutral,HoldLabel)>0);
    checkLabel(25,.10001f,neutral,HoldManualLabel);
    checkLabel(25,.1f,neutral,HoldManualLabel,0.f);
    assert(checkLabel(25,.10f,neutral,HoldLabel)>0);
    assert(checkLabel(-20,0,neutral,HoldLabel)==0);
    assert(checkLabel(-20,0,neutral,HoldLabel,1.f,1.f)==0);
    checkLabel(-12,.3f,neutral,HoldManualLabel);
    checkLabel(-12,0,neutral,HoldManualLabel);
    selection=selection.toggle(game,m,Mode::AngleHold);
    assert(selection.mode==Mode::Off);
    writeAt(m+layout.orientation,orientation(-20,47));
    selection=selection.toggle(game,m,Mode::AngleHold);
    checkLabel(-20,0,neutral,HoldLabel);
    puts("PASS. Yellow for 600 centered frames, manual target overlap and unavailable hydraulics. Green on automatic return and saved hold.");
    for(int i=-55;i<=46;i++){
        selection.workingAngle=float(i);
        writeAt(m+layout.orientation,orientation(float(-i),47));
        end=render(selection);
        assert(items[3].range==HoldLine && !memcmp(&saved,&items[3].pose,sizeof saved));
        assert(fabsf(items[1].pose.y.y-sinf(i*rad))<.00001f);
    }
    writeAt(m+layout.orientation,orientation(-14,118));
    puts("PASS. Orange line fixed at +20 degrees while live needle and working pitch traverse the dial.");
    assert(end[-5].range==LoadDot && end[-1].range==Load+4);
    for(auto other:{Selection{Mode::AngleHold,m+8,tool,-20},Selection{Mode::AngleHold,m,tool+8,-20},
                    Selection{Mode::AutoLevel,m,tool,0},Selection{}}){
        end=render(other);
        for(auto it=items;it<end;++it)
            assert(it->range!=HoldPointer && it->range!=HoldLine && it->range!=HoldLabel && it->range!=HoldManualLabel);
    }
    writeAt(m+layout.attachment,uintptr_t(0));
    assert(render(selection)[-5].range==LoadMissing);
    writeAt(m+layout.attachment,tool);
    writeAt(m+layout.payloadKg,0.f);
    assert(render()[-1].range==Load);
    puts("PASS. Loader display with 12.34 t, empty coupler and zero load.");
    // Compare the actual draw suffix across adjacent ticks, with a nonzero
    // model base and a stock item before the instrument. Include empty and
    // replaced tools, both directions at each sign and digit transition,
    // and alternation between manual, auto and saved hold on every step.
    constexpr unsigned base=75;
    uint8_t data[44*(base+Count)]{};
    LiveMesh model{&part,&part+1,&part+1,data,data+sizeof data,data+sizeof data};
    Item stock{};
    stock.range=42;stock.pose.position[0]=19.25;
    items[0]=stock;
    const float states[]={-55.f,-10.f,-9.9f,-.1f,0,.1f,9.9f,10,46,0};
    const float weights[]={0.f,9994.f,9995.f,12340.f,99994.f,99995.f};
    unsigned draws=0;
    for(int cycle=0;cycle<5;cycle++)for(float kg:weights)for(float pitch:states)
      for(auto mode:{Mode::Off,Mode::AutoLevel,Mode::AngleHold}){
        writeAt(m+layout.orientation,orientation(pitch,46));
        writeAt(m+layout.payloadKg,kg);
        writeAt(m+layout.attachment,cycle==3?uintptr_t(0):tool);
        for(unsigned i=0;i<Count;++i){
            items[1+i].range=base+i;
            items[1+i].pose={{1,0,0},0,{0,1,0},0,{0,0,1},0,{}, {3.0,4.0,5.0,0.0}};
        }
        ItemList list{items,items+1+Count,items+1+Count};
        Selection choice{mode,m,tool,11.5f};
        choice.savedAngleActive=(cycle&1)!=0;
        assert(display(game,m,&model,&list,1,choice));
        assert(list.end==items+15 && !memcmp(items,&stock,sizeof stock));
        for(auto it=items+1;it!=list.end;++it)
            assert(it->range>=base && it->range<base+Count);
        ++draws;
    }
    writeAt(m+layout.attachment,tool);
    writeAt(m+layout.payloadKg,0.f);
    writeAt(m+layout.orientation,orientation(-14,118));
    for(unsigned i=0;i<Count;++i)items[1+i].range=base+i;
    auto originalId=read<ItemId>(m+layout.stock.classSource);
    writeAt(m+layout.stock.classSource,ItemId{"large_loader_mod",16});
    ItemList other{items,items+1+Count,items+1+Count};
    assert(!display(game,m,&model,&other,1,{}) && other.end==items+1 && !memcmp(items,&stock,sizeof stock));
    writeAt(m+layout.stock.classSource,originalId);
    ItemList bad{items,items+1+Count,items+1+Count};
    items[Count].range=0;
    assert(!display(game,m,&model,&bad,1,{}) && bad.end==bad.limit);
    items[Count].range=base+Blank;
    arrange(items+1,{},false,Mode::AngleHold,20,true);
    for(unsigned i=1;i<angleSlots;i++)assert(items[1+i].range==base+Blank);
    printf("PASS. %u consecutive loader updates, each with 14 slots and an untouched stock prefix.\n",draws);
}
static std::vector<uint8_t> fixture(int version,float dir,bool metal,bool glass){
    std::vector<uint8_t> bytes(2048);
    auto p=bytes.data();
    Header h={0x4d474944,unsigned(version),6,2,8,12};
    append(p,&h,sizeof h);
    const Part parts[]={
        {"rear",-1,{0,0,0},{0,0,0,1}},
        {"front",-1,{0,0,dir},{0,0,0,1}},
        {"cab_seat",0,{0,.75f,0},{0,0,0,1}},
        {"cab_wheel",0,{.04f,1.16f,.62f*dir},{0,0,0,1}},
        {"arm",1,{0,0,0},{0,0,0,1}},
        {"cab_frame",0,{0,.12f,0},{0,0,0,1}}
    };
    append(p,parts,sizeof parts);
    Range ranges[]={{5,10,0,metal?6u:0u,0},{0,glass?5u:10u,6,glass?6u:0u,4}};
    append(p,ranges,sizeof ranges);
    for(int i=0;i<8;i++){
        float x=i%4<2?-.8f:.8f,z=i%2?1.f:-.5f;
        Vertex v={{x,i<4?2.f+x*.08f:2.09f,z*dir},{0,-1,0},0xffffffff};
        append(p,&v,sizeof v);
    }
    unsigned ix[]={0,2,1,2,3,1,0,2,1,2,3,1};
    append(p,ix,sizeof ix);
    if(version==4){
        uint32_t groups=1;append(p,&groups,4);
        char name[32]="paint";append(p,name,32);
        int map[]={0,-1};append(p,map,8);
    }
    if(version==3){unsigned n=0;append(p,&n,4);}
    bytes.resize(p-bytes.data());return bytes;
}
void testMount(){
    assert(dial.build());
    const auto& blank=dial.ranges[Blank];
    assert(blank.count==3);
    for(unsigned i=0;i<blank.count;i++){
        auto v=dial.v[dial.idx[blank.first+i]].pos;
        assert(v.z>0 && v.z<.02f);
        assert(hypotf(v.x,v.y)+tensX*scale*reduction<.047f);
    }
    const auto& lineRange=dial.ranges[HoldLine];
    float extent=0;
    for(unsigned i=0;i<lineRange.count;i++){
        const auto& v=dial.v[dial.idx[lineRange.first+i]];
        if(v.color==rgb(0xff8216))extent=fmaxf(extent,v.pos.y/(scale*reduction));
        assert(hypotf(v.pos.x,v.pos.y)<86.f*scale*reduction);
    }
    assert(extent>83 && extent<86);
    puts("PASS. Orange hold marker extends beyond the pointer and stays inside the bezel.");
    // The green and yellow lettering must be in exactly the same place.
    auto hold=dial.ranges[HoldLabel];
    auto yellow=dial.ranges[HoldManualLabel];
    assert(yellow.count==hold.count);
    auto bucketLabel=dial.ranges[Label];
    assert(hold.count>0 && bucketLabel.count>0);
    float lowest=1,highest=-1;
    for(unsigned i=0;i<hold.count;i++){
        auto v=dial.v[dial.idx[hold.first+i]];
        assert(v.color==rgb(0x52ff82));
        auto y=dial.v[dial.idx[yellow.first+i]];
        assert(y.color==rgb(0xffed32));
        assert(v.pos.x==y.pos.x && v.pos.y==y.pos.y && v.pos.z==y.pos.z);
        assert(hypotf(v.pos.x,v.pos.y)<84*scale*reduction);
        lowest=fminf(lowest,v.pos.y);
    }
    for(unsigned i=0;i<bucketLabel.count;i++)
        highest=fmaxf(highest,dial.v[dial.idx[bucketLabel.first+i]].pos.y);
    assert(lowest>highest+scale*reduction);

    float halfWidth=0,peak=0;
    for(unsigned i=0;i<dial.nv;i++){
        auto pos=faceAxes(dial.v[i].pos);
        halfWidth=fmaxf(halfWidth,fabsf(pos.x));
        peak=fmaxf(peak,pos.y);
    }
    assert(fabsf(halfWidth-.055f)<.00001f && fabsf(peak-drop-.0045f)<.00001f);
    // The shared stem must reach both the roof plate and the back of
    // the dial. Keep the payload housing clear of the header, including
    // the high rear lip created by the downward tilt of the face.
    auto bounds=[](unsigned first,unsigned last){
        float low=1.f,high=-1.f;
        for(unsigned i=first;i<last;i++){
            float y=faceAxes(dial.v[i].pos).y;
            low=fminf(low,y);high=fmaxf(high,y);
        }
        return Point{low,high};
    };
    constexpr unsigned boxVerts=6*4;
    auto plate=bounds(0,2*boxVerts);
    auto stem=bounds(2*boxVerts,3*boxVerts);
    auto foot=bounds(5*boxVerts,6*boxVerts);
    auto instruments=bounds(12*boxVerts,dial.nv);
    assert(stem.y>plate.x && stem.x<foot.y);
    assert(drop-instruments.y>.046f && drop-instruments.y<.049f);
    assert(fabsf(drop-.141f)<.000001f);
    puts("PASS. Roof plate and foot overlap the stem, gauge clearance exceeds 46 mm.");
    for(unsigned k=0;k<dial.ni;k+=3){
        for(unsigned i=k;i<k+3;i++)assert(dial.idx[i]<dial.nv);
        auto a=dial.v[dial.idx[k]],b=dial.v[dial.idx[k+1]],c=dial.v[dial.idx[k+2]];
        assert((b.pos-a.pos).cross(c.pos-a.pos).dot(a.normal)>0);
    }
    for(int ver:{2,3,4})for(float sign:{-1.f,1.f})for(bool metal:{false,true})for(bool glass:{false,true}){
        auto bytes=fixture(ver,sign,metal,glass);Asset a{};Fit f{};
        assert(a.parse(bytes.data(),bytes.size()));
        if(!metal && !glass){assert(!fit(a,f));continue;}
        assert(fit(a,f) && f.rear==0 && f.forward==sign && f.metal==metal);
        assert(fabsf(f.roof.x-(.04f-.405f*sign))<.0001f);
        assert(fabsf(f.roof.y-(metal?2.12f+f.roof.x*.08f:2.09f))<.0001f && f.roof.z*sign>.6f);
        std::vector<uint8_t> out(bytes.size()+addedBytes(a,dial));
        assemble(a,dial,f,out.data());Asset b{};
        assert(b.parse(out.data(),out.size()) && b.h.parts==7 && b.h.ranges==2+Count);
        assert(!fit(b,f));
        assert(!memcmp(a.parts,b.parts,6*sizeof(Part))&&!memcmp(a.ranges,b.ranges,sizeof(Range)*2));
        assert(!memcmp(a.indices,b.indices,48)&&!memcmp(a.vertices,b.vertices,8*sizeof(Vertex)));
        assert(!memcmp(a.tail,b.tail,a.tailSize));
        if(ver==4)for(unsigned k=0;k<Count;k++)assert(read<int>(uintptr_t(b.tail)+44+4*k)==-1);
        for(unsigned k=2;k<b.h.ranges;k++){
            auto r=b.ranges[k];assert(r.material==10 && r.part==6 && safeRange(b.h,r));
            for(unsigned i=0;i<r.count;i++)assert(b.indices[r.first+i]+r.base<b.h.vertices);
        }
        Frame frame;
        assert(relative(b,6,0,frame));
        Vec under=frame.point(tiltBack({0,drop,0}));
        assert(fabsf(under.y-f.roof.y)<1.e-5f && fabsf(under.x-f.roof.x)<1.e-5f);
        assert(frame.z.z*sign>.89f && frame.z.y>.2f && frame.z.x*sign<-.34f);
        for(int turn=0;turn<360;turn+=10){
            auto q=orientation(13,float(turn));
            Vec mounted=rotate(q,frame.t)+rotate(q,frame.dir(tiltBack({0,drop,0})));
            Vec roof=rotate(q,under);Vec diff=mounted-roof;assert(diff.dot(diff)<1.e-10f);
        }
        a.h.vertices=3;assert(!fit(a,f)||!glass);
    }
    for(int i=-900;i<=900;i++)for(auto mode:{Mode::Off,Mode::AutoLevel,Mode::AngleHold}){
        for(unsigned k=0;k<Count;k++){
            auto& item=items[k];item.range=k;
            item.pose={{1,0,0},0,{0,1,0},0,{0,0,1},0,{}, {5.3,10.2,20.1,0}};
        }
        int tool=(i+900)%6;
        float held=-i*.1f;
        const bool savedActive=i%2==0;
        constexpr unsigned n=angleSlots;
        arrange(items,{i*.1f,Tool(tool)},true,mode,held,savedActive);
        bool marker=mode==Mode::AngleHold && Tool(tool)!=Tool::Mount;
        unsigned status=mode==Mode::AutoLevel?1:marker?2:0;
        int shown=i>550?-550:i< -460?460:-i;
        int v=shown<0?-shown:shown;
        unsigned visible=0;
        for(unsigned j=0;j<n;j++)visible+=items[j].range!=Blank;
        assert(n==9 && visible==5u+status+(v>0)+(v>=100));
        assert((items[2].range==Blank)==(status==0));
        assert((items[3].range==Blank)==(!marker));
        assert((items[5].range==Blank)==(v==0));
        assert((items[6].range==Blank)==(v<100));
        if(v>=100)assert(items[6].range==Amber+v/100);
        assert(items[0].range==Case && items[1].range==(marker?HoldPointer:Pointer));
        assert(items[4].range==Label+tool);
        if(status)assert(items[2].range==(mode==Mode::AutoLevel?Auto:i%2?HoldManualLabel:HoldLabel));
        if(marker){
            assert(items[3].range==HoldLine);
            auto& line=items[3].pose;
            float expected=clamp(i*.1f,-55.f,46.f)*rad;
            assert(fabsf(line.y.x-cosf(expected))<.00001f && fabsf(line.y.y-sinf(expected))<.00001f);
            assert(line.position[0]==5.3 && line.position[1]==10.2);
        }
        for(unsigned j=0;j<n;j++){
            if(items[j].range==Auto)assert(mode==Mode::AutoLevel);
            if(items[j].range==HoldLabel || items[j].range==HoldManualLabel ||
               items[j].range==HoldLine || items[j].range==HoldPointer)assert(marker);
        }
        if(v)assert(items[5].range==(shown>0?Plus:Minus));
        auto& needle=items[Pointer].pose;
        assert(fabsf(needle.y.x-cosf(shown*.1f*rad))<.00001f);
        assert(fabsf(needle.y.y-sinf(shown*.1f*rad))<.00001f);
        assert(fabsf(needle.x.cross(needle.y).dot(needle.z)-1)<.00001f);
        assert(needle.position[0]==5.3 && needle.position[1]==10.2);
        if(!i)assert(needle.y.x==1 && needle.y.y==0);
        assert(items[n-1].pose.x.x==1 && items[n-1].pose.y.y==1);
        assert(items[n-2].pose.position[0]<5.3);
        assert(items[n-1].range==(v<=5?Mint:Amber)+v%10);
        assert(items[n-2].range==(v<=5?Mint:Amber)+v/10%10);
        assert(fabs((items[n-2].pose.position[0]-items[n-1].pose.position[0])-.00968)<.000001);
    }
    for(unsigned k=0;k<Count;k++){
        items[k].range=k;
        items[k].pose={{1,0,0},0,{0,1,0},0,{0,0,1},0,{}, {0,0,0,0}};
    }
    // Every representable integer kg reading and both sides of each
    // round-to-nearest threshold, while filling the largest dial layout.
    for(unsigned kg=0;kg<99995;kg++){
        constexpr unsigned n=instrumentSlots;
        payload(items,float(kg));
        unsigned v=(kg+5)/10;
        assert(n==14 && items[9].range==LoadDot);
        assert((items[10].range==Blank)==(v<1000));
        if(v>=1000)assert(items[10].range==Load+v/1000);
        assert(items[n-3].range==Load+v/100%10);
        assert(items[n-2].range==Load+v/10%10);
        assert(items[n-1].range==Load+v%10);
        assert(items[n-3].pose.position[0]>0 && items[n-1].pose.position[0]<0);
    }
    for(float kg:{-1.f,99995.f,std::numeric_limits<float>::quiet_NaN(),
                  std::numeric_limits<float>::infinity()}){
        payload(items,kg);
        assert(items[9].range==LoadMissing);
        for(unsigned i=10;i<instrumentSlots;i++)assert(items[i].range==Blank);
    }
    puts("PASS. Payload in metric tonnes, kg rounding from 0 to 99994 and missing data.");
    printf("PASS. Roof and cab volume, rotated frame, both directions, DIGM 2-4, %u triangles, 1801 readings.\n",dial.ni/3);
}
