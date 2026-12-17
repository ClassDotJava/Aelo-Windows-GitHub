// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelorealweather.h"

#include "llcorehttputil.h"
#include "llcoros.h"
#include "llframetimer.h"
#include "llstring.h"
#include "llversioninfo.h"
#include "llviewercontrol.h"

namespace AeloRealWeather
{
namespace
{
constexpr City cities[] = {
#include "llaelocities.inc"
};
constexpr F64 halfHour = 1800., afterTrouble = 300., leastPause = 8.;

Report latest;
std::string trouble, askedFor;
bool busy = false;
F64 nextAsk = 0., lastAsk = -1000.;

std::string plain(std::string text)
{
    LLStringUtil::toLower(text);
    LLStringUtil::trim(text);
    return text;
}

void ask(const City& where)
{
    busy = true;
    askedFor = where.label();
    // One decimal is about ten kilometres: enough for weather.
    const std::string url = llformat("https://api.met.no/weatherapi/locationforecast/2.0/compact?lat=%.1f&lon=%.1f", where.lat, where.lon);
    LLCoros::instance().launch("AeloRealWeather", [url, wanted = askedFor]
    {
        auto adapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("AeloRealWeather", LLCore::HttpRequest::DEFAULT_POLICY_ID);
        auto request = std::make_shared<LLCore::HttpRequest>();
        auto options = std::make_shared<LLCore::HttpOptions>();
        auto headers = std::make_shared<LLCore::HttpHeaders>();
        options->setTimeout(20);
        options->setSSLVerifyPeer(true);
        options->setSSLVerifyHost(true);
        // Their terms ask every app to say which app it is. Nothing about you.
        headers->append("User-Agent", "AeloViewer/" + LLVersionInfo::instance().getShortVersion() + " " + gSavedSettings.getString("AeloUpdateServer"));
        const LLSD result = adapter->getJsonAndSuspend(request, url, options, headers);
        busy = false;
        const City* still = city();
        if (!still || still->label() != wanted) { nextAsk = 0.; return; } // another city since
        const F64 now = F64(LLFrameTimer::getElapsedSeconds().value());
        const auto status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
        const LLSD& hour = result["properties"]["timeseries"][0]["data"];
        const LLSD& air = hour["instant"]["details"];
        const LLSD& soon = hour.has("next_1_hours") ? hour["next_1_hours"] : hour["next_6_hours"];
        const std::string symbol = soon["summary"]["symbol_code"].asString();
        if (!status || !air.isMap() || symbol.empty())
        {
            trouble = "Couldn't reach the weather service. Trying again in a few minutes.";
            nextAsk = now + afterTrouble;
            return;
        }
        const F32 hours = hour.has("next_1_hours") ? 1.f : 6.f;
        latest.known = true;
        latest.look = AeloSky::reported(symbol, F32(soon["details"]["precipitation_amount"].asReal()) / hours,
            F32(air["cloud_area_fraction"].asReal()), F32(air["wind_speed"].asReal()));
        const F32 from = F32(air["wind_from_direction"].asReal());
        latest.from = std::isfinite(from) ? llclamp(from, 0.f, 360.f) : 0.f;
        latest.celsius = F32(air["air_temperature"].asReal());
        latest.words = AeloSky::words(symbol);
        latest.when = now;
        trouble.clear();
        nextAsk = now + halfHour;
    });
}
}

std::vector<const City*> find(const std::string& typed, size_t most)
{
    const std::string text = plain(typed);
    std::vector<const City*> starts, within;
    if (text.size() < 2) return starts;
    for (const auto& one : cities)
    {
        const std::string label = plain(one.label());
        const auto at = label.find(text);
        if (at == 0) starts.push_back(&one);
        else if (at != std::string::npos && label[at - 1] == ' ') within.push_back(&one);
    }
    starts.insert(starts.end(), within.begin(), within.end());
    if (starts.size() > most) starts.resize(most);
    return starts;
}

const City* city()
{
    static LLCachedControl<std::string> wanted(gSavedSettings, "AeloWeatherCity", "");
    const std::string label = wanted();
    if (label.empty()) return nullptr;
    for (const auto& one : cities)
        if (label == one.label()) return &one;
    return nullptr;
}

void choose(const City& chosen)
{
    if (const City* now = city(); now && now->label() == chosen.label()) return;
    gSavedSettings.setString("AeloWeatherCity", chosen.label());
    latest = {};
    trouble.clear();
    nextAsk = 0.;
}

const Report& report() { return latest; }
bool asking() { return busy; }
std::string problem() { return trouble; }
void refresh() { nextAsk = 0.; }

void tick(bool wanted, F64 now)
{
    if (!wanted || busy || now < nextAsk || now - lastAsk < leastPause) return;
    const City* where = city();
    if (!where) return;
    lastAsk = now;
    ask(*where);
}
}
