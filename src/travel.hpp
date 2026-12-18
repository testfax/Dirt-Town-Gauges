#pragma once
#include <stdio.h>
#include "controls.hpp"
namespace bucket::travel {
using namespace controls;
enum Row { Drive,Turn,Depth,Prev,Next,Rows };
constexpr const SwitchSpec* buttons[]={&depthSpec,&previousPageSpec,&nextPageSpec};
struct Channels {int owner;float lever[32];};
static_assert(sizeof(Channels)==132);
inline float limit(float v){return v>1?1:v< -1?-1:v;}
inline bool exact(const char* list,const char* id){
    if(!list || !id || !*id)return false;
    while(*list){
        list+=strspn(list," ,\t");
        auto n=strcspn(list,", \t");
        if(n==strlen(id) && !memcmp(list,id,n))return true;
        list+=n;
    }
    return false;
}
inline bool stock(Registry& r,size_t count){
    const auto& k=layout.keys;
    if(!k.excavatorMask || !k.travel || !k.steer)return false;
    auto a=locate(r.rows,count,"excavator.travel");
    auto b=locate(r.rows,count,"excavator.travel_steer");
    auto valid=[&](int i,int axis){
        if(i<0)return false;
        auto& c=r.rows.first[i];
        return c.owner==-1 && c.scope==k.excavatorScope && c.kind==2 && c.axis==axis &&
            (!c.machines || c.machines==k.excavatorMask) && c.section && !strcmp(c.section,"TRAVEL");
    };
    if(!valid(a,k.travel) || !valid(b,k.steer))return false;
    // Reuse both built-in axes and their saved HID assignments.
    r.rows.first[a].machines=r.rows.first[b].machines=k.excavatorMask;
    r.rows.first[b].title="Travel Steer";
    return true;
}
struct Model {
    char id[96]{},names[Rows][144]{};
    Definition def[Rows]{};
    Text key[3]{};
    int owner=-1,left=-1,right=-1,index[Rows]{};
    // Free channels of this owner, reserved so the game's normal
    // gathering pass handles HID calibration, overrides and inversion.
    int combined[2]{-1,-1};
    unsigned held=0,pending=0;
    int boom=-1,gradeRow=-1,stockHeld=-1;
    char gradeId[144]{};
    Definition gradeDef{};
    // Publish a short-lived request in thousandths of boom travel. Only
    // the seated owner's input callback consumes this command.
    int assist=0;
    unsigned momentary=0;
    unsigned gradeDown=0;
    void resetGrade(){
        __atomic_store_n(&assist,0,__ATOMIC_RELEASE);
        __atomic_store_n(&gradeDown,0u,__ATOMIC_RELEASE);
        __atomic_store_n(&momentary,0u,__ATOMIC_RELEASE);
    }
    void addGrade(Registry* r,Alloc alloc,Free release,Bindings* b){
        gradeRow=stockHeld=-1;
        if(boom<0 || strcmp(id,"liebherr_r9350") || !layout.native.parse)return;
        const size_t size=size_t(r->rows.end-r->rows.first);
        int source=locate(r->rows,size,"excavator.hold_grade_held");
        if(source<0)return;
        Control c=r->rows.first[source];
        if(c.kind!=1 || c.scope!=layout.keys.excavatorScope || c.owner!=-1 || c.axis!=32)return;
        snprintf(gradeId,sizeof gradeId,"mod.%s.hold_grade_held",id);
        c.id=gradeId;c.owner=owner;c.scope=12;c.machines=0;
        c.section="GRADE HOLD";
        // The six machines.hold_* entries are managed by the game once
        // grade_hold exists. Only the excavator-exclusive action needs a row.
        gradeRow=registerRow(r,alloc,release,b,c,&gradeDef,factoryBinding(SwitchSpec{}));
        if(gradeRow>=0)stockHeld=source;
    }
    bool active=false;
    bool owns(ItemId v)const{
        return active && v.text && v.n==strlen(id) && !memcmp(v.text,id,v.n);
    }
    void add(Registry* r,Alloc alloc,Free release,Bindings* b){
        for(int i=0;i<Rows;++i){
            const SwitchSpec blank{};
            const SwitchSpec& spec=i<Depth?blank:*buttons[i-Depth];
            if(!names[i][0])snprintf(names[i],sizeof names[i],"mod.%s.%s",id,
                i==Drive?"travel":i==Turn?"travel_steer":strchr(spec.id,'.')+1);
            Control row{};
            row.scope=12;row.owner=owner;row.id=names[i];
            if(i<Depth){
                row.kind=2;row.flags[0]=1;row.section="TRAVEL";
                if(combined[i]>=0)row.axis=uint8_t(33+combined[i]);
                row.title=i==Drive?"Travel":"Travel Steer";
                row.hint=i==Drive?"Drive both tracks forward or in reverse.":"Steer or pivot on the tracks.";
                row.positive=i==Drive?"forward":"right";
                row.negative=i==Drive?"reverse":"left";
            }else{
                auto& text=key[i-Depth];text.str=spec.key;text.size=strlen(spec.key);
                def[i].keys={&text,&text+1,&text+1};
                row.section="SWITCHES";row.title=spec.title;row.hint=spec.hint;
            }
            index[i]=registerRow(r,alloc,release,b,row,&def[i],factoryBinding(spec));
            if(index[i]>=0){
                auto& live=r->rows.first[index[i]];
                live.owner=owner;
                live.section=row.section;
                if(i<Depth)live.axis=row.axis;
            }
        }
    }
    template<class P> float axis(P& p,int i,int overrideRow=-1,bool* assigned=nullptr){
        int row=overrideRow>=0?overrideRow:index[i];
        if(row<0 || !p.inRange(unsigned(row)))return 0;
        float pos=0,neg=0;
        for(uint8_t d=0;d<3;d++){
            auto s=p.slot(unsigned(row),d);if(!s)continue;
            if(assigned && (s->primary.type || s->alternate.type))*assigned=true;
            auto sample=[&](const Source& src){
                float v=p.value(src,d,i<Depth);
                return isfinite(v)?limit(v):0.f;
            };
            pos=fmaxf(pos,fmaxf(sample(s->primary),sample(s->alternate)));
            if(i<Depth)neg=fmaxf(neg,fmaxf(sample(s->negative),sample(s->negativeAlt)));
        }
        return pos-neg;
    }
    template<class P> unsigned mix(P& p,Channels& c){
        if(!active || c.owner!=owner || unsigned(left)>=32 || unsigned(right)>=32 || left==right)return 0;
        auto demand=[&](int i){
            if(index[i]<0)return 0.f;
            int channel=combined[i];
            if(unsigned(channel)>=32)return axis(p,i);
            float value=c.lever[channel];
            c.lever[channel]=0; // only the physical track demands go to the machine
            return isfinite(value)?limit(value):0.f;
        };
        float v=demand(Drive),w=demand(Turn);
        if((v || w) && isfinite(c.lever[left]) && isfinite(c.lever[right])){
            c.lever[left]=limit(c.lever[left]+v+w);
            c.lever[right]=limit(c.lever[right]+v-w);
        }
        if(gradeRow>=0 && unsigned(boom)<32 && boom!=left && boom!=right){
            bool assigned=false;
            bool pressed=axis(p,Depth,gradeRow,&assigned)>=.5f;
            if(!assigned && stockHeld>=0)pressed=axis(p,Depth,stockHeld)>=.5f;
            __atomic_store_n(&gradeDown,unsigned(pressed),__ATOMIC_RELEASE);
            int correction=__atomic_load_n(&assist,__ATOMIC_ACQUIRE);
            if(correction && (pressed || !__atomic_load_n(&momentary,__ATOMIC_ACQUIRE)) &&
               fabsf(c.lever[boom])<=.10f)c.lever[boom]=float(correction)*.001f;
        }
        unsigned down=0;
        for(int i=Depth;i<Rows;++i)if(axis(p,i)>=.5f)down|=1u<<i;
        __atomic_fetch_or(&pending,down&~held,__ATOMIC_RELEASE);
        held=down;
        return (v!=0.f?1u:0u) | (w!=0.f?2u:0u);
    }
    unsigned consume(){return __atomic_exchange_n(&pending,0u,__ATOMIC_ACQUIRE);}
};
struct Fleet {
    Model models[32]{};
    unsigned used=0;
    char ids[512]{};
    Model* last=nullptr;
    int seated=-1;
    Model* find(ItemId v){
        if(!v.text || !v.n || v.n>255)return nullptr;
        auto lookup=[&](ItemId id)->Model*{
            for(unsigned i=0;i<used;i++)if(models[i].owns(id))return models+i;
            auto base=itemClass(id);
            if(base.n!=id.n)for(unsigned i=0;i<used;i++)if(models[i].owns(base))return models+i;
            return nullptr;
        };
        // The station and F10 can prepend delivered_ to the class ID.
        // Keep the complete instance name for seat memory and prefer exact
        // IDs, including legitimate trailing numbers in model names.
        if(auto result=lookup(v))return result;
        constexpr char prefix[]="delivered_";
        constexpr size_t n=sizeof prefix-1;
        return v.n>n && !memcmp(v.text,prefix,n)?lookup({v.text+n,v.n-n}):nullptr;
    }
    void install(Registry* reg,Alloc alloc,Free release,Bindings* b){
        if(!reg)return;
        auto& rows=reg->rows;
        size_t count=(uintptr_t(rows.end)-uintptr_t(rows.first))/sizeof(Control);
        if(!count || count>=8192 || !check(rows,count) || !check(reg->definitions,count))return;
        stock(*reg,count);
        if(!layout.keys.modContext || !layout.keys.modOutput)return;
        for(unsigned i=0;i<used;++i)models[i].active=false;
        for(size_t i=0;i<count;i++){
            const Control anchor=rows.first[i];
            if(anchor.scope!=12 || anchor.owner<0 || anchor.kind!=2 || !anchor.id ||
               strncmp(anchor.id,"mod.",4))continue;
            const char* suffix=strrchr(anchor.id,'.');
            if(!suffix || suffix<=anchor.id+4 || strcmp(suffix,".track_left"))continue;
            size_t n=size_t(suffix-anchor.id-4);
            char id[96]{};
            if(n>=sizeof id)continue;
            memcpy(id,anchor.id+4,n);
            auto channel=[&](const char* key,int* position=nullptr){
                char row[144];snprintf(row,sizeof row,"mod.%s.%s",id,key);
                int j=locate(rows,count,row);
                if(j<0)return -1;
                if(position)*position=j;
                const auto& c=rows.first[j];
                return c.scope==anchor.scope && c.owner==anchor.owner && c.kind==2 &&
                       c.axis>=33 && c.axis<=64?int(c.axis)-33:-1;
            };
            int li=-1,ri=-1;
            int l=channel("track_left",&li),r=channel("track_right",&ri);
            if(l<0 || r<0 || r==l)continue;
            bool dig=(channel("swing")>=0 || channel("slew")>=0) && channel("boom")>=0 &&
                     (channel("stick")>=0 || channel("arm")>=0) &&
                     (channel("bucket")>=0 || channel("curl")>=0);
            if(!dig && !exact(ids,id))continue;
            unsigned k=0;while(k<used && strcmp(models[k].id,id))++k;
            if(k==32)continue;
            if(k==used){++used;memcpy(models[k].id,id,n+1);}
            auto& model=models[k];
            model.boom=channel("boom");model.active=true;model.owner=anchor.owner;model.left=l;model.right=r;
            // Only change grouping. Moving the actual rows or copying their
            // defaults would invalidate existing bindings and joystick GUIDs.
            rows.first[li].section=rows.first[ri].section="TRAVEL";
            uint32_t busy=0;
            for(size_t j=0;j<count;j++){
                const auto& c=rows.first[j];
                auto def=reg->definitions.first[j];
                if(c.owner!=model.owner || c.axis<33 || c.axis>64 ||
                   def==&model.def[Drive] || def==&model.def[Turn])continue;
                busy|=1u<<(c.axis-33);
            }
            for(int a=0;a<2;++a){
                model.combined[a]=-1;
                for(int j=31;j>=0;--j)if(!(busy&(1u<<j))){
                    model.combined[a]=j;busy|=1u<<j;break;
                }
            }
            model.add(reg,alloc,release,b);
            model.addGrade(reg,alloc,release,b);
        }
    }
    template<class P> unsigned poll(P& p,void* out){
        Model* active=nullptr;Channels* seat=nullptr;
        if(used && out && p.context==layout.keys.modContext && layout.keys.modOutput){
            auto v=read<Vector<Channels>>(uintptr_t(out)+layout.keys.modOutput);
            auto n=(uintptr_t(v.end)-uintptr_t(v.first))/sizeof(Channels);
            if(n && n<=32 && check(v,n)){
                int owner=__atomic_load_n(&seated,__ATOMIC_ACQUIRE);
                if(owner>=0)for(unsigned j=0;j<used;j++)if(models[j].active && models[j].owner==owner){
                    for(auto c=v.first;c!=v.end;++c)if(c->owner==owner){active=models+j;seat=c;break;}
                    break;
                }
            }
        }
        if(last!=active){
            if(last){last->held=0;last->consume();last->resetGrade();}
            last=active;
        }
        return active?active->mix(p,*seat):0u;
    }
};
}
