#pragma once
#include "vehicle.hpp"

namespace bucket::controls {
// Native registration is enabled only on the validated registry and binding ABI.
// These are logical roles. The current build supplies the input contexts,
// section scopes and machine bits independently of these role IDs.
constexpr uint8_t loaderContext=3,excavatorContext=5,haulerContext=2;
inline uint8_t inputContext(uint8_t role){
    return role==haulerContext?layout.keys.hauler:
           role==excavatorContext?layout.keys.excavator:layout.keys.loader;
}
struct SwitchSpec {
    const char *id,*title,*hint,*key,*fallback;
    uint16_t scancode;
    uint8_t context=loaderContext;
};
inline constexpr char autoDumpId[]="hauler.auto_dump";
inline constexpr char fasterId[]="hauler.dump_rate_up";
inline constexpr char slowerId[]="hauler.dump_rate_down";
inline constexpr SwitchSpec autoDumpSpec{
    autoDumpId,"Auto Dump",
    "Lift past 10 degrees and release. Moving the bed control beyond 10% either way during automatic motion turns it off.",
    "Left Alt + J","auto dump",13,haulerContext};
inline constexpr SwitchSpec fasterSpec{
    fasterId,"Dump Rate Up","Increase the Auto Dump target by 0.5 tonnes per second.",
    "Left Alt + PageUp","dump rate up",75,haulerContext};
inline constexpr SwitchSpec slowerSpec{
    slowerId,"Dump Rate Down","Decrease the Auto Dump target by 0.5 tonnes per second.",
    "Left Alt + PageDown","dump rate down",78,haulerContext};
inline constexpr char depthId[]="excavator.depth_perception";
inline constexpr SwitchSpec depthSpec{
    depthId,"Depth Perception",
    "Toggle the ground ring below the active attachment. It hides while digging and returns when lifted.",
    "Left Alt + P","depth perception",19,excavatorContext};
inline constexpr char previousPageId[]="excavator.screen_page_previous";
inline constexpr char nextPageId[]="excavator.screen_page_next";
inline constexpr SwitchSpec previousPageSpec{
    previousPageId,"Screen Page Previous","Show the previous page on the excavator screen.",
    "Left Alt + PageUp","screen page previous",75,excavatorContext};
inline constexpr SwitchSpec nextPageSpec{
    nextPageId,"Screen Page Next","Show the next page on the excavator screen.",
    "Left Alt + PageDown","screen page next",78,excavatorContext};
inline bool pageId(const char* id){return id==previousPageId || id==nextPageId;}
inline constexpr char resetId[]="excavator.reset_tilt_turn";
inline constexpr char lockId[]="excavator.lock_tilt_turn";
inline constexpr SwitchSpec resetSpec{
    resetId,"Reset Tilt & Turn",
    "Return both axes to zero, even when locked. Turn Grade Hold off first.",
    "Left Alt + R","reset tilt turn",21,excavatorContext};
inline constexpr SwitchSpec lockSpec{
    lockId,"Lock Tilt & Turn",
    "Hold both axes. Press again to release. Grade Hold temporarily takes control of both in Auto.",
    "Left Alt + T","lock tilt turn",23,excavatorContext};
inline bool rotatorId(const char* id){return id==resetId || id==lockId;}
inline constexpr char levelId[]="loader.bucket_auto_level";
inline constexpr char holdId[]="loader.bucket_angle_hold";
inline constexpr SwitchSpec levelSpec{
    levelId,"Bucket Auto Level",
    "Return to 0 degrees when you release curl or dump. Up to 10% stick input counts as centered. Turns off Angle Hold.",
    "Left Alt + L","auto level",15};
inline constexpr SwitchSpec holdSpec{
    holdId,"Angle Hold",
    "Save the orange line. Dump past -50 degrees and release to return automatically. Press again to turn off.",
    "Left Alt + K","angle hold",14};

template<typename T> struct Vector { T* first; T* end; T* cap; };
struct Control {
    const char *id;
    uint8_t kind,scope,reserved[6];
    const char *title,*hint,*section;
    uint8_t action,dispatch,axis,global,flags[4];
    const char *data[3];
    uint16_t machines;
    uint8_t options[6];
    const char *positive,*negative;
    int32_t owner;
    uint8_t custom[4];
};
// F1 checks vehicle scope first, then asks which controls it should
// format by registry index. Use the exact ID storage we registered, so
// another mod's similarly named entry cannot be picked up by this test.
inline bool f1Row(const Control& row){
    return (((row.id==levelId || row.id==holdId) && row.scope==layout.keys.loaderScope) ||
            ((row.id==depthId || pageId(row.id)) && row.scope==layout.keys.excavatorScope &&
             row.machines==layout.keys.excavatorMask) ||
            (rotatorId(row.id) && row.scope==layout.keys.excavatorScope &&
             row.machines && row.machines==layout.excavator.rot.mask) ||
            ((row.id==autoDumpId || row.id==fasterId || row.id==slowerId) &&
             row.scope==layout.keys.haulerScope && row.machines==layout.keys.mask)) &&
           row.kind==0 && row.owner==-1;
}
struct Text {const char* str;size_t size;char local[16];};
// Default-key strings are read by the game after its built-in rows.
// The registry stores non-owning pointers. Keep all backing storage alive.
struct Definition { uint8_t unused[0x88]; Vector<Text> keys,pad,stick; uint8_t tail[8]; };
struct Registry {Vector<Control> rows;uint8_t unused[0x68];Vector<Definition*> definitions;};
static_assert(sizeof(Control)==104 && offsetof(Control,machines)==0x48 && offsetof(Control,positive)==0x50 && offsetof(Control,owner)==0x60);
static_assert(sizeof(Definition)==0xd8 && offsetof(Definition,keys)==0x88 && sizeof(Text)==32);
static_assert(offsetof(Registry,definitions)==0x80);
using Alloc=void*(*)(size_t);
using Free=void(*)(void*);
template<class T> inline bool check(const Vector<T>& v,size_t n){
    return v.first && (uintptr_t)v.end==(uintptr_t)v.first+n*sizeof(T) &&
           (uintptr_t)v.cap>=(uintptr_t)v.end && ((uintptr_t)v.cap-(uintptr_t)v.first)%sizeof(T)==0;
}
template<class T> inline T* reserve(const Vector<T>& v,size_t n,Alloc alloc){
    return v.end==v.cap?(T*)alloc((n+1)*sizeof(T)):v.first;
}
template<class T> inline T* append(Vector<T>& v,T* first,size_t n,T item){
    T* old=nullptr;
    if(first!=v.first){
        old=v.first;
        memcpy(first,old,n*sizeof(T));
        v.first=first;v.cap=first+n+1;
    }
    first[n]=item;
    v.end=first+n+1;
    return old;
}
struct View {size_t size;const char* str;};
struct Source {
    uint8_t type,pad;
    uint16_t code;
    uint8_t direction,device,modifier,pad1;
    int16_t modifierCode;
    uint8_t padding[6];uint64_t deviceId;
};
struct Slot {Source primary,alternate,negative,negativeAlt;};
struct DeviceSet {Slot device[3];};
struct Bindings {Vector<DeviceSet> current,defaults;Vector<Vector<uint8_t>> overrides;};
static_assert(sizeof(DeviceSet)==0x120 && offsetof(Bindings,overrides)==0x30);

// Match the initialized game sources exactly, including the empty slots.
// SDL scancodes for K, L, P and left Alt are 14, 15, 19 and 226.
inline DeviceSet factoryBinding(const SwitchSpec& spec=levelSpec){
    DeviceSet value{};
    for(auto &s:value.device){
        Source empty{};
        empty.modifierCode=-1;empty.direction=1;
        s={empty,empty,empty,empty};
    }
    if(!spec.scancode)return value;
    auto& primary=value.device[0].primary;
    primary.type=1;primary.code=spec.scancode;primary.modifier=1;primary.modifierCode=226;
    return value;
}
inline int locate(const Vector<Control>& rows,size_t n,const char* id){
    int found=-1;
    for(size_t i=0;i<n;++i){
        auto text=rows.first[i].id;
        if(!text || strcmp(text,id))continue;
        if(found>=0)return -2; // ambiguous ID
        found=int(i);
    }
    return found;
}
inline int axis(const Registry* reg,bool bed){
    if(!reg)return -1;
    const auto& r=reg->rows;
    const auto n=((uintptr_t)r.end-(uintptr_t)r.first)/sizeof(Control);
    if(!n || n>=8192 || !check(r,n))return -1;
    int i=locate(r,n,bed?"machines.lift":"loader.curl");
    if(i<0)return -1;
    const auto& a=r.first[i];
    const auto& k=layout.keys;
    return a.kind==2 && a.scope==(bed?k.haulerScope:k.loaderScope) &&
        a.axis==(bed?k.armAxis:k.curlAxis) && (!bed || a.machines==k.armMask)?i:-1;
}
// Publish all parallel arrays together. Existing rows are looked up by ID
// and definition identity, including overrides deliberately cleared in the UI.
inline int registerRow(Registry* reg,Alloc alloc,Free release,Bindings* loaded,
                       const Control& row,Definition* definition,const DeviceSet& binding){
    if(!reg || !row.id || !definition)return -1;
    auto& rows=reg->rows;
    auto& defs=reg->definitions;
    size_t n=(uintptr_t(rows.end)-uintptr_t(rows.first))/sizeof(Control);
    if(!n || n>=8192 || !check(rows,n) || !check(defs,n))return -1;
    const auto existing=locate(rows,n,row.id);
    if(existing!=-1)return existing>=0 && defs.first[existing]==definition?existing:-1;
    if(loaded && (!check(loaded->current,n) || !check(loaded->defaults,n) ||
                  !check(loaded->overrides,n)))return -1;
    auto* rowBuffer=reserve(rows,n,alloc);
    auto* defBuffer=reserve(defs,n,alloc);
    auto* active=loaded?reserve(loaded->current,n,alloc):nullptr;
    auto* defaults=loaded?reserve(loaded->defaults,n,alloc):nullptr;
    auto* overrides=loaded?reserve(loaded->overrides,n,alloc):nullptr;
    if(!rowBuffer || !defBuffer || (loaded && (!active || !defaults || !overrides))){
        if(rowBuffer && rowBuffer!=rows.first)release(rowBuffer);
        if(defBuffer && defBuffer!=defs.first)release(defBuffer);
        if(active && active!=loaded->current.first)release(active);
        if(defaults && defaults!=loaded->defaults.first)release(defaults);
        if(overrides && overrides!=loaded->overrides.first)release(overrides);
        return -1;
    }
    if(loaded){
        auto* beforeActive=append(loaded->current,active,n,binding);
        auto* beforeDefaults=append(loaded->defaults,defaults,n,binding);
        // This moves only the vector headers. Device overrides remain owned
        // by the new array and keep their original allocated payloads.
        auto* beforeOverrides=append(loaded->overrides,overrides,n,{});
        if(beforeActive)release(beforeActive);
        if(beforeDefaults)release(beforeDefaults);
        if(beforeOverrides)release(beforeOverrides);
    }
    auto* oldDefs=append(defs,defBuffer,n,definition);
    auto* oldRows=append(rows,rowBuffer,n,row);
    if(oldDefs)release(oldDefs);
    if(oldRows)release(oldRows);
    return int(n);
}
struct Switch {
    const SwitchSpec* spec=&levelSpec;
    Text key{};
    bool matches(const View& value) const {
        return value.size && value.str==key.str && value.size==key.size;
    }
    Definition definition{};
    // A late load can encounter a complete stock binding table. Grow all
    // three parallel arrays before publishing the row. Reserve everything
    // first so an allocation failure leaves every old table untouched.
    int add(Registry* reg,Alloc alloc,Free release,Bindings* loaded=nullptr){
        if(!reg)return -1;
        auto &rows=reg->rows;
        auto &defs=reg->definitions;
        const size_t n=((uintptr_t)rows.end-(uintptr_t)rows.first)/sizeof(Control);
        if(!n || n>=8192 || !check(rows,n) || !check(defs,n))return -1;
        const bool haul=spec->context==haulerContext,excavator=spec->context==excavatorContext;
        const auto& k=layout.keys;
        const int i=locate(rows,n,haul?"machines.lift":excavator?"excavator.horn":"loader.lift");
        const int j=excavator?i:locate(rows,n,haul?"machines.tailgate_lock":"machines.implement_lock");
        if(i<0 || j<0 || !inputContext(spec->context))return -1;
        const auto& anchor=rows.first[i];
        const auto& section=rows.first[j];
        auto scope=haul?k.haulerScope:excavator?k.excavatorScope:k.loaderScope;
        if(anchor.scope!=scope || !section.section || section.kind ||
           strcmp(section.section,"SWITCHES"))return -1;
        if(haul && (anchor.kind!=2 || anchor.axis!=k.armAxis || anchor.machines!=k.armMask ||
           section.scope!=scope || section.machines!=k.gateMask || !k.mask))return -1;
        if(excavator && !k.excavatorMask && !rotatorId(spec->id))return -1;
        if(rotatorId(spec->id) && !layout.excavator.rot.mask)return -1;
        key.str=spec->key;key.size=strlen(key.str);
        definition.keys={&key,&key+1,&key+1};
        // A custom button has kind 0. Leave the stock action/axis dispatch
        // flags clear. The mod reads only this row by index.
        Control row{};
        row.id=spec->id;row.scope=scope;
        row.machines=haul?k.mask:rotatorId(spec->id)?layout.excavator.rot.mask:
            excavator?k.excavatorMask:0;
        row.title=spec->title;row.hint=spec->hint;
        row.section=section.section;row.owner=-1;
        return registerRow(reg,alloc,release,loaded,row,&definition,factoryBinding(*spec));
    }
};

using Lookup=const Slot*(*)(const Bindings*,int,uint8_t,uint16_t);
using Keys=void(*)(uint32_t*,const Bindings*,uint8_t,const void*);
using Pad=uint32_t(*)(const Bindings*,uint8_t,const void*);
using Resolve=float(*)(const Source*,const void*,int,int,const uint32_t*,int);
// Share the modifier masks between both switches and the bucket axis.
// No extra keyboard, controller or joystick polling outside the game.
struct PollState {
    uintptr_t game;
    const Bindings* bindings;
    uint8_t context;
    const void* input;
    uint32_t mask[17]{};
    bool prepared[3]{};
    bool valid(unsigned index,uint8_t required=loaderContext)const{
        return context==inputContext(required) && inRange(index);
    }
    bool inRange(unsigned index)const{
        if(!context || !bindings || !input)return false;
        const auto& current=bindings->current;
        const auto n=(uintptr_t)current.end-(uintptr_t)current.first;
        return current.first && !(n%sizeof(DeviceSet)) && index<n/sizeof(DeviceSet) &&
               check(bindings->overrides,n/sizeof(DeviceSet));
    }
    const Slot* slot(unsigned index,uint8_t device)const{
        return ((Lookup)(game+layout.getSlot))(bindings,int(index),device,uint16_t(0x100|context));
    }
    float value(const Source& source,uint8_t device,bool travel=false){
        if(!source.type)return 0.f;
        if(!prepared[device]){
            if(device==0 && read<uintptr_t>(uintptr_t(input)))
                ((Keys)(game+layout.keyMask))(mask+1,bindings,context,input);
            if(device==1){
                auto pad=read<uintptr_t>(uintptr_t(input)+0x18);
                if(pad)mask[0]=((Pad)(game+layout.padMask))(bindings,context,(const void*)pad);
            }
            prepared[device]=true;
        }
        return ((Resolve)(game+layout.readSource))(&source,input,travel?1:0,0,mask,travel?1:0);
    }
    bool held(int index,uint8_t required=loaderContext){
        if(index<0 || !valid(unsigned(index),required))return false;
        for(uint8_t device=0;device<3;device++){
            auto* s=slot(unsigned(index),device);
            if(s && (value(s->primary,device)>=.5f || value(s->alternate,device)>=.5f))return true;
        }
        return false;
    }
    BucketInput bucketInput(){return axisInput(layout.curlRow,loaderContext);}
    BucketInput bedInput(){return axisInput(layout.bedRow,haulerContext);} // verified machines.lift
    BucketInput axisInput(unsigned row,uint8_t required){
        if(row==UINT32_MAX || !valid(row,required))return BucketInput::Unknown;
        for(uint8_t device=0;device<3;device++){
            auto* s=slot(row,device);
            if(!s)continue;
            // Test directions separately. Opposing inputs can sum to zero
            // without the player having let go of either control.
            const Source* sources[]={&s->primary,&s->alternate,&s->negative,&s->negativeAlt};
            for(auto* source:sources){
                float v=value(*source,device);
                if(!isfinite(v))return BucketInput::Unknown;
                if(fabsf(v)>(device==0 && required==loaderContext?0.f:neutralLimit))return BucketInput::Moving;
            }
        }
        return BucketInput::Neutral;
    }
};
}
