// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llaeloskyplan.h"
#include "stdtypes.h"
#include <string>
#include <vector>

// The weather outside, for a city picked from a list that ships with Aelo.
// Nothing is asked until it is switched on and a city is chosen, and then only
// for that city's rounded position. Reports come from MET Norway.
namespace AeloRealWeather
{
struct City
{
    const char* name;
    const char* region;
    F32 lat, lon;
    std::string label() const { return std::string(name) + ", " + region; }
};
// Cities that match what was typed, best first.
std::vector<const City*> find(const std::string& typed, size_t most);
const City* city();
void choose(const City& city);

struct Report
{
    bool known = false;
    AeloSky::Look look;
    F32 from = 0.f, celsius = 0.f;
    std::string words;
    F64 when = 0.; // seconds, viewer clock
};
const Report& report();
bool asking();
std::string problem(); // empty when all is well
// Every frame. Asks at most every half hour while wanted.
void tick(bool wanted, F64 now);
void refresh();
}
