// Compile with -Isrc. Write an orthographic engineering preview to stdout.
// No game art or screenshots are required. Draw the in-game triangles in
// depth order with sample telemetry for the unloaded and dumping states.
#include "hauler_cab.hpp"
#include <cstdio>
#include <cassert>
#include <vector>
#include <algorithm>
using namespace bucket;
using namespace bucket::hauler;
struct Triangle { Vec points[3]; Color color; };
int main(){
    static Mesh mesh;
    static Item items[slots];
    Mount mt{};
    mt.unit=.001f;
    mt.roofDrop[0]=mt.roofDrop[1]=118;
    for(auto& p:mt.plane)p={{1,0,0},{0,1,0},{0,0,1},{}};
    assert(mesh.build(mt));
    Readout v{};
    v.kg=18400;v.volume=10.8f;v.free=5.2f;v.rate=3.2f;v.targetRate=3.5f;
    v.speed=36;v.tip=32;v.steer=39;v.turning=true;v.left=56;v.frontAxle=38;
    v.front=4.5f;v.rear=-18.9f;v.alert=excavator::Alert::Amber;
    v.km=12.76f;v.tonnes=145.2f;v.hourly=286;
    auto f=display(1,v);
    for(unsigned i=0;i<slots;i++){
        items[i].range=i;
        auto& p=items[i].pose;
        p.x.x=p.y.y=p.z.z=1;
    }
    ItemList list{items,items+slots,items+slots};
    assert(present(0,&list,0,mt,f));
    printf(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="1700" height="1120" viewBox="0 0 1700 1120">
<rect width="1700" height="1120" fill="#0c151f"/>
<g font-family="DejaVu Sans">
<text x="65" y="68" fill="#73d7ff" font-size="22" letter-spacing="4" font-weight="bold">DIRT TOWN GAUGES   /   2.8.1</text>
<text x="60" y="134" fill="#ecf0f4" font-size="56" font-weight="bold">Articulated hauler</text>
<text x="1630" text-anchor="end" y="128" fill="#a8b7c4" font-size="24">Instrument preview  ·  Sample readings</text>
<path d="M64 167H1636" stroke="#455566" stroke-width="2"/>
</g>)svg");
    const float x[]={302,820,1375,302,820},y[]={405,405,612,891,891},zoom[]={2.42f,2.42f,2.9f,2.36f,2.36f};
    for(unsigned k=0;k<Stations;k++){
        std::vector<Triangle> tris;
        for(unsigned i=0;i<slots;i++){
            auto& o=items[i];
            if((i<Stations?i:f.sprites[i-Stations].station)!=k || o.range==Hidden)continue;
            Range r=mesh.ranges[o.range];
            for(unsigned n=0;n<r.count;n+=3){
                Triangle t{};
                for(unsigned j=0;j<3;j++){
                    Vertex a=mesh.v[mesh.idx[r.first+n+j]];
                    Vec offset={float(o.pose.position[0]),float(o.pose.position[1]),float(o.pose.position[2])};
                    t.points[j]=(o.pose.dir(a.pos)+offset)*(1/mt.unit);
                    t.color=a.color;
                }
                if((t.points[1]-t.points[0]).cross(t.points[2]-t.points[0]).z<0)tris.push_back(t);
            }
        }
        std::stable_sort(tris.begin(),tris.end(),[](const Triangle& a,const Triangle& b){return a.points[0].z>b.points[0].z;});
        printf("<g transform='translate(%g %g) scale(%g)'>\n",x[k],y[k],zoom[k]);
        for(auto t:tris){
            auto c=t.color;
            unsigned code=((c&255)<<16)|(c&0xff00)|((c>>16)&255);
            printf("<polygon fill='#%06x' stroke='#%06x' stroke-width='.19' stroke-linejoin='round' points='",code,code);
            for(auto v:t.points)printf("%.3f,%.3f ",v.x,v.y);
            puts("'/>");
        }
        puts("</g>");
    }
    puts("</svg>");
}
