#pragma once
#include <stdint.h>
#include "dozer_probe.hpp"
#include "classes.hpp"
#include "excavator_probe.hpp"
#include "hauler_probe.hpp"

namespace bucket {
// Function addresses, hook sites and tables are image-relative. Field offsets
// are relative to their owning objects. Zero means unresolved.
// Only the startup resolver populates this record. No scanning in callbacks.
struct Profile {
    uint32_t wheelLoader,toolInterface,kind,attachment,orientation,couplerPose,payloadKg;
    uint32_t armAngle,tiltAngle,armVelocity,hold,floatMode,specification,hydraulics;
    uint32_t couplingSteps,hingeJoint,sphericalJoint,hingeTarget,sphericalTarget;
    uint32_t lowLimit,highLimit,tiltRate,playerMode,frontBody,rearBody,activateBody;
    bool couplingOnRam;
    uint32_t mallocIAT,freeIAT;
    uint32_t coarseCall,readCoarse,loaderDrawCall,drawParts,meshReadCall,readFile;
    uint32_t hydraulicCall,hydraulicUpdate;
    uint32_t initSite,getRegistry,menuSite,contextSite,getBindings,defaultSite,parseSlot;
    uint32_t inputSite,collectInputs,f1Site,f1Filter,parseSource,getSlot,keyMask,padMask,readSource;
    uint32_t curlRow=UINT32_MAX,bedRow=UINT32_MAX;
    struct Inputs {
        uint32_t first=0,count=0;
        uint16_t mask=0,armMask=0,gateMask=0;
        uint8_t loader=0,excavator=0,hauler=0;
        uint8_t loaderScope=0,excavatorScope=0,haulerScope=0,curlAxis=0,armAxis=0;
        uint16_t excavatorMask=0;
        uint8_t travel=0,steer=0,modContext=0;
        uint32_t modOutput=0;
    } keys{};
    struct Native {
        uint32_t gate=0,area=0,sample=0,parse=0,decoder=0,step=0,update=0;
        uint32_t site[10]{},dest[10]{};
    } native{};
    uint32_t scriptDraw[2]{},scriptParts=0;
    uint32_t scriptParseSite=0,scriptParse=0,scriptCoarseSite=0;
    bool scriptBodies=false,scriptRams=false,scriptFlow=false;
    bool sharedMesh=false;
    bool instruments,autoLevel,controls,loaderReader;
    uint32_t siteTick=0;
    Stock stock{};
    blade::Terrain terrain;
    blade::Profile dozer;
    excavator::Profile excavator;
    hauler::Profile hauler;
};
inline Profile layout{};
}
