#include <cassert>
#include <cstdlib>
#include <fstream>
#include <vector>
#include "travel.hpp"
#include "script_data.hpp"
#include "fixtures.hpp"
#include "rock_surface.hpp"
#include "preferences.hpp"
using namespace bucket;
#define __try try
#define __except(x) catch(...)
#define __finally catch(...){throw;} if(true)
using LONG=int;
using SRWLOCK=int;
#define SRWLOCK_INIT 0
int InterlockedExchange(volatile int *v,int n){int o=*v;*v=n;return o;}
void AcquireSRWLockExclusive(int*){}
void ReleaseSRWLockExclusive(int*){}
void AcquireSRWLockShared(int*){}
void ReleaseSRWLockShared(int*){}
uint64_t GetTickCount64(){return 150;}
uintptr_t game=0;
struct Api { void Log(const char*,const char*,...){} } logger,*ml=&logger;
constexpr char MOD[]="test";
namespace digger { using Height=float(*)(uintptr_t,float,float); LONG extraMount=0; }
struct Buffer { uint8_t* data;size_t size,capacity;uintptr_t unused; };
controls::Alloc gameAlloc=malloc;
controls::Free gameFree=free;
#include "script_runtime.hpp"
#include "native_screen.hpp"

namespace {
alignas(8) uint8_t scene[0x26000]{},machine[0x2000]{};
const uintptr_t site=uintptr_t(scene),m=uintptr_t(machine);
void enter(const char* name){
    ItemId id{name,strlen(name)};
    memcpy(machine+layout.stock.classSource,&id,sizeof id);
    scripted::tick(site,m);
}
using namespace controls;
struct Device {
    DeviceSet* input;
    unsigned context=7;
    bool inRange(unsigned index){return index<40;}
    Slot* slot(unsigned index,unsigned device){return &input[index].device[device];}
    float value(const Source& s,unsigned,bool){return s.type?s.code*.01f:0;}
};
void bindings(){
    auto& f=scripted::controlsForSeat;
    Control rows[40]{};
    Definition* defs[40]{};
    DeviceSet keys[40]{},defaults[40]{};
    Vector<uint8_t> overrides[40]{};
    Registry reg{};
    int n=0;
    auto add=[&](const char* name,int owner,int axis){
        auto& c=rows[n++];c.id=name;c.owner=owner;c.kind=2;c.scope=owner<0?9:12;
        c.axis=uint8_t(axis);c.section=owner<0?"TRAVEL":"HYDRAULICS";
    };
    add("excavator.travel",-1,10);add("excavator.travel_steer",-1,11);
    add("mod.feeder.track_left",3,33);add("mod.feeder.track_right",3,34);
    add("mod.dozer.track_left",4,33);add("mod.dozer.track_right",4,34);
    add("mod.liebherr_r9350.track_left",7,33);add("mod.liebherr_r9350.track_right",7,34);
    add("mod.liebherr_r9350.boom",7,37);add("mod.liebherr_r9350.stick",7,38);
    add("mod.liebherr_r9350.swing",7,36);add("mod.liebherr_r9350.bucket",7,39);
    add("mod.digger.track_left",8,33);add("mod.digger.track_right",8,34);
    add("mod.digger2.track_left",9,33);add("mod.digger2.track_right",9,34);
    add("mod.liebherr_r9350.aux",7,64);
    reg.rows={rows,rows+n,rows+40};reg.definitions={defs,defs+n,defs+40};
    Bindings b{{keys,keys+n,keys+40},{defaults,defaults+n,defaults+40},{overrides,overrides+n,overrides+40}};
    keys[0].device[2].primary.code=111;
    for(int i:{6,7}){
        auto& hid=keys[i].device[2];
        hid.primary.type=hid.negative.type=2;
        hid.primary.deviceId=hid.negative.deviceId=uint64_t(1234+i);
        hid.primary.code=4;hid.negative.code=32;
    }
    DeviceSet saved[]={keys[6],keys[7]};
    f.install(&reg,malloc,free,&b);
    assert(f.used==1 && reg.rows.end==rows+n+5);
    assert(rows[0].machines==0x80 && rows[1].machines==0x80 && keys[0].device[2].primary.code==111);
    auto q=f.find({"liebherr_r9350_37",17});assert(q && q==f.models);
    for(auto name:{"liebherr_r9350","delivered_liebherr_r9350","delivered_liebherr_r9350_17"})
        assert(f.find({name,strlen(name)})==q);
    for(auto name:{"delivered_liebherr_r9350x","other_liebherr_r9350","delivered_dozer","delivered_liebherr_r9350_test"})
        assert(!f.find({name,strlen(name)}));
    assert(!f.find({"liebherr_r9350X",15}) && !f.find({"dozer",5}));
    int v=q->index[0],t=q->index[1],d=q->index[2];
    assert(v==n && t==n+1 && d==n+2);
    assert(!strcmp(rows[v].positive,"forward") && !strcmp(rows[v].negative,"reverse"));
    assert(!strcmp(rows[t].positive,"right") && !strcmp(rows[t].negative,"left"));
    for(int i=0;i<5;++i){
        auto& c=rows[n+i];assert(c.owner==7 && c.scope==12 && c.axis==(i<2?63-i:0));
        assert(!strcmp(c.section,i<2?"TRAVEL":"SWITCHES"));
        assert(c.kind==(i<2?2:0));
    }
    assert(keys[d].device[0].primary.code==19 && keys[d+1].device[0].primary.code==75 && keys[d+2].device[0].primary.code==78);
    keys[d].device[0].primary.type=0;
    strcpy(f.ids,"custom, digger");
    // Simulate the original sections being restored on a menu rebuild.
    for(int i:{6,7,v,t,d})rows[i].section="HYDRAULICS";
    f.install(&reg,malloc,free,&b);
    assert(!strcmp(rows[v].section,"TRAVEL") && !strcmp(rows[t].section,"TRAVEL"));
    assert(!strcmp(rows[d].section,"SWITCHES"));
    assert(f.used==2 && f.models[1].owner==8 && reg.rows.end==rows+n+10);
    assert(!keys[d].device[0].primary.type);
    assert(rows[v].axis==63 && rows[t].axis==62 && rows[n-1].axis==64);
    for(int i:{6,7,12,13})assert(!strcmp(rows[i].section,"TRAVEL"));
    for(int i:{2,3,4,5,8,9,10,11,14,15})assert(!strcmp(rows[i].section,"HYDRAULICS"));
    assert(!memcmp(saved,&keys[6],sizeof saved) && rows[6].axis==33 && rows[7].axis==34);
    keys[d+1].device[0].primary.type=keys[d+2].device[0].primary.type=0;
    Device dev{keys};
    travel::Channels c{7,{}};
    // Simulate the game's owner-specific gather pass from the registered row axes.
    auto gather=[&](travel::Channels& out){
        for(int i=0;i<2;++i){
            auto& row=rows[q->index[i]];
            if(row.owner==out.owner)out.lever[row.axis-33]=q->axis(dev,i);
        }
    };
    auto sample=[&](){gather(c);q->mix(dev,c);};
    auto& forward=keys[v].device[2].primary;
    auto& left=keys[t].device[2].negativeAlt;
    forward.type=left.type=2;forward.code=65;left.code=25;
    sample();
    assert(fabsf(c.lever[0]-.4f)<.0001f && fabsf(c.lever[1]-.9f)<.0001f);
    assert(!c.lever[30] && !c.lever[29]);
    q->mix(dev,c);assert(fabsf(c.lever[0]-.4f)<.0001f); // consumed once
    forward.type=left.type=0;
    c={7,{}};keys[v].device[0].negative.type=1;keys[v].device[0].negative.code=100;
    sample();assert(c.lever[0]==-1 && c.lever[1]==-1);
    keys[v].device[0].negative.type=0;
    keys[t].device[1].primary.type=2;keys[t].device[1].primary.code=100;
    c={7,{}};sample();assert(c.lever[0]==1 && c.lever[1]==-1);
    c={8,{}};q->mix(dev,c);assert(!c.lever[0] && !c.lever[1]);
    keys[t].device[1].primary.type=0;
    c={7,{.3f,-.4f}};keys[d].device[1].alternate.type=1;keys[d].device[1].alternate.code=100;
    q->mix(dev,c);
    assert(q->consume()==(1u<<travel::Depth) && c.lever[0]==.3f && c.lever[1]==-.4f);
    q->mix(dev,c);assert(!q->consume());
    keys[d].device[1].alternate.type=0;
    q->mix(dev,c);
    keys[d+2].device[2].primary.type=1;keys[d+2].device[2].primary.code=100;
    q->mix(dev,c);assert(q->consume()==(1u<<travel::Next));
    alignas(8) uint8_t output[96]{};
    travel::Channels owners[2]={{8,{}},{7,{}}};
    auto view=Vector<travel::Channels>{owners,owners+2,owners+2};
    memcpy(output+layout.keys.modOutput,&view,sizeof view);
    keys[d+2].device[2].primary.type=0;
    scripted::ready=true;
    enter("delivered_liebherr_r9350");
    assert(f.seated==7 && scripted::view.cab.machine==m);
    auto drive=[&](int pedalY,int pedalX,int button36,int button35,float l,float r){
        auto& rev=keys[v].device[2].negative;
        auto& turn=keys[t].device[2].primary;
        forward.type=rev.type=turn.type=left.type=2;
        forward.code=pedalY;rev.code=pedalX;turn.code=button36;left.code=button35;
        owners[1]={7,{}};owners[1].lever[31]=.8f;
        gather(owners[1]);
        auto motion=f.poll(dev,output);
        assert(motion==((l+r!=0.f?1u:0u)|(l!=r?2u:0u)));
        assert(!owners[0].lever[0] && !owners[0].lever[1]);
        assert(fabsf(owners[1].lever[0]-l)<.0001f && fabsf(owners[1].lever[1]-r)<.0001f);
        assert(owners[1].lever[31]==.8f);
    };
    drive(65,0,0,0,.65f,.65f);drive(0,90,0,0,-.9f,-.9f);
    drive(0,0,100,0,1,-1);drive(0,0,0,100,-1,1);
    drive(80,0,40,0,1,.4f);drive(0,0,0,0,0,0);
    enter("delivered_dozer");assert(f.seated==-1);
    drive(65,0,0,0,0,0);
    enter("delivered_liebherr_r9350");dev.context=layout.keys.excavator;
    drive(65,0,0,0,0,0);
    dev.context=layout.keys.modContext;
    // If all 32 owner channels are used, resolve assigned sources directly.
    auto full=*q;full.combined[0]=full.combined[1]=-1;
    c={7,{}};full.mix(dev,c);assert(fabsf(c.lever[0]-.65f)<.0001f && c.lever[0]==c.lever[1]);
    // Simulate device roles from the saved controls. Values here are the
    // game's calibrated outputs. Native gathering uses registered IDs and
    // axis numbers, independent of Model::axis or the fallback reader.
    const auto driveRow=locate(reg.rows,reg.rows.end-reg.rows.first,"mod.liebherr_r9350.travel");
    const auto steerRow=locate(reg.rows,reg.rows.end-reg.rows.first,"mod.liebherr_r9350.travel_steer");
    assert(driveRow==v && steerRow==t);
    enum TestRole { Pedal=1,StickLeft,StickRight };
    auto map=[&](int row,TestRole role,unsigned positive,unsigned negative){
        auto& s=keys[row].device[2];s={};
        s.primary.type=s.negative.type=2;
        s.primary.device=s.negative.device=role;
        s.primary.code=positive;s.negative.code=negative;
    };
    map(v,Pedal,1,0);map(t,StickLeft,36,35);map(6,StickLeft,4,32);map(7,StickRight,4,32);
    DeviceSet user[]={keys[6],keys[7],keys[v],keys[t]};
    f.install(&reg,malloc,free,&b);
    assert(reg.rows.end==rows+n+10 && !memcmp(user,keys+6,2*sizeof(DeviceSet)) &&
           !memcmp(user+2,keys+v,2*sizeof(DeviceSet)));
    auto button=[](unsigned number){return uint64_t(1)<<(number-1);};
    auto hid=[&](float x,float y,uint64_t buttonsLeft,uint64_t buttonsRight,float l,float r){
        const float axes[]={x,y};
        auto readSource=[&](const Source& source){
            if(!source.type)return 0.f;
            if(source.device==Pedal){assert(source.code<2);return axes[source.code];}
            auto mask=source.device==StickLeft?buttonsLeft:buttonsRight;
            assert(source.code>0 && source.code<=36);
            return mask&button(source.code)?1.f:0.f;
        };
        owners[1]={7,{}};
        for(auto* row=rows;row!=reg.rows.end;++row){
            if(row->owner!=7 || row->kind!=2 || row->axis<33 || row->axis>64)continue;
            auto& s=keys[row-rows].device[2];
            owners[1].lever[row->axis-33]=readSource(s.primary)-readSource(s.negative);
        }
        f.poll(dev,output);
        assert(fabsf(owners[1].lever[0]-l)<.0001f && fabsf(owners[1].lever[1]-r)<.0001f);
        assert(!owners[1].lever[29] && !owners[1].lever[30]);
    };
    scripted::ready=false;
    scripted::tick(site,m);
    hid(0,.5f,0,0,.5f,.5f);hid(.75f,0,0,0,-.75f,-.75f);
    hid(0,0,button(36),0,1,-1);hid(0,0,button(35),0,-1,1);
    hid(0,.5f,button(36),0,1,-.5f);hid(0,0,button(35)|button(36),0,0,0);
    hid(0,0,button(4),button(32),1,-1);hid(0,0,0,0,0,0);
    scripted::tick(0,m);assert(f.seated==-1);
    scripted::ready=true;enter("delivered_liebherr_r9350");
    puts("PASS. Pedals Y/X, left buttons 36/35, direct buttons 4/32, release and pivot with the display unavailable.");
    puts("PASS. Delivered R 9350 seat, track grouping, reserved channel collision, pedals and steering buttons.");
    puts("PASS. Excavator-only rows, saved HID devices, reverse, pivot, mixed steering and owner isolation.");
}
void data(){
    using namespace cabcopy;
    assert(onPlate({0,.24f,3.27f}) && !onPlate({0,-1.27f,3.88f}) && !onPlate({0,2.23f,1.71f}));
    assert(inside({0,1,2}) && !inside({0,-1,2}) && !inside({2,1,2}));
    alignas(8) uint8_t machine[0x2000]{},spec[0x1600]{},joint[224*4]{};
    auto put=[](uint8_t* ptr,auto value){memcpy(ptr,&value,sizeof value);};
    const char* names[]={"boom_ram","stick_ram","slew_ram","bucket_ram"};
    for(int i=0;i<4;i++){
        put(joint+224*i+0x68,ItemId{names[i],strlen(names[i])});joint[224*i+0xd0]=1;
    }
    float values[]={.6f,.8f,.59f,1},channels[]={.75f,1};
    put(machine+0x12e8,uintptr_t(spec));put(spec+0x38,Vector<uint8_t>{joint,joint+sizeof joint,joint+sizeof joint});
    put(machine+0x1d28,Vector<float>{values,values+4,values+4});
    put(machine+0x13a8,Vector<float>{channels,channels+2,channels+2});
    layout.scriptRams=layout.scriptFlow=true;
    Readings r{};hydraulics(uintptr_t(machine),r);
    int expected[]={59,60,80,100,-1,75};
    assert(!memcmp(r.hydraulic,expected,sizeof expected));
    simulation::hydraulicTest(uintptr_t(machine),machine,joint,channels);
    layout.scriptRams=false;r={};hydraulics(uintptr_t(machine),r);
    for(int v:r.hydraulic)assert(v==-1);
    puts("PASS. Pump, named rams, absent thumb, floor contact geometry and bucket volume limits.");
}
// A host reader stand-in. Validate the packed bytes supplied by the actual
// runtime hook and retain only owned live records after the buffer is freed.
struct Reader {
    const Buffer* source;
    std::vector<LivePart> parts;
    std::vector<uint8_t> ranges;
    bool reject=false;
    int attempts=0,retries=0;
    static bool parse(const Buffer* file,LiveMesh* out,void* context){
        auto& self=*static_cast<Reader*>(context);
        ++self.attempts;
        if(file==self.source){++self.retries;return true;}
        if(self.reject)return false;
        Asset a{};assert(file->data!=self.source->data && file->size<=cabcopy::maxPacked);
        assert(a.parse(file->data,file->size) && a.h.parts<=1024 && a.h.ranges<=2048);
        auto name=scripted::nativeEnabled?cabcopy::nativeTag:cabcopy::tag;
        assert(a.find(name)==int(a.h.parts-1));
        auto& parts=self.parts;auto& ranges=self.ranges;
        parts.resize(a.h.parts);ranges.resize(a.h.ranges*44);
        auto& p=parts.back();auto& child=a.parts[a.h.parts-1];
        p.pivot=child.pivot;p.parent=child.parent;p.rotation=child.rotation;
        p.name=name;p.len=strlen(name);
        assert(p.parent==a.find("house") && child.rotation.w==1 && p.pivot.dot(p.pivot)<400);
        uint64_t indices=0;
        for(unsigned i=0;i<a.h.ranges;++i){
            auto& r=a.ranges[i];
            assert(r.part<a.h.parts && r.material<=11 && safeRange(a.h,r) && !(r.count%3));
            memcpy(ranges.data()+44*i,&r.part,4);indices+=r.count;
        }
        assert(indices==a.h.indices);
        for(unsigned i=0;i<a.h.vertices;++i){
            auto& v=a.vertices[i];
            assert(v.pos.dot(v.pos)<400 && v.normal.valid());
        }
        *out={parts.data(),parts.data()+parts.size(),nullptr,ranges.data(),ranges.data()+ranges.size(),nullptr};
        printf("PASS. Format 2 limits, %zu of %zu bytes, original buffer preserved.\n",file->size,cabcopy::maxPacked);
        return true;
    }
};
void runtime(const uint8_t* bytes,size_t size,const std::vector<Item>& items,unsigned base){
    std::vector<uint8_t> original(bytes,bytes+size);
    Buffer file{original.data(),size,size,0};
    Reader reader{};reader.source=&file;
    LiveMesh live{};
    scripted::oldParse=reinterpret_cast<void*>(&Reader::parse);
    reader.reject=true;
    assert(scripted::decode(&file,&live,&reader) && reader.attempts==2 && reader.retries==1);
    reader.reject=false;
    assert(scripted::decode(&file,&live,&reader) && reader.attempts==3 && reader.retries==1);
    assert(scripted::count==1 && file.data==original.data() && file.size==size && !memcmp(bytes,original.data(),size));
    auto submit=+[](uintptr_t,uintptr_t,const LiveMesh*,uintptr_t,ItemList* list){list->end=list->limit;};
    scripted::oldDraw[0]=scripted::oldDraw[1]=reinterpret_cast<void*>(submit);
    auto& f=scripted::controlsForSeat;
    enter("delivered_liebherr_r9350");
    assert(scripted::view.cab.machine==m && f.seated==7);
    auto copy=items;
    ItemList list{copy.data(),copy.data(),copy.data()+copy.size()};
    scripted::draw<0>(0,m,&live,0,&list);
    assert(scripted::captured.m==m && scripted::captured.rig.seen==31 && scripted::posted);
    assert(copy[base+1].range==base+cabcopy::Page1);
    scripted::tick(site,m);
    assert(scripted::view.depthValid);
    f.models[0].pending=(1u<<travel::Next)|(1u<<travel::Depth);
    scripted::tick(site,m);
    assert(scripted::view.second && scripted::view.cab.depthPerception);
    copy=items;list={copy.data(),copy.data(),copy.data()+copy.size()};
    scripted::draw<1>(0,m,&live,0,&list);
    assert(copy[base+1].range==base+cabcopy::Page2);
    f.models[0].pending=1u<<travel::Prev;
    scripted::tick(site,m);assert(!scripted::view.second);
    scripted::nativeEnabled=true;
    assert(scripted::decode(&file,&live,&reader));
    unsigned prefix=0;
    assert(cabcopy::panel(live,prefix) && prefix==base && live.rangeEnd-live.ranges==44*(base+3));
    simulation::nativePanel(site,m,items,base,live);
    scripted::nativeEnabled=false;
    scripted::tick(site,0);
    assert(!scripted::view.cab.machine && f.seated==-1 && !scripted::warningOnce && !scripted::noDraw);
    puts("PASS. Runtime reader fallback, both cab draws, switch events and seat exit.");
}
void testMesh(Asset& a, const uint8_t* bytes,size_t size){
    using namespace cabcopy;
    Mount mt{};Part child{};
    assert(mt.fit(a,child) && mt.r9350 && child.parent==mt.part[House]);
    child.pivot=mt.plane.t;
    static hauler::Mesh atlas{};assert(build(atlas));
    std::vector<uint8_t> encoded(size+addedBytes(a,atlas));
    appendPanel(a,atlas,child,encoded.data());
    Asset result{};assert(result.parse(encoded.data(),encoded.size()));
    assert(result.h.parts==a.h.parts+1 && result.h.ranges==a.h.ranges+hauler::slots);
    assert(!memcmp(result.parts,bytes+sizeof(Header),a.h.parts*sizeof(Part)));
    assert(!memcmp(result.ranges,a.ranges,a.h.ranges*sizeof(Range)));
    assert(!memcmp(result.vertices,a.vertices,a.h.vertices*sizeof(Vertex)));
    assert(!memcmp(result.indices,a.indices,a.h.indices*4));
    assert(!mt.fit(result,child));
    std::vector<LivePart> parts(result.h.parts);
    parts.back().name=cabcopy::tag;parts.back().len=strlen(cabcopy::tag);
    parts.back().parent=child.parent;parts.back().pivot=child.pivot;
    std::vector<uint8_t> ranges(44*result.h.ranges);
    std::vector<Item> items(result.h.ranges);
    Pose id{};id.x.x=id.y.y=id.z.z=1;
    for(unsigned i=0;i<result.h.ranges;i++){
        auto&r=result.ranges[i];assert(safeRange(result.h,r));
        for(unsigned k=0;k<r.count;++k)assert(result.indices[r.first+k]+r.base<result.h.vertices);
        memcpy(ranges.data()+44*i,&r.part,4);
        items[i].range=uint16_t(i);items[i].pose=id;
        items[i].pose.move(result.parts[r.part].pivot);
    }
    LiveMesh live{parts.data(),parts.data()+parts.size(),nullptr,ranges.data(),ranges.data()+ranges.size(),nullptr};
    unsigned base=0;assert(cabcopy::panel(live,base) && base==a.h.ranges);
    runtime(bytes,size,items,base);
    {
        std::vector<Item> visible;
        for(auto& item:items){
            if(result.ranges[item.range].part==unsigned(mt.part[House]) || item.range==base+2)continue;
            visible.push_back(item);
        }
        ItemList list{visible.data(),visible.data()+visible.size(),visible.data()+visible.size()};
        Rig rig{};Display sample{};sample.cab.machine=1;
        assert(present(live,&list,0,base,mt,&sample,rig));
        assert(rig.has(House) && fabs(rig.at(House).x)<.00001 && fabs(rig.at(House).y)<.00001);
        auto last=items.back();list={&last,&last+1,&last+1};
        assert(!present(live,&list,0,base,mt,&sample,rig));
        assert(last.range==base+cabcopy::Hidden);
    }
    Display d{};d.cab.machine=1;d.cab.slope={7.5f,5,3};d.depthValid=true;d.depth=-1.17f;
    d.cab.hundredths=528;d.marker.machine=1;d.marker.pose=id;
    for(int i=0;i<3;++i)d.readings.soil[i]=100;
    for(int i=0;i<6;++i)d.readings.hydraulic[i]=100;
    for(int mode=0;mode<3;mode++){
        auto copy=items;ItemList list{copy.data(),copy.data()+copy.size(),copy.data()+copy.size()};
        Rig rig{};d.second=mode==1;
        auto visible=present(live,&list,0,base,mt,mode==2?nullptr:&d,rig);
        assert(visible==(mode!=2));
        for(unsigned i=0;i<base;i++)assert(!memcmp(&copy[i],&items[i],sizeof(Item)));
        if(mode==2){for(unsigned i=base;i<copy.size();i++)assert(copy[i].range==base+cabcopy::Hidden);continue;}
        assert(rig.seen==31 && copy[base+1].range==base+(mode==1?Page2:Page1));
        auto center=copy[base].pose;
        center.move({252*pixel,384*pixel,0});auto anchor=rig.at(House,mt.plane.t);
        assert(fabs(center.position[0]-anchor.x)<.00001 && fabs(center.position[1]-anchor.y)<.00001 &&
               fabs(center.position[2]-anchor.z)<.00001);
        Page page{};page.draw(d,rig,mt);
        assert(!page.overflow && page.count<hauler::slots && page.commands[page.count-1].shape==cabcopy::Ring);
        printf("PASS. Cab page %d, %u of %u slots, %u original ranges intact.\n",mode+1,page.count,hauler::slots,base);
    }
}
void screen(const char* path){
    if(path){
        std::ifstream f(path,std::ios::binary);
        std::vector<uint8_t> v((std::istreambuf_iterator<char>(f)),{});
        Asset a{};assert(a.parse(v.data(),v.size()));testMesh(a,v.data(),v.size());return;
    }
    const char* names[]={"base","house","boom","stick","bucket","cab_screen","cab_screen_x","cab_screen_y"};
    Part parts[8]{};
    Range ranges[5]{};
    Vertex v[3]{};v[0].pos={1,0,3};v[1].pos={-1,0,3};v[2].pos={0,1,0};
    uint32_t idx[15]={0,1,2,0,1,2,0,1,2,0,1,2,0,1,2};
    for(int i=0;i<8;i++){
        strcpy(parts[i].name,names[i]);parts[i].parent=i>=5?1:i-1;
        parts[i].rotation.w=1;
        if(i<5)ranges[i]={unsigned(i),10,unsigned(3*i),3,0};
    }
    parts[3].pivot.z=10.4974f;parts[4].pivot={0,-.429f,.951f};
    parts[5].pivot={.92772f,3,2};parts[6].pivot={.77772f,3,2};parts[7].pivot={.92772f,3.23f,2};
    Header h{0x4d474944,2,8,5,3,15};
    uint8_t bytes[sizeof h+sizeof parts+sizeof ranges+sizeof v+sizeof idx]{};auto cur=bytes;
    append(cur,&h,sizeof h);append(cur,parts,sizeof parts);append(cur,ranges,sizeof ranges);append(cur,v,sizeof v);append(cur,idx,sizeof idx);
    Asset a{};assert(a.parse(bytes,sizeof bytes));testMesh(a,bytes,sizeof bytes);
    Part m{};cabcopy::Mount mt{};
    parts[7].pivot=parts[6].pivot;a.parts=parts;assert(!mt.fit(a,m));
}
}
int main(int argc,char** argv){
    mockFields(layout);bindings();simulation::gradeBindings();simulation::gradePlanTest(argc>2?argv[2]:nullptr);simulation::gradeResponse();data();screen(argc>1?argv[1]:nullptr);
}
