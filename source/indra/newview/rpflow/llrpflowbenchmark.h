/** Explicit local proof tools. Nothing runs until requested. LGPL-2.1-only */
#pragma once
#include <string>
namespace RPFlow::Benchmark
{
void record();
void save();
void play(bool openWorkWindows = false);
void stop();
void update();
void shutdown();
bool active();
std::string status();
} // namespace RPFlow::Benchmark
