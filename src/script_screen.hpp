#pragma once
#include "hauler_cab.hpp"
#include "excavator_page.hpp"

// The native 9350 uses only the three ring ranges. The complete mesh
// painter is a fallback for unsupported layouts and other scripted rigs.
namespace bucket::cabcopy {
using namespace excavator;
constexpr char tag[]="dtg_exc_screen_1";
constexpr char nativeTag[]="dtg_9350_ring";
constexpr float pixel=.0006f;
enum PartId {Base,House,BoomPart,StickPart,ToolPart,Parts};
struct Mount {
    int part[Parts]{};
    Frame plane{};
    Vec tip{};
    bool r9350=false;
    bool fit(const Asset& a,Part& marker){
        if(a.h.version<2 || a.find(tag)>=0 || a.find(nativeTag)>=0 || a.h.ranges>=65535-hauler::slots)return false;
        const char* keys[]={"base","house","boom","stick","bucket"};
        for(int i=0;i<Parts;++i){
            part[i]=a.find(keys[i]);
            if(part[i]<0)return false;
        }
        int o=a.find("cab_screen"),x=a.find("cab_screen_x"),y=a.find("cab_screen_y");
        int h=part[House];
        if(o<0 || x<0 || y<0 || a.parts[o].parent!=h || a.parts[x].parent!=h ||
           a.parts[y].parent!=h || a.parts[part[BoomPart]].parent!=h ||
           a.parts[part[StickPart]].parent!=part[BoomPart])return false;
        auto c=a.parts[o].pivot,dx=a.parts[x].pivot-c,up=a.parts[y].pivot-c;
        float w=sqrtf(dx.dot(dx)),height=sqrtf(up.dot(up));
        if(!c.valid() || !(w>.045f && w<.42f && height>w && height<2*w &&
                           fabsf(dx.dot(up))<.04f*w*height))return false;
        auto face=hauler::normal(dx.cross(up));
        plane={dx*(1.f/252),up*(-1.f/384),face*(-pixel),c+face*.0007f};
        // Identify the specific R 9350 geometry independently of filenames.
        auto pin=a.parts[part[StickPart]].pivot,offset=a.parts[part[ToolPart]].pivot;
        r9350=fabsf(pin.z-10.4974f)<.005f && fabsf(offset.z-.951f)<.005f &&
              fabsf(offset.y+.429f)<.005f && fabsf(c.x-.92772f)<.005f;
        float span=0,front=-1;
        for(unsigned j=0;j<a.h.ranges;++j){
            auto r=a.ranges[j];
            if(!safeRange(a.h,r))return false;
            if(r.part!=unsigned(part[ToolPart]))continue;
            for(unsigned k=0;k<r.count;k++){
                Vec v{};
                if(!vertexAt(a,r,{{1,0,0},{0,1,0},{0,0,1},{}},k,v))return false;
                span=fmaxf(span,fabsf(v.x));
                if(v.z>front){front=v.z;tip={0,v.y,v.z};}
            }
        }
        if(!(span>.05f && front>.08f))return false;
        if(r9350)tip={0,-1.27f,3.88f};
        marker={};marker.parent=h;marker.rotation.w=1;
        memcpy(marker.name,tag,sizeof tag);
        return true;
    }
};
inline bool panel(const LiveMesh& mesh,unsigned& start){
    return suffix(mesh,start,nativeTag,3) || suffix(mesh,start,tag,hauler::slots);
}
struct Rig {
    Pose pose[Parts]{};
    unsigned seen=0;
    bool has(int i)const{return (seen&(1u<<i))!=0;}
    Position at(int i,Vec point={})const{
        const auto& p=pose[i];auto v=p.dir(point);
        return {p.position[0]+v.x,p.position[1]+v.y,p.position[2]+v.z};
    }
};
// Local Y/Z of the physical bucket shell, stored as (z,y).
inline constexpr Point shell[]={{.04739f,.21327f},{.40285f,.82939f},{.54503f,1.37442f},
    {.66351f,1.80096f},{1.10474f,2.10798f},{1.71121f,2.23862f},{2.31391f,1.8601f},
    {2.93946f,1.00659f},{3.60193f,-.52133f}};
struct Grade {
    int area=-1,group=-1;
    float offset=0,datum=0;
    bool flat=false,engaged=false;
};
struct Display {
    Grade grade{};
    bool nativePanel=false;
    Screen cab{};
    Readings readings{};
    Target marker{};
    bool second=false;
    float depth=0;
    bool depthValid=false;
};
enum Shape : unsigned {
    Stock,Page1,Page2,Numbers,Plus=Numbers+55,Minus,Dot,BlueDot,Unit,SwitchOn,SwitchOff,
    Level,Caution,Danger,Stroke,BlueLine,GreenLine,YellowLine,RedLine,GrayLine,AmberLine,
    Ring,DarkRing,Hidden,Shapes
};
static_assert(Shapes<=hauler::slots);
inline unsigned palette(Color c){
    return c==ice?1:c==perceptionGreen?2:c==autoYellow || c==amber?3:c==red?4:0;
}
inline float fontHeight(const char* s,float size,float width){
    return fminf(size*.78f,width/(.87f*fmaxf(1,float(strlen(s)))));
}
// The official packed-model reader enforces a 16 MiB limit. Share
// the vertex pair at each bend of a stroke instead of repeating both
// ends of every segment. All symbols reuse the existing gauge font.
constexpr size_t maxPacked=16u*1024*1024;
struct Ink {
    hauler::Mesh& g;
    void stroke(const Point* pts,unsigned n,float w,Color c){
        if(n<2)return;
        bool loop=n>3 && pts[0].x==pts[n-1].x && pts[0].y==pts[n-1].y;
        auto normal=[](Point a,Point b){
            Point t=unit(b-a);return Point{-t.y,t.x};
        };
        auto a=loop?normal(pts[n-2],pts[0]):normal(pts[0],pts[1]);
        for(unsigned i=0;i<n;i++){
            auto b=i+1<n?normal(pts[i],pts[i+1]):loop?normal(pts[0],pts[1]):a;
            Point delta=(a+b)*(.5f*w/fmaxf(.52f,1+a.x*b.x+a.y*b.y));
            auto u=pts[i]+delta,v=pts[i]-delta;
            auto k=g.nv;
            g.vert({u.x,u.y,-g.z},{0,0,-1},c);
            g.vert({v.x,v.y,-g.z},{0,0,-1},c);
            if(i){
                g.tri(k-2,k,k-1);
                g.tri(k,k+1,k-1);
            }
            a=b;
        }
    }
    void letter(char ch,float x,float y,float h,float w,Color color){
        auto p=hauler::Mesh::path(ch);
        Point pts[32]{};unsigned n=0;
        while(*p){
            if(*p=='|'){stroke(pts,n,w,color);n=0;++p;continue;}
            if(*p==' '){++p;continue;}
            if(n==32 || !p[1]){g.failed=true;return;}
            pts[n++]={x+(p[0]-'0'-3)*h*.1f,y+((p[1]>='A'?10+p[1]-'A':p[1]-'0')-5)*h*.1f};
            p+=2;
        }
        stroke(pts,n,w,color);
    }
    void text(const char* s,float x,float y,float h,Color c,float advance=.92f){
        float spacing=advance*h;
        x-=(int(strlen(s))-1)*spacing*.5f;
        for(;*s;s++,x+=spacing)letter(*s,x,y,h,.163f*h,c);
    }
};
// The first range is the stock panel and chart background. Ranges 1
// and 2 contain only the immutable page layers. The remaining ranges
// are instanced as glyphs and lines, with no texture upload at runtime.
struct Paper {
    hauler::Mesh& g;
    void text(const char* s,float x,float y,float size,float width,Color color){
        if(!*s || y>=680 || !strcmp(s,"On") || !strcmp(s,"Off") ||
           (*s=='-' || (*s>='0' && *s<='9' && !strchr(s,'/'))))return;
        char upper[40]{};
        for(size_t i=0;s[i] && i+1<sizeof upper;++i)
            upper[i]=s[i]>='a' && s[i]<='z'?char(s[i]-32):s[i];
        g.z=2;Ink{g}.text(upper,x,y,fontHeight(upper,size,width),color,.86f);
    }
    float lastWidth()const{return 0;}
    void rect(float l,float t,float r,float b,Color c){
        g.z=l==0?0:1;g.box((l+r)*.5f,(t+b)*.5f,r-l,b-t,c);
    }
    void line(Point a,Point b,Color c,float w){
        if(a.y>680 && c!=label)return;
        g.z=2;g.line(a,b,w,c);
    }
};
inline void stockPanel(hauler::Mesh& g){
    g.start(Stock);
    g.solid(252,384,516,780,1,12,rgb(0x263440));
    g.z=0;g.box(252,384,504,768,rgb(0x0c1420));
    g.z=.75f;
    for(int x=42;x<=462;x+=42)g.box(float(x),407,1,506,rgb(0x1c3241));
    for(int y=155;y<=660;y+=42)g.box(252,float(y),482,1,rgb(0x1c3241));
    g.box(252,96,484,2,border);g.box(252,671,484,3,border);
}
inline bool build(hauler::Mesh& g){
    g.nv=g.ni=g.nr=0;g.failed=false;g.u=pixel;
    stockPanel(g);
    Paper paper{g};Screen s{};
    g.start(Page1);
    for(int i=0;i<4;++i)paint(paper,i,s,i==0?"DEPTH":"");
    g.start(Page2);paintPage(paper,Readings{},s);
    Ink ink{g};
    constexpr Color colors[]={white,ice,perceptionGreen,autoYellow,red};
    for(unsigned k=0;k<5;++k)for(unsigned i=0;i<11;++i){
        g.start(Numbers+k*11+i);ink.letter(i==10?'%':char('0'+i),0,0,20,3.1f,colors[k]);
    }
    g.start(Plus);ink.letter('+',0,0,20,3,white);
    g.start(Minus);ink.letter('-',0,0,20,3,label);
    g.start(Dot);g.disc(0,9,1.9f,white);
    g.start(BlueDot);g.disc(0,9,1.9f,ice);
    g.start(Unit);ink.letter('t',0,0,20,3,ice);
    g.start(SwitchOn);ink.text("ON",0,0,20,perceptionGreen);
    g.start(SwitchOff);ink.text("OFF",0,0,20,red);
    g.start(Level);ink.text("INCLINE",0,0,20,label,.85f);
    g.start(Caution);ink.text("CAUTION",0,0,20,amber,.85f);
    g.start(Danger);ink.text("ROLLOVER",0,0,20,red,.85f);
    for(auto c:colors){g.start(g.nr);g.box(0,0,20,20,c);}
    g.start(GrayLine);g.box(0,0,20,20,border);
    g.start(AmberLine);g.box(0,0,20,20,amber);
    for(unsigned mode=0;mode<2;mode++){
        g.start(g.nr);
        unsigned base=g.nv;
        for(unsigned j=0;j<excavator::Ring::verts;j++){
            auto& v=ring.v[mode*excavator::Ring::verts+j];
            g.vert(v.pos*(1/pixel),v.normal,v.color);
        }
        auto indices=ring.idx+mode*excavator::Ring::indices;
        auto off=base-mode*excavator::Ring::verts;
        for(unsigned j=0;j<excavator::Ring::indices;j+=3)
            g.tri(off+indices[j],off+indices[j+1],off+indices[j+2]);
    }
    while(g.nr<hauler::slots){
        g.start(g.nr);g.box(0,0,.01f,.01f,border);
    }
    return !g.failed && g.nr==hauler::slots;
}
struct Sprite { unsigned shape;float x,y,w,h,c,s; };
struct Page {
    Sprite commands[hauler::slots]{};
    unsigned count=0;
    float width=0;
    bool overflow=false;
    void put(unsigned shape,float x=0,float y=0,float w=20,float h=20,float c=1,float s=0){
        if(count>=hauler::slots){overflow=true;return;}
        commands[count++]={shape,x,y,w,h,c,s};
    }
    float lastWidth()const{return width;}
    void text(const char* str,float x,float y,float size,float max,Color color){
        if(!*str)return;
        float h=fontHeight(str,size,max);
        if(y==119 && x>400){put(color==red?SwitchOff:SwitchOn,x,y,h,h);return;}
        if(y==724 && x<200){put(color==red?Danger:color==amber?Caution:Level,x,y,h,h);return;}
        if(*str!='+' && *str!='-' && (*str<'0' || *str>'9' || strchr(str,'/')))return;
        float step=.84f*h;
        width=strlen(str)*step;
        x-=(width-step)*.5f;
        for(;*str;str++,x+=step){
            char ch=*str;
            if(ch==' ')continue;
            unsigned glyph=ch=='-'?unsigned(Minus):ch=='+'?unsigned(Plus):ch=='t'?unsigned(Unit):
                ch=='.'?unsigned(color==ice?BlueDot:Dot):Numbers+palette(color)*11+(ch=='%'?10:ch-'0');
            if(glyph>=Hidden)continue;
            put(glyph,x,y,h,h);
        }
    }
    void line(Point a,Point b,Color c,float w){
        if(c==border || c==label)return;
        Point v=b-a;
        float len=sqrtf(v.x*v.x+v.y*v.y);
        if(!(len>.001f && len<600))return;
        put(c==amber?unsigned(AmberLine):Stroke+palette(c),(a.x+b.x)*.5f,(a.y+b.y)*.5f,len,w,v.x/len,v.y/len);
    }
    void rect(float l,float t,float r,float b,Color c){
        if(c==perceptionGreen || c==red || c==autoYellow)
            put(Stroke+palette(c),(l+r)*.5f,(t+b)*.5f,r-l,b-t);
    }
    void diagram(const Rig& rig,const Mount& mt,const Display& d){
        if(!rig.has(House) || !rig.has(BoomPart) || !rig.has(StickPart) || !rig.has(ToolPart))return;
        auto origin=rig.at(House);
        auto forward=rig.pose[House].z;
        auto project=[&](Position v){
            return Point{float((v.x-origin.x)*forward.x+(v.z-origin.z)*forward.z),float(origin.y-v.y)};
        };
        Point pts[]={project(rig.at(BoomPart)),project(rig.at(StickPart)),project(rig.at(ToolPart)),project(rig.at(ToolPart,mt.tip))};
        Point outline[sizeof shell/sizeof *shell]{};
        if(mt.r9350)for(unsigned i=0;i<sizeof shell/sizeof *shell;i++)
            outline[i]=project(rig.at(ToolPart,{0,shell[i].y,shell[i].x}));
        auto joint=pts[1]-pts[0];
        auto elbow=pts[0]+joint*.48f+Point{joint.y,-joint.x}*.115f;
        float scale=32;
        auto include=[&](Point p){
            if(!(fabsf(p.x)<100 && fabsf(p.y)<100)){scale=0;return;}
            scale=fminf(scale,fminf(420/fmaxf(1,p.x),236/fmaxf(1,fabsf(p.y))));
            if(p.x<0)scale=fminf(scale,45/-p.x);
        };
        for(auto p:pts)include(p);
        include(elbow);
        if(mt.r9350)for(auto p:outline)include(p);
        if(scale<=0)return;
        auto map=[&](Point p){return Point{60,405}+p*scale;};
        for(auto& p:pts)p=map(p);
        float baseline=405;
        if(d.depthValid){
            baseline=clamp(pts[3].y+d.depth*scale,196,645);
            put(GreenLine,252,baseline,478,3);
        }
        // The track baseline, arm pivots, curved shell and tooth all
        // use one side projection. Nothing rotates with the camera.
        put(GrayLine,60,baseline-11,94,17);
        put(BlueLine,60,baseline-11,73,4);
        line({60,baseline-20},pts[0],ice,14);
        put(BlueLine,48,pts[0].y+5,62,19);
        put(GrayLine,46,pts[0].y-14,29,22);
        put(BlueLine,46,pts[0].y-14,20,13);
        line(pts[0],map(elbow),amber,13);line(map(elbow),pts[1],amber,12);
        line(pts[1],pts[2],amber,10);
        if(mt.r9350){
            Point last=pts[2];
            for(auto p:outline){line(last,map(p),white,7);last=map(p);}
            line(last,pts[3],white,6);
        }else{
            auto mid=(pts[2]+pts[3])*.5f+Point{-10,6};
            line(pts[2],mid,white,10);line(mid,pts[3],white,9);
        }
        for(auto p:pts)put(Stroke,p.x,p.y,9,9);
    }
    void draw(const Display& d,const Rig& rig,const Mount& mt){
        count=0;overflow=false;
        put(Stock);
        if(d.second){put(Page2);paintPage(*this,d.readings,d.cab);}
        else{
            put(Page1);
            char depth[24]="--.--";
            if(d.depthValid)snprintf(depth,sizeof depth,"%+.2f",double(d.depth));
            for(int i=0;i<4;i++)paint(*this,i,d.cab,i==1?depth:"");
            diagram(rig,mt,d);
        }
        if(d.marker.machine && d.marker.machine==d.cab.machine)put(d.marker.rock?DarkRing:Ring);
    }
};
}

