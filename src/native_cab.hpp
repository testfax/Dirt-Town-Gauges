#pragma once
// Adapter for the installed game's excavator texture pass. The stock
// machine, grade system and global machine lookup are never replaced.
namespace oem {
using namespace cabcopy;
void* oldGate=nullptr;
void* oldPlan=nullptr;
void* oldCall[10]{};
volatile LONG announced=0,registered=0;
using Plan=bool(*)(const Buffer*,void*,void*,void*);
constexpr char gradePlan[]=
    "\n[[grade_hold]]\nname = \"dtg_grade\"\nbody = \"hull\"\n"
    "edge = { body = \"bucket\", across = [1.0, 0.0, 0.0], width = 2.9296 }\n"
    "engine = \"engine\"\ntilt_lock = true\nstep = 0.02\noffset_max = 3.0\n";
inline bool matches(const Buffer& text){
    if(!text.data || !text.size || text.size>1024*1024)return false;
    auto contains=[&](const char* literal){
        size_t n=strlen(literal);
        for(size_t i=0;i+n<=text.size;i++)
            if(text.data[i]==*literal && !memcmp(text.data+i,literal,n))return true;
        return false;
    };
    return contains("name = \"Liebherr R 9350\"") && contains("file = \"liebherr_r9350.mesh\"") &&
        contains("step = \"liebherr_r9350.luau\"") && contains("name = \"boom_ram\"") &&
        contains("name = \"hull\"") && contains("name = \"bucket\"") &&
        contains("name = \"engine\"") && !contains("grade_hold");
}
bool plan(const Buffer* text,void* path,void* result,void* error){
    auto parse=(Plan)oldPlan;
    if(!text || !matches(*text))return parse(text,path,result,error);
    size_t n=text->size+sizeof(gradePlan)-1;
    auto buf=(uint8_t*)gameAlloc(n+1);
    if(!buf)return parse(text,path,result,error);
    memcpy(buf,text->data,text->size);memcpy(buf+text->size,gradePlan,sizeof gradePlan);
    Buffer staged{buf,n,n,0};
    bool ok=false;
    __try {ok=parse(&staged,path,result,error);}
    __finally {gameFree(buf);}
    if(ok){
        scripted::gradeLoaded=true;
        ml->Log(MOD,"R 9350 grade hold accepted. Hull, bucket edge, grade group and offset.");
        return true;
    }
    ml->Log(MOD,"R 9350 grade hold rejected. Retrying original machine description.");
    return parse(text,path,result,error);
}
// The game's stock diagram has a fixed pixels-per-metre scale. Compress
// relative distances only inside that drawing. Queries still sample the
// real locations and the numerical readouts stay in real metres.
constexpr float ratio=.52f;
struct alignas(32) Panel {
    alignas(32) uint8_t body[0x19a0]{};
    alignas(32) uint8_t spec[0xa80]{};
    Point edge[sizeof(shell)/sizeof(*shell)+1]{};
    Pose joint[3]{};
    Position origin{};
    Grade grade{};
    bool active=false;
    template<class T> void put(size_t offset,T data){
        memcpy(body+offset,&data,sizeof data);
    }
    uintptr_t id()const{return uintptr_t(body);}
    float world(float value,double base)const{return float(base+(value-base)/ratio);}
    float height(float value)const{return float(origin.y+(value-origin.y)*ratio);}
    void prepare(const scripted::Capture& c,const Display& d){
        const auto& r=c.rig;
        origin=r.at(Base);
        const auto& base=r.pose[Base];const auto& house=r.pose[House];
        put(0x1060,uintptr_t(spec));put(0x1160,base);put(0x11c0,house);
        put(0x1284,acosf(clamp(base.z.dot(house.z),-1,1)));
        auto tip=r.at(ToolPart,c.mt.tip);
        put(0x1960,origin.x+(tip.x-origin.x)*ratio);
        put(0x1968,origin.y+(tip.y-origin.y)*ratio);
        put(0x1970,origin.z+(tip.z-origin.z)*ratio);
        for(int j=0;j<3;++j){
            joint[j]=r.pose[BoomPart+j];
            for(int k=0;k<3;++k){
                double o=base.position[k];
                joint[j].position[k]=o+(joint[j].position[k]-o)*ratio;
            }
        }
        constexpr unsigned n=sizeof(shell)/sizeof(*shell);
        for(unsigned i=0;i<n;i++)edge[i]={shell[i].x*ratio,shell[i].y*ratio};
        edge[n]={c.mt.tip.z*ratio,c.mt.tip.y*ratio};
        auto begin=edge,end=edge+n+1;
        memcpy(spec+0xa48,&begin,sizeof begin);memcpy(spec+0xa50,&end,sizeof end);
        grade=d.grade;
        // The verified area reader has a direct stored-pick path. Never
        // dispatch a machine method on the screen-only record.
        put(0x5bc,uint8_t(1));put(0x5c4,uint8_t(0));
        put(0x5c8,grade.area);put(0x5dc,grade.area<0?-2:grade.group);put(0x5d8,grade.offset*ratio);
        active=true;
    }
};
static_assert(sizeof(Pose)==96 && sizeof(Point)==8);
// One cab texture is composed synchronously by the UI thread. No pointer
// to the live machine is retained or passed to a stock excavator reader.
Panel panelData{};
bool snapshot(uintptr_t m,scripted::Capture& c,Display& d){
    if(!m || !scripted::nativeEnabled)return false;
    AcquireSRWLockShared(&scripted::gate);
    c=scripted::captured;d=scripted::view;
    ReleaseSRWLockShared(&scripted::gate);
    return c.m==m && d.cab.machine==m && c.mt.r9350 &&
        c.rig.seen==(1u<<Parts)-1 && GetTickCount64()-c.time<=200;
}
uintptr_t registerCab(uintptr_t site,uintptr_t m){
    auto result=((digger::FindMachine)oldGate)(site,m);
    if(result)return result;
    scripted::Capture c{};Display d{};
    if(!snapshot(m,c,d))return 0;
    if(!registered && !InterlockedExchange(&registered,1))
        ml->Log(MOD,"R 9350 native cab markers selected.");
    return m; // boolean check, used only at the marker lookup call
}
uintptr_t identify(uintptr_t site,uintptr_t m){
    panelData.active=false;
    auto result=digger::identify(site,m);
    if(result)return result;
    scripted::Capture c{};Display d{};
    if(!snapshot(m,c,d))return 0;
    panelData.prepare(c,d);
    digger::cab=d.cab;digger::cab.largeHeader=digger::enlarged;
    digger::pageCab=d.second?d.readings:Readings{};
    if(d.second)digger::pageCab.machine=m;
    snprintf(digger::adaptedDepth,sizeof digger::adaptedDepth,"%+.2f",
             c.rig.at(ToolPart,c.mt.tip).y-panelData.origin.y);
    if(!announced && !InterlockedExchange(&announced,1))
        ml->Log(MOD,"R 9350 native excavator paperdoll and grade screen submitted.");
    return panelData.id();
}
using Joint=Pose*(*)(Pose*,uintptr_t);
template<int I> Pose* pose(Pose* out,uintptr_t m){
    if(m!=panelData.id())return ((Joint)oldCall[I])(out,m);
    *out=panelData.joint[I];return out;
}
template<int I> float terrain(uintptr_t site,float x,float z){
    auto fn=(digger::Height)oldCall[I];auto& f=panelData;
    if(!f.active)return fn(site,x,z);
    return f.height(fn(site,f.world(x,f.origin.x),f.world(z,f.origin.z)));
}
template<int I> bool level(uintptr_t site,uintptr_t m,int area,float x,float z,float* height){
    auto fn=(scripted::HeightAt)oldCall[I];auto& f=panelData;
    if(m!=f.id())return fn(site,m,area,x,z,height);
    if(f.grade.flat){*height=f.height(f.grade.datum);return true;}
    if(!fn(site,m,area,f.world(x,f.origin.x),f.world(z,f.origin.z),height))return false;
    *height=f.height(*height);return true;
}
using Difference=void(*)(void*,uint64_t,float,float,int);
void difference(void* draw,uint64_t center,float value,float tolerance,int valid){
    ((Difference)oldCall[9])(draw,center,panelData.active?value/ratio:value,tolerance,valid);
}
bool enable(){
    const auto& n=layout.native;
    if(!n.gate)return false;
    auto hook=[&](int i,auto fn){return install(n.site[i],n.dest[i],fn,&oldCall[i]);};
    // Register the cab last. An incomplete installation forwards every
    // stock call unchanged and never publishes a partial screen.
    return hook(0,pose<0>) && hook(1,pose<1>) && hook(2,pose<2>) &&
        hook(3,terrain<3>) && hook(4,terrain<4>) && hook(5,terrain<5>) &&
        hook(6,level<6>) && hook(7,level<7>) && hook(8,level<8>) &&
        hook(9,difference) && install(n.gate,layout.excavator.lookup,registerCab,&oldGate);
}
}
