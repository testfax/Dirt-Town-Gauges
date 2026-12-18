#pragma once
#include "shelf.hpp"
#include "pile.hpp"
#include "attachments.hpp"
#include <stdio.h>

namespace bucket::excavator {
struct Attitude {
    float incline=-1,roll=0,pitch=0;
};
enum class Alert {Normal,Amber,Red};
inline Alert warning(float angle,Alert last){
    if(!(angle>=0 && angle<=180))return Alert::Normal;
    if(angle>=30 || (last==Alert::Red && angle>=28))return Alert::Red;
    if(angle>=20 || (last!=Alert::Normal && angle>=18))return Alert::Amber;
    return Alert::Normal;
}
// The bottom frame is independent of house slew. The world Y components
// of its right, up and forward axes form a unit vector in frame space.
inline Attitude attitude(float side,float up,float forward){
    float n=side*side+up*up+forward*forward;
    if(!(n>.98f && n<1.02f))return {};
    float level=sqrtf(side*side+forward*forward);
    float angle=atan2f(level,up)/rad;
    return {clamp(angle,0,180),asinf(clamp(side,-1,1))/rad,asinf(clamp(forward,-1,1))/rad};
}
struct Screen {
    uintptr_t machine=0;
    int hundredths=-1;
    Attitude slope{};
    Alert alert=Alert::Normal;
    bool depthPerception=false,rotatorFitted=false,rotatorLocked=false,rotatorAuto=false;
    bool largeHeader=true;
};
inline int tonnes(double kg){
    return kg>=0 && kg<99995 ? int(floor(kg*.1+.5)) : -1;
}
// This table is recovered from the excavator's articulated pose and
// independent tool, drive and cab readers. It identifies the native
// machine implementation regardless of its shop name or delivery suffix.
inline bool nativeMachine(uintptr_t game,uintptr_t machine,const Profile& p){
    return p.table && machine && read<uintptr_t>(machine)==game+p.table;
}
inline Screen sample(uintptr_t game,uintptr_t m,const Profile& p,const Screen& prior,uintptr_t site=0){
    Screen s{};
    if(!nativeMachine(game,m,p))return s;
    s.machine=m;
    s.slope=attitude(read<float>(m+layout.excavator.f.basis+4),read<float>(m+layout.excavator.f.basis+20),read<float>(m+layout.excavator.f.basis+36));
    s.alert=warning(s.slope.incline,prior.machine==m?prior.alert:Alert::Normal);
    s.hundredths=tonnes(carriedKg(site,coupled(m,p),p));
    return s;
}
// In the 504 x 768 texture, the native rule at y=96 separates the
// readings from the full-width switch rows. The chart owns the rest.
inline float chartTop(const Screen& s){return !s.largeHeader?100.f:s.rotatorFitted?184.f:144.f;}
constexpr Color white=rgb(0xecf0f4), label=rgb(0xa8b7c4), border=rgb(0x455566);
constexpr Color ice=rgb(0x73d7ff), amber=rgb(0xffc424), red=rgb(0xff5143);
constexpr Color perceptionGreen=rgb(0x48fa87),autoYellow=rgb(0xffdf34);
inline Color tone(Alert a){return a==Alert::Red?red:a==Alert::Amber?amber:ice;}
template<class Painter> void paint(Painter& p,int part,const Screen& s,const char* original){
    const bool big=s.largeHeader;
    if(part==0){
        p.text(original,126,big?18:12,big?32:22,224,label);
        p.text("TONNAGE",378,big?18:12,big?32:22,224,label);
        p.line({252,5},{252,big?89.f:60.f},border,2);
    }else if(part==1){
        char value[24]="--.-- t";
        if(s.hundredths>=0)snprintf(value,sizeof value,"%d.%02d t",s.hundredths/100,s.hundredths%100);
        p.text(original,126,big?63:43,big?54:42,228,white);
        p.text(value,378,big?63:43,big?54:42,228,ice);
        auto status=[&](float x,float y,bool on,bool automatic){
            p.text(automatic?"Auto":on?"On":"Off",x,y,big?40:26,big?110:65,
                   automatic?autoYellow:on?perceptionGreen:red);
        };
        if(big){
            p.text("Depth Perception",188,119,36,354,white);
            status(436,119,s.depthPerception,false);
            if(s.rotatorFitted){
                p.text("Lock Tilt & Turn",188,160,36,354,white);
                status(436,160,s.rotatorLocked,s.rotatorAuto);
            }
            p.line({14,chartTop(s)-2},{490,chartTop(s)-2},border,2);
        }else{
            // If a future build moves the diagram, stay inside its original header.
            p.line({14,66},{490,66},border,1.5f);
            if(s.rotatorFitted){
                p.text("Depth",92,81,24,154,label);
                status(211,81,s.depthPerception,false);
                p.text("Tilt Lock",344,81,24,154,label);
                status(463,81,s.rotatorLocked,s.rotatorAuto);
            }else{
                p.text("Depth Perception",215,81,24,258,label);
                status(389,81,s.depthPerception,false);
            }
        }
    }else if(part==2){
        Color c=tone(s.alert);
        auto name=s.alert==Alert::Red?"ROLLOVER":s.alert==Alert::Amber?"CAUTION":"INCLINE";
        p.text(name,103,724,33,182,s.alert==Alert::Normal?label:c);
        // Fixed level ticks and a live chassis line. Pitch moves the line
        // vertically. Roll rotates it. Keep both endpoints within the row.
        p.line({205,724},{219,724},label,3);
        p.line({285,724},{299,724},label,3);
        if(s.slope.incline>=0){
            const float r=clamp(s.slope.roll,-55,55)*rad;
            const Point d={cosf(r)*30,sinf(r)*23};
            const Point mid={252,724-clamp(s.slope.pitch*.24f,-5,5)};
            p.line(mid-d,mid+d,c,5);
            p.line(mid,mid+Point{d.y*.38f,-d.x*.36f},c,4);
        }
    }else{
        char value[24]="--.-";
        if(s.slope.incline>=0)snprintf(value,sizeof value,"%.1f",double(s.slope.incline));
        p.text(value,395,724,46,144,tone(s.alert));
        // Font-independent degree symbol.
        auto cx=395.f+.5f*p.lastWidth()+10;
        constexpr Point oct[]={{5,0},{3.54f,3.54f},{0,5},{-3.54f,3.54f},
                               {-5,0},{-3.54f,-3.54f},{0,-5},{3.54f,-3.54f}};
        Point center{cx,711};
        for(int i=0;i<8;i++)p.line(center+oct[i],center+oct[(i+1)%8],tone(s.alert),2.5f);
    }
}

// The stock mesh emits a contiguous suffix of three ranges. Only its first
// draw item displays a ring. Redirect the spare color to the hidden range.
constexpr char tag[]="dtg_depth_ring_2";
constexpr unsigned segments=32;
constexpr float radius=.16f;
constexpr Color ringColor=rgb(0xefe0a6),rimColor=rgb(0x040404);
struct Ring {
    // A closed profile gives a silhouette even when the eye is level with
    // the ring. Dark shoulders outline the paper face on light terrain.
    static constexpr unsigned bands=6,verts=segments*2*bands,indices=segments*6*bands;
    static constexpr float top=.020f,bottom=-.014f;
    Vertex v[verts*2+3]{};
    uint32_t idx[indices*2+3]{};
    Range ranges[3]{{0,10,0,indices,0},{0,10,indices*2,3,0},{0,10,indices,indices,0}};
    unsigned nv=verts*2+3,ni=indices*2+3,nr=3;
    constexpr Ring(){
        constexpr float inner=radius-.039f;
        constexpr float profile[bands+1][2]={{inner+.005f,top},{radius-.005f,top},
            {radius,top-.005f},{radius,bottom},{inner,bottom},{inner,top-.005f},{inner+.005f,top}};
        constexpr float normals[bands][2]={{0,1},{.707107f,.707107f},{1,0},{0,-1},{-1,0},{-.707107f,.707107f}};
        for(unsigned style=0;style<2;++style)for(unsigned j=0;j<bands;++j){
            float x=1,z=0;
            const auto color=style==0 && j==0?ringColor:rimColor;
            unsigned base=style*verts+j*segments*2;
            for(unsigned i=0;i<segments;i++){
                const unsigned a=base+i*2,b=base+(i+1)%segments*2;
                for(unsigned k=0;k<2;++k){
                    const float r=profile[j+k][0];
                    v[a+k]={{x*r,profile[j+k][1],z*r},
                            {x*normals[j][0],normals[j][1],z*normals[j][0]},color};
                }
                const unsigned at=style*indices+(j*segments+i)*6;
                idx[at]=a;idx[at+1]=b;idx[at+2]=a+1;
                idx[at+3]=a+1;idx[at+4]=b;idx[at+5]=b+1;
                float next=x*.9807852804f-z*.1950903220f;
                z=x*.1950903220f+z*.9807852804f;x=next;
            }
        }
        v[nv-3]={{0,0,0},{0,1,0},rimColor};
        v[nv-2]={{0,0,.0001f},{0,1,0},rimColor};
        v[nv-1]={{.0001f,0,0},{0,1,0},rimColor};
        idx[ni-3]=nv-3;idx[ni-2]=nv-2;idx[ni-1]=nv-1;
    }
};
inline constexpr Ring ring{};
inline bool mount(const Asset& a,Part& child){
    int base=a.find("base");
    if(base<0 || a.find(tag)>=0 || a.find("house")<0 || a.find("boom")<0 ||
       a.find("stick")<0 || a.find("coupler")<0 || a.find("bucket_link")<0)return false;
    child={};
    memcpy(child.name,tag,sizeof tag);
    child.parent=base;child.rotation.w=1;
    return true;
}
inline bool panel(const LiveMesh& mesh,unsigned& start){return suffix(mesh,start,tag,ring.nr);}
struct Target {
    uintptr_t machine=0,tool=0;
    Pose pose{};
    bool rock=false;
};
struct Anchor {
    uintptr_t machine=0;
    Position center{};
    float sx=0,sz=0;
    double gap=0;
    bool rock=false;
};
// The rim stays aligned with the surface, including at shallow viewing angles.
inline Target groundRing(const Anchor& a,uintptr_t tool){
    if(!a.machine || !tool || !(a.gap>0))return {};
    Target t{};
    t.machine=a.machine;t.tool=tool;t.rock=a.rock;
    const float sx=a.sx,sz=a.sz;
    const Vec up=Vec{-sx,1,-sz}*(1.f/sqrtf(1+sx*sx+sz*sz));
    const Vec across=Vec{1,sx,0}*(1.f/sqrtf(1+sx*sx));
    // Uniform scaling near contact keeps the uphill edge below the teeth.
    const float rise=radius*sqrtf(fmaxf(0.f,1.f-up.y*up.y))+Ring::top*up.y;
    const float size=float(fmin(1.,a.gap/(rise+.001f)));
    t.pose.x=across*size;
    t.pose.y=up*size;
    t.pose.z=across.cross(up)*size;
    t.pose.position[0]=a.center.x;
    t.pose.position[1]=a.center.y;
    t.pose.position[2]=a.center.z;
    return t;
}
struct Surface {
    Pile pile{};
    bool hidden=false;
    uintptr_t lastSite=0,lastMachine=0,lastTool=0;
    uint64_t next=0;
    float x=0,z=0,h=0,dx=0,dz=0;
    template<class Height> Anchor at(uintptr_t site,uintptr_t m,Position pos,float step,uint64_t now,Height height,uint32_t grains=0,bool cutting=false){
        if(!site || !m || !(step>=.20f && step<=1.f) ||
           !(fabs(pos.x)<1e6 && fabs(pos.y)<1e6 && fabs(pos.z)<1e6))return {};
        // An edge of the bucket can cut into a bank even when the center
        // tooth still has room below it. Refresh both caches after a cut.
        if(cutting){
            hidden=true;
            next=pile.next=0;
            return {};
        }
        float xx=float(pos.x),zz=float(pos.z);
        // Interpolate the four cell centres under the teeth. Re-use samples
        // while stationary, refreshing even if the excavator digs in place.
        float x0=(floorf(xx/step-.5f)+.5f)*step,z0=(floorf(zz/step-.5f)+.5f)*step;
        if(site!=lastSite || m!=lastMachine || now>=next || x0!=x || z0!=z){
            float a=height(x0,z0),b=height(x0+step,z0),c=height(x0,z0+step),d=height(x0+step,z0+step);
            if(!(fabsf(a)<1e6f && fabsf(b)<1e6f && fabsf(c)<1e6f && fabsf(d)<1e6f)){lastSite=0;return {};}
            h=a;dx=(b-a)/step;dz=(c-a)/step;twist=(d-b-c+a)/(step*step);
            x=x0;z=z0;lastSite=site;lastMachine=m;next=now+50;
        }
        float u=xx-x,v=zz-z,y=h+dx*u+dz*v+twist*u*v;
        float sx=clamp(dx+twist*v,-3,3),sz=clamp(dz+twist*u,-3,3);
        if(fabs(double(y)-pos.y)>200)return {};
        auto plane=pile.at(site,m,grains,xx,zz,step,now,{y,sx,sz,false});
        y=plane.y;sx=plane.sx;sz=plane.sz;
        // Always compare the current teeth with the surface, even between
        // cache refreshes. An extra 2 cm on lift prevents contact flicker.
        hidden=pos.y<=double(y)+(hidden ? .08 : .06);
        if(hidden)return {};
        const double center=double(y)+.025;
        return {m,{pos.x,center,pos.z},sx,sz,pos.y-center};
    }
    float twist=0;
};
inline bool place(Item& item,unsigned first,uintptr_t m,const Target& target){
    if(item.range==first+2){item.range=uint16_t(first+1);return false;}
    if(item.range!=first)return false;
    if(target.machine && m==target.machine){
        item.range=uint16_t(first+(target.rock?2:0));
        item.pose=target.pose;
        const float neutral[3]={1,1,1};
        memcpy(item.paint,neutral,sizeof neutral);
        return true;
    }
    item.range=uint16_t(first+1);
    return false;
}
}
