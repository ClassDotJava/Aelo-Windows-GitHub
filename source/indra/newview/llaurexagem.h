/** Selected legacy gem lighting. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_GEM_H
#define LL_AUREXA_GEM_H
#include "llviewercontrol.h"
#include "llglslshader.h"
#include "llspatialpartition.h"
#include "llaurexagraphics.h"
#include <set>
namespace AurexaGem
{
inline const LLStaticHashedString selectedUniform("aurexaGemSelected");
inline const LLStaticHashedString parametersUniform("aurexaGemParameters");
inline const LLStaticHashedString debugUniform("aurexaGemDebug");
inline const std::set<LLUUID>& materials()
{
    struct Cache {
        std::set<LLUUID> ids;
        boost::signals2::scoped_connection connection;
        void load(const LLSD& values) {
            ids.clear();
            if (!values.isArray()) return;
            for (auto it = values.beginArray(); it != values.endArray(); ++it) {
                const LLSD& value = *it;
                LLUUID id(value.asString());
                if (id.notNull() && ids.size() < 512) ids.insert(id);
            }
        }
        Cache() {
            load(gSavedSettings.getLLSD("AurexaGemMaterials"));
            connection = gSavedSettings.getControl("AurexaGemMaterials")->getSignal()->connect(
                [this](LLControlVariable*, const LLSD& value, const LLSD&) { load(value); });
        }
    };
    static Cache cache;
    return cache.ids;
}
// Automatic legacy compatibility is independent of the old material-ID list.
inline bool legacyReflections()
{
    static LLCachedControl<bool> value(gSavedSettings, "AurexaLegacyReflections");
    return value();
}
inline bool enabled()
{
    static LLCachedControl<bool> value(gSavedSettings, "AurexaGemEnabled");
    return value() && !legacyReflections();
}
inline bool selected(const LLDrawInfo& draw)
{
    return enabled() && !draw.mFullbright && draw.mGLTFMaterial.isNull() &&
        draw.mNormalMap && draw.mSpecularMap && draw.mMaterialID.notNull() &&
        materials().count(draw.mMaterialID) != 0;
}
inline void bind(LLGLSLShader& shader, bool snapshot)
{
    static const LLStaticHashedString legacyUniform("aurexaLegacyReflectionStrength");
    static LLCachedControl<F32> legacyStrength(gSavedSettings, "AurexaLegacyReflectionStrength");
    shader.uniform1f(legacyUniform, legacyReflections() && !snapshot
        ? AurexaGraphics::bounded(legacyStrength(), 0.f, 1.f, 1.f) : 0.f);
    static const LLStaticHashedString recoveryUniform("aurexaLegacySpecularRecovery");
    static LLCachedControl<F32> recovery(gSavedSettings, "AurexaLegacySpecularRecovery");
    shader.uniform1f(recoveryUniform, legacyReflections() && !snapshot
        ? AurexaGraphics::bounded(recovery(), 0.f, 3.f, 1.f) : 0.f);
    static const LLStaticHashedString diagnosticUniform("aurexaLegacyReflectionDebug");
    static LLCachedControl<S32> diagnostic(gSavedSettings, "AurexaLegacyReflectionDebug");
    shader.uniform1i(diagnosticUniform, legacyReflections() && !snapshot ? llclamp(diagnostic(), 0, 4) : 0);
    static const LLStaticHashedString facetUniform("aurexaLegacyFacetParameters");
    static LLCachedControl<bool> facets(gSavedSettings, "AurexaLegacyFacetGlints");
    static LLCachedControl<F32> facetStrength(gSavedSettings, "AurexaLegacyFacetStrength");
    static LLCachedControl<F32> facetWidth(gSavedSettings, "AurexaLegacyFacetWidth");
    shader.uniform2f(facetUniform, legacyReflections() && !snapshot && facets()
        ? AurexaGraphics::bounded(facetStrength(), 0.f, 4.f, 1.f) : 0.f,
        AurexaGraphics::bounded(facetWidth(), .01f, .12f, .04f));
    // A shader may be reused for unselected batches: always clear the tag on bind.
    shader.uniform1f(selectedUniform, 0.f);
    if (shader.getUniformLocation(parametersUniform) < 0) return;
    static LLCachedControl<F32> strength(gSavedSettings, "AurexaGemStrength");
    static LLCachedControl<F32> gain(gSavedSettings, "AurexaGemSpecular");
    static LLCachedControl<F32> fire(gSavedSettings, "AurexaGemFire");
    static LLCachedControl<F32> width(gSavedSettings, "AurexaGemWidth");
    static LLCachedControl<S32> debug(gSavedSettings, "AurexaGemDebug");
    const bool on = enabled() && !snapshot;
    shader.uniform4f(parametersUniform,
        on ? AurexaGraphics::bounded(strength(), 0.f, 4.f, 1.f) : 0.f,
        on ? AurexaGraphics::bounded(gain(), 0.f, 2.f, .5f) : 0.f,
        AurexaGraphics::bounded(fire(), 0.f, 1.f, .4f),
        AurexaGraphics::bounded(width(), .002f, .04f, .012f));
    shader.uniform1i(debugUniform, on ? llclamp(debug(), 0, 3) : 0);
}
}
#endif
