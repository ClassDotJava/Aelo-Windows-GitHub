/** Aelo shader cache source fingerprint. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_SHADER_CACHE_H
#define LL_AUREXA_SHADER_CACHE_H
#include "llfile.h"
#include <string>
namespace AurexaShaderCache
{
// classPrefix is the shader manager's native path ending in "class".
// Hash source bytes, not modification time: copied installations may preserve dates.
template <class Hash> bool appendFacetSources(Hash& hash, const std::string& classPrefix)
{
    hash.update(std::string("Aelo shader-program ABI 0.83 scene lighting"));
    for (const char* suffix : {"1/deferred/aurexaGemF.glsl",
                               "3/deferred/softenLightF.glsl",
                               "3/deferred/materialF.glsl",
                               "1/deferred/shadowUtil.glsl",
                               "1/deferred/aoUtil.glsl",
                               "1/deferred/blurLightF.glsl",
                               "1/deferred/cofF.glsl",
                               "1/deferred/globalF.glsl",
                               "1/deferred/emissiveV.glsl",
                               "1/deferred/emissiveF.glsl",
                               "1/deferred/pbrglowV.glsl",
                               "1/deferred/pbrglowF.glsl",
                               "1/deferred/deferredUtil.glsl",
                               "3/deferred/pointLightF.glsl",
                               "3/deferred/multiPointLightF.glsl",
                               "3/deferred/spotLightF.glsl",
                               "1/deferred/postDeferredVisualizeBuffers.glsl",
                               "1/deferred/postDeferredTonemap.glsl",
                               "1/deferred/aeloCloudsV.glsl",
                               "1/deferred/aeloCloudsF.glsl",
                               "1/interface/uiF.glsl",
                               "1/interface/glowcombineF.glsl",
                               "1/interface/aurexaSparkleExtractF.glsl"})
    {
        hash.update(std::string(suffix));
        llifstream input(classPrefix + suffix, std::ios::in | std::ios::binary);
        if (!input.is_open()) return false;
        hash.update(input);
        if (input.bad()) return false;
    }
    return true;
}
}
#endif
