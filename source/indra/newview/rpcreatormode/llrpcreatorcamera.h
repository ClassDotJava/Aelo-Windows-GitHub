/** The camera behind Creator Mode's product pictures: what is hidden, how it is lit, and the picture itself.
 * Kept apart from the job that uses it, so that the job can be clicked through without a world. LGPL-2.1-only. */
#pragma once
#include "llrpcreatorphotopolicy.h"
#include "lluuid.h"
#include "v3math.h"
#include <string>
#include <vector>

class LLViewerObject;

namespace RPCreatorCamera
{
std::string trouble();                       // why no picture can be taken right now, or nothing
S32 edge();                                  // how large pictures come out on this computer
void open(const std::vector<LLUUID>& roots); // hides everything but one of these at a time
void light(const LLVector3& towards);        // from the clothes to where the camera will be
void show(size_t index);
bool isOpen();                               // false once somebody switched the hiding off
bool awake();                                // false while the window is away, because nothing is drawn then
bool ready(F64 waited);                      // its mesh and its textures are all here
// Nothing when this computer can't do it at that size.
RPCreatorPhotoPolicy::Image take(const LLVector3& middle, F32 halfDeep, const LLVector3& towards, const RPCreatorPhotoPolicy::Aim& aim, S32 edge);
void close();                                // everything is back the way it was
bool posing(const LLViewerObject* object);   // shown at its finest, however far away you stand

// On any thread.
bool save(const RPCreatorPhotoPolicy::Image& image, const std::string& path); // never replaces a file that is there
bool there(const std::string& path);
std::string folder(const std::string& name); // where this outfit's pictures go
void reveal(const std::string& folder);
}