namespace bucket::cabcopy {
inline bool present(const LiveMesh& mesh,ItemList* list,size_t prior,unsigned start,
                    const Mount& mt,const Display* d,Rig& rig){
    if(!list || !list->first || list->end>list->limit)return false;
    size_t total=(uintptr_t(list->end)-uintptr_t(list->first))/sizeof(Item);
    if(total>10000000 || prior>total || total-prior>131072)return false;
    const unsigned slots=unsigned((mesh.rangeEnd-mesh.ranges)/44)-start;
    const bool native=slots==3;
    if(!native && slots!=hauler::slots)return false;
    Item* group[hauler::slots]{};
    unsigned found=0;
    auto usable=[](const Pose& p){
        return fabs(p.position[0])<1e6 && fabs(p.position[1])<1e6 && fabs(p.position[2])<1e6 &&
               fabsf(p.x.dot(p.x)-1)<.03f && fabsf(p.y.dot(p.y)-1)<.03f && fabsf(p.z.dot(p.z)-1)<.03f;
    };
    for(size_t i=prior;i<total;i++){
        auto& draw=list->first[i];
        if(draw.range>=start){
            unsigned slot=draw.range-start;
            if(slot<slots){
                if(!group[slot]){group[slot]=&draw;++found;}
                draw.range=uint16_t(start+(native?1u:unsigned(Hidden)));
            }
            continue;
        }
        if(!d || rig.seen==(1u<<Parts)-1)continue;
        int part=read<int>(uintptr_t(mesh.ranges)+44*draw.range);
        for(int k=0;k<Parts;k++)if(mt.part[k]==part && !rig.has(k)){
            auto& p=draw.pose;
            if(!usable(p))continue;
            rig.pose[k]=p;rig.seen|=1u<<k;
        }
    }
    if(!d || (!found && !(native && rig.has(House))) || native!=d->nativePanel)return false;
    // A pass may cull some of the mesh. All panel records share the same
    // parent and material, so unused slots need not be present.
    if(found<slots){
        unsigned n=0;
        for(auto* item:group)if(item)group[n++]=item;
    }
    if(!rig.has(House)){
        // The marker is a direct child with identity rotation. Undo its
        // local offset when the house itself is hidden in the cab view.
        const auto& marker=mesh.partEnd[-1];
        if(marker.parent!=mt.part[House] || !usable(group[0]->pose))return false;
        rig.pose[House]=group[0]->pose;
        rig.pose[House].move(mt.plane.t*(-1));
        rig.seen|=1u<<House;
    }
    if(native){
        if(found && d->marker.machine && d->marker.machine==d->cab.machine){
            auto& item=*group[0];
            item.range=uint16_t(start+(d->marker.rock?2:0));
            item.pose=d->marker.pose;
            item.pose.x=item.pose.x*3;item.pose.z=item.pose.z*3;
        }
        return true;
    }
    Page page{};
    page.draw(*d,rig,mt);
    if(page.overflow || page.count>found)return false;
    const Pose& ref=rig.pose[House];
    for(unsigned i=0;i<page.count;i++){
        const auto& s=page.commands[i];
        auto& item=*group[i];
        item.range=uint16_t(start+s.shape);
        if(s.shape==Ring || s.shape==DarkRing){
            item.pose=d->marker.pose;
            if(mt.r9350){item.pose.x=item.pose.x*3;item.pose.z=item.pose.z*3;}
            continue;
        }
        auto& p=item.pose;
        p=ref;
        p.move(mt.plane.point({s.x-252,s.y-384,s.shape==Stock?0.f:s.shape<=Page2?-2.f:-6.f}));
        auto x=ref.dir(mt.plane.x)*(1/pixel),y=ref.dir(mt.plane.y)*(1/pixel);
        p.x=(x*s.c+y*s.s)*(s.w/20);
        p.y=(y*s.c-x*s.s)*(s.h/20);
        p.z=ref.dir(mt.plane.z)*(1/pixel);
    }
    return true;
}
}
