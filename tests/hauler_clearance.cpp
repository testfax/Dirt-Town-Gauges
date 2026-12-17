// Project the real gauges onto simplified outlines measured in the driver's
// 2048 x 1152 and 1769 x 1297 views. The outline and the fitted cameras are test fixtures,
// never used in the mod. Run with --svg to inspect the central projection.
#include "hauler_cab.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <vector>
using namespace bucket;
using namespace bucket::hauler;
namespace {
struct Camera {
    float f,cx,cy,dx,dy,dz,pitch,yaw,roll;
    bool wide=false;
    Point project(Vec v)const{
        float x=dx-v.x,y=dy-v.y,z=dz+v.z;
        auto rotate=[](float& a,float& b,float angle){
            float c=cosf(angle*rad),s=sinf(angle*rad);
            float t=a*c-b*s;b=a*s+b*c;a=t;
        };
        rotate(y,z,pitch);rotate(z,x,yaw);rotate(x,y,roll);
        assert(z>1);return {cx+f*x/z,cy+f*y/z};
    }
};
// Latest cab projection, plus the earlier camera fits with variation
// in the original needle position. All distances use 250 units per dial pair.
constexpr Camera cameras[]={
    {685.95f,1020.61f,577.65f,1.88f,441.22f,663.25f,8.88f,-.26f,-.04f,true},
    {832.6f,975.3f,697.7f,3.2f,424.8f,645.3f,8.9f,.2f,0},
    {860.4f,992.2f,709.6f,-15.6f,419.5f,663.5f,8.9f,.6f,.1f},
    {913.5f,949.1f,815.9f,27.9f,353.6f,714.1f,10.f,0,0}
};
struct Triangle { Point p[3]; float depth; unsigned color; };
static Mesh mesh;
static Item items[slots];
void outline(){
    puts(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="2048" height="1152" viewBox="0 0 2048 1152">
<rect width="2048" height="1152" fill="#192a36"/>
<path fill="#35485a" d="M0 0H2048V206L1890 238L1516 319H526L144 244L0 208Z"/>
<path fill="#0e1d2a" d="M142 237L498 299H650L709 836L641 869L550 310L146 257Z M1890 231L1544 299H1399L1337 824L1402 860L1495 317L1880 253Z"/>
<path fill="#293949" d="M0 924L365 913L680 840L826 748H1210L1382 827L1651 904L1760 1152H0Z"/>
<path fill="#33495c" stroke="#69849b" stroke-width="3" d="M306 958L704 867L702 1152H374Z"/>
<path fill="#101e2b" d="M195 1004L345 916L466 916L409 1075L208 1082Z"/>
<path fill="#0f1e2b" stroke="#43576c" stroke-width="3" d="M415 127H619L650 218H543Z M1415 127H1625L1491 218H1398Z M621 96H1416L1378 263H662Z"/>
<path fill="#293e50" stroke="#425c70" stroke-width="3" d="M761 982L794 804L820 786H1219L1253 810L1281 994Z"/>
<rect x="1010" y="818" width="27" height="29" rx="3" fill="#ba5d25"/>
<rect x="1010" y="866" width="27" height="29" rx="3" fill="#c89838"/>
<g text-anchor="middle" font-family="DejaVu Sans">
<text x="1020" y="139" font-size="21" font-weight="bold" letter-spacing="4" fill="#73d7ff">DIRT TOWN GAUGES   /   2.8.1</text>
<text x="1020" y="191" font-size="36" font-weight="bold" fill="#ecf0f4">Articulated hauler</text>
<text x="1020" y="231" font-size="21" fill="#b7c4d1">Projected cab fit with sample readings</text>
</g>)svg");
}
void check(Camera cam,float depth,bool svg,int setting=0){
    Mount mt{};
    mt.unit=.001f;
    arrangeMounts(mt,{-1,0,0},{0,1,0},{0,0,1},depth);
    assert(mesh.build(mt));
    Readout v{};
    v.kg=18400;v.volume=10.8f;v.free=5.2f;v.rate=3.2f;v.targetRate=3.5f;
    v.speed=0;v.tip=32;v.steer=39;v.turning=true;v.left=56;v.frontAxle=38;
    v.front=4.5f;v.rear=-18.9f;v.alert=excavator::Alert::Amber;
    v.km=12.76f;v.tonnes=145.2f;v.hourly=286;
    if(setting){
        v.targetRate=setting%2?0.f:99.5f;v.speed=setting*10.f;v.tip=setting*7.f;
        v.turning=(setting%2)==0;v.alert=excavator::warning(setting*6.f,v.alert);
        v.front=-v.tip;v.rear=v.tip;
        v.left=setting==8?100:0;v.frontAxle=100-v.left;
    }
    auto f=display(1,v);
    for(unsigned j=0;j<slots;j++){
        items[j]={};items[j].range=j;
        auto& p=items[j].pose;p.x.x=p.y.y=p.z.z=1;
    }
    ItemList list{items,items+slots,items+slots};
    assert(present(0,&list,0,mt,f));
    if(svg)outline();
    // The two bottom bezel corners should parallel the observed seam.
    if(cam.wide){
        const auto& body=mt.plane[Body];
        float firstGap=0;
        for(int side:{-1,1}){
            Point edge=cam.project(body.point({side*89*mt.unit,142*mt.unit,-mt.unit})*(1/mt.unit));
            float gap=1028-.228f*edge.x-edge.y;
            assert(gap>2 && gap<11);
            if(side<0)firstGap=gap;else assert(fabsf(gap-firstGap)<3);
        }
        Point shoe=cam.project(body.point({0,161.5f*mt.unit,7*mt.unit})*(1/mt.unit));
        assert(shoe.y>1028-.228f*shoe.x);
    }
    for(unsigned k=0;k<Stations;k++){
        std::vector<Triangle> triangles;
        float xmin=2000,ymin=2000,xmax=0,ymax=0;
        for(unsigned i=0;i<slots;i++){
            auto& o=items[i];
            if((i<Stations?i:f.sprites[i-Stations].station)!=k || o.range==Hidden)continue;
            Range range=mesh.ranges[o.range];
            for(unsigned n=0;n<range.count;n+=3){
                Triangle t{};
                for(unsigned j=0;j<3;j++){
                    Vertex a=mesh.v[mesh.idx[range.first+n+j]];
                    const auto& p=o.pose;
                    Vec offset={float(p.position[0]),float(p.position[1]),float(p.position[2])};
                    Vec position=(p.dir(a.pos)+offset)*(1/mt.unit);
                    t.p[j]=cam.project(position);
                    t.color=a.color;
                    t.depth+=(position-mt.plane[k].t*(1/mt.unit)).dot(mt.plane[k].z);
                    // Exclude mounting brackets and the invisible rear of the housing.
                    if(i<Stations && a.pos.z>0)continue;
                    auto [x,y]=t.p[j];
                    xmin=fminf(x,xmin);xmax=fmaxf(x,xmax);ymin=fminf(y,ymin);ymax=fmaxf(y,ymax);
                    if(k==Body){
                        // The lower trim can meet the shelf. All readings must clear it.
                        float gap=cam.wide?1028.f-.228f*x-y:1176.f-.209f*x-y;
                        assert(gap>2);
                        // The retaining screws sit on the bezel below the data rows.
                        if(i>=Stations || a.pos.z < -.0039f)assert(gap>12);
                        if(cam.wide)assert(x>425 && x<667 && y>625 && y<925);
                        else assert(x < 558 && y>720);
                    }
                    if(k==Journey || k==Balance){
                        // The roof face must sit ahead of the old roof pads
                        // even at the corners that overlap a visor on screen.
                        assert(position.z < -109);
                        if(cam.wide){
                            assert(x>426 && x<1610 && y>140 && y<366);
                            assert(k==Journey?x<723:x>1307);
                        }else{
                            assert(x>80 && x<1735 && y>88 && y<410);
                            assert(k==Journey?x<650:x>1295);
                        }
                    }
                    if(k<=Roll && (i>=Stations || a.pos.z<-.0018f)){
                        // Same wheel exclusion areas as before for the closer
                        // view. The wider screenshot has its own hub and rim.
                        if(cam.wide){
                            assert(y<975 && (x-1019)*(x-1019)+(y-1063)*(y-1063)<362*362);
                            assert((x-1019)*(x-1019)+(y-977)*(y-977)>82*82);
                        }else{
                            assert(y<1169 && (x-981)*(x-981)+(y-1263)*(y-1263)<427*427);
                            assert((x-981)*(x-981)+(y-1179)*(y-1179)>110*110);
                        }
                    }
                }
                Point a=t.p[1]-t.p[0],b=t.p[2]-t.p[0];
                if(svg && a.x*b.y-a.y*b.x<0)triangles.push_back(t);
            }
        }
        if(cam.wide && k==Body)assert(xmax-xmin>190 && xmax-xmin<214 && ymax-ymin<284);
        if(!svg){
            if(depth==baseDepth && !setting)printf("station %u, x %.0f..%.0f, y %.0f..%.0f\n",k,xmin,xmax,ymin,ymax);
            continue;
        }
        std::stable_sort(triangles.begin(),triangles.end(),[](Triangle a,Triangle b){return a.depth>b.depth;});
        for(auto& t:triangles){
            unsigned c=t.color;
            unsigned code=((c&255)<<16)|(c&0xff00)|((c>>16)&255);
            printf("<polygon fill='#%06x' stroke='#%06x' stroke-width='.24' stroke-linejoin='round' points='",code,code);
            for(auto v:t.p)printf("%.2f,%.2f ",v.x,v.y);
            puts("'/>");
        }
    }
    if(svg)puts(R"svg(<circle cx="1019" cy="1063" r="379" stroke="#09121a" stroke-width="36" fill="none"/>
<path fill="#0b141e" d="M648 982H997L974 1013H647Z M1050 996L1392 965L1395 1010L1080 1044Z"/>
<circle cx="1019" cy="977" r="78" fill="#0a1119" stroke="#202e3c" stroke-width="7"/>
</svg>)svg");
}
}
int main(int argc,char** argv){
    if(argc==2 && !strcmp(argv[1],"--svg")){check(cameras[0],baseDepth,true);return 0;}
    for(auto cam:cameras)for(int i=0;i<=4;i++)for(int s=0;s<=8;s++)
        check(cam,baseDepth+(maximumDepth-baseDepth)*i/4,false,s);
    puts("PASS. Roof height, visor depth, dash alignment and wheel clearance in 20 fitted cases with nine readings each.");
}
