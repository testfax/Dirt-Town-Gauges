#pragma once
#include "hauler.hpp"
namespace bucket::hauler {
constexpr char tag[]="dtg_hauler_1";
enum Station { Speed,Roll,Body,Journey,Balance,Stations };
enum Shape { Zero=Stations,Dash=Zero+10,Plus,Needle,FrontLine,RearLine,Bed,Hoist,Slide,
             Level,Caution,Danger,Joint,Excess,Truck,Automatic,Hidden,Shapes };
constexpr unsigned slots=82;
static_assert(Shapes<=slots);
struct Mount {
    Frame plane[Stations]{};
    float unit=0;
    float roofDrop[2]{};
    float dialDepth=0;
    int needle[2]{};
};
inline Vec normal(Vec v){return v*(1/sqrtf(v.dot(v)));}
// One unit is 1/250 of the distance between the needle spindles. Keep a
// common basis for each complete assembly, including its dynamic readouts.
// Keep the roof readouts at their previous apparent size as the shorter
// brackets bring both housings forward of the visor edge.
constexpr float overheadScale=.765f,bodyScale=.73f;
constexpr float dialRake=22*rad;
constexpr float baseDepth=48,maximumDepth=64;
constexpr float dialRise=.61f,dialInset=.16f,dialLift=5;
inline float mountScale(unsigned station){
    if(station==Body)return bodyScale;
    return station==Journey || station==Balance?overheadScale:1.f;
}
// Fit against the stationary dial face and raised trim when loading the
// mesh. Coordinates are cab right, up and forward from the spindle midpoint.
// Only the dial discs are candidates. Neither glass nor the steering wheel
// is used to infer the dashboard surface.
inline float dialClearance(Vec point,float current){
    float x=fabsf(point.x),h=point.y,z=point.z;
    if(x<25 || x>220 || h < -80 || h>135 || z < -90 || z>45)return current;
    float cs=cosf(dialRake),sn=sinf(dialRake);
    float gap=8;
    float needed=(sn*(h-dialLift)-cs*z+gap)/(cs+sn*dialRise);
    if(!(needed>current))return current;
    float dx=x-125+needed*dialInset;
    float dy=(h-dialLift-dialRise*needed)*cs+(z+needed)*sn;
    if(dx*dx+dy*dy>90*90)return current;
    return fminf(needed,maximumDepth);
}
inline void arrangeMounts(Mount& mt,Vec x,Vec up,Vec forward,float depth){
    float u=mt.unit;
    auto screen=[&](Station id,Vec at,float yaw,float pitch){
        Vec right=x*cosf(yaw)+forward*sinf(yaw),into=forward*cosf(yaw)-x*sinf(yaw);
        float sc=mountScale(id);
        mt.plane[id]={right*sc,(up*(-cosf(pitch))-into*sinf(pitch))*sc,
                      (into*cosf(pitch)-up*sinf(pitch))*sc,at*u};
    };
    // Advance along the driver's sight lines to preserve the dial centres.
    // The clearance measured on the higher rim applies to both sides.
    mt.dialDepth=depth;
    for(unsigned side=0;side<2;side++){
        float sign=side?1.f:-1.f;
        screen(side?Roll:Speed,x*(sign*(125-dialInset*depth))+
               up*(dialLift+dialRise*depth)-forward*depth,0,dialRake);
        // The old visor-intersecting layout sat behind the roof hardware.
        // Keep the face in front of that hardware at the new height.
        mt.roofDrop[side]=118;
        screen(side?Balance:Journey,x*(sign*310)+up*587-forward*140,-sign*12*rad,-12*rad);
    }
    // Turn the entire enclosure and all its digits as one rigid unit to
    // follow the slope of the dashboard shelf. Applied once at cab load.
    screen(Body,x*(-401)+up*187-forward*104,22*rad,15*rad);
    auto& body=mt.plane[Body];
    Vec right=body.x,down=body.y;
    constexpr float angle=-1.7f*rad;
    body.x=right*cosf(angle)+down*sinf(angle);
    body.y=down*cosf(angle)-right*sinf(angle);
}
inline bool fitCab(const Asset& a,Mount& mt,Part& child){
    if(a.h.ranges+slots>=65535 || a.find(tag)>=0 || a.find("cab_wheel")<0 ||
       (a.find("cab_lever_hoist")<0 && a.find("cab_lever_hoist_knob")<0))return false;
    mt.needle[0]=a.find("cab_needle_rev");mt.needle[1]=a.find("cab_needle_speed");
    if(mt.needle[0]<0 || mt.needle[1]<0)return false;
    int parent=a.parts[mt.needle[0]].parent;
    for(int i=0;parent>=0 && i<32;++i){
        if(unsigned(parent)>=a.h.parts)return false;
        Frame test;
        if(relative(a,mt.needle[1],parent,test))break;
        parent=a.parts[parent].parent;
    }
    Frame first,second;
    if(!relative(a,mt.needle[0],parent,first) || !relative(a,mt.needle[1],parent,second))return false;
    Vec across=second.t-first.t,mid=(first.t+second.t)*.5f;
    float spacing=sqrtf(across.dot(across));
    if(!(spacing>.075f && spacing<.65f) || !mid.valid())return false;
    Vec x=across*(1/spacing);
    Vec up=fabsf(x.x)>.85f?Vec{0,1,0}:Vec{0,0,1};
    if(fabsf(up.dot(x))>.15f)return false;
    Vec forward=normal(up.cross(x));
    Frame seat,wheel;
    if(relative(a,a.find("cab_seat"),parent,seat) && relative(a,a.find("cab_wheel"),parent,wheel) &&
       (wheel.t-seat.t).dot(forward)<-.10f){
        x=x*(-1);forward=forward*(-1);
    }
    up=x.cross(forward);
    mt.unit=spacing/250;
    float depth=baseDepth;
    for(unsigned i=0;i<a.h.ranges;i++){
        Range r=a.ranges[i];
        if(!safeRange(a.h,r))return false;
        if(depth>=maximumDepth || r.material==5 || a.h.version==1)continue;
        const char* name=a.parts[r.part].name;
        if(int(r.part)!=parent && strncmp(name,"cab",3) && strncmp(name,"dash",4))continue;
        if(!strncmp(name,"cab_wheel",9) || !strncmp(name,"cab_needle",10))continue;
        Frame frame;
        if(!relative(a,int(r.part),parent,frame))continue;
        float inv=1/mt.unit;
        for(unsigned k=0;k<r.count && depth<maximumDepth;k++){
            Vec p;if(!vertexAt(a,r,frame,k,p))return false;
            Vec delta=(p-mid)*inv;
            depth=dialClearance({delta.dot(x),delta.dot(up),delta.dot(forward)},depth);
        }
    }
    arrangeMounts(mt,x,up,forward,depth);
    child={};memcpy(child.name,tag,sizeof tag);
    child.parent=parent;child.pivot=mid;child.rotation.w=1;
    return true;
}
inline bool panel(const LiveMesh& mesh,unsigned& start){return suffix(mesh,start,tag,slots);}
// Only collapse triangles of the two original moving pointers, in the
// game's private expanded buffer. Keep their part IDs and animations intact.
inline void removeNeedles(const Asset& a,const Mount& mt,uint8_t* data){
    Header h=read<Header>(uintptr_t(data));
    auto ix=(uint32_t*)(data+sizeof(Header)+h.parts*sizeof(Part)+h.ranges*sizeof(Range)+h.vertices*sizeof(Vertex));
    for(unsigned i=0;i<a.h.ranges;i++){
        Range r=a.ranges[i];
        if(int(r.part)!=mt.needle[0] && int(r.part)!=mt.needle[1])continue;
        for(unsigned j=r.first;j<r.first+r.count;j+=3)ix[j+1]=ix[j+2]=ix[j];
    }
}
using excavator::white;
using excavator::label;
using excavator::ice;
using excavator::amber;
using excavator::border;
using excavator::red;
constexpr Color black=rgb(0x080f17),ink=rgb(0x101d29),slate=rgb(0x203443),
                blue=rgb(0x38769b),steel=rgb(0x8598ab),mint=rgb(0x76e7bf);
inline Point sweep(float angle,float radius){
    return {sinf(angle*rad)*radius,-cosf(angle*rad)*radius};
}
constexpr float dialAngle(float km){return -135+km*2.7f;}
struct Mesh : Lettering<Mesh> {
    static constexpr unsigned maxV=24000,maxI=50000;
    Vertex v[maxV];uint32_t idx[maxI];Range ranges[slots];
    unsigned nv,ni,nr;
    bool failed;
    float z,u;
    void start(unsigned k){
        if(k!=nr || k>=slots){failed=true;return;}
        ranges[nr++]={0,10,ni,0,0};z=0;
    }
    unsigned vert(Vec p,Vec n,Color c){
        if(nv>=maxV){failed=true;return 0;}
        v[nv]={p*u,n,c};return nv++;
    }
    void tri(unsigned a,unsigned b,unsigned c){
        if(failed || ni+3>maxI || !nr){failed=true;return;}
        idx[ni++]=a;idx[ni++]=b;idx[ni++]=c;ranges[nr-1].count+=3;
    }
    void poly(const Point* p,int n,Color c){
        unsigned k=nv;
        float area=0;
        for(int i=0;i<n;i++){
            Point a=p[i],b=p[(i+1)%n];area+=a.x*b.y-a.y*b.x;
            vert({a.x,a.y,-z},{0,0,-1},c);
        }
        for(int i=2;i<n;i++){
            if(area>0)tri(k,k+i,k+i-1);else tri(k,k+i-1,k+i);
        }
    }
    void line(Point a,Point b,float w,Color c){
        Point q=unit(b-a),r={-q.y*w*.5f,q.x*w*.5f};
        Point p[]={a-r,b-r,b+r,a+r};poly(p,4,c);
    }
    void box(float x,float y,float w,float h,Color c,float cut=0){
        float a=x-w*.5f,b=y-h*.5f,r=a+w,d=b+h;
        if(cut==0){Point p[]={{a,b},{r,b},{r,d},{a,d}};poly(p,4,c);}
        else{
            Point p[]={{a+cut,b},{r-cut,b},{r,b+cut},{r,d-cut},{r-cut,d},{a+cut,d},{a,d-cut},{a,b+cut}};
            poly(p,8,c);
        }
    }
    void disc(float x,float y,float r,Color c,unsigned sides=16){
        unsigned k=nv;
        for(unsigned i=0;i<sides;i++){
            auto p=sweep(360.f*i/sides,r);
            vert({p.x+x,p.y+y,-z},{0,0,-1},c);
        }
        for(unsigned j=2;j<sides;j++)tri(k,k+j,k+j-1);
    }
    void text(const char* s,float x,float y,float h,Color c,float advance=.92f){
        float spacing=advance*h;
        x-=(int(strlen(s))-1)*spacing*.5f;
        for(;*s;s++,x+=spacing)letter(*s,x,y,h,.163f*h,c);
    }
    void degree(float x,float y,float r=2.7f){
        disc(x,y,r,ice,12);z+=.4f;disc(x,y,r*.5f,black,12);
    }
    void solid(float x,float y,float w,float h,float front,float back,Color c){
        Vec corners[4]={{x-w/2,y-h/2,front},{x+w/2,y-h/2,front},{x+w/2,y+h/2,front},{x-w/2,y+h/2,front}};
        for(int i=0;i<4;i++){
            Vec a=corners[i],b=corners[(i+1)%4],d=b-a;
            Vec n=normal({d.y,-d.x,0});
            unsigned k=nv;vert(a,n,c);vert(b,n,c);vert({b.x,b.y,back},n,c);vert({a.x,a.y,back},n,c);
            tri(k,k+1,k+2);tri(k,k+2,k+3);
        }
        unsigned k=nv;
        for(auto p:corners)vert({p.x,p.y,back},{0,0,1},c);
        tri(k,k+1,k+2);tri(k,k+2,k+3);
        z=-front;box(x,y,w,h,c);
    }
    void monitor(float w,float h,const char* name,float drop=0){
        if(drop>0){
            // Short return bracket reaches back to the original roof pad.
            float offset=nr==Journey+1?-22.f:22.f;
            solid(offset,-drop*.5f,27,drop,13,34,black);
            solid(offset,-drop+10,27,19,13,112,black);
            solid(offset,-drop+9,59,17,94,125,border);
        }else{
            // A low, wide shoe meets the dash directly under the bezel.
            // The rear flange extends into the shelf, below the visible lip.
            solid(0,146,162,18,3,34,black);
            solid(0,155,174,13,7,48,border);
        }
        solid(0,0,w-5,h-5,0,24,ink);
        z=.6f;box(0,0,w,h,border,7);
        z=1.2f;box(0,0,w-3,h-3,black,6);
        z=1.8f;box(0,0,w-13,h-13,slate,3);
        z=2.4f;box(0,0,w-16,h-16,ink,2);
        z=3;box(0,18-h*.5f,w-16,20,slate);
        z=3.7f;text(name,0,18-h*.5f,10.3f,white);
        disc(15-w*.5f,18-h*.5f,2.2f,mint,10);
        box(0,28-h*.5f,w-16,1.4f,ice);
        for(int j=0;j<4;j++)disc((w*.5f-4.5f)*(j%2?1:-1),(h*.5f-4.5f)*(j/2?1:-1),1.35f,steel,8);
    }
    void bezel(){
        // Recessed return around the new face hides the old bezel edge
        // from oblique head-tracked views without another draw item.
        unsigned first=nv;
        for(unsigned i=0;i<=48;i++){
            Point p=sweep(360.f*i/48,1);
            Vec n={p.x,p.y,0};
            vert({86*p.x,86*p.y,0},n,border);
            vert({84*p.x,84*p.y,72},n,black);
            if(i){
                unsigned k=first+(i-1)*2;
                tri(k,k+2,k+3);tri(k,k+3,k+1);
            }
        }
        disc(0,0,86,black,96);z=.65f;disc(0,0,83.4f,border,96);
        z=1.2f;disc(0,0,81.5f,black,96);
    }
    void speed(){
        start(Speed);bezel();z=2;
        for(int i=0;i<=40;i++){
            float a=dialAngle(i*2.f);
            line(sweep(a,i%5?72:65),sweep(a,78),i%5?1.35f:3.2f,i>34?amber:white);
            if(i%5==0){
                auto t=sweep(a,i==8?59.f:54.f);
                char s[]={char('0'+i/5),'0',0};
                text(i?s:s+1,t.x,t.y,9.7f,white);
            }
        }
        z=6;box(0,27,64,36,slate,6);z=6.7f;box(0,27,61,33,ink,5);
        z=4.3f;text("km/h",0,54,10,ice);
    }
    void stability(){
        start(Roll);bezel();z=2;
        text("CHASSIS ROLL",0,-53,9,ice);
        for(int i=0;i<2;i++){
            float y=-25+31.f*i;
            box(i?8.f:0.f,y,i?117.f:133.f,28,ink,4);
            z+=.6f;text(i?"REAR":"FRONT",i?-34.f:-39.f,y,9.5f,label);
            line({-16,y},{-12,y},1.6f,white);line({5,y},{9,y},1.6f,white);
            disc(43,y+4.7f,1.12f,white,10);
            degree(60,y-6);
        }
    }
    void truck();
    void production(float drop);
    void distribution(float drop);
    void symbols();
    bool build(const Mount& mt){
        nv=ni=nr=0;failed=false;u=mt.unit;
        speed();stability();truck();production(mt.roofDrop[0]);distribution(mt.roofDrop[1]);symbols();
        return !failed && nr==slots;
    }
};
// Fixed decimal points are printed on the glass. A slot never changes role
// as a value crosses ten, changes sign or becomes unavailable.
constexpr float step(float h){return .91f*h;}
constexpr float dotX(float right,float h,int decimals){
    return right-(decimals-.5f)*step(h)-.18f*h;
}
inline void Mesh::truck(){
    start(Body);monitor(188,284,"DUMP BODY");
    // Side elevation. The bed is a separate mesh rotating at the tail pin.
    z=3.2f;box(0,-2,170,1.5f,border);
    const char* names[]={"BED ANGLE","PAYLOAD","VOLUME","REMAINING","DUMP RATE"};
    const char* units[]={"","t","m","m","t/s"};
    z=4;
    for(int i=0;i<5;i++){
        float y=11+27.f*i;
        if(i)box(0,y-13.5f,156,1,border);
        text(names[i],-41,y,9.2f,label,.88f);
        text(units[i],i==4?70.f:69.f,y,i==4?9.3f:10.6f,ice);
        if(i==2 || i==3)text("3",77,y-4,6.8f,ice);
        if(!i)degree(67,y-5.5f);
        disc(dotX(46,15,1),y+6.4f,1.45f,white,10);
    }
}
inline void Mesh::production(float drop){
    start(Journey);monitor(186,140,"HAUL LOG",drop);
    const char* names[]={"TRIP","HAULED","OUTPUT"};
    const char* units[]={"km","t","t/h"};
    for(int i=0;i<3;i++){
        float y=-24+34.f*i;
        if(i)box(0,y-17,154,1,border);
        text(names[i],-53,y,9.1f,label,.88f);
        text(units[i],67,y,10,ice);
        if(i<2)disc(dotX(44,13,i?1:2),y+5.5f,1.4f,white,10);
    }
}
inline void Mesh::distribution(float drop){
    start(Balance);monitor(198,152,"LOAD SPLIT",drop);
    for(int i=0;i<2;i++){
        float y=-34+38.f*i;
        text(i?"F":"L",-75,y,11,ice);
        text("R",75,y,11,ice);
        text(i?"AXLE":"SIDE",0,y,8.5f,label);
        text("%",-26,y,8,ice);text("%",62,y,8,ice);
        box(0,y+13,156,4,border,1);box(0,y+13,2,9,white);
    }
    box(0,30,170,1,border);degree(76,45,2.5f);
}
inline void Mesh::symbols(){
    for(unsigned i=0;i<10;i++){
        start(Zero+i);letter(char('0'+i),0,0,16,2.72f,white);
    }
    start(Dash);box(0,0,9,2.6f,label);
    start(Plus);box(0,0,9,2.4f,ice);box(0,0,2.4f,9,ice);
    start(Needle);
    Point pointer[]={{-3.5f,1},{-1.4f,-75},{1.4f,-75},{3.5f,1}};
    poly(pointer,4,amber);z=.6f;disc(0,0,8.5f,border,24);z=1.2f;disc(0,0,5,black,20);
    z=1.8f;disc(0,0,2.1f,amber,12);
    for(int i=0;i<2;i++){
        start(i?RearLine:FrontLine);Color c=i?amber:ice;
        box(0,0,15,2.7f,c);box(0,-3,3,6,c);
    }
    start(Bed);
    Point p[]={{-79,-26},{12,-26},{1,0},{-70,0}};
    poly(p,4,amber);z=.7f;
    Point inner[]={{-75,-22},{6,-22},{-1,-4},{-68,-4}};
    poly(inner,4,rgb(0xcc781b));
    z=1.4f;
    for(int i=0;i<4;i++){
        float x=-64+18.f*i;line({x,-23},{x+4,-3},3.5f,amber);
    }
    box(-34,-26,96,3,amber);disc(0,0,3.7f,white,12);
    start(Hoist);box(25,0,50,3.5f,steel);
    z=.5f;box(12,0,24,6,amber);
    start(Slide);box(0,0,11,8,ice,2);
    start(Level);box(0,0,88,21,slate,4);z=.7f;text("STABLE",0,0,10,mint);
    start(Caution);box(0,0,88,21,amber,4);z=.7f;text("CAUTION",0,0,10,black);
    start(Danger);box(0,0,88,21,red,4);z=.7f;text("ROLLOVER",0,0,10,black);
    start(Joint);text("ARTICULATION",0,0,9.6f,label);
    start(Excess);box(0,0,117,22,red,3);z=.7f;text("ARTIC LIMIT",0,0,10,black);
    // Give the raised lip its own space under the illuminated strip.
    // Use one cached chassis with the same transform as its moving parts.
    start(Truck);z=3.2f;
    box(0,-19,156,2,border);
    box(4,-43,132,10,steel,2);box(-55,-52,48,21,amber,3);
    z=4;box(-48,-67,30,30,amber,3);box(-49,-82,36,4,amber,1);
    box(-26,-68,3,26,steel);box(-26,-82,5,3,black);
    box(-76,-46,11,8,steel,2);box(-65,-62,22,4,amber);
    box(26,-47,84,5,amber);box(-12,-42,10,11,border,1);
    z=4.7f;box(-49,-70,22,17,blue,1.5f);box(-69,-56,10,5,black);
    box(-74,-51,6,3,white);box(-39,-54,5,2,black);box(68,-42,5,4,red);
    z=5.4f;box(-51,-70,2,17,black);box(-44,-75,6,2,ice);
    for(int i=0;i<3;i++){
        float x=i==0?-53.f:i==1?14.f:49.f;
        z=5.8f;disc(x,-35,16,black,24);
        z=6.35f;disc(x,-35,12.8f,border,20);
        z=6.9f;disc(x,-35,8.5f,amber);z=7.45f;disc(x,-35,4.5f,ink);
    }
    start(Automatic);
    constexpr Color green=rgb(0x48fa87),deep=rgb(0x103629);
    box(0,0,166,19,deep,3);
    z=.5f;box(-34.5f,0,97,19,green,3);
    z=1.1f;text("AUTO DUMP ON",-34.5f,0,9.35f,black,.835f);
    text("t/s",69,0,9.3f,green,.86f);
    disc(dotX(49,12,1),5,1.26f,white,10);
    // Unused slots remain tiny hidden triangles, including on remote trucks.
    while(nr<slots && !failed){
        start(nr);Point q[]={{0,0},{.01f,0},{0,.01f}};poly(q,3,black);
    }
}
struct Sprite {
    Vec offset;
    float cosine,sine,stretch;
    uint8_t station,shape;
};
struct View {
    uintptr_t machine=0;
    unsigned used=Stations;
    Sprite sprites[slots-Stations]{};
    void put(Station s,unsigned symbol,float x,float y,float depth,float angle=0,float scale=1){
        if(used>=slots){++used;return;}
        auto& g=sprites[used++-Stations];
        g={{x,y,-depth},scale,0,1,uint8_t(s),uint8_t(symbol)};
        if(angle!=0){g.sine=sinf(angle*rad)*scale;g.cosine=cosf(angle*rad)*scale;}
    }
    void number(Station s,float x,float y,float h,float val,int digits,int decimals,bool sign=false){
        unsigned power=decimals==2?100:decimals==1?10:1;
        unsigned cap=1;
        for(int j=0;j<digits;j++)cap*=10;
        float v=fabsf(val)*power;
        bool ok=(sign || val>=0) && v<float(cap)-.5f;
        unsigned n=ok?unsigned(v+.5f):0;
        bool neg=val<0 && n;
        for(int j=0;j<digits;j++){
            unsigned symbol=!ok?unsigned(j<=decimals+1?Dash:Hidden):
                (j<=decimals || n?unsigned(Zero)+n%10:unsigned(Hidden));
            put(s,symbol,x,y,8,0,h/16);
            n/=10;x-=step(h);
            if(decimals && j+1==decimals)x-=.36f*h;
        }
        if(sign)put(s,ok?(neg?Dash:Plus):Hidden,x,y,8,0,h/16);
    }
};
inline View display(uintptr_t machine,const Readout& v){
    View f{};f.machine=machine;
    bool valid=machine!=0;
    f.put(Speed,valid?Needle:Hidden,0,0,4.8f,dialAngle(clamp(v.speed,0,80)));
    f.number(Speed,valid && v.speed>=99.5f?18:valid && v.speed>=9.5f?9.55f:0,27,valid && v.speed>=99.5f?19.78f:21,valid?v.speed:-1,3,0);
    for(int i=0;i<2;i++){
        float y=-25+31.f*i,r=i?v.rear:v.front;
        f.put(Roll,valid?(i?RearLine:FrontLine):Hidden,-3.5f,y,6,r);
        f.number(Roll,51,y,10.8f,valid?r:100,3,1,true);
    }
    f.put(Roll,valid?(v.alert==excavator::Alert::Red?Danger:v.alert==excavator::Alert::Amber?Caution:Level):Hidden,14,37,7);
    const bool automatic=valid && v.targetRate>0;
    // Scale the side view as a unit. Its lower edge stays above the
    // readings, and the maximum bed elevation clears the green banner.
    const float size=automatic?.69f:.86f,base=automatic?7.f:9.5f;
    const float pinX=3*size,pinY=base-43*size;
    f.put(Body,Bed,61*size,base-49*size,5.7f,clamp(v.tip,-2,78),size);
    auto bed=f.sprites[f.used-1-Stations];
    float dx=bed.offset.x-57*bed.cosine-pinX,dy=bed.offset.y-57*bed.sine-pinY;
    float length=sqrtf(dx*dx+dy*dy);
    f.put(Body,Hoist,pinX,pinY,5.1f);
    auto& ram=f.sprites[f.used-1-Stations];
    ram.cosine=dx/length;ram.sine=dy/length;ram.stretch=length/50;
    f.put(Body,Truck,0,base,0,0,size);
    f.put(Body,automatic?Automatic:Hidden,0,-102,5);
    f.number(Body,49,-102,12,v.targetRate,3,1);
    if(!automatic)for(unsigned i=1;i<=3;i++)f.sprites[f.used-Stations-i].shape=Hidden;
    float values[]={valid?fmaxf(0,v.tip):-1,v.kg*.001f,v.volume,v.free,valid?v.rate:-1};
    for(int i=0;i<5;i++)f.number(Body,46,11+27.f*i,15,values[i],4,1);
    f.number(Journey,44,-24,13,valid?v.km:-1,6,2);
    f.number(Journey,44,10,13,valid?v.tonnes:-1,6,1);
    f.number(Journey,44,44,13,valid?v.hourly:-1,6,0);
    for(int i=0;i<2;i++){
        float n=i?v.frontAxle:v.left,y=-34+38.f*i;
        if(n>=0)n=clamp(floorf(n+.5f),0,100);
        f.number(Balance,-37,y,12,n,3,0);
        f.number(Balance,51,y,12,n>=0?100-n:-1,3,0);
        f.put(Balance,n>=0?Slide:Hidden,(50-n)*1.46f,y+13,6);
    }
    f.put(Balance,v.turning?Excess:Joint,-23,50,6);
    f.number(Balance,66,50,14,valid?fabsf(v.steer):-1,2,0);
    return f;
}
inline bool present(unsigned start,ItemList* list,size_t prior,const Mount& mt,const View& f,bool show=true){
    if(!list || !list->first || list->end>list->limit || f.used!=slots || !mt.unit)return false;
    size_t total=(uintptr_t(list->end)-uintptr_t(list->first))/sizeof(Item);
    if(total>10000000 || prior>total || total-prior<slots)return false;
    size_t i=total-slots;
    for(unsigned trial=0;trial<1024;trial++){
        auto group=list->first+i;
        if(group->range==start){
            unsigned k=1;
            while(k<slots && group[k].range==start+k)++k;
            if(k==slots){
                if(!show){
                    for(unsigned j=0;j<slots;j++)group[j].range=uint16_t(start+Hidden);
                    return true;
                }
                Pose ref=group->pose;
                for(unsigned j=0;j<Stations;j++){
                    auto& p=group[j].pose;
                    auto a=mt.plane[j];
                    p.move(a.t);
                    p.x=ref.dir(a.x);p.y=ref.dir(a.y);p.z=ref.dir(a.z);
                }
                for(unsigned j=Stations;j<slots;j++){
                    const auto& sprite=f.sprites[j-Stations];
                    group[j].range=uint16_t(start+sprite.shape);
                    // Keep blank digits on their own anchors between frames.
                    // The engine interpolates the previous pose by slot.
                    auto& p=group[j].pose;
                    const auto& panel=group[sprite.station].pose;
                    Vec d=panel.dir(sprite.offset*mt.unit);
                    p.position[0]=panel.position[0]+d.x;
                    p.position[1]=panel.position[1]+d.y;
                    p.position[2]=panel.position[2]+d.z;
                    p.x=(panel.x*sprite.cosine+panel.y*sprite.sine)*sprite.stretch;
                    p.y=panel.y*sprite.cosine-panel.x*sprite.sine;
                    p.z=panel.z;
                }
                return true;
            }
        }
        if(i==prior)break;
        --i;
    }
    return false;
}
}
