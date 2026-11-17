/** Bounded worker-side import scanning/reporting and stage presentation. */
#pragma once
#include "llsd.h"
#include "llaelobulkmeshpolicy.h"
#include <string>
#include <vector>
namespace AeloBulkMeshQueue {
LLSD scan(const std::vector<std::string>& paths);
LLSD fileInfo(const std::string& path);
std::string textureWarnings(const std::string& mesh,const std::vector<std::string>& textures);
bool report(const std::string& file,const LLSD& rows);
std::string name(const std::string& pattern,const std::string& stem,int index);
F32 stage(AeloBulkMeshPolicy::State state);
}
