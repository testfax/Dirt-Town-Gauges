// Build with -Isrc. Write an offline preview of the two header passes.
// The game measures its own font. This reference uses a fixed-width font.
#include "excavator.hpp"
#include <cstdio>
#include <cstring>
using namespace bucket;
using namespace bucket::excavator;
struct Preview {
    static unsigned hex(Color c){return rgb(c&0xffffff)&0xffffff;}
    float width=0;
    float lastWidth()const{return width;}
    void text(const char* str,float x,float y,float size,float limit,Color c){
        float ems=float(strlen(str))*.602f;
        size=fminf(size,floorf(limit/ems));
        width=ems*size;
        printf("<text x='%g' y='%g' fill='#%06x' font-size='%g'>",x,y+size*.34f,hex(c),size);
        for(auto p=str;*p;++p){
            if(*p=='&')fputs("&amp;",stdout);
            else putchar(*p);
        }
        puts("</text>");
    }
    void line(Point a,Point b,Color c,float w){
        printf("<line x1='%g' y1='%g' x2='%g' y2='%g' stroke='#%06x' stroke-width='%g'/>\n",a.x,a.y,b.x,b.y,hex(c),w);
    }
};
int main(){
    puts("<svg xmlns='http://www.w3.org/2000/svg' width='504' height='576' viewBox='0 0 504 576' font-family='DejaVu Sans Mono,monospace' font-weight='bold' text-anchor='middle'>");
    puts("<title>Excavator header with the tiltrotator fitted. Grade Hold Auto, manual lock On and Off.</title>");
    Preview p;
    for(int i=0;i<3;i++){
        Screen s{};
        s.hundredths=528;s.rotatorFitted=true;
        s.depthPerception=i!=1;s.rotatorLocked=i!=2;s.rotatorAuto=i==0;
        printf("<g transform='translate(0 %d)'><rect width='504' height='184' rx='6' fill='#0c1421'/><g>\n",i*196);
        p.line({0,96},{504,96},border,3);
        paint(p,0,s,"DEPTH");paint(p,1,s,"+0.27");
        puts("</g></g>");
    }
    puts("</svg>");
}
