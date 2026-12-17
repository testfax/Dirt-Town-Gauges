#pragma once
#include "excavator.hpp"

namespace bucket::excavator {
constexpr unsigned pageInterval=100;
enum SoilReading {LeftTrack,RightTrack,BucketFloor};
enum HydraulicReading {Slew,Boom,Stick,Bucket,Thumb,Pump};
struct Readings {
    uintptr_t machine=0;
    int soil[3]={-1,-1,-1};
    int hydraulic[6]={-1,-1,-1,-1,-1,-1};
};
// Only the flat underside contributes to this reading.
struct FloorReadout {
    int shown=-1;
    int samples[5]{};
    unsigned count=0,cursor=0,lastTick=0;
    uint64_t due=0;
    int update(int raw,unsigned tick,uint64_t now,bool planing=false){
        // Reject a lift immediately, even on a repeated callback or
        // while waiting for the next numeric update.
        if(raw<0 || raw>100){*this={};return -1;}
        if(count && tick==lastTick)return shown;
        if(count && tick-lastTick>12u)*this={}; // interrupted sampling
        lastTick=tick;
        samples[cursor]=raw;
        cursor=(cursor+1)%5;
        if(count<5)++count;
        // Brief returns to the floor between side contacts can otherwise
        // produce a one- or two-frame flash on the wide planing bucket.
        if(count<(planing?5u:3u) || now<due)return shown;

        // A one-cell outlier can skew the mean when the heel rolls off
        // a patch of soil. Take the median of the latest 3 to 5 samples.
        int sorted[5];
        for(unsigned i=0;i<count;++i){
            unsigned j=i;
            while(j && sorted[j-1]>samples[i]){
                sorted[j]=sorted[j-1];
                --j;
            }
            sorted[j]=samples[i];
        }
        shown=(sorted[(count-1)/2]+sorted[count/2]+1)/2;
        due=now+pageInterval;
        return shown;
    }
};
inline int percent(float value){
    if(!(value>=0 && value<=1.0001f))return -1;
    // Keep 79.9% below the 80% warning boundary.
    const int level=int(value*100.f+.00001f);
    if(level>=80 && value<.8f)return 79;
    if(level>=60 && value<.6f)return 59;
    return level;
}
inline Color hydraulicColor(int value){
    return value<0?label:value<60?red:value<80?autoYellow:perceptionGreen;
}
inline void readRams(Readings& out,uintptr_t machine,const PageLayout& page){
    if(page.remote && read<uint8_t>(machine+page.remote))return;
    if(page.ram){
        const unsigned offsets[5]={12,0,4,8,16};
        for(unsigned i=0;i<5;++i)
            out.hydraulic[i]=percent(read<float>(machine+page.ram+offsets[i]));
    }
    if(page.pump && page.flow){
        const auto pump=read<uintptr_t>(machine+page.pump);
        if(pump>=65536 && pump<0x7fffffff0000ULL && !(pump&3))
            out.hydraulic[Pump]=percent(read<float>(pump+page.flow));
    }
}
using CellRead=const void*(*)(uintptr_t,uint32_t);
struct SoilGrid {
    uintptr_t field;
    uint32_t w,h;
    int ox,oz;
    float step;
    CellRead get;
    bool open(uintptr_t site,const PageLayout& p,CellRead cell){
        if(!site || !cell || !p.cell || !p.soil || !p.origin || !p.size || !p.step)return false;
        get=cell;field=site+p.soil;
        w=read<uint32_t>(site+p.size);h=read<uint32_t>(site+p.size+4);
        ox=read<int>(site+p.origin);oz=read<int>(site+p.origin+4);
        step=read<float>(site+p.step);
        return w && h && w<=32768 && h<=32768 && step>=.1f && step<=2.f;
    }
    struct Average {
        uint32_t ids[32]{};
        unsigned n=0,sum=0;
        int result()const{
            return n?int((sum*100u+n*32767u)/(n*65535u)):-1;
        }
    };
    // Store only soil values. Contact evidence is never cached. This caps
    // bucket reads at 32 unique cells per sampling interval, even on a lift.
    struct CellCache {
        unsigned count=0;
        uint32_t id[32]{};
        uint16_t value[32]{};
    };
    void add(Average& avg,double x,double z,CellCache* cache=nullptr)const{
        const double ix=floor(x/step)-ox,iz=floor(z/step)-oz;
        if(!(ix>=0 && iz>=0 && ix<w && iz<h) || avg.n>=32)return;
        const uint32_t id=uint32_t(iz)*w+uint32_t(ix);
        for(unsigned i=0;i<avg.n;++i)if(id==avg.ids[i])return;
        if(cache){
            for(unsigned i=0;i<cache->count;++i)if(cache->id[i]==id){
                avg.ids[avg.n++]=id;avg.sum+=cache->value[i];return;
            }
            if(cache->count==32)return;
        }
        auto ptr=uintptr_t(get(field,id));
        if(ptr<65536 || ptr>0x7fffffffffd0ULL || (ptr&3))return;
        avg.ids[avg.n++]=id;
        const auto value=read<uint16_t>(ptr+8);
        avg.sum+=value;
        if(cache){
            cache->id[cache->count]=id;
            cache->value[cache->count++]=value;
        }
    }
    void tracks(Readings& out,uintptr_t m,const Profile& p)const{
        if(!p.page.poses || !p.f.basis)return;
        unsigned n=0;
        const auto v=read<blade::Span>(m+p.page.poses);
        if(!v.size(sizeof(Pose),128,n) || n<6 || n>32 || n%2)return;
        // Project roller centres onto the undercarriage's +X (left)
        // axis. The house can slew independently of the tracks.
        const Vec axis=read<Vec>(m+p.f.basis);
        if(!(fabsf(axis.dot(axis)-1)<.02f))return;
        Position points[32]{};
        double lateral[32]{},mid=0;
        for(unsigned i=0;i<n;++i){
            auto q=read<Position>(v.first+i*sizeof(Pose)+offsetof(Pose,position));
            if(!(fabs(q.x)<1e6 && fabs(q.y)<1e6 && fabs(q.z)<1e6))return;
            points[i]=q;
            mid+=(lateral[i]=axis.x*q.x+axis.y*q.y+axis.z*q.z);
        }
        mid/=n;
        unsigned left=0;
        for(unsigned i=0;i<n;++i){
            if(fabs(lateral[i]-mid)<.1 || fabs(lateral[i]-mid)>12)return;
            if(lateral[i]>mid)++left;
        }
        if(left*2!=n)return;
        Average side[2]{};
        for(unsigned i=0;i<n;++i)
            add(side[lateral[i]>mid?0:1],points[i].x,points[i].z);
        out.soil[LeftTrack]=side[0].result();
        out.soil[RightTrack]=side[1].result();
    }
    // Dirt Town can report overlapping candidate contacts against the
    // ground, the packed surface and other layers. Only the bucket's own
    // active ground or soil contact may light up a tile.
    struct Contact {
        uint32_t body,other;
        uint8_t pad0[24];
        Position point;
        double pad1;
        Vec normal;
        float pad2,impulse;
        uint8_t pad3[20],ignored,pad4[23];
    };
    static_assert(sizeof(Contact)==128 && offsetof(Contact,point)==32 &&
                  offsetof(Contact,normal)==64 && offsetof(Contact,impulse)==80 &&
                  offsetof(Contact,ignored)==104);
    struct Shell {
        struct Section {float z,drop;};
        struct Plate {
            Section a;
            float dz,dy,length,halfWidth,radius;
            bool floor;
        };
        Pose pose;
        Plate plates[32];
        unsigned n=0;
        float width=0,forward=0,rear=20,lip=0,datum=0;
        // Project both the contact and its closest point on the plate
        // onto the same axis before excluding the cutting edge.
        float alongZ=1,alongDrop=0,cutoff=0;
        bool planing=false;
        static bool planingBucket(uintptr_t tool){
            if(!layout.stock.classSource)return false;
            const auto id=itemClass(read<ItemId>(tool+layout.stock.classSource));
            constexpr char stock[]="planing_bucket",delivered[]="delivered_planing_bucket";
            return (id.n==sizeof stock-1 && !memcmp(id.text,stock,id.n)) ||
                   (id.n==sizeof delivered-1 && !memcmp(id.text,delivered,id.n));
        }
        float alongFloor(float z,float drop)const{
            return z*alongZ+(drop-datum)*alongDrop;
        }
        // Build a short, normalized list once per contact pass. In local
        // profile space the rear runs down to the heel, and the floor runs
        // from the heel toward the cutting edge. Curl does not change this.
        void plate(Section a,Section b,bool floor,float halfWidth,float radius){
            const float dz=b.z-a.z,dy=b.drop-a.drop;
            const float len=sqrtf(dz*dz+dy*dy);
            if(len>.0001f && n<32)plates[n++]={a,dz/len,dy/len,len,halfWidth,radius,floor};
        }
        bool open(const Attachment& a,const Profile& p){
            pose=read<Pose>(a.tool+p.f.pose);
            if(!(fabsf(pose.x.dot(pose.x)-1)<.02f && fabsf(pose.y.dot(pose.y)-1)<.02f &&
                 fabsf(pose.z.dot(pose.z)-1)<.02f && fabsf(pose.x.cross(pose.y).dot(pose.z)-1)<.02f))return false;
            width=read<float>(a.spec+p.f.width);
            const float back=read<float>(a.spec+p.f.width+8),end=read<float>(a.spec+p.f.width+12);
            const float depth=fabsf(end-back);
            if(!(width>.02f && width<12.f && depth>.04f && depth<16.f && fabsf(end)<20))return false;
            // The load volume stops inside the steel. A rear plate can
            // contact soil farther out than the load's half width.
            if(p.page.shellWidth && p.page.inset){
                const float w=read<float>(a.spec+p.page.shellWidth),inset=read<float>(a.spec+p.page.inset);
                const float inside=w*.5f-inset;
                if(inset>=0 && inside>.02f && inside<12.f)width=inside;
            }
            forward=end>back?1.f:-1.f;
            const auto shape=read<blade::Span>(a.spec+p.page.profile);
            Section edge[128];
            unsigned count=0,heel=0;
            if(!shape.size(sizeof(Section),256,count) || count<3 || count>128)return false;
            memcpy(edge,(const void*)shape.first,count*sizeof(Section));
            float front=-20,top=20;
            for(unsigned i=0;i<count;++i){
                auto& q=edge[i];q.z*=forward;
                if(!(fabsf(q.z)<20 && fabsf(q.drop)<20))return false;
                rear=fminf(rear,q.z);front=fmaxf(front,q.z);
                if(q.drop>edge[heel].drop)heel=i;
                top=fminf(top,q.drop);
            }
            datum=edge[count-1].drop;
            lip=fminf(front,end*forward);
            if(!(lip-rear>.05f && edge[heel].drop-top>.03f))return false;
            alongZ=1;alongDrop=0;
            cutoff=rear+.75f*(lip-rear);
            planing=planingBucket(a.tool);
            if(planing){
                // The long flat plate on the planing bucket spans very
                // little local Z. A quarter of the shell depth can cut out
                // most of that plate. Reserve 8 cm along the floor at the
                // cutting edge, using the actual heel and lip of this tool.
                const auto tip=edge[count-1];
                const float dz=tip.z-edge[heel].z,dy=tip.drop-edge[heel].drop;
                const float length=sqrtf(dz*dz+dy*dy);
                if(dz>0 && length>.24f){
                    alongZ=dz/length;alongDrop=dy/length;
                    cutoff=alongFloor(tip.z,tip.drop)-.08f;
                }
            }
            // A configured shell takes precedence over the generated hull.
            // Plates are stored as local center, half extents and X rotation.
            if(p.page.boxes){
                auto boxes=read<blade::Span>(a.spec+p.page.boxes);
                unsigned total=0;
                if(!boxes.size(sizeof(ToolBox),256,total) || total>32)return false;
                if(total){
                    for(unsigned i=0;i<total;++i){
                        const auto b=read<ToolBox>(boxes.first+i*sizeof(ToolBox));
                        if(!b.center.valid() || !b.half.valid() || !(fabsf(b.degrees)<=360 &&
                           b.half.x>width*.45f && fabsf(b.center.x)<width*.25f &&
                           b.half.y>0 && b.half.z>0))continue;
                        const float radius=fminf(b.half.y,b.half.z),len=fmaxf(b.half.y,b.half.z);
                        if(radius>.25f || len<.06f)continue;
                        const float angle=(b.degrees-(b.half.y>b.half.z?90.f:0.f))*rad;
                        const float dz=forward*cosf(angle)*len,dy=-sinf(angle)*len;
                        const float z=b.center.z*forward,y=b.center.y;
                        Section u{z-dz,y-dy},v{z+dz,y+dy};
                        // A vertical back stored as a box can be offset
                        // from the outline. Match its long axis as well.
                        const bool wall=z<edge[heel].z || (z<rear+.5f*(lip-rear) && fabsf(dy)>fabsf(dz));
                        if(wall?v.drop<u.drop:v.z<u.z){const auto save=u;u=v;v=save;}
                        plate(u,v,!wall,fminf(width,b.half.x),radius);
                    }
                    return n!=0;
                }
            }
            // The native builder uses up to three chords down the curved
            // back and two along the underside. The visual outline can sit
            // well away from those chords, especially on a digging bucket.
            const unsigned last=count-1;
            const unsigned cuts[]={0,2*heel/5,4*heel/5,heel,heel+(last-heel)/3,last};
            for(unsigned k=1;k<6;++k)
                plate(edge[cuts[k-1]],edge[cuts[k]],k>3,width,.04f);
            return n!=0;
        }
        // Keep the other plates as exclusion geometry at the heel. They
        // never request a soil sample, even when the floor is also loaded.
        bool onFloor(const Contact& c)const{
            const Vec delta{float(c.point.x-pose.position[0]),float(c.point.y-pose.position[1]),
                            float(c.point.z-pose.position[2])};
            const float side=fabsf(delta.dot(pose.x)),z=forward*delta.dot(pose.z);
            const float drop=datum-delta.dot(pose.y);
            if(!(side<=width+.002f && alongFloor(z,drop)<=cutoff && fabsf(drop)<24 &&
                 fabsf(c.normal.dot(pose.x))<.65f))return false;
            const float ny=c.normal.dot(pose.y),nz=forward*c.normal.dot(pose.z);
            float best=1.e6f,alignment=-1;
            bool onPlate=false;
            bool result=false;
            for(unsigned i=0;i<n;++i){
                const auto& p=plates[i];
                if(side>p.halfWidth+.002f)continue;
                const float dz=z-p.a.z,dy=drop-p.a.drop;
                const float along=clamp(dz*p.dz+dy*p.dy,0.f,p.length);
                if(alongFloor(p.a.z+along*p.dz,p.a.drop+along*p.dy)>cutoff)continue;
                const float x=dz-p.dz*along,y=dy-p.dy*along;
                const float distance=x*x+y*y;
                // Only loaded solver contacts reach this point. Match the
                // plate thickness plus a small allowance for the solver.
                const float extent=p.radius+.05f;
                if(distance>extent*extent)continue;
                const float support=ny*p.dz+nz*p.dy;
                // At the heel an almost vertical ground normal used to
                // give the floor a point actually lying on the curved back.
                // For near ties prefer the face under the point over the
                // adjacent plate's end. A clear change in load still wins.
                const float score=distance/(extent*extent);
                if(support<.15f || score>best+.05f)continue;
                const bool inside=along>.002f && along<p.length-.002f;
                if(score>=best-.05f){
                    if(inside!=onPlate && fabsf(support-alignment)<.12f){
                        if(!inside)continue;
                    }else if(support<=alignment)continue;
                }
                best=score;alignment=support;result=p.floor;onPlate=inside;
            }
            return result;
        }
    };
    int floorCompaction(uintptr_t site,const Attachment& a,const Profile& p,CellCache& cache,bool& planing)const{
        planing=false;
        if(a.kind!=Kind::Bucket || !a.tool || !a.spec || !p.toolTips || !p.page.profile ||
           !p.f.width || !p.f.pose || !p.page.contacts || !p.page.body)return -1;
        const auto id=read<uint32_t>(a.tool+p.page.body);
        if(!id || id==UINT32_MAX)return -1;
        auto contacts=read<blade::Span>(site+p.page.contacts);
        unsigned count=0,slots=0;
        if(!contacts.size(sizeof(Contact),65536,count) || !count || count>4096)return -1;
        blade::Span fields{};
        if(p.page.fields){
            fields=read<blade::Span>(site+p.page.fields);
            if(!fields.size(1,0x800000,slots))slots=0;
        }
        Shell shell;
        Average flat{};
        unsigned checked=0;
        for(unsigned i=0;i<count;++i){
            const auto ptr=contacts.first+i*sizeof(Contact);
            if(read<uint32_t>(ptr)!=id)continue;
            const auto c=read<Contact>(ptr);
            if(c.ignored || !(c.impulse>0 && c.impulse<1.e6f))continue;
            const auto slot=c.other&0x7fffffu;
            if(c.other!=UINT32_MAX && (!c.other || slot>=slots || read<uint8_t>(fields.first+slot)!=0))continue;
            if(!(c.normal.y>=0 && fabsf(c.normal.dot(c.normal)-1)<.02f))continue;
            if(++checked>128)break;
            if(!shell.n && !shell.open(a,p))return -1;
            if(shell.onFloor(c))add(flat,c.point.x,c.point.z,&cache);
        }
        planing=shell.planing;
        return flat.result();
    }
};

// A complete second pass at the last text call covers the native diagram
// and grade labels. The original bottom strip is drawn by the game next.
template<class Painter> void paintPage(Painter& p,const Readings& r,const Screen& cab){
    constexpr Color background=rgb(0x0c1420),tile=rgb(0x162535),rail=rgb(0x263a4b);
    p.rect(0,0,504,754,background);
    p.text("COMPACTION",132,30,33,235,white);
    p.text("2 / 2",444,30,29,94,label);
    const char* areas[]={"LEFT TRACK","RIGHT TRACK","BUCKET FLOOR"};
    for(unsigned i=0;i<sizeof areas/sizeof *areas;++i){
        const bool floor=i==BucketFloor;
        const float x=floor?252.f:(i==LeftTrack?130.f:374.f),y=floor?217.f:107.f;
        const float half=floor?240.f:118.f;
        p.rect(x-half,y-51,x+half,y+51,tile);
        p.text(areas[i],x,y-26,26,2*half-14,label);
        char value[12];
        if(r.soil[i]>=0){
            snprintf(value,sizeof value,"%d%%",r.soil[i]);
            p.text(value,x,y+18,48,216,ice);
        }else p.text(floor?"-.-":"--",x,y+18,48,216,label);
    }
    p.text("HYDRAULICS",121,302,32,214,white);
    p.text("RESPONSE",405,302,22,168,label);
    const char* components[]={"SLEW","BOOM","STICK","BUCKET","THUMB","PUMP FLOW"};
    for(unsigned i=0;i<6;++i){
        const float y=353.f+i*56.f;
        const int level=r.hydraulic[i];
        const auto color=hydraulicColor(level);
        if(i==5)p.rect(14,y-28,490,y-26,border);
        p.text(components[i],100,y,31,177,white);
        p.rect(200,y-10,364,y+10,rail);
        if(level>0)p.rect(200,y-10,200+1.64f*level,y+10,color);
        char value[12]="--";
        if(level>=0)snprintf(value,sizeof value,"%d%%",level);
        p.text(value,434,y,37,115,color);
    }
    p.rect(14,670,490,673,border);
    paint(p,2,cab,"");paint(p,3,cab,"");
}
}
