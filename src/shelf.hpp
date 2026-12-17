#pragma once
#include "blade.hpp"

namespace bucket::blade {
constexpr char tag[]="dtg_shelf_1";
constexpr unsigned digit=1, dash=11, hidden=12, lamp=13, slots=17;
constexpr unsigned lights=9, firstLight=8;
static_assert(firstLight+lights==slots && lamp+4==slots && slots<=Count);
// The vertical bar is attached to the lower edge of the tonnage meter.
// Its housing, dark lenses and lit overlays all use the same centerline.
constexpr float slipHalfHeight=44.f, slipCenter=27.f+slipHalfHeight;
constexpr float lightY(unsigned i){return slipCenter+34.f-4.8f*i;}
constexpr float lensHeight=3.55f;
constexpr unsigned slipGlyph(int slip,unsigned i){
    constexpr int threshold[lights]={0,8,15,23,30,40,50,70,90};
    return slip<threshold[i]?hidden:lamp+(i<6?i/2:3);
}
constexpr float unit=.00126f, offset=.248f;
using Path=ItemId;
// The file reader also receives paths relative to the game data root.
inline bool stockPath(const Path& p){
    if(!p.text || !p.n || p.n>=4096)return false;
    char word[16]{};
    size_t used=0;
    bool component=false;
    for(size_t i=0;i<=p.n;i++){
        char c=i==p.n?'/':p.text[i];
        if(!c)return false;
        if(c=='/' || c=='\\'){
            word[used]=0;
            if(!strcmp(word,"mods") || !strcmp(word,"workshop") ||
               !strcmp(word,"official") || !strcmp(word,".cache"))return false;
            if(used && strcmp(word,".") && strcmp(word,".."))component=true;
            used=0;
        }else{
            c=c>='A' && c<='Z'?char(c+32):c;
            if(c=='d' && i+2<p.n && p.text[i+1]=='1' && p.text[i+2]=='1')return false;
            if(used+1<sizeof word)word[used++]=c;
        }
    }
    return component;
}
// Drop the two windows 22 mm below the 2.5.0 position. The shelf lip
// previously crossed the top of the text from the driving position.
constexpr float lift=.055f, reach=.045f;
constexpr Vec defaultScreen={-.105f,.072f,.0035f};
// The D5 model's XYZ directions are forward, left, up. The panel was
// built in left, up, forward coordinates. The game maps model XYZ to
// body ZXY before drawing the cab. Keep this distinct from loader axes.
constexpr Vec rigForward{1,0,0},rigLeft{0,1,0},rigUp{0,0,1};
constexpr Quat panelToRig{.5f,.5f,.5f,.5f};
constexpr Vec defaultNeedle{-1.683f,-.105f,2.2045f};
inline Vec defaultCenter(Vec needle){
    // Screen coordinates are right, up, toward the driver's seat.
    return needle-rigLeft*defaultScreen.x+rigUp*defaultScreen.y-rigForward*defaultScreen.z;
}
// These are the four named pivots used to bind the D5 rig. The blade can
// be a transform with no triangles. The cab's accessories are optional.
inline bool mount(const Asset& a,Part& child){
    int body=a.find("d5_body");
    if(body<0 || a.find("d5_frame")<0 || a.find("d5_yaw")<0 ||
       a.find("d5_blade")<0 || a.find(tag)>=0)return false;
    // Store a body-relative fallback in the mesh. The live draw path below
    // uses the actual grade display frame and the machine's configured offset.
    Frame f;
    Vec at=defaultCenter(defaultNeedle);
    if(relative(a,a.find("cab_needle_rev"),body,f))
        at=defaultCenter(f.t);
    else if(relative(a,a.find("cab_dash"),body,f))
        at=f.t;
    child={};memcpy(child.name,tag,sizeof tag);
    child.parent=body;child.pivot=at+rigUp*lift-rigForward*reach;child.rotation=panelToRig;
    return child.pivot.valid();
}
inline bool basis(Vec x,Vec y,Vec z){
    return fabsf(x.dot(x)-1)<.015f && fabsf(y.dot(y)-1)<.015f &&
           fabsf(z.dot(z)-1)<.015f && fabsf(x.dot(y))<.015f &&
           fabsf(x.dot(z))<.015f && fabsf(y.dot(z))<.015f;
}
// Called only after the game's grade display and render context layout
// have been matched. Keep the origin in double precision, as the game does.
inline bool liveShelf(uintptr_t m,uintptr_t rig,uintptr_t context,Pose& out,Frame* local=nullptr){
    if(!m || !context || rig!=m+layout.dozer.f.rig+0x30)return false;
    const uintptr_t base=rig-0x30;
    if(read<uint8_t>(base+layout.dozer.f.grade)!=1)return false;
    const auto spec=read<uintptr_t>(m+layout.dozer.f.spec);
    if(!spec)return false;
    Frame f{read<Vec>(base+layout.dozer.f.frame),read<Vec>(base+layout.dozer.f.frame+16),
            read<Vec>(base+layout.dozer.f.frame+32),read<Vec>(base+layout.dozer.f.frame+48)};
    const Vec off=read<Vec>(spec+layout.dozer.f.offset);
    if(!basis(f.x,f.y,f.z) || !f.t.valid() || !(off.dot(off)<4.f))return false;
    const auto body=read<Pose>(context+0x20);
    if(!basis(body.x,body.y,body.z))return false;
    for(int k=0;k<3;k++)if(!isfinite(body.position[k]))return false;
    // The grade-screen origin uses the unmodified right/up/normal axes.
    // Aim the gauge's -Z face back toward the driver. Align in the D5's
    // model space so yaw, pitch and roll never swap or invert the meters.
    const Vec front=f.z.x<0 ? f.z*(-1.f):f.z;
    const Vec up=f.y.z<0 ? f.y*(-1.f):f.y;
    const Vec left=up.cross(front);
    if(left.y<.5f || up.z<.5f || front.x<.5f)return false;
    const Vec center=f.point(off)+up*lift-front*reach;
    if(!center.valid())return false;
    if(local)*local={left,up,front,center};
    out=body;out.move(center);
    out.x=body.dir(left);out.y=body.dir(up);out.z=body.dir(front);
    return true;
}
inline bool build(Dial& d){
    d.nv=d.ni=d.nr=0;d.failed=false;
    constexpr auto ice=rgb(0x8be6ff),white=rgb(0xedf5fc),black=rgb(0x09121b);
    auto position=[&](unsigned begin,float x,float y=0.f){
        for(unsigned i=begin;i<d.nv;i++){
            auto& p=d.v[i].pos;
            p.y+=loadY*scale*reduction;
            p=p*(unit/(scale*reduction));
            p.x+=x;p.y-=y*unit;
        }
    };
    // Keep the two main captions inside the beveled rims with equal padding.
    auto instrument=[&](const char* title){
        d.loadCase(24);
        d.z=-.0039f;d.box(-62,loadY-44,124,22,3,rgb(0x101c29));
        d.z=-.0056f;d.label(title,{0,loadY-33},12.f,9.9f,2.f,white);
    };
    d.start(0);
    instrument("ENGINE LOAD");
    d.line({21,loadY+10},{38,loadY-10},3.f,white);
    for(float s=-1.f;s<=1.f;s+=2.f){
        Point c{30+7*s,loadY+6*s};
        d.z=-.0056f;d.dot(c,4.4f,white,12);
        d.z=-.0061f;d.dot(c,1.9f,black,12);
    }
    position(0,offset);
    unsigned first=d.nv;
    instrument("LOADED BLADE");
    d.dot({-8.5f,loadY+10.5f},2.f,ice);d.tonneUnit();
    position(first,-offset);

    // The nine dark lenses always stay in the case. Each active lens
    // reuses one of four small, prebuilt colored strips.
    first=d.nv;
    d.housing(36,slipHalfHeight,0);
    d.z=-.0039f;d.box(-29.5f,loadY-38.8f,59,29.4f,3,rgb(0x101c29));
    d.z=-.0056f;
    d.label("TRACK",{0,loadY-30.9f},10.8f,10.1f,1.95f,white);
    d.label("SLIP",{0,loadY-17.3f},10.8f,10.1f,1.95f,white);
    d.z=-.0038f;d.box(-24,loadY-8.7f,48,47.5f,4,rgb(0x61788c));
    d.z=-.0044f;d.box(-22.5f,loadY-7.4f,45,44.7f,3,black);
    auto lens=[&](float y,Color color){
        d.box(-19,loadY+y-lensHeight*.5f,38,lensHeight,1.1f,color);
    };
    d.z=-.005f;
    for(unsigned i=0;i<lights;++i)lens(lightY(i)-slipCenter,rgb(0x23343e));
    position(first,-offset,slipCenter);

    first=d.nv;
    d.z=-.0056f;
    for(int i=0;i<10;i++){d.start(digit+i);d.digit(i,0,loadY,ice,1.08f);}
    d.start(dash);d.line({-4,loadY},{4,loadY},2.8f,white);
    d.start(hidden);d.z=.01f;
    const Point mark[]={{-.5f,loadY-.5f},{.5f,loadY-.5f},{0,loadY+.5f}};
    d.poly(mark,3,black);
    constexpr Color colors[]={rgb(0x47fa94),rgb(0xffdf34),rgb(0xff861a),rgb(0xff3434)};
    for(unsigned i=0;i<4;i++){
        d.start(lamp+i);
        d.z=-.006f;lens(0,colors[i]);
    }
    // The stored glyphs sit behind the right LCD until placed by arrange.
    position(first,-offset);
    for(unsigned i=first;i<d.nv;i++)d.v[i].pos.z+=.025f;
    return !d.failed && d.nr==slots;
}
inline bool panel(const LiveMesh& mesh,unsigned& start){return suffix(mesh,start,tag,slots);}
inline bool dozerType(uintptr_t game,uintptr_t m,const Profile& p){
    return m && p.table && read<uintptr_t>(m)==game+p.table;
}
inline bool stockDozer(uintptr_t game,uintptr_t m,const Profile& p){
    if(!dozerType(game,m,p) || !p.mesh || !layout.stock.matches(m,Equipment::Dozer))return false;
    auto mesh=read<const LiveMesh*>(m+p.mesh);
    unsigned start=0;
    return mesh && panel(*mesh,start);
}
// Resolve digits and light thresholds on a changed sample. The draw path
// only copies byte indices and positions the face using the current pose.
struct Face {
    uintptr_t machine=0;
    uint8_t glyph[slots]{};
};
inline Face face(Result r){
    Face out{};
    out.machine=r.machine;
    auto digitFor=[](int n,int divisor,bool required)->uint8_t{
        if(n<0)return required?dash:hidden;
        return !required && n<divisor ? hidden : digit+unsigned(n/divisor%10);
    };
    int divisor=100;
    for(unsigned j=0;j<3;j++,divisor/=10)
        out.glyph[j+1]=digitFor(r.engine,divisor,j==2 || (j==1 && r.engine<0));
    divisor=1000;
    for(unsigned j=0;j<4;j++,divisor/=10)
        out.glyph[j+4]=digitFor(r.hundredths,divisor,j!=0);
    for(unsigned j=0;j<lights;++j)out.glyph[firstLight+j]=uint8_t(slipGlyph(r.slip,j));
    return out;
}
inline void arrange(Item* group,unsigned start,const Face& view,const Pose* anchor=nullptr){
    constexpr float x[firstLight]={0,2*offset+32*unit,2*offset+14*unit,2*offset-4*unit,
                                   38*unit,21*unit,-4*unit,-21*unit};
    if(!anchor){
        for(unsigned i=1;i<slots;++i){
            group[i].range=uint16_t(start+view.glyph[i]);
            if(i<firstLight)group[i].pose.move({x[i],0,-.025f});
            else group[i].pose.move({0,-lightY(i-firstLight)*unit,-.025f});
        }
        return;
    }
    // All nine lights share the same vertical axis. Transform the first
    // one once, then advance by a single world-space step for each light.
    auto set=[&](unsigned i,Vec delta){
        auto& p=group[i].pose;
        group[i].range=uint16_t(start+view.glyph[i]);
        p.x=anchor->x;p.y=anchor->y;p.z=anchor->z;
        p.position[0]=anchor->position[0]+delta.x;
        p.position[1]=anchor->position[1]+delta.y;
        p.position[2]=anchor->position[2]+delta.z;
    };
    set(0,{});
    const Vec plane=anchor->z*(-.025f);
    for(unsigned i=1;i<firstLight;++i)set(i,plane+anchor->x*x[i]);
    Vec light=plane-anchor->y*(lightY(0)*unit);
    const Vec step=anchor->y*((lightY(0)-lightY(1))*unit);
    for(unsigned i=firstLight;i<slots;++i){set(i,light);light=light+step;}
}
inline bool presentPanel(unsigned start,ItemList* list,size_t prior,const Face& view,const Pose* anchor,bool show){
    if(!list || !list->first || list->end>list->limit)return false;
    size_t count=(uintptr_t(list->end)-uintptr_t(list->first))/sizeof(Item);
    if(count>10000000 || prior>count || count-prior<slots)return false;
    // Ranges usually precede the rig's animated items. Bound the search,
    // and validate the entire consecutive suffix before touching any pose.
    size_t j=count-slots;
    for(unsigned trial=0;trial<1024;trial++){
        auto* items=list->first+j;
        if(items->range==start){
            unsigned k=1;
            while(k<slots && items[k].range==start+k)++k;
            if(k==slots){
                if(!show){
                    // An add-on can reference the same mesh. Hide the whole
                    // panel in its draw list, keeping draw indices stable.
                    for(unsigned n=0;n<slots;++n)items[n].range=uint16_t(start+hidden);
                    return false;
                }
                arrange(items,start,view,anchor);
                return true;
            }
        }
        if(j==prior)break;
        --j;
    }
    return false;
}
}
