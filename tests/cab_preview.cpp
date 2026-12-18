// Render the same screen geometry as the DLL with synthetic telemetry.
// Build with C++17 and -Isrc. Redirect stdout to an SVG file.
#include "script_screen.hpp"
#include <cstdio>
using namespace bucket;
int main(){
    using namespace cabcopy;
    static hauler::Mesh g{};
    if(!build(g))return 1;
    puts("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1120 908' width='1120' height='908'><rect width='1120' height='908' fill='#0b1017'/>");
    puts("<g font-family='sans-serif' fill='#ebeff6'><text x='36' y='43' font-size='25' font-weight='bold'>Liebherr R 9350</text><text x='1080' y='42' text-anchor='end' fill='#99b8cb' font-size='18'>DirtTownGauges 1.1.1  /  Offline sample readings</text></g>");
    Rig rig{};Mount mt{};Display d{};
    for(int i=0;i<Parts;i++){rig.pose[i].x.x=1;rig.pose[i].y.y=1;rig.pose[i].z.z=1;}
    rig.seen=31;rig.pose[House].position[1]=2.34;rig.pose[BoomPart].position[1]=4.21;
    rig.pose[StickPart].position[1]=10.4;rig.pose[StickPart].position[2]=9;
    rig.pose[ToolPart].position[1]=3.729;rig.pose[ToolPart].position[2]=10;
    rig.pose[ToolPart].y={0,-.52678f,.85f};rig.pose[ToolPart].z={0,-.85f,-.52678f};
    mt.r9350=true;mt.tip={0,-1.27f,3.88f};d.depthValid=true;d.depth=1.10f;
    d.cab.hundredths=1352;d.cab.slope={7.5f,7,2};d.cab.depthPerception=true;
    d.readings={1,{88,92,-1},{95,73,88,52,-1,83}};
    for(int j=0;j<2;j++){
        d.second=j==1;Page p{};p.draw(d,rig,mt);
        printf("<g transform='translate(%d 92)'>\n",34+j*548);
        for(unsigned i=0;i<p.count;i++){
            auto s=p.commands[i];auto r=g.ranges[s.shape];
            for(unsigned k=0;k<r.count;k+=3){
                auto a=g.v[g.idx[r.first+k]].color;
                unsigned color=(a&255)*65536+(a&65280)+((a>>16)&255);
                printf("<path fill='#%06x' stroke='#%06x' stroke-width='.25' d='M",color,color);
                for(int t=0;t<3;t++){
                    auto v=g.v[g.idx[r.first+k+t]].pos;
                    float x=v.x/pixel*s.w/20,y=v.y/pixel*s.h/20;
                    printf("%.2f %.2f ",s.x+x*s.c-y*s.s,s.y+x*s.s+y*s.c);
                }
                puts("Z'/>");
            }
        }
        puts("</g>");
    }
    puts("</svg>");
}
