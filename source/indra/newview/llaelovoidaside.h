// SPDX-License-Identifier: LGPL-2.1-only
// Working out one of Void's living tools takes a graphics driver a second or
// more, and it holds up everything meanwhile: also from a thread that shares
// the viewer's pictures. So a helper with a connection of its own works them
// out and hands them over finished. Some drivers still do a part of the work
// again, by themselves and in the background, once one is loaded: give it REST
// seconds before it draws for the first time, and nothing is held up.
#pragma once
#include <string>
#include <vector>

namespace AeloVoid::Aside
{
struct Part { int index = 0; std::string vertex, fragment; };
struct Made { int index = 0; unsigned format = 0; std::vector<unsigned char> bytes; }; // no bytes: it did not work out
// Starts on them, in this order. False: this cannot be done here.
bool begin(std::vector<Part> parts);
// The helper could not get a connection of its own.
bool broken();
// What was finished since the last time, of those with an index from first up to
// but not end: Paradox has its shaders made here too, and counts from 100.
std::vector<Made> take(int first = 0, int end = 100);
constexpr double REST = 1.5;
}
