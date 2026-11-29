/** Validated workspace format and privacy boundary. LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llrpspacesstate.h"
#include "llsdutil.h"
#include <cctype>
#include <set>

namespace RPSpaces
{
Space *findSpace(Document &d, const std::string &id)
{
    for (auto &item : d.spaces)
        if (item.id == id)
            return &item;
    return nullptr;
}
Instance *findInstance(Document &d, const std::string &id)
{
    for (auto &item : d.instances)
        if (item.id == id)
            return &item;
    return nullptr;
}
namespace
{
bool text(const LLSD &value, size_t maximum, bool empty = false)
{
    return value.isString() && (empty || !value.asString().empty()) && value.asString().size() <= maximum;
}
bool identifier(const LLSD &value, std::size_t maximum)
{
    if (!text(value, maximum))
        return false;
    for (unsigned char c : value.asString())
        if (!std::isalnum(c) && c != '_' && c != '-' && c != '.')
            return false;
    return true;
}
bool localKey(const LLSD &key, unsigned depth = 0)
{
    if (depth > 4)
        return false;
    if (key.isUndefined() || key.isBoolean() || key.isInteger() || key.isUUID())
        return true;
    if (key.isReal())
        return std::isfinite(key.asReal());
    if (key.isString())
        return text(key, 1024, true);
    if (key.isArray())
    {
        if (key.size() > 16)
            return false;
        for (const auto &v : llsd::inArray(key))
            if (!localKey(v, depth + 1))
                return false;
        return true;
    }
    if (key.isMap())
    {
        if (key.size() > 16)
            return false;
        for (const auto &pair : llsd::inMap(key))
            if (pair.first.size() > 100 || !localKey(pair.second, depth + 1))
                return false;
        return true;
    }
    return false;
}
bool state(const LLSD &value)
{
    if (value.isUndefined())
        return true;
    if (!value.isMap() || value.size() > 7)
        return false;
    for (const auto &pair : llsd::inMap(value))
    {
        const auto &name = pair.first;
        const auto &v = pair.second;
        if (name == "tab")
        {
            if (!text(v, 100))
                return false;
        }
        else if (name == "single_folder")
        {
            if (!v.isBoolean())
                return false;
        }
        else if (name == "folder" || name == "selection" || name == "conversation")
        {
            if (!v.isUUID())
                return false;
        }
        else if (name == "view")
        {
            if (!v.isInteger() || v.asInteger() < 0 || v.asInteger() > 2)
                return false;
        }
        else if (name == "scroll_y")
        {
            if (!v.isInteger() || v.asInteger() < 0 || v.asInteger() > 10000000)
                return false;
        }
        else
            return false;
    }
    return true;
}
LLSD position(RPSpacesPolicy::Normal r)
{
    LLSD a = LLSD::emptyArray();
    for (double n : {r.left, r.bottom, r.width, r.height})
        a.append(n);
    return a;
}
} // namespace
LLSD serialize(const Document &d, bool portable, const std::string &selected)
{
    LLSD out;
    out["schema"] = portable ? "aelo-space-layout-1" : "aelo-spaces-1";
    out["selected_space"] = d.selected;
    out["spaces"] = LLSD::emptyArray();
    out["instances"] = LLSD::emptyArray();
    for (const auto &s : d.spaces)
    {
        if (!selected.empty() && selected != s.id)
            continue;
        LLSD row;
        row["id"] = s.id;
        row["name"] = s.name;
        row["icon"] = s.icon;
        row["color"] = s.color;
        row["mode"] = s.mode;
        row["theme"] = s.theme;
        row["windows"] = LLSD::emptyArray();
        for (const auto &w : s.windows)
        {
            const Instance *instance = nullptr;
            for (const auto &i : d.instances)
                if (i.id == w.instance)
                {
                    instance = &i;
                    break;
                }
            if (!instance)
                continue;
            LLSD v;
            v["registry"] = instance->registry;
            v["rect"] = position(w.normal);
            v["scale"] = w.scale;
            v["minimized"] = w.minimized;
            v["docked"] = w.docked;
            if (!portable)
            {
                v["instance"] = w.instance;
                v["shared"] = w.shared;
                v["state"] = w.state;
            }
            else if (w.state["tab"].isString())
                v["tab"] =
                    w.state["tab"]; // Layout/tabs only. No title, key, target, image, draft or selection.
            row["windows"].append(v);
        }
        out["spaces"].append(row);
    }
    if (!portable)
        for (const auto &instance : d.instances)
        {
            LLSD row;
            row["id"] = instance.id;
            row["registry"] = instance.registry;
            row["title"] = instance.title;
            row["key"] = instance.key;
            row["pinned"] = instance.pinned;
            row["state"] = instance.sharedState;
            out["instances"].append(row);
        }
    return out;
}
bool parse(const LLSD &data, Document &result, std::string &error, bool portable)
{
    const auto reject = [&](const char *message) {
        error = message;
        return false;
    };
    if (!data.isMap() || data["schema"].asString() != (portable ? "aelo-space-layout-1" : "aelo-spaces-1"))
        return reject("Unrecognized Spaces file.");
    if (!data["spaces"].isArray() || data["spaces"].size() < 1 ||
        data["spaces"].size() > S32(RPSpacesPolicy::maxSpaces))
        return reject("A Spaces file needs 1 to 32 spaces.");
    Document next;
    std::set<std::string> ids;
    if (!portable)
    {
        if (!data["instances"].isArray() || data["instances"].size() > S32(RPSpacesPolicy::maxInstances))
            return reject("Too many window instances.");
        for (const auto &row : llsd::inArray(data["instances"]))
        {
            if (!row.isMap() || !identifier(row["id"], 80) || !identifier(row["registry"], 100) ||
                !text(row["title"], 256, true) || !ids.insert(row["id"].asString()).second ||
                !row["pinned"].isBoolean() || !localKey(row["key"]) || !state(row["state"]))
                return reject("Invalid or duplicate window instance.");
            next.instances.push_back({row["id"].asString(),
                                      row["registry"].asString(),
                                      row["title"].asString(),
                                      row["key"],
                                      {},
                                      row["pinned"].asBoolean(),
                                      true});
            next.instances.back().sharedState = row["state"].isMap() ? row["state"] : LLSD();
        }
    }
    ids.clear();
    unsigned number = 0;
    for (const auto &row : llsd::inArray(data["spaces"]))
    {
        if (!row.isMap() || !identifier(row["id"], 80) || !text(row["name"], 60) ||
            !ids.insert(row["id"].asString()).second || !row["windows"].isArray() ||
            row["windows"].size() > S32(RPSpacesPolicy::maxWindows))
            return reject("Invalid space or excessive window count.");
        Space space;
        space.id = row["id"].asString();
        space.name = row["name"].asString();
        space.icon = text(row["icon"], 24) ? row["icon"].asString() : "windows";
        space.color = text(row["color"], 24) ? row["color"].asString() : "accent";
        space.mode = row["mode"].asString();
        if (space.mode != "none" && space.mode != "creator" && space.mode != "roleplay")
            return reject("Invalid mode binding.");
        space.theme = text(row["theme"], 80) ? row["theme"].asString() : "inherit";
        std::set<std::string> members;
        for (const auto &window : llsd::inArray(row["windows"]))
        {
            if (!window.isMap() || !window["minimized"].isBoolean() ||
                (window["docked"].isDefined() && !window["docked"].isBoolean()) ||
                (window["scale"].isDefined() && !window["scale"].isReal() && !window["scale"].isInteger()))
                return reject("Invalid window state types.");
            const auto &r = window["rect"];
            if (!r.isArray() || r.size() != 4)
                return reject("Invalid window rectangle.");
            for (S32 i = 0; i < 4; ++i)
                if (!r[i].isReal() && !r[i].isInteger())
                    return reject("Window coordinates must be numbers.");
            Member m;
            m.normal = {r[0].asReal(), r[1].asReal(), r[2].asReal(), r[3].asReal()};
            if (!RPSpacesPolicy::valid(m.normal))
                return reject("Non-finite or out-of-range window rectangle.");
            m.scale = window["scale"].isDefined() ? F32(window["scale"].asReal()) : 1.f;
            if (!std::isfinite(m.scale) || m.scale < .60f || m.scale > 1.50f)
                return reject("Invalid panel scale.");
            m.minimized = window["minimized"].asBoolean();
            m.docked = window["docked"].asBoolean();
            if (portable)
            {
                if (!identifier(window["registry"], 100))
                    return reject("Invalid window registry name.");
                m.instance = "import-" + std::to_string(++number);
                if (next.instances.size() >= RPSpacesPolicy::maxInstances)
                    return reject("Too many imported windows.");
                next.instances.push_back(
                    {m.instance, window["registry"].asString(), "", LLSD(), {}, false, true});
                if (window["tab"].isDefined())
                {
                    if (!text(window["tab"], 100))
                        return reject("Invalid tab name.");
                    m.state["tab"] = window["tab"];
                }
            }
            else
            {
                m.instance = window["instance"].asString();
                if (!findInstance(next, m.instance))
                    return reject("Space references an unknown window.");
                if (!window["shared"].isBoolean() || !state(window["state"]))
                    return reject("Invalid private window state.");
                m.shared = window["shared"].asBoolean();
                m.state = window["state"].isMap() ? window["state"] : LLSD();
            }
            if (!members.insert(m.instance).second)
                return reject("Duplicate window membership.");
            space.windows.push_back(std::move(m));
        }
        next.spaces.push_back(std::move(space));
    }
    next.selected = data["selected_space"].asString();
    if (!findSpace(next, next.selected))
        next.selected = next.spaces.front().id;
    next.serial = unsigned(next.instances.size());
    result = std::move(next);
    error.clear();
    return true;
}
Document defaults()
{
    Document d;
    for (const auto *name : {"Social", "Shopping", "Creating", "Play"})
    {
        Space s;
        s.name = name;
        s.id = name;
        std::transform(s.id.begin(), s.id.end(), s.id.begin(),
                       [](unsigned char c) { return char(std::tolower(c)); });
        if (s.id == "creating")
            s.mode = "creator";
        d.spaces.push_back(std::move(s));
    }
    return d;
}
} // namespace RPSpaces
