#pragma once
#include "panel.hpp"
#include <string.h>

namespace bucket {
// Dirt Town 0.2.0, Steam build 27345207 (December 13).
namespace dt020 {
constexpr uintptr_t wheelLoader = 0x1e44010;
constexpr uintptr_t toolInterface = 0x1e41bd8;
constexpr uintptr_t attachment = 0x1040;
constexpr uintptr_t kind = 0x44;
constexpr uintptr_t couplerPose = 0x11a0;
constexpr uint32_t hydraulicCall=0x35ae3b, hydraulicUpdate=0x3592f0;
constexpr uint32_t activateBody=0x43d550;
constexpr uintptr_t frontBody=0x11c0,rearBody=0x11c4;
constexpr uintptr_t orientation = 0x1340;
// Payload now lives next to the attachment. The game adds the empty
// tool mass separately when calculating hydraulic inertia.
constexpr uintptr_t payloadKg = 0x1048;
constexpr uintptr_t armAngle=0x1354, tiltAngle=0x1358, armVelocity=0x1360;
constexpr uintptr_t hold=0x5bc, floatMode=0xccc;
constexpr uintptr_t specification=0x11b0, hydraulics=0x1520;
// Coupling state moved onto the machine. Joint and target fields below
// are offsets into the object referenced by the hydraulics pointer.
constexpr uintptr_t couplingSteps=0x10d8;
constexpr uintptr_t hingeJoint=0x10, sphericalJoint=0x18;
constexpr uintptr_t hingeTarget=0x74, sphericalTarget=0x4c;
constexpr uintptr_t playerMode = 0x154f0;
constexpr uint32_t meshReadCall = 0x8d77ea, readFile = 0x1336200;
constexpr uint32_t loaderDrawCall = 0x35d699, drawParts = 0x35c670;
constexpr uint32_t coarseCall = 0xf15626, readCoarse = 0x8d6ba0;
constexpr uint32_t allocate = 0x19563e8, release = 0x19563e0;
}
template<typename T> inline T read(uintptr_t p) {
    T result;
    memcpy(&result,(const void*)p,sizeof result);
    return result;
}
struct Reading { float degrees; Tool tool; };
inline bool wheel(uintptr_t game,uintptr_t m){
    return m && read<uintptr_t>(m)==game+dt020::wheelLoader;
}
inline bool sample(uintptr_t game,uintptr_t m,Reading& out) {
    if(!wheel(game,m))return false;
    uintptr_t tool=read<uintptr_t>(m+dt020::attachment);
    if(!tool){
        out.tool=Tool::Mount;
        return pitch(read<Quat>(m+dt020::couplerPose),out.degrees);
    }
    out.tool=Tool::Other;
    if(read<uintptr_t>(tool)==game+dt020::toolInterface){
        switch(read<unsigned char>(tool+dt020::kind)){
            case 0:case 3:out.tool=Tool::Bucket;break;
            case 1:out.tool=Tool::Plow;break;
            case 4:out.tool=Tool::Forks;break;
            case 5:out.tool=Tool::Jib;break;
        }
    }
    return pitch(read<Quat>(m+dt020::orientation),out.degrees);
}

// Normalized hydraulic inputs. Native code already accounts for boom velocity,
// so the controller corrects only the remaining pitch error relative to gravity.
// The hydraulic target increases in the opposite direction to the angle reading.
inline float levelInput(float lift,float manual,float degrees,float rate,float dt,
                        float actual,float target,bool returning=false) {
    if(!((returning || fabsf(lift)>.01f) && fabsf(lift)<=1.001f && manual==0.f &&
         dt>0 && dt<=.1f && rate>.001f && rate<100.f &&
         fabsf(degrees)<=90.01f && fabsf(actual)<6.3f && fabsf(target)<6.3f))
        return manual;
    float remaining=degrees*rad-(target-actual);
    if(fabsf(remaining)<(returning?.012f:.06f)*rad)return manual;
    // Reject overshoot from a loaded or delayed actuator. Do not integrate error.
    float speed=clamp(remaining*fminf(9.f,.65f/dt),-45.f*rad,45.f*rad);
    return clamp(speed/rate,-1.f,1.f);
}

// One activation belongs to exactly the tool that was attached at the key
// press. The initial approach is independent of boom position and motion.
// End it on manual input, tool changes or a stalled/blocked actuator.
struct ReturnToZero {
    uintptr_t tool;
    float seconds;
    float best=91.f;
    bool step(uintptr_t current,float manual,float dt){
        if(!tool || current!=tool || manual!=0.f || !(dt>0 && dt<=.1f) ||
           (seconds+=dt)>4.f)tool=0;
        return tool!=0;
    }
    void progress(float error){
        // At low hydraulic power the full stroke can take several seconds.
        // Apply the time limit only while the tool is failing to approach zero.
        if(error<best-.25f){best=error;seconds=0;}
    }
    void stop(){tool=0;}
};

inline float correction(uintptr_t game,uintptr_t m,float lift,float tilt,float power,float dt,
                        ReturnToZero* initial=nullptr){
    if(!wheel(game,m))return tilt;
    uintptr_t tool=read<uintptr_t>(m+dt020::attachment);
    bool returning=initial && initial->step(tool,tilt,dt);
    if(!tool || tilt!=0.f || !(power>0.f) ||
       read<uint8_t>(m+dt020::hold) || read<uint8_t>(m+dt020::floatMode)){
        if(initial)initial->stop();
        return tilt;
    }
    if(!returning){
        // During normal following, a command against an arm stop is not motion.
        float speed=fabsf(read<float>(m+dt020::armVelocity));
        if(!(fabsf(lift)>.01f && speed>.00025f && speed<100.f))return tilt;
    }
    auto spec=read<uintptr_t>(m+dt020::specification), ram=read<uintptr_t>(m+dt020::hydraulics);
    if(!spec || !ram){if(initial)initial->stop();return tilt;}
    bool spherical=read<uintptr_t>(ram+dt020::sphericalJoint)!=0;
    if(!spherical && (!read<uintptr_t>(ram+dt020::hingeJoint)||read<int>(m+dt020::couplingSteps)>0)){
        if(initial)initial->stop();
        return tilt;
    }
    if(!returning){
        float arm=read<float>(m+dt020::armAngle);
        float lo=read<float>(spec+0x854)*rad,hi=read<float>(spec+0x858)*rad;
        if(!(hi>lo && (lift>0?arm<hi-.0002f:arm>lo+.0002f)))return tilt;
    }
    float degrees=0;
    if(!pitch(read<Quat>(m+dt020::orientation),degrees)){
        if(initial)initial->stop();
        return tilt;
    }
    float rate=read<float>(spec+0x874)*power;
    float actual=read<float>(m+dt020::tiltAngle),target=read<float>(ram+(spherical?dt020::sphericalTarget:dt020::hingeTarget));
    if(returning)initial->progress(fabsf(degrees));
    // Wait for the real attachment and the hydraulic target to agree. A
    // brief pass through zero with more movement scheduled is not settled.
    if(returning && fabsf(degrees)<.04f && fabsf(target-actual)<.04f*rad &&
       fabsf(degrees*rad-(target-actual))<.02f*rad){
        initial->stop();
        return tilt;
    }
    return levelInput(lift,tilt,degrees,rate,dt,actual,target,returning);
}

}
