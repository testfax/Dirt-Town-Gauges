#pragma once
#include "panel.hpp"
#include "profile.hpp"
#include <string.h>

namespace bucket {
template<typename T> inline T read(uintptr_t p) {
    T result;
    memcpy(&result,(const void*)p,sizeof result);
    return result;
}
struct Reading { float degrees; Tool tool; };
inline bool stockMachine(uintptr_t game,uintptr_t m,uint32_t table,Equipment type){
    return table && m && read<uintptr_t>(m)==game+table && layout.stock.matches(m,type);
}
inline bool wheel(uintptr_t game,uintptr_t m){
    return stockMachine(game,m,layout.wheelLoader,Equipment::Loader);
}
inline bool sample(uintptr_t game,uintptr_t m,Reading& out) {
    if(!wheel(game,m))return false;
    uintptr_t tool=read<uintptr_t>(m+layout.attachment);
    if(!tool){
        out.tool=Tool::Mount;
        return pitch(read<Quat>(m+layout.couplerPose),out.degrees);
    }
    out.tool=Tool::Other;
    if(layout.toolInterface && read<uintptr_t>(tool)==game+layout.toolInterface){
        switch(read<unsigned char>(tool+layout.kind)){
            case 0:case 3:out.tool=Tool::Bucket;break;
            case 1:out.tool=Tool::Plow;break;
            case 4:out.tool=Tool::Forks;break;
            case 5:out.tool=Tool::Jib;break;
        }
    }
    return pitch(read<Quat>(m+layout.orientation),out.degrees);
}

// A pressed key or either direction of an axis above 10% takes priority.
// Check both the binding and the hydraulic signal. At a stop the hydraulic
// command alone can be zero even while the player is holding the control.
enum class BucketInput { Neutral, Moving, Unknown };
enum class Manual { Idle, Adjusting, DeepDump, Returning, Temporary };
constexpr float neutralLimit=.10f;
inline bool bucketMoving(float tilt,BucketInput input){
    return input==BucketInput::Moving || fabsf(tilt)>neutralLimit;
}
inline bool deepDump(float nativePitch){
    // The native pitch has the opposite sign to the signed dial. Compare
    // before rounding and allow for quaternion roundoff at exactly -50.
    const float dialDegrees=-nativePitch;
    return dialDegrees < -50.f-.0001f;
}
struct Selection {
    Mode mode=Mode::Off;
    uintptr_t machine=0,tool=0;
    float savedAngle=0; // Fixed on activation. Only this value drives the orange line.
    Manual manual=Manual::Idle;
    float workingAngle=savedAngle; // A shallow adjustment can hold here temporarily.
    // Only the hydraulic step can confirm control of the orange target.
    // Centered input by itself says nothing about which angle is active.
    bool savedAngleActive=false;
    Mode forMachine(uintptr_t m) const {
        return m && m==machine?mode:Mode::Off;
    }
    // Preserve the switch when there is no locally driven loader. Drop
    // the old tool and target so a new attachment cannot inherit a dump.
    Selection suspended() const {
        return mode==Mode::AngleHold?Selection{Mode::AngleHold}:Selection{};
    }
    bool attached(uintptr_t m) const {
        return m && m==machine && tool && read<uintptr_t>(m+layout.attachment)==tool;
    }
    static Selection capture(uintptr_t game,uintptr_t m){
        Selection command{Mode::AngleHold};
        if(!wheel(game,m))return command;
        auto tool=read<uintptr_t>(m+layout.attachment);
        float angle=0;
        if(!tool || !pitch(read<Quat>(m+layout.orientation),angle))return command;
        return {Mode::AngleHold,m,tool,angle};
    }
    Selection toggle(uintptr_t game,uintptr_t m,Mode next) const {
        if(next==Mode::Off || next==mode || !wheel(game,m))return {};
        if(next==Mode::AngleHold)return capture(game,m);
        return {next,m,read<uintptr_t>(m+layout.attachment),0};
    }
    bool follow(uintptr_t game,uintptr_t m,float tilt,BucketInput input){
        if(!attached(m) || !wheel(game,m)){
            *this=suspended();
            return false;
        }
        // Transient sample failures must never capture a new setpoint.
        if(!isfinite(tilt) || input==BucketInput::Unknown)return false;
        const bool moving=bucketMoving(tilt,input);
        // Momentum can carry a bucket past the threshold on a later tick,
        // after a shallow release. Keep watching until the saved angle
        // becomes the active target again, without re-sampling the target.
        if(!moving && manual==Manual::Idle)return true;

        Reading reading{};
        if(!sample(game,m,reading))return false;
        // Observe the release frame as well. Preserve a crossing over a
        // rebound, an axis reversal or a brief interruption during return.
        const bool restore=manual==Manual::DeepDump || manual==Manual::Returning ||
                           (reading.tool==Tool::Bucket && deepDump(reading.degrees));
        if(moving){
            manual=restore?Manual::DeepDump:Manual::Adjusting;
            return false;
        }
        if(restore){
            workingAngle=savedAngle;
            manual=fabsf(reading.degrees-savedAngle)<=.1f?Manual::Idle:Manual::Returning;
        }else if(manual==Manual::Adjusting){
            workingAngle=reading.degrees;
            // Latch the manual setting even if the operator happened to
            // stop directly on the orange line. Only a dump restores it.
            manual=Manual::Temporary;
        }
        return true;
    }
};
inline bool changed(const Selection& a,const Selection& b){
    return a.mode!=b.mode || a.machine!=b.machine || a.tool!=b.tool ||
           a.savedAngle!=b.savedAngle || a.workingAngle!=b.workingAngle || a.manual!=b.manual ||
           a.savedAngleActive!=b.savedAngleActive;
}

// Normalized hydraulic inputs. Native code already accounts for boom velocity,
// so the controller corrects only the remaining pitch error relative to gravity.
// The hydraulic target increases in the opposite direction to the angle reading.
inline float levelInput(float lift,float manual,float degrees,float rate,float dt,
                        float actual,float target,bool returning=false,const float* heldPitch=nullptr,
                        bool* accepted=nullptr) {
    if(!((heldPitch || returning || fabsf(lift)>.01f) && fabsf(lift)<=1.001f && manual==0.f &&
         dt>0 && dt<=.1f && rate>.001f && rate<100.f &&
         fabsf(degrees)<=90.01f && fabsf(actual)<6.3f && fabsf(target)<6.3f))
        return manual;
    float desired=heldPitch?*heldPitch:0.f;
    if(!(fabsf(desired)<=90.01f))return manual;
    // A valid hold may request zero motion once the tool reaches its target.
    if(accepted)*accepted=true;
    float remaining=(degrees-desired)*rad-(target-actual);
    if(fabsf(remaining)<(returning?.012f:.06f)*rad)return manual;
    // Reject overshoot from a loaded or delayed actuator. Do not integrate error.
    float speed=clamp(remaining*fminf(9.f,.65f/dt),-45.f*rad,45.f*rad);
    return clamp(speed/rate,-1.f,1.f);
}

// A return starts on activation or the release of a manual curl/dump.
// A held control must not consume the four-second stall timer. Keep the
// attachment identity so a replacement never inherits a pending return.
struct ReturnToZero {
    uintptr_t tool;
    float seconds;
    float best=91.f;
    uintptr_t manualTool=0;
    void overrideWith(uintptr_t current){
        tool=0;
        manualTool=current;
    }
    bool step(uintptr_t current,float dt){
        if(manualTool){
            if(manualTool==current)*this={current,0.f};
            else stop();
        }
        if(!tool || current!=tool || !(dt>0 && dt<=.1f) ||
           (seconds+=dt)>4.f)stop();
        return tool!=0;
    }
    void progress(float error){
        // At low hydraulic power the full stroke can take several seconds.
        // Apply the time limit only while the tool is failing to approach zero.
        if(error<best-.25f){best=error;seconds=0;}
    }
    void stop(){tool=0;manualTool=0;}
};

inline float correction(uintptr_t game,uintptr_t m,float lift,float tilt,float power,float dt,
                        ReturnToZero* level=nullptr,const float* heldPitch=nullptr,
                        bool* accepted=nullptr,BucketInput input=BucketInput::Neutral){
    if(accepted)*accepted=false;
    if(!wheel(game,m))return tilt;
    uintptr_t tool=read<uintptr_t>(m+layout.attachment);
    if(!tool){if(level)level->stop();return tilt;}
    if(level){
        if(level->manualTool && level->manualTool!=tool)level->stop();
        if(!isfinite(tilt))return tilt;
        if(bucketMoving(tilt,input)){
            level->overrideWith(tool);
            return tilt;
        }
        // A failed binding sample cannot prove the player let go.
        if(input==BucketInput::Unknown)return tilt;
        // Normalize before both the return timer and the hydraulic checks.
        // The same inclusive dead zone applies after settling and on lifts.
        tilt=0.f;
    }
    if(tilt!=0.f || !(power>0.f) ||
       read<uint8_t>(m+layout.hold) || read<uint8_t>(m+layout.floatMode)){
        // Wait for power or the game's hold/float override to clear if
        // the operator has just released a manual adjustment.
        if(level && !level->manualTool)level->stop();
        return tilt;
    }
    bool returning=level && level->step(tool,dt);
    if(!returning && !heldPitch){
        // During normal following, a command against an arm stop is not motion.
        float speed=fabsf(read<float>(m+layout.armVelocity));
        if(!(fabsf(lift)>.01f && speed>.00025f && speed<100.f))return tilt;
    }
    auto spec=read<uintptr_t>(m+layout.specification), ram=read<uintptr_t>(m+layout.hydraulics);
    if(!spec || !ram){if(level)level->stop();return tilt;}
    bool spherical=read<uintptr_t>(ram+layout.sphericalJoint)!=0;
    auto couplingBase=layout.couplingOnRam?ram:m;
    if(!spherical && (!read<uintptr_t>(ram+layout.hingeJoint) ||
                      read<int>(couplingBase+layout.couplingSteps)>0)){
        if(level)level->stop();
        return tilt;
    }
    if(!returning && !heldPitch){
        float arm=read<float>(m+layout.armAngle);
        float lo=read<float>(spec+layout.lowLimit)*rad,hi=read<float>(spec+layout.highLimit)*rad;
        if(!(hi>lo && (lift>0?arm<hi-.0002f:arm>lo+.0002f)))return tilt;
    }
    float degrees=0;
    if(!pitch(read<Quat>(m+layout.orientation),degrees)){
        if(level)level->stop();
        return tilt;
    }
    float rate=read<float>(spec+layout.tiltRate)*power;
    float actual=read<float>(m+layout.tiltAngle),target=read<float>(ram+(spherical?layout.sphericalTarget:layout.hingeTarget));
    if(returning)level->progress(fabsf(degrees));
    // Wait for the real attachment and the hydraulic target to agree. A
    // brief pass through zero with more movement scheduled is not settled.
    if(returning && fabsf(degrees)<.04f && fabsf(target-actual)<.04f*rad &&
       fabsf(degrees*rad-(target-actual))<.02f*rad){
        level->stop();
        return tilt;
    }
    return levelInput(lift,tilt,degrees,rate,dt,actual,target,returning,heldPitch,accepted);
}

// The caller publishes the temporary working pitch and manual phase.
// Do not let a pending return to zero influence a captured angle.
inline float drive(Selection& selected,ReturnToZero& level,uintptr_t game,uintptr_t m,
                   float lift,float tilt,float power,float dt,BucketInput input=BucketInput::Neutral){
    if(selected.forMachine(m)==Mode::Off)return tilt;
    if(selected.mode==Mode::AngleHold){
        const bool wasActive=selected.savedAngleActive;
        selected.savedAngleActive=false;
        if(!selected.follow(game,m,tilt,input))return tilt;
        // Feed neutral through both hydraulic input checks, even when a
        // centered stick has a small residual deflection. A held pitch
        // commands the ram directly and does not require boom motion.
        bool accepted=false;
        float out=correction(game,m,lift,0.f,power,dt,nullptr,&selected.workingAngle,&accepted);
        // A temporary angle remains yellow. Start a green return only
        // when we command the ram, then keep it green through settling.
        selected.savedAngleActive=accepted && (selected.manual==Manual::Idle ||
            (selected.manual==Manual::Returning && (wasActive || out!=0.f)));
        return out;
    }
    return correction(game,m,lift,tilt,power,dt,&level,nullptr,nullptr,input);
}
}
