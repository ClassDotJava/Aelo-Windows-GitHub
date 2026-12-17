/** What the sky is doing and what it does next. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <string>

// The looks, how one turns into another, weather that changes by itself, what
// a weather report means here, and when lightning strikes. No viewer or
// graphics dependencies.
namespace AeloSky
{
struct Look
{
    float rain = 0.f, snow = 0.f, fog = 0.f, wet = 0.f, wind = .05f, gusts = .15f, clouds = 0.f, storm = 0.f;
};
struct Named
{
    const char* id;
    const char* name;
    const char* icon;
    Look look;
};

#define AELO_CLOUD_ICON "6,14 4,12 4,9 6.5,6.5 9.5,6.5 11,4 15,3.5 18,6 18.5,8.5 20.5,10 20.5,13 18.5,14 6,14"
inline constexpr std::array<Named, 12> looks{{
    {"clear", "Clear", "path:c12,12,4|12,2 12,4.5|12,19.5 12,22|2,12 4.5,12|19.5,12 22,12|4.9,4.9 6.6,6.6|17.4,17.4 19.1,19.1|4.9,19.1 6.6,17.4|17.4,6.6 19.1,4.9", {0.f, 0.f, 0.f, 0.f, .05f, .15f, 0.f, 0.f}},
    {"fair", "Fair", "path:c8,8,3|8,1.5 8,3|1.5,8 3,8|3.4,3.4 4.5,4.5|12.6,3.4 11.5,4.5|9,20 7,18.5 7,16 9,14 11.5,14 13,12 16.5,12 18.5,14.5 20.5,15.5 20.5,18.5 18.5,20 9,20", {0.f, 0.f, 0.f, 0.f, .16f, .25f, .34f, 0.f}},
    {"cloudy", "Cloudy", "path:6,18 4,16 4,13 6.5,10.5 9.5,10.5 11,8 15,7.5 18,10 18.5,12.5 20.5,14 20.5,17 18.5,18 6,18", {0.f, 0.f, .05f, 0.f, .20f, .30f, .78f, 0.f}},
    {"breeze", "Breeze", "path:3,9 13,9 15.5,8 16,5.5 14,4 11.5,5|3,14 18,14 20.5,15 21,17.5 19,19.5 16.5,18.5|3,19 11,19", {0.f, 0.f, 0.f, 0.f, .28f, .45f, .22f, 0.f}},
    {"windy", "Windy", "path:3,7 14,7 16.5,6 17,3.5 15,2 12.5,3|6,11 21,11|3,15 17,15 20,16 20.5,19 18,21 15.5,20|8,19 12,19", {0.f, 0.f, 0.f, 0.f, .62f, .70f, .48f, 0.f}},
    {"mist", "Mist", "path:3,8 21,8|5,12 19,12|3,16 21,16|7,20 17,20", {0.f, 0.f, .75f, .25f, .08f, .20f, .55f, 0.f}},
    {"drizzle", "Drizzle", "path:6,13 4,11 4,9 6.5,6.5 9.5,6.5 11,4.5 15,4 18,6.5 18.5,8.5 20.5,10 20.5,12 18.5,13 6,13|9,16.5 8.6,18|13,16.5 12.6,18|17,16.5 16.6,18", {.30f, 0.f, .22f, .40f, .22f, .30f, .84f, 0.f}},
    {"rain", "Rain", "path:6,15 4,13 4,10 6.5,7.5 9.5,7.5 11,5 15,4.5 18,7 18.5,9.5 20.5,11 20.5,14 18.5,15 6,15|8,18 7,21|12,18 11,21|16,18 15,21", {.65f, 0.f, .20f, .65f, .42f, .40f, .92f, 0.f}},
    {"storm", "Storm", "path:" AELO_CLOUD_ICON "|13,14 10,18.5 13,18.5 11,22", {1.f, 0.f, .34f, 1.f, .92f, .80f, 1.f, .85f}},
    {"flurries", "Flurries", "path:" AELO_CLOUD_ICON "|8,18 8,20|7,19 9,19|13,18 13,20|12,19 14,19|17.5,17 17.5,19|16.5,18 18.5,18", {0.f, .32f, .15f, 0.f, .20f, .30f, .80f, 0.f}},
    {"snow", "Snow", "path:12,3 12,21|4.2,7.5 19.8,16.5|4.2,16.5 19.8,7.5|10,4.5 12,6.5 14,4.5|10,19.5 12,17.5 14,19.5", {0.f, .75f, .30f, 0.f, .28f, .35f, .90f, 0.f}},
    {"blizzard", "Blizzard", "path:3,6 13,6 15,5 15.5,3 13.5,2|3,10 19,10 21,11.5 20.5,14 18.5,14.5|8,13.5 8,21|4.8,15.4 11.2,19.1|4.8,19.1 11.2,15.4", {0.f, 1.f, .60f, 0.f, .85f, .75f, 1.f, .15f}},
}};
#undef AELO_CLOUD_ICON

inline const Named* named(const std::string& id)
{
    for (const auto& one : looks)
        if (id == one.id) return &one;
    return nullptr;
}

inline float smooth(float low, float high, float value)
{
    const float t = std::clamp((value - low) / (high - low), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// Move towards a look. With natural set, the way weather does: cloud gathers
// before anything falls, and stays until the last of it has.
inline void glide(Look& now, const Look& to, float dt, float seconds, bool natural)
{
    const auto ease = [dt](float& value, float aim, float time)
    {
        value += (aim - value) * (1.f - std::exp(-std::max(dt, 0.f) / std::max(time, .01f)));
        if (std::abs(value - aim) < .0015f) value = aim;
    };
    float falls = 1.f, above = to.clouds;
    if (natural)
    {
        if (to.clouds > .3f) falls = smooth(to.clouds * .45f, to.clouds * .85f, now.clouds);
        if (now.rain + now.snow > .05f) above = std::max(above, std::min(now.clouds, .8f));
    }
    ease(now.clouds, above, seconds * .8f);
    ease(now.rain, to.rain * falls, seconds * .7f);
    ease(now.snow, to.snow * falls, seconds * .7f);
    ease(now.storm, to.storm * falls, seconds * .6f);
    ease(now.fog, to.fog, seconds * 1.1f);
    ease(now.wet, to.wet * falls, seconds);
    ease(now.wind, to.wind, seconds);
    ease(now.gusts, to.gusts, seconds);
}

// The short way round the compass.
inline float turn(float from, float to, float dt, float seconds)
{
    const float gap = std::remainder(to - from, 360.f);
    const float at = from + gap * (1.f - std::exp(-std::max(dt, 0.f) / std::max(seconds, .01f)));
    return std::fmod(at + 360.f, 360.f);
}

// ---- Weather that changes by itself ---------------------------------------

enum Season { Mild, Stormy, Winter, Anything };
struct Way { const char* from; const char* to; int seasons; float weight; };
inline constexpr int bit(Season s) { return 1 << s; }
inline constexpr int always = 15, warm = 1 << Mild | 1 << Stormy | 1 << Anything, rough = 1 << Stormy | 1 << Anything, cold = 1 << Winter | 1 << Anything;
inline constexpr Way ways[] = {
    {"clear", "fair", always, 3.f}, {"clear", "breeze", always, 1.f}, {"clear", "mist", always, .7f},
    {"fair", "clear", always, 1.6f}, {"fair", "cloudy", always, 3.f}, {"fair", "breeze", always, 1.f},
    {"breeze", "fair", always, 2.f}, {"breeze", "cloudy", always, 1.5f}, {"breeze", "windy", rough | cold, 1.f},
    {"windy", "breeze", always, 1.6f}, {"windy", "cloudy", always, 1.5f}, {"windy", "storm", rough, 1.6f}, {"windy", "blizzard", 1 << Winter, 1.f},
    {"mist", "clear", always, 1.f}, {"mist", "cloudy", always, 1.5f}, {"mist", "drizzle", warm, 1.f}, {"mist", "flurries", cold, 1.f},
    {"cloudy", "fair", always, 1.8f}, {"cloudy", "drizzle", warm, 2.f}, {"cloudy", "rain", warm, 1.6f}, {"cloudy", "storm", 1 << Stormy, 1.6f},
    {"cloudy", "flurries", cold, 2.f}, {"cloudy", "snow", 1 << Winter, 1.5f},
    {"drizzle", "rain", warm, 2.f}, {"drizzle", "cloudy", always, 2.f}, {"drizzle", "mist", warm, .8f},
    {"rain", "drizzle", warm, 2.f}, {"rain", "cloudy", always, 1.f}, {"rain", "storm", rough, 2.f},
    {"storm", "rain", warm, 3.f}, {"storm", "windy", rough, 1.f}, {"storm", "cloudy", 1 << Mild | 1 << Winter, 1.f},
    {"flurries", "snow", cold, 2.f}, {"flurries", "cloudy", always, 2.f},
    {"snow", "flurries", cold, 2.f}, {"snow", "cloudy", always, 1.f}, {"snow", "blizzard", cold, 1.f},
    {"blizzard", "snow", cold, 3.f}, {"blizzard", "cloudy", 1 << Mild | 1 << Stormy, 1.f},
};

// roll is a random number from 0 to 1.
inline const char* next(const std::string& now, Season season, float roll)
{
    float all = 0.f;
    for (const auto& way : ways)
        if (now == way.from && way.seasons & bit(season)) all += way.weight;
    if (all <= 0.f) return "cloudy";
    float left = std::clamp(roll, 0.f, .9999f) * all;
    for (const auto& way : ways)
        if (now == way.from && way.seasons & bit(season) && (left -= way.weight) < 0.f) return way.to;
    return "cloudy";
}

// How long a look stays, in seconds, around the pace that was asked for.
inline double stays(const std::string& look, float minutes, float roll)
{
    const bool wild = look == "storm" || look == "blizzard";
    return std::clamp(minutes, 1.f, 120.f) * 60. * (.65 + .7 * std::clamp(roll, 0.f, 1.f)) * (wild ? .7 : 1.);
}

// ---- A weather report ------------------------------------------------------

// symbol is MET Norway's, such as "lightrainshowers_day"; mm is this hour's
// rain or melted snow; cloud is a percentage; wind is in metres a second.
inline Look reported(const std::string& symbol, float mm, float cloud, float wind)
{
    const auto has = [&symbol](const char* word) { return symbol.find(word) != std::string::npos; };
    const auto tidy = [](float value, float high) { return std::isfinite(value) ? std::clamp(value, 0.f, high) : 0.f; };
    mm = tidy(mm, 60.f); cloud = tidy(cloud, 100.f) * .01f; wind = tidy(wind, 60.f);
    Look look;
    look.clouds = cloud < .08f ? 0.f : .18f + cloud * .70f;
    look.wind = std::max(.04f, std::min(1.f, std::pow(wind / 8.5f, 1.f / 1.35f)));
    look.gusts = std::clamp(.2f + look.wind * .6f, 0.f, .8f);
    const bool snow = has("snow"), sleet = has("sleet"), rain = has("rain") || sleet;
    if (rain || snow)
    {
        float hard = has("light") ? .30f : has("heavy") ? .95f : .62f;
        hard = std::clamp(std::max(hard, .22f + .40f * std::sqrt(mm * (snow ? 1.6f : .7f))), 0.f, 1.f);
        look.rain = snow ? 0.f : sleet ? hard * .6f : hard;
        look.snow = snow ? hard : sleet ? hard * .55f : 0.f;
        look.clouds = std::max(look.clouds, has("showers") ? .74f : .86f);
        look.fog = .10f + .20f * hard;
        look.wet = look.rain * .9f;
    }
    if (has("thunder")) { look.storm = .85f; look.clouds = 1.f; }
    if (has("fog")) { look.fog = .78f; look.wet = std::max(look.wet, .2f); look.clouds = std::max(look.clouds, .5f); }
    return look;
}

// In a few words, for the window.
inline std::string words(const std::string& symbol)
{
    std::string s = symbol.substr(0, symbol.find('_'));
    const auto take = [&s](const char* word)
    {
        const auto at = s.find(word);
        if (at == std::string::npos) return false;
        s.erase(at, std::string(word).size());
        return true;
    };
    if (s == "clearsky") return "Clear";
    if (s == "fair") return "Fair";
    if (s == "partlycloudy") return "Partly cloudy";
    if (s == "cloudy") return "Cloudy";
    if (s == "fog") return "Fog";
    const bool thunder = take("andthunder"), showers = take("showers");
    const std::string how = take("heavy") ? "Heavy " : take("light") ? "Light " : "";
    if (s.rfind("ss", 0) == 0) s.erase(0, 1); // some of their names have an s too many
    if (s != "rain" && s != "snow" && s != "sleet") return "Changeable";
    std::string text = how + s + (showers ? " showers" : "") + (thunder ? " with thunder" : "");
    text[0] = char(std::toupper(static_cast<unsigned char>(text[0])));
    return text;
}

// ---- Lightning --------------------------------------------------------------

// Two soft pulses, never more: far below the three a second that can trigger
// seizures, and strikes keep at least five seconds between them.
inline float flash(double age)
{
    const auto pulse = [](double t) { return t <= 0. ? 0.f : float(std::min(t / .05, 1.) * std::exp(-t * 6.)); };
    return age < 0. || age > 1.6 ? 0.f : std::min(1.f, pulse(age) + .7f * pulse(age - .4));
}
inline double pause(float storm, float roll)
{
    return 5. + (4. + 26. * std::clamp(roll, 0.f, 1.f)) * (1.6 - std::clamp(storm, 0.f, 1.f));
}
}
