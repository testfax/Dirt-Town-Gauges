#pragma once
#include "soil_discovery.hpp"
#include <math.h>

namespace bucket::soil {
// Hold the original support height even when a pressure sample disappears.
// Keep the pile transition separate from the weight-bearing surfaces.
constexpr uint32_t stableTicks=15, maxCells=16384, maxRefs=65536;
constexpr uint32_t maxSides=16384, maxLimits=maxCells+maxSides;
constexpr float contactGap=.12f, allowance=.001f;
using Surface=const float*(*)(uintptr_t,uint32_t);
struct Pair {uint32_t id;float limit;};
struct Vec {uintptr_t first,end,capacity;};
static_assert(sizeof(Pair)==8 && sizeof(Vec)==24);
template<class T> inline T fetch(uintptr_t p){
    T result;
    memcpy(&result,(const void*)p,sizeof(T));
    return result;
}
inline bool pointer(uintptr_t p,size_t align){
    return p>=65536 && p<0x0000800000000000ULL && !(p&(align-1));
}
template<class T> struct View {
    uintptr_t first;
    uint32_t size;
    bool open(uintptr_t at,uint32_t max){
        Vec v=fetch<Vec>(at);
        first=v.first;size=0;
        if(!first)return v.end==0 && v.capacity==0;
        if(!pointer(first,alignof(T)) || v.end<first || v.capacity<v.end ||
           v.capacity>=0x0000800000000000ULL || (v.end-first)%sizeof(T) ||
           (v.capacity-first)%sizeof(T) || v.end-first>uint64_t(max)*sizeof(T))return false;
        size=uint32_t((v.end-first)/sizeof(T));return true;
    }
    uintptr_t at(uint32_t i) const {return first+sizeof(T)*i;}
    T get(uint32_t i) const {return fetch<T>(at(i));}
};
inline bool owner(int session,int player){return session==0 || (session==1 && player==0);}
inline bool height(float h){return h>-100000.f && h<100000.f;}
struct Point {double x,y,z,pad;};
struct Wheel {float basis[16];Point p;};
static_assert(sizeof(Wheel)==96 && offsetof(Wheel,p)==64);
inline double horizontal(Point p,Point q){
    double x=p.x-q.x,z=p.z-q.z;
    return x*x+z*z;
}
constexpr uint32_t maxSlots=4096;
// Size is optional. Recognize only the short, read-only description
// accessors belonging to the standard wheel path. Never invoke a vtable.
struct Size {
    double radius,halfWidth;
    static Size read(const Layout& l,uintptr_t machine){
        const auto& im=l.image;
        if(!l.wheelDefaults || !im.bytes)return {};
        auto vt=fetch<uintptr_t>(machine);
        if(vt<im.base || vt-im.base>=im.size)return {};
        auto at=uint32_t(vt-im.base);
        if(!im.rodata.contains(at,0xd8) || im.ptr(at+0xd0)!=l.wheelDefaults)return {};
        auto code=im.ptr(at+0x28);
        if(!im.text.contains(code,13))return {};
        auto field=im.u32(code+3);
        if(field<l.tread+4 || field>65536 || (field&7))return {};
        uintptr_t base=machine+field;
        if(im.at(im.text,code,"488b81........")){
            uint32_t adjust=0;
            if(im.at(im.text,code+7,"4805........c3"))adjust=im.u32(code+9);
            else if(im.at(im.text,code+7,"4883c0..c3") && im.u8(code+10)<128)adjust=im.u8(code+10);
            else if(im.at(im.text,code+7,"4883e880c3"))adjust=128;
            else if(im.u8(code+7)!=0xc3)return {};
            if(adjust>65536 || (adjust&3))return {};
            base=fetch<uintptr_t>(base);
            if(!pointer(base,4))return {};
            base+=adjust;
        }else if(!im.at(im.text,code,"488d81........c3"))return {};
        float r=fetch<float>(base),width=fetch<float>(base+4);
        if(!(r>=.08f && r<=1.6f && width>=.16f && width<=2.5f))return {};
        return {r,width*.5};
    }
};
// Project the two outside roller centres of EACH run separately. Roll and
// pitch can move one end longitudinally relative to the neighboring row.
// Only cell centres within the flat run are contacts. No blade/end buffer.
struct Run {
    Point a,b;
    double dx,dz,wx,wy,wz,det;
    bool setup(Point from,Point to,Size size,Point axle){
        a=from;b=to;
        dx=b.x-a.x;dz=b.z-a.z;
        double dy=b.y-a.y,len=sqrt(dx*dx+dz*dz);
        if(!(len>.45 && len<40.))return false;
        double n=axle.x*axle.x+axle.y*axle.y+axle.z*axle.z;
        if(!(n>.97 && n<1.03 && fabs(axle.y)<.85 && fabs(dx*axle.z-dz*axle.x)>.55*len))
            axle={-dz/len,0,dx/len,0};
        double nx=dy*axle.z-dz*axle.y,ny=dz*axle.x-dx*axle.z,nz=dx*axle.y-dy*axle.x;
        double k=(ny<0?-size.radius:size.radius)/sqrt(nx*nx+ny*ny+nz*nz);
        Point* ends[]={&a,&b};
        for(Point* p:ends){
            p->x-=k*nx;p->y-=k*ny;p->z-=k*nz;
        }
        double half=size.halfWidth?size.halfWidth:.30;
        wx=half*axle.x;wy=half*axle.y;wz=half*axle.z;
        det=dx*wz-dz*wx;
        return fabs(det)>.01;
    }
    bool contains(Point p,double& sole) const {
        double x=p.x-a.x,z=p.z-a.z;
        double t=(x*wz-z*wx)/det,v=(dx*z-dz*x)/det;
        if(t<0 || t>1 || fabs(v)>1)return false;
        sole=a.y+t*(b.y-a.y)+v*wy;
        return true;
    }
};
struct Tracks {
    static constexpr unsigned maxRollers=128,maxRuns=16;
    Run run[maxRuns];
    unsigned count;
    // Adjacent rollers form a row. Require at least three rollers per row
    // and more than one row, so ordinary wheels keep the pressure-only path.
    bool fit(const View<Wheel>& poses,Size size){
        count=0;
        if(poses.size<6 || poses.size>maxRollers)return false;
        Point p[maxRollers];bool used[maxRollers]{};
        for(unsigned i=0;i<poses.size;i++){
            p[i]=poses.get(i).p;
            if(!(fabs(p[i].x)<1.e7 && fabs(p[i].z)<1.e7 && fabs(p[i].y)<1.e5))return false;
        }
        for(unsigned i=0;i<poses.size;++i){
            if(used[i])continue;
            auto w=poses.get(i);
            Point axis{w.basis[0],w.basis[1],w.basis[2],0};
            double mag=axis.x*axis.x+axis.y*axis.y+axis.z*axis.z;
            bool known=mag>.97 && mag<1.03;
            unsigned row[maxRollers]={i},n=1;
            used[i]=true;
            for(unsigned k=0;k<n;++k){
                auto a=p[row[k]];
                for(unsigned j=0;j<poses.size;j++){
                    if(used[j])continue;
                    auto b=p[j];
                    double d=horizontal(a,b),dy=b.y-a.y;
                    if(d<.07*.07 || d>1.25*1.25 || fabs(dy)>.9)continue;
                    if(known && fabs((b.x-a.x)*axis.x+dy*axis.y+(b.z-a.z)*axis.z)>.18)continue;
                    row[n++]=j;used[j]=true;
                }
            }
            if(n<3 || count==maxRuns)return false;
            unsigned first=i,last=i;double longest=0;
            for(unsigned j=1;j<n;++j)for(unsigned k=0;k<j;++k){
                auto d=horizontal(p[row[j]],p[row[k]]);
                if(d>longest){first=row[k];last=row[j];longest=d;}
            }
            Run& r=run[count++];
            if(!r.setup(p[first],p[last],size,axis))return false;
            double length=sqrt(longest);
            for(unsigned k=0;k<n;++k){
                auto v=p[row[k]];
                if(fabs((v.z-p[first].z)*r.dx-(v.x-p[first].x)*r.dz)>.18*length)return false;
            }
            if(count>1){
                auto& u=run[0];
                if(fabs(r.dx*u.dz-r.dz*u.dx)>.20*length*sqrt(u.dx*u.dx+u.dz*u.dz))return false;
            }
        }
        return count>=2;
    }
};
struct Stop {
    uintptr_t key;
    uint32_t age,wheels;
    Point first,last,anchor;
    double travel2;
    bool seeded,leaving,rebuilt,tracked;
    Size size;
    uint32_t quiet;
    bool close(uintptr_t m,const View<Wheel>& poses,double dist) const {
        if(key!=m || wheels!=poses.size || !wheels)return false;
        auto inRange=[&](Point a,Point b){return horizontal(a,b)<=dist*dist && fabs(a.y-b.y)<=dist;};
        return inRange(first,poses.get(0).p) && inRange(last,poses.get(wheels-1).p);
    }
    bool matches(uintptr_t m,const View<Wheel>& poses) const {
        return key==m && wheels==poses.size && wheels &&
            close(m,poses,.18);
    }
    // Very small impulses can momentarily exceed the acquisition threshold
    // when a parked machine rocks. Check wheel displacement as well as speed.
    static bool still(uintptr_t m,const Layout& l,bool parked){
        float speed=fetch<float>(m+l.speed),tread=fetch<float>(m+l.tread);
        float maxSpeed=parked?.25f:.03f;
        return speed>=-maxSpeed && speed<=maxSpeed && tread>=-.01f && tread<=.01f;
    }
};
struct Site {
    uintptr_t world;
    uint32_t tick,w,h;
    View<uintptr_t> machines;
    View<float> limits;
    float step;
    int32_t ox,oz;
    bool open(uintptr_t worldAddress,const Layout& l){
        if(!pointer(worldAddress,8))return false;
        world=worldAddress;
        tick=fetch<uint32_t>(world+l.tick);
        w=fetch<uint32_t>(world+l.width);h=fetch<uint32_t>(world+l.height);
        step=fetch<float>(world+l.scale);ox=fetch<int32_t>(world+l.originX);oz=fetch<int32_t>(world+l.originZ);
        return w && h && w<=32768 && h<=32768 && step>=.10f && step<=2.f &&
            machines.open(world+l.machines,maxSlots) && limits.open(world+l.tools,w*h) &&
            limits.size==w*h && fetch<uint8_t>(world+l.dirty)<=1;
    }
    bool follows(const Site& last) const {
        return world==last.world && step==last.step && ox==last.ox && oz==last.oz && w==last.w && h==last.h && limits.first==last.limits.first &&
            tick>=last.tick && tick-last.tick<=1;
    }
};
// Entries live only for the duration of ONE original call. Restore in
// reverse order, including overlapping contacts, and respect tighter caps.
struct Overrides {
    struct Edit {float* dst;float before,after;};
    Edit items[maxLimits];
    // Borrow the verified, read-only pressure source only inside the merge.
    // Both the original wheel lists and the game's input allocation stay intact.
    Pair combined[maxRefs+maxLimits];
    Vec original;
    uintptr_t source;
    uint32_t count;
    void lower(uintptr_t address,float cap){
        float before=fetch<float>(address);
        if(before>cap && before<=3.4e38f && count<maxLimits){
            auto dst=(float*)address;
            items[count++]={dst,before,cap};
            *dst=cap;
        }
    }
    void undo(){
        if(source){
            uintptr_t dst=source;source=0;
            if(fetch<Vec>(dst).first==uintptr_t(combined))memcpy((void*)dst,&original,sizeof original);
        }
        while(count){
            Edit e=items[--count];
            if(*e.dst==e.after)*e.dst=e.before;
        }
    }
};
struct Cell {
    uintptr_t key; // compare only, never dereference between ticks
    uint32_t id,slot,age;
    float lowest,cap;
    bool held;
};
// Areas select incoming soil batches only. They contribute no pressure.
struct Area {
    uint32_t slot;
    Point a;
    double x,z,len2,radius2;
    bool inRange(Point p) const {
        double dx=p.x-a.x,dz=p.z-a.z;
        double t=(dx*x+dz*z)/len2;
        t=t<0?0:t>1?1:t;
        dx-=t*x;dz-=t*z;
        return dx*dx+dz*dz<=radius2;
    }
};
struct Frame {
    Area areas[maxSlots];
    uint32_t areaCount;
    bool blend,damping,settling;
    Site site;
    uint32_t count,held,rollers,exits,paired;
    Stop stops[maxSlots];
    Cell cells[maxCells];
    uint16_t table[maxCells*2];
    void begin(const Site& now){
        site=now;count=held=rollers=areaCount=exits=paired=0;
        memset(table,0,sizeof table);
    }
    Cell* find(uintptr_t key,uint32_t id,bool create=false){
        uint32_t i=(id*2654435761u) ^ uint32_t((key>>4)*2246822519u);
        i^=i>>16;
        for(unsigned n=0;n<64;n++,i++){
            auto& handle=table[i%(maxCells*2)];
            if(!handle){
                if(!create || count>=maxCells)return nullptr;
                auto& row=cells[count++];
                handle=uint16_t(count);
                row={key,id,0,0,1.e30f,0.f,false};
                return &row;
            }
            auto& row=cells[handle-1];
            if(row.key==key && row.id==id)return &row;
        }
        return nullptr;
    }
};
// Temporary soil conversion requests. These are separate from the simulation's
// live grains. Never write grain positions, their states, materials or IDs.
struct Request {
    uint32_t id,grain,material;
    float y;
    uint8_t flags[4];
};
static_assert(sizeof(Request)==20 && offsetof(Request,y)==12);
// Before the native sort, offer a backed conversion to a lower neighboring
// column if the proposed layer would make a steep face. Neither a renderer
// nor a synthetic soil source. The game still owns consumption and pressure.
struct Bank {
    struct Column {
        uint32_t id;
        float top,room,planned;
        bool valid,under;
    };
    static constexpr uint32_t budget=4096;
    Column columns[maxSides];
    uint16_t table[maxSides*2];
    struct Move {uint32_t index,id;};
    Move moves[budget];
    Site site;
    View<float> a,b;
    uint32_t count,checks,lookups;
    bool visited;
    void begin(const Site& s){site=s;visited=false;}
    void finish(){site.world=0;visited=false;}
    Column* column(uint32_t id,const Layout& l,Surface get,Frame& f,const bool* active){
        uint32_t h=id*2654435761u;
        h^=h>>16;
        for(unsigned probe=0;probe<64;++probe,++h){
            auto& ref=table[h%(maxSides*2)];
            if(ref){
                auto& c=columns[ref-1];
                if(c.id==id)return c.valid?&c:nullptr;
                continue;
            }
            if(count==maxSides)return nullptr;
            auto& c=columns[count++];
            ref=uint16_t(count);
            c={id,0,0,0,false,false};
            Point pos{(site.ox+.5+id%site.w)*site.step,0,(site.oz+.5+id/site.w)*site.step,0};
            bool local=false;
            for(unsigned i=0;i<f.areaCount;++i){
                if(++checks>262144)return nullptr;
                auto& area=f.areas[i];
                if(!active[area.slot] || !area.inRange(pos))continue;
                local=true;
                auto held=f.find(f.stops[area.slot].key,id);
                if(held && held->held){c.under=true;break;}
            }
            if(!local)return nullptr;
            auto p=get(site.world+l.ground,id);
            if(!p)return nullptr;
            c.top=p[0]+p[4]+p[5]+p[6]+p[7];
            float tool=site.limits.get(id),x=a.get(id),z=b.get(id);
            if(!height(c.top) || !(tool==tool && x==x && z==z))return nullptr;
            c.room=fminf(tool,fminf(x,z));
            c.planned=c.top;c.valid=true;
            return &c;
        }
        return nullptr;
    }
    // A local height test, never a pressure limit. Each proposed layer
    // must fit the existing slope on the low side, including a loaded
    // tread that cannot itself accept any more soil.
    template<class Action> void neighbors(uint32_t id,Action visit){
        int x=int(id%site.w),z=int(id/site.w);
        for(int dz=-1;dz<=1;dz++)for(int dx=-1;dx<=1;dx++){
            if(!(dx||dz) || uint32_t(x+dx)>=site.w || uint32_t(z+dz)>=site.h)continue;
            visit(uint32_t(z+dz)*site.w+uint32_t(x+dx),site.step*(dx && dz?1.41421356f:1.f));
        }
    }
    uint32_t settle(uintptr_t world,const Layout& l,const Settlement& path,Surface get,
                    Frame& f,const bool* active,bool spill){
        if(!world || world!=site.world || visited || !path.ready() ||
           !path.limitA || !path.limitB || !f.areaCount || site.step>.50f)return 0;
        visited=true;
        if(fetch<uint32_t>(world+l.tick)!=site.tick)return 0;
        View<Request> rows{};
        if(!rows.open(world+path.queue,maxRefs) || !rows.size ||
           !a.open(world+path.limitA,site.limits.size) || !b.open(world+path.limitB,site.limits.size) ||
           a.size!=site.limits.size || b.size!=site.limits.size)return 0;
        // Validate the complete list before committing any change. Do not
        // change grain IDs, material, height, flags, count or list ownership.
        for(uint32_t i=0;i<rows.size;++i){
            auto q=rows.get(i);
            if(q.id>=site.limits.size || !height(q.y))return 0;
        }
        memset(table,0,sizeof table);count=checks=lookups=0;
        const float layer=.00125f/(site.step*site.step);
        const float grade=f.damping?.55f:.70f;
        auto read=[&](uint32_t id){++lookups;return column(id,l,get,f,active);};
        auto fits=[&](Column& c){
            const float next=c.planned+layer;
            if(next>c.room+1.e-5f)return false;
            bool ok=true;
            neighbors(c.id,[&](uint32_t id,float run){
                if(!ok)return;
                auto other=read(id);
                if(other && next>other->planned+grade*run+1.e-5f)ok=false;
            });
            return ok;
        };
        uint32_t n=0;
        for(uint32_t i=0;i<rows.size && i<budget && count<maxSides && checks<262144 && lookups<150000;++i){
            auto q=rows.get(i);
            auto origin=read(q.id);
            if(!origin || q.y<origin->top-.12f || q.y>origin->top+2.5f)continue;
            const bool blocked=origin->planned+layer>origin->room+1.e-5f;
            if(blocked && (!spill || !origin->under))continue;
            if(fits(*origin)){origin->planned+=layer;continue;}
            // Search outwards through the closest open cells first. A
            // second row can accept soil when the row beside a track is
            // already at grade. Do not jump a blocked tool or a high bank.
            constexpr int reach=5,diameter=reach*2+1;
            Column* frontier[diameter*diameter]={origin};
            bool seen[diameter*diameter]{};
            seen[reach*diameter+reach]=true;
            unsigned start=0,end=1;
            Column* best=nullptr;
            const int x0=int(q.id%site.w),z0=int(q.id/site.w);
            for(int pass=0;pass<reach && start<end && !best;++pass){
                const unsigned last=end;
                float score=1.e30f;
                while(start<last){
                    auto cursor=frontier[start++];
                    neighbors(cursor->id,[&](uint32_t id,float run){
                        int dx=int(id%site.w)-x0,dz=int(id/site.w)-z0;
                        auto& used=seen[(dz+reach)*diameter+(dx+reach)];
                        if(used || (dx*dx+dz*dz)*site.step*site.step>1.5625f)return;
                        auto c=read(id);
                        if(!c || c->planned+layer>c->room+1.e-5f ||
                           c->planned+layer>q.y+allowance ||
                           c->planned>cursor->planned+grade*run+allowance)return;
                        used=true;frontier[end++]=c;
                        float cost=c->planned+site.step*grade*.10f*float(dx*dx+dz*dz);
                        if(cost<score && fits(*c)){score=cost;best=c;}
                    });
                }
            }
            if(best){
                moves[n++]={i,best->id};
                best->planned+=layer;
            }else if(!blocked)origin->planned+=layer;
        }
        for(uint32_t i=0;i<n;i++)
            memcpy((void*)rows.at(moves[i].index),&moves[i].id,sizeof(uint32_t));
        return n;
    }
};

struct Guard {
    Bank bank;
    Frame frames[2];
    unsigned current;
    Overrides changes;
    void reset(){bank.finish();frames[current].site.world=0;frames[current].held=0;}
    Frame& last(){return frames[current];}
    void release(uintptr_t world,const Layout& l){
        if(world && last().site.world==world && last().held)*(uint8_t*)(world+l.dirty)=1;
        reset();
    }
    static bool sample(Surface get,uintptr_t ground,uint32_t id,float& top){
        auto p=get(ground,id);
        if(!p)return false;
        top=p[0]+p[4]+p[5]+p[6]+p[7];
        return height(top);
    }
    static Point cellCenter(const Site& s,uint32_t id){
        return {(s.ox+.5+id%s.w)*s.step,0,(s.oz+.5+id/s.w)*s.step,0};
    }
    bool track(Frame& f,uint32_t slot,const View<Wheel>& poses,const Layout& l,Surface get,
               Frame* previous,uint32_t& kept){
        if(poses.size<6 || poses.size>Tracks::maxRollers)return true;
        auto& stop=f.stops[slot];
        if(!previous)stop.size=Size::read(l,stop.key);
        Tracks shape{};
        if(!shape.fit(poses,stop.size))return true;
        stop.seeded=stop.tracked=true;
        if(!previous || !stop.leaving){
            stop.anchor=stop.first;
            stop.travel2=0;
            for(unsigned i=0;i<shape.count;++i){
                double length2=horizontal(shape.run[i].a,shape.run[i].b);
                if(length2>stop.travel2)stop.travel2=length2;
            }
        }
        const auto& s=f.site;
        for(unsigned k=0;k<shape.count;k++){
            auto& r=shape.run[k];
            if(f.blend && f.areaCount<maxSlots){
                double reach=sqrt(r.wx*r.wx+r.wz*r.wz)+2.;
                f.areas[f.areaCount++]={slot,r.a,r.dx,r.dz,r.dx*r.dx+r.dz*r.dz,reach*reach};
            }
            double x=(r.a.x+r.dx*.5)/s.step-s.ox,z=(r.a.z+r.dz*.5)/s.step-s.oz;
            int rx=int((fabs(r.dx)*.5+fabs(r.wx))/s.step)+1;
            int rz=int((fabs(r.dz)*.5+fabs(r.wz))/s.step)+1;
            if(!(x>=-rx && x<s.w+rx && z>=-rz && z<s.h+rz))continue;
            for(int j=int(z)-rz;j<=int(z)+rz;++j)for(int i=int(x)-rx;i<=int(x)+rx;++i){
                if(uint32_t(i)>=s.w || uint32_t(j)>=s.h)continue;
                uint32_t id=uint32_t(j)*s.w+uint32_t(i);
                double sole;
                if(!r.contains(cellCenter(s,id),sole))continue;
                auto c=f.find(stop.key,id,true);
                if(!c)return false;
                if(c->held)continue;
                auto old=previous?previous->find(stop.key,id):nullptr;
                if(old && old->held && old->slot==slot){
                    c->cap=old->cap;
                    ++kept;
                }else{
                    float top;
                    if(!sample(get,s.world+l.ground,id,top))continue;
                    // A suspended roller must not preserve a hollow in the
                    // terrain. Leave room for solid soil up to its underside.
                    if(stop.size.radius){
                        if(sole-top>1.5 || top-sole>.45)continue;
                        if(sole-top>contactGap)top=float(sole)-allowance;
                    }else if(sole-top>1.5 || top-sole>.15)continue;
                    c->cap=top+allowance;
                }
                c->held=true;c->slot=slot;c->age=stableTicks;++f.held;
            }
        }
        f.rollers+=poses.size;++f.paired;
        if(stop.leaving)++f.exits;
        return true;
    }
    bool combine(const Frame& f,const Layout& l){
        const uintptr_t src=f.site.world+l.pressure;
        View<Pair> inputs{};
        if(!inputs.open(src,maxRefs))return false;
        Pair* out=changes.combined;
        if(inputs.size)memcpy(out,(const void*)inputs.first,inputs.size*sizeof(Pair));
        uint32_t n=inputs.size;
        for(uint32_t i=0;i<f.count;i++){
            const auto& c=f.cells[i];
            if(c.held)out[n++]={c.id,c.cap};
        }
        Vec temp{uintptr_t(out),uintptr_t(out+n),uintptr_t(out+n)};
        changes.original=fetch<Vec>(src);
        changes.source=src;
        memcpy((void*)src,&temp,sizeof temp);
        return true;
    }
    bool prepare(uintptr_t world,const Layout& l,Surface surface,bool blend=false,bool damp=false,bool settle=false){
        Site now{};
        if(!now.open(world,l))return false;
        Frame& prev=last();
        damp=damp && blend;
        settle=settle && blend;
        bool continuous=now.follows(prev.site) && blend==prev.blend &&
            damp==prev.damping && settle==prev.settling;
        Frame& next=frames[1-current];
        next.begin(now);next.blend=blend;next.damping=damp;next.settling=settle;
        uint32_t n=0,kept=0;
        for(uint32_t slot=0;slot<now.machines.size;slot++){
            auto& stop=next.stops[slot];stop={};
            uintptr_t m=now.machines.get(slot);
            if(!m)continue;
            if(!pointer(m,8))return false;
            View<Vec> wheels{};
            if(!wheels.open(m+l.contacts,512))return false;
            if(!wheels.size)continue;
            View<Wheel> poses{};
            if(!poses.open(m+l.poses,512) || poses.size!=wheels.size)continue;
            const Stop* old=continuous && slot<prev.site.machines.size?&prev.stops[slot]:nullptr;
            bool same=old && old->matches(m,poses);
            bool still=Stop::still(m,l,same && old->age==stableTicks);
            if(old && old->tracked && old->close(m,poses,.70) &&
               (old->leaving || !still || !old->close(m,poses,allowance))){
                stop=*old;
                stop.first=poses.get(0).p;stop.last=poses.get(poses.size-1).p;
                stop.rebuilt=true;stop.seeded=stop.tracked=false;
                stop.quiet=Stop::still(m,l,false) && old->close(m,poses,.005)
                    ?old->quiet+(now.tick-prev.site.tick):0;
                stop.leaving=stop.quiet<stableTicks;
                if(stop.leaving && horizontal(stop.anchor,stop.first)>stop.travel2){
                    stop={};
                    continue;
                }
                if(!track(next,slot,poses,l,surface,&prev,kept))return false;
                if(!stop.tracked)stop={};
                continue;
            }
            if(!still)continue;
            if(same){
                stop=*old;stop.rebuilt=false;
                if(stop.age<stableTicks)stop.age+=now.tick-prev.site.tick;
            }else{
                stop.key=m;stop.wheels=wheels.size;
                stop.first=poses.get(0).p;stop.last=poses.get(poses.size-1).p;
            }
            // Anchored tracks use the original profile for this stop. Native
            // pressure and tool limits are still applied by the game.
            if(stop.seeded)continue;
            for(uint32_t j=0;j<wheels.size;j++){
                View<Pair> samples{};
                if(!samples.open(wheels.at(j),maxRefs-n))return false;
                n+=samples.size;
                for(uint32_t i=0;i<samples.size;i++){
                    Pair p=samples.get(i);
                    if(p.id>=now.limits.size || !height(p.limit))continue;
                    auto cell=next.find(m,p.id,true);
                    if(!cell)return false;
                    if(p.limit<cell->lowest)cell->lowest=p.limit;
                    cell->slot=slot;
                }
            }
            if(stop.age==stableTicks && !track(next,slot,poses,l,surface,nullptr,kept))return false;
        }
        // Carry the original limit across missing contacts. Never use a
        // later surface height as the baseline while the same stop lasts.
        if(continuous)for(uint32_t i=0;i<prev.areaCount && next.areaCount<maxSlots;i++){
            const auto& a=prev.areas[i];
            if(a.slot>=now.machines.size)continue;
            const auto& stop=next.stops[a.slot];
            if(!stop.rebuilt && stop.tracked && stop.key==prev.stops[a.slot].key)
                next.areas[next.areaCount++]=a;
        }
        if(continuous)for(uint32_t i=0;i<prev.count;i++){
            const auto& c=prev.cells[i];
            if(!c.held || c.slot>=now.machines.size)continue;
            auto& stop=next.stops[c.slot];
            if(stop.rebuilt || stop.key!=c.key || stop.age<stableTicks)continue;
            auto dest=next.find(c.key,c.id,true);
            if(!dest)return false;
            if(c.held){if(!dest->held)next.held++;kept++;}
            *dest=c;
        }
        for(uint32_t i=0;i<next.count;i++){
            Cell& c=next.cells[i];
            if(c.held)continue;
            auto& stop=next.stops[c.slot];
            if(stop.age<stableTicks || stop.seeded)continue;
            auto old=continuous?prev.find(c.key,c.id):nullptr;
            if(old && old->slot==c.slot && !old->held && old->age){
                c.age=old->age-(now.tick-prev.site.tick);
                if(c.age)continue;
            }
            c.age=stableTicks;
            float top;
            if(!sample(surface,world+l.ground,c.id,top) || c.lowest-top>contactGap || c.lowest-top<-.12f)continue;
            c.cap=top+allowance;c.held=true;c.age=stableTicks;next.held++;
        }
        if(kept!=next.held || (prev.site.world==world && prev.held!=kept))
            *(uint8_t*)(world+l.dirty)=1;
        if(next.held && fetch<uint8_t>(world+l.dirty) && !combine(next,l))return false;
        current=1-current;
        return true;
    }
    void deposit(uintptr_t world,const Layout& l,bool grainPass=false){
        bank.finish();
        auto& prev=last();
        if(!prev.held || world!=prev.site.world)return;
        Site now{};
        if(!now.open(world,l) || !now.follows(prev.site))return;
        if(grainPass && prev.areaCount && prev.settling)bank.begin(now);
        // Validate against the live machine list. Never follow a pointer
        // saved on a prior tick, even if a machine has just been sold.
        for(uint32_t slot=0;slot<prev.site.machines.size;slot++){
            valid[slot]=false;
            auto& stop=prev.stops[slot];
            if(slot>=now.machines.size || !stop.key || stop.age<stableTicks)continue;
            auto m=now.machines.get(slot);
            View<Wheel> poses{};
            valid[slot]=m==stop.key && pointer(m,8) && poses.open(m+l.poses,512) &&
                (stop.tracked?stop.close(m,poses,allowance):(Stop::still(m,l,true) && stop.matches(m,poses)));
        }
        for(uint32_t i=0;i<prev.count;i++){
            const auto& c=prev.cells[i];
            if(!valid[c.slot] || !c.held)continue;
            changes.lower(now.limits.at(c.id),c.cap);
        }
    }
    bool valid[maxSlots];
};
}
