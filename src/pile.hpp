#pragma once
#include "blade.hpp"

namespace bucket::excavator {
// A local support plane for the existing GPU mesh. Never use the highest
// grain in the column alone: the load can hang directly over the tip.
struct Pile {
    static constexpr unsigned visitLimit=1536;
    static constexpr float footprint=.25f;   // 16 cm ring + clod and motion allowance
    static constexpr float skin=.085f;       // visible clods extend above their centres
    static constexpr float travel=.025f;
    static constexpr float gap=.28f;  // tolerate sparse clods on a rough or sloping rim
    struct Layer {
        float top,tilted;
    };
    struct Plane {
        float y=0,sx=0,sz=0;
        bool raised=false;
    };
    struct Column {
        // Index by height, not iteration order. Stop at the first gap
        // large enough to separate the pile from material in the air.
        Layer band[160]{};
        unsigned last=0;
        void add(const blade::Grain& g,float cx,float cz,const Plane& floor){
            if(!g.active || (g.flags&0x04000000u))return;
            float dx=g.p.x-cx,dz=g.p.z-cz;
            if(!(dx*dx+dz*dz<=footprint*footprint))return;
            float rise=g.p.y-floor.y;
            // Bias each level by 1 m to include clods on the downhill side.
            float key=rise+1.f;
            if(!(key>.01f && key<16.f))return;
            unsigned i=unsigned(key*10.f);
            if(i>=160)return;
            auto& row=band[i];
            if(key>row.top)row.top=key;
            float h=key-floor.sx*dx-floor.sz*dz;
            if(h>row.tilted)row.tilted=h;
            if(i>last)last=i;
        }
        Plane fit(Plane floor)const{
            if(!last)return floor;
            const float grade=sqrtf(floor.sx*floor.sx+floor.sz*floor.sz);
            float support=1.f+fminf(.15f,.16f*grade),top=0,tilted=0;
            for(unsigned i=0;i<=last && .1f*i<=support+gap;i++){
                auto layer=band[i];
                if(!layer.top || layer.top>support+gap)continue;
                support=fmaxf(support,layer.top);
                top=layer.top;
                tilted=fmaxf(tilted,layer.tilted);
            }
            // Choose the lower of a horizontal and terrain-aligned plane
            // that clears both the clods and the ground under the whole rim.
            const float lift=tilted-1.f+skin*sqrtf(1.f+grade*grade);
            if(!(lift>0))return floor;
            float flat=fmaxf(.16f*grade,top-1.f+skin);
            // Once the surface is a deep layer of loose dirt, the buried
            // terrain slope no longer represents the top of the pile.
            if(flat+.01f<lift || top-1.f>.16f*grade+skin)
                return {floor.y+flat,0,0,true};
            return {floor.y+lift,floor.sx,floor.sz,true};
        }
    };
    uintptr_t world=0,machine=0;
    uint64_t next=0,lastGood=0;
    float x=0,z=0,step=0,base=0;
    Plane cached{};
    unsigned visited=0;
    bool valid=false;
    // Read only cell lists intersecting the footprint. The default grid
    // uses nine cells regardless of how many grains exist in the world.
    bool scan(uintptr_t site,uint32_t offset,float cx,float cz,float spacing,Plane floor,Plane& out){
        visited=0;
        auto grains=read<blade::Span>(site+offset);
        unsigned count=0;
        if(!grains.size(sizeof(blade::Grain),4194304,count))return false;
        if(!count){out=floor;return true;}
        blade::Grid grid{};
        if(!grid.openAt(site,count,cx,cz))return false;
        Column data{};
        const int extent=spacing<footprint?2:1;
        constexpr int center=int(blade::Grid::side)/2;
        // Visit the most relevant cell first, then its neighbours.
        for(int r=0;r<=extent;r++)
          for(int j=-r;j<=r;++j)for(int i=-r;i<=r;++i){
            if(i>-r && i<r && j>-r && j<r)continue;
            const unsigned cell=(j+center)*blade::Grid::side+unsigned(i+center);
            int id=grid.head(cell);
            unsigned prev=count;
            while(id!=-1){
                unsigned index=unsigned(id);
                if(index>=prev)return false;
                // An unusually dense valid pile can fill the budget. Keep
                // the central sample instead of dropping to bare terrain.
                if(visited==visitLimit){out=data.fit(floor);return true;}
                prev=index;
                ++visited;
                data.add(read<blade::Grain>(grains.first+sizeof(blade::Grain)*index),cx,cz,floor);
                id=read<int>(grid.links.first+4ull*index);
            }
        }
        out=data.fit(floor);
        return true;
    }
    Plane at(uintptr_t site,uintptr_t m,uint32_t offset,float cx,float cz,float spacing,
             uint64_t now,Plane floor){
        if(!offset)return floor;
        float dx=cx-x,dz=cz-z;
        bool samePatch=site==world && m==machine && spacing==step &&
            dx*dx+dz*dz<=travel*travel && fabsf(base-floor.y)<.04f;
        if(!samePatch || now>=next){
            Plane result{};
            bool ok=scan(site,offset,cx,cz,spacing,floor,result);
            if(ok || !samePatch || !valid || now-lastGood>100){
                world=site;machine=m;x=cx;z=cz;step=spacing;base=floor.y;
                valid=ok;cached=ok?result:floor;lastGood=now;
                dx=dz=0;
            }
            next=now+(ok?50:16);
        }
        if(!valid || !cached.raised)return floor;
        Plane result=cached;
        result.y+=dx*result.sx+dz*result.sz;
        if(result.y<floor.y)return floor;
        return result;
    }
};
}
