/** Session settings and crash journal. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "rpphotorestore.h"
#include "llagent.h"
#include "llviewercontrol.h"
#include "lldir.h"
#include "llfile.h"
#include "llsdserialize.h"
#include "llsdutil.h"
#include "llaurexapose.h"
#include <cstring>

namespace
{
struct Setting { const char* name; const char* section; };
constexpr Setting settings[] = {
 {"RenderHDREnabled","graphics"},{"RenderExposure","graphics"},{"RenderCASSharpness","graphics"},
 {"RenderDepthOfField","lens"},{"CameraFNumber","lens"},{"CameraFocalLength","lens"},
 {"RenderShadowDetail","graphics"},{"RenderShadowResolutionScale","graphics"},{"RenderDeferredSSAO","graphics"},
 {"RenderReflectionProbeDetail","graphics"},{"RenderReflectionProbeLevel","graphics"},{"RenderGlow","graphics"},{"RenderGlowStrength","graphics"},
 {"RenderDisableVintageMode","graphics"},{"RenderEnableEmissiveBuffer","graphics"},{"RenderTonemapType","graphics"},
 {"RenderShadowBlurSize","graphics"},{"RenderScreenSpaceReflections","graphics"},{"RenderReflectionsEnabled","graphics"},
 {"RenderReflectionProbeCount","graphics"},{"RenderFSAAType","graphics"},{"RenderFSAASamples","graphics"},{"RenderAnisotropicLevel","graphics"},
 {"AeloStableShadowFilter","graphics"},{"AeloShadowSharpness","graphics"},{"AeloContactDepth","graphics"},
 {"AeloMaterialGlints","graphics"},{"AeloPrecisionAO","graphics"},{"AurexaGraphicsLockExposure","graphics"},
 {"AurexaGraphicsEnabled","effects"},{"AurexaGraphicsContrast","effects"},{"AurexaGraphicsSaturation","effects"},
 {"AurexaGraphicsWarmth","effects"},{"AurexaGraphicsStrength","effects"},{"AurexaGraphicsToneMix","effects"},
 {"AurexaEffectsLUT","effects"},{"AurexaEffectsLUTStrength","effects"},{"AurexaEffectsVignette","effects"},
 {"AurexaEffectsGrain","effects"},{"AurexaEffectsChromatic","effects"},{"AurexaEffectsVibrance","effects"},
 {"AurexaEffectsBlackPoint","effects"},{"AurexaEffectsWhitePoint","effects"},{"AurexaEffectsGamma","effects"},
 {"AurexaEffectsFade","effects"},{"AurexaEffectsCompare","effects"},
 {"AurexaCreatorPhotoGuides","visibility"},{"AeloPhotoHideTags","visibility"},
 {"AeloFlycamSpeed","camera"},{"AeloFlycamSmooth","camera"},{"AeloFlycamLookSmooth","camera"},
 {"AeloFlycamInputDevice","camera"}
};
std::string journal(){return gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT,"rp-photo-studio-recovery.xml");}
void apply(const LLSD& values, const char* section=nullptr)
{
    for (const auto& entry : settings)
    {
        if (section && std::strcmp(section,entry.section)) continue;
        if (auto control=gSavedSettings.getControl(entry.name); control && values.has(entry.name) && values[entry.name].type()==control->getValue().type())
            if (!llsd_equals(control->getValue(),values[entry.name])) control->setValue(values[entry.name]);
    }
}
}
void RPPhotoStudio::Restore::recover()
{
    if (gAgent.getID().isNull()) return;
    const auto file=journal();llifstream input(file,std::ios::binary|std::ios::ate);
    if (!input || input.tellg()>256*1024) return;
    input.seekg(0);LLSD record;
    if (LLSDSerialize::fromXML(record,input)<=0 || record["format"].asString()!="rp-photo-restore-1" || record["account"].asUUID()!=gAgent.getID() || !record["settings"].isMap()) return;
    input.close();apply(record["settings"]);LLFile::remove(file);
}
bool RPPhotoStudio::Restore::begin()
{
    if (mActive) return true;
    if (gAgent.getID().isNull()) return false;
    recover();mAccount=gAgent.getID();mSettings=LLSD::emptyMap();mVisibility=AurexaVisibility::snapshot();
    mPose=LLSD();if(AurexaPose::session().target==mAccount){mPose=AurexaPose::snapshot();mPoseGeneration=AurexaPose::session().generation;}
    for (const auto& entry:settings) if (auto control=gSavedSettings.getControl(entry.name)) mSettings[entry.name]=control->getValue();
    LLSD record;record["format"]="rp-photo-restore-1";record["account"]=mAccount;record["settings"]=mSettings;
    const auto file=journal(),temp=file+".tmp";
    {llofstream output(temp,std::ios::binary|std::ios::trunc);LLSDSerialize::toPrettyXML(record,output);output.flush();if (!output.good()) {LLFile::remove(temp);return false;}}
    if (LLFile::rename(temp,file)!=0) {LLFile::remove(temp);return false;}
    mActive=true;return true;
}
void RPPhotoStudio::Restore::resetSection(const char* section){if(mActive&&gAgent.getID()==mAccount)apply(mSettings,section);}
void RPPhotoStudio::Restore::finish()
{
    if (!mActive) return;
    mActive=false;
    if (gAgent.getID()==mAccount) {apply(mSettings);AurexaVisibility::restore(mVisibility);
        if(mPose.isMap()&&AurexaPose::session().target==mAccount&&AurexaPose::session().generation==mPoseGeneration)AurexaPose::load(mPose);
        LLFile::remove(journal());}
    mSettings=LLSD();mPose=LLSD();mVisibility={};mAccount.setNull();
}
