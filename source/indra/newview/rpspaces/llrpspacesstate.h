/** Account-local workspace data; portable exports use an explicit whitelist. LGPL-2.1-only */
#pragma once
#include "llrpspacespolicy.h"
#include "llsd.h"
#include "llfloater.h"
#include <string>
#include <vector>

namespace RPSpaces
{
struct Member
{
    std::string instance;
    RPSpacesPolicy::Normal normal;
    LLSD state;
    bool shared = true, minimized = false, docked = false;
    F32 scale = 1.f;
};
struct Space
{
    std::string id, name, icon = "windows", color = "accent", mode = "none", theme = "inherit";
    std::vector<Member> windows;
};
struct Instance
{
    std::string id, registry, title;
    LLSD key;
    LLHandle<LLFloater> handle;
    bool pinned = false, layoutOnly = true;
    LLSD sharedState = LLSD();
};
struct Document
{
    std::string selected = "social";
    std::vector<Space> spaces;
    std::vector<Instance> instances;
    unsigned serial = 0;
};
LLSD serialize(const Document &document, bool portable = false, const std::string &space = {});
bool parse(const LLSD &data, Document &result, std::string &error, bool portable = false);
Document defaults();
Space *findSpace(Document &document, const std::string &id);
Instance *findInstance(Document &document, const std::string &id);
} // namespace RPSpaces
