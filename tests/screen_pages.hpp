#pragma once
// Isolated, synthetic site. No game or renderer is required.
namespace pageTest {
unsigned queries=0,rectangles=0;

const void* cell(uintptr_t field,uint32_t index){
    assert(field==scene+0x3990 && index<64*64);
    ++queries;
    alignas(8) static uint16_t data[16]{};
    const int x=index%64,z=index/64;
    // Tracks at x=6,10. Rear z=20 and floor z=23. The forbidden
    // tooth line is z=28. Rolling onto the back maps its middle to z=18.
    assert(z!=28 || x<16);
    int value=x==10?91:x==6?86:78;
    if(x>=16)assert(z!=18 && z!=20); // No cells sampled from the curved shell.
    if(x==22)value=0;
    data[4]=uint16_t(value*65535/100);
    return data;
}
void fill(void*,const Point* a,const Point* b,Color,float,int){
    assert(a->x>=0 && a->y>=0 && a->x<b->x && a->y<b->y && b->x<=504 && b->y<=754);
    if(a->y==166)assert(a->x==12 && b->x==492 && b->y==268);
    ++rectangles;
}
const char *expectedFloor=nullptr;
unsigned labelsSeen=0,valuesSeen=0;
void inspect(void* list,void* font,float size,const Point* pos,Color color,
             const char* str,const char* end,float wrap,const void* clip){
    add(list,font,size,pos,color,str,end,wrap,clip);
    if(pos->y<160 || pos->y>260)return;
    assert(fabsf(pos->x+.29f*size*strlen(str)-252.f)<=.51f);
    if(pos->y<200){
        assert(!strcmp(str,"BUCKET FLOOR"));
        ++labelsSeen;
    }else{
        assert(expectedFloor && !strcmp(str,expectedFloor));
        assert(color==(!strcmp(str,"-.-")?label:ice));
        ++valuesSeen;
    }
}
void stability(){
    using bucket::excavator::FloorReadout;
    FloorReadout f{},b{};
    // Single and double taps on lift cannot flash a number. Repeated
    // callbacks at the same simulation step add no extra evidence.
    assert(f.update(22,1,0)==-1 && f.update(22,1,1)==-1 && f.update(22,1,2)==-1);
    assert(f.update(-1,2,17)==-1);
    assert(f.update(91,3,33)==-1 && f.update(91,4,50)==-1 && f.update(-1,5,67)==-1);
    assert(f.update(80,6,83)==-1 && f.update(22,7,100)==-1 && f.update(80,8,117)==80);
    assert(b.update(0,6,83)==-1 && b.update(0,7,100)==-1 && b.update(0,8,117)==0);
    for(unsigned t=9;t<=13;++t){
        assert(f.update(t==13?24:81,t,117+(t-8)*16)==80);
        assert(b.update(100,t,117+(t-8)*16)==0);
    }
    assert(f.update(82,14,217)==81 && b.update(100,14,217)==100);
    assert(f.update(-1,14,217)==-1 && b.shown==100);
    assert(f.update(0,15,234)==-1 && f.update(0,16,250)==-1 && f.update(0,17,267)==0);
    assert(f.update(100,31,500)==-1 && b.update(-1,31,500)==-1);
    puts("PASS. Floor median, brief touches, duplicate ticks, step response, immediate lift and restart.");
}
void run(){
    using namespace bucket::excavator;
    stability();
    for(int i=0;i<=100;++i){
        assert(percent(i*.01f)==i || i==60 || i==80);
        assert(percent(i/100.f)==i);
        assert(hydraulicColor(i)==(i<60?red:i<80?autoYellow:perceptionGreen));
    }
    assert(percent(-1)==-1 && percent(NAN)==-1 && percent(1.5f)==-1 && hydraulicColor(-1)==label);
    assert(percent(.79999f)==79 && percent(.59999f)==59);
    assert(percent(nextafterf(.8f,0.f))==79 && percent(nextafterf(.6f,0.f))==59);
    const auto original=layout.excavator;
    auto& p=layout.excavator;
    auto& pg=p.page;
    pg={uint32_t(uintptr_t(fill)-game),0x19b0,0xa0,0x1a18,0x104,0xa48,0x3990,
        uint32_t(uintptr_t(cell)-game),0x3a64,0x3a44,0x3a54,0xf8};
    pg.body=0x1000;pg.contacts=0x5908;pg.fields=0x4a70;
    assert(game+pg.cell==uintptr_t(cell) && game+pg.rect==uintptr_t(fill));
    put(scene,pg.size,64u);put(scene,pg.size+4,64u);
    put(scene,pg.origin,0);put(scene,pg.origin+4,0);put(scene,pg.step,.25f);
    put(m,p.f.basis,Vec{1,0,0});
    Pose rollers[14]{};
    for(int i=0;i<14;++i){
        auto& pt=rollers[i].position;
        pt[0]=i%2?2.50:1.50;pt[2]=i/2+1;
    }
    auto span=[](void* data,size_t bytes){
        auto b=uintptr_t(data);return blade::Span{b,b+bytes,b+bytes};
    };
    put(m,pg.poses,span(rollers,sizeof rollers));
    alignas(8) uint8_t spec[0x1400]{},pump[0x110]{};
    const auto g=uintptr_t(spec);
    put(tool,p.f.spec,g);
    float shape[][2]={{0,0},{0,1},{1.5f,1},{2,1}};
    put(g,pg.profile,span(shape,sizeof shape));
    put(g,p.f.width,1.f);put(g,p.f.width+8,0.f);put(g,p.f.width+12,2.f);
    Pose pose{};pose.x={1,0,0};pose.y={0,1,0};pose.z={0,0,1};
    pose.position[0]=pose.position[2]=5;
    put(tool,p.f.pose,pose);put(m,p.tool,tool);
    using Contact=SoilGrid::Contact;
    constexpr uint32_t body=0x800014,soil=0x800020;
    put(tool,pg.body,body);
    uint8_t fields[48];memset(fields,255,sizeof fields);
    fields[32]=0;fields[33]=1;
    put(scene,pg.fields,span(fields,sizeof fields));
    Contact floor{},back{};
    floor.body=body;floor.other=UINT32_MAX;floor.impulse=1;
    floor.point={5,0,5.75};floor.normal={0,1,0};
    back.body=body;back.other=soil;back.impulse=5;
    back.point={5,.5,5};back.normal={0,.6f,.8f};
    Contact hits[4]={floor,back};
    put(scene,pg.contacts,span(hits,sizeof hits));
    const float ram[5]={.79f,.8f,.59f,.6f,1.f};
    memcpy((void*)(m+pg.ram),ram,sizeof ram);
    put(m,pg.pump,uintptr_t(pump));put(uintptr_t(pump),pg.flow,.95f);
    digger::markerReady=false;digger::pagesReady=true;
    for(unsigned j=0;j<10000;++j){now+=16;digger::tick(scene);}
    assert(!queries && !digger::pageLive.machine);
    const auto clockField=layout.siteTick;
    layout.siteTick=0x24000;
    unsigned tick=10;
    put(scene,layout.siteTick,tick);
    actions[9].value=true;digger::tick(scene);
    auto& r=digger::pageLive;
    assert(r.machine==m && r.soil[0]==91 && r.soil[1]==86);
    assert(digger::pageTickData.soil[BucketFloor]==78);
    for(int i=0;i<4;++i)digger::tick(scene);
    assert(r.soil[BucketFloor]==-1 && queries==15);
    put(scene,layout.siteTick,++tick);now+=17;digger::tick(scene);
    assert(r.soil[BucketFloor]==-1 && queries==15);
    put(scene,layout.siteTick,++tick);now+=17;digger::tick(scene);
    assert(r.soil[BucketFloor]==78 && queries==15);
    const int expected[]={60,79,80,59,100,95};
    for(unsigned i=0;i<6;++i)assert(r.hydraulic[i]==expected[i]);
    for(unsigned i=34;i<99;++i){++now;digger::tick(scene);}
    assert(queries==15);
    ++now;digger::tick(scene);assert(queries==30);
    assert(digger::identify(scene,m)==m && digger::pageCab.machine==m);
    Point pos{};int initial=texts;
    for(auto fun:{digger::text<0>,digger::text<1>,digger::text<2>})
        fun((void*)1,(void*)2,24,&pos,0,"DEPTH",nullptr,0,nullptr);
    assert(!rectangles && texts==initial);
    digger::text<3>((void*)1,(void*)2,24,&pos,0,"TEST",nullptr,0,nullptr);
    assert(rectangles==18 && texts==initial+24);
    auto draw=[&](const char* floorText){
        auto originalText=digger::oldText[3];digger::oldText[3]=(void*)inspect;
        expectedFloor=floorText;labelsSeen=valuesSeen=0;
        digger::identify(scene,m);
        unsigned before=rectangles;int words=texts;
        digger::text<3>((void*)1,(void*)2,24,&pos,0,"TEST",nullptr,0,nullptr);
        digger::oldText[3]=originalText;
        assert(rectangles==before+18 && texts==words+24 && labelsSeen==1 && valuesSeen==1);
    };
    // Removing floor support clears the reading immediately, even when
    // the curved shell is still loaded on two different terrain cells.
    draw("78%");
    hits[0]={};hits[2]=back;hits[2].point.x=5.25;
    auto step=[&](unsigned ms){
        put(scene,layout.siteTick,++tick);now+=ms;digger::tick(scene);
    };
    for(unsigned j=0;j<3;++j){
        step(16);draw("-.-");assert(queries==30);
    }
    hits[0]=floor;
    step(16);draw("-.-");step(16);draw("-.-");step(16);draw("78%");
    assert(queries==30);
    hits[0]=hits[1]=hits[2]={};step(1);draw("-.-");
    // Pick up a new press from idle without another track or ram poll.
    put(scene,layout.siteTick,tick+=12);now+=200;digger::tick(scene);
    const unsigned idle=queries;
    hits[0]=floor;
    step(16);assert(queries==idle);
    step(17);assert(queries==idle+1);
    step(17);draw("-.-");step(17);draw("78%");
    hits[0]={};step(16);draw("-.-");assert(queries==idle+1);
    puts("PASS. Centered full-width floor tile, immediate lift, idle detection and zero reads from rear-only contacts.");
    // Simulate a site restart without a discovered clock. A clock
    // rollback clears the saved page before we reopen it.
    put(scene,layout.siteTick,0u);
    layout.siteTick=0;
    digger::tick(scene);assert(!r.machine);
    actions[9].value=true;
    auto check=[&](int flat,unsigned expectedQueries=0){
        unsigned before=queries;
        now+=100;digger::tick(scene);
        if(expectedQueries)assert(queries==before+expectedQueries);
        assert(digger::pageTickData.soil[BucketFloor]==flat);
        if(flat<0)assert(r.soil[BucketFloor]==-1);
        else for(unsigned j=0;j<6;++j){now+=17;digger::tick(scene);}
        assert(r.soil[BucketFloor]==flat && r.soil[0]==91 && r.soil[1]==86);
        assert(r.hydraulic[0]==60 && r.hydraulic[5]==95);
    };
    check(-1,14); // only track cells
    hits[0]=floor;check(78);draw("78%");
    hits[0].point.z=7;check(-1); // teeth
    hits[0].point.z=6.85;check(-1); // cutting edge
    hits[0]=floor;hits[0].point.x=6.01;check(-1); // side
    hits[0]=floor;hits[0].point.y=.40;check(-1); // inside the scoop
    hits[0]=floor;hits[0].body=20;check(-1); // stale generation
    hits[0]=floor;hits[0].impulse=0;check(-1); // candidate with no load
    hits[0]=floor;hits[0].ignored=1;check(-1);
    hits[0]=floor;hits[0].normal={1,0,0};check(-1);
    hits[0]=floor;hits[0].point.x=NAN;check(-1);
    hits[0]=floor;hits[0].other=soil+1;check(-1); // another layer
    hits[0].other=soil+2;check(-1); // another body
    hits[0].other=soil+99;check(-1);
    hits[0].other=soil;check(78);
    pg.fields=0;check(-1);
    hits[0]=floor;check(78);pg.fields=0x4a70;
    pg.contacts=0;check(-1);pg.contacts=0x5908;
    pg.body=0;check(-1);pg.body=0x1000;
    hits[0].point.x=5.5;check(0);draw("0%"); // zero is valid
    hits[1]=floor;hits[2]=floor;hits[3]=back;
    check(39,16); // one vote per cell
    hits[0]=floor;hits[1]=back;hits[2]=hits[3]={};
    check(78);draw("78%");
    pose.position[1]=3;put(tool,p.f.pose,pose);++now;digger::tick(scene);
    assert(r.soil[BucketFloor]==-1);draw("-.-");
    pose.position[1]=0;put(tool,p.f.pose,pose);
    put(scene,pg.contacts,blade::Span{});check(-1);
    put(scene,pg.contacts,span(hits,sizeof hits-1));check(-1);
    put(scene,pg.contacts,span(hits,sizeof hits));check(78);
    puts("PASS. Floor-only sampling, unloaded and invalid contacts, teeth, sides, raised, soil fields, valid 0%, exact contact cells and fixed tile with -.- placeholder.");
    for(const char* name:{"excavator_own_bucket","excavator_bucket","planing_bucket","rock_bucket","wide_scoop"}){
        put(tool,8,blade::Path{name,strlen(name)});now+=100;digger::tick(scene);
        assert(r.soil[BucketFloor]==78);
    }
    // Synthetic steep floor based on the final planing pass. The same
    // contact is deep inside the flat plate but near the lip in local Z.
    {
        const auto savedPose=pose;
        float plane[][2]={{-.03f,0},{-.05f,.45f},{-.05f,.75f},{-.015f,1.31f},
            {.25f,1.53f},{.63f,1.55f},{1.05f,1.14f},{1.20f,.50f},{1.32f,0}};
        put(g,pg.profile,span(plane,sizeof plane));
        put(g,p.f.width,1.125f);put(g,p.f.width+8,-.03f);put(g,p.f.width+12,1.32f);
        pose.y={0,.6f,.8f};pose.z={0,-.8f,.6f};
        pose.position[1]=2;pose.position[2]=8;
        put(tool,p.f.pose,pose);
        auto place=[&](float drop,float x=0.f){
            const Vec v=pose.dir({x,-drop,1.32f-.237f*drop});
            hits[0]=floor;hits[0].other=soil;
            hits[0].point={5.+v.x,2.+v.y,8.+v.z};
            hits[0].normal=pose.dir({0,.23f,-.97319f});
        };
        auto name=[&](const char* id){
            put(tool,layout.stock.classSource,ItemId{id,strlen(id)});
        };
        hits[1]={};place(.48f);
        for(auto id:{"rock_bucket","excavator_own_bucket","custom_planing_bucket","delivered_planing_bucket_9a"}){
            name(id);check(-1,14);
        }
        for(auto id:{"planing_bucket","delivered_planing_bucket","delivered_planing_bucket_12"}){
            name(id);place(.04f);check(-1,14); // cutting edge
            place(.55f,1.19f);check(-1,14); // outside the steel
            place(.55f);hits[0].impulse=0;check(-1,14);
            // A four-tick touch followed by a lift must never flash.
            place(.55f);
            for(unsigned j=0;j<4;++j){
                now+=j?17:100;digger::tick(scene);draw("-.-");
            }
            hits[0]={};now+=17;digger::tick(scene);draw("-.-");
            // Check every displayed tick, including the five-tick entry.
            for(unsigned j=0;j<57;++j){
                place(.14f+.1f*(j%10));
                now+=j?17:100;digger::tick(scene);
                assert(digger::pageTickData.soil[BucketFloor]==78);
                assert(r.soil[BucketFloor]==(j<4?-1:78));
            }
            draw("78%");
            hits[0]={};++now;digger::tick(scene);draw("-.-");
        }
        // Explicit plate instead of the generated floor, same edge rule.
        ToolBox plate{{0,.57f,1.185f},{1.125f,.04f,.586f},76.68f};
        pg.boxes=0xa60;put(g,pg.boxes,span(&plate,sizeof plate));
        place(.30f);check(78);place(.04f);check(-1,14);
        put(g,pg.boxes,blade::Span{});pg.boxes=0;
        name("excavator_own_bucket");
        pose=savedPose;put(tool,p.f.pose,pose);
        put(g,p.f.width,1.f);put(g,p.f.width+8,0.f);put(g,p.f.width+12,2.f);
        put(g,pg.profile,span(shape,sizeof shape));
        puts("PASS. Planing floor stays visible through 57 moving contacts, rejects lip, sides and unloaded hits, clears on lift.");
    }
    // A curved back is represented by chords between collision anchors.
    // At a shallow angle the previous 45-degree rule returned Floor.
    pg.shellWidth=0xa0c;pg.inset=0xa08;pg.boxes=0xa60;
    put(g,pg.shellWidth,2.4f);put(g,pg.inset,.1f);
    float curve[][2]={{.12f,0},{-.16f,.26f},{0,.5f},{.08f,.72f},
                      {.4f,.84f},{.8f,1.f},{1.2f,1.f},{1.5f,1.f},{2.f,1.f}};
    put(g,pg.profile,span(curve,sizeof curve));
    hits[0]={};hits[1]=back;
    hits[1].point={5.0,.08,5.6};hits[1].normal={0,.96f,.28f};
    check(-1,14);draw("-.-");
    // Roll along the last centimetres of the back while the soil normal
    // varies. The neighbouring floor endpoint must not take these hits.
    for(int j=0;j<30;++j){
        const double d=.006+.001*(j%13);
        hits[1].point={5,d*.4,5.8-d};
        const float z=j%2?.04f:.29f;
        hits[1].normal={0,sqrtf(1-z*z),z};
        now+=17;digger::tick(scene);
        assert(r.soil[BucketFloor]==-1 && digger::pageTickData.soil[BucketFloor]==-1);
    }
    hits[1].point={5,0,5.815};hits[1].normal={0,1,0};
    check(78);draw("78%");
    puts("PASS. No floor reading on the curved heel until the flat underside contacts soil.");
    // The first chord skips the recess at index 1. Its contact lies
    // well outside the old 9 cm test against the visual curve.
    hits[1].point={6.05,.75,5.06};hits[1].normal={0,0,1};
    check(-1,14);draw("-.-");
    hits[1].point.x=6.14;check(-1);
    hits[1].point.x=5;hits[1].impulse=0;check(-1);
    // Explicit rear and floor boxes may sit away from the visual shell.
    put(g,pg.profile,span(shape,sizeof shape));
    ToolBox plates[]={{{0,.5f,.18f},{1.f,.5f,.04f},0},
                      {{0,1,.8f},{1.f,.04f,.62f},0}};
    put(g,pg.boxes,span(plates,sizeof plates));
    hits[1]=back;hits[1].point.z=5.14;check(-1,14);
    hits[0]=floor;check(78);
    hits[1].point.z=5;check(78);
    put(g,pg.boxes,blade::Span{});
    hits[1]=back;
    puts("PASS. Curved back, shallow heel, configured plates, side limits and rear-only contact.");
    // Reverse the local Z axis and shell together. Its footprint is unchanged.
    for(auto& q:shape)q[0]=-q[0];
    put(g,p.f.width+12,-2.f);
    pose.x={-1,0,0};pose.z={0,0,-1};
    put(tool,p.f.pose,pose);check(78);
    for(auto& q:shape)q[0]=-q[0];
    put(g,p.f.width+12,2.f);
    pose.position[0]=-20;
    put(tool,p.f.pose,pose);now+=100;digger::tick(scene);
    assert(r.soil[BucketFloor]==-1 && r.soil[0]==91);
    pose.position[0]=5;pose.x={1,0,0};
    pose.y={0,0,-1};pose.z={0,1,0};
    hits[0]={};hits[1].point={5,0,4.5};hits[1].normal={0,1,0};
    put(tool,p.f.pose,pose);check(-1,14);draw("-.-");
    // Restore a genuine floor press for tool and page transition tests.
    pose.y={0,1,0};pose.z={0,0,1};put(tool,p.f.pose,pose);
    hits[0]=floor;hits[1]={};check(78);draw("78%");
    put(g,p.f.claw,uint8_t(1));now+=100;digger::tick(scene);draw("-.-");
    assert(r.soil[BucketFloor]==-1);
    put(g,p.f.claw,uint8_t(0));put(g,p.f.hammer,uint8_t(1));now+=100;digger::tick(scene);
    assert(r.soil[BucketFloor]==-1);
    put(g,p.f.hammer,uint8_t(0));put(g,pg.profile,blade::Span{});now+=100;digger::tick(scene);
    assert(r.soil[BucketFloor]==-1 && r.soil[1]==86 && r.hydraulic[5]==95);
    put(g,pg.profile,span(shape,sizeof shape));check(78);
    actions[8].value=true;digger::tick(scene);assert(!r.machine);
    actions[9].value=true;digger::tick(scene);draw("-.-");
    now+=17;digger::tick(scene);draw("-.-");
    now+=17;digger::tick(scene);draw("78%");
    put(m,p.tool,uintptr_t(0));digger::tick(scene);assert(r.soil[BucketFloor]==-1);
    put(m,p.tool,tool);digger::tick(scene);draw("-.-");
    put(m,p.tool,uintptr_t(0));digger::tick(scene);
    put(m,pg.remote,uint8_t(1));now+=100;digger::tick(scene);
    for(auto v:r.hydraulic)assert(v==-1);
    put(m,pg.remote,uint8_t(0));put(m,pg.pump,uintptr_t(0));now+=100;digger::tick(scene);
    assert(r.hydraulic[Pump]==-1 && r.hydraulic[Boom]==79);
    actions[8].value=actions[9].value=true;digger::tick(scene);assert(r.machine==m);
    ml->current=0;digger::tick(scene);assert(!r.machine);
    ml->current=m;digger::tick(scene);assert(r.machine==m);
    actions[8].value=true;digger::tick(scene);assert(!r.machine);
    unsigned end=queries;
    for(unsigned i=0;i<10000;++i){now+=16;digger::tick(scene);}
    assert(queries==end);
    actions[8].value=true;digger::tick(scene);assert(r.machine==m);
    actions[9].value=true;digger::tick(scene);assert(!r.machine);
    put(tool,p.f.spec,uintptr_t(0));put(m,p.tool,tool);put(m,pg.poses,blade::Span{});
    put(scene,pg.contacts,blade::Span{});put(scene,pg.fields,blade::Span{});
    layout.siteTick=clockField;layout.excavator=original;digger::markerReady=true;digger::pagesReady=false;
    puts("PASS. Page rotation, cab drawing, 100 ms budget, roller sides, bucket floor, exclusion of teeth, hydraulics and invalid readings.");
}
}
