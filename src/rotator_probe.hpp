#pragma once
#include "fields.hpp"

namespace bucket::rotator {
struct Profile {
    uint32_t fitted=0,unit=0,angles=0,links=0,tiltTarget=0,turnTarget=0;
    uint32_t tiltRate=0,turnRate=0,call=0,motor=0;
    uint16_t mask=0;
    uint32_t grade=0,gradeCall=0,gradeQuery=0;
    bool autoGrade()const{return grade && gradeCall && gradeQuery;}
    bool verified()const{return call && motor && mask;}
};
// The grade flag drives both the native MAN readout and the lever
// release path. The tilt query succeeds only on the servo branch. Manual
// tilt skips this call entirely, even while the grade switch is still on.
inline void gradeProbe(const discovery::Image& im,discovery::Span drive,discovery::Span screen,Profile& p){
    using namespace discovery;
    auto call=im.find(drive,"4889c248898424........c5f8118424........c5fa118c24........|e8........488b8b........c5fa108c24........84c0");
    auto query=im.target(call);
    auto servo=im.function(query);
    uint32_t flag=0,tilt=0;
    if(!call || !servo || !p.motor || im.u32(call+8)!=p.unit ||
       !im.at(servo,query,"4883ec78488d44243f4989d24883e0e04889c2") ||
       !capture(im,servo,"0fb681@84c074..0fb681@84c074..0fb681@84c074..31c080b9........02",
           Field(p.fitted,0,1),Field(tilt,0,1),Field(flag,0,1)) ||
       !capture(im,servo,"488b91@c4c17a1102c5f810a2",ptrField(p.unit)) ||
       !capture(im,drive,"80bb@000f85........c683........00c5fa11b424........c4c17a1047",Field(flag,0,1)) ||
       !capture(im,screen,"0fb6ae@4084ed0f85........488d0d........e8........4989c4",Field(flag,0,1)) ||
       flag==tilt || flag==p.fitted)return;
    p.grade=flag;p.gradeCall=call;p.gradeQuery=query;
}
// Resolve the excavator's one combined tilt and turn call. The measured
// hinge angles, the two motor targets and the continuing turn counter are
// distinct. Never drive the turn counter or the neighbouring gripper.
inline Profile probe(const discovery::Image& im,discovery::Span drive,discovery::Span pose,uint32_t tool){
    using namespace discovery;
    Profile p{};
    auto update=im.find(pose,"4180bd........000f84........498b8d........83f6014889da440fb6c6c5f877|e8........498b85........c5fe6f80");
    auto measure=im.function(im.target(update));
    if(!measure ||
       !bindAt(im,pose,update-34,"4180bd@000f84........498b8d@83f6014889da440fb6c6c5f877e8........498b85@",
         Field(p.fitted,0,1),ptrField(p.unit),ptrField(p.unit)) ||
       !capture(im,drive,"0fb683@84c00f84........488b93........488b8b@4885d2",Field(p.fitted,0,1),ptrField(tool)) ||
       !capture(im,drive,"488b8b@c57811c8c5fa109c24........c5fa109424........",ptrField(p.unit)) ||
       p.unit==tool || p.fitted>=p.unit || p.unit-p.fitted>64)return {};
    auto tilt=im.find(measure,"488b08|e8........488b83........c5fa1183........488b4808e8........c5fa5cab........d905");
    if(!tilt || !im.target(tilt) || im.target(tilt)!=im.target(tilt+24) ||
       !bindAt(im,measure,tilt,"e8........488b83@c5fa1183@488b4808e8........c5fa5cab@d905",
        ptrField(p.links),p.angles,Field(p.angles,4)) ||
       !capture(im,measure,"c5ea5893@c5e014dac5f8139b@",Field(p.angles,8),Field(p.angles,4)))return {};
    // Verify all seven stack arguments on the call and the matching x64
    // motor function. Arguments nine and ten are packed speed/force pairs.
    p.call=im.find(drive,"c57a11442450488b45004889f24889442448498b03c5fa114424304889442440c57a114c2438c57a116c2428c5fa114c2420|e8........488b8b........");
    p.motor=im.target(p.call);
    const auto motor=im.function(p.motor);
    if(!motor || im.u32(p.call+8)!=p.unit ||
       !im.at(motor,p.motor,"41564154555756534881ec38010000c5f811b42490000000") ||
       !capture(im,motor,"488b29488b99@c57a10b42490010000c57a10942498010000c5c259bd........488b8424b00100004c8ba424b8010000",ptrField(p.links)) ||
       !im.find(motor,"c57a10bc24a00100004889ce4989d6488b0bc57a109c24a8010000c57a108c24c0010000") ||
       !capture(im,motor,"c5796ee0c5f857c0c441796ec4c51a59a5@c53a5985@c59a59f6c4c14a59f7",p.tiltRate,p.turnRate) ||
       !capture(im,motor,"c5fa108e@c683........01c5fa114b#",p.angles,small(p.tiltTarget)) ||
       !capture(im,motor,"488b5008c5ba59db49c1fc204c8d48#488d8e........c5fa1186",small(p.turnTarget)) ||
       !capture(im,motor,"c4416259db4489642438c4e22999c1c57a115c2430c5fa11442440c5fa1086@48894c2420",Field(p.angles,4)) ||
       p.turnTarget<=p.tiltTarget || p.turnTarget>=128 || p.tiltRate==p.turnRate)return {};
    auto turn=im.target(im.find(motor,"488d8d........c5fa11442428|e8........c5a05405"));
    if(!turn || !im.find(im.function(turn),"c5f25816c6020031d2c5fa100d........c5fa10a42498000000"))return {};
    return p;
}
}
