/** Free typography. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llviewercontrol.h"
#include "llfontgl.h"
#include "llfontregistry.h"
namespace AurexaChat {
inline LLFontGL* font(){
 const auto size=gSavedSettings.getString("AurexaConversationFontSize");
 const auto family=gSavedSettings.getString("AurexaConversationFontFamily");
 const std::string safe=family=="Monospace"||family=="AurexaCafe"||family=="AurexaGothic"?family:"SansSerif";
 auto* result=LLFontGL::getFont(LLFontDescriptor(safe,size=="small"?"Small":size=="large"?"Large":"Medium",LLFontGL::NORMAL));
 return result?result:LLFontGL::getFontSansSerif();
}
}
