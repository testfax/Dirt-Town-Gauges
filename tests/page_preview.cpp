// Example values drawn by the same paintPage function as the cab.
#include "excavator_page.hpp"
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
    void rect(float x,float y,float right,float bottom,Color c){
        printf("<rect x='%g' y='%g' width='%g' height='%g' fill='#%06x'/>\n",x,y,right-x,bottom-y,hex(c));
    }
};
int main(){
    puts("<svg xmlns='http://www.w3.org/2000/svg' width='504' height='768' viewBox='0 0 504 768' font-family='DejaVu Sans Mono,monospace' font-weight='bold' text-anchor='middle'>");
    puts("<title>Excavator page two with example readings and the bucket floor touching soil</title>");
    Preview p;
    Screen s{};
    s.slope={4.6f,3.9f,2.4f};
    Readings sample{1,{91,86,83},{96,78,88,54,100,89}};
    paintPage(p,sample,s);
    p.rect(0,754,504,768,rgb(0x152332));
    puts("</svg>");
}
