// Real rendering runs inside Dirt Town. Stub its narrow callback interfaces
// so the presentation adapter can also be exercised on Linux.
namespace digger {
using FindMachine=uintptr_t(*)(uintptr_t,uintptr_t);
excavator::Screen cab{};
excavator::Readings pageCab{};
char adaptedDepth[24]{};
bool enlarged=true;
uintptr_t identify(uintptr_t,uintptr_t machine){adaptedDepth[0]=0;return machine==73?73:0;}
}
template<class T> bool install(uint32_t,uint32_t,T,void**){return false;}
#include "native_cab.hpp"

namespace simulation {
using namespace cabcopy;
void hydraulicTest(uintptr_t m,uint8_t* machine,uint8_t* joints,float* flow){
    assert(kept(0,0,0,1,.02f)==1 && kept(0,0,-.1f,1,.02f)==1);
    assert(kept(0,0,.101f,1,.02f)==0 && kept(0,-1,1,1,.02f)==0);
    assert(kept(0,1,1,1,.02f)==1 && kept(0,0,NAN,1,.02f)<0);
    assert(kept(0,0,1,1,0)<0);
    for(int direction:{-1,1})for(int i=0;i<=100;++i){
        float requested=.5f*direction;
        auto actual=kept(0,requested*.03125f*(float(i)/100),requested,1,.03125f);
        assert(percent(actual)==i);
    }
    auto store=[](uint8_t* p,auto value){memcpy(p,&value,sizeof value);};
    alignas(8) uint8_t states[4*48]{};
    alignas(8) uint8_t motors[4][0x340]{};
    for(int j=0;j<4;++j)store(states+48*j,uintptr_t(motors[j]));
    float rates[4]={0,-.5f,.5f,1};
    store(machine+0x1310,controls::Vector<uint8_t>{states,states+sizeof states,states+sizeof states});
    store(machine+0x1f60,controls::Vector<float>{rates,rates+4,rates+4});
    for(int j=0;j<4;++j)store(joints+224*j+0x60,1.f);
    auto apply=+[](uintptr_t vehicle,uintptr_t,float dt){
        auto span=read<blade::Span>(vehicle+0x1310);
        float velocity[]={0,-.4f,.3f,0};
        for(int i=0;i<4;++i){
            float v=velocity[i]*dt;
            memcpy((void*)(span.first+48*i+16),&v,sizeof v);
        }
    };
    scripted::oldUpdate=(void*)apply;
    scripted::watch=m;
    scripted::jointStep(m,0,.03125f);
    Readings actual{},stock{};
    hydraulics(m,actual,&scripted::lastSample);
    // Native order is boom, stick, bucket, slew, thumb.
    uint8_t native[256]{},pump[32]{};
    PageLayout p{};p.ram=12;p.pump=80;p.flow=8;
    float saved[]={1.f,.8f,0,.6f,-1};
    memcpy(native+p.ram,saved,sizeof saved);
    // The format 2 demand is 75% even though the motor impulses are
    // zero. The stock pump reports 100% available in this case.
    assert(*flow==.75f);
    store(native+p.pump,uintptr_t(pump));store(pump+p.flow,1.f);
    readRams(stock,uintptr_t(native),p);
    assert(!memcmp(actual.hydraulic,stock.hydraulic,sizeof stock.hydraulic));
    assert(actual.hydraulic[0]==60 && actual.hydraulic[2]==80 && actual.hydraulic[3]==0);
    assert(actual.hydraulic[Pump]==100);
    store(motors[1]+0x33c,-250000.f);
    scripted::jointStep(m,0,.03125f);
    assert(fabsf(scripted::lastSample.flow-.96875f)<.000001f);
    assert(pumpFlow(1,4000000,.5f)==.5f && pumpFlow(.5f,0,.5f)==1.f);
    assert(pumpFlow(.5f,INFINITY,.03125f)<0);
    scripted::watch=0;scripted::lastSample={};
    puts("PASS. Stock ram response and pump parity, both directions, 10% neutral, stalls, limits and missing thumb.");
}
void gradeBindings(){
    using namespace controls;
    Control rows[3]{};Definition* defs[3]{};
    rows[0].id="excavator.hold_grade_held";rows[0].owner=-1;rows[0].kind=1;
    rows[0].scope=layout.keys.excavatorScope;rows[0].axis=32;
    Registry reg{};reg.rows={rows,rows+1,rows+3};reg.definitions={defs,defs+1,defs+3};
    travel::Model t{};strcpy(t.id,"liebherr_r9350");
    t.boom=4;t.left=0;t.right=1;t.owner=7;t.active=true;
    layout.native.parse=1;
    t.addGrade(&reg,malloc,free,nullptr);t.addGrade(&reg,malloc,free,nullptr);
    assert(t.gradeRow==1 && reg.rows.end==rows+2 && !strcmp(rows[1].section,"GRADE HOLD"));
    assert(!strcmp(rows[1].id,"mod.liebherr_r9350.hold_grade_held") && rows[1].owner==7);
    DeviceSet devices[2]{};
    struct Driver {
        DeviceSet* devices;
        bool inRange(unsigned i){return i<2;}
        Slot* slot(unsigned i,unsigned d){return &devices[i].device[d];}
        float value(const Source& s,unsigned,bool){return s.type && s.code==31?1.f:0.f;}
    } driver{devices};
    auto& stock=devices[0].device[2].primary;stock.type=1;stock.code=31;
    travel::Channels c{7,{}};
    t.assist=300;t.mix(driver,c);assert(t.gradeDown && fabsf(c.lever[4]-.3f)<1e-6f);
    auto& overrideKey=devices[1].device[2].primary;overrideKey.type=1;overrideKey.code=30;
    c.lever[4]=-.3f;t.mix(driver,c);assert(!t.gradeDown && c.lever[4]==-.3f);
    t.momentary=1;c.lever[4]=0;
    t.mix(driver,c);assert(c.lever[4]==0);
    overrideKey.code=31;t.mix(driver,c);assert(t.gradeDown && c.lever[4]>.2f);
    assert(scripted::correction(0,10)==0 && scripted::correction(.02f,10)==0);
    assert(scripted::correction(-5,10)==-550 && scripted::correction(5,10)==550);
    assert(scripted::correction(NAN,10)==0 && scripted::correction(2,-1)==0);
    layout.native.parse=0;
    puts("PASS. Grade Hold section, stock HID inheritance, R 9350 rebind, manual priority and limited boom correction.");
}
void nativePanel(uintptr_t site,uintptr_t m,const std::vector<Item>& items,unsigned first,const LiveMesh& live){
    auto copy=items;copy.resize(first+3);
    auto submit=[&](){
        for(unsigned j=0;j<3;++j)copy[first+j].range=uint16_t(first+j);
        ItemList list{copy.data(),copy.data(),copy.data()+copy.size()};
        scripted::draw<1>(0,m,&live,0,&list);
        assert(scripted::captured.m==m && scripted::captured.rig.seen==31);
    };
    scripted::view={};scripted::view.cab.machine=m;
    submit();
    for(unsigned i=first;i<first+3;i++)assert(copy[i].range==first+1);
    for(int rock:{0,1}){
        auto& t=scripted::view.marker;
        t.machine=m;t.rock=rock;t.pose={};t.pose.x.x=t.pose.y.y=t.pose.z.z=1;
        submit();
        assert(copy[first].range==first+rock*2 && copy[first].pose.x.x==3 &&
            copy[first].pose.y.y==1 && copy[first].pose.z.z==3);
    }
    oem::oldGate=(void*)digger::identify;
    assert(oem::registerCab(site,m)==m && oem::registerCab(site,73)==73 && !oem::registerCab(site,m+1));
    scripted::view.grade={3,-1,.25f,0,false,true};
    uintptr_t result=oem::identify(site,m);auto& f=oem::panelData;
    assert(result==f.id() && result!=m && f.active && digger::cab.machine==m);
    assert(read<int>(result+0x5c8)==3 && read<uint8_t>(result+0x5bc)==1 && !read<uint8_t>(result+0x5c4));
    assert(fabsf(read<float>(result+0x5d8)-.25f*oem::ratio)<.00001f);
    const auto& cap=scripted::captured;
    Pose arm{};oem::pose<1>(&arm,result);
    assert(fabs(f.world(float(arm.position[2]),f.origin.z)-cap.rig.at(StickPart).z)<.0001);
    auto height=+[](uintptr_t,float x,float z){return x+z;};
    oem::oldCall[3]=(void*)height;
    float x=float(f.origin.x)+oem::ratio,z=float(f.origin.z)+2*oem::ratio;
    float h=oem::terrain<3>(site,x,z);
    assert(fabsf(h-f.height(float(f.origin.x+f.origin.z+3)))<.001f);
    f.grade.flat=true;f.grade.datum=3;
    assert(oem::level<6>(site,result,-1,x,z,&h) && h==f.height(3));
    scripted::view.second=true;oem::identify(site,m);assert(digger::pageCab.machine==m);
    assert(oem::identify(site,73)==73 && !f.active && oem::terrain<3>(site,x,z)==x+z);
    assert(!oem::identify(site,m+1) && !f.active);
    puts("PASS. Native diagram selection, poses, scaled terrain, grade data, both pages, 3x ring, no extra screen surface.");
}
}
namespace simulation {
void gradePlanTest(const char* path){
    std::string bytes="name = \"Liebherr R 9350\"\n[scripts]\nstep = \"liebherr_r9350.luau\"\n"
        "[model]\nfile = \"liebherr_r9350.mesh\"\n[[body]]\nname = \"hull\"\n"
        "[[body]]\nname = \"bucket\"\n[[engine]]\nname = \"engine\"\n[[ram]]\nname = \"boom_ram\"";
    if(path){
        std::ifstream file(path,std::ios::binary);assert(file.good());
        bytes.assign(std::istreambuf_iterator<char>(file),{});
    }
    const std::string saved=bytes;
    Buffer raw{(uint8_t*)bytes.data(),bytes.size(),bytes.size(),0};
    assert(oem::matches(raw));
    auto parse=+[](const Buffer* text,void* original,void* dst,void* failure){
        if(text==original)return true;
        auto result=(std::string*)dst;
        result->assign((const char*)text->data,text->size);
        assert(!oem::matches(*text));
        return !failure;
    };
    oem::oldPlan=(void*)parse;
    std::string output;
    assert(oem::plan(&raw,&raw,&output,&raw) && !scripted::gradeLoaded);
    assert(oem::plan(&raw,&raw,&output,nullptr) && scripted::gradeLoaded);
    assert(bytes==saved && output==saved+oem::gradePlan);
    bytes[bytes.find("R 9350",bytes.find("name = "))]='T';assert(!oem::matches(raw));
    if(path)printf("Verified supplied R 9350 description (%zu bytes).\n",saved.size());
    scripted::gradeLoaded=false;
    puts("PASS. In-memory grade descriptor, unrelated model exclusion, retry and duplicate prevention.");
}
void gradeResponse(){
    using namespace scripted;
    auto area=+[](uintptr_t,uintptr_t,float,float){return 3;};
    auto sample=+[](uintptr_t,uintptr_t,int area,float,float,float* y){*y=1;return area==3;};
    auto savedGame=game;
    const auto saved=layout.native;
    game=std::min(uintptr_t(area),uintptr_t(sample))-1;
    layout.native.area=uint32_t(uintptr_t(area)-game);
    layout.native.sample=uint32_t(uintptr_t(sample)-game);
    alignas(8) uint8_t machine[0x2000]{},spec[0x1100]{};
    uintptr_t pointer=uintptr_t(spec);memcpy(machine+0x12e8,&pointer,sizeof pointer);
    spec[0xb40]=1;
    auto owner=uintptr_t(machine);
    Capture cap{};cap.mt.r9350=true;cap.rig.seen=31;
    cap.rig.pose[House].z.z=1;cap.rig.pose[ToolPart].position[2]=10;
    travel::Model driver{};driver.gradeRow=4;
    Display d{};
    gradeLoaded=true;
    auto readout=[&](){
        driver.assist=0;gradeTick(1,owner,driver,cap,d);return driver.assist;
    };
    assert(!readout() && d.grade.area==3);
    driver.gradeDown=1;assert(readout()>0);
    cap.rig.pose[ToolPart].position[1]=1;assert(!readout());
    cap.rig.pose[ToolPart].position[1]=1.6;assert(readout()<0);
    driver.gradeDown=0;assert(!readout());
    machine[0x5bc]=1;machine[0x5c8]=3;assert(readout()<0);
    float offset=.6f;memcpy(machine+0x5d8,&offset,sizeof offset);assert(!readout());
    machine[0x5c8]=2;assert(!readout());
    gradeLoaded=false;game=savedGame;layout.native=saved;
    puts("PASS. Grade selection, momentary and toggle, raise, lower, neutral, offset, missing grade.");
}
}
