#pragma once
namespace loaderSwitches {
SeatMemory<LoaderSwitches> settings{};
void tick(uintptr_t site,uintptr_t m){
    if(!InterlockedCompareExchange(&available,0,0))return;
    __try {
        const bool level=actions[0].pressed(),hold=actions[1].pressed();
        if(!wheel(game,m))m=0;
        const auto body=m?read<unsigned>(m+layout.frontBody):0;
        bool entered=settings.visit(site,m,body);
        if(entered)publish({});
        auto& saved=settings.value;
        if(!m || (!level && !hold && saved.mode==Mode::Off))return;
        int player=0;
        if(ml->Session(&player) && (player<0 || ml->Simulator(site,m)!=player)){
            settings.leave();publish({});return;
        }
        auto current=snapshot();
        auto selected=entered?saved.restore(game,m):current.selected;
        if(level || hold){
            Mode request=level && hold?Mode::Off:hold?Mode::AngleHold:Mode::AutoLevel;
            selected=selected.toggle(game,m,request);
        }else if(selected.mode==Mode::AngleHold && !selected.attached(m)){
            selected=Selection::capture(game,m);
        }else if(selected.mode==Mode::AutoLevel && selected.tool && !selected.attached(m)){
            selected={Mode::AutoLevel,m,0,0};
        }
        if(entered || level || hold)publish(selected);
        else if(changed(current.selected,selected))update(current.serial,selected);
        saved.save(selected);
    } __except(EXCEPTION_EXECUTE_HANDLER){settings.leave();publish({});}
}
}
